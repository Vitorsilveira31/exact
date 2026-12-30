// text/engine/src/linebreak/css.rs
#include "../text.h"

// A break that may be absent, as `Option<CssBreak>` of the Rust.
struct css_break_maybe {
    bool some;
    struct css_break value;
};

// Defined in linebreak/css-2.c, which the header does not declare.
struct segmentation_list css_breaks_in_flow(struct items_flow_ref_break_input_ref_pair __arg0,
                                            struct style_text_style_list styles, struct shaper *shaper,
                                            const struct grapheme_bounds *clusters, struct break_state state,
                                            struct work_work *work,
                                            void (*emit)(void *context, struct css_break), void *context);

static bool css_project_space(struct items_cell cell) {
    uint32_t ch = items_cell_ch(cell);
    return ch == ' ' || ch == '\t';
}

static bool css_previous_wraps(const struct items_flow *visible, size_t previous,
                               struct style_text_style_list styles) {
    return whitespace_wraps(css_line_break_config_at(visible, previous, styles).white_space);
}

static bool css_any_true(struct bool_list list) {
    for (uint32_t i = 0; i < list.count; i++)
        if (list.at[i])
            return true;
    return false;
}

static void css_for_flow_found(void *context, struct css_break b) {
    work_parts_css_break_push(context, b);
}

// css.rs:22-28
struct css_line_break_config css_line_break_config_at(const struct items_flow *flow, size_t i,
                                                      struct style_text_style_list styles) {
    struct css_line_break_config config =
        css_line_break_config_from_style_text_style_ref(&styles.at[items_flow_style(flow, i)]);
    if (items_cell_collapsed_wrap(flow->cells.at[i]))
        config.white_space = STYLE_WHITE_SPACE_NORMAL;
    return config;
}

// css.rs:30-34
bool css_line_break_config_emergency(struct css_line_break_config self) {
    return whitespace_wraps(self.white_space)
           && (self.word_break == WORD_BREAK_BREAK_WORD || self.overflow_wrap != STYLE_OVERFLOW_WRAP_NORMAL);
}

// css.rs:37-45
struct css_line_break_config css_line_break_config_from_style_text_style_ref(
    const struct style_text_style *s) {
    return (struct css_line_break_config){
        .white_space = whitespace_wrapping_mode(s),
        .line_break = s->line_break,
        .word_break = s->word_break,
        .overflow_wrap = s->overflow_wrap,
        .lang = s->lang,
    };
}

// css.rs:73-129
struct segmentation_list css_for_flow(struct items_flow_ref_grapheme_bounds_ref_pair __arg0,
                                      struct style_text_style_list styles, struct shaper *shaper,
                                      struct break_state state, struct bool_x5 __arg4, struct work_work *work,
                                      void (*emit)(void *context, struct css_break), void *context) {
    const struct items_flow *flow = __arg0.first;
    const struct grapheme_bounds *clusters = __arg0.second;
    bool places = __arg4.at[0], end_stays = __arg4.at[1], newline = __arg4.at[2];
    bool break_spaces = __arg4.at[3], separated = __arg4.at[4];
    if (!flow->has_paint_positions)
        return css_breaks_in_flow((struct items_flow_ref_break_input_ref_pair){flow, nullptr}, styles, shaper,
                                  clusters, state, work, emit, context);

    struct break_input input = css_project_break_input(flow, styles, newline, work);
    const struct items_flow *visible = &input.visible;
    struct bool_option vis_ascii = {true, items_flow_is_ascii(visible)};
    struct grapheme_bounds visible_clusters = grapheme_boundary_steps_compact(
        shape_paragraph_as_str(&visible->text), visible->cells.count, vis_ascii, work);
    // Restore the original offsets before publishing any projected breaks.
    struct work_parts_css_break found = work_parts_css_break_default();
    struct segmentation_list words =
        css_breaks_in_flow((struct items_flow_ref_break_input_ref_pair){flow, &input}, styles, shaper,
                           &visible_clusters, state, work, css_for_flow_found, &found);
    struct bool_x4 flags = {.at = {places, end_stays, break_spaces, separated}};
    struct css_break_list breaks =
        css_restore_breaks(work_parts_css_break_gather(found, work), &input, flow, styles, flags, work)
            .breaks;
    EACH (segmentation, words) {
        EACH (byte, segmentation->boundaries)
            *byte = input.original.at[items_flow_index(visible, *byte)];
    }
    size_t flow_len = shape_paragraph_as_str(&flow->text).length;
    struct css_break *last = LAST(breaks);
    if (!last || last->byte < flow_len) {
        struct break_state s = last ? last->after_lookahead : state;
        PUSH(&breaks, ((struct css_break){flow_len, BREAK_KIND_END, s, s}));
    }
    EACH (b, breaks)
        emit(context, *b);
    return words;
}

