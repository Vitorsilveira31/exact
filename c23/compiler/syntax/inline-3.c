// contract/syntax/src/inline.rs
#include "syntax.h"

static struct expr inline_named_later(struct expr arg,
                                      struct slice_slice_expr_list_syntax_span_triple_map called);

// inline.rs:969-1087
bool inline_nodes(struct ast_node_list nodes, struct subst_expr *subst, struct ctx *ctx,
                  struct ast_node_list *out, struct syntax_error *error) {
    EACH (n, nodes) {
        bool is_site = n->kind != AST_NODE_USE && n->kind != AST_NODE_CHILDREN && n->kind != AST_NODE_SLOT
                       && n->kind != AST_NODE_EMPTY;
        if (is_site && ctx->site_depth >= 256) {
            ctx_refuse(ctx, TEXT("syntax-inline-depth"), TEXT("inlined views nest more than 256 sites deep"),
                       ast_node_span(n));
            continue;
        }
        if (ctx_too_many_sites(ctx))
            break;
        ctx->site_depth += is_site;
        ctx->sites += is_site;
        bool ok = true;
        switch (n->kind) {
        case AST_NODE_USE:
            if (ctx_retained(ctx, n->use.name, n->use.span, ctx->popover_child)
                && !(ast_node_has_local_id_calls(n->use.children) && ctx_parts_fill(ctx, n->use.name))
                && !ctx_lifts_state(ctx, n->use.children) && !ctx_shows(ctx, n->use.name, false))
                ok = vnext_inline_compiled_use(n->use.name, n->use.args, n->use.children, n->use.span, subst,
                                               ctx, out, error);
            else {
                struct ast_node_list shown = {};
                ok = use_node_inline_use(n, subst, ctx, &shown, error);
                EXTEND(out, shown);
            }
            break;
        case AST_NODE_CHILDREN:
            ok = vnext_inline_fill((struct slice_option){}, n->children.span, ctx, out, error);
            break;
        case AST_NODE_SLOT:
            ok = vnext_inline_fill(n->slot.name, n->slot.span, ctx, out, error);
            break;
        case AST_NODE_EMPTY:
            break;
        case AST_NODE_HOLE:
            PUSH(out, ((struct ast_node){.kind = AST_NODE_HOLE, .hole = n->hole}));
            break;
        case AST_NODE_LET:
            ok = vnext_inline_let(n->let.name, &n->let.value, n->let.body, n->let.span, subst, ctx, out,
                                  error);
            break;
        case AST_NODE_WITH_STYLE:
            ok = vnext_inline_with_style(n->with_style.attrs, n->with_style.body, n->with_style.span, subst,
                                         ctx, out, error);
            break;
        case AST_NODE_SECTION:
            ok = vnext_inline_section(n->section.name, n->section.attrs,
                                      n->section.when.some ? &n->section.when.value : nullptr,
                                      n->section.body, n->section.span, subst, ctx, out, error);
            break;
        case AST_NODE_ELEMENT:
            ok = vnext_inline_element(n->element.tag, n->element.positional, n->element.attrs,
                                      n->element.children, n->element.span, subst, ctx, out, error);
            break;
        case AST_NODE_WHEN:
            ok = arms_inline_when(&n->when.cond, n->when.then, n->when.otherwise, n->when.span, subst, ctx,
                                  out, error);
            break;
        case AST_NODE_EACH:
            ok = owned_inline_each(n, subst, ctx, out, error);
            break;
        case AST_NODE_MATCH:
            ok = inline_match(&n->match.subject, &n->match.some, n->match.none, n->match.span, subst, ctx,
                              out, error);
            break;
        case AST_NODE_MATCH_ARMS:
            ok = vnext_inline_match_arms(&n->match_arms.subject, n->match_arms.outcome, n->match_arms.arms,
                                         n->match_arms.span, subst, ctx, out, error);
            break;
        }
        ctx->site_depth -= is_site;
        if (!ok)
            return false;
    }
    return true;
}

static bool command_is(void *context, struct slice name, struct expr_list) {
    return slice_equal(name, *(const struct slice *)context);
}

