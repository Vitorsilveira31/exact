// Values across the seam as JSON, directed by the plan's declared shapes (LLP 1027 D2): records
// are objects keyed by their declared field names, lists are arrays, `option` is `null` or the
// value, numbers are finite. The plan's `sources` table says which shape each argument and each
// answer has; the conversion never guesses.
#ifndef COMPILER_JS_VALUE_H
#define COMPILER_JS_VALUE_H
#include "../num/num.h"
#include "../plan/plan.h"

enum js_value_declared_error_kind : uint8_t {
    JS_VALUE_DECLARED_ERROR_SHAPE,
    JS_VALUE_DECLARED_ERROR_DATA,
    JS_VALUE_DECLARED_ERROR_UNAVAILABLE,
};
struct js_value_declared_error {
    enum js_value_declared_error_kind kind;
    union {
        struct slice shape;
        struct {
            struct slice first;
            struct slice second;
        } data;
        struct slice unavailable;
    };
};

enum declared_text_kind : uint8_t {
    DECLARED_TEXT_MEMBER,
    DECLARED_TEXT_VALUE,
};
struct declared_text {
    enum declared_text_kind kind;
    union {
        struct {
            struct slice first;
            struct slice_option second;
        } member;
    };
};

struct plan_type_check {
    const struct plan *plan;
    struct u32_size_pair_x16 small;
    size_t len;
    struct u32_size_map spill;
    struct u32_x65 visiting;
};

struct plan_project {
    const struct plan *plan;
    uint32_t ty;
};

struct pointer_step {
    struct plan_project project;
    struct slice pointer;
    struct slice_slice_pair_option *errors;
};

struct gql_first_error {
    char unused;
};

struct gql_errors {
    char unused;
};

// A source's list elements of a record shape from its last reply: each one's bytes and decoded
// value, by a hash of its first bytes and its shape. What one reply's value decodes replaces what
// the last one kept, so it never holds more than the elements decoded from one reply (and while a
// reply decodes, the last one's too). An element under 64 bytes isn't kept.
struct js_value_decode_rows {
    struct size_u64_pair_u8_list_plan_value_pair_list_map held;
    struct size_u64_pair_u8_list_plan_value_pair_list_map next;
};

struct js_value_decode_node {
    const struct js_value_shape *first;
    bool second;
    struct js_value_decode_rows *third;
};

enum json_number_kind : uint8_t {
    JSON_NUMBER_POS_INT,
    JSON_NUMBER_NEG_INT,
    JSON_NUMBER_FLOAT,
};
// A number, as serde_json keeps one: its text was an integer that fits a `u64` or an `i64`, or it
// is a float.
struct json_number {
    enum json_number_kind kind;
    union {
        // A non-negative integer.
        uint64_t pos_int;
        // A negative integer.
        int64_t neg_int;
        // Anything else: a fraction, an exponent, or an integer past 64 bits.
        double float_;
    };
};

struct js_value_json_json_list {
    struct js_value_json_json *at;
    uint32_t count, room;
};

struct slice_js_value_json_json_pair_list {
    struct slice_js_value_json_json_pair *at;
    uint32_t count, room;
};

// An object: members sorted by key, each key once.
struct object {
    struct slice_js_value_json_json_pair_list value;
};

enum js_value_json_json_kind : uint8_t {
    JS_VALUE_JSON_JSON_NULL,
    JS_VALUE_JSON_JSON_BOOL,
    JS_VALUE_JSON_JSON_NUMBER,
    JS_VALUE_JSON_JSON_STRING,
    JS_VALUE_JSON_JSON_ARRAY,
    JS_VALUE_JSON_JSON_OBJECT,
};
// A JSON value.
struct js_value_json_json {
    enum js_value_json_json_kind kind;
    union {
        // `true` or `false`.
        bool bool_;
        // A number.
        struct json_number number;
        // A string.
        struct slice string;
        // An array.
        struct js_value_json_json_list array;
        // An object.
        struct object object;
    };
};

// The encoded answer and, for a collection number, its exact decimal spelling.
struct default_value {
    struct u8_list bytes;
    struct slice_option number;
};

struct slice_js_value_shape_pair_list {
    struct slice_js_value_shape_pair *at;
    uint32_t count, room;
};

// A record's declared fields, shared across repeated plan references.
struct record_fields {
    struct slice_js_value_shape_pair_list value;
};

