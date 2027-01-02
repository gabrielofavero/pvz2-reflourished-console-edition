/* Shared by the Xbox host and the desktop AOT probe. The startup check stops at
 * the first Android service it cannot provide. SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_STARTUP_H
#define GUEST_STARTUP_H

#include "game_frame_timing.h"

#ifdef SNX_GUEST_CTORS_BEFORE_JNI

#include "game_input.h"
#include "game_gameplay_controller.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>

static int startup_main_menu_visible(void *cpu, int require_modal);
static void startup_prepare_keyboard_events(void *cpu, game_input_queue *queue);
static int startup_drain_menu_tap(void *cpu, unsigned char *buffer, size_t capacity);
static bool startup_drain_mouse_wheel(void *cpu);

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "ws2_32.lib")

enum {
    STARTUP_VM_GET_ENV = 3840,
    STARTUP_JNI_BASE = 3848,
    STARTUP_JNI_SLOTS = 233,
    STARTUP_LEGACY_GAME_SOUND = 4098,
    STARTUP_BOTTOM_HUD_POSITION = 4107,
    STARTUP_MAP_PICKER_ICON = 4108,
    STARTUP_ZEN_SPROUT_ART = 4109,
    STARTUP_ZEN_SPROUT_BOUNDS = 4110,
    JNI_FIND_CLASS = 6,
    JNI_PUSH_LOCAL_FRAME = 19,
    JNI_POP_LOCAL_FRAME = 20,
    JNI_NEW_GLOBAL_REF = 21,
    JNI_DELETE_GLOBAL_REF = 22,
    JNI_DELETE_LOCAL_REF = 23,
    JNI_IS_SAME_OBJECT = 24,
    JNI_NEW_OBJECT = 28,
    JNI_NEW_OBJECT_V = 29,
    JNI_NEW_OBJECT_A = 30,
    JNI_GET_OBJECT_CLASS = 31,
    JNI_GET_METHOD_ID = 33,
    JNI_CALL_OBJECT_METHOD = 34,
    JNI_CALL_OBJECT_METHOD_V = 35,
    JNI_CALL_BOOLEAN_METHOD = 37,
    JNI_CALL_BOOLEAN_METHOD_V = 38,
    JNI_CALL_INT_METHOD = 49,
    JNI_CALL_INT_METHOD_V = 50,
    JNI_CALL_LONG_METHOD = 52,
    JNI_CALL_LONG_METHOD_V = 53,
    JNI_CALL_FLOAT_METHOD = 55,
    JNI_CALL_FLOAT_METHOD_V = 56,
    JNI_CALL_VOID_METHOD = 61,
    JNI_CALL_VOID_METHOD_V = 62,
    JNI_GET_STATIC_METHOD_ID = 113,
    JNI_CALL_STATIC_OBJECT_METHOD = 114,
    JNI_CALL_STATIC_OBJECT_METHOD_V = 115,
    JNI_CALL_STATIC_BOOLEAN_METHOD = 117,
    JNI_CALL_STATIC_BOOLEAN_METHOD_V = 118,
    JNI_CALL_STATIC_VOID_METHOD = 141,
    JNI_CALL_STATIC_VOID_METHOD_V = 142,
    JNI_NEW_STRING_UTF = 167,
    JNI_GET_STRING_UTF_LENGTH = 168,
    JNI_GET_STRING_UTF_CHARS = 169,
    JNI_RELEASE_STRING_UTF_CHARS = 170,
    JNI_GET_ARRAY_LENGTH = 171,
    JNI_NEW_OBJECT_ARRAY = 172,
    JNI_NEW_BYTE_ARRAY = 176,
    JNI_NEW_INT_ARRAY = 179,
    JNI_NEW_LONG_ARRAY = 180,
    JNI_GET_BYTE_ARRAY_ELEMENTS = 184,
    JNI_GET_INT_ARRAY_ELEMENTS = 187,
    JNI_GET_LONG_ARRAY_ELEMENTS = 188,
    JNI_RELEASE_BYTE_ARRAY_ELEMENTS = 192,
    JNI_RELEASE_INT_ARRAY_ELEMENTS = 195,
    JNI_RELEASE_LONG_ARRAY_ELEMENTS = 196,
    JNI_GET_BYTE_ARRAY_REGION = 200,
    JNI_GET_INT_ARRAY_REGION = 203,
    JNI_GET_LONG_ARRAY_REGION = 204,
    JNI_SET_BYTE_ARRAY_REGION = 208,
    JNI_SET_INT_ARRAY_REGION = 211,
    JNI_SET_LONG_ARRAY_REGION = 212,
    JNI_REGISTER_NATIVES = 215,
    JNI_GET_PRIMITIVE_ARRAY_CRITICAL = 222,
    JNI_RELEASE_PRIMITIVE_ARRAY_CRITICAL = 223,
    JNI_EXCEPTION_CHECK = 228,
    JNI_NEW_DIRECT_BYTE_BUFFER = 229,
    JNI_GET_DIRECT_BUFFER_ADDRESS = 230,
    JNI_GET_DIRECT_BUFFER_CAPACITY = 231,
    JNI_VERSION_1_4 = 0x10004,
    JNI_VERSION_1_6 = 0x10006,
    STARTUP_RANDOM_FD = 3,
    STARTUP_SOCKET_FD_BASE = 4,
    STARTUP_SOCKET_FD_COUNT = 16,
    STARTUP_STORAGE_FD_BASE = STARTUP_SOCKET_FD_BASE + STARTUP_SOCKET_FD_COUNT,
};

enum {
    CLASS_GAME_APP = 1,
    CLASS_DOWNLOADER,
    CLASS_ACTIVITY,
    CLASS_NIMBLE_CALLBACK,
    CLASS_CLASS,
    CLASS_OBJECT,
    CLASS_CLASS_LOADER,
    CLASS_NIMBLE_REGISTRAR,
    CLASS_NIMBLE_LOG,
    CLASS_NIMBLE_ILOG,
    CLASS_SURFACE_VIEW,
    CLASS_HTTP_PROXY,
    CLASS_CLOUD,
    CLASS_PLAY_CONNECT,
    CLASS_PLAY_ACHIEVEMENTS,
    CLASS_PLAY_LEADERBOARD,
    CLASS_NOTIFICATION,
    CLASS_NIMBLE_UTILITY,
    CLASS_HTTP_TRANSACTION,
    CLASS_NIMBLE_MTX,
    CLASS_NIMBLE_IMTX,
    CLASS_NIMBLE_NETWORK,
    CLASS_NIMBLE_INETWORK,
    CLASS_NIMBLE_NETWORK_STATUS,
    CLASS_ENUM,
    CLASS_NIMBLE_SYNERGY,
    CLASS_NIMBLE_ISYNERGY,
    CLASS_JAVA_COLLECTION,
    CLASS_JAVA_LIST,
    CLASS_JAVA_ITERATOR,
    CLASS_NONFATAL_LOGGER,
    REF_CLASS_LOADER,
    METHOD_GET_CLASS_LOADER,
    METHOD_LOAD_CLASS,
    METHOD_REGISTER_COMPONENT,
    METHOD_LOG_COMPONENT,
    METHOD_MTX_COMPONENT,
    METHOD_NETWORK_COMPONENT,
    METHOD_SYNERGY_COMPONENT,
    METHOD_SYNERGY_DATA_AVAILABLE,
    METHOD_ENUM_ORDINAL,
    METHOD_LOG_THRESHOLD,
    METHOD_LOG_WRITE,
    METHOD_GET_UUID,
    METHOD_DEBUG_PAUSE,
    METHOD_NIMBLE_CALLBACK_INIT,
    METHOD_NIMBLE_REGISTER_RECEIVER,
    METHOD_HAS_CRASH_REPORT,
    METHOD_MAIN_EXPANSION_PATH,
    METHOD_LOG_NONFATAL_ERROR,
    METHOD_GAME_BRIDGE_FIRST,
};

#define STARTUP_EXCEPTION ((DWORD)0xE0565A32)
#define STARTUP_OBB_PATH "/sdcard/Android/obb/com.ea.game.pvz2_rfl/main.675.com.ea.game.pvz2_rfl.obb"

typedef struct {
    int attempted;
    unsigned constructors;
    int jni_entered;
    int jni_version;
    int nimble_jni_version;
    unsigned natives_registered;
    unsigned hooks_installed;
    unsigned threads_started;
    unsigned threads_exited;
    int ok;
    int fault;
    int unhandled_svc;
    unsigned long long entry;
    unsigned long long worker_entry;
    unsigned long long first_uninstalled_hook;
    const char *launch_step;
    unsigned launch_natives_registered;
    int launch_ok;
    int will_finish_ok;
    unsigned frames_drawn;
    uint64_t obb_bytes_read;
    char detail[128];
} guest_startup_result;

typedef struct {
    HMODULE gles;
    void *context;
    int (*present)(void *context, unsigned frames_drawn, unsigned target_fps, const game_frame_timing *timing);
    void (*progress)(void *context, const char *step, unsigned long long obb_bytes_read);
    void (*memory)(unsigned long long *usage, unsigned long long *limit);
    game_input_poll input;
    int (*web_link)(void *context, const char *url, int launch);
    game_menu_present menu_present;
    unsigned long long (*clock_us)(void);
    unsigned inline_glyphs;
    game_inline_draw draw_inline;
} guest_startup_video;

typedef struct startup_exit_callback {
    unsigned long long function, argument, dso;
    struct startup_exit_callback *next;
} startup_exit_callback;

typedef struct {
    uint32_t flags, padding;
    uint64_t handler, mask, restorer;
} startup_sigaction;

typedef struct {
    uint32_t flags, padding;
    uint64_t stack_base, stack_size, guard_size;
    int32_t policy, priority;
    char reserved[16];
} startup_thread_attr;

typedef struct {
    int32_t fields[9];
    int64_t gmtoff;
    uint64_t zone;
} startup_tm;

typedef struct startup_thread {
    struct startup_thread *next;
    HANDLE handle;
    void *cpu;
    void *stack_memory;
    unsigned long long entry, argument, stack_top;
    unsigned long long guest_errno, locale, exit_value;
    unsigned id;
    int started, exiting, finished, detached, joining, joined;
    int running_unlocked;
    char error_text[96];
    char path_part[4096];
    startup_tm local_time;
    char time_zone[64];
} startup_thread;

typedef struct startup_condition {
    struct startup_condition *next;
    unsigned long long address;
    CONDITION_VARIABLE changed;
    unsigned waiters;
} startup_condition;

typedef struct {
    DWORD index;
    unsigned long long destructor;
} startup_pthread_key;

/* The native declarations used during libPVZ2's JNI_OnLoad, verified against
 * the pinned APK. The initialization signature also matches Darwin's driver. */
#define SEXY_FRAMEWORK "com/popcap/SexyAppFramework/"
static const char *const kStartupClasses[] = {
    NULL,  /* JNI null handle */
    SEXY_FRAMEWORK "AndroidGameApp",
    "com/popcap/PvZ2/PvZ2DownloaderService",
    SEXY_FRAMEWORK "SexyAppFrameworkActivity",
    "com/ea/nimble/bridge/BaseNativeCallback",
    "java/lang/Class",
    "java/lang/Object",
    "java/lang/ClassLoader",
    "com/ea/nimble/bridge/NimbleCppComponentRegistrar",
    "com/ea/nimble/Log",
    "com/ea/nimble/ILog",
    SEXY_FRAMEWORK "AndroidSurfaceView",
    SEXY_FRAMEWORK "AndroidHttpProxy",
    SEXY_FRAMEWORK "cloud/Cloud",
    SEXY_FRAMEWORK "GooglePlay/GooglePlayConnect",
    SEXY_FRAMEWORK "GooglePlay/GooglePlayAchievements",
    SEXY_FRAMEWORK "GooglePlay/GooglePlayLeaderboard",
    SEXY_FRAMEWORK "AndroidNotification",
    "com/ea/nimble/Utility",
    SEXY_FRAMEWORK "AndroidHttpTransaction",
    "com/ea/nimble/mtx/NimbleMTX",
    "com/ea/nimble/mtx/INimbleMTX",
    "com/ea/nimble/Network",
    "com/ea/nimble/INetwork",
    "com/ea/nimble/Network$Status",
    "java/lang/Enum",
    "com/ea/nimble/SynergyEnvironment",
    "com/ea/nimble/ISynergyEnvironment",
    "java/util/Collection",
    "java/util/List",
    "java/util/Iterator",
    SEXY_FRAMEWORK "CrashlyticsNonFatalErrorLogger",
};
static const struct {
    unsigned class_handle;
    const char *name;
    const char *signature;
} kStartupNatives[] = {
    {CLASS_GAME_APP, "Native_GameAppInitialize", "(L" SEXY_FRAMEWORK "AndroidSurfaceView;"
        "L" SEXY_FRAMEWORK "AndroidHttpProxy;L" SEXY_FRAMEWORK "cloud/Cloud;"
        "L" SEXY_FRAMEWORK "GooglePlay/GooglePlayConnect;"
        "L" SEXY_FRAMEWORK "GooglePlay/GooglePlayAchievements;"
        "L" SEXY_FRAMEWORK "GooglePlay/GooglePlayLeaderboard;"
        "L" SEXY_FRAMEWORK "AndroidNotification;)Z"},
    {CLASS_GAME_APP, "Native_GameAppTeardown", "()V"},
    {CLASS_DOWNLOADER, "Native_getGooglePlayAPIKey", "()Ljava/lang/String;"},
    {CLASS_ACTIVITY, "Native_createNativeApplicationLifecycleObserver", "()V"},
    {CLASS_GAME_APP, "Native_NotifyAppRunning", "(Z)V"},
    {CLASS_GAME_APP, "Native_NotifyAudioGainedFocus", "()V"},
    {CLASS_GAME_APP, "Native_NotifyAudioLostFocus", "()V"},
    {CLASS_GAME_APP, "Native_NotifyFocusChange", "(Z)V"},
    {CLASS_GAME_APP, "Native_NotifySurfaceChange", "(Z)V"},
    {CLASS_GAME_APP, "Native_applicationDidBecomeActive", "()V"},
    {CLASS_GAME_APP, "Native_applicationDidEnterBackground", "()V"},
    {CLASS_GAME_APP, "Native_applicationDidFinishLaunching", "()V"},
    {CLASS_GAME_APP, "Native_applicationWillBecomeForeground", "()V"},
    {CLASS_GAME_APP, "Native_applicationWillFinishLaunching", "(Ljava/lang/String;)V"},
    {CLASS_GAME_APP, "Native_applicationWillResignActive", "()V"},
    {CLASS_GAME_APP, "Native_applicationWillTerminate", "()V"},
    {CLASS_GAME_APP, "Native_onOrientationChanged", "(II)V"},
    {CLASS_GAME_APP, "Native_setStartUrl", "(Ljava/lang/String;)V"},
    {CLASS_SURFACE_VIEW, "Native_onDrawFrame", "()V"},
    {CLASS_SURFACE_VIEW, "Native_onSurfaceChanged", "(II)V"},
    {CLASS_SURFACE_VIEW, "Native_onSurfaceCreated", "()V"},
    {CLASS_SURFACE_VIEW, "PumpMessageQueue", "()V"},
    {CLASS_CLOUD, "Native_CloudStateLoaded", "(Ljava/lang/String;)V"},
    {CLASS_CLOUD, "Native_AuthStatusChanged", "(Z)V"},
    {CLASS_HTTP_PROXY, "Native_OnConnectivityChanged", "()V"},
    {CLASS_HTTP_TRANSACTION, "HttpReceivedResponse", "(J)V"},
    {CLASS_HTTP_TRANSACTION, "HttpReceivedData", "(J[BI)V"},
    {CLASS_HTTP_TRANSACTION, "HttpTransactionComplete", "(J)V"},
    {CLASS_HTTP_TRANSACTION, "HttpTransactionError", "(J)V"},
    {CLASS_HTTP_TRANSACTION, "HttpTransactionCleanup", "(J)V"},
};

/* Native_GameAppInitialize caches these Android methods before calling them.
 * A known declaration can resolve independently of its host implementation. */
