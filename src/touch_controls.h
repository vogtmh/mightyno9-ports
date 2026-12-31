#ifndef MN9_TOUCH_CONTROLS_H
#define MN9_TOUCH_CONTROLS_H
#include "input_bindings.h"
#include <math.h>

enum { TOUCH_SELECT = IB_PAD_COUNT, TOUCH_START, TOUCH_BUTTONS };
enum { TOUCH_IGNORED = -2, TOUCH_STICK = -1 };
#define TOUCH_FINGERS 16
#define TOUCH_STICK_RADIUS 64.f
#define TOUCH_DPAD_X 135.f
#define TOUCH_DPAD_Y 410.f
#define TOUCH_DPAD_RADIUS 80.f
typedef struct {
    float x, y, w, h;
    const char *label;
    int button;
    float hit_x, hit_y, hit_w, hit_h;
} TouchButton;
static const TouchButton TOUCH_LAYOUT[] = {
    {830,480,68,68,"A",IB_PAD_SOUTH,0,0,0,0}, {910,400,68,68,"B",IB_PAD_EAST,0,0,0,0},
    {750,400,68,68,"X",IB_PAD_WEST,0,0,0,0}, {830,320,68,68,"Y",IB_PAD_NORTH,0,0,0,0},
    {98,8,196,16,"",IB_PAD_L,0,0,240,544.f/3}, {862,8,196,16,"",IB_PAD_R,720,0,240,544.f/3},
    {425,14,82,32,"Select",TOUCH_SELECT,360,0,120,112},
    {535,14,82,32,"Start",TOUCH_START,480,0,120,112}
};
typedef struct {
    int64_t device, id;
    int down, role;
    float x, y, origin_x, origin_y;
} TouchFinger;
typedef struct {
    TouchFinger fingers[TOUCH_FINGERS];
    int active, menu;
    uint32_t pending;
    float version_width;
} TouchPad;
typedef struct { uint32_t buttons; float x, y; } TouchSample;

