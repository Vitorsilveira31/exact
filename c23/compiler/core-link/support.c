// Copies, equality and order of the types of core-link.h.
#include "core-link.h"

struct lengths_scope lengths_scope_clone(struct lengths_scope x) {
    return x;
}
bool lengths_scope_equal(struct lengths_scope a, struct lengths_scope b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LENGTHS_SCOPE_ARM:
        return u32_option_equal(a.arm, b.arm);
    case LENGTHS_SCOPE_ACTION:
        return a.action == b.action;
    default:
        return true;
    }
}
int lengths_scope_compare(struct lengths_scope a, struct lengths_scope b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LENGTHS_SCOPE_ARM: {
        return u32_option_compare(a.arm, b.arm);
    }
    case LENGTHS_SCOPE_ACTION: {
        return (a.action > b.action) - (a.action < b.action);
    }
    default:
        return 0;
    }
}
struct lengths_source lengths_source_clone(const struct lengths_source *x) {
    return *x;
}
bool lengths_source_equal(const struct lengths_source *a, const struct lengths_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LENGTHS_SOURCE_LITERAL:
        return str_id_equal(a->literal, b->literal);
    case LENGTHS_SOURCE_LOAD:
        return a->load.first == b->load.first && a->load.second == b->load.second;
    case LENGTHS_SOURCE_DIGITS:
        return u32_option_equal(a->digits, b->digits);
    case LENGTHS_SOURCE_INVALID:
        return str_id_equal(a->invalid, b->invalid);
    case LENGTHS_SOURCE_JOIN:
        return detail_equal(a->join.first, b->join.first) && detail_equal(a->join.second, b->join.second);
    case LENGTHS_SOURCE_TEMPLATE:
        return str_id_equal(a->template.first, b->template.first) && str_id_equal(a->template.second, b->template.second);
    case LENGTHS_SOURCE_PART:
        return str_id_equal(a->part, b->part);
    case LENGTHS_SOURCE_PARTIAL:
        return str_id_equal(a->partial.first, b->partial.first) && str_id_equal(a->partial.second, b->partial.second) && a->partial.third == b->partial.third;
    default:
        return true;
    }
}
int lengths_source_compare(const struct lengths_source *a, const struct lengths_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LENGTHS_SOURCE_LITERAL: {
        return str_id_compare(a->literal, b->literal);
    }
    case LENGTHS_SOURCE_LOAD: {
        int order = (a->load.first > b->load.first) - (a->load.first < b->load.first);
        return order ? order : (a->load.second > b->load.second) - (a->load.second < b->load.second);
    }
    case LENGTHS_SOURCE_DIGITS: {
        return u32_option_compare(a->digits, b->digits);
    }
    case LENGTHS_SOURCE_INVALID: {
        return str_id_compare(a->invalid, b->invalid);
    }
    case LENGTHS_SOURCE_JOIN: {
        int order = detail_compare(a->join.first, b->join.first);
        return order ? order : detail_compare(a->join.second, b->join.second);
    }
    case LENGTHS_SOURCE_TEMPLATE: {
        int order = str_id_compare(a->template.first, b->template.first);
        return order ? order : str_id_compare(a->template.second, b->template.second);
    }
    case LENGTHS_SOURCE_PART: {
        return str_id_compare(a->part, b->part);
    }
    case LENGTHS_SOURCE_PARTIAL: {
        int order = str_id_compare(a->partial.first, b->partial.first);
        if (!order) order = str_id_compare(a->partial.second, b->partial.second);
        return order ? order : (a->partial.third > b->partial.third) - (a->partial.third < b->partial.third);
    }
    default:
        return 0;
    }
}
struct lengths_text lengths_text_clone(const struct lengths_text *x) {
    return *x;
}
bool lengths_text_equal(const struct lengths_text *a, const struct lengths_text *b) {
    return slice_equal(a->head, b->head) && slice_option_equal(a->tail, b->tail) && slice_equal(a->form, b->form);
}
int lengths_text_compare(const struct lengths_text *a, const struct lengths_text *b) {
    int order = slice_compare(a->head, b->head);
    if (!order) order = slice_option_compare(a->tail, b->tail);
    return order ? order : slice_compare(a->form, b->form);
}
struct math_source math_source_clone(const struct math_source *x) {
    struct math_source copy = *x;
    switch (copy.kind) {
    case MATH_SOURCE_TEMPLATE:
        copy.template = calc_node_clone(&copy.template);
        break;
    default:
        break;
    }
    return copy;
}
bool math_source_equal(const struct math_source *a, const struct math_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MATH_SOURCE_DIMENSION:
        return a->dimension == b->dimension;
    case MATH_SOURCE_TEMPLATE:
        return calc_node_equal(&a->template, &b->template);
    default:
        return true;
    }
}
int math_source_compare(const struct math_source *a, const struct math_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MATH_SOURCE_DIMENSION: {
        return (a->dimension > b->dimension) - (a->dimension < b->dimension);
    }
    case MATH_SOURCE_TEMPLATE: {
        return calc_node_compare(&a->template, &b->template);
    }
    default:
        return 0;
    }
}
struct math_entry math_entry_clone(const struct math_entry *x) {
    struct math_entry copy = *x;
    copy.dim = dimension_clone(&copy.dim);
    copy.lowered = u16_math_op_list_pair_option_option_clone(copy.lowered);
    return copy;
}
bool math_entry_equal(const struct math_entry *a, const struct math_entry *b) {
    return dimension_equal(&a->dim, &b->dim) && u16_math_op_list_pair_option_option_equal(a->lowered, b->lowered);
}
int math_entry_compare(const struct math_entry *a, const struct math_entry *b) {
    int order = dimension_compare(&a->dim, &b->dim);
    return order ? order : u16_math_op_list_pair_option_option_compare(a->lowered, b->lowered);
}
struct native_tabs native_tabs_clone(const struct native_tabs *x) {
    return *x;
}
bool native_tabs_equal(const struct native_tabs *a, const struct native_tabs *b) {
    return a->bar == b->bar && a->remote_icons == b->remote_icons;
}
int native_tabs_compare(const struct native_tabs *a, const struct native_tabs *b) {
    int order = (a->bar > b->bar) - (a->bar < b->bar);
    return order ? order : (a->remote_icons > b->remote_icons) - (a->remote_icons < b->remote_icons);
}
struct predicates_edge predicates_edge_clone(const struct predicates_edge *x) {
    return *x;
}
bool predicates_edge_equal(const struct predicates_edge *a, const struct predicates_edge *b) {
    return bindings_row_option_equal(a->style, b->style) && bindings_row_option_equal(a->width, b->width) && bindings_row_option_equal(a->ink, b->ink);
}
int predicates_edge_compare(const struct predicates_edge *a, const struct predicates_edge *b) {
    int order = bindings_row_option_compare(a->style, b->style);
    if (!order) order = bindings_row_option_compare(a->width, b->width);
    return order ? order : bindings_row_option_compare(a->ink, b->ink);
}
struct web web_clone(struct web x) {
    struct web copy = x;
    copy.allows = slice_list_clone(copy.allows);
    return copy;
}
bool web_equal(struct web a, struct web b) {
    return slice_list_equal(a.allows, b.allows) && a.moves == b.moves;
}
int web_compare(struct web a, struct web b) {
    int order = slice_list_compare(a.allows, b.allows);
    return order ? order : (a.moves > b.moves) - (a.moves < b.moves);
}
struct style_roles style_roles_clone(struct style_roles x) {
    return x;
}
bool style_roles_equal(struct style_roles a, struct style_roles b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case STYLE_ROLES_ACCENT:
        return a.accent.macos == b.accent.macos;
    default:
        return true;
    }
}
int style_roles_compare(struct style_roles a, struct style_roles b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case STYLE_ROLES_ACCENT: {
        return (a.accent.macos > b.accent.macos) - (a.accent.macos < b.accent.macos);
    }
    default:
        return 0;
    }
}
struct theme_batch_read theme_batch_read_clone(struct theme_batch_read x) {
    return x;
}
bool theme_batch_read_equal(struct theme_batch_read a, struct theme_batch_read b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case THEME_BATCH_READ_MARK:
        return a.mark == b.mark;
    default:
        return true;
    }
}
int theme_batch_read_compare(struct theme_batch_read a, struct theme_batch_read b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case THEME_BATCH_READ_MARK: {
        return (a.mark > b.mark) - (a.mark < b.mark);
    }
    default:
        return 0;
    }
}
struct size_theme_batch_read_pair size_theme_batch_read_pair_clone(struct size_theme_batch_read_pair x) {
    return x;
}
bool size_theme_batch_read_pair_equal(struct size_theme_batch_read_pair a, struct size_theme_batch_read_pair b) {
    return a.first == b.first && theme_batch_read_equal(a.second, b.second);
}
int size_theme_batch_read_pair_compare(struct size_theme_batch_read_pair a, struct size_theme_batch_read_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : theme_batch_read_compare(a.second, b.second);
}
struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list size_theme_batch_read_pair_style_style_theme_entry_list_pair_list_clone(struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list x) {
    struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_theme_batch_read_pair_style_style_theme_entry_list_pair_clone(item);
    return copy;
}
bool size_theme_batch_read_pair_style_style_theme_entry_list_pair_list_equal(struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list a, struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_theme_batch_read_pair_style_style_theme_entry_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_theme_batch_read_pair_style_style_theme_entry_list_pair_list_compare(struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list a, struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_theme_batch_read_pair_style_style_theme_entry_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct theme_batch_batch theme_batch_batch_clone(const struct theme_batch_batch *x) {
    struct theme_batch_batch copy = *x;
    copy.tables = size_theme_batch_read_pair_style_style_theme_entry_list_pair_list_clone(copy.tables);
    return copy;
}
bool theme_batch_batch_equal(const struct theme_batch_batch *a, const struct theme_batch_batch *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && size_theme_batch_read_pair_equal(a->now, b->now) && size_theme_batch_read_pair_style_style_theme_entry_list_pair_list_equal(a->tables, b->tables);
}
int theme_batch_batch_compare(const struct theme_batch_batch *a, const struct theme_batch_batch *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = size_theme_batch_read_pair_compare(a->now, b->now);
    return order ? order : size_theme_batch_read_pair_style_style_theme_entry_list_pair_list_compare(a->tables, b->tables);
}
struct theme_batch_batch_option theme_batch_batch_option_clone(struct theme_batch_batch_option x) {
    struct theme_batch_batch_option copy = x;
    if (copy.some) copy.value = theme_batch_batch_clone(&copy.value);
    return copy;
}
bool theme_batch_batch_option_equal(struct theme_batch_batch_option a, struct theme_batch_batch_option b) {
    return a.some == b.some && (!a.some || theme_batch_batch_equal(&a.value, &b.value));
}
int theme_batch_batch_option_compare(struct theme_batch_batch_option a, struct theme_batch_batch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return theme_batch_batch_compare(&a.value, &b.value);
}
struct theme_batch_guard theme_batch_guard_clone(const struct theme_batch_guard *x) {
    struct theme_batch_guard copy = *x;
    copy.value = theme_batch_batch_option_clone(copy.value);
    return copy;
}
bool theme_batch_guard_equal(const struct theme_batch_guard *a, const struct theme_batch_guard *b) {
    return theme_batch_batch_option_equal(a->value, b->value);
}
int theme_batch_guard_compare(const struct theme_batch_guard *a, const struct theme_batch_guard *b) {
    return theme_batch_batch_option_compare(a->value, b->value);
}
struct predicates_edge_x4 predicates_edge_x4_clone(const struct predicates_edge_x4 *x) {
    return *x;
}
bool predicates_edge_x4_equal(const struct predicates_edge_x4 *a, const struct predicates_edge_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(predicates_edge_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int predicates_edge_x4_compare(const struct predicates_edge_x4 *a, const struct predicates_edge_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = predicates_edge_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct predicates_edge_x4_bindings_row_option_pair predicates_edge_x4_bindings_row_option_pair_clone(const struct predicates_edge_x4_bindings_row_option_pair *x) {
    return *x;
}
bool predicates_edge_x4_bindings_row_option_pair_equal(const struct predicates_edge_x4_bindings_row_option_pair *a, const struct predicates_edge_x4_bindings_row_option_pair *b) {
    return predicates_edge_x4_equal(&a->first, &b->first) && bindings_row_option_equal(a->second, b->second);
}
int predicates_edge_x4_bindings_row_option_pair_compare(const struct predicates_edge_x4_bindings_row_option_pair *a, const struct predicates_edge_x4_bindings_row_option_pair *b) {
    int order = predicates_edge_x4_compare(&a->first, &b->first);
    return order ? order : bindings_row_option_compare(a->second, b->second);
}
struct math_entry_list math_entry_list_clone(struct math_entry_list x) {
    struct math_entry_list copy = COPY(x);
    EACH (item, copy) *item = math_entry_clone(item);
    return copy;
}
bool math_entry_list_equal(struct math_entry_list a, struct math_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(math_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int math_entry_list_compare(struct math_entry_list a, struct math_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = math_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_theme_batch_read_pair_style_style_theme_entry_list_pair size_theme_batch_read_pair_style_style_theme_entry_list_pair_clone(const struct size_theme_batch_read_pair_style_style_theme_entry_list_pair *x) {
    struct size_theme_batch_read_pair_style_style_theme_entry_list_pair copy = *x;
    copy.second = style_style_theme_entry_list_clone(copy.second);
    return copy;
}
bool size_theme_batch_read_pair_style_style_theme_entry_list_pair_equal(const struct size_theme_batch_read_pair_style_style_theme_entry_list_pair *a, const struct size_theme_batch_read_pair_style_style_theme_entry_list_pair *b) {
    return size_theme_batch_read_pair_equal(a->first, b->first) && style_style_theme_entry_list_equal(a->second, b->second);
}
int size_theme_batch_read_pair_style_style_theme_entry_list_pair_compare(const struct size_theme_batch_read_pair_style_style_theme_entry_list_pair *a, const struct size_theme_batch_read_pair_style_style_theme_entry_list_pair *b) {
    int order = size_theme_batch_read_pair_compare(a->first, b->first);
    return order ? order : style_style_theme_entry_list_compare(a->second, b->second);
}
struct theme_batch_guard_option theme_batch_guard_option_clone(struct theme_batch_guard_option x) {
    struct theme_batch_guard_option copy = x;
    if (copy.some) copy.value = theme_batch_guard_clone(&copy.value);
    return copy;
}
bool theme_batch_guard_option_equal(struct theme_batch_guard_option a, struct theme_batch_guard_option b) {
    return a.some == b.some && (!a.some || theme_batch_guard_equal(&a.value, &b.value));
}
int theme_batch_guard_option_compare(struct theme_batch_guard_option a, struct theme_batch_guard_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return theme_batch_guard_compare(&a.value, &b.value);
}
