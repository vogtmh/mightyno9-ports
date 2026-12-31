#include <assert.h>
#include <stdio.h>
#include "player.h"
#include "street_lights.h"
#include "viewer.h"

/* Sorted triangle keys of one batch in a list of light draws. */
static unsigned batch_triangles(const LevelLightDraw *draws, unsigned count, const uint16_t *indices, unsigned base,
                                uint32_t batch, uint64_t *keys) {
    unsigned n = 0;
    for (unsigned d = 0; d < count; d++) {
        if (draws[d].batch != batch) continue;
        for (uint32_t t = 0; t < draws[d].count; t += 3) {
            const uint16_t *tri = indices + draws[d].first - base + t;
            keys[n++] = (uint64_t)tri[0] | (uint64_t)tri[1] << 16 | (uint64_t)tri[2] << 32;
        }
    }
    qsort(keys, n, sizeof(*keys), street_light_compare_u64);
    return n;
}

/* MN9Y: at a lit curve key every twinned batch shows the twin baked for it, at 0 its own lightmap again. */
static void twin_test(Level *lv) {
    if (!lv->twin_count) return;
    for (uint32_t i = 0; i < lv->twin_count; i++) {
        const LevelTwin *t = &lv->twins[i];
        assert(lv->textures[t->lightmap].format == lv->textures[lv->twin_base[i].lightmap].format);
        if (i && lv->twins[i - 1].batch == t->batch) assert(lv->twins[i - 1].level < t->level);
    }
    unsigned lit = 0;
    for (int step = 0; step < 150; step++) {
        const float time = (float)step * 0.01f + 0.005f;
        level_twins_update(lv, time);
        for (uint32_t i = 0; i < lv->twin_count; i++) {
            const LevelTwin *t = &lv->twins[i];
            const float v = level_curve_eval(lv, t->curve, time);
            if (fabsf(v - t->level) < 1e-3f) assert(lv->batches[t->batch].lightmap == t->lightmap), lit++;
            if (v == 0.0f) assert(lv->batches[t->batch].lightmap == lv->twin_base[i].lightmap);
        }
    }
    level_twins_update(lv, 1.4f);
    printf("lightmap twins: %u, %u lit checks\n", lv->twin_count, lit);
    assert(lit > 0);
}

static void light_merge_test(const Level *lv) {
    StreetLightMerge merge;
    assert(street_light_merge(lv, &merge) == 0);
    if (!merge.pair_count) {
        puts("paired lights: none (baked as lightmap twins)");
        return;
    }
    static uint64_t a[65536], b[65536], merged[65536], expected[131072];
    unsigned separate = 0, together = 0;
    for (uint32_t p = 0; p < merge.pair_count; p++) {
        const StreetLightPair *pair = &merge.pairs[p];
        const LevelLight *la = &lv->lights[pair->light], *lb = &lv->lights[pair->light + 1];
        assert(street_light_pairable(la, lb));
        for (uint32_t batch = 0; batch < lv->batch_count; batch++) {
            const unsigned na = batch_triangles(lv->light_draws + la->first_draw, la->draw_count, lv->light_indices, 0, batch, a);
            const unsigned nb = batch_triangles(lv->light_draws + lb->first_draw, lb->draw_count, lv->light_indices, 0, batch, b);
            const unsigned nm = batch_triangles(merge.draws + pair->first_draw, pair->draw_count, merge.indices,
                                                lv->light_index_count, batch, merged);
            unsigned ne = 0;
            for (unsigned k = 0; k < na; k++) expected[ne++] = a[k];
            for (unsigned k = 0; k < nb; k++) expected[ne++] = b[k];
            qsort(expected, ne, sizeof(*expected), street_light_compare_u64);
            unsigned unique = 0;
            for (unsigned k = 0; k < ne; k++)
                if (!k || expected[k] != expected[k - 1]) expected[unique++] = expected[k];
            assert(nm == unique && !memcmp(merged, expected, unique * sizeof(*merged)));
            separate += na + nb;
            together += nm;
        }
        for (uint32_t d = 0; d < pair->draw_count; d++) assert(merge.draws[pair->first_draw + d].first >= lv->light_index_count);
    }
    printf("paired lights: %u pairs, %u triangles in one pass instead of %u in two\n", merge.pair_count, together, separate);
    /* Pair mesh: every merged index has its own vertex copy with the triangle's unit normal. */
    assert(street_light_pair_mesh(lv, &merge) == 0 && merge.vertices && merge.max_draw > 0 && merge.max_draw <= 65535);
    for (uint32_t i = 0; i < merge.draw_count; i++) {
        const LevelLightDraw *d = &merge.draws[i];
        const uint32_t first = d->first - lv->light_index_count;
        const LevelVertex *base = lv->vertices + lv->batches[d->batch].first_vertex;
        for (uint32_t k = 0; k < d->count; k++) {
            const StreetLightVertex *v = &merge.vertices[first + k];
            assert(!memcmp(v->pos, base[merge.indices[first + k]].pos, sizeof(v->pos)));
            const float len = v->normal[0] * v->normal[0] + v->normal[1] * v->normal[1] + v->normal[2] * v->normal[2];
            assert(len == 0.0f || fabsf(len - 1.0f) < 1e-4f);
            assert(!memcmp(v->normal, merge.vertices[first + k - k % 3].normal, sizeof(v->normal)));
        }
    }
    street_light_merge_free(&merge);
}

