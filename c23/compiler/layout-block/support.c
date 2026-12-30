// Copies, equality and order of the types of layout-block.h.
#include "layout-block.h"

struct bands_edges bands_edges_clone(struct bands_edges x) {
    return x;
}
bool bands_edges_equal(struct bands_edges a, struct bands_edges b) {
    return layout_unit_equal(a.left, b.left) && layout_unit_equal(a.right, b.right);
}
int bands_edges_compare(struct bands_edges a, struct bands_edges b) {
    int order = layout_unit_compare(a.left, b.left);
    return order ? order : layout_unit_compare(a.right, b.right);
}
struct bands_band bands_band_clone(struct bands_band x) {
    return x;
}
bool bands_band_equal(struct bands_band a, struct bands_band b) {
    return bands_edges_equal(a.cover, b.cover) && bands_edges_equal(a.subtree, b.subtree) && u32_x2_equal(&a.children, &b.children);
}
int bands_band_compare(struct bands_band a, struct bands_band b) {
    int order = bands_edges_compare(a.cover, b.cover);
    if (!order) order = bands_edges_compare(a.subtree, b.subtree);
    return order ? order : u32_x2_compare(&a.children, &b.children);
}
struct bands_band_list bands_band_list_clone(struct bands_band_list x) {
    struct bands_band_list copy = COPY(x);
    return copy;
}
bool bands_band_list_equal(struct bands_band_list a, struct bands_band_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bands_band_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bands_band_list_compare(struct bands_band_list a, struct bands_band_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bands_band_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct band_tree band_tree_clone(const struct band_tree *x) {
    struct band_tree copy = *x;
    copy.nodes = bands_band_list_clone(copy.nodes);
    return copy;
}
bool band_tree_equal(const struct band_tree *a, const struct band_tree *b) {
    return bands_band_list_equal(a->nodes, b->nodes);
}
int band_tree_compare(const struct band_tree *a, const struct band_tree *b) {
    return bands_band_list_compare(a->nodes, b->nodes);
}
struct bands bands_clone(const struct bands *x) {
    struct bands copy = *x;
    copy.small = exclusion_rect_list_clone(copy.small);
    copy.tree = band_tree_clone(&copy.tree);
    copy.bottoms = layout_unit_set_clone(copy.bottoms);
    return copy;
}
bool bands_equal(const struct bands *a, const struct bands *b) {
    return exclusion_rect_list_equal(a->small, b->small) && band_tree_equal(&a->tree, &b->tree) && layout_unit_set_equal(a->bottoms, b->bottoms) && a->using_tree == b->using_tree;
}
int bands_compare(const struct bands *a, const struct bands *b) {
    int order = exclusion_rect_list_compare(a->small, b->small);
    if (!order) order = band_tree_compare(&a->tree, &b->tree);
    if (!order) order = layout_unit_set_compare(a->bottoms, b->bottoms);
    return order ? order : (a->using_tree > b->using_tree) - (a->using_tree < b->using_tree);
}
struct bands_edges_list_list bands_edges_list_list_clone(struct bands_edges_list_list x) {
    struct bands_edges_list_list copy = COPY(x);
    EACH (item, copy) *item = bands_edges_list_clone((*item));
    return copy;
}
bool bands_edges_list_list_equal(struct bands_edges_list_list a, struct bands_edges_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bands_edges_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bands_edges_list_list_compare(struct bands_edges_list_list a, struct bands_edges_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bands_edges_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct float_starts float_starts_clone(const struct float_starts *x) {
    struct float_starts copy = *x;
    copy.levels = bands_edges_list_list_clone(copy.levels);
    return copy;
}
bool float_starts_equal(const struct float_starts *a, const struct float_starts *b) {
    return bands_edges_list_list_equal(a->levels, b->levels) && bands_edges_equal(a->all, b->all);
}
int float_starts_compare(const struct float_starts *a, const struct float_starts *b) {
    int order = bands_edges_list_list_compare(a->levels, b->levels);
    return order ? order : bands_edges_compare(a->all, b->all);
}
struct float_starts float_starts_default(void) {
    return (struct float_starts){.all = bands_edges_default()};
}
struct gap_search gap_search_clone(const struct gap_search *x) {
    return *x;
}
bool gap_search_equal(const struct gap_search *a, const struct gap_search *b) {
    return layout_unit_equal(a->min, b->min) && layout_unit_option_equal(a->tried, b->tried) && layout_unit_option_equal(a->own_height, b->own_height) && a->open_left == b->open_left;
}
int gap_search_compare(const struct gap_search *a, const struct gap_search *b) {
    int order = layout_unit_compare(a->min, b->min);
    if (!order) order = layout_unit_option_compare(a->tried, b->tried);
    if (!order) order = layout_unit_option_compare(a->own_height, b->own_height);
    return order ? order : (a->open_left > b->open_left) - (a->open_left < b->open_left);
}
struct float_index float_index_clone(const struct float_index *x) {
    struct float_index copy = *x;
    copy.bands = bands_clone(&copy.bands);
    copy.starts = float_starts_clone(&copy.starts);
    return copy;
}
bool float_index_equal(const struct float_index *a, const struct float_index *b) {
    return a->len == b->len && bands_equal(&a->bands, &b->bands) && float_starts_equal(&a->starts, &b->starts) && gap_search_equal(&a->search, &b->search);
}
int float_index_compare(const struct float_index *a, const struct float_index *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = bands_compare(&a->bands, &b->bands);
    if (!order) order = float_starts_compare(&a->starts, &b->starts);
    return order ? order : gap_search_compare(&a->search, &b->search);
}
struct float_index float_index_default(void) {
    return (struct float_index){.starts = float_starts_default()};
}
struct button_refused button_refused_clone(const struct button_refused *x) {
    return *x;
}
bool button_refused_equal(const struct button_refused *a, const struct button_refused *b) {
    return layout_refusal_equal(a->value, b->value);
}
int button_refused_compare(const struct button_refused *a, const struct button_refused *b) {
    return layout_refusal_compare(a->value, b->value);
}
struct fitting fitting_clone(const struct fitting *x) {
    return *x;
}
bool fitting_equal(const struct fitting *a, const struct fitting *b) {
    return constraint_space_equal(&a->space, &b->space) && a->measure == b->measure && a->make == b->make;
}
int fitting_compare(const struct fitting *a, const struct fitting *b) {
    int order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = (a->measure > b->measure) - (a->measure < b->measure);
    return order ? order : 0;
}
struct button_frame button_frame_clone(const struct button_frame *x) {
    struct button_frame copy = *x;
    copy.fitting = copy.fitting ? BOX(*copy.fitting) : nullptr;
    return copy;
}
bool button_frame_equal(const struct button_frame *a, const struct button_frame *b) {
    return a->inner == b->inner && (a->fitting == b->fitting || (a->fitting && b->fitting && fitting_equal(a->fitting, b->fitting))) && a->checked == b->checked && a->inline_labels == b->inline_labels;
}
int button_frame_compare(const struct button_frame *a, const struct button_frame *b) {
    int order = 0;
    if (!order) order = (!a->fitting || !b->fitting ? !!a->fitting - !!b->fitting : fitting_compare(a->fitting, b->fitting));
    if (!order) order = (a->checked > b->checked) - (a->checked < b->checked);
    return order ? order : (a->inline_labels > b->inline_labels) - (a->inline_labels < b->inline_labels);
}
struct content_alignment_alignment content_alignment_alignment_clone(const struct content_alignment_alignment *x) {
    return *x;
}
bool content_alignment_alignment_equal(const struct content_alignment_alignment *a, const struct content_alignment_alignment *b) {
    return i32_option_equal(a->divisor, b->divisor) && layout_unit_equal(a->shift, b->shift) && a->child == b->child && a->positioned == b->positioned && a->line == b->line && a->coordinate == b->coordinate;
}
int content_alignment_alignment_compare(const struct content_alignment_alignment *a, const struct content_alignment_alignment *b) {
    int order = i32_option_compare(a->divisor, b->divisor);
    if (!order) order = layout_unit_compare(a->shift, b->shift);
    if (!order) order = (a->child > b->child) - (a->child < b->child);
    if (!order) order = (a->positioned > b->positioned) - (a->positioned < b->positioned);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->coordinate > b->coordinate) - (a->coordinate < b->coordinate);
}
struct flow_inline_fit flow_inline_fit_clone(const struct flow_inline_fit *x) {
    return *x;
}
bool flow_inline_fit_equal(const struct flow_inline_fit *a, const struct flow_inline_fit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FLOW_INLINE_FIT_MEASURE:
        return layout_unit_option_equal(a->measure, b->measure);
    case FLOW_INLINE_FIT_ALIGN_TO:
        return layout_unit_equal(a->align_to, b->align_to);
    case FLOW_INLINE_FIT_FIT_CONTENT:
        return layout_unit_equal(a->fit_content, b->fit_content);
    default:
        return true;
    }
}
int flow_inline_fit_compare(const struct flow_inline_fit *a, const struct flow_inline_fit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FLOW_INLINE_FIT_MEASURE: {
        return layout_unit_option_compare(a->measure, b->measure);
    }
    case FLOW_INLINE_FIT_ALIGN_TO: {
        return layout_unit_compare(a->align_to, b->align_to);
    }
    case FLOW_INLINE_FIT_FIT_CONTENT: {
        return layout_unit_compare(a->fit_content, b->fit_content);
    }
    default:
        return 0;
    }
}
struct justify justify_clone(struct justify x) {
    return x;
}
bool justify_equal(struct justify a, struct justify b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case JUSTIFY_LEGACY:
        return a.legacy == b.legacy;
    case JUSTIFY_FIT:
        return a.fit.first == b.fit.first && a.fit.second == b.fit.second;
    default:
        return true;
    }
}
int justify_compare(struct justify a, struct justify b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case JUSTIFY_LEGACY: {
        return (a.legacy > b.legacy) - (a.legacy < b.legacy);
    }
    case JUSTIFY_FIT: {
        int order = (a.fit.first > b.fit.first) - (a.fit.first < b.fit.first);
        return order ? order : (a.fit.second > b.fit.second) - (a.fit.second < b.fit.second);
    }
    default:
        return 0;
    }
}
struct layout_block_flow_child layout_block_flow_child_clone(const struct layout_block_flow_child *x) {
    struct layout_block_flow_child copy = *x;
    copy.exports = exclusion_rect_list_clone(copy.exports);
    return copy;
}
bool layout_block_flow_child_equal(const struct layout_block_flow_child *a, const struct layout_block_flow_child *b) {
    return node_key_equal(a->node, b->node) && a->stage == b->stage && constraint_space_equal(&a->space, &b->space) && layout_sides_equal(a->m, b->m) && margin_strut_equal(a->strut, b->strut) && a->bfc == b->bfc && a->float_ == b->float_ && layout_unit_option_equal(a->clearance, b->clearance) && a->separates == b->separates && a->margin_probes == b->margin_probes && layout_unit_option_equal(a->previous_origin, b->previous_origin) && layout_unit_option_equal(a->inherited_bottom, b->inherited_bottom) && layout_unit_equal(a->base, b->base) && layout_unit_equal(a->y, b->y) && layout_unit_equal(a->x, b->x) && a->scan == b->scan && layout_unit_equal(a->l, b->l) && layout_unit_equal(a->r, b->r) && a->band_closed == b->band_closed && layout_unit_option_equal(a->next, b->next) && layout_unit_equal(a->required, b->required) && flow_inline_fit_equal(&a->inline_fit, &b->inline_fit) && layout_unit_x2_equal(&a->inline_limits, &b->inline_limits) && layout_unit_equal(a->probe_height, b->probe_height) && layout_point_equal(a->export_origin, b->export_origin) && exclusion_rect_list_equal(a->exports, b->exports) && justify_equal(a->justify, b->justify);
}
int layout_block_flow_child_compare(const struct layout_block_flow_child *a, const struct layout_block_flow_child *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->stage > b->stage) - (a->stage < b->stage);
    if (!order) order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = layout_sides_compare(a->m, b->m);
    if (!order) order = margin_strut_compare(a->strut, b->strut);
    if (!order) order = (a->bfc > b->bfc) - (a->bfc < b->bfc);
    if (!order) order = (a->float_ > b->float_) - (a->float_ < b->float_);
    if (!order) order = layout_unit_option_compare(a->clearance, b->clearance);
    if (!order) order = (a->separates > b->separates) - (a->separates < b->separates);
    if (!order) order = (a->margin_probes > b->margin_probes) - (a->margin_probes < b->margin_probes);
    if (!order) order = layout_unit_option_compare(a->previous_origin, b->previous_origin);
    if (!order) order = layout_unit_option_compare(a->inherited_bottom, b->inherited_bottom);
    if (!order) order = layout_unit_compare(a->base, b->base);
    if (!order) order = layout_unit_compare(a->y, b->y);
    if (!order) order = layout_unit_compare(a->x, b->x);
    if (!order) order = (a->scan > b->scan) - (a->scan < b->scan);
    if (!order) order = layout_unit_compare(a->l, b->l);
    if (!order) order = layout_unit_compare(a->r, b->r);
    if (!order) order = (a->band_closed > b->band_closed) - (a->band_closed < b->band_closed);
    if (!order) order = layout_unit_option_compare(a->next, b->next);
    if (!order) order = layout_unit_compare(a->required, b->required);
    if (!order) order = flow_inline_fit_compare(&a->inline_fit, &b->inline_fit);
    if (!order) order = layout_unit_x2_compare(&a->inline_limits, &b->inline_limits);
    if (!order) order = layout_unit_compare(a->probe_height, b->probe_height);
    if (!order) order = layout_point_compare(a->export_origin, b->export_origin);
    if (!order) order = exclusion_rect_list_compare(a->exports, b->exports);
    return order ? order : justify_compare(a->justify, b->justify);
}
struct layout_block_flow_child layout_block_flow_child_default(void) {
    return (struct layout_block_flow_child){.space = constraint_space_default()};
}
struct flow_alignment flow_alignment_clone(const struct flow_alignment *x) {
    return *x;
}
bool flow_alignment_equal(const struct flow_alignment *a, const struct flow_alignment *b) {
    return a->block == b->block && a->positioned == b->positioned;
}
int flow_alignment_compare(const struct flow_alignment *a, const struct flow_alignment *b) {
    int order = 0;
    return order ? order : 0;
}
struct geometry_metrics geometry_metrics_clone(const struct geometry_metrics *x) {
    return *x;
}
bool geometry_metrics_equal(const struct geometry_metrics *a, const struct geometry_metrics *b) {
    return layout_sides_equal(a->padding, b->padding) && layout_point_equal(a->start, b->start) && layout_unit_x2_equal(&a->edges, &b->edges) && layout_unit_option_x2_equal(&a->size, &b->size) && bool_x2_equal(&a->definite, &b->definite) && layout_unit_x2_equal(&a->min, &b->min) && layout_unit_x2_equal(&a->max, &b->max) && bool_x2_equal(&a->grows, &b->grows) && content_block_limits_equal(a->content_limits, b->content_limits) && layout_unit_option_equal(a->contained_block, b->contained_block);
}
int geometry_metrics_compare(const struct geometry_metrics *a, const struct geometry_metrics *b) {
    int order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_point_compare(a->start, b->start);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    if (!order) order = layout_unit_option_x2_compare(&a->size, &b->size);
    if (!order) order = bool_x2_compare(&a->definite, &b->definite);
    if (!order) order = layout_unit_x2_compare(&a->min, &b->min);
    if (!order) order = layout_unit_x2_compare(&a->max, &b->max);
    if (!order) order = bool_x2_compare(&a->grows, &b->grows);
    if (!order) order = content_block_limits_compare(a->content_limits, b->content_limits);
    return order ? order : layout_unit_option_compare(a->contained_block, b->contained_block);
}
struct inline_span inline_span_clone(const struct inline_span *x) {
    return *x;
}
bool inline_span_equal(const struct inline_span *a, const struct inline_span *b) {
    return node_key_equal(a->node, b->node) && a->next == b->next && size_option_equal(a->style, b->style);
}
int inline_span_compare(const struct inline_span *a, const struct inline_span *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    return order ? order : size_option_compare(a->style, b->style);
}
struct inline_span_list inline_span_list_clone(struct inline_span_list x) {
    struct inline_span_list copy = COPY(x);
    return copy;
}
bool inline_span_list_equal(struct inline_span_list a, struct inline_span_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(inline_span_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int inline_span_list_compare(struct inline_span_list a, struct inline_span_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = inline_span_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_block_flow_child_option layout_block_flow_child_option_clone(struct layout_block_flow_child_option x) {
    struct layout_block_flow_child_option copy = x;
    if (copy.some) copy.value = layout_block_flow_child_clone(&copy.value);
    return copy;
}
bool layout_block_flow_child_option_equal(struct layout_block_flow_child_option a, struct layout_block_flow_child_option b) {
    return a.some == b.some && (!a.some || layout_block_flow_child_equal(&a.value, &b.value));
}
int layout_block_flow_child_option_compare(struct layout_block_flow_child_option a, struct layout_block_flow_child_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_block_flow_child_compare(&a.value, &b.value);
}
struct batch_shaper batch_shaper_clone(const struct batch_shaper *x) {
    struct batch_shaper copy = *x;
    copy.text = shape_paragraph_option_clone(copy.text);
    copy.copying = copy.copying ? BOX(copying_clone(copy.copying)) : nullptr;
    copy.failed = copy.failed ? BOX(failed_run_clone(copy.failed)) : nullptr;
    copy.pending = shape_input_list_clone(copy.pending);
    copy.preparation = SHARE(copy.preparation);
    copy.ready = shape_input_shaped_run_shared_shape_failure_result_option_map_clone(copy.ready);
    copy.releases = fragment_arena_option_clone(copy.releases);
    copy.em = font_instance_f32_map_clone(copy.em);
    copy.metrics = font_instance_font_metrics_map_clone(copy.metrics);
    return copy;
}
bool batch_shaper_equal(const struct batch_shaper *a, const struct batch_shaper *b) {
    return shape_paragraph_option_equal(a->text, b->text) && a->compared == b->compared && (a->copying == b->copying || (a->copying && b->copying && copying_equal(a->copying, b->copying))) && (a->failed == b->failed || (a->failed && b->failed && failed_run_equal(a->failed, b->failed))) && shape_input_list_equal(a->pending, b->pending) && (a->preparation == b->preparation || (a->preparation && b->preparation && preparation_reply_equal(a->preparation, b->preparation))) && shape_input_shaped_run_shared_shape_failure_result_option_map_equal(a->ready, b->ready) && a->services == b->services && text_orientation_option_equal(a->vertical_orientation, b->vertical_orientation) && a->undefined_metrics == b->undefined_metrics && fragment_arena_option_equal(a->releases, b->releases) && font_instance_f32_pair_option_equal(a->em0, b->em0) && font_instance_f32_map_equal(a->em, b->em) && font_instance_font_metrics_pair_option_equal(a->metrics0, b->metrics0) && font_instance_font_metrics_map_equal(a->metrics, b->metrics) && a->revision == b->revision;
}
int batch_shaper_compare(const struct batch_shaper *a, const struct batch_shaper *b) {
    int order = shape_paragraph_option_compare(a->text, b->text);
    if (!order) order = (a->compared > b->compared) - (a->compared < b->compared);
    if (!order) order = (!a->copying || !b->copying ? !!a->copying - !!b->copying : copying_compare(a->copying, b->copying));
    if (!order) order = (!a->failed || !b->failed ? !!a->failed - !!b->failed : failed_run_compare(a->failed, b->failed));
    if (!order) order = shape_input_list_compare(a->pending, b->pending);
    if (!order) order = (!a->preparation || !b->preparation ? !!a->preparation - !!b->preparation : preparation_reply_compare(a->preparation, b->preparation));
    if (!order) order = shape_input_shaped_run_shared_shape_failure_result_option_map_compare(a->ready, b->ready);
    if (!order) order = 0;
    if (!order) order = text_orientation_option_compare(a->vertical_orientation, b->vertical_orientation);
    if (!order) order = (a->undefined_metrics > b->undefined_metrics) - (a->undefined_metrics < b->undefined_metrics);
    if (!order) order = fragment_arena_option_compare(a->releases, b->releases);
    if (!order) order = font_instance_f32_pair_option_compare(a->em0, b->em0);
    if (!order) order = font_instance_f32_map_compare(a->em, b->em);
    if (!order) order = font_instance_font_metrics_pair_option_compare(a->metrics0, b->metrics0);
    if (!order) order = font_instance_font_metrics_map_compare(a->metrics, b->metrics);
    return order ? order : (a->revision > b->revision) - (a->revision < b->revision);
}
struct line_output line_output_clone(const struct line_output *x) {
    struct line_output copy = *x;
    copy.line = lines_line_clone(&copy.line);
    copy.ranges = placed_text_range_list_clone(copy.ranges);
    copy.out_of_flow = node_key_u32_map_clone(copy.out_of_flow);
    copy.places = i32_list_clone(copy.places);
    return copy;
}
bool line_output_equal(const struct line_output *a, const struct line_output *b) {
    return lines_line_equal(&a->line, &b->line) && placed_text_range_list_equal(a->ranges, b->ranges) && layout_point_equal(a->offset, b->offset) && a->glyph == b->glyph && a->atomic == b->atomic && a->piece == b->piece && layout_unit_x2_equal(&a->block_extent, &b->block_extent) && layout_unit_x2_equal(&a->inline_extent, &b->inline_extent) && size_layout_unit_x2_pair_option_equal(a->font_edges, b->font_edges) && size_x2_equal(&a->cells, &b->cells) && size_layout_unit_x2_pair_option_equal(a->cell_extent_cache, b->cell_extent_cache) && node_key_u32_map_equal(a->out_of_flow, b->out_of_flow) && a->boxed == b->boxed && a->placeholders == b->placeholders && a->direction == b->direction && a->places_read == b->places_read && i32_list_equal(a->places, b->places);
}
int line_output_compare(const struct line_output *a, const struct line_output *b) {
    int order = lines_line_compare(&a->line, &b->line);
    if (!order) order = placed_text_range_list_compare(a->ranges, b->ranges);
    if (!order) order = layout_point_compare(a->offset, b->offset);
    if (!order) order = (a->glyph > b->glyph) - (a->glyph < b->glyph);
    if (!order) order = (a->atomic > b->atomic) - (a->atomic < b->atomic);
    if (!order) order = (a->piece > b->piece) - (a->piece < b->piece);
    if (!order) order = layout_unit_x2_compare(&a->block_extent, &b->block_extent);
    if (!order) order = layout_unit_x2_compare(&a->inline_extent, &b->inline_extent);
    if (!order) order = size_layout_unit_x2_pair_option_compare(a->font_edges, b->font_edges);
    if (!order) order = size_x2_compare(&a->cells, &b->cells);
    if (!order) order = size_layout_unit_x2_pair_option_compare(a->cell_extent_cache, b->cell_extent_cache);
    if (!order) order = node_key_u32_map_compare(a->out_of_flow, b->out_of_flow);
    if (!order) order = (a->boxed > b->boxed) - (a->boxed < b->boxed);
    if (!order) order = (a->placeholders > b->placeholders) - (a->placeholders < b->placeholders);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->places_read > b->places_read) - (a->places_read < b->places_read);
    return order ? order : i32_list_compare(a->places, b->places);
}
struct line_output_option line_output_option_clone(struct line_output_option x) {
    struct line_output_option copy = x;
    if (copy.some) copy.value = line_output_clone(&copy.value);
    return copy;
}
bool line_output_option_equal(struct line_output_option a, struct line_output_option b) {
    return a.some == b.some && (!a.some || line_output_equal(&a.value, &b.value));
}
int line_output_option_compare(struct line_output_option a, struct line_output_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_output_compare(&a.value, &b.value);
}
struct shifts shifts_clone(const struct shifts *x) {
    struct shifts copy = *x;
    copy.by_box = layout_point_list_clone(copy.by_box);
    copy.by_node = node_key_layout_point_map_clone(copy.by_node);
    return copy;
}
bool shifts_equal(const struct shifts *a, const struct shifts *b) {
    return a->scanned == b->scanned && a->relative == b->relative && layout_point_list_equal(a->by_box, b->by_box) && node_key_layout_point_map_equal(a->by_node, b->by_node);
}
int shifts_compare(const struct shifts *a, const struct shifts *b) {
    int order = (a->scanned > b->scanned) - (a->scanned < b->scanned);
    if (!order) order = (a->relative > b->relative) - (a->relative < b->relative);
    if (!order) order = layout_point_list_compare(a->by_box, b->by_box);
    return order ? order : node_key_layout_point_map_compare(a->by_node, b->by_node);
}
struct shifts_option shifts_option_clone(struct shifts_option x) {
    struct shifts_option copy = x;
    if (copy.some) copy.value = shifts_clone(&copy.value);
    return copy;
}
bool shifts_option_equal(struct shifts_option a, struct shifts_option b) {
    return a.some == b.some && (!a.some || shifts_equal(&a.value, &b.value));
}
int shifts_option_compare(struct shifts_option a, struct shifts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shifts_compare(&a.value, &b.value);
}
struct layout_block_flow_child_bool_pair layout_block_flow_child_bool_pair_clone(const struct layout_block_flow_child_bool_pair *x) {
    struct layout_block_flow_child_bool_pair copy = *x;
    copy.first = layout_block_flow_child_clone(&copy.first);
    return copy;
}
bool layout_block_flow_child_bool_pair_equal(const struct layout_block_flow_child_bool_pair *a, const struct layout_block_flow_child_bool_pair *b) {
    return layout_block_flow_child_equal(&a->first, &b->first) && a->second == b->second;
}
int layout_block_flow_child_bool_pair_compare(const struct layout_block_flow_child_bool_pair *a, const struct layout_block_flow_child_bool_pair *b) {
    int order = layout_block_flow_child_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct layout_block_flow_child_bool_pair_option layout_block_flow_child_bool_pair_option_clone(struct layout_block_flow_child_bool_pair_option x) {
    struct layout_block_flow_child_bool_pair_option copy = x;
    if (copy.some) copy.value = layout_block_flow_child_bool_pair_clone(&copy.value);
    return copy;
}
bool layout_block_flow_child_bool_pair_option_equal(struct layout_block_flow_child_bool_pair_option a, struct layout_block_flow_child_bool_pair_option b) {
    return a.some == b.some && (!a.some || layout_block_flow_child_bool_pair_equal(&a.value, &b.value));
}
int layout_block_flow_child_bool_pair_option_compare(struct layout_block_flow_child_bool_pair_option a, struct layout_block_flow_child_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_block_flow_child_bool_pair_compare(&a.value, &b.value);
}
struct inline_paragraph inline_paragraph_clone(const struct inline_paragraph *x) {
    struct inline_paragraph copy = *x;
    copy.items = items_items_clone(&copy.items);
    copy.minimum_items = copy.minimum_items ? BOX(items_items_clone(copy.minimum_items)) : nullptr;
    copy.root_style = style_text_style_clone(&copy.root_style);
    copy.styles = SHARE(copy.styles);
    copy.moving = copy.moving ? BOX(style_text_style_list_clone(*copy.moving)) : nullptr;
    copy.stack = inline_span_list_clone(copy.stack);
    copy.float_ = layout_block_flow_child_option_clone(copy.float_);
    copy.inline_floats = size_node_key_layout_unit_triple_list_clone(copy.inline_floats);
    copy.fragments = node_key_fragment_id_map_clone(copy.fragments);
    copy.arena = fragment_arena_clone(&copy.arena);
    copy.piece_indices = node_key_u32_map_clone(copy.piece_indices);
    copy.prepared = prepared_prepared_option_clone(copy.prepared);
    copy.preparing = copy.preparing ? BOX(preparation_batch_shaper_preparation_reply_shared_pair_clone(copy.preparing)) : nullptr;
    copy.job = line_job_clone(&copy.job);
    copy.shaper = batch_shaper_clone(&copy.shaper);
    copy.emit = line_output_option_clone(copy.emit);
    copy.balanced = copy.balanced ? BOX(balanced_lines_clone(copy.balanced)) : nullptr;
    copy.box_edges = size_size_layout_unit_x2_pair_list_map_clone(copy.box_edges);
    copy.shifts = shifts_option_clone(copy.shifts);
    copy.vertical_calc = calc_expression_list_clone(copy.vertical_calc);
    copy.deferred = size_node_key_pair_list_clone(copy.deferred);
    copy.placing = layout_block_flow_child_bool_pair_option_clone(copy.placing);
    return copy;
}
bool inline_paragraph_equal(const struct inline_paragraph *a, const struct inline_paragraph *b) {
    return items_items_equal(&a->items, &b->items) && (a->minimum_items == b->minimum_items || (a->minimum_items && b->minimum_items && items_items_equal(a->minimum_items, b->minimum_items))) && style_text_style_equal(&a->root_style, &b->root_style) && (a->styles == b->styles || (a->styles && b->styles && style_text_style_list_equal((*a->styles), (*b->styles)))) && (a->moving == b->moving || (a->moving && b->moving && style_text_style_list_equal((*a->moving), (*b->moving)))) && inline_span_list_equal(a->stack, b->stack) && node_key_size_pair_option_equal(a->atomic, b->atomic) && node_key_size_pair_option_equal(a->shrink, b->shrink) && layout_block_flow_child_option_equal(a->float_, b->float_) && size_node_key_pair_option_equal(a->intrinsic_float, b->intrinsic_float) && size_node_key_layout_unit_triple_list_equal(a->inline_floats, b->inline_floats) && layout_unit_x2_equal(&a->leading_float_run, &b->leading_float_run) && layout_unit_equal(a->leading_float_peak, b->leading_float_peak) && node_key_size_size_triple_option_equal(a->text_cursor, b->text_cursor) && node_key_fragment_id_map_equal(a->fragments, b->fragments) && fragment_arena_equal(&a->arena, &b->arena) && node_key_u32_map_equal(a->piece_indices, b->piece_indices) && prepared_prepared_option_equal(a->prepared, b->prepared) && (a->preparing == b->preparing || (a->preparing && b->preparing && preparation_batch_shaper_preparation_reply_shared_pair_equal(a->preparing, b->preparing))) && line_job_equal(&a->job, &b->job) && a->min_pass == b->min_pass && a->has_varying_atomic == b->has_varying_atomic && size_size_pair_option_equal(a->min_filter, b->min_filter) && layout_unit_equal(a->intrinsic_width, b->intrinsic_width) && batch_shaper_equal(&a->shaper, &b->shaper) && a->waiting == b->waiting && a->configured == b->configured && a->source == b->source && a->committed == b->committed && line_start_equal(a->line_start, b->line_start) && layout_unit_option_equal(a->bands_before, b->bands_before) && layout_point_equal(a->start, b->start) && a->initialized == b->initialized && a->moved == b->moved && line_output_option_equal(a->emit, b->emit) && (a->balanced == b->balanced || (a->balanced && b->balanced && balanced_lines_equal(a->balanced, b->balanced))) && size_size_layout_unit_x2_pair_list_map_equal(a->box_edges, b->box_edges) && shifts_option_equal(a->shifts, b->shifts) && calc_expression_list_equal(a->vertical_calc, b->vertical_calc) && size_node_key_pair_list_equal(a->deferred, b->deferred) && layout_block_flow_child_bool_pair_option_equal(a->placing, b->placing) && a->opener == b->opener && a->inline_met == b->inline_met && a->run_index == b->run_index && a->plain_cacheable == b->plain_cacheable && a->text_digest == b->text_digest && node_key_option_equal(a->deferred_text, b->deferred_text);
}
int inline_paragraph_compare(const struct inline_paragraph *a, const struct inline_paragraph *b) {
    int order = items_items_compare(&a->items, &b->items);
    if (!order) order = (!a->minimum_items || !b->minimum_items ? !!a->minimum_items - !!b->minimum_items : items_items_compare(a->minimum_items, b->minimum_items));
    if (!order) order = style_text_style_compare(&a->root_style, &b->root_style);
    if (!order) order = (!a->styles || !b->styles ? !!a->styles - !!b->styles : style_text_style_list_compare((*a->styles), (*b->styles)));
    if (!order) order = (!a->moving || !b->moving ? !!a->moving - !!b->moving : style_text_style_list_compare((*a->moving), (*b->moving)));
    if (!order) order = inline_span_list_compare(a->stack, b->stack);
    if (!order) order = node_key_size_pair_option_compare(a->atomic, b->atomic);
    if (!order) order = node_key_size_pair_option_compare(a->shrink, b->shrink);
    if (!order) order = layout_block_flow_child_option_compare(a->float_, b->float_);
    if (!order) order = size_node_key_pair_option_compare(a->intrinsic_float, b->intrinsic_float);
    if (!order) order = size_node_key_layout_unit_triple_list_compare(a->inline_floats, b->inline_floats);
    if (!order) order = layout_unit_x2_compare(&a->leading_float_run, &b->leading_float_run);
    if (!order) order = layout_unit_compare(a->leading_float_peak, b->leading_float_peak);
    if (!order) order = node_key_size_size_triple_option_compare(a->text_cursor, b->text_cursor);
    if (!order) order = node_key_fragment_id_map_compare(a->fragments, b->fragments);
    if (!order) order = fragment_arena_compare(&a->arena, &b->arena);
    if (!order) order = node_key_u32_map_compare(a->piece_indices, b->piece_indices);
    if (!order) order = prepared_prepared_option_compare(a->prepared, b->prepared);
    if (!order) order = (!a->preparing || !b->preparing ? !!a->preparing - !!b->preparing : preparation_batch_shaper_preparation_reply_shared_pair_compare(a->preparing, b->preparing));
    if (!order) order = line_job_compare(&a->job, &b->job);
    if (!order) order = (a->min_pass > b->min_pass) - (a->min_pass < b->min_pass);
    if (!order) order = (a->has_varying_atomic > b->has_varying_atomic) - (a->has_varying_atomic < b->has_varying_atomic);
    if (!order) order = size_size_pair_option_compare(a->min_filter, b->min_filter);
    if (!order) order = layout_unit_compare(a->intrinsic_width, b->intrinsic_width);
    if (!order) order = batch_shaper_compare(&a->shaper, &b->shaper);
    if (!order) order = (a->waiting > b->waiting) - (a->waiting < b->waiting);
    if (!order) order = (a->configured > b->configured) - (a->configured < b->configured);
    if (!order) order = (a->source > b->source) - (a->source < b->source);
    if (!order) order = (a->committed > b->committed) - (a->committed < b->committed);
    if (!order) order = line_start_compare(a->line_start, b->line_start);
    if (!order) order = layout_unit_option_compare(a->bands_before, b->bands_before);
    if (!order) order = layout_point_compare(a->start, b->start);
    if (!order) order = (a->initialized > b->initialized) - (a->initialized < b->initialized);
    if (!order) order = (a->moved > b->moved) - (a->moved < b->moved);
    if (!order) order = line_output_option_compare(a->emit, b->emit);
    if (!order) order = (!a->balanced || !b->balanced ? !!a->balanced - !!b->balanced : balanced_lines_compare(a->balanced, b->balanced));
    if (!order) order = size_size_layout_unit_x2_pair_list_map_compare(a->box_edges, b->box_edges);
    if (!order) order = shifts_option_compare(a->shifts, b->shifts);
    if (!order) order = calc_expression_list_compare(a->vertical_calc, b->vertical_calc);
    if (!order) order = size_node_key_pair_list_compare(a->deferred, b->deferred);
    if (!order) order = layout_block_flow_child_bool_pair_option_compare(a->placing, b->placing);
    if (!order) order = (a->opener > b->opener) - (a->opener < b->opener);
    if (!order) order = (a->inline_met > b->inline_met) - (a->inline_met < b->inline_met);
    if (!order) order = (a->run_index > b->run_index) - (a->run_index < b->run_index);
    if (!order) order = (a->plain_cacheable > b->plain_cacheable) - (a->plain_cacheable < b->plain_cacheable);
    if (!order) order = (a->text_digest > b->text_digest) - (a->text_digest < b->text_digest);
    return order ? order : node_key_option_compare(a->deferred_text, b->deferred_text);
}
struct inline_step inline_step_clone(const struct inline_step *x) {
    struct inline_step copy = *x;
    switch (copy.kind) {
    case INLINE_STEP_WORK:
        copy.work = frame_step_clone(&copy.work);
        break;
    default:
        break;
    }
    return copy;
}
bool inline_step_equal(const struct inline_step *a, const struct inline_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case INLINE_STEP_WORK:
        return frame_step_equal(&a->work, &b->work);
    default:
        return true;
    }
}
int inline_step_compare(const struct inline_step *a, const struct inline_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case INLINE_STEP_WORK: {
        return frame_step_compare(&a->work, &b->work);
    }
    default:
        return 0;
    }
}
struct inline_held inline_held_clone(const struct inline_held *x) {
    return *x;
}
bool inline_held_equal(const struct inline_held *a, const struct inline_held *b) {
    return balance_policy_option_equal(a->balance, b->balance) && any_equal(a->lookahead, b->lookahead);
}
int inline_held_compare(const struct inline_held *a, const struct inline_held *b) {
    int order = balance_policy_option_compare(a->balance, b->balance);
    return order ? order : any_compare(a->lookahead, b->lookahead);
}
struct clamped_paragraph clamped_paragraph_clone(const struct clamped_paragraph *x) {
    struct clamped_paragraph copy = *x;
    copy.first = inline_paragraph_clone(&copy.first);
    return copy;
}
bool clamped_paragraph_equal(const struct clamped_paragraph *a, const struct clamped_paragraph *b) {
    return inline_paragraph_equal(&a->first, &b->first) && a->second == b->second;
}
int clamped_paragraph_compare(const struct clamped_paragraph *a, const struct clamped_paragraph *b) {
    int order = inline_paragraph_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct prepared_cache_key prepared_cache_key_clone(const struct prepared_cache_key *x) {
    return *x;
}
bool prepared_cache_key_equal(const struct prepared_cache_key *a, const struct prepared_cache_key *b) {
    return node_key_equal(a->block_node, b->block_node) && a->run_index == b->run_index && epoch_equal(a->block_epoch, b->block_epoch) && a->text_digest == b->text_digest && a->source_len == b->source_len && a->env_revision == b->env_revision && a->direction == b->direction && a->tab_size_bits == b->tab_size_bits;
}
int prepared_cache_key_compare(const struct prepared_cache_key *a, const struct prepared_cache_key *b) {
    int order = node_key_compare(a->block_node, b->block_node);
    if (!order) order = (a->run_index > b->run_index) - (a->run_index < b->run_index);
    if (!order) order = epoch_compare(a->block_epoch, b->block_epoch);
    if (!order) order = (a->text_digest > b->text_digest) - (a->text_digest < b->text_digest);
    if (!order) order = (a->source_len > b->source_len) - (a->source_len < b->source_len);
    if (!order) order = (a->env_revision > b->env_revision) - (a->env_revision < b->env_revision);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    return order ? order : (a->tab_size_bits > b->tab_size_bits) - (a->tab_size_bits < b->tab_size_bits);
}
struct lru_slot lru_slot_clone(const struct lru_slot *x) {
    struct lru_slot copy = *x;
    copy.core = SHARE(copy.core);
    return copy;
}
bool lru_slot_equal(const struct lru_slot *a, const struct lru_slot *b) {
    return prepared_cache_key_equal(&a->key, &b->key) && (a->core == b->core || (a->core && b->core && prepared_core_equal(a->core, b->core))) && a->bytes == b->bytes && a->prev == b->prev && a->next == b->next;
}
int lru_slot_compare(const struct lru_slot *a, const struct lru_slot *b) {
    int order = prepared_cache_key_compare(&a->key, &b->key);
    if (!order) order = (!a->core || !b->core ? !!a->core - !!b->core : prepared_core_compare(a->core, b->core));
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (a->prev > b->prev) - (a->prev < b->prev);
    return order ? order : (a->next > b->next) - (a->next < b->next);
}
struct lru_slot_list lru_slot_list_clone(struct lru_slot_list x) {
    struct lru_slot_list copy = COPY(x);
    EACH (item, copy) *item = lru_slot_clone(item);
    return copy;
}
bool lru_slot_list_equal(struct lru_slot_list a, struct lru_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lru_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lru_slot_list_compare(struct lru_slot_list a, struct lru_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lru_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct prepared_core_cache prepared_core_cache_clone(const struct prepared_core_cache *x) {
    struct prepared_core_cache copy = *x;
    copy.index = node_key_u32_pair_size_map_clone(copy.index);
    copy.slots = lru_slot_list_clone(copy.slots);
    copy.extra_runs = node_key_u32_pair_set_clone(copy.extra_runs);
    return copy;
}
bool prepared_core_cache_equal(const struct prepared_core_cache *a, const struct prepared_core_cache *b) {
    return node_key_u32_pair_size_map_equal(a->index, b->index) && lru_slot_list_equal(a->slots, b->slots) && a->head == b->head && a->tail == b->tail && a->bytes == b->bytes && a->max_bytes == b->max_bytes && node_key_u32_pair_set_equal(a->extra_runs, b->extra_runs);
}
int prepared_core_cache_compare(const struct prepared_core_cache *a, const struct prepared_core_cache *b) {
    int order = node_key_u32_pair_size_map_compare(a->index, b->index);
    if (!order) order = lru_slot_list_compare(a->slots, b->slots);
    if (!order) order = (a->head > b->head) - (a->head < b->head);
    if (!order) order = (a->tail > b->tail) - (a->tail < b->tail);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (a->max_bytes > b->max_bytes) - (a->max_bytes < b->max_bytes);
    return order ? order : node_key_u32_pair_set_compare(a->extra_runs, b->extra_runs);
}
struct block_rule block_rule_clone(struct block_rule x) {
    return x;
}
bool block_rule_equal(struct block_rule a, struct block_rule b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case BLOCK_RULE_PLACE:
        return a.place == b.place;
    default:
        return true;
    }
}
int block_rule_compare(struct block_rule a, struct block_rule b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case BLOCK_RULE_PLACE: {
        return (a.place > b.place) - (a.place < b.place);
    }
    default:
        return 0;
    }
}
struct layout_block_phase layout_block_phase_clone(const struct layout_block_phase *x) {
    return *x;
}
bool layout_block_phase_equal(const struct layout_block_phase *a, const struct layout_block_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_BLOCK_PHASE_INTRINSIC:
        return node_key_equal(a->intrinsic, b->intrinsic);
    default:
        return true;
    }
}
int layout_block_phase_compare(const struct layout_block_phase *a, const struct layout_block_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_BLOCK_PHASE_INTRINSIC: {
        return node_key_compare(a->intrinsic, b->intrinsic);
    }
    default:
        return 0;
    }
}
struct flow_child flow_child_clone(const struct flow_child *x) {
    return *x;
}
bool flow_child_equal(const struct flow_child *a, const struct flow_child *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FLOW_CHILD_BOX:
        return node_key_equal(a->box, b->box);
    case FLOW_CHILD_TEXT:
        return node_key_equal(a->text, b->text);
    default:
        return true;
    }
}
int flow_child_compare(const struct flow_child *a, const struct flow_child *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FLOW_CHILD_BOX: {
        return node_key_compare(a->box, b->box);
    }
    case FLOW_CHILD_TEXT: {
        return node_key_compare(a->text, b->text);
    }
    default:
        return 0;
    }
}
struct bubble bubble_clone(const struct bubble *x) {
    return *x;
}
bool bubble_equal(const struct bubble *a, const struct bubble *b) {
    return fragment_id_equal(a->fragment, b->fragment) && layout_point_equal(a->offset, b->offset) && a->index == b->index;
}
int bubble_compare(const struct bubble *a, const struct bubble *b) {
    int order = fragment_id_compare(a->fragment, b->fragment);
    if (!order) order = layout_point_compare(a->offset, b->offset);
    return order ? order : (a->index > b->index) - (a->index < b->index);
}
struct measured_block_frame measured_block_frame_clone(const struct measured_block_frame *x) {
    struct measured_block_frame copy = *x;
    copy.child = copy.child ? BOX(layout_block_flow_child_clone(copy.child)) : nullptr;
    copy.arena = fragment_arena_option_clone(copy.arena);
    copy.children = child_list_clone(&copy.children);
    copy.extras = copy.extras ? BOX(block_extras_clone(copy.extras)) : nullptr;
    return copy;
}
bool measured_block_frame_equal(const struct measured_block_frame *a, const struct measured_block_frame *b) {
    return a->shape_bands == b->shape_bands && any_equal(a->held, b->held) && a->inline_ == b->inline_ && a->follows == b->follows && a->font_services == b->font_services && a->kind == b->kind && constraint_space_equal(&a->space, &b->space) && geometry_metrics_equal(&a->metrics, &b->metrics) && layout_block_phase_equal(&a->phase, &b->phase) && a->index == b->index && a->inline_run_index == b->inline_run_index && a->after_block == b->after_block && (a->child == b->child || (a->child && b->child && layout_block_flow_child_equal(a->child, b->child))) && a->paragraph == b->paragraph && (a->justify == b->justify || (a->justify && b->justify && flow_alignment_equal(a->justify, b->justify))) && a->quirks_percentage_heights == b->quirks_percentage_heights && fragment_arena_option_equal(a->arena, b->arena) && child_list_equal(&a->children, &b->children) && (a->extras == b->extras || (a->extras && b->extras && block_extras_equal(a->extras, b->extras))) && layout_sum_equal(a->cursor, b->cursor) && margin_strut_equal(a->leading, b->leading) && layout_unit_equal(a->resolved_leading, b->resolved_leading) && margin_strut_equal(a->pending, b->pending) && a->cleared_end_margin == b->cleared_end_margin && a->adjoins == b->adjoins && a->separate == b->separate && a->has_content == b->has_content && a->preceding_block == b->preceding_block && a->own_text == b->own_text && layout_unit_equal(a->width, b->width) && layout_unit_equal(a->height, b->height) && baselines_equal(a->baselines, b->baselines) && min_max_sizes_equal(a->intrinsics, b->intrinsics) && layout_unit_x2_equal(&a->float_run, &b->float_run) && layout_unit_equal(a->float_run_peak, b->float_run_peak) && a->lines == b->lines && layout_rect_equal(a->overflow, b->overflow) && a->measured == b->measured && a->independent == b->independent;
}
int measured_block_frame_compare(const struct measured_block_frame *a, const struct measured_block_frame *b) {
    int order = 0;
    if (!order) order = any_compare(a->held, b->held);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = geometry_metrics_compare(&a->metrics, &b->metrics);
    if (!order) order = layout_block_phase_compare(&a->phase, &b->phase);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->inline_run_index > b->inline_run_index) - (a->inline_run_index < b->inline_run_index);
    if (!order) order = (a->after_block > b->after_block) - (a->after_block < b->after_block);
    if (!order) order = (!a->child || !b->child ? !!a->child - !!b->child : layout_block_flow_child_compare(a->child, b->child));
    if (!order) order = 0;
    if (!order) order = (!a->justify || !b->justify ? !!a->justify - !!b->justify : flow_alignment_compare(a->justify, b->justify));
    if (!order) order = (a->quirks_percentage_heights > b->quirks_percentage_heights) - (a->quirks_percentage_heights < b->quirks_percentage_heights);
    if (!order) order = fragment_arena_option_compare(a->arena, b->arena);
    if (!order) order = child_list_compare(&a->children, &b->children);
    if (!order) order = (!a->extras || !b->extras ? !!a->extras - !!b->extras : block_extras_compare(a->extras, b->extras));
    if (!order) order = layout_sum_compare(a->cursor, b->cursor);
    if (!order) order = margin_strut_compare(a->leading, b->leading);
    if (!order) order = layout_unit_compare(a->resolved_leading, b->resolved_leading);
    if (!order) order = margin_strut_compare(a->pending, b->pending);
    if (!order) order = (a->cleared_end_margin > b->cleared_end_margin) - (a->cleared_end_margin < b->cleared_end_margin);
    if (!order) order = (a->adjoins > b->adjoins) - (a->adjoins < b->adjoins);
    if (!order) order = (a->separate > b->separate) - (a->separate < b->separate);
    if (!order) order = (a->has_content > b->has_content) - (a->has_content < b->has_content);
    if (!order) order = (a->preceding_block > b->preceding_block) - (a->preceding_block < b->preceding_block);
    if (!order) order = (a->own_text > b->own_text) - (a->own_text < b->own_text);
    if (!order) order = layout_unit_compare(a->width, b->width);
    if (!order) order = layout_unit_compare(a->height, b->height);
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    if (!order) order = min_max_sizes_compare(a->intrinsics, b->intrinsics);
    if (!order) order = layout_unit_x2_compare(&a->float_run, &b->float_run);
    if (!order) order = layout_unit_compare(a->float_run_peak, b->float_run_peak);
    if (!order) order = 0;
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    if (!order) order = (a->measured > b->measured) - (a->measured < b->measured);
    return order ? order : (a->independent > b->independent) - (a->independent < b->independent);
}
struct measured_block_frame measured_block_frame_default(void) {
    return (struct measured_block_frame){.space = constraint_space_default(), .children = child_list_default()};
}
struct block_frame block_frame_clone(const struct block_frame *x) {
    struct block_frame copy = *x;
    copy.flow = measured_block_frame_clone(&copy.flow);
    copy.text_checkpoint = copy.text_checkpoint ? BOX(text_scan_clone(copy.text_checkpoint)) : nullptr;
    return copy;
}
bool block_frame_equal(const struct block_frame *a, const struct block_frame *b) {
    return measured_block_frame_equal(&a->flow, &b->flow) && (a->text_checkpoint == b->text_checkpoint || (a->text_checkpoint && b->text_checkpoint && text_scan_equal(a->text_checkpoint, b->text_checkpoint)));
}
int block_frame_compare(const struct block_frame *a, const struct block_frame *b) {
    int order = measured_block_frame_compare(&a->flow, &b->flow);
    return order ? order : (!a->text_checkpoint || !b->text_checkpoint ? !!a->text_checkpoint - !!b->text_checkpoint : text_scan_compare(a->text_checkpoint, b->text_checkpoint));
}
struct bubble_list bubble_list_clone(struct bubble_list x) {
    struct bubble_list copy = COPY(x);
    return copy;
}
bool bubble_list_equal(struct bubble_list a, struct bubble_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bubble_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bubble_list_compare(struct bubble_list a, struct bubble_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bubble_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct block_extras block_extras_clone(const struct block_extras *x) {
    struct block_extras copy = *x;
    copy.walk = node_key_size_pair_list_clone(copy.walk);
    copy.refs = fragment_id_list_clone(copy.refs);
    copy.rects = exclusion_rect_list_clone(copy.rects);
    copy.float_index = copy.float_index ? BOX(float_index_clone(copy.float_index)) : nullptr;
    copy.pending_oof = out_of_flow_list_clone(copy.pending_oof);
    copy.exported = out_of_flow_list_clone(copy.exported);
    copy.position = copy.position ? BOX(*copy.position) : nullptr;
    copy.bubbles = bubble_list_clone(copy.bubbles);
    return copy;
}
bool block_extras_equal(const struct block_extras *a, const struct block_extras *b) {
    return node_key_size_pair_list_equal(a->walk, b->walk) && fragment_id_list_equal(a->refs, b->refs) && fragment_id_option_equal(a->root, b->root) && exclusion_space_id_option_equal(a->owned_exclusions, b->owned_exclusions) && a->dirty_exclusions == b->dirty_exclusions && exclusion_rect_list_equal(a->rects, b->rects) && (a->float_index == b->float_index || (a->float_index && b->float_index && float_index_equal(a->float_index, b->float_index))) && layout_unit_option_equal(a->bands_from, b->bands_from) && out_of_flow_list_equal(a->pending_oof, b->pending_oof) && out_of_flow_list_equal(a->exported, b->exported) && (a->position == b->position || (a->position && b->position && positioned_box_equal(a->position, b->position))) && bubble_list_equal(a->bubbles, b->bubbles) && layout_unit_equal(a->float_bottom, b->float_bottom) && layout_unit_option_equal(a->float_top, b->float_top) && a->adjoining_floats == b->adjoining_floats && layout_unit_option_x2_equal(&a->clear_bottom, &b->clear_bottom) && content_alignment_alignment_equal(&a->alignment, &b->alignment) && scroll_content_option_equal(a->scroll_content, b->scroll_content) && a->shared_chunks == b->shared_chunks && a->resume == b->resume;
}
int block_extras_compare(const struct block_extras *a, const struct block_extras *b) {
    int order = node_key_size_pair_list_compare(a->walk, b->walk);
    if (!order) order = fragment_id_list_compare(a->refs, b->refs);
    if (!order) order = fragment_id_option_compare(a->root, b->root);
    if (!order) order = exclusion_space_id_option_compare(a->owned_exclusions, b->owned_exclusions);
    if (!order) order = (a->dirty_exclusions > b->dirty_exclusions) - (a->dirty_exclusions < b->dirty_exclusions);
    if (!order) order = exclusion_rect_list_compare(a->rects, b->rects);
    if (!order) order = (!a->float_index || !b->float_index ? !!a->float_index - !!b->float_index : float_index_compare(a->float_index, b->float_index));
    if (!order) order = layout_unit_option_compare(a->bands_from, b->bands_from);
    if (!order) order = out_of_flow_list_compare(a->pending_oof, b->pending_oof);
    if (!order) order = out_of_flow_list_compare(a->exported, b->exported);
    if (!order) order = (!a->position || !b->position ? !!a->position - !!b->position : positioned_box_compare(a->position, b->position));
    if (!order) order = bubble_list_compare(a->bubbles, b->bubbles);
    if (!order) order = layout_unit_compare(a->float_bottom, b->float_bottom);
    if (!order) order = layout_unit_option_compare(a->float_top, b->float_top);
    if (!order) order = (a->adjoining_floats > b->adjoining_floats) - (a->adjoining_floats < b->adjoining_floats);
    if (!order) order = layout_unit_option_x2_compare(&a->clear_bottom, &b->clear_bottom);
    if (!order) order = content_alignment_alignment_compare(&a->alignment, &b->alignment);
    if (!order) order = scroll_content_option_compare(a->scroll_content, b->scroll_content);
    if (!order) order = (a->shared_chunks > b->shared_chunks) - (a->shared_chunks < b->shared_chunks);
    return order ? order : 0;
}
struct line_output_pending line_output_pending_clone(const struct line_output_pending *x) {
    struct line_output_pending copy = *x;
    copy.full = line_record_list_list_clone(copy.full);
    copy.last = line_record_list_clone(copy.last);
    copy.lookup = line_intern_option_clone(copy.lookup);
    return copy;
}
bool line_output_pending_equal(const struct line_output_pending *a, const struct line_output_pending *b) {
    return line_record_list_list_equal(a->full, b->full) && line_record_list_equal(a->last, b->last) && lines_hash_equal(&a->hash, &b->hash) && a->gather == b->gather && line_intern_option_equal(a->lookup, b->lookup);
}
int line_output_pending_compare(const struct line_output_pending *a, const struct line_output_pending *b) {
    int order = line_record_list_list_compare(a->full, b->full);
    if (!order) order = line_record_list_compare(a->last, b->last);
    if (!order) order = lines_hash_compare(&a->hash, &b->hash);
    if (!order) order = 0;
    return order ? order : line_intern_option_compare(a->lookup, b->lookup);
}
struct line_output_pending line_output_pending_default(void) {
    return (struct line_output_pending){.hash = lines_hash_default()};
}
struct logical_margins logical_margins_clone(struct logical_margins x) {
    return x;
}
bool logical_margins_equal(struct logical_margins a, struct logical_margins b) {
    return layout_unit_equal(a.inline_low, b.inline_low) && layout_unit_equal(a.inline_high, b.inline_high) && layout_unit_equal(a.block_start, b.block_start) && layout_unit_equal(a.block_end, b.block_end);
}
int logical_margins_compare(struct logical_margins a, struct logical_margins b) {
    int order = layout_unit_compare(a.inline_low, b.inline_low);
    if (!order) order = layout_unit_compare(a.inline_high, b.inline_high);
    if (!order) order = layout_unit_compare(a.block_start, b.block_start);
    return order ? order : layout_unit_compare(a.block_end, b.block_end);
}
struct look_ahead look_ahead_clone(const struct look_ahead *x) {
    struct look_ahead copy = *x;
    copy.entered = node_key_size_pair_list_clone(copy.entered);
    copy.passed = node_key_size_pair_list_clone(copy.passed);
    copy.text_scan = text_scan_clone(&copy.text_scan);
    return copy;
}
bool look_ahead_equal(const struct look_ahead *a, const struct look_ahead *b) {
    return node_key_size_pair_list_equal(a->entered, b->entered) && a->level == b->level && a->at == b->at && a->next_only == b->next_only && node_key_equal(a->parent, b->parent) && node_key_size_pair_list_equal(a->passed, b->passed) && a->met == b->met && bool_option_equal(a->found, b->found) && text_scan_equal(&a->text_scan, &b->text_scan);
}
int look_ahead_compare(const struct look_ahead *a, const struct look_ahead *b) {
    int order = node_key_size_pair_list_compare(a->entered, b->entered);
    if (!order) order = (a->level > b->level) - (a->level < b->level);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->next_only > b->next_only) - (a->next_only < b->next_only);
    if (!order) order = node_key_compare(a->parent, b->parent);
    if (!order) order = node_key_size_pair_list_compare(a->passed, b->passed);
    if (!order) order = (a->met > b->met) - (a->met < b->met);
    if (!order) order = bool_option_compare(a->found, b->found);
    return order ? order : text_scan_compare(&a->text_scan, &b->text_scan);
}
struct positioned_box positioned_box_clone(const struct positioned_box *x) {
    return *x;
}
bool positioned_box_equal(const struct positioned_box *a, const struct positioned_box *b) {
    return out_of_flow_equal(&a->entry, &b->entry) && a->solver == b->solver && positioned_fit_equal(&a->fit, &b->fit) && layout_unit_option_x4_equal(&a->insets, &b->insets) && layout_sides_equal(a->margin, b->margin) && positioning_container_equal(&a->containing, &b->containing) && a->started == b->started;
}
int positioned_box_compare(const struct positioned_box *a, const struct positioned_box *b) {
    int order = out_of_flow_compare(&a->entry, &b->entry);
    if (!order) order = (a->solver > b->solver) - (a->solver < b->solver);
    if (!order) order = positioned_fit_compare(&a->fit, &b->fit);
    if (!order) order = layout_unit_option_x4_compare(&a->insets, &b->insets);
    if (!order) order = layout_sides_compare(a->margin, b->margin);
    if (!order) order = positioning_container_compare(&a->containing, &b->containing);
    return order ? order : (a->started > b->started) - (a->started < b->started);
}
struct positioned_step positioned_step_clone(const struct positioned_step *x) {
    return *x;
}
bool positioned_step_equal(const struct positioned_step *a, const struct positioned_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case POSITIONED_STEP_ASK:
        return job_question_equal(&a->ask, &b->ask);
    case POSITIONED_STEP_PLACE:
        return fragment_id_equal(a->place.first, b->place.first) && layout_point_equal(a->place.second, b->place.second);
    default:
        return true;
    }
}
int positioned_step_compare(const struct positioned_step *a, const struct positioned_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case POSITIONED_STEP_ASK: {
        return job_question_compare(&a->ask, &b->ask);
    }
    case POSITIONED_STEP_PLACE: {
        int order = fragment_id_compare(a->place.first, b->place.first);
        return order ? order : layout_point_compare(a->place.second, b->place.second);
    }
    default:
        return 0;
    }
}
struct resume_step resume_step_clone(const struct resume_step *x) {
    struct resume_step copy = *x;
    switch (copy.kind) {
    case RESUME_STEP_DONE:
        copy.done.first = child_list_clone(&copy.done.first);
        break;
    default:
        break;
    }
    return copy;
}
bool resume_step_equal(const struct resume_step *a, const struct resume_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RESUME_STEP_ASK:
        return job_question_equal(&a->ask, &b->ask);
    case RESUME_STEP_DONE:
        return child_list_equal(&a->done.first, &b->done.first) && layout_unit_equal(a->done.second, b->done.second) && baselines_equal(a->done.third, b->done.third);
    case RESUME_STEP_ERROR:
        return a->error == b->error;
    default:
        return true;
    }
}
int resume_step_compare(const struct resume_step *a, const struct resume_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RESUME_STEP_ASK: {
        return job_question_compare(&a->ask, &b->ask);
    }
    case RESUME_STEP_DONE: {
        int order = child_list_compare(&a->done.first, &b->done.first);
        if (!order) order = layout_unit_compare(a->done.second, b->done.second);
        return order ? order : baselines_compare(a->done.third, b->done.third);
    }
    case RESUME_STEP_ERROR: {
        return (a->error > b->error) - (a->error < b->error);
    }
    default:
        return 0;
    }
}
struct asking_child asking_child_clone(const struct asking_child *x) {
    return *x;
}
bool asking_child_equal(const struct asking_child *a, const struct asking_child *b) {
    return node_key_equal(a->node, b->node) && layout_sides_equal(a->m, b->m) && margin_strut_equal(a->strut, b->strut) && a->bfc == b->bfc && layout_unit_equal(a->base, b->base);
}
int asking_child_compare(const struct asking_child *a, const struct asking_child *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = layout_sides_compare(a->m, b->m);
    if (!order) order = margin_strut_compare(a->strut, b->strut);
    if (!order) order = (a->bfc > b->bfc) - (a->bfc < b->bfc);
    return order ? order : layout_unit_compare(a->base, b->base);
}
struct asking_child_option asking_child_option_clone(struct asking_child_option x) {
    return x;
}
bool asking_child_option_equal(struct asking_child_option a, struct asking_child_option b) {
    return a.some == b.some && (!a.some || asking_child_equal(&a.value, &b.value));
}
int asking_child_option_compare(struct asking_child_option a, struct asking_child_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return asking_child_compare(&a.value, &b.value);
}
struct layout_block_resume_resume layout_block_resume_resume_clone(const struct layout_block_resume_resume *x) {
    struct layout_block_resume_resume copy = *x;
    copy.list = child_list_clone(&copy.list);
    return copy;
}
bool layout_block_resume_resume_equal(const struct layout_block_resume_resume *a, const struct layout_block_resume_resume *b) {
    return child_list_equal(&a->list, &b->list) && a->end == b->end && a->same_len == b->same_len && a->index == b->index && layout_sum_equal(a->cursor, b->cursor) && margin_strut_equal(a->pending, b->pending) && asking_child_option_equal(a->asking, b->asking);
}
int layout_block_resume_resume_compare(const struct layout_block_resume_resume *a, const struct layout_block_resume_resume *b) {
    int order = child_list_compare(&a->list, &b->list);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->same_len > b->same_len) - (a->same_len < b->same_len);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = layout_sum_compare(a->cursor, b->cursor);
    if (!order) order = margin_strut_compare(a->pending, b->pending);
    return order ? order : asking_child_option_compare(a->asking, b->asking);
}
struct preparation_reply preparation_reply_clone(const struct preparation_reply *x) {
    struct preparation_reply copy = *x;
    copy.releases = fragment_arena_clone(&copy.releases);
    copy.outgoing = node_key_shape_input_pair_list_clone(copy.outgoing);
    copy.answers = shaped_run_shared_shape_failure_result_list_clone(copy.answers);
    return copy;
}
bool preparation_reply_equal(const struct preparation_reply *a, const struct preparation_reply *b) {
    return node_key_equal(a->node, b->node) && fragment_arena_equal(&a->releases, &b->releases) && node_key_shape_input_pair_list_equal(a->outgoing, b->outgoing) && a->posted == b->posted && shaped_run_shared_shape_failure_result_list_equal(a->answers, b->answers);
}
int preparation_reply_compare(const struct preparation_reply *a, const struct preparation_reply *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = fragment_arena_compare(&a->releases, &b->releases);
    if (!order) order = node_key_shape_input_pair_list_compare(a->outgoing, b->outgoing);
    if (!order) order = (a->posted > b->posted) - (a->posted < b->posted);
    return order ? order : shaped_run_shared_shape_failure_result_list_compare(a->answers, b->answers);
}
struct copying copying_clone(const struct copying *x) {
    struct copying copy = *x;
    copy.input = shape_input_clone(&copy.input);
    copy.from = SHARE(copy.from);
    copy.glyphs = glyph_list_clone(copy.glyphs);
    copy.flags = bool_list_option_x2_clone(&copy.flags);
    return copy;
}
bool copying_equal(const struct copying *a, const struct copying *b) {
    return shape_input_equal(&a->input, &b->input) && (a->from == b->from || (a->from && b->from && shaped_run_equal(a->from, b->from))) && glyph_list_equal(a->glyphs, b->glyphs) && bool_list_option_x2_equal(&a->flags, &b->flags);
}
int copying_compare(const struct copying *a, const struct copying *b) {
    int order = shape_input_compare(&a->input, &b->input);
    if (!order) order = (!a->from || !b->from ? !!a->from - !!b->from : shaped_run_compare(a->from, b->from));
    if (!order) order = glyph_list_compare(a->glyphs, b->glyphs);
    return order ? order : bool_list_option_x2_compare(&a->flags, &b->flags);
}
struct shaped_run_builder shaped_run_builder_clone(const struct shaped_run_builder *x) {
    struct shaped_run_builder copy = *x;
    copy.glyphs = glyph_list_clone(copy.glyphs);
    copy.flags = bool_list_x2_clone(&copy.flags);
    return copy;
}
bool shaped_run_builder_equal(const struct shaped_run_builder *a, const struct shaped_run_builder *b) {
    return glyph_list_equal(a->glyphs, b->glyphs) && bool_list_x2_equal(&a->flags, &b->flags);
}
int shaped_run_builder_compare(const struct shaped_run_builder *a, const struct shaped_run_builder *b) {
    int order = glyph_list_compare(a->glyphs, b->glyphs);
    return order ? order : bool_list_x2_compare(&a->flags, &b->flags);
}
struct shaped_run_builder_option shaped_run_builder_option_clone(struct shaped_run_builder_option x) {
    struct shaped_run_builder_option copy = x;
    if (copy.some) copy.value = shaped_run_builder_clone(&copy.value);
    return copy;
}
bool shaped_run_builder_option_equal(struct shaped_run_builder_option a, struct shaped_run_builder_option b) {
    return a.some == b.some && (!a.some || shaped_run_builder_equal(&a.value, &b.value));
}
int shaped_run_builder_option_compare(struct shaped_run_builder_option a, struct shaped_run_builder_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shaped_run_builder_compare(&a.value, &b.value);
}
struct failed_run failed_run_clone(const struct failed_run *x) {
    struct failed_run copy = *x;
    copy.input = shape_input_clone(&copy.input);
    copy.result = shaped_run_builder_option_clone(copy.result);
    return copy;
}
bool failed_run_equal(const struct failed_run *a, const struct failed_run *b) {
    return shape_input_equal(&a->input, &b->input) && deterministic_shaper_equal(&a->shaper, &b->shaper) && a->at == b->at && a->count == b->count && shaped_run_builder_option_equal(a->result, b->result);
}
int failed_run_compare(const struct failed_run *a, const struct failed_run *b) {
    int order = shape_input_compare(&a->input, &b->input);
    if (!order) order = deterministic_shaper_compare(&a->shaper, &b->shaper);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    return order ? order : shaped_run_builder_option_compare(a->result, b->result);
}
struct prepared_prepared_batch_shaper_pair prepared_prepared_batch_shaper_pair_clone(const struct prepared_prepared_batch_shaper_pair *x) {
    struct prepared_prepared_batch_shaper_pair copy = *x;
    copy.first = prepared_prepared_clone(&copy.first);
    copy.second = batch_shaper_clone(&copy.second);
    return copy;
}
bool prepared_prepared_batch_shaper_pair_equal(const struct prepared_prepared_batch_shaper_pair *a, const struct prepared_prepared_batch_shaper_pair *b) {
    return prepared_prepared_equal(&a->first, &b->first) && batch_shaper_equal(&a->second, &b->second);
}
int prepared_prepared_batch_shaper_pair_compare(const struct prepared_prepared_batch_shaper_pair *a, const struct prepared_prepared_batch_shaper_pair *b) {
    int order = prepared_prepared_compare(&a->first, &b->first);
    return order ? order : batch_shaper_compare(&a->second, &b->second);
}
struct prepared_prepared_batch_shaper_pair_layout_refusal_result prepared_prepared_batch_shaper_pair_layout_refusal_result_clone(const struct prepared_prepared_batch_shaper_pair_layout_refusal_result *x) {
    struct prepared_prepared_batch_shaper_pair_layout_refusal_result copy = *x;
    if (copy.ok) copy.value = prepared_prepared_batch_shaper_pair_clone(&copy.value);
    return copy;
}
bool prepared_prepared_batch_shaper_pair_layout_refusal_result_equal(const struct prepared_prepared_batch_shaper_pair_layout_refusal_result *a, const struct prepared_prepared_batch_shaper_pair_layout_refusal_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? prepared_prepared_batch_shaper_pair_equal(&a->value, &b->value) : layout_refusal_equal(a->error, b->error);
}
int prepared_prepared_batch_shaper_pair_layout_refusal_result_compare(const struct prepared_prepared_batch_shaper_pair_layout_refusal_result *a, const struct prepared_prepared_batch_shaper_pair_layout_refusal_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? prepared_prepared_batch_shaper_pair_compare(&a->value, &b->value) : layout_refusal_compare(a->error, b->error);
}
struct preparation_batch_shaper preparation_batch_shaper_clone(const struct preparation_batch_shaper *x) {
    struct preparation_batch_shaper copy = *x;
    copy.task = prepared_prepared_batch_shaper_pair_layout_refusal_result_clone(&copy.task);
    return copy;
}
bool preparation_batch_shaper_equal(const struct preparation_batch_shaper *a, const struct preparation_batch_shaper *b) {
    return prepared_prepared_batch_shaper_pair_layout_refusal_result_equal(&a->task, &b->task);
}
int preparation_batch_shaper_compare(const struct preparation_batch_shaper *a, const struct preparation_batch_shaper *b) {
    return prepared_prepared_batch_shaper_pair_layout_refusal_result_compare(&a->task, &b->task);
}
struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option prepared_prepared_batch_shaper_pair_layout_refusal_result_option_clone(struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option x) {
    struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option copy = x;
    if (copy.some) copy.value = prepared_prepared_batch_shaper_pair_layout_refusal_result_clone(&copy.value);
    return copy;
}
bool prepared_prepared_batch_shaper_pair_layout_refusal_result_option_equal(struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option a, struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option b) {
    return a.some == b.some && (!a.some || prepared_prepared_batch_shaper_pair_layout_refusal_result_equal(&a.value, &b.value));
}
int prepared_prepared_batch_shaper_pair_layout_refusal_result_option_compare(struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option a, struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return prepared_prepared_batch_shaper_pair_layout_refusal_result_compare(&a.value, &b.value);
}
struct i64_i64_bands_edges_triple i64_i64_bands_edges_triple_clone(struct i64_i64_bands_edges_triple x) {
    return x;
}
bool i64_i64_bands_edges_triple_equal(struct i64_i64_bands_edges_triple a, struct i64_i64_bands_edges_triple b) {
    return a.first == b.first && a.second == b.second && bands_edges_equal(a.third, b.third);
}
int i64_i64_bands_edges_triple_compare(struct i64_i64_bands_edges_triple a, struct i64_i64_bands_edges_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : bands_edges_compare(a.third, b.third);
}
struct i64_i64_bands_edges_triple_option i64_i64_bands_edges_triple_option_clone(struct i64_i64_bands_edges_triple_option x) {
    return x;
}
bool i64_i64_bands_edges_triple_option_equal(struct i64_i64_bands_edges_triple_option a, struct i64_i64_bands_edges_triple_option b) {
    return a.some == b.some && (!a.some || i64_i64_bands_edges_triple_equal(a.value, b.value));
}
int i64_i64_bands_edges_triple_option_compare(struct i64_i64_bands_edges_triple_option a, struct i64_i64_bands_edges_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i64_i64_bands_edges_triple_compare(a.value, b.value);
}
struct self_position_bool_pair self_position_bool_pair_clone(struct self_position_bool_pair x) {
    return x;
}
bool self_position_bool_pair_equal(struct self_position_bool_pair a, struct self_position_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int self_position_bool_pair_compare(struct self_position_bool_pair a, struct self_position_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct self_position_bool_pair_option self_position_bool_pair_option_clone(struct self_position_bool_pair_option x) {
    return x;
}
bool self_position_bool_pair_option_equal(struct self_position_bool_pair_option a, struct self_position_bool_pair_option b) {
    return a.some == b.some && (!a.some || self_position_bool_pair_equal(a.value, b.value));
}
int self_position_bool_pair_option_compare(struct self_position_bool_pair_option a, struct self_position_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return self_position_bool_pair_compare(a.value, b.value);
}
struct preparation_batch_shaper_preparation_reply_shared_pair preparation_batch_shaper_preparation_reply_shared_pair_clone(const struct preparation_batch_shaper_preparation_reply_shared_pair *x) {
    struct preparation_batch_shaper_preparation_reply_shared_pair copy = *x;
    copy.first = preparation_batch_shaper_clone(&copy.first);
    copy.second = SHARE(copy.second);
    return copy;
}
bool preparation_batch_shaper_preparation_reply_shared_pair_equal(const struct preparation_batch_shaper_preparation_reply_shared_pair *a, const struct preparation_batch_shaper_preparation_reply_shared_pair *b) {
    return preparation_batch_shaper_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && preparation_reply_equal(a->second, b->second)));
}
int preparation_batch_shaper_preparation_reply_shared_pair_compare(const struct preparation_batch_shaper_preparation_reply_shared_pair *a, const struct preparation_batch_shaper_preparation_reply_shared_pair *b) {
    int order = preparation_batch_shaper_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : preparation_reply_compare(a->second, b->second));
}
struct bands_edges_list bands_edges_list_clone(struct bands_edges_list x) {
    struct bands_edges_list copy = COPY(x);
    return copy;
}
bool bands_edges_list_equal(struct bands_edges_list a, struct bands_edges_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bands_edges_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bands_edges_list_compare(struct bands_edges_list a, struct bands_edges_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bands_edges_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_block_resume_resume_option layout_block_resume_resume_option_clone(struct layout_block_resume_resume_option x) {
    struct layout_block_resume_resume_option copy = x;
    if (copy.some) copy.value = layout_block_resume_resume_clone(&copy.value);
    return copy;
}
bool layout_block_resume_resume_option_equal(struct layout_block_resume_resume_option a, struct layout_block_resume_resume_option b) {
    return a.some == b.some && (!a.some || layout_block_resume_resume_equal(&a.value, &b.value));
}
int layout_block_resume_resume_option_compare(struct layout_block_resume_resume_option a, struct layout_block_resume_resume_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_block_resume_resume_compare(&a.value, &b.value);
}
struct stage_option stage_option_clone(struct stage_option x) {
    return x;
}
bool stage_option_equal(struct stage_option a, struct stage_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stage_option_compare(struct stage_option a, struct stage_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct prepared_cache_key_option prepared_cache_key_option_clone(struct prepared_cache_key_option x) {
    return x;
}
bool prepared_cache_key_option_equal(struct prepared_cache_key_option a, struct prepared_cache_key_option b) {
    return a.some == b.some && (!a.some || prepared_cache_key_equal(&a.value, &b.value));
}
int prepared_cache_key_option_compare(struct prepared_cache_key_option a, struct prepared_cache_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return prepared_cache_key_compare(&a.value, &b.value);
}
struct bands_edges_option bands_edges_option_clone(struct bands_edges_option x) {
    return x;
}
bool bands_edges_option_equal(struct bands_edges_option a, struct bands_edges_option b) {
    return a.some == b.some && (!a.some || bands_edges_equal(a.value, b.value));
}
int bands_edges_option_compare(struct bands_edges_option a, struct bands_edges_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bands_edges_compare(a.value, b.value);
}
struct size_bands_edges_pair size_bands_edges_pair_clone(struct size_bands_edges_pair x) {
    return x;
}
bool size_bands_edges_pair_equal(struct size_bands_edges_pair a, struct size_bands_edges_pair b) {
    return a.first == b.first && bands_edges_equal(a.second, b.second);
}
int size_bands_edges_pair_compare(struct size_bands_edges_pair a, struct size_bands_edges_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : bands_edges_compare(a.second, b.second);
}
static void block_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool block_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool block_frame_as_solver_frame__prepare_for_pool(void *self);
static bool block_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option block_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool block_frame_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option block_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step block_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void block_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    block_frame_finished_children(self, arg1);
}

static bool block_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    return block_frame_resume(self, arg1);
}

static bool block_frame_as_solver_frame__prepare_for_pool(void *self) {
    return block_frame_prepare_for_pool(self);
}

static bool block_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    return block_frame_recycle(self, node, kind);
}

static struct frame_answer_layout_refusal_result_option block_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    return block_frame_try_answer_inline(self, kind, ctx, budget);
}

