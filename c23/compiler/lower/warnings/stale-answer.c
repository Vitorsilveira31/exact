// contract/lower/src/warnings/stale_answer.rs
#include "../lower.h"

enum : uint8_t { FAILED = 2 };
static const struct slice DECIDES_1[] = {TEXT("current"), TEXT("pending"), TEXT("failed"), TEXT("failure"),
                                         TEXT("includes")};
static const struct slice_list DECIDES = {(void *)DECIDES_1, 5, 0};

// Whether one of the file's sources has the name of `r`.
static bool stale_answer_declared(const struct ast_file *file, const struct resource_decl *r) {
    EACH (source, file->sources)
        if (slice_equal(source->name, r->source))
            return true;
    return false;
}

// Whether `e` reads what a person changes: one of its names is a turn of the answer.
static bool stale_answer_turned_expr(struct stale_answer_answer *self, const struct expr *e,
                                     struct slice_lower_stale_answer_value_pair_list scope) {
    struct slice_set names = stale_answer_answer_names(self, e, scope);
    EACH (name, names)
        if (slice_set_has(self->turns, *name))
            return true;
    return false;
}

// The first name that the arguments read and that changes with the question.
static bool stale_answer_argument(struct stale_answer_answer *answer, const struct resource_decl *of,
                                  size_t count, struct slice *out) {
    for (size_t i = 0; i < count; i++) {
        struct slice_set names = stale_answer_idents(&of->args.at[i]);
        EACH (name, names) {
            const struct expr **derive = slice_expr_ref_map_get(answer->derives, *name);
            bool turned = derive ? stale_answer_turned_expr(
                                       answer, *derive, (struct slice_lower_stale_answer_value_pair_list){})
                                 : slice_set_has(answer->turns, *name);
            if (turned) {
                *out = *name;
                return true;
            }
        }
    }
    return false;
}

// Whether the value of `e` changes: it contains an identifier.
static bool stale_answer_varies(const struct expr *e) {
    EACH (x, expr_walk(e))
        if ((*x)->kind == EXPR_IDENT)
            return true;
    return false;
}

static void stale_answer_picked_visit(void *context, const struct stmt *s,
                                      struct slice_lower_stale_answer_value_pair_list scope) {
    (void)scope;
    struct slice_set *picked = context;
    if (s->kind == STMT_ASSIGN && stale_answer_varies(&s->assign.expr))
        slice_set_add(picked, s->assign.target);
}

static struct lower_stale_answer_value stale_answer_no_value(
    void *context, const struct stmt *s, struct slice_lower_stale_answer_value_pair_list scope) {
    (void)context;
    (void)s;
    (void)scope;
    return (struct lower_stale_answer_value){};
}

// Binds the names of `binds`, in order and then the index, each with a copy of `value`.
static void stale_answer_bind(struct slice_lower_stale_answer_value_pair_list *scope, struct binds binds,
                              const struct lower_stale_answer_value *value) {
    EACH (name, binds.names)
        PUSH(scope,
             ((struct slice_lower_stale_answer_value_pair){*name, lower_stale_answer_value_clone(value)}));
    if (binds.index.some)
        PUSH(scope, ((struct slice_lower_stale_answer_value_pair){binds.index.value,
                                                                  lower_stale_answer_value_clone(value)}));
}

static struct lower_stale_answer_value stale_answer_body_of(
    void *context, const struct stmt *s, struct slice_lower_stale_answer_value_pair_list scope) {
    struct stale_answer_answer *self = context;
    switch (s->kind) {
    case STMT_LET:
        return stale_answer_answer_value(self, &s->let.expr, scope);
    case STMT_IF:
        return stale_answer_answer_value(self, &s->if_.cond, scope);
    case STMT_MATCH:
        return stale_answer_answer_value(self, &s->match.subject, scope);
    case STMT_MATCH_ARMS:
        return stale_answer_answer_matched(self, &s->match_arms.subject, s->match_arms.outcome, scope);
    default:
        return (struct lower_stale_answer_value){};
    }
}

