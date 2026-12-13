/* OpenSL ES buffer queues. Interface tables contain guest SVC targets.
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
enum { SL_OK, SL_INVALID_ARGUMENT = 2, SL_OUT_OF_MEMORY, SL_BUFFER_INSUFFICIENT = 7,
       SL_RESOURCE_ERROR = 4, SL_FEATURE_UNSUPPORTED = 12 };
enum { SL_STOPPED = 1, SL_PAUSED, SL_PLAYING };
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
#ifdef PVZ2_GUEST_AUDIO
    unsigned channels, rate, bits, capacity, queued, completions;
    int voice_failed;
    uint64_t queue_callback, queue_context;
    guest_audio_voice *voice;
#endif
} startup_sl_object;

#ifdef PVZ2_GUEST_AUDIO
static void startup_sl_collect(startup_sl_object *obj)
{
    if (!obj->voice) return;
    const unsigned ended = guest_audio_collect(obj->voice);
    if (ended && !obj->queue_index) PVZ2_AUDIO_LOG("OpenSL: first PCM buffer played");
    obj->queue_index += ended;
    obj->queued -= ended;
    if (obj->queue_callback) obj->completions += ended;
}

static DWORD WINAPI startup_sl_worker(void *context)
{
    startup_thread *thread = (startup_thread *)context;
    void *cpu = thread->cpu;
    DWORD wait_ms = INFINITE;
    for (;;) {
        const DWORD wake = WaitForSingleObject(startup.sl_ready, wait_ms);
        if (wake != WAIT_OBJECT_0 && wake != WAIT_TIMEOUT) break;
        int can_refill = wake == WAIT_TIMEOUT;
        wait_ms = INFINITE;
        EnterCriticalSection(&startup.execution);
        while (!startup.stopping && !startup.worker_fault) {
            startup_sl_object *starved = NULL;
            startup_sl_object *obj = startup.sl_objects;
            for (; obj; obj = obj->next) {
                startup_sl_collect(obj);
                if (obj->queue_callback && obj->play_state == SL_PLAYING) {
                    wait_ms = 15;
                    if (!obj->queued && !starved) starved = obj;
                }
                if (obj->completions && obj->queue_callback) break;
            }
            /* Wwise refills and wakes its mixer from this callback. If its last
             * queued buffer drains without a replacement, give it another turn
             * even though XAudio2 has no buffer left to complete. */
            if (!obj && can_refill) obj = starved;
            if (!obj) break;
            can_refill = 0;
            const unsigned long long callback = obj->queue_callback;
            const unsigned long long queue = startup_guest_ptr(cpu, &obj->interfaces[SL_BUFFER_QUEUE_INTERFACE]);
            const unsigned long long args[] = {queue, obj->queue_context};
            if (obj->completions) --obj->completions;
            if (startup_guest_callback(cpu, callback, args, 2) && !startup.stopping) {
                PVZ2_AUDIO_LOG("OpenSL: buffer callback failed at 0x%llx", callback);
                for (obj = startup.sl_objects; obj; obj = obj->next) {
                    if (obj->queue_callback == callback &&
                        startup_guest_ptr(cpu, &obj->interfaces[SL_BUFFER_QUEUE_INTERFACE]) == queue) {
                        obj->queue_callback = 0;
                        obj->completions = 0;
                        break;
                    }
                }
            }
        }
        const int stopping = startup.stopping;
        LeaveCriticalSection(&startup.execution);
        if (stopping) break;
    }
    return 0;
}

static int startup_sl_start_worker(void *cpu)
{
    if (startup.sl_thread) return 1;
    if (!startup.sl_ready) startup.sl_ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!startup.sl_ready) return 0;
    startup_thread *thread = startup_allocate_thread(cpu, 1024 * 1024, 4096);
    if (!thread) return 0;
    thread->id = 0xffff; /* Reserved outside the guest pthread ID range. */
    thread->handle = CreateThread(NULL, 0, startup_sl_worker, thread, 0, NULL);
    if (!thread->handle) {
        VirtualFree(thread->stack_memory, 0, MEM_RELEASE);
        HeapFree(startup.heap, 0, thread);
        return 0;
    }
    startup.sl_thread = thread;
    SetEvent(startup.sl_ready);
    return 1;
}

