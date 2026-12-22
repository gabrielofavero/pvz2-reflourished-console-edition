"""Windows process identity, read pins, exclusive locks and kill-on-close jobs.

No third-party dependencies. Workers wait at a gate until assigned to their job;
they cannot create an unowned descendant in the launch/assignment interval.
"""
import ctypes
from ctypes import wintypes as w
import msvcrt
import os
import re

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
query_job = api('QueryInformationJobObject', w.BOOL, w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD, ctypes.POINTER(w.DWORD))
assign_job = api('AssignProcessToJobObject', w.BOOL, w.HANDLE, w.HANDLE)
open_job = api('OpenJobObjectW', w.HANDLE, w.DWORD, w.BOOL, w.LPCWSTR)
terminate_job = api('TerminateJobObject', w.BOOL, w.HANDLE, w.UINT)
create_file = api('CreateFileW', w.HANDLE, w.LPCWSTR, w.DWORD, w.DWORD, ctypes.c_void_p, w.DWORD, w.DWORD, w.HANDLE)
replace_file = api('ReplaceFileW', w.BOOL, w.LPCWSTR, w.LPCWSTR, w.LPCWSTR,
                   w.DWORD, ctypes.c_void_p, ctypes.c_void_p)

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


def shared_open(path):
    """Read a snapshot without preventing its writer's atomic replacement."""
    handle = checked(create_file(str(path), 0x80000000, 7, None, 3, 0x80, None))
    try:
        descriptor = msvcrt.open_osfhandle(int(handle), os.O_RDONLY | os.O_BINARY)
    except BaseException:
        close(handle)
        raise
    return os.fdopen(descriptor, 'rb')  # The stream now owns the Windows handle.


def replace_snapshot(temporary, destination):
    # ReplaceFile supports open readers sharing deletion on this Windows setup;
    # MoveFileEx (os.replace) can reject that same reader with access denied.
    if not replace_file(str(destination), str(temporary), None, 2, None, None):
        error = ctypes.get_last_error()
        if error == 2:  # First publication: the destination does not yet exist.
            os.replace(temporary, destination)
        else:
            raise ctypes.WinError(error)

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

class BasicLimits(ctypes.Structure):
    _fields_ = [('process_time', ctypes.c_int64), ('job_time', ctypes.c_int64),
                ('flags', w.DWORD), ('min_ws', ctypes.c_size_t), ('max_ws', ctypes.c_size_t),
                ('active', w.DWORD), ('affinity', ctypes.c_size_t), ('priority', w.DWORD), ('scheduling', w.DWORD)]


class ExtendedLimits(ctypes.Structure):
    _fields_ = [('basic', BasicLimits), ('io', ctypes.c_uint64 * 6),
                ('process_mem', ctypes.c_size_t), ('job_mem', ctypes.c_size_t),
                ('peak_process', ctypes.c_size_t), ('peak_job', ctypes.c_size_t)]


class Accounting(ctypes.Structure):
    _fields_ = [('user', ctypes.c_int64), ('kernel', ctypes.c_int64),
                ('period_user', ctypes.c_int64), ('period_kernel', ctypes.c_int64),
                ('page_faults', w.DWORD), ('total_processes', w.DWORD),
                ('active_processes', w.DWORD), ('terminated_processes', w.DWORD),
                ('io', ctypes.c_uint64 * 6)]


class MemoryStatus(ctypes.Structure):
    _fields_ = [('length', w.DWORD), ('load', w.DWORD), ('total_phys', ctypes.c_uint64),
                ('avail_phys', ctypes.c_uint64), ('total_pagefile', ctypes.c_uint64),
                ('avail_pagefile', ctypes.c_uint64), ('total_virtual', ctypes.c_uint64),
                ('avail_virtual', ctypes.c_uint64), ('avail_extended_virtual', ctypes.c_uint64)]


def memory_status():
    info = MemoryStatus()
    info.length = ctypes.sizeof(info)
    checked(api('GlobalMemoryStatusEx', w.BOOL, ctypes.POINTER(MemoryStatus))(ctypes.byref(info)))
    return dict(total_physical_bytes=info.total_phys, available_physical_bytes=info.avail_phys,
                available_commit_bytes=info.avail_pagefile, memory_load_percent=info.load)