static bool block_frame_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    return block_frame_allows_cold_inline_dispatch(self);
}

static struct frame_answer_layout_refusal_result_option block_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    return block_frame_try_answer_cold_inline(self, kind, ctx, cold, budget);
}

static struct frame_step block_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return block_frame_step(self, ctx, budget);
}

struct solver_frame block_frame_as_solver_frame(const struct block_frame *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = block_frame_as_solver_frame__finished_children,
        .resume = block_frame_as_solver_frame__resume,
        .prepare_for_pool = block_frame_as_solver_frame__prepare_for_pool,
        .recycle = block_frame_as_solver_frame__recycle,
        .try_answer_inline = block_frame_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = block_frame_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = block_frame_as_solver_frame__try_answer_cold_inline,
        .step = block_frame_as_solver_frame__step,
    };
}

static void button_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool button_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool button_frame_as_solver_frame__prepare_for_pool(void *self);
static bool button_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option button_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool button_frame_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option button_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step button_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void button_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    (void)self;
    (void)arg1;
}

static bool button_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    (void)self;
    (void)arg1;
    return false;
}

static bool button_frame_as_solver_frame__prepare_for_pool(void *self) {
    (void)self;
    return false;
}

static bool button_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    (void)self;
    (void)node;
    (void)kind;
    return false;
}

