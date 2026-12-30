// contract/lower/src/theme/scan.rs
#include "../lower.h"

static const struct slice COLOUR_FNS_1[] = {
    TEXT("light-dark"),
    TEXT("color-mix"),
    TEXT("rgb"),
    TEXT("rgba"),
    TEXT("hsl"),
    TEXT("hsla"),
    TEXT("hwb"),
    TEXT("lab"),
    TEXT("lch"),
    TEXT("oklab"),
    TEXT("oklch"),
    TEXT("color"),
    TEXT("contrast-color"),
    TEXT("-exact-platform-color"),
};
static const struct slice_list COLOUR_FNS = {(void *)COLOUR_FNS_1, 14, 0};

// The attribute's target, or its state's row's target (`contract_syntax::state::state_of`).
static struct attr_target_option scan_target(struct slice name) {
    struct attr_target_option target = tags_attr(name);
    if (target.some)
        return target;
    struct slice_slice_pair_option state = state_of(name);
    return state.some ? tags_attr(state.value.second) : target;
}

// Whether every leaf of `e`, through `?:`, `match` and `let`, is of the kind `leaf`.
static bool scan_leaves_are(const struct expr *e, enum expr_kind leaf) {
    switch (e->kind) {
    case EXPR_TERNARY:
        return scan_leaves_are(e->ternary.yes, leaf) && scan_leaves_are(e->ternary.no, leaf);
    case EXPR_MATCH:
        return scan_leaves_are(e->match.some, leaf) && scan_leaves_are(e->match.none, leaf);
    case EXPR_LET:
        return scan_leaves_are(e->let.body, leaf);
    default:
        return e->kind == leaf;
    }
}

// Each word of `text` as `str::split` gives the pieces at whitespace and at `,`, `(`, `)` and `/`.
static struct slice_list scan_literal_pieces(struct slice text) {
    struct slice_list pieces = {};
    uint32_t start = 0, at = 0;
    while (at < text.length) {
        uint32_t before = at;
        uint32_t code = next_code_point(text, &at);
        if (is_whitespace(code) || code == ',' || code == '(' || code == ')' || code == '/') {
            PUSH(&pieces, slice_range(text, start, before));
            start = at;
        }
    }
    PUSH(&pieces, slice_range(text, start, text.length));
    return pieces;
}

// Whether a word starts with an ASCII letter or `_`.
static bool scan_word_start(struct slice word) {
    uint8_t first = word.length ? (uint8_t)word.at[0] : 0;
    return is_ascii_letter(first) || first == '_';
}

// Whether a word of `text` is a token, by `is_token`, in the order of `scan_words`.
static bool scan_any_token(struct slice text, bool (*is_token)(void *context, struct slice), void *context) {
    EACH (word, scan_words(text))
        if (is_token(context, *word))
            return true;
    return false;
}

// The byte at `c` is one a colour function's name may hold.
static bool scan_name_byte(char c) {
    return is_ascii_alphanumeric((uint8_t)c) || c == '-' || c == '_';
}

// scan.rs:1018-1031
struct scan_said scan_read_bind(const struct scan_read *self, const struct design *design) {
    struct scan_said said = {
        .computed = self->computed,
        .computed_measure = self->computed_measure,
        .folded = slice_set_clone(self->folded),
    };
    EACH (literal, self->literals)
        scan_literal_binder(design, &said.words, &said.synthetic, literal->first, literal->second,
                            literal->third);
    return said;
}

// scan.rs:1037-1052
void scan_leave(struct left *left, const struct ast_attr *a) {
    scan_leave_expr(left, &a->value);
    struct attr_target_option target = scan_target(a->name);
    bool style = slice_is(a->name, "atomFaces")
                 || (target.some
                     && (target.value.kind == ATTR_TARGET_STYLES || target.value.kind == ATTR_TARGET_SHORTHAND
                         || target.value.kind == ATTR_TARGET_FLEX));
    left->computed |= style && !scan_literal(&a->value) && !scan_number(&a->value);
}

// scan.rs:1055-1061
void scan_leave_expr(struct left *left, const struct expr *e) {
    struct slice_syntax_span_bool_triple_list found = {};
    EACH (sub, expr_walk(e))
        scan_strings(*sub, false, &found);
    EACH (literal, found)
        EACH (word, scan_words(literal->first))
            slice_set_add(&left->words, *word);
}

