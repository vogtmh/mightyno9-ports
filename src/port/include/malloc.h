/* Fallback for desktop C libraries without mallinfo. */
#if defined(__APPLE__) || defined(_WIN32)
#ifndef MN9_MALLINFO_STUB
#define MN9_MALLINFO_STUB
#ifdef _WIN32
#include_next <malloc.h>
#else
#include <stdlib.h>
#endif
struct mallinfo {
    size_t arena, uordblks;
};
static inline struct mallinfo mallinfo(void) {
    struct mallinfo m = {0, 0};
    return m;
}
#endif
#else
#include_next <malloc.h>
#endif
