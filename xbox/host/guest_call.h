/* Catch faults from a translated call before they cross the host ABI.
 * SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_CALL_H
#define GUEST_CALL_H

typedef struct {
    DWORD code;
    uintptr_t address;
    uintptr_t access;
} guest_call_fault;

static __declspec(thread) guest_call_fault last_guest_call_fault;

#ifndef PVZ2_GUEST_CALL_EXCEPTION
#define PVZ2_GUEST_CALL_EXCEPTION(cpu, pc, fault) ((void)0)
#endif

static LONG capture_guest_call_fault(const EXCEPTION_POINTERS *exception)
{
    const EXCEPTION_RECORD *record = exception->ExceptionRecord;
    last_guest_call_fault.code = record->ExceptionCode;
    last_guest_call_fault.address = (uintptr_t)record->ExceptionAddress;
    last_guest_call_fault.access = record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
        record->NumberParameters >= 2 ? record->ExceptionInformation[1] : 0;
    return EXCEPTION_EXECUTE_HANDLER;
}

static int call_guest(void *fn, void *cpu, unsigned long long pc)
{
    last_guest_call_fault = {};
    __try {
        ((void (*)(void *, unsigned long long))fn)(cpu, pc);
        return 0;
    } __except (capture_guest_call_fault(GetExceptionInformation())) {
        PVZ2_GUEST_CALL_EXCEPTION(cpu, pc, last_guest_call_fault);
        return 1;
    }
}

#endif /* GUEST_CALL_H */
