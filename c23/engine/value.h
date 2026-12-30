// Values of the plan's types. A value is 16 bytes and is passed by value: short
// text lives inside it, and longer text and collections are shared by count.
//
// A function that takes a `struct value` consumes it. A function that takes a
// pointer only reads it. Every returned value belongs to the caller. Values are on
// the heap even while an arena is open.
#ifndef ENGINE_VALUE_H
#define ENGINE_VALUE_H
#include "base.h"

enum kind : uint8_t { UNIT = 1, BOOL, NUMBER, STRING, ABSENT, SOME, LIST, RECORD };
// The kind of zeroed storage, which holds no value yet.
enum : uint8_t { UNSET };

struct text {
    uint32_t references, length, units; // UTF-16 length, NONE until asked for
    char at[];                          // terminated
};
struct items;
struct value {
    enum kind kind;
    uint8_t length; // of text held in the value, or SHARED
    char bytes[6];  // which continues into the union
    union {
        double number;
        bool truth;
        struct text *text;
        struct items *items;
    };
};
static_assert(sizeof(struct value) == 16);
enum : uint8_t { SHARED = 255, INLINE_TEXT = 13 };

// The storage of a list, a record or a present option. A collection repeated
// in several places counts once per place, as every walk over it does.
struct items {
    uint32_t references, count;
    uint32_t nodes, bytes; // of this value and all below it, saturating
    uint32_t depth;
    struct value at[];
};

// Limits on a value that an expression builds, and on one string.
enum : uint32_t { MAX_NODES_IN_VALUE = 1u << 24, MAX_TEXT = 64u << 20, MAX_VALUE_DEPTH = 64 };

static inline struct value unit_value(void) {
    return (struct value){.kind = UNIT};
}
static inline struct value absent_value(void) {
    return (struct value){.kind = ABSENT};
}
static inline struct value bool_value(bool truth) {
    return (struct value){.kind = BOOL, .truth = truth};
}
static inline struct value number_value(double number) {
    return (struct value){.kind = NUMBER, .number = number};
}
struct value text_value(struct slice text);
// Take over the text that a builder holds and leave the builder empty.
struct value built_value(struct builder *b);
struct value some_value(struct value inner);

// A collection starts with unset elements. Fill all of them, then finish it.
struct items *items_new(uint32_t count);
struct value finish_items(enum kind kind, struct items *items);
// The elements of an array that is being built, which gives them up.
struct value collect(enum kind kind, const struct value *elements, uint32_t count);
// Replace one element. A collection with one owner is changed in place.
struct value items_with(struct value collection, uint32_t index, struct value item);

// Another reference to the same value.
static inline struct value keep(const struct value *v) {
    if (v->kind == STRING && v->length == SHARED)
        ++v->text->references;
    else if (v->kind >= SOME)
        ++v->items->references;
    return *v;
}
void drop_shared(struct value v);
static inline void drop(struct value v) {
    if (v.kind >= SOME || (v.kind == STRING && v.length == SHARED)) drop_shared(v);
}
// Replace a stored value.
static inline void assign(struct value *place, struct value v) {
    struct value old = *place;
    *place = v;
    drop(old);
}

static inline struct slice text_of(const struct value *v) {
    if (v->length == SHARED) return (struct slice){v->text->at, v->text->length};
    return (struct slice){v->bytes, v->length};
}
uint32_t text_units(const struct value *v);
static inline uint32_t count_of(const struct value *v) {
    return v->items->count;
}
static inline const struct value *item_of(const struct value *v, uint32_t i) {
    return &v->items->at[i];
}

// IEEE equality of numbers and structural equality of the rest. `*comparable`
// becomes false when two values of different kinds meet.
bool value_equal(const struct value *a, const struct value *b, bool *comparable);
// The same bits in every number.
bool value_identical(const struct value *a, const struct value *b);
// The same storage, or equal scalars and short text.
bool value_same(const struct value *a, const struct value *b);
// Every NaN becomes the canonical one.
struct value canonical_nan(struct value v);

enum size_refusal : uint8_t { FITS, TOO_DEEP, TOO_LARGE };
enum size_refusal value_fits(const struct value *v);

// The plan's encoding of a value. Returns false for malformed or trailing bytes.
bool value_decode(const uint8_t *bytes, uint32_t size, struct value *out);
#endif
