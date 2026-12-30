#include "base.h"

#ifdef __wasm__
void *memcpy(void *restrict to, const void *restrict from, size_t size) {
    char *d = to;
    const char *s = from;
    for (; size >= 8; size -= 8, d += 8, s += 8)
        __builtin_memcpy_inline(d, s, 8);
    while (size--)
        *d++ = *s++;
    return to;
}
void *memmove(void *to, const void *from, size_t size) {
    char *d = to;
    const char *s = from;
    if (d <= s || d >= s + size) return memcpy(to, from, size);
    while (size--)
        d[size] = s[size];
    return to;
}
void *memset(void *to, int byte, size_t size) {
    for (char *d = to; size; --size)
        *d++ = (char)byte;
    return to;
}
int memcmp(const void *a, const void *b, size_t size) {
    const unsigned char *x = a, *y = b;
    for (; size; --size, ++x, ++y)
        if (*x != *y) return *x < *y ? -1 : 1;
    return 0;
}
size_t strlen(const char *text) {
    size_t n = 0;
    while (text[n])
        ++n;
    return n;
}

// Blocks come in classes of a power of two and its three quarters. A freed
// block waits for the next request of its class. Arrays grow by half or more,
// so the sizes in use repeat.
struct block {
    uint32_t class, size;
    struct block *next;
};
static_assert(offsetof(struct block, next) == 8);
enum { HEADER = 8, SMALLEST = 16, PAGE = 65536 };
extern unsigned char __heap_base;
static struct block *freed[64];
static uintptr_t unused;

static uint32_t class_of(size_t size, size_t *whole) {
    size_t power = SMALLEST;
    uint32_t class = 0;
    while (power < size) {
        power *= 2;
        class += 2;
    }
    if (power > SMALLEST && power / 4 * 3 >= size) {
        *whole = power / 4 * 3;
        return class - 1;
    }
    *whole = power;
    return class;
}

static void *take(size_t size) {
    size_t whole;
    uint32_t class = class_of(size, &whole);
    struct block *b = freed[class];
    if (b)
        freed[class] = b->next;
    else {
        if (!unused) unused = ((uintptr_t)&__heap_base + 7) & ~(uintptr_t)7;
        uintptr_t end = unused + HEADER + whole;
        uintptr_t have = __builtin_wasm_memory_size(0) * (uintptr_t)PAGE;
        if (end < unused) __builtin_trap();
        if (end > have) {
            size_t more = (end - have + PAGE - 1) / PAGE;
            if (__builtin_wasm_memory_grow(0, more) == (size_t)-1) __builtin_trap();
        }
        b = (struct block *)unused;
        unused = (end + 7) & ~(uintptr_t)7;
    }
    b->class = class;
    b->size = (uint32_t)whole;
    return (char *)b + HEADER;
}

void heap_release(void *at) {
    if (!at) return;
    struct block *b = (struct block *)((char *)at - HEADER);
    b->next = freed[b->class];
    freed[b->class] = b;
}

void *heap_allocate(size_t size) {
    return size ? memset(take(size), 0, size) : nullptr;
}

void *heap_reallocate(void *at, size_t size) {
    if (!size) {
        heap_release(at);
        return nullptr;
    }
    if (!at) return take(size);
    struct block *b = (struct block *)((char *)at - HEADER);
    if (size <= b->size) return at;
    void *moved = take(size);
    memcpy(moved, at, b->size);
    heap_release(at);
    return moved;
}
#else
#include <stdlib.h>

#ifdef COUNT_BLOCKS
int64_t heap_blocks; // in use, for the tests
#define BLOCKS(n) (heap_blocks += (n))
#else
#define BLOCKS(n) ((void)0)
#endif

void *heap_allocate(size_t size) {
    if (!size) return nullptr;
    void *at = calloc(1, size);
    if (!at) abort();
    BLOCKS(1);
    return at;
}

void *heap_reallocate(void *at, size_t size) {
    if (!size) {
        heap_release(at);
        return nullptr;
    }
    if (!at) BLOCKS(1);
    at = realloc(at, size);
    if (!at) abort();
    return at;
}