// inline.rs:1090-1092
bool inline_commands(struct stmt_list body, struct slice name) {
    return inline_any_command(body, command_is, &name);
}

// A `NamedArg` whose name is `then`.
static bool then_arg(const struct expr *a) {
    return a->kind == EXPR_NAMED_ARG && slice_is(a->named_arg.name, "then");
}

// Whether `a` is `then=name` or `then=name(…)`.
static bool names_later(const struct expr *a, struct slice name) {
    if (!then_arg(a))
        return false;
    const struct expr *value = a->named_arg.value;
    return (value->kind == EXPR_IDENT && slice_equal(value->ident.name, name))
           || (value->kind == EXPR_CALL && slice_equal(value->call.name, name));
}

static bool names_action_test(void *context, struct slice name, struct expr_list args) {
    const struct slice *action = context;
    if (slice_equal(name, *action))
        return true;
    EACH (a, args) {
        if (names_later(a, *action))
            return true;
    }
    return false;
}

// inline.rs:1095-1101
bool inline_names_action(struct stmt_list body, struct slice name) {
    return inline_any_command(body, names_action_test, &name);
}

// inline.rs:1104-1116
bool inline_any_command(struct stmt_list body, bool (*test)(void *context, struct slice, struct expr_list),
                        void *context) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_COMMAND:
            if (test(context, s->command.name, s->command.args))
                return true;
            break;
        case STMT_IF:
            if (inline_any_command(s->if_.then, test, context)
                || inline_any_command(s->if_.otherwise, test, context))
                return true;
            break;
        case STMT_MATCH:
            if (inline_any_command(s->match.some.second, test, context)
                || inline_any_command(s->match.none, test, context))
                return true;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms) {
                if (inline_any_command(arm->body, test, context))
                    return true;
            }
            break;
        case STMT_CALL:
            if (inline_any_command(s->call.body, test, context))
                return true;
            break;
        default:
            break;
        }
    }
    return false;
}

static bool has_then_arg(void *, struct slice, struct expr_list args) {
    EACH (a, args) {
        if (then_arg(a))
            return true;
    }
    return false;
}

// inline.rs:1119-1122
bool inline_continues(struct stmt_list body) {
    return inline_any_command(body, has_then_arg, nullptr);
}

static struct expr capture_ident(const struct syntax_ast_param *p) {
    return (struct expr){.kind = EXPR_IDENT, .ident = {.name = p->name, .span = p->span}};
}

// The captured parameters as arguments, before `args`.
static struct expr_list captured_args(struct syntax_ast_param_ref_list own, struct expr_list args) {
    struct expr_list all = {};
    EACH (p, own) {
        PUSH(&all, capture_ident(*p));
    }
    EXTEND(&all, args);
    return all;
}

// The captured parameters as `let`s of `span`, before `body`.
static struct stmt_list captured_lets(struct syntax_ast_param_ref_list own, struct syntax_span span,
                                      struct stmt_list body) {
    struct stmt_list lets = {};
    EACH (p, own) {
        PUSH(&lets, ((struct stmt){.kind = STMT_LET,
                                   .let = {.name = (*p)->name, .expr = capture_ident(*p), .span = span}}));
    }
    EXTEND(&lets, body);
    return lets;
}

// inline.rs:1126-1180
void inline_bind_captures(struct stmt_list *body, struct slice_syntax_ast_param_ref_list_map captures) {
    EACH (s, *body) {
        switch (s->kind) {
        case STMT_IF:
            inline_bind_captures(&s->if_.then, captures);
            inline_bind_captures(&s->if_.otherwise, captures);
            break;
        case STMT_MATCH:
            inline_bind_captures(&s->match.some.second, captures);
            inline_bind_captures(&s->match.none, captures);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms) {
                inline_bind_captures(&arm->body, captures);
            }
            break;
        case STMT_COMMAND:
            EACH (arg, s->command.args) {
                if (arg->kind != EXPR_NAMED_ARG)
                    continue;
                struct expr *callee = arg->named_arg.value;
                if (callee->kind != EXPR_CALL)
                    continue;
                const struct syntax_ast_param_ref_list *own =
                    slice_syntax_ast_param_ref_list_map_get(captures, callee->call.name);
                if (own)
                    callee->call.args = captured_args(*own, callee->call.args);
            }
            break;
        case STMT_CALL: {
            inline_bind_captures(&s->call.body, captures);
            const struct syntax_ast_param_ref_list *own =
                slice_syntax_ast_param_ref_list_map_get(captures, s->call.action);
            if (own) {
                s->call.args = captured_args(*own, s->call.args);
                s->call.body = captured_lets(*own, s->call.span, s->call.body);
            }
            break;
        }
        default:
            break;
        }
    }
}

