#ifndef MN9_CONTROL_MENU_H
#define MN9_CONTROL_MENU_H
#include "input_bindings.h"
#include "pause_menu.h"
/* Renderer-independent Controls page controller. Call before pause_menu_update;
   returns nonzero when the frame belongs to this editor (still advance menu
   clocks with an empty PauseInput). On return 2 persist bindings. selected is an
   action, IB_ACTIONS = defaults, IB_ACTIONS+1 = Android swap. */
typedef struct {
    InputCapture capture;
    int selected, focus, diagram, choose_pad, release, conflict_choice;
    const char *message;
} ControlMenu;
static inline void control_menu_conflict_message(ControlMenu *c) {
    c->message = c->conflict_choice ? "Swap assignments / [Cancel] - Select: confirm, Back: cancel"
                                  : "[Swap assignments] / Cancel - Select: confirm, Back: cancel";
}
static inline void control_menu_leave(ControlMenu *c, int vita) {
    c->focus = c->capture.active = c->capture.pending = c->release = c->choose_pad = 0;
    c->diagram = vita;
    c->message = NULL;
}
static inline int control_menu_offer_result(ControlMenu *c, int result) {
    c->release = 1;
    if (result == 2) {
        c->conflict_choice = 0;
        control_menu_conflict_message(c);
    } else {
        c->message = result == 1 ? "Binding changed" : "Cancelled";
        if (c->choose_pad) { c->choose_pad = 0; c->diagram = 1; c->focus = 0; }
    }
    return result == 1 ? 2 : 1; /* persist only an actual commit */
}
static inline int control_menu_hit(float x, float y, int android) {
    if (y >= 150 && y < 406 && x >= 130 && x < 850) {
        int col = x >= 490;
        return col * 8 + (int)((y-150)/32);
    }
    if (y >= 412 && y < 446 && x >= 130 && x < 470) return IB_ACTIONS;
    if (android && y >= 412 && y < 446 && x >= 490 && x < 850) return IB_ACTIONS+1;
    return -1;
}
static inline int control_menu_android_prepare(ControlMenu *c, PauseMenu *m, const InputBindings *b, PauseInput *in,
                                               const InputRaw *raw, InputPointer pointer, int physical) {
    m->controls_swap_available = physical;
    m->controls_swapped = b->android_swap;
    if (m->page != PAUSE_PAGE_OPTIONS || m->tab != OPT_CONTROLS || !physical) {
        if (m->page == PAUSE_PAGE_OPTIONS && m->tab == OPT_CONTROLS && m->item == OPT_SWAP) {
            m->item = OPT_BACK;
            m->decide_time = -1;  /* do not send a pending Swap press to Back on disconnect */
        }
        control_menu_leave(c,0);
        return 0;
    }
    if (!c->release) return 0;
    if (!input_raw_busy(raw) && !pointer.down) c->release = 0;
    *in = (PauseInput){0};
    return 1;
}
static inline int control_menu_step(ControlMenu *c, PauseMenu *m, InputBindings *b, PauseInput *in,
                                     const InputRaw *raw, InputPointer pointer, int vita, int android) {
    if (m->page != PAUSE_PAGE_OPTIONS || m->tab != OPT_CONTROLS) {
        control_menu_leave(c,vita);
        return 0;
    }
    if (c->capture.active) {
        InputRaw capture_raw = *raw;
        /* Gameplay East/Circle remains bindable; only reserved/system Back
           (raw.cancel) cancels capture. Menu Back cancels the proposal below. */
        if (pointer.pressed && pointer.valid && pointer.x >= 690 && pointer.x <= 850 &&
            pointer.y >= 412 && pointer.y < 446 && (!pointer.origin_valid ||
            (pointer.origin_x >= 690 && pointer.origin_x <= 850 && pointer.origin_y >= 412 && pointer.origin_y < 446)))
            capture_raw.cancel = 1;
        int result = input_capture_step(&c->capture,b,&capture_raw,pointer.down,android && b->android_swap);
        *in = (PauseInput){0};
        return result ? control_menu_offer_result(c,result) : 1;
    }
    /* Back always cancels a proposal, even before the captured input releases. */
    if (c->capture.pending && (in->back || raw->cancel)) {
        input_capture_confirm(&c->capture,b,0);
        c->choose_pad = 0; c->release = 1; c->message = "Cancelled";
        *in = (PauseInput){0}; return 1;
    }
    if (c->release) {
        if (!input_raw_busy(raw) && !pointer.down) c->release = 0;
        *in = (PauseInput){0}; return 1;
    }
    if (in->tab_left || in->tab_right) { control_menu_leave(c,vita); return 0; }
    if (c->capture.pending) {
        int choice = pointer.valid && pointer.y >= 412 && pointer.y < 446 && pointer.x >= 130 && pointer.x < 850
            ? (pointer.x >= 490) : -1;
        int origin = pointer.origin_y >= 412 && pointer.origin_y < 446 && pointer.origin_x >= 130 && pointer.origin_x < 850
            ? (pointer.origin_x >= 490) : -1;
        int activate = pointer.pressed && input_pointer_same_target(pointer,origin,choice);
        if (in->left || in->right) c->conflict_choice ^= 1;
        if ((pointer.began || activate) && choice >= 0) c->conflict_choice = choice;
        control_menu_conflict_message(c);
        int result = 1;
        if (in->select || activate) result = control_menu_offer_result(c,input_capture_confirm(&c->capture,b,!c->conflict_choice));
        *in = (PauseInput){0}; return result;
    }
    int hit = !c->diagram && pointer.valid ? control_menu_hit(pointer.x,pointer.y,android) : -1;
    int activate = pointer.pressed && input_pointer_same_target(pointer,
        control_menu_hit(pointer.origin_x,pointer.origin_y,android),hit);
    if (!pointer.began && !activate) hit = -1;
    if (hit >= 0 && hit != c->selected) c->message = NULL;
    if (hit >= 0) { c->selected = hit; c->focus = 1; m->tab_focus = 0; }
    if (!c->focus) {
        if (m->tab_focus && (in->down || in->select)) {
            c->focus = 1; c->diagram = 0; m->tab_focus = 0;
            *in = (PauseInput){0}; return 1;
        }
        return 0;
    }
    if (in->back) {
        c->focus = c->choose_pad = 0; c->diagram = vita; m->tab_focus = 1;
        c->message = NULL;
        *in = (PauseInput){0}; return 1;
    }
    int count = IB_ACTIONS + 1 + android;
    int previous_selection = c->selected;
    if (in->up) c->selected = (c->selected + count-1)%count;
    if (in->down) c->selected = (c->selected+1)%count;
    if (c->selected < IB_ACTIONS) {
        if (in->left && c->selected >= 8) c->selected -= 8;
        else if (in->right && c->selected < 8) c->selected += 8;
    } else if (android) {
        if (in->left) c->selected = IB_ACTIONS;
        else if (in->right) c->selected = IB_ACTIONS+1;
    }
    if (c->selected != previous_selection) c->message = NULL;
    int changed = 0;
    if (in->select || (activate && hit >= 0)) {
        if (c->selected == IB_ACTIONS) {
            /* First press asks; a second confirms. Back cancels. */
            if (c->message && !strcmp(c->message,"Confirm again to restore all controls")) {
                input_bindings_defaults(b); changed = 1; c->release = 1; c->message = "Defaults restored";
            } else c->message = "Confirm again to restore all controls";
        } else if (c->selected == IB_ACTIONS+1) {
            b->android_swap = !b->android_swap; changed = 1; c->release = 1;
            c->message = NULL;
        } else if (c->choose_pad) {
            c->capture.action = c->selected;
            int result = input_capture_offer(&c->capture,b,IB_VITA,c->choose_pad);
            *in = (PauseInput){0};
            return control_menu_offer_result(c,result);
        } else {
            input_capture_begin(&c->capture,c->selected,vita ? IB_VITA : IB_CONTROLLER);
            c->message = NULL;
        }
    } else if (in->up || in->down || in->left || in->right) c->message = NULL;
    *in = (PauseInput){0};
    return changed ? 2 : 1;
}
#endif
