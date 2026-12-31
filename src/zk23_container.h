#ifndef MN9_ZK23_CONTAINER_H
#define MN9_ZK23_CONTAINER_H
/* MN9Zk23Pawn's Gm26_TypeZk23 (the crate kind flagged CRATE_CARRIED): SpawnContainer bases it on the 'Fire' socket,
   Beck standing on it makes the Zk23 stop (AttachGrandChild), ThrowContainer sends it off (MN9Gm26Pawn.Throw:
   ThrowSpeed along FaceLR, StartJump with ThrowHeight), and it breaks with its carrier (BreakContainer). A container
   broken by shots or by running into Beck detaches the same way. */
#include "crate.h"
#include "enemy.h"

#define ZK23_THROW_SPEED 800.0f    /* MN9Gm26Pawn ThrowSpeed */
#define ZK23_THROW_HEIGHT 1000.0f  /* ThrowHeight */

/* Before enemies_update: the carriers drive through their own containers. */
static inline void zk23_containers_hide(const Crates *crates, CollisionGrid *grid) {
    crates_hide_carried(crates, grid);
}

/* After enemies_update, before crates_update; republishes the crates' boxes to grid. */
static inline void zk23_containers_update(Enemies *s, Crates *crates, CollisionGrid *grid, const Player *p) {
    if (player_has_event(p, PEV_RESPAWN)) return;  /* crates_update clears the spawned crates this frame */
    const int kind = crates_carried_kind(crates);
    for (int i = 0; i < s->count; i++) {
        Enemy *e = &s->e[i];
        if (e->type != ENEMY_ZK23) continue;
        Crate *c = e->crate >= 0 && e->crate < crates->count && crates->c[e->crate].alive &&
                   crates->c[e->crate].carried ? &crates->c[e->crate] : NULL;
        if (!e->alive) {
            if (c) crates_break(crates, grid, e->crate);
            e->crate = -1;
            continue;
        }
        if (!e->container) continue;
        if (kind < 0 || (!c && e->crate >= 0)) {
            enemy_zk23_detach(s, i);
            continue;
        }
        float at[3];
        if (!c || e->active || e->throw_crate) {
            if (!enemy_socket(s, e, "Fire", at)) enemy_center(s, e, at);
        }
        if (!c) {
            const int k = crates_spawn(crates, grid, kind, at);
            if (k < 0) continue;
            c = &crates->c[k];
            c->carried = 1;
            e->crate = k;
        }
        if (e->active || e->throw_crate) {
            c->x = at[0];
            c->y = at[1];
            c->z = at[2];
        }
        const CrateKind *ck = &crates->kinds[c->kind];
        e->rider = p->grounded && p->dead_time <= 0.0f && fabsf(p->z - (c->z + ck->top)) < 4.0f &&
                   fabsf(p->y - c->y) < ck->half_width + 34.0f && fabsf(c->x - p->plane_x) <= ck->half_width + 32.0f;
        if (e->throw_crate) {
            e->throw_crate = 0;
            c->carried = 0;
            c->thrown = 1;
            c->grounded = 0;
            c->vy = ZK23_THROW_SPEED * (float)e->facing;
            c->vz = ZK23_THROW_HEIGHT;
            enemy_zk23_detach(s, i);
        }
    }
    crates_refresh(crates, grid);
}

#endif