// The read of a name that goes through `via`: the name's span, its text and the row flag of `read`.
static struct syntax_span_slice_bool_triple_option stale_answer_through(
    struct syntax_span_slice_bool_triple_option read, struct syntax_span span, struct slice via) {
    if (!read.some)
        return (struct syntax_span_slice_bool_triple_option){};
    return (struct syntax_span_slice_bool_triple_option){true, {span, via, read.value.third}};
}

static bool stale_answer_any_other(struct slice_set a, struct slice_set b, struct slice name) {
    EACH (n, a)
        if (!slice_equal(*n, name))
            return true;
    EACH (n, b)
        if (!slice_equal(*n, name))
            return true;
    return false;
}

// The tests that `e`, inside `within`, makes on the answer.
static uint8_t stale_answer_test(struct stale_answer_answer *self, const struct expr *within,
                                 const struct expr *e,
                                 struct slice_lower_stale_answer_value_pair_list scope) {
    switch (e->kind) {
    case EXPR_IDENT: {
        const struct lower_stale_answer_value *value = stale_answer_local(scope, e->ident.name);
        return value ? value->tests : 0;
    }
    case EXPR_CALL:
        if (!e->call.args.count || !stale_answer_answer_is(self, &e->call.args.at[0]))
            return 0;
        if (slice_is(e->call.name, "current"))
            return CURRENT;
        if (slice_is(e->call.name, "pending"))
            return STALE_ANSWER_PENDING;
        if (slice_in(e->call.name, "failed", "failure"))
            return FAILED;
        return 0;
    case EXPR_ENUM_MATCH:
        if (e->enum_match.outcome && slice_equal(e->enum_match.outcome->name, self->of->name))
            return CURRENT;
        return 0;
    case EXPR_BINARY: {
        if (e->binary.op != BIN_OP_EQ && e->binary.op != BIN_OP_NE)
            return 0;
        struct slice_set a = stale_answer_answer_names(self, e->binary.left, scope);
        struct slice_set b = stale_answer_answer_names(self, e->binary.right, scope);
        bool compared = a.count && b.count && stale_answer_any_other(a, b, self->of->name);
        // `rows.find(r => r.id == id)` compares a name that the answer binds.
        bool tested =
            compared && slice_set_has(stale_answer_answer_names(self, within, scope), self->of->name);
        return tested ? CURRENT : 0;
    }
    default:
        return 0;
    }
}

// What an action assigns to a field's edit: whether it writes what a changing answer reads.
struct stale_answer_field_ctx {
    struct stale_answer_answer *self;
    bool asks;
};

static void stale_answer_field_visit(void *context, const struct stmt *s,
                                     struct slice_lower_stale_answer_value_pair_list scope) {
    struct stale_answer_field_ctx *ctx = context;
    if (s->kind == STMT_ASSIGN && stale_answer_turned_expr(ctx->self, &s->assign.expr, scope))
        ctx->asks = true;
}

struct stale_answer_action_ctx {
    struct stale_answer_answer *self;
    struct slice name;
    const struct task *task;
    struct u8_syntax_span_slice_triple_list *found;
};

