#if defined(__linux__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "heap.h"

// Pages begin at a multiple of GRANULE. Small blocks share a page of one granule and larger ones a page
// of four; a block over LARGEST has its own page.
enum : size_t { GRANULE = 16 << 10, MEDIUM = 1 << 10, LARGEST = 16 << 10, LEAST_LIMIT = 4 << 20 };
enum : uint32_t { CLASSES = 8 + 7 * 4 };

struct page {
    struct page *next;   // of the same class
    struct page *vacant; // the next page of the class that had room at the last collection
    char *first;
    uint32_t size, count; // of its blocks
    uint32_t cursor;      // every block before it is in use
    uint32_t granules;
    // A bit for each block, `count` rounded up to words, one array after the other: in use, reached,
    // reached twice, perhaps shared, without addresses. The first is written only by the thread that
    // allocates from the page, the next two by a collection, and the last two by any thread.
    uint64_t bits[];
};
enum bit { USED, REACHED, TWICE, SHARED, IS_TEXT, BITS };

// The page of each granule, by the granule's number, with open addressing. It is read without the lock.
struct table {
    struct table *before; // the smaller one that it took the place of, which a reader may still use
    size_t slots, taken;
    struct page *at[];
};

struct span {
    const uintptr_t *at, *end;
};
struct root {
    const void *at;
    size_t size;
    const void *thread;
};
struct owner {
    const void *at;
    void (*release)(void *);
    void *object;
};

// ---- The system ----------------------------------------------------------------------------------

static void thread_ends(void *thread);

#ifdef __wasm__
static thread_local struct page *spare; // pages given back, of any size

static void *system_take(uint32_t granules) {
    for (struct page **p = &spare; *p; p = &(*p)->next)
        if ((*p)->granules == granules) {
            struct page *found = *p;
            *p = found->next;
            return memset(found, 0, granules * GRANULE);
        }
    // The blocks of `heap_allocate` come from the same memory, so a granule's start is not given.
    char *at = heap_allocate((granules + 1) * GRANULE);
    return at + (GRANULE - (uintptr_t)at % GRANULE) % GRANULE;
}
static void system_give(struct page *p) {
    p->next = spare;
    spare = p;
}
static void lock(void) {}
static void unlock(void) {}
static void watch_thread(void *) {}
#elifdef _WIN32
#include <malloc.h>
#include <windows.h>
static void *system_take(uint32_t granules) {
    void *at = _aligned_malloc(granules * GRANULE, GRANULE);
    return at ? memset(at, 0, granules * GRANULE) : nullptr;
}
static void system_give(struct page *p) {
    _aligned_free(p);
}
static SRWLOCK the_lock = SRWLOCK_INIT;
static void lock(void) {
    AcquireSRWLockExclusive(&the_lock);
}
static void unlock(void) {
    ReleaseSRWLockExclusive(&the_lock);
}
static void NTAPI fiber_ends(void *thread) {
    if (thread)
        thread_ends(thread);
}
static void watch_thread(void *thread) {
    static DWORD key = FLS_OUT_OF_INDEXES;
    if (key == FLS_OUT_OF_INDEXES)
        key = FlsAlloc(fiber_ends);
    FlsSetValue(key, thread);
}
#else
#include <pthread.h>
#include <stdlib.h>
static void *system_take(uint32_t granules) {
    void *at;
    return posix_memalign(&at, GRANULE, granules * GRANULE) ? nullptr : memset(at, 0, granules * GRANULE);
}
static void system_give(struct page *p) {
    free(p);
}
static pthread_mutex_t the_lock = PTHREAD_MUTEX_INITIALIZER;
static void lock(void) {
    pthread_mutex_lock(&the_lock);
}
static void unlock(void) {
    pthread_mutex_unlock(&the_lock);
}
static pthread_key_t ends;
static void make_key(void) {
    pthread_key_create(&ends, thread_ends);
}
static void watch_thread(void *thread) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, make_key);
    pthread_setspecific(ends, thread);
}
#endif

// ---- The heap and a thread's part of it ----------------------------------------------------------

static struct {
    struct page *pages[CLASSES + 1]; // by class; the last are the pages of one block
    struct page *vacant[CLASSES];    // those that no thread took since the last collection
    struct table *table;
    ARRAY(struct root) roots;
    ARRAY(const void *) held;
    ARRAY(struct owner) owners;
    ARRAY(struct owner) gone; // whose blocks a collection gave back
    ARRAY(struct span) pending;
    struct heap_use use;
    uint32_t running; // the threads in an engine call
    bool asked;       // for a collection
} heap;

static thread_local struct {
    struct page *open[CLASSES]; // where the next block of a class comes from
    struct page *last;          // that `page_of` found
    size_t since;               // the bytes allocated after `heap.use` had them
    size_t times;               // the collections that `open` and `last` are of
    uint32_t depth;             // of calls
} mine;

