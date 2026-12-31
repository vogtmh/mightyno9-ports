#ifndef MN9_INPUT_BINDINGS_H
#define MN9_INPUT_BINDINGS_H
/* Header-only, SDL/Vita independent. Keys are USB/SDL scancodes (1..511); pad
   IDs below are physical positions, BEFORE the optional Android face swap.
   Start, Back/Select, Escape and Android Back are deliberately not bindable.
   Menu input must NEVER be derived from input_bindings_evaluate(). */
#include "fs_compat.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

enum { IB_LEFT, IB_RIGHT, IB_UP, IB_DOWN, IB_JUMP, IB_DASH, IB_SHOOT,
       IB_FORM_NEXT, IB_FORM_PREV, IB_FORM_APPLY, IB_SHIFT,
       IB_LOOK_LEFT, IB_LOOK_RIGHT, IB_LOOK_UP, IB_LOOK_DOWN, IB_ACTIONS };
/* controls.txt version 1 had a Heal row (the health stocks, replaced by boost) before Look left. */
#define IB_V1_HEAL_ROW 11
enum { IB_PAD_UP, IB_PAD_DOWN, IB_PAD_LEFT, IB_PAD_RIGHT, IB_PAD_SOUTH,
       IB_PAD_EAST, IB_PAD_WEST, IB_PAD_NORTH, IB_PAD_L, IB_PAD_R,
       IB_PAD_LT, IB_PAD_RT, IB_PAD_L3, IB_PAD_R3, IB_PAD_COUNT };
enum { IB_KEYBOARD, IB_CONTROLLER, IB_VITA };
typedef struct {
    int key[IB_ACTIONS], pad[IB_ACTIONS], vita[IB_ACTIONS]; /* pad IDs + 1; 0 = unbound */
    int android_swap;
} InputBindings;
typedef struct {
    uint8_t keys[512];
    uint32_t pad;
    float axes[4]; /* left X/Y, right X/Y; Y down */
    int cancel; /* reserved Escape/Start/system Back edge supplied by caller */
} InputRaw;
typedef struct { float value[IB_ACTIONS]; uint32_t held, pressed; } InputActions;
typedef struct { uint32_t previous; int blocked; } InputGate;
typedef struct { int active, action, device, armed, pending, code; } InputCapture;

static inline const char *input_action_name(int action) {
    static const char *const names[IB_ACTIONS] = {"Move left", "Move right", "Climb up", "Climb down",
        "Jump", "Dash", "Shoot", "Next form", "Previous form", "Apply form", "Action Shift",
        "Look left", "Look right", "Look up", "Look down"};
    return action >= 0 && action < IB_ACTIONS ? names[action] : "Unbound";
}
static inline const char *input_pad_name(int code, int vita) {
    static const char *const names[IB_PAD_COUNT + 1] = {"--", "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right",
        "A / South", "B / East", "X / West", "Y / North", "LB", "RB", "LT", "RT", "L3", "R3"};
    static const char *const vn[IB_PAD_COUNT + 1] = {"--", "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right",
        "Cross", "Circle", "Square", "Triangle", "L", "R", "--", "--", "--", "--"};
    return code >= 0 && code <= IB_PAD_COUNT ? (vita ? vn[code] : names[code]) : "--";
}
static inline void input_bindings_defaults(InputBindings *b) {
    static const int keys[IB_ACTIONS] = {80,79,82,81,29,27,6,4,20,25,22,13,15,12,14};
    static const int pads[IB_ACTIONS] = {3,4,1,2,5,6,7,9,11,8,10,0,0,0,0};
    memset(b, 0, sizeof(*b));
    memcpy(b->key, keys, sizeof(keys));
    memcpy(b->pad, pads, sizeof(pads));
    memcpy(b->vita, pads, sizeof(pads));
    b->vita[IB_FORM_PREV] = 0;
}
static inline void input_bindings_android_fixed(InputBindings *b) {
    InputBindings defaults;
    input_bindings_defaults(&defaults);
    memcpy(b->key,defaults.key,sizeof(b->key));
    memcpy(b->pad,defaults.pad,sizeof(b->pad));
}
static inline int input_android_swap(int enabled, int virtual_pad) {
    return enabled && !virtual_pad;
}
static inline int *input_binding_column(InputBindings *b, int device) {
    return device == IB_KEYBOARD ? b->key : device == IB_VITA ? b->vita : b->pad;
}
static inline int input_binding_valid(int device, int code) {
    if (device == IB_KEYBOARD) return code >= 0 && code < 512 && code != 41 && code != 40 && code != 42 && code != 270;
    return code >= 0 && code <= (device == IB_VITA ? IB_PAD_R + 1 : IB_PAD_COUNT);
}
/* Returns 1 on success. A duplicate swaps with the selected action's old input;
   swap=0 rejects conflicts without modifying anything. */