void heap_release(void *at) {
    if (at) BLOCKS(-1);
    free(at);
}
#endif

// Bytes from `dirty` on are still zero.
struct chunk {
    struct chunk *before;
    size_t used, dirty, size;
    alignas(16) char bytes[];
};
enum : size_t { SMALLEST_CHUNK = 16 << 10, LARGEST_CHUNK = 1 << 20 };

static thread_local struct arena *current;

// With EXACT_COLLECTED, what comes from no arena belongs to the collected heap of `heap.c`.
#ifdef EXACT_COLLECTED
#include "heap.h"
#define UNARENAED(size) heap_block(size)
#define UNARENAED_AGAIN(at, old, size) heap_block_grow(at, old, size)
#else
#define UNARENAED(size) heap_allocate(size)
#define UNARENAED_AGAIN(at, old, size) heap_reallocate(at, size)
#endif

bool arena_is_open(void) {
    return current;
}

static size_t rounded(size_t size) {
    return (size + 15) & ~(size_t)15;
}

void arena_open(struct arena *a) {
    a->outer = current;
    current = a;
}

static void give_up(struct chunk *c) {
    for (struct chunk *before; c; c = before) {
        before = c->before;
        heap_release(c);
    }
}

void arena_leave(struct arena *a) {
    current = a->outer;
}

void arena_close(struct arena *a) {
    arena_leave(a);
    struct chunk *c = a->chunk;
    if (!c) return;
    give_up(c->before);
    c->before = nullptr;
    c->used = 0;
}

void arena_free(struct arena *a) {
    give_up(a->chunk);
    *a = (struct arena){};
}

static void *chunk_take(struct chunk *c, size_t size) {
    char *at = c->bytes + c->used;
    if (c->used < c->dirty) memset(at, 0, size < c->dirty - c->used ? size : c->dirty - c->used);
    c->used += size;
    if (c->dirty < c->used) c->dirty = c->used;
    return at;
}

static struct chunk *chunk_new(size_t size, struct chunk *before) {
    struct chunk *c = heap_allocate(sizeof *c + size);
    c->size = size;
    c->before = before;
    return c;
}

void *allocate(size_t size) {
    if (!size) return nullptr;
    if (!current) return UNARENAED(size);
    size = rounded(size);
    struct chunk *c = current->chunk;
    if (c && size <= c->size - c->used) return chunk_take(c, size);
    if (c && size > LARGEST_CHUNK / 4) {
        // A large block of its own leaves the rest of the chunk in use.
        c->before = chunk_new(size, c->before);
        return chunk_take(c->before, size);
    }
    size_t next = c ? c->size * 2 : SMALLEST_CHUNK;
    if (next > LARGEST_CHUNK) next = LARGEST_CHUNK;
    current->chunk = chunk_new(next < size ? size : next, c);
    return chunk_take(current->chunk, size);
}

void *reallocate(void *at, size_t old, size_t size) {
    if (!current) return UNARENAED_AGAIN(at, old, size);
    struct chunk *c = current->chunk;
    if (at && c && size >= old && (char *)at + rounded(old) == c->bytes + c->used
        && rounded(size) - rounded(old) <= c->size - c->used) {
        // The last block grows in place.
        c->used += rounded(size) - rounded(old);
        if (c->dirty < c->used) c->dirty = c->used;
        return at;
    }
    void *moved = allocate(size);
    if (old) memcpy(moved, at, old < size ? old : size);
    return moved;
}

void release(void *at) {
#ifdef EXACT_COLLECTED
    (void)at;
#else
    if (!current) heap_release(at);
#endif
}

static uint32_t next_room(uint32_t room, uint32_t need) {
    uint32_t next = room + room / 2 + 4;
    return next < need ? need : next;
}

void heap_reserve_bytes(void **at, uint32_t *room, uint32_t need, size_t size) {
    *room = next_room(*room, need);
    *at = heap_reallocate(*at, *room * size);
}

void array_reserve_bytes(void **at, uint32_t *room, uint32_t need, size_t size) {
    uint32_t next = next_room(*room, need);
    *at = reallocate(*at, *room * size, next * size);
    *room = next;
}

