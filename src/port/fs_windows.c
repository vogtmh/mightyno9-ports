#include "fs_compat.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <errno.h>
#include <io.h>

#define PATH_CHARS 1024

static int wide(const char *path, wchar_t *out, int capacity) {
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, out, capacity)) {
        errno = GetLastError() == ERROR_INSUFFICIENT_BUFFER ? ENAMETOOLONG : EINVAL;
        return 0;
    }
    for (wchar_t *p = out; *p; p++) if (*p == L'/') *p = L'\\';
    return 1;
}

FILE *mn9_fs_open(const char *path, const char *mode) {
    wchar_t file[PATH_CHARS], flags[16];
    return wide(path, file, PATH_CHARS) && wide(mode, flags, 16) ? _wfopen(file, flags) : NULL;
}

int mn9_fs_mkdir(const char *path, int mode) {
    (void)mode;
    wchar_t dir[PATH_CHARS];
    return wide(path, dir, PATH_CHARS) ? _wmkdir(dir) : -1;
}

int mn9_fs_rmdir(const char *path) {
    wchar_t dir[PATH_CHARS];
    return wide(path, dir, PATH_CHARS) ? _wrmdir(dir) : -1;
}

int mn9_fs_remove(const char *path) {
    wchar_t file[PATH_CHARS];
    return wide(path, file, PATH_CHARS) ? _wunlink(file) : -1;
}

int mn9_fs_rename(const char *from, const char *to) {
    wchar_t source[PATH_CHARS], dest[PATH_CHARS];
    if (!wide(from, source, PATH_CHARS) || !wide(to, dest, PATH_CHARS)) return -1;
    /* The Windows C runtime's rename cannot replace an existing save. */
    if (MoveFileExW(source, dest, MOVEFILE_REPLACE_EXISTING)) return 0;
    switch (GetLastError()) {
        case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: errno = ENOENT; break;
        case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION: errno = EACCES; break;
        case ERROR_DISK_FULL: errno = ENOSPC; break;
        case ERROR_FILENAME_EXCED_RANGE: errno = ENAMETOOLONG; break;
        default: errno = EIO; break;
    }
    return -1;
}

int mn9_fs_mode(const char *path, int *mode) {
    wchar_t file[PATH_CHARS];
    struct _stat info;
    if (!wide(path, file, PATH_CHARS) || _wstat(file, &info) != 0) return -1;
    *mode = info.st_mode;
    return 0;
}

int mn9_fs_sync(FILE *file) { return _commit(_fileno(file)); }