enum js_value_shape_kind : uint8_t {
    JS_VALUE_SHAPE_NUMBER,
    JS_VALUE_SHAPE_BOOL,
    JS_VALUE_SHAPE_STRING,
    JS_VALUE_SHAPE_UNIT,
    JS_VALUE_SHAPE_OPTION,
    JS_VALUE_SHAPE_LIST,
    JS_VALUE_SHAPE_RECORD,
    JS_VALUE_SHAPE_DEFAULT,
};
// A declared shape, owned: what one `TypesId` in a plan denotes.
//
// Composite children are reference-counted so a plan's type DAG stays proportional to its
// distinct type rows rather than expanding into an exponential tree.
struct js_value_shape {
    enum js_value_shape_kind kind;
    union {
        // `option<T>`.
        struct js_value_shape *option;
        // `T[]`.
        struct js_value_shape *list;
        // A record: named fields in declared order.
        struct record_fields record;
        // A record field with a declared literal default.
        struct {
            struct js_value_shape *first;
            struct default_value *second;
        } default_;
    };
};

struct u32_js_value_shape_shared_map {
    struct u32_js_value_shape_shared_map_entry *at;
    uint32_t count, room;
};

// Builds `Shape` values from one `Plan`, memoizing each visited `TypesId` so repeated references
// across fields, parameters and sources share one allocation per plan type row.
struct plan_shapes {
    const struct plan *plan;
    struct u32_js_value_shape_shared_map built;
    struct u32_size_map max_depth;
    struct u32_list visiting;
    size_t constructions;
};

enum js_value_kind_js_value_json_json_kind : uint8_t {
    JS_VALUE_KIND_JS_VALUE_JSON_JSON_NULL,
    JS_VALUE_KIND_JS_VALUE_JSON_JSON_BOOL,
    JS_VALUE_KIND_JS_VALUE_JSON_JSON_NUMBER,
    JS_VALUE_KIND_JS_VALUE_JSON_JSON_STRING,
    JS_VALUE_KIND_JS_VALUE_JSON_JSON_ARRAY,
    JS_VALUE_KIND_JS_VALUE_JSON_JSON_OBJECT,
};
struct js_value_kind_js_value_json_json {
    enum js_value_kind_js_value_json_json_kind kind;
    union {
        bool bool_;
        struct f64_option number;
        struct slice string;
        struct js_value_json_json_list array;
    };
};

enum js_value_kind_json_kind : uint8_t {
    JS_VALUE_KIND_JSON_NULL,
    JS_VALUE_KIND_JSON_BOOL,
    JS_VALUE_KIND_JSON_NUMBER,
    JS_VALUE_KIND_JSON_STRING,
    JS_VALUE_KIND_JSON_ARRAY,
    JS_VALUE_KIND_JSON_OBJECT,
};
struct js_value_kind_json {
    enum js_value_kind_json_kind kind;
    union {
        bool bool_;
        struct f64_option number;
        struct slice string;
        struct json_list array;
    };
};

enum code : uint8_t {
    CODE_EOF_WHILE_PARSING_LIST,
    CODE_EOF_WHILE_PARSING_OBJECT,
    CODE_EOF_WHILE_PARSING_STRING,
    CODE_EOF_WHILE_PARSING_VALUE,
    CODE_EXPECTED_COLON,
    CODE_EXPECTED_LIST_COMMA_OR_END,
    CODE_EXPECTED_OBJECT_COMMA_OR_END,
    CODE_EXPECTED_SOME_IDENT,
    CODE_EXPECTED_SOME_VALUE,
    CODE_INVALID_ESCAPE,
    CODE_INVALID_NUMBER,
    CODE_NUMBER_OUT_OF_RANGE,
    CODE_INVALID_UNICODE_CODE_POINT,
    CODE_CONTROL_CHARACTER_WHILE_PARSING_STRING,
    CODE_KEY_MUST_BE_A_STRING,
    CODE_LONE_LEADING_SURROGATE_IN_HEX_ESCAPE,
    CODE_TRAILING_COMMA,
    CODE_TRAILING_CHARACTERS,
    CODE_UNEXPECTED_END_OF_HEX_ESCAPE,
    CODE_RECURSION_LIMIT_EXCEEDED,
};

// Why text is not JSON, and where: serde_json's message and position.
struct js_value_parse_error {
    enum code code;
    size_t line;
    size_t column;
};

// The value tree.
struct parse_tree {
    char unused;
};

struct key_interner {
    struct u64_slice_option_pair_list slots;
};

