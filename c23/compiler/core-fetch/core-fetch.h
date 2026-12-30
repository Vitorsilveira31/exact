// The declared HTTP source link for format-6 plans.
#ifndef COMPILER_CORE_FETCH_H
#define COMPILER_CORE_FETCH_H
#include "../num/num.h"
#include "../plan/plan.h"
#include "../core/core.h"
#include "../js-value/js-value.h"
#include "../core-http/core-http.h"
#include "../core-data/core-data.h"

// Work one decode did, counted in development builds.
struct select_counts {
    uint64_t bytes;
    uint64_t numbers;
    uint64_t values;
    // Strings, records and lists built anew: what the reply changed against the held.
    uint64_t built;
    // String bytes and list elements written into a new value: what was built anew holds, and
    // nothing an equal value reads.
    uint64_t copied;
};

struct select_selection {
    struct slice_list pointer;
    const struct js_value_shape *shape;
    bool errors;
    // The value the target holds at the pointer.
    const struct plan_value *held;
};

// A selected number converted once to a finite `f64`.
struct converted {
    char unused;
};

// A selected row field whose JSON kind does not match the declared type.
struct mapped_field_failure {
    // Zero-based row within the selected list.
    size_t row;
    // Zero-based field within the record; none when the row is not a record.
    struct size_option slot;
    // The scalar type the field declares, or `object` for a row.
    struct slice expected;
    // The JSON kind present at the field's path or the row, or `missing`.
    struct slice actual;
};

struct mapped_field_failure_option {
    bool some;
    struct mapped_field_failure value;
};

struct core_fetch_select_reader_converted {
    struct core_http_json_json_u8_list json;
    size_t limit;
    struct slice lexeme;
    struct slice text;
    struct converted numbers;
    uint8_t wrong_kind;
    struct size_slice_u8_triple_option wrong_field;
    struct mapped_field_failure_option failed_row;
    bool shifted;
};

// Shapes omit list maxima. Follow the corresponding type row as the reader descends.
struct bound_page {
    const struct plan *plan;
    uint32_t ty;
    struct u64_size_pair_bound_limit_result *left;
};

struct core_fetch_select_reader_bound_page {
    struct core_http_json_json_u8_list json;
    size_t limit;
    struct slice lexeme;
    struct slice text;
    struct bound_page numbers;
    uint8_t wrong_kind;
    struct size_slice_u8_triple_option wrong_field;
    struct mapped_field_failure_option failed_row;
    bool shifted;
};

struct fields_field_list {
    struct fields_field *at;
    uint32_t count, room;
};

struct fields_mapped {
    struct slice_js_value_shape_pair_list fields;
    struct fields_field_list paths;
    struct mapped_field_failure_option *failure;
};

struct core_fetch_select_reader_fields_mapped {
    struct core_http_json_json_u8_list json;
    size_t limit;
    struct slice lexeme;
    struct slice text;
    struct fields_mapped numbers;
    uint8_t wrong_kind;
    struct size_slice_u8_triple_option wrong_field;
    struct mapped_field_failure_option failed_row;
    bool shifted;
};

// A selected number handed over as its lexeme, exactly as the body spells it.
struct spelled {
    char unused;
};

struct core_fetch_select_reader_spelled {
    struct core_http_json_json_u8_list json;
    size_t limit;
    struct slice lexeme;
    struct slice text;
    struct spelled numbers;
    uint8_t wrong_kind;
    struct size_slice_u8_triple_option wrong_field;
    struct mapped_field_failure_option failed_row;
    bool shifted;
};

// Each number checked against the JSON number grammar and converted to nothing: the errors pass
// after `Spelled`, which has already decided every number in the body.
struct bound_checked {
    char unused;
};

struct core_fetch_select_reader_bound_checked {
    struct core_http_json_json_u8_list json;
    size_t limit;
    struct slice lexeme;
    struct slice text;
    struct bound_checked numbers;
    uint8_t wrong_kind;
    struct size_slice_u8_triple_option wrong_field;
    struct mapped_field_failure_option failed_row;
    bool shifted;
};

// How one traversal reads the document: whole, as every decode does, or, for a paged reply alone,
// with the next page's cursor read in the same pass.
struct select_document {
    void *self;
};

enum bound_limit_kind : uint8_t {
    BOUND_LIMIT_AGGREGATE,
    BOUND_LIMIT_LIST,
};
struct bound_limit {
    enum bound_limit_kind kind;
    union {
        uint32_t list;
    };
};

struct fields_field {
    struct slice_list path;
    const struct js_value_shape *shape;
    size_t slot;
};

