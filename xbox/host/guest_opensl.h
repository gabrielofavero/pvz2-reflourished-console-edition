/* Silent OpenSL ES backend used during startup until an Xbox audio sink is
 * available. Interface tables contain guest SVC targets, never host addresses.
 * SPDX-License-Identifier: MIT */
#ifndef GUEST_OPENSL_H
#define GUEST_OPENSL_H

enum {
    SL_STUB_BASE = 3800,
    SL_UNSUPPORTED = SL_STUB_BASE, SL_REALIZE, SL_OBJ_STATE, SL_INTERFACE,
    SL_OBJ_CALLBACK, SL_DESTROY, SL_CREATE_PLAYER, SL_CREATE_MIX,
    SL_PLAY_STATE, SL_GET_PLAY_STATE, SL_ENQUEUE, SL_CLEAR, SL_QUEUE_STATE,
    SL_QUEUE_CALLBACK, SL_SET_CONFIG, SL_STUB_END,
};
enum { SL_ENGINE = 1, SL_MIX, SL_PLAYER };
enum { SL_OK, SL_INVALID_ARGUMENT = 2, SL_OUT_OF_MEMORY, SL_FEATURE_UNSUPPORTED = 12 };
enum {
    SL_OBJECT_INTERFACE, SL_ENGINE_INTERFACE, SL_PLAY_INTERFACE,
    SL_BUFFER_QUEUE_INTERFACE, SL_CONFIG_INTERFACE, SL_INTERFACE_COUNT,
    SL_MAX_METHODS = 15,
};

typedef struct startup_sl_object {
    struct startup_sl_object *next;
    uint64_t interfaces[SL_INTERFACE_COUNT];
    uint64_t tables[SL_INTERFACE_COUNT][SL_MAX_METHODS];
    uint32_t kind, state, play_state, queue_index;
} startup_sl_object;

static uint64_t startup_sl_iid(void *cpu, const char *symbol)
{
    /* The memory-image builder points each imported IID variable at a stub.
     * The guest loads the stub word as its opaque IID. Match that same word. */
    for (unsigned i = 1; i < SNX_GUEST_STUB_COUNT; ++i)
        if (kStubSymbols[i] && !strcmp(kStubSymbols[i], symbol))
            return *(const uint64_t *)startup_host_ptr(cpu, SNX_GUEST_STUB_BASE + 8ull * i);
    return 0;
}

static uint32_t startup_sl_create(void *cpu, uint64_t out, unsigned kind)
{
    static const unsigned methods[SL_INTERFACE_COUNT][SL_MAX_METHODS] = {
        {SL_REALIZE, SL_UNSUPPORTED, SL_OBJ_STATE, SL_INTERFACE, SL_OBJ_CALLBACK,
         SL_UNSUPPORTED, SL_DESTROY, SL_UNSUPPORTED, SL_UNSUPPORTED, SL_UNSUPPORTED},
        {SL_UNSUPPORTED, SL_UNSUPPORTED, SL_CREATE_PLAYER, SL_UNSUPPORTED,
         SL_UNSUPPORTED, SL_UNSUPPORTED, SL_UNSUPPORTED, SL_CREATE_MIX},
        {SL_PLAY_STATE, SL_GET_PLAY_STATE},
        {SL_ENQUEUE, SL_CLEAR, SL_QUEUE_STATE, SL_QUEUE_CALLBACK},
        {SL_SET_CONFIG},
    };
    if (!out) return SL_INVALID_ARGUMENT;
    uint64_t *output = (uint64_t *)startup_host_ptr(cpu, out);
    *output = 0;
    startup_sl_object *obj = (startup_sl_object *)HeapAlloc(startup.heap, HEAP_ZERO_MEMORY, sizeof *obj);
    if (!obj) return SL_OUT_OF_MEMORY;
    obj->kind = kind;
    obj->state = 1;
    obj->play_state = 1;
    obj->next = startup.sl_objects;
    startup.sl_objects = obj;
    for (unsigned i = 0; i < SL_INTERFACE_COUNT; ++i) {
        obj->interfaces[i] = startup_guest_ptr(cpu, obj->tables[i]);
        for (unsigned j = 0; j < SL_MAX_METHODS; ++j)
            obj->tables[i][j] = SNX_GUEST_STUB_BASE + 8ull * (methods[i][j] ? methods[i][j] : SL_UNSUPPORTED);
    }
    *output = startup_guest_ptr(cpu, obj->interfaces);
    return SL_OK;
}

