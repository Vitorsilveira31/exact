// layout/block/src/logical.rs
#include "layout-block.h"

// logical.rs:21-27
struct layout_unit_x2_x2 logical_physical_axis_sides(struct writing writing, struct layout_sides s) {
    if (writing_equal(writing, (struct writing){}))
        return (struct layout_unit_x2_x2){.at = {{.at = {s.left, s.right}}, {.at = {s.top, s.bottom}}}};
    struct layout_unit edges[4] = {s.top, s.right, s.bottom, s.left};
    struct size_x2 axes[2] = {writing_axis_sides(writing, 0), writing_logical_sides(writing, 1)};
    struct layout_unit_x2_x2 out = {};
    for (size_t axis = 0; axis < 2; axis++)
        for (size_t i = 0; i < 2; i++)
            out.at[axis].at[i] = edges[axes[axis].at[i]];
    return out;
}

// logical.rs:30-33
// Block flow uses inline-low as x and block-start as y, including for RTL.
struct layout_sides logical_flow_sides(struct writing writing, struct layout_sides s) {
    struct layout_unit_x2_x2 axes = logical_physical_axis_sides(writing, s);
    struct layout_unit left = axes.at[0].at[0];
    struct layout_unit right = axes.at[0].at[1];
    struct layout_unit top = axes.at[1].at[0];
    struct layout_unit bottom = axes.at[1].at[1];
    return types_physical_sides((struct layout_unit_x4){.at = {top, right, bottom, left}});
}

// logical.rs:35-38
struct bool_x2 logical_flow_reverse(struct writing writing) {
    size_t inline_axis = types_writing_mode_is_vertical(writing.mode);
    struct bool_x2 reversed = writing_reversed_physical_axes(writing);
    return (struct bool_x2){.at = {reversed.at[inline_axis], false}};
}

// logical.rs:42-44
// Whether `child` has a perpendicular block axis relative to `parent`.
bool logical_is_orthogonal(struct writing parent, struct writing child) {
    return types_writing_mode_is_vertical(parent.mode) != types_writing_mode_is_vertical(child.mode);
}

// logical.rs:58-66
struct logical_margins logical_margins_from_physical(struct writing writing, struct layout_sides m) {
    struct layout_unit_x2_x2 axes = logical_physical_axis_sides(writing, m);
    return (struct logical_margins){
        .inline_low = axes.at[0].at[0],
        .inline_high = axes.at[0].at[1],
        .block_start = axes.at[1].at[0],
        .block_end = axes.at[1].at[1],
    };
}

// logical.rs:71-83
// A physical shift in block flow's coordinates, before vertical placement.
struct layout_point logical_physical_shift_to_logical(struct writing writing, struct layout_point delta) {
    switch (writing.mode) {
    case TYPES_WRITING_MODE_HORIZONTAL_TB:
        return delta;
    case TYPES_WRITING_MODE_VERTICAL_LR:
    case TYPES_WRITING_MODE_SIDEWAYS_LR:
        return (struct layout_point){.x = delta.y, .y = delta.x};
    case TYPES_WRITING_MODE_VERTICAL_RL:
    case TYPES_WRITING_MODE_SIDEWAYS_RL:
        return (struct layout_point){.x = delta.y, .y = layout_unit_sub_sub(LAYOUT_UNIT_ZERO, delta.x)};
    }
    UNREACHABLE("writing mode");
}

// logical.rs:97-104
// Inline offsets are already measured from the top, even for RTL text.
static struct layout_point finalize_origin(bool from_right, struct layout_size parent_physical,
                                           struct layout_point offset, struct layout_unit width) {
    struct layout_unit x = offset.y;
    if (from_right)
        x = layout_unit_sub_sub(layout_unit_sub_sub(parent_physical.width, offset.y), width);
    return (struct layout_point){.x = x, .y = offset.x};
}

// logical.rs:86-119
// Convert offsets once the final block size and content alignment are known.
void logical_finalize_vertical_flow(struct writing writing, struct layout_size parent_physical,
                                    struct child_list *children, struct out_of_flow_list *pending_oof,
                                    const struct fragment_arena *arena, struct layout_tree *tree) {
    bool from_right = writing_reversed_physical_axes(writing).at[0];
    EACH (entry, *pending_oof) {
        struct layout_unit width =
            entry->static_rect.some ? entry->static_rect.value.size.width : LAYOUT_UNIT_ZERO;
        entry->static_position = finalize_origin(from_right, parent_physical, entry->static_position, width);
    }
    size_t count = child_list_len(children);
    for (size_t i = 0; i < count; i++) {
        struct placed_child placed = child_list_get(children, i).value;
        const struct fragment *fragment = fragment_arena_get(arena, placed.fragment);
        struct layout_point point =
            finalize_origin(from_right, parent_physical, placed.offset, fragment->size.width);
        EACH (entry, out_of_flows_deref(&fragment->out_of_flow))
            PUSH(pending_oof, out_of_flow_forwarded(*entry, point, fragment, tree));
        *child_list_index_mut(children, i) = point;
    }
}

// logical.rs:123-155
// Flow bounds include margins and end padding at the unshifted position.
// Visual and positioned contributions use the final child placements.
struct layout_rect_scroll_geometry_shared_pair logical_rebuild_vertical_overflow_and_scroll(
    struct scroll_content_option flow, const struct style_box_style *style,
    struct layout_size parent_physical, const struct child_list *children, const struct fragment_arena *arena,
    struct layout_tree *tree) {
    struct layout_rect overflow = {.width = parent_physical.width, .height = parent_physical.height};
    struct layout_rect port = style_box_style_scrollport(style, parent_physical);
    struct bool_x2 reverse = writing_reversed_physical_axes(style->writing);
    struct scroll_content_option scroll = flow;
    if (scroll.some)
        scroll.value =
            scroll_content_vertical_to_physical(scroll.value, parent_physical.width, reverse.at[0]);
    EACH (child, child_list_iter(children)) {
        const struct fragment *f = fragment_arena_get(arena, child->fragment);
        struct layout_rect r = fragment_overflow_for_parent(f, tree->style(tree->self, f->node));
        if (scroll.some)
            scroll_content_include_reachable(&scroll.value, r, child->offset, port, reverse);
        else if (scroll_has_scrollable_area(r))
            geometry_extend_overflow(&overflow, r, child->offset);
    }
    struct scroll_geometry *finished = nullptr;
    if (scroll.some)
        finished = scroll_content_finish(scroll.value, style, parent_physical, reverse);
    if (finished)
        overflow = scroll_geometry_border_overflow(*finished, parent_physical);
    return (struct layout_rect_scroll_geometry_shared_pair){.first = overflow, .second = finished};
}