static uint32_t words_of(const struct page *p) {
    return (p->count + 63) / 64;
}
static uint64_t *bits_of(struct page *p, enum bit bit) {
    return p->bits + (size_t)bit * words_of(p);
}

static void table_put(struct table *t, struct page *p) {
    for (uint32_t i = 0; i < p->granules; i++) {
        size_t slot = (size_t)((uint64_t)((uintptr_t)p / GRANULE + i) * 0x9e3779b97f4a7c15u >> 32) & (t->slots - 1);
        while (t->at[slot])
            slot = (slot + 1) & (t->slots - 1);
        __atomic_store_n(&t->at[slot], p, __ATOMIC_RELEASE);
        t->taken++;
    }
}

static void table_build(size_t slots, bool readers) {
    struct table *t = heap_allocate(sizeof *t + slots * sizeof *t->at), *old = heap.table;
    t->slots = slots;
    for (uint32_t class = 0; class <= CLASSES; class++)
        for (struct page *p = heap.pages[class]; p; p = p->next)
            table_put(t, p);
    if (readers)
        t->before = old;
    else
        for (struct table *before; old; old = before) {
            before = old->before;
            heap_release(old);
        }
    __atomic_store_n(&heap.table, t, __ATOMIC_RELEASE);
}

static struct page *page_of(uintptr_t address) {
    struct page *p = mine.last;
    if (p && address - (uintptr_t)p < p->granules * GRANULE)
        return p;
    struct table *t = __atomic_load_n(&heap.table, __ATOMIC_ACQUIRE);
    if (!t)
        return nullptr;
    size_t slot = (size_t)((uint64_t)(address / GRANULE) * 0x9e3779b97f4a7c15u >> 32) & (t->slots - 1);
    for (; (p = __atomic_load_n(&t->at[slot], __ATOMIC_ACQUIRE)); slot = (slot + 1) & (t->slots - 1))
        if (address - (uintptr_t)p < p->granules * GRANULE)
            return mine.last = p;
    return nullptr;
}

// The page and number of the place for a block that `address` points into.
static struct page *place_of(uintptr_t address, uint32_t *index) {
    struct page *p = page_of(address);
    if (!p || address < (uintptr_t)p->first)
        return nullptr;
    size_t at = (address - (uintptr_t)p->first) / p->size;
    *index = (uint32_t)at;
    return at < p->count ? p : nullptr;
}

static void set_bit(const void *at, enum bit bit) {
    uint32_t index;
    struct page *p = place_of((uintptr_t)at, &index);
    if (!p)
        return;
    uint64_t *word = bits_of(p, bit) + index / 64, mask = (uint64_t)1 << index % 64;
    if (!(__atomic_load_n(word, __ATOMIC_RELAXED) & mask))
        __atomic_fetch_or(word, mask, __ATOMIC_RELAXED);
}

// ---- Allocation ----------------------------------------------------------------------------------

// Sizes up to 128 go by sixteen, and larger ones by four steps to each doubling.
static uint32_t class_of(size_t size, uint32_t *whole) {
    if (size <= 128) {
        uint32_t class = (uint32_t)(size - 1) / 16;
        *whole = (class + 1) * 16;
        return class;
    }
    uint32_t shift = 63 - (uint32_t)__builtin_clzll(size - 1); // of the highest bit: 7 for 129 to 256
    uint32_t step = (uint32_t)(size - 1) >> (shift - 2) & 3;
    *whole = (step + 5) << (shift - 2);
    return 8 + (shift - 7) * 4 + step;
}

// With the lock.
static struct page *page_new(uint32_t class, uint32_t size, uint32_t granules, uint32_t count) {
    struct page *p = system_take(granules);
    if (!p)
        __builtin_trap();
    p->size = size;
    p->granules = granules;
    p->count = count;
    size_t head = sizeof *p + BITS * words_of(p) * sizeof *p->bits;
    p->first = (char *)p + (head + 15) / 16 * 16;
    p->next = heap.pages[class];
    heap.pages[class] = p;
    heap.use.pages += granules * GRANULE;
    size_t slots = heap.table ? heap.table->slots : 0, taken = (heap.table ? heap.table->taken : 0) + granules;
    if (taken * 2 <= slots) {
        table_put(heap.table, p);
    } else {
        slots = slots ? slots : 256;
        while (slots < taken * 4)
            slots *= 2;
        table_build(slots, true);
    }
    return p;
}

// As many blocks as fit beside their bits.
static uint32_t fitting(size_t bytes, uint32_t size) {
    uint32_t count = (uint32_t)((bytes - sizeof(struct page)) / size);
    while (sizeof(struct page) + BITS * ((count + 63) / 64) * sizeof(uint64_t) + 15 + (size_t)count * size > bytes)
        count--;
    return count;
}

