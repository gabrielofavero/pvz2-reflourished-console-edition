/* Silent native regression test for the Xbox block compiler. SPDX-License-Identifier: GPL-2.0-only */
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

        // The board transition's missing case sets the state to 2 and then
        // rejoins the ahead-of-time code at the switch's default destination.
        set_aot(0x5a000090062cull);
        x[19] = data;
        x[8] = 1;
        run(0x5a0000900624ull);
        check(scratch[15] == 2 && x[8] == 2 && last_target == 0x5a000090062cull,
              "board transition fallback");

        // Reproduce the logged Modern Day case with its ADD and SCVTF both
        // missing from dispatch. Only the real AOT join is stubbed.
        set_aot(0x5a0000fe4524ull);
        x[8] = 7;
        x[10] = 3;
        run(0x5a0000fe4508ull);
        uint64_t value;
        memcpy(&value, reinterpret_cast<uint8_t *>(x) + SNX_CPU_V + 16, sizeof value);
        check(x[8] == 10 && value == 0x41200000 && last_target == 0x5a0000fe4524ull,
              "Modern Day SCVTF fallback");
        puts("R02 JIT targets PASS");
    }
    auto *state = reinterpret_cast<uint8_t *>(x);
    auto *scratch = reinterpret_cast<uint64_t *>(image.data() + SNX_GUEST_IMAGE_SPAN);
    constexpr uint64_t payload = 0x7ff8001200000034ull;
    if (!strcmp(jit_image_hash, "3f50599377260a5ce1e6f5176a74ee837af27ab33526f5b1ac9a062797971388")) {
        // Enter the missing gameplay case at its first instruction and stub
        // its virtual call and the translated continuation.
        constexpr uint64_t entry = 0x5a000108b42cull, resume = 0x5a000108b448ull;
        set_aot(start);
        set_aot(resume);
        x[19] = end + 64;
        x[31] = end;
        scratch[8] = end + 128;
        scratch[(128 + 0x250) / 8] = start;
        memcpy(state + SNX_CPU_V + 8 * 16, &payload, sizeof payload);
        x[30] = sentinel;
        check(guest_jit_run(x, entry, failure), "gameplay switch dispatch");
        check(scratch[2] == payload && x[0] == x[19] && !x[1] && x[8] == end + 24 &&
              last_target == resume, "gameplay switch spill and virtual call");
    }
    if (!strcmp(jit_image_hash, "1abdb69362b91ae567eb1560fe9c802717e239dcea48558b276727dbd3b1fbc6")) {
        // The crashing block starts with CMP W8, #5 followed by CSET W1, EQ.
        // Leave this block out of dispatch and stub only the callee and resume.
        constexpr uint64_t entry = 0x5a0000942050ull, resume = 0x5a0000942064ull;
        set_aot(0x5a0000943670ull);
        set_aot(resume);
        auto *flags = reinterpret_cast<uint32_t *>(state + SNX_CPU_PC + 8);
        for (uint64_t selector : {4ull, 5ull, 8ull}) {
            x[8] = selector;
            x[1] = sentinel;
            x[19] = end;
            x[26] = 2;
            scratch[0x5c / 8] = 0;
            check(guest_jit_run(x, entry, failure), "level transition CSET fallback");
            check(x[0] == end && x[1] == unsigned(selector == 5) &&
                  scratch[0x5c / 8] == (2ull << 32) && last_target == resume,
                  "level transition arguments and state");
            check(flags[0] == unsigned(selector < 5) && flags[1] == unsigned(selector == 5) &&
                  flags[2] == unsigned(selector >= 5) && !flags[3], "CSET preserves CMP flags");
        }
    }
    // Keep synthetic cases independent of the exact game version.
    const uint64_t pc = jit_ranges[0].begin;
    uint32_t *words = reinterpret_cast<uint32_t *>(image.data() + pc - base);
    words[0] = 0xd2800540; // MOV X0, #42
    words[1] = 0xd65f03c0; // RET
    words[2] = 0xffffffff;
    words[3] = 0x1e220003; // SCVTF S3, W0
    words[4] = 0xd65f03c0;
    words[5] = 0x1e2203e3; // SCVTF S3, WZR
    words[6] = 0xd65f03c0;
    words[7] = 0xfd000be8; // STR D8, [SP, #16]
    words[8] = 0xfd400bff; // LDR D31, [SP, #16]
    words[9] = 0xd65f03c0;
    run(pc);
    check(x[0] == 42, "translated constant");
    run(pc);
    check(!guest_jit_run(x, pc + 8, failure) && failure.pc == pc + 8 &&
          failure.instruction == words[2], "unknown instruction");
    auto *flags = reinterpret_cast<uint32_t *>(state + SNX_CPU_PC + 8);
    constexpr uint64_t lhs = 0x123456789abcdef0ull, rhs = ~0ull;
    struct Selection {
        uint32_t instruction;
        uint64_t equal, unequal;
    };
    unsigned slot = 10;
    x[0] = lhs;
    x[2] = rhs;
    x[31] = sentinel;
    for (const auto &sample : {
             Selection{0x1a820003, lhs, rhs},     // CSEL W3, W0, W2, EQ
             Selection{0x1a821403, 0, lhs},       // CSINC W3, W0, W2, NE
             Selection{0x5a820003, lhs, 0},       // CSINV W3, W0, W2, EQ
             Selection{0x5a820403, lhs, 1},       // CSNEG W3, W0, W2, EQ
             Selection{0x1a9f17e3, 1, 0},         // CSET W3, EQ
             Selection{0x5a9f13e3, ~0ull, 0},     // CSETM W3, EQ
             Selection{0x1a9f17ff, sentinel, sentinel}, // CSINC WZR, WZR, WZR, NE
         }) {
        for (unsigned wide : {0u, 1u}) {
            words[slot] = sample.instruction | (wide << 31);
            words[slot + 1] = 0xd65f03c0; // RET
            for (unsigned zero : {0u, 1u}) {
                flags[0] = flags[2] = flags[3] = 1;
                flags[1] = zero;
                x[3] = sentinel;
                run(pc + slot * 4);
                const uint64_t expected = zero ? sample.equal : sample.unequal;
                const bool discarded = (sample.instruction & 31) == 31;
                check(x[3] == (wide || discarded ? expected : uint32_t(expected)) &&
                      x[31] == sentinel, "conditional select result and register width");
                check(flags[0] == 1 && flags[1] == zero && flags[2] == 1 && flags[3] == 1,
                      "conditional select preserves NZCV");
            }
            slot += 2;
        }
    }
    words[slot] = 0x1a820803; // Reserved conditional-select encoding.
    check(!guest_jit_run(x, pc + slot * 4, failure) && failure.instruction == words[slot],
          "reserved conditional select rejected");
    x[31] = end;
    scratch[1] = scratch[3] = sentinel;
    memcpy(state + SNX_CPU_V + 8 * 16, &payload, sizeof payload);
    memset(state + SNX_CPU_V + 31 * 16, 0xff, 16);
    run(pc + 28);
    uint64_t loaded[2];
    memcpy(loaded, state + SNX_CPU_V + 31 * 16, sizeof loaded);
    check(scratch[1] == sentinel && scratch[2] == payload && scratch[3] == sentinel &&
          loaded[0] == payload && !loaded[1], "D register spill and reload");
    constexpr unsigned fpcr_offset = SNX_CPU_TPIDR - 8, fpsr_offset = fpcr_offset + 4;
    struct Conversion {
        uint32_t input, rounding, result, fpsr;
    };
    for (const auto &sample : {
             Conversion{0x80000000, 0, 0xcf000000, 1},  // INT32_MIN is exact.
             Conversion{0x7fffffff, 0, 0x4f000000, 17}, // Rounding carries into the exponent.
             Conversion{0x01000001, 0, 0x4b800000, 17}, // Nearest even.
             Conversion{0x01000003, 0, 0x4b800002, 17},
             Conversion{0x01000001, 1, 0x4b800001, 17}, // Toward +infinity.
             Conversion{0xfeffffff, 1, 0xcb800000, 17},
             Conversion{0xfeffffff, 2, 0xcb800001, 17}, // Toward -infinity.
             Conversion{0x01000001, 2, 0x4b800000, 17},
             Conversion{0xfeffffff, 3, 0xcb800000, 17}, // Toward zero.
         }) {
        const uint32_t fpcr = sample.rounding << 22;
        uint32_t fpsr = 1;
        memcpy(state + fpcr_offset, &fpcr, sizeof fpcr);
        memcpy(state + fpsr_offset, &fpsr, sizeof fpsr);
        memset(state + SNX_CPU_V + 3 * 16, 0xff, 16);
        x[0] = 0x89abcdef00000000ull | sample.input;
        run(pc + 12);
        uint64_t vector[2];
        memcpy(vector, state + SNX_CPU_V + 3 * 16, sizeof vector);
        memcpy(&fpsr, state + fpsr_offset, sizeof fpsr);
        check(vector[0] == sample.result && !vector[1] && fpsr == sample.fpsr,
              "SCVTF result, cleared vector lanes and sticky FPSR");
    }
    x[31] = 17;
    run(pc + 20);
    uint64_t zero[2];
    memcpy(zero, state + SNX_CPU_V + 3 * 16, sizeof zero);
    check(!zero[0] && !zero[1], "SCVTF reads WZR");
    guest_jit_close();
    free(x);
    puts("JIT PASS");
    return 0;
}


