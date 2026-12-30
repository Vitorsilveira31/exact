// layout/api/src/style.rs
#include "layout.h"

static void style_read_maybe_dep(struct subtree_deps *deps, const struct calc_table *calc, size_t axis,
                                 struct length_value l);
static void style_visit_track(const struct grid_track_size *track,
                              void (*read)(void *context, struct length_value), void *context);
static void style_read_length_deps(struct subtree_deps *deps, const struct calc_table *calc, size_t axis,
                                   struct length_value length);
static bool node_info_keeps_plain_item(const struct node_info *self);
static bool style_blank_text(struct u8_list text, bool newline);

LIST(grid_track_size_pointer_list, const struct grid_track_size *);

// A length read that adds the length to the dependencies of a subtree.
struct dependency_read {
    struct subtree_deps *deps;
    const struct calc_table *calc;
};

static void dependency_read_length(void *context, size_t axis, struct length_value l) {
    struct dependency_read *reads = context;
    style_read_maybe_dep(reads->deps, reads->calc, axis, l);
}

// Counts the lengths of the height axis that read the block basis.
struct basis_count {
    const struct calc_table *calc;
    uint32_t reads;
};

static void basis_count_length(void *context, size_t axis, struct length_value l) {
    struct basis_count *count = context;
    count->reads += axis == 1 && length_value_reads_basis(l, count->calc);
}

// Passes the length of one axis of a grid track on to a reader that takes the length alone.
struct axis_length_read {
    void (*read)(void *context, size_t, struct length_value);
    void *context;
    size_t axis;
};

static void axis_length_read_track(void *context, struct length_value l) {
    struct axis_length_read *axis_read = context;
    axis_read->read(axis_read->context, axis_read->axis, l);
}

// Passes a length on to a reader that takes the length alone, dropping the axis.
struct length_only_read {
    void (*read)(void *context, struct length_value);
    void *context;
};

static void length_only_read_axis(void *context, size_t axis, struct length_value l) {
    struct length_only_read *only = context;
    (void)axis;
    only->read(only->context, l);
}

// style.rs:706-724
struct subtree_deps style_box_style_dependencies(const struct style_box_style *self,
                                                 const struct calc_table *calc) {
    struct subtree_deps deps = self->resolved_deps;
    struct dependency_read reads = {&deps, calc};
    style_box_style_visit_lengths(self, dependency_read_length, &reads);
    // An inline percentage or stretch in vertical writing can read the
    // initial containing block even when no block percentage is present.
    deps.viewport +=
        types_writing_mode_is_vertical(self->writing.mode) && subtree_deps_reads_basis(deps, 0, false);
    // The height around a vertical box is the room for its lines, and what the percentages of
    // its inline size are of.
    if (types_writing_mode_is_vertical(self->writing.mode)) {
        deps.percentage.at[1] += 1 + deps.percentage.at[0];
        deps.calc.at[1] += deps.calc.at[0];
    }
    deps.available_block += subtree_deps_reads_basis(deps, 1, false);
    bool beside_floats = self->float_ != FLOAT_SIDE_NONE || self->clear != CLEAR_SIDE_NONE;
    deps.clearance += beside_floats;
    return deps;
}

// style.rs:728-733
// Whether no other length than the height itself refers to the height that percentages
// resolve against.
bool style_box_style_only_height_reads_block_basis(const struct style_box_style *self,
                                                   const struct calc_table *calc) {
    const struct subtree_deps *resolved = &self->resolved_deps;
    struct basis_count count = {calc, resolved->percentage.at[1] + resolved->calc.at[1]};
    style_box_style_visit_lengths(self, basis_count_length, &count);
    return count.reads == length_value_is_percentage(self->size.at[1]);
}