static const struct {
    unsigned class_handle;
    const char *name;
    const char *signature;
    const char *string_result;
} kGameMethods[] = {
    {CLASS_NIMBLE_ISYNERGY, "getSynergyId", "()Ljava/lang/String;", ""},
    {CLASS_NIMBLE_ISYNERGY, "getEADeviceId", "()Ljava/lang/String;", ""},
    {CLASS_GAME_APP, "GetBuildURL", "()Ljava/lang/String;", ""},
    {CLASS_GAME_APP, "Config_ConfigKeyExists", "(Ljava/lang/String;)Z"},
    {CLASS_GAME_APP, "Config_ConfigEraseKey", "(Ljava/lang/String;)V"},
    {CLASS_GAME_APP, "Config_ConfigReadString", "(Ljava/lang/String;)Ljava/lang/String;"},
    {CLASS_GAME_APP, "Config_ConfigReadInteger", "(Ljava/lang/String;)I"},
    {CLASS_GAME_APP, "Config_ConfigReadBoolean", "(Ljava/lang/String;)Z"},
    {CLASS_GAME_APP, "Config_ConfigWriteString", "(Ljava/lang/String;Ljava/lang/String;)Z"},
    {CLASS_GAME_APP, "Config_ConfigWriteInteger", "(Ljava/lang/String;I)Z"},
    {CLASS_GAME_APP, "Config_ConfigWriteBoolean", "(Ljava/lang/String;Z)Z"},
    {CLASS_GAME_APP, "Info_SysGetProductVersion", "()I"},
    {CLASS_GAME_APP, "Info_SysGetProductVersionString", "()Ljava/lang/String;", "1.4.0"},
    {CLASS_GAME_APP, "Info_SysGetUserCurrencySymbol", "()Ljava/lang/String;", "$"},
    {CLASS_GAME_APP, "Info_SysGetUserCurrencyCode", "()Ljava/lang/String;", "USD"},
    {CLASS_GAME_APP, "Info_SysGetPackageName", "()Ljava/lang/String;", "com.ea.game.pvz2_rfl"},
    {CLASS_GAME_APP, "Info_SysGetActivityName", "()Ljava/lang/String;", "com/popcap/PvZ2/PvZ2GameActivity"},
    {CLASS_GAME_APP, "Info_SysGetIntentExtraDataString", "(Ljava/lang/String;)Ljava/lang/String;", ""},
    {CLASS_GAME_APP, "Info_SysGetUserLocale", "()Ljava/lang/String;", "en_US"},
    {CLASS_GAME_APP, "Info_SysGetCountryCodeString", "()Ljava/lang/String;", "US"},
    {CLASS_GAME_APP, "Device_GetCurrentUIOrientation", "()I"},
    {CLASS_GAME_APP, "Device_IsSupportedUIOrientation", "(I)Z"},
    {CLASS_GAME_APP, "Device_ForceRotateToOrientation", "(I)V"},
    {CLASS_GAME_APP, "Device_IsKeyboardShowing", "()Z"},
    {CLASS_GAME_APP, "Device_GetDeviceName", "()Ljava/lang/String;", "Reflourished"},
    {CLASS_GAME_APP, "Device_IsTablet", "()Z"},
    {CLASS_GAME_APP, "Device_ShowKeyboard", "()V"},
    {CLASS_GAME_APP, "Device_ShowNumericKeyboard", "()V"},
    {CLASS_GAME_APP, "Device_HideKeyboard", "()V"},
    {CLASS_GAME_APP, "Device_GetCachesDir", "()Ljava/lang/String;", "/sdcard"},
    {CLASS_GAME_APP, "Device_ExitToHome", "()V"},
    {CLASS_GAME_APP, "Device_KillApplication", "()V"},
    {CLASS_GAME_APP, "UI_ProcessEvents", "(Ljava/nio/ByteBuffer;)Z"},
    {CLASS_GAME_APP, "UI_DidRecieveFocus", "()V"},
    {CLASS_GAME_APP, "Resources_GetResourceFolder", "()Ljava/lang/String;", "/sdcard"},
    {CLASS_GAME_APP, "Resources_GetUserDataFolder", "()Ljava/lang/String;", "/sdcard"},
    {CLASS_GAME_APP, "Resources_GetCacheDataFolder", "()Ljava/lang/String;", "/sdcard"},
    {CLASS_GAME_APP, "Resources_GetAppSupportDataFolder", "()Ljava/lang/String;", "/sdcard"},
    {CLASS_GAME_APP, "Resources_GetAssetFileSize", "(Ljava/lang/String;)J"},
    {CLASS_GAME_APP, "Resources_GetAssetFileInfo", "(Ljava/lang/String;[J)Ljava/lang/String;"},
    {CLASS_GAME_APP, "Resources_GetFileSystemBlockCount", "(Ljava/lang/String;)J"},
    {CLASS_GAME_APP, "Resources_GetFileSystemBlocksFree", "(Ljava/lang/String;)J"},
    {CLASS_GAME_APP, "Resources_GetFileSystemBlockSize", "(Ljava/lang/String;)J"},
    {CLASS_GAME_APP, "Resources_GetExternalStorageDirectory", "()Ljava/lang/String;", "/sdcard"},
    {CLASS_SURFACE_VIEW, "Graphics_GetGLViewSysFBO", "()I"},
    {CLASS_SURFACE_VIEW, "Graphics_SetFramerate", "(I)V"},
    {CLASS_SURFACE_VIEW, "Graphics_GetScreenSizeInPixels", "([I)V"},
    {CLASS_SURFACE_VIEW, "Graphics_GetScreenSizeInPoints", "([I)V"},
    {CLASS_SURFACE_VIEW, "Graphics_GetPointSizeInPixels", "()F"},
    {CLASS_SURFACE_VIEW, "Graphics_GetSafeRect", "([I)V"},
    {CLASS_SURFACE_VIEW, "Graphics_IsOpenGLES20", "()Z"},
    {CLASS_SURFACE_VIEW, "Graphics_GetGLViewScaleFactor", "()F"},
    {CLASS_SURFACE_VIEW, "Graphics_SetGLViewScaleFactor", "(F)V"},
    {CLASS_SURFACE_VIEW, "Graphics_CanSetGLViewScaleFactor", "()Z"},
    {CLASS_GAME_APP, "Diag_GetDeviceID", "()Ljava/lang/String;", "UNKNOWN/EMULATOR"},
    {CLASS_GAME_APP, "Diag_GetIDForAdvertisers", "()Ljava/lang/String;"},
    {CLASS_GAME_APP, "Diag_GetOSVersion", "()Ljava/lang/String;", "Windows"},
    {CLASS_GAME_APP, "Diag_GetHardwareModel", "()Ljava/lang/String;", "x64"},
    {CLASS_GAME_APP, "Diag_GetMemoryAvailable", "()J"},
    {CLASS_GAME_APP, "Diag_GetMemoryUsed", "()J"},
    {CLASS_GAME_APP, "Diag_GetMemoryTotal", "()J"},
    {CLASS_GAME_APP, "isValidUrl", "(Ljava/lang/String;)Z"},
    {CLASS_GAME_APP, "Web_SysOpenURL", "(Ljava/lang/String;)Z"},
    {CLASS_HTTP_PROXY, "GetNetworkStatus", "()I"},
    {CLASS_NIMBLE_IMTX, "refreshAvailableCatalogItems", "()V"},
    {CLASS_NIMBLE_IMTX, "getAvailableCatalogItems", "()Ljava/util/List;"},
    {CLASS_NIMBLE_IMTX, "getPendingTransactions", "()Ljava/util/List;"},
    {CLASS_NIMBLE_IMTX, "getPurchasedTransactions", "()Ljava/util/List;"},
    {CLASS_NIMBLE_IMTX, "getRecoveredTransactions", "()Ljava/util/List;"},
    {CLASS_JAVA_COLLECTION, "iterator", "()Ljava/util/Iterator;"},
    {CLASS_JAVA_LIST, "iterator", "()Ljava/util/Iterator;"},
    {CLASS_JAVA_LIST, "size", "()I"},
    {CLASS_JAVA_LIST, "add", "(Ljava/lang/Object;)Z"},
    {CLASS_JAVA_ITERATOR, "hasNext", "()Z"},
    {CLASS_JAVA_ITERATOR, "next", "()Ljava/lang/Object;"},
    {CLASS_NIMBLE_INETWORK, "getStatus", "()Lcom/ea/nimble/Network$Status;"},
    {CLASS_HTTP_TRANSACTION, "<init>", "(JLjava/lang/String;Ljava/lang/String;)V"},
    {CLASS_HTTP_TRANSACTION, "SetRequestHeader", "(Ljava/lang/String;Ljava/lang/String;)V"},
    {CLASS_HTTP_TRANSACTION, "SetRequestBody", "([B)V"},
    {CLASS_HTTP_TRANSACTION, "GetRequestBody", "()[B"},
    {CLASS_HTTP_TRANSACTION, "SetBasicAuth", "(Ljava/lang/String;Ljava/lang/String;)V"},
    {CLASS_HTTP_TRANSACTION, "GetHumanReadableUrl", "()Ljava/lang/String;"},
    {CLASS_HTTP_TRANSACTION, "SetTimeout", "(I)V"},
    {CLASS_HTTP_TRANSACTION, "Start", "()V"},
    {CLASS_HTTP_TRANSACTION, "GetStatusCode", "()I"},
    {CLASS_HTTP_TRANSACTION, "GetStatusLine", "()Ljava/lang/String;"},
    {CLASS_HTTP_TRANSACTION, "GetResponseLength", "()I"},
    {CLASS_HTTP_TRANSACTION, "GetResponseHeader", "(Ljava/lang/String;)Ljava/lang/String;"},
    {CLASS_HTTP_TRANSACTION, "Release", "()V"},
    {CLASS_CLOUD, "Cloud_Connect", "()V"},
    {CLASS_CLOUD, "Cloud_attemptSilentSync", "()V"},
    {CLASS_CLOUD, "Cloud_SetPcpId", "(Ljava/lang/String;)V"},
    {CLASS_CLOUD, "Cloud_GetPcpId", "()Ljava/lang/String;"},
    {CLASS_CLOUD, "Cloud_RequestAuthCode", "(Ljava/lang/String;Lcom/popcap/SexyAppFramework/cloud/AuthCodeRequestCallback;)V"},
    {CLASS_PLAY_CONNECT, "Play_Connect", "()V"},
    {CLASS_PLAY_CONNECT, "Play_IsConnected", "()Z"},
    {CLASS_PLAY_CONNECT, "Play_Connect_Silent", "()V"},
    {CLASS_PLAY_CONNECT, "Play_Disconnect", "()V"},
    {CLASS_PLAY_ACHIEVEMENTS, "Play_ResetAchievements", "()V"},
    {CLASS_PLAY_ACHIEVEMENTS, "Play_QueueAchievement_Percentage", "(Ljava/lang/String;F)V"},
    {CLASS_PLAY_ACHIEVEMENTS, "Play_ShowAchievementView", "()V"},
    {CLASS_PLAY_LEADERBOARD, "Play_SubmitScoreToLeaderboard", "(ILjava/lang/String;)V"},
    {CLASS_PLAY_LEADERBOARD, "Play_ShowLeaderboardView", "(Ljava/lang/String;)V"},
    {CLASS_PLAY_LEADERBOARD, "Play_ShowLeaderboardViewAll", "()V"},
    {CLASS_NOTIFICATION, "removeScheduledNotification", "(I)V"},
    {CLASS_NOTIFICATION, "removeAllScheduledNotifications", "()V"},
    {CLASS_NOTIFICATION, "removeScheduledNotificationsBySource", "(Ljava/lang/String;)V"},
    {CLASS_NOTIFICATION, "createNotificationChannel", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V"},
    {CLASS_NOTIFICATION, "deleteNotificationChannel", "(Ljava/lang/String;)V"},
    {CLASS_NOTIFICATION, "scheduleBasicNotification", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;IILjava/lang/String;IILjava/lang/String;Ljava/lang/String;)V"},
    {CLASS_NOTIFICATION, "getScheduledLocalNotificationsData", "()Ljava/lang/String;", "[]"},
    {CLASS_NOTIFICATION, "getTimezone", "()Ljava/lang/String;", "UTC"},
    {CLASS_NOTIFICATION, "<init>", "()V"},
};

#undef SEXY_FRAMEWORK

enum {
    NATIVE_GAME_INITIALIZE = 0,
    NATIVE_LIFECYCLE_OBSERVER = 3,
    STARTUP_NATIVE_COUNT = 4,
    NATIVE_NOTIFY_APP_RUNNING = 4,
    NATIVE_NOTIFY_AUDIO_GAINED_FOCUS = 5,
    NATIVE_NOTIFY_FOCUS = 7,
    NATIVE_NOTIFY_SURFACE_CHANGE = 8,
    NATIVE_DID_BECOME_ACTIVE = 9,
    NATIVE_DID_FINISH_LAUNCHING = 11,
    NATIVE_WILL_BECOME_FOREGROUND = 12,
    NATIVE_WILL_FINISH_LAUNCHING = 13,
    NATIVE_DRAW_FRAME = 18,
    NATIVE_SURFACE_CHANGED = 19,
    NATIVE_SURFACE_CREATED = 20,
    NATIVE_PUMP_QUEUE = 21,
    NATIVE_CLOUD_AUTH_STATUS = 23,
    NATIVE_HTTP_RESPONSE = 25,
    NATIVE_HTTP_DATA = 26,
    NATIVE_HTTP_COMPLETE = 27,
    NATIVE_HTTP_ERROR = 28,
    STARTUP_CONSTRUCTORS = 0,
    STARTUP_INITIALIZE_GAME = 1,
    STARTUP_BOOT_GAME = 2,
    STARTUP_DRAW_GAME = 3,
};
#define GUEST_NATIVE_COUNT (sizeof kStartupNatives / sizeof *kStartupNatives)

typedef struct startup_local_ref {
    struct startup_local_ref *next;
    unsigned frame;
    unsigned is_string;
    unsigned class_handle;
    int global;
    int array_length;
    unsigned element_size;
    uint64_t identity;
    uint64_t native_handle;
    int is_direct_buffer;
    uint32_t direct_capacity;
    unsigned http_length;
    int http_archive;
    int http_pending;
    int http_delivering;
    char text[1];
} startup_local_ref;

typedef struct startup_config_entry {
    struct startup_config_entry *next;
    int32_t value;
    char *string;
    char key[1];
} startup_config_entry;

typedef struct startup_aligned_allocation {
    struct startup_aligned_allocation *next;
    size_t alignment, size;
    void *bytes;
} startup_aligned_allocation;

typedef struct {
    guest_startup_result *result;
    HANDLE heap;
    unsigned long long vm;
    unsigned long long env;
    startup_local_ref *locals;
    unsigned jni_frame;
    uint64_t next_identity;
    game_surface_geometry surface;
    uint32_t gl_framebuffer;
    int32_t gl_viewport[4], gl_scissor[4];
    const guest_startup_video *video;
    unsigned long long obb_read_us, decompress_us;
    int frame_telemetry;
    game_input_queue input;
    game_menu_edges menu_edges;
    struct {
        uint64_t owner, device;
        unsigned pressed, key_pressed, keyboard_shortcuts;
        int step, adjust;
    } menu_deferred;
    game_menu_selection menu_selections[GAME_MENU_LISTS];
    game_menu_focus_state menu_focus[GAME_MENU_FOCUS_GROUPS];
    unsigned menu_title_center_slot;
    game_gameplay_controller gameplay_controller;
    game_gameplay_controller gameplay_second;
    game_menu_edges coop_gameplay_edges[2];
    struct {
        uint64_t board, secondary, chooser, chooser_board;
        uint64_t pause_owner, pause_board, pause_widget, modal_owner, modal_board, modal_source;
        uint64_t pending_pick, pending_plant, pending_chooser, pending_picker;
        uint64_t routed_device;
        uint64_t tool_cursor, tool_owner, power_owner;
        unsigned turn, generation;
        unsigned pause_wait_frames, modal_wait_frames, pick_age, pick_slots;
        unsigned samples, queue_high_water, trace_count;
        uint64_t elapsed_us;
        bool routed_wait, pause_pending, modal_seen, dropout_down, dropout_resume, active, resume_wait[2];
        game_menu_selection chooser_focus[2];
    } coop;
    struct {
        uint64_t device, token, packet;
        double time;
        const char *action;
        int column, row;
        unsigned generation, turn, player;
        uint64_t pause_owner;
    } coop_trace[64];
    game_menu_pad routed_menu_pad;
    uint64_t coop_dropout_draw, coop_dropout_drawing;
    struct {
        uint64_t board, device;
        int x, y;
        unsigned button;
        double started;
        float snowball_time;
        bool down, cancel, release, power;
    } coop_touch[2];
    game_grid_cursor zen_cursor, zen_shop_cursor;
    uint64_t zen_scene, zen_shop, zen_sprout_bank_draw;
    game_menu_rect zen_sprout_glyph;
    uint64_t almanac_power_page, almanac_power_card;
    uint64_t store_tab_owner, store_tab_requested;
    uint64_t map_events_owner, map_event_selected;
    unsigned map_event_pointer;
    bool map_events_down;
    bool gameplay_power_touch;
    bool gameplay_lawn_touch;
    int gameplay_touch_x, gameplay_touch_y;
    unsigned gameplay_touch_button;
    float snowball_launch_time;
    double snowball_press_time;
    uint64_t chooser_pending_remove;
    uint64_t chooser_bank_owner, chooser_bank_packet;
    struct {
        uint64_t owner, plant, selection, unlock_type;
        int scroll;
        bool costume;
    } chooser_details;
    uint64_t level_map_owner, level_map_selected;
    double level_map_camera_time;
    float level_map_target[2];
    int level_map_centering, level_map_confirm;
    unsigned menu_selection_group;
    int menu_news_from_title, menu_opening_news;
    int menu_announcements, menu_announcement_step, menu_announcement_select;
    int menu_announcement_pointer_down, menu_announcement_pointer_x;
    void *menu_native_title_release, *menu_native_settings_release;
    void *menu_native_editor_keyboard_done;
    uint64_t menu_tap_owner, menu_tap_widget;
    bool menu_tap_automatic;
    struct {
        uint64_t owner, widget, device;
        unsigned button, action;
        int x, y;
        bool automatic, mouse_mode;
    } menu_touch;
    uint64_t menu_highlight_widget;
    uint64_t menu_hidden_title_quest;
    uint64_t arcade_focus_owner;
    void *arcade_native_hub_update;
    void *menu_native_quest_shortcut_draw;
    void *menu_native_list_draw[2];
    void *menu_native_button_draw, *menu_native_button_icon, *menu_native_button_text;
    void *menu_native_button_background;
    void *menu_native_world_draw, *menu_native_narration_font;
    void *menu_native_narration_body;
    void *menu_native_text_draw, *menu_native_tutorial_translate, *gameplay_native_advice_draw;
    uint64_t gameplay_forced_advice, gameplay_forced_advice_source;
    uint64_t menu_world_drawing, menu_inline_button, menu_inline_button_drawing;
    game_menu_target menu_inline_target;
    game_menu_inline_glyph menu_inline_drawn, menu_inline_extra[GAME_MENU_INLINE_GLYPHS - 1];
    game_menu_target menu_profile_pencil;
    game_menu_inline_glyph menu_profile_pencil_drawn;
    game_menu_target map_popup_inline_target;
    game_menu_inline_glyph map_popup_inline_drawn;
    game_narration_glyphs narration_glyphs;
    game_menu_rect menu_inline_transform, menu_inline_clip;
    uint64_t menu_face_widget, menu_button_drawing, menu_empty_heart_widget, menu_pause_volume_label;
    game_menu_rect menu_face_icon;
    float menu_face_left_fraction;
    void *menu_native_profile_border;
    void *gameplay_native_aim_cross, *gameplay_native_plant_effects, *gameplay_native_post_sound;
    uint64_t gameplay_sounded_plant;
    unsigned menu_tap_button;
    int menu_activity, menu_layout_supported;
    uint64_t tutorial_direct_board;
    int keyboard;
    startup_config_entry *config;
    startup_aligned_allocation *aligned_allocations;
    struct startup_zlib_stream *zlib_streams;
    struct startup_gzip_file *gzip_files;
    struct startup_sl_object *sl_objects;
#ifdef PVZ2_GUEST_AUDIO
    struct guest_audio_output *sl_output;
    int sl_output_attempted;
    HANDLE sl_ready;
    startup_thread *sl_thread;
#endif
    unsigned long long armcap_value;
    unsigned long long openssl_conf_value;
    unsigned long long guest_lconv;
    unsigned long long guest_locale_name;
    unsigned long long native_pc[GUEST_NATIVE_COUNT];
    const wchar_t *storage_root;
    const wchar_t *packaged_storage_root;
    const wchar_t *cdn_storage_root;
    float gl_view_scale;
    unsigned target_fps;
    void **dispatch;
    unsigned long long code_lo, code_hi;
    unsigned long long maps_handle;
    unsigned long long null_handle;
    unsigned long long standard_streams;
    size_t maps_cursor, maps_size;
    char maps[512];
    int random_open;
    uint32_t random_state;
    int null_open, null_eof;
    SOCKET sockets[STARTUP_SOCKET_FD_COUNT];
    HANDLE storage_files[16];
    unsigned char storage_is_obb[16];
    struct startup_directory *directories;
    struct startup_file_stream *file_streams;
    int winsock_ready;
    startup_sigaction signals[65];
    startup_exit_callback *exit_callbacks;
    _locale_t c_locale;
    char ctime_text[26];
    CRITICAL_SECTION execution;
    CONDITION_VARIABLE thread_changed;
    startup_thread main_thread;
    startup_thread *workers;
    startup_condition *conditions;
    unsigned worker_count;
    int stopping, worker_fault;
    startup_pthread_key pthread_keys[8];
    unsigned pthread_key_count;
} guest_startup_state;

static guest_startup_state startup;

#ifndef PVZ2_AUDIT_HOST_EVENT
#define PVZ2_AUDIT_HOST_EVENT(cpu, kind, service, name) ((void)0)
#endif
#ifndef PVZ2_AUDIT_ANDROID_LOG
#define PVZ2_AUDIT_ANDROID_LOG(cpu, priority, tag, text, variadic) ((void)0)
#endif
#ifndef PVZ2_AUDIT_RESOLVE_CODE
#define PVZ2_AUDIT_RESOLVE_CODE(pc) false
#endif
#ifndef PVZ2_AUDIT_KEEP_LOAD_PROGRESS
#define PVZ2_AUDIT_KEEP_LOAD_PROGRESS 0
#endif
#ifndef PVZ2_AUDIT_FRAME_STAGE
#define PVZ2_AUDIT_FRAME_STAGE(stage) ((void)0)
#endif

static const char *startup_service_name(int imm)
{
    if (imm < 0) return "none";
    if (imm == STARTUP_JNI_BASE + JNI_FIND_CLASS) return "JNI.FindClass";
    if (imm == STARTUP_JNI_BASE + JNI_GET_METHOD_ID) return "JNI.GetMethodID";
    if (imm == STARTUP_JNI_BASE + JNI_CALL_OBJECT_METHOD_V) return "JNI.CallObjectMethodV";
    if (imm == STARTUP_JNI_BASE + JNI_GET_STATIC_METHOD_ID) return "JNI.GetStaticMethodID";
    if (imm == STARTUP_JNI_BASE + JNI_NEW_STRING_UTF) return "JNI.NewStringUTF";
    if (imm == STARTUP_JNI_BASE + JNI_NEW_OBJECT_ARRAY) return "JNI.NewObjectArray";
    if (imm == STARTUP_JNI_BASE + JNI_REGISTER_NATIVES) return "JNI.RegisterNatives";
    if (imm >= STARTUP_JNI_BASE && imm < STARTUP_JNI_BASE + STARTUP_JNI_SLOTS)
        return "JNI environment";
    if (imm >= STARTUP_VM_GET_ENV && imm < STARTUP_JNI_BASE) return "JavaVM";
    if (imm < SNX_GUEST_STUB_COUNT && kStubSymbols[imm]) return kStubSymbols[imm];
    return "unknown";
}

static void *startup_host_ptr(void *cpu, unsigned long long address)
{
    return (void *)((uintptr_t)*(void **)((char *)cpu + SNX_CPU_MEM) + (uintptr_t)address);
}

static unsigned long long startup_guest_ptr(void *cpu, const void *ptr)
{
    return (uintptr_t)ptr - (uintptr_t)startup_host_ptr(cpu, 0);
}

static startup_thread *startup_current_thread(void *cpu)
{
    return *(startup_thread **)((char *)cpu + SNX_CPU_THREAD);
}

static void startup_set_errno(void *cpu, int error)
{
    *(int32_t *)startup_host_ptr(cpu, startup_current_thread(cpu)->guest_errno) = error;
}

static void startup_stop(void)
{
    if (startup.result) RaiseException(STARTUP_EXCEPTION, EXCEPTION_NONCONTINUABLE, 0, NULL);
}

static int startup_has_code(unsigned long long pc)
{
    return pc >= startup.code_lo && pc < startup.code_hi && !(pc & 3) &&
           (startup.dispatch[(pc - startup.code_lo) >> 2] != NULL || PVZ2_AUDIT_RESOLVE_CODE(pc));
}

static uint64_t startup_unix_ticks(void)
{
    FILETIME time;
    GetSystemTimePreciseAsFileTime(&time);
    return (((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime)
           - UINT64_C(116444736000000000);
}

static unsigned long long startup_timing_now(void)
{
    return startup.video && startup.video->clock_us ? startup.video->clock_us() : 0;
}

#include "guest_startup_threads.h"
#include "guest_storage.h"

static void startup_hook_failure(uint32_t imm, unsigned long long site,
                                 unsigned long long replacement)
{
    if (!startup.result) return;
    startup.result->unhandled_svc = (int)imm;
    snprintf(startup.result->detail, sizeof startup.result->detail,
             "hook site 0x%llx, replacement 0x%llx", site, replacement);
    startup_stop();
}

static startup_local_ref **startup_local(void *cpu, unsigned long long handle)
{
    startup_local_ref **ref = &startup.locals;
    while (*ref && startup_guest_ptr(cpu, *ref) != handle) ref = &(*ref)->next;
    return ref;
}

static const wchar_t *startup_storage_root_for(const char *path)
{
    if (startup.packaged_storage_root && !strcmp(path, STARTUP_OBB_PATH)) {
        startup_stat file;
        if (startup_file_stat(startup.storage_root, path, &file) == 2)
            return startup.packaged_storage_root;
    }
    return startup.storage_root;
}

static unsigned long long startup_new_ref(void *cpu, const char *text, unsigned class_handle,
                                          int global, int array_length, unsigned element_size)
{
    const size_t size = text ? strlen(text) + 1 :
                        array_length > 0 ? (size_t)array_length * element_size : 0;
    startup_local_ref *ref = (startup_local_ref *)HeapAlloc(startup.heap, HEAP_ZERO_MEMORY,
                                                            sizeof *ref + size);
    if (!ref) return 0;
    ref->frame = startup.jni_frame;
    ref->is_string = text != NULL;
    ref->class_handle = class_handle;
    ref->global = global;
    ref->array_length = array_length;
    ref->element_size = element_size;
    ref->identity = ++startup.next_identity;
    if (text) memcpy(ref->text, text, size);
    ref->next = startup.locals;
    startup.locals = ref;
    return startup_guest_ptr(cpu, ref);
}

static unsigned long long startup_new_local(void *cpu, const char *text)
{
    return startup_new_ref(cpu, text, 0, 0, -1, 0);
}

/* AArch64 va_list offsets are relative to the ends of the register save areas. */
typedef struct {
    uint64_t stack, gp_top, fp_top;
    int32_t gp_offset, fp_offset;
} startup_va_list;

static uint64_t startup_va_word(void *cpu, startup_va_list *args, int floating)
{
    uint64_t address;
    if (floating && args->fp_offset < 0) {
        address = args->fp_top + args->fp_offset;
        args->fp_offset += 16;
    } else if (!floating && args->gp_offset < 0) {
        address = args->gp_top + args->gp_offset;
        args->gp_offset += 8;
    } else {
        address = args->stack;
        args->stack += 8;
    }
    uint64_t value;
    memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static unsigned long long startup_jni_object_arg(void *cpu, unsigned long long args)
{
    startup_va_list copy;
    memcpy(&copy, startup_host_ptr(cpu, args), sizeof copy);
    return startup_va_word(cpu, &copy, 0);
}

#include "guest_http.h"

static int startup_config(void *cpu, unsigned slot, unsigned long long *x, const char *name)
{
    const int exists = !strcmp(name, "Config_ConfigKeyExists");
    const int write = !strcmp(name, "Config_ConfigWriteInteger") ||
                      !strcmp(name, "Config_ConfigWriteBoolean");
    const int read = !strcmp(name, "Config_ConfigReadInteger") ||
                     !strcmp(name, "Config_ConfigReadBoolean");
    const int write_string = !strcmp(name, "Config_ConfigWriteString");
    const int read_string = !strcmp(name, "Config_ConfigReadString");
    if (!exists && !read && !write && !write_string && !read_string) return 0;
    const int variadic = slot == JNI_CALL_BOOLEAN_METHOD_V || slot == JNI_CALL_INT_METHOD_V ||
                         slot == JNI_CALL_OBJECT_METHOD_V;
    if (!variadic && slot != JNI_CALL_BOOLEAN_METHOD && slot != JNI_CALL_INT_METHOD &&
        slot != JNI_CALL_OBJECT_METHOD) return 0;
    startup_va_list args;
    if (variadic) memcpy(&args, startup_host_ptr(cpu, x[3]), sizeof args);
    const uint64_t key = variadic ? startup_va_word(cpu, &args, 0) : x[3];
    const startup_local_ref *ref = *startup_local(cpu, key);
    if (!ref || !ref->is_string) return 0;
    startup_config_entry *entry = startup.config;
    while (entry && strcmp(entry->key, ref->text)) entry = entry->next;
    // The mod checks for the key before reading it. Supply the default until it writes a value.
    const int default_60_fps = !strcmp(ref->text, "Use60FPS");
    if (exists) x[0] = entry != NULL || default_60_fps;
    else if (read) x[0] = entry ? (uint32_t)entry->value : default_60_fps;
    else if (read_string) {
        x[0] = startup_new_local(cpu, entry && entry->string ? entry->string : "");
        return x[0] != 0;
    }
    else {
        const uint64_t value = variadic ? startup_va_word(cpu, &args, 0) : x[4];
        char *string = NULL;
        if (write_string) {
            const startup_local_ref *source = *startup_local(cpu, value);
            if (!source || !source->is_string) return 0;
            const size_t length = strlen(source->text) + 1;
            string = (char *)HeapAlloc(startup.heap, 0, length);
            if (!string) { x[0] = 0; return 1; }
            memcpy(string, source->text, length);
        }
        if (!entry) {
            const size_t length = strlen(ref->text) + 1;
            entry = (startup_config_entry *)HeapAlloc(startup.heap, HEAP_ZERO_MEMORY, sizeof *entry + length);
            if (!entry) {
                if (string) HeapFree(startup.heap, 0, string);
                x[0] = 0;
                return 1;
            }
            memcpy(entry->key, ref->text, length);
            entry->next = startup.config;
            startup.config = entry;
        }
        if (entry->string) HeapFree(startup.heap, 0, entry->string);
        entry->string = string;
        entry->value = write_string ? 0 : (int32_t)value;
        x[0] = 1;
    }
    return 1;
}

/* Decode only directives whose arguments can be forwarded with the correct ABI. */
static int startup_format(void *cpu, char *dest, size_t size, const char *format,
                          startup_va_list *args, size_t *length)
{
    size_t total = 0;
    while (*format) {
        char number[96];
        const char *text = format;
        size_t count = 1;
        if (*format++ == '%') {
            const char *modifiers = format;
            while (*format && strchr("-+ #0", *format)) ++format;
            while (*format >= '0' && *format <= '9') ++format;
            const char *const precision_start = format;
            int precision_arg = 0;
            if (*format == '.') {
                ++format;
                precision_arg = *format == '*';
                if (precision_arg) ++format;
                else while (*format >= '0' && *format <= '9') ++format;
            }
            const size_t modifier_count = (size_t)(format - modifiers);
            int wide = 0;
            if (*format == 'l') {
                wide = 1; /* Android AArch64 uses LP64. */
                ++format;
                if (*format == 'l') ++format;
            }
            const char type = *format++;
            const int floating = type && strchr("feg", type) != NULL;
            if (!type || (type != '%' && (!args || !strchr("diuoxXsfcge", type)))) return 0;
            if (precision_arg && !floating && type != 's') return 0;
            if (wide && !strchr("diuoxX", type)) return 0;
            if (modifier_count && (strchr("%c", type) || (type == 's' && precision_start != modifiers))) return 0;
            if (type == '%') {
                text = "%";
            } else {
                const int precision = precision_arg ? (int32_t)startup_va_word(cpu, args, 0) : -1;
                const uint64_t value = startup_va_word(cpu, args, floating);
                if (type == 's') {
                    text = value ? (const char *)startup_host_ptr(cpu, value) : "(null)";
                    if (precision >= 0) count = strnlen(text, (size_t)precision);
                    else if (!precision_arg && modifier_count) count = strnlen(text, strtoul(modifiers + 1, NULL, 10));
                    else count = strlen(text);
                } else {
                    char directive[32];
                    if (modifier_count > sizeof directive - 5) return 0;
                    directive[0] = '%';
                    memcpy(directive + 1, modifiers, modifier_count);
                    size_t end = modifier_count + 1;
                    if (wide) {
                        directive[end++] = 'l';
                        directive[end++] = 'l';
                    }
                    directive[end++] = type;
                    directive[end] = '\0';
                    int written;
                    if (floating) {
                        double real;
                        memcpy(&real, &value, sizeof real);
                        written = precision_arg ? snprintf(number, sizeof number, directive, precision, real) :
                                                  snprintf(number, sizeof number, directive, real);
                    } else if (type == 'd' || type == 'i') {
                        written = wide ? snprintf(number, sizeof number, directive, (long long)value) :
                                         snprintf(number, sizeof number, directive, (int32_t)value);
                    } else if (type == 'c') {
                        number[0] = (char)value;
                        written = 1;
                    } else {
                        written = wide ? snprintf(number, sizeof number, directive, (unsigned long long)value) :
                                         snprintf(number, sizeof number, directive, (uint32_t)value);
                    }
                    if (written < 0 || (size_t)written >= sizeof number) return 0;
                    text = number;
                    count = (size_t)written;
                }
            }
        }
        if (size && total < size - 1) {
            const size_t left = size - 1 - total;
            memcpy(dest + total, text, count < left ? count : left);
        }
        total += count;
    }
    if (size) dest[total < size ? total : size - 1] = 0;
    *length = total;
    return 1;
}

static int startup_jni(void *cpu, unsigned slot, unsigned long long *x)
{
    if (x[0] != startup.env) return 0;
    const size_t class_count = sizeof kStartupClasses / sizeof *kStartupClasses;
    if (slot == JNI_FIND_CLASS && x[1]) {
        const char *name = (const char *)startup_host_ptr(cpu, x[1]);
        if (!strcmp(name, "FilePickerHelper")) {
            /* The mod can draw its menu without the Android import/export picker. */
            x[0] = 0;
            return 1;
        }
        for (size_t i = 1; i < class_count; ++i) {
            if (!strcmp(kStartupClasses[i], name)) {
                x[0] = i;
                return 1;
            }
        }
        snprintf(startup.result->detail, sizeof startup.result->detail, "%.127s", name);
    }
    /* The class handles are immutable and live for the entire guest startup. */
    if (slot == JNI_NEW_GLOBAL_REF) {
        if (x[1] <= REF_CLASS_LOADER) {
            x[0] = x[1];
            return 1;
        }
        const startup_local_ref *ref = *startup_local(cpu, x[1]);
        if (ref && ref->array_length < 0) {
            const char *text = ref->is_string || ref->class_handle == CLASS_HTTP_TRANSACTION ? ref->text : NULL;
            x[0] = startup_new_ref(cpu, text, ref->class_handle, 1, -1, 0);
            if (x[0]) {
                startup.locals->identity = ref->identity;
                startup.locals->is_string = ref->is_string;
                startup.locals->native_handle = ref->native_handle;
                startup.locals->is_direct_buffer = ref->is_direct_buffer;
                startup.locals->direct_capacity = ref->direct_capacity;
                startup.locals->http_archive = ref->http_archive;
            }
            return 1;
        }
    }
    if (slot == JNI_IS_SAME_OBJECT) {
        const startup_local_ref *left = *startup_local(cpu, x[1]);
        const startup_local_ref *right = *startup_local(cpu, x[2]);
        x[0] = x[1] == x[2] || (left && right && left->identity == right->identity);
        return 1;
    }
    /* Class handles are stable. Temporary objects belong to a local frame. */
    if (slot == JNI_PUSH_LOCAL_FRAME && (int32_t)x[1] >= 0) {
        ++startup.jni_frame;
        x[0] = 0;
        return 1;
    }
    if (slot == JNI_POP_LOCAL_FRAME && startup.jni_frame) {
        startup_local_ref *keep = *startup_local(cpu, x[1]);
        if (x[1] > REF_CLASS_LOADER && !keep) return 0;
        startup_local_ref **ref = &startup.locals;
        while (*ref) {
            startup_local_ref *local = *ref;
            if (local->global || local->frame != startup.jni_frame) {
                ref = &local->next;
            } else if (local == keep) {
                --local->frame;
                ref = &local->next;
            } else {
                *ref = local->next;
                HeapFree(startup.heap, 0, local);
            }
        }
        --startup.jni_frame;
        x[0] = x[1];
        return 1;
    }
    if (slot == JNI_DELETE_LOCAL_REF || slot == JNI_DELETE_GLOBAL_REF) {
        if (x[1] <= REF_CLASS_LOADER) return 1;
        startup_local_ref **ref = startup_local(cpu, x[1]);
        if (*ref && (*ref)->global == (slot == JNI_DELETE_GLOBAL_REF)) {
            startup_local_ref *local = *ref;
            *ref = local->next;
            HeapFree(startup.heap, 0, local);
            return 1;
        }
    }
    if (slot == JNI_GET_OBJECT_CLASS && x[1]) {
        /* Driver service objects use their class handle as object identity. */
        if (x[1] < class_count) {
            x[0] = x[1];
            return 1;
        }
        const startup_local_ref *ref = *startup_local(cpu, x[1]);
        if (ref && ref->class_handle) {
            x[0] = ref->class_handle;
            return 1;
        }
    }
    if (slot == JNI_GET_METHOD_ID && x[1] && x[1] < class_count && x[2] && x[3]) {
        const char *name = (const char *)startup_host_ptr(cpu, x[2]);
        const char *sig = (const char *)startup_host_ptr(cpu, x[3]);
        if (x[1] == CLASS_CLASS && !strcmp(name, "getClassLoader") &&
            !strcmp(sig, "()Ljava/lang/ClassLoader;")) {
            x[0] = METHOD_GET_CLASS_LOADER;
            return 1;
        }
        if (x[1] == CLASS_CLASS_LOADER && !strcmp(name, "loadClass") &&
            !strcmp(sig, "(Ljava/lang/String;)Ljava/lang/Class;")) {
            x[0] = METHOD_LOAD_CLASS;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_ILOG && !strcmp(name, "getThresholdLevel") && !strcmp(sig, "()I")) {
            x[0] = METHOD_LOG_THRESHOLD;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_ISYNERGY && !strcmp(name, "isDataAvailable") && !strcmp(sig, "()Z")) {
            x[0] = METHOD_SYNERGY_DATA_AVAILABLE;
            return 1;
        }
        if ((x[1] == CLASS_ENUM || x[1] == CLASS_NIMBLE_NETWORK_STATUS) &&
            !strcmp(name, "ordinal") && !strcmp(sig, "()I")) {
            x[0] = METHOD_ENUM_ORDINAL;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_CALLBACK && !strcmp(name, "<init>") && !strcmp(sig, "(I)V")) {
            x[0] = METHOD_NIMBLE_CALLBACK_INIT;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_ILOG && !strcmp(name, "writeWithTitle") &&
            !strcmp(sig, "(ILjava/lang/String;Ljava/lang/String;[Ljava/lang/Object;)V")) {
            x[0] = METHOD_LOG_WRITE;
            return 1;
        }
        if (x[1] == CLASS_GAME_APP && !strcmp(name, "Util_GetUUIDString") &&
            !strcmp(sig, "()Ljava/lang/String;")) {
            x[0] = METHOD_GET_UUID;
            return 1;
        }
        if (x[1] == CLASS_GAME_APP && !strcmp(name, "DEBUG_PauseInJava") &&
            !strcmp(sig, "(Ljava/lang/String;I)V")) {
            x[0] = METHOD_DEBUG_PAUSE;
            return 1;
        }
        for (size_t i = 0; i < sizeof kGameMethods / sizeof *kGameMethods; ++i) {
            if (x[1] == kGameMethods[i].class_handle && !strcmp(name, kGameMethods[i].name) &&
                !strcmp(sig, kGameMethods[i].signature)) {
                x[0] = METHOD_GAME_BRIDGE_FIRST + i;
                return 1;
            }
        }
        snprintf(startup.result->detail, sizeof startup.result->detail, "%.48s.%.30s %.40s",
                 kStartupClasses[x[1]], name, sig);
    }
    if (slot == JNI_GET_STATIC_METHOD_ID && x[1] && x[1] < class_count && x[2] && x[3]) {
        const char *name = (const char *)startup_host_ptr(cpu, x[2]);
        const char *sig = (const char *)startup_host_ptr(cpu, x[3]);
        if (x[1] == CLASS_NONFATAL_LOGGER && !strcmp(name, "LogNonFatalError") &&
            !strcmp(sig, "(Ljava/lang/String;)V")) {
            x[0] = METHOD_LOG_NONFATAL_ERROR;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_REGISTRAR && !strcmp(name, "register") &&
            !strcmp(sig, "(Ljava/lang/String;)V")) {
            x[0] = METHOD_REGISTER_COMPONENT;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_LOG && !strcmp(name, "getComponent") &&
            !strcmp(sig, "()Lcom/ea/nimble/ILog;")) {
            x[0] = METHOD_LOG_COMPONENT;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_MTX && !strcmp(name, "getComponent") &&
            !strcmp(sig, "()Lcom/ea/nimble/mtx/INimbleMTX;")) {
            x[0] = METHOD_MTX_COMPONENT;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_NETWORK && !strcmp(name, "getComponent") &&
            !strcmp(sig, "()Lcom/ea/nimble/INetwork;")) {
            x[0] = METHOD_NETWORK_COMPONENT;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_SYNERGY && !strcmp(name, "getComponent") &&
            !strcmp(sig, "()Lcom/ea/nimble/ISynergyEnvironment;")) {
            x[0] = METHOD_SYNERGY_COMPONENT;
            return 1;
        }
        if (x[1] == CLASS_NIMBLE_UTILITY && !strcmp(name, "registerReceiver") &&
            !strcmp(sig, "(Ljava/lang/String;Landroid/content/BroadcastReceiver;)V")) {
            x[0] = METHOD_NIMBLE_REGISTER_RECEIVER;
            return 1;
        }
        if (x[1] == CLASS_ACTIVITY && !strcmp(name, "getHasCrashReport") && !strcmp(sig, "()Z")) {
            x[0] = METHOD_HAS_CRASH_REPORT;
            return 1;
        }
        if ((x[1] == CLASS_ACTIVITY || x[1] == CLASS_GAME_APP) &&
            !strcmp(name, "FrameworkInfo_SysGetMainExpansionFilePath") &&
            !strcmp(sig, "()Ljava/lang/String;")) {
            x[0] = METHOD_MAIN_EXPANSION_PATH;
            return 1;
        }
        snprintf(startup.result->detail, sizeof startup.result->detail, "%.56s.%.24s %.44s",
                 kStartupClasses[x[1]], name, sig);
    }
    if ((slot == JNI_CALL_STATIC_BOOLEAN_METHOD || slot == JNI_CALL_STATIC_BOOLEAN_METHOD_V) &&
        x[1] == CLASS_ACTIVITY && x[2] == METHOD_HAS_CRASH_REPORT) {
        x[0] = 0;
        return 1;
    }
    if ((slot == JNI_CALL_STATIC_OBJECT_METHOD || slot == JNI_CALL_STATIC_OBJECT_METHOD_V) &&
        (x[1] == CLASS_ACTIVITY || x[1] == CLASS_GAME_APP) && x[2] == METHOD_MAIN_EXPANSION_PATH) {
        x[0] = startup_new_local(cpu, STARTUP_OBB_PATH);
        return x[0] != 0;
    }
    if ((slot == JNI_CALL_STATIC_OBJECT_METHOD || slot == JNI_CALL_STATIC_OBJECT_METHOD_V) &&
        x[1] == CLASS_NIMBLE_LOG && x[2] == METHOD_LOG_COMPONENT) {
        x[0] = CLASS_NIMBLE_ILOG;
        return 1;
    }
    if (slot == JNI_CALL_STATIC_OBJECT_METHOD || slot == JNI_CALL_STATIC_OBJECT_METHOD_V) {
        if (x[1] == CLASS_NIMBLE_MTX && x[2] == METHOD_MTX_COMPONENT) { x[0] = CLASS_NIMBLE_IMTX; return 1; }
        if (x[1] == CLASS_NIMBLE_NETWORK && x[2] == METHOD_NETWORK_COMPONENT) { x[0] = CLASS_NIMBLE_INETWORK; return 1; }
        if (x[1] == CLASS_NIMBLE_SYNERGY && x[2] == METHOD_SYNERGY_COMPONENT) {
            x[0] = CLASS_NIMBLE_ISYNERGY;
            return 1;
        }
    }
    if ((slot == JNI_CALL_STATIC_VOID_METHOD || slot == JNI_CALL_STATIC_VOID_METHOD_V) &&
        x[1] == CLASS_NONFATAL_LOGGER && x[2] == METHOD_LOG_NONFATAL_ERROR && x[3]) {
        const auto handle = slot == JNI_CALL_STATIC_VOID_METHOD_V ? startup_jni_object_arg(cpu, x[3]) : x[3];
        const auto *message = *startup_local(cpu, handle);
        if (!message || !message->is_string) return 0;
        // Preserve the diagnostic locally when Android Crashlytics is unavailable.
        PVZ2_AUDIT_HOST_EVENT(cpu, "offline", STARTUP_JNI_BASE + slot, "Crashlytics.LogNonFatalError");
        PVZ2_AUDIT_ANDROID_LOG(cpu, 6, "Crashlytics", message->text, false);
#ifdef PVZ2_NONFATAL_LOG
        PVZ2_NONFATAL_LOG(message->text);
#endif
        return 1;
    }
    if ((slot == JNI_CALL_STATIC_VOID_METHOD || slot == JNI_CALL_STATIC_VOID_METHOD_V) &&
        x[1] == CLASS_NIMBLE_UTILITY && x[2] == METHOD_NIMBLE_REGISTER_RECEIVER) {
        /* The offline startup host has no Android broadcast source. */
        PVZ2_AUDIT_HOST_EVENT(cpu, "offline", STARTUP_JNI_BASE + slot, "Nimble.registerReceiver");
        return 1;
    }
    if (slot >= JNI_NEW_OBJECT && slot <= JNI_NEW_OBJECT_A &&
        x[1] == CLASS_NIMBLE_CALLBACK && x[2] == METHOD_NIMBLE_CALLBACK_INIT) {
        x[0] = startup_new_ref(cpu, NULL, CLASS_NIMBLE_CALLBACK, 0, -1, 0);
        return x[0] != 0;
    }
    if ((slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V) &&
        x[1] == CLASS_NIMBLE_ILOG && x[2] == METHOD_LOG_THRESHOLD) {
        /* Match the desktop driver's startup logging threshold. */
        x[0] = 0;
        return 1;
    }
    if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
        x[1] == CLASS_NIMBLE_ILOG && x[2] == METHOD_LOG_WRITE) return 1;
    if ((slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V) &&
        x[1] == CLASS_NIMBLE_NETWORK_STATUS && x[2] == METHOD_ENUM_ORDINAL) {
        x[0] = 0;
        return 1;
    }
    if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
        x[1] == CLASS_GAME_APP && x[2] == METHOD_DEBUG_PAUSE) {
        /* The console host has no Java debugger to pause. */
        return 1;
    }
    if (((slot >= JNI_NEW_OBJECT && slot <= JNI_NEW_OBJECT_A) ||
         (slot >= JNI_CALL_OBJECT_METHOD && slot <= JNI_CALL_VOID_METHOD_V)) &&
        x[2] >= METHOD_GAME_BRIDGE_FIRST &&
        x[2] - METHOD_GAME_BRIDGE_FIRST < sizeof kGameMethods / sizeof *kGameMethods) {
        const size_t i = (size_t)(x[2] - METHOD_GAME_BRIDGE_FIRST);
        startup_local_ref *receiver = *startup_local(cpu, x[1]);
        const unsigned long long class_handle = receiver ? receiver->class_handle : x[1];
        const unsigned declaring_class = kGameMethods[i].class_handle;
        if (class_handle == declaring_class ||
            (class_handle == CLASS_JAVA_LIST && declaring_class == CLASS_JAVA_COLLECTION)) {
            const char *name = kGameMethods[i].name;
            if (class_handle == CLASS_NIMBLE_IMTX && !strcmp(name, "refreshAvailableCatalogItems") &&
                (slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V)) return 1;
            // The offline MTX service has no catalog entries or transactions to enumerate.
            if (slot == JNI_CALL_OBJECT_METHOD || slot == JNI_CALL_OBJECT_METHOD_V) {
                if (class_handle == CLASS_NIMBLE_IMTX && !strcmp(kGameMethods[i].signature, "()Ljava/util/List;")) {
                    x[0] = CLASS_JAVA_LIST;
                    return 1;
                }
                if (class_handle == CLASS_JAVA_LIST && !strcmp(name, "iterator")) {
                    x[0] = CLASS_JAVA_ITERATOR;
                    return 1;
                }
                if (class_handle == CLASS_JAVA_ITERATOR && !strcmp(name, "next")) {
                    x[0] = 0;
                    return 1;
                }
            }
            if (class_handle == CLASS_JAVA_ITERATOR && !strcmp(name, "hasNext") &&
                (slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V)) {
                x[0] = 0;
                return 1;
            }
            if (class_handle == CLASS_JAVA_LIST &&
                ((!strcmp(name, "size") && (slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V)) ||
                 (!strcmp(name, "add") && (slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V)))) {
                x[0] = 0;
                return 1;
            }
            if (class_handle == CLASS_NIMBLE_INETWORK && !strcmp(name, "getStatus") &&
                (slot == JNI_CALL_OBJECT_METHOD || slot == JNI_CALL_OBJECT_METHOD_V)) {
                x[0] = CLASS_NIMBLE_NETWORK_STATUS;
                return 1;
            }
            if (class_handle == CLASS_HTTP_TRANSACTION &&
                startup_http_transaction(cpu, slot, x, receiver, name)) return 1;
            if (class_handle == CLASS_GAME_APP && !strncmp(name, "Config_", 7) &&
                startup_config(cpu, slot, x, name)) return 1;
            if ((slot == JNI_CALL_OBJECT_METHOD || slot == JNI_CALL_OBJECT_METHOD_V) &&
                kGameMethods[i].string_result) {
                x[0] = startup_new_local(cpu, kGameMethods[i].string_result);
                return x[0] != 0;
            }
            if (slot >= JNI_NEW_OBJECT && slot <= JNI_NEW_OBJECT_A &&
                x[1] == CLASS_NOTIFICATION && !strcmp(name, "<init>")) {
                x[0] = startup_new_ref(cpu, NULL, CLASS_NOTIFICATION, 0, -1, 0);
                return x[0] != 0;
            }
            if ((slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V) &&
                class_handle == CLASS_HTTP_PROXY && !strcmp(name, "GetNetworkStatus")) {
                x[0] = startup.cdn_storage_root ? 2 : 0;
                return 1;
            }
            if ((slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V) &&
                class_handle == CLASS_GAME_APP &&
                (!strcmp(name, "isValidUrl") || !strcmp(name, "Web_SysOpenURL"))) {
                const uint64_t handle = slot == JNI_CALL_BOOLEAN_METHOD_V ? startup_jni_object_arg(cpu, x[3]) : x[3];
                const startup_local_ref *url = *startup_local(cpu, handle);
                x[0] = url && url->is_string && startup.video && startup.video->web_link &&
                    startup.video->web_link(startup.video->context, url->text, !strcmp(name, "Web_SysOpenURL"));
                return 1;
            }
            if (class_handle == CLASS_PLAY_CONNECT &&
                (slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V) &&
                !strcmp(name, "Play_IsConnected")) {
                x[0] = 0;
                return 1;
            }
            if ((class_handle == CLASS_PLAY_CONNECT || class_handle == CLASS_PLAY_ACHIEVEMENTS ||
                 class_handle == CLASS_PLAY_LEADERBOARD) &&
                (slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V)) {
                PVZ2_AUDIT_HOST_EVENT(cpu, "offline", STARTUP_JNI_BASE + slot, name);
                return 1; /* Google Play services are offline on Xbox. */
            }
            if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
                class_handle == CLASS_CLOUD && !strcmp(name, "Cloud_attemptSilentSync")) {
                const unsigned long long entry = startup.native_pc[NATIVE_CLOUD_AUTH_STATUS];
                if (!startup_has_code(entry)) return 0;
                /* Report the offline account state through the game's native callback. */
                PVZ2_AUDIT_HOST_EVENT(cpu, "offline", STARTUP_JNI_BASE + slot, name);
                const unsigned long long args[] = {startup.env, x[1], 0};
                if (startup_guest_callback(cpu, entry, args, 3)) startup_stop();
                return 1;
            }
            if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
                class_handle == CLASS_NOTIFICATION &&
                !strcmp(strchr(kGameMethods[i].signature, ')') + 1, "V")) {
                /* Android reminder mutations are offline on Xbox. */
                PVZ2_AUDIT_HOST_EVENT(cpu, "offline", STARTUP_JNI_BASE + slot, name);
                return 1;
            }
            if ((slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V) &&
                class_handle == CLASS_GAME_APP && (!strcmp(name, "Device_IsTablet") ||
                                                   !strcmp(name, "Device_IsKeyboardShowing"))) {
                x[0] = !strcmp(name, "Device_IsKeyboardShowing") && startup.keyboard != GAME_KEYBOARD_HIDDEN;
                return 1;
            }
            if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
                class_handle == CLASS_GAME_APP && (!strcmp(name, "Device_ShowKeyboard") ||
                !strcmp(name, "Device_ShowNumericKeyboard") || !strcmp(name, "Device_HideKeyboard"))) {
                if (startup.video && startup.video->input) {
                    startup.keyboard = !strcmp(name, "Device_HideKeyboard") ? GAME_KEYBOARD_HIDDEN :
                                       !strcmp(name, "Device_ShowNumericKeyboard") ? GAME_KEYBOARD_NUMERIC : GAME_KEYBOARD_TEXT;
                }
                return 1;
            }
            if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
                class_handle == CLASS_GAME_APP && !strcmp(name, "UI_DidRecieveFocus")) return 1;
            if ((slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V) &&
                class_handle == CLASS_GAME_APP && !strcmp(name, "UI_ProcessEvents")) {
                const uint64_t handle = slot == JNI_CALL_BOOLEAN_METHOD_V ? startup_jni_object_arg(cpu, x[3]) : x[3];
                const startup_local_ref *buffer = *startup_local(cpu, handle);
                x[0] = 0;
                if (buffer && buffer->is_direct_buffer) {
                    const size_t capacity = buffer->direct_capacity < 1024 ? buffer->direct_capacity : 1024;
                    startup_prepare_keyboard_events(cpu, &startup.input);
                    unsigned char *destination = (unsigned char *)startup_host_ptr(cpu, buffer->native_handle);
                    if (startup_drain_menu_tap(cpu, destination, capacity)) {
                        x[0] = 1;
                    } else {
                        if (!startup_drain_mouse_wheel(cpu)) {
                            startup_stop();
                            return 1;
                        }
                        x[0] = game_input_drain(&startup.input, destination, capacity, startup.surface) != 0;
                    }
                }
                return 1;
            }
            if ((slot == JNI_CALL_LONG_METHOD || slot == JNI_CALL_LONG_METHOD_V) &&
                class_handle == CLASS_GAME_APP && !strncmp(name, "Diag_GetMemory", 14)) {
                unsigned long long used = 0, total = 0, available = 0;
                if (startup.video && startup.video->memory)
                    startup.video->memory(&used, &total);
                if (total) {
                    available = used < total ? total - used : 0;
                } else {
                    MEMORYSTATUSEX memory = {0};
                    memory.dwLength = sizeof memory;
                    if (GlobalMemoryStatusEx(&memory)) {
                        total = memory.ullTotalPhys;
                        available = memory.ullAvailPhys;
                    }
                }
                if (!strcmp(name, "Diag_GetMemoryUsed")) x[0] = used;
                else if (!strcmp(name, "Diag_GetMemoryAvailable")) x[0] = available;
                else x[0] = total;
                return 1;
            }
            if ((slot == JNI_CALL_LONG_METHOD || slot == JNI_CALL_LONG_METHOD_V) &&
                class_handle == CLASS_GAME_APP && !strcmp(name, "Resources_GetAssetFileSize")) {
                const uint64_t handle = slot == JNI_CALL_LONG_METHOD_V ?
                    startup_jni_object_arg(cpu, x[3]) : x[3];
                const startup_local_ref *path = *startup_local(cpu, handle);
                startup_stat file;
                x[0] = path && path->is_string &&
                       !startup_file_stat(startup_storage_root_for(path->text), path->text, &file) &&
                       (file.mode & 0100000) ? (uint64_t)file.size : UINT64_MAX;
                return 1;
            }
            if ((slot == JNI_CALL_OBJECT_METHOD || slot == JNI_CALL_OBJECT_METHOD_V) &&
                class_handle == CLASS_GAME_APP && !strcmp(name, "Resources_GetAssetFileInfo")) {
                x[0] = 0; /* Let the engine open external storage directly. */
                return 1;
            }
            if ((slot == JNI_CALL_VOID_METHOD || slot == JNI_CALL_VOID_METHOD_V) &&
                class_handle == CLASS_SURFACE_VIEW) {
                if (!strcmp(name, "Graphics_SetFramerate")) {
                    const uint32_t rate = (uint32_t)(slot == JNI_CALL_VOID_METHOD_V ?
                        startup_jni_object_arg(cpu, x[3]) : x[3]);
                    // The mod also requests an uncapped rate during loading. Keep console VSync.
                    startup.target_fps = rate == 30 ? 30 : 60;
                    return 1;
                }
                if (!strcmp(name, "Graphics_SetGLViewScaleFactor")) {
                    double requested;
                    if (slot == JNI_CALL_VOID_METHOD_V) {
                        startup_va_list args;
                        memcpy(&args, startup_host_ptr(cpu, x[3]), sizeof args);
                        const uint64_t bits = startup_va_word(cpu, &args, 1);
                        memcpy(&requested, &bits, sizeof requested);
                    } else {
                        memcpy(&requested, (char *)cpu + SNX_CPU_V, sizeof requested);
                    }
                    if (requested > 0.0 && requested <= 16.0) startup.gl_view_scale = (float)requested;
                    return 1;
                }
                const bool screen_pixels = !strcmp(name, "Graphics_GetScreenSizeInPixels");
                const bool screen_size = screen_pixels || !strcmp(name, "Graphics_GetScreenSizeInPoints");
                if (screen_size || !strcmp(name, "Graphics_GetSafeRect")) {
                    const unsigned long long handle = slot == JNI_CALL_VOID_METHOD_V ?
                        startup_jni_object_arg(cpu, x[3]) : x[3];
                    startup_local_ref *array = *startup_local(cpu, handle);
                    if (!array || array->element_size != sizeof(int32_t) ||
                        array->array_length < (screen_size ? 2 : 4)) return 0;
                    const int32_t values[4] = {
                        screen_pixels ? startup.surface.display_width : screen_size ? startup.surface.width : 0,
                        screen_pixels ? startup.surface.display_height : screen_size ? startup.surface.height : 0, 0, 0};
                    memcpy(array->text, values, (screen_size ? 2 : 4) * sizeof values[0]);
                    return 1;
                }
            }
            if (class_handle == CLASS_SURFACE_VIEW) {
                if ((slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V) &&
                    !strcmp(name, "Graphics_GetGLViewSysFBO")) {
                    x[0] = 0; /* The EGL default framebuffer. */
                    return 1;
                }
                if ((slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V) &&
                    (!strcmp(name, "Graphics_CanSetGLViewScaleFactor") || !strcmp(name, "Graphics_IsOpenGLES20"))) {
                    x[0] = 1;
                    return 1;
                }
                if ((slot == JNI_CALL_FLOAT_METHOD || slot == JNI_CALL_FLOAT_METHOD_V) &&
                    (!strcmp(name, "Graphics_GetGLViewScaleFactor") || !strcmp(name, "Graphics_GetPointSizeInPixels"))) {
                    const float point_size = startup.surface.height > 0 ?
                        (float)startup.surface.display_height / startup.surface.height : 1.0f;
                    const float scale = !strcmp(name, "Graphics_GetGLViewScaleFactor") ? startup.gl_view_scale : point_size;
                    memcpy((char *)cpu + SNX_CPU_V, &scale, sizeof scale);
                    return 1;
                }
            }
            if ((slot == JNI_CALL_INT_METHOD || slot == JNI_CALL_INT_METHOD_V) &&
                class_handle == CLASS_GAME_APP) {
                if (!strcmp(name, "Info_SysGetProductVersion")) {
                    x[0] = 675;
                    return 1;
                }
                if (!strcmp(name, "Device_GetCurrentUIOrientation")) {
                    x[0] = 4; /* Landscape right. */
                    return 1;
                }
            }
            snprintf(startup.result->detail, sizeof startup.result->detail, "%.46s.%.40s %.37s",
                     kStartupClasses[class_handle], name, kGameMethods[i].signature);
        }
    }
    if ((slot == JNI_CALL_BOOLEAN_METHOD || slot == JNI_CALL_BOOLEAN_METHOD_V) &&
        x[1] == CLASS_NIMBLE_ISYNERGY && x[2] == METHOD_SYNERGY_DATA_AVAILABLE) {
        x[0] = 0; /* The offline environment has no Synergy data. */
        PVZ2_AUDIT_HOST_EVENT(cpu, "offline", STARTUP_JNI_BASE + slot, "Synergy.dataAvailable");
        return 1;
    }
    if ((slot == JNI_CALL_OBJECT_METHOD || slot == JNI_CALL_OBJECT_METHOD_V) &&
        x[1] == CLASS_GAME_APP && x[2] == METHOD_GET_UUID) {
        unsigned char uuid[16];
        if (BCryptGenRandom(NULL, uuid, sizeof uuid, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return 0;
        uuid[6] = (uuid[6] & 0x0f) | 0x40;
        uuid[8] = (uuid[8] & 0x3f) | 0x80;
        char text[37];
        const char hex[] = "0123456789abcdef";
        char *out = text;
        for (size_t i = 0; i < sizeof uuid; ++i) {
            if (i == 4 || i == 6 || i == 8 || i == 10) *out++ = '-';
            *out++ = hex[uuid[i] >> 4];
            *out++ = hex[uuid[i] & 0xf];
        }
        *out = '\0';
        x[0] = startup_new_local(cpu, text);
        return x[0] != 0;
    }
    if ((slot == JNI_CALL_STATIC_VOID_METHOD || slot == JNI_CALL_STATIC_VOID_METHOD_V) &&
        x[1] == CLASS_NIMBLE_REGISTRAR && x[2] == METHOD_REGISTER_COMPONENT) {
        const unsigned long long name = slot == JNI_CALL_STATIC_VOID_METHOD_V && x[3] ?
            startup_jni_object_arg(cpu, x[3]) : x[3];
        /* Darwin's native driver supplies Nimble services directly. Its
         * NimbleCppComponentRegistrar.register handler also returns void. */
        const startup_local_ref *local = *startup_local(cpu, name);
        if (local && local->is_string) return 1;
    }
    if (slot == JNI_CALL_OBJECT_METHOD_V && x[1] == CLASS_NIMBLE_CALLBACK &&
        x[2] == METHOD_GET_CLASS_LOADER) {
        x[0] = REF_CLASS_LOADER;
        return 1;
    }
    if (slot == JNI_CALL_OBJECT_METHOD_V && x[1] == REF_CLASS_LOADER &&
        x[2] == METHOD_LOAD_CLASS && x[3]) {
        const startup_local_ref *name = *startup_local(cpu, startup_jni_object_arg(cpu, x[3]));
        if (!name || !name->is_string) return 0;
        for (size_t i = 1; i < class_count; ++i) {
            const char *expected = kStartupClasses[i];
            const char *actual = name->text;
            while (*expected && *actual == (*expected == '/' ? '.' : *expected)) {
                ++expected;
                ++actual;
            }
            if (!*actual && !*expected) {
                x[0] = i;
                return 1;
            }
        }
        snprintf(startup.result->detail, sizeof startup.result->detail, "%.127s", name->text);
    }
    if (slot == JNI_EXCEPTION_CHECK) {
        x[0] = 0;
        return 1;
    }
    if (slot == JNI_NEW_DIRECT_BYTE_BUFFER) {
        const uint64_t address = x[1], capacity = x[2];
        x[0] = address && capacity <= INT32_MAX ? startup_new_ref(cpu, NULL, CLASS_OBJECT, 0, -1, 0) : 0;
        if (x[0]) {
            startup.locals->is_direct_buffer = 1;
            startup.locals->native_handle = address;
            startup.locals->direct_capacity = (uint32_t)capacity;
        }
        return 1;
    }
    if (slot == JNI_GET_DIRECT_BUFFER_ADDRESS || slot == JNI_GET_DIRECT_BUFFER_CAPACITY) {
        const startup_local_ref *ref = *startup_local(cpu, x[1]);
        const int direct = ref && ref->is_direct_buffer;
        if (slot == JNI_GET_DIRECT_BUFFER_ADDRESS) x[0] = direct ? ref->native_handle : 0;
        else x[0] = direct ? ref->direct_capacity : UINT64_MAX;
        return 1;
    }
    if (slot == JNI_NEW_STRING_UTF && x[1]) {
        x[0] = startup_new_local(cpu, (const char *)startup_host_ptr(cpu, x[1]));
        return x[0] != 0;
    }
    if (slot >= JNI_GET_STRING_UTF_LENGTH && slot <= JNI_RELEASE_STRING_UTF_CHARS) {
        const startup_local_ref *string = *startup_local(cpu, x[1]);
        if (!string || !string->is_string) return 0;
        if (slot == JNI_GET_STRING_UTF_LENGTH) {
            x[0] = strlen(string->text);
        } else if (slot == JNI_GET_STRING_UTF_CHARS) {
            if (x[2]) *(uint8_t *)startup_host_ptr(cpu, x[2]) = 0;
            x[0] = startup_guest_ptr(cpu, string->text);
        } else {
            return x[2] == startup_guest_ptr(cpu, string->text);
        }
        return 1;
    }
    if (slot == JNI_NEW_OBJECT_ARRAY && (int32_t)x[1] == 0 && x[2] == CLASS_OBJECT && !x[3]) {
        /* Nimble supplies an empty Object[] to the logging callback. */
        x[0] = startup_new_local(cpu, NULL);
        return x[0] != 0;
    }
    if (slot == JNI_GET_ARRAY_LENGTH) {
        const startup_local_ref *array = *startup_local(cpu, x[1]);
        if (array && !array->is_string && !array->class_handle) {
            x[0] = array->array_length >= 0 ? (uint32_t)array->array_length : 0;
            return 1;
        }
    }
    if ((slot == JNI_NEW_BYTE_ARRAY || slot == JNI_NEW_INT_ARRAY || slot == JNI_NEW_LONG_ARRAY) &&
        (int32_t)x[1] >= 0) {
        const unsigned element_size = slot == JNI_NEW_BYTE_ARRAY ? sizeof(uint8_t) :
                                      slot == JNI_NEW_INT_ARRAY ? sizeof(int32_t) : sizeof(int64_t);
        x[0] = startup_new_ref(cpu, NULL, 0, 0, (int32_t)x[1], element_size);
        return x[0] != 0;
    }
    const int get_elements = slot == JNI_GET_BYTE_ARRAY_ELEMENTS || slot == JNI_GET_INT_ARRAY_ELEMENTS ||
                             slot == JNI_GET_LONG_ARRAY_ELEMENTS ||
                             slot == JNI_GET_PRIMITIVE_ARRAY_CRITICAL;
    const int release_elements = slot == JNI_RELEASE_BYTE_ARRAY_ELEMENTS || slot == JNI_RELEASE_INT_ARRAY_ELEMENTS ||
                                 slot == JNI_RELEASE_LONG_ARRAY_ELEMENTS ||
                                 slot == JNI_RELEASE_PRIMITIVE_ARRAY_CRITICAL;
    const int get_region = slot == JNI_GET_BYTE_ARRAY_REGION ||
                           slot == JNI_GET_INT_ARRAY_REGION || slot == JNI_GET_LONG_ARRAY_REGION;
    const int set_region = slot == JNI_SET_BYTE_ARRAY_REGION ||
                           slot == JNI_SET_INT_ARRAY_REGION || slot == JNI_SET_LONG_ARRAY_REGION;
    if (get_elements || release_elements || get_region || set_region) {
        startup_local_ref *array = *startup_local(cpu, x[1]);
        if (!array || !array->element_size) return 0;
        const int critical = slot == JNI_GET_PRIMITIVE_ARRAY_CRITICAL || slot == JNI_RELEASE_PRIMITIVE_ARRAY_CRITICAL;
        const int byte_array = slot == JNI_GET_BYTE_ARRAY_ELEMENTS || slot == JNI_RELEASE_BYTE_ARRAY_ELEMENTS ||
                               slot == JNI_GET_BYTE_ARRAY_REGION || slot == JNI_SET_BYTE_ARRAY_REGION;
        const int long_array = slot == JNI_GET_LONG_ARRAY_ELEMENTS || slot == JNI_RELEASE_LONG_ARRAY_ELEMENTS ||
                               slot == JNI_GET_LONG_ARRAY_REGION || slot == JNI_SET_LONG_ARRAY_REGION;
        const unsigned element_size = byte_array ? sizeof(uint8_t) : long_array ? sizeof(int64_t) : sizeof(int32_t);
        if (!critical && array->element_size != element_size) return 0;
        if (get_elements) {
            if (x[2]) *(uint8_t *)startup_host_ptr(cpu, x[2]) = 0;
            x[0] = startup_guest_ptr(cpu, array->text);
            return 1;
        }
        if (release_elements)
            return x[2] == startup_guest_ptr(cpu, array->text);
        const int32_t start = (int32_t)x[2], length = (int32_t)x[3];
        if (start < 0 || length < 0 || start > array->array_length ||
            length > array->array_length - start || (!x[4] && length)) return 0;
        if (length) {
            void *guest = startup_host_ptr(cpu, x[4]);
            char *elements = array->text + (size_t)start * array->element_size;
            const size_t bytes = (size_t)length * array->element_size;
            if (get_region) memcpy(guest, elements, bytes);
            else memcpy(elements, guest, bytes);
        }
        return 1;
    }
    if (slot == JNI_REGISTER_NATIVES && x[1] && x[1] < class_count && x[2]) {
        const size_t allowed = startup.result->launch_step ? GUEST_NATIVE_COUNT : (size_t)STARTUP_NATIVE_COUNT;
        if ((uint32_t)x[3] > allowed) {
            snprintf(startup.result->detail, sizeof startup.result->detail,
                     "%.91s (%d methods)", kStartupClasses[x[1]], (int32_t)x[3]);
            return 0;
        }
        unsigned long long pending[GUEST_NATIVE_COUNT];
        memcpy(pending, startup.native_pc, sizeof pending);
        const unsigned long long *methods = (const unsigned long long *)startup_host_ptr(cpu, x[2]);
        for (unsigned i = 0; i < (uint32_t)x[3]; ++i, methods += 3) {
            if (!methods[0] || !methods[1]) return 0;
            const char *name = (const char *)startup_host_ptr(cpu, methods[0]);
            const char *sig = (const char *)startup_host_ptr(cpu, methods[1]);
            size_t index;
            for (index = 0; index < allowed; ++index) {
                if (kStartupNatives[index].class_handle == x[1] &&
                    !strcmp(kStartupNatives[index].name, name) &&
                    !strcmp(kStartupNatives[index].signature, sig)) break;
            }
            if (index == allowed || !startup_has_code(methods[2])) {
                snprintf(startup.result->detail, sizeof startup.result->detail,
                         "%.72s %.36s @ 0x%llx", name, sig, methods[2]);
                return 0;
            }
            pending[index] = methods[2];
        }
        memcpy(startup.native_pc, pending, sizeof pending);
        x[0] = 0;
        return 1;
    }
    return 0;
}

static void startup_mbsrtowcs(void *cpu, unsigned long long *x)
{
    unsigned long long *source = (unsigned long long *)startup_host_ptr(cpu, x[1]);
    const unsigned char *in = (const unsigned char *)startup_host_ptr(cpu, *source);
    uint32_t *out = x[0] ? (uint32_t *)startup_host_ptr(cpu, x[0]) : NULL;
    const size_t capacity = out ? (size_t)x[2] : SIZE_MAX;
    size_t count = 0;
    while (count < capacity) {
        if (in[count] >= 128) {
            if (out) *source += count;
            startup_set_errno(cpu, 84); /* EILSEQ in Bionic */
            x[0] = UINT64_MAX;
            return;
        }
        if (out) out[count] = in[count];
        if (!in[count]) {
            if (out) *source = 0;
            x[0] = count;
            return;
        }
        ++count;
    }
    if (out) *source += count;
    x[0] = count;
}

static int startup_maps(void *cpu, const char *name, unsigned long long *x)
{
    if (!strcmp(name, "fopen") && x[0] && x[1] &&
        !strcmp((const char *)startup_host_ptr(cpu, x[0]), "/proc/self/maps")) {
        const char *mode = (const char *)startup_host_ptr(cpu, x[1]);
        if (strcmp(mode, "r") && strcmp(mode, "rt")) return 0;
        startup.maps_size = 0;
        for (size_t i = 0; i < sizeof kGuestModules / sizeof *kGuestModules; ++i) {
            const struct guest_module *module = &kGuestModules[i];
            const size_t space = sizeof startup.maps - startup.maps_size;
            const int written = snprintf(startup.maps + startup.maps_size, space,
                "%llx-%llx r-xp 00000000 00:00 0 /lib/%s\n",
                module->base, module->base + module->span, module->name);
            if (written < 0 || (size_t)written >= space) return 0;
            startup.maps_size += written;
        }
        startup.maps_cursor = 0;
        x[0] = startup.maps_handle;
        return 1;
    }
    if (!strcmp(name, "fgets") && x[2] == startup.maps_handle && x[0] && (int32_t)x[1] > 0) {
        if (startup.maps_cursor == startup.maps_size) {
            x[0] = 0;
            return 1;
        }
        char *out = (char *)startup_host_ptr(cpu, x[0]);
        size_t i = 0;
        while (i + 1 < (uint32_t)x[1] && startup.maps_cursor < startup.maps_size) {
            if ((out[i++] = startup.maps[startup.maps_cursor++]) == '\n') break;
        }
        out[i] = 0;
        return 1;
    }
    if (!strcmp(name, "fclose") && x[0] == startup.maps_handle) {
        startup.maps_cursor = startup.maps_size = 0;
        x[0] = 0;
        return 1;
    }
    return 0;
}

static int startup_null_file(void *cpu, const char *name, unsigned long long *x)
{
    if (!strcmp(name, "fopen") && x[0] && x[1] &&
        !strcmp((const char *)startup_host_ptr(cpu, x[0]), "/dev/null")) {
        const char *mode = (const char *)startup_host_ptr(cpu, x[1]);
        if (strcmp(mode, "r") && strcmp(mode, "rb") && strcmp(mode, "rt")) return 0;
        startup.null_open = 1;
        startup.null_eof = 0;
        x[0] = startup.null_handle;
        return 1;
    }
    if (!startup.null_open) return 0;
    if ((!strcmp(name, "fgets") && x[2] == startup.null_handle) ||
        (!strcmp(name, "fread") && x[3] == startup.null_handle)) {
        if (strcmp(name, "fread") || (x[1] && x[2])) startup.null_eof = 1;
        x[0] = 0;
        return 1;
    }
    if (x[0] != startup.null_handle) return 0;
    if (!strcmp(name, "fclose")) {
        startup.null_open = 0;
    } else if (!strcmp(name, "fgetc")) {
        startup.null_eof = 1;
        x[0] = (uint32_t)EOF;
        return 1;
    } else if (!strcmp(name, "feof")) {
        x[0] = startup.null_eof;
        return 1;
    } else if (strcmp(name, "ferror")) {
        return 0;
    }
    x[0] = 0;
    return 1;
}

static void startup_socket_error(void *cpu, unsigned long long *x, int error)
{
    startup_set_errno(cpu, error);
    x[0] = (uint32_t)-1;
}

static int startup_socket_svc(void *cpu, const char *name, unsigned long long *x)
{
    const size_t count = sizeof startup.sockets / sizeof *startup.sockets;
    if (!strcmp(name, "socket")) {
        /* Bionic uses 10 for AF_INET6. These are ordinary IP sockets;
         * keep socket handles separate from guest stdio and file descriptors. */
        const int domain = x[0] == 10 ? AF_INET6 : x[0] == 2 ? AF_INET : 0;
        const int type = (int32_t)x[1];
        if (!domain || (type != SOCK_DGRAM && type != SOCK_STREAM)) return 0;
        if (!startup.winsock_ready) {
            WSADATA info;
            if (WSAStartup(MAKEWORD(2, 2), &info) != 0) {
                startup_socket_error(cpu, x, 100); /* ENETDOWN */
                return 1;
            }
            startup.winsock_ready = 1;
            for (size_t i = 0; i < count; ++i) startup.sockets[i] = INVALID_SOCKET;
        }
        size_t slot = 0;
        while (slot < count && startup.sockets[slot] != INVALID_SOCKET) ++slot;
        if (slot == count) {
            startup_socket_error(cpu, x, 24); /* EMFILE */
            return 1;
        }
        const SOCKET handle = socket(domain, type, (int32_t)x[2]);
        if (handle == INVALID_SOCKET) {
            int error = WSAGetLastError();
            if (error >= WSABASEERR + 1 && error <= WSABASEERR + 34) error -= WSABASEERR;
            else if (error == WSAEAFNOSUPPORT) error = 97;
            else if (error == WSAEPROTONOSUPPORT) error = 93;
            else if (error == WSAENOBUFS) error = 105;
            else error = 5; /* EIO */
            startup_socket_error(cpu, x, error);
        } else {
            startup.sockets[slot] = handle;
            x[0] = STARTUP_SOCKET_FD_BASE + slot;
        }
        return 1;
    }
    const unsigned long long index = x[0] - STARTUP_SOCKET_FD_BASE;
    if (!strcmp(name, "close") && startup.winsock_ready && index < count &&
        startup.sockets[index] != INVALID_SOCKET) {
        if (closesocket(startup.sockets[index]) == 0) {
            startup.sockets[index] = INVALID_SOCKET;
            x[0] = 0;
        } else {
            startup_socket_error(cpu, x, 5); /* EIO */
        }
        return 1;
    }
    return 0;
}

static void *startup_alloc_aligned(size_t alignment, size_t size)
{
    const size_t overhead = sizeof(startup_aligned_allocation) + alignment - 1;
    if (overhead < alignment || size > SIZE_MAX - overhead) return NULL;
    startup_aligned_allocation *block = (startup_aligned_allocation *)HeapAlloc(startup.heap, 0,
                                                                    overhead + (size ? size : 1));
    if (!block) return NULL;
    block->alignment = alignment;
    block->size = size;
    block->bytes = (void *)(((uintptr_t)(block + 1) + alignment - 1) & ~(alignment - 1));
    block->next = startup.aligned_allocations;
    startup.aligned_allocations = block;
    return block->bytes;
}

static startup_aligned_allocation **startup_aligned_block(const void *bytes)
{
    startup_aligned_allocation **link = &startup.aligned_allocations;
    while (*link && (*link)->bytes != bytes) link = &(*link)->next;
    return link;
}

static int startup_directory_svc(void *cpu, const char *name, unsigned long long *x)
{
    if (!strcmp(name, "opendir")) {
        wchar_t path[MAX_PATH];
        int error = x[0] ? startup_storage_path(startup.storage_root,
            (const char *)startup_host_ptr(cpu, x[0]), path) : 14;
        startup_directory *dir = NULL;
        if (!error) {
            const size_t length = wcslen(path);
            if (length + 3 > MAX_PATH) error = 36;
            else {
                WIN32_FILE_ATTRIBUTE_DATA info;
                if (!GetFileAttributesExW(path, GetFileExInfoStandard, &info))
                    error = startup_storage_error(GetLastError());
                else if (!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) error = 20;
                else {
                    dir = (startup_directory *)HeapAlloc(startup.heap, HEAP_ZERO_MEMORY, sizeof *dir);
                    if (!dir) error = 12;
                    else {
                        const size_t wildcard = length + (path[length - 1] != L'\\');
                        if (wildcard != length) path[length] = L'\\';
                        path[wildcard] = L'*';
                        path[wildcard + 1] = 0;
                        dir->search = FindFirstFileExW(path, FindExInfoBasic, &dir->data, FindExSearchNameMatch, NULL, 0);
                        dir->first = dir->search != INVALID_HANDLE_VALUE;
                        if (!dir->first && GetLastError() != ERROR_FILE_NOT_FOUND)
                            error = startup_storage_error(GetLastError());
                    }
                }
            }
        }
        if (error) {
            if (dir) HeapFree(startup.heap, 0, dir);
            startup_set_errno(cpu, error);
            x[0] = 0;
        } else {
            dir->next = startup.directories;
            startup.directories = dir;
            x[0] = startup_guest_ptr(cpu, dir);
        }
        return 1;
    }
    const int read = !strcmp(name, "readdir");
    if (!read && strcmp(name, "closedir")) return 0;
    startup_directory **link = &startup.directories;
    while (*link && startup_guest_ptr(cpu, *link) != x[0]) link = &(*link)->next;
    startup_directory *dir = *link;
    if (!dir) {
        startup_set_errno(cpu, 9);
        x[0] = read ? 0 : UINT64_MAX;
    } else if (!read) {
        if (dir->search != INVALID_HANDLE_VALUE) FindClose(dir->search);
        *link = dir->next;
        HeapFree(startup.heap, 0, dir);
        x[0] = 0;
    } else {
        x[0] = 0;
        if (dir->search == INVALID_HANDLE_VALUE) return 1;
        if (!dir->first && !FindNextFileW(dir->search, &dir->data)) {
            const DWORD error = GetLastError();
            if (error != ERROR_NO_MORE_FILES) startup_set_errno(cpu, startup_storage_error(error));
            return 1;
        }
        dir->first = 0;
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, dir->data.cFileName, -1,
                                 dir->entry.name, sizeof dir->entry.name, NULL, NULL)) {
            startup_set_errno(cpu, GetLastError() == ERROR_INSUFFICIENT_BUFFER ? 36 : 84);
            return 1;
        }
        dir->entry.inode = ++dir->entry.offset;
        dir->entry.record_length = sizeof dir->entry;
        dir->entry.type = (dir->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 4 : 8;
        x[0] = startup_guest_ptr(cpu, &dir->entry);
    }
    return 1;
}

