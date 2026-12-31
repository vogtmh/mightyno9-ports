/* Vita kernel, ctrl, audio, power and io on SDL2; the window, GL context and Vita path resolution. */
#include "port_internal.h"
#include "psp2_shim.h"
#include "port_input.h"
#include "fs_compat.h"

#include <SDL.h>
#if defined(MN9_DESKTOP_GAME) && defined(__linux__) && defined(SDL_VIDEO_DRIVER_X11)
#include <SDL_syswm.h>
#include <X11/extensions/Xrandr.h>
#define MN9_DESKTOP_XRANDR 1
#endif
#include <errno.h>
#include <math.h>
#if !defined(MN9_PORTABLE_DESKTOP)
#include <pthread.h>
#endif
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#if defined(__ANDROID__)
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <jni.h>
#include <unistd.h>
#include "frame_pacer.h"
/* Bionic only declares it for _BSD_SOURCE builds; stdio.h is already in through mn9_port.h. */
FILE *funopen(const void *cookie, int (*read_fn)(void *, char *, int), int (*write_fn)(void *, const char *, int),
              fpos_t (*seek_fn)(void *, fpos_t, int), int (*close_fn)(void *));
#endif

#undef fopen
#if !defined(_WIN32) || !defined(MN9_PORTABLE_DESKTOP)
#define mn9_fs_open fopen
#endif

#define OBJECTS_MAX 256

#ifdef MN9_PORTABLE_DESKTOP
static int g_portable_user_ready;
#endif

/* ---- logging ---- */
void port_log(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
#if defined(__ANDROID__)
    __android_log_vprint(ANDROID_LOG_INFO, "mn9", fmt, args);
#else
#ifdef MN9_PORTABLE_DESKTOP
    if (g_portable_user_ready) {
        const int error = errno;
        FILE *log = mn9_fopen("ux0:data/mn9vita/log.txt", "a");
        if (log) {
            va_list copy;
            va_copy(copy, args);
            vfprintf(log, fmt, copy);
            va_end(copy);
            fputc('\n', log);
            fclose(log);
        }
        errno = error;
    }
#endif
    vfprintf(stderr, fmt, args);
    fputc('\n', stderr);
#endif
    va_end(args);
}

/* ---- paths ---- */
static char g_user_dir[512];

#ifdef MN9_PORTABLE_DESKTOP
static char *g_executable_dir;

int port_startup_error(const char *operation, const char *detail) {
    char message[1024];
    snprintf(message, sizeof(message), "%s\n\n%s", operation, detail);
    port_log("%s", message);
    const char *background = getenv("MN9_BACKGROUND");
    if (!background || !*background || !strcmp(background, "0"))
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Mighty No. 9", message, NULL);
    return -1;
}

int port_portable_init(void) {
    g_executable_dir = SDL_GetBasePath();
    if (!g_executable_dir) return port_startup_error("Cannot locate the executable directory.", SDL_GetError());

    const int n = snprintf(g_user_dir, sizeof(g_user_dir), "%suser", g_executable_dir);
    /* Leave room for the slash and the longest save and diagnostics suffixes. */
    if (n < 0 || n >= (int)sizeof(g_user_dir) - 96)
        return port_startup_error("The portable directory path is too long.", g_executable_dir);
    if (mn9_fs_mkdir(g_user_dir, 0777) != 0) {
        int mode;
        if (errno != EEXIST || mn9_fs_mode(g_user_dir, &mode) != 0 || !S_ISDIR(mode))
            return port_startup_error("Cannot create a user/ directory beside the executable.", g_user_dir);
    }
    g_user_dir[n] = '/';
    g_user_dir[n + 1] = '\0';
    FILE *log = mn9_fopen("ux0:data/mn9vita/log.txt", "a");
    if (!log || fclose(log) != 0)
        return port_startup_error("The portable user/ directory must be writable.", g_user_dir);
    g_portable_user_ready = 1;

    FILE *level = mn9_fopen("app0:data/tutorial.bin", "rb");
    const int level_readable = level && fgetc(level) != EOF;
    if (level) fclose(level);
    if (!level_readable)
        return port_startup_error("Cannot read data/tutorial.bin.", "Place the exported data/ directory beside the executable.");
    return 0;
}
#endif

#ifdef MN9_MACOS_BUNDLE
static char *g_pref_path, *g_bundle_resources;
static pthread_once_t g_pref_path_once = PTHREAD_ONCE_INIT;
static pthread_once_t g_bundle_resources_once = PTHREAD_ONCE_INIT;

static void pref_path_init(void) {
    g_pref_path = SDL_GetPrefPath(NULL, "Mighty No. 9");
    if (!g_pref_path) {
        port_log("Cannot locate Mighty No. 9's Application Support directory: %s", SDL_GetError());
        exit(EXIT_FAILURE);
    }
}

static void bundle_resources_init(void) {
    /* In a macOS .app, SDL returns Contents/Resources/ (including the trailing slash). */
    g_bundle_resources = SDL_GetBasePath();
}
#endif

const char *mn9_user_dir(void) {
#ifdef MN9_PORTABLE_DESKTOP
    return g_user_dir;
#else
    if (g_user_dir[0]) return g_user_dir;
#ifndef __ANDROID__
    const char *override = getenv("MN9_USER_DIR");
    if (override && override[0]) {
        snprintf(g_user_dir,sizeof(g_user_dir),"%s/",override);
        mkdir(g_user_dir,0777);
        return g_user_dir;
    }
#endif
#if defined(__ANDROID__)
    const char *base = SDL_AndroidGetExternalStoragePath();
    if (!base) base = SDL_AndroidGetInternalStoragePath();
    snprintf(g_user_dir, sizeof(g_user_dir), "%s/", base ? base : ".");
#elif defined(MN9_MACOS_BUNDLE)
    pthread_once(&g_pref_path_once, pref_path_init);
    return g_pref_path;
#elif defined(MN9_USER_DIR)
    snprintf(g_user_dir, sizeof(g_user_dir), "%s/", MN9_USER_DIR);
#else
    snprintf(g_user_dir, sizeof(g_user_dir), "./user/");
#endif
    mn9_fs_mkdir(g_user_dir, 0777);
    return g_user_dir;
#endif
}

static const char USER_PREFIX[] = "ux0:data/mn9vita";
static const char APP_PREFIX[] = "app0:data/";

/* A Vita user path ("ux0:data/mn9vita[/rest]") on this system, or NULL. */
static const char *user_path(const char *path, char *out, size_t size) {
    const size_t n = sizeof(USER_PREFIX) - 1;
    if (strncmp(path, USER_PREFIX, n) || (path[n] && path[n] != '/')) return NULL;
    snprintf(out, size, "%s%s", mn9_user_dir(), path[n] ? path + n + 1 : "");
    return out;
}

#if defined(__ANDROID__)
static AAssetManager *asset_manager(void) {
    static AAssetManager *manager;
    static jobject global;
    if (manager) return manager;
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (!env || !activity) return NULL;
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID get_assets = (*env)->GetMethodID(env, cls, "getAssets", "()Landroid/content/res/AssetManager;");
    jobject assets = (*env)->CallObjectMethod(env, activity, get_assets);
    global = (*env)->NewGlobalRef(env, assets);
    manager = AAssetManager_fromJava(env, global);
    (*env)->DeleteLocalRef(env, assets);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return manager;
}

static int asset_read(void *cookie, char *buffer, int size) { return AAsset_read((AAsset *)cookie, buffer, (size_t)size); }
static fpos_t asset_seek(void *cookie, fpos_t offset, int whence) {
    return (fpos_t)AAsset_seek64((AAsset *)cookie, (off64_t)offset, whence);
}
static int asset_close(void *cookie) {
    AAsset_close((AAsset *)cookie);
    return 0;
}

