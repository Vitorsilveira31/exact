// contract/lower/src/params/rewrite.rs
#include "../lower.h"

static bool rewrite_sourced(struct slice tag);
static void rewrite_source_parts(struct expr *e, void (*f)(void *context, struct expr *, enum rewrite_part),
                                 void *context);

struct rewrite_char {
    uint32_t at;
    uint32_t code;
};
LIST(rewrite_chars, struct rewrite_char);

// A visit of the view's or the everything's expressions, passed through the part adapters.
struct rewrite_visit {
    void (*visit)(void *context, struct expr *, bool);
    void *context;
};

// rewrite.rs:24-34
bool rewrite_row(struct slice tag, struct slice name) {
    // A state part's row is a row (LLP 1121 D8, stage 8 F: a param read only by `:active` is reached).
    struct slice_slice_pair_option state = state_of(name);
    if (state.some)
        name = state.value.second;
    struct attr_target_option target = tags_attr(name);
    bool styled = target.some
                  && (target.value.kind == ATTR_TARGET_STYLES || target.value.kind == ATTR_TARGET_SHORTHAND
                      || target.value.kind == ATTR_TARGET_FLEX);
    return styled || motion_is_row(name) || (slice_is(name, "src") && slice_is(tag, "image"));
}

// rewrite.rs:37-39
// A tag whose first positional is a source a param may name (an icon).
static bool rewrite_sourced(struct slice tag) {
    return slice_is(tag, "image");
}

// rewrite.rs:43-51
bool rewrite_symbolic(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_starts(e->str.text, TEXT("symbol:"));
    case EXPR_TEMPLATE:
        return e->template.parts.count && e->template.parts.at[0].kind == TEMPLATE_PART_TEXT
               && slice_starts(e->template.parts.at[0].text, TEXT("symbol:"));
    default:
        return false;
    }
}

// rewrite.rs:66-100
// Each part of an image's source `e`: a `?:`'s branches and a `match`'s arms apart, so a URL
// branch is left as written beside a symbol's.
static void rewrite_source_parts(struct expr *e, void (*f)(void *context, struct expr *, enum rewrite_part),
                                 void *context) {
    switch (e->kind) {
    case EXPR_TERNARY:
        f(context, e->ternary.condition, REWRITE_PART_DATA);
        rewrite_source_parts(e->ternary.yes, f, context);
        rewrite_source_parts(e->ternary.no, f, context);
        return;
    case EXPR_MATCH:
        f(context, e->match.subject, REWRITE_PART_DATA);
        rewrite_source_parts(e->match.some, f, context);
        rewrite_source_parts(e->match.none, f, context);
        return;
    // An expansion's shared derive: its value read by name.
    case EXPR_LET:
        f(context, e->let.value, REWRITE_PART_DATA);
        rewrite_source_parts(e->let.body, f, context);
        return;
    // `"symbol:" + …`: a symbol's, as its first string says.
    case EXPR_BINARY:
        if (e->binary.op == BIN_OP_ADD && rewrite_symbolic(rewrite_leftmost(e->binary.left))) {
            f(context, e, REWRITE_PART_SYMBOL);
            return;
        }
        break;
    default:
        break;
    }
    f(context, e, rewrite_symbolic(e) ? REWRITE_PART_SYMBOL : REWRITE_PART_URL);
}

// rewrite.rs:103-108
const struct expr *rewrite_leftmost(const struct expr *e) {
    while (e->kind == EXPR_BINARY && e->binary.op == BIN_OP_ADD)
        e = e->binary.left;
    return e;
}

// rewrite.rs:111-113
bool rewrite_source(struct slice tag, struct slice name) {
    return rewrite_sourced(tag) && slice_is(name, "src");
}

// Whether `c` is a byte of a `param.` name: an ASCII letter or digit, `.`, `-` or `_`.
static bool rewrite_ident(uint32_t c) {
    return is_ascii_alphanumeric(c) || c == '.' || c == '-' || c == '_';
}