static inline int touch_version_hit(float width, float x, float y) {
    return width > 0 && x >= 940-width && x <= 960 && y >= 504 && y <= 544;
}
static inline int touch_version_tap(InputPointer p, float width) {
    return p.valid && p.pressed && touch_version_hit(width,p.x,p.y) &&
        (!p.origin_valid || touch_version_hit(width,p.origin_x,p.origin_y));
}
static inline InputPointer touch_menu_pointer(const TouchPad *pad, InputPointer p, int down) {
    if (!pad->active || (p.valid && touch_version_hit(pad->version_width,p.x,p.y) &&
        p.origin_valid && touch_version_hit(pad->version_width,p.origin_x,p.origin_y))) return p;
    return (InputPointer){.down=down};
}
static inline int touch_button_hit(const TouchButton *b, float x, float y) {
    if (b->hit_w > 0)
        return x >= b->hit_x && x < b->hit_x+b->hit_w && y >= b->hit_y && y < b->hit_y+b->hit_h;
    x -= b->x; y -= b->y;
    if (b->w == b->h) return x*x+y*y <= b->w*b->w*.25f;
    return fabsf(x) <= b->w*.5f && fabsf(y) <= b->h*.5f;
}
static inline int touch_dpad_hit(float x, float y) {
    return fabsf(x-TOUCH_DPAD_X) <= TOUCH_DPAD_RADIUS && fabsf(y-TOUCH_DPAD_Y) <= TOUCH_DPAD_RADIUS;
}
static inline uint32_t touch_dpad_button(float x, float y) {
    if (!touch_dpad_hit(x,y)) return 0;
    x -= TOUCH_DPAD_X; y -= TOUCH_DPAD_Y;
    if (fabsf(x) <= 24 && fabsf(y) <= 24) return 0;
    int button = fabsf(x) > fabsf(y) ? (x < 0 ? IB_PAD_LEFT : IB_PAD_RIGHT) :
                                                    (y < 0 ? IB_PAD_UP : IB_PAD_DOWN);
    return 1u << button;
}
/* Keep physical contacts until release, but never reuse them on another screen/device. */
static inline void touch_pad_cancel(TouchPad *p) {
    p->pending = 0;
    for (int i = 0; i < TOUCH_FINGERS; i++) p->fingers[i].role = TOUCH_IGNORED;
}
static inline void touch_pad_active(TouchPad *p, int active) {
    if (p->active != active) { touch_pad_cancel(p); p->active = active; }
}
static inline void touch_pad_menu(TouchPad *p, int menu) {
    if (p->menu != menu) { touch_pad_cancel(p); p->menu = menu; }
}
static inline int touch_pad_event(TouchPad *p, int64_t device, int64_t id, float x, float y, int valid, int event) {
    TouchFinger *f = NULL;
    for (int i = 0; i < TOUCH_FINGERS; i++)
        if (p->fingers[i].down && p->fingers[i].device == device && p->fingers[i].id == id) f = &p->fingers[i];
    if (event == IB_POINTER_BEGIN) {
        if (f) return 1;
        for (int i = 0; i < TOUCH_FINGERS; i++) if (!p->fingers[i].down) { f = &p->fingers[i]; break; }
        if (!f) return 0;
        *f = (TouchFinger){.device=device,.id=id,.down=1,.role=TOUCH_IGNORED,
            .x=x,.y=y,.origin_x=x,.origin_y=y};
        if (p->active && valid && !touch_version_hit(p->version_width,x,y)) {
            for (unsigned i = 0; i < sizeof(TOUCH_LAYOUT)/sizeof(*TOUCH_LAYOUT); i++)
                if (touch_button_hit(&TOUCH_LAYOUT[i],x,y)) { f->role = (int)i; break; }
            if (f->role == TOUCH_IGNORED && (p->menu ? touch_dpad_hit(x,y) :
                    x < 480 && y >= 272 && y < 544)) {
                int occupied = 0;
                for (int i = 0; i < TOUCH_FINGERS; i++)
                    occupied |= p->fingers[i].down && p->fingers[i].role == TOUCH_STICK;
                if (!occupied) f->role = TOUCH_STICK;
            }
            if (f->role >= 0) p->pending |= 1u << TOUCH_LAYOUT[f->role].button;
            else if (f->role == TOUCH_STICK && p->menu) p->pending |= touch_dpad_button(x,y);
        }
    } else if (f) {
        f->x = x; f->y = y;
        if (!valid || event == IB_POINTER_CANCEL) f->role = TOUCH_IGNORED;
        if (event == IB_POINTER_END) f->down = 0;
    }
    return 1;
}
static inline TouchSample touch_pad_sample(const TouchPad *p) {
    TouchSample s = {0};
    if (!p->active) return s;
    s.buttons = p->pending;
    for (int i = 0; i < TOUCH_FINGERS; i++) {
        const TouchFinger *f = &p->fingers[i];
        if (!f->down || f->role == TOUCH_IGNORED) continue;
        if (f->role == TOUCH_STICK) {
            if (p->menu) {
                s.buttons |= touch_dpad_button(f->x,f->y);
                continue;
            }
            s.x = (f->x-f->origin_x)/TOUCH_STICK_RADIUS;
            s.y = (f->y-f->origin_y)/TOUCH_STICK_RADIUS;
            float length = sqrtf(s.x*s.x+s.y*s.y);
            if (length > 1) { s.x /= length; s.y /= length; }
        } else if (touch_button_hit(&TOUCH_LAYOUT[f->role],f->x,f->y))
            s.buttons |= 1u << TOUCH_LAYOUT[f->role].button;
    }
    return s;
}
static inline TouchSample touch_pad_take(TouchPad *p) {
    TouchSample s = touch_pad_sample(p);
    p->pending = 0;
    return s;
}
static inline int touch_form_select(InputPointer p, int gameplay) {
    if (!gameplay || !p.valid || !p.pressed || p.x < 0 || p.x >= 960 || p.y < 0 || p.y >= 544) return 0;
    int right = p.x >= 480;
    if (p.origin_valid && (p.origin_x >= 480) != right) return 0;
    return right ? 1 : -1;
}
#endif
