// DYLD_INSERT_LIBRARIES shim for the original MN9Game (x86_64, Rosetta).
// - never grabs/hides the mouse, never raises the window, keeps running unfocused
// - executes commands from /tmp/mn9play/cmd on the game thread (inside SDL_PollEvent):
//   plain lines -> ULocalPlayer::Exec (console commands), "!key <scancode> <keycode> <1|0>" -> SDL key event,
//   "!peek <expr>" -> memory read helpers (see do_peek). Output appended to /tmp/mn9play/out.txt.
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <unistd.h>

typedef struct SDL_Window SDL_Window;
typedef union { uint32_t type; uint8_t pad[56]; } SDL_Event;
extern int SDL_PollEvent(SDL_Event *);
extern int SDL_PushEvent(SDL_Event *);
extern void SDL_SetWindowGrab(SDL_Window *, int);
extern int SDL_ShowCursor(int);
extern void SDL_RaiseWindow(SDL_Window *);
extern SDL_Window *SDL_GetKeyboardFocus(void);
extern SDL_Window *SDL_GetWindowFromID(uint32_t);
extern uint32_t SDL_GetWindowID(SDL_Window *);

#define CMD "/tmp/mn9play/cmd"
#define OUT "/tmp/mn9play/out.txt"

static SDL_Window *g_win;
static SDL_Window *game_window(void) {
    if (!g_win) g_win = SDL_GetWindowFromID(1);
    return g_win;
}

static void my_grab(SDL_Window *w, int on) { (void)on; g_win = w; SDL_SetWindowGrab(w, 0); }
static int my_show_cursor(int t) { return SDL_ShowCursor(t < 0 ? t : 1); }
static void my_raise(SDL_Window *w) { g_win = w; }
static SDL_Window *my_focus(void) { SDL_Window *w = SDL_GetKeyboardFocus(); return w ? w : game_window(); }

// FOutputDevice: vtable [~D1, ~D0, Serialize, Flush, TearDown], then 3 UBOOLs
typedef struct OutDev { void **vt; uint32_t flags[3]; uint8_t pad[64]; } OutDev;
static FILE *g_out;
static void od_nop(OutDev *s) { (void)s; }
static void od_serialize(OutDev *s, const wchar_t *v, int ev) {
    (void)s; (void)ev;
    if (!g_out || !v) return;
    for (; *v; v++) {
        wchar_t c = *v;
        if (c < 0x80) fputc((int)c, g_out);
        else if (c < 0x800) { fputc(0xC0 | (c >> 6), g_out); fputc(0x80 | (c & 63), g_out); }
        else { fputc(0xE0 | (c >> 12), g_out); fputc(0x80 | ((c >> 6) & 63), g_out); fputc(0x80 | (c & 63), g_out); }
    }
    fputc('\n', g_out);
}
static void *g_od_vt[5] = { (void *)od_nop, (void *)od_nop, (void *)od_serialize, (void *)od_nop, (void *)od_nop };

typedef int (*ExecFn)(void *self, const wchar_t *cmd, OutDev *ar);

static void *local_player(void) {
    void **engine = dlsym(RTLD_DEFAULT, "GEngine");
    if (!engine || !*engine) return NULL;
    uint8_t *e = *engine;
    int n = *(int *)(e + 0x6e0);
    void **players = *(void ***)(e + 0x6d8);
    return n > 0 && players ? players[0] : NULL;
}

static void run_exec(const char *line) {
    static ExecFn exec;
    if (!exec) exec = (ExecFn)dlsym(RTLD_DEFAULT, "_ZN12ULocalPlayer4ExecEPKwR13FOutputDevice");
    void *lp = local_player();
    if (!exec || !lp) { fprintf(g_out, "!! no exec/localplayer\n"); return; }
    wchar_t w[1024];
    size_t i = 0;
    for (; line[i] && i < 1023; i++) w[i] = (unsigned char)line[i];
    w[i] = 0;
    OutDev od = { g_od_vt, { 1, 0, 1 }, { 0 } };
    int r = exec(lp, w, &od);
    fprintf(g_out, "<= %d\n", r);
}

static void push_key(int scancode, int keycode, int down) {
    SDL_Window *w = game_window();
    SDL_Event e;
    memset(&e, 0, sizeof e);
    uint8_t *b = (uint8_t *)&e;
    *(uint32_t *)(b + 0) = down ? 0x300 : 0x301;
    *(uint32_t *)(b + 8) = w ? SDL_GetWindowID(w) : 1;
    b[12] = down ? 1 : 0;
    *(int32_t *)(b + 16) = scancode;
    *(int32_t *)(b + 20) = keycode;
    SDL_PushEvent(&e);
}

// "!peek <hex addr|lp> <off> <off> ..." : follow pointers, print 16 qwords/floats at the end
static void do_peek(const char *args) {
    char buf[512];
    snprintf(buf, sizeof buf, "%s", args);
    char *tok = strtok(buf, " ");
    uint8_t *p = NULL;
    if (tok && !strcmp(tok, "lp")) p = local_player();
    else if (tok) p = (uint8_t *)strtoull(tok, NULL, 16);
    char *next;
    while ((next = strtok(NULL, " ")) && p) p = *(uint8_t **)(p + strtol(next, NULL, 16));
    if (!p) { fprintf(g_out, "!! null\n"); return; }
    fprintf(g_out, "@%p\n", (void *)p);
    for (int i = 0; i < 64; i++) {
        uint64_t q = *(uint64_t *)(p + i * 8);
        float f0 = *(float *)(p + i * 8), f1 = *(float *)(p + i * 8 + 4);
        fprintf(g_out, "+%03x %016llx  %g %g\n", i * 8, (unsigned long long)q, f0, f1);
    }
}

