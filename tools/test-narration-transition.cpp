/* Exercise narration presentation across A-button transitions, without video/audio.
 * cl /nologo /O2 /std:c++17 /EHsc /Fe:out/test-narration-transition.exe /Fo:out/ tools/test-narration-transition.cpp
 * SPDX-License-Identifier: GPL-2.0-only */
#define main aotprobe_main
#include "aotprobe.c"
#undef main
#include <vector>

static bool can_advance;
static void narration_callback(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    switch (pc - kGuestModules[2].base) {
    case MENU_RESOLVE_HANDLE:
        *(uint64_t *)startup_host_ptr(cpu, x[8]) = menu_read_pointer(cpu, x[1]);
        break;
    case MENU_REFLECTION_TYPE: x[0] = 1; break;
    case MENU_REFLECTION_OBJECT: x[0] = menu_read_pointer(cpu, x[1]); break;
    case DIALOG_NPC_CAN_ADVANCE: x[0] = can_advance; break;
    }
}

static void require_narration(bool condition, const char *message)
{
    if (!condition) { fprintf(stderr, "FAIL: %s\n", message); exit(1); }
}

int main()
{
    const uint64_t base = kGuestModules[2].base;
    std::vector<unsigned char> memory(0x2600000);
    std::vector<void *> dispatch(0x1700000 / 4);
    alignas(16) unsigned char cpu[SNX_CPU_SIZE] = {};
    cpu_ptr(cpu, SNX_CPU_MEM, (void *)((uintptr_t)memory.data() - base));
    cpu_ptr(cpu, SNX_CPU_THREAD, &startup.main_thread);
    const auto pointer = [&](uint64_t address, uint64_t value) {
        memcpy(startup_host_ptr(cpu, address), &value, sizeof value);
    };
    const auto integer = [&](uint64_t address, int value) {
        memcpy(startup_host_ptr(cpu, address), &value, sizeof value);
    };
    const auto scalar = [&](uint64_t address, float value) {
        memcpy(startup_host_ptr(cpu, address), &value, sizeof value);
    };
    const uint64_t app = base + 0x2000, manager = base + 0x3000, npc = base + 0x4000;
    const uint64_t actor = base + 0x5000, next_actor = base + 0x5400, data = base + 0x6000;
    const uint64_t scale = base + 0x7000, image = base + 0x9000, actors = base + 0xa000;
    startup.code_lo = base;
    startup.code_hi = base + dispatch.size() * 4;
    startup.dispatch = dispatch.data();
    const unsigned entries[] = {MENU_RESOLVE_HANDLE, MENU_RELEASE_HANDLE, MENU_REFLECTION_TYPE,
                        MENU_REFLECTION_OBJECT, DIALOG_NPC_CAN_ADVANCE, DIALOG_NPC_CLICK,
                        INLINE_TEXT_MEASURE, INLINE_LAYOUT_DRAW, INLINE_LAYOUT_DESTROY, INLINE_LAYOUT_FREE};
    for (unsigned pc : entries)
        dispatch[pc / 4] = (void *)narration_callback;
    pointer(base + MENU_APP_SLOT, base + 0x1000);
    pointer(base + 0x1000, app);
    pointer(app + MAP_APP_MANAGER, manager);
    pointer(manager, base + MENU_MANAGER_TYPE);
    pointer(manager + 0x10, base + 0xb000);
    pointer(base + 0xb010, npc);
    pointer(base + 0xb008, manager + 8);
    pointer(npc, base + DIALOG_NPC_TYPE);
    pointer(npc + MENU_WIDGET_MANAGER, manager);
    pointer(npc + MENU_WIDGET_PARENT, manager);
    *(uint8_t *)startup_host_ptr(cpu, npc + MENU_WIDGET_VISIBLE) = 1;
    const int32_t surface[] = {0, 0, 1280, 720};
    memcpy(startup_host_ptr(cpu, npc + MENU_WIDGET_BOUNDS), surface, sizeof surface);
    memcpy(startup_host_ptr(cpu, manager + MENU_MANAGER_UI_RECT), surface, sizeof surface);
    memcpy(startup_host_ptr(cpu, manager + MENU_MANAGER_SURFACE_RECT), surface, sizeof surface);
    integer(app + DIALOG_APP_WIDTH, 1280);
    integer(app + DIALOG_APP_HEIGHT, 720);
    pointer(base + MENU_UI_SCALE_SLOT, base + 0x1100);
    pointer(base + 0x1100, scale);
    scalar(scale + 0x980, 1);
    scalar(scale + MENU_UI_PIXEL_SCALE, 1);
    pointer(base + MENU_REFLECTION_SLOT, base + 0x8000);
    pointer(base + DIALOG_BUBBLE_IMAGE_HANDLE, image);
    integer(image + DIALOG_IMAGE_WIDTH, 480);
    integer(image + DIALOG_IMAGE_HEIGHT, 300);
    pointer(npc + DIALOG_NPC_ACTORS, actors);
    pointer(npc + DIALOG_NPC_ACTORS + 8, actors + 8);
    pointer(actors, actor);
    for (uint64_t current : {actor, next_actor}) {
        integer(current + DIALOG_ACTOR_STATE, 1);
        pointer(current + DIALOG_ACTOR_DATA_HANDLE, data);
        const uint32_t text[] = {8, U'T', U'e', U's', U't', 0};
        memcpy(startup_host_ptr(cpu, current + DIALOG_ACTOR_TEXT), text, sizeof text);
    }
    startup.menu_layout_supported = 1;
    startup.surface = game_surface_dimensions(1280, 720);
    guest_startup_video video = {};
    video.inline_glyphs = 1u << GAME_MENU_A;
    startup.video = &video;
    startup.input.menu_pad.enabled = 1;

    game_menu_view view = {};
    view.manager = manager;
    view.surface = {0, 0, 1280, 720};
    require_narration(menu_capture_narration(cpu, &view, app, surface, surface), "narration captured");
    require_narration(!view.target_count && view.inline_notice.enabled,
                      "disabled advance retains presentation without adding an input action");
    startup_capture_inline_text(cpu, view, 0);
    require_narration(menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, actor), "transition instruction stays inline");
    pointer(actors, next_actor);
    startup_capture_narration_inline_text(cpu, next_actor);
    require_narration(menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, next_actor), "draw-time actor replaces stale snapshot");
    require_narration(!menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, actor), "old actor no longer matches");
    startup.menu_inline_drawn = {npc, GAME_MENU_A, GAME_MENU_INLINE_NARRATION, {300, 500, 20, 20}, view.surface};
    can_advance = true;
    view.target_count = 0;
    menu_capture_narration(cpu, &view, app, surface, surface);
    startup_present_inline_text(view, 0);
    require_narration(view.target_count == 1 && view.inline_label.kind == GAME_MENU_INLINE_NARRATION &&
                      view.inline_label.widget == view.targets[0].widget,
                      "presented inline glyph suppresses the legacy corner badge when A becomes ready");
    startup.menu_inline_drawn = {};
    startup.input.menu_pad.enabled = 0;
    startup.input.retain_controller_prompts = true;
    startup_capture_narration_inline_text(cpu, next_actor);
    require_narration(menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, next_actor),
                      "Guide keeps the inline instruction while controller input is suspended");
    startup.input.retain_controller_prompts = false;
    startup_capture_narration_inline_text(cpu, next_actor);
    require_narration(!startup.menu_inline_target.inline_glyph, "pointer mode keeps native rendering");
    startup.input.menu_pad.enabled = 1;
    startup.keyboard = GAME_KEYBOARD_TEXT;
    startup_capture_narration_inline_text(cpu, next_actor);
    require_narration(!startup.menu_inline_target.inline_glyph, "keyboard keeps native rendering");
    startup.keyboard = GAME_KEYBOARD_HIDDEN;

    // A note uses the entire game surface even when the manager's widget
    // bounds cannot serve as a hit box. It owns A before the reward beneath it.
    pointer(app + DIALOG_APP_NPC, npc);
    pointer(npc + DIALOG_NPC_COMPLETION, base + DIALOG_NOTE_REWARD_COMPLETE);
    integer(data + DIALOG_ACTOR_STYLE, DIALOG_BOTTOM_BANNER);
    integer(npc + MENU_WIDGET_BOUNDS + 12, 0);
    view = {};
    view.manager = manager;
    view.surface = {0, 0, 1280, 720};
    can_advance = false;
    startup_capture_main_menu(cpu, &view);
    require_narration(view.input_owner == npc && view.modal && !view.target_count,
                      "note owns input while the native line becomes ready");
    can_advance = true;
    pointer(manager + MENU_MANAGER_MODAL, npc);
    startup_capture_main_menu(cpu, &view);
    const auto *note = menu_target(&view, 0, 1u << GAME_MENU_A);
    require_narration(view.input_owner == npc && view.target_count == 1 && note &&
                      note->action_pc == base + DIALOG_NPC_CLICK && !note->hide_prompt &&
                      !note->inline_glyph && note->bounds.x == 0 && note->bounds.y == 0 &&
                      note->bounds.w == 1280 && note->bounds.h == 720,
                      "native modal note advances through the same callback and shows one top-left A glyph");
    const uint64_t award = base + 0xc000;
    pointer(award, base + DIALOG_AWARD_TYPE);
    pointer(npc + DIALOG_NPC_COMPLETION, base + DIALOG_AWARD_NOTE_COMPLETE);
    pointer(npc + DIALOG_NPC_COMPLETION_OWNER, award);
    pointer(manager + MENU_MANAGER_MODAL, award);
    startup_capture_main_menu(cpu, &view);
    require_narration(view.input_owner == npc && view.target_count == 1,
                      "the note started by the active award takes A before the award");
    pointer(npc + DIALOG_NPC_COMPLETION_OWNER, award + 0x200);
    require_narration(!menu_capture_foreground_narration(cpu, &view, app, award, surface, surface),
                      "an award cannot lend ownership to someone else's note");
    pointer(manager + MENU_MANAGER_MODAL, 0);
    integer(npc + DIALOG_NPC_STATE, DIALOG_NPC_IDLE);
    view = {};
    view.manager = manager;
    view.surface = {0, 0, 1280, 720};
    menu_capture_game_dialog(cpu, &view, app, 0, surface, surface);
    require_narration(!view.input_owner && !view.target_count, "finished note releases A");
    puts("PASS: narration readiness, actor transition, inline presentation, input modes and full-screen notes");
}