// style.rs:737-788
// Each length a parent's size can resolve, with the axis of that size.
void style_box_style_visit_lengths(const struct style_box_style *self,
                                   void (*read)(void *context, size_t, struct length_value), void *context) {
    for (size_t axis = 0; axis < 2; axis++) {
        read(context, axis, self->size.at[axis]);
        read(context, axis, self->min_size.at[axis]);
        read(context, axis, self->max_size.at[axis]);
        read(context, axis, self->gap.at[axis]);
    }
    // Insets are physical top, right, bottom, left. Percentage keys are logical.
    for (size_t i = 0; i < 4; i++) {
        bool physical_y = i % 2 == 0;
        bool block = self->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB ? physical_y : !physical_y;
        read(context, block, self->inset.at[i]);
    }
    for (size_t i = 0; i < 4; i++)
        read(context, 0, self->margin.at[i]);
    for (size_t i = 0; i < 4; i++)
        read(context, 0, self->padding.at[i]);
    read(context, style_flex_direction_is_column(self->flex_direction), self->flex_basis);
    const struct grid_container_style *container = &self->grid_container;
    if (container->flow_tolerance.kind == GRID_FLOW_TOLERANCE_LENGTH) {
        bool row_lanes = self->grid.columns.count == 0 && !container->auto_repeat.at[0].some
                         && (self->grid.rows.count != 0 || container->auto_repeat.at[1].some);
        read(context, !row_lanes, container->flow_tolerance.length);
    }
    for (size_t axis = 0; axis < 2; axis++) {
        const struct grid_track_size_list *tracks = axis == 0 ? &self->grid.columns : &self->grid.rows;
        const struct grid_auto_repeat_option *repeat = &container->auto_repeat.at[axis];
        if (tracks->count == 0 && container->auto_tracks.at[axis].count == 0 && !repeat->some)
            continue;
        struct axis_length_read axis_read = {read, context, axis};
        EACH (track, *tracks) {
            style_visit_track(track, axis_length_read_track, &axis_read);
        }
        EACH (track, container->auto_tracks.at[axis]) {
            style_visit_track(track, axis_length_read_track, &axis_read);
        }
        if (repeat->some) {
            EACH (track, repeat->value.tracks) {
                style_visit_track(track, axis_length_read_track, &axis_read);
            }
        }
    }
}

// style.rs:790-793
void style_box_style_visit_all_lengths(const struct style_box_style *self,
                                       void (*read)(void *context, struct length_value), void *context) {
    struct length_only_read only = {read, context};
    style_box_style_visit_lengths(self, length_only_read_axis, &only);
    read(context, style_box_style_column_style(self)->gap);
}

// style.rs:796-800
static void style_read_maybe_dep(struct subtree_deps *deps, const struct calc_table *calc, size_t axis,
                                 struct length_value l) {
    if (!length_value_is_auto(l) && !length_value_is_nonneg_finite_px(l))
        style_read_length_deps(deps, calc, axis, l);
}

// style.rs:801-825
static void style_visit_track(const struct grid_track_size *track,
                              void (*read)(void *context, struct length_value), void *context) {
    const struct grid_track_size *pending = nullptr;
    struct grid_track_size_pointer_list overflow = {};
    for (;;) {
        switch (track->kind) {
        case GRID_TRACK_SIZE_LENGTH:
            read(context, track->length);
            break;
        case GRID_TRACK_SIZE_FIT_CONTENT:
            read(context, track->fit_content);
            break;
        case GRID_TRACK_SIZE_MIN_LENGTH:
            for (size_t i = 0; i < 2; i++)
                read(context, track->min_length.at[i]);
            break;
        case GRID_TRACK_SIZE_MIN_MAX:
            if (pending)
                PUSH(&overflow, pending);
            pending = &track->min_max->second;
            track = &track->min_max->first;
            continue;
        default:
            break;
        }
        const struct grid_track_size *next = pending;
        pending = nullptr;
        if (!next) {
            const struct grid_track_size **popped = POP(&overflow);
            if (popped)
                next = *popped;
        }
        if (!next)
            return;
        track = next;
    }
}

// style.rs:828-835
static void style_read_length_deps(struct subtree_deps *deps, const struct calc_table *calc, size_t axis,
                                   struct length_value length) {
    deps->nan_lengths += length_value_has_nan(length, calc);
    if (length_value_is_percentage(length) || length_value_is_stretch(length)) {
        deps->percentage.at[axis] += 1;
    } else if (length.kind == LENGTH_VALUE_CALC
               && calc_expression_reads_basis(calc_table_get(calc, length.calc))) {
        deps->calc.at[axis] += 1;
    }
}

// style.rs:844-851
struct style_font_style style_font_style_default(void) {
    return (struct style_font_style){
        .font = shaper_font_id(0),
        .size = 16.0f,
        .weight = 400,
        .features = {0},
    };
}

// style.rs:875-882
void style_text_style_visit_lengths(const struct style_text_style *self,
                                    void (*read)(void *context, struct length_value), void *context) {
    if (self->vertical_align.kind == STYLE_VERTICAL_ALIGN_LENGTH)
        read(context, self->vertical_align.length);
    if (self->properties.some)
        read(context, self->properties.value.value->values.indent.amount);
}