/* Bundled data lives in the APK's assets/data/. */
static FILE *asset_open(const char *name) {
    AAssetManager *manager = asset_manager();
    if (!manager) {
        errno = EIO;
        return NULL;
    }
    AAsset *asset = AAssetManager_open(manager, name, AASSET_MODE_RANDOM);
    if (!asset) {
        errno = ENOENT;
        return NULL;
    }
    FILE *f = funopen(asset, asset_read, NULL, asset_seek, asset_close);
    if (!f) {
        AAsset_close(asset);
        return NULL;
    }
    setvbuf(f, NULL, _IOFBF, 1 << 16);
    return f;
}
#endif

FILE *mn9_fopen(const char *path, const char *mode) {
    char resolved[1024];
    if (user_path(path, resolved, sizeof(resolved))) return mn9_fs_open(resolved, mode);
    if (!strncmp(path, APP_PREFIX, sizeof(APP_PREFIX) - 1)) {
        if (strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+')) return NULL;
#if defined(__ANDROID__)
        return asset_open(path + 5);
#elif defined(MN9_MACOS_BUNDLE) || defined(MN9_PORTABLE_DESKTOP)
#ifdef MN9_MACOS_BUNDLE
        pthread_once(&g_bundle_resources_once, bundle_resources_init);
        const char *base = g_bundle_resources;
#else
        const char *base = g_executable_dir;
#endif
        if (!base) {
            errno = EIO;
            return NULL;
        }
        if (snprintf(resolved, sizeof(resolved), "%sdata/%s", base,
                     path + sizeof(APP_PREFIX) - 1) >= (int)sizeof(resolved)) {
            errno = ENAMETOOLONG;
            return NULL;
        }
        return mn9_fs_open(resolved, mode);
#elif defined(MN9_ASSET_DIR)
        const char *assets = getenv("MN9_ASSET_DIR");
        if (!assets || !assets[0]) assets = MN9_ASSET_DIR;
        snprintf(resolved, sizeof(resolved), "%s/%s", assets, path + sizeof(APP_PREFIX) - 1);
        FILE *f = fopen(resolved, mode);
#ifdef MN9_SOURCE_DIR
        if (!f && !strcmp(path, "app0:data/ui/controls.png")) f = fopen(MN9_SOURCE_DIR "/vita-ui/controls.png", mode);
        if (!f && !strcmp(path, "app0:data/ui/controller-outline-menu.png"))
            f = fopen(MN9_SOURCE_DIR "/vita-ui/controller-outline-menu.png", mode);
        if (!f && !strcmp(path, "app0:data/ui/startup-anniversary.png"))
            f = fopen(MN9_SOURCE_DIR "/vita-ui/anniversary/D1-blade-dash-2048.png", mode);
        if (!f && !strcmp(path, "app0:data/ui/engine-intro.mpg"))
            f = fopen(MN9_SOURCE_DIR "/vita-ui/engine-intro/engine-intro.mpg", mode);
        if (!f && !strcmp(path, "app0:data/ui/engine-intro-hq.mpg"))
            f = fopen(MN9_SOURCE_DIR "/vita-ui/engine-intro/engine-intro-hq.mpg", mode);
#endif
        return f;
#else
        return NULL;
#endif
    }
    return mn9_fs_open(path, mode);
}

int sceIoMkdir(const char *path, SceMode mode) {
    char resolved[1024];
    const char *p = user_path(path, resolved, sizeof(resolved));
    if (!p) return -1;
    return mn9_fs_mkdir(p, mode) == 0 || errno == EEXIST ? 0 : -1;
}

/* ---- autopilot ---- */
enum { STEP_HOLD, STEP_SHOT, STEP_QUIT, STEP_KEY, STEP_TAP };
typedef struct {
    int kind;
    unsigned from, to, buttons;
    int key;
    float x,y;
} Step;
static Step g_steps[128];
static int g_step_count, g_steps_loaded;
static unsigned g_frame;

static void autopilot_load(void) {
    g_steps_loaded = 1;
    char path[1024], line[128], word[16], button[16];
    snprintf(path, sizeof(path), "%sautopilot.txt", mn9_user_dir());
    FILE *f = mn9_fs_open(path, "r");
    if (!f) return;
    static const struct { const char *name; unsigned bit; } names[] = {
        {"cross", SCE_CTRL_CROSS}, {"circle", SCE_CTRL_CIRCLE}, {"square", SCE_CTRL_SQUARE},
        {"triangle", SCE_CTRL_TRIANGLE}, {"l", SCE_CTRL_LTRIGGER}, {"r", SCE_CTRL_RTRIGGER}, {"start", SCE_CTRL_START},
        {"select", SCE_CTRL_SELECT}, {"up", SCE_CTRL_UP}, {"down", SCE_CTRL_DOWN}, {"left", SCE_CTRL_LEFT},
        {"right", SCE_CTRL_RIGHT}};
    while (fgets(line, sizeof(line), f) && g_step_count < 128) {
        Step s = {0};
        if (sscanf(line,"tap %u %f %f",&s.from,&s.x,&s.y) == 3) {
            s.kind = STEP_TAP;
        } else if (sscanf(line,"key %u %u %d",&s.from,&s.to,&s.key) == 3 && s.key > 0 && s.key < 512) {
            s.kind = STEP_KEY;
        } else if (sscanf(line, "%15s %u %u %15s", word, &s.from, &s.to, button) == 4 && !strcmp(word, "hold")) {
            s.kind = STEP_HOLD;
            for (unsigned i = 0; i < sizeof(names) / sizeof(*names); i++)
                if (!strcmp(button, names[i].name)) s.buttons = names[i].bit;
        } else if (sscanf(line, "%15s %u", word, &s.from) == 2 && (!strcmp(word, "shot") || !strcmp(word, "quit"))) {
            s.kind = !strcmp(word, "shot") ? STEP_SHOT : STEP_QUIT;
        } else {
            continue;
        }
        g_steps[g_step_count++] = s;
    }
    fclose(f);
    port_log("autopilot: %d steps", g_step_count);
}

unsigned port_autopilot_buttons(void) {
    if (!g_steps_loaded) autopilot_load();
    unsigned buttons = 0;
    for (int i = 0; i < g_step_count; i++)
        if (g_steps[i].kind == STEP_HOLD && g_frame >= g_steps[i].from && g_frame <= g_steps[i].to)
            buttons |= g_steps[i].buttons;
    return buttons;
}

int port_autopilot_active(void) {
    if (!g_steps_loaded) autopilot_load();
    return g_step_count > 0;
}

int port_autopilot_shot(unsigned *frame) {
    if (!g_steps_loaded) autopilot_load();
    *frame = g_frame;
    for (int i = 0; i < g_step_count; i++)
        if (g_steps[i].kind == STEP_SHOT && g_steps[i].from == g_frame) return 1;
    return 0;
}

void port_frame_done(void) {
    for (int i = 0; i < g_step_count; i++)
        if (g_steps[i].kind == STEP_QUIT && g_steps[i].from == g_frame) exit(0);
    g_frame++;
}

/* ---- window and GL ---- */
static SDL_Window *g_window;
static SDL_GLContext g_context;
static SDL_threadID g_gl_thread;
static SDL_GameController *g_pads[4];
static InputPointerGesture g_pointer;
static SDL_FingerID g_finger;
static int g_finger_active, g_face_swap, g_cancel_edge;
static TouchPad g_touch;
static TouchSample g_touch_sample;

const TouchPad *port_input_touch(void) { return &g_touch; }
void port_input_screen(uint64_t screen, float version_width, int menu) {
    static uint64_t previous;
    g_touch.version_width = version_width;
    touch_pad_menu(&g_touch,menu);
    if (screen != previous) {
        touch_pad_cancel(&g_touch);
        g_touch_sample = (TouchSample){0};
        previous = screen;
    }
}
static void touch_device_update(void) {
#ifdef __ANDROID__
    int available = 0;
    for (int i = 0; i < 4; i++) available |= g_pads[i] && SDL_GameControllerGetAttached(g_pads[i]);
    int active = !available;
    if (active != g_touch.active) {
        touch_pad_active(&g_touch,active);
        g_touch_sample = (TouchSample){0};
        input_pointer_event(&g_pointer,0,0,0,IB_POINTER_CANCEL);
    }
#endif
}
static void touch_reset(void) {
    g_touch = (TouchPad){.active=g_touch.active,.menu=g_touch.menu,.version_width=g_touch.version_width};
    g_touch_sample = (TouchSample){0};
}

void port_input_swap(int swap) { g_face_swap = !!swap; }
const char *port_input_key_name(int code) { return SDL_GetScancodeName((SDL_Scancode)code); }
InputPointer port_input_pointer(void) {
    static unsigned tap_frame = (unsigned)-1;
    InputPointer p = input_pointer_take(&g_pointer);
    if (g_touch.active) return touch_menu_pointer(&g_touch,p,g_finger_active > 0);
    for (int i = 0; i < g_step_count; i++) if (g_steps[i].kind == STEP_TAP && g_steps[i].from == g_frame)
        if (tap_frame != g_frame) {
            tap_frame = g_frame;
            p = (InputPointer){.x=g_steps[i].x,.y=g_steps[i].y,.pressed=1,.moved=1,.valid=1};
        }
    return p;
}
static void pointer_event(float x, float y, int event) {
    int w, h; SDL_GetWindowSize(g_window,&w,&h);
    float px = 0, py = 0;
    int rw, rh;
    port_render_size(&rw, &rh);
    int valid = port_pointer_position(x,y,w,h,rw,rh,&px,&py);
    input_pointer_event(&g_pointer,px,py,valid,event);
}

static SDL_JoystickID pad_id(SDL_GameController *pad) {
    return SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
}

static SDL_GameController *g_active_rumble_pad;
#ifdef MN9_PORTABLE_DESKTOP
static SDL_mutex *g_rumble_lock;
static void lock_rumble(void) { if (g_rumble_lock) SDL_LockMutex(g_rumble_lock); }
static void unlock_rumble(void) { if (g_rumble_lock) SDL_UnlockMutex(g_rumble_lock); }
#else
static pthread_mutex_t g_rumble_lock = PTHREAD_MUTEX_INITIALIZER;
static void lock_rumble(void) { pthread_mutex_lock(&g_rumble_lock); }
static void unlock_rumble(void) { pthread_mutex_unlock(&g_rumble_lock); }
#endif
static SDL_GameController *g_rumbling_pad;

static SDL_JoystickID meaningful_pad_input(const SDL_Event *e) {
    if (e->type == SDL_CONTROLLERBUTTONDOWN) return e->cbutton.which;
    if (e->type == SDL_CONTROLLERAXISMOTION &&
        (e->caxis.axis <= SDL_CONTROLLER_AXIS_RIGHTY ? abs(e->caxis.value) > 8000 : e->caxis.value > 16000))
        return e->caxis.which;
    return -1;
}

#ifdef __ANDROID__
static int g_rumble_uses_android, g_rumble_foreground;

/* SDL's Android key/axis/hat callbacks push controller events synchronously.
   Observe only the thread dispatching the current Android InputEvent, not the SDL queue. */
static _Thread_local int g_input_dispatch_depth;
static _Thread_local SDL_JoystickID g_dispatch_pad;

static int SDLCALL watch_controller_input(void *unused, SDL_Event *e) {
    (void)unused;
    if (g_input_dispatch_depth == 1) {
        SDL_JoystickID id = meaningful_pad_input(e);
        if (e->type == SDL_CONTROLLERDEVICEREMOVED || (id >= 0 && g_dispatch_pad >= 0 && g_dispatch_pad != id))
            g_dispatch_pad = -2;  /* Ambiguous, including events synthesized during hotplug. */
        else if (id >= 0 && g_dispatch_pad == -1) g_dispatch_pad = id;
    }
    return 1;
}

JNIEXPORT jint JNICALL Java_org_mn9port_mightyno9_MightyNo9Activity_observeControllerInput(
        JNIEnv *env, jobject activity, jboolean begin) {
    (void)env;
    (void)activity;
    if (begin) {
        g_dispatch_pad = g_input_dispatch_depth++ == 0 ? -1 : -2;
        return -1;
    }
    return --g_input_dispatch_depth == 0 ? g_dispatch_pad : -1;
}

static int android_controller_rumble(SDL_JoystickID id, unsigned strength, unsigned duration_ms) {
    JNIEnv *env = SDL_AndroidGetJNIEnv();
    if (!env) return 0;
    jobject activity = SDL_AndroidGetActivity();
    if (!activity) return 0;
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID method = cls ? (*env)->GetMethodID(env, cls, "controllerRumble", "(IIJ)Z") : NULL;
    jboolean played = method ? (*env)->CallBooleanMethod(env, activity, method, (jint)id,
                                      (jint)(strength ? 1 + strength * 254 / 65535 : 0), (jlong)duration_ms) : JNI_FALSE;
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        played = JNI_FALSE;
    }
    if (cls) (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return played == JNI_TRUE;
}
#endif

static void stop_rumble_locked(void) {
    if (!g_rumbling_pad) return;
#ifdef __ANDROID__
    if (g_rumble_uses_android) android_controller_rumble(-1, 0, 0);
    else
#endif
        SDL_GameControllerRumble(g_rumbling_pad, 0, 0, 0);
    g_rumbling_pad = NULL;
}

static void stop_rumble_on_exit(void) {
    lock_rumble();
#ifdef __ANDROID__
    g_rumble_foreground = 0;
#endif
    stop_rumble_locked();
    unlock_rumble();
}

#ifdef __ANDROID__
JNIEXPORT void JNICALL Java_org_mn9port_mightyno9_MightyNo9Activity_setRumbleForeground(
        JNIEnv *env, jobject activity, jboolean foreground) {
    (void)env;
    (void)activity;
    /* Run before SDL pauses its event pump. */
    lock_rumble();
    g_rumble_foreground = foreground;
    if (!foreground) stop_rumble_locked();
    unlock_rumble();
}
#endif

void port_rumble_stop(void) {
    lock_rumble();
    stop_rumble_locked();
    unlock_rumble();
}

static SDL_GameController *rumble_target(void) {
    if (g_active_rumble_pad && SDL_GameControllerGetAttached(g_active_rumble_pad)) return g_active_rumble_pad;
    SDL_GameController *only = NULL;
    for (int i = 0; i < 4; i++) if (g_pads[i] && SDL_GameControllerGetAttached(g_pads[i])) {
        if (only) return NULL;
        only = g_pads[i];
    }
    return only;
}

static int rumble_has_focus(void) {
#ifdef __ANDROID__
    return g_rumble_foreground;
#else
    return g_window && (SDL_GetWindowFlags(g_window) & SDL_WINDOW_INPUT_FOCUS);
#endif
}

void port_rumble_play(unsigned low, unsigned high, unsigned duration_ms) {
    if (!duration_ms || !(low || high)) {
        port_rumble_stop();
        return;
    }
    low = SDL_min(low, 65535u);
    high = SDL_min(high, 65535u);
    lock_rumble();
    SDL_GameController *pad = rumble_has_focus() ? rumble_target() : NULL;
    stop_rumble_locked();
    if (pad) {
        int played = SDL_GameControllerRumble(pad, (Uint16)low, (Uint16)high, duration_ms) == 0;
#ifdef __ANDROID__
        g_rumble_uses_android = !played && android_controller_rumble(pad_id(pad), SDL_max(low, high), duration_ms);
        played |= g_rumble_uses_android;
#endif
        if (played) g_rumbling_pad = pad;
    }
    unlock_rumble();
}

static void select_rumble_pad(SDL_JoystickID id) {
    if (id < 0) return;
    for (int i = 0; i < 4; i++) if (g_pads[i] && pad_id(g_pads[i]) == id && SDL_GameControllerGetAttached(g_pads[i])) {
        g_active_rumble_pad = g_pads[i];
        lock_rumble();
        if (g_rumbling_pad != g_active_rumble_pad) stop_rumble_locked();
        unlock_rumble();
        return;
    }
}

static void remove_rumble_pad(SDL_GameController *pad) {
    if (g_active_rumble_pad == pad) g_active_rumble_pad = NULL;
    lock_rumble();
    if (g_rumbling_pad == pad) stop_rumble_locked();
    unlock_rumble();
}

static void open_pad(int index) {
    if (!SDL_IsGameController(index)) return;
    SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(index);
    if (id < 0) return;
    for (int k = 0; k < 4; k++) if (g_pads[k] && pad_id(g_pads[k]) == id) return;
    for (int k = 0; k < 4; k++)
        if (!g_pads[k]) {
            g_pads[k] = SDL_GameControllerOpen(index);
            if (g_pads[k]) port_log("controller: %s", SDL_GameControllerName(g_pads[k]));
            return;
        }
}

#ifdef MN9_DESKTOP_GAME
static int g_desktop_resolution = PORT_DESKTOP_DEFAULT_RESOLUTION;
static int g_desktop_start_fullscreen = PORT_DESKTOP_DEFAULT_FULLSCREEN;
static PortRenderSize g_desktop_limit, g_desktop_gl_limit;
static int g_desktop_display_dirty;
static Uint32 g_desktop_display_checked;

void port_desktop_configure(int resolution, int fullscreen) {
    g_desktop_resolution = resolution;
    g_desktop_start_fullscreen = fullscreen;
}

static void desktop_launch_overrides(void) {
#ifdef MN9_MACOS_GAME
    const char *name = "MN9_MACOS_RESOLUTION";
    const char *windowed = getenv("MN9_MACOS_WINDOWED");
    if (windowed && (!strcmp(windowed, "0") || !strcmp(windowed, "1")))
        g_desktop_start_fullscreen = windowed[0] == '0';
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, "0");
#else
    const char *name = "MN9_DESKTOP_RESOLUTION";
    const char *fullscreen = getenv("MN9_DESKTOP_FULLSCREEN");
    if (fullscreen && (!strcmp(fullscreen, "0") || !strcmp(fullscreen, "1")))
        g_desktop_start_fullscreen = fullscreen[0] == '1';
#endif
    const char *value = getenv(name);
    if (value && *value && !port_desktop_resolution_parse(value, &g_desktop_resolution))
        port_log("invalid %s '%s'; using the configured render resolution", name, value);
}

