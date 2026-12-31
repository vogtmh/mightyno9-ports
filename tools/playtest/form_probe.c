/* Port weapon-form traces in the format of the shim's !traceclass (tools/playtest/tc.py reads both):
   "F time" per frame, then "id class x y z energy" for Beck (class 15, z = feet + 64) and each shot.
   form_probe level.bin WEAPON FRAMES OUT < schedule   (schedule lines: "t0 t1 key", keys attack jump dash left right
   up down shift; times from the first traced frame, Beck settles 1 s on the roof at Y 29000 before)
   cc -O1 -I src tools/playtest/form_probe.c src/player.c src/character.c src/level.c -lm -o /tmp/form_probe */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "level.h"
#include "player.h"

typedef struct { float t0, t1; char key[16]; } Hold;

static int shot_class(const Player *p, const Shot *s) {
    switch (s->kind) {
    case SHOT_BUSTER: return 0;
    case SHOT_FREEZE: return 2;
    case SHOT_BIT: return 3;
    case SHOT_STICKY: return 6;
    case SHOT_BLAST: return p->weapon == PLAYER_WEAPON_PYRO ? 1 : 7;
    case SHOT_PROPELLER: return 8;
    case SHOT_RICOCHET: return 14;
    default: return 10;
    }
}

int main(int argc, char **argv) {
    static Level level;
    char error[256];
    if (argc < 5 || level_load(&level, argv[1], error, sizeof error) != 0) {
        fprintf(stderr, "usage: form_probe level.bin WEAPON FRAMES OUT < schedule (%s)\n", argc < 5 ? "" : error);
        return 1;
    }
    Hold holds[64];
    int count = 0;
    while (count < 64 && scanf("%f %f %15s", &holds[count].t0, &holds[count].t1, holds[count].key) == 3) count++;
    Player p;
    player_init(&p, &level, NULL, 0);
    player_set_weapons(&p, ~0u);
    player_select_weapon(&p, atoi(argv[2]));
    p.y = 29000; p.z = 391.15f; p.vy = p.vz = 0; p.facing = 1;
    const PlayerInput idle = {0};
    for (int i = 0; i < 60; i++) player_update(&p, &level, NULL, &idle, 1 / 60.0f);
    FILE *f = fopen(argv[4], "w");
    int was[8] = {0}, ids[PLAYER_MAX_SHOTS], next_id = 1;
    int active[PLAYER_MAX_SHOTS] = {0};
    const char *names[8] = {"attack", "jump", "dash", "left", "right", "up", "down", "shift"};
    for (int frame = 0, frames = atoi(argv[3]); frame < frames; frame++) {
        const float t = frame / 60.0f;
        int held[8] = {0};
        for (int h = 0; h < count; h++)
            if (t >= holds[h].t0 && t < holds[h].t1)
                for (int k = 0; k < 8; k++) held[k] |= !strcmp(holds[h].key, names[k]);
        PlayerInput in = {0};
        in.shoot_held = held[0], in.jump_held = held[1], in.dash_held = held[2], in.shift_held = held[7];
        in.shoot_pressed = held[0] && !was[0];
        in.jump_pressed = held[1] && !was[1];
        in.dash_pressed = held[2] && !was[2];
        in.move = (float)(held[4] - held[3]);
        in.climb = (float)(held[5] - held[6]);
        memcpy(was, held, sizeof was);
        player_update(&p, &level, NULL, &in, 1 / 60.0f);
        fprintf(f, "F %.4f\n", t);
        fprintf(f, "0 15 %.2f %.2f %.2f %.3f\n", p.plane_x, p.y, p.z + 64, p.weapon_energy[p.weapon]);
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
            const Shot *s = &p.shots[i];
            if (s->active && !active[i]) ids[i] = next_id++;
            active[i] = s->active;
            if (s->active)
                fprintf(f, "%d %d %.2f %.2f %.2f 0\n", ids[i], shot_class(&p, s), s->pos[0], s->pos[1], s->pos[2]);
        }
    }
    fclose(f);
    return 0;
}