static struct frame_answer_layout_refusal_result_option button_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static bool button_frame_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    (void)self;
    return false;
}

static struct frame_answer_layout_refusal_result_option button_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)cold;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static struct frame_step button_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return button_frame_step(self, ctx, budget);
}

struct solver_frame button_frame_as_solver_frame(const struct button_frame *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = button_frame_as_solver_frame__finished_children,
        .resume = button_frame_as_solver_frame__resume,
        .prepare_for_pool = button_frame_as_solver_frame__prepare_for_pool,
        .recycle = button_frame_as_solver_frame__recycle,
        .try_answer_inline = button_frame_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = button_frame_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = button_frame_as_solver_frame__try_answer_cold_inline,
        .step = button_frame_as_solver_frame__step,
    };
}

static void button_refused_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool button_refused_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool button_refused_as_solver_frame__prepare_for_pool(void *self);
static bool button_refused_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option button_refused_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool button_refused_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option button_refused_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step button_refused_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void button_refused_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    (void)self;
    (void)arg1;
}

static bool button_refused_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    (void)self;
    (void)arg1;
    return false;
}

static bool button_refused_as_solver_frame__prepare_for_pool(void *self) {
    (void)self;
    return false;
}

static bool button_refused_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    (void)self;
    (void)node;
    (void)kind;
    return false;
}

