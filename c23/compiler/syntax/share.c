// contract/syntax/src/share.rs
#include "syntax.h"

static void share_strict_calls(const struct expr *e, bool (*is_fn)(void *context, struct slice),
                               void *context, struct expr_list *out);

// share.rs:17-20
struct expr share_calls(const struct expr *body, bool (*is_fn)(void *context, struct slice), void *context) {
    uint32_t next = 0;
    return share(expr_clone(body), is_fn, context, &next);
}

// share.rs:22-60
struct expr share(struct expr e, bool (*is_fn)(void *context, struct slice), void *context, uint32_t *next) {
    struct slice_list bound = {};
    struct slice_size_size_pair_map counts = {};
    share_count(&e, is_fn, context, &bound, &counts);
    bool all_once = true;
    EACH (entry, counts)
        all_once &= entry->value.first == 1;
    if (all_once)
        return e;
    // The calls this expression always evaluates, in evaluation order.
    struct expr_list strict = {};
    share_strict_calls(&e, is_fn, context, &strict);
    struct expr *repeated = nullptr;
    EACH (call, strict) {
        struct size_size_pair *count = slice_size_size_pair_map_get(counts, share_canonical(call));
        if (count && count->second >= 2) {
            repeated = call;
            break;
        }
    }
    if (repeated) {
        struct expr call = *repeated;
        *next += 1;
        struct slice name = format("{}@{}", call.call.name, *next);
        struct slice key = share_canonical(&call);
        struct expr body = share_replace(e, key, share_free(&call), name);
        e = (struct expr){
            EXPR_LET, .let = {.name = name, .value = BOX(call), .body = BOX(body), .span = expr_span(&call)}};
    }
    // Then the same within every part, strict or not.
    EACH (child, expr_operands_mut(&e))
        **child = share(share_take(*child), is_fn, context, next);
    return e;
}

// share.rs:63-98
// The calls `e` evaluates on every path through it.
static void share_strict_calls(const struct expr *e, bool (*is_fn)(void *context, struct slice),
                               void *context, struct expr_list *out) {
    switch (e->kind) {
    case EXPR_BINARY:
        if (e->binary.op == BIN_OP_AND || e->binary.op == BIN_OP_OR) {
            share_strict_calls(e->binary.left, is_fn, context, out);
            return;
        }
        break;
    case EXPR_TERNARY:
        share_strict_calls(e->ternary.condition, is_fn, context, out);
        // A call both branches make is made on every path.
        share_both(e->ternary.yes, e->ternary.no, (struct slice_list){}, is_fn, context, out);
        return;
    case EXPR_MATCH:
        share_strict_calls(e->match.subject, is_fn, context, out);
        share_both(e->match.some, e->match.none, LIST_OF(struct slice_list, e->match.var), is_fn, context,
                   out);
        return;
    case EXPR_ENUM_MATCH:
        share_strict_calls(e->enum_match.subject, is_fn, context, out);
        return;
    // A bound value is always evaluated; its body's calls may read the
    // bound name, so they stay where they are.
    case EXPR_LET:
        share_strict_calls(e->let.value, is_fn, context, out);
        return;
    // A callback runs once per item, perhaps never (LLP 1017.003).
    case EXPR_ARROW:
        return;
    default:
        break;
    }
    if (e->kind == EXPR_CALL && is_fn(context, e->call.name))
        PUSH(out, expr_clone(e));
    EACH (child, expr_operands(e))
        share_strict_calls(*child, is_fn, context, out);
}

// share.rs:102-110
// The calls both `a` and `b` always make, except those reading a name the first binds (`bound`).
void share_both(const struct expr *a, const struct expr *b, struct slice_list bound,
                bool (*is_fn)(void *context, struct slice), void *context, struct expr_list *out) {
    struct expr_list left = {}, right = {};
    share_strict_calls(a, is_fn, context, &left);
    share_strict_calls(b, is_fn, context, &right);
    struct slice_list right_keys = {};
    EACH (call, right)
        PUSH(&right_keys, share_canonical(call));
    EACH (call, left) {
        bool rebound = false;
        EACH (name, share_free(call))
            rebound |= slice_list_has(bound, *name);
        if (!rebound && slice_list_has(right_keys, share_canonical(call)))
            PUSH(out, *call);
    }
}

