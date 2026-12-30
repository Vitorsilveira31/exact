// contract/lower/src/anatomy/library.rs
#include "../lower.h"

static const struct slice LIBRARY_KEYWORDS_1[] = {
    TEXT("transparent"), TEXT("currentcolor"), TEXT("auto"),  TEXT("none"),
    TEXT("inherit"),     TEXT("initial"),      TEXT("unset"),
};
const struct slice_list LIBRARY_KEYWORDS = {(void *)LIBRARY_KEYWORDS_1, 7, 0};
static const struct slice LIBRARY_FUNCTIONS_1[] = {
    TEXT("color-mix"), TEXT("light-dark"), TEXT("calc"), TEXT("min"), TEXT("max"), TEXT("clamp"),
};
const struct slice_list LIBRARY_FUNCTIONS = {(void *)LIBRARY_FUNCTIONS_1, 6, 0};
static const struct slice MIX_WORDS_1[] = {
    TEXT("in"),           TEXT("srgb"),    TEXT("srgb-linear"), TEXT("display-p3"), TEXT("a98-rgb"),
    TEXT("prophoto-rgb"), TEXT("rec2020"), TEXT("lab"),         TEXT("oklab"),      TEXT("lch"),
    TEXT("oklch"),        TEXT("hsl"),     TEXT("hwb"),         TEXT("xyz"),        TEXT("xyz-d50"),
    TEXT("xyz-d65"),      TEXT("hue"),     TEXT("shorter"),     TEXT("longer"),     TEXT("increasing"),
    TEXT("decreasing"),
};
static const struct slice_list MIX_WORDS = {(void *)MIX_WORDS_1, 21, 0};
static const uint32_t UNKNOWN = 0x0;
static const struct slice LIBRARY_ROLES_1[] = {
    TEXT("switch"),  TEXT("checkbox"),   TEXT("slider"),   TEXT("progressbar"),
    TEXT("textbox"), TEXT("spinbutton"), TEXT("combobox"), TEXT("radio"),
};
const struct slice_list LIBRARY_ROLES = {(void *)LIBRARY_ROLES_1, 8, 0};
static const struct slice LIBRARY_STATES_1[] = {
    TEXT("selected"), TEXT("current"), TEXT("pressed"),  TEXT("checked"),
    TEXT("on"),       TEXT("active"),  TEXT("expanded"),
};
const struct slice_list LIBRARY_STATES = {(void *)LIBRARY_STATES_1, 7, 0};

static bool library_knob(enum generated_style_id id);
static struct expr_list library_knob_values(const struct ast_attr *a);

// library.rs:13-44
// Whether a row is a knob's (D1): spacing, a corner or a colour.
static bool library_knob(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
    case GENERATED_STYLE_ID_TINT_COLOR:
    case GENERATED_STYLE_ID_ACCENT_COLOR:
        return true;
    default:
        return false;
    }
}

// Whether one of `list`'s words is `text`, ASCII case-insensitively.
static bool library_any_ignore_case(struct slice_list list, struct slice text) {
    EACH (item, list)
        if (slice_equal_ignore_case(text, *item))
            return true;
    return false;
}

// library.rs:91-106
bool library_named(struct lower_cx *cx, struct slice text) {
    struct slice t = slice_trim(text);
    // A function is judged by its arguments, though the theme binds its
    // whole text as an entry too.
    struct bool_option over = library_computed(cx, t);
    if (over.some)
        return over.value;
    return t.length == 0 || library_zero(t) || library_any_ignore_case(LIBRARY_KEYWORDS, t) || theme_names(t)
           || theme_measure_values(cx, t).some || theme_role_named(t).some || scale_is_base(t)
           || relative_named_length(t).some;
}

// library.rs:110-115
bool library_zero(struct slice t) {
    struct slice number;
    if (!slice_strip_suffix(t, TEXT("px"), &number))
        number = t;
    double n;
    return slice_f64(number, &n) && n == 0.0;
}

// library.rs:121-124
struct bool_option library_computed(struct lower_cx *cx, struct slice t) {
    struct bool_bool_pair_option f = library_function(cx, t);
    if (!f.some)
        return (struct bool_option){};
    return (struct bool_option){true, f.value.first && f.value.second};
}

