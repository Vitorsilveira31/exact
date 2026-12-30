// Copies, equality and order of the types of core-fetch.h.
#include "core-fetch.h"

struct select_counts select_counts_clone(const struct select_counts *x) {
    return *x;
}
bool select_counts_equal(const struct select_counts *a, const struct select_counts *b) {
    return a->bytes == b->bytes && a->numbers == b->numbers && a->values == b->values && a->built == b->built && a->copied == b->copied;
}
int select_counts_compare(const struct select_counts *a, const struct select_counts *b) {
    int order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (a->numbers > b->numbers) - (a->numbers < b->numbers);
    if (!order) order = (a->values > b->values) - (a->values < b->values);
    if (!order) order = (a->built > b->built) - (a->built < b->built);
    return order ? order : (a->copied > b->copied) - (a->copied < b->copied);
}
struct select_selection select_selection_clone(const struct select_selection *x) {
    struct select_selection copy = *x;
    copy.pointer = slice_list_clone(copy.pointer);
    return copy;
}
bool select_selection_equal(const struct select_selection *a, const struct select_selection *b) {
    return slice_list_equal(a->pointer, b->pointer) && (a->shape == b->shape || (a->shape && b->shape && js_value_shape_equal(a->shape, b->shape))) && a->errors == b->errors && (a->held == b->held || (a->held && b->held && plan_value_equal(a->held, b->held)));
}
int select_selection_compare(const struct select_selection *a, const struct select_selection *b) {
    int order = slice_list_compare(a->pointer, b->pointer);
    if (!order) order = (!a->shape || !b->shape ? !!a->shape - !!b->shape : js_value_shape_compare(a->shape, b->shape));
    if (!order) order = (a->errors > b->errors) - (a->errors < b->errors);
    return order ? order : (!a->held || !b->held ? !!a->held - !!b->held : plan_value_compare(a->held, b->held));
}
struct converted converted_clone(struct converted x) {
    return x;
}
bool converted_equal(struct converted a, struct converted b) {
    (void)a;
    (void)b;
    return true;
}
int converted_compare(struct converted a, struct converted b) {
    (void)a;
    (void)b;
    return 0;
}
struct mapped_field_failure mapped_field_failure_clone(const struct mapped_field_failure *x) {
    return *x;
}
bool mapped_field_failure_equal(const struct mapped_field_failure *a, const struct mapped_field_failure *b) {
    return a->row == b->row && size_option_equal(a->slot, b->slot) && slice_equal(a->expected, b->expected) && slice_equal(a->actual, b->actual);
}
int mapped_field_failure_compare(const struct mapped_field_failure *a, const struct mapped_field_failure *b) {
    int order = (a->row > b->row) - (a->row < b->row);
    if (!order) order = size_option_compare(a->slot, b->slot);
    if (!order) order = slice_compare(a->expected, b->expected);
    return order ? order : slice_compare(a->actual, b->actual);
}
struct mapped_field_failure_option mapped_field_failure_option_clone(struct mapped_field_failure_option x) {
    return x;
}
bool mapped_field_failure_option_equal(struct mapped_field_failure_option a, struct mapped_field_failure_option b) {
    return a.some == b.some && (!a.some || mapped_field_failure_equal(&a.value, &b.value));
}
int mapped_field_failure_option_compare(struct mapped_field_failure_option a, struct mapped_field_failure_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return mapped_field_failure_compare(&a.value, &b.value);
}
struct core_fetch_select_reader_converted core_fetch_select_reader_converted_clone(const struct core_fetch_select_reader_converted *x) {
    struct core_fetch_select_reader_converted copy = *x;
    copy.json = core_http_json_json_u8_list_clone(&copy.json);
    return copy;
}
bool core_fetch_select_reader_converted_equal(const struct core_fetch_select_reader_converted *a, const struct core_fetch_select_reader_converted *b) {
    return core_http_json_json_u8_list_equal(&a->json, &b->json) && a->limit == b->limit && slice_equal(a->lexeme, b->lexeme) && slice_equal(a->text, b->text) && converted_equal(a->numbers, b->numbers) && a->wrong_kind == b->wrong_kind && size_slice_u8_triple_option_equal(a->wrong_field, b->wrong_field) && mapped_field_failure_option_equal(a->failed_row, b->failed_row) && a->shifted == b->shifted;
}
int core_fetch_select_reader_converted_compare(const struct core_fetch_select_reader_converted *a, const struct core_fetch_select_reader_converted *b) {
    int order = core_http_json_json_u8_list_compare(&a->json, &b->json);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = slice_compare(a->lexeme, b->lexeme);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = converted_compare(a->numbers, b->numbers);
    if (!order) order = (a->wrong_kind > b->wrong_kind) - (a->wrong_kind < b->wrong_kind);
    if (!order) order = size_slice_u8_triple_option_compare(a->wrong_field, b->wrong_field);
    if (!order) order = mapped_field_failure_option_compare(a->failed_row, b->failed_row);
    return order ? order : (a->shifted > b->shifted) - (a->shifted < b->shifted);
}
struct bound_page bound_page_clone(struct bound_page x) {
    return x;
}
bool bound_page_equal(struct bound_page a, struct bound_page b) {
    return (a.plan == b.plan || (a.plan && b.plan && plan_equal(a.plan, b.plan))) && a.ty == b.ty && (a.left == b.left || (a.left && b.left && u64_size_pair_bound_limit_result_equal(a.left, b.left)));
}
int bound_page_compare(struct bound_page a, struct bound_page b) {
    int order = (!a.plan || !b.plan ? !!a.plan - !!b.plan : plan_compare(a.plan, b.plan));
    if (!order) order = (a.ty > b.ty) - (a.ty < b.ty);
    return order ? order : (!a.left || !b.left ? !!a.left - !!b.left : u64_size_pair_bound_limit_result_compare(a.left, b.left));
}
struct core_fetch_select_reader_bound_page core_fetch_select_reader_bound_page_clone(const struct core_fetch_select_reader_bound_page *x) {
    struct core_fetch_select_reader_bound_page copy = *x;
    copy.json = core_http_json_json_u8_list_clone(&copy.json);
    return copy;
}
bool core_fetch_select_reader_bound_page_equal(const struct core_fetch_select_reader_bound_page *a, const struct core_fetch_select_reader_bound_page *b) {
    return core_http_json_json_u8_list_equal(&a->json, &b->json) && a->limit == b->limit && slice_equal(a->lexeme, b->lexeme) && slice_equal(a->text, b->text) && bound_page_equal(a->numbers, b->numbers) && a->wrong_kind == b->wrong_kind && size_slice_u8_triple_option_equal(a->wrong_field, b->wrong_field) && mapped_field_failure_option_equal(a->failed_row, b->failed_row) && a->shifted == b->shifted;
}
int core_fetch_select_reader_bound_page_compare(const struct core_fetch_select_reader_bound_page *a, const struct core_fetch_select_reader_bound_page *b) {
    int order = core_http_json_json_u8_list_compare(&a->json, &b->json);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = slice_compare(a->lexeme, b->lexeme);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = bound_page_compare(a->numbers, b->numbers);
    if (!order) order = (a->wrong_kind > b->wrong_kind) - (a->wrong_kind < b->wrong_kind);
    if (!order) order = size_slice_u8_triple_option_compare(a->wrong_field, b->wrong_field);
    if (!order) order = mapped_field_failure_option_compare(a->failed_row, b->failed_row);
    return order ? order : (a->shifted > b->shifted) - (a->shifted < b->shifted);
}
struct fields_field_list fields_field_list_clone(struct fields_field_list x) {
    struct fields_field_list copy = COPY(x);
    EACH (item, copy) *item = fields_field_clone(item);
    return copy;
}
bool fields_field_list_equal(struct fields_field_list a, struct fields_field_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fields_field_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fields_field_list_compare(struct fields_field_list a, struct fields_field_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fields_field_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fields_mapped fields_mapped_clone(const struct fields_mapped *x) {
    struct fields_mapped copy = *x;
    copy.fields = slice_js_value_shape_pair_list_clone(copy.fields);
    copy.paths = fields_field_list_clone(copy.paths);
    return copy;
}
bool fields_mapped_equal(const struct fields_mapped *a, const struct fields_mapped *b) {
    return slice_js_value_shape_pair_list_equal(a->fields, b->fields) && fields_field_list_equal(a->paths, b->paths) && (a->failure == b->failure || (a->failure && b->failure && mapped_field_failure_option_equal((*a->failure), (*b->failure))));
}
int fields_mapped_compare(const struct fields_mapped *a, const struct fields_mapped *b) {
    int order = slice_js_value_shape_pair_list_compare(a->fields, b->fields);
    if (!order) order = fields_field_list_compare(a->paths, b->paths);
    return order ? order : (!a->failure || !b->failure ? !!a->failure - !!b->failure : mapped_field_failure_option_compare((*a->failure), (*b->failure)));
}
struct core_fetch_select_reader_fields_mapped core_fetch_select_reader_fields_mapped_clone(const struct core_fetch_select_reader_fields_mapped *x) {
    struct core_fetch_select_reader_fields_mapped copy = *x;
    copy.json = core_http_json_json_u8_list_clone(&copy.json);
    copy.numbers = fields_mapped_clone(&copy.numbers);
    return copy;
}
bool core_fetch_select_reader_fields_mapped_equal(const struct core_fetch_select_reader_fields_mapped *a, const struct core_fetch_select_reader_fields_mapped *b) {
    return core_http_json_json_u8_list_equal(&a->json, &b->json) && a->limit == b->limit && slice_equal(a->lexeme, b->lexeme) && slice_equal(a->text, b->text) && fields_mapped_equal(&a->numbers, &b->numbers) && a->wrong_kind == b->wrong_kind && size_slice_u8_triple_option_equal(a->wrong_field, b->wrong_field) && mapped_field_failure_option_equal(a->failed_row, b->failed_row) && a->shifted == b->shifted;
}
int core_fetch_select_reader_fields_mapped_compare(const struct core_fetch_select_reader_fields_mapped *a, const struct core_fetch_select_reader_fields_mapped *b) {
    int order = core_http_json_json_u8_list_compare(&a->json, &b->json);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = slice_compare(a->lexeme, b->lexeme);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = fields_mapped_compare(&a->numbers, &b->numbers);
    if (!order) order = (a->wrong_kind > b->wrong_kind) - (a->wrong_kind < b->wrong_kind);
    if (!order) order = size_slice_u8_triple_option_compare(a->wrong_field, b->wrong_field);
    if (!order) order = mapped_field_failure_option_compare(a->failed_row, b->failed_row);
    return order ? order : (a->shifted > b->shifted) - (a->shifted < b->shifted);
}
struct spelled spelled_clone(struct spelled x) {
    return x;
}
bool spelled_equal(struct spelled a, struct spelled b) {
    (void)a;
    (void)b;
    return true;
}
int spelled_compare(struct spelled a, struct spelled b) {
    (void)a;
    (void)b;
    return 0;
}
struct core_fetch_select_reader_spelled core_fetch_select_reader_spelled_clone(const struct core_fetch_select_reader_spelled *x) {
    struct core_fetch_select_reader_spelled copy = *x;
    copy.json = core_http_json_json_u8_list_clone(&copy.json);
    return copy;
}
bool core_fetch_select_reader_spelled_equal(const struct core_fetch_select_reader_spelled *a, const struct core_fetch_select_reader_spelled *b) {
    return core_http_json_json_u8_list_equal(&a->json, &b->json) && a->limit == b->limit && slice_equal(a->lexeme, b->lexeme) && slice_equal(a->text, b->text) && spelled_equal(a->numbers, b->numbers) && a->wrong_kind == b->wrong_kind && size_slice_u8_triple_option_equal(a->wrong_field, b->wrong_field) && mapped_field_failure_option_equal(a->failed_row, b->failed_row) && a->shifted == b->shifted;
}
int core_fetch_select_reader_spelled_compare(const struct core_fetch_select_reader_spelled *a, const struct core_fetch_select_reader_spelled *b) {
    int order = core_http_json_json_u8_list_compare(&a->json, &b->json);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = slice_compare(a->lexeme, b->lexeme);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = spelled_compare(a->numbers, b->numbers);
    if (!order) order = (a->wrong_kind > b->wrong_kind) - (a->wrong_kind < b->wrong_kind);
    if (!order) order = size_slice_u8_triple_option_compare(a->wrong_field, b->wrong_field);
    if (!order) order = mapped_field_failure_option_compare(a->failed_row, b->failed_row);
    return order ? order : (a->shifted > b->shifted) - (a->shifted < b->shifted);
}
struct bound_checked bound_checked_clone(struct bound_checked x) {
    return x;
}
bool bound_checked_equal(struct bound_checked a, struct bound_checked b) {
    (void)a;
    (void)b;
    return true;
}
int bound_checked_compare(struct bound_checked a, struct bound_checked b) {
    (void)a;
    (void)b;
    return 0;
}
struct core_fetch_select_reader_bound_checked core_fetch_select_reader_bound_checked_clone(const struct core_fetch_select_reader_bound_checked *x) {
    struct core_fetch_select_reader_bound_checked copy = *x;
    copy.json = core_http_json_json_u8_list_clone(&copy.json);
    return copy;
}
bool core_fetch_select_reader_bound_checked_equal(const struct core_fetch_select_reader_bound_checked *a, const struct core_fetch_select_reader_bound_checked *b) {
    return core_http_json_json_u8_list_equal(&a->json, &b->json) && a->limit == b->limit && slice_equal(a->lexeme, b->lexeme) && slice_equal(a->text, b->text) && bound_checked_equal(a->numbers, b->numbers) && a->wrong_kind == b->wrong_kind && size_slice_u8_triple_option_equal(a->wrong_field, b->wrong_field) && mapped_field_failure_option_equal(a->failed_row, b->failed_row) && a->shifted == b->shifted;
}
int core_fetch_select_reader_bound_checked_compare(const struct core_fetch_select_reader_bound_checked *a, const struct core_fetch_select_reader_bound_checked *b) {
    int order = core_http_json_json_u8_list_compare(&a->json, &b->json);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = slice_compare(a->lexeme, b->lexeme);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = bound_checked_compare(a->numbers, b->numbers);
    if (!order) order = (a->wrong_kind > b->wrong_kind) - (a->wrong_kind < b->wrong_kind);
    if (!order) order = size_slice_u8_triple_option_compare(a->wrong_field, b->wrong_field);
    if (!order) order = mapped_field_failure_option_compare(a->failed_row, b->failed_row);
    return order ? order : (a->shifted > b->shifted) - (a->shifted < b->shifted);
}
struct bound_limit bound_limit_clone(struct bound_limit x) {
    return x;
}
bool bound_limit_equal(struct bound_limit a, struct bound_limit b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case BOUND_LIMIT_LIST:
        return a.list == b.list;
    default:
        return true;
    }
}
int bound_limit_compare(struct bound_limit a, struct bound_limit b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case BOUND_LIMIT_LIST: {
        return (a.list > b.list) - (a.list < b.list);
    }
    default:
        return 0;
    }
}
struct fields_field fields_field_clone(const struct fields_field *x) {
    struct fields_field copy = *x;
    copy.path = slice_list_clone(copy.path);
    return copy;
}
bool fields_field_equal(const struct fields_field *a, const struct fields_field *b) {
    return slice_list_equal(a->path, b->path) && (a->shape == b->shape || (a->shape && b->shape && js_value_shape_equal(a->shape, b->shape))) && a->slot == b->slot;
}
int fields_field_compare(const struct fields_field *a, const struct fields_field *b) {
    int order = slice_list_compare(a->path, b->path);
    if (!order) order = (!a->shape || !b->shape ? !!a->shape - !!b->shape : js_value_shape_compare(a->shape, b->shape));
    return order ? order : (a->slot > b->slot) - (a->slot < b->slot);
}
struct plan_value_option_select_counts_pair plan_value_option_select_counts_pair_clone(const struct plan_value_option_select_counts_pair *x) {
    struct plan_value_option_select_counts_pair copy = *x;
    copy.first = plan_value_option_clone(copy.first);
    return copy;
}
bool plan_value_option_select_counts_pair_equal(const struct plan_value_option_select_counts_pair *a, const struct plan_value_option_select_counts_pair *b) {
    return plan_value_option_equal(a->first, b->first) && select_counts_equal(&a->second, &b->second);
}
int plan_value_option_select_counts_pair_compare(const struct plan_value_option_select_counts_pair *a, const struct plan_value_option_select_counts_pair *b) {
    int order = plan_value_option_compare(a->first, b->first);
    return order ? order : select_counts_compare(&a->second, &b->second);
}
struct u64_size_pair_bound_limit_result u64_size_pair_bound_limit_result_clone(const struct u64_size_pair_bound_limit_result *x) {
    return *x;
}
bool u64_size_pair_bound_limit_result_equal(const struct u64_size_pair_bound_limit_result *a, const struct u64_size_pair_bound_limit_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? u64_size_pair_equal(a->value, b->value) : bound_limit_equal(a->error, b->error);
}
int u64_size_pair_bound_limit_result_compare(const struct u64_size_pair_bound_limit_result *a, const struct u64_size_pair_bound_limit_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? u64_size_pair_compare(a->value, b->value) : bound_limit_compare(a->error, b->error);
}
