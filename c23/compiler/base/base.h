// What every file of the compiler uses: memory, lists, maps, text and messages.
//
// A compile allocates from one arena and frees it whole at the end, so nothing
// here is released. Text is immutable and shared freely.
#ifndef COMPILER_BASE_H
#define COMPILER_BASE_H
#include "flags.h"
#include "../../engine/base.h"
#include "../../engine/real.h"
#include "any.h"
#include <float.h>
#include <math.h>

// These give the same bits on every platform, which the C library does not promise.
#define sin(x) real_sin(x)
#define cos(x) real_cos(x)
#define exp(x) real_exp(x)
#define expm1(x) real_expm1(x)
#define log(x) real_log(x)
#define pow(x, y) real_pow(x, y)
#define cbrt(x) real_cbrt(x)
#define atan2(y, x) real_atan2(y, x)
#define hypot(x, y) real_hypot(x, y)

// ---- Memory ------------------------------------------------------------------

// Allocations between the two calls come from an arena of the calling thread.
struct arena *arena_begin(void);
void arena_end(struct arena *arena);
// State outside any value, such as a cache that the first use fills, is `thread_local` and zero when
// a compile begins. Name it here before the first write: `arena_end` clears it, because it
// can point into the memory that goes.
void clear_at_end(void *at, size_t size);

// Zeroed memory for one value, and a copy of a value.
#define NEW(type) ((type *)allocate(sizeof(type)))
#define BOX(...)                                                                                   \
    ({                                                                                             \
        typeof_unqual(__VA_ARGS__) boxed_ = __VA_ARGS__;                                           \
        (typeof_unqual(boxed_) *)copied(&boxed_, sizeof boxed_);                                   \
    })
void *copied(const void *at, size_t size);

// A state the compiler never reaches ends it with the message.
[[noreturn]] void panic(struct slice message);
#define UNREACHABLE(text) panic(TEXT(text))
// Moves a value out of a place and leaves zeroed memory there, or `value`.
#define TAKE(place)                                                                                \
    ({                                                                                             \
        typeof_unqual(place) place_ = (place);                                                     \
        typeof_unqual(*place_) taken_ = *place_;                                                   \
        *place_ = (typeof_unqual(taken_)){};                                                       \
        taken_;                                                                                    \
    })
#define REPLACE(place, ...)                                                                        \
    ({                                                                                             \
        typeof_unqual(place) place_ = (place);                                                     \
        typeof_unqual(*place_) value_ = __VA_ARGS__, taken_ = *place_;                             \
        *place_ = value_;                                                                          \
        taken_;                                                                                    \
    })
#define SWAP(a, b)                                                                                 \
    do {                                                                                           \
        typeof_unqual(a) a_ = (a), b_ = (b);                                                       \
        typeof_unqual(*a_) kept_ = *a_;                                                            \
        *a_ = *b_;                                                                                 \
        *b_ = kept_;                                                                               \
    } while (0)
// A value with more than one owner. `SHARE(x)` gives another owner the same pointer. `OWN(&x, copy)`
// comes before a change of what `x` points to: where the value can have another owner, `copy`, an
// expression for a copy of the value, takes its place.
#define SHARE(...)                                                                                 \
    ({                                                                                             \
        typeof_unqual(__VA_ARGS__) shared_ = __VA_ARGS__;                                          \
        mark_shared(shared_); \
        shared_;                                                                                   \
    })
#define OWN(place, ...)                                                                            \
    do {                                                                                           \
        typeof_unqual(place) owned_ = (place);                                                     \
        if (is_shared(*owned_)) *owned_ = BOX(__VA_ARGS__);                                        \
    } while (0)
void mark_shared(const void *at);
bool is_shared(const void *at); // may have another owner

// What the host keeps a pointer to stays until it gives it back.
void *hold(void *at);
void let_go(void *at);

// The body of a function that is still to be translated.
#define UNTRANSLATED panic(format("{} is not translated yet", __func__))

// Leave the function when a fallible call refuses. Its error is already written.
#define TRY(call)                                                                                  \
    do {                                                                                           \
        if (!(call))                                                                               \
            return false;                                                                          \
    } while (0)

// ---- Lists --------------------------------------------------------------------