// library.rs:128-142
struct bool_bool_pair_option library_function(struct lower_cx *cx, struct slice t) {
    struct slice name, rest, args;
    if (!slice_split_once(t, TEXT("("), &name, &rest) || !slice_strip_suffix(rest, TEXT(")"), &args))
        return (struct bool_bool_pair_option){};
    name = slice_trim(name);
    if (!library_any_ignore_case(LIBRARY_FUNCTIONS, name))
        return (struct bool_bool_pair_option){};
    bool mix = slice_equal_ignore_case(name, TEXT("color-mix"));
    return (struct bool_bool_pair_option){true, library_over(cx, args, mix)};
}

// library.rs:147-186
struct bool_bool_pair library_over(struct lower_cx *cx, struct slice args, bool mix) {
    // The words are the runs between separators at depth 0; an empty run is no word.
    int depth = 0;
    bool knob = false;
    uint32_t start = 0;
    for (uint32_t i = 0; i <= args.length; i++) {
        bool separator = i == args.length;
        if (!separator) {
            unsigned char c = args.at[i];
            if (c == '(')
                depth++;
            else if (c == ')')
                depth--;
            separator = depth == 0 && (is_ascii_space(c) || c == ',' || c == '*' || c == '/');
        }
        if (!separator)
            continue;
        struct slice w = {args.at + start, i - start};
        start = i + 1;
        if (!w.length)
            continue;

        struct slice rest, body;
        struct bool_bool_pair_option inner;
        if (slice_strip_prefix(w, TEXT("("), &rest) && slice_strip_suffix(rest, TEXT(")"), &body))
            inner = (struct bool_bool_pair_option){true, library_over(cx, body, mix)};
        else
            inner = library_function(cx, w);
        if (inner.some) {
            if (!inner.value.first)
                return (struct bool_bool_pair){false, knob};
            knob |= inner.value.second;
            continue;
        }

        double number;
        struct slice percent;
        bool syntax = slice_in(w, "+", "-") || library_any_ignore_case(MIX_WORDS, w) || slice_f64(w, &number)
                      || (mix && slice_strip_suffix(w, TEXT("%"), &percent) && slice_f64(percent, &number));
        if (syntax)
            continue;
        if (!library_named(cx, w))
            return (struct bool_bool_pair){false, knob};
        knob |= !library_zero(w) && !library_any_ignore_case(LIBRARY_KEYWORDS, w);
    }
    return (struct bool_bool_pair){true, knob};
}

// library.rs:190-207
struct slice_list library_literals(struct lower_cx *cx, const struct expr *value) {
    struct expr_ref_list leaves = {};
    struct slice_expr_ref_pair_list bound = {};
    theme_leaves(value, &bound, &leaves);
    struct slice_list out = {};
    EACH (lp, leaves) {
        const struct expr *leaf = *lp;
        switch (leaf->kind) {
        case EXPR_STR:
            if (!library_named(cx, leaf->str.text))
                PUSH(&out, leaf->str.text);
            break;
        case EXPR_NUMBER:
            if (leaf->number.value != 0.0)
                PUSH(&out, shortest_text((struct shortest){leaf->number.value}));
            break;
        case EXPR_UNARY: {
            // `-12` is a literal as written.
            const struct expr *n = leaf->unary.operand;
            if (n->kind == EXPR_NUMBER && n->number.value != 0.0)
                PUSH(&out, format("-{}", shortest_text((struct shortest){n->number.value})));
            break;
        }
        case EXPR_TEMPLATE: {
            // A template no value fills is a literal as written.
            struct slice_option whole = library_whole(leaf);
            if (whole.some && !library_named(cx, whole.value))
                PUSH(&out, whole.value);
            break;
        }
        default:
            break;
        }
    }
    return out;
}

// The refusal of library `comp`'s literal `what`, at `span`.
static struct lower_error library_refuse(struct slice comp, struct slice what, struct syntax_span span) {
    return (struct lower_error){
        TEXT("lower-library-literal"),
        format("{} in library component `{}` is a literal: a library's spacing, corners and colours are its "
               "knobs, "
               "a param, a token, a role or a base name (`0` and `0px` excepted)",
               what, comp),
        span,
    };
}

// The tokens and icons of a design source, the names a param's default may take.
static void library_add_designed(struct slice_list *names, const struct design_source *source) {
    struct design parsed = {};
    struct forma_diagnostic_list error = {};
    if (!syntax_parse(source->text, &parsed, &error))
        return;
    EACH (t, parsed.tokens)
        PUSH(names, t->name.value);
    EACH (t, parsed.icons)
        PUSH(names, t->name.value);
}

// The last style declared under `name`, as a lookup from the end finds it.
static const struct style_decl *library_last_style(const struct ast_file *file, struct slice name) {
    for (uint32_t i = file->styles.count; i-- > 0;)
        if (slice_equal(file->styles.at[i].name, name))
            return &file->styles.at[i];
    return nullptr;
}