// Whether `name` is an internal token: a file's `f` and eight hex digits, a component and a param.
static bool rewrite_internal(struct slice name) {
    struct slice file, rest, component, param;
    if (!slice_split_once(name, TEXT("."), &file, &rest) || file.length != 9 || file.at[0] != 'f')
        return false;
    for (uint32_t i = 1; i < file.length; i++)
        if (!is_ascii_hex((unsigned char)file.at[i]))
            return false;
    return slice_split_once(rest, TEXT("."), &component, &param) && component.length && param.length
           && !slice_contains(param, TEXT("."));
}

// rewrite.rs:121-178
struct size_size_slice_triple_list_scalar_option_pair rewrite_found(struct slice text,
                                                                    struct bool_bool_pair glued,
                                                                    struct scalar_option quote) {
    struct rewrite_chars chars = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i;
        uint32_t code = next_code_point(text, &i);
        PUSH(&chars, {at, code});
    }
    struct size_size_slice_triple_list out = {};
    uint32_t k = 0;
    while (k < chars.count) {
        uint32_t i = chars.at[k].at;
        uint32_t c = chars.at[k].code;
        if (quote.some) {
            if (c == '\\') {
                k += 2;
                continue;
            }
            if (c == quote.value)
                quote = (struct scalar_option){};
            k++;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = (struct scalar_option){true, c};
            k++;
            continue;
        }
        struct slice tail;
        if (!slice_strip_prefix(slice_from(text, i), PARAMS_PREFIX, &tail)) {
            k++;
            continue;
        }
        uint32_t len = 0;
        while (len < tail.length && rewrite_ident((unsigned char)tail.at[len]))
            len++;
        uint32_t end = text.length - tail.length + len;
        struct slice name = slice_range(tail, 0, len);
        bool start_ok = k == 0 || (!rewrite_ident(chars.at[k - 1].code) && chars.at[k - 1].code != '#');
        bool whole = start_ok && len > 0 && (!slice_contains(name, TEXT(".")) || rewrite_internal(name))
                     && !(glued.first && i == 0) && !(glued.second && end == text.length);
        if (whole)
            PUSH(&out, {i, end, name});
        while (k < chars.count && chars.at[k].at < end)
            k++;
    }
    return (struct size_size_slice_triple_list_scalar_option_pair){out, quote};
}

// rewrite.rs:194-200
const struct rewrite_at REWRITE_PLAIN = {
    .span = {},
    .value = true,
};

// rewrite.rs:203-209
struct slice rewrite_plain(struct slice text, struct slice_option (*named)(void *context, struct slice),
                           void *context, struct slice_list *bad) {
    return rewrite_written(text, REWRITE_PLAIN, named, context, bad);
}

// rewrite.rs:213-234
struct slice rewrite_written(struct slice text, struct rewrite_at at,
                             struct slice_option (*named)(void *context, struct slice), void *context,
                             struct slice_list *bad) {
    struct builder b = {};
    uint32_t from = 0;
    struct size_size_slice_triple_list hits = rewrite_found(text, at.glued, at.quote).first;
    EACH (hit, hits) {
        put(&b, slice_range(text, from, hit->first));
        struct slice_option token = named(context, hit->third);
        if (token.some) {
            put(&b, token.value);
        } else {
            PUSH(bad, hit->third);
            put(&b, slice_range(text, hit->first, hit->second));
        }
        from = hit->second;
    }
    put(&b, slice_from(text, from));
    return built(&b);
}

// rewrite.rs:245-247
void rewrite_texts(struct expr *e, bool value, void (*f)(void *context, struct slice *, struct rewrite_at),
                   void *context) {
    rewrite_walk(e, value, false, f, context);
}