static void stale_answer_action_visit(void *context, const struct stmt *s,
                                      struct slice_lower_stale_answer_value_pair_list scope) {
    struct stale_answer_action_ctx *ctx = context;
    struct stale_answer_answer *self = ctx->self;
    struct syntax_span_slice_bool_triple_option read = {};
    const char *verb;
    if (s->kind == STMT_SEND && stale_answer_answer_turned(self, s->send.args, scope)) {
        verb = "sends";
        EACH (arg, s->send.args) {
            read = stale_answer_answer_read(self, arg, scope);
            if (read.some)
                break;
        }
    } else if (s->kind == STMT_ASSIGN && ctx->task) {
        verb = "writes";
        read = stale_answer_answer_read(self, &s->assign.expr, scope);
    } else {
        return;
    }
    if (!read.some)
        return;
    struct slice action = launch_authored(ctx->name);
    struct slice current = stale_answer_answer_current(self);
    struct slice remedy;
    if (ctx->task)
        remedy = format("add `{}` to the `when` of `task {}`", current, launch_authored(ctx->task->name));
    else
        remedy = format("put this under `if {}:`", current);
    struct slice harm =
        format("`{}` then {} the earlier answer{}: {}", action, verb, read.value.second, remedy);
    PUSH(ctx->found, ((struct u8_syntax_span_slice_triple){0, read.value.first, harm}));
}

// The sites of `tasks`, in order.
static void stale_answer_task_sites(
    struct stale_answer_answer *self, struct task_list tasks,
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list *sites) {
    EACH (task, tasks) {
        auto site = stale_answer_answer_task(self, task);
        if (site.some)
            PUSH(sites, site.value);
    }
}

// stale_answer.rs:65-118
void stale_answer_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_file *file = checked->file;
    const struct ast_component *root = &checked->expanded.root;
    struct slice_set picked = stale_answer_picked(root, file);
    struct syntax_span_set said = {};
    struct slice_expr_ref_map derives = {};
    EACH (derive, root->derives)
        slice_expr_ref_map_put(&derives, derive->name, &derive->expr);
    // A list's requests and a page sequence start again for new arguments.
    EACH (of, root->resources) {
        if (!stale_answer_declared(file, of) || of->each.some || of->pages.some)
            continue;
        struct stale_answer_answer answer = {.root = root, .file = file, .derives = derives, .of = of};
        size_t count = of->identity.some ? of->identity.value : of->args.count;
        for (size_t i = 0; i < count; i++) {
            struct slice_set names = stale_answer_answer_names(
                &answer, &of->args.at[i], (struct slice_lower_stale_answer_value_pair_list){});
            EACH (name, names)
                slice_set_add(&answer.turns, *name);
        }
        struct slice_set kept = {};
        EACH (name, answer.turns)
            if (slice_set_has(picked, *name))
                slice_set_add(&kept, *name);
        answer.turns = kept;
        struct slice argument = {};
        if (!stale_answer_argument(&answer, of, count, &argument))
            continue;
        struct slice_lower_stale_answer_value_pair_list scope = {};
        struct
            slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair
                view = {};
        stale_answer_answer_view(&answer, root->view, &scope, &view);
        stale_answer_task_sites(&answer, root->tasks, &view.first);
        stale_answer_task_sites(&answer, checked->expanded.framed_tasks, &view.first);
        EACH (site, view.first)
            stale_answer_answer_action(&answer, site, &view.second);
        EACH (r, root->resources)
            if (stale_answer_declared(file, r))
                stale_answer_answer_request(&answer, r, &view.second);
        // The worst use comes first; of equal worst, the first found.
        bool any = false;
        struct u8_syntax_span_slice_triple worst = {};
        EACH (f, view.second)
            if (!any || f->first < worst.first) {
                worst = *f;
                any = true;
            }
        if (!any || !syntax_span_set_add(&said, of->span))
            continue;
        struct slice name = launch_authored(of->name);
        struct slice argument_name = launch_authored(argument);
        PUSH(out,
             ((struct lower_error){
                 TEXT("lower-stale-answer"),
                 format(
                     "when `{}` changes, `{}` still reads the answer for the earlier `{}` until the new one "
                     "arrives, and for good if that request fails. {}",
                     argument_name, name, argument_name, worst.third),
                 worst.second}));
    }
}