static int startup_sl_open_voice(void *cpu, startup_sl_object *obj)
{
    if (obj->voice) return 1;
    if (obj->voice_failed || !startup_sl_start_worker(cpu)) return 0;
    if (!startup.sl_output_attempted) {
        HRESULT status;
        startup.sl_output_attempted = 1;
        startup.sl_output = guest_audio_open(&status);
        if (!startup.sl_output)
            PVZ2_AUDIO_LOG("OpenSL: XAudio2 output unavailable (0x%08x)", (unsigned)status);
    }
    if (!startup.sl_output) return 0;
    obj->voice = guest_audio_create_voice(startup.sl_output, startup.sl_ready,
                                          obj->channels, obj->rate, obj->bits);
    if (obj->voice && obj->play_state == SL_PLAYING && FAILED(guest_audio_play(obj->voice, 1))) {
        guest_audio_destroy_voice(obj->voice);
        obj->voice = NULL;
    }
    if (!obj->voice) {
        obj->voice_failed = 1;
        PVZ2_AUDIO_LOG("OpenSL: XAudio2 could not create the source voice");
    }
    return obj->voice != NULL;
}

static void startup_sl_shutdown(void)
{
    for (startup_sl_object *obj = startup.sl_objects; obj; obj = obj->next)
        guest_audio_destroy_voice(obj->voice);
    guest_audio_close(startup.sl_output);
    if (startup.sl_ready) CloseHandle(startup.sl_ready);
}

static int startup_sl_submit_tutorial_audio(void *cpu)
{
    /* Wwise's RenderAudio submits pending commands and returns immediately
     * when the queue is empty. The direct tutorial draw skips that submission. */
    const uint64_t render_audio = kGuestModules[2].base + 0x1819984;
    if (!startup.sl_output || !startup_has_code(render_audio)) return 1;
    return !startup_guest_callback(cpu, render_audio, NULL, 0);
}
#endif

static uint64_t startup_sl_iid(void *cpu, const char *symbol)
{
    /* The memory-image builder points each imported IID variable at a stub.
     * The guest loads the stub word as its opaque IID. Match that same word. */
    for (unsigned i = 1; i < SNX_GUEST_STUB_COUNT; ++i)
        if (kStubSymbols[i] && !strcmp(kStubSymbols[i], symbol))
            return *(const uint64_t *)startup_host_ptr(cpu, SNX_GUEST_STUB_BASE + 8ull * i);
    return 0;
}

static uint32_t startup_sl_create(void *cpu, uint64_t out, unsigned kind, uint64_t source)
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
#ifdef PVZ2_GUEST_AUDIO
    const uint32_t *locator = NULL, *pcm = NULL;
    if (kind == SL_PLAYER) {
        const uint64_t *data = source ? (const uint64_t *)startup_host_ptr(cpu, source) : NULL;
        if (!data || !data[0] || !data[1]) return SL_INVALID_ARGUMENT;
        locator = (const uint32_t *)startup_host_ptr(cpu, data[0]);
        pcm = (const uint32_t *)startup_host_ptr(cpu, data[1]);
        /* SLDataLocator_BufferQueue / AndroidSimpleBufferQueue and SLDataFormat_PCM. */
        if ((locator[0] != 6 && locator[0] != 0x800007bd) || !locator[1] || locator[1] > 64 ||
            pcm[0] != 2 || !pcm[1] || pcm[1] > 2 || pcm[2] < 1000000 || pcm[2] > 200000000 ||
            (pcm[3] != 8 && pcm[3] != 16 && pcm[3] != 24 && pcm[3] != 32) ||
            pcm[3] != pcm[4] || (pcm[3] > 8 && pcm[6] != 2))
            return SL_FEATURE_UNSUPPORTED;
    }
#else
    (void)source;
#endif
    startup_sl_object *obj = (startup_sl_object *)HeapAlloc(startup.heap, HEAP_ZERO_MEMORY, sizeof *obj);
    if (!obj) return SL_OUT_OF_MEMORY;
    obj->kind = kind;
    obj->state = 1;
    obj->play_state = SL_STOPPED;
#ifdef PVZ2_GUEST_AUDIO
    if (pcm) {
        obj->capacity = locator[1];
        obj->channels = pcm[1];
        obj->rate = pcm[2] / 1000;
        obj->bits = pcm[3];
    }
#endif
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
        x[0] = startup_sl_create(cpu, x[0], SL_ENGINE, 0);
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
#ifdef PVZ2_GUEST_AUDIO
        if (obj->kind == SL_PLAYER && startup_sl_open_voice(cpu, obj)) {
            PVZ2_AUDIO_LOG("OpenSL: XAudio2 player ready (%u Hz, %u channel(s), %u-bit PCM)",
                           obj->rate, obj->channels, obj->bits);
        }
