/* Offline delivery of the versioned Reflourished startup archive. */
static const char kStartupCdnUrl[] = "https://reflourished.ducnguyen.org/cdn/1.5.0.main.tar";
static const char kStartupCdnPath[] = "/sdcard/No_Backup/1.5.0.main.tar";

static const wchar_t *startup_cdn_root(const wchar_t *local, const wchar_t *packaged)
{
    startup_stat info;
    if (local && !startup_file_stat(local, kStartupCdnPath, &info) && info.size > 0)
        return local;
    if (packaged && !startup_file_stat(packaged, kStartupCdnPath, &info) && info.size > 0)
        return packaged;
    return NULL;
}

static int startup_http_transaction(void *cpu, unsigned slot, unsigned long long *x,
                                    startup_local_ref *receiver, const char *name)
{
    if (slot >= JNI_NEW_OBJECT && slot <= JNI_NEW_OBJECT_A && !strcmp(name, "<init>")) {
        uint64_t native, method_handle, url_handle;
        if (slot == JNI_NEW_OBJECT_V) {
            startup_va_list args;
            memcpy(&args, startup_host_ptr(cpu, x[3]), sizeof args);
            native = startup_va_word(cpu, &args, 0);
            method_handle = startup_va_word(cpu, &args, 0);
            url_handle = startup_va_word(cpu, &args, 0);
        } else if (slot == JNI_NEW_OBJECT_A) {
            const uint64_t *args = (const uint64_t *)startup_host_ptr(cpu, x[3]);
            native = args[0];
            method_handle = args[1];
            url_handle = args[2];
        } else {
            native = x[3];
            method_handle = x[4];
            url_handle = x[5];
        }
        const startup_local_ref *method = *startup_local(cpu, method_handle);
        const startup_local_ref *url = *startup_local(cpu, url_handle);
        const char *value = url && url->is_string ? url->text : "";
        x[0] = startup_new_ref(cpu, value, CLASS_HTTP_TRANSACTION, 0, -1, 0);
        if (x[0]) {
            startup.locals->is_string = 0;
            startup.locals->native_handle = native;
            startup.locals->http_archive = method && method->is_string && !strcmp(method->text, "GET") &&
                                           !strcmp(value, kStartupCdnUrl);
        }
        return x[0] != 0;
    }
    if (!receiver) return 0;
    if (slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) {
        if (!strcmp(name, "Start")) {
            receiver->http_pending = 1;
            return 1;
        }
        if (!strcmp(name, "Release")) {
            receiver->http_pending = 0;
            receiver->http_delivering = 0;
            return 1;
        }
        return !strcmp(name, "SetRequestHeader") || !strcmp(name, "SetRequestBody") ||
               !strcmp(name, "SetBasicAuth") || !strcmp(name, "SetTimeout");
    }
    if (slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V) {
        if (!strcmp(name, "GetStatusCode")) { x[0] = receiver->http_length ? 200 : 0; return 1; }
        if (!strcmp(name, "GetResponseLength")) { x[0] = receiver->http_length; return 1; }
    }
    if (slot != JNI_CALL_OBJECT_METHOD && slot != JNI_CALL_OBJECT_METHOD_V) return 0;
    if (!strcmp(name, "GetHumanReadableUrl")) {
        x[0] = startup_new_local(cpu, receiver->text);
        return x[0] != 0;
    }
    if (!strcmp(name, "GetStatusLine")) {
        x[0] = receiver->http_length ? startup_new_local(cpu, "OK") : 0;
        return 1;
    }
    if (strcmp(name, "GetResponseHeader")) return 0;

    const uint64_t key_handle = slot == JNI_CALL_OBJECT_METHOD_V ? startup_jni_object_arg(cpu, x[3]) : x[3];
    const startup_local_ref *key = *startup_local(cpu, key_handle);
    char value[80] = "";
    if (key && key->is_string && receiver->http_length) {
        if (!_stricmp(key->text, "Content-Length")) {
            snprintf(value, sizeof value, "%u", receiver->http_length);
        } else if (!_stricmp(key->text, "Content-Type")) {
            memcpy(value, "application/x-tar", sizeof "application/x-tar");
        } else if (!_stricmp(key->text, "Date")) {
            SYSTEMTIME time;
            GetSystemTime(&time);
            static const char *const days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
            static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
            snprintf(value, sizeof value, "%s, %02u %s %u %02u:%02u:%02u GMT", days[time.wDayOfWeek],
                     time.wDay, months[time.wMonth - 1], time.wYear, time.wHour, time.wMinute, time.wSecond);
        }
    }
    x[0] = value[0] ? startup_new_local(cpu, value) : 0;
    return 1;
}

