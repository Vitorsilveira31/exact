// contract/lower/src/warnings.rs
#include "lower.h"

static void warnings_first_headers(struct ast_node_list children, struct ast_node_ref_list *out);
static bool warnings_literal_colour(struct slice value);
static void warnings_literal_colours(struct slice text, struct slice_list *out);
static struct slice_slice_pair_option leaves_entry_named(struct leaves *self, struct slice word);

// warnings.rs:384-407
// The `header`s that may be a route's first child: its first node, or the first node of a branch
// of the `if`s and `match`es it opens with, each of which may yield nothing and leave the next to
// be first.
static void warnings_first_headers(struct ast_node_list children, struct ast_node_ref_list *out) {
    EACH (node, children) {
        if (warnings_metadata(node))
            continue;
        if (node->kind == AST_NODE_WHEN) {
            warnings_first_headers(node->when.then, out);
            warnings_first_headers(node->when.otherwise, out);
        } else if (node->kind == AST_NODE_MATCH) {
            warnings_first_headers(node->match.some.second, out);
            warnings_first_headers(node->match.none, out);
        } else if (node->kind == AST_NODE_ELEMENT) {
            if (slice_is(node->element.tag, "header"))
                PUSH(out, node);
            return;
        } else {
            return;
        }
    }
}

// warnings.rs:422-471
void warnings_drawn_back(struct ast_attr_list route, struct ast_node_list children, struct slice name,
                         struct lower_error_list *out) {
    if (warnings_has(route, TEXT("navigationBar"))) {
        struct slice_option bar = warnings_literal(route, TEXT("navigationBar"));
        if (!bar.some || slice_is(bar.value, "none"))
            return;
    }
    if (warnings_has(route, TEXT("navigationPresentation"))) {
        struct slice_option presentation = warnings_literal(route, TEXT("navigationPresentation"));
        if (!(presentation.some && presentation.value.length == 0))
            return;
    }
    struct ast_node_ref_list headers = {};
    warnings_first_headers(children, &headers);
    struct ast_node_ref_list stack = {};
    for (uint32_t i = children.count; i-- > 0;)
        PUSH(&stack, &children.at[i]);
    for (const struct ast_node **popped = POP(&stack); popped; popped = POP(&stack)) {
        const struct ast_node *node = *popped;
        bool header = false;
        EACH (h, headers)
            if (*h == node)
                header = true;
        if (header)
            continue;
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice_option display = warnings_literal(node->element.attrs, TEXT("display"));
            // Not drawn in the page: hidden, or shown over it when it opens. A `display` the
            // compiler cannot read is the benefit.
            if ((display.some && slice_is(display.value, "none"))
                || warnings_computed(node->element.attrs, TEXT("display"))
                || warnings_has(node->element.attrs, TEXT("popover"))
                || slice_is(node->element.tag, "dialog"))
                continue;
            struct slice_option id = warnings_literal(node->element.attrs, TEXT("id"));
            if (id.some && slice_equal(id.value, name)) {
                struct lower_error error = {
                    TEXT("lower-back-twice"),
                    format("this is the route's Back control (`id=\"{}\"`, which the root's `navigationBack` "
                           "names), "
                           "drawn in the page: on iOS a pushed route's navigation bar has the system Back "
                           "button, "
                           "which presses this one, so the screen shows two. Delete it, and the platform's "
                           "Back still "
                           "goes back (the bar's button, the edge swipe, the browser's Back), through the "
                           "root's "
                           "`navigate` or the router's own back; or move it into the route's `header` beside "
                           "one "
                           "`text role=\"heading\"`, where it is the bar's Back button; or, for a full-bleed "
                           "screen that "
                           "draws its own chrome, say `navigationBar=\"none\"` on the route "
                           "(docs/recipes/navigation-stack.md)",
                           name),
                    ast_node_span(node),
                };
                PUSH(out, error);
                continue;
            }
            for (uint32_t i = node->element.children.count; i-- > 0;)
                PUSH(&stack, &node->element.children.at[i]);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            for (uint32_t i = lists.count; i-- > 0;) {
                struct ast_node_list list = lists.at[i];
                for (uint32_t j = list.count; j-- > 0;)
                    PUSH(&stack, &list.at[j]);
            }
        }
    }
}