static struct frame_answer_layout_refusal_result_option button_refused_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static bool button_refused_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    (void)self;
    return false;
}

static struct frame_answer_layout_refusal_result_option button_refused_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)cold;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static struct frame_step button_refused_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return button_refused_step(self, ctx, budget);
}

struct solver_frame button_refused_as_solver_frame(const struct button_refused *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = button_refused_as_solver_frame__finished_children,
        .resume = button_refused_as_solver_frame__resume,
        .prepare_for_pool = button_refused_as_solver_frame__prepare_for_pool,
        .recycle = button_refused_as_solver_frame__recycle,
        .try_answer_inline = button_refused_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = button_refused_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = button_refused_as_solver_frame__try_answer_cold_inline,
        .step = button_refused_as_solver_frame__step,
    };
}

static void measured_block_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool measured_block_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool measured_block_frame_as_solver_frame__prepare_for_pool(void *self);
static bool measured_block_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option measured_block_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool measured_block_frame_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option measured_block_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step measured_block_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void measured_block_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    measured_block_frame_finished_children(self, arg1);
}

static bool measured_block_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    return measured_block_frame_resume(self, arg1);
}

static bool measured_block_frame_as_solver_frame__prepare_for_pool(void *self) {
    return measured_block_frame_prepare_for_pool(self);
}

