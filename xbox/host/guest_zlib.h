/* zlib streams cross the Android LP64 and Windows LLP64 boundary. SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_ZLIB_H
#define GUEST_ZLIB_H

typedef struct {
    uint64_t next_in;
    uint32_t avail_in;
    uint32_t input_padding;
    uint64_t total_in;
    uint64_t next_out;
    uint32_t avail_out;
    uint32_t output_padding;
    uint64_t total_out;
    uint64_t msg, state, alloc, free, opaque;
    int32_t data_type;
    uint32_t type_padding;
    uint64_t adler, reserved;
} startup_guest_stream;

typedef char startup_zstream_layout[(sizeof(startup_guest_stream) == 112) ? 1 : -1];

#ifdef PVZ2_GUEST_ZSTD
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ZSTD_DCtx_s ZSTD_DCtx;
typedef struct { const void *src; size_t size, pos; } ZSTD_inBuffer;
typedef struct { void *dst; size_t size, pos; } ZSTD_outBuffer;
ZSTD_DCtx *ZSTD_createDCtx(void);
size_t ZSTD_freeDCtx(ZSTD_DCtx *ctx);
size_t ZSTD_decompressStream(ZSTD_DCtx *ctx, ZSTD_outBuffer *out, ZSTD_inBuffer *in);
unsigned ZSTD_isError(size_t code);
const char *ZSTD_getErrorName(size_t code);
#ifdef __cplusplus
}
#endif
#endif

typedef struct startup_zlib_stream {
    struct startup_zlib_stream *next;
    uint64_t guest_address;
    uint64_t guest_alloc, guest_free, guest_opaque;
    void *cpu;
    int compress;
    z_stream native;
#ifdef PVZ2_GUEST_ZSTD
    ZSTD_DCtx *zstd;
    int zstd_ended;
#endif
} startup_zlib_stream;

static voidpf startup_zalloc(voidpf heap, uInt count, uInt size)
{
    if (size && (size_t)count > SIZE_MAX / size) return NULL;
    return HeapAlloc((HANDLE)heap, HEAP_ZERO_MEMORY, (size_t)count * size);
}

static void startup_zfree(voidpf heap, voidpf address)
{
    if (address) HeapFree((HANDLE)heap, 0, address);
}

static voidpf startup_zalloc_guest(voidpf opaque, uInt count, uInt size)
{
    startup_zlib_stream *stream = (startup_zlib_stream *)opaque;
    const unsigned long long args[] = {stream->guest_opaque, count, size};
    unsigned long long result = 0;
    if (startup_guest_callback_result(stream->cpu, stream->guest_alloc, args, 3, &result))
        startup_stop();
    return result ? startup_host_ptr(stream->cpu, result) : NULL;
}

static void startup_zfree_guest(voidpf opaque, voidpf address)
{
    startup_zlib_stream *stream = (startup_zlib_stream *)opaque;
    if (!address) return;
    const unsigned long long args[] = {stream->guest_opaque, startup_guest_ptr(stream->cpu, address)};
    if (startup_guest_callback(stream->cpu, stream->guest_free, args, 2))
        startup_stop();
}

#ifdef PVZ2_GUEST_ZSTD
static int startup_zstd_inflate(startup_zlib_stream *stream)
{
    z_stream *native = &stream->native;
    if (stream->zstd_ended) return Z_STREAM_END;
    ZSTD_inBuffer input = {native->next_in, native->avail_in, 0};
    ZSTD_outBuffer output = {native->next_out, native->avail_out, 0};
    const size_t remaining = ZSTD_decompressStream(stream->zstd, &output, &input);
    if (ZSTD_isError(remaining)) {
        native->msg = (char *)ZSTD_getErrorName(remaining);
        return Z_DATA_ERROR;
    }
    if (input.pos) native->next_in += input.pos;
    if (output.pos) {
        native->next_out += output.pos;
        native->adler = adler32(native->adler, (const Bytef *)output.dst, (uInt)output.pos);
    }
    native->avail_in -= (uInt)input.pos;
    native->avail_out -= (uInt)output.pos;
    stream->zstd_ended = remaining == 0;
    return stream->zstd_ended ? Z_STREAM_END : (input.pos || output.pos ? Z_OK : Z_BUF_ERROR);
}

static void startup_zstd_close(startup_zlib_stream *stream)
{
    if (stream->zstd) ZSTD_freeDCtx(stream->zstd);
    stream->zstd = NULL;
    stream->zstd_ended = 0;
}
#endif

typedef struct startup_gzip_file {
    struct startup_gzip_file *next;
    gzFile file;
} startup_gzip_file;

static int startup_gzip_svc(void *cpu, const char *name, unsigned long long *x)
{
    if (!strcmp(name, "gzopen")) {
        const char *path = x[0] ? (const char *)startup_host_ptr(cpu, x[0]) : NULL;
        const char *mode = x[1] ? (const char *)startup_host_ptr(cpu, x[1]) : NULL;
        wchar_t host_path[MAX_PATH];
        x[0] = 0;
        int error = path && mode && (!strcmp(mode, "rb") || !strcmp(mode, "r")) ?
                    startup_storage_path(startup_storage_root_for(path), path, host_path) : 22;
        if (!error) {
            gzFile file = gzopen_w(host_path, mode);
            if (!file) {
                error = startup_stdio_error(errno);
            } else {
                startup_gzip_file *handle = (startup_gzip_file *)HeapAlloc(startup.heap, 0, sizeof *handle);
                if (handle) {
                    handle->file = file;
                    handle->next = startup.gzip_files;
                    startup.gzip_files = handle;
                    x[0] = startup_guest_ptr(cpu, handle);
                } else {
                    gzclose(file);
                    error = 12; /* ENOMEM */
                }
            }
        }
        if (error) startup_set_errno(cpu, error);
        return 1;
    }

    const int read = !strcmp(name, "gzread");
    if (!read && strcmp(name, "gzclose")) return 0;
    startup_gzip_file **link = &startup.gzip_files;
    while (*link && startup_guest_ptr(cpu, *link) != x[0]) link = &(*link)->next;
    if (!*link) { x[0] = (uint32_t)(read ? -1 : Z_STREAM_ERROR); return 1; }
    startup_gzip_file *handle = *link;
    if (read) {
        const unsigned bytes = (unsigned)x[2];
        if (!bytes) {
            x[0] = 0;
        } else if (x[1]) {
            x[0] = (uint32_t)gzread(handle->file, startup_host_ptr(cpu, x[1]), bytes);
        } else {
            x[0] = UINT32_MAX;
            startup_set_errno(cpu, 14); /* EFAULT */
        }
    } else {
        *link = handle->next;
        x[0] = (uint32_t)gzclose(handle->file);
        HeapFree(startup.heap, 0, handle);
    }
    return 1;
}

