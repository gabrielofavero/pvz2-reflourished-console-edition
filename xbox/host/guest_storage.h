/* Android external storage for the guest startup probe. SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_STORAGE_H
#define GUEST_STORAGE_H

/* Bionic LP64 statfs and statfs64 use the same layout. */
typedef struct {
    int64_t type, block_size, blocks, blocks_free, blocks_available, files, files_free;
    int32_t fsid[2];
    int64_t name_max, fragment_size, flags, reserved[4];
} startup_statfs;

typedef struct {
    uint64_t device, inode;
    uint32_t mode, links, uid, gid;
    uint64_t rdev, pad;
    int64_t size;
    int32_t block_size, pad2;
    int64_t blocks, access_sec, access_ns, modify_sec, modify_ns, change_sec, change_ns;
    uint32_t reserved[2];
} startup_stat;

typedef struct {
    uint64_t inode;
    int64_t offset;
    uint16_t record_length;
    uint8_t type;
    char name[256];
} startup_dirent;

typedef struct startup_directory {
    struct startup_directory *next;
    HANDLE search;
    int first;
    WIN32_FIND_DATAW data;
    startup_dirent entry;
} startup_directory;

static int startup_storage_error(DWORD error)
{
    switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND: return 2; /* ENOENT */
    case ERROR_ACCESS_DENIED: return 13; /* EACCES */
    case ERROR_DIRECTORY: return 20; /* ENOTDIR */
    case ERROR_INVALID_NAME: return 22; /* EINVAL */
    case ERROR_FILENAME_EXCED_RANGE: return 36; /* ENAMETOOLONG */
    default: return 5; /* EIO */
    }
}

/* /sdcard is rooted in the host's application data directory. Accept Android
 * separators and keep guest components from being interpreted as Windows paths. */
static const char *startup_storage_normalize(const char *path)
{
    while (path[0] == '/' && path[1] == '/') ++path;
    return path;
}

static int startup_storage_path(const wchar_t *root, const char *path, wchar_t out[MAX_PATH])
{
    const char prefix[] = "/sdcard";
    path = startup_storage_normalize(path);
    if (strncmp(path, prefix, sizeof prefix - 1)) return 2; /* ENOENT */
    path += sizeof prefix - 1;
    if (*path && *path != '/') return 2;
    if (!root || !*root) return 2;

    size_t size = wcslen(root);
    if (size >= MAX_PATH) return 36;
    memcpy(out, root, (size + 1) * sizeof *out);
    while (*path) {
        if (*path == '/') {
            ++path;
            continue;
        }
        const size_t length = strcspn(path, "/");
        const char last = path[length - 1];
        if (length == 1 && last == '.') {
            ++path;
            continue;
        }
        if (last == '.' || last == ' ' || strcspn(path, "/\\:<>\"|?*") != length)
            return 22; /* EINVAL */
        if (length >= MAX_PATH || size + 2 >= MAX_PATH) return 36;
        if (out[size - 1] != L'\\') out[size++] = L'\\';
        const int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, (int)length,
                                              out + size, (int)(MAX_PATH - size - 1));
        if (!chars) return GetLastError() == ERROR_INSUFFICIENT_BUFFER ? 36 : 84; /* EILSEQ */
        size += chars;
        out[size] = L'\0';
        path += length;
    }
    return 0;
}

static int startup_disk_stats(const wchar_t *root, const char *path, startup_statfs *out)
{
    wchar_t host_path[MAX_PATH];
    const int error = startup_storage_path(root, path, host_path);
    if (error) return error;

    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExW(host_path, GetFileExInfoStandard, &info))
        return startup_storage_error(GetLastError());
    if (!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        if (path[strlen(path) - 1] == '/') return 20; /* ENOTDIR */
        wchar_t *slash = wcsrchr(host_path, L'\\');
        if (!slash) return 20;
        slash[1] = L'\0';
    }

    ULARGE_INTEGER available, total, free_bytes;
    if (!GetDiskFreeSpaceExW(host_path, &available, &total, &free_bytes))
        return startup_storage_error(GetLastError());

    /* Report capacity in fixed 4 KiB units, as the desktop driver does. */
    const int block_size = 4096;
    memset(out, 0, sizeof *out);
    out->block_size = out->fragment_size = block_size;
    out->blocks = total.QuadPart / block_size;
    out->blocks_free = free_bytes.QuadPart / block_size;
    out->blocks_available = available.QuadPart / block_size;
    out->name_max = 255;
    return 0;
}

