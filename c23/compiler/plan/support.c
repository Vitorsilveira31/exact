// Copies, equality and order of the types of plan.h.
#include "plan.h"

struct stdlib_default stdlib_default_clone(struct stdlib_default x) {
    return x;
}
bool stdlib_default_equal(struct stdlib_default a, struct stdlib_default b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case STDLIB_DEFAULT_NUMBER:
        return a.number == b.number;
    case STDLIB_DEFAULT_STR:
        return slice_equal(a.str, b.str);
    default:
        return true;
    }
}
int stdlib_default_compare(struct stdlib_default a, struct stdlib_default b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case STDLIB_DEFAULT_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case STDLIB_DEFAULT_STR: {
        return slice_compare(a.str, b.str);
    }
    default:
        return 0;
    }
}
struct generated_operand generated_operand_clone(struct generated_operand x) {
    return x;
}
bool generated_operand_equal(struct generated_operand a, struct generated_operand b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GENERATED_OPERAND_ENUM:
        return slice_equal(a.enum_, b.enum_);
    case GENERATED_OPERAND_IDX:
        return slice_equal(a.idx, b.idx);
    default:
        return true;
    }
}
int generated_operand_compare(struct generated_operand a, struct generated_operand b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GENERATED_OPERAND_ENUM: {
        return slice_compare(a.enum_, b.enum_);
    }
    case GENERATED_OPERAND_IDX: {
        return slice_compare(a.idx, b.idx);
    }
    default:
        return 0;
    }
}
struct rows_ids rows_ids_clone(const struct rows_ids *x) {
    struct rows_ids copy = *x;
    switch (copy.kind) {
    case ROWS_IDS_U8:
        copy.u8 = u8_list_clone(copy.u8);
        break;
    case ROWS_IDS_U16:
        copy.u16 = u16_list_clone(copy.u16);
        break;
    default:
        break;
    }
    return copy;
}
bool rows_ids_equal(const struct rows_ids *a, const struct rows_ids *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROWS_IDS_U8:
        return u8_list_equal(a->u8, b->u8);
    case ROWS_IDS_U16:
        return u16_list_equal(a->u16, b->u16);
    default:
        return true;
    }
}
int rows_ids_compare(const struct rows_ids *a, const struct rows_ids *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROWS_IDS_U8: {
        return u8_list_compare(a->u8, b->u8);
    }
    case ROWS_IDS_U16: {
        return u16_list_compare(a->u16, b->u16);
    }
    default:
        return 0;
    }
}
struct ids_buf ids_buf_clone(const struct ids_buf *x) {
    struct ids_buf copy = *x;
    switch (copy.kind) {
    case IDS_BUF_U8:
        copy.u8 = u8_list_clone(copy.u8);
        break;
    case IDS_BUF_U16:
        copy.u16 = u16_list_clone(copy.u16);
        break;
    default:
        break;
    }
    return copy;
}
bool ids_buf_equal(const struct ids_buf *a, const struct ids_buf *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case IDS_BUF_U8:
        return u8_list_equal(a->u8, b->u8);
    case IDS_BUF_U16:
        return u16_list_equal(a->u16, b->u16);
    default:
        return true;
    }
}
int ids_buf_compare(const struct ids_buf *a, const struct ids_buf *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case IDS_BUF_U8: {
        return u8_list_compare(a->u8, b->u8);
    }
    case IDS_BUF_U16: {
        return u16_list_compare(a->u16, b->u16);
    }
    default:
        return 0;
    }
}
struct bindings_row_list bindings_row_list_clone(struct bindings_row_list x) {
    struct bindings_row_list copy = COPY(x);
    return copy;
}
bool bindings_row_list_equal(struct bindings_row_list a, struct bindings_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_row_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bindings_row_list_compare(struct bindings_row_list a, struct bindings_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_row_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rows_bindings rows_bindings_clone(const struct rows_bindings *x) {
    struct rows_bindings copy = *x;
    copy.values = bindings_row_list_clone(copy.values);
    copy.ids = ids_buf_clone(&copy.ids);
    copy.slots = u16_list_clone(copy.slots);
    return copy;
}
bool rows_bindings_equal(const struct rows_bindings *a, const struct rows_bindings *b) {
    return a->count == b->count && a->limit == b->limit && a->max_slots == b->max_slots && bindings_row_list_equal(a->values, b->values) && ids_buf_equal(&a->ids, &b->ids) && u16_list_equal(a->slots, b->slots);
}
int rows_bindings_compare(const struct rows_bindings *a, const struct rows_bindings *b) {
    int order = (a->count > b->count) - (a->count < b->count);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = (a->max_slots > b->max_slots) - (a->max_slots < b->max_slots);
    if (!order) order = bindings_row_list_compare(a->values, b->values);
    if (!order) order = ids_buf_compare(&a->ids, &b->ids);
    return order ? order : u16_list_compare(a->slots, b->slots);
}
struct bindings_row_size_pair_option_list bindings_row_size_pair_option_list_clone(struct bindings_row_size_pair_option_list x) {
    struct bindings_row_size_pair_option_list copy = COPY(x);
    return copy;
}
bool bindings_row_size_pair_option_list_equal(struct bindings_row_size_pair_option_list a, struct bindings_row_size_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_row_size_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bindings_row_size_pair_option_list_compare(struct bindings_row_size_pair_option_list a, struct bindings_row_size_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_row_size_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct binding_cache_size binding_cache_size_clone(const struct binding_cache_size *x) {
    struct binding_cache_size copy = *x;
    copy.value = bindings_row_size_pair_option_list_clone(copy.value);
    return copy;
}
bool binding_cache_size_equal(const struct binding_cache_size *a, const struct binding_cache_size *b) {
    return bindings_row_size_pair_option_list_equal(a->value, b->value);
}
int binding_cache_size_compare(const struct binding_cache_size *a, const struct binding_cache_size *b) {
    return bindings_row_size_pair_option_list_compare(a->value, b->value);
}
struct types_id types_id_clone(struct types_id x) {
    return x;
}
bool types_id_equal(struct types_id a, struct types_id b) {
    return a.value == b.value;
}
int types_id_compare(struct types_id a, struct types_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct fields_range fields_range_clone(struct fields_range x) {
    return x;
}
bool fields_range_equal(struct fields_range a, struct fields_range b) {
    return a.start == b.start && a.len == b.len;
}
int fields_range_compare(struct fields_range a, struct fields_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct str_id str_id_clone(struct str_id x) {
    return x;
}
bool str_id_equal(struct str_id a, struct str_id b) {
    return a.value == b.value;
}
int str_id_compare(struct str_id a, struct str_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct types_row types_row_clone(const struct types_row *x) {
    return *x;
}
bool types_row_equal(const struct types_row *a, const struct types_row *b) {
    return a->kind == b->kind && u32_option_equal(a->elem, b->elem) && fields_range_equal(a->fields, b->fields) && str_id_equal(a->name, b->name);
}
int types_row_compare(const struct types_row *a, const struct types_row *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = u32_option_compare(a->elem, b->elem);
    if (!order) order = fields_range_compare(a->fields, b->fields);
    return order ? order : str_id_compare(a->name, b->name);
}
struct fields_id fields_id_clone(struct fields_id x) {
    return x;
}
bool fields_id_equal(struct fields_id a, struct fields_id b) {
    return a.value == b.value;
}
int fields_id_compare(struct fields_id a, struct fields_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct fields_row fields_row_clone(const struct fields_row *x) {
    return *x;
}
bool fields_row_equal(const struct fields_row *a, const struct fields_row *b) {
    return str_id_equal(a->name, b->name) && a->ty == b->ty;
}
int fields_row_compare(const struct fields_row *a, const struct fields_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : (a->ty > b->ty) - (a->ty < b->ty);
}
struct faces_id faces_id_clone(struct faces_id x) {
    return x;
}
bool faces_id_equal(struct faces_id a, struct faces_id b) {
    return a.value == b.value;
}
int faces_id_compare(struct faces_id a, struct faces_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct faces_range faces_range_clone(struct faces_range x) {
    return x;
}
bool faces_range_equal(struct faces_range a, struct faces_range b) {
    return a.start == b.start && a.len == b.len;
}
int faces_range_compare(struct faces_range a, struct faces_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct faces_row faces_row_clone(const struct faces_row *x) {
    return *x;
}
bool faces_row_equal(const struct faces_row *a, const struct faces_row *b) {
    return str_id_equal(a->source, b->source) && a->weight == b->weight && a->weight_max == b->weight_max && a->stretch_min == b->stretch_min && a->stretch_max == b->stretch_max && a->italic == b->italic;
}
int faces_row_compare(const struct faces_row *a, const struct faces_row *b) {
    int order = str_id_compare(a->source, b->source);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->weight_max > b->weight_max) - (a->weight_max < b->weight_max);
    if (!order) order = (a->stretch_min > b->stretch_min) - (a->stretch_min < b->stretch_min);
    if (!order) order = (a->stretch_max > b->stretch_max) - (a->stretch_max < b->stretch_max);
    return order ? order : (a->italic > b->italic) - (a->italic < b->italic);
}
struct families_id families_id_clone(struct families_id x) {
    return x;
}
bool families_id_equal(struct families_id a, struct families_id b) {
    return a.value == b.value;
}
int families_id_compare(struct families_id a, struct families_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct families_row families_row_clone(const struct families_row *x) {
    return *x;
}
bool families_row_equal(const struct families_row *a, const struct families_row *b) {
    return str_id_equal(a->name, b->name) && faces_range_equal(a->faces, b->faces);
}
int families_row_compare(const struct families_row *a, const struct families_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : faces_range_compare(a->faces, b->faces);
}
struct stacks_id stacks_id_clone(struct stacks_id x) {
    return x;
}
bool stacks_id_equal(struct stacks_id a, struct stacks_id b) {
    return a.value == b.value;
}
int stacks_id_compare(struct stacks_id a, struct stacks_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct stack_members_range stack_members_range_clone(struct stack_members_range x) {
    return x;
}
bool stack_members_range_equal(struct stack_members_range a, struct stack_members_range b) {
    return a.start == b.start && a.len == b.len;
}
int stack_members_range_compare(struct stack_members_range a, struct stack_members_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct stacks_row stacks_row_clone(const struct stacks_row *x) {
    return *x;
}
bool stacks_row_equal(const struct stacks_row *a, const struct stacks_row *b) {
    return stack_members_range_equal(a->members, b->members);
}
int stacks_row_compare(const struct stacks_row *a, const struct stacks_row *b) {
    return stack_members_range_compare(a->members, b->members);
}
struct stack_members_id stack_members_id_clone(struct stack_members_id x) {
    return x;
}
bool stack_members_id_equal(struct stack_members_id a, struct stack_members_id b) {
    return a.value == b.value;
}
int stack_members_id_compare(struct stack_members_id a, struct stack_members_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct stack_members_row stack_members_row_clone(const struct stack_members_row *x) {
    return *x;
}
bool stack_members_row_equal(const struct stack_members_row *a, const struct stack_members_row *b) {
    return a->kind == b->kind && u32_option_equal(a->family, b->family);
}
int stack_members_row_compare(const struct stack_members_row *a, const struct stack_members_row *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : u32_option_compare(a->family, b->family);
}
struct slots_id slots_id_clone(struct slots_id x) {
    return x;
}
bool slots_id_equal(struct slots_id a, struct slots_id b) {
    return a.value == b.value;
}
int slots_id_compare(struct slots_id a, struct slots_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct slots_range slots_range_clone(struct slots_range x) {
    return x;
}
bool slots_range_equal(struct slots_range a, struct slots_range b) {
    return a.start == b.start && a.len == b.len;
}
int slots_range_compare(struct slots_range a, struct slots_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct plan_code plan_code_clone(struct plan_code x) {
    return x;
}
bool plan_code_equal(struct plan_code a, struct plan_code b) {
    return a.offset == b.offset && a.len == b.len;
}
int plan_code_compare(struct plan_code a, struct plan_code b) {
    int order = (a.offset > b.offset) - (a.offset < b.offset);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct slots_row slots_row_clone(const struct slots_row *x) {
    return *x;
}
bool slots_row_equal(const struct slots_row *a, const struct slots_row *b) {
    return str_id_equal(a->name, b->name) && a->ty == b->ty && plan_code_equal(a->init, b->init) && u32_option_equal(a->owner, b->owner) && a->late == b->late && a->persist == b->persist;
}
int slots_row_compare(const struct slots_row *a, const struct slots_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = plan_code_compare(a->init, b->init);
    if (!order) order = u32_option_compare(a->owner, b->owner);
    if (!order) order = (a->late > b->late) - (a->late < b->late);
    return order ? order : (a->persist > b->persist) - (a->persist < b->persist);
}
struct derives_id derives_id_clone(struct derives_id x) {
    return x;
}
bool derives_id_equal(struct derives_id a, struct derives_id b) {
    return a.value == b.value;
}
int derives_id_compare(struct derives_id a, struct derives_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct derives_range derives_range_clone(struct derives_range x) {
    return x;
}
bool derives_range_equal(struct derives_range a, struct derives_range b) {
    return a.start == b.start && a.len == b.len;
}
int derives_range_compare(struct derives_range a, struct derives_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct derives_row derives_row_clone(const struct derives_row *x) {
    return *x;
}
bool derives_row_equal(const struct derives_row *a, const struct derives_row *b) {
    return str_id_equal(a->name, b->name) && a->ty == b->ty && plan_code_equal(a->body, b->body) && u32_option_equal(a->owner, b->owner) && a->unsettled == b->unsettled;
}
int derives_row_compare(const struct derives_row *a, const struct derives_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = plan_code_compare(a->body, b->body);
    if (!order) order = u32_option_compare(a->owner, b->owner);
    return order ? order : (a->unsettled > b->unsettled) - (a->unsettled < b->unsettled);
}
struct resources_id resources_id_clone(struct resources_id x) {
    return x;
}
bool resources_id_equal(struct resources_id a, struct resources_id b) {
    return a.value == b.value;
}
int resources_id_compare(struct resources_id a, struct resources_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct args_range args_range_clone(struct args_range x) {
    return x;
}
bool args_range_equal(struct args_range a, struct args_range b) {
    return a.start == b.start && a.len == b.len;
}
int args_range_compare(struct args_range a, struct args_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct bytes bytes_clone(struct bytes x) {
    return x;
}
bool bytes_equal(struct bytes a, struct bytes b) {
    return a.offset == b.offset && a.len == b.len;
}
int bytes_compare(struct bytes a, struct bytes b) {
    int order = (a.offset > b.offset) - (a.offset < b.offset);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct resources_row resources_row_clone(const struct resources_row *x) {
    return *x;
}
bool resources_row_equal(const struct resources_row *a, const struct resources_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->source, b->source) && args_range_equal(a->args, b->args) && a->context == b->context && a->ty == b->ty && bytes_equal(a->initial, b->initial) && bytes_equal(a->initial_args, b->initial_args) && a->reader == b->reader && u32_option_equal(a->placeholder, b->placeholder) && bytes_equal(a->placeholder_value, b->placeholder_value) && args_range_equal(a->each, b->each) && a->transient == b->transient && a->keep == b->keep && args_range_equal(a->gate, b->gate);
}
int resources_row_compare(const struct resources_row *a, const struct resources_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = str_id_compare(a->source, b->source);
    if (!order) order = args_range_compare(a->args, b->args);
    if (!order) order = (a->context > b->context) - (a->context < b->context);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = bytes_compare(a->initial, b->initial);
    if (!order) order = bytes_compare(a->initial_args, b->initial_args);
    if (!order) order = (a->reader > b->reader) - (a->reader < b->reader);
    if (!order) order = u32_option_compare(a->placeholder, b->placeholder);
    if (!order) order = bytes_compare(a->placeholder_value, b->placeholder_value);
    if (!order) order = args_range_compare(a->each, b->each);
    if (!order) order = (a->transient > b->transient) - (a->transient < b->transient);
    if (!order) order = (a->keep > b->keep) - (a->keep < b->keep);
    return order ? order : args_range_compare(a->gate, b->gate);
}
struct mutations_id mutations_id_clone(struct mutations_id x) {
    return x;
}
bool mutations_id_equal(struct mutations_id a, struct mutations_id b) {
    return a.value == b.value;
}
int mutations_id_compare(struct mutations_id a, struct mutations_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct mutation_refreshes_range mutation_refreshes_range_clone(struct mutation_refreshes_range x) {
    return x;
}
bool mutation_refreshes_range_equal(struct mutation_refreshes_range a, struct mutation_refreshes_range b) {
    return a.start == b.start && a.len == b.len;
}
int mutation_refreshes_range_compare(struct mutation_refreshes_range a, struct mutation_refreshes_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct mutations_row mutations_row_clone(const struct mutations_row *x) {
    return *x;
}
bool mutations_row_equal(const struct mutations_row *a, const struct mutations_row *b) {
    return str_id_equal(a->name, b->name) && a->slot == b->slot && a->ty == b->ty && mutation_refreshes_range_equal(a->refreshes, b->refreshes) && u32_option_equal(a->then, b->then) && a->mode == b->mode;
}
int mutations_row_compare(const struct mutations_row *a, const struct mutations_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->slot > b->slot) - (a->slot < b->slot);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = mutation_refreshes_range_compare(a->refreshes, b->refreshes);
    if (!order) order = u32_option_compare(a->then, b->then);
    return order ? order : (a->mode > b->mode) - (a->mode < b->mode);
}
struct mutation_refreshes_id mutation_refreshes_id_clone(struct mutation_refreshes_id x) {
    return x;
}
bool mutation_refreshes_id_equal(struct mutation_refreshes_id a, struct mutation_refreshes_id b) {
    return a.value == b.value;
}
int mutation_refreshes_id_compare(struct mutation_refreshes_id a, struct mutation_refreshes_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct mutation_refreshes_row mutation_refreshes_row_clone(const struct mutation_refreshes_row *x) {
    return *x;
}
bool mutation_refreshes_row_equal(const struct mutation_refreshes_row *a, const struct mutation_refreshes_row *b) {
    return a->resource == b->resource;
}
int mutation_refreshes_row_compare(const struct mutation_refreshes_row *a, const struct mutation_refreshes_row *b) {
    return (a->resource > b->resource) - (a->resource < b->resource);
}
struct args_id args_id_clone(struct args_id x) {
    return x;
}
bool args_id_equal(struct args_id a, struct args_id b) {
    return a.value == b.value;
}
int args_id_compare(struct args_id a, struct args_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct args_row args_row_clone(const struct args_row *x) {
    return *x;
}
bool args_row_equal(const struct args_row *a, const struct args_row *b) {
    return plan_code_equal(a->expr, b->expr);
}
int args_row_compare(const struct args_row *a, const struct args_row *b) {
    return plan_code_compare(a->expr, b->expr);
}
struct sources_id sources_id_clone(struct sources_id x) {
    return x;
}
bool sources_id_equal(struct sources_id a, struct sources_id b) {
    return a.value == b.value;
}
int sources_id_compare(struct sources_id a, struct sources_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct source_params_range source_params_range_clone(struct source_params_range x) {
    return x;
}
bool source_params_range_equal(struct source_params_range a, struct source_params_range b) {
    return a.start == b.start && a.len == b.len;
}
int source_params_range_compare(struct source_params_range a, struct source_params_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct sources_row sources_row_clone(const struct sources_row *x) {
    return *x;
}
bool sources_row_equal(const struct sources_row *a, const struct sources_row *b) {
    return str_id_equal(a->name, b->name) && source_params_range_equal(a->params, b->params) && a->ty == b->ty;
}
int sources_row_compare(const struct sources_row *a, const struct sources_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = source_params_range_compare(a->params, b->params);
    return order ? order : (a->ty > b->ty) - (a->ty < b->ty);
}
struct modules_row modules_row_clone(const struct modules_row *x) {
    return *x;
}
bool modules_row_equal(const struct modules_row *a, const struct modules_row *b) {
    return a->source == b->source && str_id_equal(a->extension, b->extension) && str_id_equal(a->package, b->package) && str_id_equal(a->declared, b->declared) && a->send == b->send && a->live == b->live && str_id_equal(a->request, b->request) && str_id_equal(a->sync, b->sync) && str_id_equal(a->substitute, b->substitute);
}
int modules_row_compare(const struct modules_row *a, const struct modules_row *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    if (!order) order = str_id_compare(a->extension, b->extension);
    if (!order) order = str_id_compare(a->package, b->package);
    if (!order) order = str_id_compare(a->declared, b->declared);
    if (!order) order = (a->send > b->send) - (a->send < b->send);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = str_id_compare(a->request, b->request);
    if (!order) order = str_id_compare(a->sync, b->sync);
    return order ? order : str_id_compare(a->substitute, b->substitute);
}
struct fetch_parts_range fetch_parts_range_clone(struct fetch_parts_range x) {
    return x;
}
bool fetch_parts_range_equal(struct fetch_parts_range a, struct fetch_parts_range b) {
    return a.start == b.start && a.len == b.len;
}
int fetch_parts_range_compare(struct fetch_parts_range a, struct fetch_parts_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct fetch_parts_row fetch_parts_row_clone(const struct fetch_parts_row *x) {
    return *x;
}
bool fetch_parts_row_equal(const struct fetch_parts_row *a, const struct fetch_parts_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->value, b->value);
}
int fetch_parts_row_compare(const struct fetch_parts_row *a, const struct fetch_parts_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : str_id_compare(a->value, b->value);
}
struct fetches_id fetches_id_clone(struct fetches_id x) {
    return x;
}
bool fetches_id_equal(struct fetches_id a, struct fetches_id b) {
    return a.value == b.value;
}
int fetches_id_compare(struct fetches_id a, struct fetches_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct fetches_row fetches_row_clone(const struct fetches_row *x) {
    return *x;
}
bool fetches_row_equal(const struct fetches_row *a, const struct fetches_row *b) {
    return a->source == b->source && str_id_equal(a->method, b->method) && str_id_equal(a->url, b->url) && str_id_equal(a->origin, b->origin) && fetch_parts_range_equal(a->params, b->params) && fetch_parts_range_equal(a->headers, b->headers) && str_id_equal(a->body, b->body) && str_id_equal(a->document, b->document) && str_id_equal(a->pointer, b->pointer);
}
int fetches_row_compare(const struct fetches_row *a, const struct fetches_row *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    if (!order) order = str_id_compare(a->method, b->method);
    if (!order) order = str_id_compare(a->url, b->url);
    if (!order) order = str_id_compare(a->origin, b->origin);
    if (!order) order = fetch_parts_range_compare(a->params, b->params);
    if (!order) order = fetch_parts_range_compare(a->headers, b->headers);
    if (!order) order = str_id_compare(a->body, b->body);
    if (!order) order = str_id_compare(a->document, b->document);
    return order ? order : str_id_compare(a->pointer, b->pointer);
}
struct module_events_row module_events_row_clone(const struct module_events_row *x) {
    return *x;
}
bool module_events_row_equal(const struct module_events_row *a, const struct module_events_row *b) {
    return str_id_equal(a->extension, b->extension) && str_id_equal(a->package, b->package) && str_id_equal(a->declared, b->declared) && a->action == b->action && str_id_equal(a->raised, b->raised) && a->hold == b->hold && a->budget == b->budget;
}
int module_events_row_compare(const struct module_events_row *a, const struct module_events_row *b) {
    int order = str_id_compare(a->extension, b->extension);
    if (!order) order = str_id_compare(a->package, b->package);
    if (!order) order = str_id_compare(a->declared, b->declared);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = str_id_compare(a->raised, b->raised);
    if (!order) order = (a->hold > b->hold) - (a->hold < b->hold);
    return order ? order : (a->budget > b->budget) - (a->budget < b->budget);
}
struct tools_row tools_row_clone(const struct tools_row *x) {
    return *x;
}
bool tools_row_equal(const struct tools_row *a, const struct tools_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->consequence, b->consequence) && a->additive == b->additive && a->idempotent == b->idempotent && a->closed == b->closed && str_id_equal(a->description, b->description) && a->action == b->action && u32_option_equal(a->returns, b->returns) && u32_option_equal(a->fails, b->fails) && u32_option_equal(a->available, b->available) && str_id_equal(a->face, b->face);
}
int tools_row_compare(const struct tools_row *a, const struct tools_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = str_id_compare(a->consequence, b->consequence);
    if (!order) order = (a->additive > b->additive) - (a->additive < b->additive);
    if (!order) order = (a->idempotent > b->idempotent) - (a->idempotent < b->idempotent);
    if (!order) order = (a->closed > b->closed) - (a->closed < b->closed);
    if (!order) order = str_id_compare(a->description, b->description);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = u32_option_compare(a->returns, b->returns);
    if (!order) order = u32_option_compare(a->fails, b->fails);
    if (!order) order = u32_option_compare(a->available, b->available);
    return order ? order : str_id_compare(a->face, b->face);
}
struct source_params_id source_params_id_clone(struct source_params_id x) {
    return x;
}
bool source_params_id_equal(struct source_params_id a, struct source_params_id b) {
    return a.value == b.value;
}
int source_params_id_compare(struct source_params_id a, struct source_params_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct source_params_row source_params_row_clone(const struct source_params_row *x) {
    return *x;
}
bool source_params_row_equal(const struct source_params_row *a, const struct source_params_row *b) {
    return a->ty == b->ty;
}
int source_params_row_compare(const struct source_params_row *a, const struct source_params_row *b) {
    return (a->ty > b->ty) - (a->ty < b->ty);
}
struct actions_id actions_id_clone(struct actions_id x) {
    return x;
}
bool actions_id_equal(struct actions_id a, struct actions_id b) {
    return a.value == b.value;
}
int actions_id_compare(struct actions_id a, struct actions_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct actions_range actions_range_clone(struct actions_range x) {
    return x;
}
bool actions_range_equal(struct actions_range a, struct actions_range b) {
    return a.start == b.start && a.len == b.len;
}
int actions_range_compare(struct actions_range a, struct actions_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct params_range params_range_clone(struct params_range x) {
    return x;
}
bool params_range_equal(struct params_range a, struct params_range b) {
    return a.start == b.start && a.len == b.len;
}
int params_range_compare(struct params_range a, struct params_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct writes_range writes_range_clone(struct writes_range x) {
    return x;
}
bool writes_range_equal(struct writes_range a, struct writes_range b) {
    return a.start == b.start && a.len == b.len;
}
int writes_range_compare(struct writes_range a, struct writes_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct actions_row actions_row_clone(const struct actions_row *x) {
    return *x;
}
bool actions_row_equal(const struct actions_row *a, const struct actions_row *b) {
    return str_id_equal(a->name, b->name) && params_range_equal(a->params, b->params) && writes_range_equal(a->writes, b->writes) && plan_code_equal(a->body, b->body);
}
int actions_row_compare(const struct actions_row *a, const struct actions_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = params_range_compare(a->params, b->params);
    if (!order) order = writes_range_compare(a->writes, b->writes);
    return order ? order : plan_code_compare(a->body, b->body);
}
struct params_id params_id_clone(struct params_id x) {
    return x;
}
bool params_id_equal(struct params_id a, struct params_id b) {
    return a.value == b.value;
}
int params_id_compare(struct params_id a, struct params_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct params_row params_row_clone(const struct params_row *x) {
    return *x;
}
bool params_row_equal(const struct params_row *a, const struct params_row *b) {
    return str_id_equal(a->name, b->name) && a->ty == b->ty;
}
int params_row_compare(const struct params_row *a, const struct params_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : (a->ty > b->ty) - (a->ty < b->ty);
}
struct writes_id writes_id_clone(struct writes_id x) {
    return x;
}
bool writes_id_equal(struct writes_id a, struct writes_id b) {
    return a.value == b.value;
}
int writes_id_compare(struct writes_id a, struct writes_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct writes_row writes_row_clone(const struct writes_row *x) {
    return *x;
}
bool writes_row_equal(const struct writes_row *a, const struct writes_row *b) {
    return a->slot == b->slot;
}
int writes_row_compare(const struct writes_row *a, const struct writes_row *b) {
    return (a->slot > b->slot) - (a->slot < b->slot);
}
struct timers_id timers_id_clone(struct timers_id x) {
    return x;
}
bool timers_id_equal(struct timers_id a, struct timers_id b) {
    return a.value == b.value;
}
int timers_id_compare(struct timers_id a, struct timers_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct timers_range timers_range_clone(struct timers_range x) {
    return x;
}
bool timers_range_equal(struct timers_range a, struct timers_range b) {
    return a.start == b.start && a.len == b.len;
}
int timers_range_compare(struct timers_range a, struct timers_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct timers_row timers_row_clone(const struct timers_row *x) {
    return *x;
}
bool timers_row_equal(const struct timers_row *a, const struct timers_row *b) {
    return a->change == b->change && a->wait == b->wait && a->max_ms == b->max_ms && a->tolerance_ms == b->tolerance_ms && a->interval_ms == b->interval_ms && a->action == b->action && a->once == b->once && a->frame == b->frame && str_id_equal(a->name, b->name) && a->gated == b->gated && plan_code_equal(a->gate, b->gate) && a->keyed == b->keyed && plan_code_equal(a->key, b->key);
}
int timers_row_compare(const struct timers_row *a, const struct timers_row *b) {
    int order = (a->change > b->change) - (a->change < b->change);
    if (!order) order = (a->wait > b->wait) - (a->wait < b->wait);
    if (!order) order = (a->max_ms > b->max_ms) - (a->max_ms < b->max_ms);
    if (!order) order = (a->tolerance_ms > b->tolerance_ms) - (a->tolerance_ms < b->tolerance_ms);
    if (!order) order = (a->interval_ms > b->interval_ms) - (a->interval_ms < b->interval_ms);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = (a->once > b->once) - (a->once < b->once);
    if (!order) order = (a->frame > b->frame) - (a->frame < b->frame);
    if (!order) order = str_id_compare(a->name, b->name);
    if (!order) order = (a->gated > b->gated) - (a->gated < b->gated);
    if (!order) order = plan_code_compare(a->gate, b->gate);
    if (!order) order = (a->keyed > b->keyed) - (a->keyed < b->keyed);
    return order ? order : plan_code_compare(a->key, b->key);
}
struct sequences_id sequences_id_clone(struct sequences_id x) {
    return x;
}
bool sequences_id_equal(struct sequences_id a, struct sequences_id b) {
    return a.value == b.value;
}
int sequences_id_compare(struct sequences_id a, struct sequences_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct sequences_row sequences_row_clone(const struct sequences_row *x) {
    return *x;
}
bool sequences_row_equal(const struct sequences_row *a, const struct sequences_row *b) {
    return str_id_equal(a->name, b->name) && a->gated == b->gated && plan_code_equal(a->gate, b->gate) && a->keyed == b->keyed && plan_code_equal(a->key, b->key) && plan_code_equal(a->tracks, b->tracks) && plan_code_equal(a->bpm, b->bpm) && plan_code_equal(a->from, b->from) && plan_code_equal(a->count_in, b->count_in) && plan_code_equal(a->clock, b->clock) && plan_code_equal(a->clock_out, b->clock_out) && u32_option_equal(a->ended, b->ended);
}
int sequences_row_compare(const struct sequences_row *a, const struct sequences_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->gated > b->gated) - (a->gated < b->gated);
    if (!order) order = plan_code_compare(a->gate, b->gate);
    if (!order) order = (a->keyed > b->keyed) - (a->keyed < b->keyed);
    if (!order) order = plan_code_compare(a->key, b->key);
    if (!order) order = plan_code_compare(a->tracks, b->tracks);
    if (!order) order = plan_code_compare(a->bpm, b->bpm);
    if (!order) order = plan_code_compare(a->from, b->from);
    if (!order) order = plan_code_compare(a->count_in, b->count_in);
    if (!order) order = plan_code_compare(a->clock, b->clock);
    if (!order) order = plan_code_compare(a->clock_out, b->clock_out);
    return order ? order : u32_option_compare(a->ended, b->ended);
}
struct regions_id regions_id_clone(struct regions_id x) {
    return x;
}
bool regions_id_equal(struct regions_id a, struct regions_id b) {
    return a.value == b.value;
}
int regions_id_compare(struct regions_id a, struct regions_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct arms_range arms_range_clone(struct arms_range x) {
    return x;
}
bool arms_range_equal(struct arms_range a, struct arms_range b) {
    return a.start == b.start && a.len == b.len;
}
int arms_range_compare(struct arms_range a, struct arms_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct regions_row regions_row_clone(const struct regions_row *x) {
    return *x;
}
bool regions_row_equal(const struct regions_row *a, const struct regions_row *b) {
    return a->kind == b->kind && u32_option_equal(a->parent, b->parent) && u32_option_equal(a->arm, b->arm) && a->order == b->order && plan_code_equal(a->subject, b->subject) && plan_code_equal(a->key, b->key) && arms_range_equal(a->arms, b->arms);
}
int regions_row_compare(const struct regions_row *a, const struct regions_row *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = u32_option_compare(a->arm, b->arm);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = plan_code_compare(a->subject, b->subject);
    if (!order) order = plan_code_compare(a->key, b->key);
    return order ? order : arms_range_compare(a->arms, b->arms);
}
struct arms_id arms_id_clone(struct arms_id x) {
    return x;
}
bool arms_id_equal(struct arms_id a, struct arms_id b) {
    return a.value == b.value;
}
int arms_id_compare(struct arms_id a, struct arms_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct arms_row arms_row_clone(const struct arms_row *x) {
    return *x;
}
bool arms_row_equal(const struct arms_row *a, const struct arms_row *b) {
    return a->region == b->region;
}
int arms_row_compare(const struct arms_row *a, const struct arms_row *b) {
    return (a->region > b->region) - (a->region < b->region);
}
struct surface_args_id surface_args_id_clone(struct surface_args_id x) {
    return x;
}
bool surface_args_id_equal(struct surface_args_id a, struct surface_args_id b) {
    return a.value == b.value;
}
int surface_args_id_compare(struct surface_args_id a, struct surface_args_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct surface_args_range surface_args_range_clone(struct surface_args_range x) {
    return x;
}
bool surface_args_range_equal(struct surface_args_range a, struct surface_args_range b) {
    return a.start == b.start && a.len == b.len;
}
int surface_args_range_compare(struct surface_args_range a, struct surface_args_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct surface_args_row surface_args_row_clone(const struct surface_args_row *x) {
    return *x;
}
bool surface_args_row_equal(const struct surface_args_row *a, const struct surface_args_row *b) {
    return str_id_equal(a->name, b->name) && plan_code_equal(a->expr, b->expr);
}
int surface_args_row_compare(const struct surface_args_row *a, const struct surface_args_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : plan_code_compare(a->expr, b->expr);
}
struct surfaces_id surfaces_id_clone(struct surfaces_id x) {
    return x;
}
bool surfaces_id_equal(struct surfaces_id a, struct surfaces_id b) {
    return a.value == b.value;
}
int surfaces_id_compare(struct surfaces_id a, struct surfaces_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct surfaces_row surfaces_row_clone(const struct surfaces_row *x) {
    return *x;
}
bool surfaces_row_equal(const struct surfaces_row *a, const struct surfaces_row *b) {
    return a->mode == b->mode && str_id_equal(a->name, b->name) && surface_args_range_equal(a->args, b->args);
}
int surfaces_row_compare(const struct surfaces_row *a, const struct surfaces_row *b) {
    int order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = str_id_compare(a->name, b->name);
    return order ? order : surface_args_range_compare(a->args, b->args);
}
struct nodes_id nodes_id_clone(struct nodes_id x) {
    return x;
}
bool nodes_id_equal(struct nodes_id a, struct nodes_id b) {
    return a.value == b.value;
}
int nodes_id_compare(struct nodes_id a, struct nodes_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct bindings_range bindings_range_clone(struct bindings_range x) {
    return x;
}
bool bindings_range_equal(struct bindings_range a, struct bindings_range b) {
    return a.start == b.start && a.len == b.len;
}
int bindings_range_compare(struct bindings_range a, struct bindings_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct handlers_range handlers_range_clone(struct handlers_range x) {
    return x;
}
bool handlers_range_equal(struct handlers_range a, struct handlers_range b) {
    return a.start == b.start && a.len == b.len;
}
int handlers_range_compare(struct handlers_range a, struct handlers_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct nodes_row nodes_row_clone(const struct nodes_row *x) {
    return *x;
}
bool nodes_row_equal(const struct nodes_row *a, const struct nodes_row *b) {
    return a->node_type == b->node_type && u32_option_equal(a->parent, b->parent) && u32_option_equal(a->arm, b->arm) && a->order == b->order && bindings_range_equal(a->bindings, b->bindings) && handlers_range_equal(a->handlers, b->handlers) && u32_option_equal(a->surface, b->surface);
}
int nodes_row_compare(const struct nodes_row *a, const struct nodes_row *b) {
    int order = (a->node_type > b->node_type) - (a->node_type < b->node_type);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = u32_option_compare(a->arm, b->arm);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = bindings_range_compare(a->bindings, b->bindings);
    if (!order) order = handlers_range_compare(a->handlers, b->handlers);
    return order ? order : u32_option_compare(a->surface, b->surface);
}
struct activity_slots_row activity_slots_row_clone(const struct activity_slots_row *x) {
    return *x;
}
bool activity_slots_row_equal(const struct activity_slots_row *a, const struct activity_slots_row *b) {
    return str_id_equal(a->name, b->name) && a->root == b->root;
}
int activity_slots_row_compare(const struct activity_slots_row *a, const struct activity_slots_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : (a->root > b->root) - (a->root < b->root);
}
struct bindings_id bindings_id_clone(struct bindings_id x) {
    return x;
}
bool bindings_id_equal(struct bindings_id a, struct bindings_id b) {
    return a.value == b.value;
}
int bindings_id_compare(struct bindings_id a, struct bindings_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct bindings_row bindings_row_clone(struct bindings_row x) {
    return x;
}
bool bindings_row_equal(struct bindings_row a, struct bindings_row b) {
    return a.kind == b.kind && a.id == b.id && plan_code_equal(a.expr, b.expr) && a.written == b.written;
}
int bindings_row_compare(struct bindings_row a, struct bindings_row b) {
    int order = (a.kind > b.kind) - (a.kind < b.kind);
    if (!order) order = (a.id > b.id) - (a.id < b.id);
    if (!order) order = plan_code_compare(a.expr, b.expr);
    return order ? order : (a.written > b.written) - (a.written < b.written);
}
struct looks_row looks_row_clone(const struct looks_row *x) {
    return *x;
}
bool looks_row_equal(const struct looks_row *a, const struct looks_row *b) {
    return a->node == b->node && a->state == b->state && bindings_range_equal(a->bindings, b->bindings);
}
int looks_row_compare(const struct looks_row *a, const struct looks_row *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->state > b->state) - (a->state < b->state);
    return order ? order : bindings_range_compare(a->bindings, b->bindings);
}
struct handlers_id handlers_id_clone(struct handlers_id x) {
    return x;
}
bool handlers_id_equal(struct handlers_id a, struct handlers_id b) {
    return a.value == b.value;
}
int handlers_id_compare(struct handlers_id a, struct handlers_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct handlers_row handlers_row_clone(const struct handlers_row *x) {
    return *x;
}
bool handlers_row_equal(const struct handlers_row *a, const struct handlers_row *b) {
    return a->event == b->event && a->action == b->action && args_range_equal(a->args, b->args);
}
int handlers_row_compare(const struct handlers_row *a, const struct handlers_row *b) {
    int order = (a->event > b->event) - (a->event < b->event);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    return order ? order : args_range_compare(a->args, b->args);
}
struct routes_id routes_id_clone(struct routes_id x) {
    return x;
}
bool routes_id_equal(struct routes_id a, struct routes_id b) {
    return a.value == b.value;
}
int routes_id_compare(struct routes_id a, struct routes_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct routes_row routes_row_clone(const struct routes_row *x) {
    return *x;
}
bool routes_row_equal(const struct routes_row *a, const struct routes_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->pattern, b->pattern) && u32_option_equal(a->parent, b->parent) && a->tab == b->tab && a->notfound == b->notfound && a->render == b->render && a->activate == b->activate && a->paint == b->paint && str_id_equal(a->pages, b->pages) && bytes_equal(a->pages_args, b->pages_args) && a->presentation == b->presentation && str_id_equal(a->detents, b->detents);
}
int routes_row_compare(const struct routes_row *a, const struct routes_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = str_id_compare(a->pattern, b->pattern);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = (a->tab > b->tab) - (a->tab < b->tab);
    if (!order) order = (a->notfound > b->notfound) - (a->notfound < b->notfound);
    if (!order) order = (a->render > b->render) - (a->render < b->render);
    if (!order) order = (a->activate > b->activate) - (a->activate < b->activate);
    if (!order) order = (a->paint > b->paint) - (a->paint < b->paint);
    if (!order) order = str_id_compare(a->pages, b->pages);
    if (!order) order = bytes_compare(a->pages_args, b->pages_args);
    if (!order) order = (a->presentation > b->presentation) - (a->presentation < b->presentation);
    return order ? order : str_id_compare(a->detents, b->detents);
}
struct keyframes_id keyframes_id_clone(struct keyframes_id x) {
    return x;
}
bool keyframes_id_equal(struct keyframes_id a, struct keyframes_id b) {
    return a.value == b.value;
}
int keyframes_id_compare(struct keyframes_id a, struct keyframes_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct keyframes_row keyframes_row_clone(const struct keyframes_row *x) {
    return *x;
}
bool keyframes_row_equal(const struct keyframes_row *a, const struct keyframes_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->css, b->css);
}
int keyframes_row_compare(const struct keyframes_row *a, const struct keyframes_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : str_id_compare(a->css, b->css);
}
struct sounds_row sounds_row_clone(const struct sounds_row *x) {
    return *x;
}
bool sounds_row_equal(const struct sounds_row *a, const struct sounds_row *b) {
    return str_id_equal(a->src, b->src) && a->frames == b->frames && a->rate == b->rate && a->channels == b->channels && str_id_equal(a->digest, b->digest);
}
int sounds_row_compare(const struct sounds_row *a, const struct sounds_row *b) {
    int order = str_id_compare(a->src, b->src);
    if (!order) order = (a->frames > b->frames) - (a->frames < b->frames);
    if (!order) order = (a->rate > b->rate) - (a->rate < b->rate);
    if (!order) order = (a->channels > b->channels) - (a->channels < b->channels);
    return order ? order : str_id_compare(a->digest, b->digest);
}
struct profiles_id profiles_id_clone(struct profiles_id x) {
    return x;
}
bool profiles_id_equal(struct profiles_id a, struct profiles_id b) {
    return a.value == b.value;
}
int profiles_id_compare(struct profiles_id a, struct profiles_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct profiles_row profiles_row_clone(const struct profiles_row *x) {
    return *x;
}
bool profiles_row_equal(const struct profiles_row *a, const struct profiles_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->src, b->src) && str_id_equal(a->intent, b->intent);
}
int profiles_row_compare(const struct profiles_row *a, const struct profiles_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = str_id_compare(a->src, b->src);
    return order ? order : str_id_compare(a->intent, b->intent);
}
struct theme_id theme_id_clone(struct theme_id x) {
    return x;
}
bool theme_id_equal(struct theme_id a, struct theme_id b) {
    return a.value == b.value;
}
int theme_id_compare(struct theme_id a, struct theme_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct theme_slices_range theme_slices_range_clone(struct theme_slices_range x) {
    return x;
}
bool theme_slices_range_equal(struct theme_slices_range a, struct theme_slices_range b) {
    return a.start == b.start && a.len == b.len;
}
int theme_slices_range_compare(struct theme_slices_range a, struct theme_slices_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct theme_row theme_row_clone(const struct theme_row *x) {
    return *x;
}
bool theme_row_equal(const struct theme_row *a, const struct theme_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->role, b->role) && str_id_equal(a->value, b->value) && a->kind == b->kind && theme_slices_range_equal(a->slices, b->slices);
}
int theme_row_compare(const struct theme_row *a, const struct theme_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = str_id_compare(a->role, b->role);
    if (!order) order = str_id_compare(a->value, b->value);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : theme_slices_range_compare(a->slices, b->slices);
}
struct theme_slices_row theme_slices_row_clone(const struct theme_slices_row *x) {
    return *x;
}
bool theme_slices_row_equal(const struct theme_slices_row *a, const struct theme_slices_row *b) {
    return str_id_equal(a->value, b->value);
}
int theme_slices_row_compare(const struct theme_slices_row *a, const struct theme_slices_row *b) {
    return str_id_compare(a->value, b->value);
}
struct axes_row axes_row_clone(const struct axes_row *x) {
    return *x;
}
bool axes_row_equal(const struct axes_row *a, const struct axes_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->values, b->values);
}
int axes_row_compare(const struct axes_row *a, const struct axes_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : str_id_compare(a->values, b->values);
}
struct icon_path_id icon_path_id_clone(struct icon_path_id x) {
    return x;
}
bool icon_path_id_equal(struct icon_path_id a, struct icon_path_id b) {
    return a.value == b.value;
}
int icon_path_id_compare(struct icon_path_id a, struct icon_path_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct icons_row icons_row_clone(const struct icons_row *x) {
    return *x;
}
bool icons_row_equal(const struct icons_row *a, const struct icons_row *b) {
    return str_id_equal(a->name, b->name) && str_id_equal(a->sf, b->sf) && str_id_equal(a->view_box, b->view_box) && icon_path_id_equal(a->path, b->path) && str_id_equal(a->svg, b->svg);
}
int icons_row_compare(const struct icons_row *a, const struct icons_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = str_id_compare(a->sf, b->sf);
    if (!order) order = str_id_compare(a->view_box, b->view_box);
    if (!order) order = icon_path_id_compare(a->path, b->path);
    return order ? order : str_id_compare(a->svg, b->svg);
}
struct hatches_row hatches_row_clone(const struct hatches_row *x) {
    return *x;
}
bool hatches_row_equal(const struct hatches_row *a, const struct hatches_row *b) {
    return str_id_equal(a->word, b->word) && a->platforms == b->platforms;
}
int hatches_row_compare(const struct hatches_row *a, const struct hatches_row *b) {
    int order = str_id_compare(a->word, b->word);
    return order ? order : (a->platforms > b->platforms) - (a->platforms < b->platforms);
}
struct views_row views_row_clone(const struct views_row *x) {
    return *x;
}
bool views_row_equal(const struct views_row *a, const struct views_row *b) {
    return str_id_equal(a->tag, b->tag) && str_id_equal(a->extension, b->extension) && str_id_equal(a->package, b->package) && a->displayed == b->displayed && str_id_equal(a->binds, b->binds) && str_id_equal(a->agent, b->agent);
}
int views_row_compare(const struct views_row *a, const struct views_row *b) {
    int order = str_id_compare(a->tag, b->tag);
    if (!order) order = str_id_compare(a->extension, b->extension);
    if (!order) order = str_id_compare(a->package, b->package);
    if (!order) order = (a->displayed > b->displayed) - (a->displayed < b->displayed);
    if (!order) order = str_id_compare(a->binds, b->binds);
    return order ? order : str_id_compare(a->agent, b->agent);
}
struct texts_range texts_range_clone(struct texts_range x) {
    return x;
}
bool texts_range_equal(struct texts_range a, struct texts_range b) {
    return a.start == b.start && a.len == b.len;
}
int texts_range_compare(struct texts_range a, struct texts_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct texts_row texts_row_clone(const struct texts_row *x) {
    return *x;
}
bool texts_row_equal(const struct texts_row *a, const struct texts_row *b) {
    return str_id_equal(a->key, b->key) && str_id_equal(a->text, b->text);
}
int texts_row_compare(const struct texts_row *a, const struct texts_row *b) {
    int order = str_id_compare(a->key, b->key);
    return order ? order : str_id_compare(a->text, b->text);
}
struct locales_id locales_id_clone(struct locales_id x) {
    return x;
}
bool locales_id_equal(struct locales_id a, struct locales_id b) {
    return a.value == b.value;
}
int locales_id_compare(struct locales_id a, struct locales_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct locales_row locales_row_clone(const struct locales_row *x) {
    return *x;
}
bool locales_row_equal(const struct locales_row *a, const struct locales_row *b) {
    return str_id_equal(a->name, b->name) && a->rtl == b->rtl && str_id_equal(a->format, b->format) && texts_range_equal(a->texts, b->texts);
}
int locales_row_compare(const struct locales_row *a, const struct locales_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->rtl > b->rtl) - (a->rtl < b->rtl);
    if (!order) order = str_id_compare(a->format, b->format);
    return order ? order : texts_range_compare(a->texts, b->texts);
}
struct query_params_row query_params_row_clone(const struct query_params_row *x) {
    return *x;
}
bool query_params_row_equal(const struct query_params_row *a, const struct query_params_row *b) {
    return str_id_equal(a->name, b->name);
}
int query_params_row_compare(const struct query_params_row *a, const struct query_params_row *b) {
    return str_id_compare(a->name, b->name);
}
struct list_maxima_row list_maxima_row_clone(const struct list_maxima_row *x) {
    return *x;
}
bool list_maxima_row_equal(const struct list_maxima_row *a, const struct list_maxima_row *b) {
    return a->maximum == b->maximum;
}
int list_maxima_row_compare(const struct list_maxima_row *a, const struct list_maxima_row *b) {
    return (a->maximum > b->maximum) - (a->maximum < b->maximum);
}
struct component_defs_id component_defs_id_clone(struct component_defs_id x) {
    return x;
}
bool component_defs_id_equal(struct component_defs_id a, struct component_defs_id b) {
    return a.value == b.value;
}
int component_defs_id_compare(struct component_defs_id a, struct component_defs_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct component_defs_row component_defs_row_clone(const struct component_defs_row *x) {
    return *x;
}
bool component_defs_row_equal(const struct component_defs_row *a, const struct component_defs_row *b) {
    return str_id_equal(a->name, b->name) && a->arm == b->arm && derives_range_equal(a->props, b->props);
}
int component_defs_row_compare(const struct component_defs_row *a, const struct component_defs_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->arm > b->arm) - (a->arm < b->arm);
    return order ? order : derives_range_compare(a->props, b->props);
}
struct component_uses_id component_uses_id_clone(struct component_uses_id x) {
    return x;
}
bool component_uses_id_equal(struct component_uses_id a, struct component_uses_id b) {
    return a.value == b.value;
}
int component_uses_id_compare(struct component_uses_id a, struct component_uses_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct component_uses_row component_uses_row_clone(const struct component_uses_row *x) {
    return *x;
}
bool component_uses_row_equal(const struct component_uses_row *a, const struct component_uses_row *b) {
    return a->def == b->def && u32_option_equal(a->parent, b->parent) && u32_option_equal(a->arm, b->arm) && a->order == b->order && args_range_equal(a->args, b->args);
}
int component_uses_row_compare(const struct component_uses_row *a, const struct component_uses_row *b) {
    int order = (a->def > b->def) - (a->def < b->def);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = u32_option_compare(a->arm, b->arm);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    return order ? order : args_range_compare(a->args, b->args);
}
struct route_params_id route_params_id_clone(struct route_params_id x) {
    return x;
}
bool route_params_id_equal(struct route_params_id a, struct route_params_id b) {
    return a.value == b.value;
}
int route_params_id_compare(struct route_params_id a, struct route_params_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct route_params_row route_params_row_clone(const struct route_params_row *x) {
    return *x;
}
bool route_params_row_equal(const struct route_params_row *a, const struct route_params_row *b) {
    return a->route == b->route && str_id_equal(a->name, b->name) && a->is_query == b->is_query && a->kind == b->kind && a->identity == b->identity && a->required == b->required && str_id_equal(a->default_value, b->default_value) && str_id_equal(a->enum_values, b->enum_values);
}
int route_params_row_compare(const struct route_params_row *a, const struct route_params_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = str_id_compare(a->name, b->name);
    if (!order) order = (a->is_query > b->is_query) - (a->is_query < b->is_query);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->identity > b->identity) - (a->identity < b->identity);
    if (!order) order = (a->required > b->required) - (a->required < b->required);
    if (!order) order = str_id_compare(a->default_value, b->default_value);
    return order ? order : str_id_compare(a->enum_values, b->enum_values);
}
struct redirects_id redirects_id_clone(struct redirects_id x) {
    return x;
}
bool redirects_id_equal(struct redirects_id a, struct redirects_id b) {
    return a.value == b.value;
}
int redirects_id_compare(struct redirects_id a, struct redirects_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct redirects_row redirects_row_clone(const struct redirects_row *x) {
    return *x;
}
bool redirects_row_equal(const struct redirects_row *a, const struct redirects_row *b) {
    return str_id_equal(a->from_pattern, b->from_pattern) && a->to_route == b->to_route && str_id_equal(a->param_map, b->param_map) && a->status == b->status;
}
int redirects_row_compare(const struct redirects_row *a, const struct redirects_row *b) {
    int order = str_id_compare(a->from_pattern, b->from_pattern);
    if (!order) order = (a->to_route > b->to_route) - (a->to_route < b->to_route);
    if (!order) order = str_id_compare(a->param_map, b->param_map);
    return order ? order : (a->status > b->status) - (a->status < b->status);
}
struct route_guards_id route_guards_id_clone(struct route_guards_id x) {
    return x;
}
bool route_guards_id_equal(struct route_guards_id a, struct route_guards_id b) {
    return a.value == b.value;
}
int route_guards_id_compare(struct route_guards_id a, struct route_guards_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct route_guards_row route_guards_row_clone(const struct route_guards_row *x) {
    return *x;
}
bool route_guards_row_equal(const struct route_guards_row *a, const struct route_guards_row *b) {
    return a->route == b->route && plan_code_equal(a->predicate, b->predicate) && a->redirect_to == b->redirect_to && str_id_equal(a->slot_name, b->slot_name) && str_id_equal(a->resources, b->resources) && str_id_equal(a->pending_component, b->pending_component) && u32_option_equal(a->hold_slot, b->hold_slot);
}
int route_guards_row_compare(const struct route_guards_row *a, const struct route_guards_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = plan_code_compare(a->predicate, b->predicate);
    if (!order) order = (a->redirect_to > b->redirect_to) - (a->redirect_to < b->redirect_to);
    if (!order) order = str_id_compare(a->slot_name, b->slot_name);
    if (!order) order = str_id_compare(a->resources, b->resources);
    if (!order) order = str_id_compare(a->pending_component, b->pending_component);
    return order ? order : u32_option_compare(a->hold_slot, b->hold_slot);
}
struct route_splits_id route_splits_id_clone(struct route_splits_id x) {
    return x;
}
bool route_splits_id_equal(struct route_splits_id a, struct route_splits_id b) {
    return a.value == b.value;
}
int route_splits_id_compare(struct route_splits_id a, struct route_splits_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct route_splits_row route_splits_row_clone(const struct route_splits_row *x) {
    return *x;
}
bool route_splits_row_equal(const struct route_splits_row *a, const struct route_splits_row *b) {
    return a->route == b->route && a->width == b->width && a->min_width == b->min_width && a->min_pane == b->min_pane && a->max_pane == b->max_pane;
}
int route_splits_row_compare(const struct route_splits_row *a, const struct route_splits_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->min_width > b->min_width) - (a->min_width < b->min_width);
    if (!order) order = (a->min_pane > b->min_pane) - (a->min_pane < b->min_pane);
    return order ? order : (a->max_pane > b->max_pane) - (a->max_pane < b->max_pane);
}
struct route_windows_id route_windows_id_clone(struct route_windows_id x) {
    return x;
}
bool route_windows_id_equal(struct route_windows_id a, struct route_windows_id b) {
    return a.value == b.value;
}
int route_windows_id_compare(struct route_windows_id a, struct route_windows_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct route_windows_row route_windows_row_clone(const struct route_windows_row *x) {
    return *x;
}
bool route_windows_row_equal(const struct route_windows_row *a, const struct route_windows_row *b) {
    return a->route == b->route && a->policy == b->policy;
}
int route_windows_row_compare(const struct route_windows_row *a, const struct route_windows_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    return order ? order : (a->policy > b->policy) - (a->policy < b->policy);
}
struct component_def_frames_id component_def_frames_id_clone(struct component_def_frames_id x) {
    return x;
}
bool component_def_frames_id_equal(struct component_def_frames_id a, struct component_def_frames_id b) {
    return a.value == b.value;
}
int component_def_frames_id_compare(struct component_def_frames_id a, struct component_def_frames_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct component_def_frames_row component_def_frames_row_clone(const struct component_def_frames_row *x) {
    return *x;
}
bool component_def_frames_row_equal(const struct component_def_frames_row *a, const struct component_def_frames_row *b) {
    return a->def == b->def && slots_range_equal(a->slots, b->slots) && actions_range_equal(a->action_props, b->action_props);
}
int component_def_frames_row_compare(const struct component_def_frames_row *a, const struct component_def_frames_row *b) {
    int order = (a->def > b->def) - (a->def < b->def);
    if (!order) order = slots_range_compare(a->slots, b->slots);
    return order ? order : actions_range_compare(a->action_props, b->action_props);
}
struct component_use_actions_id component_use_actions_id_clone(struct component_use_actions_id x) {
    return x;
}
bool component_use_actions_id_equal(struct component_use_actions_id a, struct component_use_actions_id b) {
    return a.value == b.value;
}
int component_use_actions_id_compare(struct component_use_actions_id a, struct component_use_actions_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct component_use_actions_range component_use_actions_range_clone(struct component_use_actions_range x) {
    return x;
}
bool component_use_actions_range_equal(struct component_use_actions_range a, struct component_use_actions_range b) {
    return a.start == b.start && a.len == b.len;
}
int component_use_actions_range_compare(struct component_use_actions_range a, struct component_use_actions_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.len > b.len) - (a.len < b.len);
}
struct component_use_actions_row component_use_actions_row_clone(const struct component_use_actions_row *x) {
    return *x;
}
bool component_use_actions_row_equal(const struct component_use_actions_row *a, const struct component_use_actions_row *b) {
    return a->target == b->target && args_range_equal(a->curried, b->curried);
}
int component_use_actions_row_compare(const struct component_use_actions_row *a, const struct component_use_actions_row *b) {
    int order = (a->target > b->target) - (a->target < b->target);
    return order ? order : args_range_compare(a->curried, b->curried);
}
struct component_use_frames_id component_use_frames_id_clone(struct component_use_frames_id x) {
    return x;
}
bool component_use_frames_id_equal(struct component_use_frames_id a, struct component_use_frames_id b) {
    return a.value == b.value;
}
int component_use_frames_id_compare(struct component_use_frames_id a, struct component_use_frames_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct component_use_frames_row component_use_frames_row_clone(const struct component_use_frames_row *x) {
    return *x;
}
bool component_use_frames_row_equal(const struct component_use_frames_row *a, const struct component_use_frames_row *b) {
    return a->use_id == b->use_id && component_use_actions_range_equal(a->action_args, b->action_args) && u32_option_equal(a->slot_arm, b->slot_arm);
}
int component_use_frames_row_compare(const struct component_use_frames_row *a, const struct component_use_frames_row *b) {
    int order = (a->use_id > b->use_id) - (a->use_id < b->use_id);
    if (!order) order = component_use_actions_range_compare(a->action_args, b->action_args);
    return order ? order : u32_option_compare(a->slot_arm, b->slot_arm);
}
struct component_slots_id component_slots_id_clone(struct component_slots_id x) {
    return x;
}
bool component_slots_id_equal(struct component_slots_id a, struct component_slots_id b) {
    return a.value == b.value;
}
int component_slots_id_compare(struct component_slots_id a, struct component_slots_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct component_slots_row component_slots_row_clone(const struct component_slots_row *x) {
    return *x;
}
bool component_slots_row_equal(const struct component_slots_row *a, const struct component_slots_row *b) {
    return a->def == b->def && u32_option_equal(a->parent, b->parent) && u32_option_equal(a->arm, b->arm) && a->order == b->order;
}
int component_slots_row_compare(const struct component_slots_row *a, const struct component_slots_row *b) {
    int order = (a->def > b->def) - (a->def < b->def);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = u32_option_compare(a->arm, b->arm);
    return order ? order : (a->order > b->order) - (a->order < b->order);
}
struct route_inspectors_row route_inspectors_row_clone(const struct route_inspectors_row *x) {
    return *x;
}
bool route_inspectors_row_equal(const struct route_inspectors_row *a, const struct route_inspectors_row *b) {
    return a->route == b->route;
}
int route_inspectors_row_compare(const struct route_inspectors_row *a, const struct route_inspectors_row *b) {
    return (a->route > b->route) - (a->route < b->route);
}
struct resource_pages_row resource_pages_row_clone(const struct resource_pages_row *x) {
    return *x;
}
bool resource_pages_row_equal(const struct resource_pages_row *a, const struct resource_pages_row *b) {
    return a->resource == b->resource && a->cursor_ty == b->cursor_ty && plan_code_equal(a->query_key_expr, b->query_key_expr) && plan_code_equal(a->next_expr, b->next_expr) && a->max_pages == b->max_pages;
}
int resource_pages_row_compare(const struct resource_pages_row *a, const struct resource_pages_row *b) {
    int order = (a->resource > b->resource) - (a->resource < b->resource);
    if (!order) order = (a->cursor_ty > b->cursor_ty) - (a->cursor_ty < b->cursor_ty);
    if (!order) order = plan_code_compare(a->query_key_expr, b->query_key_expr);
    if (!order) order = plan_code_compare(a->next_expr, b->next_expr);
    return order ? order : (a->max_pages > b->max_pages) - (a->max_pages < b->max_pages);
}
struct mutation_failures_row mutation_failures_row_clone(const struct mutation_failures_row *x) {
    return *x;
}
bool mutation_failures_row_equal(const struct mutation_failures_row *a, const struct mutation_failures_row *b) {
    return a->mutation == b->mutation && a->action == b->action;
}
int mutation_failures_row_compare(const struct mutation_failures_row *a, const struct mutation_failures_row *b) {
    int order = (a->mutation > b->mutation) - (a->mutation < b->mutation);
    return order ? order : (a->action > b->action) - (a->action < b->action);
}
struct timer_delays_row timer_delays_row_clone(const struct timer_delays_row *x) {
    return *x;
}
bool timer_delays_row_equal(const struct timer_delays_row *a, const struct timer_delays_row *b) {
    return a->timer == b->timer && plan_code_equal(a->delay, b->delay);
}
int timer_delays_row_compare(const struct timer_delays_row *a, const struct timer_delays_row *b) {
    int order = (a->timer > b->timer) - (a->timer < b->timer);
    return order ? order : plan_code_compare(a->delay, b->delay);
}
struct route_sheet_sizes_row route_sheet_sizes_row_clone(const struct route_sheet_sizes_row *x) {
    return *x;
}
bool route_sheet_sizes_row_equal(const struct route_sheet_sizes_row *a, const struct route_sheet_sizes_row *b) {
    return a->route == b->route && a->form == b->form;
}
int route_sheet_sizes_row_compare(const struct route_sheet_sizes_row *a, const struct route_sheet_sizes_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    return order ? order : (a->form > b->form) - (a->form < b->form);
}
struct route_sheet_options_row route_sheet_options_row_clone(const struct route_sheet_options_row *x) {
    return *x;
}
bool route_sheet_options_row_equal(const struct route_sheet_options_row *a, const struct route_sheet_options_row *b) {
    return a->route == b->route && str_id_equal(a->undimmed, b->undimmed) && a->edge_attached == b->edge_attached && a->scroll_expands == b->scroll_expands && a->width_follows == b->width_follows;
}
int route_sheet_options_row_compare(const struct route_sheet_options_row *a, const struct route_sheet_options_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = str_id_compare(a->undimmed, b->undimmed);
    if (!order) order = (a->edge_attached > b->edge_attached) - (a->edge_attached < b->edge_attached);
    if (!order) order = (a->scroll_expands > b->scroll_expands) - (a->scroll_expands < b->scroll_expands);
    return order ? order : (a->width_follows > b->width_follows) - (a->width_follows < b->width_follows);
}
struct refusals_row refusals_row_clone(const struct refusals_row *x) {
    return *x;
}
bool refusals_row_equal(const struct refusals_row *a, const struct refusals_row *b) {
    return a->source == b->source && str_id_equal(a->field, b->field);
}
int refusals_row_compare(const struct refusals_row *a, const struct refusals_row *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    return order ? order : str_id_compare(a->field, b->field);
}
struct component_def_timers_row component_def_timers_row_clone(const struct component_def_timers_row *x) {
    return *x;
}
bool component_def_timers_row_equal(const struct component_def_timers_row *a, const struct component_def_timers_row *b) {
    return a->def == b->def && timers_range_equal(a->timers, b->timers);
}
int component_def_timers_row_compare(const struct component_def_timers_row *a, const struct component_def_timers_row *b) {
    int order = (a->def > b->def) - (a->def < b->def);
    return order ? order : timers_range_compare(a->timers, b->timers);
}
struct field_defaults_row field_defaults_row_clone(const struct field_defaults_row *x) {
    return *x;
}
bool field_defaults_row_equal(const struct field_defaults_row *a, const struct field_defaults_row *b) {
    return a->field == b->field && a->kind == b->kind && str_id_equal(a->literal, b->literal);
}
int field_defaults_row_compare(const struct field_defaults_row *a, const struct field_defaults_row *b) {
    int order = (a->field > b->field) - (a->field < b->field);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : str_id_compare(a->literal, b->literal);
}
struct visit_inputs_row visit_inputs_row_clone(const struct visit_inputs_row *x) {
    return *x;
}
bool visit_inputs_row_equal(const struct visit_inputs_row *a, const struct visit_inputs_row *b) {
    return a->resource == b->resource && a->slot == b->slot && a->initial_only == b->initial_only;
}
int visit_inputs_row_compare(const struct visit_inputs_row *a, const struct visit_inputs_row *b) {
    int order = (a->resource > b->resource) - (a->resource < b->resource);
    if (!order) order = (a->slot > b->slot) - (a->slot < b->slot);
    return order ? order : (a->initial_only > b->initial_only) - (a->initial_only < b->initial_only);
}
struct page_targets_row page_targets_row_clone(const struct page_targets_row *x) {
    return *x;
}
bool page_targets_row_equal(const struct page_targets_row *a, const struct page_targets_row *b) {
    return str_id_equal(a->platform, b->platform);
}
int page_targets_row_compare(const struct page_targets_row *a, const struct page_targets_row *b) {
    return str_id_compare(a->platform, b->platform);
}
struct functions_id functions_id_clone(struct functions_id x) {
    return x;
}
bool functions_id_equal(struct functions_id a, struct functions_id b) {
    return a.value == b.value;
}
int functions_id_compare(struct functions_id a, struct functions_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct functions_row functions_row_clone(const struct functions_row *x) {
    return *x;
}
bool functions_row_equal(const struct functions_row *a, const struct functions_row *b) {
    return a->arity == b->arity && plan_code_equal(a->body, b->body);
}
int functions_row_compare(const struct functions_row *a, const struct functions_row *b) {
    int order = (a->arity > b->arity) - (a->arity < b->arity);
    return order ? order : plan_code_compare(a->body, b->body);
}
struct route_form_widths_row route_form_widths_row_clone(const struct route_form_widths_row *x) {
    return *x;
}
bool route_form_widths_row_equal(const struct route_form_widths_row *a, const struct route_form_widths_row *b) {
    return a->route == b->route && a->width == b->width;
}
int route_form_widths_row_compare(const struct route_form_widths_row *a, const struct route_form_widths_row *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    return order ? order : (a->width > b->width) - (a->width < b->width);
}
struct lives_row lives_row_clone(const struct lives_row *x) {
    return *x;
}
bool lives_row_equal(const struct lives_row *a, const struct lives_row *b) {
    return a->source == b->source;
}
int lives_row_compare(const struct lives_row *a, const struct lives_row *b) {
    return (a->source > b->source) - (a->source < b->source);
}
struct time_zones_row time_zones_row_clone(const struct time_zones_row *x) {
    return *x;
}
bool time_zones_row_equal(const struct time_zones_row *a, const struct time_zones_row *b) {
    return str_id_equal(a->name, b->name) && bytes_equal(a->rules, b->rules);
}
int time_zones_row_compare(const struct time_zones_row *a, const struct time_zones_row *b) {
    int order = str_id_compare(a->name, b->name);
    return order ? order : bytes_compare(a->rules, b->rules);
}
struct timeouts_row timeouts_row_clone(const struct timeouts_row *x) {
    return *x;
}
bool timeouts_row_equal(const struct timeouts_row *a, const struct timeouts_row *b) {
    return a->source == b->source && a->ms == b->ms;
}
int timeouts_row_compare(const struct timeouts_row *a, const struct timeouts_row *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    return order ? order : (a->ms > b->ms) - (a->ms < b->ms);
}
struct scalar_counts_row scalar_counts_row_clone(const struct scalar_counts_row *x) {
    return *x;
}
bool scalar_counts_row_equal(const struct scalar_counts_row *a, const struct scalar_counts_row *b) {
    (void)a;
    (void)b;
    return true;
}
int scalar_counts_row_compare(const struct scalar_counts_row *a, const struct scalar_counts_row *b) {
    (void)a;
    (void)b;
    return 0;
}
struct date_styles_row date_styles_row_clone(const struct date_styles_row *x) {
    return *x;
}
bool date_styles_row_equal(const struct date_styles_row *a, const struct date_styles_row *b) {
    return a->mask == b->mask;
}
int date_styles_row_compare(const struct date_styles_row *a, const struct date_styles_row *b) {
    return (a->mask > b->mask) - (a->mask < b->mask);
}
struct send_keys_row send_keys_row_clone(const struct send_keys_row *x) {
    return *x;
}
bool send_keys_row_equal(const struct send_keys_row *a, const struct send_keys_row *b) {
    return a->mutation == b->mutation && a->ty == b->ty;
}
int send_keys_row_compare(const struct send_keys_row *a, const struct send_keys_row *b) {
    int order = (a->mutation > b->mutation) - (a->mutation < b->mutation);
    return order ? order : (a->ty > b->ty) - (a->ty < b->ty);
}
struct route_results_row route_results_row_clone(const struct route_results_row *x) {
    return *x;
}
bool route_results_row_equal(const struct route_results_row *a, const struct route_results_row *b) {
    return a->action == b->action && u32_option_equal(a->receiver, b->receiver) && args_range_equal(a->args, b->args);
}
int route_results_row_compare(const struct route_results_row *a, const struct route_results_row *b) {
    int order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = u32_option_compare(a->receiver, b->receiver);
    return order ? order : args_range_compare(a->args, b->args);
}
struct dials_row dials_row_clone(const struct dials_row *x) {
    return *x;
}
bool dials_row_equal(const struct dials_row *a, const struct dials_row *b) {
    return str_id_equal(a->name, b->name) && a->value == b->value && a->initial == b->initial;
}
int dials_row_compare(const struct dials_row *a, const struct dials_row *b) {
    int order = str_id_compare(a->name, b->name);
    if (!order) order = (a->value > b->value) - (a->value < b->value);
    return order ? order : (a->initial > b->initial) - (a->initial < b->initial);
}
struct types_row_list types_row_list_clone(struct types_row_list x) {
    struct types_row_list copy = COPY(x);
    return copy;
}
bool types_row_list_equal(struct types_row_list a, struct types_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(types_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int types_row_list_compare(struct types_row_list a, struct types_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = types_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fields_row_list fields_row_list_clone(struct fields_row_list x) {
    struct fields_row_list copy = COPY(x);
    return copy;
}
bool fields_row_list_equal(struct fields_row_list a, struct fields_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fields_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fields_row_list_compare(struct fields_row_list a, struct fields_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fields_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct faces_row_list faces_row_list_clone(struct faces_row_list x) {
    struct faces_row_list copy = COPY(x);
    return copy;
}
bool faces_row_list_equal(struct faces_row_list a, struct faces_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(faces_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int faces_row_list_compare(struct faces_row_list a, struct faces_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = faces_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct families_row_list families_row_list_clone(struct families_row_list x) {
    struct families_row_list copy = COPY(x);
    return copy;
}
bool families_row_list_equal(struct families_row_list a, struct families_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(families_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int families_row_list_compare(struct families_row_list a, struct families_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = families_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stacks_row_list stacks_row_list_clone(struct stacks_row_list x) {
    struct stacks_row_list copy = COPY(x);
    return copy;
}
bool stacks_row_list_equal(struct stacks_row_list a, struct stacks_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stacks_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stacks_row_list_compare(struct stacks_row_list a, struct stacks_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stacks_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stack_members_row_list stack_members_row_list_clone(struct stack_members_row_list x) {
    struct stack_members_row_list copy = COPY(x);
    return copy;
}
bool stack_members_row_list_equal(struct stack_members_row_list a, struct stack_members_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stack_members_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stack_members_row_list_compare(struct stack_members_row_list a, struct stack_members_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stack_members_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slots_row_list slots_row_list_clone(struct slots_row_list x) {
    struct slots_row_list copy = COPY(x);
    return copy;
}
bool slots_row_list_equal(struct slots_row_list a, struct slots_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slots_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slots_row_list_compare(struct slots_row_list a, struct slots_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slots_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct derives_row_list derives_row_list_clone(struct derives_row_list x) {
    struct derives_row_list copy = COPY(x);
    return copy;
}
bool derives_row_list_equal(struct derives_row_list a, struct derives_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(derives_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int derives_row_list_compare(struct derives_row_list a, struct derives_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = derives_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resources_row_list resources_row_list_clone(struct resources_row_list x) {
    struct resources_row_list copy = COPY(x);
    return copy;
}
bool resources_row_list_equal(struct resources_row_list a, struct resources_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resources_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resources_row_list_compare(struct resources_row_list a, struct resources_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resources_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutations_row_list mutations_row_list_clone(struct mutations_row_list x) {
    struct mutations_row_list copy = COPY(x);
    return copy;
}
bool mutations_row_list_equal(struct mutations_row_list a, struct mutations_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mutations_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mutations_row_list_compare(struct mutations_row_list a, struct mutations_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mutations_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutation_refreshes_row_list mutation_refreshes_row_list_clone(struct mutation_refreshes_row_list x) {
    struct mutation_refreshes_row_list copy = COPY(x);
    return copy;
}
bool mutation_refreshes_row_list_equal(struct mutation_refreshes_row_list a, struct mutation_refreshes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mutation_refreshes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mutation_refreshes_row_list_compare(struct mutation_refreshes_row_list a, struct mutation_refreshes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mutation_refreshes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct args_row_list args_row_list_clone(struct args_row_list x) {
    struct args_row_list copy = COPY(x);
    return copy;
}
bool args_row_list_equal(struct args_row_list a, struct args_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(args_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int args_row_list_compare(struct args_row_list a, struct args_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = args_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sources_row_list sources_row_list_clone(struct sources_row_list x) {
    struct sources_row_list copy = COPY(x);
    return copy;
}
bool sources_row_list_equal(struct sources_row_list a, struct sources_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sources_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sources_row_list_compare(struct sources_row_list a, struct sources_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sources_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct modules_row_list modules_row_list_clone(struct modules_row_list x) {
    struct modules_row_list copy = COPY(x);
    return copy;
}
bool modules_row_list_equal(struct modules_row_list a, struct modules_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(modules_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int modules_row_list_compare(struct modules_row_list a, struct modules_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = modules_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fetch_parts_row_list fetch_parts_row_list_clone(struct fetch_parts_row_list x) {
    struct fetch_parts_row_list copy = COPY(x);
    return copy;
}
bool fetch_parts_row_list_equal(struct fetch_parts_row_list a, struct fetch_parts_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fetch_parts_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fetch_parts_row_list_compare(struct fetch_parts_row_list a, struct fetch_parts_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fetch_parts_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fetches_row_list fetches_row_list_clone(struct fetches_row_list x) {
    struct fetches_row_list copy = COPY(x);
    return copy;
}
bool fetches_row_list_equal(struct fetches_row_list a, struct fetches_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fetches_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fetches_row_list_compare(struct fetches_row_list a, struct fetches_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fetches_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_events_row_list module_events_row_list_clone(struct module_events_row_list x) {
    struct module_events_row_list copy = COPY(x);
    return copy;
}
bool module_events_row_list_equal(struct module_events_row_list a, struct module_events_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(module_events_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int module_events_row_list_compare(struct module_events_row_list a, struct module_events_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = module_events_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tools_row_list tools_row_list_clone(struct tools_row_list x) {
    struct tools_row_list copy = COPY(x);
    return copy;
}
bool tools_row_list_equal(struct tools_row_list a, struct tools_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tools_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tools_row_list_compare(struct tools_row_list a, struct tools_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tools_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct source_params_row_list source_params_row_list_clone(struct source_params_row_list x) {
    struct source_params_row_list copy = COPY(x);
    return copy;
}
bool source_params_row_list_equal(struct source_params_row_list a, struct source_params_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(source_params_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int source_params_row_list_compare(struct source_params_row_list a, struct source_params_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = source_params_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct actions_row_list actions_row_list_clone(struct actions_row_list x) {
    struct actions_row_list copy = COPY(x);
    return copy;
}
bool actions_row_list_equal(struct actions_row_list a, struct actions_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(actions_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int actions_row_list_compare(struct actions_row_list a, struct actions_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = actions_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct params_row_list params_row_list_clone(struct params_row_list x) {
    struct params_row_list copy = COPY(x);
    return copy;
}
bool params_row_list_equal(struct params_row_list a, struct params_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(params_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int params_row_list_compare(struct params_row_list a, struct params_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = params_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct writes_row_list writes_row_list_clone(struct writes_row_list x) {
    struct writes_row_list copy = COPY(x);
    return copy;
}
bool writes_row_list_equal(struct writes_row_list a, struct writes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(writes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int writes_row_list_compare(struct writes_row_list a, struct writes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = writes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timers_row_list timers_row_list_clone(struct timers_row_list x) {
    struct timers_row_list copy = COPY(x);
    return copy;
}
bool timers_row_list_equal(struct timers_row_list a, struct timers_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timers_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timers_row_list_compare(struct timers_row_list a, struct timers_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timers_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sequences_row_list sequences_row_list_clone(struct sequences_row_list x) {
    struct sequences_row_list copy = COPY(x);
    return copy;
}
bool sequences_row_list_equal(struct sequences_row_list a, struct sequences_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sequences_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sequences_row_list_compare(struct sequences_row_list a, struct sequences_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sequences_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct regions_row_list regions_row_list_clone(struct regions_row_list x) {
    struct regions_row_list copy = COPY(x);
    return copy;
}
bool regions_row_list_equal(struct regions_row_list a, struct regions_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(regions_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int regions_row_list_compare(struct regions_row_list a, struct regions_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = regions_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct arms_row_list arms_row_list_clone(struct arms_row_list x) {
    struct arms_row_list copy = COPY(x);
    return copy;
}
bool arms_row_list_equal(struct arms_row_list a, struct arms_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(arms_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int arms_row_list_compare(struct arms_row_list a, struct arms_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = arms_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct surface_args_row_list surface_args_row_list_clone(struct surface_args_row_list x) {
    struct surface_args_row_list copy = COPY(x);
    return copy;
}
bool surface_args_row_list_equal(struct surface_args_row_list a, struct surface_args_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(surface_args_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int surface_args_row_list_compare(struct surface_args_row_list a, struct surface_args_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = surface_args_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct surfaces_row_list surfaces_row_list_clone(struct surfaces_row_list x) {
    struct surfaces_row_list copy = COPY(x);
    return copy;
}
bool surfaces_row_list_equal(struct surfaces_row_list a, struct surfaces_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(surfaces_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int surfaces_row_list_compare(struct surfaces_row_list a, struct surfaces_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = surfaces_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct nodes_row_list nodes_row_list_clone(struct nodes_row_list x) {
    struct nodes_row_list copy = COPY(x);
    return copy;
}
bool nodes_row_list_equal(struct nodes_row_list a, struct nodes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(nodes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int nodes_row_list_compare(struct nodes_row_list a, struct nodes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = nodes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct activity_slots_row_list activity_slots_row_list_clone(struct activity_slots_row_list x) {
    struct activity_slots_row_list copy = COPY(x);
    return copy;
}
bool activity_slots_row_list_equal(struct activity_slots_row_list a, struct activity_slots_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(activity_slots_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int activity_slots_row_list_compare(struct activity_slots_row_list a, struct activity_slots_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = activity_slots_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct looks_row_list looks_row_list_clone(struct looks_row_list x) {
    struct looks_row_list copy = COPY(x);
    return copy;
}
bool looks_row_list_equal(struct looks_row_list a, struct looks_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(looks_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int looks_row_list_compare(struct looks_row_list a, struct looks_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = looks_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct handlers_row_list handlers_row_list_clone(struct handlers_row_list x) {
    struct handlers_row_list copy = COPY(x);
    return copy;
}
bool handlers_row_list_equal(struct handlers_row_list a, struct handlers_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(handlers_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int handlers_row_list_compare(struct handlers_row_list a, struct handlers_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = handlers_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct routes_row_list routes_row_list_clone(struct routes_row_list x) {
    struct routes_row_list copy = COPY(x);
    return copy;
}
bool routes_row_list_equal(struct routes_row_list a, struct routes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(routes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int routes_row_list_compare(struct routes_row_list a, struct routes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = routes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyframes_row_list keyframes_row_list_clone(struct keyframes_row_list x) {
    struct keyframes_row_list copy = COPY(x);
    return copy;
}
bool keyframes_row_list_equal(struct keyframes_row_list a, struct keyframes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyframes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int keyframes_row_list_compare(struct keyframes_row_list a, struct keyframes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyframes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sounds_row_list sounds_row_list_clone(struct sounds_row_list x) {
    struct sounds_row_list copy = COPY(x);
    return copy;
}
bool sounds_row_list_equal(struct sounds_row_list a, struct sounds_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sounds_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sounds_row_list_compare(struct sounds_row_list a, struct sounds_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sounds_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct profiles_row_list profiles_row_list_clone(struct profiles_row_list x) {
    struct profiles_row_list copy = COPY(x);
    return copy;
}
bool profiles_row_list_equal(struct profiles_row_list a, struct profiles_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(profiles_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int profiles_row_list_compare(struct profiles_row_list a, struct profiles_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = profiles_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct theme_row_list theme_row_list_clone(struct theme_row_list x) {
    struct theme_row_list copy = COPY(x);
    return copy;
}
bool theme_row_list_equal(struct theme_row_list a, struct theme_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(theme_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int theme_row_list_compare(struct theme_row_list a, struct theme_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = theme_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct theme_slices_row_list theme_slices_row_list_clone(struct theme_slices_row_list x) {
    struct theme_slices_row_list copy = COPY(x);
    return copy;
}
bool theme_slices_row_list_equal(struct theme_slices_row_list a, struct theme_slices_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(theme_slices_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int theme_slices_row_list_compare(struct theme_slices_row_list a, struct theme_slices_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = theme_slices_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct axes_row_list axes_row_list_clone(struct axes_row_list x) {
    struct axes_row_list copy = COPY(x);
    return copy;
}
bool axes_row_list_equal(struct axes_row_list a, struct axes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(axes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int axes_row_list_compare(struct axes_row_list a, struct axes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = axes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct icons_row_list icons_row_list_clone(struct icons_row_list x) {
    struct icons_row_list copy = COPY(x);
    return copy;
}
bool icons_row_list_equal(struct icons_row_list a, struct icons_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(icons_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int icons_row_list_compare(struct icons_row_list a, struct icons_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = icons_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct hatches_row_list hatches_row_list_clone(struct hatches_row_list x) {
    struct hatches_row_list copy = COPY(x);
    return copy;
}
bool hatches_row_list_equal(struct hatches_row_list a, struct hatches_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(hatches_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int hatches_row_list_compare(struct hatches_row_list a, struct hatches_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = hatches_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct views_row_list views_row_list_clone(struct views_row_list x) {
    struct views_row_list copy = COPY(x);
    return copy;
}
bool views_row_list_equal(struct views_row_list a, struct views_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(views_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int views_row_list_compare(struct views_row_list a, struct views_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = views_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct texts_row_list texts_row_list_clone(struct texts_row_list x) {
    struct texts_row_list copy = COPY(x);
    return copy;
}
bool texts_row_list_equal(struct texts_row_list a, struct texts_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(texts_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int texts_row_list_compare(struct texts_row_list a, struct texts_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = texts_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct locales_row_list locales_row_list_clone(struct locales_row_list x) {
    struct locales_row_list copy = COPY(x);
    return copy;
}
bool locales_row_list_equal(struct locales_row_list a, struct locales_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(locales_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int locales_row_list_compare(struct locales_row_list a, struct locales_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = locales_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct query_params_row_list query_params_row_list_clone(struct query_params_row_list x) {
    struct query_params_row_list copy = COPY(x);
    return copy;
}
bool query_params_row_list_equal(struct query_params_row_list a, struct query_params_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(query_params_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int query_params_row_list_compare(struct query_params_row_list a, struct query_params_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = query_params_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct list_maxima_row_list list_maxima_row_list_clone(struct list_maxima_row_list x) {
    struct list_maxima_row_list copy = COPY(x);
    return copy;
}
bool list_maxima_row_list_equal(struct list_maxima_row_list a, struct list_maxima_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(list_maxima_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int list_maxima_row_list_compare(struct list_maxima_row_list a, struct list_maxima_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = list_maxima_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_defs_row_list component_defs_row_list_clone(struct component_defs_row_list x) {
    struct component_defs_row_list copy = COPY(x);
    return copy;
}
bool component_defs_row_list_equal(struct component_defs_row_list a, struct component_defs_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_defs_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_defs_row_list_compare(struct component_defs_row_list a, struct component_defs_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_defs_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_uses_row_list component_uses_row_list_clone(struct component_uses_row_list x) {
    struct component_uses_row_list copy = COPY(x);
    return copy;
}
bool component_uses_row_list_equal(struct component_uses_row_list a, struct component_uses_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_uses_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_uses_row_list_compare(struct component_uses_row_list a, struct component_uses_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_uses_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_params_row_list route_params_row_list_clone(struct route_params_row_list x) {
    struct route_params_row_list copy = COPY(x);
    return copy;
}
bool route_params_row_list_equal(struct route_params_row_list a, struct route_params_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_params_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_params_row_list_compare(struct route_params_row_list a, struct route_params_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_params_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct redirects_row_list redirects_row_list_clone(struct redirects_row_list x) {
    struct redirects_row_list copy = COPY(x);
    return copy;
}
bool redirects_row_list_equal(struct redirects_row_list a, struct redirects_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(redirects_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int redirects_row_list_compare(struct redirects_row_list a, struct redirects_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = redirects_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_guards_row_list route_guards_row_list_clone(struct route_guards_row_list x) {
    struct route_guards_row_list copy = COPY(x);
    return copy;
}
bool route_guards_row_list_equal(struct route_guards_row_list a, struct route_guards_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_guards_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_guards_row_list_compare(struct route_guards_row_list a, struct route_guards_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_guards_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_splits_row_list route_splits_row_list_clone(struct route_splits_row_list x) {
    struct route_splits_row_list copy = COPY(x);
    return copy;
}
bool route_splits_row_list_equal(struct route_splits_row_list a, struct route_splits_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_splits_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_splits_row_list_compare(struct route_splits_row_list a, struct route_splits_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_splits_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_windows_row_list route_windows_row_list_clone(struct route_windows_row_list x) {
    struct route_windows_row_list copy = COPY(x);
    return copy;
}
bool route_windows_row_list_equal(struct route_windows_row_list a, struct route_windows_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_windows_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_windows_row_list_compare(struct route_windows_row_list a, struct route_windows_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_windows_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_def_frames_row_list component_def_frames_row_list_clone(struct component_def_frames_row_list x) {
    struct component_def_frames_row_list copy = COPY(x);
    return copy;
}
bool component_def_frames_row_list_equal(struct component_def_frames_row_list a, struct component_def_frames_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_def_frames_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_def_frames_row_list_compare(struct component_def_frames_row_list a, struct component_def_frames_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_def_frames_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_use_actions_row_list component_use_actions_row_list_clone(struct component_use_actions_row_list x) {
    struct component_use_actions_row_list copy = COPY(x);
    return copy;
}
bool component_use_actions_row_list_equal(struct component_use_actions_row_list a, struct component_use_actions_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_use_actions_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_use_actions_row_list_compare(struct component_use_actions_row_list a, struct component_use_actions_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_use_actions_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_use_frames_row_list component_use_frames_row_list_clone(struct component_use_frames_row_list x) {
    struct component_use_frames_row_list copy = COPY(x);
    return copy;
}
bool component_use_frames_row_list_equal(struct component_use_frames_row_list a, struct component_use_frames_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_use_frames_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_use_frames_row_list_compare(struct component_use_frames_row_list a, struct component_use_frames_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_use_frames_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_slots_row_list component_slots_row_list_clone(struct component_slots_row_list x) {
    struct component_slots_row_list copy = COPY(x);
    return copy;
}
bool component_slots_row_list_equal(struct component_slots_row_list a, struct component_slots_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_slots_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_slots_row_list_compare(struct component_slots_row_list a, struct component_slots_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_slots_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_inspectors_row_list route_inspectors_row_list_clone(struct route_inspectors_row_list x) {
    struct route_inspectors_row_list copy = COPY(x);
    return copy;
}
bool route_inspectors_row_list_equal(struct route_inspectors_row_list a, struct route_inspectors_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_inspectors_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_inspectors_row_list_compare(struct route_inspectors_row_list a, struct route_inspectors_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_inspectors_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_pages_row_list resource_pages_row_list_clone(struct resource_pages_row_list x) {
    struct resource_pages_row_list copy = COPY(x);
    return copy;
}
bool resource_pages_row_list_equal(struct resource_pages_row_list a, struct resource_pages_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_pages_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resource_pages_row_list_compare(struct resource_pages_row_list a, struct resource_pages_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_pages_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutation_failures_row_list mutation_failures_row_list_clone(struct mutation_failures_row_list x) {
    struct mutation_failures_row_list copy = COPY(x);
    return copy;
}
bool mutation_failures_row_list_equal(struct mutation_failures_row_list a, struct mutation_failures_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mutation_failures_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mutation_failures_row_list_compare(struct mutation_failures_row_list a, struct mutation_failures_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mutation_failures_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timer_delays_row_list timer_delays_row_list_clone(struct timer_delays_row_list x) {
    struct timer_delays_row_list copy = COPY(x);
    return copy;
}
bool timer_delays_row_list_equal(struct timer_delays_row_list a, struct timer_delays_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timer_delays_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timer_delays_row_list_compare(struct timer_delays_row_list a, struct timer_delays_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timer_delays_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_sheet_sizes_row_list route_sheet_sizes_row_list_clone(struct route_sheet_sizes_row_list x) {
    struct route_sheet_sizes_row_list copy = COPY(x);
    return copy;
}
bool route_sheet_sizes_row_list_equal(struct route_sheet_sizes_row_list a, struct route_sheet_sizes_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_sheet_sizes_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_sheet_sizes_row_list_compare(struct route_sheet_sizes_row_list a, struct route_sheet_sizes_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_sheet_sizes_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_sheet_options_row_list route_sheet_options_row_list_clone(struct route_sheet_options_row_list x) {
    struct route_sheet_options_row_list copy = COPY(x);
    return copy;
}
bool route_sheet_options_row_list_equal(struct route_sheet_options_row_list a, struct route_sheet_options_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_sheet_options_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_sheet_options_row_list_compare(struct route_sheet_options_row_list a, struct route_sheet_options_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_sheet_options_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct refusals_row_list refusals_row_list_clone(struct refusals_row_list x) {
    struct refusals_row_list copy = COPY(x);
    return copy;
}
bool refusals_row_list_equal(struct refusals_row_list a, struct refusals_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(refusals_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int refusals_row_list_compare(struct refusals_row_list a, struct refusals_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = refusals_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_def_timers_row_list component_def_timers_row_list_clone(struct component_def_timers_row_list x) {
    struct component_def_timers_row_list copy = COPY(x);
    return copy;
}
bool component_def_timers_row_list_equal(struct component_def_timers_row_list a, struct component_def_timers_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_def_timers_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_def_timers_row_list_compare(struct component_def_timers_row_list a, struct component_def_timers_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_def_timers_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_defaults_row_list field_defaults_row_list_clone(struct field_defaults_row_list x) {
    struct field_defaults_row_list copy = COPY(x);
    return copy;
}
bool field_defaults_row_list_equal(struct field_defaults_row_list a, struct field_defaults_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_defaults_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int field_defaults_row_list_compare(struct field_defaults_row_list a, struct field_defaults_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_defaults_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct visit_inputs_row_list visit_inputs_row_list_clone(struct visit_inputs_row_list x) {
    struct visit_inputs_row_list copy = COPY(x);
    return copy;
}
bool visit_inputs_row_list_equal(struct visit_inputs_row_list a, struct visit_inputs_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(visit_inputs_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int visit_inputs_row_list_compare(struct visit_inputs_row_list a, struct visit_inputs_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = visit_inputs_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct page_targets_row_list page_targets_row_list_clone(struct page_targets_row_list x) {
    struct page_targets_row_list copy = COPY(x);
    return copy;
}
bool page_targets_row_list_equal(struct page_targets_row_list a, struct page_targets_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(page_targets_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int page_targets_row_list_compare(struct page_targets_row_list a, struct page_targets_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = page_targets_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct functions_row_list functions_row_list_clone(struct functions_row_list x) {
    struct functions_row_list copy = COPY(x);
    return copy;
}
bool functions_row_list_equal(struct functions_row_list a, struct functions_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(functions_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int functions_row_list_compare(struct functions_row_list a, struct functions_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = functions_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_form_widths_row_list route_form_widths_row_list_clone(struct route_form_widths_row_list x) {
    struct route_form_widths_row_list copy = COPY(x);
    return copy;
}
bool route_form_widths_row_list_equal(struct route_form_widths_row_list a, struct route_form_widths_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_form_widths_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_form_widths_row_list_compare(struct route_form_widths_row_list a, struct route_form_widths_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_form_widths_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lives_row_list lives_row_list_clone(struct lives_row_list x) {
    struct lives_row_list copy = COPY(x);
    return copy;
}
bool lives_row_list_equal(struct lives_row_list a, struct lives_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lives_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lives_row_list_compare(struct lives_row_list a, struct lives_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lives_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct time_zones_row_list time_zones_row_list_clone(struct time_zones_row_list x) {
    struct time_zones_row_list copy = COPY(x);
    return copy;
}
bool time_zones_row_list_equal(struct time_zones_row_list a, struct time_zones_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(time_zones_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int time_zones_row_list_compare(struct time_zones_row_list a, struct time_zones_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = time_zones_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timeouts_row_list timeouts_row_list_clone(struct timeouts_row_list x) {
    struct timeouts_row_list copy = COPY(x);
    return copy;
}
bool timeouts_row_list_equal(struct timeouts_row_list a, struct timeouts_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timeouts_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timeouts_row_list_compare(struct timeouts_row_list a, struct timeouts_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timeouts_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_counts_row_list scalar_counts_row_list_clone(struct scalar_counts_row_list x) {
    struct scalar_counts_row_list copy = COPY(x);
    return copy;
}
bool scalar_counts_row_list_equal(struct scalar_counts_row_list a, struct scalar_counts_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scalar_counts_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scalar_counts_row_list_compare(struct scalar_counts_row_list a, struct scalar_counts_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scalar_counts_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct date_styles_row_list date_styles_row_list_clone(struct date_styles_row_list x) {
    struct date_styles_row_list copy = COPY(x);
    return copy;
}
bool date_styles_row_list_equal(struct date_styles_row_list a, struct date_styles_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(date_styles_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int date_styles_row_list_compare(struct date_styles_row_list a, struct date_styles_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = date_styles_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct send_keys_row_list send_keys_row_list_clone(struct send_keys_row_list x) {
    struct send_keys_row_list copy = COPY(x);
    return copy;
}
bool send_keys_row_list_equal(struct send_keys_row_list a, struct send_keys_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(send_keys_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int send_keys_row_list_compare(struct send_keys_row_list a, struct send_keys_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = send_keys_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_results_row_list route_results_row_list_clone(struct route_results_row_list x) {
    struct route_results_row_list copy = COPY(x);
    return copy;
}
bool route_results_row_list_equal(struct route_results_row_list a, struct route_results_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_results_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_results_row_list_compare(struct route_results_row_list a, struct route_results_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_results_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dials_row_list dials_row_list_clone(struct dials_row_list x) {
    struct dials_row_list copy = COPY(x);
    return copy;
}
bool dials_row_list_equal(struct dials_row_list a, struct dials_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dials_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dials_row_list_compare(struct dials_row_list a, struct dials_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dials_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan plan_clone(const struct plan *x) {
    struct plan copy = *x;
    copy.strings = slice_list_clone(copy.strings);
    copy.code = u8_list_clone(copy.code);
    copy.data = u8_list_clone(copy.data);
    copy.types = types_row_list_clone(copy.types);
    copy.fields = fields_row_list_clone(copy.fields);
    copy.faces = faces_row_list_clone(copy.faces);
    copy.families = families_row_list_clone(copy.families);
    copy.stacks = stacks_row_list_clone(copy.stacks);
    copy.stack_members = stack_members_row_list_clone(copy.stack_members);
    copy.slots = slots_row_list_clone(copy.slots);
    copy.derives = derives_row_list_clone(copy.derives);
    copy.resources = resources_row_list_clone(copy.resources);
    copy.mutations = mutations_row_list_clone(copy.mutations);
    copy.mutation_refreshes = mutation_refreshes_row_list_clone(copy.mutation_refreshes);
    copy.args = args_row_list_clone(copy.args);
    copy.sources = sources_row_list_clone(copy.sources);
    copy.modules = modules_row_list_clone(copy.modules);
    copy.fetch_parts = fetch_parts_row_list_clone(copy.fetch_parts);
    copy.fetches = fetches_row_list_clone(copy.fetches);
    copy.module_events = module_events_row_list_clone(copy.module_events);
    copy.tools = tools_row_list_clone(copy.tools);
    copy.source_params = source_params_row_list_clone(copy.source_params);
    copy.actions = actions_row_list_clone(copy.actions);
    copy.params = params_row_list_clone(copy.params);
    copy.writes = writes_row_list_clone(copy.writes);
    copy.timers = timers_row_list_clone(copy.timers);
    copy.sequences = sequences_row_list_clone(copy.sequences);
    copy.regions = regions_row_list_clone(copy.regions);
    copy.arms = arms_row_list_clone(copy.arms);
    copy.surface_args = surface_args_row_list_clone(copy.surface_args);
    copy.surfaces = surfaces_row_list_clone(copy.surfaces);
    copy.nodes = nodes_row_list_clone(copy.nodes);
    copy.activity_slots = activity_slots_row_list_clone(copy.activity_slots);
    copy.bindings = bindings_row_list_clone(copy.bindings);
    copy.looks = looks_row_list_clone(copy.looks);
    copy.handlers = handlers_row_list_clone(copy.handlers);
    copy.routes = routes_row_list_clone(copy.routes);
    copy.keyframes = keyframes_row_list_clone(copy.keyframes);
    copy.sounds = sounds_row_list_clone(copy.sounds);
    copy.profiles = profiles_row_list_clone(copy.profiles);
    copy.theme = theme_row_list_clone(copy.theme);
    copy.theme_slices = theme_slices_row_list_clone(copy.theme_slices);
    copy.axes = axes_row_list_clone(copy.axes);
    copy.icons = icons_row_list_clone(copy.icons);
    copy.hatches = hatches_row_list_clone(copy.hatches);
    copy.views = views_row_list_clone(copy.views);
    copy.texts = texts_row_list_clone(copy.texts);
    copy.locales = locales_row_list_clone(copy.locales);
    copy.query_params = query_params_row_list_clone(copy.query_params);
    copy.list_maxima = list_maxima_row_list_clone(copy.list_maxima);
    copy.component_defs = component_defs_row_list_clone(copy.component_defs);
    copy.component_uses = component_uses_row_list_clone(copy.component_uses);
    copy.route_params = route_params_row_list_clone(copy.route_params);
    copy.redirects = redirects_row_list_clone(copy.redirects);
    copy.route_guards = route_guards_row_list_clone(copy.route_guards);
    copy.route_splits = route_splits_row_list_clone(copy.route_splits);
    copy.route_windows = route_windows_row_list_clone(copy.route_windows);
    copy.component_def_frames = component_def_frames_row_list_clone(copy.component_def_frames);
    copy.component_use_actions = component_use_actions_row_list_clone(copy.component_use_actions);
    copy.component_use_frames = component_use_frames_row_list_clone(copy.component_use_frames);
    copy.component_slots = component_slots_row_list_clone(copy.component_slots);
    copy.route_inspectors = route_inspectors_row_list_clone(copy.route_inspectors);
    copy.resource_pages = resource_pages_row_list_clone(copy.resource_pages);
    copy.mutation_failures = mutation_failures_row_list_clone(copy.mutation_failures);
    copy.timer_delays = timer_delays_row_list_clone(copy.timer_delays);
    copy.route_sheet_sizes = route_sheet_sizes_row_list_clone(copy.route_sheet_sizes);
    copy.route_sheet_options = route_sheet_options_row_list_clone(copy.route_sheet_options);
    copy.refusals = refusals_row_list_clone(copy.refusals);
    copy.component_def_timers = component_def_timers_row_list_clone(copy.component_def_timers);
    copy.field_defaults = field_defaults_row_list_clone(copy.field_defaults);
    copy.visit_inputs = visit_inputs_row_list_clone(copy.visit_inputs);
    copy.page_targets = page_targets_row_list_clone(copy.page_targets);
    copy.functions = functions_row_list_clone(copy.functions);
    copy.route_form_widths = route_form_widths_row_list_clone(copy.route_form_widths);
    copy.lives = lives_row_list_clone(copy.lives);
    copy.time_zones = time_zones_row_list_clone(copy.time_zones);
    copy.timeouts = timeouts_row_list_clone(copy.timeouts);
    copy.scalar_counts = scalar_counts_row_list_clone(copy.scalar_counts);
    copy.date_styles = date_styles_row_list_clone(copy.date_styles);
    copy.send_keys = send_keys_row_list_clone(copy.send_keys);
    copy.route_results = route_results_row_list_clone(copy.route_results);
    copy.dials = dials_row_list_clone(copy.dials);
    return copy;
}
bool plan_equal(const struct plan *a, const struct plan *b) {
    return a->kernel_schema_digest == b->kernel_schema_digest && a->compiler_identity == b->compiler_identity && slice_equal(a->app_id, b->app_id) && u32_option_equal(a->router, b->router) && u32_option_equal(a->locale, b->locale) && u32_option_equal(a->format, b->format) && slice_equal(a->snapshot_entry, b->snapshot_entry) && slice_equal(a->surface, b->surface) && u32_option_equal(a->snapshot_refresh, b->snapshot_refresh) && slice_list_equal(a->strings, b->strings) && u8_list_equal(a->code, b->code) && u8_list_equal(a->data, b->data) && types_row_list_equal(a->types, b->types) && fields_row_list_equal(a->fields, b->fields) && faces_row_list_equal(a->faces, b->faces) && families_row_list_equal(a->families, b->families) && stacks_row_list_equal(a->stacks, b->stacks) && stack_members_row_list_equal(a->stack_members, b->stack_members) && slots_row_list_equal(a->slots, b->slots) && derives_row_list_equal(a->derives, b->derives) && resources_row_list_equal(a->resources, b->resources) && mutations_row_list_equal(a->mutations, b->mutations) && mutation_refreshes_row_list_equal(a->mutation_refreshes, b->mutation_refreshes) && args_row_list_equal(a->args, b->args) && sources_row_list_equal(a->sources, b->sources) && modules_row_list_equal(a->modules, b->modules) && fetch_parts_row_list_equal(a->fetch_parts, b->fetch_parts) && fetches_row_list_equal(a->fetches, b->fetches) && module_events_row_list_equal(a->module_events, b->module_events) && tools_row_list_equal(a->tools, b->tools) && source_params_row_list_equal(a->source_params, b->source_params) && actions_row_list_equal(a->actions, b->actions) && params_row_list_equal(a->params, b->params) && writes_row_list_equal(a->writes, b->writes) && timers_row_list_equal(a->timers, b->timers) && sequences_row_list_equal(a->sequences, b->sequences) && regions_row_list_equal(a->regions, b->regions) && arms_row_list_equal(a->arms, b->arms) && surface_args_row_list_equal(a->surface_args, b->surface_args) && surfaces_row_list_equal(a->surfaces, b->surfaces) && nodes_row_list_equal(a->nodes, b->nodes) && activity_slots_row_list_equal(a->activity_slots, b->activity_slots) && bindings_row_list_equal(a->bindings, b->bindings) && looks_row_list_equal(a->looks, b->looks) && handlers_row_list_equal(a->handlers, b->handlers) && routes_row_list_equal(a->routes, b->routes) && keyframes_row_list_equal(a->keyframes, b->keyframes) && sounds_row_list_equal(a->sounds, b->sounds) && profiles_row_list_equal(a->profiles, b->profiles) && theme_row_list_equal(a->theme, b->theme) && theme_slices_row_list_equal(a->theme_slices, b->theme_slices) && axes_row_list_equal(a->axes, b->axes) && icons_row_list_equal(a->icons, b->icons) && hatches_row_list_equal(a->hatches, b->hatches) && views_row_list_equal(a->views, b->views) && texts_row_list_equal(a->texts, b->texts) && locales_row_list_equal(a->locales, b->locales) && query_params_row_list_equal(a->query_params, b->query_params) && list_maxima_row_list_equal(a->list_maxima, b->list_maxima) && component_defs_row_list_equal(a->component_defs, b->component_defs) && component_uses_row_list_equal(a->component_uses, b->component_uses) && route_params_row_list_equal(a->route_params, b->route_params) && redirects_row_list_equal(a->redirects, b->redirects) && route_guards_row_list_equal(a->route_guards, b->route_guards) && route_splits_row_list_equal(a->route_splits, b->route_splits) && route_windows_row_list_equal(a->route_windows, b->route_windows) && component_def_frames_row_list_equal(a->component_def_frames, b->component_def_frames) && component_use_actions_row_list_equal(a->component_use_actions, b->component_use_actions) && component_use_frames_row_list_equal(a->component_use_frames, b->component_use_frames) && component_slots_row_list_equal(a->component_slots, b->component_slots) && route_inspectors_row_list_equal(a->route_inspectors, b->route_inspectors) && resource_pages_row_list_equal(a->resource_pages, b->resource_pages) && mutation_failures_row_list_equal(a->mutation_failures, b->mutation_failures) && timer_delays_row_list_equal(a->timer_delays, b->timer_delays) && route_sheet_sizes_row_list_equal(a->route_sheet_sizes, b->route_sheet_sizes) && route_sheet_options_row_list_equal(a->route_sheet_options, b->route_sheet_options) && refusals_row_list_equal(a->refusals, b->refusals) && component_def_timers_row_list_equal(a->component_def_timers, b->component_def_timers) && field_defaults_row_list_equal(a->field_defaults, b->field_defaults) && visit_inputs_row_list_equal(a->visit_inputs, b->visit_inputs) && page_targets_row_list_equal(a->page_targets, b->page_targets) && functions_row_list_equal(a->functions, b->functions) && route_form_widths_row_list_equal(a->route_form_widths, b->route_form_widths) && lives_row_list_equal(a->lives, b->lives) && time_zones_row_list_equal(a->time_zones, b->time_zones) && timeouts_row_list_equal(a->timeouts, b->timeouts) && scalar_counts_row_list_equal(a->scalar_counts, b->scalar_counts) && date_styles_row_list_equal(a->date_styles, b->date_styles) && send_keys_row_list_equal(a->send_keys, b->send_keys) && route_results_row_list_equal(a->route_results, b->route_results) && dials_row_list_equal(a->dials, b->dials);
}
int plan_compare(const struct plan *a, const struct plan *b) {
    int order = (a->kernel_schema_digest > b->kernel_schema_digest) - (a->kernel_schema_digest < b->kernel_schema_digest);
    if (!order) order = (a->compiler_identity > b->compiler_identity) - (a->compiler_identity < b->compiler_identity);
    if (!order) order = slice_compare(a->app_id, b->app_id);
    if (!order) order = u32_option_compare(a->router, b->router);
    if (!order) order = u32_option_compare(a->locale, b->locale);
    if (!order) order = u32_option_compare(a->format, b->format);
    if (!order) order = slice_compare(a->snapshot_entry, b->snapshot_entry);
    if (!order) order = slice_compare(a->surface, b->surface);
    if (!order) order = u32_option_compare(a->snapshot_refresh, b->snapshot_refresh);
    if (!order) order = slice_list_compare(a->strings, b->strings);
    if (!order) order = u8_list_compare(a->code, b->code);
    if (!order) order = u8_list_compare(a->data, b->data);
    if (!order) order = types_row_list_compare(a->types, b->types);
    if (!order) order = fields_row_list_compare(a->fields, b->fields);
    if (!order) order = faces_row_list_compare(a->faces, b->faces);
    if (!order) order = families_row_list_compare(a->families, b->families);
    if (!order) order = stacks_row_list_compare(a->stacks, b->stacks);
    if (!order) order = stack_members_row_list_compare(a->stack_members, b->stack_members);
    if (!order) order = slots_row_list_compare(a->slots, b->slots);
    if (!order) order = derives_row_list_compare(a->derives, b->derives);
    if (!order) order = resources_row_list_compare(a->resources, b->resources);
    if (!order) order = mutations_row_list_compare(a->mutations, b->mutations);
    if (!order) order = mutation_refreshes_row_list_compare(a->mutation_refreshes, b->mutation_refreshes);
    if (!order) order = args_row_list_compare(a->args, b->args);
    if (!order) order = sources_row_list_compare(a->sources, b->sources);
    if (!order) order = modules_row_list_compare(a->modules, b->modules);
    if (!order) order = fetch_parts_row_list_compare(a->fetch_parts, b->fetch_parts);
    if (!order) order = fetches_row_list_compare(a->fetches, b->fetches);
    if (!order) order = module_events_row_list_compare(a->module_events, b->module_events);
    if (!order) order = tools_row_list_compare(a->tools, b->tools);
    if (!order) order = source_params_row_list_compare(a->source_params, b->source_params);
    if (!order) order = actions_row_list_compare(a->actions, b->actions);
    if (!order) order = params_row_list_compare(a->params, b->params);
    if (!order) order = writes_row_list_compare(a->writes, b->writes);
    if (!order) order = timers_row_list_compare(a->timers, b->timers);
    if (!order) order = sequences_row_list_compare(a->sequences, b->sequences);
    if (!order) order = regions_row_list_compare(a->regions, b->regions);
    if (!order) order = arms_row_list_compare(a->arms, b->arms);
    if (!order) order = surface_args_row_list_compare(a->surface_args, b->surface_args);
    if (!order) order = surfaces_row_list_compare(a->surfaces, b->surfaces);
    if (!order) order = nodes_row_list_compare(a->nodes, b->nodes);
    if (!order) order = activity_slots_row_list_compare(a->activity_slots, b->activity_slots);
    if (!order) order = bindings_row_list_compare(a->bindings, b->bindings);
    if (!order) order = looks_row_list_compare(a->looks, b->looks);
    if (!order) order = handlers_row_list_compare(a->handlers, b->handlers);
    if (!order) order = routes_row_list_compare(a->routes, b->routes);
    if (!order) order = keyframes_row_list_compare(a->keyframes, b->keyframes);
    if (!order) order = sounds_row_list_compare(a->sounds, b->sounds);
    if (!order) order = profiles_row_list_compare(a->profiles, b->profiles);
    if (!order) order = theme_row_list_compare(a->theme, b->theme);
    if (!order) order = theme_slices_row_list_compare(a->theme_slices, b->theme_slices);
    if (!order) order = axes_row_list_compare(a->axes, b->axes);
    if (!order) order = icons_row_list_compare(a->icons, b->icons);
    if (!order) order = hatches_row_list_compare(a->hatches, b->hatches);
    if (!order) order = views_row_list_compare(a->views, b->views);
    if (!order) order = texts_row_list_compare(a->texts, b->texts);
    if (!order) order = locales_row_list_compare(a->locales, b->locales);
    if (!order) order = query_params_row_list_compare(a->query_params, b->query_params);
    if (!order) order = list_maxima_row_list_compare(a->list_maxima, b->list_maxima);
    if (!order) order = component_defs_row_list_compare(a->component_defs, b->component_defs);
    if (!order) order = component_uses_row_list_compare(a->component_uses, b->component_uses);
    if (!order) order = route_params_row_list_compare(a->route_params, b->route_params);
    if (!order) order = redirects_row_list_compare(a->redirects, b->redirects);
    if (!order) order = route_guards_row_list_compare(a->route_guards, b->route_guards);
    if (!order) order = route_splits_row_list_compare(a->route_splits, b->route_splits);
    if (!order) order = route_windows_row_list_compare(a->route_windows, b->route_windows);
    if (!order) order = component_def_frames_row_list_compare(a->component_def_frames, b->component_def_frames);
    if (!order) order = component_use_actions_row_list_compare(a->component_use_actions, b->component_use_actions);
    if (!order) order = component_use_frames_row_list_compare(a->component_use_frames, b->component_use_frames);
    if (!order) order = component_slots_row_list_compare(a->component_slots, b->component_slots);
    if (!order) order = route_inspectors_row_list_compare(a->route_inspectors, b->route_inspectors);
    if (!order) order = resource_pages_row_list_compare(a->resource_pages, b->resource_pages);
    if (!order) order = mutation_failures_row_list_compare(a->mutation_failures, b->mutation_failures);
    if (!order) order = timer_delays_row_list_compare(a->timer_delays, b->timer_delays);
    if (!order) order = route_sheet_sizes_row_list_compare(a->route_sheet_sizes, b->route_sheet_sizes);
    if (!order) order = route_sheet_options_row_list_compare(a->route_sheet_options, b->route_sheet_options);
    if (!order) order = refusals_row_list_compare(a->refusals, b->refusals);
    if (!order) order = component_def_timers_row_list_compare(a->component_def_timers, b->component_def_timers);
    if (!order) order = field_defaults_row_list_compare(a->field_defaults, b->field_defaults);
    if (!order) order = visit_inputs_row_list_compare(a->visit_inputs, b->visit_inputs);
    if (!order) order = page_targets_row_list_compare(a->page_targets, b->page_targets);
    if (!order) order = functions_row_list_compare(a->functions, b->functions);
    if (!order) order = route_form_widths_row_list_compare(a->route_form_widths, b->route_form_widths);
    if (!order) order = lives_row_list_compare(a->lives, b->lives);
    if (!order) order = time_zones_row_list_compare(a->time_zones, b->time_zones);
    if (!order) order = timeouts_row_list_compare(a->timeouts, b->timeouts);
    if (!order) order = scalar_counts_row_list_compare(a->scalar_counts, b->scalar_counts);
    if (!order) order = date_styles_row_list_compare(a->date_styles, b->date_styles);
    if (!order) order = send_keys_row_list_compare(a->send_keys, b->send_keys);
    if (!order) order = route_results_row_list_compare(a->route_results, b->route_results);
    return order ? order : dials_row_list_compare(a->dials, b->dials);
}
struct label label_clone(struct label x) {
    return x;
}
bool label_equal(struct label a, struct label b) {
    return a.value == b.value;
}
int label_compare(struct label a, struct label b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct asm_arg asm_arg_clone(struct asm_arg x) {
    return x;
}
bool asm_arg_equal(struct asm_arg a, struct asm_arg b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ASM_ARG_U8:
        return a.u8 == b.u8;
    case ASM_ARG_U16:
        return a.u16 == b.u16;
    case ASM_ARG_U32:
        return a.u32 == b.u32;
    case ASM_ARG_F64:
        return a.f64 == b.f64;
    case ASM_ARG_STR:
        return str_id_equal(a.str, b.str);
    case ASM_ARG_ENUM:
        return a.enum_ == b.enum_;
    case ASM_ARG_IDX:
        return a.idx == b.idx;
    default:
        return true;
    }
}
int asm_arg_compare(struct asm_arg a, struct asm_arg b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ASM_ARG_U8: {
        return (a.u8 > b.u8) - (a.u8 < b.u8);
    }
    case ASM_ARG_U16: {
        return (a.u16 > b.u16) - (a.u16 < b.u16);
    }
    case ASM_ARG_U32: {
        return (a.u32 > b.u32) - (a.u32 < b.u32);
    }
    case ASM_ARG_F64: {
        return (a.f64 > b.f64) - (a.f64 < b.f64);
    }
    case ASM_ARG_STR: {
        return str_id_compare(a.str, b.str);
    }
    case ASM_ARG_ENUM: {
        return (a.enum_ > b.enum_) - (a.enum_ < b.enum_);
    }
    case ASM_ARG_IDX: {
        return (a.idx > b.idx) - (a.idx < b.idx);
    }
    default:
        return 0;
    }
}
struct opcode_u16_type_kind_triple_list opcode_u16_type_kind_triple_list_clone(struct opcode_u16_type_kind_triple_list x) {
    struct opcode_u16_type_kind_triple_list copy = COPY(x);
    return copy;
}
bool opcode_u16_type_kind_triple_list_equal(struct opcode_u16_type_kind_triple_list a, struct opcode_u16_type_kind_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(opcode_u16_type_kind_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int opcode_u16_type_kind_triple_list_compare(struct opcode_u16_type_kind_triple_list a, struct opcode_u16_type_kind_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = opcode_u16_type_kind_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct asm_expansion asm_expansion_clone(const struct asm_expansion *x) {
    struct asm_expansion copy = *x;
    copy.params = opcode_u16_type_kind_triple_list_clone(copy.params);
    return copy;
}
bool asm_expansion_equal(const struct asm_expansion *a, const struct asm_expansion *b) {
    return a->start == b->start && a->end == b->end && a->locals == b->locals && opcode_u16_type_kind_triple_list_equal(a->params, b->params) && a->result == b->result;
}
int asm_expansion_compare(const struct asm_expansion *a, const struct asm_expansion *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->locals > b->locals) - (a->locals < b->locals);
    if (!order) order = opcode_u16_type_kind_triple_list_compare(a->params, b->params);
    return order ? order : (a->result > b->result) - (a->result < b->result);
}
struct bytes_writer bytes_writer_clone(const struct bytes_writer *x) {
    struct bytes_writer copy = *x;
    copy.buf = u8_list_clone(copy.buf);
    return copy;
}
bool bytes_writer_equal(const struct bytes_writer *a, const struct bytes_writer *b) {
    return u8_list_equal(a->buf, b->buf);
}
int bytes_writer_compare(const struct bytes_writer *a, const struct bytes_writer *b) {
    return u8_list_compare(a->buf, b->buf);
}
struct asm_expansion_list asm_expansion_list_clone(struct asm_expansion_list x) {
    struct asm_expansion_list copy = COPY(x);
    EACH (item, copy) *item = asm_expansion_clone(item);
    return copy;
}
bool asm_expansion_list_equal(struct asm_expansion_list a, struct asm_expansion_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(asm_expansion_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int asm_expansion_list_compare(struct asm_expansion_list a, struct asm_expansion_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = asm_expansion_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct asm_ asm__clone(const struct asm_ *x) {
    struct asm_ copy = *x;
    copy.w = bytes_writer_clone(&copy.w);
    copy.labels = u32_option_list_clone(copy.labels);
    copy.patches = size_size_pair_list_clone(copy.patches);
    copy.expansions = asm_expansion_list_clone(copy.expansions);
    return copy;
}
bool asm__equal(const struct asm_ *a, const struct asm_ *b) {
    return bytes_writer_equal(&a->w, &b->w) && u32_option_list_equal(a->labels, b->labels) && size_size_pair_list_equal(a->patches, b->patches) && asm_expansion_list_equal(a->expansions, b->expansions);
}
int asm__compare(const struct asm_ *a, const struct asm_ *b) {
    int order = bytes_writer_compare(&a->w, &b->w);
    if (!order) order = u32_option_list_compare(a->labels, b->labels);
    if (!order) order = size_size_pair_list_compare(a->patches, b->patches);
    return order ? order : asm_expansion_list_compare(a->expansions, b->expansions);
}
struct builder_face builder_face_clone(struct builder_face x) {
    return x;
}
bool builder_face_equal(struct builder_face a, struct builder_face b) {
    return slice_equal(a.source, b.source) && u16_x2_equal(&a.weight, &b.weight) && u16_x2_equal(&a.stretch, &b.stretch) && a.italic == b.italic;
}
int builder_face_compare(struct builder_face a, struct builder_face b) {
    int order = slice_compare(a.source, b.source);
    if (!order) order = u16_x2_compare(&a.weight, &b.weight);
    if (!order) order = u16_x2_compare(&a.stretch, &b.stretch);
    return order ? order : (a.italic > b.italic) - (a.italic < b.italic);
}
struct slice_str_id_map slice_str_id_map_clone(struct slice_str_id_map x) {
    struct slice_str_id_map copy = COPY(x);
    return copy;
}
bool slice_str_id_map_equal(struct slice_str_id_map a, struct slice_str_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && str_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_str_id_map_compare(struct slice_str_id_map a, struct slice_str_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = str_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_list_plan_code_map u8_list_plan_code_map_clone(struct u8_list_plan_code_map x) {
    struct u8_list_plan_code_map copy = COPY(x);
    EACH (item, copy) {
        item->key = u8_list_clone(item->key);
    }
    return copy;
}
bool u8_list_plan_code_map_equal(struct u8_list_plan_code_map a, struct u8_list_plan_code_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_list_equal(a.at[i].key, b.at[i].key) && plan_code_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u8_list_plan_code_map_compare(struct u8_list_plan_code_map a, struct u8_list_plan_code_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_list_compare(a.at[i].key, b.at[i].key);
        if (!order) order = plan_code_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct value_at_slice_pair_list value_at_slice_pair_list_clone(struct value_at_slice_pair_list x) {
    struct value_at_slice_pair_list copy = COPY(x);
    return copy;
}
bool value_at_slice_pair_list_equal(struct value_at_slice_pair_list a, struct value_at_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(value_at_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int value_at_slice_pair_list_compare(struct value_at_slice_pair_list a, struct value_at_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = value_at_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_clone(struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map x) {
    struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map copy = COPY(x);
    return copy;
}
bool type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_equal(struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map a, struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(type_kind_u32_option_u32_u32_str_id_u32_tuple_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_compare(struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map a, struct type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = type_kind_u32_option_u32_u32_str_id_u32_tuple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct str_id_list_u32_map str_id_list_u32_map_clone(struct str_id_list_u32_map x) {
    struct str_id_list_u32_map copy = COPY(x);
    EACH (item, copy) {
        item->key = str_id_list_clone(item->key);
    }
    return copy;
}
bool str_id_list_u32_map_equal(struct str_id_list_u32_map a, struct str_id_list_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(str_id_list_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int str_id_list_u32_map_compare(struct str_id_list_u32_map a, struct str_id_list_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = str_id_list_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct runs runs_clone(const struct runs *x) {
    struct runs copy = *x;
    copy.value = u64_u32_map_clone(copy.value);
    return copy;
}
bool runs_equal(const struct runs *a, const struct runs *b) {
    return u64_u32_map_equal(a->value, b->value);
}
int runs_compare(const struct runs *a, const struct runs *b) {
    return u64_u32_map_compare(a->value, b->value);
}
struct u8_list_asm_expansion_list_map u8_list_asm_expansion_list_map_clone(struct u8_list_asm_expansion_list_map x) {
    struct u8_list_asm_expansion_list_map copy = COPY(x);
    EACH (item, copy) {
        item->key = u8_list_clone(item->key);
        item->value = asm_expansion_list_clone(item->value);
    }
    return copy;
}
bool u8_list_asm_expansion_list_map_equal(struct u8_list_asm_expansion_list_map a, struct u8_list_asm_expansion_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_list_equal(a.at[i].key, b.at[i].key) && asm_expansion_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u8_list_asm_expansion_list_map_compare(struct u8_list_asm_expansion_list_map a, struct u8_list_asm_expansion_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_list_compare(a.at[i].key, b.at[i].key);
        if (!order) order = asm_expansion_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_builder plan_builder_clone(const struct plan_builder *x) {
    struct plan_builder copy = *x;
    copy.plan = plan_clone(&copy.plan);
    copy.interned = slice_str_id_map_clone(copy.interned);
    copy.bodies = u8_list_plan_code_map_clone(copy.bodies);
    copy.values = value_at_slice_pair_list_clone(copy.values);
    copy.types_by = type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_clone(copy.types_by);
    copy.enums_by = str_id_list_u32_map_clone(copy.enums_by);
    copy.args_by = runs_clone(&copy.args_by);
    copy.params_by = runs_clone(&copy.params_by);
    copy.expansions = u8_list_asm_expansion_list_map_clone(copy.expansions);
    return copy;
}
bool plan_builder_equal(const struct plan_builder *a, const struct plan_builder *b) {
    return plan_equal(&a->plan, &b->plan) && slice_str_id_map_equal(a->interned, b->interned) && u8_list_plan_code_map_equal(a->bodies, b->bodies) && value_at_slice_pair_list_equal(a->values, b->values) && type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_equal(a->types_by, b->types_by) && str_id_list_u32_map_equal(a->enums_by, b->enums_by) && a->types_indexed == b->types_indexed && runs_equal(&a->args_by, &b->args_by) && runs_equal(&a->params_by, &b->params_by) && u8_list_asm_expansion_list_map_equal(a->expansions, b->expansions);
}
int plan_builder_compare(const struct plan_builder *a, const struct plan_builder *b) {
    int order = plan_compare(&a->plan, &b->plan);
    if (!order) order = slice_str_id_map_compare(a->interned, b->interned);
    if (!order) order = u8_list_plan_code_map_compare(a->bodies, b->bodies);
    if (!order) order = value_at_slice_pair_list_compare(a->values, b->values);
    if (!order) order = type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_compare(a->types_by, b->types_by);
    if (!order) order = str_id_list_u32_map_compare(a->enums_by, b->enums_by);
    if (!order) order = (a->types_indexed > b->types_indexed) - (a->types_indexed < b->types_indexed);
    if (!order) order = runs_compare(&a->args_by, &b->args_by);
    if (!order) order = runs_compare(&a->params_by, &b->params_by);
    return order ? order : u8_list_asm_expansion_list_map_compare(a->expansions, b->expansions);
}
struct value_at value_at_clone(const struct value_at *x) {
    return *x;
}
bool value_at_equal(const struct value_at *a, const struct value_at *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case VALUE_AT_THEME:
        return a->theme == b->theme;
    case VALUE_AT_SLICE:
        return a->slice == b->slice;
    default:
        return true;
    }
}
int value_at_compare(const struct value_at *a, const struct value_at *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case VALUE_AT_THEME: {
        return (a->theme > b->theme) - (a->theme < b->theme);
    }
    case VALUE_AT_SLICE: {
        return (a->slice > b->slice) - (a->slice < b->slice);
    }
    default:
        return 0;
    }
}
struct body_hasher body_hasher_clone(const struct body_hasher *x) {
    return *x;
}
bool body_hasher_equal(const struct body_hasher *a, const struct body_hasher *b) {
    return a->value == b->value;
}
int body_hasher_compare(const struct body_hasher *a, const struct body_hasher *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct bytecode_instruction bytecode_instruction_clone(const struct bytecode_instruction *x) {
    return *x;
}
bool bytecode_instruction_equal(const struct bytecode_instruction *a, const struct bytecode_instruction *b) {
    return a->pc == b->pc && a->op == b->op && u64_x3_equal(&a->args, &b->args) && a->number == b->number;
}
int bytecode_instruction_compare(const struct bytecode_instruction *a, const struct bytecode_instruction *b) {
    int order = (a->pc > b->pc) - (a->pc < b->pc);
    if (!order) order = (a->op > b->op) - (a->op < b->op);
    if (!order) order = u64_x3_compare(&a->args, &b->args);
    return order ? order : (a->number > b->number) - (a->number < b->number);
}
struct bytecode_decode_error bytecode_decode_error_clone(struct bytecode_decode_error x) {
    return x;
}
bool bytecode_decode_error_equal(struct bytecode_decode_error a, struct bytecode_decode_error b) {
    return a.pc == b.pc;
}
int bytecode_decode_error_compare(struct bytecode_decode_error a, struct bytecode_decode_error b) {
    return (a.pc > b.pc) - (a.pc < b.pc);
}
struct page_projection page_projection_clone(struct page_projection x) {
    return x;
}
bool page_projection_equal(struct page_projection a, struct page_projection b) {
    return a.resource == b.resource && a.field == b.field && a.item == b.item && a.pc == b.pc;
}
int page_projection_compare(struct page_projection a, struct page_projection b) {
    int order = (a.resource > b.resource) - (a.resource < b.resource);
    if (!order) order = (a.field > b.field) - (a.field < b.field);
    if (!order) order = (a.item > b.item) - (a.item < b.item);
    return order ? order : (a.pc > b.pc) - (a.pc < b.pc);
}
struct detail detail_clone(struct detail x) {
    return x;
}
bool detail_equal(struct detail a, struct detail b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DETAIL_SCALAR:
        return a.scalar == b.scalar;
    case DETAIL_TYPED:
        return a.typed == b.typed;
    case DETAIL_BOUNDED:
        return a.bounded == b.bounded;
    case DETAIL_NESTED:
        return a.nested == b.nested;
    case DETAIL_LITERAL:
        return str_id_equal(a.literal, b.literal);
    case DETAIL_CHOICE:
        return a.choice == b.choice;
    case DETAIL_CONSTANT:
        return a.constant == b.constant;
    case DETAIL_UPPER:
        return a.upper == b.upper;
    case DETAIL_SOURCE:
        return a.source == b.source;
    default:
        return true;
    }
}
int detail_compare(struct detail a, struct detail b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DETAIL_SCALAR: {
        return (a.scalar > b.scalar) - (a.scalar < b.scalar);
    }
    case DETAIL_TYPED: {
        return (a.typed > b.typed) - (a.typed < b.typed);
    }
    case DETAIL_BOUNDED: {
        return (a.bounded > b.bounded) - (a.bounded < b.bounded);
    }
    case DETAIL_NESTED: {
        return (a.nested > b.nested) - (a.nested < b.nested);
    }
    case DETAIL_LITERAL: {
        return str_id_compare(a.literal, b.literal);
    }
    case DETAIL_CHOICE: {
        return (a.choice > b.choice) - (a.choice < b.choice);
    }
    case DETAIL_CONSTANT: {
        return (a.constant > b.constant) - (a.constant < b.constant);
    }
    case DETAIL_UPPER: {
        return (a.upper > b.upper) - (a.upper < b.upper);
    }
    case DETAIL_SOURCE: {
        return (a.source > b.source) - (a.source < b.source);
    }
    default:
        return 0;
    }
}
struct payload_list payload_list_clone(struct payload_list x) {
    struct payload_list copy = COPY(x);
    return copy;
}
bool payload_list_equal(struct payload_list a, struct payload_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(payload_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int payload_list_compare(struct payload_list a, struct payload_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = payload_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct detail_detail_pair_list detail_detail_pair_list_clone(struct detail_detail_pair_list x) {
    struct detail_detail_pair_list copy = COPY(x);
    return copy;
}
bool detail_detail_pair_list_equal(struct detail_detail_pair_list a, struct detail_detail_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(detail_detail_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int detail_detail_pair_list_compare(struct detail_detail_pair_list a, struct detail_detail_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = detail_detail_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stack_types stack_types_clone(const struct stack_types *x) {
    struct stack_types copy = *x;
    copy.nested = payload_list_clone(copy.nested);
    copy.choices = detail_detail_pair_list_clone(copy.choices);
    return copy;
}
bool stack_types_equal(const struct stack_types *a, const struct stack_types *b) {
    return payload_list_equal(a->nested, b->nested) && detail_detail_pair_list_equal(a->choices, b->choices);
}
int stack_types_compare(const struct stack_types *a, const struct stack_types *b) {
    int order = payload_list_compare(a->nested, b->nested);
    return order ? order : detail_detail_pair_list_compare(a->choices, b->choices);
}
struct type_kind_detail_pair type_kind_detail_pair_clone(struct type_kind_detail_pair x) {
    return x;
}
bool type_kind_detail_pair_equal(struct type_kind_detail_pair a, struct type_kind_detail_pair b) {
    return a.first == b.first && detail_equal(a.second, b.second);
}
int type_kind_detail_pair_compare(struct type_kind_detail_pair a, struct type_kind_detail_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : detail_compare(a.second, b.second);
}
struct payload payload_clone(const struct payload *x) {
    return *x;
}
bool payload_equal(const struct payload *a, const struct payload *b) {
    return type_kind_detail_pair_equal(a->element, b->element) && u32_option_equal(a->maximum, b->maximum) && u32_option_equal(a->flattened, b->flattened);
}
int payload_compare(const struct payload *a, const struct payload *b) {
    int order = type_kind_detail_pair_compare(a->element, b->element);
    if (!order) order = u32_option_compare(a->maximum, b->maximum);
    return order ? order : u32_option_compare(a->flattened, b->flattened);
}
struct prefix prefix_clone(const struct prefix *x) {
    return *x;
}
bool prefix_equal(const struct prefix *a, const struct prefix *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PREFIX_LOCAL:
        return a->local == b->local;
    default:
        return true;
    }
}
int prefix_compare(const struct prefix *a, const struct prefix *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PREFIX_LOCAL: {
        return (a->local > b->local) - (a->local < b->local);
    }
    default:
        return 0;
    }
}
struct type_kind_detail_pair_list type_kind_detail_pair_list_clone(struct type_kind_detail_pair_list x) {
    struct type_kind_detail_pair_list copy = COPY(x);
    return copy;
}
bool type_kind_detail_pair_list_equal(struct type_kind_detail_pair_list a, struct type_kind_detail_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(type_kind_detail_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int type_kind_detail_pair_list_compare(struct type_kind_detail_pair_list a, struct type_kind_detail_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = type_kind_detail_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct locals locals_clone(const struct locals *x) {
    struct locals copy = *x;
    copy.typed = type_kind_detail_pair_list_clone(copy.typed);
    return copy;
}
bool locals_equal(const struct locals *a, const struct locals *b) {
    return a->booleans == b->booleans && type_kind_detail_pair_list_equal(a->typed, b->typed);
}
int locals_compare(const struct locals *a, const struct locals *b) {
    int order = (a->booleans > b->booleans) - (a->booleans < b->booleans);
    return order ? order : type_kind_detail_pair_list_compare(a->typed, b->typed);
}
struct stack_branch stack_branch_clone(const struct stack_branch *x) {
    struct stack_branch copy = *x;
    copy.stack = type_kind_detail_pair_list_clone(copy.stack);
    copy.locals = locals_clone(&copy.locals);
    return copy;
}
struct stack_callback stack_callback_clone(const struct stack_callback *x) {
    struct stack_callback copy = *x;
    copy.stack = type_kind_detail_pair_list_clone(copy.stack);
    return copy;
}
bool stack_callback_equal(const struct stack_callback *a, const struct stack_callback *b) {
    return a->end == b->end && type_kind_detail_pair_list_equal(a->stack, b->stack) && a->locals == b->locals && detail_equal(a->input, b->input) && a->filter == b->filter && a->keys == b->keys;
}
int stack_callback_compare(const struct stack_callback *a, const struct stack_callback *b) {
    int order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = type_kind_detail_pair_list_compare(a->stack, b->stack);
    if (!order) order = (a->locals > b->locals) - (a->locals < b->locals);
    if (!order) order = detail_compare(a->input, b->input);
    if (!order) order = (a->filter > b->filter) - (a->filter < b->filter);
    return order ? order : (a->keys > b->keys) - (a->keys < b->keys);
}
struct stack_input stack_input_clone(const struct stack_input *x) {
    return *x;
}
bool stack_input_equal(const struct stack_input *a, const struct stack_input *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STACK_INPUT_DECLARED:
        return a->declared == b->declared;
    case STACK_INPUT_KNOWN:
        return type_kind_detail_pair_equal(a->known, b->known);
    default:
        return true;
    }
}
int stack_input_compare(const struct stack_input *a, const struct stack_input *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STACK_INPUT_DECLARED: {
        return (a->declared > b->declared) - (a->declared < b->declared);
    }
    case STACK_INPUT_KNOWN: {
        return type_kind_detail_pair_compare(a->known, b->known);
    }
    default:
        return 0;
    }
}
struct resume resume_clone(const struct resume *x) {
    struct resume copy = *x;
    copy.value = copy.value ? BOX(paused_clone(copy.value)) : nullptr;
    return copy;
}
bool resume_equal(const struct resume *a, const struct resume *b) {
    return (a->value == b->value || (a->value && b->value && paused_equal(a->value, b->value)));
}
int resume_compare(const struct resume *a, const struct resume *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : paused_compare(a->value, b->value));
}
struct stack_branch_list stack_branch_list_clone(struct stack_branch_list x) {
    struct stack_branch_list copy = COPY(x);
    EACH (item, copy) *item = stack_branch_clone(item);
    return copy;
}
bool stack_branch_list_equal(struct stack_branch_list a, struct stack_branch_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stack_branch_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stack_branch_list_compare(struct stack_branch_list a, struct stack_branch_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stack_branch_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stack_callback_list stack_callback_list_clone(struct stack_callback_list x) {
    struct stack_callback_list copy = COPY(x);
    EACH (item, copy) *item = stack_callback_clone(item);
    return copy;
}
bool stack_callback_list_equal(struct stack_callback_list a, struct stack_callback_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stack_callback_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stack_callback_list_compare(struct stack_callback_list a, struct stack_callback_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stack_callback_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct paused paused_clone(const struct paused *x) {
    struct paused copy = *x;
    copy.stack = type_kind_detail_pair_list_clone(copy.stack);
    copy.joins = stack_branch_list_clone(copy.joins);
    copy.locals = locals_clone(&copy.locals);
    copy.callbacks = stack_callback_list_clone(copy.callbacks);
    return copy;
}
bool paused_equal(const struct paused *a, const struct paused *b) {
    return a->mode == b->mode && a->pc == b->pc && type_kind_detail_pair_list_equal(a->stack, b->stack) && stack_branch_list_equal(a->joins, b->joins) && a->saved_values == b->saved_values && locals_equal(&a->locals, &b->locals) && stack_callback_list_equal(a->callbacks, b->callbacks);
}
int paused_compare(const struct paused *a, const struct paused *b) {
    int order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->pc > b->pc) - (a->pc < b->pc);
    if (!order) order = type_kind_detail_pair_list_compare(a->stack, b->stack);
    if (!order) order = stack_branch_list_compare(a->joins, b->joins);
    if (!order) order = (a->saved_values > b->saved_values) - (a->saved_values < b->saved_values);
    if (!order) order = locals_compare(&a->locals, &b->locals);
    return order ? order : stack_callback_list_compare(a->callbacks, b->callbacks);
}
struct bytes_reader bytes_reader_clone(const struct bytes_reader *x) {
    struct bytes_reader copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool bytes_reader_equal(const struct bytes_reader *a, const struct bytes_reader *b) {
    return u8_list_equal(a->bytes, b->bytes) && a->pos == b->pos;
}
int bytes_reader_compare(const struct bytes_reader *a, const struct bytes_reader *b) {
    int order = u8_list_compare(a->bytes, b->bytes);
    return order ? order : (a->pos > b->pos) - (a->pos < b->pos);
}
struct code_error code_error_clone(const struct code_error *x) {
    return *x;
}
bool code_error_equal(const struct code_error *a, const struct code_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CODE_ERROR_TRUNCATED:
        return a->truncated.pc == b->truncated.pc;
    case CODE_ERROR_UNKNOWN_OPCODE:
        return a->unknown_opcode.pc == b->unknown_opcode.pc && a->unknown_opcode.byte == b->unknown_opcode.byte;
    case CODE_ERROR_NON_FINITE:
        return a->non_finite.pc == b->non_finite.pc;
    case CODE_ERROR_BAD_INDEX:
        return a->bad_index.pc == b->bad_index.pc && slice_equal(a->bad_index.table, b->bad_index.table) && a->bad_index.index == b->bad_index.index;
    case CODE_ERROR_BAD_ENUM:
        return a->bad_enum.pc == b->bad_enum.pc && slice_equal(a->bad_enum.name, b->bad_enum.name) && a->bad_enum.value == b->bad_enum.value;
    case CODE_ERROR_BAD_JUMP:
        return a->bad_jump.pc == b->bad_jump.pc && a->bad_jump.target == b->bad_jump.target;
    default:
        return true;
    }
}
int code_error_compare(const struct code_error *a, const struct code_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CODE_ERROR_TRUNCATED: {
        return (a->truncated.pc > b->truncated.pc) - (a->truncated.pc < b->truncated.pc);
    }
    case CODE_ERROR_UNKNOWN_OPCODE: {
        int order = (a->unknown_opcode.pc > b->unknown_opcode.pc) - (a->unknown_opcode.pc < b->unknown_opcode.pc);
        return order ? order : (a->unknown_opcode.byte > b->unknown_opcode.byte) - (a->unknown_opcode.byte < b->unknown_opcode.byte);
    }
    case CODE_ERROR_NON_FINITE: {
        return (a->non_finite.pc > b->non_finite.pc) - (a->non_finite.pc < b->non_finite.pc);
    }
    case CODE_ERROR_BAD_INDEX: {
        int order = (a->bad_index.pc > b->bad_index.pc) - (a->bad_index.pc < b->bad_index.pc);
        if (!order) order = slice_compare(a->bad_index.table, b->bad_index.table);
        return order ? order : (a->bad_index.index > b->bad_index.index) - (a->bad_index.index < b->bad_index.index);
    }
    case CODE_ERROR_BAD_ENUM: {
        int order = (a->bad_enum.pc > b->bad_enum.pc) - (a->bad_enum.pc < b->bad_enum.pc);
        if (!order) order = slice_compare(a->bad_enum.name, b->bad_enum.name);
        return order ? order : (a->bad_enum.value > b->bad_enum.value) - (a->bad_enum.value < b->bad_enum.value);
    }
    case CODE_ERROR_BAD_JUMP: {
        int order = (a->bad_jump.pc > b->bad_jump.pc) - (a->bad_jump.pc < b->bad_jump.pc);
        return order ? order : (a->bad_jump.target > b->bad_jump.target) - (a->bad_jump.target < b->bad_jump.target);
    }
    default:
        return 0;
    }
}
struct plan_error plan_error_clone(const struct plan_error *x) {
    return *x;
}
bool plan_error_equal(const struct plan_error *a, const struct plan_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PLAN_ERROR_TRUNCATED:
        return a->truncated.needed == b->truncated.needed && a->truncated.available == b->truncated.available;
    case PLAN_ERROR_DERIVE_ORDER:
        return a->derive_order.row == b->derive_order.row && a->derive_order.dependency == b->derive_order.dependency;
    case PLAN_ERROR_WRONG_SURFACE:
        return slice_equal(a->wrong_surface.plan, b->wrong_surface.plan) && slice_equal(a->wrong_surface.host, b->wrong_surface.host);
    case PLAN_ERROR_UNSUPPORTED_VERSION:
        return a->unsupported_version == b->unsupported_version;
    case PLAN_ERROR_FORMAT_DIGEST_MISMATCH:
        return a->format_digest_mismatch.expected == b->format_digest_mismatch.expected && a->format_digest_mismatch.actual == b->format_digest_mismatch.actual;
    case PLAN_ERROR_UNADMITTED_TABLE:
        return a->unadmitted_table.id == b->unadmitted_table.id && slice_equal(a->unadmitted_table.table, b->unadmitted_table.table);
    case PLAN_ERROR_TABLE_DIGEST_MISMATCH:
        return slice_equal(a->table_digest_mismatch.table, b->table_digest_mismatch.table) && a->table_digest_mismatch.expected == b->table_digest_mismatch.expected && a->table_digest_mismatch.actual == b->table_digest_mismatch.actual;
    case PLAN_ERROR_BAD_COUNT:
        return a->bad_count == b->bad_count;
    case PLAN_ERROR_TRAILING_BYTES:
        return a->trailing_bytes == b->trailing_bytes;
    case PLAN_ERROR_UNKNOWN_ENUM:
        return slice_equal(a->unknown_enum.table, b->unknown_enum.table) && slice_equal(a->unknown_enum.field, b->unknown_enum.field) && a->unknown_enum.value == b->unknown_enum.value;
    case PLAN_ERROR_BAD_REFERENCE:
        return slice_equal(a->bad_reference.table, b->bad_reference.table) && a->bad_reference.row == b->bad_reference.row && slice_equal(a->bad_reference.field, b->bad_reference.field);
    case PLAN_ERROR_BAD_CODE:
        return slice_equal(a->bad_code.table, b->bad_code.table) && a->bad_code.row == b->bad_code.row && slice_equal(a->bad_code.field, b->bad_code.field) && code_error_equal(&a->bad_code.error, &b->bad_code.error);
    case PLAN_ERROR_UNKNOWN_VALUE_TAG:
        return a->unknown_value_tag == b->unknown_value_tag;
    case PLAN_ERROR_REGION_ARMS:
        return a->region_arms.region == b->region_arms.region && a->region_arms.kind == b->region_arms.kind && a->region_arms.arms == b->region_arms.arms;
    case PLAN_ERROR_ARM_OWNER:
        return a->arm_owner.arm == b->arm_owner.arm;
    case PLAN_ERROR_TIMER_WAIT:
        return a->timer_wait.timer == b->timer_wait.timer;
    case PLAN_ERROR_ZERO_INTERVAL:
        return a->zero_interval.timer == b->zero_interval.timer;
    case PLAN_ERROR_FRAME_TIMER:
        return a->frame_timer.timer == b->frame_timer.timer;
    case PLAN_ERROR_TIMER_DELAY:
        return a->timer_delay.timer == b->timer_delay.timer;
    case PLAN_ERROR_MUTATION_SLOT_OWNED:
        return a->mutation_slot_owned.mutation == b->mutation_slot_owned.mutation && a->mutation_slot_owned.slot == b->mutation_slot_owned.slot;
    case PLAN_ERROR_MUTATION_SLOT_TYPE:
        return a->mutation_slot_type.mutation == b->mutation_slot_type.mutation && a->mutation_slot_type.slot == b->mutation_slot_type.slot;
    case PLAN_ERROR_FACE_WEIGHT:
        return a->face_weight.face == b->face_weight.face && a->face_weight.weight == b->face_weight.weight;
    case PLAN_ERROR_FACE_STRETCH:
        return a->face_stretch.face == b->face_stretch.face;
    case PLAN_ERROR_FACE_SOURCE:
        return a->face_source.face == b->face_source.face;
    case PLAN_ERROR_DUPLICATE_FACE:
        return a->duplicate_face.family == b->duplicate_face.family && a->duplicate_face.face == b->duplicate_face.face && a->duplicate_face.weight == b->duplicate_face.weight && a->duplicate_face.italic == b->duplicate_face.italic;
    case PLAN_ERROR_STACK_MEMBERS:
        return a->stack_members.stack == b->stack_members.stack && a->stack_members.members == b->stack_members.members;
    case PLAN_ERROR_STACK_MEMBER:
        return a->stack_member.member == b->stack_member.member;
    case PLAN_ERROR_TOO_MANY_STACKS:
        return a->too_many_stacks == b->too_many_stacks;
    case PLAN_ERROR_SITE_TOO_DEEP:
        return slice_equal(a->site_too_deep.table, b->site_too_deep.table) && a->site_too_deep.row == b->site_too_deep.row;
    case PLAN_ERROR_TYPE_CYCLE:
        return a->type_cycle.ty == b->type_cycle.ty;
    default:
        return true;
    }
}
int plan_error_compare(const struct plan_error *a, const struct plan_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PLAN_ERROR_TRUNCATED: {
        int order = (a->truncated.needed > b->truncated.needed) - (a->truncated.needed < b->truncated.needed);
        return order ? order : (a->truncated.available > b->truncated.available) - (a->truncated.available < b->truncated.available);
    }
    case PLAN_ERROR_DERIVE_ORDER: {
        int order = (a->derive_order.row > b->derive_order.row) - (a->derive_order.row < b->derive_order.row);
        return order ? order : (a->derive_order.dependency > b->derive_order.dependency) - (a->derive_order.dependency < b->derive_order.dependency);
    }
    case PLAN_ERROR_WRONG_SURFACE: {
        int order = slice_compare(a->wrong_surface.plan, b->wrong_surface.plan);
        return order ? order : slice_compare(a->wrong_surface.host, b->wrong_surface.host);
    }
    case PLAN_ERROR_UNSUPPORTED_VERSION: {
        return (a->unsupported_version > b->unsupported_version) - (a->unsupported_version < b->unsupported_version);
    }
    case PLAN_ERROR_FORMAT_DIGEST_MISMATCH: {
        int order = (a->format_digest_mismatch.expected > b->format_digest_mismatch.expected) - (a->format_digest_mismatch.expected < b->format_digest_mismatch.expected);
        return order ? order : (a->format_digest_mismatch.actual > b->format_digest_mismatch.actual) - (a->format_digest_mismatch.actual < b->format_digest_mismatch.actual);
    }
    case PLAN_ERROR_UNADMITTED_TABLE: {
        int order = (a->unadmitted_table.id > b->unadmitted_table.id) - (a->unadmitted_table.id < b->unadmitted_table.id);
        return order ? order : slice_compare(a->unadmitted_table.table, b->unadmitted_table.table);
    }
    case PLAN_ERROR_TABLE_DIGEST_MISMATCH: {
        int order = slice_compare(a->table_digest_mismatch.table, b->table_digest_mismatch.table);
        if (!order) order = (a->table_digest_mismatch.expected > b->table_digest_mismatch.expected) - (a->table_digest_mismatch.expected < b->table_digest_mismatch.expected);
        return order ? order : (a->table_digest_mismatch.actual > b->table_digest_mismatch.actual) - (a->table_digest_mismatch.actual < b->table_digest_mismatch.actual);
    }
    case PLAN_ERROR_BAD_COUNT: {
        return (a->bad_count > b->bad_count) - (a->bad_count < b->bad_count);
    }
    case PLAN_ERROR_TRAILING_BYTES: {
        return (a->trailing_bytes > b->trailing_bytes) - (a->trailing_bytes < b->trailing_bytes);
    }
    case PLAN_ERROR_UNKNOWN_ENUM: {
        int order = slice_compare(a->unknown_enum.table, b->unknown_enum.table);
        if (!order) order = slice_compare(a->unknown_enum.field, b->unknown_enum.field);
        return order ? order : (a->unknown_enum.value > b->unknown_enum.value) - (a->unknown_enum.value < b->unknown_enum.value);
    }
    case PLAN_ERROR_BAD_REFERENCE: {
        int order = slice_compare(a->bad_reference.table, b->bad_reference.table);
        if (!order) order = (a->bad_reference.row > b->bad_reference.row) - (a->bad_reference.row < b->bad_reference.row);
        return order ? order : slice_compare(a->bad_reference.field, b->bad_reference.field);
    }
    case PLAN_ERROR_BAD_CODE: {
        int order = slice_compare(a->bad_code.table, b->bad_code.table);
        if (!order) order = (a->bad_code.row > b->bad_code.row) - (a->bad_code.row < b->bad_code.row);
        if (!order) order = slice_compare(a->bad_code.field, b->bad_code.field);
        return order ? order : code_error_compare(&a->bad_code.error, &b->bad_code.error);
    }
    case PLAN_ERROR_UNKNOWN_VALUE_TAG: {
        return (a->unknown_value_tag > b->unknown_value_tag) - (a->unknown_value_tag < b->unknown_value_tag);
    }
    case PLAN_ERROR_REGION_ARMS: {
        int order = (a->region_arms.region > b->region_arms.region) - (a->region_arms.region < b->region_arms.region);
        if (!order) order = (a->region_arms.kind > b->region_arms.kind) - (a->region_arms.kind < b->region_arms.kind);
        return order ? order : (a->region_arms.arms > b->region_arms.arms) - (a->region_arms.arms < b->region_arms.arms);
    }
    case PLAN_ERROR_ARM_OWNER: {
        return (a->arm_owner.arm > b->arm_owner.arm) - (a->arm_owner.arm < b->arm_owner.arm);
    }
    case PLAN_ERROR_TIMER_WAIT: {
        return (a->timer_wait.timer > b->timer_wait.timer) - (a->timer_wait.timer < b->timer_wait.timer);
    }
    case PLAN_ERROR_ZERO_INTERVAL: {
        return (a->zero_interval.timer > b->zero_interval.timer) - (a->zero_interval.timer < b->zero_interval.timer);
    }
    case PLAN_ERROR_FRAME_TIMER: {
        return (a->frame_timer.timer > b->frame_timer.timer) - (a->frame_timer.timer < b->frame_timer.timer);
    }
    case PLAN_ERROR_TIMER_DELAY: {
        return (a->timer_delay.timer > b->timer_delay.timer) - (a->timer_delay.timer < b->timer_delay.timer);
    }
    case PLAN_ERROR_MUTATION_SLOT_OWNED: {
        int order = (a->mutation_slot_owned.mutation > b->mutation_slot_owned.mutation) - (a->mutation_slot_owned.mutation < b->mutation_slot_owned.mutation);
        return order ? order : (a->mutation_slot_owned.slot > b->mutation_slot_owned.slot) - (a->mutation_slot_owned.slot < b->mutation_slot_owned.slot);
    }
    case PLAN_ERROR_MUTATION_SLOT_TYPE: {
        int order = (a->mutation_slot_type.mutation > b->mutation_slot_type.mutation) - (a->mutation_slot_type.mutation < b->mutation_slot_type.mutation);
        return order ? order : (a->mutation_slot_type.slot > b->mutation_slot_type.slot) - (a->mutation_slot_type.slot < b->mutation_slot_type.slot);
    }
    case PLAN_ERROR_FACE_WEIGHT: {
        int order = (a->face_weight.face > b->face_weight.face) - (a->face_weight.face < b->face_weight.face);
        return order ? order : (a->face_weight.weight > b->face_weight.weight) - (a->face_weight.weight < b->face_weight.weight);
    }
    case PLAN_ERROR_FACE_STRETCH: {
        return (a->face_stretch.face > b->face_stretch.face) - (a->face_stretch.face < b->face_stretch.face);
    }
    case PLAN_ERROR_FACE_SOURCE: {
        return (a->face_source.face > b->face_source.face) - (a->face_source.face < b->face_source.face);
    }
    case PLAN_ERROR_DUPLICATE_FACE: {
        int order = (a->duplicate_face.family > b->duplicate_face.family) - (a->duplicate_face.family < b->duplicate_face.family);
        if (!order) order = (a->duplicate_face.face > b->duplicate_face.face) - (a->duplicate_face.face < b->duplicate_face.face);
        if (!order) order = (a->duplicate_face.weight > b->duplicate_face.weight) - (a->duplicate_face.weight < b->duplicate_face.weight);
        return order ? order : (a->duplicate_face.italic > b->duplicate_face.italic) - (a->duplicate_face.italic < b->duplicate_face.italic);
    }
    case PLAN_ERROR_STACK_MEMBERS: {
        int order = (a->stack_members.stack > b->stack_members.stack) - (a->stack_members.stack < b->stack_members.stack);
        return order ? order : (a->stack_members.members > b->stack_members.members) - (a->stack_members.members < b->stack_members.members);
    }
    case PLAN_ERROR_STACK_MEMBER: {
        return (a->stack_member.member > b->stack_member.member) - (a->stack_member.member < b->stack_member.member);
    }
    case PLAN_ERROR_TOO_MANY_STACKS: {
        return (a->too_many_stacks > b->too_many_stacks) - (a->too_many_stacks < b->too_many_stacks);
    }
    case PLAN_ERROR_SITE_TOO_DEEP: {
        int order = slice_compare(a->site_too_deep.table, b->site_too_deep.table);
        return order ? order : (a->site_too_deep.row > b->site_too_deep.row) - (a->site_too_deep.row < b->site_too_deep.row);
    }
    case PLAN_ERROR_TYPE_CYCLE: {
        return (a->type_cycle.ty > b->type_cycle.ty) - (a->type_cycle.ty < b->type_cycle.ty);
    }
    default:
        return 0;
    }
}
struct plan_error_option plan_error_option_clone(struct plan_error_option x) {
    return x;
}
bool plan_error_option_equal(struct plan_error_option a, struct plan_error_option b) {
    return a.some == b.some && (!a.some || plan_error_equal(&a.value, &b.value));
}
int plan_error_option_compare(struct plan_error_option a, struct plan_error_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_error_compare(&a.value, &b.value);
}
struct sticky sticky_clone(const struct sticky *x) {
    struct sticky copy = *x;
    copy.r = bytes_reader_clone(&copy.r);
    return copy;
}
bool sticky_equal(const struct sticky *a, const struct sticky *b) {
    return bytes_reader_equal(&a->r, &b->r) && plan_error_option_equal(a->error, b->error);
}
int sticky_compare(const struct sticky *a, const struct sticky *b) {
    int order = bytes_reader_compare(&a->r, &b->r);
    return order ? order : plan_error_option_compare(a->error, b->error);
}
struct code_pool_storage code_pool_storage_clone(const struct code_pool_storage *x) {
    struct code_pool_storage copy = *x;
    switch (copy.kind) {
    case CODE_POOL_STORAGE_FLAT:
        copy.flat = u8_list_clone(copy.flat);
        break;
    default:
        break;
    }
    return copy;
}
bool code_pool_storage_equal(const struct code_pool_storage *a, const struct code_pool_storage *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CODE_POOL_STORAGE_FLAT:
        return u8_list_equal(a->flat, b->flat);
    case CODE_POOL_STORAGE_PAGED:
        return a->paged == b->paged;
    default:
        return true;
    }
}
int code_pool_storage_compare(const struct code_pool_storage *a, const struct code_pool_storage *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CODE_POOL_STORAGE_FLAT: {
        return u8_list_compare(a->flat, b->flat);
    }
    case CODE_POOL_STORAGE_PAGED: {
        return 0;
    }
    default:
        return 0;
    }
}
struct code_pool code_pool_clone(const struct code_pool *x) {
    struct code_pool copy = *x;
    copy.value = code_pool_storage_clone(&copy.value);
    return copy;
}
bool code_pool_equal(const struct code_pool *a, const struct code_pool *b) {
    return code_pool_storage_equal(&a->value, &b->value);
}
int code_pool_compare(const struct code_pool *a, const struct code_pool *b) {
    return code_pool_storage_compare(&a->value, &b->value);
}
struct code_reader code_reader_clone(const struct code_reader *x) {
    struct code_reader copy = *x;
    switch (copy.kind) {
    case CODE_READER_FLAT:
        copy.flat = u8_list_clone(copy.flat);
        break;
    case CODE_READER_PAGED:
        copy.paged.held = size_u8_list_pair_option_clone(copy.paged.held);
        break;
    default:
        break;
    }
    return copy;
}
bool code_reader_equal(const struct code_reader *a, const struct code_reader *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CODE_READER_FLAT:
        return u8_list_equal(a->flat, b->flat);
    case CODE_READER_PAGED:
        return a->paged.pages == b->paged.pages && size_u8_list_pair_option_equal(a->paged.held, b->paged.held);
    default:
        return true;
    }
}
int code_reader_compare(const struct code_reader *a, const struct code_reader *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CODE_READER_FLAT: {
        return u8_list_compare(a->flat, b->flat);
    }
    case CODE_READER_PAGED: {
        int order = 0;
        return order ? order : size_u8_list_pair_option_compare(a->paged.held, b->paged.held);
    }
    default:
        return 0;
    }
}
struct slice_inner slice_inner_clone(const struct slice_inner *x) {
    struct slice_inner copy = *x;
    switch (copy.kind) {
    case SLICE_INNER_BORROWED:
        copy.borrowed = u8_list_clone(copy.borrowed);
        break;
    case SLICE_INNER_PAGE:
        copy.page.page = u8_list_clone(copy.page.page);
        break;
    case SLICE_INNER_OWNED:
        copy.owned = u8_list_clone(copy.owned);
        break;
    default:
        break;
    }
    return copy;
}
bool slice_inner_equal(const struct slice_inner *a, const struct slice_inner *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SLICE_INNER_BORROWED:
        return u8_list_equal(a->borrowed, b->borrowed);
    case SLICE_INNER_PAGE:
        return u8_list_equal(a->page.page, b->page.page) && a->page.start == b->page.start && a->page.end == b->page.end;
    case SLICE_INNER_SHORT:
        return a->short_.len == b->short_.len && u8_x11_equal(&a->short_.bytes, &b->short_.bytes);
    case SLICE_INNER_OWNED:
        return u8_list_equal(a->owned, b->owned);
    default:
        return true;
    }
}
int slice_inner_compare(const struct slice_inner *a, const struct slice_inner *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SLICE_INNER_BORROWED: {
        return u8_list_compare(a->borrowed, b->borrowed);
    }
    case SLICE_INNER_PAGE: {
        int order = u8_list_compare(a->page.page, b->page.page);
        if (!order) order = (a->page.start > b->page.start) - (a->page.start < b->page.start);
        return order ? order : (a->page.end > b->page.end) - (a->page.end < b->page.end);
    }
    case SLICE_INNER_SHORT: {
        int order = (a->short_.len > b->short_.len) - (a->short_.len < b->short_.len);
        return order ? order : u8_x11_compare(&a->short_.bytes, &b->short_.bytes);
    }
    case SLICE_INNER_OWNED: {
        return u8_list_compare(a->owned, b->owned);
    }
    default:
        return 0;
    }
}
struct code_slice code_slice_clone(const struct code_slice *x) {
    struct code_slice copy = *x;
    copy.inner = slice_inner_clone(&copy.inner);
    return copy;
}
bool code_slice_equal(const struct code_slice *a, const struct code_slice *b) {
    return slice_inner_equal(&a->inner, &b->inner);
}
int code_slice_compare(const struct code_slice *a, const struct code_slice *b) {
    return slice_inner_compare(&a->inner, &b->inner);
}
struct short_ short__clone(struct short_ x) {
    return x;
}
bool short__equal(struct short_ a, struct short_ b) {
    return a.offset == b.offset && a.len == b.len && u8_x11_equal(&a.bytes, &b.bytes);
}
int short__compare(struct short_ a, struct short_ b) {
    int order = (a.offset > b.offset) - (a.offset < b.offset);
    if (!order) order = (a.len > b.len) - (a.len < b.len);
    return order ? order : u8_x11_compare(&a.bytes, &b.bytes);
}
struct short__list short__list_clone(struct short__list x) {
    struct short__list copy = COPY(x);
    return copy;
}
bool short__list_equal(struct short__list a, struct short__list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(short__equal(a.at[i], b.at[i]))) return false;
    return true;
}
int short__list_compare(struct short__list a, struct short__list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = short__compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct short_bodies short_bodies_clone(const struct short_bodies *x) {
    struct short_bodies copy = *x;
    copy.table = short__list_clone(copy.table);
    return copy;
}
bool short_bodies_equal(const struct short_bodies *a, const struct short_bodies *b) {
    return short__list_equal(a->table, b->table) && a->used == b->used && a->limit == b->limit;
}
int short_bodies_compare(const struct short_bodies *a, const struct short_bodies *b) {
    int order = short__list_compare(a->table, b->table);
    if (!order) order = (a->used > b->used) - (a->used < b->used);
    return order ? order : (a->limit > b->limit) - (a->limit < b->limit);
}
struct page_cache page_cache_clone(const struct page_cache *x) {
    struct page_cache copy = *x;
    copy.slots = u8_list_option_x16_clone(&copy.slots);
    copy.short_ = short_bodies_clone(&copy.short_);
    return copy;
}
bool page_cache_equal(const struct page_cache *a, const struct page_cache *b) {
    return u32_x16_equal(&a->pages, &b->pages) && u64_x16_equal(&a->ticks, &b->ticks) && u8_list_option_x16_equal(&a->slots, &b->slots) && a->clock == b->clock && a->live_bytes == b->live_bytes && a->occupied == b->occupied && a->capacity == b->capacity && a->evicted == b->evicted && short_bodies_equal(&a->short_, &b->short_);
}
int page_cache_compare(const struct page_cache *a, const struct page_cache *b) {
    int order = u32_x16_compare(&a->pages, &b->pages);
    if (!order) order = u64_x16_compare(&a->ticks, &b->ticks);
    if (!order) order = u8_list_option_x16_compare(&a->slots, &b->slots);
    if (!order) order = (a->clock > b->clock) - (a->clock < b->clock);
    if (!order) order = (a->live_bytes > b->live_bytes) - (a->live_bytes < b->live_bytes);
    if (!order) order = (a->occupied > b->occupied) - (a->occupied < b->occupied);
    if (!order) order = (a->capacity > b->capacity) - (a->capacity < b->capacity);
    if (!order) order = (a->evicted > b->evicted) - (a->evicted < b->evicted);
    return order ? order : short_bodies_compare(&a->short_, &b->short_);
}
struct paged_code paged_code_clone(const struct paged_code *x) {
    struct paged_code copy = *x;
    copy.offsets = u32_list_clone(copy.offsets);
    copy.payload = u8_list_clone(copy.payload);
    copy.cache = page_cache_clone(&copy.cache);
    copy.materialized = u8_list_option_clone(copy.materialized);
    return copy;
}
bool paged_code_equal(const struct paged_code *a, const struct paged_code *b) {
    return a->len == b->len && u32_list_equal(a->offsets, b->offsets) && u8_list_equal(a->payload, b->payload) && page_cache_equal(&a->cache, &b->cache) && u8_list_option_equal(a->materialized, b->materialized);
}
int paged_code_compare(const struct paged_code *a, const struct paged_code *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = u32_list_compare(a->offsets, b->offsets);
    if (!order) order = u8_list_compare(a->payload, b->payload);
    if (!order) order = page_cache_compare(&a->cache, &b->cache);
    return order ? order : u8_list_option_compare(a->materialized, b->materialized);
}
struct origin_order origin_order_clone(const struct origin_order *x) {
    return *x;
}
bool origin_order_equal(const struct origin_order *a, const struct origin_order *b) {
    return a->field == b->field && a->descending == b->descending;
}
int origin_order_compare(const struct origin_order *a, const struct origin_order *b) {
    int order = (a->field > b->field) - (a->field < b->field);
    return order ? order : (a->descending > b->descending) - (a->descending < b->descending);
}
struct write_site write_site_clone(const struct write_site *x) {
    return *x;
}
bool write_site_equal(const struct write_site *a, const struct write_site *b) {
    return a->action == b->action && a->statement_offset == b->statement_offset && a->operation == b->operation && plan_code_equal(a->argument, b->argument) && u32_option_equal(a->result, b->result) && u32_option_equal(a->pending, b->pending);
}
int write_site_compare(const struct write_site *a, const struct write_site *b) {
    int order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = (a->statement_offset > b->statement_offset) - (a->statement_offset < b->statement_offset);
    if (!order) order = (a->operation > b->operation) - (a->operation < b->operation);
    if (!order) order = plan_code_compare(a->argument, b->argument);
    if (!order) order = u32_option_compare(a->result, b->result);
    return order ? order : u32_option_compare(a->pending, b->pending);
}
struct served_part served_part_clone(const struct served_part *x) {
    struct served_part copy = *x;
    copy.field_pointers = slice_list_clone(copy.field_pointers);
    return copy;
}
bool served_part_equal(const struct served_part *a, const struct served_part *b) {
    return a->source == b->source && u32_option_equal(a->second_key, b->second_key) && slice_list_equal(a->field_pointers, b->field_pointers);
}
int served_part_compare(const struct served_part *a, const struct served_part *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    if (!order) order = u32_option_compare(a->second_key, b->second_key);
    return order ? order : slice_list_compare(a->field_pointers, b->field_pointers);
}
struct write_site_list write_site_list_clone(struct write_site_list x) {
    struct write_site_list copy = write_site_list_read(x);
    copy.at = copied(x.at, x.count * sizeof *x.at);
    copy.room = x.count;
    return copy;
}
bool write_site_list_equal(struct write_site_list a, struct write_site_list b) {
    a = write_site_list_read(a);
    b = write_site_list_read(b);
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(write_site_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int write_site_list_compare(struct write_site_list a, struct write_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = write_site_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct served_part_option served_part_option_clone(struct served_part_option x) {
    struct served_part_option copy = x;
    if (copy.some) copy.value = served_part_clone(&copy.value);
    return copy;
}
bool served_part_option_equal(struct served_part_option a, struct served_part_option b) {
    return a.some == b.some && (!a.some || served_part_equal(&a.value, &b.value));
}
int served_part_option_compare(struct served_part_option a, struct served_part_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return served_part_compare(&a.value, &b.value);
}
struct collection_declaration collection_declaration_clone(const struct collection_declaration *x) {
    struct collection_declaration copy = *x;
    copy.order = u8_list_clone(copy.order);
    copy.sites = write_site_list_clone(copy.sites);
    copy.entities = slice_list_clone(copy.entities);
    copy.served = served_part_option_clone(copy.served);
    return copy;
}
bool collection_declaration_equal(const struct collection_declaration *a, const struct collection_declaration *b) {
    return slice_equal(a->name, b->name) && a->shape == b->shape && a->key == b->key && a->authority == b->authority && u8_list_equal(a->order, b->order) && a->region == b->region && a->pitch == b->pitch && a->pending == b->pending && a->current == b->current && a->failure == b->failure && write_site_list_equal(a->sites, b->sites) && slice_list_equal(a->entities, b->entities) && served_part_option_equal(a->served, b->served);
}
int collection_declaration_compare(const struct collection_declaration *a, const struct collection_declaration *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->shape > b->shape) - (a->shape < b->shape);
    if (!order) order = (a->key > b->key) - (a->key < b->key);
    if (!order) order = (a->authority > b->authority) - (a->authority < b->authority);
    if (!order) order = u8_list_compare(a->order, b->order);
    if (!order) order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = (a->pitch > b->pitch) - (a->pitch < b->pitch);
    if (!order) order = (a->pending > b->pending) - (a->pending < b->pending);
    if (!order) order = (a->current > b->current) - (a->current < b->current);
    if (!order) order = (a->failure > b->failure) - (a->failure < b->failure);
    if (!order) order = write_site_list_compare(a->sites, b->sites);
    if (!order) order = slice_list_compare(a->entities, b->entities);
    return order ? order : served_part_option_compare(a->served, b->served);
}
struct collection_refusal collection_refusal_clone(const struct collection_refusal *x) {
    return *x;
}
bool collection_refusal_equal(const struct collection_refusal *a, const struct collection_refusal *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COLLECTION_REFUSAL_ACCOUNT_FETCH:
        return slice_equal(a->account_fetch, b->account_fetch);
    case COLLECTION_REFUSAL_DECLARATION:
        return plan_error_equal(&a->declaration, &b->declaration);
    default:
        return true;
    }
}
int collection_refusal_compare(const struct collection_refusal *a, const struct collection_refusal *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COLLECTION_REFUSAL_ACCOUNT_FETCH: {
        return slice_compare(a->account_fetch, b->account_fetch);
    }
    case COLLECTION_REFUSAL_DECLARATION: {
        return plan_error_compare(&a->declaration, &b->declaration);
    }
    default:
        return 0;
    }
}
struct collection_error collection_error_clone(const struct collection_error *x) {
    return *x;
}
bool collection_error_equal(const struct collection_error *a, const struct collection_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COLLECTION_ERROR_FORMAT:
        return plan_error_equal(&a->format, &b->format);
    case COLLECTION_ERROR_COLLECTION:
        return slice_equal(a->collection.name, b->collection.name) && collection_refusal_equal(&a->collection.reason, &b->collection.reason);
    case COLLECTION_ERROR_PRODUCT_LINKS:
        return slice_equal(a->product_links.name, b->product_links.name);
    default:
        return true;
    }
}
int collection_error_compare(const struct collection_error *a, const struct collection_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COLLECTION_ERROR_FORMAT: {
        return plan_error_compare(&a->format, &b->format);
    }
    case COLLECTION_ERROR_COLLECTION: {
        int order = slice_compare(a->collection.name, b->collection.name);
        return order ? order : collection_refusal_compare(&a->collection.reason, &b->collection.reason);
    }
    case COLLECTION_ERROR_PRODUCT_LINKS: {
        return slice_compare(a->product_links.name, b->product_links.name);
    }
    default:
        return 0;
    }
}
struct account_partition account_partition_clone(struct account_partition x) {
    return x;
}
bool account_partition_equal(struct account_partition a, struct account_partition b) {
    return a.policy == b.policy;
}
int account_partition_compare(struct account_partition a, struct account_partition b) {
    return (a.policy > b.policy) - (a.policy < b.policy);
}
struct account_partition_option account_partition_option_clone(struct account_partition_option x) {
    return x;
}
bool account_partition_option_equal(struct account_partition_option a, struct account_partition_option b) {
    return a.some == b.some && (!a.some || account_partition_equal(a.value, b.value));
}
int account_partition_option_compare(struct account_partition_option a, struct account_partition_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return account_partition_compare(a.value, b.value);
}
struct classification classification_clone(const struct classification *x) {
    return *x;
}
bool classification_equal(const struct classification *a, const struct classification *b) {
    return a->answer == b->answer;
}
int classification_compare(const struct classification *a, const struct classification *b) {
    return (a->answer > b->answer) - (a->answer < b->answer);
}
struct collection_plan collection_plan_clone(const struct collection_plan *x) {
    struct collection_plan copy = *x;
    copy.plan = plan_clone(&copy.plan);
    copy.declaration = collection_declaration_clone(&copy.declaration);
    copy.paging = copy.paging ? BOX(*copy.paging) : nullptr;
    return copy;
}
int collection_plan_compare(const struct collection_plan *a, const struct collection_plan *b) {
    int order = plan_compare(&a->plan, &b->plan);
    if (!order) order = collection_declaration_compare(&a->declaration, &b->declaration);
    if (!order) order = account_partition_option_compare(a->account, b->account);
    if (!order) order = u32_bool_pair_option_compare(a->projected, b->projected);
    if (!order) order = (!a->paging || !b->paging ? !!a->paging - !!b->paging : paging_compare(a->paging, b->paging));
    return order ? order : classification_compare(&a->classification, &b->classification);
}
struct body_body body_body_clone(const struct body_body *x) {
    struct body_body copy = *x;
    copy.tables = u8_list_x79_clone(&copy.tables);
    copy.code = u8_list_clone(copy.code);
    return copy;
}
bool body_body_equal(const struct body_body *a, const struct body_body *b) {
    return u8_list_x79_equal(&a->tables, &b->tables) && u32_x3_equal(&a->header_slots, &b->header_slots) && u8_list_equal(a->code, b->code) && a->regions_at == b->regions_at;
}
int body_body_compare(const struct body_body *a, const struct body_body *b) {
    int order = u8_list_x79_compare(&a->tables, &b->tables);
    if (!order) order = u32_x3_compare(&a->header_slots, &b->header_slots);
    if (!order) order = u8_list_compare(a->code, b->code);
    return order ? order : (a->regions_at > b->regions_at) - (a->regions_at < b->regions_at);
}
struct paging paging_clone(const struct paging *x) {
    return *x;
}
bool paging_equal(const struct paging *a, const struct paging *b) {
    return a->next_kind == b->next_kind && slice_equal(a->cursor_pointer, b->cursor_pointer) && slice_equal(a->query_param, b->query_param) && a->max_pages == b->max_pages;
}
int paging_compare(const struct paging *a, const struct paging *b) {
    int order = (a->next_kind > b->next_kind) - (a->next_kind < b->next_kind);
    if (!order) order = slice_compare(a->cursor_pointer, b->cursor_pointer);
    if (!order) order = slice_compare(a->query_param, b->query_param);
    return order ? order : (a->max_pages > b->max_pages) - (a->max_pages < b->max_pages);
}
struct region_map region_map_clone(const struct region_map *x) {
    struct region_map copy = *x;
    switch (copy.kind) {
    case REGION_MAP_DENSE:
        copy.dense = u32_list_clone(copy.dense);
        break;
    case REGION_MAP_SPARSE:
        copy.sparse = u32_u32_pair_list_clone(copy.sparse);
        break;
    default:
        break;
    }
    return copy;
}
bool region_map_equal(const struct region_map *a, const struct region_map *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REGION_MAP_DENSE:
        return u32_list_equal(a->dense, b->dense);
    case REGION_MAP_SPARSE:
        return u32_u32_pair_list_equal(a->sparse, b->sparse);
    default:
        return true;
    }
}
int region_map_compare(const struct region_map *a, const struct region_map *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REGION_MAP_DENSE: {
        return u32_list_compare(a->dense, b->dense);
    }
    case REGION_MAP_SPARSE: {
        return u32_u32_pair_list_compare(a->sparse, b->sparse);
    }
    default:
        return 0;
    }
}
struct arm_key arm_key_clone(struct arm_key x) {
    return x;
}
bool arm_key_equal(struct arm_key a, struct arm_key b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ARM_KEY_NUMBER:
        return a.number == b.number;
    case ARM_KEY_CATEGORY:
        return slice_equal(a.category, b.category);
    case ARM_KEY_TEXT:
        return slice_equal(a.text, b.text);
    default:
        return true;
    }
}
int arm_key_compare(struct arm_key a, struct arm_key b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ARM_KEY_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case ARM_KEY_CATEGORY: {
        return slice_compare(a.category, b.category);
    }
    case ARM_KEY_TEXT: {
        return slice_compare(a.text, b.text);
    }
    default:
        return 0;
    }
}
struct arm_key_slice_pair_list arm_key_slice_pair_list_clone(struct arm_key_slice_pair_list x) {
    struct arm_key_slice_pair_list copy = COPY(x);
    return copy;
}
bool arm_key_slice_pair_list_equal(struct arm_key_slice_pair_list a, struct arm_key_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(arm_key_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int arm_key_slice_pair_list_compare(struct arm_key_slice_pair_list a, struct arm_key_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = arm_key_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i18n_message i18n_message_clone(const struct i18n_message *x) {
    struct i18n_message copy = *x;
    switch (copy.kind) {
    case I18N_MESSAGE_MATCH:
        copy.match.arms = arm_key_slice_pair_list_clone(copy.match.arms);
        break;
    default:
        break;
    }
    return copy;
}
bool i18n_message_equal(const struct i18n_message *a, const struct i18n_message *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case I18N_MESSAGE_SIMPLE:
        return slice_equal(a->simple, b->simple);
    case I18N_MESSAGE_MATCH:
        return slice_equal(a->match.selector, b->match.selector) && a->match.number == b->match.number && arm_key_slice_pair_list_equal(a->match.arms, b->match.arms);
    default:
        return true;
    }
}
int i18n_message_compare(const struct i18n_message *a, const struct i18n_message *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case I18N_MESSAGE_SIMPLE: {
        return slice_compare(a->simple, b->simple);
    }
    case I18N_MESSAGE_MATCH: {
        int order = slice_compare(a->match.selector, b->match.selector);
        if (!order) order = (a->match.number > b->match.number) - (a->match.number < b->match.number);
        return order ? order : arm_key_slice_pair_list_compare(a->match.arms, b->match.arms);
    }
    default:
        return 0;
    }
}
struct lending lending_clone(const struct lending *x) {
    struct lending copy = *x;
    switch (copy.kind) {
    case LENDING_ALL:
        copy.all = u8_list_clone(copy.all);
        break;
    case LENDING_POOLS:
        copy.pools = u8_list_clone(copy.pools);
        break;
    default:
        break;
    }
    return copy;
}
bool lending_equal(const struct lending *a, const struct lending *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LENDING_ALL:
        return u8_list_equal(a->all, b->all);
    case LENDING_POOLS:
        return u8_list_equal(a->pools, b->pools);
    default:
        return true;
    }
}
int lending_compare(const struct lending *a, const struct lending *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LENDING_ALL: {
        return u8_list_compare(a->all, b->all);
    }
    case LENDING_POOLS: {
        return u8_list_compare(a->pools, b->pools);
    }
    default:
        return 0;
    }
}
struct plan_input plan_input_clone(const struct plan_input *x) {
    struct plan_input copy = *x;
    copy.plan = SHARE(copy.plan);
    return copy;
}
bool plan_input_equal(const struct plan_input *a, const struct plan_input *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u128_option_equal(a->digest, b->digest);
}
int plan_input_compare(const struct plan_input *a, const struct plan_input *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    return order ? order : u128_option_compare(a->digest, b->digest);
}
struct plan_view plan_view_clone(const struct plan_view *x) {
    return *x;
}
bool plan_view_equal(const struct plan_view *a, const struct plan_view *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u128_option_equal(a->digest, b->digest);
}
int plan_view_compare(const struct plan_view *a, const struct plan_view *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    return order ? order : u128_option_compare(a->digest, b->digest);
}
struct tables tables_clone(struct tables x) {
    return x;
}
bool tables_equal(struct tables a, struct tables b) {
    return a.components == b.components && a.paginated == b.paginated && a.functions == b.functions && a.failures == b.failures && a.refusals == b.refusals && a.lives == b.lives && a.timeouts == b.timeouts && a.timer_delays == b.timer_delays && a.field_defaults == b.field_defaults;
}
int tables_compare(struct tables a, struct tables b) {
    int order = (a.components > b.components) - (a.components < b.components);
    if (!order) order = (a.paginated > b.paginated) - (a.paginated < b.paginated);
    if (!order) order = (a.functions > b.functions) - (a.functions < b.functions);
    if (!order) order = (a.failures > b.failures) - (a.failures < b.failures);
    if (!order) order = (a.refusals > b.refusals) - (a.refusals < b.refusals);
    if (!order) order = (a.lives > b.lives) - (a.lives < b.lives);
    if (!order) order = (a.timeouts > b.timeouts) - (a.timeouts < b.timeouts);
    if (!order) order = (a.timer_delays > b.timer_delays) - (a.timer_delays < b.timer_delays);
    return order ? order : (a.field_defaults > b.field_defaults) - (a.field_defaults < b.field_defaults);
}
struct plan_value_list plan_value_list_clone(struct plan_value_list x) {
    struct plan_value_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_clone(item);
    return copy;
}
bool plan_value_list_equal(struct plan_value_list a, struct plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plan_value_list_compare(struct plan_value_list a, struct plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value plan_value_clone(const struct plan_value *x) {
    struct plan_value copy = *x;
    switch (copy.kind) {
    case PLAN_VALUE_OPTION:
        copy.option = SHARE(copy.option);
        break;
    case PLAN_VALUE_LIST:
        copy.list = plan_value_list_clone(copy.list);
        break;
    case PLAN_VALUE_RECORD:
        copy.record = plan_value_list_clone(copy.record);
        break;
    default:
        break;
    }
    return copy;
}
int plan_value_compare(const struct plan_value *a, const struct plan_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PLAN_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case PLAN_VALUE_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case PLAN_VALUE_STR: {
        return slice_compare(a->str, b->str);
    }
    case PLAN_VALUE_OPTION: {
        return (!a->option || !b->option ? !!a->option - !!b->option : plan_value_compare(a->option, b->option));
    }
    case PLAN_VALUE_LIST: {
        return plan_value_list_compare(a->list, b->list);
    }
    case PLAN_VALUE_RECORD: {
        return plan_value_list_compare(a->record, b->record);
    }
    default:
        return 0;
    }
}
struct slice_launch_set_launch_pair_list slice_launch_set_launch_pair_list_clone(struct slice_launch_set_launch_pair_list x) {
    struct slice_launch_set_launch_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_launch_set_launch_pair_clone(item);
    return copy;
}
bool slice_launch_set_launch_pair_list_equal(struct slice_launch_set_launch_pair_list a, struct slice_launch_set_launch_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_launch_set_launch_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_launch_set_launch_pair_list_compare(struct slice_launch_set_launch_pair_list a, struct slice_launch_set_launch_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_launch_set_launch_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct launch_set_launch launch_set_launch_clone(const struct launch_set_launch *x) {
    struct launch_set_launch copy = *x;
    switch (copy.kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        copy.literal = plan_value_clone(&copy.literal);
        break;
    case LAUNCH_SET_LAUNCH_EQ:
        copy.eq.left = copy.eq.left ? BOX(launch_set_launch_clone(copy.eq.left)) : nullptr;
        copy.eq.right = copy.eq.right ? BOX(launch_set_launch_clone(copy.eq.right)) : nullptr;
        break;
    case LAUNCH_SET_LAUNCH_NOT:
        copy.not = copy.not ? BOX(launch_set_launch_clone(copy.not)) : nullptr;
        break;
    case LAUNCH_SET_LAUNCH_IF:
        copy.if_.condition = copy.if_.condition ? BOX(launch_set_launch_clone(copy.if_.condition)) : nullptr;
        copy.if_.yes = copy.if_.yes ? BOX(launch_set_launch_clone(copy.if_.yes)) : nullptr;
        copy.if_.no = copy.if_.no ? BOX(launch_set_launch_clone(copy.if_.no)) : nullptr;
        break;
    case LAUNCH_SET_LAUNCH_RECORD:
        copy.record = slice_launch_set_launch_pair_list_clone(copy.record);
        break;
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        copy.opt_some = copy.opt_some ? BOX(launch_set_launch_clone(copy.opt_some)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool launch_set_launch_equal(const struct launch_set_launch *a, const struct launch_set_launch *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        return plan_value_equal(&a->literal, &b->literal);
    case LAUNCH_SET_LAUNCH_PARAM:
        return a->param == b->param;
    case LAUNCH_SET_LAUNCH_QUERY:
        return slice_equal(a->query, b->query);
    case LAUNCH_SET_LAUNCH_EQ:
        return (a->eq.left == b->eq.left || (a->eq.left && b->eq.left && launch_set_launch_equal(a->eq.left, b->eq.left))) && (a->eq.right == b->eq.right || (a->eq.right && b->eq.right && launch_set_launch_equal(a->eq.right, b->eq.right)));
    case LAUNCH_SET_LAUNCH_NOT:
        return (a->not == b->not || (a->not && b->not && launch_set_launch_equal(a->not, b->not)));
    case LAUNCH_SET_LAUNCH_IF:
        return (a->if_.condition == b->if_.condition || (a->if_.condition && b->if_.condition && launch_set_launch_equal(a->if_.condition, b->if_.condition))) && (a->if_.yes == b->if_.yes || (a->if_.yes && b->if_.yes && launch_set_launch_equal(a->if_.yes, b->if_.yes))) && (a->if_.no == b->if_.no || (a->if_.no && b->if_.no && launch_set_launch_equal(a->if_.no, b->if_.no)));
    case LAUNCH_SET_LAUNCH_RECORD:
        return slice_launch_set_launch_pair_list_equal(a->record, b->record);
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        return (a->opt_some == b->opt_some || (a->opt_some && b->opt_some && launch_set_launch_equal(a->opt_some, b->opt_some)));
    default:
        return true;
    }
}
int launch_set_launch_compare(const struct launch_set_launch *a, const struct launch_set_launch *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL: {
        return plan_value_compare(&a->literal, &b->literal);
    }
    case LAUNCH_SET_LAUNCH_PARAM: {
        return (a->param > b->param) - (a->param < b->param);
    }
    case LAUNCH_SET_LAUNCH_QUERY: {
        return slice_compare(a->query, b->query);
    }
    case LAUNCH_SET_LAUNCH_EQ: {
        int order = (!a->eq.left || !b->eq.left ? !!a->eq.left - !!b->eq.left : launch_set_launch_compare(a->eq.left, b->eq.left));
        return order ? order : (!a->eq.right || !b->eq.right ? !!a->eq.right - !!b->eq.right : launch_set_launch_compare(a->eq.right, b->eq.right));
    }
    case LAUNCH_SET_LAUNCH_NOT: {
        return (!a->not || !b->not ? !!a->not - !!b->not : launch_set_launch_compare(a->not, b->not));
    }
    case LAUNCH_SET_LAUNCH_IF: {
        int order = (!a->if_.condition || !b->if_.condition ? !!a->if_.condition - !!b->if_.condition : launch_set_launch_compare(a->if_.condition, b->if_.condition));
        if (!order) order = (!a->if_.yes || !b->if_.yes ? !!a->if_.yes - !!b->if_.yes : launch_set_launch_compare(a->if_.yes, b->if_.yes));
        return order ? order : (!a->if_.no || !b->if_.no ? !!a->if_.no - !!b->if_.no : launch_set_launch_compare(a->if_.no, b->if_.no));
    }
    case LAUNCH_SET_LAUNCH_RECORD: {
        return slice_launch_set_launch_pair_list_compare(a->record, b->record);
    }
    case LAUNCH_SET_LAUNCH_OPT_SOME: {
        return (!a->opt_some || !b->opt_some ? !!a->opt_some - !!b->opt_some : launch_set_launch_compare(a->opt_some, b->opt_some));
    }
    default:
        return 0;
    }
}
struct launch_body_slice launch_body_slice_clone(const struct launch_body_slice *x) {
    return *x;
}
bool launch_body_slice_equal(const struct launch_body_slice *a, const struct launch_body_slice *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAUNCH_BODY_SLICE_GRAPHQL:
        return slice_equal(a->graphql, b->graphql);
    default:
        return true;
    }
}
int launch_body_slice_compare(const struct launch_body_slice *a, const struct launch_body_slice *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAUNCH_BODY_SLICE_GRAPHQL: {
        return slice_compare(a->graphql, b->graphql);
    }
    default:
        return 0;
    }
}
struct launch_row_slice launch_row_slice_clone(const struct launch_row_slice *x) {
    struct launch_row_slice copy = *x;
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    copy.gate = launch_set_launch_clone(&copy.gate);
    copy.args = slice_launch_set_launch_pair_list_clone(copy.args);
    return copy;
}
bool launch_row_slice_equal(const struct launch_row_slice *a, const struct launch_row_slice *b) {
    return slice_equal(a->resource, b->resource) && slice_equal(a->source, b->source) && slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_equal(a->origin, b->origin) && slice_slice_pair_list_equal(a->headers, b->headers) && launch_body_slice_equal(&a->body, &b->body) && launch_set_launch_equal(&a->gate, &b->gate) && slice_launch_set_launch_pair_list_equal(a->args, b->args);
}
int launch_row_slice_compare(const struct launch_row_slice *a, const struct launch_row_slice *b) {
    int order = slice_compare(a->resource, b->resource);
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_compare(a->origin, b->origin);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    if (!order) order = launch_body_slice_compare(&a->body, &b->body);
    if (!order) order = launch_set_launch_compare(&a->gate, &b->gate);
    return order ? order : slice_launch_set_launch_pair_list_compare(a->args, b->args);
}
struct launch_row_slice_list launch_row_slice_list_clone(struct launch_row_slice_list x) {
    struct launch_row_slice_list copy = COPY(x);
    EACH (item, copy) *item = launch_row_slice_clone(item);
    return copy;
}
bool launch_row_slice_list_equal(struct launch_row_slice_list a, struct launch_row_slice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(launch_row_slice_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int launch_row_slice_list_compare(struct launch_row_slice_list a, struct launch_row_slice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = launch_row_slice_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_launch_set_launch_option_triple_list slice_slice_launch_set_launch_option_triple_list_clone(struct slice_slice_launch_set_launch_option_triple_list x) {
    struct slice_slice_launch_set_launch_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_launch_set_launch_option_triple_clone(item);
    return copy;
}
bool slice_slice_launch_set_launch_option_triple_list_equal(struct slice_slice_launch_set_launch_option_triple_list a, struct slice_slice_launch_set_launch_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_launch_set_launch_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_launch_set_launch_option_triple_list_compare(struct slice_slice_launch_set_launch_option_triple_list a, struct slice_slice_launch_set_launch_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_launch_set_launch_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct launch_set_slice launch_set_slice_clone(const struct launch_set_slice *x) {
    struct launch_set_slice copy = *x;
    copy.rows = launch_row_slice_list_clone(copy.rows);
    copy.refused = slice_slice_launch_set_launch_option_triple_list_clone(copy.refused);
    return copy;
}
bool launch_set_slice_equal(const struct launch_set_slice *a, const struct launch_set_slice *b) {
    return launch_row_slice_list_equal(a->rows, b->rows) && slice_slice_launch_set_launch_option_triple_list_equal(a->refused, b->refused) && u32_x8_equal(&a->visits, &b->visits);
}
int launch_set_slice_compare(const struct launch_set_slice *a, const struct launch_set_slice *b) {
    int order = launch_row_slice_list_compare(a->rows, b->rows);
    if (!order) order = slice_slice_launch_set_launch_option_triple_list_compare(a->refused, b->refused);
    return order ? order : u32_x8_compare(&a->visits, &b->visits);
}
struct launch_set_reads launch_set_reads_clone(const struct launch_set_reads *x) {
    struct launch_set_reads copy = *x;
    copy.code = u8_list_clone(copy.code);
    return copy;
}
bool launch_set_reads_equal(const struct launch_set_reads *a, const struct launch_set_reads *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u8_list_equal(a->code, b->code) && u32_x8_equal(&a->visits, &b->visits) && u32_x3_equal(&a->spent, &b->spent);
}
int launch_set_reads_compare(const struct launch_set_reads *a, const struct launch_set_reads *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = u8_list_compare(a->code, b->code);
    if (!order) order = u32_x8_compare(&a->visits, &b->visits);
    return order ? order : u32_x3_compare(&a->spent, &b->spent);
}
struct str_id_list str_id_list_clone(struct str_id_list x) {
    struct str_id_list copy = COPY(x);
    return copy;
}
bool str_id_list_equal(struct str_id_list a, struct str_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(str_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int str_id_list_compare(struct str_id_list a, struct str_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = str_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct launch_set_index launch_set_index_clone(const struct launch_set_index *x) {
    struct launch_set_index copy = *x;
    copy.fetches = fetches_row_list_clone(copy.fetches);
    copy.sources = slice_size_pair_list_clone(copy.sources);
    copy.tokens = str_id_list_clone(copy.tokens);
    return copy;
}
bool launch_set_index_equal(const struct launch_set_index *a, const struct launch_set_index *b) {
    return fetches_row_list_equal(a->fetches, b->fetches) && slice_size_pair_list_equal(a->sources, b->sources) && str_id_list_equal(a->tokens, b->tokens);
}
int launch_set_index_compare(const struct launch_set_index *a, const struct launch_set_index *b) {
    int order = fetches_row_list_compare(a->fetches, b->fetches);
    if (!order) order = slice_size_pair_list_compare(a->sources, b->sources);
    return order ? order : str_id_list_compare(a->tokens, b->tokens);
}
struct abs abs_clone(const struct abs *x) {
    struct abs copy = *x;
    switch (copy.kind) {
    case ABS_TERM:
        copy.term = launch_set_launch_clone(&copy.term);
        break;
    default:
        break;
    }
    return copy;
}
bool abs_equal(const struct abs *a, const struct abs *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ABS_TERM:
        return launch_set_launch_equal(&a->term, &b->term);
    default:
        return true;
    }
}
int abs_compare(const struct abs *a, const struct abs *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ABS_TERM: {
        return launch_set_launch_compare(&a->term, &b->term);
    }
    default:
        return 0;
    }
}
struct abs_list abs_list_clone(struct abs_list x) {
    struct abs_list copy = COPY(x);
    EACH (item, copy) *item = abs_clone(item);
    return copy;
}
bool abs_list_equal(struct abs_list a, struct abs_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(abs_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int abs_list_compare(struct abs_list a, struct abs_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = abs_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct abs_bool_pair_list abs_bool_pair_list_clone(struct abs_bool_pair_list x) {
    struct abs_bool_pair_list copy = COPY(x);
    EACH (item, copy) *item = abs_bool_pair_clone(item);
    return copy;
}
bool abs_bool_pair_list_equal(struct abs_bool_pair_list a, struct abs_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(abs_bool_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int abs_bool_pair_list_compare(struct abs_bool_pair_list a, struct abs_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = abs_bool_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scratch scratch_clone(const struct scratch *x) {
    struct scratch copy = *x;
    copy.stack = abs_list_clone(copy.stack);
    copy.locals = abs_bool_pair_list_clone(copy.locals);
    return copy;
}
bool scratch_equal(const struct scratch *a, const struct scratch *b) {
    return abs_list_equal(a->stack, b->stack) && abs_bool_pair_list_equal(a->locals, b->locals);
}
int scratch_compare(const struct scratch *a, const struct scratch *b) {
    int order = abs_list_compare(a->stack, b->stack);
    return order ? order : abs_bool_pair_list_compare(a->locals, b->locals);
}
struct jump_checks jump_checks_clone(const struct jump_checks *x) {
    struct jump_checks copy = *x;
    copy.boundaries = u64_list_clone(copy.boundaries);
    copy.jumps = size_u32_pair_list_clone(copy.jumps);
    copy.bodies = size_size_pair_list_clone(copy.bodies);
    return copy;
}
bool jump_checks_equal(const struct jump_checks *a, const struct jump_checks *b) {
    return u64_list_equal(a->boundaries, b->boundaries) && size_u32_pair_list_equal(a->jumps, b->jumps) && size_size_pair_list_equal(a->bodies, b->bodies) && u64_x512_equal(&a->validated, &b->validated);
}
int jump_checks_compare(const struct jump_checks *a, const struct jump_checks *b) {
    int order = u64_list_compare(a->boundaries, b->boundaries);
    if (!order) order = size_u32_pair_list_compare(a->jumps, b->jumps);
    if (!order) order = size_size_pair_list_compare(a->bodies, b->bodies);
    return order ? order : u64_x512_compare(&a->validated, &b->validated);
}
struct page_page page_page_clone(struct page_page x) {
    return x;
}
bool page_page_equal(struct page_page a, struct page_page b) {
    return a.hidden == b.hidden && bool_option_equal(a.background, b.background) && a.on_line == b.on_line && a.can_share == b.can_share && a.can_share_files == b.can_share_files && a.can_share_pictures == b.can_share_pictures && a.can_open_files == b.can_open_files && a.iframe_partition == b.iframe_partition && a.has_focus == b.has_focus && a.navigation == b.navigation && a.frozen == b.frozen && a.persisted == b.persisted && a.restores == b.restores && a.gpu_tier == b.gpu_tier;
}
int page_page_compare(struct page_page a, struct page_page b) {
    int order = (a.hidden > b.hidden) - (a.hidden < b.hidden);
    if (!order) order = bool_option_compare(a.background, b.background);
    if (!order) order = (a.on_line > b.on_line) - (a.on_line < b.on_line);
    if (!order) order = (a.can_share > b.can_share) - (a.can_share < b.can_share);
    if (!order) order = (a.can_share_files > b.can_share_files) - (a.can_share_files < b.can_share_files);
    if (!order) order = (a.can_share_pictures > b.can_share_pictures) - (a.can_share_pictures < b.can_share_pictures);
    if (!order) order = (a.can_open_files > b.can_open_files) - (a.can_open_files < b.can_open_files);
    if (!order) order = (a.iframe_partition > b.iframe_partition) - (a.iframe_partition < b.iframe_partition);
    if (!order) order = (a.has_focus > b.has_focus) - (a.has_focus < b.has_focus);
    if (!order) order = (a.navigation > b.navigation) - (a.navigation < b.navigation);
    if (!order) order = (a.frozen > b.frozen) - (a.frozen < b.frozen);
    if (!order) order = (a.persisted > b.persisted) - (a.persisted < b.persisted);
    if (!order) order = (a.restores > b.restores) - (a.restores < b.restores);
    return order ? order : (a.gpu_tier > b.gpu_tier) - (a.gpu_tier < b.gpu_tier);
}
struct static_pool static_pool_clone(const struct static_pool *x) {
    struct static_pool copy = *x;
    copy.raw = u8_list_clone(copy.raw);
    copy.ends = u32_list_clone(copy.ends);
    copy.spans = slice_list_clone(copy.spans);
    copy.span_starts = u32_list_clone(copy.span_starts);
    copy.page_spans = u32_list_clone(copy.page_spans);
    return copy;
}
bool static_pool_equal(const struct static_pool *a, const struct static_pool *b) {
    return u8_list_equal(a->raw, b->raw) && u32_list_equal(a->ends, b->ends) && slice_list_equal(a->spans, b->spans) && u32_list_equal(a->span_starts, b->span_starts) && u32_list_equal(a->page_spans, b->page_spans);
}
int static_pool_compare(const struct static_pool *a, const struct static_pool *b) {
    int order = u8_list_compare(a->raw, b->raw);
    if (!order) order = u32_list_compare(a->ends, b->ends);
    if (!order) order = slice_list_compare(a->spans, b->spans);
    if (!order) order = u32_list_compare(a->span_starts, b->span_starts);
    return order ? order : u32_list_compare(a->page_spans, b->page_spans);
}
struct pool_pool pool_pool_clone(const struct pool_pool *x) {
    struct pool_pool copy = *x;
    switch (copy.kind) {
    case POOL_POOL_TEXT:
        copy.text.ends = u32_list_clone(copy.text.ends);
        break;
    case POOL_POOL_STATIC:
        copy.static_ = copy.static_ ? BOX(static_pool_clone(copy.static_)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool pool_pool_equal(const struct pool_pool *a, const struct pool_pool *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case POOL_POOL_TEXT:
        return slice_equal(a->text.text, b->text.text) && u32_list_equal(a->text.ends, b->text.ends);
    case POOL_POOL_STATIC:
        return (a->static_ == b->static_ || (a->static_ && b->static_ && static_pool_equal(a->static_, b->static_)));
    default:
        return true;
    }
}
int pool_pool_compare(const struct pool_pool *a, const struct pool_pool *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case POOL_POOL_TEXT: {
        int order = slice_compare(a->text.text, b->text.text);
        return order ? order : u32_list_compare(a->text.ends, b->text.ends);
    }
    case POOL_POOL_STATIC: {
        return (!a->static_ || !b->static_ ? !!a->static_ - !!b->static_ : static_pool_compare(a->static_, b->static_));
    }
    default:
        return 0;
    }
}
struct pool_strings pool_strings_clone(const struct pool_strings *x) {
    struct pool_strings copy = *x;
    copy.pool = pool_pool_clone(&copy.pool);
    copy.extra = slice_list_clone(copy.extra);
    return copy;
}
bool pool_strings_equal(const struct pool_strings *a, const struct pool_strings *b) {
    return pool_pool_equal(&a->pool, &b->pool) && slice_list_equal(a->extra, b->extra);
}
int pool_strings_compare(const struct pool_strings *a, const struct pool_strings *b) {
    int order = pool_pool_compare(&a->pool, &b->pool);
    return order ? order : slice_list_compare(a->extra, b->extra);
}
struct str str_clone(const struct str *x) {
    return *x;
}
bool str_equal(const struct str *a, const struct str *b) {
    return slice_equal(a->value, b->value);
}
int str_compare(const struct str *a, const struct str *b) {
    return slice_compare(a->value, b->value);
}
struct heap_str heap_str_clone(const struct heap_str *x) {
    return *x;
}
bool heap_str_equal(const struct heap_str *a, const struct heap_str *b) {
    return slice_equal(a->value, b->value);
}
int heap_str_compare(const struct heap_str *a, const struct heap_str *b) {
    return slice_compare(a->value, b->value);
}
struct inline_str inline_str_clone(struct inline_str x) {
    return x;
}
bool inline_str_equal(struct inline_str a, struct inline_str b) {
    return a.len == b.len && u8_x14_equal(&a.bytes, &b.bytes);
}
int inline_str_compare(struct inline_str a, struct inline_str b) {
    int order = (a.len > b.len) - (a.len < b.len);
    return order ? order : u8_x14_compare(&a.bytes, &b.bytes);
}
struct shared_items shared_items_clone(const struct shared_items *x) {
    return *x;
}
bool shared_items_equal(const struct shared_items *a, const struct shared_items *b) {
    return a->value == b->value;
}
int shared_items_compare(const struct shared_items *, const struct shared_items *) {
    return 0;
}
struct strings_piece strings_piece_clone(const struct strings_piece *x) {
    return *x;
}
bool strings_piece_equal(const struct strings_piece *a, const struct strings_piece *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STRINGS_PIECE_TEXT:
        return slice_equal(a->text, b->text);
    case STRINGS_PIECE_NAME:
        return slice_equal(a->name.name, b->name.name) && slice_equal(a->name.raw, b->name.raw);
    default:
        return true;
    }
}
int strings_piece_compare(const struct strings_piece *a, const struct strings_piece *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STRINGS_PIECE_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case STRINGS_PIECE_NAME: {
        int order = slice_compare(a->name.name, b->name.name);
        return order ? order : slice_compare(a->name.raw, b->name.raw);
    }
    default:
        return 0;
    }
}
struct value_strings value_strings_clone(const struct value_strings *x) {
    struct value_strings copy = *x;
    copy.slots = slice_option_list_clone(copy.slots);
    return copy;
}
bool value_strings_equal(const struct value_strings *a, const struct value_strings *b) {
    return slice_option_list_equal(a->slots, b->slots) && a->seen == b->seen;
}
int value_strings_compare(const struct value_strings *a, const struct value_strings *b) {
    int order = slice_option_list_compare(a->slots, b->slots);
    return order ? order : (a->seen > b->seen) - (a->seen < b->seen);
}
struct u64_plan_value_list_pair_option_list u64_plan_value_list_pair_option_list_clone(struct u64_plan_value_list_pair_option_list x) {
    struct u64_plan_value_list_pair_option_list copy = COPY(x);
    EACH (item, copy) *item = u64_plan_value_list_pair_option_clone((*item));
    return copy;
}
bool u64_plan_value_list_pair_option_list_equal(struct u64_plan_value_list_pair_option_list a, struct u64_plan_value_list_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_plan_value_list_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_plan_value_list_pair_option_list_compare(struct u64_plan_value_list_pair_option_list a, struct u64_plan_value_list_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_plan_value_list_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_list_option plan_value_list_option_clone(struct plan_value_list_option x) {
    struct plan_value_list_option copy = x;
    if (copy.some) copy.value = plan_value_list_clone(copy.value);
    return copy;
}
bool plan_value_list_option_equal(struct plan_value_list_option a, struct plan_value_list_option b) {
    return a.some == b.some && (!a.some || plan_value_list_equal(a.value, b.value));
}
int plan_value_list_option_compare(struct plan_value_list_option a, struct plan_value_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_list_compare(a.value, b.value);
}
struct objects objects_clone(const struct objects *x) {
    struct objects copy = *x;
    copy.slots = u64_plan_value_list_pair_option_list_clone(copy.slots);
    copy.empty_list = plan_value_list_option_clone(copy.empty_list);
    copy.empty_record = plan_value_list_option_clone(copy.empty_record);
    return copy;
}
bool objects_equal(const struct objects *a, const struct objects *b) {
    return u64_plan_value_list_pair_option_list_equal(a->slots, b->slots) && plan_value_list_option_equal(a->empty_list, b->empty_list) && plan_value_list_option_equal(a->empty_record, b->empty_record) && a->seen == b->seen;
}
int objects_compare(const struct objects *a, const struct objects *b) {
    int order = u64_plan_value_list_pair_option_list_compare(a->slots, b->slots);
    if (!order) order = plan_value_list_option_compare(a->empty_list, b->empty_list);
    if (!order) order = plan_value_list_option_compare(a->empty_record, b->empty_record);
    return order ? order : (a->seen > b->seen) - (a->seen < b->seen);
}
struct plan_value_shared_list plan_value_shared_list_clone(struct plan_value_shared_list x) {
    struct plan_value_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool plan_value_shared_list_equal(struct plan_value_shared_list a, struct plan_value_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && plan_value_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int plan_value_shared_list_compare(struct plan_value_shared_list a, struct plan_value_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : plan_value_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct options options_clone(const struct options *x) {
    struct options copy = *x;
    copy.slots = plan_value_shared_list_clone(copy.slots);
    return copy;
}
bool options_equal(const struct options *a, const struct options *b) {
    return plan_value_shared_list_equal(a->slots, b->slots) && a->seen == b->seen;
}
int options_compare(const struct options *a, const struct options *b) {
    int order = plan_value_shared_list_compare(a->slots, b->slots);
    return order ? order : (a->seen > b->seen) - (a->seen < b->seen);
}
struct value_pool value_pool_clone(const struct value_pool *x) {
    struct value_pool copy = *x;
    copy.strings = value_strings_clone(&copy.strings);
    copy.objects = objects_clone(&copy.objects);
    copy.options = options_clone(&copy.options);
    copy.stack = plan_value_list_clone(copy.stack);
    return copy;
}
bool value_pool_equal(const struct value_pool *a, const struct value_pool *b) {
    return value_strings_equal(&a->strings, &b->strings) && objects_equal(&a->objects, &b->objects) && options_equal(&a->options, &b->options) && plan_value_list_equal(a->stack, b->stack) && a->unique == b->unique;
}
int value_pool_compare(const struct value_pool *a, const struct value_pool *b) {
    int order = value_strings_compare(&a->strings, &b->strings);
    if (!order) order = objects_compare(&a->objects, &b->objects);
    if (!order) order = options_compare(&a->options, &b->options);
    if (!order) order = plan_value_list_compare(a->stack, b->stack);
    return order ? order : (a->unique > b->unique) - (a->unique < b->unique);
}
struct plan_value_option plan_value_option_clone(struct plan_value_option x) {
    struct plan_value_option copy = x;
    if (copy.some) copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool plan_value_option_equal(struct plan_value_option a, struct plan_value_option b) {
    return a.some == b.some && (!a.some || plan_value_equal(&a.value, &b.value));
}
int plan_value_option_compare(struct plan_value_option a, struct plan_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_compare(&a.value, &b.value);
}
struct size_plan_value_map size_plan_value_map_clone(struct size_plan_value_map x) {
    struct size_plan_value_map copy = COPY(x);
    EACH (item, copy) {
        item->value = plan_value_clone(&item->value);
    }
    return copy;
}
bool size_plan_value_map_equal(struct size_plan_value_map a, struct size_plan_value_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && plan_value_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_plan_value_map_compare(struct size_plan_value_map a, struct size_plan_value_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = plan_value_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_plan_code_bool_triple_list_list u32_option_plan_code_bool_triple_list_list_clone(struct u32_option_plan_code_bool_triple_list_list x) {
    struct u32_option_plan_code_bool_triple_list_list copy = COPY(x);
    EACH (item, copy) *item = u32_option_plan_code_bool_triple_list_clone((*item));
    return copy;
}
bool u32_option_plan_code_bool_triple_list_list_equal(struct u32_option_plan_code_bool_triple_list_list a, struct u32_option_plan_code_bool_triple_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_plan_code_bool_triple_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_option_plan_code_bool_triple_list_list_compare(struct u32_option_plan_code_bool_triple_list_list a, struct u32_option_plan_code_bool_triple_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_plan_code_bool_triple_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_plan_code_bool_triple_list u32_option_plan_code_bool_triple_list_clone(struct u32_option_plan_code_bool_triple_list x) {
    struct u32_option_plan_code_bool_triple_list copy = COPY(x);
    return copy;
}
bool u32_option_plan_code_bool_triple_list_equal(struct u32_option_plan_code_bool_triple_list a, struct u32_option_plan_code_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_plan_code_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_option_plan_code_bool_triple_list_compare(struct u32_option_plan_code_bool_triple_list a, struct u32_option_plan_code_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_plan_code_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_plan_code_bool_triple u32_option_plan_code_bool_triple_clone(struct u32_option_plan_code_bool_triple x) {
    return x;
}
bool u32_option_plan_code_bool_triple_equal(struct u32_option_plan_code_bool_triple a, struct u32_option_plan_code_bool_triple b) {
    return u32_option_equal(a.first, b.first) && plan_code_equal(a.second, b.second) && a.third == b.third;
}
int u32_option_plan_code_bool_triple_compare(struct u32_option_plan_code_bool_triple a, struct u32_option_plan_code_bool_triple b) {
    int order = u32_option_compare(a.first, b.first);
    if (!order) order = plan_code_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_u32_plan_value_list_triple u32_u32_plan_value_list_triple_clone(const struct u32_u32_plan_value_list_triple *x) {
    struct u32_u32_plan_value_list_triple copy = *x;
    copy.third = plan_value_list_clone(copy.third);
    return copy;
}
bool u32_u32_plan_value_list_triple_equal(const struct u32_u32_plan_value_list_triple *a, const struct u32_u32_plan_value_list_triple *b) {
    return a->first == b->first && a->second == b->second && plan_value_list_equal(a->third, b->third);
}
int u32_u32_plan_value_list_triple_compare(const struct u32_u32_plan_value_list_triple *a, const struct u32_u32_plan_value_list_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : plan_value_list_compare(a->third, b->third);
}
struct u32_u32_plan_value_list_triple_option u32_u32_plan_value_list_triple_option_clone(struct u32_u32_plan_value_list_triple_option x) {
    struct u32_u32_plan_value_list_triple_option copy = x;
    if (copy.some) copy.value = u32_u32_plan_value_list_triple_clone(&copy.value);
    return copy;
}
bool u32_u32_plan_value_list_triple_option_equal(struct u32_u32_plan_value_list_triple_option a, struct u32_u32_plan_value_list_triple_option b) {
    return a.some == b.some && (!a.some || u32_u32_plan_value_list_triple_equal(&a.value, &b.value));
}
int u32_u32_plan_value_list_triple_option_compare(struct u32_u32_plan_value_list_triple_option a, struct u32_u32_plan_value_list_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_plan_value_list_triple_compare(&a.value, &b.value);
}
struct str_id_option str_id_option_clone(struct str_id_option x) {
    return x;
}
bool str_id_option_equal(struct str_id_option a, struct str_id_option b) {
    return a.some == b.some && (!a.some || str_id_equal(a.value, b.value));
}
int str_id_option_compare(struct str_id_option a, struct str_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return str_id_compare(a.value, b.value);
}
struct u32_u16_pair_bindings_row_map u32_u16_pair_bindings_row_map_clone(struct u32_u16_pair_bindings_row_map x) {
    struct u32_u16_pair_bindings_row_map copy = COPY(x);
    return copy;
}
bool u32_u16_pair_bindings_row_map_equal(struct u32_u16_pair_bindings_row_map a, struct u32_u16_pair_bindings_row_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u16_pair_equal(a.at[i].key, b.at[i].key) && bindings_row_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u16_pair_bindings_row_map_compare(struct u32_u16_pair_bindings_row_map a, struct u32_u16_pair_bindings_row_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u16_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = bindings_row_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct page_page_option page_page_option_clone(struct page_page_option x) {
    return x;
}
bool page_page_option_equal(struct page_page_option a, struct page_page_option b) {
    return a.some == b.some && (!a.some || page_page_equal(a.value, b.value));
}
int page_page_option_compare(struct page_page_option a, struct page_page_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return page_page_compare(a.value, b.value);
}
struct size_plan_value_map_option size_plan_value_map_option_clone(struct size_plan_value_map_option x) {
    struct size_plan_value_map_option copy = x;
    if (copy.some) copy.value = size_plan_value_map_clone(copy.value);
    return copy;
}
bool size_plan_value_map_option_equal(struct size_plan_value_map_option a, struct size_plan_value_map_option b) {
    return a.some == b.some && (!a.some || size_plan_value_map_equal(a.value, b.value));
}
int size_plan_value_map_option_compare(struct size_plan_value_map_option a, struct size_plan_value_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_plan_value_map_compare(a.value, b.value);
}
struct u32_plan_value_pair_list u32_plan_value_pair_list_clone(struct u32_plan_value_pair_list x) {
    struct u32_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_plan_value_pair_clone(item);
    return copy;
}
bool u32_plan_value_pair_list_equal(struct u32_plan_value_pair_list a, struct u32_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_plan_value_pair_list_compare(struct u32_plan_value_pair_list a, struct u32_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_plan_value_pair u32_plan_value_pair_clone(const struct u32_plan_value_pair *x) {
    struct u32_plan_value_pair copy = *x;
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool u32_plan_value_pair_equal(const struct u32_plan_value_pair *a, const struct u32_plan_value_pair *b) {
    return a->first == b->first && plan_value_equal(&a->second, &b->second);
}
int u32_plan_value_pair_compare(const struct u32_plan_value_pair *a, const struct u32_plan_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct u32_plan_value_pair_option u32_plan_value_pair_option_clone(struct u32_plan_value_pair_option x) {
    struct u32_plan_value_pair_option copy = x;
    if (copy.some) copy.value = u32_plan_value_pair_clone(&copy.value);
    return copy;
}
bool u32_plan_value_pair_option_equal(struct u32_plan_value_pair_option a, struct u32_plan_value_pair_option b) {
    return a.some == b.some && (!a.some || u32_plan_value_pair_equal(&a.value, &b.value));
}
int u32_plan_value_pair_option_compare(struct u32_plan_value_pair_option a, struct u32_plan_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_plan_value_pair_compare(&a.value, &b.value);
}
struct size_plan_value_pair_list size_plan_value_pair_list_clone(struct size_plan_value_pair_list x) {
    struct size_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_plan_value_pair_clone(item);
    return copy;
}
bool size_plan_value_pair_list_equal(struct size_plan_value_pair_list a, struct size_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_plan_value_pair_list_compare(struct size_plan_value_pair_list a, struct size_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_plan_value_pair size_plan_value_pair_clone(const struct size_plan_value_pair *x) {
    struct size_plan_value_pair copy = *x;
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool size_plan_value_pair_equal(const struct size_plan_value_pair *a, const struct size_plan_value_pair *b) {
    return a->first == b->first && plan_value_equal(&a->second, &b->second);
}
int size_plan_value_pair_compare(const struct size_plan_value_pair *a, const struct size_plan_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct slice_u32_plan_value_map_map slice_u32_plan_value_map_map_clone(struct slice_u32_plan_value_map_map x) {
    struct slice_u32_plan_value_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_plan_value_map_clone(item->value);
    }
    return copy;
}
bool slice_u32_plan_value_map_map_equal(struct slice_u32_plan_value_map_map a, struct slice_u32_plan_value_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_plan_value_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u32_plan_value_map_map_compare(struct slice_u32_plan_value_map_map a, struct slice_u32_plan_value_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_plan_value_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_plan_value_map u32_plan_value_map_clone(struct u32_plan_value_map x) {
    struct u32_plan_value_map copy = COPY(x);
    EACH (item, copy) {
        item->value = plan_value_clone(&item->value);
    }
    return copy;
}
bool u32_plan_value_map_equal(struct u32_plan_value_map a, struct u32_plan_value_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && plan_value_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_plan_value_map_compare(struct u32_plan_value_map a, struct u32_plan_value_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = plan_value_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_plan_value_list_pair_list slice_plan_value_list_pair_list_clone(struct slice_plan_value_list_pair_list x) {
    struct slice_plan_value_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_plan_value_list_pair_clone(item);
    return copy;
}
bool slice_plan_value_list_pair_list_equal(struct slice_plan_value_list_pair_list a, struct slice_plan_value_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_plan_value_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_plan_value_list_pair_list_compare(struct slice_plan_value_list_pair_list a, struct slice_plan_value_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_plan_value_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_plan_value_list_pair slice_plan_value_list_pair_clone(const struct slice_plan_value_list_pair *x) {
    struct slice_plan_value_list_pair copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool slice_plan_value_list_pair_equal(const struct slice_plan_value_list_pair *a, const struct slice_plan_value_list_pair *b) {
    return slice_equal(a->first, b->first) && plan_value_list_equal(a->second, b->second);
}
int slice_plan_value_list_pair_compare(const struct slice_plan_value_list_pair *a, const struct slice_plan_value_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : plan_value_list_compare(a->second, b->second);
}
struct u32_u64_plan_value_list_pair_map u32_u64_plan_value_list_pair_map_clone(struct u32_u64_plan_value_list_pair_map x) {
    struct u32_u64_plan_value_list_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u64_plan_value_list_pair_clone(&item->value);
    }
    return copy;
}
bool u32_u64_plan_value_list_pair_map_equal(struct u32_u64_plan_value_list_pair_map a, struct u32_u64_plan_value_list_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u64_plan_value_list_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u64_plan_value_list_pair_map_compare(struct u32_u64_plan_value_list_pair_map a, struct u32_u64_plan_value_list_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u64_plan_value_list_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_plan_value_list_pair u64_plan_value_list_pair_clone(const struct u64_plan_value_list_pair *x) {
    struct u64_plan_value_list_pair copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool u64_plan_value_list_pair_equal(const struct u64_plan_value_list_pair *a, const struct u64_plan_value_list_pair *b) {
    return a->first == b->first && plan_value_list_equal(a->second, b->second);
}
int u64_plan_value_list_pair_compare(const struct u64_plan_value_list_pair *a, const struct u64_plan_value_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : plan_value_list_compare(a->second, b->second);
}
struct size_plan_value_pair_option size_plan_value_pair_option_clone(struct size_plan_value_pair_option x) {
    struct size_plan_value_pair_option copy = x;
    if (copy.some) copy.value = size_plan_value_pair_clone(&copy.value);
    return copy;
}
bool size_plan_value_pair_option_equal(struct size_plan_value_pair_option a, struct size_plan_value_pair_option b) {
    return a.some == b.some && (!a.some || size_plan_value_pair_equal(&a.value, &b.value));
}
int size_plan_value_pair_option_compare(struct size_plan_value_pair_option a, struct size_plan_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_plan_value_pair_compare(&a.value, &b.value);
}
struct size_plan_value_pair_option_x2 size_plan_value_pair_option_x2_clone(const struct size_plan_value_pair_option_x2 *x) {
    struct size_plan_value_pair_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_plan_value_pair_option_clone(copy.at[i]);
    return copy;
}
bool size_plan_value_pair_option_x2_equal(const struct size_plan_value_pair_option_x2 *a, const struct size_plan_value_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_plan_value_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_plan_value_pair_option_x2_compare(const struct size_plan_value_pair_option_x2 *a, const struct size_plan_value_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_plan_value_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct component_uses_row_ref_bool_pair_list component_uses_row_ref_bool_pair_list_clone(struct component_uses_row_ref_bool_pair_list x) {
    struct component_uses_row_ref_bool_pair_list copy = COPY(x);
    return copy;
}
bool component_uses_row_ref_bool_pair_list_equal(struct component_uses_row_ref_bool_pair_list a, struct component_uses_row_ref_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_uses_row_ref_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int component_uses_row_ref_bool_pair_list_compare(struct component_uses_row_ref_bool_pair_list a, struct component_uses_row_ref_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_uses_row_ref_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_uses_row_ref_bool_pair component_uses_row_ref_bool_pair_clone(struct component_uses_row_ref_bool_pair x) {
    return x;
}
bool component_uses_row_ref_bool_pair_equal(struct component_uses_row_ref_bool_pair a, struct component_uses_row_ref_bool_pair b) {
    return (a.first == b.first || (a.first && b.first && component_uses_row_equal(a.first, b.first))) && a.second == b.second;
}
int component_uses_row_ref_bool_pair_compare(struct component_uses_row_ref_bool_pair a, struct component_uses_row_ref_bool_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : component_uses_row_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct component_uses_row_ref_list component_uses_row_ref_list_clone(struct component_uses_row_ref_list x) {
    struct component_uses_row_ref_list copy = COPY(x);
    return copy;
}
bool component_uses_row_ref_list_equal(struct component_uses_row_ref_list a, struct component_uses_row_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && component_uses_row_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int component_uses_row_ref_list_compare(struct component_uses_row_ref_list a, struct component_uses_row_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : component_uses_row_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_component_slots_row_ref_list_map u32_component_slots_row_ref_list_map_clone(struct u32_component_slots_row_ref_list_map x) {
    struct u32_component_slots_row_ref_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = component_slots_row_ref_list_clone(item->value);
    }
    return copy;
}
bool u32_component_slots_row_ref_list_map_equal(struct u32_component_slots_row_ref_list_map a, struct u32_component_slots_row_ref_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && component_slots_row_ref_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_component_slots_row_ref_list_map_compare(struct u32_component_slots_row_ref_list_map a, struct u32_component_slots_row_ref_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = component_slots_row_ref_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_slots_row_ref_list component_slots_row_ref_list_clone(struct component_slots_row_ref_list x) {
    struct component_slots_row_ref_list copy = COPY(x);
    return copy;
}
bool component_slots_row_ref_list_equal(struct component_slots_row_ref_list a, struct component_slots_row_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && component_slots_row_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int component_slots_row_ref_list_compare(struct component_slots_row_ref_list a, struct component_slots_row_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : component_slots_row_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_component_uses_row_ref_list_map u32_u32_pair_component_uses_row_ref_list_map_clone(struct u32_u32_pair_component_uses_row_ref_list_map x) {
    struct u32_u32_pair_component_uses_row_ref_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = component_uses_row_ref_list_clone(item->value);
    }
    return copy;
}
bool u32_u32_pair_component_uses_row_ref_list_map_equal(struct u32_u32_pair_component_uses_row_ref_list_map a, struct u32_u32_pair_component_uses_row_ref_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && component_uses_row_ref_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_pair_component_uses_row_ref_list_map_compare(struct u32_u32_pair_component_uses_row_ref_list_map a, struct u32_u32_pair_component_uses_row_ref_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = component_uses_row_ref_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_plan_value_pair_list u64_plan_value_pair_list_clone(struct u64_plan_value_pair_list x) {
    struct u64_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = u64_plan_value_pair_clone(item);
    return copy;
}
bool u64_plan_value_pair_list_equal(struct u64_plan_value_pair_list a, struct u64_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_plan_value_pair_list_compare(struct u64_plan_value_pair_list a, struct u64_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_plan_value_pair u64_plan_value_pair_clone(const struct u64_plan_value_pair *x) {
    struct u64_plan_value_pair copy = *x;
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool u64_plan_value_pair_equal(const struct u64_plan_value_pair *a, const struct u64_plan_value_pair *b) {
    return a->first == b->first && plan_value_equal(&a->second, &b->second);
}
int u64_plan_value_pair_compare(const struct u64_plan_value_pair *a, const struct u64_plan_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct plan_code_list plan_code_list_clone(struct plan_code_list x) {
    struct plan_code_list copy = COPY(x);
    return copy;
}
bool plan_code_list_equal(struct plan_code_list a, struct plan_code_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_code_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int plan_code_list_compare(struct plan_code_list a, struct plan_code_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_code_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list slice_option_syntax_span_syntax_span_pair_plan_code_triple_list_clone(struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list x) {
    struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list copy = COPY(x);
    return copy;
}
bool slice_option_syntax_span_syntax_span_pair_plan_code_triple_list_equal(struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list a, struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_option_syntax_span_syntax_span_pair_plan_code_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_option_syntax_span_syntax_span_pair_plan_code_triple_list_compare(struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list a, struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_option_syntax_span_syntax_span_pair_plan_code_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_syntax_span_syntax_span_pair_plan_code_triple slice_option_syntax_span_syntax_span_pair_plan_code_triple_clone(const struct slice_option_syntax_span_syntax_span_pair_plan_code_triple *x) {
    return *x;
}
bool slice_option_syntax_span_syntax_span_pair_plan_code_triple_equal(const struct slice_option_syntax_span_syntax_span_pair_plan_code_triple *a, const struct slice_option_syntax_span_syntax_span_pair_plan_code_triple *b) {
    return slice_option_equal(a->first, b->first) && syntax_span_syntax_span_pair_equal(&a->second, &b->second) && plan_code_equal(a->third, b->third);
}
int slice_option_syntax_span_syntax_span_pair_plan_code_triple_compare(const struct slice_option_syntax_span_syntax_span_pair_plan_code_triple *a, const struct slice_option_syntax_span_syntax_span_pair_plan_code_triple *b) {
    int order = slice_option_compare(a->first, b->first);
    if (!order) order = syntax_span_syntax_span_pair_compare(&a->second, &b->second);
    return order ? order : plan_code_compare(a->third, b->third);
}
struct plan_option plan_option_clone(struct plan_option x) {
    struct plan_option copy = x;
    if (copy.some) copy.value = plan_clone(&copy.value);
    return copy;
}
bool plan_option_equal(struct plan_option a, struct plan_option b) {
    return a.some == b.some && (!a.some || plan_equal(&a.value, &b.value));
}
int plan_option_compare(struct plan_option a, struct plan_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_compare(&a.value, &b.value);
}
struct opcode_u16_type_kind_triple opcode_u16_type_kind_triple_clone(struct opcode_u16_type_kind_triple x) {
    return x;
}
bool opcode_u16_type_kind_triple_equal(struct opcode_u16_type_kind_triple a, struct opcode_u16_type_kind_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int opcode_u16_type_kind_triple_compare(struct opcode_u16_type_kind_triple a, struct opcode_u16_type_kind_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct type_kind_option type_kind_option_clone(struct type_kind_option x) {
    return x;
}
bool type_kind_option_equal(struct type_kind_option a, struct type_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int type_kind_option_compare(struct type_kind_option a, struct type_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct type_kind_u32_option_u32_u32_str_id_u32_tuple type_kind_u32_option_u32_u32_str_id_u32_tuple_clone(struct type_kind_u32_option_u32_u32_str_id_u32_tuple x) {
    return x;
}
bool type_kind_u32_option_u32_u32_str_id_u32_tuple_equal(struct type_kind_u32_option_u32_u32_str_id_u32_tuple a, struct type_kind_u32_option_u32_u32_str_id_u32_tuple b) {
    return a.first == b.first && u32_option_equal(a.second, b.second) && a.third == b.third && a.fourth == b.fourth && str_id_equal(a.fifth, b.fifth) && a.sixth == b.sixth;
}
int type_kind_u32_option_u32_u32_str_id_u32_tuple_compare(struct type_kind_u32_option_u32_u32_str_id_u32_tuple a, struct type_kind_u32_option_u32_u32_str_id_u32_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = u32_option_compare(a.second, b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    if (!order) order = (a.fourth > b.fourth) - (a.fourth < b.fourth);
    if (!order) order = str_id_compare(a.fifth, b.fifth);
    return order ? order : (a.sixth > b.sixth) - (a.sixth < b.sixth);
}
struct detail_option detail_option_clone(struct detail_option x) {
    return x;
}
bool detail_option_equal(struct detail_option a, struct detail_option b) {
    return a.some == b.some && (!a.some || detail_equal(a.value, b.value));
}
int detail_option_compare(struct detail_option a, struct detail_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return detail_compare(a.value, b.value);
}
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instruction_bytecode_decode_error_result_list_clone(struct bytecode_instruction_bytecode_decode_error_result_list x) {
    struct bytecode_instruction_bytecode_decode_error_result_list copy = COPY(x);
    return copy;
}
bool bytecode_instruction_bytecode_decode_error_result_list_equal(struct bytecode_instruction_bytecode_decode_error_result_list a, struct bytecode_instruction_bytecode_decode_error_result_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bytecode_instruction_bytecode_decode_error_result_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bytecode_instruction_bytecode_decode_error_result_list_compare(struct bytecode_instruction_bytecode_decode_error_result_list a, struct bytecode_instruction_bytecode_decode_error_result_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bytecode_instruction_bytecode_decode_error_result_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bytecode_instruction_bytecode_decode_error_result bytecode_instruction_bytecode_decode_error_result_clone(const struct bytecode_instruction_bytecode_decode_error_result *x) {
    return *x;
}
bool bytecode_instruction_bytecode_decode_error_result_equal(const struct bytecode_instruction_bytecode_decode_error_result *a, const struct bytecode_instruction_bytecode_decode_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? bytecode_instruction_equal(&a->value, &b->value) : bytecode_decode_error_equal(a->error, b->error);
}
int bytecode_instruction_bytecode_decode_error_result_compare(const struct bytecode_instruction_bytecode_decode_error_result *a, const struct bytecode_instruction_bytecode_decode_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? bytecode_instruction_compare(&a->value, &b->value) : bytecode_decode_error_compare(a->error, b->error);
}
struct page_projection_option page_projection_option_clone(struct page_projection_option x) {
    return x;
}
bool page_projection_option_equal(struct page_projection_option a, struct page_projection_option b) {
    return a.some == b.some && (!a.some || page_projection_equal(a.value, b.value));
}
int page_projection_option_compare(struct page_projection_option a, struct page_projection_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return page_projection_compare(a.value, b.value);
}
struct arm_key_slice_pair arm_key_slice_pair_clone(const struct arm_key_slice_pair *x) {
    return *x;
}
bool arm_key_slice_pair_equal(const struct arm_key_slice_pair *a, const struct arm_key_slice_pair *b) {
    return arm_key_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int arm_key_slice_pair_compare(const struct arm_key_slice_pair *a, const struct arm_key_slice_pair *b) {
    int order = arm_key_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct strings_piece_slice_result_list strings_piece_slice_result_list_clone(struct strings_piece_slice_result_list x) {
    struct strings_piece_slice_result_list copy = COPY(x);
    return copy;
}
bool strings_piece_slice_result_list_equal(struct strings_piece_slice_result_list a, struct strings_piece_slice_result_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(strings_piece_slice_result_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int strings_piece_slice_result_list_compare(struct strings_piece_slice_result_list a, struct strings_piece_slice_result_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = strings_piece_slice_result_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct strings_piece_slice_result strings_piece_slice_result_clone(const struct strings_piece_slice_result *x) {
    return *x;
}
bool strings_piece_slice_result_equal(const struct strings_piece_slice_result *a, const struct strings_piece_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? strings_piece_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int strings_piece_slice_result_compare(const struct strings_piece_slice_result *a, const struct strings_piece_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? strings_piece_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct opcode_u32_option_pair opcode_u32_option_pair_clone(struct opcode_u32_option_pair x) {
    return x;
}
bool opcode_u32_option_pair_equal(struct opcode_u32_option_pair a, struct opcode_u32_option_pair b) {
    return a.first == b.first && u32_option_equal(a.second, b.second);
}
int opcode_u32_option_pair_compare(struct opcode_u32_option_pair a, struct opcode_u32_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u32_option_compare(a.second, b.second);
}
struct opcode_u32_option_pair_option opcode_u32_option_pair_option_clone(struct opcode_u32_option_pair_option x) {
    return x;
}
bool opcode_u32_option_pair_option_equal(struct opcode_u32_option_pair_option a, struct opcode_u32_option_pair_option b) {
    return a.some == b.some && (!a.some || opcode_u32_option_pair_equal(a.value, b.value));
}
int opcode_u32_option_pair_option_compare(struct opcode_u32_option_pair_option a, struct opcode_u32_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return opcode_u32_option_pair_compare(a.value, b.value);
}
struct type_kind_bool_pair type_kind_bool_pair_clone(struct type_kind_bool_pair x) {
    return x;
}
bool type_kind_bool_pair_equal(struct type_kind_bool_pair a, struct type_kind_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int type_kind_bool_pair_compare(struct type_kind_bool_pair a, struct type_kind_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct type_kind_bool_pair_option type_kind_bool_pair_option_clone(struct type_kind_bool_pair_option x) {
    return x;
}
bool type_kind_bool_pair_option_equal(struct type_kind_bool_pair_option a, struct type_kind_bool_pair_option b) {
    return a.some == b.some && (!a.some || type_kind_bool_pair_equal(a.value, b.value));
}
int type_kind_bool_pair_option_compare(struct type_kind_bool_pair_option a, struct type_kind_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_kind_bool_pair_compare(a.value, b.value);
}
struct launch_set_launch_slice_result launch_set_launch_slice_result_clone(const struct launch_set_launch_slice_result *x) {
    struct launch_set_launch_slice_result copy = *x;
    if (copy.ok) copy.value = launch_set_launch_clone(&copy.value);
    return copy;
}
bool launch_set_launch_slice_result_equal(const struct launch_set_launch_slice_result *a, const struct launch_set_launch_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? launch_set_launch_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int launch_set_launch_slice_result_compare(const struct launch_set_launch_slice_result *a, const struct launch_set_launch_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? launch_set_launch_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct slice_launch_set_launch_pair slice_launch_set_launch_pair_clone(const struct slice_launch_set_launch_pair *x) {
    struct slice_launch_set_launch_pair copy = *x;
    copy.second = launch_set_launch_clone(&copy.second);
    return copy;
}
bool slice_launch_set_launch_pair_equal(const struct slice_launch_set_launch_pair *a, const struct slice_launch_set_launch_pair *b) {
    return slice_equal(a->first, b->first) && launch_set_launch_equal(&a->second, &b->second);
}
int slice_launch_set_launch_pair_compare(const struct slice_launch_set_launch_pair *a, const struct slice_launch_set_launch_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : launch_set_launch_compare(&a->second, &b->second);
}
struct abs_bool_pair abs_bool_pair_clone(const struct abs_bool_pair *x) {
    struct abs_bool_pair copy = *x;
    copy.first = abs_clone(&copy.first);
    return copy;
}
bool abs_bool_pair_equal(const struct abs_bool_pair *a, const struct abs_bool_pair *b) {
    return abs_equal(&a->first, &b->first) && a->second == b->second;
}
int abs_bool_pair_compare(const struct abs_bool_pair *a, const struct abs_bool_pair *b) {
    int order = abs_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct launch_set_reads_mut_launch_set_index_mut_pair launch_set_reads_mut_launch_set_index_mut_pair_clone(struct launch_set_reads_mut_launch_set_index_mut_pair x) {
    return x;
}
bool launch_set_reads_mut_launch_set_index_mut_pair_equal(struct launch_set_reads_mut_launch_set_index_mut_pair a, struct launch_set_reads_mut_launch_set_index_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && launch_set_reads_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && launch_set_index_equal(a.second, b.second)));
}
int launch_set_reads_mut_launch_set_index_mut_pair_compare(struct launch_set_reads_mut_launch_set_index_mut_pair a, struct launch_set_reads_mut_launch_set_index_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : launch_set_reads_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : launch_set_index_compare(a.second, b.second));
}
struct launch_set_launch_list launch_set_launch_list_clone(struct launch_set_launch_list x) {
    struct launch_set_launch_list copy = COPY(x);
    EACH (item, copy) *item = launch_set_launch_clone(item);
    return copy;
}
bool launch_set_launch_list_equal(struct launch_set_launch_list a, struct launch_set_launch_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(launch_set_launch_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int launch_set_launch_list_compare(struct launch_set_launch_list a, struct launch_set_launch_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = launch_set_launch_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct launch_set_launch_launch_set_launch_list_pair launch_set_launch_launch_set_launch_list_pair_clone(const struct launch_set_launch_launch_set_launch_list_pair *x) {
    struct launch_set_launch_launch_set_launch_list_pair copy = *x;
    copy.first = launch_set_launch_clone(&copy.first);
    copy.second = launch_set_launch_list_clone(copy.second);
    return copy;
}
bool launch_set_launch_launch_set_launch_list_pair_equal(const struct launch_set_launch_launch_set_launch_list_pair *a, const struct launch_set_launch_launch_set_launch_list_pair *b) {
    return launch_set_launch_equal(&a->first, &b->first) && launch_set_launch_list_equal(a->second, b->second);
}
int launch_set_launch_launch_set_launch_list_pair_compare(const struct launch_set_launch_launch_set_launch_list_pair *a, const struct launch_set_launch_launch_set_launch_list_pair *b) {
    int order = launch_set_launch_compare(&a->first, &b->first);
    return order ? order : launch_set_launch_list_compare(a->second, b->second);
}
struct abs_ref_list abs_ref_list_clone(struct abs_ref_list x) {
    struct abs_ref_list copy = COPY(x);
    return copy;
}
bool abs_ref_list_equal(struct abs_ref_list a, struct abs_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && abs_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int abs_ref_list_compare(struct abs_ref_list a, struct abs_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : abs_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct region_kind_x3 region_kind_x3_clone(const struct region_kind_x3 *x) {
    return *x;
}
bool region_kind_x3_equal(const struct region_kind_x3 *a, const struct region_kind_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int region_kind_x3_compare(const struct region_kind_x3 *a, const struct region_kind_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct region_kind_option region_kind_option_clone(struct region_kind_option x) {
    return x;
}
bool region_kind_option_equal(struct region_kind_option a, struct region_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int region_kind_option_compare(struct region_kind_option a, struct region_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct handlers_row_ref_list handlers_row_ref_list_clone(struct handlers_row_ref_list x) {
    struct handlers_row_ref_list copy = COPY(x);
    return copy;
}
bool handlers_row_ref_list_equal(struct handlers_row_ref_list a, struct handlers_row_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && handlers_row_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int handlers_row_ref_list_compare(struct handlers_row_ref_list a, struct handlers_row_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : handlers_row_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct surface_args_mode_x2 surface_args_mode_x2_clone(const struct surface_args_mode_x2 *x) {
    return *x;
}
bool surface_args_mode_x2_equal(const struct surface_args_mode_x2 *a, const struct surface_args_mode_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int surface_args_mode_x2_compare(const struct surface_args_mode_x2 *a, const struct surface_args_mode_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct surface_args_mode_option surface_args_mode_option_clone(struct surface_args_mode_option x) {
    return x;
}
bool surface_args_mode_option_equal(struct surface_args_mode_option a, struct surface_args_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int surface_args_mode_option_compare(struct surface_args_mode_option a, struct surface_args_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct render_policy_x4 render_policy_x4_clone(const struct render_policy_x4 *x) {
    return *x;
}
bool render_policy_x4_equal(const struct render_policy_x4 *a, const struct render_policy_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int render_policy_x4_compare(const struct render_policy_x4 *a, const struct render_policy_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct render_policy_option render_policy_option_clone(struct render_policy_option x) {
    return x;
}
bool render_policy_option_equal(struct render_policy_option a, struct render_policy_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int render_policy_option_compare(struct render_policy_option a, struct render_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u64_plan_value_list_pair_option u64_plan_value_list_pair_option_clone(struct u64_plan_value_list_pair_option x) {
    struct u64_plan_value_list_pair_option copy = x;
    if (copy.some) copy.value = u64_plan_value_list_pair_clone(&copy.value);
    return copy;
}
bool u64_plan_value_list_pair_option_equal(struct u64_plan_value_list_pair_option a, struct u64_plan_value_list_pair_option b) {
    return a.some == b.some && (!a.some || u64_plan_value_list_pair_equal(&a.value, &b.value));
}
int u64_plan_value_list_pair_option_compare(struct u64_plan_value_list_pair_option a, struct u64_plan_value_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_plan_value_list_pair_compare(&a.value, &b.value);
}
struct event_kind_x98 event_kind_x98_clone(const struct event_kind_x98 *x) {
    return *x;
}
bool event_kind_x98_equal(const struct event_kind_x98 *a, const struct event_kind_x98 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int event_kind_x98_compare(const struct event_kind_x98 *a, const struct event_kind_x98 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct event_kind_option event_kind_option_clone(struct event_kind_option x) {
    return x;
}
bool event_kind_option_equal(struct event_kind_option a, struct event_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int event_kind_option_compare(struct event_kind_option a, struct event_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct type_kind_x7 type_kind_x7_clone(const struct type_kind_x7 *x) {
    return *x;
}
bool type_kind_x7_equal(const struct type_kind_x7 *a, const struct type_kind_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int type_kind_x7_compare(const struct type_kind_x7 *a, const struct type_kind_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct activate_policy_x4 activate_policy_x4_clone(const struct activate_policy_x4 *x) {
    return *x;
}
bool activate_policy_x4_equal(const struct activate_policy_x4 *a, const struct activate_policy_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int activate_policy_x4_compare(const struct activate_policy_x4 *a, const struct activate_policy_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct activate_policy_option activate_policy_option_clone(struct activate_policy_option x) {
    return x;
}
bool activate_policy_option_equal(struct activate_policy_option a, struct activate_policy_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int activate_policy_option_compare(struct activate_policy_option a, struct activate_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct expression_option expression_option_clone(struct expression_option x) {
    return x;
}
bool expression_option_equal(struct expression_option a, struct expression_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int expression_option_compare(struct expression_option a, struct expression_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct value_at_slice_pair value_at_slice_pair_clone(const struct value_at_slice_pair *x) {
    return *x;
}
bool value_at_slice_pair_equal(const struct value_at_slice_pair *a, const struct value_at_slice_pair *b) {
    return value_at_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int value_at_slice_pair_compare(const struct value_at_slice_pair *a, const struct value_at_slice_pair *b) {
    int order = value_at_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct plan_code_option plan_code_option_clone(struct plan_code_option x) {
    return x;
}
bool plan_code_option_equal(struct plan_code_option a, struct plan_code_option b) {
    return a.some == b.some && (!a.some || plan_code_equal(a.value, b.value));
}
int plan_code_option_compare(struct plan_code_option a, struct plan_code_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_code_compare(a.value, b.value);
}
struct paint_policy_x2 paint_policy_x2_clone(const struct paint_policy_x2 *x) {
    return *x;
}
bool paint_policy_x2_equal(const struct paint_policy_x2 *a, const struct paint_policy_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int paint_policy_x2_compare(const struct paint_policy_x2 *a, const struct paint_policy_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct paint_policy_option paint_policy_option_clone(struct paint_policy_option x) {
    return x;
}
bool paint_policy_option_equal(struct paint_policy_option a, struct paint_policy_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int paint_policy_option_compare(struct paint_policy_option a, struct paint_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct stack_member_kind_x9 stack_member_kind_x9_clone(const struct stack_member_kind_x9 *x) {
    return *x;
}
bool stack_member_kind_x9_equal(const struct stack_member_kind_x9 *a, const struct stack_member_kind_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int stack_member_kind_x9_compare(const struct stack_member_kind_x9 *a, const struct stack_member_kind_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct stack_member_kind_option stack_member_kind_option_clone(struct stack_member_kind_option x) {
    return x;
}
bool stack_member_kind_option_equal(struct stack_member_kind_option a, struct stack_member_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stack_member_kind_option_compare(struct stack_member_kind_option a, struct stack_member_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct params_range_option params_range_option_clone(struct params_range_option x) {
    return x;
}
bool params_range_option_equal(struct params_range_option a, struct params_range_option b) {
    return a.some == b.some && (!a.some || params_range_equal(a.value, b.value));
}
int params_range_option_compare(struct params_range_option a, struct params_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return params_range_compare(a.value, b.value);
}
struct slice_args_range_pair slice_args_range_pair_clone(struct slice_args_range_pair x) {
    return x;
}
bool slice_args_range_pair_equal(struct slice_args_range_pair a, struct slice_args_range_pair b) {
    return slice_equal(a.first, b.first) && args_range_equal(a.second, b.second);
}
int slice_args_range_pair_compare(struct slice_args_range_pair a, struct slice_args_range_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : args_range_compare(a.second, b.second);
}
struct slice_args_range_pair_option slice_args_range_pair_option_clone(struct slice_args_range_pair_option x) {
    return x;
}
bool slice_args_range_pair_option_equal(struct slice_args_range_pair_option a, struct slice_args_range_pair_option b) {
    return a.some == b.some && (!a.some || slice_args_range_pair_equal(a.value, b.value));
}
int slice_args_range_pair_option_compare(struct slice_args_range_pair_option a, struct slice_args_range_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_args_range_pair_compare(a.value, b.value);
}
struct plan_code_plan_code_pair plan_code_plan_code_pair_clone(struct plan_code_plan_code_pair x) {
    return x;
}
bool plan_code_plan_code_pair_equal(struct plan_code_plan_code_pair a, struct plan_code_plan_code_pair b) {
    return plan_code_equal(a.first, b.first) && plan_code_equal(a.second, b.second);
}
int plan_code_plan_code_pair_compare(struct plan_code_plan_code_pair a, struct plan_code_plan_code_pair b) {
    int order = plan_code_compare(a.first, b.first);
    return order ? order : plan_code_compare(a.second, b.second);
}
struct plan_code_plan_code_pair_option plan_code_plan_code_pair_option_clone(struct plan_code_plan_code_pair_option x) {
    return x;
}
bool plan_code_plan_code_pair_option_equal(struct plan_code_plan_code_pair_option a, struct plan_code_plan_code_pair_option b) {
    return a.some == b.some && (!a.some || plan_code_plan_code_pair_equal(a.value, b.value));
}
int plan_code_plan_code_pair_option_compare(struct plan_code_plan_code_pair_option a, struct plan_code_plan_code_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_code_plan_code_pair_compare(a.value, b.value);
}
struct stdlib_x84 stdlib_x84_clone(const struct stdlib_x84 *x) {
    return *x;
}
bool stdlib_x84_equal(const struct stdlib_x84 *a, const struct stdlib_x84 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int stdlib_x84_compare(const struct stdlib_x84 *a, const struct stdlib_x84 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct stdlib_option stdlib_option_clone(struct stdlib_option x) {
    return x;
}
bool stdlib_option_equal(struct stdlib_option a, struct stdlib_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stdlib_option_compare(struct stdlib_option a, struct stdlib_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct type_kind_detail_pair_option type_kind_detail_pair_option_clone(struct type_kind_detail_pair_option x) {
    return x;
}
bool type_kind_detail_pair_option_equal(struct type_kind_detail_pair_option a, struct type_kind_detail_pair_option b) {
    return a.some == b.some && (!a.some || type_kind_detail_pair_equal(a.value, b.value));
}
int type_kind_detail_pair_option_compare(struct type_kind_detail_pair_option a, struct type_kind_detail_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_kind_detail_pair_compare(a.value, b.value);
}
struct stdlib_default_list stdlib_default_list_clone(struct stdlib_default_list x) {
    struct stdlib_default_list copy = COPY(x);
    return copy;
}
bool stdlib_default_list_equal(struct stdlib_default_list a, struct stdlib_default_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stdlib_default_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int stdlib_default_list_compare(struct stdlib_default_list a, struct stdlib_default_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stdlib_default_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_param_kind_x5 route_param_kind_x5_clone(const struct route_param_kind_x5 *x) {
    return *x;
}
bool route_param_kind_x5_equal(const struct route_param_kind_x5 *a, const struct route_param_kind_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int route_param_kind_x5_compare(const struct route_param_kind_x5 *a, const struct route_param_kind_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct route_param_kind_option route_param_kind_option_clone(struct route_param_kind_option x) {
    return x;
}
bool route_param_kind_option_equal(struct route_param_kind_option a, struct route_param_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int route_param_kind_option_compare(struct route_param_kind_option a, struct route_param_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct route_presentation_x4 route_presentation_x4_clone(const struct route_presentation_x4 *x) {
    return *x;
}
bool route_presentation_x4_equal(const struct route_presentation_x4 *a, const struct route_presentation_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int route_presentation_x4_compare(const struct route_presentation_x4 *a, const struct route_presentation_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct route_presentation_option route_presentation_option_clone(struct route_presentation_option x) {
    return x;
}
bool route_presentation_option_equal(struct route_presentation_option a, struct route_presentation_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int route_presentation_option_compare(struct route_presentation_option a, struct route_presentation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bindings_row_size_pair bindings_row_size_pair_clone(struct bindings_row_size_pair x) {
    return x;
}
bool bindings_row_size_pair_equal(struct bindings_row_size_pair a, struct bindings_row_size_pair b) {
    return bindings_row_equal(a.first, b.first) && a.second == b.second;
}
int bindings_row_size_pair_compare(struct bindings_row_size_pair a, struct bindings_row_size_pair b) {
    int order = bindings_row_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bindings_row_size_pair_option bindings_row_size_pair_option_clone(struct bindings_row_size_pair_option x) {
    return x;
}
bool bindings_row_size_pair_option_equal(struct bindings_row_size_pair_option a, struct bindings_row_size_pair_option b) {
    return a.some == b.some && (!a.some || bindings_row_size_pair_equal(a.value, b.value));
}
int bindings_row_size_pair_option_compare(struct bindings_row_size_pair_option a, struct bindings_row_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bindings_row_size_pair_compare(a.value, b.value);
}
struct collection_plan_u8_list_pair collection_plan_u8_list_pair_clone(const struct collection_plan_u8_list_pair *x) {
    struct collection_plan_u8_list_pair copy = *x;
    copy.first = collection_plan_clone(&copy.first);
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool collection_plan_u8_list_pair_equal(const struct collection_plan_u8_list_pair *a, const struct collection_plan_u8_list_pair *b) {
    return collection_plan_equal(&a->first, &b->first) && u8_list_equal(a->second, b->second);
}
int collection_plan_u8_list_pair_compare(const struct collection_plan_u8_list_pair *a, const struct collection_plan_u8_list_pair *b) {
    int order = collection_plan_compare(&a->first, &b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct stack_input_option stack_input_option_clone(struct stack_input_option x) {
    return x;
}
bool stack_input_option_equal(struct stack_input_option a, struct stack_input_option b) {
    return a.some == b.some && (!a.some || stack_input_equal(&a.value, &b.value));
}
int stack_input_option_compare(struct stack_input_option a, struct stack_input_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stack_input_compare(&a.value, &b.value);
}
struct opcode_x66 opcode_x66_clone(const struct opcode_x66 *x) {
    return *x;
}
bool opcode_x66_equal(const struct opcode_x66 *a, const struct opcode_x66 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int opcode_x66_compare(const struct opcode_x66 *a, const struct opcode_x66 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct opcode_option opcode_option_clone(struct opcode_option x) {
    return x;
}
bool opcode_option_equal(struct opcode_option a, struct opcode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int opcode_option_compare(struct opcode_option a, struct opcode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_operand_list generated_operand_list_clone(struct generated_operand_list x) {
    struct generated_operand_list copy = COPY(x);
    return copy;
}
bool generated_operand_list_equal(struct generated_operand_list a, struct generated_operand_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_operand_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int generated_operand_list_compare(struct generated_operand_list a, struct generated_operand_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_operand_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct builder_face_list builder_face_list_clone(struct builder_face_list x) {
    struct builder_face_list copy = COPY(x);
    return copy;
}
bool builder_face_list_equal(struct builder_face_list a, struct builder_face_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(builder_face_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int builder_face_list_compare(struct builder_face_list a, struct builder_face_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = builder_face_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stack_member_kind_u32_option_pair_list stack_member_kind_u32_option_pair_list_clone(struct stack_member_kind_u32_option_pair_list x) {
    struct stack_member_kind_u32_option_pair_list copy = COPY(x);
    return copy;
}
bool stack_member_kind_u32_option_pair_list_equal(struct stack_member_kind_u32_option_pair_list a, struct stack_member_kind_u32_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stack_member_kind_u32_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int stack_member_kind_u32_option_pair_list_compare(struct stack_member_kind_u32_option_pair_list a, struct stack_member_kind_u32_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stack_member_kind_u32_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stack_member_kind_u32_option_pair stack_member_kind_u32_option_pair_clone(struct stack_member_kind_u32_option_pair x) {
    return x;
}
bool stack_member_kind_u32_option_pair_equal(struct stack_member_kind_u32_option_pair a, struct stack_member_kind_u32_option_pair b) {
    return a.first == b.first && u32_option_equal(a.second, b.second);
}
int stack_member_kind_u32_option_pair_compare(struct stack_member_kind_u32_option_pair a, struct stack_member_kind_u32_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u32_option_compare(a.second, b.second);
}
struct slice_plan_code_pair_list slice_plan_code_pair_list_clone(struct slice_plan_code_pair_list x) {
    struct slice_plan_code_pair_list copy = COPY(x);
    return copy;
}
bool slice_plan_code_pair_list_equal(struct slice_plan_code_pair_list a, struct slice_plan_code_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_plan_code_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_plan_code_pair_list_compare(struct slice_plan_code_pair_list a, struct slice_plan_code_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_plan_code_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_plan_code_pair slice_plan_code_pair_clone(struct slice_plan_code_pair x) {
    return x;
}
bool slice_plan_code_pair_equal(struct slice_plan_code_pair a, struct slice_plan_code_pair b) {
    return slice_equal(a.first, b.first) && plan_code_equal(a.second, b.second);
}
int slice_plan_code_pair_compare(struct slice_plan_code_pair a, struct slice_plan_code_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : plan_code_compare(a.second, b.second);
}
struct event_kind_u32_plan_code_list_triple_list event_kind_u32_plan_code_list_triple_list_clone(struct event_kind_u32_plan_code_list_triple_list x) {
    struct event_kind_u32_plan_code_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = event_kind_u32_plan_code_list_triple_clone(item);
    return copy;
}
bool event_kind_u32_plan_code_list_triple_list_equal(struct event_kind_u32_plan_code_list_triple_list a, struct event_kind_u32_plan_code_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(event_kind_u32_plan_code_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int event_kind_u32_plan_code_list_triple_list_compare(struct event_kind_u32_plan_code_list_triple_list a, struct event_kind_u32_plan_code_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = event_kind_u32_plan_code_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct event_kind_u32_plan_code_list_triple event_kind_u32_plan_code_list_triple_clone(const struct event_kind_u32_plan_code_list_triple *x) {
    struct event_kind_u32_plan_code_list_triple copy = *x;
    copy.third = plan_code_list_clone(copy.third);
    return copy;
}
bool event_kind_u32_plan_code_list_triple_equal(const struct event_kind_u32_plan_code_list_triple *a, const struct event_kind_u32_plan_code_list_triple *b) {
    return a->first == b->first && a->second == b->second && plan_code_list_equal(a->third, b->third);
}
int event_kind_u32_plan_code_list_triple_compare(const struct event_kind_u32_plan_code_list_triple *a, const struct event_kind_u32_plan_code_list_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : plan_code_list_compare(a->third, b->third);
}
struct u8_bindings_row_list_pair_list u8_bindings_row_list_pair_list_clone(struct u8_bindings_row_list_pair_list x) {
    struct u8_bindings_row_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = u8_bindings_row_list_pair_clone(item);
    return copy;
}
bool u8_bindings_row_list_pair_list_equal(struct u8_bindings_row_list_pair_list a, struct u8_bindings_row_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_bindings_row_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u8_bindings_row_list_pair_list_compare(struct u8_bindings_row_list_pair_list a, struct u8_bindings_row_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_bindings_row_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_bindings_row_list_pair u8_bindings_row_list_pair_clone(const struct u8_bindings_row_list_pair *x) {
    struct u8_bindings_row_list_pair copy = *x;
    copy.second = bindings_row_list_clone(copy.second);
    return copy;
}
bool u8_bindings_row_list_pair_equal(const struct u8_bindings_row_list_pair *a, const struct u8_bindings_row_list_pair *b) {
    return a->first == b->first && bindings_row_list_equal(a->second, b->second);
}
int u8_bindings_row_list_pair_compare(const struct u8_bindings_row_list_pair *a, const struct u8_bindings_row_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : bindings_row_list_compare(a->second, b->second);
}
struct u32_plan_code_list_pair_list u32_plan_code_list_pair_list_clone(struct u32_plan_code_list_pair_list x) {
    struct u32_plan_code_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_plan_code_list_pair_clone(item);
    return copy;
}
bool u32_plan_code_list_pair_list_equal(struct u32_plan_code_list_pair_list a, struct u32_plan_code_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_plan_code_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_plan_code_list_pair_list_compare(struct u32_plan_code_list_pair_list a, struct u32_plan_code_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_plan_code_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_plan_code_list_pair u32_plan_code_list_pair_clone(const struct u32_plan_code_list_pair *x) {
    struct u32_plan_code_list_pair copy = *x;
    copy.second = plan_code_list_clone(copy.second);
    return copy;
}
bool u32_plan_code_list_pair_equal(const struct u32_plan_code_list_pair *a, const struct u32_plan_code_list_pair *b) {
    return a->first == b->first && plan_code_list_equal(a->second, b->second);
}
int u32_plan_code_list_pair_compare(const struct u32_plan_code_list_pair *a, const struct u32_plan_code_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : plan_code_list_compare(a->second, b->second);
}
struct collection_declaration_list collection_declaration_list_clone(struct collection_declaration_list x) {
    struct collection_declaration_list copy = COPY(x);
    EACH (item, copy) *item = collection_declaration_clone(item);
    return copy;
}
bool collection_declaration_list_equal(struct collection_declaration_list a, struct collection_declaration_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(collection_declaration_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int collection_declaration_list_compare(struct collection_declaration_list a, struct collection_declaration_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = collection_declaration_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct asm_arg_list asm_arg_list_clone(struct asm_arg_list x) {
    struct asm_arg_list copy = COPY(x);
    return copy;
}
bool asm_arg_list_equal(struct asm_arg_list a, struct asm_arg_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(asm_arg_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int asm_arg_list_compare(struct asm_arg_list a, struct asm_arg_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = asm_arg_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_mutation_mode_x3 generated_mutation_mode_x3_clone(const struct generated_mutation_mode_x3 *x) {
    return *x;
}
bool generated_mutation_mode_x3_equal(const struct generated_mutation_mode_x3 *a, const struct generated_mutation_mode_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_mutation_mode_x3_compare(const struct generated_mutation_mode_x3 *a, const struct generated_mutation_mode_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_mutation_mode_option generated_mutation_mode_option_clone(struct generated_mutation_mode_option x) {
    return x;
}
bool generated_mutation_mode_option_equal(struct generated_mutation_mode_option a, struct generated_mutation_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_mutation_mode_option_compare(struct generated_mutation_mode_option a, struct generated_mutation_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct binding_kind_x2 binding_kind_x2_clone(const struct binding_kind_x2 *x) {
    return *x;
}
bool binding_kind_x2_equal(const struct binding_kind_x2 *a, const struct binding_kind_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int binding_kind_x2_compare(const struct binding_kind_x2 *a, const struct binding_kind_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct binding_kind_option binding_kind_option_clone(struct binding_kind_option x) {
    return x;
}
bool binding_kind_option_equal(struct binding_kind_option a, struct binding_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int binding_kind_option_compare(struct binding_kind_option a, struct binding_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct detail_detail_pair detail_detail_pair_clone(struct detail_detail_pair x) {
    return x;
}
bool detail_detail_pair_equal(struct detail_detail_pair a, struct detail_detail_pair b) {
    return detail_equal(a.first, b.first) && detail_equal(a.second, b.second);
}
int detail_detail_pair_compare(struct detail_detail_pair a, struct detail_detail_pair b) {
    int order = detail_compare(a.first, b.first);
    return order ? order : detail_compare(a.second, b.second);
}
struct launch_set_launch_option launch_set_launch_option_clone(struct launch_set_launch_option x) {
    struct launch_set_launch_option copy = x;
    if (copy.some) copy.value = launch_set_launch_clone(&copy.value);
    return copy;
}
bool launch_set_launch_option_equal(struct launch_set_launch_option a, struct launch_set_launch_option b) {
    return a.some == b.some && (!a.some || launch_set_launch_equal(&a.value, &b.value));
}
int launch_set_launch_option_compare(struct launch_set_launch_option a, struct launch_set_launch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return launch_set_launch_compare(&a.value, &b.value);
}
struct slice_slice_launch_set_launch_option_triple slice_slice_launch_set_launch_option_triple_clone(const struct slice_slice_launch_set_launch_option_triple *x) {
    struct slice_slice_launch_set_launch_option_triple copy = *x;
    copy.third = launch_set_launch_option_clone(copy.third);
    return copy;
}
bool slice_slice_launch_set_launch_option_triple_equal(const struct slice_slice_launch_set_launch_option_triple *a, const struct slice_slice_launch_set_launch_option_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && launch_set_launch_option_equal(a->third, b->third);
}
int slice_slice_launch_set_launch_option_triple_compare(const struct slice_slice_launch_set_launch_option_triple *a, const struct slice_slice_launch_set_launch_option_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : launch_set_launch_option_compare(a->third, b->third);
}
struct collection_plan_paging_pair collection_plan_paging_pair_clone(const struct collection_plan_paging_pair *x) {
    struct collection_plan_paging_pair copy = *x;
    copy.first = collection_plan_clone(&copy.first);
    return copy;
}
bool collection_plan_paging_pair_equal(const struct collection_plan_paging_pair *a, const struct collection_plan_paging_pair *b) {
    return collection_plan_equal(&a->first, &b->first) && paging_equal(&a->second, &b->second);
}
int collection_plan_paging_pair_compare(const struct collection_plan_paging_pair *a, const struct collection_plan_paging_pair *b) {
    int order = collection_plan_compare(&a->first, &b->first);
    return order ? order : paging_compare(&a->second, &b->second);
}
struct bytecode_instruction_list bytecode_instruction_list_clone(struct bytecode_instruction_list x) {
    struct bytecode_instruction_list copy = COPY(x);
    return copy;
}
bool bytecode_instruction_list_equal(struct bytecode_instruction_list a, struct bytecode_instruction_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bytecode_instruction_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bytecode_instruction_list_compare(struct bytecode_instruction_list a, struct bytecode_instruction_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bytecode_instruction_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_row_option bindings_row_option_clone(struct bindings_row_option x) {
    return x;
}
bool bindings_row_option_equal(struct bindings_row_option a, struct bindings_row_option b) {
    return a.some == b.some && (!a.some || bindings_row_equal(a.value, b.value));
}
int bindings_row_option_compare(struct bindings_row_option a, struct bindings_row_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bindings_row_compare(a.value, b.value);
}
struct paging_option paging_option_clone(struct paging_option x) {
    return x;
}
bool paging_option_equal(struct paging_option a, struct paging_option b) {
    return a.some == b.some && (!a.some || paging_equal(&a.value, &b.value));
}
int paging_option_compare(struct paging_option a, struct paging_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paging_compare(&a.value, &b.value);
}
struct bool_slice_pair_plan_code_map bool_slice_pair_plan_code_map_clone(struct bool_slice_pair_plan_code_map x) {
    struct bool_slice_pair_plan_code_map copy = COPY(x);
    return copy;
}
bool bool_slice_pair_plan_code_map_equal(struct bool_slice_pair_plan_code_map a, struct bool_slice_pair_plan_code_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_slice_pair_equal(a.at[i].key, b.at[i].key) && plan_code_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int bool_slice_pair_plan_code_map_compare(struct bool_slice_pair_plan_code_map a, struct bool_slice_pair_plan_code_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = plan_code_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct opcode_list opcode_list_clone(struct opcode_list x) {
    struct opcode_list copy = COPY(x);
    return copy;
}
bool opcode_list_equal(struct opcode_list a, struct opcode_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int opcode_list_compare(struct opcode_list a, struct opcode_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct render_policy_activate_policy_paint_policy_triple render_policy_activate_policy_paint_policy_triple_clone(struct render_policy_activate_policy_paint_policy_triple x) {
    return x;
}
bool render_policy_activate_policy_paint_policy_triple_equal(struct render_policy_activate_policy_paint_policy_triple a, struct render_policy_activate_policy_paint_policy_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int render_policy_activate_policy_paint_policy_triple_compare(struct render_policy_activate_policy_paint_policy_triple a, struct render_policy_activate_policy_paint_policy_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct str_id_size_map str_id_size_map_clone(struct str_id_size_map x) {
    struct str_id_size_map copy = COPY(x);
    return copy;
}
bool str_id_size_map_equal(struct str_id_size_map a, struct str_id_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(str_id_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int str_id_size_map_compare(struct str_id_size_map a, struct str_id_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = str_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_code_x1 plan_code_x1_clone(const struct plan_code_x1 *x) {
    return *x;
}
bool plan_code_x1_equal(const struct plan_code_x1 *a, const struct plan_code_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_code_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int plan_code_x1_compare(const struct plan_code_x1 *a, const struct plan_code_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_code_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct plan_code_x2 plan_code_x2_clone(const struct plan_code_x2 *x) {
    return *x;
}
bool plan_code_x2_equal(const struct plan_code_x2 *a, const struct plan_code_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_code_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int plan_code_x2_compare(const struct plan_code_x2 *a, const struct plan_code_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_code_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct plan_code_x8 plan_code_x8_clone(const struct plan_code_x8 *x) {
    return *x;
}
bool plan_code_x8_equal(const struct plan_code_x8 *a, const struct plan_code_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_code_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int plan_code_x8_compare(const struct plan_code_x8 *a, const struct plan_code_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_code_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_plan_value_list_plan_value_ref_triple slice_plan_value_list_plan_value_ref_triple_clone(const struct slice_plan_value_list_plan_value_ref_triple *x) {
    struct slice_plan_value_list_plan_value_ref_triple copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool slice_plan_value_list_plan_value_ref_triple_equal(const struct slice_plan_value_list_plan_value_ref_triple *a, const struct slice_plan_value_list_plan_value_ref_triple *b) {
    return slice_equal(a->first, b->first) && plan_value_list_equal(a->second, b->second) && (a->third == b->third || (a->third && b->third && plan_value_equal(a->third, b->third)));
}
int slice_plan_value_list_plan_value_ref_triple_compare(const struct slice_plan_value_list_plan_value_ref_triple *a, const struct slice_plan_value_list_plan_value_ref_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = plan_value_list_compare(a->second, b->second);
    return order ? order : (!a->third || !b->third ? !!a->third - !!b->third : plan_value_compare(a->third, b->third));
}
struct slice_plan_value_list_plan_value_ref_triple_option slice_plan_value_list_plan_value_ref_triple_option_clone(struct slice_plan_value_list_plan_value_ref_triple_option x) {
    struct slice_plan_value_list_plan_value_ref_triple_option copy = x;
    if (copy.some) copy.value = slice_plan_value_list_plan_value_ref_triple_clone(&copy.value);
    return copy;
}
bool slice_plan_value_list_plan_value_ref_triple_option_equal(struct slice_plan_value_list_plan_value_ref_triple_option a, struct slice_plan_value_list_plan_value_ref_triple_option b) {
    return a.some == b.some && (!a.some || slice_plan_value_list_plan_value_ref_triple_equal(&a.value, &b.value));
}
int slice_plan_value_list_plan_value_ref_triple_option_compare(struct slice_plan_value_list_plan_value_ref_triple_option a, struct slice_plan_value_list_plan_value_ref_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_plan_value_list_plan_value_ref_triple_compare(&a.value, &b.value);
}
struct slice_plan_value_list_pair_option slice_plan_value_list_pair_option_clone(struct slice_plan_value_list_pair_option x) {
    struct slice_plan_value_list_pair_option copy = x;
    if (copy.some) copy.value = slice_plan_value_list_pair_clone(&copy.value);
    return copy;
}
bool slice_plan_value_list_pair_option_equal(struct slice_plan_value_list_pair_option a, struct slice_plan_value_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_plan_value_list_pair_equal(&a.value, &b.value));
}
int slice_plan_value_list_pair_option_compare(struct slice_plan_value_list_pair_option a, struct slice_plan_value_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_plan_value_list_pair_compare(&a.value, &b.value);
}
struct u32_str_id_option_pair u32_str_id_option_pair_clone(struct u32_str_id_option_pair x) {
    return x;
}
bool u32_str_id_option_pair_equal(struct u32_str_id_option_pair a, struct u32_str_id_option_pair b) {
    return a.first == b.first && str_id_option_equal(a.second, b.second);
}
int u32_str_id_option_pair_compare(struct u32_str_id_option_pair a, struct u32_str_id_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : str_id_option_compare(a.second, b.second);
}
struct u32_str_id_option_pair_option u32_str_id_option_pair_option_clone(struct u32_str_id_option_pair_option x) {
    return x;
}
bool u32_str_id_option_pair_option_equal(struct u32_str_id_option_pair_option a, struct u32_str_id_option_pair_option b) {
    return a.some == b.some && (!a.some || u32_str_id_option_pair_equal(a.value, b.value));
}
int u32_str_id_option_pair_option_compare(struct u32_str_id_option_pair_option a, struct u32_str_id_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_str_id_option_pair_compare(a.value, b.value);
}
struct u32_u32_str_id_option_pair_pair_option_x64_box_list u32_u32_str_id_option_pair_pair_option_x64_box_list_clone(struct u32_u32_str_id_option_pair_pair_option_x64_box_list x) {
    struct u32_u32_str_id_option_pair_pair_option_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool u32_u32_str_id_option_pair_pair_option_x64_box_list_equal(struct u32_u32_str_id_option_pair_pair_option_x64_box_list a, struct u32_u32_str_id_option_pair_pair_option_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_u32_str_id_option_pair_pair_option_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u32_u32_str_id_option_pair_pair_option_x64_box_list_compare(struct u32_u32_str_id_option_pair_pair_option_x64_box_list a, struct u32_u32_str_id_option_pair_pair_option_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_u32_str_id_option_pair_pair_option_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_str_id_option_pair_pair u32_u32_str_id_option_pair_pair_clone(struct u32_u32_str_id_option_pair_pair x) {
    return x;
}
bool u32_u32_str_id_option_pair_pair_equal(struct u32_u32_str_id_option_pair_pair a, struct u32_u32_str_id_option_pair_pair b) {
    return a.first == b.first && u32_str_id_option_pair_equal(a.second, b.second);
}
int u32_u32_str_id_option_pair_pair_compare(struct u32_u32_str_id_option_pair_pair a, struct u32_u32_str_id_option_pair_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u32_str_id_option_pair_compare(a.second, b.second);
}
struct u32_u32_str_id_option_pair_pair_option u32_u32_str_id_option_pair_pair_option_clone(struct u32_u32_str_id_option_pair_pair_option x) {
    return x;
}
bool u32_u32_str_id_option_pair_pair_option_equal(struct u32_u32_str_id_option_pair_pair_option a, struct u32_u32_str_id_option_pair_pair_option b) {
    return a.some == b.some && (!a.some || u32_u32_str_id_option_pair_pair_equal(a.value, b.value));
}
int u32_u32_str_id_option_pair_pair_option_compare(struct u32_u32_str_id_option_pair_pair_option a, struct u32_u32_str_id_option_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_str_id_option_pair_pair_compare(a.value, b.value);
}
struct u32_u32_str_id_option_pair_pair_option_x64 u32_u32_str_id_option_pair_pair_option_x64_clone(const struct u32_u32_str_id_option_pair_pair_option_x64 *x) {
    return *x;
}
bool u32_u32_str_id_option_pair_pair_option_x64_equal(const struct u32_u32_str_id_option_pair_pair_option_x64 *a, const struct u32_u32_str_id_option_pair_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_u32_str_id_option_pair_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_u32_str_id_option_pair_pair_option_x64_compare(const struct u32_u32_str_id_option_pair_pair_option_x64 *a, const struct u32_u32_str_id_option_pair_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_u32_str_id_option_pair_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct type_kind_detail_pair_option_list type_kind_detail_pair_option_list_clone(struct type_kind_detail_pair_option_list x) {
    struct type_kind_detail_pair_option_list copy = COPY(x);
    return copy;
}
bool type_kind_detail_pair_option_list_equal(struct type_kind_detail_pair_option_list a, struct type_kind_detail_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(type_kind_detail_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int type_kind_detail_pair_option_list_compare(struct type_kind_detail_pair_option_list a, struct type_kind_detail_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = type_kind_detail_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_plan_code_bool_triple_list_option u32_option_plan_code_bool_triple_list_option_clone(struct u32_option_plan_code_bool_triple_list_option x) {
    struct u32_option_plan_code_bool_triple_list_option copy = x;
    if (copy.some) copy.value = u32_option_plan_code_bool_triple_list_clone(copy.value);
    return copy;
}
bool u32_option_plan_code_bool_triple_list_option_equal(struct u32_option_plan_code_bool_triple_list_option a, struct u32_option_plan_code_bool_triple_list_option b) {
    return a.some == b.some && (!a.some || u32_option_plan_code_bool_triple_list_equal(a.value, b.value));
}
int u32_option_plan_code_bool_triple_list_option_compare(struct u32_option_plan_code_bool_triple_list_option a, struct u32_option_plan_code_bool_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_option_plan_code_bool_triple_list_compare(a.value, b.value);
}
struct u32_u32_str_id_option_pair_pair_option_option u32_u32_str_id_option_pair_pair_option_option_clone(struct u32_u32_str_id_option_pair_pair_option_option x) {
    return x;
}
bool u32_u32_str_id_option_pair_pair_option_option_equal(struct u32_u32_str_id_option_pair_pair_option_option a, struct u32_u32_str_id_option_pair_pair_option_option b) {
    return a.some == b.some && (!a.some || u32_u32_str_id_option_pair_pair_option_equal(a.value, b.value));
}
int u32_u32_str_id_option_pair_pair_option_option_compare(struct u32_u32_str_id_option_pair_pair_option_option a, struct u32_u32_str_id_option_pair_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_str_id_option_pair_pair_option_compare(a.value, b.value);
}
struct slice_plan_value_ref_pair slice_plan_value_ref_pair_clone(struct slice_plan_value_ref_pair x) {
    return x;
}
bool slice_plan_value_ref_pair_equal(struct slice_plan_value_ref_pair a, struct slice_plan_value_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && plan_value_equal(a.second, b.second)));
}
int slice_plan_value_ref_pair_compare(struct slice_plan_value_ref_pair a, struct slice_plan_value_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : plan_value_compare(a.second, b.second));
}
struct slice_plan_value_ref_pair_option slice_plan_value_ref_pair_option_clone(struct slice_plan_value_ref_pair_option x) {
    return x;
}
bool slice_plan_value_ref_pair_option_equal(struct slice_plan_value_ref_pair_option a, struct slice_plan_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || slice_plan_value_ref_pair_equal(a.value, b.value));
}
int slice_plan_value_ref_pair_option_compare(struct slice_plan_value_ref_pair_option a, struct slice_plan_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_plan_value_ref_pair_compare(a.value, b.value);
}
struct plan_value_ref_size_pair plan_value_ref_size_pair_clone(struct plan_value_ref_size_pair x) {
    return x;
}
bool plan_value_ref_size_pair_equal(struct plan_value_ref_size_pair a, struct plan_value_ref_size_pair b) {
    return (a.first == b.first || (a.first && b.first && plan_value_equal(a.first, b.first))) && a.second == b.second;
}
int plan_value_ref_size_pair_compare(struct plan_value_ref_size_pair a, struct plan_value_ref_size_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : plan_value_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct plan_value_ref_size_pair_option plan_value_ref_size_pair_option_clone(struct plan_value_ref_size_pair_option x) {
    return x;
}
bool plan_value_ref_size_pair_option_equal(struct plan_value_ref_size_pair_option a, struct plan_value_ref_size_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_ref_size_pair_equal(a.value, b.value));
}
int plan_value_ref_size_pair_option_compare(struct plan_value_ref_size_pair_option a, struct plan_value_ref_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_ref_size_pair_compare(a.value, b.value);
}
struct size_u64_pair_u8_list_plan_value_pair_list_map size_u64_pair_u8_list_plan_value_pair_list_map_clone(struct size_u64_pair_u8_list_plan_value_pair_list_map x) {
    struct size_u64_pair_u8_list_plan_value_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u8_list_plan_value_pair_list_clone(item->value);
    }
    return copy;
}
bool size_u64_pair_u8_list_plan_value_pair_list_map_equal(struct size_u64_pair_u8_list_plan_value_pair_list_map a, struct size_u64_pair_u8_list_plan_value_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u64_pair_equal(a.at[i].key, b.at[i].key) && u8_list_plan_value_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_u64_pair_u8_list_plan_value_pair_list_map_compare(struct size_u64_pair_u8_list_plan_value_pair_list_map a, struct size_u64_pair_u8_list_plan_value_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u64_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u8_list_plan_value_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_list_plan_value_pair_list u8_list_plan_value_pair_list_clone(struct u8_list_plan_value_pair_list x) {
    struct u8_list_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = u8_list_plan_value_pair_clone(item);
    return copy;
}
bool u8_list_plan_value_pair_list_equal(struct u8_list_plan_value_pair_list a, struct u8_list_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_list_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u8_list_plan_value_pair_list_compare(struct u8_list_plan_value_pair_list a, struct u8_list_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_list_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_list_plan_value_pair u8_list_plan_value_pair_clone(const struct u8_list_plan_value_pair *x) {
    struct u8_list_plan_value_pair copy = *x;
    copy.first = u8_list_clone(copy.first);
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool u8_list_plan_value_pair_equal(const struct u8_list_plan_value_pair *a, const struct u8_list_plan_value_pair *b) {
    return u8_list_equal(a->first, b->first) && plan_value_equal(&a->second, &b->second);
}
int u8_list_plan_value_pair_compare(const struct u8_list_plan_value_pair *a, const struct u8_list_plan_value_pair *b) {
    int order = u8_list_compare(a->first, b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct plan_value_slice_result plan_value_slice_result_clone(const struct plan_value_slice_result *x) {
    struct plan_value_slice_result copy = *x;
    if (copy.ok) copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool plan_value_slice_result_equal(const struct plan_value_slice_result *a, const struct plan_value_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? plan_value_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int plan_value_slice_result_compare(const struct plan_value_slice_result *a, const struct plan_value_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? plan_value_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct plan_value_slice_result_option plan_value_slice_result_option_clone(struct plan_value_slice_result_option x) {
    struct plan_value_slice_result_option copy = x;
    if (copy.some) copy.value = plan_value_slice_result_clone(&copy.value);
    return copy;
}
bool plan_value_slice_result_option_equal(struct plan_value_slice_result_option a, struct plan_value_slice_result_option b) {
    return a.some == b.some && (!a.some || plan_value_slice_result_equal(&a.value, &b.value));
}
int plan_value_slice_result_option_compare(struct plan_value_slice_result_option a, struct plan_value_slice_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_slice_result_compare(&a.value, &b.value);
}
struct plan_value_slice_result_option_option plan_value_slice_result_option_option_clone(struct plan_value_slice_result_option_option x) {
    struct plan_value_slice_result_option_option copy = x;
    if (copy.some) copy.value = plan_value_slice_result_option_clone(copy.value);
    return copy;
}
bool plan_value_slice_result_option_option_equal(struct plan_value_slice_result_option_option a, struct plan_value_slice_result_option_option b) {
    return a.some == b.some && (!a.some || plan_value_slice_result_option_equal(a.value, b.value));
}
int plan_value_slice_result_option_option_compare(struct plan_value_slice_result_option_option a, struct plan_value_slice_result_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_slice_result_option_compare(a.value, b.value);
}
struct plan_value_size_pair plan_value_size_pair_clone(const struct plan_value_size_pair *x) {
    struct plan_value_size_pair copy = *x;
    copy.first = plan_value_clone(&copy.first);
    return copy;
}
bool plan_value_size_pair_equal(const struct plan_value_size_pair *a, const struct plan_value_size_pair *b) {
    return plan_value_equal(&a->first, &b->first) && a->second == b->second;
}
int plan_value_size_pair_compare(const struct plan_value_size_pair *a, const struct plan_value_size_pair *b) {
    int order = plan_value_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct plan_value_size_pair_option plan_value_size_pair_option_clone(struct plan_value_size_pair_option x) {
    struct plan_value_size_pair_option copy = x;
    if (copy.some) copy.value = plan_value_size_pair_clone(&copy.value);
    return copy;
}
bool plan_value_size_pair_option_equal(struct plan_value_size_pair_option a, struct plan_value_size_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_size_pair_equal(&a.value, &b.value));
}
int plan_value_size_pair_option_compare(struct plan_value_size_pair_option a, struct plan_value_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_size_pair_compare(&a.value, &b.value);
}
struct plan_value_option_option plan_value_option_option_clone(struct plan_value_option_option x) {
    struct plan_value_option_option copy = x;
    if (copy.some) copy.value = plan_value_option_clone(copy.value);
    return copy;
}
bool plan_value_option_option_equal(struct plan_value_option_option a, struct plan_value_option_option b) {
    return a.some == b.some && (!a.some || plan_value_option_equal(a.value, b.value));
}
int plan_value_option_option_compare(struct plan_value_option_option a, struct plan_value_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_option_compare(a.value, b.value);
}
struct opcode_u64_x3_pair opcode_u64_x3_pair_clone(const struct opcode_u64_x3_pair *x) {
    return *x;
}
bool opcode_u64_x3_pair_equal(const struct opcode_u64_x3_pair *a, const struct opcode_u64_x3_pair *b) {
    return a->first == b->first && u64_x3_equal(&a->second, &b->second);
}
int opcode_u64_x3_pair_compare(const struct opcode_u64_x3_pair *a, const struct opcode_u64_x3_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u64_x3_compare(&a->second, &b->second);
}
struct page_page_page_page_pair page_page_page_page_pair_clone(const struct page_page_page_page_pair *x) {
    return *x;
}
bool page_page_page_page_pair_equal(const struct page_page_page_page_pair *a, const struct page_page_page_page_pair *b) {
    return page_page_equal(a->first, b->first) && page_page_equal(a->second, b->second);
}
int page_page_page_page_pair_compare(const struct page_page_page_page_pair *a, const struct page_page_page_page_pair *b) {
    int order = page_page_compare(a->first, b->first);
    return order ? order : page_page_compare(a->second, b->second);
}
struct page_page_page_page_pair_option page_page_page_page_pair_option_clone(struct page_page_page_page_pair_option x) {
    return x;
}
bool page_page_page_page_pair_option_equal(struct page_page_page_page_pair_option a, struct page_page_page_page_pair_option b) {
    return a.some == b.some && (!a.some || page_page_page_page_pair_equal(&a.value, &b.value));
}
int page_page_page_page_pair_option_compare(struct page_page_page_page_pair_option a, struct page_page_page_page_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return page_page_page_page_pair_compare(&a.value, &b.value);
}
struct plan_value_list_size_pair plan_value_list_size_pair_clone(const struct plan_value_list_size_pair *x) {
    struct plan_value_list_size_pair copy = *x;
    copy.first = plan_value_list_clone(copy.first);
    return copy;
}
bool plan_value_list_size_pair_equal(const struct plan_value_list_size_pair *a, const struct plan_value_list_size_pair *b) {
    return plan_value_list_equal(a->first, b->first) && a->second == b->second;
}
int plan_value_list_size_pair_compare(const struct plan_value_list_size_pair *a, const struct plan_value_list_size_pair *b) {
    int order = plan_value_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct plan_value_list_size_pair_option plan_value_list_size_pair_option_clone(struct plan_value_list_size_pair_option x) {
    struct plan_value_list_size_pair_option copy = x;
    if (copy.some) copy.value = plan_value_list_size_pair_clone(&copy.value);
    return copy;
}
bool plan_value_list_size_pair_option_equal(struct plan_value_list_size_pair_option a, struct plan_value_list_size_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_list_size_pair_equal(&a.value, &b.value));
}
int plan_value_list_size_pair_option_compare(struct plan_value_list_size_pair_option a, struct plan_value_list_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_list_size_pair_compare(&a.value, &b.value);
}
struct plan_value_x4 plan_value_x4_clone(const struct plan_value_x4 *x) {
    struct plan_value_x4 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = plan_value_clone(&copy.at[i]);
    return copy;
}
bool plan_value_x4_equal(const struct plan_value_x4 *a, const struct plan_value_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_value_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int plan_value_x4_compare(const struct plan_value_x4 *a, const struct plan_value_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_value_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct plan_value_ref_list plan_value_ref_list_clone(struct plan_value_ref_list x) {
    struct plan_value_ref_list copy = COPY(x);
    return copy;
}
bool plan_value_ref_list_equal(struct plan_value_ref_list a, struct plan_value_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && plan_value_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int plan_value_ref_list_compare(struct plan_value_ref_list a, struct plan_value_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : plan_value_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_x5 plan_value_x5_clone(const struct plan_value_x5 *x) {
    struct plan_value_x5 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = plan_value_clone(&copy.at[i]);
    return copy;
}
bool plan_value_x5_equal(const struct plan_value_x5 *a, const struct plan_value_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_value_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int plan_value_x5_compare(const struct plan_value_x5 *a, const struct plan_value_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_value_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct plan_value_x5_option plan_value_x5_option_clone(struct plan_value_x5_option x) {
    struct plan_value_x5_option copy = x;
    if (copy.some) copy.value = plan_value_x5_clone(&copy.value);
    return copy;
}
bool plan_value_x5_option_equal(struct plan_value_x5_option a, struct plan_value_x5_option b) {
    return a.some == b.some && (!a.some || plan_value_x5_equal(&a.value, &b.value));
}
int plan_value_x5_option_compare(struct plan_value_x5_option a, struct plan_value_x5_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_x5_compare(&a.value, &b.value);
}
struct plan_value_option_bool_pair plan_value_option_bool_pair_clone(const struct plan_value_option_bool_pair *x) {
    struct plan_value_option_bool_pair copy = *x;
    copy.first = plan_value_option_clone(copy.first);
    return copy;
}
bool plan_value_option_bool_pair_equal(const struct plan_value_option_bool_pair *a, const struct plan_value_option_bool_pair *b) {
    return plan_value_option_equal(a->first, b->first) && a->second == b->second;
}
int plan_value_option_bool_pair_compare(const struct plan_value_option_bool_pair *a, const struct plan_value_option_bool_pair *b) {
    int order = plan_value_option_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct plan_value_plan_value_pair plan_value_plan_value_pair_clone(const struct plan_value_plan_value_pair *x) {
    struct plan_value_plan_value_pair copy = *x;
    copy.first = plan_value_clone(&copy.first);
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool plan_value_plan_value_pair_equal(const struct plan_value_plan_value_pair *a, const struct plan_value_plan_value_pair *b) {
    return plan_value_equal(&a->first, &b->first) && plan_value_equal(&a->second, &b->second);
}
int plan_value_plan_value_pair_compare(const struct plan_value_plan_value_pair *a, const struct plan_value_plan_value_pair *b) {
    int order = plan_value_compare(&a->first, &b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct plan_value_plan_value_pair_option plan_value_plan_value_pair_option_clone(struct plan_value_plan_value_pair_option x) {
    struct plan_value_plan_value_pair_option copy = x;
    if (copy.some) copy.value = plan_value_plan_value_pair_clone(&copy.value);
    return copy;
}
bool plan_value_plan_value_pair_option_equal(struct plan_value_plan_value_pair_option a, struct plan_value_plan_value_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_plan_value_pair_equal(&a.value, &b.value));
}
int plan_value_plan_value_pair_option_compare(struct plan_value_plan_value_pair_option a, struct plan_value_plan_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_plan_value_pair_compare(&a.value, &b.value);
}
struct component_uses_row_ref_u32_pair_list component_uses_row_ref_u32_pair_list_clone(struct component_uses_row_ref_u32_pair_list x) {
    struct component_uses_row_ref_u32_pair_list copy = COPY(x);
    return copy;
}
bool component_uses_row_ref_u32_pair_list_equal(struct component_uses_row_ref_u32_pair_list a, struct component_uses_row_ref_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_uses_row_ref_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int component_uses_row_ref_u32_pair_list_compare(struct component_uses_row_ref_u32_pair_list a, struct component_uses_row_ref_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_uses_row_ref_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_uses_row_ref_u32_pair component_uses_row_ref_u32_pair_clone(struct component_uses_row_ref_u32_pair x) {
    return x;
}
bool component_uses_row_ref_u32_pair_equal(struct component_uses_row_ref_u32_pair a, struct component_uses_row_ref_u32_pair b) {
    return (a.first == b.first || (a.first && b.first && component_uses_row_equal(a.first, b.first))) && a.second == b.second;
}
int component_uses_row_ref_u32_pair_compare(struct component_uses_row_ref_u32_pair a, struct component_uses_row_ref_u32_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : component_uses_row_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct opcode_u64_pair opcode_u64_pair_clone(struct opcode_u64_pair x) {
    return x;
}
bool opcode_u64_pair_equal(struct opcode_u64_pair a, struct opcode_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int opcode_u64_pair_compare(struct opcode_u64_pair a, struct opcode_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct opcode_u64_pair_option opcode_u64_pair_option_clone(struct opcode_u64_pair_option x) {
    return x;
}
bool opcode_u64_pair_option_equal(struct opcode_u64_pair_option a, struct opcode_u64_pair_option b) {
    return a.some == b.some && (!a.some || opcode_u64_pair_equal(a.value, b.value));
}
int opcode_u64_pair_option_compare(struct opcode_u64_pair_option a, struct opcode_u64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return opcode_u64_pair_compare(a.value, b.value);
}
struct u32_plan_value_list_pair u32_plan_value_list_pair_clone(const struct u32_plan_value_list_pair *x) {
    struct u32_plan_value_list_pair copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool u32_plan_value_list_pair_equal(const struct u32_plan_value_list_pair *a, const struct u32_plan_value_list_pair *b) {
    return a->first == b->first && plan_value_list_equal(a->second, b->second);
}
int u32_plan_value_list_pair_compare(const struct u32_plan_value_list_pair *a, const struct u32_plan_value_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : plan_value_list_compare(a->second, b->second);
}
struct plan_value_size_set_pair_option_list plan_value_size_set_pair_option_list_clone(struct plan_value_size_set_pair_option_list x) {
    struct plan_value_size_set_pair_option_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_size_set_pair_option_clone((*item));
    return copy;
}
bool plan_value_size_set_pair_option_list_equal(struct plan_value_size_set_pair_option_list a, struct plan_value_size_set_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_size_set_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int plan_value_size_set_pair_option_list_compare(struct plan_value_size_set_pair_option_list a, struct plan_value_size_set_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_size_set_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_size_set_pair plan_value_size_set_pair_clone(const struct plan_value_size_set_pair *x) {
    struct plan_value_size_set_pair copy = *x;
    copy.first = plan_value_clone(&copy.first);
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool plan_value_size_set_pair_equal(const struct plan_value_size_set_pair *a, const struct plan_value_size_set_pair *b) {
    return plan_value_equal(&a->first, &b->first) && size_set_equal(a->second, b->second);
}
int plan_value_size_set_pair_compare(const struct plan_value_size_set_pair *a, const struct plan_value_size_set_pair *b) {
    int order = plan_value_compare(&a->first, &b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct plan_value_size_set_pair_option plan_value_size_set_pair_option_clone(struct plan_value_size_set_pair_option x) {
    struct plan_value_size_set_pair_option copy = x;
    if (copy.some) copy.value = plan_value_size_set_pair_clone(&copy.value);
    return copy;
}
bool plan_value_size_set_pair_option_equal(struct plan_value_size_set_pair_option a, struct plan_value_size_set_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_size_set_pair_equal(&a.value, &b.value));
}
int plan_value_size_set_pair_option_compare(struct plan_value_size_set_pair_option a, struct plan_value_size_set_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_size_set_pair_compare(&a.value, &b.value);
}
struct plan_code_u32_option_pair_list plan_code_u32_option_pair_list_clone(struct plan_code_u32_option_pair_list x) {
    struct plan_code_u32_option_pair_list copy = COPY(x);
    return copy;
}
bool plan_code_u32_option_pair_list_equal(struct plan_code_u32_option_pair_list a, struct plan_code_u32_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_code_u32_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int plan_code_u32_option_pair_list_compare(struct plan_code_u32_option_pair_list a, struct plan_code_u32_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_code_u32_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_code_u32_option_pair plan_code_u32_option_pair_clone(struct plan_code_u32_option_pair x) {
    return x;
}
bool plan_code_u32_option_pair_equal(struct plan_code_u32_option_pair a, struct plan_code_u32_option_pair b) {
    return plan_code_equal(a.first, b.first) && u32_option_equal(a.second, b.second);
}
int plan_code_u32_option_pair_compare(struct plan_code_u32_option_pair a, struct plan_code_u32_option_pair b) {
    int order = plan_code_compare(a.first, b.first);
    return order ? order : u32_option_compare(a.second, b.second);
}
struct slice_plan_value_option_pair slice_plan_value_option_pair_clone(const struct slice_plan_value_option_pair *x) {
    struct slice_plan_value_option_pair copy = *x;
    copy.second = plan_value_option_clone(copy.second);
    return copy;
}
bool slice_plan_value_option_pair_equal(const struct slice_plan_value_option_pair *a, const struct slice_plan_value_option_pair *b) {
    return slice_equal(a->first, b->first) && plan_value_option_equal(a->second, b->second);
}
int slice_plan_value_option_pair_compare(const struct slice_plan_value_option_pair *a, const struct slice_plan_value_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : plan_value_option_compare(a->second, b->second);
}
struct slice_plan_value_option_pair_option slice_plan_value_option_pair_option_clone(struct slice_plan_value_option_pair_option x) {
    struct slice_plan_value_option_pair_option copy = x;
    if (copy.some) copy.value = slice_plan_value_option_pair_clone(&copy.value);
    return copy;
}
bool slice_plan_value_option_pair_option_equal(struct slice_plan_value_option_pair_option a, struct slice_plan_value_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_plan_value_option_pair_equal(&a.value, &b.value));
}
int slice_plan_value_option_pair_option_compare(struct slice_plan_value_option_pair_option a, struct slice_plan_value_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_plan_value_option_pair_compare(&a.value, &b.value);
}
struct u32_slice_u32_option_plan_value_option_tuple u32_slice_u32_option_plan_value_option_tuple_clone(const struct u32_slice_u32_option_plan_value_option_tuple *x) {
    struct u32_slice_u32_option_plan_value_option_tuple copy = *x;
    copy.fourth = plan_value_option_clone(copy.fourth);
    return copy;
}
bool u32_slice_u32_option_plan_value_option_tuple_equal(const struct u32_slice_u32_option_plan_value_option_tuple *a, const struct u32_slice_u32_option_plan_value_option_tuple *b) {
    return a->first == b->first && slice_equal(a->second, b->second) && u32_option_equal(a->third, b->third) && plan_value_option_equal(a->fourth, b->fourth);
}
int u32_slice_u32_option_plan_value_option_tuple_compare(const struct u32_slice_u32_option_plan_value_option_tuple *a, const struct u32_slice_u32_option_plan_value_option_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = u32_option_compare(a->third, b->third);
    return order ? order : plan_value_option_compare(a->fourth, b->fourth);
}
struct event_kind_slice_pair event_kind_slice_pair_clone(struct event_kind_slice_pair x) {
    return x;
}
bool event_kind_slice_pair_equal(struct event_kind_slice_pair a, struct event_kind_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int event_kind_slice_pair_compare(struct event_kind_slice_pair a, struct event_kind_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct event_kind_slice_pair_x5 event_kind_slice_pair_x5_clone(const struct event_kind_slice_pair_x5 *x) {
    return *x;
}
bool event_kind_slice_pair_x5_equal(const struct event_kind_slice_pair_x5 *a, const struct event_kind_slice_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(event_kind_slice_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int event_kind_slice_pair_x5_compare(const struct event_kind_slice_pair_x5 *a, const struct event_kind_slice_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = event_kind_slice_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct event_kind_slice_pair_x3 event_kind_slice_pair_x3_clone(const struct event_kind_slice_pair_x3 *x) {
    return *x;
}
bool event_kind_slice_pair_x3_equal(const struct event_kind_slice_pair_x3 *a, const struct event_kind_slice_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(event_kind_slice_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int event_kind_slice_pair_x3_compare(const struct event_kind_slice_pair_x3 *a, const struct event_kind_slice_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = event_kind_slice_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_nodes_row_pair_list u32_nodes_row_pair_list_clone(struct u32_nodes_row_pair_list x) {
    struct u32_nodes_row_pair_list copy = COPY(x);
    return copy;
}
bool u32_nodes_row_pair_list_equal(struct u32_nodes_row_pair_list a, struct u32_nodes_row_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_nodes_row_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_nodes_row_pair_list_compare(struct u32_nodes_row_pair_list a, struct u32_nodes_row_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_nodes_row_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_nodes_row_pair u32_nodes_row_pair_clone(const struct u32_nodes_row_pair *x) {
    return *x;
}
bool u32_nodes_row_pair_equal(const struct u32_nodes_row_pair *a, const struct u32_nodes_row_pair *b) {
    return a->first == b->first && nodes_row_equal(&a->second, &b->second);
}
int u32_nodes_row_pair_compare(const struct u32_nodes_row_pair *a, const struct u32_nodes_row_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : nodes_row_compare(&a->second, &b->second);
}
struct nodes_row_option nodes_row_option_clone(struct nodes_row_option x) {
    return x;
}
bool nodes_row_option_equal(struct nodes_row_option a, struct nodes_row_option b) {
    return a.some == b.some && (!a.some || nodes_row_equal(&a.value, &b.value));
}
int nodes_row_option_compare(struct nodes_row_option a, struct nodes_row_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return nodes_row_compare(&a.value, &b.value);
}
struct u32_bindings_row_pair u32_bindings_row_pair_clone(struct u32_bindings_row_pair x) {
    return x;
}
bool u32_bindings_row_pair_equal(struct u32_bindings_row_pair a, struct u32_bindings_row_pair b) {
    return a.first == b.first && bindings_row_equal(a.second, b.second);
}
int u32_bindings_row_pair_compare(struct u32_bindings_row_pair a, struct u32_bindings_row_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : bindings_row_compare(a.second, b.second);
}
struct u32_bindings_row_pair_option u32_bindings_row_pair_option_clone(struct u32_bindings_row_pair_option x) {
    return x;
}
bool u32_bindings_row_pair_option_equal(struct u32_bindings_row_pair_option a, struct u32_bindings_row_pair_option b) {
    return a.some == b.some && (!a.some || u32_bindings_row_pair_equal(a.value, b.value));
}
int u32_bindings_row_pair_option_compare(struct u32_bindings_row_pair_option a, struct u32_bindings_row_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_bindings_row_pair_compare(a.value, b.value);
}
struct u64_opcode_u64_triple_list u64_opcode_u64_triple_list_clone(struct u64_opcode_u64_triple_list x) {
    struct u64_opcode_u64_triple_list copy = COPY(x);
    return copy;
}
bool u64_opcode_u64_triple_list_equal(struct u64_opcode_u64_triple_list a, struct u64_opcode_u64_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_opcode_u64_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_opcode_u64_triple_list_compare(struct u64_opcode_u64_triple_list a, struct u64_opcode_u64_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_opcode_u64_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_opcode_u64_triple u64_opcode_u64_triple_clone(struct u64_opcode_u64_triple x) {
    return x;
}
bool u64_opcode_u64_triple_equal(struct u64_opcode_u64_triple a, struct u64_opcode_u64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u64_opcode_u64_triple_compare(struct u64_opcode_u64_triple a, struct u64_opcode_u64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_clone(const struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple *x) {
    struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple copy = *x;
    copy.first = u64_opcode_u64_triple_list_clone(copy.first);
    return copy;
}
bool u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_equal(const struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple *a, const struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple *b) {
    return u64_opcode_u64_triple_list_equal(a->first, b->first) && u64_opcode_u64_triple_equal(a->second, b->second) && u64_opcode_u64_triple_equal(a->third, b->third);
}
int u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_compare(const struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple *a, const struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple *b) {
    int order = u64_opcode_u64_triple_list_compare(a->first, b->first);
    if (!order) order = u64_opcode_u64_triple_compare(a->second, b->second);
    return order ? order : u64_opcode_u64_triple_compare(a->third, b->third);
}
struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option_clone(struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option x) {
    struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option copy = x;
    if (copy.some) copy.value = u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_clone(&copy.value);
    return copy;
}
bool u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option_equal(struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option a, struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option b) {
    return a.some == b.some && (!a.some || u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_equal(&a.value, &b.value));
}
int u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option_compare(struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option a, struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_compare(&a.value, &b.value);
}
struct plan_value_x2 plan_value_x2_clone(const struct plan_value_x2 *x) {
    struct plan_value_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = plan_value_clone(&copy.at[i]);
    return copy;
}
bool plan_value_x2_equal(const struct plan_value_x2 *a, const struct plan_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_value_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int plan_value_x2_compare(const struct plan_value_x2 *a, const struct plan_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_value_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_opcode_u64_triple_list_plan_value_x2_pair u64_opcode_u64_triple_list_plan_value_x2_pair_clone(const struct u64_opcode_u64_triple_list_plan_value_x2_pair *x) {
    struct u64_opcode_u64_triple_list_plan_value_x2_pair copy = *x;
    copy.first = u64_opcode_u64_triple_list_clone(copy.first);
    copy.second = plan_value_x2_clone(&copy.second);
    return copy;
}
bool u64_opcode_u64_triple_list_plan_value_x2_pair_equal(const struct u64_opcode_u64_triple_list_plan_value_x2_pair *a, const struct u64_opcode_u64_triple_list_plan_value_x2_pair *b) {
    return u64_opcode_u64_triple_list_equal(a->first, b->first) && plan_value_x2_equal(&a->second, &b->second);
}
int u64_opcode_u64_triple_list_plan_value_x2_pair_compare(const struct u64_opcode_u64_triple_list_plan_value_x2_pair *a, const struct u64_opcode_u64_triple_list_plan_value_x2_pair *b) {
    int order = u64_opcode_u64_triple_list_compare(a->first, b->first);
    return order ? order : plan_value_x2_compare(&a->second, &b->second);
}
struct u64_opcode_u64_triple_list_plan_value_x2_pair_option u64_opcode_u64_triple_list_plan_value_x2_pair_option_clone(struct u64_opcode_u64_triple_list_plan_value_x2_pair_option x) {
    struct u64_opcode_u64_triple_list_plan_value_x2_pair_option copy = x;
    if (copy.some) copy.value = u64_opcode_u64_triple_list_plan_value_x2_pair_clone(&copy.value);
    return copy;
}
bool u64_opcode_u64_triple_list_plan_value_x2_pair_option_equal(struct u64_opcode_u64_triple_list_plan_value_x2_pair_option a, struct u64_opcode_u64_triple_list_plan_value_x2_pair_option b) {
    return a.some == b.some && (!a.some || u64_opcode_u64_triple_list_plan_value_x2_pair_equal(&a.value, &b.value));
}
int u64_opcode_u64_triple_list_plan_value_x2_pair_option_compare(struct u64_opcode_u64_triple_list_plan_value_x2_pair_option a, struct u64_opcode_u64_triple_list_plan_value_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_opcode_u64_triple_list_plan_value_x2_pair_compare(&a.value, &b.value);
}
struct u64_opcode_u64_triple_list_u64_pair u64_opcode_u64_triple_list_u64_pair_clone(const struct u64_opcode_u64_triple_list_u64_pair *x) {
    struct u64_opcode_u64_triple_list_u64_pair copy = *x;
    copy.first = u64_opcode_u64_triple_list_clone(copy.first);
    return copy;
}
bool u64_opcode_u64_triple_list_u64_pair_equal(const struct u64_opcode_u64_triple_list_u64_pair *a, const struct u64_opcode_u64_triple_list_u64_pair *b) {
    return u64_opcode_u64_triple_list_equal(a->first, b->first) && a->second == b->second;
}
int u64_opcode_u64_triple_list_u64_pair_compare(const struct u64_opcode_u64_triple_list_u64_pair *a, const struct u64_opcode_u64_triple_list_u64_pair *b) {
    int order = u64_opcode_u64_triple_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct u64_opcode_u64_triple_list_u64_pair_option u64_opcode_u64_triple_list_u64_pair_option_clone(struct u64_opcode_u64_triple_list_u64_pair_option x) {
    struct u64_opcode_u64_triple_list_u64_pair_option copy = x;
    if (copy.some) copy.value = u64_opcode_u64_triple_list_u64_pair_clone(&copy.value);
    return copy;
}
bool u64_opcode_u64_triple_list_u64_pair_option_equal(struct u64_opcode_u64_triple_list_u64_pair_option a, struct u64_opcode_u64_triple_list_u64_pair_option b) {
    return a.some == b.some && (!a.some || u64_opcode_u64_triple_list_u64_pair_equal(&a.value, &b.value));
}
int u64_opcode_u64_triple_list_u64_pair_option_compare(struct u64_opcode_u64_triple_list_u64_pair_option a, struct u64_opcode_u64_triple_list_u64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_opcode_u64_triple_list_u64_pair_compare(&a.value, &b.value);
}
struct plan_value_x2_option plan_value_x2_option_clone(struct plan_value_x2_option x) {
    struct plan_value_x2_option copy = x;
    if (copy.some) copy.value = plan_value_x2_clone(&copy.value);
    return copy;
}
bool plan_value_x2_option_equal(struct plan_value_x2_option a, struct plan_value_x2_option b) {
    return a.some == b.some && (!a.some || plan_value_x2_equal(&a.value, &b.value));
}
int plan_value_x2_option_compare(struct plan_value_x2_option a, struct plan_value_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_x2_compare(&a.value, &b.value);
}
struct plan_value_option_list plan_value_option_list_clone(struct plan_value_option_list x) {
    struct plan_value_option_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_option_clone((*item));
    return copy;
}
bool plan_value_option_list_equal(struct plan_value_option_list a, struct plan_value_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int plan_value_option_list_compare(struct plan_value_option_list a, struct plan_value_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_bool_pair_list plan_value_bool_pair_list_clone(struct plan_value_bool_pair_list x) {
    struct plan_value_bool_pair_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_bool_pair_clone(item);
    return copy;
}
bool plan_value_bool_pair_list_equal(struct plan_value_bool_pair_list a, struct plan_value_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_bool_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plan_value_bool_pair_list_compare(struct plan_value_bool_pair_list a, struct plan_value_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_bool_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_bool_pair_list_bool_pair plan_value_bool_pair_list_bool_pair_clone(const struct plan_value_bool_pair_list_bool_pair *x) {
    struct plan_value_bool_pair_list_bool_pair copy = *x;
    copy.first = plan_value_bool_pair_list_clone(copy.first);
    return copy;
}
bool plan_value_bool_pair_list_bool_pair_equal(const struct plan_value_bool_pair_list_bool_pair *a, const struct plan_value_bool_pair_list_bool_pair *b) {
    return plan_value_bool_pair_list_equal(a->first, b->first) && a->second == b->second;
}
int plan_value_bool_pair_list_bool_pair_compare(const struct plan_value_bool_pair_list_bool_pair *a, const struct plan_value_bool_pair_list_bool_pair *b) {
    int order = plan_value_bool_pair_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct plan_value_bool_pair_list_bool_pair_option plan_value_bool_pair_list_bool_pair_option_clone(struct plan_value_bool_pair_list_bool_pair_option x) {
    struct plan_value_bool_pair_list_bool_pair_option copy = x;
    if (copy.some) copy.value = plan_value_bool_pair_list_bool_pair_clone(&copy.value);
    return copy;
}
bool plan_value_bool_pair_list_bool_pair_option_equal(struct plan_value_bool_pair_list_bool_pair_option a, struct plan_value_bool_pair_list_bool_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_bool_pair_list_bool_pair_equal(&a.value, &b.value));
}
int plan_value_bool_pair_list_bool_pair_option_compare(struct plan_value_bool_pair_list_bool_pair_option a, struct plan_value_bool_pair_list_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_bool_pair_list_bool_pair_compare(&a.value, &b.value);
}
struct plan_value_bool_pair plan_value_bool_pair_clone(const struct plan_value_bool_pair *x) {
    struct plan_value_bool_pair copy = *x;
    copy.first = plan_value_clone(&copy.first);
    return copy;
}
bool plan_value_bool_pair_equal(const struct plan_value_bool_pair *a, const struct plan_value_bool_pair *b) {
    return plan_value_equal(&a->first, &b->first) && a->second == b->second;
}
int plan_value_bool_pair_compare(const struct plan_value_bool_pair *a, const struct plan_value_bool_pair *b) {
    int order = plan_value_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct plan_code_u32_option_pair_option plan_code_u32_option_pair_option_clone(struct plan_code_u32_option_pair_option x) {
    return x;
}
bool plan_code_u32_option_pair_option_equal(struct plan_code_u32_option_pair_option a, struct plan_code_u32_option_pair_option b) {
    return a.some == b.some && (!a.some || plan_code_u32_option_pair_equal(a.value, b.value));
}
int plan_code_u32_option_pair_option_compare(struct plan_code_u32_option_pair_option a, struct plan_code_u32_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_code_u32_option_pair_compare(a.value, b.value);
}
struct opcode_u64_pair_option_u32_slice_pair_x2_pair opcode_u64_pair_option_u32_slice_pair_x2_pair_clone(const struct opcode_u64_pair_option_u32_slice_pair_x2_pair *x) {
    return *x;
}
bool opcode_u64_pair_option_u32_slice_pair_x2_pair_equal(const struct opcode_u64_pair_option_u32_slice_pair_x2_pair *a, const struct opcode_u64_pair_option_u32_slice_pair_x2_pair *b) {
    return opcode_u64_pair_option_equal(a->first, b->first) && u32_slice_pair_x2_equal(&a->second, &b->second);
}
int opcode_u64_pair_option_u32_slice_pair_x2_pair_compare(const struct opcode_u64_pair_option_u32_slice_pair_x2_pair *a, const struct opcode_u64_pair_option_u32_slice_pair_x2_pair *b) {
    int order = opcode_u64_pair_option_compare(a->first, b->first);
    return order ? order : u32_slice_pair_x2_compare(&a->second, &b->second);
}
struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option opcode_u64_pair_option_u32_slice_pair_x2_pair_option_clone(struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option x) {
    return x;
}
bool opcode_u64_pair_option_u32_slice_pair_x2_pair_option_equal(struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option a, struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option b) {
    return a.some == b.some && (!a.some || opcode_u64_pair_option_u32_slice_pair_x2_pair_equal(&a.value, &b.value));
}
int opcode_u64_pair_option_u32_slice_pair_x2_pair_option_compare(struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option a, struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return opcode_u64_pair_option_u32_slice_pair_x2_pair_compare(&a.value, &b.value);
}
struct event_kind_x5 event_kind_x5_clone(const struct event_kind_x5 *x) {
    return *x;
}
bool event_kind_x5_equal(const struct event_kind_x5 *a, const struct event_kind_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int event_kind_x5_compare(const struct event_kind_x5 *a, const struct event_kind_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_bindings_row_pair_list u32_bindings_row_pair_list_clone(struct u32_bindings_row_pair_list x) {
    struct u32_bindings_row_pair_list copy = COPY(x);
    return copy;
}
bool u32_bindings_row_pair_list_equal(struct u32_bindings_row_pair_list a, struct u32_bindings_row_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_bindings_row_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_bindings_row_pair_list_compare(struct u32_bindings_row_pair_list a, struct u32_bindings_row_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_bindings_row_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_plan_value_triple_list slice_u32_plan_value_triple_list_clone(struct slice_u32_plan_value_triple_list x) {
    struct slice_u32_plan_value_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_u32_plan_value_triple_clone(item);
    return copy;
}
bool slice_u32_plan_value_triple_list_equal(struct slice_u32_plan_value_triple_list a, struct slice_u32_plan_value_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u32_plan_value_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_u32_plan_value_triple_list_compare(struct slice_u32_plan_value_triple_list a, struct slice_u32_plan_value_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u32_plan_value_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_plan_value_triple slice_u32_plan_value_triple_clone(const struct slice_u32_plan_value_triple *x) {
    struct slice_u32_plan_value_triple copy = *x;
    copy.third = plan_value_clone(&copy.third);
    return copy;
}
bool slice_u32_plan_value_triple_equal(const struct slice_u32_plan_value_triple *a, const struct slice_u32_plan_value_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && plan_value_equal(&a->third, &b->third);
}
int slice_u32_plan_value_triple_compare(const struct slice_u32_plan_value_triple *a, const struct slice_u32_plan_value_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : plan_value_compare(&a->third, &b->third);
}
struct slice_plan_value_list_u32_plan_value_tuple_list slice_plan_value_list_u32_plan_value_tuple_list_clone(struct slice_plan_value_list_u32_plan_value_tuple_list x) {
    struct slice_plan_value_list_u32_plan_value_tuple_list copy = COPY(x);
    EACH (item, copy) *item = slice_plan_value_list_u32_plan_value_tuple_clone(item);
    return copy;
}
bool slice_plan_value_list_u32_plan_value_tuple_list_equal(struct slice_plan_value_list_u32_plan_value_tuple_list a, struct slice_plan_value_list_u32_plan_value_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_plan_value_list_u32_plan_value_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_plan_value_list_u32_plan_value_tuple_list_compare(struct slice_plan_value_list_u32_plan_value_tuple_list a, struct slice_plan_value_list_u32_plan_value_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_plan_value_list_u32_plan_value_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_plan_value_list_u32_plan_value_tuple slice_plan_value_list_u32_plan_value_tuple_clone(const struct slice_plan_value_list_u32_plan_value_tuple *x) {
    struct slice_plan_value_list_u32_plan_value_tuple copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    copy.fourth = plan_value_clone(&copy.fourth);
    return copy;
}
bool slice_plan_value_list_u32_plan_value_tuple_equal(const struct slice_plan_value_list_u32_plan_value_tuple *a, const struct slice_plan_value_list_u32_plan_value_tuple *b) {
    return slice_equal(a->first, b->first) && plan_value_list_equal(a->second, b->second) && a->third == b->third && plan_value_equal(&a->fourth, &b->fourth);
}
int slice_plan_value_list_u32_plan_value_tuple_compare(const struct slice_plan_value_list_u32_plan_value_tuple *a, const struct slice_plan_value_list_u32_plan_value_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = plan_value_list_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : plan_value_compare(&a->fourth, &b->fourth);
}
struct plan_value_option_plan_value_list_pair plan_value_option_plan_value_list_pair_clone(const struct plan_value_option_plan_value_list_pair *x) {
    struct plan_value_option_plan_value_list_pair copy = *x;
    copy.first = plan_value_option_clone(copy.first);
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool plan_value_option_plan_value_list_pair_equal(const struct plan_value_option_plan_value_list_pair *a, const struct plan_value_option_plan_value_list_pair *b) {
    return plan_value_option_equal(a->first, b->first) && plan_value_list_equal(a->second, b->second);
}
int plan_value_option_plan_value_list_pair_compare(const struct plan_value_option_plan_value_list_pair *a, const struct plan_value_option_plan_value_list_pair *b) {
    int order = plan_value_option_compare(a->first, b->first);
    return order ? order : plan_value_list_compare(a->second, b->second);
}
struct plan_ref_writes_range_pair plan_ref_writes_range_pair_clone(struct plan_ref_writes_range_pair x) {
    return x;
}
bool plan_ref_writes_range_pair_equal(struct plan_ref_writes_range_pair a, struct plan_ref_writes_range_pair b) {
    return (a.first == b.first || (a.first && b.first && plan_equal(a.first, b.first))) && writes_range_equal(a.second, b.second);
}
int plan_ref_writes_range_pair_compare(struct plan_ref_writes_range_pair a, struct plan_ref_writes_range_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : plan_compare(a.first, b.first));
    return order ? order : writes_range_compare(a.second, b.second);
}
struct plan_ref_writes_range_pair_option plan_ref_writes_range_pair_option_clone(struct plan_ref_writes_range_pair_option x) {
    return x;
}
bool plan_ref_writes_range_pair_option_equal(struct plan_ref_writes_range_pair_option a, struct plan_ref_writes_range_pair_option b) {
    return a.some == b.some && (!a.some || plan_ref_writes_range_pair_equal(a.value, b.value));
}
int plan_ref_writes_range_pair_option_compare(struct plan_ref_writes_range_pair_option a, struct plan_ref_writes_range_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_ref_writes_range_pair_compare(a.value, b.value);
}
struct plan_value_option_size_set_pair plan_value_option_size_set_pair_clone(const struct plan_value_option_size_set_pair *x) {
    struct plan_value_option_size_set_pair copy = *x;
    copy.first = plan_value_option_clone(copy.first);
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool plan_value_option_size_set_pair_equal(const struct plan_value_option_size_set_pair *a, const struct plan_value_option_size_set_pair *b) {
    return plan_value_option_equal(a->first, b->first) && size_set_equal(a->second, b->second);
}
int plan_value_option_size_set_pair_compare(const struct plan_value_option_size_set_pair *a, const struct plan_value_option_size_set_pair *b) {
    int order = plan_value_option_compare(a->first, b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct stack_member_kind_u16_pair stack_member_kind_u16_pair_clone(struct stack_member_kind_u16_pair x) {
    return x;
}
bool stack_member_kind_u16_pair_equal(struct stack_member_kind_u16_pair a, struct stack_member_kind_u16_pair b) {
    return a.first == b.first && a.second == b.second;
}
int stack_member_kind_u16_pair_compare(struct stack_member_kind_u16_pair a, struct stack_member_kind_u16_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct stack_member_kind_u16_pair_option stack_member_kind_u16_pair_option_clone(struct stack_member_kind_u16_pair_option x) {
    return x;
}
bool stack_member_kind_u16_pair_option_equal(struct stack_member_kind_u16_pair_option a, struct stack_member_kind_u16_pair_option b) {
    return a.some == b.some && (!a.some || stack_member_kind_u16_pair_equal(a.value, b.value));
}
int stack_member_kind_u16_pair_option_compare(struct stack_member_kind_u16_pair_option a, struct stack_member_kind_u16_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stack_member_kind_u16_pair_compare(a.value, b.value);
}
struct u16_stdlib_pair_list u16_stdlib_pair_list_clone(struct u16_stdlib_pair_list x) {
    struct u16_stdlib_pair_list copy = COPY(x);
    return copy;
}
bool u16_stdlib_pair_list_equal(struct u16_stdlib_pair_list a, struct u16_stdlib_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_stdlib_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_stdlib_pair_list_compare(struct u16_stdlib_pair_list a, struct u16_stdlib_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_stdlib_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_stdlib_pair u16_stdlib_pair_clone(struct u16_stdlib_pair x) {
    return x;
}
bool u16_stdlib_pair_equal(struct u16_stdlib_pair a, struct u16_stdlib_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_stdlib_pair_compare(struct u16_stdlib_pair a, struct u16_stdlib_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct code_bytes_reader code_bytes_reader_clone(struct code_bytes_reader x) {
    return x;
}
bool code_bytes_reader_equal(struct code_bytes_reader a, struct code_bytes_reader b) {
    return a.call == b.call;
}
int code_bytes_reader_compare(struct code_bytes_reader, struct code_bytes_reader) {
    return 0;
}
struct bool_code_bytes_reader_pair bool_code_bytes_reader_pair_clone(struct bool_code_bytes_reader_pair x) {
    return x;
}
bool bool_code_bytes_reader_pair_equal(struct bool_code_bytes_reader_pair a, struct bool_code_bytes_reader_pair b) {
    return a.first == b.first && code_bytes_reader_equal(a.second, b.second);
}
int bool_code_bytes_reader_pair_compare(struct bool_code_bytes_reader_pair a, struct bool_code_bytes_reader_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : code_bytes_reader_compare(a.second, b.second);
}
struct bool_bool_bool_plan_value_slice_option_tuple bool_bool_bool_plan_value_slice_option_tuple_clone(const struct bool_bool_bool_plan_value_slice_option_tuple *x) {
    struct bool_bool_bool_plan_value_slice_option_tuple copy = *x;
    copy.fourth = plan_value_clone(&copy.fourth);
    return copy;
}
bool bool_bool_bool_plan_value_slice_option_tuple_equal(const struct bool_bool_bool_plan_value_slice_option_tuple *a, const struct bool_bool_bool_plan_value_slice_option_tuple *b) {
    return a->first == b->first && a->second == b->second && a->third == b->third && plan_value_equal(&a->fourth, &b->fourth) && slice_option_equal(a->fifth, b->fifth);
}
int bool_bool_bool_plan_value_slice_option_tuple_compare(const struct bool_bool_bool_plan_value_slice_option_tuple *a, const struct bool_bool_bool_plan_value_slice_option_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = plan_value_compare(&a->fourth, &b->fourth);
    return order ? order : slice_option_compare(a->fifth, b->fifth);
}
struct bool_bool_bool_plan_value_slice_option_tuple_option bool_bool_bool_plan_value_slice_option_tuple_option_clone(struct bool_bool_bool_plan_value_slice_option_tuple_option x) {
    struct bool_bool_bool_plan_value_slice_option_tuple_option copy = x;
    if (copy.some) copy.value = bool_bool_bool_plan_value_slice_option_tuple_clone(&copy.value);
    return copy;
}
bool bool_bool_bool_plan_value_slice_option_tuple_option_equal(struct bool_bool_bool_plan_value_slice_option_tuple_option a, struct bool_bool_bool_plan_value_slice_option_tuple_option b) {
    return a.some == b.some && (!a.some || bool_bool_bool_plan_value_slice_option_tuple_equal(&a.value, &b.value));
}
int bool_bool_bool_plan_value_slice_option_tuple_option_compare(struct bool_bool_bool_plan_value_slice_option_tuple_option a, struct bool_bool_bool_plan_value_slice_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_bool_bool_plan_value_slice_option_tuple_compare(&a.value, &b.value);
}
struct bool_bool_bool_plan_value_option_slice_option_tuple bool_bool_bool_plan_value_option_slice_option_tuple_clone(const struct bool_bool_bool_plan_value_option_slice_option_tuple *x) {
    struct bool_bool_bool_plan_value_option_slice_option_tuple copy = *x;
    copy.fourth = plan_value_option_clone(copy.fourth);
    return copy;
}
bool bool_bool_bool_plan_value_option_slice_option_tuple_equal(const struct bool_bool_bool_plan_value_option_slice_option_tuple *a, const struct bool_bool_bool_plan_value_option_slice_option_tuple *b) {
    return a->first == b->first && a->second == b->second && a->third == b->third && plan_value_option_equal(a->fourth, b->fourth) && slice_option_equal(a->fifth, b->fifth);
}
int bool_bool_bool_plan_value_option_slice_option_tuple_compare(const struct bool_bool_bool_plan_value_option_slice_option_tuple *a, const struct bool_bool_bool_plan_value_option_slice_option_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = plan_value_option_compare(a->fourth, b->fourth);
    return order ? order : slice_option_compare(a->fifth, b->fifth);
}
struct bool_bool_bool_plan_value_option_slice_option_tuple_option bool_bool_bool_plan_value_option_slice_option_tuple_option_clone(struct bool_bool_bool_plan_value_option_slice_option_tuple_option x) {
    struct bool_bool_bool_plan_value_option_slice_option_tuple_option copy = x;
    if (copy.some) copy.value = bool_bool_bool_plan_value_option_slice_option_tuple_clone(&copy.value);
    return copy;
}
bool bool_bool_bool_plan_value_option_slice_option_tuple_option_equal(struct bool_bool_bool_plan_value_option_slice_option_tuple_option a, struct bool_bool_bool_plan_value_option_slice_option_tuple_option b) {
    return a.some == b.some && (!a.some || bool_bool_bool_plan_value_option_slice_option_tuple_equal(&a.value, &b.value));
}
int bool_bool_bool_plan_value_option_slice_option_tuple_option_compare(struct bool_bool_bool_plan_value_option_slice_option_tuple_option a, struct bool_bool_bool_plan_value_option_slice_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_bool_bool_plan_value_option_slice_option_tuple_compare(&a.value, &b.value);
}
struct u32_plan_value_list_size_option_triple u32_plan_value_list_size_option_triple_clone(const struct u32_plan_value_list_size_option_triple *x) {
    struct u32_plan_value_list_size_option_triple copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool u32_plan_value_list_size_option_triple_equal(const struct u32_plan_value_list_size_option_triple *a, const struct u32_plan_value_list_size_option_triple *b) {
    return a->first == b->first && plan_value_list_equal(a->second, b->second) && size_option_equal(a->third, b->third);
}
int u32_plan_value_list_size_option_triple_compare(const struct u32_plan_value_list_size_option_triple *a, const struct u32_plan_value_list_size_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = plan_value_list_compare(a->second, b->second);
    return order ? order : size_option_compare(a->third, b->third);
}
struct plan_value_f64_pair plan_value_f64_pair_clone(const struct plan_value_f64_pair *x) {
    struct plan_value_f64_pair copy = *x;
    copy.first = plan_value_clone(&copy.first);
    return copy;
}
bool plan_value_f64_pair_equal(const struct plan_value_f64_pair *a, const struct plan_value_f64_pair *b) {
    return plan_value_equal(&a->first, &b->first) && a->second == b->second;
}
int plan_value_f64_pair_compare(const struct plan_value_f64_pair *a, const struct plan_value_f64_pair *b) {
    int order = plan_value_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct plan_value_f64_pair_option plan_value_f64_pair_option_clone(struct plan_value_f64_pair_option x) {
    struct plan_value_f64_pair_option copy = x;
    if (copy.some) copy.value = plan_value_f64_pair_clone(&copy.value);
    return copy;
}
bool plan_value_f64_pair_option_equal(struct plan_value_f64_pair_option a, struct plan_value_f64_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_f64_pair_equal(&a.value, &b.value));
}
int plan_value_f64_pair_option_compare(struct plan_value_f64_pair_option a, struct plan_value_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_f64_pair_compare(&a.value, &b.value);
}
struct bool_u32_pair_plan_value_bool_pair_list_shared_map bool_u32_pair_plan_value_bool_pair_list_shared_map_clone(struct bool_u32_pair_plan_value_bool_pair_list_shared_map x) {
    struct bool_u32_pair_plan_value_bool_pair_list_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool bool_u32_pair_plan_value_bool_pair_list_shared_map_equal(struct bool_u32_pair_plan_value_bool_pair_list_shared_map a, struct bool_u32_pair_plan_value_bool_pair_list_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_u32_pair_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && plan_value_bool_pair_list_equal((*a.at[i].value), (*b.at[i].value)))))) return false;
    return true;
}
int bool_u32_pair_plan_value_bool_pair_list_shared_map_compare(struct bool_u32_pair_plan_value_bool_pair_list_shared_map a, struct bool_u32_pair_plan_value_bool_pair_list_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : plan_value_bool_pair_list_compare((*a.at[i].value), (*b.at[i].value)));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_bool_pair_list_option plan_value_bool_pair_list_option_clone(struct plan_value_bool_pair_list_option x) {
    struct plan_value_bool_pair_list_option copy = x;
    if (copy.some) copy.value = plan_value_bool_pair_list_clone(copy.value);
    return copy;
}
bool plan_value_bool_pair_list_option_equal(struct plan_value_bool_pair_list_option a, struct plan_value_bool_pair_list_option b) {
    return a.some == b.some && (!a.some || plan_value_bool_pair_list_equal(a.value, b.value));
}
int plan_value_bool_pair_list_option_compare(struct plan_value_bool_pair_list_option a, struct plan_value_bool_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_bool_pair_list_compare(a.value, b.value);
}
struct plan_value_list_list plan_value_list_list_clone(struct plan_value_list_list x) {
    struct plan_value_list_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_list_clone((*item));
    return copy;
}
bool plan_value_list_list_equal(struct plan_value_list_list a, struct plan_value_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int plan_value_list_list_compare(struct plan_value_list_list a, struct plan_value_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_plan_value_pair_list_pair_list u64_u32_plan_value_pair_list_pair_list_clone(struct u64_u32_plan_value_pair_list_pair_list x) {
    struct u64_u32_plan_value_pair_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = u64_u32_plan_value_pair_list_pair_clone(item);
    return copy;
}
bool u64_u32_plan_value_pair_list_pair_list_equal(struct u64_u32_plan_value_pair_list_pair_list a, struct u64_u32_plan_value_pair_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u32_plan_value_pair_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_u32_plan_value_pair_list_pair_list_compare(struct u64_u32_plan_value_pair_list_pair_list a, struct u64_u32_plan_value_pair_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u32_plan_value_pair_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_plan_value_pair_list_pair u64_u32_plan_value_pair_list_pair_clone(const struct u64_u32_plan_value_pair_list_pair *x) {
    struct u64_u32_plan_value_pair_list_pair copy = *x;
    copy.second = u32_plan_value_pair_list_clone(copy.second);
    return copy;
}
bool u64_u32_plan_value_pair_list_pair_equal(const struct u64_u32_plan_value_pair_list_pair *a, const struct u64_u32_plan_value_pair_list_pair *b) {
    return a->first == b->first && u32_plan_value_pair_list_equal(a->second, b->second);
}
int u64_u32_plan_value_pair_list_pair_compare(const struct u64_u32_plan_value_pair_list_pair *a, const struct u64_u32_plan_value_pair_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_plan_value_pair_list_compare(a->second, b->second);
}
struct u64_str_id_map u64_str_id_map_clone(struct u64_str_id_map x) {
    struct u64_str_id_map copy = COPY(x);
    return copy;
}
bool u64_str_id_map_equal(struct u64_str_id_map a, struct u64_str_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && str_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_str_id_map_compare(struct u64_str_id_map a, struct u64_str_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = str_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct handlers_row_option handlers_row_option_clone(struct handlers_row_option x) {
    return x;
}
bool handlers_row_option_equal(struct handlers_row_option a, struct handlers_row_option b) {
    return a.some == b.some && (!a.some || handlers_row_equal(&a.value, &b.value));
}
int handlers_row_option_compare(struct handlers_row_option a, struct handlers_row_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return handlers_row_compare(&a.value, &b.value);
}
struct slice_plan_value_pair_list slice_plan_value_pair_list_clone(struct slice_plan_value_pair_list x) {
    struct slice_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_plan_value_pair_clone(item);
    return copy;
}
bool slice_plan_value_pair_list_equal(struct slice_plan_value_pair_list a, struct slice_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_plan_value_pair_list_compare(struct slice_plan_value_pair_list a, struct slice_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_plan_value_pair slice_plan_value_pair_clone(const struct slice_plan_value_pair *x) {
    struct slice_plan_value_pair copy = *x;
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool slice_plan_value_pair_equal(const struct slice_plan_value_pair *a, const struct slice_plan_value_pair *b) {
    return slice_equal(a->first, b->first) && plan_value_equal(&a->second, &b->second);
}
int slice_plan_value_pair_compare(const struct slice_plan_value_pair *a, const struct slice_plan_value_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct slice_plan_value_pair_option slice_plan_value_pair_option_clone(struct slice_plan_value_pair_option x) {
    struct slice_plan_value_pair_option copy = x;
    if (copy.some) copy.value = slice_plan_value_pair_clone(&copy.value);
    return copy;
}
bool slice_plan_value_pair_option_equal(struct slice_plan_value_pair_option a, struct slice_plan_value_pair_option b) {
    return a.some == b.some && (!a.some || slice_plan_value_pair_equal(&a.value, &b.value));
}
int slice_plan_value_pair_option_compare(struct slice_plan_value_pair_option a, struct slice_plan_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_plan_value_pair_compare(&a.value, &b.value);
}
struct event_kind_x2 event_kind_x2_clone(const struct event_kind_x2 *x) {
    return *x;
}
bool event_kind_x2_equal(const struct event_kind_x2 *a, const struct event_kind_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int event_kind_x2_compare(const struct event_kind_x2 *a, const struct event_kind_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct plan_value_option_x2 plan_value_option_x2_clone(const struct plan_value_option_x2 *x) {
    struct plan_value_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = plan_value_option_clone(copy.at[i]);
    return copy;
}
bool plan_value_option_x2_equal(const struct plan_value_option_x2 *a, const struct plan_value_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_value_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int plan_value_option_x2_compare(const struct plan_value_option_x2 *a, const struct plan_value_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_value_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct event_kind_slice_plan_value_triple event_kind_slice_plan_value_triple_clone(const struct event_kind_slice_plan_value_triple *x) {
    struct event_kind_slice_plan_value_triple copy = *x;
    copy.third = plan_value_clone(&copy.third);
    return copy;
}
bool event_kind_slice_plan_value_triple_equal(const struct event_kind_slice_plan_value_triple *a, const struct event_kind_slice_plan_value_triple *b) {
    return a->first == b->first && slice_equal(a->second, b->second) && plan_value_equal(&a->third, &b->third);
}
int event_kind_slice_plan_value_triple_compare(const struct event_kind_slice_plan_value_triple *a, const struct event_kind_slice_plan_value_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : plan_value_compare(&a->third, &b->third);
}
struct event_kind_slice_plan_value_triple_option event_kind_slice_plan_value_triple_option_clone(struct event_kind_slice_plan_value_triple_option x) {
    struct event_kind_slice_plan_value_triple_option copy = x;
    if (copy.some) copy.value = event_kind_slice_plan_value_triple_clone(&copy.value);
    return copy;
}
bool event_kind_slice_plan_value_triple_option_equal(struct event_kind_slice_plan_value_triple_option a, struct event_kind_slice_plan_value_triple_option b) {
    return a.some == b.some && (!a.some || event_kind_slice_plan_value_triple_equal(&a.value, &b.value));
}
int event_kind_slice_plan_value_triple_option_compare(struct event_kind_slice_plan_value_triple_option a, struct event_kind_slice_plan_value_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return event_kind_slice_plan_value_triple_compare(&a.value, &b.value);
}
struct event_kind_event_kind_pair event_kind_event_kind_pair_clone(struct event_kind_event_kind_pair x) {
    return x;
}
bool event_kind_event_kind_pair_equal(struct event_kind_event_kind_pair a, struct event_kind_event_kind_pair b) {
    return a.first == b.first && a.second == b.second;
}
int event_kind_event_kind_pair_compare(struct event_kind_event_kind_pair a, struct event_kind_event_kind_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_plan_value_pair_option_option size_plan_value_pair_option_option_clone(struct size_plan_value_pair_option_option x) {
    struct size_plan_value_pair_option_option copy = x;
    if (copy.some) copy.value = size_plan_value_pair_option_clone(copy.value);
    return copy;
}
bool size_plan_value_pair_option_option_equal(struct size_plan_value_pair_option_option a, struct size_plan_value_pair_option_option b) {
    return a.some == b.some && (!a.some || size_plan_value_pair_option_equal(a.value, b.value));
}
int size_plan_value_pair_option_option_compare(struct size_plan_value_pair_option_option a, struct size_plan_value_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_plan_value_pair_option_compare(a.value, b.value);
}
struct plan_value_x3 plan_value_x3_clone(const struct plan_value_x3 *x) {
    struct plan_value_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = plan_value_clone(&copy.at[i]);
    return copy;
}
bool plan_value_x3_equal(const struct plan_value_x3 *a, const struct plan_value_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(plan_value_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int plan_value_x3_compare(const struct plan_value_x3 *a, const struct plan_value_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = plan_value_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct event_kind_list event_kind_list_clone(struct event_kind_list x) {
    struct event_kind_list copy = COPY(x);
    return copy;
}
bool event_kind_list_equal(struct event_kind_list a, struct event_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int event_kind_list_compare(struct event_kind_list a, struct event_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_event_kind_list_pair slice_event_kind_list_pair_clone(const struct slice_event_kind_list_pair *x) {
    struct slice_event_kind_list_pair copy = *x;
    copy.second = event_kind_list_clone(copy.second);
    return copy;
}
bool slice_event_kind_list_pair_equal(const struct slice_event_kind_list_pair *a, const struct slice_event_kind_list_pair *b) {
    return slice_equal(a->first, b->first) && event_kind_list_equal(a->second, b->second);
}
int slice_event_kind_list_pair_compare(const struct slice_event_kind_list_pair *a, const struct slice_event_kind_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : event_kind_list_compare(a->second, b->second);
}
struct slice_event_kind_list_pair_option slice_event_kind_list_pair_option_clone(struct slice_event_kind_list_pair_option x) {
    struct slice_event_kind_list_pair_option copy = x;
    if (copy.some) copy.value = slice_event_kind_list_pair_clone(&copy.value);
    return copy;
}
bool slice_event_kind_list_pair_option_equal(struct slice_event_kind_list_pair_option a, struct slice_event_kind_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_event_kind_list_pair_equal(&a.value, &b.value));
}
int slice_event_kind_list_pair_option_compare(struct slice_event_kind_list_pair_option a, struct slice_event_kind_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_event_kind_list_pair_compare(&a.value, &b.value);
}
struct u32_plan_value_ref_pair u32_plan_value_ref_pair_clone(struct u32_plan_value_ref_pair x) {
    return x;
}
bool u32_plan_value_ref_pair_equal(struct u32_plan_value_ref_pair a, struct u32_plan_value_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && plan_value_equal(a.second, b.second)));
}
int u32_plan_value_ref_pair_compare(struct u32_plan_value_ref_pair a, struct u32_plan_value_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : plan_value_compare(a.second, b.second));
}
struct u32_plan_value_ref_pair_option u32_plan_value_ref_pair_option_clone(struct u32_plan_value_ref_pair_option x) {
    return x;
}
bool u32_plan_value_ref_pair_option_equal(struct u32_plan_value_ref_pair_option a, struct u32_plan_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || u32_plan_value_ref_pair_equal(a.value, b.value));
}
int u32_plan_value_ref_pair_option_compare(struct u32_plan_value_ref_pair_option a, struct u32_plan_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_plan_value_ref_pair_compare(a.value, b.value);
}
struct region_kind_list region_kind_list_clone(struct region_kind_list x) {
    struct region_kind_list copy = COPY(x);
    return copy;
}
bool region_kind_list_equal(struct region_kind_list a, struct region_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int region_kind_list_compare(struct region_kind_list a, struct region_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct surface_args_mode_list surface_args_mode_list_clone(struct surface_args_mode_list x) {
    struct surface_args_mode_list copy = COPY(x);
    return copy;
}
bool surface_args_mode_list_equal(struct surface_args_mode_list a, struct surface_args_mode_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int surface_args_mode_list_compare(struct surface_args_mode_list a, struct surface_args_mode_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct render_policy_list render_policy_list_clone(struct render_policy_list x) {
    struct render_policy_list copy = COPY(x);
    return copy;
}
bool render_policy_list_equal(struct render_policy_list a, struct render_policy_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int render_policy_list_compare(struct render_policy_list a, struct render_policy_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct type_kind_list type_kind_list_clone(struct type_kind_list x) {
    struct type_kind_list copy = COPY(x);
    return copy;
}
bool type_kind_list_equal(struct type_kind_list a, struct type_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int type_kind_list_compare(struct type_kind_list a, struct type_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct activate_policy_list activate_policy_list_clone(struct activate_policy_list x) {
    struct activate_policy_list copy = COPY(x);
    return copy;
}
bool activate_policy_list_equal(struct activate_policy_list a, struct activate_policy_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int activate_policy_list_compare(struct activate_policy_list a, struct activate_policy_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct paint_policy_list paint_policy_list_clone(struct paint_policy_list x) {
    struct paint_policy_list copy = COPY(x);
    return copy;
}
bool paint_policy_list_equal(struct paint_policy_list a, struct paint_policy_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int paint_policy_list_compare(struct paint_policy_list a, struct paint_policy_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stack_member_kind_list stack_member_kind_list_clone(struct stack_member_kind_list x) {
    struct stack_member_kind_list copy = COPY(x);
    return copy;
}
bool stack_member_kind_list_equal(struct stack_member_kind_list a, struct stack_member_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int stack_member_kind_list_compare(struct stack_member_kind_list a, struct stack_member_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stdlib_list stdlib_list_clone(struct stdlib_list x) {
    struct stdlib_list copy = COPY(x);
    return copy;
}
bool stdlib_list_equal(struct stdlib_list a, struct stdlib_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int stdlib_list_compare(struct stdlib_list a, struct stdlib_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_param_kind_list route_param_kind_list_clone(struct route_param_kind_list x) {
    struct route_param_kind_list copy = COPY(x);
    return copy;
}
bool route_param_kind_list_equal(struct route_param_kind_list a, struct route_param_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int route_param_kind_list_compare(struct route_param_kind_list a, struct route_param_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_presentation_list route_presentation_list_clone(struct route_presentation_list x) {
    struct route_presentation_list copy = COPY(x);
    return copy;
}
bool route_presentation_list_equal(struct route_presentation_list a, struct route_presentation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int route_presentation_list_compare(struct route_presentation_list a, struct route_presentation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_mutation_mode_list generated_mutation_mode_list_clone(struct generated_mutation_mode_list x) {
    struct generated_mutation_mode_list copy = COPY(x);
    return copy;
}
bool generated_mutation_mode_list_equal(struct generated_mutation_mode_list a, struct generated_mutation_mode_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_mutation_mode_list_compare(struct generated_mutation_mode_list a, struct generated_mutation_mode_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct binding_kind_list binding_kind_list_clone(struct binding_kind_list x) {
    struct binding_kind_list copy = COPY(x);
    return copy;
}
bool binding_kind_list_equal(struct binding_kind_list a, struct binding_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int binding_kind_list_compare(struct binding_kind_list a, struct binding_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct event_kind_slice_pair_list event_kind_slice_pair_list_clone(struct event_kind_slice_pair_list x) {
    struct event_kind_slice_pair_list copy = COPY(x);
    return copy;
}
bool event_kind_slice_pair_list_equal(struct event_kind_slice_pair_list a, struct event_kind_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(event_kind_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int event_kind_slice_pair_list_compare(struct event_kind_slice_pair_list a, struct event_kind_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = event_kind_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int type_kind_u32_option_u32_u32_str_id_u32_tuple_order(const void *a, const void *b) {
    return type_kind_u32_option_u32_u32_str_id_u32_tuple_compare((*(const struct type_kind_u32_option_u32_u32_str_id_u32_tuple *)a), (*(const struct type_kind_u32_option_u32_u32_str_id_u32_tuple *)b));
}
int str_id_list_order(const void *a, const void *b) {
    return str_id_list_compare((*(const struct str_id_list *)a), (*(const struct str_id_list *)b));
}
int str_id_order(const void *a, const void *b) {
    return str_id_compare((*(const struct str_id *)a), (*(const struct str_id *)b));
}