struct parse_parser {
    struct u8_list bytes;
    size_t at;
    // serde_json's `remaining_depth`.
    uint8_t depth;
    struct u8_list scratch;
    struct js_value_json_json_list json_scratch;
    struct slice_js_value_json_json_pair_list member_scratch;
    struct plan_value_list value_scratch;
    struct key_interner keys;
};

// An array's elements, pulled one at a time.
struct parse_items {
    struct parse_parser *parser;
    bool first;
};

// An object's members, pulled a key and then its value at a time.
struct parse_members {
    struct parse_parser *parser;
    bool first;
};

enum column_kind : uint8_t {
    COLUMN_KIND_F64 = 1,
    COLUMN_KIND_I64 = 2,
    COLUMN_KIND_U32 = 3,
    COLUMN_KIND_BOOL = 4,
    COLUMN_KIND_STRING = 5,
    COLUMN_KIND_UNIT = 6,
};

struct slice_js_value_shape_pair {
    struct slice first;
    struct js_value_shape second;
};

struct slice_js_value_json_json_pair {
    struct slice first;
    struct js_value_json_json second;
};

struct js_value_json_json_option {
    bool some;
    struct js_value_json_json value;
};

struct js_value_shape_shared_size_pair {
    struct js_value_shape *first;
    size_t second;
};

struct slice_js_value_json_json_ref_pair_list {
    struct slice_js_value_json_json_ref_pair *at;
    uint32_t count, room;
};

struct slice_js_value_json_json_ref_pair {
    struct slice first;
    const struct js_value_json_json *second;
};

struct slice_key_interner_mut_pair {
    struct slice first;
    struct key_interner *second;
};

struct u8_list_js_value_shape_pair {
    struct u8_list first;
    struct js_value_shape second;
};

struct u32_js_value_shape_shared_map_entry {
    uint32_t key;
    struct js_value_shape *value;
};

#include "support.h"

// ---- js/value/src/declared.rs ------------------------------------------------------------------