// A list type is `struct NAME { type *at; uint32_t count, room; }`. The macros
// take a pointer to a list they change, and a list they read by value.
#define LIST(name, type)                                                                           \
    struct name {                                                                                  \
        type *at;                                                                                  \
        uint32_t count, room;                                                                      \
    }
#define EACH(item, list)                                                                           \
    for (typeof_unqual(list) item##_list_ = (list), *item##_once_ = &item##_list_; item##_once_; item##_once_ = nullptr) \
        for (typeof_unqual(item##_list_.at) item = item##_list_.at, item##_end_ = item + item##_list_.count; \
             item != item##_end_; item++)
#define EACH_BACK(item, list)                                                                      \
    for (typeof_unqual(list) item##_list_ = (list), *item##_once_ = &item##_list_; item##_once_; item##_once_ = nullptr) \
        for (typeof_unqual(item##_list_.at) item = item##_list_.at + item##_list_.count;           \
             item != item##_list_.at && (item--, true);)
#define PUSH(list, ...)                                                                            \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        typeof_unqual(*list_->at) value_ = __VA_ARGS__;                                            \
        if (list_->count >= list_->room)                                                           \
            list_grow((void **)&list_->at, &list_->room, list_->count, 1, sizeof value_);          \
        list_->at[list_->count++] = value_;                                                        \
    } while (0)
#define EXTEND(list, other)                                                                        \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        typeof_unqual(*list_) other_ = (other);                                                    \
        if (list_->count + other_.count > list_->room)                                             \
            list_grow((void **)&list_->at, &list_->room, list_->count, other_.count, sizeof *list_->at); \
        if (other_.count)                                                                          \
            memmove(list_->at + list_->count, other_.at, other_.count * sizeof *list_->at);        \
        list_->count += other_.count;                                                              \
    } while (0)
#define INSERT(list, index, ...)                                                                   \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        typeof_unqual(*list_->at) value_ = __VA_ARGS__;                                            \
        uint32_t index_ = (uint32_t)(index);                                                       \
        if (list_->count >= list_->room)                                                           \
            list_grow((void **)&list_->at, &list_->room, list_->count, 1, sizeof value_);          \
        memmove(list_->at + index_ + 1, list_->at + index_, (list_->count - index_) * sizeof value_); \
        list_->at[index_] = value_;                                                                \
        list_->count++;                                                                            \
    } while (0)
// Remove `many` elements from `index` on; the later ones move down.
#define REMOVE(list, index, many)                                                                  \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        uint32_t index_ = (uint32_t)(index), many_ = (uint32_t)(many);                             \
        list_->count -= many_;                                                                     \
        if (list_->count > index_)                                                                 \
            memmove(list_->at + index_, list_->at + index_ + many_, (list_->count - index_) * sizeof *list_->at); \
    } while (0)
// Keep the elements for which `test`, an expression over the pointer `item`, holds.
#define RETAIN(item, list, test)                                                                   \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        uint32_t kept_ = 0;                                                                        \
        for (uint32_t index_ = 0; index_ < list_->count; index_++) {                               \
            typeof_unqual(list_->at) item = &list_->at[index_];                                    \
            if (test) {                                                                            \
                if (kept_ != index_)                                                               \
                    list_->at[kept_] = *item;                                                      \
                kept_++;                                                                           \
            }                                                                                      \
        }                                                                                          \
        list_->count = kept_;                                                                      \
    } while (0)
// The first and last elements, or null.
#define FIRST(list) ((list).count ? &(list).at[0] : nullptr)
#define LAST(list) ((list).count ? &(list).at[(list).count - 1] : nullptr)
// Remove the last element and point to it, or null. It stays readable until the next push.
#define POP(list)                                                                                  \
    ({                                                                                             \
        typeof_unqual(list) popped_ = (list);                                                      \
        popped_->count ? &popped_->at[--popped_->count] : nullptr;                                 \
    })
// Remove the first element and point to it, or null, without moving the others. It stays readable.
#define POP_FRONT(list)                                                                            \
    ({                                                                                             \
        typeof_unqual(list) popped_ = (list);                                                      \
        if (popped_->count)                                                                        \
            popped_->count--, popped_->room -= popped_->room != 0;                                 \
        else                                                                                       \
            popped_ = nullptr;                                                                     \
        popped_ ? popped_->at++ : nullptr;                                                         \
    })
// The smaller and the larger of two values, and a value kept between two, by a `compare` function.
#define MIN_OF(compare, a, b)                                                                      \
    ({                                                                                             \
        typeof_unqual(a) a_ = (a);                                                                 \
        typeof_unqual(b) b_ = (b);                                                                 \
        compare(b_, a_) < 0 ? b_ : a_;                                                             \
    })
#define MAX_OF(compare, a, b)                                                                      \
    ({                                                                                             \
        typeof_unqual(a) a_ = (a);                                                                 \
        typeof_unqual(b) b_ = (b);                                                                 \
        compare(b_, a_) < 0 ? a_ : b_;                                                             \
    })
#define CLAMP_OF(compare, x, low, high)                                                            \
    ({                                                                                             \
        typeof_unqual(x) x_ = (x), low_ = (low), high_ = (high);                                   \
        compare(x_, low_) < 0 ? low_ : compare(x_, high_) > 0 ? high_ : x_;                        \
    })
// Elements `start` to `end`, sharing memory. Pushing to the result copies it first.
#define SUBLIST(list, start, end)                                                                  \
    ({                                                                                             \
        typeof_unqual(list) whole_ = (list);                                                       \
        uint32_t start_ = (uint32_t)(start);                                                       \
        (typeof_unqual(whole_)){whole_.at ? whole_.at + start_ : nullptr, (uint32_t)(end) - start_, 0}; \
    })
// The same elements in other memory; what they point to is shared.
#define COPY(list)                                                                                 \
    ({                                                                                             \
        typeof_unqual(list) source_ = (list);                                                      \
        (typeof_unqual(source_)){copied(source_.at, source_.count * sizeof *source_.at), source_.count, source_.count}; \
    })
#define REVERSE(list)                                                                              \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        for (uint32_t low_ = 0, high_ = list_->count; low_ + 1 < high_; low_++) {                  \
            typeof_unqual(*list_->at) moved_ = list_->at[low_];                                    \
            list_->at[low_] = list_->at[--high_];                                                  \
            list_->at[high_] = moved_;                                                             \
        }                                                                                          \
    } while (0)