// style.rs:884-908
struct subtree_deps style_text_style_dependencies(const struct style_text_style *self,
                                                  const struct calc_table *calc) {
    struct subtree_deps deps = {};
    deps.nan_lengths = self->vertical_align.kind == STYLE_VERTICAL_ALIGN_LENGTH
                       && length_value_has_nan(self->vertical_align.length, calc);
    if (self->properties.some) {
        struct length_value amount = self->properties.value.value->values.indent.amount;
        if (amount.kind == LENGTH_VALUE_CALC) {
            if (amount.calc.value < calc->expressions.count) {
                struct calc_expression expr = calc->expressions.at[amount.calc.value];
                deps.nan_lengths += calc_expression_has_nan(expr);
                deps.calc.at[0] = calc_expression_reads_basis(expr);
            } else {
                deps.nan_lengths += 1;
            }
        } else {
            deps.nan_lengths += length_value_has_nan(amount, calc);
            deps.percentage.at[0] = length_value_is_percentage(amount);
        }
    }
    return deps;
}

// style.rs:914-916
struct line_count line_count_default(void) {
    return (struct line_count){2};
}

// style.rs:935-939
bool node_info_is_simple_flex(const struct node_info *self) {
    bool kept = (self->hints.node_flags & SUBTREE_HINTS_NODE_SIMPLE_FLEX) != 0;
    return kept || style_box_style_is_simple_flex(self->style);
}

// style.rs:942-946
static bool node_info_keeps_plain_item(const struct node_info *self) {
    return (self->hints.node_flags & SUBTREE_HINTS_NODE_PLAIN_ITEM) != 0;
}

// style.rs:950-952
bool node_info_is_plain_item(const struct node_info *self) {
    return node_info_keeps_plain_item(self) || style_box_style_is_plain_item(self->style);
}

// style.rs:956-958
bool node_info_needs_general_sizing(const struct node_info *self) {
    return !node_info_keeps_plain_item(self) && style_box_style_needs_general_sizing(self->style);
}

// style.rs:1030-1038
struct text_version text_source_id_next_version(const struct text_source_id *self) {
    if (*self->value == UINT64_MAX)
        panic(TEXT("text revision exhausted"));
    *self->value += 1;
    return (struct text_version){*self->value};
}

// style.rs:1042-1044
bool text_source_id_equal(const struct text_source_id *self, const struct text_source_id *other) {
    return self->value == other->value;
}

// style.rs:1078-1097
struct bool_option text_scan_step(struct text_scan *self, struct layout_tree *tree, struct node_key node) {
    struct slice_text_version_option_text_source_id_ref_triple text_source =
        tree->text_source(tree->self, node);
    struct slice text = text_source.first;
    if (text.length == 0) {
        *self = (struct text_scan){};
        return (struct bool_option){true, false};
    }
    enum style_white_space white_space = tree->text_style(tree->self, node)->white_space;
    struct node_key_size_size_text_version_option_style_white_space_tuple source = {
        node, (size_t)(uintptr_t)text.at, text.length, text_source.second, white_space,
    };
    struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option
        *checkpoint = &self->checkpoint;
    bool same = checkpoint->some && text_source_id_equal(&checkpoint->value.first, text_source.third)
                && node_key_size_size_text_version_option_style_white_space_tuple_equal(
                    &checkpoint->value.second, &source);
    if (!same || self->offset > text.length)
        self->offset = 0;
    struct bool_option result = text_scan_part(self, text, white_space);
    if (result.some) {
        *checkpoint =
            (struct
             text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option){};
    } else {
        struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair pair = {
            text_source_id_clone(text_source.third),
            source,
        };
        *checkpoint =
            (struct
             text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option){true,
                                                                                                        pair};
    }
    return result;
}

// style.rs:1099-1117
struct bool_option text_scan_part(struct text_scan *self, struct slice text,
                                  enum style_white_space white_space) {
    bool newline = false;
    switch (white_space) {
    case STYLE_WHITE_SPACE_NORMAL:
    case STYLE_WHITE_SPACE_NOWRAP:
        newline = true;
        break;
    case STYLE_WHITE_SPACE_PRE_LINE:
        break;
    default:
        self->offset = 0;
        return (struct bool_option){true, text.length != 0};
    }
    size_t end = self->offset + TEXT_PART_BYTES;
    if (end > text.length)
        end = text.length;
    struct slice bytes = slice_range(text, (uint32_t)self->offset, (uint32_t)end);
    bool blank = style_blank_text((struct u8_list){(uint8_t *)bytes.at, bytes.length, bytes.length}, newline);
    if (blank && end < text.length) {
        self->offset = end;
        return (struct bool_option){};
    }
    self->offset = 0;
    return (struct bool_option){true, !blank};
}

