#include <jni.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>
#include <dlfcn.h>

#define LOG_TAG "BadgeNative"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOG_PATH "/sdcard/Download/dualbadge_log.txt"

static void dlog(const char *fmt, ...) {
    char buf[1200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    LOGI("%s", buf);
    int fd = open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd >= 0) {
        time_t now = time(NULL);
        struct tm tmv;
        localtime_r(&now, &tmv);
        char line[1300];
        int n = snprintf(line, sizeof(line), "[%02d:%02d:%02d] %s\n",
                         tmv.tm_hour, tmv.tm_min, tmv.tm_sec, buf);
        if (n > 0) write(fd, line, (size_t)n);
        close(fd);
    }
}

/* --- LSPosed native module API (struct layout matches both hookFunc/hook_func) --- */
typedef int (*HookFunType)(void *func, void *replace, void **backup);
typedef int (*UnhookFunType)(void *func);
typedef void (*NativeOnModuleLoaded)(const char *name, void *handle);
typedef struct {
    uint32_t version;
    HookFunType hookFunc;
    UnhookFunType unhookFunc;
} NativeAPIEntries;
typedef NativeOnModuleLoaded (*NativeInit)(const NativeAPIEntries *entries);

static HookFunType g_hook = NULL;

/* valid 192x192 fully transparent RGBA PNG, 223 bytes */
static const unsigned char TRANSPARENT_PNG[] = {
0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0x00,0x00,0x00,0x0d,0x49,0x48,0x44,0x52,
0x00,0x00,0x00,0xc0,0x00,0x00,0x00,0xc0,0x08,0x06,0x00,0x00,0x00,0x52,0xdc,0x6c,
0x07,0x00,0x00,0x00,0xa6,0x49,0x44,0x41,0x54,0x78,0xda,0xed,0xc1,0x31,0x01,0x00,
0x00,0x00,0xc2,0xa0,0xf5,0x4f,0x6d,0x09,0x4f,0xa0,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x3e,0x06,0x40,0xde,0x00,0x01,0x16,
0xb4,0x81,0xac,0x00,0x00,0x00,0x00,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82
};
static const size_t PNG_LEN = sizeof(TRANSPARENT_PNG);

typedef struct { AAsset *asset; off_t read_pos; } Track;
#define MAX_TRACK 512
static Track g_track[MAX_TRACK];
static int g_track_count = 0;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static int is_badge_name(const char *name) {
    if (!name) return 0;
    if (strstr(name, "xspace") || strstr(name, "XSpace")) return 1;
    if (strstr(name, "badge") || strstr(name, "Badge")) return 1;
    if (strstr(name, "dual") || strstr(name, "Dual") || strstr(name, "clone") || strstr(name, "Clone")) return 1;
    return 0;
}

static void track(AAsset *a) {
    if (!a) return;
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < g_track_count; i++) {
        if (g_track[i].asset == a) { g_track[i].read_pos = 0; pthread_mutex_unlock(&g_lock); return; }
    }
    if (g_track_count < MAX_TRACK) {
        g_track[g_track_count].asset = a;
        g_track[g_track_count].read_pos = 0;
        g_track_count++;
    }
    pthread_mutex_unlock(&g_lock);
}

static Track *find_track(AAsset *a) {
    if (!a) return NULL;
    pthread_mutex_lock(&g_lock);
    Track *ret = NULL;
    for (int i = 0; i < g_track_count; i++) {
        if (g_track[i].asset == a) { ret = &g_track[i]; break; }
    }
    pthread_mutex_unlock(&g_lock);
    return ret;
}

static void untrack(AAsset *a) {
    if (!a) return;
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < g_track_count; i++) {
        if (g_track[i].asset == a) {
            for (int j = i; j < g_track_count - 1; j++) g_track[j] = g_track[j + 1];
            g_track_count--;
            break;
        }
    }
    pthread_mutex_unlock(&g_lock);
}

static AAsset *(*orig_open)(AAssetManager *, const char *, int) = NULL;
static const void *(*orig_getBuffer)(AAsset *) = NULL;
static off_t (*orig_getLength)(AAsset *) = NULL;
static ssize_t (*orig_read)(AAsset *, void *, size_t) = NULL;
static void (*orig_close)(AAsset *) = NULL;