// A list of the given elements: `LIST_OF(struct span_list, a, b)`.
#define LIST_OF(type, ...)                                                                         \
    ({                                                                                             \
        typeof_unqual(*(type){}.at) elements_[] = {__VA_ARGS__};                                   \
        (type){copied(elements_, sizeof elements_), sizeof elements_ / sizeof *elements_, sizeof elements_ / sizeof *elements_}; \
    })
// The same over an array with static storage: `static const struct slice NAMES[] = …`.
#define LIST_AT(type, array) ((type){(void *)(array), sizeof(array) / sizeof *(array), 0})
void list_grow(void **at, uint32_t *room, uint32_t count, uint32_t more, size_t size);

// An order of two values, less than zero when the first comes first.
typedef int order(const void *a, const void *b);
int slice_order(const void *a, const void *b);
int u32_order(const void *a, const void *b);
int size_order(const void *a, const void *b);
// Stable, like every sort of the compiler. `SORT_WITH` passes a context first.
#define SORT(list, by)                                                                             \
    do {                                                                                           \
        typeof_unqual(list) sorted_ = (list);                                                      \
        sort(sorted_->at, sorted_->count, sizeof *sorted_->at, by);                                \
    } while (0)
#define SORT_WITH(list, by, context)                                                               \
    do {                                                                                           \
        typeof_unqual(list) sorted_ = (list);                                                      \
        sort_with(sorted_->at, sorted_->count, sizeof *sorted_->at, by, context);                  \
    } while (0)
void sort(void *at, uint32_t count, size_t size, order *by);
void sort_with(void *at, uint32_t count, size_t size, int (*by)(void *context, const void *a, const void *b),
               void *context);
// Drop each element equal to the one before it, for `Vec::dedup`.
#define DEDUP(list, by)                                                                            \
    do {                                                                                           \
        typeof_unqual(list) list_ = (list);                                                        \
        uint32_t kept_ = 0;                                                                        \
        for (uint32_t index_ = 0; index_ < list_->count; index_++)                                 \
            if (!kept_ || by(&list_->at[kept_ - 1], &list_->at[index_]) != 0)                      \
                list_->at[kept_++] = list_->at[index_];                                            \
        list_->count = kept_;                                                                      \
    } while (0)

