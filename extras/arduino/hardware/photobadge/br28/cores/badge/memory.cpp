#include <stdlib.h>
#include <string.h>
#include "badge_api.h"

/* Every block is on a list, so the badge gets all of them back when the sketch ends. */
struct Block {
    Block *next, *previous;
    size_t size, unused;
};

static Block *blocks;

/* The badge restarts if its own tasks run out of memory, so a sketch must leave them this much. */
static const size_t RESERVE = 24 * 1024;

/* The check is slow, so it runs once for every 2 KB handed out. */
static const size_t CHECK_EVERY = 2 * 1024;

static void *take(size_t size)
{
    static size_t unchecked = CHECK_EVERY;
    void *p = badge->malloc(size);
    unchecked += size;
    if (!p || unchecked < CHECK_EVERY) {
        return p;
    }
    void *reserve = badge->malloc(RESERVE);
    if (!reserve) {
        badge->free(p);
        return nullptr;
    }
    badge->free(reserve);
    unchecked = 0;
    return p;
}

extern "C" void *malloc(size_t size)
{
    if (size > 0x100000) {
        return nullptr;
    }
    Block *b = (Block *)take(sizeof(Block) + size);
    if (!b) {
        return nullptr;
    }
    b->next = blocks;
    b->previous = nullptr;
    b->size = size;
    if (blocks) {
        blocks->previous = b;
    }
    blocks = b;
    return b + 1;
}

extern "C" void free(void *p)
{
    if (!p) {
        return;
    }
    Block *b = (Block *)p - 1;
    if (b->next) {
        b->next->previous = b->previous;
    }
    (b->previous ? b->previous->next : blocks) = b->next;
    badge->free(b);
}

extern "C" void *calloc(size_t n, size_t size)
{
    size_t total;
    void *p = __builtin_mul_overflow(n, size, &total) ? nullptr : malloc(total);
    return p ? memset(p, 0, total) : nullptr;
}

extern "C" void *realloc(void *p, size_t size)
{
    if (!p) {
        return malloc(size);
    }
    size_t old = ((Block *)p - 1)->size;
    void *q = malloc(size);
    if (q) {
        memcpy(q, p, old < size ? old : size);
        free(p);
    }
    return q;
}

extern "C" void badge_free_all(void)
{
    while (blocks) {
        free(blocks + 1);
    }
}