#ifdef MN9_DESKTOP_XRANDR
/* SDL2's X11 backend caches modes for existing outputs. Read their current pixel extents,
   including under XWayland, without adding a hard dependency on libXrandr. */
static PortRenderSize desktop_xrandr_size(void) {
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(g_window, &info) || info.subsystem != SDL_SYSWM_X11) return (PortRenderSize){0};
    static int loaded;
    static XRRMonitorInfo *(*monitors)(Display *, Window, Bool, int *);
    static void (*release)(XRRMonitorInfo *);
    if (!loaded) {
        loaded = 1;
        void *lib = SDL_LoadObject("libXrandr.so.2");
        if (lib) {
            Bool (*version)(Display *, int *, int *) = (Bool (*)(Display *, int *, int *))SDL_LoadFunction(lib, "XRRQueryVersion");
            int major = 0, minor = 0;
            if (version && version(info.info.x11.display, &major, &minor) && (major > 1 || (major == 1 && minor >= 5))) {
                monitors = (XRRMonitorInfo *(*)(Display *, Window, Bool, int *))SDL_LoadFunction(lib, "XRRGetMonitors");
                release = (void (*)(XRRMonitorInfo *))SDL_LoadFunction(lib, "XRRFreeMonitors");
            }
            if (!monitors || !release) SDL_UnloadObject(lib);
        }
    }
    if (!monitors || !release) return (PortRenderSize){0};
    SDL_Rect window;
    SDL_GetWindowPosition(g_window, &window.x, &window.y);
    SDL_GetWindowSize(g_window, &window.w, &window.h);
    Display *display = info.info.x11.display;
    int count = 0;
    XRRMonitorInfo *list = monitors(display, DefaultRootWindow(display), True, &count);
    PortRenderSize size = {0};
    int64_t largest = 0;
    for (int i = 0; list && i < count; ++i) {
        const SDL_Rect monitor = {list[i].x, list[i].y, list[i].width, list[i].height};
        SDL_Rect overlap;
        if (SDL_IntersectRect(&window, &monitor, &overlap)) {
            const int64_t area = (int64_t)overlap.w * overlap.h;
            if (area > largest) {
                largest = area;
                size = (PortRenderSize){monitor.w, monitor.h};
            }
        }
    }
    if (list) release(list);
    return size;
}
#endif