static inline int input_bindings_assign(InputBindings *b, int device, int action, int code, int swap) {
    if (device < 0 || device > IB_VITA || action < 0 || action >= IB_ACTIONS || !input_binding_valid(device, code)) return 0;
    int *column = input_binding_column(b, device), conflict = -1;
    for (int i = 0; i < IB_ACTIONS; i++) if (i != action && code && column[i] == code) conflict = i;
    if (conflict >= 0 && !swap) return 0;
    if (conflict >= 0) column[conflict] = column[action];
    column[action] = code;
    return 1;
}
static inline uint32_t input_swap_faces(uint32_t pad, int swap) {
    if (!swap) return pad;
    const uint32_t a = 1u << IB_PAD_SOUTH, b = 1u << IB_PAD_EAST, x = 1u << IB_PAD_WEST, y = 1u << IB_PAD_NORTH;
    return (pad & ~(a|b|x|y)) | ((pad&a)?b:0) | ((pad&b)?a:0) | ((pad&x)?y:0) | ((pad&y)?x:0);
}
/* Logical binding -> physical face after the Android layout toggle. */
static inline int input_effective_pad(int code, int swap) {
    if (swap && code >= IB_PAD_SOUTH+1 && code <= IB_PAD_NORTH+1) return ((code-1)^1)+1;
    return code;
}
static inline int input_raw_busy(const InputRaw *r) {
    if (r->pad) return 1;
    for (int i = 0; i < 512; i++) if (r->keys[i]) return 1;
    for (int i = 0; i < 4; i++) if (r->axes[i] > .3f || r->axes[i] < -.3f) return 1;
    return 0;
}
static inline void input_gate_block(InputGate *g) { g->blocked = 1; g->previous = 0; }
static inline InputActions input_bindings_evaluate(const InputBindings *b, const InputRaw *r, int vita, int swap,
                                                   InputGate *gate) {
    InputActions out = {{0},0,0};
    if (gate->blocked) {
        if (!input_raw_busy(r)) gate->blocked = 0;
        gate->previous = 0;
        return out;
    }
    const int *pads = vita ? b->vita : b->pad;
    const uint32_t pad = input_swap_faces(r->pad, swap);
    for (int i = 0; i < IB_ACTIONS; i++) {
        const int key = b->key[i], code = pads[i];
        out.value[i] = ((!vita && key > 0 && key < 512 && r->keys[key]) ||
                        (code > 0 && code <= IB_PAD_COUNT && (pad & (1u << (code-1))))) ? 1.f : 0.f;
    }
    const int negative[4] = {IB_LEFT, IB_UP, IB_LOOK_LEFT, IB_LOOK_UP};
    const int positive[4] = {IB_RIGHT, IB_DOWN, IB_LOOK_RIGHT, IB_LOOK_DOWN};
    for (int i = 0; i < 4; i++) {
        float v = r->axes[i];
        if (v > -.15f && v < .15f) continue;
        const int a = v < 0 ? negative[i] : positive[i];
        if (v < 0) v = -v;
        if (v > 1) v = 1;
        if (v > out.value[a]) out.value[a] = v;
    }
    for (int i = 0; i < IB_ACTIONS; i++) if (out.value[i] > .5f) out.held |= 1u << i;
    out.pressed = out.held & ~gate->previous;
    gate->previous = out.held;
    return out;
}
/* CalcGachaCount: EAK_MoveUp/Down/Left/Right (13,14,11,12) and EAK_Jump (1).
   Count before combining opposing directions or applying any gameplay input lock. */
static inline int input_gacha_count(uint32_t pressed) {
    return !!(pressed & (1u << IB_UP)) + !!(pressed & (1u << IB_DOWN)) +
           !!(pressed & (1u << IB_LEFT)) + !!(pressed & (1u << IB_RIGHT)) + !!(pressed & (1u << IB_JUMP));
}
static inline void input_capture_begin(InputCapture *c, int action, int device) {
    *c = (InputCapture){.active=1, .action=action, .device=device};
}
/* A conflict is only a proposal: the caller must explicitly approve the swap.
   Both capture and the Vita diagram use this same transaction. */