// scan.rs:1064-1082
bool scan_measure_attr(struct slice name) {
    struct attr_target_option target = scan_target(name);
    if (!target.some || target.value.kind != ATTR_TARGET_STYLES)
        return false;
    EACH (row, target.value.styles) {
        if (theme_admits(THEME_KIND_LENGTH, *row) || theme_admits(THEME_KIND_NUMBER, *row)
            || theme_admits(THEME_KIND_BOX_SHADOW, *row) || theme_admits(THEME_KIND_TEXT_SHADOW, *row))
            return true;
    }
    return false;
}

// scan.rs:1086-1094
bool scan_number(const struct expr *e) {
    return scan_leaves_are(e, EXPR_NUMBER);
}

// scan.rs:1098-1106
bool scan_literal(const struct expr *e) {
    return scan_leaves_are(e, EXPR_STR);
}

// The pushing visitor of `scan_values`.
static void scan_push_value(void *context, struct slice text, struct syntax_span span, bool strict) {
    struct slice_syntax_span_bool_triple_list *out = context;
    PUSH(out, {text, span, strict});
}

// scan.rs:1109-1113
void scan_values(const struct expr *e, struct slice_syntax_span_bool_triple_list *out) {
    scan_visit_values(e, scan_push_value, out);
}

// scan.rs:1116-1130
void scan_literal_leaves(const struct expr *e, struct slice_syntax_span_pair_list *out) {
    switch (e->kind) {
    case EXPR_STR:
        PUSH(out, {e->str.text, e->str.span});
        return;
    case EXPR_TERNARY:
        scan_literal_leaves(e->ternary.yes, out);
        scan_literal_leaves(e->ternary.no, out);
        return;
    case EXPR_MATCH:
        scan_literal_leaves(e->match.some, out);
        scan_literal_leaves(e->match.none, out);
        return;
    case EXPR_LET:
        scan_literal_leaves(e->let.body, out);
        return;
    default:
        return;
    }
}

// scan.rs:1133-1145
void scan_strings(const struct expr *e, bool strict, struct slice_syntax_span_bool_triple_list *out) {
    if (e->kind == EXPR_STR) {
        PUSH(out, {e->str.text, e->str.span, strict});
    } else if (e->kind == EXPR_TEMPLATE) {
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                PUSH(out, {part->text, e->template.span, strict});
        }
    }
}

// scan.rs:1147-1168
void scan_visit_values(const struct expr *e,
                       void (*visit)(void *context, struct slice, struct syntax_span, bool), void *context) {
    switch (e->kind) {
    case EXPR_TERNARY:
        scan_visit_values(e->ternary.yes, visit, context);
        scan_visit_values(e->ternary.no, visit, context);
        return;
    case EXPR_MATCH:
        scan_visit_values(e->match.some, visit, context);
        scan_visit_values(e->match.none, visit, context);
        return;
    case EXPR_LET:
        scan_visit_values(e->let.body, visit, context);
        return;
    case EXPR_STR:
        visit(context, e->str.text, e->str.span, true);
        return;
    case EXPR_TEMPLATE:
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                visit(context, part->text, e->template.span, true);
        }
        return;
    default:
        return;
    }
}

// scan.rs:1171-1188
void scan_visit_strings(const struct expr *e,
                        void (*visit)(void *context, struct slice, struct syntax_span, bool), void *context) {
    if (e->kind == EXPR_STR) {
        visit(context, e->str.text, e->str.span, false);
        return;
    }
    if (e->kind == EXPR_TEMPLATE) {
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                visit(context, part->text, e->template.span, false);
            else
                scan_visit_strings(&part->expr, visit, context);
        }
        return;
    }
    EACH (child, expr_operands(e))
        scan_visit_strings(*child, visit, context);
}