static PortRenderSize desktop_display_limit(void) {
    int display = SDL_GetWindowDisplayIndex(g_window);
    if (display < 0) display = 0;
    SDL_DisplayMode mode;
    if (SDL_GetDesktopDisplayMode(display, &mode) != 0) return (PortRenderSize){0};
    PortRenderSize pixels = {mode.w, mode.h};
#ifdef MN9_MACOS_GAME
    /* Cocoa's display bounds are in points. Use the backing scale, not the drawable size itself. */
    SDL_Rect bounds;
    if (SDL_GetDisplayBounds(display, &bounds) == 0) pixels = (PortRenderSize){bounds.w, bounds.h};
    int dw, dh, ww, wh;
    SDL_GetWindowSize(g_window, &ww, &wh);
    SDL_GL_GetDrawableSize(g_window, &dw, &dh);
    if (ww > 0 && wh > 0 && dw > 0 && dh > 0) {
        pixels.w = (int)lround((double)pixels.w * dw / ww);
        pixels.h = (int)lround((double)pixels.h * dh / wh);
    } else if (g_desktop_limit.w) {
        return (PortRenderSize){0}; /* Don't replace a known pixel limit with points while minimized. */
    }
#elif defined(MN9_DESKTOP_XRANDR)
    const PortRenderSize live = desktop_xrandr_size();
    if (live.w > 0 && live.h > 0) pixels = live;
#endif
    return port_desktop_resolution_size((PortRenderSize){SDL_min(pixels.w, g_desktop_gl_limit.w),
                                                        SDL_min(pixels.h, g_desktop_gl_limit.h)}, 0);
}

PortRenderSize port_desktop_initial_scene(void) {
    GLint renderbuffer = 0, texture = 0, viewport[2] = {0};
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &renderbuffer);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &texture);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, viewport);
    const int storage = SDL_min(renderbuffer, texture);
    g_desktop_gl_limit = (PortRenderSize){SDL_min(storage, viewport[0]), SDL_min(storage, viewport[1])};
    g_desktop_limit = desktop_display_limit();
    g_desktop_display_checked = SDL_GetTicks();
    port_log("desktop render limit: %dx%d", g_desktop_limit.w, g_desktop_limit.h);
    return port_desktop_resolution_size(g_desktop_limit, g_desktop_resolution);
}

int port_desktop_resolution(void) { return g_desktop_resolution; }
int port_desktop_fullscreen(void) { return !!(SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN); }

void port_desktop_display_limit(int *w, int *h) {
    *w = g_desktop_limit.w;
    *h = g_desktop_limit.h;
}

static int desktop_apply_size(PortRenderSize size) {
    int w, h;
    port_render_size(&w, &h);
    if (w == size.w && h == size.h) return 0;
    if (port_desktop_resize_scene(size.w, size.h) != 0) {
        port_log("cannot change render resolution to %dx%d; keeping %dx%d", size.w, size.h, w, h);
        return -1;
    }
    port_log("render resolution: %dx%d", size.w, size.h);
    return 0;
}

int port_desktop_set_resolution(int resolution) {
    if (!port_desktop_resolution_valid(resolution) ||
        desktop_apply_size(port_desktop_resolution_size(g_desktop_limit, resolution)) != 0) return -1;
    g_desktop_resolution = resolution;
    return 0;
}

static Uint32 desktop_mode_flag(int fullscreen) { return fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0; }

