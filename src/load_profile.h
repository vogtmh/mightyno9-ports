#ifndef MN9_LOAD_PROFILE_H
#define MN9_LOAD_PROFILE_H
/* Where a stage load's time goes (the stage loading time test). Every moment belongs to one phase (what is being
   loaded) and one kind of work, the innermost load_profile_enter, so the table always adds up to the total. The game
   defines MN9_LOAD_PROFILE and g_load_profile; elsewhere the hooks are empty. Costs one branch while no test runs. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { LOAD_PHASE_HUB, LOAD_PHASE_GAME_SOUND, LOAD_PHASE_LEVEL, LOAD_PHASE_STAGE_SOUND, LOAD_PHASE_STAGE_DATA,
       LOAD_PHASE_ACTORS, LOAD_PHASE_UI, LOAD_PHASE_EFFECTS, LOAD_PHASE_ENEMIES, LOAD_PHASE_BOSS_ROOM,
       LOAD_PHASE_SHADERS, LOAD_PHASE_SETUP, LOAD_PHASE_FIRST_FRAME, LOAD_PHASES };
static const char *const LOAD_PHASE_NAMES[LOAD_PHASES] = {
    "leave_hub", "game_sound", "level", "stage_sound", "stage_data", "player_boss_props", "ui", "effects",
    "enemies_objects", "boss_room_results", "shaders", "setup", "first_frame"};

/* LOAD_CPU: everything without a hook of its own (parsing, geometry copies, shader patching, freeing). */
enum { LOAD_CPU, LOAD_OPEN, LOAD_READ, LOAD_UNPACK, LOAD_TEXTURES, LOAD_GPU_MEMORY, LOAD_SOUND, LOAD_LOG, LOAD_KINDS };
static const char *const LOAD_KIND_NAMES[LOAD_KINDS] = {
    "other_cpu", "find_open", "card_read", "unpack", "textures", "gpu_memory", "sound_decode", "log"};

#define LOAD_PROFILE_FILES 192

typedef struct {
    char path[80];
    uint32_t stored, size;  /* bytes on the card / unpacked */
    uint64_t read_us, unpack_us;
} LoadFile;

typedef struct {
    uint64_t (*clock)(void);  /* microseconds; 0 from any thread but the loading one. NULL: not measuring */
    int phase, kind;
    uint64_t last, us[LOAD_PHASES][LOAD_KINDS];
    unsigned file_count, files_lost;
    LoadFile files[LOAD_PROFILE_FILES];
} LoadProfile;

static inline uint64_t load_profile_sum(const LoadProfile *p, int phase, int kind) {  /* -1: all */
    uint64_t sum = 0;
    for (int i = 0; i < LOAD_PHASES; i++)
        for (int k = 0; k < LOAD_KINDS; k++)
            if ((phase < 0 || i == phase) && (kind < 0 || k == kind)) sum += p->us[i][k];
    return sum;
}

#ifdef MN9_LOAD_PROFILE
extern LoadProfile g_load_profile;

/* Books the time since the last change; 0 when this thread is not being measured. */
static inline int load_profile_tick(void) {
    LoadProfile *p = &g_load_profile;
    uint64_t (*const clock)(void) = __atomic_load_n(&p->clock, __ATOMIC_RELAXED);
    const uint64_t now = clock ? clock() : 0;
    if (!now) return 0;
    p->us[p->phase][p->kind] += now - p->last;
    p->last = now;
    return 1;
}

static inline void load_profile_begin(uint64_t (*clock)(void)) {
    memset(&g_load_profile, 0, sizeof(g_load_profile));
    g_load_profile.last = clock();
    __atomic_store_n(&g_load_profile.clock, clock, __ATOMIC_RELAXED);
}

static inline void load_profile_end(void) {
    load_profile_tick();
    __atomic_store_n(&g_load_profile.clock, NULL, __ATOMIC_RELAXED);
}

static inline void load_profile_phase(int phase) {
    if (load_profile_tick()) g_load_profile.phase = phase;
}

/* Returns what load_profile_leave needs to go back to the enclosing work. */
static inline int load_profile_enter(int kind) {
    if (!load_profile_tick()) return -1;
    const int outer = g_load_profile.kind;
    g_load_profile.kind = kind;
    return outer;
}

static inline void load_profile_leave(int outer) {
    if (outer >= 0 && load_profile_tick()) g_load_profile.kind = outer;
}

