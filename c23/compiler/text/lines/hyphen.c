// text/engine/src/lines/hyphen.rs
#include "../text.h"

// Whether the cells from `from` to `to` are all spaces in the style `style`.
static bool hyphen_spaces_in_style(const struct items_flow *flow, size_t from, size_t to, size_t style) {
    for (size_t i = from; i < to; i++)
        if (items_cell_ch(flow->cells.at[i]) != ' ' || items_flow_style(flow, i) != style)
            return false;
    return true;
}

// Whether the cells from `from` to `to` are all spaces.
static bool hyphen_spaces(const struct items_flow *flow, size_t from, size_t to) {
    for (size_t i = from; i < to; i++)
        if (items_cell_ch(flow->cells.at[i]) != ' ')
            return false;
    return true;
}

// hyphen.rs:28-86
// The cell after the spaces that follow the soft hyphen at `cell`, and what follows it there, or `None` where no
// wrap after it could show one.
struct size_hyphen_following_pair_option hyphen_following(const struct items_flow *flow,
                                                          struct style_text_style_list styles,
                                                          struct u8_option_list levels, size_t cell) {
    size_t style = items_flow_style(flow, cell);
    if (cell + 1 < flow->cells.count && items_cell_ch(flow->cells.at[cell + 1]) == ' '
        && styles.at[items_flow_style(flow, cell + 1)].white_space == STYLE_WHITE_SPACE_BREAK_SPACES) {
        // A kept space fits separately. Its preceding word is still
        // offered with the discretionary glyph when deciding its bidi run.
        return (struct size_hyphen_following_pair_option){true, {cell + 1, HYPHEN_FOLLOWING_HIDDEN}};
    }
    bool has_space = false;
    size_t space = 0, end = cell + 1;
    while (end < flow->cells.count) {
        struct items_cell c = flow->cells.at[end];
        if (items_cell_ch(c) == ' '
            && whitespace_phase_two(styles.at[items_flow_style(flow, end)].white_space) != TRAILING_KEEP) {
            if (!has_space) {
                space = end;
                has_space = true;
            }
        } else if (!items_cell_is_outside_line_breaking(c)) {
            break;
        }
        end++;
    }
    if (!has_space) {
        if (end == flow->cells.count)
            return (struct size_hyphen_following_pair_option){true, {end, HYPHEN_FOLLOWING_HIDDEN}};
        return (struct size_hyphen_following_pair_option){};
    }
    bool same_start = space == cell + 1 && items_flow_style(flow, space) == style
                      && items_flow_same_text_item(flow, cell, space);
    bool same_text =
        same_start && end < flow->cells.count && items_cell_is_text(flow->cells.at[end])
        && items_flow_style(flow, end) == style && hyphen_spaces_in_style(flow, space, end, style)
        && items_flow_same_text_item(flow, space, end) && u8_option_equal(levels.at[space], levels.at[end]);
    bool hanging =
        whitespace_phase_two(styles.at[items_flow_style(flow, space)].white_space) == TRAILING_HANG;
    bool trailing_item = same_start && hanging && end < flow->cells.count
                         && items_flow_same_text_item(flow, cell, end - 1) && hyphen_spaces(flow, space, end)
                         && items_flow_opens_inline_at(flow, items_flow_byte(flow, end));
    enum hyphen_following following;
    if (same_text)
        following = HYPHEN_FOLLOWING_WITHIN_TEXT;
    else if (trailing_item)
        following = HYPHEN_FOLLOWING_TRAILING_ITEM;
    else if (!same_start && hanging)
        following = HYPHEN_FOLLOWING_HANGING_ITEM;
    else
        following = HYPHEN_FOLLOWING_HIDDEN;
    return (struct size_hyphen_following_pair_option){true, {end, following}};
}

// hyphen.rs:91-98
// A soft wrap trims the separator after an untaken discretionary. It can leave a distinct zero-width bidi fragment
// where that separator changes level. A hanging separator already has a fragment of its own.
bool hyphen_hidden_piece(struct prepared_ref p, size_t cell, size_t start, size_t end) {
    const struct spaced_hyphen *h = prepared_core_spaced_hyphen(p.core, start, end);
    return h && h->cell == cell
           && (whitespace_phase_two(p.core->styles->at[items_flow_style(&p.core->flow, cell)].white_space)
                   == TRAILING_HANG
               || (cell > 0
                   && u8_option_equal(bidi_paragraph_level(&p.core->bidi, cell - 1),
                                      bidi_paragraph_level(&p.core->bidi, cell + 1))));
}

// hyphen.rs:103-109
// Whether a line wrapped after the spaces shows the hyphen, given the line's advance through them.
bool hyphen_following_shows(enum hyphen_following self, double through_spaces, double available) {
    switch (self) {
    case HYPHEN_FOLLOWING_WITHIN_TEXT:
        return true;
    case HYPHEN_FOLLOWING_HANGING_ITEM:
        return !layout_unit_fits(through_spaces, available);
    case HYPHEN_FOLLOWING_HIDDEN:
    case HYPHEN_FOLLOWING_TRAILING_ITEM:
        return false;
    }
    UNREACHABLE("hyphen following");
}

// hyphen.rs:113-136
struct line_selection_extension_layout_unit_pair_option spaced_hyphen_selection_extension(
    const struct spaced_hyphen *self, struct prepared_ref p, size_t first, double before, double available) {
    size_t space = self->cell + 1;
    if (self->following != HYPHEN_FOLLOWING_TRAILING_ITEM || !layout_unit_fits(before, available)
        || layout_unit_fits(before + p.core->prefix.at[space + 1] - p.core->prefix.at[space], available))
        return (struct line_selection_extension_layout_unit_pair_option){};
    struct layout_unit width = lines_unit(self->width, ROUNDING_NEAREST_AWAY);
    struct u8_option space_level = bidi_paragraph_level(&p.core->bidi, space);
    struct line_selection_extension extension = {
        .source = {items_flow_source_start(&p.core->flow, first),
                   items_flow_source_end(&p.core->flow, self->end - 1)},
        .advance = prepared_core_base_at(p.core, self->cell) == 1
                       ? layout_unit_sub_sub(LAYOUT_UNIT_ZERO, width)
                       : width,
    };
    bool rtl = space_level.some && space_level.value % 2 != 0;
    return (struct line_selection_extension_layout_unit_pair_option){
        true, {extension, rtl ? layout_unit_sub_sub(LAYOUT_UNIT_ZERO, width) : width}};
}

// hyphen.rs:138-140
bool spaced_hyphen_shows(const struct spaced_hyphen *self, double through_spaces, double available) {
    return hyphen_following_shows(self->following, through_spaces, available);
}

// hyphen.rs:145-156
// Empty decorations that push a fitting hyphenated word past the offer follow the unhyphenated word. An opening
// inline starts a fresh item.
bool hyphen_decoration_displaces(struct prepared_ref p, size_t cell, size_t end, double word,
                                 double available) {
    return cell + 1 < end && layout_unit_fits(word, available)
           && !layout_unit_fits(word + (p.core->prefix.at[end] - p.core->prefix.at[cell + 1]), available)
           && !items_flow_opens_inline_at(&p.core->flow, items_flow_byte(&p.core->flow, end));
}
