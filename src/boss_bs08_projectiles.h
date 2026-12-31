#ifndef MN9_BOSS_BS08_PROJECTILES_H
#define MN9_BOSS_BS08_PROJECTILES_H

/* Included by boss_bs08.h. MN9Bs08BitBase.RelativeLoc, in chain 0–2 / assault 3 order. */
static const float bs08_bit_offsets[8][BS08_BITS][3] = {
    {{0,-388,70}, {0,-98,200}, {0,212,10}, {0,362,250}},
    {{0,388,70}, {0,98,200}, {0,-212,10}, {0,-362,250}},
    {{0,-392,500}, {0,-2,80}, {0,288,250}, {0,478,80}},
    {{0,392,500}, {0,2,80}, {0,-288,250}, {0,-478,80}},
    {{0,-248,340}, {0,-50,20}, {0,272,100}, {0,292,450}},
    {{0,248,340}, {0,50,20}, {0,-272,100}, {0,-292,450}},
    {{0,-458,280}, {0,-458,360}, {0,-458,440}, {-1580,0,220}},
    {{0,458,280}, {0,458,360}, {0,458,440}, {-1580,0,220}},
};

static inline void bs08_fire_bit(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    const int point = d->now_point >= 1 && d->now_point <= 6 ? d->now_point : 1;
    d->bit = 1;
    d->bit_depth = d->attack_type == 4;
    d->bit_t = 0;
    const int row = d->bit_depth ? 6 + (point == 2) : point - 1;
    for (int i = 0; i < BS08_BITS; i++) {
        Bs08Bit *b = &d->bits[i];
        *b = (Bs08Bit){.alpha = 1.0f};
        for (int a = 0; a < 3; a++) {
            b->pos[a] = b->path[0][a] = d->base[a] + bs08_points[point][a];
            b->path[4][a] = d->base[a] + bs08_bit_offsets[row][i][a];
        }
        for (int k = 0; k < 3; k++) {
            float *p = b->path[k + 1];
            if (d->bit_depth && i != BS08_ASSAULT) {
                p[0] = b->path[0][0] - (240 + 60 * k);
                p[1] = b->path[0][1] + (d->base[1] - b->path[0][1]) * .2f * (k + 1);
                p[2] = b->path[0][2] + (b->path[4][2] - b->path[0][2]) * .33f * (k + 1);
            } else {
                p[0] = d->base[0] - 800 - k * (d->bit_depth ? 1000.0f / 3.0f : 200.0f);
                p[1] = k == 2 ? b->path[4][1] : d->base[1] + (float)bs08_rand(boss, 1000 - 250 * k) - (500 - 125 * k);
                p[2] = k == 2 ? b->path[4][2] : d->base[2] + (float)bs08_rand(boss, 500 - 125 * k) - (125 - 31.25f * k);
            }
        }
        for (int k = 0; k < 4; k++)
            b->duration[k] = (k == 3 ? .3f : .7f / 3) + (d->bit_depth ? 0 : ((int)bs08_rand(boss, 15) - 7) * .01f);
    }
    d->sounds |= 32;
}

static inline void bs08_move_bits(Bs08Data *d, float dt) {
    if (!d->bit) return;
    d->bit_t += dt;
    for (int i = 0; i < BS08_BITS; i++) {
        Bs08Bit *b = &d->bits[i];
        const float arrive = b->duration[0] + b->duration[1] + b->duration[2];
        const float restore = d->bit_depth && i == BS08_ASSAULT ? 0 : fmaxf(0, d->bit_t - arrive);
        b->alpha = fminf(1, fmaxf(.2f, 1 - 10 * fminf(d->bit_t, arrive)) + 10 * restore);
        b->reaction = fmaxf(0, b->reaction - dt);
        float t = d->bit_t;
        int leg = 0;
        while (leg < 3 && t >= b->duration[leg]) t -= b->duration[leg++];
        if (leg == 3) t -= BS08_BIT_LAST_WAIT;
        b->settled = leg == 3 && t + 1e-6f >= b->duration[leg];
        const float progress = b->settled ? 1 : fmaxf(0, t) / b->duration[leg];
        for (int a = 0; a < 3; a++)
            b->pos[a] = b->path[leg][a] + (b->path[leg + 1][a] - b->path[leg][a]) * progress * progress;
    }
}