static inline int input_capture_offer(InputCapture *c, InputBindings *b, int device, int code) {
    c->active = 0; c->device = device; c->code = code; c->pending = 0;
    if (!input_binding_valid(device,code)) return -1;
    if (input_bindings_assign(b,device,c->action,code,0)) return 1;
    c->pending = 1;
    return 2;
}
static inline int input_capture_confirm(InputCapture *c, InputBindings *b, int approve) {
    if (!c->pending) return 0;
    c->pending = 0;
    return approve && input_bindings_assign(b,c->device,c->action,c->code,1) ? 1 : -1;
}
/* 0 waiting, 1 assigned, 2 conflict pending (NOT assigned), -1 cancelled. Neutral-frame arm prevents capturing the
   activation press, including a held mouse/finger (passed separately). */
static inline int input_capture_step(InputCapture *c, InputBindings *b, const InputRaw *r, int pointer_down, int swap) {
    if (!c->active) return 0;
    if (r->cancel) { c->active = 0; return -1; }
    if (!c->armed) { if (!pointer_down && !input_raw_busy(r)) c->armed = 1; return 0; }
    int device = c->device, code = 0;
    if (device != IB_VITA) {
        for (int k = 1; k < 512; k++) if (r->keys[k] && input_binding_valid(IB_KEYBOARD,k)) {
            device = IB_KEYBOARD; code = k; break;
        }
    }
    if (!code) {
        uint32_t pad = input_swap_faces(r->pad, swap);
        for (int k = 0; k < (device == IB_VITA ? IB_PAD_R+1 : IB_PAD_COUNT); k++) if (pad & (1u<<k)) {
            device = device == IB_VITA ? IB_VITA : IB_CONTROLLER; code = k+1; break;
        }
    }
    if (!code) return 0;
    return input_capture_offer(c,b,device,code);
}
/* Atomic replace on POSIX; rotate on Vita/newlib (whose rename cannot replace).
   Load tries .bak if a power loss interrupted the Vita rotation. dir is a prefix
   ending in '/'. A failed load leaves the caller's defaults untouched. */
static inline int input_bindings_read_file(InputBindings *b, const char *path) {
    FILE *f = fopen(path,"r");
    if (!f) return 0;
    InputBindings tmp = {0}; int version = 0, count = 0, ok = 1;
    if (fscanf(f,"MN9-controls %d %d",&version,&tmp.android_swap) != 2 || version < 1 || version > 2 ||
        tmp.android_swap < 0 || tmp.android_swap > 1) ok = 0;
    for (int row = 0; ok && row < IB_ACTIONS + (version == 1); row++) {
        if (version == 1 && row == IB_V1_HEAL_ROW) {
            int heal[3];
            if (fscanf(f,"%d %d %d",&heal[0],&heal[1],&heal[2]) != 3) ok = 0;
            continue;
        }
        const int i = row - (version == 1 && row > IB_V1_HEAL_ROW);
        if (fscanf(f,"%d %d %d",&tmp.key[i],&tmp.pad[i],&tmp.vita[i]) != 3) { ok = 0; break; }
        for (int d = 0; d < 3; d++) {
            int *col = input_binding_column(&tmp,d);
            if (!input_binding_valid(d,col[i])) ok = 0;
            for (int j = 0; j < i; j++) if (col[i] && col[j] == col[i]) ok = 0;
        }
        count++;
    }
    int ch; while ((ch = fgetc(f)) != EOF) if (ch != ' ' && ch != '\n' && ch != '\r' && ch != '\t') ok = 0;
    if (ferror(f)) ok = 0;
    fclose(f);
    if (ok && count == IB_ACTIONS) { *b = tmp; return 1; }
    return 0;
}
static inline int input_bindings_load(InputBindings *b, const char *dir) {
    char path[1024];
    if (snprintf(path,sizeof(path),"%scontrols.txt",dir) >= (int)sizeof(path)) return 0;
    if (input_bindings_read_file(b,path)) return 1;
    if (snprintf(path,sizeof(path),"%scontrols.txt.bak",dir) >= (int)sizeof(path)) return 0;
    return input_bindings_read_file(b,path);
}
static inline int input_bindings_save(const InputBindings *b, const char *dir) {
    char path[1024], tmp[1024], bak[1024];
    if (snprintf(path,sizeof(path),"%scontrols.txt",dir) >= (int)sizeof(path) ||
        snprintf(tmp,sizeof(tmp),"%scontrols.txt.tmp",dir) >= (int)sizeof(tmp) ||
        snprintf(bak,sizeof(bak),"%scontrols.txt.bak",dir) >= (int)sizeof(bak)) return 0;
    FILE *f = fopen(tmp,"w"); if (!f) return 0;
    int ok = fprintf(f,"MN9-controls 2 %d\n",b->android_swap) > 0;
    for (int i = 0; i < IB_ACTIONS; i++) if (fprintf(f,"%d %d %d\n",b->key[i],b->pad[i],b->vita[i]) < 0) ok = 0;
    if (fflush(f)) ok = 0;
    if (ok && mn9_fs_sync(f)) ok = 0;
    if (fclose(f)) ok = 0;
    if (!ok) { mn9_fs_remove(tmp); return 0; }
#ifdef __vita__
    InputBindings old;
    const int had_old = input_bindings_read_file(&old,path);
    if (had_old) { mn9_fs_remove(bak); if (mn9_fs_rename(path,bak)) { mn9_fs_remove(tmp); return 0; } }
    else mn9_fs_remove(path);
    if (mn9_fs_rename(tmp,path)) { if (had_old) mn9_fs_rename(bak,path); return 0; }
    mn9_fs_remove(bak);
#else
    if (mn9_fs_rename(tmp,path)) { mn9_fs_remove(tmp); return 0; }
#endif
    return 1;
}
/* Letterboxed window coordinates, shared by SDL mouse/finger and tests. */
static inline int input_pointer_normalize(float px, float py, int w, int h, float *x, float *y) {
    if (w <= 0 || h <= 0) return 0;
    float scale = (float)w/960.f; if ((float)h/544.f < scale) scale = (float)h/544.f;
    *x = (px - (w-960.f*scale)*.5f)/scale;
    *y = (py - (h-544.f*scale)*.5f)/scale;
    return *x >= 0 && *x < 960 && *y >= 0 && *y < 544;
}
/* pressed is a one-shot RELEASE activation; down is the actual held state.
   began is a one-shot down highlight. Origin permits target-level validation;
   old synthetic callers without origin_valid retain point-click semantics. */