// scan.rs:1191-1241
void scan_stmts(struct stmt_list body, void (*f)(void *context, const struct expr *), void *context) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_LET:
            f(context, &s->let.expr);
            break;
        case STMT_ASSIGN:
            f(context, &s->assign.expr);
            break;
        case STMT_COMMAND:
            EACH (arg, s->command.args)
                f(context, arg);
            break;
        case STMT_SEND:
            EACH (arg, s->send.args)
                f(context, arg);
            if (stmt_send_key(s))
                f(context, stmt_send_key(s));
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            f(context, &s->if_.cond);
            scan_stmts(s->if_.then, f, context);
            scan_stmts(s->if_.otherwise, f, context);
            break;
        case STMT_MATCH:
            f(context, &s->match.subject);
            scan_stmts(s->match.some.second, f, context);
            scan_stmts(s->match.none, f, context);
            break;
        case STMT_MATCH_ARMS:
            f(context, &s->match_arms.subject);
            if (s->match_arms.outcome && s->match_arms.outcome->gate)
                f(context, s->match_arms.outcome->gate);
            EACH (arm, s->match_arms.arms)
                scan_stmts(arm->body, f, context);
            break;
        case STMT_CALL:
            EACH (arg, s->call.args)
                f(context, arg);
            scan_stmts(s->call.body, f, context);
            break;
        }
    }
}

// scan.rs:1244-1278
struct slice_list scan_expressions(struct slice text, bool (*is_token)(void *context, struct slice),
                                   void *context) {
    struct slice_list out = {};
    uint32_t from = 0;
    uint32_t open = slice_find(text, TEXT("("), from);
    while (open != NONE) {
        uint32_t start = open;
        while (start > 0 && scan_name_byte(text.at[start - 1]))
            start--;
        uint32_t depth = 0, end = NONE;
        for (uint32_t k = open; k < text.length; k++) {
            if (text.at[k] == '(') {
                depth++;
            } else if (text.at[k] == ')') {
                depth--;
                if (depth == 0) {
                    end = k + 1;
                    break;
                }
            }
        }
        if (end == NONE)
            break;
        struct slice name = slice_range(text, start, open);
        bool colour = false;
        EACH (f, COLOUR_FNS) {
            if (slice_equal_ignore_case(*f, name)) {
                colour = true;
                break;
            }
        }
        if (colour && scan_any_token(slice_range(text, open, end), is_token, context)) {
            PUSH(&out, slice_range(text, start, end));
            from = end;
        } else {
            from = open + 1;
        }
        open = slice_find(text, TEXT("("), from);
    }
    return out;
}

// scan.rs:1283-1285
bool scan_dotted_name(struct slice word) {
    return slice_contains(word, TEXT(".")) && lex_is_name(word);
}

// scan.rs:1294-1330
struct lower_error_option scan_literal_word(struct lower_cx *cx, struct slice attr, struct slice text,
                                            struct generated_style_id_list rows, struct syntax_span span) {
    bool colour = false;
    EACH (row, rows) {
        if (scan_colour_codec(*row)) {
            colour = true;
            break;
        }
    }
    if (!colour)
        return (struct lower_error_option){};
    const char *shadow = nullptr;
    EACH (row, rows) {
        enum style_codec codec = generated_style_id_codec(*row);
        if (codec == STYLE_CODEC_BOX_SHADOW || codec == STYLE_CODEC_TEXT_SHADOW) {
            shadow = codec == STYLE_CODEC_BOX_SHADOW ? "box-shadow" : "text-shadow";
            break;
        }
    }
    EACH (word, scan_literal_pieces(text)) {
        if (!word->length || !scan_word_start(*word))
            continue;
        bool length = scale_is_base(*word);
        if (!length) {
            struct measure_kind_option named = theme_measure_named(cx, *word);
            length = named.some && named.value == MEASURE_KIND_LENGTH;
        }
        if (shadow && length)
            return (struct lower_error_option){true,
                                               {TEXT("forma-kind"),
                                                format("`{}=\"{}\"`: a shadow row's lengths are px: name a "
                                                       "shadow token (`x: {} = 0 {} 4px black`) to read `{}`",
                                                       attr, text, shadow, *word, *word),
                                                span}};
        if (scan_dotted_name(*word) && theme_bound() && !theme_names(*word) && !length)
            return (struct lower_error_option){
                true,
                {TEXT("forma-unknown-token"),
                 format("`{}=\"{}\"`: `{}` is no token of this app's design and no role", attr, text, *word),
                 span}};
    }
    return (struct lower_error_option){};
}
