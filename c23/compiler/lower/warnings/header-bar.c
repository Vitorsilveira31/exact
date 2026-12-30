// contract/lower/src/warnings/header_bar.rs
#include "../lower.h"

static bool header_bar_hidden_label(struct ast_attr_list attrs);
static bool header_bar_holds_placed(const struct ast_node *node, bool needs_subtitle,
                                    struct style_decl_list styles);
static bool header_bar_colour_fill(const struct ast_attr *a);
static bool header_bar_glyph_line(const struct ast_node *node, struct style_decl_list styles);
static bool header_bar_title_row(const struct ast_node *row, struct style_decl_list styles);
bool header_bar_has_press(const struct ast_node *node);
static bool header_bar_painted(const struct ast_attr *a);
static bool header_bar_disabled(const struct ast_attr *a);
static bool header_bar_opens(struct slice_option command);
static bool header_bar_is(struct slice_option value, const char *word);
static struct slice header_bar_trim_end(struct slice text, struct slice suffix);

// The value is present and reads `word`.
static bool header_bar_is(struct slice_option value, const char *word) {
    return value.some && slice_is(value.value, word);
}

// A `disabled` attribute written with a value that is not a bool or text.
static bool header_bar_disabled(const struct ast_attr *a) {
    return slice_is(a->name, "disabled")
           && (a->value.kind == EXPR_STR || (a->value.kind == EXPR_BOOL && a->value.bool_.value));
}

// A command that opens what it names (`Invocation::opens`).
static bool header_bar_opens(struct slice_option command) {
    return command.some
           && (slice_is_ignore_case(command.value, "show-modal")
               || slice_is_ignore_case(command.value, "show-popover")
               || slice_is_ignore_case(command.value, "toggle-popover"));
}

// header_bar.rs:36-47
static bool header_bar_hidden_label(struct ast_attr_list attrs) {
    if (!header_bar_is(warnings_literal(attrs, TEXT("visibility")), "hidden"))
        return false;
    EACH (a, attrs) {
        if (slice_in(a->name, "testId", "aria-label"))
            continue;
        // A disabled part lowers to a DisabledStyled property on the label.
        if (!tags_style(a->name))
            return false;
        struct slice_slice_pair_option state = state_of(a->name);
        if (state.some && slice_is(state.value.first, "disabled"))
            return false;
    }
    return true;
}

// header_bar.rs:49-132
enum header_bar_part header_bar_part(const struct ast_node *node, struct style_decl_list styles) {
    if (warnings_metadata(node))
        return HEADER_BAR_PART_HIDDEN;
    if (node->kind != AST_NODE_ELEMENT)
        return HEADER_BAR_PART_DOUBT;
    struct slice tag = node->element.tag;
    struct expr_list positional = node->element.positional;
    struct ast_attr_list attrs = node->element.attrs;
    struct ast_node_list children = node->element.children;
    if (warnings_has(attrs, TEXT("class"))) {
        struct ast_attr_list_option styled = warnings_styled_attrs(tag, attrs, styles);
        if (styled.some)
            attrs = styled.value;
    }
    // A popover or dialog shows over the page when opened, not in the bar.
    if (header_bar_is(warnings_literal(attrs, TEXT("display")), "none")
        || warnings_has(attrs, TEXT("popover")) || slice_is(tag, "dialog"))
        return HEADER_BAR_PART_HIDDEN;
    if (warnings_computed(attrs, TEXT("role")) || warnings_computed(attrs, TEXT("display")))
        return HEADER_BAR_PART_DOUBT;
    struct slice_option role = warnings_literal(attrs, TEXT("role"));
    if (header_bar_is(role, "tablist"))
        return HEADER_BAR_PART_TABLIST;
    // A heading that presses is still the heading, as the kernel's bar
    // takes it (`exact_kernel_style::bars`).
    if (slice_is(tag, "text") && header_bar_is(role, "heading"))
        return HEADER_BAR_PART_HEADING;
    bool item = false;
    EACH (a, attrs)
        item |= header_bar_disabled(a);
    item = item
           || (warnings_has(attrs, TEXT("popovertarget"))
               && !header_bar_is(warnings_literal(attrs, TEXT("popovertargetaction")), "hide"))
           || (warnings_has(attrs, TEXT("commandfor"))
               && header_bar_opens(warnings_literal(attrs, TEXT("command"))));
    if (warnings_has(attrs, TEXT("press")) || (slice_is(tag, "button") && item))
        return HEADER_BAR_PART_PRESSABLE;
    bool commandfor = warnings_has(attrs, TEXT("commandfor"));
    bool decided = false;
    EACH (a, attrs)
        decided |= a->value.kind != EXPR_BOOL && a->value.kind != EXPR_STR
                   && (slice_is(a->name, "disabled") || (slice_is(a->name, "command") && commandfor));
    if (slice_is(tag, "button") && decided)
        return HEADER_BAR_PART_DOUBT;
    struct slice_option href = warnings_literal(attrs, TEXT("href"));
    if (slice_is(tag, "link")
        || (slice_is(tag, "select")
            && header_bar_is(warnings_literal(attrs, TEXT("toolbarPlacement")), "search"))
        || header_bar_is(role, "link") || (href.some && href.value.length > 0)
        || (header_bar_is(role, "status") && !slice_is(tag, "header")))
        return HEADER_BAR_PART_ITEM;
    bool boxes = slice_list_has(WARNINGS_BOXES, tag);
    if (boxes && header_bar_hidden_label(attrs))
        return HEADER_BAR_PART_HIDDEN;
    if (slice_is(tag, "text") && positional.count > 0 && children.count == 0
        && header_bar_hidden_label(attrs))
        return HEADER_BAR_PART_HIDDEN;
    if (warnings_computed(attrs, TEXT("href")))
        return boxes ? HEADER_BAR_PART_MAYBE_LINK : HEADER_BAR_PART_DOUBT;
    if (slice_is(tag, "text") && !role.some)
        return HEADER_BAR_PART_TEXT;
    if (slice_is(tag, "input") && warnings_computed(attrs, TEXT("type")))
        return HEADER_BAR_PART_DOUBT;
    if (slice_is(tag, "input") && header_bar_is(warnings_literal(attrs, TEXT("type")), "search"))
        return HEADER_BAR_PART_SEARCH;
    if (boxes)
        return HEADER_BAR_PART_BOX;
    return HEADER_BAR_PART_OTHER;
}

