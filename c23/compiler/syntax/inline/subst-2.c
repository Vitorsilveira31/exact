// contract/syntax/src/inline/subst.rs
#include "../syntax.h"

static struct expr subst_callee_expr(const struct expr *e, struct subst_expr *s,
                                     struct slice_slice_map names);
static struct expr subst_callee_slice(const struct expr *e, struct subst_slice *s,
                                      struct slice_slice_map names);
static bool subst_stmt_occurs(const struct stmt *st, struct slice name);

// The name a renamed name `name` takes in `names`, or `name` itself.
static struct slice subst_rename(struct slice_slice_map names, struct slice name) {
    const struct slice *renamed = slice_slice_map_get(names, name);
    return renamed ? *renamed : name;
}

// The name a replacement gives, where it is a name or a plain identifier; otherwise `name`.
static struct slice replaced_name(struct subst_replacement_option replaced, struct slice name) {
    if (!replaced.some)
        return name;
    if (replaced.value.kind == SUBST_REPLACEMENT_NAME)
        return replaced.value.name;
    if (replaced.value.expr->kind == EXPR_IDENT)
        return replaced.value.expr->ident.name;
    return name;
}

static bool binds_contain(struct binds binds, struct slice name) {
    return slice_list_has(binds.names, name) || (binds.index.some && slice_equal(binds.index.value, name));
}

// Whether a statement of `stmts` mentions `name`.
static bool stmts_occur(struct stmt_list stmts, struct slice name) {
    EACH (st, stmts)
        if (subst_stmt_occurs(st, name))
            return true;
    return false;
}

// The `occurs` callback of `subst_expr_enter` over a statement list, given as a `struct stmt_list *`.
static bool stmts_occur_in(void *context, struct slice name) {
    return stmts_occur(*(struct stmt_list *)context, name);
}

// Whether a `match` arm mentions `name`, in its pattern's bindings or its body.
static bool arm_occurs(const struct stmt_match_arm *arm, struct slice name) {
    return slice_list_has(match_pattern_bindings(&arm->pattern), name) || stmts_occur(arm->body, name);
}

static bool arm_occurs_in(void *context, struct slice name) {
    return arm_occurs(context, name);
}

static struct slice rename_target(void *context, struct slice target) {
    struct subst_expr *s = context;
    struct slice_option lifted = subst_expr_resource_name(s, target);
    return lifted.some ? lifted.value : replaced_name(subst_expr_get(s, target), target);
}

// subst.rs:519-540
struct outcome_subject *subst_outcome_subject_expr(const struct outcome_subject *o, struct subst_expr *s) {
    struct slice_option lifted = subst_expr_resource_name(s, o->name);
    struct slice name = lifted.some ? lifted.value : replaced_name(subst_expr_get(s, o->name), o->name);
    struct expr *gate = nullptr;
    if (o->gate) {
        struct expr value = subst_expr_expr(o->gate, s);
        gate = BOX(value);
    }
    struct outcome_subject out = {name, o->is_mutation, gate};
    return BOX(out);
}

// subst.rs:519-540
struct outcome_subject *subst_outcome_subject_slice(const struct outcome_subject *o, struct subst_slice *s) {
    struct slice_option lifted = subst_slice_resource_name(s, o->name);
    struct slice name = lifted.some ? lifted.value : replaced_name(subst_slice_get(s, o->name), o->name);
    struct expr *gate = nullptr;
    if (o->gate) {
        struct expr value = subst_expr_slice(o->gate, s);
        gate = BOX(value);
    }
    struct outcome_subject out = {name, o->is_mutation, gate};
    return BOX(out);
}

// subst.rs:542-577
struct match_pattern_size_pair subst_pattern_expr(const struct match_pattern *pattern, struct subst_expr *s,
                                                  bool (*occurs_fn)(void *context, struct slice),
                                                  void *context) {
    struct match_pattern out = {.kind = pattern->kind};
    switch (pattern->kind) {
    case MATCH_PATTERN_VARIANT: {
        struct slice_list bindings = {};
        size_t entered = 0;
        EACH (b, pattern->variant.bindings) {
            if (slice_is(*b, "_")) {
                PUSH(&bindings, *b);
            } else {
                entered++;
                PUSH(&bindings, subst_expr_enter(s, *b, occurs_fn, context));
            }
        }
        out.variant.qualifier = pattern->variant.qualifier;
        out.variant.variant = pattern->variant.variant;
        out.variant.bindings = bindings;
        return (struct match_pattern_size_pair){out, entered};
    }
    case MATCH_PATTERN_STR_LITS:
        out.str_lits = slice_list_clone(pattern->str_lits);
        break;
    case MATCH_PATTERN_WILDCARD:
        break;
    }
    return (struct match_pattern_size_pair){out, 0};
}