extern struct f64_option (*const DECLARED_TEXT_READ_FLOAT)(struct slice);
struct slice_option declared_text_null(bool fallback, struct declared_text self);
struct slice_option declared_text_bool(bool fallback, struct declared_text self, bool arg1);
struct slice_option declared_text_number(bool fallback, struct declared_text self, struct json_number arg1);
struct slice_option declared_text_string(bool fallback, struct declared_text self, struct slice value);
bool declared_text_array(bool fallback, struct declared_text self, struct parse_items *items, struct slice_option *out, struct js_value_parse_error *error);
bool declared_text_object(bool fallback, struct declared_text self, struct parse_members *members, struct slice_option *out, struct js_value_parse_error *error);
// Read the last occurrence of each key, as JSON.parse does. A field that starts with `/` is a
// JSON Pointer, and any other names a top-level member.
struct slice declared_http_refusal(const struct plan *plan, const struct fetches_row *row, struct u8_list body);
bool plan_type_check_check(const struct plan *plan, uint32_t ty);
struct size_option plan_type_check_visit(struct plan_type_check *self, uint32_t ty, size_t depth);
bool plan_project_mismatch(const struct plan *plan, uint32_t ty, struct slice actual, struct plan_value *out, struct slice *error);
extern struct f64_option (*const PLAN_PROJECT_READ_FLOAT)(struct slice);
bool plan_project_null(struct plan_project self, struct plan_value *out, struct slice *error);
bool plan_project_bool(struct plan_project self, bool value, struct plan_value *out, struct slice *error);
bool plan_project_number(struct plan_project self, struct json_number value, struct plan_value *out, struct slice *error);
bool plan_project_string(struct plan_project self, struct slice value, struct plan_value *out, struct slice *error);
bool plan_project_array(struct plan_project self, struct parse_items *items, struct plan_value_slice_result *out, struct js_value_parse_error *error);
bool plan_project_object(struct plan_project self, struct parse_members *members, struct plan_value_slice_result *out, struct js_value_parse_error *error);
struct slice_slice_pair_option pointer_step_split(const struct pointer_step *self);
struct pointer_step pointer_step_child(const struct pointer_step *self, struct slice pointer);
extern struct f64_option (*const POINTER_STEP_READ_FLOAT)(struct slice);
struct plan_value_slice_result_option pointer_step_null(struct pointer_step self);
struct plan_value_slice_result_option pointer_step_bool(struct pointer_step self, bool value);
struct plan_value_slice_result_option pointer_step_number(struct pointer_step self, struct json_number value);
struct plan_value_slice_result_option pointer_step_string(struct pointer_step self, struct slice value);
bool pointer_step_array(struct pointer_step self, struct parse_items *items, struct plan_value_slice_result_option *out, struct js_value_parse_error *error);
bool pointer_step_object(struct pointer_step self, struct parse_members *members, struct plan_value_slice_result_option *out, struct js_value_parse_error *error);
extern struct f64_option (*const GQL_FIRST_ERROR_READ_FLOAT)(struct slice);
struct slice_slice_pair gql_first_error_null(struct gql_first_error self);
struct slice_slice_pair gql_first_error_bool(struct gql_first_error self, bool arg1);
struct slice_slice_pair gql_first_error_number(struct gql_first_error self, struct json_number arg1);
struct slice_slice_pair gql_first_error_string(struct gql_first_error self, struct slice arg1);
bool gql_first_error_array(struct gql_first_error self, struct parse_items *items, struct slice_slice_pair *out, struct js_value_parse_error *error);
bool gql_first_error_object(struct gql_first_error self, struct parse_members *members, struct slice_slice_pair *out, struct js_value_parse_error *error);
extern struct f64_option (*const GQL_ERRORS_READ_FLOAT)(struct slice);
struct slice_slice_pair_option gql_errors_null(struct gql_errors self);
struct slice_slice_pair_option gql_errors_bool(struct gql_errors self, bool arg1);
struct slice_slice_pair_option gql_errors_number(struct gql_errors self, struct json_number arg1);
struct slice_slice_pair_option gql_errors_string(struct gql_errors self, struct slice arg1);
bool gql_errors_array(struct gql_errors self, struct parse_items *items, struct slice_slice_pair_option *out, struct js_value_parse_error *error);
bool gql_errors_object(struct gql_errors self, struct parse_members *members, struct slice_slice_pair_option *out, struct js_value_parse_error *error);
bool declared_project(const struct plan *plan, const struct fetches_row *row, uint32_t ty, struct u8_list body, struct plan_value *out, struct js_value_declared_error *error);
// The value at RFC 6901 JSON Pointer `pointer` in `json`.
const struct json *declared_pointer(const struct json *json, struct slice pointer);
// Decode one JSON Pointer token. A decoded tilde never starts another escape.
struct slice declared_pointer_token(struct slice token);
// An RFC 6901 array-index token (§4): `0`, or ASCII decimal digits without a leading zero; no
// sign. Every JSON Pointer reader of a declared source reads an index with it.
struct size_option declared_array_index(struct slice token);
// A GraphQL reply's first error (GraphQL §7.1.2), as `(message, reason)`.
struct slice_slice_pair_option declared_graphql_error(const struct json *json);
// ---- js/value/src/decode.rs --------------------------------------------------------------------

// Decode JSON text without constructing an intermediate JSON value tree. JSON syntax and
// recursion limits are serde_json's (`crate::parse`).
bool decode_from_json_text(struct slice text, const struct js_value_shape *shape, struct plan_value *out, struct slice *error);
struct size_u64_pair js_value_decode_rows_key(const struct js_value_shape *shape, struct u8_list bytes);
// The value of a kept element the input `rest` begins with, and its length. A kept element is a
// whole JSON value, so input that begins with its bytes holds exactly that value there.
struct plan_value_size_pair_option js_value_decode_rows_get(struct js_value_decode_rows *self, const struct js_value_shape *shape, struct u8_list rest);
void js_value_decode_rows_keep(struct js_value_decode_rows *self, const struct js_value_shape *shape, struct u8_list bytes, const struct plan_value *value);
void js_value_decode_rows_put(struct js_value_decode_rows *self, struct size_u64_pair key, struct u8_list bytes, struct plan_value value);
bool js_value_decode_node_decode(struct js_value_decode_node self, struct parse_parser *parser, struct plan_value_slice_result *out, struct js_value_parse_error *error);
bool js_value_decode_node_nonnull(struct js_value_decode_node self, bool (*f)(void *context, struct js_value_decode_node, struct plan_value *out, struct slice *error), void *context, struct plan_value *out, struct slice *error);
bool js_value_decode_node_mismatch(struct js_value_decode_node self, struct slice actual, struct plan_value *out, struct slice *error);
const struct js_value_shape *js_value_decode_node_inner(struct js_value_decode_node self);
bool js_value_decode_node_null(struct js_value_decode_node self, struct plan_value *out, struct slice *error);
bool js_value_decode_node_bool(struct js_value_decode_node self, bool value, struct plan_value *out, struct slice *error);
bool js_value_decode_node_number(struct js_value_decode_node self, struct json_number value, struct plan_value *out, struct slice *error);
bool js_value_decode_node_string(struct js_value_decode_node self, struct slice value, struct plan_value *out, struct slice *error);
bool js_value_decode_node_array(struct js_value_decode_node self, struct parse_items *items, struct plan_value_slice_result *out, struct js_value_parse_error *error);
bool js_value_decode_node_object(struct js_value_decode_node self, struct parse_members *members, struct plan_value_slice_result *out, struct js_value_parse_error *error);
// ---- js/value/src/json.rs ----------------------------------------------------------------------

