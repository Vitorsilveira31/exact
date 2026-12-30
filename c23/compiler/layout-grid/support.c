// Copies, equality and order of the types of layout-grid.h.
#include "layout-grid.h"

struct content_align_x2 content_align_x2_clone(const struct content_align_x2 *x) {
    return *x;
}
bool content_align_x2_equal(const struct content_align_x2 *a, const struct content_align_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int content_align_x2_compare(const struct content_align_x2 *a, const struct content_align_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct box_geometry box_geometry_clone(const struct box_geometry *x) {
    return *x;
}
bool box_geometry_equal(const struct box_geometry *a, const struct box_geometry *b) {
    return writing_equal(a->writing, b->writing) && a->text_orientation == b->text_orientation && layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border) && layout_unit_x2_equal(&a->start, &b->start) && layout_unit_x2_equal(&a->edges, &b->edges) && layout_unit_x2_equal(&a->box_edges, &b->box_edges) && layout_unit_option_x2_equal(&a->basis, &b->basis) && a->definite_block == b->definite_block && bool_x2_equal(&a->ratio_minimum, &b->ratio_minimum) && ratio_aspect_ratio_option_equal(a->ratio, b->ratio) && layout_unit_x2_equal(&a->ratio_edges, &b->ratio_edges) && layout_unit_x2_x2_equal(&a->limits, &b->limits) && layout_unit_x2_x2_equal(&a->repeat_limits, &b->repeat_limits) && available_x2_equal(&a->available, &b->available) && env_revision_equal(a->env, b->env) && content_align_x2_equal(&a->align, &b->align);
}
int box_geometry_compare(const struct box_geometry *a, const struct box_geometry *b) {
    int order = writing_compare(a->writing, b->writing);
    if (!order) order = (a->text_orientation > b->text_orientation) - (a->text_orientation < b->text_orientation);
    if (!order) order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = layout_unit_x2_compare(&a->start, &b->start);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    if (!order) order = layout_unit_x2_compare(&a->box_edges, &b->box_edges);
    if (!order) order = layout_unit_option_x2_compare(&a->basis, &b->basis);
    if (!order) order = (a->definite_block > b->definite_block) - (a->definite_block < b->definite_block);
    if (!order) order = bool_x2_compare(&a->ratio_minimum, &b->ratio_minimum);
    if (!order) order = ratio_aspect_ratio_option_compare(a->ratio, b->ratio);
    if (!order) order = layout_unit_x2_compare(&a->ratio_edges, &b->ratio_edges);
    if (!order) order = layout_unit_x2_x2_compare(&a->limits, &b->limits);
    if (!order) order = layout_unit_x2_x2_compare(&a->repeat_limits, &b->repeat_limits);
    if (!order) order = available_x2_compare(&a->available, &b->available);
    if (!order) order = env_revision_compare(a->env, b->env);
    return order ? order : content_align_x2_compare(&a->align, &b->align);
}
struct item_geometry item_geometry_clone(const struct item_geometry *x) {
    return *x;
}
bool item_geometry_equal(const struct item_geometry *a, const struct item_geometry *b) {
    return style_align_self_x2_equal(&a->align, &b->align) && bool_x2_equal(&a->safe, &b->safe) && layout_unit_option_x2_x2_equal(&a->margin, &b->margin) && constraint_space_equal(&a->space, &b->space) && i64_x2_equal(&a->origin, &b->origin) && layout_unit_x2_equal(&a->size, &b->size) && a->fit_inline == b->fit_inline;
}
int item_geometry_compare(const struct item_geometry *a, const struct item_geometry *b) {
    int order = style_align_self_x2_compare(&a->align, &b->align);
    if (!order) order = bool_x2_compare(&a->safe, &b->safe);
    if (!order) order = layout_unit_option_x2_x2_compare(&a->margin, &b->margin);
    if (!order) order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = i64_x2_compare(&a->origin, &b->origin);
    if (!order) order = layout_unit_x2_compare(&a->size, &b->size);
    return order ? order : (a->fit_inline > b->fit_inline) - (a->fit_inline < b->fit_inline);
}
struct lane_state lane_state_clone(const struct lane_state *x) {
    struct lane_state copy = *x;
    copy.ends = i64_list_clone(copy.ends);
    return copy;
}
bool lane_state_equal(const struct lane_state *a, const struct lane_state *b) {
    return i64_list_equal(a->ends, b->ends) && a->cursor == b->cursor && baselines_equal(a->baselines, b->baselines);
}
int lane_state_compare(const struct lane_state *a, const struct lane_state *b) {
    int order = i64_list_compare(a->ends, b->ends);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    return order ? order : baselines_compare(a->baselines, b->baselines);
}
struct lane_place lane_place_clone(struct lane_place x) {
    return x;
}
bool lane_place_equal(struct lane_place a, struct lane_place b) {
    return a.lane == b.lane && a.span == b.span && a.explicit == b.explicit && a.stack_pos == b.stack_pos;
}
int lane_place_compare(struct lane_place a, struct lane_place b) {
    int order = (a.lane > b.lane) - (a.lane < b.lane);
    if (!order) order = (a.span > b.span) - (a.span < b.span);
    if (!order) order = (a.explicit > b.explicit) - (a.explicit < b.explicit);
    return order ? order : (a.stack_pos > b.stack_pos) - (a.stack_pos < b.stack_pos);
}
struct lanes lanes_clone(const struct lanes *x) {
    struct lanes copy = *x;
    copy.state = lane_state_clone(&copy.state);
    copy.items = lane_item_list_clone(&copy.items);
    copy.checkpoints = lane_checkpoint_shared_list_clone(copy.checkpoints);
    copy.stretched = size_list_option_clone(copy.stretched);
    return copy;
}
bool lanes_equal(const struct lanes *a, const struct lanes *b) {
    return a->grid_axis == b->grid_axis && lane_state_equal(&a->state, &b->state) && layout_unit_equal(a->gap, b->gap) && a->tolerance == b->tolerance && lane_item_list_equal(&a->items, &b->items) && lane_checkpoint_shared_list_equal(a->checkpoints, b->checkpoints) && a->contained == b->contained && a->aligned == b->aligned && a->movable == b->movable && size_list_option_equal(a->stretched, b->stretched) && baselines_equal(a->baselines, b->baselines) && a->recorded == b->recorded;
}
int lanes_compare(const struct lanes *a, const struct lanes *b) {
    int order = (a->grid_axis > b->grid_axis) - (a->grid_axis < b->grid_axis);
    if (!order) order = lane_state_compare(&a->state, &b->state);
    if (!order) order = layout_unit_compare(a->gap, b->gap);
    if (!order) order = (a->tolerance > b->tolerance) - (a->tolerance < b->tolerance);
    if (!order) order = lane_item_list_compare(&a->items, &b->items);
    if (!order) order = lane_checkpoint_shared_list_compare(a->checkpoints, b->checkpoints);
    if (!order) order = (a->contained > b->contained) - (a->contained < b->contained);
    if (!order) order = (a->aligned > b->aligned) - (a->aligned < b->aligned);
    if (!order) order = (a->movable > b->movable) - (a->movable < b->movable);
    if (!order) order = size_list_option_compare(a->stretched, b->stretched);
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    return order ? order : (a->recorded > b->recorded) - (a->recorded < b->recorded);
}
struct tracks_track_list tracks_track_list_clone(struct tracks_track_list x) {
    struct tracks_track_list copy = COPY(x);
    return copy;
}
bool tracks_track_list_equal(struct tracks_track_list a, struct tracks_track_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tracks_track_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tracks_track_list_compare(struct tracks_track_list a, struct tracks_track_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tracks_track_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct item_solvers item_solvers_clone(const struct item_solvers *x) {
    return *x;
}
bool item_solvers_equal(const struct item_solvers *a, const struct item_solvers *b) {
    return a->block == b->block && a->flex == b->flex && a->leaf == b->leaf && a->sizes_columns == b->sizes_columns && style_align_self_bool_pair_x2_equal(&a->default_align, &b->default_align);
}
int item_solvers_compare(const struct item_solvers *a, const struct item_solvers *b) {
    int order = (a->block > b->block) - (a->block < b->block);
    if (!order) order = (a->flex > b->flex) - (a->flex < b->flex);
    if (!order) order = (a->leaf > b->leaf) - (a->leaf < b->leaf);
    if (!order) order = (a->sizes_columns > b->sizes_columns) - (a->sizes_columns < b->sizes_columns);
    return order ? order : style_align_self_bool_pair_x2_compare(&a->default_align, &b->default_align);
}
struct lanes_params lanes_params_clone(const struct lanes_params *x) {
    struct lanes_params copy = *x;
    copy.tracks = tracks_track_list_clone(copy.tracks);
    return copy;
}
bool lanes_params_equal(const struct lanes_params *a, const struct lanes_params *b) {
    return node_key_equal(a->node, b->node) && (a->info == b->info || (a->info && b->info && node_info_equal(a->info, b->info))) && (a->space == b->space || (a->space && b->space && constraint_space_equal(a->space, b->space))) && box_geometry_equal(&a->geom, &b->geom) && a->grid_axis == b->grid_axis && a->explicit == b->explicit && tracks_track_list_equal(a->tracks, b->tracks) && a->equal_tracks == b->equal_tracks && a->automatic_minimum == b->automatic_minimum && a->fit == b->fit && layout_unit_equal(a->grid_inner, b->grid_inner) && lanes_shape_equal(&a->shape, &b->shape) && item_solvers_equal(&a->solvers, &b->solvers);
}
int lanes_params_compare(const struct lanes_params *a, const struct lanes_params *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (!a->info || !b->info ? !!a->info - !!b->info : node_info_compare(a->info, b->info));
    if (!order) order = (!a->space || !b->space ? !!a->space - !!b->space : constraint_space_compare(a->space, b->space));
    if (!order) order = box_geometry_compare(&a->geom, &b->geom);
    if (!order) order = (a->grid_axis > b->grid_axis) - (a->grid_axis < b->grid_axis);
    if (!order) order = (a->explicit > b->explicit) - (a->explicit < b->explicit);
    if (!order) order = tracks_track_list_compare(a->tracks, b->tracks);
    if (!order) order = (a->equal_tracks > b->equal_tracks) - (a->equal_tracks < b->equal_tracks);
    if (!order) order = (a->automatic_minimum > b->automatic_minimum) - (a->automatic_minimum < b->automatic_minimum);
    if (!order) order = (a->fit > b->fit) - (a->fit < b->fit);
    if (!order) order = layout_unit_compare(a->grid_inner, b->grid_inner);
    if (!order) order = lanes_shape_compare(&a->shape, &b->shape);
    return order ? order : item_solvers_compare(&a->solvers, &b->solvers);
}
struct solved_child solved_child_clone(const struct solved_child *x) {
    return *x;
}
bool solved_child_equal(const struct solved_child *a, const struct solved_child *b) {
    return fragment_id_equal(a->id, b->id) && child_summary_equal(&a->child, &b->child) && a->outer_stack == b->outer_stack && layout_point_equal(a->offset, b->offset) && a->top == b->top && a->child_run == b->child_run && a->fitted == b->fitted && a->contained == b->contained;
}
int solved_child_compare(const struct solved_child *a, const struct solved_child *b) {
    int order = fragment_id_compare(a->id, b->id);
    if (!order) order = child_summary_compare(&a->child, &b->child);
    if (!order) order = (a->outer_stack > b->outer_stack) - (a->outer_stack < b->outer_stack);
    if (!order) order = layout_point_compare(a->offset, b->offset);
    if (!order) order = (a->top > b->top) - (a->top < b->top);
    if (!order) order = (a->child_run > b->child_run) - (a->child_run < b->child_run);
    if (!order) order = (a->fitted > b->fitted) - (a->fitted < b->fitted);
    return order ? order : (a->contained > b->contained) - (a->contained < b->contained);
}
struct lanes_run lanes_run_clone(const struct lanes_run *x) {
    struct lanes_run copy = *x;
    copy.list = child_list_clone(&copy.list);
    copy.state = lane_state_clone(&copy.state);
    copy.items = lane_item_list_clone(&copy.items);
    copy.checkpoints = lane_checkpoint_shared_list_clone(copy.checkpoints);
    return copy;
}
bool lanes_run_equal(const struct lanes_run *a, const struct lanes_run *b) {
    return child_list_equal(&a->list, &b->list) && lane_state_equal(&a->state, &b->state) && lane_item_list_equal(&a->items, &b->items) && lane_checkpoint_shared_list_equal(a->checkpoints, b->checkpoints) && a->contained == b->contained && layout_rect_equal(a->overflow, b->overflow) && a->proved == b->proved && a->serial == b->serial;
}
int lanes_run_compare(const struct lanes_run *a, const struct lanes_run *b) {
    int order = child_list_compare(&a->list, &b->list);
    if (!order) order = lane_state_compare(&a->state, &b->state);
    if (!order) order = lane_item_list_compare(&a->items, &b->items);
    if (!order) order = lane_checkpoint_shared_list_compare(a->checkpoints, b->checkpoints);
    if (!order) order = (a->contained > b->contained) - (a->contained < b->contained);
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    if (!order) order = (a->proved > b->proved) - (a->proved < b->proved);
    return order ? order : (a->serial > b->serial) - (a->serial < b->serial);
}
struct layout_grid_phase layout_grid_phase_clone(const struct layout_grid_phase *x) {
    return *x;
}
bool layout_grid_phase_equal(const struct layout_grid_phase *a, const struct layout_grid_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_GRID_PHASE_PREPARE_REPEAT:
        return a->prepare_repeat == b->prepare_repeat;
    case LAYOUT_GRID_PHASE_SIZE:
        return a->size == b->size;
    case LAYOUT_GRID_PHASE_PREPARE_ROWS:
        return a->prepare_rows == b->prepare_rows;
    case LAYOUT_GRID_PHASE_RECORD_INTRINSIC_ROWS:
        return a->record_intrinsic_rows == b->record_intrinsic_rows;
    case LAYOUT_GRID_PHASE_FORWARD:
        return a->forward.first == b->forward.first && a->forward.second == b->forward.second;
    default:
        return true;
    }
}
int layout_grid_phase_compare(const struct layout_grid_phase *a, const struct layout_grid_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_GRID_PHASE_PREPARE_REPEAT: {
        return (a->prepare_repeat > b->prepare_repeat) - (a->prepare_repeat < b->prepare_repeat);
    }
    case LAYOUT_GRID_PHASE_SIZE: {
        return (a->size > b->size) - (a->size < b->size);
    }
    case LAYOUT_GRID_PHASE_PREPARE_ROWS: {
        return (a->prepare_rows > b->prepare_rows) - (a->prepare_rows < b->prepare_rows);
    }
    case LAYOUT_GRID_PHASE_RECORD_INTRINSIC_ROWS: {
        return (a->record_intrinsic_rows > b->record_intrinsic_rows) - (a->record_intrinsic_rows < b->record_intrinsic_rows);
    }
    case LAYOUT_GRID_PHASE_FORWARD: {
        int order = (a->forward.first > b->forward.first) - (a->forward.first < b->forward.first);
        return order ? order : (a->forward.second > b->forward.second) - (a->forward.second < b->forward.second);
    }
    default:
        return 0;
    }
}
struct row_measure_spec row_measure_spec_clone(const struct row_measure_spec *x) {
    return *x;
}
bool row_measure_spec_equal(const struct row_measure_spec *a, const struct row_measure_spec *b) {
    return constraint_space_equal(&a->space, &b->space) && a->exact_only == b->exact_only && a->fitted_inline == b->fitted_inline;
}
int row_measure_spec_compare(const struct row_measure_spec *a, const struct row_measure_spec *b) {
    int order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = (a->exact_only > b->exact_only) - (a->exact_only < b->exact_only);
    return order ? order : (a->fitted_inline > b->fitted_inline) - (a->fitted_inline < b->fitted_inline);
}
struct row_measured row_measured_clone(const struct row_measured *x) {
    return *x;
}
bool row_measured_equal(const struct row_measured *a, const struct row_measured *b) {
    return fragment_id_equal(a->id, b->id) && row_measure_spec_equal(&a->spec, &b->spec);
}
int row_measured_compare(const struct row_measured *a, const struct row_measured *b) {
    int order = fragment_id_compare(a->id, b->id);
    return order ? order : row_measure_spec_compare(&a->spec, &b->spec);
}
struct row_measure_spec_option row_measure_spec_option_clone(struct row_measure_spec_option x) {
    return x;
}
bool row_measure_spec_option_equal(struct row_measure_spec_option a, struct row_measure_spec_option b) {
    return a.some == b.some && (!a.some || row_measure_spec_equal(&a.value, &b.value));
}
int row_measure_spec_option_compare(struct row_measure_spec_option a, struct row_measure_spec_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return row_measure_spec_compare(&a.value, &b.value);
}
struct contribution_probe contribution_probe_clone(const struct contribution_probe *x) {
    return *x;
}
bool contribution_probe_equal(const struct contribution_probe *a, const struct contribution_probe *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CONTRIBUTION_PROBE_RATIO_COLUMN:
        return ratio_aspect_ratio_equal(a->ratio_column.first, b->ratio_column.first) && constraint_space_equal(&a->ratio_column.second, &b->ratio_column.second);
    case CONTRIBUTION_PROBE_ROW:
        return row_measure_spec_option_equal(a->row, b->row);
    default:
        return true;
    }
}
int contribution_probe_compare(const struct contribution_probe *a, const struct contribution_probe *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CONTRIBUTION_PROBE_RATIO_COLUMN: {
        int order = ratio_aspect_ratio_compare(a->ratio_column.first, b->ratio_column.first);
        return order ? order : constraint_space_compare(&a->ratio_column.second, &b->ratio_column.second);
    }
    case CONTRIBUTION_PROBE_ROW: {
        return row_measure_spec_option_compare(a->row, b->row);
    }
    default:
        return 0;
    }
}
struct position_axis position_axis_clone(const struct position_axis *x) {
    return *x;
}
bool position_axis_equal(const struct position_axis *a, const struct position_axis *b) {
    return layout_unit_equal(a->bounds, b->bounds) && layout_unit_equal(a->origin, b->origin) && layout_unit_x2_equal(&a->beyond, &b->beyond) && layout_unit_option_x2_equal(&a->inset, &b->inset) && layout_unit_option_x2_equal(&a->margin, &b->margin) && layout_unit_equal(a->static_start, b->static_start) && layout_unit_equal(a->static_size, b->static_size) && a->align == b->align && a->safe == b->safe && grid_alignment_equal(a->authored, b->authored) && a->start_is_child_end == b->start_is_child_end && bool_option_equal(a->scrolls, b->scrolls);
}
int position_axis_compare(const struct position_axis *a, const struct position_axis *b) {
    int order = layout_unit_compare(a->bounds, b->bounds);
    if (!order) order = layout_unit_compare(a->origin, b->origin);
    if (!order) order = layout_unit_x2_compare(&a->beyond, &b->beyond);
    if (!order) order = layout_unit_option_x2_compare(&a->inset, &b->inset);
    if (!order) order = layout_unit_option_x2_compare(&a->margin, &b->margin);
    if (!order) order = layout_unit_compare(a->static_start, b->static_start);
    if (!order) order = layout_unit_compare(a->static_size, b->static_size);
    if (!order) order = (a->align > b->align) - (a->align < b->align);
    if (!order) order = (a->safe > b->safe) - (a->safe < b->safe);
    if (!order) order = grid_alignment_compare(a->authored, b->authored);
    if (!order) order = (a->start_is_child_end > b->start_is_child_end) - (a->start_is_child_end < b->start_is_child_end);
    return order ? order : bool_option_compare(a->scrolls, b->scrolls);
}
struct position_axis_x2 position_axis_x2_clone(const struct position_axis_x2 *x) {
    return *x;
}
bool position_axis_x2_equal(const struct position_axis_x2 *a, const struct position_axis_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(position_axis_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int position_axis_x2_compare(const struct position_axis_x2 *a, const struct position_axis_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = position_axis_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct positioned positioned_clone(const struct positioned *x) {
    return *x;
}
bool positioned_equal(const struct positioned *a, const struct positioned *b) {
    return node_key_equal(a->node, b->node) && positioned_fit_equal(&a->fit, &b->fit) && position_axis_x2_equal(&a->axes, &b->axes) && writing_equal(a->writing, b->writing) && layout_unit_x2_equal(&a->parent_size, &b->parent_size) && layout_point_equal(a->parent_offset, b->parent_offset) && layout_sides_equal(a->physical_margins, b->physical_margins) && out_of_flow_option_equal(a->inherited, b->inherited) && positioning_container_equal(&a->containing, &b->containing);
}
int positioned_compare(const struct positioned *a, const struct positioned *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = positioned_fit_compare(&a->fit, &b->fit);
    if (!order) order = position_axis_x2_compare(&a->axes, &b->axes);
    if (!order) order = writing_compare(a->writing, b->writing);
    if (!order) order = layout_unit_x2_compare(&a->parent_size, &b->parent_size);
    if (!order) order = layout_point_compare(a->parent_offset, b->parent_offset);
    if (!order) order = layout_sides_compare(a->physical_margins, b->physical_margins);
    if (!order) order = out_of_flow_option_compare(a->inherited, b->inherited);
    return order ? order : positioning_container_compare(&a->containing, &b->containing);
}
struct layout_grid_pending layout_grid_pending_clone(const struct layout_grid_pending *x) {
    return *x;
}
bool layout_grid_pending_equal(const struct layout_grid_pending *a, const struct layout_grid_pending *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_GRID_PENDING_CONTRIBUTION:
        return a->contribution.first == b->contribution.first && contribution_probe_equal(&a->contribution.second, &b->contribution.second);
    case LAYOUT_GRID_PENDING_FIT_INLINE:
        return a->fit_inline.first == b->fit_inline.first && item_geometry_equal(&a->fit_inline.second, &b->fit_inline.second) && a->fit_inline.third == b->fit_inline.third;
    case LAYOUT_GRID_PENDING_LAYOUT:
        return a->layout.first == b->layout.first && item_geometry_equal(&a->layout.second, &b->layout.second);
    case LAYOUT_GRID_PENDING_STRETCH:
        return a->stretch == b->stretch;
    case LAYOUT_GRID_PENDING_POSITIONED:
        return positioned_equal(&a->positioned, &b->positioned);
    default:
        return true;
    }
}
int layout_grid_pending_compare(const struct layout_grid_pending *a, const struct layout_grid_pending *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_GRID_PENDING_CONTRIBUTION: {
        int order = (a->contribution.first > b->contribution.first) - (a->contribution.first < b->contribution.first);
        return order ? order : contribution_probe_compare(&a->contribution.second, &b->contribution.second);
    }
    case LAYOUT_GRID_PENDING_FIT_INLINE: {
        int order = (a->fit_inline.first > b->fit_inline.first) - (a->fit_inline.first < b->fit_inline.first);
        if (!order) order = item_geometry_compare(&a->fit_inline.second, &b->fit_inline.second);
        return order ? order : (a->fit_inline.third > b->fit_inline.third) - (a->fit_inline.third < b->fit_inline.third);
    }
    case LAYOUT_GRID_PENDING_LAYOUT: {
        int order = (a->layout.first > b->layout.first) - (a->layout.first < b->layout.first);
        return order ? order : item_geometry_compare(&a->layout.second, &b->layout.second);
    }
    case LAYOUT_GRID_PENDING_STRETCH: {
        return (a->stretch > b->stretch) - (a->stretch < b->stretch);
    }
    case LAYOUT_GRID_PENDING_POSITIONED: {
        return positioned_compare(&a->positioned, &b->positioned);
    }
    default:
        return 0;
    }
}
struct grid_baselines grid_baselines_clone(const struct grid_baselines *x) {
    struct grid_baselines copy = *x;
    copy.shared = size_i64_map_x2_x2_clone(&copy.shared);
    return copy;
}
bool grid_baselines_equal(const struct grid_baselines *a, const struct grid_baselines *b) {
    return size_size_pair_layout_unit_pair_option_equal(a->first, b->first) && size_size_pair_layout_unit_pair_option_equal(a->last, b->last) && size_i64_map_x2_x2_equal(&a->shared, &b->shared);
}
int grid_baselines_compare(const struct grid_baselines *a, const struct grid_baselines *b) {
    int order = size_size_pair_layout_unit_pair_option_compare(a->first, b->first);
    if (!order) order = size_size_pair_layout_unit_pair_option_compare(a->last, b->last);
    return order ? order : size_i64_map_x2_x2_compare(&a->shared, &b->shared);
}
struct laid_out_item laid_out_item_clone(const struct laid_out_item *x) {
    return *x;
}
bool laid_out_item_equal(const struct laid_out_item *a, const struct laid_out_item *b) {
    return fragment_id_equal(a->id, b->id) && item_geometry_equal(&a->geometry, &b->geometry);
}
int laid_out_item_compare(const struct laid_out_item *a, const struct laid_out_item *b) {
    int order = fragment_id_compare(a->id, b->id);
    return order ? order : item_geometry_compare(&a->geometry, &b->geometry);
}
struct column_input column_input_clone(struct column_input x) {
    return x;
}
bool column_input_equal(struct column_input a, struct column_input b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case COLUMN_INPUT_CONTENT:
        return min_max_sizes_equal(a.content, b.content);
    case COLUMN_INPUT_ORTHOGONAL:
        return layout_unit_equal(a.orthogonal.first, b.orthogonal.first) && layout_unit_option_equal(a.orthogonal.second, b.orthogonal.second);
    case COLUMN_INPUT_ROW_FIT:
        return layout_unit_equal(a.row_fit.row, b.row_fit.row) && layout_unit_equal(a.row_fit.inline_, b.row_fit.inline_);
    default:
        return true;
    }
}
int column_input_compare(struct column_input a, struct column_input b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case COLUMN_INPUT_CONTENT: {
        return min_max_sizes_compare(a.content, b.content);
    }
    case COLUMN_INPUT_ORTHOGONAL: {
        int order = layout_unit_compare(a.orthogonal.first, b.orthogonal.first);
        return order ? order : layout_unit_option_compare(a.orthogonal.second, b.orthogonal.second);
    }
    case COLUMN_INPUT_ROW_FIT: {
        int order = layout_unit_compare(a.row_fit.row, b.row_fit.row);
        return order ? order : layout_unit_compare(a.row_fit.inline_, b.row_fit.inline_);
    }
    default:
        return 0;
    }
}
struct contribution contribution_clone(const struct contribution *x) {
    return *x;
}
bool contribution_equal(const struct contribution *a, const struct contribution *b) {
    return bool_layout_unit_x2_pair_option_equal(a->baseline, b->baseline) && a->specified_size == b->specified_size && a->cap_automatic_minimum == b->cap_automatic_minimum && layout_unit_equal(a->minimum, b->minimum) && layout_unit_equal(a->authored_minimum, b->authored_minimum) && layout_unit_equal(a->explicit_minimum, b->explicit_minimum) && layout_unit_equal(a->min_content, b->min_content) && layout_unit_equal(a->max_content, b->max_content);
}
int contribution_compare(const struct contribution *a, const struct contribution *b) {
    int order = bool_layout_unit_x2_pair_option_compare(a->baseline, b->baseline);
    if (!order) order = (a->specified_size > b->specified_size) - (a->specified_size < b->specified_size);
    if (!order) order = (a->cap_automatic_minimum > b->cap_automatic_minimum) - (a->cap_automatic_minimum < b->cap_automatic_minimum);
    if (!order) order = layout_unit_compare(a->minimum, b->minimum);
    if (!order) order = layout_unit_compare(a->authored_minimum, b->authored_minimum);
    if (!order) order = layout_unit_compare(a->explicit_minimum, b->explicit_minimum);
    if (!order) order = layout_unit_compare(a->min_content, b->min_content);
    return order ? order : layout_unit_compare(a->max_content, b->max_content);
}
struct bool_contribution_pair bool_contribution_pair_clone(const struct bool_contribution_pair *x) {
    return *x;
}
bool bool_contribution_pair_equal(const struct bool_contribution_pair *a, const struct bool_contribution_pair *b) {
    return a->first == b->first && contribution_equal(&a->second, &b->second);
}
int bool_contribution_pair_compare(const struct bool_contribution_pair *a, const struct bool_contribution_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : contribution_compare(&a->second, &b->second);
}
struct bool_contribution_pair_option bool_contribution_pair_option_clone(struct bool_contribution_pair_option x) {
    return x;
}
bool bool_contribution_pair_option_equal(struct bool_contribution_pair_option a, struct bool_contribution_pair_option b) {
    return a.some == b.some && (!a.some || bool_contribution_pair_equal(&a.value, &b.value));
}
int bool_contribution_pair_option_compare(struct bool_contribution_pair_option a, struct bool_contribution_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_contribution_pair_compare(&a.value, &b.value);
}
struct inline_contribution inline_contribution_clone(const struct inline_contribution *x) {
    return *x;
}
bool inline_contribution_equal(const struct inline_contribution *a, const struct inline_contribution *b) {
    return column_input_equal(a->input, b->input) && contribution_equal(&a->initial, &b->initial) && bool_contribution_pair_option_equal(a->revised, b->revised);
}
int inline_contribution_compare(const struct inline_contribution *a, const struct inline_contribution *b) {
    int order = column_input_compare(a->input, b->input);
    if (!order) order = contribution_compare(&a->initial, &b->initial);
    return order ? order : bool_contribution_pair_option_compare(a->revised, b->revised);
}
struct layout_grid_pending_option layout_grid_pending_option_clone(struct layout_grid_pending_option x) {
    return x;
}
bool layout_grid_pending_option_equal(struct layout_grid_pending_option a, struct layout_grid_pending_option b) {
    return a.some == b.some && (!a.some || layout_grid_pending_equal(&a.value, &b.value));
}
int layout_grid_pending_option_compare(struct layout_grid_pending_option a, struct layout_grid_pending_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_grid_pending_compare(&a.value, &b.value);
}
struct box_geometry_option box_geometry_option_clone(struct box_geometry_option x) {
    return x;
}
bool box_geometry_option_equal(struct box_geometry_option a, struct box_geometry_option b) {
    return a.some == b.some && (!a.some || box_geometry_equal(&a.value, &b.value));
}
int box_geometry_option_compare(struct box_geometry_option a, struct box_geometry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return box_geometry_compare(&a.value, &b.value);
}
struct placement_item_list placement_item_list_clone(struct placement_item_list x) {
    struct placement_item_list copy = COPY(x);
    return copy;
}
bool placement_item_list_equal(struct placement_item_list a, struct placement_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placement_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int placement_item_list_compare(struct placement_item_list a, struct placement_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placement_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct placement_candidate placement_candidate_clone(struct placement_candidate x) {
    return x;
}
bool placement_candidate_equal(struct placement_candidate a, struct placement_candidate b) {
    return i64_x2_equal(&a.start, &b.start) && i64_x2_equal(&a.cell, &b.cell);
}
int placement_candidate_compare(struct placement_candidate a, struct placement_candidate b) {
    int order = i64_x2_compare(&a.start, &b.start);
    return order ? order : i64_x2_compare(&a.cell, &b.cell);
}
struct placement_phase placement_phase_clone(const struct placement_phase *x) {
    return *x;
}
bool placement_phase_equal(const struct placement_phase *a, const struct placement_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PLACEMENT_PHASE_GATHER:
        return a->gather == b->gather;
    case PLACEMENT_PHASE_PROBE:
        return placement_candidate_equal(a->probe, b->probe);
    case PLACEMENT_PHASE_MARK:
        return placement_candidate_equal(a->mark, b->mark);
    default:
        return true;
    }
}
int placement_phase_compare(const struct placement_phase *a, const struct placement_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PLACEMENT_PHASE_GATHER: {
        return (a->gather > b->gather) - (a->gather < b->gather);
    }
    case PLACEMENT_PHASE_PROBE: {
        return placement_candidate_compare(a->probe, b->probe);
    }
    case PLACEMENT_PHASE_MARK: {
        return placement_candidate_compare(a->mark, b->mark);
    }
    default:
        return 0;
    }
}
struct i32_size_pair_placement_item_map i32_size_pair_placement_item_map_clone(struct i32_size_pair_placement_item_map x) {
    struct i32_size_pair_placement_item_map copy = COPY(x);
    return copy;
}
bool i32_size_pair_placement_item_map_equal(struct i32_size_pair_placement_item_map a, struct i32_size_pair_placement_item_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i32_size_pair_equal(a.at[i].key, b.at[i].key) && placement_item_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int i32_size_pair_placement_item_map_compare(struct i32_size_pair_placement_item_map a, struct i32_size_pair_placement_item_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i32_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = placement_item_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct placement_group placement_group_clone(const struct placement_group *x) {
    struct placement_group copy = *x;
    copy.rest = size_list_clone(copy.rest);
    return copy;
}
bool placement_group_equal(const struct placement_group *a, const struct placement_group *b) {
    return size_range_equal(a->first, b->first) && size_list_equal(a->rest, b->rest);
}
int placement_group_compare(const struct placement_group *a, const struct placement_group *b) {
    int order = size_range_compare(a->first, b->first);
    return order ? order : size_list_compare(a->rest, b->rest);
}
struct placement_group_x3 placement_group_x3_clone(const struct placement_group_x3 *x) {
    struct placement_group_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = placement_group_clone(&copy.at[i]);
    return copy;
}
bool placement_group_x3_equal(const struct placement_group_x3 *a, const struct placement_group_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(placement_group_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int placement_group_x3_compare(const struct placement_group_x3 *a, const struct placement_group_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = placement_group_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct placement_occupancy placement_occupancy_clone(const struct placement_occupancy *x) {
    struct placement_occupancy copy = *x;
    copy.narrow = u64_list_clone(copy.narrow);
    copy.wide = size_x2_u64_map_clone(copy.wide);
    return copy;
}
bool placement_occupancy_equal(const struct placement_occupancy *a, const struct placement_occupancy *b) {
    return i64_x2_equal(&a->origin, &b->origin) && u64_list_equal(a->narrow, b->narrow) && size_x2_u64_map_equal(a->wide, b->wide);
}
int placement_occupancy_compare(const struct placement_occupancy *a, const struct placement_occupancy *b) {
    int order = i64_x2_compare(&a->origin, &b->origin);
    if (!order) order = u64_list_compare(a->narrow, b->narrow);
    return order ? order : size_x2_u64_map_compare(a->wide, b->wide);
}
struct placement_grid_placement placement_grid_placement_clone(const struct placement_grid_placement *x) {
    struct placement_grid_placement copy = *x;
    copy.items = placement_item_list_clone(copy.items);
    copy.out_of_flow = node_key_list_clone(copy.out_of_flow);
    copy.coverage = i64_i64_map_option_x2_clone(&copy.coverage);
    copy.children = box_children_clone(&copy.children);
    copy.ordered = i32_size_pair_placement_item_map_clone(copy.ordered);
    copy.order_zero = placement_item_list_clone(copy.order_zero);
    copy.queue = placement_group_x3_clone(&copy.queue);
    copy.occupied = placement_occupancy_clone(&copy.occupied);
    copy.locked_cursor = i64_i64_map_clone(copy.locked_cursor);
    copy.dense_cursor = i64_option_i64_x2_pair_i64_x2_map_clone(copy.dense_cursor);
    return copy;
}
bool placement_grid_placement_equal(const struct placement_grid_placement *a, const struct placement_grid_placement *b) {
    return placement_item_list_equal(a->items, b->items) && a->has_table_cells == b->has_table_cells && a->table == b->table && a->has_table_parts == b->has_table_parts && a->measure_intrinsic_rows == b->measure_intrinsic_rows && types_writing_mode_option_equal(a->intrinsic_grid_mode, b->intrinsic_grid_mode) && node_key_list_equal(a->out_of_flow, b->out_of_flow) && i64_x2_equal(&a->explicit, &b->explicit) && i64_option_x2_equal(&a->last, &b->last) && a->max_tracks == b->max_tracks && i64_x2_equal(&a->first, &b->first) && i64_x2_equal(&a->end, &b->end) && i64_i64_map_option_x2_equal(&a->coverage, &b->coverage) && box_children_equal(&a->children, &b->children) && placement_phase_equal(&a->phase, &b->phase) && i32_size_pair_placement_item_map_equal(a->ordered, b->ordered) && placement_item_list_equal(a->order_zero, b->order_zero) && a->order_zero_cursor == b->order_zero_cursor && placement_group_x3_equal(&a->queue, &b->queue) && a->group == b->group && a->index == b->index && placement_occupancy_equal(&a->occupied, &b->occupied) && i64_i64_map_equal(a->locked_cursor, b->locked_cursor) && i64_option_i64_x2_pair_i64_x2_map_equal(a->dense_cursor, b->dense_cursor) && a->max_auto_span == b->max_auto_span && a->minor == b->minor && a->dense == b->dense && i64_x2_equal(&a->cursor, &b->cursor) && a->lanes == b->lanes && a->reordered == b->reordered;
}
int placement_grid_placement_compare(const struct placement_grid_placement *a, const struct placement_grid_placement *b) {
    int order = placement_item_list_compare(a->items, b->items);
    if (!order) order = (a->has_table_cells > b->has_table_cells) - (a->has_table_cells < b->has_table_cells);
    if (!order) order = (a->table > b->table) - (a->table < b->table);
    if (!order) order = (a->has_table_parts > b->has_table_parts) - (a->has_table_parts < b->has_table_parts);
    if (!order) order = (a->measure_intrinsic_rows > b->measure_intrinsic_rows) - (a->measure_intrinsic_rows < b->measure_intrinsic_rows);
    if (!order) order = types_writing_mode_option_compare(a->intrinsic_grid_mode, b->intrinsic_grid_mode);
    if (!order) order = node_key_list_compare(a->out_of_flow, b->out_of_flow);
    if (!order) order = i64_x2_compare(&a->explicit, &b->explicit);
    if (!order) order = i64_option_x2_compare(&a->last, &b->last);
    if (!order) order = (a->max_tracks > b->max_tracks) - (a->max_tracks < b->max_tracks);
    if (!order) order = i64_x2_compare(&a->first, &b->first);
    if (!order) order = i64_x2_compare(&a->end, &b->end);
    if (!order) order = i64_i64_map_option_x2_compare(&a->coverage, &b->coverage);
    if (!order) order = box_children_compare(&a->children, &b->children);
    if (!order) order = placement_phase_compare(&a->phase, &b->phase);
    if (!order) order = i32_size_pair_placement_item_map_compare(a->ordered, b->ordered);
    if (!order) order = placement_item_list_compare(a->order_zero, b->order_zero);
    if (!order) order = (a->order_zero_cursor > b->order_zero_cursor) - (a->order_zero_cursor < b->order_zero_cursor);
    if (!order) order = placement_group_x3_compare(&a->queue, &b->queue);
    if (!order) order = (a->group > b->group) - (a->group < b->group);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = placement_occupancy_compare(&a->occupied, &b->occupied);
    if (!order) order = i64_i64_map_compare(a->locked_cursor, b->locked_cursor);
    if (!order) order = i64_option_i64_x2_pair_i64_x2_map_compare(a->dense_cursor, b->dense_cursor);
    if (!order) order = (a->max_auto_span > b->max_auto_span) - (a->max_auto_span < b->max_auto_span);
    if (!order) order = (a->minor > b->minor) - (a->minor < b->minor);
    if (!order) order = (a->dense > b->dense) - (a->dense < b->dense);
    if (!order) order = i64_x2_compare(&a->cursor, &b->cursor);
    if (!order) order = (a->lanes > b->lanes) - (a->lanes < b->lanes);
    return order ? order : (a->reordered > b->reordered) - (a->reordered < b->reordered);
}
struct placement_grid_placement_option placement_grid_placement_option_clone(struct placement_grid_placement_option x) {
    struct placement_grid_placement_option copy = x;
    if (copy.some) copy.value = placement_grid_placement_clone(&copy.value);
    return copy;
}
bool placement_grid_placement_option_equal(struct placement_grid_placement_option a, struct placement_grid_placement_option b) {
    return a.some == b.some && (!a.some || placement_grid_placement_equal(&a.value, &b.value));
}
int placement_grid_placement_option_compare(struct placement_grid_placement_option a, struct placement_grid_placement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return placement_grid_placement_compare(&a.value, &b.value);
}
struct repeat_plan repeat_plan_clone(const struct repeat_plan *x) {
    return *x;
}
bool repeat_plan_equal(const struct repeat_plan *a, const struct repeat_plan *b) {
    return a->index == b->index && a->explicit_size == b->explicit_size && a->repeat_size == b->repeat_size && a->expanded == b->expanded;
}
int repeat_plan_compare(const struct repeat_plan *a, const struct repeat_plan *b) {
    int order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->explicit_size > b->explicit_size) - (a->explicit_size < b->explicit_size);
    if (!order) order = (a->repeat_size > b->repeat_size) - (a->repeat_size < b->repeat_size);
    return order ? order : (a->expanded > b->expanded) - (a->expanded < b->expanded);
}
struct repeat_plan_x2 repeat_plan_x2_clone(const struct repeat_plan_x2 *x) {
    return *x;
}
bool repeat_plan_x2_equal(const struct repeat_plan_x2 *a, const struct repeat_plan_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(repeat_plan_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int repeat_plan_x2_compare(const struct repeat_plan_x2 *a, const struct repeat_plan_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = repeat_plan_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct track_prefix_list track_prefix_list_clone(struct track_prefix_list x) {
    struct track_prefix_list copy = COPY(x);
    return copy;
}
bool track_prefix_list_equal(struct track_prefix_list a, struct track_prefix_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(track_prefix_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int track_prefix_list_compare(struct track_prefix_list a, struct track_prefix_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = track_prefix_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_contribution_pair_list size_range_contribution_pair_list_clone(struct size_range_contribution_pair_list x) {
    struct size_range_contribution_pair_list copy = COPY(x);
    return copy;
}
bool size_range_contribution_pair_list_equal(struct size_range_contribution_pair_list a, struct size_range_contribution_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_contribution_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_range_contribution_pair_list_compare(struct size_range_contribution_pair_list a, struct size_range_contribution_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_contribution_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_size_pair_size_range_contribution_pair_list_pair_list bool_size_pair_size_range_contribution_pair_list_pair_list_clone(struct bool_size_pair_size_range_contribution_pair_list_pair_list x) {
    struct bool_size_pair_size_range_contribution_pair_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = bool_size_pair_size_range_contribution_pair_list_pair_clone(item);
    return copy;
}
bool bool_size_pair_size_range_contribution_pair_list_pair_list_equal(struct bool_size_pair_size_range_contribution_pair_list_pair_list a, struct bool_size_pair_size_range_contribution_pair_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_size_pair_size_range_contribution_pair_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bool_size_pair_size_range_contribution_pair_list_pair_list_compare(struct bool_size_pair_size_range_contribution_pair_list_pair_list a, struct bool_size_pair_size_range_contribution_pair_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_size_pair_size_range_contribution_pair_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct spread spread_clone(const struct spread *x) {
    return *x;
}
bool spread_equal(const struct spread *a, const struct spread *b) {
    return a->first == b->first && a->end == b->end && a->cursor == b->cursor && a->stage == b->stage && a->flexible == b->flexible && a->group == b->group && a->space == b->space && a->affected == b->affected && a->factor_sum == b->factor_sum && a->weight == b->weight && a->next_weight == b->next_weight && a->prefix == b->prefix && a->distributed == b->distributed && a->applied == b->applied && a->targets == b->targets && a->phase == b->phase;
}
int spread_compare(const struct spread *a, const struct spread *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = (a->stage > b->stage) - (a->stage < b->stage);
    if (!order) order = (a->flexible > b->flexible) - (a->flexible < b->flexible);
    if (!order) order = (a->group > b->group) - (a->group < b->group);
    if (!order) order = (a->space > b->space) - (a->space < b->space);
    if (!order) order = (a->affected > b->affected) - (a->affected < b->affected);
    if (!order) order = (a->factor_sum > b->factor_sum) - (a->factor_sum < b->factor_sum);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->next_weight > b->next_weight) - (a->next_weight < b->next_weight);
    if (!order) order = (a->prefix > b->prefix) - (a->prefix < b->prefix);
    if (!order) order = (a->distributed > b->distributed) - (a->distributed < b->distributed);
    if (!order) order = (a->applied > b->applied) - (a->applied < b->applied);
    if (!order) order = (a->targets > b->targets) - (a->targets < b->targets);
    return order ? order : (a->phase > b->phase) - (a->phase < b->phase);
}
struct spread_option spread_option_clone(struct spread_option x) {
    return x;
}
bool spread_option_equal(struct spread_option a, struct spread_option b) {
    return a.some == b.some && (!a.some || spread_equal(&a.value, &b.value));
}
int spread_option_compare(struct spread_option a, struct spread_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return spread_compare(&a.value, &b.value);
}
struct spread_entry_list spread_entry_list_clone(struct spread_entry_list x) {
    struct spread_entry_list copy = COPY(x);
    return copy;
}
bool spread_entry_list_equal(struct spread_entry_list a, struct spread_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(spread_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int spread_entry_list_compare(struct spread_entry_list a, struct spread_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = spread_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct planned_tracks planned_tracks_clone(const struct planned_tracks *x) {
    struct planned_tracks copy = *x;
    copy.vals = i64_list_clone(copy.vals);
    copy.stamp = u32_list_clone(copy.stamp);
    copy.dirty = size_list_clone(copy.dirty);
    copy.entries = spread_entry_list_clone(copy.entries);
    return copy;
}
bool planned_tracks_equal(const struct planned_tracks *a, const struct planned_tracks *b) {
    return i64_list_equal(a->vals, b->vals) && u32_list_equal(a->stamp, b->stamp) && size_list_equal(a->dirty, b->dirty) && spread_entry_list_equal(a->entries, b->entries) && a->gen == b->gen;
}
int planned_tracks_compare(const struct planned_tracks *a, const struct planned_tracks *b) {
    int order = i64_list_compare(a->vals, b->vals);
    if (!order) order = u32_list_compare(a->stamp, b->stamp);
    if (!order) order = size_list_compare(a->dirty, b->dirty);
    if (!order) order = spread_entry_list_compare(a->entries, b->entries);
    return order ? order : (a->gen > b->gen) - (a->gen < b->gen);
}
struct fraction fraction_clone(struct fraction x) {
    return x;
}
bool fraction_equal(struct fraction a, struct fraction b) {
    return a.numerator == b.numerator && a.denominator == b.denominator;
}
int fraction_compare(struct fraction a, struct fraction b) {
    int order = (a.numerator > b.numerator) - (a.numerator < b.numerator);
    return order ? order : (a.denominator > b.denominator) - (a.denominator < b.denominator);
}
struct fraction_option fraction_option_clone(struct fraction_option x) {
    return x;
}
bool fraction_option_equal(struct fraction_option a, struct fraction_option b) {
    return a.some == b.some && (!a.some || fraction_equal(a.value, b.value));
}
int fraction_option_compare(struct fraction_option a, struct fraction_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fraction_compare(a.value, b.value);
}
struct find_fr find_fr_clone(const struct find_fr *x) {
    return *x;
}
bool find_fr_equal(const struct find_fr *a, const struct find_fr *b) {
    return size_range_equal(a->range, b->range) && a->index == b->index && a->remaining == b->remaining && a->weights == b->weights && fraction_option_equal(a->fraction, b->fraction) && a->changed == b->changed;
}
int find_fr_compare(const struct find_fr *a, const struct find_fr *b) {
    int order = size_range_compare(a->range, b->range);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->remaining > b->remaining) - (a->remaining < b->remaining);
    if (!order) order = (a->weights > b->weights) - (a->weights < b->weights);
    if (!order) order = fraction_option_compare(a->fraction, b->fraction);
    return order ? order : (a->changed > b->changed) - (a->changed < b->changed);
}
struct find_fr_option find_fr_option_clone(struct find_fr_option x) {
    return x;
}
bool find_fr_option_equal(struct find_fr_option a, struct find_fr_option b) {
    return a.some == b.some && (!a.some || find_fr_equal(&a.value, &b.value));
}
int find_fr_option_compare(struct find_fr_option a, struct find_fr_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return find_fr_compare(&a.value, &b.value);
}
struct fr_remainder fr_remainder_clone(const struct fr_remainder *x) {
    return *x;
}
bool fr_remainder_equal(const struct fr_remainder *a, const struct fr_remainder *b) {
    return a->value == b->value;
}
int fr_remainder_compare(const struct fr_remainder *a, const struct fr_remainder *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct track_fit track_fit_clone(const struct track_fit *x) {
    struct track_fit copy = *x;
    copy.flex_items = size_range_layout_unit_pair_list_clone(copy.flex_items);
    copy.nonzero_flex = u32_list_clone(copy.nonzero_flex);
    return copy;
}
bool track_fit_equal(const struct track_fit *a, const struct track_fit *b) {
    return a->phase == b->phase && a->flexible == b->flexible && size_range_layout_unit_pair_list_equal(a->flex_items, b->flex_items) && find_fr_option_equal(a->find_fr, b->find_fr) && u32_list_equal(a->nonzero_flex, b->nonzero_flex) && fraction_equal(a->fraction, b->fraction) && fr_remainder_equal(&a->fr_remainder, &b->fr_remainder) && a->index == b->index && layout_sum_equal(a->base_sum, b->base_sum) && a->growth_count == b->growth_count && a->next_growth_count == b->next_growth_count && a->auto_count == b->auto_count && a->free == b->free && a->distributed == b->distributed && a->prefix == b->prefix && a->grown == b->grown && a->offset == b->offset && layout_unit_equal(a->gap, b->gap) && layout_unit_option_equal(a->basis, b->basis) && layout_unit_equal(a->min, b->min) && layout_unit_equal(a->max, b->max) && a->min_content == b->min_content && a->align == b->align && a->ratio_minimum == b->ratio_minimum && bool_x2_equal(&a->intrinsic_bounds, &b->intrinsic_bounds) && a->active_count == b->active_count && a->leading_collapsed == b->leading_collapsed && layout_unit_equal(a->inner, b->inner);
}
int track_fit_compare(const struct track_fit *a, const struct track_fit *b) {
    int order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = (a->flexible > b->flexible) - (a->flexible < b->flexible);
    if (!order) order = size_range_layout_unit_pair_list_compare(a->flex_items, b->flex_items);
    if (!order) order = find_fr_option_compare(a->find_fr, b->find_fr);
    if (!order) order = u32_list_compare(a->nonzero_flex, b->nonzero_flex);
    if (!order) order = fraction_compare(a->fraction, b->fraction);
    if (!order) order = fr_remainder_compare(&a->fr_remainder, &b->fr_remainder);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = layout_sum_compare(a->base_sum, b->base_sum);
    if (!order) order = (a->growth_count > b->growth_count) - (a->growth_count < b->growth_count);
    if (!order) order = (a->next_growth_count > b->next_growth_count) - (a->next_growth_count < b->next_growth_count);
    if (!order) order = (a->auto_count > b->auto_count) - (a->auto_count < b->auto_count);
    if (!order) order = (a->free > b->free) - (a->free < b->free);
    if (!order) order = (a->distributed > b->distributed) - (a->distributed < b->distributed);
    if (!order) order = (a->prefix > b->prefix) - (a->prefix < b->prefix);
    if (!order) order = (a->grown > b->grown) - (a->grown < b->grown);
    if (!order) order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = layout_unit_compare(a->gap, b->gap);
    if (!order) order = layout_unit_option_compare(a->basis, b->basis);
    if (!order) order = layout_unit_compare(a->min, b->min);
    if (!order) order = layout_unit_compare(a->max, b->max);
    if (!order) order = (a->min_content > b->min_content) - (a->min_content < b->min_content);
    if (!order) order = (a->align > b->align) - (a->align < b->align);
    if (!order) order = (a->ratio_minimum > b->ratio_minimum) - (a->ratio_minimum < b->ratio_minimum);
    if (!order) order = bool_x2_compare(&a->intrinsic_bounds, &b->intrinsic_bounds);
    if (!order) order = (a->active_count > b->active_count) - (a->active_count < b->active_count);
    if (!order) order = (a->leading_collapsed > b->leading_collapsed) - (a->leading_collapsed < b->leading_collapsed);
    return order ? order : layout_unit_compare(a->inner, b->inner);
}
struct axis_sizing axis_sizing_clone(const struct axis_sizing *x) {
    struct axis_sizing copy = *x;
    copy.tracks = tracks_track_list_clone(copy.tracks);
    copy.counts = track_prefix_list_clone(copy.counts);
    copy.single_nonflex = size_range_contribution_pair_list_clone(copy.single_nonflex);
    copy.single_flex = size_range_contribution_pair_list_clone(copy.single_flex);
    copy.span_groups = bool_size_pair_size_range_contribution_pair_list_pair_list_clone(copy.span_groups);
    copy.single_nonflex_slot = u32_list_clone(copy.single_nonflex_slot);
    copy.single_flex_slot = u32_list_clone(copy.single_flex_slot);
    copy.single_flex_item_slot = u32_list_clone(copy.single_flex_item_slot);
    copy.baselines = size_range_contribution_pair_list_clone(copy.baselines);
    copy.baseline_groups = layout_unit_x2_list_clone(copy.baseline_groups);
    copy.sized_baselines = bool_x2_list_option_clone(copy.sized_baselines);
    copy.group = size_range_contribution_pair_list_clone(copy.group);
    copy.planned = planned_tracks_clone(&copy.planned);
    copy.table = copy.table ? BOX(table_tracks_clone(copy.table)) : nullptr;
    copy.fit = track_fit_clone(&copy.fit);
    return copy;
}
bool axis_sizing_equal(const struct axis_sizing *a, const struct axis_sizing *b) {
    return a->phase == b->phase && a->first == b->first && a->count == b->count && tracks_track_list_equal(a->tracks, b->tracks) && a->track_flags == b->track_flags && track_prefix_list_equal(a->counts, b->counts) && size_range_contribution_pair_list_equal(a->single_nonflex, b->single_nonflex) && size_range_contribution_pair_list_equal(a->single_flex, b->single_flex) && bool_size_pair_size_range_contribution_pair_list_pair_list_equal(a->span_groups, b->span_groups) && a->groups_sorted == b->groups_sorted && u32_list_equal(a->single_nonflex_slot, b->single_nonflex_slot) && u32_list_equal(a->single_flex_slot, b->single_flex_slot) && u32_list_equal(a->single_flex_item_slot, b->single_flex_item_slot) && a->has_spanning_flex == b->has_spanning_flex && size_range_contribution_pair_list_equal(a->baselines, b->baselines) && layout_unit_x2_list_equal(a->baseline_groups, b->baseline_groups) && bool_x2_list_option_equal(a->sized_baselines, b->sized_baselines) && bool_size_pair_equal(a->group_key, b->group_key) && a->group_serial == b->group_serial && size_range_contribution_pair_list_equal(a->group, b->group) && a->group_index == b->group_index && a->intrinsic_stage == b->intrinsic_stage && spread_option_equal(a->spread, b->spread) && planned_tracks_equal(&a->planned, &b->planned) && a->index == b->index && i64_range_option_equal(a->fit_range, b->fit_range) && a->covered == b->covered && a->cyclic_percentages == b->cyclic_percentages && a->used_by_columns == b->used_by_columns && (a->table == b->table || (a->table && b->table && table_tracks_equal(a->table, b->table))) && track_fit_equal(&a->fit, &b->fit);
}
int axis_sizing_compare(const struct axis_sizing *a, const struct axis_sizing *b) {
    int order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    if (!order) order = tracks_track_list_compare(a->tracks, b->tracks);
    if (!order) order = (a->track_flags > b->track_flags) - (a->track_flags < b->track_flags);
    if (!order) order = track_prefix_list_compare(a->counts, b->counts);
    if (!order) order = size_range_contribution_pair_list_compare(a->single_nonflex, b->single_nonflex);
    if (!order) order = size_range_contribution_pair_list_compare(a->single_flex, b->single_flex);
    if (!order) order = bool_size_pair_size_range_contribution_pair_list_pair_list_compare(a->span_groups, b->span_groups);
    if (!order) order = (a->groups_sorted > b->groups_sorted) - (a->groups_sorted < b->groups_sorted);
    if (!order) order = u32_list_compare(a->single_nonflex_slot, b->single_nonflex_slot);
    if (!order) order = u32_list_compare(a->single_flex_slot, b->single_flex_slot);
    if (!order) order = u32_list_compare(a->single_flex_item_slot, b->single_flex_item_slot);
    if (!order) order = (a->has_spanning_flex > b->has_spanning_flex) - (a->has_spanning_flex < b->has_spanning_flex);
    if (!order) order = size_range_contribution_pair_list_compare(a->baselines, b->baselines);
    if (!order) order = layout_unit_x2_list_compare(a->baseline_groups, b->baseline_groups);
    if (!order) order = bool_x2_list_option_compare(a->sized_baselines, b->sized_baselines);
    if (!order) order = bool_size_pair_compare(a->group_key, b->group_key);
    if (!order) order = (a->group_serial > b->group_serial) - (a->group_serial < b->group_serial);
    if (!order) order = size_range_contribution_pair_list_compare(a->group, b->group);
    if (!order) order = (a->group_index > b->group_index) - (a->group_index < b->group_index);
    if (!order) order = (a->intrinsic_stage > b->intrinsic_stage) - (a->intrinsic_stage < b->intrinsic_stage);
    if (!order) order = spread_option_compare(a->spread, b->spread);
    if (!order) order = planned_tracks_compare(&a->planned, &b->planned);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = i64_range_option_compare(a->fit_range, b->fit_range);
    if (!order) order = (a->covered > b->covered) - (a->covered < b->covered);
    if (!order) order = (a->cyclic_percentages > b->cyclic_percentages) - (a->cyclic_percentages < b->cyclic_percentages);
    if (!order) order = (a->used_by_columns > b->used_by_columns) - (a->used_by_columns < b->used_by_columns);
    if (!order) order = (!a->table || !b->table ? !!a->table - !!b->table : table_tracks_compare(a->table, b->table));
    return order ? order : track_fit_compare(&a->fit, &b->fit);
}
struct axis_sizing_option axis_sizing_option_clone(struct axis_sizing_option x) {
    struct axis_sizing_option copy = x;
    if (copy.some) copy.value = axis_sizing_clone(&copy.value);
    return copy;
}
bool axis_sizing_option_equal(struct axis_sizing_option a, struct axis_sizing_option b) {
    return a.some == b.some && (!a.some || axis_sizing_equal(&a.value, &b.value));
}
int axis_sizing_option_compare(struct axis_sizing_option a, struct axis_sizing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return axis_sizing_compare(&a.value, &b.value);
}
struct axis_sizing_option_x2 axis_sizing_option_x2_clone(const struct axis_sizing_option_x2 *x) {
    struct axis_sizing_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = axis_sizing_option_clone(copy.at[i]);
    return copy;
}
bool axis_sizing_option_x2_equal(const struct axis_sizing_option_x2 *a, const struct axis_sizing_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(axis_sizing_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int axis_sizing_option_x2_compare(const struct axis_sizing_option_x2 *a, const struct axis_sizing_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = axis_sizing_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_inline_contribution_pair_list size_inline_contribution_pair_list_clone(struct size_inline_contribution_pair_list x) {
    struct size_inline_contribution_pair_list copy = COPY(x);
    return copy;
}
bool size_inline_contribution_pair_list_equal(struct size_inline_contribution_pair_list a, struct size_inline_contribution_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_inline_contribution_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_inline_contribution_pair_list_compare(struct size_inline_contribution_pair_list a, struct size_inline_contribution_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_inline_contribution_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct column_review_option column_review_option_clone(struct column_review_option x) {
    return x;
}
bool column_review_option_equal(struct column_review_option a, struct column_review_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int column_review_option_compare(struct column_review_option a, struct column_review_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct child_fragments child_fragments_clone(const struct child_fragments *x) {
    struct child_fragments copy = *x;
    copy.arena = fragment_arena_option_clone(copy.arena);
    copy.retained = fragment_id_list_clone(copy.retained);
    return copy;
}
bool child_fragments_equal(const struct child_fragments *a, const struct child_fragments *b) {
    return fragment_arena_option_equal(a->arena, b->arena) && fragment_id_list_equal(a->retained, b->retained) && fragment_id_option_equal(a->root, b->root);
}
int child_fragments_compare(const struct child_fragments *a, const struct child_fragments *b) {
    int order = fragment_arena_option_compare(a->arena, b->arena);
    if (!order) order = fragment_id_list_compare(a->retained, b->retained);
    return order ? order : fragment_id_option_compare(a->root, b->root);
}
struct laid_out_item_list laid_out_item_list_clone(struct laid_out_item_list x) {
    struct laid_out_item_list copy = COPY(x);
    return copy;
}
bool laid_out_item_list_equal(struct laid_out_item_list a, struct laid_out_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(laid_out_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int laid_out_item_list_compare(struct laid_out_item_list a, struct laid_out_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = laid_out_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct row_measured_option_list row_measured_option_list_clone(struct row_measured_option_list x) {
    struct row_measured_option_list copy = COPY(x);
    return copy;
}
bool row_measured_option_list_equal(struct row_measured_option_list a, struct row_measured_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(row_measured_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int row_measured_option_list_compare(struct row_measured_option_list a, struct row_measured_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = row_measured_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grid_frame grid_frame_clone(const struct grid_frame *x) {
    struct grid_frame copy = *x;
    copy.placement = placement_grid_placement_option_clone(copy.placement);
    copy.axes = axis_sizing_option_x2_clone(&copy.axes);
    copy.inline_contributions = size_inline_contribution_pair_list_clone(copy.inline_contributions);
    copy.refs = child_fragments_clone(&copy.refs);
    copy.laid_out = laid_out_item_list_clone(copy.laid_out);
    copy.row_measured = row_measured_option_list_clone(copy.row_measured);
    copy.children = child_list_clone(&copy.children);
    copy.out_of_flow = out_of_flow_list_clone(copy.out_of_flow);
    copy.positioned = out_of_flow_list_clone(copy.positioned);
    copy.baselines = grid_baselines_clone(&copy.baselines);
    copy.lanes = copy.lanes ? BOX(lanes_clone(copy.lanes)) : nullptr;
    return copy;
}
bool grid_frame_equal(const struct grid_frame *a, const struct grid_frame *b) {
    return a->children_of == b->children_of && question_kind_equal(&a->kind, &b->kind) && layout_grid_phase_equal(&a->phase, &b->phase) && layout_grid_pending_option_equal(a->pending, b->pending) && box_geometry_option_equal(a->geometry, b->geometry) && placement_grid_placement_option_equal(a->placement, b->placement) && repeat_plan_x2_equal(&a->repeats, &b->repeats) && axis_sizing_option_x2_equal(&a->axes, &b->axes) && layout_unit_option_equal(a->intrinsic_min, b->intrinsic_min) && size_inline_contribution_pair_list_equal(a->inline_contributions, b->inline_contributions) && a->inline_cursor == b->inline_cursor && column_review_option_equal(a->column_review, b->column_review) && a->reviewed_columns == b->reviewed_columns && a->repeat_columns == b->repeat_columns && a->repeated_for_intrinsic == b->repeated_for_intrinsic && a->index == b->index && child_fragments_equal(&a->refs, &b->refs) && laid_out_item_list_equal(a->laid_out, b->laid_out) && a->laid_out_held_from == b->laid_out_held_from && row_measured_option_list_equal(a->row_measured, b->row_measured) && child_list_equal(&a->children, &b->children) && out_of_flow_list_equal(a->out_of_flow, b->out_of_flow) && out_of_flow_list_equal(a->positioned, b->positioned) && grid_baselines_equal(&a->baselines, &b->baselines) && layout_rect_equal(a->overflow, b->overflow) && scroll_content_option_equal(a->scroll_content, b->scroll_content) && a->measured_block == b->measured_block && (a->lanes == b->lanes || (a->lanes && b->lanes && lanes_equal(a->lanes, b->lanes)));
}
int grid_frame_compare(const struct grid_frame *a, const struct grid_frame *b) {
    int order = 0;
    if (!order) order = question_kind_compare(&a->kind, &b->kind);
    if (!order) order = layout_grid_phase_compare(&a->phase, &b->phase);
    if (!order) order = layout_grid_pending_option_compare(a->pending, b->pending);
    if (!order) order = box_geometry_option_compare(a->geometry, b->geometry);
    if (!order) order = placement_grid_placement_option_compare(a->placement, b->placement);
    if (!order) order = repeat_plan_x2_compare(&a->repeats, &b->repeats);
    if (!order) order = axis_sizing_option_x2_compare(&a->axes, &b->axes);
    if (!order) order = layout_unit_option_compare(a->intrinsic_min, b->intrinsic_min);
    if (!order) order = size_inline_contribution_pair_list_compare(a->inline_contributions, b->inline_contributions);
    if (!order) order = (a->inline_cursor > b->inline_cursor) - (a->inline_cursor < b->inline_cursor);
    if (!order) order = column_review_option_compare(a->column_review, b->column_review);
    if (!order) order = (a->reviewed_columns > b->reviewed_columns) - (a->reviewed_columns < b->reviewed_columns);
    if (!order) order = (a->repeat_columns > b->repeat_columns) - (a->repeat_columns < b->repeat_columns);
    if (!order) order = (a->repeated_for_intrinsic > b->repeated_for_intrinsic) - (a->repeated_for_intrinsic < b->repeated_for_intrinsic);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = child_fragments_compare(&a->refs, &b->refs);
    if (!order) order = laid_out_item_list_compare(a->laid_out, b->laid_out);
    if (!order) order = (a->laid_out_held_from > b->laid_out_held_from) - (a->laid_out_held_from < b->laid_out_held_from);
    if (!order) order = row_measured_option_list_compare(a->row_measured, b->row_measured);
    if (!order) order = child_list_compare(&a->children, &b->children);
    if (!order) order = out_of_flow_list_compare(a->out_of_flow, b->out_of_flow);
    if (!order) order = out_of_flow_list_compare(a->positioned, b->positioned);
    if (!order) order = grid_baselines_compare(&a->baselines, &b->baselines);
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    if (!order) order = scroll_content_option_compare(a->scroll_content, b->scroll_content);
    if (!order) order = (a->measured_block > b->measured_block) - (a->measured_block < b->measured_block);
    return order ? order : (!a->lanes || !b->lanes ? !!a->lanes - !!b->lanes : lanes_compare(a->lanes, b->lanes));
}
struct placement_item placement_item_clone(const struct placement_item *x) {
    return *x;
}
bool placement_item_equal(const struct placement_item *a, const struct placement_item *b) {
    return node_key_equal(a->node, b->node) && i64_option_x2_equal(&a->definite, &b->definite) && i64_x2_equal(&a->start, &b->start) && i64_x2_equal(&a->span, &b->span);
}
int placement_item_compare(const struct placement_item *a, const struct placement_item *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = i64_option_x2_compare(&a->definite, &b->definite);
    if (!order) order = i64_x2_compare(&a->start, &b->start);
    return order ? order : i64_x2_compare(&a->span, &b->span);
}
struct prebuilts_guard prebuilts_guard_clone(const struct prebuilts_guard *x) {
    return *x;
}
bool prebuilts_guard_equal(const struct prebuilts_guard *a, const struct prebuilts_guard *b) {
    return (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && a->slots == b->slots;
}
int prebuilts_guard_compare(const struct prebuilts_guard *a, const struct prebuilts_guard *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    return order ? order : 0;
}
struct item_cell item_cell_clone(struct item_cell x) {
    return x;
}
bool item_cell_equal(struct item_cell a, struct item_cell b) {
    return a.row_start == b.row_start && a.row_end == b.row_end && a.col_start == b.col_start && a.col_end == b.col_end;
}
int item_cell_compare(struct item_cell a, struct item_cell b) {
    int order = (a.row_start > b.row_start) - (a.row_start < b.row_start);
    if (!order) order = (a.row_end > b.row_end) - (a.row_end < b.row_end);
    if (!order) order = (a.col_start > b.col_start) - (a.col_start < b.col_start);
    return order ? order : (a.col_end > b.col_end) - (a.col_end < b.col_end);
}
struct patched_item patched_item_clone(const struct patched_item *x) {
    return *x;
}
bool patched_item_equal(const struct patched_item *a, const struct patched_item *b) {
    return fragment_id_equal(a->id, b->id) && child_summary_equal(&a->child, &b->child) && layout_point_equal(a->offset, b->offset) && a->run == b->run && a->in_slot == b->in_slot && a->fitted == b->fitted;
}
int patched_item_compare(const struct patched_item *a, const struct patched_item *b) {
    int order = fragment_id_compare(a->id, b->id);
    if (!order) order = child_summary_compare(&a->child, &b->child);
    if (!order) order = layout_point_compare(a->offset, b->offset);
    if (!order) order = (a->run > b->run) - (a->run < b->run);
    if (!order) order = (a->in_slot > b->in_slot) - (a->in_slot < b->in_slot);
    return order ? order : (a->fitted > b->fitted) - (a->fitted < b->fitted);
}
struct item_cell_list item_cell_list_clone(struct item_cell_list x) {
    struct item_cell_list copy = COPY(x);
    return copy;
}
bool item_cell_list_equal(struct item_cell_list a, struct item_cell_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(item_cell_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int item_cell_list_compare(struct item_cell_list a, struct item_cell_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = item_cell_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct patch_env patch_env_clone(const struct patch_env *x) {
    struct patch_env copy = *x;
    copy.cols = tracks_track_list_clone(copy.cols);
    copy.kids = node_key_list_clone(copy.kids);
    copy.cells = item_cell_list_clone(copy.cells);
    copy.dirty = size_list_clone(copy.dirty);
    copy.dirty_flags = bool_bool_pair_list_clone(copy.dirty_flags);
    return copy;
}
bool patch_env_equal(const struct patch_env *a, const struct patch_env *b) {
    return (a->ctx == b->ctx || (a->ctx && b->ctx && step_context_equal(a->ctx, b->ctx))) && (a->sp == b->sp || (a->sp && b->sp && constraint_space_equal(a->sp, b->sp))) && (a->info == b->info || (a->info && b->info && node_info_equal(a->info, b->info))) && (a->s == b->s || (a->s && b->s && style_box_style_equal(a->s, b->s))) && (a->geom == b->geom || (a->geom && b->geom && box_geometry_equal(a->geom, b->geom))) && tracks_track_list_equal(a->cols, b->cols) && (a->calc == b->calc || (a->calc && b->calc && calc_table_equal(a->calc, b->calc))) && fragment_id_equal(a->pf, b->pf) && item_solvers_equal(&a->solvers, &b->solvers) && u64_option_equal(a->prev_serial, b->prev_serial) && node_key_list_equal(a->kids, b->kids) && item_cell_list_equal(a->cells, b->cells) && size_list_equal(a->dirty, b->dirty) && bool_bool_pair_list_equal(a->dirty_flags, b->dirty_flags) && a->max_row == b->max_row && a->last_item == b->last_item && layout_unit_equal(a->row_gap, b->row_gap) && layout_size_equal(a->old_size, b->old_size) && baselines_equal(a->old_bl, b->old_bl) && a->old_proof == b->old_proof && a->relaxed_block_fixed == b->relaxed_block_fixed && layout_unit_option_equal(a->required_fixed_h, b->required_fixed_h);
}
int patch_env_compare(const struct patch_env *a, const struct patch_env *b) {
    int order = (!a->ctx || !b->ctx ? !!a->ctx - !!b->ctx : step_context_compare(a->ctx, b->ctx));
    if (!order) order = (!a->sp || !b->sp ? !!a->sp - !!b->sp : constraint_space_compare(a->sp, b->sp));
    if (!order) order = (!a->info || !b->info ? !!a->info - !!b->info : node_info_compare(a->info, b->info));
    if (!order) order = (!a->s || !b->s ? !!a->s - !!b->s : style_box_style_compare(a->s, b->s));
    if (!order) order = (!a->geom || !b->geom ? !!a->geom - !!b->geom : box_geometry_compare(a->geom, b->geom));
    if (!order) order = tracks_track_list_compare(a->cols, b->cols);
    if (!order) order = (!a->calc || !b->calc ? !!a->calc - !!b->calc : calc_table_compare(a->calc, b->calc));
    if (!order) order = fragment_id_compare(a->pf, b->pf);
    if (!order) order = item_solvers_compare(&a->solvers, &b->solvers);
    if (!order) order = u64_option_compare(a->prev_serial, b->prev_serial);
    if (!order) order = node_key_list_compare(a->kids, b->kids);
    if (!order) order = item_cell_list_compare(a->cells, b->cells);
    if (!order) order = size_list_compare(a->dirty, b->dirty);
    if (!order) order = bool_bool_pair_list_compare(a->dirty_flags, b->dirty_flags);
    if (!order) order = (a->max_row > b->max_row) - (a->max_row < b->max_row);
    if (!order) order = (a->last_item > b->last_item) - (a->last_item < b->last_item);
    if (!order) order = layout_unit_compare(a->row_gap, b->row_gap);
    if (!order) order = layout_size_compare(a->old_size, b->old_size);
    if (!order) order = baselines_compare(a->old_bl, b->old_bl);
    if (!order) order = (a->old_proof > b->old_proof) - (a->old_proof < b->old_proof);
    if (!order) order = (a->relaxed_block_fixed > b->relaxed_block_fixed) - (a->relaxed_block_fixed < b->relaxed_block_fixed);
    return order ? order : layout_unit_option_compare(a->required_fixed_h, b->required_fixed_h);
}
struct item_nat item_nat_clone(const struct item_nat *x) {
    return *x;
}
bool item_nat_equal(const struct item_nat *a, const struct item_nat *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ITEM_NAT_CHILDLESS:
        return layout_sides_equal(a->childless.padding, b->childless.padding) && layout_unit_option_equal(a->childless.baseline, b->childless.baseline) && layout_unit_definite_pair_option_equal(a->childless.fixed_x, b->childless.fixed_x) && a->childless.fitted == b->childless.fitted;
    case ITEM_NAT_CONTAINER:
        return layout_rect_equal(a->container.overflow, b->container.overflow) && baselines_equal(a->container.baselines, b->container.baselines) && layout_unit_definite_pair_option_equal(a->container.probe_fixed_x, b->container.probe_fixed_x);
    default:
        return true;
    }
}
int item_nat_compare(const struct item_nat *a, const struct item_nat *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ITEM_NAT_CHILDLESS: {
        int order = layout_sides_compare(a->childless.padding, b->childless.padding);
        if (!order) order = layout_unit_option_compare(a->childless.baseline, b->childless.baseline);
        if (!order) order = layout_unit_definite_pair_option_compare(a->childless.fixed_x, b->childless.fixed_x);
        return order ? order : (a->childless.fitted > b->childless.fitted) - (a->childless.fitted < b->childless.fitted);
    }
    case ITEM_NAT_CONTAINER: {
        int order = layout_rect_compare(a->container.overflow, b->container.overflow);
        if (!order) order = baselines_compare(a->container.baselines, b->container.baselines);
        return order ? order : layout_unit_definite_pair_option_compare(a->container.probe_fixed_x, b->container.probe_fixed_x);
    }
    default:
        return 0;
    }
}
struct placed_grid_item placed_grid_item_clone(const struct placed_grid_item *x) {
    return *x;
}
bool placed_grid_item_equal(const struct placed_grid_item *a, const struct placed_grid_item *b) {
    return node_key_equal(a->node, b->node) && a->row == b->row && a->col_start == b->col_start && a->col_end == b->col_end && style_align_self_bool_pair_x2_equal(&a->align, &b->align) && a->has_kids == b->has_kids && a->is_leaf == b->is_leaf && a->obs_reused_prev == b->obs_reused_prev && a->nat_proof == b->nat_proof && layout_unit_x2_equal(&a->nat_size, &b->nat_size) && item_nat_equal(&a->nat, &b->nat) && a->obs_serial == b->obs_serial && min_max_sizes_layout_unit_pair_option_equal(a->widths, b->widths);
}
int placed_grid_item_compare(const struct placed_grid_item *a, const struct placed_grid_item *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->row > b->row) - (a->row < b->row);
    if (!order) order = (a->col_start > b->col_start) - (a->col_start < b->col_start);
    if (!order) order = (a->col_end > b->col_end) - (a->col_end < b->col_end);
    if (!order) order = style_align_self_bool_pair_x2_compare(&a->align, &b->align);
    if (!order) order = (a->has_kids > b->has_kids) - (a->has_kids < b->has_kids);
    if (!order) order = (a->is_leaf > b->is_leaf) - (a->is_leaf < b->is_leaf);
    if (!order) order = (a->obs_reused_prev > b->obs_reused_prev) - (a->obs_reused_prev < b->obs_reused_prev);
    if (!order) order = (a->nat_proof > b->nat_proof) - (a->nat_proof < b->nat_proof);
    if (!order) order = layout_unit_x2_compare(&a->nat_size, &b->nat_size);
    if (!order) order = item_nat_compare(&a->nat, &b->nat);
    if (!order) order = (a->obs_serial > b->obs_serial) - (a->obs_serial < b->obs_serial);
    return order ? order : min_max_sizes_layout_unit_pair_option_compare(a->widths, b->widths);
}
struct placed_grid_item placed_grid_item_default(void) {
    return (struct placed_grid_item){.nat_proof = HEIGHT_PROOF_UNPROVED};
}
struct layout_grid_support_prebuilt_guard layout_grid_support_prebuilt_guard_clone(const struct layout_grid_support_prebuilt_guard *x) {
    return *x;
}
bool layout_grid_support_prebuilt_guard_equal(const struct layout_grid_support_prebuilt_guard *a, const struct layout_grid_support_prebuilt_guard *b) {
    return (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && (a->ids == b->ids || (a->ids && b->ids && fragment_id_option_list_equal((*a->ids), (*b->ids))));
}
int layout_grid_support_prebuilt_guard_compare(const struct layout_grid_support_prebuilt_guard *a, const struct layout_grid_support_prebuilt_guard *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    return order ? order : (!a->ids || !b->ids ? !!a->ids - !!b->ids : fragment_id_option_list_compare((*a->ids), (*b->ids)));
}
struct placer placer_clone(const struct placer *x) {
    return *x;
}
bool placer_equal(const struct placer *a, const struct placer *b) {
    return i64_x2_equal(&a->explicit, &b->explicit) && a->columns == b->columns && a->items == b->items && a->dense == b->dense && bool_option_equal(a->names_rows, b->names_rows) && a->row == b->row && a->column == b->column;
}
int placer_compare(const struct placer *a, const struct placer *b) {
    int order = i64_x2_compare(&a->explicit, &b->explicit);
    if (!order) order = (a->columns > b->columns) - (a->columns < b->columns);
    if (!order) order = (a->items > b->items) - (a->items < b->items);
    if (!order) order = (a->dense > b->dense) - (a->dense < b->dense);
    if (!order) order = bool_option_compare(a->names_rows, b->names_rows);
    if (!order) order = (a->row > b->row) - (a->row < b->row);
    return order ? order : (a->column > b->column) - (a->column < b->column);
}
struct sizing_progress sizing_progress_clone(const struct sizing_progress *x) {
    return *x;
}
bool sizing_progress_equal(const struct sizing_progress *a, const struct sizing_progress *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SIZING_PROGRESS_REFUSED:
        return layout_refusal_equal(a->refused, b->refused);
    case SIZING_PROGRESS_COLLECT:
        return a->collect == b->collect;
    default:
        return true;
    }
}
int sizing_progress_compare(const struct sizing_progress *a, const struct sizing_progress *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SIZING_PROGRESS_REFUSED: {
        return layout_refusal_compare(a->refused, b->refused);
    }
    case SIZING_PROGRESS_COLLECT: {
        return (a->collect > b->collect) - (a->collect < b->collect);
    }
    default:
        return 0;
    }
}
struct track_prefix track_prefix_clone(struct track_prefix x) {
    return x;
}
bool track_prefix_equal(struct track_prefix a, struct track_prefix b) {
    return a.intrinsic == b.intrinsic && a.full_content == b.full_content && a.flexible == b.flexible && a.auto_min == b.auto_min && a.unfixed_max == b.unfixed_max && a.fixed_max == b.fixed_max;
}
int track_prefix_compare(struct track_prefix a, struct track_prefix b) {
    int order = (a.intrinsic > b.intrinsic) - (a.intrinsic < b.intrinsic);
    if (!order) order = (a.full_content > b.full_content) - (a.full_content < b.full_content);
    if (!order) order = (a.flexible > b.flexible) - (a.flexible < b.flexible);
    if (!order) order = (a.auto_min > b.auto_min) - (a.auto_min < b.auto_min);
    if (!order) order = (a.unfixed_max > b.unfixed_max) - (a.unfixed_max < b.unfixed_max);
    return order ? order : (a.fixed_max > b.fixed_max) - (a.fixed_max < b.fixed_max);
}
struct table_area table_area_clone(struct table_area x) {
    return x;
}
bool table_area_equal(struct table_area a, struct table_area b) {
    return a.row == b.row && a.rows == b.rows && a.column == b.column && a.columns == b.columns;
}
int table_area_compare(struct table_area a, struct table_area b) {
    int order = (a.row > b.row) - (a.row < b.row);
    if (!order) order = (a.rows > b.rows) - (a.rows < b.rows);
    if (!order) order = (a.column > b.column) - (a.column < b.column);
    return order ? order : (a.columns > b.columns) - (a.columns < b.columns);
}
struct downward downward_clone(struct downward x) {
    return x;
}
bool downward_equal(struct downward a, struct downward b) {
    return a.start == b.start && a.end == b.end && a.end_row == b.end_row;
}
int downward_compare(struct downward a, struct downward b) {
    int order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = (a.end > b.end) - (a.end < b.end);
    return order ? order : (a.end_row > b.end_row) - (a.end_row < b.end_row);
}
struct downward_list downward_list_clone(struct downward_list x) {
    struct downward_list copy = COPY(x);
    return copy;
}
bool downward_list_equal(struct downward_list a, struct downward_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(downward_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int downward_list_compare(struct downward_list a, struct downward_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = downward_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct table_group table_group_clone(const struct table_group *x) {
    struct table_group copy = *x;
    copy.downward = downward_list_clone(copy.downward);
    copy.next = downward_list_clone(copy.next);
    return copy;
}
bool table_group_equal(const struct table_group *a, const struct table_group *b) {
    return a->first_row == b->first_row && a->rows == b->rows && a->started == b->started && a->column == b->column && a->cursor == b->cursor && downward_list_equal(a->downward, b->downward) && downward_list_equal(a->next, b->next) && a->first_end == b->first_end;
}
int table_group_compare(const struct table_group *a, const struct table_group *b) {
    int order = (a->first_row > b->first_row) - (a->first_row < b->first_row);
    if (!order) order = (a->rows > b->rows) - (a->rows < b->rows);
    if (!order) order = (a->started > b->started) - (a->started < b->started);
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = downward_list_compare(a->downward, b->downward);
    if (!order) order = downward_list_compare(a->next, b->next);
    return order ? order : (a->first_end > b->first_end) - (a->first_end < b->first_end);
}
struct table_columns_column_list table_columns_column_list_clone(struct table_columns_column_list x) {
    struct table_columns_column_list copy = COPY(x);
    return copy;
}
bool table_columns_column_list_equal(struct table_columns_column_list a, struct table_columns_column_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(table_columns_column_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int table_columns_column_list_compare(struct table_columns_column_list a, struct table_columns_column_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = table_columns_column_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_cell_widths_pair_list size_range_cell_widths_pair_list_clone(struct size_range_cell_widths_pair_list x) {
    struct size_range_cell_widths_pair_list copy = COPY(x);
    return copy;
}
bool size_range_cell_widths_pair_list_equal(struct size_range_cell_widths_pair_list a, struct size_range_cell_widths_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_cell_widths_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_range_cell_widths_pair_list_compare(struct size_range_cell_widths_pair_list a, struct size_range_cell_widths_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_cell_widths_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct table_columns table_columns_clone(const struct table_columns *x) {
    struct table_columns copy = *x;
    copy.columns = table_columns_column_list_clone(copy.columns);
    copy.wide = size_range_cell_widths_pair_list_clone(copy.wide);
    return copy;
}
bool table_columns_equal(const struct table_columns *a, const struct table_columns *b) {
    return table_columns_column_list_equal(a->columns, b->columns) && size_range_cell_widths_pair_list_equal(a->wide, b->wide) && size_option_equal(a->next, b->next) && layout_unit_equal(a->floor, b->floor) && a->shares == b->shares;
}
int table_columns_compare(const struct table_columns *a, const struct table_columns *b) {
    int order = table_columns_column_list_compare(a->columns, b->columns);
    if (!order) order = size_range_cell_widths_pair_list_compare(a->wide, b->wide);
    if (!order) order = size_option_compare(a->next, b->next);
    if (!order) order = layout_unit_compare(a->floor, b->floor);
    return order ? order : (a->shares > b->shares) - (a->shares < b->shares);
}
struct table_rows_row_list table_rows_row_list_clone(struct table_rows_row_list x) {
    struct table_rows_row_list copy = COPY(x);
    return copy;
}
bool table_rows_row_list_equal(struct table_rows_row_list a, struct table_rows_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(table_rows_row_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int table_rows_row_list_compare(struct table_rows_row_list a, struct table_rows_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = table_rows_row_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct table_rows_group_list table_rows_group_list_clone(struct table_rows_group_list x) {
    struct table_rows_group_list copy = COPY(x);
    return copy;
}
bool table_rows_group_list_equal(struct table_rows_group_list a, struct table_rows_group_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(table_rows_group_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int table_rows_group_list_compare(struct table_rows_group_list a, struct table_rows_group_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = table_rows_group_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct table_rows table_rows_clone(const struct table_rows *x) {
    struct table_rows copy = *x;
    copy.rows = table_rows_row_list_clone(copy.rows);
    copy.heights = i64_list_clone(copy.heights);
    copy.groups = table_rows_group_list_clone(copy.groups);
    copy.wide = size_range_i64_pair_list_clone(copy.wide);
    copy.contents = node_key_layout_unit_map_clone(copy.contents);
    return copy;
}
bool table_rows_equal(const struct table_rows *a, const struct table_rows *b) {
    return table_rows_row_list_equal(a->rows, b->rows) && i64_list_equal(a->heights, b->heights) && table_rows_group_list_equal(a->groups, b->groups) && size_range_i64_pair_list_equal(a->wide, b->wide) && size_option_equal(a->next, b->next) && node_key_layout_unit_map_equal(a->contents, b->contents) && a->captions_inside == b->captions_inside;
}
int table_rows_compare(const struct table_rows *a, const struct table_rows *b) {
    int order = table_rows_row_list_compare(a->rows, b->rows);
    if (!order) order = i64_list_compare(a->heights, b->heights);
    if (!order) order = table_rows_group_list_compare(a->groups, b->groups);
    if (!order) order = size_range_i64_pair_list_compare(a->wide, b->wide);
    if (!order) order = size_option_compare(a->next, b->next);
    if (!order) order = node_key_layout_unit_map_compare(a->contents, b->contents);
    return order ? order : (a->captions_inside > b->captions_inside) - (a->captions_inside < b->captions_inside);
}
struct table_tracks table_tracks_clone(const struct table_tracks *x) {
    struct table_tracks copy = *x;
    switch (copy.kind) {
    case TABLE_TRACKS_COLUMNS:
        copy.columns = table_columns_clone(&copy.columns);
        break;
    case TABLE_TRACKS_ROWS:
        copy.rows = table_rows_clone(&copy.rows);
        break;
    default:
        break;
    }
    return copy;
}
bool table_tracks_equal(const struct table_tracks *a, const struct table_tracks *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TABLE_TRACKS_COLUMNS:
        return table_columns_equal(&a->columns, &b->columns);
    case TABLE_TRACKS_ROWS:
        return table_rows_equal(&a->rows, &b->rows);
    default:
        return true;
    }
}
int table_tracks_compare(const struct table_tracks *a, const struct table_tracks *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TABLE_TRACKS_COLUMNS: {
        return table_columns_compare(&a->columns, &b->columns);
    }
    case TABLE_TRACKS_ROWS: {
        return table_rows_compare(&a->rows, &b->rows);
    }
    default:
        return 0;
    }
}
struct cell_widths cell_widths_clone(const struct cell_widths *x) {
    return *x;
}
bool cell_widths_equal(const struct cell_widths *a, const struct cell_widths *b) {
    return a->min == b->min && a->max == b->max && i64_option_equal(a->share, b->share) && a->sized == b->sized;
}
int cell_widths_compare(const struct cell_widths *a, const struct cell_widths *b) {
    int order = (a->min > b->min) - (a->min < b->min);
    if (!order) order = (a->max > b->max) - (a->max < b->max);
    if (!order) order = i64_option_compare(a->share, b->share);
    return order ? order : (a->sized > b->sized) - (a->sized < b->sized);
}
struct table_columns_column table_columns_column_clone(const struct table_columns_column *x) {
    return *x;
}
bool table_columns_column_equal(const struct table_columns_column *a, const struct table_columns_column *b) {
    return a->min == b->min && a->max == b->max && i64_option_equal(a->share, b->share) && a->sized == b->sized && a->starts == b->starts;
}
int table_columns_column_compare(const struct table_columns_column *a, const struct table_columns_column *b) {
    int order = (a->min > b->min) - (a->min < b->min);
    if (!order) order = (a->max > b->max) - (a->max < b->max);
    if (!order) order = i64_option_compare(a->share, b->share);
    if (!order) order = (a->sized > b->sized) - (a->sized < b->sized);
    return order ? order : (a->starts > b->starts) - (a->starts < b->starts);
}
struct table_rows_row table_rows_row_clone(struct table_rows_row x) {
    return x;
}
bool table_rows_row_equal(struct table_rows_row a, struct table_rows_row b) {
    return i64_option_equal(a.share, b.share) && a.sized == b.sized && a.starts_wide == b.starts_wide && a.caption == b.caption;
}
int table_rows_row_compare(struct table_rows_row a, struct table_rows_row b) {
    int order = i64_option_compare(a.share, b.share);
    if (!order) order = (a.sized > b.sized) - (a.sized < b.sized);
    if (!order) order = (a.starts_wide > b.starts_wide) - (a.starts_wide < b.starts_wide);
    return order ? order : (a.caption > b.caption) - (a.caption < b.caption);
}
struct table_rows_group table_rows_group_clone(const struct table_rows_group *x) {
    return *x;
}
bool table_rows_group_equal(const struct table_rows_group *a, const struct table_rows_group *b) {
    return size_range_equal(a->rows, b->rows) && a->part == b->part && i64_option_equal(a->share, b->share) && a->sized == b->sized && a->height == b->height;
}
int table_rows_group_compare(const struct table_rows_group *a, const struct table_rows_group *b) {
    int order = size_range_compare(a->rows, b->rows);
    if (!order) order = (a->part > b->part) - (a->part < b->part);
    if (!order) order = i64_option_compare(a->share, b->share);
    if (!order) order = (a->sized > b->sized) - (a->sized < b->sized);
    return order ? order : (a->height > b->height) - (a->height < b->height);
}
struct tracks_breadth tracks_breadth_clone(struct tracks_breadth x) {
    return x;
}
bool tracks_breadth_equal(struct tracks_breadth a, struct tracks_breadth b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TRACKS_BREADTH_FIXED:
        return layout_unit_equal(a.fixed, b.fixed);
    case TRACKS_BREADTH_FIT:
        return layout_unit_equal(a.fit, b.fit);
    case TRACKS_BREADTH_FLEX:
        return a.flex == b.flex;
    default:
        return true;
    }
}
int tracks_breadth_compare(struct tracks_breadth a, struct tracks_breadth b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TRACKS_BREADTH_FIXED: {
        return layout_unit_compare(a.fixed, b.fixed);
    }
    case TRACKS_BREADTH_FIT: {
        return layout_unit_compare(a.fit, b.fit);
    }
    case TRACKS_BREADTH_FLEX: {
        return (a.flex > b.flex) - (a.flex < b.flex);
    }
    default:
        return 0;
    }
}
struct tracks_track tracks_track_clone(const struct tracks_track *x) {
    return *x;
}
bool tracks_track_equal(const struct tracks_track *a, const struct tracks_track *b) {
    return tracks_breadth_equal(a->min, b->min) && tracks_breadth_equal(a->max, b->max) && layout_unit_equal(a->base, b->base) && layout_unit_option_equal(a->limit, b->limit) && a->start == b->start && a->collapsed == b->collapsed && a->fr_frozen == b->fr_frozen && a->growing_limit_group == b->growing_limit_group;
}
int tracks_track_compare(const struct tracks_track *a, const struct tracks_track *b) {
    int order = tracks_breadth_compare(a->min, b->min);
    if (!order) order = tracks_breadth_compare(a->max, b->max);
    if (!order) order = layout_unit_compare(a->base, b->base);
    if (!order) order = layout_unit_option_compare(a->limit, b->limit);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->collapsed > b->collapsed) - (a->collapsed < b->collapsed);
    if (!order) order = (a->fr_frozen > b->fr_frozen) - (a->fr_frozen < b->fr_frozen);
    return order ? order : (a->growing_limit_group > b->growing_limit_group) - (a->growing_limit_group < b->growing_limit_group);
}
struct spread_entry spread_entry_clone(const struct spread_entry *x) {
    return *x;
}
bool spread_entry_equal(const struct spread_entry *a, const struct spread_entry *b) {
    return layout_unit_equal(a->size, b->size) && layout_unit_equal(a->cap, b->cap) && layout_unit_equal(a->beyond, b->beyond) && a->weight == b->weight && a->room == b->room && a->increase == b->increase && a->affected == b->affected && a->preferred == b->preferred;
}
int spread_entry_compare(const struct spread_entry *a, const struct spread_entry *b) {
    int order = layout_unit_compare(a->size, b->size);
    if (!order) order = layout_unit_compare(a->cap, b->cap);
    if (!order) order = layout_unit_compare(a->beyond, b->beyond);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->room > b->room) - (a->room < b->room);
    if (!order) order = (a->increase > b->increase) - (a->increase < b->increase);
    if (!order) order = (a->affected > b->affected) - (a->affected < b->affected);
    return order ? order : (a->preferred > b->preferred) - (a->preferred < b->preferred);
}
struct i32_size_pair_placement_item_pair_list i32_size_pair_placement_item_pair_list_clone(struct i32_size_pair_placement_item_pair_list x) {
    struct i32_size_pair_placement_item_pair_list copy = COPY(x);
    return copy;
}
bool i32_size_pair_placement_item_pair_list_equal(struct i32_size_pair_placement_item_pair_list a, struct i32_size_pair_placement_item_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i32_size_pair_placement_item_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int i32_size_pair_placement_item_pair_list_compare(struct i32_size_pair_placement_item_pair_list a, struct i32_size_pair_placement_item_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i32_size_pair_placement_item_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i32_size_pair_placement_item_pair i32_size_pair_placement_item_pair_clone(const struct i32_size_pair_placement_item_pair *x) {
    return *x;
}
bool i32_size_pair_placement_item_pair_equal(const struct i32_size_pair_placement_item_pair *a, const struct i32_size_pair_placement_item_pair *b) {
    return i32_size_pair_equal(a->first, b->first) && placement_item_equal(&a->second, &b->second);
}
int i32_size_pair_placement_item_pair_compare(const struct i32_size_pair_placement_item_pair *a, const struct i32_size_pair_placement_item_pair *b) {
    int order = i32_size_pair_compare(a->first, b->first);
    return order ? order : placement_item_compare(&a->second, &b->second);
}
struct tracks_track_list_layout_unit_layout_unit_triple tracks_track_list_layout_unit_layout_unit_triple_clone(const struct tracks_track_list_layout_unit_layout_unit_triple *x) {
    struct tracks_track_list_layout_unit_layout_unit_triple copy = *x;
    copy.first = tracks_track_list_clone(copy.first);
    return copy;
}
bool tracks_track_list_layout_unit_layout_unit_triple_equal(const struct tracks_track_list_layout_unit_layout_unit_triple *a, const struct tracks_track_list_layout_unit_layout_unit_triple *b) {
    return tracks_track_list_equal(a->first, b->first) && layout_unit_equal(a->second, b->second) && layout_unit_equal(a->third, b->third);
}
int tracks_track_list_layout_unit_layout_unit_triple_compare(const struct tracks_track_list_layout_unit_layout_unit_triple *a, const struct tracks_track_list_layout_unit_layout_unit_triple *b) {
    int order = tracks_track_list_compare(a->first, b->first);
    if (!order) order = layout_unit_compare(a->second, b->second);
    return order ? order : layout_unit_compare(a->third, b->third);
}
struct tracks_track_list_layout_unit_layout_unit_triple_option tracks_track_list_layout_unit_layout_unit_triple_option_clone(struct tracks_track_list_layout_unit_layout_unit_triple_option x) {
    struct tracks_track_list_layout_unit_layout_unit_triple_option copy = x;
    if (copy.some) copy.value = tracks_track_list_layout_unit_layout_unit_triple_clone(&copy.value);
    return copy;
}
bool tracks_track_list_layout_unit_layout_unit_triple_option_equal(struct tracks_track_list_layout_unit_layout_unit_triple_option a, struct tracks_track_list_layout_unit_layout_unit_triple_option b) {
    return a.some == b.some && (!a.some || tracks_track_list_layout_unit_layout_unit_triple_equal(&a.value, &b.value));
}
int tracks_track_list_layout_unit_layout_unit_triple_option_compare(struct tracks_track_list_layout_unit_layout_unit_triple_option a, struct tracks_track_list_layout_unit_layout_unit_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tracks_track_list_layout_unit_layout_unit_triple_compare(&a.value, &b.value);
}
struct solved_child_option solved_child_option_clone(struct solved_child_option x) {
    return x;
}
bool solved_child_option_equal(struct solved_child_option a, struct solved_child_option b) {
    return a.some == b.some && (!a.some || solved_child_equal(&a.value, &b.value));
}
int solved_child_option_compare(struct solved_child_option a, struct solved_child_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return solved_child_compare(&a.value, &b.value);
}
struct box_geometry_ref_style_box_style_ref_pair box_geometry_ref_style_box_style_ref_pair_clone(struct box_geometry_ref_style_box_style_ref_pair x) {
    return x;
}
bool box_geometry_ref_style_box_style_ref_pair_equal(struct box_geometry_ref_style_box_style_ref_pair a, struct box_geometry_ref_style_box_style_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && box_geometry_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && style_box_style_equal(a.second, b.second)));
}
int box_geometry_ref_style_box_style_ref_pair_compare(struct box_geometry_ref_style_box_style_ref_pair a, struct box_geometry_ref_style_box_style_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : box_geometry_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : style_box_style_compare(a.second, b.second));
}
struct tracks_track_option tracks_track_option_clone(struct tracks_track_option x) {
    return x;
}
bool tracks_track_option_equal(struct tracks_track_option a, struct tracks_track_option b) {
    return a.some == b.some && (!a.some || tracks_track_equal(&a.value, &b.value));
}
int tracks_track_option_compare(struct tracks_track_option a, struct tracks_track_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tracks_track_compare(&a.value, &b.value);
}
struct size_range_contribution_pair size_range_contribution_pair_clone(const struct size_range_contribution_pair *x) {
    return *x;
}
bool size_range_contribution_pair_equal(const struct size_range_contribution_pair *a, const struct size_range_contribution_pair *b) {
    return size_range_equal(a->first, b->first) && contribution_equal(&a->second, &b->second);
}
int size_range_contribution_pair_compare(const struct size_range_contribution_pair *a, const struct size_range_contribution_pair *b) {
    int order = size_range_compare(a->first, b->first);
    return order ? order : contribution_compare(&a->second, &b->second);
}
struct bool_size_pair_size_range_contribution_pair_list_pair bool_size_pair_size_range_contribution_pair_list_pair_clone(const struct bool_size_pair_size_range_contribution_pair_list_pair *x) {
    struct bool_size_pair_size_range_contribution_pair_list_pair copy = *x;
    copy.second = size_range_contribution_pair_list_clone(copy.second);
    return copy;
}
bool bool_size_pair_size_range_contribution_pair_list_pair_equal(const struct bool_size_pair_size_range_contribution_pair_list_pair *a, const struct bool_size_pair_size_range_contribution_pair_list_pair *b) {
    return bool_size_pair_equal(a->first, b->first) && size_range_contribution_pair_list_equal(a->second, b->second);
}
int bool_size_pair_size_range_contribution_pair_list_pair_compare(const struct bool_size_pair_size_range_contribution_pair_list_pair *a, const struct bool_size_pair_size_range_contribution_pair_list_pair *b) {
    int order = bool_size_pair_compare(a->first, b->first);
    return order ? order : size_range_contribution_pair_list_compare(a->second, b->second);
}
struct size_range_cell_widths_pair size_range_cell_widths_pair_clone(const struct size_range_cell_widths_pair *x) {
    return *x;
}
bool size_range_cell_widths_pair_equal(const struct size_range_cell_widths_pair *a, const struct size_range_cell_widths_pair *b) {
    return size_range_equal(a->first, b->first) && cell_widths_equal(&a->second, &b->second);
}
int size_range_cell_widths_pair_compare(const struct size_range_cell_widths_pair *a, const struct size_range_cell_widths_pair *b) {
    int order = size_range_compare(a->first, b->first);
    return order ? order : cell_widths_compare(&a->second, &b->second);
}
struct size_inline_contribution_pair size_inline_contribution_pair_clone(const struct size_inline_contribution_pair *x) {
    return *x;
}
bool size_inline_contribution_pair_equal(const struct size_inline_contribution_pair *a, const struct size_inline_contribution_pair *b) {
    return a->first == b->first && inline_contribution_equal(&a->second, &b->second);
}
int size_inline_contribution_pair_compare(const struct size_inline_contribution_pair *a, const struct size_inline_contribution_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : inline_contribution_compare(&a->second, &b->second);
}
struct row_measured_option row_measured_option_clone(struct row_measured_option x) {
    return x;
}
bool row_measured_option_equal(struct row_measured_option a, struct row_measured_option b) {
    return a.some == b.some && (!a.some || row_measured_equal(&a.value, &b.value));
}
int row_measured_option_compare(struct row_measured_option a, struct row_measured_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return row_measured_compare(&a.value, &b.value);
}
struct item_geometry_option item_geometry_option_clone(struct item_geometry_option x) {
    return x;
}
bool item_geometry_option_equal(struct item_geometry_option a, struct item_geometry_option b) {
    return a.some == b.some && (!a.some || item_geometry_equal(&a.value, &b.value));
}
int item_geometry_option_compare(struct item_geometry_option a, struct item_geometry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return item_geometry_compare(&a.value, &b.value);
}
struct lane_place_option lane_place_option_clone(struct lane_place_option x) {
    return x;
}
bool lane_place_option_equal(struct lane_place_option a, struct lane_place_option b) {
    return a.some == b.some && (!a.some || lane_place_equal(a.value, b.value));
}
int lane_place_option_compare(struct lane_place_option a, struct lane_place_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lane_place_compare(a.value, b.value);
}
struct intrinsic_stage_option intrinsic_stage_option_clone(struct intrinsic_stage_option x) {
    return x;
}
bool intrinsic_stage_option_equal(struct intrinsic_stage_option a, struct intrinsic_stage_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int intrinsic_stage_option_compare(struct intrinsic_stage_option a, struct intrinsic_stage_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct patched_item_option patched_item_option_clone(struct patched_item_option x) {
    return x;
}
bool patched_item_option_equal(struct patched_item_option a, struct patched_item_option b) {
    return a.some == b.some && (!a.some || patched_item_equal(&a.value, &b.value));
}
int patched_item_option_compare(struct patched_item_option a, struct patched_item_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return patched_item_compare(&a.value, &b.value);
}
struct targets_option targets_option_clone(struct targets_option x) {
    return x;
}
bool targets_option_equal(struct targets_option a, struct targets_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int targets_option_compare(struct targets_option a, struct targets_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct tracks_track_bool_pair tracks_track_bool_pair_clone(const struct tracks_track_bool_pair *x) {
    return *x;
}
bool tracks_track_bool_pair_equal(const struct tracks_track_bool_pair *a, const struct tracks_track_bool_pair *b) {
    return tracks_track_equal(&a->first, &b->first) && a->second == b->second;
}
int tracks_track_bool_pair_compare(const struct tracks_track_bool_pair *a, const struct tracks_track_bool_pair *b) {
    int order = tracks_track_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct contribution_probe_question_kind_pair contribution_probe_question_kind_pair_clone(const struct contribution_probe_question_kind_pair *x) {
    return *x;
}
bool contribution_probe_question_kind_pair_equal(const struct contribution_probe_question_kind_pair *a, const struct contribution_probe_question_kind_pair *b) {
    return contribution_probe_equal(&a->first, &b->first) && question_kind_equal(&a->second, &b->second);
}
int contribution_probe_question_kind_pair_compare(const struct contribution_probe_question_kind_pair *a, const struct contribution_probe_question_kind_pair *b) {
    int order = contribution_probe_compare(&a->first, &b->first);
    return order ? order : question_kind_compare(&a->second, &b->second);
}
struct lanes_run_option lanes_run_option_clone(struct lanes_run_option x) {
    struct lanes_run_option copy = x;
    if (copy.some) copy.value = lanes_run_clone(&copy.value);
    return copy;
}
bool lanes_run_option_equal(struct lanes_run_option a, struct lanes_run_option b) {
    return a.some == b.some && (!a.some || lanes_run_equal(&a.value, &b.value));
}
int lanes_run_option_compare(struct lanes_run_option a, struct lanes_run_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lanes_run_compare(&a.value, &b.value);
}
struct node_key_lane_place_pair node_key_lane_place_pair_clone(const struct node_key_lane_place_pair *x) {
    return *x;
}
bool node_key_lane_place_pair_equal(const struct node_key_lane_place_pair *a, const struct node_key_lane_place_pair *b) {
    return node_key_equal(a->first, b->first) && lane_place_equal(a->second, b->second);
}
int node_key_lane_place_pair_compare(const struct node_key_lane_place_pair *a, const struct node_key_lane_place_pair *b) {
    int order = node_key_compare(a->first, b->first);
    return order ? order : lane_place_compare(a->second, b->second);
}
static void grid_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool grid_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool grid_frame_as_solver_frame__prepare_for_pool(void *self);
static bool grid_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option grid_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool grid_frame_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option grid_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step grid_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void grid_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    grid_frame_finished_children(self, arg1);
}

static bool grid_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    (void)self;
    (void)arg1;
    return false;
}

static bool grid_frame_as_solver_frame__prepare_for_pool(void *self) {
    return grid_frame_prepare_for_pool(self);
}

static bool grid_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    return grid_frame_recycle(self, node, kind);
}

static struct frame_answer_layout_refusal_result_option grid_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    return grid_frame_try_answer_inline(self, kind, ctx, budget);
}

static bool grid_frame_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    return grid_frame_allows_cold_inline_dispatch(self);
}

static struct frame_answer_layout_refusal_result_option grid_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    return grid_frame_try_answer_cold_inline(self, kind, ctx, cold, budget);
}

static struct frame_step grid_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return grid_frame_step(self, ctx, budget);
}

struct solver_frame grid_frame_as_solver_frame(const struct grid_frame *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = grid_frame_as_solver_frame__finished_children,
        .resume = grid_frame_as_solver_frame__resume,
        .prepare_for_pool = grid_frame_as_solver_frame__prepare_for_pool,
        .recycle = grid_frame_as_solver_frame__recycle,
        .try_answer_inline = grid_frame_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = grid_frame_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = grid_frame_as_solver_frame__try_answer_cold_inline,
        .step = grid_frame_as_solver_frame__step,
    };
}
