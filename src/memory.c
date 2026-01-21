#include "AtLib/memory.h"
#include <pthread.h>
#include <inttypes.h>
#include <stdint.h>
#undef malloc
#undef free
#undef calloc
#undef realloc

#include <stdio.h>

#include <stdalign.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define __ATLIB_MEMORY_MAGIC_VAL 0x00AA

#if defined(__x86_64__) || defined(__aarch64__) || defined(__LP64__) || defined(_WIN64)
#   define __CACHE_LINE_SIZE 64
#   define __ATLIB_MEMORY_MAGIC_VALW ((word_t)0xAAAAAAAAAAAAAAAA)
    typedef uint64_t word_t;
#else
#   define __CACHE_LINE_SIZE 32
#   define __ATLIB_MEMORY_MAGIC_VALW ((word_t)0xAAAAAAAA)
    typedef uint32_t word_t;
#endif

#define __WORDS_PER_LINE (__CACHE_LINE_SIZE >> 3)

struct cache_line_t {
    word_t b[__WORDS_PER_LINE];
} __attribute__((packed));

#define __PADDING_SIZE (__CACHE_LINE_SIZE << 4)
#define __MEMRCDSZ 256

#define ROUND_NEXT_LINE(v) (((v) + __CACHE_LINE_SIZE - 1) & (~(__CACHE_LINE_SIZE - 1)))

static struct record {
    void * p;
    void * ptr;
    size_t n;
    const char * fname;
    size_t fline;
} memrcd[__MEMRCDSZ] = {0};
static size_t mi = 0;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

static inline __attribute__((always_inline, const))
size_t adjust_reqsize(size_t n) {
    return (n + __CACHE_LINE_SIZE - 1 + __PADDING_SIZE) & (~(__CACHE_LINE_SIZE - 1));
}

void __attribute__((destructor))
__atlib_final_check()
{
    if(mi == 0) return;

    for(size_t i = 0; i < mi; i++) {
        fprintf(stderr, "(AtLib) Memory Leak Detected: Pointer (%p) allocated on \"%s\":%ld was never freed.\n",
                memrcd[i].ptr, memrcd[i].fname, memrcd[i].fline);
        free(memrcd[i].p);
    }
}