struct plan_value_option_select_counts_pair {
    struct plan_value_option first;
    struct select_counts second;
};

struct u64_size_pair_bound_limit_result {
    bool ok;
    union {
        struct u64_size_pair value;
        struct bound_limit error;
    };
};

#include "support.h"

// ---- engine/core-fetch/src/lib.rs --------------------------------------------------------------

extern const struct fetch_link CORE_FETCH_FETCHES;
extern const struct fetch_link REFUSAL_FIELDS;
struct core_data_failure core_fetch_failure(const struct plan *plan, const struct fetches_row *row, uint32_t ty, struct u8_list body);
bool core_fetch_request(const struct plan *plan, const struct fetches_row *row, struct plan_value_list args, struct slice_option seal, struct http_request *out, struct core_data_failure *error);
struct slice_option core_fetch_expand(struct slice template, bool (*fill)(void *context, struct slice, struct builder *), void *context);
void core_fetch_encode_into(struct slice text, struct builder *out);
struct fetch_link core_fetch_with_pages(struct fetch_link link);
struct plan_value_core_data_failure_result core_fetch_page(const struct plan *plan, const struct fetches_row *row, uint32_t ty, struct u8_list body, struct u64_size_pair budget);
struct plan_value_option_bool_pair core_fetch_with_selection_plan_value_bool(const struct plan *plan, const struct fetches_row *row, uint32_t ty, const struct plan_value *held, struct plan_value_option_bool_pair (*f)(void *context, const struct select_selection *), void *context);
struct plan_value_option_select_counts_pair core_fetch_with_selection_plan_value_select_counts(const struct plan *plan, const struct fetches_row *row, uint32_t ty, const struct plan_value *held, struct plan_value_option_select_counts_pair (*f)(void *context, const struct select_selection *), void *context);
// ---- engine/core-fetch/src/listed.rs -----------------------------------------------------------

// `link` for such a plan, with the decoder its links name: `listed`, told the resources that ask.
struct fetch_link listed_listing(struct fetch_link link, struct plan_value_option (*reply)(const struct plan *, const struct fetches_row *, uint32_t, struct u8_list, const struct plan_value *));
// The declared sources' own reply to a target that holds no list. One that holds a list asks with
// that list in a record beside its resource, and is answered by the reply's landing: the reply,
// its places, and the held list and resource again. Where `asks` names the resource and the reply
// is another list than the held one, its places are the list of those at which it does not share
// the held list's element, in order, every place past the held length among them. The places of
// any other landing are unit.
struct plan_value_option listed(const struct plan *plan, const struct fetches_row *row, uint32_t ty, struct u8_list body, const struct plan_value *held, bool (*asks)(const struct plan *, uint32_t));
// Check conformance, answering whether `held` is `v` and telling `places` each place of a list
// whose element the held one does not share: the one traversal of the two lists finds both.
struct bool_option listed_conforming(const struct plan *plan, uint32_t ty, const struct plan_value *v, const struct plan_value *held, struct plan_value_list *places);
// ---- engine/core-fetch/src/select.rs -----------------------------------------------------------

