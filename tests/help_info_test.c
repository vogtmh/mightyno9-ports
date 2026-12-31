/* Help pop-ups (src/help_info.h, src/tutorial_help.h) against CokInfo's ActionScript and SubSeq_HelpInfoMessage.
   Optional argument: helpinfo.bin, to check the loader and the RichText layout. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_help.h"

static const float dt = 1.0f / 60.0f;

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static const HelpPopup *find(const HelpPopups *h, int entry) {
    for (int i = 0; i < h->count; i++)
        if (h->p[i].entry == entry) return &h->p[i];
    return NULL;
}

static void step(TutorialHelp *t, const Player *p, int frames) {
    for (int i = 0; i < frames; i++) tutorial_help_update(t, p, 0, 0, 1, dt);
}

static void lifecycle(void) {
    HelpPopups h;
    help_popups_init(&h, NULL);
    help_open(&h, HELP_FORCED_BATTLE0000);
    for (int f = 0; f < 8; f++) {
        help_update(&h, dt);
        assert(h.p[0].state == HELP_OPENING && help_frame(&h, &h.p[0]) == f + 1);
    }
    help_update(&h, dt);
    assert(h.p[0].state == HELP_SHOWN && help_frame(&h, &h.p[0]) == 9 && h.p[0].offset == 0.0f);
    /* A second pop-up joins CokInfoArray at its frame 9: both re-centre around DefaultPosY. */
    help_open(&h, HELP_FORCED_BATTLE0001);
    help_open(&h, HELP_FORCED_BATTLE0001);
    assert(h.count == 2 && h.p[1].offset == 0.0f);
    for (int f = 0; f < 9; f++) help_update(&h, dt);
    assert(h.p[1].state == HELP_SHOWN && h.p[0].offset == -16.0f && h.p[1].offset == 16.0f);
    /* WaitTime 3000 ms from frame 9, then 'close' 10..19 and EndPlay. */
    float t = 18 * dt;  /* updates since it opened */
    while (find(&h, HELP_FORCED_BATTLE0000)->state == HELP_SHOWN) {
        help_update(&h, dt);
        t += dt;
    }
    assert(near(t, 9 * dt + 3.0f, 1.5f * dt));
    assert(h.p[1].offset == 0.0f);  /* the closing one left the array */
    int frames = 0;
    while (find(&h, HELP_FORCED_BATTLE0000)) {
        assert(help_frame(&h, find(&h, HELP_FORCED_BATTLE0000)) >= 10);
        help_update(&h, dt);
        frames++;
    }
    assert(frames == 9);
    /* info.Close before frame 9 (bCloseEnable false): gone at once. */
    help_open(&h, HELP_DOWN_DASH);
    help_update(&h, dt);
    help_close(&h, HELP_DOWN_DASH);
    help_update(&h, dt);
    assert(!find(&h, HELP_DOWN_DASH));
}