// header_bar.rs:136-149
// Whether the subtree holds something the bar places or the compiler cannot see through: then a
// box around it is walked, not dropped whole.
static bool header_bar_holds_placed(const struct ast_node *node, bool needs_subtitle,
                                    struct style_decl_list styles) {
    EACH (k, warnings_kids(node)) {
        switch (header_bar_part(k, styles)) {
        case HEADER_BAR_PART_DOUBT:
        case HEADER_BAR_PART_HEADING:
        case HEADER_BAR_PART_SEARCH:
        case HEADER_BAR_PART_TABLIST:
        case HEADER_BAR_PART_PRESSABLE:
        case HEADER_BAR_PART_MAYBE_LINK:
        case HEADER_BAR_PART_ITEM:
            return true;
        case HEADER_BAR_PART_BOX:
            if (header_bar_holds_placed(k, needs_subtitle, styles))
                return true;
            break;
        case HEADER_BAR_PART_TEXT:
            if (needs_subtitle)
                return true;
            break;
        case HEADER_BAR_PART_HIDDEN:
        case HEADER_BAR_PART_OTHER:
            break;
        }
    }
    return false;
}

// header_bar.rs:151-167
bool header_bar_spacer(const struct ast_node *node, struct style_decl_list styles, bool after_heading) {
    if (after_heading && header_bar_has_style(node, styles, header_bar_painted))
        return false;
    EACH (child, warnings_kids(node)) {
        enum header_bar_part part = header_bar_part(child, styles);
        if (part == HEADER_BAR_PART_HIDDEN)
            continue;
        if (part != HEADER_BAR_PART_BOX || !header_bar_spacer(child, styles, after_heading))
            return false;
    }
    return true;
}

// header_bar.rs:169-175
bool header_bar_holds_heading(const struct ast_node *node, struct style_decl_list styles) {
    EACH (k, warnings_kids(node)) {
        enum header_bar_part part = header_bar_part(k, styles);
        if (part == HEADER_BAR_PART_HEADING)
            return true;
        if ((part == HEADER_BAR_PART_BOX || part == HEADER_BAR_PART_PRESSABLE || part == HEADER_BAR_PART_ITEM
             || part == HEADER_BAR_PART_MAYBE_LINK)
            && header_bar_holds_heading(k, styles))
            return true;
    }
    return false;
}