static inline void bs08_mix(float out[3], const float a[3], const float b[3], float t) {
    for (int k = 0; k < 3; k++) out[k] = a[k] + (b[k] - a[k]) * t;
}

static inline int bs08_direction(float out[3], const float from[3], const float to[3], int planar) {
    float v[3] = {planar ? 0 : to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len <= 1e-5f) return 0;
    for (int a = 0; a < 3; a++) out[a] = v[a] / len;
    return 1;
}

static inline void bs08_player_center(const Player *p, float out[3]) {
    out[0] = p->plane_x;
    out[1] = p->y;
    out[2] = p->z + 64;
}

#define BS08_NO_HIT 2.0f  /* segment fractions only lie in [0,1] */

/* Clip a parametric segment to one slab. Intersect in 3D before using any gameplay-plane query. */
static inline int bs08_slab(float from, float to, float low, float high, float *enter, float *leave) {
    const float d = to - from;
    if (fabsf(d) < 1e-6f) return from >= low && from <= high;
    const float a = (low - from) / d, b = (high - from) / d;
    *enter = fmaxf(*enter, fminf(a, b));
    *leave = fminf(*leave, fmaxf(a, b));
    return *enter <= *leave;
}

/* Both the relay's cylinder and the shell's cylinder contribute to the contact bounds. */
static inline float bs08_bit_hit(const float from[3], const float to[3], const float center[3]) {
    const float x = from[0] - center[0], y = from[1] - center[1], dx = to[0] - from[0], dy = to[1] - from[1];
    const float r = 5 + BS08_SHELL_RADIUS, a = dx * dx + dy * dy, b = x * dx + y * dy, c = x * x + y * y - r * r;
    float enter = 0, leave = 1;
    if (a > 1e-8f) {
        const float disc = b * b - a * c;
        if (disc < 0) return BS08_NO_HIT;
        const float root = sqrtf(disc);
        enter = fmaxf(enter, (-b - root) / a);
        leave = fminf(leave, (-b + root) / a);
    } else if (c > 0) return BS08_NO_HIT;
    return enter <= leave && bs08_slab(from[2], to[2], center[2] - r, center[2] + r, &enter, &leave) ? enter : BS08_NO_HIT;
}

static inline float bs08_player_hit(const float from[3], const float to[3], float plane, const float box[4]) {
    float enter = 0, leave = 1;
    const float r = BS08_SHELL_RADIUS, depth = BS08_PLANE_HALF + r;
    if (!bs08_slab(from[0], to[0], plane - depth, plane + depth, &enter, &leave) ||
        !bs08_slab(from[1], to[1], box[0] - r, box[2] + r, &enter, &leave) ||
        !bs08_slab(from[2], to[2], box[1] - r, box[3] + r, &enter, &leave)) return BS08_NO_HIT;
    return enter;
}

/* The port's level collision is a Y/Z slice. Never project a whole off-plane segment onto it. */
static inline float bs08_world_hit(const BossBs05 *boss, const Player *p, const float from[3], const float to[3],
                                   int world_after_depth) {
    if (!boss->level) return BS08_NO_HIT;
    const float plane = p->plane_x, depth = BS08_PLANE_HALF + BS08_SHELL_RADIUS;
    float enter = 0, leave = 1, start[3], end[3];
    const float near_x = world_after_depth ? plane + BS08_PLANE_HALF : plane - depth;
    if (!bs08_slab(from[0], to[0], near_x, plane + depth, &enter, &leave)) return BS08_NO_HIT;
    bs08_mix(start, from, to, enter);
    bs08_mix(end, from, to, leave);
    if (!collide_line(&p->grid, boss->level, start[1], start[2], end[1], end[2])) return BS08_NO_HIT;
    for (int j = 0; j < 12; j++) {
        const float mid = (enter + leave) * .5f;
        bs08_mix(end, from, to, mid);
        if (collide_line(&p->grid, boss->level, start[1], start[2], end[1], end[2])) leave = mid;
        else enter = mid;
    }
    return leave;
}