static int startup_opensl(void *cpu, const char *name, uint32_t imm, unsigned long long *x)
{
    if (name && !strcmp(name, "slCreateEngine")) {
        x[0] = startup_sl_create(cpu, x[0], SL_ENGINE);
        return 1;
    }
    if (imm < SL_STUB_BASE || imm >= SL_STUB_END) return 0;
    startup_sl_object **link = &startup.sl_objects;
    while (*link) {
        const uint64_t offset = x[0] - startup_guest_ptr(cpu, (*link)->interfaces);
        if (offset < sizeof (*link)->interfaces && !(offset % sizeof(uint64_t))) break;
        link = &(*link)->next;
    }
    startup_sl_object *obj = *link;
    uint32_t result = SL_FEATURE_UNSUPPORTED;
    if (!obj) result = SL_INVALID_ARGUMENT;
    else switch (imm) {
    case SL_REALIZE:
        obj->state = 2;
        result = SL_OK;
        break;
    case SL_OBJ_STATE:
        if (x[1]) *(uint32_t *)startup_host_ptr(cpu, x[1]) = obj->state;
        result = x[1] ? SL_OK : SL_INVALID_ARGUMENT;
        break;
    case SL_INTERFACE: {
        if (!x[2]) { result = SL_INVALID_ARGUMENT; break; }
        uint64_t *out = (uint64_t *)startup_host_ptr(cpu, x[2]);
        unsigned i = 0;
        if (obj->kind == SL_ENGINE && x[1] == startup_sl_iid(cpu, "SL_IID_ENGINE"))
            i = SL_ENGINE_INTERFACE;
        if (obj->kind == SL_PLAYER) {
            if (x[1] == startup_sl_iid(cpu, "SL_IID_PLAY"))
                i = SL_PLAY_INTERFACE;
            if (x[1] == startup_sl_iid(cpu, "SL_IID_BUFFERQUEUE"))
                i = SL_BUFFER_QUEUE_INTERFACE;
            if (x[1] == startup_sl_iid(cpu, "SL_IID_ANDROIDCONFIGURATION"))
                i = SL_CONFIG_INTERFACE;
        }
        *out = i ? startup_guest_ptr(cpu, &obj->interfaces[i]) : 0;
        result = i ? SL_OK : SL_FEATURE_UNSUPPORTED;
        break;
    }
    case SL_DESTROY:
        *link = obj->next;
        HeapFree(startup.heap, 0, obj);
        return 1;
    case SL_CREATE_MIX:
    case SL_CREATE_PLAYER:
        result = startup_sl_create(cpu, x[1], imm == SL_CREATE_MIX ? SL_MIX : SL_PLAYER);
        break;
    case SL_PLAY_STATE:
        obj->play_state = (uint32_t)x[1];
        result = SL_OK;
        break;
    case SL_GET_PLAY_STATE:
        if (x[1]) *(uint32_t *)startup_host_ptr(cpu, x[1]) = obj->play_state;
        result = x[1] ? SL_OK : SL_INVALID_ARGUMENT;
        break;
    case SL_ENQUEUE:
        /* Discard PCM and report immediate consumption to the guest. */
        ++obj->queue_index;
        result = SL_OK;
        break;
    case SL_CLEAR:
        obj->queue_index = 0;
        result = SL_OK;
        break;
    case SL_QUEUE_STATE:
        if (x[1]) {
            uint32_t *state = (uint32_t *)startup_host_ptr(cpu, x[1]);
            state[0] = 0;
            state[1] = obj->queue_index;
        }
        result = x[1] ? SL_OK : SL_INVALID_ARGUMENT;
        break;
    case SL_OBJ_CALLBACK:
    case SL_QUEUE_CALLBACK:
    case SL_SET_CONFIG:
        result = SL_OK;
        break;
    }
    x[0] = result;
    return 1;
}

#endif /* GUEST_OPENSL_H */