// An element's attribute row, with the style it comes from, if any.
struct library_row {
    const struct ast_attr *attr;
    struct slice_option style;
};
LIST(library_row_list, struct library_row);

struct library_rows_context {
    const struct ast_file *file;
    struct library_row_list *rows;
};

static void library_collect_rows(void *context, struct ast_attr_list attrs) {
    struct library_rows_context *rc = context;
    struct slice_syntax_span_pair_list classes = anatomy_classes(attrs);
    EACH (pair, classes) {
        const struct style_decl *style = library_last_style(rc->file, pair->first);
        if (style)
            EACH (a, style->attrs)
                PUSH(rc->rows, {a, {true, style->name}});
    }
    EACH (a, attrs)
        PUSH(rc->rows, {a, {}});
}

// library.rs:212-273
struct lower_error_list library_literal(struct lower_cx *cx, const struct ast_component *c,
                                        const struct ast_file *file) {
    struct lower_error_list out = {};
    struct slice comp = c->name;
    // Every kind's default names a token (D1): a motion or shadow token is
    // the design's, which the theme table doesn't bind.
    struct slice_list designed = {};
    if (file->design.some)
        library_add_designed(&designed, &file->design.value);
    EACH (d, file->package_designs)
        library_add_designed(&designed, d);
    EACH (p, c->params.list) {
        struct slice def = slice_trim(p->default_);
        if (!library_named(cx, def) && !slice_list_has(designed, def) && !slice_starts(def, PARAMS_PREFIX))
            PUSH(&out,
                 library_refuse(comp, format("param `{}`'s default `{}`", p->name, def), p->default_span));
    }

    struct library_row_list rows = {};
    struct library_rows_context context = {file, &rows};
    library_elements(c->view, library_collect_rows, &context);
    EACH (row, rows) {
        const struct ast_attr *a = row->attr;
        struct slice_list said = {};
        struct expr_list values = library_knob_values(a);
        EACH (value, values) {
            struct slice_list lits = library_literals(cx, value);
            EACH (lit, lits)
                if (!slice_list_has(said, *lit))
                    PUSH(&said, *lit);
        }
        if (!said.count)
            continue;
        // As written: a split side's text is lowering's (`12px` is `12`).
        struct slice lit = a->value.kind == EXPR_STR ? a->value.str.text : slice_join(said, TEXT("\", \""));
        struct slice at = row->style.some ? format(" (in `style {}`)", row->style.value) : (struct slice){};
        PUSH(&out, library_refuse(comp, format("`{}=\"{}\"`{}", a->name, lit, at), a->span));
    }
    return out;
}

// library.rs:278-302
// The values `a` writes to knob rows, a shorthand's split as lowering splits it (`padding="0
// space.md"` per side, `border`'s colour alone); a value lowering can't split is judged whole.
static struct expr_list library_knob_values(const struct ast_attr *a) {
    struct slice name = a->name;
    struct slice_slice_pair_option state = state_of(a->name);
    if (state.some)
        name = state.value.second;
    struct generated_style_id_list rows = anatomy_rows_of(a);
    bool any = false;
    EACH (row, rows)
        any |= library_knob(*row);
    if (!any)
        return (struct expr_list){};

    struct attr_target_option target = valued_attr_valued(name, &a->value);
    struct expr_list split = {};
    // Whether the split could be made: a failure judges the value whole.
    bool ok = false;
    if (target.some && target.value.kind == ATTR_TARGET_STYLES) {
        struct generated_style_id_expr_pair_list pairs = {};
        struct lower_error error = {};
        ok = shorthands_style_values(name, &a->value, &pairs, &error);
        if (ok)
            EACH (pair, pairs)
                if (library_knob(pair->first))
                    PUSH(&split, pair->second);
    } else if (target.some && target.value.kind == ATTR_TARGET_SHORTHAND) {
        ok = true;
        for (uint32_t i = 0; i < rows.count && ok; i++) {
            if (!library_knob(rows.at[i]))
                continue;
            struct expr part = {};
            struct lower_error error = {};
            ok = shorthands_component(&a->value, name, i, &part, &error);
            if (ok)
                PUSH(&split, part);
        }
    }
    if (!ok)
        return LIST_OF(struct expr_list, expr_clone(&a->value));
    return split;
}