/* Also usable for a decoy's warning: return the endpoint of a tracking line without spawning a shot. */
static inline void bs08_aim_segment(const BossBs05 *boss, const Player *p, const float from[3], int depth, float to[3]) {
    bs08_player_center(p, to);
    if (!depth) {
        const float hit = bs08_world_hit(boss, p, from, to, 0);
        if (hit <= 1) bs08_mix(to, from, to, hit);
    }
}

static inline void bs08_track_assault(BossBs05 *boss, const Player *p) {
    Bs08Data *d = &boss->d8;
    memcpy(d->aim_from, d->bits[BS08_ASSAULT].pos, sizeof(d->aim_from));
    bs08_aim_segment(boss, p, d->aim_from, d->bit_depth, d->aim_to);
}

static inline int bs08_fire_frame(const BossBs05 *boss, float from[3], float heading[3]);

static inline void bs08_start_warning(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    Bs08Warning *w = &d->warning;
    *w = (Bs08Warning){.active = 1, .delay = .1f, .next_bit = d->bit_depth ? BS08_ASSAULT : 0, .points = 1, .fx = w->fx};
    bs08_fire_frame(boss, w->pos, w->dir);
    bs08_direction(w->dir, w->pos, d->bits[w->next_bit].pos, 0);
    memcpy(w->path[0], w->pos, sizeof(w->pos));
    d->sounds |= 64;
}

static inline void bs08_stop_warning(Bs08Data *d) {
    if (d->warning.active) d->sounds |= 128;
    d->warning.active = 0;
}

static inline void bs08_kill_attack(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    bs08_stop_warning(d);
    if (d->bit && d->bits[BS08_ASSAULT].settled) d->sounds |= 1u << 10;
    d->bit = d->assault_aim = 0;
    for (int i = 0; i < BS08_SHELLS; i++) d->shells[i].next_bit = -1;
}

static inline int bs08_fire(BossBs05 *boss, const Player *p) {
    Bs08Data *d = &boss->d8;
    const int depth = d->attack_type == 4, mad = d->attack_type == 1 || d->attack_type == 3;
    for (int i = 0; i < BS08_SHELLS; i++) if (!d->shells[i].kind) {
        Bs08Shell *s = &d->shells[i];
        *s = (Bs08Shell){.kind = mad ? BS08_SHELL_MAD : BS08_SHELL_NORMAL, .life = 5,
                         .speed = mad ? BS08_MAD_SPEED : BS08_BULLET_SPEED, .depth = depth,
                         .next_bit = d->bit && d->attack_type >= 2 ? (depth ? BS08_ASSAULT : 0) : -1,
                         .reflections = depth ? 3 : 0, .fx = -abs(s->fx)};
        const int socket = bs08_fire_frame(boss, s->pos, s->dir);
        if (s->next_bit >= 0) bs08_direction(s->dir, s->pos, d->bits[s->next_bit].pos, 0);
        else if (!socket && d->attack_type <= 1) {
            float aim[3];  /* Old exports without a playable rig still have a usable direct shot. */
            bs08_player_center(p, aim);
            bs08_direction(s->dir, s->pos, aim, 1);
        }
        d->sounds |= 16;
        return i;
    }
    return -1;
}

static inline void bs08_end_at(float out[3], const float from[3], const float dir[3], float distance) {
    for (int a = 0; a < 3; a++) out[a] = from[a] + dir[a] * distance;
}

static inline void bs08_step_warning(BossBs05 *boss, const Player *p, float dt) {
    Bs08Data *d = &boss->d8;
    Bs08Warning *w = &d->warning;
    if (!w->active || w->stopped) return;
    const float wait = fminf(w->delay, dt);
    w->delay -= wait;
    float distance = (dt - wait) * BS08_LINE_SPEED;
    while (distance > 0 && !w->stopped) {
        float to[3];
        bs08_end_at(to, w->pos, w->dir, distance);
        Bs08Bit *bit = &d->bits[w->next_bit];
        const float hit = bs08_bit_hit(w->pos, to, bit->pos);
        const float wall = d->bit_depth ? BS08_NO_HIT : bs08_world_hit(boss, p, w->pos, to, 0);
        if (hit > 1 || wall < hit) {
            bs08_mix(w->pos, w->pos, to, fminf(1, wall));
            w->stopped = wall <= 1;
            break;
        }
        bs08_mix(w->pos, w->pos, to, hit);
        memcpy(w->path[w->points++], w->pos, sizeof(w->pos));
        bit->reaction = 1.0f / 3;
        distance *= 1 - hit;
        if (w->next_bit == BS08_ASSAULT) {
            w->stopped = d->assault_aim = 1;
            bs08_track_assault(boss, p);
        } else {
            bs08_direction(w->dir, w->pos, d->bits[++w->next_bit].pos, 1);
        }
    }
}

