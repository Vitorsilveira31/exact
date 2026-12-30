// contract/syntax/src/inline/derives.rs
#include "../syntax.h"

typedef bool (*child_map)(void *context, const struct expr *e, struct expr *out, struct syntax_error *error);

// The arm closure of `freshen`: the pattern's bindings are renamed before the body is freshened.
static struct enum_match_arm freshen_arm(const struct enum_match_arm *arm, uint32_t *fresh) {
    struct slice_slice_map renamed = {};
    struct match_pattern pattern = match_pattern_clone(&arm->pattern);
    if (arm->pattern.kind == MATCH_PATTERN_VARIANT) {
        struct slice_list bindings = {};
        EACH (b, arm->pattern.variant.bindings) {
            if (slice_is(*b, "_")) {
                PUSH(&bindings, *b);
            } else {
                *fresh += 1;
                struct slice name = format("{}@b{}", *b, *fresh);
                slice_slice_map_put(&renamed, *b, name);
                PUSH(&bindings, name);
            }
        }
        pattern.variant.bindings = bindings;
    }
    struct expr body = derives_freshen(&arm->body, fresh);
    return (struct enum_match_arm){pattern, subst_renamed_locals(&body, renamed), arm->span};
}

static struct expr freshen_child(void *context, const struct expr *child) {
    return derives_freshen(child, context);
}

// derives.rs:752-846
struct expr derives_freshen(const struct expr *e, uint32_t *fresh) {
    switch (e->kind) {
    case EXPR_MATCH: {
        *fresh += 1;
        struct slice name = format("{}@b{}", e->match.var, *fresh);
        struct expr some = derives_freshen(e->match.some, fresh);
        struct slice_slice_map renamed = {};
        slice_slice_map_put(&renamed, e->match.var, name);
        some = subst_renamed_locals(&some, renamed);
        struct expr subject = derives_freshen(e->match.subject, fresh);
        struct expr none = derives_freshen(e->match.none, fresh);
        return (struct expr){EXPR_MATCH, .match = {BOX(subject), name, BOX(some), BOX(none), e->match.span}};
    }
    case EXPR_ENUM_MATCH: {
        struct expr subject = derives_freshen(e->enum_match.subject, fresh);
        struct outcome_subject *outcome = nullptr;
        if (e->enum_match.outcome) {
            const struct outcome_subject *o = e->enum_match.outcome;
            struct outcome_subject copy = {o->name, o->is_mutation};
            if (o->gate) {
                struct expr gate = derives_freshen(o->gate, fresh);
                copy.gate = BOX(gate);
            }
            outcome = BOX(copy);
        }
        struct enum_match_arm_list arms = {};
        EACH (arm, e->enum_match.arms)
            PUSH(&arms, freshen_arm(arm, fresh));
        return (struct expr){EXPR_ENUM_MATCH,
                             .enum_match = {BOX(subject), outcome, arms, e->enum_match.span}};
    }
    case EXPR_ARROW: {
        struct slice_slice_map renamed = {};
        struct slice_list params = {};
        EACH (p, e->arrow.params) {
            *fresh += 1;
            struct slice name = format("{}@b{}", *p, *fresh);
            slice_slice_map_put(&renamed, *p, name);
            PUSH(&params, name);
        }
        struct expr body = derives_freshen(e->arrow.body, fresh);
        struct expr *boxed = BOX(subst_renamed_locals(&body, renamed));
        return (struct expr){EXPR_ARROW, .arrow = {params, boxed, e->arrow.span}};
    }
    default:
        return derives_map_children(e, freshen_child, fresh);
    }
}

// derives.rs:850-858
void derives_dependencies(const struct expr *expr, struct slice_size_map indices, struct size_set *out) {
    if (expr->kind == EXPR_IDENT) {
        const size_t *i = slice_size_map_get(indices, expr->ident.name);
        if (i)
            size_set_add(out, *i);
    }
    EACH (operand, expr_operands(expr))
        derives_dependencies(*operand, indices, out);
}

// derives.rs:860-865
void derives_expr_reads(const struct expr *e, struct slice_set *out) {
    if (e->kind == EXPR_IDENT)
        slice_set_add(out, e->ident.name);
    else if (e->kind == EXPR_CALL)
        slice_set_add(out, e->call.name);
    EACH (operand, expr_operands(e))
        derives_expr_reads(*operand, out);
}

// The arguments of a command or send, then its local key.
static void reads_args(struct expr_list args, const struct expr *key, struct slice_set *out) {
    EACH (arg, args)
        derives_expr_reads(arg, out);
    if (key)
        derives_expr_reads(key, out);
}