int port_desktop_set_fullscreen(int fullscreen) {
    const int previous = port_desktop_fullscreen();
    if (fullscreen == previous) return 0;
    if (SDL_SetWindowFullscreen(g_window, desktop_mode_flag(fullscreen)) != 0) {
        port_log("cannot change display mode: %s", SDL_GetError());
        if (port_desktop_fullscreen() != previous && SDL_SetWindowFullscreen(g_window, desktop_mode_flag(previous)) != 0)
            port_log("cannot restore display mode: %s", SDL_GetError());
        return -1;
    }
    g_desktop_display_dirty = 1;
    port_log("display mode: %s", fullscreen ? "fullscreen" : "windowed");
    return 0;
}

int port_desktop_update_display(void) {
    const Uint32 now = SDL_GetTicks();
    if (!g_desktop_display_dirty && now - g_desktop_display_checked < 500) return 0;
    g_desktop_display_checked = now;
    g_desktop_display_dirty = 0;
    const PortRenderSize limit = desktop_display_limit();
    if (!limit.w || !limit.h || (g_desktop_limit.w == limit.w && g_desktop_limit.h == limit.h)) return 0;
    g_desktop_limit = limit;
    port_log("desktop render limit: %dx%d", limit.w, limit.h);
    const PortRenderSize target = port_desktop_resolution_size(limit, g_desktop_resolution);
    if (desktop_apply_size(target) != 0) {
        int w, h;
        port_render_size(&w, &h);
        if (w > limit.w || h > limit.h) {
            for (int i = PORT_DESKTOP_PRESET_COUNT - 1; i >= 0; --i) {
                const int preset = PORT_DESKTOP_PRESETS[i].height;
                if (preset < target.h && desktop_apply_size(port_desktop_resolution_size(limit, preset)) == 0) break;
            }
        }
    }
    return 1;
}
#endif

int port_platform_init(void) {
    const int background = getenv("MN9_BACKGROUND") && strcmp(getenv("MN9_BACKGROUND"), "0");
#ifdef MN9_DESKTOP_GAME
    desktop_launch_overrides();
    if (background) g_desktop_start_fullscreen = 0;
#ifdef _WIN32
    /* Without DPI awareness, SDL reports scaled desktop coordinates as the render limit. */
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
#endif
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    if (background) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");  /* never takes focus */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
#ifdef MN9_PORTABLE_DESKTOP
        return port_startup_error("Cannot initialize SDL2.", SDL_GetError());
#else
        port_log("SDL_Init: %s", SDL_GetError());
        return -1;
#endif
    }
#ifdef MN9_PORTABLE_DESKTOP
    g_rumble_lock = SDL_CreateMutex();
    if (!g_rumble_lock) return port_startup_error("Cannot create an SDL mutex.", SDL_GetError());
#endif
#if MN9_GLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN;
    const int w = 0, h = 0;
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#ifdef MN9_PORTABLE_DESKTOP
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, MN9_DESKTOP_GL_MAJOR);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, MN9_DESKTOP_GL_MINOR);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#endif
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                   (background ? SDL_WINDOW_HIDDEN : 0);  /* captures read the scene FBO */
#ifdef MN9_DESKTOP_GAME
    /* Give fullscreen a reasonable windowed size to restore, independent of the scene FBO. */
    SDL_Rect bounds;
    int units = 80; /* 1280x720 if usable bounds are unavailable. */
    if (SDL_GetDisplayUsableBounds(0, &bounds) == 0) {
        const int fit = SDL_min(bounds.w / 16, bounds.h / 9) * 9 / 10;
        if (fit > 0) units = SDL_min(units, fit);
    }
    const int w = 16 * units, h = 9 * units;
#else
    const int w = 1440, h = 816;
#endif
#endif
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    g_window = SDL_CreateWindow("Mighty No. 9", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
    if (!g_window || !(g_context = SDL_GL_CreateContext(g_window)) || SDL_GL_MakeCurrent(g_window, g_context) != 0) {
#ifdef MN9_PORTABLE_DESKTOP
        return port_startup_error("Cannot create the required OpenGL core context (3.3 or newer).", SDL_GetError());
#else
        port_log("window / GL context: %s", SDL_GetError());
        return -1;
#endif
    }
#ifdef MN9_PORTABLE_DESKTOP
    if (port_gl_load() != 0) return port_startup_error("Cannot use the OpenGL driver.", SDL_GetError());
#endif
#ifdef MN9_DESKTOP_GAME
    if (g_desktop_start_fullscreen) port_desktop_set_fullscreen(1);
#endif
    SDL_GL_SetSwapInterval(background ? 0 : 1);  /* a hidden window's vsync is throttled */
    SDL_DisableScreenSaver();
    g_gl_thread = SDL_ThreadID();
#ifdef __ANDROID__
    SDL_AddEventWatch(watch_controller_input, NULL);
#endif
    atexit(stop_rumble_on_exit);
    for (int i = 0; i < SDL_NumJoysticks(); i++) open_pad(i);
    return 0;
}

int port_on_gl_thread(void) { return g_context && SDL_ThreadID() == g_gl_thread; }

/* ---- loading screens: the spinner thread draws through a second context sharing the GL thread's objects ---- */
static SDL_GLContext g_loading_context;
static SDL_threadID g_loading_thread;
static SDL_atomic_t g_loading;
static unsigned g_loading_frames;
static Uint32 g_loading_started;

int port_loading_begin(void) {
    /* Needs EGL's surfaceless contexts; the desktop twin keeps the still frame. */
    if (!MN9_GLES || !port_on_gl_thread()) return 0;
    if (!g_loading_context) {
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1);
        g_loading_context = SDL_GL_CreateContext(g_window);
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
        SDL_GL_MakeCurrent(g_window, g_context);
        if (!g_loading_context) port_log("loading context: %s", SDL_GetError());
    }
    if (!g_loading_context) return 0;
    /* Objects created so far must be complete before the other context samples them. */
    glFinish();
#if defined(__ANDROID__)
    /* SDL's Android backend releases the context for a NULL window, so go surfaceless through EGL itself. */
    const EGLDisplay display = eglGetCurrentDisplay();
    if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, eglGetCurrentContext())) {
        port_log("loading screen: no surfaceless context (EGL 0x%x)", eglGetError());
        return 0;
    }
#endif
    g_loading_frames = 0;
    g_loading_started = SDL_GetTicks();
    SDL_AtomicSet(&g_loading, 1);
    return 1;
}

void port_loading_end(void) {
    if (!SDL_AtomicGet(&g_loading)) return;
    SDL_AtomicSet(&g_loading, 0);
    /* SDL still believes the window is bound here; release first so it binds the current surface again. */
    SDL_GL_MakeCurrent(NULL, NULL);
    SDL_GL_MakeCurrent(g_window, g_context);
    port_log("loading screen: %u frames in %.2f s", g_loading_frames, (SDL_GetTicks() - g_loading_started) / 1000.0f);
}

int port_loading_claim(void) {
    if (!SDL_AtomicGet(&g_loading) || port_on_gl_thread()) return 0;
    if (g_loading_thread == SDL_ThreadID()) return 1;
    if (g_loading_thread || SDL_GL_MakeCurrent(g_window, g_loading_context) != 0) return 0;
    g_loading_thread = SDL_ThreadID();
    SDL_GL_SetSwapInterval(1);
    return 1;
}

void port_loading_swap(void) {
    /* Swaps return at once while Android has taken the surface away; keep the thread from spinning. */
    static Uint32 last;
    SDL_GL_SwapWindow(g_window);
    g_loading_frames++;
    const Uint32 now = SDL_GetTicks();
    if (now - last < 8) SDL_Delay(16);
    last = SDL_GetTicks();
}

static void loading_thread_exit(void) {
    if (!g_loading_thread || g_loading_thread != SDL_ThreadID()) return;
    SDL_GL_MakeCurrent(g_window, NULL);
    g_loading_thread = 0;
}

void port_drawable_size(int *w, int *h) { SDL_GL_GetDrawableSize(g_window, w, h); }

