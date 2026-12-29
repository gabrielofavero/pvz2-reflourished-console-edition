/* Lightweight ARM64 to x64 block compiler for missing ScarletNX dispatch entries.
 * SPDX-License-Identifier: GPL-2.0-only */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <intrin.h>
#include <initializer_list>
#include "guest_jit.h"
#include "snx_offsets.h"
#include "jit_ranges.h"

namespace {
static_assert(SNX_CPU_ABI == 18 && SNX_CPU_PC == 256 && SNX_CPU_MEM == 848);
constexpr unsigned n = SNX_CPU_PC + 8, z = n + 4, carry = z + 4, overflow = carry + 4;
static_assert(overflow + 4 == SNX_CPU_V);
constexpr unsigned fpcr_offset = SNX_CPU_V + 32 * 16, fpsr_offset = fpcr_offset + 4;
static_assert(fpsr_offset + 4 == SNX_CPU_TPIDR);

enum class Exit { branch, call, ret };
using BlockFn = uint64_t (*)(void *);
using GuestFn = void (*)(void *, uint64_t);

struct Block {
    uint64_t pc;
    BlockFn execute;
    Exit exit;
    uint64_t resume;
    uint32_t signed_to_single;
};

struct Cache {
    const uint8_t *image;
    uint64_t base, lo, hi;
    void **dispatch;
    FILE *log;
    bool ready;
    unsigned count;
    Block blocks[2048];
};

Cache cache;
SRWLOCK lock = SRWLOCK_INIT;

bool valid(uint64_t pc)
{
    return pc >= cache.lo && pc < cache.hi && !(pc & 3);
}

const jit_range *section(uint64_t pc)
{
    if (!valid(pc)) return nullptr;
    for (const auto &range : jit_ranges)
        if (pc >= range.begin && pc < range.end) return &range;
    return nullptr;
}

int64_t sign_extend(uint64_t value, unsigned bits)
{
    const uint64_t sign = 1ull << (bits - 1);
    return static_cast<int64_t>((value ^ sign) - sign);
}

void convert_signed_to_single(void *cpu, uint32_t instruction)
{
    auto *state = static_cast<uint8_t *>(cpu);
    const unsigned source = (instruction >> 5) & 31, destination = instruction & 31;
    uint32_t value = 0;
    if (source != 31) memcpy(&value, state + source * 8, sizeof value);
    const bool negative = (value >> 31) != 0;
    const uint32_t magnitude = negative ? 0u - value : value;
    uint64_t vector[2]{};
    unsigned long exponent;
    if (_BitScanReverse(&exponent, magnitude)) {
        // Round the integer significand in the guest's FP mode, independently of MXCSR.
        uint32_t significand;
        if (exponent <= 23) {
            significand = magnitude << (23 - exponent);
        } else {
            const unsigned shift = exponent - 23;
            significand = magnitude >> shift;
            const uint32_t remainder = magnitude & ((1u << shift) - 1);
            if (remainder) {
                uint32_t fpcr, fpsr;
                memcpy(&fpcr, state + fpcr_offset, sizeof fpcr);
                memcpy(&fpsr, state + fpsr_offset, sizeof fpsr);
                const unsigned rounding = (fpcr >> 22) & 3;
                const uint32_t halfway = 1u << (shift - 1);
                const bool nearest_up = remainder > halfway || (remainder == halfway && (significand & 1));
                significand += (rounding == 0 && nearest_up) || (rounding == 1 && !negative) ||
                               (rounding == 2 && negative);
                fpsr |= 1u << 4; // IXC is sticky.
                memcpy(state + fpsr_offset, &fpsr, sizeof fpsr);
            }
        }
        // Adding the leading 1 advances the biased exponent, as does a rounding carry.
        vector[0] = (value & 0x80000000u) | (((exponent + 126u) << 23) + significand);
    }
    memcpy(state + SNX_CPU_V + destination * sizeof vector, vector, sizeof vector);
}

// Windows x64 leaf functions. RCX holds CPU*, RAX and RDX are operands,
// R8 and R9 are scratch. No stack or nonvolatile register changes.
struct Code {
    uint8_t data[4096];
    unsigned size = 0;

