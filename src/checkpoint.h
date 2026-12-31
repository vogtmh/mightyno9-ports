#ifndef MN9_CHECKPOINT_H
#define MN9_CHECKPOINT_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "particles.h"

/* A same-scene snapshot only. Registered addresses (and borrowed pointers within
   them) must stay live and at the same address until the next level load. No file
   format, mixer decoders, GPU resources, or owning scene pointers belong here. */
typedef struct {
    void *live;
    size_t size;
} CheckpointRegion;

typedef struct {
    CheckpointRegion *regions;
    size_t count, region_capacity;
    unsigned char *data;
    size_t used, capacity;
    int ready, failed;
} Checkpoint;

static inline void checkpoint_clear(Checkpoint *c) {
    free(c->regions);
    free(c->data);
    *c = (Checkpoint){0};
}

static inline void checkpoint_begin(Checkpoint *c) {
    c->count = c->used = 0;
    c->ready = c->failed = 0;
}

static inline void checkpoint_add(Checkpoint *c, void *live, size_t size) {
    if (!size || !live || c->failed) return;
    if (size > SIZE_MAX - c->used) {
        c->failed = 1;
        return;
    }
    if (c->count == c->region_capacity) {
        const size_t n = c->region_capacity ? c->region_capacity * 2 : 128;
        CheckpointRegion *grown = realloc(c->regions, n * sizeof(*grown));
        if (!grown) { c->failed = 1; return; }
        c->regions = grown;
        c->region_capacity = n;
    }
    const size_t end = c->used + size;
    if (end > c->capacity) {
        const size_t n = c->capacity <= SIZE_MAX / 2 && end < c->capacity * 2 ? c->capacity * 2 : end;
        unsigned char *grown = realloc(c->data, n);
        if (!grown) { c->failed = 1; return; }
        c->data = grown;
        c->capacity = n;
    }
    memcpy(c->data + c->used, live, size);
    c->used = end;
    c->regions[c->count++] = (CheckpointRegion){live, size};
}

static inline int checkpoint_finish(Checkpoint *c) {
    return c->ready = !c->failed && c->count != 0;
}

static inline int checkpoint_restore(const Checkpoint *c) {
    if (!c->ready) return 0;
    size_t offset = 0;
    for (size_t i = 0; i < c->count; i++) {
        const CheckpointRegion *r = &c->regions[i];
        memcpy(r->live, c->data + offset, r->size);
        offset += r->size;
    }
    return 1;
}

/* Keep slot generations and live particles along with their owners' handles,
   without copying space reserved for the worst-case particle count. */
static inline void checkpoint_effects(Checkpoint *c, EffectWorld *w) {
    checkpoint_add(c, &w->rng, sizeof(w->rng));
    for (unsigned i = 0; i < FX_MAX_INSTANCES; i++) {
        FxInstance *in = &w->inst[i];
        checkpoint_add(c, in, offsetof(FxInstance, em));
        if (!in->alive) continue;
        for (unsigned e = 0; e < FX_MAX_EMITTERS; e++) {
            FxEmitterState *em = &in->em[e];
            checkpoint_add(c, em, offsetof(FxEmitterState, p) + em->count * sizeof(*em->p));
        }
    }
}

#endif