static void triggers(void) {
    TutorialHelp t;
    tutorial_help_init(&t, NULL);
    Player p;
    memset(&p, 0, sizeof(p));
    p.ladder = -1;
    /* HelpInfo_StageStart once the intro is over. */
    tutorial_help_update(&t, &p, 0, 0, 1, dt);
    assert(t.popups.count == 0);
    tutorial_help_update(&t, &p, 1, 0, 1, dt);
    tutorial_help_update(&t, &p, 1, 0, 1, dt);
    assert(t.popups.count == 1 && t.popups.p[0].entry == HELP_STAGE_START);
    /* Trigger_8: off the ledge -> HoldOffCliff; hanging -> HoldOnCliff00 (and HoldOffCliff closes);
       rolling -> both close and polling stops. */
    p.y = 7829.0f;
    p.z = 100.0f;
    step(&t, &p, 20);
    assert(find(&t.popups, HELP_HOLD_OFF_CLIFF) && !find(&t.popups, HELP_HOLD_ON_CLIFF00));
    p.hang = HANG_HOLD;
    step(&t, &p, 1);
    assert(find(&t.popups, HELP_HOLD_ON_CLIFF00) && find(&t.popups, HELP_HOLD_OFF_CLIFF)->state == HELP_CLOSING);
    step(&t, &p, 20);
    p.hang = HANG_CLIMB;
    step(&t, &p, 1);
    assert(find(&t.popups, HELP_HOLD_ON_CLIFF00)->state == HELP_CLOSING && !t.polling[0]);
    p.hang = HANG_NONE;
    step(&t, &p, 30);
    assert(!find(&t.popups, HELP_HOLD_OFF_CLIFF));  /* no polling until Beck leaves and comes back */
    p.y = 9000.0f;
    step(&t, &p, 1);
    p.y = 7829.0f;
    step(&t, &p, 1);
    assert(find(&t.popups, HELP_HOLD_OFF_CLIFF));
    /* Trigger_15: Range_In opens DownDash, Range_Out closes it. */
    p.y = 47384.0f;
    p.z = 750.0f;
    step(&t, &p, 20);
    assert(find(&t.popups, HELP_DOWN_DASH)->state == HELP_SHOWN);
    p.y = 48000.0f;
    step(&t, &p, 1);
    assert(find(&t.popups, HELP_DOWN_DASH)->state == HELP_CLOSING);
    /* The battle's remote events; PlayerDied ends them all. */
    tutorial_help_update(&t, &p, 1, BATTLE_EV_CONTROL, 1, dt);
    assert(find(&t.popups, HELP_FORCED_BATTLE0000));
    p.events[p.event_count++] = (PlayerEvent){PEV_DEATH, -1, {0}};
    step(&t, &p, 1);
    p.event_count = 0;
    for (int i = 0; i < t.popups.count; i++) assert(t.popups.p[i].state == HELP_CLOSING);
}