// warnings.rs:486-505
struct warnings_paints_option warnings_paints_of(struct slice name) {
    struct attr_target_option target = style_names_lookup(name);
    if (!target.some)
        return (struct warnings_paints_option){};
    struct generated_style_id_list rows = {};
    switch (target.value.kind) {
    case ATTR_TARGET_STYLES:
        rows = target.value.styles;
        break;
    case ATTR_TARGET_SHORTHAND:
        rows = shorthands_rows(name);
        break;
    default:
        return (struct warnings_paints_option){};
    }
    EACH (row, rows) {
        switch (*row) {
        case GENERATED_STYLE_ID_TEXT_COLOR:
        case GENERATED_STYLE_ID_CARET_COLOR:
        case GENERATED_STYLE_ID_TEXT_STROKE_COLOR:
            return (struct warnings_paints_option){true, WARNINGS_PAINTS_TEXT};
        case GENERATED_STYLE_ID_BACKGROUND_COLOR:
            return (struct warnings_paints_option){true, WARNINGS_PAINTS_SURFACE};
        case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
        case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
        case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
        case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
        case GENERATED_STYLE_ID_COLUMN_RULE_COLOR:
            return (struct warnings_paints_option){true, WARNINGS_PAINTS_LINE};
        case GENERATED_STYLE_ID_ACCENT_COLOR:
        case GENERATED_STYLE_ID_TINT_COLOR:
            return (struct warnings_paints_option){true, WARNINGS_PAINTS_ACCENT};
        default:
            break;
        }
    }
    return (struct warnings_paints_option){};
}

// warnings.rs:507-514
struct slice warnings_paints_repair(enum warnings_paints self) {
    switch (self) {
    case WARNINGS_PAINTS_TEXT:
        return TEXT(
            "name a role (`-exact-label`, `-exact-secondary-label`, `AccentColor`) or leave it unsaid");
    case WARNINGS_PAINTS_SURFACE:
        return TEXT("name a role (`-exact-secondary-grouped-background`, `-exact-fill`, `AccentColor`) or "
                    "leave it unsaid");
    case WARNINGS_PAINTS_LINE:
        return TEXT("name a role (`-exact-separator`) or leave it unsaid");
    case WARNINGS_PAINTS_ACCENT:
        return TEXT("name a role (`-exact-system-teal`) or write one `light-dark(light, dark)` pair");
    }
    UNREACHABLE("warnings_paints_repair: no such paint");
}

// warnings.rs:522-541
// Whether one value of a colour property is a literal colour, the same in both schemes: a hex,
// `rgb()`, `hsl()`, a colour in its own space or a named colour. `transparent` (any colour of no
// alpha), `currentColor`, the roles (`-exact-label`, `CanvasText`, `AccentColor`), a
// `light-dark()` pair and `-exact-platform-color()` are not.
static bool warnings_literal_colour(struct slice value) {
    if (contrast_same_light_dark(value))
        return true;
    struct slice lower = slice_ascii_lower(value);
    uint32_t open = slice_find(lower, TEXT("("), 0);
    if (open != NONE) {
        bool colour = slice_in(slice_to(lower, open), "rgb", "rgba", "hsl", "hsla", "hwb", "lab", "lch",
                               "oklab", "oklch", "color");
        if (!colour)
            return false;
    }
    struct color_parsed_option parsed = color_parse(lower);
    if (!parsed.some)
        return false;
    if (parsed.value.kind == COLOR_PARSED_LEGACY)
        return parsed.value.legacy.srgb.a > 0.0;
    if (parsed.value.kind == COLOR_PARSED_WIDE)
        return parsed.value.wide.alpha > 0.0;
    return false;
}

// Adds a literal colour to `out` once.
static void warnings_take_colour(struct slice text, struct slice_list *out) {
    if (warnings_literal_colour(text) && !slice_list_has(*out, text))
        PUSH(out, text);
}

// warnings.rs:546-570
// The literal colours in one string a colour property takes: each value at the top level, where
// white space and commas outside parentheses split them (`1px solid #ddd`), so `light-dark(#fff,
// #000)` is one.
static void warnings_literal_colours(struct slice text, struct slice_list *out) {
    uint32_t depth = 0, start = 0;
    bool started = false;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (c == '(') {
            depth++;
        } else if (c == ')') {
            depth = depth > 0 ? depth - 1 : 0;
        } else if ((is_whitespace(c) || c == ',') && depth == 0) {
            if (started) {
                warnings_take_colour(slice_range(text, start, at), out);
                started = false;
            }
            continue;
        }
        if (!started) {
            started = true;
            start = at;
        }
    }
    if (started)
        warnings_take_colour(slice_from(text, start), out);
}

// warnings.rs:588-597
// The entry a theme name is, as declared, and the colour text it stands for: a name exactly, a
// role's spelling without case (LLP 1095 D4).
static struct slice_slice_pair_option leaves_entry_named(struct leaves *self, struct slice word) {
    EACH (entry, self->theme) {
        if (slice_equal(entry->first, word)
            || (roles_role(entry->first).some && slice_equal_ignore_case(entry->first, word)))
            return (struct slice_slice_pair_option){true, *entry};
    }
    return (struct slice_slice_pair_option){};
}