// stale_answer.rs:122-138
struct slice_set stale_answer_picked(const struct ast_component *root, const struct ast_file *file) {
    struct slice_set picked = {};
    if (file->routes.some)
        slice_set_add(&picked, file->routes.value.slot);
    struct slice_set handlers = {};
    EACH (node, ast_node_walk(root->view))
        EACH (e, ast_node_exprs(*node)) {
            auto name = stale_answer_called(*e);
            if (name.some)
                slice_set_add(&handlers, name.value);
        }
    EACH (action, root->actions) {
        if (!slice_set_has(handlers, action->name))
            continue;
        struct slice_lower_stale_answer_value_pair_list locals = {};
        clock_visit_statements_lower_stale_answer_value(action->body, &locals, stale_answer_no_value, nullptr,
                                                        stale_answer_picked_visit, &picked);
    }
    return picked;
}

// stale_answer.rs:141-146
struct slice_option stale_answer_called(const struct expr *handler) {
    switch (handler->kind) {
    case EXPR_IDENT:
        return (struct slice_option){true, handler->ident.name};
    case EXPR_CALL:
        return (struct slice_option){true, handler->call.name};
    default:
        return (struct slice_option){};
    }
}

// stale_answer.rs:148-150
const struct expr *stale_answer_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return &attr->value;
    return nullptr;
}

// stale_answer.rs:152-154
const struct lower_stale_answer_value *stale_answer_local(
    struct slice_lower_stale_answer_value_pair_list scope, struct slice name) {
    for (uint32_t i = scope.count; i-- > 0;)
        if (slice_equal(scope.at[i].first, name))
            return &scope.at[i].second;
    return nullptr;
}

// stale_answer.rs:157-163
struct slice_lower_stale_answer_value_pair_list stale_answer_under(
    struct slice_lower_stale_answer_value_pair_list scope, uint8_t tests) {
    struct slice_lower_stale_answer_value_pair_list out =
        slice_lower_stale_answer_value_pair_list_clone(scope);
    struct lower_stale_answer_value value = {.tests = tests};
    PUSH(&out, ((struct slice_lower_stale_answer_value_pair){(struct slice){}, value}));
    return out;
}

// stale_answer.rs:165-168
uint8_t stale_answer_around(struct slice_lower_stale_answer_value_pair_list scope) {
    uint8_t all = 0;
    EACH (entry, scope)
        if (!entry->first.length)
            all |= entry->second.tests;
    return all;
}

// stale_answer.rs:170-174
struct slice_set stale_answer_idents(const struct expr *e) {
    struct slice_set bound = {};
    struct slice_set idents = {};
    routes_collect_expr_idents(e, &bound, &idents);
    return idents;
}

// stale_answer.rs:178-189
struct expr_ref_list stale_answer_answer_reach(struct stale_answer_answer *self, const struct expr *e) {
    struct expr_ref_list reach = {};
    PUSH(&reach, e);
    for (uint32_t at = 0; at < reach.count; at++) {
        struct slice_set names = stale_answer_idents(reach.at[at]);
        EACH (name, names) {
            const struct expr **derive = slice_expr_ref_map_get(self->derives, *name);
            if (!derive)
                continue;
            bool seen = false;
            for (uint32_t i = 0; i < reach.count; i++)
                if (reach.at[i] == *derive)
                    seen = true;
            if (!seen)
                PUSH(&reach, *derive);
        }
    }
    return reach;
}

// stale_answer.rs:193-201
struct slice_set stale_answer_answer_names(struct stale_answer_answer *self, const struct expr *e,
                                           struct slice_lower_stale_answer_value_pair_list scope) {
    struct slice_set names = {};
    struct expr_ref_list reach = stale_answer_answer_reach(self, e);
    EACH (within, reach) {
        struct slice_set read = stale_answer_idents(*within);
        EACH (name, read) {
            const struct lower_stale_answer_value *value = stale_answer_local(scope, *name);
            if (value) {
                EACH (n, value->names)
                    slice_set_add(&names, *n);
            } else if (!slice_expr_ref_map_has(self->derives, *name)) {
                slice_set_add(&names, *name);
            }
        }
    }
    return names;
}