// rewrite.rs:250-340
void rewrite_walk(struct expr *e, bool value, bool quoted,
                  void (*f)(void *context, struct slice *, struct rewrite_at), void *context) {
    switch (e->kind) {
    case EXPR_STR:
        f(context, &e->str.text, (struct rewrite_at){.span = e->str.span, .value = value, .quoted = quoted});
        break;
    case EXPR_TEMPLATE: {
        struct template_part_list *parts = &e->template.parts;
        struct scalar_option quote = {};
        for (uint32_t i = 0; i < parts->count; i++) {
            struct template_part *p = &parts->at[i];
            if (p->kind == TEMPLATE_PART_TEXT) {
                struct bool_bool_pair glued = {i > 0 && parts->at[i - 1].kind == TEMPLATE_PART_EXPR,
                                               i + 1 < parts->count
                                                   && parts->at[i + 1].kind == TEMPLATE_PART_EXPR};
                struct scalar_option start = quote;
                quote = rewrite_found(p->text, glued, start).second;
                f(context, &p->text,
                  (struct rewrite_at){.glued = glued,
                                      .quote = start,
                                      .span = e->template.span,
                                      .value = value,
                                      .quoted = quoted});
            } else {
                rewrite_walk(&p->expr, value, quoted || quote.some, f, context);
            }
        }
        break;
    }
    case EXPR_TERNARY:
        rewrite_walk(e->ternary.condition, false, quoted, f, context);
        rewrite_walk(e->ternary.yes, value, quoted, f, context);
        rewrite_walk(e->ternary.no, value, quoted, f, context);
        break;
    case EXPR_MATCH:
        rewrite_walk(e->match.subject, false, quoted, f, context);
        rewrite_walk(e->match.some, value, quoted, f, context);
        rewrite_walk(e->match.none, value, quoted, f, context);
        break;
    // Compiler-only: an expansion's shared derive or call, read by name wherever its body says, a
    // comparison too: data.
    case EXPR_LET:
        rewrite_walk(e->let.value, false, quoted, f, context);
        rewrite_walk(e->let.body, value, quoted, f, context);
        break;
    case EXPR_BINARY: {
        bool joined = value && e->binary.op == BIN_OP_ADD;
        rewrite_walk(e->binary.left, joined, quoted, f, context);
        rewrite_walk(e->binary.right, joined, quoted, f, context);
        break;
    }
    case EXPR_LIST:
        EACH (a, e->list.items)
            rewrite_walk(a, false, quoted, f, context);
        break;
    case EXPR_ENUM_VARIANT:
        EACH (a, e->enum_variant.args)
            rewrite_walk(a, false, quoted, f, context);
        break;
    case EXPR_CALL:
        EACH (a, e->call.args)
            rewrite_walk(a, false, quoted, f, context);
        break;
    case EXPR_RECORD_UPDATE:
        rewrite_walk(e->record_update.base, false, quoted, f, context);
        EACH (a, e->record_update.fields)
            rewrite_walk(a, false, quoted, f, context);
        break;
    case EXPR_SOME:
        rewrite_walk(e->some.value, false, quoted, f, context);
        break;
    case EXPR_MEMBER:
        rewrite_walk(e->member.base, false, quoted, f, context);
        break;
    case EXPR_NAMED_ARG:
        rewrite_walk(e->named_arg.value, false, quoted, f, context);
        break;
    case EXPR_TYPED:
        rewrite_walk(e->typed.value, false, quoted, f, context);
        break;
    case EXPR_UNARY:
        rewrite_walk(e->unary.operand, false, quoted, f, context);
        break;
    case EXPR_PARSE_ID:
        rewrite_walk(e->parse_id.expr, false, quoted, f, context);
        break;
    case EXPR_ENUM_MATCH:
        rewrite_walk(e->enum_match.subject, false, quoted, f, context);
        if (e->enum_match.outcome && e->enum_match.outcome->gate)
            rewrite_walk(e->enum_match.outcome->gate, false, quoted, f, context);
        EACH (arm, e->enum_match.arms)
            rewrite_walk(&arm->body, value, quoted, f, context);
        break;
    case EXPR_OUTCOME_IS:
        rewrite_walk(e->outcome_is.subject, false, quoted, f, context);
        break;
    case EXPR_ARROW:
        rewrite_walk(e->arrow.body, false, quoted, f, context);
        break;
    case EXPR_NUMBER:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_IDENT:
    case EXPR_HOLE:
        break;
    }
}

// The part of a view's image source or attribute: a symbol's is a row's value, a condition a
// computation, and a URL is left as written.
static void rewrite_view_part(void *context, struct expr *e, enum rewrite_part part) {
    const struct rewrite_visit *v = context;
    if (part == REWRITE_PART_SYMBOL)
        v->visit(v->context, e, true);
    else if (part == REWRITE_PART_DATA)
        v->visit(v->context, e, false);
}