// ---- Maps and sets -------------------------------------------------------------

// Both are lists sorted by key, so `EACH` visits them in key order: the members
// of a set, and `struct NAME_entry { key; value; }` of a map. A place returned
// by a function holds until the next change of the map.
//
//   V *NAME_get(map, key)               null when absent
//   bool NAME_has(map, key)
//   V *NAME_put(&map, key, value)       replaces the value; the old key stays
//   V *NAME_entry(&map, key, &fresh)    adds a zeroed value when absent; `fresh` may be null
//   bool NAME_remove(&map, key, &value) false when absent; `value` may be null
//   bool SET_has(set, item), SET_add(&set, item) false when it was there, SET_remove(&set, item)
#define MAP(name, key_type, value_type, by)                                                        \
    struct name##_entry {                                                                          \
        key_type key;                                                                              \
        value_type value;                                                                          \
    };                                                                                             \
    LIST(name, struct name##_entry);                                                               \
    MAP_FUNCTIONS(name, key_type, value_type, by)
#define MAP_FUNCTIONS(name, key_type, value_type, by)                                              \
    [[maybe_unused]] static inline value_type *name##_get(struct name map, key_type key) {         \
        uint32_t index = sorted_find(map.at, map.count, sizeof *map.at, &key, by);                 \
        return index == NONE ? nullptr : &map.at[index].value;                                     \
    }                                                                                              \
    [[maybe_unused]] static inline bool name##_has(struct name map, key_type key) {                \
        return sorted_find(map.at, map.count, sizeof *map.at, &key, by) != NONE;                   \
    }                                                                                              \
    [[maybe_unused]] static inline value_type *name##_entry(struct name *map, key_type key, bool *fresh) { \
        bool added;                                                                                \
        uint32_t index = sorted_add((void **)&map->at, &map->count, &map->room, sizeof *map->at, &key, sizeof key, by, &added); \
        if (fresh)                                                                                 \
            *fresh = added;                                                                        \
        return &map->at[index].value;                                                              \
    }                                                                                              \
    [[maybe_unused]] static inline value_type *name##_put(struct name *map, key_type key, value_type value) { \
        value_type *place = name##_entry(map, key, nullptr);                                       \
        *place = value;                                                                            \
        return place;                                                                              \
    }                                                                                              \
    [[maybe_unused]] static inline bool name##_remove(struct name *map, key_type key, value_type *value) { \
        uint32_t index = sorted_find(map->at, map->count, sizeof *map->at, &key, by);              \
        if (index == NONE)                                                                         \
            return false;                                                                          \
        if (value)                                                                                 \
            *value = map->at[index].value;                                                         \
        REMOVE(map, index, 1);                                                                     \
        return true;                                                                               \
    }                                                                                              \
    static_assert(true)
#define SET(name, type, by)                                                                        \
    LIST(name, type);                                                                              \
    SET_FUNCTIONS(name, type, by)
#define SET_FUNCTIONS(name, type, by)                                                              \
    [[maybe_unused]] static inline bool name##_has(struct name set, type item) {                   \
        return sorted_find(set.at, set.count, sizeof *set.at, &item, by) != NONE;                  \
    }                                                                                              \
    [[maybe_unused]] static inline bool name##_add(struct name *set, type item) {                  \
        bool added;                                                                                \
        sorted_add((void **)&set->at, &set->count, &set->room, sizeof *set->at, &item, sizeof item, by, &added); \
        return added;                                                                              \
    }                                                                                              \
    [[maybe_unused]] static inline bool name##_remove(struct name *set, type item) {               \
        uint32_t index = sorted_find(set->at, set->count, sizeof *set->at, &item, by);             \
        if (index == NONE)                                                                         \
            return false;                                                                          \
        REMOVE(set, index, 1);                                                                     \
        return true;                                                                               \
    }                                                                                              \
    static_assert(true)