// derives.rs:868-919
void derives_stmt_reads(struct stmt_list body, struct slice_set *out) {
    EACH (st, body) {
        switch (st->kind) {
        case STMT_LET:
            derives_expr_reads(&st->let.expr, out);
            break;
        case STMT_ASSIGN:
            derives_expr_reads(&st->assign.expr, out);
            break;
        case STMT_COMMAND:
            reads_args(st->command.args, stmt_send_key(st), out);
            break;
        case STMT_SEND:
            reads_args(st->send.args, stmt_send_key(st), out);
            break;
        case STMT_CALL:
            EACH (arg, st->call.args)
                derives_expr_reads(arg, out);
            derives_stmt_reads(st->call.body, out);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            derives_expr_reads(&st->if_.cond, out);
            derives_stmt_reads(st->if_.then, out);
            derives_stmt_reads(st->if_.otherwise, out);
            break;
        case STMT_MATCH:
            derives_expr_reads(&st->match.subject, out);
            derives_stmt_reads(st->match.some.second, out);
            derives_stmt_reads(st->match.none, out);
            break;
        case STMT_MATCH_ARMS:
            derives_expr_reads(&st->match_arms.subject, out);
            if (st->match_arms.outcome && st->match_arms.outcome->gate)
                derives_expr_reads(st->match_arms.outcome->gate, out);
            EACH (arm, st->match_arms.arms)
                derives_stmt_reads(arm->body, out);
            break;
        }
    }
}

// derives.rs:924-954
struct slice_set derives_read_outside_derives(const struct ast_component *c, struct slice_size_map indices) {
    struct slice_set out = {};
    EACH (node, ast_node_walk(c->view))
        EACH (e, ast_node_exprs(*node))
            derives_expr_reads(*e, &out);
    EACH (b, c->states)
        derives_expr_reads(&b->expr, &out);
    EACH (b, ast_component_provider_bindings(c))
        derives_expr_reads(&(*b)->expr, &out);
    EACH (a, c->actions)
        derives_stmt_reads(a->body, &out);
    EACH (task, c->tasks) {
        if (task->gate.some)
            derives_expr_reads(&task->gate.value, &out);
        if (task->key.some)
            derives_expr_reads(&task->key.value, &out);
        derives_expr_reads(&task->timer.first, &out);
    }
    EACH (r, c->resources)
        EACH (name, resource_decl_request_reads(r))
            if (slice_size_map_has(indices, *name))
                slice_set_add(&out, *name);
    return out;
}

// derives.rs:956-958
struct map_children_call {
    struct expr (*f)(void *context, const struct expr *);
    void *context;
};

static bool map_child_infallible(void *context, const struct expr *e, struct expr *out,
                                 struct syntax_error *error) {
    (void)error;
    const struct map_children_call *call = context;
    *out = call->f(call->context, e);
    return true;
}

struct expr derives_map_children(const struct expr *e, struct expr (*f)(void *context, const struct expr *),
                                 void *context) {
    struct map_children_call call = {f, context};
    struct expr out = {};
    if (!derives_try_map_children(e, map_child_infallible, &call, &out, nullptr))
        UNREACHABLE("an infallible child mapping refused");
    return out;
}

// Maps one child and boxes the result.
static bool map_boxed(child_map f, void *context, const struct expr *child, struct expr **out,
                      struct syntax_error *error) {
    struct expr value;
    TRY(f(context, child, &value, error));
    *out = BOX(value);
    return true;
}

// Maps each item in order, stopping at the first refusal.
static bool map_all(child_map f, void *context, struct expr_list items, struct expr_list *out,
                    struct syntax_error *error) {
    EACH (item, items) {
        struct expr value;
        TRY(f(context, item, &value, error));
        PUSH(out, value);
    }
    return true;
}

