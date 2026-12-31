/* level_release_geometry: every MN9L level under the given directories keeps its runtime arrays (outside the file
   blob, unchanged) once the file and its GPU-only data are freed. ASan catches any array left in the blob.
   character_release_textures: every MN9C model keeps everything but its texture data. */
#include "character.h"
#include "level.h"

#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static unsigned levels, characters;
static size_t released, released_textures;

static uint64_t fnv(uint64_t h, const void *data, size_t n) {
    const uint8_t *p = data;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

static uint64_t runtime_hash(const Level *level) {
    uint64_t h = 0xcbf29ce484222325ull;
#define HASH(field, bytes) if (level->field) h = fnv(h, level->field, bytes);
    LEVEL_RUNTIME_ARRAYS(HASH, level)
#undef HASH
    for (uint32_t m = 0; m < level->mover_count; m++) {
        h = fnv(h, level->movers[m].batches, (size_t)level->movers[m].batch_count * 4);
        h = fnv(h, level->movers[m].segments, (size_t)level->movers[m].segment_count * 16);
    }
    for (uint32_t i = 0; i < level->texture_count; i++) h = fnv(h, &level->textures[i].flags, 2);
    return h;
}

static int in_blob(const Level *level, const void *p) {
    const uint8_t *b = p;
    return b && b >= level->blob && b < level->blob + level->blob_size;
}

static void check_level(const char *path) {
    Level level;
    char error[256];
    if (level_load(&level, path, error, sizeof(error)) != 0) {
        fprintf(stderr, "%s\n", error);
        assert(0);
    }
#define OUTSIDE(field, bytes) assert(!in_blob(&level, level.field));
    LEVEL_RUNTIME_ARRAYS(OUTSIDE, &level)
#undef OUTSIDE
    for (uint32_t m = 0; m < level.mover_count; m++)
        assert(!in_blob(&level, level.movers[m].batches) && !in_blob(&level, level.movers[m].segments));
    assert(level.vertex_count == 0 || in_blob(&level, level.vertices));
    const uint64_t before = runtime_hash(&level);
    const size_t size = level.blob_size;
    level_release_geometry(&level);
    assert(!level.blob && !level.vertices && !level.indices && !level.sun_vertices && !level.light_indices);
    for (uint32_t i = 0; i < level.texture_count; i++) assert(!level.textures[i].data);
    for (uint32_t i = 0; i < level.shadow_count; i++) assert(!level.shadows[i].data);
    assert(runtime_hash(&level) == before);
    level_movers_update(&level);
    level_free(&level);
    levels++;
    released += size;
}

static void check_character(const char *path) {
    Character a, b;
    char error[256];
    if (character_load(&a, path, error, sizeof(error)) != 0) return;  /* other MN9C users (crates) parse their own */
    assert(character_load(&b, path, error, sizeof(error)) == 0);
    const size_t texture_bytes = a.texture_bytes;
    size_t used = 0;
    for (uint32_t t = 0; t < a.texture_count; t++) used += 16 + ((a.textures[t].size + 3u) & ~3u);
    assert(used <= texture_bytes);  /* Trinity's noise maps shrink in place */
    assert(character_release_textures(&a) == 0);
    assert(a.blob_size == b.blob_size - texture_bytes);
    for (uint32_t t = 0; t < a.texture_count; t++) {
        assert(!a.textures[t].data);
        assert(a.textures[t].width == b.textures[t].width && a.textures[t].format == b.textures[t].format);
    }
    assert(a.vertex_count == b.vertex_count && a.index_count == b.index_count);
    assert(!memcmp(a.vertices, b.vertices, (size_t)a.vertex_count * sizeof(CharVertex)));
    assert(!memcmp(a.indices, b.indices, (size_t)a.index_count * 2));
    assert(!a.normals == !b.normals);
    if (a.normals) assert(!memcmp(a.normals, b.normals, (size_t)a.vertex_count * 4));
    for (uint32_t k = 0; k < a.clip_count; k++)
        assert(!memcmp(a.clips[k].data, b.clips[k].data, (size_t)a.clips[k].frames * a.bone_count * 7 * 4));
    assert(!memcmp(a.bone_flags, b.bone_flags, a.bone_count));
    assert(a.extra_size == b.extra_size && !a.extra == !b.extra);
    if (a.extra) assert(!memcmp(a.extra, b.extra, a.extra_size));
    assert(!a.mirror_table == !b.mirror_table);
    if (a.mirror_table) assert(!memcmp(a.mirror_table, b.mirror_table, (size_t)a.bone_count * 4));
    assert(character_release_textures(&a) == 0);
    character_free(&a);
    character_free(&b);
    characters++;
    released_textures += texture_bytes;
}

static int has_magic(const char *path, const char *want) {
    FILE *f = fopen(path, "rb");
    char magic[4] = {0};
    const int ok = f && fread(magic, 1, 4, f) == 4 && !memcmp(magic, want, 4);
    if (f) fclose(f);
    return ok;
}

static void walk(const char *dir) {
    DIR *d = opendir(dir);
    assert(d);
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) walk(path);
        else if (strstr(e->d_name, ".bin") && has_magic(path, "MN9L")) check_level(path);
        else if (strstr(e->d_name, ".bin") && has_magic(path, "MN9C")) check_character(path);
    }
    closedir(d);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) walk(argv[i]);
    assert(levels > 0 && characters > 0);
    printf("%u levels: %.1f MB of file data released after upload\n", levels, released / 1048576.0);
    printf("%u characters: %.1f MB of texture data released after upload\n", characters,
           released_textures / 1048576.0);
    return 0;
}
