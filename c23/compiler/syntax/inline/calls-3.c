// contract/syntax/src/inline/calls.rs
#include "../syntax.h"

static struct slice_option calls_cx_nested_repeat(const struct calls_cx *self, size_t root, size_t total,
                                                  struct slice unit,
                                                  size_t (*per_call)(void *context, size_t), void *context);
static void calls_cx_rename_locals(struct calls_cx *self, struct stmt_list *body);
static size_t calls_saturating_mul(size_t a, size_t b);
static size_t calls_saturating_add(size_t a, size_t b);
static size_t calls_per_statement(void *context, size_t i);
static size_t calls_per_binding(void *context, size_t i);
static bool calls_arm_calls(const struct calls_cx *self, struct stmt_list arm, struct slice target);
static struct slice calls_renamed(struct slice name, uint32_t tag, uint32_t k);

static size_t calls_saturating_mul(size_t a, size_t b) {
    return b && a > SIZE_MAX / b ? SIZE_MAX : a * b;
}

static size_t calls_saturating_add(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

// The cost of one call of action `i`, in statements or in argument bindings; `context` is the calls_cx.
static size_t calls_per_statement(void *context, size_t i) {
    const struct calls_cx *self = context;
    return self->budgets.at[i].cost.statements;
}

static size_t calls_per_binding(void *context, size_t i) {
    const struct calls_cx *self = context;
    return calls_saturating_add(self->budgets.at[i].cost.bindings, self->actions.at[i].params.count);
}

// Whether `arm` is a single statement that calls `target` once.
static bool calls_arm_calls(const struct calls_cx *self, struct stmt_list arm, struct slice target) {
    if (arm.count != 1)
        return false;
    struct slice_size_pair_option call = calls_cx_target(self, &arm.at[0]);
    return call.some && slice_equal(call.value.first, target) && call.value.second == 1;
}

static struct slice calls_renamed(struct slice name, uint32_t tag, uint32_t k) {
    return format("{}@{}{}", name, CHAR(tag), k);
}

// calls.rs:754-805
static struct slice_option calls_cx_nested_repeat(const struct calls_cx *self, size_t root, size_t total,
                                                  struct slice unit,
                                                  size_t (*per_call)(void *context, size_t), void *context) {
    // Search the checked graph once, even if many routes reach the same action.
    // A direct site count is evidence of cost, not a claim that calls can be removed.
    if (total == SIZE_MAX)
        return (struct slice_option){};
    struct size_option *parents = allocate(self->actions.count * sizeof *parents);
    parents[root] = (struct size_option){true, root};
    struct size_list pending = {};
    PUSH(&pending, root);
    bool found = false;
    size_t best_score = 0, best_caller = 0, best_target = 0, best_count = 0;
    size_t *popped;
    while ((popped = POP(&pending))) {
        size_t caller = *popped;
        struct size_size_map sites = {};
        EACH (call, self->budgets.at[caller].calls) {
            if (!parents[call->first].some) {
                parents[call->first] = (struct size_option){true, caller};
                PUSH(&pending, call->first);
            }
            *size_size_map_entry(&sites, call->first, nullptr) += 1;
        }
        EACH (site, sites) {
            size_t score = calls_saturating_mul(site->value - 1, per_call(context, site->key));
            if (score < total - CALLS_LIMIT)
                continue;
            bool later = score > best_score
                         || (score == best_score
                             && (caller > best_caller
                                 || (caller == best_caller
                                     && (site->key > best_target
                                         || (site->key == best_target && site->value > best_count)))));
            if (!found || later) {
                found = true;
                best_score = score;
                best_caller = caller;
                best_target = site->key;
                best_count = site->value;
            }
        }
    }
    if (!found)
        return (struct slice_option){};
    struct slice_list route = {};
    size_t caller = best_caller;
    for (;;) {
        PUSH(&route, format("`{}`", calls_shown(self->actions.at[caller].name)));
        if (caller == root)
            break;
        if (!parents[caller].some)
            return (struct slice_option){};
        caller = parents[caller].value;
    }
    REVERSE(&route);
    struct slice name = calls_shown(self->actions.at[best_target].name);
    size_t each = per_call(context, best_target);
    if (each == 1)
        while (unit.length && unit.at[unit.length - 1] == 's')
            unit.length--;
    struct slice joined = slice_join(route, TEXT(" → "));
    return (struct slice_option){
        true, format("On {}, the {} calls to `{}` add {} {} each.", joined, best_count, name, each, unit)};
}

// calls.rs:807-865
struct syntax_error calls_cx_size_error(const struct calls_cx *self, size_t root, struct syntax_span span,
                                        bool statements) {
    const struct ast_action *action = &self->actions.at[root];
    const struct calls_budget *budget = &self->budgets.at[root];
    size_t total = statements ? budget->cost.statements : budget->cost.bindings;
    struct slice unit = statements ? TEXT("statements") : TEXT("argument bindings");
    struct slice caller = calls_shown(action->name);
    struct builder message = {};
    if (total == SIZE_MAX)
        put_format(&message, "`{}` expands past the limit of {} {}. ", caller, CALLS_LIMIT, unit);
    else
        put_format(&message, "`{}` expands to {} {}. The limit is {}. ", caller, total, unit, CALLS_LIMIT);
    struct size_size_map sites = {};
    EACH (call, budget->calls)
        *size_size_map_entry(&sites, call->first, nullptr) += 1;
    size_t (*per_call)(void *context, size_t) = statements ? calls_per_statement : calls_per_binding;
    void *context = (void *)self;
    // The site with the largest total cost; on a tie, the last one in key order.
    bool have = false;
    size_t repeated_target = 0, repeated_count = 0, repeated_key = 0;
    EACH (site, sites) {
        if (site->value <= 1 || per_call(context, site->key) == 0)
            continue;
        size_t key = calls_saturating_mul(site->value, per_call(context, site->key));
        if (!have || key >= repeated_key) {
            have = true;
            repeated_target = site->key;
            repeated_count = site->value;
            repeated_key = key;
        }
    }
    if (have) {
        struct slice target = self->actions.at[repeated_target].name;
        struct slice name = calls_shown(target);
        size_t each = per_call(context, repeated_target);
        if (each == SIZE_MAX)
            put_format(&message, "The {} calls to `{}` each exceed that limit. ", repeated_count, name);
        else
            put_format(&message, "The {} calls to `{}` add {} each. ", repeated_count, name, each);
        if (calls_cx_dispatches(self, action->body, target))
            put_format(&message, "Select the argument with `match` and call `{}` once when a case matches.",
                       name);
        else if (statements)
            put_format(&message, "Call `{}` from fewer places or shorten its body.", name);
        else
            put_format(&message, "Call `{}` from fewer places or pass fewer arguments.", name);
    } else {
        struct slice_option detail = calls_cx_nested_repeat(self, root, total, unit, per_call, context);
        if (detail.some)
            put(&message, detail.value);
        else
            put(&message, TEXT("Shorten the call chain or reduce the work in its actions."));
    }
    return (struct syntax_error){TEXT("syntax-call-size"), built(&message), span};
}

// calls.rs:867-897
bool calls_cx_dispatches(const struct calls_cx *self, struct stmt_list body, struct slice target) {
    if (body.count == 1 && body.at[0].kind == STMT_MATCH_ARMS) {
        EACH (arm, body.at[0].match_arms.arms)
            if (!calls_arm_calls(self, arm->body, target))
                return false;
        return true;
    }
    if (body.count == 1 && body.at[0].kind == STMT_MATCH)
        return calls_arm_calls(self, body.at[0].match.some.second, target)
               && calls_arm_calls(self, body.at[0].match.none, target);
    // Independent guards can become one selection only if they
    // compare the same key against distinct values.
    bool has_key = false;
    struct slice key = {};
    struct slice_set values = {};
    for (uint32_t i = 0; i < body.count; i++) {
        const struct stmt *s = &body.at[i];
        if (s->kind != STMT_IF || s->if_.cond.kind != EXPR_BINARY || s->if_.cond.binary.op != BIN_OP_EQ)
            return false;
        const struct expr *lhs = s->if_.cond.binary.left;
        const struct expr *rhs = s->if_.cond.binary.right;
        if (lhs->kind != EXPR_IDENT || rhs->kind != EXPR_STR)
            return false;
        struct slice name = lhs->ident.name;
        if (!has_key) {
            key = name;
            has_key = true;
        }
        if (!slice_equal(key, name) || !slice_set_add(&values, rhs->str.text))
            return false;
        if (!calls_arm_calls(self, s->if_.then, target))
            return false;
        if (s->if_.otherwise.count && !(body.count == 1 && calls_arm_calls(self, s->if_.otherwise, target)))
            return false;
    }
    return true;
}

#ifndef NDEBUG
static void calls_visit_nothing([[maybe_unused]] void *context, [[maybe_unused]] const struct stmt *stmt) {}
#endif

// calls.rs:899-914
struct size_stmt_list_pair_list calls_cx_expand(struct calls_cx *self) {
    struct size_stmt_list_pair_list out = {};
    for (uint32_t i = 0; i < self->actions.count; i++) {
        if (!self->budgets.at[i].expand)
            continue;
        struct stmt_list body = stmt_list_clone(self->actions.at[i].body);
        calls_cx_block(self, &body);
#ifndef NDEBUG
        // The charged cost of the expanded body must match the budget, as the debug build checks.
        if (self->errors.count == 0) {
            struct cost actual = {};
            cost_charge(&actual, body, calls_visit_nothing, nullptr);
            if (!cost_equal(self->budgets.at[i].cost, actual))
                UNREACHABLE("the charged cost of an expanded action differs from its budget");
        }
#endif
        PUSH(&out, {i, body});
    }
    return out;
}

// calls.rs:919-967
void calls_cx_block(struct calls_cx *self, struct stmt_list *body) {
    EACH (stmt, *body) {
        switch (stmt->kind) {
        case STMT_IF:
            calls_cx_block(self, &stmt->if_.then);
            calls_cx_block(self, &stmt->if_.otherwise);
            break;
        case STMT_MATCH:
            calls_cx_block(self, &stmt->match.some.second);
            calls_cx_block(self, &stmt->match.none);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                calls_cx_block(self, &arm->body);
            break;
        case STMT_COMMAND:
            if (calls_cx_calls_local(self, stmt->command.name)) {
                struct slice name = stmt->command.name;
                size_t authored = stmt->command.args.count;
                struct syntax_span span = stmt->command.span;
                *stmt = calls_cx_call(self, name, TAKE(&stmt->command.args), authored,
                                      (struct syntax_span_option){}, span);
            }
            break;
        case STMT_CALL:
            if (slice_starts(stmt->call.action, CALLS_MARK)) {
                struct slice target = slice_from(stmt->call.action, CALLS_MARK.length);
                size_t authored = stmt->call.authored;
                struct syntax_span_option binding = stmt->call.binding;
                struct syntax_span span = stmt->call.span;
                *stmt = calls_cx_call(self, target, TAKE(&stmt->call.args), authored, binding, span);
            } else if (!self->local) {
                // Local expansion numbers each component independently.
                // Give its bindings fresh names in the lifted caller before
                // a record merge can put two components in the same block.
                calls_cx_rename_locals(self, &stmt->call.body);
                calls_cx_block(self, &stmt->call.body);
            }
            break;
        default:
            break;
        }
    }
}

// calls.rs:969-977
static void calls_cx_rename_locals(struct calls_cx *self, struct stmt_list *body) {
    calls_apart(body, self->tags.second, self->records, &self->fresh, (struct slice_slice_map){});
}

// calls.rs:985-1016
struct stmt calls_cx_call(struct calls_cx *self, struct slice target, struct expr_list args, size_t authored,
                          struct syntax_span_option binding, struct syntax_span span) {
    const struct ast_action *callee = nullptr;
    size_t *index = slice_size_map_get(self->named, target);
    if (index)
        callee = &self->actions.at[*index];
    size_t captures = 0;
    if (callee)
        while (captures < callee->params.count
               && slice_starts(callee->params.at[captures].name, SYNTAX_CALLS_CAPTURE))
            captures++;
    size_t curried = args.count - authored;
    curried = curried > captures ? curried - captures : 0;
    size_t end = captures + curried < args.count ? captures + curried : args.count;
    for (size_t i = captures; i < end; i++) {
        if (args.at[i].kind == EXPR_IDENT)
            slice_set_add(&self->curried_args, args.at[i].ident.name);
    }
    struct stmt_list body = calls_cx_body(self, callee, target, args, span);
    return (struct stmt){.kind = STMT_CALL,
                         .call = {.action = target,
                                  .args = args,
                                  .body = body,
                                  .authored = authored,
                                  .curried = curried,
                                  .binding = binding,
                                  .span = span}};
}

// calls.rs:1018-1079
struct stmt_list calls_cx_body(struct calls_cx *self, const struct ast_action *callee, struct slice target,
                               struct expr_list args, struct syntax_span span) {
    if (!callee) {
        if (!slice_is(target, "?")) {
            struct syntax_error error = {TEXT("syntax-call-target"), format("`{}` is not an action", target),
                                         span};
            PUSH(&self->errors, error);
        }
        return (struct stmt_list){};
    }
    if (args.count != callee->params.count)
        return (struct stmt_list){};
    self->fresh++;
    if (callee->params.count == 0 && calls_name_counts(callee->body).first == 0) {
        struct stmt_list body = stmt_list_clone(callee->body);
        calls_cx_block(self, &body);
        return body;
    }
    uint32_t k = self->fresh;
    uint32_t tag = self->tags.first;
    struct slice_expr_map map = {};
    for (uint32_t i = 0; i < callee->params.count; i++) {
        const struct syntax_ast_param *p = &callee->params.at[i];
        struct expr value = {.kind = EXPR_IDENT, .ident = {calls_renamed(p->name, tag, k), p->span}};
        slice_expr_map_put(&map, p->name, value);
    }
    struct subst_expr subst = subst_expr_values(map, self->records);
    struct stmt_list own = subst_stmts(callee->body, &subst, (struct slice_slice_map){});
    calls_cx_rename_locals(self, &own);
    calls_cx_block(self, &own);
    struct stmt_list body = {};
    for (uint32_t i = 0; i < callee->params.count; i++) {
        const struct syntax_ast_param *p = &callee->params.at[i];
        const struct expr *arg = &args.at[i];
        // A `none` or `[]` is typed by the parameter's declaration, as a use's argument is by its prop's, so the
        // callee's reads of it are not reads of `?`.
        struct expr value = expr_clone(arg);
        if (p->ty.some && inline_untyped_leaf(arg))
            value = (struct expr){.kind = EXPR_TYPED,
                                  .typed = {BOX(value), type_expr_clone(&p->ty.value), expr_span(arg)}};
        struct stmt let = {.kind = STMT_LET,
                           .let = {.name = calls_renamed(p->name, tag, k), .expr = value, .span = span}};
        PUSH(&body, let);
    }
    EXTEND(&body, own);
    return body;
}

// calls.rs:1084-1088
struct slice calls_shown(struct slice name) {
    // The text before the first `#`, then without the `@noop:` prefix up to its first `:`.
    uint32_t hash = slice_find(name, TEXT("#"), 0);
    struct slice head = hash == NONE ? name : slice_to(name, hash);
    head = vnext_data_name(head);
    struct slice noop;
    if (!slice_strip_prefix(head, NOOP, &noop))
        return head;
    uint32_t colon = slice_find(noop, TEXT(":"), 0);
    return colon == NONE ? noop : slice_to(noop, colon);
}