struct plan_value_option_bool_pair select_listed(struct u8_list body, const struct select_selection *selection);
struct plan_value_option_select_counts_pair select_with(struct u8_list body, const struct select_selection *selection, struct bound_page policy);
struct plan_value_option_select_counts_pair select_with_by(struct u8_list body, const struct select_selection *selection, struct bound_page policy, struct select_document *doc);
// One traversal of the body, its work added to `counts` in development builds.
bool select_read_converted_bool_core_fault_result(struct u8_list body, struct select_counts *counts, struct converted policy, bool (*f)(void *context, struct core_fetch_select_reader_converted *, bool *out, struct core_fault *error), void *context, bool *out, struct core_fault *error);
// One traversal of the body, its work added to `counts` in development builds.
bool select_read_converted_plan_value_option_core_fault_result(struct u8_list body, struct select_counts *counts, struct converted policy, bool (*f)(void *context, struct core_fetch_select_reader_converted *, struct plan_value_option *out, struct core_fault *error), void *context, struct plan_value_option *out, struct core_fault *error);
// One traversal of the body, its work added to `counts` in development builds.
bool select_read_bound_page_plan_value_option_core_fault_result(struct u8_list body, struct select_counts *counts, struct bound_page policy, bool (*f)(void *context, struct core_fetch_select_reader_bound_page *, struct plan_value_option *out, struct core_fault *error), void *context, struct plan_value_option *out, struct core_fault *error);
struct core_fetch_select_reader_converted core_fetch_select_reader_converted_new(struct u8_list body, struct converted numbers);
struct core_fetch_select_reader_bound_page core_fetch_select_reader_bound_page_new(struct u8_list body, struct bound_page numbers);
bool core_fetch_select_reader_converted_document(struct core_fetch_select_reader_converted *self, const struct select_selection *selection, struct plan_value_option *out, struct core_fault *error);
bool core_fetch_select_reader_bound_page_document(struct core_fetch_select_reader_bound_page *self, const struct select_selection *selection, struct plan_value_option *out, struct core_fault *error);
// The root also answers whether a GraphQL reply carries a nonempty `errors` array, when its
// pointer begins with another member.
bool core_fetch_select_reader_converted_root(struct core_fetch_select_reader_converted *self, const struct select_selection *selection, struct plan_value_option_bool_pair *out, struct core_fault *error);
// The root also answers whether a GraphQL reply carries a nonempty `errors` array, when its
// pointer begins with another member.
bool core_fetch_select_reader_bound_page_root(struct core_fetch_select_reader_bound_page *self, const struct select_selection *selection, struct plan_value_option_bool_pair *out, struct core_fault *error);
// Whether the root is an object whose last `errors` member is a nonempty array.
bool core_fetch_select_reader_converted_errors_only(struct core_fetch_select_reader_converted *self, bool *out, struct core_fault *error);
bool core_fetch_select_reader_converted_end(struct core_fetch_select_reader_converted *self, struct core_fault *error);
bool core_fetch_select_reader_bound_page_end(struct core_fetch_select_reader_bound_page *self, struct core_fault *error);
// Descend the pointer from token `level`, then project the shape.
bool core_fetch_select_reader_converted_pointer(struct core_fetch_select_reader_converted *self, const struct select_selection *selection, size_t level, size_t depth, struct plan_value_option *out, struct core_fault *error);
// Descend the pointer from token `level`, then project the shape.
bool core_fetch_select_reader_bound_page_pointer(struct core_fetch_select_reader_bound_page *self, const struct select_selection *selection, size_t level, size_t depth, struct plan_value_option *out, struct core_fault *error);
bool core_fetch_select_reader_converted_children_1(struct core_fetch_select_reader_converted *self, struct slice_x1 names, size_t depth, bool (*matched)(void *context, struct core_fetch_select_reader_converted *, size_t, struct core_fault *error), void *context, struct core_fault *error);
bool core_fetch_select_reader_bound_page_children_1(struct core_fetch_select_reader_bound_page *self, struct slice_x1 names, size_t depth, bool (*matched)(void *context, struct core_fetch_select_reader_bound_page *, size_t, struct core_fault *error), void *context, struct core_fault *error);
bool core_fetch_select_reader_converted_child(struct core_fetch_select_reader_converted *self, size_t slot, const struct js_value_shape *shape, size_t depth, const struct plan_value *held, struct plan_value_option *out, struct core_fault *error);
bool core_fetch_select_reader_bound_page_child(struct core_fetch_select_reader_bound_page *self, size_t slot, const struct js_value_shape *shape, size_t depth, const struct plan_value *held, struct plan_value_option *out, struct core_fault *error);
// The value at the cursor as `shape` selects it, as the current engine projects it; where it is
// identical to `held`, `held` itself.
bool core_fetch_select_reader_converted_project(struct core_fetch_select_reader_converted *self, const struct js_value_shape *shape, size_t depth, const struct plan_value *held, struct plan_value_option *out, struct core_fault *error);
// The value at the cursor as `shape` selects it, as the current engine projects it; where it is
// identical to `held`, `held` itself.
bool core_fetch_select_reader_bound_page_project(struct core_fetch_select_reader_bound_page *self, const struct js_value_shape *shape, size_t depth, const struct plan_value *held, struct plan_value_option *out, struct core_fault *error);
// Compare each part to the held string. On a difference, copy the matching prefix and the
// remaining text to `self.text` and return true.
bool core_fetch_select_reader_converted_text(struct core_fetch_select_reader_converted *self, struct slice_option held, bool *out, struct core_fault *error);
// Compare each part to the held string. On a difference, copy the matching prefix and the
// remaining text to `self.text` and return true.
bool core_fetch_select_reader_bound_page_text(struct core_fetch_select_reader_bound_page *self, struct slice_option held, bool *out, struct core_fault *error);
// A value the reply built anew, counted.
struct plan_value core_fetch_select_reader_converted_built(struct core_fetch_select_reader_converted *self, struct plan_value v);
// A value the reply built anew, counted.
struct plan_value core_fetch_select_reader_bound_page_built(struct core_fetch_select_reader_bound_page *self, struct plan_value v);
bool core_fetch_select_reader_converted_open(struct core_fetch_select_reader_converted *self, size_t depth, struct core_fault *error);
bool core_fetch_select_reader_bound_page_open(struct core_fetch_select_reader_bound_page *self, size_t depth, struct core_fault *error);
// Each member of an open object; `index` names which of `names` its key is.
bool core_fetch_select_reader_converted_members(struct core_fetch_select_reader_converted *self, bool (*member)(void *context, struct core_fetch_select_reader_converted *, struct size_option, struct core_fault *error), void *context, struct slice_list names, struct core_fault *error);
// Each member of an open object; `index` names which of `names` its key is.
bool core_fetch_select_reader_bound_page_members(struct core_fetch_select_reader_bound_page *self, bool (*member)(void *context, struct core_fetch_select_reader_bound_page *, struct size_option, struct core_fault *error), void *context, struct slice_list names, struct core_fault *error);
bool core_fetch_select_reader_converted_elements(struct core_fetch_select_reader_converted *self, bool (*element)(void *context, struct core_fetch_select_reader_converted *, size_t, struct core_fault *error), void *context, struct core_fault *error);
bool core_fetch_select_reader_bound_page_elements(struct core_fetch_select_reader_bound_page *self, bool (*element)(void *context, struct core_fetch_select_reader_bound_page *, size_t, struct core_fault *error), void *context, struct core_fault *error);
bool core_fetch_select_reader_converted_nonempty_array(struct core_fetch_select_reader_converted *self, size_t depth, bool *out, struct core_fault *error);
bool core_fetch_select_reader_bound_page_nonempty_array(struct core_fetch_select_reader_bound_page *self, size_t depth, bool *out, struct core_fault *error);
// Validate and drop one value.
bool core_fetch_select_reader_converted_skip(struct core_fetch_select_reader_converted *self, size_t depth, struct core_fault *error);
// Validate and drop one value.
bool core_fetch_select_reader_bound_page_skip(struct core_fetch_select_reader_bound_page *self, size_t depth, struct core_fault *error);
// One number lexeme, converted once by the current engine's parser.
bool core_fetch_select_reader_converted_number(struct core_fetch_select_reader_converted *self, double *out, struct core_fault *error);
// One number lexeme, converted once by the current engine's parser.
bool core_fetch_select_reader_bound_page_number(struct core_fetch_select_reader_bound_page *self, double *out, struct core_fault *error);
bool core_fetch_select_reader_converted_push(struct core_fetch_select_reader_converted *self, struct core_fault *error);
bool core_fetch_select_reader_bound_page_push(struct core_fetch_select_reader_bound_page *self, struct core_fault *error);
bool core_fetch_select_reader_converted_digits(struct core_fetch_select_reader_converted *self, struct core_fault *error);
bool core_fetch_select_reader_bound_page_digits(struct core_fetch_select_reader_bound_page *self, struct core_fault *error);
// Whether `a` is `b` as the evaluator's sign-preserving equivalence sees it, read without
// descending: one allocation for a string, record or list, equal bits for a number.
bool select_identical(const struct plan_value *a, const struct plan_value *b);
// ---- engine/core-fetch/src/select/bound.rs -----------------------------------------------------