static bool measured_block_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    return measured_block_frame_recycle(self, node, kind);
}

static struct frame_answer_layout_refusal_result_option measured_block_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    return measured_block_frame_try_answer_inline(self, kind, ctx, budget);
}

static bool measured_block_frame_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    return measured_block_frame_allows_cold_inline_dispatch(self);
}

static struct frame_answer_layout_refusal_result_option measured_block_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    return measured_block_frame_try_answer_cold_inline(self, kind, ctx, cold, budget);
}

static struct frame_step measured_block_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return measured_block_frame_step(self, ctx, budget);
}

struct solver_frame measured_block_frame_as_solver_frame(const struct measured_block_frame *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = measured_block_frame_as_solver_frame__finished_children,
        .resume = measured_block_frame_as_solver_frame__resume,
        .prepare_for_pool = measured_block_frame_as_solver_frame__prepare_for_pool,
        .recycle = measured_block_frame_as_solver_frame__recycle,
        .try_answer_inline = measured_block_frame_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = measured_block_frame_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = measured_block_frame_as_solver_frame__try_answer_cold_inline,
        .step = measured_block_frame_as_solver_frame__step,
    };
}

static struct any prepared_core_cache_as_inline_cache_table__as_any_mut(void *self);
static void prepared_core_cache_as_inline_cache_table__evict_node(void *self, struct node_key node, const struct fragment_arena *arena);
static void prepared_core_cache_as_inline_cache_table__close(void *self, const struct fragment_arena *arena);

