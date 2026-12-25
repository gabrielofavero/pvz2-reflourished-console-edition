/* Silent native regression test for the Xbox block compiler. SPDX-License-Identifier: MIT */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../xbox/host/guest_jit.h"
#include "../xbox/host/snx_offsets.h"
#include "../xbox/host/guest_pcs.h"
#include "jit_ranges.h"

static constexpr uint64_t base = SNX_GUEST_IMAGE_BASE;
static constexpr uint64_t end = base + SNX_GUEST_IMAGE_SPAN;
static constexpr uint64_t start = 0x5a00015ab01cull;
static constexpr uint64_t sentinel = 0xdeadbeef0ull;
static uint64_t last_target;

static void aot(void *cpu, uint64_t pc)
{
    last_target = pc;
    auto *x = static_cast<uint64_t *>(cpu);
    x[SNX_CPU_PC / 8] = x[30];
}

static void check(bool passed, const char *name)
{
    if (!passed) {
        fprintf(stderr, "JIT failure: %s\n", name);
        exit(1);
    }
}

int wmain(int argc, wchar_t **argv)
{
    if (argc != 2) return 2;
    FILE *file = _wfopen(argv[1], L"rb");
    if (!file) return 2;
    std::vector<uint8_t> image(SNX_GUEST_IMAGE_SPAN + 1024);
    check(fread(image.data(), 1, SNX_GUEST_IMAGE_SPAN, file) == SNX_GUEST_IMAGE_SPAN, "image");
    fclose(file);
    std::vector<void *> dispatch(image.size() / 4);
    auto set_aot = [&](uint64_t pc) { dispatch[(pc - base) / 4] = reinterpret_cast<void *>(aot); };
    auto *x = static_cast<uint64_t *>(calloc(1, SNX_CPU_SIZE));
    x[SNX_CPU_MEM / 8] = reinterpret_cast<uint64_t>(image.data()) - base;
    jit_failure failure{};
    check(guest_jit_open(image.data(), base, image.size(), dispatch.data(), base, end, L"."), "open");
    auto run = [&](uint64_t pc) {
        x[30] = sentinel;
        check(guest_jit_run(x, pc, failure), "dispatch");
        check(x[SNX_CPU_PC / 8] == sentinel, "return PC");
    };
    check(!guest_jit_run(x, base, failure) && failure.pc == base, "ELF header rejected");
    check(!guest_jit_run(x, start + 1, failure) && failure.pc == start + 1, "unaligned PC rejected");
    check(!guest_jit_run(x, end, failure) && failure.pc == end, "out-of-range PC rejected");
    // Previously missing targets in the baked R02 libraries. Only their
    // outgoing calls and branches are stubbed. No game state or audio is loaded.
    if (!strcmp(jit_image_hash, "0bb69d3b6b64997041ce16a8da4eba59a48036d272fb3b6b4668dc354ad65f7b")) {
        set_aot(0x5a0002b9bf84ull);
        auto *flags = reinterpret_cast<uint32_t *>(x + SNX_CPU_PC / 8 + 1);
        set_aot(0x5a0002b9bf18ull);
        for (unsigned zero = 0; zero < 2; ++zero) {
            flags[1] = zero;
            run(0x5a0002b9bf28ull);
            check(last_target == (zero ? 0x5a0002b9bf84ull : 0x5a0002b9bf18ull), "B.NE");
        }
        const uint64_t data = end;
        uint64_t *scratch = reinterpret_cast<uint64_t *>(image.data() + image.size() - 1024);
        x[19] = data;
        x[20] = data + 64;
        x[22] = data + 128;
        x[31] = data + 256;
        scratch[21] = scratch[33] = 71;
        scratch[41] = sentinel;
        x[12] = data;
        x[13] = data + 64;
        x[14] = 2;
        scratch[1] = 13;
        dispatch[(0x5a0002b9bf18ull - base) / 4] = nullptr;
        run(0x5a0002b9bf18ull);
        check(x[14] == 0 && scratch[9] == 13 && last_target == 0x5a0002b9bf84ull, "indexed loop");
        x[8] = 0x100000030ull;
        run(start);
        check(scratch[5] == 49 && x[31] == data + 336 && x[30] == sentinel, "ORR, store, compare, restore");
        x[19] = data;
        x[20] = data + 64;
        x[31] = data + 256;
        set_aot(0x5a0000ac26c4ull);
        set_aot(0x5a00016951c8ull);
        set_aot(0x5a00015ab010ull);
        x[30] = sentinel;
        check(guest_jit_run(x, 0x5a00015aaf88ull, failure), "direct calls");
        check(last_target == 0x5a00015ab010ull && x[0] == data + 80 && x[1] == x[31], "call arguments");
        scratch[0] = data;
        scratch[112] = 0x5a0000ac26c4ull;
        set_aot(0x5a000106b41cull);
        check(guest_jit_run(x, 0x5a000106b408ull, failure), "indirect call");
        check(last_target == 0x5a000106b41cull && x[0] == data && !x[1], "BLR continuation");

        // The gameplay switch must be covered by AOT. If reached by the
        // integer JIT, report the conversion after ADD and discard the block.
        x[8] = 7;
        x[10] = 3;
        check(!guest_jit_run(x, 0x5a0000fe4508ull, failure) &&
              failure.pc == 0x5a0000fe450cull && failure.instruction == 0x1e220101 &&
              x[8] == 7, "gameplay SCVTF diagnosis");
        puts("R02 JIT targets PASS");
    }
    // Keep synthetic cases independent of the exact game version.
    const uint64_t pc = jit_ranges[0].begin;
    uint32_t *words = reinterpret_cast<uint32_t *>(image.data() + pc - base);
    words[0] = 0xd2800540; // MOV X0, #42
    words[1] = 0xd65f03c0; // RET
    words[2] = 0xffffffff;
    run(pc);
    check(x[0] == 42, "translated constant");
    run(pc);
    check(!guest_jit_run(x, pc + 8, failure) && failure.pc == pc + 8 &&
          failure.instruction == words[2], "unknown instruction");
    guest_jit_close();
    free(x);
    puts("JIT PASS");
    return 0;
}


