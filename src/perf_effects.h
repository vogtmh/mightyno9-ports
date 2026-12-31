#ifndef MN9_PERF_EFFECTS_H
#define MN9_PERF_EFFECTS_H
/* Effect slot diagnostics: what fills an EffectWorld's pool, and the attacks of the Colosseum effects test. */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "particles.h"
#include "perf_test.h"
#include "player.h"

#define PERF_POOL_HEADER "# N\tzone\tvariant\tpool_gameplay\tpool_ambient\tpool_scripted\tdropped\treplaced\tfx_verts_peak\n" \
                         "# Y\tzone\tlimit\tmissing_effect\tused_by\n"
#define PERF_EFFECTS_HEADER "# M\tzone\tblasts\tblasts_spawned\tblasts_drawn\tholds\tholds_spawned\tholds_drawn\tblade_deg_s" \
                            "\tlive\tleaked\n" \
                            "# O\tzone\teffect\tage_s\temitting\tpriority\towned\tfrom_beck\n"
/* Every one-shot has ended by then: an older instance without an owner never leaves its slot. */
#define PERF_EFFECTS_LEAK_S 10.0f

/* Memory that keeps effect handles (BeckFx, EnemyFx, the boss ...). */
typedef struct {
    const void *data;
    size_t size;
} FxOwner;

/* Looks for the handle's value in the owners. An unrelated equal integer hides a leak, but never invents one. */
static inline int fx_handle_owned(int handle, const FxOwner *owners, int count) {
    for (int i = 0; i < count; i++)
        for (size_t at = 0; at + sizeof(int) <= owners[i].size; at += sizeof(int)) {
            int value;
            memcpy(&value, (const char *)owners[i].data + at, sizeof(value));
            if (value == handle) return 1;
        }
    return 0;
}

static inline int fx_entry_leaked(const FxPoolEntry *e, const FxOwner *owners, int count) {
    return e->age >= PERF_EFFECTS_LEAK_S && !fx_handle_owned(e->handle, owners, count);
}

static inline const char *fx_system_name(const EffectLibrary *lib, int system) {
    return lib && system >= 0 && (uint32_t)system < lib->system_count ? lib->systems[system].name : "?";
}

static inline float fx_entry_distance(const FxPoolEntry *e, float y, float z) {
    return hypotf(e->origin[1] - y, e->origin[2] - z);
}

/* "zk40_noise x3 (oldest 12.3 s, farthest 900, 1 ending), ...": distances from Beck along the stage. */
static inline void fx_pool_text(char *out, size_t size, const EffectLibrary *lib, const FxPoolEntry *entry, int count,
                                float y, float z) {
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < count; i++) {
        int seen = 0, same = 0, ending = 0;
        float oldest = 0, farthest = 0;
        for (int k = 0; k < i; k++) seen |= entry[k].system == entry[i].system;
        if (seen) continue;
        for (int k = i; k < count; k++) {
            if (entry[k].system != entry[i].system) continue;
            same++;
            ending += !entry[k].active;
            oldest = fmaxf(oldest, entry[k].age);
            farthest = fmaxf(farthest, fx_entry_distance(&entry[k], y, z));
        }
        const int n = snprintf(out + used, size - used, "%s%s x%d (oldest %.1f s, farthest %.0f, %d ending)",
                               used ? ", " : "", fx_system_name(lib, entry[i].system), same, oldest, farthest, ending);
        if (n < 0 || (size_t)n >= size - used) return;
        used += (size_t)n;
    }
}

/* "weak 13032, zk12_pillar 9000, ...": the vertices each system got in this frame, in drawing order. */
static inline void fx_vertex_text(char *out, size_t size, const EffectLibrary *lib, const FxDraw *draws, unsigned count) {
    size_t used = 0;
    out[0] = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned vertices = 0;
        int seen = 0;
        for (unsigned k = 0; k < i; k++) seen |= draws[k].source_system == draws[i].source_system;
        if (seen) continue;
        for (unsigned k = i; k < count; k++)
            if (draws[k].source_system == draws[i].source_system) vertices += draws[k].count;
        const int n = snprintf(out + used, size - used, "%s%s %u", used ? ", " : "",
                               fx_system_name(lib, (int)draws[i].source_system - 1), vertices);
        if (n < 0 || (size_t)n >= size - used) return;
        used += (size_t)n;
    }
}

/* Pool use since the previous result row. */
typedef struct {
    int peak[3];
    unsigned vertices, full, replaced;
} PerfPool;

static inline void perf_pool_reset(PerfPool *p) {
    *p = (PerfPool){.full = fx_spawn_failures[2], .replaced = fx_spawn_replaced};
    fx_pool_full.world = NULL;
}

static inline void perf_pool_frame(PerfPool *p, const EffectWorld *const worlds[3], unsigned vertices) {
    for (int w = 0; w < 3; w++) {
        int live = 0;
        for (int i = 0; worlds[w]->lib && i < FX_MAX_INSTANCES; i++) live += worlds[w]->inst[i].alive != 0;
        if (live > p->peak[w]) p->peak[w] = live;
    }
    if (vertices > p->vertices) p->vertices = vertices;
}

static inline unsigned perf_pool_replaced(const PerfPool *p) { return fx_spawn_replaced - p->replaced; }
static inline unsigned perf_pool_dropped(const PerfPool *p) {
    return fx_spawn_failures[2] - p->full - perf_pool_replaced(p);
}

typedef struct {
    unsigned blasts, blasts_spawned, blasts_drawn, holds, holds_spawned, holds_drawn;
    float blade_speed;
} PerfEffectsCount;

