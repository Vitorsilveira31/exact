// Copies, equality and order of the types of layout-flex.h.
#include "layout-flex.h"

struct baseline_groups baseline_groups_clone(const struct baseline_groups *x) {
    return *x;
}
bool baseline_groups_equal(const struct baseline_groups *a, const struct baseline_groups *b) {
    return layout_unit_x2_option_x2_equal(&a->value, &b->value);
}
int baseline_groups_compare(const struct baseline_groups *a, const struct baseline_groups *b) {
    return layout_unit_x2_option_x2_compare(&a->value, &b->value);
}
struct packing packing_clone(struct packing x) {
    return x;
}
bool packing_equal(struct packing a, struct packing b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PACKING_CENTER:
        return a.center == b.center;
    case PACKING_BETWEEN:
        return a.between == b.between;
    case PACKING_AROUND:
        return a.around == b.around;
    case PACKING_EVENLY:
        return a.evenly == b.evenly;
    default:
        return true;
    }
}
int packing_compare(struct packing a, struct packing b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PACKING_CENTER: {
        return (a.center > b.center) - (a.center < b.center);
    }
    case PACKING_BETWEEN: {
        return (a.between > b.between) - (a.between < b.between);
    }
    case PACKING_AROUND: {
        return (a.around > b.around) - (a.around < b.around);
    }
    case PACKING_EVENLY: {
        return (a.evenly > b.evenly) - (a.evenly < b.evenly);
    }
    default:
        return 0;
    }
}
struct distribution_target distribution_target_clone(const struct distribution_target *x) {
    return *x;
}
bool distribution_target_equal(const struct distribution_target *a, const struct distribution_target *b) {
    return flex_item_equal(a->css, b->css) && layout_unit_equal(a->size, b->size) && a->frozen == b->frozen && a->weight == b->weight && a->through == b->through && a->violation == b->violation;
}
int distribution_target_compare(const struct distribution_target *a, const struct distribution_target *b) {
    int order = flex_item_compare(a->css, b->css);
    if (!order) order = layout_unit_compare(a->size, b->size);
    if (!order) order = (a->frozen > b->frozen) - (a->frozen < b->frozen);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->through > b->through) - (a->through < b->through);
    return order ? order : (a->violation > b->violation) - (a->violation < b->violation);
}
struct phase_shares phase_shares_clone(const struct phase_shares *x) {
    return *x;
}
bool phase_shares_equal(const struct phase_shares *a, const struct phase_shares *b) {
    return a->remaining == b->remaining;
}
int phase_shares_compare(const struct phase_shares *a, const struct phase_shares *b) {
    return (a->remaining > b->remaining) - (a->remaining < b->remaining);
}
struct distribution_pass distribution_pass_clone(struct distribution_pass x) {
    return x;
}
bool distribution_pass_equal(struct distribution_pass a, struct distribution_pass b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DISTRIBUTION_PASS_FREEZE:
        return a.freeze == b.freeze;
    default:
        return true;
    }
}
int distribution_pass_compare(struct distribution_pass a, struct distribution_pass b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DISTRIBUTION_PASS_FREEZE: {
        return (a.freeze > b.freeze) - (a.freeze < b.freeze);
    }
    default:
        return 0;
    }
}
struct distribution_resolution distribution_resolution_clone(const struct distribution_resolution *x) {
    return *x;
}
bool distribution_resolution_equal(const struct distribution_resolution *a, const struct distribution_resolution *b) {
    return a->index == b->index && distribution_pass_equal(a->pass, b->pass) && a->growing == b->growing && a->capacity == b->capacity && a->initial == b->initial && a->free == b->free && a->factors == b->factors && a->weights == b->weights && a->violations == b->violations && phase_shares_equal(&a->shares, &b->shares);
}
int distribution_resolution_compare(const struct distribution_resolution *a, const struct distribution_resolution *b) {
    int order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = distribution_pass_compare(a->pass, b->pass);
    if (!order) order = (a->growing > b->growing) - (a->growing < b->growing);
    if (!order) order = (a->capacity > b->capacity) - (a->capacity < b->capacity);
    if (!order) order = (a->initial > b->initial) - (a->initial < b->initial);
    if (!order) order = (a->free > b->free) - (a->free < b->free);
    if (!order) order = (a->factors > b->factors) - (a->factors < b->factors);
    if (!order) order = (a->weights > b->weights) - (a->weights < b->weights);
    if (!order) order = (a->violations > b->violations) - (a->violations < b->violations);
    return order ? order : phase_shares_compare(&a->shares, &b->shares);
}
struct fast_path_exit_reason fast_path_exit_reason_clone(struct fast_path_exit_reason x) {
    return x;
}
bool fast_path_exit_reason_equal(struct fast_path_exit_reason a, struct fast_path_exit_reason b) {
    return node_key_equal(a.node, b.node) && slice_equal(a.property, b.property);
}
int fast_path_exit_reason_compare(struct fast_path_exit_reason a, struct fast_path_exit_reason b) {
    int order = node_key_compare(a.node, b.node);
    return order ? order : slice_compare(a.property, b.property);
}
struct fast_path_exit_reason_option fast_path_exit_reason_option_clone(struct fast_path_exit_reason_option x) {
    return x;
}
bool fast_path_exit_reason_option_equal(struct fast_path_exit_reason_option a, struct fast_path_exit_reason_option b) {
    return a.some == b.some && (!a.some || fast_path_exit_reason_equal(a.value, b.value));
}
int fast_path_exit_reason_option_compare(struct fast_path_exit_reason_option a, struct fast_path_exit_reason_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fast_path_exit_reason_compare(a.value, b.value);
}
struct fast_path_admission fast_path_admission_clone(const struct fast_path_admission *x) {
    return *x;
}
bool fast_path_admission_equal(const struct fast_path_admission *a, const struct fast_path_admission *b) {
    return fast_path_exit_reason_option_equal(a->exit, b->exit) && a->grows == b->grows && node_key_equal(a->parent, b->parent) && node_key_option_equal(a->grow_node, b->grow_node);
}
int fast_path_admission_compare(const struct fast_path_admission *a, const struct fast_path_admission *b) {
    int order = fast_path_exit_reason_option_compare(a->exit, b->exit);
    if (!order) order = (a->grows > b->grows) - (a->grows < b->grows);
    if (!order) order = node_key_compare(a->parent, b->parent);
    return order ? order : node_key_option_compare(a->grow_node, b->grow_node);
}
struct bases bases_clone(const struct bases *x) {
    return *x;
}
bool bases_equal(const struct bases *a, const struct bases *b) {
    return a->growing_total == b->growing_total && a->grows == b->grows && node_key_option_equal(a->shrink, b->shrink);
}
int bases_compare(const struct bases *a, const struct bases *b) {
    int order = (a->growing_total > b->growing_total) - (a->growing_total < b->growing_total);
    if (!order) order = (a->grows > b->grows) - (a->grows < b->grows);
    return order ? order : node_key_option_compare(a->shrink, b->shrink);
}
struct fast_path_stack fast_path_stack_clone(const struct fast_path_stack *x) {
    return *x;
}
bool fast_path_stack_equal(const struct fast_path_stack *a, const struct fast_path_stack *b) {
    return a->index == b->index && phase_shares_equal(&a->shares, &b->shares);
}
int fast_path_stack_compare(const struct fast_path_stack *a, const struct fast_path_stack *b) {
    int order = (a->index > b->index) - (a->index < b->index);
    return order ? order : phase_shares_compare(&a->shares, &b->shares);
}
struct box_metrics box_metrics_clone(const struct box_metrics *x) {
    return *x;
}
bool box_metrics_equal(const struct box_metrics *a, const struct box_metrics *b) {
    return layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border) && layout_unit_x2_equal(&a->edges, &b->edges) && layout_unit_option_x2_equal(&a->size, &b->size) && layout_unit_x2_equal(&a->min, &b->min) && layout_unit_option_x2_equal(&a->max, &b->max) && ratio_aspect_ratio_option_equal(a->ratio, b->ratio) && layout_unit_x2_equal(&a->ratio_edges, &b->ratio_edges);
}
int box_metrics_compare(const struct box_metrics *a, const struct box_metrics *b) {
    int order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    if (!order) order = layout_unit_option_x2_compare(&a->size, &b->size);
    if (!order) order = layout_unit_x2_compare(&a->min, &b->min);
    if (!order) order = layout_unit_option_x2_compare(&a->max, &b->max);
    if (!order) order = ratio_aspect_ratio_option_compare(a->ratio, b->ratio);
    return order ? order : layout_unit_x2_compare(&a->ratio_edges, &b->ratio_edges);
}
struct container container_clone(const struct container *x) {
    return *x;
}
bool container_equal(const struct container *a, const struct container *b) {
    return box_metrics_equal(&a->metrics, &b->metrics) && content_block_limits_equal(a->content_limits, b->content_limits) && layout_unit_option_x2_equal(&a->inner, &b->inner) && layout_unit_option_equal(a->block_basis, b->block_basis) && bool_x2_equal(&a->definite, &b->definite) && layout_unit_option_equal(a->break_height, b->break_height) && layout_unit_option_equal(a->height_limit, b->height_limit) && size_option_equal(a->ratio_axis, b->ratio_axis) && a->main == b->main && bool_x2_equal(&a->reverse, &b->reverse) && bool_x2_equal(&a->flex_reverse, &b->flex_reverse) && layout_unit_x2_equal(&a->gap, &b->gap) && writing_equal(a->writing, b->writing) && a->text_orientation == b->text_orientation;
}
int container_compare(const struct container *a, const struct container *b) {
    int order = box_metrics_compare(&a->metrics, &b->metrics);
    if (!order) order = content_block_limits_compare(a->content_limits, b->content_limits);
    if (!order) order = layout_unit_option_x2_compare(&a->inner, &b->inner);
    if (!order) order = layout_unit_option_compare(a->block_basis, b->block_basis);
    if (!order) order = bool_x2_compare(&a->definite, &b->definite);
    if (!order) order = layout_unit_option_compare(a->break_height, b->break_height);
    if (!order) order = layout_unit_option_compare(a->height_limit, b->height_limit);
    if (!order) order = size_option_compare(a->ratio_axis, b->ratio_axis);
    if (!order) order = (a->main > b->main) - (a->main < b->main);
    if (!order) order = bool_x2_compare(&a->reverse, &b->reverse);
    if (!order) order = bool_x2_compare(&a->flex_reverse, &b->flex_reverse);
    if (!order) order = layout_unit_x2_compare(&a->gap, &b->gap);
    if (!order) order = writing_compare(a->writing, b->writing);
    return order ? order : (a->text_orientation > b->text_orientation) - (a->text_orientation < b->text_orientation);
}
struct source_order source_order_clone(const struct source_order *x) {
    struct source_order copy = *x;
    switch (copy.kind) {
    case SOURCE_ORDER_HEAP:
        copy.heap.items = node_key_list_clone(copy.heap.items);
        break;
    default:
        break;
    }
    return copy;
}
bool source_order_equal(const struct source_order *a, const struct source_order *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SOURCE_ORDER_INLINE:
        return node_key_x4_equal(&a->inline_.items, &b->inline_.items) && a->inline_.len == b->inline_.len && a->inline_.head == b->inline_.head;
    case SOURCE_ORDER_HEAP:
        return node_key_list_equal(a->heap.items, b->heap.items) && a->heap.head == b->heap.head;
    default:
        return true;
    }
}
int source_order_compare(const struct source_order *a, const struct source_order *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SOURCE_ORDER_INLINE: {
        int order = node_key_x4_compare(&a->inline_.items, &b->inline_.items);
        if (!order) order = (a->inline_.len > b->inline_.len) - (a->inline_.len < b->inline_.len);
        return order ? order : (a->inline_.head > b->inline_.head) - (a->inline_.head < b->inline_.head);
    }
    case SOURCE_ORDER_HEAP: {
        int order = node_key_list_compare(a->heap.items, b->heap.items);
        return order ? order : (a->heap.head > b->heap.head) - (a->heap.head < b->heap.head);
    }
    default:
        return 0;
    }
}
struct cross_limit cross_limit_clone(const struct cross_limit *x) {
    return *x;
}
bool cross_limit_equal(const struct cross_limit *a, const struct cross_limit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CROSS_LIMIT_RATIO_MAXIMUM:
        return layout_unit_equal(a->ratio_maximum, b->ratio_maximum);
    case CROSS_LIMIT_COLUMN_MINIMUM:
        return layout_unit_equal(a->column_minimum, b->column_minimum);
    default:
        return true;
    }
}
int cross_limit_compare(const struct cross_limit *a, const struct cross_limit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CROSS_LIMIT_RATIO_MAXIMUM: {
        return layout_unit_compare(a->ratio_maximum, b->ratio_maximum);
    }
    case CROSS_LIMIT_COLUMN_MINIMUM: {
        return layout_unit_compare(a->column_minimum, b->column_minimum);
    }
    default:
        return 0;
    }
}
struct item_item item_item_clone(const struct item_item *x) {
    return *x;
}
bool item_item_equal(const struct item_item *a, const struct item_item *b) {
    return node_key_equal(a->node, b->node) && a->mode == b->mode && box_metrics_equal(&a->metrics, &b->metrics) && flex_item_keywords_equal(a->keywords, b->keywords) && a->axis == b->axis && layout_unit_x4_equal(&a->margin, &b->margin) && bool_x4_equal(&a->auto_, &b->auto_) && a->align == b->align && a->stretch == b->stretch && a->stretch_bound == b->stretch_bound && a->quirks_bound == b->quirks_bound && a->single_line == b->single_line && a->ratio_inline_bounds == b->ratio_inline_bounds && a->unresolved_height == b->unresolved_height && a->needs_inline_fit == b->needs_inline_fit && layout_unit_option_equal(a->base, b->base) && a->basis_from_length == b->basis_from_length && a->basis_definite == b->basis_definite && layout_unit_option_equal(a->minimum, b->minimum) && a->deferred == b->deferred && a->max_content_only == b->max_content_only && layout_unit_option_equal(a->cross, b->cross) && layout_unit_option_equal(a->cross_size_suggestion, b->cross_size_suggestion) && cross_limit_equal(&a->cross_limit, &b->cross_limit) && layout_unit_equal(a->natural, b->natural) && a->natural_cross == b->natural_cross && a->relative == b->relative && a->clips_overflow == b->clips_overflow && fragment_id_option_equal(a->final_id, b->final_id);
}
int item_item_compare(const struct item_item *a, const struct item_item *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = box_metrics_compare(&a->metrics, &b->metrics);
    if (!order) order = flex_item_keywords_compare(a->keywords, b->keywords);
    if (!order) order = (a->axis > b->axis) - (a->axis < b->axis);
    if (!order) order = layout_unit_x4_compare(&a->margin, &b->margin);
    if (!order) order = bool_x4_compare(&a->auto_, &b->auto_);
    if (!order) order = (a->align > b->align) - (a->align < b->align);
    if (!order) order = (a->stretch > b->stretch) - (a->stretch < b->stretch);
    if (!order) order = (a->stretch_bound > b->stretch_bound) - (a->stretch_bound < b->stretch_bound);
    if (!order) order = (a->quirks_bound > b->quirks_bound) - (a->quirks_bound < b->quirks_bound);
    if (!order) order = (a->single_line > b->single_line) - (a->single_line < b->single_line);
    if (!order) order = (a->ratio_inline_bounds > b->ratio_inline_bounds) - (a->ratio_inline_bounds < b->ratio_inline_bounds);
    if (!order) order = (a->unresolved_height > b->unresolved_height) - (a->unresolved_height < b->unresolved_height);
    if (!order) order = (a->needs_inline_fit > b->needs_inline_fit) - (a->needs_inline_fit < b->needs_inline_fit);
    if (!order) order = layout_unit_option_compare(a->base, b->base);
    if (!order) order = (a->basis_from_length > b->basis_from_length) - (a->basis_from_length < b->basis_from_length);
    if (!order) order = (a->basis_definite > b->basis_definite) - (a->basis_definite < b->basis_definite);
    if (!order) order = layout_unit_option_compare(a->minimum, b->minimum);
    if (!order) order = (a->deferred > b->deferred) - (a->deferred < b->deferred);
    if (!order) order = (a->max_content_only > b->max_content_only) - (a->max_content_only < b->max_content_only);
    if (!order) order = layout_unit_option_compare(a->cross, b->cross);
    if (!order) order = layout_unit_option_compare(a->cross_size_suggestion, b->cross_size_suggestion);
    if (!order) order = cross_limit_compare(&a->cross_limit, &b->cross_limit);
    if (!order) order = layout_unit_compare(a->natural, b->natural);
    if (!order) order = (a->natural_cross > b->natural_cross) - (a->natural_cross < b->natural_cross);
    if (!order) order = (a->relative > b->relative) - (a->relative < b->relative);
    if (!order) order = (a->clips_overflow > b->clips_overflow) - (a->clips_overflow < b->clips_overflow);
    return order ? order : fragment_id_option_compare(a->final_id, b->final_id);
}
struct item_item_option item_item_option_clone(struct item_item_option x) {
    return x;
}
bool item_item_option_equal(struct item_item_option a, struct item_item_option b) {
    return a.some == b.some && (!a.some || item_item_equal(&a.value, &b.value));
}
int item_item_option_compare(struct item_item_option a, struct item_item_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return item_item_compare(&a.value, &b.value);
}
struct intrinsic intrinsic_clone(const struct intrinsic *x) {
    struct intrinsic copy = *x;
    copy.children = box_children_clone(&copy.children);
    return copy;
}
bool intrinsic_equal(const struct intrinsic *a, const struct intrinsic *b) {
    return intrinsic_input_equal(&a->input, &b->input) && container_equal(&a->c, &b->c) && box_children_equal(&a->children, &b->children) && item_item_option_equal(a->pending, b->pending) && layout_sum_x2_equal(&a->sums, &b->sums) && a->count == b->count && a->measuring_columns == b->measuring_columns && a->has_baseline_item == b->has_baseline_item && a->has_column_child == b->has_column_child;
}
int intrinsic_compare(const struct intrinsic *a, const struct intrinsic *b) {
    int order = intrinsic_input_compare(&a->input, &b->input);
    if (!order) order = container_compare(&a->c, &b->c);
    if (!order) order = box_children_compare(&a->children, &b->children);
    if (!order) order = item_item_option_compare(a->pending, b->pending);
    if (!order) order = layout_sum_x2_compare(&a->sums, &b->sums);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    if (!order) order = (a->measuring_columns > b->measuring_columns) - (a->measuring_columns < b->measuring_columns);
    if (!order) order = (a->has_baseline_item > b->has_baseline_item) - (a->has_baseline_item < b->has_baseline_item);
    return order ? order : (a->has_column_child > b->has_column_child) - (a->has_column_child < b->has_column_child);
}
struct layout_line layout_line_clone(const struct layout_line *x) {
    return *x;
}
bool layout_line_equal(const struct layout_line *a, const struct layout_line *b) {
    return a->start == b->start && a->end == b->end && layout_sum_equal(a->hypothetical, b->hypothetical) && a->extras == b->extras && bases_equal(&a->bases, &b->bases) && layout_unit_equal(a->cross, b->cross) && baseline_groups_equal(&a->groups, &b->groups) && a->main_used == b->main_used && a->auto_margins == b->auto_margins && a->has_baseline == b->has_baseline;
}
int layout_line_compare(const struct layout_line *a, const struct layout_line *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = layout_sum_compare(a->hypothetical, b->hypothetical);
    if (!order) order = (a->extras > b->extras) - (a->extras < b->extras);
    if (!order) order = bases_compare(&a->bases, &b->bases);
    if (!order) order = layout_unit_compare(a->cross, b->cross);
    if (!order) order = baseline_groups_compare(&a->groups, &b->groups);
    if (!order) order = (a->main_used > b->main_used) - (a->main_used < b->main_used);
    if (!order) order = (a->auto_margins > b->auto_margins) - (a->auto_margins < b->auto_margins);
    return order ? order : (a->has_baseline > b->has_baseline) - (a->has_baseline < b->has_baseline);
}
struct layout_phase layout_phase_clone(const struct layout_phase *x) {
    return *x;
}
bool layout_phase_equal(const struct layout_phase *a, const struct layout_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_PHASE_CHECK_TEXT:
        return a->check_text.inline_size == b->check_text.inline_size;
    case LAYOUT_PHASE_BASE_FIT_ANSWER:
        return layout_unit_equal(a->base_fit_answer.first, b->base_fit_answer.first) && a->base_fit_answer.second == b->base_fit_answer.second && a->base_fit_answer.third == b->base_fit_answer.third;
    case LAYOUT_PHASE_BASE_ANSWER:
        return a->base_answer == b->base_answer;
    case LAYOUT_PHASE_MINIMUM_FIT_ANSWER:
        return layout_unit_equal(a->minimum_fit_answer, b->minimum_fit_answer);
    case LAYOUT_PHASE_CROSS_FIT_ANSWER:
        return available_equal(a->cross_fit_answer, b->cross_fit_answer);
    case LAYOUT_PHASE_CROSS_ANSWER:
        return a->cross_answer == b->cross_answer;
    default:
        return true;
    }
}
int layout_phase_compare(const struct layout_phase *a, const struct layout_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_PHASE_CHECK_TEXT: {
        return (a->check_text.inline_size > b->check_text.inline_size) - (a->check_text.inline_size < b->check_text.inline_size);
    }
    case LAYOUT_PHASE_BASE_FIT_ANSWER: {
        int order = layout_unit_compare(a->base_fit_answer.first, b->base_fit_answer.first);
        if (!order) order = (a->base_fit_answer.second > b->base_fit_answer.second) - (a->base_fit_answer.second < b->base_fit_answer.second);
        return order ? order : (a->base_fit_answer.third > b->base_fit_answer.third) - (a->base_fit_answer.third < b->base_fit_answer.third);
    }
    case LAYOUT_PHASE_BASE_ANSWER: {
        return (a->base_answer > b->base_answer) - (a->base_answer < b->base_answer);
    }
    case LAYOUT_PHASE_MINIMUM_FIT_ANSWER: {
        return layout_unit_compare(a->minimum_fit_answer, b->minimum_fit_answer);
    }
    case LAYOUT_PHASE_CROSS_FIT_ANSWER: {
        return available_compare(a->cross_fit_answer, b->cross_fit_answer);
    }
    case LAYOUT_PHASE_CROSS_ANSWER: {
        return (a->cross_answer > b->cross_answer) - (a->cross_answer < b->cross_answer);
    }
    default:
        return 0;
    }
}
struct layout_lengths layout_lengths_clone(const struct layout_lengths *x) {
    return *x;
}
bool layout_lengths_equal(const struct layout_lengths *a, const struct layout_lengths *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_LENGTHS_STACK:
        return fast_path_stack_equal(&a->stack, &b->stack);
    case LAYOUT_LENGTHS_GENERAL:
        return distribution_resolution_equal(&a->general, &b->general);
    default:
        return true;
    }
}
int layout_lengths_compare(const struct layout_lengths *a, const struct layout_lengths *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_LENGTHS_STACK: {
        return fast_path_stack_compare(&a->stack, &b->stack);
    }
    case LAYOUT_LENGTHS_GENERAL: {
        return distribution_resolution_compare(&a->general, &b->general);
    }
    default:
        return 0;
    }
}
struct baseline_groups_option baseline_groups_option_clone(struct baseline_groups_option x) {
    return x;
}
bool baseline_groups_option_equal(struct baseline_groups_option a, struct baseline_groups_option b) {
    return a.some == b.some && (!a.some || baseline_groups_equal(&a.value, &b.value));
}
int baseline_groups_option_compare(struct baseline_groups_option a, struct baseline_groups_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return baseline_groups_compare(&a.value, &b.value);
}
struct flex_extras flex_extras_clone(const struct flex_extras *x) {
    struct flex_extras copy = *x;
    copy.ordered = i32_size_pair_node_key_map_clone(copy.ordered);
    copy.positioned = node_key_list_clone(copy.positioned);
    copy.pending_oof = out_of_flow_list_clone(copy.pending_oof);
    copy.oof = out_of_flow_list_clone(copy.oof);
    copy.position = copy.position ? BOX(*copy.position) : nullptr;
    return copy;
}
bool flex_extras_equal(const struct flex_extras *a, const struct flex_extras *b) {
    return baseline_groups_option_equal(a->column_baselines, b->column_baselines) && a->column_adjustment == b->column_adjustment && i32_size_pair_node_key_map_equal(a->ordered, b->ordered) && node_key_list_equal(a->positioned, b->positioned) && out_of_flow_list_equal(a->pending_oof, b->pending_oof) && out_of_flow_list_equal(a->oof, b->oof) && (a->position == b->position || (a->position && b->position && positioned_box_equal(a->position, b->position)));
}
int flex_extras_compare(const struct flex_extras *a, const struct flex_extras *b) {
    int order = baseline_groups_option_compare(a->column_baselines, b->column_baselines);
    if (!order) order = (a->column_adjustment > b->column_adjustment) - (a->column_adjustment < b->column_adjustment);
    if (!order) order = i32_size_pair_node_key_map_compare(a->ordered, b->ordered);
    if (!order) order = node_key_list_compare(a->positioned, b->positioned);
    if (!order) order = out_of_flow_list_compare(a->pending_oof, b->pending_oof);
    if (!order) order = out_of_flow_list_compare(a->oof, b->oof);
    return order ? order : (!a->position || !b->position ? !!a->position - !!b->position : positioned_box_compare(a->position, b->position));
}
struct item_item_list item_item_list_clone(struct item_item_list x) {
    struct item_item_list copy = COPY(x);
    return copy;
}
bool item_item_list_equal(struct item_item_list a, struct item_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(item_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int item_item_list_compare(struct item_item_list a, struct item_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = item_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct distribution_target_list distribution_target_list_clone(struct distribution_target_list x) {
    struct distribution_target_list copy = COPY(x);
    return copy;
}
bool distribution_target_list_equal(struct distribution_target_list a, struct distribution_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(distribution_target_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int distribution_target_list_compare(struct distribution_target_list a, struct distribution_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = distribution_target_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_line_list layout_line_list_clone(struct layout_line_list x) {
    struct layout_line_list copy = COPY(x);
    return copy;
}
bool layout_line_list_equal(struct layout_line_list a, struct layout_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int layout_line_list_compare(struct layout_line_list a, struct layout_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct breaks breaks_clone(struct breaks x) {
    return x;
}
bool breaks_equal(struct breaks a, struct breaks b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case BREAKS_GREEDY:
        return layout_unit_equal(a.greedy, b.greedy);
    case BREAKS_BALANCED:
        return layout_unit_equal(a.balanced, b.balanced);
    default:
        return true;
    }
}
int breaks_compare(struct breaks a, struct breaks b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case BREAKS_GREEDY: {
        return layout_unit_compare(a.greedy, b.greedy);
    }
    case BREAKS_BALANCED: {
        return layout_unit_compare(a.balanced, b.balanced);
    }
    default:
        return 0;
    }
}
struct layout_lengths_option layout_lengths_option_clone(struct layout_lengths_option x) {
    return x;
}
bool layout_lengths_option_equal(struct layout_lengths_option a, struct layout_lengths_option b) {
    return a.some == b.some && (!a.some || layout_lengths_equal(&a.value, &b.value));
}
int layout_lengths_option_compare(struct layout_lengths_option a, struct layout_lengths_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_lengths_compare(&a.value, &b.value);
}
struct layout layout_clone(const struct layout *x) {
    struct layout copy = *x;
    copy.children = box_children_clone(&copy.children);
    copy.in_source_order = source_order_clone(&copy.in_source_order);
    copy.items = item_item_list_clone(copy.items);
    copy.targets = distribution_target_list_clone(copy.targets);
    copy.lines = layout_line_list_clone(copy.lines);
    copy.placed = child_list_clone(&copy.placed);
    copy.extras = copy.extras ? BOX(flex_extras_clone(copy.extras)) : nullptr;
    copy.arena = fragment_arena_clone(&copy.arena);
    return copy;
}
bool layout_equal(const struct layout *a, const struct layout *b) {
    return container_equal(&a->c, &b->c) && constraint_space_equal(&a->space, &b->space) && layout_phase_equal(&a->phase, &b->phase) && box_children_equal(&a->children, &b->children) && source_order_equal(&a->in_source_order, &b->in_source_order) && fast_path_admission_equal(&a->admission, &b->admission) && a->fast == b->fast && (a->links == b->links || (a->links && b->links && layout_flex_links_equal(a->links, b->links))) && item_item_list_equal(a->items, b->items) && distribution_target_list_equal(a->targets, b->targets) && layout_line_list_equal(a->lines, b->lines) && breaks_equal(a->breaks, b->breaks) && a->balance == b->balance && a->line == b->line && a->i == b->i && layout_unit_equal(a->natural_main, b->natural_main) && layout_unit_equal(a->main, b->main) && layout_unit_equal(a->cross, b->cross) && a->ratio_block_floor == b->ratio_block_floor && a->cross_sum == b->cross_sum && layout_lengths_option_equal(a->resolution, b->resolution) && a->main_cursor == b->main_cursor && a->cross_cursor == b->cross_cursor && a->line_offset == b->line_offset && a->auto_index == b->auto_index && a->descendants == b->descendants && child_list_equal(&a->placed, &b->placed) && (a->extras == b->extras || (a->extras && b->extras && flex_extras_equal(a->extras, b->extras))) && a->held_count == b->held_count && fragment_arena_equal(&a->arena, &b->arena) && scroll_content_equal(a->bounds, b->bounds) && baselines_equal(a->baselines, b->baselines) && a->proved == b->proved && a->independent == b->independent && node_key_option_equal(a->sole_flex, b->sole_flex) && a->flex_count == b->flex_count && a->resume == b->resume;
}
int layout_compare(const struct layout *a, const struct layout *b) {
    int order = container_compare(&a->c, &b->c);
    if (!order) order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = layout_phase_compare(&a->phase, &b->phase);
    if (!order) order = box_children_compare(&a->children, &b->children);
    if (!order) order = source_order_compare(&a->in_source_order, &b->in_source_order);
    if (!order) order = fast_path_admission_compare(&a->admission, &b->admission);
    if (!order) order = (a->fast > b->fast) - (a->fast < b->fast);
    if (!order) order = (!a->links || !b->links ? !!a->links - !!b->links : layout_flex_links_compare(a->links, b->links));
    if (!order) order = item_item_list_compare(a->items, b->items);
    if (!order) order = distribution_target_list_compare(a->targets, b->targets);
    if (!order) order = layout_line_list_compare(a->lines, b->lines);
    if (!order) order = breaks_compare(a->breaks, b->breaks);
    if (!order) order = 0;
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    if (!order) order = (a->i > b->i) - (a->i < b->i);
    if (!order) order = layout_unit_compare(a->natural_main, b->natural_main);
    if (!order) order = layout_unit_compare(a->main, b->main);
    if (!order) order = layout_unit_compare(a->cross, b->cross);
    if (!order) order = (a->ratio_block_floor > b->ratio_block_floor) - (a->ratio_block_floor < b->ratio_block_floor);
    if (!order) order = (a->cross_sum > b->cross_sum) - (a->cross_sum < b->cross_sum);
    if (!order) order = layout_lengths_option_compare(a->resolution, b->resolution);
    if (!order) order = (a->main_cursor > b->main_cursor) - (a->main_cursor < b->main_cursor);
    if (!order) order = (a->cross_cursor > b->cross_cursor) - (a->cross_cursor < b->cross_cursor);
    if (!order) order = (a->line_offset > b->line_offset) - (a->line_offset < b->line_offset);
    if (!order) order = (a->auto_index > b->auto_index) - (a->auto_index < b->auto_index);
    if (!order) order = (a->descendants > b->descendants) - (a->descendants < b->descendants);
    if (!order) order = child_list_compare(&a->placed, &b->placed);
    if (!order) order = (!a->extras || !b->extras ? !!a->extras - !!b->extras : flex_extras_compare(a->extras, b->extras));
    if (!order) order = (a->held_count > b->held_count) - (a->held_count < b->held_count);
    if (!order) order = fragment_arena_compare(&a->arena, &b->arena);
    if (!order) order = scroll_content_compare(a->bounds, b->bounds);
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    if (!order) order = (a->proved > b->proved) - (a->proved < b->proved);
    if (!order) order = (a->independent > b->independent) - (a->independent < b->independent);
    if (!order) order = node_key_option_compare(a->sole_flex, b->sole_flex);
    if (!order) order = (a->flex_count > b->flex_count) - (a->flex_count < b->flex_count);
    return order ? order : 0;
}
struct flex_scratch flex_scratch_clone(const struct flex_scratch *x) {
    struct flex_scratch copy = *x;
    copy.items = item_item_list_clone(copy.items);
    copy.targets = distribution_target_list_clone(copy.targets);
    copy.source_order = node_key_list_clone(copy.source_order);
    copy.lines = layout_line_list_clone(copy.lines);
    return copy;
}
bool flex_scratch_equal(const struct flex_scratch *a, const struct flex_scratch *b) {
    return item_item_list_equal(a->items, b->items) && distribution_target_list_equal(a->targets, b->targets) && node_key_list_equal(a->source_order, b->source_order) && layout_line_list_equal(a->lines, b->lines) && a->balance == b->balance;
}
int flex_scratch_compare(const struct flex_scratch *a, const struct flex_scratch *b) {
    int order = item_item_list_compare(a->items, b->items);
    if (!order) order = distribution_target_list_compare(a->targets, b->targets);
    if (!order) order = node_key_list_compare(a->source_order, b->source_order);
    if (!order) order = layout_line_list_compare(a->lines, b->lines);
    return order ? order : 0;
}
struct layout_flex_state layout_flex_state_clone(const struct layout_flex_state *x) {
    struct layout_flex_state copy = *x;
    switch (copy.kind) {
    case LAYOUT_FLEX_STATE_POOLED:
        copy.pooled = flex_scratch_clone(&copy.pooled);
        break;
    case LAYOUT_FLEX_STATE_INITIAL:
        copy.initial.second = flex_scratch_clone(&copy.initial.second);
        break;
    case LAYOUT_FLEX_STATE_LAYOUT:
        copy.layout = layout_clone(&copy.layout);
        break;
    case LAYOUT_FLEX_STATE_INTRINSIC:
        copy.intrinsic.first = copy.intrinsic.first ? BOX(intrinsic_clone(copy.intrinsic.first)) : nullptr;
        copy.intrinsic.second = flex_scratch_clone(&copy.intrinsic.second);
        break;
    default:
        break;
    }
    return copy;
}
bool layout_flex_state_equal(const struct layout_flex_state *a, const struct layout_flex_state *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_FLEX_STATE_POOLED:
        return flex_scratch_equal(&a->pooled, &b->pooled);
    case LAYOUT_FLEX_STATE_INITIAL:
        return question_kind_equal(&a->initial.first, &b->initial.first) && flex_scratch_equal(&a->initial.second, &b->initial.second) && a->initial.third == b->initial.third;
    case LAYOUT_FLEX_STATE_LAYOUT:
        return layout_equal(&a->layout, &b->layout);
    case LAYOUT_FLEX_STATE_INTRINSIC:
        return (a->intrinsic.first == b->intrinsic.first || (a->intrinsic.first && b->intrinsic.first && intrinsic_equal(a->intrinsic.first, b->intrinsic.first))) && flex_scratch_equal(&a->intrinsic.second, &b->intrinsic.second);
    default:
        return true;
    }
}
int layout_flex_state_compare(const struct layout_flex_state *a, const struct layout_flex_state *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_FLEX_STATE_POOLED: {
        return flex_scratch_compare(&a->pooled, &b->pooled);
    }
    case LAYOUT_FLEX_STATE_INITIAL: {
        int order = question_kind_compare(&a->initial.first, &b->initial.first);
        if (!order) order = flex_scratch_compare(&a->initial.second, &b->initial.second);
        return order ? order : 0;
    }
    case LAYOUT_FLEX_STATE_LAYOUT: {
        return layout_compare(&a->layout, &b->layout);
    }
    case LAYOUT_FLEX_STATE_INTRINSIC: {
        int order = (!a->intrinsic.first || !b->intrinsic.first ? !!a->intrinsic.first - !!b->intrinsic.first : intrinsic_compare(a->intrinsic.first, b->intrinsic.first));
        return order ? order : flex_scratch_compare(&a->intrinsic.second, &b->intrinsic.second);
    }
    default:
        return 0;
    }
}
struct layout_flex_links layout_flex_links_clone(const struct layout_flex_links *x) {
    return *x;
}
bool layout_flex_links_equal(const struct layout_flex_links *a, const struct layout_flex_links *b) {
    return a->mode == b->mode && a->children == b->children && a->balance == b->balance;
}
int layout_flex_links_compare(const struct layout_flex_links *a, const struct layout_flex_links *b) {
    int order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = 0;
    return order ? order : 0;
}
struct flex_frame flex_frame_clone(const struct flex_frame *x) {
    struct flex_frame copy = *x;
    copy.state = layout_flex_state_clone(&copy.state);
    return copy;
}
bool flex_frame_equal(const struct flex_frame *a, const struct flex_frame *b) {
    return layout_flex_state_equal(&a->state, &b->state) && (a->links == b->links || (a->links && b->links && layout_flex_links_equal(a->links, b->links)));
}
int flex_frame_compare(const struct flex_frame *a, const struct flex_frame *b) {
    int order = layout_flex_state_compare(&a->state, &b->state);
    return order ? order : (!a->links || !b->links ? !!a->links - !!b->links : layout_flex_links_compare(a->links, b->links));
}
struct layout_flex_whole layout_flex_whole_clone(const struct layout_flex_whole *x) {
    struct layout_flex_whole copy = *x;
    copy.value = flex_frame_clone(&copy.value);
    return copy;
}
bool layout_flex_whole_equal(const struct layout_flex_whole *a, const struct layout_flex_whole *b) {
    return flex_frame_equal(&a->value, &b->value);
}
int layout_flex_whole_compare(const struct layout_flex_whole *a, const struct layout_flex_whole *b) {
    return flex_frame_compare(&a->value, &b->value);
}
struct layout_flex_resume_resume layout_flex_resume_resume_clone(const struct layout_flex_resume_resume *x) {
    struct layout_flex_resume_resume copy = *x;
    copy.list = child_list_clone(&copy.list);
    copy.rows = placed_child_option_list_clone(copy.rows);
    return copy;
}
bool layout_flex_resume_resume_equal(const struct layout_flex_resume_resume *a, const struct layout_flex_resume_resume *b) {
    return child_list_equal(&a->list, &b->list) && a->first == b->first && a->end == b->end && placed_child_option_list_equal(a->rows, b->rows) && a->next == b->next && a->solved_index == b->solved_index && a->cursor == b->cursor;
}
int layout_flex_resume_resume_compare(const struct layout_flex_resume_resume *a, const struct layout_flex_resume_resume *b) {
    int order = child_list_compare(&a->list, &b->list);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = placed_child_option_list_compare(a->rows, b->rows);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->solved_index > b->solved_index) - (a->solved_index < b->solved_index);
    return order ? order : (a->cursor > b->cursor) - (a->cursor < b->cursor);
}
struct patched patched_clone(const struct patched *x) {
    return *x;
}
bool patched_equal(const struct patched *a, const struct patched *b) {
    return (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && fragment_id_equal(a->id, b->id) && a->run == b->run && layout_unit_x2_equal(&a->size, &b->size) && layout_rect_equal(a->overflow, b->overflow) && baselines_equal(a->baselines, b->baselines);
}
int patched_compare(const struct patched *a, const struct patched *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    if (!order) order = fragment_id_compare(a->id, b->id);
    if (!order) order = (a->run > b->run) - (a->run < b->run);
    if (!order) order = layout_unit_x2_compare(&a->size, &b->size);
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    return order ? order : baselines_compare(a->baselines, b->baselines);
}
struct item_box item_box_clone(struct item_box x) {
    return x;
}
bool item_box_equal(struct item_box a, struct item_box b) {
    return a.outer == b.outer && layout_rect_equal(a.overflow, b.overflow) && a.shrinks == b.shrinks;
}
int item_box_compare(struct item_box a, struct item_box b) {
    int order = (a.outer > b.outer) - (a.outer < b.outer);
    if (!order) order = layout_rect_compare(a.overflow, b.overflow);
    return order ? order : (a.shrinks > b.shrinks) - (a.shrinks < b.shrinks);
}
struct patch_lines patch_lines_clone(const struct patch_lines *x) {
    return *x;
}
bool patch_lines_equal(const struct patch_lines *a, const struct patch_lines *b) {
    return scroll_content_equal(a->bounds, b->bounds) && a->used == b->used && a->shrinks == b->shrinks && layout_unit_option_equal(a->above, b->above);
}
int patch_lines_compare(const struct patch_lines *a, const struct patch_lines *b) {
    int order = scroll_content_compare(a->bounds, b->bounds);
    if (!order) order = (a->used > b->used) - (a->used < b->used);
    if (!order) order = (a->shrinks > b->shrinks) - (a->shrinks < b->shrinks);
    return order ? order : layout_unit_option_compare(a->above, b->above);
}
struct patch_lines patch_lines_default(void) {
    return (struct patch_lines){.bounds = scroll_content_default()};
}
struct container_metrics container_metrics_clone(const struct container_metrics *x) {
    return *x;
}
bool container_metrics_equal(const struct container_metrics *a, const struct container_metrics *b) {
    return node_key_equal(a->node, b->node) && a->a == b->a && a->b == b->b && layout_unit_x4_equal(&a->c_pad, &b->c_pad) && layout_sides_equal(a->c_border, b->c_border) && layout_unit_x2_equal(&a->c_edges, &b->c_edges) && layout_unit_x2_equal(&a->c_min, &b->c_min) && layout_unit_option_x2_equal(&a->c_max, &b->c_max) && layout_unit_option_x2_equal(&a->c_inner, &b->c_inner) && bool_x2_equal(&a->c_definite, &b->c_definite) && layout_unit_option_equal(a->fit_offer, b->fit_offer) && a->col_max_content == b->col_max_content && layout_unit_x2_equal(&a->c_gap, &b->c_gap) && layout_unit_option_x2_equal(&a->item_basis, &b->item_basis) && node_key_option_equal(a->sole_flex, b->sole_flex) && a->abs_count == b->abs_count && a->reads_height == b->reads_height && a->has_image == b->has_image;
}
int container_metrics_compare(const struct container_metrics *a, const struct container_metrics *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->a > b->a) - (a->a < b->a);
    if (!order) order = (a->b > b->b) - (a->b < b->b);
    if (!order) order = layout_unit_x4_compare(&a->c_pad, &b->c_pad);
    if (!order) order = layout_sides_compare(a->c_border, b->c_border);
    if (!order) order = layout_unit_x2_compare(&a->c_edges, &b->c_edges);
    if (!order) order = layout_unit_x2_compare(&a->c_min, &b->c_min);
    if (!order) order = layout_unit_option_x2_compare(&a->c_max, &b->c_max);
    if (!order) order = layout_unit_option_x2_compare(&a->c_inner, &b->c_inner);
    if (!order) order = bool_x2_compare(&a->c_definite, &b->c_definite);
    if (!order) order = layout_unit_option_compare(a->fit_offer, b->fit_offer);
    if (!order) order = (a->col_max_content > b->col_max_content) - (a->col_max_content < b->col_max_content);
    if (!order) order = layout_unit_x2_compare(&a->c_gap, &b->c_gap);
    if (!order) order = layout_unit_option_x2_compare(&a->item_basis, &b->item_basis);
    if (!order) order = node_key_option_compare(a->sole_flex, b->sole_flex);
    if (!order) order = (a->abs_count > b->abs_count) - (a->abs_count < b->abs_count);
    if (!order) order = (a->reads_height > b->reads_height) - (a->reads_height < b->reads_height);
    return order ? order : (a->has_image > b->has_image) - (a->has_image < b->has_image);
}
struct flex_patch flex_patch_clone(const struct flex_patch *x) {
    return *x;
}
bool flex_patch_equal(const struct flex_patch *a, const struct flex_patch *b) {
    return (a->ctx == b->ctx || (a->ctx && b->ctx && step_context_equal(a->ctx, b->ctx))) && (a->s == b->s || (a->s && b->s && style_box_style_equal(a->s, b->s))) && (a->space == b->space || (a->space && b->space && constraint_space_equal(a->space, b->space))) && space_id_epoch_pair_option_equal(a->key, b->key) && (a->info == b->info || (a->info && b->info && node_info_equal(a->info, b->info))) && a->depth == b->depth && container_metrics_equal(&a->m, &b->m) && layout_unit_equal(a->width, b->width) && layout_unit_equal(a->old_h, b->old_h) && baselines_equal(a->old_bl, b->old_bl) && u64_option_equal(a->serial, b->serial);
}
int flex_patch_compare(const struct flex_patch *a, const struct flex_patch *b) {
    int order = (!a->ctx || !b->ctx ? !!a->ctx - !!b->ctx : step_context_compare(a->ctx, b->ctx));
    if (!order) order = (!a->s || !b->s ? !!a->s - !!b->s : style_box_style_compare(a->s, b->s));
    if (!order) order = (!a->space || !b->space ? !!a->space - !!b->space : constraint_space_compare(a->space, b->space));
    if (!order) order = space_id_epoch_pair_option_compare(a->key, b->key);
    if (!order) order = (!a->info || !b->info ? !!a->info - !!b->info : node_info_compare(a->info, b->info));
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = container_metrics_compare(&a->m, &b->m);
    if (!order) order = layout_unit_compare(a->width, b->width);
    if (!order) order = layout_unit_compare(a->old_h, b->old_h);
    if (!order) order = baselines_compare(a->old_bl, b->old_bl);
    return order ? order : u64_option_compare(a->serial, b->serial);
}
struct opt_u opt_u_clone(struct opt_u x) {
    return x;
}
bool opt_u_equal(struct opt_u a, struct opt_u b) {
    return a.value == b.value;
}
int opt_u_compare(struct opt_u a, struct opt_u b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct opt_u_x2 opt_u_x2_clone(const struct opt_u_x2 *x) {
    return *x;
}
bool opt_u_x2_equal(const struct opt_u_x2 *a, const struct opt_u_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(opt_u_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int opt_u_x2_compare(const struct opt_u_x2 *a, const struct opt_u_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = opt_u_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct simple_item simple_item_clone(const struct simple_item *x) {
    return *x;
}
bool simple_item_equal(const struct simple_item *a, const struct simple_item *b) {
    return a->obs_serial == b->obs_serial && a->through == b->through && node_key_equal(a->node, b->node) && layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border) && layout_unit_x2_equal(&a->edges, &b->edges) && layout_unit_x4_equal(&a->margin, &b->margin) && layout_unit_x2_equal(&a->min, &b->min) && opt_u_x2_equal(&a->max, &b->max) && opt_u_x2_equal(&a->size, &b->size) && a->grow == b->grow && a->shrink == b->shrink && layout_unit_equal(a->base, b->base) && layout_unit_equal(a->min_content_main, b->min_content_main) && opt_u_equal(a->tried, b->tried) && layout_unit_equal(a->hypothetical, b->hypothetical) && layout_unit_equal(a->target, b->target) && opt_u_equal(a->cross_known, b->cross_known) && layout_unit_equal(a->cross_used, b->cross_used) && layout_unit_x2_equal(&a->prebuilt_size, &b->prebuilt_size) && layout_rect_equal(a->prebuilt_overflow, b->prebuilt_overflow) && baselines_equal(a->baselines, b->baselines) && layout_unit_equal(a->nat_min_w, b->nat_min_w) && layout_unit_equal(a->nat_w, b->nat_w) && layout_unit_equal(a->nat_h, b->nat_h) && opt_u_equal(a->nat_block_cap, b->nat_block_cap) && a->align == b->align && a->child_display == b->child_display && a->prebuilt_proof == b->prebuilt_proof && a->flags == b->flags && a->sides == b->sides && a->viol_sign == b->viol_sign && a->frozen == b->frozen && a->obs_flags == b->obs_flags;
}
int simple_item_compare(const struct simple_item *a, const struct simple_item *b) {
    int order = (a->obs_serial > b->obs_serial) - (a->obs_serial < b->obs_serial);
    if (!order) order = (a->through > b->through) - (a->through < b->through);
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    if (!order) order = layout_unit_x4_compare(&a->margin, &b->margin);
    if (!order) order = layout_unit_x2_compare(&a->min, &b->min);
    if (!order) order = opt_u_x2_compare(&a->max, &b->max);
    if (!order) order = opt_u_x2_compare(&a->size, &b->size);
    if (!order) order = (a->grow > b->grow) - (a->grow < b->grow);
    if (!order) order = (a->shrink > b->shrink) - (a->shrink < b->shrink);
    if (!order) order = layout_unit_compare(a->base, b->base);
    if (!order) order = layout_unit_compare(a->min_content_main, b->min_content_main);
    if (!order) order = opt_u_compare(a->tried, b->tried);
    if (!order) order = layout_unit_compare(a->hypothetical, b->hypothetical);
    if (!order) order = layout_unit_compare(a->target, b->target);
    if (!order) order = opt_u_compare(a->cross_known, b->cross_known);
    if (!order) order = layout_unit_compare(a->cross_used, b->cross_used);
    if (!order) order = layout_unit_x2_compare(&a->prebuilt_size, &b->prebuilt_size);
    if (!order) order = layout_rect_compare(a->prebuilt_overflow, b->prebuilt_overflow);
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    if (!order) order = layout_unit_compare(a->nat_min_w, b->nat_min_w);
    if (!order) order = layout_unit_compare(a->nat_w, b->nat_w);
    if (!order) order = layout_unit_compare(a->nat_h, b->nat_h);
    if (!order) order = opt_u_compare(a->nat_block_cap, b->nat_block_cap);
    if (!order) order = (a->align > b->align) - (a->align < b->align);
    if (!order) order = (a->child_display > b->child_display) - (a->child_display < b->child_display);
    if (!order) order = (a->prebuilt_proof > b->prebuilt_proof) - (a->prebuilt_proof < b->prebuilt_proof);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = (a->sides > b->sides) - (a->sides < b->sides);
    if (!order) order = (a->viol_sign > b->viol_sign) - (a->viol_sign < b->viol_sign);
    if (!order) order = (a->frozen > b->frozen) - (a->frozen < b->frozen);
    return order ? order : (a->obs_flags > b->obs_flags) - (a->obs_flags < b->obs_flags);
}
struct simple_line simple_line_clone(const struct simple_line *x) {
    return *x;
}
bool simple_line_equal(const struct simple_line *a, const struct simple_line *b) {
    return a->start == b->start && a->end == b->end && a->extras == b->extras && a->hyp_sum == b->hyp_sum && a->grow_total == b->grow_total && a->grow_clamped == b->grow_clamped && a->any_shrink == b->any_shrink && a->unmeasured == b->unmeasured && a->reads_height == b->reads_height && a->auto_main_margins == b->auto_main_margins && layout_unit_equal(a->cross, b->cross) && layout_unit_option_equal(a->baseline, b->baseline) && a->main_used == b->main_used && a->offset == b->offset;
}
int simple_line_compare(const struct simple_line *a, const struct simple_line *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->extras > b->extras) - (a->extras < b->extras);
    if (!order) order = (a->hyp_sum > b->hyp_sum) - (a->hyp_sum < b->hyp_sum);
    if (!order) order = (a->grow_total > b->grow_total) - (a->grow_total < b->grow_total);
    if (!order) order = (a->grow_clamped > b->grow_clamped) - (a->grow_clamped < b->grow_clamped);
    if (!order) order = (a->any_shrink > b->any_shrink) - (a->any_shrink < b->any_shrink);
    if (!order) order = (a->unmeasured > b->unmeasured) - (a->unmeasured < b->unmeasured);
    if (!order) order = (a->reads_height > b->reads_height) - (a->reads_height < b->reads_height);
    if (!order) order = (a->auto_main_margins > b->auto_main_margins) - (a->auto_main_margins < b->auto_main_margins);
    if (!order) order = layout_unit_compare(a->cross, b->cross);
    if (!order) order = layout_unit_option_compare(a->baseline, b->baseline);
    if (!order) order = (a->main_used > b->main_used) - (a->main_used < b->main_used);
    return order ? order : (a->offset > b->offset) - (a->offset < b->offset);
}
struct layout_flex_support_prebuilt_guard layout_flex_support_prebuilt_guard_clone(const struct layout_flex_support_prebuilt_guard *x) {
    return *x;
}
bool layout_flex_support_prebuilt_guard_equal(const struct layout_flex_support_prebuilt_guard *a, const struct layout_flex_support_prebuilt_guard *b) {
    return (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && (a->ids == b->ids || (a->ids && b->ids && fragment_id_option_list_equal((*a->ids), (*b->ids)))) && a->held == b->held;
}
int layout_flex_support_prebuilt_guard_compare(const struct layout_flex_support_prebuilt_guard *a, const struct layout_flex_support_prebuilt_guard *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    if (!order) order = (!a->ids || !b->ids ? !!a->ids - !!b->ids : fragment_id_option_list_compare((*a->ids), (*b->ids)));
    return order ? order : (a->held > b->held) - (a->held < b->held);
}
struct simple_box simple_box_clone(const struct simple_box *x) {
    return *x;
}
bool simple_box_equal(const struct simple_box *a, const struct simple_box *b) {
    return layout_unit_x4_equal(&a->padding, &b->padding) && layout_unit_x2_equal(&a->edges, &b->edges) && layout_unit_x2_equal(&a->min, &b->min) && layout_unit_option_x2_equal(&a->max, &b->max) && layout_unit_option_x2_equal(&a->size, &b->size);
}
int simple_box_compare(const struct simple_box *a, const struct simple_box *b) {
    int order = layout_unit_x4_compare(&a->padding, &b->padding);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    if (!order) order = layout_unit_x2_compare(&a->min, &b->min);
    if (!order) order = layout_unit_option_x2_compare(&a->max, &b->max);
    return order ? order : layout_unit_option_x2_compare(&a->size, &b->size);
}
struct simple_item_x16 simple_item_x16_clone(const struct simple_item_x16 *x) {
    return *x;
}
bool simple_item_x16_equal(const struct simple_item_x16 *a, const struct simple_item_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(simple_item_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int simple_item_x16_compare(const struct simple_item_x16 *a, const struct simple_item_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = simple_item_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct simple_item_x2 simple_item_x2_clone(const struct simple_item_x2 *x) {
    return *x;
}
bool simple_item_x2_equal(const struct simple_item_x2 *a, const struct simple_item_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(simple_item_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int simple_item_x2_compare(const struct simple_item_x2 *a, const struct simple_item_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = simple_item_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct simple_item_x32 simple_item_x32_clone(const struct simple_item_x32 *x) {
    return *x;
}
bool simple_item_x32_equal(const struct simple_item_x32 *a, const struct simple_item_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(simple_item_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int simple_item_x32_compare(const struct simple_item_x32 *a, const struct simple_item_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = simple_item_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct simple_item_x4 simple_item_x4_clone(const struct simple_item_x4 *x) {
    return *x;
}
bool simple_item_x4_equal(const struct simple_item_x4 *a, const struct simple_item_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(simple_item_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int simple_item_x4_compare(const struct simple_item_x4 *a, const struct simple_item_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = simple_item_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct simple_item_x8 simple_item_x8_clone(const struct simple_item_x8 *x) {
    return *x;
}
bool simple_item_x8_equal(const struct simple_item_x8 *a, const struct simple_item_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(simple_item_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int simple_item_x8_compare(const struct simple_item_x8 *a, const struct simple_item_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = simple_item_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct simple_item_list simple_item_list_clone(struct simple_item_list x) {
    struct simple_item_list copy = COPY(x);
    return copy;
}
bool simple_item_list_equal(struct simple_item_list a, struct simple_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(simple_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int simple_item_list_compare(struct simple_item_list a, struct simple_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = simple_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct simple_line_list simple_line_list_clone(struct simple_line_list x) {
    struct simple_line_list copy = COPY(x);
    return copy;
}
bool simple_line_list_equal(struct simple_line_list a, struct simple_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(simple_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int simple_line_list_compare(struct simple_line_list a, struct simple_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = simple_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct simple_line_ref_bool_pair simple_line_ref_bool_pair_clone(struct simple_line_ref_bool_pair x) {
    return x;
}
bool simple_line_ref_bool_pair_equal(struct simple_line_ref_bool_pair a, struct simple_line_ref_bool_pair b) {
    return (a.first == b.first || (a.first && b.first && simple_line_equal(a.first, b.first))) && a.second == b.second;
}
int simple_line_ref_bool_pair_compare(struct simple_line_ref_bool_pair a, struct simple_line_ref_bool_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : simple_line_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct patched_option patched_option_clone(struct patched_option x) {
    return x;
}
bool patched_option_equal(struct patched_option a, struct patched_option b) {
    return a.some == b.some && (!a.some || patched_equal(&a.value, &b.value));
}
int patched_option_compare(struct patched_option a, struct patched_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return patched_compare(&a.value, &b.value);
}
struct item_box_list item_box_list_clone(struct item_box_list x) {
    struct item_box_list copy = COPY(x);
    return copy;
}
bool item_box_list_equal(struct item_box_list a, struct item_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(item_box_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int item_box_list_compare(struct item_box_list a, struct item_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = item_box_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct child_list_ref_item_box_list_pair child_list_ref_item_box_list_pair_clone(const struct child_list_ref_item_box_list_pair *x) {
    struct child_list_ref_item_box_list_pair copy = *x;
    copy.second = item_box_list_clone(copy.second);
    return copy;
}
bool child_list_ref_item_box_list_pair_equal(const struct child_list_ref_item_box_list_pair *a, const struct child_list_ref_item_box_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && child_list_equal(a->first, b->first))) && item_box_list_equal(a->second, b->second);
}
int child_list_ref_item_box_list_pair_compare(const struct child_list_ref_item_box_list_pair *a, const struct child_list_ref_item_box_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : child_list_compare(a->first, b->first));
    return order ? order : item_box_list_compare(a->second, b->second);
}
struct layout_flex_resume_resume_option layout_flex_resume_resume_option_clone(struct layout_flex_resume_resume_option x) {
    struct layout_flex_resume_resume_option copy = x;
    if (copy.some) copy.value = layout_flex_resume_resume_clone(&copy.value);
    return copy;
}
bool layout_flex_resume_resume_option_equal(struct layout_flex_resume_resume_option a, struct layout_flex_resume_resume_option b) {
    return a.some == b.some && (!a.some || layout_flex_resume_resume_equal(&a.value, &b.value));
}
int layout_flex_resume_resume_option_compare(struct layout_flex_resume_resume_option a, struct layout_flex_resume_resume_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_flex_resume_resume_compare(&a.value, &b.value);
}
static void flex_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool flex_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool flex_frame_as_solver_frame__prepare_for_pool(void *self);
static bool flex_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option flex_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool flex_frame_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option flex_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step flex_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void flex_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    flex_frame_finished_children(self, arg1);
}

static bool flex_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    return flex_frame_resume(self, arg1);
}

static bool flex_frame_as_solver_frame__prepare_for_pool(void *self) {
    return flex_frame_prepare_for_pool(self);
}

static bool flex_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    return flex_frame_recycle(self, node, kind);
}

static struct frame_answer_layout_refusal_result_option flex_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static bool flex_frame_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    return flex_frame_allows_cold_inline_dispatch(self);
}

static struct frame_answer_layout_refusal_result_option flex_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    return flex_frame_try_answer_cold_inline(self, kind, ctx, cold, budget);
}

static struct frame_step flex_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return flex_frame_step(self, ctx, budget);
}

struct solver_frame flex_frame_as_solver_frame(const struct flex_frame *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = flex_frame_as_solver_frame__finished_children,
        .resume = flex_frame_as_solver_frame__resume,
        .prepare_for_pool = flex_frame_as_solver_frame__prepare_for_pool,
        .recycle = flex_frame_as_solver_frame__recycle,
        .try_answer_inline = flex_frame_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = flex_frame_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = flex_frame_as_solver_frame__try_answer_cold_inline,
        .step = flex_frame_as_solver_frame__step,
    };
}

static struct bool_option layout_flex_resume_resume_as_layout_flex_resume_resuming__check(void *self, const struct step_context *ctx, const struct container *c, struct source_order *solve);
static struct bool_option layout_flex_resume_resume_as_layout_flex_resume_resuming__place(void *self, const struct step_context *ctx, const struct container *c, const struct child_list *solved);
static struct child_list_layout_unit_baselines_triple_option layout_flex_resume_resume_as_layout_flex_resume_resuming__finish(void *self, const struct step_context *ctx, const struct container *c);

static struct bool_option layout_flex_resume_resume_as_layout_flex_resume_resuming__check(void *self, const struct step_context *ctx, const struct container *c, struct source_order *solve) {
    return layout_flex_resume_resume_check(self, ctx, c, solve);
}

static struct bool_option layout_flex_resume_resume_as_layout_flex_resume_resuming__place(void *self, const struct step_context *ctx, const struct container *c, const struct child_list *solved) {
    return layout_flex_resume_resume_place(self, ctx, c, solved);
}

static struct child_list_layout_unit_baselines_triple_option layout_flex_resume_resume_as_layout_flex_resume_resuming__finish(void *self, const struct step_context *ctx, const struct container *c) {
    return layout_flex_resume_resume_finish(self, ctx, c);
}

struct layout_flex_resume_resuming layout_flex_resume_resume_as_layout_flex_resume_resuming(const struct layout_flex_resume_resume *self) {
    return (struct layout_flex_resume_resuming){
        .self = (void *)self,
        .check = layout_flex_resume_resume_as_layout_flex_resume_resuming__check,
        .place = layout_flex_resume_resume_as_layout_flex_resume_resuming__place,
        .finish = layout_flex_resume_resume_as_layout_flex_resume_resuming__finish,
    };
}
