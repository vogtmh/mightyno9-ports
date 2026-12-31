#ifndef MN9_FS_COMPAT_H
#define MN9_FS_COMPAT_H

#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(_WIN32) && defined(MN9_PORTABLE_DESKTOP)
/* Paths from SDL are UTF-8; use the wide filesystem APIs on Windows. */
FILE *mn9_fs_open(const char *path, const char *mode);
int mn9_fs_mkdir(const char *path, int mode);
int mn9_fs_rmdir(const char *path);
int mn9_fs_remove(const char *path);
int mn9_fs_rename(const char *from, const char *to);
int mn9_fs_mode(const char *path, int *mode);
int mn9_fs_sync(FILE *file);
#else
#define mn9_fs_mkdir mkdir
#define mn9_fs_rmdir rmdir
#define mn9_fs_remove unlink
#define mn9_fs_rename rename
static inline int mn9_fs_mode(const char *path, int *mode) {
    struct stat info;
    if (stat(path, &info) != 0) return -1;
    *mode = info.st_mode;
    return 0;
}
static inline int mn9_fs_sync(FILE *file) { return fsync(fileno(file)); }
#endif

#endif