/* Beck's attack loop: one of the other forms, Pyro's blast, then Aviator's propeller held, thrown and recalled. */
enum { PERF_EFFECTS_OTHER, PERF_EFFECTS_PYRO, PERF_EFFECTS_AVIATOR, PERF_EFFECTS_PARTS };
enum { PERF_EFFECTS_CHANGE, PERF_EFFECTS_ATTACK, PERF_EFFECTS_REST };
typedef struct {
    int part, step, held;
    unsigned round;
    float t, hold_t;
    int blast_frames, hold_counted;
    PerfEffectsCount count;
} PerfEffects;

static inline int perf_effects_form(const PerfEffects *e) {
    /* Seismic's tackle would carry Beck away from the measured spot. */
    static const int others[] = {PLAYER_WEAPON_BUSTER, PLAYER_WEAPON_CRYO, PLAYER_WEAPON_DYNA, PLAYER_WEAPON_BATTALION,
                                 PLAYER_WEAPON_BRANDISH, PLAYER_WEAPON_COUNTERSHADE};
    return e->part == PERF_EFFECTS_PYRO ? PLAYER_WEAPON_PYRO : e->part == PERF_EFFECTS_AVIATOR ? PLAYER_WEAPON_AVIATOR :
           others[e->round % (sizeof(others) / sizeof(*others))];
}

static inline void perf_effects_step(PerfEffects *e, int step) {
    e->step = step;
    e->t = 0;
}

/* Forms change through the tray, as in play. rest: let go of everything and start over afterwards. */
static inline void perf_effects_input(PerfEffects *e, Player *p, PlayerInput *in, int rest, float dt) {
    int shoot = 0;
    e->t += dt;
    if (rest || p->demo || p->dead_time > 0.0f) {
        perf_effects_step(e, PERF_EFFECTS_CHANGE);
    } else if (e->step == PERF_EFFECTS_CHANGE) {
        const int form = perf_effects_form(e);
        if (p->weapon == form && !p->change) perf_effects_step(e, PERF_EFFECTS_ATTACK);
        else if (!p->change && e->t >= 0.1f) {
            int forms[PLAYER_WEAPON_COUNT];
            const int n = player_forms(p, forms), slot = form == PLAYER_WEAPON_BUSTER ? p->weapon : form;
            for (int i = 0; i < n; i++)
                if (forms[i] == slot) p->tray_index = i, in->form_apply = 1;  /* the current form returns to Beck */
            e->t = 0;
        }
    } else if (e->step == PERF_EFFECTS_ATTACK) {
        const float length = e->part == PERF_EFFECTS_OTHER ? 0.9f : e->part == PERF_EFFECTS_PYRO ? 1.0f : 1.5f;
        shoot = e->part == PERF_EFFECTS_OTHER ? fmodf(e->t, 0.3f) < 0.15f : 1;
        if (e->t >= length) {
            shoot = 0;
            perf_effects_step(e, PERF_EFFECTS_REST);
        }
    } else {
        const int recall = e->part == PERF_EFFECTS_AVIATOR;
        shoot = recall && e->t >= 0.8f && e->t < 0.85f;
        if (e->t >= (recall ? 1.6f : 0.6f)) {
            if (++e->part == PERF_EFFECTS_PARTS) e->part = 0, e->round++;
            perf_effects_step(e, PERF_EFFECTS_CHANGE);
        }
    }
    in->shoot_held = shoot;
    in->shoot_pressed = shoot && !e->held;
    e->held = shoot;
}

static inline int perf_effects_drawn(const FxDraw *draws, unsigned count, int system) {
    for (unsigned i = 0; i < count; i++)
        if (draws[i].source_system == (unsigned)system + 1 && draws[i].count) return 1;
    return 0;
}

/* After the frame's effects were built: did the blast and the wind of a held propeller get a slot and vertices?
   Returns the system that has a slot but was not drawn, else -1. */
static inline int perf_effects_observe(PerfEffects *e, const Player *p, EffectWorld *w, int blast_system, int spin_system,
                                        int spin_handle, const FxDraw *draws, unsigned draw_count, float dt) {
    PerfEffectsCount *c = &e->count;
    int undrawn = -1;
    if (player_has_event(p, PEV_BLAST)) {
        int spawned = 0;
        for (int i = 0; i < FX_MAX_INSTANCES; i++)
            spawned |= w->inst[i].alive && w->inst[i].system == blast_system && w->inst[i].age <= dt * 1.5f;
        c->blasts++;
        c->blasts_spawned += spawned;
        e->blast_frames = spawned ? 8 : 0;
    }
    if (e->blast_frames > 0) {
        if (perf_effects_drawn(draws, draw_count, blast_system)) c->blasts_drawn++, e->blast_frames = 0;
        else if (!--e->blast_frames) undrawn = blast_system;
    }
    if (p->weapon != PLAYER_WEAPON_AVIATOR || p->attack.state != ATTACK_HOVER) {
        e->hold_t = 0;
        e->hold_counted = 0;
        return undrawn;
    }
    e->hold_t += dt;
    c->blade_speed = fmaxf(c->blade_speed, p->aviator_speed);
    if (e->hold_t >= 0.5f && !e->hold_counted) {
        e->hold_counted = 1;
        c->holds++;
        const int spawned = fx_alive(w, spin_handle), drawn = perf_effects_drawn(draws, draw_count, spin_system);
        c->holds_spawned += spawned;
        c->holds_drawn += drawn;
        if (spawned && !drawn) undrawn = spin_system;
    }
    return undrawn;
}

static inline int perf_effects_missing(const PerfEffectsCount *c) {
    return c->blasts_spawned != c->blasts || c->blasts_drawn != c->blasts || c->holds_spawned != c->holds ||
           c->holds_drawn != c->holds;
}

#endif
