// Memory, growable arrays and UTF-8 text for the engine. The Web build has no
// C library, so everything the engine needs from one is declared here.
#ifndef ENGINE_BASE_H
#define ENGINE_BASE_H
#include <stddef.h>
#include <stdint.h>

#ifdef __wasm__
void *memcpy(void *restrict to, const void *restrict from, size_t size);
void *memmove(void *to, const void *from, size_t size);
void *memset(void *to, int byte, size_t size);
int memcmp(const void *a, const void *b, size_t size);
size_t strlen(const char *text);
#else
#include <string.h>
#endif

// The absent row, handle, or plan reference.
enum : uint32_t { NONE = UINT32_MAX };

// Running out of memory ends the process: a turn could not be undone without
// more of it. A size of zero gives a null pointer.
[[nodiscard]] void *heap_allocate(size_t size); // zeroed
[[nodiscard]] void *heap_reallocate(void *at, size_t size);
void heap_release(void *at);

// While an arena is open, `allocate` takes from the innermost one and `release`
// does nothing. With none open these are the heap.
struct arena {
    struct arena *outer;
    struct chunk *chunk;
};
void arena_open(struct arena *a);
void arena_leave(struct arena *a);         // what came from it stays
bool arena_is_open(void);
void arena_close(struct arena *a);         // gives up all of it, and keeps a block for the next use
void arena_free(struct arena *a);          // of an arena that is not open
[[nodiscard]] void *allocate(size_t size); // zeroed
[[nodiscard]] void *reallocate(void *at, size_t old, size_t size);
void release(void *at);

// A growable array on the heap. New elements are not initialized.
#define ARRAY(type)                                                                                          \
    struct {                                                                                                 \
        type *at;                                                                                            \
        uint32_t count, room;                                                                                \
    }
void heap_reserve_bytes(void **at, uint32_t *room, uint32_t need, size_t size);
#define array_reserve(array, need)                                                                           \
    ((need) > (array)->room                                                                                  \
         ? heap_reserve_bytes((void **)&(array)->at, &(array)->room, (need), sizeof *(array)->at)            \
         : (void)0)
#define array_push(array, ...)                                                                               \
    do {                                                                                                     \
        array_reserve((array), (array)->count + 1);                                                          \
        (array)->at[(array)->count++] = (__VA_ARGS__);                                                       \
    } while (0)
#define array_free(array)                                                                                    \
    (heap_release((array)->at), (array)->at = nullptr, (array)->count = (array)->room = 0)
// The same growth for memory of the open arena.
void array_reserve_bytes(void **at, uint32_t *room, uint32_t need, size_t size);

// Borrowed UTF-8 text. It can contain U+0000.
struct slice {
    const char *at;
    uint32_t length;
};
#define TEXT(literal) ((struct slice){"" literal, sizeof literal - 1})
struct slice slice_of(const char *terminated);
bool slice_equal(struct slice a, struct slice b);
bool slice_is(struct slice a, const char *terminated);
bool slice_starts(struct slice a, struct slice prefix);
bool slice_ends(struct slice a, struct slice suffix);
struct slice slice_from(struct slice a, uint32_t start);
// The byte offset of the first match at or after `from`, or NONE.
uint32_t slice_find(struct slice a, struct slice needle, uint32_t from);
// Byte order, which is also the order of code points.
int slice_compare(struct slice a, struct slice b);
uint64_t slice_hash(struct slice a);

// Text under construction. It is terminated after every operation.
struct builder {
    char *at;
    uint32_t length, room;
};
void put(struct builder *b, struct slice text);
void put_byte(struct builder *b, char byte);
void put_bytes(struct builder *b, char byte, uint32_t count);
void put_text(struct builder *b, const char *terminated);
void put_unsigned(struct builder *b, uint64_t n);
void put_integer(struct builder *b, int64_t n);
void put_code_point(struct builder *b, uint32_t code);
void builder_free(struct builder *b);
static inline struct slice built(const struct builder *b) {
    return (struct slice){b->at ? b->at : "", b->length};
}

// The code point at `*offset`, which then moves past it. The text is valid.
uint32_t next_code_point(struct slice text, uint32_t *offset);
// Bytes from outside the engine.
bool valid_utf8(const char *bytes, size_t size);
size_t valid_utf8_length(const char *bytes, size_t size); // of the well-formed part at the start
// JavaScript counts and indexes text in UTF-16 code units.
uint32_t utf16_length(struct slice text);
// The byte offset of a UTF-16 index, clamped to the end. An index inside a
// surrogate pair gives the start of its code point.
uint32_t utf16_offset(struct slice text, uint32_t units);
int utf16_compare(struct slice a, struct slice b);
static inline bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static inline uint32_t min_u32(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}
static inline uint32_t max_u32(uint32_t a, uint32_t b) {
    return a > b ? a : b;
}

// The bits of a number and the number with these bits.
static inline uint64_t double_bits(double n) {
    uint64_t bits;
    memcpy(&bits, &n, sizeof bits);
    return bits;
}
static inline double bits_double(uint64_t bits) {
    double n;
    memcpy(&n, &bits, sizeof n);
    return n;
}
static inline uint32_t float_bits(float n) {
    uint32_t bits;
    memcpy(&bits, &n, sizeof bits);
    return bits;
}
static inline float bits_float(uint32_t bits) {
    float n;
    memcpy(&n, &bits, sizeof n);
    return n;
}
#endif
