// JSON read into C values and written from them. The table `X_serde` of a `struct x` says how, as the Rust
// type's `derive(Serialize, Deserialize)` and attributes do. A refusal has the words of serde (1.0) and
// serde_json (1.0) and, where it is about text, their line and column.
//
//     struct manifest manifest;
//     if (!serde_read_text(&manifest_serde, text, &manifest, &error)) …   // serde_json::from_str
//     if (!serde_print_pretty(&manifest_serde, &manifest, &text, &error)) …
#ifndef COMPILER_SERDE_H
#define COMPILER_SERDE_H
#include "common.h"

struct serde_reader; // the `Deserializer` that a value comes from

// ---- A value of any type -----------------------------------------------------------------------------

// Any JSON, with the members of an object in their order and the repeated ones kept. A value of a type is
// written to one, so it is also the `Serializer`.
struct serde_content {
    enum json_kind kind;
    bool plain;  // of a text that was read: it has no escapes
    bool single; // of a number: it is a `float`
    bool raw;    // of a text: it is JSON itself, written as it is
    bool wide;   // of a raw text: a whole number of more than 64 bits, which `struct json` cannot hold
    union {
        bool boolean;
        uint64_t whole;
        int64_t negative;
        double number;
        struct slice string;
        struct serde_content_list {
            struct serde_content *at;
            uint32_t count, room;
        } array;
        struct serde_member_list {
            struct serde_member *at;
            uint32_t count, room;
        } object;
    };
};
struct serde_member {
    struct slice name;
    bool plain; // the name has no escapes
    bool taken; // by a flattened field
    struct serde_content value;
};
static inline struct serde_content serde_string(struct slice text) {
    return (struct serde_content){.kind = JSON_STRING, .string = text};
}
struct serde_content serde_content_of(const struct json *x);
struct json serde_json_of(const struct serde_content *x);

// ---- What a type is ------------------------------------------------------------------------------------

enum serde_kind : uint8_t {
    SERDE_UNIT,      // null
    SERDE_BOOL,      // `bool`
    SERDE_UNSIGNED,  // an integer of `size` bytes
    SERDE_SIGNED,    //
    SERDE_NONZERO,   // unsigned
    SERDE_FLOAT,     // `float` or `double`
    SERDE_CHARACTER, // `uint32_t`, a text of one character
    SERDE_TEXT,      // `struct slice`
    SERDE_BORROWED,  // the same for `&str`, which refuses a text with escapes
    SERDE_PATH,      //
    SERDE_RAW,       // the same for `&RawValue`: the JSON text
    SERDE_JSON,      // `struct json`
    SERDE_IGNORED,   // any value, of which nothing is kept
    SERDE_BOX,       // a pointer to `of`
    SERDE_NULLABLE,  // the same, null for none
    SERDE_OPTION,    // `bool some`, and `of` at `at`
    SERDE_LIST,      // `of`, each of `step` bytes
    SERDE_SET,       // the same, in the order `by`
    SERDE_MAP,       // `key`, and `of` at `at`, each entry of `step` bytes, in the order `by`
    SERDE_ARRAY,     // `count` of `of`, each of `step` bytes
    SERDE_TUPLE,     // `fields`
    SERDE_STRUCT,    // `fields`, as `shape` says
    SERDE_ENUM,      // `variants`, as `tagging` says
    SERDE_CUSTOM,    // what `read` and `write` do
};
enum serde_shape : uint8_t { SERDE_NAMED, SERDE_IN_ORDER, SERDE_NEWTYPE, SERDE_EMPTY };
enum serde_tagging : uint8_t { SERDE_EXTERNAL, SERDE_INTERNAL, SERDE_ADJACENT, SERDE_UNTAGGED };

typedef bool serde_read_by(struct serde_reader *r, void *out, struct slice *error);
typedef bool serde_write_by(const void *value, struct serde_content *out, struct slice *error);

