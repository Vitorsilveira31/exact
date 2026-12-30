// JSON values and the small types of other libraries.
#ifndef COMPILER_LIBRARY_H
#define COMPILER_LIBRARY_H
#include "base.h"
#include "css.h"

struct serde_type; // base/serde.h
struct serde_reader;
struct serde_content;

// ---- JSON ------------------------------------------------------------------------------------

enum json_kind : uint8_t {
    JSON_NULL,
    JSON_BOOL,
    // A whole number from zero up, a negative one, and any other number. They print differently.
    JSON_UNSIGNED,
    JSON_SIGNED,
    JSON_DOUBLE,
    JSON_STRING,
    JSON_ARRAY,
    JSON_OBJECT,
};
struct json_list {
    struct json *at;
    uint32_t count, room;
};
// An object's members, sorted by key.
struct slice_json_map {
    struct slice_json_map_entry *at;
    uint32_t count, room;
};
struct json {
    enum json_kind kind;
    union {
        bool boolean;
        uint64_t whole;
        int64_t negative;
        double number;
        struct slice string;
        struct json_list array;
        struct slice_json_map object;
    };
};
struct slice_json_map_entry {
    struct slice key;
    struct json value;
};
MAP_FUNCTIONS(slice_json_map, struct slice, struct json, slice_order);

static inline struct json json_null(void) { return (struct json){}; }
static inline struct json json_bool(bool x) { return (struct json){.kind = JSON_BOOL, .boolean = x}; }
static inline struct json json_u64(uint64_t x) { return (struct json){.kind = JSON_UNSIGNED, .whole = x}; }
static inline struct json json_i64(int64_t x) {
    return x < 0 ? (struct json){.kind = JSON_SIGNED, .negative = x} : json_u64((uint64_t)x);
}
// A number that is not finite is null.
static inline struct json json_f64(double x) {
    return isfinite(x) ? (struct json){.kind = JSON_DOUBLE, .number = x} : (struct json){};
}
static inline struct json json_text(struct slice x) { return (struct json){.kind = JSON_STRING, .string = x}; }
static inline struct json json_array(struct json_list x) { return (struct json){.kind = JSON_ARRAY, .array = x}; }
static inline struct json json_object(void) { return (struct json){.kind = JSON_OBJECT}; }
struct json json_texts(struct slice_list x);
struct json json_object_of(const struct slice_json_map_entry *at, size_t count);
struct json json_array_of(const struct json *at, size_t count);
// OBJECT({TEXT("name"), json_text(name)}, {TEXT("size"), json_u64(size)})
#define OBJECT(...)                                                                                \
    json_object_of((struct slice_json_map_entry[]){__VA_ARGS__},                                   \
                   sizeof(struct slice_json_map_entry[]){__VA_ARGS__} / sizeof(struct slice_json_map_entry))
// JSON_LIST(json_u64(1), json_text(name))
#define JSON_LIST(...)                                                                               \
    json_array_of((struct json[]){__VA_ARGS__}, sizeof(struct json[]){__VA_ARGS__} / sizeof(struct json))

// Sets a member of an object; a null value becomes an object first.
void json_set(struct json *object, struct slice key, struct json value);
// A member of an object or an element of an array, or null when `x` is of another kind or lacks it.
struct json *json_get(const struct json *x, struct slice key);
struct json *json_at(const struct json *x, size_t index);
// The same, or the null value: `x["key"]`.
struct json json_member(const struct json *x, struct slice key);
// The value when it is of the kind, else null or false.
bool json_is_text(const struct json *x, struct slice *out);
bool json_is_bool(const struct json *x, bool *out);
bool json_is_f64(const struct json *x, double *out);
bool json_is_u64(const struct json *x, uint64_t *out);
bool json_is_i64(const struct json *x, int64_t *out);
struct json_list *json_is_array(const struct json *x);
struct slice_json_map *json_is_object(const struct json *x);

struct json json_clone(struct json x);
bool json_equal(struct json a, struct json b);
int json_compare(struct json a, struct json b);
void json_put(struct builder *b, struct json x);
void json_put_pretty(struct builder *b, struct json x);
struct slice json_print(struct json x);
struct slice json_print_pretty(struct json x);
bool json_parse(struct slice text, struct json *out, struct slice *error);

// ---- files -----------------------------------------------------------------------------------

enum file_error_kind : uint8_t {
    FILE_OTHER,
    FILE_NOT_FOUND,
    FILE_ALREADY_EXISTS,
    FILE_PERMISSION_DENIED,
    FILE_NOT_A_DIRECTORY,
    FILE_IS_A_DIRECTORY,
    FILE_DIRECTORY_NOT_EMPTY,
    FILE_INVALID_INPUT,
    FILE_INVALID_DATA,
    FILE_BROKEN_PIPE,
    FILE_UNEXPECTED_END,
    FILE_WOULD_BLOCK,
    FILE_INTERRUPTED,
};
// Why the system refused: `io::Error`.
struct file_error {
    enum file_error_kind kind;
    struct slice text; // what it prints, such as `No such file or directory (os error 2)`
};

enum file_kind : uint8_t { FILE_REGULAR, FILE_DIRECTORY, FILE_LINK, FILE_SPECIAL };
// `fs::Metadata`. Times are nanoseconds since 1970.
struct file_information {
    enum file_kind kind;
    uint64_t size;
    int64_t modified, changed;
    uint64_t device, node;
    uint32_t links, mode;
};
#endif