// subst.rs:542-577
struct match_pattern_size_pair subst_pattern_slice(const struct match_pattern *pattern, struct subst_slice *s,
                                                   bool (*occurs_fn)(void *context, struct slice),
                                                   void *context) {
    struct match_pattern out = {.kind = pattern->kind};
    switch (pattern->kind) {
    case MATCH_PATTERN_VARIANT: {
        struct slice_list bindings = {};
        size_t entered = 0;
        EACH (b, pattern->variant.bindings) {
            if (slice_is(*b, "_")) {
                PUSH(&bindings, *b);
            } else {
                entered++;
                PUSH(&bindings, subst_slice_enter(s, *b, occurs_fn, context));
            }
        }
        out.variant.qualifier = pattern->variant.qualifier;
        out.variant.variant = pattern->variant.variant;
        out.variant.bindings = bindings;
        return (struct match_pattern_size_pair){out, entered};
    }
    case MATCH_PATTERN_STR_LITS:
        out.str_lits = slice_list_clone(pattern->str_lits);
        break;
    case MATCH_PATTERN_WILDCARD:
        break;
    }
    return (struct match_pattern_size_pair){out, 0};
}

// subst.rs:581-592
struct expr subst_command_arg_expr(const struct expr *arg, struct subst_expr *s,
                                   struct slice_slice_map names) {
    if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "then")) {
        struct expr callee = subst_callee_expr(arg->named_arg.value, s, names);
        return (struct expr){EXPR_NAMED_ARG,
                             .named_arg = {arg->named_arg.name, BOX(callee), arg->named_arg.span}};
    }
    return subst_expr_expr(arg, s);
}

// subst.rs:581-592
struct expr subst_command_arg_slice(const struct expr *arg, struct subst_slice *s,
                                    struct slice_slice_map names) {
    if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "then")) {
        struct expr callee = subst_callee_slice(arg->named_arg.value, s, names);
        return (struct expr){EXPR_NAMED_ARG,
                             .named_arg = {arg->named_arg.name, BOX(callee), arg->named_arg.span}};
    }
    return subst_expr_slice(arg, s);
}

// subst.rs:594-606
static struct expr subst_callee_expr(const struct expr *e, struct subst_expr *s,
                                     struct slice_slice_map names) {
    struct slice name;
    struct expr_list held = {};
    struct syntax_span span;
    switch (e->kind) {
    case EXPR_IDENT:
        name = e->ident.name;
        span = e->ident.span;
        break;
    case EXPR_CALL:
        name = e->call.name;
        held = e->call.args;
        span = e->call.span;
        break;
    default:
        return subst_expr_expr(e, s);
    }
    struct expr_list args = {};
    EACH (a, held)
        PUSH(&args, subst_expr_expr(a, s));
    return (struct expr){EXPR_CALL, .call = {subst_rename(names, name), args, span}};
}

// subst.rs:594-606
static struct expr subst_callee_slice(const struct expr *e, struct subst_slice *s,
                                      struct slice_slice_map names) {
    struct slice name;
    struct expr_list held = {};
    struct syntax_span span;
    switch (e->kind) {
    case EXPR_IDENT:
        name = e->ident.name;
        span = e->ident.span;
        break;
    case EXPR_CALL:
        name = e->call.name;
        held = e->call.args;
        span = e->call.span;
        break;
    default:
        return subst_expr_slice(e, s);
    }
    struct expr_list args = {};
    EACH (a, held)
        PUSH(&args, subst_expr_slice(a, s));
    return (struct expr){EXPR_CALL, .call = {subst_rename(names, name), args, span}};
}