static int startup_zlib_svc(void *cpu, const char *name, unsigned long long *x)
{
    if (!strncmp(name, "gz", 2)) return startup_gzip_svc(cpu, name, x);
    if (!strcmp(name, "zlibVersion")) {
        x[0] = startup_guest_ptr(cpu, zlibVersion());
        return 1;
    }
    const int crc = !strcmp(name, "crc32");
    if (crc || !strcmp(name, "adler32")) {
        const Bytef *bytes = x[1] ? (const Bytef *)startup_host_ptr(cpu, x[1]) : NULL;
        x[0] = crc ? crc32((uLong)x[0], bytes, (uInt)x[2]) : adler32((uLong)x[0], bytes, (uInt)x[2]);
        return 1;
    }

    const int compress = !strncmp(name, "deflate", 7);
    if (!compress && strncmp(name, "inflate", 7)) return 0;
    const char *operation = name + 7;
    const int init2 = !strcmp(operation, "Init2_");
    const int init = init2 || (!compress && !strcmp(operation, "Init_"));
    const int end = !strcmp(operation, "End");
    const int reset = !strcmp(operation, "Reset");
    if (*operation && !init && !end && !reset) return 0;
    startup_zlib_stream **link = &startup.zlib_streams;
    while (*link && (*link)->guest_address != x[0]) link = &(*link)->next;
    startup_zlib_stream *stream = *link;
    if (!x[0] || (init ? stream != NULL : !stream || stream->compress != compress)) {
        x[0] = (uint32_t)Z_STREAM_ERROR;
        return 1;
    }
    if (stream) stream->cpu = cpu;
    startup_guest_stream *guest = (startup_guest_stream *)startup_host_ptr(cpu, x[0]);
    int status;
    if (init) {
        const unsigned version_arg = compress ? 6 : init2 ? 2 : 1;
        const char *version = x[version_arg] ? (const char *)startup_host_ptr(cpu, x[version_arg]) : NULL;
        if (!version || version[0] != ZLIB_VERSION[0] || x[version_arg + 1] != sizeof *guest) {
            x[0] = (uint32_t)Z_VERSION_ERROR;
            return 1;
        }
        const int custom_allocator = guest->alloc || guest->free;
        if (custom_allocator && (!startup_has_code(guest->alloc) || !startup_has_code(guest->free))) {
            x[0] = (uint32_t)Z_STREAM_ERROR;
            return 1;
        }
        stream = (startup_zlib_stream *)HeapAlloc(startup.heap, HEAP_ZERO_MEMORY, sizeof *stream);
        if (!stream) {
            x[0] = (uint32_t)Z_MEM_ERROR;
            return 1;
        }
        stream->guest_address = x[0];
        stream->compress = compress;
        stream->cpu = cpu;
        stream->guest_alloc = guest->alloc;
        stream->guest_free = guest->free;
        stream->guest_opaque = guest->opaque;
        stream->native.zalloc = custom_allocator ? startup_zalloc_guest : startup_zalloc;
        stream->native.zfree = custom_allocator ? startup_zfree_guest : startup_zfree;
        stream->native.opaque = custom_allocator ? (voidpf)stream : startup.heap;
        if (compress)
            status = deflateInit2(&stream->native, (int)x[1], (int)x[2], (int)x[3], (int)x[4], (int)x[5]);
        else
            status = inflateInit2(&stream->native, init2 ? (int)x[1] : MAX_WBITS);
        if (status != Z_OK) {
            HeapFree(startup.heap, 0, stream);
            x[0] = (uint32_t)status;
            return 1;
        }
        stream->next = startup.zlib_streams;
        startup.zlib_streams = stream;
        guest->state = startup_guest_ptr(cpu, stream->native.state);
    } else if (end) {
        status = compress ? deflateEnd(&stream->native) : inflateEnd(&stream->native);
        if (!stream->native.state) {
#ifdef PVZ2_GUEST_ZSTD
            startup_zstd_close(stream);
#endif
            guest->state = 0;
            guest->msg = 0;
            link = &startup.zlib_streams;
            while (*link != stream) link = &(*link)->next;
            *link = stream->next;
            HeapFree(startup.heap, 0, stream);
        }
        x[0] = (uint32_t)status;
        return 1;
    } else if (reset) {
        status = compress ? deflateReset(&stream->native) : inflateReset(&stream->native);
#ifdef PVZ2_GUEST_ZSTD
        if (status == Z_OK) startup_zstd_close(stream);
#endif
    } else {
        z_stream *native = &stream->native;
        native->next_in = guest->next_in ? (Bytef *)startup_host_ptr(cpu, guest->next_in) : NULL;
        native->next_out = guest->next_out ? (Bytef *)startup_host_ptr(cpu, guest->next_out) : NULL;
        native->avail_in = guest->avail_in;
        native->avail_out = guest->avail_out;
        const unsigned long long started = compress ? 0 : startup_timing_now();
#ifdef PVZ2_GUEST_ZSTD
        /* Live Reflourished OBBs can put a Zstandard frame in a resource entry
         * the engine opens through the zlib stream interface. */
        static const unsigned char zstd_magic[] = {0x28, 0xb5, 0x2f, 0xfd};
        if (!compress && !stream->zstd && !guest->total_in && native->next_in &&
            native->avail_in >= sizeof zstd_magic && !memcmp(native->next_in, zstd_magic, sizeof zstd_magic)) {
            stream->zstd = ZSTD_createDCtx();
            if (!stream->zstd) { x[0] = (uint32_t)Z_MEM_ERROR; return 1; }
        }
        if (stream->zstd) status = startup_zstd_inflate(stream);
        else
#endif
            status = compress ? deflate(native, (int)x[1]) : inflate(native, (int)x[1]);
        if (started) startup.decompress_us += startup_timing_now() - started;
        guest->total_in += guest->avail_in - native->avail_in;
        guest->total_out += guest->avail_out - native->avail_out;
        guest->next_in = native->next_in ? startup_guest_ptr(cpu, native->next_in) : 0;
        guest->next_out = native->next_out ? startup_guest_ptr(cpu, native->next_out) : 0;
        guest->avail_in = native->avail_in;
        guest->avail_out = native->avail_out;
    }
    if (init || (reset && status == Z_OK)) guest->total_in = guest->total_out = 0;
    guest->data_type = stream->native.data_type;
    guest->adler = stream->native.adler;
    guest->msg = stream->native.msg ? startup_guest_ptr(cpu, stream->native.msg) : 0;
    x[0] = (uint32_t)status;
    return 1;
}

#endif