static struct any prepared_core_cache_as_inline_cache_table__as_any_mut(void *self) {
    return prepared_core_cache_as_any_mut(self);
}

static void prepared_core_cache_as_inline_cache_table__evict_node(void *self, struct node_key node, const struct fragment_arena *arena) {
    prepared_core_cache_evict_node(self, node, arena);
}

static void prepared_core_cache_as_inline_cache_table__close(void *self, const struct fragment_arena *arena) {
    prepared_core_cache_close(self, arena);
}

struct inline_cache_table prepared_core_cache_as_inline_cache_table(const struct prepared_core_cache *self) {
    return (struct inline_cache_table){
        .self = (void *)self,
        .kind = ANY_PREPARED_CORE_CACHE,
        .as_any_mut = prepared_core_cache_as_inline_cache_table__as_any_mut,
        .evict_node = prepared_core_cache_as_inline_cache_table__evict_node,
        .close = prepared_core_cache_as_inline_cache_table__close,
    };
}

static void batch_shaper_as_collect_shapes__reserve(void *self, size_t runs);
static void batch_shaper_as_collect_shapes__collect(void *self, const struct shape_request *request);
static bool batch_shaper_as_collect_shapes__poll_batch(void *self);

static void batch_shaper_as_collect_shapes__reserve(void *self, size_t runs) {
    batch_shaper_reserve(self, runs);
}