static inline void bs08_impact(Bs08Data *d, int kind, const float pos[3]) {
    if (d->impact_count >= BS08_IMPACTS) return;
    Bs08Impact *impact = &d->impacts[d->impact_count++];
    impact->kind = kind;
    memcpy(impact->pos, pos, sizeof(impact->pos));
}

static inline void bs08_step_shells(BossBs05 *boss, Player *p, float dt) {
    Bs08Data *d = &boss->d8;
    float body[4], slash[4];
    player_box(p, body);
    const int deflect = player_attack_reflects(p) && player_attack_box(p, slash);
    for (int i = 0; i < BS08_SHELLS; i++) {
        Bs08Shell *s = &d->shells[i];
        if (!s->kind) continue;
        float distance = fminf(dt, s->life) * s->speed;
        s->life -= dt;
        while (distance > 0 && s->kind) {
            float to[3];
            bs08_end_at(to, s->pos, s->dir, distance);
            const int next = d->bit ? s->next_bit : -1;
            const float bit = next < 0 ? BS08_NO_HIT : bs08_bit_hit(s->pos, to, d->bits[next].pos);
            const float wall = s->depth && (next >= 0 || (s->kind == BS08_SHELL_NORMAL && s->dir[0] <= 0))
                                   ? BS08_NO_HIT : bs08_world_hit(boss, p, s->pos, to, s->depth);
            const float player = p->dead_time <= 0 && !p->hidden ? bs08_player_hit(s->pos, to, p->plane_x, body) : BS08_NO_HIT;
            const float shield = deflect ? bs08_player_hit(s->pos, to, p->plane_x, slash) : BS08_NO_HIT;
            const float hit = fminf(fminf(bit, wall), fminf(player, shield));
            bs08_mix(s->pos, s->pos, to, fminf(hit, 1));
            if (hit > 1) break;
            distance *= 1 - hit;
            if (hit == bit && s->reflections < BS08_BITS) {
                d->bits[next].reaction = 1.0f / 3;
                s->reflections++;
                bs08_impact(d, next == BS08_ASSAULT ? BS08_IMPACT_ASSAULT : BS08_IMPACT_CHAIN, s->pos);
                if (next != BS08_ASSAULT) {
                    s->next_bit = next + 1;
                    bs08_direction(s->dir, s->pos, d->bits[s->next_bit].pos, 1);
                } else {
                    s->next_bit = -1;
                    if (!d->assault_aim || !bs08_direction(s->dir, d->aim_from, d->aim_to, 0)) {
                        float aim[3];
                        bs08_player_center(p, aim);
                        bs08_direction(s->dir, s->pos, aim, 0);
                    }
                }
            } else {
                if (hit == player && player < shield && player < wall && player_vulnerable(p)) {
                    const int health = p->health, mad = s->kind == BS08_SHELL_MAD;
                    player_hurt_combat_at(p, mad ? 2 : 4, s->pos[1], s->pos[2]);
                    if (mad && p->health < health && p->dead_time <= 0 && p->xel_time[ACXEL_ARMOR] <= 0)
                        p->confused = BS08_CONFUSE_TIME;
                }
                bs08_impact(d, BS08_IMPACT_HIT, s->pos);
                s->kind = 0;
            }
        }
        if (s->life <= 0) s->kind = 0;
    }
}

static inline void bs08_projectiles(BossBs05 *boss, Player *p, float dt) {
    Bs08Data *d = &boss->d8;
    const int settled = d->bits[BS08_ASSAULT].settled;
    bs08_move_bits(d, dt);
    if (d->bit && !settled && d->bits[BS08_ASSAULT].settled) d->sounds |= 1u << 9;
    if (d->assault_aim) bs08_track_assault(boss, p);
    bs08_step_warning(boss, p, dt);
    bs08_step_shells(boss, p, dt);
}

#endif