// A runner value as the module sees it, by its declared shape (LLP 1027 D2): records are objects
// keyed by field name, lists arrays, `option` `null` or the value, numbers finite.
bool json_encode(const struct plan_value *v, const struct js_value_shape *shape, struct js_value_json_json *out, struct slice *error);
// The text of a record that may name fields its shape lacks, and may leave out an option
// (`crate::project_json`).
bool json_project(struct slice text, const struct js_value_shape *shape, struct plan_value *out, struct slice *error);
// No members.
struct object object_new(void);
bool object_find(const struct object *self, struct slice key, size_t *out, size_t *error);
// The value at `key`.
const struct js_value_json_json *object_get(const struct object *self, struct slice key);
// A stable sort keeps equal keys in arrival order. Keep their last value without shifting later
// members on each insertion.
struct object object_of(struct slice_js_value_json_json_pair_list members);
// How many members.
size_t object_len(const struct object *self);
// Members in key order.
struct slice_js_value_json_json_ref_pair_list object_iter(const struct object *self);
// Keys in order.
struct slice_list object_keys(const struct object *self);
// The value at `key` of an object.
const struct js_value_json_json *js_value_json_json_get(const struct js_value_json_json *self, struct slice key);
// Any number, as an `f64`.
struct f64_option js_value_json_json_as_f64(const struct js_value_json_json *self);
// An object.
const struct object *js_value_json_json_as_object(const struct js_value_json_json *self);
// The compact text, as `JSON.stringify` would read it.
struct slice js_value_json_json_text(const struct js_value_json_json *self);
// Append the compact text to `out`.
void js_value_json_json_write(const struct js_value_json_json *self, struct builder *out);
void json_number_write(struct json_number self, struct builder *out);
// A string in quotes, escaped as serde_json and JSON.stringify escape it: `"` and `\`, the five
// short control escapes, `\u00xx` for the rest below 0x20, and everything else as itself.
void json_write_str(struct slice s, struct builder *out);
bool js_value_json_json_equal_bool(const struct js_value_json_json *self, bool other);
bool js_value_json_json_equal_i32(const struct js_value_json_json *self, int32_t other);
bool js_value_json_json_equal_u64(const struct js_value_json_json *self, uint64_t other);
bool js_value_js_value_json_json_equal_slice(const struct js_value_json_json *self, struct slice other);
struct json json_from_js_value_json_json(struct js_value_json_json json);
// ---- js/value/src/lib.rs -----------------------------------------------------------------------