// Entries begin with their key. `sorted_find` gives NONE when it is absent;
// `sorted_place` gives the first entry that is not before the key.
uint32_t sorted_find(const void *at, uint32_t count, size_t size, const void *key, order *by);
uint32_t sorted_place(const void *at, uint32_t count, size_t size, const void *key, order *by);
uint32_t sorted_add(void **at, uint32_t *count, uint32_t *room, size_t size, const void *key, size_t key_size,
                    order *by, bool *added);

// Numbers found by the hash of what they name, which the caller holds.
struct hash_index {
    struct hash_place {
        uint64_t hash;
        uint32_t number;
        bool used;
    } *at;
    uint32_t count, room; // `room` is a power of two or zero
};
// The number under `hash` for which `equal` holds, or `NONE`.
uint32_t hash_index_find(struct hash_index index, uint64_t hash, bool (*equal)(void *context, uint32_t number),
                         void *context);
void hash_index_add(struct hash_index *index, uint64_t hash, uint32_t number); // one that it does not have
bool hash_index_remove(struct hash_index *index, uint64_t hash, uint32_t number);
// A hash of several values: `h = hash_add(hash_add(0, a), b)`.
static inline uint64_t hash_add(uint64_t h, uint64_t value) {
    h = (h ^ value) * 0x9E3779B97F4A7C15u;
    return h ^ h >> 32;
}

// ---- Text --------------------------------------------------------------------

struct slice_list {
    struct slice *at;
    uint32_t count, room;
};
struct slice_set {
    struct slice *at;
    uint32_t count, room;
};
SET_FUNCTIONS(slice_set, struct slice, slice_order);
#define TEXTS(...) LIST_OF(struct slice_list, __VA_ARGS__)

