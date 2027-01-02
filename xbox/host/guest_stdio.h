/* Bionic streams backed by files in the host's app storage. SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_STDIO_H
#define GUEST_STDIO_H

typedef struct startup_file_stream {
    struct startup_file_stream *next;
    FILE *file;
} startup_file_stream;

static int startup_stdio_error(int error)
{
    switch (error) {
    case ENOENT: return 2;
    case EACCES: return 13;
    case EEXIST: return 17;
    case EMFILE: return 24;
    case ENOSPC: return 28;
    case EINVAL: return 22;
    default: return 5; /* EIO */
    }
}

static int startup_stdio_open(const char *path, const char *mode, FILE **out)
{
    if (!*mode || !strchr("rwa", *mode)) return 22; /* EINVAL */
    const char *suffix = mode + 1;
    const int update = !strcmp(suffix, "+") || !strcmp(suffix, "+b") || !strcmp(suffix, "b+");
    if (!update && *suffix && strcmp(suffix, "b")) return 22;
    const wchar_t binary_mode[] = {(wchar_t)*mode, L'b', update ? L'+' : L'\0', L'\0'};
    const wchar_t *root = *mode == 'r' && !update ? startup_storage_root_for(path) : startup.storage_root;
    wchar_t host_path[MAX_PATH];
    const int error = startup_storage_path(root, path, host_path);
    if (error) return error;
    const errno_t open_error = _wfopen_s(out, host_path, binary_mode);
    return open_error ? startup_stdio_error(open_error) : 0;
}

static int startup_stdio(void *cpu, const char *name, unsigned long long *x)
{
    if (!strcmp(name, "fopen") && x[0] && x[1]) {
        const char *path = startup_storage_normalize((const char *)startup_host_ptr(cpu, x[0]));
        // The native audio streamer can probe for a loose wave after its archive lookup.
        if (!strncmp(path, "ASSET:streamingwaves/", sizeof "ASSET:streamingwaves/" - 1)) {
            startup_set_errno(cpu, 2); /* ENOENT */
            x[0] = 0;
            return 1;
        }
        if (strncmp(path, "/sdcard", 7) || (path[7] && path[7] != '/')) return 0;
        FILE *file;
        int error = startup_stdio_open(path, (const char *)startup_host_ptr(cpu, x[1]), &file);
        x[0] = 0;
        if (!error) {
            startup_file_stream *stream = (startup_file_stream *)HeapAlloc(startup.heap, 0, sizeof *stream);
            if (stream) {
                stream->file = file;
                stream->next = startup.file_streams;
                startup.file_streams = stream;
                x[0] = startup_guest_ptr(cpu, stream);
            } else {
                fclose(file);
                error = 12; /* ENOMEM */
            }
        }
        if (error) startup_set_errno(cpu, error);
        return 1;
    }

    const int read = !strcmp(name, "fread");
    const int write = !strcmp(name, "fwrite");
    const int gets = !strcmp(name, "fgets");
    const int puts = !strcmp(name, "fputs");
    const int putc = !strcmp(name, "fputc");
    const uint64_t handle = x[read || write ? 3 : gets ? 2 : puts || putc ? 1 : 0];
    if (!handle) return 0;
    startup_file_stream **link = &startup.file_streams;
    while (*link && startup_guest_ptr(cpu, *link) != handle) link = &(*link)->next;
    if (!*link) return 0;

    startup_file_stream *stream = *link;
    FILE *file = stream->file;
    if (read || write) {
        if (!x[1] || !x[2]) {
            x[0] = 0;
        } else if (x[2] > SIZE_MAX / x[1]) {
            startup_set_errno(cpu, 75); /* EOVERFLOW */
            x[0] = 0;
        } else {
            void *buffer = startup_host_ptr(cpu, x[0]);
            x[0] = read ? fread(buffer, (size_t)x[1], (size_t)x[2], file)
                        : fwrite(buffer, (size_t)x[1], (size_t)x[2], file);
            if (ferror(file)) startup_set_errno(cpu, startup_stdio_error(errno));
        }
    } else if (gets) {
        if ((int32_t)x[1] <= 0 || !fgets((char *)startup_host_ptr(cpu, x[0]), (int32_t)x[1], file))
            x[0] = 0;
    } else if (puts) {
        x[0] = (uint32_t)fputs((const char *)startup_host_ptr(cpu, x[0]), file);
    } else if (putc) {
        x[0] = (uint32_t)fputc((int32_t)x[0], file);
    } else if (!strcmp(name, "fgetc")) {
        x[0] = (uint32_t)fgetc(file);
    } else if (!strcmp(name, "fclose")) {
        x[0] = (uint32_t)fclose(file);
        if ((int32_t)x[0] == EOF) startup_set_errno(cpu, startup_stdio_error(errno));
        *link = stream->next;
        HeapFree(startup.heap, 0, stream);
    } else if (!strcmp(name, "fflush")) {
        x[0] = (uint32_t)fflush(file);
        if ((int32_t)x[0] == EOF) startup_set_errno(cpu, startup_stdio_error(errno));
    } else if (!strcmp(name, "fseek") || !strcmp(name, "fseeko")) {
        x[0] = (uint32_t)_fseeki64(file, (int64_t)x[1], (int32_t)x[2]);
        if ((int32_t)x[0]) startup_set_errno(cpu, startup_stdio_error(errno));
    } else if (!strcmp(name, "ftell") || !strcmp(name, "ftello")) {
        x[0] = (uint64_t)_ftelli64(file);
        if (x[0] == UINT64_MAX) startup_set_errno(cpu, startup_stdio_error(errno));
    } else if (!strcmp(name, "feof")) {
        x[0] = feof(file) != 0;
    } else if (!strcmp(name, "ferror")) {
        x[0] = ferror(file) != 0;
    } else if (!strcmp(name, "clearerr")) {
        clearerr(file);
    } else {
        return 0;
    }
    return 1;
}

#endif /* GUEST_STDIO_H */