class Job:
    def __init__(self, name, memory_limit=0):
        self.handle = checked(create_job(None, name))
        limits = ExtendedLimits()
        limits.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if memory_limit:
            limits.basic.flags |= 0x200  # JOB_OBJECT_LIMIT_JOB_MEMORY
            limits.job_mem = memory_limit
        try:
            checked(set_job(self.handle, 9, ctypes.byref(limits), ctypes.sizeof(limits)))
        except BaseException:
            self.close()
            raise
    def assign(self, process):
        checked(assign_job(self.handle, int(process._handle)))
    def sample(self):
        accounting, limits = Accounting(), ExtendedLimits()
        checked(query_job(self.handle, 8, ctypes.byref(accounting), ctypes.sizeof(accounting), None))
        checked(query_job(self.handle, 9, ctypes.byref(limits), ctypes.sizeof(limits), None))
        return dict(cpu_user_seconds=accounting.user / 10_000_000, cpu_kernel_seconds=accounting.kernel / 10_000_000,
                    processes=accounting.total_processes, active_processes=accounting.active_processes,
                    peak_job_commit_bytes=limits.peak_job, peak_process_commit_bytes=limits.peak_process,
                    read_bytes=accounting.io[3], write_bytes=accounting.io[4], other_io_bytes=accounting.io[5],
                    page_faults=accounting.page_faults)
    def process_ids(self):
        capacity = 16
        while True:
            class ProcessIds(ctypes.Structure):
                _fields_ = [('assigned', w.DWORD), ('count', w.DWORD), ('pids', ctypes.c_size_t * capacity)]
            info = ProcessIds()
            if query_job(self.handle, 3, ctypes.byref(info), ctypes.sizeof(info), None):
                return set(info.pids[:info.count])
            error = ctypes.get_last_error()
            if error != 234:
                raise ctypes.WinError(error)
            capacity = max(capacity * 2, info.assigned)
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


class GpuSampler:
    """Optional WDDM PDH counters filtered to the owned job's current PIDs."""
    paths = {'engines_percent': r'\GPU Engine(*)\Utilization Percentage',
             'dedicated_bytes': r'\GPU Process Memory(*)\Dedicated Usage',
             'shared_bytes': r'\GPU Process Memory(*)\Shared Usage'}

    def __init__(self):
        self.handle = w.HANDLE()
        self.counters = {}
        self.reason = None
        try:
            library = ctypes.WinDLL('pdh')
            def bind(name, *args):
                function = getattr(library, name)
                function.restype, function.argtypes = w.DWORD, args
                return function
            open_query = bind('PdhOpenQueryW', w.LPCWSTR, ctypes.c_size_t, ctypes.POINTER(w.HANDLE))
            add = bind('PdhAddEnglishCounterW', w.HANDLE, w.LPCWSTR, ctypes.c_size_t, ctypes.POINTER(w.HANDLE))
            self.collect = bind('PdhCollectQueryData', w.HANDLE)
            self.format_array = bind('PdhGetFormattedCounterArrayW', w.HANDLE, w.DWORD, ctypes.POINTER(w.DWORD), ctypes.POINTER(w.DWORD), ctypes.c_void_p)
            self.close_query = bind('PdhCloseQuery', w.HANDLE)
            status = open_query(None, 0, ctypes.byref(self.handle))
            if status:
                self.reason = f'PDH open error 0x{status:08x}'
                return
            for key, path in self.paths.items():
                counter = w.HANDLE()
                if not add(self.handle, path, 0, ctypes.byref(counter)):
                    self.counters[key] = counter
            if not self.counters:
                self.reason = 'WDDM GPU counters unavailable'
            else:
                self.collect(self.handle)  # Rate counters require successive samples.
        except (OSError, AttributeError) as error:
            self.reason = str(error)

    def sample(self, pids):
        if self.reason:
            return dict(status='unavailable', reason=self.reason)
        if not pids:
            return dict(status='no-active-job-processes')
        code = self.collect(self.handle)
        if code:
            return dict(status='unavailable', reason=f'PDH collect error 0x{code:08x}')

        class Value(ctypes.Structure):
            _fields_ = [('status', w.DWORD), ('number', ctypes.c_double)]
        class Item(ctypes.Structure):
            _fields_ = [('name', w.LPWSTR), ('value', Value)]

        measured = {}
        for key, counter in self.counters.items():
            size, count = w.DWORD(), w.DWORD()
            code = self.format_array(counter, 0x200, ctypes.byref(size), ctypes.byref(count), None)
            if code != 0x800007D2 or not size.value:
                continue
            buffer = ctypes.create_string_buffer(size.value)
            if self.format_array(counter, 0x200, ctypes.byref(size), ctypes.byref(count), buffer):
                continue
            values = []
            for item in ctypes.cast(buffer, ctypes.POINTER(Item * count.value)).contents:
                match = re.search(r'(?:^|_)pid_(\d+)_', item.name or '', re.I)
                if match and int(match.group(1)) in pids and item.value.status in (0, 1):
                    values.append(max(0, item.value.number))
            if values:
                measured[key] = round(sum(values), 3) if key == 'engines_percent' else int(sum(values))
        return dict(status='sampled' if measured else 'no-matching-gpu-instances', **measured)

    def close(self):
        if self.handle and self.handle.value:
            self.close_query(self.handle)
            self.handle = w.HANDLE()
