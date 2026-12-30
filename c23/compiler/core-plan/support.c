// Copies, equality and order of the types of core-plan.h.
#include "core-plan.h"

struct legacy_rgba8 legacy_rgba8_clone(struct legacy_rgba8 x) {
    return x;
}
bool legacy_rgba8_equal(struct legacy_rgba8 a, struct legacy_rgba8 b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
int legacy_rgba8_compare(struct legacy_rgba8 a, struct legacy_rgba8 b) {
    int order = (a.r > b.r) - (a.r < b.r);
    if (!order) order = (a.g > b.g) - (a.g < b.g);
    if (!order) order = (a.b > b.b) - (a.b < b.b);
    return order ? order : (a.a > b.a) - (a.a < b.a);
}
struct arg arg_clone(struct arg x) {
    return x;
}
bool arg_equal(struct arg a, struct arg b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ARG_NUM:
        return a.num == b.num;
    case ARG_PCT:
        return a.pct == b.pct;
    case ARG_ANGLE:
        return a.angle == b.angle;
    default:
        return true;
    }
}
int arg_compare(struct arg a, struct arg b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ARG_NUM: {
        return (a.num > b.num) - (a.num < b.num);
    }
    case ARG_PCT: {
        return (a.pct > b.pct) - (a.pct < b.pct);
    }
    case ARG_ANGLE: {
        return (a.angle > b.angle) - (a.angle < b.angle);
    }
    default:
        return 0;
    }
}
struct admission_site admission_site_clone(struct admission_site x) {
    return x;
}
bool admission_site_equal(struct admission_site a, struct admission_site b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ADMISSION_SITE_NODE:
        return a.node == b.node;
    case ADMISSION_SITE_HANDLER:
        return a.handler.first == b.handler.first && a.handler.second == b.handler.second;
    case ADMISSION_SITE_MODULE_SOURCE:
        return str_id_equal(a.module_source, b.module_source);
    case ADMISSION_SITE_SEND:
        return str_id_equal(a.send, b.send);
    case ADMISSION_SITE_BINDING:
        return a.binding == b.binding;
    case ADMISSION_SITE_NODE_BINDING:
        return a.node_binding.first == b.node_binding.first && a.node_binding.second == b.node_binding.second;
    case ADMISSION_SITE_RESOURCE:
        return a.resource == b.resource;
    default:
        return true;
    }
}
int admission_site_compare(struct admission_site a, struct admission_site b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ADMISSION_SITE_NODE: {
        return (a.node > b.node) - (a.node < b.node);
    }
    case ADMISSION_SITE_HANDLER: {
        int order = (a.handler.first > b.handler.first) - (a.handler.first < b.handler.first);
        return order ? order : (a.handler.second > b.handler.second) - (a.handler.second < b.handler.second);
    }
    case ADMISSION_SITE_MODULE_SOURCE: {
        return str_id_compare(a.module_source, b.module_source);
    }
    case ADMISSION_SITE_SEND: {
        return str_id_compare(a.send, b.send);
    }
    case ADMISSION_SITE_BINDING: {
        return (a.binding > b.binding) - (a.binding < b.binding);
    }
    case ADMISSION_SITE_NODE_BINDING: {
        int order = (a.node_binding.first > b.node_binding.first) - (a.node_binding.first < b.node_binding.first);
        return order ? order : (a.node_binding.second > b.node_binding.second) - (a.node_binding.second < b.node_binding.second);
    }
    case ADMISSION_SITE_RESOURCE: {
        return (a.resource > b.resource) - (a.resource < b.resource);
    }
    default:
        return 0;
    }
}
struct atom_room atom_room_clone(const struct atom_room *x) {
    return *x;
}
bool atom_room_equal(const struct atom_room *a, const struct atom_room *b) {
    return f32_x2_option_equal(a->padding, b->padding) && f32_x2_option_equal(a->icon, b->icon) && f32_x2_option_equal(a->gap, b->gap) && a->border == b->border;
}
int atom_room_compare(const struct atom_room *a, const struct atom_room *b) {
    int order = f32_x2_option_compare(a->padding, b->padding);
    if (!order) order = f32_x2_option_compare(a->icon, b->icon);
    if (!order) order = f32_x2_option_compare(a->gap, b->gap);
    return order ? order : (a->border > b->border) - (a->border < b->border);
}
struct atom_paint atom_paint_clone(const struct atom_paint *x) {
    return *x;
}
bool atom_paint_equal(const struct atom_paint *a, const struct atom_paint *b) {
    return u32_x2_option_equal(a->ink, b->ink) && u32_x2_option_equal(a->fill, b->fill) && u32_x2_option_equal(a->border, b->border) && f32_option_equal(a->radius, b->radius) && a->underline == b->underline;
}
int atom_paint_compare(const struct atom_paint *a, const struct atom_paint *b) {
    int order = u32_x2_option_compare(a->ink, b->ink);
    if (!order) order = u32_x2_option_compare(a->fill, b->fill);
    if (!order) order = u32_x2_option_compare(a->border, b->border);
    if (!order) order = f32_option_compare(a->radius, b->radius);
    return order ? order : (a->underline > b->underline) - (a->underline < b->underline);
}
struct atom_link atom_link_clone(const struct atom_link *x) {
    return *x;
}
bool atom_link_equal(const struct atom_link *a, const struct atom_link *b) {
    return a->room == b->room && a->paint == b->paint && a->colour == b->colour;
}
int atom_link_compare(const struct atom_link *a, const struct atom_link *b) {
    int order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct lenient lenient_clone(const struct lenient *x) {
    return *x;
}
bool lenient_equal(const struct lenient *a, const struct lenient *b) {
    return (a->columns == b->columns || (a->columns && b->columns && column_link_equal(a->columns, b->columns))) && a->style == b->style && a->bound == b->bound;
}
int lenient_compare(const struct lenient *a, const struct lenient *b) {
    int order = (!a->columns || !b->columns ? !!a->columns - !!b->columns : column_link_compare(a->columns, b->columns));
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    return order ? order : 0;
}
struct metric_reader metric_reader_clone(struct metric_reader x) {
    return x;
}
bool metric_reader_equal(struct metric_reader a, struct metric_reader b) {
    return a.call == b.call;
}
int metric_reader_compare(struct metric_reader a, struct metric_reader b) {
    return 0;
}
struct metric_reader_metrics_column_pair metric_reader_metrics_column_pair_clone(struct metric_reader_metrics_column_pair x) {
    return x;
}
bool metric_reader_metrics_column_pair_equal(struct metric_reader_metrics_column_pair a, struct metric_reader_metrics_column_pair b) {
    return metric_reader_equal(a.first, b.first) && a.second == b.second;
}
int metric_reader_metrics_column_pair_compare(struct metric_reader_metrics_column_pair a, struct metric_reader_metrics_column_pair b) {
    int order = metric_reader_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct metric_reader_metrics_column_pair_option metric_reader_metrics_column_pair_option_clone(struct metric_reader_metrics_column_pair_option x) {
    return x;
}
bool metric_reader_metrics_column_pair_option_equal(struct metric_reader_metrics_column_pair_option a, struct metric_reader_metrics_column_pair_option b) {
    return a.some == b.some && (!a.some || metric_reader_metrics_column_pair_equal(a.value, b.value));
}
int metric_reader_metrics_column_pair_option_compare(struct metric_reader_metrics_column_pair_option a, struct metric_reader_metrics_column_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return metric_reader_metrics_column_pair_compare(a.value, b.value);
}
struct core_plan_paint_op_option_list_option_x30_box_option core_plan_paint_op_option_list_option_x30_box_option_clone(struct core_plan_paint_op_option_list_option_x30_box_option x) {
    struct core_plan_paint_op_option_list_option_x30_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(core_plan_paint_op_option_list_option_x30_clone(copy.value)) : nullptr;
    return copy;
}
bool core_plan_paint_op_option_list_option_x30_box_option_equal(struct core_plan_paint_op_option_list_option_x30_box_option a, struct core_plan_paint_op_option_list_option_x30_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && core_plan_paint_op_option_list_option_x30_equal(a.value, b.value))));
}
int core_plan_paint_op_option_list_option_x30_box_option_compare(struct core_plan_paint_op_option_list_option_x30_box_option a, struct core_plan_paint_op_option_list_option_x30_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : core_plan_paint_op_option_list_option_x30_compare(a.value, b.value));
}
struct filled filled_clone(const struct filled *x) {
    struct filled copy = *x;
    copy.values = u64_list_clone(copy.values);
    copy.held = u32_list_clone(copy.held);
    return copy;
}
bool filled_equal(const struct filled *a, const struct filled *b) {
    return u64_list_equal(a->values, b->values) && u32_list_equal(a->held, b->held);
}
int filled_compare(const struct filled *a, const struct filled *b) {
    int order = u64_list_compare(a->values, b->values);
    return order ? order : u32_list_compare(a->held, b->held);
}
struct op_slab op_slab_clone(const struct op_slab *x) {
    struct op_slab copy = *x;
    copy.chunks = core_plan_paint_op_option_list_option_x30_box_option_clone(copy.chunks);
    copy.dials = filled_clone(&copy.dials);
    return copy;
}
bool op_slab_equal(const struct op_slab *a, const struct op_slab *b) {
    return core_plan_paint_op_option_list_option_x30_box_option_equal(a->chunks, b->chunks) && a->len == b->len && filled_equal(&a->dials, &b->dials);
}
int op_slab_compare(const struct op_slab *a, const struct op_slab *b) {
    int order = core_plan_paint_op_option_list_option_x30_box_option_compare(a->chunks, b->chunks);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : filled_compare(&a->dials, &b->dials);
}
struct preview_filters_box_option preview_filters_box_option_clone(struct preview_filters_box_option x) {
    struct preview_filters_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(preview_filters_clone(copy.value)) : nullptr;
    return copy;
}
bool preview_filters_box_option_equal(struct preview_filters_box_option a, struct preview_filters_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && preview_filters_equal(a.value, b.value))));
}
int preview_filters_box_option_compare(struct preview_filters_box_option a, struct preview_filters_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : preview_filters_compare(a.value, b.value));
}
struct paint_source_list paint_source_list_clone(struct paint_source_list x) {
    struct paint_source_list copy = COPY(x);
    return copy;
}
bool paint_source_list_equal(struct paint_source_list a, struct paint_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paint_source_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int paint_source_list_compare(struct paint_source_list a, struct paint_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paint_source_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_paint_source_pair_list u16_paint_source_pair_list_clone(struct u16_paint_source_pair_list x) {
    struct u16_paint_source_pair_list copy = COPY(x);
    return copy;
}
bool u16_paint_source_pair_list_equal(struct u16_paint_source_pair_list a, struct u16_paint_source_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_paint_source_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_paint_source_pair_list_compare(struct u16_paint_source_pair_list a, struct u16_paint_source_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_paint_source_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_bool_u32_u32_tuple_paint_source_option_map u16_bool_u32_u32_tuple_paint_source_option_map_clone(struct u16_bool_u32_u32_tuple_paint_source_option_map x) {
    struct u16_bool_u32_u32_tuple_paint_source_option_map copy = COPY(x);
    return copy;
}
bool u16_bool_u32_u32_tuple_paint_source_option_map_equal(struct u16_bool_u32_u32_tuple_paint_source_option_map a, struct u16_bool_u32_u32_tuple_paint_source_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_bool_u32_u32_tuple_equal(a.at[i].key, b.at[i].key) && paint_source_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u16_bool_u32_u32_tuple_paint_source_option_map_compare(struct u16_bool_u32_u32_tuple_paint_source_option_map a, struct u16_bool_u32_u32_tuple_paint_source_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_bool_u32_u32_tuple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = paint_source_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct choice_choices_list choice_choices_list_clone(struct choice_choices_list x) {
    struct choice_choices_list copy = COPY(x);
    return copy;
}
bool choice_choices_list_equal(struct choice_choices_list a, struct choice_choices_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(choice_choices_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int choice_choices_list_compare(struct choice_choices_list a, struct choice_choices_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = choice_choices_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct choice_keys choice_keys_clone(const struct choice_keys *x) {
    struct choice_keys copy = *x;
    copy.numbers = u64_u32_pair_list_clone(copy.numbers);
    copy.strings = u32_u32_pair_list_clone(copy.strings);
    return copy;
}
bool choice_keys_equal(const struct choice_keys *a, const struct choice_keys *b) {
    return u64_u32_pair_list_equal(a->numbers, b->numbers) && u32_u32_pair_list_equal(a->strings, b->strings) && slice_equal(a->text, b->text);
}
int choice_keys_compare(const struct choice_keys *a, const struct choice_keys *b) {
    int order = u64_u32_pair_list_compare(a->numbers, b->numbers);
    if (!order) order = u32_u32_pair_list_compare(a->strings, b->strings);
    return order ? order : slice_compare(a->text, b->text);
}
struct paint_cache paint_cache_clone(const struct paint_cache *x) {
    struct paint_cache copy = *x;
    copy.pages = u64_x256_box_list_clone(copy.pages);
    copy.sources = paint_source_list_clone(copy.sources);
    copy.winners = u16_paint_source_pair_list_clone(copy.winners);
    copy.resolved = u16_bool_u32_u32_tuple_paint_source_option_map_clone(copy.resolved);
    copy.choices = choice_choices_list_clone(copy.choices);
    copy.keys = choice_keys_clone(&copy.keys);
    copy.dynamic_bindings = u32_u16_pair_bindings_row_map_clone(copy.dynamic_bindings);
    copy.dynamic_scalars = u16_bool_u64_option_triple_u32_map_clone(copy.dynamic_scalars);
    copy.dynamic_strings = u16_bool_pair_slice_u32_map_map_clone(copy.dynamic_strings);
    return copy;
}
bool paint_cache_equal(const struct paint_cache *a, const struct paint_cache *b) {
    return u64_x256_box_list_equal(a->pages, b->pages) && paint_source_list_equal(a->sources, b->sources) && u16_paint_source_pair_list_equal(a->winners, b->winners) && u16_bool_u32_u32_tuple_paint_source_option_map_equal(a->resolved, b->resolved) && choice_choices_list_equal(a->choices, b->choices) && choice_keys_equal(&a->keys, &b->keys) && u32_u16_pair_bindings_row_map_equal(a->dynamic_bindings, b->dynamic_bindings) && u16_bool_u64_option_triple_u32_map_equal(a->dynamic_scalars, b->dynamic_scalars) && u16_bool_pair_slice_u32_map_map_equal(a->dynamic_strings, b->dynamic_strings);
}
int paint_cache_compare(const struct paint_cache *a, const struct paint_cache *b) {
    int order = u64_x256_box_list_compare(a->pages, b->pages);
    if (!order) order = paint_source_list_compare(a->sources, b->sources);
    if (!order) order = u16_paint_source_pair_list_compare(a->winners, b->winners);
    if (!order) order = u16_bool_u32_u32_tuple_paint_source_option_map_compare(a->resolved, b->resolved);
    if (!order) order = choice_choices_list_compare(a->choices, b->choices);
    if (!order) order = choice_keys_compare(&a->keys, &b->keys);
    if (!order) order = u32_u16_pair_bindings_row_map_compare(a->dynamic_bindings, b->dynamic_bindings);
    if (!order) order = u16_bool_u64_option_triple_u32_map_compare(a->dynamic_scalars, b->dynamic_scalars);
    return order ? order : u16_bool_pair_slice_u32_map_map_compare(a->dynamic_strings, b->dynamic_strings);
}
struct paint_rows paint_rows_clone(const struct paint_rows *x) {
    struct paint_rows copy = *x;
    copy.ops = op_slab_clone(&copy.ops);
    copy.dynamic_ops = op_slab_clone(&copy.dynamic_ops);
#if !EXACT_CORE_PRODUCT
    copy.filters = preview_filters_box_option_clone(copy.filters);
#endif
    copy.cache = paint_cache_clone(&copy.cache);
    return copy;
}
bool paint_rows_equal(const struct paint_rows *a, const struct paint_rows *b) {
    return a->link_body == b->link_body
        && a->parse == b->parse
        && metric_reader_metrics_column_pair_option_equal(a->metric, b->metric)
        && a->scoped == b->scoped
        && a->has_corner == b->has_corner
        && a->mounted == b->mounted
        && a->dynamic == b->dynamic
        && str_id_option_equal(a->accent, b->accent)
        && op_slab_equal(&a->ops, &b->ops)
        && op_slab_equal(&a->dynamic_ops, &b->dynamic_ops)
#if !EXACT_CORE_PRODUCT
        && preview_filters_box_option_equal(a->filters, b->filters)
#endif
        && paint_cache_equal(&a->cache, &b->cache)
        && a->prepare_node == b->prepare_node
        && a->reads_body_cold == b->reads_body_cold
        && a->read == b->read;
}
int paint_rows_compare(const struct paint_rows *a, const struct paint_rows *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = metric_reader_metrics_column_pair_option_compare(a->metric, b->metric);
    if (!order) order = (a->scoped > b->scoped) - (a->scoped < b->scoped);
    if (!order) order = (a->has_corner > b->has_corner) - (a->has_corner < b->has_corner);
    if (!order) order = (a->mounted > b->mounted) - (a->mounted < b->mounted);
    if (!order) order = (a->dynamic > b->dynamic) - (a->dynamic < b->dynamic);
    if (!order) order = str_id_option_compare(a->accent, b->accent);
    if (!order) order = op_slab_compare(&a->ops, &b->ops);
    if (!order) order = op_slab_compare(&a->dynamic_ops, &b->dynamic_ops);
#if !EXACT_CORE_PRODUCT
    if (!order) order = preview_filters_box_option_compare(a->filters, b->filters);
#endif
    if (!order) order = paint_cache_compare(&a->cache, &b->cache);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order;
}
struct paint_rows_option paint_rows_option_clone(struct paint_rows_option x) {
    struct paint_rows_option copy = x;
    if (copy.some) copy.value = paint_rows_clone(&copy.value);
    return copy;
}
bool paint_rows_option_equal(struct paint_rows_option a, struct paint_rows_option b) {
    return a.some == b.some && (!a.some || paint_rows_equal(&a.value, &b.value));
}
int paint_rows_option_compare(struct paint_rows_option a, struct paint_rows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_rows_compare(&a.value, &b.value);
}
struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_clone(const struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple *x) {
    return *x;
}
bool style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_equal(const struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple *a, const struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple *b) {
    return (a->first == b->first || (a->first && b->first && style_unit_equal(a->first, b->first))) && schedule_interval_u32_option_equal(a->second, b->second) && a->third == b->third && metrics_column_option_equal(a->fourth, b->fourth);
}
int style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_compare(const struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple *a, const struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : style_unit_compare(a->first, b->first));
    if (!order) order = schedule_interval_u32_option_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : metrics_column_option_compare(a->fourth, b->fourth);
}
struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option_clone(struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option x) {
    return x;
}
bool style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option_equal(struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option a, struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option b) {
    return a.some == b.some && (!a.some || style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_equal(&a.value, &b.value));
}
int style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option_compare(struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option a, struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_compare(&a.value, &b.value);
}
struct baked_mounted baked_mounted_clone(const struct baked_mounted *x) {
    struct baked_mounted copy = *x;
    copy.plan = SHARE(copy.plan);
    copy.paint = paint_rows_option_clone(copy.paint);
    return copy;
}
bool baked_mounted_equal(const struct baked_mounted *a, const struct baked_mounted *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
#if !EXACT_CORE_PRODUCT
        && a->fixed == b->fixed
#endif
        && paint_rows_option_equal(a->paint, b->paint)
        && a->sheet_headers == b->sheet_headers
        && a->values == b->values
        && style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option_equal(a->dynamic, b->dynamic);
}
int baked_mounted_compare(const struct baked_mounted *a, const struct baked_mounted *b) {
    int order = 0;
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
#if !EXACT_CORE_PRODUCT
    if (!order) order = (a->fixed > b->fixed) - (a->fixed < b->fixed);
#endif
    if (!order) order = paint_rows_option_compare(a->paint, b->paint);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option_compare(a->dynamic, b->dynamic);
    return order;
}
struct baked_values baked_values_clone(const struct baked_values *x) {
    struct baked_values copy = *x;
    copy.numbers = style_prop_id_bool_u64_triple_value_style_value_map_clone(copy.numbers);
    copy.strings = style_prop_id_bool_pair_slice_value_style_value_map_map_clone(copy.strings);
    copy.clears = style_prop_id_bool_pair_slice_set_map_clone(copy.clears);
    return copy;
}
bool baked_values_equal(const struct baked_values *a, const struct baked_values *b) {
    return style_prop_id_bool_u64_triple_value_style_value_map_equal(a->numbers, b->numbers) && style_prop_id_bool_pair_slice_value_style_value_map_map_equal(a->strings, b->strings) && style_prop_id_bool_pair_slice_set_map_equal(a->clears, b->clears);
}
int baked_values_compare(const struct baked_values *a, const struct baked_values *b) {
    int order = style_prop_id_bool_u64_triple_value_style_value_map_compare(a->numbers, b->numbers);
    if (!order) order = style_prop_id_bool_pair_slice_value_style_value_map_map_compare(a->strings, b->strings);
    return order ? order : style_prop_id_bool_pair_slice_set_map_compare(a->clears, b->clears);
}
struct code_scan code_scan_clone(const struct code_scan *x) {
    return *x;
}
bool code_scan_equal(const struct code_scan *a, const struct code_scan *b) {
    (void)a;
    (void)b;
    return true;
}
int code_scan_compare(const struct code_scan *a, const struct code_scan *b) {
    (void)a;
    (void)b;
    return 0;
}
struct clipboard_site clipboard_site_clone(const struct clipboard_site *x) {
    return *x;
}
bool clipboard_site_equal(const struct clipboard_site *a, const struct clipboard_site *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CLIPBOARD_SITE_MODULE:
        return (a->module == b->module || (a->module && b->module && modules_row_equal(a->module, b->module)));
    case CLIPBOARD_SITE_COMMAND:
        return slice_equal(a->command, b->command);
    default:
        return true;
    }
}
int clipboard_site_compare(const struct clipboard_site *a, const struct clipboard_site *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CLIPBOARD_SITE_MODULE: {
        return (!a->module || !b->module ? !!a->module - !!b->module : modules_row_compare(a->module, b->module));
    }
    case CLIPBOARD_SITE_COMMAND: {
        return slice_compare(a->command, b->command);
    }
    default:
        return 0;
    }
}
struct code_value code_value_clone(struct code_value x) {
    return x;
}
bool code_value_equal(struct code_value a, struct code_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CODE_VALUE_BOOL:
        return a.bool_ == b.bool_;
    case CODE_VALUE_NUMBER:
        return a.number == b.number;
    case CODE_VALUE_STR:
        return str_id_equal(a.str, b.str);
    default:
        return true;
    }
}
int code_value_compare(struct code_value a, struct code_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CODE_VALUE_BOOL: {
        return (a.bool_ > b.bool_) - (a.bool_ < b.bool_);
    }
    case CODE_VALUE_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case CODE_VALUE_STR: {
        return str_id_compare(a.str, b.str);
    }
    default:
        return 0;
    }
}
struct expression_error expression_error_clone(const struct expression_error *x) {
    return *x;
}
bool expression_error_equal(const struct expression_error *a, const struct expression_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EXPRESSION_ERROR_OPCODE:
        return a->opcode == b->opcode;
    default:
        return true;
    }
}
int expression_error_compare(const struct expression_error *a, const struct expression_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EXPRESSION_ERROR_OPCODE: {
        return (a->opcode > b->opcode) - (a->opcode < b->opcode);
    }
    default:
        return 0;
    }
}
struct code_template code_template_clone(const struct code_template *x) {
    struct code_template copy = *x;
    copy.locals = plan_value_list_clone(copy.locals);
    copy.stack = plan_value_list_clone(copy.stack);
    return copy;
}
bool code_template_equal(const struct code_template *a, const struct code_template *b) {
    return plan_value_list_equal(a->locals, b->locals) && plan_value_list_equal(a->stack, b->stack) && a->joined == b->joined;
}
int code_template_compare(const struct code_template *a, const struct code_template *b) {
    int order = plan_value_list_compare(a->locals, b->locals);
    if (!order) order = plan_value_list_compare(a->stack, b->stack);
    return order ? order : (a->joined > b->joined) - (a->joined < b->joined);
}
struct writers writers_clone(const struct writers *x) {
    struct writers copy = *x;
    copy.targets = u32_list_clone(copy.targets);
    copy.seen = u32_u32_pair_set_clone(copy.seen);
    return copy;
}
bool writers_equal(const struct writers *a, const struct writers *b) {
    return u32_list_equal(a->targets, b->targets) && u32_u32_pair_set_equal(a->seen, b->seen);
}
int writers_compare(const struct writers *a, const struct writers *b) {
    int order = u32_list_compare(a->targets, b->targets);
    return order ? order : u32_u32_pair_set_compare(a->seen, b->seen);
}
struct heights_reads heights_reads_clone(const struct heights_reads *x) {
    struct heights_reads copy = *x;
    copy.cache = bool_u32_pair_plan_value_bool_pair_list_shared_map_clone(copy.cache);
    copy.active = bool_u32_pair_set_clone(copy.active);
    return copy;
}
bool heights_reads_equal(const struct heights_reads *a, const struct heights_reads *b) {
    return a->remaining == b->remaining && a->partial == b->partial && a->cycles == b->cycles && bool_u32_pair_plan_value_bool_pair_list_shared_map_equal(a->cache, b->cache) && bool_u32_pair_set_equal(a->active, b->active);
}
int heights_reads_compare(const struct heights_reads *a, const struct heights_reads *b) {
    int order = (a->remaining > b->remaining) - (a->remaining < b->remaining);
    if (!order) order = (a->partial > b->partial) - (a->partial < b->partial);
    if (!order) order = (a->cycles > b->cycles) - (a->cycles < b->cycles);
    if (!order) order = bool_u32_pair_plan_value_bool_pair_list_shared_map_compare(a->cache, b->cache);
    return order ? order : bool_u32_pair_set_compare(a->active, b->active);
}
struct core_plan_heights_input core_plan_heights_input_clone(const struct core_plan_heights_input *x) {
    struct core_plan_heights_input copy = *x;
    switch (copy.kind) {
    case CORE_PLAN_HEIGHTS_INPUT_VALUES:
        copy.values = SHARE(copy.values);
        break;
    default:
        break;
    }
    return copy;
}
bool core_plan_heights_input_equal(const struct core_plan_heights_input *a, const struct core_plan_heights_input *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_PLAN_HEIGHTS_INPUT_LOAD:
        return a->load.first == b->load.first && a->load.second == b->load.second;
    case CORE_PLAN_HEIGHTS_INPUT_VALUES:
        return (a->values == b->values || (a->values && b->values && plan_value_bool_pair_list_equal((*a->values), (*b->values))));
    default:
        return true;
    }
}
int core_plan_heights_input_compare(const struct core_plan_heights_input *a, const struct core_plan_heights_input *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_PLAN_HEIGHTS_INPUT_LOAD: {
        int order = (a->load.first > b->load.first) - (a->load.first < b->load.first);
        return order ? order : (a->load.second > b->load.second) - (a->load.second < b->load.second);
    }
    case CORE_PLAN_HEIGHTS_INPUT_VALUES: {
        return (!a->values || !b->values ? !!a->values - !!b->values : plan_value_bool_pair_list_compare((*a->values), (*b->values)));
    }
    default:
        return 0;
    }
}
struct core_plan_heights_input_list core_plan_heights_input_list_clone(struct core_plan_heights_input_list x) {
    struct core_plan_heights_input_list copy = COPY(x);
    EACH (item, copy) *item = core_plan_heights_input_clone(item);
    return copy;
}
bool core_plan_heights_input_list_equal(struct core_plan_heights_input_list a, struct core_plan_heights_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_plan_heights_input_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_plan_heights_input_list_compare(struct core_plan_heights_input_list a, struct core_plan_heights_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_plan_heights_input_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct heights_path heights_path_clone(const struct heights_path *x) {
    struct heights_path copy = *x;
    copy.locals = core_plan_heights_input_list_clone(copy.locals);
    copy.stack = core_plan_heights_input_list_clone(copy.stack);
    return copy;
}
bool heights_path_equal(const struct heights_path *a, const struct heights_path *b) {
    return core_plan_heights_input_list_equal(a->locals, b->locals) && core_plan_heights_input_list_equal(a->stack, b->stack);
}
int heights_path_compare(const struct heights_path *a, const struct heights_path *b) {
    int order = core_plan_heights_input_list_compare(a->locals, b->locals);
    return order ? order : core_plan_heights_input_list_compare(a->stack, b->stack);
}
struct scalar_body_list scalar_body_list_clone(struct scalar_body_list x) {
    struct scalar_body_list copy = COPY(x);
    return copy;
}
bool scalar_body_list_equal(struct scalar_body_list a, struct scalar_body_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scalar_body_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scalar_body_list_compare(struct scalar_body_list a, struct scalar_body_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scalar_body_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_checked scalar_checked_clone(const struct scalar_checked *x) {
    struct scalar_checked copy = *x;
    copy.seen = key_table_type_kind_detail_pair_option_clone(&copy.seen);
    copy.pending = scalar_body_list_clone(copy.pending);
    return copy;
}
bool scalar_checked_equal(const struct scalar_checked *a, const struct scalar_checked *b) {
    return key_table_type_kind_detail_pair_option_equal(&a->seen, &b->seen) && scalar_body_list_equal(a->pending, b->pending) && a->calls == b->calls && a->mode == b->mode && (a->scope == b->scope || (a->scope && b->scope && display_scope_equal(a->scope, b->scope)));
}
int scalar_checked_compare(const struct scalar_checked *a, const struct scalar_checked *b) {
    int order = key_table_type_kind_detail_pair_option_compare(&a->seen, &b->seen);
    if (!order) order = scalar_body_list_compare(a->pending, b->pending);
    if (!order) order = (a->calls > b->calls) - (a->calls < b->calls);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    return order ? order : (!a->scope || !b->scope ? !!a->scope - !!b->scope : display_scope_compare(a->scope, b->scope));
}
struct goal goal_clone(struct goal x) {
    return x;
}
bool goal_equal(struct goal a, struct goal b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GOAL_INPUT:
        return a.input.first == b.input.first && a.input.second == b.input.second;
    case GOAL_PAYLOAD:
        return a.payload == b.payload;
    case GOAL_PRODUCER:
        return a.producer.first == b.producer.first && a.producer.second == b.producer.second;
    default:
        return true;
    }
}
int goal_compare(struct goal a, struct goal b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GOAL_INPUT: {
        int order = (a.input.first > b.input.first) - (a.input.first < b.input.first);
        return order ? order : (a.input.second > b.input.second) - (a.input.second < b.input.second);
    }
    case GOAL_PAYLOAD: {
        return (a.payload > b.payload) - (a.payload < b.payload);
    }
    case GOAL_PRODUCER: {
        int order = (a.producer.first > b.producer.first) - (a.producer.first < b.producer.first);
        return order ? order : (a.producer.second > b.producer.second) - (a.producer.second < b.producer.second);
    }
    default:
        return 0;
    }
}
struct scalar_body scalar_body_clone(const struct scalar_body *x) {
    return *x;
}
bool scalar_body_equal(const struct scalar_body *a, const struct scalar_body *b) {
    return u32_option_equal(a->arm, b->arm) && plan_code_equal(a->expr, b->expr) && goal_equal(a->goal, b->goal) && a->depth == b->depth && u32_option_equal(a->save, b->save);
}
int scalar_body_compare(const struct scalar_body *a, const struct scalar_body *b) {
    int order = u32_option_compare(a->arm, b->arm);
    if (!order) order = plan_code_compare(a->expr, b->expr);
    if (!order) order = goal_compare(a->goal, b->goal);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    return order ? order : u32_option_compare(a->save, b->save);
}
struct column_link column_link_clone(const struct column_link *x) {
    return *x;
}
bool column_link_equal(const struct column_link *a, const struct column_link *b) {
    return (a->store == b->store || (a->store && b->store && columns_link_equal(a->store, b->store)))
        && a->kind == b->kind
        && a->flags == b->flags
        && a->state == b->state
        && a->admit == b->admit
        && a->publish == b->publish
#if EXACT_FIELD_DECORATIONS
        && a->decoration == b->decoration
#endif
#if EXACT_INLINE_ATOMS
        && atom_link_equal(&a->atoms, &b->atoms)
#endif
#if !EXACT_CORE_PRODUCT
        && a->lenient == b->lenient
        && a->authored == b->authored
#endif
        ;
}
int column_link_compare(const struct column_link *a, const struct column_link *b) {
    int order = 0;
    if (!order) order = (!a->store || !b->store ? !!a->store - !!b->store : columns_link_compare(a->store, b->store));
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
#if EXACT_FIELD_DECORATIONS
    if (!order) order = 0;
#endif
#if EXACT_INLINE_ATOMS
    if (!order) order = atom_link_compare(&a->atoms, &b->atoms);
#endif
#if !EXACT_CORE_PRODUCT
    if (!order) order = (a->lenient > b->lenient) - (a->lenient < b->lenient);
    if (!order) order = (a->authored > b->authored) - (a->authored < b->authored);
#endif
    return order;
}
struct core_plan_shadows_shadow_layer_list core_plan_shadows_shadow_layer_list_clone(struct core_plan_shadows_shadow_layer_list x) {
    struct core_plan_shadows_shadow_layer_list copy = COPY(x);
    return copy;
}
bool core_plan_shadows_shadow_layer_list_equal(struct core_plan_shadows_shadow_layer_list a, struct core_plan_shadows_shadow_layer_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_plan_shadows_shadow_layer_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_plan_shadows_shadow_layer_list_compare(struct core_plan_shadows_shadow_layer_list a, struct core_plan_shadows_shadow_layer_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_plan_shadows_shadow_layer_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shadow_list shadow_list_clone(const struct shadow_list *x) {
    struct shadow_list copy = *x;
    copy.layers = core_plan_shadows_shadow_layer_list_clone(copy.layers);
    return copy;
}
int shadow_list_compare(const struct shadow_list *a, const struct shadow_list *b) {
    int order = core_plan_shadows_shadow_layer_list_compare(a->layers, b->layers);
    return order ? order : 0;
}
struct css_list css_list_clone(const struct css_list *x) {
    struct css_list copy = *x;
    copy.value = u32_transition_timing_pair_list_clone(copy.value);
    return copy;
}
bool css_list_equal(const struct css_list *a, const struct css_list *b) {
    return u32_transition_timing_pair_list_equal(a->value, b->value);
}
int css_list_compare(const struct css_list *a, const struct css_list *b) {
    return u32_transition_timing_pair_list_compare(a->value, b->value);
}
struct anim_entry_list anim_entry_list_clone(struct anim_entry_list x) {
    struct anim_entry_list copy = COPY(x);
    EACH (item, copy) *item = anim_entry_clone(item);
    return copy;
}
bool anim_entry_list_equal(struct anim_entry_list a, struct anim_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(anim_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int anim_entry_list_compare(struct anim_entry_list a, struct anim_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = anim_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct anim_list anim_list_clone(const struct anim_list *x) {
    struct anim_list copy = *x;
    copy.entries = anim_entry_list_clone(copy.entries);
    return copy;
}
bool anim_list_equal(const struct anim_list *a, const struct anim_list *b) {
    return anim_entry_list_equal(a->entries, b->entries) && a->exit == b->exit;
}
int anim_list_compare(const struct anim_list *a, const struct anim_list *b) {
    int order = anim_entry_list_compare(a->entries, b->entries);
    return order ? order : (a->exit > b->exit) - (a->exit < b->exit);
}
struct motion_timeline motion_timeline_clone(const struct motion_timeline *x) {
    struct motion_timeline copy = *x;
    switch (copy.kind) {
    case MOTION_TIMELINE_SCOPE:
        copy.scope = u32_list_clone(copy.scope);
        break;
    default:
        break;
    }
    return copy;
}
bool motion_timeline_equal(const struct motion_timeline *a, const struct motion_timeline *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MOTION_TIMELINE_SOURCE:
        return a->source == b->source;
    case MOTION_TIMELINE_HORIZONTAL:
        return a->horizontal == b->horizontal;
    case MOTION_TIMELINE_DRAG:
        return a->drag.first == b->drag.first && a->drag.second == b->drag.second;
    case MOTION_TIMELINE_SCOPE:
        return u32_list_equal(a->scope, b->scope);
    case MOTION_TIMELINE_CONSUMER:
        return a->consumer == b->consumer;
    case MOTION_TIMELINE_RANGE:
        return u32_x2_equal(&a->range.first, &b->range.first) && a->range.second == b->range.second;
    default:
        return true;
    }
}
int motion_timeline_compare(const struct motion_timeline *a, const struct motion_timeline *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MOTION_TIMELINE_SOURCE: {
        return (a->source > b->source) - (a->source < b->source);
    }
    case MOTION_TIMELINE_HORIZONTAL: {
        return (a->horizontal > b->horizontal) - (a->horizontal < b->horizontal);
    }
    case MOTION_TIMELINE_DRAG: {
        int order = (a->drag.first > b->drag.first) - (a->drag.first < b->drag.first);
        return order ? order : (a->drag.second > b->drag.second) - (a->drag.second < b->drag.second);
    }
    case MOTION_TIMELINE_SCOPE: {
        return u32_list_compare(a->scope, b->scope);
    }
    case MOTION_TIMELINE_CONSUMER: {
        return (a->consumer > b->consumer) - (a->consumer < b->consumer);
    }
    case MOTION_TIMELINE_RANGE: {
        int order = u32_x2_compare(&a->range.first, &b->range.first);
        return order ? order : (a->range.second > b->range.second) - (a->range.second < b->range.second);
    }
    default:
        return 0;
    }
}
struct paint_field paint_field_clone(struct paint_field x) {
    return x;
}
bool paint_field_equal(struct paint_field a, struct paint_field b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PAINT_FIELD_BORDER:
        return a.border == b.border;
    case PAINT_FIELD_CORNER:
        return a.corner == b.corner;
    case PAINT_FIELD_VECTOR_METRIC:
        return a.vector_metric == b.vector_metric;
    default:
        return true;
    }
}
int paint_field_compare(struct paint_field a, struct paint_field b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PAINT_FIELD_BORDER: {
        return (a.border > b.border) - (a.border < b.border);
    }
    case PAINT_FIELD_CORNER: {
        return (a.corner > b.corner) - (a.corner < b.corner);
    }
    case PAINT_FIELD_VECTOR_METRIC: {
        return (a.vector_metric > b.vector_metric) - (a.vector_metric < b.vector_metric);
    }
    default:
        return 0;
    }
}
struct paint_value paint_value_clone(struct paint_value x) {
    return x;
}
bool paint_value_equal(struct paint_value a, struct paint_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PAINT_VALUE_PAIR:
        return u32_x2_equal(&a.pair, &b.pair);
    case PAINT_VALUE_ACCENT:
        return u32_x2_equal(&a.accent, &b.accent);
    case PAINT_VALUE_ORIGIN:
        return u32_x2_equal(&a.origin.first, &b.origin.first) && a.origin.second == b.origin.second;
    case PAINT_VALUE_ROTATION:
        return u32_x3_equal(&a.rotation.first, &b.rotation.first) && a.rotation.second == b.rotation.second;
    case PAINT_VALUE_FIT:
        return a.fit == b.fit;
    case PAINT_VALUE_INDEX:
        return i32_option_equal(a.index, b.index);
    case PAINT_VALUE_OPACITY:
        return a.opacity == b.opacity;
    case PAINT_VALUE_ROLE:
        return a.role == b.role;
    case PAINT_VALUE_ACCENT_ROLE:
        return a.accent_role == b.accent_role;
    case PAINT_VALUE_POINTS:
        return a.points == b.points;
    case PAINT_VALUE_EM:
        return a.em == b.em;
    case PAINT_VALUE_REM:
        return a.rem == b.rem;
    case PAINT_VALUE_PERCENT:
        return a.percent == b.percent;
    case PAINT_VALUE_CONCENTRIC:
        return a.concentric == b.concentric;
    default:
        return true;
    }
}
int paint_value_compare(struct paint_value a, struct paint_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PAINT_VALUE_PAIR: {
        return u32_x2_compare(&a.pair, &b.pair);
    }
    case PAINT_VALUE_ACCENT: {
        return u32_x2_compare(&a.accent, &b.accent);
    }
    case PAINT_VALUE_ORIGIN: {
        int order = u32_x2_compare(&a.origin.first, &b.origin.first);
        return order ? order : (a.origin.second > b.origin.second) - (a.origin.second < b.origin.second);
    }
    case PAINT_VALUE_ROTATION: {
        int order = u32_x3_compare(&a.rotation.first, &b.rotation.first);
        return order ? order : (a.rotation.second > b.rotation.second) - (a.rotation.second < b.rotation.second);
    }
    case PAINT_VALUE_FIT: {
        return (a.fit > b.fit) - (a.fit < b.fit);
    }
    case PAINT_VALUE_INDEX: {
        return i32_option_compare(a.index, b.index);
    }
    case PAINT_VALUE_OPACITY: {
        return (a.opacity > b.opacity) - (a.opacity < b.opacity);
    }
    case PAINT_VALUE_ROLE: {
        return (a.role > b.role) - (a.role < b.role);
    }
    case PAINT_VALUE_ACCENT_ROLE: {
        return (a.accent_role > b.accent_role) - (a.accent_role < b.accent_role);
    }
    case PAINT_VALUE_POINTS: {
        return (a.points > b.points) - (a.points < b.points);
    }
    case PAINT_VALUE_EM: {
        return (a.em > b.em) - (a.em < b.em);
    }
    case PAINT_VALUE_REM: {
        return (a.rem > b.rem) - (a.rem < b.rem);
    }
    case PAINT_VALUE_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    case PAINT_VALUE_CONCENTRIC: {
        return (a.concentric > b.concentric) - (a.concentric < b.concentric);
    }
    default:
        return 0;
    }
}
struct paint_op paint_op_clone(const struct paint_op *x) {
    return *x;
}
int paint_op_compare(const struct paint_op *a, const struct paint_op *b) {
    int order = paint_field_compare(a->field, b->field);
    if (!order) order = paint_value_compare(a->value, b->value);
    return order ? order : 0;
}
struct computed_declaration computed_declaration_clone(const struct computed_declaration *x) {
    struct computed_declaration copy = *x;
    switch (copy.kind) {
    case COMPUTED_DECLARATION_PALETTE:
        copy.palette = u32_x3_list_clone(copy.palette);
        break;
    case COMPUTED_DECLARATION_SHADOWS:
        copy.shadows = shadow_list_clone(&copy.shadows);
        break;
    case COMPUTED_DECLARATION_GRADIENT:
        copy.gradient = SHARE(copy.gradient);
        break;
    case COMPUTED_DECLARATION_TRANSITION:
        copy.transition = css_list_clone(&copy.transition);
        break;
    case COMPUTED_DECLARATION_KEYFRAME_ANIMS:
        copy.keyframe_anims = anim_list_clone(&copy.keyframe_anims);
        break;
    case COMPUTED_DECLARATION_TIMELINE:
        copy.timeline = motion_timeline_clone(&copy.timeline);
        break;
    case COMPUTED_DECLARATION_MODED:
        copy.moded = copy.moded ? BOX(moded_clone(copy.moded)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool computed_declaration_equal(const struct computed_declaration *a, const struct computed_declaration *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COMPUTED_DECLARATION_SET:
        return value_style_value_equal(a->set, b->set);
    case COMPUTED_DECLARATION_PALETTE:
        return u32_x3_list_equal(a->palette, b->palette);
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case COMPUTED_DECLARATION_DASHES:
        return slice_equal(a->dashes, b->dashes);
#endif
    case COMPUTED_DECLARATION_SHADOWS:
        return shadow_list_equal(&a->shadows, &b->shadows);
    case COMPUTED_DECLARATION_GRADIENT:
        return (a->gradient == b->gradient || (a->gradient && b->gradient && linear_fill_equal(a->gradient, b->gradient)));
    case COMPUTED_DECLARATION_EMPTY_ANIM:
        return a->empty_anim == b->empty_anim;
    case COMPUTED_DECLARATION_TRANSITION:
        return css_list_equal(&a->transition, &b->transition);
    case COMPUTED_DECLARATION_KEYFRAME_ANIMS:
        return anim_list_equal(&a->keyframe_anims, &b->keyframe_anims);
    case COMPUTED_DECLARATION_TIMELINE:
        return motion_timeline_equal(&a->timeline, &b->timeline);
    case COMPUTED_DECLARATION_PAINT:
        return paint_op_equal(&a->paint, &b->paint);
    case COMPUTED_DECLARATION_PLACEHOLDER_COLOUR:
        return u32_x2_equal(&a->placeholder_colour, &b->placeholder_colour);
    case COMPUTED_DECLARATION_MODED:
        return (a->moded == b->moded || (a->moded && b->moded && moded_equal(a->moded, b->moded)));
    case COMPUTED_DECLARATION_INVALID:
        return slice_equal(a->invalid, b->invalid);
    default:
        return true;
    }
}
int computed_declaration_compare(const struct computed_declaration *a, const struct computed_declaration *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COMPUTED_DECLARATION_SET: {
        return value_style_value_compare(a->set, b->set);
    }
    case COMPUTED_DECLARATION_PALETTE: {
        return u32_x3_list_compare(a->palette, b->palette);
    }
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case COMPUTED_DECLARATION_DASHES: {
        return slice_compare(a->dashes, b->dashes);
    }
#endif
    case COMPUTED_DECLARATION_SHADOWS: {
        return shadow_list_compare(&a->shadows, &b->shadows);
    }
    case COMPUTED_DECLARATION_GRADIENT: {
        return (!a->gradient || !b->gradient ? !!a->gradient - !!b->gradient : linear_fill_compare(a->gradient, b->gradient));
    }
    case COMPUTED_DECLARATION_EMPTY_ANIM: {
        return (a->empty_anim > b->empty_anim) - (a->empty_anim < b->empty_anim);
    }
    case COMPUTED_DECLARATION_TRANSITION: {
        return css_list_compare(&a->transition, &b->transition);
    }
    case COMPUTED_DECLARATION_KEYFRAME_ANIMS: {
        return anim_list_compare(&a->keyframe_anims, &b->keyframe_anims);
    }
    case COMPUTED_DECLARATION_TIMELINE: {
        return motion_timeline_compare(&a->timeline, &b->timeline);
    }
    case COMPUTED_DECLARATION_PAINT: {
        return paint_op_compare(&a->paint, &b->paint);
    }
    case COMPUTED_DECLARATION_PLACEHOLDER_COLOUR: {
        return u32_x2_compare(&a->placeholder_colour, &b->placeholder_colour);
    }
    case COMPUTED_DECLARATION_MODED: {
        return (!a->moded || !b->moded ? !!a->moded - !!b->moded : moded_compare(a->moded, b->moded));
    }
    case COMPUTED_DECLARATION_INVALID: {
        return slice_compare(a->invalid, b->invalid);
    }
    default:
        return 0;
    }
}
struct computed_mounted computed_mounted_clone(struct computed_mounted x) {
    return x;
}
bool computed_mounted_equal(struct computed_mounted a, struct computed_mounted b) {
    return (a.node == b.node || (a.node && b.node && nodes_row_equal(a.node, b.node))) && (a.datasets == b.datasets || (a.datasets && b.datasets && bool_option_equal((*a.datasets), (*b.datasets))));
}
int computed_mounted_compare(struct computed_mounted a, struct computed_mounted b) {
    int order = (!a.node || !b.node ? !!a.node - !!b.node : nodes_row_compare(a.node, b.node));
    return order ? order : (!a.datasets || !b.datasets ? !!a.datasets - !!b.datasets : bool_option_compare((*a.datasets), (*b.datasets)));
}
struct grid_link grid_link_clone(const struct grid_link *x) {
    return *x;
}
bool grid_link_equal(const struct grid_link *a, const struct grid_link *b) {
    return a->guard_in_scope == b->guard_in_scope && a->configure == b->configure && a->tracks == b->tracks;
}
int grid_link_compare(const struct grid_link *a, const struct grid_link *b) {
    int order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct grid_link_option grid_link_option_clone(struct grid_link_option x) {
    return x;
}
bool grid_link_option_equal(struct grid_link_option a, struct grid_link_option b) {
    return a.some == b.some && (!a.some || grid_link_equal(&a.value, &b.value));
}
int grid_link_option_compare(struct grid_link_option a, struct grid_link_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_link_compare(&a.value, &b.value);
}
struct line_heights line_heights_clone(struct line_heights x) {
    return x;
}
bool line_heights_equal(struct line_heights a, struct line_heights b) {
    return a.open == b.open && a.prepare == b.prepare;
}
int line_heights_compare(struct line_heights a, struct line_heights b) {
    int order = 0;
    return order ? order : 0;
}
struct line_heights_option line_heights_option_clone(struct line_heights_option x) {
    return x;
}
bool line_heights_option_equal(struct line_heights_option a, struct line_heights_option b) {
    return a.some == b.some && (!a.some || line_heights_equal(a.value, b.value));
}
int line_heights_option_compare(struct line_heights_option a, struct line_heights_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_heights_compare(a.value, b.value);
}
struct style_unit style_unit_clone(const struct style_unit *x) {
    return *x;
}
bool style_unit_equal(const struct style_unit *a, const struct style_unit *b) {
    return a->borders == b->borders && a->block == b->block && a->display_scope == b->display_scope && grid_link_option_equal(a->grid, b->grid) && (a->offsets == b->offsets || (a->offsets && b->offsets && offset_link_equal(a->offsets, b->offsets))) && a->math == b->math && a->font_math == b->font_math && a->typography == b->typography && a->insets == b->insets && (a->named == b->named || (a->named && b->named && named_named_equal(a->named, b->named))) && a->metric == b->metric && a->baked == b->baked && (a->paint == b->paint || (a->paint && b->paint && paint_unit_equal(a->paint, b->paint))) && a->parse == b->parse && line_heights_option_equal(a->line_height, b->line_height) && a->bind == b->bind;
}
int style_unit_compare(const struct style_unit *a, const struct style_unit *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = grid_link_option_compare(a->grid, b->grid);
    if (!order) order = (!a->offsets || !b->offsets ? !!a->offsets - !!b->offsets : offset_link_compare(a->offsets, b->offsets));
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (!a->named || !b->named ? !!a->named - !!b->named : named_named_compare(a->named, b->named));
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (!a->paint || !b->paint ? !!a->paint - !!b->paint : paint_unit_compare(a->paint, b->paint));
    if (!order) order = 0;
    if (!order) order = line_heights_option_compare(a->line_height, b->line_height);
    return order ? order : 0;
}
struct style_write style_write_clone(const struct style_write *x) {
    return *x;
}
bool style_write_equal(const struct style_write *a, const struct style_write *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && (a->paint == b->paint || (a->paint && b->paint && paint_rows_equal(a->paint, b->paint))) && (a->turn == b->turn || (a->turn && b->turn && core_turn_equal(a->turn, b->turn))) && slot_id_equal(a->site, b->site) && properties_field_equal(a->field, b->field) && (a->journal == b->journal || (a->journal && b->journal && slice_list_equal((*a->journal), (*b->journal)))) && a->view == b->view;
}
int style_write_compare(const struct style_write *a, const struct style_write *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = (!a->paint || !b->paint ? !!a->paint - !!b->paint : paint_rows_compare(a->paint, b->paint));
    if (!order) order = (!a->turn || !b->turn ? !!a->turn - !!b->turn : core_turn_compare(a->turn, b->turn));
    if (!order) order = slot_id_compare(a->site, b->site);
    if (!order) order = properties_field_compare(a->field, b->field);
    if (!order) order = (!a->journal || !b->journal ? !!a->journal - !!b->journal : slice_list_compare((*a->journal), (*b->journal)));
    return order ? order : (a->view > b->view) - (a->view < b->view);
}
struct computed_declaration_option computed_declaration_option_clone(struct computed_declaration_option x) {
    struct computed_declaration_option copy = x;
    if (copy.some) copy.value = computed_declaration_clone(&copy.value);
    return copy;
}
bool computed_declaration_option_equal(struct computed_declaration_option a, struct computed_declaration_option b) {
    return a.some == b.some && (!a.some || computed_declaration_equal(&a.value, &b.value));
}
int computed_declaration_option_compare(struct computed_declaration_option a, struct computed_declaration_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return computed_declaration_compare(&a.value, &b.value);
}
struct u64_computed_declaration_map u64_computed_declaration_map_clone(struct u64_computed_declaration_map x) {
    struct u64_computed_declaration_map copy = COPY(x);
    EACH (item, copy) {
        item->value = computed_declaration_clone(&item->value);
    }
    return copy;
}
bool u64_computed_declaration_map_equal(struct u64_computed_declaration_map a, struct u64_computed_declaration_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && computed_declaration_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_computed_declaration_map_compare(struct u64_computed_declaration_map a, struct u64_computed_declaration_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = computed_declaration_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_computed_declaration_map slice_computed_declaration_map_clone(struct slice_computed_declaration_map x) {
    struct slice_computed_declaration_map copy = COPY(x);
    EACH (item, copy) {
        item->value = computed_declaration_clone(&item->value);
    }
    return copy;
}
bool slice_computed_declaration_map_equal(struct slice_computed_declaration_map a, struct slice_computed_declaration_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && computed_declaration_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_computed_declaration_map_compare(struct slice_computed_declaration_map a, struct slice_computed_declaration_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = computed_declaration_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct alternatives alternatives_clone(const struct alternatives *x) {
    struct alternatives copy = *x;
    copy.none = computed_declaration_option_clone(copy.none);
    copy.numbers = u64_computed_declaration_map_clone(copy.numbers);
    copy.strings = slice_computed_declaration_map_clone(copy.strings);
    return copy;
}
bool alternatives_equal(const struct alternatives *a, const struct alternatives *b) {
    return computed_declaration_option_equal(a->none, b->none) && u64_computed_declaration_map_equal(a->numbers, b->numbers) && slice_computed_declaration_map_equal(a->strings, b->strings);
}
int alternatives_compare(const struct alternatives *a, const struct alternatives *b) {
    int order = computed_declaration_option_compare(a->none, b->none);
    if (!order) order = u64_computed_declaration_map_compare(a->numbers, b->numbers);
    return order ? order : slice_computed_declaration_map_compare(a->strings, b->strings);
}
struct dynamic_style_callback dynamic_style_callback_clone(const struct dynamic_style_callback *x) {
    return *x;
}
bool dynamic_style_callback_equal(const struct dynamic_style_callback *a, const struct dynamic_style_callback *b) {
    return bindings_row_equal(a->binding, b->binding) && a->parse == b->parse && a->open_height == b->open_height && u16_bool_pair_option_equal(a->tracked, b->tracked);
}
int dynamic_style_callback_compare(const struct dynamic_style_callback *a, const struct dynamic_style_callback *b) {
    int order = bindings_row_compare(a->binding, b->binding);
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : u16_bool_pair_option_compare(a->tracked, b->tracked);
}
struct border_binding border_binding_clone(const struct border_binding *x) {
    struct border_binding copy = *x;
    copy.third = alternatives_clone(&copy.third);
    return copy;
}
bool border_binding_equal(const struct border_binding *a, const struct border_binding *b) {
    return a->first == b->first && a->second == b->second && alternatives_equal(&a->third, &b->third);
}
int border_binding_compare(const struct border_binding *a, const struct border_binding *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : alternatives_compare(&a->third, &b->third);
}
struct u8_dials_dial_pair_list u8_dials_dial_pair_list_clone(struct u8_dials_dial_pair_list x) {
    struct u8_dials_dial_pair_list copy = COPY(x);
    return copy;
}
bool u8_dials_dial_pair_list_equal(struct u8_dials_dial_pair_list a, struct u8_dials_dial_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_dials_dial_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u8_dials_dial_pair_list_compare(struct u8_dials_dial_pair_list a, struct u8_dials_dial_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_dials_dial_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ramp_list ramp_list_clone(struct ramp_list x) {
    struct ramp_list copy = COPY(x);
    EACH (item, copy) *item = ramp_clone(item);
    return copy;
}
bool ramp_list_equal(struct ramp_list a, struct ramp_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ramp_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ramp_list_compare(struct ramp_list a, struct ramp_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ramp_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dials_dialed dials_dialed_clone(const struct dials_dialed *x) {
    struct dials_dialed copy = *x;
    copy.colours = u8_dials_dial_pair_list_clone(copy.colours);
    copy.ramps = ramp_list_clone(copy.ramps);
    return copy;
}
bool dials_dialed_equal(const struct dials_dialed *a, const struct dials_dialed *b) {
    return a->value == b->value && u8_dials_dial_pair_list_equal(a->colours, b->colours) && ramp_list_equal(a->ramps, b->ramps);
}
int dials_dialed_compare(const struct dials_dialed *a, const struct dials_dialed *b) {
    int order = (a->value > b->value) - (a->value < b->value);
    if (!order) order = u8_dials_dial_pair_list_compare(a->colours, b->colours);
    return order ? order : ramp_list_compare(a->ramps, b->ramps);
}
struct dials_dial dials_dial_clone(const struct dials_dial *x) {
    return *x;
}
bool dials_dial_equal(const struct dials_dial *a, const struct dials_dial *b) {
    return a->first == b->first && formula_equal(&a->second, &b->second);
}
int dials_dial_compare(const struct dials_dial *a, const struct dials_dial *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : formula_compare(&a->second, &b->second);
}
struct u32_dials_stop_pair_list u32_dials_stop_pair_list_clone(struct u32_dials_stop_pair_list x) {
    struct u32_dials_stop_pair_list copy = COPY(x);
    return copy;
}
bool u32_dials_stop_pair_list_equal(struct u32_dials_stop_pair_list a, struct u32_dials_stop_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_dials_stop_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_dials_stop_pair_list_compare(struct u32_dials_stop_pair_list a, struct u32_dials_stop_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_dials_stop_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ramp ramp_clone(const struct ramp *x) {
    struct ramp copy = *x;
    copy.stops = u32_dials_stop_pair_list_clone(copy.stops);
    return copy;
}
bool ramp_equal(const struct ramp *a, const struct ramp *b) {
    return a->layer == b->layer && a->dark == b->dark && interpolation_equal(a->how, b->how) && u32_dials_stop_pair_list_equal(a->stops, b->stops);
}
int ramp_compare(const struct ramp *a, const struct ramp *b) {
    int order = (a->layer > b->layer) - (a->layer < b->layer);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = interpolation_compare(a->how, b->how);
    return order ? order : u32_dials_stop_pair_list_compare(a->stops, b->stops);
}
struct dials_stop dials_stop_clone(const struct dials_stop *x) {
    return *x;
}
bool dials_stop_equal(const struct dials_stop *a, const struct dials_stop *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DIALS_STOP_FIXED:
        return wide_equal(&a->fixed, &b->fixed);
    case DIALS_STOP_DIAL:
        return dials_dial_equal(&a->dial, &b->dial);
    default:
        return true;
    }
}
int dials_stop_compare(const struct dials_stop *a, const struct dials_stop *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DIALS_STOP_FIXED: {
        return wide_compare(&a->fixed, &b->fixed);
    }
    case DIALS_STOP_DIAL: {
        return dials_dial_compare(&a->dial, &b->dial);
    }
    default:
        return 0;
    }
}
struct size_moded_box_pair_list size_moded_box_pair_list_clone(struct size_moded_box_pair_list x) {
    struct size_moded_box_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_moded_box_pair_clone(item);
    return copy;
}
bool size_moded_box_pair_list_equal(struct size_moded_box_pair_list a, struct size_moded_box_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_moded_box_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_moded_box_pair_list_compare(struct size_moded_box_pair_list a, struct size_moded_box_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_moded_box_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inks inks_clone(const struct inks *x) {
    struct inks copy = *x;
    copy.tokens = size_moded_box_pair_list_clone(copy.tokens);
    copy.hovers = u32_u8_map_clone(copy.hovers);
    return copy;
}
bool inks_equal(const struct inks *a, const struct inks *b) {
    return size_moded_box_pair_list_equal(a->tokens, b->tokens) && u32_u8_map_equal(a->hovers, b->hovers);
}
int inks_compare(const struct inks *a, const struct inks *b) {
    int order = size_moded_box_pair_list_compare(a->tokens, b->tokens);
    return order ? order : u32_u8_map_compare(a->hovers, b->hovers);
}
struct fill_callers fill_callers_clone(const struct fill_callers *x) {
    struct fill_callers copy = *x;
    copy.lists = key_table_u32_option_list_clone(&copy.lists);
    copy.bodies = bool_list_clone(copy.bodies);
    copy.regions = bool_list_clone(copy.regions);
    return copy;
}
bool fill_callers_equal(const struct fill_callers *a, const struct fill_callers *b) {
    return key_table_u32_option_list_equal(&a->lists, &b->lists) && bool_list_equal(a->bodies, b->bodies) && bool_list_equal(a->regions, b->regions);
}
int fill_callers_compare(const struct fill_callers *a, const struct fill_callers *b) {
    int order = key_table_u32_option_list_compare(&a->lists, &b->lists);
    if (!order) order = bool_list_compare(a->bodies, b->bodies);
    return order ? order : bool_list_compare(a->regions, b->regions);
}
struct fill_callers fill_callers_default(void) {
    return (struct fill_callers){.lists = key_table_u32_option_list_default()};
}
struct body_calls_list body_calls_list_clone(struct body_calls_list x) {
    struct body_calls_list copy = COPY(x);
    return copy;
}
bool body_calls_list_equal(struct body_calls_list a, struct body_calls_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(body_calls_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int body_calls_list_compare(struct body_calls_list a, struct body_calls_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = body_calls_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct callers callers_clone(const struct callers *x) {
    struct callers copy = *x;
    copy.calls = body_calls_list_clone(copy.calls);
    copy.arguments = key_table_u32_option_plan_code_bool_triple_list_clone(&copy.arguments);
    copy.blocked_arms = bool_list_clone(copy.blocked_arms);
    copy.fills = fill_callers_clone(&copy.fills);
    return copy;
}
bool callers_equal(const struct callers *a, const struct callers *b) {
    return body_calls_list_equal(a->calls, b->calls) && key_table_u32_option_plan_code_bool_triple_list_equal(&a->arguments, &b->arguments) && bool_list_equal(a->blocked_arms, b->blocked_arms) && fill_callers_equal(&a->fills, &b->fills);
}
int callers_compare(const struct callers *a, const struct callers *b) {
    int order = body_calls_list_compare(a->calls, b->calls);
    if (!order) order = key_table_u32_option_plan_code_bool_triple_list_compare(&a->arguments, &b->arguments);
    if (!order) order = bool_list_compare(a->blocked_arms, b->blocked_arms);
    return order ? order : fill_callers_compare(&a->fills, &b->fills);
}
struct callers callers_default(void) {
    return (struct callers){.arguments = key_table_u32_option_plan_code_bool_triple_list_default(), .fills = fill_callers_default()};
}
struct callers_option callers_option_clone(struct callers_option x) {
    struct callers_option copy = x;
    if (copy.some) copy.value = callers_clone(&copy.value);
    return copy;
}
bool callers_option_equal(struct callers_option a, struct callers_option b) {
    return a.some == b.some && (!a.some || callers_equal(&a.value, &b.value));
}
int callers_option_compare(struct callers_option a, struct callers_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return callers_compare(&a.value, &b.value);
}
struct display_scope display_scope_clone(const struct display_scope *x) {
    struct display_scope copy = *x;
    copy.order = size_list_clone(copy.order);
    copy.ready = u8_list_option_clone(copy.ready);
    copy.callers = callers_option_clone(copy.callers);
    return copy;
}
bool display_scope_equal(const struct display_scope *a, const struct display_scope *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && size_list_equal(a->order, b->order) && u8_list_option_equal(a->ready, b->ready) && callers_option_equal(a->callers, b->callers);
}
int display_scope_compare(const struct display_scope *a, const struct display_scope *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = size_list_compare(a->order, b->order);
    if (!order) order = u8_list_option_compare(a->ready, b->ready);
    return order ? order : callers_option_compare(a->callers, b->callers);
}
struct body_calls body_calls_clone(struct body_calls x) {
    return x;
}
bool body_calls_equal(struct body_calls a, struct body_calls b) {
    return a.count == b.count && a.unframed == b.unframed;
}
int body_calls_compare(struct body_calls a, struct body_calls b) {
    int order = (a.count > b.count) - (a.count < b.count);
    return order ? order : (a.unframed > b.unframed) - (a.unframed < b.unframed);
}
struct linear_fill_list linear_fill_list_clone(struct linear_fill_list x) {
    struct linear_fill_list copy = COPY(x);
    EACH (item, copy) *item = linear_fill_clone(item);
    return copy;
}
bool linear_fill_list_equal(struct linear_fill_list a, struct linear_fill_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(linear_fill_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int linear_fill_list_compare(struct linear_fill_list a, struct linear_fill_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = linear_fill_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct linear_fill linear_fill_clone(const struct linear_fill *x) {
    struct linear_fill copy = *x;
    copy.ramps = u32_x2_list_x2_clone(&copy.ramps);
    copy.above = linear_fill_list_clone(copy.above);
    return copy;
}
bool linear_fill_equal(const struct linear_fill *a, const struct linear_fill *b) {
    return u32_x2_equal(&a->axis, &b->axis) && a->corner == b->corner && u32_x2_list_x2_equal(&a->ramps, &b->ramps) && radial_option_equal(a->radial, b->radial) && linear_fill_list_equal(a->above, b->above);
}
int linear_fill_compare(const struct linear_fill *a, const struct linear_fill *b) {
    int order = u32_x2_compare(&a->axis, &b->axis);
    if (!order) order = (a->corner > b->corner) - (a->corner < b->corner);
    if (!order) order = u32_x2_list_x2_compare(&a->ramps, &b->ramps);
    if (!order) order = radial_option_compare(a->radial, b->radial);
    return order ? order : linear_fill_list_compare(a->above, b->above);
}
struct translate_binding translate_binding_clone(const struct translate_binding *x) {
    return *x;
}
bool translate_binding_equal(const struct translate_binding *a, const struct translate_binding *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TRANSLATE_BINDING_TEXT:
        return str_id_equal(a->text, b->text);
    case TRANSLATE_BINDING_STYLE:
        return style_prop_id_equal(a->style.id, b->style.id) && value_style_value_equal(a->style.value, b->style.value);
    case TRANSLATE_BINDING_LINKED:
        return style_prop_id_equal(a->linked.first, b->linked.first) && value_style_value_equal(a->linked.second, b->linked.second);
    case TRANSLATE_BINDING_CLEAR:
        return style_prop_id_equal(a->clear, b->clear);
    default:
        return true;
    }
}
int translate_binding_compare(const struct translate_binding *a, const struct translate_binding *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TRANSLATE_BINDING_TEXT: {
        return str_id_compare(a->text, b->text);
    }
    case TRANSLATE_BINDING_STYLE: {
        int order = style_prop_id_compare(a->style.id, b->style.id);
        return order ? order : value_style_value_compare(a->style.value, b->style.value);
    }
    case TRANSLATE_BINDING_LINKED: {
        int order = style_prop_id_compare(a->linked.first, b->linked.first);
        return order ? order : value_style_value_compare(a->linked.second, b->linked.second);
    }
    case TRANSLATE_BINDING_CLEAR: {
        return style_prop_id_compare(a->clear, b->clear);
    }
    default:
        return 0;
    }
}
struct translate_binding_option translate_binding_option_clone(struct translate_binding_option x) {
    return x;
}
bool translate_binding_option_equal(struct translate_binding_option a, struct translate_binding_option b) {
    return a.some == b.some && (!a.some || translate_binding_equal(&a.value, &b.value));
}
int translate_binding_option_compare(struct translate_binding_option a, struct translate_binding_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return translate_binding_compare(&a.value, &b.value);
}
struct checked_binding checked_binding_clone(const struct checked_binding *x) {
    return *x;
}
bool checked_binding_equal(const struct checked_binding *a, const struct checked_binding *b) {
    return a->rule_idx == b->rule_idx && translate_binding_option_equal(a->literal, b->literal) && a->computed == b->computed && a->themed_display == b->themed_display && bool_option_equal(a->block_choice, b->block_choice) && a->reverse_scroll == b->reverse_scroll && a->check_press_target == b->check_press_target && a->refused_transition == b->refused_transition && a->svg_transition == b->svg_transition && a->percent_block_offset == b->percent_block_offset && a->node_check == b->node_check && a->refused_layout == b->refused_layout && slice_option_equal(a->refused_axis, b->refused_axis);
}
int checked_binding_compare(const struct checked_binding *a, const struct checked_binding *b) {
    int order = (a->rule_idx > b->rule_idx) - (a->rule_idx < b->rule_idx);
    if (!order) order = translate_binding_option_compare(a->literal, b->literal);
    if (!order) order = (a->computed > b->computed) - (a->computed < b->computed);
    if (!order) order = (a->themed_display > b->themed_display) - (a->themed_display < b->themed_display);
    if (!order) order = bool_option_compare(a->block_choice, b->block_choice);
    if (!order) order = (a->reverse_scroll > b->reverse_scroll) - (a->reverse_scroll < b->reverse_scroll);
    if (!order) order = (a->check_press_target > b->check_press_target) - (a->check_press_target < b->check_press_target);
    if (!order) order = (a->refused_transition > b->refused_transition) - (a->refused_transition < b->refused_transition);
    if (!order) order = (a->svg_transition > b->svg_transition) - (a->svg_transition < b->svg_transition);
    if (!order) order = (a->percent_block_offset > b->percent_block_offset) - (a->percent_block_offset < b->percent_block_offset);
    if (!order) order = (a->node_check > b->node_check) - (a->node_check < b->node_check);
    if (!order) order = (a->refused_layout > b->refused_layout) - (a->refused_layout < b->refused_layout);
    return order ? order : slice_option_compare(a->refused_axis, b->refused_axis);
}
struct checked_binding_list checked_binding_list_clone(struct checked_binding_list x) {
    struct checked_binding_list copy = COPY(x);
    return copy;
}
bool checked_binding_list_equal(struct checked_binding_list a, struct checked_binding_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(checked_binding_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int checked_binding_list_compare(struct checked_binding_list a, struct checked_binding_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = checked_binding_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct binding_page binding_page_clone(const struct binding_page *x) {
    struct binding_page copy = *x;
    copy.indices = u16_list_clone(copy.indices);
    copy.rows = checked_binding_list_clone(copy.rows);
    return copy;
}
bool binding_page_equal(const struct binding_page *a, const struct binding_page *b) {
    return u16_list_equal(a->indices, b->indices) && checked_binding_list_equal(a->rows, b->rows);
}
int binding_page_compare(const struct binding_page *a, const struct binding_page *b) {
    int order = u16_list_compare(a->indices, b->indices);
    return order ? order : checked_binding_list_compare(a->rows, b->rows);
}
struct box_cache box_cache_clone(const struct box_cache *x) {
    struct box_cache copy = *x;
    copy.entries = u8_u32_list_box_summary_slice_list_tuple_list_clone(copy.entries);
    return copy;
}
bool box_cache_equal(const struct box_cache *a, const struct box_cache *b) {
    return u16_x512_equal(&a->slots, &b->slots) && u8_u32_list_box_summary_slice_list_tuple_list_equal(a->entries, b->entries);
}
int box_cache_compare(const struct box_cache *a, const struct box_cache *b) {
    int order = u16_x512_compare(&a->slots, &b->slots);
    return order ? order : u8_u32_list_box_summary_slice_list_tuple_list_compare(a->entries, b->entries);
}
struct list_rows list_rows_clone(struct list_rows x) {
    return x;
}
bool list_rows_equal(struct list_rows a, struct list_rows b) {
    return a.count == b.count && a.end_slack == b.end_slack;
}
int list_rows_compare(struct list_rows a, struct list_rows b) {
    int order = (a.count > b.count) - (a.count < b.count);
    return order ? order : (a.end_slack > b.end_slack) - (a.end_slack < b.end_slack);
}
struct core_plan_bodies core_plan_bodies_clone(struct core_plan_bodies x) {
    return x;
}
bool core_plan_bodies_equal(struct core_plan_bodies a, struct core_plan_bodies b) {
    return a.admits == b.admits && a.lower == b.lower;
}
int core_plan_bodies_compare(struct core_plan_bodies a, struct core_plan_bodies b) {
    int order = 0;
    return order ? order : 0;
}
struct decoder decoder_clone(const struct decoder *x) {
    return *x;
}
bool decoder_equal(const struct decoder *a, const struct decoder *b) {
    return tables_equal(a->tables, b->tables) && a->paged == b->paged && slice_option_equal(a->kinds, b->kinds);
}
int decoder_compare(const struct decoder *a, const struct decoder *b) {
    int order = tables_compare(a->tables, b->tables);
    if (!order) order = (a->paged > b->paged) - (a->paged < b->paged);
    return order ? order : slice_option_compare(a->kinds, b->kinds);
}
struct product product_clone(struct product x) {
    struct product copy = x;
    copy.bound_edges = u16_list_clone(copy.bound_edges);
    return copy;
}
bool product_equal(struct product a, struct product b) {
    return a.flex == b.flex && a.grid == b.grid && a.buttons == b.buttons && u16_list_equal(a.bound_edges, b.bound_edges);
}
int product_compare(struct product a, struct product b) {
    int order = (a.flex > b.flex) - (a.flex < b.flex);
    if (!order) order = (a.grid > b.grid) - (a.grid < b.grid);
    if (!order) order = (a.buttons > b.buttons) - (a.buttons < b.buttons);
    return order ? order : u16_list_compare(a.bound_edges, b.bound_edges);
}
struct product_option product_option_clone(struct product_option x) {
    struct product_option copy = x;
    if (copy.some) copy.value = product_clone(copy.value);
    return copy;
}
bool product_option_equal(struct product_option a, struct product_option b) {
    return a.some == b.some && (!a.some || product_equal(a.value, b.value));
}
int product_option_compare(struct product_option a, struct product_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return product_compare(a.value, b.value);
}
struct route_links route_links_clone(const struct route_links *x) {
    return *x;
}
bool route_links_equal(const struct route_links *a, const struct route_links *b) {
    return a->launch == b->launch && (a->operations == b->operations || (a->operations && b->operations && route_ops_equal(a->operations, b->operations))) && a->router == b->router && a->location == b->location;
}
int route_links_compare(const struct route_links *a, const struct route_links *b) {
    int order = 0;
    if (!order) order = (!a->operations || !b->operations ? !!a->operations - !!b->operations : route_ops_compare(a->operations, b->operations));
    if (!order) order = 0;
    return order ? order : 0;
}
struct route_links_option route_links_option_clone(struct route_links_option x) {
    return x;
}
bool route_links_option_equal(struct route_links_option a, struct route_links_option b) {
    return a.some == b.some && (!a.some || route_links_equal(&a.value, &b.value));
}
int route_links_option_compare(struct route_links_option a, struct route_links_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_links_compare(&a.value, &b.value);
}
struct kept_links kept_links_clone(const struct kept_links *x) {
    return *x;
}
bool kept_links_equal(const struct kept_links *a, const struct kept_links *b) {
    return (a->fns == b->fns || (a->fns && b->fns && fns_equal(a->fns, b->fns))) && a->rows == b->rows && a->occurrences == b->occurrences && a->occurrence == b->occurrence;
}
int kept_links_compare(const struct kept_links *a, const struct kept_links *b) {
    int order = (!a->fns || !b->fns ? !!a->fns - !!b->fns : fns_compare(a->fns, b->fns));
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct kept_links_option kept_links_option_clone(struct kept_links_option x) {
    return x;
}
bool kept_links_option_equal(struct kept_links_option a, struct kept_links_option b) {
    return a.some == b.some && (!a.some || kept_links_equal(&a.value, &b.value));
}
int kept_links_option_compare(struct kept_links_option a, struct kept_links_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return kept_links_compare(&a.value, &b.value);
}
struct root_lists root_lists_clone(struct root_lists x) {
    return x;
}
bool root_lists_equal(struct root_lists a, struct root_lists b) {
    return (a.value == b.value || (a.value && b.value && fns_equal(a.value, b.value)));
}
int root_lists_compare(struct root_lists a, struct root_lists b) {
    return (!a.value || !b.value ? !!a.value - !!b.value : fns_compare(a.value, b.value));
}
struct root_lists_option root_lists_option_clone(struct root_lists_option x) {
    return x;
}
bool root_lists_option_equal(struct root_lists_option a, struct root_lists_option b) {
    return a.some == b.some && (!a.some || root_lists_equal(a.value, b.value));
}
int root_lists_option_compare(struct root_lists_option a, struct root_lists_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return root_lists_compare(a.value, b.value);
}
struct region_links region_links_clone(const struct region_links *x) {
    return *x;
}
bool region_links_equal(const struct region_links *a, const struct region_links *b) {
    return true
#if !EXACT_CORE_PRODUCT
        && a->hostless_lists == b->hostless_lists
#endif
        && a->shape == b->shape
        && a->interval == b->interval
        && a->lower == b->lower
        && (a->tree == b->tree || (a->tree && b->tree && region_tree_equal(a->tree, b->tree)))
        && a->render == b->render
        && (a->descriptions == b->descriptions || (a->descriptions && b->descriptions && description_margins_equal(a->descriptions, b->descriptions)))
        && kept_links_option_equal(a->kept, b->kept)
        && root_lists_option_equal(a->beside, b->beside);
}
int region_links_compare(const struct region_links *a, const struct region_links *b) {
    int order = 0;
#if !EXACT_CORE_PRODUCT
    if (!order) order = (a->hostless_lists > b->hostless_lists) - (a->hostless_lists < b->hostless_lists);
#endif
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (!a->tree || !b->tree ? !!a->tree - !!b->tree : region_tree_compare(a->tree, b->tree));
    if (!order) order = 0;
    if (!order) order = (!a->descriptions || !b->descriptions ? !!a->descriptions - !!b->descriptions : description_margins_compare(a->descriptions, b->descriptions));
    if (!order) order = kept_links_option_compare(a->kept, b->kept);
    if (!order) order = root_lists_option_compare(a->beside, b->beside);
    return order;
}
struct region_links_option region_links_option_clone(struct region_links_option x) {
    return x;
}
bool region_links_option_equal(struct region_links_option a, struct region_links_option b) {
    return a.some == b.some && (!a.some || region_links_equal(&a.value, &b.value));
}
int region_links_option_compare(struct region_links_option a, struct region_links_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return region_links_compare(&a.value, &b.value);
}
struct clip_unit clip_unit_clone(struct clip_unit x) {
    return x;
}
bool clip_unit_equal(struct clip_unit a, struct clip_unit b) {
    return a.horizontal_ports == b.horizontal_ports && a.axes == b.axes;
}
int clip_unit_compare(struct clip_unit a, struct clip_unit b) {
    int order = 0;
    return order ? order : 0;
}
struct clip_unit_option clip_unit_option_clone(struct clip_unit_option x) {
    return x;
}
bool clip_unit_option_equal(struct clip_unit_option a, struct clip_unit_option b) {
    return a.some == b.some && (!a.some || clip_unit_equal(a.value, b.value));
}
int clip_unit_option_compare(struct clip_unit_option a, struct clip_unit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return clip_unit_compare(a.value, b.value);
}
struct theme_link theme_link_clone(const struct theme_link *x) {
    return *x;
}
bool theme_link_equal(const struct theme_link *a, const struct theme_link *b) {
    return a->batch == b->batch && a->colour == b->colour && a->open == b->open && a->themed == b->themed && a->contextual == b->contextual;
}
int theme_link_compare(const struct theme_link *a, const struct theme_link *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : (a->contextual > b->contextual) - (a->contextual < b->contextual);
}
struct theme_link_option theme_link_option_clone(struct theme_link_option x) {
    return x;
}
bool theme_link_option_equal(struct theme_link_option a, struct theme_link_option b) {
    return a.some == b.some && (!a.some || theme_link_equal(&a.value, &b.value));
}
int theme_link_option_compare(struct theme_link_option a, struct theme_link_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return theme_link_compare(&a.value, &b.value);
}
struct core_plan_links core_plan_links_clone(const struct core_plan_links *x) {
    struct core_plan_links copy = *x;
    copy.product = product_option_clone(copy.product);
    return copy;
}
bool core_plan_links_equal(const struct core_plan_links *a, const struct core_plan_links *b) {
    return decoder_equal(&a->decoder, &b->decoder) && product_option_equal(a->product, b->product) && a->clipboard == b->clipboard && metrics_column_option_equal(a->style_column, b->style_column) && i32_option_equal(a->uikit_row_inset, b->uikit_row_inset) && a->property_mask == b->property_mask && core_plan_bodies_equal(a->body, b->body) && a->opcodes == b->opcodes && a->layout == b->layout && a->run == b->run && (a->styles == b->styles || (a->styles && b->styles && style_unit_equal(a->styles, b->styles))) && route_links_option_equal(a->routes, b->routes) && region_links_option_equal(a->regions, b->regions) && clip_unit_option_equal(a->clips, b->clips) && (a->data == b->data || (a->data && b->data && source_links_equal(a->data, b->data))) && fetch_link_option_equal(a->fetches, b->fetches) && theme_link_option_equal(a->theme, b->theme) && (a->columns == b->columns || (a->columns && b->columns && column_link_equal(a->columns, b->columns))) && (a->native == b->native || (a->native && b->native && native_tables_equal(a->native, b->native)));
}
int core_plan_links_compare(const struct core_plan_links *a, const struct core_plan_links *b) {
    int order = decoder_compare(&a->decoder, &b->decoder);
    if (!order) order = product_option_compare(a->product, b->product);
    if (!order) order = 0;
    if (!order) order = metrics_column_option_compare(a->style_column, b->style_column);
    if (!order) order = i32_option_compare(a->uikit_row_inset, b->uikit_row_inset);
    if (!order) order = (a->property_mask > b->property_mask) - (a->property_mask < b->property_mask);
    if (!order) order = core_plan_bodies_compare(a->body, b->body);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (!a->styles || !b->styles ? !!a->styles - !!b->styles : style_unit_compare(a->styles, b->styles));
    if (!order) order = route_links_option_compare(a->routes, b->routes);
    if (!order) order = region_links_option_compare(a->regions, b->regions);
    if (!order) order = clip_unit_option_compare(a->clips, b->clips);
    if (!order) order = (!a->data || !b->data ? !!a->data - !!b->data : source_links_compare(a->data, b->data));
    if (!order) order = fetch_link_option_compare(a->fetches, b->fetches);
    if (!order) order = theme_link_option_compare(a->theme, b->theme);
    if (!order) order = (!a->columns || !b->columns ? !!a->columns - !!b->columns : column_link_compare(a->columns, b->columns));
    return order ? order : (!a->native || !b->native ? !!a->native - !!b->native : native_tables_compare(a->native, b->native));
}
struct source_links source_links_clone(const struct source_links *x) {
    return *x;
}
bool source_links_equal(const struct source_links *a, const struct source_links *b) {
    return a->geometry == b->geometry && a->viewport == b->viewport && a->terminal_surface == b->terminal_surface && a->host_facts == b->host_facts && a->page == b->page && a->accounts == b->accounts && a->public_account == b->public_account && a->members == b->members && a->visit_inputs == b->visit_inputs && a->paginated == b->paginated && a->failures == b->failures && a->mutation_owners == b->mutation_owners && a->lower == b->lower && a->sends == b->sends && a->calls == b->calls && a->schedule == b->schedule;
}
int source_links_compare(const struct source_links *a, const struct source_links *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (a->page > b->page) - (a->page < b->page);
    if (!order) order = (a->accounts > b->accounts) - (a->accounts < b->accounts);
    if (!order) order = (a->public_account > b->public_account) - (a->public_account < b->public_account);
    if (!order) order = (a->members > b->members) - (a->members < b->members);
    if (!order) order = 0;
    if (!order) order = (a->paginated > b->paginated) - (a->paginated < b->paginated);
    if (!order) order = (a->failures > b->failures) - (a->failures < b->failures);
    if (!order) order = (a->mutation_owners > b->mutation_owners) - (a->mutation_owners < b->mutation_owners);
    if (!order) order = 0;
    if (!order) order = (a->sends > b->sends) - (a->sends < b->sends);
    if (!order) order = (a->calls > b->calls) - (a->calls < b->calls);
    return order ? order : (a->schedule > b->schedule) - (a->schedule < b->schedule);
}
struct window_target window_target_clone(struct window_target x) {
    return x;
}
bool window_target_equal(struct window_target a, struct window_target b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case WINDOW_TARGET_PREPARE:
        return f64_option_equal(a.prepare, b.prepare);
    case WINDOW_TARGET_NATIVE_END:
        return a.native_end.completed == b.native_end.completed;
    default:
        return true;
    }
}
int window_target_compare(struct window_target a, struct window_target b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case WINDOW_TARGET_PREPARE: {
        return f64_option_compare(a.prepare, b.prepare);
    }
    case WINDOW_TARGET_NATIVE_END: {
        return (a.native_end.completed > b.native_end.completed) - (a.native_end.completed < b.native_end.completed);
    }
    default:
        return 0;
    }
}
struct follow_reader follow_reader_clone(const struct follow_reader *x) {
    struct follow_reader copy = *x;
    copy.body = core_eval_step_list_clone(copy.body);
    copy.reads = size_set_clone(copy.reads);
    return copy;
}
bool follow_reader_equal(const struct follow_reader *a, const struct follow_reader *b) {
    return core_eval_step_list_equal(a->body, b->body) && size_set_equal(a->reads, b->reads);
}
int follow_reader_compare(const struct follow_reader *a, const struct follow_reader *b) {
    int order = core_eval_step_list_compare(a->body, b->body);
    return order ? order : size_set_compare(a->reads, b->reads);
}
struct follow follow_clone(const struct follow *x) {
    return *x;
}
bool follow_equal(const struct follow *a, const struct follow *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FOLLOW_CHECK:
        return a->check.first == b->check.first && a->check.second == b->check.second;
    case FOLLOW_MOUNT:
        return (a->mount == b->mount || (a->mount && b->mount && mounted_bodies_equal(a->mount, b->mount)));
    default:
        return true;
    }
}
int follow_compare(const struct follow *a, const struct follow *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOLLOW_CHECK: {
        int order = 0;
        return order ? order : 0;
    }
    case FOLLOW_MOUNT: {
        return (!a->mount || !b->mount ? !!a->mount - !!b->mount : mounted_bodies_compare(a->mount, b->mount));
    }
    default:
        return 0;
    }
}
struct margin_length margin_length_clone(struct margin_length x) {
    return x;
}
bool margin_length_equal(struct margin_length a, struct margin_length b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case MARGIN_LENGTH_PX:
        return a.px == b.px;
    case MARGIN_LENGTH_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int margin_length_compare(struct margin_length a, struct margin_length b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case MARGIN_LENGTH_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case MARGIN_LENGTH_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct margin_length_x2 margin_length_x2_clone(const struct margin_length_x2 *x) {
    return *x;
}
bool margin_length_x2_equal(const struct margin_length_x2 *a, const struct margin_length_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(margin_length_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int margin_length_x2_compare(const struct margin_length_x2 *a, const struct margin_length_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = margin_length_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct margin margin_clone(struct margin x) {
    return x;
}
bool margin_equal(struct margin a, struct margin b) {
    return margin_length_x2_equal(&a.value, &b.value);
}
int margin_compare(struct margin a, struct margin b) {
    return margin_length_x2_compare(&a.value, &b.value);
}
struct lists_options lists_options_clone(const struct lists_options *x) {
    struct lists_options copy = *x;
    copy.follow_reader = SHARE(copy.follow_reader);
    return copy;
}
bool lists_options_equal(const struct lists_options *a, const struct lists_options *b) {
    return a->estimate == b->estimate && a->initial == b->initial && margin_equal(a->margin, b->margin) && a->follow_end == b->follow_end && (a->follow_reader == b->follow_reader || (a->follow_reader && b->follow_reader && follow_reader_equal(a->follow_reader, b->follow_reader))) && a->start_end == b->start_end;
}
int lists_options_compare(const struct lists_options *a, const struct lists_options *b) {
    int order = (a->estimate > b->estimate) - (a->estimate < b->estimate);
    if (!order) order = (a->initial > b->initial) - (a->initial < b->initial);
    if (!order) order = margin_compare(a->margin, b->margin);
    if (!order) order = (a->follow_end > b->follow_end) - (a->follow_end < b->follow_end);
    if (!order) order = (!a->follow_reader || !b->follow_reader ? !!a->follow_reader - !!b->follow_reader : follow_reader_compare(a->follow_reader, b->follow_reader));
    return order ? order : (a->start_end > b->start_end) - (a->start_end < b->start_end);
}
struct u32_section_space_pair_list u32_section_space_pair_list_clone(struct u32_section_space_pair_list x) {
    struct u32_section_space_pair_list copy = COPY(x);
    return copy;
}
bool u32_section_space_pair_list_equal(struct u32_section_space_pair_list a, struct u32_section_space_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_section_space_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_section_space_pair_list_compare(struct u32_section_space_pair_list a, struct u32_section_space_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_section_space_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cells cells_clone(const struct cells *x) {
    struct cells copy = *x;
    copy.fields = u32_u8_pair_list_clone(copy.fields);
    copy.sections = u32_section_space_pair_list_clone(copy.sections);
    return copy;
}
bool cells_equal(const struct cells *a, const struct cells *b) {
    return any_equal(a->program, b->program) && region_links_equal(&a->links, &b->links) && a->inset == b->inset && u32_u8_pair_list_equal(a->fields, b->fields) && u32_section_space_pair_list_equal(a->sections, b->sections);
}
int cells_compare(const struct cells *a, const struct cells *b) {
    int order = any_compare(a->program, b->program);
    if (!order) order = region_links_compare(&a->links, &b->links);
    if (!order) order = (a->inset > b->inset) - (a->inset < b->inset);
    if (!order) order = u32_u8_pair_list_compare(a->fields, b->fields);
    return order ? order : u32_section_space_pair_list_compare(a->sections, b->sections);
}
struct section_space section_space_clone(struct section_space x) {
    return x;
}
bool section_space_equal(struct section_space a, struct section_space b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SECTION_SPACE_FOLLOWING:
        return a.following == b.following;
    case SECTION_SPACE_CHOSEN:
        return a.chosen.top == b.chosen.top && a.chosen.parse == b.chosen.parse;
    default:
        return true;
    }
}
int section_space_compare(struct section_space a, struct section_space b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SECTION_SPACE_FOLLOWING: {
        return (a.following > b.following) - (a.following < b.following);
    }
    case SECTION_SPACE_CHOSEN: {
        int order = (a.chosen.top > b.chosen.top) - (a.chosen.top < b.chosen.top);
        return order ? order : 0;
    }
    default:
        return 0;
    }
}
struct flex_role flex_role_clone(const struct flex_role *x) {
    return *x;
}
bool flex_role_equal(const struct flex_role *a, const struct flex_role *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FLEX_ROLE_PORT:
        return a->port == b->port;
    default:
        return true;
    }
}
int flex_role_compare(const struct flex_role *a, const struct flex_role *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FLEX_ROLE_PORT: {
        return (a->port > b->port) - (a->port < b->port);
    }
    default:
        return 0;
    }
}
struct program_row program_row_clone(const struct program_row *x) {
    return *x;
}
bool program_row_equal(const struct program_row *a, const struct program_row *b) {
    return slice_equal(a->caption, b->caption) && a->basic_latin == b->basic_latin && slice_equal(a->original, b->original) && a->fill == b->fill;
}
int program_row_compare(const struct program_row *a, const struct program_row *b) {
    int order = slice_compare(a->caption, b->caption);
    if (!order) order = (a->basic_latin > b->basic_latin) - (a->basic_latin < b->basic_latin);
    if (!order) order = slice_compare(a->original, b->original);
    return order ? order : (a->fill > b->fill) - (a->fill < b->fill);
}
struct program_entry program_entry_clone(const struct program_entry *x) {
    return *x;
}
bool program_entry_equal(const struct program_entry *a, const struct program_entry *b) {
    return a->page == b->page && a->name == b->name && a->caption == b->caption && a->end == b->end && a->fill == b->fill && a->basic_latin == b->basic_latin;
}
int program_entry_compare(const struct program_entry *a, const struct program_entry *b) {
    int order = (a->page > b->page) - (a->page < b->page);
    if (!order) order = (a->name > b->name) - (a->name < b->name);
    if (!order) order = (a->caption > b->caption) - (a->caption < b->caption);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->fill > b->fill) - (a->fill < b->fill);
    return order ? order : (a->basic_latin > b->basic_latin) - (a->basic_latin < b->basic_latin);
}
struct program_entry_list program_entry_list_clone(struct program_entry_list x) {
    struct program_entry_list copy = COPY(x);
    return copy;
}
bool program_entry_list_equal(struct program_entry_list a, struct program_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(program_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int program_entry_list_compare(struct program_entry_list a, struct program_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = program_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_plan_program_rows core_plan_program_rows_clone(const struct core_plan_program_rows *x) {
    struct core_plan_program_rows copy = *x;
    copy.index = program_entry_list_clone(copy.index);
    copy.pages = slice_list_clone(copy.pages);
    return copy;
}
bool core_plan_program_rows_equal(const struct core_plan_program_rows *a, const struct core_plan_program_rows *b) {
    return program_entry_list_equal(a->index, b->index) && slice_list_equal(a->pages, b->pages);
}
int core_plan_program_rows_compare(const struct core_plan_program_rows *a, const struct core_plan_program_rows *b) {
    int order = program_entry_list_compare(a->index, b->index);
    return order ? order : slice_list_compare(a->pages, b->pages);
}
struct program_column program_column_clone(struct program_column x) {
    return x;
}
bool program_column_equal(struct program_column a, struct program_column b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PROGRAM_COLUMN_FIELD:
        return a.field == b.field;
    default:
        return true;
    }
}
int program_column_compare(struct program_column a, struct program_column b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PROGRAM_COLUMN_FIELD: {
        return (a.field > b.field) - (a.field < b.field);
    }
    default:
        return 0;
    }
}
struct program_fill program_fill_clone(struct program_fill x) {
    return x;
}
bool program_fill_equal(struct program_fill a, struct program_fill b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PROGRAM_FILL_CONSTANT:
        return a.constant == b.constant;
    case PROGRAM_FILL_COLUMN:
        return program_column_equal(a.column, b.column);
    default:
        return true;
    }
}
int program_fill_compare(struct program_fill a, struct program_fill b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PROGRAM_FILL_CONSTANT: {
        return (a.constant > b.constant) - (a.constant < b.constant);
    }
    case PROGRAM_FILL_COLUMN: {
        return program_column_compare(a.column, b.column);
    }
    default:
        return 0;
    }
}
struct program_part_list program_part_list_clone(struct program_part_list x) {
    struct program_part_list copy = COPY(x);
    return copy;
}
bool program_part_list_equal(struct program_part_list a, struct program_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(program_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int program_part_list_compare(struct program_part_list a, struct program_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = program_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_list_core_plan_program_rows_shared_pair plan_value_list_core_plan_program_rows_shared_pair_clone(const struct plan_value_list_core_plan_program_rows_shared_pair *x) {
    struct plan_value_list_core_plan_program_rows_shared_pair copy = *x;
    copy.first = plan_value_list_clone(copy.first);
    copy.second = SHARE(copy.second);
    return copy;
}
bool plan_value_list_core_plan_program_rows_shared_pair_equal(const struct plan_value_list_core_plan_program_rows_shared_pair *a, const struct plan_value_list_core_plan_program_rows_shared_pair *b) {
    return plan_value_list_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && core_plan_program_rows_equal(a->second, b->second)));
}
int plan_value_list_core_plan_program_rows_shared_pair_compare(const struct plan_value_list_core_plan_program_rows_shared_pair *a, const struct plan_value_list_core_plan_program_rows_shared_pair *b) {
    int order = plan_value_list_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : core_plan_program_rows_compare(a->second, b->second));
}
struct plan_value_list_core_plan_program_rows_shared_pair_option plan_value_list_core_plan_program_rows_shared_pair_option_clone(struct plan_value_list_core_plan_program_rows_shared_pair_option x) {
    struct plan_value_list_core_plan_program_rows_shared_pair_option copy = x;
    if (copy.some) copy.value = plan_value_list_core_plan_program_rows_shared_pair_clone(&copy.value);
    return copy;
}
bool plan_value_list_core_plan_program_rows_shared_pair_option_equal(struct plan_value_list_core_plan_program_rows_shared_pair_option a, struct plan_value_list_core_plan_program_rows_shared_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_list_core_plan_program_rows_shared_pair_equal(&a.value, &b.value));
}
int plan_value_list_core_plan_program_rows_shared_pair_option_compare(struct plan_value_list_core_plan_program_rows_shared_pair_option a, struct plan_value_list_core_plan_program_rows_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_list_core_plan_program_rows_shared_pair_compare(&a.value, &b.value);
}
struct program_bound program_bound_clone(const struct program_bound *x) {
    struct program_bound copy = *x;
    copy.template = program_part_list_clone(copy.template);
    copy.cached = plan_value_list_core_plan_program_rows_shared_pair_option_clone(copy.cached);
    return copy;
}
bool program_bound_equal(const struct program_bound *a, const struct program_bound *b) {
    return slice_equal(a->name, b->name) && program_column_equal(a->key, b->key) && program_fill_equal(a->fill, b->fill) && program_part_list_equal(a->template, b->template) && plan_value_list_core_plan_program_rows_shared_pair_option_equal(a->cached, b->cached);
}
int program_bound_compare(const struct program_bound *a, const struct program_bound *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = program_column_compare(a->key, b->key);
    if (!order) order = program_fill_compare(a->fill, b->fill);
    if (!order) order = program_part_list_compare(a->template, b->template);
    return order ? order : plan_value_list_core_plan_program_rows_shared_pair_option_compare(a->cached, b->cached);
}
struct program_source program_source_clone(const struct program_source *x) {
    struct program_source copy = *x;
    switch (copy.kind) {
    case PROGRAM_SOURCE_LITERAL:
        copy.literal = SHARE(copy.literal);
        break;
    case PROGRAM_SOURCE_SLOT:
        copy.slot = program_bound_clone(&copy.slot);
        break;
    default:
        break;
    }
    return copy;
}
bool program_source_equal(const struct program_source *a, const struct program_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROGRAM_SOURCE_LITERAL:
        return (a->literal == b->literal || (a->literal && b->literal && core_plan_program_rows_equal(a->literal, b->literal)));
    case PROGRAM_SOURCE_SLOT:
        return program_bound_equal(&a->slot, &b->slot);
    default:
        return true;
    }
}
int program_source_compare(const struct program_source *a, const struct program_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROGRAM_SOURCE_LITERAL: {
        return (!a->literal || !b->literal ? !!a->literal - !!b->literal : core_plan_program_rows_compare(a->literal, b->literal));
    }
    case PROGRAM_SOURCE_SLOT: {
        return program_bound_compare(&a->slot, &b->slot);
    }
    default:
        return 0;
    }
}
struct program_program program_program_clone(const struct program_program *x) {
    struct program_program copy = *x;
    copy.source = program_source_clone(&copy.source);
    return copy;
}
bool program_program_equal(const struct program_program *a, const struct program_program *b) {
    return a->height == b->height && program_source_equal(&a->source, &b->source) && slice_u32_pair_option_equal(a->selection, b->selection);
}
int program_program_compare(const struct program_program *a, const struct program_program *b) {
    int order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = program_source_compare(&a->source, &b->source);
    return order ? order : slice_u32_pair_option_compare(a->selection, b->selection);
}
struct program_snapshot program_snapshot_clone(const struct program_snapshot *x) {
    struct program_snapshot copy = *x;
    copy.rows = SHARE(copy.rows);
    return copy;
}
bool program_snapshot_equal(const struct program_snapshot *a, const struct program_snapshot *b) {
    return a->live == b->live && a->opening == b->opening && a->height == b->height && (a->rows == b->rows || (a->rows && b->rows && core_plan_program_rows_equal(a->rows, b->rows))) && size_u32_pair_option_equal(a->selected, b->selected) && program_column_equal(a->key, b->key);
}
int program_snapshot_compare(const struct program_snapshot *a, const struct program_snapshot *b) {
    int order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->opening > b->opening) - (a->opening < b->opening);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (!a->rows || !b->rows ? !!a->rows - !!b->rows : core_plan_program_rows_compare(a->rows, b->rows));
    if (!order) order = size_u32_pair_option_compare(a->selected, b->selected);
    return order ? order : program_column_compare(a->key, b->key);
}
struct handoff handoff_clone(const struct handoff *x) {
    struct handoff copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool handoff_equal(const struct handoff *a, const struct handoff *b) {
    return (a->value == b->value || (a->value && b->value && core_plan_program_rows_equal(a->value, b->value)));
}
int handoff_compare(const struct handoff *a, const struct handoff *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : core_plan_program_rows_compare(a->value, b->value));
}
struct handoff_option handoff_option_clone(struct handoff_option x) {
    struct handoff_option copy = x;
    if (copy.some) copy.value = handoff_clone(&copy.value);
    return copy;
}
bool handoff_option_equal(struct handoff_option a, struct handoff_option b) {
    return a.some == b.some && (!a.some || handoff_equal(&a.value, &b.value));
}
int handoff_option_compare(struct handoff_option a, struct handoff_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return handoff_compare(&a.value, &b.value);
}
struct program_opening program_opening_clone(const struct program_opening *x) {
    struct program_opening copy = *x;
    copy.table = program_snapshot_clone(&copy.table);
    copy.handoff = handoff_option_clone(copy.handoff);
    return copy;
}
bool program_opening_equal(const struct program_opening *a, const struct program_opening *b) {
    return program_snapshot_equal(&a->table, &b->table) && a->size == b->size && a->ink == b->ink && handoff_option_equal(a->handoff, b->handoff);
}
int program_opening_compare(const struct program_opening *a, const struct program_opening *b) {
    int order = program_snapshot_compare(&a->table, &b->table);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->ink > b->ink) - (a->ink < b->ink);
    return order ? order : handoff_option_compare(a->handoff, b->handoff);
}
struct program_program_option program_program_option_clone(struct program_program_option x) {
    struct program_program_option copy = x;
    if (copy.some) copy.value = program_program_clone(&copy.value);
    return copy;
}
bool program_program_option_equal(struct program_program_option a, struct program_program_option b) {
    return a.some == b.some && (!a.some || program_program_equal(&a.value, &b.value));
}
int program_program_option_compare(struct program_program_option a, struct program_program_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return program_program_compare(&a.value, &b.value);
}
struct program_program_option_option program_program_option_option_clone(struct program_program_option_option x) {
    struct program_program_option_option copy = x;
    if (copy.some) copy.value = program_program_option_clone(copy.value);
    return copy;
}
bool program_program_option_option_equal(struct program_program_option_option a, struct program_program_option_option b) {
    return a.some == b.some && (!a.some || program_program_option_equal(a.value, b.value));
}
int program_program_option_option_compare(struct program_program_option_option a, struct program_program_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return program_program_option_compare(a.value, b.value);
}
struct program_visit program_visit_clone(const struct program_visit *x) {
    struct program_visit copy = *x;
    copy.opening = handoff_option_clone(copy.opening);
    copy.program = program_program_option_option_clone(copy.program);
    return copy;
}
bool program_visit_equal(const struct program_visit *a, const struct program_visit *b) {
    return handoff_option_equal(a->opening, b->opening) && program_program_option_option_equal(a->program, b->program);
}
int program_visit_compare(const struct program_visit *a, const struct program_visit *b) {
    int order = handoff_option_compare(a->opening, b->opening);
    return order ? order : program_program_option_option_compare(a->program, b->program);
}
struct core_plan_program_input core_plan_program_input_clone(struct core_plan_program_input x) {
    struct core_plan_program_input copy = x;
    switch (copy.kind) {
    case CORE_PLAN_PROGRAM_INPUT_FIELDS:
        copy.fields = slice_list_clone(copy.fields);
        break;
    default:
        break;
    }
    return copy;
}
bool core_plan_program_input_equal(struct core_plan_program_input a, struct core_plan_program_input b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORE_PLAN_PROGRAM_INPUT_LITERAL:
        return slice_equal(a.literal, b.literal);
    case CORE_PLAN_PROGRAM_INPUT_FIELDS:
        return slice_list_equal(a.fields, b.fields);
    case CORE_PLAN_PROGRAM_INPUT_LIVE:
        return (a.live == b.live || (a.live && b.live && plan_value_equal(a.live, b.live)));
    default:
        return true;
    }
}
int core_plan_program_input_compare(struct core_plan_program_input a, struct core_plan_program_input b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORE_PLAN_PROGRAM_INPUT_LITERAL: {
        return slice_compare(a.literal, b.literal);
    }
    case CORE_PLAN_PROGRAM_INPUT_FIELDS: {
        return slice_list_compare(a.fields, b.fields);
    }
    case CORE_PLAN_PROGRAM_INPUT_LIVE: {
        return (!a.live || !b.live ? !!a.live - !!b.live : plan_value_compare(a.live, b.live));
    }
    default:
        return 0;
    }
}
struct program_part program_part_clone(const struct program_part *x) {
    return *x;
}
bool program_part_equal(const struct program_part *a, const struct program_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROGRAM_PART_TEXT:
        return slice_equal(a->text, b->text);
    case PROGRAM_PART_COLUMN:
        return program_column_equal(a->column, b->column);
    case PROGRAM_PART_INDEX:
        return a->index == b->index;
    default:
        return true;
    }
}
int program_part_compare(const struct program_part *a, const struct program_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROGRAM_PART_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case PROGRAM_PART_COLUMN: {
        return program_column_compare(a->column, b->column);
    }
    case PROGRAM_PART_INDEX: {
        return (a->index > b->index) - (a->index < b->index);
    }
    default:
        return 0;
    }
}
struct time_request time_request_clone(const struct time_request *x) {
    return *x;
}
bool time_request_equal(const struct time_request *a, const struct time_request *b) {
    return a->datetime == b->datetime && a->now == b->now && slice_equal(a->format, b->format) && a->utc_offset == b->utc_offset;
}
int time_request_compare(const struct time_request *a, const struct time_request *b) {
    int order = (a->datetime > b->datetime) - (a->datetime < b->datetime);
    if (!order) order = (a->now > b->now) - (a->now < b->now);
    if (!order) order = slice_compare(a->format, b->format);
    return order ? order : (a->utc_offset > b->utc_offset) - (a->utc_offset < b->utc_offset);
}
struct time_context time_context_clone(const struct time_context *x) {
    return *x;
}
bool time_context_equal(const struct time_context *a, const struct time_context *b) {
    return a->epoch_at_zero == b->epoch_at_zero && a->utc_offset == b->utc_offset && slice_equal(a->locale, b->locale) && slice_equal(a->time_zone, b->time_zone);
}
int time_context_compare(const struct time_context *a, const struct time_context *b) {
    int order = (a->epoch_at_zero > b->epoch_at_zero) - (a->epoch_at_zero < b->epoch_at_zero);
    if (!order) order = (a->utc_offset > b->utc_offset) - (a->utc_offset < b->utc_offset);
    if (!order) order = slice_compare(a->locale, b->locale);
    return order ? order : slice_compare(a->time_zone, b->time_zone);
}
struct live_node live_node_clone(const struct live_node *x) {
    return *x;
}
bool live_node_equal(const struct live_node *a, const struct live_node *b) {
    return a->is_time == b->is_time && f64_option_equal(a->datetime, b->datetime) && u8_option_equal(a->format, b->format) && f64_option_equal(a->due, b->due) && slice_option_equal(a->text, b->text) && slice_option_equal(a->reserve, b->reserve) && a->duration_shape == b->duration_shape;
}
int live_node_compare(const struct live_node *a, const struct live_node *b) {
    int order = (a->is_time > b->is_time) - (a->is_time < b->is_time);
    if (!order) order = f64_option_compare(a->datetime, b->datetime);
    if (!order) order = u8_option_compare(a->format, b->format);
    if (!order) order = f64_option_compare(a->due, b->due);
    if (!order) order = slice_option_compare(a->text, b->text);
    if (!order) order = slice_option_compare(a->reserve, b->reserve);
    return order ? order : (a->duration_shape > b->duration_shape) - (a->duration_shape < b->duration_shape);
}
struct live_time_interval live_time_interval_clone(const struct live_time_interval *x) {
    return *x;
}
bool live_time_interval_equal(const struct live_time_interval *a, const struct live_time_interval *b) {
    return f64_option_equal(a->start, b->start) && f64_option_equal(a->end, b->end) && f64_option_equal(a->value, b->value) && f64_option_equal(a->due, b->due);
}
int live_time_interval_compare(const struct live_time_interval *a, const struct live_time_interval *b) {
    int order = f64_option_compare(a->start, b->start);
    if (!order) order = f64_option_compare(a->end, b->end);
    if (!order) order = f64_option_compare(a->value, b->value);
    return order ? order : f64_option_compare(a->due, b->due);
}
struct live_times live_times_clone(const struct live_times *x) {
    struct live_times copy = *x;
    copy.context = SHARE(copy.context);
    copy.nodes = ordered_ordered_slot_id_live_node_clone(&copy.nodes);
    copy.intervals = SHARE(copy.intervals);
    return copy;
}
bool live_times_equal(const struct live_times *a, const struct live_times *b) {
    return (a->context == b->context || (a->context && b->context && time_context_equal(a->context, b->context))) && a->context_changed == b->context_changed && (a->columns == b->columns || (a->columns && b->columns && column_link_equal(a->columns, b->columns))) && ordered_ordered_slot_id_live_node_equal(&a->nodes, &b->nodes) && (a->intervals == b->intervals || (a->intervals && b->intervals && slot_id_live_time_interval_map_equal((*a->intervals), (*b->intervals)))) && f64_option_equal(a->next_due, b->next_due);
}
int live_times_compare(const struct live_times *a, const struct live_times *b) {
    int order = (!a->context || !b->context ? !!a->context - !!b->context : time_context_compare(a->context, b->context));
    if (!order) order = (a->context_changed > b->context_changed) - (a->context_changed < b->context_changed);
    if (!order) order = (!a->columns || !b->columns ? !!a->columns - !!b->columns : column_link_compare(a->columns, b->columns));
    if (!order) order = ordered_ordered_slot_id_live_node_compare(&a->nodes, &b->nodes);
    if (!order) order = (!a->intervals || !b->intervals ? !!a->intervals - !!b->intervals : slot_id_live_time_interval_map_compare((*a->intervals), (*b->intervals)));
    return order ? order : f64_option_compare(a->next_due, b->next_due);
}
struct computed_declaration_list computed_declaration_list_clone(struct computed_declaration_list x) {
    struct computed_declaration_list copy = COPY(x);
    EACH (item, copy) *item = computed_declaration_clone(item);
    return copy;
}
bool computed_declaration_list_equal(struct computed_declaration_list a, struct computed_declaration_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(computed_declaration_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int computed_declaration_list_compare(struct computed_declaration_list a, struct computed_declaration_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = computed_declaration_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dials_dialed_list dials_dialed_list_clone(struct dials_dialed_list x) {
    struct dials_dialed_list copy = COPY(x);
    EACH (item, copy) *item = dials_dialed_clone(item);
    return copy;
}
bool dials_dialed_list_equal(struct dials_dialed_list a, struct dials_dialed_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dials_dialed_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dials_dialed_list_compare(struct dials_dialed_list a, struct dials_dialed_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dials_dialed_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct moded moded_clone(const struct moded *x) {
    struct moded copy = *x;
    copy.by = u8_list_clone(copy.by);
    copy.values = computed_declaration_list_clone(copy.values);
    copy.dials = dials_dialed_list_clone(copy.dials);
    return copy;
}
bool moded_equal(const struct moded *a, const struct moded *b) {
    return u8_list_equal(a->by, b->by) && computed_declaration_list_equal(a->values, b->values) && dials_dialed_list_equal(a->dials, b->dials);
}
int moded_compare(const struct moded *a, const struct moded *b) {
    int order = u8_list_compare(a->by, b->by);
    if (!order) order = computed_declaration_list_compare(a->values, b->values);
    return order ? order : dials_dialed_list_compare(a->dials, b->dials);
}
struct modes_axis modes_axis_clone(const struct modes_axis *x) {
    return *x;
}
bool modes_axis_equal(const struct modes_axis *a, const struct modes_axis *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->values, b->values) && a->count == b->count && a->shift == b->shift && a->mask == b->mask;
}
int modes_axis_compare(const struct modes_axis *a, const struct modes_axis *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->values, b->values);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    if (!order) order = (a->shift > b->shift) - (a->shift < b->shift);
    return order ? order : (a->mask > b->mask) - (a->mask < b->mask);
}
struct anim_easing anim_easing_clone(const struct anim_easing *x) {
    struct anim_easing copy = *x;
    switch (copy.kind) {
    case ANIM_EASING_PIECEWISE_LINEAR:
        copy.piecewise_linear = u32_x2_list_clone(copy.piecewise_linear);
        break;
    default:
        break;
    }
    return copy;
}
bool anim_easing_equal(const struct anim_easing *a, const struct anim_easing *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ANIM_EASING_CUBIC_BEZIER:
        return u32_x4_equal(&a->cubic_bezier, &b->cubic_bezier);
    case ANIM_EASING_PIECEWISE_LINEAR:
        return u32_x2_list_equal(a->piecewise_linear, b->piecewise_linear);
    default:
        return true;
    }
}
int anim_easing_compare(const struct anim_easing *a, const struct anim_easing *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ANIM_EASING_CUBIC_BEZIER: {
        return u32_x4_compare(&a->cubic_bezier, &b->cubic_bezier);
    }
    case ANIM_EASING_PIECEWISE_LINEAR: {
        return u32_x2_list_compare(a->piecewise_linear, b->piecewise_linear);
    }
    default:
        return 0;
    }
}
struct anim_easing_option anim_easing_option_clone(struct anim_easing_option x) {
    struct anim_easing_option copy = x;
    if (copy.some) copy.value = anim_easing_clone(&copy.value);
    return copy;
}
bool anim_easing_option_equal(struct anim_easing_option a, struct anim_easing_option b) {
    return a.some == b.some && (!a.some || anim_easing_equal(&a.value, &b.value));
}
int anim_easing_option_compare(struct anim_easing_option a, struct anim_easing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return anim_easing_compare(&a.value, &b.value);
}
struct anim_stop anim_stop_clone(const struct anim_stop *x) {
    struct anim_stop copy = *x;
    copy.easing = anim_easing_option_clone(copy.easing);
    return copy;
}
bool anim_stop_equal(const struct anim_stop *a, const struct anim_stop *b) {
    return a->offset == b->offset && anim_easing_option_equal(a->easing, b->easing) && u32_option_equal(a->opacity, b->opacity) && u32_x4_option_equal(a->translate, b->translate) && u32_x2_option_equal(a->scale, b->scale) && u32_option_equal(a->rotate, b->rotate) && u32_x2_option_equal(a->background, b->background);
}
int anim_stop_compare(const struct anim_stop *a, const struct anim_stop *b) {
    int order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = anim_easing_option_compare(a->easing, b->easing);
    if (!order) order = u32_option_compare(a->opacity, b->opacity);
    if (!order) order = u32_x4_option_compare(a->translate, b->translate);
    if (!order) order = u32_x2_option_compare(a->scale, b->scale);
    if (!order) order = u32_option_compare(a->rotate, b->rotate);
    return order ? order : u32_x2_option_compare(a->background, b->background);
}
struct anim_stop_list anim_stop_list_clone(struct anim_stop_list x) {
    struct anim_stop_list copy = COPY(x);
    EACH (item, copy) *item = anim_stop_clone(item);
    return copy;
}
bool anim_stop_list_equal(struct anim_stop_list a, struct anim_stop_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(anim_stop_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int anim_stop_list_compare(struct anim_stop_list a, struct anim_stop_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = anim_stop_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct anim_entry anim_entry_clone(const struct anim_entry *x) {
    struct anim_entry copy = *x;
    copy.easing = anim_easing_clone(&copy.easing);
    copy.stops = anim_stop_list_clone(copy.stops);
    return copy;
}
bool anim_entry_equal(const struct anim_entry *a, const struct anim_entry *b) {
    return slice_equal(a->name, b->name) && a->duration_ms == b->duration_ms && a->delay_ms == b->delay_ms && a->iterations == b->iterations && a->infinite == b->infinite && a->paused == b->paused && a->direction == b->direction && a->fill_mode == b->fill_mode && anim_easing_equal(&a->easing, &b->easing) && anim_stop_list_equal(a->stops, b->stops);
}
int anim_entry_compare(const struct anim_entry *a, const struct anim_entry *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->duration_ms > b->duration_ms) - (a->duration_ms < b->duration_ms);
    if (!order) order = (a->delay_ms > b->delay_ms) - (a->delay_ms < b->delay_ms);
    if (!order) order = (a->iterations > b->iterations) - (a->iterations < b->iterations);
    if (!order) order = (a->infinite > b->infinite) - (a->infinite < b->infinite);
    if (!order) order = (a->paused > b->paused) - (a->paused < b->paused);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->fill_mode > b->fill_mode) - (a->fill_mode < b->fill_mode);
    if (!order) order = anim_easing_compare(&a->easing, &b->easing);
    return order ? order : anim_stop_list_compare(a->stops, b->stops);
}
struct rotation rotation_clone(struct rotation x) {
    return x;
}
bool rotation_equal(struct rotation a, struct rotation b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ROTATION_AXIS:
        return f32_x3_equal(&a.axis.name, &b.axis.name) && a.axis.value == b.axis.value;
    default:
        return true;
    }
}
int rotation_compare(struct rotation a, struct rotation b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ROTATION_AXIS: {
        int order = f32_x3_compare(&a.axis.name, &b.axis.name);
        return order ? order : (a.axis.value > b.axis.value) - (a.axis.value < b.axis.value);
    }
    default:
        return 0;
    }
}
struct timeline_inputs timeline_inputs_clone(const struct timeline_inputs *x) {
    struct timeline_inputs copy = *x;
    copy.scope = u32_list_clone(copy.scope);
    return copy;
}
bool timeline_inputs_equal(const struct timeline_inputs *a, const struct timeline_inputs *b) {
    return a->source == b->source && a->horizontal == b->horizontal && a->drag == b->drag && u32_list_equal(a->scope, b->scope) && a->consumer == b->consumer && f32_x2_u8_pair_option_equal(a->range, b->range);
}
int timeline_inputs_compare(const struct timeline_inputs *a, const struct timeline_inputs *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    if (!order) order = (a->horizontal > b->horizontal) - (a->horizontal < b->horizontal);
    if (!order) order = (a->drag > b->drag) - (a->drag < b->drag);
    if (!order) order = u32_list_compare(a->scope, b->scope);
    if (!order) order = (a->consumer > b->consumer) - (a->consumer < b->consumer);
    return order ? order : f32_x2_u8_pair_option_compare(a->range, b->range);
}
struct mounts_entries mounts_entries_clone(const struct mounts_entries *x) {
    struct mounts_entries copy = *x;
    copy.bodies = component_uses_row_ref_bool_pair_list_clone(copy.bodies);
    copy.fills = component_uses_row_ref_list_clone(copy.fills);
    return copy;
}
bool mounts_entries_equal(const struct mounts_entries *a, const struct mounts_entries *b) {
    return component_uses_row_ref_bool_pair_list_equal(a->bodies, b->bodies) && component_uses_row_ref_list_equal(a->fills, b->fills);
}
int mounts_entries_compare(const struct mounts_entries *a, const struct mounts_entries *b) {
    int order = component_uses_row_ref_bool_pair_list_compare(a->bodies, b->bodies);
    return order ? order : component_uses_row_ref_list_compare(a->fills, b->fills);
}
struct u32_mounts_entries_map u32_mounts_entries_map_clone(struct u32_mounts_entries_map x) {
    struct u32_mounts_entries_map copy = COPY(x);
    EACH (item, copy) {
        item->value = mounts_entries_clone(&item->value);
    }
    return copy;
}
bool u32_mounts_entries_map_equal(struct u32_mounts_entries_map a, struct u32_mounts_entries_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && mounts_entries_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_mounts_entries_map_compare(struct u32_mounts_entries_map a, struct u32_mounts_entries_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = mounts_entries_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mounts_calls mounts_calls_clone(const struct mounts_calls *x) {
    struct mounts_calls copy = *x;
    copy.entries = u32_mounts_entries_map_clone(copy.entries);
    copy.outlets = u32_component_slots_row_ref_list_map_clone(copy.outlets);
    copy.carriers = bool_list_option_clone(copy.carriers);
    copy.linked = u32_u32_pair_bool_map_clone(copy.linked);
    copy.forwarding = u32_u32_pair_component_uses_row_ref_list_map_clone(copy.forwarding);
    return copy;
}
bool mounts_calls_equal(const struct mounts_calls *a, const struct mounts_calls *b) {
    return u32_mounts_entries_map_equal(a->entries, b->entries) && u32_component_slots_row_ref_list_map_equal(a->outlets, b->outlets) && bool_list_option_equal(a->carriers, b->carriers) && u32_u32_pair_bool_map_equal(a->linked, b->linked) && u32_u32_pair_component_uses_row_ref_list_map_equal(a->forwarding, b->forwarding);
}
int mounts_calls_compare(const struct mounts_calls *a, const struct mounts_calls *b) {
    int order = u32_mounts_entries_map_compare(a->entries, b->entries);
    if (!order) order = u32_component_slots_row_ref_list_map_compare(a->outlets, b->outlets);
    if (!order) order = bool_list_option_compare(a->carriers, b->carriers);
    if (!order) order = u32_u32_pair_bool_map_compare(a->linked, b->linked);
    return order ? order : u32_u32_pair_component_uses_row_ref_list_map_compare(a->forwarding, b->forwarding);
}
struct mounts_calls_box_option mounts_calls_box_option_clone(struct mounts_calls_box_option x) {
    struct mounts_calls_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(mounts_calls_clone(copy.value)) : nullptr;
    return copy;
}
bool mounts_calls_box_option_equal(struct mounts_calls_box_option a, struct mounts_calls_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && mounts_calls_equal(a.value, b.value))));
}
int mounts_calls_box_option_compare(struct mounts_calls_box_option a, struct mounts_calls_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : mounts_calls_compare(a.value, b.value));
}
struct component_cache component_cache_clone(const struct component_cache *x) {
    struct component_cache copy = *x;
    copy.calls = mounts_calls_box_option_clone(copy.calls);
    copy.independent = u32_bool_pair_bool_map_clone(copy.independent);
    return copy;
}
bool component_cache_equal(const struct component_cache *a, const struct component_cache *b) {
    return mounts_calls_box_option_equal(a->calls, b->calls) && a->scanned == b->scanned && u32_bool_pair_bool_map_equal(a->independent, b->independent);
}
int component_cache_compare(const struct component_cache *a, const struct component_cache *b) {
    int order = mounts_calls_box_option_compare(a->calls, b->calls);
    if (!order) order = (a->scanned > b->scanned) - (a->scanned < b->scanned);
    return order ? order : u32_bool_pair_bool_map_compare(a->independent, b->independent);
}
struct mounts_mounts mounts_mounts_clone(const struct mounts_mounts *x) {
    return *x;
}
bool mounts_mounts_equal(const struct mounts_mounts *a, const struct mounts_mounts *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && (a->components == b->components || (a->components && b->components && component_cache_equal(a->components, b->components)));
}
int mounts_mounts_compare(const struct mounts_mounts *a, const struct mounts_mounts *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    return order ? order : (!a->components || !b->components ? !!a->components - !!b->components : component_cache_compare(a->components, b->components));
}
struct branches branches_clone(const struct branches *x) {
    struct branches copy = *x;
    copy.seen = u32_set_clone(copy.seen);
    copy.nodes = u32_u32_bool_pair_option_pair_set_clone(copy.nodes);
    copy.arms = u32_u32_bool_pair_option_bool_triple_set_clone(copy.arms);
    copy.waiting = u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_clone(copy.waiting);
    copy.stack = u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_clone(copy.stack);
    return copy;
}
bool branches_equal(const struct branches *a, const struct branches *b) {
    return u32_set_equal(a->seen, b->seen) && u32_u32_bool_pair_option_pair_set_equal(a->nodes, b->nodes) && u32_u32_bool_pair_option_bool_triple_set_equal(a->arms, b->arms) && u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_equal(a->waiting, b->waiting) && u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_equal(a->stack, b->stack);
}
int branches_compare(const struct branches *a, const struct branches *b) {
    int order = u32_set_compare(a->seen, b->seen);
    if (!order) order = u32_u32_bool_pair_option_pair_set_compare(a->nodes, b->nodes);
    if (!order) order = u32_u32_bool_pair_option_bool_triple_set_compare(a->arms, b->arms);
    if (!order) order = u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_compare(a->waiting, b->waiting);
    return order ? order : u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_compare(a->stack, b->stack);
}
struct panel_command panel_command_clone(const struct panel_command *x) {
    return *x;
}
bool panel_command_equal(const struct panel_command *a, const struct panel_command *b) {
    return slice_equal(a->target, b->target) && slice_option_equal(a->source, b->source) && a->opens == b->opens;
}
int panel_command_compare(const struct panel_command *a, const struct panel_command *b) {
    int order = slice_compare(a->target, b->target);
    if (!order) order = slice_option_compare(a->source, b->source);
    return order ? order : (a->opens > b->opens) - (a->opens < b->opens);
}
struct admission_host_option admission_host_option_clone(struct admission_host_option x) {
    return x;
}
bool admission_host_option_equal(struct admission_host_option a, struct admission_host_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int admission_host_option_compare(struct admission_host_option a, struct admission_host_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct native_tables native_tables_clone(const struct native_tables *x) {
    return *x;
}
bool native_tables_equal(const struct native_tables *a, const struct native_tables *b) {
    return true
#if CORE_PLAN_DESKTOP_AUDIO
        && a->desktop_audio == b->desktop_audio
        && a->desktop_video == b->desktop_video
        && a->media_time == b->media_time
        && a->media_seek == b->media_seek
        && a->media_volume == b->media_volume
        && a->media_rate == b->media_rate
#endif
#if CORE_PLAN_TEXT_EXPORT
        && a->text_export == b->text_export
#endif
#if CORE_PLAN_RANGE_TEXT
        && a->range_text == b->range_text
#endif
#if CORE_PLAN_SCROLL_SPACING
        && a->scroll_spacing == b->scroll_spacing
#endif
#if CORE_PLAN_WEB_LINKS
        && a->web_links == b->web_links
#endif
#if CORE_PLAN_KEPT_WINDOW
        && a->kept_window == b->kept_window
#endif
#if CORE_PLAN_FULL_SCREEN
        && a->full_screen == b->full_screen
#endif
#if CORE_PLAN_POINTER_EVENTS
        && a->pointer_events == b->pointer_events
#endif
#if CORE_PLAN_FRAME_MOVES
        && a->frame_moves == b->frame_moves
#endif
#if CORE_PLAN_BEFORE_UNLOAD
        && a->before_unload == b->before_unload
#endif
#if CORE_PLAN_GTK_LIVE
        && a->live_delivery == b->live_delivery
#endif
        && a->mask == b->mask
        && a->sheet_headers == b->sheet_headers
        && a->style_snapshot == b->style_snapshot
        && a->preview == b->preview
        && a->record_commands == b->record_commands
        && a->unpainted == b->unpainted
        && a->vertical_text == b->vertical_text
        && a->selectable_paragraphs == b->selectable_paragraphs
        && a->selection_groups == b->selection_groups
#if !EXACT_CORE_PRODUCT || !EXACT_NATIVE || EXACT_LINUX
        && admission_host_option_equal(a->host, b->host)
#endif
#if EXACT_NATIVE
        && a->check == b->check
        && a->field == b->field
        && a->viewport == b->viewport
#endif
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
        && a->title == b->title
#endif
#if EXACT_NATIVE
        && a->effect == b->effect
        && a->dialog == b->dialog
        && a->dialog_part == b->dialog_part
        && a->snap == b->snap
        && a->presentation == b->presentation
#endif
        ;
}
int native_tables_compare(const struct native_tables *a, const struct native_tables *b) {
    int order = 0;
#if CORE_PLAN_DESKTOP_AUDIO
    if (!order) order = (a->desktop_audio > b->desktop_audio) - (a->desktop_audio < b->desktop_audio);
    if (!order) order = (a->desktop_video > b->desktop_video) - (a->desktop_video < b->desktop_video);
    if (!order) order = (a->media_time > b->media_time) - (a->media_time < b->media_time);
    if (!order) order = (a->media_seek > b->media_seek) - (a->media_seek < b->media_seek);
    if (!order) order = (a->media_volume > b->media_volume) - (a->media_volume < b->media_volume);
    if (!order) order = (a->media_rate > b->media_rate) - (a->media_rate < b->media_rate);
#endif
#if CORE_PLAN_TEXT_EXPORT
    if (!order) order = (a->text_export > b->text_export) - (a->text_export < b->text_export);
#endif
#if CORE_PLAN_RANGE_TEXT
    if (!order) order = (a->range_text > b->range_text) - (a->range_text < b->range_text);
#endif
#if CORE_PLAN_SCROLL_SPACING
    if (!order) order = (a->scroll_spacing > b->scroll_spacing) - (a->scroll_spacing < b->scroll_spacing);
#endif
#if CORE_PLAN_WEB_LINKS
    if (!order) order = (a->web_links > b->web_links) - (a->web_links < b->web_links);
#endif
#if CORE_PLAN_KEPT_WINDOW
    if (!order) order = (a->kept_window > b->kept_window) - (a->kept_window < b->kept_window);
#endif
#if CORE_PLAN_FULL_SCREEN
    if (!order) order = (a->full_screen > b->full_screen) - (a->full_screen < b->full_screen);
#endif
#if CORE_PLAN_POINTER_EVENTS
    if (!order) order = (a->pointer_events > b->pointer_events) - (a->pointer_events < b->pointer_events);
#endif
#if CORE_PLAN_FRAME_MOVES
    if (!order) order = (a->frame_moves > b->frame_moves) - (a->frame_moves < b->frame_moves);
#endif
#if CORE_PLAN_BEFORE_UNLOAD
    if (!order) order = (a->before_unload > b->before_unload) - (a->before_unload < b->before_unload);
#endif
#if CORE_PLAN_GTK_LIVE
    if (!order) order = (a->live_delivery > b->live_delivery) - (a->live_delivery < b->live_delivery);
#endif
    if (!order) order = (a->mask > b->mask) - (a->mask < b->mask);
    if (!order) order = 0;
    if (!order) order = (a->style_snapshot > b->style_snapshot) - (a->style_snapshot < b->style_snapshot);
    if (!order) order = (a->preview > b->preview) - (a->preview < b->preview);
    if (!order) order = (a->record_commands > b->record_commands) - (a->record_commands < b->record_commands);
    if (!order) order = (a->unpainted > b->unpainted) - (a->unpainted < b->unpainted);
    if (!order) order = (a->vertical_text > b->vertical_text) - (a->vertical_text < b->vertical_text);
    if (!order) order = (a->selectable_paragraphs > b->selectable_paragraphs) - (a->selectable_paragraphs < b->selectable_paragraphs);
    if (!order) order = (a->selection_groups > b->selection_groups) - (a->selection_groups < b->selection_groups);
#if !EXACT_CORE_PRODUCT || !EXACT_NATIVE || EXACT_LINUX
    if (!order) order = admission_host_option_compare(a->host, b->host);
#endif
#if EXACT_NATIVE
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
#endif
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
    if (!order) order = 0;
#endif
#if EXACT_NATIVE
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
#endif
    return order;
}
struct command_targets command_targets_clone(const struct command_targets *x) {
    struct command_targets copy = *x;
    copy.value = slice_u32_map_clone(copy.value);
    return copy;
}
bool command_targets_equal(const struct command_targets *a, const struct command_targets *b) {
    return slice_u32_map_equal(a->value, b->value);
}
int command_targets_compare(const struct command_targets *a, const struct command_targets *b) {
    return slice_u32_map_compare(a->value, b->value);
}
struct declared_targets declared_targets_clone(const struct declared_targets *x) {
    struct declared_targets copy = *x;
    copy.literal = command_targets_clone(&copy.literal);
    copy.dynamic = bindings_row_list_clone(copy.dynamic);
    return copy;
}
bool declared_targets_equal(const struct declared_targets *a, const struct declared_targets *b) {
    return command_targets_equal(&a->literal, &b->literal) && bindings_row_list_equal(a->dynamic, b->dynamic);
}
int declared_targets_compare(const struct declared_targets *a, const struct declared_targets *b) {
    int order = command_targets_compare(&a->literal, &b->literal);
    return order ? order : bindings_row_list_compare(a->dynamic, b->dynamic);
}
struct workspace_table workspace_table_clone(const struct workspace_table *x) {
    struct workspace_table copy = *x;
    copy.columns = slice_list_clone(copy.columns);
    return copy;
}
bool workspace_table_equal(const struct workspace_table *a, const struct workspace_table *b) {
    return slice_list_equal(a->columns, b->columns) && u32_option_equal(a->button, b->button);
}
int workspace_table_compare(const struct workspace_table *a, const struct workspace_table *b) {
    int order = slice_list_compare(a->columns, b->columns);
    return order ? order : u32_option_compare(a->button, b->button);
}
struct tint tint_clone(struct tint x) {
    return x;
}
bool tint_equal(struct tint a, struct tint b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TINT_PAIR:
        return u32_x2_equal(&a.pair, &b.pair);
    case TINT_ROLE:
        return a.role == b.role;
    default:
        return true;
    }
}
int tint_compare(struct tint a, struct tint b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TINT_PAIR: {
        return u32_x2_compare(&a.pair, &b.pair);
    }
    case TINT_ROLE: {
        return (a.role > b.role) - (a.role < b.role);
    }
    default:
        return 0;
    }
}
struct vector_color vector_color_clone(struct vector_color x) {
    return x;
}
bool vector_color_equal(struct vector_color a, struct vector_color b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case VECTOR_COLOR_PAIR:
        return u32_x2_equal(&a.pair, &b.pair);
    case VECTOR_COLOR_ROLE:
        return a.role == b.role;
    default:
        return true;
    }
}
int vector_color_compare(struct vector_color a, struct vector_color b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case VECTOR_COLOR_PAIR: {
        return u32_x2_compare(&a.pair, &b.pair);
    }
    case VECTOR_COLOR_ROLE: {
        return (a.role > b.role) - (a.role < b.role);
    }
    default:
        return 0;
    }
}
struct scope_color scope_color_clone(struct scope_color x) {
    return x;
}
bool scope_color_equal(struct scope_color a, struct scope_color b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCOPE_COLOR_ROLE:
        return a.role == b.role;
    case SCOPE_COLOR_PAIR:
        return u32_x2_equal(&a.pair, &b.pair);
    default:
        return true;
    }
}
int scope_color_compare(struct scope_color a, struct scope_color b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCOPE_COLOR_ROLE: {
        return (a.role > b.role) - (a.role < b.role);
    }
    case SCOPE_COLOR_PAIR: {
        return u32_x2_compare(&a.pair, &b.pair);
    }
    default:
        return 0;
    }
}
struct colour_scope colour_scope_clone(const struct colour_scope *x) {
    return *x;
}
bool colour_scope_equal(const struct colour_scope *a, const struct colour_scope *b) {
    return bool_option_equal(a->dark, b->dark)
        && scope_color_equal(a->accent, b->accent)
        && scope_color_equal(a->caret, b->caret)
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
        && a->smoothing == b->smoothing
#endif
        ;
}
int colour_scope_compare(const struct colour_scope *a, const struct colour_scope *b) {
    int order = 0;
    if (!order) order = bool_option_compare(a->dark, b->dark);
    if (!order) order = scope_color_compare(a->accent, b->accent);
    if (!order) order = scope_color_compare(a->caret, b->caret);
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    if (!order) order = (a->smoothing > b->smoothing) - (a->smoothing < b->smoothing);
#endif
    return order;
}
struct tint_option tint_option_clone(struct tint_option x) {
    return x;
}
bool tint_option_equal(struct tint_option a, struct tint_option b) {
    return a.some == b.some && (!a.some || tint_equal(a.value, b.value));
}
int tint_option_compare(struct tint_option a, struct tint_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tint_compare(a.value, b.value);
}
struct concentric_concentric concentric_concentric_clone(struct concentric_concentric x) {
    return x;
}
bool concentric_concentric_equal(struct concentric_concentric a, struct concentric_concentric b) {
    return a.corners == b.corners && (a.code == b.code || (a.code && b.code && concentric_following_equal(a.code, b.code)));
}
int concentric_concentric_compare(struct concentric_concentric a, struct concentric_concentric b) {
    int order = (a.corners > b.corners) - (a.corners < b.corners);
    return order ? order : (!a.code || !b.code ? !!a.code - !!b.code : concentric_following_compare(a.code, b.code));
}
struct vector_color_option vector_color_option_clone(struct vector_color_option x) {
    return x;
}
bool vector_color_option_equal(struct vector_color_option a, struct vector_color_option b) {
    return a.some == b.some && (!a.some || vector_color_equal(a.value, b.value));
}
int vector_color_option_compare(struct vector_color_option a, struct vector_color_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return vector_color_compare(a.value, b.value);
}
struct rotation_option rotation_option_clone(struct rotation_option x) {
    return x;
}
bool rotation_option_equal(struct rotation_option a, struct rotation_option b) {
    return a.some == b.some && (!a.some || rotation_equal(a.value, b.value));
}
int rotation_option_compare(struct rotation_option a, struct rotation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rotation_compare(a.value, b.value);
}
struct scope_color_option scope_color_option_clone(struct scope_color_option x) {
    return x;
}
bool scope_color_option_equal(struct scope_color_option a, struct scope_color_option b) {
    return a.some == b.some && (!a.some || scope_color_equal(a.value, b.value));
}
int scope_color_option_compare(struct scope_color_option a, struct scope_color_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scope_color_compare(a.value, b.value);
}
struct anim_entry_list_x2 anim_entry_list_x2_clone(const struct anim_entry_list_x2 *x) {
    struct anim_entry_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = anim_entry_list_clone(copy.at[i]);
    return copy;
}
bool anim_entry_list_x2_equal(const struct anim_entry_list_x2 *a, const struct anim_entry_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(anim_entry_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int anim_entry_list_x2_compare(const struct anim_entry_list_x2 *a, const struct anim_entry_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = anim_entry_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct paint_inputs paint_inputs_clone(const struct paint_inputs *x) {
    struct paint_inputs copy = *x;
    copy.shadows = core_plan_shadows_shadow_layer_list_clone(copy.shadows);
    copy.drop_shadows = core_plan_shadows_shadow_layer_list_clone(copy.drop_shadows);
    copy.gradient = SHARE(copy.gradient);
    copy.symbol_palette = u32_x3_list_option_clone(copy.symbol_palette);
    copy.animations = anim_entry_list_x2_clone(&copy.animations);
    copy.timeline = timeline_inputs_clone(&copy.timeline);
    return copy;
}
bool paint_inputs_equal(const struct paint_inputs *a, const struct paint_inputs *b) {
    return core_plan_shadows_shadow_layer_list_equal(a->shadows, b->shadows)
        && core_plan_shadows_shadow_layer_list_equal(a->drop_shadows, b->drop_shadows)
        && (a->text_shadow == b->text_shadow || (a->text_shadow && b->text_shadow && core_plan_shadows_shadow_layer_equal(a->text_shadow, b->text_shadow)))
        && u32_x2_equal(&a->background, &b->background)
        && (a->gradient == b->gradient || (a->gradient && b->gradient && linear_fill_equal(a->gradient, b->gradient)))
        && u8_x5_equal(&a->roles, &b->roles)
        && u32_x2_option_x4_equal(&a->borders, &b->borders)
#if EXACT_NATIVE
        && a->accent == b->accent
#endif
        && a->object_fit == b->object_fit
        && a->press_haptic == b->press_haptic
#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
        && a->popover_side == b->popover_side
#endif
        && f32_option_equal(a->foreground_blur, b->foreground_blur)
        && a->symbol_rendering == b->symbol_rendering
        && u32_x3_list_option_equal(a->symbol_palette, b->symbol_palette)
        && tint_option_equal(a->tint, b->tint)
        && f32_x2_x4_equal(&a->corners, &b->corners)
        && concentric_concentric_equal(a->concentric, b->concentric)
        && a->corners_written == b->corners_written
        && u32_x2_option_equal(a->placeholder, b->placeholder)
        && i32_option_equal(a->z_index, b->z_index)
        && f32_option_equal(a->opacity, b->opacity)
        && vector_color_option_equal(a->fill, b->fill)
        && vector_color_option_equal(a->stroke, b->stroke)
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        && f32_x10_equal(&a->vector_metrics, &b->vector_metrics)
        && slice_option_equal(a->dashes, b->dashes)
#endif
        && f32_x2_option_equal(a->translate, b->translate)
        && f32_x2_option_equal(a->translate_percent, b->translate_percent)
        && f32_option_equal(a->translate_z, b->translate_z)
        && f32_x2_option_equal(a->scale, b->scale)
        && rotation_option_equal(a->rotation, b->rotation)
        && bool_x2_equal(&a->skip_transition, &b->skip_transition)
        && (a->transition == b->transition || (a->transition && b->transition && css_list_equal(a->transition, b->transition)))
        && f32_option_equal(a->layout_duration, b->layout_duration)
        && f32_x2_option_equal(a->scale_origin, b->scale_origin)
        && u8_option_equal(a->color_scheme, b->color_scheme)
        && scope_color_option_equal(a->accent_color, b->accent_color)
        && scope_color_option_equal(a->caret_color, b->caret_color)
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
        && a->font_smoothing == b->font_smoothing
#endif
        && u32_x2_option_equal(a->glass_tint, b->glass_tint)
        && f32_option_equal(a->press_opacity, b->press_opacity)
        && f32_option_equal(a->press_opacity_to, b->press_opacity_to)
        && f32_option_equal(a->press_scale, b->press_scale)
        && u32_x2_option_equal(a->press_background_color, b->press_background_color)
        && u32_option_equal(a->press_owner, b->press_owner)
        && anim_entry_list_x2_equal(&a->animations, &b->animations)
        && timeline_inputs_equal(&a->timeline, &b->timeline)
        && a->scroll_edge_effect == b->scroll_edge_effect
        && a->scroll_edge_hidden == b->scroll_edge_hidden
        && a->cursor == b->cursor;
}
int paint_inputs_compare(const struct paint_inputs *a, const struct paint_inputs *b) {
    int order = 0;
    if (!order) order = core_plan_shadows_shadow_layer_list_compare(a->shadows, b->shadows);
    if (!order) order = core_plan_shadows_shadow_layer_list_compare(a->drop_shadows, b->drop_shadows);
    if (!order) order = (!a->text_shadow || !b->text_shadow ? !!a->text_shadow - !!b->text_shadow : core_plan_shadows_shadow_layer_compare(a->text_shadow, b->text_shadow));
    if (!order) order = u32_x2_compare(&a->background, &b->background);
    if (!order) order = (!a->gradient || !b->gradient ? !!a->gradient - !!b->gradient : linear_fill_compare(a->gradient, b->gradient));
    if (!order) order = u8_x5_compare(&a->roles, &b->roles);
    if (!order) order = u32_x2_option_x4_compare(&a->borders, &b->borders);
#if EXACT_NATIVE
    if (!order) order = (a->accent > b->accent) - (a->accent < b->accent);
#endif
    if (!order) order = (a->object_fit > b->object_fit) - (a->object_fit < b->object_fit);
    if (!order) order = (a->press_haptic > b->press_haptic) - (a->press_haptic < b->press_haptic);
#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
    if (!order) order = (a->popover_side > b->popover_side) - (a->popover_side < b->popover_side);
#endif
    if (!order) order = f32_option_compare(a->foreground_blur, b->foreground_blur);
    if (!order) order = (a->symbol_rendering > b->symbol_rendering) - (a->symbol_rendering < b->symbol_rendering);
    if (!order) order = u32_x3_list_option_compare(a->symbol_palette, b->symbol_palette);
    if (!order) order = tint_option_compare(a->tint, b->tint);
    if (!order) order = f32_x2_x4_compare(&a->corners, &b->corners);
    if (!order) order = concentric_concentric_compare(a->concentric, b->concentric);
    if (!order) order = (a->corners_written > b->corners_written) - (a->corners_written < b->corners_written);
    if (!order) order = u32_x2_option_compare(a->placeholder, b->placeholder);
    if (!order) order = i32_option_compare(a->z_index, b->z_index);
    if (!order) order = f32_option_compare(a->opacity, b->opacity);
    if (!order) order = vector_color_option_compare(a->fill, b->fill);
    if (!order) order = vector_color_option_compare(a->stroke, b->stroke);
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    if (!order) order = f32_x10_compare(&a->vector_metrics, &b->vector_metrics);
    if (!order) order = slice_option_compare(a->dashes, b->dashes);
#endif
    if (!order) order = f32_x2_option_compare(a->translate, b->translate);
    if (!order) order = f32_x2_option_compare(a->translate_percent, b->translate_percent);
    if (!order) order = f32_option_compare(a->translate_z, b->translate_z);
    if (!order) order = f32_x2_option_compare(a->scale, b->scale);
    if (!order) order = rotation_option_compare(a->rotation, b->rotation);
    if (!order) order = bool_x2_compare(&a->skip_transition, &b->skip_transition);
    if (!order) order = (!a->transition || !b->transition ? !!a->transition - !!b->transition : css_list_compare(a->transition, b->transition));
    if (!order) order = f32_option_compare(a->layout_duration, b->layout_duration);
    if (!order) order = f32_x2_option_compare(a->scale_origin, b->scale_origin);
    if (!order) order = u8_option_compare(a->color_scheme, b->color_scheme);
    if (!order) order = scope_color_option_compare(a->accent_color, b->accent_color);
    if (!order) order = scope_color_option_compare(a->caret_color, b->caret_color);
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    if (!order) order = (a->font_smoothing > b->font_smoothing) - (a->font_smoothing < b->font_smoothing);
#endif
    if (!order) order = u32_x2_option_compare(a->glass_tint, b->glass_tint);
    if (!order) order = f32_option_compare(a->press_opacity, b->press_opacity);
    if (!order) order = f32_option_compare(a->press_opacity_to, b->press_opacity_to);
    if (!order) order = f32_option_compare(a->press_scale, b->press_scale);
    if (!order) order = u32_x2_option_compare(a->press_background_color, b->press_background_color);
    if (!order) order = u32_option_compare(a->press_owner, b->press_owner);
    if (!order) order = anim_entry_list_x2_compare(&a->animations, &b->animations);
    if (!order) order = timeline_inputs_compare(&a->timeline, &b->timeline);
    if (!order) order = (a->scroll_edge_effect > b->scroll_edge_effect) - (a->scroll_edge_effect < b->scroll_edge_effect);
    if (!order) order = (a->scroll_edge_hidden > b->scroll_edge_hidden) - (a->scroll_edge_hidden < b->scroll_edge_hidden);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    return order;
}
struct basis basis_clone(struct basis x) {
    return x;
}
bool basis_equal(struct basis a, struct basis b) {
    return (a.core == b.core || (a.core && b.core && core_session_equal(a.core, b.core))) && f32_x2_equal(&a.size, &b.size) && (a.row == b.row || (a.row && b.row && text_node_equal(a.row, b.row)));
}
int basis_compare(struct basis a, struct basis b) {
    int order = (!a.core || !b.core ? !!a.core - !!b.core : core_session_compare(a.core, b.core));
    if (!order) order = f32_x2_compare(&a.size, &b.size);
    return order ? order : (!a.row || !b.row ? !!a.row - !!b.row : text_node_compare(a.row, b.row));
}
struct paint_scalar paint_scalar_clone(struct paint_scalar x) {
    return x;
}
bool paint_scalar_equal(struct paint_scalar a, struct paint_scalar b) {
    return a.apply == b.apply && u32_x2_equal(&a.value, &b.value) && u32_x2_equal(&a.detail, &b.detail);
}
int paint_scalar_compare(struct paint_scalar a, struct paint_scalar b) {
    int order = 0;
    if (!order) order = u32_x2_compare(&a.value, &b.value);
    return order ? order : u32_x2_compare(&a.detail, &b.detail);
}
struct core_plan_paint_op_list core_plan_paint_op_list_clone(struct core_plan_paint_op_list x) {
    struct core_plan_paint_op_list copy = COPY(x);
    EACH (item, copy) *item = core_plan_paint_op_clone(item);
    return copy;
}
bool core_plan_paint_op_list_equal(struct core_plan_paint_op_list a, struct core_plan_paint_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_plan_paint_op_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_plan_paint_op_list_compare(struct core_plan_paint_op_list a, struct core_plan_paint_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_plan_paint_op_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_plan_paint_op core_plan_paint_op_clone(const struct core_plan_paint_op *x) {
    struct core_plan_paint_op copy = *x;
    switch (copy.kind) {
    case CORE_PLAN_PAINT_OP_SHADOWS:
        copy.shadows = shadow_list_clone(&copy.shadows);
        break;
    case CORE_PLAN_PAINT_OP_GRADIENT:
        copy.gradient = SHARE(copy.gradient);
        break;
    case CORE_PLAN_PAINT_OP_PALETTE:
        copy.palette = u32_x3_list_clone(copy.palette);
        break;
    case CORE_PLAN_PAINT_OP_ANIMS:
        copy.anims = anim_list_clone(&copy.anims);
        break;
    case CORE_PLAN_PAINT_OP_TIMELINE:
        copy.timeline = motion_timeline_clone(&copy.timeline);
        break;
    case CORE_PLAN_PAINT_OP_MODED:
        copy.moded.by = u8_list_clone(copy.moded.by);
        copy.moded.ops = core_plan_paint_op_list_clone(copy.moded.ops);
        copy.moded.dialed = copy.moded.dialed ? BOX(moded_clone(copy.moded.dialed)) : nullptr;
        break;
    case CORE_PLAN_PAINT_OP_TRANSITION:
        copy.transition = css_list_clone(&copy.transition);
        break;
    default:
        break;
    }
    return copy;
}
bool core_plan_paint_op_equal(const struct core_plan_paint_op *a, const struct core_plan_paint_op *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_PLAN_PAINT_OP_SCALAR:
        return paint_scalar_equal(a->scalar, b->scalar);
    case CORE_PLAN_PAINT_OP_ROOT_SCALAR:
        return paint_scalar_equal(a->root_scalar, b->root_scalar);
    case CORE_PLAN_PAINT_OP_SHADOWS:
        return shadow_list_equal(&a->shadows, &b->shadows);
    case CORE_PLAN_PAINT_OP_GRADIENT:
        return (a->gradient == b->gradient || (a->gradient && b->gradient && linear_fill_equal(a->gradient, b->gradient)));
    case CORE_PLAN_PAINT_OP_PALETTE:
        return u32_x3_list_equal(a->palette, b->palette);
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case CORE_PLAN_PAINT_OP_DASHES:
        return slice_equal(a->dashes, b->dashes);
#endif
    case CORE_PLAN_PAINT_OP_ANIMS:
        return anim_list_equal(&a->anims, &b->anims);
    case CORE_PLAN_PAINT_OP_TIMELINE:
        return motion_timeline_equal(&a->timeline, &b->timeline);
    case CORE_PLAN_PAINT_OP_CLEAR_ANIMS:
        return a->clear_anims == b->clear_anims;
    case CORE_PLAN_PAINT_OP_MODED:
        return u8_list_equal(a->moded.by, b->moded.by) && core_plan_paint_op_list_equal(a->moded.ops, b->moded.ops) && (a->moded.dialed == b->moded.dialed || (a->moded.dialed && b->moded.dialed && moded_equal(a->moded.dialed, b->moded.dialed)));
    case CORE_PLAN_PAINT_OP_TRANSITION:
        return css_list_equal(&a->transition, &b->transition);
    default:
        return true;
    }
}
int core_plan_paint_op_compare(const struct core_plan_paint_op *a, const struct core_plan_paint_op *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_PLAN_PAINT_OP_SCALAR: {
        return paint_scalar_compare(a->scalar, b->scalar);
    }
    case CORE_PLAN_PAINT_OP_ROOT_SCALAR: {
        return paint_scalar_compare(a->root_scalar, b->root_scalar);
    }
    case CORE_PLAN_PAINT_OP_SHADOWS: {
        return shadow_list_compare(&a->shadows, &b->shadows);
    }
    case CORE_PLAN_PAINT_OP_GRADIENT: {
        return (!a->gradient || !b->gradient ? !!a->gradient - !!b->gradient : linear_fill_compare(a->gradient, b->gradient));
    }
    case CORE_PLAN_PAINT_OP_PALETTE: {
        return u32_x3_list_compare(a->palette, b->palette);
    }
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case CORE_PLAN_PAINT_OP_DASHES: {
        return slice_compare(a->dashes, b->dashes);
    }
#endif
    case CORE_PLAN_PAINT_OP_ANIMS: {
        return anim_list_compare(&a->anims, &b->anims);
    }
    case CORE_PLAN_PAINT_OP_TIMELINE: {
        return motion_timeline_compare(&a->timeline, &b->timeline);
    }
    case CORE_PLAN_PAINT_OP_CLEAR_ANIMS: {
        return (a->clear_anims > b->clear_anims) - (a->clear_anims < b->clear_anims);
    }
    case CORE_PLAN_PAINT_OP_MODED: {
        int order = u8_list_compare(a->moded.by, b->moded.by);
        if (!order) order = core_plan_paint_op_list_compare(a->moded.ops, b->moded.ops);
        return order ? order : (!a->moded.dialed || !b->moded.dialed ? !!a->moded.dialed - !!b->moded.dialed : moded_compare(a->moded.dialed, b->moded.dialed));
    }
    case CORE_PLAN_PAINT_OP_TRANSITION: {
        return css_list_compare(&a->transition, &b->transition);
    }
    default:
        return 0;
    }
}
struct paint_source paint_source_clone(struct paint_source x) {
    return x;
}
bool paint_source_equal(struct paint_source a, struct paint_source b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PAINT_SOURCE_FIXED:
        return a.fixed == b.fixed;
    case PAINT_SOURCE_CHOICE:
        return a.choice.first == b.choice.first && a.choice.second == b.choice.second;
    case PAINT_SOURCE_DYNAMIC:
        return a.dynamic == b.dynamic;
    case PAINT_SOURCE_INLINE:
        return a.inline_.bytes == b.inline_.bytes && paint_field_equal(a.inline_.length, b.inline_.length);
    default:
        return true;
    }
}
int paint_source_compare(struct paint_source a, struct paint_source b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PAINT_SOURCE_FIXED: {
        return (a.fixed > b.fixed) - (a.fixed < b.fixed);
    }
    case PAINT_SOURCE_CHOICE: {
        int order = (a.choice.first > b.choice.first) - (a.choice.first < b.choice.first);
        return order ? order : (a.choice.second > b.choice.second) - (a.choice.second < b.choice.second);
    }
    case PAINT_SOURCE_DYNAMIC: {
        return (a.dynamic > b.dynamic) - (a.dynamic < b.dynamic);
    }
    case PAINT_SOURCE_INLINE: {
        int order = (a.inline_.bytes > b.inline_.bytes) - (a.inline_.bytes < b.inline_.bytes);
        return order ? order : paint_field_compare(a.inline_.length, b.inline_.length);
    }
    default:
        return 0;
    }
}
struct preview_filters preview_filters_clone(const struct preview_filters *x) {
    struct preview_filters copy = *x;
    copy.choices = slice_u32_map_clone(copy.choices);
    copy.ops = op_slab_clone(&copy.ops);
    return copy;
}
bool preview_filters_equal(const struct preview_filters *a, const struct preview_filters *b) {
    return slice_u32_map_equal(a->choices, b->choices) && op_slab_equal(&a->ops, &b->ops);
}
int preview_filters_compare(const struct preview_filters *a, const struct preview_filters *b) {
    int order = slice_u32_map_compare(a->choices, b->choices);
    return order ? order : op_slab_compare(&a->ops, &b->ops);
}
struct paint_unit paint_unit_clone(const struct paint_unit *x) {
    return *x;
}
bool paint_unit_equal(const struct paint_unit *a, const struct paint_unit *b) {
    return a->prepare == b->prepare && (a->rotation == b->rotation || (a->rotation && b->rotation && rotation_checks_equal(a->rotation, b->rotation))) && a->scale_origin == b->scale_origin && (a->filter == b->filter || (a->filter && b->filter && filter_checks_equal(a->filter, b->filter))) && a->bind == b->bind && a->accents == b->accents;
}
int paint_unit_compare(const struct paint_unit *a, const struct paint_unit *b) {
    int order = 0;
    if (!order) order = (!a->rotation || !b->rotation ? !!a->rotation - !!b->rotation : rotation_checks_compare(a->rotation, b->rotation));
    if (!order) order = 0;
    if (!order) order = (!a->filter || !b->filter ? !!a->filter - !!b->filter : filter_checks_compare(a->filter, b->filter));
    if (!order) order = 0;
    return order ? order : 0;
}
struct window_reader window_reader_clone(struct window_reader x) {
    return x;
}
bool window_reader_equal(struct window_reader a, struct window_reader b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case WINDOW_READER_SINGLE:
        return slot_id_equal(a.single.first, b.single.first) && (a.single.second == b.single.second || (a.single.second && b.single.second && list_list_equal(a.single.second, b.single.second))) && (a.single.third == b.single.third || (a.single.third && b.single.third && instances_instances_plan_value_equal(a.single.third, b.single.third)));
    case WINDOW_READER_FOREST:
        return (a.forest == b.forest || (a.forest && b.forest && windows_equal(a.forest, b.forest)));
    default:
        return true;
    }
}
int window_reader_compare(struct window_reader a, struct window_reader b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case WINDOW_READER_SINGLE: {
        int order = slot_id_compare(a.single.first, b.single.first);
        if (!order) order = (!a.single.second || !b.single.second ? !!a.single.second - !!b.single.second : list_list_compare(a.single.second, b.single.second));
        return order ? order : (!a.single.third || !b.single.third ? !!a.single.third - !!b.single.third : instances_instances_plan_value_compare(a.single.third, b.single.third));
    }
    case WINDOW_READER_FOREST: {
        return (!a.forest || !b.forest ? !!a.forest - !!b.forest : windows_compare(a.forest, b.forest));
    }
    default:
        return 0;
    }
}
struct window_reader_option window_reader_option_clone(struct window_reader_option x) {
    return x;
}
bool window_reader_option_equal(struct window_reader_option a, struct window_reader_option b) {
    return a.some == b.some && (!a.some || window_reader_equal(a.value, b.value));
}
int window_reader_option_compare(struct window_reader_option a, struct window_reader_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return window_reader_compare(a.value, b.value);
}
struct core_plan_paint_reader core_plan_paint_reader_clone(const struct core_plan_paint_reader *x) {
    return *x;
}
bool core_plan_paint_reader_equal(const struct core_plan_paint_reader *a, const struct core_plan_paint_reader *b) {
    return window_reader_option_equal(a->windows, b->windows) && (a->core == b->core || (a->core && b->core && core_session_equal(a->core, b->core))) && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && (a->paint == b->paint || (a->paint && b->paint && paint_rows_equal(a->paint, b->paint)));
}
int core_plan_paint_reader_compare(const struct core_plan_paint_reader *a, const struct core_plan_paint_reader *b) {
    int order = window_reader_option_compare(a->windows, b->windows);
    if (!order) order = (!a->core || !b->core ? !!a->core - !!b->core : core_session_compare(a->core, b->core));
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    return order ? order : (!a->paint || !b->paint ? !!a->paint - !!b->paint : paint_rows_compare(a->paint, b->paint));
}
struct accent_use accent_use_clone(struct accent_use x) {
    return x;
}
bool accent_use_equal(struct accent_use a, struct accent_use b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ACCENT_USE_SHARE:
        return a.share == b.share;
    default:
        return true;
    }
}
int accent_use_compare(struct accent_use a, struct accent_use b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ACCENT_USE_SHARE: {
        return (a.share > b.share) - (a.share < b.share);
    }
    default:
        return 0;
    }
}
struct concentric_following concentric_following_clone(const struct concentric_following *x) {
    return *x;
}
bool concentric_following_equal(const struct concentric_following *a, const struct concentric_following *b) {
    return a->resolve == b->resolve && a->refresh == b->refresh;
}
int concentric_following_compare(const struct concentric_following *a, const struct concentric_following *b) {
    int order = 0;
    return order ? order : 0;
}
struct hover_colour hover_colour_clone(struct hover_colour x) {
    return x;
}
bool hover_colour_equal(struct hover_colour a, struct hover_colour b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case HOVER_COLOUR_PAIR:
        return u32_x2_equal(&a.pair, &b.pair);
    case HOVER_COLOUR_ROLE:
        return a.role == b.role;
    default:
        return true;
    }
}
int hover_colour_compare(struct hover_colour a, struct hover_colour b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case HOVER_COLOUR_PAIR: {
        return u32_x2_compare(&a.pair, &b.pair);
    }
    case HOVER_COLOUR_ROLE: {
        return (a.role > b.role) - (a.role < b.role);
    }
    default:
        return 0;
    }
}
struct hover_colour_option hover_colour_option_clone(struct hover_colour_option x) {
    return x;
}
bool hover_colour_option_equal(struct hover_colour_option a, struct hover_colour_option b) {
    return a.some == b.some && (!a.some || hover_colour_equal(a.value, b.value));
}
int hover_colour_option_compare(struct hover_colour_option a, struct hover_colour_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hover_colour_compare(a.value, b.value);
}
struct hover_colour_option_x4 hover_colour_option_x4_clone(const struct hover_colour_option_x4 *x) {
    return *x;
}
bool hover_colour_option_x4_equal(const struct hover_colour_option_x4 *a, const struct hover_colour_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(hover_colour_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int hover_colour_option_x4_compare(const struct hover_colour_option_x4 *a, const struct hover_colour_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = hover_colour_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct hover_look hover_look_clone(const struct hover_look *x) {
    return *x;
}
bool hover_look_equal(const struct hover_look *a, const struct hover_look *b) {
    return a->owner == b->owner && hover_colour_option_equal(a->background, b->background) && hover_colour_option_x4_equal(&a->borders, &b->borders) && value_style_value_option_equal(a->ink, b->ink) && f32_option_equal(a->opacity, b->opacity) && f32_x2_option_equal(a->scale, b->scale);
}
int hover_look_compare(const struct hover_look *a, const struct hover_look *b) {
    int order = (a->owner > b->owner) - (a->owner < b->owner);
    if (!order) order = hover_colour_option_compare(a->background, b->background);
    if (!order) order = hover_colour_option_x4_compare(&a->borders, &b->borders);
    if (!order) order = value_style_value_option_compare(a->ink, b->ink);
    if (!order) order = f32_option_compare(a->opacity, b->opacity);
    return order ? order : f32_x2_option_compare(a->scale, b->scale);
}
struct hover_look_list hover_look_list_clone(struct hover_look_list x) {
    struct hover_look_list copy = COPY(x);
    return copy;
}
bool hover_look_list_equal(struct hover_look_list a, struct hover_look_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(hover_look_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int hover_look_list_compare(struct hover_look_list a, struct hover_look_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = hover_look_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_option_moded_box_pair_list generated_style_id_option_moded_box_pair_list_clone(struct generated_style_id_option_moded_box_pair_list x) {
    struct generated_style_id_option_moded_box_pair_list copy = COPY(x);
    EACH (item, copy) *item = generated_style_id_option_moded_box_pair_clone(item);
    return copy;
}
bool generated_style_id_option_moded_box_pair_list_equal(struct generated_style_id_option_moded_box_pair_list a, struct generated_style_id_option_moded_box_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_option_moded_box_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int generated_style_id_option_moded_box_pair_list_compare(struct generated_style_id_option_moded_box_pair_list a, struct generated_style_id_option_moded_box_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_option_moded_box_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_list_hover_look_list_pair u64_list_hover_look_list_pair_clone(const struct u64_list_hover_look_list_pair *x) {
    struct u64_list_hover_look_list_pair copy = *x;
    copy.first = u64_list_clone(copy.first);
    copy.second = hover_look_list_clone(copy.second);
    return copy;
}
bool u64_list_hover_look_list_pair_equal(const struct u64_list_hover_look_list_pair *a, const struct u64_list_hover_look_list_pair *b) {
    return u64_list_equal(a->first, b->first) && hover_look_list_equal(a->second, b->second);
}
int u64_list_hover_look_list_pair_compare(const struct u64_list_hover_look_list_pair *a, const struct u64_list_hover_look_list_pair *b) {
    int order = u64_list_compare(a->first, b->first);
    return order ? order : hover_look_list_compare(a->second, b->second);
}
struct hover_held hover_held_clone(const struct hover_held *x) {
    struct hover_held copy = *x;
    copy.looks = hover_look_list_clone(copy.looks);
    copy.dialed = generated_style_id_option_moded_box_pair_list_clone(copy.dialed);
    copy.filled = u64_list_hover_look_list_pair_clone(&copy.filled);
    return copy;
}
bool hover_held_equal(const struct hover_held *a, const struct hover_held *b) {
    return hover_look_list_equal(a->looks, b->looks) && generated_style_id_option_moded_box_pair_list_equal(a->dialed, b->dialed) && u64_list_hover_look_list_pair_equal(&a->filled, &b->filled);
}
int hover_held_compare(const struct hover_held *a, const struct hover_held *b) {
    int order = hover_look_list_compare(a->looks, b->looks);
    if (!order) order = generated_style_id_option_moded_box_pair_list_compare(a->dialed, b->dialed);
    return order ? order : u64_list_hover_look_list_pair_compare(&a->filled, &b->filled);
}
struct u32_hover_held_map u32_hover_held_map_clone(struct u32_hover_held_map x) {
    struct u32_hover_held_map copy = COPY(x);
    EACH (item, copy) {
        item->value = hover_held_clone(&item->value);
    }
    return copy;
}
bool u32_hover_held_map_equal(struct u32_hover_held_map a, struct u32_hover_held_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && hover_held_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_hover_held_map_compare(struct u32_hover_held_map a, struct u32_hover_held_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = hover_held_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct looks looks_clone(const struct looks *x) {
    struct looks copy = *x;
    copy.by_node = u32_hover_held_map_clone(copy.by_node);
    return copy;
}
bool looks_equal(const struct looks *a, const struct looks *b) {
    return u32_hover_held_map_equal(a->by_node, b->by_node) && a->inks == b->inks;
}
int looks_compare(const struct looks *a, const struct looks *b) {
    int order = u32_hover_held_map_compare(a->by_node, b->by_node);
    return order ? order : (a->inks > b->inks) - (a->inks < b->inks);
}
struct choice_choices choice_choices_clone(const struct choice_choices *x) {
    return *x;
}
bool choice_choices_equal(const struct choice_choices *a, const struct choice_choices *b) {
    return a->none == b->none && u32_range_equal(a->ops, b->ops) && a->num_len == b->num_len && a->num_start == b->num_start && a->str_start == b->str_start && a->str_len == b->str_len;
}
int choice_choices_compare(const struct choice_choices *a, const struct choice_choices *b) {
    int order = (a->none > b->none) - (a->none < b->none);
    if (!order) order = u32_range_compare(a->ops, b->ops);
    if (!order) order = (a->num_len > b->num_len) - (a->num_len < b->num_len);
    if (!order) order = (a->num_start > b->num_start) - (a->num_start < b->num_start);
    if (!order) order = (a->str_start > b->str_start) - (a->str_start < b->str_start);
    return order ? order : (a->str_len > b->str_len) - (a->str_len < b->str_len);
}
struct dynamic_choice dynamic_choice_clone(const struct dynamic_choice *x) {
    return *x;
}
bool dynamic_choice_equal(const struct dynamic_choice *a, const struct dynamic_choice *b) {
    return bindings_row_equal(a->value, b->value);
}
int dynamic_choice_compare(const struct dynamic_choice *a, const struct dynamic_choice *b) {
    return bindings_row_compare(a->value, b->value);
}
struct presentation_presentation presentation_presentation_clone(const struct presentation_presentation *x) {
    return *x;
}
bool presentation_presentation_equal(const struct presentation_presentation *a, const struct presentation_presentation *b) {
    return a->grouped_edges == b->grouped_edges && a->continuous == b->continuous && a->smooth_scroll == b->smooth_scroll && f32_x4_equal(&a->slop, &b->slop) && bool_option_equal(a->selection, b->selection) && a->touch == b->touch && a->transitions == b->transitions && transition_timing_x4_equal(&a->timing, &b->timing) && transition_timing_equal(&a->layout, &b->layout) && transition_timing_equal(&a->background, &b->background) && transition_timing_equal(&a->rotate, &b->rotate) && a->depth == b->depth && a->photo == b->photo && a->target == b->target;
}
int presentation_presentation_compare(const struct presentation_presentation *a, const struct presentation_presentation *b) {
    int order = (a->grouped_edges > b->grouped_edges) - (a->grouped_edges < b->grouped_edges);
    if (!order) order = (a->continuous > b->continuous) - (a->continuous < b->continuous);
    if (!order) order = (a->smooth_scroll > b->smooth_scroll) - (a->smooth_scroll < b->smooth_scroll);
    if (!order) order = f32_x4_compare(&a->slop, &b->slop);
    if (!order) order = bool_option_compare(a->selection, b->selection);
    if (!order) order = (a->touch > b->touch) - (a->touch < b->touch);
    if (!order) order = (a->transitions > b->transitions) - (a->transitions < b->transitions);
    if (!order) order = transition_timing_x4_compare(&a->timing, &b->timing);
    if (!order) order = transition_timing_compare(&a->layout, &b->layout);
    if (!order) order = transition_timing_compare(&a->background, &b->background);
    if (!order) order = transition_timing_compare(&a->rotate, &b->rotate);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = (a->photo > b->photo) - (a->photo < b->photo);
    return order ? order : (a->target > b->target) - (a->target < b->target);
}
struct rotation_checks rotation_checks_clone(const struct rotation_checks *x) {
    return *x;
}
bool rotation_checks_equal(const struct rotation_checks *a, const struct rotation_checks *b) {
    return a->node == b->node && a->photo == b->photo;
}
int rotation_checks_compare(const struct rotation_checks *a, const struct rotation_checks *b) {
    int order = 0;
    return order ? order : 0;
}
struct literals_edit literals_edit_clone(const struct literals_edit *x) {
    struct literals_edit copy = *x;
    copy.before = SHARE(copy.before);
    copy.after = SHARE(copy.after);
    copy.sites = u32_set_clone(copy.sites);
    return copy;
}
bool literals_edit_equal(const struct literals_edit *a, const struct literals_edit *b) {
    return (a->before == b->before || (a->before && b->before && plan_equal(a->before, b->before))) && (a->after == b->after || (a->after && b->after && plan_equal(a->after, b->after))) && u32_set_equal(a->sites, b->sites);
}
int literals_edit_compare(const struct literals_edit *a, const struct literals_edit *b) {
    int order = (!a->before || !b->before ? !!a->before - !!b->before : plan_compare(a->before, b->before));
    if (!order) order = (!a->after || !b->after ? !!a->after - !!b->after : plan_compare(a->after, b->after));
    return order ? order : u32_set_compare(a->sites, b->sites);
}
struct description_margins description_margins_clone(const struct description_margins *x) {
    return *x;
}
bool description_margins_equal(const struct description_margins *a, const struct description_margins *b) {
    return a->accepts == b->accepts && a->mount == b->mount;
}
int description_margins_compare(const struct description_margins *a, const struct description_margins *b) {
    int order = 0;
    return order ? order : 0;
}
struct region_tree region_tree_clone(const struct region_tree *x) {
    return *x;
}
bool region_tree_equal(const struct region_tree *a, const struct region_tree *b) {
    return a->paragraphs == b->paragraphs && a->attach == b->attach && a->reconcile == b->reconcile;
}
int region_tree_compare(const struct region_tree *a, const struct region_tree *b) {
    int order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct remote_kind remote_kind_clone(const struct remote_kind *x) {
    return *x;
}
bool remote_kind_equal(const struct remote_kind *a, const struct remote_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REMOTE_KIND_SCREEN:
        return slice_equal(a->screen.resource, b->screen.resource) && slice_equal(a->screen.source, b->screen.source) && slice_equal(a->screen.url, b->screen.url);
    case REMOTE_KIND_REPEATED_WIDGET:
        return slice_equal(a->repeated_widget.rows, b->repeated_widget.rows) && slice_equal(a->repeated_widget.key, b->repeated_widget.key);
    default:
        return true;
    }
}
int remote_kind_compare(const struct remote_kind *a, const struct remote_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REMOTE_KIND_SCREEN: {
        int order = slice_compare(a->screen.resource, b->screen.resource);
        if (!order) order = slice_compare(a->screen.source, b->screen.source);
        return order ? order : slice_compare(a->screen.url, b->screen.url);
    }
    case REMOTE_KIND_REPEATED_WIDGET: {
        int order = slice_compare(a->repeated_widget.rows, b->repeated_widget.rows);
        return order ? order : slice_compare(a->repeated_widget.key, b->repeated_widget.key);
    }
    default:
        return 0;
    }
}
struct remote_declaration remote_declaration_clone(const struct remote_declaration *x) {
    return *x;
}
bool remote_declaration_equal(const struct remote_declaration *a, const struct remote_declaration *b) {
    return slice_equal(a->anchor, b->anchor) && remote_kind_equal(&a->kind, &b->kind);
}
int remote_declaration_compare(const struct remote_declaration *a, const struct remote_declaration *b) {
    int order = slice_compare(a->anchor, b->anchor);
    return order ? order : remote_kind_compare(&a->kind, &b->kind);
}
struct remote_binding remote_binding_clone(const struct remote_binding *x) {
    return *x;
}
bool remote_binding_equal(const struct remote_binding *a, const struct remote_binding *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REMOTE_BINDING_SCREEN:
        return a->screen.resource == b->screen.resource && a->screen.source == b->screen.source;
    case REMOTE_BINDING_REPEATED_WIDGET:
        return a->repeated_widget.rows == b->repeated_widget.rows && a->repeated_widget.repetition == b->repeated_widget.repetition;
    default:
        return true;
    }
}
int remote_binding_compare(const struct remote_binding *a, const struct remote_binding *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REMOTE_BINDING_SCREEN: {
        int order = (a->screen.resource > b->screen.resource) - (a->screen.resource < b->screen.resource);
        return order ? order : (a->screen.source > b->screen.source) - (a->screen.source < b->screen.source);
    }
    case REMOTE_BINDING_REPEATED_WIDGET: {
        int order = (a->repeated_widget.rows > b->repeated_widget.rows) - (a->repeated_widget.rows < b->repeated_widget.rows);
        return order ? order : (a->repeated_widget.repetition > b->repeated_widget.repetition) - (a->repeated_widget.repetition < b->repeated_widget.repetition);
    }
    default:
        return 0;
    }
}
struct remote_site remote_site_clone(const struct remote_site *x) {
    return *x;
}
bool remote_site_equal(const struct remote_site *a, const struct remote_site *b) {
    return a->node == b->node && remote_binding_equal(&a->binding, &b->binding);
}
int remote_site_compare(const struct remote_site *a, const struct remote_site *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    return order ? order : remote_binding_compare(&a->binding, &b->binding);
}
struct remote_content remote_content_clone(struct remote_content x) {
    return x;
}
bool remote_content_equal(struct remote_content a, struct remote_content b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case REMOTE_CONTENT_SCREEN:
        return slice_option_equal(a.screen.handle, b.screen.handle);
    case REMOTE_CONTENT_WIDGET:
        return slice_option_equal(a.widget.row, b.widget.row);
    default:
        return true;
    }
}
int remote_content_compare(struct remote_content a, struct remote_content b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case REMOTE_CONTENT_SCREEN: {
        return slice_option_compare(a.screen.handle, b.screen.handle);
    }
    case REMOTE_CONTENT_WIDGET: {
        return slice_option_compare(a.widget.row, b.widget.row);
    }
    default:
        return 0;
    }
}
struct sources sources_clone(const struct sources *x) {
    struct sources copy = *x;
    copy.value = slice_slice_map_clone(copy.value);
    return copy;
}
bool sources_equal(const struct sources *a, const struct sources *b) {
    return slice_slice_map_equal(a->value, b->value);
}
int sources_compare(const struct sources *a, const struct sources *b) {
    return slice_slice_map_compare(a->value, b->value);
}
struct shadow_colour shadow_colour_clone(struct shadow_colour x) {
    return x;
}
bool shadow_colour_equal(struct shadow_colour a, struct shadow_colour b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SHADOW_COLOUR_FIXED:
        return a.fixed == b.fixed;
    case SHADOW_COLOUR_PAIR:
        return u32_x2_equal(&a.pair, &b.pair);
    default:
        return true;
    }
}
int shadow_colour_compare(struct shadow_colour a, struct shadow_colour b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SHADOW_COLOUR_FIXED: {
        return (a.fixed > b.fixed) - (a.fixed < b.fixed);
    }
    case SHADOW_COLOUR_PAIR: {
        return u32_x2_compare(&a.pair, &b.pair);
    }
    default:
        return 0;
    }
}
struct core_plan_shadows_shadow_layer core_plan_shadows_shadow_layer_clone(const struct core_plan_shadows_shadow_layer *x) {
    return *x;
}
bool core_plan_shadows_shadow_layer_equal(const struct core_plan_shadows_shadow_layer *a, const struct core_plan_shadows_shadow_layer *b) {
    return u32_x4_equal(&a->geometry, &b->geometry) && shadow_colour_equal(a->colour, b->colour) && a->inset == b->inset && a->drop == b->drop;
}
int core_plan_shadows_shadow_layer_compare(const struct core_plan_shadows_shadow_layer *a, const struct core_plan_shadows_shadow_layer *b) {
    int order = u32_x4_compare(&a->geometry, &b->geometry);
    if (!order) order = shadow_colour_compare(a->colour, b->colour);
    if (!order) order = (a->inset > b->inset) - (a->inset < b->inset);
    return order ? order : (a->drop > b->drop) - (a->drop < b->drop);
}
struct filter_checks filter_checks_clone(const struct filter_checks *x) {
    return *x;
}
bool filter_checks_equal(const struct filter_checks *a, const struct filter_checks *b) {
    return a->inputs == b->inputs && a->surface == b->surface;
}
int filter_checks_compare(const struct filter_checks *a, const struct filter_checks *b) {
    int order = 0;
    return order ? order : 0;
}
struct sites_site sites_site_clone(const struct sites_site *x) {
    return *x;
}
bool sites_site_equal(const struct sites_site *a, const struct sites_site *b) {
    return a->declaration == b->declaration
        && a->node_type == b->node_type
        && str_id_option_equal(a->control, b->control)
        && a->root == b->root
        && a->clips == b->clips
        && a->hidden == b->hidden
        && u32_x2_option_equal(a->placeholder_colour, b->placeholder_colour)
        && a->press == b->press
#if EXACT_NATIVE
        && a->content_sizing == b->content_sizing
        && a->selection_change == b->selection_change
        && a->composition_start == b->composition_start
        && a->composition_end == b->composition_end
        && a->paste == b->paste
#endif
        ;
}
int sites_site_compare(const struct sites_site *a, const struct sites_site *b) {
    int order = 0;
    if (!order) order = (a->declaration > b->declaration) - (a->declaration < b->declaration);
    if (!order) order = (a->node_type > b->node_type) - (a->node_type < b->node_type);
    if (!order) order = str_id_option_compare(a->control, b->control);
    if (!order) order = (a->root > b->root) - (a->root < b->root);
    if (!order) order = (a->clips > b->clips) - (a->clips < b->clips);
    if (!order) order = (a->hidden > b->hidden) - (a->hidden < b->hidden);
    if (!order) order = u32_x2_option_compare(a->placeholder_colour, b->placeholder_colour);
    if (!order) order = (a->press > b->press) - (a->press < b->press);
#if EXACT_NATIVE
    if (!order) order = (a->content_sizing > b->content_sizing) - (a->content_sizing < b->content_sizing);
    if (!order) order = (a->selection_change > b->selection_change) - (a->selection_change < b->selection_change);
    if (!order) order = (a->composition_start > b->composition_start) - (a->composition_start < b->composition_start);
    if (!order) order = (a->composition_end > b->composition_end) - (a->composition_end < b->composition_end);
    if (!order) order = (a->paste > b->paste) - (a->paste < b->paste);
#endif
    return order;
}
struct alias_option alias_option_clone(struct alias_option x) {
    return x;
}
bool alias_option_equal(struct alias_option a, struct alias_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int alias_option_compare(struct alias_option a, struct alias_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct derived derived_clone(struct derived x) {
    return x;
}
bool derived_equal(struct derived a, struct derived b) {
    return a.slot == b.slot && alias_option_equal(a.alias, b.alias);
}
int derived_compare(struct derived a, struct derived b) {
    int order = (a.slot > b.slot) - (a.slot < b.slot);
    return order ? order : alias_option_compare(a.alias, b.alias);
}
struct style_target style_target_clone(const struct style_target *x) {
    return *x;
}
bool style_target_equal(const struct style_target *a, const struct style_target *b) {
    return slot_id_equal(a->first, b->first) && properties_field_equal(a->second, b->second) && a->third == b->third && a->fourth == b->fourth && a->fifth == b->fifth;
}
int style_target_compare(const struct style_target *a, const struct style_target *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = properties_field_compare(a->second, b->second);
    if (!order) order = 0;
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct destination destination_clone(const struct destination *x) {
    struct destination copy = *x;
    switch (copy.kind) {
    case DESTINATION_STYLE:
        copy.style = copy.style ? BOX(*copy.style) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool destination_equal(const struct destination *a, const struct destination *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DESTINATION_RESOURCE:
        return a->resource == b->resource;
    case DESTINATION_PROPERTY:
        return slot_id_equal(a->property.first, b->property.first) && properties_field_equal(a->property.second, b->property.second) && a->property.third == b->property.third;
    case DESTINATION_STYLE:
        return (a->style == b->style || (a->style && b->style && style_target_equal(a->style, b->style)));
    case DESTINATION_DERIVE:
        return a->derive.first == b->derive.first && a->derive.second == b->derive.second && a->derive.third == b->derive.third;
    default:
        return true;
    }
}
int destination_compare(const struct destination *a, const struct destination *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DESTINATION_RESOURCE: {
        return (a->resource > b->resource) - (a->resource < b->resource);
    }
    case DESTINATION_PROPERTY: {
        int order = slot_id_compare(a->property.first, b->property.first);
        if (!order) order = properties_field_compare(a->property.second, b->property.second);
        return order ? order : (a->property.third > b->property.third) - (a->property.third < b->property.third);
    }
    case DESTINATION_STYLE: {
        return (!a->style || !b->style ? !!a->style - !!b->style : style_target_compare(a->style, b->style));
    }
    case DESTINATION_DERIVE: {
        int order = (a->derive.first > b->derive.first) - (a->derive.first < b->derive.first);
        if (!order) order = (a->derive.second > b->derive.second) - (a->derive.second < b->derive.second);
        return order ? order : (a->derive.third > b->derive.third) - (a->derive.third < b->derive.third);
    }
    default:
        return 0;
    }
}
struct kept_links_any_pair kept_links_any_pair_clone(const struct kept_links_any_pair *x) {
    return *x;
}
bool kept_links_any_pair_equal(const struct kept_links_any_pair *a, const struct kept_links_any_pair *b) {
    return kept_links_equal(&a->first, &b->first) && any_equal(a->second, b->second);
}
int kept_links_any_pair_compare(const struct kept_links_any_pair *a, const struct kept_links_any_pair *b) {
    int order = kept_links_compare(&a->first, &b->first);
    return order ? order : any_compare(a->second, b->second);
}
struct kept_links_any_pair_option kept_links_any_pair_option_clone(struct kept_links_any_pair_option x) {
    return x;
}
bool kept_links_any_pair_option_equal(struct kept_links_any_pair_option a, struct kept_links_any_pair_option b) {
    return a.some == b.some && (!a.some || kept_links_any_pair_equal(&a.value, &b.value));
}
int kept_links_any_pair_option_compare(struct kept_links_any_pair_option a, struct kept_links_any_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return kept_links_any_pair_compare(&a.value, &b.value);
}
struct mounted_region mounted_region_clone(const struct mounted_region *x) {
    struct mounted_region copy = *x;
    copy.live = instances_instances_plan_value_clone(&copy.live);
    copy.reads = siblings_subscriptions_plan_value_clone(&copy.reads);
    return copy;
}
bool mounted_region_equal(const struct mounted_region *a, const struct mounted_region *b) {
    return a->render == b->render
        && (a->tree == b->tree || (a->tree && b->tree && region_tree_equal(a->tree, b->tree)))
        && (a->descriptions == b->descriptions || (a->descriptions && b->descriptions && description_margins_equal(a->descriptions, b->descriptions)))
        && kept_links_option_equal(a->kept_links, b->kept_links)
#if !EXACT_CORE_PRODUCT
        && a->hostless_lists == b->hostless_lists
#endif
        && a->uikit == b->uikit
        && instances_instances_plan_value_equal(&a->live, &b->live)
        && region_position_equal(a->position, b->position)
        && bool_option_equal(a->row_names, b->row_names)
        && any_equal(a->program, b->program)
        && siblings_subscriptions_plan_value_equal(&a->reads, &b->reads)
        && kept_links_any_pair_option_equal(a->rows, b->rows)
        && a->positions == b->positions;
}
int mounted_region_compare(const struct mounted_region *a, const struct mounted_region *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = (!a->tree || !b->tree ? !!a->tree - !!b->tree : region_tree_compare(a->tree, b->tree));
    if (!order) order = (!a->descriptions || !b->descriptions ? !!a->descriptions - !!b->descriptions : description_margins_compare(a->descriptions, b->descriptions));
    if (!order) order = kept_links_option_compare(a->kept_links, b->kept_links);
#if !EXACT_CORE_PRODUCT
    if (!order) order = (a->hostless_lists > b->hostless_lists) - (a->hostless_lists < b->hostless_lists);
#endif
    if (!order) order = (a->uikit > b->uikit) - (a->uikit < b->uikit);
    if (!order) order = instances_instances_plan_value_compare(&a->live, &b->live);
    if (!order) order = region_position_compare(a->position, b->position);
    if (!order) order = bool_option_compare(a->row_names, b->row_names);
    if (!order) order = any_compare(a->program, b->program);
    if (!order) order = siblings_subscriptions_plan_value_compare(&a->reads, &b->reads);
    if (!order) order = kept_links_any_pair_option_compare(a->rows, b->rows);
    if (!order) order = (a->positions > b->positions) - (a->positions < b->positions);
    return order;
}
struct region_change region_change_clone(const struct region_change *x) {
    struct region_change copy = *x;
    switch (copy.kind) {
    case REGION_CHANGE_UNREAD:
        copy.unread = slice_u32_plan_value_map_map_clone(copy.unread);
        break;
    case REGION_CHANGE_WHOLE:
        copy.whole.reads = siblings_subscriptions_plan_value_clone(&copy.whole.reads);
        copy.whole.live = instances_instances_plan_value_clone(&copy.whole.live);
        copy.whole.refreshed = refreshed_plan_value_list_clone(copy.whole.refreshed);
        break;
    default:
        break;
    }
    return copy;
}
bool region_change_equal(const struct region_change *a, const struct region_change *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REGION_CHANGE_UNREAD:
        return slice_u32_plan_value_map_map_equal(a->unread, b->unread);
    case REGION_CHANGE_WHOLE:
        return siblings_subscriptions_plan_value_equal(&a->whole.reads, &b->whole.reads) && instances_instances_plan_value_equal(&a->whole.live, &b->whole.live) && refreshed_plan_value_list_equal(a->whole.refreshed, b->whole.refreshed) && kept_links_any_pair_option_equal(a->whole.rows, b->whole.rows);
    case REGION_CHANGE_ROWS:
        return any_equal(a->rows, b->rows);
    case REGION_CHANGE_WITH_WINDOWS:
        return any_equal(a->with_windows, b->with_windows);
    default:
        return true;
    }
}
int region_change_compare(const struct region_change *a, const struct region_change *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REGION_CHANGE_UNREAD: {
        return slice_u32_plan_value_map_map_compare(a->unread, b->unread);
    }
    case REGION_CHANGE_WHOLE: {
        int order = siblings_subscriptions_plan_value_compare(&a->whole.reads, &b->whole.reads);
        if (!order) order = instances_instances_plan_value_compare(&a->whole.live, &b->whole.live);
        if (!order) order = refreshed_plan_value_list_compare(a->whole.refreshed, b->whole.refreshed);
        return order ? order : kept_links_any_pair_option_compare(a->whole.rows, b->whole.rows);
    }
    case REGION_CHANGE_ROWS: {
        return any_compare(a->rows, b->rows);
    }
    case REGION_CHANGE_WITH_WINDOWS: {
        return any_compare(a->with_windows, b->with_windows);
    }
    default:
        return 0;
    }
}
struct size_data_baked_map size_data_baked_map_clone(struct size_data_baked_map x) {
    struct size_data_baked_map copy = COPY(x);
    EACH (item, copy) {
        item->value = data_baked_clone(&item->value);
    }
    return copy;
}
bool size_data_baked_map_equal(struct size_data_baked_map a, struct size_data_baked_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && data_baked_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_data_baked_map_compare(struct size_data_baked_map a, struct size_data_baked_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = data_baked_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mounted_region_option mounted_region_option_clone(struct mounted_region_option x) {
    struct mounted_region_option copy = x;
    if (copy.some) copy.value = mounted_region_clone(&copy.value);
    return copy;
}
bool mounted_region_option_equal(struct mounted_region_option a, struct mounted_region_option b) {
    return a.some == b.some && (!a.some || mounted_region_equal(&a.value, &b.value));
}
int mounted_region_option_compare(struct mounted_region_option a, struct mounted_region_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return mounted_region_compare(&a.value, &b.value);
}
struct core_route_routes_mut_route_links_pair core_route_routes_mut_route_links_pair_clone(const struct core_route_routes_mut_route_links_pair *x) {
    return *x;
}
bool core_route_routes_mut_route_links_pair_equal(const struct core_route_routes_mut_route_links_pair *a, const struct core_route_routes_mut_route_links_pair *b) {
    return (a->first == b->first || (a->first && b->first && core_route_routes_equal(a->first, b->first))) && route_links_equal(&a->second, &b->second);
}
int core_route_routes_mut_route_links_pair_compare(const struct core_route_routes_mut_route_links_pair *a, const struct core_route_routes_mut_route_links_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : core_route_routes_compare(a->first, b->first));
    return order ? order : route_links_compare(&a->second, &b->second);
}
struct core_route_routes_mut_route_links_pair_option core_route_routes_mut_route_links_pair_option_clone(struct core_route_routes_mut_route_links_pair_option x) {
    return x;
}
bool core_route_routes_mut_route_links_pair_option_equal(struct core_route_routes_mut_route_links_pair_option a, struct core_route_routes_mut_route_links_pair_option b) {
    return a.some == b.some && (!a.some || core_route_routes_mut_route_links_pair_equal(&a.value, &b.value));
}
int core_route_routes_mut_route_links_pair_option_compare(struct core_route_routes_mut_route_links_pair_option a, struct core_route_routes_mut_route_links_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_route_routes_mut_route_links_pair_compare(&a.value, &b.value);
}
struct u64_u64_pair_results_receiver_map u64_u64_pair_results_receiver_map_clone(struct u64_u64_pair_results_receiver_map x) {
    struct u64_u64_pair_results_receiver_map copy = COPY(x);
    return copy;
}
bool u64_u64_pair_results_receiver_map_equal(struct u64_u64_pair_results_receiver_map a, struct u64_u64_pair_results_receiver_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u64_pair_equal(a.at[i].key, b.at[i].key) && results_receiver_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_u64_pair_results_receiver_map_compare(struct u64_u64_pair_results_receiver_map a, struct u64_u64_pair_results_receiver_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u64_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = results_receiver_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct session_theme session_theme_clone(const struct session_theme *x) {
    struct session_theme copy = *x;
    copy.order = u32_list_clone(copy.order);
    return copy;
}
bool session_theme_equal(const struct session_theme *a, const struct session_theme *b) {
    return a->resolve == b->resolve && u32_list_equal(a->order, b->order) && u32_option_equal(a->accent, b->accent);
}
int session_theme_compare(const struct session_theme *a, const struct session_theme *b) {
    int order = 0;
    if (!order) order = u32_list_compare(a->order, b->order);
    return order ? order : u32_option_compare(a->accent, b->accent);
}
struct session_theme_option session_theme_option_clone(struct session_theme_option x) {
    struct session_theme_option copy = x;
    if (copy.some) copy.value = session_theme_clone(&copy.value);
    return copy;
}
bool session_theme_option_equal(struct session_theme_option a, struct session_theme_option b) {
    return a.some == b.some && (!a.some || session_theme_equal(&a.value, &b.value));
}
int session_theme_option_compare(struct session_theme_option a, struct session_theme_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return session_theme_compare(&a.value, &b.value);
}
struct bindings_binding_unit_destination_list bindings_binding_unit_destination_list_clone(struct bindings_binding_unit_destination_list x) {
    struct bindings_binding_unit_destination_list copy = COPY(x);
    EACH (item, copy) *item = bindings_binding_unit_destination_clone(item);
    return copy;
}
bool bindings_binding_unit_destination_list_equal(struct bindings_binding_unit_destination_list a, struct bindings_binding_unit_destination_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_binding_unit_destination_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bindings_binding_unit_destination_list_compare(struct bindings_binding_unit_destination_list a, struct bindings_binding_unit_destination_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_binding_unit_destination_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_bindings_plan_value_unit_destination bindings_bindings_plan_value_unit_destination_clone(const struct bindings_bindings_plan_value_unit_destination *x) {
    struct bindings_bindings_plan_value_unit_destination copy = *x;
    copy.slots = bindings_source_plan_value_list_clone(copy.slots);
    copy.bindings = bindings_binding_unit_destination_list_clone(copy.bindings);
    copy.readers = bindings_readers_list_clone(copy.readers);
    return copy;
}
bool bindings_bindings_plan_value_unit_destination_equal(const struct bindings_bindings_plan_value_unit_destination *a, const struct bindings_bindings_plan_value_unit_destination *b) {
    return bindings_source_plan_value_list_equal(a->slots, b->slots) && bindings_binding_unit_destination_list_equal(a->bindings, b->bindings) && bindings_readers_list_equal(a->readers, b->readers);
}
int bindings_bindings_plan_value_unit_destination_compare(const struct bindings_bindings_plan_value_unit_destination *a, const struct bindings_bindings_plan_value_unit_destination *b) {
    int order = bindings_source_plan_value_list_compare(a->slots, b->slots);
    if (!order) order = bindings_binding_unit_destination_list_compare(a->bindings, b->bindings);
    return order ? order : bindings_readers_list_compare(a->readers, b->readers);
}
struct derived_option_list derived_option_list_clone(struct derived_option_list x) {
    struct derived_option_list copy = COPY(x);
    return copy;
}
bool derived_option_list_equal(struct derived_option_list a, struct derived_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(derived_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int derived_option_list_compare(struct derived_option_list a, struct derived_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = derived_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_guard_spec_list route_guard_spec_list_clone(struct route_guard_spec_list x) {
    struct route_guard_spec_list copy = COPY(x);
    EACH (item, copy) *item = route_guard_spec_clone(item);
    return copy;
}
bool route_guard_spec_list_equal(struct route_guard_spec_list a, struct route_guard_spec_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_guard_spec_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_guard_spec_list_compare(struct route_guard_spec_list a, struct route_guard_spec_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_guard_spec_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct guards_settled guards_settled_clone(const struct guards_settled *x) {
    struct guards_settled copy = *x;
    copy.resources = size_set_clone(copy.resources);
    copy.clean = slice_set_option_clone(copy.clean);
    return copy;
}
bool guards_settled_equal(const struct guards_settled *a, const struct guards_settled *b) {
    return size_set_equal(a->resources, b->resources) && slice_set_option_equal(a->clean, b->clean);
}
int guards_settled_compare(const struct guards_settled *a, const struct guards_settled *b) {
    int order = size_set_compare(a->resources, b->resources);
    return order ? order : slice_set_option_compare(a->clean, b->clean);
}
struct modals modals_clone(const struct modals *x) {
    struct modals copy = *x;
    copy.value = copy.value ? BOX(lists_clone(copy.value)) : nullptr;
    return copy;
}
bool modals_equal(const struct modals *a, const struct modals *b) {
    return (a->value == b->value || (a->value && b->value && lists_equal(a->value, b->value)));
}
int modals_compare(const struct modals *a, const struct modals *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : lists_compare(a->value, b->value));
}
struct reveal_list reveal_list_clone(struct reveal_list x) {
    struct reveal_list copy = COPY(x);
    EACH (item, copy) *item = reveal_clone(item);
    return copy;
}
bool reveal_list_equal(struct reveal_list a, struct reveal_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reveal_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reveal_list_compare(struct reveal_list a, struct reveal_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reveal_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reveals_waiting reveals_waiting_clone(const struct reveals_waiting *x) {
    struct reveals_waiting copy = *x;
    copy.reveals = reveal_list_clone(copy.reveals);
    return copy;
}
bool reveals_waiting_equal(const struct reveals_waiting *a, const struct reveals_waiting *b) {
    return a->last == b->last && reveal_list_equal(a->reveals, b->reveals);
}
int reveals_waiting_compare(const struct reveals_waiting *a, const struct reveals_waiting *b) {
    int order = (a->last > b->last) - (a->last < b->last);
    return order ? order : reveal_list_compare(a->reveals, b->reveals);
}
struct open_swipe_list open_swipe_list_clone(struct open_swipe_list x) {
    struct open_swipe_list copy = COPY(x);
    EACH (item, copy) *item = open_swipe_clone(item);
    return copy;
}
bool open_swipe_list_equal(struct open_swipe_list a, struct open_swipe_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(open_swipe_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int open_swipe_list_compare(struct open_swipe_list a, struct open_swipe_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = open_swipe_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timer_slot_list timer_slot_list_clone(struct timer_slot_list x) {
    struct timer_slot_list copy = COPY(x);
    EACH (item, copy) *item = timer_slot_clone(item);
    return copy;
}
bool timer_slot_list_equal(struct timer_slot_list a, struct timer_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timer_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timer_slot_list_compare(struct timer_slot_list a, struct timer_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timer_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_slice_pair_timers_instance_map size_slice_pair_timers_instance_map_clone(struct size_slice_pair_timers_instance_map x) {
    struct size_slice_pair_timers_instance_map copy = COPY(x);
    EACH (item, copy) {
        item->value = timers_instance_clone(&item->value);
    }
    return copy;
}
bool size_slice_pair_timers_instance_map_equal(struct size_slice_pair_timers_instance_map a, struct size_slice_pair_timers_instance_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_slice_pair_equal(a.at[i].key, b.at[i].key) && timers_instance_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_slice_pair_timers_instance_map_compare(struct size_slice_pair_timers_instance_map a, struct size_slice_pair_timers_instance_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = timers_instance_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_saved_pane_map slot_id_saved_pane_map_clone(struct slot_id_saved_pane_map x) {
    struct slot_id_saved_pane_map copy = COPY(x);
    EACH (item, copy) {
        item->value = saved_pane_clone(&item->value);
    }
    return copy;
}
bool slot_id_saved_pane_map_equal(struct slot_id_saved_pane_map a, struct slot_id_saved_pane_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && saved_pane_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_saved_pane_map_compare(struct slot_id_saved_pane_map a, struct slot_id_saved_pane_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = saved_pane_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pane_style_state pane_style_state_clone(const struct pane_style_state *x) {
    struct pane_style_state copy = *x;
    copy.saved = slot_id_saved_pane_map_clone(copy.saved);
    copy.requests = copy.requests ? BOX(requests_clone(copy.requests)) : nullptr;
    copy.modal_bounds = u32_i32_i32_pair_map_clone(copy.modal_bounds);
    copy.tops = slot_id_list_clone(copy.tops);
    return copy;
}
bool pane_style_state_equal(const struct pane_style_state *a, const struct pane_style_state *b) {
    return slot_id_saved_pane_map_equal(a->saved, b->saved) && (a->requests == b->requests || (a->requests && b->requests && requests_equal(a->requests, b->requests))) && u32_i32_i32_pair_map_equal(a->modal_bounds, b->modal_bounds) && a->deep == b->deep && a->width == b->width && slot_id_list_equal(a->tops, b->tops);
}
int pane_style_state_compare(const struct pane_style_state *a, const struct pane_style_state *b) {
    int order = slot_id_saved_pane_map_compare(a->saved, b->saved);
    if (!order) order = (!a->requests || !b->requests ? !!a->requests - !!b->requests : requests_compare(a->requests, b->requests));
    if (!order) order = u32_i32_i32_pair_map_compare(a->modal_bounds, b->modal_bounds);
    if (!order) order = (a->deep > b->deep) - (a->deep < b->deep);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    return order ? order : slot_id_list_compare(a->tops, b->tops);
}
struct layout_reads layout_reads_clone(struct layout_reads x) {
    return x;
}
bool layout_reads_equal(struct layout_reads a, struct layout_reads b) {
    return a.any == b.any
        && a.langs == b.langs
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
        && a.scrollers == b.scrollers
#endif
        ;
}
int layout_reads_compare(struct layout_reads a, struct layout_reads b) {
    int order = 0;
    if (!order) order = (a.any > b.any) - (a.any < b.any);
    if (!order) order = (a.langs > b.langs) - (a.langs < b.langs);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    if (!order) order = (a.scrollers > b.scrollers) - (a.scrollers < b.scrollers);
#endif
    return order;
}
struct state_state state_state_clone(const struct state_state *x) {
    struct state_state copy = *x;
    copy.dials = copy.dials ? BOX(inks_clone(copy.dials)) : nullptr;
#if CORE_PLAN_LOCALIZED
    copy.locale = copy.locale ? BOX(*copy.locale) : nullptr;
#endif
    copy.geometry = copy.geometry ? BOX(geometry_samples_clone(copy.geometry)) : nullptr;
    copy.baked = size_data_baked_map_clone(copy.baked);
    copy.region = mounted_region_option_clone(copy.region);
    copy.receivers = u64_u64_pair_results_receiver_map_clone(copy.receivers);
    copy.theme = session_theme_option_clone(copy.theme);
    copy.plan = SHARE(copy.plan);
    copy.graph = bindings_bindings_plan_value_unit_destination_clone(&copy.graph);
    copy.derives = derived_option_list_clone(copy.derives);
    copy.bodies = mounted_bodies_clone(&copy.bodies);
    copy.patched_bodies = size_core_eval_step_list_map_clone(copy.patched_bodies);
    copy.shareable = shareable_clone(&copy.shareable);
    copy.route_guards = route_guard_spec_list_clone(copy.route_guards);
    copy.settled = guards_settled_clone(&copy.settled);
    copy.modals = modals_clone(&copy.modals);
    copy.commands = slice_plan_value_list_pair_list_clone(copy.commands);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    copy.reveals = reveals_waiting_clone(&copy.reveals);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
    copy.open_swipes = open_swipe_list_clone(copy.open_swipes);
#endif
#if !EXACT_CORE_PRODUCT
    copy.sent = copy.sent ? BOX(u32_u64_plan_value_list_pair_map_clone(*copy.sent)) : nullptr;
#endif
    copy.timers = timer_slot_list_clone(copy.timers);
    copy.instance_timers = size_slice_pair_timers_instance_map_clone(copy.instance_timers);
    copy.split_saved_styles = pane_style_state_clone(&copy.split_saved_styles);
    copy.live_times = copy.live_times ? BOX(live_times_clone(copy.live_times)) : nullptr;
    copy.kept_seed = copy.kept_seed ? BOX(kept_image_clone(copy.kept_seed)) : nullptr;
    copy.pending_direct_slots = u32_plan_value_pair_list_clone(copy.pending_direct_slots);
    copy.action_geometry = copy.action_geometry ? BOX(geometry_geometry_clone(copy.action_geometry)) : nullptr;
    copy.last_write_pcs = u32_u64_pair_list_clone(copy.last_write_pcs);
    return copy;
}
bool state_state_equal(const struct state_state *a, const struct state_state *b) {
    return (a->dials == b->dials || (a->dials && b->dials && inks_equal(a->dials, b->dials)))
#if CORE_PLAN_LOCALIZED
        && (a->locale == b->locale || (a->locale && b->locale && device_equal(a->locale, b->locale)))
#endif
        && (a->geometry == b->geometry || (a->geometry && b->geometry && geometry_samples_equal(a->geometry, b->geometry)))
        && a->data == b->data
        && size_data_baked_map_equal(a->baked, b->baked)
        && a->order_members == b->order_members
        && a->visit_inputs == b->visit_inputs
        && a->schedule == b->schedule
        && a->mutation_start == b->mutation_start
        && mounted_region_option_equal(a->region, b->region)
        && core_route_routes_mut_route_links_pair_option_equal(a->routes, b->routes)
        && u64_u64_pair_results_receiver_map_equal(a->receivers, b->receivers)
        && a->run == b->run
        && session_theme_option_equal(a->theme, b->theme)
        && (a->columns == b->columns || (a->columns && b->columns && column_link_equal(a->columns, b->columns)))
        && a->now_ms == b->now_ms
        && a->settled_ms == b->settled_ms
        && f64_option_equal(a->change_key, b->change_key)
        && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
        && bindings_bindings_plan_value_unit_destination_equal(&a->graph, &b->graph)
        && derived_option_list_equal(a->derives, b->derives)
        && mounted_bodies_equal(&a->bodies, &b->bodies)
        && size_core_eval_step_list_map_equal(a->patched_bodies, b->patched_bodies)
        && shareable_equal(&a->shareable, &b->shareable)
        && route_guard_spec_list_equal(a->route_guards, b->route_guards)
        && guards_settled_equal(&a->settled, &b->settled)
        && a->guards_ask == b->guards_ask
        && modals_equal(&a->modals, &b->modals)
        && slice_plan_value_list_pair_list_equal(a->commands, b->commands)
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        && reveals_waiting_equal(&a->reveals, &b->reveals)
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
        && open_swipe_list_equal(a->open_swipes, b->open_swipes)
#endif
        && admission_host_option_equal(a->dialog_host, b->dialog_host)
        && a->names_search == b->names_search
#if !EXACT_CORE_PRODUCT
        && (a->sent == b->sent || (a->sent && b->sent && u32_u64_plan_value_list_pair_map_equal((*a->sent), (*b->sent))))
#endif
        && a->last_turn_reset == b->last_turn_reset
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
        && a->stopped_key == b->stopped_key
#endif
        && timer_slot_list_equal(a->timers, b->timers)
        && size_slice_pair_timers_instance_map_equal(a->instance_timers, b->instance_timers)
        && viewport_geometry_option_equal(a->split_geometry, b->split_geometry)
        && pane_style_state_equal(&a->split_saved_styles, &b->split_saved_styles)
        && (a->live_times == b->live_times || (a->live_times && b->live_times && live_times_equal(a->live_times, b->live_times)))
        && (a->kept_seed == b->kept_seed || (a->kept_seed && b->kept_seed && kept_image_equal(a->kept_seed, b->kept_seed)))
        && a->kept_from == b->kept_from
        && a->action_hook == b->action_hook
        && a->settings == b->settings
        && u32_plan_value_pair_list_equal(a->pending_direct_slots, b->pending_direct_slots)
        && (a->action_geometry == b->action_geometry || (a->action_geometry && b->action_geometry && geometry_geometry_equal(a->action_geometry, b->action_geometry)))
#if EXACT_SELECTION_EVENTS || !EXACT_CORE_PRODUCT
        && a->selection_revision == b->selection_revision
#endif
        && layout_reads_equal(a->layout_reads, b->layout_reads)
        && u32_option_equal(a->running_action, b->running_action)
        && u32_u64_pair_list_equal(a->last_write_pcs, b->last_write_pcs);
}
int state_state_compare(const struct state_state *a, const struct state_state *b) {
    int order = 0;
    if (!order) order = (!a->dials || !b->dials ? !!a->dials - !!b->dials : inks_compare(a->dials, b->dials));
#if CORE_PLAN_LOCALIZED
    if (!order) order = (!a->locale || !b->locale ? !!a->locale - !!b->locale : device_compare(a->locale, b->locale));
#endif
    if (!order) order = (!a->geometry || !b->geometry ? !!a->geometry - !!b->geometry : geometry_samples_compare(a->geometry, b->geometry));
    if (!order) order = 0;
    if (!order) order = size_data_baked_map_compare(a->baked, b->baked);
    if (!order) order = (a->order_members > b->order_members) - (a->order_members < b->order_members);
    if (!order) order = 0;
    if (!order) order = (a->schedule > b->schedule) - (a->schedule < b->schedule);
    if (!order) order = (a->mutation_start > b->mutation_start) - (a->mutation_start < b->mutation_start);
    if (!order) order = mounted_region_option_compare(a->region, b->region);
    if (!order) order = core_route_routes_mut_route_links_pair_option_compare(a->routes, b->routes);
    if (!order) order = u64_u64_pair_results_receiver_map_compare(a->receivers, b->receivers);
    if (!order) order = 0;
    if (!order) order = session_theme_option_compare(a->theme, b->theme);
    if (!order) order = (!a->columns || !b->columns ? !!a->columns - !!b->columns : column_link_compare(a->columns, b->columns));
    if (!order) order = (a->now_ms > b->now_ms) - (a->now_ms < b->now_ms);
    if (!order) order = (a->settled_ms > b->settled_ms) - (a->settled_ms < b->settled_ms);
    if (!order) order = f64_option_compare(a->change_key, b->change_key);
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = bindings_bindings_plan_value_unit_destination_compare(&a->graph, &b->graph);
    if (!order) order = derived_option_list_compare(a->derives, b->derives);
    if (!order) order = mounted_bodies_compare(&a->bodies, &b->bodies);
    if (!order) order = size_core_eval_step_list_map_compare(a->patched_bodies, b->patched_bodies);
    if (!order) order = shareable_compare(&a->shareable, &b->shareable);
    if (!order) order = route_guard_spec_list_compare(a->route_guards, b->route_guards);
    if (!order) order = guards_settled_compare(&a->settled, &b->settled);
    if (!order) order = (a->guards_ask > b->guards_ask) - (a->guards_ask < b->guards_ask);
    if (!order) order = modals_compare(&a->modals, &b->modals);
    if (!order) order = slice_plan_value_list_pair_list_compare(a->commands, b->commands);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (!order) order = reveals_waiting_compare(&a->reveals, &b->reveals);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
    if (!order) order = open_swipe_list_compare(a->open_swipes, b->open_swipes);
#endif
    if (!order) order = admission_host_option_compare(a->dialog_host, b->dialog_host);
    if (!order) order = 0;
#if !EXACT_CORE_PRODUCT
    if (!order) order = (!a->sent || !b->sent ? !!a->sent - !!b->sent : u32_u64_plan_value_list_pair_map_compare((*a->sent), (*b->sent)));
#endif
    if (!order) order = (a->last_turn_reset > b->last_turn_reset) - (a->last_turn_reset < b->last_turn_reset);
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
    if (!order) order = (a->stopped_key > b->stopped_key) - (a->stopped_key < b->stopped_key);
#endif
    if (!order) order = timer_slot_list_compare(a->timers, b->timers);
    if (!order) order = size_slice_pair_timers_instance_map_compare(a->instance_timers, b->instance_timers);
    if (!order) order = viewport_geometry_option_compare(a->split_geometry, b->split_geometry);
    if (!order) order = pane_style_state_compare(&a->split_saved_styles, &b->split_saved_styles);
    if (!order) order = (!a->live_times || !b->live_times ? !!a->live_times - !!b->live_times : live_times_compare(a->live_times, b->live_times));
    if (!order) order = (!a->kept_seed || !b->kept_seed ? !!a->kept_seed - !!b->kept_seed : kept_image_compare(a->kept_seed, b->kept_seed));
    if (!order) order = (a->kept_from > b->kept_from) - (a->kept_from < b->kept_from);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = u32_plan_value_pair_list_compare(a->pending_direct_slots, b->pending_direct_slots);
    if (!order) order = (!a->action_geometry || !b->action_geometry ? !!a->action_geometry - !!b->action_geometry : geometry_geometry_compare(a->action_geometry, b->action_geometry));
#if EXACT_SELECTION_EVENTS || !EXACT_CORE_PRODUCT
    if (!order) order = (a->selection_revision > b->selection_revision) - (a->selection_revision < b->selection_revision);
#endif
    if (!order) order = layout_reads_compare(a->layout_reads, b->layout_reads);
    if (!order) order = u32_option_compare(a->running_action, b->running_action);
    if (!order) order = u32_u64_pair_list_compare(a->last_write_pcs, b->last_write_pcs);
    return order;
}
struct state_state state_state_default(void) {
    return (struct state_state){.graph = bindings_bindings_plan_value_unit_destination_default()};
}
struct mounted_state mounted_state_clone(const struct mounted_state *x) {
    return *x;
}
bool mounted_state_equal(const struct mounted_state *a, const struct mounted_state *b) {
    return any_equal(a->value, b->value);
}
int mounted_state_compare(const struct mounted_state *a, const struct mounted_state *b) {
    return any_compare(a->value, b->value);
}
struct state_session state_session_clone(const struct state_session *x) {
    struct state_session copy = *x;
    copy.core = core_session_clone(&copy.core);
    copy.plan = SHARE(copy.plan);
    copy.mounted = mounted_sites_clone(&copy.mounted);
    copy.pending_views = copy.pending_views ? BOX(slot_id_view_report_map_clone(*copy.pending_views)) : nullptr;
    copy.journal = slice_list_clone(copy.journal);
    return copy;
}
bool state_session_equal(const struct state_session *a, const struct state_session *b) {
    return core_session_equal(&a->core, &b->core) && a->styles == b->styles && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && mounted_state_equal(&a->state, &b->state) && mounted_sites_equal(&a->mounted, &b->mounted) && (a->pending_views == b->pending_views || (a->pending_views && b->pending_views && slot_id_view_report_map_equal((*a->pending_views), (*b->pending_views)))) && slice_list_equal(a->journal, b->journal) && a->now_ms == b->now_ms;
}
int state_session_compare(const struct state_session *a, const struct state_session *b) {
    int order = core_session_compare(&a->core, &b->core);
    if (!order) order = 0;
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = mounted_state_compare(&a->state, &b->state);
    if (!order) order = mounted_sites_compare(&a->mounted, &b->mounted);
    if (!order) order = (!a->pending_views || !b->pending_views ? !!a->pending_views - !!b->pending_views : slot_id_view_report_map_compare((*a->pending_views), (*b->pending_views)));
    if (!order) order = slice_list_compare(a->journal, b->journal);
    return order ? order : (a->now_ms > b->now_ms) - (a->now_ms < b->now_ms);
}
struct timer_update_list timer_update_list_clone(struct timer_update_list x) {
    struct timer_update_list copy = COPY(x);
    EACH (item, copy) *item = timer_update_clone(item);
    return copy;
}
bool timer_update_list_equal(struct timer_update_list a, struct timer_update_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timer_update_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timer_update_list_compare(struct timer_update_list a, struct timer_update_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timer_update_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_slice_pair_timers_instance_map_option size_slice_pair_timers_instance_map_option_clone(struct size_slice_pair_timers_instance_map_option x) {
    struct size_slice_pair_timers_instance_map_option copy = x;
    if (copy.some) copy.value = size_slice_pair_timers_instance_map_clone(copy.value);
    return copy;
}
bool size_slice_pair_timers_instance_map_option_equal(struct size_slice_pair_timers_instance_map_option a, struct size_slice_pair_timers_instance_map_option b) {
    return a.some == b.some && (!a.some || size_slice_pair_timers_instance_map_equal(a.value, b.value));
}
int size_slice_pair_timers_instance_map_option_compare(struct size_slice_pair_timers_instance_map_option a, struct size_slice_pair_timers_instance_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_slice_pair_timers_instance_map_compare(a.value, b.value);
}
struct prepared_effects prepared_effects_clone(const struct prepared_effects *x) {
    struct prepared_effects copy = *x;
    copy.commands = slice_plan_value_list_pair_list_clone(copy.commands);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    copy.around = slice_list_list_clone(copy.around);
#endif
    copy.timer_updates = timer_update_list_clone(copy.timer_updates);
    copy.instance_timers = size_slice_pair_timers_instance_map_option_clone(copy.instance_timers);
    copy.live_times = copy.live_times ? BOX(live_times_clone(copy.live_times)) : nullptr;
    return copy;
}
bool prepared_effects_equal(const struct prepared_effects *a, const struct prepared_effects *b) {
    return slice_plan_value_list_pair_list_equal(a->commands, b->commands)
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        && slice_list_list_equal(a->around, b->around)
#endif
        && timer_update_list_equal(a->timer_updates, b->timer_updates)
        && size_slice_pair_timers_instance_map_option_equal(a->instance_timers, b->instance_timers)
        && (a->live_times == b->live_times || (a->live_times && b->live_times && live_times_equal(a->live_times, b->live_times)));
}
int prepared_effects_compare(const struct prepared_effects *a, const struct prepared_effects *b) {
    int order = 0;
    if (!order) order = slice_plan_value_list_pair_list_compare(a->commands, b->commands);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (!order) order = slice_list_list_compare(a->around, b->around);
#endif
    if (!order) order = timer_update_list_compare(a->timer_updates, b->timer_updates);
    if (!order) order = size_slice_pair_timers_instance_map_option_compare(a->instance_timers, b->instance_timers);
    if (!order) order = (!a->live_times || !b->live_times ? !!a->live_times - !!b->live_times : live_times_compare(a->live_times, b->live_times));
    return order;
}
struct region_change_option region_change_option_clone(struct region_change_option x) {
    struct region_change_option copy = x;
    if (copy.some) copy.value = region_change_clone(&copy.value);
    return copy;
}
bool region_change_option_equal(struct region_change_option a, struct region_change_option b) {
    return a.some == b.some && (!a.some || region_change_equal(&a.value, &b.value));
}
int region_change_option_compare(struct region_change_option a, struct region_change_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return region_change_compare(&a.value, &b.value);
}
struct state_prepared state_prepared_clone(const struct state_prepared *x) {
    struct state_prepared copy = *x;
    copy.candidate = bindings_candidate_plan_value_clone(&copy.candidate);
    copy.region_reads = region_change_option_clone(copy.region_reads);
    copy.names = scene_names_names_clone(&copy.names);
    copy.lines = slice_list_clone(copy.lines);
    copy.effects = copy.effects ? BOX(prepared_effects_clone(copy.effects)) : nullptr;
    return copy;
}
bool state_prepared_equal(const struct state_prepared *a, const struct state_prepared *b) {
    return bindings_candidate_plan_value_equal(&a->candidate, &b->candidate) && region_change_option_equal(a->region_reads, b->region_reads) && scene_names_names_equal(&a->names, &b->names) && a->runs == b->runs && slice_list_equal(a->lines, b->lines) && any_equal(a->work, b->work) && (a->effects == b->effects || (a->effects && b->effects && prepared_effects_equal(a->effects, b->effects)));
}
int state_prepared_compare(const struct state_prepared *a, const struct state_prepared *b) {
    int order = bindings_candidate_plan_value_compare(&a->candidate, &b->candidate);
    if (!order) order = region_change_option_compare(a->region_reads, b->region_reads);
    if (!order) order = scene_names_names_compare(&a->names, &b->names);
    if (!order) order = (a->runs > b->runs) - (a->runs < b->runs);
    if (!order) order = slice_list_compare(a->lines, b->lines);
    if (!order) order = any_compare(a->work, b->work);
    return order ? order : (!a->effects || !b->effects ? !!a->effects - !!b->effects : prepared_effects_compare(a->effects, b->effects));
}
struct results_intent results_intent_clone(const struct results_intent *x) {
    struct results_intent copy = *x;
    switch (copy.kind) {
    case RESULTS_INTENT_BACK:
        copy.back = plan_value_clone(&copy.back);
        break;
    default:
        break;
    }
    return copy;
}
bool results_intent_equal(const struct results_intent *a, const struct results_intent *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RESULTS_INTENT_PUSH:
        return a->push == b->push;
    case RESULTS_INTENT_BACK:
        return plan_value_equal(&a->back, &b->back);
    default:
        return true;
    }
}
int results_intent_compare(const struct results_intent *a, const struct results_intent *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RESULTS_INTENT_PUSH: {
        return (a->push > b->push) - (a->push < b->push);
    }
    case RESULTS_INTENT_BACK: {
        return plan_value_compare(&a->back, &b->back);
    }
    default:
        return 0;
    }
}
struct results_intent_option results_intent_option_clone(struct results_intent_option x) {
    struct results_intent_option copy = x;
    if (copy.some) copy.value = results_intent_clone(&copy.value);
    return copy;
}
bool results_intent_option_equal(struct results_intent_option a, struct results_intent_option b) {
    return a.some == b.some && (!a.some || results_intent_equal(&a.value, &b.value));
}
int results_intent_option_compare(struct results_intent_option a, struct results_intent_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return results_intent_compare(&a.value, &b.value);
}
struct choice choice_clone(const struct choice *x) {
    struct choice copy = *x;
    copy.tag = plan_value_clone(&copy.tag);
    return copy;
}
bool choice_equal(const struct choice *a, const struct choice *b) {
    return str_id_option_equal(a->table, b->table) && plan_value_equal(&a->tag, &b->tag);
}
int choice_compare(const struct choice *a, const struct choice *b) {
    int order = str_id_option_compare(a->table, b->table);
    return order ? order : plan_value_compare(&a->tag, &b->tag);
}
struct choice_option choice_option_clone(struct choice_option x) {
    struct choice_option copy = x;
    if (copy.some) copy.value = choice_clone(&copy.value);
    return copy;
}
bool choice_option_equal(struct choice_option a, struct choice_option b) {
    return a.some == b.some && (!a.some || choice_equal(&a.value, &b.value));
}
int choice_option_compare(struct choice_option a, struct choice_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return choice_compare(&a.value, &b.value);
}
struct action_intents action_intents_clone(const struct action_intents *x) {
    struct action_intents copy = *x;
    copy.result = results_intent_option_clone(copy.result);
#if CORE_PLAN_LIST_SELECTION
    copy.boot_questions = size_core_data_question_map_clone(copy.boot_questions);
    copy.locals = slice_u32_plan_value_map_map_clone(copy.locals);
    copy.opened = instances_context_plan_value_list_clone(copy.opened);
#endif
    copy.locale_choice = choice_option_clone(copy.locale_choice);
    copy.writes = u32_plan_value_pair_list_clone(copy.writes);
    copy.journal = slice_list_clone(copy.journal);
    copy.demands = size_demand_map_clone(copy.demands);
    copy.sends = send_list_clone(copy.sends);
    copy.send_key = plan_value_option_clone(copy.send_key);
    copy.commands = slice_plan_value_list_pair_list_clone(copy.commands);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    copy.around = slice_list_list_clone(copy.around);
#endif
    return copy;
}
bool action_intents_equal(const struct action_intents *a, const struct action_intents *b) {
    return results_intent_option_equal(a->result, b->result)
#if CORE_PLAN_LIST_SELECTION
        && size_core_data_question_map_equal(a->boot_questions, b->boot_questions)
        && slice_u32_plan_value_map_map_equal(a->locals, b->locals)
        && instances_context_plan_value_list_equal(a->opened, b->opened)
#endif
        && choice_option_equal(a->locale_choice, b->locale_choice)
        && u32_plan_value_pair_list_equal(a->writes, b->writes)
        && slice_list_equal(a->journal, b->journal)
        && size_demand_map_equal(a->demands, b->demands)
        && send_list_equal(a->sends, b->sends)
        && plan_value_option_equal(a->send_key, b->send_key)
        && slice_plan_value_list_pair_list_equal(a->commands, b->commands)
#if CORE_PLAN_CLIPBOARD_ORDER
        && a->carried == b->carried
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        && slice_list_list_equal(a->around, b->around)
#endif
        && size_option_equal(a->head, b->head)
        && a->did_reset == b->did_reset;
}
int action_intents_compare(const struct action_intents *a, const struct action_intents *b) {
    int order = 0;
    if (!order) order = results_intent_option_compare(a->result, b->result);
#if CORE_PLAN_LIST_SELECTION
    if (!order) order = size_core_data_question_map_compare(a->boot_questions, b->boot_questions);
    if (!order) order = slice_u32_plan_value_map_map_compare(a->locals, b->locals);
    if (!order) order = instances_context_plan_value_list_compare(a->opened, b->opened);
#endif
    if (!order) order = choice_option_compare(a->locale_choice, b->locale_choice);
    if (!order) order = u32_plan_value_pair_list_compare(a->writes, b->writes);
    if (!order) order = slice_list_compare(a->journal, b->journal);
    if (!order) order = size_demand_map_compare(a->demands, b->demands);
    if (!order) order = send_list_compare(a->sends, b->sends);
    if (!order) order = plan_value_option_compare(a->send_key, b->send_key);
    if (!order) order = slice_plan_value_list_pair_list_compare(a->commands, b->commands);
#if CORE_PLAN_CLIPBOARD_ORDER
    if (!order) order = (a->carried > b->carried) - (a->carried < b->carried);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (!order) order = slice_list_list_compare(a->around, b->around);
#endif
    if (!order) order = size_option_compare(a->head, b->head);
    if (!order) order = (a->did_reset > b->did_reset) - (a->did_reset < b->did_reset);
    return order;
}
struct image image_clone(const struct image *x) {
    struct image copy = *x;
    copy.turn = action_intents_clone(&copy.turn);
    copy.context = instances_context_plan_value_clone(&copy.context);
    copy.siblings = copy.siblings ? BOX(siblings_plan_value_clone(copy.siblings)) : nullptr;
    copy.questions = size_core_data_question_map_option_clone(copy.questions);
    copy.changes = size_plan_value_map_clone(copy.changes);
    copy.reads = size_set_clone(copy.reads);
    copy.params = plan_value_list_clone(copy.params);
    copy.shared = cache_shared_clone(&copy.shared);
    return copy;
}
bool image_equal(const struct image *a, const struct image *b) {
    return action_intents_equal(&a->turn, &b->turn) && instances_context_plan_value_equal(&a->context, &b->context) && (a->state == b->state || (a->state && b->state && state_state_equal(a->state, b->state))) && (a->siblings == b->siblings || (a->siblings && b->siblings && siblings_plan_value_equal(a->siblings, b->siblings))) && a->deriving == b->deriving && a->selecting == b->selecting && size_core_data_question_map_option_equal(a->questions, b->questions) && size_plan_value_map_equal(a->changes, b->changes) && size_set_equal(a->reads, b->reads) && plan_value_list_equal(a->params, b->params) && plan_ref_writes_range_pair_option_equal(a->allowed, b->allowed) && a->call_depth == b->call_depth && cache_shared_equal(&a->shared, &b->shared);
}
int image_compare(const struct image *a, const struct image *b) {
    int order = action_intents_compare(&a->turn, &b->turn);
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    if (!order) order = (!a->state || !b->state ? !!a->state - !!b->state : state_state_compare(a->state, b->state));
    if (!order) order = (!a->siblings || !b->siblings ? !!a->siblings - !!b->siblings : siblings_plan_value_compare(a->siblings, b->siblings));
    if (!order) order = (a->deriving > b->deriving) - (a->deriving < b->deriving);
    if (!order) order = (a->selecting > b->selecting) - (a->selecting < b->selecting);
    if (!order) order = size_core_data_question_map_option_compare(a->questions, b->questions);
    if (!order) order = size_plan_value_map_compare(a->changes, b->changes);
    if (!order) order = size_set_compare(a->reads, b->reads);
    if (!order) order = plan_value_list_compare(a->params, b->params);
    if (!order) order = plan_ref_writes_range_pair_option_compare(a->allowed, b->allowed);
    if (!order) order = (a->call_depth > b->call_depth) - (a->call_depth < b->call_depth);
    return order ? order : cache_shared_compare(&a->shared, &b->shared);
}
struct actions_call actions_call_clone(const struct actions_call *x) {
    struct actions_call copy = *x;
    copy.span = plan_value_list_clone(copy.span);
    return copy;
}
bool actions_call_equal(const struct actions_call *a, const struct actions_call *b) {
    return a->name == b->name && plan_value_list_equal(a->span, b->span);
}
int actions_call_compare(const struct actions_call *a, const struct actions_call *b) {
    int order = (a->name > b->name) - (a->name < b->name);
    return order ? order : plan_value_list_compare(a->span, b->span);
}
struct history_step history_step_clone(const struct history_step *x) {
    struct history_step copy = *x;
    switch (copy.kind) {
    case HISTORY_STEP_NAVIGATE:
        copy.navigate = plan_value_clone(&copy.navigate);
        break;
    case HISTORY_STEP_ROUTE:
        copy.route = plan_value_clone(&copy.route);
        break;
    default:
        break;
    }
    return copy;
}
bool history_step_equal(const struct history_step *a, const struct history_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HISTORY_STEP_MODAL:
        return (a->modal == b->modal || (a->modal && b->modal && (*a->modal) == (*b->modal)));
    case HISTORY_STEP_NAVIGATE:
        return plan_value_equal(&a->navigate, &b->navigate);
    case HISTORY_STEP_GUARD:
        return slot_id_equal(a->guard, b->guard);
    case HISTORY_STEP_ROUTE:
        return plan_value_equal(&a->route, &b->route);
    default:
        return true;
    }
}
int history_step_compare(const struct history_step *a, const struct history_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HISTORY_STEP_MODAL: {
        return (!a->modal || !b->modal ? !!a->modal - !!b->modal : ((*a->modal) > (*b->modal)) - ((*a->modal) < (*b->modal)));
    }
    case HISTORY_STEP_NAVIGATE: {
        return plan_value_compare(&a->navigate, &b->navigate);
    }
    case HISTORY_STEP_GUARD: {
        return slot_id_compare(a->guard, b->guard);
    }
    case HISTORY_STEP_ROUTE: {
        return plan_value_compare(&a->route, &b->route);
    }
    default:
        return 0;
    }
}
struct development_launch development_launch_clone(const struct development_launch *x) {
    struct development_launch copy = *x;
    copy.router = router_option_clone(copy.router);
    return copy;
}
bool development_launch_equal(const struct development_launch *a, const struct development_launch *b) {
    return router_option_equal(a->router, b->router) && a->watch_sends == b->watch_sends;
}
int development_launch_compare(const struct development_launch *a, const struct development_launch *b) {
    int order = router_option_compare(a->router, b->router);
    return order ? order : (a->watch_sends > b->watch_sends) - (a->watch_sends < b->watch_sends);
}
struct boot_admitted boot_admitted_clone(const struct boot_admitted *x) {
    struct boot_admitted copy = *x;
    copy.plan = SHARE(copy.plan);
    copy.links = core_plan_links_clone(&copy.links);
    copy.used = slice_size_map_clone(copy.used);
#if !EXACT_CORE_PRODUCT
    copy.development = copy.development ? BOX(development_launch_clone(copy.development)) : nullptr;
#endif
    return copy;
}
bool boot_admitted_equal(const struct boot_admitted *a, const struct boot_admitted *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
        && core_plan_links_equal(&a->links, &b->links)
        && slice_size_map_equal(a->used, b->used)
#if !EXACT_CORE_PRODUCT
        && (a->development == b->development || (a->development && b->development && development_launch_equal(a->development, b->development)))
#endif
        && a->settings == b->settings;
}
int boot_admitted_compare(const struct boot_admitted *a, const struct boot_admitted *b) {
    int order = 0;
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = core_plan_links_compare(&a->links, &b->links);
    if (!order) order = slice_size_map_compare(a->used, b->used);
#if !EXACT_CORE_PRODUCT
    if (!order) order = (!a->development || !b->development ? !!a->development - !!b->development : development_launch_compare(a->development, b->development));
#endif
    if (!order) order = 0;
    return order;
}
struct data_baked data_baked_clone(const struct data_baked *x) {
    struct data_baked copy = *x;
    copy.decoded = plan_value_option_clone(copy.decoded);
    return copy;
}
bool data_baked_equal(const struct data_baked *a, const struct data_baked *b) {
    return a->cell == b->cell && plan_value_option_equal(a->decoded, b->decoded) && a->kept == b->kept;
}
int data_baked_compare(const struct data_baked *a, const struct data_baked *b) {
    int order = (a->cell > b->cell) - (a->cell < b->cell);
    if (!order) order = plan_value_option_compare(a->decoded, b->decoded);
    return order ? order : (a->kept > b->kept) - (a->kept < b->kept);
}
struct staging staging_clone(const struct staging *x) {
    struct staging copy = *x;
    copy.candidate = bindings_candidate_plan_value_clone(&copy.candidate);
    copy.affected = size_set_clone(copy.affected);
    copy.questions = size_core_data_question_map_clone(copy.questions);
#if CORE_PLAN_LIST_SELECTION
    copy.opened = instances_context_plan_value_list_clone(copy.opened);
#endif
    return copy;
}
bool staging_equal(const struct staging *a, const struct staging *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
        && (a->state == b->state || (a->state && b->state && state_state_equal(a->state, b->state)))
        && bindings_candidate_plan_value_equal(&a->candidate, &b->candidate)
        && size_set_equal(a->affected, b->affected)
        && size_core_data_question_map_equal(a->questions, b->questions)
#if CORE_PLAN_LIST_SELECTION
        && instances_context_plan_value_list_equal(a->opened, b->opened)
#endif
        ;
}
int staging_compare(const struct staging *a, const struct staging *b) {
    int order = 0;
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = (!a->state || !b->state ? !!a->state - !!b->state : state_state_compare(a->state, b->state));
    if (!order) order = bindings_candidate_plan_value_compare(&a->candidate, &b->candidate);
    if (!order) order = size_set_compare(a->affected, b->affected);
    if (!order) order = size_core_data_question_map_compare(a->questions, b->questions);
#if CORE_PLAN_LIST_SELECTION
    if (!order) order = instances_context_plan_value_list_compare(a->opened, b->opened);
#endif
    return order;
}
struct core_plan_data_sample core_plan_data_sample_clone(const struct core_plan_data_sample *x) {
    struct core_plan_data_sample copy = *x;
    switch (copy.kind) {
    case CORE_PLAN_DATA_SAMPLE_VALUE:
        copy.value = plan_value_clone(&copy.value);
        break;
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    case CORE_PLAN_DATA_SAMPLE_END:
        copy.end.failure = core_data_failure_option_clone(copy.end.failure);
        break;
#endif
    default:
        break;
    }
    return copy;
}
bool core_plan_data_sample_equal(const struct core_plan_data_sample *a, const struct core_plan_data_sample *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_PLAN_DATA_SAMPLE_VALUE:
        return plan_value_equal(&a->value, &b->value);
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    case CORE_PLAN_DATA_SAMPLE_END:
        return core_data_failure_option_equal(a->end.failure, b->end.failure) && a->end.current == b->end.current;
#endif
    default:
        return true;
    }
}
int core_plan_data_sample_compare(const struct core_plan_data_sample *a, const struct core_plan_data_sample *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_PLAN_DATA_SAMPLE_VALUE: {
        return plan_value_compare(&a->value, &b->value);
    }
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    case CORE_PLAN_DATA_SAMPLE_END: {
        int order = core_data_failure_option_compare(a->end.failure, b->end.failure);
        return order ? order : (a->end.current > b->end.current) - (a->end.current < b->end.current);
    }
#endif
    default:
        return 0;
    }
}
struct delivered delivered_clone(const struct delivered *x) {
    struct delivered copy = *x;
    copy.writes = u32_list_clone(copy.writes);
    copy.refused = u32_option_action_fault_u32_event_error_trap_pair_option_clone(copy.refused);
    return copy;
}
bool delivered_equal(const struct delivered *a, const struct delivered *b) {
    return a->answer_committed == b->answer_committed && u32_list_equal(a->writes, b->writes) && u32_option_action_fault_u32_event_error_trap_pair_option_equal(a->refused, b->refused);
}
int delivered_compare(const struct delivered *a, const struct delivered *b) {
    int order = (a->answer_committed > b->answer_committed) - (a->answer_committed < b->answer_committed);
    if (!order) order = u32_list_compare(a->writes, b->writes);
    return order ? order : u32_option_action_fault_u32_event_error_trap_pair_option_compare(a->refused, b->refused);
}
struct delivered_landing delivered_landing_clone(const struct delivered_landing *x) {
    struct delivered_landing copy = *x;
    copy.reply = plan_value_list_clone(copy.reply);
    copy.held = plan_value_list_clone(copy.held);
    return copy;
}
bool delivered_landing_equal(const struct delivered_landing *a, const struct delivered_landing *b) {
    return plan_value_list_equal(a->reply, b->reply) && plan_value_list_equal(a->held, b->held) && a->resource == b->resource;
}
int delivered_landing_compare(const struct delivered_landing *a, const struct delivered_landing *b) {
    int order = plan_value_list_compare(a->reply, b->reply);
    if (!order) order = plan_value_list_compare(a->held, b->held);
    return order ? order : (a->resource > b->resource) - (a->resource < b->resource);
}
struct door door_clone(const struct door *x) {
    return *x;
}
bool door_equal(const struct door *a, const struct door *b) {
    (void)a;
    (void)b;
    return true;
}
int door_compare(const struct door *a, const struct door *b) {
    (void)a;
    (void)b;
    return 0;
}
struct native_band_list native_band_list_clone(struct native_band_list x) {
    struct native_band_list copy = COPY(x);
    return copy;
}
bool native_band_list_equal(struct native_band_list a, struct native_band_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(native_band_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int native_band_list_compare(struct native_band_list a, struct native_band_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = native_band_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct native_band_list_option native_band_list_option_clone(struct native_band_list_option x) {
    struct native_band_list_option copy = x;
    if (copy.some) copy.value = native_band_list_clone(copy.value);
    return copy;
}
bool native_band_list_option_equal(struct native_band_list_option a, struct native_band_list_option b) {
    return a.some == b.some && (!a.some || native_band_list_equal(a.value, b.value));
}
int native_band_list_option_compare(struct native_band_list_option a, struct native_band_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return native_band_list_compare(a.value, b.value);
}
struct reserved_region_list reserved_region_list_clone(struct reserved_region_list x) {
    struct reserved_region_list copy = COPY(x);
    return copy;
}
bool reserved_region_list_equal(struct reserved_region_list a, struct reserved_region_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reserved_region_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reserved_region_list_compare(struct reserved_region_list a, struct reserved_region_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reserved_region_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reserved_region_list_option reserved_region_list_option_clone(struct reserved_region_list_option x) {
    struct reserved_region_list_option copy = x;
    if (copy.some) copy.value = reserved_region_list_clone(copy.value);
    return copy;
}
bool reserved_region_list_option_equal(struct reserved_region_list_option a, struct reserved_region_list_option b) {
    return a.some == b.some && (!a.some || reserved_region_list_equal(a.value, b.value));
}
int reserved_region_list_option_compare(struct reserved_region_list_option a, struct reserved_region_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reserved_region_list_compare(a.value, b.value);
}
struct keyboard keyboard_clone(const struct keyboard *x) {
    return *x;
}
bool keyboard_equal(const struct keyboard *a, const struct keyboard *b) {
    return i32_x4_equal(&a->occupancy, &b->occupancy) && a->docked == b->docked && a->bottom == b->bottom && f64_x4_option_equal(a->guide, b->guide) && i32_x4_option_equal(a->followed, b->followed) && u8_x2_option_equal(a->tracking, b->tracking);
}
int keyboard_compare(const struct keyboard *a, const struct keyboard *b) {
    int order = i32_x4_compare(&a->occupancy, &b->occupancy);
    if (!order) order = (a->docked > b->docked) - (a->docked < b->docked);
    if (!order) order = (a->bottom > b->bottom) - (a->bottom < b->bottom);
    if (!order) order = f64_x4_option_compare(a->guide, b->guide);
    if (!order) order = i32_x4_option_compare(a->followed, b->followed);
    return order ? order : u8_x2_option_compare(a->tracking, b->tracking);
}
struct keyboard_option keyboard_option_clone(struct keyboard_option x) {
    return x;
}
bool keyboard_option_equal(struct keyboard_option a, struct keyboard_option b) {
    return a.some == b.some && (!a.some || keyboard_equal(&a.value, &b.value));
}
int keyboard_option_compare(struct keyboard_option a, struct keyboard_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return keyboard_compare(&a.value, &b.value);
}
struct geometry_reading geometry_reading_clone(const struct geometry_reading *x) {
    struct geometry_reading copy = *x;
    copy.chain = native_band_list_option_clone(copy.chain);
    copy.reserved = reserved_region_list_option_clone(copy.reserved);
    copy.auxiliary = SHARE(copy.auxiliary);
    copy.visible = plan_value_list_option_clone(copy.visible);
    return copy;
}
bool geometry_reading_equal(const struct geometry_reading *a, const struct geometry_reading *b) {
    return native_band_list_option_equal(a->chain, b->chain) && reserved_region_list_option_equal(a->reserved, b->reserved) && (a->auxiliary == b->auxiliary || (a->auxiliary && b->auxiliary && f32_x4_x2_equal(a->auxiliary, b->auxiliary))) && f64_x4_option_equal(a->frame, b->frame) && i32_x2_option_equal(a->owner_size, b->owner_size) && i32_x4_option_equal(a->safe, b->safe) && i32_x4_option_equal(a->safe_corners, b->safe_corners) && i32_x4_x4_option_equal(a->regions, b->regions) && i32_x4_option_equal(a->minimum, b->minimum) && keyboard_option_equal(a->keyboard, b->keyboard) && f32_x4_x3_option_equal(a->scroll, b->scroll) && plan_value_list_option_equal(a->visible, b->visible) && i32_x4_option_equal(a->guide, b->guide) && a->vertical_bar_edge == b->vertical_bar_edge && a->sidebar_available == b->sidebar_available && i32_x4_option_equal(a->bar, b->bar) && a->generation == b->generation;
}
int geometry_reading_compare(const struct geometry_reading *a, const struct geometry_reading *b) {
    int order = native_band_list_option_compare(a->chain, b->chain);
    if (!order) order = reserved_region_list_option_compare(a->reserved, b->reserved);
    if (!order) order = (!a->auxiliary || !b->auxiliary ? !!a->auxiliary - !!b->auxiliary : f32_x4_x2_compare(a->auxiliary, b->auxiliary));
    if (!order) order = f64_x4_option_compare(a->frame, b->frame);
    if (!order) order = i32_x2_option_compare(a->owner_size, b->owner_size);
    if (!order) order = i32_x4_option_compare(a->safe, b->safe);
    if (!order) order = i32_x4_option_compare(a->safe_corners, b->safe_corners);
    if (!order) order = i32_x4_x4_option_compare(a->regions, b->regions);
    if (!order) order = i32_x4_option_compare(a->minimum, b->minimum);
    if (!order) order = keyboard_option_compare(a->keyboard, b->keyboard);
    if (!order) order = f32_x4_x3_option_compare(a->scroll, b->scroll);
    if (!order) order = plan_value_list_option_compare(a->visible, b->visible);
    if (!order) order = i32_x4_option_compare(a->guide, b->guide);
    if (!order) order = (a->vertical_bar_edge > b->vertical_bar_edge) - (a->vertical_bar_edge < b->vertical_bar_edge);
    if (!order) order = (a->sidebar_available > b->sidebar_available) - (a->sidebar_available < b->sidebar_available);
    if (!order) order = i32_x4_option_compare(a->bar, b->bar);
    return order ? order : (a->generation > b->generation) - (a->generation < b->generation);
}
struct geometry_insets geometry_insets_clone(const struct geometry_insets *x) {
    return *x;
}
bool geometry_insets_equal(const struct geometry_insets *a, const struct geometry_insets *b) {
    return a->reserved == b->reserved && a->observations == b->observations && a->regions == b->regions;
}
int geometry_insets_compare(const struct geometry_insets *a, const struct geometry_insets *b) {
    int order = (a->reserved > b->reserved) - (a->reserved < b->reserved);
    if (!order) order = (a->observations > b->observations) - (a->observations < b->observations);
    return order ? order : (a->regions > b->regions) - (a->regions < b->regions);
}
struct geometry_projection geometry_projection_clone(struct geometry_projection x) {
    return x;
}
bool geometry_projection_equal(struct geometry_projection a, struct geometry_projection b) {
    return (a.plan == b.plan || (a.plan && b.plan && plan_equal(a.plan, b.plan))) && a.checking == b.checking;
}
int geometry_projection_compare(struct geometry_projection a, struct geometry_projection b) {
    int order = (!a.plan || !b.plan ? !!a.plan - !!b.plan : plan_compare(a.plan, b.plan));
    return order ? order : (a.checking > b.checking) - (a.checking < b.checking);
}
struct view_measurement view_measurement_clone(const struct view_measurement *x) {
    return *x;
}
bool view_measurement_equal(const struct view_measurement *a, const struct view_measurement *b) {
    return slot_id_equal(a->slot, b->slot) && a->generation == b->generation && i32_x4_x4_option_equal(a->regions, b->regions) && i32_x4_option_equal(a->guide, b->guide);
}
int view_measurement_compare(const struct view_measurement *a, const struct view_measurement *b) {
    int order = slot_id_compare(a->slot, b->slot);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = i32_x4_x4_option_compare(a->regions, b->regions);
    return order ? order : i32_x4_option_compare(a->guide, b->guide);
}
struct view_measurement_option view_measurement_option_clone(struct view_measurement_option x) {
    return x;
}
bool view_measurement_option_equal(struct view_measurement_option a, struct view_measurement_option b) {
    return a.some == b.some && (!a.some || view_measurement_equal(&a.value, &b.value));
}
int view_measurement_option_compare(struct view_measurement_option a, struct view_measurement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return view_measurement_compare(&a.value, &b.value);
}
struct geometry_request_view_measurement geometry_request_view_measurement_clone(const struct geometry_request_view_measurement *x) {
    return *x;
}
bool geometry_request_view_measurement_equal(const struct geometry_request_view_measurement *a, const struct geometry_request_view_measurement *b) {
    return a->first == b->first && a->fields == b->fields && view_measurement_option_equal(a->measured, b->measured);
}
int geometry_request_view_measurement_compare(const struct geometry_request_view_measurement *a, const struct geometry_request_view_measurement *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->fields > b->fields) - (a->fields < b->fields);
    return order ? order : view_measurement_option_compare(a->measured, b->measured);
}
struct geometry_request_slot_id_u32_f32_x4_x3_triple geometry_request_slot_id_u32_f32_x4_x3_triple_clone(const struct geometry_request_slot_id_u32_f32_x4_x3_triple *x) {
    return *x;
}
bool geometry_request_slot_id_u32_f32_x4_x3_triple_equal(const struct geometry_request_slot_id_u32_f32_x4_x3_triple *a, const struct geometry_request_slot_id_u32_f32_x4_x3_triple *b) {
    return a->first == b->first && a->fields == b->fields && slot_id_u32_f32_x4_x3_triple_option_equal(a->measured, b->measured);
}
int geometry_request_slot_id_u32_f32_x4_x3_triple_compare(const struct geometry_request_slot_id_u32_f32_x4_x3_triple *a, const struct geometry_request_slot_id_u32_f32_x4_x3_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->fields > b->fields) - (a->fields < b->fields);
    return order ? order : slot_id_u32_f32_x4_x3_triple_option_compare(a->measured, b->measured);
}
struct watch watch_clone(const struct watch *x) {
    return *x;
}
bool watch_equal(const struct watch *a, const struct watch *b) {
    return a->threshold == b->threshold && f64_f64_pair_option_equal(a->quiet, b->quiet);
}
int watch_compare(const struct watch *a, const struct watch *b) {
    int order = (a->threshold > b->threshold) - (a->threshold < b->threshold);
    return order ? order : f64_f64_pair_option_compare(a->quiet, b->quiet);
}
struct watch_option watch_option_clone(struct watch_option x) {
    return x;
}
bool watch_option_equal(struct watch_option a, struct watch_option b) {
    return a.some == b.some && (!a.some || watch_equal(&a.value, &b.value));
}
int watch_option_compare(struct watch_option a, struct watch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return watch_compare(&a.value, &b.value);
}
struct geometry_entry geometry_entry_clone(const struct geometry_entry *x) {
    struct geometry_entry copy = *x;
    copy.reading = geometry_reading_clone(&copy.reading);
    copy.answer = plan_value_clone(&copy.answer);
    return copy;
}
bool geometry_entry_equal(const struct geometry_entry *a, const struct geometry_entry *b) {
    return size_option_equal(a->view, b->view) && slot_id_option_equal(a->target, b->target) && size_option_equal(a->scroll, b->scroll) && watch_option_equal(a->rows, b->rows) && a->flags == b->flags && geometry_reading_equal(&a->reading, &b->reading) && plan_value_equal(&a->answer, &b->answer);
}
int geometry_entry_compare(const struct geometry_entry *a, const struct geometry_entry *b) {
    int order = size_option_compare(a->view, b->view);
    if (!order) order = slot_id_option_compare(a->target, b->target);
    if (!order) order = size_option_compare(a->scroll, b->scroll);
    if (!order) order = watch_option_compare(a->rows, b->rows);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = geometry_reading_compare(&a->reading, &b->reading);
    return order ? order : plan_value_compare(&a->answer, &b->answer);
}
struct size_geometry_entry_pair_list size_geometry_entry_pair_list_clone(struct size_geometry_entry_pair_list x) {
    struct size_geometry_entry_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_geometry_entry_pair_clone(item);
    return copy;
}
bool size_geometry_entry_pair_list_equal(struct size_geometry_entry_pair_list a, struct size_geometry_entry_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_geometry_entry_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_geometry_entry_pair_list_compare(struct size_geometry_entry_pair_list a, struct size_geometry_entry_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_geometry_entry_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct geometry_request_view_measurement_list geometry_request_view_measurement_list_clone(struct geometry_request_view_measurement_list x) {
    struct geometry_request_view_measurement_list copy = COPY(x);
    return copy;
}
bool geometry_request_view_measurement_list_equal(struct geometry_request_view_measurement_list a, struct geometry_request_view_measurement_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(geometry_request_view_measurement_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int geometry_request_view_measurement_list_compare(struct geometry_request_view_measurement_list a, struct geometry_request_view_measurement_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = geometry_request_view_measurement_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct geometry_request_slot_id_u32_f32_x4_x3_triple_list geometry_request_slot_id_u32_f32_x4_x3_triple_list_clone(struct geometry_request_slot_id_u32_f32_x4_x3_triple_list x) {
    struct geometry_request_slot_id_u32_f32_x4_x3_triple_list copy = COPY(x);
    return copy;
}
bool geometry_request_slot_id_u32_f32_x4_x3_triple_list_equal(struct geometry_request_slot_id_u32_f32_x4_x3_triple_list a, struct geometry_request_slot_id_u32_f32_x4_x3_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(geometry_request_slot_id_u32_f32_x4_x3_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int geometry_request_slot_id_u32_f32_x4_x3_triple_list_compare(struct geometry_request_slot_id_u32_f32_x4_x3_triple_list a, struct geometry_request_slot_id_u32_f32_x4_x3_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = geometry_request_slot_id_u32_f32_x4_x3_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct geometry_samples geometry_samples_clone(const struct geometry_samples *x) {
    struct geometry_samples copy = *x;
    copy.entries = size_geometry_entry_pair_list_clone(copy.entries);
    copy.views = geometry_request_view_measurement_list_clone(copy.views);
    copy.scrolls = geometry_request_slot_id_u32_f32_x4_x3_triple_list_clone(copy.scrolls);
    copy.view_targets = slot_id_size_map_clone(copy.view_targets);
    copy.scroll_targets = slot_id_size_map_clone(copy.scroll_targets);
    return copy;
}
bool geometry_samples_equal(const struct geometry_samples *a, const struct geometry_samples *b) {
    return a->project == b->project && a->safe == b->safe && a->keyboard == b->keyboard && a->chain == b->chain && a->hierarchy == b->hierarchy && size_geometry_entry_pair_list_equal(a->entries, b->entries) && geometry_request_view_measurement_list_equal(a->views, b->views) && geometry_request_slot_id_u32_f32_x4_x3_triple_list_equal(a->scrolls, b->scrolls) && slot_id_size_map_equal(a->view_targets, b->view_targets) && slot_id_size_map_equal(a->scroll_targets, b->scroll_targets) && a->generation == b->generation;
}
int geometry_samples_compare(const struct geometry_samples *a, const struct geometry_samples *b) {
    int order = 0;
    if (!order) order = (a->safe > b->safe) - (a->safe < b->safe);
    if (!order) order = (a->keyboard > b->keyboard) - (a->keyboard < b->keyboard);
    if (!order) order = (a->chain > b->chain) - (a->chain < b->chain);
    if (!order) order = (a->hierarchy > b->hierarchy) - (a->hierarchy < b->hierarchy);
    if (!order) order = size_geometry_entry_pair_list_compare(a->entries, b->entries);
    if (!order) order = geometry_request_view_measurement_list_compare(a->views, b->views);
    if (!order) order = geometry_request_slot_id_u32_f32_x4_x3_triple_list_compare(a->scrolls, b->scrolls);
    if (!order) order = slot_id_size_map_compare(a->view_targets, b->view_targets);
    if (!order) order = slot_id_size_map_compare(a->scroll_targets, b->scroll_targets);
    return order ? order : (a->generation > b->generation) - (a->generation < b->generation);
}
struct native_band native_band_clone(const struct native_band *x) {
    return *x;
}
bool native_band_equal(const struct native_band *a, const struct native_band *b) {
    return a->relation == b->relation && a->kinds == b->kinds && a->vertical_bar_edge == b->vertical_bar_edge && a->sidebar_available == b->sidebar_available && a->available == b->available && f32_x4_equal(&a->frame, &b->frame) && f32_x4_equal(&a->insets, &b->insets) && a->keyboard_kind == b->keyboard_kind && a->keyboard_tracking == b->keyboard_tracking && a->keyboard_near == b->keyboard_near && a->keyboard_away == b->keyboard_away && f32_x4_equal(&a->keyboard_frame, &b->keyboard_frame) && a->bar_side == b->bar_side && a->bar_width == b->bar_width;
}
int native_band_compare(const struct native_band *a, const struct native_band *b) {
    int order = (a->relation > b->relation) - (a->relation < b->relation);
    if (!order) order = (a->kinds > b->kinds) - (a->kinds < b->kinds);
    if (!order) order = (a->vertical_bar_edge > b->vertical_bar_edge) - (a->vertical_bar_edge < b->vertical_bar_edge);
    if (!order) order = (a->sidebar_available > b->sidebar_available) - (a->sidebar_available < b->sidebar_available);
    if (!order) order = (a->available > b->available) - (a->available < b->available);
    if (!order) order = f32_x4_compare(&a->frame, &b->frame);
    if (!order) order = f32_x4_compare(&a->insets, &b->insets);
    if (!order) order = (a->keyboard_kind > b->keyboard_kind) - (a->keyboard_kind < b->keyboard_kind);
    if (!order) order = (a->keyboard_tracking > b->keyboard_tracking) - (a->keyboard_tracking < b->keyboard_tracking);
    if (!order) order = (a->keyboard_near > b->keyboard_near) - (a->keyboard_near < b->keyboard_near);
    if (!order) order = (a->keyboard_away > b->keyboard_away) - (a->keyboard_away < b->keyboard_away);
    if (!order) order = f32_x4_compare(&a->keyboard_frame, &b->keyboard_frame);
    if (!order) order = (a->bar_side > b->bar_side) - (a->bar_side < b->bar_side);
    return order ? order : (a->bar_width > b->bar_width) - (a->bar_width < b->bar_width);
}
struct reserved_region reserved_region_clone(const struct reserved_region *x) {
    return *x;
}
bool reserved_region_equal(const struct reserved_region *a, const struct reserved_region *b) {
    return a->id == b->id && a->kind == b->kind && a->active == b->active && f32_x4_equal(&a->frame, &b->frame) && f32_x4_equal(&a->margins, &b->margins);
}
int reserved_region_compare(const struct reserved_region *a, const struct reserved_region *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->active > b->active) - (a->active < b->active);
    if (!order) order = f32_x4_compare(&a->frame, &b->frame);
    return order ? order : f32_x4_compare(&a->margins, &b->margins);
}
struct native_report native_report_clone(const struct native_report *x) {
    struct native_report copy = *x;
    copy.bands = native_band_list_clone(copy.bands);
    copy.reserved = reserved_region_list_option_clone(copy.reserved);
    return copy;
}
bool native_report_equal(const struct native_report *a, const struct native_report *b) {
    return native_band_list_equal(a->bands, b->bands) && reserved_region_list_option_equal(a->reserved, b->reserved) && (a->auxiliary == b->auxiliary || (a->auxiliary && b->auxiliary && f32_x4_x2_equal(a->auxiliary, b->auxiliary)));
}
int native_report_compare(const struct native_report *a, const struct native_report *b) {
    int order = native_band_list_compare(a->bands, b->bands);
    if (!order) order = reserved_region_list_option_compare(a->reserved, b->reserved);
    return order ? order : (!a->auxiliary || !b->auxiliary ? !!a->auxiliary - !!b->auxiliary : f32_x4_x2_compare(a->auxiliary, b->auxiliary));
}
struct native_snapshot native_snapshot_clone(const struct native_snapshot *x) {
    struct native_snapshot copy = *x;
    copy.bands = native_band_list_clone(copy.bands);
    copy.reserved = reserved_region_list_option_clone(copy.reserved);
    copy.auxiliary = SHARE(copy.auxiliary);
    return copy;
}
bool native_snapshot_equal(const struct native_snapshot *a, const struct native_snapshot *b) {
    return native_band_list_equal(a->bands, b->bands) && reserved_region_list_option_equal(a->reserved, b->reserved) && (a->auxiliary == b->auxiliary || (a->auxiliary && b->auxiliary && f32_x4_x2_equal(a->auxiliary, b->auxiliary)));
}
int native_snapshot_compare(const struct native_snapshot *a, const struct native_snapshot *b) {
    int order = native_band_list_compare(a->bands, b->bands);
    if (!order) order = reserved_region_list_option_compare(a->reserved, b->reserved);
    return order ? order : (!a->auxiliary || !b->auxiliary ? !!a->auxiliary - !!b->auxiliary : f32_x4_x2_compare(a->auxiliary, b->auxiliary));
}
struct results_visits results_visits_clone(const struct results_visits *x) {
    return *x;
}
bool results_visits_equal(const struct results_visits *a, const struct results_visits *b) {
    return a->top == b->top && a->entry == b->entry && a->pairs == b->pairs;
}
int results_visits_compare(const struct results_visits *a, const struct results_visits *b) {
    int order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct route_ops route_ops_clone(const struct route_ops *x) {
    return *x;
}
bool route_ops_equal(const struct route_ops *a, const struct route_ops *b) {
    return a->mount == b->mount
#if !EXACT_CORE_PRODUCT
        && a->reload_value == b->reload_value
#endif
        && a->lower == b->lower
        && a->guards == b->guards
        && a->reset == b->reset
        && a->windows == b->windows
        && results_visits_equal(&a->visits, &b->visits)
        && a->columns == b->columns
        && a->stage_columns == b->stage_columns;
}
int route_ops_compare(const struct route_ops *a, const struct route_ops *b) {
    int order = 0;
    if (!order) order = 0;
#if !EXACT_CORE_PRODUCT
    if (!order) order = 0;
#endif
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = results_visits_compare(&a->visits, &b->visits);
    if (!order) order = 0;
    if (!order) order = 0;
    return order;
}
struct route_guard_spec route_guard_spec_clone(const struct route_guard_spec *x) {
    struct route_guard_spec copy = *x;
    copy.steps = core_eval_step_list_clone(copy.steps);
    copy.resources = size_list_clone(copy.resources);
    return copy;
}
bool route_guard_spec_equal(const struct route_guard_spec *a, const struct route_guard_spec *b) {
    return a->route == b->route && core_eval_step_list_equal(a->steps, b->steps) && a->redirect_to == b->redirect_to && size_list_equal(a->resources, b->resources);
}
int route_guard_spec_compare(const struct route_guard_spec *a, const struct route_guard_spec *b) {
    int order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = core_eval_step_list_compare(a->steps, b->steps);
    if (!order) order = (a->redirect_to > b->redirect_to) - (a->redirect_to < b->redirect_to);
    return order ? order : size_list_compare(a->resources, b->resources);
}
struct guard_writes guard_writes_clone(const struct guard_writes *x) {
    struct guard_writes copy = *x;
    copy.slots = size_plan_value_pair_option_x2_clone(&copy.slots);
    return copy;
}
bool guard_writes_equal(const struct guard_writes *a, const struct guard_writes *b) {
    return size_plan_value_pair_option_x2_equal(&a->slots, &b->slots) && a->reset == b->reset;
}
int guard_writes_compare(const struct guard_writes *a, const struct guard_writes *b) {
    int order = size_plan_value_pair_option_x2_compare(&a->slots, &b->slots);
    return order ? order : (a->reset > b->reset) - (a->reset < b->reset);
}
struct single_verdict single_verdict_clone(const struct single_verdict *x) {
    return *x;
}
bool single_verdict_equal(const struct single_verdict *a, const struct single_verdict *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SINGLE_VERDICT_REDIRECT:
        return a->redirect == b->redirect;
    default:
        return true;
    }
}
int single_verdict_compare(const struct single_verdict *a, const struct single_verdict *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SINGLE_VERDICT_REDIRECT: {
        return (a->redirect > b->redirect) - (a->redirect < b->redirect);
    }
    default:
        return 0;
    }
}
struct held_call held_call_clone(const struct held_call *x) {
    struct held_call copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    copy.third = instances_context_plan_value_clone(&copy.third);
    return copy;
}
bool held_call_equal(const struct held_call *a, const struct held_call *b) {
    return a->first == b->first && plan_value_list_equal(a->second, b->second) && instances_context_plan_value_equal(&a->third, &b->third);
}
int held_call_compare(const struct held_call *a, const struct held_call *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = plan_value_list_compare(a->second, b->second);
    return order ? order : instances_context_plan_value_compare(&a->third, &b->third);
}
struct open_swipe open_swipe_clone(const struct open_swipe *x) {
    struct open_swipe copy = *x;
    copy.closed = held_call_clone(&copy.closed);
    return copy;
}
bool open_swipe_equal(const struct open_swipe *a, const struct open_swipe *b) {
    return slot_id_equal(a->row, b->row) && a->generation == b->generation && held_call_equal(&a->closed, &b->closed);
}
int open_swipe_compare(const struct open_swipe *a, const struct open_swipe *b) {
    int order = slot_id_compare(a->row, b->row);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : held_call_compare(&a->closed, &b->closed);
}
struct failure_target failure_target_clone(struct failure_target x) {
    return x;
}
bool failure_target_equal(struct failure_target a, struct failure_target b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FAILURE_TARGET_HEAD:
        return a.head == b.head;
    case FAILURE_TARGET_TAIL:
        return a.tail == b.tail;
    case FAILURE_TARGET_MUTATION:
        return a.mutation == b.mutation;
    default:
        return true;
    }
}
int failure_target_compare(struct failure_target a, struct failure_target b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case FAILURE_TARGET_HEAD: {
        return (a.head > b.head) - (a.head < b.head);
    }
    case FAILURE_TARGET_TAIL: {
        return (a.tail > b.tail) - (a.tail < b.tail);
    }
    case FAILURE_TARGET_MUTATION: {
        return (a.mutation > b.mutation) - (a.mutation < b.mutation);
    }
    default:
        return 0;
    }
}
struct geometry_geometry geometry_geometry_clone(const struct geometry_geometry *x) {
    struct geometry_geometry copy = *x;
    copy.frames = slice_f64_x4_map_clone(copy.frames);
    copy.transformed = slice_f64_x4_map_clone(copy.transformed);
    copy.langs = slice_slice_option_pair_list_clone(copy.langs);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    copy.scrollers = slice_f64_x6_map_clone(copy.scrollers);
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    copy.fields = slice_u32_x2_map_clone(copy.fields);
#endif
    return copy;
}
bool geometry_geometry_equal(const struct geometry_geometry *a, const struct geometry_geometry *b) {
    return slice_f64_x4_map_equal(a->frames, b->frames)
        && slice_f64_x4_map_equal(a->transformed, b->transformed)
        && slice_slice_option_pair_list_equal(a->langs, b->langs)
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
        && slice_f64_x6_map_equal(a->scrollers, b->scrollers)
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
        && slice_u32_x2_map_equal(a->fields, b->fields)
        && a->ranges == b->ranges
#endif
        ;
}
int geometry_geometry_compare(const struct geometry_geometry *a, const struct geometry_geometry *b) {
    int order = 0;
    if (!order) order = slice_f64_x4_map_compare(a->frames, b->frames);
    if (!order) order = slice_f64_x4_map_compare(a->transformed, b->transformed);
    if (!order) order = slice_slice_option_pair_list_compare(a->langs, b->langs);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    if (!order) order = slice_f64_x6_map_compare(a->scrollers, b->scrollers);
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    if (!order) order = slice_u32_x2_map_compare(a->fields, b->fields);
    if (!order) order = 0;
#endif
    return order;
}
struct core_plan_list_child core_plan_list_child_clone(struct core_plan_list_child x) {
    return x;
}
bool core_plan_list_child_equal(struct core_plan_list_child a, struct core_plan_list_child b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORE_PLAN_LIST_CHILD_ROW:
        return a.row == b.row;
    case CORE_PLAN_LIST_CHILD_SPACE:
        return a.space.first == b.space.first && a.space.second == b.space.second;
    default:
        return true;
    }
}
int core_plan_list_child_compare(struct core_plan_list_child a, struct core_plan_list_child b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORE_PLAN_LIST_CHILD_ROW: {
        return (a.row > b.row) - (a.row < b.row);
    }
    case CORE_PLAN_LIST_CHILD_SPACE: {
        int order = (a.space.first > b.space.first) - (a.space.first < b.space.first);
        return order ? order : (a.space.second > b.space.second) - (a.space.second < b.space.second);
    }
    default:
        return 0;
    }
}
struct list_mounted list_mounted_clone(const struct list_mounted *x) {
    struct list_mounted copy = *x;
    copy.facts = SHARE(copy.facts);
    return copy;
}
bool list_mounted_equal(const struct list_mounted *a, const struct list_mounted *b) {
    return core_plan_list_child_equal(a->child, b->child) && slot_id_option_equal(a->slot, b->slot) && (a->facts == b->facts || (a->facts && b->facts && row_facts_equal(a->facts, b->facts)));
}
int list_mounted_compare(const struct list_mounted *a, const struct list_mounted *b) {
    int order = core_plan_list_child_compare(a->child, b->child);
    if (!order) order = slot_id_option_compare(a->slot, b->slot);
    return order ? order : (!a->facts || !b->facts ? !!a->facts - !!b->facts : row_facts_compare(a->facts, b->facts));
}
struct row_facts row_facts_clone(const struct row_facts *x) {
    struct row_facts copy = *x;
    copy.reads = size_set_clone(copy.reads);
    copy.style = size_row_style_shared_pair_option_clone(copy.style);
    copy.panels = SHARE(copy.panels);
    return copy;
}
bool row_facts_equal(const struct row_facts *a, const struct row_facts *b) {
    return size_set_equal(a->reads, b->reads) && size_row_style_shared_pair_option_equal(a->style, b->style) && a->bytes == b->bytes && (a->panels == b->panels || (a->panels && b->panels && tabs_facts_equal(a->panels, b->panels)));
}
int row_facts_compare(const struct row_facts *a, const struct row_facts *b) {
    int order = size_set_compare(a->reads, b->reads);
    if (!order) order = size_row_style_shared_pair_option_compare(a->style, b->style);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    return order ? order : (!a->panels || !b->panels ? !!a->panels - !!b->panels : tabs_facts_compare(a->panels, b->panels));
}
struct section_space_option section_space_option_clone(struct section_space_option x) {
    return x;
}
bool section_space_option_equal(struct section_space_option a, struct section_space_option b) {
    return a.some == b.some && (!a.some || section_space_equal(a.value, b.value));
}
int section_space_option_compare(struct section_space_option a, struct section_space_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return section_space_compare(a.value, b.value);
}
struct sections sections_clone(const struct sections *x) {
    struct sections copy = *x;
    copy.known = SHARE(copy.known);
    return copy;
}
bool sections_equal(const struct sections *a, const struct sections *b) {
    return a->grouped == b->grouped && (a->known == b->known || (a->known && b->known && slice_section_shared_map_equal((*a->known), (*b->known))));
}
int sections_compare(const struct sections *a, const struct sections *b) {
    int order = (a->grouped > b->grouped) - (a->grouped < b->grouped);
    return order ? order : (!a->known || !b->known ? !!a->known - !!b->known : slice_section_shared_map_compare((*a->known), (*b->known)));
}
struct sections sections_default(void) {
    return (struct sections){.known = BOX((struct slice_section_shared_map){})};
}
struct measured_reads measured_reads_clone(const struct measured_reads *x) {
    struct measured_reads copy = *x;
    copy.rows = directory_directory_size_set_shared_clone(&copy.rows);
    copy.cells = directory_directory_size_clone(&copy.cells);
    copy.toggled = size_list_clone(copy.toggled);
    return copy;
}
bool measured_reads_equal(const struct measured_reads *a, const struct measured_reads *b) {
    return directory_directory_size_set_shared_equal(&a->rows, &b->rows) && directory_directory_size_equal(&a->cells, &b->cells) && size_list_equal(a->toggled, b->toggled) && a->reset == b->reset;
}
int measured_reads_compare(const struct measured_reads *a, const struct measured_reads *b) {
    int order = directory_directory_size_set_shared_compare(&a->rows, &b->rows);
    if (!order) order = directory_directory_size_compare(&a->cells, &b->cells);
    if (!order) order = size_list_compare(a->toggled, b->toggled);
    return order ? order : (a->reset > b->reset) - (a->reset < b->reset);
}
struct measured_reads measured_reads_default(void) {
    return (struct measured_reads){.rows = directory_directory_size_set_shared_default(), .cells = directory_directory_size_default()};
}
struct core_plan_placement_placement core_plan_placement_placement_clone(const struct core_plan_placement_placement *x) {
    struct core_plan_placement_placement copy = *x;
    copy.shown = slice_f64_bool_triple_list_option_clone(copy.shown);
    return copy;
}
bool core_plan_placement_placement_equal(const struct core_plan_placement_placement *a, const struct core_plan_placement_placement *b) {
    return planner_equal(&a->planner, &b->planner)
        && a->displacement == b->displacement
        && slice_f64_bool_triple_list_option_equal(a->shown, b->shown)
        && slice_option_equal(a->section, b->section)
        && a->inside == b->inside
        && size_option_equal(a->paging, b->paging)
        && a->other == b->other
        && a->moves == b->moves
        && scroll_placement_request_option_equal(a->published, b->published)
        && a->revealed == b->revealed
        && a->directed == b->directed
        && a->resume_at_clip == b->resume_at_clip
        && a->nearest == b->nearest
        && slice_option_equal(a->goal, b->goal)
        && a->gliding == b->gliding
#if EXACT_HOST_APPKIT
        && f32_option_equal(a->top, b->top)
#endif
        && f64_option_equal(a->echo, b->echo)
#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
        && u32_option_option_equal(a->requested_top, b->requested_top)
#endif
        ;
}
int core_plan_placement_placement_compare(const struct core_plan_placement_placement *a, const struct core_plan_placement_placement *b) {
    int order = 0;
    if (!order) order = planner_compare(&a->planner, &b->planner);
    if (!order) order = (a->displacement > b->displacement) - (a->displacement < b->displacement);
    if (!order) order = slice_f64_bool_triple_list_option_compare(a->shown, b->shown);
    if (!order) order = slice_option_compare(a->section, b->section);
    if (!order) order = (a->inside > b->inside) - (a->inside < b->inside);
    if (!order) order = size_option_compare(a->paging, b->paging);
    if (!order) order = (a->other > b->other) - (a->other < b->other);
    if (!order) order = (a->moves > b->moves) - (a->moves < b->moves);
    if (!order) order = scroll_placement_request_option_compare(a->published, b->published);
    if (!order) order = (a->revealed > b->revealed) - (a->revealed < b->revealed);
    if (!order) order = (a->directed > b->directed) - (a->directed < b->directed);
    if (!order) order = (a->resume_at_clip > b->resume_at_clip) - (a->resume_at_clip < b->resume_at_clip);
    if (!order) order = (a->nearest > b->nearest) - (a->nearest < b->nearest);
    if (!order) order = slice_option_compare(a->goal, b->goal);
    if (!order) order = (a->gliding > b->gliding) - (a->gliding < b->gliding);
#if EXACT_HOST_APPKIT
    if (!order) order = f32_option_compare(a->top, b->top);
#endif
    if (!order) order = f64_option_compare(a->echo, b->echo);
#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
    if (!order) order = u32_option_option_compare(a->requested_top, b->requested_top);
#endif
    return order;
}
struct jump_buffer jump_buffer_clone(struct jump_buffer x) {
    return x;
}
bool jump_buffer_equal(struct jump_buffer a, struct jump_buffer b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case JUMP_BUFFER_SHIFT_AT_EDGES:
        return a.shift_at_edges.retain == b.shift_at_edges.retain;
    default:
        return true;
    }
}
int jump_buffer_compare(struct jump_buffer a, struct jump_buffer b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case JUMP_BUFFER_SHIFT_AT_EDGES: {
        return (a.shift_at_edges.retain > b.shift_at_edges.retain) - (a.shift_at_edges.retain < b.shift_at_edges.retain);
    }
    default:
        return 0;
    }
}
struct jump_buffer_option jump_buffer_option_clone(struct jump_buffer_option x) {
    return x;
}
bool jump_buffer_option_equal(struct jump_buffer_option a, struct jump_buffer_option b) {
    return a.some == b.some && (!a.some || jump_buffer_equal(a.value, b.value));
}
int jump_buffer_option_compare(struct jump_buffer_option a, struct jump_buffer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return jump_buffer_compare(a.value, b.value);
}
struct list_list list_list_clone(const struct list_list *x) {
    struct list_list copy = *x;
    copy.site = SHARE(copy.site);
    copy.options = lists_options_clone(&copy.options);
    copy.items = SHARE(copy.items);
    copy.prefix = SHARE(copy.prefix);
    copy.suffix = SHARE(copy.suffix);
    copy.fresh = size_template_keyed_pair_list_clone(copy.fresh);
    copy.staged_prefix = template_keyed_list_clone(copy.staged_prefix);
    copy.staged_suffix = template_keyed_list_clone(copy.staged_suffix);
    copy.index = SHARE(copy.index);
    copy.sections = sections_clone(&copy.sections);
    copy.subject = SHARE(copy.subject);
    copy.subject_props = SHARE(copy.subject_props);
    copy.body_reads = SHARE(copy.body_reads);
    copy.measured_reads = measured_reads_clone(&copy.measured_reads);
    copy.zeroes = SHARE(copy.zeroes);
    copy.mounted = SHARE(copy.mounted);
    copy.placement = core_plan_placement_placement_clone(&copy.placement);
    copy.mounts = SHARE(copy.mounts);
    copy.pending_reorder_drop = slice_set_option_clone(copy.pending_reorder_drop);
    return copy;
}
bool list_list_equal(const struct list_list *a, const struct list_list *b) {
    return (a->site == b->site || (a->site && b->site && sole_site_equal(a->site, b->site)))
        && lists_options_equal(&a->options, &b->options)
        && section_space_option_equal(a->section_space, b->section_space)
#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
        && a->editing == b->editing
#endif
#if !EXACT_CORE_PRODUCT
        && a->keep_initial_page == b->keep_initial_page
#endif
        && (a->items == b->items || (a->items && b->items && template_keyed_list_equal((*a->items), (*b->items))))
        && (a->prefix == b->prefix || (a->prefix && b->prefix && template_keyed_list_equal((*a->prefix), (*b->prefix))))
        && (a->suffix == b->suffix || (a->suffix && b->suffix && template_keyed_list_equal((*a->suffix), (*b->suffix))))
        && size_template_keyed_pair_list_equal(a->fresh, b->fresh)
        && template_keyed_list_equal(a->staged_prefix, b->staged_prefix)
        && template_keyed_list_equal(a->staged_suffix, b->staged_suffix)
        && a->staged_pop_front == b->staged_pop_front
        && a->staged_pop_back == b->staged_pop_back
        && a->duplicates == b->duplicates
        && (a->index == b->index || (a->index && b->index && size_index_equal(a->index, b->index)))
        && sections_equal(&a->sections, &b->sections)
        && (a->subject == b->subject || (a->subject && b->subject && size_set_equal((*a->subject), (*b->subject))))
        && (a->subject_props == b->subject_props || (a->subject_props && b->subject_props && u32_set_equal((*a->subject_props), (*b->subject_props))))
        && a->subject_enclosing == b->subject_enclosing
        && a->row_enclosing == b->row_enclosing
        && (a->body_reads == b->body_reads || (a->body_reads && b->body_reads && size_set_equal((*a->body_reads), (*b->body_reads))))
        && measured_reads_equal(&a->measured_reads, &b->measured_reads)
        && a->bytes == b->bytes
        && (a->zeroes == b->zeroes || (a->zeroes && b->zeroes && zeroes_equal(a->zeroes, b->zeroes)))
        && (a->mounted == b->mounted || (a->mounted && b->mounted && list_mounted_list_equal((*a->mounted), (*b->mounted))))
        && f64_f64_body_font_triple_option_equal(a->port, b->port)
        && a->offset == b->offset
        && f64_option_equal(a->quiet_origin, b->quiet_origin)
        && a->observed_offset == b->observed_offset
        && a->anchor_shift == b->anchor_shift
        && core_plan_placement_placement_equal(&a->placement, &b->placement)
        && a->start_armed == b->start_armed
        && a->edge_armed == b->edge_armed
        && a->remeasure == b->remeasure
        && (a->mounts == b->mounts || (a->mounts && b->mounts && generations_mounts_equal(a->mounts, b->mounts)))
        && slice_set_option_equal(a->pending_reorder_drop, b->pending_reorder_drop)
        && u8_option_equal(a->opening_reserve, b->opening_reserve)
        && jump_buffer_option_equal(a->jump_buffer, b->jump_buffer)
        && f64_x2_equal(&a->lead_mult, &b->lead_mult)
        && bool_option_equal(a->nearby_images, b->nearby_images)
        && a->retain_rows == b->retain_rows
        && size_option_equal(a->passed, b->passed);
}
int list_list_compare(const struct list_list *a, const struct list_list *b) {
    int order = 0;
    if (!order) order = (!a->site || !b->site ? !!a->site - !!b->site : sole_site_compare(a->site, b->site));
    if (!order) order = lists_options_compare(&a->options, &b->options);
    if (!order) order = section_space_option_compare(a->section_space, b->section_space);
#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
    if (!order) order = (a->editing > b->editing) - (a->editing < b->editing);
#endif
#if !EXACT_CORE_PRODUCT
    if (!order) order = (a->keep_initial_page > b->keep_initial_page) - (a->keep_initial_page < b->keep_initial_page);
#endif
    if (!order) order = (!a->items || !b->items ? !!a->items - !!b->items : template_keyed_list_compare((*a->items), (*b->items)));
    if (!order) order = (!a->prefix || !b->prefix ? !!a->prefix - !!b->prefix : template_keyed_list_compare((*a->prefix), (*b->prefix)));
    if (!order) order = (!a->suffix || !b->suffix ? !!a->suffix - !!b->suffix : template_keyed_list_compare((*a->suffix), (*b->suffix)));
    if (!order) order = size_template_keyed_pair_list_compare(a->fresh, b->fresh);
    if (!order) order = template_keyed_list_compare(a->staged_prefix, b->staged_prefix);
    if (!order) order = template_keyed_list_compare(a->staged_suffix, b->staged_suffix);
    if (!order) order = (a->staged_pop_front > b->staged_pop_front) - (a->staged_pop_front < b->staged_pop_front);
    if (!order) order = (a->staged_pop_back > b->staged_pop_back) - (a->staged_pop_back < b->staged_pop_back);
    if (!order) order = (a->duplicates > b->duplicates) - (a->duplicates < b->duplicates);
    if (!order) order = (!a->index || !b->index ? !!a->index - !!b->index : size_index_compare(a->index, b->index));
    if (!order) order = sections_compare(&a->sections, &b->sections);
    if (!order) order = (!a->subject || !b->subject ? !!a->subject - !!b->subject : size_set_compare((*a->subject), (*b->subject)));
    if (!order) order = (!a->subject_props || !b->subject_props ? !!a->subject_props - !!b->subject_props : u32_set_compare((*a->subject_props), (*b->subject_props)));
    if (!order) order = (a->subject_enclosing > b->subject_enclosing) - (a->subject_enclosing < b->subject_enclosing);
    if (!order) order = (a->row_enclosing > b->row_enclosing) - (a->row_enclosing < b->row_enclosing);
    if (!order) order = (!a->body_reads || !b->body_reads ? !!a->body_reads - !!b->body_reads : size_set_compare((*a->body_reads), (*b->body_reads)));
    if (!order) order = measured_reads_compare(&a->measured_reads, &b->measured_reads);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (!a->zeroes || !b->zeroes ? !!a->zeroes - !!b->zeroes : zeroes_compare(a->zeroes, b->zeroes));
    if (!order) order = (!a->mounted || !b->mounted ? !!a->mounted - !!b->mounted : list_mounted_list_compare((*a->mounted), (*b->mounted)));
    if (!order) order = f64_f64_body_font_triple_option_compare(a->port, b->port);
    if (!order) order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = f64_option_compare(a->quiet_origin, b->quiet_origin);
    if (!order) order = (a->observed_offset > b->observed_offset) - (a->observed_offset < b->observed_offset);
    if (!order) order = (a->anchor_shift > b->anchor_shift) - (a->anchor_shift < b->anchor_shift);
    if (!order) order = core_plan_placement_placement_compare(&a->placement, &b->placement);
    if (!order) order = (a->start_armed > b->start_armed) - (a->start_armed < b->start_armed);
    if (!order) order = (a->edge_armed > b->edge_armed) - (a->edge_armed < b->edge_armed);
    if (!order) order = (a->remeasure > b->remeasure) - (a->remeasure < b->remeasure);
    if (!order) order = (!a->mounts || !b->mounts ? !!a->mounts - !!b->mounts : generations_mounts_compare(a->mounts, b->mounts));
    if (!order) order = slice_set_option_compare(a->pending_reorder_drop, b->pending_reorder_drop);
    if (!order) order = u8_option_compare(a->opening_reserve, b->opening_reserve);
    if (!order) order = jump_buffer_option_compare(a->jump_buffer, b->jump_buffer);
    if (!order) order = f64_x2_compare(&a->lead_mult, &b->lead_mult);
    if (!order) order = bool_option_compare(a->nearby_images, b->nearby_images);
    if (!order) order = (a->retain_rows > b->retain_rows) - (a->retain_rows < b->retain_rows);
    if (!order) order = size_option_compare(a->passed, b->passed);
    return order;
}
struct zeroes zeroes_clone(const struct zeroes *x) {
    struct zeroes copy = *x;
    copy.keys = slice_set_clone(copy.keys);
    copy.undo = slice_bool_pair_list_option_clone(copy.undo);
    return copy;
}
bool zeroes_equal(const struct zeroes *a, const struct zeroes *b) {
    return slice_set_equal(a->keys, b->keys) && slice_bool_pair_list_option_equal(a->undo, b->undo);
}
int zeroes_compare(const struct zeroes *a, const struct zeroes *b) {
    int order = slice_set_compare(a->keys, b->keys);
    return order ? order : slice_bool_pair_list_option_compare(a->undo, b->undo);
}
struct index_turn index_turn_clone(const struct index_turn *x) {
    struct index_turn copy = *x;
    copy.first = SHARE(copy.first);
    copy.second = SHARE(copy.second);
    return copy;
}
bool index_turn_equal(const struct index_turn *a, const struct index_turn *b) {
    return (a->first == b->first || (a->first && b->first && size_index_equal(a->first, b->first))) && (a->second == b->second || (a->second && b->second && zeroes_equal(a->second, b->second)));
}
int index_turn_compare(const struct index_turn *a, const struct index_turn *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : size_index_compare(a->first, b->first));
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : zeroes_compare(a->second, b->second));
}
struct index_turn_option index_turn_option_clone(struct index_turn_option x) {
    struct index_turn_option copy = x;
    if (copy.some) copy.value = index_turn_clone(&copy.value);
    return copy;
}
bool index_turn_option_equal(struct index_turn_option a, struct index_turn_option b) {
    return a.some == b.some && (!a.some || index_turn_equal(&a.value, &b.value));
}
int index_turn_option_compare(struct index_turn_option a, struct index_turn_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return index_turn_compare(&a.value, &b.value);
}
struct list_patch list_patch_clone(const struct list_patch *x) {
    struct list_patch copy = *x;
    copy.index_turn = index_turn_option_clone(copy.index_turn);
    copy.list = list_list_clone(&copy.list);
    copy.live = instances_instances_plan_value_clone(&copy.live);
    return copy;
}
bool list_patch_equal(const struct list_patch *a, const struct list_patch *b) {
    return index_turn_option_equal(a->index_turn, b->index_turn) && list_list_equal(&a->list, &b->list) && instances_instances_plan_value_equal(&a->live, &b->live);
}
int list_patch_compare(const struct list_patch *a, const struct list_patch *b) {
    int order = index_turn_option_compare(a->index_turn, b->index_turn);
    if (!order) order = list_list_compare(&a->list, &b->list);
    return order ? order : instances_instances_plan_value_compare(&a->live, &b->live);
}
struct section section_clone(const struct section *x) {
    struct section copy = *x;
    copy.item = plan_value_clone(&copy.item);
    copy.rows = SHARE(copy.rows);
    copy.extents = SHARE(copy.extents);
    copy.nodes = size_list_clone(copy.nodes);
    return copy;
}
bool section_equal(const struct section *a, const struct section *b) {
    return plan_value_equal(&a->item, &b->item) && (a->rows == b->rows || (a->rows && b->rows && template_keyed_list_equal((*a->rows), (*b->rows)))) && (a->extents == b->extents || (a->extents && b->extents && section_extent_list_equal((*a->extents), (*b->extents)))) && a->estimate == b->estimate && a->measured == b->measured && a->gap == b->gap && a->lead == b->lead && a->tail == b->tail && a->card == b->card && size_range_equal(a->built, b->built) && size_list_equal(a->nodes, b->nodes) && f64_x2_equal(&a->spacers, &b->spacers);
}
int section_compare(const struct section *a, const struct section *b) {
    int order = plan_value_compare(&a->item, &b->item);
    if (!order) order = (!a->rows || !b->rows ? !!a->rows - !!b->rows : template_keyed_list_compare((*a->rows), (*b->rows)));
    if (!order) order = (!a->extents || !b->extents ? !!a->extents - !!b->extents : section_extent_list_compare((*a->extents), (*b->extents)));
    if (!order) order = (a->estimate > b->estimate) - (a->estimate < b->estimate);
    if (!order) order = (a->measured > b->measured) - (a->measured < b->measured);
    if (!order) order = (a->gap > b->gap) - (a->gap < b->gap);
    if (!order) order = (a->lead > b->lead) - (a->lead < b->lead);
    if (!order) order = (a->tail > b->tail) - (a->tail < b->tail);
    if (!order) order = (a->card > b->card) - (a->card < b->card);
    if (!order) order = size_range_compare(a->built, b->built);
    if (!order) order = size_list_compare(a->nodes, b->nodes);
    return order ? order : f64_x2_compare(&a->spacers, &b->spacers);
}
struct section_option section_option_clone(struct section_option x) {
    struct section_option copy = x;
    if (copy.some) copy.value = section_clone(&copy.value);
    return copy;
}
bool section_option_equal(struct section_option a, struct section_option b) {
    return a.some == b.some && (!a.some || section_equal(&a.value, &b.value));
}
int section_option_compare(struct section_option a, struct section_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return section_compare(&a.value, &b.value);
}
struct rendered_child rendered_child_clone(const struct rendered_child *x) {
    struct rendered_child copy = *x;
    copy.node = core_tree_node_plan_value_clone(&copy.node);
    copy.facts = row_facts_clone(&copy.facts);
    copy.section = section_option_clone(copy.section);
    return copy;
}
bool rendered_child_equal(const struct rendered_child *a, const struct rendered_child *b) {
    return core_tree_node_plan_value_equal(&a->node, &b->node) && row_facts_equal(&a->facts, &b->facts) && section_option_equal(a->section, b->section);
}
int rendered_child_compare(const struct rendered_child *a, const struct rendered_child *b) {
    int order = core_tree_node_plan_value_compare(&a->node, &b->node);
    if (!order) order = row_facts_compare(&a->facts, &b->facts);
    return order ? order : section_option_compare(a->section, b->section);
}
struct list_mount_key list_mount_key_clone(const struct list_mount_key *x) {
    return *x;
}
bool list_mount_key_equal(const struct list_mount_key *a, const struct list_mount_key *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LIST_MOUNT_KEY_ROW:
        return slice_equal(a->row, b->row);
    case LIST_MOUNT_KEY_SPACE:
        return a->space == b->space;
    default:
        return true;
    }
}
int list_mount_key_compare(const struct list_mount_key *a, const struct list_mount_key *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LIST_MOUNT_KEY_ROW: {
        return slice_compare(a->row, b->row);
    }
    case LIST_MOUNT_KEY_SPACE: {
        return (a->space > b->space) - (a->space < b->space);
    }
    default:
        return 0;
    }
}
struct core_plan_list_child_size_option_rendered_child_option_triple_list core_plan_list_child_size_option_rendered_child_option_triple_list_clone(struct core_plan_list_child_size_option_rendered_child_option_triple_list x) {
    struct core_plan_list_child_size_option_rendered_child_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = core_plan_list_child_size_option_rendered_child_option_triple_clone(item);
    return copy;
}
bool core_plan_list_child_size_option_rendered_child_option_triple_list_equal(struct core_plan_list_child_size_option_rendered_child_option_triple_list a, struct core_plan_list_child_size_option_rendered_child_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_plan_list_child_size_option_rendered_child_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_plan_list_child_size_option_rendered_child_option_triple_list_compare(struct core_plan_list_child_size_option_rendered_child_option_triple_list a, struct core_plan_list_child_size_option_rendered_child_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_plan_list_child_size_option_rendered_child_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct realized realized_clone(const struct realized *x) {
    struct realized copy = *x;
    copy.children = core_plan_list_child_size_option_rendered_child_option_triple_list_clone(copy.children);
    copy.live = instances_instances_plan_value_clone(&copy.live);
    return copy;
}
bool realized_equal(const struct realized *a, const struct realized *b) {
    return core_plan_list_child_size_option_rendered_child_option_triple_list_equal(a->children, b->children) && instances_instances_plan_value_equal(&a->live, &b->live) && a->bytes == b->bytes;
}
int realized_compare(const struct realized *a, const struct realized *b) {
    int order = core_plan_list_child_size_option_rendered_child_option_triple_list_compare(a->children, b->children);
    if (!order) order = instances_instances_plan_value_compare(&a->live, &b->live);
    return order ? order : (a->bytes > b->bytes) - (a->bytes < b->bytes);
}
struct prepared_list prepared_list_clone(const struct prepared_list *x) {
    struct prepared_list copy = *x;
    copy.next = list_list_clone(&copy.next);
    copy.index_turn = index_turn_option_clone(copy.index_turn);
    return copy;
}
bool prepared_list_equal(const struct prepared_list *a, const struct prepared_list *b) {
    return list_list_equal(&a->next, &b->next) && index_turn_option_equal(a->index_turn, b->index_turn) && u64_u64_pair_equal(a->work, b->work) && a->enclosing_changed == b->enclosing_changed;
}
int prepared_list_compare(const struct prepared_list *a, const struct prepared_list *b) {
    int order = list_list_compare(&a->next, &b->next);
    if (!order) order = index_turn_option_compare(a->index_turn, b->index_turn);
    if (!order) order = u64_u64_pair_compare(a->work, b->work);
    return order ? order : (a->enclosing_changed > b->enclosing_changed) - (a->enclosing_changed < b->enclosing_changed);
}
struct list_standing list_standing_clone(const struct list_standing *x) {
    return *x;
}
bool list_standing_equal(const struct list_standing *a, const struct list_standing *b) {
    return (a->first == b->first || (a->first && b->first && list_list_equal(a->first, b->first))) && (a->second == b->second || (a->second && b->second && size_index_equal(a->second, b->second))) && a->third == b->third;
}
int list_standing_compare(const struct list_standing *a, const struct list_standing *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : list_list_compare(a->first, b->first));
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : size_index_compare(a->second, b->second));
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct window_feedback window_feedback_clone(const struct window_feedback *x) {
    return *x;
}
bool window_feedback_equal(const struct window_feedback *a, const struct window_feedback *b) {
    return a->offset == b->offset && a->maximum == b->maximum && a->measured == b->measured && event_kind_option_equal(a->edge, b->edge);
}
int window_feedback_compare(const struct window_feedback *a, const struct window_feedback *b) {
    int order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = (a->maximum > b->maximum) - (a->maximum < b->maximum);
    if (!order) order = (a->measured > b->measured) - (a->measured < b->measured);
    return order ? order : event_kind_option_compare(a->edge, b->edge);
}
struct forest_registry forest_registry_clone(const struct forest_registry *x) {
    struct forest_registry copy = *x;
    copy.mounted = directory_directory_forest_window_shared_clone(&copy.mounted);
    copy.paths = ordered_ordered_slice_slot_id_clone(&copy.paths);
    return copy;
}
bool forest_registry_equal(const struct forest_registry *a, const struct forest_registry *b) {
    return directory_directory_forest_window_shared_equal(&a->mounted, &b->mounted) && ordered_ordered_slice_slot_id_equal(&a->paths, &b->paths);
}
int forest_registry_compare(const struct forest_registry *a, const struct forest_registry *b) {
    int order = directory_directory_forest_window_shared_compare(&a->mounted, &b->mounted);
    return order ? order : ordered_ordered_slice_slot_id_compare(&a->paths, &b->paths);
}
struct forest_registry forest_registry_default(void) {
    return (struct forest_registry){.mounted = directory_directory_forest_window_shared_default(), .paths = ordered_ordered_slice_slot_id_default()};
}
struct forest_registry_option forest_registry_option_clone(struct forest_registry_option x) {
    struct forest_registry_option copy = x;
    if (copy.some) copy.value = forest_registry_clone(&copy.value);
    return copy;
}
bool forest_registry_option_equal(struct forest_registry_option a, struct forest_registry_option b) {
    return a.some == b.some && (!a.some || forest_registry_equal(&a.value, &b.value));
}
int forest_registry_option_compare(struct forest_registry_option a, struct forest_registry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forest_registry_compare(&a.value, &b.value);
}
struct forest_subscriptions forest_subscriptions_clone(const struct forest_subscriptions *x) {
    struct forest_subscriptions copy = *x;
    copy.value = size_directory_directory_unit_map_clone(copy.value);
    return copy;
}
bool forest_subscriptions_equal(const struct forest_subscriptions *a, const struct forest_subscriptions *b) {
    return size_directory_directory_unit_map_equal(a->value, b->value);
}
int forest_subscriptions_compare(const struct forest_subscriptions *a, const struct forest_subscriptions *b) {
    return size_directory_directory_unit_map_compare(a->value, b->value);
}
struct slot_id_list_patch_pair_list slot_id_list_patch_pair_list_clone(struct slot_id_list_patch_pair_list x) {
    struct slot_id_list_patch_pair_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_list_patch_pair_clone(item);
    return copy;
}
bool slot_id_list_patch_pair_list_equal(struct slot_id_list_patch_pair_list a, struct slot_id_list_patch_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_list_patch_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_list_patch_pair_list_compare(struct slot_id_list_patch_pair_list a, struct slot_id_list_patch_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_list_patch_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct forest_budget forest_budget_clone(struct forest_budget x) {
    return x;
}
bool forest_budget_equal(struct forest_budget a, struct forest_budget b) {
    return a.outer == b.outer && a.windows == b.windows;
}
int forest_budget_compare(struct forest_budget a, struct forest_budget b) {
    int order = (a.outer > b.outer) - (a.outer < b.outer);
    return order ? order : (a.windows > b.windows) - (a.windows < b.windows);
}
struct forest_budget_option forest_budget_option_clone(struct forest_budget_option x) {
    return x;
}
bool forest_budget_option_equal(struct forest_budget_option a, struct forest_budget_option b) {
    return a.some == b.some && (!a.some || forest_budget_equal(a.value, b.value));
}
int forest_budget_option_compare(struct forest_budget_option a, struct forest_budget_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return forest_budget_compare(a.value, b.value);
}
struct tabs_fact_list tabs_fact_list_clone(struct tabs_fact_list x) {
    struct tabs_fact_list copy = COPY(x);
    return copy;
}
bool tabs_fact_list_equal(struct tabs_fact_list a, struct tabs_fact_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tabs_fact_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tabs_fact_list_compare(struct tabs_fact_list a, struct tabs_fact_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tabs_fact_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tabs_facts tabs_facts_clone(const struct tabs_facts *x) {
    struct tabs_facts copy = *x;
    copy.nodes = tabs_fact_list_clone(copy.nodes);
    copy.tops = u32_list_clone(copy.tops);
    copy.waiting = slice_list_clone(copy.waiting);
    return copy;
}
bool tabs_facts_equal(const struct tabs_facts *a, const struct tabs_facts *b) {
    return tabs_fact_list_equal(a->nodes, b->nodes) && u32_list_equal(a->tops, b->tops) && slice_list_equal(a->waiting, b->waiting);
}
int tabs_facts_compare(const struct tabs_facts *a, const struct tabs_facts *b) {
    int order = tabs_fact_list_compare(a->nodes, b->nodes);
    if (!order) order = u32_list_compare(a->tops, b->tops);
    return order ? order : slice_list_compare(a->waiting, b->waiting);
}
struct tabs_facts_option tabs_facts_option_clone(struct tabs_facts_option x) {
    struct tabs_facts_option copy = x;
    if (copy.some) copy.value = tabs_facts_clone(&copy.value);
    return copy;
}
bool tabs_facts_option_equal(struct tabs_facts_option a, struct tabs_facts_option b) {
    return a.some == b.some && (!a.some || tabs_facts_equal(&a.value, &b.value));
}
int tabs_facts_option_compare(struct tabs_facts_option a, struct tabs_facts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tabs_facts_compare(&a.value, &b.value);
}
struct forest_changes forest_changes_clone(const struct forest_changes *x) {
    struct forest_changes copy = *x;
    copy.registry = forest_registry_option_clone(copy.registry);
    copy.reads = forest_subscriptions_clone(&copy.reads);
    copy.edited = slot_id_list_patch_pair_list_clone(copy.edited);
    copy.sites = slot_id_sole_site_pair_list_clone(copy.sites);
    copy.panels = tabs_facts_option_clone(copy.panels);
    copy.selection_cells = size_set_option_clone(copy.selection_cells);
    return copy;
}
bool forest_changes_equal(const struct forest_changes *a, const struct forest_changes *b) {
    return forest_registry_option_equal(a->registry, b->registry) && forest_subscriptions_equal(&a->reads, &b->reads) && slot_id_list_patch_pair_list_equal(a->edited, b->edited) && slot_id_sole_site_pair_list_equal(a->sites, b->sites) && forest_budget_option_equal(a->budget, b->budget) && tabs_facts_option_equal(a->panels, b->panels) && size_set_option_equal(a->selection_cells, b->selection_cells);
}
int forest_changes_compare(const struct forest_changes *a, const struct forest_changes *b) {
    int order = forest_registry_option_compare(a->registry, b->registry);
    if (!order) order = forest_subscriptions_compare(&a->reads, &b->reads);
    if (!order) order = slot_id_list_patch_pair_list_compare(a->edited, b->edited);
    if (!order) order = slot_id_sole_site_pair_list_compare(a->sites, b->sites);
    if (!order) order = forest_budget_option_compare(a->budget, b->budget);
    if (!order) order = tabs_facts_option_compare(a->panels, b->panels);
    return order ? order : size_set_option_compare(a->selection_cells, b->selection_cells);
}
struct feedback_change feedback_change_clone(const struct feedback_change *x) {
    struct feedback_change copy = *x;
    switch (copy.kind) {
    case FEEDBACK_CHANGE_WINDOWS:
        copy.windows.first = forest_changes_clone(&copy.windows.first);
        copy.windows.second = region_change_option_clone(copy.windows.second);
        break;
    case FEEDBACK_CHANGE_WINDOW:
        copy.window = list_patch_clone(&copy.window);
        break;
    default:
        break;
    }
    return copy;
}
bool feedback_change_equal(const struct feedback_change *a, const struct feedback_change *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FEEDBACK_CHANGE_WINDOWS:
        return forest_changes_equal(&a->windows.first, &b->windows.first) && region_change_option_equal(a->windows.second, b->windows.second);
    case FEEDBACK_CHANGE_WINDOW:
        return list_patch_equal(&a->window, &b->window);
    default:
        return true;
    }
}
int feedback_change_compare(const struct feedback_change *a, const struct feedback_change *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FEEDBACK_CHANGE_WINDOWS: {
        int order = forest_changes_compare(&a->windows.first, &b->windows.first);
        return order ? order : region_change_option_compare(a->windows.second, b->windows.second);
    }
    case FEEDBACK_CHANGE_WINDOW: {
        return list_patch_compare(&a->window, &b->window);
    }
    default:
        return 0;
    }
}
struct window_link window_link_clone(struct window_link x) {
    return x;
}
bool window_link_equal(struct window_link a, struct window_link b) {
    return a.value == b.value;
}
int window_link_compare(struct window_link a, struct window_link b) {
    return 0;
}
struct window_link_option window_link_option_clone(struct window_link_option x) {
    return x;
}
bool window_link_option_equal(struct window_link_option a, struct window_link_option b) {
    return a.some == b.some && (!a.some || window_link_equal(a.value, b.value));
}
int window_link_option_compare(struct window_link_option a, struct window_link_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return window_link_compare(a.value, b.value);
}
struct windows windows_clone(const struct windows *x) {
    struct windows copy = *x;
    copy.regions = u32_set_clone(copy.regions);
    copy.registry = forest_registry_clone(&copy.registry);
    copy.readers = directory_directory_unit_list_clone(copy.readers);
    copy.panels = tabs_facts_option_clone(copy.panels);
    copy.selection_cells = size_set_clone(copy.selection_cells);
    return copy;
}
bool windows_equal(const struct windows *a, const struct windows *b) {
    return u32_set_equal(a->regions, b->regions) && forest_registry_equal(&a->registry, &b->registry) && directory_directory_unit_list_equal(a->readers, b->readers) && forest_budget_equal(a->budget, b->budget) && tabs_facts_option_equal(a->panels, b->panels) && window_link_option_equal(a->select, b->select) && size_set_equal(a->selection_cells, b->selection_cells);
}
int windows_compare(const struct windows *a, const struct windows *b) {
    int order = u32_set_compare(a->regions, b->regions);
    if (!order) order = forest_registry_compare(&a->registry, &b->registry);
    if (!order) order = directory_directory_unit_list_compare(a->readers, b->readers);
    if (!order) order = forest_budget_compare(a->budget, b->budget);
    if (!order) order = tabs_facts_option_compare(a->panels, b->panels);
    if (!order) order = window_link_option_compare(a->select, b->select);
    return order ? order : size_set_compare(a->selection_cells, b->selection_cells);
}
struct windows windows_default(void) {
    return (struct windows){.registry = forest_registry_default()};
}
struct forest_payload forest_payload_clone(const struct forest_payload *x) {
    struct forest_payload copy = *x;
    copy.windows = windows_clone(&copy.windows);
    return copy;
}
bool forest_payload_equal(const struct forest_payload *a, const struct forest_payload *b) {
    return any_equal(a->program, b->program) && windows_equal(&a->windows, &b->windows);
}
int forest_payload_compare(const struct forest_payload *a, const struct forest_payload *b) {
    int order = any_compare(a->program, b->program);
    return order ? order : windows_compare(&a->windows, &b->windows);
}
struct rows_program rows_program_clone(const struct rows_program *x) {
    struct rows_program copy = *x;
    copy.member_questions = book_mut_size_core_data_question_map_pair_option_clone(copy.member_questions);
    copy.enclosing = enclosing_list_clone(copy.enclosing);
    return copy;
}
bool rows_program_equal(const struct rows_program *a, const struct rows_program *b) {
    return kept_links_equal(&a->links, &b->links) && any_equal(a->program, b->program) && (a->bodies == b->bodies || (a->bodies && b->bodies && mounted_bodies_equal(a->bodies, b->bodies))) && book_mut_size_core_data_question_map_pair_option_equal(a->member_questions, b->member_questions) && a->page_append == b->page_append && a->positions == b->positions && a->publish == b->publish && a->literals == b->literals && a->hook == b->hook && enclosing_list_equal(a->enclosing, b->enclosing);
}
int rows_program_compare(const struct rows_program *a, const struct rows_program *b) {
    int order = kept_links_compare(&a->links, &b->links);
    if (!order) order = any_compare(a->program, b->program);
    if (!order) order = (!a->bodies || !b->bodies ? !!a->bodies - !!b->bodies : mounted_bodies_compare(a->bodies, b->bodies));
    if (!order) order = book_mut_size_core_data_question_map_pair_option_compare(a->member_questions, b->member_questions);
    if (!order) order = 0;
    if (!order) order = (a->positions > b->positions) - (a->positions < b->positions);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : enclosing_list_compare(a->enclosing, b->enclosing);
}
struct slice_forest_pending_map slice_forest_pending_map_clone(struct slice_forest_pending_map x) {
    struct slice_forest_pending_map copy = COPY(x);
    EACH (item, copy) {
        item->value = forest_pending_clone(&item->value);
    }
    return copy;
}
bool slice_forest_pending_map_equal(struct slice_forest_pending_map a, struct slice_forest_pending_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && forest_pending_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_forest_pending_map_compare(struct slice_forest_pending_map a, struct slice_forest_pending_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = forest_pending_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_forest_pending_map slot_id_forest_pending_map_clone(struct slot_id_forest_pending_map x) {
    struct slot_id_forest_pending_map copy = COPY(x);
    EACH (item, copy) {
        item->value = forest_pending_clone(&item->value);
    }
    return copy;
}
bool slot_id_forest_pending_map_equal(struct slot_id_forest_pending_map a, struct slot_id_forest_pending_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && forest_pending_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_forest_pending_map_compare(struct slot_id_forest_pending_map a, struct slot_id_forest_pending_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = forest_pending_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct forest_landing forest_landing_clone(const struct forest_landing *x) {
    struct forest_landing copy = *x;
    copy.found = slice_forest_pending_map_clone(copy.found);
    copy.placed = slot_id_slice_map_clone(copy.placed);
    copy.retained = slot_id_set_clone(copy.retained);
    copy.replaced = slot_id_list_clone(copy.replaced);
    copy.scheduled = slot_id_forest_pending_map_clone(copy.scheduled);
    copy.released = slot_id_set_clone(copy.released);
    copy.retiring = slot_id_set_clone(copy.retiring);
    copy.panels = tabs_facts_option_clone(copy.panels);
    return copy;
}
bool forest_landing_equal(const struct forest_landing *a, const struct forest_landing *b) {
    return slice_forest_pending_map_equal(a->found, b->found) && slot_id_slice_map_equal(a->placed, b->placed) && slot_id_set_equal(a->retained, b->retained) && slot_id_list_equal(a->replaced, b->replaced) && slot_id_forest_pending_map_equal(a->scheduled, b->scheduled) && forest_budget_equal(a->budget, b->budget) && slot_id_set_equal(a->released, b->released) && slot_id_set_equal(a->retiring, b->retiring) && a->whole == b->whole && tabs_facts_option_equal(a->panels, b->panels);
}
int forest_landing_compare(const struct forest_landing *a, const struct forest_landing *b) {
    int order = slice_forest_pending_map_compare(a->found, b->found);
    if (!order) order = slot_id_slice_map_compare(a->placed, b->placed);
    if (!order) order = slot_id_set_compare(a->retained, b->retained);
    if (!order) order = slot_id_list_compare(a->replaced, b->replaced);
    if (!order) order = slot_id_forest_pending_map_compare(a->scheduled, b->scheduled);
    if (!order) order = forest_budget_compare(a->budget, b->budget);
    if (!order) order = slot_id_set_compare(a->released, b->released);
    if (!order) order = slot_id_set_compare(a->retiring, b->retiring);
    if (!order) order = (a->whole > b->whole) - (a->whole < b->whole);
    return order ? order : tabs_facts_option_compare(a->panels, b->panels);
}
struct slice_forest_pending_map_option slice_forest_pending_map_option_clone(struct slice_forest_pending_map_option x) {
    struct slice_forest_pending_map_option copy = x;
    if (copy.some) copy.value = slice_forest_pending_map_clone(copy.value);
    return copy;
}
bool slice_forest_pending_map_option_equal(struct slice_forest_pending_map_option a, struct slice_forest_pending_map_option b) {
    return a.some == b.some && (!a.some || slice_forest_pending_map_equal(a.value, b.value));
}
int slice_forest_pending_map_option_compare(struct slice_forest_pending_map_option a, struct slice_forest_pending_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_forest_pending_map_compare(a.value, b.value);
}
struct forest_sites forest_sites_clone(const struct forest_sites *x) {
    struct forest_sites copy = *x;
    copy.program = rows_program_clone(&copy.program);
    copy.changed = size_set_clone(copy.changed);
    copy.writes = slice_u32_plan_value_map_map_clone(copy.writes);
    copy.landing = forest_landing_clone(&copy.landing);
    copy.wanted = slot_id_set_clone(copy.wanted);
    copy.earlier = u32_list_slot_id_pair_list_option_clone(copy.earlier);
    copy.preserved = slice_forest_pending_map_option_clone(copy.preserved);
#if CORE_PLAN_LIST_SELECTION
    copy.selection_sites = sole_site_list_option_clone(copy.selection_sites);
#endif
    return copy;
}
bool forest_sites_equal(const struct forest_sites *a, const struct forest_sites *b) {
    return (a->windows == b->windows || (a->windows && b->windows && windows_equal(a->windows, b->windows)))
        && rows_program_equal(&a->program, &b->program)
        && size_set_equal(a->changed, b->changed)
        && slice_u32_plan_value_map_map_equal(a->writes, b->writes)
        && any_equal(a->kept, b->kept)
        && forest_landing_equal(&a->landing, &b->landing)
        && slot_id_set_equal(a->wanted, b->wanted)
        && u32_list_slot_id_pair_list_option_equal(a->earlier, b->earlier)
        && slice_forest_pending_map_option_equal(a->preserved, b->preserved)
#if CORE_PLAN_LIST_SELECTION
        && sole_site_list_option_equal(a->selection_sites, b->selection_sites)
#endif
        ;
}
int forest_sites_compare(const struct forest_sites *a, const struct forest_sites *b) {
    int order = 0;
    if (!order) order = (!a->windows || !b->windows ? !!a->windows - !!b->windows : windows_compare(a->windows, b->windows));
    if (!order) order = rows_program_compare(&a->program, &b->program);
    if (!order) order = size_set_compare(a->changed, b->changed);
    if (!order) order = slice_u32_plan_value_map_map_compare(a->writes, b->writes);
    if (!order) order = any_compare(a->kept, b->kept);
    if (!order) order = forest_landing_compare(&a->landing, &b->landing);
    if (!order) order = slot_id_set_compare(a->wanted, b->wanted);
    if (!order) order = u32_list_slot_id_pair_list_option_compare(a->earlier, b->earlier);
    if (!order) order = slice_forest_pending_map_option_compare(a->preserved, b->preserved);
#if CORE_PLAN_LIST_SELECTION
    if (!order) order = sole_site_list_option_compare(a->selection_sites, b->selection_sites);
#endif
    return order;
}
struct forest_window forest_window_clone(const struct forest_window *x) {
    struct forest_window copy = *x;
    copy.list = list_list_clone(&copy.list);
    copy.live = instances_instances_plan_value_clone(&copy.live);
    return copy;
}
bool forest_window_equal(const struct forest_window *a, const struct forest_window *b) {
    return list_list_equal(&a->list, &b->list) && instances_instances_plan_value_equal(&a->live, &b->live);
}
int forest_window_compare(const struct forest_window *a, const struct forest_window *b) {
    int order = list_list_compare(&a->list, &b->list);
    return order ? order : instances_instances_plan_value_compare(&a->live, &b->live);
}
struct forest_pending forest_pending_clone(const struct forest_pending *x) {
    struct forest_pending copy = *x;
    switch (copy.kind) {
    case FOREST_PENDING_NEW:
        copy.new.first = forest_window_clone(&copy.new.first);
        copy.new.second = core_tree_node_plan_value_list_clone(copy.new.second);
        break;
    case FOREST_PENDING_EDIT:
        copy.edit.first = prepared_list_clone(&copy.edit.first);
        copy.edit.second = realized_clone(&copy.edit.second);
        break;
    case FOREST_PENDING_KEPT:
        copy.kept.second = sole_site_option_clone(copy.kept.second);
        break;
    default:
        break;
    }
    return copy;
}
bool forest_pending_equal(const struct forest_pending *a, const struct forest_pending *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FOREST_PENDING_NEW:
        return forest_window_equal(&a->new.first, &b->new.first) && core_tree_node_plan_value_list_equal(a->new.second, b->new.second);
    case FOREST_PENDING_EDIT:
        return prepared_list_equal(&a->edit.first, &b->edit.first) && realized_equal(&a->edit.second, &b->edit.second);
    case FOREST_PENDING_KEPT:
        return a->kept.first == b->kept.first && sole_site_option_equal(a->kept.second, b->kept.second);
    default:
        return true;
    }
}
int forest_pending_compare(const struct forest_pending *a, const struct forest_pending *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOREST_PENDING_NEW: {
        int order = forest_window_compare(&a->new.first, &b->new.first);
        return order ? order : core_tree_node_plan_value_list_compare(a->new.second, b->new.second);
    }
    case FOREST_PENDING_EDIT: {
        int order = prepared_list_compare(&a->edit.first, &b->edit.first);
        return order ? order : realized_compare(&a->edit.second, &b->edit.second);
    }
    case FOREST_PENDING_KEPT: {
        int order = (a->kept.first > b->kept.first) - (a->kept.first < b->kept.first);
        return order ? order : sole_site_option_compare(a->kept.second, b->kept.second);
    }
    default:
        return 0;
    }
}
struct ready ready_clone(const struct ready *x) {
    struct ready copy = *x;
    copy.pending = slot_id_forest_pending_map_clone(copy.pending);
    copy.retired = slot_id_set_clone(copy.retired);
    copy.openings = slice_u32_plan_value_map_map_clone(copy.openings);
    copy.selection_cells = size_set_option_clone(copy.selection_cells);
    return copy;
}
bool ready_equal(const struct ready *a, const struct ready *b) {
    return forest_budget_equal(a->budget, b->budget) && slot_id_forest_pending_map_equal(a->pending, b->pending) && slot_id_set_equal(a->retired, b->retired) && slice_u32_plan_value_map_map_equal(a->openings, b->openings) && size_set_option_equal(a->selection_cells, b->selection_cells);
}
int ready_compare(const struct ready *a, const struct ready *b) {
    int order = forest_budget_compare(a->budget, b->budget);
    if (!order) order = slot_id_forest_pending_map_compare(a->pending, b->pending);
    if (!order) order = slot_id_set_compare(a->retired, b->retired);
    if (!order) order = slice_u32_plan_value_map_map_compare(a->openings, b->openings);
    return order ? order : size_set_option_compare(a->selection_cells, b->selection_cells);
}
struct generations_mounts generations_mounts_clone(const struct generations_mounts *x) {
    struct generations_mounts copy = *x;
    copy.retired = u32_list_clone(copy.retired);
    copy.live = slot_id_u32_map_clone(copy.live);
    return copy;
}
bool generations_mounts_equal(const struct generations_mounts *a, const struct generations_mounts *b) {
    return u32_list_equal(a->retired, b->retired) && slot_id_u32_map_equal(a->live, b->live);
}
int generations_mounts_compare(const struct generations_mounts *a, const struct generations_mounts *b) {
    int order = u32_list_compare(a->retired, b->retired);
    return order ? order : slot_id_u32_map_compare(a->live, b->live);
}
struct generations_walk generations_walk_clone(const struct generations_walk *x) {
    struct generations_walk copy = *x;
    copy.pending = slot_id_list_clone(copy.pending);
    return copy;
}
bool generations_walk_equal(const struct generations_walk *a, const struct generations_walk *b) {
    return slot_id_list_equal(a->pending, b->pending);
}
int generations_walk_compare(const struct generations_walk *a, const struct generations_walk *b) {
    return slot_id_list_compare(a->pending, b->pending);
}
struct placement_restored placement_restored_clone(const struct placement_restored *x) {
    return *x;
}
bool placement_restored_equal(const struct placement_restored *a, const struct placement_restored *b) {
    return a->offset == b->offset && a->shift == b->shift && a->displacement == b->displacement;
}
int placement_restored_compare(const struct placement_restored *a, const struct placement_restored *b) {
    int order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = (a->shift > b->shift) - (a->shift < b->shift);
    return order ? order : (a->displacement > b->displacement) - (a->displacement < b->displacement);
}
struct section_band section_band_clone(struct section_band x) {
    return x;
}
bool section_band_equal(struct section_band a, struct section_band b) {
    return a.from == b.from && a.to == b.to && a.bottom == b.bottom;
}
int section_band_compare(struct section_band a, struct section_band b) {
    int order = (a.from > b.from) - (a.from < b.from);
    if (!order) order = (a.to > b.to) - (a.to < b.to);
    return order ? order : (a.bottom > b.bottom) - (a.bottom < b.bottom);
}
struct section_slice section_slice_clone(const struct section_slice *x) {
    struct section_slice copy = *x;
    copy.built = section_option_clone(copy.built);
    return copy;
}
bool section_slice_equal(const struct section_slice *a, const struct section_slice *b) {
    return (a->program == b->program || (a->program && b->program && rows_program_equal(a->program, b->program))) && (a->previous == b->previous || (a->previous && b->previous && instances_instances_plan_value_equal(a->previous, b->previous))) && (a->item == b->item || (a->item && b->item && plan_value_equal(a->item, b->item))) && (a->known == b->known || (a->known && b->known && section_equal(a->known, b->known))) && a->estimate == b->estimate && section_band_equal(a->band, b->band) && a->keys_only == b->keys_only && section_option_equal(a->built, b->built);
}
int section_slice_compare(const struct section_slice *a, const struct section_slice *b) {
    int order = (!a->program || !b->program ? !!a->program - !!b->program : rows_program_compare(a->program, b->program));
    if (!order) order = (!a->previous || !b->previous ? !!a->previous - !!b->previous : instances_instances_plan_value_compare(a->previous, b->previous));
    if (!order) order = (!a->item || !b->item ? !!a->item - !!b->item : plan_value_compare(a->item, b->item));
    if (!order) order = (!a->known || !b->known ? !!a->known - !!b->known : section_compare(a->known, b->known));
    if (!order) order = (a->estimate > b->estimate) - (a->estimate < b->estimate);
    if (!order) order = section_band_compare(a->band, b->band);
    if (!order) order = (a->keys_only > b->keys_only) - (a->keys_only < b->keys_only);
    return order ? order : section_option_compare(a->built, b->built);
}
struct section_slice_option section_slice_option_clone(struct section_slice_option x) {
    struct section_slice_option copy = x;
    if (copy.some) copy.value = section_slice_clone(&copy.value);
    return copy;
}
bool section_slice_option_equal(struct section_slice_option a, struct section_slice_option b) {
    return a.some == b.some && (!a.some || section_slice_equal(&a.value, &b.value));
}
int section_slice_option_compare(struct section_slice_option a, struct section_slice_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return section_slice_compare(&a.value, &b.value);
}
struct window_reads window_reads_clone(const struct window_reads *x) {
    struct window_reads copy = *x;
    copy.facts = SHARE(copy.facts);
    copy.style = row_style_option_clone(copy.style);
    copy.section = section_slice_option_clone(copy.section);
    return copy;
}
bool window_reads_equal(const struct window_reads *a, const struct window_reads *b) {
    return (a->row_enclosing == b->row_enclosing || (a->row_enclosing && b->row_enclosing && (*a->row_enclosing) == (*b->row_enclosing))) && (a->facts == b->facts || (a->facts && b->facts && tabs_facts_equal(a->facts, b->facts))) && a->left == b->left && a->region == b->region && row_style_option_equal(a->style, b->style) && section_slice_option_equal(a->section, b->section);
}
int window_reads_compare(const struct window_reads *a, const struct window_reads *b) {
    int order = (!a->row_enclosing || !b->row_enclosing ? !!a->row_enclosing - !!b->row_enclosing : ((*a->row_enclosing) > (*b->row_enclosing)) - ((*a->row_enclosing) < (*b->row_enclosing)));
    if (!order) order = (!a->facts || !b->facts ? !!a->facts - !!b->facts : tabs_facts_compare(a->facts, b->facts));
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = row_style_option_compare(a->style, b->style);
    return order ? order : section_slice_option_compare(a->section, b->section);
}
struct section_extent section_extent_clone(struct section_extent x) {
    return x;
}
bool section_extent_equal(struct section_extent a, struct section_extent b) {
    return f64_option_equal(a.size, b.size) && a.fresh == b.fresh && a.seen == b.seen;
}
int section_extent_compare(struct section_extent a, struct section_extent b) {
    int order = f64_option_compare(a.size, b.size);
    if (!order) order = (a.fresh > b.fresh) - (a.fresh < b.fresh);
    return order ? order : (a.seen > b.seen) - (a.seen < b.seen);
}
struct section_standing section_standing_clone(const struct section_standing *x) {
    struct section_standing copy = *x;
    copy.value = template_keyed_list_clone(copy.value);
    return copy;
}
bool section_standing_equal(const struct section_standing *a, const struct section_standing *b) {
    return template_keyed_list_equal(a->value, b->value);
}
int section_standing_compare(const struct section_standing *a, const struct section_standing *b) {
    return template_keyed_list_compare(a->value, b->value);
}
struct selection_binding selection_binding_clone(const struct selection_binding *x) {
    return *x;
}
bool selection_binding_equal(const struct selection_binding *a, const struct selection_binding *b) {
    return a->action == b->action && a->keys == b->keys && a->anchor == b->anchor && a->single == b->single;
}
int selection_binding_compare(const struct selection_binding *a, const struct selection_binding *b) {
    int order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = (a->keys > b->keys) - (a->keys < b->keys);
    if (!order) order = (a->anchor > b->anchor) - (a->anchor < b->anchor);
    return order ? order : (a->single > b->single) - (a->single < b->single);
}
struct list_selection list_selection_clone(const struct list_selection *x) {
    struct list_selection copy = *x;
    copy.value = plan_value_clone(&copy.value);
    copy.anchor = plan_value_clone(&copy.anchor);
    return copy;
}
bool list_selection_equal(const struct list_selection *a, const struct list_selection *b) {
    return (a->list == b->list || (a->list && b->list && list_list_equal(a->list, b->list))) && selection_binding_equal(&a->binding, &b->binding) && plan_value_equal(&a->value, &b->value) && plan_value_equal(&a->anchor, &b->anchor) && a->maximum == b->maximum;
}
int list_selection_compare(const struct list_selection *a, const struct list_selection *b) {
    int order = (!a->list || !b->list ? !!a->list - !!b->list : list_list_compare(a->list, b->list));
    if (!order) order = selection_binding_compare(&a->binding, &b->binding);
    if (!order) order = plan_value_compare(&a->value, &b->value);
    if (!order) order = plan_value_compare(&a->anchor, &b->anchor);
    return order ? order : (a->maximum > b->maximum) - (a->maximum < b->maximum);
}
struct row_selection row_selection_clone(const struct row_selection *x) {
    struct row_selection copy = *x;
    copy.list = list_selection_clone(&copy.list);
    return copy;
}
bool row_selection_equal(const struct row_selection *a, const struct row_selection *b) {
    return list_selection_equal(&a->list, &b->list) && a->row == b->row;
}
int row_selection_compare(const struct row_selection *a, const struct row_selection *b) {
    int order = list_selection_compare(&a->list, &b->list);
    return order ? order : (a->row > b->row) - (a->row < b->row);
}
struct selection_step selection_step_clone(struct selection_step x) {
    return x;
}
bool selection_step_equal(struct selection_step a, struct selection_step b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SELECTION_STEP_ONLY:
        return a.only == b.only;
    case SELECTION_STEP_TOGGLE:
        return a.toggle == b.toggle;
    case SELECTION_STEP_RANGE:
        return a.range == b.range;
    case SELECTION_STEP_KEY:
        return a.key == b.key;
    default:
        return true;
    }
}
int selection_step_compare(struct selection_step a, struct selection_step b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SELECTION_STEP_ONLY: {
        return (a.only > b.only) - (a.only < b.only);
    }
    case SELECTION_STEP_TOGGLE: {
        return (a.toggle > b.toggle) - (a.toggle < b.toggle);
    }
    case SELECTION_STEP_RANGE: {
        return (a.range > b.range) - (a.range < b.range);
    }
    case SELECTION_STEP_KEY: {
        return (a.key > b.key) - (a.key < b.key);
    }
    default:
        return 0;
    }
}
struct visible_shown visible_shown_clone(const struct visible_shown *x) {
    struct visible_shown copy = *x;
    copy.keys = plan_value_list_clone(copy.keys);
    return copy;
}
bool visible_shown_equal(const struct visible_shown *a, const struct visible_shown *b) {
    return plan_value_list_equal(a->keys, b->keys) && f64_f64_pair_option_equal(a->quiet, b->quiet);
}
int visible_shown_compare(const struct visible_shown *a, const struct visible_shown *b) {
    int order = plan_value_list_compare(a->keys, b->keys);
    return order ? order : f64_f64_pair_option_compare(a->quiet, b->quiet);
}
struct device device_clone(const struct device *x) {
    return *x;
}
bool device_equal(const struct device *a, const struct device *b) {
    return str_id_equal(a->system, b->system) && slice_equal(a->regional, b->regional) && str_id_option_equal(a->chosen, b->chosen);
}
int device_compare(const struct device *a, const struct device *b) {
    int order = str_id_compare(a->system, b->system);
    if (!order) order = slice_compare(a->regional, b->regional);
    return order ? order : str_id_option_compare(a->chosen, b->chosen);
}
struct closed_dialog_list closed_dialog_list_clone(struct closed_dialog_list x) {
    struct closed_dialog_list copy = COPY(x);
    return copy;
}
bool closed_dialog_list_equal(struct closed_dialog_list a, struct closed_dialog_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(closed_dialog_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int closed_dialog_list_compare(struct closed_dialog_list a, struct closed_dialog_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = closed_dialog_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lists lists_clone(const struct lists *x) {
    struct lists copy = *x;
    copy.open = slice_list_clone(copy.open);
#if !EXACT_CORE_PRODUCT
    copy.closed = closed_dialog_list_clone(copy.closed);
#endif
    return copy;
}
bool lists_equal(const struct lists *a, const struct lists *b) {
    return slice_list_equal(a->open, b->open)
#if !EXACT_CORE_PRODUCT
        && closed_dialog_list_equal(a->closed, b->closed)
#endif
        ;
}
int lists_compare(const struct lists *a, const struct lists *b) {
    int order = 0;
    if (!order) order = slice_list_compare(a->open, b->open);
#if !EXACT_CORE_PRODUCT
    if (!order) order = closed_dialog_list_compare(a->closed, b->closed);
#endif
    return order;
}
struct closed_dialog closed_dialog_clone(const struct closed_dialog *x) {
    return *x;
}
bool closed_dialog_equal(const struct closed_dialog *a, const struct closed_dialog *b) {
    return slice_equal(a->id, b->id) && a->reopened == b->reopened;
}
int closed_dialog_compare(const struct closed_dialog *a, const struct closed_dialog *b) {
    int order = slice_compare(a->id, b->id);
    return order ? order : (a->reopened > b->reopened) - (a->reopened < b->reopened);
}
struct results_receiver results_receiver_clone(const struct results_receiver *x) {
    return *x;
}
bool results_receiver_equal(const struct results_receiver *a, const struct results_receiver *b) {
    return slice_equal(a->address, b->address) && a->action == b->action;
}
int results_receiver_compare(const struct results_receiver *a, const struct results_receiver *b) {
    int order = slice_compare(a->address, b->address);
    return order ? order : (a->action > b->action) - (a->action < b->action);
}
struct reveal reveal_clone(const struct reveal *x) {
    struct reveal copy = *x;
    copy.held = plan_value_list_clone(copy.held);
    copy.around = slice_list_clone(copy.around);
    return copy;
}
bool reveal_equal(const struct reveal *a, const struct reveal *b) {
    return a->ticket == b->ticket && slice_equal(a->command, b->command) && plan_value_list_equal(a->held, b->held) && slice_list_equal(a->around, b->around) && slot_id_slice_pair_option_equal(a->row, b->row);
}
int reveal_compare(const struct reveal *a, const struct reveal *b) {
    int order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    if (!order) order = slice_compare(a->command, b->command);
    if (!order) order = plan_value_list_compare(a->held, b->held);
    if (!order) order = slice_list_compare(a->around, b->around);
    return order ? order : slot_id_slice_pair_option_compare(a->row, b->row);
}
struct root_font_size root_font_size_clone(struct root_font_size x) {
    return x;
}
bool root_font_size_equal(struct root_font_size a, struct root_font_size b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ROOT_FONT_SIZE_FIXED:
        return body_font_equal(a.fixed, b.fixed);
    case ROOT_FONT_SIZE_SHARE:
        return a.share == b.share;
    default:
        return true;
    }
}
int root_font_size_compare(struct root_font_size a, struct root_font_size b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ROOT_FONT_SIZE_FIXED: {
        return body_font_compare(a.fixed, b.fixed);
    }
    case ROOT_FONT_SIZE_SHARE: {
        return (a.share > b.share) - (a.share < b.share);
    }
    default:
        return 0;
    }
}
struct root_font root_font_clone(const struct root_font *x) {
    struct root_font copy = *x;
    copy.roots = slot_id_list_clone(copy.roots);
    return copy;
}
bool root_font_equal(const struct root_font *a, const struct root_font *b) {
    return body_font_equal(a->host, b->host) && root_font_size_equal(a->size, b->size) && slot_id_list_equal(a->roots, b->roots) && a->forward == b->forward;
}
int root_font_compare(const struct root_font *a, const struct root_font *b) {
    int order = body_font_compare(a->host, b->host);
    if (!order) order = root_font_size_compare(a->size, b->size);
    if (!order) order = slot_id_list_compare(a->roots, b->roots);
    return order ? order : (a->forward > b->forward) - (a->forward < b->forward);
}
struct rows_kept_list rows_kept_list_clone(struct rows_kept_list x) {
    struct rows_kept_list copy = COPY(x);
    EACH (item, copy) *item = rows_kept_clone(item);
    return copy;
}
bool rows_kept_list_equal(struct rows_kept_list a, struct rows_kept_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(rows_kept_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int rows_kept_list_compare(struct rows_kept_list a, struct rows_kept_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = rows_kept_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct readers_readers readers_readers_clone(const struct readers_readers *x) {
    struct readers_readers copy = *x;
    copy.value = ordered_ordered_size_ordered_ordered_slice_unit_clone(&copy.value);
    return copy;
}
bool readers_readers_equal(const struct readers_readers *a, const struct readers_readers *b) {
    return ordered_ordered_size_ordered_ordered_slice_unit_equal(&a->value, &b->value);
}
int readers_readers_compare(const struct readers_readers *a, const struct readers_readers *b) {
    return ordered_ordered_size_ordered_ordered_slice_unit_compare(&a->value, &b->value);
}
struct readers_readers readers_readers_default(void) {
    return (struct readers_readers){.value = ordered_ordered_size_ordered_ordered_slice_unit_default()};
}
struct core_plan_rows_rows core_plan_rows_rows_clone(const struct core_plan_rows_rows *x) {
    struct core_plan_rows_rows copy = *x;
#if EXACT_POSITIONS
    copy.column = copy.column ? BOX(column_clone(copy.column)) : nullptr;
#endif
    copy.projection = copy.projection ? BOX(leaves_projection_clone(copy.projection)) : nullptr;
    copy.context = instances_context_plan_value_clone(&copy.context);
    copy.kept = rows_kept_list_clone(copy.kept);
    copy.at = ordered_ordered_slice_size_clone(&copy.at);
    copy.readers = readers_readers_clone(&copy.readers);
    copy.inner = readers_readers_clone(&copy.inner);
    copy.subject = size_set_clone(copy.subject);
    return copy;
}
bool core_plan_rows_rows_equal(const struct core_plan_rows_rows *a, const struct core_plan_rows_rows *b) {
    return true
#if EXACT_POSITIONS
        && (a->column == b->column || (a->column && b->column && column_equal(a->column, b->column)))
#endif
        && (a->projection == b->projection || (a->projection && b->projection && leaves_projection_equal(a->projection, b->projection)))
        && a->region == b->region
        && a->before == b->before
        && a->depth == b->depth
        && slice_equal(a->path, b->path)
        && instances_context_plan_value_equal(&a->context, &b->context)
        && size_option_equal(a->width, b->width)
        && rows_kept_list_equal(a->kept, b->kept)
        && ordered_ordered_slice_size_equal(&a->at, &b->at)
        && readers_readers_equal(&a->readers, &b->readers)
        && readers_readers_equal(&a->inner, &b->inner)
        && size_set_equal(a->subject, b->subject)
        && a->bytes == b->bytes
        && a->positions == b->positions
        && a->duplicates == b->duplicates
        && a->limit == b->limit;
}
int core_plan_rows_rows_compare(const struct core_plan_rows_rows *a, const struct core_plan_rows_rows *b) {
    int order = 0;
#if EXACT_POSITIONS
    if (!order) order = (!a->column || !b->column ? !!a->column - !!b->column : column_compare(a->column, b->column));
#endif
    if (!order) order = (!a->projection || !b->projection ? !!a->projection - !!b->projection : leaves_projection_compare(a->projection, b->projection));
    if (!order) order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = (a->before > b->before) - (a->before < b->before);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    if (!order) order = size_option_compare(a->width, b->width);
    if (!order) order = rows_kept_list_compare(a->kept, b->kept);
    if (!order) order = ordered_ordered_slice_size_compare(&a->at, &b->at);
    if (!order) order = readers_readers_compare(&a->readers, &b->readers);
    if (!order) order = readers_readers_compare(&a->inner, &b->inner);
    if (!order) order = size_set_compare(a->subject, b->subject);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (a->positions > b->positions) - (a->positions < b->positions);
    if (!order) order = (a->duplicates > b->duplicates) - (a->duplicates < b->duplicates);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    return order;
}
struct core_plan_rows_rows core_plan_rows_rows_default(void) {
    return (struct core_plan_rows_rows){.context = instances_context_plan_value_default(), .at = ordered_ordered_slice_size_default(), .readers = readers_readers_default(), .inner = readers_readers_default()};
}
struct nested nested_clone(const struct nested *x) {
    struct nested copy = *x;
    copy.frames = enclosing_list_clone(copy.frames);
    copy.rows = core_plan_rows_rows_clone(&copy.rows);
    return copy;
}
bool nested_equal(const struct nested *a, const struct nested *b) {
    return slice_equal(a->node, b->node) && enclosing_list_equal(a->frames, b->frames) && core_plan_rows_rows_equal(&a->rows, &b->rows) && slot_id_option_equal(a->parent, b->parent);
}
int nested_compare(const struct nested *a, const struct nested *b) {
    int order = slice_compare(a->node, b->node);
    if (!order) order = enclosing_list_compare(a->frames, b->frames);
    if (!order) order = core_plan_rows_rows_compare(&a->rows, &b->rows);
    return order ? order : slot_id_option_compare(a->parent, b->parent);
}
struct nested_list nested_list_clone(struct nested_list x) {
    struct nested_list copy = COPY(x);
    EACH (item, copy) *item = nested_clone(item);
    return copy;
}
bool nested_list_equal(struct nested_list a, struct nested_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(nested_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int nested_list_compare(struct nested_list a, struct nested_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = nested_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rows_kept rows_kept_clone(const struct rows_kept *x) {
    struct rows_kept copy = *x;
    copy.key = plan_value_clone(&copy.key);
    copy.item = plan_value_clone(&copy.item);
    copy.reads = SHARE(copy.reads);
    copy.slots = slot_id_list_clone(copy.slots);
    copy.nested = nested_list_clone(copy.nested);
    return copy;
}
bool rows_kept_equal(const struct rows_kept *a, const struct rows_kept *b) {
    return slice_equal(a->identity, b->identity) && plan_value_equal(&a->key, &b->key) && plan_value_equal(&a->item, &b->item) && (a->reads == b->reads || (a->reads && b->reads && size_set_equal((*a->reads), (*b->reads)))) && a->first_else == b->first_else && a->key_bytes == b->key_bytes && a->own == b->own && a->bytes == b->bytes && slot_id_list_equal(a->slots, b->slots) && nested_list_equal(a->nested, b->nested);
}
int rows_kept_compare(const struct rows_kept *a, const struct rows_kept *b) {
    int order = slice_compare(a->identity, b->identity);
    if (!order) order = plan_value_compare(&a->key, &b->key);
    if (!order) order = plan_value_compare(&a->item, &b->item);
    if (!order) order = (!a->reads || !b->reads ? !!a->reads - !!b->reads : size_set_compare((*a->reads), (*b->reads)));
    if (!order) order = (a->first_else > b->first_else) - (a->first_else < b->first_else);
    if (!order) order = (a->key_bytes > b->key_bytes) - (a->key_bytes < b->key_bytes);
    if (!order) order = (a->own > b->own) - (a->own < b->own);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = slot_id_list_compare(a->slots, b->slots);
    return order ? order : nested_list_compare(a->nested, b->nested);
}
struct run_patch run_patch_clone(const struct run_patch *x) {
    struct run_patch copy = *x;
    copy.runs = size_size_size_triple_list_clone(copy.runs);
    copy.inserted = size_slice_pair_list_clone(copy.inserted);
    return copy;
}
bool run_patch_equal(const struct run_patch *a, const struct run_patch *b) {
    return size_size_size_triple_list_equal(a->runs, b->runs) && a->len == b->len && size_slice_pair_list_equal(a->inserted, b->inserted);
}
int run_patch_compare(const struct run_patch *a, const struct run_patch *b) {
    int order = size_size_size_triple_list_compare(a->runs, b->runs);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : size_slice_pair_list_compare(a->inserted, b->inserted);
}
struct run_patch_option run_patch_option_clone(struct run_patch_option x) {
    struct run_patch_option copy = x;
    if (copy.some) copy.value = run_patch_clone(&copy.value);
    return copy;
}
bool run_patch_option_equal(struct run_patch_option a, struct run_patch_option b) {
    return a.some == b.some && (!a.some || run_patch_equal(&a.value, &b.value));
}
int run_patch_option_compare(struct run_patch_option a, struct run_patch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return run_patch_compare(&a.value, &b.value);
}
struct slice_rows_kept_option_pair_list slice_rows_kept_option_pair_list_clone(struct slice_rows_kept_option_pair_list x) {
    struct slice_rows_kept_option_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_rows_kept_option_pair_clone(item);
    return copy;
}
bool slice_rows_kept_option_pair_list_equal(struct slice_rows_kept_option_pair_list a, struct slice_rows_kept_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_rows_kept_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_rows_kept_option_pair_list_compare(struct slice_rows_kept_option_pair_list a, struct slice_rows_kept_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_rows_kept_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_rows_patch_triple_list slice_size_rows_patch_triple_list_clone(struct slice_size_rows_patch_triple_list x) {
    struct slice_size_rows_patch_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_size_rows_patch_triple_clone(item);
    return copy;
}
bool slice_size_rows_patch_triple_list_equal(struct slice_size_rows_patch_triple_list a, struct slice_size_rows_patch_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_rows_patch_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_size_rows_patch_triple_list_compare(struct slice_size_rows_patch_triple_list a, struct slice_size_rows_patch_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_rows_patch_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct readers_readers_option readers_readers_option_clone(struct readers_readers_option x) {
    struct readers_readers_option copy = x;
    if (copy.some) copy.value = readers_readers_clone(&copy.value);
    return copy;
}
bool readers_readers_option_equal(struct readers_readers_option a, struct readers_readers_option b) {
    return a.some == b.some && (!a.some || readers_readers_equal(&a.value, &b.value));
}
int readers_readers_option_compare(struct readers_readers_option a, struct readers_readers_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return readers_readers_compare(&a.value, &b.value);
}
struct rows_kept_list_option rows_kept_list_option_clone(struct rows_kept_list_option x) {
    struct rows_kept_list_option copy = x;
    if (copy.some) copy.value = rows_kept_list_clone(copy.value);
    return copy;
}
bool rows_kept_list_option_equal(struct rows_kept_list_option a, struct rows_kept_list_option b) {
    return a.some == b.some && (!a.some || rows_kept_list_equal(a.value, b.value));
}
int rows_kept_list_option_compare(struct rows_kept_list_option a, struct rows_kept_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rows_kept_list_compare(a.value, b.value);
}
struct install_source_list install_source_list_clone(struct install_source_list x) {
    struct install_source_list copy = COPY(x);
    return copy;
}
bool install_source_list_equal(struct install_source_list a, struct install_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(install_source_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int install_source_list_compare(struct install_source_list a, struct install_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = install_source_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rows_kept_option_list rows_kept_option_list_clone(struct rows_kept_option_list x) {
    struct rows_kept_option_list copy = COPY(x);
    EACH (item, copy) *item = rows_kept_option_clone((*item));
    return copy;
}
bool rows_kept_option_list_equal(struct rows_kept_option_list a, struct rows_kept_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(rows_kept_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int rows_kept_option_list_compare(struct rows_kept_option_list a, struct rows_kept_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = rows_kept_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct moves moves_clone(const struct moves *x) {
    struct moves copy = *x;
    switch (copy.kind) {
    case MOVES_PREFIX:
        copy.prefix.entries = size_list_clone(copy.prefix.entries);
        copy.prefix.buffer = rows_kept_list_option_clone(copy.prefix.buffer);
        break;
    case MOVES_MOVED:
        copy.moved.sources = install_source_list_clone(copy.moved.sources);
        copy.moved.before = rows_kept_option_list_clone(copy.moved.before);
        copy.moved.after = rows_kept_list_clone(copy.moved.after);
        break;
    default:
        break;
    }
    return copy;
}
bool moves_equal(const struct moves *a, const struct moves *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MOVES_PREFIX:
        return a->prefix.len == b->prefix.len && size_list_equal(a->prefix.entries, b->prefix.entries) && rows_kept_list_option_equal(a->prefix.buffer, b->prefix.buffer);
    case MOVES_MOVED:
        return install_source_list_equal(a->moved.sources, b->moved.sources) && rows_kept_option_list_equal(a->moved.before, b->moved.before) && rows_kept_list_equal(a->moved.after, b->moved.after);
    default:
        return true;
    }
}
int moves_compare(const struct moves *a, const struct moves *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MOVES_PREFIX: {
        int order = (a->prefix.len > b->prefix.len) - (a->prefix.len < b->prefix.len);
        if (!order) order = size_list_compare(a->prefix.entries, b->prefix.entries);
        return order ? order : rows_kept_list_option_compare(a->prefix.buffer, b->prefix.buffer);
    }
    case MOVES_MOVED: {
        int order = install_source_list_compare(a->moved.sources, b->moved.sources);
        if (!order) order = rows_kept_option_list_compare(a->moved.before, b->moved.before);
        return order ? order : rows_kept_list_compare(a->moved.after, b->moved.after);
    }
    default:
        return 0;
    }
}
struct install_order install_order_clone(const struct install_order *x) {
    struct install_order copy = *x;
    copy.at = ordered_ordered_slice_size_clone(&copy.at);
    copy.moves = moves_clone(&copy.moves);
    return copy;
}
bool install_order_equal(const struct install_order *a, const struct install_order *b) {
    return ordered_ordered_slice_size_equal(&a->at, &b->at) && a->duplicates == b->duplicates && moves_equal(&a->moves, &b->moves);
}
int install_order_compare(const struct install_order *a, const struct install_order *b) {
    int order = ordered_ordered_slice_size_compare(&a->at, &b->at);
    if (!order) order = (a->duplicates > b->duplicates) - (a->duplicates < b->duplicates);
    return order ? order : moves_compare(&a->moves, &b->moves);
}
struct install_order_option install_order_option_clone(struct install_order_option x) {
    struct install_order_option copy = x;
    if (copy.some) copy.value = install_order_clone(&copy.value);
    return copy;
}
bool install_order_option_equal(struct install_order_option a, struct install_order_option b) {
    return a.some == b.some && (!a.some || install_order_equal(&a.value, &b.value));
}
int install_order_option_compare(struct install_order_option a, struct install_order_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return install_order_compare(&a.value, &b.value);
}
struct install_staged install_staged_clone(const struct install_staged *x) {
    struct install_staged copy = *x;
    copy.offsets = u32_i16_i16_triple_list_option_clone(copy.offsets);
    copy.row_bytes = size_size_pair_list_clone(copy.row_bytes);
    copy.readers = readers_readers_option_clone(copy.readers);
    copy.inner = readers_readers_option_clone(copy.inner);
    copy.order = install_order_option_clone(copy.order);
    copy.live = instances_instances_plan_value_option_clone(copy.live);
    return copy;
}
bool install_staged_equal(const struct install_staged *a, const struct install_staged *b) {
    return u32_i16_i16_triple_list_option_equal(a->offsets, b->offsets) && size_size_pair_list_equal(a->row_bytes, b->row_bytes) && readers_readers_option_equal(a->readers, b->readers) && readers_readers_option_equal(a->inner, b->inner) && install_order_option_equal(a->order, b->order) && instances_instances_plan_value_option_equal(a->live, b->live);
}
int install_staged_compare(const struct install_staged *a, const struct install_staged *b) {
    int order = u32_i16_i16_triple_list_option_compare(a->offsets, b->offsets);
    if (!order) order = size_size_pair_list_compare(a->row_bytes, b->row_bytes);
    if (!order) order = readers_readers_option_compare(a->readers, b->readers);
    if (!order) order = readers_readers_option_compare(a->inner, b->inner);
    if (!order) order = install_order_option_compare(a->order, b->order);
    return order ? order : instances_instances_plan_value_option_compare(a->live, b->live);
}
struct rows_patch rows_patch_clone(const struct rows_patch *x) {
    struct rows_patch copy = *x;
    copy.order = slice_list_option_clone(copy.order);
    copy.runs = run_patch_option_clone(copy.runs);
    copy.kept = slice_rows_kept_option_pair_list_clone(copy.kept);
    copy.subject = size_set_option_clone(copy.subject);
    copy.replaced = slice_list_clone(copy.replaced);
    copy.dropped = slot_id_list_clone(copy.dropped);
    copy.live = instances_instances_plan_value_clone(&copy.live);
    copy.nested = slice_size_rows_patch_triple_list_clone(copy.nested);
    copy.staged = install_staged_clone(&copy.staged);
    return copy;
}
bool rows_patch_equal(const struct rows_patch *a, const struct rows_patch *b) {
    return slice_list_option_equal(a->order, b->order) && run_patch_option_equal(a->runs, b->runs) && slice_rows_kept_option_pair_list_equal(a->kept, b->kept) && size_set_option_equal(a->subject, b->subject) && a->bytes == b->bytes && slice_list_equal(a->replaced, b->replaced) && slot_id_list_equal(a->dropped, b->dropped) && instances_instances_plan_value_equal(&a->live, &b->live) && slice_size_rows_patch_triple_list_equal(a->nested, b->nested) && install_staged_equal(&a->staged, &b->staged) && a->all_replaced == b->all_replaced;
}
int rows_patch_compare(const struct rows_patch *a, const struct rows_patch *b) {
    int order = slice_list_option_compare(a->order, b->order);
    if (!order) order = run_patch_option_compare(a->runs, b->runs);
    if (!order) order = slice_rows_kept_option_pair_list_compare(a->kept, b->kept);
    if (!order) order = size_set_option_compare(a->subject, b->subject);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = slice_list_compare(a->replaced, b->replaced);
    if (!order) order = slot_id_list_compare(a->dropped, b->dropped);
    if (!order) order = instances_instances_plan_value_compare(&a->live, &b->live);
    if (!order) order = slice_size_rows_patch_triple_list_compare(a->nested, b->nested);
    if (!order) order = install_staged_compare(&a->staged, &b->staged);
    return order ? order : (a->all_replaced > b->all_replaced) - (a->all_replaced < b->all_replaced);
}
struct rows_patch rows_patch_default(void) {
    return (struct rows_patch){.live = instances_instances_plan_value_default()};
}
struct rows_failure rows_failure_clone(const struct rows_failure *x) {
    struct rows_failure copy = *x;
    switch (copy.kind) {
    case ROWS_FAILURE_TRAP:
        copy.trap = trap_clone(&copy.trap);
        break;
    default:
        break;
    }
    return copy;
}
bool rows_failure_equal(const struct rows_failure *a, const struct rows_failure *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROWS_FAILURE_TRAP:
        return trap_equal(&a->trap, &b->trap);
    case ROWS_FAILURE_FAULT:
        return core_fault_equal(a->fault, b->fault);
    default:
        return true;
    }
}
int rows_failure_compare(const struct rows_failure *a, const struct rows_failure *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROWS_FAILURE_TRAP: {
        return trap_compare(&a->trap, &b->trap);
    }
    case ROWS_FAILURE_FAULT: {
        return core_fault_compare(a->fault, b->fault);
    }
    default:
        return 0;
    }
}
struct fns fns_clone(const struct fns *x) {
    return *x;
}
bool fns_equal(const struct fns *a, const struct fns *b) {
    return a->around == b->around && a->whole == b->whole && a->placed == b->placed && a->turn == b->turn && a->install == b->install && a->staged == b->staged && a->reads_any == b->reads_any;
}
int fns_compare(const struct fns *a, const struct fns *b) {
    int order = (a->around > b->around) - (a->around < b->around);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct rows_nest rows_nest_clone(const struct rows_nest *x) {
    struct rows_nest copy = *x;
    copy.writes = slice_u32_plan_value_map_map_clone(copy.writes);
    copy.found = nested_list_clone(copy.found);
    return copy;
}
bool rows_nest_equal(const struct rows_nest *a, const struct rows_nest *b) {
    return (a->program == b->program || (a->program && b->program && rows_program_equal(a->program, b->program))) && (a->previous == b->previous || (a->previous && b->previous && instances_instances_plan_value_equal(a->previous, b->previous))) && slice_u32_plan_value_map_map_equal(a->writes, b->writes) && nested_list_equal(a->found, b->found) && (a->split == b->split || (a->split && b->split && u32_set_equal((*a->split), (*b->split))));
}
int rows_nest_compare(const struct rows_nest *a, const struct rows_nest *b) {
    int order = (!a->program || !b->program ? !!a->program - !!b->program : rows_program_compare(a->program, b->program));
    if (!order) order = (!a->previous || !b->previous ? !!a->previous - !!b->previous : instances_instances_plan_value_compare(a->previous, b->previous));
    if (!order) order = slice_u32_plan_value_map_map_compare(a->writes, b->writes);
    if (!order) order = nested_list_compare(a->found, b->found);
    return order ? order : (!a->split || !b->split ? !!a->split - !!b->split : u32_set_compare((*a->split), (*b->split)));
}
struct recurring recurring_clone(const struct recurring *x) {
    return *x;
}
bool recurring_equal(const struct recurring *a, const struct recurring *b) {
    return (a->first == b->first || (a->first && b->first && core_plan_rows_rows_equal(a->first, b->first))) && a->second == b->second;
}
int recurring_compare(const struct recurring *a, const struct recurring *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : core_plan_rows_rows_compare(a->first, b->first));
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct beside_list_list beside_list_list_clone(struct beside_list_list x) {
    struct beside_list_list copy = COPY(x);
    EACH (item, copy) *item = beside_list_clone(item);
    return copy;
}
bool beside_list_list_equal(struct beside_list_list a, struct beside_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(beside_list_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int beside_list_list_compare(struct beside_list_list a, struct beside_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = beside_list_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct root root_clone(const struct root *x) {
    struct root copy = *x;
    copy.lists = beside_list_list_clone(copy.lists);
    copy.split = u32_set_clone(copy.split);
    return copy;
}
bool root_equal(const struct root *a, const struct root *b) {
    return beside_list_list_equal(a->lists, b->lists) && a->bytes == b->bytes && u32_set_equal(a->split, b->split);
}
int root_compare(const struct root *a, const struct root *b) {
    int order = beside_list_list_compare(a->lists, b->lists);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    return order ? order : u32_set_compare(a->split, b->split);
}
struct beside_list beside_list_clone(const struct beside_list *x) {
    struct beside_list copy = *x;
    copy.at = nested_clone(&copy.at);
    return copy;
}
bool beside_list_equal(const struct beside_list *a, const struct beside_list *b) {
    return nested_equal(&a->at, &b->at) && size_size_pair_equal(a->counted, b->counted);
}
int beside_list_compare(const struct beside_list *a, const struct beside_list *b) {
    int order = nested_compare(&a->at, &b->at);
    return order ? order : size_size_pair_compare(a->counted, b->counted);
}
struct beside_standing_list beside_standing_list_clone(struct beside_standing_list x) {
    struct beside_standing_list copy = COPY(x);
    EACH (item, copy) *item = beside_standing_clone(item);
    return copy;
}
bool beside_standing_list_equal(struct beside_standing_list a, struct beside_standing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(beside_standing_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int beside_standing_list_compare(struct beside_standing_list a, struct beside_standing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = beside_standing_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct siblings_subscriptions_plan_value_beside_list_list_pair siblings_subscriptions_plan_value_beside_list_list_pair_clone(const struct siblings_subscriptions_plan_value_beside_list_list_pair *x) {
    struct siblings_subscriptions_plan_value_beside_list_list_pair copy = *x;
    copy.first = siblings_subscriptions_plan_value_clone(&copy.first);
    copy.second = beside_list_list_clone(copy.second);
    return copy;
}
bool siblings_subscriptions_plan_value_beside_list_list_pair_equal(const struct siblings_subscriptions_plan_value_beside_list_list_pair *a, const struct siblings_subscriptions_plan_value_beside_list_list_pair *b) {
    return siblings_subscriptions_plan_value_equal(&a->first, &b->first) && beside_list_list_equal(a->second, b->second);
}
int siblings_subscriptions_plan_value_beside_list_list_pair_compare(const struct siblings_subscriptions_plan_value_beside_list_list_pair *a, const struct siblings_subscriptions_plan_value_beside_list_list_pair *b) {
    int order = siblings_subscriptions_plan_value_compare(&a->first, &b->first);
    return order ? order : beside_list_list_compare(a->second, b->second);
}
struct siblings_subscriptions_plan_value_beside_list_list_pair_option siblings_subscriptions_plan_value_beside_list_list_pair_option_clone(struct siblings_subscriptions_plan_value_beside_list_list_pair_option x) {
    struct siblings_subscriptions_plan_value_beside_list_list_pair_option copy = x;
    if (copy.some) copy.value = siblings_subscriptions_plan_value_beside_list_list_pair_clone(&copy.value);
    return copy;
}
bool siblings_subscriptions_plan_value_beside_list_list_pair_option_equal(struct siblings_subscriptions_plan_value_beside_list_list_pair_option a, struct siblings_subscriptions_plan_value_beside_list_list_pair_option b) {
    return a.some == b.some && (!a.some || siblings_subscriptions_plan_value_beside_list_list_pair_equal(&a.value, &b.value));
}
int siblings_subscriptions_plan_value_beside_list_list_pair_option_compare(struct siblings_subscriptions_plan_value_beside_list_list_pair_option a, struct siblings_subscriptions_plan_value_beside_list_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return siblings_subscriptions_plan_value_beside_list_list_pair_compare(&a.value, &b.value);
}
struct beside_change beside_change_clone(const struct beside_change *x) {
    struct beside_change copy = *x;
    copy.lists = beside_standing_list_clone(copy.lists);
    copy.around = siblings_subscriptions_plan_value_beside_list_list_pair_option_clone(copy.around);
    copy.live = instances_instances_plan_value_option_clone(copy.live);
    copy.split = u32_set_clone(copy.split);
    copy.refreshed = refreshed_plan_value_list_clone(copy.refreshed);
    return copy;
}
bool beside_change_equal(const struct beside_change *a, const struct beside_change *b) {
    return beside_standing_list_equal(a->lists, b->lists) && siblings_subscriptions_plan_value_beside_list_list_pair_option_equal(a->around, b->around) && instances_instances_plan_value_option_equal(a->live, b->live) && a->bytes == b->bytes && u32_set_equal(a->split, b->split) && refreshed_plan_value_list_equal(a->refreshed, b->refreshed);
}
int beside_change_compare(const struct beside_change *a, const struct beside_change *b) {
    int order = beside_standing_list_compare(a->lists, b->lists);
    if (!order) order = siblings_subscriptions_plan_value_beside_list_list_pair_option_compare(a->around, b->around);
    if (!order) order = instances_instances_plan_value_option_compare(a->live, b->live);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = u32_set_compare(a->split, b->split);
    return order ? order : refreshed_plan_value_list_compare(a->refreshed, b->refreshed);
}
struct rows_patch_option rows_patch_option_clone(struct rows_patch_option x) {
    struct rows_patch_option copy = x;
    if (copy.some) copy.value = rows_patch_clone(&copy.value);
    return copy;
}
bool rows_patch_option_equal(struct rows_patch_option a, struct rows_patch_option b) {
    return a.some == b.some && (!a.some || rows_patch_equal(&a.value, &b.value));
}
int rows_patch_option_compare(struct rows_patch_option a, struct rows_patch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rows_patch_compare(&a.value, &b.value);
}
struct beside_standing beside_standing_clone(const struct beside_standing *x) {
    struct beside_standing copy = *x;
    copy.patch = rows_patch_option_clone(copy.patch);
    return copy;
}
bool beside_standing_equal(const struct beside_standing *a, const struct beside_standing *b) {
    return a->list == b->list && a->before == b->before && size_size_pair_equal(a->counted, b->counted) && rows_patch_option_equal(a->patch, b->patch);
}
int beside_standing_compare(const struct beside_standing *a, const struct beside_standing *b) {
    int order = (a->list > b->list) - (a->list < b->list);
    if (!order) order = (a->before > b->before) - (a->before < b->before);
    if (!order) order = size_size_pair_compare(a->counted, b->counted);
    return order ? order : rows_patch_option_compare(a->patch, b->patch);
}
struct install_source install_source_clone(struct install_source x) {
    return x;
}
bool install_source_equal(struct install_source a, struct install_source b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case INSTALL_SOURCE_KEPT:
        return a.kept == b.kept;
    case INSTALL_SOURCE_PATCH:
        return a.patch == b.patch;
    default:
        return true;
    }
}
int install_source_compare(struct install_source a, struct install_source b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case INSTALL_SOURCE_KEPT: {
        return (a.kept > b.kept) - (a.kept < b.kept);
    }
    case INSTALL_SOURCE_PATCH: {
        return (a.patch > b.patch) - (a.patch < b.patch);
    }
    default:
        return 0;
    }
}
struct leaves_refresh leaves_refresh_clone(const struct leaves_refresh *x) {
    struct leaves_refresh copy = *x;
    copy.bindings = size_properties_field_pair_list_clone(copy.bindings);
    copy.values = f64_list_clone(copy.values);
    copy.changed_reads = size_size_set_pair_list_clone(copy.changed_reads);
    return copy;
}
bool leaves_refresh_equal(const struct leaves_refresh *a, const struct leaves_refresh *b) {
    return size_properties_field_pair_list_equal(a->bindings, b->bindings) && f64_list_equal(a->values, b->values) && size_size_set_pair_list_equal(a->changed_reads, b->changed_reads);
}
int leaves_refresh_compare(const struct leaves_refresh *a, const struct leaves_refresh *b) {
    int order = size_properties_field_pair_list_compare(a->bindings, b->bindings);
    if (!order) order = f64_list_compare(a->values, b->values);
    return order ? order : size_size_set_pair_list_compare(a->changed_reads, b->changed_reads);
}
struct leaves_update leaves_update_clone(const struct leaves_update *x) {
    struct leaves_update copy = *x;
    switch (copy.kind) {
    case LEAVES_UPDATE_OFFSETS:
        copy.offsets = u32_i16_i16_triple_list_clone(copy.offsets);
        break;
    case LEAVES_UPDATE_FIELDS:
        copy.fields = leaves_refresh_clone(&copy.fields);
        break;
    default:
        break;
    }
    return copy;
}
bool leaves_update_equal(const struct leaves_update *a, const struct leaves_update *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LEAVES_UPDATE_OFFSETS:
        return u32_i16_i16_triple_list_equal(a->offsets, b->offsets);
    case LEAVES_UPDATE_FIELDS:
        return leaves_refresh_equal(&a->fields, &b->fields);
    default:
        return true;
    }
}
int leaves_update_compare(const struct leaves_update *a, const struct leaves_update *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LEAVES_UPDATE_OFFSETS: {
        return u32_i16_i16_triple_list_compare(a->offsets, b->offsets);
    }
    case LEAVES_UPDATE_FIELDS: {
        return leaves_refresh_compare(&a->fields, &b->fields);
    }
    default:
        return 0;
    }
}
struct staged_host_row staged_host_row_clone(const struct staged_host_row *x) {
    return *x;
}
bool staged_host_row_equal(const struct staged_host_row *a, const struct staged_host_row *b) {
    return a->index == b->index && a->plan_index == b->plan_index && a->bytes == b->bytes && a->fields_changed == b->fields_changed;
}
int staged_host_row_compare(const struct staged_host_row *a, const struct staged_host_row *b) {
    int order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->plan_index > b->plan_index) - (a->plan_index < b->plan_index);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    return order ? order : (a->fields_changed > b->fields_changed) - (a->fields_changed < b->fields_changed);
}
struct staged_host_row_list staged_host_row_list_clone(struct staged_host_row_list x) {
    struct staged_host_row_list copy = COPY(x);
    return copy;
}
bool staged_host_row_list_equal(struct staged_host_row_list a, struct staged_host_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(staged_host_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int staged_host_row_list_compare(struct staged_host_row_list a, struct staged_host_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = staged_host_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_refresh host_refresh_clone(const struct host_refresh *x) {
    struct host_refresh copy = *x;
    copy.plans = u32_leaf_binding_plan_pair_list_clone(copy.plans);
    copy.rows = staged_host_row_list_clone(copy.rows);
    copy.values = plan_value_list_clone(copy.values);
    copy.changed_reads = size_size_set_pair_list_clone(copy.changed_reads);
    return copy;
}
bool host_refresh_equal(const struct host_refresh *a, const struct host_refresh *b) {
    return u32_leaf_binding_plan_pair_list_equal(a->plans, b->plans) && staged_host_row_list_equal(a->rows, b->rows) && plan_value_list_equal(a->values, b->values) && size_size_set_pair_list_equal(a->changed_reads, b->changed_reads) && a->total_bytes == b->total_bytes;
}
int host_refresh_compare(const struct host_refresh *a, const struct host_refresh *b) {
    int order = u32_leaf_binding_plan_pair_list_compare(a->plans, b->plans);
    if (!order) order = staged_host_row_list_compare(a->rows, b->rows);
    if (!order) order = plan_value_list_compare(a->values, b->values);
    if (!order) order = size_size_set_pair_list_compare(a->changed_reads, b->changed_reads);
    return order ? order : (a->total_bytes > b->total_bytes) - (a->total_bytes < b->total_bytes);
}
struct leaves_projection leaves_projection_clone(const struct leaves_projection *x) {
    struct leaves_projection copy = *x;
    copy.bases = u32_i16_i16_triple_list_clone(copy.bases);
    copy.numbers = u32_number_evaluator_pair_list_clone(copy.numbers);
    copy.offsets = u32_i16_i16_triple_list_clone(copy.offsets);
    return copy;
}
bool leaves_projection_equal(const struct leaves_projection *a, const struct leaves_projection *b) {
    return u32_i16_i16_triple_list_equal(a->bases, b->bases) && u32_number_evaluator_pair_list_equal(a->numbers, b->numbers) && u32_i16_i16_triple_list_equal(a->offsets, b->offsets) && a->revision == b->revision;
}
int leaves_projection_compare(const struct leaves_projection *a, const struct leaves_projection *b) {
    int order = u32_i16_i16_triple_list_compare(a->bases, b->bases);
    if (!order) order = u32_number_evaluator_pair_list_compare(a->numbers, b->numbers);
    if (!order) order = u32_i16_i16_triple_list_compare(a->offsets, b->offsets);
    return order ? order : (a->revision > b->revision) - (a->revision < b->revision);
}
struct column column_clone(const struct column *x) {
    struct column copy = *x;
    copy.plan = leaf_binding_plan_clone(&copy.plan);
    copy.base = positions_clone(&copy.base);
    copy.charges = size_list_clone(copy.charges);
    return copy;
}
bool column_equal(const struct column *a, const struct column *b) {
    return leaf_binding_plan_equal(&a->plan, &b->plan) && positions_equal(&a->base, &b->base) && size_list_equal(a->charges, b->charges);
}
int column_compare(const struct column *a, const struct column *b) {
    int order = leaf_binding_plan_compare(&a->plan, &b->plan);
    if (!order) order = positions_compare(&a->base, &b->base);
    return order ? order : size_list_compare(a->charges, b->charges);
}
struct readers_edits readers_edits_clone(const struct readers_edits *x) {
    struct readers_edits copy = *x;
    copy.value = size_slice_bool_pair_list_map_clone(copy.value);
    return copy;
}
bool readers_edits_equal(const struct readers_edits *a, const struct readers_edits *b) {
    return size_slice_bool_pair_list_map_equal(a->value, b->value);
}
int readers_edits_compare(const struct readers_edits *a, const struct readers_edits *b) {
    return size_slice_bool_pair_list_map_compare(a->value, b->value);
}
struct pane_bounds pane_bounds_clone(struct pane_bounds x) {
    return x;
}
bool pane_bounds_equal(struct pane_bounds a, struct pane_bounds b) {
    return a.left == b.left && a.width == b.width && i32_option_equal(a.height, b.height) && a.clear == b.clear;
}
int pane_bounds_compare(struct pane_bounds a, struct pane_bounds b) {
    int order = (a.left > b.left) - (a.left < b.left);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = i32_option_compare(a.height, b.height);
    return order ? order : (a.clear > b.clear) - (a.clear < b.clear);
}
struct pane_bounds_option pane_bounds_option_clone(struct pane_bounds_option x) {
    return x;
}
bool pane_bounds_option_equal(struct pane_bounds_option a, struct pane_bounds_option b) {
    return a.some == b.some && (!a.some || pane_bounds_equal(a.value, b.value));
}
int pane_bounds_option_compare(struct pane_bounds_option a, struct pane_bounds_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pane_bounds_compare(a.value, b.value);
}
struct native_snapshot_option native_snapshot_option_clone(struct native_snapshot_option x) {
    struct native_snapshot_option copy = x;
    if (copy.some) copy.value = native_snapshot_clone(&copy.value);
    return copy;
}
bool native_snapshot_option_equal(struct native_snapshot_option a, struct native_snapshot_option b) {
    return a.some == b.some && (!a.some || native_snapshot_equal(&a.value, &b.value));
}
int native_snapshot_option_compare(struct native_snapshot_option a, struct native_snapshot_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return native_snapshot_compare(&a.value, &b.value);
}
struct owner_policy owner_policy_clone(struct owner_policy x) {
    return x;
}
bool owner_policy_equal(struct owner_policy a, struct owner_policy b) {
    return a.dialog == b.dialog && a.resize_content == b.resize_content && bool_option_equal(a.scroll_bar, b.scroll_bar) && a.ignored == b.ignored && a.boxed == b.boxed;
}
int owner_policy_compare(struct owner_policy a, struct owner_policy b) {
    int order = (a.dialog > b.dialog) - (a.dialog < b.dialog);
    if (!order) order = (a.resize_content > b.resize_content) - (a.resize_content < b.resize_content);
    if (!order) order = bool_option_compare(a.scroll_bar, b.scroll_bar);
    if (!order) order = (a.ignored > b.ignored) - (a.ignored < b.ignored);
    return order ? order : (a.boxed > b.boxed) - (a.boxed < b.boxed);
}
struct saved_pane saved_pane_clone(const struct saved_pane *x) {
    struct saved_pane copy = *x;
    copy.chain = native_snapshot_option_clone(copy.chain);
    return copy;
}
bool saved_pane_equal(const struct saved_pane *a, const struct saved_pane *b) {
    return style_operand_option_x9_equal(&a->props, &b->props) && a->covered == b->covered && pane_bounds_option_equal(a->bounds, b->bounds) && i32_option_equal(a->compact_width, b->compact_width) && owner_block_option_equal(a->owner, b->owner) && native_snapshot_option_equal(a->chain, b->chain) && i32_x4_equal(&a->clearance, &b->clearance) && a->intrinsic_height == b->intrinsic_height && owner_policy_equal(a->policy, b->policy);
}
int saved_pane_compare(const struct saved_pane *a, const struct saved_pane *b) {
    int order = style_operand_option_x9_compare(&a->props, &b->props);
    if (!order) order = (a->covered > b->covered) - (a->covered < b->covered);
    if (!order) order = pane_bounds_option_compare(a->bounds, b->bounds);
    if (!order) order = i32_option_compare(a->compact_width, b->compact_width);
    if (!order) order = owner_block_option_compare(a->owner, b->owner);
    if (!order) order = native_snapshot_option_compare(a->chain, b->chain);
    if (!order) order = i32_x4_compare(&a->clearance, &b->clearance);
    if (!order) order = (a->intrinsic_height > b->intrinsic_height) - (a->intrinsic_height < b->intrinsic_height);
    return order ? order : owner_policy_compare(a->policy, b->policy);
}
struct requests requests_clone(const struct requests *x) {
    struct requests copy = *x;
    copy.by_visit = u64_pane_request_map_clone(copy.by_visit);
    return copy;
}
bool requests_equal(const struct requests *a, const struct requests *b) {
    return u64_pane_request_map_equal(a->by_visit, b->by_visit) && a->changed == b->changed;
}
int requests_compare(const struct requests *a, const struct requests *b) {
    int order = u64_pane_request_map_compare(a->by_visit, b->by_visit);
    return order ? order : (a->changed > b->changed) - (a->changed < b->changed);
}
struct owner_frame owner_frame_clone(const struct owner_frame *x) {
    return *x;
}
bool owner_frame_equal(const struct owner_frame *a, const struct owner_frame *b) {
    return owner_block_option_equal(a->owner, b->owner) && i64_x4_equal(&a->rect, &b->rect) && a->consumed == b->consumed && i32_x4_option_equal(a->safe, b->safe);
}
int owner_frame_compare(const struct owner_frame *a, const struct owner_frame *b) {
    int order = owner_block_option_compare(a->owner, b->owner);
    if (!order) order = i64_x4_compare(&a->rect, &b->rect);
    if (!order) order = (a->consumed > b->consumed) - (a->consumed < b->consumed);
    return order ? order : i32_x4_option_compare(a->safe, b->safe);
}
struct terminal_carry terminal_carry_clone(const struct terminal_carry *x) {
    struct terminal_carry copy = *x;
    copy.old_plan = SHARE(copy.old_plan);
    copy.root_slots = slice_u32_plan_value_triple_list_clone(copy.root_slots);
    copy.open_modals = slice_list_clone(copy.open_modals);
    copy.settled_resources = slice_plan_value_list_u32_plan_value_tuple_list_clone(copy.settled_resources);
    return copy;
}
bool terminal_carry_equal(const struct terminal_carry *a, const struct terminal_carry *b) {
    return (a->old_plan == b->old_plan || (a->old_plan && b->old_plan && plan_equal(a->old_plan, b->old_plan))) && slice_u32_plan_value_triple_list_equal(a->root_slots, b->root_slots) && slice_list_equal(a->open_modals, b->open_modals) && slice_plan_value_list_u32_plan_value_tuple_list_equal(a->settled_resources, b->settled_resources) && core_data_terminal_surface_sample_equal(&a->surface, &b->surface);
}
int terminal_carry_compare(const struct terminal_carry *a, const struct terminal_carry *b) {
    int order = (!a->old_plan || !b->old_plan ? !!a->old_plan - !!b->old_plan : plan_compare(a->old_plan, b->old_plan));
    if (!order) order = slice_u32_plan_value_triple_list_compare(a->root_slots, b->root_slots);
    if (!order) order = slice_list_compare(a->open_modals, b->open_modals);
    if (!order) order = slice_plan_value_list_u32_plan_value_tuple_list_compare(a->settled_resources, b->settled_resources);
    return order ? order : core_data_terminal_surface_sample_compare(&a->surface, &b->surface);
}
struct carry_report carry_report_clone(const struct carry_report *x) {
    struct carry_report copy = *x;
    copy.carried_slots = slice_list_clone(copy.carried_slots);
    copy.reset_slots = slice_list_clone(copy.reset_slots);
    return copy;
}
bool carry_report_equal(const struct carry_report *a, const struct carry_report *b) {
    return slice_list_equal(a->carried_slots, b->carried_slots) && slice_list_equal(a->reset_slots, b->reset_slots) && a->carried_resources == b->carried_resources && a->route_reset == b->route_reset;
}
int carry_report_compare(const struct carry_report *a, const struct carry_report *b) {
    int order = slice_list_compare(a->carried_slots, b->carried_slots);
    if (!order) order = slice_list_compare(a->reset_slots, b->reset_slots);
    if (!order) order = (a->carried_resources > b->carried_resources) - (a->carried_resources < b->carried_resources);
    return order ? order : (a->route_reset > b->route_reset) - (a->route_reset < b->route_reset);
}
struct carry_seed carry_seed_clone(const struct carry_seed *x) {
    struct carry_seed copy = *x;
    copy.boot_inits = plan_value_option_list_clone(copy.boot_inits);
    copy.report = carry_report_clone(&copy.report);
    return copy;
}
bool carry_seed_equal(const struct carry_seed *a, const struct carry_seed *b) {
    return (a->carry == b->carry || (a->carry && b->carry && terminal_carry_equal(a->carry, b->carry))) && plan_value_option_list_equal(a->boot_inits, b->boot_inits) && carry_report_equal(&a->report, &b->report);
}
int carry_seed_compare(const struct carry_seed *a, const struct carry_seed *b) {
    int order = (!a->carry || !b->carry ? !!a->carry - !!b->carry : terminal_carry_compare(a->carry, b->carry));
    if (!order) order = plan_value_option_list_compare(a->boot_inits, b->boot_inits);
    return order ? order : carry_report_compare(&a->report, &b->report);
}
struct timer_slot timer_slot_clone(const struct timer_slot *x) {
    struct timer_slot copy = *x;
    copy.gate = core_eval_step_list_clone(copy.gate);
    copy.key = core_eval_step_list_clone(copy.key);
    copy.current_key = plan_value_option_clone(copy.current_key);
    return copy;
}
bool timer_slot_equal(const struct timer_slot *a, const struct timer_slot *b) {
    return a->computed_ms == b->computed_ms && core_eval_step_list_equal(a->gate, b->gate) && core_eval_step_list_equal(a->key, b->key) && a->armed == b->armed && plan_value_option_equal(a->current_key, b->current_key) && a->next_ms == b->next_ms && a->frame_base == b->frame_base && a->frame_k == b->frame_k && a->rearmed_live == b->rearmed_live;
}
int timer_slot_compare(const struct timer_slot *a, const struct timer_slot *b) {
    int order = (a->computed_ms > b->computed_ms) - (a->computed_ms < b->computed_ms);
    if (!order) order = core_eval_step_list_compare(a->gate, b->gate);
    if (!order) order = core_eval_step_list_compare(a->key, b->key);
    if (!order) order = (a->armed > b->armed) - (a->armed < b->armed);
    if (!order) order = plan_value_option_compare(a->current_key, b->current_key);
    if (!order) order = (a->next_ms > b->next_ms) - (a->next_ms < b->next_ms);
    if (!order) order = (a->frame_base > b->frame_base) - (a->frame_base < b->frame_base);
    if (!order) order = (a->frame_k > b->frame_k) - (a->frame_k < b->frame_k);
    return order ? order : (a->rearmed_live > b->rearmed_live) - (a->rearmed_live < b->rearmed_live);
}
struct timer_update timer_update_clone(const struct timer_update *x) {
    struct timer_update copy = *x;
    copy.key = plan_value_option_clone(copy.key);
    return copy;
}
bool timer_update_equal(const struct timer_update *a, const struct timer_update *b) {
    return a->computed_ms == b->computed_ms && a->index == b->index && a->armed == b->armed && plan_value_option_equal(a->key, b->key) && a->next_ms == b->next_ms && a->frame_base == b->frame_base;
}
int timer_update_compare(const struct timer_update *a, const struct timer_update *b) {
    int order = (a->computed_ms > b->computed_ms) - (a->computed_ms < b->computed_ms);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->armed > b->armed) - (a->armed < b->armed);
    if (!order) order = plan_value_option_compare(a->key, b->key);
    if (!order) order = (a->next_ms > b->next_ms) - (a->next_ms < b->next_ms);
    return order ? order : (a->frame_base > b->frame_base) - (a->frame_base < b->frame_base);
}
struct timers_instance timers_instance_clone(const struct timers_instance *x) {
    struct timers_instance copy = *x;
    copy.slot = timer_slot_clone(&copy.slot);
    copy.context = instances_context_plan_value_clone(&copy.context);
    return copy;
}
bool timers_instance_equal(const struct timers_instance *a, const struct timers_instance *b) {
    return timer_slot_equal(&a->slot, &b->slot) && instances_context_plan_value_equal(&a->context, &b->context) && a->order == b->order && f64_option_equal(a->fired, b->fired);
}
int timers_instance_compare(const struct timers_instance *a, const struct timers_instance *b) {
    int order = timer_slot_compare(&a->slot, &b->slot);
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    return order ? order : f64_option_compare(a->fired, b->fired);
}
struct visits_edits visits_edits_clone(const struct visits_edits *x) {
    struct visits_edits copy = *x;
    copy.writes = slice_u32_plan_value_map_map_clone(copy.writes);
#if CORE_PLAN_LIST_SELECTION
    copy.opened = instances_context_plan_value_list_clone(copy.opened);
#endif
    return copy;
}
bool visits_edits_equal(const struct visits_edits *a, const struct visits_edits *b) {
    return (a->state == b->state || (a->state && b->state && state_state_equal(a->state, b->state)))
        && slice_u32_plan_value_map_map_equal(a->writes, b->writes)
        && (a->only == b->only || (a->only && b->only && instances_context_plan_value_equal(a->only, b->only)))
#if CORE_PLAN_LIST_SELECTION
        && instances_context_plan_value_list_equal(a->opened, b->opened)
#endif
        ;
}
int visits_edits_compare(const struct visits_edits *a, const struct visits_edits *b) {
    int order = 0;
    if (!order) order = (!a->state || !b->state ? !!a->state - !!b->state : state_state_compare(a->state, b->state));
    if (!order) order = slice_u32_plan_value_map_map_compare(a->writes, b->writes);
    if (!order) order = (!a->only || !b->only ? !!a->only - !!b->only : instances_context_plan_value_compare(a->only, b->only));
#if CORE_PLAN_LIST_SELECTION
    if (!order) order = instances_context_plan_value_list_compare(a->opened, b->opened);
#endif
    return order;
}
struct visits_edits_option visits_edits_option_clone(struct visits_edits_option x) {
    struct visits_edits_option copy = x;
    if (copy.some) copy.value = visits_edits_clone(&copy.value);
    return copy;
}
bool visits_edits_option_equal(struct visits_edits_option a, struct visits_edits_option b) {
    return a.some == b.some && (!a.some || visits_edits_equal(&a.value, &b.value));
}
int visits_edits_option_compare(struct visits_edits_option a, struct visits_edits_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return visits_edits_compare(&a.value, &b.value);
}
struct visits_frame visits_frame_clone(const struct visits_frame *x) {
    struct visits_frame copy = *x;
    copy.inputs = visit_inputs_row_list_clone(copy.inputs);
    copy.owners = u64_instances_context_plan_value_map_clone(copy.owners);
    copy.edits = visits_edits_option_clone(copy.edits);
    copy.entry = plan_value_clone(&copy.entry);
    copy.values = u32_plan_value_map_clone(copy.values);
    return copy;
}
bool visits_frame_equal(const struct visits_frame *a, const struct visits_frame *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && visit_inputs_row_list_equal(a->inputs, b->inputs) && a->root == b->root && u64_instances_context_plan_value_map_equal(a->owners, b->owners) && visits_edits_option_equal(a->edits, b->edits) && (a->bodies == b->bodies || (a->bodies && b->bodies && mounted_bodies_equal(a->bodies, b->bodies))) && a->run == b->run && plan_value_equal(&a->entry, &b->entry) && u32_plan_value_map_equal(a->values, b->values);
}
int visits_frame_compare(const struct visits_frame *a, const struct visits_frame *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = visit_inputs_row_list_compare(a->inputs, b->inputs);
    if (!order) order = 0;
    if (!order) order = u64_instances_context_plan_value_map_compare(a->owners, b->owners);
    if (!order) order = visits_edits_option_compare(a->edits, b->edits);
    if (!order) order = (!a->bodies || !b->bodies ? !!a->bodies - !!b->bodies : mounted_bodies_compare(a->bodies, b->bodies));
    if (!order) order = 0;
    if (!order) order = plan_value_compare(&a->entry, &b->entry);
    return order ? order : u32_plan_value_map_compare(a->values, b->values);
}
struct style_opt_outs style_opt_outs_clone(const struct style_opt_outs *x) {
    return *x;
}
bool style_opt_outs_equal(const struct style_opt_outs *a, const struct style_opt_outs *b) {
    return mounts_mounts_equal(&a->mounts, &b->mounts) && a->host == b->host && a->preview == b->preview && bool_option_equal(a->unthemed, b->unthemed);
}
int style_opt_outs_compare(const struct style_opt_outs *a, const struct style_opt_outs *b) {
    int order = mounts_mounts_compare(&a->mounts, &b->mounts);
    if (!order) order = (a->host > b->host) - (a->host < b->host);
    if (!order) order = (a->preview > b->preview) - (a->preview < b->preview);
    return order ? order : bool_option_compare(a->unthemed, b->unthemed);
}
struct style_selection_positions style_selection_positions_clone(struct style_selection_positions x) {
    return x;
}
bool style_selection_positions_equal(struct style_selection_positions a, struct style_selection_positions b) {
    return a.mask == b.mask && u32_u8_x2_pair_option_equal(a.guard, b.guard);
}
int style_selection_positions_compare(struct style_selection_positions a, struct style_selection_positions b) {
    int order = (a.mask > b.mask) - (a.mask < b.mask);
    return order ? order : u32_u8_x2_pair_option_compare(a.guard, b.guard);
}
struct offset_link offset_link_clone(const struct offset_link *x) {
    return *x;
}
bool offset_link_equal(const struct offset_link *a, const struct offset_link *b) {
    return a->covers == b->covers && a->record == b->record;
}
int offset_link_compare(const struct offset_link *a, const struct offset_link *b) {
    int order = 0;
    return order ? order : 0;
}
struct offset_bases offset_bases_clone(const struct offset_bases *x) {
    struct offset_bases copy = *x;
    copy.value = u32_bool_map_clone(copy.value);
    return copy;
}
bool offset_bases_equal(const struct offset_bases *a, const struct offset_bases *b) {
    return u32_bool_map_equal(a->value, b->value);
}
int offset_bases_compare(const struct offset_bases *a, const struct offset_bases *b) {
    return u32_bool_map_compare(a->value, b->value);
}
struct support_lower support_lower_clone(struct support_lower x) {
    return x;
}
bool support_lower_equal(struct support_lower a, struct support_lower b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SUPPORT_LOWER_PROPERTY:
        return properties_field_equal(a.property, b.property);
    case SUPPORT_LOWER_PAINT:
        return a.paint == b.paint;
    case SUPPORT_LOWER_NODE:
        return a.node == b.node;
    case SUPPORT_LOWER_STYLE:
        return style_prop_id_equal(a.style, b.style);
    case SUPPORT_LOWER_COLUMN:
        return a.column.first == b.column.first && a.column.second == b.column.second;
    default:
        return true;
    }
}
int support_lower_compare(struct support_lower a, struct support_lower b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SUPPORT_LOWER_PROPERTY: {
        return properties_field_compare(a.property, b.property);
    }
    case SUPPORT_LOWER_PAINT: {
        return (a.paint > b.paint) - (a.paint < b.paint);
    }
    case SUPPORT_LOWER_NODE: {
        return (a.node > b.node) - (a.node < b.node);
    }
    case SUPPORT_LOWER_STYLE: {
        return style_prop_id_compare(a.style, b.style);
    }
    case SUPPORT_LOWER_COLUMN: {
        int order = (a.column.first > b.column.first) - (a.column.first < b.column.first);
        return order ? order : (a.column.second > b.column.second) - (a.column.second < b.column.second);
    }
    default:
        return 0;
    }
}
struct tabs_mounted tabs_mounted_clone(const struct tabs_mounted *x) {
    struct tabs_mounted copy = *x;
    copy.reads = size_core_eval_step_list_pair_list_clone(copy.reads);
    copy.kids = size_list_clone(copy.kids);
    return copy;
}
bool tabs_mounted_equal(const struct tabs_mounted *a, const struct tabs_mounted *b) {
    return a->node == b->node && u32_option_equal(a->parent, b->parent) && a->order == b->order && size_core_eval_step_list_pair_list_equal(a->reads, b->reads) && size_list_equal(a->kids, b->kids);
}
int tabs_mounted_compare(const struct tabs_mounted *a, const struct tabs_mounted *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = size_core_eval_step_list_pair_list_compare(a->reads, b->reads);
    return order ? order : size_list_compare(a->kids, b->kids);
}
struct tabs_mounted_list tabs_mounted_list_clone(struct tabs_mounted_list x) {
    struct tabs_mounted_list copy = COPY(x);
    EACH (item, copy) *item = tabs_mounted_clone(item);
    return copy;
}
bool tabs_mounted_list_equal(struct tabs_mounted_list a, struct tabs_mounted_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tabs_mounted_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tabs_mounted_list_compare(struct tabs_mounted_list a, struct tabs_mounted_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tabs_mounted_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_tabs_facts_triple_list slice_slice_tabs_facts_triple_list_clone(struct slice_slice_tabs_facts_triple_list x) {
    struct slice_slice_tabs_facts_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_tabs_facts_triple_clone(item);
    return copy;
}
bool slice_slice_tabs_facts_triple_list_equal(struct slice_slice_tabs_facts_triple_list a, struct slice_slice_tabs_facts_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_tabs_facts_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_tabs_facts_triple_list_compare(struct slice_slice_tabs_facts_triple_list a, struct slice_slice_tabs_facts_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_tabs_facts_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_tabs_facts_triple_list_option slice_slice_tabs_facts_triple_list_option_clone(struct slice_slice_tabs_facts_triple_list_option x) {
    struct slice_slice_tabs_facts_triple_list_option copy = x;
    if (copy.some) copy.value = slice_slice_tabs_facts_triple_list_clone(copy.value);
    return copy;
}
bool slice_slice_tabs_facts_triple_list_option_equal(struct slice_slice_tabs_facts_triple_list_option a, struct slice_slice_tabs_facts_triple_list_option b) {
    return a.some == b.some && (!a.some || slice_slice_tabs_facts_triple_list_equal(a.value, b.value));
}
int slice_slice_tabs_facts_triple_list_option_compare(struct slice_slice_tabs_facts_triple_list_option a, struct slice_slice_tabs_facts_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_tabs_facts_triple_list_compare(a.value, b.value);
}
struct tabbed tabbed_clone(const struct tabbed *x) {
    struct tabbed copy = *x;
    copy.panels = u32_list_clone(copy.panels);
    copy.windows = u32_list_clone(copy.windows);
    copy.mounted = tabs_mounted_list_clone(copy.mounted);
    copy.seen = slice_slice_tabs_facts_triple_list_option_clone(copy.seen);
    return copy;
}
bool tabbed_equal(const struct tabbed *a, const struct tabbed *b) {
    return any_equal(a->forest, b->forest) && u32_list_equal(a->panels, b->panels) && u32_list_equal(a->windows, b->windows) && window_link_option_equal(a->window_link, b->window_link) && tabs_mounted_list_equal(a->mounted, b->mounted) && a->parent == b->parent && a->first == b->first && a->root == b->root && slice_slice_tabs_facts_triple_list_option_equal(a->seen, b->seen);
}
int tabbed_compare(const struct tabbed *a, const struct tabbed *b) {
    int order = any_compare(a->forest, b->forest);
    if (!order) order = u32_list_compare(a->panels, b->panels);
    if (!order) order = u32_list_compare(a->windows, b->windows);
    if (!order) order = window_link_option_compare(a->window_link, b->window_link);
    if (!order) order = tabs_mounted_list_compare(a->mounted, b->mounted);
    if (!order) order = (a->parent > b->parent) - (a->parent < b->parent);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->root > b->root) - (a->root < b->root);
    return order ? order : slice_slice_tabs_facts_triple_list_option_compare(a->seen, b->seen);
}
struct tabs_fact tabs_fact_clone(const struct tabs_fact *x) {
    return *x;
}
bool tabs_fact_equal(const struct tabs_fact *a, const struct tabs_fact *b) {
    return u32_option_equal(a->up, b->up) && a->direct == b->direct && slice_option_x5_equal(&a->strings, &b->strings) && a->selected == b->selected && slice_option_equal(a->site, b->site) && slice_option_equal(a->contents, b->contents) && a->window == b->window;
}
int tabs_fact_compare(const struct tabs_fact *a, const struct tabs_fact *b) {
    int order = u32_option_compare(a->up, b->up);
    if (!order) order = (a->direct > b->direct) - (a->direct < b->direct);
    if (!order) order = slice_option_x5_compare(&a->strings, &b->strings);
    if (!order) order = (a->selected > b->selected) - (a->selected < b->selected);
    if (!order) order = slice_option_compare(a->site, b->site);
    if (!order) order = slice_option_compare(a->contents, b->contents);
    return order ? order : (a->window > b->window) - (a->window < b->window);
}
struct tabs_facts_ref_list tabs_facts_ref_list_clone(struct tabs_facts_ref_list x) {
    struct tabs_facts_ref_list copy = COPY(x);
    return copy;
}
bool tabs_facts_ref_list_equal(struct tabs_facts_ref_list a, struct tabs_facts_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && tabs_facts_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int tabs_facts_ref_list_compare(struct tabs_facts_ref_list a, struct tabs_facts_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : tabs_facts_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_tabs_facts_ref_list_map slice_tabs_facts_ref_list_map_clone(struct slice_tabs_facts_ref_list_map x) {
    struct slice_tabs_facts_ref_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = tabs_facts_ref_list_clone(item->value);
    }
    return copy;
}
bool slice_tabs_facts_ref_list_map_equal(struct slice_tabs_facts_ref_list_map a, struct slice_tabs_facts_ref_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && tabs_facts_ref_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_tabs_facts_ref_list_map_compare(struct slice_tabs_facts_ref_list_map a, struct slice_tabs_facts_ref_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = tabs_facts_ref_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct window_facts window_facts_clone(struct window_facts x) {
    struct window_facts copy = x;
    switch (copy.kind) {
    case WINDOW_FACTS_PASS:
        copy.pass.candidates = slice_tabs_facts_ref_list_map_clone(copy.pass.candidates);
        break;
    default:
        break;
    }
    return copy;
}
bool window_facts_equal(struct window_facts a, struct window_facts b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case WINDOW_FACTS_PASS:
        return slice_tabs_facts_ref_list_map_equal(a.pass.candidates, b.pass.candidates) && (a.pass.windows == b.pass.windows || (a.pass.windows && b.pass.windows && windows_equal(a.pass.windows, b.pass.windows)));
    case WINDOW_FACTS_HOOK:
        return a.hook == b.hook;
    default:
        return true;
    }
}
int window_facts_compare(struct window_facts a, struct window_facts b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case WINDOW_FACTS_PASS: {
        int order = slice_tabs_facts_ref_list_map_compare(a.pass.candidates, b.pass.candidates);
        return order ? order : (!a.pass.windows || !b.pass.windows ? !!a.pass.windows - !!b.pass.windows : windows_compare(a.pass.windows, b.pass.windows));
    }
    case WINDOW_FACTS_HOOK: {
        return 0;
    }
    default:
        return 0;
    }
}
struct window_facts_option window_facts_option_clone(struct window_facts_option x) {
    struct window_facts_option copy = x;
    if (copy.some) copy.value = window_facts_clone(copy.value);
    return copy;
}
bool window_facts_option_equal(struct window_facts_option a, struct window_facts_option b) {
    return a.some == b.some && (!a.some || window_facts_equal(a.value, b.value));
}
int window_facts_option_compare(struct window_facts_option a, struct window_facts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return window_facts_compare(a.value, b.value);
}
struct tabs_blocks tabs_blocks_clone(const struct tabs_blocks *x) {
    struct tabs_blocks copy = *x;
    copy.top = tabs_facts_ref_list_clone(copy.top);
    copy.below = slice_tabs_facts_ref_list_map_clone(copy.below);
    copy.order = slice_list_clone(copy.order);
    copy.windows = window_facts_option_clone(copy.windows);
    return copy;
}
bool tabs_blocks_equal(const struct tabs_blocks *a, const struct tabs_blocks *b) {
    return tabs_facts_ref_list_equal(a->top, b->top) && slice_tabs_facts_ref_list_map_equal(a->below, b->below) && slice_list_equal(a->order, b->order) && window_facts_option_equal(a->windows, b->windows);
}
int tabs_blocks_compare(const struct tabs_blocks *a, const struct tabs_blocks *b) {
    int order = tabs_facts_ref_list_compare(a->top, b->top);
    if (!order) order = slice_tabs_facts_ref_list_map_compare(a->below, b->below);
    if (!order) order = slice_list_compare(a->order, b->order);
    return order ? order : window_facts_option_compare(a->windows, b->windows);
}
struct tabs_waiting tabs_waiting_clone(const struct tabs_waiting *x) {
    struct tabs_waiting copy = *x;
    copy.sites = slice_list_clone(copy.sites);
    return copy;
}
bool tabs_waiting_equal(const struct tabs_waiting *a, const struct tabs_waiting *b) {
    return (a->tabbed == b->tabbed || (a->tabbed && b->tabbed && tabbed_equal(a->tabbed, b->tabbed))) && slice_list_equal(a->sites, b->sites) && slice_list_mut_slice_list_mut_pair_option_equal(a->nested, b->nested);
}
int tabs_waiting_compare(const struct tabs_waiting *a, const struct tabs_waiting *b) {
    int order = (!a->tabbed || !b->tabbed ? !!a->tabbed - !!b->tabbed : tabbed_compare(a->tabbed, b->tabbed));
    if (!order) order = slice_list_compare(a->sites, b->sites);
    return order ? order : slice_list_mut_slice_list_mut_pair_option_compare(a->nested, b->nested);
}
struct slice_tabs_facts_map slice_tabs_facts_map_clone(struct slice_tabs_facts_map x) {
    struct slice_tabs_facts_map copy = COPY(x);
    EACH (item, copy) {
        item->value = tabs_facts_clone(&item->value);
    }
    return copy;
}
bool slice_tabs_facts_map_equal(struct slice_tabs_facts_map a, struct slice_tabs_facts_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && tabs_facts_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_tabs_facts_map_compare(struct slice_tabs_facts_map a, struct slice_tabs_facts_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = tabs_facts_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab_rows tab_rows_clone(const struct tab_rows *x) {
    struct tab_rows copy = *x;
    copy.facts = slice_tabs_facts_map_clone(copy.facts);
    copy.order = slice_list_clone(copy.order);
    copy.cells = size_set_clone(copy.cells);
    return copy;
}
bool tab_rows_equal(const struct tab_rows *a, const struct tab_rows *b) {
    return any_equal(a->rows, b->rows) && slice_tabs_facts_map_equal(a->facts, b->facts) && slice_list_equal(a->order, b->order) && size_set_equal(a->cells, b->cells) && a->passes == b->passes;
}
int tab_rows_compare(const struct tab_rows *a, const struct tab_rows *b) {
    int order = any_compare(a->rows, b->rows);
    if (!order) order = slice_tabs_facts_map_compare(a->facts, b->facts);
    if (!order) order = slice_list_compare(a->order, b->order);
    if (!order) order = size_set_compare(a->cells, b->cells);
    return order ? order : (a->passes > b->passes) - (a->passes < b->passes);
}
struct slice_tabs_facts_map_option slice_tabs_facts_map_option_clone(struct slice_tabs_facts_map_option x) {
    struct slice_tabs_facts_map_option copy = x;
    if (copy.some) copy.value = slice_tabs_facts_map_clone(copy.value);
    return copy;
}
bool slice_tabs_facts_map_option_equal(struct slice_tabs_facts_map_option a, struct slice_tabs_facts_map_option b) {
    return a.some == b.some && (!a.some || slice_tabs_facts_map_equal(a.value, b.value));
}
int slice_tabs_facts_map_option_compare(struct slice_tabs_facts_map_option a, struct slice_tabs_facts_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_tabs_facts_map_compare(a.value, b.value);
}
struct tab_patch tab_patch_clone(const struct tab_patch *x) {
    struct tab_patch copy = *x;
    copy.facts = slice_tabs_facts_map_clone(copy.facts);
    copy.retired_facts = slice_list_clone(copy.retired_facts);
    copy.replacement_facts = slice_tabs_facts_map_option_clone(copy.replacement_facts);
    copy.order = slice_list_clone(copy.order);
    copy.cells = size_set_option_clone(copy.cells);
    return copy;
}
bool tab_patch_equal(const struct tab_patch *a, const struct tab_patch *b) {
    return any_equal(a->rows, b->rows) && slice_tabs_facts_map_equal(a->facts, b->facts) && slice_list_equal(a->retired_facts, b->retired_facts) && slice_tabs_facts_map_option_equal(a->replacement_facts, b->replacement_facts) && slice_list_equal(a->order, b->order) && size_set_option_equal(a->cells, b->cells);
}
int tab_patch_compare(const struct tab_patch *a, const struct tab_patch *b) {
    int order = any_compare(a->rows, b->rows);
    if (!order) order = slice_tabs_facts_map_compare(a->facts, b->facts);
    if (!order) order = slice_list_compare(a->retired_facts, b->retired_facts);
    if (!order) order = slice_tabs_facts_map_option_compare(a->replacement_facts, b->replacement_facts);
    if (!order) order = slice_list_compare(a->order, b->order);
    return order ? order : size_set_option_compare(a->cells, b->cells);
}
struct tabs_entry tabs_entry_clone(const struct tabs_entry *x) {
    struct tabs_entry copy = *x;
    copy.kids = size_list_clone(copy.kids);
    return copy;
}
bool tabs_entry_equal(const struct tabs_entry *a, const struct tabs_entry *b) {
    return a->reset == b->reset && slice_option_x5_equal(&a->strings, &b->strings) && a->selected == b->selected && size_list_equal(a->kids, b->kids) && size_option_equal(a->parent, b->parent) && a->direct == b->direct && slice_option_equal(a->waiting, b->waiting);
}
int tabs_entry_compare(const struct tabs_entry *a, const struct tabs_entry *b) {
    int order = (a->reset > b->reset) - (a->reset < b->reset);
    if (!order) order = slice_option_x5_compare(&a->strings, &b->strings);
    if (!order) order = (a->selected > b->selected) - (a->selected < b->selected);
    if (!order) order = size_list_compare(a->kids, b->kids);
    if (!order) order = size_option_compare(a->parent, b->parent);
    if (!order) order = (a->direct > b->direct) - (a->direct < b->direct);
    return order ? order : slice_option_compare(a->waiting, b->waiting);
}
struct tabs_entry_list tabs_entry_list_clone(struct tabs_entry_list x) {
    struct tabs_entry_list copy = COPY(x);
    EACH (item, copy) *item = tabs_entry_clone(item);
    return copy;
}
bool tabs_entry_list_equal(struct tabs_entry_list a, struct tabs_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tabs_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tabs_entry_list_compare(struct tabs_entry_list a, struct tabs_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tabs_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tabs_tree tabs_tree_clone(const struct tabs_tree *x) {
    struct tabs_tree copy = *x;
    copy.value = tabs_entry_list_clone(copy.value);
    return copy;
}
bool tabs_tree_equal(const struct tabs_tree *a, const struct tabs_tree *b) {
    return tabs_entry_list_equal(a->value, b->value);
}
int tabs_tree_compare(const struct tabs_tree *a, const struct tabs_tree *b) {
    return tabs_entry_list_compare(a->value, b->value);
}
struct window_selection window_selection_clone(const struct window_selection *x) {
    return *x;
}
bool window_selection_equal(const struct window_selection *a, const struct window_selection *b) {
    return any_equal(a->program, b->program) && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && (a->windows == b->windows || (a->windows && b->windows && windows_equal(a->windows, b->windows))) && any_equal(a->kept, b->kept) && any_equal(a->patch, b->patch) && (a->outer == b->outer || (a->outer && b->outer && tabs_facts_equal(a->outer, b->outer)));
}
int window_selection_compare(const struct window_selection *a, const struct window_selection *b) {
    int order = any_compare(a->program, b->program);
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = (!a->windows || !b->windows ? !!a->windows - !!b->windows : windows_compare(a->windows, b->windows));
    if (!order) order = any_compare(a->kept, b->kept);
    if (!order) order = any_compare(a->patch, b->patch);
    return order ? order : (!a->outer || !b->outer ? !!a->outer - !!b->outer : tabs_facts_compare(a->outer, b->outer));
}
struct font_member font_member_clone(const struct font_member *x) {
    return *x;
}
bool font_member_equal(const struct font_member *a, const struct font_member *b) {
    return slice_equal(a->name, b->name) && stack_member_kind_u16_pair_option_equal(a->generic, b->generic);
}
int font_member_compare(const struct font_member *a, const struct font_member *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : stack_member_kind_u16_pair_option_compare(a->generic, b->generic);
}
struct gated_walk_tabs_waiting gated_walk_tabs_waiting_clone(const struct gated_walk_tabs_waiting *x) {
    struct gated_walk_tabs_waiting copy = *x;
    copy.writes = slice_u32_plan_value_map_map_clone(copy.writes);
    copy.list = gated_list_option_clone(copy.list);
    return copy;
}
bool gated_walk_tabs_waiting_equal(const struct gated_walk_tabs_waiting *a, const struct gated_walk_tabs_waiting *b) {
    return (a->forest == b->forest || (a->forest && b->forest && forest_equal(a->forest, b->forest))) && (a->p == b->p || (a->p && b->p && plan_equal(a->p, b->p))) && (a->previous == b->previous || (a->previous && b->previous && instances_instances_plan_value_equal(a->previous, b->previous))) && slice_u32_plan_value_map_map_equal(a->writes, b->writes) && (a->live == b->live || (a->live && b->live && instances_instances_plan_value_equal(a->live, b->live))) && (a->gate == b->gate || (a->gate && b->gate && tabs_waiting_equal(a->gate, b->gate))) && a->inside_panel == b->inside_panel && a->depth == b->depth && size_option_equal(a->first_branch, b->first_branch) && u32_option_equal(a->row_region, b->row_region) && size_option_equal(a->holder, b->holder) && size_option_equal(a->least, b->least) && gated_list_option_equal(a->list, b->list);
}
int gated_walk_tabs_waiting_compare(const struct gated_walk_tabs_waiting *a, const struct gated_walk_tabs_waiting *b) {
    int order = (!a->forest || !b->forest ? !!a->forest - !!b->forest : forest_compare(a->forest, b->forest));
    if (!order) order = (!a->p || !b->p ? !!a->p - !!b->p : plan_compare(a->p, b->p));
    if (!order) order = (!a->previous || !b->previous ? !!a->previous - !!b->previous : instances_instances_plan_value_compare(a->previous, b->previous));
    if (!order) order = slice_u32_plan_value_map_map_compare(a->writes, b->writes);
    if (!order) order = (!a->live || !b->live ? !!a->live - !!b->live : instances_instances_plan_value_compare(a->live, b->live));
    if (!order) order = (!a->gate || !b->gate ? !!a->gate - !!b->gate : tabs_waiting_compare(a->gate, b->gate));
    if (!order) order = (a->inside_panel > b->inside_panel) - (a->inside_panel < b->inside_panel);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = size_option_compare(a->first_branch, b->first_branch);
    if (!order) order = u32_option_compare(a->row_region, b->row_region);
    if (!order) order = size_option_compare(a->holder, b->holder);
    if (!order) order = size_option_compare(a->least, b->least);
    return order ? order : gated_list_option_compare(a->list, b->list);
}
struct bindings_binding_unit_destination bindings_binding_unit_destination_clone(const struct bindings_binding_unit_destination *x) {
    struct bindings_binding_unit_destination copy = *x;
    copy.target = destination_clone(&copy.target);
    copy.reads = size_set_clone(copy.reads);
    return copy;
}
bool bindings_binding_unit_destination_equal(const struct bindings_binding_unit_destination *a, const struct bindings_binding_unit_destination *b) {
    return destination_equal(&a->target, &b->target) && size_set_equal(a->reads, b->reads);
}
int bindings_binding_unit_destination_compare(const struct bindings_binding_unit_destination *a, const struct bindings_binding_unit_destination *b) {
    int order = destination_compare(&a->target, &b->target);
    return order ? order : size_set_compare(a->reads, b->reads);
}
struct slice_support_lower_option_size_u16_x4_tuple_list slice_support_lower_option_size_u16_x4_tuple_list_clone(struct slice_support_lower_option_size_u16_x4_tuple_list x) {
    struct slice_support_lower_option_size_u16_x4_tuple_list copy = COPY(x);
    return copy;
}
bool slice_support_lower_option_size_u16_x4_tuple_list_equal(struct slice_support_lower_option_size_u16_x4_tuple_list a, struct slice_support_lower_option_size_u16_x4_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_support_lower_option_size_u16_x4_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_support_lower_option_size_u16_x4_tuple_list_compare(struct slice_support_lower_option_size_u16_x4_tuple_list a, struct slice_support_lower_option_size_u16_x4_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_support_lower_option_size_u16_x4_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct key_table_slice_support_lower_option_size_u16_x4_tuple key_table_slice_support_lower_option_size_u16_x4_tuple_clone(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *x) {
    struct key_table_slice_support_lower_option_size_u16_x4_tuple copy = *x;
    copy.index = key_index_clone(&copy.index);
    copy.values = slice_support_lower_option_size_u16_x4_tuple_list_clone(copy.values);
    return copy;
}
bool key_table_slice_support_lower_option_size_u16_x4_tuple_equal(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *a, const struct key_table_slice_support_lower_option_size_u16_x4_tuple *b) {
    return key_index_equal(&a->index, &b->index) && slice_support_lower_option_size_u16_x4_tuple_list_equal(a->values, b->values);
}
int key_table_slice_support_lower_option_size_u16_x4_tuple_compare(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *a, const struct key_table_slice_support_lower_option_size_u16_x4_tuple *b) {
    int order = key_index_compare(&a->index, &b->index);
    return order ? order : slice_support_lower_option_size_u16_x4_tuple_list_compare(a->values, b->values);
}
struct slice_slice_tabs_facts_triple slice_slice_tabs_facts_triple_clone(const struct slice_slice_tabs_facts_triple *x) {
    struct slice_slice_tabs_facts_triple copy = *x;
    copy.third = tabs_facts_clone(&copy.third);
    return copy;
}
bool slice_slice_tabs_facts_triple_equal(const struct slice_slice_tabs_facts_triple *a, const struct slice_slice_tabs_facts_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && tabs_facts_equal(&a->third, &b->third);
}
int slice_slice_tabs_facts_triple_compare(const struct slice_slice_tabs_facts_triple *a, const struct slice_slice_tabs_facts_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : tabs_facts_compare(&a->third, &b->third);
}
struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple admission_host_style_unit_style_value_reader_metrics_column_option_tuple_clone(const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *x) {
    return *x;
}
bool admission_host_style_unit_style_value_reader_metrics_column_option_tuple_equal(const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *a, const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *b) {
    return a->first == b->first && style_unit_equal(&a->second, &b->second) && style_value_reader_equal(a->third, b->third) && metrics_column_option_equal(a->fourth, b->fourth);
}
int admission_host_style_unit_style_value_reader_metrics_column_option_tuple_compare(const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *a, const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = style_unit_compare(&a->second, &b->second);
    if (!order) order = style_value_reader_compare(a->third, b->third);
    return order ? order : metrics_column_option_compare(a->fourth, b->fourth);
}
struct slice_section_shared_map slice_section_shared_map_clone(struct slice_section_shared_map x) {
    struct slice_section_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool slice_section_shared_map_equal(struct slice_section_shared_map a, struct slice_section_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && section_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_section_shared_map_compare(struct slice_section_shared_map a, struct slice_section_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : section_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct section_extent_list section_extent_list_clone(struct section_extent_list x) {
    struct section_extent_list copy = COPY(x);
    return copy;
}
bool section_extent_list_equal(struct section_extent_list a, struct section_extent_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(section_extent_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int section_extent_list_compare(struct section_extent_list a, struct section_extent_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = section_extent_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct list_mounted_list list_mounted_list_clone(struct list_mounted_list x) {
    struct list_mounted_list copy = COPY(x);
    EACH (item, copy) *item = list_mounted_clone(item);
    return copy;
}
bool list_mounted_list_equal(struct list_mounted_list a, struct list_mounted_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(list_mounted_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int list_mounted_list_compare(struct list_mounted_list a, struct list_mounted_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = list_mounted_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_plan_paint_op_option_list core_plan_paint_op_option_list_clone(struct core_plan_paint_op_option_list x) {
    struct core_plan_paint_op_option_list copy = COPY(x);
    EACH (item, copy) *item = core_plan_paint_op_option_clone((*item));
    return copy;
}
bool core_plan_paint_op_option_list_equal(struct core_plan_paint_op_option_list a, struct core_plan_paint_op_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_plan_paint_op_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_plan_paint_op_option_list_compare(struct core_plan_paint_op_option_list a, struct core_plan_paint_op_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_plan_paint_op_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_plan_paint_op_option_list_option core_plan_paint_op_option_list_option_clone(struct core_plan_paint_op_option_list_option x) {
    struct core_plan_paint_op_option_list_option copy = x;
    if (copy.some) copy.value = core_plan_paint_op_option_list_clone(copy.value);
    return copy;
}
bool core_plan_paint_op_option_list_option_equal(struct core_plan_paint_op_option_list_option a, struct core_plan_paint_op_option_list_option b) {
    return a.some == b.some && (!a.some || core_plan_paint_op_option_list_equal(a.value, b.value));
}
int core_plan_paint_op_option_list_option_compare(struct core_plan_paint_op_option_list_option a, struct core_plan_paint_op_option_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_plan_paint_op_option_list_compare(a.value, b.value);
}
struct core_plan_paint_op_option_list_option_x30 core_plan_paint_op_option_list_option_x30_clone(const struct core_plan_paint_op_option_list_option_x30 *x) {
    struct core_plan_paint_op_option_list_option_x30 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = core_plan_paint_op_option_list_option_clone(copy.at[i]);
    return copy;
}
bool core_plan_paint_op_option_list_option_x30_equal(const struct core_plan_paint_op_option_list_option_x30 *a, const struct core_plan_paint_op_option_list_option_x30 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(core_plan_paint_op_option_list_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int core_plan_paint_op_option_list_option_x30_compare(const struct core_plan_paint_op_option_list_option_x30 *a, const struct core_plan_paint_op_option_list_option_x30 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = core_plan_paint_op_option_list_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct core_plan_paint_op_option core_plan_paint_op_option_clone(struct core_plan_paint_op_option x) {
    struct core_plan_paint_op_option copy = x;
    if (copy.some) copy.value = core_plan_paint_op_clone(&copy.value);
    return copy;
}
bool core_plan_paint_op_option_equal(struct core_plan_paint_op_option a, struct core_plan_paint_op_option b) {
    return a.some == b.some && (!a.some || core_plan_paint_op_equal(&a.value, &b.value));
}
int core_plan_paint_op_option_compare(struct core_plan_paint_op_option a, struct core_plan_paint_op_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_plan_paint_op_compare(&a.value, &b.value);
}
struct u8_dials_dial_pair u8_dials_dial_pair_clone(const struct u8_dials_dial_pair *x) {
    return *x;
}
bool u8_dials_dial_pair_equal(const struct u8_dials_dial_pair *a, const struct u8_dials_dial_pair *b) {
    return a->first == b->first && dials_dial_equal(&a->second, &b->second);
}
int u8_dials_dial_pair_compare(const struct u8_dials_dial_pair *a, const struct u8_dials_dial_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : dials_dial_compare(&a->second, &b->second);
}
struct u32_dials_stop_pair u32_dials_stop_pair_clone(const struct u32_dials_stop_pair *x) {
    return *x;
}
bool u32_dials_stop_pair_equal(const struct u32_dials_stop_pair *a, const struct u32_dials_stop_pair *b) {
    return a->first == b->first && dials_stop_equal(&a->second, &b->second);
}
int u32_dials_stop_pair_compare(const struct u32_dials_stop_pair *a, const struct u32_dials_stop_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : dials_stop_compare(&a->second, &b->second);
}
struct u16_paint_source_pair u16_paint_source_pair_clone(struct u16_paint_source_pair x) {
    return x;
}
bool u16_paint_source_pair_equal(struct u16_paint_source_pair a, struct u16_paint_source_pair b) {
    return a.first == b.first && paint_source_equal(a.second, b.second);
}
int u16_paint_source_pair_compare(struct u16_paint_source_pair a, struct u16_paint_source_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : paint_source_compare(a.second, b.second);
}
struct paint_source_option paint_source_option_clone(struct paint_source_option x) {
    return x;
}
bool paint_source_option_equal(struct paint_source_option a, struct paint_source_option b) {
    return a.some == b.some && (!a.some || paint_source_equal(a.value, b.value));
}
int paint_source_option_compare(struct paint_source_option a, struct paint_source_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_source_compare(a.value, b.value);
}
struct paint_inputs_option paint_inputs_option_clone(struct paint_inputs_option x) {
    struct paint_inputs_option copy = x;
    if (copy.some) copy.value = paint_inputs_clone(&copy.value);
    return copy;
}
bool paint_inputs_option_equal(struct paint_inputs_option a, struct paint_inputs_option b) {
    return a.some == b.some && (!a.some || paint_inputs_equal(&a.value, &b.value));
}
int paint_inputs_option_compare(struct paint_inputs_option a, struct paint_inputs_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_inputs_compare(&a.value, &b.value);
}
struct size_moded_box_pair size_moded_box_pair_clone(const struct size_moded_box_pair *x) {
    struct size_moded_box_pair copy = *x;
    copy.second = copy.second ? BOX(moded_clone(copy.second)) : nullptr;
    return copy;
}
bool size_moded_box_pair_equal(const struct size_moded_box_pair *a, const struct size_moded_box_pair *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && moded_equal(a->second, b->second)));
}
int size_moded_box_pair_compare(const struct size_moded_box_pair *a, const struct size_moded_box_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : moded_compare(a->second, b->second));
}
struct size_geometry_entry_pair size_geometry_entry_pair_clone(const struct size_geometry_entry_pair *x) {
    struct size_geometry_entry_pair copy = *x;
    copy.second = geometry_entry_clone(&copy.second);
    return copy;
}
bool size_geometry_entry_pair_equal(const struct size_geometry_entry_pair *a, const struct size_geometry_entry_pair *b) {
    return a->first == b->first && geometry_entry_equal(&a->second, &b->second);
}
int size_geometry_entry_pair_compare(const struct size_geometry_entry_pair *a, const struct size_geometry_entry_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : geometry_entry_compare(&a->second, &b->second);
}
struct atom_room_option atom_room_option_clone(struct atom_room_option x) {
    return x;
}
bool atom_room_option_equal(struct atom_room_option a, struct atom_room_option b) {
    return a.some == b.some && (!a.some || atom_room_equal(&a.value, &b.value));
}
int atom_room_option_compare(struct atom_room_option a, struct atom_room_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return atom_room_compare(&a.value, &b.value);
}
struct atom_paint_option atom_paint_option_clone(struct atom_paint_option x) {
    return x;
}
bool atom_paint_option_equal(struct atom_paint_option a, struct atom_paint_option b) {
    return a.some == b.some && (!a.some || atom_paint_equal(&a.value, &b.value));
}
int atom_paint_option_compare(struct atom_paint_option a, struct atom_paint_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return atom_paint_compare(&a.value, &b.value);
}
struct derived_option derived_option_clone(struct derived_option x) {
    return x;
}
bool derived_option_equal(struct derived_option a, struct derived_option b) {
    return a.some == b.some && (!a.some || derived_equal(a.value, b.value));
}
int derived_option_compare(struct derived_option a, struct derived_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return derived_compare(a.value, b.value);
}
struct slot_id_live_time_interval_map slot_id_live_time_interval_map_clone(struct slot_id_live_time_interval_map x) {
    struct slot_id_live_time_interval_map copy = COPY(x);
    return copy;
}
bool slot_id_live_time_interval_map_equal(struct slot_id_live_time_interval_map a, struct slot_id_live_time_interval_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && live_time_interval_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_live_time_interval_map_compare(struct slot_id_live_time_interval_map a, struct slot_id_live_time_interval_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = live_time_interval_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct guard_writes_option guard_writes_option_clone(struct guard_writes_option x) {
    struct guard_writes_option copy = x;
    if (copy.some) copy.value = guard_writes_clone(&copy.value);
    return copy;
}
bool guard_writes_option_equal(struct guard_writes_option a, struct guard_writes_option b) {
    return a.some == b.some && (!a.some || guard_writes_equal(&a.value, &b.value));
}
int guard_writes_option_compare(struct guard_writes_option a, struct guard_writes_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return guard_writes_compare(&a.value, &b.value);
}
struct pane_style_state_option pane_style_state_option_clone(struct pane_style_state_option x) {
    struct pane_style_state_option copy = x;
    if (copy.some) copy.value = pane_style_state_clone(&copy.value);
    return copy;
}
bool pane_style_state_option_equal(struct pane_style_state_option a, struct pane_style_state_option b) {
    return a.some == b.some && (!a.some || pane_style_state_equal(&a.value, &b.value));
}
int pane_style_state_option_compare(struct pane_style_state_option a, struct pane_style_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pane_style_state_compare(&a.value, &b.value);
}
struct u32_presentation_presentation_pair_list u32_presentation_presentation_pair_list_clone(struct u32_presentation_presentation_pair_list x) {
    struct u32_presentation_presentation_pair_list copy = COPY(x);
    return copy;
}
bool u32_presentation_presentation_pair_list_equal(struct u32_presentation_presentation_pair_list a, struct u32_presentation_presentation_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_presentation_presentation_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_presentation_presentation_pair_list_compare(struct u32_presentation_presentation_pair_list a, struct u32_presentation_presentation_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_presentation_presentation_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_presentation_presentation_pair u32_presentation_presentation_pair_clone(const struct u32_presentation_presentation_pair *x) {
    return *x;
}
bool u32_presentation_presentation_pair_equal(const struct u32_presentation_presentation_pair *a, const struct u32_presentation_presentation_pair *b) {
    return a->first == b->first && presentation_presentation_equal(&a->second, &b->second);
}
int u32_presentation_presentation_pair_compare(const struct u32_presentation_presentation_pair *a, const struct u32_presentation_presentation_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : presentation_presentation_compare(&a->second, &b->second);
}
struct computed_mounted_option computed_mounted_option_clone(struct computed_mounted_option x) {
    return x;
}
bool computed_mounted_option_equal(struct computed_mounted_option a, struct computed_mounted_option b) {
    return a.some == b.some && (!a.some || computed_mounted_equal(a.value, b.value));
}
int computed_mounted_option_compare(struct computed_mounted_option a, struct computed_mounted_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return computed_mounted_compare(a.value, b.value);
}
struct u32_x2_accent_use_pair u32_x2_accent_use_pair_clone(const struct u32_x2_accent_use_pair *x) {
    return *x;
}
bool u32_x2_accent_use_pair_equal(const struct u32_x2_accent_use_pair *a, const struct u32_x2_accent_use_pair *b) {
    return u32_x2_equal(&a->first, &b->first) && accent_use_equal(a->second, b->second);
}
int u32_x2_accent_use_pair_compare(const struct u32_x2_accent_use_pair *a, const struct u32_x2_accent_use_pair *b) {
    int order = u32_x2_compare(&a->first, &b->first);
    return order ? order : accent_use_compare(a->second, b->second);
}
struct u32_x2_accent_use_pair_option u32_x2_accent_use_pair_option_clone(struct u32_x2_accent_use_pair_option x) {
    return x;
}
bool u32_x2_accent_use_pair_option_equal(struct u32_x2_accent_use_pair_option a, struct u32_x2_accent_use_pair_option b) {
    return a.some == b.some && (!a.some || u32_x2_accent_use_pair_equal(&a.value, &b.value));
}
int u32_x2_accent_use_pair_option_compare(struct u32_x2_accent_use_pair_option a, struct u32_x2_accent_use_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x2_accent_use_pair_compare(&a.value, &b.value);
}
struct style_unit_ref_style_value_reader_metrics_column_option_triple style_unit_ref_style_value_reader_metrics_column_option_triple_clone(const struct style_unit_ref_style_value_reader_metrics_column_option_triple *x) {
    return *x;
}
bool style_unit_ref_style_value_reader_metrics_column_option_triple_equal(const struct style_unit_ref_style_value_reader_metrics_column_option_triple *a, const struct style_unit_ref_style_value_reader_metrics_column_option_triple *b) {
    return (a->first == b->first || (a->first && b->first && style_unit_equal(a->first, b->first))) && style_value_reader_equal(a->second, b->second) && metrics_column_option_equal(a->third, b->third);
}
int style_unit_ref_style_value_reader_metrics_column_option_triple_compare(const struct style_unit_ref_style_value_reader_metrics_column_option_triple *a, const struct style_unit_ref_style_value_reader_metrics_column_option_triple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : style_unit_compare(a->first, b->first));
    if (!order) order = style_value_reader_compare(a->second, b->second);
    return order ? order : metrics_column_option_compare(a->third, b->third);
}
struct style_unit_ref_style_value_reader_metrics_column_option_triple_option style_unit_ref_style_value_reader_metrics_column_option_triple_option_clone(struct style_unit_ref_style_value_reader_metrics_column_option_triple_option x) {
    return x;
}
bool style_unit_ref_style_value_reader_metrics_column_option_triple_option_equal(struct style_unit_ref_style_value_reader_metrics_column_option_triple_option a, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option b) {
    return a.some == b.some && (!a.some || style_unit_ref_style_value_reader_metrics_column_option_triple_equal(&a.value, &b.value));
}
int style_unit_ref_style_value_reader_metrics_column_option_triple_option_compare(struct style_unit_ref_style_value_reader_metrics_column_option_triple_option a, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_unit_ref_style_value_reader_metrics_column_option_triple_compare(&a.value, &b.value);
}
struct u32_section_space_pair u32_section_space_pair_clone(const struct u32_section_space_pair *x) {
    return *x;
}
bool u32_section_space_pair_equal(const struct u32_section_space_pair *a, const struct u32_section_space_pair *b) {
    return a->first == b->first && section_space_equal(a->second, b->second);
}
int u32_section_space_pair_compare(const struct u32_section_space_pair *a, const struct u32_section_space_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : section_space_compare(a->second, b->second);
}
struct rows_kept_option rows_kept_option_clone(struct rows_kept_option x) {
    struct rows_kept_option copy = x;
    if (copy.some) copy.value = rows_kept_clone(&copy.value);
    return copy;
}
bool rows_kept_option_equal(struct rows_kept_option a, struct rows_kept_option b) {
    return a.some == b.some && (!a.some || rows_kept_equal(&a.value, &b.value));
}
int rows_kept_option_compare(struct rows_kept_option a, struct rows_kept_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rows_kept_compare(&a.value, &b.value);
}
struct slice_rows_kept_option_pair slice_rows_kept_option_pair_clone(const struct slice_rows_kept_option_pair *x) {
    struct slice_rows_kept_option_pair copy = *x;
    copy.second = rows_kept_option_clone(copy.second);
    return copy;
}
bool slice_rows_kept_option_pair_equal(const struct slice_rows_kept_option_pair *a, const struct slice_rows_kept_option_pair *b) {
    return slice_equal(a->first, b->first) && rows_kept_option_equal(a->second, b->second);
}
int slice_rows_kept_option_pair_compare(const struct slice_rows_kept_option_pair *a, const struct slice_rows_kept_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : rows_kept_option_compare(a->second, b->second);
}
struct slice_size_rows_patch_triple slice_size_rows_patch_triple_clone(const struct slice_size_rows_patch_triple *x) {
    struct slice_size_rows_patch_triple copy = *x;
    copy.third = rows_patch_clone(&copy.third);
    return copy;
}
bool slice_size_rows_patch_triple_equal(const struct slice_size_rows_patch_triple *a, const struct slice_size_rows_patch_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && rows_patch_equal(&a->third, &b->third);
}
int slice_size_rows_patch_triple_compare(const struct slice_size_rows_patch_triple *a, const struct slice_size_rows_patch_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : rows_patch_compare(&a->third, &b->third);
}
struct root_font_option root_font_option_clone(struct root_font_option x) {
    struct root_font_option copy = x;
    if (copy.some) copy.value = root_font_clone(&copy.value);
    return copy;
}
bool root_font_option_equal(struct root_font_option a, struct root_font_option b) {
    return a.some == b.some && (!a.some || root_font_equal(&a.value, &b.value));
}
int root_font_option_compare(struct root_font_option a, struct root_font_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return root_font_compare(&a.value, &b.value);
}
struct state_state_root_font_option_pair state_state_root_font_option_pair_clone(const struct state_state_root_font_option_pair *x) {
    struct state_state_root_font_option_pair copy = *x;
    copy.first = state_state_clone(&copy.first);
    copy.second = root_font_option_clone(copy.second);
    return copy;
}
bool state_state_root_font_option_pair_equal(const struct state_state_root_font_option_pair *a, const struct state_state_root_font_option_pair *b) {
    return state_state_equal(&a->first, &b->first) && root_font_option_equal(a->second, b->second);
}
int state_state_root_font_option_pair_compare(const struct state_state_root_font_option_pair *a, const struct state_state_root_font_option_pair *b) {
    int order = state_state_compare(&a->first, &b->first);
    return order ? order : root_font_option_compare(a->second, b->second);
}
struct region_change_option_forest_changes_pair region_change_option_forest_changes_pair_clone(const struct region_change_option_forest_changes_pair *x) {
    struct region_change_option_forest_changes_pair copy = *x;
    copy.first = region_change_option_clone(copy.first);
    copy.second = forest_changes_clone(&copy.second);
    return copy;
}
bool region_change_option_forest_changes_pair_equal(const struct region_change_option_forest_changes_pair *a, const struct region_change_option_forest_changes_pair *b) {
    return region_change_option_equal(a->first, b->first) && forest_changes_equal(&a->second, &b->second);
}
int region_change_option_forest_changes_pair_compare(const struct region_change_option_forest_changes_pair *a, const struct region_change_option_forest_changes_pair *b) {
    int order = region_change_option_compare(a->first, b->first);
    return order ? order : forest_changes_compare(&a->second, &b->second);
}
struct slot_id_list_patch_pair slot_id_list_patch_pair_clone(const struct slot_id_list_patch_pair *x) {
    struct slot_id_list_patch_pair copy = *x;
    copy.second = list_patch_clone(&copy.second);
    return copy;
}
bool slot_id_list_patch_pair_equal(const struct slot_id_list_patch_pair *a, const struct slot_id_list_patch_pair *b) {
    return slot_id_equal(a->first, b->first) && list_patch_equal(&a->second, &b->second);
}
int slot_id_list_patch_pair_compare(const struct slot_id_list_patch_pair *a, const struct slot_id_list_patch_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : list_patch_compare(&a->second, &b->second);
}
struct windows_forest_landing_pair windows_forest_landing_pair_clone(const struct windows_forest_landing_pair *x) {
    struct windows_forest_landing_pair copy = *x;
    copy.first = windows_clone(&copy.first);
    copy.second = forest_landing_clone(&copy.second);
    return copy;
}
bool windows_forest_landing_pair_equal(const struct windows_forest_landing_pair *a, const struct windows_forest_landing_pair *b) {
    return windows_equal(&a->first, &b->first) && forest_landing_equal(&a->second, &b->second);
}
int windows_forest_landing_pair_compare(const struct windows_forest_landing_pair *a, const struct windows_forest_landing_pair *b) {
    int order = windows_compare(&a->first, &b->first);
    return order ? order : forest_landing_compare(&a->second, &b->second);
}
struct rendered_child_option rendered_child_option_clone(struct rendered_child_option x) {
    struct rendered_child_option copy = x;
    if (copy.some) copy.value = rendered_child_clone(&copy.value);
    return copy;
}
bool rendered_child_option_equal(struct rendered_child_option a, struct rendered_child_option b) {
    return a.some == b.some && (!a.some || rendered_child_equal(&a.value, &b.value));
}
int rendered_child_option_compare(struct rendered_child_option a, struct rendered_child_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rendered_child_compare(&a.value, &b.value);
}
struct core_plan_list_child_size_option_rendered_child_option_triple core_plan_list_child_size_option_rendered_child_option_triple_clone(const struct core_plan_list_child_size_option_rendered_child_option_triple *x) {
    struct core_plan_list_child_size_option_rendered_child_option_triple copy = *x;
    copy.third = rendered_child_option_clone(copy.third);
    return copy;
}
bool core_plan_list_child_size_option_rendered_child_option_triple_equal(const struct core_plan_list_child_size_option_rendered_child_option_triple *a, const struct core_plan_list_child_size_option_rendered_child_option_triple *b) {
    return core_plan_list_child_equal(a->first, b->first) && size_option_equal(a->second, b->second) && rendered_child_option_equal(a->third, b->third);
}
int core_plan_list_child_size_option_rendered_child_option_triple_compare(const struct core_plan_list_child_size_option_rendered_child_option_triple *a, const struct core_plan_list_child_size_option_rendered_child_option_triple *b) {
    int order = core_plan_list_child_compare(a->first, b->first);
    if (!order) order = size_option_compare(a->second, b->second);
    return order ? order : rendered_child_option_compare(a->third, b->third);
}
struct computed_declaration_option_slice_list_pair computed_declaration_option_slice_list_pair_clone(const struct computed_declaration_option_slice_list_pair *x) {
    struct computed_declaration_option_slice_list_pair copy = *x;
    copy.first = computed_declaration_option_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool computed_declaration_option_slice_list_pair_equal(const struct computed_declaration_option_slice_list_pair *a, const struct computed_declaration_option_slice_list_pair *b) {
    return computed_declaration_option_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int computed_declaration_option_slice_list_pair_compare(const struct computed_declaration_option_slice_list_pair *a, const struct computed_declaration_option_slice_list_pair *b) {
    int order = computed_declaration_option_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct native_tables_option native_tables_option_clone(struct native_tables_option x) {
    return x;
}
bool native_tables_option_equal(struct native_tables_option a, struct native_tables_option b) {
    return a.some == b.some && (!a.some || native_tables_equal(&a.value, &b.value));
}
int native_tables_option_compare(struct native_tables_option a, struct native_tables_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return native_tables_compare(&a.value, &b.value);
}
struct slice_tabs_facts_ref_list_pair_list slice_tabs_facts_ref_list_pair_list_clone(struct slice_tabs_facts_ref_list_pair_list x) {
    struct slice_tabs_facts_ref_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_tabs_facts_ref_list_pair_clone(item);
    return copy;
}
bool slice_tabs_facts_ref_list_pair_list_equal(struct slice_tabs_facts_ref_list_pair_list a, struct slice_tabs_facts_ref_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_tabs_facts_ref_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_tabs_facts_ref_list_pair_list_compare(struct slice_tabs_facts_ref_list_pair_list a, struct slice_tabs_facts_ref_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_tabs_facts_ref_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_tabs_facts_ref_list_pair slice_tabs_facts_ref_list_pair_clone(const struct slice_tabs_facts_ref_list_pair *x) {
    struct slice_tabs_facts_ref_list_pair copy = *x;
    copy.second = tabs_facts_ref_list_clone(copy.second);
    return copy;
}
bool slice_tabs_facts_ref_list_pair_equal(const struct slice_tabs_facts_ref_list_pair *a, const struct slice_tabs_facts_ref_list_pair *b) {
    return slice_equal(a->first, b->first) && tabs_facts_ref_list_equal(a->second, b->second);
}
int slice_tabs_facts_ref_list_pair_compare(const struct slice_tabs_facts_ref_list_pair *a, const struct slice_tabs_facts_ref_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : tabs_facts_ref_list_compare(a->second, b->second);
}
struct slice_forest_pending_pair_list slice_forest_pending_pair_list_clone(struct slice_forest_pending_pair_list x) {
    struct slice_forest_pending_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_forest_pending_pair_clone(item);
    return copy;
}
bool slice_forest_pending_pair_list_equal(struct slice_forest_pending_pair_list a, struct slice_forest_pending_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_forest_pending_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_forest_pending_pair_list_compare(struct slice_forest_pending_pair_list a, struct slice_forest_pending_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_forest_pending_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_forest_pending_pair slice_forest_pending_pair_clone(const struct slice_forest_pending_pair *x) {
    struct slice_forest_pending_pair copy = *x;
    copy.second = forest_pending_clone(&copy.second);
    return copy;
}
bool slice_forest_pending_pair_equal(const struct slice_forest_pending_pair *a, const struct slice_forest_pending_pair *b) {
    return slice_equal(a->first, b->first) && forest_pending_equal(&a->second, &b->second);
}
int slice_forest_pending_pair_compare(const struct slice_forest_pending_pair *a, const struct slice_forest_pending_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : forest_pending_compare(&a->second, &b->second);
}
struct state_prepared_u32_list_pair state_prepared_u32_list_pair_clone(const struct state_prepared_u32_list_pair *x) {
    struct state_prepared_u32_list_pair copy = *x;
    copy.first = state_prepared_clone(&copy.first);
    copy.second = u32_list_clone(copy.second);
    return copy;
}
bool state_prepared_u32_list_pair_equal(const struct state_prepared_u32_list_pair *a, const struct state_prepared_u32_list_pair *b) {
    return state_prepared_equal(&a->first, &b->first) && u32_list_equal(a->second, b->second);
}
int state_prepared_u32_list_pair_compare(const struct state_prepared_u32_list_pair *a, const struct state_prepared_u32_list_pair *b) {
    int order = state_prepared_compare(&a->first, &b->first);
    return order ? order : u32_list_compare(a->second, b->second);
}
struct any_box_live_times_box_pair any_box_live_times_box_pair_clone(const struct any_box_live_times_box_pair *x) {
    struct any_box_live_times_box_pair copy = *x;
    copy.first = copy.first ? BOX(*copy.first) : nullptr;
    copy.second = copy.second ? BOX(live_times_clone(copy.second)) : nullptr;
    return copy;
}
bool any_box_live_times_box_pair_equal(const struct any_box_live_times_box_pair *a, const struct any_box_live_times_box_pair *b) {
    return (a->first == b->first || (a->first && b->first && any_equal((*a->first), (*b->first)))) && (a->second == b->second || (a->second && b->second && live_times_equal(a->second, b->second)));
}
int any_box_live_times_box_pair_compare(const struct any_box_live_times_box_pair *a, const struct any_box_live_times_box_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : any_compare((*a->first), (*b->first)));
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : live_times_compare(a->second, b->second));
}
struct live_times_bool_pair live_times_bool_pair_clone(const struct live_times_bool_pair *x) {
    struct live_times_bool_pair copy = *x;
    copy.first = live_times_clone(&copy.first);
    return copy;
}
bool live_times_bool_pair_equal(const struct live_times_bool_pair *a, const struct live_times_bool_pair *b) {
    return live_times_equal(&a->first, &b->first) && a->second == b->second;
}
int live_times_bool_pair_compare(const struct live_times_bool_pair *a, const struct live_times_bool_pair *b) {
    int order = live_times_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct feedback_change_window_feedback_slice_list_triple feedback_change_window_feedback_slice_list_triple_clone(const struct feedback_change_window_feedback_slice_list_triple *x) {
    struct feedback_change_window_feedback_slice_list_triple copy = *x;
    copy.first = feedback_change_clone(&copy.first);
    copy.third = slice_list_clone(copy.third);
    return copy;
}
bool feedback_change_window_feedback_slice_list_triple_equal(const struct feedback_change_window_feedback_slice_list_triple *a, const struct feedback_change_window_feedback_slice_list_triple *b) {
    return feedback_change_equal(&a->first, &b->first) && window_feedback_equal(&a->second, &b->second) && slice_list_equal(a->third, b->third);
}
int feedback_change_window_feedback_slice_list_triple_compare(const struct feedback_change_window_feedback_slice_list_triple *a, const struct feedback_change_window_feedback_slice_list_triple *b) {
    int order = feedback_change_compare(&a->first, &b->first);
    if (!order) order = window_feedback_compare(&a->second, &b->second);
    return order ? order : slice_list_compare(a->third, b->third);
}
struct support_lower_option support_lower_option_clone(struct support_lower_option x) {
    return x;
}
bool support_lower_option_equal(struct support_lower_option a, struct support_lower_option b) {
    return a.some == b.some && (!a.some || support_lower_equal(a.value, b.value));
}
int support_lower_option_compare(struct support_lower_option a, struct support_lower_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return support_lower_compare(a.value, b.value);
}
struct slice_support_lower_option_size_u16_x4_tuple slice_support_lower_option_size_u16_x4_tuple_clone(const struct slice_support_lower_option_size_u16_x4_tuple *x) {
    return *x;
}
bool slice_support_lower_option_size_u16_x4_tuple_equal(const struct slice_support_lower_option_size_u16_x4_tuple *a, const struct slice_support_lower_option_size_u16_x4_tuple *b) {
    return slice_equal(a->first, b->first) && support_lower_option_equal(a->second, b->second) && a->third == b->third && u16_x4_equal(&a->fourth, &b->fourth);
}
int slice_support_lower_option_size_u16_x4_tuple_compare(const struct slice_support_lower_option_size_u16_x4_tuple *a, const struct slice_support_lower_option_size_u16_x4_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = support_lower_option_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : u16_x4_compare(&a->fourth, &b->fourth);
}
struct lift_background_option lift_background_option_clone(struct lift_background_option x) {
    return x;
}
bool lift_background_option_equal(struct lift_background_option a, struct lift_background_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int lift_background_option_compare(struct lift_background_option a, struct lift_background_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct slot_id_live_node_ref_pair slot_id_live_node_ref_pair_clone(struct slot_id_live_node_ref_pair x) {
    return x;
}
bool slot_id_live_node_ref_pair_equal(struct slot_id_live_node_ref_pair a, struct slot_id_live_node_ref_pair b) {
    return slot_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && live_node_equal(a.second, b.second)));
}
int slot_id_live_node_ref_pair_compare(struct slot_id_live_node_ref_pair a, struct slot_id_live_node_ref_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : live_node_compare(a.second, b.second));
}
struct slot_id_live_node_ref_pair_option slot_id_live_node_ref_pair_option_clone(struct slot_id_live_node_ref_pair_option x) {
    return x;
}
bool slot_id_live_node_ref_pair_option_equal(struct slot_id_live_node_ref_pair_option a, struct slot_id_live_node_ref_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_live_node_ref_pair_equal(a.value, b.value));
}
int slot_id_live_node_ref_pair_option_compare(struct slot_id_live_node_ref_pair_option a, struct slot_id_live_node_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_live_node_ref_pair_compare(a.value, b.value);
}
struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list_clone(struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list x) {
    struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list copy = COPY(x);
    EACH (item, copy) *item = properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_clone(item);
    return copy;
}
bool properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list_equal(struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list a, struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list_compare(struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list a, struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_clone(const struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple *x) {
    struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple copy = *x;
    copy.second = plan_value_option_clone(copy.second);
    copy.third = core_eval_step_list_option_clone(copy.third);
    copy.fourth = size_set_clone(copy.fourth);
    return copy;
}
bool properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_equal(const struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple *a, const struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple *b) {
    return properties_field_equal(a->first, b->first) && plan_value_option_equal(a->second, b->second) && core_eval_step_list_option_equal(a->third, b->third) && size_set_equal(a->fourth, b->fourth) && a->fifth == b->fifth && a->sixth == b->sixth;
}
int properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_compare(const struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple *a, const struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple *b) {
    int order = properties_field_compare(a->first, b->first);
    if (!order) order = plan_value_option_compare(a->second, b->second);
    if (!order) order = core_eval_step_list_option_compare(a->third, b->third);
    if (!order) order = size_set_compare(a->fourth, b->fourth);
    if (!order) order = 0;
    return order ? order : (a->sixth > b->sixth) - (a->sixth < b->sixth);
}
struct u64_forest_window_shared_pair_list u64_forest_window_shared_pair_list_clone(struct u64_forest_window_shared_pair_list x) {
    struct u64_forest_window_shared_pair_list copy = COPY(x);
    EACH (item, copy) *item = u64_forest_window_shared_pair_clone((*item));
    return copy;
}
bool u64_forest_window_shared_pair_list_equal(struct u64_forest_window_shared_pair_list a, struct u64_forest_window_shared_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_forest_window_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_forest_window_shared_pair_list_compare(struct u64_forest_window_shared_pair_list a, struct u64_forest_window_shared_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_forest_window_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_forest_window_shared_pair u64_forest_window_shared_pair_clone(struct u64_forest_window_shared_pair x) {
    struct u64_forest_window_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool u64_forest_window_shared_pair_equal(struct u64_forest_window_shared_pair a, struct u64_forest_window_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && forest_window_equal(a.second, b.second)));
}
int u64_forest_window_shared_pair_compare(struct u64_forest_window_shared_pair a, struct u64_forest_window_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : forest_window_compare(a.second, b.second));
}
struct size_size_section_triple size_size_section_triple_clone(const struct size_size_section_triple *x) {
    struct size_size_section_triple copy = *x;
    copy.third = section_clone(&copy.third);
    return copy;
}
bool size_size_section_triple_equal(const struct size_size_section_triple *a, const struct size_size_section_triple *b) {
    return a->first == b->first && a->second == b->second && section_equal(&a->third, &b->third);
}
int size_size_section_triple_compare(const struct size_size_section_triple *a, const struct size_size_section_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : section_compare(&a->third, &b->third);
}
struct size_size_section_triple_option size_size_section_triple_option_clone(struct size_size_section_triple_option x) {
    struct size_size_section_triple_option copy = x;
    if (copy.some) copy.value = size_size_section_triple_clone(&copy.value);
    return copy;
}
bool size_size_section_triple_option_equal(struct size_size_section_triple_option a, struct size_size_section_triple_option b) {
    return a.some == b.some && (!a.some || size_size_section_triple_equal(&a.value, &b.value));
}
int size_size_section_triple_option_compare(struct size_size_section_triple_option a, struct size_size_section_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_section_triple_compare(&a.value, &b.value);
}
struct forest_window_core_tree_node_plan_value_list_pair forest_window_core_tree_node_plan_value_list_pair_clone(const struct forest_window_core_tree_node_plan_value_list_pair *x) {
    struct forest_window_core_tree_node_plan_value_list_pair copy = *x;
    copy.first = forest_window_clone(&copy.first);
    copy.second = core_tree_node_plan_value_list_clone(copy.second);
    return copy;
}
bool forest_window_core_tree_node_plan_value_list_pair_equal(const struct forest_window_core_tree_node_plan_value_list_pair *a, const struct forest_window_core_tree_node_plan_value_list_pair *b) {
    return forest_window_equal(&a->first, &b->first) && core_tree_node_plan_value_list_equal(a->second, b->second);
}
int forest_window_core_tree_node_plan_value_list_pair_compare(const struct forest_window_core_tree_node_plan_value_list_pair *a, const struct forest_window_core_tree_node_plan_value_list_pair *b) {
    int order = forest_window_compare(&a->first, &b->first);
    return order ? order : core_tree_node_plan_value_list_compare(a->second, b->second);
}
struct panel_command_list panel_command_list_clone(struct panel_command_list x) {
    struct panel_command_list copy = COPY(x);
    return copy;
}
bool panel_command_list_equal(struct panel_command_list a, struct panel_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(panel_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int panel_command_list_compare(struct panel_command_list a, struct panel_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = panel_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct panel_command_list_option panel_command_list_option_clone(struct panel_command_list_option x) {
    struct panel_command_list_option copy = x;
    if (copy.some) copy.value = panel_command_list_clone(copy.value);
    return copy;
}
bool panel_command_list_option_equal(struct panel_command_list_option a, struct panel_command_list_option b) {
    return a.some == b.some && (!a.some || panel_command_list_equal(a.value, b.value));
}
int panel_command_list_option_compare(struct panel_command_list_option a, struct panel_command_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return panel_command_list_compare(a.value, b.value);
}
struct angles_option angles_option_clone(struct angles_option x) {
    return x;
}
bool angles_option_equal(struct angles_option a, struct angles_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int angles_option_compare(struct angles_option a, struct angles_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct presentation_presentation_option presentation_presentation_option_clone(struct presentation_presentation_option x) {
    return x;
}
bool presentation_presentation_option_equal(struct presentation_presentation_option a, struct presentation_presentation_option b) {
    return a.some == b.some && (!a.some || presentation_presentation_equal(&a.value, &b.value));
}
int presentation_presentation_option_compare(struct presentation_presentation_option a, struct presentation_presentation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return presentation_presentation_compare(&a.value, &b.value);
}
struct dataset_key_option dataset_key_option_clone(struct dataset_key_option x) {
    return x;
}
bool dataset_key_option_equal(struct dataset_key_option a, struct dataset_key_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int dataset_key_option_compare(struct dataset_key_option a, struct dataset_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct admission_site_option admission_site_option_clone(struct admission_site_option x) {
    return x;
}
bool admission_site_option_equal(struct admission_site_option a, struct admission_site_option b) {
    return a.some == b.some && (!a.some || admission_site_equal(a.value, b.value));
}
int admission_site_option_compare(struct admission_site_option a, struct admission_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return admission_site_compare(a.value, b.value);
}
struct legacy_rgba8_option legacy_rgba8_option_clone(struct legacy_rgba8_option x) {
    return x;
}
bool legacy_rgba8_option_equal(struct legacy_rgba8_option a, struct legacy_rgba8_option b) {
    return a.some == b.some && (!a.some || legacy_rgba8_equal(a.value, b.value));
}
int legacy_rgba8_option_compare(struct legacy_rgba8_option a, struct legacy_rgba8_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return legacy_rgba8_compare(a.value, b.value);
}
struct arg_option arg_option_clone(struct arg_option x) {
    return x;
}
bool arg_option_equal(struct arg_option a, struct arg_option b) {
    return a.some == b.some && (!a.some || arg_equal(a.value, b.value));
}
int arg_option_compare(struct arg_option a, struct arg_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return arg_compare(a.value, b.value);
}
struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_clone(const struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple *x) {
    return *x;
}
bool legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_equal(const struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple *a, const struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple *b) {
    return legacy_rgba8_equal(a->first, b->first) && f64_x3_equal(&a->second, &b->second) && bool_x4_equal(&a->third, &b->third) && a->fourth == b->fourth;
}
int legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_compare(const struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple *a, const struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple *b) {
    int order = legacy_rgba8_compare(a->first, b->first);
    if (!order) order = f64_x3_compare(&a->second, &b->second);
    if (!order) order = bool_x4_compare(&a->third, &b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option_clone(struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option x) {
    return x;
}
bool legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option_equal(struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option a, struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option b) {
    return a.some == b.some && (!a.some || legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_equal(&a.value, &b.value));
}
int legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option_compare(struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option a, struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_compare(&a.value, &b.value);
}
struct alternatives_option alternatives_option_clone(struct alternatives_option x) {
    struct alternatives_option copy = x;
    if (copy.some) copy.value = alternatives_clone(&copy.value);
    return copy;
}
bool alternatives_option_equal(struct alternatives_option a, struct alternatives_option b) {
    return a.some == b.some && (!a.some || alternatives_equal(&a.value, &b.value));
}
int alternatives_option_compare(struct alternatives_option a, struct alternatives_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return alternatives_compare(&a.value, &b.value);
}
struct plan_value_computed_declaration_pair_list plan_value_computed_declaration_pair_list_clone(struct plan_value_computed_declaration_pair_list x) {
    struct plan_value_computed_declaration_pair_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_computed_declaration_pair_clone(item);
    return copy;
}
bool plan_value_computed_declaration_pair_list_equal(struct plan_value_computed_declaration_pair_list a, struct plan_value_computed_declaration_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_computed_declaration_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plan_value_computed_declaration_pair_list_compare(struct plan_value_computed_declaration_pair_list a, struct plan_value_computed_declaration_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_computed_declaration_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_computed_declaration_pair_list_option plan_value_computed_declaration_pair_list_option_clone(struct plan_value_computed_declaration_pair_list_option x) {
    struct plan_value_computed_declaration_pair_list_option copy = x;
    if (copy.some) copy.value = plan_value_computed_declaration_pair_list_clone(copy.value);
    return copy;
}
bool plan_value_computed_declaration_pair_list_option_equal(struct plan_value_computed_declaration_pair_list_option a, struct plan_value_computed_declaration_pair_list_option b) {
    return a.some == b.some && (!a.some || plan_value_computed_declaration_pair_list_equal(a.value, b.value));
}
int plan_value_computed_declaration_pair_list_option_compare(struct plan_value_computed_declaration_pair_list_option a, struct plan_value_computed_declaration_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_computed_declaration_pair_list_compare(a.value, b.value);
}
struct plan_value_computed_declaration_pair plan_value_computed_declaration_pair_clone(const struct plan_value_computed_declaration_pair *x) {
    struct plan_value_computed_declaration_pair copy = *x;
    copy.first = plan_value_clone(&copy.first);
    copy.second = computed_declaration_clone(&copy.second);
    return copy;
}
bool plan_value_computed_declaration_pair_equal(const struct plan_value_computed_declaration_pair *a, const struct plan_value_computed_declaration_pair *b) {
    return plan_value_equal(&a->first, &b->first) && computed_declaration_equal(&a->second, &b->second);
}
int plan_value_computed_declaration_pair_compare(const struct plan_value_computed_declaration_pair *a, const struct plan_value_computed_declaration_pair *b) {
    int order = plan_value_compare(&a->first, &b->first);
    return order ? order : computed_declaration_compare(&a->second, &b->second);
}
struct paint_field_option paint_field_option_clone(struct paint_field_option x) {
    return x;
}
bool paint_field_option_equal(struct paint_field_option a, struct paint_field_option b) {
    return a.some == b.some && (!a.some || paint_field_equal(a.value, b.value));
}
int paint_field_option_compare(struct paint_field_option a, struct paint_field_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_field_compare(a.value, b.value);
}
struct generated_style_id_option_moded_box_pair generated_style_id_option_moded_box_pair_clone(const struct generated_style_id_option_moded_box_pair *x) {
    struct generated_style_id_option_moded_box_pair copy = *x;
    copy.second = copy.second ? BOX(moded_clone(copy.second)) : nullptr;
    return copy;
}
bool generated_style_id_option_moded_box_pair_equal(const struct generated_style_id_option_moded_box_pair *a, const struct generated_style_id_option_moded_box_pair *b) {
    return generated_style_id_option_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && moded_equal(a->second, b->second)));
}
int generated_style_id_option_moded_box_pair_compare(const struct generated_style_id_option_moded_box_pair *a, const struct generated_style_id_option_moded_box_pair *b) {
    int order = generated_style_id_option_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : moded_compare(a->second, b->second));
}
struct modes_axis_list modes_axis_list_clone(struct modes_axis_list x) {
    struct modes_axis_list copy = COPY(x);
    return copy;
}
bool modes_axis_list_equal(struct modes_axis_list a, struct modes_axis_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(modes_axis_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int modes_axis_list_compare(struct modes_axis_list a, struct modes_axis_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = modes_axis_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct image_option image_option_clone(struct image_option x) {
    struct image_option copy = x;
    if (copy.some) copy.value = image_clone(&copy.value);
    return copy;
}
bool image_option_equal(struct image_option a, struct image_option b) {
    return a.some == b.some && (!a.some || image_equal(&a.value, &b.value));
}
int image_option_compare(struct image_option a, struct image_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return image_compare(&a.value, &b.value);
}
struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple_clone(const struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *x) {
    struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    copy.second = instances_instances_plan_value_clone(&copy.second);
    copy.third = beside_list_list_clone(copy.third);
    return copy;
}
bool core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple_equal(const struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && instances_instances_plan_value_equal(&a->second, &b->second) && beside_list_list_equal(a->third, b->third);
}
int core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple_compare(const struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    if (!order) order = instances_instances_plan_value_compare(&a->second, &b->second);
    return order ? order : beside_list_list_compare(a->third, b->third);
}
struct tabs_tree_size_set_pair tabs_tree_size_set_pair_clone(const struct tabs_tree_size_set_pair *x) {
    struct tabs_tree_size_set_pair copy = *x;
    copy.first = tabs_tree_clone(&copy.first);
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool tabs_tree_size_set_pair_equal(const struct tabs_tree_size_set_pair *a, const struct tabs_tree_size_set_pair *b) {
    return tabs_tree_equal(&a->first, &b->first) && size_set_equal(a->second, b->second);
}
int tabs_tree_size_set_pair_compare(const struct tabs_tree_size_set_pair *a, const struct tabs_tree_size_set_pair *b) {
    int order = tabs_tree_compare(&a->first, &b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct timer_update_option timer_update_option_clone(struct timer_update_option x) {
    struct timer_update_option copy = x;
    if (copy.some) copy.value = timer_update_clone(&copy.value);
    return copy;
}
bool timer_update_option_equal(struct timer_update_option a, struct timer_update_option b) {
    return a.some == b.some && (!a.some || timer_update_equal(&a.value, &b.value));
}
int timer_update_option_compare(struct timer_update_option a, struct timer_update_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return timer_update_compare(&a.value, &b.value);
}
struct region_links_any_pair region_links_any_pair_clone(const struct region_links_any_pair *x) {
    return *x;
}
bool region_links_any_pair_equal(const struct region_links_any_pair *a, const struct region_links_any_pair *b) {
    return region_links_equal(&a->first, &b->first) && any_equal(a->second, b->second);
}
int region_links_any_pair_compare(const struct region_links_any_pair *a, const struct region_links_any_pair *b) {
    int order = region_links_compare(&a->first, &b->first);
    return order ? order : any_compare(a->second, b->second);
}
struct admission_site_bindings_row_pair_list admission_site_bindings_row_pair_list_clone(struct admission_site_bindings_row_pair_list x) {
    struct admission_site_bindings_row_pair_list copy = COPY(x);
    return copy;
}
bool admission_site_bindings_row_pair_list_equal(struct admission_site_bindings_row_pair_list a, struct admission_site_bindings_row_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(admission_site_bindings_row_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int admission_site_bindings_row_pair_list_compare(struct admission_site_bindings_row_pair_list a, struct admission_site_bindings_row_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = admission_site_bindings_row_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct admission_site_bindings_row_pair admission_site_bindings_row_pair_clone(struct admission_site_bindings_row_pair x) {
    return x;
}
bool admission_site_bindings_row_pair_equal(struct admission_site_bindings_row_pair a, struct admission_site_bindings_row_pair b) {
    return admission_site_equal(a.first, b.first) && bindings_row_equal(a.second, b.second);
}
int admission_site_bindings_row_pair_compare(struct admission_site_bindings_row_pair a, struct admission_site_bindings_row_pair b) {
    int order = admission_site_compare(a.first, b.first);
    return order ? order : bindings_row_compare(a.second, b.second);
}
struct admission_site_generated_style_id_bindings_row_triple_list admission_site_generated_style_id_bindings_row_triple_list_clone(struct admission_site_generated_style_id_bindings_row_triple_list x) {
    struct admission_site_generated_style_id_bindings_row_triple_list copy = COPY(x);
    return copy;
}
bool admission_site_generated_style_id_bindings_row_triple_list_equal(struct admission_site_generated_style_id_bindings_row_triple_list a, struct admission_site_generated_style_id_bindings_row_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(admission_site_generated_style_id_bindings_row_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int admission_site_generated_style_id_bindings_row_triple_list_compare(struct admission_site_generated_style_id_bindings_row_triple_list a, struct admission_site_generated_style_id_bindings_row_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = admission_site_generated_style_id_bindings_row_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct admission_site_generated_style_id_bindings_row_triple admission_site_generated_style_id_bindings_row_triple_clone(const struct admission_site_generated_style_id_bindings_row_triple *x) {
    return *x;
}
bool admission_site_generated_style_id_bindings_row_triple_equal(const struct admission_site_generated_style_id_bindings_row_triple *a, const struct admission_site_generated_style_id_bindings_row_triple *b) {
    return admission_site_equal(a->first, b->first) && a->second == b->second && bindings_row_equal(a->third, b->third);
}
int admission_site_generated_style_id_bindings_row_triple_compare(const struct admission_site_generated_style_id_bindings_row_triple *a, const struct admission_site_generated_style_id_bindings_row_triple *b) {
    int order = admission_site_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : bindings_row_compare(a->third, b->third);
}
struct slice_support_lower_pair_list slice_support_lower_pair_list_clone(struct slice_support_lower_pair_list x) {
    struct slice_support_lower_pair_list copy = COPY(x);
    return copy;
}
bool slice_support_lower_pair_list_equal(struct slice_support_lower_pair_list a, struct slice_support_lower_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_support_lower_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_support_lower_pair_list_compare(struct slice_support_lower_pair_list a, struct slice_support_lower_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_support_lower_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_support_lower_pair slice_support_lower_pair_clone(const struct slice_support_lower_pair *x) {
    return *x;
}
bool slice_support_lower_pair_equal(const struct slice_support_lower_pair *a, const struct slice_support_lower_pair *b) {
    return slice_equal(a->first, b->first) && support_lower_equal(a->second, b->second);
}
int slice_support_lower_pair_compare(const struct slice_support_lower_pair *a, const struct slice_support_lower_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : support_lower_compare(a->second, b->second);
}
struct style_selection_positions_option_list style_selection_positions_option_list_clone(struct style_selection_positions_option_list x) {
    struct style_selection_positions_option_list copy = COPY(x);
    return copy;
}
bool style_selection_positions_option_list_equal(struct style_selection_positions_option_list a, struct style_selection_positions_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_selection_positions_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int style_selection_positions_option_list_compare(struct style_selection_positions_option_list a, struct style_selection_positions_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_selection_positions_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_selection_positions_option style_selection_positions_option_clone(struct style_selection_positions_option x) {
    return x;
}
bool style_selection_positions_option_equal(struct style_selection_positions_option a, struct style_selection_positions_option b) {
    return a.some == b.some && (!a.some || style_selection_positions_equal(a.value, b.value));
}
int style_selection_positions_option_compare(struct style_selection_positions_option a, struct style_selection_positions_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_selection_positions_compare(a.value, b.value);
}
struct bool_rows_failure_result bool_rows_failure_result_clone(const struct bool_rows_failure_result *x) {
    struct bool_rows_failure_result copy = *x;
    if (!copy.ok) copy.error = rows_failure_clone(&copy.error);
    return copy;
}
bool bool_rows_failure_result_equal(const struct bool_rows_failure_result *a, const struct bool_rows_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : rows_failure_equal(&a->error, &b->error);
}
int bool_rows_failure_result_compare(const struct bool_rows_failure_result *a, const struct bool_rows_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : rows_failure_compare(&a->error, &b->error);
}
struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair_clone(const struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *x) {
    struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair copy = *x;
    copy.first = bool_rows_failure_result_clone(&copy.first);
    copy.second = slice_slice_tabs_facts_triple_list_clone(copy.second);
    return copy;
}
bool bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair_equal(const struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *a, const struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *b) {
    return bool_rows_failure_result_equal(&a->first, &b->first) && slice_slice_tabs_facts_triple_list_equal(a->second, b->second);
}
int bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair_compare(const struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *a, const struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *b) {
    int order = bool_rows_failure_result_compare(&a->first, &b->first);
    return order ? order : slice_slice_tabs_facts_triple_list_compare(a->second, b->second);
}
struct rows_patch_option_rows_failure_result rows_patch_option_rows_failure_result_clone(const struct rows_patch_option_rows_failure_result *x) {
    struct rows_patch_option_rows_failure_result copy = *x;
    if (copy.ok) copy.value = rows_patch_option_clone(copy.value);
    if (!copy.ok) copy.error = rows_failure_clone(&copy.error);
    return copy;
}
bool rows_patch_option_rows_failure_result_equal(const struct rows_patch_option_rows_failure_result *a, const struct rows_patch_option_rows_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? rows_patch_option_equal(a->value, b->value) : rows_failure_equal(&a->error, &b->error);
}
int rows_patch_option_rows_failure_result_compare(const struct rows_patch_option_rows_failure_result *a, const struct rows_patch_option_rows_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? rows_patch_option_compare(a->value, b->value) : rows_failure_compare(&a->error, &b->error);
}
struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair_clone(const struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *x) {
    struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair copy = *x;
    copy.first = rows_patch_option_rows_failure_result_clone(&copy.first);
    copy.second = slice_slice_tabs_facts_triple_list_clone(copy.second);
    return copy;
}
bool rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair_equal(const struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *a, const struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *b) {
    return rows_patch_option_rows_failure_result_equal(&a->first, &b->first) && slice_slice_tabs_facts_triple_list_equal(a->second, b->second);
}
int rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair_compare(const struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *a, const struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair *b) {
    int order = rows_patch_option_rows_failure_result_compare(&a->first, &b->first);
    return order ? order : slice_slice_tabs_facts_triple_list_compare(a->second, b->second);
}
struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair_clone(const struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *x) {
    struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_any_box_pair_trap_result_clone(&copy.first);
    copy.second = slice_slice_tabs_facts_triple_list_clone(copy.second);
    return copy;
}
bool core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair_equal(const struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *a, const struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *b) {
    return core_tree_node_plan_value_list_any_box_pair_trap_result_equal(&a->first, &b->first) && slice_slice_tabs_facts_triple_list_equal(a->second, b->second);
}
int core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair_compare(const struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *a, const struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *b) {
    int order = core_tree_node_plan_value_list_any_box_pair_trap_result_compare(&a->first, &b->first);
    return order ? order : slice_slice_tabs_facts_triple_list_compare(a->second, b->second);
}
struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair_clone(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *x) {
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_clone(&copy.first);
    copy.second = slice_slice_tabs_facts_triple_list_clone(copy.second);
    return copy;
}
bool core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair_equal(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *b) {
    return core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_equal(&a->first, &b->first) && slice_slice_tabs_facts_triple_list_equal(a->second, b->second);
}
int core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair_compare(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair *b) {
    int order = core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_compare(&a->first, &b->first);
    return order ? order : slice_slice_tabs_facts_triple_list_compare(a->second, b->second);
}
struct slice_tabs_facts_pair_list slice_tabs_facts_pair_list_clone(struct slice_tabs_facts_pair_list x) {
    struct slice_tabs_facts_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_tabs_facts_pair_clone(item);
    return copy;
}
bool slice_tabs_facts_pair_list_equal(struct slice_tabs_facts_pair_list a, struct slice_tabs_facts_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_tabs_facts_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_tabs_facts_pair_list_compare(struct slice_tabs_facts_pair_list a, struct slice_tabs_facts_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_tabs_facts_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_tabs_facts_pair slice_tabs_facts_pair_clone(const struct slice_tabs_facts_pair *x) {
    struct slice_tabs_facts_pair copy = *x;
    copy.second = tabs_facts_clone(&copy.second);
    return copy;
}
bool slice_tabs_facts_pair_equal(const struct slice_tabs_facts_pair *a, const struct slice_tabs_facts_pair *b) {
    return slice_equal(a->first, b->first) && tabs_facts_equal(&a->second, &b->second);
}
int slice_tabs_facts_pair_compare(const struct slice_tabs_facts_pair *a, const struct slice_tabs_facts_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : tabs_facts_compare(&a->second, &b->second);
}
struct text_method_option text_method_option_clone(struct text_method_option x) {
    return x;
}
bool text_method_option_equal(struct text_method_option a, struct text_method_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_method_option_compare(struct text_method_option a, struct text_method_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct leaves_update_option leaves_update_option_clone(struct leaves_update_option x) {
    struct leaves_update_option copy = x;
    if (copy.some) copy.value = leaves_update_clone(&copy.value);
    return copy;
}
bool leaves_update_option_equal(struct leaves_update_option a, struct leaves_update_option b) {
    return a.some == b.some && (!a.some || leaves_update_equal(&a.value, &b.value));
}
int leaves_update_option_compare(struct leaves_update_option a, struct leaves_update_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaves_update_compare(&a.value, &b.value);
}
struct host_refresh_option host_refresh_option_clone(struct host_refresh_option x) {
    struct host_refresh_option copy = x;
    if (copy.some) copy.value = host_refresh_clone(&copy.value);
    return copy;
}
bool host_refresh_option_equal(struct host_refresh_option a, struct host_refresh_option b) {
    return a.some == b.some && (!a.some || host_refresh_equal(&a.value, &b.value));
}
int host_refresh_option_compare(struct host_refresh_option a, struct host_refresh_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return host_refresh_compare(&a.value, &b.value);
}
struct slot_id_watch_ref_pair_list slot_id_watch_ref_pair_list_clone(struct slot_id_watch_ref_pair_list x) {
    struct slot_id_watch_ref_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_watch_ref_pair_list_equal(struct slot_id_watch_ref_pair_list a, struct slot_id_watch_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_watch_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_watch_ref_pair_list_compare(struct slot_id_watch_ref_pair_list a, struct slot_id_watch_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_watch_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_watch_ref_pair slot_id_watch_ref_pair_clone(struct slot_id_watch_ref_pair x) {
    return x;
}
bool slot_id_watch_ref_pair_equal(struct slot_id_watch_ref_pair a, struct slot_id_watch_ref_pair b) {
    return slot_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && watch_equal(a.second, b.second)));
}
int slot_id_watch_ref_pair_compare(struct slot_id_watch_ref_pair a, struct slot_id_watch_ref_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : watch_compare(a.second, b.second));
}
struct tabs_facts_ref_list_option tabs_facts_ref_list_option_clone(struct tabs_facts_ref_list_option x) {
    struct tabs_facts_ref_list_option copy = x;
    if (copy.some) copy.value = tabs_facts_ref_list_clone(copy.value);
    return copy;
}
bool tabs_facts_ref_list_option_equal(struct tabs_facts_ref_list_option a, struct tabs_facts_ref_list_option b) {
    return a.some == b.some && (!a.some || tabs_facts_ref_list_equal(a.value, b.value));
}
int tabs_facts_ref_list_option_compare(struct tabs_facts_ref_list_option a, struct tabs_facts_ref_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tabs_facts_ref_list_compare(a.value, b.value);
}
struct f64_window_target_pair f64_window_target_pair_clone(struct f64_window_target_pair x) {
    return x;
}
bool f64_window_target_pair_equal(struct f64_window_target_pair a, struct f64_window_target_pair b) {
    return a.first == b.first && window_target_equal(a.second, b.second);
}
int f64_window_target_pair_compare(struct f64_window_target_pair a, struct f64_window_target_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : window_target_compare(a.second, b.second);
}
struct f64_window_target_pair_option f64_window_target_pair_option_clone(struct f64_window_target_pair_option x) {
    return x;
}
bool f64_window_target_pair_option_equal(struct f64_window_target_pair_option a, struct f64_window_target_pair_option b) {
    return a.some == b.some && (!a.some || f64_window_target_pair_equal(a.value, b.value));
}
int f64_window_target_pair_option_compare(struct f64_window_target_pair_option a, struct f64_window_target_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_window_target_pair_compare(a.value, b.value);
}
struct u64_u64_pair_results_receiver_pair u64_u64_pair_results_receiver_pair_clone(const struct u64_u64_pair_results_receiver_pair *x) {
    return *x;
}
bool u64_u64_pair_results_receiver_pair_equal(const struct u64_u64_pair_results_receiver_pair *a, const struct u64_u64_pair_results_receiver_pair *b) {
    return u64_u64_pair_equal(a->first, b->first) && results_receiver_equal(&a->second, &b->second);
}
int u64_u64_pair_results_receiver_pair_compare(const struct u64_u64_pair_results_receiver_pair *a, const struct u64_u64_pair_results_receiver_pair *b) {
    int order = u64_u64_pair_compare(a->first, b->first);
    return order ? order : results_receiver_compare(&a->second, &b->second);
}
struct u64_u64_pair_results_receiver_pair_option u64_u64_pair_results_receiver_pair_option_clone(struct u64_u64_pair_results_receiver_pair_option x) {
    return x;
}
bool u64_u64_pair_results_receiver_pair_option_equal(struct u64_u64_pair_results_receiver_pair_option a, struct u64_u64_pair_results_receiver_pair_option b) {
    return a.some == b.some && (!a.some || u64_u64_pair_results_receiver_pair_equal(&a.value, &b.value));
}
int u64_u64_pair_results_receiver_pair_option_compare(struct u64_u64_pair_results_receiver_pair_option a, struct u64_u64_pair_results_receiver_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_u64_pair_results_receiver_pair_compare(&a.value, &b.value);
}
struct margin_option margin_option_clone(struct margin_option x) {
    return x;
}
bool margin_option_equal(struct margin_option a, struct margin_option b) {
    return a.some == b.some && (!a.some || margin_equal(a.value, b.value));
}
int margin_option_compare(struct margin_option a, struct margin_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return margin_compare(a.value, b.value);
}
struct plan_shared_core_plan_links_pair plan_shared_core_plan_links_pair_clone(const struct plan_shared_core_plan_links_pair *x) {
    struct plan_shared_core_plan_links_pair copy = *x;
    copy.first = SHARE(copy.first);
    copy.second = core_plan_links_clone(&copy.second);
    return copy;
}
bool plan_shared_core_plan_links_pair_equal(const struct plan_shared_core_plan_links_pair *a, const struct plan_shared_core_plan_links_pair *b) {
    return (a->first == b->first || (a->first && b->first && plan_equal(a->first, b->first))) && core_plan_links_equal(&a->second, &b->second);
}
int plan_shared_core_plan_links_pair_compare(const struct plan_shared_core_plan_links_pair *a, const struct plan_shared_core_plan_links_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : plan_compare(a->first, b->first));
    return order ? order : core_plan_links_compare(&a->second, &b->second);
}
struct selection_binding_option selection_binding_option_clone(struct selection_binding_option x) {
    return x;
}
bool selection_binding_option_equal(struct selection_binding_option a, struct selection_binding_option b) {
    return a.some == b.some && (!a.some || selection_binding_equal(&a.value, &b.value));
}
int selection_binding_option_compare(struct selection_binding_option a, struct selection_binding_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return selection_binding_compare(&a.value, &b.value);
}
struct core_plan_rows_rows_ref_rows_patch_ref_pair core_plan_rows_rows_ref_rows_patch_ref_pair_clone(struct core_plan_rows_rows_ref_rows_patch_ref_pair x) {
    return x;
}
bool core_plan_rows_rows_ref_rows_patch_ref_pair_equal(struct core_plan_rows_rows_ref_rows_patch_ref_pair a, struct core_plan_rows_rows_ref_rows_patch_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && core_plan_rows_rows_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && rows_patch_equal(a.second, b.second)));
}
int core_plan_rows_rows_ref_rows_patch_ref_pair_compare(struct core_plan_rows_rows_ref_rows_patch_ref_pair a, struct core_plan_rows_rows_ref_rows_patch_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : core_plan_rows_rows_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : rows_patch_compare(a.second, b.second));
}
struct core_plan_rows_rows_ref_rows_patch_ref_pair_option core_plan_rows_rows_ref_rows_patch_ref_pair_option_clone(struct core_plan_rows_rows_ref_rows_patch_ref_pair_option x) {
    return x;
}
bool core_plan_rows_rows_ref_rows_patch_ref_pair_option_equal(struct core_plan_rows_rows_ref_rows_patch_ref_pair_option a, struct core_plan_rows_rows_ref_rows_patch_ref_pair_option b) {
    return a.some == b.some && (!a.some || core_plan_rows_rows_ref_rows_patch_ref_pair_equal(a.value, b.value));
}
int core_plan_rows_rows_ref_rows_patch_ref_pair_option_compare(struct core_plan_rows_rows_ref_rows_patch_ref_pair_option a, struct core_plan_rows_rows_ref_rows_patch_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_plan_rows_rows_ref_rows_patch_ref_pair_compare(a.value, b.value);
}
struct code_value_option code_value_option_clone(struct code_value_option x) {
    return x;
}
bool code_value_option_equal(struct code_value_option a, struct code_value_option b) {
    return a.some == b.some && (!a.some || code_value_equal(a.value, b.value));
}
int code_value_option_compare(struct code_value_option a, struct code_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return code_value_compare(a.value, b.value);
}
struct rendered_nested_list_pair rendered_nested_list_pair_clone(const struct rendered_nested_list_pair *x) {
    struct rendered_nested_list_pair copy = *x;
    copy.first = rendered_clone(&copy.first);
    copy.second = nested_list_clone(copy.second);
    return copy;
}
bool rendered_nested_list_pair_equal(const struct rendered_nested_list_pair *a, const struct rendered_nested_list_pair *b) {
    return rendered_equal(&a->first, &b->first) && nested_list_equal(a->second, b->second);
}
int rendered_nested_list_pair_compare(const struct rendered_nested_list_pair *a, const struct rendered_nested_list_pair *b) {
    int order = rendered_compare(&a->first, &b->first);
    return order ? order : nested_list_compare(a->second, b->second);
}
struct core_tree_node_plan_value_list_core_plan_rows_rows_pair core_tree_node_plan_value_list_core_plan_rows_rows_pair_clone(const struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *x) {
    struct core_tree_node_plan_value_list_core_plan_rows_rows_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    copy.second = core_plan_rows_rows_clone(&copy.second);
    return copy;
}
bool core_tree_node_plan_value_list_core_plan_rows_rows_pair_equal(const struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *a, const struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && core_plan_rows_rows_equal(&a->second, &b->second);
}
int core_tree_node_plan_value_list_core_plan_rows_rows_pair_compare(const struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *a, const struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    return order ? order : core_plan_rows_rows_compare(&a->second, &b->second);
}
struct paint_op_option paint_op_option_clone(struct paint_op_option x) {
    return x;
}
bool paint_op_option_equal(struct paint_op_option a, struct paint_op_option b) {
    return a.some == b.some && (!a.some || paint_op_equal(&a.value, &b.value));
}
int paint_op_option_compare(struct paint_op_option a, struct paint_op_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_op_compare(&a.value, &b.value);
}
struct root_font_size_option root_font_size_option_clone(struct root_font_size_option x) {
    return x;
}
bool root_font_size_option_equal(struct root_font_size_option a, struct root_font_size_option b) {
    return a.some == b.some && (!a.some || root_font_size_equal(a.value, b.value));
}
int root_font_size_option_compare(struct root_font_size_option a, struct root_font_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return root_font_size_compare(a.value, b.value);
}
struct visible_shown_option visible_shown_option_clone(struct visible_shown_option x) {
    struct visible_shown_option copy = x;
    if (copy.some) copy.value = visible_shown_clone(&copy.value);
    return copy;
}
bool visible_shown_option_equal(struct visible_shown_option a, struct visible_shown_option b) {
    return a.some == b.some && (!a.some || visible_shown_equal(&a.value, &b.value));
}
int visible_shown_option_compare(struct visible_shown_option a, struct visible_shown_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return visible_shown_compare(&a.value, &b.value);
}
struct owner_policy_option owner_policy_option_clone(struct owner_policy_option x) {
    return x;
}
bool owner_policy_option_equal(struct owner_policy_option a, struct owner_policy_option b) {
    return a.some == b.some && (!a.some || owner_policy_equal(a.value, b.value));
}
int owner_policy_option_compare(struct owner_policy_option a, struct owner_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owner_policy_compare(a.value, b.value);
}
struct geometry_reading_option geometry_reading_option_clone(struct geometry_reading_option x) {
    struct geometry_reading_option copy = x;
    if (copy.some) copy.value = geometry_reading_clone(&copy.value);
    return copy;
}
bool geometry_reading_option_equal(struct geometry_reading_option a, struct geometry_reading_option b) {
    return a.some == b.some && (!a.some || geometry_reading_equal(&a.value, &b.value));
}
int geometry_reading_option_compare(struct geometry_reading_option a, struct geometry_reading_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return geometry_reading_compare(&a.value, &b.value);
}
struct env_layout_env_native_snapshot_option_bool_triple env_layout_env_native_snapshot_option_bool_triple_clone(const struct env_layout_env_native_snapshot_option_bool_triple *x) {
    struct env_layout_env_native_snapshot_option_bool_triple copy = *x;
    copy.second = native_snapshot_option_clone(copy.second);
    return copy;
}
bool env_layout_env_native_snapshot_option_bool_triple_equal(const struct env_layout_env_native_snapshot_option_bool_triple *a, const struct env_layout_env_native_snapshot_option_bool_triple *b) {
    return env_layout_env_equal(&a->first, &b->first) && native_snapshot_option_equal(a->second, b->second) && a->third == b->third;
}
int env_layout_env_native_snapshot_option_bool_triple_compare(const struct env_layout_env_native_snapshot_option_bool_triple *a, const struct env_layout_env_native_snapshot_option_bool_triple *b) {
    int order = env_layout_env_compare(&a->first, &b->first);
    if (!order) order = native_snapshot_option_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct choice_choices_core_plan_paint_op_list_pair choice_choices_core_plan_paint_op_list_pair_clone(const struct choice_choices_core_plan_paint_op_list_pair *x) {
    struct choice_choices_core_plan_paint_op_list_pair copy = *x;
    copy.second = core_plan_paint_op_list_clone(copy.second);
    return copy;
}
bool choice_choices_core_plan_paint_op_list_pair_equal(const struct choice_choices_core_plan_paint_op_list_pair *a, const struct choice_choices_core_plan_paint_op_list_pair *b) {
    return choice_choices_equal(&a->first, &b->first) && core_plan_paint_op_list_equal(a->second, b->second);
}
int choice_choices_core_plan_paint_op_list_pair_compare(const struct choice_choices_core_plan_paint_op_list_pair *a, const struct choice_choices_core_plan_paint_op_list_pair *b) {
    int order = choice_choices_compare(&a->first, &b->first);
    return order ? order : core_plan_paint_op_list_compare(a->second, b->second);
}
struct choice_choices_core_plan_paint_op_list_pair_option choice_choices_core_plan_paint_op_list_pair_option_clone(struct choice_choices_core_plan_paint_op_list_pair_option x) {
    struct choice_choices_core_plan_paint_op_list_pair_option copy = x;
    if (copy.some) copy.value = choice_choices_core_plan_paint_op_list_pair_clone(&copy.value);
    return copy;
}
bool choice_choices_core_plan_paint_op_list_pair_option_equal(struct choice_choices_core_plan_paint_op_list_pair_option a, struct choice_choices_core_plan_paint_op_list_pair_option b) {
    return a.some == b.some && (!a.some || choice_choices_core_plan_paint_op_list_pair_equal(&a.value, &b.value));
}
int choice_choices_core_plan_paint_op_list_pair_option_compare(struct choice_choices_core_plan_paint_op_list_pair_option a, struct choice_choices_core_plan_paint_op_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return choice_choices_core_plan_paint_op_list_pair_compare(&a.value, &b.value);
}
struct failure_target_slice_pair failure_target_slice_pair_clone(struct failure_target_slice_pair x) {
    return x;
}
bool failure_target_slice_pair_equal(struct failure_target_slice_pair a, struct failure_target_slice_pair b) {
    return failure_target_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int failure_target_slice_pair_compare(struct failure_target_slice_pair a, struct failure_target_slice_pair b) {
    int order = failure_target_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct failure_target_slice_pair_option failure_target_slice_pair_option_clone(struct failure_target_slice_pair_option x) {
    return x;
}
bool failure_target_slice_pair_option_equal(struct failure_target_slice_pair_option a, struct failure_target_slice_pair_option b) {
    return a.some == b.some && (!a.some || failure_target_slice_pair_equal(a.value, b.value));
}
int failure_target_slice_pair_option_compare(struct failure_target_slice_pair_option a, struct failure_target_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return failure_target_slice_pair_compare(a.value, b.value);
}
struct slice_rows_kept_pair_list slice_rows_kept_pair_list_clone(struct slice_rows_kept_pair_list x) {
    struct slice_rows_kept_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_rows_kept_pair_clone(item);
    return copy;
}
bool slice_rows_kept_pair_list_equal(struct slice_rows_kept_pair_list a, struct slice_rows_kept_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_rows_kept_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_rows_kept_pair_list_compare(struct slice_rows_kept_pair_list a, struct slice_rows_kept_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_rows_kept_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_rows_kept_pair slice_rows_kept_pair_clone(const struct slice_rows_kept_pair *x) {
    struct slice_rows_kept_pair copy = *x;
    copy.second = rows_kept_clone(&copy.second);
    return copy;
}
bool slice_rows_kept_pair_equal(const struct slice_rows_kept_pair *a, const struct slice_rows_kept_pair *b) {
    return slice_equal(a->first, b->first) && rows_kept_equal(&a->second, &b->second);
}
int slice_rows_kept_pair_compare(const struct slice_rows_kept_pair *a, const struct slice_rows_kept_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : rows_kept_compare(&a->second, &b->second);
}
struct hover_look_option hover_look_option_clone(struct hover_look_option x) {
    return x;
}
bool hover_look_option_equal(struct hover_look_option a, struct hover_look_option b) {
    return a.some == b.some && (!a.some || hover_look_equal(&a.value, &b.value));
}
int hover_look_option_compare(struct hover_look_option a, struct hover_look_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hover_look_compare(&a.value, &b.value);
}
struct action_intents_option action_intents_option_clone(struct action_intents_option x) {
    struct action_intents_option copy = x;
    if (copy.some) copy.value = action_intents_clone(&copy.value);
    return copy;
}
bool action_intents_option_equal(struct action_intents_option a, struct action_intents_option b) {
    return a.some == b.some && (!a.some || action_intents_equal(&a.value, &b.value));
}
int action_intents_option_compare(struct action_intents_option a, struct action_intents_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return action_intents_compare(&a.value, &b.value);
}
struct core_plan_data_sample_option core_plan_data_sample_option_clone(struct core_plan_data_sample_option x) {
    struct core_plan_data_sample_option copy = x;
    if (copy.some) copy.value = core_plan_data_sample_clone(&copy.value);
    return copy;
}
bool core_plan_data_sample_option_equal(struct core_plan_data_sample_option a, struct core_plan_data_sample_option b) {
    return a.some == b.some && (!a.some || core_plan_data_sample_equal(&a.value, &b.value));
}
int core_plan_data_sample_option_compare(struct core_plan_data_sample_option a, struct core_plan_data_sample_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_plan_data_sample_compare(&a.value, &b.value);
}
struct selection_step_option selection_step_option_clone(struct selection_step_option x) {
    return x;
}
bool selection_step_option_equal(struct selection_step_option a, struct selection_step_option b) {
    return a.some == b.some && (!a.some || selection_step_equal(a.value, b.value));
}
int selection_step_option_compare(struct selection_step_option a, struct selection_step_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return selection_step_compare(a.value, b.value);
}
struct accent_pair_reader accent_pair_reader_clone(struct accent_pair_reader x) {
    return x;
}
bool accent_pair_reader_equal(struct accent_pair_reader a, struct accent_pair_reader b) {
    return a.call == b.call;
}
int accent_pair_reader_compare(struct accent_pair_reader a, struct accent_pair_reader b) {
    return 0;
}
struct size_core_plan_data_sample_pair_list size_core_plan_data_sample_pair_list_clone(struct size_core_plan_data_sample_pair_list x) {
    struct size_core_plan_data_sample_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_core_plan_data_sample_pair_clone(item);
    return copy;
}
bool size_core_plan_data_sample_pair_list_equal(struct size_core_plan_data_sample_pair_list a, struct size_core_plan_data_sample_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_core_plan_data_sample_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_core_plan_data_sample_pair_list_compare(struct size_core_plan_data_sample_pair_list a, struct size_core_plan_data_sample_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_core_plan_data_sample_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_core_plan_data_sample_pair size_core_plan_data_sample_pair_clone(const struct size_core_plan_data_sample_pair *x) {
    struct size_core_plan_data_sample_pair copy = *x;
    copy.second = core_plan_data_sample_clone(&copy.second);
    return copy;
}
bool size_core_plan_data_sample_pair_equal(const struct size_core_plan_data_sample_pair *a, const struct size_core_plan_data_sample_pair *b) {
    return a->first == b->first && core_plan_data_sample_equal(&a->second, &b->second);
}
int size_core_plan_data_sample_pair_compare(const struct size_core_plan_data_sample_pair *a, const struct size_core_plan_data_sample_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : core_plan_data_sample_compare(&a->second, &b->second);
}
struct slot_id_list_list_ref_pair_list slot_id_list_list_ref_pair_list_clone(struct slot_id_list_list_ref_pair_list x) {
    struct slot_id_list_list_ref_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_list_list_ref_pair_list_equal(struct slot_id_list_list_ref_pair_list a, struct slot_id_list_list_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_list_list_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_list_list_ref_pair_list_compare(struct slot_id_list_list_ref_pair_list a, struct slot_id_list_list_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_list_list_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_list_list_ref_pair slot_id_list_list_ref_pair_clone(struct slot_id_list_list_ref_pair x) {
    return x;
}
bool slot_id_list_list_ref_pair_equal(struct slot_id_list_list_ref_pair a, struct slot_id_list_list_ref_pair b) {
    return slot_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && list_list_equal(a.second, b.second)));
}
int slot_id_list_list_ref_pair_compare(struct slot_id_list_list_ref_pair a, struct slot_id_list_list_ref_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : list_list_compare(a.second, b.second));
}
struct paint_source_list_option paint_source_list_option_clone(struct paint_source_list_option x) {
    struct paint_source_list_option copy = x;
    if (copy.some) copy.value = paint_source_list_clone(copy.value);
    return copy;
}
bool paint_source_list_option_equal(struct paint_source_list_option a, struct paint_source_list_option b) {
    return a.some == b.some && (!a.some || paint_source_list_equal(a.value, b.value));
}
int paint_source_list_option_compare(struct paint_source_list_option a, struct paint_source_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_source_list_compare(a.value, b.value);
}
struct row_selection_option row_selection_option_clone(struct row_selection_option x) {
    struct row_selection_option copy = x;
    if (copy.some) copy.value = row_selection_clone(&copy.value);
    return copy;
}
bool row_selection_option_equal(struct row_selection_option a, struct row_selection_option b) {
    return a.some == b.some && (!a.some || row_selection_equal(&a.value, &b.value));
}
int row_selection_option_compare(struct row_selection_option a, struct row_selection_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return row_selection_compare(&a.value, &b.value);
}
struct list_selection_option list_selection_option_clone(struct list_selection_option x) {
    struct list_selection_option copy = x;
    if (copy.some) copy.value = list_selection_clone(&copy.value);
    return copy;
}
bool list_selection_option_equal(struct list_selection_option a, struct list_selection_option b) {
    return a.some == b.some && (!a.some || list_selection_equal(&a.value, &b.value));
}
int list_selection_option_compare(struct list_selection_option a, struct list_selection_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_selection_compare(&a.value, &b.value);
}
struct state_state_mut_root_font_mut_pair state_state_mut_root_font_mut_pair_clone(struct state_state_mut_root_font_mut_pair x) {
    return x;
}
bool state_state_mut_root_font_mut_pair_equal(struct state_state_mut_root_font_mut_pair a, struct state_state_mut_root_font_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && state_state_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && root_font_equal(a.second, b.second)));
}
int state_state_mut_root_font_mut_pair_compare(struct state_state_mut_root_font_mut_pair a, struct state_state_mut_root_font_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : state_state_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : root_font_compare(a.second, b.second));
}
struct state_state_mut_root_font_mut_pair_option state_state_mut_root_font_mut_pair_option_clone(struct state_state_mut_root_font_mut_pair_option x) {
    return x;
}
bool state_state_mut_root_font_mut_pair_option_equal(struct state_state_mut_root_font_mut_pair_option a, struct state_state_mut_root_font_mut_pair_option b) {
    return a.some == b.some && (!a.some || state_state_mut_root_font_mut_pair_equal(a.value, b.value));
}
int state_state_mut_root_font_mut_pair_option_compare(struct state_state_mut_root_font_mut_pair_option a, struct state_state_mut_root_font_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return state_state_mut_root_font_mut_pair_compare(a.value, b.value);
}
struct writer_use_option writer_use_option_clone(struct writer_use_option x) {
    return x;
}
bool writer_use_option_equal(struct writer_use_option a, struct writer_use_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int writer_use_option_compare(struct writer_use_option a, struct writer_use_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct linear_fill_option linear_fill_option_clone(struct linear_fill_option x) {
    struct linear_fill_option copy = x;
    if (copy.some) copy.value = linear_fill_clone(&copy.value);
    return copy;
}
bool linear_fill_option_equal(struct linear_fill_option a, struct linear_fill_option b) {
    return a.some == b.some && (!a.some || linear_fill_equal(&a.value, &b.value));
}
int linear_fill_option_compare(struct linear_fill_option a, struct linear_fill_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return linear_fill_compare(&a.value, &b.value);
}
struct list_rows_option list_rows_option_clone(struct list_rows_option x) {
    return x;
}
bool list_rows_option_equal(struct list_rows_option a, struct list_rows_option b) {
    return a.some == b.some && (!a.some || list_rows_equal(a.value, b.value));
}
int list_rows_option_compare(struct list_rows_option a, struct list_rows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_rows_compare(a.value, b.value);
}
struct size_section_pair size_section_pair_clone(const struct size_section_pair *x) {
    struct size_section_pair copy = *x;
    copy.second = section_clone(&copy.second);
    return copy;
}
bool size_section_pair_equal(const struct size_section_pair *a, const struct size_section_pair *b) {
    return a->first == b->first && section_equal(&a->second, &b->second);
}
int size_section_pair_compare(const struct size_section_pair *a, const struct size_section_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : section_compare(&a->second, &b->second);
}
struct size_section_pair_option size_section_pair_option_clone(struct size_section_pair_option x) {
    struct size_section_pair_option copy = x;
    if (copy.some) copy.value = size_section_pair_clone(&copy.value);
    return copy;
}
bool size_section_pair_option_equal(struct size_section_pair_option a, struct size_section_pair_option b) {
    return a.some == b.some && (!a.some || size_section_pair_equal(&a.value, &b.value));
}
int size_section_pair_option_compare(struct size_section_pair_option a, struct size_section_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_section_pair_compare(&a.value, &b.value);
}
struct slot_id_list_list_ref_size_size_section_pair_option_tuple slot_id_list_list_ref_size_size_section_pair_option_tuple_clone(const struct slot_id_list_list_ref_size_size_section_pair_option_tuple *x) {
    struct slot_id_list_list_ref_size_size_section_pair_option_tuple copy = *x;
    copy.fourth = size_section_pair_option_clone(copy.fourth);
    return copy;
}
bool slot_id_list_list_ref_size_size_section_pair_option_tuple_equal(const struct slot_id_list_list_ref_size_size_section_pair_option_tuple *a, const struct slot_id_list_list_ref_size_size_section_pair_option_tuple *b) {
    return slot_id_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && list_list_equal(a->second, b->second))) && a->third == b->third && size_section_pair_option_equal(a->fourth, b->fourth);
}
int slot_id_list_list_ref_size_size_section_pair_option_tuple_compare(const struct slot_id_list_list_ref_size_size_section_pair_option_tuple *a, const struct slot_id_list_list_ref_size_size_section_pair_option_tuple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : list_list_compare(a->second, b->second));
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : size_section_pair_option_compare(a->fourth, b->fourth);
}
struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option slot_id_list_list_ref_size_size_section_pair_option_tuple_option_clone(struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option x) {
    struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option copy = x;
    if (copy.some) copy.value = slot_id_list_list_ref_size_size_section_pair_option_tuple_clone(&copy.value);
    return copy;
}
bool slot_id_list_list_ref_size_size_section_pair_option_tuple_option_equal(struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option a, struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option b) {
    return a.some == b.some && (!a.some || slot_id_list_list_ref_size_size_section_pair_option_tuple_equal(&a.value, &b.value));
}
int slot_id_list_list_ref_size_size_section_pair_option_tuple_option_compare(struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option a, struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_list_list_ref_size_size_section_pair_option_tuple_compare(&a.value, &b.value);
}
struct list_list_mut_instances_instances_plan_value_mut_pair list_list_mut_instances_instances_plan_value_mut_pair_clone(struct list_list_mut_instances_instances_plan_value_mut_pair x) {
    return x;
}
bool list_list_mut_instances_instances_plan_value_mut_pair_equal(struct list_list_mut_instances_instances_plan_value_mut_pair a, struct list_list_mut_instances_instances_plan_value_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && list_list_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && instances_instances_plan_value_equal(a.second, b.second)));
}
int list_list_mut_instances_instances_plan_value_mut_pair_compare(struct list_list_mut_instances_instances_plan_value_mut_pair a, struct list_list_mut_instances_instances_plan_value_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : list_list_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : instances_instances_plan_value_compare(a.second, b.second));
}
struct list_list_mut_instances_instances_plan_value_mut_pair_option list_list_mut_instances_instances_plan_value_mut_pair_option_clone(struct list_list_mut_instances_instances_plan_value_mut_pair_option x) {
    return x;
}
bool list_list_mut_instances_instances_plan_value_mut_pair_option_equal(struct list_list_mut_instances_instances_plan_value_mut_pair_option a, struct list_list_mut_instances_instances_plan_value_mut_pair_option b) {
    return a.some == b.some && (!a.some || list_list_mut_instances_instances_plan_value_mut_pair_equal(a.value, b.value));
}
int list_list_mut_instances_instances_plan_value_mut_pair_option_compare(struct list_list_mut_instances_instances_plan_value_mut_pair_option a, struct list_list_mut_instances_instances_plan_value_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_list_mut_instances_instances_plan_value_mut_pair_compare(a.value, b.value);
}
struct held_call_option held_call_option_clone(struct held_call_option x) {
    struct held_call_option copy = x;
    if (copy.some) copy.value = held_call_clone(&copy.value);
    return copy;
}
bool held_call_option_equal(struct held_call_option a, struct held_call_option b) {
    return a.some == b.some && (!a.some || held_call_equal(&a.value, &b.value));
}
int held_call_option_compare(struct held_call_option a, struct held_call_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return held_call_compare(&a.value, &b.value);
}
struct owner_frame_option owner_frame_option_clone(struct owner_frame_option x) {
    return x;
}
bool owner_frame_option_equal(struct owner_frame_option a, struct owner_frame_option b) {
    return a.some == b.some && (!a.some || owner_frame_equal(&a.value, &b.value));
}
int owner_frame_option_compare(struct owner_frame_option a, struct owner_frame_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owner_frame_compare(&a.value, &b.value);
}
struct core_tree_node_plan_value_list_list_list_pair core_tree_node_plan_value_list_list_list_pair_clone(const struct core_tree_node_plan_value_list_list_list_pair *x) {
    struct core_tree_node_plan_value_list_list_list_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    copy.second = list_list_clone(&copy.second);
    return copy;
}
bool core_tree_node_plan_value_list_list_list_pair_equal(const struct core_tree_node_plan_value_list_list_list_pair *a, const struct core_tree_node_plan_value_list_list_list_pair *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && list_list_equal(&a->second, &b->second);
}
int core_tree_node_plan_value_list_list_list_pair_compare(const struct core_tree_node_plan_value_list_list_list_pair *a, const struct core_tree_node_plan_value_list_list_list_pair *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    return order ? order : list_list_compare(&a->second, &b->second);
}
struct core_plan_list_child_list core_plan_list_child_list_clone(struct core_plan_list_child_list x) {
    struct core_plan_list_child_list copy = COPY(x);
    return copy;
}
bool core_plan_list_child_list_equal(struct core_plan_list_child_list a, struct core_plan_list_child_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_plan_list_child_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_plan_list_child_list_compare(struct core_plan_list_child_list a, struct core_plan_list_child_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_plan_list_child_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_plan_list_child_list_size_range_x4_pair core_plan_list_child_list_size_range_x4_pair_clone(const struct core_plan_list_child_list_size_range_x4_pair *x) {
    struct core_plan_list_child_list_size_range_x4_pair copy = *x;
    copy.first = core_plan_list_child_list_clone(copy.first);
    return copy;
}
bool core_plan_list_child_list_size_range_x4_pair_equal(const struct core_plan_list_child_list_size_range_x4_pair *a, const struct core_plan_list_child_list_size_range_x4_pair *b) {
    return core_plan_list_child_list_equal(a->first, b->first) && size_range_x4_equal(&a->second, &b->second);
}
int core_plan_list_child_list_size_range_x4_pair_compare(const struct core_plan_list_child_list_size_range_x4_pair *a, const struct core_plan_list_child_list_size_range_x4_pair *b) {
    int order = core_plan_list_child_list_compare(a->first, b->first);
    return order ? order : size_range_x4_compare(&a->second, &b->second);
}
struct list_list_ref_instances_instances_plan_value_ref_pair list_list_ref_instances_instances_plan_value_ref_pair_clone(struct list_list_ref_instances_instances_plan_value_ref_pair x) {
    return x;
}
bool list_list_ref_instances_instances_plan_value_ref_pair_equal(struct list_list_ref_instances_instances_plan_value_ref_pair a, struct list_list_ref_instances_instances_plan_value_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && list_list_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && instances_instances_plan_value_equal(a.second, b.second)));
}
int list_list_ref_instances_instances_plan_value_ref_pair_compare(struct list_list_ref_instances_instances_plan_value_ref_pair a, struct list_list_ref_instances_instances_plan_value_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : list_list_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : instances_instances_plan_value_compare(a.second, b.second));
}
struct list_list_ref_instances_instances_plan_value_ref_pair_option list_list_ref_instances_instances_plan_value_ref_pair_option_clone(struct list_list_ref_instances_instances_plan_value_ref_pair_option x) {
    return x;
}
bool list_list_ref_instances_instances_plan_value_ref_pair_option_equal(struct list_list_ref_instances_instances_plan_value_ref_pair_option a, struct list_list_ref_instances_instances_plan_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || list_list_ref_instances_instances_plan_value_ref_pair_equal(a.value, b.value));
}
int list_list_ref_instances_instances_plan_value_ref_pair_option_compare(struct list_list_ref_instances_instances_plan_value_ref_pair_option a, struct list_list_ref_instances_instances_plan_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_list_ref_instances_instances_plan_value_ref_pair_compare(a.value, b.value);
}
struct region_shape_check region_shape_check_clone(struct region_shape_check x) {
    return x;
}
bool region_shape_check_equal(struct region_shape_check a, struct region_shape_check b) {
    return a.call == b.call;
}
int region_shape_check_compare(struct region_shape_check a, struct region_shape_check b) {
    return 0;
}
struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple_clone(const struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *x) {
    struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    copy.second = instances_instances_plan_value_clone(&copy.second);
    return copy;
}
bool core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple_equal(const struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && instances_instances_plan_value_equal(&a->second, &b->second) && kept_links_any_pair_option_equal(a->third, b->third);
}
int core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple_compare(const struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    if (!order) order = instances_instances_plan_value_compare(&a->second, &b->second);
    return order ? order : kept_links_any_pair_option_compare(a->third, b->third);
}
struct region_change_size_pair region_change_size_pair_clone(const struct region_change_size_pair *x) {
    struct region_change_size_pair copy = *x;
    copy.first = region_change_clone(&copy.first);
    return copy;
}
bool region_change_size_pair_equal(const struct region_change_size_pair *a, const struct region_change_size_pair *b) {
    return region_change_equal(&a->first, &b->first) && a->second == b->second;
}
int region_change_size_pair_compare(const struct region_change_size_pair *a, const struct region_change_size_pair *b) {
    int order = region_change_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct forest_changes_size_pair forest_changes_size_pair_clone(const struct forest_changes_size_pair *x) {
    struct forest_changes_size_pair copy = *x;
    copy.first = forest_changes_clone(&copy.first);
    return copy;
}
bool forest_changes_size_pair_equal(const struct forest_changes_size_pair *a, const struct forest_changes_size_pair *b) {
    return forest_changes_equal(&a->first, &b->first) && a->second == b->second;
}
int forest_changes_size_pair_compare(const struct forest_changes_size_pair *a, const struct forest_changes_size_pair *b) {
    int order = forest_changes_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct delivered_landing_option delivered_landing_option_clone(struct delivered_landing_option x) {
    struct delivered_landing_option copy = x;
    if (copy.some) copy.value = delivered_landing_clone(&copy.value);
    return copy;
}
bool delivered_landing_option_equal(struct delivered_landing_option a, struct delivered_landing_option b) {
    return a.some == b.some && (!a.some || delivered_landing_equal(&a.value, &b.value));
}
int delivered_landing_option_compare(struct delivered_landing_option a, struct delivered_landing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return delivered_landing_compare(&a.value, &b.value);
}
struct beside_change_option beside_change_option_clone(struct beside_change_option x) {
    struct beside_change_option copy = x;
    if (copy.some) copy.value = beside_change_clone(&copy.value);
    return copy;
}
bool beside_change_option_equal(struct beside_change_option a, struct beside_change_option b) {
    return a.some == b.some && (!a.some || beside_change_equal(&a.value, &b.value));
}
int beside_change_option_compare(struct beside_change_option a, struct beside_change_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return beside_change_compare(&a.value, &b.value);
}
struct forest_pending_core_tree_node_plan_value_list_pair forest_pending_core_tree_node_plan_value_list_pair_clone(const struct forest_pending_core_tree_node_plan_value_list_pair *x) {
    struct forest_pending_core_tree_node_plan_value_list_pair copy = *x;
    copy.first = forest_pending_clone(&copy.first);
    copy.second = core_tree_node_plan_value_list_clone(copy.second);
    return copy;
}
bool forest_pending_core_tree_node_plan_value_list_pair_equal(const struct forest_pending_core_tree_node_plan_value_list_pair *a, const struct forest_pending_core_tree_node_plan_value_list_pair *b) {
    return forest_pending_equal(&a->first, &b->first) && core_tree_node_plan_value_list_equal(a->second, b->second);
}
int forest_pending_core_tree_node_plan_value_list_pair_compare(const struct forest_pending_core_tree_node_plan_value_list_pair *a, const struct forest_pending_core_tree_node_plan_value_list_pair *b) {
    int order = forest_pending_compare(&a->first, &b->first);
    return order ? order : core_tree_node_plan_value_list_compare(a->second, b->second);
}
struct looks_option looks_option_clone(struct looks_option x) {
    struct looks_option copy = x;
    if (copy.some) copy.value = looks_clone(&copy.value);
    return copy;
}
bool looks_option_equal(struct looks_option a, struct looks_option b) {
    return a.some == b.some && (!a.some || looks_equal(&a.value, &b.value));
}
int looks_option_compare(struct looks_option a, struct looks_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return looks_compare(&a.value, &b.value);
}
struct hover_look_ref_hover_colour_pair hover_look_ref_hover_colour_pair_clone(struct hover_look_ref_hover_colour_pair x) {
    return x;
}
bool hover_look_ref_hover_colour_pair_equal(struct hover_look_ref_hover_colour_pair a, struct hover_look_ref_hover_colour_pair b) {
    return (a.first == b.first || (a.first && b.first && hover_look_equal(a.first, b.first))) && hover_colour_equal(a.second, b.second);
}
int hover_look_ref_hover_colour_pair_compare(struct hover_look_ref_hover_colour_pair a, struct hover_look_ref_hover_colour_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : hover_look_compare(a.first, b.first));
    return order ? order : hover_colour_compare(a.second, b.second);
}
struct hover_look_ref_hover_colour_pair_option hover_look_ref_hover_colour_pair_option_clone(struct hover_look_ref_hover_colour_pair_option x) {
    return x;
}
bool hover_look_ref_hover_colour_pair_option_equal(struct hover_look_ref_hover_colour_pair_option a, struct hover_look_ref_hover_colour_pair_option b) {
    return a.some == b.some && (!a.some || hover_look_ref_hover_colour_pair_equal(a.value, b.value));
}
int hover_look_ref_hover_colour_pair_option_compare(struct hover_look_ref_hover_colour_pair_option a, struct hover_look_ref_hover_colour_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hover_look_ref_hover_colour_pair_compare(a.value, b.value);
}
struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple tabs_blocks_ref_u32_set_slice_set_slice_set_tuple_clone(const struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple *x) {
    struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple copy = *x;
    copy.second = u32_set_clone(copy.second);
    copy.third = slice_set_clone(copy.third);
    copy.fourth = slice_set_clone(copy.fourth);
    return copy;
}
bool tabs_blocks_ref_u32_set_slice_set_slice_set_tuple_equal(const struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple *a, const struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple *b) {
    return (a->first == b->first || (a->first && b->first && tabs_blocks_equal(a->first, b->first))) && u32_set_equal(a->second, b->second) && slice_set_equal(a->third, b->third) && slice_set_equal(a->fourth, b->fourth);
}
int tabs_blocks_ref_u32_set_slice_set_slice_set_tuple_compare(const struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple *a, const struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : tabs_blocks_compare(a->first, b->first));
    if (!order) order = u32_set_compare(a->second, b->second);
    if (!order) order = slice_set_compare(a->third, b->third);
    return order ? order : slice_set_compare(a->fourth, b->fourth);
}
struct slice_tabs_facts_ref_list_pair_option slice_tabs_facts_ref_list_pair_option_clone(struct slice_tabs_facts_ref_list_pair_option x) {
    struct slice_tabs_facts_ref_list_pair_option copy = x;
    if (copy.some) copy.value = slice_tabs_facts_ref_list_pair_clone(&copy.value);
    return copy;
}
bool slice_tabs_facts_ref_list_pair_option_equal(struct slice_tabs_facts_ref_list_pair_option a, struct slice_tabs_facts_ref_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_tabs_facts_ref_list_pair_equal(&a.value, &b.value));
}
int slice_tabs_facts_ref_list_pair_option_compare(struct slice_tabs_facts_ref_list_pair_option a, struct slice_tabs_facts_ref_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_tabs_facts_ref_list_pair_compare(&a.value, &b.value);
}
struct colour_scope_option colour_scope_option_clone(struct colour_scope_option x) {
    return x;
}
bool colour_scope_option_equal(struct colour_scope_option a, struct colour_scope_option b) {
    return a.some == b.some && (!a.some || colour_scope_equal(&a.value, &b.value));
}
int colour_scope_option_compare(struct colour_scope_option a, struct colour_scope_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return colour_scope_compare(&a.value, &b.value);
}
struct state_session_option state_session_option_clone(struct state_session_option x) {
    struct state_session_option copy = x;
    if (copy.some) copy.value = state_session_clone(&copy.value);
    return copy;
}
bool state_session_option_equal(struct state_session_option a, struct state_session_option b) {
    return a.some == b.some && (!a.some || state_session_equal(&a.value, &b.value));
}
int state_session_option_compare(struct state_session_option a, struct state_session_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return state_session_compare(&a.value, &b.value);
}
struct scene_kind_sites_site_pair_list scene_kind_sites_site_pair_list_clone(struct scene_kind_sites_site_pair_list x) {
    struct scene_kind_sites_site_pair_list copy = COPY(x);
    return copy;
}
bool scene_kind_sites_site_pair_list_equal(struct scene_kind_sites_site_pair_list a, struct scene_kind_sites_site_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_kind_sites_site_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_kind_sites_site_pair_list_compare(struct scene_kind_sites_site_pair_list a, struct scene_kind_sites_site_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_kind_sites_site_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_kind_sites_site_pair scene_kind_sites_site_pair_clone(const struct scene_kind_sites_site_pair *x) {
    return *x;
}
bool scene_kind_sites_site_pair_equal(const struct scene_kind_sites_site_pair *a, const struct scene_kind_sites_site_pair *b) {
    return a->first == b->first && sites_site_equal(&a->second, &b->second);
}
int scene_kind_sites_site_pair_compare(const struct scene_kind_sites_site_pair *a, const struct scene_kind_sites_site_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : sites_site_compare(&a->second, &b->second);
}
struct u32_scene_kind_sites_site_pair_option_map u32_scene_kind_sites_site_pair_option_map_clone(struct u32_scene_kind_sites_site_pair_option_map x) {
    struct u32_scene_kind_sites_site_pair_option_map copy = COPY(x);
    return copy;
}
bool u32_scene_kind_sites_site_pair_option_map_equal(struct u32_scene_kind_sites_site_pair_option_map a, struct u32_scene_kind_sites_site_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_kind_sites_site_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_scene_kind_sites_site_pair_option_map_compare(struct u32_scene_kind_sites_site_pair_option_map a, struct u32_scene_kind_sites_site_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_kind_sites_site_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_kind_sites_site_pair_option scene_kind_sites_site_pair_option_clone(struct scene_kind_sites_site_pair_option x) {
    return x;
}
bool scene_kind_sites_site_pair_option_equal(struct scene_kind_sites_site_pair_option a, struct scene_kind_sites_site_pair_option b) {
    return a.some == b.some && (!a.some || scene_kind_sites_site_pair_equal(&a.value, &b.value));
}
int scene_kind_sites_site_pair_option_compare(struct scene_kind_sites_site_pair_option a, struct scene_kind_sites_site_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_kind_sites_site_pair_compare(&a.value, &b.value);
}
struct concentric_following_ref_slot_id_list_pair concentric_following_ref_slot_id_list_pair_clone(const struct concentric_following_ref_slot_id_list_pair *x) {
    struct concentric_following_ref_slot_id_list_pair copy = *x;
    copy.second = slot_id_list_clone(copy.second);
    return copy;
}
bool concentric_following_ref_slot_id_list_pair_equal(const struct concentric_following_ref_slot_id_list_pair *a, const struct concentric_following_ref_slot_id_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && concentric_following_equal(a->first, b->first))) && slot_id_list_equal(a->second, b->second);
}
int concentric_following_ref_slot_id_list_pair_compare(const struct concentric_following_ref_slot_id_list_pair *a, const struct concentric_following_ref_slot_id_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : concentric_following_compare(a->first, b->first));
    return order ? order : slot_id_list_compare(a->second, b->second);
}
struct core_route_routes_ref_route_links_pair core_route_routes_ref_route_links_pair_clone(const struct core_route_routes_ref_route_links_pair *x) {
    return *x;
}
bool core_route_routes_ref_route_links_pair_equal(const struct core_route_routes_ref_route_links_pair *a, const struct core_route_routes_ref_route_links_pair *b) {
    return (a->first == b->first || (a->first && b->first && core_route_routes_equal(a->first, b->first))) && route_links_equal(&a->second, &b->second);
}
int core_route_routes_ref_route_links_pair_compare(const struct core_route_routes_ref_route_links_pair *a, const struct core_route_routes_ref_route_links_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : core_route_routes_compare(a->first, b->first));
    return order ? order : route_links_compare(&a->second, &b->second);
}
struct core_route_routes_ref_route_links_pair_option core_route_routes_ref_route_links_pair_option_clone(struct core_route_routes_ref_route_links_pair_option x) {
    return x;
}
bool core_route_routes_ref_route_links_pair_option_equal(struct core_route_routes_ref_route_links_pair_option a, struct core_route_routes_ref_route_links_pair_option b) {
    return a.some == b.some && (!a.some || core_route_routes_ref_route_links_pair_equal(&a.value, &b.value));
}
int core_route_routes_ref_route_links_pair_option_compare(struct core_route_routes_ref_route_links_pair_option a, struct core_route_routes_ref_route_links_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_route_routes_ref_route_links_pair_compare(&a.value, &b.value);
}
struct size_section_ref_pair size_section_ref_pair_clone(struct size_section_ref_pair x) {
    return x;
}
bool size_section_ref_pair_equal(struct size_section_ref_pair a, struct size_section_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && section_equal(a.second, b.second)));
}
int size_section_ref_pair_compare(struct size_section_ref_pair a, struct size_section_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : section_compare(a.second, b.second));
}
struct size_section_ref_pair_option size_section_ref_pair_option_clone(struct size_section_ref_pair_option x) {
    return x;
}
bool size_section_ref_pair_option_equal(struct size_section_ref_pair_option a, struct size_section_ref_pair_option b) {
    return a.some == b.some && (!a.some || size_section_ref_pair_equal(a.value, b.value));
}
int size_section_ref_pair_option_compare(struct size_section_ref_pair_option a, struct size_section_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_section_ref_pair_compare(a.value, b.value);
}
struct size_section_ref_pair_list size_section_ref_pair_list_clone(struct size_section_ref_pair_list x) {
    struct size_section_ref_pair_list copy = COPY(x);
    return copy;
}
bool size_section_ref_pair_list_equal(struct size_section_ref_pair_list a, struct size_section_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_section_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_section_ref_pair_list_compare(struct size_section_ref_pair_list a, struct size_section_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_section_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dials_dial_option dials_dial_option_clone(struct dials_dial_option x) {
    return x;
}
bool dials_dial_option_equal(struct dials_dial_option a, struct dials_dial_option b) {
    return a.some == b.some && (!a.some || dials_dial_equal(&a.value, &b.value));
}
int dials_dial_option_compare(struct dials_dial_option a, struct dials_dial_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dials_dial_compare(&a.value, &b.value);
}
struct dials_dialed_option dials_dialed_option_clone(struct dials_dialed_option x) {
    struct dials_dialed_option copy = x;
    if (copy.some) copy.value = dials_dialed_clone(&copy.value);
    return copy;
}
bool dials_dialed_option_equal(struct dials_dialed_option a, struct dials_dialed_option b) {
    return a.some == b.some && (!a.some || dials_dialed_equal(&a.value, &b.value));
}
int dials_dialed_option_compare(struct dials_dialed_option a, struct dials_dialed_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dials_dialed_compare(&a.value, &b.value);
}
struct computed_declaration_dials_dialed_option_pair computed_declaration_dials_dialed_option_pair_clone(const struct computed_declaration_dials_dialed_option_pair *x) {
    struct computed_declaration_dials_dialed_option_pair copy = *x;
    copy.first = computed_declaration_clone(&copy.first);
    copy.second = dials_dialed_option_clone(copy.second);
    return copy;
}
bool computed_declaration_dials_dialed_option_pair_equal(const struct computed_declaration_dials_dialed_option_pair *a, const struct computed_declaration_dials_dialed_option_pair *b) {
    return computed_declaration_equal(&a->first, &b->first) && dials_dialed_option_equal(a->second, b->second);
}
int computed_declaration_dials_dialed_option_pair_compare(const struct computed_declaration_dials_dialed_option_pair *a, const struct computed_declaration_dials_dialed_option_pair *b) {
    int order = computed_declaration_compare(&a->first, &b->first);
    return order ? order : dials_dialed_option_compare(a->second, b->second);
}
struct computed_declaration_dials_dialed_option_pair_option computed_declaration_dials_dialed_option_pair_option_clone(struct computed_declaration_dials_dialed_option_pair_option x) {
    struct computed_declaration_dials_dialed_option_pair_option copy = x;
    if (copy.some) copy.value = computed_declaration_dials_dialed_option_pair_clone(&copy.value);
    return copy;
}
bool computed_declaration_dials_dialed_option_pair_option_equal(struct computed_declaration_dials_dialed_option_pair_option a, struct computed_declaration_dials_dialed_option_pair_option b) {
    return a.some == b.some && (!a.some || computed_declaration_dials_dialed_option_pair_equal(&a.value, &b.value));
}
int computed_declaration_dials_dialed_option_pair_option_compare(struct computed_declaration_dials_dialed_option_pair_option a, struct computed_declaration_dials_dialed_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return computed_declaration_dials_dialed_option_pair_compare(&a.value, &b.value);
}
struct computed_declaration_x2 computed_declaration_x2_clone(const struct computed_declaration_x2 *x) {
    struct computed_declaration_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = computed_declaration_clone(&copy.at[i]);
    return copy;
}
bool computed_declaration_x2_equal(const struct computed_declaration_x2 *a, const struct computed_declaration_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(computed_declaration_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int computed_declaration_x2_compare(const struct computed_declaration_x2 *a, const struct computed_declaration_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = computed_declaration_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct ramp_list_option ramp_list_option_clone(struct ramp_list_option x) {
    struct ramp_list_option copy = x;
    if (copy.some) copy.value = ramp_list_clone(copy.value);
    return copy;
}
bool ramp_list_option_equal(struct ramp_list_option a, struct ramp_list_option b) {
    return a.some == b.some && (!a.some || ramp_list_equal(a.value, b.value));
}
int ramp_list_option_compare(struct ramp_list_option a, struct ramp_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ramp_list_compare(a.value, b.value);
}
struct linear_fill_shared_option linear_fill_shared_option_clone(struct linear_fill_shared_option x) {
    struct linear_fill_shared_option copy = x;
    if (copy.some) copy.value = SHARE(copy.value);
    return copy;
}
bool linear_fill_shared_option_equal(struct linear_fill_shared_option a, struct linear_fill_shared_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && linear_fill_equal(a.value, b.value))));
}
int linear_fill_shared_option_compare(struct linear_fill_shared_option a, struct linear_fill_shared_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : linear_fill_compare(a.value, b.value));
}
struct motion_timeline_option motion_timeline_option_clone(struct motion_timeline_option x) {
    struct motion_timeline_option copy = x;
    if (copy.some) copy.value = motion_timeline_clone(&copy.value);
    return copy;
}
bool motion_timeline_option_equal(struct motion_timeline_option a, struct motion_timeline_option b) {
    return a.some == b.some && (!a.some || motion_timeline_equal(&a.value, &b.value));
}
int motion_timeline_option_compare(struct motion_timeline_option a, struct motion_timeline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return motion_timeline_compare(&a.value, &b.value);
}
struct computed_declaration_slice_list_pair computed_declaration_slice_list_pair_clone(const struct computed_declaration_slice_list_pair *x) {
    struct computed_declaration_slice_list_pair copy = *x;
    copy.first = computed_declaration_clone(&copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool computed_declaration_slice_list_pair_equal(const struct computed_declaration_slice_list_pair *a, const struct computed_declaration_slice_list_pair *b) {
    return computed_declaration_equal(&a->first, &b->first) && slice_list_equal(a->second, b->second);
}
int computed_declaration_slice_list_pair_compare(const struct computed_declaration_slice_list_pair *a, const struct computed_declaration_slice_list_pair *b) {
    int order = computed_declaration_compare(&a->first, &b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct computed_declaration_slice_list_pair_option computed_declaration_slice_list_pair_option_clone(struct computed_declaration_slice_list_pair_option x) {
    struct computed_declaration_slice_list_pair_option copy = x;
    if (copy.some) copy.value = computed_declaration_slice_list_pair_clone(&copy.value);
    return copy;
}
bool computed_declaration_slice_list_pair_option_equal(struct computed_declaration_slice_list_pair_option a, struct computed_declaration_slice_list_pair_option b) {
    return a.some == b.some && (!a.some || computed_declaration_slice_list_pair_equal(&a.value, &b.value));
}
int computed_declaration_slice_list_pair_option_compare(struct computed_declaration_slice_list_pair_option a, struct computed_declaration_slice_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return computed_declaration_slice_list_pair_compare(&a.value, &b.value);
}
struct accent_use_option accent_use_option_clone(struct accent_use_option x) {
    return x;
}
bool accent_use_option_equal(struct accent_use_option a, struct accent_use_option b) {
    return a.some == b.some && (!a.some || accent_use_equal(a.value, b.value));
}
int accent_use_option_compare(struct accent_use_option a, struct accent_use_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return accent_use_compare(a.value, b.value);
}
struct shadow_colour_option shadow_colour_option_clone(struct shadow_colour_option x) {
    return x;
}
bool shadow_colour_option_equal(struct shadow_colour_option a, struct shadow_colour_option b) {
    return a.some == b.some && (!a.some || shadow_colour_equal(a.value, b.value));
}
int shadow_colour_option_compare(struct shadow_colour_option a, struct shadow_colour_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shadow_colour_compare(a.value, b.value);
}
struct core_plan_links_admission_host_pair core_plan_links_admission_host_pair_clone(const struct core_plan_links_admission_host_pair *x) {
    struct core_plan_links_admission_host_pair copy = *x;
    copy.first = core_plan_links_clone(&copy.first);
    return copy;
}
bool core_plan_links_admission_host_pair_equal(const struct core_plan_links_admission_host_pair *a, const struct core_plan_links_admission_host_pair *b) {
    return core_plan_links_equal(&a->first, &b->first) && a->second == b->second;
}
int core_plan_links_admission_host_pair_compare(const struct core_plan_links_admission_host_pair *a, const struct core_plan_links_admission_host_pair *b) {
    int order = core_plan_links_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct sites_site_option sites_site_option_clone(struct sites_site_option x) {
    return x;
}
bool sites_site_option_equal(struct sites_site_option a, struct sites_site_option b) {
    return a.some == b.some && (!a.some || sites_site_equal(&a.value, &b.value));
}
int sites_site_option_compare(struct sites_site_option a, struct sites_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sites_site_compare(&a.value, &b.value);
}
struct native_band_x6 native_band_x6_clone(const struct native_band_x6 *x) {
    return *x;
}
bool native_band_x6_equal(const struct native_band_x6 *a, const struct native_band_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(native_band_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int native_band_x6_compare(const struct native_band_x6 *a, const struct native_band_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = native_band_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct state_session_ref_slot_id_pair state_session_ref_slot_id_pair_clone(struct state_session_ref_slot_id_pair x) {
    return x;
}
bool state_session_ref_slot_id_pair_equal(struct state_session_ref_slot_id_pair a, struct state_session_ref_slot_id_pair b) {
    return (a.first == b.first || (a.first && b.first && state_session_equal(a.first, b.first))) && slot_id_equal(a.second, b.second);
}
int state_session_ref_slot_id_pair_compare(struct state_session_ref_slot_id_pair a, struct state_session_ref_slot_id_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : state_session_compare(a.first, b.first));
    return order ? order : slot_id_compare(a.second, b.second);
}
struct state_session_ref_slot_id_pair_option state_session_ref_slot_id_pair_option_clone(struct state_session_ref_slot_id_pair_option x) {
    return x;
}
bool state_session_ref_slot_id_pair_option_equal(struct state_session_ref_slot_id_pair_option a, struct state_session_ref_slot_id_pair_option b) {
    return a.some == b.some && (!a.some || state_session_ref_slot_id_pair_equal(a.value, b.value));
}
int state_session_ref_slot_id_pair_option_compare(struct state_session_ref_slot_id_pair_option a, struct state_session_ref_slot_id_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return state_session_ref_slot_id_pair_compare(a.value, b.value);
}
struct native_report_option native_report_option_clone(struct native_report_option x) {
    struct native_report_option copy = x;
    if (copy.some) copy.value = native_report_clone(&copy.value);
    return copy;
}
bool native_report_option_equal(struct native_report_option a, struct native_report_option b) {
    return a.some == b.some && (!a.some || native_report_equal(&a.value, &b.value));
}
int native_report_option_compare(struct native_report_option a, struct native_report_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return native_report_compare(&a.value, &b.value);
}
struct boot_admitted_slice_result boot_admitted_slice_result_clone(const struct boot_admitted_slice_result *x) {
    struct boot_admitted_slice_result copy = *x;
    if (copy.ok) copy.value = boot_admitted_clone(&copy.value);
    return copy;
}
bool boot_admitted_slice_result_equal(const struct boot_admitted_slice_result *a, const struct boot_admitted_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? boot_admitted_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int boot_admitted_slice_result_compare(const struct boot_admitted_slice_result *a, const struct boot_admitted_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? boot_admitted_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct i32_option_boot_admitted_slice_result_pair i32_option_boot_admitted_slice_result_pair_clone(const struct i32_option_boot_admitted_slice_result_pair *x) {
    struct i32_option_boot_admitted_slice_result_pair copy = *x;
    copy.second = boot_admitted_slice_result_clone(&copy.second);
    return copy;
}
bool i32_option_boot_admitted_slice_result_pair_equal(const struct i32_option_boot_admitted_slice_result_pair *a, const struct i32_option_boot_admitted_slice_result_pair *b) {
    return i32_option_equal(a->first, b->first) && boot_admitted_slice_result_equal(&a->second, &b->second);
}
int i32_option_boot_admitted_slice_result_pair_compare(const struct i32_option_boot_admitted_slice_result_pair *a, const struct i32_option_boot_admitted_slice_result_pair *b) {
    int order = i32_option_compare(a->first, b->first);
    return order ? order : boot_admitted_slice_result_compare(&a->second, &b->second);
}
struct i32_option_boot_admitted_slice_result_pair_option i32_option_boot_admitted_slice_result_pair_option_clone(struct i32_option_boot_admitted_slice_result_pair_option x) {
    struct i32_option_boot_admitted_slice_result_pair_option copy = x;
    if (copy.some) copy.value = i32_option_boot_admitted_slice_result_pair_clone(&copy.value);
    return copy;
}
bool i32_option_boot_admitted_slice_result_pair_option_equal(struct i32_option_boot_admitted_slice_result_pair_option a, struct i32_option_boot_admitted_slice_result_pair_option b) {
    return a.some == b.some && (!a.some || i32_option_boot_admitted_slice_result_pair_equal(&a.value, &b.value));
}
int i32_option_boot_admitted_slice_result_pair_option_compare(struct i32_option_boot_admitted_slice_result_pair_option a, struct i32_option_boot_admitted_slice_result_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_option_boot_admitted_slice_result_pair_compare(&a.value, &b.value);
}
struct admission_site_set admission_site_set_clone(struct admission_site_set x) {
    struct admission_site_set copy = COPY(x);
    return copy;
}
bool admission_site_set_equal(struct admission_site_set a, struct admission_site_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(admission_site_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int admission_site_set_compare(struct admission_site_set a, struct admission_site_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = admission_site_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int admission_site_order(const void *a, const void *b) {
    return admission_site_compare((*(const struct admission_site *)a), (*(const struct admission_site *)b));
}
static bool baked_mounted_as_literal_baked__contains_fixed(void *self, uint32_t declaration);
static struct value_style_value_option baked_mounted_as_literal_baked__get(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value);
static bool baked_mounted_as_literal_baked__clears(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value);
static struct u32_option baked_mounted_as_literal_baked__paint(void *self, uint32_t declaration, uint16_t ordinal, struct literal_literal value);

static bool baked_mounted_as_literal_baked__contains_fixed(void *self, uint32_t declaration) {
#if !EXACT_CORE_PRODUCT
    return baked_mounted_contains_fixed(self, declaration);
#else
    (void)self;
    (void)declaration;
    return false;
#endif
}

static struct value_style_value_option baked_mounted_as_literal_baked__get(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value) {
    return baked_mounted_get(self, declaration, property, written, value);
}

static bool baked_mounted_as_literal_baked__clears(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value) {
    return baked_mounted_clears(self, declaration, property, written, value);
}

static struct u32_option baked_mounted_as_literal_baked__paint(void *self, uint32_t declaration, uint16_t ordinal, struct literal_literal value) {
    return baked_mounted_baked_paint(self, declaration, ordinal, value);
}

struct literal_baked baked_mounted_as_literal_baked(const struct baked_mounted *self) {
    return (struct literal_baked){
        .self = (void *)self,
        .contains_fixed = baked_mounted_as_literal_baked__contains_fixed,
        .get = baked_mounted_as_literal_baked__get,
        .clears = baked_mounted_as_literal_baked__clears,
        .paint = baked_mounted_as_literal_baked__paint,
    };
}

static bool baked_values_as_literal_baked__contains_fixed(void *self, uint32_t declaration);
static struct value_style_value_option baked_values_as_literal_baked__get(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value);
static bool baked_values_as_literal_baked__clears(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value);
static struct u32_option baked_values_as_literal_baked__paint(void *self, uint32_t declaration, uint16_t ordinal, struct literal_literal value);

static bool baked_values_as_literal_baked__contains_fixed(void *self, uint32_t declaration) {
    (void)self;
    (void)declaration;
    return false;
}

static struct value_style_value_option baked_values_as_literal_baked__get(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value) {
    return baked_values_get(self, declaration, property, written, value);
}

static bool baked_values_as_literal_baked__clears(void *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value) {
    return baked_values_clears(self, declaration, property, written, value);
}

static struct u32_option baked_values_as_literal_baked__paint(void *self, uint32_t declaration, uint16_t ordinal, struct literal_literal value) {
    return baked_values_paint(self, declaration, ordinal, value);
}

struct literal_baked baked_values_as_literal_baked(const struct baked_values *self) {
    return (struct literal_baked){
        .self = (void *)self,
        .contains_fixed = baked_values_as_literal_baked__contains_fixed,
        .get = baked_values_as_literal_baked__get,
        .clears = baked_values_as_literal_baked__clears,
        .paint = baked_values_as_literal_baked__paint,
    };
}

struct image_as_core_eval_scope_with {
    uint32_t select;
    struct image *self;
};

static bool image_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool image_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *image_as_core_eval_scope__routes(void *self);
static void image_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option image_as_core_eval_scope__clock(void *self);
static bool image_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool image_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option image_as_core_eval_scope__slot_changes(void *self);
static bool image_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option image_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *image_as_core_eval_scope__shareable(void *self);
static struct cache_shared *image_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option image_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool image_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool image_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool image_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool image_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool image_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool image_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool image_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void image_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option image_as_core_eval_scope__siblings(void *self);
static struct size_set *image_as_core_eval_scope__reads(void *self);

static bool image_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_component_prop(with_->select, with_->self, plan, derive, pc, depth, out, error);
}

static bool image_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *image_as_core_eval_scope__routes(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_routes(with_->select, with_->self);
}

static void image_as_core_eval_scope__note_route_reset(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    image_note_route_reset(with_->select, with_->self);
}

static struct f64_option image_as_core_eval_scope__clock(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_clock(with_->select, with_->self);
}

static bool image_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_geometry(with_->select, with_->self, op, args, pc, out, error);
}

static bool image_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    (void)self;
    (void)entry;
    (void)out;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
    return false;
}

static bool image_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_slot(with_->select, with_->self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option image_as_core_eval_scope__slot_changes(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_slot_changes(with_->select, with_->self);
}

static bool image_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_derive(with_->select, with_->self, index, pc, out, error);
}

static bool image_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_resource(with_->select, with_->self, index, part, pc, out, error);
}

static struct core_eval_step_list_option image_as_core_eval_scope__executable(void *self, uint32_t id) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_executable(with_->select, with_->self, id);
}

static struct shareable *image_as_core_eval_scope__shareable(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_shareable(with_->select, with_->self);
}

static struct cache_shared *image_as_core_eval_scope__values(void *self, struct u32_option region) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_values(with_->select, with_->self, region);
}

static struct u16_option image_as_core_eval_scope__cut(void *self, struct u32_option region) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_cut(with_->select, with_->self, region);
}

static bool image_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_param(with_->select, with_->self, index, pc, out, error);
}

static bool image_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_index(with_->select, with_->self, depth, pc, out, error);
}

static bool image_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_bound(with_->select, with_->self, depth, pc, out, error);
}

static bool image_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_item(with_->select, with_->self, depth, pc, out, error);
}

static bool image_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_store(with_->select, with_->self, slot, arg2, pc, error);
}

static bool image_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_demand(with_->select, with_->self, resource, demand, pc, error);
}

static bool image_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_mutation(with_->select, with_->self, index, failed, pc, out, error);
}

static bool image_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_resource_failure(with_->select, with_->self, index, pc, out, error);
}

static bool image_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_mutation_failure(with_->select, with_->self, index, pc, out, error);
}

static bool image_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_send(with_->select, with_->self, index, source, args, pc, error);
}

static bool image_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_send_key(with_->select, with_->self, key, pc, error);
}

static bool image_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_command(with_->select, with_->self, name, args, pc, error);
}

static bool image_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_call_action_prop(with_->select, with_->self, prop, args, pc, error);
}

static void image_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    const struct image_as_core_eval_scope_with *with_ = self;
    image_refuse(with_->select, with_->self, intent, message);
}

static struct siblings_plan_value_mut_size_set_mut_pair_option image_as_core_eval_scope__siblings(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_siblings(with_->select, with_->self);
}

static struct size_set *image_as_core_eval_scope__reads(void *self) {
    const struct image_as_core_eval_scope_with *with_ = self;
    return image_reads(with_->select, with_->self);
}

struct core_eval_scope image_as_core_eval_scope(uint32_t select, const struct image *self) {
    return (struct core_eval_scope){
        .self = BOX((struct image_as_core_eval_scope_with){select, (struct image *)self}),
        .component_prop = image_as_core_eval_scope__component_prop,
        .indexes_derives = image_as_core_eval_scope__indexes_derives,
        .routes = image_as_core_eval_scope__routes,
        .note_route_reset = image_as_core_eval_scope__note_route_reset,
        .clock = image_as_core_eval_scope__clock,
        .geometry = image_as_core_eval_scope__geometry,
        .enter_visit = image_as_core_eval_scope__enter_visit,
        .slot = image_as_core_eval_scope__slot,
        .slot_changes = image_as_core_eval_scope__slot_changes,
        .derive = image_as_core_eval_scope__derive,
        .resource = image_as_core_eval_scope__resource,
        .executable = image_as_core_eval_scope__executable,
        .shareable = image_as_core_eval_scope__shareable,
        .values = image_as_core_eval_scope__values,
        .cut = image_as_core_eval_scope__cut,
        .param = image_as_core_eval_scope__param,
        .index = image_as_core_eval_scope__index,
        .bound = image_as_core_eval_scope__bound,
        .item = image_as_core_eval_scope__item,
        .store = image_as_core_eval_scope__store,
        .demand = image_as_core_eval_scope__demand,
        .mutation = image_as_core_eval_scope__mutation,
        .resource_failure = image_as_core_eval_scope__resource_failure,
        .mutation_failure = image_as_core_eval_scope__mutation_failure,
        .send = image_as_core_eval_scope__send,
        .send_key = image_as_core_eval_scope__send_key,
        .command = image_as_core_eval_scope__command,
        .call_action_prop = image_as_core_eval_scope__call_action_prop,
        .refuse = image_as_core_eval_scope__refuse,
        .siblings = image_as_core_eval_scope__siblings,
        .reads = image_as_core_eval_scope__reads,
    };
}

static bool visits_frame_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *visits_frame_as_core_eval_scope__routes(void *self);
static void visits_frame_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option visits_frame_as_core_eval_scope__clock(void *self);
static bool visits_frame_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option visits_frame_as_core_eval_scope__slot_changes(void *self);
static bool visits_frame_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option visits_frame_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *visits_frame_as_core_eval_scope__shareable(void *self);
static struct cache_shared *visits_frame_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option visits_frame_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool visits_frame_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool visits_frame_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool visits_frame_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool visits_frame_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool visits_frame_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool visits_frame_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool visits_frame_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void visits_frame_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option visits_frame_as_core_eval_scope__siblings(void *self);
static struct size_set *visits_frame_as_core_eval_scope__reads(void *self);

static bool visits_frame_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    (void)self;
    (void)plan;
    (void)derive;
    (void)pc;
    (void)depth;
    (void)error;
    *out = (struct plan_value_option){};
    return true;
}

static bool visits_frame_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *visits_frame_as_core_eval_scope__routes(void *self) {
    return visits_frame_routes(self);
}

static void visits_frame_as_core_eval_scope__note_route_reset(void *self) {
    (void)self;
}

static struct f64_option visits_frame_as_core_eval_scope__clock(void *self) {
    return visits_frame_clock(self);
}

static bool visits_frame_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)op;
    (void)args;
    (void)out;
    *error = (struct trap){TRAP_MISSING_CAPABILITY, .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool visits_frame_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    return visits_frame_enter_visit(self, entry, out, error);
}

static bool visits_frame_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option visits_frame_as_core_eval_scope__slot_changes(void *self) {
    (void)self;
    return (struct bindings_source_plan_value_list_size_plan_value_map_pair_option){};
}

static bool visits_frame_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_derive(self, index, pc, out, error);
}

static bool visits_frame_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_resource(self, index, part, pc, out, error);
}

static struct core_eval_step_list_option visits_frame_as_core_eval_scope__executable(void *self, uint32_t id) {
    return visits_frame_executable(self, id);
}

static struct shareable *visits_frame_as_core_eval_scope__shareable(void *self) {
    (void)self;
    return nullptr;
}

static struct cache_shared *visits_frame_as_core_eval_scope__values(void *self, struct u32_option region) {
    (void)self;
    (void)region;
    return nullptr;
}

static struct u16_option visits_frame_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return visits_frame_cut(self, region);
}

static bool visits_frame_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
    return false;
}

static bool visits_frame_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool visits_frame_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool visits_frame_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_item(self, depth, pc, out, error);
}

static bool visits_frame_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    (void)self;
    (void)arg2;
    *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
    return false;
}

static bool visits_frame_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    (void)self;
    (void)resource;
    (void)demand;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool visits_frame_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_mutation(self, index, failed, pc, out, error);
}

static bool visits_frame_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_resource_failure(self, index, pc, out, error);
}

static bool visits_frame_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return visits_frame_mutation_failure(self, index, pc, out, error);
}

static bool visits_frame_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)index;
    (void)source;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool visits_frame_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    (void)self;
    (void)key;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool visits_frame_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)name;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool visits_frame_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)prop;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static void visits_frame_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    (void)self;
    (void)intent;
    (void)message;
}

static struct siblings_plan_value_mut_size_set_mut_pair_option visits_frame_as_core_eval_scope__siblings(void *self) {
    (void)self;
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct size_set *visits_frame_as_core_eval_scope__reads(void *self) {
    return visits_frame_reads(self);
}

struct core_eval_scope visits_frame_as_core_eval_scope(const struct visits_frame *self) {
    return (struct core_eval_scope){
        .self = (void *)self,
        .component_prop = visits_frame_as_core_eval_scope__component_prop,
        .indexes_derives = visits_frame_as_core_eval_scope__indexes_derives,
        .routes = visits_frame_as_core_eval_scope__routes,
        .note_route_reset = visits_frame_as_core_eval_scope__note_route_reset,
        .clock = visits_frame_as_core_eval_scope__clock,
        .geometry = visits_frame_as_core_eval_scope__geometry,
        .enter_visit = visits_frame_as_core_eval_scope__enter_visit,
        .slot = visits_frame_as_core_eval_scope__slot,
        .slot_changes = visits_frame_as_core_eval_scope__slot_changes,
        .derive = visits_frame_as_core_eval_scope__derive,
        .resource = visits_frame_as_core_eval_scope__resource,
        .executable = visits_frame_as_core_eval_scope__executable,
        .shareable = visits_frame_as_core_eval_scope__shareable,
        .values = visits_frame_as_core_eval_scope__values,
        .cut = visits_frame_as_core_eval_scope__cut,
        .param = visits_frame_as_core_eval_scope__param,
        .index = visits_frame_as_core_eval_scope__index,
        .bound = visits_frame_as_core_eval_scope__bound,
        .item = visits_frame_as_core_eval_scope__item,
        .store = visits_frame_as_core_eval_scope__store,
        .demand = visits_frame_as_core_eval_scope__demand,
        .mutation = visits_frame_as_core_eval_scope__mutation,
        .resource_failure = visits_frame_as_core_eval_scope__resource_failure,
        .mutation_failure = visits_frame_as_core_eval_scope__mutation_failure,
        .send = visits_frame_as_core_eval_scope__send,
        .send_key = visits_frame_as_core_eval_scope__send_key,
        .command = visits_frame_as_core_eval_scope__command,
        .call_action_prop = visits_frame_as_core_eval_scope__call_action_prop,
        .refuse = visits_frame_as_core_eval_scope__refuse,
        .siblings = visits_frame_as_core_eval_scope__siblings,
        .reads = visits_frame_as_core_eval_scope__reads,
    };
}

static struct style_site_lookup baked_mounted_as_operands__sheet_headers(void *self);
static struct paint_rows *baked_mounted_as_operands__paint(void *self);
static struct paint_rows *baked_mounted_as_operands__paint_mut(void *self);
static struct literal_baked *baked_mounted_as_operands__values(void *self);

static struct style_site_lookup baked_mounted_as_operands__sheet_headers(void *self) {
    return baked_mounted_sheet_headers(self);
}

static struct paint_rows *baked_mounted_as_operands__paint(void *self) {
    return baked_mounted_operands_paint(self);
}

static struct paint_rows *baked_mounted_as_operands__paint_mut(void *self) {
    return baked_mounted_paint_mut(self);
}

static struct literal_baked *baked_mounted_as_operands__values(void *self) {
    return baked_mounted_values(self);
}

struct operands baked_mounted_as_operands(const struct baked_mounted *self) {
    return (struct operands){
        .self = (void *)self,
        .sheet_headers = baked_mounted_as_operands__sheet_headers,
        .paint = baked_mounted_as_operands__paint,
        .paint_mut = baked_mounted_as_operands__paint_mut,
        .values = baked_mounted_as_operands__values,
    };
}

static bool alternatives_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error);

static bool alternatives_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error) {
    return alternatives_publish(self, value, write, error);
}

struct bound_style alternatives_as_bound_style(const struct alternatives *self) {
    return (struct bound_style){
        .self = (void *)self,
        .publish = alternatives_as_bound_style__publish,
    };
}

static bool border_binding_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error);

static bool border_binding_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error) {
    return border_binding_publish(self, value, write, error);
}

struct bound_style border_binding_as_bound_style(const struct border_binding *self) {
    return (struct bound_style){
        .self = (void *)self,
        .publish = border_binding_as_bound_style__publish,
    };
}

static bool dynamic_choice_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error);

static bool dynamic_choice_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error) {
    return dynamic_choice_publish(self, value, write, error);
}

struct bound_style dynamic_choice_as_bound_style(const struct dynamic_choice *self) {
    return (struct bound_style){
        .self = (void *)self,
        .publish = dynamic_choice_as_bound_style__publish,
    };
}

static bool dynamic_style_callback_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error);

static bool dynamic_style_callback_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error) {
    return dynamic_style_callback_publish(self, value, write, error);
}

struct bound_style dynamic_style_callback_as_bound_style(const struct dynamic_style_callback *self) {
    return (struct bound_style){
        .self = (void *)self,
        .publish = dynamic_style_callback_as_bound_style__publish,
    };
}

#if !EXACT_CORE_PRODUCT
static bool lenient_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error);

static bool lenient_as_bound_style__publish(void *self, const struct plan_value *value, struct style_write write, struct core_fault *error) {
    return lenient_publish(self, value, write, error);
}

struct bound_style lenient_as_bound_style(const struct lenient *self) {
    return (struct bound_style){
        .self = (void *)self,
        .publish = lenient_as_bound_style__publish,
    };
}

#endif

static bool forest_sites_as_core_plan_rows_placement__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent);
static bool forest_sites_as_core_plan_rows_placement__beside(void *self, uint32_t region);
static struct size_option forest_sites_as_core_plan_rows_placement__roots(void *self);
static bool forest_sites_as_core_plan_rows_placement__tracks_owned(void *self);
static struct row_style_option *forest_sites_as_core_plan_rows_placement__row_style(void *self, uint32_t region);
static void forest_sites_as_core_plan_rows_placement__entered_fill(void *self);
static bool forest_sites_as_core_plan_rows_placement__keeps_window(void *self, uint32_t region);
static void forest_sites_as_core_plan_rows_placement__begin(void *self);
static bool forest_sites_as_core_plan_rows_placement__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error);
static void forest_sites_as_core_plan_rows_placement__release_outer(void *self, size_t bytes);
static size_t forest_sites_as_core_plan_rows_placement__outer_bytes(void *self);
static bool forest_sites_as_core_plan_rows_placement__retain(void *self, struct slice path, size_t outer);
static void forest_sites_as_core_plan_rows_placement__panel_facts(void *self, struct any facts);
static bool forest_sites_as_core_plan_rows_placement__collects_panel_facts(void *self);
static struct any_list_option forest_sites_as_core_plan_rows_placement__window_facts(void *self, struct slice node);
static bool forest_sites_as_core_plan_rows_placement__selects_panels(void *self);
static bool forest_sites_as_core_plan_rows_placement__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
static bool forest_sites_as_core_plan_rows_placement__placed(void *self, struct slice key, struct slot_id id);
static void forest_sites_as_core_plan_rows_placement__replaced(void *self, struct slot_id_list ids);
static void forest_sites_as_core_plan_rows_placement__retiring(void *self, struct slot_id_list ids);
static void forest_sites_as_core_plan_rows_placement__released(void *self, struct slot_id_list ids);
static bool forest_sites_as_core_plan_rows_placement__schedules(void *self);
static bool forest_sites_as_core_plan_rows_placement__before_kept(void *self, const struct plan *plan, struct slot_id node, struct u32_option child, struct core_eval_scope *scope, const struct core_turn *turn, struct trap *error);

static bool forest_sites_as_core_plan_rows_placement__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent) {
    return forest_sites_keeps(self, plan, region, needs_parent);
}

static bool forest_sites_as_core_plan_rows_placement__beside(void *self, uint32_t region) {
    (void)self;
    (void)region;
    return false;
}

static struct size_option forest_sites_as_core_plan_rows_placement__roots(void *self) {
    (void)self;
    return (struct size_option){};
}

static bool forest_sites_as_core_plan_rows_placement__tracks_owned(void *self) {
    return forest_sites_tracks_owned(self);
}

static struct row_style_option *forest_sites_as_core_plan_rows_placement__row_style(void *self, uint32_t region) {
    (void)self;
    (void)region;
    return nullptr;
}

static void forest_sites_as_core_plan_rows_placement__entered_fill(void *self) {
    forest_sites_entered_fill(self);
}

static bool forest_sites_as_core_plan_rows_placement__keeps_window(void *self, uint32_t region) {
    return forest_sites_keeps_window(self, region);
}

static void forest_sites_as_core_plan_rows_placement__begin(void *self) {
    forest_sites_begin(self);
}

static bool forest_sites_as_core_plan_rows_placement__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error) {
    return forest_sites_charge_outer(self, p, bytes, error);
}

static void forest_sites_as_core_plan_rows_placement__release_outer(void *self, size_t bytes) {
    forest_sites_release_outer(self, bytes);
}

static size_t forest_sites_as_core_plan_rows_placement__outer_bytes(void *self) {
    return forest_sites_outer_bytes(self);
}

static bool forest_sites_as_core_plan_rows_placement__retain(void *self, struct slice path, size_t outer) {
    return forest_sites_retain(self, path, outer);
}

static void forest_sites_as_core_plan_rows_placement__panel_facts(void *self, struct any facts) {
    forest_sites_panel_facts(self, facts);
}

static bool forest_sites_as_core_plan_rows_placement__collects_panel_facts(void *self) {
    return forest_sites_collects_panel_facts(self);
}

static struct any_list_option forest_sites_as_core_plan_rows_placement__window_facts(void *self, struct slice node) {
    return forest_sites_window_facts(self, node);
}

static bool forest_sites_as_core_plan_rows_placement__selects_panels(void *self) {
    return forest_sites_selects_panels(self);
}

static bool forest_sites_as_core_plan_rows_placement__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    return forest_sites_render(self, forest, site, p, scope, writes, live, out, error);
}

static bool forest_sites_as_core_plan_rows_placement__placed(void *self, struct slice key, struct slot_id id) {
    return forest_sites_placed(self, key, id);
}

static void forest_sites_as_core_plan_rows_placement__replaced(void *self, struct slot_id_list ids) {
    forest_sites_replaced(self, ids);
}

static void forest_sites_as_core_plan_rows_placement__retiring(void *self, struct slot_id_list ids) {
    forest_sites_retiring(self, ids);
}

static void forest_sites_as_core_plan_rows_placement__released(void *self, struct slot_id_list ids) {
    forest_sites_released(self, ids);
}

static bool forest_sites_as_core_plan_rows_placement__schedules(void *self) {
    return forest_sites_schedules(self);
}

static bool forest_sites_as_core_plan_rows_placement__before_kept(void *self, const struct plan *plan, struct slot_id node, struct u32_option child, struct core_eval_scope *scope, const struct core_turn *turn, struct trap *error) {
    return forest_sites_before_kept(self, plan, node, child, scope, turn, error);
}

struct core_plan_rows_placement forest_sites_as_core_plan_rows_placement(const struct forest_sites *self) {
    return (struct core_plan_rows_placement){
        .self = (void *)self,
        .keeps = forest_sites_as_core_plan_rows_placement__keeps,
        .beside = forest_sites_as_core_plan_rows_placement__beside,
        .roots = forest_sites_as_core_plan_rows_placement__roots,
        .tracks_owned = forest_sites_as_core_plan_rows_placement__tracks_owned,
        .row_style = forest_sites_as_core_plan_rows_placement__row_style,
        .entered_fill = forest_sites_as_core_plan_rows_placement__entered_fill,
        .keeps_window = forest_sites_as_core_plan_rows_placement__keeps_window,
        .begin = forest_sites_as_core_plan_rows_placement__begin,
        .charge_outer = forest_sites_as_core_plan_rows_placement__charge_outer,
        .release_outer = forest_sites_as_core_plan_rows_placement__release_outer,
        .outer_bytes = forest_sites_as_core_plan_rows_placement__outer_bytes,
        .retain = forest_sites_as_core_plan_rows_placement__retain,
        .panel_facts = forest_sites_as_core_plan_rows_placement__panel_facts,
        .collects_panel_facts = forest_sites_as_core_plan_rows_placement__collects_panel_facts,
        .window_facts = forest_sites_as_core_plan_rows_placement__window_facts,
        .selects_panels = forest_sites_as_core_plan_rows_placement__selects_panels,
        .render = forest_sites_as_core_plan_rows_placement__render,
        .placed = forest_sites_as_core_plan_rows_placement__placed,
        .replaced = forest_sites_as_core_plan_rows_placement__replaced,
        .retiring = forest_sites_as_core_plan_rows_placement__retiring,
        .released = forest_sites_as_core_plan_rows_placement__released,
        .schedules = forest_sites_as_core_plan_rows_placement__schedules,
        .before_kept = forest_sites_as_core_plan_rows_placement__before_kept,
    };
}

static struct core_plan_rows_placement *forest_sites_as_window_hook__borrow(void *self);

static struct core_plan_rows_placement *forest_sites_as_window_hook__borrow(void *self) {
    return forest_sites_borrow(self);
}

struct window_hook forest_sites_as_window_hook(const struct forest_sites *self) {
    return (struct window_hook){
        .self = (void *)self,
        .borrow = forest_sites_as_window_hook__borrow,
    };
}

static struct slice_option list_standing_as_template_kept__identity(void *self, size_t index, const struct plan_value *key);
static struct size_option list_standing_as_template_kept__stands(void *self, size_t index, const struct plan_value *item);
static struct slice list_standing_as_template_kept__at(void *self, size_t index);
static struct size_option list_standing_as_template_kept__unique_len(void *self, bool appending);
static struct size_option list_standing_as_template_kept__identity_index(void *self, struct slice arg1);
static size_t list_standing_as_template_kept__charged(void *self);

static struct slice_option list_standing_as_template_kept__identity(void *self, size_t index, const struct plan_value *key) {
    return list_standing_identity(self, index, key);
}

static struct size_option list_standing_as_template_kept__stands(void *self, size_t index, const struct plan_value *item) {
    return list_standing_stands(self, index, item);
}

static struct slice list_standing_as_template_kept__at(void *self, size_t index) {
    return list_standing_at(self, index);
}

static struct size_option list_standing_as_template_kept__unique_len(void *self, bool appending) {
    return list_standing_unique_len(self, appending);
}

static struct size_option list_standing_as_template_kept__identity_index(void *self, struct slice arg1) {
    return list_standing_identity_index(self, arg1);
}

static size_t list_standing_as_template_kept__charged(void *self) {
    (void)self;
    return 0;
}

struct template_kept list_standing_as_template_kept(const struct list_standing *self) {
    return (struct template_kept){
        .self = (void *)self,
        .identity = list_standing_as_template_kept__identity,
        .stands = list_standing_as_template_kept__stands,
        .at = list_standing_as_template_kept__at,
        .unique_len = list_standing_as_template_kept__unique_len,
        .identity_index = list_standing_as_template_kept__identity_index,
        .charged = list_standing_as_template_kept__charged,
    };
}

static struct slice_option recurring_as_template_kept__identity(void *self, size_t index, const struct plan_value *key);
static struct size_option recurring_as_template_kept__stands(void *self, size_t index, const struct plan_value *item);
static struct slice recurring_as_template_kept__at(void *self, size_t index);
static struct size_option recurring_as_template_kept__unique_len(void *self, bool appending);
static struct size_option recurring_as_template_kept__identity_index(void *self, struct slice arg1);
static size_t recurring_as_template_kept__charged(void *self);

static struct slice_option recurring_as_template_kept__identity(void *self, size_t index, const struct plan_value *key) {
    return recurring_identity(self, index, key);
}

static struct size_option recurring_as_template_kept__stands(void *self, size_t index, const struct plan_value *item) {
    return recurring_stands(self, index, item);
}

static struct slice recurring_as_template_kept__at(void *self, size_t index) {
    return recurring_at(self, index);
}

static struct size_option recurring_as_template_kept__unique_len(void *self, bool appending) {
    return recurring_unique_len(self, appending);
}

static struct size_option recurring_as_template_kept__identity_index(void *self, struct slice arg1) {
    return recurring_identity_index(self, arg1);
}

static size_t recurring_as_template_kept__charged(void *self) {
    (void)self;
    return 0;
}

struct template_kept recurring_as_template_kept(const struct recurring *self) {
    return (struct template_kept){
        .self = (void *)self,
        .identity = recurring_as_template_kept__identity,
        .stands = recurring_as_template_kept__stands,
        .at = recurring_as_template_kept__at,
        .unique_len = recurring_as_template_kept__unique_len,
        .identity_index = recurring_as_template_kept__identity_index,
        .charged = recurring_as_template_kept__charged,
    };
}

static struct slice_option section_standing_as_template_kept__identity(void *self, size_t index, const struct plan_value *key);
static struct size_option section_standing_as_template_kept__stands(void *self, size_t index, const struct plan_value *item);
static struct slice section_standing_as_template_kept__at(void *self, size_t index);
static struct size_option section_standing_as_template_kept__unique_len(void *self, bool appending);
static struct size_option section_standing_as_template_kept__identity_index(void *self, struct slice arg1);
static size_t section_standing_as_template_kept__charged(void *self);

static struct slice_option section_standing_as_template_kept__identity(void *self, size_t index, const struct plan_value *key) {
    return section_standing_identity(self, index, key);
}

static struct size_option section_standing_as_template_kept__stands(void *self, size_t index, const struct plan_value *item) {
    return section_standing_stands(self, index, item);
}

static struct slice section_standing_as_template_kept__at(void *self, size_t index) {
    return section_standing_at(self, index);
}

static struct size_option section_standing_as_template_kept__unique_len(void *self, bool appending) {
    (void)self;
    (void)appending;
    return (struct size_option){};
}

static struct size_option section_standing_as_template_kept__identity_index(void *self, struct slice arg1) {
    (void)self;
    (void)arg1;
    return (struct size_option){};
}

static size_t section_standing_as_template_kept__charged(void *self) {
    (void)self;
    return 0;
}

struct template_kept section_standing_as_template_kept(const struct section_standing *self) {
    return (struct template_kept){
        .self = (void *)self,
        .identity = section_standing_as_template_kept__identity,
        .stands = section_standing_as_template_kept__stands,
        .at = section_standing_as_template_kept__at,
        .unique_len = section_standing_as_template_kept__unique_len,
        .identity_index = section_standing_as_template_kept__identity_index,
        .charged = section_standing_as_template_kept__charged,
    };
}

static bool forest_sites_as_sole__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent);
static bool forest_sites_as_sole__beside(void *self, uint32_t region);
static struct size_option forest_sites_as_sole__roots(void *self);
static bool forest_sites_as_sole__tracks_owned(void *self);
static struct row_style_option *forest_sites_as_sole__row_style(void *self, uint32_t region);
static void forest_sites_as_sole__entered_fill(void *self);
static bool forest_sites_as_sole__keeps_window(void *self, uint32_t region);
static void forest_sites_as_sole__begin(void *self);
static bool forest_sites_as_sole__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error);
static void forest_sites_as_sole__release_outer(void *self, size_t bytes);
static size_t forest_sites_as_sole__outer_bytes(void *self);
static bool forest_sites_as_sole__retain(void *self, struct slice path, size_t outer);
static void forest_sites_as_sole__panel_facts(void *self, struct any facts);
static bool forest_sites_as_sole__collects_panel_facts(void *self);
static struct any_list_option forest_sites_as_sole__window_facts(void *self, struct slice node);
static bool forest_sites_as_sole__selects_panels(void *self);
static bool forest_sites_as_sole__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);

static bool forest_sites_as_sole__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent) {
    return forest_sites_keeps(self, plan, region, needs_parent);
}

static bool forest_sites_as_sole__beside(void *self, uint32_t region) {
    (void)self;
    (void)region;
    return false;
}

static struct size_option forest_sites_as_sole__roots(void *self) {
    (void)self;
    return (struct size_option){};
}

static bool forest_sites_as_sole__tracks_owned(void *self) {
    return forest_sites_tracks_owned(self);
}

static struct row_style_option *forest_sites_as_sole__row_style(void *self, uint32_t region) {
    (void)self;
    (void)region;
    return nullptr;
}

static void forest_sites_as_sole__entered_fill(void *self) {
    forest_sites_entered_fill(self);
}

static bool forest_sites_as_sole__keeps_window(void *self, uint32_t region) {
    return forest_sites_keeps_window(self, region);
}

static void forest_sites_as_sole__begin(void *self) {
    forest_sites_begin(self);
}

static bool forest_sites_as_sole__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error) {
    return forest_sites_charge_outer(self, p, bytes, error);
}

static void forest_sites_as_sole__release_outer(void *self, size_t bytes) {
    forest_sites_release_outer(self, bytes);
}

static size_t forest_sites_as_sole__outer_bytes(void *self) {
    return forest_sites_outer_bytes(self);
}

static bool forest_sites_as_sole__retain(void *self, struct slice path, size_t outer) {
    return forest_sites_retain(self, path, outer);
}

static void forest_sites_as_sole__panel_facts(void *self, struct any facts) {
    forest_sites_panel_facts(self, facts);
}

static bool forest_sites_as_sole__collects_panel_facts(void *self) {
    return forest_sites_collects_panel_facts(self);
}

static struct any_list_option forest_sites_as_sole__window_facts(void *self, struct slice node) {
    return forest_sites_window_facts(self, node);
}

static bool forest_sites_as_sole__selects_panels(void *self) {
    return forest_sites_selects_panels(self);
}

static bool forest_sites_as_sole__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    return forest_sites_render(self, forest, site, p, scope, writes, live, out, error);
}

struct sole forest_sites_as_sole(const struct forest_sites *self) {
    return (struct sole){
        .self = (void *)self,
        .keeps = forest_sites_as_sole__keeps,
        .beside = forest_sites_as_sole__beside,
        .roots = forest_sites_as_sole__roots,
        .tracks_owned = forest_sites_as_sole__tracks_owned,
        .row_style = forest_sites_as_sole__row_style,
        .entered_fill = forest_sites_as_sole__entered_fill,
        .keeps_window = forest_sites_as_sole__keeps_window,
        .begin = forest_sites_as_sole__begin,
        .charge_outer = forest_sites_as_sole__charge_outer,
        .release_outer = forest_sites_as_sole__release_outer,
        .outer_bytes = forest_sites_as_sole__outer_bytes,
        .retain = forest_sites_as_sole__retain,
        .panel_facts = forest_sites_as_sole__panel_facts,
        .collects_panel_facts = forest_sites_as_sole__collects_panel_facts,
        .window_facts = forest_sites_as_sole__window_facts,
        .selects_panels = forest_sites_as_sole__selects_panels,
        .render = forest_sites_as_sole__render,
    };
}

static bool rows_nest_as_sole__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent);
static bool rows_nest_as_sole__beside(void *self, uint32_t region);
static struct size_option rows_nest_as_sole__roots(void *self);
static bool rows_nest_as_sole__tracks_owned(void *self);
static struct row_style_option *rows_nest_as_sole__row_style(void *self, uint32_t region);
static void rows_nest_as_sole__entered_fill(void *self);
static bool rows_nest_as_sole__keeps_window(void *self, uint32_t region);
static void rows_nest_as_sole__begin(void *self);
static bool rows_nest_as_sole__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error);
static void rows_nest_as_sole__release_outer(void *self, size_t bytes);
static size_t rows_nest_as_sole__outer_bytes(void *self);
static bool rows_nest_as_sole__retain(void *self, struct slice path, size_t outer);
static void rows_nest_as_sole__panel_facts(void *self, struct any facts);
static bool rows_nest_as_sole__collects_panel_facts(void *self);
static struct any_list_option rows_nest_as_sole__window_facts(void *self, struct slice node);
static bool rows_nest_as_sole__selects_panels(void *self);
static bool rows_nest_as_sole__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);

static bool rows_nest_as_sole__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent) {
    return rows_nest_keeps(self, plan, region, needs_parent);
}

static bool rows_nest_as_sole__beside(void *self, uint32_t region) {
    return rows_nest_beside(self, region);
}

static struct size_option rows_nest_as_sole__roots(void *self) {
    return rows_nest_roots(self);
}

static bool rows_nest_as_sole__tracks_owned(void *self) {
    return rows_nest_tracks_owned(self);
}

static struct row_style_option *rows_nest_as_sole__row_style(void *self, uint32_t region) {
    (void)self;
    (void)region;
    return nullptr;
}

static void rows_nest_as_sole__entered_fill(void *self) {
    rows_nest_entered_fill(self);
}

static bool rows_nest_as_sole__keeps_window(void *self, uint32_t region) {
    return rows_nest_keeps_window(self, region);
}

static void rows_nest_as_sole__begin(void *self) {
    rows_nest_begin(self);
}

static bool rows_nest_as_sole__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error) {
    return rows_nest_charge_outer(self, p, bytes, error);
}

static void rows_nest_as_sole__release_outer(void *self, size_t bytes) {
    rows_nest_release_outer(self, bytes);
}

static size_t rows_nest_as_sole__outer_bytes(void *self) {
    (void)self;
    return 0;
}

static bool rows_nest_as_sole__retain(void *self, struct slice path, size_t outer) {
    return rows_nest_retain(self, path, outer);
}

static void rows_nest_as_sole__panel_facts(void *self, struct any facts) {
    rows_nest_panel_facts(self, facts);
}

static bool rows_nest_as_sole__collects_panel_facts(void *self) {
    return rows_nest_collects_panel_facts(self);
}

static struct any_list_option rows_nest_as_sole__window_facts(void *self, struct slice node) {
    (void)self;
    (void)node;
    return (struct any_list_option){};
}

static bool rows_nest_as_sole__selects_panels(void *self) {
    return rows_nest_selects_panels(self);
}

static bool rows_nest_as_sole__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    return rows_nest_render(self, forest, site, p, scope, writes, live, out, error);
}

struct sole rows_nest_as_sole(const struct rows_nest *self) {
    return (struct sole){
        .self = (void *)self,
        .keeps = rows_nest_as_sole__keeps,
        .beside = rows_nest_as_sole__beside,
        .roots = rows_nest_as_sole__roots,
        .tracks_owned = rows_nest_as_sole__tracks_owned,
        .row_style = rows_nest_as_sole__row_style,
        .entered_fill = rows_nest_as_sole__entered_fill,
        .keeps_window = rows_nest_as_sole__keeps_window,
        .begin = rows_nest_as_sole__begin,
        .charge_outer = rows_nest_as_sole__charge_outer,
        .release_outer = rows_nest_as_sole__release_outer,
        .outer_bytes = rows_nest_as_sole__outer_bytes,
        .retain = rows_nest_as_sole__retain,
        .panel_facts = rows_nest_as_sole__panel_facts,
        .collects_panel_facts = rows_nest_as_sole__collects_panel_facts,
        .window_facts = rows_nest_as_sole__window_facts,
        .selects_panels = rows_nest_as_sole__selects_panels,
        .render = rows_nest_as_sole__render,
    };
}

static bool window_reads_as_sole__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent);
static bool window_reads_as_sole__beside(void *self, uint32_t region);
static struct size_option window_reads_as_sole__roots(void *self);
static bool window_reads_as_sole__tracks_owned(void *self);
static struct row_style_option *window_reads_as_sole__row_style(void *self, uint32_t region);
static void window_reads_as_sole__entered_fill(void *self);
static bool window_reads_as_sole__keeps_window(void *self, uint32_t region);
static void window_reads_as_sole__begin(void *self);
static bool window_reads_as_sole__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error);
static void window_reads_as_sole__release_outer(void *self, size_t bytes);
static size_t window_reads_as_sole__outer_bytes(void *self);
static bool window_reads_as_sole__retain(void *self, struct slice path, size_t outer);
static void window_reads_as_sole__panel_facts(void *self, struct any facts);
static bool window_reads_as_sole__collects_panel_facts(void *self);
static struct any_list_option window_reads_as_sole__window_facts(void *self, struct slice node);
static bool window_reads_as_sole__selects_panels(void *self);
static bool window_reads_as_sole__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);

static bool window_reads_as_sole__keeps(void *self, const struct plan *plan, uint32_t region, bool needs_parent) {
    return window_reads_keeps(self, plan, region, needs_parent);
}

static bool window_reads_as_sole__beside(void *self, uint32_t region) {
    (void)self;
    (void)region;
    return false;
}

static struct size_option window_reads_as_sole__roots(void *self) {
    (void)self;
    return (struct size_option){};
}

static bool window_reads_as_sole__tracks_owned(void *self) {
    return window_reads_tracks_owned(self);
}

static struct row_style_option *window_reads_as_sole__row_style(void *self, uint32_t region) {
    return window_reads_row_style(self, region);
}

static void window_reads_as_sole__entered_fill(void *self) {
    window_reads_entered_fill(self);
}

static bool window_reads_as_sole__keeps_window(void *self, uint32_t region) {
    return window_reads_keeps_window(self, region);
}

static void window_reads_as_sole__begin(void *self) {
    window_reads_begin(self);
}

static bool window_reads_as_sole__charge_outer(void *self, const struct plan *p, size_t bytes, struct trap *error) {
    return window_reads_charge_outer(self, p, bytes, error);
}

static void window_reads_as_sole__release_outer(void *self, size_t bytes) {
    window_reads_release_outer(self, bytes);
}

static size_t window_reads_as_sole__outer_bytes(void *self) {
    (void)self;
    return 0;
}

static bool window_reads_as_sole__retain(void *self, struct slice path, size_t outer) {
    (void)self;
    (void)path;
    (void)outer;
    return false;
}

static void window_reads_as_sole__panel_facts(void *self, struct any facts) {
    window_reads_panel_facts(self, facts);
}

static bool window_reads_as_sole__collects_panel_facts(void *self) {
    return window_reads_collects_panel_facts(self);
}

static struct any_list_option window_reads_as_sole__window_facts(void *self, struct slice node) {
    (void)self;
    (void)node;
    return (struct any_list_option){};
}

static bool window_reads_as_sole__selects_panels(void *self) {
    return window_reads_selects_panels(self);
}

static bool window_reads_as_sole__render(void *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    return window_reads_render(self, forest, site, p, scope, writes, live, out, error);
}

struct sole window_reads_as_sole(const struct window_reads *self) {
    return (struct sole){
        .self = (void *)self,
        .keeps = window_reads_as_sole__keeps,
        .beside = window_reads_as_sole__beside,
        .roots = window_reads_as_sole__roots,
        .tracks_owned = window_reads_as_sole__tracks_owned,
        .row_style = window_reads_as_sole__row_style,
        .entered_fill = window_reads_as_sole__entered_fill,
        .keeps_window = window_reads_as_sole__keeps_window,
        .begin = window_reads_as_sole__begin,
        .charge_outer = window_reads_as_sole__charge_outer,
        .release_outer = window_reads_as_sole__release_outer,
        .outer_bytes = window_reads_as_sole__outer_bytes,
        .retain = window_reads_as_sole__retain,
        .panel_facts = window_reads_as_sole__panel_facts,
        .collects_panel_facts = window_reads_as_sole__collects_panel_facts,
        .window_facts = window_reads_as_sole__window_facts,
        .selects_panels = window_reads_as_sole__selects_panels,
        .render = window_reads_as_sole__render,
    };
}