// stale_answer.rs:203-205
bool stale_answer_answer_is(struct stale_answer_answer *self, const struct expr *e) {
    return e->kind == EXPR_IDENT && slice_equal(e->ident.name, self->of->name);
}

// stale_answer.rs:208-237
uint8_t stale_answer_answer_tests(struct stale_answer_answer *self, const struct expr *e,
                                  struct slice_lower_stale_answer_value_pair_list scope) {
    uint8_t tests = 0;
    struct expr_ref_list reach = stale_answer_answer_reach(self, e);
    EACH (within, reach)
        EACH (inner, expr_walk(*within))
            tests |= stale_answer_test(self, *within, *inner, scope);
    return tests;
}

// stale_answer.rs:241-283
struct syntax_span_slice_bool_triple_option stale_answer_answer_read(
    struct stale_answer_answer *self, const struct expr *e,
    struct slice_lower_stale_answer_value_pair_list scope) {
    const uint8_t tests = stale_answer_around(scope);
    if (tests == CURRENT)
        return (struct syntax_span_slice_bool_triple_option){};
    switch (e->kind) {
    case EXPR_IDENT: {
        struct slice via = format(" (through `{}`)", launch_authored(e->ident.name));
        const struct lower_stale_answer_value *value = stale_answer_local(scope, e->ident.name);
        if (value)
            return stale_answer_through(value->read, e->ident.span, via);
        if (stale_answer_answer_is(self, e))
            return (struct syntax_span_slice_bool_triple_option){true,
                                                                 {e->ident.span, (struct slice){}, false}};
        const struct expr **derive = slice_expr_ref_map_get(self->derives, e->ident.name);
        if (!derive)
            return (struct syntax_span_slice_bool_triple_option){};
        struct slice_u8_pair key = {e->ident.name, tests};
        struct syntax_span_slice_bool_triple_option *known =
            slice_u8_pair_syntax_span_slice_bool_triple_option_map_get(self->read, key);
        if (known)
            return stale_answer_through(*known, e->ident.span, via);
        slice_u8_pair_syntax_span_slice_bool_triple_option_map_put(
            &self->read, key, (struct syntax_span_slice_bool_triple_option){});
        struct syntax_span_slice_bool_triple_option read = stale_answer_answer_read(
            self, *derive, stale_answer_under((struct slice_lower_stale_answer_value_pair_list){}, tests));
        slice_u8_pair_syntax_span_slice_bool_triple_option_map_put(&self->read, key, read);
        return stale_answer_through(read, e->ident.span, via);
    }
    case EXPR_MEMBER:
        if (slice_is(e->member.field, "length"))
            return (struct syntax_span_slice_bool_triple_option){};
        break;
    case EXPR_BINARY:
        if (e->binary.op != BIN_OP_ADD && e->binary.op != BIN_OP_SUB && e->binary.op != BIN_OP_MUL)
            return (struct syntax_span_slice_bool_triple_option){};
        break;
    case EXPR_TERNARY: {
        struct slice_lower_stale_answer_value_pair_list within =
            stale_answer_under(scope, stale_answer_answer_tests(self, e->ternary.condition, scope));
        struct syntax_span_slice_bool_triple_option read =
            stale_answer_answer_read(self, e->ternary.yes, within);
        if (read.some)
            return read;
        return stale_answer_answer_read(self, e->ternary.no, within);
    }
    case EXPR_MATCH:
    case EXPR_ENUM_MATCH: {
        const struct expr *subject = e->kind == EXPR_MATCH ? e->match.subject : e->enum_match.subject;
        struct lower_stale_answer_value value = stale_answer_answer_value(self, subject, scope);
        uint8_t arms_tests = value.tests | (stale_answer_answer_tests(self, e, scope) & CURRENT);
        struct slice_lower_stale_answer_value_pair_list within = stale_answer_under(scope, arms_tests);
        struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
        for (uint32_t i = 1; i < operands.count; i++) {
            struct slice_lower_stale_answer_value_pair_list arm =
                slice_lower_stale_answer_value_pair_list_clone(within);
            stale_answer_bind(&arm, operands.at[i].second, &value);
            struct syntax_span_slice_bool_triple_option read =
                stale_answer_answer_read(self, operands.at[i].first, arm);
            if (read.some)
                return read;
        }
        return (struct syntax_span_slice_bool_triple_option){};
    }
    case EXPR_CALL:
        if (slice_list_has(DECIDES, e->call.name))
            return (struct syntax_span_slice_bool_triple_option){};
        break;
    default:
        break;
    }
    EACH (operand, expr_operands(e)) {
        struct syntax_span_slice_bool_triple_option read = stale_answer_answer_read(self, *operand, scope);
        if (read.some)
            return read;
    }
    return (struct syntax_span_slice_bool_triple_option){};
}

