// contract/lower/src/theme/scan.rs
#include "../lower.h"

// The style rows of `name` in `file`: those of its last `style` declaration of that name.
static struct ast_attr_list_option scan_style_attrs(void *context, struct slice name) {
    const struct ast_file *file = context;
    struct ast_attr_list_option found = {};
    EACH_BACK (style, file->styles) {
        if (slice_equal(style->name, name)) {
            found = (struct ast_attr_list_option){true, style->attrs};
            break;
        }
    }
    return found;
}

// scan.rs:31-44
bool scan_colour_codec(enum generated_style_id row) {
    switch (generated_style_id_codec(row)) {
    case STYLE_CODEC_COLOR_VALUE:
    case STYLE_CODEC_KEYWORD_COLOR:
    case STYLE_CODEC_SYMBOL_PALETTE:
    case STYLE_CODEC_PAINT:
    case STYLE_CODEC_BACKGROUND_IMAGE:
    case STYLE_CODEC_MASK_IMAGE:
    case STYLE_CODEC_BOX_SHADOW:
    case STYLE_CODEC_TEXT_SHADOW:
    case STYLE_CODEC_FILTER:
        return true;
    default:
        return false;
    }
}

// scan.rs:48-62
bool scan_colour_attr(struct slice name) {
    if (part_colors_key(name).some)
        return true;
    // A state part's row (LLP 1121 D8): `:active` targets resolve directly so
    // `:active scale` maps to `PressScale`; other states read the row itself.
    struct attr_target_option target = tags_attr(name);
    if (!target.some) {
        struct slice_slice_pair_option state = state_of(name);
        if (state.some)
            target = tags_attr(state.value.second);
    }
    if (!target.some)
        return false;
    switch (target.value.kind) {
    case ATTR_TARGET_STYLES:
        EACH (row, target.value.styles)
            if (scan_colour_codec(*row))
                return true;
        return false;
    case ATTR_TARGET_SHORTHAND:
        return true;
    default:
        return false;
    }
}

// Whether a byte is part of a word: an ASCII letter or digit, or one of `-`, `_` and `.`.
static bool scan_word_byte(char c) {
    return is_ascii_alphanumeric((uint8_t)c) || c == '-' || c == '_' || c == '.';
}

// scan.rs:65-68
struct slice_list scan_words(struct slice text) {
    struct slice_list words = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        if (!scan_word_byte(text.at[i])) {
            if (i > start)
                PUSH(&words, slice_range(text, start, i));
            start = i + 1;
        }
    }
    if (text.length > start)
        PUSH(&words, slice_range(text, start, text.length));
    return words;
}

// The attributes `grouped::style` sees for an element: its class's rows, then its own but for
// `class`. False when the class is refused.
static bool scan_grouped_expanded(const struct ast_file *file, struct ast_attr_list attrs,
                                  struct ast_attr_list *expanded) {
    struct slice_ast_attr_list_pair_option rows = {};
    struct lower_error error = {};
    if (!class_rows(attrs, scan_style_attrs, (void *)file, (struct generated_style_id_expr_pair_list){},
                    &rows, &error))
        return false;
    *expanded = (struct ast_attr_list){};
    if (rows.some) {
        EACH (row, rows.value.second) {
            PUSH(expanded, *row);
        }
    }
    EACH (a, attrs) {
        if (!slice_is(a->name, "class"))
            PUSH(expanded, *a);
    }
    return true;
}

// scan.rs:147-164
bool scan_grouped_list(const struct ast_file *file, struct slice tag, struct ast_attr_list attrs) {
    struct ast_attr_list expanded = {};
    if (!scan_grouped_expanded(file, attrs, &expanded))
        return false;
    struct slice_option style = {};
    struct lower_error error = {};
    return grouped_style(tag, expanded, &style, &error) && style.some;
}

// Each element of `nodes` by its address, numbered in the order lowering lowers them (depth
// first, in order): a style's row is keyed by the element applying it, and refused once for its
// first, as the build refuses it.
// scan.rs:169-176
void scan_order(struct ast_node_list nodes, struct size_size_map *out) {
    EACH (node, ast_node_walk(nodes)) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT) {
            size_t next = out->count + 1;
            size_size_map_put(out, (size_t)n, next);
        }
    }
}

// scan.rs:179-190
struct slice_list scan_class_names(struct ast_attr_list attrs) {
    struct slice_list names = {};
    EACH (a, attrs) {
        if (!slice_is(a->name, "class"))
            continue;
        EACH (pair, class_style_names(&a->value))
            PUSH(&names, pair->first);
        break;
    }
    return names;
}

