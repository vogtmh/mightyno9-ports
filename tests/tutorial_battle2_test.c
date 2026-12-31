/* The second forced battle (src/tutorial_battle2.h) against Main_Sequence / MN9HostPlayerTrigger_7 and its
   GenerateEnemySet sequences. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_battle2.h"
#include "viewer.h"

static const float dt = 1.0f / 60.0f;
static Character dummy;

static void push(Enemies *s, int type, int enemy, float y, float z) {
    s->events[s->event_count++] = (EnemyEvent){.type = type, .enemy = enemy, .bullet = -1, .pos = {0, y, z}};
}

static void step(TutorialBattle2 *b, Enemies *s, Crates *c, Player *p) {
    tutorial_battle2_update(b, p, s, c, &p->grid, 1, dt);
    tutorial_battle2_events(b, p, s, c, &p->grid);
    s->event_count = 0;
    p->event_count = 0;
}

/* Kills every enemy the battle tracks (they explode). */
static void kill_tracked(TutorialBattle2 *b, Enemies *s, Crates *c, Player *p) {
    while (b->tracked_count > 0 && b->state == BATTLE2_FIGHT) {
        const int k = b->tracked[0];
        s->e[k].alive = 0;
        push(s, EEV_EXPLODE, k, s->e[k].y, s->e[k].z);
        tutorial_battle2_events(b, p, s, c, &p->grid);
        s->event_count = 0;
    }
}

static int count_type(const Enemies *s, int type) {
    int n = 0;
    for (int i = 0; i < s->count; i++) n += s->e[i].alive && s->e[i].type == type;
    return n;
}

