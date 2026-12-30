// contract/lower/src/symbols/tint.rs
#include "../lower.h"

static const struct ast_attr *tint_named(struct ast_attr_list rows);
static struct bool_option tint_lowered_native(
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
    struct syntax_span span);

// tint.rs:21-49
void tint_tints(struct ast_node_list nodes, const struct ast_file *file,
                struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
                struct lower_error_list *out) {
    struct u32_u32_u32_triple_set seen = {}, faces = {};
    struct lower_error_list found = {};
    struct syntax_span_bool_option_map made = {};
    struct tint_pass pass = {file->styles, lowered, &made, &seen, &faces, &found};
    tint_walk(nodes, false, &pass);
    if (!found.count)
        return;
    struct params_shown params = params_shown_local(params_tokens(file));
    // A row a native face also takes (a class, a component's image) keeps its tint there: the
    // repair is a `color` for the use that is no face, not that row's rewrite.
    EACH (warning, found) {
        if (u32_u32_u32_triple_set_has(faces, tint_place(warning->span))) {
            struct slice head = warning->message;
            slice_split_once(warning->message, TEXT("; "), &head, nullptr);
            warning->message =
                format("{} (this row also colours a native button's face, which takes `-exact-tint-color` "
                       "and refuses `color`: give this image its own `color`, or its own class)",
                       head);
        }
        warning->message = params_shown_text(&params, warning->message);
        PUSH(out, *warning);
    }
}

// tint.rs:51-53
struct u32_u32_u32_triple tint_place(struct syntax_span span) {
    return (struct u32_u32_u32_triple){span.source_id, span.line, span.col};
}

// tint.rs:66-102
void tint_walk(struct ast_node_list nodes, bool face, struct tint_pass *pass) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct ast_attr_list attrs = node->element.attrs;
            if (face && slice_is(tag, "image")) {
                const struct ast_attr *t = tint(attrs, pass->styles);
                if (t)
                    u32_u32_u32_triple_set_add(pass->faces, tint_place(t->span));
            }
            if (!face && slice_is(tag, "image") && node->element.positional.count) {
                // (Kept once warned: a component's image may be a raster in one use, a symbol in the next.)
                const struct expr *source = &node->element.positional.at[0];
                struct u32_u32_u32_triple key = tint_place(ast_node_span(node));
                if (!u32_u32_u32_triple_set_has(*pass->seen, key)) {
                    struct lower_error_option warning = tint_symbol_tint(source, attrs, pass->styles);
                    if (warning.some) {
                        u32_u32_u32_triple_set_add(pass->seen, key);
                        PUSH(pass->out, warning.value);
                    }
                }
            }
            bool inner = slice_is(tag, "button") && tint_native(node, attrs, pass->lowered, pass->made);
            tint_walk(node->element.children, inner, pass);
        } else if (node->kind == AST_NODE_USE) {
            tint_walk(node->use.children, false, pass);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                tint_walk(*list, face, pass);
        }
    }
}

// tint.rs:108-141
bool tint_native(const struct ast_node *node, struct ast_attr_list attrs,
                 struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
                 struct syntax_span_bool_option_map *memo) {
    bool fresh = false;
    struct bool_option *made = syntax_span_bool_option_map_entry(memo, ast_node_span(node), &fresh);
    if (fresh)
        *made = tint_lowered_native(lowered, ast_node_span(node));
    if (made->some)
        return made->value;
    for (uint32_t i = attrs.count; i > 0; i--) {
        const struct ast_attr *a = &attrs.at[i - 1];
        if (slice_is(a->name, "appearance"))
            return !(a->value.kind == EXPR_STR && slice_is(a->value.str.text, "none"));
    }
    return true;
}

// tint.rs:145-160
const struct ast_attr *tint(struct ast_attr_list attrs, struct style_decl_list styles) {
    const struct ast_attr *own = tint_named(attrs);
    if (own)
        return own;
    for (uint32_t i = attrs.count; i > 0; i--) {
        const struct ast_attr *class = &attrs.at[i - 1];
        if (!slice_is(class->name, "class") || class->value.kind != EXPR_IDENT)
            continue;
        EACH (style, styles) {
            if (!slice_equal(style->name, class->value.ident.name))
                continue;
            const struct ast_attr *named = tint_named(style->attrs);
            if (named)
                return named;
            break;
        }
    }
    return nullptr;
}