#endif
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
            if (x[1] && (x[1] == startup_sl_iid(cpu, "SL_IID_BUFFERQUEUE") ||
                         x[1] == startup_sl_iid(cpu, "SL_IID_ANDROIDSIMPLEBUFFERQUEUE")))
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
#ifdef PVZ2_GUEST_AUDIO
        guest_audio_destroy_voice(obj->voice);
#endif
        HeapFree(startup.heap, 0, obj);
        return 1;
    case SL_CREATE_MIX:
    case SL_CREATE_PLAYER:
        result = startup_sl_create(cpu, x[1], imm == SL_CREATE_MIX ? SL_MIX : SL_PLAYER, x[2]);
        break;
    case SL_PLAY_STATE:
        if (x[1] < SL_STOPPED || x[1] > SL_PLAYING) { result = SL_INVALID_ARGUMENT; break; }
#ifdef PVZ2_GUEST_AUDIO
        if (obj->voice && FAILED(guest_audio_play(obj->voice, x[1] == SL_PLAYING))) {
            result = SL_RESOURCE_ERROR;
            break;
        }
#endif
        obj->play_state = (uint32_t)x[1];
#ifdef PVZ2_GUEST_AUDIO
        if (startup.sl_ready) SetEvent(startup.sl_ready);
#endif
        result = SL_OK;
        break;
    case SL_GET_PLAY_STATE:
        if (x[1]) *(uint32_t *)startup_host_ptr(cpu, x[1]) = obj->play_state;
        result = x[1] ? SL_OK : SL_INVALID_ARGUMENT;
        break;
    case SL_ENQUEUE:
#ifdef PVZ2_GUEST_AUDIO
        if (obj->kind != SL_PLAYER || !x[1] || !x[2] || x[2] > UINT32_MAX ||
            x[2] % (obj->channels * (obj->bits / 8))) { result = SL_INVALID_ARGUMENT; break; }
        if (!startup_sl_open_voice(cpu, obj)) {
            /* The guest can still start on a system with no audio endpoint. */
            ++obj->queue_index;
            result = SL_OK;
            break;
        }
        startup_sl_collect(obj);
        if (obj->completions) SetEvent(startup.sl_ready);
        if (obj->queued >= obj->capacity) { result = SL_BUFFER_INSUFFICIENT; break; }
        if (FAILED(guest_audio_enqueue(obj->voice, startup_host_ptr(cpu, x[1]), (unsigned)x[2]))) {
            result = SL_RESOURCE_ERROR;
            break;
        }
        ++obj->queued;
#else
        ++obj->queue_index;
#endif
        result = SL_OK;
        break;
    case SL_CLEAR:
#ifdef PVZ2_GUEST_AUDIO
        guest_audio_destroy_voice(obj->voice);
        obj->voice = NULL;
        obj->queued = obj->completions = 0;
#endif
        obj->queue_index = 0;
        result = SL_OK;
        break;
    case SL_QUEUE_STATE:
        if (x[1]) {
            uint32_t *state = (uint32_t *)startup_host_ptr(cpu, x[1]);
#ifdef PVZ2_GUEST_AUDIO
            startup_sl_collect(obj);
            if (obj->completions) SetEvent(startup.sl_ready);
            state[0] = obj->queued;
#else
            state[0] = 0;
#endif
            state[1] = obj->queue_index;
        }
        result = x[1] ? SL_OK : SL_INVALID_ARGUMENT;
        break;
    case SL_QUEUE_CALLBACK:
#ifdef PVZ2_GUEST_AUDIO
        if (x[1] && !startup_has_code(x[1])) {
            PVZ2_AUDIO_LOG("OpenSL: missing translated buffer callback at 0x%llx", x[1]);
            result = SL_FEATURE_UNSUPPORTED;
            break;
        }
        obj->queue_callback = x[1];
        obj->queue_context = x[2];
        obj->completions = 0;
        if (startup.sl_ready) SetEvent(startup.sl_ready);
#endif
        result = SL_OK;
        break;
    case SL_OBJ_CALLBACK:
    case SL_SET_CONFIG:
        result = SL_OK;
        break;
    }
    x[0] = result;
    return 1;
}

#endif /* GUEST_OPENSL_H */