static void batch_shaper_as_collect_shapes__collect(void *self, const struct shape_request *request) {
    batch_shaper_collect(self, request);
}

static bool batch_shaper_as_collect_shapes__poll_batch(void *self) {
    return batch_shaper_poll_batch(self);
}

struct collect_shapes batch_shaper_as_collect_shapes(const struct batch_shaper *self) {
    return (struct collect_shapes){
        .self = (void *)self,
        .reserve = batch_shaper_as_collect_shapes__reserve,
        .collect = batch_shaper_as_collect_shapes__collect,
        .poll_batch = batch_shaper_as_collect_shapes__poll_batch,
    };
}

static struct collect_shapes *batch_shaper_as_shaper__collector(void *self);
static struct shaped_run batch_shaper_as_shaper__shape(void *self, const struct shape_request *req);
static struct shaped_run_option batch_shaper_as_shaper__poll_shape(void *self, const struct shape_request *req);
static struct shape_paragraph_option_option batch_shaper_as_shaper__poll_text(void *self, const struct shape_paragraph *text);
static struct font_metrics batch_shaper_as_shaper__metrics(void *self, struct font_instance font);
static struct size_range_font_instance_pair_list batch_shaper_as_shaper__fallback(void *self, struct slice text, const struct style_font_style *style, struct lang lang);
static size_t batch_shaper_as_shaper__fallback_window_limit(void *self);
static bool batch_shaper_as_shaper__fallback_is_edit_local(void *self);
static struct size_range_font_instance_pair_list batch_shaper_as_shaper__fallback_window(void *self, struct slice text, struct size_range target, const struct style_font_style *style, struct lang lang);
static struct segmentation_option batch_shaper_as_shaper__word_boundaries(void *self, struct slice text, struct lang lang);
static struct lang batch_shaper_as_shaper__language(void *self, struct slice tag);
static struct shaper_capabilities batch_shaper_as_shaper__capabilities(void *self);

