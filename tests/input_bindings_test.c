#include "input_bindings.h"
#include "control_menu.h"
#include "touch_controls.h"
#include <assert.h>
#include <unistd.h>
#include <math.h>

static int step(ControlMenu *c, PauseMenu *m, InputBindings *b, PauseInput in, InputRaw raw, InputPointer p, int vita, int android) {
    return control_menu_step(c,m,b,&in,&raw,p,vita,android);
}
static void conflict_confirmation(void) {
    for (int device = IB_KEYBOARD; device <= IB_VITA; device++) {
        InputBindings b, before; input_bindings_defaults(&b); before = b;
        PauseMenu m = {.page=PAUSE_PAGE_OPTIONS,.tab=OPT_CONTROLS};
        ControlMenu c = {.focus=1,.selected=IB_JUMP};
        InputRaw raw = {0};
        input_capture_begin(&c.capture,IB_JUMP,device);
        step(&c,&m,&b,(PauseInput){0},raw,(InputPointer){.down=1},device==IB_VITA,0);
        assert(!c.capture.armed);
        step(&c,&m,&b,(PauseInput){0},raw,(InputPointer){0},device==IB_VITA,0);
        if (device == IB_KEYBOARD) raw.keys[b.key[IB_DASH]] = 1;
        else raw.pad = 1u << (input_binding_column(&b,device)[IB_DASH]-1);
        /* Circle/East also appears as menu Back: it must remain capturable. */
        assert(step(&c,&m,&b,(PauseInput){.back=device!=IB_KEYBOARD},raw,(InputPointer){0},device==IB_VITA,0) == 1);
        assert(c.capture.pending && !c.capture.active && c.release);
        assert(!memcmp(&b,&before,sizeof(b)) && strstr(c.message,"Swap assignments"));
        /* The same still-held candidate/confirm input cannot approve. */
        assert(step(&c,&m,&b,(PauseInput){.select=1},raw,(InputPointer){0},device==IB_VITA,0) == 1);
        assert(c.capture.pending && !memcmp(&b,&before,sizeof(b)));
        step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},device==IB_VITA,0);
        assert(step(&c,&m,&b,(PauseInput){.select=1},(InputRaw){0},(InputPointer){0},device==IB_VITA,0) == 2);
        assert(!c.capture.pending && input_binding_column(&b,device)[IB_JUMP] == input_binding_column(&before,device)[IB_DASH]);
        assert(input_binding_column(&b,device)[IB_DASH] == input_binding_column(&before,device)[IB_JUMP]);
        /* Both Back while held and selecting Cancel leave the transaction untouched. */
        for (int cancel = 0; cancel < 2; cancel++) {
            before = b;
            c = (ControlMenu){.focus=1}; c.capture.action = IB_JUMP;
            assert(input_capture_offer(&c.capture,&b,device,input_binding_column(&b,device)[IB_DASH]) == 2);
            control_menu_offer_result(&c,2);
            if (cancel) {
                step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},device==IB_VITA,0);
                step(&c,&m,&b,(PauseInput){.right=1},(InputRaw){0},(InputPointer){0},device==IB_VITA,0);
                assert(c.conflict_choice && strstr(c.message,"[Cancel]"));
            }
            step(&c,&m,&b,cancel ? (PauseInput){.select=1} : (PauseInput){.back=1},raw,(InputPointer){0},device==IB_VITA,0);
            assert(!c.capture.pending && !memcmp(&b,&before,sizeof(b)));
        }
    }
    /* Android captures physical East as logical South with the toggle enabled. */
    InputBindings b, before; input_bindings_defaults(&b); b.android_swap=1; before=b;
    PauseMenu m = {.page=PAUSE_PAGE_OPTIONS,.tab=OPT_CONTROLS};
    ControlMenu c = {.focus=1}; input_capture_begin(&c.capture,IB_SHOOT,IB_CONTROLLER);
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},0,1);
    step(&c,&m,&b,(PauseInput){0},(InputRaw){.pad=1u<<IB_PAD_EAST},(InputPointer){0},0,1);
    assert(c.capture.pending && c.capture.code == IB_PAD_SOUTH+1 && !memcmp(&b,&before,sizeof(b)));
    m.tab=OPT_GRAPHICS;
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},0,1);
    assert(!c.capture.pending && !c.message && !memcmp(&b,&before,sizeof(b)));
    m.tab=OPT_CONTROLS;
    c=(ControlMenu){.focus=1}; c.capture.action=IB_JUMP;
    assert(input_capture_offer(&c.capture,&b,IB_CONTROLLER,b.pad[IB_DASH]) == 2);
    control_menu_offer_result(&c,2);
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},0,1);
    InputPointer p={.x=510,.y=425,.origin_x=510,.origin_y=425,.origin_valid=1,.valid=1,.down=1,.began=1};
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},p,0,1);
    assert(c.capture.pending && c.conflict_choice && !memcmp(&b,&before,sizeof(b)));
    p.down=p.began=0; p.pressed=1;
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},p,0,1);
    assert(!c.capture.pending && !memcmp(&b,&before,sizeof(b)));
}
static void defaults_interruptions(void) {
    for (int path = 0; path < 5; path++) {
        InputBindings b; input_bindings_defaults(&b);
        b.key[IB_JUMP]=10;
        PauseMenu m = {.page=PAUSE_PAGE_OPTIONS,.tab=OPT_CONTROLS};
        ControlMenu c = {.focus=1,.selected=IB_ACTIONS};
        step(&c,&m,&b,(PauseInput){.select=1},(InputRaw){0},(InputPointer){0},0,1);
        assert(c.message);
        if (path == 0) { /* Android toggle + return to defaults */
            step(&c,&m,&b,(PauseInput){.right=1,.select=1},(InputRaw){0},(InputPointer){0},0,1);
            assert(b.android_swap && !c.message);
            step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},0,1);
            step(&c,&m,&b,(PauseInput){.left=1},(InputRaw){0},(InputPointer){0},0,1);
        } else if (path == 1) {
            step(&c,&m,&b,(PauseInput){.tab_right=1},(InputRaw){0},(InputPointer){0},0,1);
            assert(!c.message && !c.focus);
            m.tab=OPT_TIPS;
            step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},0,1);
            m.tab=OPT_CONTROLS; c.focus=1;
        } else if (path == 2) { /* footer column roundtrip */
            step(&c,&m,&b,(PauseInput){.right=1},(InputRaw){0},(InputPointer){0},0,1);
            step(&c,&m,&b,(PauseInput){.left=1},(InputRaw){0},(InputPointer){0},0,1);
            assert(c.selected == IB_ACTIONS && !c.message);
        } else if (path == 3) { /* pointer highlight another selection cancels */
            step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){.x=500,.y=420,.valid=1,.began=1,.down=1},0,1);
            assert(!c.message);
            step(&c,&m,&b,(PauseInput){.left=1},(InputRaw){0},(InputPointer){0},0,1);
        } else {
            m.page=PAUSE_PAGE_MAIN;
            step(&c,&m,&b,(PauseInput){0},(InputRaw){0},(InputPointer){0},0,1);
            m.page=PAUSE_PAGE_OPTIONS; c.focus=1;
        }
        assert(step(&c,&m,&b,(PauseInput){.select=1},(InputRaw){0},(InputPointer){0},0,1) == 1);
        assert(b.key[IB_JUMP] == 10); /* asks again, never silently restores */
    }
    ControlMenu c = {.focus=1,.selected=IB_JUMP};
    InputBindings b; input_bindings_defaults(&b);
    PauseMenu m = {.page=PAUSE_PAGE_OPTIONS,.tab=OPT_CONTROLS};
    step(&c,&m,&b,(PauseInput){.right=1},(InputRaw){0},(InputPointer){0},0,1);
    assert(c.selected == IB_JUMP+8);
    step(&c,&m,&b,(PauseInput){.left=1},(InputRaw){0},(InputPointer){0},0,1);
    assert(c.selected == IB_JUMP);
}
static void release_pointer(void) {
    InputPointerGesture g = {0};
    input_pointer_event(&g,200,160,1,IB_POINTER_BEGIN);
    InputPointer p=input_pointer_take(&g);
    assert(p.down && p.began && !p.pressed);
    assert(!input_pointer_take(&g).began);
    input_pointer_event(&g,204,163,1,IB_POINTER_MOVE);
    assert(!input_pointer_take(&g).pressed);
    input_pointer_event(&g,204,163,1,IB_POINTER_END);
    input_pointer_event(&g,700,400,1,IB_POINTER_MOVE); /* later hover in same batch */
    p=input_pointer_take(&g);
    assert(!p.down && p.pressed && p.x == 204 && p.y == 163 && p.origin_x == 200 && p.origin_y == 160);
    assert(!input_pointer_take(&g).pressed); /* another screen cannot read it again */
    for (int kind=0; kind<4; kind++) {
        input_pointer_event(&g,200,160,1,IB_POINTER_BEGIN);
        if (kind == 0) input_pointer_event(&g,240,160,1,IB_POINTER_MOVE);
        if (kind == 1) input_pointer_event(&g,200,160,0,IB_POINTER_MOVE);
        if (kind == 2) input_pointer_event(&g,200,160,1,IB_POINTER_CANCEL);
        if (kind == 3) input_pointer_event(&g,200,160,1,IB_POINTER_BEGIN); /* second finger */
        assert(g.pointer.down);
        input_pointer_event(&g,200,160,1,IB_POINTER_END);
        assert(!input_pointer_take(&g).pressed); /* returning inside never revives drag */
    }
    /* Tiny motion across an action boundary is not a click on either row. */
    input_pointer_event(&g,200,181,1,IB_POINTER_BEGIN);
    p=input_pointer_take(&g);
    ControlMenu c={.focus=1}; InputBindings b; input_bindings_defaults(&b);
    PauseMenu m={.page=PAUSE_PAGE_OPTIONS,.tab=OPT_CONTROLS};
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},p,0,0);
    assert(!c.capture.active);
    input_pointer_event(&g,200,183,1,IB_POINTER_END); p=input_pointer_take(&g);
    assert(p.pressed && !input_pointer_same_target(p,control_menu_hit(p.origin_x,p.origin_y,0),control_menu_hit(p.x,p.y,0)));
    step(&c,&m,&b,(PauseInput){0},(InputRaw){0},p,0,0);
    assert(!c.capture.active);
}
static void virtual_pad(void) {
    TouchPad p = {0};
    touch_pad_active(&p,1);
    /* A floating stick plus two buttons, with independent finger/device IDs. */
    touch_pad_event(&p,1,0,210,300,1,IB_POINTER_BEGIN);
    touch_pad_event(&p,1,1,830,480,1,IB_POINTER_BEGIN);
    touch_pad_event(&p,2,1,750,400,1,IB_POINTER_BEGIN);
    touch_pad_event(&p,1,0,242,300,1,IB_POINTER_MOVE);
    TouchSample s = touch_pad_take(&p);
    assert(s.x == .5f && s.y == 0 && s.buttons == ((1u<<IB_PAD_SOUTH)|(1u<<IB_PAD_WEST)));
    touch_pad_event(&p,1,0,338,428,1,IB_POINTER_MOVE);
    s = touch_pad_take(&p);
    assert(fabsf(s.x*s.x+s.y*s.y-1) < .0001f && s.x > 0 && s.y > 0);
    touch_pad_event(&p,1,1,830,480,1,IB_POINTER_END);
    s = touch_pad_take(&p);
    assert(s.buttons == (1u<<IB_PAD_WEST) && s.x > 0);
    touch_pad_event(&p,2,1,600,400,1,IB_POINTER_MOVE);
    assert(!touch_pad_take(&p).buttons); /* sliding off releases the button */
    touch_pad_event(&p,2,1,750,400,1,IB_POINTER_MOVE);
    assert(touch_pad_take(&p).buttons == (1u<<IB_PAD_WEST));

    /* Screen changes and controller hotplug require fresh contacts. */
    touch_pad_cancel(&p);
    touch_pad_event(&p,1,0,300,300,1,IB_POINTER_MOVE);
    s = touch_pad_take(&p);
    assert(!s.buttons && !s.x && !s.y);
    touch_pad_active(&p,0);
    touch_pad_event(&p,1,3,830,480,1,IB_POINTER_BEGIN);
    touch_pad_active(&p,1);
    touch_pad_event(&p,1,3,830,480,1,IB_POINTER_MOVE);
    assert(!touch_pad_take(&p).buttons);
    touch_pad_event(&p,1,3,830,480,1,IB_POINTER_END);
    touch_pad_event(&p,1,3,830,480,1,IB_POINTER_BEGIN);
    assert(touch_pad_take(&p).buttons == (1u<<IB_PAD_SOUTH));

    /* Invalid/letterbox starts never acquire a stick or button later. */
    touch_pad_event(&p,1,4,0,0,0,IB_POINTER_BEGIN);
    touch_pad_event(&p,1,4,200,300,1,IB_POINTER_MOVE);
    assert(!touch_pad_take(&p).x);
    /* A tap between polls produces exactly one frame; Start/Select are separate from bindable buttons. */
    p = (TouchPad){.active=1};
    for (unsigned i = 0; i < sizeof(TOUCH_LAYOUT)/sizeof(*TOUCH_LAYOUT); i++) {
        const TouchButton *b = &TOUCH_LAYOUT[i];
        touch_pad_event(&p,1,0,b->x,b->y,1,IB_POINTER_BEGIN);
        touch_pad_event(&p,1,0,b->x,b->y,1,IB_POINTER_END);
        assert(touch_pad_take(&p).buttons == (1u<<b->button));
        assert(!touch_pad_take(&p).buttons);
    }
    touch_pad_event(&p,1,0,130,300,1,IB_POINTER_BEGIN);
    touch_pad_event(&p,1,1,200,400,1,IB_POINTER_BEGIN);
    touch_pad_event(&p,1,1,300,400,1,IB_POINTER_MOVE);
    assert(!touch_pad_take(&p).x); /* only the first finger owns the stick */
    touch_pad_event(&p,1,0,130,300,1,IB_POINTER_END);
    touch_pad_event(&p,1,1,350,400,1,IB_POINTER_MOVE);
    assert(!touch_pad_take(&p).x); /* no handoff to an already-held contact */
}
static void vita_form_touch(void) {
    InputPointerGesture g = {0};
    input_pointer_event(&g,200,200,1,IB_POINTER_BEGIN);
    assert(!touch_form_select(input_pointer_take(&g),1));
    input_pointer_event(&g,200,200,1,IB_POINTER_END);
    InputPointer p = input_pointer_take(&g);
    assert(touch_form_select(p,1) == -1 && !touch_form_select(p,0));
    assert(!touch_form_select(input_pointer_take(&g),1));
    input_pointer_event(&g,700,200,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,700,200,1,IB_POINTER_END);
    assert(touch_form_select(input_pointer_take(&g),1) == 1);
    input_pointer_event(&g,478,200,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,482,200,1,IB_POINTER_END);
    assert(!touch_form_select(input_pointer_take(&g),1));
    input_pointer_event(&g,200,200,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,250,200,1,IB_POINTER_MOVE);
    input_pointer_event(&g,200,200,1,IB_POINTER_END);
    assert(!touch_form_select(input_pointer_take(&g),1));
    input_pointer_event(&g,200,200,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,200,200,1,IB_POINTER_CANCEL);
    input_pointer_event(&g,200,200,1,IB_POINTER_END);
    assert(!touch_form_select(input_pointer_take(&g),1));
}
static void virtual_pad_top_buttons(void) {
    static const struct { float x, y; int button; } cases[] = {
        {230,100,IB_PAD_L}, {730,100,IB_PAD_R},
        {230,181,IB_PAD_L}, {730,181,IB_PAD_R},
        {370,100,TOUCH_SELECT}, {590,100,TOUCH_START},
        {479,0,TOUCH_SELECT}, {480,0,TOUCH_START}
    };
    for (unsigned i = 0; i < sizeof(cases)/sizeof(*cases); i++) {
        TouchPad pad = {.active=1};
        touch_pad_event(&pad,1,0,cases[i].x,cases[i].y,1,IB_POINTER_BEGIN);
        assert(touch_pad_take(&pad).buttons == (1u<<cases[i].button));
        assert(touch_pad_take(&pad).buttons == (1u<<cases[i].button));
        touch_pad_event(&pad,1,0,cases[i].x,182,1,IB_POINTER_MOVE);
        assert(!touch_pad_take(&pad).buttons);
        touch_pad_event(&pad,1,0,cases[i].x,cases[i].y,1,IB_POINTER_MOVE);
        assert(touch_pad_take(&pad).buttons == (1u<<cases[i].button));
        touch_pad_event(&pad,1,0,cases[i].x,cases[i].y,1,IB_POINTER_END);
        assert(!touch_pad_take(&pad).buttons);
    }
    TouchPad pad = {.active=1};
    touch_pad_event(&pad,1,0,425,505,1,IB_POINTER_BEGIN);
    touch_pad_event(&pad,1,1,535,505,1,IB_POINTER_BEGIN);
    assert(!touch_pad_take(&pad).buttons);
    touch_pad_event(&pad,1,2,300,50,1,IB_POINTER_BEGIN); /* gap between corner and center */
    assert(!touch_pad_take(&pad).buttons);
}
static void virtual_pad_menu_dpad(void) {
    TouchPad pad = {.active=1};
    touch_pad_event(&pad,1,0,200,271,1,IB_POINTER_BEGIN);
    touch_pad_event(&pad,1,0,240,350,1,IB_POINTER_MOVE);
    TouchSample s = touch_pad_take(&pad);
    assert(!s.buttons && !s.x && !s.y);
    touch_pad_event(&pad,1,0,240,350,1,IB_POINTER_END);
    touch_pad_event(&pad,1,0,200,272,1,IB_POINTER_BEGIN);
    touch_pad_event(&pad,1,0,232,272,1,IB_POINTER_MOVE);
    assert(touch_pad_take(&pad).x == .5f);
    touch_pad_menu(&pad,1);
    touch_pad_event(&pad,1,0,135,350,1,IB_POINTER_MOVE);
    s = touch_pad_take(&pad);
    assert(!s.buttons && !s.x && !s.y); /* a held stick never becomes a menu press */
    touch_pad_event(&pad,1,0,135,350,1,IB_POINTER_END);
    touch_pad_event(&pad,1,0,300,400,1,IB_POINTER_BEGIN);
    touch_pad_event(&pad,1,0,135,350,1,IB_POINTER_MOVE);
    assert(!touch_pad_take(&pad).buttons); /* the D-pad cannot float */
    touch_pad_event(&pad,1,0,135,350,1,IB_POINTER_END);
    static const struct { float x, y; int button; } directions[] = {
        {135,350,IB_PAD_UP}, {135,470,IB_PAD_DOWN}, {75,410,IB_PAD_LEFT}, {195,410,IB_PAD_RIGHT}
    };
    for (unsigned i = 0; i < sizeof(directions)/sizeof(*directions); i++) {
        touch_pad_event(&pad,1,0,directions[i].x,directions[i].y,1,IB_POINTER_BEGIN);
        s = touch_pad_take(&pad);
        assert(s.buttons == (1u<<directions[i].button) && !s.x && !s.y);
        touch_pad_event(&pad,1,0,135,410,1,IB_POINTER_MOVE);
        assert(!touch_pad_take(&pad).buttons);
        touch_pad_event(&pad,1,0,directions[i].x,directions[i].y,1,IB_POINTER_MOVE);
        assert(touch_pad_take(&pad).buttons == (1u<<directions[i].button));
        touch_pad_event(&pad,1,0,300,400,1,IB_POINTER_MOVE);
        assert(!touch_pad_take(&pad).buttons);
        touch_pad_event(&pad,1,0,300,400,1,IB_POINTER_END);
    }
    touch_pad_event(&pad,1,0,135,350,1,IB_POINTER_BEGIN);
    touch_pad_event(&pad,1,0,135,350,1,IB_POINTER_END);
    assert(touch_pad_take(&pad).buttons == (1u<<IB_PAD_UP));
    assert(!touch_pad_take(&pad).buttons);
    touch_pad_event(&pad,1,0,195,410,1,IB_POINTER_BEGIN);
    touch_pad_menu(&pad,0);
    touch_pad_event(&pad,1,0,230,410,1,IB_POINTER_MOVE);
    s = touch_pad_take(&pad);
    assert(!s.buttons && !s.x && !s.y);
}
static void virtual_pad_version_tap(void) {
    TouchPad pad = {.active=1,.version_width=120};
    InputPointerGesture g = {0};
    input_pointer_event(&g,900,530,1,IB_POINTER_BEGIN);
    InputPointer p = touch_menu_pointer(&pad,input_pointer_take(&g),1);
    assert(p.began && p.down && !touch_version_tap(p,120));
    input_pointer_event(&g,900,530,1,IB_POINTER_END);
    p = touch_menu_pointer(&pad,input_pointer_take(&g),0);
    assert(touch_version_tap(p,120));
    pad.version_width = 0; /* not on the main menu */
    assert(!touch_menu_pointer(&pad,p,0).pressed);
    pad.version_width = 120;
    input_pointer_event(&g,480,272,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,480,272,1,IB_POINTER_END);
    assert(!touch_menu_pointer(&pad,input_pointer_take(&g),0).pressed);
    input_pointer_event(&g,900,530,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,850,530,1,IB_POINTER_MOVE);
    input_pointer_event(&g,900,530,1,IB_POINTER_END);
    assert(!touch_version_tap(touch_menu_pointer(&pad,input_pointer_take(&g),0),120));
    input_pointer_event(&g,819,530,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,821,530,1,IB_POINTER_END);
    assert(!touch_menu_pointer(&pad,input_pointer_take(&g),0).pressed);
    input_pointer_event(&g,900,530,1,IB_POINTER_BEGIN);
    input_pointer_event(&g,900,530,1,IB_POINTER_CANCEL);
    input_pointer_event(&g,900,530,1,IB_POINTER_END);
    assert(!touch_version_tap(touch_menu_pointer(&pad,input_pointer_take(&g),0),120));
    /* The padded version target overlaps A: the hidden button has priority. */
    touch_pad_event(&pad,1,0,830,510,1,IB_POINTER_BEGIN);
    assert(!touch_pad_take(&pad).buttons);
    pad = (TouchPad){.active=1};
    touch_pad_event(&pad,1,0,830,510,1,IB_POINTER_BEGIN);
    assert(touch_pad_take(&pad).buttons == (1u<<IB_PAD_SOUTH));
    pad.active = 0;
    assert(touch_menu_pointer(&pad,p,0).pressed); /* direct taps remain available with a gamepad */
}
static void android_fixed_controls(void) {
    InputBindings b, defaults;
    input_bindings_defaults(&b); defaults = b;
    assert(input_bindings_assign(&b,IB_CONTROLLER,IB_JUMP,b.pad[IB_DASH],1));
    b.key[IB_JUMP] = 10; b.vita[IB_JUMP] = 0; b.android_swap = 1;
    input_bindings_android_fixed(&b);
    assert(!memcmp(b.pad,defaults.pad,sizeof(b.pad)) && !memcmp(b.key,defaults.key,sizeof(b.key)));
    assert(!b.vita[IB_JUMP] && b.android_swap);
    InputRaw raw = {.pad=1u<<IB_PAD_SOUTH};
    InputGate gate = {0};
    assert(input_bindings_evaluate(&b,&raw,0,input_android_swap(b.android_swap,1),&gate).pressed == (1u<<IB_JUMP));
    gate = (InputGate){0};
    assert(input_bindings_evaluate(&b,&raw,0,input_android_swap(b.android_swap,0),&gate).pressed == (1u<<IB_DASH));
}
static void android_controls_menu(void) {
    InputBindings b, before;
    input_bindings_defaults(&b); before = b;
    ControlMenu c = {0};
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    g.retro_bgm = 1;
    pause_menu_open_options(&m);
    m.tab = OPT_CONTROLS;
    m.time = 1;
    const InputRaw idle = {0};
    const InputPointer pointer = {0};
    PauseInput in = {0};
    assert(!control_menu_android_prepare(&c,&m,&b,&in,&idle,pointer,0));
    assert(pause_option_buttons(&m) == 1);
    assert(!control_menu_android_prepare(&c,&m,&b,&in,&idle,pointer,1));
    assert(pause_option_buttons(&m) == 2);
    assert(pause_menu_update(&m,&g,&(PauseInput){.down=1},0) == PAUSE_ACT_NONE);
    assert(!m.tab_focus && m.item == OPT_BACK);
    assert(pause_menu_update(&m,&g,&(PauseInput){.right=1},0) == PAUSE_ACT_NONE);
    assert(m.item == OPT_SWAP && !m.controls_swapped && !strcmp(pause_button_label(&m, OPT_SWAP), "Swap A/B + X/Y: Off"));
    assert(pause_menu_update(&m,&g,&(PauseInput){.select=1},0) == PAUSE_ACT_NONE);
    assert(!m.controls_swapped);
    assert(pause_menu_update(&m,&g,&in,1) == PAUSE_ACT_SWAP_CONTROLS);
    assert(m.controls_swapped && g.retro_bgm && !strcmp(pause_button_label(&m, OPT_SWAP), "Swap A/B + X/Y: On"));
    b.android_swap = m.controls_swapped;
    before.android_swap = 1;
    assert(!memcmp(&b,&before,sizeof(b)));

    /* A held Confirm may now report Back; ignore it until the controller is neutral. */
    c.release = 1;
    in.back = 1;
    assert(control_menu_android_prepare(&c,&m,&b,&in,&(InputRaw){.pad=1u<<IB_PAD_SOUTH},pointer,1));
    assert(c.release && !in.back);
    assert(control_menu_android_prepare(&c,&m,&b,&in,&idle,pointer,1) && !c.release);

    /* Unplugging during the press must not turn a pending Swap decision into Go Back. */
    assert(pause_menu_update(&m,&g,&(PauseInput){.select=1},0) == PAUSE_ACT_NONE && m.decide_time >= 0);
    assert(!control_menu_android_prepare(&c,&m,&b,&in,&idle,pointer,0));
    assert(pause_option_buttons(&m) == 1 && m.item == OPT_BACK && m.decide_time < 0);
    assert(pause_menu_update(&m,&g,&in,1) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_OPTIONS && m.controls_swapped);
    assert(pause_menu_update(&m,&g,&(PauseInput){.back=1},0) == PAUSE_ACT_CLOSE);
}
int main(void) {
    conflict_confirmation(); defaults_interruptions(); release_pointer(); virtual_pad(); vita_form_touch();
    virtual_pad_top_buttons(); virtual_pad_menu_dpad(); virtual_pad_version_tap();
    android_fixed_controls(); android_controls_menu();
    InputBindings b, initial;
    input_bindings_defaults(&b); initial = b;
    assert(!input_bindings_assign(&b,IB_KEYBOARD,IB_JUMP,41,1));
    assert(!input_bindings_assign(&b,IB_VITA,IB_JUMP,IB_PAD_LT+1,1));
    assert(!input_bindings_assign(&b,IB_CONTROLLER,IB_JUMP,b.pad[IB_DASH],0));
    assert(!memcmp(&b,&initial,sizeof(b)));
    assert(input_bindings_assign(&b,IB_CONTROLLER,IB_JUMP,b.pad[IB_DASH],1));
    assert(b.pad[IB_DASH] == initial.pad[IB_JUMP]);
    InputRaw raw = {0}; InputGate gate = {0};
    raw.pad = 1u<<IB_PAD_EAST;
    InputActions out = input_bindings_evaluate(&b,&raw,0,0,&gate);
    assert(out.pressed == (1u<<IB_JUMP));
    assert(!input_bindings_evaluate(&b,&raw,0,0,&gate).pressed);
    input_gate_block(&gate);
    assert(!input_bindings_evaluate(&b,&raw,0,0,&gate).held);
    raw.pad = 0; input_bindings_evaluate(&b,&raw,0,0,&gate);
    raw.pad = 1u<<IB_PAD_EAST;
    assert(input_bindings_evaluate(&b,&raw,0,1,&gate).pressed == (1u<<IB_DASH));
    assert(input_swap_faces(input_swap_faces(0x3fff,1),1) == 0x3fff);
    assert(input_effective_pad(IB_PAD_SOUTH+1,1) == IB_PAD_EAST+1);
    InputCapture capture;
    input_capture_begin(&capture,IB_SHOOT,IB_CONTROLLER);
    assert(!input_capture_step(&capture,&b,&raw,0,0)); /* activation held */
    raw = (InputRaw){0};
    assert(!input_capture_step(&capture,&b,&raw,1,0)); /* finger held */
    assert(!capture.armed);
    input_capture_step(&capture,&b,&raw,0,0); assert(capture.armed);
    raw.keys[10] = 1;
    assert(input_capture_step(&capture,&b,&raw,0,0) == 1 && b.key[IB_SHOOT] == 10);
    initial = b;
    input_capture_begin(&capture,IB_JUMP,IB_VITA);
    raw.cancel = 1;
    assert(input_capture_step(&capture,&b,&raw,0,0) == -1 && !memcmp(&b,&initial,sizeof(b)));
    raw = (InputRaw){0}; raw.axes[3] = -1;
    gate = (InputGate){0};
    assert(input_bindings_evaluate(&b,&raw,1,0,&gate).held & (1u<<IB_LOOK_UP));

    char dir[] = "/tmp/mn9-controls-XXXXXX", prefix[128], path[160];
    assert(mkdtemp(dir)); snprintf(prefix,sizeof(prefix),"%s/",dir);
    b.android_swap = 1;
    assert(input_bindings_save(&b,prefix));
    input_bindings_defaults(&initial);
    assert(input_bindings_load(&initial,prefix) && !memcmp(&b,&initial,sizeof(b)));
    snprintf(path,sizeof(path),"%scontrols.txt",prefix);
    FILE *f = fopen(path,"w"); assert(f); fputs("MN9-controls 9 0\n",f); fclose(f);
    assert(!input_bindings_load(&initial,prefix) && !memcmp(&b,&initial,sizeof(b)));
    /* Version 1 still loads: its Heal row (the health stocks, now boost) is dropped. */
    f = fopen(path,"w"); assert(f); fputs("MN9-controls 1 0\n",f);
    for (int row = 0; row < IB_ACTIONS + 1; row++) fprintf(f,"%d %d 0\n",100+row,row == IB_V1_HEAL_ROW ? 12 : 0);
    fclose(f);
    assert(input_bindings_load(&initial,prefix));
    assert(initial.key[IB_SHIFT] == 110 && initial.key[IB_LOOK_LEFT] == 112 && initial.key[IB_LOOK_DOWN] == 115);
    for (int i = 0; i < IB_ACTIONS; i++) assert(initial.pad[i] == 0);
    initial = b;
    remove(path); rmdir(dir);
    assert(!input_bindings_save(&b,"/this/path/does/not/exist/"));
    float x,y;
    assert(input_pointer_normalize(720,408,1440,816,&x,&y) && x == 480 && y == 272);
    assert(!input_pointer_normalize(0,0,1600,816,&x,&y));
    assert(input_pointer_normalize(800,408,1600,816,&x,&y) && x == 480);
    assert(!input_pointer_normalize(0,0,0,0,&x,&y));
    InputFps fps = {0};
    for (int i = 0; i < 100; i++) input_fps_step(&fps,10000);
    assert(fps.fps == 100 && fps.frames == 0);
    for (int i = 0; i < 49; i++) input_fps_step(&fps,20000);
    assert(fps.fps == 100);
    input_fps_step(&fps,20000); assert(fps.fps == 50);

    ControlMenu c = {0}; PauseMenu m = {0}; GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m); m.tab = OPT_CONTROLS; m.time = 1;
    PauseInput in = {.select=1}; raw = (InputRaw){0}; raw.keys[29] = 1;
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},0,1) == 1);
    assert(c.focus && !c.capture.active && !in.select);
    in.select = 1;
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},0,1) == 1);
    assert(c.capture.active && !c.capture.armed);
    raw.cancel = 1;
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},0,1) == 1);
    assert(!c.capture.active && c.release);
    c.release = 0; raw = (InputRaw){0};
    input_capture_begin(&c.capture,IB_JUMP,IB_CONTROLLER);
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){.x=750,.y=430,.pressed=1,.moved=1,.valid=1},0,1) == 1);
    assert(!c.capture.active && c.release);
    /* Vita diagram button -> explicit approval, not an immediate swap. */
    input_bindings_defaults(&b);
    c = (ControlMenu){.focus=1,.selected=IB_JUMP,.choose_pad=IB_PAD_EAST+1};
    in = (PauseInput){.select=1};
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},1,0) == 1);
    assert(c.capture.pending && b.vita[IB_JUMP] == IB_PAD_SOUTH+1);
    control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},1,0);
    in.select=1;
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},1,0) == 2);
    assert(b.vita[IB_JUMP] == IB_PAD_EAST+1 && b.vita[IB_DASH] == IB_PAD_SOUTH+1);
    /* Defaults cancellation does not leave the destructive confirmation armed. */
    c = (ControlMenu){.focus=1,.selected=IB_ACTIONS}; in.select=1;
    assert(control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},1,0) == 1);
    in.back=1; control_menu_step(&c,&m,&b,&in,&raw,(InputPointer){0},1,0);
    assert(!c.message && b.vita[IB_JUMP] == IB_PAD_EAST+1);
    /* Remapping never changes the existing menu confirm/back behavior. */
    pause_menu_open(&m); m.time=1; in=(PauseInput){.back=1};
    assert(pause_menu_update(&m,&g,&in,0) == PAUSE_ACT_RESUME);
    puts("input bindings: OK");
    return 0;
}