static int startup_storage_svc(void *cpu, const char *name, unsigned long long *x)
{
    const size_t count = sizeof startup.storage_files / sizeof *startup.storage_files;
    int error = 0;
    uint64_t value = 0;
    if (!strcmp(name, "access")) {
        const uint32_t mode = (uint32_t)x[1];
        if (!x[0]) error = 14; /* EFAULT */
        else if (mode & ~7u) error = 22; /* EINVAL */
        else {
            const char *path = startup_storage_normalize((const char *)startup_host_ptr(cpu, x[0]));
            const wchar_t *root = startup_storage_root_for(path);
            wchar_t host_path[MAX_PATH];
            error = startup_storage_path(root, path, host_path);
            if (!error) {
                WIN32_FILE_ATTRIBUTE_DATA info;
                if (!GetFileAttributesExW(host_path, GetFileExInfoStandard, &info))
                    error = startup_storage_error(GetLastError());
                else {
                    const int directory = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                    if (!directory && path[strlen(path) - 1] == '/') error = 20; /* ENOTDIR */
                    else if (((mode & 1) && !directory) ||
                             ((mode & 2) && (root != startup.storage_root ||
                                             (!directory && (info.dwFileAttributes & FILE_ATTRIBUTE_READONLY)))))
                        error = 13; /* EACCES */
                }
            }
        }
    } else if (!strcmp(name, "mkdir") && x[0]) {
        wchar_t path[MAX_PATH];
        error = startup_storage_path(startup.storage_root, (const char *)startup_host_ptr(cpu, x[0]), path);
        if (!error && !CreateDirectoryW(path, NULL)) {
            const DWORD last_error = GetLastError();
            error = last_error == ERROR_ALREADY_EXISTS ? 17 : startup_storage_error(last_error);
        }
    } else if ((!strcmp(name, "utime") || !strcmp(name, "chmod")) && x[0]) {
        wchar_t path[MAX_PATH];
        error = startup_storage_path(startup.storage_root, (const char *)startup_host_ptr(cpu, x[0]), path);
        if (!error && !strcmp(name, "utime")) {
            int64_t seconds[2];
            if (x[1]) memcpy(seconds, startup_host_ptr(cpu, x[1]), sizeof seconds);
            error = startup_file_set_times(path, x[1] ? seconds : NULL);
        } else if (!error) {
            const DWORD attributes = GetFileAttributesW(path);
            if (attributes == INVALID_FILE_ATTRIBUTES) error = startup_storage_error(GetLastError());
            else if (!(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                const DWORD mode = x[1] & 0200 ? attributes & ~FILE_ATTRIBUTE_READONLY : attributes | FILE_ATTRIBUTE_READONLY;
                if (mode != attributes && !SetFileAttributesW(path, mode ? mode : FILE_ATTRIBUTE_NORMAL))
                    error = startup_storage_error(GetLastError());
            }
        }
    } else if ((!strcmp(name, "unlink") || !strcmp(name, "remove") || !strcmp(name, "rename")) && x[0]) {
        wchar_t path[MAX_PATH];
        error = startup_storage_path(startup.storage_root, (const char *)startup_host_ptr(cpu, x[0]), path);
        if (!error && !strcmp(name, "rename")) {
            wchar_t dest[MAX_PATH];
            error = x[1] ? startup_storage_path(startup.storage_root,
                (const char *)startup_host_ptr(cpu, x[1]), dest) : 14; /* EFAULT */
            if (!error && !MoveFileExW(path, dest, MOVEFILE_REPLACE_EXISTING))
                error = startup_storage_error(GetLastError());
        } else if (!error) {
            const DWORD attributes = GetFileAttributesW(path);
            const int directory = !strcmp(name, "remove") && attributes != INVALID_FILE_ATTRIBUTES &&
                                  (attributes & FILE_ATTRIBUTE_DIRECTORY);
            if (!(directory ? RemoveDirectoryW(path) : DeleteFileW(path)))
                error = startup_storage_error(GetLastError());
        }
    } else if ((!strcmp(name, "open") || !strcmp(name, "__open_2")) && x[0]) {
        const char *path = startup_storage_normalize((const char *)startup_host_ptr(cpu, x[0]));
        if (!*path) error = 2; /* ENOENT for an empty pathname. */
        else {
            snprintf(startup.result->detail, sizeof startup.result->detail, "%.100s (flags 0x%x)", path, (uint32_t)x[1]);
            if (strncmp(path, "/sdcard", 7) || (path[7] && path[7] != '/')) return 0;
            enum { access_mask = 3, write_only = 1, read_write = 2, create = 0x40, exclusive = 0x80, truncate_file = 0x200 };
            const uint32_t flags = (uint32_t)x[1];
            const uint32_t access = flags & access_mask;
            /* The game's regular files can carry O_ASYNC, O_NOFOLLOW and O_CLOEXEC. */
            const uint32_t allowed = 0x8a000 | access_mask | create | exclusive | truncate_file;
            if ((flags & ~allowed) || access == access_mask || (!access && (flags & (create | truncate_file)))) return 0;
            size_t slot = 0;
            while (slot < count && startup.storage_files[slot]) ++slot;
            if (slot == count) error = 24; /* EMFILE */
            else if (!access) {
                error = startup_open_readonly(startup_storage_root_for(path), path, &startup.storage_files[slot]);
                if (!error) startup.storage_is_obb[slot] = !strcmp(path, STARTUP_OBB_PATH);
            } else {
                wchar_t host_path[MAX_PATH];
                error = startup_storage_path(startup.storage_root, path, host_path);
                if (!error) {
                    DWORD disposition = OPEN_EXISTING;
                    if ((flags & (create | exclusive)) == (create | exclusive)) disposition = CREATE_NEW;
                    else if (flags & create) disposition = flags & truncate_file ? CREATE_ALWAYS : OPEN_ALWAYS;
                    else if (flags & truncate_file) disposition = TRUNCATE_EXISTING;
                    const DWORD rights = access == write_only ? GENERIC_WRITE : GENERIC_READ | GENERIC_WRITE;
                    HANDLE file = CreateFile2(host_path, rights, FILE_SHARE_READ, disposition, NULL);
                    if (file == INVALID_HANDLE_VALUE) error = startup_storage_error(GetLastError());
                    else {
                        startup.storage_files[slot] = file;
                        startup.storage_is_obb[slot] = 0;
                    }
                }
            }
            value = STARTUP_STORAGE_FD_BASE + slot;
            startup.result->detail[0] = 0;
        }
    } else {
        const uint32_t slot = (uint32_t)x[0] - STARTUP_STORAGE_FD_BASE;
        if (slot >= count) return 0;
        const HANDLE file = startup.storage_files[slot];
        if (!strcmp(name, "read") || !strcmp(name, "__read_chk")) {
            DWORD bytes = 0;
            if (!file) error = 9; /* EBADF */
            else if ((!x[1] && x[2]) || (!strcmp(name, "__read_chk") && x[2] > x[3])) error = 14; /* EFAULT */
            else {
                const unsigned long long started = startup.storage_is_obb[slot] ? startup_timing_now() : 0;
                error = startup_read_file(file, startup_host_ptr(cpu, x[1]), x[2], &bytes);
                if (started) startup.obb_read_us += startup_timing_now() - started;
            }
            value = bytes;
            if (startup.storage_is_obb[slot] && bytes) {
                const uint64_t before = startup.result->obb_bytes_read;
                startup.result->obb_bytes_read += bytes;
                // During gameplay, the frame report carries these counters. Avoid writing
                // the JSON report synchronously from a guest resource read on any thread.
                if ((!startup.frame_telemetry || PVZ2_AUDIT_KEEP_LOAD_PROGRESS) && (!before || (before >> 22) != (startup.result->obb_bytes_read >> 22)) &&
                    startup.video && startup.video->progress)
                    startup.video->progress(startup.video->context, "read main expansion file",
                                            startup.result->obb_bytes_read);
            }
        } else if (!strcmp(name, "write")) {
            DWORD written = 0;
            if (!file) error = 9; /* EBADF */
            else if (!x[1] && x[2]) error = 14; /* EFAULT */
            else if (x[2] && !WriteFile(file, startup_host_ptr(cpu, x[1]),
                                      x[2] > MAXDWORD ? MAXDWORD : (DWORD)x[2], &written, NULL))
                error = startup_storage_error(GetLastError());
            value = written;
        } else if (!strcmp(name, "lseek") || !strcmp(name, "lseek64")) {
            error = file ? startup_seek_file(file, (int64_t)x[1], (uint32_t)x[2], &value) : 9;
        } else if (!strcmp(name, "close")) {
            if (!file) error = 9;
            else if (!CloseHandle(file)) error = startup_storage_error(GetLastError());
            else startup.storage_files[slot] = NULL;
        } else {
            return 0;
        }
    }
    if (error) startup_set_errno(cpu, error);
    x[0] = error ? UINT64_MAX : value;
    return 1;
}

#include "guest_stdio.h"
#include "guest_gles.h"
#include "guest_opensl.h"
#include "guest_math.h"
#ifdef PVZ2_GUEST_ZLIB
#include "guest_zlib.h"
#endif

static void startup_qsort(void *cpu, const unsigned long long *x)
{
    const size_t count = (size_t)x[1], size = (size_t)x[2];
    if (count < 2 || !size) return;
    if (!x[0] || count > (UINT64_MAX - x[0]) / size || !startup_has_code(x[3])) {
        snprintf(startup.result->detail, sizeof startup.result->detail,
                 "invalid guest qsort array or comparator 0x%llx", x[3]);
        startup_stop();
        return;
    }
    struct guest_comparison {
        void *cpu;
        unsigned long long entry;
    } compare = {cpu, x[3]};
    qsort_s(startup_host_ptr(cpu, x[0]), count, size,
        [](void *context, const void *left, const void *right) -> int {
            const auto *call = static_cast<const guest_comparison *>(context);
            const unsigned long long args[] = {startup_guest_ptr(call->cpu, left), startup_guest_ptr(call->cpu, right)};
            unsigned long long result = 0;
            if (startup_guest_callback_result(call->cpu, call->entry, args, 2, &result)) startup_stop();
            return (int32_t)result;
        }, &compare);
}

static bool startup_inline_draw_svc(void *cpu, uint32_t imm);
static void gameplay_store_hud_position(void *cpu);
static void map_picker_position_icon(void *cpu);
static void zen_capture_sprout_art_bounds(void *cpu);

static void startup_svc_locked(void *cpu, uint32_t imm)
{
    /* Existing AOT images may still call the retired controller sound observer. */
    if (imm == STARTUP_LEGACY_GAME_SOUND) return;
    if (imm == STARTUP_BOTTOM_HUD_POSITION) {
        gameplay_store_hud_position(cpu);
        return;
    }
    if (imm == STARTUP_MAP_PICKER_ICON) {
        map_picker_position_icon(cpu);
        return;
    }
    if (imm == STARTUP_ZEN_SPROUT_ART) {
        auto *x = cpu_x(cpu);
        // Preserve the store feature result unless the controller art is ready.
        const bool replace = startup.zen_sprout_bank_draw &&
                             startup_current_thread(cpu) == &startup.main_thread;
        x[21] = replace ? 0 : (uint32_t)x[0];
        return;
    }
    if (imm == STARTUP_ZEN_SPROUT_BOUNDS) {
        zen_capture_sprout_art_bounds(cpu);
        return;
    }
    if (startup_inline_draw_svc(cpu, imm)) return;
    unsigned long long *x = cpu_x(cpu);
    const char *name = imm < SNX_GUEST_STUB_COUNT ? kStubSymbols[imm] : NULL;
    if (imm == STARTUP_VM_GET_ENV && x[0] == startup.vm && x[1]) {
        const uint32_t version = (uint32_t)x[2];
        if (version != 0x10002 && version != JNI_VERSION_1_4 && version != JNI_VERSION_1_6) {
            x[0] = (uint32_t)-3;  /* JNI_EVERSION */
        } else if (startup_current_thread(cpu) == &startup.main_thread) {
            *(unsigned long long *)startup_host_ptr(cpu, x[1]) = startup.env;
            x[0] = 0;
        } else {
            *(unsigned long long *)startup_host_ptr(cpu, x[1]) = 0;
            x[0] = (uint32_t)-2; /* JNI_EDETACHED */
        }
        return;
    }
    if (imm >= STARTUP_JNI_BASE && imm < STARTUP_JNI_BASE + STARTUP_JNI_SLOTS &&
        startup_jni(cpu, imm - STARTUP_JNI_BASE, x)) return;
    if (name && startup_gles(cpu, imm, x)) return;
    // Rich-text layout can issue tens of thousands of guest copies in a frame.
    if (name && name[0] == 'm' && (!strcmp(name, "memcpy") || !strcmp(name, "memmove"))) {
        memmove(startup_host_ptr(cpu, x[0]), startup_host_ptr(cpu, x[1]), (size_t)x[2]);
        return;
    }
#ifdef PVZ2_GUEST_ZLIB
    if (name && startup_zlib_svc(cpu, name, x)) return;
#endif
    if (name && startup_math(cpu, name, x)) return;
    if (startup_opensl(cpu, name, imm, x)) return;
    if (name && !strcmp(name, "dlopen") && x[0] &&
        !strcmp((const char *)startup_host_ptr(cpu, x[0]), "libcrashlytics.so")) {
        x[0] = 0; /* The host has no Android Crashlytics library. */
        PVZ2_AUDIT_HOST_EVENT(cpu, "offline", imm, "dlopen.libcrashlytics.so");
        return;
    }
    if (name && startup_maps(cpu, name, x)) return;
    if (name && startup_null_file(cpu, name, x)) return;
    if (name && startup_stdio(cpu, name, x)) return;
    if (name && startup_socket_svc(cpu, name, x)) return;
    if (name && startup_directory_svc(cpu, name, x)) return;
    if (name && startup_storage_svc(cpu, name, x)) return;
    if (name && !strcmp(name, "qsort")) {
        startup_qsort(cpu, x);
        return;
    }
    if (name && (!strcmp(name, "setjmp") || !strcmp(name, "_setjmp")) && x[0]) {
        /* Save x19 through x30, SP, and the low lanes of v8 through v15.
         * The paired longjmp will need to resume from the saved guest LR. */
        uint64_t *state = (uint64_t *)startup_host_ptr(cpu, x[0]);
        memcpy(state, x + 19, 13 * sizeof *state);
        for (unsigned i = 0; i < 8; ++i)
            memcpy(state + 13 + i, (char *)cpu + SNX_CPU_V + 16 * (8 + i), sizeof *state);
        x[0] = 0;
        return;
    }
    if (name && (!strcmp(name, "__android_log_write") || !strcmp(name, "__android_log_print"))) {
        const char *tag = x[1] ? (const char *)startup_host_ptr(cpu, x[1]) : "?";
        const char *text = x[2] ? (const char *)startup_host_ptr(cpu, x[2]) : "";
        char message[256];
        /* Keep printf templates verbatim until the AArch64 variadic bridge is available. */
        const bool variadic = !strcmp(name, "__android_log_print");
        if (variadic) PVZ2_AUDIT_HOST_EVENT(cpu, "partial", imm, "Android.log.formatting");
        PVZ2_AUDIT_ANDROID_LOG(cpu, (int32_t)x[0], tag, text, variadic);
        snprintf(message, sizeof message, "Android [%d/%.32s] %.200s\n", (int32_t)x[0], tag, text);
        OutputDebugStringA(message);
        x[0] = 1;
        return;
    }
    if (name && !strcmp(name, "fwrite") && startup.standard_streams &&
        (x[3] == startup.standard_streams + 152 || x[3] == startup.standard_streams + 304)) {
        /* Bionic's LP64 stdout and stderr are __sF[1] and __sF[2]. */
        if (x[1] && x[2] && x[2] <= SIZE_MAX / x[1]) {
            const size_t bytes = (size_t)(x[1] * x[2]);
            char message[256];
            const size_t count = bytes < sizeof message ? bytes : sizeof message - 1;
            memcpy(message, startup_host_ptr(cpu, x[0]), count);
            message[count] = '\0';
            OutputDebugStringA(message);
            x[0] = x[2];
        } else {
            x[0] = 0;
        }
        return;
    }
    if (name && !strcmp(name, "fopen") && x[0] && x[1]) {
        snprintf(startup.result->detail, sizeof startup.result->detail, "%.108s (%.12s)",
                 (const char *)startup_host_ptr(cpu, x[0]), (const char *)startup_host_ptr(cpu, x[1]));
    }
    if (name && !strcmp(name, "socket")) {
        snprintf(startup.result->detail, sizeof startup.result->detail,
                 "domain %u, type 0x%x, protocol %u, caller 0x%llx",
                 (uint32_t)x[0], (uint32_t)x[1], (uint32_t)x[2], x[30]);
    }
    if (name && !strcmp(name, "__errno")) {
        x[0] = startup_current_thread(cpu)->guest_errno;
        return;
    }
    if (name && (!strcmp(name, "statfs") || !strcmp(name, "statfs64"))) {
        startup_statfs stats;
        const int error = x[0] && x[1] ? startup_disk_stats(startup.storage_root,
            (const char *)startup_host_ptr(cpu, x[0]), &stats) : 14; /* EFAULT */
        if (error) startup_set_errno(cpu, error);
        else memcpy(startup_host_ptr(cpu, x[1]), &stats, sizeof stats);
        x[0] = error ? (uint32_t)-1 : 0;
        return;
    }
    if (name && (!strcmp(name, "stat") || !strcmp(name, "stat64"))) {
        startup_stat file;
        const char *path = x[0] ? (const char *)startup_host_ptr(cpu, x[0]) : NULL;
        const int error = path && x[1] ? startup_file_stat(startup_storage_root_for(path), path, &file) : 14;
        if (error) startup_set_errno(cpu, error);
        else memcpy(startup_host_ptr(cpu, x[1]), &file, sizeof file);
        x[0] = error ? (uint32_t)-1 : 0;
        return;
    }
    if (name && !strcmp(name, "sigaction")) {
        const uint32_t sig = (uint32_t)x[0];
        if (!sig || sig >= sizeof startup.signals / sizeof *startup.signals ||
            (x[1] && (sig == 9 || sig == 19))) {
            startup_set_errno(cpu, 22); /* EINVAL */
            x[0] = (uint32_t)-1;
            return;
        }
        /* Save the guest disposition. Windows exceptions are handled by the host. */
        const startup_sigaction old = startup.signals[sig];
        if (x[1]) startup.signals[sig] = *(const startup_sigaction *)startup_host_ptr(cpu, x[1]);
        if (x[2]) *(startup_sigaction *)startup_host_ptr(cpu, x[2]) = old;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "mprotect")) {
        const struct guest_module *mod = &kGuestModules[3];
        const unsigned long long end = mod->base + mod->span;
        /* The mod prepares trampoline storage in its own writable AOT data.
         * The precompiled code and baked hook trampolines already execute. */
        if (x[0] >= mod->base && x[0] < end && !(x[0] & 4095) &&
            x[1] <= end - x[0] && x[2] == 7) {
            PVZ2_AUDIT_HOST_EVENT(cpu, "partial", imm, "mprotect.bakedTrampoline");
            x[0] = 0;
            return;
        }
    }
    if (name && !strcmp(name, "open") && x[0] && !x[1] && !startup.random_open &&
        !strcmp((const char *)startup_host_ptr(cpu, x[0]), "/dev/urandom")) {
        startup.random_open = 1;
        x[0] = STARTUP_RANDOM_FD;
        return;
    }
    if (name && !strcmp(name, "read") && x[0] == STARTUP_RANDOM_FD && startup.random_open) {
        const ULONG count = x[2] > ULONG_MAX ? ULONG_MAX : (ULONG)x[2];
        if (!count || BCryptGenRandom(NULL, (PUCHAR)startup_host_ptr(cpu, x[1]), count,
                                       BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0) {
            x[0] = count;
        } else {
            startup_set_errno(cpu, 5); /* EIO */
            x[0] = UINT64_MAX;
        }
        return;
    }
    if (name && !strcmp(name, "close") && x[0] == STARTUP_RANDOM_FD && startup.random_open) {
        startup.random_open = 0;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "srand")) {
        startup.random_state = (uint32_t)x[0];
        return;
    }
    if (name && !strcmp(name, "rand")) {
        /* Keep the process-wide seed and Bionic's 31-bit result range. */
        startup.random_state = startup.random_state * UINT32_C(1664525) + UINT32_C(1013904223);
        x[0] = startup.random_state >> 1;
        return;
    }
    if (name && !strcmp(name, "strstr")) {
        const char *haystack = (const char *)startup_host_ptr(cpu, x[0]);
        const char *needle = (const char *)startup_host_ptr(cpu, x[1]);
        const char *found = strstr(haystack, needle);
        x[0] = found ? x[0] + (found - haystack) : 0;
        return;
    }
    if (name && (!strcmp(name, "strchr") || !strcmp(name, "strrchr"))) {
        const char *start = (const char *)startup_host_ptr(cpu, x[0]);
        const char *found = name[3] == 'r' ? strrchr(start, (int)x[1]) : strchr(start, (int)x[1]);
        x[0] = found ? startup_guest_ptr(cpu, found) : 0;
        return;
    }
    if (name && (!strcmp(name, "strpbrk") || !strcmp(name, "strspn") || !strcmp(name, "strcspn"))) {
        const char *text = (const char *)startup_host_ptr(cpu, x[0]);
        const char *set = (const char *)startup_host_ptr(cpu, x[1]);
        if (name[3] == 'p') {
            const char *found = strpbrk(text, set);
            x[0] = found ? startup_guest_ptr(cpu, found) : 0;
        } else {
            x[0] = name[3] == 's' ? strspn(text, set) : strcspn(text, set);
        }
        return;
    }
    if (name && !strcmp(name, "memchr")) {
        const void *start = startup_host_ptr(cpu, x[0]);
        const void *found = memchr(start, (int)x[1], (size_t)x[2]);
        x[0] = found ? startup_guest_ptr(cpu, found) : 0;
        return;
    }
    if (name && (!strcmp(name, "strcasecmp") || !strcmp(name, "strncasecmp"))) {
        const char *left = (const char *)startup_host_ptr(cpu, x[0]);
        const char *right = (const char *)startup_host_ptr(cpu, x[1]);
        x[0] = (uint32_t)(name[3] == 'n' ? _strnicmp(left, right, (size_t)x[2]) : _stricmp(left, right));
        return;
    }
    if (name && !strncmp(name, "is", 2)) {
        /* The guest uses the C locale. Windows wchar_t is too narrow for a
         * direct cast, so test the ASCII range for both character widths. */
        static const struct { const char *property; int (*test)(int); } classes[] = {
            {"alnum", isalnum}, {"alpha", isalpha}, {"blank", isblank}, {"cntrl", iscntrl},
            {"digit", isdigit}, {"lower", islower}, {"print", isprint}, {"punct", ispunct},
            {"space", isspace}, {"upper", isupper}, {"xdigit", isxdigit},
        };
        const char *property = name + (name[2] == 'w' ? 3 : 2);
        const size_t length = strcspn(property, "_");
        if (!property[length] || (!strcmp(property + length, "_l") && x[1] == (uintptr_t)startup.c_locale)) {
            for (size_t i = 0; i < sizeof classes / sizeof *classes; ++i) {
                if (strlen(classes[i].property) != length || strncmp(property, classes[i].property, length)) continue;
                const uint32_t ch = (uint32_t)x[0];
                x[0] = ch < 128 && classes[i].test((int)ch);
                return;
            }
        }
    }
    if (name && !strcmp(name, "wmemcmp")) {
        /* Android wchar_t is 32 bits. */
        const uint32_t *left = (const uint32_t *)startup_host_ptr(cpu, x[0]);
        const uint32_t *right = (const uint32_t *)startup_host_ptr(cpu, x[1]);
        const size_t length = (size_t)x[2];
        x[0] = 0;
        for (size_t i = 0; i < length; ++i) {
            if (left[i] == right[i]) continue;
            x[0] = left[i] < right[i] ? UINT32_MAX : 1;
            break;
        }
        return;
    }
    if (name && !strcmp(name, "wmemchr")) {
        const uint32_t *start = (const uint32_t *)startup_host_ptr(cpu, x[0]);
        const uint32_t ch = (uint32_t)x[1];
        const size_t length = (size_t)x[2];
        for (size_t i = 0; i < length; ++i) {
            if (start[i] != ch) continue;
            x[0] = startup_guest_ptr(cpu, start + i);
            return;
        }
        x[0] = 0;
        return;
    }
    if (name && (!strcmp(name, "wmemcpy") || !strcmp(name, "wmemmove"))) {
        memmove(startup_host_ptr(cpu, x[0]), startup_host_ptr(cpu, x[1]), (size_t)x[2] * sizeof(uint32_t));
        return;
    }
    if (name && !strcmp(name, "wmemset")) {
        uint32_t *dest = (uint32_t *)startup_host_ptr(cpu, x[0]);
        for (size_t i = 0; i < (size_t)x[2]; ++i) dest[i] = (uint32_t)x[1];
        return;
    }
    if (name && !strcmp(name, "wcslen")) {
        const uint32_t *start = (const uint32_t *)startup_host_ptr(cpu, x[0]);
        const uint32_t *end = start;
        while (*end) ++end;
        x[0] = (size_t)(end - start);
        return;
    }
    if (name && !strcmp(name, "wcscpy")) {
        /* Preserve the guest's 32-bit wchar_t elements and its destination pointer. */
        uint32_t *dest = (uint32_t *)startup_host_ptr(cpu, x[0]);
        const uint32_t *source = (const uint32_t *)startup_host_ptr(cpu, x[1]);
        while (*source) *dest++ = *source++;
        *dest = 0;
        return;
    }
    if (name && (!strcmp(name, "malloc") || !strcmp(name, "calloc"))) {
        const int zero = name[0] == 'c';
        size_t bytes = (size_t)x[0];
        void *ptr = NULL;
        if (!zero || !x[1] || bytes <= SIZE_MAX / x[1]) {
            if (zero) bytes *= (size_t)x[1];
            ptr = HeapAlloc(startup.heap, zero ? HEAP_ZERO_MEMORY : 0, bytes ? bytes : 1);
        }
        x[0] = ptr ? (uintptr_t)ptr - (uintptr_t)startup_host_ptr(cpu, 0) : 0;
        return;
    }
    if (name && !strcmp(name, "memalign")) {
        const size_t alignment = (size_t)x[0];
        if (!alignment || (alignment & (alignment - 1))) {
            startup_set_errno(cpu, 22); /* EINVAL */
            x[0] = 0;
            return;
        }
        void *ptr = startup_alloc_aligned(alignment, (size_t)x[1]);
        if (!ptr) startup_set_errno(cpu, 12); /* ENOMEM */
        x[0] = ptr ? startup_guest_ptr(cpu, ptr) : 0;
        return;
    }
    if (name && !strcmp(name, "free")) {
        if (x[0]) {
            void *ptr = startup_host_ptr(cpu, x[0]);
            startup_aligned_allocation **link = startup_aligned_block(ptr);
            if (*link) {
                startup_aligned_allocation *block = *link;
                *link = block->next;
                ptr = block;
            }
            HeapFree(startup.heap, 0, ptr);
        }
        return;
    }
    if (name && !strcmp(name, "realloc")) {
        void *old = x[0] ? startup_host_ptr(cpu, x[0]) : NULL;
        const size_t bytes = (size_t)x[1];
        void *next = NULL;
        startup_aligned_allocation **link = startup_aligned_block(old);
        if (*link) {
            startup_aligned_allocation *block = *link;
            if (bytes) {
                next = startup_alloc_aligned(block->alignment, bytes);
                if (next) memcpy(next, old, bytes < block->size ? bytes : block->size);
            }
            if (next || !bytes) {
                /* Allocation inserts at the head, which may have moved this link. */
                *startup_aligned_block(old) = block->next;
                HeapFree(startup.heap, 0, block);
            }
        } else if (!old) next = HeapAlloc(startup.heap, 0, bytes ? bytes : 1);
        else if (bytes) next = HeapReAlloc(startup.heap, 0, old, bytes);
        else HeapFree(startup.heap, 0, old);
        if (!next && (!old || bytes)) startup_set_errno(cpu, 12); /* ENOMEM */
        x[0] = next ? startup_guest_ptr(cpu, next) : 0;
        return;
    }
    if (name && !strcmp(name, "__cxa_atexit")) {
        /* Preserve the guest registrations for this process. The startup check
         * discards the whole process state when it stops. */
        startup_exit_callback *callback = (startup_exit_callback *)HeapAlloc(
            startup.heap, 0, sizeof *callback);
        if (!callback) {
            x[0] = (uint32_t)-1;
            return;
        }
        callback->function = x[0];
        callback->argument = x[1];
        callback->dso = x[2];
        callback->next = startup.exit_callbacks;
        startup.exit_callbacks = callback;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "setlocale")) {
        const unsigned category = (unsigned)x[0];
        const char *requested = x[1] ? (const char *)startup_host_ptr(cpu, x[1]) : NULL;
        /* Match the C locale used by the guest's numeric and character conversions. */
        x[0] = 0;
        if (category > 6) { /* Bionic LC_ALL */
            startup_set_errno(cpu, EINVAL);
        } else if (requested && *requested && strcmp(requested, "C") && strcmp(requested, "POSIX")) {
            startup_set_errno(cpu, ENOENT);
        } else {
            x[0] = startup.guest_locale_name;
        }
        return;
    }
    if (name && !strcmp(name, "newlocale") && (!x[2] || x[2] == (uintptr_t)startup.c_locale)) {
        const char *locale_name = (const char *)startup_host_ptr(cpu, x[1]);
        if (!strcmp(locale_name, "C") || !strcmp(locale_name, "POSIX")) {
            if (!startup.c_locale) startup.c_locale = _create_locale(LC_ALL, "C");
            x[0] = (uintptr_t)startup.c_locale;
            return;
        }
    }
    if (name && !strcmp(name, "freelocale") && x[0] == (uintptr_t)startup.c_locale) return;
    if (name && !strcmp(name, "uselocale") &&
        (!x[0] || x[0] == (uintptr_t)startup.c_locale || x[0] == UINT64_MAX)) {
        startup_thread *thread = startup_current_thread(cpu);
        const unsigned long long previous = thread->locale;
        if (x[0]) thread->locale = x[0];
        x[0] = previous;
        return;
    }
    if (name && !strcmp(name, "mbtowc")) {
        if (!x[1]) {
            x[0] = 0; /* The C locale has no shift state. */
            return;
        }
        if (!x[2]) {
            x[0] = (uint32_t)-1;
            return;
        }
        const unsigned char c = *(const unsigned char *)startup_host_ptr(cpu, x[1]);
        if (c < 128) {
            if (x[0]) *(uint32_t *)startup_host_ptr(cpu, x[0]) = c;
            x[0] = c ? 1 : 0;
            return;
        }
    }
    if (name && !strcmp(name, "mbsrtowcs")) {
        startup_mbsrtowcs(cpu, x);
        return;
    }
    if (name && !strcmp(name, "wctob")) {
        if (x[0] >= 128) x[0] = (uint32_t)-1;
        return;
    }
    if (name && !strcmp(name, "btowc")) {
        if (x[0] >= 128) x[0] = (uint32_t)-1; /* Bionic WEOF */
        return;
    }
    if (name && !strcmp(name, "__ctype_get_mb_cur_max")) {
        x[0] = 1; /* C locale */
        return;
    }
    if (name && !strcmp(name, "localeconv")) {
        x[0] = startup.guest_lconv;
        return;
    }
    if (name && (!strcmp(name, "tolower") || !strcmp(name, "towlower"))) {
        const int32_t c = (int32_t)x[0];
        x[0] = (uint32_t)(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        return;
    }
    if (name && (!strcmp(name, "toupper") || !strcmp(name, "towupper"))) {
        const int32_t c = (int32_t)x[0];
        x[0] = (uint32_t)(c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c);
        return;
    }
    if (name && x[1] == (uintptr_t)startup.c_locale) {
        if (!strcmp(name, "toupper_l")) {
            x[0] = (uint32_t)_toupper_l((int)x[0], startup.c_locale);
            return;
        }
        if (!strcmp(name, "tolower_l")) {
            x[0] = (uint32_t)_tolower_l((int)x[0], startup.c_locale);
            return;
        }
        if (!strcmp(name, "towupper_l")) {
            if (x[0] < 128) x[0] = (uint32_t)_toupper_l((int)x[0], startup.c_locale);
            return;
        }
        if (!strcmp(name, "towlower_l")) {
            if (x[0] < 128) x[0] = (uint32_t)_tolower_l((int)x[0], startup.c_locale);
            return;
        }
    }
    if (name && !strcmp(name, "timegm") && x[0]) {
        int32_t *date = (int32_t *)startup_host_ptr(cpu, x[0]);
        /* Normalize inside the Windows UTC conversion range. The Gregorian
         * calendar repeats every 400 years, including weekdays. */
        const int64_t year = (int64_t)date[5] - 100;
        const int64_t cycles = year / 400 - (year % 400 < 0);
        struct tm time = {date[0], date[1], date[2], date[3], date[4],
                          (int)(date[5] - cycles * 400), 0, 0, 0};
        const int64_t seconds = _mkgmtime64(&time);
        const int64_t normalized_year = time.tm_year + cycles * 400;
        if (seconds == -1 || normalized_year < INT32_MIN || normalized_year > INT32_MAX) {
            startup_set_errno(cpu, 75); /* EOVERFLOW */
            x[0] = UINT64_MAX;
            return;
        }
        const int32_t normalized[] = {time.tm_sec, time.tm_min, time.tm_hour, time.tm_mday,
            time.tm_mon, (int32_t)normalized_year, time.tm_wday, time.tm_yday, 0};
        memcpy(date, normalized, sizeof normalized);
        const uint64_t zone[] = {0, startup_guest_ptr(cpu, "UTC")};
        memcpy((char *)date + 40, zone, sizeof zone); /* Bionic tm_gmtoff and tm_zone. */
        x[0] = (uint64_t)(seconds + cycles * INT64_C(12622780800));
        return;
    }
    if (name && !strcmp(name, "localtime") && x[0]) {
        const __time64_t seconds = *(const int64_t *)startup_host_ptr(cpu, x[0]);
        struct tm time;
        x[0] = 0;
        if (_localtime64_s(&time, &seconds)) {
            startup_set_errno(cpu, 75); /* EOVERFLOW */
            return;
        }
        startup_thread *thread = startup_current_thread(cpu);
        const int32_t fields[] = {time.tm_sec, time.tm_min, time.tm_hour, time.tm_mday,
            time.tm_mon, time.tm_year, time.tm_wday, time.tm_yday, time.tm_isdst};
        memcpy(thread->local_time.fields, fields, sizeof fields);
        size_t zone_size;
        if (_get_tzname(&zone_size, thread->time_zone, sizeof thread->time_zone, time.tm_isdst > 0))
            thread->time_zone[0] = '\0';
        thread->local_time.zone = startup_guest_ptr(cpu, thread->time_zone);
        thread->local_time.gmtoff = _mkgmtime64(&time) - seconds;
        x[0] = startup_guest_ptr(cpu, &thread->local_time);
        return;
    }
    if (name && (!strcmp(name, "strftime") ||
        (!strcmp(name, "strftime_l") && x[4] == (uintptr_t)startup.c_locale))) {
        const int32_t *in = (const int32_t *)startup_host_ptr(cpu, x[3]);
        const struct tm time = {in[0], in[1], in[2], in[3], in[4], in[5], in[6], in[7], in[8]};
        const char *format = (const char *)startup_host_ptr(cpu, x[2]);
        /* The journal requests Bionic's alternate date format, which is %c in the C locale. */
        if (!strcmp(format, "%Ec")) format = "%c";
        if (!startup.c_locale) startup.c_locale = _create_locale(LC_ALL, "C");
        x[0] = _strftime_l((char *)startup_host_ptr(cpu, x[0]), (size_t)x[1], format, &time, startup.c_locale);
        return;
    }
    if (name && !strcmp(name, "gettimeofday") && !x[1]) {
        const uint64_t ticks = startup_unix_ticks();
        int64_t *tv = (int64_t *)startup_host_ptr(cpu, x[0]);
        tv[0] = (int64_t)(ticks / 10000000);
        tv[1] = (int64_t)(ticks % 10000000 / 10);
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "time")) {
        const uint64_t seconds = startup_unix_ticks() / 10000000;
        if (x[0]) *(uint64_t *)startup_host_ptr(cpu, x[0]) = seconds;
        x[0] = seconds;
        return;
    }
    if (name && !strcmp(name, "clock")) {
        FILETIME created, exited, kernel, user;
        if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
            const uint64_t kernel_ticks = ((uint64_t)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime;
            const uint64_t user_ticks = ((uint64_t)user.dwHighDateTime << 32) | user.dwLowDateTime;
            /* Bionic CLOCKS_PER_SEC is 1,000,000. FILETIME counts 100 ns ticks. */
            x[0] = (kernel_ticks + user_ticks) / 10;
        } else {
            x[0] = UINT64_MAX;
        }
        return;
    }
    if (name && !strcmp(name, "clock_gettime") && x[1]) {
        int64_t *out = (int64_t *)startup_host_ptr(cpu, x[1]);
        const uint32_t clock = (uint32_t)x[0];
        if (clock == 0 || clock == 5) { /* realtime, realtime coarse */
            const uint64_t ticks = startup_unix_ticks();
            out[0] = (int64_t)(ticks / 10000000);
            out[1] = (int64_t)(ticks % 10000000) * 100;
        } else if (clock == 1 || clock == 4 || clock == 6) { /* monotonic clocks */
            LARGE_INTEGER counter, frequency;
            QueryPerformanceCounter(&counter);
            QueryPerformanceFrequency(&frequency);
            out[0] = counter.QuadPart / frequency.QuadPart;
            out[1] = (int64_t)((double)(counter.QuadPart % frequency.QuadPart) * 1e9 / frequency.QuadPart);
        } else {
            startup_set_errno(cpu, 22); /* EINVAL */
            x[0] = UINT64_MAX;
            return;
        }
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "ctime") && x[0]) {
        const __time64_t seconds = *(const __time64_t *)startup_host_ptr(cpu, x[0]);
        if (_ctime64_s(startup.ctime_text, sizeof startup.ctime_text, &seconds)) {
            startup_set_errno(cpu, 75); /* EOVERFLOW */
            x[0] = 0;
        } else {
            x[0] = startup_guest_ptr(cpu, startup.ctime_text);
        }
        return;
    }
    if (name && !strcmp(name, "wcslen")) {
        const uint32_t *start = (const uint32_t *)startup_host_ptr(cpu, x[0]);
        const uint32_t *end = start;
        while (*end) ++end;
        x[0] = (unsigned long long)(end - start);
        return;
    }
    if (name && (!strcmp(name, "wmemcpy") || !strcmp(name, "wmemmove")) &&
        x[2] <= SIZE_MAX / sizeof(uint32_t)) {
        memmove(startup_host_ptr(cpu, x[0]), startup_host_ptr(cpu, x[1]),
               (size_t)x[2] * sizeof(uint32_t));
        return;
    }
    if (name && (!strcmp(name, "wcscmp") || !strcmp(name, "wcsncmp"))) {
        const uint32_t *a = (const uint32_t *)startup_host_ptr(cpu, x[0]);
        const uint32_t *b = (const uint32_t *)startup_host_ptr(cpu, x[1]);
        size_t remaining = name[3] == 'n' ? (size_t)x[2] : SIZE_MAX;
        while (remaining && *a && *a == *b) {
            ++a;
            ++b;
            --remaining;
        }
        x[0] = remaining ? (uint32_t)((*a > *b) - (*a < *b)) : 0;
        return;
    }
    if (name && !strcmp(name, "strlen")) {
        x[0] = strlen((const char *)startup_host_ptr(cpu, x[0]));
        return;
    }
    if (name && (!strcmp(name, "dirname") || !strcmp(name, "basename"))) {
        const char *path = x[0] ? (const char *)startup_host_ptr(cpu, x[0]) : "";
        const char *end = path + strlen(path);
        while (end > path + 1 && end[-1] == '/') --end;
        const char *start = end;
        while (start > path && start[-1] != '/') --start;
        if (!strcmp(name, "dirname")) {
            end = start;
            start = path;
            while (end > path + 1 && end[-1] == '/') --end;
        }
        size_t length = (size_t)(end - start);
        if (!length) { start = *path == '/' ? "/" : "."; length = 1; }
        /* The TAR extractor uses the full path after calling dirname. */
        startup_thread *thread = startup_current_thread(cpu);
        if (length >= sizeof thread->path_part) {
            startup_set_errno(cpu, 36); /* ENAMETOOLONG */
            x[0] = 0;
        } else {
            memcpy(thread->path_part, start, length);
            thread->path_part[length] = '\0';
            x[0] = startup_guest_ptr(cpu, thread->path_part);
        }
        return;
    }
    if (name && !strcmp(name, "strdup") && x[0]) {
        const char *source = (const char *)startup_host_ptr(cpu, x[0]);
        const size_t bytes = strlen(source) + 1;
        void *copy = HeapAlloc(startup.heap, 0, bytes);
        if (copy) memcpy(copy, source, bytes);
        else startup_set_errno(cpu, 12); /* ENOMEM */
        x[0] = copy ? startup_guest_ptr(cpu, copy) : 0;
        return;
    }
    if (name && !strcmp(name, "strlcpy")) {
        const char *source = (const char *)startup_host_ptr(cpu, x[1]);
        const size_t length = strlen(source);
        if (x[2]) {
            char *dest = (char *)startup_host_ptr(cpu, x[0]);
            const size_t copied = length < x[2] ? length : (size_t)x[2] - 1;
            memcpy(dest, source, copied);
            dest[copied] = '\0';
        }
        x[0] = length;
        return;
    }
    if (name && !strcmp(name, "strsep")) {
        void *cursor = startup_host_ptr(cpu, x[0]);
        uint64_t token;
        memcpy(&token, cursor, sizeof token);
        if (token) {
            char *text = (char *)startup_host_ptr(cpu, token);
            const char *delimiters = (const char *)startup_host_ptr(cpu, x[1]);
            char *end = strpbrk(text, delimiters);
            if (end) *end++ = '\0';
            const uint64_t next = end ? startup_guest_ptr(cpu, end) : 0;
            memcpy(cursor, &next, sizeof next);
        }
        x[0] = token;
        return;
    }
    if (name && !strcmp(name, "strcat")) {
        char *dest = (char *)startup_host_ptr(cpu, x[0]);
        const char *source = (const char *)startup_host_ptr(cpu, x[1]);
        memcpy(dest + strlen(dest), source, strlen(source) + 1);
        return;
    }
    if (name && !strcmp(name, "strcpy")) {
        const char *source = (const char *)startup_host_ptr(cpu, x[1]);
        memcpy(startup_host_ptr(cpu, x[0]), source, strlen(source) + 1);
        return;
    }
    if (name && !strcmp(name, "strncpy")) {
        char *dest = (char *)startup_host_ptr(cpu, x[0]);
        const char *src = (const char *)startup_host_ptr(cpu, x[1]);
        const size_t count = (size_t)x[2], length = strnlen(src, count);
        memcpy(dest, src, length);
        memset(dest + length, 0, count - length);
        return;
    }
    if (name && !strcmp(name, "strcmp")) {
        x[0] = (uint32_t)strcmp((const char *)startup_host_ptr(cpu, x[0]),
                               (const char *)startup_host_ptr(cpu, x[1]));
        return;
    }
    if (name && !strcmp(name, "strncmp")) {
        x[0] = (uint32_t)strncmp((const char *)startup_host_ptr(cpu, x[0]),
                                (const char *)startup_host_ptr(cpu, x[1]), (size_t)x[2]);
        return;
    }
    if (name && !strcmp(name, "strcasecmp")) {
        x[0] = (uint32_t)_stricmp((const char *)startup_host_ptr(cpu, x[0]),
                                 (const char *)startup_host_ptr(cpu, x[1]));
        return;
    }
    if (name && !strcmp(name, "strerror")) {
        startup_thread *thread = startup_current_thread(cpu);
        const int error = (int32_t)x[0];
        /* The common POSIX numbers agree with the CRT. The extensions used
         * by the startup services have Android's numbering. */
        const char *message = NULL;
        switch (error) {
        case 35: message = "Resource deadlock avoided"; break;
        case 38: message = "Function not implemented"; break;
        case 75: message = "Value too large for defined data type"; break;
        case 84: message = "Illegal byte sequence"; break;
        case 95: message = "Operation not supported"; break;
        case 110: message = "Connection timed out"; break;
        }
        if (message) snprintf(thread->error_text, sizeof thread->error_text, "%s", message);
        else if (error > 34 || error < 0 ||
                 strerror_s(thread->error_text, sizeof thread->error_text, error) != 0)
            snprintf(thread->error_text, sizeof thread->error_text, "Unknown error %d", error);
        x[0] = startup_guest_ptr(cpu, thread->error_text);
        return;
    }
    if (name && !strcmp(name, "memcmp")) {
        x[0] = (uint32_t)memcmp(startup_host_ptr(cpu, x[0]), startup_host_ptr(cpu, x[1]),
                                (size_t)x[2]);
        return;
    }
    if (name && !strcmp(name, "getenv")) {
        const char *key = (const char *)startup_host_ptr(cpu, x[0]);
        if (!strcmp(key, "OPENSSL_armcap")) x[0] = startup.armcap_value;
        else if (!strcmp(key, "OPENSSL_CONF")) x[0] = startup.openssl_conf_value;
        else x[0] = 0;
        return;
    }
    if (name && !strncmp(name, "strto", 5)) {
        const int signed_locale = !strcmp(name, "strtoll_l");
        const int unsigned_locale = !strcmp(name, "strtoull_l");
        const int signed_value = signed_locale || !strcmp(name, "strtol") || !strcmp(name, "strtoll");
        const int unsigned_value = unsigned_locale || !strcmp(name, "strtoul") || !strcmp(name, "strtoull");
        const int double_value = !strcmp(name, "strtod");
        const int float_value = !strcmp(name, "strtof");
        const int localized = signed_locale || unsigned_locale;
        if ((signed_value || unsigned_value || double_value || float_value) &&
            (!localized || x[3] == (uintptr_t)startup.c_locale)) {
            const char *start = (const char *)startup_host_ptr(cpu, x[0]);
            _locale_t locale = localized ? startup.c_locale : NULL;
            char *end = (char *)start;
            const int old_errno = errno;
            errno = 0;
            if (double_value) {
                const double value = strtod(start, &end);
                memcpy((char *)cpu + SNX_CPU_V, &value, sizeof value);
            } else if (float_value) {
                const float value = strtof(start, &end);
                memcpy((char *)cpu + SNX_CPU_V, &value, sizeof value);
            } else if (signed_value) {
                x[0] = (uint64_t)_strtoi64_l(start, &end, (int)x[2], locale);
            } else {
                x[0] = _strtoui64_l(start, &end, (int)x[2], locale);
            }
            if (errno == ERANGE) startup_set_errno(cpu, 34);
            else if (errno == EINVAL) startup_set_errno(cpu, 22);
            errno = old_errno;
            if (x[1]) *(unsigned long long *)startup_host_ptr(cpu, x[1]) = startup_guest_ptr(cpu, end);
            return;
        }
    }
    if (name && !strcmp(name, "atoi")) {
        x[0] = (uint32_t)atoi((const char *)startup_host_ptr(cpu, x[0]));
        return;
    }
    if (name && !strcmp(name, "atof")) {
        const double value = strtod((const char *)startup_host_ptr(cpu, x[0]), NULL);
        memcpy((char *)cpu + SNX_CPU_V, &value, sizeof value);
        return;
    }
    if (name && !strcmp(name, "sscanf") && x[0] && x[1]) {
        const char *text = (const char *)startup_host_ptr(cpu, x[0]);
        const char *format = (const char *)startup_host_ptr(cpu, x[1]);
        if (!strcmp(format, "%o") && x[2]) {
            unsigned value;
            const int fields = sscanf_s(text, "%o", &value);
            if (fields == 1) memcpy(startup_host_ptr(cpu, x[2]), &value, sizeof value);
            x[0] = (uint32_t)fields;
            return;
        }
        if (!strcmp(format, "%*lo")) {
            x[0] = (uint32_t)sscanf_s(text, "%*llo");
            return;
        }
        snprintf(startup.result->detail, sizeof startup.result->detail, "%.127s", format);
    }
    if (name && (!strcmp(name, "swprintf") || !strcmp(name, "vswprintf")) && x[0] && x[2]) {
        /* libc++ uses ASCII numeric formats for to_wstring. Format the number
         * with the guest ABI and widen it into the Android wchar_t buffer. */
        const uint32_t *guest_format = (const uint32_t *)startup_host_ptr(cpu, x[2]);
        char format[64], text[96];
        size_t count = 0;
        while (count + 1 < sizeof format && guest_format[count] && guest_format[count] <= 0x7f) {
            format[count] = (char)guest_format[count];
            ++count;
        }
        format[count] = '\0';
        startup_va_list args = {0};
        if (name[0] == 's') {
            args.stack = x[31];
            args.gp_top = startup_guest_ptr(cpu, x + 8);
            args.fp_top = startup_guest_ptr(cpu, (const char *)cpu + SNX_CPU_V + 8 * 16);
            args.gp_offset = (3 - 8) * 8;
            args.fp_offset = -8 * 16;
        } else if (x[3]) {
            memcpy(&args, startup_host_ptr(cpu, x[3]), sizeof args);
        } else {
            x[0] = UINT32_MAX;
            return;
        }
        size_t length;
        uint32_t *dest = (uint32_t *)startup_host_ptr(cpu, x[0]);
        const size_t capacity = (size_t)x[1];
        if (capacity) dest[0] = 0;
        if (guest_format[count] || !startup_format(cpu, text, sizeof text, format, &args, &length) ||
            length >= sizeof text || length >= capacity) {
            x[0] = UINT32_MAX;
            return;
        }
        for (size_t i = 0; i <= length; ++i) dest[i] = (unsigned char)text[i];
        x[0] = length;
        return;
    }
    if (name && (!strcmp(name, "snprintf") || !strcmp(name, "vsnprintf") || !strcmp(name, "__vsnprintf_chk") ||
                 !strcmp(name, "sprintf") || !strcmp(name, "vsprintf") || !strcmp(name, "printf"))) {
        const int checked = !strcmp(name, "__vsnprintf_chk");
        const int bounded = strstr(name, "snprintf") != NULL;
        const int debug_output = name[0] == 'p';
        char output[512];
        const unsigned format_index = debug_output ? 0 : checked ? 4 : bounded ? 2 : 1;
        const unsigned first_arg = format_index + 1;
        const size_t capacity = debug_output ? sizeof output : bounded ? (size_t)x[1] : SIZE_MAX;
        if (checked && capacity > x[3]) startup_stop();
        const char *format = (const char *)startup_host_ptr(cpu, x[format_index]);
        char *dest = debug_output ? output : x[0] ? (char *)startup_host_ptr(cpu, x[0]) : NULL;
        startup_va_list args = {0};
        startup_va_list *arguments = &args;
        if (name[0] == 's' || debug_output) {
            args.stack = x[31];
            args.gp_top = startup_guest_ptr(cpu, x + 8);
            args.fp_top = startup_guest_ptr(cpu, (const char *)cpu + SNX_CPU_V + 8 * 16);
            args.gp_offset = ((int)first_arg - 8) * 8;
            args.fp_offset = -8 * 16;
        } else if (x[first_arg]) {
            memcpy(&args, startup_host_ptr(cpu, x[first_arg]), sizeof args);
        } else {
            arguments = NULL;
        }
        size_t length;
        if (x[format_index] && (!capacity || dest) && startup_format(cpu, dest, capacity, format, arguments, &length)) {
            if (debug_output) OutputDebugStringA(output);
            x[0] = length;
            return;
        }
        if (debug_output) {
            x[0] = UINT32_MAX;
            return;
        }
        if (x[format_index]) snprintf(startup.result->detail, sizeof startup.result->detail, "%.127s", format);
    }
    if (name && !strcmp(name, "getauxval")) {
        switch (x[0]) {
        case 6: x[0] = 4096; return; /* AT_PAGESZ */
        case 16: x[0] = 3; return;   /* AT_HWCAP: FP and ASIMD */
        case 23:                    /* AT_SECURE */
        case 26: x[0] = 0; return;   /* AT_HWCAP2 */
        }
    }
    if (name && !strcmp(name, "memset")) {
        memset(startup_host_ptr(cpu, x[0]), (int)x[1], (size_t)x[2]);
        return;
    }
    if (name && !strcmp(name, "pthread_mutexattr_init")) {
        *(uint32_t *)startup_host_ptr(cpu, x[0]) = 0;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_mutexattr_destroy")) {
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_mutexattr_settype")) {
        const uint32_t type = (uint32_t)x[1];
        if (type <= 2) *(uint32_t *)startup_host_ptr(cpu, x[0]) = type;
        x[0] = type <= 2 ? 0 : 22; /* EINVAL */
        return;
    }
    if (name && !strcmp(name, "pthread_mutexattr_setpshared")) {
        const uint32_t mode = (uint32_t)x[1];
        x[0] = mode == 0 ? 0 : mode == 1 ? 95 : 22; /* ENOTSUP or EINVAL */
        return;
    }
    if (name && !strcmp(name, "pthread_mutex_init")) {
        const uint32_t type = x[1] ? *(const uint32_t *)startup_host_ptr(cpu, x[1]) : 0;
        uint32_t *mutex = (uint32_t *)startup_host_ptr(cpu, x[0]);
        memset(mutex, 0, 40);  /* Bionic LP64 pthread_mutex_t */
        mutex[0] = type << 14;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_mutex_destroy")) {
        uint32_t *mutex = (uint32_t *)startup_host_ptr(cpu, x[0]);
        x[0] = mutex[1] ? EBUSY : 0;
        if (!x[0]) memset(mutex, 0, 40); /* Bionic LP64 pthread_mutex_t */
        return;
    }
    if (name && (!strcmp(name, "pthread_mutex_lock") || !strcmp(name, "pthread_mutex_trylock"))) {
        uint32_t *mutex = (uint32_t *)startup_host_ptr(cpu, x[0]);
        x[0] = startup_mutex_lock(cpu, mutex, !strcmp(name, "pthread_mutex_trylock"));
        return;
    }
    if (name && !strcmp(name, "pthread_mutex_unlock")) {
        x[0] = startup_mutex_unlock(cpu, (uint32_t *)startup_host_ptr(cpu, x[0]));
        return;
    }
    if (name && !strcmp(name, "pthread_condattr_init") && x[0]) {
        *(uint64_t *)startup_host_ptr(cpu, x[0]) = 0; /* Bionic LP64 pthread_condattr_t */
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_condattr_destroy") && x[0]) {
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_cond_init") && x[0] &&
        (!x[1] || !*(const uint64_t *)startup_host_ptr(cpu, x[1]))) {
        memset(startup_host_ptr(cpu, x[0]), 0, 48); /* Bionic LP64 pthread_cond_t */
        x[0] = 0;
        return;
    }
    if (name && startup_condition_svc(cpu, name, x)) return;
    if (name && startup_semaphore_svc(cpu, name, x)) return;
    if (name && startup_rwlock_svc(cpu, name, x)) return;
    if (name && !strcmp(name, "pthread_once") && startup_once(cpu, x)) return;
    if (name && !strcmp(name, "pthread_attr_init")) {
        startup_thread_attr *attr = (startup_thread_attr *)startup_host_ptr(cpu, x[0]);
        memset(attr, 0, sizeof *attr);
        attr->stack_size = 1024 * 1024;
        attr->guard_size = 4096;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_attr_destroy")) {
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_attr_setdetachstate")) {
        startup_thread_attr *attr = (startup_thread_attr *)startup_host_ptr(cpu, x[0]);
        const uint32_t mode = (uint32_t)x[1];
        if (mode <= 1) attr->flags = (attr->flags & ~1u) | mode;
        x[0] = mode <= 1 ? 0 : 22; /* EINVAL */
        return;
    }
    if (name && !strcmp(name, "pthread_attr_setstacksize")) {
        startup_thread_attr *attr = (startup_thread_attr *)startup_host_ptr(cpu, x[0]);
        if (x[1] >= 16384) attr->stack_size = x[1];
        x[0] = x[1] >= 16384 ? 0 : 22; /* EINVAL */
        return;
    }
    if (name && !strcmp(name, "pthread_attr_getschedparam") && x[0] && x[1]) {
        const startup_thread_attr *attr = (const startup_thread_attr *)startup_host_ptr(cpu, x[0]);
        *(int32_t *)startup_host_ptr(cpu, x[1]) = attr->priority;
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_attr_setschedparam") && x[0] && x[1]) {
        startup_thread_attr *attr = (startup_thread_attr *)startup_host_ptr(cpu, x[0]);
        attr->priority = *(const int32_t *)startup_host_ptr(cpu, x[1]);
        x[0] = 0;
        return;
    }
    if (name && !strcmp(name, "pthread_attr_setschedpolicy") && x[0]) {
        startup_thread_attr *attr = (startup_thread_attr *)startup_host_ptr(cpu, x[0]);
        const uint32_t policy = (uint32_t)x[1];
        if (policy <= 2) attr->policy = (int32_t)policy;
        x[0] = policy <= 2 ? 0 : 22; /* EINVAL */
        return;
    }
    if (name && !strcmp(name, "pthread_create")) {
        if (startup_create_thread(cpu, x)) return;
        snprintf(startup.result->detail, sizeof startup.result->detail,
                 "guest thread entry 0x%llx, caller 0x%llx", x[2], x[30]);
    }
    if (name && startup_thread_lifecycle_svc(cpu, name, x)) return;
    if (name && (!strcmp(name, "pthread_self") || !strcmp(name, "gettid"))) {
        x[0] = startup_current_thread(cpu)->id;
        return;
    }
    if (name && !strcmp(name, "syscall")) {
        if (x[0] == 178) { /* AArch64 gettid */
            x[0] = startup_current_thread(cpu)->id;
        } else {
            PVZ2_AUDIT_HOST_EVENT(cpu, "unsupported", imm, "syscall.ENOSYS");
            startup_set_errno(cpu, 38); /* ENOSYS */
            x[0] = UINT64_MAX;
        }
        return;
    }
    if (name && (!strcmp(name, "getpwnam") || !strcmp(name, "getgrnam"))) {
        x[0] = 0; /* There is no POSIX account database in app storage. */
        return;
    }
    if (name && !strcmp(name, "geteuid")) {
        x[0] = 10000; /* Android's app UID range starts here. */
        return;
    }
    if (name && (!strcmp(name, "sched_get_priority_min") || !strcmp(name, "sched_get_priority_max"))) {
        switch ((uint32_t)x[0]) {
        case 0: case 3: case 5: case 6: x[0] = 0; break;
        case 1: case 2: x[0] = !strcmp(name, "sched_get_priority_max") ? 99 : 1; break;
        default:
            startup_set_errno(cpu, 22); /* EINVAL */
            x[0] = UINT64_MAX;
            break;
        }
        return;
    }
    if (name && !strcmp(name, "pthread_setschedparam") && x[2]) {
        const startup_thread *thread = startup_find_worker(x[0]);
        const uint32_t policy = (uint32_t)x[1];
        const int32_t priority = *(const int32_t *)startup_host_ptr(cpu, x[2]);
        if (!thread && x[0] != startup.main_thread.id) x[0] = 3; /* ESRCH */
        else if (!policy && !priority) x[0] = 0;
        else if ((policy == 1 || policy == 2) && priority >= 1 && priority <= 99) x[0] = 1; /* EPERM */
        else x[0] = 22; /* EINVAL */
        return;
    }
    if (name && !strcmp(name, "pthread_exit") && startup_current_thread(cpu) != &startup.main_thread) {
        startup_thread *thread = startup_current_thread(cpu);
        thread->exit_value = x[0];
        thread->exiting = 1;
        startup_stop();
    }
    if (name && startup_thread_key_svc(cpu, name, x)) return;
    if (name && !startup.result->detail[0]) {
        snprintf(startup.result->detail, sizeof startup.result->detail,
                 "x0=0x%llx x1=0x%llx x2=0x%llx x3=0x%llx lr=0x%llx",
                 x[0], x[1], x[2], x[3], x[30]);
    }
    startup.result->unhandled_svc = (int)imm;
    PVZ2_AUDIT_HOST_EVENT(cpu, "unsupported", imm, startup_service_name((int)imm));
    startup_stop();
}