// header_bar.rs:177-184
bool header_bar_has_style(const struct ast_node *node, struct style_decl_list styles,
                          bool (*test)(const struct ast_attr *)) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    struct ast_attr_list attrs = node->element.attrs;
    EACH (a, attrs)
        if (test(a))
            return true;
    if (!warnings_has(attrs, TEXT("class")))
        return false;
    struct ast_attr_list_option rows = warnings_styled_attrs(node->element.tag, attrs, styles);
    if (!rows.some)
        return false;
    EACH (a, rows.value)
        if (test(a))
            return true;
    return false;
}

// header_bar.rs:187-189
// A passive box with a colour fill before the heading can be an avatar.
static bool header_bar_colour_fill(const struct ast_attr *a) {
    return slice_in(a->name, "background-color", "background");
}

// A row that paints the box: a colour fill, or a background image other than `none`. A value the
// compiler cannot read counts as painted.
static bool header_bar_painted(const struct ast_attr *a) {
    if (header_bar_colour_fill(a))
        return true;
    if (!slice_is(a->name, "background-image"))
        return false;
    struct slice_syntax_span_pair_list_option values = shorthands_literals(&a->value);
    if (!values.some)
        return true;
    EACH (value, values.value)
        if (!slice_is_ignore_case(slice_trim(value->first), "none"))
            return true;
    return false;
}

// header_bar.rs:193-204
// A passive box of texts and symbol images, one of each at least: a subtitle's line of glyphs ("🔕
// Muted ⏱ 1w").
static bool header_bar_glyph_line(const struct ast_node *node, struct style_decl_list styles) {
    bool symbols = false, text = false;
    EACH (k, warnings_kids(node)) {
        enum header_bar_part part = header_bar_part(k, styles);
        if (part == HEADER_BAR_PART_TEXT)
            text = true;
        else if (part == HEADER_BAR_PART_OTHER && header_bar_symbol(k))
            symbols = true;
        else if (part != HEADER_BAR_PART_HIDDEN)
            return false;
    }
    return symbols && text && !header_bar_has_style(node, styles, header_bar_colour_fill);
}

// header_bar.rs:207-220
bool header_bar_symbol(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "image"))
        return false;
    struct expr_list positional = node->element.positional;
    if (positional.count == 0)
        return false;
    const struct expr *first = positional.at;
    return first->kind != EXPR_STR || slice_starts(first->str.text, TEXT("symbol:"));
}

// header_bar.rs:226-259
// Whether `row` is the heading's row, whose unfilled symbol images the iOS title draws beside its
// text (`HeaderTitle`, NavigationTitleIOS.swift): a flex row holding the heading, each other
// child shown there a bar item or such an image.
static bool header_bar_title_row(const struct ast_node *row, struct style_decl_list styles) {
    if (row->kind != AST_NODE_ELEMENT)
        return false;
    struct slice tag = row->element.tag;
    struct ast_attr_list attrs = row->element.attrs;
    struct ast_node_list children = row->element.children;
    struct slice_option display = warnings_literal(attrs, TEXT("display"));
    bool flex = display.some ? slice_is(display.value, "flex") : slice_is(tag, "row");
    struct slice_option direction = warnings_literal(attrs, TEXT("flex-direction"));
    if (!flex || (direction.some && !slice_is(direction.value, "row")))
        return false;
    bool heading = false;
    EACH (k, children) {
        enum header_bar_part part = header_bar_part(k, styles);
        if (part == HEADER_BAR_PART_HEADING) {
            heading = true;
            continue;
        }
        if (part == HEADER_BAR_PART_OTHER && header_bar_symbol(k)
            && !header_bar_has_style(k, styles, header_bar_colour_fill))
            continue;
        switch (part) {
        case HEADER_BAR_PART_HIDDEN:
        case HEADER_BAR_PART_DOUBT:
        case HEADER_BAR_PART_MAYBE_LINK:
        case HEADER_BAR_PART_PRESSABLE:
        case HEADER_BAR_PART_ITEM:
        case HEADER_BAR_PART_SEARCH:
        case HEADER_BAR_PART_TABLIST:
            break;
        default:
            return false;
        }
    }
    return heading;
}

// header_bar.rs:287-289
bool header_bar_bar_untitled(const struct header_bar_bar *self) {
    return self->headings == 0 && self->placed && !self->avatar && self->unplaced.count == 0;
}

// header_bar.rs:293-297
bool header_bar_untitled(const struct ast_node *header, struct style_decl_list styles) {
    struct header_bar_bar bar = {};
    header_bar_walk(header, &bar, styles);
    return header_bar_bar_untitled(&bar) && !bar.doubt;
}