// scan.rs:193-210
bool scan_grouped_refused(const struct ast_file *file, struct slice tag, struct ast_attr_list attrs) {
    struct ast_attr_list expanded = {};
    if (!scan_grouped_expanded(file, attrs, &expanded))
        return false;
    struct slice_option style = {};
    struct lower_error error = {};
    return !grouped_style(tag, expanded, &style, &error);
}

// The address of `node` and of every node inside it, into `out`.
// scan.rs:213-215
void scan_addresses(const struct ast_node *node, struct size_set *out) {
    struct ast_node_list one = {.at = (struct ast_node *)node, .count = 1, .room = 1};
    EACH (n, ast_node_walk(one))
        size_set_add(out, (size_t)*n);
}

// Whether `attrs`' class gives the element a `font-family`.
// scan.rs:218-226
bool scan_has_class_family(const struct ast_file *file, struct ast_attr_list attrs) {
    struct slice_ast_attr_list_pair_option rows = {};
    struct lower_error error = {};
    if (!class_rows(attrs, scan_style_attrs, (void *)file, (struct generated_style_id_expr_pair_list){},
                    &rows, &error))
        return false;
    if (!rows.some)
        return false;
    EACH (a, rows.value.second)
        if (slice_is(a->name, "font-family"))
            return true;
    return false;
}

// Refuses an animation or a transition: motion is checked against the keyframes, and composed
// before this (`compose_animation`), so any is taken as refused.
// (A `true` return accepts the attribute.)
static bool scan_animation_refused(void *context, const struct ast_attr *a, struct lower_error *error) {
    (void)context;
    if (!slice_contains(a->name, TEXT("animation")) && !slice_contains(a->name, TEXT("transition")))
        return true;
    *error = (struct lower_error){.id = TEXT(""), .message = {}, .span = a->span};
    return false;
}

// scan.rs:232-283
bool scan_prepared(const struct ast_file *file, struct slice tag, bool in_svg, struct slice_option parent,
                   struct ast_attr_list attrs, struct ast_attr_list coerced, struct syntax_span span) {
    struct slice_ast_attr_list_pair_option rows = {};
    struct lower_error error = {};
    if (!class_rows(attrs, scan_style_attrs, (void *)file, (struct generated_style_id_expr_pair_list){},
                    &rows, &error))
        return false;
    struct ast_attr_list expanded = coerced;
    if (rows.some) {
        struct ast_attr_list joined = {};
        EACH (row, rows.value.second)
            PUSH(&joined, *row);
        EACH (a, attrs) {
            if (!slice_is(a->name, "class"))
                PUSH(&joined, *a);
        }
        struct ast_attr_list_option lengths = lengths_coerce_lengths(tag, in_svg, joined);
        struct ast_attr_list rejoined = lengths.some ? lengths.value : joined;
        struct ast_attr_list_option boxed = {};
        if (!box_transform_lower(tag, in_svg, rejoined, false, &boxed, &error))
            return false;
        expanded = boxed.some ? boxed.value : rejoined;
    }
    return svg_check_svg_with(tag, in_svg, parent, expanded, span, scan_animation_refused, nullptr, &error);
}

// The design's tokens a literal's words may name: their names, and the roles among them.
struct literal_tokens {
    struct slice_set declared;
    struct u8_list roles;
};

// Whether a word is a token of the design, by its name or as a role.
static bool scan_literal_token(void *context, struct slice word) {
    const struct literal_tokens *tokens = context;
    if (slice_set_has(tokens->declared, word))
        return true;
    struct u8_option role = theme_role_id(word);
    if (!role.some)
        return false;
    EACH (id, tokens->roles)
        if (*id == role.value)
            return true;
    return false;
}

// Ordinary builds and the design server must keep the same first strict
// use of a colour expression, even when an earlier use was optional.
// scan.rs:287-329
void scan_literal_binder(const struct design *design, struct slice_set *names,
                         struct scan_synthetic_list *synthetic, struct slice arg3, struct syntax_span arg4,
                         bool arg5) {
    EACH (word, scan_words(arg3))
        slice_set_add(names, *word);
    if (!slice_contains(arg3, TEXT("(")))
        return;
    struct literal_tokens tokens = {};
    EACH (t, design->tokens) {
        slice_set_add(&tokens.declared, t->name.value);
        struct u8_option role = theme_role_id(t->name.value);
        if (role.some)
            PUSH(&tokens.roles, role.value);
    }
    // The first use of an expression is its entry; a later strict use takes the entry over.
    EACH (expr, scan_expressions(arg3, scan_literal_token, &tokens)) {
        struct scan_synthetic *entry = nullptr;
        EACH (known, *synthetic) {
            if (slice_equal(known->expr, *expr)) {
                entry = known;
                break;
            }
        }
        if (entry) {
            if (arg5 && !entry->strict) {
                entry->strict = true;
                entry->span = arg4;
            }
        } else {
            PUSH(synthetic, {*expr, arg4, arg5});
        }
    }
}

