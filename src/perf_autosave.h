#ifndef MN9_PERF_AUTOSAVE_H
#define MN9_PERF_AUTOSAVE_H

#include "save_game.h"

static inline int perf_autosave_partial_write(const char *path, const SaveGame *save, void *context) {
    enum { PARTIAL_BYTES = 64 };
    int *injected = context;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    const int written = fwrite(save, 1, PARTIAL_BYTES, f) == PARTIAL_BYTES;
    const int closed = fclose(f) == 0;
    *injected = written && closed;
    return -1;
}

static inline int perf_autosave_check(FILE *report, const char *step, int ok) {
    fprintf(report, "%s\t%s\t0\n", step, ok ? "pass" : "fail");
    return ok;
}

static inline int perf_autosave_missing(const char *path) {
    int mode;
    return mn9_fs_mode(path, &mode) != 0 && errno == ENOENT;
}

/* dir is a newly created, empty scratch directory with a trailing slash. */
static inline int perf_autosave_run(FILE *report, const char *dir) {
    char path[512], temporary[520], backup[520];
    save_game_path(path, sizeof(path), dir, SAVE_AUTOSAVE_SLOT);
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    snprintf(backup, sizeof(backup), "%s.bak", path);
    AutoSave state = {.pending = 1};
    const SaveGame checkpoint = {.magic = {'M', 'N', '9', 'V'}, .version = SAVE_VERSION, .size = sizeof(SaveGame),
                                 .stage = STAGE_CITY, .character = PLAYER_BECK, .weapon = PLAYER_WEAPON_BUSTER,
                                 .checkpoint_volume = 7, .health = 15, .score = 4500,
                                 .y = 1200, .z = 385, .checkpoint = {1200, 385}};
    SaveGame next = checkpoint, before, loaded, installed;
    next.checkpoint_volume = 9;
    next.y = next.checkpoint[0] = 2300;
    next.health = 11;
    next.score = 6200;
    int ok = 0, injected = 0, cleaned;

    fprintf(report, "step\tstatus\trename_errno\n");
    if (!perf_autosave_check(report, "initial_checkpoint",
            save_autosave_write(&state, dir, &checkpoint) == 1 && !state.failed && !state.pending &&
            save_game_read_slot(dir, SAVE_AUTOSAVE_SLOT, &before) == 0 &&
            before.checkpoint_volume == checkpoint.checkpoint_volume)) goto cleanup;

    state.pending = 1;
    if (!perf_autosave_check(report, "partial_write_preserves_checkpoint",
            save_autosave_write_with(&state, dir, &next, perf_autosave_partial_write, &injected) == -1 &&
            injected && state.failed && !state.pending && perf_autosave_missing(temporary) &&
            perf_autosave_missing(backup) && save_game_read(path, &loaded) == 0 &&
            !memcmp(&before, &loaded, sizeof(before)))) goto cleanup;

    state.pending = 1;
    if (!perf_autosave_check(report, "retry_installs_new_checkpoint",
            save_autosave_write(&state, dir, &next) == 1 && !state.failed && !state.pending &&
            perf_autosave_missing(temporary) && perf_autosave_missing(backup) &&
            save_game_read_slot(dir, SAVE_AUTOSAVE_SLOT, &installed) == 0 &&
            installed.checkpoint_volume == next.checkpoint_volume && installed.y == next.y &&
            installed.health == next.health && installed.score == next.score)) goto cleanup;

    /* Leave the files as they would be after the old slot is moved but before the new slot is installed. */
    if (!perf_autosave_check(report, "interrupted_update_loads_backup",
            save_game_write_file(temporary, &checkpoint) == 0 && save_game_read(temporary, &before) == 0 &&
            mn9_fs_rename(path, backup) == 0 && save_game_read_slot(dir, SAVE_AUTOSAVE_SLOT, &loaded) == 0 &&
            !memcmp(&installed, &loaded, sizeof(installed)))) goto cleanup;

    const int replaced = mn9_fs_rename(temporary, backup) == 0;
    const int rename_error = replaced ? 0 : errno;
    ok = save_game_read(backup, &loaded) == 0 &&
         !memcmp(replaced ? &before : &installed, &loaded, sizeof(loaded)) &&
         (replaced ? perf_autosave_missing(temporary) :
          save_game_read(temporary, &loaded) == 0 && !memcmp(&before, &loaded, sizeof(loaded)));
    fprintf(report, "rename_over_existing\t%s\t%d\n", !ok ? "fail" : replaced ? "pass" : "not_replaced", rename_error);

cleanup:
    cleaned = mn9_fs_remove(temporary) == 0 || errno == ENOENT;
    cleaned &= mn9_fs_remove(backup) == 0 || errno == ENOENT;
    cleaned &= mn9_fs_remove(path) == 0 || errno == ENOENT;
    return perf_autosave_check(report, "cleanup", cleaned) && ok && !ferror(report);
}

#endif