// library.rs:306-323
void library_elements(struct ast_node_list nodes, void (*f)(void *context, struct ast_attr_list),
                      void *context) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            f(context, node->element.attrs);
            library_elements(node->element.children, f, context);
            break;
        case AST_NODE_USE:
            library_elements(node->use.children, f, context);
            break;
        case AST_NODE_EACH:
            library_elements(node->each.body, f, context);
            break;
        default: {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                library_elements(*list, f, context);
            break;
        }
        }
    }
}

static void library_add_attrs(void *context, struct ast_attr_list attrs) {
    struct ast_attr_ref_list *out = context;
    EACH (a, attrs)
        PUSH(out, a);
}

// library.rs:327-354
struct slice_syntax_span_pair_list library_rows_naming(const struct ast_file *file, struct slice ns) {
    struct ast_attr_ref_list attrs = {};
    EACH (s, file->styles)
        EACH (a, s->attrs)
            PUSH(&attrs, a);
    EACH (c, file->components)
        library_elements(c->view, library_add_attrs, &attrs);
    struct slice prefix = format("{}.", ns);
    struct slice_syntax_span_pair_list out = {};
    EACH (ap, attrs) {
        const struct ast_attr *a = *ap;
        if (!anatomy_rows_of(a).count)
            continue;
        // Each value the row may take (a choice's leaves, never its
        // condition): a string, a template or a concatenation, its holes
        // marked so a name beside one (`cards.${tone}`) is never read.
        struct expr_ref_list leaves = {};
        struct slice_expr_ref_pair_list bound = {};
        theme_leaves(&a->value, &bound, &leaves);
        EACH (lp, leaves) {
            const struct expr *leaf = *lp;
            struct slice_bool_bool_triple_list texts = {};
            library_written(leaf, false, false, (struct scalar_option){}, &texts);
            EACH (t, texts) {
                struct size_slice_pair_list spans = library_word_spans(t->first);
                EACH (sp, spans) {
                    bool glued = (t->second && sp->first == 0)
                                 || (t->third && sp->first + sp->second.length == t->first.length);
                    if (slice_starts(sp->second, prefix) && !glued)
                        PUSH(&out, {sp->second, expr_span(leaf)});
                }
            }
        }
    }
    return out;
}

// library.rs:366-423
struct scalar_option library_written(const struct expr *e, bool left, bool right, struct scalar_option open,
                                     struct slice_bool_bool_triple_list *out) {
    switch (e->kind) {
    case EXPR_STR: {
        struct slice_scalar_option_pair u = library_unquoted(e->str.text, open);
        PUSH(out, {u.first, left, right});
        return u.second;
    }
    case EXPR_TEMPLATE: {
        const struct template_part_list parts = e->template.parts;
        struct scalar_option o = open;
        for (uint32_t i = 0; i < parts.count; i++) {
            // From the far edge in: an empty part passes on what is beyond it.
            bool l = left, r = right;
            for (uint32_t j = 0; j < i; j++)
                l = library_part_glues(&parts.at[j], false, l);
            for (uint32_t j = parts.count; j-- > i + 1;)
                r = library_part_glues(&parts.at[j], true, r);
            const struct template_part *part = &parts.at[i];
            if (part->kind == TEMPLATE_PART_TEXT) {
                struct slice_scalar_option_pair u = library_unquoted(part->text, o);
                PUSH(out, {u.first, l, r});
                o = u.second;
            } else {
                o = library_written(&part->expr, l, r, o, out);
            }
        }
        return o;
    }
    case EXPR_BINARY:
        if (e->binary.op == BIN_OP_ADD) {
            struct scalar_option after =
                library_written(e->binary.left, left, library_glues(e->binary.right, true, right), open, out);
            return library_written(e->binary.right, library_glues(e->binary.left, false, left), right, after,
                                   out);
        }
        return open;
    case EXPR_TERNARY:
    case EXPR_MATCH: {
        // Branches that leave different quotes open leave it unknown: the text
        // after them is read as quoted, never guessed.
        bool ternary = e->kind == EXPR_TERNARY;
        const struct expr *a = ternary ? e->ternary.yes : e->match.some;
        const struct expr *b = ternary ? e->ternary.no : e->match.none;
        struct scalar_option after = library_written(a, left, right, open, out);
        struct scalar_option other = library_written(b, left, right, open, out);
        bool same = after.some == other.some && (!after.some || after.value == other.value);
        return same ? after : (struct scalar_option){true, UNKNOWN};
    }
    case EXPR_LET:
        return library_written(e->let.body, left, right, open, out);
    default:
        // A computed value: what it writes is unknown, its quote too.
        return open;
    }
}