    void emit(std::initializer_list<uint8_t> bytes)
    {
        for (uint8_t byte : bytes) data[size++] = byte;
    }

    void word(uint32_t value)
    {
        memcpy(data + size, &value, 4);
        size += 4;
    }

    void constant(uint64_t value, bool rhs = false)
    {
        emit({0x48, uint8_t(rhs ? 0xba : 0xb8)});
        memcpy(data + size, &value, 8);
        size += 8;
    }

    void load(unsigned reg, bool rhs = false, bool sp = false)
    {
        if (reg == 31 && !sp) {
            emit(rhs ? std::initializer_list<uint8_t>{0x31, 0xd2} :
                       std::initializer_list<uint8_t>{0x31, 0xc0});
            return;
        }
        emit({0x48, 0x8b, uint8_t(rhs ? 0x91 : 0x81)});
        word(reg * 8);
    }

    void store(unsigned reg, bool sp = false)
    {
        if (reg == 31 && !sp) return;
        emit({0x48, 0x89, 0x81});
        word(reg * 8);
    }

    void save_flags(bool subtract)
    {
        // SETcc writes the low byte of each 0/1 field, preserving x64 flags.
        for (unsigned i = 0; i < 4; ++i) {
            const uint8_t conditions[] = {0x98, 0x94, uint8_t(subtract ? 0x93 : 0x92), 0x90};
            emit({0x0f, conditions[i], 0x81});
            word(n + i * 4);
        }
    }

    void shift(bool wide, unsigned kind, unsigned amount)
    {
        if (!amount) return;
        const uint8_t ops[] = {0xe2, 0xea, 0xfa, 0xca}; // shl, shr, sar, ror RDX
        if (wide) emit({0x48});
        emit({0xc1, ops[kind], uint8_t(amount)});
    }

    void condition(unsigned cond)
    {
        // EAX = ConditionHolds(NZCV). All four fields are canonical booleans.
        const unsigned first[] = {z, carry, n, overflow, carry, n, n};
        if (cond >= 14) {
            constant(1);
            return;
        }
        emit({0x8b, 0x81});
        word(first[cond >> 1]);
        if (cond >= 10) {
            emit({0x33, 0x81});
            word(overflow);
            emit({0x83, 0xf0, 1});
        }
        if (cond == 8 || cond == 9 || cond == 12 || cond == 13) {
            emit({0x8b, 0x91});
            word(z);
            emit({0x83, 0xf2, 1, 0x21, 0xd0});
        }
        if (cond & 1) emit({0x83, 0xf0, 1});
    }

    void choose(uint64_t target, uint64_t fallthrough, bool nonzero)
    {
        // MOV imm64 leaves the condition flags intact. CMOV selects the next PC.
        constant(fallthrough);
        constant(target, true);
        emit({0x48, 0x0f, uint8_t(nonzero ? 0x45 : 0x44), 0xc2});
    }

    void address(unsigned reg, int offset)
    {
        load(reg, false, true);
        if (offset) {
            emit({0x48, 0x05});
            word(offset);
        }
        emit({0x48, 0x03, 0x81});
        word(SNX_CPU_MEM);
        emit({0x49, 0x89, 0xc0}); // r8 = host address
    }