static void startup_file_time(FILETIME time, int64_t *seconds, int64_t *ns)
{
    const uint64_t raw = ((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime;
    if (!raw) return;
    const int64_t ticks = (int64_t)raw - INT64_C(116444736000000000);
    *seconds = ticks / 10000000;
    *ns = (ticks % 10000000) * 100;
    if (*ns < 0) {
        --*seconds;
        *ns += 1000000000;
    }
}

static int startup_file_stat(const wchar_t *root, const char *path, startup_stat *out)
{
    wchar_t host_path[MAX_PATH];
    const int error = startup_storage_path(root, path, host_path);
    if (error) return error;
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExW(host_path, GetFileExInfoStandard, &info))
        return startup_storage_error(GetLastError());
    const int directory = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (!directory && path[strlen(path) - 1] == '/') return 20; /* ENOTDIR */
    memset(out, 0, sizeof *out);
    out->mode = directory ? 0040755 : 0100644;
    out->links = 1;
    out->size = (int64_t)(((uint64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow);
    out->block_size = 4096;
    out->blocks = (out->size + 511) / 512;
    startup_file_time(info.ftLastAccessTime, &out->access_sec, &out->access_ns);
    startup_file_time(info.ftLastWriteTime, &out->modify_sec, &out->modify_ns);
    out->change_sec = out->modify_sec;
    out->change_ns = out->modify_ns;
    return 0;
}

static int startup_file_set_times(const wchar_t *path, const int64_t *seconds)
{
    FILETIME times[2];
    if (seconds) {
        const int64_t epoch = 11644473600LL;
        const uint64_t ticks_per_second = 10000000;
        for (unsigned i = 0; i < 2; ++i) {
            if (seconds[i] < -epoch || seconds[i] > (int64_t)(UINT64_MAX / ticks_per_second) - epoch)
                return 22; /* EINVAL */
            const uint64_t ticks = (uint64_t)(seconds[i] + epoch) * ticks_per_second;
            times[i].dwLowDateTime = (DWORD)ticks;
            times[i].dwHighDateTime = (DWORD)(ticks >> 32);
        }
    } else {
        GetSystemTimeAsFileTime(&times[0]);
        times[1] = times[0];
    }
    CREATEFILE2_EXTENDED_PARAMETERS parameters = {0};
    parameters.dwSize = sizeof parameters;
    parameters.dwFileFlags = FILE_FLAG_BACKUP_SEMANTICS;
    HANDLE file = CreateFile2(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              OPEN_EXISTING, &parameters);
    if (file == INVALID_HANDLE_VALUE) return startup_storage_error(GetLastError());
    const int error = SetFileTime(file, NULL, &times[0], &times[1]) ? 0 : startup_storage_error(GetLastError());
    CloseHandle(file);
    return error;
}

static int startup_open_readonly(const wchar_t *root, const char *path, HANDLE *out)
{
    wchar_t host_path[MAX_PATH];
    const int error = startup_storage_path(root, path, host_path);
    if (error) return error;
    HANDLE file = CreateFile2(host_path, GENERIC_READ, FILE_SHARE_READ,
                              OPEN_EXISTING, NULL);
    if (file == INVALID_HANDLE_VALUE) return startup_storage_error(GetLastError());
    *out = file;
    return 0;
}

static int startup_seek_file(HANDLE file, int64_t offset, uint32_t whence, uint64_t *position)
{
    if (whence > FILE_END) return 22; /* EINVAL */
    LARGE_INTEGER distance, result;
    distance.QuadPart = offset;
    if (!SetFilePointerEx(file, distance, &result, whence)) {
        const DWORD error = GetLastError();
        return error == ERROR_NEGATIVE_SEEK ? 22 : startup_storage_error(error);
    }
    *position = (uint64_t)result.QuadPart;
    return 0;
}

static int startup_read_file(HANDLE file, void *buffer, uint64_t bytes, DWORD *read)
{
    const DWORD limit = 0x7ffff000; /* Linux's maximum transfer per read. */
    *read = 0;
    if (bytes && !ReadFile(file, buffer, bytes < limit ? (DWORD)bytes : limit, read, NULL))
        return startup_storage_error(GetLastError());
    return 0;
}

#endif /* GUEST_STORAGE_H */
