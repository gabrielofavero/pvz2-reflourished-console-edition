/* Focused Sexy::EditWidget text for the pinned Reflourished 1.5.0 guest. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_EDIT_FIELD_H
#define PVZ2_GUEST_EDIT_FIELD_H

static uint64_t startup_edit_pointer(void *cpu, uint64_t address)
{
    uint64_t value = 0;
    if (address) memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static uint64_t startup_edit_widget(void *cpu, uint64_t manager)
{
    if (!manager) return 0;
    const uint64_t focus = startup_edit_pointer(cpu, manager + 0xc8);
    const uint64_t vtable = startup_edit_pointer(cpu, focus);
    const uint64_t pvz2 = kGuestModules[2].base;
    if (vtable != pvz2 + 0x24e16c0 && vtable != pvz2 + 0x24badd0) return 0;
    return *(const uint8_t *)startup_host_ptr(cpu, focus + 0x175) ? focus : 0;
}

static void startup_read_edit_field(void *cpu, game_edit_field *field)
{
    field->widget = 0;
    field->profile_name = false;
    if (startup.keyboard == GAME_KEYBOARD_HIDDEN) return;

    __try {
        const uint64_t pvz2 = kGuestModules[2].base;
        const uint64_t app_slot = startup_edit_pointer(cpu, pvz2 + 0x2511918);
        const uint64_t app = startup_edit_pointer(cpu, app_slot);
        if (!app) return;
        uint64_t widget = startup_edit_widget(cpu, startup_edit_pointer(cpu, app + 0x380));
        if (!widget) {
            const uint64_t menu = startup_edit_pointer(cpu, app + 0xb00);
            if (menu) widget = startup_edit_widget(cpu, startup_edit_pointer(cpu, menu + 0x20));
        }
        if (!widget) return;

        /* Android libc++ stores its UTF-32 edit string inline or in a heap allocation. */
        const uint64_t text = widget + 0xc0;
        const uint8_t tag = *(const uint8_t *)startup_host_ptr(cpu, text);
        const uint64_t length = tag & 1 ? startup_edit_pointer(cpu, text + 8) : tag >> 1;
        const uint64_t data = tag & 1 ? startup_edit_pointer(cpu, text + 16) : text + 4;
        if (length > GAME_EDIT_SNAPSHOT_CAPACITY || (!(tag & 1) && length > 4) || (!data && length)) return;
        int32_t max_chars;
        memcpy(&max_chars, startup_host_ptr(cpu, widget + 0x140), sizeof max_chars);
        field->limit = max_chars > 0 ? (unsigned)max_chars : 0;
        field->length = (unsigned)length;
        if (length) memcpy(field->text, startup_host_ptr(cpu, data), (size_t)length * sizeof *field->text);
        field->widget = widget;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        field->widget = 0;
    }
}

static void startup_prepare_keyboard_events(void *cpu, game_input_queue *queue)
{
    if (!queue->count || !queue->events[0].edit_target) return;
    startup_read_edit_field(cpu, &queue->edit_field);
    const uint64_t widget = queue->edit_field.widget;
    if (widget != queue->events[0].edit_target) return;

    /* CoreText owns the selection. The Android record stream rewrites the changed
     * suffix from the end using the native Backspace and text input handlers. */
    const int32_t end_and_anchor[] = {(int32_t)queue->edit_field.length, -1};
    __try {
        memcpy(startup_host_ptr(cpu, widget + 0x12c), end_and_anchor, sizeof end_and_anchor);
        *(uint8_t *)startup_host_ptr(cpu, widget + 0x12b) = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        queue->edit_field.widget = 0;
    }
}

#endif