// Notes that `word` names a theme entry, whose colours are its declaration's to report.
static void leaves_note_named(struct leaves *self, struct slice word) {
    struct slice_slice_pair_option entry = leaves_entry_named(self, word);
    if (entry.some && !slice_list_has(self->named, entry.value.first))
        PUSH(&self->named, entry.value.first);
}

// The words of a string, split at white space and commas as the colours are.
static void leaves_note_words(struct leaves *self, struct slice text) {
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (is_whitespace(c) || c == ',') {
            leaves_note_named(self, slice_range(text, start, at));
            start = i;
        }
    }
    leaves_note_named(self, slice_from(text, start));
}

// warnings.rs:603-657
void leaves_colours(struct leaves *self, const struct expr *e, struct slice_list locals, uint32_t depth,
                    struct slice_list *out) {
    switch (e->kind) {
    case EXPR_STR:
        warnings_literal_colours(e->str.text, out);
        // A token's colours are its declaration's (LLP 1121 D3).
        leaves_note_words(self, e->str.text);
        break;
    case EXPR_TEMPLATE:
        EACH (part, e->template.parts)
            if (part->kind == TEMPLATE_PART_TEXT)
                warnings_literal_colours(part->text, out);
        break;
    case EXPR_TERNARY:
        leaves_colours(self, e->ternary.yes, locals, depth, out);
        leaves_colours(self, e->ternary.no, locals, depth, out);
        break;
    case EXPR_MATCH: {
        struct slice_list inner = COPY(locals);
        PUSH(&inner, e->match.var);
        leaves_colours(self, e->match.some, inner, depth, out);
        leaves_colours(self, e->match.none, locals, depth, out);
        break;
    }
    case EXPR_LET: {
        struct slice_list inner = COPY(locals);
        PUSH(&inner, e->let.name);
        leaves_colours(self, e->let.body, inner, depth, out);
        break;
    }
    case EXPR_TYPED:
        leaves_colours(self, e->typed.value, locals, depth, out);
        break;
    case EXPR_SOME:
        leaves_colours(self, e->some.value, locals, depth, out);
        break;
    case EXPR_CALL:
        if (depth > 0) {
            EACH (f, self->fns) {
                if (slice_equal(f->name, e->call.name)) {
                    struct slice_list params = {};
                    EACH (p, f->params)
                        PUSH(&params, p->name);
                    leaves_colours(self, &f->body, params, depth - 1, out);
                    break;
                }
            }
        }
        break;
    case EXPR_IDENT:
        if (depth > 0 && !slice_list_has(locals, e->ident.name)) {
            EACH (d, self->derives) {
                if (slice_equal(d->name, e->ident.name)) {
                    leaves_colours(self, &d->expr, (struct slice_list){}, depth - 1, out);
                    break;
                }
            }
        }
        break;
    default:
        break;
    }
}

// warnings.rs:672-692
void warnings_colour_sites(struct ast_attr_list attrs, struct leaves *leaves, struct slice_list locals,
                           struct warnings_site_list *out) {
    for (uint32_t i = 0; i < attrs.count; i++) {
        const struct ast_attr *a = &attrs.at[i];
        // Only the last row of a name counts.
        bool repeated = false;
        for (uint32_t j = i + 1; j < attrs.count; j++)
            if (slice_equal(attrs.at[j].name, a->name))
                repeated = true;
        if (repeated)
            continue;
        struct warnings_paints_option paints = warnings_paints_of(a->name);
        if (!paints.some)
            continue;
        struct slice_list colours = {};
        leaves_colours(leaves, &a->value, locals, 4, &colours);
        if (colours.count) {
            struct warnings_site site = {a->span, a->name, paints.value, colours, false};
            PUSH(out, site);
        }
    }
}

// Whether every colour of a list is white.
static bool warnings_all_white(struct slice_list colours) {
    EACH (c, colours)
        if (!warnings_white(*c))
            return false;
    return true;
}

// warnings.rs:698-704
void warnings_on_accent_fill(struct warnings_site_list *sites, size_t first) {
    uint32_t kept = (uint32_t)first;
    for (uint32_t i = (uint32_t)first; i < sites->count; i++) {
        struct warnings_site *s = &sites->at[i];
        if (!slice_equal(s->name, TEXT("color")) || !warnings_all_white(s->colours))
            sites->at[kept++] = *s;
    }
    sites->count = kept;
}

// warnings.rs:707-716
bool warnings_white(struct slice c) {
    struct slice_slice_pair_option split = contrast_split_light_dark(c);
    if (split.some)
        return warnings_white(split.value.first) && warnings_white(split.value.second);
    struct slice text = slice_replace(slice_ascii_lower(slice_trim(c)), TEXT(" "), TEXT(""));
    return slice_in(text, "white", "#fff", "#ffff", "#ffffff", "#ffffffff", "rgb(255,255,255)");
}