// stale_answer.rs:285-292
struct lower_stale_answer_value stale_answer_answer_value(
    struct stale_answer_answer *self, const struct expr *e,
    struct slice_lower_stale_answer_value_pair_list scope) {
    struct lower_stale_answer_value value = {};
    value.names = stale_answer_answer_names(self, e, scope);
    value.tests = stale_answer_answer_tests(self, e, scope);
    value.read = stale_answer_answer_read(self, e, scope);
    struct slice_option name = stale_answer_called(e);
    if (name.some)
        value.action = (struct slice_option){true, stale_answer_answer_started(self, name.value, scope)};
    return value;
}

// stale_answer.rs:295-300
struct lower_stale_answer_value stale_answer_answer_matched(
    struct stale_answer_answer *self, const struct expr *e, struct outcome_subject *of,
    struct slice_lower_stale_answer_value_pair_list scope) {
    struct lower_stale_answer_value value = stale_answer_answer_value(self, e, scope);
    bool of_answer = of && slice_equal(of->name, self->of->name);
    if (of_answer)
        value.tests |= CURRENT;
    return value;
}

// stale_answer.rs:303-306
struct slice stale_answer_answer_started(struct stale_answer_answer *self, struct slice name,
                                         struct slice_lower_stale_answer_value_pair_list scope) {
    (void)self;
    const struct lower_stale_answer_value *value = stale_answer_local(scope, name);
    if (value && value->action.some)
        return value->action.value;
    return name;
}

// stale_answer.rs:309-311
bool stale_answer_answer_turned(struct stale_answer_answer *self, struct expr_list values,
                                struct slice_lower_stale_answer_value_pair_list scope) {
    EACH (value, values)
        if (stale_answer_turned_expr(self, value, scope))
            return true;
    return false;
}

// stale_answer.rs:313-329
void stale_answer_answer_body(struct stale_answer_answer *self, struct slice action,
                              struct slice_lower_stale_answer_value_pair_list scope,
                              void (*visit)(void *context, const struct stmt *,
                                            struct slice_lower_stale_answer_value_pair_list),
                              void *context) {
    EACH (declared, self->root->actions) {
        if (!slice_equal(declared->name, action))
            continue;
        struct slice_lower_stale_answer_value_pair_list locals =
            slice_lower_stale_answer_value_pair_list_clone(scope);
        EACH (param, declared->params)
            PUSH(&locals, ((struct slice_lower_stale_answer_value_pair){
                              param->name, (struct lower_stale_answer_value){}}));
        clock_visit_statements_lower_stale_answer_value(declared->body, &locals, stale_answer_body_of, self,
                                                        visit, context);
    }
}

// stale_answer.rs:331-333
struct slice stale_answer_answer_current(struct stale_answer_answer *self) {
    return format("current({})", launch_authored(self->of->name));
}