int main(void) {
    static TutorialBattle2 b;
    static Enemies s;
    static Crates c;
    static Player p;
    tutorial_battle2_init(&b);
    memset(&s, 0, sizeof(s));
    for (int t = 0; t < ENEMY_TYPES; t++) s.models[t] = &dummy;
    crates_attach(&c, &p.grid);

    /* MN9CameraLimits_16 is zone 8. */
    const CameraZone *q = &tutorial_camera_zones[BATTLE2_CAMERA_ZONE];
    assert(q->box[0] == 40096 && q->box[2] == 41896 && (q->flags & 3) == 3);

    /* MN9HostPlayerTrigger_7: not before Beck reaches the cylinder, not while not allowed. */
    p.y = 40300.0f;
    p.z = 384.0f;
    step(&b, &s, &c, &p);
    assert(b.state == BATTLE2_IDLE);
    p.y = 40340.0f;
    tutorial_battle2_update(&b, &p, &s, &c, &p.grid, 0, dt);
    assert(b.state == BATTLE2_IDLE);
    tutorial_battle2_update(&b, &p, &s, &c, &p.grid, 1, dt);
    assert(b.state == BATTLE2_FIGHT && (b.events & BATTLE2_EV_START));
    /* The walls: Note_65 / Note_27 +- 250, through the whole height. */
    assert(c.wall_count == 2 && p.grid.box_count == 2);
    assert(p.grid.boxes[0][2] < p.y - 34.0f && p.grid.boxes[1][0] > 41494.0f + 34.0f);
    assert(tutorial_battle2_unlimited(&b) == 0);

    /* GenerateEnemySet_1 after SeqAct_Delay_6 (1 s): Zk08 at Note_73, then Note_70 (facing +Y), then Note_73, 2 s
       after each ActorAdded; all appear like MN9SeqAct_ActorFactoryForceBattle spawns. */
    float t = dt, spawn_t[3] = {-1, -1, -1};
    int seen = 0;
    for (int f = 0; f < 60 * 10 && seen < 3; f++) {
        step(&b, &s, &c, &p);
        t += dt;
        if (b.tracked_count > seen) spawn_t[seen++] = t;
    }
    printf("set 1 spawns at %.2f %.2f %.2f s\n", spawn_t[0], spawn_t[1], spawn_t[2]);
    assert(fabsf(spawn_t[0] - 1.0f) < 2 * dt && fabsf(spawn_t[1] - 3.0f) < 2 * dt && fabsf(spawn_t[2] - 5.0f) < 2 * dt);
    const Enemy *z1 = &s.e[b.tracked[1]];
    assert(z1->type == ENEMY_ZK08 && z1->y == 40408.0f && z1->facing == 1 && z1->appear == ENEMY_APPEAR_TIME);
    assert(b.generated && b.survivors == 3 && b.set == 0);

    /* Killing two keeps the set going; the third ends it and GenerateEnemySet_Zk06_0 starts. */
    for (int k = 0; k < 2; k++) {
        const int e = b.tracked[0];
        s.e[e].alive = 0;
        push(&s, EEV_EXPLODE, e, 0, 0);
        step(&b, &s, &c, &p);
    }
    assert(b.set == 0 && b.survivors == 1);
    kill_tracked(&b, &s, &c, &p);
    assert(b.set == 1);

    /* Two Zk06 pairs 2 s apart; each counts twice. */
    step(&b, &s, &c, &p);
    assert(b.tracked_count == 1 && b.box_count == 1 && b.survivors == 2);
    const int zk06 = b.tracked[0], box = b.boxes[0];
    assert(s.e[zk06].type == ENEMY_ZK06 && s.e[zk06].carry == box && s.e[box].type == ENEMY_BOX);
    assert(s.e[zk06].base_y == 41366.08f && s.e[zk06].state == EST_APPEAR_UP && s.e[zk06].appear == 0.0f);
    for (int f = 0; f < 121 && b.box_count < 2; f++) step(&b, &s, &c, &p);
    assert(b.box_count == 2 && b.survivors == 4 && b.generated);

    /* Container breaks with Beck on its -Y side: Zk08_Normal (facing -Y) at Location + 70 (Location = bottom). */
    s.e[box].alive = 0;
    push(&s, EEV_BOX_BREAK, box, 41000.0f, 500.0f);
    step(&b, &s, &c, &p);
    assert(b.box_count == 1 && b.tracked_count == 3);
    const Enemy *released = &s.e[b.tracked[2]];
    assert(released->type == ENEMY_ZK08 && released->facing == -1 && released->y == 41000.0f);
    assert(fabsf(released->z - (500.0f - 90.0f + 70.0f)) < 1e-3f && released->appear == 0.0f);
    /* The other container with Beck beyond it: Zk08_Normal_R. */
    const int box2 = b.boxes[0];
    p.y = 41700.0f;
    s.e[box2].alive = 0;
    push(&s, EEV_BOX_BREAK, box2, 41500.0f, 500.0f);
    step(&b, &s, &c, &p);
    assert(s.e[b.tracked[3]].facing == 1);
    assert(count_type(&s, ENEMY_ZK08) == 2);
    kill_tracked(&b, &s, &c, &p);
    assert(b.set == 2);

    /* GenerateEnemySet_Zk06_1: one pair; its container releases a Zk01 (Zk01_Left with Beck on its -Y side). */
    p.y = 40300.0f;
    step(&b, &s, &c, &p);
    assert(b.box_count == 1 && b.generated && s.e[b.tracked[0]].base_y == 40982.0f);
    const int box3 = b.boxes[0];
    s.e[box3].alive = 0;
    push(&s, EEV_BOX_BREAK, box3, 40982.0f, 500.0f);
    step(&b, &s, &c, &p);
    assert(s.e[b.tracked[1]].type == ENEMY_ZK01 && s.e[b.tracked[1]].facing == -1);
    kill_tracked(&b, &s, &c, &p);
    assert(b.set == 3);

    /* GenerateEnemySet_4: five Zk07, one every 2 s (user tuning). */
    step(&b, &s, &c, &p);
    assert(b.tracked_count == 1 && !b.generated);
    for (int f = 0; f < 60 * 8 + 2 && !b.generated; f++) step(&b, &s, &c, &p);
    assert(b.tracked_count == 5 && b.generated && count_type(&s, ENEMY_ZK07) == 5);
    kill_tracked(&b, &s, &c, &p);
    assert(b.state == BATTLE2_DONE && (b.events & BATTLE2_EV_END) && c.wall_count == 0);
    assert(tutorial_battle2_unlimited(&b) == 1ull << BATTLE2_CAMERA_ZONE);
    /* ForceBattle_Flag_1: the trigger never fires again. */
    p.y = 40480.0f;
    step(&b, &s, &c, &p);
    assert(b.state == BATTLE2_DONE);

    /* Beck restarting at a checkpoint mid-battle: the battle is set up again, the walls go. */
    tutorial_battle2_init(&b);
    step(&b, &s, &c, &p);
    assert(b.state == BATTLE2_FIGHT && c.wall_count == 2);
    p.events[p.event_count++] = (PlayerEvent){.type = PEV_RESPAWN};
    tutorial_battle2_events(&b, &p, &s, &c, &p.grid);
    assert(b.state == BATTLE2_IDLE && c.wall_count == 0 && b.set == -1);
    puts("tutorial battle 2 ok");
    return 0;
}
