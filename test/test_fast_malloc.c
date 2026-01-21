#include <AtLib/memory.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ATLIB_ARENA_BINS 4
#define ATLIB_BIN_SIZE 4096
#define ATLIB_CHK_MAGIC 0x445522ff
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

extern struct arena * atlib_falloc_arena(void);

int main() {
    struct arena * arena = atlib_falloc_arena();

    // Check that initialization of bins and chunks is correct
    for(size_t i = 0; i < ATLIB_ARENA_BINS; i++) {
        struct bin * bin = &arena->bins[i];

        assert(bin->bin_size == (size_t)1 << (i + 7));
        assert(bin->head == bin->next);

        const struct chunk * chkptr = bin->head;
        const struct chunk * lstptr;
        size_t chk;
        for(chk = 0; chk < ATLIB_BIN_SIZE / bin->bin_size && chkptr != NULL; chk++) {
            assert((size_t)chkptr->size == bin->bin_size);
            assert(chkptr->magic == ATLIB_CHK_MAGIC);
            assert(chkptr->next != bin->head);
            lstptr = chkptr;
            chkptr = chkptr->next;
            if(chkptr != NULL) assert((uintptr_t)chkptr - (uintptr_t)lstptr == (uintptr_t)bin->bin_size);
        }
        assert(chkptr == NULL);
        assert(chk == (ATLIB_BIN_SIZE / bin->bin_size));
    }

    // All 3 should pull from the first bin
    const struct chunk * head = arena->bins[0].head;
    char * p1 = atlib_fmalloc(40);
    assert((uintptr_t)p1 != (uintptr_t)head);
    assert((uintptr_t)p1 == (uintptr_t)head + sizeof(struct chunk));
    assert(arena->bins[0].next != head);
    char * p2 = atlib_fmalloc(80);
    assert((uintptr_t)p2 != (uintptr_t)p1);
    assert((uintptr_t)p2 == (uintptr_t)(head->next) + sizeof(struct chunk));
    assert(arena->bins[0].next != head->next);
    char * p3 = atlib_fmalloc(128 - sizeof(struct chunk));
    assert((uintptr_t)p3 != (uintptr_t)p2);
    assert((uintptr_t)p3 != (uintptr_t)p1);
    assert((uintptr_t)p3 == (uintptr_t)(head->next->next) + sizeof(struct chunk));
    assert(arena->bins[0].next != head->next->next);

    assert(arena->bins[1].head == arena->bins[1].next);
    assert(arena->bins[2].head == arena->bins[2].next);

    // All 3 should return to first bin, in order
    atlib_ffree(p1);
    assert(arena->bins[0].next == (struct chunk *)(p1 - sizeof(struct chunk)));
    atlib_ffree(p3);
    assert(arena->bins[0].next == (struct chunk *)(p3 - sizeof(struct chunk)));
    atlib_ffree(p2);
    assert(arena->bins[0].next == (struct chunk *)(p2 - sizeof(struct chunk)));

    assert(arena->bins[1].head == arena->bins[1].next);
    assert(arena->bins[2].head == arena->bins[2].next);

    struct chunk * next = arena->bins[0].next;
    p1 = atlib_fmalloc(64);
    assert(next == (struct chunk *)(p1 - sizeof(struct chunk)));
    assert(arena->bins[0].next != next);
    memset(p1, 64, 64);
    for(int i = 0; i < 64; i++) {
        assert(p1[i] == 64);
    }

    struct chunk * next1 = arena->bins[1].next;
    p2 = atlib_frealloc(p1, 128);
    assert(p2 != NULL);
    assert(p1 != p2);
    assert(arena->bins[0].next == next);
    assert(arena->bins[1].next != next1);
    assert(next1 == (struct chunk *)(p2 - sizeof(struct chunk)));
    for(int i = 0; i < 64; i++) {
        assert(p2[i] == 64);
    }

    p3 = atlib_frealloc(p2, 32);
    assert(p3 != NULL);
    assert(p3 != p2);
    assert(arena->bins[1].next == next1);
    for(int i = 0; i < 32; i++) {
        assert(p3[i] == 64);
    }

    return 0;
}
