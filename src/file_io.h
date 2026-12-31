#ifndef MN9_FILE_IO_H
#define MN9_FILE_IO_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "load_profile.h"

#ifdef __vita__
#include <psp2/io/fcntl.h>
#endif

/* Whole-file reads. On the Vita newlib stdio reads in tiny chunks (~2.7 MB/s measured), so large direct sceIoRead
   calls are used there. Files may be LZ4 frames (lz4 -9 --content-size): the card is slower than decompression. */
typedef struct {
#ifdef __vita__
    SceUID fd;
#else
    FILE *f;
#endif
    size_t size, base; /* base: offset of a data pack entry inside the pack file */
} FioFile;

static inline int fio_open_raw(FioFile *f, const char *path) {
    f->base = 0;
#ifdef __vita__
    f->fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (f->fd < 0) return -1;
    const SceOff n = sceIoLseek(f->fd, 0, SCE_SEEK_END);
    if (n <= 0 || n >= 0x40000000 || sceIoLseek(f->fd, 0, SCE_SEEK_SET) != 0) {
        sceIoClose(f->fd);
        return -1;
    }
    f->size = (size_t)n;
#else
    f->f = fopen(path, "rb");
    if (!f->f) return -1;
    long n = -1;
    if (!fseek(f->f, 0, SEEK_END)) n = ftell(f->f);
    if (n <= 0 || n >= 0x40000000 || fseek(f->f, 0, SEEK_SET)) {
        fclose(f->f);
        return -1;
    }
    f->size = (size_t)n;
#endif
    return 0;
}

static inline int fio_read_bytes(FioFile *f, void *out, size_t n) {
#ifdef __vita__
    size_t done = 0;
    while (done < n) {
        const size_t chunk = n - done < (4u << 20) ? n - done : (4u << 20);
        const int got = sceIoRead(f->fd, (uint8_t *)out + done, (SceSize)chunk);
        if (got <= 0) return -1;
        done += (size_t)got;
    }
    return 0;
#else
    return fread(out, 1, n, f->f) == n ? 0 : -1;
#endif
}

static inline int fio_read(FioFile *f, void *out, size_t n) {
    const int outer = load_profile_enter(LOAD_READ);
    const int result = fio_read_bytes(f, out, n);
    load_profile_leave(outer);
    return result;
}

static inline int fio_seek(FioFile *f, size_t offset) {
    offset += f->base;
#ifdef __vita__
    return sceIoLseek(f->fd, (SceOff)offset, SCE_SEEK_SET) == (SceOff)offset ? 0 : -1;
#else
    return fseek(f->f, (long)offset, SEEK_SET);
#endif
}

static inline void fio_close(FioFile *f) {
#ifdef __vita__
    sceIoClose(f->fd);
#else
    fclose(f->f);
#endif
}

/* data/data.pak (asset-importer vpk.rs): the game data as one VPK entry, since VitaShell rescans the archive for each
   entry it extracts. "MNPK", version 1, count, data start; {offset, size, name} sorted by name; NUL-ended names. */
typedef struct {
    uint32_t offset, size, name;
} DataPackEntry;

typedef struct {
    char path[256];
    const DataPackEntry *entries;
    const char *names;
    uint32_t count;
    void *toc;
} DataPack;

static inline void data_pack_free(DataPack *p) {
    free(p->toc);
    memset(p, 0, sizeof(*p));
}

/* Reads and validates the table of contents; 0 on success, -1 leaves *p empty. */
static inline int data_pack_load(DataPack *p, const char *path) {
    memset(p, 0, sizeof(*p));
    if (strlen(path) >= sizeof(p->path)) return -1;
    FioFile f;
    if (fio_open_raw(&f, path)) return -1;
    uint32_t h[4];
    if (f.size < sizeof(h) || fio_read(&f, h, sizeof(h)) || memcmp(h, "MNPK", 4) || h[1] != 1 || !h[2] ||
        h[2] > 65536 || h[3] > f.size || h[3] > (1u << 20) ||
        (uint64_t)h[2] * sizeof(DataPackEntry) + sizeof(h) >= h[3]) {
        fio_close(&f);
        return -1;
    }
    const size_t toc_size = h[3] - sizeof(h), names_size = toc_size - (size_t)h[2] * sizeof(DataPackEntry);
    uint8_t *toc = malloc(toc_size);
    int ok = toc && !fio_read(&f, toc, toc_size);
    fio_close(&f);
    if (!ok) {
        free(toc);
        return -1;
    }
    const DataPackEntry *entries = (const DataPackEntry *)toc;
    const char *names = (const char *)toc + (size_t)h[2] * sizeof(DataPackEntry);
    for (uint32_t i = 0; ok && i < h[2]; i++) {
        const DataPackEntry *e = &entries[i];
        ok = e->name < names_size && memchr(names + e->name, 0, names_size - e->name) && e->offset >= h[3] &&
             (uint64_t)e->offset + e->size <= f.size && (!i || strcmp(names + entries[i - 1].name, names + e->name) < 0);
    }
    if (!ok) {
        free(toc);
        return -1;
    }
    strcpy(p->path, path);
    p->entries = entries;
    p->names = names;
    p->count = h[2];
    p->toc = toc;
    return 0;
}