// css.rs:143-297
struct css_restored css_restore_breaks(struct css_break_list found, const struct break_input *input,
                                       const struct items_flow *flow, struct style_text_style_list styles,
                                       struct bool_x4 __arg4, struct work_work *work) {
    (void)work;
    bool both = __arg4.at[0], end_stays = __arg4.at[1], break_spaces = __arg4.at[2], separated = __arg4.at[3];
    const struct items_flow *visible = &input->visible;
    const struct size_break_kind_pair *extra = input->extra.at;
    uint32_t extra_count = both ? input->extra.count : 0;
    uint32_t extra_at = 0;
    struct css_restored restored = {};
    size_t visited = 0;
    bool follows_text = false, decorated = false;
    EACH (found_break, found) {
        struct css_break b = *found_break;
        size_t at = items_flow_index(visible, b.byte);
        for (size_t i = visited; i < at; i++) {
            struct items_cell cell = visible->cells.at[i];
            size_t byte = input->original.at[i];
            if (items_cell_is_forced_break(cell)) {
                follows_text = decorated = false;
            } else if (items_cell_ch(cell) != ' ') {
                follows_text = true;
            } else if (break_spaces && !follows_text && !decorated) {
                decorated = css_any_true(items_flow_opening_decorations_at(flow, byte));
            }
        }
        visited = at;
        // Where the cells left out before this break begin: the end of the
        // visible cell before it.
        size_t before = 0;
        if (at > 0)
            before = input->original.at[at - 1] + character_length(items_cell_ch(visible->cells.at[at - 1]));
        struct css_break_maybe both_sides = {};
        struct css_break_maybe before_last = {};
        if (b.kind == BREAK_KIND_FORCED) {
            b.byte = before;
        } else {
            b.byte = input->original.at[at];
            // A place can stay on the line if its preceding text fits.
            // Otherwise the break before it takes the place to the next line.
            size_t start = items_flow_index(flow, before);
            if (start < flow->cells.count && items_cell_is_closing_edge(flow->cells.at[start]))
                start++;
            size_t start_byte = items_flow_byte(flow, start);
            size_t places_end = items_flow_index(flow, b.byte);
            // An empty inline keeps the break after itself. A place
            // opening a new inline wraps with that inline.
            bool place = false, empty = false;
            struct size_option boundary = {};
            bool split_group = false;
            size_t last = start_byte;
            for (size_t k = start; k < places_end; k++) {
                struct items_cell c = flow->cells.at[k];
                if (!items_cell_is_place(c)) {
                    empty = true;
                } else if (!boundary.some && (!place || (separated && b.kind == BREAK_KIND_SOFT))
                           && (empty
                               || (b.kind == BREAK_KIND_SOFT
                                   && items_flow_opens_inline_at(flow, items_cell_byte(c))))) {
                    boundary = (struct size_option){true, items_cell_byte(c)};
                    split_group = place;
                }
                if (place && items_cell_is_place(c))
                    last = items_cell_byte(c);
                place = place || items_cell_is_place(c);
            }
            bool resumes = boundary.some && !items_flow_opens_inline_at(flow, boundary.value)
                           && b.kind == BREAK_KIND_SOFT;
            if (both && place && at > 0 && (resumes || css_previous_wraps(visible, at - 1, styles))) {
                enum break_kind kind = b.kind == BREAK_KIND_END ? BREAK_KIND_SOFT : b.kind;
                // The last place can carry its inline's closing edge onto a
                // new line even if the preceding places still fit.
                if (!empty && last > start_byte && items_cell_ch(visible->cells.at[at - 1]) == ' '
                    && items_flow_resumes_outer_text(flow, start_byte, b.byte)) {
                    struct css_break split = b;
                    split.byte = last;
                    split.kind = BREAK_KIND_SOFT;
                    before_last = (struct css_break_maybe){true, split};
                }
                // The paragraph's last break stays its end: the opportunity
                // after the empty inline is a break of its own before it.
                // A place that starts an inline wraps with the following
                // separator unless that separator resumes the outer text.
                bool between_spaces =
                    break_spaces
                    && (follows_text || (decorated && !empty) || !css_previous_wraps(visible, at - 1, styles))
                    && (!boundary.some || !items_flow_opens_inline_at(flow, boundary.value)
                        || items_flow_resumes_outer_text(flow, boundary.value, b.byte))
                    && at < visible->cells.count && items_cell_ch(visible->cells.at[at]) == ' '
                    && items_cell_ch(visible->cells.at[at - 1]) == ' '
                    && (styles.at[items_flow_style(visible, at - 1)].white_space
                            == STYLE_WHITE_SPACE_BREAK_SPACES
                        || styles.at[items_flow_style(visible, at - 1)].white_space == STYLE_WHITE_SPACE_PRE);
                if (boundary.some && (b.kind == BREAK_KIND_SOFT || !end_stays) && !between_spaces) {
                    if (split_group) {
                        struct css_break whole = b;
                        whole.byte = start_byte;
                        both_sides = (struct css_break_maybe){true, whole};
                    }
                    b.byte = boundary.value;
                } else {
                    size_t at_byte = start_byte;
                    if (boundary.some && kind == BREAK_KIND_SOFT && !split_group)
                        at_byte = boundary.value;
                    struct css_break whole = b;
                    whole.byte = at_byte;
                    whole.kind = kind;
                    both_sides = (struct css_break_maybe){true, whole};
                }
            }
        }
        // A closing edge can split a group between two emergency breaks.
        struct css_break_maybe inner = {};
        if (before_last.some && before_last.value.byte < b.byte)
            inner = before_last;
        struct css_break_maybe candidates[3] = {both_sides, inner, {true, b}};
        for (size_t c = 0; c < 3; c++) {
            if (!candidates[c].some)
                continue;
            struct css_break next = candidates[c].value;
            while (extra_at < extra_count && extra[extra_at].first <= next.byte) {
                size_t byte = extra[extra_at].first;
                enum break_kind kind = extra[extra_at].second;
                extra_at++;
                if (byte < next.byte) {
                    struct css_break piece = b;
                    piece.byte = byte;
                    piece.kind = kind;
                    PUSH(&restored.breaks, piece);
                } else if (next.kind == BREAK_KIND_EMERGENCY) {
                    next.kind = kind;
                }
            }
            PUSH(&restored.breaks, next);
        }
    }
    return restored;
}

