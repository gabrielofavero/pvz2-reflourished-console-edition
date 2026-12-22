/* Desktop-only bridge to the pinned ScarletNX lazy compiler. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/cpu/recompiler/snx_recompiler.h"
#include "common/cpu/recompiler/llvm/jit_service.h"
#include "common/cpu/aarch64/a64_decoder.h"

static SnxJitService *service;
static SnxCodeImage images[64];

__declspec(dllexport) int audit_jit_open(const void *image, uint64_t base, size_t span,
    void **dispatch, uint64_t lo, uint64_t hi, const uint64_t *addresses,
    const void *const *functions, size_t count, const wchar_t *range_path)
{
    if (service || !range_path || snx_recompiler_abi() != SNX_ABI) return 0;
    FILE *file = _wfopen(range_path, L"r");
    if (!file) return 0;
    unsigned long long address, size;
    size_t used = 0;
    int parsed;
    while ((parsed = fscanf(file, "%llx %llx", &address, &size)) == 2) {
        if (used == sizeof images / sizeof *images || address < base || address < lo || address >= hi ||
            address - base >= span || size > span - (address - base) || size > hi - address ||
            !size || (address & 3) || (size & 3)) { fclose(file); return 0; }
        images[used++] = (SnxCodeImage){.image = (const unsigned char *)image + address - base,
            .base = address, .image_size = size, .text_size = size};
    }
    fclose(file);
    if (parsed != EOF || !used) return 0;
    SnxJitConfig config = {0};
    config.images = images;
    config.image_count = used;
    config.dispatch = (GuestFn *)dispatch;
    config.code_lo = lo;
    config.code_hi = hi;
    config.aot_addresses = addresses;
    config.aot_functions = (const GuestFn *)functions;
    config.aot_count = count;
    config.features = SNX_A64_TARGET_ANDROID;
    config.threads = 1;
    config.opt = '1';
    char error[512] = {0};
    service = snx_jit_service_new(&config, error, sizeof error);
    if (!service) fprintf(stderr, "audit JIT initialization: %s\n", error);
    return service != NULL;
}

__declspec(dllexport) void *audit_jit_lookup(uint64_t pc)
{
    return service ? (void *)snx_jit_wait(service, pc) : NULL;
}

__declspec(dllexport) void audit_jit_close(void)
{
    if (service) snx_jit_service_free(service);
    service = NULL;
}

static void test_svc(CPU *cpu, uint32_t imm) { (void)imm; cpu->x[0] = 0; }
static void test_undef(CPU *cpu, uint64_t pc, uint32_t word) { (void)pc; (void)word; cpu->x[0] = 0; }
static void test_brk(CPU *cpu, uint64_t pc, uint32_t imm) { test_undef(cpu, pc, imm); }

/* The same dispatch table must start empty, then contain an executable lazy
 * destination whose actual return value is checked. No guest assets needed. */
__declspec(dllexport) int audit_jit_selftest(void)
{
    uint32_t code[] = {0xd2800540, 0xd65f03c0}; /* mov x0,#42; ret */
    GuestFn dispatch[2] = {0};
    SnxCodeImage module = {.image = (const unsigned char *)code, .image_size = sizeof code,
        .base = 0x1000, .text_size = sizeof code};
    SnxJitConfig config = {.images = &module, .image_count = 1, .dispatch = dispatch,
        .code_lo = 0x1000, .code_hi = 0x1008, .features = SNX_A64_TARGET_ANDROID, .threads = 1, .opt = '1'};
    char error[512] = {0};
    SnxJitService *test = snx_jit_service_new(&config, error, sizeof error);
    if (!test) { fprintf(stderr, "%s\n", error); return 0; }
    int empty = dispatch[0] == NULL;
    GuestFn fn = snx_jit_wait(test, 0x1000);
    RtAPI runtime;
    snx_runtime_defaults(&runtime);
    runtime.svc = test_svc; runtime.undef = test_undef; runtime.brk = test_brk;
    CPU cpu = {0};
    cpu.mem = (void *)((uintptr_t)code - 0x1000);
    cpu.rt = &runtime; cpu.disp = dispatch; cpu.code_lo = 0x1000; cpu.code_hi = 0x1008;
    if (fn) fn(&cpu, 0x1000);
    int passed = empty && fn && dispatch[0] && cpu.x[0] == 42 && cpu.pc == 0;
    snx_jit_service_free(test);
    return passed;
}