// The text of `text` without its trailing `suffix`, repeated as often as it is there.
static struct slice header_bar_trim_end(struct slice text, struct slice suffix) {
    struct slice rest;
    while (slice_strip_suffix(text, suffix, &rest))
        text = rest;
    return text;
}

// header_bar.rs:319-384
void header_bar_route_header(struct ast_node_list children, struct ast_node_ref_list after,
                             struct style_decl_list styles, struct lower_error_list *out) {
    children = warnings_after_metadata(children);
    if (children.count && (children.at[0].kind == AST_NODE_WHEN || children.at[0].kind == AST_NODE_MATCH)) {
        struct ast_node_ref_list rest = {};
        for (uint32_t i = 1; i < children.count; i++)
            PUSH(&rest, &children.at[i]);
        EACH (n, after)
            PUSH(&rest, *n);
        struct ast_node_list_list branches = ast_node_child_lists(&children.at[0]);
        for (uint32_t i = 0; i < branches.count; i++)
            header_bar_route_header(branches.at[i], rest, styles, out);
        return;
    }
    if (children.count == 0 || children.at[0].kind != AST_NODE_ELEMENT)
        return;
    const struct ast_node *header = &children.at[0];
    if (!slice_is(header->element.tag, "header") || nested_header_no_bar(header->element.attrs))
        return;
    struct header_bar_bar bar = {};
    header_bar_walk(header, &bar, styles);
    if (bar.headings != 1 && !header_bar_bar_untitled(&bar)) {
        if (!bar.doubt) {
            struct slice message;
            if (bar.headings == 0 && bar.placed) {
                struct slice what = TEXT("its filled box");
                if (bar.unplaced.count)
                    what = header_bar_trim_end(header_bar_trim_end(bar.unplaced.at[0].second, TEXT(",")),
                                               TEXT(", before the heading"));
                message = format(
                    "this route's `header` holds no heading, and {} in it is not a bar item, so on iOS "
                    "it is not the navigation bar: {} Give it one `text role=\"heading\"` "
                    "(`aria-level=1` for a large title) — its buttons become the bar's items; or, "
                    "for a bar with no title, move what is not a button below the `header`: a header "
                    "of buttons alone is the bar{} (docs/recipes/navigation-stack.md)",
                    what, NOT_THE_BAR, OR_NO_BAR);
            } else if (bar.headings == 0) {
                message = format(
                    "this route's `header` holds no heading, so on iOS it is not the navigation bar: {} "
                    "Give it one `text role=\"heading\"` (`aria-level=1` for a large title) — its "
                    "buttons become the bar's items{} (docs/recipes/navigation-stack.md)",
                    NOT_THE_BAR, OR_NO_BAR);
            } else {
                message = format(
                    "this route's `header` holds {} headings, so on iOS it is not the navigation bar: {} "
                    "Keep one `text role=\"heading\"` and make the others plain `text` (the first plain "
                    "text after the heading is the bar's subtitle), or move them below the `header`{} "
                    "(docs/recipes/navigation-stack.md)",
                    bar.headings, NOT_THE_BAR, OR_NO_BAR);
            }
            PUSH(out, ((struct lower_error){TEXT("lower-header-no-bar"), message, ast_node_span(header)}));
        }
        return;
    }
    if (bar.title) {
        struct ast_node_ref_list content = {};
        for (uint32_t i = 1; i < children.count; i++)
            PUSH(&content, &children.at[i]);
        EACH (n, after)
            PUSH(&content, *n);
        title_twice(bar.title, content, out);
    }
    EACH (a, bar.unspoken)
        PUSH(out,
             ((struct lower_error){
                 TEXT("lower-header-unplaced"),
                 format(
                     "`{}` does nothing on a button in the navigation bar, where iOS and macOS read only the "
                     "button's name. Put the words into `aria-label`, or move the button below the `header`.",
                     (*a)->name),
                 (*a)->span,
             }));
    EACH (u, bar.unplaced)
        PUSH(
            out,
            ((struct lower_error){
                TEXT("lower-header-unplaced"),
                format(
                    "{} in this route's `header` is not shown on iOS: the navigation bar there takes one "
                    "heading as its title (with the symbol images beside it in its own row), the first plain "
                    "text after it as the subtitle, one `input type=\"search\"`, one `role=\"tablist\"`, the "
                    "buttons that press or are disabled and the readouts (`role=\"status\"`), and hides the "
                    "rest of the header. Move it below the `header`, into the route's content (the "
                    "scroller's first row), make it a button that presses, or, if it is a status that "
                    "nothing presses (a \"● Live\" beside the title), give it `role=\"status\"`; or, for a "
                    "header the bar cannot hold (a chat's avatar beside the name), say "
                    "`navigationBar=\"none\"` on the route's element and draw the row yourself "
                    "(docs/recipes/chat-header.md; docs/site/pages/navigation.md)",
                    u->second),
                u->first,
            }));
}