// Gives this thread a page with room.
static struct page *page_open(uint32_t class, uint32_t whole) {
    lock();
    struct page *p = heap.vacant[class];
    if (p) {
        heap.vacant[class] = p->vacant;
    } else {
        uint32_t granules = whole <= MEDIUM ? 1 : 4;
        p = page_new(class, whole, granules, fitting(granules * GRANULE, whole));
    }
    unlock();
    return mine.open[class] = p;
}

static void *large_block(size_t size) {
    size_t head = (sizeof(struct page) + BITS * sizeof(uint64_t) + 15) / 16 * 16;
    size_t granules = (head + size + GRANULE - 1) / GRANULE;
    if (granules * GRANULE > UINT32_MAX)
        __builtin_trap();
    lock();
    struct page *p = page_new(CLASSES, (uint32_t)(granules * GRANULE - head), (uint32_t)granules, 1);
    unlock();
    bits_of(p, USED)[0] = 1;
    mine.since += granules * GRANULE;
    return p->first;
}

void *heap_block(size_t size) {
    if (!size)
        return nullptr;
    if (size > LARGEST)
        return large_block(size);
    uint32_t whole, class = class_of(size, &whole);
    for (struct page *p = mine.open[class];; p = page_open(class, whole)) {
        uint64_t *used = p ? bits_of(p, USED) : nullptr;
        for (uint32_t word = p ? p->cursor / 64 : 0; p && word * 64 < p->count; word++) {
            if (!~used[word])
                continue;
            uint32_t at = word * 64 + (uint32_t)__builtin_ctzll(~used[word]);
            if (at >= p->count)
                break;
            used[word] |= (uint64_t)1 << at % 64;
            p->cursor = at + 1;
            mine.since += whole;
            return memset(p->first + (size_t)at * whole, 0, whole);
        }
    }
}

void *heap_block_grow(void *at, size_t old, size_t size) {
    uint32_t index;
    struct page *p = at ? place_of((uintptr_t)at, &index) : nullptr;
    if (p && at == p->first + (size_t)index * p->size && size <= p->size)
        return at;
    void *moved = heap_block(size);
    if (old && moved)
        memcpy(moved, at, old < size ? old : size);
    return moved;
}

void heap_block_is_text(const void *at) {
    set_bit(at, IS_TEXT);
}
void heap_share(const void *at) {
    set_bit(at, SHARED);
}
bool heap_is_shared(const void *at) {
    uint32_t index;
    struct page *p = place_of((uintptr_t)at, &index);
    return !p || __atomic_load_n(bits_of(p, SHARED) + index / 64, __ATOMIC_RELAXED) >> index % 64 & 1;
}

// ---- Roots ---------------------------------------------------------------------------------------

void heap_root(const void *at, size_t size) {
    lock();
    bool known = false;
    for (uint32_t i = 0; i < heap.roots.count && !known; i++)
        known = heap.roots.at[i].at == at;
    if (!known) {
        array_push(&heap.roots, ((struct root){at, size, &mine}));
        watch_thread(&mine);
    }
    unlock();
}

static void thread_ends(void *thread) {
    lock();
    uint32_t kept = 0;
    for (uint32_t i = 0; i < heap.roots.count; i++)
        if (heap.roots.at[i].thread != thread)
            heap.roots.at[kept++] = heap.roots.at[i];
    heap.roots.count = kept;
    unlock();
}

void heap_hold(const void *at) {
    lock();
    array_push(&heap.held, at);
    unlock();
}
void heap_let_go(const void *at) {
    lock();
    for (uint32_t i = heap.held.count; i-- > 0;)
        if (heap.held.at[i] == at) {
            heap.held.at[i] = heap.held.at[--heap.held.count];
            break;
        }
    unlock();
}

void heap_owns(const void *at, void (*release)(void *), void *object) {
    lock();
    array_push(&heap.owners, ((struct owner){at, release, object}));
    unlock();
}

// Without the lock: what is released may call the engine.
static void release_gone(void) {
    for (;;) {
        lock();
        struct owner owner = {};
        if (heap.gone.count)
            owner = heap.gone.at[--heap.gone.count];
        unlock();
        if (!owner.release)
            return;
        owner.release(owner.object);
    }
}

// ---- Collection ----------------------------------------------------------------------------------

static void reach(uintptr_t address) {
    uint32_t index;
    struct page *p = place_of(address, &index);
    if (!p)
        return;
    uint32_t word = index / 64;
    uint64_t bit = (uint64_t)1 << index % 64;
    if (!(bits_of(p, USED)[word] & bit))
        return;
    if (bits_of(p, REACHED)[word] & bit) {
        bits_of(p, TWICE)[word] |= bit;
        return;
    }
    bits_of(p, REACHED)[word] |= bit;
    if (bits_of(p, IS_TEXT)[word] & bit)
        return;
    const uintptr_t *at = (const uintptr_t *)(p->first + (size_t)index * p->size);
    array_push(&heap.pending, ((struct span){at, at + p->size / sizeof *at}));
}