// The last row that is written and names the tint.
static const struct ast_attr *tint_named(struct ast_attr_list rows) {
    for (uint32_t i = rows.count; i > 0; i--)
        if (rows.at[i - 1].written && tint_tinted(rows.at[i - 1].name))
            return &rows.at[i - 1];
    return nullptr;
}

// tint.rs:163-165
bool tint_tinted(struct slice name) {
    return slice_is(name, "-exact-tint-color")
           || (slice_starts(name, TEXT(":")) && slice_ends(name, TEXT(" -exact-tint-color")));
}

// tint.rs:169-175
bool tint_coloured(struct ast_attr_list attrs, struct style_decl_list styles, struct slice state) {
    struct slice name = format("{}color", state);
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    EACH (class, attrs) {
        if (!slice_is(class->name, "class") || class->value.kind != EXPR_IDENT)
            continue;
        EACH (style, styles) {
            if (!slice_equal(style->name, class->value.ident.name))
                continue;
            EACH (a, style->attrs)
                if (slice_equal(a->name, name))
                    return true;
        }
    }
    return false;
}

// tint.rs:179-199
// The warning for an `image` whose source is `source` and whose attributes are `attrs`, if it is
// a symbol drawn with an authored `-exact-tint-color`.
struct lower_error_option tint_symbol_tint(const struct expr *source, struct ast_attr_list attrs,
                                                  struct style_decl_list styles) {
    const struct ast_attr *t = tint(attrs, styles);
    if (!t || !tint_symbol(source))
        return (struct lower_error_option){};
    // (A state's row, `:disabled -exact-tint-color`, is that state's `color`.)
    struct slice state = t->name;
    if (!slice_strip_suffix(t->name, TEXT("-exact-tint-color"), &state))
        state = (struct slice){};
    struct slice repair = tint_coloured(attrs, styles, state)
                              ? TEXT("drop it: its `color` is what draws it")
                              : format("write `{}color={}` instead", state, tint_shown(t));
    struct slice message =
        format("`-exact-tint-color` on a `symbol:` image does nothing: a symbol is drawn in its "
               "`color` on every host, and `-exact-tint-color` colours a raster image or a native "
               "control's face; {}",
               repair);
    return (struct lower_error_option){true, {TEXT("lower-symbol-tint"), message, t->span}};
}

// tint.rs:203-212
bool tint_symbol(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_starts(e->str.text, TEXT("symbol:"));
    case EXPR_TEMPLATE:
        return e->template.parts.count && e->template.parts.at[0].kind == TEMPLATE_PART_TEXT
               && slice_starts(e->template.parts.at[0].text, TEXT("symbol:"));
    case EXPR_TERNARY:
        return tint_symbol(e->ternary.yes) && tint_symbol(e->ternary.no);
    default:
        return false;
    }
}

// tint.rs:216-224
struct slice tint_shown(const struct ast_attr *tint) {
    // (Written on that row: a component's prop is the first use's string by now, whose place is the call's.)
    if (tint->value.kind == EXPR_STR && tint->value.str.span.source_id == tint->span.source_id
        && tint->value.str.span.line == tint->span.line)
        return format("\"{}\"", tint->value.str.text);
    return TEXT("…");
}

// The lowered button styles of the place `span`: `Some(true)` when one of them is native, `Some(false)`
// when all of them are drawn and none is native, and `None` otherwise.
static struct bool_option tint_lowered_native(
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
    struct syntax_span span) {
    bool any = false, all_drawn = true;
    EACH (entry, lowered) {
        if (!syntax_span_equal(entry->key.first, span) || !slice_is(entry->key.third, "button"))
            continue;
        any = true;
        if (!entry->value.some || !entry->value.value.native.some)
            all_drawn = false;
        else if (entry->value.value.native.value)
            return (struct bool_option){true, true};
    }
    return any && all_drawn ? (struct bool_option){true, false} : (struct bool_option){};
}