// The field carries every declaration in its scope. A name computed at run time
// can select any of them, but an unbound decoration keeps no theme tokens.
// scan.rs:333-358
struct style_decl_ref_list scan_declarations(const struct ast_file *file, const struct ast_component *root) {
    struct slice_set names = {};
    bool all = false;
    if (file->decorations.count) {
        EACH (node, ast_node_walk(root->view)) {
            const struct ast_node *n = *node;
            if (n->kind != AST_NODE_ELEMENT)
                continue;
            EACH (attr, n->element.attrs) {
                if (!slice_is(attr->name, "decorations"))
                    continue;
                struct slice_slice_pair_list *scope =
                    u32_slice_slice_pair_list_map_get(file->decoration_scopes, attr->span.source_id);
                if (scope) {
                    EACH (pair, *scope)
                        slice_set_add(&names, pair->second);
                } else {
                    all = file->decoration_scopes.count == 0;
                }
            }
        }
    }
    struct style_decl_ref_list decls = {};
    EACH (style, file->styles)
        PUSH(&decls, style);
    EACH (decoration, file->decorations) {
        if (all || slice_set_has(names, decoration->name))
            PUSH(&decls, decoration);
    }
    return decls;
}

// The state of one `scan_read_bind_lite` walk: the texts it has bound, apart for strict and
// lenient uses, as the closures of the Rust share them.
struct bind_lite {
    const struct design *design;
    struct scan_said *said;
    struct slice_set seen[2];
};

// Binds a text once per strictness, as it is first visited.
static void bind_lite_visit(void *context, struct slice text, struct syntax_span span, bool strict) {
    struct bind_lite *b = context;
    if (slice_set_add(&b->seen[strict], text))
        scan_literal_binder(b->design, &b->said->words, &b->said->synthetic, text, span, strict);
}

static void bind_lite_expr(void *context, const struct expr *e) {
    scan_visit_strings(e, bind_lite_visit, context);
}

// The literals of one element's, style's or keyframe's attributes.
static void bind_lite_attrs(struct bind_lite *b, struct ast_attr_list attrs) {
    EACH (a, attrs) {
        bool colour = scan_colour_attr(a->name);
        b->said->computed |= colour && !scan_literal(&a->value);
        b->said->computed |= slice_is(a->name, "atomFaces");
        b->said->computed_measure |=
            scan_measure_attr(a->name) && !scan_literal(&a->value) && !scan_number(&a->value);
        if (colour)
            scan_visit_values(&a->value, bind_lite_visit, b);
        scan_visit_strings(&a->value, bind_lite_visit, b);
    }
}

// Ordinary builds can bind borrowed literals as they visit them.
// scan.rs:362-433
struct scan_said scan_read_bind_lite(const struct ast_file *file, const struct ast_component *root,
                                     const struct design *design) {
    struct scan_said said = {};
    struct bind_lite b = {.design = design, .said = &said};
    EACH (decl, scan_declarations(file, root))
        bind_lite_attrs(&b, (*decl)->attrs);
    EACH (node, ast_node_walk(root->view)) {
        const struct ast_node *n = *node;
        switch (n->kind) {
        case AST_NODE_ELEMENT:
            bind_lite_attrs(&b, n->element.attrs);
            break;
        case AST_NODE_WITH_STYLE:
            bind_lite_attrs(&b, n->with_style.attrs);
            break;
        case AST_NODE_SECTION:
            bind_lite_attrs(&b, n->section.attrs);
            break;
        default:
            break;
        }
    }
    EACH (k, file->keyframes)
        EACH (f, k->frames)
            EACH (a, f->attrs) {
                if (!scan_colour_attr(a->name))
                    continue;
                struct slice_option text = keyframes_constant(&a->value, file->fns);
                if (!text.some)
                    continue;
                EACH (w, scan_words(text.value))
                    slice_set_add(&said.folded, *w);
                scan_literal_binder(design, &said.words, &said.synthetic, text.value, a->span, true);
            }
    EACH (f, file->fns)
        scan_visit_strings(&f->body, bind_lite_visit, &b);
    EACH (d, root->derives)
        scan_visit_strings(&d->expr, bind_lite_visit, &b);
    EACH (d, root->states)
        scan_visit_strings(&d->expr, bind_lite_visit, &b);
    EACH (a, root->actions)
        scan_stmts(a->body, bind_lite_expr, &b);
    return said;
}