// Address of the shared field slice backing this record shape.
const struct slice_js_value_shape_pair *record_fields_as_ptr(const struct record_fields *self);
bool record_fields_equal(const struct record_fields *self, const struct record_fields *other);
struct slice_js_value_shape_pair_list record_fields_deref(const struct record_fields *self);
struct record_fields record_fields_from_slice_js_value_shape_pair_list(struct slice_js_value_shape_pair_list fields);
bool js_value_shape_equal(const struct js_value_shape *self, const struct js_value_shape *other);
enum : size_t { JS_VALUE_MAX_DEPTH = 64 };
// Prepare a memoizing shape builder over `plan`.
struct plan_shapes plan_shapes_new(const struct plan *plan);
// The shape `ty` denotes in the plan, sharing any already-built subshapes.
bool plan_shapes_shape(struct plan_shapes *self, uint32_t ty, struct js_value_shape *out, struct slice *error);
bool plan_shapes_build(struct plan_shapes *self, uint32_t ty, size_t depth, struct js_value_shape_shared_size_pair *out, struct slice *error);
// The shape `ty` denotes in `plan`.
bool js_value_shape_from_plan(const struct plan *plan, uint32_t ty, struct js_value_shape *out, struct slice *error);
// Unwrap a field's default wrapper to its underlying shape.
const struct js_value_shape *js_value_shape_without_default(const struct js_value_shape *self);
// Whether this field has a declared literal default.
bool js_value_shape_has_default(const struct js_value_shape *self);
// The field’s declared literal, if any.
struct plan_value_option js_value_shape_default_value(const struct js_value_shape *self);
// A value as the module sees it, in serde_json's form (native callers).
bool js_value_to_json(const struct plan_value *v, const struct js_value_shape *shape, struct json *out, struct slice *error);
// A value as the runner needs it, from serde_json's form (native callers).
bool js_value_from_json(const struct json *j, const struct js_value_shape *shape, struct plan_value *out, struct slice *error);
// A value read from a server's JSON into `shape` (LLP 1162.001 D2): a record reads the fields it
// declares and ignores the rest, and a field that is absent is `none` for an `option`; everything
// else as `from_json`.
bool js_value_project_json(const struct json *j, const struct js_value_shape *shape, struct plan_value *out, struct slice *error);
bool js_value_from_lean(const struct js_value_json_json *j, const struct js_value_shape *shape, struct plan_value *out, struct slice *error);
struct js_value_kind_js_value_json_json js_value_json_json_kind(const struct js_value_json_json *self);
const struct js_value_json_json *js_value_json_json_member(const struct js_value_json_json *self, struct slice name);
size_t js_value_json_json_members(const struct js_value_json_json *self);
struct slice_option js_value_json_json_first_key(const struct js_value_json_json *self, bool (*keep)(void *context, struct slice), void *context);
struct js_value_kind_json json_kind(const struct json *self);
const struct json *json_tree_member(const struct json *self, struct slice name);
size_t json_tree_members(const struct json *self);
bool js_value_decode_tree_js_value_json_json(const struct js_value_json_json *j, const struct js_value_shape *shape, bool project, struct plan_value *out, struct slice *error);
bool js_value_decode_tree_json(const struct json *j, const struct js_value_shape *shape, bool project, struct plan_value *out, struct slice *error);
struct slice js_value_describe(const struct js_value_shape *shape);
// ---- js/value/src/parse.rs ---------------------------------------------------------------------

