/* The loading time breakdown: every moment is booked once, file reads are split, other threads don't count. */
#include <assert.h>
#include <stdlib.h>

#include "file_io.h"

LoadProfile g_load_profile;
static uint64_t now;
static int other_thread;
static uint64_t fake_clock(void) { return other_thread ? 0 : (now += 10); }

int main(int argc, char **argv) {
    assert(argc == 3);
    LoadProfile *p = &g_load_profile;
    size_t size;
    /* Not measuring: nothing is recorded. */
    free(file_read_all(argv[1], &size));
    assert(!p->file_count && !load_profile_sum(p, -1, -1));

    now = 1000;
    load_profile_begin(fake_clock);
    const uint64_t started = now;
    load_profile_phase(LOAD_PHASE_LEVEL);
    const int outer = load_profile_enter(LOAD_TEXTURES);
    now += 500;
    const int inner = load_profile_enter(LOAD_GPU_MEMORY);
    now += 200;
    load_profile_leave(inner);
    other_thread = 1;
    load_profile_phase(LOAD_PHASE_UI);
    const int ignored = load_profile_enter(LOAD_SOUND);
    assert(ignored < 0);
    load_profile_leave(ignored);
    assert(!file_read_all("/nonexistent", &size) && !p->file_count);
    other_thread = 0;
    load_profile_leave(outer);
    assert(p->phase == LOAD_PHASE_LEVEL && p->kind == LOAD_CPU);
    assert(p->us[LOAD_PHASE_LEVEL][LOAD_TEXTURES] >= 500 && p->us[LOAD_PHASE_LEVEL][LOAD_TEXTURES] < 600);
    assert(p->us[LOAD_PHASE_LEVEL][LOAD_GPU_MEMORY] >= 200 && p->us[LOAD_PHASE_LEVEL][LOAD_GPU_MEMORY] < 300);

    /* argv[1]: a plain file, argv[2]: the same as an LZ4 frame. */
    load_profile_phase(LOAD_PHASE_ACTORS);
    free(file_read_all(argv[1], &size));
    size_t unpacked;
    free(file_read_all(argv[2], &unpacked));
    assert(p->file_count == 2 && unpacked == size);
    assert(p->files[0].size == size && p->files[0].stored == size && p->files[0].read_us && !p->files[0].unpack_us);
    assert(p->files[1].size == size && p->files[1].stored < size && p->files[1].read_us && p->files[1].unpack_us);
    assert(p->files[0].read_us + p->files[1].read_us == load_profile_sum(p, LOAD_PHASE_ACTORS, LOAD_READ));

    load_profile_end();
    assert(load_profile_sum(p, -1, -1) == now - started);  /* nothing lost, nothing twice */
    const uint64_t total = load_profile_sum(p, -1, -1);
    now += 1000;
    load_profile_phase(LOAD_PHASE_UI);
    assert(load_profile_sum(p, -1, -1) == total);
    return 0;
}