static void share_key_expr(struct builder *b, const struct expr *e);

// Each token of the key ends where its own text ends, so two keys are equal exactly when the
// expressions have the same structure.
static void share_key_number(struct builder *b, uint64_t n) {
    put_unsigned(b, n);
    put_byte(b, ' ');
}

static void share_key_text(struct builder *b, struct slice text) {
    share_key_number(b, text.length);
    put(b, text);
}

static void share_key_texts(struct builder *b, struct slice_list list) {
    share_key_number(b, list.count);
    EACH (text, list)
        share_key_text(b, *text);
}

static void share_key_option(struct builder *b, struct slice_option option) {
    if (!option.some) {
        put_byte(b, '-');
        return;
    }
    put_byte(b, '+');
    share_key_text(b, option.value);
}

static void share_key_exprs(struct builder *b, struct expr_list list) {
    share_key_number(b, list.count);
    EACH (item, list)
        share_key_expr(b, item);
}

static void share_key_nullable(struct builder *b, const struct expr *e) {
    if (!e) {
        put_byte(b, '-');
        return;
    }
    put_byte(b, '+');
    share_key_expr(b, e);
}

static void share_key_pattern(struct builder *b, const struct match_pattern *pattern) {
    share_key_number(b, pattern->kind);
    switch (pattern->kind) {
    case MATCH_PATTERN_VARIANT:
        share_key_option(b, pattern->variant.qualifier);
        share_key_text(b, pattern->variant.variant);
        share_key_texts(b, pattern->variant.bindings);
        break;
    case MATCH_PATTERN_STR_LITS:
        share_key_texts(b, pattern->str_lits);
        break;
    case MATCH_PATTERN_WILDCARD:
        break;
    }
}

static void share_key_outcome(struct builder *b, const struct outcome_subject *outcome) {
    if (!outcome) {
        put_byte(b, '-');
        return;
    }
    put_byte(b, '+');
    share_key_text(b, outcome->name);
    put_byte(b, outcome->is_mutation ? 't' : 'f');
    share_key_nullable(b, outcome->gate);
}

// The text of an expression with its spans left out, one token for each field in order.
static void share_key_expr(struct builder *b, const struct expr *e) {
    share_key_number(b, e->kind);
    switch (e->kind) {
    case EXPR_NUMBER: {
        union {
            double value;
            uint64_t bits;
        } number = {e->number.value};
        share_key_number(b, number.bits);
        break;
    }
    case EXPR_STR:
        share_key_text(b, e->str.text);
        break;
    case EXPR_TEMPLATE:
        share_key_number(b, e->template.parts.count);
        EACH (part, e->template.parts) {
            share_key_number(b, part->kind);
            if (part->kind == TEMPLATE_PART_TEXT)
                share_key_text(b, part->text);
            else
                share_key_expr(b, &part->expr);
        }
        break;
    case EXPR_BOOL:
        put_byte(b, e->bool_.value ? 't' : 'f');
        break;
    case EXPR_NONE:
        break;
    case EXPR_LIST:
        share_key_exprs(b, e->list.items);
        break;
    case EXPR_SOME:
        share_key_expr(b, e->some.value);
        break;
    case EXPR_IDENT:
        share_key_text(b, e->ident.name);
        break;
    case EXPR_MEMBER:
        share_key_expr(b, e->member.base);
        share_key_text(b, e->member.field);
        break;
    case EXPR_RECORD_UPDATE:
        share_key_expr(b, e->record_update.base);
        share_key_exprs(b, e->record_update.fields);
        break;
    case EXPR_CALL:
        share_key_text(b, e->call.name);
        share_key_exprs(b, e->call.args);
        break;
    case EXPR_NAMED_ARG:
        share_key_text(b, e->named_arg.name);
        share_key_expr(b, e->named_arg.value);
        break;
    case EXPR_UNARY:
        share_key_number(b, e->unary.op);
        share_key_expr(b, e->unary.operand);
        break;
    case EXPR_BINARY:
        share_key_number(b, e->binary.op);
        share_key_expr(b, e->binary.left);
        share_key_expr(b, e->binary.right);
        break;
    case EXPR_TERNARY:
        share_key_expr(b, e->ternary.condition);
        share_key_expr(b, e->ternary.yes);
        share_key_expr(b, e->ternary.no);
        break;
    case EXPR_MATCH:
        share_key_expr(b, e->match.subject);
        share_key_text(b, e->match.var);
        share_key_expr(b, e->match.some);
        share_key_expr(b, e->match.none);
        break;
    case EXPR_PARSE_ID:
        share_key_text(b, e->parse_id.entity);
        share_key_number(b, e->parse_id.carrier);
        share_key_expr(b, e->parse_id.expr);
        break;
    case EXPR_ENUM_VARIANT:
        share_key_text(b, e->enum_variant.enum_name);
        share_key_text(b, e->enum_variant.variant);
        share_key_exprs(b, e->enum_variant.args);
        break;
    case EXPR_ENUM_MATCH:
        share_key_expr(b, e->enum_match.subject);
        share_key_outcome(b, e->enum_match.outcome);
        share_key_number(b, e->enum_match.arms.count);
        EACH (arm, e->enum_match.arms) {
            share_key_pattern(b, &arm->pattern);
            share_key_expr(b, &arm->body);
        }
        break;
    case EXPR_HOLE:
        break;
    case EXPR_OUTCOME_IS:
        share_key_expr(b, e->outcome_is.subject);
        share_key_number(b, e->outcome_is.variant);
        break;
    case EXPR_ARROW:
        share_key_texts(b, e->arrow.params);
        share_key_expr(b, e->arrow.body);
        break;
    case EXPR_LET:
        share_key_text(b, e->let.name);
        share_key_expr(b, e->let.value);
        share_key_expr(b, e->let.body);
        break;
    case EXPR_TYPED:
        share_key_expr(b, e->typed.value);
        share_key_text(b, type_expr_text(&e->typed.type));
        break;
    }
}