#ifdef __ANDROID__
static int g_fps_limit;
static uint64_t g_frame_deadline;

unsigned port_supported_fps_limits(const int *limits, int count) {
    JNIEnv *env = SDL_AndroidGetJNIEnv();
    if (!env) {
        port_log("cannot query display refresh rates: missing JNI environment");
        return 0;
    }
    jobject activity = SDL_AndroidGetActivity();
    jint result = 0;
    if (activity) {
        jclass cls = (*env)->GetObjectClass(env, activity);
        jmethodID query = cls ? (*env)->GetMethodID(env, cls, "supportedGameFrameRates", "([I)I") : NULL;
        jintArray caps = query ? (*env)->NewIntArray(env, count) : NULL;
        if (caps) {
            (*env)->SetIntArrayRegion(env, caps, 0, count, limits);
            if (!(*env)->ExceptionCheck(env)) result = (*env)->CallIntMethod(env, activity, query, caps);
            (*env)->DeleteLocalRef(env, caps);
        }
        if (cls) (*env)->DeleteLocalRef(env, cls);
        (*env)->DeleteLocalRef(env, activity);
    }
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionDescribe(env);
        (*env)->ExceptionClear(env);
        result = 0;
    }
    if (!result) port_log("cannot query display refresh rates; keeping 60 FPS and Uncapped");
    return (unsigned)result;
}

void port_set_fps_limit(int fps) {
    g_fps_limit = fps;
    g_frame_deadline = 0;
    JNIEnv *env = SDL_AndroidGetJNIEnv();
    if (!env) {
        port_log("cannot request a display mode: missing JNI environment");
        return;
    }
    jobject activity = SDL_AndroidGetActivity();
    if (!activity) {
        port_log("cannot request a display mode: missing Android activity");
        return;
    }
    jclass cls = (*env)->GetObjectClass(env, activity);
    if (cls) {
        jmethodID set_rate = (*env)->GetMethodID(env, cls, "setGameFrameRate", "(I)V");
        if (set_rate) (*env)->CallVoidMethod(env, activity, set_rate, (jint)fps);
        (*env)->DeleteLocalRef(env, cls);
    }
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionDescribe(env);
        (*env)->ExceptionClear(env);
        port_log("display mode request failed for frame rate limit %d", fps);
    }
    (*env)->DeleteLocalRef(env, activity);
}
#endif

void port_platform_swap(int vsync) {
    static int interval = 1;
    if (interval != vsync) SDL_GL_SetSwapInterval(interval = vsync);
#ifdef __ANDROID__
    const uint64_t wait = frame_pacer_wait(&g_frame_deadline, sceKernelGetProcessTimeWide(), g_fps_limit);
    if (wait) {
        struct timespec delay = {0, (long)(wait * 1000)};
        int result;
        do result = nanosleep(&delay, &delay);
        while (result < 0 && errno == EINTR);
        if (result < 0) port_log("frame limiter sleep failed: %s", strerror(errno));
    }
#endif
    SDL_GL_SwapWindow(g_window);
}

void port_pump_events(void) {
    touch_device_update();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        select_rumble_pad(meaningful_pad_input(&e));
        switch (e.type) {
        case SDL_QUIT:
        case SDL_APP_TERMINATING: exit(0);
        case SDL_KEYDOWN:
            if (!e.key.repeat && (e.key.keysym.scancode == SDL_SCANCODE_ESCAPE ||
                e.key.keysym.scancode == SDL_SCANCODE_AC_BACK || e.key.keysym.scancode == SDL_SCANCODE_BACKSPACE ||
                e.key.keysym.scancode == SDL_SCANCODE_RETURN))
                g_cancel_edge = 1;
            break;
        case SDL_CONTROLLERBUTTONDOWN:
            if (e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK || e.cbutton.button == SDL_CONTROLLER_BUTTON_START)
                g_cancel_edge = 1;
            break;
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
        case SDL_FINGERUP: {
            int w,h; SDL_GetWindowSize(g_window,&w,&h);
            float x = 0, y = 0;
            int rw, rh;
            port_render_size(&rw, &rh);
            int valid = port_pointer_position(e.tfinger.x*w,e.tfinger.y*h,w,h,rw,rh,&x,&y);
            int event = e.type == SDL_FINGERDOWN ? IB_POINTER_BEGIN :
                        e.type == SDL_FINGERUP ? IB_POINTER_END : IB_POINTER_MOVE;
            if (!touch_pad_event(&g_touch,e.tfinger.touchId,e.tfinger.fingerId,x,y,valid,event))
                port_log("touch controls: too many simultaneous contacts");
            if (e.type == SDL_FINGERDOWN) {
                if (!g_finger_active) {
                    g_finger = e.tfinger.fingerId;
                    pointer_event(e.tfinger.x*w,e.tfinger.y*h,IB_POINTER_BEGIN);
                } else input_pointer_event(&g_pointer,0,0,0,IB_POINTER_CANCEL);
                g_finger_active++;
            } else if (g_finger_active) {
                if (e.type == SDL_FINGERUP) {
                    if (--g_finger_active == 0) pointer_event(e.tfinger.x*w,e.tfinger.y*h,IB_POINTER_END);
                } else if (e.tfinger.fingerId == g_finger)
                    pointer_event(e.tfinger.x*w,e.tfinger.y*h,IB_POINTER_MOVE);
            }
            break;
        }
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
            if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT && !g_finger_active)
                pointer_event(e.button.x,e.button.y,e.type == SDL_MOUSEBUTTONDOWN ? IB_POINTER_BEGIN : IB_POINTER_END);
            break;
        case SDL_MOUSEMOTION:
            if (e.motion.which != SDL_TOUCH_MOUSEID && !g_finger_active)
                pointer_event(e.motion.x,e.motion.y,IB_POINTER_MOVE);
            break;
#ifdef MN9_DESKTOP_GAME
        case SDL_DISPLAYEVENT:
            g_desktop_display_dirty = 1;
            break;
#endif
        case SDL_WINDOWEVENT:
#ifdef MN9_DESKTOP_GAME
            if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED)
                g_desktop_display_dirty = 1;
#endif
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) port_rumble_stop();
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                g_pointer = (InputPointerGesture){0}; g_finger_active = 0;
                touch_reset();
            }
            break;
        case SDL_APP_WILLENTERBACKGROUND:
            port_rumble_stop();
            g_pointer = (InputPointerGesture){0}; g_finger_active = 0;
            touch_reset();
            break;
        case SDL_CONTROLLERDEVICEADDED:
            open_pad(e.cdevice.which);
            touch_device_update();
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            for (int k = 0; k < 4; k++)
                if (g_pads[k] && pad_id(g_pads[k]) == e.cdevice.which) {
                    remove_rumble_pad(g_pads[k]);
                    SDL_GameControllerClose(g_pads[k]);
                    g_pads[k] = NULL;
                }
            touch_device_update();
            break;
        default: break;
        }
    }
}

/* ---- ctrl ---- */
int sceCtrlSetSamplingMode(int mode) {
    (void)mode;
    return 0;
}

static unsigned char stick(int value) {
    const int v = value / 256 + 128;
    return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
}