typedef struct {
    float x,y; int down,pressed,moved,valid;
    float origin_x,origin_y; int began,origin_valid;
} InputPointer;
enum { IB_POINTER_BEGIN, IB_POINTER_MOVE, IB_POINTER_END, IB_POINTER_CANCEL };
typedef struct { InputPointer pointer; int tracking, cancelled; } InputPointerGesture;
#define INPUT_POINTER_SLOP 12.f /* logical 960 x 544 pixels, maximum travel */
static inline void input_pointer_event(InputPointerGesture *g, float x, float y, int valid, int event) {
    InputPointer *p = &g->pointer;
    if (event == IB_POINTER_CANCEL) {
        g->cancelled = 1; p->pressed = p->began = 0;
        return;
    }
    /* A hover later in the same event batch cannot move an unconsumed tap. */
    if (event == IB_POINTER_MOVE && p->pressed) return;
    p->x = x; p->y = y; p->valid = valid; p->moved = 1;
    if (event == IB_POINTER_BEGIN) {
        if (p->down) { input_pointer_event(g,x,y,valid,IB_POINTER_CANCEL); return; }
        p->pressed = 0; p->down = p->began = 1;
        p->origin_x = x; p->origin_y = y; p->origin_valid = valid;
        g->tracking = 1; g->cancelled = !valid;
    }
    if (g->tracking) {
        float dx = x-p->origin_x, dy = y-p->origin_y;
        if (!valid || dx*dx+dy*dy > INPUT_POINTER_SLOP*INPUT_POINTER_SLOP) g->cancelled = 1;
    }
    if (event == IB_POINTER_END) {
        p->down = 0;
        p->pressed = g->tracking && !g->cancelled && valid;
        g->tracking = 0;
    }
}
static inline InputPointer input_pointer_take(InputPointerGesture *g) {
    InputPointer p = g->pointer;
    g->pointer.pressed = g->pointer.began = g->pointer.moved = 0;
    return p;
}
static inline int input_pointer_same_target(InputPointer p, int origin_target, int target) {
    return target >= 0 && (!p.origin_valid || origin_target == target);
}
typedef struct { uint64_t elapsed; unsigned frames; float fps; } InputFps;
static inline void input_fps_step(InputFps *f, uint64_t elapsed_us) {
    f->elapsed += elapsed_us; f->frames++;
    if (f->elapsed >= 1000000) {
        f->fps = (float)((double)f->frames*1000000.0/(double)f->elapsed);
        f->elapsed = 0; f->frames = 0;
    }
}
#endif
