// Copies, equality and order of the types of js-value.h.
#include "js-value.h"

struct js_value_declared_error js_value_declared_error_clone(const struct js_value_declared_error *x) {
    return *x;
}
bool js_value_declared_error_equal(const struct js_value_declared_error *a, const struct js_value_declared_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JS_VALUE_DECLARED_ERROR_SHAPE:
        return slice_equal(a->shape, b->shape);
    case JS_VALUE_DECLARED_ERROR_DATA:
        return slice_equal(a->data.first, b->data.first) && slice_equal(a->data.second, b->data.second);
    case JS_VALUE_DECLARED_ERROR_UNAVAILABLE:
        return slice_equal(a->unavailable, b->unavailable);
    default:
        return true;
    }
}
int js_value_declared_error_compare(const struct js_value_declared_error *a, const struct js_value_declared_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JS_VALUE_DECLARED_ERROR_SHAPE: {
        return slice_compare(a->shape, b->shape);
    }
    case JS_VALUE_DECLARED_ERROR_DATA: {
        int order = slice_compare(a->data.first, b->data.first);
        return order ? order : slice_compare(a->data.second, b->data.second);
    }
    case JS_VALUE_DECLARED_ERROR_UNAVAILABLE: {
        return slice_compare(a->unavailable, b->unavailable);
    }
    default:
        return 0;
    }
}
struct declared_text declared_text_clone(const struct declared_text *x) {
    return *x;
}
bool declared_text_equal(const struct declared_text *a, const struct declared_text *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DECLARED_TEXT_MEMBER:
        return slice_equal(a->member.first, b->member.first) && slice_option_equal(a->member.second, b->member.second);
    default:
        return true;
    }
}
int declared_text_compare(const struct declared_text *a, const struct declared_text *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DECLARED_TEXT_MEMBER: {
        int order = slice_compare(a->member.first, b->member.first);
        return order ? order : slice_option_compare(a->member.second, b->member.second);
    }
    default:
        return 0;
    }
}
struct plan_type_check plan_type_check_clone(const struct plan_type_check *x) {
    struct plan_type_check copy = *x;
    copy.spill = u32_size_map_clone(copy.spill);
    return copy;
}
bool plan_type_check_equal(const struct plan_type_check *a, const struct plan_type_check *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u32_size_pair_x16_equal(&a->small, &b->small) && a->len == b->len && u32_size_map_equal(a->spill, b->spill) && u32_x65_equal(&a->visiting, &b->visiting);
}
int plan_type_check_compare(const struct plan_type_check *a, const struct plan_type_check *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = u32_size_pair_x16_compare(&a->small, &b->small);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = u32_size_map_compare(a->spill, b->spill);
    return order ? order : u32_x65_compare(&a->visiting, &b->visiting);
}
struct plan_project plan_project_clone(struct plan_project x) {
    return x;
}
bool plan_project_equal(struct plan_project a, struct plan_project b) {
    return (a.plan == b.plan || (a.plan && b.plan && plan_equal(a.plan, b.plan))) && a.ty == b.ty;
}
int plan_project_compare(struct plan_project a, struct plan_project b) {
    int order = (!a.plan || !b.plan ? !!a.plan - !!b.plan : plan_compare(a.plan, b.plan));
    return order ? order : (a.ty > b.ty) - (a.ty < b.ty);
}
struct pointer_step pointer_step_clone(const struct pointer_step *x) {
    return *x;
}
bool pointer_step_equal(const struct pointer_step *a, const struct pointer_step *b) {
    return plan_project_equal(a->project, b->project) && slice_equal(a->pointer, b->pointer) && (a->errors == b->errors || (a->errors && b->errors && slice_slice_pair_option_equal((*a->errors), (*b->errors))));
}
int pointer_step_compare(const struct pointer_step *a, const struct pointer_step *b) {
    int order = plan_project_compare(a->project, b->project);
    if (!order) order = slice_compare(a->pointer, b->pointer);
    return order ? order : (!a->errors || !b->errors ? !!a->errors - !!b->errors : slice_slice_pair_option_compare((*a->errors), (*b->errors)));
}
struct gql_first_error gql_first_error_clone(const struct gql_first_error *x) {
    return *x;
}
bool gql_first_error_equal(const struct gql_first_error *a, const struct gql_first_error *b) {
    (void)a;
    (void)b;
    return true;
}
int gql_first_error_compare(const struct gql_first_error *a, const struct gql_first_error *b) {
    (void)a;
    (void)b;
    return 0;
}
struct gql_errors gql_errors_clone(const struct gql_errors *x) {
    return *x;
}
bool gql_errors_equal(const struct gql_errors *a, const struct gql_errors *b) {
    (void)a;
    (void)b;
    return true;
}
int gql_errors_compare(const struct gql_errors *a, const struct gql_errors *b) {
    (void)a;
    (void)b;
    return 0;
}
struct js_value_decode_rows js_value_decode_rows_clone(const struct js_value_decode_rows *x) {
    struct js_value_decode_rows copy = *x;
    copy.held = size_u64_pair_u8_list_plan_value_pair_list_map_clone(copy.held);
    copy.next = size_u64_pair_u8_list_plan_value_pair_list_map_clone(copy.next);
    return copy;
}
bool js_value_decode_rows_equal(const struct js_value_decode_rows *a, const struct js_value_decode_rows *b) {
    return size_u64_pair_u8_list_plan_value_pair_list_map_equal(a->held, b->held) && size_u64_pair_u8_list_plan_value_pair_list_map_equal(a->next, b->next);
}
int js_value_decode_rows_compare(const struct js_value_decode_rows *a, const struct js_value_decode_rows *b) {
    int order = size_u64_pair_u8_list_plan_value_pair_list_map_compare(a->held, b->held);
    return order ? order : size_u64_pair_u8_list_plan_value_pair_list_map_compare(a->next, b->next);
}
struct js_value_decode_node js_value_decode_node_clone(struct js_value_decode_node x) {
    return x;
}
bool js_value_decode_node_equal(struct js_value_decode_node a, struct js_value_decode_node b) {
    return (a.first == b.first || (a.first && b.first && js_value_shape_equal(a.first, b.first))) && a.second == b.second && (a.third == b.third || (a.third && b.third && js_value_decode_rows_equal(a.third, b.third)));
}
int js_value_decode_node_compare(struct js_value_decode_node a, struct js_value_decode_node b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : js_value_shape_compare(a.first, b.first));
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : js_value_decode_rows_compare(a.third, b.third));
}
struct json_number json_number_clone(struct json_number x) {
    return x;
}
bool json_number_equal(struct json_number a, struct json_number b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case JSON_NUMBER_POS_INT:
        return a.pos_int == b.pos_int;
    case JSON_NUMBER_NEG_INT:
        return a.neg_int == b.neg_int;
    case JSON_NUMBER_FLOAT:
        return a.float_ == b.float_;
    default:
        return true;
    }
}
int json_number_compare(struct json_number a, struct json_number b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case JSON_NUMBER_POS_INT: {
        return (a.pos_int > b.pos_int) - (a.pos_int < b.pos_int);
    }
    case JSON_NUMBER_NEG_INT: {
        return (a.neg_int > b.neg_int) - (a.neg_int < b.neg_int);
    }
    case JSON_NUMBER_FLOAT: {
        return (a.float_ > b.float_) - (a.float_ < b.float_);
    }
    default:
        return 0;
    }
}
struct js_value_json_json_list js_value_json_json_list_clone(struct js_value_json_json_list x) {
    struct js_value_json_json_list copy = COPY(x);
    EACH (item, copy) *item = js_value_json_json_clone(item);
    return copy;
}
bool js_value_json_json_list_equal(struct js_value_json_json_list a, struct js_value_json_json_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(js_value_json_json_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int js_value_json_json_list_compare(struct js_value_json_json_list a, struct js_value_json_json_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = js_value_json_json_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_js_value_json_json_pair_list slice_js_value_json_json_pair_list_clone(struct slice_js_value_json_json_pair_list x) {
    struct slice_js_value_json_json_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_js_value_json_json_pair_clone(item);
    return copy;
}
bool slice_js_value_json_json_pair_list_equal(struct slice_js_value_json_json_pair_list a, struct slice_js_value_json_json_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_js_value_json_json_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_js_value_json_json_pair_list_compare(struct slice_js_value_json_json_pair_list a, struct slice_js_value_json_json_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_js_value_json_json_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct object object_clone(const struct object *x) {
    struct object copy = *x;
    copy.value = slice_js_value_json_json_pair_list_clone(copy.value);
    return copy;
}
bool object_equal(const struct object *a, const struct object *b) {
    return slice_js_value_json_json_pair_list_equal(a->value, b->value);
}
int object_compare(const struct object *a, const struct object *b) {
    return slice_js_value_json_json_pair_list_compare(a->value, b->value);
}
struct js_value_json_json js_value_json_json_clone(const struct js_value_json_json *x) {
    struct js_value_json_json copy = *x;
    switch (copy.kind) {
    case JS_VALUE_JSON_JSON_ARRAY:
        copy.array = js_value_json_json_list_clone(copy.array);
        break;
    case JS_VALUE_JSON_JSON_OBJECT:
        copy.object = object_clone(&copy.object);
        break;
    default:
        break;
    }
    return copy;
}
bool js_value_json_json_equal(const struct js_value_json_json *a, const struct js_value_json_json *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JS_VALUE_JSON_JSON_BOOL:
        return a->bool_ == b->bool_;
    case JS_VALUE_JSON_JSON_NUMBER:
        return json_number_equal(a->number, b->number);
    case JS_VALUE_JSON_JSON_STRING:
        return slice_equal(a->string, b->string);
    case JS_VALUE_JSON_JSON_ARRAY:
        return js_value_json_json_list_equal(a->array, b->array);
    case JS_VALUE_JSON_JSON_OBJECT:
        return object_equal(&a->object, &b->object);
    default:
        return true;
    }
}
int js_value_json_json_compare(const struct js_value_json_json *a, const struct js_value_json_json *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JS_VALUE_JSON_JSON_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case JS_VALUE_JSON_JSON_NUMBER: {
        return json_number_compare(a->number, b->number);
    }
    case JS_VALUE_JSON_JSON_STRING: {
        return slice_compare(a->string, b->string);
    }
    case JS_VALUE_JSON_JSON_ARRAY: {
        return js_value_json_json_list_compare(a->array, b->array);
    }
    case JS_VALUE_JSON_JSON_OBJECT: {
        return object_compare(&a->object, &b->object);
    }
    default:
        return 0;
    }
}
struct default_value default_value_clone(const struct default_value *x) {
    struct default_value copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool default_value_equal(const struct default_value *a, const struct default_value *b) {
    return u8_list_equal(a->bytes, b->bytes) && slice_option_equal(a->number, b->number);
}
int default_value_compare(const struct default_value *a, const struct default_value *b) {
    int order = u8_list_compare(a->bytes, b->bytes);
    return order ? order : slice_option_compare(a->number, b->number);
}
struct slice_js_value_shape_pair_list slice_js_value_shape_pair_list_clone(struct slice_js_value_shape_pair_list x) {
    struct slice_js_value_shape_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_js_value_shape_pair_clone(item);
    return copy;
}
bool slice_js_value_shape_pair_list_equal(struct slice_js_value_shape_pair_list a, struct slice_js_value_shape_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_js_value_shape_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_js_value_shape_pair_list_compare(struct slice_js_value_shape_pair_list a, struct slice_js_value_shape_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_js_value_shape_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct record_fields record_fields_clone(const struct record_fields *x) {
    struct record_fields copy = *x;
    copy.value = slice_js_value_shape_pair_list_clone(copy.value);
    return copy;
}
int record_fields_compare(const struct record_fields *a, const struct record_fields *b) {
    return slice_js_value_shape_pair_list_compare(a->value, b->value);
}
struct js_value_shape js_value_shape_clone(const struct js_value_shape *x) {
    struct js_value_shape copy = *x;
    switch (copy.kind) {
    case JS_VALUE_SHAPE_OPTION:
        copy.option = SHARE(copy.option);
        break;
    case JS_VALUE_SHAPE_LIST:
        copy.list = SHARE(copy.list);
        break;
    case JS_VALUE_SHAPE_RECORD:
        copy.record = record_fields_clone(&copy.record);
        break;
    case JS_VALUE_SHAPE_DEFAULT:
        copy.default_.first = SHARE(copy.default_.first);
        copy.default_.second = SHARE(copy.default_.second);
        break;
    default:
        break;
    }
    return copy;
}
int js_value_shape_compare(const struct js_value_shape *a, const struct js_value_shape *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JS_VALUE_SHAPE_OPTION: {
        return (!a->option || !b->option ? !!a->option - !!b->option : js_value_shape_compare(a->option, b->option));
    }
    case JS_VALUE_SHAPE_LIST: {
        return (!a->list || !b->list ? !!a->list - !!b->list : js_value_shape_compare(a->list, b->list));
    }
    case JS_VALUE_SHAPE_RECORD: {
        return record_fields_compare(&a->record, &b->record);
    }
    case JS_VALUE_SHAPE_DEFAULT: {
        int order = (!a->default_.first || !b->default_.first ? !!a->default_.first - !!b->default_.first : js_value_shape_compare(a->default_.first, b->default_.first));
        return order ? order : (!a->default_.second || !b->default_.second ? !!a->default_.second - !!b->default_.second : default_value_compare(a->default_.second, b->default_.second));
    }
    default:
        return 0;
    }
}
struct u32_js_value_shape_shared_map u32_js_value_shape_shared_map_clone(struct u32_js_value_shape_shared_map x) {
    struct u32_js_value_shape_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool u32_js_value_shape_shared_map_equal(struct u32_js_value_shape_shared_map a, struct u32_js_value_shape_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && js_value_shape_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int u32_js_value_shape_shared_map_compare(struct u32_js_value_shape_shared_map a, struct u32_js_value_shape_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : js_value_shape_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_shapes plan_shapes_clone(const struct plan_shapes *x) {
    struct plan_shapes copy = *x;
    copy.built = u32_js_value_shape_shared_map_clone(copy.built);
    copy.max_depth = u32_size_map_clone(copy.max_depth);
    copy.visiting = u32_list_clone(copy.visiting);
    return copy;
}
bool plan_shapes_equal(const struct plan_shapes *a, const struct plan_shapes *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u32_js_value_shape_shared_map_equal(a->built, b->built) && u32_size_map_equal(a->max_depth, b->max_depth) && u32_list_equal(a->visiting, b->visiting) && a->constructions == b->constructions;
}
int plan_shapes_compare(const struct plan_shapes *a, const struct plan_shapes *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = u32_js_value_shape_shared_map_compare(a->built, b->built);
    if (!order) order = u32_size_map_compare(a->max_depth, b->max_depth);
    if (!order) order = u32_list_compare(a->visiting, b->visiting);
    return order ? order : (a->constructions > b->constructions) - (a->constructions < b->constructions);
}
struct js_value_kind_js_value_json_json js_value_kind_js_value_json_json_clone(const struct js_value_kind_js_value_json_json *x) {
    struct js_value_kind_js_value_json_json copy = *x;
    switch (copy.kind) {
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_ARRAY:
        copy.array = js_value_json_json_list_clone(copy.array);
        break;
    default:
        break;
    }
    return copy;
}
bool js_value_kind_js_value_json_json_equal(const struct js_value_kind_js_value_json_json *a, const struct js_value_kind_js_value_json_json *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_BOOL:
        return a->bool_ == b->bool_;
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_NUMBER:
        return f64_option_equal(a->number, b->number);
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_STRING:
        return slice_equal(a->string, b->string);
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_ARRAY:
        return js_value_json_json_list_equal(a->array, b->array);
    default:
        return true;
    }
}
int js_value_kind_js_value_json_json_compare(const struct js_value_kind_js_value_json_json *a, const struct js_value_kind_js_value_json_json *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_NUMBER: {
        return f64_option_compare(a->number, b->number);
    }
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_STRING: {
        return slice_compare(a->string, b->string);
    }
    case JS_VALUE_KIND_JS_VALUE_JSON_JSON_ARRAY: {
        return js_value_json_json_list_compare(a->array, b->array);
    }
    default:
        return 0;
    }
}
struct js_value_kind_json js_value_kind_json_clone(const struct js_value_kind_json *x) {
    struct js_value_kind_json copy = *x;
    switch (copy.kind) {
    case JS_VALUE_KIND_JSON_ARRAY:
        copy.array = json_list_clone(copy.array);
        break;
    default:
        break;
    }
    return copy;
}
bool js_value_kind_json_equal(const struct js_value_kind_json *a, const struct js_value_kind_json *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JS_VALUE_KIND_JSON_BOOL:
        return a->bool_ == b->bool_;
    case JS_VALUE_KIND_JSON_NUMBER:
        return f64_option_equal(a->number, b->number);
    case JS_VALUE_KIND_JSON_STRING:
        return slice_equal(a->string, b->string);
    case JS_VALUE_KIND_JSON_ARRAY:
        return json_list_equal(a->array, b->array);
    default:
        return true;
    }
}
int js_value_kind_json_compare(const struct js_value_kind_json *a, const struct js_value_kind_json *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JS_VALUE_KIND_JSON_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case JS_VALUE_KIND_JSON_NUMBER: {
        return f64_option_compare(a->number, b->number);
    }
    case JS_VALUE_KIND_JSON_STRING: {
        return slice_compare(a->string, b->string);
    }
    case JS_VALUE_KIND_JSON_ARRAY: {
        return json_list_compare(a->array, b->array);
    }
    default:
        return 0;
    }
}
struct js_value_parse_error js_value_parse_error_clone(const struct js_value_parse_error *x) {
    return *x;
}
bool js_value_parse_error_equal(const struct js_value_parse_error *a, const struct js_value_parse_error *b) {
    return a->code == b->code && a->line == b->line && a->column == b->column;
}
int js_value_parse_error_compare(const struct js_value_parse_error *a, const struct js_value_parse_error *b) {
    int order = (a->code > b->code) - (a->code < b->code);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->column > b->column) - (a->column < b->column);
}
struct parse_tree parse_tree_clone(const struct parse_tree *x) {
    return *x;
}
bool parse_tree_equal(const struct parse_tree *a, const struct parse_tree *b) {
    (void)a;
    (void)b;
    return true;
}
int parse_tree_compare(const struct parse_tree *a, const struct parse_tree *b) {
    (void)a;
    (void)b;
    return 0;
}
struct key_interner key_interner_clone(const struct key_interner *x) {
    struct key_interner copy = *x;
    copy.slots = u64_slice_option_pair_list_clone(copy.slots);
    return copy;
}
bool key_interner_equal(const struct key_interner *a, const struct key_interner *b) {
    return u64_slice_option_pair_list_equal(a->slots, b->slots);
}
int key_interner_compare(const struct key_interner *a, const struct key_interner *b) {
    return u64_slice_option_pair_list_compare(a->slots, b->slots);
}
struct parse_parser parse_parser_clone(const struct parse_parser *x) {
    struct parse_parser copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    copy.scratch = u8_list_clone(copy.scratch);
    copy.json_scratch = js_value_json_json_list_clone(copy.json_scratch);
    copy.member_scratch = slice_js_value_json_json_pair_list_clone(copy.member_scratch);
    copy.value_scratch = plan_value_list_clone(copy.value_scratch);
    copy.keys = key_interner_clone(&copy.keys);
    return copy;
}
bool parse_parser_equal(const struct parse_parser *a, const struct parse_parser *b) {
    return u8_list_equal(a->bytes, b->bytes) && a->at == b->at && a->depth == b->depth && u8_list_equal(a->scratch, b->scratch) && js_value_json_json_list_equal(a->json_scratch, b->json_scratch) && slice_js_value_json_json_pair_list_equal(a->member_scratch, b->member_scratch) && plan_value_list_equal(a->value_scratch, b->value_scratch) && key_interner_equal(&a->keys, &b->keys);
}
int parse_parser_compare(const struct parse_parser *a, const struct parse_parser *b) {
    int order = u8_list_compare(a->bytes, b->bytes);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = u8_list_compare(a->scratch, b->scratch);
    if (!order) order = js_value_json_json_list_compare(a->json_scratch, b->json_scratch);
    if (!order) order = slice_js_value_json_json_pair_list_compare(a->member_scratch, b->member_scratch);
    if (!order) order = plan_value_list_compare(a->value_scratch, b->value_scratch);
    return order ? order : key_interner_compare(&a->keys, &b->keys);
}
struct parse_items parse_items_clone(const struct parse_items *x) {
    return *x;
}
bool parse_items_equal(const struct parse_items *a, const struct parse_items *b) {
    return (a->parser == b->parser || (a->parser && b->parser && parse_parser_equal(a->parser, b->parser))) && a->first == b->first;
}
int parse_items_compare(const struct parse_items *a, const struct parse_items *b) {
    int order = (!a->parser || !b->parser ? !!a->parser - !!b->parser : parse_parser_compare(a->parser, b->parser));
    return order ? order : (a->first > b->first) - (a->first < b->first);
}
struct parse_members parse_members_clone(const struct parse_members *x) {
    return *x;
}
bool parse_members_equal(const struct parse_members *a, const struct parse_members *b) {
    return (a->parser == b->parser || (a->parser && b->parser && parse_parser_equal(a->parser, b->parser))) && a->first == b->first;
}
int parse_members_compare(const struct parse_members *a, const struct parse_members *b) {
    int order = (!a->parser || !b->parser ? !!a->parser - !!b->parser : parse_parser_compare(a->parser, b->parser));
    return order ? order : (a->first > b->first) - (a->first < b->first);
}
struct slice_js_value_shape_pair slice_js_value_shape_pair_clone(const struct slice_js_value_shape_pair *x) {
    struct slice_js_value_shape_pair copy = *x;
    copy.second = js_value_shape_clone(&copy.second);
    return copy;
}
bool slice_js_value_shape_pair_equal(const struct slice_js_value_shape_pair *a, const struct slice_js_value_shape_pair *b) {
    return slice_equal(a->first, b->first) && js_value_shape_equal(&a->second, &b->second);
}
int slice_js_value_shape_pair_compare(const struct slice_js_value_shape_pair *a, const struct slice_js_value_shape_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : js_value_shape_compare(&a->second, &b->second);
}
struct slice_js_value_json_json_pair slice_js_value_json_json_pair_clone(const struct slice_js_value_json_json_pair *x) {
    struct slice_js_value_json_json_pair copy = *x;
    copy.second = js_value_json_json_clone(&copy.second);
    return copy;
}
bool slice_js_value_json_json_pair_equal(const struct slice_js_value_json_json_pair *a, const struct slice_js_value_json_json_pair *b) {
    return slice_equal(a->first, b->first) && js_value_json_json_equal(&a->second, &b->second);
}
int slice_js_value_json_json_pair_compare(const struct slice_js_value_json_json_pair *a, const struct slice_js_value_json_json_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : js_value_json_json_compare(&a->second, &b->second);
}
struct js_value_json_json_option js_value_json_json_option_clone(struct js_value_json_json_option x) {
    struct js_value_json_json_option copy = x;
    if (copy.some) copy.value = js_value_json_json_clone(&copy.value);
    return copy;
}
bool js_value_json_json_option_equal(struct js_value_json_json_option a, struct js_value_json_json_option b) {
    return a.some == b.some && (!a.some || js_value_json_json_equal(&a.value, &b.value));
}
int js_value_json_json_option_compare(struct js_value_json_json_option a, struct js_value_json_json_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return js_value_json_json_compare(&a.value, &b.value);
}
struct js_value_shape_shared_size_pair js_value_shape_shared_size_pair_clone(struct js_value_shape_shared_size_pair x) {
    struct js_value_shape_shared_size_pair copy = x;
    copy.first = SHARE(copy.first);
    return copy;
}
bool js_value_shape_shared_size_pair_equal(struct js_value_shape_shared_size_pair a, struct js_value_shape_shared_size_pair b) {
    return (a.first == b.first || (a.first && b.first && js_value_shape_equal(a.first, b.first))) && a.second == b.second;
}
int js_value_shape_shared_size_pair_compare(struct js_value_shape_shared_size_pair a, struct js_value_shape_shared_size_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : js_value_shape_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_js_value_json_json_ref_pair_list slice_js_value_json_json_ref_pair_list_clone(struct slice_js_value_json_json_ref_pair_list x) {
    struct slice_js_value_json_json_ref_pair_list copy = COPY(x);
    return copy;
}
bool slice_js_value_json_json_ref_pair_list_equal(struct slice_js_value_json_json_ref_pair_list a, struct slice_js_value_json_json_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_js_value_json_json_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_js_value_json_json_ref_pair_list_compare(struct slice_js_value_json_json_ref_pair_list a, struct slice_js_value_json_json_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_js_value_json_json_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_js_value_json_json_ref_pair slice_js_value_json_json_ref_pair_clone(struct slice_js_value_json_json_ref_pair x) {
    return x;
}
bool slice_js_value_json_json_ref_pair_equal(struct slice_js_value_json_json_ref_pair a, struct slice_js_value_json_json_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && js_value_json_json_equal(a.second, b.second)));
}
int slice_js_value_json_json_ref_pair_compare(struct slice_js_value_json_json_ref_pair a, struct slice_js_value_json_json_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : js_value_json_json_compare(a.second, b.second));
}
struct slice_key_interner_mut_pair slice_key_interner_mut_pair_clone(struct slice_key_interner_mut_pair x) {
    return x;
}
bool slice_key_interner_mut_pair_equal(struct slice_key_interner_mut_pair a, struct slice_key_interner_mut_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && key_interner_equal(a.second, b.second)));
}
int slice_key_interner_mut_pair_compare(struct slice_key_interner_mut_pair a, struct slice_key_interner_mut_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : key_interner_compare(a.second, b.second));
}
struct u8_list_js_value_shape_pair u8_list_js_value_shape_pair_clone(const struct u8_list_js_value_shape_pair *x) {
    struct u8_list_js_value_shape_pair copy = *x;
    copy.first = u8_list_clone(copy.first);
    copy.second = js_value_shape_clone(&copy.second);
    return copy;
}
bool u8_list_js_value_shape_pair_equal(const struct u8_list_js_value_shape_pair *a, const struct u8_list_js_value_shape_pair *b) {
    return u8_list_equal(a->first, b->first) && js_value_shape_equal(&a->second, &b->second);
}
int u8_list_js_value_shape_pair_compare(const struct u8_list_js_value_shape_pair *a, const struct u8_list_js_value_shape_pair *b) {
    int order = u8_list_compare(a->first, b->first);
    return order ? order : js_value_shape_compare(&a->second, &b->second);
}