static inline struct slice slice_to(struct slice a, uint32_t end) { return (struct slice){a.at, end}; }
static inline struct slice slice_range(struct slice a, uint32_t start, uint32_t end) {
    return (struct slice){a.at + start, end - start};
}
struct slice slice_copy(struct slice a);
bool slice_contains(struct slice a, struct slice needle);
uint32_t slice_rfind(struct slice a, struct slice needle); // the last match, or NONE
// Whether the text is one of the literals: `slice_in(name, "a", "b")`.
#define slice_in(a, ...)                                                                           \
    slice_any(a, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
bool slice_any(struct slice a, const char *const *literals, uint32_t count);
char *slice_c(struct slice a); // a copy that ends in a zero byte
bool slice_list_has(struct slice_list list, struct slice item);
bool slice_equal_ignore_case(struct slice a, struct slice b); // ASCII letters
bool slice_is_ignore_case(struct slice a, const char *terminated);
// The rest of the text, written only when it has the affix.
bool slice_strip_prefix(struct slice a, struct slice prefix, struct slice *rest);
bool slice_strip_suffix(struct slice a, struct slice suffix, struct slice *rest);
// Around the first (last) separator. False without one. The outputs may be null.
bool slice_split_once(struct slice a, struct slice separator, struct slice *before, struct slice *after);
bool slice_rsplit_once(struct slice a, struct slice separator, struct slice *before, struct slice *after);
struct slice_list slice_split(struct slice a, struct slice separator); // at least one piece
struct slice_list slice_split_whitespace(struct slice a);              // no empty pieces
struct slice_list slice_split_ascii_whitespace(struct slice a);
struct slice_list slice_lines(struct slice a); // without the line ends, as `str::lines`
struct slice slice_trim(struct slice a);       // Unicode White_Space
struct slice slice_trim_start(struct slice a);
struct slice slice_trim_end(struct slice a);
// Any of the characters of `set`, as `trim_matches` with characters.
struct slice slice_trim_of(struct slice a, struct slice set);
struct slice slice_trim_start_of(struct slice a, struct slice set);
struct slice slice_trim_end_of(struct slice a, struct slice set);
struct slice slice_ascii_lower(struct slice a);
struct slice slice_ascii_upper(struct slice a);
struct slice slice_replace(struct slice a, struct slice from, struct slice to);
struct slice slice_replace_first(struct slice a, struct slice from, struct slice to);
struct slice slice_repeat(struct slice a, uint32_t times);
struct slice slice_join(struct slice_list list, struct slice separator);
uint32_t slice_count(struct slice a, struct slice needle); // matches that do not overlap
bool slice_is_boundary(struct slice a, uint32_t offset);

// Characters. `next_code_point(text, &offset)` reads one and moves on.
uint32_t slice_characters(struct slice a);      // how many
uint32_t slice_first(struct slice a);           // the first character, or NONE
uint32_t slice_last(struct slice a);            // the last one, or NONE
uint32_t character_length(uint32_t code);       // UTF-8 bytes
struct slice character_text(uint32_t code);
bool is_whitespace(uint32_t code);
bool is_alphabetic(uint32_t code);
bool is_numeric(uint32_t code);
bool is_uppercase(uint32_t code);
bool is_lowercase(uint32_t code);
bool is_control(uint32_t code);
static inline bool is_alphanumeric(uint32_t code) { return is_alphabetic(code) || is_numeric(code); }
static inline bool is_ascii_digit(uint32_t code) { return code >= '0' && code <= '9'; }
static inline bool is_ascii_lower(uint32_t code) { return code >= 'a' && code <= 'z'; }
static inline bool is_ascii_upper(uint32_t code) { return code >= 'A' && code <= 'Z'; }
static inline bool is_ascii_letter(uint32_t code) { return is_ascii_lower(code) || is_ascii_upper(code); }
static inline bool is_ascii_alphanumeric(uint32_t code) { return is_ascii_letter(code) || is_ascii_digit(code); }
static inline bool is_ascii_hex(uint32_t code) {
    return is_ascii_digit(code) || (code >= 'a' && code <= 'f') || (code >= 'A' && code <= 'F');
}
// The value of a hexadecimal digit, or -1.
static inline int hex_digit(uint32_t code) {
    return is_ascii_digit(code) ? (int)code - '0' : is_ascii_hex(code) ? (int)(code | 32) - 'a' + 10 : -1;
}
static inline bool is_ascii_space(uint32_t code) { return code == ' ' || (code >= '\t' && code <= '\r' && code != '\v'); }
static inline bool is_ascii_punctuation(uint32_t code) { return code > ' ' && code < 127 && !is_ascii_alphanumeric(code); }
static inline uint32_t ascii_lower(uint32_t code) { return is_ascii_upper(code) ? code + 32 : code; }
static inline uint32_t ascii_upper(uint32_t code) { return is_ascii_lower(code) ? code - 32 : code; }
struct slice lossy_utf8(const char *bytes, size_t size); // each malformed part becomes U+FFFD
struct slice slice_lower(struct slice a); // every script, as `to_lowercase`
struct slice slice_upper(struct slice a);

// Numbers read whole, as `str::parse`: false for anything else.
bool slice_u8(struct slice a, uint8_t *out);
bool slice_u16(struct slice a, uint16_t *out);
bool slice_u32(struct slice a, uint32_t *out);
bool slice_u64(struct slice a, uint64_t *out);
bool slice_size(struct slice a, size_t *out);
bool slice_i32(struct slice a, int32_t *out);
bool slice_i64(struct slice a, int64_t *out);
bool slice_u32_radix(struct slice a, uint32_t radix, uint32_t *out);
bool slice_u64_radix(struct slice a, uint32_t radix, uint64_t *out);
bool slice_f64(struct slice a, double *out);
bool slice_f32(struct slice a, float *out);

// ---- Messages ------------------------------------------------------------------

// `format("`{}` takes {} values, not {:?}", name, 2, text)` with the templates of
// `format!`: `{}`, `{:?}`, a width as `{:>4}` or `{:<28}`, zeros as `{:02}`,
// `{:x}`, `{:02x}`, `{:04X}`, a precision as `{:.2}`, and `{{` or `}}` for a
// brace. Every placeholder takes the next argument: text, a C string, an
// integer, a double, a float, a bool, or `CHAR(code)`. Append with `put_format`.
struct argument {
    enum : uint8_t { ARGUMENT_TEXT, ARGUMENT_NATURAL, ARGUMENT_INTEGER, ARGUMENT_NUMBER, ARGUMENT_SINGLE, ARGUMENT_TRUTH, ARGUMENT_CHARACTER } kind;
    union {
        struct slice text;
        uint64_t natural;
        int64_t integer;
        double number;
        float single;
        bool truth;
        uint32_t code;
    };
};
struct character {
    uint32_t code;
};
#define CHAR(code) ((struct character){code})
static inline struct argument argument_text(struct slice x) { return (struct argument){ARGUMENT_TEXT, {.text = x}}; }
static inline struct argument argument_c(const char *x) { return argument_text(slice_of(x)); }
static inline struct argument argument_built(struct builder x) { return argument_text(built(&x)); }
static inline struct argument argument_natural(uint64_t x) { return (struct argument){ARGUMENT_NATURAL, {.natural = x}}; }
static inline struct argument argument_integer(int64_t x) { return (struct argument){ARGUMENT_INTEGER, {.integer = x}}; }
static inline struct argument argument_number(double x) { return (struct argument){ARGUMENT_NUMBER, {.number = x}}; }
static inline struct argument argument_single(float x) { return (struct argument){ARGUMENT_SINGLE, {.single = x}}; }
static inline struct argument argument_truth(bool x) { return (struct argument){ARGUMENT_TRUTH, {.truth = x}}; }
static inline struct argument argument_character(struct character x) { return (struct argument){ARGUMENT_CHARACTER, {.code = x.code}}; }
#define ARGUMENT(x)                                                                                \
    _Generic((x),                                                                                  \
        struct slice: argument_text,                                                               \
        struct builder: argument_built,                                                            \
        char *: argument_c,                                                                        \
        const char *: argument_c,                                                                  \
        struct character: argument_character,                                                      \
        bool: argument_truth,                                                                      \
        char: argument_integer,                                                                    \
        signed char: argument_integer,                                                             \
        short: argument_integer,                                                                   \
        int: argument_integer,                                                                     \
        long: argument_integer,                                                                    \
        long long: argument_integer,                                                               \
        unsigned char: argument_natural,                                                           \
        unsigned short: argument_natural,                                                          \
        unsigned int: argument_natural,                                                            \
        unsigned long: argument_natural,                                                           \
        unsigned long long: argument_natural,                                                      \
        float: argument_single,                                                                    \
        double: argument_number)(x)
#define EXPAND_1(...) __VA_ARGS__
#define EXPAND_2(...) EXPAND_1(EXPAND_1(EXPAND_1(EXPAND_1(__VA_ARGS__))))
#define EXPAND_3(...) EXPAND_2(EXPAND_2(EXPAND_2(EXPAND_2(__VA_ARGS__))))
#define EXPAND(...) EXPAND_3(EXPAND_3(__VA_ARGS__))
#define NOTHING()
#define LATER(name) name NOTHING()
#define ARGUMENTS_NEXT() ARGUMENTS_EACH
#define ARGUMENTS_EACH(x, ...) ARGUMENT(x), __VA_OPT__(LATER(ARGUMENTS_NEXT)()(__VA_ARGS__))
#define ARGUMENTS(...) ((struct argument[]){__VA_OPT__(EXPAND(ARGUMENTS_EACH(__VA_ARGS__))) argument_truth(false)})
#define ARGUMENTS_COUNT(...) (sizeof ARGUMENTS(__VA_ARGS__) / sizeof(struct argument) - 1)
#define format(template, ...)                                                                      \
    format_arguments(template, ARGUMENTS(__VA_ARGS__), ARGUMENTS_COUNT(__VA_ARGS__))
#define put_format(b, template, ...)                                                               \
    put_arguments(b, template, ARGUMENTS(__VA_ARGS__), ARGUMENTS_COUNT(__VA_ARGS__))
struct slice format_arguments(const char *template, const struct argument *arguments, uint32_t count);
void put_arguments(struct builder *b, const char *template, const struct argument *arguments, uint32_t count);
void print(struct slice text);       // standard output, without a line end
void print_error(struct slice text); // standard error

// `{}` and `{:?}` of single values, for code that writes to a builder itself.
void put_f64(struct builder *b, double n);
void put_f64_debug(struct builder *b, double n);
void put_f32(struct builder *b, float n);
void put_f32_debug(struct builder *b, float n);
void slice_list_debug(struct builder *b, struct slice_list x);
void put_text_debug(struct builder *b, struct slice text);
void put_character_debug(struct builder *b, uint32_t code);
#endif
