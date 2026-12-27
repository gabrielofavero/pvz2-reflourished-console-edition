/* Execute the R03 sorting routine that exposed missing indirect destinations.
 * Run through scripts/test-rfl-sort.ps1, which checks the source library hash.
 * SPDX-License-Identifier: GPL-2.0-only */
#define main aotprobe_main
#include "aotprobe.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    guest_answers answers = {};
    g_guest = &answers;
    HMODULE dll = LoadLibraryA(argv[1]);
    descriptor_fn get = dll ? (descriptor_fn)(void *)GetProcAddress(dll, "snx_lib_module") : NULL;
    const descriptor *d = get ? get() : NULL;
    if (!d || d->abi != SNX_ABI_EXPECTED || !d->count || !d->addresses || !d->functions) return 2;
    guest_image img = {};
    if (!load_image_file(argv[2], SNX_GUEST_IMAGE_BASE, &img) || img.size != SNX_GUEST_IMAGE_SPAN) return 2;
    uint64_t lo = UINT64_MAX, hi = 0;
    for (uint64_t i = 0; i < d->count; ++i) {
        if (d->addresses[i] < lo) lo = d->addresses[i];
        if (d->addresses[i] > hi) hi = d->addresses[i];
    }
    hi += 4;
    void **disp = (void **)VirtualAlloc(NULL, (hi-lo)/4*sizeof(void *), MEM_COMMIT|MEM_RESERVE, PAGE_READWRITE);
    void *cpu = VirtualAlloc(NULL, SNX_CPU_SIZE, MEM_COMMIT|MEM_RESERVE, PAGE_READWRITE);
    unsigned char *arena = (unsigned char *)VirtualAlloc(NULL, img.size+0x100000, MEM_COMMIT|MEM_RESERVE, PAGE_READWRITE);
    if (!disp || !cpu || !arena) return 2;
    for (uint64_t i = 0; i < d->count; ++i) {
        if (d->addresses[i] & 3) return 2;
        disp[(d->addresses[i]-lo)/4] = d->functions[i];
    }
    memcpy(arena, img.bytes, img.size);
    rt_api rt = {};
    rt.svc = guest_svc; rt.undef = guest_undef; rt.brk = guest_brk; rt.miss = guest_miss;
    rt.note_hint = guest_note_hint; rt.ticks = guest_ticks; rt.fpcr_changed = guest_fpcr_changed;
    rt.sev = guest_sev; rt.wfe = guest_wfe; rt.poll = guest_poll;
    cpu_ptr(cpu, SNX_CPU_MEM, (void *)((uintptr_t)arena-SNX_GUEST_IMAGE_BASE));
    cpu_ptr(cpu, SNX_CPU_DISP, disp); cpu_ptr(cpu, SNX_CPU_RT, &rt);
    cpu_u64(cpu, SNX_CPU_CODE_LO, lo); cpu_u64(cpu, SNX_CPU_CODE_HI, hi);
    const uint64_t scratch = (SNX_GUEST_IMAGE_BASE+img.size+15)&~15ull;
    cpu_u64(cpu, SNX_CPU_TPIDR, scratch+0x2000);
    g_stack = scratch+0x80000;
    uint64_t rfl = 0;
    for (const auto &module : kGuestModules) {
        if (!strcmp(module.name, "libRFLib.so")) rfl = module.base;
    }
    if (!rfl) return 2;
    const auto matches_code = [&](uint64_t offset, const uint32_t *words, size_t size) {
        const uint64_t at = rfl + offset - SNX_GUEST_IMAGE_BASE;
        return at <= img.size && size <= img.size - at && !memcmp(arena + at, words, size);
    };
    // Verify the mapped R03 narration sites against their call instructions.
    // The renderer loads libPVZ2 + 0x16b41f4, subtracts 0x7b8 and calls through x8.
    const uint32_t font_call[] = {
        0xd11ee108, // sub x8, x8, #0x7b8
        0x910103e2, // add x2, sp, #0x40 (translated instruction)
        0x9100c3e4, // add x4, sp, #0x30 (color)
        0x52800023, // mov w3, #1
        0xaa1603e0, // mov x0, x22 (font)
        0xaa1303e1, // mov x1, x19 (graphics)
        0x2a1f03e5, // mov w5, wzr
        0xd63f0100, // blr x8
    };
    const uint32_t body_call[] = {0xaa1703e0, 0xaa1303e1, 0xaa1603e3, 0x2a1f03e7, 0x290d2fe9, 0xd63f0100};
    const bool narration = matches_code(DIALOG_RFL_NARRATION_INSTRUCTION_RETURN - sizeof font_call,
                                        font_call, sizeof font_call);
    const bool narration_body = matches_code(DIALOG_RFL_NARRATION_BODY_RETURN - sizeof body_call,
                                             body_call, sizeof body_call);
    printf("RFL narration font return: %s\n", narration ? "PASS" : "FAIL");
    printf("RFL narration body return: %s\n", narration_body ? "PASS" : "FAIL");
    const uint32_t skip_no[] = {0xd0001568, 0xf9420108, 0x5286ec09, 0x72a04b29};
    const uint32_t skip_yes[] = {0xd101c3ff, 0xf90013fe, 0xa90367fa, 0xa9045ff8};
    const bool skip = matches_code(MENU_RFLIB_SKIP_NO, skip_no, sizeof skip_no) &&
        matches_code(MENU_RFLIB_SKIP_YES, skip_yes, sizeof skip_yes);
    printf("RFL Skip confirmation delegates: %s\n", skip ? "PASS" : "FAIL");
    const uint32_t speed_slider[] = {0xd10783ff, 0xfd00cbe8, 0xa91a7bfd, 0xa91b5ff8};
    const bool speed = matches_code(MENU_SPEED_SLIDER_SET_VALUE, speed_slider, sizeof speed_slider);
    printf("RFL game-speed slider setter: %s\n", speed ? "PASS" : "FAIL");
    unsigned char *records = arena+(scratch-SNX_GUEST_IMAGE_BASE)+0x3000;
    unsigned passed = 0;
    for (unsigned count = 0; count <= 16; ++count) {
        for (unsigned order = 0; order < 3; ++order) {
            memset(records, 0, 16*32);
            for (unsigned i = 0; i < count; ++i) {
                unsigned key = order == 0 ? count-i : order == 1 ? i+1 : (i*7)%count+1;
                records[i*32] = 2; // one-character libc++ short string
                records[i*32+1] = (unsigned char)('a'+key);
                memcpy(records+i*32+24, &key, sizeof key);
            }
            unsigned long long args[] = {scratch+0x3000, scratch+0x3000+count*32};
            answers.miss_pc = answers.undef_pc = answers.brk_pc = 0;
            int fault = 0;
            run_function(disp, lo, cpu, rfl+0x24432c, args, 2, &fault);
            bool valid = !fault && !answers.miss_pc && !answers.undef_pc && !answers.brk_pc && !answers.svc_missing;
            unsigned previous = UINT32_MAX;
            for (unsigned i = 0; i < count && valid; ++i) {
                unsigned key;
                memcpy(&key, records+i*32+24, sizeof key);
                valid = key <= previous && records[i*32] == 2 && records[i*32+1] == 'a'+key;
                previous = key;
            }
            printf("RFL sort count=%u order=%u fault=%d miss=0x%llx valid=%d\n",
                   count, order, fault, answers.miss_pc, valid);
            passed += valid;
        }
    }
    printf("RFL sort: %u/51 cases passed\n", passed);
    const int dimensions[][2] = {{120,80}, {121,81}, {-121,-81}, {0,0}};
    unsigned anchors_passed = 0;
    for (const auto &size : dimensions) {
        unsigned char *widget = arena+(scratch-SNX_GUEST_IMAGE_BASE)+0x4000;
        memcpy(widget+0x60, size, sizeof size);
        for (unsigned mode = 0; mode < 12; ++mode) {
            unsigned long long args[] = {0, scratch+0x4000, mode};
            answers.miss_pc = answers.undef_pc = answers.brk_pc = 0;
            int fault = 0;
            run_function(disp, lo, cpu, rfl+0x28033c, args, 3, &fault);
            float x, y;
            memcpy(&x, (char *)cpu+SNX_CPU_V, sizeof x);
            memcpy(&y, (char *)cpu+SNX_CPU_V+16, sizeof y);
            const float expected[][2] = {{0,0}, {0,0}, {(float)(size[0]/2),0}, {(float)size[0],0},
                {0,(float)(size[1]/2)}, {(float)(size[0]/2),(float)(size[1]/2)},
                {(float)size[0],(float)(size[1]/2)}, {0,(float)size[1]},
                {(float)(size[0]/2),(float)size[1]}, {(float)size[0],(float)size[1]}, {0,0}, {0,0}};
            const bool valid = !fault && !answers.miss_pc && !answers.undef_pc && !answers.brk_pc &&
                               !answers.svc_missing && x == expected[mode][0] && y == expected[mode][1];
            printf("RFL anchor size=%d,%d mode=%u result=%.1f,%.1f miss=0x%llx valid=%d\n",
                   size[0], size[1], mode, x, y, answers.miss_pc, valid);
            anchors_passed += valid;
        }
    }
    printf("RFL anchors: %u/48 cases passed\n", anchors_passed);
    free(img.bytes);
    VirtualFree(arena, 0, MEM_RELEASE); VirtualFree(cpu, 0, MEM_RELEASE); VirtualFree(disp, 0, MEM_RELEASE);
    FreeLibrary(dll);
    return passed == 51 && anchors_passed == 48 && narration && narration_body && skip && speed ? 0 : 1;
}