static void layout(const char *path) {
    static HelpAssets a;
    if (help_assets_load(&a, path) != 0) {
        fprintf(stderr, "cannot load %s\n", path);
        assert(0);
    }
    /* CokInfo 'info' at stage (960, 320); 'text' clip at (-960, -22), 1920 wide, centred. */
    assert(a.layout.info_x == 480.0f && a.layout.info_y == 162.0f && a.layout.align == 1);
    assert(a.layout.text_x == -480.0f && a.layout.text_width == 960.0f && a.layout.text_frame == 9);
    HelpRun runs[HELP_MAX_RUNS];
    float right;
    const char *text = help_entries[HELP_STAGE_START].text;
    const int n = help_layout_line(&a, text, strlen(text), 0, runs, &right);
    /* '' [DK] '/' [LS] 'Move ' [Jump] 'Jump ' [Attack] 'Attack' */
    assert(n == 9 && runs[1].icon == 0 && runs[3].icon == 17 && runs[5].icon == HELP_ICON_A && runs[7].icon == HELP_ICON_X);
    assert(runs[8].icon < 0 && !strncmp(runs[8].s, "Attack", runs[8].n));
    const float width = right - a.layout.text_x;
    printf("StageStart line: %.1f view px wide\n", width);
    /* An unknown '[' stays text. */
    const int k = help_layout_line(&a, "[Foo] [Jump]", 12, 0, runs, &right);
    assert(k == 2 && runs[0].n == 6 && runs[1].icon == HELP_ICON_A);
    HelpPopups h;
    help_popups_init(&h, &a);
    help_open(&h, HELP_STAGE_START);
    for (int f = 0; f < 10; f++) help_update(&h, dt);
    static MessageQuad quads[HELP_MAX_QUADS];
    const int q = help_quads(&a, &h, quads, HELP_MAX_QUADS);
    assert(q > (int)a.part_count + 4);
    /* The centred line: as much room left of the first button as right of the last glyph. */
    float lo = 1e9f, hi = -1e9f;
    for (int i = (int)a.part_count; i < q; i++)
        for (int c = 0; c < 4; c++) {
            lo = fminf(lo, quads[i].corners[c][0]);
            hi = fmaxf(hi, quads[i].corners[c][0]);
        }
    printf("StageStart quads x %.1f .. %.1f\n", lo, hi);
    assert(near(lo + hi, 960.0f, 12.0f));
    /* GetCardKey00's TFArray: only "(1/1)" (characters 21..25) in 0xff9600; GetCardKey01 has none. */
    for (int entry = HELP_GET_CARD_KEY00; entry <= HELP_GET_CARD_KEY01; entry++) {
        help_popups_init(&h, &a);
        help_open(&h, entry);
        for (int f = 0; f < 10; f++) help_update(&h, dt);
        const int count = help_quads(&a, &h, quads, HELP_MAX_QUADS);
        int orange = 0, white = 0;
        for (int i = (int)a.part_count; i < count; i++) {
            if (quads[i].texture != a.font.texture) continue;
            if (quads[i].mul[0] == 1 && near(quads[i].mul[1], 150.0f / 255.0f, 1e-4f) && quads[i].mul[2] == 0) orange++;
            else if (quads[i].mul[0] == 1 && quads[i].mul[1] == 1 && quads[i].mul[2] == 1) white++;
        }
        printf("%s: %d orange, %d white glyphs\n", help_entries[entry].text, orange, white);
        const int lit = entry == HELP_GET_CARD_KEY00;
        assert(white == (lit ? 17 : 22) && orange == (lit ? 5 : 0));
    }
    /* A translation carries its own TFArray range as markers 11 / 12 (language.rs record_help_info). */
    static const char key[] = "Got a Security Card! (1/1)", value[] = "Keycard erhalten! \x0b(1/1)\x0c";
    uint8_t catalog[128] = "MNLC\x01\0\0\0\x01\0\0\0";
    size_t size = 12;
    for (int side = 0; side < 2; side++) {
        const char *s = side ? value : key;
        const uint32_t length = (uint32_t)strlen(s);
        memcpy(catalog + size, &length, 4);
        memcpy(catalog + size + 4, s, length);
        size += 4 + length;
    }
    assert(language_catalog(catalog, size) == 0);
    g_language.selected = 4;
    help_popups_init(&h, &a);
    help_open(&h, HELP_GET_CARD_KEY00);
    for (int f = 0; f < 10; f++) help_update(&h, dt);
    const int count = help_quads(&a, &h, quads, HELP_MAX_QUADS);
    int orange = 0, white = 0;
    for (int i = (int)a.part_count; i < count; i++) {
        if (quads[i].texture != a.font.texture) continue;
        if (quads[i].mul[0] == 1 && near(quads[i].mul[1], 150.0f / 255.0f, 1e-4f) && quads[i].mul[2] == 0) orange++;
        else if (quads[i].mul[0] == 1 && quads[i].mul[1] == 1 && quads[i].mul[2] == 1) white++;
    }
    printf("translated card notice: %d orange, %d white glyphs\n", orange, white);
    assert(orange == 5 && white == 16);
    language_clear();
    language_init(path);
    const unsigned available = g_language.available;
    for (int language = 0; language < LANGUAGE_COUNT; language++) {
        if (!(available & (1u << language))) continue;
        assert(language_select(language) == language);
        for (int entry = 0; entry < HELP_ENTRIES; entry++) {
            help_popups_init(&h, &a);
            help_open(&h, entry);
            for (int frame = 0; frame < 20; frame++) {
                help_update(&h, dt);
                const int total = help_quads(&a, &h, quads, HELP_MAX_QUADS);
                assert(total >= 0 && total < HELP_MAX_QUADS);
                if (frame == 10) assert(total > (int)a.part_count);
                for (int quad = 0; quad < total; quad++) {
                    assert(quads[quad].mul[3] >= 0 && quads[quad].mul[3] <= 1);
                    for (int vertex = 0; vertex < 4; vertex++)
                        assert(isfinite(quads[quad].corners[vertex][0]) && isfinite(quads[quad].corners[vertex][1]));
                }
            }
        }
    }
    language_clear();
    language_font_free();
    help_assets_free(&a);
}

int main(int argc, char **argv) {
    lifecycle();
    triggers();
    if (argc > 1) layout(argv[1]);
    puts("help info ok");
    return 0;
}
