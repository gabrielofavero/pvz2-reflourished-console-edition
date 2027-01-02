// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stddef.h>
#include <stdint.h>

struct jit_range {
    uint64_t begin, end;
};

struct jit_failure {
    uint64_t pc;
    const char *reason;
    uint32_t instruction;
    uint32_t error;
};

// One instance per running guest. Workers share the dispatch table and cache.
bool guest_jit_open(const void *image, uint64_t base, size_t span, void **dispatch,
                    uint64_t lo, uint64_t hi, const wchar_t *folder);
void guest_jit_close();
bool guest_jit_run(void *cpu, uint64_t pc, jit_failure &failure);