struct serde_type {
    enum serde_kind kind;
    enum serde_shape shape;
    enum serde_tagging tagging;
    bool transparent;  // `#[serde(transparent)]`
    bool deny_unknown; // `#[serde(deny_unknown_fields)]`
    bool flat;         // a field is flattened
    bool uncounted;    // a refusal of too short an array does not say how many it expects
    uint8_t kind_size; // of the C enum that says the variant, which comes first
    uint32_t size;     // of a value
    uint32_t step, at; // as the kinds above say
    uint32_t count;    // of items, fields or variants
    const char *name;  // in Rust, for a refusal
    const struct serde_type *of, *key;
    order *by;
    const struct serde_field *fields;
    const struct serde_variant *variants;
    const char *tag, *content;
    void (*fallback)(void *out); // `#[serde(default)]` of the type: absent fields come from this value
    serde_read_by *read;
    serde_write_by *write;
};
struct serde_field {
    const char *name;         // null in a tuple
    const char *const *names; // all that are read, sorted, where there is an alias; null at the end
    const struct serde_type *type;
    uint32_t at;                     // from the start of the value
    bool no_read, no_write;          // `skip`
    bool flat;                       // `flatten`
    bool zero;                       // absent, it is zero
    void (*fallback)(void *out);     // absent, it is this value
    bool (*skip)(const void *value); // `skip_serializing_if`
    serde_read_by *read;             // `with`, `deserialize_with`
    serde_write_by *write;
};
struct serde_variant {
    const char *name;
    const char *const *names;
    const char *rust; // its name in Rust, for a refusal
    enum serde_shape shape;
    bool other; // `#[serde(other)]`
    bool no_read, no_write;
    bool flat;
    uint32_t kind; // the constant of the C enum
    uint32_t count;
    const struct serde_field *fields;
};

// The types that every crate uses.
extern const struct serde_type serde_unit, serde_bool, serde_u8, serde_u16, serde_u32, serde_u64, serde_u128,
    serde_size, serde_i8, serde_i16, serde_i32, serde_i64, serde_i128, serde_offset, serde_f32, serde_f64,
    serde_character, serde_text, serde_borrowed, serde_path, serde_raw, serde_json, serde_ignored;

// For `skip_serializing_if` with a function of the standard library.
bool serde_is_none(const void *option);  // `struct x_option`
bool serde_is_null(const void *pointer); // an option that is a pointer
bool serde_is_empty(const void *list);   // a list, a set or a map
bool serde_is_empty_text(const void *text);
bool serde_is_false(const void *truth); // `std::ops::Not::not`

// ---- Reading and writing ----------------------------------------------------------------------------------

// `from_str` and `from_value`. `serde_read_bytes` is `from_slice`: each text in it is checked to be UTF-8.
bool serde_read_text(const struct serde_type *type, struct slice text, void *out, struct slice *error);
bool serde_read_bytes(const struct serde_type *type, struct slice bytes, void *out, struct slice *error);
bool serde_read_value(const struct serde_type *type, const struct json *value, void *out,
                      struct slice *error);
// `to_string`, `to_string_pretty` and `to_value`.
bool serde_print(const struct serde_type *type, const void *value, struct slice *out, struct slice *error);
bool serde_print_pretty(const struct serde_type *type, const void *value, struct slice *out,
                        struct slice *error);
bool serde_value(const struct serde_type *type, const void *value, struct json *out, struct slice *error);

// For a type or a field with functions of its own: `T::deserialize(deserializer)`, any value, and
// `value.serialize(serializer)`.
bool serde_read(struct serde_reader *r, const struct serde_type *type, void *out, struct slice *error);
bool serde_read_content(struct serde_reader *r, struct serde_content *out, struct slice *error);
bool serde_write(struct serde_content *out, const struct serde_type *type, const void *value,
                 struct slice *error);

// A `Visitor` of the program's own. `items` is `visit_seq` and `members` is `visit_map`; one that is null refuses
// such a value: "invalid type: map, expected {expecting}". They read what is there one after the other.
struct serde_access;
typedef bool serde_visit_by(struct serde_access *a, void *context, struct slice *error);
bool serde_visit(struct serde_reader *r, const char *expecting, serde_visit_by *items,
                 serde_visit_by *members, void *context, struct slice *error);
bool serde_next_item(struct serde_access *a, const struct serde_type *type, void *item, bool *more,
                     struct slice *error);
bool serde_next_name(struct serde_access *a, const struct serde_type *type, void *name, bool *more,
                     struct slice *error);
bool serde_next_value(struct serde_access *a, const struct serde_type *type, void *value,
                      struct slice *error); // after `serde_next_name`
// For `deserialize_any`: what the value will be, before it is read. A number is JSON_UNSIGNED or JSON_SIGNED here.
enum json_kind serde_next_kind(const struct serde_reader *r);
#endif