    void transfer(unsigned reg, unsigned width, bool read, unsigned offset = 0)
    {
        // [r8 + disp8]. Narrow loads zero-extend to the full guest X register.
        if (!read) load(reg);
        if (width == 2 && !read) emit({0x66});
        emit({uint8_t(width == 8 ? 0x49 : 0x41)});
        if (read && width <= 2) emit({0x0f, uint8_t(width == 1 ? 0xb6 : 0xb7)});
        else emit({uint8_t(read ? 0x8b : width == 1 ? 0x88 : 0x89)});
        emit({0x40, uint8_t(offset)});
        if (read) store(reg);
    }
};

bool logical_mask(uint32_t insn, uint64_t &mask)
{
    const unsigned width = insn >> 31 ? 64 : 32;
    if (width == 32 && (insn & (1 << 22))) return false;
    const unsigned encoded = ((insn >> 16) & 64) | (~(insn >> 10) & 63);
    unsigned size = 1;
    while (size * 2 <= encoded) size *= 2;
    const unsigned ones = ((insn >> 10) & (size - 1)) + 1;
    const unsigned rotate = (insn >> 16) & (size - 1);
    if (size < 2 || size > width || ones == size) return false;
    const uint64_t bits = (1ull << ones) - 1;
    const uint64_t element = rotate ? (bits >> rotate) | (bits << (size - rotate)) : bits;
    mask = 0;
    for (unsigned i = 0; i < width; i += size) mask |= element << i;
    return true;
}

bool arithmetic(Code &code, uint32_t w)
{
    const unsigned rd = w & 31, rn = (w >> 5) & 31, rm = (w >> 16) & 31;
    const bool wide = w >> 31;
    const unsigned op = (w >> 29) & 3;
    const unsigned shift = (w >> 22) & 3, amount = (w >> 10) & 63;
    const bool immediate = (w & 0x1f800000) == 0x11000000;
    const bool add_sub = immediate || (w & 0x1f200000) == 0x0b000000;
    const bool logical = (w & 0x1f000000) == 0x0a000000;
    const bool bitmask = (w & 0x1f800000) == 0x12000000;
    if (!add_sub && !logical && !bitmask) return false;
    const bool flags = add_sub ? (op & 1) != 0 : op == 3;
    code.load(rn, false, immediate);
    if (immediate) {
        code.constant(((w >> 10) & 4095) << ((w & (1 << 22)) ? 12 : 0), true);
    } else if (bitmask) {
        uint64_t mask;
        if (!logical_mask(w, mask)) return false;
        code.constant(mask, true);
    } else {
        if ((!wide && amount >= 32) || (add_sub && shift == 3)) return false;
        code.load(rm, true);
        code.shift(wide, shift, amount);
        if (logical && (w & (1 << 21))) code.emit({0x48, 0xf7, 0xd2}); // invert RDX
    }
    const uint8_t operations[] = {0x21, 0x09, 0x31, 0x21}; // AND, OR, XOR, ANDS
    const bool subtract = add_sub && (op & 2);
    if (wide) code.emit({0x48});
    code.emit({uint8_t(add_sub ? (subtract ? 0x29 : 0x01) : operations[op]), 0xd0});
    if (flags) code.save_flags(subtract);
    code.store(rd, (immediate || bitmask) && !flags);
    return true;
}

bool move(Code &code, uint32_t w)
{
    const unsigned rd = w & 31, op = (w >> 29) & 3;
    const bool wide = w >> 31;
    if ((w & 0x1f800000) == 0x12800000) {
        const unsigned shift = ((w >> 21) & 3) * 16;
        if (op == 1 || (!wide && shift >= 32)) return false;
        uint64_t value = uint64_t((w >> 5) & 65535) << shift;
        if (op == 0) value = ~value;
        if (op == 3) {
            code.load(rd);
            code.constant(~(0xffffull << shift), true);
            code.emit({0x48, 0x21, 0xd0});
            code.constant(value, true);
            code.emit({0x48, 0x09, 0xd0});
        } else {
            code.constant(value);
        }
        if (!wide) code.emit({0x89, 0xc0});
        code.store(rd);
        return true;
    }
    if ((w & 0x1f800000) != 0x13000000 || op == 1 || op == 3 || ((w >> 22) & 1) != unsigned(wide))
        return false;
    const unsigned width = wide ? 64 : 32, immr = (w >> 16) & 63, imms = (w >> 10) & 63;
    if (immr >= width || imms >= width) return false;
    const unsigned count = imms >= immr ? imms - immr + 1 : imms + 1;
    const unsigned left = imms < immr ? width - immr : 0;
    code.load((w >> 5) & 31, true);
    if (imms >= immr) code.shift(wide, 1, immr);
    code.shift(wide, 0, width - count);
    code.shift(wide, op == 0 ? 2 : 1, width - count - left);
    if (!wide) code.emit({0x89, 0xd2});
    code.emit({0x48, 0x89, 0xd0});
    code.store(rd);
    return true;
}

bool conditional_select(Code &code, uint32_t w)
{
    if ((w & 0x3fe00800) != 0x1a800000) return false; // CSEL, CSINC, CSINV, CSNEG
    const bool wide = w >> 31;
    const bool invert = (w & (1u << 30)) != 0;
    const bool increment = (w & (1u << 10)) != 0;

    code.condition((w >> 12) & 15);
    code.emit({0x41, 0x89, 0xc0}); // mov r8d, eax
    code.load((w >> 16) & 31);
    // Apply the operation only to the operand selected when the condition is false.
    if (invert || increment) {
        if (wide) code.emit({0x48});
        if (invert) code.emit({0xf7, uint8_t(increment ? 0xd8 : 0xd0)}); // neg / not
        else code.emit({0xff, 0xc0}); // inc
    } else if (!wide) {
        code.emit({0x89, 0xc0}); // Zero-extend the W register result.
    }
    code.load((w >> 5) & 31, true);
    code.emit({0x45, 0x85, 0xc0}); // test r8d, r8d
    if (wide) code.emit({0x48});
    code.emit({0x0f, 0x45, 0xc2}); // cmovnz EAX/RAX, EDX/RDX
    code.store(w & 31);
    return true;
}

bool memory(Code &code, uint32_t w)
{
    const unsigned rt = w & 31, rn = (w >> 5) & 31;
    const bool read = (w & (1 << 22)) != 0;
    if ((w & 0xff800000) == 0xfd000000) { // LDR/STR Dt, [Xn|SP, #imm]
        code.address(rn, int(((w >> 10) & 4095) * 8));
        const unsigned lane = SNX_CPU_V + rt * 16;
        if (read) {
            code.emit({0x49, 0x8b, 0x00}); // mov rax, [r8]
            code.emit({0x48, 0x89, 0x81}); // mov [rcx + lane], rax
            code.word(lane);
            code.emit({0x48, 0xc7, 0x81}); // clear the upper 64 bits
            code.word(lane + 8);
            code.word(0);
        } else {
            code.emit({0x48, 0x8b, 0x81}); // mov rax, [rcx + lane]
            code.word(lane);
            code.emit({0x49, 0x89, 0x00}); // mov [r8], rax
        }
        return true;
    }
    if ((w & 0x3fa00c00) == 0x38200800) {
        // Register-offset transfers. UXTW, LSL, SXTW and SXTX are the
        // valid index extensions for this addressing mode.
        const unsigned option = (w >> 13) & 7;
        if (!(option & 2)) return false;
        code.address(rn, 0);
        code.load((w >> 16) & 31, true);
        if (option == 2) code.emit({0x89, 0xd2});
        if (option == 6) code.emit({0x48, 0x63, 0xd2});
        if (w & (1 << 12)) code.shift(true, 0, w >> 30);
        code.emit({0x49, 0x01, 0xd0}); // add r8, rdx
        code.transfer(rt, 1u << (w >> 30), read);
        return true;
    }
    if ((w & 0x3f800000) == 0x39000000 || (w & 0x3fa00c00) == 0x38000000) {
        const unsigned width = 1u << (w >> 30);
        const int offset = (w & (1 << 24)) ? int(((w >> 10) & 4095) * width) :
            int(sign_extend((w >> 12) & 511, 9));
        code.address(rn, offset);
        code.transfer(rt, width, read);
        return true;
    }
    if ((w & 0x7e000000) != 0x28000000 || !(w & (3 << 23))) return false;
    const unsigned width = w >> 31 ? 8 : 4, rt2 = (w >> 10) & 31;
    const unsigned mode = (w >> 23) & 3;
    const int offset = int(sign_extend((w >> 15) & 127, 7)) * int(width);
    if ((read && rt == rt2) || (mode != 2 && rn != 31 && (rn == rt || rn == rt2))) return false;
    code.address(rn, mode == 1 ? 0 : offset);
    code.transfer(rt, width, read);
    code.transfer(rt2, width, read, width);
    if (mode != 2) {
        code.load(rn, false, true);
        code.emit({0x48, 0x05});
        code.word(offset);
        code.store(rn, true);
    }
    return true;
}

bool branch(Code &code, Block &block, uint64_t pc, uint32_t w)
{
    const unsigned reg = (w >> 5) & 31;
    if ((w & 0x7c000000) == 0x14000000) {
        if (w >> 31) block.exit = Exit::call;
        code.constant(pc + sign_extend(w & 0x3ffffff, 26) * 4);
    } else if ((w & 0xfffffc1f) == 0xd61f0000 || (w & 0xfffffc1f) == 0xd63f0000 ||
               (w & 0xfffffc1f) == 0xd65f0000) {
        if (reg == 31) return false;
        if (w & 0x400000) block.exit = Exit::ret;
        else if (w & 0x200000) block.exit = Exit::call;
        code.load(reg);
    } else if ((w & 0xff000010) == 0x54000000) {
        code.condition(w & 15);
        code.emit({0x85, 0xc0});
        code.choose(pc + sign_extend((w >> 5) & 0x7ffff, 19) * 4, pc + 4, true);
    } else if ((w & 0x7e000000) == 0x34000000 || (w & 0x7e000000) == 0x36000000) {
        code.load(w & 31);
        const bool test_bit = (w & 0x02000000) != 0;
        if (test_bit) {
            const unsigned bit = (w >> 31) * 32 + ((w >> 19) & 31);
            code.constant(1ull << bit, true);
            code.emit({0x48, 0x85, 0xd0});
        } else {
            if (w >> 31) code.emit({0x48});
            code.emit({0x85, 0xc0});
        }
        const unsigned bits = test_bit ? 14 : 19;
        code.choose(pc + sign_extend((w >> 5) & ((1u << bits) - 1), bits) * 4, pc + 4,
                    (w & (1 << 24)) != 0);
    } else {
        return false;
    }
    block.resume = pc + 4;
    return true;
}

BlockFn publish(const Code &code, jit_failure &failure)
{
    void *memory = VirtualAllocFromApp(nullptr, sizeof code.data, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!memory) {
        failure.error = GetLastError();
        failure.reason = "VirtualAllocFromApp";
        return nullptr;
    }
    memcpy(memory, code.data, code.size);
    DWORD previous;
    if (!VirtualProtectFromApp(memory, sizeof code.data, PAGE_EXECUTE_READ, &previous)) {
        failure.error = GetLastError();
        failure.reason = "VirtualProtectFromApp";
        VirtualFree(memory, 0, MEM_RELEASE);
        return nullptr;
    }
    if (!FlushInstructionCache(GetCurrentProcess(), memory, code.size)) {
        failure.error = GetLastError();
        failure.reason = "FlushInstructionCache";
        VirtualFree(memory, 0, MEM_RELEASE);
        return nullptr;
    }
    return reinterpret_cast<BlockFn>(memory);
}

bool probe()
{
    // Check the console's actual permission to run a generated leaf function.
    Code code;
    code.constant(42);
    code.emit({0xc3});
    jit_failure failure{};
    BlockFn fn = publish(code, failure);
    if (!fn) return false;
    bool ok = false;
    __try {
        ok = fn(nullptr) == 42;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    VirtualFree(reinterpret_cast<void *>(fn), 0, MEM_RELEASE);
    return ok;
}

bool compile(Block &block, uint64_t pc, jit_failure &failure)
{
    const auto *range = section(pc);
    if (!range) {
        failure.reason = "outside executable sections";
        return false;
    }
    Code code;
    block.pc = pc;
    block.exit = Exit::branch;
    unsigned instructions = 0;
    for (; instructions < 48 && pc < range->end; ++instructions, pc += 4) {
        if (pc >= cache.hi || (instructions && cache.dispatch[(pc - cache.lo) / 4])) break;
        uint32_t w;
        memcpy(&w, cache.image + (pc - cache.base), 4);
        if (branch(code, block, pc, w)) {
            ++instructions;
            break;
        }
        if ((w & 0xfffffc00) == 0x1e220000) { // SCVTF Sd, Wn
            // Finish in the dispatcher so the generated function stays a leaf.
            block.signed_to_single = w;
            block.resume = pc + 4;
            code.constant(block.resume);
            ++instructions;
            break;
        }
        if ((w & 0x1f000000) == 0x10000000) {
            const int64_t delta = sign_extend(((w >> 5) & 0x7ffff) * 4 + ((w >> 29) & 3), 21);
            code.constant(w >> 31 ? (pc & ~4095ull) + delta * 4096 : pc + delta);
            code.store(w & 31);
        } else if (w != 0xd503201f && !arithmetic(code, w) && !move(code, w) &&
                   !conditional_select(code, w) && !memory(code, w)) {
            failure = {pc, "unsupported instruction", w, 0};
            return false;
        }
    }
    if (!instructions) {
        failure.reason = "empty block";
        return false;
    }
    if (!block.resume) code.constant(pc);
    code.emit({0xc3});
    block.execute = publish(code, failure);
    if (!block.execute) return false;
    if (cache.log) {
        fprintf(cache.log, "pc=0x%llx instructions=%u bytes=%u\n", block.pc, instructions, code.size);
        fflush(cache.log);
    }
    return true;
}

const Block *resolve(uint64_t pc, jit_failure &failure)
{
    AcquireSRWLockExclusive(&lock);
    const Block *result = nullptr;
    for (unsigned i = 0; i < cache.count; ++i) {
        if (cache.blocks[i].pc == pc) {
            result = &cache.blocks[i];
            break;
        }
    }
    if (!result && cache.count == _countof(cache.blocks)) {
        failure.reason = "block cache full";
    } else if (!result) {
        Block &block = cache.blocks[cache.count];
        block = {};
        if (compile(block, pc, failure)) {
            ++cache.count;
            result = &block;
        }
    }
    ReleaseSRWLockExclusive(&lock);
    return result;
}

bool run(void *cpu, uint64_t pc, jit_failure &failure, unsigned depth)
{
    auto *registers = static_cast<uint64_t *>(cpu);
    auto &current = registers[SNX_CPU_PC / 8];
    for (;;) {
        failure.pc = pc;
        if (!valid(pc) || depth >= 128) {
            failure.reason = valid(pc) ? "call depth limit" : "invalid dispatch address";
            return false;
        }
        current = pc;
        auto fn = reinterpret_cast<GuestFn>(cache.dispatch[(pc - cache.lo) / 4]);
        if (fn) {
            fn(cpu, pc);
            return true;
        }
        const Block *block = resolve(pc, failure);
        if (!block) return false;
        const uint64_t next = block->execute(cpu);
        if (block->signed_to_single) convert_signed_to_single(cpu, block->signed_to_single);
        current = next;
        if (block->exit == Exit::ret) return true;
        if (block->exit == Exit::call) {
            registers[30] = block->resume;
            if (!run(cpu, next, failure, depth + 1)) return false;
            if (current != block->resume) return true;
        }
        pc = current;
    }
}
} // namespace

bool guest_jit_open(const void *image, uint64_t base, size_t span, void **dispatch,
                    uint64_t lo, uint64_t hi, const wchar_t *folder)
{
    if (!image || !dispatch || lo >= hi || cache.image) return false;
    for (const auto &range : jit_ranges)
        if (range.begin < base || range.end <= range.begin || range.end - base > span) return false;
    if (!probe()) return false;
    cache.image = static_cast<const uint8_t *>(image);
    cache.base = base;
    cache.lo = lo;
    cache.hi = hi;
    cache.dispatch = dispatch;
    wchar_t path[MAX_PATH];
    if (folder && *folder && swprintf_s(path, L"%s\\jit-translations.log", folder) >= 0) {
        cache.log = _wfopen(path, L"ab");
        if (cache.log) {
            fprintf(cache.log, "jit-v1 %s %s\n", jit_image_hash, jit_native_hash);
            fflush(cache.log);
        }
    }
    cache.ready = true;
    return true;
}

void guest_jit_close()
{
    for (unsigned i = 0; i < cache.count; ++i)
        VirtualFree(reinterpret_cast<void *>(cache.blocks[i].execute), 0, MEM_RELEASE);
    if (cache.log) fclose(cache.log);
    cache = {};
}

bool guest_jit_run(void *cpu, uint64_t pc, jit_failure &failure)
{
    failure = {pc, "JIT unavailable", 0, 0};
    return cache.ready && run(cpu, pc, failure, 0);
}