static void startup_svc(void *cpu, uint32_t imm)
{
    startup_thread *thread = startup_current_thread(cpu);
    if (!thread->running_unlocked) {
        startup_svc_locked(cpu, imm);
        return;
    }
    EnterCriticalSection(&startup.execution);
    thread->running_unlocked = 0;
    __try {
        if (startup.stopping || startup.worker_fault) startup_stop();
        startup_svc_locked(cpu, imm);
    } __finally {
        thread->running_unlocked = 1;
        LeaveCriticalSection(&startup.execution);
    }
}

typedef int (*startup_call)(void **disp, unsigned long long lo, void *cpu,
                            unsigned long long pc, const unsigned long long *args,
                            int nargs, int *fault);

static int startup_launch_native(void *cpu, startup_call call, unsigned native,
                                 uint64_t arg1, uint64_t arg2, int extra_args,
                                 game_frame_timing *timing = nullptr)
{
    guest_startup_result *result = startup.result;
    result->launch_step = kStartupNatives[native].name;
    result->detail[0] = '\0';
    result->entry = startup.native_pc[native];
    if (startup.video && startup.video->progress && native != NATIVE_DRAW_FRAME && native != NATIVE_PUMP_QUEUE)
        startup.video->progress(startup.video->context, result->launch_step, result->obb_bytes_read);
    if (!result->entry) {
        result->fault = 2;
        return 0;
    }
    const unsigned long long args[] = {startup.env, kStartupNatives[native].class_handle, arg1, arg2};
    /* The surface callbacks can poll for completion of a guest asset job.
     * Give workers the execution lock while the main CPU runs translated code.
     * Main-thread services acquire the lock when they touch host state. */
    const int parallel = native >= NATIVE_DRAW_FRAME && native <= NATIVE_PUMP_QUEUE;
    if (parallel) {
        startup.main_thread.running_unlocked = 1;
        LeaveCriticalSection(&startup.execution);
    }
    const auto call_started = timing ? startup_timing_now() : 0;
    call(startup.dispatch, startup.code_lo, cpu, result->entry, args, 2 + extra_args, &result->fault);
    const auto call_finished = timing ? startup_timing_now() : 0;
    if (parallel) {
        EnterCriticalSection(&startup.execution);
        startup.main_thread.running_unlocked = 0;
        if (startup.worker_fault) result->fault = 1;
    }
    if (timing) {
        timing->native_draw_us = call_finished - call_started;
        timing->draw_lock_us = startup_timing_now() - call_finished;
    }
    if (result->fault) return 0;
    result->entry = 0;
    return 1;
}