struct slice slice_of(const char *terminated) {
    return (struct slice){terminated, (uint32_t)strlen(terminated)};
}
bool slice_equal(struct slice a, struct slice b) {
    return a.length == b.length && (!a.length || !memcmp(a.at, b.at, a.length));
}
bool slice_is(struct slice a, const char *terminated) {
    return slice_equal(a, slice_of(terminated));
}
bool slice_starts(struct slice a, struct slice prefix) {
    return a.length >= prefix.length && (!prefix.length || !memcmp(a.at, prefix.at, prefix.length));
}
bool slice_ends(struct slice a, struct slice suffix) {
    return a.length >= suffix.length
           && (!suffix.length || !memcmp(a.at + a.length - suffix.length, suffix.at, suffix.length));
}
struct slice slice_from(struct slice a, uint32_t start) {
    return (struct slice){a.at + start, a.length - start};
}

// A match of one byte is found directly. Longer needles use the period of the
// needle (Crochemore and Perrin's two-way search is not worth its size here),
// so the worst case is bounded by skipping with the last byte's distance.
uint32_t slice_find(struct slice a, struct slice needle, uint32_t from) {
    uint32_t n = needle.length;
    if (from > a.length || n > a.length - from) return NONE;
    if (!n) return from;
    uint32_t skip[256];
    if (n > 3 && a.length - from > 256) {
        for (uint32_t i = 0; i < 256; ++i)
            skip[i] = n;
        for (uint32_t i = 0; i + 1 < n; ++i)
            skip[(unsigned char)needle.at[i]] = n - 1 - i;
        for (uint32_t i = from; i <= a.length - n;) {
            unsigned char last = (unsigned char)a.at[i + n - 1];
            if (last == (unsigned char)needle.at[n - 1] && !memcmp(a.at + i, needle.at, n - 1)) return i;
            i += skip[last];
        }
        return NONE;
    }
    for (uint32_t i = from; i <= a.length - n; ++i)
        if (a.at[i] == needle.at[0] && !memcmp(a.at + i, needle.at, n)) return i;
    return NONE;
}

int slice_compare(struct slice a, struct slice b) {
    uint32_t common = min_u32(a.length, b.length);
    int order = common ? memcmp(a.at, b.at, common) : 0;
    return order ? order : (a.length > b.length) - (a.length < b.length);
}

uint64_t slice_hash(struct slice a) {
    uint64_t h = 0xcbf29ce484222325u;
    for (uint32_t i = 0; i < a.length; ++i)
        h = (h ^ (unsigned char)a.at[i]) * 0x100000001b3u;
    return h ^ h >> 32;
}

static void builder_reserve(struct builder *b, uint32_t more) {
    uint32_t need = b->length + more + 1;
    if (need > b->room) {
        uint32_t next = b->room + b->room / 2 + 16;
        next = next < need ? need : next;
        b->at = reallocate(b->at, b->room, next);
        b->room = next;
#ifdef EXACT_COLLECTED
        if (!current) heap_block_is_text(b->at);
#endif
    }
}
void put(struct builder *b, struct slice text) {
    builder_reserve(b, text.length);
    if (text.length) memcpy(b->at + b->length, text.at, text.length);
    b->length += text.length;
    b->at[b->length] = 0;
}
void put_byte(struct builder *b, char byte) {
    put(b, (struct slice){&byte, 1});
}
void put_bytes(struct builder *b, char byte, uint32_t count) {
    builder_reserve(b, count);
    memset(b->at + b->length, byte, count);
    b->length += count;
    b->at[b->length] = 0;
}
void put_text(struct builder *b, const char *terminated) {
    put(b, slice_of(terminated));
}
void put_unsigned(struct builder *b, uint64_t n) {
    char digits[20];
    int i = sizeof digits;
    do
        digits[--i] = (char)('0' + n % 10);
    while (n /= 10);
    put(b, (struct slice){digits + i, (uint32_t)(sizeof digits - (size_t)i)});
}
void put_integer(struct builder *b, int64_t n) {
    if (n < 0) put_byte(b, '-');
    put_unsigned(b, n < 0 ? 0 - (uint64_t)n : (uint64_t)n);
}
void put_code_point(struct builder *b, uint32_t c) {
    char bytes[4];
    uint32_t n = 0;
    if (c < 0x80)
        bytes[n++] = (char)c;
    else if (c < 0x800) {
        bytes[n++] = (char)(0xc0 | c >> 6);
        bytes[n++] = (char)(0x80 | (c & 63));
    } else if (c < 0x10000) {
        bytes[n++] = (char)(0xe0 | c >> 12);
        bytes[n++] = (char)(0x80 | (c >> 6 & 63));
        bytes[n++] = (char)(0x80 | (c & 63));
    } else {
        bytes[n++] = (char)(0xf0 | c >> 18);
        bytes[n++] = (char)(0x80 | (c >> 12 & 63));
        bytes[n++] = (char)(0x80 | (c >> 6 & 63));
        bytes[n++] = (char)(0x80 | (c & 63));
    }
    put(b, (struct slice){bytes, n});
}
void builder_free(struct builder *b) {
    release(b->at);
    *b = (struct builder){};
}