bool bound_page_omitted(struct bound_page self, const struct js_value_shape *shape, struct plan_value *out, struct core_fault *error);
bool bound_page_charge(struct bound_page self, size_t nodes, size_t bytes, struct core_fault *error);
bool bound_page_element(struct bound_page self, size_t index, struct core_fault *error);
struct bound_page bound_page_child(struct bound_page self, size_t slot);
bool bound_page_number(struct core_fetch_select_reader_bound_page *reader, const struct js_value_shape *shape, struct plan_value_option *out, struct core_fault *error);
bool converted_number(struct core_fetch_select_reader_converted *reader, const struct js_value_shape *shape, struct plan_value_option *out, struct core_fault *error);
#define SPELLED_FLAT_FAILURE true
// The lexeme has passed the JSON number grammar and nothing more: one no `f64` holds (`1e400`) is
// handed over too, and the converter decides. A number where the type is not `number` is
// converted and refused as `Converted` refuses it.
bool spelled_number(struct core_fetch_select_reader_spelled *reader, const struct js_value_shape *shape, struct plan_value_option *out, struct core_fault *error);
bool bound_checked_ignored(struct core_fetch_select_reader_bound_checked *reader, struct core_fault *error);
// ---- engine/core-fetch/src/select/bound/fields.rs ----------------------------------------------

bool fields_mapped_number(struct core_fetch_select_reader_fields_mapped *r, const struct js_value_shape *shape, struct plan_value_option *out, struct core_fault *error);
#endif