static int startup_http_exchange(void *cpu, startup_local_ref *request)
{
    enum { chunk_bytes = 16384, max_archive_bytes = 16 * 1024 * 1024 };
    unsigned long long args[] = {startup.env, startup_guest_ptr(cpu, request), request->native_handle, 0, 0};
    HANDLE file = NULL;
    LARGE_INTEGER length;
    int result = 0;
    if (!args[2]) return 0;
    if (!startup_has_code(startup.native_pc[NATIVE_HTTP_ERROR])) return 1;
    if (request->http_archive && startup.cdn_storage_root &&
        startup_has_code(startup.native_pc[NATIVE_HTTP_RESPONSE]) &&
        startup_has_code(startup.native_pc[NATIVE_HTTP_DATA]) &&
        startup_has_code(startup.native_pc[NATIVE_HTTP_COMPLETE]) &&
        !startup_open_readonly(startup.cdn_storage_root, kStartupCdnPath, &file) &&
        GetFileSizeEx(file, &length) && length.QuadPart > 0 && length.QuadPart <= max_archive_bytes) {
        args[3] = startup_new_ref(cpu, NULL, 0, 0, chunk_bytes, 1);
    }
    if (args[3]) {
        unsigned remaining = (unsigned)length.QuadPart;
        request->http_length = remaining;
        request->http_delivering = 1;
        result = startup_guest_callback(cpu, startup.native_pc[NATIVE_HTTP_RESPONSE], args, 3);
        request = *startup_local(cpu, args[1]);
        while (!result && remaining && request && request->http_delivering) {
            startup_local_ref *buffer = *startup_local(cpu, args[3]);
            const DWORD bytes = remaining > chunk_bytes ? chunk_bytes : remaining;
            DWORD got = 0;
            if (!buffer || startup_read_file(file, buffer->text, bytes, &got) || got != bytes) break;
            remaining -= got;
            args[4] = got;
            result = startup_guest_callback(cpu, startup.native_pc[NATIVE_HTTP_DATA], args, 5);
            request = *startup_local(cpu, args[1]);
        }
        startup_local_ref **link = startup_local(cpu, args[3]);
        if (*link) {
            startup_local_ref *buffer = *link;
            *link = buffer->next;
            HeapFree(startup.heap, 0, buffer);
        }
        if (!result && request && request->http_delivering) {
            request->http_delivering = 0;
            result = startup_guest_callback(cpu, startup.native_pc[remaining ? NATIVE_HTTP_ERROR : NATIVE_HTTP_COMPLETE], args, 3);
            if (!result && !remaining && startup.video && startup.video->progress) {
                startup.video->progress(startup.video->context, "read cached startup archive",
                                        startup.result->obb_bytes_read);
            }
        }
    } else {
        result = startup_guest_callback(cpu, startup.native_pc[NATIVE_HTTP_ERROR], args, 3);
    }
    if (file) CloseHandle(file);
    return result;
}

static int startup_pump_http(void *cpu)
{
    for (unsigned delivered = 0; delivered < 16; ++delivered) {
        startup_local_ref *request = startup.locals;
        while (request && !request->http_pending) request = request->next;
        if (!request) break;
        request->http_pending = 0;
        if (startup_http_exchange(cpu, request)) {
            startup.result->fault = 1;
            return 0;
        }
    }
    return 1;
}