// subst.rs:613-791
struct stmt_list subst_stmts(struct stmt_list stmts, struct subst_expr *s, struct slice_slice_map names) {
    struct stmt_list out = {};
    uint32_t lets = 0;
    for (uint32_t i = 0; i < stmts.count; i++) {
        struct stmt *st = &stmts.at[i];
        switch (st->kind) {
        case STMT_LET: {
            struct expr expr = subst_expr_expr(&st->let.expr, s);
            struct stmt_list rest = SUBLIST(stmts, i + 1, stmts.count);
            struct slice name = subst_expr_enter(s, st->let.name, stmts_occur_in, &rest);
            lets++;
            PUSH(&out, {STMT_LET, .let = {name, expr, st->let.span}});
            break;
        }
        case STMT_ASSIGN: {
            struct slice target = subst_rename(names, st->assign.target);
            struct expr expr = subst_expr_expr(&st->assign.expr, s);
            PUSH(&out, {STMT_ASSIGN, .assign = {target, expr, st->assign.span}});
            break;
        }
        case STMT_COMMAND: {
            struct expr_list args = {};
            EACH (a, st->command.args)
                PUSH(&args, subst_command_arg_expr(a, s, names));
            PUSH(&out, {STMT_COMMAND, .command = {st->command.name, args, st->command.span}});
            break;
        }
        case STMT_SEND: {
            struct expr_option key = {};
            if (st->send.key.some)
                key = (struct expr_option){true, subst_expr_expr(&st->send.key.value, s)};
            struct slice target = subst_rename(names, st->send.target);
            struct expr_list args = {};
            EACH (a, st->send.args)
                PUSH(&args, subst_expr_expr(a, s));
            PUSH(&out, {STMT_SEND, .send = {target, st->send.source, args, key, st->send.span}});
            break;
        }
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            PUSH(&out, stmt_rename_resource(st, rename_target, s));
            break;
        case STMT_IF: {
            struct expr cond = subst_expr_expr(&st->if_.cond, s);
            struct stmt_list then = subst_stmts(st->if_.then, s, names);
            struct stmt_list otherwise = subst_stmts(st->if_.otherwise, s, names);
            PUSH(&out, {STMT_IF, .if_ = {cond, then, otherwise, st->if_.span}});
            break;
        }
        case STMT_MATCH: {
            struct expr subject = subst_expr_expr(&st->match.subject, s);
            struct stmt_list none = subst_stmts(st->match.none, s, names);
            struct slice var =
                subst_expr_enter(s, st->match.some.first, stmts_occur_in, &st->match.some.second);
            struct stmt_list body = subst_stmts(st->match.some.second, s, names);
            subst_expr_leave(s);
            PUSH(&out, {STMT_MATCH, .match = {subject, {var, body}, none, st->match.span}});
            break;
        }
        case STMT_MATCH_ARMS: {
            struct expr subject = subst_expr_expr(&st->match_arms.subject, s);
            struct outcome_subject *outcome = nullptr;
            if (st->match_arms.outcome)
                outcome = subst_outcome_subject_expr(st->match_arms.outcome, s);
            struct stmt_match_arm_list arms = {};
            EACH (arm, st->match_arms.arms) {
                struct match_pattern_size_pair pattern =
                    subst_pattern_expr(&arm->pattern, s, arm_occurs_in, arm);
                struct stmt_list body = subst_stmts(arm->body, s, names);
                for (size_t k = 0; k < pattern.second; k++)
                    subst_expr_leave(s);
                struct stmt_match_arm new_arm = {pattern.first, body, arm->span};
                PUSH(&arms, new_arm);
            }
            PUSH(&out, {STMT_MATCH_ARMS, .match_arms = {subject, outcome, arms, st->match_arms.span}});
            break;
        }
        case STMT_CALL: {
            // The arguments, and the parameters' `let`s that bind them, are the caller's expressions.
            // The rest of the body is the callee's, closed over the caller's names (LLP 1089 D2).
            uint32_t params =
                st->call.args.count < st->call.body.count ? st->call.args.count : st->call.body.count;
            struct stmt_list inner = {};
            for (uint32_t j = 0; j < params; j++) {
                struct stmt *param = &st->call.body.at[j];
                if (param->kind == STMT_LET)
                    PUSH(&inner, {STMT_LET, .let = {param->let.name, subst_expr_expr(&param->let.expr, s),
                                                    param->let.span}});
                else
                    PUSH(&inner, stmt_clone(param));
            }
            struct stmt_list rest = SUBLIST(st->call.body, params, st->call.body.count);
            if (s->callee.some) {
                struct slice_expr_map map = s->callee.value;
                struct subst_expr deep = subst_expr_into_calls(
                    subst_expr_with_value_only(subst_expr_new(map, s->records), s->value_only), map);
                deep.resources = s->resources;
                deep.calls = s->calls;
                EXTEND(&inner, subst_stmts(rest, &deep, names));
            } else {
                EXTEND(&inner, stmt_list_clone(rest));
            }
            struct expr_list args = {};
            EACH (a, st->call.args)
                PUSH(&args, subst_expr_expr(a, s));
            PUSH(&out,
                 {STMT_CALL, .call = {subst_rename(names, st->call.action), args, inner, st->call.authored,
                                      st->call.curried, st->call.binding, st->call.span}});
            break;
        }
        }
    }
    for (uint32_t k = 0; k < lets; k++)
        subst_expr_leave(s);
    return out;
}

