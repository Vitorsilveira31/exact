// Copies, equality and order of the types of plan-analysis.h.
#include "plan-analysis.h"

struct build_authority build_authority_clone(struct build_authority x) {
    return x;
}
bool build_authority_equal(struct build_authority a, struct build_authority b) {
    return a.value == b.value;
}
int build_authority_compare(struct build_authority a, struct build_authority b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct device_device device_device_clone(const struct device_device *x) {
    struct device_device copy = *x;
    copy.ios = slice_list_clone(copy.ios);
    copy.ios_optional = slice_list_clone(copy.ios_optional);
    copy.macos_optional = slice_list_clone(copy.macos_optional);
    copy.ios_flags = slice_list_clone(copy.ios_flags);
    copy.android = slice_list_clone(copy.android);
    copy.android_writes = slice_list_clone(copy.android_writes);
    copy.macos = slice_list_clone(copy.macos);
    copy.macos_profile = slice_list_clone(copy.macos_profile);
    copy.policy = slice_list_clone(copy.policy);
    copy.ios_entitlements = slice_list_clone(copy.ios_entitlements);
    copy.ios_entitlement_values = slice_slice_list_pair_list_clone(copy.ios_entitlement_values);
    copy.ios_modes = slice_list_clone(copy.ios_modes);
    copy.ios_tasks = slice_list_clone(copy.ios_tasks);
    copy.android_services = slice_list_clone(copy.android_services);
    copy.android_features = slice_list_clone(copy.android_features);
    return copy;
}
bool device_device_equal(const struct device_device *a, const struct device_device *b) {
    return slice_equal(a->name, b->name) && slice_list_equal(a->ios, b->ios) && slice_list_equal(a->ios_optional, b->ios_optional) && slice_list_equal(a->macos_optional, b->macos_optional) && slice_list_equal(a->ios_flags, b->ios_flags) && slice_list_equal(a->android, b->android) && slice_list_equal(a->android_writes, b->android_writes) && slice_list_equal(a->macos, b->macos) && slice_option_equal(a->hardened, b->hardened) && slice_list_equal(a->macos_profile, b->macos_profile) && slice_option_equal(a->web, b->web) && slice_list_equal(a->policy, b->policy) && slice_list_equal(a->ios_entitlements, b->ios_entitlements) && slice_slice_list_pair_list_equal(a->ios_entitlement_values, b->ios_entitlement_values) && slice_option_equal(a->companion, b->companion) && a->tvos == b->tvos && a->keeps_no_answers == b->keeps_no_answers && slice_option_equal(a->narrows, b->narrows) && slice_option_equal(a->conflicts, b->conflicts) && a->purpose == b->purpose && slice_list_equal(a->ios_modes, b->ios_modes) && slice_list_equal(a->ios_tasks, b->ios_tasks) && slice_option_equal(a->needs, b->needs) && slice_list_equal(a->android_services, b->android_services) && slice_list_equal(a->android_features, b->android_features);
}
int device_device_compare(const struct device_device *a, const struct device_device *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_list_compare(a->ios, b->ios);
    if (!order) order = slice_list_compare(a->ios_optional, b->ios_optional);
    if (!order) order = slice_list_compare(a->macos_optional, b->macos_optional);
    if (!order) order = slice_list_compare(a->ios_flags, b->ios_flags);
    if (!order) order = slice_list_compare(a->android, b->android);
    if (!order) order = slice_list_compare(a->android_writes, b->android_writes);
    if (!order) order = slice_list_compare(a->macos, b->macos);
    if (!order) order = slice_option_compare(a->hardened, b->hardened);
    if (!order) order = slice_list_compare(a->macos_profile, b->macos_profile);
    if (!order) order = slice_option_compare(a->web, b->web);
    if (!order) order = slice_list_compare(a->policy, b->policy);
    if (!order) order = slice_list_compare(a->ios_entitlements, b->ios_entitlements);
    if (!order) order = slice_slice_list_pair_list_compare(a->ios_entitlement_values, b->ios_entitlement_values);
    if (!order) order = slice_option_compare(a->companion, b->companion);
    if (!order) order = (a->tvos > b->tvos) - (a->tvos < b->tvos);
    if (!order) order = (a->keeps_no_answers > b->keeps_no_answers) - (a->keeps_no_answers < b->keeps_no_answers);
    if (!order) order = slice_option_compare(a->narrows, b->narrows);
    if (!order) order = slice_option_compare(a->conflicts, b->conflicts);
    if (!order) order = (a->purpose > b->purpose) - (a->purpose < b->purpose);
    if (!order) order = slice_list_compare(a->ios_modes, b->ios_modes);
    if (!order) order = slice_list_compare(a->ios_tasks, b->ios_tasks);
    if (!order) order = slice_option_compare(a->needs, b->needs);
    if (!order) order = slice_list_compare(a->android_services, b->android_services);
    return order ? order : slice_list_compare(a->android_features, b->android_features);
}
struct viewport_fold viewport_fold_clone(struct viewport_fold x) {
    return x;
}
bool viewport_fold_equal(struct viewport_fold a, struct viewport_fold b) {
    return a.posture == b.posture && a.cols == b.cols && a.rows == b.rows;
}
int viewport_fold_compare(struct viewport_fold a, struct viewport_fold b) {
    int order = (a.posture > b.posture) - (a.posture < b.posture);
    if (!order) order = (a.cols > b.cols) - (a.cols < b.cols);
    return order ? order : (a.rows > b.rows) - (a.rows < b.rows);
}
struct preferences preferences_clone(const struct preferences *x) {
    return *x;
}
bool preferences_equal(const struct preferences *a, const struct preferences *b) {
    return bool_option_equal(a->screen_reader, b->screen_reader) && a->reduced_motion == b->reduced_motion && a->reduced_transparency == b->reduced_transparency && a->contrast == b->contrast && a->differentiate_without_color == b->differentiate_without_color && a->show_borders == b->show_borders && a->dark == b->dark && a->pointer == b->pointer && a->hover == b->hover && a->gamut == b->gamut && a->high_dynamic_range == b->high_dynamic_range && a->display_mode == b->display_mode && a->bold_text == b->bold_text && a->update == b->update;
}
int preferences_compare(const struct preferences *a, const struct preferences *b) {
    int order = bool_option_compare(a->screen_reader, b->screen_reader);
    if (!order) order = (a->reduced_motion > b->reduced_motion) - (a->reduced_motion < b->reduced_motion);
    if (!order) order = (a->reduced_transparency > b->reduced_transparency) - (a->reduced_transparency < b->reduced_transparency);
    if (!order) order = (a->contrast > b->contrast) - (a->contrast < b->contrast);
    if (!order) order = (a->differentiate_without_color > b->differentiate_without_color) - (a->differentiate_without_color < b->differentiate_without_color);
    if (!order) order = (a->show_borders > b->show_borders) - (a->show_borders < b->show_borders);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->pointer > b->pointer) - (a->pointer < b->pointer);
    if (!order) order = (a->hover > b->hover) - (a->hover < b->hover);
    if (!order) order = (a->gamut > b->gamut) - (a->gamut < b->gamut);
    if (!order) order = (a->high_dynamic_range > b->high_dynamic_range) - (a->high_dynamic_range < b->high_dynamic_range);
    if (!order) order = (a->display_mode > b->display_mode) - (a->display_mode < b->display_mode);
    if (!order) order = (a->bold_text > b->bold_text) - (a->bold_text < b->bold_text);
    return order ? order : (a->update > b->update) - (a->update < b->update);
}
struct opcode_viewport_reads_constant_pair_list opcode_viewport_reads_constant_pair_list_clone(struct opcode_viewport_reads_constant_pair_list x) {
    struct opcode_viewport_reads_constant_pair_list copy = COPY(x);
    return copy;
}
bool opcode_viewport_reads_constant_pair_list_equal(struct opcode_viewport_reads_constant_pair_list a, struct opcode_viewport_reads_constant_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(opcode_viewport_reads_constant_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int opcode_viewport_reads_constant_pair_list_compare(struct opcode_viewport_reads_constant_pair_list a, struct opcode_viewport_reads_constant_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = opcode_viewport_reads_constant_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct viewport_reads_read viewport_reads_read_clone(const struct viewport_reads_read *x) {
    struct viewport_reads_read copy = *x;
    switch (copy.kind) {
    case VIEWPORT_READS_READ_COMPARED:
        copy.compared = opcode_viewport_reads_constant_pair_list_clone(copy.compared);
        break;
    default:
        break;
    }
    return copy;
}
bool viewport_reads_read_equal(const struct viewport_reads_read *a, const struct viewport_reads_read *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case VIEWPORT_READS_READ_COMPARED:
        return opcode_viewport_reads_constant_pair_list_equal(a->compared, b->compared);
    default:
        return true;
    }
}
int viewport_reads_read_compare(const struct viewport_reads_read *a, const struct viewport_reads_read *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case VIEWPORT_READS_READ_COMPARED: {
        return opcode_viewport_reads_constant_pair_list_compare(a->compared, b->compared);
    }
    default:
        return 0;
    }
}
struct viewport_reads_constant viewport_reads_constant_clone(const struct viewport_reads_constant *x) {
    return *x;
}
bool viewport_reads_constant_equal(const struct viewport_reads_constant *a, const struct viewport_reads_constant *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case VIEWPORT_READS_CONSTANT_NUMBER:
        return a->number == b->number;
    case VIEWPORT_READS_CONSTANT_STR:
        return slice_equal(a->str, b->str);
    case VIEWPORT_READS_CONSTANT_BOOL:
        return a->bool_ == b->bool_;
    default:
        return true;
    }
}
int viewport_reads_constant_compare(const struct viewport_reads_constant *a, const struct viewport_reads_constant *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case VIEWPORT_READS_CONSTANT_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case VIEWPORT_READS_CONSTANT_STR: {
        return slice_compare(a->str, b->str);
    }
    case VIEWPORT_READS_CONSTANT_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    default:
        return 0;
    }
}
struct device_device_list device_device_list_clone(struct device_device_list x) {
    struct device_device_list copy = COPY(x);
    EACH (item, copy) *item = device_device_clone(item);
    return copy;
}
bool device_device_list_equal(struct device_device_list a, struct device_device_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(device_device_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int device_device_list_compare(struct device_device_list a, struct device_device_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = device_device_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct opcode_viewport_reads_constant_pair opcode_viewport_reads_constant_pair_clone(const struct opcode_viewport_reads_constant_pair *x) {
    return *x;
}
bool opcode_viewport_reads_constant_pair_equal(const struct opcode_viewport_reads_constant_pair *a, const struct opcode_viewport_reads_constant_pair *b) {
    return a->first == b->first && viewport_reads_constant_equal(&a->second, &b->second);
}
int opcode_viewport_reads_constant_pair_compare(const struct opcode_viewport_reads_constant_pair *a, const struct opcode_viewport_reads_constant_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : viewport_reads_constant_compare(&a->second, &b->second);
}