// share.rs:113-117
struct slice share_canonical(const struct expr *e) {
    struct builder b = {};
    share_key_expr(&b, e);
    return built(&b);
}

// share.rs:119-126
struct slice_list share_free(const struct expr *e) {
    struct slice_list out = {};
    EACH (node, expr_walk(e))
        if ((*node)->kind == EXPR_IDENT)
            PUSH(&out, (*node)->ident.name);
    return out;
}

// share.rs:130-149
// Count each call once. All occurrences matter to inner scopes, but only
// those without a rebound argument can share a binding in this scope.
void share_count(const struct expr *e, bool (*is_fn)(void *context, struct slice), void *context,
                 struct slice_list *bound, struct slice_size_size_pair_map *counts) {
    if (e->kind == EXPR_CALL && is_fn(context, e->call.name)) {
        struct size_size_pair *count = slice_size_size_pair_map_entry(counts, share_canonical(e), nullptr);
        count->first++;
        bool rebound = false;
        EACH (name, share_free(e))
            rebound |= slice_list_has(*bound, *name);
        if (!bound->count || !rebound)
            count->second++;
    }
    EACH (scoped, expr_scoped_operands(e)) {
        uint32_t start = bound->count;
        EXTEND(bound, binds_iter(scoped->second));
        share_count(scoped->first, is_fn, context, bound, counts);
        bound->count = start;
    }
}

// share.rs:153-163
// `e` with every occurrence of `key` not under a rebinding of `free` replaced by the name `with`.
struct expr share_replace(struct expr e, struct slice key, struct slice_list free, struct slice with) {
    if (e.kind == EXPR_CALL && slice_equal(share_canonical(&e), key))
        return (struct expr){EXPR_IDENT, .ident = {with, expr_span(&e)}};
    EACH (scoped, expr_scoped_operands_mut(&e))
        if (!share_rebinds(scoped->second, free))
            *scoped->first = share_replace(share_take(scoped->first), key, free, with);
    return e;
}

// share.rs:165-167
bool share_rebinds(struct binds binds, struct slice_list free) {
    EACH (name, free)
        if (binds_contains(binds, *name))
            return true;
    return false;
}

// share.rs:169-171
struct expr share_take(struct expr *e) {
    return REPLACE(e, (struct expr){EXPR_NONE});
}