void * __attribute__((malloc))
atlib_malloc(
        size_t n,
        const char * fname,
        size_t fline
        )
{
    // Check for null
    if(n == 0) return NULL;

    // Resize n and allocate
    size_t fn = adjust_reqsize(n);
    void * p = malloc(fn);

    // Check for null
    if(p == NULL) return NULL;

    // Align p
    void * fp = (void *)((uintptr_t)(p + __CACHE_LINE_SIZE - 1) & (~(__CACHE_LINE_SIZE - 1)));

    // Set front/back padding
    memset(fp, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
    fp += __PADDING_SIZE >> 1;
    memset(fp + n, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);

    pthread_mutex_lock(&mutex);
    // Save record if possible
    if(mi != __MEMRCDSZ) {
        memrcd[mi++] = (struct record){
            .p = p,
            .ptr = fp,
            .n = n,
            .fname = fname,
            .fline = fline,
        };
    }
    pthread_mutex_unlock(&mutex);

    return fp;
}

void atlib_free(
        void * restrict ptr,
        const char * restrict fname,
        size_t fline,
        const char * restrict fcname
        )
{
    // Check for null
    if(ptr == NULL) return;
    if(mi == 0) {
        fprintf(stderr, "\"%s\":%ld: %s(%p) Attemping to free a pointer not allocated through malloc, calloc, or realloc!.\n",
                fname, fline, fcname, ptr);
        return;
    }

    pthread_mutex_lock(&mutex);
    // Find record
    size_t i;
    for(i = 0; i < mi && memrcd[i].ptr != ptr; i++);

    if(i == mi) {
        fprintf(stderr, "\"%s\":%ld: %s(%p) Attempting to free a pointer not allocated through malloc, calloc, or realloc!.\n",
                fname, fline, fcname, ptr);
        pthread_mutex_unlock(&mutex);
        return;
    }

    // Free mem
    free(memrcd[i].p);

    // Clear record
    for(; i < mi - 1; i++) memcpy(&memrcd[i], &memrcd[i + 1], sizeof(struct record));
    mi--;
    pthread_mutex_unlock(&mutex);
}

void * __attribute__((malloc))
atlib_calloc(
        size_t nmemb,
        size_t size,
        const char * fname,
        size_t fline
        )
{
    void * p = atlib_malloc(nmemb * size, fname, fline);
    if(p != NULL) memset(p, 0, nmemb * size);
    return p;
}

void * atlib_realloc(
        void * restrict ptr,
        size_t size,
        const char * restrict fname,
        size_t fline
        )
{
    // Check for dead conditions
    if(ptr == NULL) return atlib_malloc(size, fname, fline);
    if(size == 0) { atlib_free(ptr, fname, fline, "realloc"); return NULL; }
    pthread_mutex_lock(&mutex);
    if(mi == 0) {
        fprintf(stderr, "\"%s\":%ld: realloc(%p, %ld) Attempting to resize a pointer not allocated through malloc, calloc, or realloc!\n",
                fname, fline, ptr, size);
        pthread_mutex_unlock(&mutex);
        return NULL;
    }

    // Find memory record
    size_t i;
    for(i = 0; i < mi && memrcd[i].ptr != ptr; i++);

    if(i == mi) {
        fprintf(stderr, "\"%s\":%ld: realloc(%p, %ld) Attempting to resize a pointer not allocated through malloc, calloc, or realloc!\n",
                fname, fline, ptr, size);
        pthread_mutex_unlock(&mutex);
        return NULL;
    }

    if(size == memrcd[i].n) return ptr;

    // Adjust requested size and realloc
    const size_t fn = adjust_reqsize(size);
    void * p = realloc(memrcd[i].p, fn);
    if(p == NULL) return NULL;

    void * fp = (void *)((uintptr_t)(p + __CACHE_LINE_SIZE - 1) & (~(__CACHE_LINE_SIZE - 1)));
    const size_t or = memrcd[i].ptr - memrcd[i].p - (__PADDING_SIZE >> 1);
    const size_t r = fp - p;

    /*
     * p                      fp    fp + (__PADDING_SIZE >> 1)                                |     Stored
     * | ======== or ======== |               |                                               |     in
     * v                      v               v                                               |     memrcd[i]
     * +----------------------+---------------+-----------+--------------+--------------------+ ==============
     * | Alignment Adjustment | Front Padding | User Data | Back Padding | Trailing Alignment |
     * +----------------------+---------------+-----------+--------------+--------------------+ ==============
     * ^                ^        ^          ^            ^                                    |     Returned
     * | ===== r ====== |        |          |            |                                    |     from
     * p                fp       |  fp + (__PADDING_SIZE >> 1)                                |     realloc
     *                           |                       |
     *                           fp              fp + (__PADDING_SIZE >> 1)
     *
     *
     * Alignment of memory addresses on __CACHE_LINE_SIZE may not be consistent between malloc/realloc,
     * and must be accounted for. Otherwise, User Data will be overwritten. Which end of it will be overwritten,
     * and thus the order in which the padding is set and data is moved, will depend on how r and or relate to each other.
     */

    // If old alignment adjustmnet is different from this alignment adjustment...

    if(or > r) {
        // Less alignment now than before, shift user data up to avoid cutting off the back end
        memset(fp, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
        fp += __PADDING_SIZE >> 1;
        memmove(fp, p + or + (__PADDING_SIZE >> 1), size); // MUST BE MEMMOVE! Slices overlap
        memset(fp + size, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
    }
    else if(or < r) {
        // More alignment now than before, shift user data down to avoid cutting off front end
        memmove(fp + (__PADDING_SIZE >> 1), p + or + (__PADDING_SIZE >> 1), size);
        memset(fp, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
        fp += __PADDING_SIZE >> 1;
        memset(fp + size, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
    }
    else {
        // Treat like malloc, alignment is the same
        memset(fp, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
        fp += __PADDING_SIZE >> 1;
        memset(fp + size, __ATLIB_MEMORY_MAGIC_VAL, __PADDING_SIZE >> 1);
    }

    memrcd[i].p = p;
    memrcd[i].ptr = fp;
    memrcd[i].n = size;

    pthread_mutex_unlock(&mutex);
    
    return fp;
}