static inline LoadFile *load_profile_file(const char *path, uint32_t stored) {
    LoadProfile *p = &g_load_profile;
    if (!load_profile_tick()) return NULL;
    if (p->file_count == LOAD_PROFILE_FILES) {
        p->files_lost++;
        return NULL;
    }
    LoadFile *f = &p->files[p->file_count++];
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->stored = stored;
    f->read_us = load_profile_sum(p, -1, LOAD_READ);
    f->unpack_us = load_profile_sum(p, -1, LOAD_UNPACK);
    return f;
}

static inline void load_profile_file_end(LoadFile *f, uint32_t size) {
    if (!f) return;
    load_profile_tick();
    f->size = size;
    f->read_us = load_profile_sum(&g_load_profile, -1, LOAD_READ) - f->read_us;
    f->unpack_us = load_profile_sum(&g_load_profile, -1, LOAD_UNPACK) - f->unpack_us;
}
#else
static inline void load_profile_phase(int phase) { (void)phase; }
static inline int load_profile_enter(int kind) { (void)kind; return -1; }
static inline void load_profile_leave(int outer) { (void)outer; }
static inline LoadFile *load_profile_file(const char *path, uint32_t stored) { (void)path; (void)stored; return NULL; }
static inline void load_profile_file_end(LoadFile *f, uint32_t size) { (void)f; (void)size; }
#endif

/* ---- Report ---- */

static inline void load_report_kinds(FILE *f, const LoadProfile *p, int phase) {
    for (int k = 0; k < LOAD_KINDS; k++) fprintf(f, "\t%.1f", (double)load_profile_sum(p, phase, k) / 1e3);
}

static inline void load_report_header(FILE *f) {
    fprintf(f, "# Times in ms. The kinds of a row add up to its total.\n# T\tstage\tround\ttotal");
    for (int k = 0; k < LOAD_KINDS; k++) fprintf(f, "\t%s", LOAD_KIND_NAMES[k]);
    fprintf(f, "\tfiles\tstored_mib\tunpacked_mib\tread_mib_s\n# P\tstage\tround\tphase\ttotal");
    for (int k = 0; k < LOAD_KINDS; k++) fprintf(f, "\t%s", LOAD_KIND_NAMES[k]);
    fprintf(f, "\n# F\tstage\tround\tfile\tstored_kib\tunpacked_kib\tcard_read\tunpack\n");
}

static inline void load_report_stage(FILE *f, const LoadProfile *p, const char *stage, int round) {
    double stored = 0, size = 0;
    for (unsigned i = 0; i < p->file_count; i++) stored += p->files[i].stored, size += p->files[i].size;
    const double read_s = (double)load_profile_sum(p, -1, LOAD_READ) / 1e6;
    fprintf(f, "T\t%s\t%d\t%.1f", stage, round, (double)load_profile_sum(p, -1, -1) / 1e3);
    load_report_kinds(f, p, -1);
    fprintf(f, "\t%u\t%.2f\t%.2f\t%.1f\n", p->file_count, stored / 1048576, size / 1048576,
            read_s > 0 ? stored / 1048576 / read_s : 0);
    for (int i = 0; i < LOAD_PHASES; i++) {
        fprintf(f, "P\t%s\t%d\t%s\t%.1f", stage, round, LOAD_PHASE_NAMES[i], (double)load_profile_sum(p, i, -1) / 1e3);
        load_report_kinds(f, p, i);
        fprintf(f, "\n");
    }
    for (unsigned i = 0; i < p->file_count; i++) {
        const LoadFile *file = &p->files[i];
        fprintf(f, "F\t%s\t%d\t%s\t%.1f\t%.1f\t%.1f\t%.1f\n", stage, round, file->path, file->stored / 1024.0,
                file->size / 1024.0, (double)file->read_us / 1e3, (double)file->unpack_us / 1e3);
    }
    if (p->files_lost) fprintf(f, "# %s: %u more files not listed\n", stage, p->files_lost);
}

/* sum: the times of `loads` loads added up. */
static inline void load_report_summary(FILE *f, const LoadProfile *sum, int loads) {
    const double total = (double)load_profile_sum(sum, -1, -1);
    if (loads < 1 || total <= 0) return;
    fprintf(f, "# Summary: %d loads, mean %.2f s\n# By kind:", loads, total / loads / 1e6);
    for (int k = 0; k < LOAD_KINDS; k++)
        fprintf(f, " %s %.0f%%", LOAD_KIND_NAMES[k], 100 * (double)load_profile_sum(sum, -1, k) / total);
    fprintf(f, "\n# By phase:");
    for (int i = 0; i < LOAD_PHASES; i++)
        fprintf(f, " %s %.0f%%", LOAD_PHASE_NAMES[i], 100 * (double)load_profile_sum(sum, i, -1) / total);
    fprintf(f, "\n");
}

#endif