static int startup_main_menu_visible(void *cpu, int require_modal)
{
    /* Reflourished 1.5.0 stores the MainMenu widget in LawnApp at +0xb00. */
    const uint64_t pvz2 = kGuestModules[2].base;
    uint64_t app_slot, app, menu, vtable;
    __try {
        memcpy(&app_slot, startup_host_ptr(cpu, pvz2 + 0x2511918), sizeof app_slot);
        if (!app_slot) return 0;
        memcpy(&app, startup_host_ptr(cpu, app_slot), sizeof app);
        if (!app) return 0;
        memcpy(&menu, startup_host_ptr(cpu, app + 0xb00), sizeof menu);
        if (!menu) return 0;
        memcpy(&vtable, startup_host_ptr(cpu, menu), sizeof vtable);
        if (vtable != pvz2 + 0x2388368) return 0;
        if (!require_modal) return 1;

        /* A wheel swipe is for a title-screen dialog. Leave the lawn and title shortcuts alone. */
        uint64_t board, manager, modal;
        memcpy(&board, startup_host_ptr(cpu, app + 0x9a8), sizeof board);
        if (board) return 0;
        memcpy(&manager, startup_host_ptr(cpu, menu + 0x20), sizeof manager);
        if (!manager) return 0;
        memcpy(&modal, startup_host_ptr(cpu, manager + 0xe0), sizeof modal);
        return modal != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

#include "game_tutorial.h"
#include "guest_edit_field.h"
#include "guest_main_menu.h"
#include "guest_inline_text.h"
#include "guest_map_event_picker.h"
#include "guest_button_focus.h"

static int startup_prepare_initial_surface(void *cpu, startup_call call, int width, int height)
{
    /* The AndroidAppDriver normally sets the first-resize flag from its view.
     * Set it for our host surface so matching dimensions still create a render target. */
    const uint64_t pvz2 = kGuestModules[2].base;
    uint64_t app, renderer = 0, target = 0;
    memcpy(&app, startup_host_ptr(cpu, pvz2 + 0x25a4e50), sizeof app);
    if (app) *(uint8_t *)startup_host_ptr(cpu, app + 0x1b0) |= 1;
    if (!startup_launch_native(cpu, call, NATIVE_SURFACE_CHANGED, width, height, 2)) return 0;

    const ULONGLONG deadline = GetTickCount64() + 5000;
    do {
        if (!startup_launch_native(cpu, call, NATIVE_PUMP_QUEUE, 0, 0, 0)) return 0;
        if (app) {
            memcpy(&renderer, startup_host_ptr(cpu, app + 0x98), sizeof renderer);
            if (renderer) {
                memcpy(&target, startup_host_ptr(cpu, renderer + 0xcb0), sizeof target);
                if (target && !(*(const uint8_t *)startup_host_ptr(cpu, app + 0x1b0) & 1)) return 1;
            }
        }
        LeaveCriticalSection(&startup.execution);
        Sleep(10);
        EnterCriticalSection(&startup.execution);
    } while (GetTickCount64() < deadline);

    /* The surface resize is normally queued by AndroidSurfaceView. If it did not
     * create a target, run the same resize handler on the thread that owns EGL. */
    const uint64_t resize = pvz2 + 0x166ffc0;
    if (app && renderer && !target && startup_has_code(resize)) {
        *(uint8_t *)startup_host_ptr(cpu, app + 0x1b0) |= 1;
        const unsigned long long args[] = {app, (unsigned)width, (unsigned)height};
        startup.result->launch_step = "initial render target resize";
        if (startup_guest_callback(cpu, resize, args, 3)) {
            startup.result->fault = 1;
            return 0;
        }
        memcpy(&target, startup_host_ptr(cpu, renderer + 0xcb0), sizeof target);
        if (target) return 1;
    }
    startup.result->launch_step = "waiting for first render target";
    snprintf(startup.result->detail, sizeof startup.result->detail, "app=0x%llx renderer=0x%llx target=0x%llx",
             (unsigned long long)app, (unsigned long long)renderer, (unsigned long long)target);
    startup.result->fault = 4;
    return 0;
}

static guest_startup_result startup_run(void **disp, unsigned long long lo, void *cpu,
                                        unsigned long long scratch, startup_call call,
                                        const wchar_t *storage_root, const wchar_t *packaged_storage_root,
                                        int launch, int width, int height,
                                        const guest_startup_video *video)
{
    guest_startup_result result = {0};
    result.attempted = 1;
    result.unhandled_svc = -1;
    if (SNX_GUEST_STUB_COUNT < STARTUP_JNI_BASE + STARTUP_JNI_SLOTS) {
        result.fault = 4;
        return result;
    }
    startup.heap = HeapCreate(0, 0, 0);
    if (!startup.heap) {
        result.fault = 4;
        return result;
    }
    startup.result = &result;
    startup.storage_root = storage_root;
    startup.packaged_storage_root = packaged_storage_root;
    startup.cdn_storage_root = startup_cdn_root(storage_root, packaged_storage_root);
    startup.gl_view_scale = 1.0f;
    startup.target_fps = 60;
    startup.surface = game_surface_dimensions(width, height);
    startup.gl_viewport[2] = startup.gl_scissor[2] = startup.surface.display_width;
    startup.gl_viewport[3] = startup.gl_scissor[3] = startup.surface.display_height;
    startup.video = video;
    startup_gles_bind_imports(video ? video->gles : nullptr);
    startup.menu_layout_supported = video && video->menu_present && startup_menu_layout_supported(cpu);
    startup.dispatch = disp;
    startup.code_lo = lo;
    startup.code_hi = *(const unsigned long long *)((char *)cpu + SNX_CPU_CODE_HI);
    startup_set_menu_drawing(true);
    startup_set_map_picker_drawing(true);
    startup_set_button_focus_drawing(true);
    startup_set_map_inline_drawing(true);
    startup_set_narration_inline_drawing(true);
    startup_set_tutorial_advice_drawing(cpu, true);
    startup_set_tutorial_localization(true);
    startup_set_gameplay_hooks(true);
    gameplay_reset_board();
    startup_set_menu_navigation(true);
    startup.maps_handle = scratch + 0x130;
    startup.null_handle = scratch + 0x140;
    for (size_t i = 0; i < SNX_GUEST_STUB_COUNT; ++i) {
        if (kStubSymbols[i] && !strcmp(kStubSymbols[i], "__sF")) {
            startup.standard_streams = SNX_GUEST_STUB_BASE + 8ull * i;
            break;
        }
    }
    InitializeCriticalSection(&startup.execution);
    startup.random_state = 1;
    InitializeConditionVariable(&startup.thread_changed);
    EnterCriticalSection(&startup.execution);
    startup.main_thread.id = 1;
    startup.main_thread.guest_errno = scratch + 0x138;
    startup.main_thread.locale = UINT64_MAX; /* LC_GLOBAL_LOCALE */
    cpu_ptr(cpu, SNX_CPU_THREAD, &startup.main_thread);
    startup_set_errno(cpu, 0);
    startup.guest_lconv = scratch + 0x300;
    /* Bionic LP64 lconv for the C locale. All strings are guest pointers. */
    unsigned long long *lconv = (unsigned long long *)startup_host_ptr(cpu, startup.guest_lconv);
    const unsigned long long decimal = startup.guest_lconv + 0x60;
    memcpy(startup_host_ptr(cpu, decimal), ".", sizeof ".");
    startup.guest_locale_name = decimal + sizeof ".";
    memcpy(startup_host_ptr(cpu, startup.guest_locale_name), "C", sizeof "C");
    lconv[0] = decimal;
    for (size_t i = 1; i < 10; ++i) lconv[i] = decimal + 1;
    memset(lconv + 10, 127, 14);

    /* These are guest pointers to guest tables, with translated SVC stubs as entries. */
    const unsigned long long vm_table = scratch + 0x1000;
    const unsigned long long env_table = scratch + 0x1100;
    startup.vm = scratch + 0x120;
    startup.env = scratch + 0x128;
    *(unsigned long long *)startup_host_ptr(cpu, startup.vm) = vm_table;
    *(unsigned long long *)startup_host_ptr(cpu, startup.env) = env_table;
    unsigned long long *vm = (unsigned long long *)startup_host_ptr(cpu, vm_table);
    unsigned long long *env = (unsigned long long *)startup_host_ptr(cpu, env_table);
    for (unsigned i = 3; i < 8; ++i)
        vm[i] = SNX_GUEST_STUB_BASE + 8ull * (i == 6 ? STARTUP_VM_GET_ENV : STARTUP_VM_GET_ENV + i - 2);
    for (unsigned i = 4; i < STARTUP_JNI_SLOTS; ++i)
        env[i] = SNX_GUEST_STUB_BASE + 8ull * (STARTUP_JNI_BASE + i);
    cpu_u64(cpu, SNX_CPU_TPIDR, scratch + 0x2000);

    /* The upstream driver initializes dependencies and the game, calls the game's
     * JNI_OnLoad, and then initializes the mod so its hooks see registered natives. */
    const unsigned long long argv = scratch + 0x2100;
    const unsigned long long envp = argv + 16;
    const unsigned long long arg0 = envp + 24;
    const unsigned long long armcap = arg0 + sizeof "app_process64";
    const unsigned long long openssl_conf = armcap + sizeof "OPENSSL_armcap=0";
    *(unsigned long long *)startup_host_ptr(cpu, argv) = arg0;
    *(unsigned long long *)startup_host_ptr(cpu, envp) = armcap;
    *(unsigned long long *)startup_host_ptr(cpu, envp + 8) = openssl_conf;
    memcpy(startup_host_ptr(cpu, arg0), "app_process64", sizeof "app_process64");
    /* Select OpenSSL's portable routines. Its ARM feature probes rely on Unix
     * signal delivery around optional CPU instructions. */
    memcpy(startup_host_ptr(cpu, armcap), "OPENSSL_armcap=0", sizeof "OPENSSL_armcap=0");
    startup.armcap_value = armcap + sizeof "OPENSSL_armcap=" - 1;
    /* OpenSSL's packaged default path points at its build machine. Give it an
     * empty guest configuration during startup. */
    memcpy(startup_host_ptr(cpu, openssl_conf), "OPENSSL_CONF=/dev/null", sizeof "OPENSSL_CONF=/dev/null");
    startup.openssl_conf_value = openssl_conf + sizeof "OPENSSL_CONF=" - 1;
    const unsigned long long ctor_args[] = {1, argv, envp};
    const unsigned long long jni_args[] = {startup.vm, 0};
    const size_t count = sizeof kGuestConstructors / sizeof *kGuestConstructors - 1;
    for (size_t i = 0; i <= count; ++i) {
        if (i == SNX_GUEST_CTORS_BEFORE_JNI) {
            result.entry = SNX_GUEST_NIMBLE_ONLOAD_PC;
            result.nimble_jni_version = call(disp, lo, cpu, result.entry, jni_args, 2, &result.fault);
            if (result.fault || result.nimble_jni_version != JNI_VERSION_1_6) break;
            result.entry = SNX_GUEST_JNI_ONLOAD_PC;
            const int version = call(disp, lo, cpu, result.entry, jni_args, 2, &result.fault);
            result.jni_entered = result.fault < 2;
            if (result.fault) break;
            result.jni_version = version;
            for (size_t n = 0; n < STARTUP_NATIVE_COUNT; ++n)
                result.natives_registered += startup.native_pc[n] != 0;
            if (version != JNI_VERSION_1_4 || result.natives_registered != STARTUP_NATIVE_COUNT) break;
        }
        if (i == count) {
            result.entry = 0;
            break;
        }
        result.entry = kGuestConstructors[i + 1];
        call(disp, lo, cpu, result.entry, ctor_args, 3, &result.fault);
        if (result.fault) break;
        ++result.constructors;
    }

    if (launch >= STARTUP_INITIALIZE_GAME && !result.entry && !result.fault) {
        result.launch_step = "Nimble onApplicationLaunch";
        result.entry = SNX_GUEST_NIMBLE_LAUNCH_PC;
        const unsigned long long launch_args[] = {startup.env, 0, 0};
        call(disp, lo, cpu, result.entry, launch_args, 3, &result.fault);
        if (!result.fault) {
            result.launch_step = "Native_GameAppInitialize";
            result.entry = startup.native_pc[NATIVE_GAME_INITIALIZE];
            const unsigned long long init_args[] = {startup.env, CLASS_GAME_APP,
                CLASS_SURFACE_VIEW, CLASS_HTTP_PROXY, CLASS_CLOUD, CLASS_PLAY_CONNECT,
                CLASS_PLAY_ACHIEVEMENTS, CLASS_PLAY_LEADERBOARD, CLASS_NOTIFICATION};
            result.launch_ok = (uint8_t)call(disp, lo, cpu, result.entry, init_args, 9,
                                             &result.fault) != 0 && !result.fault;
            if (result.launch_ok) result.entry = 0;
        }
    }
    if (launch >= STARTUP_BOOT_GAME && result.launch_ok) {
        if (startup_launch_native(cpu, call, NATIVE_LIFECYCLE_OBSERVER, 0, 0, 0)) {
            const unsigned long long empty = startup_new_local(cpu, "");
            result.will_finish_ok = startup_launch_native(cpu, call, NATIVE_WILL_FINISH_LAUNCHING, empty, 0, 1);
        }
    }
    int main_menu_visible = 0;
    if (launch >= STARTUP_DRAW_GAME && result.will_finish_ok &&
        startup_launch_native(cpu, call, NATIVE_DID_FINISH_LAUNCHING, 0, 0, 0) &&
        startup_launch_native(cpu, call, NATIVE_NOTIFY_APP_RUNNING, 1, 0, 1) &&
        startup_launch_native(cpu, call, NATIVE_WILL_BECOME_FOREGROUND, 0, 0, 0) &&
        startup_launch_native(cpu, call, NATIVE_NOTIFY_SURFACE_CHANGE, 1, 0, 1) &&
        startup_launch_native(cpu, call, NATIVE_NOTIFY_FOCUS, 1, 0, 1) &&
        startup_launch_native(cpu, call, NATIVE_DID_BECOME_ACTIVE, 0, 0, 0) &&
        startup_launch_native(cpu, call, NATIVE_NOTIFY_AUDIO_GAINED_FOCUS, 0, 0, 0) &&
        startup_launch_native(cpu, call, NATIVE_SURFACE_CREATED, 0, 0, 0) &&
        startup_prepare_initial_surface(cpu, call, startup.surface.display_width, startup.surface.display_height)) {
        if (video && video->progress) video->progress(video->context, "first guest draw", result.obb_bytes_read);
        startup.frame_telemetry = video && video->present && video->clock_us;
        for (;;) {
            PVZ2_AUDIT_FRAME_STAGE("controller input");
            game_frame_timing timing = {0};
            timing.started_us = startup_timing_now();
            if (video && video->input) {
                startup_read_edit_field(cpu, &startup.input.edit_field);
                startup_capture_editor_keyboard_focus(cpu);
                video->input(video->context, &startup.input, &startup.keyboard);
            }
            PVZ2_AUDIT_FRAME_STAGE("controller update");
            if (video && video->menu_present && !startup_update_main_menu(cpu)) {
                result.fault = 1;
                break;
            }
            const unsigned long long queued_at = startup_timing_now();
            PVZ2_AUDIT_FRAME_STAGE("native queue");
            if (!startup_pump_http(cpu) || !startup_launch_native(cpu, call, NATIVE_PUMP_QUEUE, 0, 0, 0)) break;
            const unsigned long long draw_at = startup_timing_now();
            uint8_t *draw_flag = NULL;
            PVZ2_AUDIT_FRAME_STAGE("pre-draw UI capture");
            if (!startup_tutorial_draw_flag(cpu, &draw_flag)) {
                result.fault = 1;
                break;
            }
            const uint8_t previous_draw_flag = draw_flag ? *draw_flag : 0;
            if (draw_flag) *draw_flag = 0;
            game_menu_view view = {0};
            startup.gameplay_forced_advice_source = 0;
            startup.zen_sprout_bank_draw = 0;
            startup.zen_sprout_glyph = {};
            if (video && video->menu_present && (startup.input.menu_pad.device || startup.input.menu_mouse.active ||
                                                 game_controller_prompts(startup.input)))
                startup_capture_main_menu(cpu, &view, menu_capture_pass::before_draw);
            const uint64_t draw_selected = startup_menu_frame_selection(view);
            startup_capture_button_focus(cpu, view, draw_selected);
            startup.narration_glyphs = {};
            startup_capture_inline_text(cpu, view, draw_selected);
            startup_capture_menu_highlight(cpu, view);
            menu_draw_flags hidden_widgets = {};
            if (!startup.input.keyboard_prompts || startup.menu_announcements)
                menu_hide_title_buttons(cpu, &hidden_widgets);
            // Keep the guest controls available to both controller and pointer input.
            // Suppress their native artwork only during this draw.
            for (unsigned i = 0; i < view.hidden_info_count; ++i)
                hidden_widgets.hide((uint8_t *)startup_host_ptr(cpu, view.hidden_info[i] + MENU_WIDGET_VISIBLE), 1);
            coop_seed_focus_draw coop_focus;
            coop_focus.hide(cpu, view);
            PVZ2_AUDIT_FRAME_STAGE("native drawing");
            const int drew = startup_launch_native(cpu, call, NATIVE_DRAW_FRAME, 0, 0, 0,
                                                   startup.frame_telemetry ? &timing : nullptr);
            coop_focus.restore(cpu);
            startup.menu_hidden_title_quest = 0;
            hidden_widgets.restore();
            if (draw_flag) *draw_flag = previous_draw_flag;
            if (!drew) break;
#ifdef PVZ2_GUEST_AUDIO
            PVZ2_AUDIT_FRAME_STAGE("tutorial audio submission");
            if (draw_flag && !startup_sl_submit_tutorial_audio(cpu)) {
                result.fault = 1;
                break;
            }
#endif
            ++result.frames_drawn;
            if (!video || !video->present) break;
            const unsigned long long capture_at = startup_timing_now();
            PVZ2_AUDIT_FRAME_STAGE("post-draw UI capture");
            if (video->menu_present) {
                view = {};
                if (startup.input.menu_pad.device || startup.input.menu_mouse.active || startup.menu_announcements ||
                    startup.map_events_owner || game_controller_prompts(startup.input))
                    startup_capture_main_menu(cpu, &view, menu_capture_pass::after_draw);
                view.keyboard_prompts = startup.input.keyboard_prompts;
                if (startup.keyboard == GAME_KEYBOARD_HIDDEN)
                    view.reconnect_player = startup.input.coop.primary_missing ? 1u :
                                            startup.input.coop.secondary_missing ? 2u : 0u;
                if (startup.routed_menu_pad.mouse_mode) {
                    view.corner_focus = false;
                    view.focus.corners = {};
                    view.zen.show_cursor = false;
                    view.gameplay.show_cursor = false;
                }
                const uint64_t selected = startup_menu_frame_selection(view);
                const bool pause_visible = view.modal && (view.focus.group == GAME_MENU_FOCUS_PAUSE ||
                    std::string_view(view.screen ? view.screen : "") == "pause-confirmation" ||
                    menu_find_child(cpu, view.manager, DIALOG_PAUSE_TYPE, -1));
                startup_present_inline_text(view, selected, pause_visible);
                video->menu_present(video->context, &view, selected, startup.menu_activity);
            }
            const unsigned target_fps = startup.target_fps;
            timing.input_us = queued_at - timing.started_us;
            timing.queue_us = draw_at - queued_at;
            timing.draw_us = capture_at - draw_at;
            timing.capture_us = startup_timing_now() - capture_at;
            timing.obb_bytes_read = result.obb_bytes_read;
            timing.obb_read_us = startup.obb_read_us;
            timing.decompress_us = startup.decompress_us;
            LeaveCriticalSection(&startup.execution);
            PVZ2_AUDIT_FRAME_STAGE("present and pacing");
            const int next = video->present(video->context, result.frames_drawn, target_fps, &timing);
            EnterCriticalSection(&startup.execution);
            if (startup.worker_fault) {
                result.fault = 1;
                break;
            }
            if (next > 0 && !main_menu_visible && startup_main_menu_visible(cpu, 0)) {
                main_menu_visible = 1;
                if (video->progress) video->progress(video->context, "main menu", result.obb_bytes_read);
            }
            if (next < 0) result.fault = 4;
            if (next <= 0) break;
        }
    }
    if (main_menu_visible && !result.fault) result.launch_step = "main menu";
    for (size_t n = STARTUP_NATIVE_COUNT; n < GUEST_NATIVE_COUNT; ++n)
        result.launch_natives_registered += startup.native_pc[n] != 0;

    for (size_t n = 0; n < HOOK_SITES_COUNT; ++n) {
        const unsigned long long replacement =
            *(const unsigned long long *)startup_host_ptr(cpu, kHookSlots[n]);
        if (replacement && startup_has_code(replacement)) ++result.hooks_installed;
        else if (!result.first_uninstalled_hook) result.first_uninstalled_hook = kHookSites[n];
    }
    result.ok = !result.entry && !result.fault && result.hooks_installed == HOOK_SITES_COUNT;
    startup_stop_workers();
    startup_set_menu_navigation(false);
    gameplay_reset_board();
    startup_set_gameplay_hooks(false);
    startup_set_button_focus_drawing(false);
    startup_set_map_inline_drawing(false);
    startup_set_narration_inline_drawing(false);
    startup_set_tutorial_localization(false);
    startup_set_tutorial_advice_drawing(cpu, false);
    startup_set_menu_drawing(false);
    startup_set_map_picker_drawing(false);
#ifdef PVZ2_GUEST_AUDIO
    startup_sl_shutdown();
#endif
    cpu_ptr(cpu, SNX_CPU_THREAD, NULL);
    for (unsigned i = 0; i < startup.pthread_key_count; ++i)
        TlsFree(startup.pthread_keys[i].index);
    if (startup.c_locale) _free_locale(startup.c_locale);
    if (startup.winsock_ready) {
        for (size_t i = 0; i < sizeof startup.sockets / sizeof *startup.sockets; ++i)
            if (startup.sockets[i] != INVALID_SOCKET) closesocket(startup.sockets[i]);
        WSACleanup();
    }
    for (size_t i = 0; i < sizeof startup.storage_files / sizeof *startup.storage_files; ++i)
        if (startup.storage_files[i]) CloseHandle(startup.storage_files[i]);
    for (startup_file_stream *stream = startup.file_streams; stream; stream = stream->next)
        fclose(stream->file);
    for (startup_directory *dir = startup.directories; dir; dir = dir->next)
        if (dir->search != INVALID_HANDLE_VALUE) FindClose(dir->search);
#if defined(PVZ2_GUEST_ZLIB) && defined(PVZ2_GUEST_ZSTD)
    for (startup_zlib_stream *stream = startup.zlib_streams; stream; stream = stream->next)
        startup_zstd_close(stream);
#endif
#ifdef PVZ2_GUEST_ZLIB
    for (startup_gzip_file *file = startup.gzip_files; file; file = file->next) gzclose(file->file);
#endif
    HeapDestroy(startup.heap);
    memset(&startup, 0, sizeof startup);
    return result;
}

#endif /* SNX_GUEST_CTORS_BEFORE_JNI */
#endif /* GUEST_STARTUP_H */