void port_input_raw(InputRaw *raw) {
    memset(raw,0,sizeof(*raw));
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    memcpy(raw->keys,keys,sizeof(raw->keys));
    raw->cancel = g_cancel_edge; g_cancel_edge = 0;
    for (int i = 0; i < g_step_count; i++)
        if (g_steps[i].kind == STEP_KEY && g_frame >= g_steps[i].from && g_frame <= g_steps[i].to)
            raw->keys[g_steps[i].key] = 1;
    static const unsigned vita_bits[10] = {SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,
        SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE,SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER};
    unsigned scripted = port_autopilot_buttons();
    for (int i = 0; i < 10; i++) if (scripted & vita_bits[i]) raw->pad |= 1u<<i;
    static const SDL_GameControllerButton buttons[IB_PAD_COUNT] = {
        SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
        SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
        SDL_CONTROLLER_BUTTON_INVALID, SDL_CONTROLLER_BUTTON_INVALID,
        SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK};
    for (int p = 0; p < 4; p++) if (g_pads[p]) {
        SDL_GameController *c = g_pads[p];
        for (int i = 0; i < IB_PAD_COUNT; i++)
            if (buttons[i] != SDL_CONTROLLER_BUTTON_INVALID && SDL_GameControllerGetButton(c,buttons[i])) raw->pad |= 1u<<i;
        if (SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>16000) raw->pad |= 1u<<IB_PAD_LT;
        if (SDL_GameControllerGetAxis(c,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>16000) raw->pad |= 1u<<IB_PAD_RT;
        for (int i = 0; i < 4; i++) {
            float v = SDL_GameControllerGetAxis(c,(SDL_GameControllerAxis)i)/32768.f;
            if (fabsf(v)>fabsf(raw->axes[i])) raw->axes[i]=v;
        }
    }
    raw->pad |= g_touch_sample.buttons & ((1u << IB_PAD_COUNT)-1);
    if (g_touch.active) { raw->axes[0] = g_touch_sample.x; raw->axes[1] = g_touch_sample.y; }
}

/* Face buttons by position: Cross = south (A), Circle = east (B), Square = west (X), Triangle = north (Y). */
int sceCtrlPeekBufferPositive(int port, SceCtrlData *pad, int count) {
    (void)port, (void)count;
    if (port_on_gl_thread()) port_pump_events();
    g_touch_sample = touch_pad_take(&g_touch);
    memset(pad, 0, sizeof(*pad));
    pad->timeStamp = sceKernelGetProcessTimeWide();
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
    static const struct { SDL_GameControllerButton button; unsigned bit; } map[] = {
        {SDL_CONTROLLER_BUTTON_A, SCE_CTRL_CROSS}, {SDL_CONTROLLER_BUTTON_B, SCE_CTRL_CIRCLE},
        {SDL_CONTROLLER_BUTTON_X, SCE_CTRL_SQUARE}, {SDL_CONTROLLER_BUTTON_Y, SCE_CTRL_TRIANGLE},
        {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SCE_CTRL_LTRIGGER}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SCE_CTRL_RTRIGGER},
        {SDL_CONTROLLER_BUTTON_START, SCE_CTRL_START}, {SDL_CONTROLLER_BUTTON_BACK, SCE_CTRL_SELECT},
        {SDL_CONTROLLER_BUTTON_DPAD_UP, SCE_CTRL_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, SCE_CTRL_DOWN},
        {SDL_CONTROLLER_BUTTON_DPAD_LEFT, SCE_CTRL_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SCE_CTRL_RIGHT}};
    for (int k = 0; k < 4; k++) {
        SDL_GameController *c = g_pads[k];
        if (!c) continue;
        for (unsigned i = 0; i < sizeof(map) / sizeof(*map); i++)
            if (SDL_GameControllerGetButton(c, map[i].button)) {
                unsigned bit = map[i].bit;
                if (g_face_swap) {
                    if (bit == SCE_CTRL_CROSS) bit = SCE_CTRL_CIRCLE;
                    else if (bit == SCE_CTRL_CIRCLE) bit = SCE_CTRL_CROSS;
                    else if (bit == SCE_CTRL_SQUARE) bit = SCE_CTRL_TRIANGLE;
                    else if (bit == SCE_CTRL_TRIANGLE) bit = SCE_CTRL_SQUARE;
                }
                pad->buttons |= bit;
            }
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000) pad->buttons |= SCE_CTRL_LTRIGGER;
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000) pad->buttons |= SCE_CTRL_RTRIGGER;
        const int lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
        const int ly = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
        const int rx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX);
        const int ry = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTY);
        if (abs(lx) > 8000 || abs(ly) > 8000) pad->lx = stick(lx), pad->ly = stick(ly);
        if (abs(rx) > 8000 || abs(ry) > 8000) pad->rx = stick(rx), pad->ry = stick(ry);
    }
    /* Keyboard for desktop testing (and Android keyboards). */
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    static const struct { SDL_Scancode key; unsigned bit; } keymap[] = {
        {SDL_SCANCODE_Z, SCE_CTRL_CROSS}, {SDL_SCANCODE_X, SCE_CTRL_CIRCLE}, {SDL_SCANCODE_C, SCE_CTRL_SQUARE},
        {SDL_SCANCODE_V, SCE_CTRL_TRIANGLE}, {SDL_SCANCODE_A, SCE_CTRL_LTRIGGER}, {SDL_SCANCODE_S, SCE_CTRL_RTRIGGER},
        {SDL_SCANCODE_RETURN, SCE_CTRL_START}, {SDL_SCANCODE_BACKSPACE, SCE_CTRL_SELECT},
        {SDL_SCANCODE_UP, SCE_CTRL_UP}, {SDL_SCANCODE_DOWN, SCE_CTRL_DOWN}, {SDL_SCANCODE_LEFT, SCE_CTRL_LEFT},
        {SDL_SCANCODE_RIGHT, SCE_CTRL_RIGHT}, {SDL_SCANCODE_AC_BACK, SCE_CTRL_CIRCLE},
        {SDL_SCANCODE_ESCAPE, SCE_CTRL_START}};
    for (unsigned i = 0; i < sizeof(keymap) / sizeof(*keymap); i++)
        if (keys[keymap[i].key]) pad->buttons |= keymap[i].bit;
    pad->buttons |= port_autopilot_buttons();
    static const unsigned touch_bits[TOUCH_BUTTONS] = {SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,
        SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE,SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,
        0,0,0,0,SCE_CTRL_SELECT,SCE_CTRL_START};
    uint32_t touch_buttons = g_touch_sample.buttons;
    for (int i = 0; i < TOUCH_BUTTONS; i++) if (touch_buttons & (1u<<i)) pad->buttons |= touch_bits[i];
    if (g_touch.active) {
        pad->lx = stick((int)(g_touch_sample.x*32767));
        pad->ly = stick((int)(g_touch_sample.y*32767));
    }
    return 1;
}

/* ---- kernel objects ---- */
enum { OBJ_FREE, OBJ_BLOCK, OBJ_THREAD, OBJ_SEMA, OBJ_MUTEX };
typedef struct {
    int kind;
    void *base;
    size_t size;
    SDL_Thread *thread;
    SceKernelThreadEntry entry;
    void *args;
    SceSize args_size;
    SDL_sem *sema;
    SDL_mutex *mutex;
} Object;
static Object g_objects[OBJECTS_MAX];
static SDL_SpinLock g_objects_lock;

static SceUID object_new(int kind) {
    SDL_AtomicLock(&g_objects_lock);
    SceUID uid = -1;
    for (int i = 0; i < OBJECTS_MAX && uid < 0; i++)
        if (g_objects[i].kind == OBJ_FREE) {
            memset(&g_objects[i], 0, sizeof(Object));
            g_objects[i].kind = kind;
            uid = i + 1;
        }
    SDL_AtomicUnlock(&g_objects_lock);
    return uid;
}

static Object *object(SceUID uid, int kind) {
    return uid > 0 && uid <= OBJECTS_MAX && g_objects[uid - 1].kind == kind ? &g_objects[uid - 1] : NULL;
}

SceUID sceKernelAllocMemBlock(const char *name, SceKernelMemBlockType type, SceSize size, void *opt) {
    (void)name, (void)type, (void)opt;
    void *base = calloc(1, size);
    if (!base) return -1;
    const SceUID uid = object_new(OBJ_BLOCK);
    if (uid < 0) {
        free(base);
        return -1;
    }
    g_objects[uid - 1].base = base;
    g_objects[uid - 1].size = size;
    return uid;
}

int sceKernelGetMemBlockBase(SceUID uid, void **base) {
    Object *o = object(uid, OBJ_BLOCK);
    if (!o) return -1;
    *base = o->base;
    return 0;
}

