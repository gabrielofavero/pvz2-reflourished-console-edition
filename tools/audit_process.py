"""Windows process identity, read pins, exclusive locks and kill-on-close jobs.

No third-party dependencies. Workers wait at a gate until assigned to their job;
they cannot create an unowned descendant in the launch/assignment interval.
"""
import ctypes
from ctypes import wintypes as w
import msvcrt
import os

k = ctypes.WinDLL('kernel32', use_last_error=True)
def api(name, restype, *args):
    f = getattr(k, name)
    f.restype, f.argtypes = restype, args
    return f

close = api('CloseHandle', w.BOOL, w.HANDLE)
open_process = api('OpenProcess', w.HANDLE, w.DWORD, w.BOOL, w.DWORD)
get_times = api('GetProcessTimes', w.BOOL, w.HANDLE, *([ctypes.POINTER(w.FILETIME)] * 4))
get_exit = api('GetExitCodeProcess', w.BOOL, w.HANDLE, ctypes.POINTER(w.DWORD))
create_job = api('CreateJobObjectW', w.HANDLE, ctypes.c_void_p, w.LPCWSTR)
set_job = api('SetInformationJobObject', w.BOOL, w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD)
assign_job = api('AssignProcessToJobObject', w.BOOL, w.HANDLE, w.HANDLE)
open_job = api('OpenJobObjectW', w.HANDLE, w.DWORD, w.BOOL, w.LPCWSTR)
terminate_job = api('TerminateJobObject', w.BOOL, w.HANDLE, w.UINT)
create_file = api('CreateFileW', w.HANDLE, w.LPCWSTR, w.DWORD, w.DWORD, ctypes.c_void_p, w.DWORD, w.DWORD, w.HANDLE)

def checked(value):
    if not value or value == ctypes.c_void_p(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    return value

def identity(pid=None):
    pid = pid or os.getpid()
    h = open_process(0x1000, False, pid)
    if not h:
        return None
    try:
        a, b, c, d = (w.FILETIME() for _ in range(4))
        checked(get_times(h, ctypes.byref(a), ctypes.byref(b), ctypes.byref(c), ctypes.byref(d)))
        code = w.DWORD()
        checked(get_exit(h, ctypes.byref(code)))
        if code.value != 259:
            return None
        return {'pid': pid, 'created': (a.dwHighDateTime << 32) | a.dwLowDateTime}
    finally:
        close(h)

def alive(value):
    return bool(value and identity(value['pid']) == value)

class Lock:
    def __init__(self, path, wait_seconds=0):
        import time
        self.file = open(path, 'a+b')
        deadline = time.monotonic() + wait_seconds
        while True:
            self.file.seek(0)
            try:
                msvcrt.locking(self.file.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                if time.monotonic() >= deadline:
                    self.file.close()
                    raise RuntimeError('Run is locked by another supervisor or management command')
                time.sleep(.05)
    def __enter__(self):
        return self
    def __exit__(self, *_):
        self.file.close()

class Job:
    def __init__(self, name):
        self.handle = checked(create_job(None, name))
        # JOBOBJECT_EXTENDED_LIMIT_INFORMATION, pointer-size-correct on x64/x86.
        class Basic(ctypes.Structure):
            _fields_ = [('process_time', ctypes.c_int64), ('job_time', ctypes.c_int64),
                        ('flags', w.DWORD), ('min_ws', ctypes.c_size_t), ('max_ws', ctypes.c_size_t),
                        ('active', w.DWORD), ('affinity', ctypes.c_size_t), ('priority', w.DWORD), ('scheduling', w.DWORD)]
        class Extended(ctypes.Structure):
            _fields_ = [('basic', Basic), ('io', ctypes.c_uint64 * 6),
                        ('process_mem', ctypes.c_size_t), ('job_mem', ctypes.c_size_t),
                        ('peak_process', ctypes.c_size_t), ('peak_job', ctypes.c_size_t)]
        limits = Extended()
        limits.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        try:
            checked(set_job(self.handle, 9, ctypes.byref(limits), ctypes.sizeof(limits)))
        except BaseException:
            self.close()
            raise
    def assign(self, process):
        checked(assign_job(self.handle, int(process._handle)))
    def close(self):
        if self.handle:
            close(self.handle)
            self.handle = None

def stop_job(name):
    # The unguessable persisted job name owns the entire tree, never a bare PID.
    h = open_job(8, False, name)
    if h:
        try:
            checked(terminate_job(h, 5))
        finally:
            close(h)

def pin(path):
    # Deny writes/deletion while the supervisor is alive; originals stay in place.
    return checked(create_file(str(path), 0x80000000, 1, None, 3, 0x80, None))