static struct collect_shapes *batch_shaper_as_shaper__collector(void *self) {
    return batch_shaper_collector(self);
}

static struct shaped_run batch_shaper_as_shaper__shape(void *self, const struct shape_request *req) {
    return batch_shaper_shape(self, req);
}

static struct shaped_run_option batch_shaper_as_shaper__poll_shape(void *self, const struct shape_request *req) {
    return batch_shaper_poll_shape(self, req);
}

static struct shape_paragraph_option_option batch_shaper_as_shaper__poll_text(void *self, const struct shape_paragraph *text) {
    return batch_shaper_poll_text(self, text);
}

static struct font_metrics batch_shaper_as_shaper__metrics(void *self, struct font_instance font) {
    return batch_shaper_metrics(self, font);
}

static struct size_range_font_instance_pair_list batch_shaper_as_shaper__fallback(void *self, struct slice text, const struct style_font_style *style, struct lang lang) {
    return batch_shaper_fallback(self, text, style, lang);
}

static size_t batch_shaper_as_shaper__fallback_window_limit(void *self) {
    return batch_shaper_fallback_window_limit(self);
}

static bool batch_shaper_as_shaper__fallback_is_edit_local(void *self) {
    return batch_shaper_fallback_is_edit_local(self);
}

static struct size_range_font_instance_pair_list batch_shaper_as_shaper__fallback_window(void *self, struct slice text, struct size_range target, const struct style_font_style *style, struct lang lang) {
    return batch_shaper_fallback_window(self, text, target, style, lang);
}

static struct segmentation_option batch_shaper_as_shaper__word_boundaries(void *self, struct slice text, struct lang lang) {
    return batch_shaper_word_boundaries(self, text, lang);
}

static struct lang batch_shaper_as_shaper__language(void *self, struct slice tag) {
    (void)self;
    (void)tag;
    return (struct lang){};
}

static struct shaper_capabilities batch_shaper_as_shaper__capabilities(void *self) {
    return batch_shaper_capabilities(self);
}

struct shaper batch_shaper_as_shaper(const struct batch_shaper *self) {
    return (struct shaper){
        .self = (void *)self,
        .collector = batch_shaper_as_shaper__collector,
        .shape = batch_shaper_as_shaper__shape,
        .poll_shape = batch_shaper_as_shaper__poll_shape,
        .poll_text = batch_shaper_as_shaper__poll_text,
        .metrics = batch_shaper_as_shaper__metrics,
        .fallback = batch_shaper_as_shaper__fallback,
        .fallback_window_limit = batch_shaper_as_shaper__fallback_window_limit,
        .fallback_is_edit_local = batch_shaper_as_shaper__fallback_is_edit_local,
        .fallback_window = batch_shaper_as_shaper__fallback_window,
        .word_boundaries = batch_shaper_as_shaper__word_boundaries,
        .language = batch_shaper_as_shaper__language,
        .capabilities = batch_shaper_as_shaper__capabilities,
    };
}

static struct inline_step clamped_paragraph_as_inline_phase__step(void *self, struct measured_block_frame *f, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *scan_context);

static struct inline_step clamped_paragraph_as_inline_phase__step(void *self, struct measured_block_frame *f, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *scan_context) {
    return clamped_paragraph_step(self, f, ctx, budget, scan, scan_context);
}

struct inline_phase clamped_paragraph_as_inline_phase(const struct clamped_paragraph *self) {
    return (struct inline_phase){
        .self = (void *)self,
        .step = clamped_paragraph_as_inline_phase__step,
    };
}

static struct inline_step inline_paragraph_as_inline_phase__step(void *self, struct measured_block_frame *f, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *scan_context);

static struct inline_step inline_paragraph_as_inline_phase__step(void *self, struct measured_block_frame *f, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *scan_context) {
    return inline_paragraph_inline_phase_step(self, f, ctx, budget, scan, scan_context);
}

struct inline_phase inline_paragraph_as_inline_phase(const struct inline_paragraph *self) {
    return (struct inline_phase){
        .self = (void *)self,
        .step = inline_paragraph_as_inline_phase__step,
    };
}

static void line_output_pending_as_pending_lines__push(void *self, struct line_record record);
static struct line_record *line_output_pending_as_pending_lines__last_mut(void *self);
static struct lines_id_option line_output_pending_as_pending_lines__publish(void *self, const struct fragment_arena *arena, struct job_budget *budget);
static bool line_output_pending_as_pending_lines__shift_one(void *self, size_t *line, size_t *coordinate, struct layout_unit dy);
static void line_output_pending_as_pending_lines__retire(void *self, const struct fragment_arena *arena);

static void line_output_pending_as_pending_lines__push(void *self, struct line_record record) {
    line_output_pending_push(self, record);
}

static struct line_record *line_output_pending_as_pending_lines__last_mut(void *self) {
    return line_output_pending_last_mut(self);
}

static struct lines_id_option line_output_pending_as_pending_lines__publish(void *self, const struct fragment_arena *arena, struct job_budget *budget) {
    return line_output_pending_publish(self, arena, budget);
}

static bool line_output_pending_as_pending_lines__shift_one(void *self, size_t *line, size_t *coordinate, struct layout_unit dy) {
    return line_output_pending_shift_one(self, line, coordinate, dy);
}

static void line_output_pending_as_pending_lines__retire(void *self, const struct fragment_arena *arena) {
    line_output_pending_retire(self, arena);
}

struct pending_lines line_output_pending_as_pending_lines(const struct line_output_pending *self) {
    return (struct pending_lines){
        .self = (void *)self,
        .push = line_output_pending_as_pending_lines__push,
        .last_mut = line_output_pending_as_pending_lines__last_mut,
        .publish = line_output_pending_as_pending_lines__publish,
        .shift_one = line_output_pending_as_pending_lines__shift_one,
        .retire = line_output_pending_as_pending_lines__retire,
    };
}

static struct resume_step layout_block_resume_resume_as_layout_block_resume_resuming__step(void *self, const struct step_context *ctx, const struct geometry_metrics *metrics, const struct constraint_space *space);
static struct resume_step layout_block_resume_resume_as_layout_block_resume_resuming__receive(void *self, const struct step_context *ctx, const struct geometry_metrics *metrics, struct fragment_id id);

static struct resume_step layout_block_resume_resume_as_layout_block_resume_resuming__step(void *self, const struct step_context *ctx, const struct geometry_metrics *metrics, const struct constraint_space *space) {
    return layout_block_resume_resume_step(self, ctx, metrics, space);
}

static struct resume_step layout_block_resume_resume_as_layout_block_resume_resuming__receive(void *self, const struct step_context *ctx, const struct geometry_metrics *metrics, struct fragment_id id) {
    return layout_block_resume_resume_receive(self, ctx, metrics, id);
}

struct layout_block_resume_resuming layout_block_resume_resume_as_layout_block_resume_resuming(const struct layout_block_resume_resume *self) {
    return (struct layout_block_resume_resuming){
        .self = (void *)self,
        .step = layout_block_resume_resume_as_layout_block_resume_resuming__step,
        .receive = layout_block_resume_resume_as_layout_block_resume_resuming__receive,
    };
}