int main(int argc, char **argv) {
    assert(argc==2);
    Level lv; Player p; char error[256];
    assert(level_load(&lv,argv[1],error,sizeof(error))==0);
    /* The reference cinematic moves Beck; camera calibration must not move our spawn. */
    assert(lv.spawns[0][1]==3456 && lv.spawns[0][2]==80);
    for(int mode=0;mode<3;mode++) {
        player_init(&p,&lv,NULL,0);
        for(int f=0;f<300;f++) {
            PlayerInput in={.move=-1,.dash_pressed=mode==1&&f%30==0,
                .dash_held=mode==1,.jump_pressed=mode==2&&f%60==0,.jump_held=mode==2};
            player_update(&p,&lv,NULL,&in,1.0f/60);
            /* BlockingVolume_8: right face 2746+250, plus Beck radius 34. */
            assert(p.y>=3029.9f);
        }
        printf("mode %d stops at y %.3f\n",mode,p.y);
        player_free(&p);
    }
    Camera c={.tutorial_limits=1};
    camera_follow(&c,lv.plane_x,3456,0,1,10);
    const float start=c.pos[1];
    assert(fabsf(start-TUTORIAL_CAMERA_LEFT)<0.05f);
    assert(fabsf(c.pos[0]+2100-lv.plane_x)<0.05f);
    assert(fabsf(c.pos[2]-390)<0.05f);
    for(int f=0;f<180;f++) {
        const float y=fmaxf(3030,3456-f*500.0f/60);
        camera_follow(&c,lv.plane_x,y,0,-1,1.0f/60);
        assert(fabsf(c.pos[1]-start)<0.05f);
    }
    /* Moving forward eventually releases the clamp; returning settles at it
       without a cut. Facing left never shifts the resting entrance view. */
    for(int f=0;f<180;f++)camera_follow(&c,lv.plane_x,4500,0,1,1.0f/60);
    assert(c.pos[1]>start+500);
    for(int f=0;f<240;f++) {
        const float previous=c.pos[1];
        camera_follow(&c,lv.plane_x,3030,0,-1,1.0f/60);
        assert(c.pos[1]>=start-0.05f);
        assert(fabsf(c.pos[1]-previous)<=PLAY_CAMERA_MAX_SPEED/60+0.05f);
    }
    assert(fabsf(c.pos[1]-start)<0.1f);
    puts("entrance wall and stationary left camera passed");
    /* Cluster pre-culling keeps every batch the exact per-batch test keeps, from play and rotated cameras. */
    assert(lv.clusters && lv.cluster_count > 0);
    unsigned long candidates = 0, visible = 0;
    for (int k = 0; k < 600; k++) {
        Camera view_cam = {.pos = {lv.plane_x - 2100.0f, 3000.0f + (float)k * 105.0f, 390.0f + (float)(k % 5) * 200.0f},
                           .pitch = PLAY_CAMERA_PITCH};
        if (k % 3 == 1) { view_cam.yaw = (float)(k % 17) * 0.37f; view_cam.pitch = (float)(k % 7) * 0.1f - 0.3f; }
        if (k % 3 == 2) view_cam.draw_distance = 6000.0f;
        View view;
        camera_view(&view_cam, &view);
        assert(view_mark_clusters(&view, &view_cam, &lv));
        for (uint32_t i = 0; i < lv.batch_count; i++) {
            const int marked = lv.cluster_bits[i >> 5] >> (i & 31) & 1u;
            candidates += marked;
            if (!view_batch_visible(&view, &view_cam, &lv, i)) continue;
            visible++;
            assert(marked);
        }
    }
    printf("cluster culling: %u clusters, %lu candidates for %lu visible of %lu batch tests\n", lv.cluster_count,
           candidates, visible, 600ul * lv.batch_count);
    light_merge_test(&lv);
    twin_test(&lv);
    level_free(&lv);
    return 0;
}