int sceKernelFreeMemBlock(SceUID uid) {
    Object *o = object(uid, OBJ_BLOCK);
    if (!o) return -1;
    free(o->base);
    o->kind = OBJ_FREE;
    return 0;
}

int sceKernelGetFreeMemorySize(SceKernelFreeMemorySizeInfo *info) {
    info->size_user = info->size_cdram = info->size_phycont = 0;
#if defined(__linux__)
    FILE *f = fopen("/proc/meminfo", "r");
    if (f) {
        char line[128];
        unsigned long kb;
        while (fgets(line, sizeof(line), f))
            if (sscanf(line, "MemAvailable: %lu kB", &kb) == 1)
                info->size_user = (SceSize)(kb > 4000000ul ? 4000000ul * 1024ul : kb * 1024ul);
        fclose(f);
    }
#endif
    return 0;
}

#if defined(__ANDROID__)
void port_android_ram(size_t *resident, size_t *total) {
    *resident = *total = 0;
    const long page = sysconf(_SC_PAGESIZE), pages = sysconf(_SC_PHYS_PAGES);
    if (page > 0 && pages > 0 && (size_t)pages <= SIZE_MAX / (size_t)page) {
        FILE *statm = fopen("/proc/self/statm", "r");
        if (statm) {
            unsigned long mapped_pages, resident_pages;
            const int fields = fscanf(statm, "%lu %lu", &mapped_pages, &resident_pages);
            fclose(statm);
            if (fields == 2 && resident_pages > 0 && resident_pages <= SIZE_MAX / (size_t)page) {
                *resident = (size_t)resident_pages * (size_t)page;
                *total = (size_t)pages * (size_t)page;
                return;
            }
        }
    }
    static int warned;
    if (!warned) {
        port_log("Android RAM sample unavailable (sysconf or /proc/self/statm)");
        warned = 1;
    }
}
#endif

uint64_t sceKernelGetProcessTimeWide(void) {
    static Uint64 start, frequency;
    if (!frequency) {
        frequency = SDL_GetPerformanceFrequency();
        start = SDL_GetPerformanceCounter();
    }
    const Uint64 ticks = SDL_GetPerformanceCounter() - start;
    return (uint64_t)(ticks / frequency * 1000000u + ticks % frequency * 1000000u / frequency);
}

static int thread_trampoline(void *data) {
    Object *o = data;
    const int result = o->entry(o->args_size, o->args);
    loading_thread_exit();
    return result;
}

SceUID sceKernelCreateThread(const char *name, SceKernelThreadEntry entry, int priority, SceSize stack, SceUInt attr,
                             int cpu_mask, const void *opt) {
    (void)name, (void)priority, (void)stack, (void)attr, (void)cpu_mask, (void)opt;
    const SceUID uid = object_new(OBJ_THREAD);
    if (uid > 0) g_objects[uid - 1].entry = entry;
    return uid;
}

int sceKernelStartThread(SceUID uid, SceSize args, void *argp) {
    Object *o = object(uid, OBJ_THREAD);
    if (!o || o->thread) return -1;
    if (args && argp) {
        o->args = malloc(args);
        if (!o->args) return -1;
        memcpy(o->args, argp, args);
    }
    o->args_size = args;
    o->thread = SDL_CreateThread(thread_trampoline, "mn9", o);
    return o->thread ? 0 : -1;
}

int sceKernelWaitThreadEnd(SceUID uid, int *status, SceUInt *timeout) {
    (void)timeout;
    Object *o = object(uid, OBJ_THREAD);
    if (!o || !o->thread) return -1;
    int result = 0;
    SDL_WaitThread(o->thread, &result);
    o->thread = NULL;
    if (status) *status = result;
    return 0;
}

int sceKernelDeleteThread(SceUID uid) {
    Object *o = object(uid, OBJ_THREAD);
    if (!o) return -1;
    if (o->thread) SDL_DetachThread(o->thread);
    free(o->args);
    o->kind = OBJ_FREE;
    return 0;
}

SceUID sceKernelGetThreadId(void) { return (SceUID)(SDL_ThreadID() & 0x7FFFFFFF); }
int sceKernelGetThreadCpuAffinityMask(SceUID thread) {
    (void)thread;
    return 0;
}

SceUID sceKernelCreateSema(const char *name, SceUInt attr, int init, int max, void *opt) {
    (void)name, (void)attr, (void)max, (void)opt;
    const SceUID uid = object_new(OBJ_SEMA);
    if (uid > 0 && !(g_objects[uid - 1].sema = SDL_CreateSemaphore((Uint32)init))) {
        g_objects[uid - 1].kind = OBJ_FREE;
        return -1;
    }
    return uid;
}

int sceKernelWaitSema(SceUID uid, int count, SceUInt *timeout) {
    (void)timeout;
    Object *o = object(uid, OBJ_SEMA);
    if (!o) return -1;
    for (int k = 0; k < count; k++) SDL_SemWait(o->sema);
    return 0;
}

int sceKernelSignalSema(SceUID uid, int count) {
    Object *o = object(uid, OBJ_SEMA);
    if (!o) return -1;
    for (int k = 0; k < count; k++) SDL_SemPost(o->sema);
    return 0;
}

SceUID sceKernelCreateMutex(const char *name, SceUInt attr, int init, void *opt) {
    (void)name, (void)attr, (void)init, (void)opt;
    const SceUID uid = object_new(OBJ_MUTEX);
    if (uid > 0 && !(g_objects[uid - 1].mutex = SDL_CreateMutex())) {
        g_objects[uid - 1].kind = OBJ_FREE;
        return -1;
    }
    return uid;
}

int sceKernelLockMutex(SceUID uid, int count, SceUInt *timeout) {
    (void)count, (void)timeout;
    Object *o = object(uid, OBJ_MUTEX);
    return o ? SDL_LockMutex(o->mutex) : -1;
}

int sceKernelUnlockMutex(SceUID uid, int count) {
    (void)count;
    Object *o = object(uid, OBJ_MUTEX);
    return o ? SDL_UnlockMutex(o->mutex) : -1;
}

int sceKernelPowerTick(int type) {
    (void)type;
    return 0;
}

int sceKernelExitProcess(int status) { exit(status); }

/* ---- power ---- */
int scePowerSetArmClockFrequency(int mhz) { return (void)mhz, 0; }
int scePowerSetBusClockFrequency(int mhz) { return (void)mhz, 0; }
int scePowerSetGpuClockFrequency(int mhz) { return (void)mhz, 0; }
int scePowerSetGpuXbarClockFrequency(int mhz) { return (void)mhz, 0; }

/* ---- audio ---- */
static SDL_AudioDeviceID g_audio;
static unsigned g_audio_bytes;

int sceAudioOutOpenPort(int type, int len, int freq, int mode) {
    (void)type;
    SDL_AudioSpec want = {0}, have;
    want.freq = freq;
    want.format = AUDIO_S16SYS;
    want.channels = mode == SCE_AUDIO_OUT_MODE_STEREO ? 2 : 1;
    want.samples = (Uint16)len;
    g_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_audio) {
        port_log("audio: %s", SDL_GetError());
        return -1;
    }
    g_audio_bytes = (unsigned)len * want.channels * 2;
    SDL_PauseAudioDevice(g_audio, 0);
    return 1;
}

int sceAudioOutSetVolume(int port, int flags, int *vol) {
    (void)port, (void)flags, (void)vol;
    return 0;
}

/* Blocks while two grains are still queued, like the Vita's double-buffered output. */
int sceAudioOutOutput(int port, const void *buf) {
    (void)port;
    if (!g_audio) return -1;
    while (SDL_GetQueuedAudioSize(g_audio) > 2 * g_audio_bytes)
        /* SDL pauses the device while Android has the app in the background. */
        SDL_Delay(SDL_GetAudioDeviceStatus(g_audio) == SDL_AUDIO_PAUSED ? 50 : 1);
    return SDL_QueueAudio(g_audio, buf, g_audio_bytes);
}
