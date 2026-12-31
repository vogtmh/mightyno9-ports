/* Dr. Sanda's call and MS0013 (src/tutorial_calls.h): Trigger_4 / Trigger_2 open their message once, only when
   allowed. Optional argument: audio.bin, to check every voice cue exists. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_calls.h"

static Player player_at(float y, float z) {
    Player p;
    memset(&p, 0, sizeof(p));
    p.y = y;
    p.z = z;
    return p;
}

/* Pages the message shows until it ends. */
static int run(TutorialCalls *c, const Player *p, float dt) {
    int pages = 0, last = -1;
    for (int frame = 0; frame < 60 * 120 && tutorial_calls_message(c); frame++) {
        tutorial_calls_update(c, NULL, p, 1, dt);
        if (c->msg.page >= 0 && c->msg.page != last) pages++, last = c->msg.page;
    }
    return pages;
}

int main(int argc, char **argv) {
    const float dt = 1.0f / 60.0f;
    static AudioBank bank;
    char error[256];
    if (argc > 1) {
        assert(audio_load(&bank, argv[1], error, sizeof(error)) == 0);
        for (int i = 0; i < CALL_PAGES; i++) assert(audio_find_cue(&bank, call_pages[i].cue) >= 0);
    }
    TutorialCalls c;
    tutorial_calls_init(&c, NULL);

    /* Trigger_4 (y 34536.74, z -359.51, r 200, hh 350): not from outside, not while a cutscene holds Beck or he's dead. */
    Player away = player_at(34200.0f, -480.0f), in = player_at(34536.0f, -480.0f);
    tutorial_calls_update(&c, NULL, &away, 1, dt);
    tutorial_calls_update(&c, NULL, &in, 0, dt);
    Player dead = in;
    dead.dead_time = 1.0f;
    tutorial_calls_update(&c, NULL, &dead, 1, dt);
    assert(!c.touched[0] && !tutorial_calls_message(&c));

    tutorial_calls_update(&c, NULL, &in, 1, dt);
    assert(c.touched[0] && !c.touched[1] && tutorial_calls_message(&c));
    assert(run(&c, &in, dt) == 6 && !tutorial_calls_message(&c));
    /* MaxTriggerCount 1: staying or coming back does not call again. */
    tutorial_calls_update(&c, NULL, &away, 1, dt);
    tutorial_calls_update(&c, NULL, &in, 1, dt);
    assert(!tutorial_calls_message(&c));

    /* Trigger_2 (y 46514.87, z 771.70, r 200, hh 250). */
    Player p2 = player_at(46400.0f, 450.0f);
    tutorial_calls_update(&c, NULL, &p2, 1, dt);
    assert(c.touched[1] && run(&c, &p2, dt) == 1);
    printf("tutorial_calls: ok\n");
    return 0;
}