// css.rs:308-403
struct break_input css_project_break_input(const struct items_flow *flow, struct style_text_style_list styles,
                                           bool newline, struct work_work *work) {
    // Empty inline boxes and out-of-flow places need a paint position and
    // occupy no character in line breaking. Keep the original byte for each
    // retained scalar.
    struct break_input input = {
        .visible = items_flow_with_capacity(shape_paragraph_as_str(&flow->text).length, flow->cells.count)};
    // The first place and the first that resumes the outer text can
    // stand on different lines when the preceding word overflows.
    struct size_option place = {};
    struct size_option outer = {};
    bool leading = true;
    for (uint32_t ci = 0; ci < flow->cells.count; ci++) {
        struct items_cell cell = flow->cells.at[ci];
        if (!items_cell_is_outside_line_breaking(cell)) {
            struct size_option resume = TAKE(&outer);
            struct size_option placed = TAKE(&place);
            struct items_cell *last_visible = LAST(input.visible.cells);
            if (placed.some && last_visible) {
                struct items_cell previous = *last_visible;
                const struct style_text_style *left =
                    &styles.at[items_flow_style(&input.visible, input.visible.cells.count - 1)];
                const struct style_text_style *right = &styles.at[items_flow_style(flow, ci)];
                bool forced = newline && items_cell_is_forced_break(cell);
                bool after_space = false;
                if (css_project_space(previous) && (css_project_space(cell) || forced)) {
                    switch (whitespace_wrapping_mode(left)) {
                    case STYLE_WHITE_SPACE_NORMAL:
                    case STYLE_WHITE_SPACE_PRE_LINE:
                        after_space = !whitespace_collapses(right->white_space);
                        break;
                    case STYLE_WHITE_SPACE_PRE_WRAP:
                        after_space = true;
                        break;
                    case STYLE_WHITE_SPACE_BREAK_SPACES:
                        after_space = forced;
                        break;
                    default:
                        break;
                    }
                }
                // A closing edge cannot create a break inside one collapsed run.
                enum style_white_space mode = whitespace_wrapping_mode(right);
                bool before_space =
                    !css_project_space(previous) && items_cell_ch(cell) == ' '
                    && (mode == STYLE_WHITE_SPACE_NORMAL || mode == STYLE_WHITE_SPACE_PRE_LINE);
                // The newline suppresses the projected break before it.
                // A place can still leave the preceding word at an emergency break.
                if (items_cell_is_forced_break(cell) && !css_project_space(previous)
                    && css_line_break_config_emergency(css_line_break_config_from_style_text_style_ref(left)))
                    PUSH(&input.extra, {placed.value, BREAK_KIND_EMERGENCY});
                bool resume_is_byte = resume.some && resume.value == placed.value;
                if (after_space && !resume_is_byte)
                    PUSH(&input.extra, {placed.value, BREAK_KIND_SOFT});
                if (after_space || before_space) {
                    if (resume.some)
                        PUSH(&input.extra, {resume.value, BREAK_KIND_SOFT});
                }
                // A new inline can leave the empty box on the preceding line.
                if (after_space && resume.some && items_cell_ch(cell) == ' '
                    && items_cell_is_empty_inline(flow->cells.at[ci - 1])
                    && items_flow_opens_inline_at(flow, items_cell_byte(cell)))
                    PUSH(&input.extra, {items_cell_byte(cell), BREAK_KIND_SOFT});
            }
            if (items_cell_ch(cell) != ' ')
                leading = items_cell_is_forced_break(cell);
            items_flow_push_copied_cell(&input.visible, flow, ci);
            PUSH(&input.original, items_cell_byte(cell));
        } else if (leading && ci > 0 && items_cell_is_empty_inline(cell)
                   && items_cell_ch(flow->cells.at[ci - 1]) == ' '
                   && whitespace_wrapping_mode(&styles.at[items_flow_style(flow, ci - 1)])
                          == STYLE_WHITE_SPACE_BREAK_SPACES) {
            PUSH(&input.extra, {items_cell_byte(cell), BREAK_KIND_EMERGENCY});
        } else if (items_cell_is_place(cell)) {
            if (!place.some)
                place = (struct size_option){true, items_cell_byte(cell)};
            if (!outer.some
                && items_flow_resumes_outer_text(flow, items_cell_byte(cell), items_cell_byte(cell)))
                outer = (struct size_option){true, items_cell_byte(cell)};
        }
    }
    items_flow_finish_indices(&input.visible, work);
    PUSH(&input.original, shape_paragraph_as_str(&flow->text).length);
    return input;
}
