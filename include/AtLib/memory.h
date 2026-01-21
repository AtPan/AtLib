/**
 * @page Memory AtLib's Memory functions
 *
 * AtLib ships with its own memory allocation suite! Currently it is very limited, only providing:
 * - atlib_fmalloc (malloc)
 * - atlib_ffree (free)
 * - atlib_fcalloc (calloc)
 * - atlib_frealloc (realloc)
 *
 * AtLib's memory suite is designed to be FAST while still avoiding memory fragmentation by employing a
 * bucket allocator, where blocks of constant size are used and handed out to the user. However, this
 * can cause a lot of memory to go unused if you ride the edge of the bucket sizes.
 *
 * In addition, there is no way to return unused memory back to the system. This means that AtLib
 * will allocate, and keep for the lifetime of your process, whatever your *peak* memory usage is
 * over the course of your process. This should not cause any concern in most applications.
 * 
 * If, for example, your process reguires 10 gigabytes of heap memory at the start, to then free that
 * memory and use only a couple megabytes for the remainder of its lifetime, AtLib will hold onto that
 * initial 10 gigabytes until the process is terminated. These are worst case scenarios for AtLib,
 * and in such cases should not be used.
 *
 * In the scenario that any of AtLib's memory suite functions returns NULL, it does not necessarily mean
 * that a system error occured. When requested memory sizes are in excess of what AtLib's buckets can
 * support, AtLib gives up.
 *
 * Currently, these two issues are planned to be fixed to make AtLib more resiliant in real-world
 * applications and use cases.
 *
 * @see atlib_fmalloc
 * @see atlib_ffree
 * @see atlib_fcalloc
 * @see atlib_frealloc
 */

/**
 * @file AtLib/memory.h
 * @brief Provides declarations of basic memory utilities employed by AtLib
 */

#ifndef __ATLIB_MEMORY_H
#define __ATLIB_MEMORY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#ifdef __DEBUG__
#include <stddef.h>

#ifdef malloc
#undef malloc
#endif
#define malloc(n) atlib_malloc(n, __FILE__, __LINE__)
extern void * atlib_malloc(size_t n, const char * __fname, size_t __fline);

#ifdef calloc
#undef calloc
#endif
#define calloc(n, s) atlib_calloc(n, s, __FILE__, __LINE__)
extern void * atlib_calloc(size_t nmemb, size_t size, const char * __fname, size_t __fline);

#ifdef realloc
#undef realloc
#endif
#define realloc(p, s) atlib_realloc(p, s, __FILE__, __LINE__)
extern void * atlib_realloc(void *__restrict p, size_t size, const char *__restrict __fname, size_t __fline);

#ifdef free
#undef free
#endif
#define free(p) atlib_free(p, __FILE__, __LINE__, "free")
extern void atlib_free(void *__restrict ptr, const char *__restrict __fname, size_t __fline, const char *__restrict __fcname);

#else
#include <stdlib.h>
#endif

/**
 * @brief AtLib's memory allocation function.
 *
 * Allocates and provides at least `n` bytes of heap memory for the user.
 * Does not initalize memory.
 *
 * @param n Requested size of memory.
 * @returns Unique pointer to the allocated memory, or NULL on error.
 * @see atlib_ffree
 */
extern void * atlib_fmalloc(size_t n);

/**
 * @brief AtLib's memory freeing function.
 *
 * Frees allocated memory back into AtLib's memory request pool.
 * Does NOT WORK with libc's memory allocation suite. Only use
 * this function with pointers returned by `atlib_fmalloc`,
 * `atlib_fcalloc`, or `atlib_frealloc`.
 *
 * @param p Pointer to memory to be freed, as returned by `atlib_fmalloc`,
 * `atlib_fcalloc`, or `atlib_frealloc`.
 */
extern void atlib_ffree(void * p);

/**
 * @bried AtLib's memory calloc function.
 *
 * Allocates and provides at least enough contiguous heap memory of 
 * `nmemb` items of `size` size. Memory is initialized to zero.
 *
 * @param nmemb Number of items requested.
 * @param size Size of each item, in bytes.
 * @returns Unique pointer to the allocated memory, or NULL on error.
 * @see atlib_ffree
 */
extern void * atlib_fcalloc(size_t nmemb, size_t size);

/**
 * @brief AtLib's memory realloc function.
 *
 * Resizes allocated memory block pointed to by `p` to be at least `size` bytes.
 * If `p` is NULL, then at least `size` bytes will be allocated.
 * If `size` is 0, then `p` will be free'd.
 *
 * Memory may be moved to accomadate larger resizing. If so, the newly returned pointer
 * will act as the new handle to your memory and `p` will be considered a dangling pointer.
 *
 * In the case of an error, the original memory will not be moved, free'd, or altered in any way.
 *
 * @param p Pointer to memory to be resized, or NULL to allocate.
 * @param size Number of bytes to resize `p` to, or 0 to free `p`.
 * @returns Pointer to newly resized memory block, or NULL on error.
 */
extern void * atlib_frealloc(void * p, size_t size);

#ifdef __cplusplus
}
#endif

#endif