// "!setloc <ObjectName> x y z" : AActor::SetLocation on the named object (StaticFindObject, any package)
typedef struct { float x, y, z; } Vec3;
static void do_setloc(const char *args) {
    char name[256];
    Vec3 v;
    if (sscanf(args, "%255s %f %f %f", name, &v.x, &v.y, &v.z) != 4) { fprintf(g_out, "!! usage\n"); return; }
    typedef void *(*FindFn)(void *cls, void *outer, const wchar_t *name, unsigned exact);
    typedef unsigned (*SetLocFn)(void *self, Vec3 v);
    FindFn find = (FindFn)dlsym(RTLD_DEFAULT, "_ZN7UObject16StaticFindObjectEP6UClassPS_PKwj");
    SetLocFn set = (SetLocFn)dlsym(RTLD_DEFAULT, "_ZN6AActor11SetLocationE7FVector");
    wchar_t w[256];
    size_t i = 0;
    for (; name[i] && i < 255; i++) w[i] = (unsigned char)name[i];
    w[i] = 0;
    void *obj = find && set ? find(NULL, (void *)-1, w, 0) : NULL;
    if (!obj) { fprintf(g_out, "!! %s not found\n", name); return; }
    fprintf(g_out, "setloc %p -> %u\n", obj, set(obj, v));
}

// "!trace <ObjectName> <hex offset of Location> <frames>" : per-frame time + float3 to /tmp/mn9play/trace.txt
static uint8_t *g_trace_obj;
static int g_trace_off, g_trace_left;
static FILE *g_trace;
static void trace_frame(void) {
    if (!g_trace_left || !g_trace) return;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    const float *v = (const float *)(g_trace_obj + g_trace_off);
    fprintf(g_trace, "%.4f %.2f %.2f %.2f\n", t.tv_sec + t.tv_nsec * 1e-9, v[0], v[1], v[2]);
    if (--g_trace_left == 0) { fclose(g_trace); g_trace = NULL; }
}
static void do_trace(const char *args) {
    char name[256];
    int frames;
    if (sscanf(args, "%255s %x %d", name, &g_trace_off, &frames) != 3) { fprintf(g_out, "!! usage\n"); return; }
    typedef void *(*FindFn)(void *cls, void *outer, const wchar_t *name, unsigned exact);
    FindFn find = (FindFn)dlsym(RTLD_DEFAULT, "_ZN7UObject16StaticFindObjectEP6UClassPS_PKwj");
    wchar_t w[256];
    size_t i = 0;
    for (; name[i] && i < 255; i++) w[i] = (unsigned char)name[i];
    w[i] = 0;
    g_trace_obj = find ? find(NULL, (void *)-1, w, 0) : NULL;
    if (!g_trace_obj) { fprintf(g_out, "!! %s not found\n", name); return; }
    if (g_trace) fclose(g_trace);
    g_trace = fopen("/tmp/mn9play/trace.txt", "w");
    g_trace_left = frames;
    fprintf(g_out, "trace %p +%x %d\n", (void *)g_trace_obj, g_trace_off, frames);
}

static void poll_commands(void) {
    static struct timespec last;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if ((now.tv_sec - last.tv_sec) * 1000000000L + (now.tv_nsec - last.tv_nsec) < 20000000L) return;
    last = now;
    if (access(CMD, F_OK)) return;
    FILE *f = fopen(CMD, "r");
    if (!f) return;
    char lines[64][512];
    int n = 0;
    while (n < 64 && fgets(lines[n], sizeof lines[n], f)) n++;
    fclose(f);
    unlink(CMD);
    g_out = fopen(OUT, "a");
    if (!g_out) return;
    for (int i = 0; i < n; i++) {
        lines[i][strcspn(lines[i], "\r\n")] = 0;
        if (!lines[i][0]) continue;
        fprintf(g_out, "=> %s\n", lines[i]);
        int sc, kc, d;
        if (sscanf(lines[i], "!key %d %d %d", &sc, &kc, &d) == 3) push_key(sc, kc, d);
        else if (!strncmp(lines[i], "!peek ", 6)) do_peek(lines[i] + 6);
        else if (!strncmp(lines[i], "!setloc ", 8)) do_setloc(lines[i] + 8);
        else if (!strncmp(lines[i], "!trace ", 7)) do_trace(lines[i] + 7);
        else run_exec(lines[i]);
    }
    fprintf(g_out, "## done\n");
    fclose(g_out);
    g_out = NULL;
}

static int my_poll(SDL_Event *e) {
    static int frame_start = 1;
    if (frame_start) trace_frame();
    poll_commands();
    for (;;) {
        int r = SDL_PollEvent(e);
        frame_start = !r;
        if (!r || !e) return r;
        uint8_t *b = (uint8_t *)e;
        // drop window focus-lost / minimized / hidden so the game keeps running in the background
        if (*(uint32_t *)b == 0x200 && (b[12] == 13 || b[12] == 7 || b[12] == 2)) continue;
        return r;
    }
}

#define INTERPOSE(repl, orig) \
    __attribute__((used)) static struct { const void *r, *o; } ip_##repl \
    __attribute__((section("__DATA,__interpose"))) = { (const void *)repl, (const void *)orig }
INTERPOSE(my_grab, SDL_SetWindowGrab);
INTERPOSE(my_show_cursor, SDL_ShowCursor);
INTERPOSE(my_raise, SDL_RaiseWindow);
INTERPOSE(my_focus, SDL_GetKeyboardFocus);
INTERPOSE(my_poll, SDL_PollEvent);
