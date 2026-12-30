// Copies, equality and order of the types of modules.h.
#include "modules.h"

struct android_component android_component_clone(const struct android_component *x) {
    struct android_component copy = *x;
    copy.attributes = slice_slice_map_clone(copy.attributes);
    copy.metadata = slice_slice_map_clone(copy.metadata);
    copy.properties = slice_slice_map_clone(copy.properties);
    copy.filters = slice_list_clone(copy.filters);
    return copy;
}
bool android_component_equal(const struct android_component *a, const struct android_component *b) {
    return slice_equal(a->element, b->element) && slice_equal(a->name, b->name) && slice_slice_map_equal(a->attributes, b->attributes) && slice_slice_map_equal(a->metadata, b->metadata) && slice_slice_map_equal(a->properties, b->properties) && slice_list_equal(a->filters, b->filters);
}
int android_component_compare(const struct android_component *a, const struct android_component *b) {
    int order = slice_compare(a->element, b->element);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = slice_slice_map_compare(a->attributes, b->attributes);
    if (!order) order = slice_slice_map_compare(a->metadata, b->metadata);
    if (!order) order = slice_slice_map_compare(a->properties, b->properties);
    return order ? order : slice_list_compare(a->filters, b->filters);
}
struct modules_enum_decl_ref_list modules_enum_decl_ref_list_clone(struct modules_enum_decl_ref_list x) {
    struct modules_enum_decl_ref_list copy = COPY(x);
    return copy;
}
bool modules_enum_decl_ref_list_equal(struct modules_enum_decl_ref_list a, struct modules_enum_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && modules_enum_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int modules_enum_decl_ref_list_compare(struct modules_enum_decl_ref_list a, struct modules_enum_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : modules_enum_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct modules_shape_decl_ref_list modules_shape_decl_ref_list_clone(struct modules_shape_decl_ref_list x) {
    struct modules_shape_decl_ref_list copy = COPY(x);
    return copy;
}
bool modules_shape_decl_ref_list_equal(struct modules_shape_decl_ref_list a, struct modules_shape_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && modules_shape_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int modules_shape_decl_ref_list_compare(struct modules_shape_decl_ref_list a, struct modules_shape_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : modules_shape_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reachable_types reachable_types_clone(const struct reachable_types *x) {
    struct reachable_types copy = *x;
    copy.ids = slice_set_clone(copy.ids);
    copy.enums = modules_enum_decl_ref_list_clone(copy.enums);
    copy.shapes = modules_shape_decl_ref_list_clone(copy.shapes);
    return copy;
}
bool reachable_types_equal(const struct reachable_types *a, const struct reachable_types *b) {
    return slice_set_equal(a->ids, b->ids) && modules_enum_decl_ref_list_equal(a->enums, b->enums) && modules_shape_decl_ref_list_equal(a->shapes, b->shapes);
}
int reachable_types_compare(const struct reachable_types *a, const struct reachable_types *b) {
    int order = slice_set_compare(a->ids, b->ids);
    if (!order) order = modules_enum_decl_ref_list_compare(a->enums, b->enums);
    return order ? order : modules_shape_decl_ref_list_compare(a->shapes, b->shapes);
}
struct decl_source decl_source_clone(const struct decl_source *x) {
    return *x;
}
bool decl_source_equal(const struct decl_source *a, const struct decl_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DECL_SOURCE_ID:
        return slice_equal(a->id, b->id);
    case DECL_SOURCE_ENUM:
        return slice_equal(a->enum_, b->enum_);
    case DECL_SOURCE_SHAPE:
        return slice_equal(a->shape, b->shape);
    case DECL_SOURCE_OP_ARGS:
        return slice_equal(a->op_args.first, b->op_args.first) && slice_equal(a->op_args.second, b->op_args.second);
    case DECL_SOURCE_OP_CALLBACK:
        return slice_equal(a->op_callback.first, b->op_callback.first) && slice_equal(a->op_callback.second, b->op_callback.second) && slice_equal(a->op_callback.third, b->op_callback.third);
    case DECL_SOURCE_STREAM_ARGS:
        return slice_equal(a->stream_args.first, b->stream_args.first) && slice_equal(a->stream_args.second, b->stream_args.second);
    case DECL_SOURCE_SLICE_INTERFACE:
        return slice_equal(a->slice_interface, b->slice_interface);
    case DECL_SOURCE_SLICE_TRAIT:
        return slice_equal(a->slice_trait, b->slice_trait);
    case DECL_SOURCE_PROVIDER:
        return slice_equal(a->provider, b->provider);
    case DECL_SOURCE_VIEW:
        return slice_equal(a->view, b->view);
    case DECL_SOURCE_SLICE_FILE:
        return slice_equal(a->slice_file, b->slice_file);
    default:
        return true;
    }
}
int decl_source_compare(const struct decl_source *a, const struct decl_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DECL_SOURCE_ID: {
        return slice_compare(a->id, b->id);
    }
    case DECL_SOURCE_ENUM: {
        return slice_compare(a->enum_, b->enum_);
    }
    case DECL_SOURCE_SHAPE: {
        return slice_compare(a->shape, b->shape);
    }
    case DECL_SOURCE_OP_ARGS: {
        int order = slice_compare(a->op_args.first, b->op_args.first);
        return order ? order : slice_compare(a->op_args.second, b->op_args.second);
    }
    case DECL_SOURCE_OP_CALLBACK: {
        int order = slice_compare(a->op_callback.first, b->op_callback.first);
        if (!order) order = slice_compare(a->op_callback.second, b->op_callback.second);
        return order ? order : slice_compare(a->op_callback.third, b->op_callback.third);
    }
    case DECL_SOURCE_STREAM_ARGS: {
        int order = slice_compare(a->stream_args.first, b->stream_args.first);
        return order ? order : slice_compare(a->stream_args.second, b->stream_args.second);
    }
    case DECL_SOURCE_SLICE_INTERFACE: {
        return slice_compare(a->slice_interface, b->slice_interface);
    }
    case DECL_SOURCE_SLICE_TRAIT: {
        return slice_compare(a->slice_trait, b->slice_trait);
    }
    case DECL_SOURCE_PROVIDER: {
        return slice_compare(a->provider, b->provider);
    }
    case DECL_SOURCE_VIEW: {
        return slice_compare(a->view, b->view);
    }
    case DECL_SOURCE_SLICE_FILE: {
        return slice_compare(a->slice_file, b->slice_file);
    }
    default:
        return 0;
    }
}
struct swift_type swift_type_clone(const struct swift_type *x) {
    return *x;
}
bool swift_type_equal(const struct swift_type *a, const struct swift_type *b) {
    return (a->first == b->first || (a->first && b->first && type_ref_equal(a->first, b->first))) && a->second == b->second;
}
int swift_type_compare(const struct swift_type *a, const struct swift_type *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : type_ref_compare(a->first, b->first));
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct names_position names_position_clone(struct names_position x) {
    return x;
}
bool names_position_equal(struct names_position a, struct names_position b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case NAMES_POSITION_EFFECT:
        return a.effect == b.effect;
    default:
        return true;
    }
}
int names_position_compare(struct names_position a, struct names_position b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case NAMES_POSITION_EFFECT: {
        return (a.effect > b.effect) - (a.effect < b.effect);
    }
    default:
        return 0;
    }
}
struct names_position_slice_list_pair_list names_position_slice_list_pair_list_clone(struct names_position_slice_list_pair_list x) {
    struct names_position_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = names_position_slice_list_pair_clone(item);
    return copy;
}
bool names_position_slice_list_pair_list_equal(struct names_position_slice_list_pair_list a, struct names_position_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(names_position_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int names_position_slice_list_pair_list_compare(struct names_position_slice_list_pair_list a, struct names_position_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = names_position_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct names_host names_host_clone(const struct names_host *x) {
    struct names_host copy = *x;
    copy.keywords = slice_list_clone(copy.keywords);
    copy.conflicts = names_position_slice_list_pair_list_clone(copy.conflicts);
    return copy;
}
bool names_host_equal(const struct names_host *a, const struct names_host *b) {
    return slice_equal(a->language, b->language) && slice_list_equal(a->keywords, b->keywords) && names_position_slice_list_pair_list_equal(a->conflicts, b->conflicts);
}
int names_host_compare(const struct names_host *a, const struct names_host *b) {
    int order = slice_compare(a->language, b->language);
    if (!order) order = slice_list_compare(a->keywords, b->keywords);
    return order ? order : names_position_slice_list_pair_list_compare(a->conflicts, b->conflicts);
}
struct modules_names_scope modules_names_scope_clone(const struct modules_names_scope *x) {
    struct modules_names_scope copy = *x;
    copy.value = slice_slice_pair_slice_map_clone(copy.value);
    return copy;
}
bool modules_names_scope_equal(const struct modules_names_scope *a, const struct modules_names_scope *b) {
    return slice_slice_pair_slice_map_equal(a->value, b->value);
}
int modules_names_scope_compare(const struct modules_names_scope *a, const struct modules_names_scope *b) {
    return slice_slice_pair_slice_map_compare(a->value, b->value);
}
struct service_host service_host_clone(struct service_host x) {
    return x;
}
bool service_host_equal(struct service_host a, struct service_host b) {
    return slice_equal(a.name, b.name) && a.bytes == b.bytes && a.nested == b.nested;
}
int service_host_compare(struct service_host a, struct service_host b) {
    int order = slice_compare(a.name, b.name);
    if (!order) order = (a.bytes > b.bytes) - (a.bytes < b.bytes);
    return order ? order : (a.nested > b.nested) - (a.nested < b.nested);
}
struct target_schema_prefix target_schema_prefix_clone(const struct target_schema_prefix *x) {
    return *x;
}
bool target_schema_prefix_equal(const struct target_schema_prefix *a, const struct target_schema_prefix *b) {
    return a->schema_version == b->schema_version && slice_equal(a->package_id, b->package_id) && slice_equal(a->provider, b->provider) && slice_equal(a->slice, b->slice) && a->target == b->target && (a->target_support == b->target_support || (a->target_support && b->target_support && target_support_equal(a->target_support, b->target_support)));
}
int target_schema_prefix_compare(const struct target_schema_prefix *a, const struct target_schema_prefix *b) {
    int order = (a->schema_version > b->schema_version) - (a->schema_version < b->schema_version);
    if (!order) order = slice_compare(a->package_id, b->package_id);
    if (!order) order = slice_compare(a->provider, b->provider);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = (a->target > b->target) - (a->target < b->target);
    return order ? order : (!a->target_support || !b->target_support ? !!a->target_support - !!b->target_support : target_support_compare(a->target_support, b->target_support));
}
struct bundle_contribution_list bundle_contribution_list_clone(struct bundle_contribution_list x) {
    struct bundle_contribution_list copy = COPY(x);
    EACH (item, copy) *item = bundle_contribution_clone(item);
    return copy;
}
bool bundle_contribution_list_equal(struct bundle_contribution_list a, struct bundle_contribution_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bundle_contribution_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bundle_contribution_list_compare(struct bundle_contribution_list a, struct bundle_contribution_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bundle_contribution_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct operation_decl_ref_list operation_decl_ref_list_clone(struct operation_decl_ref_list x) {
    struct operation_decl_ref_list copy = COPY(x);
    return copy;
}
bool operation_decl_ref_list_equal(struct operation_decl_ref_list a, struct operation_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && operation_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int operation_decl_ref_list_compare(struct operation_decl_ref_list a, struct operation_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : operation_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct published_value_decl_ref_list published_value_decl_ref_list_clone(struct published_value_decl_ref_list x) {
    struct published_value_decl_ref_list copy = COPY(x);
    return copy;
}
bool published_value_decl_ref_list_equal(struct published_value_decl_ref_list a, struct published_value_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && published_value_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int published_value_decl_ref_list_compare(struct published_value_decl_ref_list a, struct published_value_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : published_value_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stream_decl_ref_list stream_decl_ref_list_clone(struct stream_decl_ref_list x) {
    struct stream_decl_ref_list copy = COPY(x);
    return copy;
}
bool stream_decl_ref_list_equal(struct stream_decl_ref_list a, struct stream_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && stream_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int stream_decl_ref_list_compare(struct stream_decl_ref_list a, struct stream_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : stream_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_decl_ref_list view_decl_ref_list_clone(struct view_decl_ref_list x) {
    struct view_decl_ref_list copy = COPY(x);
    return copy;
}
bool view_decl_ref_list_equal(struct view_decl_ref_list a, struct view_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && view_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int view_decl_ref_list_compare(struct view_decl_ref_list a, struct view_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : view_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct activation_root_ref_list activation_root_ref_list_clone(struct activation_root_ref_list x) {
    struct activation_root_ref_list copy = COPY(x);
    return copy;
}
bool activation_root_ref_list_equal(struct activation_root_ref_list a, struct activation_root_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && activation_root_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int activation_root_ref_list_compare(struct activation_root_ref_list a, struct activation_root_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : activation_root_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_provider_tail slice_provider_tail_clone(const struct slice_provider_tail *x) {
    struct slice_provider_tail copy = *x;
    copy.provider_contributions = bundle_contribution_list_clone(copy.provider_contributions);
    copy.provider_required_config_keys = slice_list_clone(copy.provider_required_config_keys);
    copy.operations = operation_decl_ref_list_clone(copy.operations);
    copy.published_values = published_value_decl_ref_list_clone(copy.published_values);
    copy.streams = stream_decl_ref_list_clone(copy.streams);
    copy.views = view_decl_ref_list_clone(copy.views);
    copy.activation_roots = activation_root_ref_list_clone(copy.activation_roots);
    copy.shapes = modules_shape_decl_ref_list_clone(copy.shapes);
    copy.enums = modules_enum_decl_ref_list_clone(copy.enums);
    return copy;
}
bool slice_provider_tail_equal(const struct slice_provider_tail *a, const struct slice_provider_tail *b) {
    return (a->slice_decl == b->slice_decl || (a->slice_decl && b->slice_decl && slice_decl_equal(a->slice_decl, b->slice_decl))) && bundle_contribution_list_equal(a->provider_contributions, b->provider_contributions) && slice_list_equal(a->provider_required_config_keys, b->provider_required_config_keys) && operation_decl_ref_list_equal(a->operations, b->operations) && published_value_decl_ref_list_equal(a->published_values, b->published_values) && stream_decl_ref_list_equal(a->streams, b->streams) && view_decl_ref_list_equal(a->views, b->views) && activation_root_ref_list_equal(a->activation_roots, b->activation_roots) && modules_shape_decl_ref_list_equal(a->shapes, b->shapes) && modules_enum_decl_ref_list_equal(a->enums, b->enums);
}
int slice_provider_tail_compare(const struct slice_provider_tail *a, const struct slice_provider_tail *b) {
    int order = (!a->slice_decl || !b->slice_decl ? !!a->slice_decl - !!b->slice_decl : slice_decl_compare(a->slice_decl, b->slice_decl));
    if (!order) order = bundle_contribution_list_compare(a->provider_contributions, b->provider_contributions);
    if (!order) order = slice_list_compare(a->provider_required_config_keys, b->provider_required_config_keys);
    if (!order) order = operation_decl_ref_list_compare(a->operations, b->operations);
    if (!order) order = published_value_decl_ref_list_compare(a->published_values, b->published_values);
    if (!order) order = stream_decl_ref_list_compare(a->streams, b->streams);
    if (!order) order = view_decl_ref_list_compare(a->views, b->views);
    if (!order) order = activation_root_ref_list_compare(a->activation_roots, b->activation_roots);
    if (!order) order = modules_shape_decl_ref_list_compare(a->shapes, b->shapes);
    return order ? order : modules_enum_decl_ref_list_compare(a->enums, b->enums);
}
struct slice_digest_inputs slice_digest_inputs_clone(const struct slice_digest_inputs *x) {
    struct slice_digest_inputs copy = *x;
    copy.operations = operation_decl_ref_list_clone(copy.operations);
    copy.published_values = published_value_decl_ref_list_clone(copy.published_values);
    copy.streams = stream_decl_ref_list_clone(copy.streams);
    copy.views = view_decl_ref_list_clone(copy.views);
    copy.activation_roots = activation_root_ref_list_clone(copy.activation_roots);
    copy.shapes = modules_shape_decl_ref_list_clone(copy.shapes);
    copy.enums = modules_enum_decl_ref_list_clone(copy.enums);
    return copy;
}
bool slice_digest_inputs_equal(const struct slice_digest_inputs *a, const struct slice_digest_inputs *b) {
    return slice_equal(a->package_id, b->package_id) && (a->slice_decl == b->slice_decl || (a->slice_decl && b->slice_decl && slice_decl_equal(a->slice_decl, b->slice_decl))) && operation_decl_ref_list_equal(a->operations, b->operations) && published_value_decl_ref_list_equal(a->published_values, b->published_values) && stream_decl_ref_list_equal(a->streams, b->streams) && view_decl_ref_list_equal(a->views, b->views) && activation_root_ref_list_equal(a->activation_roots, b->activation_roots) && modules_shape_decl_ref_list_equal(a->shapes, b->shapes) && modules_enum_decl_ref_list_equal(a->enums, b->enums);
}
int slice_digest_inputs_compare(const struct slice_digest_inputs *a, const struct slice_digest_inputs *b) {
    int order = slice_compare(a->package_id, b->package_id);
    if (!order) order = (!a->slice_decl || !b->slice_decl ? !!a->slice_decl - !!b->slice_decl : slice_decl_compare(a->slice_decl, b->slice_decl));
    if (!order) order = operation_decl_ref_list_compare(a->operations, b->operations);
    if (!order) order = published_value_decl_ref_list_compare(a->published_values, b->published_values);
    if (!order) order = stream_decl_ref_list_compare(a->streams, b->streams);
    if (!order) order = view_decl_ref_list_compare(a->views, b->views);
    if (!order) order = activation_root_ref_list_compare(a->activation_roots, b->activation_roots);
    if (!order) order = modules_shape_decl_ref_list_compare(a->shapes, b->shapes);
    return order ? order : modules_enum_decl_ref_list_compare(a->enums, b->enums);
}
struct stream_contract stream_contract_clone(struct stream_contract x) {
    return x;
}
bool stream_contract_equal(struct stream_contract a, struct stream_contract b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case STREAM_CONTRACT_LATEST_VALUE:
        return a.latest_value.window_ms == b.latest_value.window_ms;
    case STREAM_CONTRACT_LOSSLESS:
        return a.lossless.capacity == b.lossless.capacity;
    case STREAM_CONTRACT_LOSS_TOLERANT:
        return a.loss_tolerant.capacity == b.loss_tolerant.capacity;
    default:
        return true;
    }
}
int stream_contract_compare(struct stream_contract a, struct stream_contract b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case STREAM_CONTRACT_LATEST_VALUE: {
        return (a.latest_value.window_ms > b.latest_value.window_ms) - (a.latest_value.window_ms < b.latest_value.window_ms);
    }
    case STREAM_CONTRACT_LOSSLESS: {
        return (a.lossless.capacity > b.lossless.capacity) - (a.lossless.capacity < b.lossless.capacity);
    }
    case STREAM_CONTRACT_LOSS_TOLERANT: {
        return (a.loss_tolerant.capacity > b.loss_tolerant.capacity) - (a.loss_tolerant.capacity < b.loss_tolerant.capacity);
    }
    default:
        return 0;
    }
}
struct resource_key resource_key_clone(const struct resource_key *x) {
    return *x;
}
bool resource_key_equal(const struct resource_key *a, const struct resource_key *b) {
    return slice_equal(a->package_id, b->package_id) && slice_equal(a->resource_name, b->resource_name);
}
int resource_key_compare(const struct resource_key *a, const struct resource_key *b) {
    int order = slice_compare(a->package_id, b->package_id);
    return order ? order : slice_compare(a->resource_name, b->resource_name);
}
struct type_ref type_ref_clone(const struct type_ref *x) {
    struct type_ref copy = *x;
    switch (copy.kind) {
    case TYPE_REF_OPTION:
        copy.option.inner = copy.option.inner ? BOX(type_ref_clone(copy.option.inner)) : nullptr;
        break;
    case TYPE_REF_LIST:
        copy.list.item = copy.list.item ? BOX(type_ref_clone(copy.list.item)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool type_ref_equal(const struct type_ref *a, const struct type_ref *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TYPE_REF_ID:
        return slice_equal(a->id.entity, b->id.entity);
    case TYPE_REF_INT:
        return i64_option_equal(a->int_.min, b->int_.min) && i64_option_equal(a->int_.max, b->int_.max);
    case TYPE_REF_FLOAT:
        return f64_option_equal(a->float_.min, b->float_.min) && f64_option_equal(a->float_.max, b->float_.max);
    case TYPE_REF_STRING:
        return u32_option_equal(a->string.max_bytes, b->string.max_bytes);
    case TYPE_REF_BYTES:
        return u32_option_equal(a->bytes.max_bytes, b->bytes.max_bytes);
    case TYPE_REF_OPTION:
        return (a->option.inner == b->option.inner || (a->option.inner && b->option.inner && type_ref_equal(a->option.inner, b->option.inner)));
    case TYPE_REF_LIST:
        return (a->list.item == b->list.item || (a->list.item && b->list.item && type_ref_equal(a->list.item, b->list.item))) && u32_option_equal(a->list.max_len, b->list.max_len);
    case TYPE_REF_HANDLE:
        return slice_equal(a->handle.handle_kind, b->handle.handle_kind) && a->handle.borrowed == b->handle.borrowed;
    case TYPE_REF_NAMED:
        return slice_equal(a->named.name, b->named.name);
    default:
        return true;
    }
}
int type_ref_compare(const struct type_ref *a, const struct type_ref *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TYPE_REF_ID: {
        return slice_compare(a->id.entity, b->id.entity);
    }
    case TYPE_REF_INT: {
        int order = i64_option_compare(a->int_.min, b->int_.min);
        return order ? order : i64_option_compare(a->int_.max, b->int_.max);
    }
    case TYPE_REF_FLOAT: {
        int order = f64_option_compare(a->float_.min, b->float_.min);
        return order ? order : f64_option_compare(a->float_.max, b->float_.max);
    }
    case TYPE_REF_STRING: {
        return u32_option_compare(a->string.max_bytes, b->string.max_bytes);
    }
    case TYPE_REF_BYTES: {
        return u32_option_compare(a->bytes.max_bytes, b->bytes.max_bytes);
    }
    case TYPE_REF_OPTION: {
        return (!a->option.inner || !b->option.inner ? !!a->option.inner - !!b->option.inner : type_ref_compare(a->option.inner, b->option.inner));
    }
    case TYPE_REF_LIST: {
        int order = (!a->list.item || !b->list.item ? !!a->list.item - !!b->list.item : type_ref_compare(a->list.item, b->list.item));
        return order ? order : u32_option_compare(a->list.max_len, b->list.max_len);
    }
    case TYPE_REF_HANDLE: {
        int order = slice_compare(a->handle.handle_kind, b->handle.handle_kind);
        return order ? order : (a->handle.borrowed > b->handle.borrowed) - (a->handle.borrowed < b->handle.borrowed);
    }
    case TYPE_REF_NAMED: {
        return slice_compare(a->named.name, b->named.name);
    }
    default:
        return 0;
    }
}
struct field_decl field_decl_clone(const struct field_decl *x) {
    struct field_decl copy = *x;
    copy.ty = type_ref_clone(&copy.ty);
    return copy;
}
bool field_decl_equal(const struct field_decl *a, const struct field_decl *b) {
    return slice_equal(a->name, b->name) && type_ref_equal(&a->ty, &b->ty) && a->optional == b->optional && slice_equal(a->doc, b->doc);
}
int field_decl_compare(const struct field_decl *a, const struct field_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = type_ref_compare(&a->ty, &b->ty);
    if (!order) order = (a->optional > b->optional) - (a->optional < b->optional);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct field_decl_list field_decl_list_clone(struct field_decl_list x) {
    struct field_decl_list copy = COPY(x);
    EACH (item, copy) *item = field_decl_clone(item);
    return copy;
}
bool field_decl_list_equal(struct field_decl_list a, struct field_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int field_decl_list_compare(struct field_decl_list a, struct field_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct modules_shape_decl modules_shape_decl_clone(const struct modules_shape_decl *x) {
    struct modules_shape_decl copy = *x;
    copy.fields = field_decl_list_clone(copy.fields);
    return copy;
}
bool modules_shape_decl_equal(const struct modules_shape_decl *a, const struct modules_shape_decl *b) {
    return slice_equal(a->name, b->name) && field_decl_list_equal(a->fields, b->fields) && slice_equal(a->doc, b->doc);
}
int modules_shape_decl_compare(const struct modules_shape_decl *a, const struct modules_shape_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = field_decl_list_compare(a->fields, b->fields);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct modules_enum_decl modules_enum_decl_clone(const struct modules_enum_decl *x) {
    struct modules_enum_decl copy = *x;
    copy.members = slice_list_clone(copy.members);
    return copy;
}
bool modules_enum_decl_equal(const struct modules_enum_decl *a, const struct modules_enum_decl *b) {
    return slice_equal(a->name, b->name) && slice_list_equal(a->members, b->members) && slice_equal(a->doc, b->doc);
}
int modules_enum_decl_compare(const struct modules_enum_decl *a, const struct modules_enum_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_list_compare(a->members, b->members);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct callback_decl callback_decl_clone(const struct callback_decl *x) {
    struct callback_decl copy = *x;
    copy.args = field_decl_list_clone(copy.args);
    copy.result = type_ref_clone(&copy.result);
    copy.allowed_reentrant_ops = slice_list_clone(copy.allowed_reentrant_ops);
    return copy;
}
bool callback_decl_equal(const struct callback_decl *a, const struct callback_decl *b) {
    return slice_equal(a->name, b->name) && field_decl_list_equal(a->args, b->args) && type_ref_equal(&a->result, &b->result) && a->budget_ms == b->budget_ms && slice_list_equal(a->allowed_reentrant_ops, b->allowed_reentrant_ops);
}
int callback_decl_compare(const struct callback_decl *a, const struct callback_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = field_decl_list_compare(a->args, b->args);
    if (!order) order = type_ref_compare(&a->result, &b->result);
    if (!order) order = (a->budget_ms > b->budget_ms) - (a->budget_ms < b->budget_ms);
    return order ? order : slice_list_compare(a->allowed_reentrant_ops, b->allowed_reentrant_ops);
}
struct resource_key_list resource_key_list_clone(struct resource_key_list x) {
    struct resource_key_list copy = COPY(x);
    return copy;
}
bool resource_key_list_equal(struct resource_key_list a, struct resource_key_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_key_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resource_key_list_compare(struct resource_key_list a, struct resource_key_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_key_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct callback_decl_list callback_decl_list_clone(struct callback_decl_list x) {
    struct callback_decl_list copy = COPY(x);
    EACH (item, copy) *item = callback_decl_clone(item);
    return copy;
}
bool callback_decl_list_equal(struct callback_decl_list a, struct callback_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(callback_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int callback_decl_list_compare(struct callback_decl_list a, struct callback_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = callback_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct recovery_kind_option recovery_kind_option_clone(struct recovery_kind_option x) {
    return x;
}
bool recovery_kind_option_equal(struct recovery_kind_option a, struct recovery_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int recovery_kind_option_compare(struct recovery_kind_option a, struct recovery_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grant_spec_list grant_spec_list_clone(struct grant_spec_list x) {
    struct grant_spec_list copy = COPY(x);
    return copy;
}
bool grant_spec_list_equal(struct grant_spec_list a, struct grant_spec_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grant_spec_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grant_spec_list_compare(struct grant_spec_list a, struct grant_spec_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grant_spec_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct operation_decl operation_decl_clone(const struct operation_decl *x) {
    struct operation_decl copy = *x;
    copy.args = field_decl_list_clone(copy.args);
    copy.result = type_ref_clone(&copy.result);
    copy.errors = slice_list_clone(copy.errors);
    copy.resources = resource_key_list_clone(copy.resources);
    copy.coordinators = slice_list_clone(copy.coordinators);
    copy.callbacks = callback_decl_list_clone(copy.callbacks);
    copy.grants = grant_spec_list_clone(copy.grants);
    return copy;
}
bool operation_decl_equal(const struct operation_decl *a, const struct operation_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->slice, b->slice) && a->affinity == b->affinity && a->read_only == b->read_only && a->sync_from_owner == b->sync_from_owner && field_decl_list_equal(a->args, b->args) && type_ref_equal(&a->result, &b->result) && slice_list_equal(a->errors, b->errors) && resource_key_list_equal(a->resources, b->resources) && slice_list_equal(a->coordinators, b->coordinators) && a->contention == b->contention && a->retain_lease_across_callbacks == b->retain_lease_across_callbacks && callback_decl_list_equal(a->callbacks, b->callbacks) && recovery_kind_option_equal(a->durable, b->durable) && grant_spec_list_equal(a->grants, b->grants) && a->requires_user_activation == b->requires_user_activation && a->requires_foreground == b->requires_foreground && slice_equal(a->doc, b->doc);
}
int operation_decl_compare(const struct operation_decl *a, const struct operation_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = (a->affinity > b->affinity) - (a->affinity < b->affinity);
    if (!order) order = (a->read_only > b->read_only) - (a->read_only < b->read_only);
    if (!order) order = (a->sync_from_owner > b->sync_from_owner) - (a->sync_from_owner < b->sync_from_owner);
    if (!order) order = field_decl_list_compare(a->args, b->args);
    if (!order) order = type_ref_compare(&a->result, &b->result);
    if (!order) order = slice_list_compare(a->errors, b->errors);
    if (!order) order = resource_key_list_compare(a->resources, b->resources);
    if (!order) order = slice_list_compare(a->coordinators, b->coordinators);
    if (!order) order = (a->contention > b->contention) - (a->contention < b->contention);
    if (!order) order = (a->retain_lease_across_callbacks > b->retain_lease_across_callbacks) - (a->retain_lease_across_callbacks < b->retain_lease_across_callbacks);
    if (!order) order = callback_decl_list_compare(a->callbacks, b->callbacks);
    if (!order) order = recovery_kind_option_compare(a->durable, b->durable);
    if (!order) order = grant_spec_list_compare(a->grants, b->grants);
    if (!order) order = (a->requires_user_activation > b->requires_user_activation) - (a->requires_user_activation < b->requires_user_activation);
    if (!order) order = (a->requires_foreground > b->requires_foreground) - (a->requires_foreground < b->requires_foreground);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct published_value_decl published_value_decl_clone(const struct published_value_decl *x) {
    struct published_value_decl copy = *x;
    copy.ty = type_ref_clone(&copy.ty);
    return copy;
}
bool published_value_decl_equal(const struct published_value_decl *a, const struct published_value_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->slice, b->slice) && type_ref_equal(&a->ty, &b->ty) && slice_equal(a->doc, b->doc);
}
int published_value_decl_compare(const struct published_value_decl *a, const struct published_value_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = type_ref_compare(&a->ty, &b->ty);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct stream_decl stream_decl_clone(const struct stream_decl *x) {
    struct stream_decl copy = *x;
    copy.args = field_decl_list_clone(copy.args);
    copy.item = type_ref_clone(&copy.item);
    copy.grants = grant_spec_list_clone(copy.grants);
    return copy;
}
bool stream_decl_equal(const struct stream_decl *a, const struct stream_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->slice, b->slice) && field_decl_list_equal(a->args, b->args) && type_ref_equal(&a->item, &b->item) && stream_contract_equal(a->contract, b->contract) && grant_spec_list_equal(a->grants, b->grants) && slice_equal(a->doc, b->doc);
}
int stream_decl_compare(const struct stream_decl *a, const struct stream_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = field_decl_list_compare(a->args, b->args);
    if (!order) order = type_ref_compare(&a->item, &b->item);
    if (!order) order = stream_contract_compare(a->contract, b->contract);
    if (!order) order = grant_spec_list_compare(a->grants, b->grants);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct view_command_decl view_command_decl_clone(const struct view_command_decl *x) {
    struct view_command_decl copy = *x;
    copy.args = field_decl_list_clone(copy.args);
    copy.result = type_ref_clone(&copy.result);
    return copy;
}
bool view_command_decl_equal(const struct view_command_decl *a, const struct view_command_decl *b) {
    return slice_equal(a->name, b->name) && field_decl_list_equal(a->args, b->args) && type_ref_equal(&a->result, &b->result) && a->replay == b->replay && slice_equal(a->doc, b->doc);
}
int view_command_decl_compare(const struct view_command_decl *a, const struct view_command_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = field_decl_list_compare(a->args, b->args);
    if (!order) order = type_ref_compare(&a->result, &b->result);
    if (!order) order = (a->replay > b->replay) - (a->replay < b->replay);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct view_event_decl view_event_decl_clone(const struct view_event_decl *x) {
    struct view_event_decl copy = *x;
    copy.payload = type_ref_clone(&copy.payload);
    return copy;
}
bool view_event_decl_equal(const struct view_event_decl *a, const struct view_event_decl *b) {
    return slice_equal(a->name, b->name) && type_ref_equal(&a->payload, &b->payload) && slice_equal(a->doc, b->doc);
}
int view_event_decl_compare(const struct view_event_decl *a, const struct view_event_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = type_ref_compare(&a->payload, &b->payload);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct view_command_decl_list view_command_decl_list_clone(struct view_command_decl_list x) {
    struct view_command_decl_list copy = COPY(x);
    EACH (item, copy) *item = view_command_decl_clone(item);
    return copy;
}
bool view_command_decl_list_equal(struct view_command_decl_list a, struct view_command_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_command_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int view_command_decl_list_compare(struct view_command_decl_list a, struct view_command_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_command_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_event_decl_list view_event_decl_list_clone(struct view_event_decl_list x) {
    struct view_event_decl_list copy = COPY(x);
    EACH (item, copy) *item = view_event_decl_clone(item);
    return copy;
}
bool view_event_decl_list_equal(struct view_event_decl_list a, struct view_event_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_event_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int view_event_decl_list_compare(struct view_event_decl_list a, struct view_event_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_event_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_decl view_decl_clone(const struct view_decl *x) {
    struct view_decl copy = *x;
    copy.props = field_decl_list_clone(copy.props);
    copy.commands = view_command_decl_list_clone(copy.commands);
    copy.events = view_event_decl_list_clone(copy.events);
    copy.grants = grant_spec_list_clone(copy.grants);
    return copy;
}
bool view_decl_equal(const struct view_decl *a, const struct view_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->slice, b->slice) && field_decl_list_equal(a->props, b->props) && view_command_decl_list_equal(a->commands, b->commands) && view_event_decl_list_equal(a->events, b->events) && grant_spec_list_equal(a->grants, b->grants) && slice_equal(a->doc, b->doc);
}
int view_decl_compare(const struct view_decl *a, const struct view_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = field_decl_list_compare(a->props, b->props);
    if (!order) order = view_command_decl_list_compare(a->commands, b->commands);
    if (!order) order = view_event_decl_list_compare(a->events, b->events);
    if (!order) order = grant_spec_list_compare(a->grants, b->grants);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct grant_spec grant_spec_clone(const struct grant_spec *x) {
    return *x;
}
bool grant_spec_equal(const struct grant_spec *a, const struct grant_spec *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRANT_SPEC_CAPABILITY:
        return slice_equal(a->capability.name, b->capability.name);
    case GRANT_SPEC_PATH_PREFIX:
        return slice_equal(a->path_prefix.capability, b->path_prefix.capability) && slice_equal(a->path_prefix.arg, b->path_prefix.arg);
    case GRANT_SPEC_URL_ORIGIN:
        return slice_equal(a->url_origin.capability, b->url_origin.capability) && slice_equal(a->url_origin.arg, b->url_origin.arg);
    default:
        return true;
    }
}
int grant_spec_compare(const struct grant_spec *a, const struct grant_spec *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRANT_SPEC_CAPABILITY: {
        return slice_compare(a->capability.name, b->capability.name);
    }
    case GRANT_SPEC_PATH_PREFIX: {
        int order = slice_compare(a->path_prefix.capability, b->path_prefix.capability);
        return order ? order : slice_compare(a->path_prefix.arg, b->path_prefix.arg);
    }
    case GRANT_SPEC_URL_ORIGIN: {
        int order = slice_compare(a->url_origin.capability, b->url_origin.capability);
        return order ? order : slice_compare(a->url_origin.arg, b->url_origin.arg);
    }
    default:
        return 0;
    }
}
struct activation_root activation_root_clone(const struct activation_root *x) {
    return *x;
}
bool activation_root_equal(const struct activation_root *a, const struct activation_root *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->slice, b->slice) && a->kind == b->kind && a->prewarm_safe == b->prewarm_safe && slice_option_equal(a->delegate_hook, b->delegate_hook);
}
int activation_root_compare(const struct activation_root *a, const struct activation_root *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->prewarm_safe > b->prewarm_safe) - (a->prewarm_safe < b->prewarm_safe);
    return order ? order : slice_option_compare(a->delegate_hook, b->delegate_hook);
}
struct bundle_contribution bundle_contribution_clone(const struct bundle_contribution *x) {
    struct bundle_contribution copy = *x;
    switch (copy.kind) {
    case BUNDLE_CONTRIBUTION_PRIVACY_MANIFEST:
        copy.privacy_manifest.reasons = slice_list_clone(copy.privacy_manifest.reasons);
        break;
    case BUNDLE_CONTRIBUTION_ANDROID_COMPONENT:
        copy.android_component = android_component_clone(&copy.android_component);
        break;
    case BUNDLE_CONTRIBUTION_ADAPTER_SOURCES:
        copy.adapter_sources.paths = slice_list_clone(copy.adapter_sources.paths);
        break;
    default:
        break;
    }
    return copy;
}
bool bundle_contribution_equal(const struct bundle_contribution *a, const struct bundle_contribution *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BUNDLE_CONTRIBUTION_ENTITLEMENT:
        return slice_equal(a->entitlement.key, b->entitlement.key) && slice_equal(a->entitlement.value, b->entitlement.value) && a->entitlement.privileged == b->entitlement.privileged;
    case BUNDLE_CONTRIBUTION_INFO_PLIST:
        return slice_equal(a->info_plist.key, b->info_plist.key) && slice_equal(a->info_plist.value, b->info_plist.value);
    case BUNDLE_CONTRIBUTION_PRIVACY_MANIFEST:
        return slice_equal(a->privacy_manifest.category, b->privacy_manifest.category) && slice_list_equal(a->privacy_manifest.reasons, b->privacy_manifest.reasons);
    case BUNDLE_CONTRIBUTION_XCFRAMEWORK:
        return slice_equal(a->xcframework.name, b->xcframework.name) && a->xcframework.dynamic == b->xcframework.dynamic;
    case BUNDLE_CONTRIBUTION_SWIFT_PM:
        return slice_equal(a->swift_pm.package, b->swift_pm.package) && slice_equal(a->swift_pm.product, b->swift_pm.product) && slice_equal(a->swift_pm.revision, b->swift_pm.revision);
    case BUNDLE_CONTRIBUTION_ANDROID_PERMISSION:
        return slice_equal(a->android_permission.name, b->android_permission.name);
    case BUNDLE_CONTRIBUTION_ANDROID_FEATURE:
        return slice_equal(a->android_feature.name, b->android_feature.name) && a->android_feature.required == b->android_feature.required;
    case BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION:
        return slice_equal(a->android_query_action.name, b->android_query_action.name);
    case BUNDLE_CONTRIBUTION_ANDROID_QUERY_PACKAGE:
        return slice_equal(a->android_query_package.name, b->android_query_package.name);
    case BUNDLE_CONTRIBUTION_ANDROID_METADATA:
        return slice_equal(a->android_metadata.name, b->android_metadata.name) && slice_equal(a->android_metadata.value, b->android_metadata.value);
    case BUNDLE_CONTRIBUTION_ANDROID_APPLICATION:
        return slice_equal(a->android_application.attribute, b->android_application.attribute) && slice_equal(a->android_application.value, b->android_application.value);
    case BUNDLE_CONTRIBUTION_ANDROID_COMPONENT:
        return android_component_equal(&a->android_component, &b->android_component);
    case BUNDLE_CONTRIBUTION_ANDROID_FOREGROUND_SERVICE:
        return slice_equal(a->android_foreground_service.service_type, b->android_foreground_service.service_type);
    case BUNDLE_CONTRIBUTION_ANDROID_MAVEN_REPO:
        return slice_equal(a->android_maven_repo.url, b->android_maven_repo.url);
    case BUNDLE_CONTRIBUTION_APP_GROUP:
        return slice_equal(a->app_group.group_id, b->app_group.group_id);
    case BUNDLE_CONTRIBUTION_COOPERATIVE_DELEGATE:
        return slice_equal(a->cooperative_delegate.protocol, b->cooperative_delegate.protocol);
    case BUNDLE_CONTRIBUTION_OS_EXTENSION:
        return slice_equal(a->os_extension.extension_kind, b->os_extension.extension_kind) && slice_equal(a->os_extension.target_name, b->os_extension.target_name);
    case BUNDLE_CONTRIBUTION_APP_INTENTS_METADATA:
        return slice_equal(a->app_intents_metadata.module_name, b->app_intents_metadata.module_name);
    case BUNDLE_CONTRIBUTION_ADAPTER_SOURCES:
        return a->adapter_sources.target == b->adapter_sources.target && slice_list_equal(a->adapter_sources.paths, b->adapter_sources.paths);
    case BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT:
        return slice_equal(a->android_manifest_fragment.path, b->android_manifest_fragment.path) && slice_equal(a->android_manifest_fragment.xml, b->android_manifest_fragment.xml);
    default:
        return true;
    }
}
int bundle_contribution_compare(const struct bundle_contribution *a, const struct bundle_contribution *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BUNDLE_CONTRIBUTION_ENTITLEMENT: {
        int order = slice_compare(a->entitlement.key, b->entitlement.key);
        if (!order) order = slice_compare(a->entitlement.value, b->entitlement.value);
        return order ? order : (a->entitlement.privileged > b->entitlement.privileged) - (a->entitlement.privileged < b->entitlement.privileged);
    }
    case BUNDLE_CONTRIBUTION_INFO_PLIST: {
        int order = slice_compare(a->info_plist.key, b->info_plist.key);
        return order ? order : slice_compare(a->info_plist.value, b->info_plist.value);
    }
    case BUNDLE_CONTRIBUTION_PRIVACY_MANIFEST: {
        int order = slice_compare(a->privacy_manifest.category, b->privacy_manifest.category);
        return order ? order : slice_list_compare(a->privacy_manifest.reasons, b->privacy_manifest.reasons);
    }
    case BUNDLE_CONTRIBUTION_XCFRAMEWORK: {
        int order = slice_compare(a->xcframework.name, b->xcframework.name);
        return order ? order : (a->xcframework.dynamic > b->xcframework.dynamic) - (a->xcframework.dynamic < b->xcframework.dynamic);
    }
    case BUNDLE_CONTRIBUTION_SWIFT_PM: {
        int order = slice_compare(a->swift_pm.package, b->swift_pm.package);
        if (!order) order = slice_compare(a->swift_pm.product, b->swift_pm.product);
        return order ? order : slice_compare(a->swift_pm.revision, b->swift_pm.revision);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_PERMISSION: {
        return slice_compare(a->android_permission.name, b->android_permission.name);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_FEATURE: {
        int order = slice_compare(a->android_feature.name, b->android_feature.name);
        return order ? order : (a->android_feature.required > b->android_feature.required) - (a->android_feature.required < b->android_feature.required);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION: {
        return slice_compare(a->android_query_action.name, b->android_query_action.name);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_QUERY_PACKAGE: {
        return slice_compare(a->android_query_package.name, b->android_query_package.name);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_METADATA: {
        int order = slice_compare(a->android_metadata.name, b->android_metadata.name);
        return order ? order : slice_compare(a->android_metadata.value, b->android_metadata.value);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_APPLICATION: {
        int order = slice_compare(a->android_application.attribute, b->android_application.attribute);
        return order ? order : slice_compare(a->android_application.value, b->android_application.value);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_COMPONENT: {
        return android_component_compare(&a->android_component, &b->android_component);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_FOREGROUND_SERVICE: {
        return slice_compare(a->android_foreground_service.service_type, b->android_foreground_service.service_type);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_MAVEN_REPO: {
        return slice_compare(a->android_maven_repo.url, b->android_maven_repo.url);
    }
    case BUNDLE_CONTRIBUTION_APP_GROUP: {
        return slice_compare(a->app_group.group_id, b->app_group.group_id);
    }
    case BUNDLE_CONTRIBUTION_COOPERATIVE_DELEGATE: {
        return slice_compare(a->cooperative_delegate.protocol, b->cooperative_delegate.protocol);
    }
    case BUNDLE_CONTRIBUTION_OS_EXTENSION: {
        int order = slice_compare(a->os_extension.extension_kind, b->os_extension.extension_kind);
        return order ? order : slice_compare(a->os_extension.target_name, b->os_extension.target_name);
    }
    case BUNDLE_CONTRIBUTION_APP_INTENTS_METADATA: {
        return slice_compare(a->app_intents_metadata.module_name, b->app_intents_metadata.module_name);
    }
    case BUNDLE_CONTRIBUTION_ADAPTER_SOURCES: {
        int order = (a->adapter_sources.target > b->adapter_sources.target) - (a->adapter_sources.target < b->adapter_sources.target);
        return order ? order : slice_list_compare(a->adapter_sources.paths, b->adapter_sources.paths);
    }
    case BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT: {
        int order = slice_compare(a->android_manifest_fragment.path, b->android_manifest_fragment.path);
        return order ? order : slice_compare(a->android_manifest_fragment.xml, b->android_manifest_fragment.xml);
    }
    default:
        return 0;
    }
}
struct support_predicate support_predicate_clone(const struct support_predicate *x) {
    struct support_predicate copy = *x;
    copy.allowed_values = slice_list_clone(copy.allowed_values);
    return copy;
}
bool support_predicate_equal(const struct support_predicate *a, const struct support_predicate *b) {
    return slice_equal(a->field, b->field) && slice_list_equal(a->allowed_values, b->allowed_values);
}
int support_predicate_compare(const struct support_predicate *a, const struct support_predicate *b) {
    int order = slice_compare(a->field, b->field);
    return order ? order : slice_list_compare(a->allowed_values, b->allowed_values);
}
struct support_predicate_list support_predicate_list_clone(struct support_predicate_list x) {
    struct support_predicate_list copy = COPY(x);
    EACH (item, copy) *item = support_predicate_clone(item);
    return copy;
}
bool support_predicate_list_equal(struct support_predicate_list a, struct support_predicate_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(support_predicate_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int support_predicate_list_compare(struct support_predicate_list a, struct support_predicate_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = support_predicate_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct target_support target_support_clone(const struct target_support *x) {
    struct target_support copy = *x;
    copy.predicates = support_predicate_list_clone(copy.predicates);
    return copy;
}
bool target_support_equal(const struct target_support *a, const struct target_support *b) {
    return a->target == b->target && a->supported == b->supported && slice_option_equal(a->min_os, b->min_os) && slice_option_equal(a->refusal_reason, b->refusal_reason) && slice_option_equal(a->binding, b->binding) && support_predicate_list_equal(a->predicates, b->predicates) && a->receipt_class == b->receipt_class;
}
int target_support_compare(const struct target_support *a, const struct target_support *b) {
    int order = (a->target > b->target) - (a->target < b->target);
    if (!order) order = (a->supported > b->supported) - (a->supported < b->supported);
    if (!order) order = slice_option_compare(a->min_os, b->min_os);
    if (!order) order = slice_option_compare(a->refusal_reason, b->refusal_reason);
    if (!order) order = slice_option_compare(a->binding, b->binding);
    if (!order) order = support_predicate_list_compare(a->predicates, b->predicates);
    return order ? order : (a->receipt_class > b->receipt_class) - (a->receipt_class < b->receipt_class);
}
struct coordinator_decl coordinator_decl_clone(const struct coordinator_decl *x) {
    return *x;
}
bool coordinator_decl_equal(const struct coordinator_decl *a, const struct coordinator_decl *b) {
    return slice_equal(a->name, b->name) && a->policy == b->policy;
}
int coordinator_decl_compare(const struct coordinator_decl *a, const struct coordinator_decl *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : (a->policy > b->policy) - (a->policy < b->policy);
}
struct slice_decl slice_decl_clone(const struct slice_decl *x) {
    struct slice_decl copy = *x;
    copy.host_services = slice_list_clone(copy.host_services);
    copy.grants = grant_spec_list_clone(copy.grants);
    copy.contributions = bundle_contribution_list_clone(copy.contributions);
    copy.required_config_keys = slice_list_clone(copy.required_config_keys);
    return copy;
}
bool slice_decl_equal(const struct slice_decl *a, const struct slice_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->link_unit, b->link_unit) && slice_option_equal(a->shared_rust_core, b->shared_rust_core) && slice_list_equal(a->host_services, b->host_services) && grant_spec_list_equal(a->grants, b->grants) && bundle_contribution_list_equal(a->contributions, b->contributions) && slice_list_equal(a->required_config_keys, b->required_config_keys) && slice_equal(a->doc, b->doc);
}
int slice_decl_compare(const struct slice_decl *a, const struct slice_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->link_unit, b->link_unit);
    if (!order) order = slice_option_compare(a->shared_rust_core, b->shared_rust_core);
    if (!order) order = slice_list_compare(a->host_services, b->host_services);
    if (!order) order = grant_spec_list_compare(a->grants, b->grants);
    if (!order) order = bundle_contribution_list_compare(a->contributions, b->contributions);
    if (!order) order = slice_list_compare(a->required_config_keys, b->required_config_keys);
    return order ? order : slice_compare(a->doc, b->doc);
}
struct modules_target_list modules_target_list_clone(struct modules_target_list x) {
    struct modules_target_list copy = COPY(x);
    return copy;
}
bool modules_target_list_equal(struct modules_target_list a, struct modules_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int modules_target_list_compare(struct modules_target_list a, struct modules_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct target_support_list target_support_list_clone(struct target_support_list x) {
    struct target_support_list copy = COPY(x);
    EACH (item, copy) *item = target_support_clone(item);
    return copy;
}
bool target_support_list_equal(struct target_support_list a, struct target_support_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(target_support_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int target_support_list_compare(struct target_support_list a, struct target_support_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = target_support_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct provider_decl provider_decl_clone(const struct provider_decl *x) {
    struct provider_decl copy = *x;
    copy.default_for_targets = modules_target_list_clone(copy.default_for_targets);
    copy.targets = target_support_list_clone(copy.targets);
    copy.contributions = bundle_contribution_list_clone(copy.contributions);
    copy.required_config_keys = slice_list_clone(copy.required_config_keys);
    return copy;
}
bool provider_decl_equal(const struct provider_decl *a, const struct provider_decl *b) {
    return slice_equal(a->name, b->name) && modules_target_list_equal(a->default_for_targets, b->default_for_targets) && target_support_list_equal(a->targets, b->targets) && bundle_contribution_list_equal(a->contributions, b->contributions) && slice_list_equal(a->required_config_keys, b->required_config_keys);
}
int provider_decl_compare(const struct provider_decl *a, const struct provider_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = modules_target_list_compare(a->default_for_targets, b->default_for_targets);
    if (!order) order = target_support_list_compare(a->targets, b->targets);
    if (!order) order = bundle_contribution_list_compare(a->contributions, b->contributions);
    return order ? order : slice_list_compare(a->required_config_keys, b->required_config_keys);
}
struct distribution_profile_list distribution_profile_list_clone(struct distribution_profile_list x) {
    struct distribution_profile_list copy = COPY(x);
    return copy;
}
bool distribution_profile_list_equal(struct distribution_profile_list a, struct distribution_profile_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int distribution_profile_list_compare(struct distribution_profile_list a, struct distribution_profile_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct coordinator_decl_list coordinator_decl_list_clone(struct coordinator_decl_list x) {
    struct coordinator_decl_list copy = COPY(x);
    return copy;
}
bool coordinator_decl_list_equal(struct coordinator_decl_list a, struct coordinator_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(coordinator_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int coordinator_decl_list_compare(struct coordinator_decl_list a, struct coordinator_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = coordinator_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct modules_shape_decl_list modules_shape_decl_list_clone(struct modules_shape_decl_list x) {
    struct modules_shape_decl_list copy = COPY(x);
    EACH (item, copy) *item = modules_shape_decl_clone(item);
    return copy;
}
bool modules_shape_decl_list_equal(struct modules_shape_decl_list a, struct modules_shape_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(modules_shape_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int modules_shape_decl_list_compare(struct modules_shape_decl_list a, struct modules_shape_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = modules_shape_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct modules_enum_decl_list modules_enum_decl_list_clone(struct modules_enum_decl_list x) {
    struct modules_enum_decl_list copy = COPY(x);
    EACH (item, copy) *item = modules_enum_decl_clone(item);
    return copy;
}
bool modules_enum_decl_list_equal(struct modules_enum_decl_list a, struct modules_enum_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(modules_enum_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int modules_enum_decl_list_compare(struct modules_enum_decl_list a, struct modules_enum_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = modules_enum_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_decl_list slice_decl_list_clone(struct slice_decl_list x) {
    struct slice_decl_list copy = COPY(x);
    EACH (item, copy) *item = slice_decl_clone(item);
    return copy;
}
bool slice_decl_list_equal(struct slice_decl_list a, struct slice_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_decl_list_compare(struct slice_decl_list a, struct slice_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct provider_decl_list provider_decl_list_clone(struct provider_decl_list x) {
    struct provider_decl_list copy = COPY(x);
    EACH (item, copy) *item = provider_decl_clone(item);
    return copy;
}
bool provider_decl_list_equal(struct provider_decl_list a, struct provider_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(provider_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int provider_decl_list_compare(struct provider_decl_list a, struct provider_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = provider_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct operation_decl_list operation_decl_list_clone(struct operation_decl_list x) {
    struct operation_decl_list copy = COPY(x);
    EACH (item, copy) *item = operation_decl_clone(item);
    return copy;
}
bool operation_decl_list_equal(struct operation_decl_list a, struct operation_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(operation_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int operation_decl_list_compare(struct operation_decl_list a, struct operation_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = operation_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct published_value_decl_list published_value_decl_list_clone(struct published_value_decl_list x) {
    struct published_value_decl_list copy = COPY(x);
    EACH (item, copy) *item = published_value_decl_clone(item);
    return copy;
}
bool published_value_decl_list_equal(struct published_value_decl_list a, struct published_value_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(published_value_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int published_value_decl_list_compare(struct published_value_decl_list a, struct published_value_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = published_value_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stream_decl_list stream_decl_list_clone(struct stream_decl_list x) {
    struct stream_decl_list copy = COPY(x);
    EACH (item, copy) *item = stream_decl_clone(item);
    return copy;
}
bool stream_decl_list_equal(struct stream_decl_list a, struct stream_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stream_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stream_decl_list_compare(struct stream_decl_list a, struct stream_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stream_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_decl_list view_decl_list_clone(struct view_decl_list x) {
    struct view_decl_list copy = COPY(x);
    EACH (item, copy) *item = view_decl_clone(item);
    return copy;
}
bool view_decl_list_equal(struct view_decl_list a, struct view_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int view_decl_list_compare(struct view_decl_list a, struct view_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct activation_root_list activation_root_list_clone(struct activation_root_list x) {
    struct activation_root_list copy = COPY(x);
    return copy;
}
bool activation_root_list_equal(struct activation_root_list a, struct activation_root_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(activation_root_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int activation_root_list_compare(struct activation_root_list a, struct activation_root_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = activation_root_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_schema module_schema_clone(const struct module_schema *x) {
    struct module_schema copy = *x;
    copy.allowed_profiles = distribution_profile_list_clone(copy.allowed_profiles);
    copy.coordinators = coordinator_decl_list_clone(copy.coordinators);
    copy.shapes = modules_shape_decl_list_clone(copy.shapes);
    copy.enums = modules_enum_decl_list_clone(copy.enums);
    copy.slices = slice_decl_list_clone(copy.slices);
    copy.providers = provider_decl_list_clone(copy.providers);
    copy.operations = operation_decl_list_clone(copy.operations);
    copy.published_values = published_value_decl_list_clone(copy.published_values);
    copy.streams = stream_decl_list_clone(copy.streams);
    copy.views = view_decl_list_clone(copy.views);
    copy.activation_roots = activation_root_list_clone(copy.activation_roots);
    return copy;
}
bool module_schema_equal(const struct module_schema *a, const struct module_schema *b) {
    return slice_equal(a->package_id, b->package_id) && a->kind == b->kind && slice_equal(a->version, b->version) && slice_equal(a->doc, b->doc) && distribution_profile_list_equal(a->allowed_profiles, b->allowed_profiles) && coordinator_decl_list_equal(a->coordinators, b->coordinators) && modules_shape_decl_list_equal(a->shapes, b->shapes) && modules_enum_decl_list_equal(a->enums, b->enums) && slice_decl_list_equal(a->slices, b->slices) && provider_decl_list_equal(a->providers, b->providers) && operation_decl_list_equal(a->operations, b->operations) && published_value_decl_list_equal(a->published_values, b->published_values) && stream_decl_list_equal(a->streams, b->streams) && view_decl_list_equal(a->views, b->views) && activation_root_list_equal(a->activation_roots, b->activation_roots);
}
int module_schema_compare(const struct module_schema *a, const struct module_schema *b) {
    int order = slice_compare(a->package_id, b->package_id);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->version, b->version);
    if (!order) order = slice_compare(a->doc, b->doc);
    if (!order) order = distribution_profile_list_compare(a->allowed_profiles, b->allowed_profiles);
    if (!order) order = coordinator_decl_list_compare(a->coordinators, b->coordinators);
    if (!order) order = modules_shape_decl_list_compare(a->shapes, b->shapes);
    if (!order) order = modules_enum_decl_list_compare(a->enums, b->enums);
    if (!order) order = slice_decl_list_compare(a->slices, b->slices);
    if (!order) order = provider_decl_list_compare(a->providers, b->providers);
    if (!order) order = operation_decl_list_compare(a->operations, b->operations);
    if (!order) order = published_value_decl_list_compare(a->published_values, b->published_values);
    if (!order) order = stream_decl_list_compare(a->streams, b->streams);
    if (!order) order = view_decl_list_compare(a->views, b->views);
    return order ? order : activation_root_list_compare(a->activation_roots, b->activation_roots);
}
struct schema_error schema_error_clone(const struct schema_error *x) {
    return *x;
}
bool schema_error_equal(const struct schema_error *a, const struct schema_error *b) {
    return slice_equal(a->code, b->code) && slice_equal(a->path, b->path) && slice_equal(a->message, b->message) && slice_equal(a->fix, b->fix);
}
int schema_error_compare(const struct schema_error *a, const struct schema_error *b) {
    int order = slice_compare(a->code, b->code);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = slice_compare(a->message, b->message);
    return order ? order : slice_compare(a->fix, b->fix);
}
struct local_interface local_interface_clone(const struct local_interface *x) {
    struct local_interface copy = *x;
    copy.schema = module_schema_clone(&copy.schema);
    copy.origins = slice_slice_map_clone(copy.origins);
    copy.defaults = slice_slice_json_map_map_clone(copy.defaults);
    return copy;
}
bool local_interface_equal(const struct local_interface *a, const struct local_interface *b) {
    return module_schema_equal(&a->schema, &b->schema) && slice_slice_map_equal(a->origins, b->origins) && slice_slice_json_map_map_equal(a->defaults, b->defaults) && u32_option_equal(a->push_line, b->push_line);
}
int local_interface_compare(const struct local_interface *a, const struct local_interface *b) {
    int order = module_schema_compare(&a->schema, &b->schema);
    if (!order) order = slice_slice_map_compare(a->origins, b->origins);
    if (!order) order = slice_slice_json_map_map_compare(a->defaults, b->defaults);
    return order ? order : u32_option_compare(a->push_line, b->push_line);
}
struct standard_view standard_view_clone(const struct standard_view *x) {
    return *x;
}
bool standard_view_equal(const struct standard_view *a, const struct standard_view *b) {
    return slice_equal(a->package, b->package) && slice_equal(a->provider, b->provider) && slice_equal(a->slice, b->slice) && slice_equal(a->name, b->name);
}
int standard_view_compare(const struct standard_view *a, const struct standard_view *b) {
    int order = slice_compare(a->package, b->package);
    if (!order) order = slice_compare(a->provider, b->provider);
    if (!order) order = slice_compare(a->slice, b->slice);
    return order ? order : slice_compare(a->name, b->name);
}
struct slice_local_interface_map slice_local_interface_map_clone(struct slice_local_interface_map x) {
    struct slice_local_interface_map copy = COPY(x);
    EACH (item, copy) {
        item->value = local_interface_clone(&item->value);
    }
    return copy;
}
bool slice_local_interface_map_equal(struct slice_local_interface_map a, struct slice_local_interface_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && local_interface_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_local_interface_map_compare(struct slice_local_interface_map a, struct slice_local_interface_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = local_interface_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct workspace workspace_clone(const struct workspace *x) {
    struct workspace copy = *x;
    copy.stack = slice_list_clone(copy.stack);
    copy.consulted = slice_set_clone(copy.consulted);
    copy.cache = slice_local_interface_map_clone(copy.cache);
    return copy;
}
bool workspace_equal(const struct workspace *a, const struct workspace *b) {
    return slice_equal(a->app, b->app) && json_equal(a->manifest, b->manifest) && slice_list_equal(a->stack, b->stack) && slice_set_equal(a->consulted, b->consulted) && slice_local_interface_map_equal(a->cache, b->cache) && slice_option_equal(a->bound, b->bound);
}
int workspace_compare(const struct workspace *a, const struct workspace *b) {
    int order = slice_compare(a->app, b->app);
    if (!order) order = json_compare(a->manifest, b->manifest);
    if (!order) order = slice_list_compare(a->stack, b->stack);
    if (!order) order = slice_set_compare(a->consulted, b->consulted);
    if (!order) order = slice_local_interface_map_compare(a->cache, b->cache);
    return order ? order : slice_option_compare(a->bound, b->bound);
}
struct build_provider build_provider_clone(const struct build_provider *x) {
    struct build_provider copy = *x;
    copy.inputs = slice_set_clone(copy.inputs);
    return copy;
}
bool build_provider_equal(const struct build_provider *a, const struct build_provider *b) {
    return slice_equal(a->directory, b->directory) && slice_set_equal(a->inputs, b->inputs);
}
int build_provider_compare(const struct build_provider *a, const struct build_provider *b) {
    int order = slice_compare(a->directory, b->directory);
    return order ? order : slice_set_compare(a->inputs, b->inputs);
}
struct predicate_term predicate_term_clone(const struct predicate_term *x) {
    return *x;
}
bool predicate_term_equal(const struct predicate_term *a, const struct predicate_term *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PREDICATE_TERM_REQUEST_FIELD:
        return slice_equal(a->request_field.field, b->request_field.field);
    case PREDICATE_TERM_REPLY_FIELD:
        return slice_equal(a->reply_field.field, b->reply_field.field);
    case PREDICATE_TERM_INT_LIT:
        return a->int_lit.value == b->int_lit.value;
    case PREDICATE_TERM_STR_LIT:
        return slice_equal(a->str_lit.value, b->str_lit.value);
    case PREDICATE_TERM_BOOL_LIT:
        return a->bool_lit.value == b->bool_lit.value;
    default:
        return true;
    }
}
int predicate_term_compare(const struct predicate_term *a, const struct predicate_term *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PREDICATE_TERM_REQUEST_FIELD: {
        return slice_compare(a->request_field.field, b->request_field.field);
    }
    case PREDICATE_TERM_REPLY_FIELD: {
        return slice_compare(a->reply_field.field, b->reply_field.field);
    }
    case PREDICATE_TERM_INT_LIT: {
        return (a->int_lit.value > b->int_lit.value) - (a->int_lit.value < b->int_lit.value);
    }
    case PREDICATE_TERM_STR_LIT: {
        return slice_compare(a->str_lit.value, b->str_lit.value);
    }
    case PREDICATE_TERM_BOOL_LIT: {
        return (a->bool_lit.value > b->bool_lit.value) - (a->bool_lit.value < b->bool_lit.value);
    }
    default:
        return 0;
    }
}
struct response_predicate response_predicate_clone(const struct response_predicate *x) {
    return *x;
}
bool response_predicate_equal(const struct response_predicate *a, const struct response_predicate *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->operation, b->operation) && predicate_term_equal(&a->lhs, &b->lhs) && a->op == b->op && predicate_term_equal(&a->rhs, &b->rhs) && a->admission == b->admission;
}
int response_predicate_compare(const struct response_predicate *a, const struct response_predicate *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->operation, b->operation);
    if (!order) order = predicate_term_compare(&a->lhs, &b->lhs);
    if (!order) order = (a->op > b->op) - (a->op < b->op);
    if (!order) order = predicate_term_compare(&a->rhs, &b->rhs);
    return order ? order : (a->admission > b->admission) - (a->admission < b->admission);
}
struct resolved_term resolved_term_clone(const struct resolved_term *x) {
    return *x;
}
bool resolved_term_equal(const struct resolved_term *a, const struct resolved_term *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RESOLVED_TERM_JSON:
        return (a->json == b->json || (a->json && b->json && json_equal((*a->json), (*b->json))));
    case RESOLVED_TERM_INT:
        return a->int_ == b->int_;
    case RESOLVED_TERM_STR:
        return slice_equal(a->str, b->str);
    case RESOLVED_TERM_BOOL:
        return a->bool_ == b->bool_;
    default:
        return true;
    }
}
int resolved_term_compare(const struct resolved_term *a, const struct resolved_term *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RESOLVED_TERM_JSON: {
        return (!a->json || !b->json ? !!a->json - !!b->json : json_compare((*a->json), (*b->json)));
    }
    case RESOLVED_TERM_INT: {
        return (a->int_ > b->int_) - (a->int_ < b->int_);
    }
    case RESOLVED_TERM_STR: {
        return slice_compare(a->str, b->str);
    }
    case RESOLVED_TERM_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    default:
        return 0;
    }
}
struct declared_support_status declared_support_status_clone(const struct declared_support_status *x) {
    return *x;
}
bool declared_support_status_equal(const struct declared_support_status *a, const struct declared_support_status *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DECLARED_SUPPORT_STATUS_SUPPORTED:
        return slice_equal(a->supported.binding, b->supported.binding);
    case DECLARED_SUPPORT_STATUS_DECLARED_REFUSAL:
        return slice_equal(a->declared_refusal.reason, b->declared_refusal.reason);
    default:
        return true;
    }
}
int declared_support_status_compare(const struct declared_support_status *a, const struct declared_support_status *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DECLARED_SUPPORT_STATUS_SUPPORTED: {
        return slice_compare(a->supported.binding, b->supported.binding);
    }
    case DECLARED_SUPPORT_STATUS_DECLARED_REFUSAL: {
        return slice_compare(a->declared_refusal.reason, b->declared_refusal.reason);
    }
    default:
        return 0;
    }
}
struct support_row support_row_clone(const struct support_row *x) {
    struct support_row copy = *x;
    copy.predicates = support_predicate_list_clone(copy.predicates);
    return copy;
}
bool support_row_equal(const struct support_row *a, const struct support_row *b) {
    return slice_equal(a->package_id, b->package_id) && slice_equal(a->provider, b->provider) && slice_equal(a->slice, b->slice) && a->target == b->target && declared_support_status_equal(&a->status, &b->status) && slice_option_equal(a->min_os, b->min_os) && support_predicate_list_equal(a->predicates, b->predicates) && a->receipt_class == b->receipt_class && slice_equal(a->target_schema_digest, b->target_schema_digest);
}
int support_row_compare(const struct support_row *a, const struct support_row *b) {
    int order = slice_compare(a->package_id, b->package_id);
    if (!order) order = slice_compare(a->provider, b->provider);
    if (!order) order = slice_compare(a->slice, b->slice);
    if (!order) order = (a->target > b->target) - (a->target < b->target);
    if (!order) order = declared_support_status_compare(&a->status, &b->status);
    if (!order) order = slice_option_compare(a->min_os, b->min_os);
    if (!order) order = support_predicate_list_compare(a->predicates, b->predicates);
    if (!order) order = (a->receipt_class > b->receipt_class) - (a->receipt_class < b->receipt_class);
    return order ? order : slice_compare(a->target_schema_digest, b->target_schema_digest);
}
struct support_row_list support_row_list_clone(struct support_row_list x) {
    struct support_row_list copy = COPY(x);
    EACH (item, copy) *item = support_row_clone(item);
    return copy;
}
bool support_row_list_equal(struct support_row_list a, struct support_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(support_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int support_row_list_compare(struct support_row_list a, struct support_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = support_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_support_table host_support_table_clone(const struct host_support_table *x) {
    struct host_support_table copy = *x;
    copy.rows = support_row_list_clone(copy.rows);
    return copy;
}
bool host_support_table_equal(const struct host_support_table *a, const struct host_support_table *b) {
    return support_row_list_equal(a->rows, b->rows);
}
int host_support_table_compare(const struct host_support_table *a, const struct host_support_table *b) {
    return support_row_list_compare(a->rows, b->rows);
}
struct names_position_slice_list_pair names_position_slice_list_pair_clone(const struct names_position_slice_list_pair *x) {
    struct names_position_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool names_position_slice_list_pair_equal(const struct names_position_slice_list_pair *a, const struct names_position_slice_list_pair *b) {
    return names_position_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int names_position_slice_list_pair_compare(const struct names_position_slice_list_pair *a, const struct names_position_slice_list_pair *b) {
    int order = names_position_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct names_host_list names_host_list_clone(struct names_host_list x) {
    struct names_host_list copy = COPY(x);
    EACH (item, copy) *item = names_host_clone(item);
    return copy;
}
bool names_host_list_equal(struct names_host_list a, struct names_host_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(names_host_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int names_host_list_compare(struct names_host_list a, struct names_host_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = names_host_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct schema_error_list schema_error_list_clone(struct schema_error_list x) {
    struct schema_error_list copy = COPY(x);
    return copy;
}
bool schema_error_list_equal(struct schema_error_list a, struct schema_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(schema_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int schema_error_list_compare(struct schema_error_list a, struct schema_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = schema_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct names_position_list names_position_list_clone(struct names_position_list x) {
    struct names_position_list copy = COPY(x);
    return copy;
}
bool names_position_list_equal(struct names_position_list a, struct names_position_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(names_position_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int names_position_list_compare(struct names_position_list a, struct names_position_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = names_position_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct type_ref_ref_list type_ref_ref_list_clone(struct type_ref_ref_list x) {
    struct type_ref_ref_list copy = COPY(x);
    return copy;
}
bool type_ref_ref_list_equal(struct type_ref_ref_list a, struct type_ref_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && type_ref_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int type_ref_ref_list_compare(struct type_ref_ref_list a, struct type_ref_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : type_ref_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stream_decl_ref_slice_pair_list stream_decl_ref_slice_pair_list_clone(struct stream_decl_ref_slice_pair_list x) {
    struct stream_decl_ref_slice_pair_list copy = COPY(x);
    return copy;
}
bool stream_decl_ref_slice_pair_list_equal(struct stream_decl_ref_slice_pair_list a, struct stream_decl_ref_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stream_decl_ref_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int stream_decl_ref_slice_pair_list_compare(struct stream_decl_ref_slice_pair_list a, struct stream_decl_ref_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stream_decl_ref_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stream_decl_ref_slice_pair stream_decl_ref_slice_pair_clone(struct stream_decl_ref_slice_pair x) {
    return x;
}
bool stream_decl_ref_slice_pair_equal(struct stream_decl_ref_slice_pair a, struct stream_decl_ref_slice_pair b) {
    return (a.first == b.first || (a.first && b.first && stream_decl_equal(a.first, b.first))) && slice_equal(a.second, b.second);
}
int stream_decl_ref_slice_pair_compare(struct stream_decl_ref_slice_pair a, struct stream_decl_ref_slice_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : stream_decl_compare(a.first, b.first));
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_decl_source_pair_list slice_decl_source_pair_list_clone(struct slice_decl_source_pair_list x) {
    struct slice_decl_source_pair_list copy = COPY(x);
    return copy;
}
bool slice_decl_source_pair_list_equal(struct slice_decl_source_pair_list a, struct slice_decl_source_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_decl_source_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_decl_source_pair_list_compare(struct slice_decl_source_pair_list a, struct slice_decl_source_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_decl_source_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_decl_source_pair slice_decl_source_pair_clone(const struct slice_decl_source_pair *x) {
    return *x;
}
bool slice_decl_source_pair_equal(const struct slice_decl_source_pair *a, const struct slice_decl_source_pair *b) {
    return slice_equal(a->first, b->first) && decl_source_equal(&a->second, &b->second);
}
int slice_decl_source_pair_compare(const struct slice_decl_source_pair *a, const struct slice_decl_source_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : decl_source_compare(&a->second, &b->second);
}
struct slice_field_decl_list_slice_triple slice_field_decl_list_slice_triple_clone(const struct slice_field_decl_list_slice_triple *x) {
    struct slice_field_decl_list_slice_triple copy = *x;
    copy.second = field_decl_list_clone(copy.second);
    return copy;
}
bool slice_field_decl_list_slice_triple_equal(const struct slice_field_decl_list_slice_triple *a, const struct slice_field_decl_list_slice_triple *b) {
    return slice_equal(a->first, b->first) && field_decl_list_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int slice_field_decl_list_slice_triple_compare(const struct slice_field_decl_list_slice_triple *a, const struct slice_field_decl_list_slice_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = field_decl_list_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct local_interface_use_decl_list_pair local_interface_use_decl_list_pair_clone(const struct local_interface_use_decl_list_pair *x) {
    struct local_interface_use_decl_list_pair copy = *x;
    copy.first = local_interface_clone(&copy.first);
    copy.second = use_decl_list_clone(copy.second);
    return copy;
}
bool local_interface_use_decl_list_pair_equal(const struct local_interface_use_decl_list_pair *a, const struct local_interface_use_decl_list_pair *b) {
    return local_interface_equal(&a->first, &b->first) && use_decl_list_equal(a->second, b->second);
}
int local_interface_use_decl_list_pair_compare(const struct local_interface_use_decl_list_pair *a, const struct local_interface_use_decl_list_pair *b) {
    int order = local_interface_compare(&a->first, &b->first);
    return order ? order : use_decl_list_compare(a->second, b->second);
}
struct standard_view_x2 standard_view_x2_clone(const struct standard_view_x2 *x) {
    return *x;
}
bool standard_view_x2_equal(const struct standard_view_x2 *a, const struct standard_view_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(standard_view_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int standard_view_x2_compare(const struct standard_view_x2 *a, const struct standard_view_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = standard_view_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct resolved_term_option resolved_term_option_clone(struct resolved_term_option x) {
    return x;
}
bool resolved_term_option_equal(struct resolved_term_option a, struct resolved_term_option b) {
    return a.some == b.some && (!a.some || resolved_term_equal(&a.value, &b.value));
}
int resolved_term_option_compare(struct resolved_term_option a, struct resolved_term_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return resolved_term_compare(&a.value, &b.value);
}
struct resource_key_set resource_key_set_clone(struct resource_key_set x) {
    struct resource_key_set copy = COPY(x);
    return copy;
}
bool resource_key_set_equal(struct resource_key_set a, struct resource_key_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_key_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resource_key_set_compare(struct resource_key_set a, struct resource_key_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_key_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct local_interface_slice_list_pair local_interface_slice_list_pair_clone(const struct local_interface_slice_list_pair *x) {
    struct local_interface_slice_list_pair copy = *x;
    copy.first = local_interface_clone(&copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool local_interface_slice_list_pair_equal(const struct local_interface_slice_list_pair *a, const struct local_interface_slice_list_pair *b) {
    return local_interface_equal(&a->first, &b->first) && slice_list_equal(a->second, b->second);
}
int local_interface_slice_list_pair_compare(const struct local_interface_slice_list_pair *a, const struct local_interface_slice_list_pair *b) {
    int order = local_interface_compare(&a->first, &b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct modules_target_x7 modules_target_x7_clone(const struct modules_target_x7 *x) {
    return *x;
}
bool modules_target_x7_equal(const struct modules_target_x7 *a, const struct modules_target_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int modules_target_x7_compare(const struct modules_target_x7 *a, const struct modules_target_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct module_schema_ref_list module_schema_ref_list_clone(struct module_schema_ref_list x) {
    struct module_schema_ref_list copy = COPY(x);
    return copy;
}
bool module_schema_ref_list_equal(struct module_schema_ref_list a, struct module_schema_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && module_schema_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int module_schema_ref_list_compare(struct module_schema_ref_list a, struct module_schema_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : module_schema_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_key_shared_list resource_key_shared_list_clone(struct resource_key_shared_list x) {
    struct resource_key_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool resource_key_shared_list_equal(struct resource_key_shared_list a, struct resource_key_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && resource_key_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int resource_key_shared_list_compare(struct resource_key_shared_list a, struct resource_key_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : resource_key_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_key_coordinator_policy_map resource_key_coordinator_policy_map_clone(struct resource_key_coordinator_policy_map x) {
    struct resource_key_coordinator_policy_map copy = COPY(x);
    return copy;
}
bool resource_key_coordinator_policy_map_equal(struct resource_key_coordinator_policy_map a, struct resource_key_coordinator_policy_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_key_equal(&a.at[i].key, &b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int resource_key_coordinator_policy_map_compare(struct resource_key_coordinator_policy_map a, struct resource_key_coordinator_policy_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_key_u64_set_map resource_key_u64_set_map_clone(struct resource_key_u64_set_map x) {
    struct resource_key_u64_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u64_set_clone(item->value);
    }
    return copy;
}
bool resource_key_u64_set_map_equal(struct resource_key_u64_set_map a, struct resource_key_u64_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_key_equal(&a.at[i].key, &b.at[i].key) && u64_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int resource_key_u64_set_map_compare(struct resource_key_u64_set_map a, struct resource_key_u64_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = u64_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_key_shared_u64_map resource_key_shared_u64_map_clone(struct resource_key_shared_u64_map x) {
    struct resource_key_shared_u64_map copy = COPY(x);
    EACH (item, copy) {
        item->key = SHARE(item->key);
    }
    return copy;
}
bool resource_key_shared_u64_map_equal(struct resource_key_shared_u64_map a, struct resource_key_shared_u64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i].key == b.at[i].key || (a.at[i].key && b.at[i].key && resource_key_equal(a.at[i].key, b.at[i].key))) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int resource_key_shared_u64_map_compare(struct resource_key_shared_u64_map a, struct resource_key_shared_u64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i].key || !b.at[i].key ? !!a.at[i].key - !!b.at[i].key : resource_key_compare(a.at[i].key, b.at[i].key));
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_module_schema_map slice_module_schema_map_clone(struct slice_module_schema_map x) {
    struct slice_module_schema_map copy = COPY(x);
    EACH (item, copy) {
        item->value = module_schema_clone(&item->value);
    }
    return copy;
}
bool slice_module_schema_map_equal(struct slice_module_schema_map a, struct slice_module_schema_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && module_schema_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_module_schema_map_compare(struct slice_module_schema_map a, struct slice_module_schema_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = module_schema_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_response_predicate_list_map_map slice_slice_response_predicate_list_map_map_clone(struct slice_slice_response_predicate_list_map_map x) {
    struct slice_slice_response_predicate_list_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_response_predicate_list_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_response_predicate_list_map_map_equal(struct slice_slice_response_predicate_list_map_map a, struct slice_slice_response_predicate_list_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_response_predicate_list_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_response_predicate_list_map_map_compare(struct slice_slice_response_predicate_list_map_map a, struct slice_slice_response_predicate_list_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_response_predicate_list_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_response_predicate_list_map slice_response_predicate_list_map_clone(struct slice_response_predicate_list_map x) {
    struct slice_response_predicate_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = response_predicate_list_clone(item->value);
    }
    return copy;
}
bool slice_response_predicate_list_map_equal(struct slice_response_predicate_list_map a, struct slice_response_predicate_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && response_predicate_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_response_predicate_list_map_compare(struct slice_response_predicate_list_map a, struct slice_response_predicate_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = response_predicate_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct response_predicate_list response_predicate_list_clone(struct response_predicate_list x) {
    struct response_predicate_list copy = COPY(x);
    return copy;
}
bool response_predicate_list_equal(struct response_predicate_list a, struct response_predicate_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(response_predicate_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int response_predicate_list_compare(struct response_predicate_list a, struct response_predicate_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = response_predicate_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_schema_list module_schema_list_clone(struct module_schema_list x) {
    struct module_schema_list copy = COPY(x);
    EACH (item, copy) *item = module_schema_clone(item);
    return copy;
}
bool module_schema_list_equal(struct module_schema_list a, struct module_schema_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(module_schema_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int module_schema_list_compare(struct module_schema_list a, struct module_schema_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = module_schema_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_decl_x2 field_decl_x2_clone(const struct field_decl_x2 *x) {
    struct field_decl_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = field_decl_clone(&copy.at[i]);
    return copy;
}
bool field_decl_x2_equal(const struct field_decl_x2 *a, const struct field_decl_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(field_decl_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int field_decl_x2_compare(const struct field_decl_x2 *a, const struct field_decl_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = field_decl_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct level_syntax_span_option_pair level_syntax_span_option_pair_clone(const struct level_syntax_span_option_pair *x) {
    return *x;
}
bool level_syntax_span_option_pair_equal(const struct level_syntax_span_option_pair *a, const struct level_syntax_span_option_pair *b) {
    return a->first == b->first && syntax_span_option_equal(a->second, b->second);
}
int level_syntax_span_option_pair_compare(const struct level_syntax_span_option_pair *a, const struct level_syntax_span_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : syntax_span_option_compare(a->second, b->second);
}
struct standard_view_list standard_view_list_clone(struct standard_view_list x) {
    struct standard_view_list copy = COPY(x);
    return copy;
}
bool standard_view_list_equal(struct standard_view_list a, struct standard_view_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(standard_view_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int standard_view_list_compare(struct standard_view_list a, struct standard_view_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = standard_view_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int resource_key_order(const void *a, const void *b) {
    return resource_key_compare(&(*(const struct resource_key *)a), &(*(const struct resource_key *)b));
}
int resource_key_shared_order(const void *a, const void *b) {
    return (!(*(struct resource_key * const *)a) || !(*(struct resource_key * const *)b) ? !!(*(struct resource_key * const *)a) - !!(*(struct resource_key * const *)b) : resource_key_compare(&(*(*(struct resource_key * const *)a)), &(*(*(struct resource_key * const *)b))));
}
