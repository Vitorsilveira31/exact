// Copies, equality and order of the types of schema.h.
#include "schema.h"

struct material material_clone(const struct material *x) {
    return *x;
}
bool material_equal(const struct material *a, const struct material *b) {
    return slice_equal(a->ios, b->ios) && slice_equal(a->macos, b->macos) && a->blur == b->blur && a->saturate == b->saturate && u8_x4_equal(&a->light, &b->light) && u8_x4_equal(&a->dark, &b->dark);
}
int material_compare(const struct material *a, const struct material *b) {
    int order = slice_compare(a->ios, b->ios);
    if (!order) order = slice_compare(a->macos, b->macos);
    if (!order) order = (a->blur > b->blur) - (a->blur < b->blur);
    if (!order) order = (a->saturate > b->saturate) - (a->saturate < b->saturate);
    if (!order) order = u8_x4_compare(&a->light, &b->light);
    return order ? order : u8_x4_compare(&a->dark, &b->dark);
}
struct button_style button_style_clone(const struct button_style *x) {
    return *x;
}
bool button_style_equal(const struct button_style *a, const struct button_style *b) {
    return slice_equal(a->ios, b->ios) && slice_equal(a->ios_before_26, b->ios_before_26) && slice_equal(a->macos, b->macos) && slice_equal(a->look, b->look);
}
int button_style_compare(const struct button_style *a, const struct button_style *b) {
    int order = slice_compare(a->ios, b->ios);
    if (!order) order = slice_compare(a->ios_before_26, b->ios_before_26);
    if (!order) order = slice_compare(a->macos, b->macos);
    return order ? order : slice_compare(a->look, b->look);
}
struct color_role color_role_clone(const struct color_role *x) {
    return *x;
}
bool color_role_equal(const struct color_role *a, const struct color_role *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->alias, b->alias) && slice_equal(a->ios, b->ios) && slice_equal(a->macos, b->macos) && a->light == b->light && a->dark == b->dark && a->neutral_light == b->neutral_light && a->neutral_dark == b->neutral_dark;
}
int color_role_compare(const struct color_role *a, const struct color_role *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->alias, b->alias);
    if (!order) order = slice_compare(a->ios, b->ios);
    if (!order) order = slice_compare(a->macos, b->macos);
    if (!order) order = (a->light > b->light) - (a->light < b->light);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->neutral_light > b->neutral_light) - (a->neutral_light < b->neutral_light);
    return order ? order : (a->neutral_dark > b->neutral_dark) - (a->neutral_dark < b->neutral_dark);
}
struct schema_generated_text_style schema_generated_text_style_clone(const struct schema_generated_text_style *x) {
    struct schema_generated_text_style copy = *x;
    copy.sizes = f32_list_clone(copy.sizes);
    copy.ios_pitches = f32_list_clone(copy.ios_pitches);
    return copy;
}
bool schema_generated_text_style_equal(const struct schema_generated_text_style *a, const struct schema_generated_text_style *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->alias, b->alias) && slice_equal(a->ios, b->ios) && slice_equal(a->macos, b->macos) && u16_x4_equal(&a->weights, &b->weights) && f32_list_equal(a->sizes, b->sizes) && f32_list_equal(a->ios_pitches, b->ios_pitches) && f32_option_x4_equal(&a->leadings, &b->leadings);
}
int schema_generated_text_style_compare(const struct schema_generated_text_style *a, const struct schema_generated_text_style *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->alias, b->alias);
    if (!order) order = slice_compare(a->ios, b->ios);
    if (!order) order = slice_compare(a->macos, b->macos);
    if (!order) order = u16_x4_compare(&a->weights, &b->weights);
    if (!order) order = f32_list_compare(a->sizes, b->sizes);
    if (!order) order = f32_list_compare(a->ios_pitches, b->ios_pitches);
    return order ? order : f32_option_x4_compare(&a->leadings, &b->leadings);
}
struct metric_value metric_value_clone(struct metric_value x) {
    return x;
}
bool metric_value_equal(struct metric_value a, struct metric_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case METRIC_VALUE_NUMBER:
        return a.number == b.number;
    case METRIC_VALUE_TEXT:
        return slice_equal(a.text, b.text);
    case METRIC_VALUE_EM:
        return a.em == b.em;
    case METRIC_VALUE_REM:
        return a.rem == b.rem;
    default:
        return true;
    }
}
int metric_value_compare(struct metric_value a, struct metric_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case METRIC_VALUE_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case METRIC_VALUE_TEXT: {
        return slice_compare(a.text, b.text);
    }
    case METRIC_VALUE_EM: {
        return (a.em > b.em) - (a.em < b.em);
    }
    case METRIC_VALUE_REM: {
        return (a.rem > b.rem) - (a.rem < b.rem);
    }
    default:
        return 0;
    }
}
struct metric metric_clone(const struct metric *x) {
    return *x;
}
bool metric_equal(const struct metric *a, const struct metric *b) {
    return slice_equal(a->name, b->name) && a->kind == b->kind && a->length == b->length && metric_value_equal(a->ios, b->ios) && metric_value_equal(a->macos, b->macos) && metric_value_equal(a->web, b->web) && metric_value_equal(a->neutral, b->neutral) && metric_value_equal(a->material, b->material) && metric_value_equal(a->terminal, b->terminal);
}
int metric_compare(const struct metric *a, const struct metric *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->length > b->length) - (a->length < b->length);
    if (!order) order = metric_value_compare(a->ios, b->ios);
    if (!order) order = metric_value_compare(a->macos, b->macos);
    if (!order) order = metric_value_compare(a->web, b->web);
    if (!order) order = metric_value_compare(a->neutral, b->neutral);
    if (!order) order = metric_value_compare(a->material, b->material);
    return order ? order : metric_value_compare(a->terminal, b->terminal);
}
struct scale_value scale_value_clone(struct scale_value x) {
    return x;
}
bool scale_value_equal(struct scale_value a, struct scale_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCALE_VALUE_PX:
        return a.px == b.px;
    case SCALE_VALUE_CELLS:
        return a.cells == b.cells;
    default:
        return true;
    }
}
int scale_value_compare(struct scale_value a, struct scale_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCALE_VALUE_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case SCALE_VALUE_CELLS: {
        return (a.cells > b.cells) - (a.cells < b.cells);
    }
    default:
        return 0;
    }
}
struct scale_source scale_source_clone(const struct scale_source *x) {
    return *x;
}
bool scale_source_equal(const struct scale_source *a, const struct scale_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCALE_SOURCE_METRIC:
        return slice_equal(a->metric, b->metric);
    case SCALE_SOURCE_STRETCH:
        return slice_equal(a->stretch.metric, b->stretch.metric) && slice_equal(a->stretch.why, b->stretch.why);
    case SCALE_SOURCE_MEASURED:
        return slice_equal(a->measured, b->measured);
    case SCALE_SOURCE_GUIDELINE:
        return slice_equal(a->guideline, b->guideline);
    default:
        return true;
    }
}
int scale_source_compare(const struct scale_source *a, const struct scale_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCALE_SOURCE_METRIC: {
        return slice_compare(a->metric, b->metric);
    }
    case SCALE_SOURCE_STRETCH: {
        int order = slice_compare(a->stretch.metric, b->stretch.metric);
        return order ? order : slice_compare(a->stretch.why, b->stretch.why);
    }
    case SCALE_SOURCE_MEASURED: {
        return slice_compare(a->measured, b->measured);
    }
    case SCALE_SOURCE_GUIDELINE: {
        return slice_compare(a->guideline, b->guideline);
    }
    default:
        return 0;
    }
}
struct scale_cell scale_cell_clone(const struct scale_cell *x) {
    return *x;
}
bool scale_cell_equal(const struct scale_cell *a, const struct scale_cell *b) {
    return scale_value_equal(a->value, b->value) && scale_source_equal(&a->source, &b->source);
}
int scale_cell_compare(const struct scale_cell *a, const struct scale_cell *b) {
    int order = scale_value_compare(a->value, b->value);
    return order ? order : scale_source_compare(&a->source, &b->source);
}
struct scale_row scale_row_clone(const struct scale_row *x) {
    return *x;
}
bool scale_row_equal(const struct scale_row *a, const struct scale_row *b) {
    return slice_equal(a->name, b->name) && scale_cell_equal(&a->ios, &b->ios) && scale_cell_equal(&a->macos, &b->macos) && scale_cell_equal(&a->neutral, &b->neutral) && scale_cell_equal(&a->material, &b->material) && scale_cell_equal(&a->terminal, &b->terminal);
}
int scale_row_compare(const struct scale_row *a, const struct scale_row *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = scale_cell_compare(&a->ios, &b->ios);
    if (!order) order = scale_cell_compare(&a->macos, &b->macos);
    if (!order) order = scale_cell_compare(&a->neutral, &b->neutral);
    if (!order) order = scale_cell_compare(&a->material, &b->material);
    return order ? order : scale_cell_compare(&a->terminal, &b->terminal);
}
struct fidelity_slice_pair fidelity_slice_pair_clone(struct fidelity_slice_pair x) {
    return x;
}
bool fidelity_slice_pair_equal(struct fidelity_slice_pair a, struct fidelity_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int fidelity_slice_pair_compare(struct fidelity_slice_pair a, struct fidelity_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct fidelity_slice_pair_x7 fidelity_slice_pair_x7_clone(const struct fidelity_slice_pair_x7 *x) {
    return *x;
}
bool fidelity_slice_pair_x7_equal(const struct fidelity_slice_pair_x7 *a, const struct fidelity_slice_pair_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(fidelity_slice_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int fidelity_slice_pair_x7_compare(const struct fidelity_slice_pair_x7 *a, const struct fidelity_slice_pair_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = fidelity_slice_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct control_row control_row_clone(const struct control_row *x) {
    return *x;
}
bool control_row_equal(const struct control_row *a, const struct control_row *b) {
    return slice_equal(a->control, b->control) && slice_option_equal(a->state, b->state) && slice_equal(a->parameter, b->parameter) && fidelity_slice_pair_x7_equal(&a->hosts, &b->hosts);
}
int control_row_compare(const struct control_row *a, const struct control_row *b) {
    int order = slice_compare(a->control, b->control);
    if (!order) order = slice_option_compare(a->state, b->state);
    if (!order) order = slice_compare(a->parameter, b->parameter);
    return order ? order : fidelity_slice_pair_x7_compare(&a->hosts, &b->hosts);
}
struct generated_prop_id_option generated_prop_id_option_clone(struct generated_prop_id_option x) {
    return x;
}
bool generated_prop_id_option_equal(struct generated_prop_id_option a, struct generated_prop_id_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_prop_id_option_compare(struct generated_prop_id_option a, struct generated_prop_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct role_keys role_keys_clone(const struct role_keys *x) {
    struct role_keys copy = *x;
    copy.member_roles = slice_list_clone(copy.member_roles);
    copy.member_tags = slice_list_clone(copy.member_tags);
    return copy;
}
bool role_keys_equal(const struct role_keys *a, const struct role_keys *b) {
    return slice_equal(a->role, b->role) && slice_list_equal(a->member_roles, b->member_roles) && slice_list_equal(a->member_tags, b->member_tags) && a->descendants == b->descendants && a->axis == b->axis && a->orientation == b->orientation && a->wraps == b->wraps && a->press == b->press && a->ends == b->ends && generated_prop_id_option_equal(a->tab_entry, b->tab_entry);
}
int role_keys_compare(const struct role_keys *a, const struct role_keys *b) {
    int order = slice_compare(a->role, b->role);
    if (!order) order = slice_list_compare(a->member_roles, b->member_roles);
    if (!order) order = slice_list_compare(a->member_tags, b->member_tags);
    if (!order) order = (a->descendants > b->descendants) - (a->descendants < b->descendants);
    if (!order) order = (a->axis > b->axis) - (a->axis < b->axis);
    if (!order) order = (a->orientation > b->orientation) - (a->orientation < b->orientation);
    if (!order) order = (a->wraps > b->wraps) - (a->wraps < b->wraps);
    if (!order) order = (a->press > b->press) - (a->press < b->press);
    if (!order) order = (a->ends > b->ends) - (a->ends < b->ends);
    return order ? order : generated_prop_id_option_compare(a->tab_entry, b->tab_entry);
}
struct style_mask style_mask_clone(const struct style_mask *x) {
    return *x;
}
bool style_mask_equal(const struct style_mask *a, const struct style_mask *b) {
    return u64_x5_equal(&a->words, &b->words);
}
int style_mask_compare(const struct style_mask *a, const struct style_mask *b) {
    return u64_x5_compare(&a->words, &b->words);
}
struct generated_node_type_option generated_node_type_option_clone(struct generated_node_type_option x) {
    return x;
}
bool generated_node_type_option_equal(struct generated_node_type_option a, struct generated_node_type_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_node_type_option_compare(struct generated_node_type_option a, struct generated_node_type_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bar_attrs bar_attrs_clone(const struct bar_attrs *x) {
    return *x;
}
bool bar_attrs_equal(const struct bar_attrs *a, const struct bar_attrs *b) {
    return generated_node_type_option_equal(a->node_type, b->node_type) && slice_option_equal(a->role, b->role) && i64_option_equal(a->heading_level, b->heading_level) && slice_option_equal(a->control_type, b->control_type) && slice_option_equal(a->semantic_tag, b->semantic_tag) && a->has_href == b->has_href && a->has_popover == b->has_popover && slice_option_equal(a->id, b->id) && slice_option_equal(a->navigation_bar, b->navigation_bar) && a->display_none == b->display_none && a->authored_appearance_none == b->authored_appearance_none && a->disabled == b->disabled && a->press == b->press && a->opens == b->opens && slice_option_equal(a->back, b->back);
}
int bar_attrs_compare(const struct bar_attrs *a, const struct bar_attrs *b) {
    int order = generated_node_type_option_compare(a->node_type, b->node_type);
    if (!order) order = slice_option_compare(a->role, b->role);
    if (!order) order = i64_option_compare(a->heading_level, b->heading_level);
    if (!order) order = slice_option_compare(a->control_type, b->control_type);
    if (!order) order = slice_option_compare(a->semantic_tag, b->semantic_tag);
    if (!order) order = (a->has_href > b->has_href) - (a->has_href < b->has_href);
    if (!order) order = (a->has_popover > b->has_popover) - (a->has_popover < b->has_popover);
    if (!order) order = slice_option_compare(a->id, b->id);
    if (!order) order = slice_option_compare(a->navigation_bar, b->navigation_bar);
    if (!order) order = (a->display_none > b->display_none) - (a->display_none < b->display_none);
    if (!order) order = (a->authored_appearance_none > b->authored_appearance_none) - (a->authored_appearance_none < b->authored_appearance_none);
    if (!order) order = (a->disabled > b->disabled) - (a->disabled < b->disabled);
    if (!order) order = (a->press > b->press) - (a->press < b->press);
    if (!order) order = (a->opens > b->opens) - (a->opens < b->opens);
    return order ? order : slice_option_compare(a->back, b->back);
}
struct header_shape_u32 header_shape_u32_clone(const struct header_shape_u32 *x) {
    struct header_shape_u32 copy = *x;
    copy.leading = u32_list_clone(copy.leading);
    copy.trailing = u32_list_clone(copy.trailing);
    copy.items = u32_list_clone(copy.items);
    return copy;
}
bool header_shape_u32_equal(const struct header_shape_u32 *a, const struct header_shape_u32 *b) {
    return a->header == b->header && u32_option_equal(a->heading, b->heading) && u32_option_equal(a->subtitle, b->subtitle) && a->level == b->level && u32_list_equal(a->leading, b->leading) && u32_list_equal(a->trailing, b->trailing) && u32_list_equal(a->items, b->items) && u32_option_equal(a->search, b->search) && u32_option_equal(a->segments, b->segments) && u32_option_equal(a->tap, b->tap);
}
int header_shape_u32_compare(const struct header_shape_u32 *a, const struct header_shape_u32 *b) {
    int order = (a->header > b->header) - (a->header < b->header);
    if (!order) order = u32_option_compare(a->heading, b->heading);
    if (!order) order = u32_option_compare(a->subtitle, b->subtitle);
    if (!order) order = (a->level > b->level) - (a->level < b->level);
    if (!order) order = u32_list_compare(a->leading, b->leading);
    if (!order) order = u32_list_compare(a->trailing, b->trailing);
    if (!order) order = u32_list_compare(a->items, b->items);
    if (!order) order = u32_option_compare(a->search, b->search);
    if (!order) order = u32_option_compare(a->segments, b->segments);
    return order ? order : u32_option_compare(a->tap, b->tap);
}
struct bars_walk_u32 bars_walk_u32_clone(const struct bars_walk_u32 *x) {
    struct bars_walk_u32 copy = *x;
    copy.headings = u32_list_clone(copy.headings);
    copy.leading = u32_list_clone(copy.leading);
    copy.trailing = u32_list_clone(copy.trailing);
    copy.items = u32_list_clone(copy.items);
    return copy;
}
bool bars_walk_u32_equal(const struct bars_walk_u32 *a, const struct bars_walk_u32 *b) {
    return u32_list_equal(a->headings, b->headings) && u32_option_equal(a->subtitle, b->subtitle) && u32_option_equal(a->unplaced, b->unplaced) && u32_list_equal(a->leading, b->leading) && u32_list_equal(a->trailing, b->trailing) && u32_list_equal(a->items, b->items) && u32_option_equal(a->search, b->search) && u32_option_equal(a->segments, b->segments) && u32_option_equal(a->tap, b->tap);
}
int bars_walk_u32_compare(const struct bars_walk_u32 *a, const struct bars_walk_u32 *b) {
    int order = u32_list_compare(a->headings, b->headings);
    if (!order) order = u32_option_compare(a->subtitle, b->subtitle);
    if (!order) order = u32_option_compare(a->unplaced, b->unplaced);
    if (!order) order = u32_list_compare(a->leading, b->leading);
    if (!order) order = u32_list_compare(a->trailing, b->trailing);
    if (!order) order = u32_list_compare(a->items, b->items);
    if (!order) order = u32_option_compare(a->search, b->search);
    if (!order) order = u32_option_compare(a->segments, b->segments);
    return order ? order : u32_option_compare(a->tap, b->tap);
}
struct decorations_range decorations_range_clone(struct decorations_range x) {
    return x;
}
bool decorations_range_equal(struct decorations_range a, struct decorations_range b) {
    return a.start == b.start && a.end == b.end;
}
int decorations_range_compare(struct decorations_range a, struct decorations_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct decorations_span decorations_span_clone(const struct decorations_span *x) {
    return *x;
}
bool decorations_span_equal(const struct decorations_span *a, const struct decorations_span *b) {
    return slice_equal(a->name, b->name) && decorations_range_equal(a->range, b->range);
}
int decorations_span_compare(const struct decorations_span *a, const struct decorations_span *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : decorations_range_compare(a->range, b->range);
}
struct decorations_span_list decorations_span_list_clone(struct decorations_span_list x) {
    struct decorations_span_list copy = COPY(x);
    return copy;
}
bool decorations_span_list_equal(struct decorations_span_list a, struct decorations_span_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(decorations_span_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int decorations_span_list_compare(struct decorations_span_list a, struct decorations_span_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = decorations_span_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct decorations decorations_clone(const struct decorations *x) {
    struct decorations copy = *x;
    copy.spans = decorations_span_list_clone(copy.spans);
    return copy;
}
bool decorations_equal(const struct decorations *a, const struct decorations *b) {
    return slice_equal(a->value, b->value) && decorations_span_list_equal(a->spans, b->spans);
}
int decorations_compare(const struct decorations *a, const struct decorations *b) {
    int order = slice_compare(a->value, b->value);
    return order ? order : decorations_span_list_compare(a->spans, b->spans);
}
struct decorations_resolved decorations_resolved_clone(const struct decorations_resolved *x) {
    struct decorations_resolved copy = *x;
    copy.spans = decorations_span_list_clone(copy.spans);
    return copy;
}
bool decorations_resolved_equal(const struct decorations_resolved *a, const struct decorations_resolved *b) {
    return a->provisional == b->provisional && decorations_span_list_equal(a->spans, b->spans);
}
int decorations_resolved_compare(const struct decorations_resolved *a, const struct decorations_resolved *b) {
    int order = (a->provisional > b->provisional) - (a->provisional < b->provisional);
    return order ? order : decorations_span_list_compare(a->spans, b->spans);
}
struct decorations_edit decorations_edit_clone(struct decorations_edit x) {
    return x;
}
bool decorations_edit_equal(struct decorations_edit a, struct decorations_edit b) {
    return a.start == b.start && a.old_end == b.old_end && a.new_end == b.new_end;
}
int decorations_edit_compare(struct decorations_edit a, struct decorations_edit b) {
    int order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = (a.old_end > b.old_end) - (a.old_end < b.old_end);
    return order ? order : (a.new_end > b.new_end) - (a.new_end < b.new_end);
}
struct detent detent_clone(struct detent x) {
    return x;
}
bool detent_equal(struct detent a, struct detent b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DETENT_POINTS:
        return a.points == b.points;
    case DETENT_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int detent_compare(struct detent a, struct detent b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DETENT_POINTS: {
        return (a.points > b.points) - (a.points < b.points);
    }
    case DETENT_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct height height_clone(struct height x) {
    return x;
}
bool height_equal(struct height a, struct height b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case HEIGHT_SCALED:
        return a.scaled.unit == b.scaled.unit && a.scaled.factor == b.scaled.factor;
    default:
        return true;
    }
}
int height_compare(struct height a, struct height b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case HEIGHT_SCALED: {
        int order = (a.scaled.unit > b.scaled.unit) - (a.scaled.unit < b.scaled.unit);
        return order ? order : (a.scaled.factor > b.scaled.factor) - (a.scaled.factor < b.scaled.factor);
    }
    default:
        return 0;
    }
}
struct detents_error detents_error_clone(const struct detents_error *x) {
    return *x;
}
bool detents_error_equal(const struct detents_error *a, const struct detents_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DETENTS_ERROR_WORD:
        return slice_equal(a->word, b->word);
    case DETENTS_ERROR_ORDER:
        return slice_equal(a->order, b->order);
    default:
        return true;
    }
}
int detents_error_compare(const struct detents_error *a, const struct detents_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DETENTS_ERROR_WORD: {
        return slice_compare(a->word, b->word);
    }
    case DETENTS_ERROR_ORDER: {
        return slice_compare(a->order, b->order);
    }
    default:
        return 0;
    }
}
struct id_hasher id_hasher_clone(const struct id_hasher *x) {
    return *x;
}
bool id_hasher_equal(const struct id_hasher *a, const struct id_hasher *b) {
    return a->value == b->value;
}
int id_hasher_compare(const struct id_hasher *a, const struct id_hasher *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct font_features font_features_clone(const struct font_features *x) {
    return *x;
}
bool font_features_equal(const struct font_features *a, const struct font_features *b) {
    return a->len == b->len && u32_u32_pair_x16_equal(&a->features, &b->features);
}
int font_features_compare(const struct font_features *a, const struct font_features *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    return order ? order : u32_u32_pair_x16_compare(&a->features, &b->features);
}
struct word_buf word_buf_clone(const struct word_buf *x) {
    return *x;
}
bool word_buf_equal(const struct word_buf *a, const struct word_buf *b) {
    return u8_x8_equal(&a->buf, &b->buf) && a->len == b->len && a->total_chars == b->total_chars && a->escaped == b->escaped && a->all_ascii_digits == b->all_ascii_digits && a->has_digits == b->has_digits && a->sat_num == b->sat_num;
}
int word_buf_compare(const struct word_buf *a, const struct word_buf *b) {
    int order = u8_x8_compare(&a->buf, &b->buf);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = (a->total_chars > b->total_chars) - (a->total_chars < b->total_chars);
    if (!order) order = (a->escaped > b->escaped) - (a->escaped < b->escaped);
    if (!order) order = (a->all_ascii_digits > b->all_ascii_digits) - (a->all_ascii_digits < b->all_ascii_digits);
    if (!order) order = (a->has_digits > b->has_digits) - (a->has_digits < b->has_digits);
    return order ? order : (a->sat_num > b->sat_num) - (a->sat_num < b->sat_num);
}
struct font_features_tokens font_features_tokens_clone(const struct font_features_tokens *x) {
    return *x;
}
bool font_features_tokens_equal(const struct font_features_tokens *a, const struct font_features_tokens *b) {
    return slice_equal(a->s, b->s) && a->i == b->i;
}
int font_features_tokens_compare(const struct font_features_tokens *a, const struct font_features_tokens *b) {
    int order = slice_compare(a->s, b->s);
    return order ? order : (a->i > b->i) - (a->i < b->i);
}
struct font_variations font_variations_clone(const struct font_variations *x) {
    return *x;
}
bool font_variations_equal(const struct font_variations *a, const struct font_variations *b) {
    return a->len == b->len && u32_f32_pair_x8_equal(&a->axes, &b->axes);
}
int font_variations_compare(const struct font_variations *a, const struct font_variations *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    return order ? order : u32_f32_pair_x8_compare(&a->axes, &b->axes);
}
struct gradient_length gradient_length_clone(struct gradient_length x) {
    return x;
}
bool gradient_length_equal(struct gradient_length a, struct gradient_length b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GRADIENT_LENGTH_PX:
        return a.px == b.px;
    case GRADIENT_LENGTH_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int gradient_length_compare(struct gradient_length a, struct gradient_length b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GRADIENT_LENGTH_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case GRADIENT_LENGTH_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct gradient_length_x2 gradient_length_x2_clone(const struct gradient_length_x2 *x) {
    return *x;
}
bool gradient_length_x2_equal(const struct gradient_length_x2 *a, const struct gradient_length_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(gradient_length_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int gradient_length_x2_compare(const struct gradient_length_x2 *a, const struct gradient_length_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = gradient_length_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct radial_size radial_size_clone(struct radial_size x) {
    return x;
}
bool radial_size_equal(struct radial_size a, struct radial_size b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case RADIAL_SIZE_EXTENT:
        return a.extent == b.extent;
    case RADIAL_SIZE_RADII:
        return gradient_length_x2_equal(&a.radii, &b.radii);
    default:
        return true;
    }
}
int radial_size_compare(struct radial_size a, struct radial_size b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case RADIAL_SIZE_EXTENT: {
        return (a.extent > b.extent) - (a.extent < b.extent);
    }
    case RADIAL_SIZE_RADII: {
        return gradient_length_x2_compare(&a.radii, &b.radii);
    }
    default:
        return 0;
    }
}
struct radial radial_clone(const struct radial *x) {
    return *x;
}
bool radial_equal(const struct radial *a, const struct radial *b) {
    return a->circle == b->circle && radial_size_equal(a->size, b->size) && gradient_length_x2_equal(&a->at, &b->at);
}
int radial_compare(const struct radial *a, const struct radial *b) {
    int order = (a->circle > b->circle) - (a->circle < b->circle);
    if (!order) order = radial_size_compare(a->size, b->size);
    return order ? order : gradient_length_x2_compare(&a->at, &b->at);
}
struct widget_aria widget_aria_clone(const struct widget_aria *x) {
    return *x;
}
bool widget_aria_equal(const struct widget_aria *a, const struct widget_aria *b) {
    return slice_equal(a->name, b->name) && a->prop == b->prop && i32_option_equal(a->min, b->min);
}
int widget_aria_compare(const struct widget_aria *a, const struct widget_aria *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->prop > b->prop) - (a->prop < b->prop);
    return order ? order : i32_option_compare(a->min, b->min);
}
struct metrics_style_index metrics_style_index_clone(const struct metrics_style_index *x) {
    return *x;
}
bool metrics_style_index_equal(const struct metrics_style_index *a, const struct metrics_style_index *b) {
    return u16_x64_equal(&a->first, &b->first) && u16_x248_equal(&a->next, &b->next);
}
int metrics_style_index_compare(const struct metrics_style_index *a, const struct metrics_style_index *b) {
    int order = u16_x64_compare(&a->first, &b->first);
    return order ? order : u16_x248_compare(&a->next, &b->next);
}
struct paint_order_own paint_order_own_clone(struct paint_order_own x) {
    return x;
}
bool paint_order_own_equal(struct paint_order_own a, struct paint_order_own b) {
    return a.positioned == b.positioned && a.stacks == b.stacks && i32_option_equal(a.z, b.z) && a.policy == b.policy && a.outside == b.outside && a.order == b.order;
}
int paint_order_own_compare(struct paint_order_own a, struct paint_order_own b) {
    int order = (a.positioned > b.positioned) - (a.positioned < b.positioned);
    if (!order) order = (a.stacks > b.stacks) - (a.stacks < b.stacks);
    if (!order) order = i32_option_compare(a.z, b.z);
    if (!order) order = (a.policy > b.policy) - (a.policy < b.policy);
    if (!order) order = (a.outside > b.outside) - (a.outside < b.outside);
    return order ? order : (a.order > b.order) - (a.order < b.order);
}
struct potentials potentials_clone(struct potentials x) {
    return x;
}
bool potentials_equal(struct potentials a, struct potentials b) {
    return a.z == b.z && a.level0 == b.level0 && a.ordered == b.ordered;
}
int potentials_compare(struct potentials a, struct potentials b) {
    int order = (a.z > b.z) - (a.z < b.z);
    if (!order) order = (a.level0 > b.level0) - (a.level0 < b.level0);
    return order ? order : (a.ordered > b.ordered) - (a.ordered < b.ordered);
}
struct child child_clone(struct child x) {
    return x;
}
bool child_equal(struct child a, struct child b) {
    return paint_order_own_equal(a.own, b.own) && a.isolated == b.isolated && potentials_equal(a.potentials, b.potentials);
}
int child_compare(struct child a, struct child b) {
    int order = paint_order_own_compare(a.own, b.own);
    if (!order) order = (a.isolated > b.isolated) - (a.isolated < b.isolated);
    return order ? order : potentials_compare(a.potentials, b.potentials);
}
struct paint_order_placed paint_order_placed_clone(struct paint_order_placed x) {
    return x;
}
bool paint_order_placed_equal(struct paint_order_placed a, struct paint_order_placed b) {
    return a.isolated == b.isolated && a.rank == b.rank && a.policy == b.policy;
}
int paint_order_placed_compare(struct paint_order_placed a, struct paint_order_placed b) {
    int order = (a.isolated > b.isolated) - (a.isolated < b.isolated);
    if (!order) order = (a.rank > b.rank) - (a.rank < b.rank);
    return order ? order : (a.policy > b.policy) - (a.policy < b.policy);
}
struct ignore ignore_clone(struct ignore x) {
    return x;
}
bool ignore_equal(struct ignore a, struct ignore b) {
    return a.container == b.container && a.keyboard == b.keyboard && a.align_bottom == b.align_bottom;
}
int ignore_compare(struct ignore a, struct ignore b) {
    int order = (a.container > b.container) - (a.container < b.container);
    if (!order) order = (a.keyboard > b.keyboard) - (a.keyboard < b.keyboard);
    return order ? order : (a.align_bottom > b.align_bottom) - (a.align_bottom < b.align_bottom);
}
struct safe_area_policy safe_area_policy_clone(struct safe_area_policy x) {
    return x;
}
bool safe_area_policy_equal(struct safe_area_policy a, struct safe_area_policy b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SAFE_AREA_POLICY_IGNORE:
        return ignore_equal(a.ignore, b.ignore);
    case SAFE_AREA_POLICY_PADDING:
        return u16_x4_equal(&a.padding, &b.padding);
    case SAFE_AREA_POLICY_ADDITIONAL:
        return ignore_equal(a.additional.ignore, b.additional.ignore) && i16_x4_equal(&a.additional.values, &b.additional.values);
    case SAFE_AREA_POLICY_CONTROLLER:
        return ignore_equal(a.controller.ignore, b.controller.ignore) && i16_x4_equal(&a.controller.values, &b.controller.values);
    default:
        return true;
    }
}
int safe_area_policy_compare(struct safe_area_policy a, struct safe_area_policy b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SAFE_AREA_POLICY_IGNORE: {
        return ignore_compare(a.ignore, b.ignore);
    }
    case SAFE_AREA_POLICY_PADDING: {
        return u16_x4_compare(&a.padding, &b.padding);
    }
    case SAFE_AREA_POLICY_ADDITIONAL: {
        int order = ignore_compare(a.additional.ignore, b.additional.ignore);
        return order ? order : i16_x4_compare(&a.additional.values, &b.additional.values);
    }
    case SAFE_AREA_POLICY_CONTROLLER: {
        int order = ignore_compare(a.controller.ignore, b.controller.ignore);
        return order ? order : i16_x4_compare(&a.controller.values, &b.controller.values);
    }
    default:
        return 0;
    }
}
struct inset_value inset_value_clone(struct inset_value x) {
    return x;
}
bool inset_value_equal(struct inset_value a, struct inset_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case INSET_VALUE_POLICY:
        return a.policy == b.policy;
    case INSET_VALUE_EDGES:
        return f32_x4_equal(&a.edges, &b.edges);
    default:
        return true;
    }
}
int inset_value_compare(struct inset_value a, struct inset_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case INSET_VALUE_POLICY: {
        return (a.policy > b.policy) - (a.policy < b.policy);
    }
    case INSET_VALUE_EDGES: {
        return f32_x4_compare(&a.edges, &b.edges);
    }
    default:
        return 0;
    }
}
struct spacing_edge spacing_edge_clone(const struct spacing_edge *x) {
    return *x;
}
bool spacing_edge_equal(const struct spacing_edge *a, const struct spacing_edge *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SPACING_EDGE_TEXT:
        return a->text.size == b->text.size && f32_option_equal(a->text.line, b->text.line) && f32_option_equal(a->text.laid, b->text.laid);
    case SPACING_EDGE_MIXED:
        return a->mixed == b->mixed;
    default:
        return true;
    }
}
int spacing_edge_compare(const struct spacing_edge *a, const struct spacing_edge *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SPACING_EDGE_TEXT: {
        int order = (a->text.size > b->text.size) - (a->text.size < b->text.size);
        if (!order) order = f32_option_compare(a->text.line, b->text.line);
        return order ? order : f32_option_compare(a->text.laid, b->text.laid);
    }
    case SPACING_EDGE_MIXED: {
        return (a->mixed > b->mixed) - (a->mixed < b->mixed);
    }
    default:
        return 0;
    }
}
struct spacing_face spacing_face_clone(struct spacing_face x) {
    return x;
}
bool spacing_face_equal(struct spacing_face a, struct spacing_face b) {
    return a.ascent == b.ascent && a.descent == b.descent && a.capital == b.capital && a.whole_points == b.whole_points;
}
int spacing_face_compare(struct spacing_face a, struct spacing_face b) {
    int order = (a.ascent > b.ascent) - (a.ascent < b.ascent);
    if (!order) order = (a.descent > b.descent) - (a.descent < b.descent);
    if (!order) order = (a.capital > b.capital) - (a.capital < b.capital);
    return order ? order : (a.whole_points > b.whole_points) - (a.whole_points < b.whole_points);
}
struct symbols_icon symbols_icon_clone(const struct symbols_icon *x) {
    return *x;
}
bool symbols_icon_equal(const struct symbols_icon *a, const struct symbols_icon *b) {
    return slice_equal(a->sf, b->sf) && slice_equal(a->view_box, b->view_box) && slice_equal(a->path, b->path) && slice_equal(a->svg, b->svg) && a->even_odd == b->even_odd;
}
int symbols_icon_compare(const struct symbols_icon *a, const struct symbols_icon *b) {
    int order = slice_compare(a->sf, b->sf);
    if (!order) order = slice_compare(a->view_box, b->view_box);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = slice_compare(a->svg, b->svg);
    return order ? order : (a->even_odd > b->even_odd) - (a->even_odd < b->even_odd);
}
struct symbol_path symbol_path_clone(const struct symbol_path *x) {
    return *x;
}
bool symbol_path_equal(const struct symbol_path *a, const struct symbol_path *b) {
    return slice_equal(a->d, b->d) && a->filled == b->filled && a->even_odd == b->even_odd && slice_equal(a->view_box, b->view_box);
}
int symbol_path_compare(const struct symbol_path *a, const struct symbol_path *b) {
    int order = slice_compare(a->d, b->d);
    if (!order) order = (a->filled > b->filled) - (a->filled < b->filled);
    if (!order) order = (a->even_odd > b->even_odd) - (a->even_odd < b->even_odd);
    return order ? order : slice_compare(a->view_box, b->view_box);
}
struct axis_offer axis_offer_clone(struct axis_offer x) {
    return x;
}
bool axis_offer_equal(struct axis_offer a, struct axis_offer b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case AXIS_OFFER_DEFINITE:
        return a.definite == b.definite;
    default:
        return true;
    }
}
int axis_offer_compare(struct axis_offer a, struct axis_offer b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case AXIS_OFFER_DEFINITE: {
        return (a.definite > b.definite) - (a.definite < b.definite);
    }
    default:
        return 0;
    }
}
struct text_offer text_offer_clone(struct text_offer x) {
    return x;
}
bool text_offer_equal(struct text_offer a, struct text_offer b) {
    return axis_offer_equal(a.width, b.width) && axis_offer_equal(a.height, b.height);
}
int text_offer_compare(struct text_offer a, struct text_offer b) {
    int order = axis_offer_compare(a.width, b.width);
    return order ? order : axis_offer_compare(a.height, b.height);
}
struct control_font control_font_clone(const struct control_font *x) {
    return *x;
}
bool control_font_equal(const struct control_font *a, const struct control_font *b) {
    return slice_equal(a->family, b->family) && a->family_id == b->family_id && a->size == b->size && a->weight == b->weight && a->style == b->style;
}
int control_font_compare(const struct control_font *a, const struct control_font *b) {
    int order = slice_compare(a->family, b->family);
    if (!order) order = (a->family_id > b->family_id) - (a->family_id < b->family_id);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    return order ? order : (a->style > b->style) - (a->style < b->style);
}
struct control_text_styles control_text_styles_clone(const struct control_text_styles *x) {
    return *x;
}
bool control_text_styles_equal(const struct control_text_styles *a, const struct control_text_styles *b) {
    return control_font_equal(&a->field, &b->field) && control_font_equal(&a->textarea, &b->textarea) && control_font_equal(&a->button, &b->button);
}
int control_text_styles_compare(const struct control_text_styles *a, const struct control_text_styles *b) {
    int order = control_font_compare(&a->field, &b->field);
    if (!order) order = control_font_compare(&a->textarea, &b->textarea);
    return order ? order : control_font_compare(&a->button, &b->button);
}
struct control_font_option control_font_option_clone(struct control_font_option x) {
    return x;
}
bool control_font_option_equal(struct control_font_option a, struct control_font_option b) {
    return a.some == b.some && (!a.some || control_font_equal(&a.value, &b.value));
}
int control_font_option_compare(struct control_font_option a, struct control_font_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return control_font_compare(&a.value, &b.value);
}
struct button_fonts button_fonts_clone(const struct button_fonts *x) {
    return *x;
}
bool button_fonts_equal(const struct button_fonts *a, const struct button_fonts *b) {
    return control_font_option_equal(a->mini, b->mini) && control_font_option_equal(a->small, b->small) && control_font_option_equal(a->medium, b->medium) && control_font_option_equal(a->large, b->large);
}
int button_fonts_compare(const struct button_fonts *a, const struct button_fonts *b) {
    int order = control_font_option_compare(a->mini, b->mini);
    if (!order) order = control_font_option_compare(a->small, b->small);
    if (!order) order = control_font_option_compare(a->medium, b->medium);
    return order ? order : control_font_option_compare(a->large, b->large);
}
struct inline_box inline_box_clone(struct inline_box x) {
    return x;
}
bool inline_box_equal(struct inline_box a, struct inline_box b) {
    return a.width == b.width && a.height == b.height && a.align == b.align && a.shift == b.shift;
}
int inline_box_compare(struct inline_box a, struct inline_box b) {
    int order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    if (!order) order = (a.align > b.align) - (a.align < b.align);
    return order ? order : (a.shift > b.shift) - (a.shift < b.shift);
}
struct text_language text_language_clone(struct text_language x) {
    return x;
}
bool text_language_equal(struct text_language a, struct text_language b) {
    return u8_x11_equal(&a.value, &b.value);
}
int text_language_compare(struct text_language a, struct text_language b) {
    return u8_x11_compare(&a.value, &b.value);
}
struct schema_text_text_style schema_text_text_style_clone(const struct schema_text_text_style *x) {
    return *x;
}
bool schema_text_text_style_equal(const struct schema_text_text_style *a, const struct schema_text_text_style *b) {
    return a->font_size == b->font_size && a->font_weight == b->font_weight && a->font_style == b->font_style && a->font_stretch == b->font_stretch && font_variations_equal(&a->font_variations, &b->font_variations) && a->font_optical_sizing == b->font_optical_sizing && a->font_family == b->font_family && f32_option_equal(a->line_height, b->line_height) && a->letter_spacing == b->letter_spacing && a->font_variant_numeric == b->font_variant_numeric && a->font_variant_ligatures == b->font_variant_ligatures && font_features_equal(&a->font_features, &b->font_features) && a->bold_text == b->bold_text && text_language_equal(a->language, b->language);
}
int schema_text_text_style_compare(const struct schema_text_text_style *a, const struct schema_text_text_style *b) {
    int order = (a->font_size > b->font_size) - (a->font_size < b->font_size);
    if (!order) order = (a->font_weight > b->font_weight) - (a->font_weight < b->font_weight);
    if (!order) order = (a->font_style > b->font_style) - (a->font_style < b->font_style);
    if (!order) order = (a->font_stretch > b->font_stretch) - (a->font_stretch < b->font_stretch);
    if (!order) order = font_variations_compare(&a->font_variations, &b->font_variations);
    if (!order) order = (a->font_optical_sizing > b->font_optical_sizing) - (a->font_optical_sizing < b->font_optical_sizing);
    if (!order) order = (a->font_family > b->font_family) - (a->font_family < b->font_family);
    if (!order) order = f32_option_compare(a->line_height, b->line_height);
    if (!order) order = (a->letter_spacing > b->letter_spacing) - (a->letter_spacing < b->letter_spacing);
    if (!order) order = (a->font_variant_numeric > b->font_variant_numeric) - (a->font_variant_numeric < b->font_variant_numeric);
    if (!order) order = (a->font_variant_ligatures > b->font_variant_ligatures) - (a->font_variant_ligatures < b->font_variant_ligatures);
    if (!order) order = font_features_compare(&a->font_features, &b->font_features);
    if (!order) order = (a->bold_text > b->bold_text) - (a->bold_text < b->bold_text);
    return order ? order : text_language_compare(a->language, b->language);
}
struct paragraph paragraph_clone(const struct paragraph *x) {
    return *x;
}
bool paragraph_equal(const struct paragraph *a, const struct paragraph *b) {
    return a->markup == b->markup && schema_text_text_style_equal(&a->strut, &b->strut) && a->direction == b->direction && a->text_align == b->text_align && a->line_clamp == b->line_clamp && a->text_overflow == b->text_overflow && a->overflow_wrap == b->overflow_wrap && a->white_space == b->white_space && a->writing_mode == b->writing_mode && a->text_wrap_style == b->text_wrap_style && a->text_indent == b->text_indent && a->hyphens == b->hyphens && a->text_box_trim == b->text_box_trim && a->text_box_edge == b->text_box_edge;
}
int paragraph_compare(const struct paragraph *a, const struct paragraph *b) {
    int order = (a->markup > b->markup) - (a->markup < b->markup);
    if (!order) order = schema_text_text_style_compare(&a->strut, &b->strut);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->text_align > b->text_align) - (a->text_align < b->text_align);
    if (!order) order = (a->line_clamp > b->line_clamp) - (a->line_clamp < b->line_clamp);
    if (!order) order = (a->text_overflow > b->text_overflow) - (a->text_overflow < b->text_overflow);
    if (!order) order = (a->overflow_wrap > b->overflow_wrap) - (a->overflow_wrap < b->overflow_wrap);
    if (!order) order = (a->white_space > b->white_space) - (a->white_space < b->white_space);
    if (!order) order = (a->writing_mode > b->writing_mode) - (a->writing_mode < b->writing_mode);
    if (!order) order = (a->text_wrap_style > b->text_wrap_style) - (a->text_wrap_style < b->text_wrap_style);
    if (!order) order = (a->text_indent > b->text_indent) - (a->text_indent < b->text_indent);
    if (!order) order = (a->hyphens > b->hyphens) - (a->hyphens < b->hyphens);
    if (!order) order = (a->text_box_trim > b->text_box_trim) - (a->text_box_trim < b->text_box_trim);
    return order ? order : (a->text_box_edge > b->text_box_edge) - (a->text_box_edge < b->text_box_edge);
}
struct inline_edges inline_edges_clone(struct inline_edges x) {
    return x;
}
bool inline_edges_equal(struct inline_edges a, struct inline_edges b) {
    return a.start == b.start && a.end == b.end;
}
int inline_edges_compare(struct inline_edges a, struct inline_edges b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct inline_box_option inline_box_option_clone(struct inline_box_option x) {
    return x;
}
bool inline_box_option_equal(struct inline_box_option a, struct inline_box_option b) {
    return a.some == b.some && (!a.some || inline_box_equal(a.value, b.value));
}
int inline_box_option_compare(struct inline_box_option a, struct inline_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_box_compare(a.value, b.value);
}
struct text_run text_run_clone(const struct text_run *x) {
    return *x;
}
bool text_run_equal(const struct text_run *a, const struct text_run *b) {
    return slice_equal(a->text, b->text) && schema_text_text_style_equal(&a->style, &b->style) && inline_box_option_equal(a->inline_, b->inline_) && inline_edges_equal(a->edges, b->edges);
}
int text_run_compare(const struct text_run *a, const struct text_run *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = schema_text_text_style_compare(&a->style, &b->style);
    if (!order) order = inline_box_option_compare(a->inline_, b->inline_);
    return order ? order : inline_edges_compare(a->edges, b->edges);
}
struct markup_atoms markup_atoms_clone(struct markup_atoms x) {
    return x;
}
bool markup_atoms_equal(struct markup_atoms a, struct markup_atoms b) {
    return slice_equal(a.kinds, b.kinds) && slice_equal(a.faces, b.faces);
}
int markup_atoms_compare(struct markup_atoms a, struct markup_atoms b) {
    int order = slice_compare(a.kinds, b.kinds);
    return order ? order : slice_compare(a.faces, b.faces);
}
struct text_run_list text_run_list_clone(struct text_run_list x) {
    struct text_run_list copy = COPY(x);
    return copy;
}
bool text_run_list_equal(struct text_run_list a, struct text_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int text_run_list_compare(struct text_run_list a, struct text_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_measure_request text_measure_request_clone(const struct text_measure_request *x) {
    struct text_measure_request copy = *x;
    copy.runs = text_run_list_clone(copy.runs);
    return copy;
}
bool text_measure_request_equal(const struct text_measure_request *a, const struct text_measure_request *b) {
    return text_run_list_equal(a->runs, b->runs) && paragraph_equal(&a->paragraph, &b->paragraph) && axis_offer_equal(a->width, b->width) && axis_offer_equal(a->height, b->height) && markup_atoms_equal(a->atoms, b->atoms);
}
int text_measure_request_compare(const struct text_measure_request *a, const struct text_measure_request *b) {
    int order = text_run_list_compare(a->runs, b->runs);
    if (!order) order = paragraph_compare(&a->paragraph, &b->paragraph);
    if (!order) order = axis_offer_compare(a->width, b->width);
    if (!order) order = axis_offer_compare(a->height, b->height);
    return order ? order : markup_atoms_compare(a->atoms, b->atoms);
}
struct metrics_column_option metrics_column_option_clone(struct metrics_column_option x) {
    return x;
}
bool metrics_column_option_equal(struct metrics_column_option a, struct metrics_column_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int metrics_column_option_compare(struct metrics_column_option a, struct metrics_column_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct radial_option radial_option_clone(struct radial_option x) {
    return x;
}
bool radial_option_equal(struct radial_option a, struct radial_option b) {
    return a.some == b.some && (!a.some || radial_equal(&a.value, &b.value));
}
int radial_option_compare(struct radial_option a, struct radial_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return radial_compare(&a.value, &b.value);
}
struct generated_style_id_syntax_span_slice_triple_list generated_style_id_syntax_span_slice_triple_list_clone(struct generated_style_id_syntax_span_slice_triple_list x) {
    struct generated_style_id_syntax_span_slice_triple_list copy = COPY(x);
    return copy;
}
bool generated_style_id_syntax_span_slice_triple_list_equal(struct generated_style_id_syntax_span_slice_triple_list a, struct generated_style_id_syntax_span_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_syntax_span_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int generated_style_id_syntax_span_slice_triple_list_compare(struct generated_style_id_syntax_span_slice_triple_list a, struct generated_style_id_syntax_span_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_syntax_span_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_syntax_span_slice_triple generated_style_id_syntax_span_slice_triple_clone(const struct generated_style_id_syntax_span_slice_triple *x) {
    return *x;
}
bool generated_style_id_syntax_span_slice_triple_equal(const struct generated_style_id_syntax_span_slice_triple *a, const struct generated_style_id_syntax_span_slice_triple *b) {
    return a->first == b->first && syntax_span_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int generated_style_id_syntax_span_slice_triple_compare(const struct generated_style_id_syntax_span_slice_triple *a, const struct generated_style_id_syntax_span_slice_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct material_option material_option_clone(struct material_option x) {
    return x;
}
bool material_option_equal(struct material_option a, struct material_option b) {
    return a.some == b.some && (!a.some || material_equal(&a.value, &b.value));
}
int material_option_compare(struct material_option a, struct material_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return material_compare(&a.value, &b.value);
}
struct button_style_option button_style_option_clone(struct button_style_option x) {
    return x;
}
bool button_style_option_equal(struct button_style_option a, struct button_style_option b) {
    return a.some == b.some && (!a.some || button_style_equal(&a.value, &b.value));
}
int button_style_option_compare(struct button_style_option a, struct button_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return button_style_compare(&a.value, &b.value);
}
struct color_role_list color_role_list_clone(struct color_role_list x) {
    struct color_role_list copy = COPY(x);
    return copy;
}
bool color_role_list_equal(struct color_role_list a, struct color_role_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(color_role_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int color_role_list_compare(struct color_role_list a, struct color_role_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = color_role_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct schema_generated_text_style_list schema_generated_text_style_list_clone(struct schema_generated_text_style_list x) {
    struct schema_generated_text_style_list copy = COPY(x);
    EACH (item, copy) *item = schema_generated_text_style_clone(item);
    return copy;
}
bool schema_generated_text_style_list_equal(struct schema_generated_text_style_list a, struct schema_generated_text_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(schema_generated_text_style_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int schema_generated_text_style_list_compare(struct schema_generated_text_style_list a, struct schema_generated_text_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = schema_generated_text_style_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct metric_list metric_list_clone(struct metric_list x) {
    struct metric_list copy = COPY(x);
    return copy;
}
bool metric_list_equal(struct metric_list a, struct metric_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(metric_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int metric_list_compare(struct metric_list a, struct metric_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = metric_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scale_row_list scale_row_list_clone(struct scale_row_list x) {
    struct scale_row_list copy = COPY(x);
    return copy;
}
bool scale_row_list_equal(struct scale_row_list a, struct scale_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scale_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scale_row_list_compare(struct scale_row_list a, struct scale_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scale_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct control_row_list control_row_list_clone(struct control_row_list x) {
    struct control_row_list copy = COPY(x);
    return copy;
}
bool control_row_list_equal(struct control_row_list a, struct control_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(control_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int control_row_list_compare(struct control_row_list a, struct control_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = control_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct role_keys_list role_keys_list_clone(struct role_keys_list x) {
    struct role_keys_list copy = COPY(x);
    EACH (item, copy) *item = role_keys_clone(item);
    return copy;
}
bool role_keys_list_equal(struct role_keys_list a, struct role_keys_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(role_keys_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int role_keys_list_compare(struct role_keys_list a, struct role_keys_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = role_keys_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct schema_activation_point_axis_option schema_activation_point_axis_option_clone(struct schema_activation_point_axis_option x) {
    return x;
}
bool schema_activation_point_axis_option_equal(struct schema_activation_point_axis_option a, struct schema_activation_point_axis_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int schema_activation_point_axis_option_compare(struct schema_activation_point_axis_option a, struct schema_activation_point_axis_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct f32_f32_pair_schema_activation_point_axis_option_pair f32_f32_pair_schema_activation_point_axis_option_pair_clone(struct f32_f32_pair_schema_activation_point_axis_option_pair x) {
    return x;
}
bool f32_f32_pair_schema_activation_point_axis_option_pair_equal(struct f32_f32_pair_schema_activation_point_axis_option_pair a, struct f32_f32_pair_schema_activation_point_axis_option_pair b) {
    return f32_f32_pair_equal(a.first, b.first) && schema_activation_point_axis_option_equal(a.second, b.second);
}
int f32_f32_pair_schema_activation_point_axis_option_pair_compare(struct f32_f32_pair_schema_activation_point_axis_option_pair a, struct f32_f32_pair_schema_activation_point_axis_option_pair b) {
    int order = f32_f32_pair_compare(a.first, b.first);
    return order ? order : schema_activation_point_axis_option_compare(a.second, b.second);
}
struct f32_f32_pair_schema_activation_point_axis_option_pair_option f32_f32_pair_schema_activation_point_axis_option_pair_option_clone(struct f32_f32_pair_schema_activation_point_axis_option_pair_option x) {
    return x;
}
bool f32_f32_pair_schema_activation_point_axis_option_pair_option_equal(struct f32_f32_pair_schema_activation_point_axis_option_pair_option a, struct f32_f32_pair_schema_activation_point_axis_option_pair_option b) {
    return a.some == b.some && (!a.some || f32_f32_pair_schema_activation_point_axis_option_pair_equal(a.value, b.value));
}
int f32_f32_pair_schema_activation_point_axis_option_pair_option_compare(struct f32_f32_pair_schema_activation_point_axis_option_pair_option a, struct f32_f32_pair_schema_activation_point_axis_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_f32_pair_schema_activation_point_axis_option_pair_compare(a.value, b.value);
}
struct u32_bars_missing_pair u32_bars_missing_pair_clone(const struct u32_bars_missing_pair *x) {
    return *x;
}
bool u32_bars_missing_pair_equal(const struct u32_bars_missing_pair *a, const struct u32_bars_missing_pair *b) {
    return a->first == b->first && a->second == b->second;
}
int u32_bars_missing_pair_compare(const struct u32_bars_missing_pair *a, const struct u32_bars_missing_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct header_shape_u32_option header_shape_u32_option_clone(struct header_shape_u32_option x) {
    struct header_shape_u32_option copy = x;
    if (copy.some) copy.value = header_shape_u32_clone(&copy.value);
    return copy;
}
bool header_shape_u32_option_equal(struct header_shape_u32_option a, struct header_shape_u32_option b) {
    return a.some == b.some && (!a.some || header_shape_u32_equal(&a.value, &b.value));
}
int header_shape_u32_option_compare(struct header_shape_u32_option a, struct header_shape_u32_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return header_shape_u32_compare(&a.value, &b.value);
}
struct size_detent_pair_list size_detent_pair_list_clone(struct size_detent_pair_list x) {
    struct size_detent_pair_list copy = COPY(x);
    return copy;
}
bool size_detent_pair_list_equal(struct size_detent_pair_list a, struct size_detent_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_detent_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_detent_pair_list_compare(struct size_detent_pair_list a, struct size_detent_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_detent_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_detent_pair size_detent_pair_clone(struct size_detent_pair x) {
    return x;
}
bool size_detent_pair_equal(struct size_detent_pair a, struct size_detent_pair b) {
    return a.first == b.first && detent_equal(a.second, b.second);
}
int size_detent_pair_compare(struct size_detent_pair a, struct size_detent_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : detent_compare(a.second, b.second);
}
struct paint_order_own_potentials_pair_list paint_order_own_potentials_pair_list_clone(struct paint_order_own_potentials_pair_list x) {
    struct paint_order_own_potentials_pair_list copy = COPY(x);
    return copy;
}
bool paint_order_own_potentials_pair_list_equal(struct paint_order_own_potentials_pair_list a, struct paint_order_own_potentials_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paint_order_own_potentials_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int paint_order_own_potentials_pair_list_compare(struct paint_order_own_potentials_pair_list a, struct paint_order_own_potentials_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paint_order_own_potentials_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct paint_order_own_potentials_pair paint_order_own_potentials_pair_clone(struct paint_order_own_potentials_pair x) {
    return x;
}
bool paint_order_own_potentials_pair_equal(struct paint_order_own_potentials_pair a, struct paint_order_own_potentials_pair b) {
    return paint_order_own_equal(a.first, b.first) && potentials_equal(a.second, b.second);
}
int paint_order_own_potentials_pair_compare(struct paint_order_own_potentials_pair a, struct paint_order_own_potentials_pair b) {
    int order = paint_order_own_compare(a.first, b.first);
    return order ? order : potentials_compare(a.second, b.second);
}
struct paint_order_placed_list paint_order_placed_list_clone(struct paint_order_placed_list x) {
    struct paint_order_placed_list copy = COPY(x);
    return copy;
}
bool paint_order_placed_list_equal(struct paint_order_placed_list a, struct paint_order_placed_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paint_order_placed_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int paint_order_placed_list_compare(struct paint_order_placed_list a, struct paint_order_placed_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paint_order_placed_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_prop_id_x5 generated_prop_id_x5_clone(const struct generated_prop_id_x5 *x) {
    return *x;
}
bool generated_prop_id_x5_equal(const struct generated_prop_id_x5 *a, const struct generated_prop_id_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_prop_id_x5_compare(const struct generated_prop_id_x5 *a, const struct generated_prop_id_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_prop_id_x4 generated_prop_id_x4_clone(const struct generated_prop_id_x4 *x) {
    return *x;
}
bool generated_prop_id_x4_equal(const struct generated_prop_id_x4 *a, const struct generated_prop_id_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_prop_id_x4_compare(const struct generated_prop_id_x4 *a, const struct generated_prop_id_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct inset_value_option inset_value_option_clone(struct inset_value_option x) {
    return x;
}
bool inset_value_option_equal(struct inset_value_option a, struct inset_value_option b) {
    return a.some == b.some && (!a.some || inset_value_equal(a.value, b.value));
}
int inset_value_option_compare(struct inset_value_option a, struct inset_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inset_value_compare(a.value, b.value);
}
struct symbol_path_option symbol_path_option_clone(struct symbol_path_option x) {
    return x;
}
bool symbol_path_option_equal(struct symbol_path_option a, struct symbol_path_option b) {
    return a.some == b.some && (!a.some || symbol_path_equal(&a.value, &b.value));
}
int symbol_path_option_compare(struct symbol_path_option a, struct symbol_path_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return symbol_path_compare(&a.value, &b.value);
}
struct color_scheme_x3 color_scheme_x3_clone(const struct color_scheme_x3 *x) {
    return *x;
}
bool color_scheme_x3_equal(const struct color_scheme_x3 *a, const struct color_scheme_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int color_scheme_x3_compare(const struct color_scheme_x3 *a, const struct color_scheme_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct color_scheme_option color_scheme_option_clone(struct color_scheme_option x) {
    return x;
}
bool color_scheme_option_equal(struct color_scheme_option a, struct color_scheme_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int color_scheme_option_compare(struct color_scheme_option a, struct color_scheme_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct symbols_icon_option symbols_icon_option_clone(struct symbols_icon_option x) {
    return x;
}
bool symbols_icon_option_equal(struct symbols_icon_option a, struct symbols_icon_option b) {
    return a.some == b.some && (!a.some || symbols_icon_equal(&a.value, &b.value));
}
int symbols_icon_option_compare(struct symbols_icon_option a, struct symbols_icon_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return symbols_icon_compare(&a.value, &b.value);
}
struct transform_box_x5 transform_box_x5_clone(const struct transform_box_x5 *x) {
    return *x;
}
bool transform_box_x5_equal(const struct transform_box_x5 *a, const struct transform_box_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int transform_box_x5_compare(const struct transform_box_x5 *a, const struct transform_box_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct transform_box_option transform_box_option_clone(struct transform_box_option x) {
    return x;
}
bool transform_box_option_equal(struct transform_box_option a, struct transform_box_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int transform_box_option_compare(struct transform_box_option a, struct transform_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scroll_snap_stop_x2 scroll_snap_stop_x2_clone(const struct scroll_snap_stop_x2 *x) {
    return *x;
}
bool scroll_snap_stop_x2_equal(const struct scroll_snap_stop_x2 *a, const struct scroll_snap_stop_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scroll_snap_stop_x2_compare(const struct scroll_snap_stop_x2 *a, const struct scroll_snap_stop_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scroll_snap_stop_option scroll_snap_stop_option_clone(struct scroll_snap_stop_option x) {
    return x;
}
bool scroll_snap_stop_option_equal(struct scroll_snap_stop_option a, struct scroll_snap_stop_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scroll_snap_stop_option_compare(struct scroll_snap_stop_option a, struct scroll_snap_stop_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_prop_id_x376 generated_prop_id_x376_clone(const struct generated_prop_id_x376 *x) {
    return *x;
}
bool generated_prop_id_x376_equal(const struct generated_prop_id_x376 *a, const struct generated_prop_id_x376 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_prop_id_x376_compare(const struct generated_prop_id_x376 *a, const struct generated_prop_id_x376 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct widget_aria_list widget_aria_list_clone(struct widget_aria_list x) {
    struct widget_aria_list copy = COPY(x);
    return copy;
}
bool widget_aria_list_equal(struct widget_aria_list a, struct widget_aria_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(widget_aria_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int widget_aria_list_compare(struct widget_aria_list a, struct widget_aria_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = widget_aria_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct overflow_wrap_x3 overflow_wrap_x3_clone(const struct overflow_wrap_x3 *x) {
    return *x;
}
bool overflow_wrap_x3_equal(const struct overflow_wrap_x3 *a, const struct overflow_wrap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int overflow_wrap_x3_compare(const struct overflow_wrap_x3 *a, const struct overflow_wrap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct overflow_wrap_option overflow_wrap_option_clone(struct overflow_wrap_option x) {
    return x;
}
bool overflow_wrap_option_equal(struct overflow_wrap_option a, struct overflow_wrap_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int overflow_wrap_option_compare(struct overflow_wrap_option a, struct overflow_wrap_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct mix_blend_mode_x16 mix_blend_mode_x16_clone(const struct mix_blend_mode_x16 *x) {
    return *x;
}
bool mix_blend_mode_x16_equal(const struct mix_blend_mode_x16 *a, const struct mix_blend_mode_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int mix_blend_mode_x16_compare(const struct mix_blend_mode_x16 *a, const struct mix_blend_mode_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct mix_blend_mode_option mix_blend_mode_option_clone(struct mix_blend_mode_option x) {
    return x;
}
bool mix_blend_mode_option_equal(struct mix_blend_mode_option a, struct mix_blend_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int mix_blend_mode_option_compare(struct mix_blend_mode_option a, struct mix_blend_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct break_between_x4 break_between_x4_clone(const struct break_between_x4 *x) {
    return *x;
}
bool break_between_x4_equal(const struct break_between_x4 *a, const struct break_between_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int break_between_x4_compare(const struct break_between_x4 *a, const struct break_between_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct break_between_option break_between_option_clone(struct break_between_option x) {
    return x;
}
bool break_between_option_equal(struct break_between_option a, struct break_between_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int break_between_option_compare(struct break_between_option a, struct break_between_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct decorations_edit_u32_u32_triple decorations_edit_u32_u32_triple_clone(struct decorations_edit_u32_u32_triple x) {
    return x;
}
bool decorations_edit_u32_u32_triple_equal(struct decorations_edit_u32_u32_triple a, struct decorations_edit_u32_u32_triple b) {
    return decorations_edit_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int decorations_edit_u32_u32_triple_compare(struct decorations_edit_u32_u32_triple a, struct decorations_edit_u32_u32_triple b) {
    int order = decorations_edit_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct decorations_range_option decorations_range_option_clone(struct decorations_range_option x) {
    return x;
}
bool decorations_range_option_equal(struct decorations_range_option a, struct decorations_range_option b) {
    return a.some == b.some && (!a.some || decorations_range_equal(a.value, b.value));
}
int decorations_range_option_compare(struct decorations_range_option a, struct decorations_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return decorations_range_compare(a.value, b.value);
}
struct text_wrap_style_x2 text_wrap_style_x2_clone(const struct text_wrap_style_x2 *x) {
    return *x;
}
bool text_wrap_style_x2_equal(const struct text_wrap_style_x2 *a, const struct text_wrap_style_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_wrap_style_x2_compare(const struct text_wrap_style_x2 *a, const struct text_wrap_style_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_wrap_style_option text_wrap_style_option_clone(struct text_wrap_style_option x) {
    return x;
}
bool text_wrap_style_option_equal(struct text_wrap_style_option a, struct text_wrap_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_wrap_style_option_compare(struct text_wrap_style_option a, struct text_wrap_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct position_type_x5 position_type_x5_clone(const struct position_type_x5 *x) {
    return *x;
}
bool position_type_x5_equal(const struct position_type_x5 *a, const struct position_type_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int position_type_x5_compare(const struct position_type_x5 *a, const struct position_type_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct position_type_option position_type_option_clone(struct position_type_option x) {
    return x;
}
bool position_type_option_equal(struct position_type_option a, struct position_type_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int position_type_option_compare(struct position_type_option a, struct position_type_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct control_size_x4 control_size_x4_clone(const struct control_size_x4 *x) {
    return *x;
}
bool control_size_x4_equal(const struct control_size_x4 *a, const struct control_size_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int control_size_x4_compare(const struct control_size_x4 *a, const struct control_size_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct control_size_option control_size_option_clone(struct control_size_option x) {
    return x;
}
bool control_size_option_equal(struct control_size_option a, struct control_size_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int control_size_option_compare(struct control_size_option a, struct control_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct overscroll_behavior_x3 overscroll_behavior_x3_clone(const struct overscroll_behavior_x3 *x) {
    return *x;
}
bool overscroll_behavior_x3_equal(const struct overscroll_behavior_x3 *a, const struct overscroll_behavior_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int overscroll_behavior_x3_compare(const struct overscroll_behavior_x3 *a, const struct overscroll_behavior_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct overscroll_behavior_option overscroll_behavior_option_clone(struct overscroll_behavior_option x) {
    return x;
}
bool overscroll_behavior_option_equal(struct overscroll_behavior_option a, struct overscroll_behavior_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int overscroll_behavior_option_compare(struct overscroll_behavior_option a, struct overscroll_behavior_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct break_inside_x3 break_inside_x3_clone(const struct break_inside_x3 *x) {
    return *x;
}
bool break_inside_x3_equal(const struct break_inside_x3 *a, const struct break_inside_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int break_inside_x3_compare(const struct break_inside_x3 *a, const struct break_inside_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct break_inside_option break_inside_option_clone(struct break_inside_option x) {
    return x;
}
bool break_inside_option_equal(struct break_inside_option a, struct break_inside_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int break_inside_option_compare(struct break_inside_option a, struct break_inside_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct detent_option detent_option_clone(struct detent_option x) {
    return x;
}
bool detent_option_equal(struct detent_option a, struct detent_option b) {
    return a.some == b.some && (!a.some || detent_equal(a.value, b.value));
}
int detent_option_compare(struct detent_option a, struct detent_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return detent_compare(a.value, b.value);
}
struct align_self_x10 align_self_x10_clone(const struct align_self_x10 *x) {
    return *x;
}
bool align_self_x10_equal(const struct align_self_x10 *a, const struct align_self_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int align_self_x10_compare(const struct align_self_x10 *a, const struct align_self_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct align_self_option align_self_option_clone(struct align_self_option x) {
    return x;
}
bool align_self_option_equal(struct align_self_option a, struct align_self_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int align_self_option_compare(struct align_self_option a, struct align_self_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct text_anchor_x3 text_anchor_x3_clone(const struct text_anchor_x3 *x) {
    return *x;
}
bool text_anchor_x3_equal(const struct text_anchor_x3 *a, const struct text_anchor_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_anchor_x3_compare(const struct text_anchor_x3 *a, const struct text_anchor_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_anchor_option text_anchor_option_clone(struct text_anchor_option x) {
    return x;
}
bool text_anchor_option_equal(struct text_anchor_option a, struct text_anchor_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_anchor_option_compare(struct text_anchor_option a, struct text_anchor_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_optical_sizing_x2 font_optical_sizing_x2_clone(const struct font_optical_sizing_x2 *x) {
    return *x;
}
bool font_optical_sizing_x2_equal(const struct font_optical_sizing_x2 *a, const struct font_optical_sizing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int font_optical_sizing_x2_compare(const struct font_optical_sizing_x2 *a, const struct font_optical_sizing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct font_optical_sizing_option font_optical_sizing_option_clone(struct font_optical_sizing_option x) {
    return x;
}
bool font_optical_sizing_option_equal(struct font_optical_sizing_option a, struct font_optical_sizing_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int font_optical_sizing_option_compare(struct font_optical_sizing_option a, struct font_optical_sizing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct text_decoration_line_x4 text_decoration_line_x4_clone(const struct text_decoration_line_x4 *x) {
    return *x;
}
bool text_decoration_line_x4_equal(const struct text_decoration_line_x4 *a, const struct text_decoration_line_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_decoration_line_x4_compare(const struct text_decoration_line_x4 *a, const struct text_decoration_line_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_decoration_line_option text_decoration_line_option_clone(struct text_decoration_line_option x) {
    return x;
}
bool text_decoration_line_option_equal(struct text_decoration_line_option a, struct text_decoration_line_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_decoration_line_option_compare(struct text_decoration_line_option a, struct text_decoration_line_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct safe_area_policy_option safe_area_policy_option_clone(struct safe_area_policy_option x) {
    return x;
}
bool safe_area_policy_option_equal(struct safe_area_policy_option a, struct safe_area_policy_option b) {
    return a.some == b.some && (!a.some || safe_area_policy_equal(a.value, b.value));
}
int safe_area_policy_option_compare(struct safe_area_policy_option a, struct safe_area_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return safe_area_policy_compare(a.value, b.value);
}
struct generated_direction_x2 generated_direction_x2_clone(const struct generated_direction_x2 *x) {
    return *x;
}
bool generated_direction_x2_equal(const struct generated_direction_x2 *a, const struct generated_direction_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_direction_x2_compare(const struct generated_direction_x2 *a, const struct generated_direction_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_direction_option generated_direction_option_clone(struct generated_direction_option x) {
    return x;
}
bool generated_direction_option_equal(struct generated_direction_option a, struct generated_direction_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_direction_option_compare(struct generated_direction_option a, struct generated_direction_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_variant_numeric_x2 font_variant_numeric_x2_clone(const struct font_variant_numeric_x2 *x) {
    return *x;
}
bool font_variant_numeric_x2_equal(const struct font_variant_numeric_x2 *a, const struct font_variant_numeric_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int font_variant_numeric_x2_compare(const struct font_variant_numeric_x2 *a, const struct font_variant_numeric_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct font_variant_numeric_option font_variant_numeric_option_clone(struct font_variant_numeric_option x) {
    return x;
}
bool font_variant_numeric_option_equal(struct font_variant_numeric_option a, struct font_variant_numeric_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int font_variant_numeric_option_compare(struct font_variant_numeric_option a, struct font_variant_numeric_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct field_sizing_x2 field_sizing_x2_clone(const struct field_sizing_x2 *x) {
    return *x;
}
bool field_sizing_x2_equal(const struct field_sizing_x2 *a, const struct field_sizing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int field_sizing_x2_compare(const struct field_sizing_x2 *a, const struct field_sizing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct field_sizing_option field_sizing_option_clone(struct field_sizing_option x) {
    return x;
}
bool field_sizing_option_equal(struct field_sizing_option a, struct field_sizing_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int field_sizing_option_compare(struct field_sizing_option a, struct field_sizing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct safe_area_edges_x7 safe_area_edges_x7_clone(const struct safe_area_edges_x7 *x) {
    return *x;
}
bool safe_area_edges_x7_equal(const struct safe_area_edges_x7 *a, const struct safe_area_edges_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int safe_area_edges_x7_compare(const struct safe_area_edges_x7 *a, const struct safe_area_edges_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct safe_area_edges_option safe_area_edges_option_clone(struct safe_area_edges_option x) {
    return x;
}
bool safe_area_edges_option_equal(struct safe_area_edges_option a, struct safe_area_edges_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int safe_area_edges_option_compare(struct safe_area_edges_option a, struct safe_area_edges_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_touch_action_x34 generated_touch_action_x34_clone(const struct generated_touch_action_x34 *x) {
    return *x;
}
bool generated_touch_action_x34_equal(const struct generated_touch_action_x34 *a, const struct generated_touch_action_x34 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_touch_action_x34_compare(const struct generated_touch_action_x34 *a, const struct generated_touch_action_x34 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_touch_action_option generated_touch_action_option_clone(struct generated_touch_action_option x) {
    return x;
}
bool generated_touch_action_option_equal(struct generated_touch_action_option a, struct generated_touch_action_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_touch_action_option_compare(struct generated_touch_action_option a, struct generated_touch_action_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_overflow_x5 generated_overflow_x5_clone(const struct generated_overflow_x5 *x) {
    return *x;
}
bool generated_overflow_x5_equal(const struct generated_overflow_x5 *a, const struct generated_overflow_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_overflow_x5_compare(const struct generated_overflow_x5 *a, const struct generated_overflow_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_overflow_option generated_overflow_option_clone(struct generated_overflow_option x) {
    return x;
}
bool generated_overflow_option_equal(struct generated_overflow_option a, struct generated_overflow_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_overflow_option_compare(struct generated_overflow_option a, struct generated_overflow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_node_type_x38 generated_node_type_x38_clone(const struct generated_node_type_x38 *x) {
    return *x;
}
bool generated_node_type_x38_equal(const struct generated_node_type_x38 *a, const struct generated_node_type_x38 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_node_type_x38_compare(const struct generated_node_type_x38 *a, const struct generated_node_type_x38 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scroll_snap_align_option scroll_snap_align_option_clone(struct scroll_snap_align_option x) {
    return x;
}
bool scroll_snap_align_option_equal(struct scroll_snap_align_option a, struct scroll_snap_align_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scroll_snap_align_option_compare(struct scroll_snap_align_option a, struct scroll_snap_align_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct display_x4 display_x4_clone(const struct display_x4 *x) {
    return *x;
}
bool display_x4_equal(const struct display_x4 *a, const struct display_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int display_x4_compare(const struct display_x4 *a, const struct display_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct display_option display_option_clone(struct display_option x) {
    return x;
}
bool display_option_equal(struct display_option a, struct display_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int display_option_compare(struct display_option a, struct display_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct symbol_rendering_x4 symbol_rendering_x4_clone(const struct symbol_rendering_x4 *x) {
    return *x;
}
bool symbol_rendering_x4_equal(const struct symbol_rendering_x4 *a, const struct symbol_rendering_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int symbol_rendering_x4_compare(const struct symbol_rendering_x4 *a, const struct symbol_rendering_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct symbol_rendering_option symbol_rendering_option_clone(struct symbol_rendering_option x) {
    return x;
}
bool symbol_rendering_option_equal(struct symbol_rendering_option a, struct symbol_rendering_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int symbol_rendering_option_compare(struct symbol_rendering_option a, struct symbol_rendering_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct text_transform_x4 text_transform_x4_clone(const struct text_transform_x4 *x) {
    return *x;
}
bool text_transform_x4_equal(const struct text_transform_x4 *a, const struct text_transform_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_transform_x4_compare(const struct text_transform_x4 *a, const struct text_transform_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_transform_option text_transform_option_clone(struct text_transform_option x) {
    return x;
}
bool text_transform_option_equal(struct text_transform_option a, struct text_transform_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_transform_option_compare(struct text_transform_option a, struct text_transform_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct position_area_x42 position_area_x42_clone(const struct position_area_x42 *x) {
    return *x;
}
bool position_area_x42_equal(const struct position_area_x42 *a, const struct position_area_x42 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int position_area_x42_compare(const struct position_area_x42 *a, const struct position_area_x42 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct position_area_option position_area_option_clone(struct position_area_option x) {
    return x;
}
bool position_area_option_equal(struct position_area_option a, struct position_area_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int position_area_option_compare(struct position_area_option a, struct position_area_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct isolation_x2 isolation_x2_clone(const struct isolation_x2 *x) {
    return *x;
}
bool isolation_x2_equal(const struct isolation_x2 *a, const struct isolation_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int isolation_x2_compare(const struct isolation_x2 *a, const struct isolation_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct isolation_option isolation_option_clone(struct isolation_option x) {
    return x;
}
bool isolation_option_equal(struct isolation_option a, struct isolation_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int isolation_option_compare(struct isolation_option a, struct isolation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct flex_direction_x4 flex_direction_x4_clone(const struct flex_direction_x4 *x) {
    return *x;
}
bool flex_direction_x4_equal(const struct flex_direction_x4 *a, const struct flex_direction_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int flex_direction_x4_compare(const struct flex_direction_x4 *a, const struct flex_direction_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct flex_direction_option flex_direction_option_clone(struct flex_direction_option x) {
    return x;
}
bool flex_direction_option_equal(struct flex_direction_option a, struct flex_direction_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int flex_direction_option_compare(struct flex_direction_option a, struct flex_direction_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scroll_edge_effect_x4 scroll_edge_effect_x4_clone(const struct scroll_edge_effect_x4 *x) {
    return *x;
}
bool scroll_edge_effect_x4_equal(const struct scroll_edge_effect_x4 *a, const struct scroll_edge_effect_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scroll_edge_effect_x4_compare(const struct scroll_edge_effect_x4 *a, const struct scroll_edge_effect_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scroll_edge_effect_option scroll_edge_effect_option_clone(struct scroll_edge_effect_option x) {
    return x;
}
bool scroll_edge_effect_option_equal(struct scroll_edge_effect_option a, struct scroll_edge_effect_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scroll_edge_effect_option_compare(struct scroll_edge_effect_option a, struct scroll_edge_effect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_features_option font_features_option_clone(struct font_features_option x) {
    return x;
}
bool font_features_option_equal(struct font_features_option a, struct font_features_option b) {
    return a.some == b.some && (!a.some || font_features_equal(&a.value, &b.value));
}
int font_features_option_compare(struct font_features_option a, struct font_features_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_features_compare(&a.value, &b.value);
}
struct background_attachment_x2 background_attachment_x2_clone(const struct background_attachment_x2 *x) {
    return *x;
}
bool background_attachment_x2_equal(const struct background_attachment_x2 *a, const struct background_attachment_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int background_attachment_x2_compare(const struct background_attachment_x2 *a, const struct background_attachment_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct background_attachment_option background_attachment_option_clone(struct background_attachment_option x) {
    return x;
}
bool background_attachment_option_equal(struct background_attachment_option a, struct background_attachment_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int background_attachment_option_compare(struct background_attachment_option a, struct background_attachment_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct text_align_x6 text_align_x6_clone(const struct text_align_x6 *x) {
    return *x;
}
bool text_align_x6_equal(const struct text_align_x6 *a, const struct text_align_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_align_x6_compare(const struct text_align_x6 *a, const struct text_align_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_align_option text_align_option_clone(struct text_align_option x) {
    return x;
}
bool text_align_option_equal(struct text_align_option a, struct text_align_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_align_option_compare(struct text_align_option a, struct text_align_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct dominant_baseline_x9 dominant_baseline_x9_clone(const struct dominant_baseline_x9 *x) {
    return *x;
}
bool dominant_baseline_x9_equal(const struct dominant_baseline_x9 *a, const struct dominant_baseline_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int dominant_baseline_x9_compare(const struct dominant_baseline_x9 *a, const struct dominant_baseline_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct dominant_baseline_option dominant_baseline_option_clone(struct dominant_baseline_option x) {
    return x;
}
bool dominant_baseline_option_equal(struct dominant_baseline_option a, struct dominant_baseline_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int dominant_baseline_option_compare(struct dominant_baseline_option a, struct dominant_baseline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct flex_wrap_x3 flex_wrap_x3_clone(const struct flex_wrap_x3 *x) {
    return *x;
}
bool flex_wrap_x3_equal(const struct flex_wrap_x3 *a, const struct flex_wrap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int flex_wrap_x3_compare(const struct flex_wrap_x3 *a, const struct flex_wrap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct flex_wrap_option flex_wrap_option_clone(struct flex_wrap_option x) {
    return x;
}
bool flex_wrap_option_equal(struct flex_wrap_option a, struct flex_wrap_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int flex_wrap_option_compare(struct flex_wrap_option a, struct flex_wrap_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_variant_ligatures_x10 font_variant_ligatures_x10_clone(const struct font_variant_ligatures_x10 *x) {
    return *x;
}
bool font_variant_ligatures_x10_equal(const struct font_variant_ligatures_x10 *a, const struct font_variant_ligatures_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int font_variant_ligatures_x10_compare(const struct font_variant_ligatures_x10 *a, const struct font_variant_ligatures_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct font_variant_ligatures_option font_variant_ligatures_option_clone(struct font_variant_ligatures_option x) {
    return x;
}
bool font_variant_ligatures_option_equal(struct font_variant_ligatures_option a, struct font_variant_ligatures_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int font_variant_ligatures_option_compare(struct font_variant_ligatures_option a, struct font_variant_ligatures_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scroll_snap_type_x7 scroll_snap_type_x7_clone(const struct scroll_snap_type_x7 *x) {
    return *x;
}
bool scroll_snap_type_x7_equal(const struct scroll_snap_type_x7 *a, const struct scroll_snap_type_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scroll_snap_type_x7_compare(const struct scroll_snap_type_x7 *a, const struct scroll_snap_type_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scroll_snap_type_option scroll_snap_type_option_clone(struct scroll_snap_type_option x) {
    return x;
}
bool scroll_snap_type_option_equal(struct scroll_snap_type_option a, struct scroll_snap_type_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scroll_snap_type_option_compare(struct scroll_snap_type_option a, struct scroll_snap_type_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct justify_content_x9 justify_content_x9_clone(const struct justify_content_x9 *x) {
    return *x;
}
bool justify_content_x9_equal(const struct justify_content_x9 *a, const struct justify_content_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int justify_content_x9_compare(const struct justify_content_x9 *a, const struct justify_content_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct justify_content_option justify_content_option_clone(struct justify_content_option x) {
    return x;
}
bool justify_content_option_equal(struct justify_content_option a, struct justify_content_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int justify_content_option_compare(struct justify_content_option a, struct justify_content_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct cursor_x36 cursor_x36_clone(const struct cursor_x36 *x) {
    return *x;
}
bool cursor_x36_equal(const struct cursor_x36 *a, const struct cursor_x36 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int cursor_x36_compare(const struct cursor_x36 *a, const struct cursor_x36 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct cursor_option cursor_option_clone(struct cursor_option x) {
    return x;
}
bool cursor_option_equal(struct cursor_option a, struct cursor_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int cursor_option_compare(struct cursor_option a, struct cursor_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct timeline_axis_x4 timeline_axis_x4_clone(const struct timeline_axis_x4 *x) {
    return *x;
}
bool timeline_axis_x4_equal(const struct timeline_axis_x4 *a, const struct timeline_axis_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int timeline_axis_x4_compare(const struct timeline_axis_x4 *a, const struct timeline_axis_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct timeline_axis_option timeline_axis_option_clone(struct timeline_axis_option x) {
    return x;
}
bool timeline_axis_option_equal(struct timeline_axis_option a, struct timeline_axis_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int timeline_axis_option_compare(struct timeline_axis_option a, struct timeline_axis_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct dynamic_range_limit_x3 dynamic_range_limit_x3_clone(const struct dynamic_range_limit_x3 *x) {
    return *x;
}
bool dynamic_range_limit_x3_equal(const struct dynamic_range_limit_x3 *a, const struct dynamic_range_limit_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int dynamic_range_limit_x3_compare(const struct dynamic_range_limit_x3 *a, const struct dynamic_range_limit_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct dynamic_range_limit_option dynamic_range_limit_option_clone(struct dynamic_range_limit_option x) {
    return x;
}
bool dynamic_range_limit_option_equal(struct dynamic_range_limit_option a, struct dynamic_range_limit_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int dynamic_range_limit_option_compare(struct dynamic_range_limit_option a, struct dynamic_range_limit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct vector_effect_x2 vector_effect_x2_clone(const struct vector_effect_x2 *x) {
    return *x;
}
bool vector_effect_x2_equal(const struct vector_effect_x2 *a, const struct vector_effect_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int vector_effect_x2_compare(const struct vector_effect_x2 *a, const struct vector_effect_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct vector_effect_option vector_effect_option_clone(struct vector_effect_option x) {
    return x;
}
bool vector_effect_option_equal(struct vector_effect_option a, struct vector_effect_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int vector_effect_option_compare(struct vector_effect_option a, struct vector_effect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ignore_option ignore_option_clone(struct ignore_option x) {
    return x;
}
bool ignore_option_equal(struct ignore_option a, struct ignore_option b) {
    return a.some == b.some && (!a.some || ignore_equal(a.value, b.value));
}
int ignore_option_compare(struct ignore_option a, struct ignore_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ignore_compare(a.value, b.value);
}
struct mask_type_x2 mask_type_x2_clone(const struct mask_type_x2 *x) {
    return *x;
}
bool mask_type_x2_equal(const struct mask_type_x2 *a, const struct mask_type_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int mask_type_x2_compare(const struct mask_type_x2 *a, const struct mask_type_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct mask_type_option mask_type_option_clone(struct mask_type_option x) {
    return x;
}
bool mask_type_option_equal(struct mask_type_option a, struct mask_type_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int mask_type_option_compare(struct mask_type_option a, struct mask_type_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct outline_style_x2 outline_style_x2_clone(const struct outline_style_x2 *x) {
    return *x;
}
bool outline_style_x2_equal(const struct outline_style_x2 *a, const struct outline_style_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int outline_style_x2_compare(const struct outline_style_x2 *a, const struct outline_style_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct outline_style_option outline_style_option_clone(struct outline_style_option x) {
    return x;
}
bool outline_style_option_equal(struct outline_style_option a, struct outline_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int outline_style_option_compare(struct outline_style_option a, struct outline_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct press_haptic_x7 press_haptic_x7_clone(const struct press_haptic_x7 *x) {
    return *x;
}
bool press_haptic_x7_equal(const struct press_haptic_x7 *a, const struct press_haptic_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int press_haptic_x7_compare(const struct press_haptic_x7 *a, const struct press_haptic_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct press_haptic_option press_haptic_option_clone(struct press_haptic_option x) {
    return x;
}
bool press_haptic_option_equal(struct press_haptic_option a, struct press_haptic_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int press_haptic_option_compare(struct press_haptic_option a, struct press_haptic_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct tint_adjustment_x3 tint_adjustment_x3_clone(const struct tint_adjustment_x3 *x) {
    return *x;
}
bool tint_adjustment_x3_equal(const struct tint_adjustment_x3 *a, const struct tint_adjustment_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int tint_adjustment_x3_compare(const struct tint_adjustment_x3 *a, const struct tint_adjustment_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct tint_adjustment_option tint_adjustment_option_clone(struct tint_adjustment_option x) {
    return x;
}
bool tint_adjustment_option_equal(struct tint_adjustment_option a, struct tint_adjustment_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int tint_adjustment_option_compare(struct tint_adjustment_option a, struct tint_adjustment_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct writing_mode_x2 writing_mode_x2_clone(const struct writing_mode_x2 *x) {
    return *x;
}
bool writing_mode_x2_equal(const struct writing_mode_x2 *a, const struct writing_mode_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int writing_mode_x2_compare(const struct writing_mode_x2 *a, const struct writing_mode_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct writing_mode_option writing_mode_option_clone(struct writing_mode_option x) {
    return x;
}
bool writing_mode_option_equal(struct writing_mode_option a, struct writing_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int writing_mode_option_compare(struct writing_mode_option a, struct writing_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct text_box_edge_x7 text_box_edge_x7_clone(const struct text_box_edge_x7 *x) {
    return *x;
}
bool text_box_edge_x7_equal(const struct text_box_edge_x7 *a, const struct text_box_edge_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_box_edge_x7_compare(const struct text_box_edge_x7 *a, const struct text_box_edge_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_box_edge_option text_box_edge_option_clone(struct text_box_edge_option x) {
    return x;
}
bool text_box_edge_option_equal(struct text_box_edge_option a, struct text_box_edge_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_box_edge_option_compare(struct text_box_edge_option a, struct text_box_edge_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_style_x2 font_style_x2_clone(const struct font_style_x2 *x) {
    return *x;
}
bool font_style_x2_equal(const struct font_style_x2 *a, const struct font_style_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int font_style_x2_compare(const struct font_style_x2 *a, const struct font_style_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct font_style_option font_style_option_clone(struct font_style_option x) {
    return x;
}
bool font_style_option_equal(struct font_style_option a, struct font_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int font_style_option_compare(struct font_style_option a, struct font_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct interpolate_size_x2 interpolate_size_x2_clone(const struct interpolate_size_x2 *x) {
    return *x;
}
bool interpolate_size_x2_equal(const struct interpolate_size_x2 *a, const struct interpolate_size_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int interpolate_size_x2_compare(const struct interpolate_size_x2 *a, const struct interpolate_size_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct interpolate_size_option interpolate_size_option_clone(struct interpolate_size_option x) {
    return x;
}
bool interpolate_size_option_equal(struct interpolate_size_option a, struct interpolate_size_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int interpolate_size_option_compare(struct interpolate_size_option a, struct interpolate_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct smart_invert_x2 smart_invert_x2_clone(const struct smart_invert_x2 *x) {
    return *x;
}
bool smart_invert_x2_equal(const struct smart_invert_x2 *a, const struct smart_invert_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int smart_invert_x2_compare(const struct smart_invert_x2 *a, const struct smart_invert_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct smart_invert_option smart_invert_option_clone(struct smart_invert_option x) {
    return x;
}
bool smart_invert_option_equal(struct smart_invert_option a, struct smart_invert_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int smart_invert_option_compare(struct smart_invert_option a, struct smart_invert_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct resize_x6 resize_x6_clone(const struct resize_x6 *x) {
    return *x;
}
bool resize_x6_equal(const struct resize_x6 *a, const struct resize_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int resize_x6_compare(const struct resize_x6 *a, const struct resize_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct resize_option resize_option_clone(struct resize_option x) {
    return x;
}
bool resize_option_equal(struct resize_option a, struct resize_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int resize_option_compare(struct resize_option a, struct resize_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct box_sizing_x2 box_sizing_x2_clone(const struct box_sizing_x2 *x) {
    return *x;
}
bool box_sizing_x2_equal(const struct box_sizing_x2 *a, const struct box_sizing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int box_sizing_x2_compare(const struct box_sizing_x2 *a, const struct box_sizing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct box_sizing_option box_sizing_option_clone(struct box_sizing_option x) {
    return x;
}
bool box_sizing_option_equal(struct box_sizing_option a, struct box_sizing_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int box_sizing_option_compare(struct box_sizing_option a, struct box_sizing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct backface_visibility_x2 backface_visibility_x2_clone(const struct backface_visibility_x2 *x) {
    return *x;
}
bool backface_visibility_x2_equal(const struct backface_visibility_x2 *a, const struct backface_visibility_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int backface_visibility_x2_compare(const struct backface_visibility_x2 *a, const struct backface_visibility_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct backface_visibility_option backface_visibility_option_clone(struct backface_visibility_option x) {
    return x;
}
bool backface_visibility_option_equal(struct backface_visibility_option a, struct backface_visibility_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int backface_visibility_option_compare(struct backface_visibility_option a, struct backface_visibility_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct align_items_x10 align_items_x10_clone(const struct align_items_x10 *x) {
    return *x;
}
bool align_items_x10_equal(const struct align_items_x10 *a, const struct align_items_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int align_items_x10_compare(const struct align_items_x10 *a, const struct align_items_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct align_items_option align_items_option_clone(struct align_items_option x) {
    return x;
}
bool align_items_option_equal(struct align_items_option a, struct align_items_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int align_items_option_compare(struct align_items_option a, struct align_items_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct control_corner_style_x5 control_corner_style_x5_clone(const struct control_corner_style_x5 *x) {
    return *x;
}
bool control_corner_style_x5_equal(const struct control_corner_style_x5 *a, const struct control_corner_style_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int control_corner_style_x5_compare(const struct control_corner_style_x5 *a, const struct control_corner_style_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct control_corner_style_option control_corner_style_option_clone(struct control_corner_style_option x) {
    return x;
}
bool control_corner_style_option_equal(struct control_corner_style_option a, struct control_corner_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int control_corner_style_option_compare(struct control_corner_style_option a, struct control_corner_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_style_id_x12 generated_style_id_x12_clone(const struct generated_style_id_x12 *x) {
    return *x;
}
bool generated_style_id_x12_equal(const struct generated_style_id_x12 *a, const struct generated_style_id_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_style_id_x12_compare(const struct generated_style_id_x12 *a, const struct generated_style_id_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct stroke_linecap_x3 stroke_linecap_x3_clone(const struct stroke_linecap_x3 *x) {
    return *x;
}
bool stroke_linecap_x3_equal(const struct stroke_linecap_x3 *a, const struct stroke_linecap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int stroke_linecap_x3_compare(const struct stroke_linecap_x3 *a, const struct stroke_linecap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct stroke_linecap_option stroke_linecap_option_clone(struct stroke_linecap_option x) {
    return x;
}
bool stroke_linecap_option_equal(struct stroke_linecap_option a, struct stroke_linecap_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stroke_linecap_option_compare(struct stroke_linecap_option a, struct stroke_linecap_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_variations_option font_variations_option_clone(struct font_variations_option x) {
    return x;
}
bool font_variations_option_equal(struct font_variations_option a, struct font_variations_option b) {
    return a.some == b.some && (!a.some || font_variations_equal(&a.value, &b.value));
}
int font_variations_option_compare(struct font_variations_option a, struct font_variations_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_variations_compare(&a.value, &b.value);
}
struct column_fill_x2 column_fill_x2_clone(const struct column_fill_x2 *x) {
    return *x;
}
bool column_fill_x2_equal(const struct column_fill_x2 *a, const struct column_fill_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int column_fill_x2_compare(const struct column_fill_x2 *a, const struct column_fill_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct column_fill_option column_fill_option_clone(struct column_fill_option x) {
    return x;
}
bool column_fill_option_equal(struct column_fill_option a, struct column_fill_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int column_fill_option_compare(struct column_fill_option a, struct column_fill_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct hover_effect_x5 hover_effect_x5_clone(const struct hover_effect_x5 *x) {
    return *x;
}
bool hover_effect_x5_equal(const struct hover_effect_x5 *a, const struct hover_effect_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int hover_effect_x5_compare(const struct hover_effect_x5 *a, const struct hover_effect_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct hover_effect_option hover_effect_option_clone(struct hover_effect_option x) {
    return x;
}
bool hover_effect_option_equal(struct hover_effect_option a, struct hover_effect_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int hover_effect_option_compare(struct hover_effect_option a, struct hover_effect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct text_box_trim_x4 text_box_trim_x4_clone(const struct text_box_trim_x4 *x) {
    return *x;
}
bool text_box_trim_x4_equal(const struct text_box_trim_x4 *a, const struct text_box_trim_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_box_trim_x4_compare(const struct text_box_trim_x4 *a, const struct text_box_trim_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_box_trim_option text_box_trim_option_clone(struct text_box_trim_option x) {
    return x;
}
bool text_box_trim_option_equal(struct text_box_trim_option a, struct text_box_trim_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_box_trim_option_compare(struct text_box_trim_option a, struct text_box_trim_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct white_space_x5 white_space_x5_clone(const struct white_space_x5 *x) {
    return *x;
}
bool white_space_x5_equal(const struct white_space_x5 *a, const struct white_space_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int white_space_x5_compare(const struct white_space_x5 *a, const struct white_space_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct white_space_option white_space_option_clone(struct white_space_option x) {
    return x;
}
bool white_space_option_equal(struct white_space_option a, struct white_space_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int white_space_option_compare(struct white_space_option a, struct white_space_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_safe_area_x6 generated_safe_area_x6_clone(const struct generated_safe_area_x6 *x) {
    return *x;
}
bool generated_safe_area_x6_equal(const struct generated_safe_area_x6 *a, const struct generated_safe_area_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_safe_area_x6_compare(const struct generated_safe_area_x6 *a, const struct generated_safe_area_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct stroke_linejoin_x3 stroke_linejoin_x3_clone(const struct stroke_linejoin_x3 *x) {
    return *x;
}
bool stroke_linejoin_x3_equal(const struct stroke_linejoin_x3 *a, const struct stroke_linejoin_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int stroke_linejoin_x3_compare(const struct stroke_linejoin_x3 *a, const struct stroke_linejoin_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct stroke_linejoin_option stroke_linejoin_option_clone(struct stroke_linejoin_option x) {
    return x;
}
bool stroke_linejoin_option_equal(struct stroke_linejoin_option a, struct stroke_linejoin_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stroke_linejoin_option_compare(struct stroke_linejoin_option a, struct stroke_linejoin_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct user_select_x5 user_select_x5_clone(const struct user_select_x5 *x) {
    return *x;
}
bool user_select_x5_equal(const struct user_select_x5 *a, const struct user_select_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int user_select_x5_compare(const struct user_select_x5 *a, const struct user_select_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct user_select_option user_select_option_clone(struct user_select_option x) {
    return x;
}
bool user_select_option_equal(struct user_select_option a, struct user_select_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int user_select_option_compare(struct user_select_option a, struct user_select_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct control_kind_option control_kind_option_clone(struct control_kind_option x) {
    return x;
}
bool control_kind_option_equal(struct control_kind_option a, struct control_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int control_kind_option_compare(struct control_kind_option a, struct control_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct justify_items_x30 justify_items_x30_clone(const struct justify_items_x30 *x) {
    return *x;
}
bool justify_items_x30_equal(const struct justify_items_x30 *a, const struct justify_items_x30 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int justify_items_x30_compare(const struct justify_items_x30 *a, const struct justify_items_x30 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct justify_items_option justify_items_option_clone(struct justify_items_option x) {
    return x;
}
bool justify_items_option_equal(struct justify_items_option a, struct justify_items_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int justify_items_option_compare(struct justify_items_option a, struct justify_items_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct column_rule_style_x3 column_rule_style_x3_clone(const struct column_rule_style_x3 *x) {
    return *x;
}
bool column_rule_style_x3_equal(const struct column_rule_style_x3 *a, const struct column_rule_style_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int column_rule_style_x3_compare(const struct column_rule_style_x3 *a, const struct column_rule_style_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct column_rule_style_option column_rule_style_option_clone(struct column_rule_style_option x) {
    return x;
}
bool column_rule_style_option_equal(struct column_rule_style_option a, struct column_rule_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int column_rule_style_option_compare(struct column_rule_style_option a, struct column_rule_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct hyphens_x3 hyphens_x3_clone(const struct hyphens_x3 *x) {
    return *x;
}
bool hyphens_x3_equal(const struct hyphens_x3 *a, const struct hyphens_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int hyphens_x3_compare(const struct hyphens_x3 *a, const struct hyphens_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct hyphens_option hyphens_option_clone(struct hyphens_option x) {
    return x;
}
bool hyphens_option_equal(struct hyphens_option a, struct hyphens_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int hyphens_option_compare(struct hyphens_option a, struct hyphens_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct object_fit_x5 object_fit_x5_clone(const struct object_fit_x5 *x) {
    return *x;
}
bool object_fit_x5_equal(const struct object_fit_x5 *a, const struct object_fit_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int object_fit_x5_compare(const struct object_fit_x5 *a, const struct object_fit_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct object_fit_option object_fit_option_clone(struct object_fit_option x) {
    return x;
}
bool object_fit_option_equal(struct object_fit_option a, struct object_fit_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int object_fit_option_compare(struct object_fit_option a, struct object_fit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct background_clip_x4 background_clip_x4_clone(const struct background_clip_x4 *x) {
    return *x;
}
bool background_clip_x4_equal(const struct background_clip_x4 *a, const struct background_clip_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int background_clip_x4_compare(const struct background_clip_x4 *a, const struct background_clip_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct background_clip_option background_clip_option_clone(struct background_clip_option x) {
    return x;
}
bool background_clip_option_equal(struct background_clip_option a, struct background_clip_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int background_clip_option_compare(struct background_clip_option a, struct background_clip_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct op_code_x9 op_code_x9_clone(const struct op_code_x9 *x) {
    return *x;
}
bool op_code_x9_equal(const struct op_code_x9 *a, const struct op_code_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int op_code_x9_compare(const struct op_code_x9 *a, const struct op_code_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_x261 generated_style_id_x261_clone(const struct generated_style_id_x261 *x) {
    return *x;
}
bool generated_style_id_x261_equal(const struct generated_style_id_x261 *a, const struct generated_style_id_x261 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_style_id_x261_compare(const struct generated_style_id_x261 *a, const struct generated_style_id_x261 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_option generated_style_id_option_clone(struct generated_style_id_option x) {
    return x;
}
bool generated_style_id_option_equal(struct generated_style_id_option a, struct generated_style_id_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int generated_style_id_option_compare(struct generated_style_id_option a, struct generated_style_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct clip_rule_x2 clip_rule_x2_clone(const struct clip_rule_x2 *x) {
    return *x;
}
bool clip_rule_x2_equal(const struct clip_rule_x2 *a, const struct clip_rule_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int clip_rule_x2_compare(const struct clip_rule_x2 *a, const struct clip_rule_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct clip_rule_option clip_rule_option_clone(struct clip_rule_option x) {
    return x;
}
bool clip_rule_option_equal(struct clip_rule_option a, struct clip_rule_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int clip_rule_option_compare(struct clip_rule_option a, struct clip_rule_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct content_transition_x3 content_transition_x3_clone(const struct content_transition_x3 *x) {
    return *x;
}
bool content_transition_x3_equal(const struct content_transition_x3 *a, const struct content_transition_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int content_transition_x3_compare(const struct content_transition_x3 *a, const struct content_transition_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct content_transition_option content_transition_option_clone(struct content_transition_option x) {
    return x;
}
bool content_transition_option_equal(struct content_transition_option a, struct content_transition_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int content_transition_option_compare(struct content_transition_option a, struct content_transition_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct wrap_flow_x7 wrap_flow_x7_clone(const struct wrap_flow_x7 *x) {
    return *x;
}
bool wrap_flow_x7_equal(const struct wrap_flow_x7 *a, const struct wrap_flow_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int wrap_flow_x7_compare(const struct wrap_flow_x7 *a, const struct wrap_flow_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct wrap_flow_option wrap_flow_option_clone(struct wrap_flow_option x) {
    return x;
}
bool wrap_flow_option_equal(struct wrap_flow_option a, struct wrap_flow_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int wrap_flow_option_compare(struct wrap_flow_option a, struct wrap_flow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct align_content_x10 align_content_x10_clone(const struct align_content_x10 *x) {
    return *x;
}
bool align_content_x10_equal(const struct align_content_x10 *a, const struct align_content_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int align_content_x10_compare(const struct align_content_x10 *a, const struct align_content_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct align_content_option align_content_option_clone(struct align_content_option x) {
    return x;
}
bool align_content_option_equal(struct align_content_option a, struct align_content_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int align_content_option_compare(struct align_content_option a, struct align_content_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct animation_trigger_x2 animation_trigger_x2_clone(const struct animation_trigger_x2 *x) {
    return *x;
}
bool animation_trigger_x2_equal(const struct animation_trigger_x2 *a, const struct animation_trigger_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int animation_trigger_x2_compare(const struct animation_trigger_x2 *a, const struct animation_trigger_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct animation_trigger_option animation_trigger_option_clone(struct animation_trigger_option x) {
    return x;
}
bool animation_trigger_option_equal(struct animation_trigger_option a, struct animation_trigger_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int animation_trigger_option_compare(struct animation_trigger_option a, struct animation_trigger_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_smoothing_x2 font_smoothing_x2_clone(const struct font_smoothing_x2 *x) {
    return *x;
}
bool font_smoothing_x2_equal(const struct font_smoothing_x2 *a, const struct font_smoothing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int font_smoothing_x2_compare(const struct font_smoothing_x2 *a, const struct font_smoothing_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct font_smoothing_option font_smoothing_option_clone(struct font_smoothing_option x) {
    return x;
}
bool font_smoothing_option_equal(struct font_smoothing_option a, struct font_smoothing_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int font_smoothing_option_compare(struct font_smoothing_option a, struct font_smoothing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct image_rendering_x3 image_rendering_x3_clone(const struct image_rendering_x3 *x) {
    return *x;
}
bool image_rendering_x3_equal(const struct image_rendering_x3 *a, const struct image_rendering_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int image_rendering_x3_compare(const struct image_rendering_x3 *a, const struct image_rendering_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct image_rendering_option image_rendering_option_clone(struct image_rendering_option x) {
    return x;
}
bool image_rendering_option_equal(struct image_rendering_option a, struct image_rendering_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int image_rendering_option_compare(struct image_rendering_option a, struct image_rendering_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct symbol_effect_x9 symbol_effect_x9_clone(const struct symbol_effect_x9 *x) {
    return *x;
}
bool symbol_effect_x9_equal(const struct symbol_effect_x9 *a, const struct symbol_effect_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int symbol_effect_x9_compare(const struct symbol_effect_x9 *a, const struct symbol_effect_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct symbol_effect_option symbol_effect_option_clone(struct symbol_effect_option x) {
    return x;
}
bool symbol_effect_option_equal(struct symbol_effect_option a, struct symbol_effect_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int symbol_effect_option_compare(struct symbol_effect_option a, struct symbol_effect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scrollbar_width_x3 scrollbar_width_x3_clone(const struct scrollbar_width_x3 *x) {
    return *x;
}
bool scrollbar_width_x3_equal(const struct scrollbar_width_x3 *a, const struct scrollbar_width_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scrollbar_width_x3_compare(const struct scrollbar_width_x3 *a, const struct scrollbar_width_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scrollbar_width_option scrollbar_width_option_clone(struct scrollbar_width_option x) {
    return x;
}
bool scrollbar_width_option_equal(struct scrollbar_width_option a, struct scrollbar_width_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scrollbar_width_option_compare(struct scrollbar_width_option a, struct scrollbar_width_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct vertical_align_x4 vertical_align_x4_clone(const struct vertical_align_x4 *x) {
    return *x;
}
bool vertical_align_x4_equal(const struct vertical_align_x4 *a, const struct vertical_align_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int vertical_align_x4_compare(const struct vertical_align_x4 *a, const struct vertical_align_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct vertical_align_option vertical_align_option_clone(struct vertical_align_option x) {
    return x;
}
bool vertical_align_option_equal(struct vertical_align_option a, struct vertical_align_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int vertical_align_option_compare(struct vertical_align_option a, struct vertical_align_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct border_style_x6 border_style_x6_clone(const struct border_style_x6 *x) {
    return *x;
}
bool border_style_x6_equal(const struct border_style_x6 *a, const struct border_style_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int border_style_x6_compare(const struct border_style_x6 *a, const struct border_style_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct border_style_option border_style_option_clone(struct border_style_option x) {
    return x;
}
bool border_style_option_equal(struct border_style_option a, struct border_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int border_style_option_compare(struct border_style_option a, struct border_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct pointer_events_x11 pointer_events_x11_clone(const struct pointer_events_x11 *x) {
    return *x;
}
bool pointer_events_x11_equal(const struct pointer_events_x11 *a, const struct pointer_events_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int pointer_events_x11_compare(const struct pointer_events_x11 *a, const struct pointer_events_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct pointer_events_option pointer_events_option_clone(struct pointer_events_option x) {
    return x;
}
bool pointer_events_option_equal(struct pointer_events_option a, struct pointer_events_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int pointer_events_option_compare(struct pointer_events_option a, struct pointer_events_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scroll_snap_align_x16 scroll_snap_align_x16_clone(const struct scroll_snap_align_x16 *x) {
    return *x;
}
bool scroll_snap_align_x16_equal(const struct scroll_snap_align_x16 *a, const struct scroll_snap_align_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scroll_snap_align_x16_compare(const struct scroll_snap_align_x16 *a, const struct scroll_snap_align_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_overflow_x3 text_overflow_x3_clone(const struct text_overflow_x3 *x) {
    return *x;
}
bool text_overflow_x3_equal(const struct text_overflow_x3 *a, const struct text_overflow_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int text_overflow_x3_compare(const struct text_overflow_x3 *a, const struct text_overflow_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_overflow_option text_overflow_option_clone(struct text_overflow_option x) {
    return x;
}
bool text_overflow_option_equal(struct text_overflow_option a, struct text_overflow_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_overflow_option_compare(struct text_overflow_option a, struct text_overflow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct color_interpolation_filters_x3 color_interpolation_filters_x3_clone(const struct color_interpolation_filters_x3 *x) {
    return *x;
}
bool color_interpolation_filters_x3_equal(const struct color_interpolation_filters_x3 *a, const struct color_interpolation_filters_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int color_interpolation_filters_x3_compare(const struct color_interpolation_filters_x3 *a, const struct color_interpolation_filters_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct color_interpolation_filters_option color_interpolation_filters_option_clone(struct color_interpolation_filters_option x) {
    return x;
}
bool color_interpolation_filters_option_equal(struct color_interpolation_filters_option a, struct color_interpolation_filters_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int color_interpolation_filters_option_compare(struct color_interpolation_filters_option a, struct color_interpolation_filters_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct content_visibility_x3 content_visibility_x3_clone(const struct content_visibility_x3 *x) {
    return *x;
}
bool content_visibility_x3_equal(const struct content_visibility_x3 *a, const struct content_visibility_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int content_visibility_x3_compare(const struct content_visibility_x3 *a, const struct content_visibility_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct content_visibility_option content_visibility_option_clone(struct content_visibility_option x) {
    return x;
}
bool content_visibility_option_equal(struct content_visibility_option a, struct content_visibility_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int content_visibility_option_compare(struct content_visibility_option a, struct content_visibility_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct appearance_x3 appearance_x3_clone(const struct appearance_x3 *x) {
    return *x;
}
bool appearance_x3_equal(const struct appearance_x3 *a, const struct appearance_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int appearance_x3_compare(const struct appearance_x3 *a, const struct appearance_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct appearance_option appearance_option_clone(struct appearance_option x) {
    return x;
}
bool appearance_option_equal(struct appearance_option a, struct appearance_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int appearance_option_compare(struct appearance_option a, struct appearance_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct fill_rule_x2 fill_rule_x2_clone(const struct fill_rule_x2 *x) {
    return *x;
}
bool fill_rule_x2_equal(const struct fill_rule_x2 *a, const struct fill_rule_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int fill_rule_x2_compare(const struct fill_rule_x2 *a, const struct fill_rule_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct fill_rule_option fill_rule_option_clone(struct fill_rule_option x) {
    return x;
}
bool fill_rule_option_equal(struct fill_rule_option a, struct fill_rule_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int fill_rule_option_compare(struct fill_rule_option a, struct fill_rule_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scroll_behavior_x2 scroll_behavior_x2_clone(const struct scroll_behavior_x2 *x) {
    return *x;
}
bool scroll_behavior_x2_equal(const struct scroll_behavior_x2 *a, const struct scroll_behavior_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scroll_behavior_x2_compare(const struct scroll_behavior_x2 *a, const struct scroll_behavior_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scroll_behavior_option scroll_behavior_option_clone(struct scroll_behavior_option x) {
    return x;
}
bool scroll_behavior_option_equal(struct scroll_behavior_option a, struct scroll_behavior_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scroll_behavior_option_compare(struct scroll_behavior_option a, struct scroll_behavior_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grid_auto_flow_x5 grid_auto_flow_x5_clone(const struct grid_auto_flow_x5 *x) {
    return *x;
}
bool grid_auto_flow_x5_equal(const struct grid_auto_flow_x5 *a, const struct grid_auto_flow_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int grid_auto_flow_x5_compare(const struct grid_auto_flow_x5 *a, const struct grid_auto_flow_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct visibility_x3 visibility_x3_clone(const struct visibility_x3 *x) {
    return *x;
}
bool visibility_x3_equal(const struct visibility_x3 *a, const struct visibility_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int visibility_x3_compare(const struct visibility_x3 *a, const struct visibility_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct visibility_option visibility_option_clone(struct visibility_option x) {
    return x;
}
bool visibility_option_equal(struct visibility_option a, struct visibility_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int visibility_option_compare(struct visibility_option a, struct visibility_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct slice_extent_pair slice_extent_pair_clone(struct slice_extent_pair x) {
    return x;
}
bool slice_extent_pair_equal(struct slice_extent_pair a, struct slice_extent_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_extent_pair_compare(struct slice_extent_pair a, struct slice_extent_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_extent_pair_x4 slice_extent_pair_x4_clone(const struct slice_extent_pair_x4 *x) {
    return *x;
}
bool slice_extent_pair_x4_equal(const struct slice_extent_pair_x4 *a, const struct slice_extent_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_extent_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_extent_pair_x4_compare(const struct slice_extent_pair_x4 *a, const struct slice_extent_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_extent_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct gradient_length_option gradient_length_option_clone(struct gradient_length_option x) {
    return x;
}
bool gradient_length_option_equal(struct gradient_length_option a, struct gradient_length_option b) {
    return a.some == b.some && (!a.some || gradient_length_equal(a.value, b.value));
}
int gradient_length_option_compare(struct gradient_length_option a, struct gradient_length_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gradient_length_compare(a.value, b.value);
}
struct grid_auto_flow_option grid_auto_flow_option_clone(struct grid_auto_flow_option x) {
    return x;
}
bool grid_auto_flow_option_equal(struct grid_auto_flow_option a, struct grid_auto_flow_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int grid_auto_flow_option_compare(struct grid_auto_flow_option a, struct grid_auto_flow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct control_text_styles_option control_text_styles_option_clone(struct control_text_styles_option x) {
    return x;
}
bool control_text_styles_option_equal(struct control_text_styles_option a, struct control_text_styles_option b) {
    return a.some == b.some && (!a.some || control_text_styles_equal(&a.value, &b.value));
}
int control_text_styles_option_compare(struct control_text_styles_option a, struct control_text_styles_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return control_text_styles_compare(&a.value, &b.value);
}
struct button_fonts_option button_fonts_option_clone(struct button_fonts_option x) {
    return x;
}
bool button_fonts_option_equal(struct button_fonts_option a, struct button_fonts_option b) {
    return a.some == b.some && (!a.some || button_fonts_equal(&a.value, &b.value));
}
int button_fonts_option_compare(struct button_fonts_option a, struct button_fonts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return button_fonts_compare(&a.value, &b.value);
}
struct generated_style_id_x4 generated_style_id_x4_clone(const struct generated_style_id_x4 *x) {
    return *x;
}
bool generated_style_id_x4_equal(const struct generated_style_id_x4 *a, const struct generated_style_id_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_style_id_x4_compare(const struct generated_style_id_x4 *a, const struct generated_style_id_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scale_value_option scale_value_option_clone(struct scale_value_option x) {
    return x;
}
bool scale_value_option_equal(struct scale_value_option a, struct scale_value_option b) {
    return a.some == b.some && (!a.some || scale_value_equal(a.value, b.value));
}
int scale_value_option_compare(struct scale_value_option a, struct scale_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scale_value_compare(a.value, b.value);
}
struct slice_metrics_column_pair slice_metrics_column_pair_clone(struct slice_metrics_column_pair x) {
    return x;
}
bool slice_metrics_column_pair_equal(struct slice_metrics_column_pair a, struct slice_metrics_column_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_metrics_column_pair_compare(struct slice_metrics_column_pair a, struct slice_metrics_column_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_metrics_column_pair_x5 slice_metrics_column_pair_x5_clone(const struct slice_metrics_column_pair_x5 *x) {
    return *x;
}
bool slice_metrics_column_pair_x5_equal(const struct slice_metrics_column_pair_x5 *a, const struct slice_metrics_column_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_metrics_column_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_metrics_column_pair_x5_compare(const struct slice_metrics_column_pair_x5 *a, const struct slice_metrics_column_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_metrics_column_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_x4_x10 generated_style_id_x4_x10_clone(const struct generated_style_id_x4_x10 *x) {
    return *x;
}
bool generated_style_id_x4_x10_equal(const struct generated_style_id_x4_x10 *a, const struct generated_style_id_x4_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(generated_style_id_x4_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int generated_style_id_x4_x10_compare(const struct generated_style_id_x4_x10 *a, const struct generated_style_id_x4_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = generated_style_id_x4_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_x7 generated_style_id_x7_clone(const struct generated_style_id_x7 *x) {
    return *x;
}
bool generated_style_id_x7_equal(const struct generated_style_id_x7 *a, const struct generated_style_id_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_style_id_x7_compare(const struct generated_style_id_x7 *a, const struct generated_style_id_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_u64_pair_set generated_style_id_u64_pair_set_clone(struct generated_style_id_u64_pair_set x) {
    struct generated_style_id_u64_pair_set copy = COPY(x);
    return copy;
}
bool generated_style_id_u64_pair_set_equal(struct generated_style_id_u64_pair_set a, struct generated_style_id_u64_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int generated_style_id_u64_pair_set_compare(struct generated_style_id_u64_pair_set a, struct generated_style_id_u64_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_u64_pair generated_style_id_u64_pair_clone(struct generated_style_id_u64_pair x) {
    return x;
}
bool generated_style_id_u64_pair_equal(struct generated_style_id_u64_pair a, struct generated_style_id_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int generated_style_id_u64_pair_compare(struct generated_style_id_u64_pair a, struct generated_style_id_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct generated_style_id_slice_set_map generated_style_id_slice_set_map_clone(struct generated_style_id_slice_set_map x) {
    struct generated_style_id_slice_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_set_clone(item->value);
    }
    return copy;
}
bool generated_style_id_slice_set_map_equal(struct generated_style_id_slice_set_map a, struct generated_style_id_slice_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int generated_style_id_slice_set_map_compare(struct generated_style_id_slice_set_map a, struct generated_style_id_slice_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_list generated_style_id_list_clone(struct generated_style_id_list x) {
    struct generated_style_id_list copy = COPY(x);
    return copy;
}
bool generated_style_id_list_equal(struct generated_style_id_list a, struct generated_style_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_style_id_list_compare(struct generated_style_id_list a, struct generated_style_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_expr_pair_list generated_style_id_expr_pair_list_clone(struct generated_style_id_expr_pair_list x) {
    struct generated_style_id_expr_pair_list copy = COPY(x);
    EACH (item, copy) *item = generated_style_id_expr_pair_clone(item);
    return copy;
}
bool generated_style_id_expr_pair_list_equal(struct generated_style_id_expr_pair_list a, struct generated_style_id_expr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_expr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int generated_style_id_expr_pair_list_compare(struct generated_style_id_expr_pair_list a, struct generated_style_id_expr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_expr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_expr_pair generated_style_id_expr_pair_clone(const struct generated_style_id_expr_pair *x) {
    struct generated_style_id_expr_pair copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool generated_style_id_expr_pair_equal(const struct generated_style_id_expr_pair *a, const struct generated_style_id_expr_pair *b) {
    return a->first == b->first && expr_equal(&a->second, &b->second);
}
int generated_style_id_expr_pair_compare(const struct generated_style_id_expr_pair *a, const struct generated_style_id_expr_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_clone(struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map x) {
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_generated_style_id_list_bool_triple_clone(&item->value);
    }
    return copy;
}
bool syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_equal(struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map a, struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_pair_equal(&a.at[i].key, &b.at[i].key) && slice_generated_style_id_list_bool_triple_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_compare(struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map a, struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = slice_generated_style_id_list_bool_triple_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_generated_style_id_list_bool_triple slice_generated_style_id_list_bool_triple_clone(const struct slice_generated_style_id_list_bool_triple *x) {
    struct slice_generated_style_id_list_bool_triple copy = *x;
    copy.second = generated_style_id_list_clone(copy.second);
    return copy;
}
bool slice_generated_style_id_list_bool_triple_equal(const struct slice_generated_style_id_list_bool_triple *a, const struct slice_generated_style_id_list_bool_triple *b) {
    return slice_equal(a->first, b->first) && generated_style_id_list_equal(a->second, b->second) && a->third == b->third;
}
int slice_generated_style_id_list_bool_triple_compare(const struct slice_generated_style_id_list_bool_triple *a, const struct slice_generated_style_id_list_bool_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = generated_style_id_list_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct generated_style_id_x16 generated_style_id_x16_clone(const struct generated_style_id_x16 *x) {
    return *x;
}
bool generated_style_id_x16_equal(const struct generated_style_id_x16 *a, const struct generated_style_id_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_style_id_x16_compare(const struct generated_style_id_x16 *a, const struct generated_style_id_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_slice_pair_list generated_style_id_slice_pair_list_clone(struct generated_style_id_slice_pair_list x) {
    struct generated_style_id_slice_pair_list copy = COPY(x);
    return copy;
}
bool generated_style_id_slice_pair_list_equal(struct generated_style_id_slice_pair_list a, struct generated_style_id_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int generated_style_id_slice_pair_list_compare(struct generated_style_id_slice_pair_list a, struct generated_style_id_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_slice_pair generated_style_id_slice_pair_clone(struct generated_style_id_slice_pair x) {
    return x;
}
bool generated_style_id_slice_pair_equal(struct generated_style_id_slice_pair a, struct generated_style_id_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int generated_style_id_slice_pair_compare(struct generated_style_id_slice_pair a, struct generated_style_id_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct generated_prop_id_slice_pair_list generated_prop_id_slice_pair_list_clone(struct generated_prop_id_slice_pair_list x) {
    struct generated_prop_id_slice_pair_list copy = COPY(x);
    return copy;
}
bool generated_prop_id_slice_pair_list_equal(struct generated_prop_id_slice_pair_list a, struct generated_prop_id_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_prop_id_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int generated_prop_id_slice_pair_list_compare(struct generated_prop_id_slice_pair_list a, struct generated_prop_id_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_prop_id_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_prop_id_slice_pair generated_prop_id_slice_pair_clone(struct generated_prop_id_slice_pair x) {
    return x;
}
bool generated_prop_id_slice_pair_equal(struct generated_prop_id_slice_pair a, struct generated_prop_id_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int generated_prop_id_slice_pair_compare(struct generated_prop_id_slice_pair a, struct generated_prop_id_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_generated_prop_id_pair slice_generated_prop_id_pair_clone(struct slice_generated_prop_id_pair x) {
    return x;
}
bool slice_generated_prop_id_pair_equal(struct slice_generated_prop_id_pair a, struct slice_generated_prop_id_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_generated_prop_id_pair_compare(struct slice_generated_prop_id_pair a, struct slice_generated_prop_id_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_generated_prop_id_pair_x4 slice_generated_prop_id_pair_x4_clone(const struct slice_generated_prop_id_pair_x4 *x) {
    return *x;
}
bool slice_generated_prop_id_pair_x4_equal(const struct slice_generated_prop_id_pair_x4 *a, const struct slice_generated_prop_id_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_generated_prop_id_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_generated_prop_id_pair_x4_compare(const struct slice_generated_prop_id_pair_x4 *a, const struct slice_generated_prop_id_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_generated_prop_id_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_x2 generated_style_id_x2_clone(const struct generated_style_id_x2 *x) {
    return *x;
}
bool generated_style_id_x2_equal(const struct generated_style_id_x2 *a, const struct generated_style_id_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_style_id_x2_compare(const struct generated_style_id_x2 *a, const struct generated_style_id_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_x2_x7 generated_style_id_x2_x7_clone(const struct generated_style_id_x2_x7 *x) {
    return *x;
}
bool generated_style_id_x2_x7_equal(const struct generated_style_id_x2_x7 *a, const struct generated_style_id_x2_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(generated_style_id_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int generated_style_id_x2_x7_compare(const struct generated_style_id_x2_x7 *a, const struct generated_style_id_x2_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = generated_style_id_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_generated_style_id_list_pair slice_generated_style_id_list_pair_clone(const struct slice_generated_style_id_list_pair *x) {
    struct slice_generated_style_id_list_pair copy = *x;
    copy.second = generated_style_id_list_clone(copy.second);
    return copy;
}
bool slice_generated_style_id_list_pair_equal(const struct slice_generated_style_id_list_pair *a, const struct slice_generated_style_id_list_pair *b) {
    return slice_equal(a->first, b->first) && generated_style_id_list_equal(a->second, b->second);
}
int slice_generated_style_id_list_pair_compare(const struct slice_generated_style_id_list_pair *a, const struct slice_generated_style_id_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : generated_style_id_list_compare(a->second, b->second);
}
struct slice_generated_style_id_list_pair_x5 slice_generated_style_id_list_pair_x5_clone(const struct slice_generated_style_id_list_pair_x5 *x) {
    struct slice_generated_style_id_list_pair_x5 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slice_generated_style_id_list_pair_clone(&copy.at[i]);
    return copy;
}
bool slice_generated_style_id_list_pair_x5_equal(const struct slice_generated_style_id_list_pair_x5 *a, const struct slice_generated_style_id_list_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_generated_style_id_list_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_generated_style_id_list_pair_x5_compare(const struct slice_generated_style_id_list_pair_x5 *a, const struct slice_generated_style_id_list_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_generated_style_id_list_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_list_option generated_style_id_list_option_clone(struct generated_style_id_list_option x) {
    struct generated_style_id_list_option copy = x;
    if (copy.some) copy.value = generated_style_id_list_clone(copy.value);
    return copy;
}
bool generated_style_id_list_option_equal(struct generated_style_id_list_option a, struct generated_style_id_list_option b) {
    return a.some == b.some && (!a.some || generated_style_id_list_equal(a.value, b.value));
}
int generated_style_id_list_option_compare(struct generated_style_id_list_option a, struct generated_style_id_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return generated_style_id_list_compare(a.value, b.value);
}
struct slice_generated_prop_id_pair_x8 slice_generated_prop_id_pair_x8_clone(const struct slice_generated_prop_id_pair_x8 *x) {
    return *x;
}
bool slice_generated_prop_id_pair_x8_equal(const struct slice_generated_prop_id_pair_x8 *a, const struct slice_generated_prop_id_pair_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_generated_prop_id_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_generated_prop_id_pair_x8_compare(const struct slice_generated_prop_id_pair_x8 *a, const struct slice_generated_prop_id_pair_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_generated_prop_id_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_style_id_bindings_row_pair_list generated_style_id_bindings_row_pair_list_clone(struct generated_style_id_bindings_row_pair_list x) {
    struct generated_style_id_bindings_row_pair_list copy = COPY(x);
    return copy;
}
bool generated_style_id_bindings_row_pair_list_equal(struct generated_style_id_bindings_row_pair_list a, struct generated_style_id_bindings_row_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_bindings_row_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int generated_style_id_bindings_row_pair_list_compare(struct generated_style_id_bindings_row_pair_list a, struct generated_style_id_bindings_row_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_bindings_row_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_style_id_bindings_row_pair generated_style_id_bindings_row_pair_clone(struct generated_style_id_bindings_row_pair x) {
    return x;
}
bool generated_style_id_bindings_row_pair_equal(struct generated_style_id_bindings_row_pair a, struct generated_style_id_bindings_row_pair b) {
    return a.first == b.first && bindings_row_equal(a.second, b.second);
}
int generated_style_id_bindings_row_pair_compare(struct generated_style_id_bindings_row_pair a, struct generated_style_id_bindings_row_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : bindings_row_compare(a.second, b.second);
}
struct generated_prop_id_x6 generated_prop_id_x6_clone(const struct generated_prop_id_x6 *x) {
    return *x;
}
bool generated_prop_id_x6_equal(const struct generated_prop_id_x6 *a, const struct generated_prop_id_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int generated_prop_id_x6_compare(const struct generated_prop_id_x6 *a, const struct generated_prop_id_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct spacing_edge_x2 spacing_edge_x2_clone(const struct spacing_edge_x2 *x) {
    return *x;
}
bool spacing_edge_x2_equal(const struct spacing_edge_x2 *a, const struct spacing_edge_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(spacing_edge_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int spacing_edge_x2_compare(const struct spacing_edge_x2 *a, const struct spacing_edge_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = spacing_edge_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct metrics_column_x6 metrics_column_x6_clone(const struct metrics_column_x6 *x) {
    return *x;
}
bool metrics_column_x6_equal(const struct metrics_column_x6 *a, const struct metrics_column_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int metrics_column_x6_compare(const struct metrics_column_x6 *a, const struct metrics_column_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_prop_id_u32_u32_triple generated_prop_id_u32_u32_triple_clone(struct generated_prop_id_u32_u32_triple x) {
    return x;
}
bool generated_prop_id_u32_u32_triple_equal(struct generated_prop_id_u32_u32_triple a, struct generated_prop_id_u32_u32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int generated_prop_id_u32_u32_triple_compare(struct generated_prop_id_u32_u32_triple a, struct generated_prop_id_u32_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct generated_prop_id_u32_u32_triple_x2 generated_prop_id_u32_u32_triple_x2_clone(const struct generated_prop_id_u32_u32_triple_x2 *x) {
    return *x;
}
bool generated_prop_id_u32_u32_triple_x2_equal(const struct generated_prop_id_u32_u32_triple_x2 *a, const struct generated_prop_id_u32_u32_triple_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(generated_prop_id_u32_u32_triple_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int generated_prop_id_u32_u32_triple_x2_compare(const struct generated_prop_id_u32_u32_triple_x2 *a, const struct generated_prop_id_u32_u32_triple_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = generated_prop_id_u32_u32_triple_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct generated_prop_id_list generated_prop_id_list_clone(struct generated_prop_id_list x) {
    struct generated_prop_id_list copy = COPY(x);
    return copy;
}
bool generated_prop_id_list_equal(struct generated_prop_id_list a, struct generated_prop_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_prop_id_list_compare(struct generated_prop_id_list a, struct generated_prop_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct color_scheme_list color_scheme_list_clone(struct color_scheme_list x) {
    struct color_scheme_list copy = COPY(x);
    return copy;
}
bool color_scheme_list_equal(struct color_scheme_list a, struct color_scheme_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int color_scheme_list_compare(struct color_scheme_list a, struct color_scheme_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_box_list transform_box_list_clone(struct transform_box_list x) {
    struct transform_box_list copy = COPY(x);
    return copy;
}
bool transform_box_list_equal(struct transform_box_list a, struct transform_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int transform_box_list_compare(struct transform_box_list a, struct transform_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_snap_stop_list scroll_snap_stop_list_clone(struct scroll_snap_stop_list x) {
    struct scroll_snap_stop_list copy = COPY(x);
    return copy;
}
bool scroll_snap_stop_list_equal(struct scroll_snap_stop_list a, struct scroll_snap_stop_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scroll_snap_stop_list_compare(struct scroll_snap_stop_list a, struct scroll_snap_stop_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct overflow_wrap_list overflow_wrap_list_clone(struct overflow_wrap_list x) {
    struct overflow_wrap_list copy = COPY(x);
    return copy;
}
bool overflow_wrap_list_equal(struct overflow_wrap_list a, struct overflow_wrap_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int overflow_wrap_list_compare(struct overflow_wrap_list a, struct overflow_wrap_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mix_blend_mode_list mix_blend_mode_list_clone(struct mix_blend_mode_list x) {
    struct mix_blend_mode_list copy = COPY(x);
    return copy;
}
bool mix_blend_mode_list_equal(struct mix_blend_mode_list a, struct mix_blend_mode_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int mix_blend_mode_list_compare(struct mix_blend_mode_list a, struct mix_blend_mode_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct break_between_list break_between_list_clone(struct break_between_list x) {
    struct break_between_list copy = COPY(x);
    return copy;
}
bool break_between_list_equal(struct break_between_list a, struct break_between_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int break_between_list_compare(struct break_between_list a, struct break_between_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_wrap_style_list text_wrap_style_list_clone(struct text_wrap_style_list x) {
    struct text_wrap_style_list copy = COPY(x);
    return copy;
}
bool text_wrap_style_list_equal(struct text_wrap_style_list a, struct text_wrap_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_wrap_style_list_compare(struct text_wrap_style_list a, struct text_wrap_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct position_type_list position_type_list_clone(struct position_type_list x) {
    struct position_type_list copy = COPY(x);
    return copy;
}
bool position_type_list_equal(struct position_type_list a, struct position_type_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int position_type_list_compare(struct position_type_list a, struct position_type_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct control_size_list control_size_list_clone(struct control_size_list x) {
    struct control_size_list copy = COPY(x);
    return copy;
}
bool control_size_list_equal(struct control_size_list a, struct control_size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int control_size_list_compare(struct control_size_list a, struct control_size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct overscroll_behavior_list overscroll_behavior_list_clone(struct overscroll_behavior_list x) {
    struct overscroll_behavior_list copy = COPY(x);
    return copy;
}
bool overscroll_behavior_list_equal(struct overscroll_behavior_list a, struct overscroll_behavior_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int overscroll_behavior_list_compare(struct overscroll_behavior_list a, struct overscroll_behavior_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct break_inside_list break_inside_list_clone(struct break_inside_list x) {
    struct break_inside_list copy = COPY(x);
    return copy;
}
bool break_inside_list_equal(struct break_inside_list a, struct break_inside_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int break_inside_list_compare(struct break_inside_list a, struct break_inside_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct align_self_list align_self_list_clone(struct align_self_list x) {
    struct align_self_list copy = COPY(x);
    return copy;
}
bool align_self_list_equal(struct align_self_list a, struct align_self_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int align_self_list_compare(struct align_self_list a, struct align_self_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_anchor_list text_anchor_list_clone(struct text_anchor_list x) {
    struct text_anchor_list copy = COPY(x);
    return copy;
}
bool text_anchor_list_equal(struct text_anchor_list a, struct text_anchor_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_anchor_list_compare(struct text_anchor_list a, struct text_anchor_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_optical_sizing_list font_optical_sizing_list_clone(struct font_optical_sizing_list x) {
    struct font_optical_sizing_list copy = COPY(x);
    return copy;
}
bool font_optical_sizing_list_equal(struct font_optical_sizing_list a, struct font_optical_sizing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int font_optical_sizing_list_compare(struct font_optical_sizing_list a, struct font_optical_sizing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_decoration_line_list text_decoration_line_list_clone(struct text_decoration_line_list x) {
    struct text_decoration_line_list copy = COPY(x);
    return copy;
}
bool text_decoration_line_list_equal(struct text_decoration_line_list a, struct text_decoration_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_decoration_line_list_compare(struct text_decoration_line_list a, struct text_decoration_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_direction_list generated_direction_list_clone(struct generated_direction_list x) {
    struct generated_direction_list copy = COPY(x);
    return copy;
}
bool generated_direction_list_equal(struct generated_direction_list a, struct generated_direction_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_direction_list_compare(struct generated_direction_list a, struct generated_direction_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_variant_numeric_list font_variant_numeric_list_clone(struct font_variant_numeric_list x) {
    struct font_variant_numeric_list copy = COPY(x);
    return copy;
}
bool font_variant_numeric_list_equal(struct font_variant_numeric_list a, struct font_variant_numeric_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int font_variant_numeric_list_compare(struct font_variant_numeric_list a, struct font_variant_numeric_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_sizing_list field_sizing_list_clone(struct field_sizing_list x) {
    struct field_sizing_list copy = COPY(x);
    return copy;
}
bool field_sizing_list_equal(struct field_sizing_list a, struct field_sizing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int field_sizing_list_compare(struct field_sizing_list a, struct field_sizing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct safe_area_edges_list safe_area_edges_list_clone(struct safe_area_edges_list x) {
    struct safe_area_edges_list copy = COPY(x);
    return copy;
}
bool safe_area_edges_list_equal(struct safe_area_edges_list a, struct safe_area_edges_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int safe_area_edges_list_compare(struct safe_area_edges_list a, struct safe_area_edges_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_touch_action_list generated_touch_action_list_clone(struct generated_touch_action_list x) {
    struct generated_touch_action_list copy = COPY(x);
    return copy;
}
bool generated_touch_action_list_equal(struct generated_touch_action_list a, struct generated_touch_action_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_touch_action_list_compare(struct generated_touch_action_list a, struct generated_touch_action_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_overflow_list generated_overflow_list_clone(struct generated_overflow_list x) {
    struct generated_overflow_list copy = COPY(x);
    return copy;
}
bool generated_overflow_list_equal(struct generated_overflow_list a, struct generated_overflow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_overflow_list_compare(struct generated_overflow_list a, struct generated_overflow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_node_type_list generated_node_type_list_clone(struct generated_node_type_list x) {
    struct generated_node_type_list copy = COPY(x);
    return copy;
}
bool generated_node_type_list_equal(struct generated_node_type_list a, struct generated_node_type_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_node_type_list_compare(struct generated_node_type_list a, struct generated_node_type_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct display_list display_list_clone(struct display_list x) {
    struct display_list copy = COPY(x);
    return copy;
}
bool display_list_equal(struct display_list a, struct display_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int display_list_compare(struct display_list a, struct display_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct symbol_rendering_list symbol_rendering_list_clone(struct symbol_rendering_list x) {
    struct symbol_rendering_list copy = COPY(x);
    return copy;
}
bool symbol_rendering_list_equal(struct symbol_rendering_list a, struct symbol_rendering_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int symbol_rendering_list_compare(struct symbol_rendering_list a, struct symbol_rendering_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_transform_list text_transform_list_clone(struct text_transform_list x) {
    struct text_transform_list copy = COPY(x);
    return copy;
}
bool text_transform_list_equal(struct text_transform_list a, struct text_transform_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_transform_list_compare(struct text_transform_list a, struct text_transform_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct position_area_list position_area_list_clone(struct position_area_list x) {
    struct position_area_list copy = COPY(x);
    return copy;
}
bool position_area_list_equal(struct position_area_list a, struct position_area_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int position_area_list_compare(struct position_area_list a, struct position_area_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct isolation_list isolation_list_clone(struct isolation_list x) {
    struct isolation_list copy = COPY(x);
    return copy;
}
bool isolation_list_equal(struct isolation_list a, struct isolation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int isolation_list_compare(struct isolation_list a, struct isolation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct flex_direction_list flex_direction_list_clone(struct flex_direction_list x) {
    struct flex_direction_list copy = COPY(x);
    return copy;
}
bool flex_direction_list_equal(struct flex_direction_list a, struct flex_direction_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int flex_direction_list_compare(struct flex_direction_list a, struct flex_direction_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_edge_effect_list scroll_edge_effect_list_clone(struct scroll_edge_effect_list x) {
    struct scroll_edge_effect_list copy = COPY(x);
    return copy;
}
bool scroll_edge_effect_list_equal(struct scroll_edge_effect_list a, struct scroll_edge_effect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scroll_edge_effect_list_compare(struct scroll_edge_effect_list a, struct scroll_edge_effect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct background_attachment_list background_attachment_list_clone(struct background_attachment_list x) {
    struct background_attachment_list copy = COPY(x);
    return copy;
}
bool background_attachment_list_equal(struct background_attachment_list a, struct background_attachment_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int background_attachment_list_compare(struct background_attachment_list a, struct background_attachment_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_align_list text_align_list_clone(struct text_align_list x) {
    struct text_align_list copy = COPY(x);
    return copy;
}
bool text_align_list_equal(struct text_align_list a, struct text_align_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_align_list_compare(struct text_align_list a, struct text_align_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dominant_baseline_list dominant_baseline_list_clone(struct dominant_baseline_list x) {
    struct dominant_baseline_list copy = COPY(x);
    return copy;
}
bool dominant_baseline_list_equal(struct dominant_baseline_list a, struct dominant_baseline_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int dominant_baseline_list_compare(struct dominant_baseline_list a, struct dominant_baseline_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct flex_wrap_list flex_wrap_list_clone(struct flex_wrap_list x) {
    struct flex_wrap_list copy = COPY(x);
    return copy;
}
bool flex_wrap_list_equal(struct flex_wrap_list a, struct flex_wrap_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int flex_wrap_list_compare(struct flex_wrap_list a, struct flex_wrap_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_variant_ligatures_list font_variant_ligatures_list_clone(struct font_variant_ligatures_list x) {
    struct font_variant_ligatures_list copy = COPY(x);
    return copy;
}
bool font_variant_ligatures_list_equal(struct font_variant_ligatures_list a, struct font_variant_ligatures_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int font_variant_ligatures_list_compare(struct font_variant_ligatures_list a, struct font_variant_ligatures_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_snap_type_list scroll_snap_type_list_clone(struct scroll_snap_type_list x) {
    struct scroll_snap_type_list copy = COPY(x);
    return copy;
}
bool scroll_snap_type_list_equal(struct scroll_snap_type_list a, struct scroll_snap_type_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scroll_snap_type_list_compare(struct scroll_snap_type_list a, struct scroll_snap_type_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct justify_content_list justify_content_list_clone(struct justify_content_list x) {
    struct justify_content_list copy = COPY(x);
    return copy;
}
bool justify_content_list_equal(struct justify_content_list a, struct justify_content_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int justify_content_list_compare(struct justify_content_list a, struct justify_content_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cursor_list cursor_list_clone(struct cursor_list x) {
    struct cursor_list copy = COPY(x);
    return copy;
}
bool cursor_list_equal(struct cursor_list a, struct cursor_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int cursor_list_compare(struct cursor_list a, struct cursor_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timeline_axis_list timeline_axis_list_clone(struct timeline_axis_list x) {
    struct timeline_axis_list copy = COPY(x);
    return copy;
}
bool timeline_axis_list_equal(struct timeline_axis_list a, struct timeline_axis_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int timeline_axis_list_compare(struct timeline_axis_list a, struct timeline_axis_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dynamic_range_limit_list dynamic_range_limit_list_clone(struct dynamic_range_limit_list x) {
    struct dynamic_range_limit_list copy = COPY(x);
    return copy;
}
bool dynamic_range_limit_list_equal(struct dynamic_range_limit_list a, struct dynamic_range_limit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int dynamic_range_limit_list_compare(struct dynamic_range_limit_list a, struct dynamic_range_limit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct vector_effect_list vector_effect_list_clone(struct vector_effect_list x) {
    struct vector_effect_list copy = COPY(x);
    return copy;
}
bool vector_effect_list_equal(struct vector_effect_list a, struct vector_effect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int vector_effect_list_compare(struct vector_effect_list a, struct vector_effect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mask_type_list mask_type_list_clone(struct mask_type_list x) {
    struct mask_type_list copy = COPY(x);
    return copy;
}
bool mask_type_list_equal(struct mask_type_list a, struct mask_type_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int mask_type_list_compare(struct mask_type_list a, struct mask_type_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct outline_style_list outline_style_list_clone(struct outline_style_list x) {
    struct outline_style_list copy = COPY(x);
    return copy;
}
bool outline_style_list_equal(struct outline_style_list a, struct outline_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int outline_style_list_compare(struct outline_style_list a, struct outline_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct press_haptic_list press_haptic_list_clone(struct press_haptic_list x) {
    struct press_haptic_list copy = COPY(x);
    return copy;
}
bool press_haptic_list_equal(struct press_haptic_list a, struct press_haptic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int press_haptic_list_compare(struct press_haptic_list a, struct press_haptic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tint_adjustment_list tint_adjustment_list_clone(struct tint_adjustment_list x) {
    struct tint_adjustment_list copy = COPY(x);
    return copy;
}
bool tint_adjustment_list_equal(struct tint_adjustment_list a, struct tint_adjustment_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int tint_adjustment_list_compare(struct tint_adjustment_list a, struct tint_adjustment_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct writing_mode_list writing_mode_list_clone(struct writing_mode_list x) {
    struct writing_mode_list copy = COPY(x);
    return copy;
}
bool writing_mode_list_equal(struct writing_mode_list a, struct writing_mode_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int writing_mode_list_compare(struct writing_mode_list a, struct writing_mode_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_box_edge_list text_box_edge_list_clone(struct text_box_edge_list x) {
    struct text_box_edge_list copy = COPY(x);
    return copy;
}
bool text_box_edge_list_equal(struct text_box_edge_list a, struct text_box_edge_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_box_edge_list_compare(struct text_box_edge_list a, struct text_box_edge_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_style_list font_style_list_clone(struct font_style_list x) {
    struct font_style_list copy = COPY(x);
    return copy;
}
bool font_style_list_equal(struct font_style_list a, struct font_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int font_style_list_compare(struct font_style_list a, struct font_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct interpolate_size_list interpolate_size_list_clone(struct interpolate_size_list x) {
    struct interpolate_size_list copy = COPY(x);
    return copy;
}
bool interpolate_size_list_equal(struct interpolate_size_list a, struct interpolate_size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int interpolate_size_list_compare(struct interpolate_size_list a, struct interpolate_size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct smart_invert_list smart_invert_list_clone(struct smart_invert_list x) {
    struct smart_invert_list copy = COPY(x);
    return copy;
}
bool smart_invert_list_equal(struct smart_invert_list a, struct smart_invert_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int smart_invert_list_compare(struct smart_invert_list a, struct smart_invert_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resize_list resize_list_clone(struct resize_list x) {
    struct resize_list copy = COPY(x);
    return copy;
}
bool resize_list_equal(struct resize_list a, struct resize_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int resize_list_compare(struct resize_list a, struct resize_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct box_sizing_list box_sizing_list_clone(struct box_sizing_list x) {
    struct box_sizing_list copy = COPY(x);
    return copy;
}
bool box_sizing_list_equal(struct box_sizing_list a, struct box_sizing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int box_sizing_list_compare(struct box_sizing_list a, struct box_sizing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct backface_visibility_list backface_visibility_list_clone(struct backface_visibility_list x) {
    struct backface_visibility_list copy = COPY(x);
    return copy;
}
bool backface_visibility_list_equal(struct backface_visibility_list a, struct backface_visibility_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int backface_visibility_list_compare(struct backface_visibility_list a, struct backface_visibility_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct align_items_list align_items_list_clone(struct align_items_list x) {
    struct align_items_list copy = COPY(x);
    return copy;
}
bool align_items_list_equal(struct align_items_list a, struct align_items_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int align_items_list_compare(struct align_items_list a, struct align_items_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct control_corner_style_list control_corner_style_list_clone(struct control_corner_style_list x) {
    struct control_corner_style_list copy = COPY(x);
    return copy;
}
bool control_corner_style_list_equal(struct control_corner_style_list a, struct control_corner_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int control_corner_style_list_compare(struct control_corner_style_list a, struct control_corner_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stroke_linecap_list stroke_linecap_list_clone(struct stroke_linecap_list x) {
    struct stroke_linecap_list copy = COPY(x);
    return copy;
}
bool stroke_linecap_list_equal(struct stroke_linecap_list a, struct stroke_linecap_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int stroke_linecap_list_compare(struct stroke_linecap_list a, struct stroke_linecap_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct column_fill_list column_fill_list_clone(struct column_fill_list x) {
    struct column_fill_list copy = COPY(x);
    return copy;
}
bool column_fill_list_equal(struct column_fill_list a, struct column_fill_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int column_fill_list_compare(struct column_fill_list a, struct column_fill_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct hover_effect_list hover_effect_list_clone(struct hover_effect_list x) {
    struct hover_effect_list copy = COPY(x);
    return copy;
}
bool hover_effect_list_equal(struct hover_effect_list a, struct hover_effect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int hover_effect_list_compare(struct hover_effect_list a, struct hover_effect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_box_trim_list text_box_trim_list_clone(struct text_box_trim_list x) {
    struct text_box_trim_list copy = COPY(x);
    return copy;
}
bool text_box_trim_list_equal(struct text_box_trim_list a, struct text_box_trim_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_box_trim_list_compare(struct text_box_trim_list a, struct text_box_trim_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct white_space_list white_space_list_clone(struct white_space_list x) {
    struct white_space_list copy = COPY(x);
    return copy;
}
bool white_space_list_equal(struct white_space_list a, struct white_space_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int white_space_list_compare(struct white_space_list a, struct white_space_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_safe_area_list generated_safe_area_list_clone(struct generated_safe_area_list x) {
    struct generated_safe_area_list copy = COPY(x);
    return copy;
}
bool generated_safe_area_list_equal(struct generated_safe_area_list a, struct generated_safe_area_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int generated_safe_area_list_compare(struct generated_safe_area_list a, struct generated_safe_area_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stroke_linejoin_list stroke_linejoin_list_clone(struct stroke_linejoin_list x) {
    struct stroke_linejoin_list copy = COPY(x);
    return copy;
}
bool stroke_linejoin_list_equal(struct stroke_linejoin_list a, struct stroke_linejoin_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int stroke_linejoin_list_compare(struct stroke_linejoin_list a, struct stroke_linejoin_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct user_select_list user_select_list_clone(struct user_select_list x) {
    struct user_select_list copy = COPY(x);
    return copy;
}
bool user_select_list_equal(struct user_select_list a, struct user_select_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int user_select_list_compare(struct user_select_list a, struct user_select_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct justify_items_list justify_items_list_clone(struct justify_items_list x) {
    struct justify_items_list copy = COPY(x);
    return copy;
}
bool justify_items_list_equal(struct justify_items_list a, struct justify_items_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int justify_items_list_compare(struct justify_items_list a, struct justify_items_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct column_rule_style_list column_rule_style_list_clone(struct column_rule_style_list x) {
    struct column_rule_style_list copy = COPY(x);
    return copy;
}
bool column_rule_style_list_equal(struct column_rule_style_list a, struct column_rule_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int column_rule_style_list_compare(struct column_rule_style_list a, struct column_rule_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct hyphens_list hyphens_list_clone(struct hyphens_list x) {
    struct hyphens_list copy = COPY(x);
    return copy;
}
bool hyphens_list_equal(struct hyphens_list a, struct hyphens_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int hyphens_list_compare(struct hyphens_list a, struct hyphens_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct object_fit_list object_fit_list_clone(struct object_fit_list x) {
    struct object_fit_list copy = COPY(x);
    return copy;
}
bool object_fit_list_equal(struct object_fit_list a, struct object_fit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int object_fit_list_compare(struct object_fit_list a, struct object_fit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct background_clip_list background_clip_list_clone(struct background_clip_list x) {
    struct background_clip_list copy = COPY(x);
    return copy;
}
bool background_clip_list_equal(struct background_clip_list a, struct background_clip_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int background_clip_list_compare(struct background_clip_list a, struct background_clip_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct op_code_list op_code_list_clone(struct op_code_list x) {
    struct op_code_list copy = COPY(x);
    return copy;
}
bool op_code_list_equal(struct op_code_list a, struct op_code_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int op_code_list_compare(struct op_code_list a, struct op_code_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct clip_rule_list clip_rule_list_clone(struct clip_rule_list x) {
    struct clip_rule_list copy = COPY(x);
    return copy;
}
bool clip_rule_list_equal(struct clip_rule_list a, struct clip_rule_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int clip_rule_list_compare(struct clip_rule_list a, struct clip_rule_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct content_transition_list content_transition_list_clone(struct content_transition_list x) {
    struct content_transition_list copy = COPY(x);
    return copy;
}
bool content_transition_list_equal(struct content_transition_list a, struct content_transition_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int content_transition_list_compare(struct content_transition_list a, struct content_transition_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct wrap_flow_list wrap_flow_list_clone(struct wrap_flow_list x) {
    struct wrap_flow_list copy = COPY(x);
    return copy;
}
bool wrap_flow_list_equal(struct wrap_flow_list a, struct wrap_flow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int wrap_flow_list_compare(struct wrap_flow_list a, struct wrap_flow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct align_content_list align_content_list_clone(struct align_content_list x) {
    struct align_content_list copy = COPY(x);
    return copy;
}
bool align_content_list_equal(struct align_content_list a, struct align_content_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int align_content_list_compare(struct align_content_list a, struct align_content_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct animation_trigger_list animation_trigger_list_clone(struct animation_trigger_list x) {
    struct animation_trigger_list copy = COPY(x);
    return copy;
}
bool animation_trigger_list_equal(struct animation_trigger_list a, struct animation_trigger_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int animation_trigger_list_compare(struct animation_trigger_list a, struct animation_trigger_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_smoothing_list font_smoothing_list_clone(struct font_smoothing_list x) {
    struct font_smoothing_list copy = COPY(x);
    return copy;
}
bool font_smoothing_list_equal(struct font_smoothing_list a, struct font_smoothing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int font_smoothing_list_compare(struct font_smoothing_list a, struct font_smoothing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct image_rendering_list image_rendering_list_clone(struct image_rendering_list x) {
    struct image_rendering_list copy = COPY(x);
    return copy;
}
bool image_rendering_list_equal(struct image_rendering_list a, struct image_rendering_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int image_rendering_list_compare(struct image_rendering_list a, struct image_rendering_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct symbol_effect_list symbol_effect_list_clone(struct symbol_effect_list x) {
    struct symbol_effect_list copy = COPY(x);
    return copy;
}
bool symbol_effect_list_equal(struct symbol_effect_list a, struct symbol_effect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int symbol_effect_list_compare(struct symbol_effect_list a, struct symbol_effect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scrollbar_width_list scrollbar_width_list_clone(struct scrollbar_width_list x) {
    struct scrollbar_width_list copy = COPY(x);
    return copy;
}
bool scrollbar_width_list_equal(struct scrollbar_width_list a, struct scrollbar_width_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scrollbar_width_list_compare(struct scrollbar_width_list a, struct scrollbar_width_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct vertical_align_list vertical_align_list_clone(struct vertical_align_list x) {
    struct vertical_align_list copy = COPY(x);
    return copy;
}
bool vertical_align_list_equal(struct vertical_align_list a, struct vertical_align_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int vertical_align_list_compare(struct vertical_align_list a, struct vertical_align_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct border_style_list border_style_list_clone(struct border_style_list x) {
    struct border_style_list copy = COPY(x);
    return copy;
}
bool border_style_list_equal(struct border_style_list a, struct border_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int border_style_list_compare(struct border_style_list a, struct border_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pointer_events_list pointer_events_list_clone(struct pointer_events_list x) {
    struct pointer_events_list copy = COPY(x);
    return copy;
}
bool pointer_events_list_equal(struct pointer_events_list a, struct pointer_events_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int pointer_events_list_compare(struct pointer_events_list a, struct pointer_events_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_snap_align_list scroll_snap_align_list_clone(struct scroll_snap_align_list x) {
    struct scroll_snap_align_list copy = COPY(x);
    return copy;
}
bool scroll_snap_align_list_equal(struct scroll_snap_align_list a, struct scroll_snap_align_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scroll_snap_align_list_compare(struct scroll_snap_align_list a, struct scroll_snap_align_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_overflow_list text_overflow_list_clone(struct text_overflow_list x) {
    struct text_overflow_list copy = COPY(x);
    return copy;
}
bool text_overflow_list_equal(struct text_overflow_list a, struct text_overflow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int text_overflow_list_compare(struct text_overflow_list a, struct text_overflow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct color_interpolation_filters_list color_interpolation_filters_list_clone(struct color_interpolation_filters_list x) {
    struct color_interpolation_filters_list copy = COPY(x);
    return copy;
}
bool color_interpolation_filters_list_equal(struct color_interpolation_filters_list a, struct color_interpolation_filters_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int color_interpolation_filters_list_compare(struct color_interpolation_filters_list a, struct color_interpolation_filters_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct content_visibility_list content_visibility_list_clone(struct content_visibility_list x) {
    struct content_visibility_list copy = COPY(x);
    return copy;
}
bool content_visibility_list_equal(struct content_visibility_list a, struct content_visibility_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int content_visibility_list_compare(struct content_visibility_list a, struct content_visibility_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct appearance_list appearance_list_clone(struct appearance_list x) {
    struct appearance_list copy = COPY(x);
    return copy;
}
bool appearance_list_equal(struct appearance_list a, struct appearance_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int appearance_list_compare(struct appearance_list a, struct appearance_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fill_rule_list fill_rule_list_clone(struct fill_rule_list x) {
    struct fill_rule_list copy = COPY(x);
    return copy;
}
bool fill_rule_list_equal(struct fill_rule_list a, struct fill_rule_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int fill_rule_list_compare(struct fill_rule_list a, struct fill_rule_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_behavior_list scroll_behavior_list_clone(struct scroll_behavior_list x) {
    struct scroll_behavior_list copy = COPY(x);
    return copy;
}
bool scroll_behavior_list_equal(struct scroll_behavior_list a, struct scroll_behavior_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scroll_behavior_list_compare(struct scroll_behavior_list a, struct scroll_behavior_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grid_auto_flow_list grid_auto_flow_list_clone(struct grid_auto_flow_list x) {
    struct grid_auto_flow_list copy = COPY(x);
    return copy;
}
bool grid_auto_flow_list_equal(struct grid_auto_flow_list a, struct grid_auto_flow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int grid_auto_flow_list_compare(struct grid_auto_flow_list a, struct grid_auto_flow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct visibility_list visibility_list_clone(struct visibility_list x) {
    struct visibility_list copy = COPY(x);
    return copy;
}
bool visibility_list_equal(struct visibility_list a, struct visibility_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int visibility_list_compare(struct visibility_list a, struct visibility_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_extent_pair_list slice_extent_pair_list_clone(struct slice_extent_pair_list x) {
    struct slice_extent_pair_list copy = COPY(x);
    return copy;
}
bool slice_extent_pair_list_equal(struct slice_extent_pair_list a, struct slice_extent_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_extent_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_extent_pair_list_compare(struct slice_extent_pair_list a, struct slice_extent_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_extent_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_metrics_column_pair_list slice_metrics_column_pair_list_clone(struct slice_metrics_column_pair_list x) {
    struct slice_metrics_column_pair_list copy = COPY(x);
    return copy;
}
bool slice_metrics_column_pair_list_equal(struct slice_metrics_column_pair_list a, struct slice_metrics_column_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_metrics_column_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_metrics_column_pair_list_compare(struct slice_metrics_column_pair_list a, struct slice_metrics_column_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_metrics_column_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_generated_prop_id_pair_list slice_generated_prop_id_pair_list_clone(struct slice_generated_prop_id_pair_list x) {
    struct slice_generated_prop_id_pair_list copy = COPY(x);
    return copy;
}
bool slice_generated_prop_id_pair_list_equal(struct slice_generated_prop_id_pair_list a, struct slice_generated_prop_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_generated_prop_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_generated_prop_id_pair_list_compare(struct slice_generated_prop_id_pair_list a, struct slice_generated_prop_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_generated_prop_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_generated_style_id_list_pair_list slice_generated_style_id_list_pair_list_clone(struct slice_generated_style_id_list_pair_list x) {
    struct slice_generated_style_id_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_generated_style_id_list_pair_clone(item);
    return copy;
}
bool slice_generated_style_id_list_pair_list_equal(struct slice_generated_style_id_list_pair_list a, struct slice_generated_style_id_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_generated_style_id_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_generated_style_id_list_pair_list_compare(struct slice_generated_style_id_list_pair_list a, struct slice_generated_style_id_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_generated_style_id_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct metrics_column_list metrics_column_list_clone(struct metrics_column_list x) {
    struct metrics_column_list copy = COPY(x);
    return copy;
}
bool metrics_column_list_equal(struct metrics_column_list a, struct metrics_column_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int metrics_column_list_compare(struct metrics_column_list a, struct metrics_column_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct generated_prop_id_u32_u32_triple_list generated_prop_id_u32_u32_triple_list_clone(struct generated_prop_id_u32_u32_triple_list x) {
    struct generated_prop_id_u32_u32_triple_list copy = COPY(x);
    return copy;
}
bool generated_prop_id_u32_u32_triple_list_equal(struct generated_prop_id_u32_u32_triple_list a, struct generated_prop_id_u32_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_prop_id_u32_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int generated_prop_id_u32_u32_triple_list_compare(struct generated_prop_id_u32_u32_triple_list a, struct generated_prop_id_u32_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_prop_id_u32_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int generated_style_id_u64_pair_order(const void *a, const void *b) {
    return generated_style_id_u64_pair_compare((*(const struct generated_style_id_u64_pair *)a), (*(const struct generated_style_id_u64_pair *)b));
}
int generated_style_id_order(const void *a, const void *b) {
    return ((*(const enum generated_style_id *)a) > (*(const enum generated_style_id *)b)) - ((*(const enum generated_style_id *)a) < (*(const enum generated_style_id *)b));
}