// stale_answer.rs:336-348
void stale_answer_answer_request(struct stale_answer_answer *self, const struct resource_decl *r,
                                 struct u8_syntax_span_slice_triple_list *found) {
    uint8_t tests = r->gate.some
                        ? stale_answer_answer_tests(self, &r->gate.value,
                                                    (struct slice_lower_stale_answer_value_pair_list){})
                        : 0;
    struct slice_lower_stale_answer_value_pair_list scope =
        stale_answer_under((struct slice_lower_stale_answer_value_pair_list){}, tests);
    struct syntax_span_slice_bool_triple_option read = {};
    EACH (arg, r->args) {
        read = stale_answer_answer_read(self, arg, scope);
        if (read.some)
            break;
    }
    if (!read.some || slice_equal(r->name, self->of->name))
        return;
    struct slice name = launch_authored(r->name);
    struct slice current = stale_answer_answer_current(self);
    struct slice harm = format("`{}` is then asked with the earlier answer{}: add `{}` to its `when`", name,
                               read.value.second, current);
    PUSH(found, ((struct u8_syntax_span_slice_triple){2, read.value.first, harm}));
}

// stale_answer.rs:351-404
void stale_answer_answer_view(
    struct stale_answer_answer *self, struct ast_node_list nodes,
    struct slice_lower_stale_answer_value_pair_list *scope,
    struct
    slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair
        *out) {
    EACH (node, nodes) {
        const uint32_t depth = scope->count;
        struct lower_stale_answer_value value = {};
        switch (node->kind) {
        case AST_NODE_WHEN:
            value = stale_answer_answer_value(self, &node->when.cond, *scope);
            break;
        case AST_NODE_MATCH:
            value = stale_answer_answer_value(self, &node->match.subject, *scope);
            break;
        case AST_NODE_EACH:
            value = stale_answer_answer_value(self, &node->each.list, *scope);
            break;
        case AST_NODE_LET:
            value = stale_answer_answer_value(self, &node->let.value, *scope);
            break;
        case AST_NODE_MATCH_ARMS:
            value = stale_answer_answer_matched(self, &node->match_arms.subject, node->match_arms.outcome,
                                                *scope);
            break;
        default:
            break;
        }
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct ast_attr_list attrs = node->element.attrs;
            const struct expr *shut[] = {stale_answer_attr(attrs, TEXT("disabled")),
                                         stale_answer_attr(attrs, TEXT("readonly")),
                                         stale_answer_attr(attrs, TEXT("inert"))};
            value.tests = 0;
            for (size_t k = 0; k < 3; k++)
                if (shut[k])
                    value.tests |= stale_answer_answer_tests(self, shut[k], *scope);
            struct slice_lower_stale_answer_value_pair_list within = stale_answer_under(*scope, value.tests);
            stale_answer_answer_field(self, node->element.tag, attrs, within, &out->second);
            struct slice_lower_stale_answer_value_pair_list tests = stale_answer_under(
                (struct slice_lower_stale_answer_value_pair_list){}, stale_answer_around(within));
            EACH (attr, attrs) {
                struct slice_option name = stale_answer_called(&attr->value);
                if (!name.some)
                    continue;
                struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple site = {
                    stale_answer_answer_started(self, name.value, *scope),
                    slice_lower_stale_answer_value_pair_list_clone(tests), nullptr};
                PUSH(&out->first, site);
            }
            break;
        }
        // A component that lowering keeps whole holds its own view.
        case AST_NODE_USE:
            EACH (component, self->file->components)
                if (slice_equal(component->name, node->use.name)) {
                    struct slice_lower_stale_answer_value_pair_list inner = stale_answer_under(
                        (struct slice_lower_stale_answer_value_pair_list){}, stale_answer_around(*scope));
                    EACH (arg, node->use.args) {
                        struct lower_stale_answer_value argument =
                            stale_answer_answer_value(self, &arg->value, *scope);
                        PUSH(&inner, ((struct slice_lower_stale_answer_value_pair){arg->name, argument}));
                    }
                    EACH (derive, component->derives) {
                        struct lower_stale_answer_value derived =
                            stale_answer_answer_value(self, &derive->expr, inner);
                        PUSH(&inner, ((struct slice_lower_stale_answer_value_pair){derive->name, derived}));
                    }
                    stale_answer_answer_view(self, component->view, &inner, out);
                }
            break;
        case AST_NODE_EACH:
            value.names = (struct slice_set){};
            if (value.read.some)
                value.read.value.third = true;
            break;
        default:
            break;
        }
        EACH (child, ast_node_scoped_child_lists(node)) {
            PUSH(scope, ((struct slice_lower_stale_answer_value_pair){
                            (struct slice){}, lower_stale_answer_value_clone(&value)}));
            stale_answer_bind(scope, child->second, &value);
            stale_answer_answer_view(self, child->first, scope, out);
            scope->count = depth;
        }
    }
}

