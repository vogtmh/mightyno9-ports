/* file_read_all: LZ4 frames decode to the plain file; truncated or corrupted frames fail cleanly. The data pack
   (data/data.pak) serves whole and partial reads of its entries and rejects malformed tables of contents. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static size_t block_limit = SIZE_MAX;
static unsigned allocations;
static void *bounded_malloc(size_t bytes) {
    if (++allocations == 2 && bytes > block_limit) return NULL;
    return malloc(bytes);
}

#define malloc bounded_malloc
#include "file_io.h"
#undef malloc

static void write_file(const char *path, const uint8_t *data, size_t n) {
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(data, 1, n, f) == n);
    fclose(f);
}

/* A data pack as asset-importer vpk.rs writes it; names must already be sorted. */
static uint8_t *build_pack(const char *const *names, const uint8_t *const *data, const size_t *sizes, unsigned n,
                           size_t *out_size) {
    size_t names_size = 0;
    for (unsigned i = 0; i < n; i++) names_size += strlen(names[i]) + 1;
    const size_t start = (16 + 12 * n + names_size + 63) & ~(size_t)63;
    size_t end = start;
    for (unsigned i = 0; i < n; i++) end = ((end + 63) & ~(size_t)63) + sizes[i];
    uint8_t *pack = calloc(1, end);
    assert(pack);
    uint32_t header[4] = {0, 1, n, (uint32_t)start};
    memcpy(header, "MNPK", 4);
    memcpy(pack, header, 16);
    size_t name = 0, offset = start;
    for (unsigned i = 0; i < n; i++) {
        offset = (offset + 63) & ~(size_t)63;
        const uint32_t record[3] = {(uint32_t)offset, (uint32_t)sizes[i], (uint32_t)name};
        memcpy(pack + 16 + 12 * i, record, 12);
        strcpy((char *)pack + 16 + 12 * n + name, names[i]);
        memcpy(pack + offset, data[i], sizes[i]);
        name += strlen(names[i]) + 1;
        offset += sizes[i];
    }
    *out_size = end;
    return pack;
}

static void pack_test(const char *path, const uint8_t *plain, size_t plain_size, const uint8_t *packed,
                      size_t packed_size) {
    const char *names[] = {"stages/egp/level.bin", "tutorial.bin", "ui/I36.png"};
    const uint8_t *data[] = {packed, plain, (const uint8_t *)"PNGdata"};
    const size_t sizes[] = {packed_size, plain_size, 7};
    size_t size, n;
    uint8_t *pack = build_pack(names, data, sizes, 3, &size);
    write_file(path, pack, size);
    DataPack p;
    assert(data_pack_load(&p, path) == 0 && p.count == 3);
    assert(!data_pack_find(&p, "missing.bin") && !data_pack_find(&p, "stages/egp") && !data_pack_find(&p, ""));
    for (unsigned i = 0; i < 3; i++) {
        const DataPackEntry *e = data_pack_find(&p, names[i]);
        FioFile f;
        assert(e && fio_open_pack(&f, &p, e) == 0 && f.size == sizes[i]);
        uint8_t *read = fio_read_all(&f, &n);
        const uint8_t *expected = i == 0 ? plain : data[i];
        const size_t expected_size = i == 0 ? plain_size : sizes[i];
        assert(read && n == expected_size && !memcmp(read, expected, n));
        free(read);
    }
    /* Random access (tip pictures) is relative to the entry. */
    FioFile f;
    uint8_t bytes[3];
    assert(fio_open_pack(&f, &p, data_pack_find(&p, "ui/I36.png")) == 0);
    assert(fio_seek(&f, 3) == 0 && fio_read(&f, bytes, 3) == 0 && !memcmp(bytes, "dat", 3));
    fio_close(&f);
    data_pack_free(&p);

    /* Rejected: unsorted names, an entry past the end, a bad magic, a cut table of contents. */
    const char *unsorted[] = {"tutorial.bin", "stages/egp/level.bin"};
    uint8_t *bad = build_pack(unsorted, data, sizes, 2, &n);
    write_file(path, bad, n);
    assert(data_pack_load(&p, path) != 0 && !p.count);
    free(bad);
    write_file(path, pack, size - 1);
    assert(data_pack_load(&p, path) != 0);
    pack[0] = 'X';
    write_file(path, pack, size);
    assert(data_pack_load(&p, path) != 0);
    pack[0] = 'M';
    write_file(path, pack, 40);
    assert(data_pack_load(&p, path) != 0);
    assert(data_pack_load(&p, "/nonexistent/data.pak") != 0);
    free(pack);
    remove(path);
}

int main(int argc, char **argv) {
    assert(argc == 4);
    size_t plain_size, packed_size, n;
    uint8_t *plain = file_read_all(argv[1], &plain_size), *unpacked = file_read_all(argv[2], &n);
    assert(plain && unpacked && n == plain_size && !memcmp(plain, unpacked, n));
    FILE *f = fopen(argv[2], "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    packed_size = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *packed = malloc(packed_size);
    assert(packed && fread(packed, 1, packed_size, f) == packed_size);
    fclose(f);
    block_limit = packed_size;
    allocations = 0;
    uint8_t *bounded = file_read_all(argv[2], &n);
    assert(bounded && n == plain_size && !memcmp(bounded, plain, n));
    free(bounded);
    block_limit = SIZE_MAX;
    const size_t cuts[] = {5, 15, 100, packed_size / 2, packed_size - 9};
    for (unsigned i = 0; i < sizeof(cuts) / sizeof(cuts[0]); i++) {
        write_file(argv[3], packed, cuts[i]);
        uint8_t *bad = file_read_all(argv[3], &n);
        assert(!bad);
    }
    unsigned rejected = 0;
    for (size_t at = 20; at < packed_size - 8; at += packed_size / 97) {
        packed[at] ^= 0x5a;
        write_file(argv[3], packed, packed_size);
        uint8_t *bad = file_read_all(argv[3], &n);
        rejected += !bad || n != plain_size || memcmp(bad, plain, n);
        free(bad);
        packed[at] ^= 0x5a;
    }
    remove(argv[3]);
    pack_test(argv[3], plain, plain_size, packed, packed_size);
    printf("%zu -> %zu bytes; %u corrupted frames rejected or changed\n", plain_size, packed_size, rejected);
    free(plain);
    free(unpacked);
    free(packed);
    return 0;
}