uint32_t next_code_point(struct slice text, uint32_t *offset) {
    const unsigned char *p = (const unsigned char *)text.at + *offset;
    uint32_t c = p[0];
    if (c < 0x80) {
        *offset += 1;
        return c;
    }
    if (c < 0xe0) {
        *offset += 2;
        return (c & 31) << 6 | (p[1] & 63);
    }
    if (c < 0xf0) {
        *offset += 3;
        return (c & 15) << 12 | (p[1] & 63u) << 6 | (p[2] & 63);
    }
    *offset += 4;
    return (c & 7) << 18 | (p[1] & 63u) << 12 | (p[2] & 63u) << 6 | (p[3] & 63);
}

size_t valid_utf8_length(const char *bytes, size_t size) {
    const unsigned char *start = (const unsigned char *)bytes, *p = start, *end = p + size;
    while (p < end) {
        unsigned char c = *p;
        int more = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : -1;
        if (more < 0 || end - p <= more) break;
        if (more) {
            // The second byte also excludes overlong forms, surrogates and
            // values above U+10FFFF (Unicode, table 3-7).
            unsigned char low = c == 0xe0 ? 0xa0 : c == 0xf0 ? 0x90 : 0x80;
            unsigned char high = c == 0xed ? 0x9f : c == 0xf4 ? 0x8f : 0xbf;
            bool good = p[1] >= low && p[1] <= high;
            for (int i = 2; i <= more; ++i)
                good &= (p[i] & 0xc0) == 0x80;
            if (!good) break;
        }
        p += more + 1;
    }
    return (size_t)(p - start);
}
bool valid_utf8(const char *bytes, size_t size) {
    return valid_utf8_length(bytes, size) == size;
}

uint32_t utf16_length(struct slice text) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < text.length; ++i) {
        unsigned char c = (unsigned char)text.at[i];
        n += (c & 0xc0) != 0x80;
        n += c >= 0xf0;
    }
    return n;
}

uint32_t utf16_offset(struct slice text, uint32_t units) {
    uint32_t at = 0;
    while (units && at < text.length) {
        uint32_t next = at;
        uint32_t width = next_code_point(text, &next) > 0xffff ? 2 : 1;
        if (width > units) return at;
        units -= width;
        at = next;
    }
    return at;
}

// Code points above U+FFFF start with a surrogate, which sorts before U+E000.
int utf16_compare(struct slice a, struct slice b) {
    uint32_t n = min_u32(a.length, b.length), i = 0;
    while (i < n && a.at[i] == b.at[i])
        ++i;
    if (i == n) return (a.length > b.length) - (a.length < b.length);
    while (i && ((unsigned char)a.at[i] & 0xc0) == 0x80)
        --i;
    uint32_t j = i, k = i;
    uint32_t x = next_code_point(a, &j), y = next_code_point(b, &k);
    if ((x > 0xffff) != (y > 0xffff)) {
        x = x > 0xffff ? 0xd800 + ((x - 0x10000) >> 10) : x;
        y = y > 0xffff ? 0xd800 + ((y - 0x10000) >> 10) : y;
    }
    return (x > y) - (x < y);
}