// derives.rs:960-1109
bool derives_try_map_children(const struct expr *e,
                              bool (*f)(void *context, const struct expr *, struct expr *out,
                                        struct syntax_error *error),
                              void *context, struct expr *out, struct syntax_error *error) {
    switch (e->kind) {
    case EXPR_SOME: {
        struct expr *value;
        TRY(map_boxed(f, context, e->some.value, &value, error));
        *out = (struct expr){EXPR_SOME, .some = {value, e->some.span}};
        return true;
    }
    case EXPR_UNARY: {
        struct expr *operand;
        TRY(map_boxed(f, context, e->unary.operand, &operand, error));
        *out = (struct expr){EXPR_UNARY, .unary = {e->unary.op, operand, e->unary.span}};
        return true;
    }
    case EXPR_MEMBER: {
        struct expr *base;
        TRY(map_boxed(f, context, e->member.base, &base, error));
        *out = (struct expr){EXPR_MEMBER, .member = {base, e->member.field, e->member.span}};
        return true;
    }
    case EXPR_RECORD_UPDATE: {
        struct expr *base;
        TRY(map_boxed(f, context, e->record_update.base, &base, error));
        struct expr_list fields = {};
        TRY(map_all(f, context, e->record_update.fields, &fields, error));
        *out = (struct expr){EXPR_RECORD_UPDATE, .record_update = {base, fields, e->record_update.span}};
        return true;
    }
    case EXPR_NAMED_ARG: {
        struct expr *value;
        TRY(map_boxed(f, context, e->named_arg.value, &value, error));
        *out = (struct expr){EXPR_NAMED_ARG, .named_arg = {e->named_arg.name, value, e->named_arg.span}};
        return true;
    }
    case EXPR_TYPED: {
        struct expr *value;
        TRY(map_boxed(f, context, e->typed.value, &value, error));
        *out = (struct expr){EXPR_TYPED, .typed = {value, type_expr_clone(&e->typed.type), e->typed.span}};
        return true;
    }
    case EXPR_PARSE_ID: {
        struct expr *value;
        TRY(map_boxed(f, context, e->parse_id.expr, &value, error));
        *out = (struct expr){EXPR_PARSE_ID,
                             .parse_id = {e->parse_id.entity, e->parse_id.carrier, value, e->parse_id.span}};
        return true;
    }
    case EXPR_ENUM_VARIANT: {
        struct expr_list args = {};
        TRY(map_all(f, context, e->enum_variant.args, &args, error));
        *out = (struct expr){
            EXPR_ENUM_VARIANT,
            .enum_variant = {e->enum_variant.enum_name, e->enum_variant.variant, args, e->enum_variant.span}};
        return true;
    }
    case EXPR_OUTCOME_IS: {
        struct expr *subject;
        TRY(map_boxed(f, context, e->outcome_is.subject, &subject, error));
        *out = (struct expr){EXPR_OUTCOME_IS,
                             .outcome_is = {subject, e->outcome_is.variant, e->outcome_is.span}};
        return true;
    }
    case EXPR_ENUM_MATCH: {
        struct expr *subject;
        TRY(map_boxed(f, context, e->enum_match.subject, &subject, error));
        struct outcome_subject *outcome = nullptr;
        const struct outcome_subject *source = e->enum_match.outcome;
        if (source) {
            struct outcome_subject copy = {source->name, source->is_mutation};
            if (source->gate)
                TRY(map_boxed(f, context, source->gate, &copy.gate, error));
            outcome = BOX(copy);
        }
        struct enum_match_arm_list arms = {};
        EACH (arm, e->enum_match.arms) {
            struct expr body;
            TRY(f(context, &arm->body, &body, error));
            PUSH(&arms, {match_pattern_clone(&arm->pattern), body, arm->span});
        }
        *out = (struct expr){EXPR_ENUM_MATCH, .enum_match = {subject, outcome, arms, e->enum_match.span}};
        return true;
    }
    case EXPR_BINARY: {
        struct expr *left;
        TRY(map_boxed(f, context, e->binary.left, &left, error));
        struct expr *right;
        TRY(map_boxed(f, context, e->binary.right, &right, error));
        *out = (struct expr){EXPR_BINARY, .binary = {e->binary.op, left, right, e->binary.span}};
        return true;
    }
    case EXPR_TERNARY: {
        struct expr *condition;
        TRY(map_boxed(f, context, e->ternary.condition, &condition, error));
        struct expr *yes;
        TRY(map_boxed(f, context, e->ternary.yes, &yes, error));
        struct expr *no;
        TRY(map_boxed(f, context, e->ternary.no, &no, error));
        *out = (struct expr){EXPR_TERNARY, .ternary = {condition, yes, no, e->ternary.span}};
        return true;
    }
    case EXPR_MATCH: {
        struct expr *subject;
        TRY(map_boxed(f, context, e->match.subject, &subject, error));
        struct expr *some;
        TRY(map_boxed(f, context, e->match.some, &some, error));
        struct expr *none;
        TRY(map_boxed(f, context, e->match.none, &none, error));
        *out = (struct expr){EXPR_MATCH, .match = {subject, e->match.var, some, none, e->match.span}};
        return true;
    }
    case EXPR_LET: {
        struct expr *value;
        TRY(map_boxed(f, context, e->let.value, &value, error));
        struct expr *body;
        TRY(map_boxed(f, context, e->let.body, &body, error));
        *out = (struct expr){EXPR_LET, .let = {e->let.name, value, body, e->let.span}};
        return true;
    }
    case EXPR_ARROW: {
        struct expr *body;
        TRY(map_boxed(f, context, e->arrow.body, &body, error));
        *out = (struct expr){EXPR_ARROW, .arrow = {slice_list_clone(e->arrow.params), body, e->arrow.span}};
        return true;
    }
    case EXPR_CALL: {
        struct expr_list args = {};
        TRY(map_all(f, context, e->call.args, &args, error));
        *out = (struct expr){EXPR_CALL, .call = {e->call.name, args, e->call.span}};
        return true;
    }
    case EXPR_LIST: {
        struct expr_list items = {};
        TRY(map_all(f, context, e->list.items, &items, error));
        *out = (struct expr){EXPR_LIST, .list = {items, e->list.span}};
        return true;
    }
    case EXPR_TEMPLATE: {
        struct template_part_list parts = {};
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR) {
                struct expr value;
                TRY(f(context, &part->expr, &value, error));
                PUSH(&parts, {TEMPLATE_PART_EXPR, .expr = value});
            } else {
                PUSH(&parts, {TEMPLATE_PART_TEXT, .text = part->text});
            }
        }
        *out = (struct expr){EXPR_TEMPLATE, .template = {parts, e->template.span}};
        return true;
    }
    default:
        *out = expr_clone(e);
        return true;
    }
}