struct slice code_text(enum code self);
void js_value_parse_error_put(struct builder *b, const struct js_value_parse_error *self);
static inline struct slice js_value_parse_error_text(const struct js_value_parse_error *self) {
    struct builder b = {};
    js_value_parse_error_put(&b, self);
    return built(&b);
}
// `bytes` as one JSON value, with nothing but whitespace after it.
bool js_value_parse_parse(struct u8_list bytes, struct js_value_json_json *out, struct js_value_parse_error *error);
struct js_value_json_json parse_tree_null(struct parse_tree self);
struct js_value_json_json parse_tree_bool(struct parse_tree self, bool value);
struct js_value_json_json parse_tree_number(struct parse_tree self, struct json_number value);
struct js_value_json_json parse_tree_string(struct parse_tree self, struct slice value);
bool parse_tree_array(struct parse_tree self, struct parse_items *items, struct js_value_json_json *out, struct js_value_parse_error *error);
bool parse_tree_object(struct parse_tree self, struct parse_members *members, struct js_value_json_json *out, struct js_value_parse_error *error);
struct js_value_json_json_list parse_take_tail_js_value_json_json(struct js_value_json_json_list *scratch, size_t base);
struct plan_value_list parse_take_tail_plan_value(struct plan_value_list *scratch, size_t base);
struct slice_js_value_json_json_pair_list parse_take_tail_slice_js_value_json_json_pair(struct slice_js_value_json_json_pair_list *scratch, size_t base);
enum : size_t { KEY_INTERNER_MASK = 127 };
bool key_interner_probe(const struct key_interner *self, struct u8_list bytes, uint64_t h, struct slice *out, size_t *error);
struct slice key_interner_insert_at(struct key_interner *self, size_t idx, uint64_t h, struct slice key);
// Look up raw unescaped key bytes before UTF-8 validation: any cached `Arc<String>` is valid
// UTF-8, so a byte match proves validity without rescanning.
bool key_interner_lookup_raw(struct key_interner *self, struct u8_list bytes, struct slice *out, struct u64_size_pair *error);
uint64_t parse_hash_key(struct u8_list bytes);
struct parse_parser parse_parser_new(struct u8_list bytes);
// serde_json's line (from 1) and column (bytes since the line began).
struct js_value_parse_error parse_parser_error_at(const struct parse_parser *self, size_t at, enum code code);
// An error caused by a byte already consumed.
struct js_value_parse_error parse_parser_error(const struct parse_parser *self, enum code code);
// An error caused by the byte not yet consumed.
struct js_value_parse_error parse_parser_peek_error(const struct parse_parser *self, enum code code);
struct u8_option parse_parser_peek(const struct parse_parser *self);
struct u8_option parse_parser_next(struct parse_parser *self);
// The next byte after whitespace, not consumed.
struct u8_option parse_parser_whitespace(struct parse_parser *self);
// Only whitespace remains.
bool parse_parser_end(struct parse_parser *self, struct js_value_parse_error *error);
bool parse_parser_value_gql_errors(struct parse_parser *self, struct gql_errors visit, struct slice_slice_pair_option *out, struct js_value_parse_error *error);
bool parse_parser_value_gql_first_error(struct parse_parser *self, struct gql_first_error visit, struct slice_slice_pair *out, struct js_value_parse_error *error);
bool parse_parser_value_plan_project(struct parse_parser *self, struct plan_project visit, struct plan_value_slice_result *out, struct js_value_parse_error *error);
bool parse_parser_value_pointer_step(struct parse_parser *self, struct pointer_step visit, struct plan_value_slice_result_option *out, struct js_value_parse_error *error);
bool parse_parser_value_declared_text_true(struct parse_parser *self, struct declared_text visit, struct slice_option *out, struct js_value_parse_error *error);
bool parse_parser_value_js_value_decode_node(struct parse_parser *self, struct js_value_decode_node visit, struct plan_value_slice_result *out, struct js_value_parse_error *error);
bool parse_parser_value_parse_tree(struct parse_parser *self, struct parse_tree visit, struct js_value_json_json *out, struct js_value_parse_error *error);
bool parse_parser_enter(struct parse_parser *self, struct js_value_parse_error *error);
// Validate and discard one JSON value without populating string or container scratch buffers.
bool parse_parser_skip_value(struct parse_parser *self, struct f64_option (*read_float)(struct slice), struct js_value_parse_error *error);
bool parse_parser_skip_string(struct parse_parser *self, struct js_value_parse_error *error);
bool parse_parser_end_array(struct parse_parser *self, struct js_value_parse_error *error);
bool parse_parser_end_object(struct parse_parser *self, struct js_value_parse_error *error);
bool parse_parser_ident(struct parse_parser *self, struct u8_list rest, struct js_value_parse_error *error);
// A number whose text began at `start` (its `-`, if negative, already consumed). The visitor
// selects the conversion for floats beyond the exact fast path.
bool parse_parser_number(struct parse_parser *self, size_t start, bool positive, struct f64_option (*read_float)(struct slice), struct json_number *out, struct js_value_parse_error *error);
// Intern an object key after its opening quote, skipping UTF-8 revalidation on cache hits.
bool parse_parser_interned_key(struct parse_parser *self, struct slice *out, struct js_value_parse_error *error);
// A string after its opening quote: borrowed from the input when it has no escapes. Its UTF-8 is
// checked; escapes must pair their surrogates. Split the borrow so object keys can be interned
// even when text uses scratch space.
bool parse_parser_string(struct parse_parser *self, struct slice_key_interner_mut_pair *out, struct js_value_parse_error *error);
bool parse_parser_escape(struct parse_parser *self, uint32_t *out, struct js_value_parse_error *error);
size_t parse_items_value_scratch_len(const struct parse_items *self);
void parse_items_push_value(struct parse_items *self, struct plan_value value);
void parse_items_truncate_values(struct parse_items *self, size_t base);
struct plan_value_list parse_items_finish_value_array(struct parse_items *self, size_t base);
struct plan_value_list parse_items_finish_value_items(struct parse_items *self, size_t base);
bool parse_items_skip_next(struct parse_items *self, struct f64_option (*read_float)(struct slice), bool *out, struct js_value_parse_error *error);
bool parse_items_skip_remaining(struct parse_items *self, struct f64_option (*read_float)(struct slice), struct js_value_parse_error *error);
// The next element, visited; `None` at the closing bracket.
bool parse_items_next_gql_first_error(struct parse_items *self, struct gql_first_error visit, struct slice_slice_pair_option *out, struct js_value_parse_error *error);
// The next element, visited; `None` at the closing bracket.
bool parse_items_next_plan_project(struct parse_items *self, struct plan_project visit, struct plan_value_slice_result_option *out, struct js_value_parse_error *error);
// The next element, visited; `None` at the closing bracket.
bool parse_items_next_pointer_step(struct parse_items *self, struct pointer_step visit, struct plan_value_slice_result_option_option *out, struct js_value_parse_error *error);
// The next element, visited; `None` at the closing bracket.
bool parse_items_next_js_value_decode_node(struct parse_items *self, struct js_value_decode_node visit, struct plan_value_slice_result_option *out, struct js_value_parse_error *error);
// The next element, visited; `None` at the closing bracket.
bool parse_items_next_parse_tree(struct parse_items *self, struct parse_tree visit, struct js_value_json_json_option *out, struct js_value_parse_error *error);
// The next element's first byte, with the parser at it; `None` at the closing bracket. The caller
// visits it (`visit_at`) or, holding bytes a full decode accepted that it begins with, moves past
// them (`skip_to`).
bool parse_items_next_start(struct parse_items *self, struct size_option *out, struct js_value_parse_error *error);
// The input from `start` to its end.
struct u8_list parse_items_rest(const struct parse_items *self, size_t start);
// The parser's place, just past what it last read.
size_t parse_items_at(const struct parse_items *self);
// Past an element the caller knows ends at `end`.
void parse_items_skip_to(struct parse_items *self, size_t end);
// Visit the element `next_start` found at `start`, from its first byte.
bool parse_items_visit_at(struct parse_items *self, size_t start, struct js_value_decode_node visit, struct plan_value_slice_result *out, struct js_value_parse_error *error);
// Past the separator before the next element: false at the closing bracket.
bool parse_items_separator(struct parse_items *self, bool *out, struct js_value_parse_error *error);
size_t parse_members_value_scratch_len(const struct parse_members *self);
void parse_members_push_value(struct parse_members *self, struct plan_value value);
void parse_members_truncate_values(struct parse_members *self, size_t base);
struct plan_value_list parse_members_finish_value_items(struct parse_members *self, size_t base);
bool parse_members_skip_value(struct parse_members *self, struct f64_option (*read_float)(struct slice), struct js_value_parse_error *error);
bool parse_members_skip_remaining(struct parse_members *self, struct f64_option (*read_float)(struct slice), struct js_value_parse_error *error);
size_t parse_members_member_scratch_len(const struct parse_members *self);
void parse_members_push_member(struct parse_members *self, struct slice key, struct js_value_json_json value);
struct object parse_members_finish_object(struct parse_members *self, size_t base);
bool parse_members_key_shared(struct parse_members *self, struct slice_option *out, struct js_value_parse_error *error);
// The next member's key, or `None` at the closing brace.
bool parse_members_key(struct parse_members *self, struct slice_option *out, struct js_value_parse_error *error);
// The value of the key just read, visited.
bool parse_members_value_gql_errors(struct parse_members *self, struct gql_errors visit, struct slice_slice_pair_option *out, struct js_value_parse_error *error);
// The value of the key just read, visited.
bool parse_members_value_plan_project(struct parse_members *self, struct plan_project visit, struct plan_value_slice_result *out, struct js_value_parse_error *error);
// The value of the key just read, visited.
bool parse_members_value_pointer_step(struct parse_members *self, struct pointer_step visit, struct plan_value_slice_result_option *out, struct js_value_parse_error *error);
// The value of the key just read, visited.
bool parse_members_value_declared_text_true(struct parse_members *self, struct declared_text visit, struct slice_option *out, struct js_value_parse_error *error);
// The value of the key just read, visited.
bool parse_members_value_js_value_decode_node(struct parse_members *self, struct js_value_decode_node visit, struct plan_value_slice_result *out, struct js_value_parse_error *error);
// The value of the key just read, visited.
bool parse_members_value_parse_tree(struct parse_members *self, struct parse_tree visit, struct js_value_json_json *out, struct js_value_parse_error *error);
bool parse_members_colon(struct parse_members *self, struct js_value_parse_error *error);
// ---- js/value/src/slab.rs ----------------------------------------------------------------------

extern const enum column_kind COLUMN_KIND_NUMBER;
struct slice_option json_first_key(const struct json *self, bool (*keep)(void *context, struct slice), void *context);
bool parse_members_value_declared_text(struct parse_members *self, struct declared_text visit, struct slice_option *out, struct js_value_parse_error *error);
bool parse_parser_value_declared_text(struct parse_parser *self, struct declared_text visit, struct slice_option *out, struct js_value_parse_error *error);
#endif