static inline const DataPackEntry *data_pack_find(const DataPack *p, const char *name) {
    uint32_t lo = 0, hi = p->count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        const int order = strcmp(name, p->names + p->entries[mid].name);
        if (!order) return &p->entries[mid];
        if (order < 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

static inline int fio_open_pack(FioFile *f, const DataPack *p, const DataPackEntry *e) {
    if (fio_open_raw(f, p->path)) return -1;
    f->size = e->size;
    f->base = e->offset;
    if (fio_seek(f, 0)) {
        fio_close(f);
        return -1;
    }
    return 0;
}

#ifdef __vita__
/* Loaded once at boot (main.c) before any other file is read; read-only afterwards. */
extern DataPack g_data_pack;

/* The pack entry for an "app0:data/..." path, if the pack has it. */
static inline const DataPackEntry *data_pack_entry(const char *path) {
    static const char prefix[] = "app0:data/";
    if (!g_data_pack.count || strncmp(path, prefix, sizeof(prefix) - 1)) return NULL;
    return data_pack_find(&g_data_pack, path + sizeof(prefix) - 1);
}
#endif

/* Opens a file; app0:data paths come from the data pack when it has them. */
static inline int fio_open(FioFile *f, const char *path) {
#ifdef __vita__
    const DataPackEntry *e = data_pack_entry(path);
    if (e) return fio_open_pack(f, &g_data_pack, e);
#endif
    return fio_open_raw(f, path);
}

/* One LZ4 block into out[*pos..cap); matches may reach back into earlier blocks. */
static inline int lz4_block(const uint8_t *ip, size_t n, uint8_t *out, size_t *pos, size_t cap) {
    const uint8_t *const end = ip + n;
    uint8_t *op = out + *pos, *const oend = out + cap;
    while (ip < end) {
        const unsigned token = *ip++;
        size_t lit = token >> 4;
        if (lit == 15) {
            unsigned b;
            do {
                if (ip >= end) return -1;
                lit += b = *ip++;
            } while (b == 255);
        }
        if ((size_t)(end - ip) < lit || (size_t)(oend - op) < lit) return -1;
        memcpy(op, ip, lit);
        ip += lit;
        op += lit;
        if (ip == end) break;
        if (end - ip < 2) return -1;
        const size_t offset = ip[0] | (size_t)ip[1] << 8;
        ip += 2;
        size_t len = token & 15;
        if (len == 15) {
            unsigned b;
            do {
                if (ip >= end) return -1;
                len += b = *ip++;
            } while (b == 255);
        }
        len += 4;
        if (!offset || offset > (size_t)(op - out) || (size_t)(oend - op) < len) return -1;
        const uint8_t *match = op - offset;
        if (offset >= len) memcpy(op, match, len);
        else for (size_t i = 0; i < len; i++) op[i] = match[i];
        op += len;
    }
    *pos = (size_t)(op - out);
    return 0;
}

static inline uint8_t *lz4_frame(FioFile *f, size_t *size) {
    uint8_t h[11];
    if (f->size < 15 || fio_read(f, h, 11)) return NULL;
    const unsigned flg = h[0], bd = h[1];
    /* Version 1, content size present, no dictionary. */
    if ((flg >> 6) != 1 || !(flg & 8) || (flg & 1) || ((bd >> 4) & 7) < 4) return NULL;
    uint64_t content;
    memcpy(&content, h + 2, 8);
    const size_t block_max = (size_t)1 << (8 + 2 * ((bd >> 4) & 7));
    if (!content || content >= 0x40000000) return NULL;
    const size_t block_capacity = block_max < f->size ? block_max : f->size;
    uint8_t *out = malloc((size_t)content), *block = malloc(block_capacity);
    size_t pos = 0;
    int ok = out && block;
    while (ok) {
        uint32_t word;
        if (fio_read(f, &word, 4)) ok = 0;
        else if (!word) break;
        else {
            const size_t n = word & 0x7fffffffu;
            if (n > block_capacity || fio_read(f, block, n)) ok = 0;
            else {
                const int outer = load_profile_enter(LOAD_UNPACK);
                if (!(word & 0x80000000u)) ok = lz4_block(block, n, out, &pos, (size_t)content) == 0;
                else if (n > (size_t)content - pos) ok = 0;
                else {
                    memcpy(out + pos, block, n);
                    pos += n;
                }
                load_profile_leave(outer);
            }
            if (ok && (flg & 16) && fio_read(f, &word, 4)) ok = 0;
        }
    }
    free(block);
    if (!ok || pos != (size_t)content) {
        free(out);
        return NULL;
    }
    *size = pos;
    return out;
}

/* Reads the rest of an open (optionally LZ4-framed) file into malloc'd memory and closes it; NULL on failure. */
static inline uint8_t *fio_read_all(FioFile *file, size_t *size) {
    FioFile f = *file;
    uint8_t *data = NULL;
    uint32_t magic = 0;
    *size = 0;
    if (f.size >= 4 && !fio_read(&f, &magic, 4)) {
        if (magic == 0x184D2204u) data = lz4_frame(&f, size);
        else if ((data = malloc(f.size))) {
            memcpy(data, &magic, 4);
            if (fio_read(&f, data + 4, f.size - 4)) {
                free(data);
                data = NULL;
            } else *size = f.size;
        }
    }
    fio_close(&f);
    return data;
}

/* Reads a whole (optionally LZ4-framed) file into malloc'd memory; NULL on failure. */
static inline uint8_t *file_read_all(const char *path, size_t *size) {
    FioFile f;
    *size = 0;
    const int outer = load_profile_enter(LOAD_OPEN);
    const int failed = fio_open(&f, path);
    load_profile_leave(outer);
    if (failed) return NULL;
    LoadFile *const entry = load_profile_file(path, (uint32_t)f.size);
    uint8_t *const data = fio_read_all(&f, size);
    load_profile_file_end(entry, (uint32_t)*size);
    return data;
}

#endif