// The part of an everything's expression: a symbol's is a row's value, anything else is not.
static void rewrite_everything_part(void *context, struct expr *e, enum rewrite_part part) {
    const struct rewrite_visit *v = context;
    v->visit(v->context, e, part == REWRITE_PART_SYMBOL);
}

// rewrite.rs:346-389
void rewrite_view(struct ast_node_list *list, void (*visit)(void *context, struct expr *, bool),
                  void *context) {
    struct rewrite_visit v = {visit, context};
    EACH (node, *list) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice tag = node->element.tag;
            // An image's source: a symbol's part is a row's value, a condition a computation, a URL left
            // as written.
            EACH (a, node->element.attrs) {
                if (!rewrite_row(tag, a->name))
                    continue;
                if (rewrite_source(tag, a->name))
                    rewrite_source_parts(&a->value, rewrite_view_part, &v);
                else
                    rewrite_view_part(&v, &a->value, REWRITE_PART_SYMBOL);
            }
            if (rewrite_sourced(tag) && node->element.positional.count)
                rewrite_source_parts(&node->element.positional.at[0], rewrite_view_part, &v);
            rewrite_view(&node->element.children, visit, context);
            break;
        }
        case AST_NODE_USE:
            EACH (a, node->use.args)
                visit(context, &a->value, true);
            rewrite_view(&node->use.children, visit, context);
            break;
        default:
            EACH (children, ast_node_child_lists_mut(node))
                rewrite_view(*children, visit, context);
            break;
        }
    }
}

// rewrite.rs:394-492
void rewrite_everything(struct ast_node_list *list, void (*visit)(void *context, struct expr *, bool),
                        void *context) {
    struct rewrite_visit v = {visit, context};
    EACH (node, *list) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice tag = node->element.tag;
            EACH (a, node->element.attrs) {
                bool row = rewrite_row(tag, a->name);
                if (row && rewrite_source(tag, a->name))
                    rewrite_source_parts(&a->value, rewrite_everything_part, &v);
                else
                    rewrite_everything_part(&v, &a->value, row ? REWRITE_PART_SYMBOL : REWRITE_PART_DATA);
            }
            struct expr_list *positional = &node->element.positional;
            for (uint32_t i = 0; i < positional->count; i++) {
                if (rewrite_sourced(tag) && i == 0)
                    rewrite_source_parts(&positional->at[i], rewrite_everything_part, &v);
                else
                    rewrite_everything_part(&v, &positional->at[i], REWRITE_PART_DATA);
            }
            rewrite_everything(&node->element.children, visit, context);
            break;
        }
        case AST_NODE_WHEN:
            visit(context, &node->when.cond, false);
            rewrite_everything(&node->when.then, visit, context);
            rewrite_everything(&node->when.otherwise, visit, context);
            break;
        case AST_NODE_EACH:
            visit(context, &node->each.list, false);
            visit(context, &node->each.key, false);
            rewrite_everything(&node->each.body, visit, context);
            break;
        case AST_NODE_MATCH:
            visit(context, &node->match.subject, false);
            rewrite_everything(&node->match.some.second, visit, context);
            rewrite_everything(&node->match.none, visit, context);
            break;
        case AST_NODE_MATCH_ARMS:
            visit(context, &node->match_arms.subject, false);
            if (node->match_arms.outcome && node->match_arms.outcome->gate)
                visit(context, node->match_arms.outcome->gate, false);
            EACH (arm, node->match_arms.arms)
                rewrite_everything(&arm->body, visit, context);
            break;
        case AST_NODE_LET:
            visit(context, &node->let.value, false);
            rewrite_everything(&node->let.body, visit, context);
            break;
        case AST_NODE_WITH_STYLE:
            EACH (a, node->with_style.attrs)
                visit(context, &a->value, true);
            rewrite_everything(&node->with_style.body, visit, context);
            break;
        case AST_NODE_SECTION:
            EACH (a, node->section.attrs)
                visit(context, &a->value, false);
            if (node->section.when.some)
                visit(context, &node->section.when.value, false);
            rewrite_everything(&node->section.body, visit, context);
            break;
        case AST_NODE_USE:
            EACH (a, node->use.args)
                visit(context, &a->value, true);
            rewrite_everything(&node->use.children, visit, context);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}
