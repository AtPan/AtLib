#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ATLIB_ARENA_BINS 8
#define ATLIB_BIN_SIZE 4096
#define ATLIB_CHK_MAGIC 0x445522ff

#if defined(__linux)
#define ATLIB_MALLOC sbrk
#else
#define ATLIB_MALLOC malloc
#endif

/**
 * Chunk data. Chunk meta-data is embedded into the chunk.
 * Effective user-facing memory is `bin_size - sizeof(struct chunk)`.
 */
struct chunk {
    struct chunk * next;
    int size; int magic;
};

/**
 * Singly-linked list of chunks. All chunks in the list are uniformly sized.
 */
struct bin {
    const size_t bin_size;
    const struct chunk * head;
    struct chunk * next;
};

/**
 * Collection of differently sized bins
 */
struct arena {
    struct bin bins[ATLIB_ARENA_BINS];
};

static struct arena arena = {0};

#ifdef ATLIB_INTERNALS
struct arena * atlib_falloc_arena() { return &arena; }
#endif

static void * __atlib_init_bin_chk(void * _chk, const size_t size) {
    register struct chunk * chk = _chk;
    for(size_t i = 0; i < (ATLIB_BIN_SIZE / size) - 1; i++) {
        *chk = (struct chunk) {
            .next = (struct chunk *)((uintptr_t)chk + size),
            .size = size,
            .magic = ATLIB_CHK_MAGIC,
        };
        chk = chk->next;
    }
    *chk = (struct chunk) {
        .next = NULL,
        .size = size,
        .magic = ATLIB_CHK_MAGIC,
    };
    return chk;
}

static void __attribute__((constructor)) __atlib_arena_init() {
    // Ask Linux for memory and ensure 16-byte alignment
    char * ptr = sbrk(ATLIB_BIN_SIZE * ATLIB_ARENA_BINS);
    // Check fatal errors
    if(ptr == (void *)-1) exit(100);
    //ptr = (char *)(((intptr_t)ptr + 15) & ~15);

    // Init each bin
    for(size_t i = 0; i < ATLIB_ARENA_BINS; i++) {
        size_t binsz = 1 << (i + 7);
        void * chk = ptr + (ATLIB_BIN_SIZE * i);
        (void)__atlib_init_bin_chk(ptr + (ATLIB_BIN_SIZE * i), binsz);
        struct bin bin = (struct bin){
            .bin_size = binsz,
            .head = chk,
            .next = chk,
        };
        memcpy(&arena.bins[i], &bin, sizeof(struct bin));
    }
}

static inline void __atlib_add_bin_chk(struct bin * bin) {
    void * ptr = sbrk(ATLIB_BIN_SIZE);
    //ptr = (void *)(((intptr_t)ptr + 15) & ~15);
    if(ptr == (void *)-1) exit(100);
    (void)__atlib_init_bin_chk(ptr, bin->bin_size);
    bin->next = ptr;
}

static inline __attribute__((const)) int __atlib_find_fit_bin(int _n) {
    /*
    size_t i;
    for(i = 0; i < ATLIB_ARENA_BINS &&
            arena.bins[i].bin_size - sizeof(struct chunk) < n;
            i++);
    return i;
    */
    register int n = _n;
    n >>= 7;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    return __builtin_ctz(n+1);
}

static inline struct chunk * __atlib_next_chunk(struct bin * b) {
    register struct chunk * chk = b->next;
    b->next = chk->next;
    return chk;
}

static inline __attribute__((const)) unsigned char * __atlib_get_user_space(struct chunk * chk) {
    return (unsigned char *)chk + sizeof(struct chunk);
}

void * atlib_fmalloc(size_t n) {
    register struct bin * bin = NULL;
    
    // Check through all bins, and see which bin
    // has enough user-facing memory to satisfy the
    // user's request.
    int i = __atlib_find_fit_bin(n);

    // If no suitable bins, quit
    if(i == ATLIB_ARENA_BINS) return NULL;

    bin = &arena.bins[i];
    // If no suitable chunks in bin, add more
    if(bin->next == NULL) __atlib_add_bin_chk(bin);

    // Grab chunk
    struct chunk * chk = __atlib_next_chunk(bin);
    // Return user-facing area of chunk
    return __atlib_get_user_space(chk);
}

void atlib_ffree(void * ptr) {
    // Quit on NULL
    if(ptr == NULL) return;
    
    // Find chunk start
    register struct chunk * const chk = ptr - sizeof(struct chunk);
    // If not aligned to 16-byte (e.g. not a chunk pointer) or
    // chunk magic is not magical enough, fail
    if(chk->magic != ATLIB_CHK_MAGIC) return;
    
    // Use builtin compiler magic to solve 2^(i+7)
    struct bin * const bin = &arena.bins[__builtin_ctz(chk->size) - 7];
    
    // Add chk to start of list
    chk->next = bin->next;
    bin->next = chk;
}

void * atlib_fcalloc(size_t nmemb, size_t size) {
    const size_t n = nmemb * size;
    if(nmemb > SIZE_MAX / size) return NULL;
    register void * ptr = atlib_fmalloc(n);
    memset(ptr, 0, n);
    return ptr;
}

void * atlib_frealloc(void * ptr, size_t n) {
    if(ptr == NULL) return atlib_fmalloc(n);
    if(n == 0) { atlib_ffree(ptr); return NULL; }

    // Find chunk start
    struct chunk * const pchk = ptr - sizeof(struct chunk);
    // If not aligned to 16-byte (e.g. not a chunk pointer) or
    // chunk magic is not magical enough, fail
    if((intptr_t)pchk & 0x0f || pchk->magic != ATLIB_CHK_MAGIC) return NULL;

    // Check through all bins, and see which bin
    // has enough user-facing memory to satisfy the
    // user's request.
    size_t i;
    for(i = 0;
            i < ATLIB_ARENA_BINS &&
            arena.bins[i].bin_size - sizeof(struct chunk) < n;
            i++);
    // If no such bin exists, quit
    if(i == ATLIB_ARENA_BINS) return NULL;

    struct bin * bin = &arena.bins[i];
    // If selected bin is same size as current chunk, do nothing
    if(bin->bin_size == (size_t)pchk->size) return ptr;
    // Add new block to bin if no extra chunks are available
    if(bin->next == NULL) __atlib_add_bin_chk(bin);
    
    // Grab first chunk from list, and remove it
    struct chunk * chk = bin->next;
    bin->next = chk->next;
    // Copy data from old chunk to new chunk
    // If requested size is larger than old size (allocating more memory), copy old size
    // Otherwise, allocating less memory, so copy new size
    memcpy((char *)chk + sizeof(struct chunk), ptr, 
            chk->size - sizeof(struct chunk) < n ?
            chk->size - sizeof(struct chunk) :
            n);

    // Find bin of old chunk
    bin = &arena.bins[__builtin_ctz(pchk->size) - 7];
    // Add old chunk to start of old bin
    pchk->next = bin->next;
    bin->next = pchk;
    return (char *)chk + sizeof(struct chunk);
}

/*
aligned_alloc
malloc_usable_size
memalign
posix_memalign
pvalloc
valloc

 */