// inline.rs:1184-1201
// An action prop or injected action that a command names with `then=`, as a call of the action it
// stands for, its curried arguments first.
static struct expr inline_named_later(struct expr arg,
                                      struct slice_slice_expr_list_syntax_span_triple_map called) {
    if (arg.kind != EXPR_NAMED_ARG)
        return arg;
    struct expr *value = arg.named_arg.value;
    struct slice name;
    struct expr_list authored = {};
    if (value->kind == EXPR_IDENT) {
        name = value->ident.name;
    } else if (value->kind == EXPR_CALL) {
        name = value->call.name;
        authored = value->call.args;
    } else {
        return arg;
    }
    const struct slice_expr_list_syntax_span_triple *target =
        slice_is(arg.named_arg.name, "then") ? slice_slice_expr_list_syntax_span_triple_map_get(called, name)
                                             : nullptr;
    if (target) {
        struct expr_list held = expr_list_clone(target->second);
        EACH (a, authored) {
            PUSH(&held, expr_clone(a));
        }
        value = BOX(((struct expr){.kind = EXPR_CALL,
                                   .call = {.name = target->first, .args = held, .span = expr_span(value)}}));
    }
    return (struct expr){
        .kind = EXPR_NAMED_ARG,
        .named_arg = {.name = arg.named_arg.name, .value = value, .span = arg.named_arg.span}};
}

// The statement `s` with its calls of an action prop or injected action marked, as
// `inline_call_marked` does for each statement of a body.
static struct stmt inline_mark_stmt(struct stmt s,
                                    struct slice_slice_expr_list_syntax_span_triple_map called) {
    switch (s.kind) {
    case STMT_COMMAND: {
        const struct slice_expr_list_syntax_span_triple *target =
            slice_slice_expr_list_syntax_span_triple_map_get(called, s.command.name);
        if (target) {
            size_t authored = s.command.args.count;
            struct expr_list all = expr_list_clone(target->second);
            EXTEND(&all, s.command.args);
            return (struct stmt){.kind = STMT_CALL,
                                 .call = {
                                     .action = format("{}{}", CALLS_MARK, target->first),
                                     .args = all,
                                     .body = {},
                                     .authored = authored,
                                     .curried = 0,
                                     .binding = {.some = true, .value = target->third},
                                     .span = s.command.span,
                                 }};
        }
        struct expr_list named = {};
        EACH (a, s.command.args) {
            PUSH(&named, inline_named_later(*a, called));
        }
        s.command.args = named;
        return s;
    }
    case STMT_IF:
        s.if_.then = inline_call_marked(s.if_.then, called);
        s.if_.otherwise = inline_call_marked(s.if_.otherwise, called);
        return s;
    case STMT_MATCH:
        s.match.some.second = inline_call_marked(s.match.some.second, called);
        s.match.none = inline_call_marked(s.match.none, called);
        return s;
    case STMT_MATCH_ARMS:
        EACH (arm, s.match_arms.arms) {
            arm->body = inline_call_marked(arm->body, called);
        }
        return s;
    case STMT_CALL:
        s.call.body = inline_call_marked(s.call.body, called);
        return s;
    default:
        return s;
    }
}

// inline.rs:1206-1296
struct stmt_list inline_call_marked(struct stmt_list body,
                                    struct slice_slice_expr_list_syntax_span_triple_map called) {
    if (!called.count)
        return body;
    struct stmt_list out = {};
    EACH (s, body) {
        PUSH(&out, inline_mark_stmt(*s, called));
    }
    return out;
}