static AAsset *proxy_open(AAssetManager *mgr, const char *filename, int mode) {
    AAsset *a = orig_open(mgr, filename, mode);
    if (is_badge_name(filename)) {
        dlog("ASSET_OPEN badge: %s -> %p", filename, a);
        if (a) track(a);
    }
    return a;
}
static const void *proxy_getBuffer(AAsset *asset) {
    if (find_track(asset)) { dlog("GETBUFFER -> transparent"); return TRANSPARENT_PNG; }
    return orig_getBuffer(asset);
}
static off_t proxy_getLength(AAsset *asset) {
    if (find_track(asset)) return (off_t)PNG_LEN;
    return orig_getLength(asset);
}
static ssize_t proxy_read(AAsset *asset, void *buf, size_t count) {
    Track *t = find_track(asset);
    if (t) {
        if (t->read_pos >= (off_t)PNG_LEN) return 0;
        size_t remain = PNG_LEN - (size_t)t->read_pos;
        size_t n = count < remain ? count : remain;
        memcpy(buf, TRANSPARENT_PNG + t->read_pos, n);
        t->read_pos += n;
        dlog("READ -> transparent (%zu)", n);
        return (ssize_t)n;
    }
    return orig_read(asset, buf, count);
}
static void proxy_close(AAsset *asset) {
    untrack(asset);
    if (orig_close) orig_close(asset);
}

static int g_installed = 0;

static int do_hook(void *target, void *proxy, void **backup, const char *name) {
    if (!target) { dlog("HOOK %s SKIP: target NULL", name); return -1; }
    int rc = g_hook(target, proxy, backup);
    dlog("HOOK %s rc=%d target=%p backup=%p", name, rc, target, *backup);
    return rc;
}

static void install_hooks(void) {
    if (g_installed) return;
    g_installed = 1;
    dlog("install_hooks begin");

    /* AAssetManager_* / AAsset_* are exported by libandroid.so, already loaded */
    void *h = dlopen("libandroid.so", RTLD_NOW | RTLD_NOLOAD);
    if (!h) h = dlopen("libandroid.so", RTLD_NOW);
    dlog("libandroid handle=%p err=%s", h, dlerror());

    void *p_open = h ? dlsym(h, "AAssetManager_open") : dlsym(RTLD_DEFAULT, "AAssetManager_open");
    void *p_getBuffer = h ? dlsym(h, "AAsset_getBuffer") : dlsym(RTLD_DEFAULT, "AAsset_getBuffer");
    void *p_getLength = h ? dlsym(h, "AAsset_getLength") : dlsym(RTLD_DEFAULT, "AAsset_getLength");
    void *p_read = h ? dlsym(h, "AAsset_read") : dlsym(RTLD_DEFAULT, "AAsset_read");
    void *p_close = h ? dlsym(h, "AAsset_close") : dlsym(RTLD_DEFAULT, "AAsset_close");
    dlog("syms open=%p getBuffer=%p getLength=%p read=%p close=%p",
         p_open, p_getBuffer, p_getLength, p_read, p_close);

    do_hook(p_open,      (void *)proxy_open,      (void **)&orig_open,      "AAssetManager_open");
    do_hook(p_getBuffer, (void *)proxy_getBuffer, (void **)&orig_getBuffer, "AAsset_getBuffer");
    do_hook(p_getLength, (void *)proxy_getLength, (void **)&orig_getLength, "AAsset_getLength");
    do_hook(p_read,      (void *)proxy_read,      (void **)&orig_read,      "AAsset_read");
    do_hook(p_close,     (void *)proxy_close,     (void **)&orig_close,     "AAsset_close");

    dlog("install_hooks done, PNG_LEN=%zu", PNG_LEN);
}

/* mandatory native module entry (plain C -> symbol is already extern "C") */
__attribute__((visibility("default"))) __attribute__((used))
NativeOnModuleLoaded native_init(const NativeAPIEntries *entries) {
    dlog("=== native_init called, version=%u ===", entries ? entries->version : 0);
    if (entries) {
        g_hook = entries->hookFunc;
        dlog("hook_func=%p", (void *)g_hook);
    }
    if (g_hook) install_hooks();
    else dlog("ABORT: no hook_func from LSPosed");
    return NULL; /* no per-library callback needed */
}