// stale_answer.rs:406-427
void stale_answer_answer_field(struct stale_answer_answer *self, struct slice tag, struct ast_attr_list attrs,
                               struct slice_lower_stale_answer_value_pair_list scope,
                               struct u8_syntax_span_slice_triple_list *found) {
    const struct expr *input = stale_answer_attr(attrs, TEXT("input"));
    const struct expr *edit_expr = input ? input : stale_answer_attr(attrs, TEXT("change"));
    struct slice_option edit = edit_expr ? stale_answer_called(edit_expr) : (struct slice_option){};
    bool editable =
        slice_is(tag, "textarea") || (slice_is(tag, "input") && !stale_answer_attr(attrs, TEXT("type")));
    if (!editable)
        edit = (struct slice_option){};
    const struct expr *value_expr = stale_answer_attr(attrs, TEXT("value"));
    struct syntax_span_slice_bool_triple_option read = value_expr
                                                           ? stale_answer_answer_read(self, value_expr, scope)
                                                           : (struct syntax_span_slice_bool_triple_option){};
    if (!edit.some || !read.some)
        return;
    // A row's field edits that row, unless its action also reads what the question was.
    struct stale_answer_field_ctx ctx = {self, !read.value.third};
    stale_answer_answer_body(self, stale_answer_answer_started(self, edit.value, scope),
                             (struct slice_lower_stale_answer_value_pair_list){}, stale_answer_field_visit,
                             &ctx);
    if (!ctx.asks)
        return;
    struct slice current = stale_answer_answer_current(self);
    struct slice harm = format(
        "This field then offers the earlier answer{} for editing: make it `readonly` while `{}` is false",
        read.value.second, current);
    PUSH(found, ((struct u8_syntax_span_slice_triple){1, read.value.first, harm}));
}

// stale_answer.rs:430-438
struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option stale_answer_answer_task(
    struct stale_answer_answer *self, const struct task *task) {
    struct slice_lower_stale_answer_value_pair_list none = {};
    // A key that reads the answer runs the task again for the new one.
    if (!task->gate.some && task->key.some) {
        struct slice_set keys = stale_answer_answer_names(self, &task->key.value, none);
        if (slice_set_has(keys, self->of->name))
            return (struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option){};
    }
    uint8_t tests = 0;
    if (task->gate.some)
        tests |= stale_answer_answer_tests(self, &task->gate.value, none);
    if (task->key.some)
        tests |= stale_answer_answer_tests(self, &task->key.value, none);
    return (struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option){
        true, {task->timer.second, stale_answer_under(none, tests), task}};
}

// stale_answer.rs:442-463
void stale_answer_answer_action(
    struct stale_answer_answer *self,
    const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *arg1,
    struct u8_syntax_span_slice_triple_list *found) {
    struct stale_answer_action_ctx ctx = {self, arg1->first, arg1->third, found};
    stale_answer_answer_body(self, arg1->first, arg1->second, stale_answer_action_visit, &ctx);
}