// header_bar.rs:387-460
void header_bar_walk(const struct ast_node *parent, struct header_bar_bar *bar,
                     struct style_decl_list styles) {
    bool glyphs = header_bar_title_row(parent, styles);
    EACH (node, warnings_kids(parent)) {
        struct syntax_span span = ast_node_span(node);
        enum header_bar_part part = header_bar_part(node, styles);
        switch (part) {
        case HEADER_BAR_PART_HIDDEN:
            break;
        case HEADER_BAR_PART_HEADING:
            bar->headings++;
            bar->title = node;
            bar->passed = true;
            break;
        case HEADER_BAR_PART_SEARCH:
            if (!bar->search) {
                bar->search = true;
                bar->placed = true;
            } else {
                PUSH(&bar->unplaced,
                     ((struct syntax_span_slice_pair){span, TEXT("a second `input type=\"search\"`")}));
            }
            break;
        case HEADER_BAR_PART_TABLIST:
            if (!bar->tablist) {
                bar->tablist = true;
                bar->placed = true;
            } else {
                PUSH(&bar->unplaced,
                     ((struct syntax_span_slice_pair){span, TEXT("a second `role=\"tablist\"`")}));
            }
            break;
        case HEADER_BAR_PART_PRESSABLE:
            // A pressable box around the heading is the title, tapped.
            if (!bar->tap && header_bar_has_press(node) && header_bar_holds_heading(node, styles)) {
                bar->tap = true;
                header_bar_walk(node, bar, styles);
            } else {
                bar->placed = true;
            }
            if (node->kind == AST_NODE_ELEMENT)
                EACH (a, node->element.attrs)
                    if (slice_in(a->name, "-exact-accessibility-value", "-exact-input-labels"))
                        PUSH(&bar->unspoken, a);
            break;
        case HEADER_BAR_PART_ITEM:
        case HEADER_BAR_PART_MAYBE_LINK:
            if (header_bar_holds_heading(node, styles))
                header_bar_walk(node, bar, styles);
            else if (part == HEADER_BAR_PART_MAYBE_LINK)
                bar->doubt = true;
            else
                bar->placed = true;
            break;
        case HEADER_BAR_PART_DOUBT:
            bar->doubt = true;
            break;
        case HEADER_BAR_PART_TEXT:
            if (bar->passed && !bar->subtitle) {
                bar->subtitle = true;
            } else {
                struct slice what = bar->passed ? TEXT("this text, after the subtitle,")
                                                : TEXT("this text, before the heading,");
                PUSH(&bar->unplaced, ((struct syntax_span_slice_pair){span, what}));
            }
            break;
        case HEADER_BAR_PART_BOX:
            if (bar->passed && !bar->subtitle && header_bar_glyph_line(node, styles)) {
                bar->subtitle = true;
            } else if (header_bar_holds_placed(node, bar->passed && !bar->subtitle, styles)) {
                header_bar_walk(node, bar, styles);
            } else if (warnings_kids(node).count == 0 || header_bar_spacer(node, styles, bar->passed)) {
                // Nothing to show: a box with no content, or a spacer.
            } else if (!bar->passed && !bar->avatar
                       && header_bar_has_style(node, styles, header_bar_colour_fill)) {
                bar->avatar = true;
            } else {
                PUSH(&bar->unplaced, ((struct syntax_span_slice_pair){span, TEXT("this box")}));
            }
            break;
        case HEADER_BAR_PART_OTHER: {
            // Drawn in the title, before or after its text.
            if (glyphs && header_bar_symbol(node)
                && !header_bar_has_style(node, styles, header_bar_colour_fill))
                break;
            struct slice what;
            if (node->kind != AST_NODE_ELEMENT)
                what = TEXT("this node");
            else if (slice_is(node->element.tag, "button"))
                what = TEXT("a `button` that presses nothing");
            else
                what = format("this `{}`", node->element.tag);
            PUSH(&bar->unplaced, ((struct syntax_span_slice_pair){span, what}));
            break;
        }
        }
    }
}

// header_bar.rs:462-464
bool header_bar_has_press(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && warnings_has(node->element.attrs, TEXT("press"));
}
