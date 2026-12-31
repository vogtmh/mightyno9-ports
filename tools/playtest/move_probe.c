/* Port movement traces matching tools/playtest move.sh (60 Hz, flat roof at Y 29000), same output format:
   time y z per frame (z = feet + 64 like the original's Location) into DIR/<name>.txt.
   cc -O1 -I src tools/playtest/move_probe.c src/player.c src/character.c src/level.c -lm -o /tmp/move_probe */
#include <stdio.h>
#include <string.h>
#include "level.h"
#include "player.h"

static Level level;

typedef struct { float t0, t1; int move, jump, dash; } Hold;

static void run(const char *dir, const char *name, const Hold *holds, int count) {
    Player p;
    player_init(&p, &level, NULL, 0);
    p.y = 29000; p.z = 391.15f; p.vy = p.vz = 0; p.facing = 1;
    PlayerInput idle = {0};
    for (int i = 0; i < 60; i++) player_update(&p, &level, NULL, &idle, 1 / 60.0f);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.txt", dir, name);
    FILE *f = fopen(path, "w");
    int was_jump = 0, was_dash = 0;
    for (int frame = 0; frame < 180; frame++) {
        const float t = frame / 60.0f;
        PlayerInput in = {0};
        for (int h = 0; h < count; h++) {
            if (t < holds[h].t0 || t >= holds[h].t1) continue;
            if (holds[h].move) in.move = (float)holds[h].move;
            if (holds[h].jump) in.jump_held = 1;
            if (holds[h].dash) in.dash_held = 1;
        }
        in.jump_pressed = in.jump_held && !was_jump;
        in.dash_pressed = in.dash_held && !was_dash;
        was_jump = in.jump_held, was_dash = in.dash_held;
        fprintf(f, "%.4f 0 %.2f %.2f\n", t, p.y, p.z + 64);
        player_update(&p, &level, NULL, &in, 1 / 60.0f);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    char error[256];
    if (argc < 3 || level_load(&level, argv[1], error, sizeof error) != 0) {
        fprintf(stderr, "usage: move_probe tutorial.bin outdir (%s)\n", argc < 3 ? "" : error);
        return 1;
    }
    run(argv[2], "walk", (Hold[]){{.1f, 1.6f, 1, 0, 0}}, 1);
    run(argv[2], "jump", (Hold[]){{.1f, 1.0f, 0, 1, 0}}, 1);
    run(argv[2], "hop", (Hold[]){{.1f, .14f, 0, 1, 0}}, 1);
    run(argv[2], "dash", (Hold[]){{.1f, .16f, 0, 0, 1}}, 1);
    run(argv[2], "dashhold", (Hold[]){{.1f, .7f, 0, 0, 1}}, 1);
    run(argv[2], "dashjump", (Hold[]){{.1f, 1.3f, 1, 0, 0}, {.1f, .16f, 0, 0, 1}, {.26f, 1.16f, 0, 1, 0}}, 3);
    run(argv[2], "dashjump2", (Hold[]){{.1f, 1.5f, 1, 0, 0}, {.1f, .6f, 0, 0, 1}, {.25f, 1.1f, 0, 1, 0}}, 3);
    run(argv[2], "walkjump_rel", (Hold[]){{.1f, .66f, 1, 0, 0}, {.6f, 1.4f, 0, 1, 0}}, 2);
    return 0;
}