// style.rs:1122-1124
bool style_collapsible_space(uint8_t byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\f';
}

// style.rs:1127-1131
static bool style_blank_text(struct u8_list text, bool newline) {
    // CSS collapses these ASCII characters only. Non-ASCII UTF-8 bytes render.
    for (uint32_t i = 0; i < text.count; i++) {
        uint8_t byte = text.at[i];
        if (!style_collapsible_space(byte) && !(newline && byte == '\n'))
            return false;
    }
    return true;
}

// style.rs:1157-1159
struct slice tree_node_text(struct tree_node *self) {
    return self->text ? self->text->bytes : (struct slice){};
}

// style.rs:1163-1170
struct style_box_style *style_computed(struct style_box_style *style) {
    struct overflow_x2 overflow = overflow_computed_pair(style->overflow);
    if (!overflow_x2_equal(&overflow, &style->overflow)) {
        OWN(&style, style_box_style_clone(style));
        style->overflow = overflow;
    }
    return style;
}

// style.rs:1174-1181
struct style_box_style *style_anonymous_style(const struct style_box_style *style) {
    struct style_box_style value = style_box_style_default();
    value.display = STYLE_DISPLAY_BLOCK;
    value.writing = style->writing;
    value.text_orientation = style->text_orientation;
    return BOX(value);
}

// style.rs:1244-1249
bool style_check_lengths(struct subtree_deps deps, struct layout_refusal *error) {
    if (deps.nan_lengths != 0) {
        *error = (struct layout_refusal){
            .kind = LAYOUT_REFUSAL_INVALID_LENGTH,
            .invalid_length = UNIT_DIAGNOSTIC_NAN_INPUT,
        };
        return false;
    }
    return true;
}

// style.rs:1253-1256
bool style_box_style_same_flex_factors(const struct style_box_style *self,
                                       const struct style_box_style *other) {
    return float_bits(self->flex_grow) == float_bits(other->flex_grow)
           && float_bits(self->flex_shrink) == float_bits(other->flex_shrink);
}

// style.rs:1259-1272
enum style_align_items style_box_style_alignment_in(const struct style_box_style *self,
                                                    const struct style_box_style *parent) {
    switch (self->align_self) {
    case STYLE_ALIGN_SELF_AUTO:
        return parent->align_items;
    case STYLE_ALIGN_SELF_NORMAL:
        return STYLE_ALIGN_ITEMS_NORMAL;
    case STYLE_ALIGN_SELF_STRETCH:
        return STYLE_ALIGN_ITEMS_STRETCH;
    case STYLE_ALIGN_SELF_START:
        return STYLE_ALIGN_ITEMS_START;
    case STYLE_ALIGN_SELF_END:
        return STYLE_ALIGN_ITEMS_END;
    case STYLE_ALIGN_SELF_FLEX_START:
        return STYLE_ALIGN_ITEMS_FLEX_START;
    case STYLE_ALIGN_SELF_FLEX_END:
        return STYLE_ALIGN_ITEMS_FLEX_END;
    case STYLE_ALIGN_SELF_CENTER:
        return STYLE_ALIGN_ITEMS_CENTER;
    case STYLE_ALIGN_SELF_BASELINE:
        return STYLE_ALIGN_ITEMS_BASELINE;
    case STYLE_ALIGN_SELF_LAST_BASELINE:
        return STYLE_ALIGN_ITEMS_LAST_BASELINE;
    }
    UNREACHABLE("every align-self value has an alignment");
}

// style.rs:1278-1290
// Resolve cross-axis alignment in the flex container `parent`, including whether the
// line stretches the box. An automatic cross margin takes precedence over stretching.
struct style_align_items_bool_pair style_box_style_cross_alignment(const struct style_box_style *self,
                                                                   const struct style_box_style *parent,
                                                                   size_t cross) {
    enum style_align_items alignment = style_box_style_alignment_in(self, parent);
    bool stretches = (alignment == STYLE_ALIGN_ITEMS_STRETCH || alignment == STYLE_ALIGN_ITEMS_NORMAL)
                     && length_value_is_auto(self->size.at[cross])
                     && !flex_item_keywords_preferred(self->flex_item_keywords, cross).some;
    struct size_x2 sides = writing_axis_sides(self->writing, cross);
    for (size_t i = 0; stretches && i < 2; i++)
        stretches = !length_value_is_auto(self->margin.at[sides.at[i]]);
    // Explicit stretch fills the flex line regardless of self-alignment.
    return (struct style_align_items_bool_pair){alignment,
                                                stretches || length_value_is_stretch(self->size.at[cross])};
}
