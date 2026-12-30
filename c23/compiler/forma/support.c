// Copies, equality and order of the types of forma.h.
#include "forma.h"

struct measure_kind_option_list measure_kind_option_list_clone(struct measure_kind_option_list x) {
    struct measure_kind_option_list copy = COPY(x);
    return copy;
}
bool measure_kind_option_list_equal(struct measure_kind_option_list a, struct measure_kind_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(measure_kind_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int measure_kind_option_list_compare(struct measure_kind_option_list a, struct measure_kind_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = measure_kind_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bound_walk bound_walk_clone(const struct bound_walk *x) {
    struct bound_walk copy = *x;
    copy.on = bool_list_clone(copy.on);
    copy.known = measure_kind_option_list_clone(copy.known);
    return copy;
}
bool bound_walk_equal(const struct bound_walk *a, const struct bound_walk *b) {
    return bool_list_equal(a->on, b->on) && measure_kind_option_list_equal(a->known, b->known) && a->depth == b->depth && size_option_equal(a->deep, b->deep);
}
int bound_walk_compare(const struct bound_walk *a, const struct bound_walk *b) {
    int order = bool_list_compare(a->on, b->on);
    if (!order) order = measure_kind_option_list_compare(a->known, b->known);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    return order ? order : size_option_compare(a->deep, b->deep);
}
struct deeper deeper_clone(const struct deeper *x) {
    return *x;
}
bool deeper_equal(const struct deeper *a, const struct deeper *b) {
    (void)a;
    (void)b;
    return true;
}
int deeper_compare(const struct deeper *a, const struct deeper *b) {
    (void)a;
    (void)b;
    return 0;
}
struct forma_measure_value_list forma_measure_value_list_clone(struct forma_measure_value_list x) {
    struct forma_measure_value_list copy = COPY(x);
    EACH (item, copy) *item = forma_measure_value_clone(item);
    return copy;
}
bool forma_measure_value_list_equal(struct forma_measure_value_list a, struct forma_measure_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_measure_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_measure_value_list_compare(struct forma_measure_value_list a, struct forma_measure_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_measure_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct by_tuple by_tuple_clone(const struct by_tuple *x) {
    struct by_tuple copy = *x;
    copy.selected = size_option_x2_list_clone(copy.selected);
    copy.reads = u32_list_slice_list_pair_list_clone(copy.reads);
    copy.at = u8_list_clone(copy.at);
    return copy;
}
bool by_tuple_equal(const struct by_tuple *a, const struct by_tuple *b) {
    return size_option_x2_list_equal(a->selected, b->selected) && u32_list_slice_list_pair_list_equal(a->reads, b->reads) && u8_list_equal(a->at, b->at);
}
int by_tuple_compare(const struct by_tuple *a, const struct by_tuple *b) {
    int order = size_option_x2_list_compare(a->selected, b->selected);
    if (!order) order = u32_list_slice_list_pair_list_compare(a->reads, b->reads);
    return order ? order : u8_list_compare(a->at, b->at);
}
struct forma_check_checked forma_check_checked_clone(const struct forma_check_checked *x) {
    struct forma_check_checked copy = *x;
    copy.values = forma_measure_value_list_clone(copy.values);
    copy.dials = slice_list_clone(copy.dials);
    copy.reads = slice_list_clone(copy.reads);
    copy.names = slice_list_clone(copy.names);
    copy.bases = slice_list_clone(copy.bases);
    copy.by_tuple = by_tuple_clone(&copy.by_tuple);
    copy.pairs = slice_list_clone(copy.pairs);
    return copy;
}
bool forma_check_checked_equal(const struct forma_check_checked *a, const struct forma_check_checked *b) {
    return slice_equal(a->name, b->name) && slice_option_equal(a->role, b->role) && a->kind == b->kind && forma_measure_value_list_equal(a->values, b->values) && slice_list_equal(a->dials, b->dials) && slice_list_equal(a->reads, b->reads) && slice_list_equal(a->names, b->names) && slice_list_equal(a->bases, b->bases) && by_tuple_equal(&a->by_tuple, &b->by_tuple) && a->fixed == b->fixed && slice_list_equal(a->pairs, b->pairs);
}
int forma_check_checked_compare(const struct forma_check_checked *a, const struct forma_check_checked *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_option_compare(a->role, b->role);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = forma_measure_value_list_compare(a->values, b->values);
    if (!order) order = slice_list_compare(a->dials, b->dials);
    if (!order) order = slice_list_compare(a->reads, b->reads);
    if (!order) order = slice_list_compare(a->names, b->names);
    if (!order) order = slice_list_compare(a->bases, b->bases);
    if (!order) order = by_tuple_compare(&a->by_tuple, &b->by_tuple);
    if (!order) order = (a->fixed > b->fixed) - (a->fixed < b->fixed);
    return order ? order : slice_list_compare(a->pairs, b->pairs);
}
struct fold_follow fold_follow_clone(const struct fold_follow *x) {
    return *x;
}
bool fold_follow_equal(const struct fold_follow *a, const struct fold_follow *b) {
    return formula_equal(&a->formula, &b->formula) && a->dial == b->dial && wide_equal(&a->now, &b->now);
}
int fold_follow_compare(const struct fold_follow *a, const struct fold_follow *b) {
    int order = formula_compare(&a->formula, &b->formula);
    if (!order) order = (a->dial > b->dial) - (a->dial < b->dial);
    return order ? order : wide_compare(&a->now, &b->now);
}
struct half half_clone(const struct half *x) {
    return *x;
}
bool half_equal(const struct half *a, const struct half *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HALF_LEGACY:
        return rgba8_equal(a->legacy.srgb, b->legacy.srgb) && wide_equal(&a->legacy.wide, &b->legacy.wide);
    case HALF_WIDE:
        return wide_equal(&a->wide, &b->wide);
    case HALF_DIAL:
        return fold_follow_equal(&a->dial, &b->dial);
    default:
        return true;
    }
}
int half_compare(const struct half *a, const struct half *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HALF_LEGACY: {
        int order = rgba8_compare(a->legacy.srgb, b->legacy.srgb);
        return order ? order : wide_compare(&a->legacy.wide, &b->legacy.wide);
    }
    case HALF_WIDE: {
        return wide_compare(&a->wide, &b->wide);
    }
    case HALF_DIAL: {
        return fold_follow_compare(&a->dial, &b->dial);
    }
    default:
        return 0;
    }
}
struct fold_host fold_host_clone(const struct fold_host *x) {
    return *x;
}
bool fold_host_equal(const struct fold_host *a, const struct fold_host *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FOLD_HOST_ROLE:
        return slice_equal(a->role, b->role);
    case FOLD_HOST_PLATFORM:
        return slice_equal(a->platform.name, b->platform.name) && slice_x2_equal(&a->platform.values, &b->platform.values);
    default:
        return true;
    }
}
int fold_host_compare(const struct fold_host *a, const struct fold_host *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOLD_HOST_ROLE: {
        return slice_compare(a->role, b->role);
    }
    case FOLD_HOST_PLATFORM: {
        int order = slice_compare(a->platform.name, b->platform.name);
        return order ? order : slice_x2_compare(&a->platform.values, &b->platform.values);
    }
    default:
        return 0;
    }
}
struct fold_folded fold_folded_clone(const struct fold_folded *x) {
    return *x;
}
bool fold_folded_equal(const struct fold_folded *a, const struct fold_folded *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FOLD_FOLDED_ONE:
        return half_equal(&a->one, &b->one);
    case FOLD_FOLDED_PAIR:
        return half_equal(&a->pair.first, &b->pair.first) && half_equal(&a->pair.second, &b->pair.second);
    case FOLD_FOLDED_HOST:
        return fold_host_equal(&a->host, &b->host);
    default:
        return true;
    }
}
int fold_folded_compare(const struct fold_folded *a, const struct fold_folded *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOLD_FOLDED_ONE: {
        return half_compare(&a->one, &b->one);
    }
    case FOLD_FOLDED_PAIR: {
        int order = half_compare(&a->pair.first, &b->pair.first);
        return order ? order : half_compare(&a->pair.second, &b->pair.second);
    }
    case FOLD_FOLDED_HOST: {
        return fold_host_compare(&a->host, &b->host);
    }
    default:
        return 0;
    }
}
struct dial_value dial_value_clone(const struct dial_value *x) {
    return *x;
}
bool dial_value_equal(const struct dial_value *a, const struct dial_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DIAL_VALUE_INHERITED:
        return a->inherited == b->inherited;
    case DIAL_VALUE_COLOR:
        return fold_folded_equal(&a->color, &b->color);
    case DIAL_VALUE_NUMBER:
        return a->number == b->number;
    case DIAL_VALUE_LENGTH:
        return a->length == b->length;
    default:
        return true;
    }
}
int dial_value_compare(const struct dial_value *a, const struct dial_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DIAL_VALUE_INHERITED: {
        return (a->inherited > b->inherited) - (a->inherited < b->inherited);
    }
    case DIAL_VALUE_COLOR: {
        return fold_folded_compare(&a->color, &b->color);
    }
    case DIAL_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case DIAL_VALUE_LENGTH: {
        return (a->length > b->length) - (a->length < b->length);
    }
    default:
        return 0;
    }
}
struct forma_diagnostic_list forma_diagnostic_list_clone(struct forma_diagnostic_list x) {
    struct forma_diagnostic_list copy = COPY(x);
    return copy;
}
bool forma_diagnostic_list_equal(struct forma_diagnostic_list a, struct forma_diagnostic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_diagnostic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_diagnostic_list_compare(struct forma_diagnostic_list a, struct forma_diagnostic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_diagnostic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_dial_value_pair_map slice_size_dial_value_pair_map_clone(struct slice_size_dial_value_pair_map x) {
    struct slice_size_dial_value_pair_map copy = COPY(x);
    return copy;
}
bool slice_size_dial_value_pair_map_equal(struct slice_size_dial_value_pair_map a, struct slice_size_dial_value_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_dial_value_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_size_dial_value_pair_map_compare(struct slice_size_dial_value_pair_map a, struct slice_size_dial_value_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_dial_value_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct forma_measure_value_option_option_list forma_measure_value_option_option_list_clone(struct forma_measure_value_option_option_list x) {
    struct forma_measure_value_option_option_list copy = COPY(x);
    EACH (item, copy) *item = forma_measure_value_option_option_clone((*item));
    return copy;
}
bool forma_measure_value_option_option_list_equal(struct forma_measure_value_option_option_list a, struct forma_measure_value_option_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_measure_value_option_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int forma_measure_value_option_option_list_compare(struct forma_measure_value_option_option_list a, struct forma_measure_value_option_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_measure_value_option_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct measure_kind_list measure_kind_list_clone(struct measure_kind_list x) {
    struct measure_kind_list copy = COPY(x);
    return copy;
}
bool measure_kind_list_equal(struct measure_kind_list a, struct measure_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int measure_kind_list_compare(struct measure_kind_list a, struct measure_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct check_checker check_checker_clone(const struct check_checker *x) {
    struct check_checker copy = *x;
    copy.errors = forma_diagnostic_list_clone(copy.errors);
    copy.names = slice_size_map_clone(copy.names);
    copy.roles = slice_slice_slice_pair_map_clone(copy.roles);
    copy.dials = slice_size_dial_value_pair_map_clone(copy.dials);
    copy.axes = slice_size_slice_size_map_pair_map_clone(copy.axes);
    copy.radix = size_list_clone(copy.radix);
    copy.table = size_list_clone(copy.table);
    copy.memo = forma_measure_value_option_option_list_clone(copy.memo);
    copy.kinds = measure_kind_list_clone(copy.kinds);
    copy.bases = slice_list_clone(copy.bases);
    copy.used = size_set_list_clone(copy.used);
    copy.follows = size_set_list_clone(copy.follows);
    copy.refs = size_set_list_clone(copy.refs);
    copy.based = slice_list_list_clone(copy.based);
    copy.reads = size_set_list_clone(copy.reads);
    copy.stack = size_list_clone(copy.stack);
    copy.at = size_option_list_clone(copy.at);
    copy.tuple_refs = size_size_pair_u32_list_slice_list_pair_map_clone(copy.tuple_refs);
    copy.icons = slice_set_clone(copy.icons);
    copy.refused = bool_list_clone(copy.refused);
    copy.refused_names = slice_set_clone(copy.refused_names);
    copy.selected = size_option_set_list_clone(copy.selected);
    copy.selected_by_tuple = size_size_pair_size_option_x2_map_clone(copy.selected_by_tuple);
    return copy;
}
bool check_checker_equal(const struct check_checker *a, const struct check_checker *b) {
    return a->inherited == b->inherited && (a->design == b->design || (a->design && b->design && design_equal(a->design, b->design))) && forma_diagnostic_list_equal(a->errors, b->errors) && slice_size_map_equal(a->names, b->names) && slice_slice_slice_pair_map_equal(a->roles, b->roles) && slice_size_dial_value_pair_map_equal(a->dials, b->dials) && slice_size_slice_size_map_pair_map_equal(a->axes, b->axes) && size_list_equal(a->radix, b->radix) && a->tuples == b->tuples && size_list_equal(a->table, b->table) && forma_measure_value_option_option_list_equal(a->memo, b->memo) && measure_kind_list_equal(a->kinds, b->kinds) && a->named_length == b->named_length && slice_list_equal(a->bases, b->bases) && size_set_list_equal(a->used, b->used) && a->runtime == b->runtime && size_set_list_equal(a->follows, b->follows) && size_set_list_equal(a->refs, b->refs) && slice_list_list_equal(a->based, b->based) && size_set_list_equal(a->reads, b->reads) && size_list_equal(a->stack, b->stack) && a->traced == b->traced && size_option_list_equal(a->at, b->at) && size_size_pair_u32_list_slice_list_pair_map_equal(a->tuple_refs, b->tuple_refs) && slice_set_equal(a->icons, b->icons) && bool_list_equal(a->refused, b->refused) && slice_set_equal(a->refused_names, b->refused_names) && size_option_set_list_equal(a->selected, b->selected) && size_size_pair_size_option_x2_map_equal(a->selected_by_tuple, b->selected_by_tuple);
}
int check_checker_compare(const struct check_checker *a, const struct check_checker *b) {
    int order = (a->inherited > b->inherited) - (a->inherited < b->inherited);
    if (!order) order = (!a->design || !b->design ? !!a->design - !!b->design : design_compare(a->design, b->design));
    if (!order) order = forma_diagnostic_list_compare(a->errors, b->errors);
    if (!order) order = slice_size_map_compare(a->names, b->names);
    if (!order) order = slice_slice_slice_pair_map_compare(a->roles, b->roles);
    if (!order) order = slice_size_dial_value_pair_map_compare(a->dials, b->dials);
    if (!order) order = slice_size_slice_size_map_pair_map_compare(a->axes, b->axes);
    if (!order) order = size_list_compare(a->radix, b->radix);
    if (!order) order = (a->tuples > b->tuples) - (a->tuples < b->tuples);
    if (!order) order = size_list_compare(a->table, b->table);
    if (!order) order = forma_measure_value_option_option_list_compare(a->memo, b->memo);
    if (!order) order = measure_kind_list_compare(a->kinds, b->kinds);
    if (!order) order = 0;
    if (!order) order = slice_list_compare(a->bases, b->bases);
    if (!order) order = size_set_list_compare(a->used, b->used);
    if (!order) order = (a->runtime > b->runtime) - (a->runtime < b->runtime);
    if (!order) order = size_set_list_compare(a->follows, b->follows);
    if (!order) order = size_set_list_compare(a->refs, b->refs);
    if (!order) order = slice_list_list_compare(a->based, b->based);
    if (!order) order = size_set_list_compare(a->reads, b->reads);
    if (!order) order = size_list_compare(a->stack, b->stack);
    if (!order) order = (a->traced > b->traced) - (a->traced < b->traced);
    if (!order) order = size_option_list_compare(a->at, b->at);
    if (!order) order = size_size_pair_u32_list_slice_list_pair_map_compare(a->tuple_refs, b->tuple_refs);
    if (!order) order = slice_set_compare(a->icons, b->icons);
    if (!order) order = bool_list_compare(a->refused, b->refused);
    if (!order) order = slice_set_compare(a->refused_names, b->refused_names);
    if (!order) order = size_option_set_list_compare(a->selected, b->selected);
    return order ? order : size_size_pair_size_option_x2_map_compare(a->selected_by_tuple, b->selected_by_tuple);
}
struct check_literal check_literal_clone(const struct check_literal *x) {
    struct check_literal copy = *x;
    copy.roles = slice_slice_slice_pair_map_clone(copy.roles);
    return copy;
}
bool check_literal_equal(const struct check_literal *a, const struct check_literal *b) {
    return slice_slice_slice_pair_map_equal(a->roles, b->roles);
}
int check_literal_compare(const struct check_literal *a, const struct check_literal *b) {
    return slice_slice_slice_pair_map_compare(a->roles, b->roles);
}
struct steps steps_clone(struct steps x) {
    return x;
}
bool steps_equal(struct steps a, struct steps b) {
    return a.low == b.low && a.step == b.step && a.count == b.count;
}
int steps_compare(struct steps a, struct steps b) {
    int order = (a.low > b.low) - (a.low < b.low);
    if (!order) order = (a.step > b.step) - (a.step < b.step);
    return order ? order : (a.count > b.count) - (a.count < b.count);
}
struct running_dial running_dial_clone(struct running_dial x) {
    return x;
}
bool running_dial_equal(struct running_dial a, struct running_dial b) {
    return a.initial == b.initial && a.low == b.low && a.high == b.high && a.step == b.step;
}
int running_dial_compare(struct running_dial a, struct running_dial b) {
    int order = (a.initial > b.initial) - (a.initial < b.initial);
    if (!order) order = (a.low > b.low) - (a.low < b.low);
    if (!order) order = (a.high > b.high) - (a.high < b.high);
    return order ? order : (a.step > b.step) - (a.step < b.step);
}
struct forma_scope_scope forma_scope_scope_clone(const struct forma_scope_scope *x) {
    return *x;
}
bool forma_scope_scope_equal(const struct forma_scope_scope *a, const struct forma_scope_scope *b) {
    return (a->checker == b->checker || (a->checker && b->checker && check_checker_equal(a->checker, b->checker))) && a->tuple == b->tuple;
}
int forma_scope_scope_compare(const struct forma_scope_scope *a, const struct forma_scope_scope *b) {
    int order = (!a->checker || !b->checker ? !!a->checker - !!b->checker : check_checker_compare(a->checker, b->checker));
    return order ? order : (a->tuple > b->tuple) - (a->tuple < b->tuple);
}
struct color_fn_num color_fn_num_clone(struct color_fn_num x) {
    return x;
}
bool color_fn_num_equal(struct color_fn_num a, struct color_fn_num b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case COLOR_FN_NUM_N:
        return a.n == b.n;
    case COLOR_FN_NUM_ANGLE:
        return a.angle == b.angle;
    case COLOR_FN_NUM_PCT:
        return a.pct == b.pct;
    default:
        return true;
    }
}
int color_fn_num_compare(struct color_fn_num a, struct color_fn_num b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case COLOR_FN_NUM_N: {
        return (a.n > b.n) - (a.n < b.n);
    }
    case COLOR_FN_NUM_ANGLE: {
        return (a.angle > b.angle) - (a.angle < b.angle);
    }
    case COLOR_FN_NUM_PCT: {
        return (a.pct > b.pct) - (a.pct < b.pct);
    }
    default:
        return 0;
    }
}
struct color_fn_slot color_fn_slot_clone(struct color_fn_slot x) {
    return x;
}
bool color_fn_slot_equal(struct color_fn_slot a, struct color_fn_slot b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case COLOR_FN_SLOT_CHANNEL:
        return a.channel == b.channel;
    default:
        return true;
    }
}
int color_fn_slot_compare(struct color_fn_slot a, struct color_fn_slot b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case COLOR_FN_SLOT_CHANNEL: {
        return (a.channel > b.channel) - (a.channel < b.channel);
    }
    default:
        return 0;
    }
}
struct channels channels_clone(const struct channels *x) {
    return *x;
}
bool channels_equal(const struct channels *a, const struct channels *b) {
    return slice_x3_equal(&a->names, &b->names) && f64_x3_equal(&a->values, &b->values) && bool_x3_equal(&a->missing, &b->missing) && f64_option_equal(a->alpha, b->alpha);
}
int channels_compare(const struct channels *a, const struct channels *b) {
    int order = slice_x3_compare(&a->names, &b->names);
    if (!order) order = f64_x3_compare(&a->values, &b->values);
    if (!order) order = bool_x3_compare(&a->missing, &b->missing);
    return order ? order : f64_option_compare(a->alpha, b->alpha);
}
struct color_fn_end color_fn_end_clone(const struct color_fn_end *x) {
    return *x;
}
bool color_fn_end_equal(const struct color_fn_end *a, const struct color_fn_end *b) {
    return f64_x3_equal(&a->c, &b->c) && a->alpha == b->alpha && a->gray == b->gray && a->written == b->written;
}
int color_fn_end_compare(const struct color_fn_end *a, const struct color_fn_end *b) {
    int order = f64_x3_compare(&a->c, &b->c);
    if (!order) order = (a->alpha > b->alpha) - (a->alpha < b->alpha);
    if (!order) order = (a->gray > b->gray) - (a->gray < b->gray);
    return order ? order : (a->written > b->written) - (a->written < b->written);
}
struct fold_runtime_dial fold_runtime_dial_clone(struct fold_runtime_dial x) {
    return x;
}
bool fold_runtime_dial_equal(struct fold_runtime_dial a, struct fold_runtime_dial b) {
    return a.index == b.index && a.now == b.now;
}
int fold_runtime_dial_compare(struct fold_runtime_dial a, struct fold_runtime_dial b) {
    int order = (a.index > b.index) - (a.index < b.index);
    return order ? order : (a.now > b.now) - (a.now < b.now);
}
struct dial_form dial_form_clone(const struct dial_form *x) {
    return *x;
}
bool dial_form_equal(const struct dial_form *a, const struct dial_form *b) {
    return fold_runtime_dial_equal(a->dial, b->dial) && a->names == b->names;
}
int dial_form_compare(const struct dial_form *a, const struct dial_form *b) {
    int order = fold_runtime_dial_compare(a->dial, b->dial);
    return order ? order : 0;
}
struct syntax_at_slice syntax_at_slice_clone(const struct syntax_at_slice *x) {
    return *x;
}
bool syntax_at_slice_equal(const struct syntax_at_slice *a, const struct syntax_at_slice *b) {
    return slice_equal(a->value, b->value) && a->line == b->line && a->col == b->col;
}
int syntax_at_slice_compare(const struct syntax_at_slice *a, const struct syntax_at_slice *b) {
    int order = slice_compare(a->value, b->value);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct forma_component_param_list forma_component_param_list_clone(struct forma_component_param_list x) {
    struct forma_component_param_list copy = COPY(x);
    EACH (item, copy) *item = forma_component_param_clone(item);
    return copy;
}
bool forma_component_param_list_equal(struct forma_component_param_list a, struct forma_component_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_component_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_component_param_list_compare(struct forma_component_param_list a, struct forma_component_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_component_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_component component_component_clone(const struct component_component *x) {
    struct component_component copy = *x;
    copy.params = forma_component_param_list_clone(copy.params);
    return copy;
}
bool component_component_equal(const struct component_component *a, const struct component_component *b) {
    return syntax_at_slice_equal(&a->name, &b->name) && forma_component_param_list_equal(a->params, b->params);
}
int component_component_compare(const struct component_component *a, const struct component_component *b) {
    int order = syntax_at_slice_compare(&a->name, &b->name);
    return order ? order : forma_component_param_list_compare(a->params, b->params);
}
struct forma_component_param forma_component_param_clone(const struct forma_component_param *x) {
    struct forma_component_param copy = *x;
    copy.meta = slice_slice_pair_list_clone(copy.meta);
    return copy;
}
bool forma_component_param_equal(const struct forma_component_param *a, const struct forma_component_param *b) {
    return syntax_at_slice_equal(&a->name, &b->name) && slice_equal(a->kind, b->kind) && syntax_at_slice_equal(&a->value, &b->value) && slice_slice_pair_option_equal(a->range, b->range) && slice_slice_pair_list_equal(a->meta, b->meta);
}
int forma_component_param_compare(const struct forma_component_param *a, const struct forma_component_param *b) {
    int order = syntax_at_slice_compare(&a->name, &b->name);
    if (!order) order = slice_compare(a->kind, b->kind);
    if (!order) order = syntax_at_slice_compare(&a->value, &b->value);
    if (!order) order = slice_slice_pair_option_compare(a->range, b->range);
    return order ? order : slice_slice_pair_list_compare(a->meta, b->meta);
}
struct item_list_list item_list_list_clone(struct item_list_list x) {
    struct item_list_list copy = COPY(x);
    EACH (item, copy) *item = item_list_clone((*item));
    return copy;
}
bool item_list_list_equal(struct item_list_list a, struct item_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(item_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int item_list_list_compare(struct item_list_list a, struct item_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = item_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct item item_clone(const struct item *x) {
    struct item copy = *x;
    switch (copy.kind) {
    case ITEM_FUNC:
        copy.func.args = item_list_list_clone(copy.func.args);
        break;
    default:
        break;
    }
    return copy;
}
bool item_equal(const struct item *a, const struct item *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ITEM_IDENT:
        return slice_equal(a->ident, b->ident);
    case ITEM_HASH:
        return slice_equal(a->hash, b->hash);
    case ITEM_NUMBER:
        return a->number == b->number;
    case ITEM_PERCENT:
        return a->percent == b->percent;
    case ITEM_DIM:
        return a->dim.value == b->dim.value && slice_equal(a->dim.unit, b->dim.unit);
    case ITEM_STR:
        return slice_equal(a->str, b->str);
    case ITEM_FUNC:
        return slice_equal(a->func.name, b->func.name) && item_list_list_equal(a->func.args, b->func.args) && slice_equal(a->func.text, b->func.text);
    case ITEM_OP:
        return a->op == b->op;
    default:
        return true;
    }
}
int item_compare(const struct item *a, const struct item *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ITEM_IDENT: {
        return slice_compare(a->ident, b->ident);
    }
    case ITEM_HASH: {
        return slice_compare(a->hash, b->hash);
    }
    case ITEM_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case ITEM_PERCENT: {
        return (a->percent > b->percent) - (a->percent < b->percent);
    }
    case ITEM_DIM: {
        int order = (a->dim.value > b->dim.value) - (a->dim.value < b->dim.value);
        return order ? order : slice_compare(a->dim.unit, b->dim.unit);
    }
    case ITEM_STR: {
        return slice_compare(a->str, b->str);
    }
    case ITEM_FUNC: {
        int order = slice_compare(a->func.name, b->func.name);
        if (!order) order = item_list_list_compare(a->func.args, b->func.args);
        return order ? order : slice_compare(a->func.text, b->func.text);
    }
    case ITEM_OP: {
        return (a->op > b->op) - (a->op < b->op);
    }
    default:
        return 0;
    }
}
struct css_reader css_reader_clone(const struct css_reader *x) {
    struct css_reader copy = *x;
    copy.s = u8_list_clone(copy.s);
    return copy;
}
bool css_reader_equal(const struct css_reader *a, const struct css_reader *b) {
    return u8_list_equal(a->s, b->s) && slice_equal(a->text, b->text) && a->i == b->i && a->depth == b->depth;
}
int css_reader_compare(const struct css_reader *a, const struct css_reader *b) {
    int order = u8_list_compare(a->s, b->s);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = (a->i > b->i) - (a->i < b->i);
    return order ? order : (a->depth > b->depth) - (a->depth < b->depth);
}
struct edit_op edit_op_clone(const struct edit_op *x) {
    struct edit_op copy = *x;
    switch (copy.kind) {
    case EDIT_OP_SET_TOKEN:
        copy.set_token.when = slice_slice_pair_list_clone(copy.set_token.when);
        break;
    case EDIT_OP_UNSET_TOKEN_WHEN:
        copy.unset_token_when.when = slice_slice_pair_list_clone(copy.unset_token_when.when);
        break;
    case EDIT_OP_ADD_TOKEN:
        copy.add_token.meta = slice_list_clone(copy.add_token.meta);
        copy.add_token.whens = slice_slice_pair_list_slice_slice_option_triple_list_clone(copy.add_token.whens);
        break;
    case EDIT_OP_SET_PARAM:
        copy.set_param.when = slice_slice_pair_list_clone(copy.set_param.when);
        break;
    case EDIT_OP_UNSET_PARAM:
        copy.unset_param.when = slice_slice_pair_list_clone(copy.unset_param.when);
        break;
    case EDIT_OP_ADD_AXIS:
        copy.add_axis.values = slice_list_clone(copy.add_axis.values);
        break;
    case EDIT_OP_RESTORE:
        copy.restore.lines = slice_list_clone(copy.restore.lines);
        break;
    default:
        break;
    }
    return copy;
}
bool edit_op_equal(const struct edit_op *a, const struct edit_op *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EDIT_OP_SET_DIAL:
        return slice_equal(a->set_dial.name, b->set_dial.name) && slice_equal(a->set_dial.value, b->set_dial.value);
    case EDIT_OP_SET_TOKEN:
        return slice_equal(a->set_token.name, b->set_token.name) && slice_slice_pair_list_equal(a->set_token.when, b->set_token.when) && slice_equal(a->set_token.value, b->set_token.value) && size_option_equal(a->set_token.at, b->set_token.at) && slice_option_equal(a->set_token.comment, b->set_token.comment);
    case EDIT_OP_UNSET_TOKEN_WHEN:
        return slice_equal(a->unset_token_when.name, b->unset_token_when.name) && slice_slice_pair_list_equal(a->unset_token_when.when, b->unset_token_when.when);
    case EDIT_OP_ADD_TOKEN:
        return slice_equal(a->add_token.name, b->add_token.name) && slice_option_equal(a->add_token.kind, b->add_token.kind) && slice_equal(a->add_token.value, b->add_token.value) && slice_list_equal(a->add_token.meta, b->add_token.meta) && slice_slice_pair_list_slice_slice_option_triple_list_equal(a->add_token.whens, b->add_token.whens) && slice_option_equal(a->add_token.comment, b->add_token.comment) && slice_option_equal(a->add_token.before, b->add_token.before);
    case EDIT_OP_RENAME_TOKEN:
        return slice_equal(a->rename_token.from, b->rename_token.from) && slice_equal(a->rename_token.to, b->rename_token.to);
    case EDIT_OP_REMOVE_TOKEN:
        return slice_equal(a->remove_token.name, b->remove_token.name);
    case EDIT_OP_SET_PARAM:
        return slice_equal(a->set_param.name, b->set_param.name) && slice_slice_pair_list_equal(a->set_param.when, b->set_param.when) && slice_equal(a->set_param.value, b->set_param.value) && slice_option_equal(a->set_param.respell, b->set_param.respell);
    case EDIT_OP_UNSET_PARAM:
        return slice_equal(a->unset_param.name, b->unset_param.name) && slice_slice_pair_list_equal(a->unset_param.when, b->unset_param.when) && slice_option_equal(a->unset_param.respell, b->unset_param.respell);
    case EDIT_OP_ADD_AXIS_VALUE:
        return slice_equal(a->add_axis_value.axis, b->add_axis_value.axis) && slice_equal(a->add_axis_value.value, b->add_axis_value.value) && slice_option_equal(a->add_axis_value.before, b->add_axis_value.before);
    case EDIT_OP_REMOVE_AXIS_VALUE:
        return slice_equal(a->remove_axis_value.axis, b->remove_axis_value.axis) && slice_equal(a->remove_axis_value.value, b->remove_axis_value.value);
    case EDIT_OP_ADD_AXIS:
        return slice_equal(a->add_axis.name, b->add_axis.name) && slice_list_equal(a->add_axis.values, b->add_axis.values) && a->add_axis.under_dark == b->add_axis.under_dark;
    case EDIT_OP_RESTORE:
        return a->restore.line == b->restore.line && a->restore.remove == b->restore.remove && slice_list_equal(a->restore.lines, b->restore.lines) && a->restore.newline == b->restore.newline;
    default:
        return true;
    }
}
int edit_op_compare(const struct edit_op *a, const struct edit_op *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EDIT_OP_SET_DIAL: {
        int order = slice_compare(a->set_dial.name, b->set_dial.name);
        return order ? order : slice_compare(a->set_dial.value, b->set_dial.value);
    }
    case EDIT_OP_SET_TOKEN: {
        int order = slice_compare(a->set_token.name, b->set_token.name);
        if (!order) order = slice_slice_pair_list_compare(a->set_token.when, b->set_token.when);
        if (!order) order = slice_compare(a->set_token.value, b->set_token.value);
        if (!order) order = size_option_compare(a->set_token.at, b->set_token.at);
        return order ? order : slice_option_compare(a->set_token.comment, b->set_token.comment);
    }
    case EDIT_OP_UNSET_TOKEN_WHEN: {
        int order = slice_compare(a->unset_token_when.name, b->unset_token_when.name);
        return order ? order : slice_slice_pair_list_compare(a->unset_token_when.when, b->unset_token_when.when);
    }
    case EDIT_OP_ADD_TOKEN: {
        int order = slice_compare(a->add_token.name, b->add_token.name);
        if (!order) order = slice_option_compare(a->add_token.kind, b->add_token.kind);
        if (!order) order = slice_compare(a->add_token.value, b->add_token.value);
        if (!order) order = slice_list_compare(a->add_token.meta, b->add_token.meta);
        if (!order) order = slice_slice_pair_list_slice_slice_option_triple_list_compare(a->add_token.whens, b->add_token.whens);
        if (!order) order = slice_option_compare(a->add_token.comment, b->add_token.comment);
        return order ? order : slice_option_compare(a->add_token.before, b->add_token.before);
    }
    case EDIT_OP_RENAME_TOKEN: {
        int order = slice_compare(a->rename_token.from, b->rename_token.from);
        return order ? order : slice_compare(a->rename_token.to, b->rename_token.to);
    }
    case EDIT_OP_REMOVE_TOKEN: {
        return slice_compare(a->remove_token.name, b->remove_token.name);
    }
    case EDIT_OP_SET_PARAM: {
        int order = slice_compare(a->set_param.name, b->set_param.name);
        if (!order) order = slice_slice_pair_list_compare(a->set_param.when, b->set_param.when);
        if (!order) order = slice_compare(a->set_param.value, b->set_param.value);
        return order ? order : slice_option_compare(a->set_param.respell, b->set_param.respell);
    }
    case EDIT_OP_UNSET_PARAM: {
        int order = slice_compare(a->unset_param.name, b->unset_param.name);
        if (!order) order = slice_slice_pair_list_compare(a->unset_param.when, b->unset_param.when);
        return order ? order : slice_option_compare(a->unset_param.respell, b->unset_param.respell);
    }
    case EDIT_OP_ADD_AXIS_VALUE: {
        int order = slice_compare(a->add_axis_value.axis, b->add_axis_value.axis);
        if (!order) order = slice_compare(a->add_axis_value.value, b->add_axis_value.value);
        return order ? order : slice_option_compare(a->add_axis_value.before, b->add_axis_value.before);
    }
    case EDIT_OP_REMOVE_AXIS_VALUE: {
        int order = slice_compare(a->remove_axis_value.axis, b->remove_axis_value.axis);
        return order ? order : slice_compare(a->remove_axis_value.value, b->remove_axis_value.value);
    }
    case EDIT_OP_ADD_AXIS: {
        int order = slice_compare(a->add_axis.name, b->add_axis.name);
        if (!order) order = slice_list_compare(a->add_axis.values, b->add_axis.values);
        return order ? order : (a->add_axis.under_dark > b->add_axis.under_dark) - (a->add_axis.under_dark < b->add_axis.under_dark);
    }
    case EDIT_OP_RESTORE: {
        int order = (a->restore.line > b->restore.line) - (a->restore.line < b->restore.line);
        if (!order) order = (a->restore.remove > b->restore.remove) - (a->restore.remove < b->restore.remove);
        if (!order) order = slice_list_compare(a->restore.lines, b->restore.lines);
        return order ? order : (a->restore.newline > b->restore.newline) - (a->restore.newline < b->restore.newline);
    }
    default:
        return 0;
    }
}
struct batch_index batch_index_clone(const struct batch_index *x) {
    struct batch_index copy = *x;
    copy.by_name = slice_size_map_clone(copy.by_name);
    copy.by_role = slice_size_map_clone(copy.by_role);
    return copy;
}
bool batch_index_equal(const struct batch_index *a, const struct batch_index *b) {
    return slice_size_map_equal(a->by_name, b->by_name) && slice_size_map_equal(a->by_role, b->by_role);
}
int batch_index_compare(const struct batch_index *a, const struct batch_index *b) {
    int order = slice_size_map_compare(a->by_name, b->by_name);
    return order ? order : slice_size_map_compare(a->by_role, b->by_role);
}
struct fold_error fold_error_clone(const struct fold_error *x) {
    return *x;
}
bool fold_error_equal(const struct fold_error *a, const struct fold_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message);
}
int fold_error_compare(const struct fold_error *a, const struct fold_error *b) {
    int order = slice_compare(a->id, b->id);
    return order ? order : slice_compare(a->message, b->message);
}
struct atom_f64_pair_list atom_f64_pair_list_clone(struct atom_f64_pair_list x) {
    struct atom_f64_pair_list copy = COPY(x);
    EACH (item, copy) *item = atom_f64_pair_clone(item);
    return copy;
}
bool atom_f64_pair_list_equal(struct atom_f64_pair_list a, struct atom_f64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(atom_f64_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int atom_f64_pair_list_compare(struct atom_f64_pair_list a, struct atom_f64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = atom_f64_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct residual residual_clone(const struct residual *x) {
    struct residual copy = *x;
    copy.terms = atom_f64_pair_list_clone(copy.terms);
    return copy;
}
bool residual_equal(const struct residual *a, const struct residual *b) {
    return atom_f64_pair_list_equal(a->terms, b->terms) && a->px == b->px;
}
int residual_compare(const struct residual *a, const struct residual *b) {
    int order = atom_f64_pair_list_compare(a->terms, b->terms);
    return order ? order : (a->px > b->px) - (a->px < b->px);
}
struct measure_length measure_length_clone(const struct measure_length *x) {
    struct measure_length copy = *x;
    switch (copy.kind) {
    case MEASURE_LENGTH_BASE:
        copy.base = residual_clone(&copy.base);
        break;
    default:
        break;
    }
    return copy;
}
bool measure_length_equal(const struct measure_length *a, const struct measure_length *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MEASURE_LENGTH_PX:
        return a->px == b->px;
    case MEASURE_LENGTH_REM:
        return a->rem == b->rem;
    case MEASURE_LENGTH_EM:
        return a->em == b->em;
    case MEASURE_LENGTH_NAMED:
        return slice_equal(a->named, b->named);
    case MEASURE_LENGTH_BASE:
        return residual_equal(&a->base, &b->base);
    default:
        return true;
    }
}
int measure_length_compare(const struct measure_length *a, const struct measure_length *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MEASURE_LENGTH_PX: {
        return (a->px > b->px) - (a->px < b->px);
    }
    case MEASURE_LENGTH_REM: {
        return (a->rem > b->rem) - (a->rem < b->rem);
    }
    case MEASURE_LENGTH_EM: {
        return (a->em > b->em) - (a->em < b->em);
    }
    case MEASURE_LENGTH_NAMED: {
        return slice_compare(a->named, b->named);
    }
    case MEASURE_LENGTH_BASE: {
        return residual_compare(&a->base, &b->base);
    }
    default:
        return 0;
    }
}
struct shadow_shadow_list shadow_shadow_list_clone(struct shadow_shadow_list x) {
    struct shadow_shadow_list copy = COPY(x);
    EACH (item, copy) *item = shadow_shadow_clone(item);
    return copy;
}
bool shadow_shadow_list_equal(struct shadow_shadow_list a, struct shadow_shadow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shadow_shadow_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shadow_shadow_list_compare(struct shadow_shadow_list a, struct shadow_shadow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shadow_shadow_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shadows shadows_clone(const struct shadows *x) {
    struct shadows copy = *x;
    copy.list = shadow_shadow_list_clone(copy.list);
    return copy;
}
bool shadows_equal(const struct shadows *a, const struct shadows *b) {
    return a->text == b->text && shadow_shadow_list_equal(a->list, b->list);
}
int shadows_compare(const struct shadows *a, const struct shadows *b) {
    int order = (a->text > b->text) - (a->text < b->text);
    return order ? order : shadow_shadow_list_compare(a->list, b->list);
}
struct typeface_type typeface_type_clone(const struct typeface_type *x) {
    struct typeface_type copy = *x;
    copy.size = measure_length_clone(&copy.size);
    return copy;
}
bool typeface_type_equal(const struct typeface_type *a, const struct typeface_type *b) {
    return slice_option_equal(a->style, b->style) && u16_option_equal(a->weight, b->weight) && measure_length_equal(&a->size, &b->size) && slice_option_equal(a->leading, b->leading) && slice_option_equal(a->family, b->family);
}
int typeface_type_compare(const struct typeface_type *a, const struct typeface_type *b) {
    int order = slice_option_compare(a->style, b->style);
    if (!order) order = u16_option_compare(a->weight, b->weight);
    if (!order) order = measure_length_compare(&a->size, &b->size);
    if (!order) order = slice_option_compare(a->leading, b->leading);
    return order ? order : slice_option_compare(a->family, b->family);
}
struct fold_named fold_named_clone(const struct fold_named *x) {
    struct fold_named copy = *x;
    switch (copy.kind) {
    case FOLD_NAMED_LENGTH:
        copy.length = measure_length_clone(&copy.length);
        break;
    case FOLD_NAMED_SHADOW:
        copy.shadow = shadows_clone(&copy.shadow);
        break;
    case FOLD_NAMED_TYPE:
        copy.type = typeface_type_clone(&copy.type);
        break;
    default:
        break;
    }
    return copy;
}
bool fold_named_equal(const struct fold_named *a, const struct fold_named *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FOLD_NAMED_COLOR:
        return fold_folded_equal(&a->color, &b->color);
    case FOLD_NAMED_NUMBER:
        return a->number == b->number;
    case FOLD_NAMED_LENGTH:
        return measure_length_equal(&a->length, &b->length);
    case FOLD_NAMED_DURATION:
        return a->duration == b->duration;
    case FOLD_NAMED_EASING:
        return slice_equal(a->easing, b->easing);
    case FOLD_NAMED_SHADOW:
        return shadows_equal(&a->shadow, &b->shadow);
    case FOLD_NAMED_TYPE:
        return typeface_type_equal(&a->type, &b->type);
    case FOLD_NAMED_FAMILY:
        return slice_equal(a->family, b->family);
    case FOLD_NAMED_ROLE:
        return slice_equal(a->role, b->role);
    default:
        return true;
    }
}
int fold_named_compare(const struct fold_named *a, const struct fold_named *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOLD_NAMED_COLOR: {
        return fold_folded_compare(&a->color, &b->color);
    }
    case FOLD_NAMED_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case FOLD_NAMED_LENGTH: {
        return measure_length_compare(&a->length, &b->length);
    }
    case FOLD_NAMED_DURATION: {
        return (a->duration > b->duration) - (a->duration < b->duration);
    }
    case FOLD_NAMED_EASING: {
        return slice_compare(a->easing, b->easing);
    }
    case FOLD_NAMED_SHADOW: {
        return shadows_compare(&a->shadow, &b->shadow);
    }
    case FOLD_NAMED_TYPE: {
        return typeface_type_compare(&a->type, &b->type);
    }
    case FOLD_NAMED_FAMILY: {
        return slice_compare(a->family, b->family);
    }
    case FOLD_NAMED_ROLE: {
        return slice_compare(a->role, b->role);
    }
    default:
        return 0;
    }
}
struct icon_icon icon_icon_clone(const struct icon_icon *x) {
    return *x;
}
bool icon_icon_equal(const struct icon_icon *a, const struct icon_icon *b) {
    return slice_equal(a->name, b->name) && slice_option_equal(a->sf, b->sf) && slice_option_equal(a->material, b->material) && slice_option_equal(a->svg, b->svg) && a->line == b->line && a->written == b->written && a->col == b->col;
}
int icon_icon_compare(const struct icon_icon *a, const struct icon_icon *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_option_compare(a->sf, b->sf);
    if (!order) order = slice_option_compare(a->material, b->material);
    if (!order) order = slice_option_compare(a->svg, b->svg);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    if (!order) order = (a->written > b->written) - (a->written < b->written);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct astryx_kind astryx_kind_clone(const struct astryx_kind *x) {
    struct astryx_kind copy = *x;
    switch (copy.kind) {
    case ASTRYX_KIND_COLOUR:
        copy.colour = slice_list_clone(copy.colour);
        break;
    case ASTRYX_KIND_OTHER:
        copy.other.values = slice_list_clone(copy.other.values);
        break;
    default:
        break;
    }
    return copy;
}
bool astryx_kind_equal(const struct astryx_kind *a, const struct astryx_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ASTRYX_KIND_COLOUR:
        return slice_list_equal(a->colour, b->colour);
    case ASTRYX_KIND_OTHER:
        return slice_equal(a->other.name, b->other.name) && slice_list_equal(a->other.values, b->other.values);
    case ASTRYX_KIND_REPORTED:
        return slice_equal(a->reported, b->reported);
    default:
        return true;
    }
}
int astryx_kind_compare(const struct astryx_kind *a, const struct astryx_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ASTRYX_KIND_COLOUR: {
        return slice_list_compare(a->colour, b->colour);
    }
    case ASTRYX_KIND_OTHER: {
        int order = slice_compare(a->other.name, b->other.name);
        return order ? order : slice_list_compare(a->other.values, b->other.values);
    }
    case ASTRYX_KIND_REPORTED: {
        return slice_compare(a->reported, b->reported);
    }
    default:
        return 0;
    }
}
struct forma_dtcg_scope_list forma_dtcg_scope_list_clone(struct forma_dtcg_scope_list x) {
    struct forma_dtcg_scope_list copy = COPY(x);
    EACH (item, copy) *item = forma_dtcg_scope_clone(item);
    return copy;
}
bool forma_dtcg_scope_list_equal(struct forma_dtcg_scope_list a, struct forma_dtcg_scope_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_dtcg_scope_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_dtcg_scope_list_compare(struct forma_dtcg_scope_list a, struct forma_dtcg_scope_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_dtcg_scope_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct forma_dtcg_scope forma_dtcg_scope_clone(const struct forma_dtcg_scope *x) {
    struct forma_dtcg_scope copy = *x;
    switch (copy.kind) {
    case FORMA_DTCG_SCOPE_ALL:
        copy.all = forma_dtcg_scope_list_clone(copy.all);
        break;
    default:
        break;
    }
    return copy;
}
bool forma_dtcg_scope_equal(const struct forma_dtcg_scope *a, const struct forma_dtcg_scope *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FORMA_DTCG_SCOPE_SCHEME:
        return a->scheme == b->scheme;
    case FORMA_DTCG_SCOPE_AXIS:
        return slice_equal(a->axis.name, b->axis.name) && slice_equal(a->axis.value, b->axis.value);
    case FORMA_DTCG_SCOPE_ALL:
        return forma_dtcg_scope_list_equal(a->all, b->all);
    default:
        return true;
    }
}
int forma_dtcg_scope_compare(const struct forma_dtcg_scope *a, const struct forma_dtcg_scope *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FORMA_DTCG_SCOPE_SCHEME: {
        return (a->scheme > b->scheme) - (a->scheme < b->scheme);
    }
    case FORMA_DTCG_SCOPE_AXIS: {
        int order = slice_compare(a->axis.name, b->axis.name);
        return order ? order : slice_compare(a->axis.value, b->axis.value);
    }
    case FORMA_DTCG_SCOPE_ALL: {
        return forma_dtcg_scope_list_compare(a->all, b->all);
    }
    default:
        return 0;
    }
}
struct def def_clone(const struct def *x) {
    return *x;
}
bool def_equal(const struct def *a, const struct def *b) {
    return slice_equal(a->file, b->file) && slice_equal(a->path, b->path) && slice_option_equal(a->ty, b->ty) && json_equal(a->value, b->value) && slice_option_equal(a->refused, b->refused);
}
int def_compare(const struct def *a, const struct def *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = slice_option_compare(a->ty, b->ty);
    if (!order) order = json_compare(a->value, b->value);
    return order ? order : slice_option_compare(a->refused, b->refused);
}
struct layer layer_clone(const struct layer *x) {
    struct layer copy = *x;
    copy.scopes = forma_dtcg_scope_list_clone(copy.scopes);
    copy.defs = size_list_clone(copy.defs);
    return copy;
}
bool layer_equal(const struct layer *a, const struct layer *b) {
    return forma_dtcg_scope_list_equal(a->scopes, b->scopes) && size_list_equal(a->defs, b->defs);
}
int layer_compare(const struct layer *a, const struct layer *b) {
    int order = forma_dtcg_scope_list_compare(a->scopes, b->scopes);
    return order ? order : size_list_compare(a->defs, b->defs);
}
struct def_list def_list_clone(struct def_list x) {
    struct def_list copy = COPY(x);
    return copy;
}
bool def_list_equal(struct def_list a, struct def_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(def_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int def_list_compare(struct def_list a, struct def_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = def_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layer_list layer_list_clone(struct layer_list x) {
    struct layer_list copy = COPY(x);
    EACH (item, copy) *item = layer_clone(item);
    return copy;
}
bool layer_list_equal(struct layer_list a, struct layer_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layer_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int layer_list_compare(struct layer_list a, struct layer_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layer_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dtcg_read dtcg_read_clone(const struct dtcg_read *x) {
    struct dtcg_read copy = *x;
    copy.defs = def_list_clone(copy.defs);
    copy.layers = layer_list_clone(copy.layers);
    copy.unused = size_slice_pair_list_clone(copy.unused);
    copy.written = slice_slice_option_pair_slice_set_map_clone(copy.written);
    copy.dims = slice_slice_list_pair_list_clone(copy.dims);
    return copy;
}
bool dtcg_read_equal(const struct dtcg_read *a, const struct dtcg_read *b) {
    return def_list_equal(a->defs, b->defs) && layer_list_equal(a->layers, b->layers) && size_slice_pair_list_equal(a->unused, b->unused) && slice_slice_option_pair_slice_set_map_equal(a->written, b->written) && slice_slice_list_pair_list_equal(a->dims, b->dims) && a->flat == b->flat;
}
int dtcg_read_compare(const struct dtcg_read *a, const struct dtcg_read *b) {
    int order = def_list_compare(a->defs, b->defs);
    if (!order) order = layer_list_compare(a->layers, b->layers);
    if (!order) order = size_slice_pair_list_compare(a->unused, b->unused);
    if (!order) order = slice_slice_option_pair_slice_set_map_compare(a->written, b->written);
    if (!order) order = slice_slice_list_pair_list_compare(a->dims, b->dims);
    return order ? order : (a->flat > b->flat) - (a->flat < b->flat);
}
struct dtcg_kind dtcg_kind_clone(const struct dtcg_kind *x) {
    return *x;
}
bool dtcg_kind_equal(const struct dtcg_kind *a, const struct dtcg_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DTCG_KIND_OTHER:
        return slice_equal(a->other, b->other);
    case DTCG_KIND_REPORTED:
        return slice_equal(a->reported, b->reported);
    default:
        return true;
    }
}
int dtcg_kind_compare(const struct dtcg_kind *a, const struct dtcg_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DTCG_KIND_OTHER: {
        return slice_compare(a->other, b->other);
    }
    case DTCG_KIND_REPORTED: {
        return slice_compare(a->reported, b->reported);
    }
    default:
        return 0;
    }
}
struct pen_at pen_at_clone(const struct pen_at *x) {
    return *x;
}
bool pen_at_equal(const struct pen_at *a, const struct pen_at *b) {
    return slice_option_equal(a->key, b->key) && slice_option_equal(a->parent, b->parent) && slice_option_equal(a->holder, b->holder) && slice_option_equal(a->outer, b->outer) && a->gradient == b->gradient && a->opaque == b->opaque && a->ids == b->ids;
}
int pen_at_compare(const struct pen_at *a, const struct pen_at *b) {
    int order = slice_option_compare(a->key, b->key);
    if (!order) order = slice_option_compare(a->parent, b->parent);
    if (!order) order = slice_option_compare(a->holder, b->holder);
    if (!order) order = slice_option_compare(a->outer, b->outer);
    if (!order) order = (a->gradient > b->gradient) - (a->gradient < b->gradient);
    if (!order) order = (a->opaque > b->opaque) - (a->opaque < b->opaque);
    return order ? order : (a->ids > b->ids) - (a->ids < b->ids);
}
struct engine_names engine_names_clone(const struct engine_names *x) {
    struct engine_names copy = *x;
    copy.names = slice_slice_map_clone(copy.names);
    copy.order = slice_list_clone(copy.order);
    copy.collided = slice_slice_map_clone(copy.collided);
    copy.aux = slice_set_clone(copy.aux);
    return copy;
}
bool engine_names_equal(const struct engine_names *a, const struct engine_names *b) {
    return slice_slice_map_equal(a->names, b->names) && slice_list_equal(a->order, b->order) && slice_slice_map_equal(a->collided, b->collided) && slice_set_equal(a->aux, b->aux);
}
int engine_names_compare(const struct engine_names *a, const struct engine_names *b) {
    int order = slice_slice_map_compare(a->names, b->names);
    if (!order) order = slice_list_compare(a->order, b->order);
    if (!order) order = slice_slice_map_compare(a->collided, b->collided);
    return order ? order : slice_set_compare(a->aux, b->aux);
}
struct engine_read engine_read_clone(const struct engine_read *x) {
    struct engine_read copy = *x;
    copy.decls = slice_slice_slice_slice_option_bool_pair_list_tuple_list_clone(copy.decls);
    copy.winners = slice_option_bool_pair_slice_pair_size_map_clone(copy.winners);
    copy.memo = slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_clone(copy.memo);
    return copy;
}
bool engine_read_equal(const struct engine_read *a, const struct engine_read *b) {
    return slice_slice_slice_slice_option_bool_pair_list_tuple_list_equal(a->decls, b->decls) && slice_option_bool_pair_slice_pair_size_map_equal(a->winners, b->winners) && (a->names == b->names || (a->names && b->names && engine_names_equal(a->names, b->names))) && a->literal == b->literal && slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_equal(a->memo, b->memo);
}
int engine_read_compare(const struct engine_read *a, const struct engine_read *b) {
    int order = slice_slice_slice_slice_option_bool_pair_list_tuple_list_compare(a->decls, b->decls);
    if (!order) order = slice_option_bool_pair_slice_pair_size_map_compare(a->winners, b->winners);
    if (!order) order = (!a->names || !b->names ? !!a->names - !!b->names : engine_names_compare(a->names, b->names));
    if (!order) order = 0;
    return order ? order : slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_compare(a->memo, b->memo);
}
struct counted counted_clone(struct counted x) {
    return x;
}
bool counted_equal(struct counted a, struct counted b) {
    return a.source == b.source && a.mapped == b.mapped && a.reported == b.reported;
}
int counted_compare(struct counted a, struct counted b) {
    int order = (a.source > b.source) - (a.source < b.source);
    if (!order) order = (a.mapped > b.mapped) - (a.mapped < b.mapped);
    return order ? order : (a.reported > b.reported) - (a.reported < b.reported);
}
struct block block_clone(const struct block *x) {
    struct block copy = *x;
    copy.context = slice_list_clone(copy.context);
    copy.decls = slice_slice_pair_list_clone(copy.decls);
    return copy;
}
bool block_equal(const struct block *a, const struct block *b) {
    return slice_list_equal(a->context, b->context) && slice_slice_pair_list_equal(a->decls, b->decls);
}
int block_compare(const struct block *a, const struct block *b) {
    int order = slice_list_compare(a->context, b->context);
    return order ? order : slice_slice_pair_list_compare(a->decls, b->decls);
}
struct block_list block_list_clone(struct block_list x) {
    struct block_list copy = COPY(x);
    EACH (item, copy) *item = block_clone(item);
    return copy;
}
bool block_list_equal(struct block_list a, struct block_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(block_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int block_list_compare(struct block_list a, struct block_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = block_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reading reading_clone(const struct reading *x) {
    struct reading copy = *x;
    copy.out = block_list_clone(copy.out);
    copy.deep = slice_size_slice_triple_list_clone(copy.deep);
    return copy;
}
bool reading_equal(const struct reading *a, const struct reading *b) {
    return block_list_equal(a->out, b->out) && slice_size_slice_triple_list_equal(a->deep, b->deep) && a->copied == b->copied;
}
int reading_compare(const struct reading *a, const struct reading *b) {
    int order = block_list_compare(a->out, b->out);
    if (!order) order = slice_size_slice_triple_list_compare(a->deep, b->deep);
    return order ? order : (a->copied > b->copied) - (a->copied < b->copied);
}
struct reach_index reach_index_clone(const struct reach_index *x) {
    struct reach_index copy = *x;
    copy.roles = slice_bool_pair_list_clone(copy.roles);
    copy.exact = slice_size_map_clone(copy.exact);
    copy.by_role = slice_size_map_clone(copy.by_role);
    return copy;
}
bool reach_index_equal(const struct reach_index *a, const struct reach_index *b) {
    return slice_bool_pair_list_equal(a->roles, b->roles) && slice_size_map_equal(a->exact, b->exact) && slice_size_map_equal(a->by_role, b->by_role);
}
int reach_index_compare(const struct reach_index *a, const struct reach_index *b) {
    int order = slice_bool_pair_list_compare(a->roles, b->roles);
    if (!order) order = slice_size_map_compare(a->exact, b->exact);
    return order ? order : slice_size_map_compare(a->by_role, b->by_role);
}
struct tailwind_kind tailwind_kind_clone(const struct tailwind_kind *x) {
    return *x;
}
bool tailwind_kind_equal(const struct tailwind_kind *a, const struct tailwind_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TAILWIND_KIND_COLOUR:
        return slice_equal(a->colour.name, b->colour.name) && slice_option_equal(a->colour.mode, b->colour.mode);
    case TAILWIND_KIND_OTHER:
        return slice_equal(a->other.first, b->other.first) && slice_equal(a->other.second, b->other.second) && slice_option_equal(a->other.third, b->other.third);
    case TAILWIND_KIND_REPORTED:
        return slice_equal(a->reported, b->reported);
    default:
        return true;
    }
}
int tailwind_kind_compare(const struct tailwind_kind *a, const struct tailwind_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TAILWIND_KIND_COLOUR: {
        int order = slice_compare(a->colour.name, b->colour.name);
        return order ? order : slice_option_compare(a->colour.mode, b->colour.mode);
    }
    case TAILWIND_KIND_OTHER: {
        int order = slice_compare(a->other.first, b->other.first);
        if (!order) order = slice_compare(a->other.second, b->other.second);
        return order ? order : slice_option_compare(a->other.third, b->other.third);
    }
    case TAILWIND_KIND_REPORTED: {
        return slice_compare(a->reported, b->reported);
    }
    default:
        return 0;
    }
}
struct lex_line lex_line_clone(const struct lex_line *x) {
    return *x;
}
bool lex_line_equal(const struct lex_line *a, const struct lex_line *b) {
    return a->indent == b->indent && slice_equal(a->text, b->text) && a->line == b->line && a->col == b->col;
}
int lex_line_compare(const struct lex_line *a, const struct lex_line *b) {
    int order = (a->indent > b->indent) - (a->indent < b->indent);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct forma_diagnostic forma_diagnostic_clone(const struct forma_diagnostic *x) {
    return *x;
}
bool forma_diagnostic_equal(const struct forma_diagnostic *a, const struct forma_diagnostic *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && a->line == b->line && a->col == b->col;
}
int forma_diagnostic_compare(const struct forma_diagnostic *a, const struct forma_diagnostic *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct forma_role forma_role_clone(const struct forma_role *x) {
    return *x;
}
bool forma_role_equal(const struct forma_role *a, const struct forma_role *b) {
    return slice_equal(a->name, b->name) && a->system == b->system && slice_x2_equal(&a->fallback, &b->fallback) && a->accent == b->accent;
}
int forma_role_compare(const struct forma_role *a, const struct forma_role *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->system > b->system) - (a->system < b->system);
    if (!order) order = slice_x2_compare(&a->fallback, &b->fallback);
    return order ? order : (a->accent > b->accent) - (a->accent < b->accent);
}
struct forma_role_list forma_role_list_clone(struct forma_role_list x) {
    struct forma_role_list copy = COPY(x);
    return copy;
}
bool forma_role_list_equal(struct forma_role_list a, struct forma_role_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_role_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_role_list_compare(struct forma_role_list a, struct forma_role_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_role_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct vocab vocab_clone(const struct vocab *x) {
    struct vocab copy = *x;
    copy.roles = forma_role_list_clone(copy.roles);
    copy.named_lengths = slice_list_clone(copy.named_lengths);
    copy.sizes = slice_slice_pair_list_clone(copy.sizes);
    copy.bases = slice_list_clone(copy.bases);
    return copy;
}
bool vocab_equal(const struct vocab *a, const struct vocab *b) {
    return forma_role_list_equal(a->roles, b->roles) && slice_list_equal(a->named_lengths, b->named_lengths) && slice_slice_pair_list_equal(a->sizes, b->sizes) && slice_list_equal(a->bases, b->bases);
}
int vocab_compare(const struct vocab *a, const struct vocab *b) {
    int order = forma_role_list_compare(a->roles, b->roles);
    if (!order) order = slice_list_compare(a->named_lengths, b->named_lengths);
    if (!order) order = slice_slice_pair_list_compare(a->sizes, b->sizes);
    return order ? order : slice_list_compare(a->bases, b->bases);
}
struct forma_syntax_axis_list forma_syntax_axis_list_clone(struct forma_syntax_axis_list x) {
    struct forma_syntax_axis_list copy = COPY(x);
    EACH (item, copy) *item = forma_syntax_axis_clone(item);
    return copy;
}
bool forma_syntax_axis_list_equal(struct forma_syntax_axis_list a, struct forma_syntax_axis_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_syntax_axis_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_syntax_axis_list_compare(struct forma_syntax_axis_list a, struct forma_syntax_axis_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_syntax_axis_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dial_list dial_list_clone(struct dial_list x) {
    struct dial_list copy = COPY(x);
    EACH (item, copy) *item = dial_clone(item);
    return copy;
}
bool dial_list_equal(struct dial_list a, struct dial_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dial_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dial_list_compare(struct dial_list a, struct dial_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dial_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_token_list syntax_token_list_clone(struct syntax_token_list x) {
    struct syntax_token_list copy = COPY(x);
    EACH (item, copy) *item = syntax_token_clone(item);
    return copy;
}
bool syntax_token_list_equal(struct syntax_token_list a, struct syntax_token_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_token_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_token_list_compare(struct syntax_token_list a, struct syntax_token_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_token_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_at_slice_list syntax_at_slice_list_clone(struct syntax_at_slice_list x) {
    struct syntax_at_slice_list copy = COPY(x);
    return copy;
}
bool syntax_at_slice_list_equal(struct syntax_at_slice_list a, struct syntax_at_slice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_at_slice_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_at_slice_list_compare(struct syntax_at_slice_list a, struct syntax_at_slice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_at_slice_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_at_slice_list_option syntax_at_slice_list_option_clone(struct syntax_at_slice_list_option x) {
    struct syntax_at_slice_list_option copy = x;
    if (copy.some) copy.value = syntax_at_slice_list_clone(copy.value);
    return copy;
}
bool syntax_at_slice_list_option_equal(struct syntax_at_slice_list_option a, struct syntax_at_slice_list_option b) {
    return a.some == b.some && (!a.some || syntax_at_slice_list_equal(a.value, b.value));
}
int syntax_at_slice_list_option_compare(struct syntax_at_slice_list_option a, struct syntax_at_slice_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_at_slice_list_compare(a.value, b.value);
}
struct component_component_list component_component_list_clone(struct component_component_list x) {
    struct component_component_list copy = COPY(x);
    EACH (item, copy) *item = component_component_clone(item);
    return copy;
}
bool component_component_list_equal(struct component_component_list a, struct component_component_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_component_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_component_list_compare(struct component_component_list a, struct component_component_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_component_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct design design_clone(const struct design *x) {
    struct design copy = *x;
    copy.axes = forma_syntax_axis_list_clone(copy.axes);
    copy.dials = dial_list_clone(copy.dials);
    copy.tokens = syntax_token_list_clone(copy.tokens);
    copy.exports = syntax_at_slice_list_option_clone(copy.exports);
    copy.icons = syntax_token_list_clone(copy.icons);
    copy.components = component_component_list_clone(copy.components);
    copy.params = syntax_token_list_clone(copy.params);
    copy.comments = u32_slice_map_clone(copy.comments);
    return copy;
}
bool design_equal(const struct design *a, const struct design *b) {
    return slice_equal(a->name, b->name) && forma_syntax_axis_list_equal(a->axes, b->axes) && dial_list_equal(a->dials, b->dials) && syntax_token_list_equal(a->tokens, b->tokens) && syntax_at_slice_list_option_equal(a->exports, b->exports) && syntax_token_list_equal(a->icons, b->icons) && component_component_list_equal(a->components, b->components) && syntax_token_list_equal(a->params, b->params) && u32_slice_map_equal(a->comments, b->comments);
}
int design_compare(const struct design *a, const struct design *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = forma_syntax_axis_list_compare(a->axes, b->axes);
    if (!order) order = dial_list_compare(a->dials, b->dials);
    if (!order) order = syntax_token_list_compare(a->tokens, b->tokens);
    if (!order) order = syntax_at_slice_list_option_compare(a->exports, b->exports);
    if (!order) order = syntax_token_list_compare(a->icons, b->icons);
    if (!order) order = component_component_list_compare(a->components, b->components);
    if (!order) order = syntax_token_list_compare(a->params, b->params);
    return order ? order : u32_slice_map_compare(a->comments, b->comments);
}
struct forma_check_checked_list forma_check_checked_list_clone(struct forma_check_checked_list x) {
    struct forma_check_checked_list copy = COPY(x);
    EACH (item, copy) *item = forma_check_checked_clone(item);
    return copy;
}
bool forma_check_checked_list_equal(struct forma_check_checked_list a, struct forma_check_checked_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_check_checked_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_check_checked_list_compare(struct forma_check_checked_list a, struct forma_check_checked_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_check_checked_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct icon_icon_list icon_icon_list_clone(struct icon_icon_list x) {
    struct icon_icon_list copy = COPY(x);
    return copy;
}
bool icon_icon_list_equal(struct icon_icon_list a, struct icon_icon_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(icon_icon_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int icon_icon_list_compare(struct icon_icon_list a, struct icon_icon_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = icon_icon_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct folding folding_clone(const struct folding *x) {
    struct folding copy = *x;
    copy.design = design_clone(&copy.design);
    copy.tokens = forma_check_checked_list_clone(copy.tokens);
    copy.icons = icon_icon_list_clone(copy.icons);
    copy.warnings = forma_diagnostic_list_clone(copy.warnings);
    copy.fallbacks = slice_x2_option_list_clone(copy.fallbacks);
    copy.dials = slice_list_clone(copy.dials);
    return copy;
}
bool folding_equal(const struct folding *a, const struct folding *b) {
    return design_equal(&a->design, &b->design) && forma_check_checked_list_equal(a->tokens, b->tokens) && icon_icon_list_equal(a->icons, b->icons) && a->tuples == b->tuples && forma_diagnostic_list_equal(a->warnings, b->warnings) && slice_x2_option_list_equal(a->fallbacks, b->fallbacks) && slice_list_equal(a->dials, b->dials);
}
int folding_compare(const struct folding *a, const struct folding *b) {
    int order = design_compare(&a->design, &b->design);
    if (!order) order = forma_check_checked_list_compare(a->tokens, b->tokens);
    if (!order) order = icon_icon_list_compare(a->icons, b->icons);
    if (!order) order = (a->tuples > b->tuples) - (a->tuples < b->tuples);
    if (!order) order = forma_diagnostic_list_compare(a->warnings, b->warnings);
    if (!order) order = slice_x2_option_list_compare(a->fallbacks, b->fallbacks);
    return order ? order : slice_list_compare(a->dials, b->dials);
}
struct forma_shown forma_shown_clone(const struct forma_shown *x) {
    return *x;
}
bool forma_shown_equal(const struct forma_shown *a, const struct forma_shown *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FORMA_SHOWN_FIXED:
        return f64_x4_equal(&a->fixed, &b->fixed);
    case FORMA_SHOWN_DIAL:
        return fold_follow_equal(&a->dial, &b->dial);
    default:
        return true;
    }
}
int forma_shown_compare(const struct forma_shown *a, const struct forma_shown *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FORMA_SHOWN_FIXED: {
        return f64_x4_compare(&a->fixed, &b->fixed);
    }
    case FORMA_SHOWN_DIAL: {
        return fold_follow_compare(&a->dial, &b->dial);
    }
    default:
        return 0;
    }
}
struct over_range over_range_clone(const struct over_range *x) {
    return *x;
}
bool over_range_equal(const struct over_range *a, const struct over_range *b) {
    return a->dial == b->dial && a->value == b->value && a->below == b->below && a->count == b->count;
}
int over_range_compare(const struct over_range *a, const struct over_range *b) {
    int order = (a->dial > b->dial) - (a->dial < b->dial);
    if (!order) order = (a->value > b->value) - (a->value < b->value);
    if (!order) order = (a->below > b->below) - (a->below < b->below);
    return order ? order : (a->count > b->count) - (a->count < b->count);
}
struct over_range_option over_range_option_clone(struct over_range_option x) {
    return x;
}
bool over_range_option_equal(struct over_range_option a, struct over_range_option b) {
    return a.some == b.some && (!a.some || over_range_equal(&a.value, &b.value));
}
int over_range_option_compare(struct over_range_option a, struct over_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return over_range_compare(&a.value, &b.value);
}
struct lowest lowest_clone(const struct lowest *x) {
    return *x;
}
bool lowest_equal(const struct lowest *a, const struct lowest *b) {
    return a->ratio == b->ratio && a->tuple == b->tuple && a->side == b->side && a->residual == b->residual && over_range_option_equal(a->range, b->range);
}
int lowest_compare(const struct lowest *a, const struct lowest *b) {
    int order = (a->ratio > b->ratio) - (a->ratio < b->ratio);
    if (!order) order = (a->tuple > b->tuple) - (a->tuple < b->tuple);
    if (!order) order = (a->side > b->side) - (a->side < b->side);
    if (!order) order = (a->residual > b->residual) - (a->residual < b->residual);
    return order ? order : over_range_option_compare(a->range, b->range);
}
struct forma_measure_value forma_measure_value_clone(const struct forma_measure_value *x) {
    struct forma_measure_value copy = *x;
    switch (copy.kind) {
    case FORMA_MEASURE_VALUE_LENGTH:
        copy.length = measure_length_clone(&copy.length);
        break;
    case FORMA_MEASURE_VALUE_SHADOW:
        copy.shadow = shadows_clone(&copy.shadow);
        break;
    case FORMA_MEASURE_VALUE_TYPE:
        copy.type = typeface_type_clone(&copy.type);
        break;
    default:
        break;
    }
    return copy;
}
bool forma_measure_value_equal(const struct forma_measure_value *a, const struct forma_measure_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FORMA_MEASURE_VALUE_INHERITED:
        return a->inherited == b->inherited;
    case FORMA_MEASURE_VALUE_COLOR:
        return fold_folded_equal(&a->color, &b->color);
    case FORMA_MEASURE_VALUE_LENGTH:
        return measure_length_equal(&a->length, &b->length);
    case FORMA_MEASURE_VALUE_NUMBER:
        return a->number == b->number;
    case FORMA_MEASURE_VALUE_SHADOW:
        return shadows_equal(&a->shadow, &b->shadow);
    case FORMA_MEASURE_VALUE_DURATION:
        return a->duration == b->duration;
    case FORMA_MEASURE_VALUE_EASING:
        return slice_equal(a->easing, b->easing);
    case FORMA_MEASURE_VALUE_TYPE:
        return typeface_type_equal(&a->type, &b->type);
    case FORMA_MEASURE_VALUE_FAMILY:
        return slice_equal(a->family, b->family);
    default:
        return true;
    }
}
int forma_measure_value_compare(const struct forma_measure_value *a, const struct forma_measure_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FORMA_MEASURE_VALUE_INHERITED: {
        return (a->inherited > b->inherited) - (a->inherited < b->inherited);
    }
    case FORMA_MEASURE_VALUE_COLOR: {
        return fold_folded_compare(&a->color, &b->color);
    }
    case FORMA_MEASURE_VALUE_LENGTH: {
        return measure_length_compare(&a->length, &b->length);
    }
    case FORMA_MEASURE_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case FORMA_MEASURE_VALUE_SHADOW: {
        return shadows_compare(&a->shadow, &b->shadow);
    }
    case FORMA_MEASURE_VALUE_DURATION: {
        return (a->duration > b->duration) - (a->duration < b->duration);
    }
    case FORMA_MEASURE_VALUE_EASING: {
        return slice_compare(a->easing, b->easing);
    }
    case FORMA_MEASURE_VALUE_TYPE: {
        return typeface_type_compare(&a->type, &b->type);
    }
    case FORMA_MEASURE_VALUE_FAMILY: {
        return slice_compare(a->family, b->family);
    }
    default:
        return 0;
    }
}
struct measure_quantity measure_quantity_clone(const struct measure_quantity *x) {
    struct measure_quantity copy = *x;
    switch (copy.kind) {
    case MEASURE_QUANTITY_BASE:
        copy.base = residual_clone(&copy.base);
        break;
    default:
        break;
    }
    return copy;
}
bool measure_quantity_equal(const struct measure_quantity *a, const struct measure_quantity *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MEASURE_QUANTITY_PX:
        return a->px == b->px;
    case MEASURE_QUANTITY_NUMBER:
        return a->number == b->number;
    case MEASURE_QUANTITY_BASE:
        return residual_equal(&a->base, &b->base);
    default:
        return true;
    }
}
int measure_quantity_compare(const struct measure_quantity *a, const struct measure_quantity *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MEASURE_QUANTITY_PX: {
        return (a->px > b->px) - (a->px < b->px);
    }
    case MEASURE_QUANTITY_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case MEASURE_QUANTITY_BASE: {
        return residual_compare(&a->base, &b->base);
    }
    default:
        return 0;
    }
}
struct forma_params_param forma_params_param_clone(const struct forma_params_param *x) {
    return *x;
}
bool forma_params_param_equal(const struct forma_params_param *a, const struct forma_params_param *b) {
    return slice_equal(a->token, b->token) && slice_equal(a->full, b->full) && slice_equal(a->kind, b->kind) && slice_equal(a->default_, b->default_) && a->from_design == b->from_design;
}
int forma_params_param_compare(const struct forma_params_param *a, const struct forma_params_param *b) {
    int order = slice_compare(a->token, b->token);
    if (!order) order = slice_compare(a->full, b->full);
    if (!order) order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_compare(a->default_, b->default_);
    return order ? order : (a->from_design > b->from_design) - (a->from_design < b->from_design);
}
struct forma_params_param_list forma_params_param_list_clone(struct forma_params_param_list x) {
    struct forma_params_param_list copy = COPY(x);
    return copy;
}
bool forma_params_param_list_equal(struct forma_params_param_list a, struct forma_params_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(forma_params_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int forma_params_param_list_compare(struct forma_params_param_list a, struct forma_params_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = forma_params_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct forma_params_params forma_params_params_clone(const struct forma_params_params *x) {
    struct forma_params_params copy = *x;
    copy.list = forma_params_param_list_clone(copy.list);
    copy.components = slice_list_clone(copy.components);
    copy.joined = syntax_token_list_clone(copy.joined);
    copy.joined_icons = syntax_token_list_clone(copy.joined_icons);
    return copy;
}
bool forma_params_params_equal(const struct forma_params_params *a, const struct forma_params_params *b) {
    return forma_params_param_list_equal(a->list, b->list) && slice_list_equal(a->components, b->components) && syntax_token_list_equal(a->joined, b->joined) && syntax_token_list_equal(a->joined_icons, b->joined_icons);
}
int forma_params_params_compare(const struct forma_params_params *a, const struct forma_params_params *b) {
    int order = forma_params_param_list_compare(a->list, b->list);
    if (!order) order = slice_list_compare(a->components, b->components);
    if (!order) order = syntax_token_list_compare(a->joined, b->joined);
    return order ? order : syntax_token_list_compare(a->joined_icons, b->joined_icons);
}
struct params_index params_index_clone(const struct params_index *x) {
    struct params_index copy = *x;
    copy.full = slice_size_map_clone(copy.full);
    copy.short_ = slice_size_map_clone(copy.short_);
    copy.sharing = slice_size_map_clone(copy.sharing);
    return copy;
}
bool params_index_equal(const struct params_index *a, const struct params_index *b) {
    return slice_size_map_equal(a->full, b->full) && slice_size_map_equal(a->short_, b->short_) && slice_size_map_equal(a->sharing, b->sharing);
}
int params_index_compare(const struct params_index *a, const struct params_index *b) {
    int order = slice_size_map_compare(a->full, b->full);
    if (!order) order = slice_size_map_compare(a->short_, b->short_);
    return order ? order : slice_size_map_compare(a->sharing, b->sharing);
}
struct residual_list residual_list_clone(struct residual_list x) {
    struct residual_list copy = COPY(x);
    EACH (item, copy) *item = residual_clone(item);
    return copy;
}
bool residual_list_equal(struct residual_list a, struct residual_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(residual_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int residual_list_compare(struct residual_list a, struct residual_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = residual_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct atom atom_clone(const struct atom *x) {
    struct atom copy = *x;
    switch (copy.kind) {
    case ATOM_MIN:
        copy.min = residual_list_clone(copy.min);
        break;
    case ATOM_MAX:
        copy.max = residual_list_clone(copy.max);
        break;
    case ATOM_CLAMP:
        copy.clamp = copy.clamp ? BOX(residual_x3_clone(copy.clamp)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool atom_equal(const struct atom *a, const struct atom *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ATOM_BASE:
        return slice_equal(a->base, b->base);
    case ATOM_MIN:
        return residual_list_equal(a->min, b->min);
    case ATOM_MAX:
        return residual_list_equal(a->max, b->max);
    case ATOM_CLAMP:
        return (a->clamp == b->clamp || (a->clamp && b->clamp && residual_x3_equal(a->clamp, b->clamp)));
    default:
        return true;
    }
}
int atom_compare(const struct atom *a, const struct atom *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ATOM_BASE: {
        return slice_compare(a->base, b->base);
    }
    case ATOM_MIN: {
        return residual_list_compare(a->min, b->min);
    }
    case ATOM_MAX: {
        return residual_list_compare(a->max, b->max);
    }
    case ATOM_CLAMP: {
        return (!a->clamp || !b->clamp ? !!a->clamp - !!b->clamp : residual_x3_compare(a->clamp, b->clamp));
    }
    default:
        return 0;
    }
}
struct retention retention_clone(const struct retention *x) {
    struct retention copy = *x;
    copy.words = slice_set_clone(copy.words);
    copy.native_params = slice_set_clone(copy.native_params);
    copy.folded = slice_set_clone(copy.folded);
    return copy;
}
bool retention_equal(const struct retention *a, const struct retention *b) {
    return a->bindable == b->bindable && a->computed == b->computed && a->computed_measure == b->computed_measure && slice_set_equal(a->words, b->words) && slice_set_equal(a->native_params, b->native_params) && slice_set_equal(a->folded, b->folded);
}
int retention_compare(const struct retention *a, const struct retention *b) {
    int order = (a->bindable > b->bindable) - (a->bindable < b->bindable);
    if (!order) order = (a->computed > b->computed) - (a->computed < b->computed);
    if (!order) order = (a->computed_measure > b->computed_measure) - (a->computed_measure < b->computed_measure);
    if (!order) order = slice_set_compare(a->words, b->words);
    if (!order) order = slice_set_compare(a->native_params, b->native_params);
    return order ? order : slice_set_compare(a->folded, b->folded);
}
struct shadow_length_list shadow_length_list_clone(struct shadow_length_list x) {
    struct shadow_length_list copy = COPY(x);
    EACH (item, copy) *item = shadow_length_clone(item);
    return copy;
}
bool shadow_length_list_equal(struct shadow_length_list a, struct shadow_length_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shadow_length_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shadow_length_list_compare(struct shadow_length_list a, struct shadow_length_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shadow_length_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fold_folded_option fold_folded_option_clone(struct fold_folded_option x) {
    return x;
}
bool fold_folded_option_equal(struct fold_folded_option a, struct fold_folded_option b) {
    return a.some == b.some && (!a.some || fold_folded_equal(&a.value, &b.value));
}
int fold_folded_option_compare(struct fold_folded_option a, struct fold_folded_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fold_folded_compare(&a.value, &b.value);
}
struct shadow_shadow shadow_shadow_clone(const struct shadow_shadow *x) {
    struct shadow_shadow copy = *x;
    copy.lengths = shadow_length_list_clone(copy.lengths);
    return copy;
}
bool shadow_shadow_equal(const struct shadow_shadow *a, const struct shadow_shadow *b) {
    return a->inset == b->inset && shadow_length_list_equal(a->lengths, b->lengths) && fold_folded_option_equal(a->color, b->color);
}
int shadow_shadow_compare(const struct shadow_shadow *a, const struct shadow_shadow *b) {
    int order = (a->inset > b->inset) - (a->inset < b->inset);
    if (!order) order = shadow_length_list_compare(a->lengths, b->lengths);
    return order ? order : fold_folded_option_compare(a->color, b->color);
}
struct shadow_length shadow_length_clone(const struct shadow_length *x) {
    struct shadow_length copy = *x;
    switch (copy.kind) {
    case SHADOW_LENGTH_BASE:
        copy.base = residual_clone(&copy.base);
        break;
    default:
        break;
    }
    return copy;
}
bool shadow_length_equal(const struct shadow_length *a, const struct shadow_length *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHADOW_LENGTH_PX:
        return a->px == b->px;
    case SHADOW_LENGTH_BASE:
        return residual_equal(&a->base, &b->base);
    default:
        return true;
    }
}
int shadow_length_compare(const struct shadow_length *a, const struct shadow_length *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHADOW_LENGTH_PX: {
        return (a->px > b->px) - (a->px < b->px);
    }
    case SHADOW_LENGTH_BASE: {
        return residual_compare(&a->base, &b->base);
    }
    default:
        return 0;
    }
}
struct syntax_at_unit syntax_at_unit_clone(const struct syntax_at_unit *x) {
    return *x;
}
bool syntax_at_unit_equal(const struct syntax_at_unit *a, const struct syntax_at_unit *b) {
    return a->line == b->line && a->col == b->col;
}
int syntax_at_unit_compare(const struct syntax_at_unit *a, const struct syntax_at_unit *b) {
    int order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct forma_syntax_axis forma_syntax_axis_clone(const struct forma_syntax_axis *x) {
    struct forma_syntax_axis copy = *x;
    copy.values = slice_list_clone(copy.values);
    return copy;
}
bool forma_syntax_axis_equal(const struct forma_syntax_axis *a, const struct forma_syntax_axis *b) {
    return syntax_at_slice_equal(&a->name, &b->name) && slice_list_equal(a->values, b->values) && a->under_dark == b->under_dark;
}
int forma_syntax_axis_compare(const struct forma_syntax_axis *a, const struct forma_syntax_axis *b) {
    int order = syntax_at_slice_compare(&a->name, &b->name);
    if (!order) order = slice_list_compare(a->values, b->values);
    return order ? order : (a->under_dark > b->under_dark) - (a->under_dark < b->under_dark);
}
struct dial dial_clone(const struct dial *x) {
    struct dial copy = *x;
    copy.meta = slice_slice_pair_list_clone(copy.meta);
    return copy;
}
bool dial_equal(const struct dial *a, const struct dial *b) {
    return syntax_at_slice_equal(&a->name, &b->name) && a->kind == b->kind && syntax_at_slice_equal(&a->value, &b->value) && slice_slice_pair_option_equal(a->range, b->range) && slice_slice_pair_list_equal(a->meta, b->meta) && a->runtime == b->runtime && a->persist == b->persist;
}
int dial_compare(const struct dial *a, const struct dial *b) {
    int order = syntax_at_slice_compare(&a->name, &b->name);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = syntax_at_slice_compare(&a->value, &b->value);
    if (!order) order = slice_slice_pair_option_compare(a->range, b->range);
    if (!order) order = slice_slice_pair_list_compare(a->meta, b->meta);
    if (!order) order = (a->runtime > b->runtime) - (a->runtime < b->runtime);
    return order ? order : (a->persist > b->persist) - (a->persist < b->persist);
}
struct when_list when_list_clone(struct when_list x) {
    struct when_list copy = COPY(x);
    EACH (item, copy) *item = when_clone(item);
    return copy;
}
bool when_list_equal(struct when_list a, struct when_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(when_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int when_list_compare(struct when_list a, struct when_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = when_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_token syntax_token_clone(const struct syntax_token *x) {
    struct syntax_token copy = *x;
    copy.whens = when_list_clone(copy.whens);
    copy.meta = slice_slice_pair_list_clone(copy.meta);
    return copy;
}
bool syntax_token_equal(const struct syntax_token *a, const struct syntax_token *b) {
    return syntax_at_slice_equal(&a->name, &b->name) && slice_option_equal(a->kind, b->kind) && syntax_at_slice_equal(&a->value, &b->value) && when_list_equal(a->whens, b->whens) && slice_slice_pair_list_equal(a->meta, b->meta);
}
int syntax_token_compare(const struct syntax_token *a, const struct syntax_token *b) {
    int order = syntax_at_slice_compare(&a->name, &b->name);
    if (!order) order = slice_option_compare(a->kind, b->kind);
    if (!order) order = syntax_at_slice_compare(&a->value, &b->value);
    if (!order) order = when_list_compare(a->whens, b->whens);
    return order ? order : slice_slice_pair_list_compare(a->meta, b->meta);
}
struct when when_clone(const struct when *x) {
    struct when copy = *x;
    copy.conds = slice_slice_pair_list_clone(copy.conds);
    return copy;
}
bool when_equal(const struct when *a, const struct when *b) {
    return slice_slice_pair_list_equal(a->conds, b->conds) && syntax_at_slice_equal(&a->value, &b->value) && a->line == b->line && a->col == b->col;
}
int when_compare(const struct when *a, const struct when *b) {
    int order = slice_slice_pair_list_compare(a->conds, b->conds);
    if (!order) order = syntax_at_slice_compare(&a->value, &b->value);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct tokens_color tokens_color_clone(struct tokens_color x) {
    return x;
}
bool tokens_color_equal(struct tokens_color a, struct tokens_color b) {
    (void)a;
    (void)b;
    return true;
}
int tokens_color_compare(struct tokens_color a, struct tokens_color b) {
    (void)a;
    (void)b;
    return 0;
}
struct tokens_length tokens_length_clone(struct tokens_length x) {
    return x;
}
bool tokens_length_equal(struct tokens_length a, struct tokens_length b) {
    (void)a;
    (void)b;
    return true;
}
int tokens_length_compare(struct tokens_length a, struct tokens_length b) {
    (void)a;
    (void)b;
    return 0;
}
struct number number_clone(struct number x) {
    return x;
}
bool number_equal(struct number a, struct number b) {
    (void)a;
    (void)b;
    return true;
}
int number_compare(struct number a, struct number b) {
    (void)a;
    (void)b;
    return 0;
}
struct tokens_type tokens_type_clone(struct tokens_type x) {
    return x;
}
bool tokens_type_equal(struct tokens_type a, struct tokens_type b) {
    (void)a;
    (void)b;
    return true;
}
int tokens_type_compare(struct tokens_type a, struct tokens_type b) {
    (void)a;
    (void)b;
    return 0;
}
struct deeper_option deeper_option_clone(struct deeper_option x) {
    return x;
}
bool deeper_option_equal(struct deeper_option a, struct deeper_option b) {
    return a.some == b.some && (!a.some || deeper_equal(&a.value, &b.value));
}
int deeper_option_compare(struct deeper_option a, struct deeper_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return deeper_compare(&a.value, &b.value);
}
struct forma_diagnostic_option forma_diagnostic_option_clone(struct forma_diagnostic_option x) {
    return x;
}
bool forma_diagnostic_option_equal(struct forma_diagnostic_option a, struct forma_diagnostic_option b) {
    return a.some == b.some && (!a.some || forma_diagnostic_equal(&a.value, &b.value));
}
int forma_diagnostic_option_compare(struct forma_diagnostic_option a, struct forma_diagnostic_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forma_diagnostic_compare(&a.value, &b.value);
}
struct dial_value_list dial_value_list_clone(struct dial_value_list x) {
    struct dial_value_list copy = COPY(x);
    return copy;
}
bool dial_value_list_equal(struct dial_value_list a, struct dial_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dial_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dial_value_list_compare(struct dial_value_list a, struct dial_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dial_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct forma_check_checked_list_size_dial_value_list_triple forma_check_checked_list_size_dial_value_list_triple_clone(const struct forma_check_checked_list_size_dial_value_list_triple *x) {
    struct forma_check_checked_list_size_dial_value_list_triple copy = *x;
    copy.first = forma_check_checked_list_clone(copy.first);
    copy.third = dial_value_list_clone(copy.third);
    return copy;
}
bool forma_check_checked_list_size_dial_value_list_triple_equal(const struct forma_check_checked_list_size_dial_value_list_triple *a, const struct forma_check_checked_list_size_dial_value_list_triple *b) {
    return forma_check_checked_list_equal(a->first, b->first) && a->second == b->second && dial_value_list_equal(a->third, b->third);
}
int forma_check_checked_list_size_dial_value_list_triple_compare(const struct forma_check_checked_list_size_dial_value_list_triple *a, const struct forma_check_checked_list_size_dial_value_list_triple *b) {
    int order = forma_check_checked_list_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : dial_value_list_compare(a->third, b->third);
}
struct atom_f64_pair atom_f64_pair_clone(const struct atom_f64_pair *x) {
    struct atom_f64_pair copy = *x;
    copy.first = atom_clone(&copy.first);
    return copy;
}
bool atom_f64_pair_equal(const struct atom_f64_pair *a, const struct atom_f64_pair *b) {
    return atom_equal(&a->first, &b->first) && a->second == b->second;
}
int atom_f64_pair_compare(const struct atom_f64_pair *a, const struct atom_f64_pair *b) {
    int order = atom_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct residual_x3 residual_x3_clone(const struct residual_x3 *x) {
    struct residual_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = residual_clone(&copy.at[i]);
    return copy;
}
bool residual_x3_equal(const struct residual_x3 *a, const struct residual_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(residual_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int residual_x3_compare(const struct residual_x3 *a, const struct residual_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = residual_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct forma_diagnostic_list_measure_kind_list_pair forma_diagnostic_list_measure_kind_list_pair_clone(const struct forma_diagnostic_list_measure_kind_list_pair *x) {
    struct forma_diagnostic_list_measure_kind_list_pair copy = *x;
    copy.first = forma_diagnostic_list_clone(copy.first);
    copy.second = measure_kind_list_clone(copy.second);
    return copy;
}
bool forma_diagnostic_list_measure_kind_list_pair_equal(const struct forma_diagnostic_list_measure_kind_list_pair *a, const struct forma_diagnostic_list_measure_kind_list_pair *b) {
    return forma_diagnostic_list_equal(a->first, b->first) && measure_kind_list_equal(a->second, b->second);
}
int forma_diagnostic_list_measure_kind_list_pair_compare(const struct forma_diagnostic_list_measure_kind_list_pair *a, const struct forma_diagnostic_list_measure_kind_list_pair *b) {
    int order = forma_diagnostic_list_compare(a->first, b->first);
    return order ? order : measure_kind_list_compare(a->second, b->second);
}
struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list_clone(struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list x) {
    struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list copy = COPY(x);
    EACH (item, copy) *item = design_vocab_bool_folding_forma_diagnostic_list_result_tuple_clone(item);
    return copy;
}
bool design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list_equal(struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list a, struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(design_vocab_bool_folding_forma_diagnostic_list_result_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list_compare(struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list a, struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = design_vocab_bool_folding_forma_diagnostic_list_result_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct folding_forma_diagnostic_list_result folding_forma_diagnostic_list_result_clone(const struct folding_forma_diagnostic_list_result *x) {
    struct folding_forma_diagnostic_list_result copy = *x;
    if (copy.ok) copy.value = folding_clone(&copy.value);
    if (!copy.ok) copy.error = forma_diagnostic_list_clone(copy.error);
    return copy;
}
bool folding_forma_diagnostic_list_result_equal(const struct folding_forma_diagnostic_list_result *a, const struct folding_forma_diagnostic_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? folding_equal(&a->value, &b->value) : forma_diagnostic_list_equal(a->error, b->error);
}
int folding_forma_diagnostic_list_result_compare(const struct folding_forma_diagnostic_list_result *a, const struct folding_forma_diagnostic_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? folding_compare(&a->value, &b->value) : forma_diagnostic_list_compare(a->error, b->error);
}
struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple design_vocab_bool_folding_forma_diagnostic_list_result_tuple_clone(const struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple *x) {
    struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple copy = *x;
    copy.first = design_clone(&copy.first);
    copy.second = vocab_clone(&copy.second);
    copy.fourth = folding_forma_diagnostic_list_result_clone(&copy.fourth);
    return copy;
}
bool design_vocab_bool_folding_forma_diagnostic_list_result_tuple_equal(const struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple *a, const struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple *b) {
    return design_equal(&a->first, &b->first) && vocab_equal(&a->second, &b->second) && a->third == b->third && folding_forma_diagnostic_list_result_equal(&a->fourth, &b->fourth);
}
int design_vocab_bool_folding_forma_diagnostic_list_result_tuple_compare(const struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple *a, const struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple *b) {
    int order = design_compare(&a->first, &b->first);
    if (!order) order = vocab_compare(&a->second, &b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : folding_forma_diagnostic_list_result_compare(&a->fourth, &b->fourth);
}
struct fold_runtime_dial_option fold_runtime_dial_option_clone(struct fold_runtime_dial_option x) {
    return x;
}
bool fold_runtime_dial_option_equal(struct fold_runtime_dial_option a, struct fold_runtime_dial_option b) {
    return a.some == b.some && (!a.some || fold_runtime_dial_equal(a.value, b.value));
}
int fold_runtime_dial_option_compare(struct fold_runtime_dial_option a, struct fold_runtime_dial_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fold_runtime_dial_compare(a.value, b.value);
}
struct item_list item_list_clone(struct item_list x) {
    struct item_list copy = COPY(x);
    EACH (item, copy) *item = item_clone(item);
    return copy;
}
bool item_list_equal(struct item_list a, struct item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int item_list_compare(struct item_list a, struct item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct item_list_option item_list_option_clone(struct item_list_option x) {
    struct item_list_option copy = x;
    if (copy.some) copy.value = item_list_clone(copy.value);
    return copy;
}
bool item_list_option_equal(struct item_list_option a, struct item_list_option b) {
    return a.some == b.some && (!a.some || item_list_equal(a.value, b.value));
}
int item_list_option_compare(struct item_list_option a, struct item_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return item_list_compare(a.value, b.value);
}
struct color_fn_slot_x3 color_fn_slot_x3_clone(const struct color_fn_slot_x3 *x) {
    return *x;
}
bool color_fn_slot_x3_equal(const struct color_fn_slot_x3 *a, const struct color_fn_slot_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(color_fn_slot_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int color_fn_slot_x3_compare(const struct color_fn_slot_x3 *a, const struct color_fn_slot_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = color_fn_slot_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct mix_space_slice_x3_color_fn_slot_x3_triple mix_space_slice_x3_color_fn_slot_x3_triple_clone(const struct mix_space_slice_x3_color_fn_slot_x3_triple *x) {
    return *x;
}
bool mix_space_slice_x3_color_fn_slot_x3_triple_equal(const struct mix_space_slice_x3_color_fn_slot_x3_triple *a, const struct mix_space_slice_x3_color_fn_slot_x3_triple *b) {
    return a->first == b->first && slice_x3_equal(&a->second, &b->second) && color_fn_slot_x3_equal(&a->third, &b->third);
}
int mix_space_slice_x3_color_fn_slot_x3_triple_compare(const struct mix_space_slice_x3_color_fn_slot_x3_triple *a, const struct mix_space_slice_x3_color_fn_slot_x3_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_x3_compare(&a->second, &b->second);
    return order ? order : color_fn_slot_x3_compare(&a->third, &b->third);
}
struct mix_space_slice_x3_color_fn_slot_x3_triple_option mix_space_slice_x3_color_fn_slot_x3_triple_option_clone(struct mix_space_slice_x3_color_fn_slot_x3_triple_option x) {
    return x;
}
bool mix_space_slice_x3_color_fn_slot_x3_triple_option_equal(struct mix_space_slice_x3_color_fn_slot_x3_triple_option a, struct mix_space_slice_x3_color_fn_slot_x3_triple_option b) {
    return a.some == b.some && (!a.some || mix_space_slice_x3_color_fn_slot_x3_triple_equal(&a.value, &b.value));
}
int mix_space_slice_x3_color_fn_slot_x3_triple_option_compare(struct mix_space_slice_x3_color_fn_slot_x3_triple_option a, struct mix_space_slice_x3_color_fn_slot_x3_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return mix_space_slice_x3_color_fn_slot_x3_triple_compare(&a.value, &b.value);
}
struct item_list_item_ref_pair item_list_item_ref_pair_clone(const struct item_list_item_ref_pair *x) {
    struct item_list_item_ref_pair copy = *x;
    copy.first = item_list_clone(copy.first);
    return copy;
}
bool item_list_item_ref_pair_equal(const struct item_list_item_ref_pair *a, const struct item_list_item_ref_pair *b) {
    return item_list_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && item_equal(a->second, b->second)));
}
int item_list_item_ref_pair_compare(const struct item_list_item_ref_pair *a, const struct item_list_item_ref_pair *b) {
    int order = item_list_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : item_compare(a->second, b->second));
}
struct component_component_option component_component_option_clone(struct component_component_option x) {
    struct component_component_option copy = x;
    if (copy.some) copy.value = component_component_clone(&copy.value);
    return copy;
}
bool component_component_option_equal(struct component_component_option a, struct component_component_option b) {
    return a.some == b.some && (!a.some || component_component_equal(&a.value, &b.value));
}
int component_component_option_compare(struct component_component_option a, struct component_component_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return component_component_compare(&a.value, &b.value);
}
struct lex_line_list lex_line_list_clone(struct lex_line_list x) {
    struct lex_line_list copy = COPY(x);
    return copy;
}
bool lex_line_list_equal(struct lex_line_list a, struct lex_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lex_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lex_line_list_compare(struct lex_line_list a, struct lex_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lex_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fold_folded_ref_list fold_folded_ref_list_clone(struct fold_folded_ref_list x) {
    struct fold_folded_ref_list copy = COPY(x);
    return copy;
}
bool fold_folded_ref_list_equal(struct fold_folded_ref_list a, struct fold_folded_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && fold_folded_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int fold_folded_ref_list_compare(struct fold_folded_ref_list a, struct fold_folded_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : fold_folded_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct half_list half_list_clone(struct half_list x) {
    struct half_list copy = COPY(x);
    return copy;
}
bool half_list_equal(struct half_list a, struct half_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(half_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int half_list_compare(struct half_list a, struct half_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = half_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct icon_icon_list_forma_diagnostic_list_pair icon_icon_list_forma_diagnostic_list_pair_clone(const struct icon_icon_list_forma_diagnostic_list_pair *x) {
    struct icon_icon_list_forma_diagnostic_list_pair copy = *x;
    copy.first = icon_icon_list_clone(copy.first);
    copy.second = forma_diagnostic_list_clone(copy.second);
    return copy;
}
bool icon_icon_list_forma_diagnostic_list_pair_equal(const struct icon_icon_list_forma_diagnostic_list_pair *a, const struct icon_icon_list_forma_diagnostic_list_pair *b) {
    return icon_icon_list_equal(a->first, b->first) && forma_diagnostic_list_equal(a->second, b->second);
}
int icon_icon_list_forma_diagnostic_list_pair_compare(const struct icon_icon_list_forma_diagnostic_list_pair *a, const struct icon_icon_list_forma_diagnostic_list_pair *b) {
    int order = icon_icon_list_compare(a->first, b->first);
    return order ? order : forma_diagnostic_list_compare(a->second, b->second);
}
struct lex_line_list_forma_diagnostic_list_pair lex_line_list_forma_diagnostic_list_pair_clone(const struct lex_line_list_forma_diagnostic_list_pair *x) {
    struct lex_line_list_forma_diagnostic_list_pair copy = *x;
    copy.first = lex_line_list_clone(copy.first);
    copy.second = forma_diagnostic_list_clone(copy.second);
    return copy;
}
bool lex_line_list_forma_diagnostic_list_pair_equal(const struct lex_line_list_forma_diagnostic_list_pair *a, const struct lex_line_list_forma_diagnostic_list_pair *b) {
    return lex_line_list_equal(a->first, b->first) && forma_diagnostic_list_equal(a->second, b->second);
}
int lex_line_list_forma_diagnostic_list_pair_compare(const struct lex_line_list_forma_diagnostic_list_pair *a, const struct lex_line_list_forma_diagnostic_list_pair *b) {
    int order = lex_line_list_compare(a->first, b->first);
    return order ? order : forma_diagnostic_list_compare(a->second, b->second);
}
struct measure_kind_option measure_kind_option_clone(struct measure_kind_option x) {
    return x;
}
bool measure_kind_option_equal(struct measure_kind_option a, struct measure_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int measure_kind_option_compare(struct measure_kind_option a, struct measure_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct measure_quantity_list measure_quantity_list_clone(struct measure_quantity_list x) {
    struct measure_quantity_list copy = COPY(x);
    EACH (item, copy) *item = measure_quantity_clone(item);
    return copy;
}
bool measure_quantity_list_equal(struct measure_quantity_list a, struct measure_quantity_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(measure_quantity_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int measure_quantity_list_compare(struct measure_quantity_list a, struct measure_quantity_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = measure_quantity_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shadow_length_option shadow_length_option_clone(struct shadow_length_option x) {
    struct shadow_length_option copy = x;
    if (copy.some) copy.value = shadow_length_clone(&copy.value);
    return copy;
}
bool shadow_length_option_equal(struct shadow_length_option a, struct shadow_length_option b) {
    return a.some == b.some && (!a.some || shadow_length_equal(&a.value, &b.value));
}
int shadow_length_option_compare(struct shadow_length_option a, struct shadow_length_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shadow_length_compare(&a.value, &b.value);
}
struct forma_syntax_axis_option forma_syntax_axis_option_clone(struct forma_syntax_axis_option x) {
    struct forma_syntax_axis_option copy = x;
    if (copy.some) copy.value = forma_syntax_axis_clone(&copy.value);
    return copy;
}
bool forma_syntax_axis_option_equal(struct forma_syntax_axis_option a, struct forma_syntax_axis_option b) {
    return a.some == b.some && (!a.some || forma_syntax_axis_equal(&a.value, &b.value));
}
int forma_syntax_axis_option_compare(struct forma_syntax_axis_option a, struct forma_syntax_axis_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forma_syntax_axis_compare(&a.value, &b.value);
}
struct dial_option dial_option_clone(struct dial_option x) {
    struct dial_option copy = x;
    if (copy.some) copy.value = dial_clone(&copy.value);
    return copy;
}
bool dial_option_equal(struct dial_option a, struct dial_option b) {
    return a.some == b.some && (!a.some || dial_equal(&a.value, &b.value));
}
int dial_option_compare(struct dial_option a, struct dial_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dial_compare(&a.value, &b.value);
}
struct forma_component_param_option forma_component_param_option_clone(struct forma_component_param_option x) {
    struct forma_component_param_option copy = x;
    if (copy.some) copy.value = forma_component_param_clone(&copy.value);
    return copy;
}
bool forma_component_param_option_equal(struct forma_component_param_option a, struct forma_component_param_option b) {
    return a.some == b.some && (!a.some || forma_component_param_equal(&a.value, &b.value));
}
int forma_component_param_option_compare(struct forma_component_param_option a, struct forma_component_param_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forma_component_param_compare(&a.value, &b.value);
}
struct syntax_token_option syntax_token_option_clone(struct syntax_token_option x) {
    struct syntax_token_option copy = x;
    if (copy.some) copy.value = syntax_token_clone(&copy.value);
    return copy;
}
bool syntax_token_option_equal(struct syntax_token_option a, struct syntax_token_option b) {
    return a.some == b.some && (!a.some || syntax_token_equal(&a.value, &b.value));
}
int syntax_token_option_compare(struct syntax_token_option a, struct syntax_token_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_token_compare(&a.value, &b.value);
}
struct when_option when_option_clone(struct when_option x) {
    struct when_option copy = x;
    if (copy.some) copy.value = when_clone(&copy.value);
    return copy;
}
bool when_option_equal(struct when_option a, struct when_option b) {
    return a.some == b.some && (!a.some || when_equal(&a.value, &b.value));
}
int when_option_compare(struct when_option a, struct when_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return when_compare(&a.value, &b.value);
}
struct folding_option folding_option_clone(struct folding_option x) {
    struct folding_option copy = x;
    if (copy.some) copy.value = folding_clone(&copy.value);
    return copy;
}
bool folding_option_equal(struct folding_option a, struct folding_option b) {
    return a.some == b.some && (!a.some || folding_equal(&a.value, &b.value));
}
int folding_option_compare(struct folding_option a, struct folding_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return folding_compare(&a.value, &b.value);
}
struct f64_fold_error_result f64_fold_error_result_clone(const struct f64_fold_error_result *x) {
    return *x;
}
bool f64_fold_error_result_equal(const struct f64_fold_error_result *a, const struct f64_fold_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : fold_error_equal(&a->error, &b->error);
}
int f64_fold_error_result_compare(const struct f64_fold_error_result *a, const struct f64_fold_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : fold_error_compare(&a->error, &b->error);
}
struct f64_fold_error_result_option f64_fold_error_result_option_clone(struct f64_fold_error_result_option x) {
    return x;
}
bool f64_fold_error_result_option_equal(struct f64_fold_error_result_option a, struct f64_fold_error_result_option b) {
    return a.some == b.some && (!a.some || f64_fold_error_result_equal(&a.value, &b.value));
}
int f64_fold_error_result_option_compare(struct f64_fold_error_result_option a, struct f64_fold_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_fold_error_result_compare(&a.value, &b.value);
}
struct measure_length_fold_error_result measure_length_fold_error_result_clone(const struct measure_length_fold_error_result *x) {
    struct measure_length_fold_error_result copy = *x;
    if (copy.ok) copy.value = measure_length_clone(&copy.value);
    return copy;
}
bool measure_length_fold_error_result_equal(const struct measure_length_fold_error_result *a, const struct measure_length_fold_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? measure_length_equal(&a->value, &b->value) : fold_error_equal(&a->error, &b->error);
}
int measure_length_fold_error_result_compare(const struct measure_length_fold_error_result *a, const struct measure_length_fold_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? measure_length_compare(&a->value, &b->value) : fold_error_compare(&a->error, &b->error);
}
struct measure_length_fold_error_result_option measure_length_fold_error_result_option_clone(struct measure_length_fold_error_result_option x) {
    struct measure_length_fold_error_result_option copy = x;
    if (copy.some) copy.value = measure_length_fold_error_result_clone(&copy.value);
    return copy;
}
bool measure_length_fold_error_result_option_equal(struct measure_length_fold_error_result_option a, struct measure_length_fold_error_result_option b) {
    return a.some == b.some && (!a.some || measure_length_fold_error_result_equal(&a.value, &b.value));
}
int measure_length_fold_error_result_option_compare(struct measure_length_fold_error_result_option a, struct measure_length_fold_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return measure_length_fold_error_result_compare(&a.value, &b.value);
}
struct f64_over_range_option_pair f64_over_range_option_pair_clone(const struct f64_over_range_option_pair *x) {
    return *x;
}
bool f64_over_range_option_pair_equal(const struct f64_over_range_option_pair *a, const struct f64_over_range_option_pair *b) {
    return a->first == b->first && over_range_option_equal(a->second, b->second);
}
int f64_over_range_option_pair_compare(const struct f64_over_range_option_pair *a, const struct f64_over_range_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : over_range_option_compare(a->second, b->second);
}
struct f64_over_range_option_pair_option f64_over_range_option_pair_option_clone(struct f64_over_range_option_pair_option x) {
    return x;
}
bool f64_over_range_option_pair_option_equal(struct f64_over_range_option_pair_option a, struct f64_over_range_option_pair_option b) {
    return a.some == b.some && (!a.some || f64_over_range_option_pair_equal(&a.value, &b.value));
}
int f64_over_range_option_pair_option_compare(struct f64_over_range_option_pair_option a, struct f64_over_range_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_over_range_option_pair_compare(&a.value, &b.value);
}
struct size_dial_value_pair size_dial_value_pair_clone(const struct size_dial_value_pair *x) {
    return *x;
}
bool size_dial_value_pair_equal(const struct size_dial_value_pair *a, const struct size_dial_value_pair *b) {
    return a->first == b->first && dial_value_equal(&a->second, &b->second);
}
int size_dial_value_pair_compare(const struct size_dial_value_pair *a, const struct size_dial_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : dial_value_compare(&a->second, &b->second);
}
struct forma_measure_value_option forma_measure_value_option_clone(struct forma_measure_value_option x) {
    struct forma_measure_value_option copy = x;
    if (copy.some) copy.value = forma_measure_value_clone(&copy.value);
    return copy;
}
bool forma_measure_value_option_equal(struct forma_measure_value_option a, struct forma_measure_value_option b) {
    return a.some == b.some && (!a.some || forma_measure_value_equal(&a.value, &b.value));
}
int forma_measure_value_option_compare(struct forma_measure_value_option a, struct forma_measure_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forma_measure_value_compare(&a.value, &b.value);
}
struct forma_measure_value_option_option forma_measure_value_option_option_clone(struct forma_measure_value_option_option x) {
    struct forma_measure_value_option_option copy = x;
    if (copy.some) copy.value = forma_measure_value_option_clone(copy.value);
    return copy;
}
bool forma_measure_value_option_option_equal(struct forma_measure_value_option_option a, struct forma_measure_value_option_option b) {
    return a.some == b.some && (!a.some || forma_measure_value_option_equal(a.value, b.value));
}
int forma_measure_value_option_option_compare(struct forma_measure_value_option_option a, struct forma_measure_value_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forma_measure_value_option_compare(a.value, b.value);
}
struct item_ref_list item_ref_list_clone(struct item_ref_list x) {
    struct item_ref_list copy = COPY(x);
    return copy;
}
bool item_ref_list_equal(struct item_ref_list a, struct item_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && item_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int item_ref_list_compare(struct item_ref_list a, struct item_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : item_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct running_dial_option running_dial_option_clone(struct running_dial_option x) {
    return x;
}
bool running_dial_option_equal(struct running_dial_option a, struct running_dial_option b) {
    return a.some == b.some && (!a.some || running_dial_equal(a.value, b.value));
}
int running_dial_option_compare(struct running_dial_option a, struct running_dial_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return running_dial_compare(a.value, b.value);
}
struct size_forma_check_checked_pair_list size_forma_check_checked_pair_list_clone(struct size_forma_check_checked_pair_list x) {
    struct size_forma_check_checked_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_forma_check_checked_pair_clone(item);
    return copy;
}
bool size_forma_check_checked_pair_list_equal(struct size_forma_check_checked_pair_list a, struct size_forma_check_checked_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_forma_check_checked_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_forma_check_checked_pair_list_compare(struct size_forma_check_checked_pair_list a, struct size_forma_check_checked_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_forma_check_checked_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_forma_check_checked_pair size_forma_check_checked_pair_clone(const struct size_forma_check_checked_pair *x) {
    struct size_forma_check_checked_pair copy = *x;
    copy.second = forma_check_checked_clone(&copy.second);
    return copy;
}
bool size_forma_check_checked_pair_equal(const struct size_forma_check_checked_pair *a, const struct size_forma_check_checked_pair *b) {
    return a->first == b->first && forma_check_checked_equal(&a->second, &b->second);
}
int size_forma_check_checked_pair_compare(const struct size_forma_check_checked_pair *a, const struct size_forma_check_checked_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : forma_check_checked_compare(&a->second, &b->second);
}
struct forma_measure_value_fold_error_result forma_measure_value_fold_error_result_clone(const struct forma_measure_value_fold_error_result *x) {
    struct forma_measure_value_fold_error_result copy = *x;
    if (copy.ok) copy.value = forma_measure_value_clone(&copy.value);
    return copy;
}
bool forma_measure_value_fold_error_result_equal(const struct forma_measure_value_fold_error_result *a, const struct forma_measure_value_fold_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? forma_measure_value_equal(&a->value, &b->value) : fold_error_equal(&a->error, &b->error);
}
int forma_measure_value_fold_error_result_compare(const struct forma_measure_value_fold_error_result *a, const struct forma_measure_value_fold_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? forma_measure_value_compare(&a->value, &b->value) : fold_error_compare(&a->error, &b->error);
}
struct forma_measure_value_fold_error_result_option forma_measure_value_fold_error_result_option_clone(struct forma_measure_value_fold_error_result_option x) {
    struct forma_measure_value_fold_error_result_option copy = x;
    if (copy.some) copy.value = forma_measure_value_fold_error_result_clone(&copy.value);
    return copy;
}
bool forma_measure_value_fold_error_result_option_equal(struct forma_measure_value_fold_error_result_option a, struct forma_measure_value_fold_error_result_option b) {
    return a.some == b.some && (!a.some || forma_measure_value_fold_error_result_equal(&a.value, &b.value));
}
int forma_measure_value_fold_error_result_option_compare(struct forma_measure_value_fold_error_result_option a, struct forma_measure_value_fold_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forma_measure_value_fold_error_result_compare(&a.value, &b.value);
}
struct steps_option steps_option_clone(struct steps_option x) {
    return x;
}
bool steps_option_equal(struct steps_option a, struct steps_option b) {
    return a.some == b.some && (!a.some || steps_equal(a.value, b.value));
}
int steps_option_compare(struct steps_option a, struct steps_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return steps_compare(a.value, b.value);
}
struct residual_option residual_option_clone(struct residual_option x) {
    struct residual_option copy = x;
    if (copy.some) copy.value = residual_clone(&copy.value);
    return copy;
}
bool residual_option_equal(struct residual_option a, struct residual_option b) {
    return a.some == b.some && (!a.some || residual_equal(&a.value, &b.value));
}
int residual_option_compare(struct residual_option a, struct residual_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return residual_compare(&a.value, &b.value);
}
struct slice_measure_kind_option_pair_list slice_measure_kind_option_pair_list_clone(struct slice_measure_kind_option_pair_list x) {
    struct slice_measure_kind_option_pair_list copy = COPY(x);
    return copy;
}
bool slice_measure_kind_option_pair_list_equal(struct slice_measure_kind_option_pair_list a, struct slice_measure_kind_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_measure_kind_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_measure_kind_option_pair_list_compare(struct slice_measure_kind_option_pair_list a, struct slice_measure_kind_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_measure_kind_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_measure_kind_option_pair slice_measure_kind_option_pair_clone(struct slice_measure_kind_option_pair x) {
    return x;
}
bool slice_measure_kind_option_pair_equal(struct slice_measure_kind_option_pair a, struct slice_measure_kind_option_pair b) {
    return slice_equal(a.first, b.first) && measure_kind_option_equal(a.second, b.second);
}
int slice_measure_kind_option_pair_compare(struct slice_measure_kind_option_pair a, struct slice_measure_kind_option_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : measure_kind_option_compare(a.second, b.second);
}
struct slice_measure_kind_slice_list_triple_list slice_measure_kind_slice_list_triple_list_clone(struct slice_measure_kind_slice_list_triple_list x) {
    struct slice_measure_kind_slice_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_measure_kind_slice_list_triple_clone(item);
    return copy;
}
bool slice_measure_kind_slice_list_triple_list_equal(struct slice_measure_kind_slice_list_triple_list a, struct slice_measure_kind_slice_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_measure_kind_slice_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_measure_kind_slice_list_triple_list_compare(struct slice_measure_kind_slice_list_triple_list a, struct slice_measure_kind_slice_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_measure_kind_slice_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_measure_kind_slice_list_triple slice_measure_kind_slice_list_triple_clone(const struct slice_measure_kind_slice_list_triple *x) {
    struct slice_measure_kind_slice_list_triple copy = *x;
    copy.third = slice_list_clone(copy.third);
    return copy;
}
bool slice_measure_kind_slice_list_triple_equal(const struct slice_measure_kind_slice_list_triple *a, const struct slice_measure_kind_slice_list_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && slice_list_equal(a->third, b->third);
}
int slice_measure_kind_slice_list_triple_compare(const struct slice_measure_kind_slice_list_triple *a, const struct slice_measure_kind_slice_list_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : slice_list_compare(a->third, b->third);
}
struct retention_option retention_option_clone(struct retention_option x) {
    struct retention_option copy = x;
    if (copy.some) copy.value = retention_clone(&copy.value);
    return copy;
}
bool retention_option_equal(struct retention_option a, struct retention_option b) {
    return a.some == b.some && (!a.some || retention_equal(&a.value, &b.value));
}
int retention_option_compare(struct retention_option a, struct retention_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return retention_compare(&a.value, &b.value);
}
struct slice_measure_kind_pair_list slice_measure_kind_pair_list_clone(struct slice_measure_kind_pair_list x) {
    struct slice_measure_kind_pair_list copy = COPY(x);
    return copy;
}
bool slice_measure_kind_pair_list_equal(struct slice_measure_kind_pair_list a, struct slice_measure_kind_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_measure_kind_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_measure_kind_pair_list_compare(struct slice_measure_kind_pair_list a, struct slice_measure_kind_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_measure_kind_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_measure_kind_pair slice_measure_kind_pair_clone(struct slice_measure_kind_pair x) {
    return x;
}
bool slice_measure_kind_pair_equal(struct slice_measure_kind_pair a, struct slice_measure_kind_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_measure_kind_pair_compare(struct slice_measure_kind_pair a, struct slice_measure_kind_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct measure_kind_slice_list_pair measure_kind_slice_list_pair_clone(const struct measure_kind_slice_list_pair *x) {
    struct measure_kind_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool measure_kind_slice_list_pair_equal(const struct measure_kind_slice_list_pair *a, const struct measure_kind_slice_list_pair *b) {
    return a->first == b->first && slice_list_equal(a->second, b->second);
}
int measure_kind_slice_list_pair_compare(const struct measure_kind_slice_list_pair *a, const struct measure_kind_slice_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct measure_kind_slice_list_pair_option measure_kind_slice_list_pair_option_clone(struct measure_kind_slice_list_pair_option x) {
    struct measure_kind_slice_list_pair_option copy = x;
    if (copy.some) copy.value = measure_kind_slice_list_pair_clone(&copy.value);
    return copy;
}
bool measure_kind_slice_list_pair_option_equal(struct measure_kind_slice_list_pair_option a, struct measure_kind_slice_list_pair_option b) {
    return a.some == b.some && (!a.some || measure_kind_slice_list_pair_equal(&a.value, &b.value));
}
int measure_kind_slice_list_pair_option_compare(struct measure_kind_slice_list_pair_option a, struct measure_kind_slice_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return measure_kind_slice_list_pair_compare(&a.value, &b.value);
}
struct slice_forma_check_checked_ref_map slice_forma_check_checked_ref_map_clone(struct slice_forma_check_checked_ref_map x) {
    struct slice_forma_check_checked_ref_map copy = COPY(x);
    return copy;
}
bool slice_forma_check_checked_ref_map_equal(struct slice_forma_check_checked_ref_map a, struct slice_forma_check_checked_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && forma_check_checked_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_forma_check_checked_ref_map_compare(struct slice_forma_check_checked_ref_map a, struct slice_forma_check_checked_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : forma_check_checked_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct design_option design_option_clone(struct design_option x) {
    struct design_option copy = x;
    if (copy.some) copy.value = design_clone(&copy.value);
    return copy;
}
bool design_option_equal(struct design_option a, struct design_option b) {
    return a.some == b.some && (!a.some || design_equal(&a.value, &b.value));
}
int design_option_compare(struct design_option a, struct design_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return design_compare(&a.value, &b.value);
}
struct theme_scope_slice_measure_kind_pair_list_pair theme_scope_slice_measure_kind_pair_list_pair_clone(const struct theme_scope_slice_measure_kind_pair_list_pair *x) {
    struct theme_scope_slice_measure_kind_pair_list_pair copy = *x;
    copy.first = theme_scope_clone(&copy.first);
    copy.second = slice_measure_kind_pair_list_clone(copy.second);
    return copy;
}
bool theme_scope_slice_measure_kind_pair_list_pair_equal(const struct theme_scope_slice_measure_kind_pair_list_pair *a, const struct theme_scope_slice_measure_kind_pair_list_pair *b) {
    return theme_scope_equal(&a->first, &b->first) && slice_measure_kind_pair_list_equal(a->second, b->second);
}
int theme_scope_slice_measure_kind_pair_list_pair_compare(const struct theme_scope_slice_measure_kind_pair_list_pair *a, const struct theme_scope_slice_measure_kind_pair_list_pair *b) {
    int order = theme_scope_compare(&a->first, &b->first);
    return order ? order : slice_measure_kind_pair_list_compare(a->second, b->second);
}
struct slice_syntax_token_ref_map slice_syntax_token_ref_map_clone(struct slice_syntax_token_ref_map x) {
    struct slice_syntax_token_ref_map copy = COPY(x);
    return copy;
}
bool slice_syntax_token_ref_map_equal(struct slice_syntax_token_ref_map a, struct slice_syntax_token_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && syntax_token_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_syntax_token_ref_map_compare(struct slice_syntax_token_ref_map a, struct slice_syntax_token_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : syntax_token_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_forma_measure_value_list_map slice_forma_measure_value_list_map_clone(struct slice_forma_measure_value_list_map x) {
    struct slice_forma_measure_value_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = forma_measure_value_list_clone(item->value);
    }
    return copy;
}
bool slice_forma_measure_value_list_map_equal(struct slice_forma_measure_value_list_map a, struct slice_forma_measure_value_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && forma_measure_value_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_forma_measure_value_list_map_compare(struct slice_forma_measure_value_list_map a, struct slice_forma_measure_value_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = forma_measure_value_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