// subst.rs:795-807
void subst_free_names(const struct expr *e, struct slice_list *bound, struct slice_set *out) {
    if (e->kind == EXPR_IDENT || e->kind == EXPR_CALL) {
        struct slice n = e->kind == EXPR_IDENT ? e->ident.name : e->call.name;
        if (!slice_list_has(*bound, n))
            slice_set_add(out, n);
    }
    EACH (operand, expr_scoped_operands(e)) {
        uint32_t depth = bound->count;
        EACH (n, operand->second.names)
            PUSH(bound, *n);
        if (operand->second.index.some)
            PUSH(bound, operand->second.index.value);
        subst_free_names(operand->first, bound, out);
        bound->count = depth;
    }
}

// subst.rs:810-818
bool subst_occurs(const struct expr *e, struct slice name) {
    bool here = (e->kind == EXPR_IDENT && slice_equal(e->ident.name, name))
                || (e->kind == EXPR_CALL && slice_equal(e->call.name, name));
    if (here)
        return true;
    EACH (operand, expr_scoped_operands(e))
        if (binds_contain(operand->second, name) || subst_occurs(operand->first, name))
            return true;
    return false;
}

// subst.rs:820-869
static bool subst_stmt_occurs(const struct stmt *st, struct slice name) {
    switch (st->kind) {
    case STMT_LET:
        return slice_equal(st->let.name, name) || subst_occurs(&st->let.expr, name);
    case STMT_ASSIGN:
        return slice_equal(st->assign.target, name) || subst_occurs(&st->assign.expr, name);
    case STMT_COMMAND:
    case STMT_SEND: {
        const struct expr_list *args = st->kind == STMT_COMMAND ? &st->command.args : &st->send.args;
        EACH (a, *args)
            if (subst_occurs(a, name))
                return true;
        const struct expr *key = stmt_send_key(st);
        return key && subst_occurs(key, name);
    }
    case STMT_CALL:
        EACH (a, st->call.args)
            if (subst_occurs(a, name))
                return true;
        EACH (inner, st->call.body)
            if (subst_stmt_occurs(inner, name))
                return true;
        return false;
    case STMT_REFRESH:
    case STMT_MORE:
    case STMT_RETRY:
        return false;
    case STMT_IF:
        if (subst_occurs(&st->if_.cond, name))
            return true;
        EACH (then, st->if_.then)
            if (subst_stmt_occurs(then, name))
                return true;
        EACH (otherwise, st->if_.otherwise)
            if (subst_stmt_occurs(otherwise, name))
                return true;
        return false;
    case STMT_MATCH:
        if (slice_equal(st->match.some.first, name) || subst_occurs(&st->match.subject, name))
            return true;
        EACH (inner, st->match.some.second)
            if (subst_stmt_occurs(inner, name))
                return true;
        EACH (inner, st->match.none)
            if (subst_stmt_occurs(inner, name))
                return true;
        return false;
    case STMT_MATCH_ARMS:
        if (subst_occurs(&st->match_arms.subject, name))
            return true;
        if (st->match_arms.outcome && st->match_arms.outcome->gate
            && subst_occurs(st->match_arms.outcome->gate, name))
            return true;
        EACH (arm, st->match_arms.arms)
            if (arm_occurs(arm, name))
                return true;
        return false;
    }
    UNREACHABLE("subst_stmt_occurs: unknown statement");
}