__attribute__((no_sanitize("address"))) static void scan(void) {
    while (heap.pending.count) {
        struct span span = heap.pending.at[--heap.pending.count];
        for (; span.at < span.end; span.at++)
            if (*span.at)
                reach(*span.at);
    }
}

// With the lock, while no thread is in an engine call.
static void collect(void) {
    for (uint32_t i = 0; i < heap.held.count; i++)
        reach((uintptr_t)heap.held.at[i]);
    for (uint32_t i = 0; i < heap.roots.count; i++) {
        uintptr_t start = ((uintptr_t)heap.roots.at[i].at + sizeof(uintptr_t) - 1) / sizeof(uintptr_t);
        uintptr_t end = ((uintptr_t)heap.roots.at[i].at + heap.roots.at[i].size) / sizeof(uintptr_t);
        array_push(&heap.pending, ((struct span){(const uintptr_t *)(start * sizeof(uintptr_t)),
                                                 (const uintptr_t *)(end * sizeof(uintptr_t))}));
    }
    scan();
    heap.asked = false;
    uint32_t owned = 0;
    for (uint32_t i = 0; i < heap.owners.count; i++) {
        struct owner owner = heap.owners.at[i];
        uint32_t index;
        struct page *p = place_of((uintptr_t)owner.at, &index);
        if (p && bits_of(p, REACHED)[index / 64] >> index % 64 & 1)
            heap.owners.at[owned++] = owner;
        else
            array_push(&heap.gone, owner);
    }
    heap.owners.count = owned;
    heap.use.blocks = heap.use.bytes = heap.use.since = 0;
    heap.use.times++;
    bool gone = false;
    memset(heap.vacant, 0, sizeof heap.vacant);
    for (uint32_t class = 0; class <= CLASSES; class++)
        for (struct page **at = &heap.pages[class], *p; (p = *at);) {
            uint32_t words = words_of(p), kept = 0;
            uint64_t *used = bits_of(p, USED), *reached = bits_of(p, REACHED), *twice = bits_of(p, TWICE);
            uint64_t *shared = bits_of(p, SHARED), *text = bits_of(p, IS_TEXT);
            for (uint32_t i = 0; i < words; i++) {
                used[i] = reached[i];
                shared[i] &= twice[i];
                text[i] &= reached[i];
                reached[i] = twice[i] = 0;
                kept += (uint32_t)__builtin_popcountll(used[i]);
            }
            if (!kept) {
                *at = p->next;
                heap.use.pages -= p->granules * GRANULE;
                system_give(p);
                gone = true;
                continue;
            }
            p->cursor = 0;
            if (kept < p->count) {
                p->vacant = heap.vacant[class];
                heap.vacant[class] = p;
            }
            heap.use.blocks += kept;
            heap.use.bytes += (size_t)kept * p->size;
            at = &p->next;
        }
    if (gone || (heap.table && heap.table->before))
        table_build(heap.table->slots, false);
}

// What this thread remembers of pages is right until the next collection.
static void renew(void) {
    if (mine.times == heap.use.times)
        return;
    memset(mine.open, 0, sizeof mine.open);
    mine.last = nullptr;
    mine.times = heap.use.times;
}

static bool is_time(void) {
    return heap.use.since > (heap.use.bytes > LEAST_LIMIT ? heap.use.bytes : LEAST_LIMIT);
}

void heap_enter(void) {
    if (mine.depth++)
        return;
    lock();
    if (!heap.running && is_time()) {
        mine.last = nullptr;
        collect();
    }
    heap.running++;
    renew();
    bool gone = heap.gone.count;
    unlock();
    if (gone)
        release_gone();
}

void heap_leave(void) {
    if (--mine.depth)
        return;
    lock();
    heap.running--;
    heap.use.since += mine.since;
    mine.since = 0;
    if (heap.asked && !heap.running) {
        mine.last = nullptr;
        collect();
        renew();
    }
    bool gone = heap.gone.count;
    unlock();
    if (gone)
        release_gone();
}

void heap_ask(void) {
    lock();
    heap.asked = true;
    unlock();
}

void heap_collect(void) {
    lock();
    mine.since = 0;
    mine.last = nullptr;
    collect();
    renew();
    unlock();
    release_gone();
}

void heap_rest(void) {
    lock();
    heap.use.since += mine.since;
    mine.since = 0;
    bool now = is_time();
    unlock();
    if (now)
        heap_collect();
}

struct heap_use heap_use(void) {
    lock();
    struct heap_use use = heap.use;
    unlock();
    use.since += mine.since;
    return use;
}
