// contract/types/src/tasks.rs
#include "types.h"

static bool tasks_reads_through(const struct expr *e, struct slice name,
                                const struct expr *(*read)(void *context, struct slice), void *context,
                                struct slice_set *seen);
static struct slice tasks_gate_message(const struct expr *gate, const struct types_ty *ty);

// The expression that a derive or an instance expression of `name` gives, or null.
static const struct expr *tasks_read(void *context, struct slice name) {
    const struct expanded *ex = context;
    EACH (d, ex->root.derives)
        if (slice_equal(d->name, name))
            return &d->expr;
    EACH (t, ex->thunks)
        if (slice_equal(t->name, name))
            return &t->expr;
    return nullptr;
}

// A lifted name without its `#` suffix.
static struct slice tasks_shown(struct slice n) {
    uint32_t at = slice_find(n, TEXT("#"), 0);
    return at == NONE ? n : slice_to(n, at);
}

// tasks.rs:17-52
struct type_error_list tasks_starts_from_request(const struct expanded *ex) {
    struct type_error_list out = {};
    for (uint32_t i = 0; i < ex->root.states.count && i < ex->owners.count && i < ex->state_instances.count;
         i++) {
        const struct ast_binding *state = &ex->root.states.at[i];
        struct inline_owner owner = ex->owners.at[i];
        uint32_t at = ex->state_instances.at[i];
        const struct slice_inline_owner_u32_pair_map_entry *found = nullptr;
        EACH (e, ex->requests) {
            struct slice_set seen = {};
            if (inline_owner_equal(e->value.first, owner) && e->value.second != at
                && tasks_reads_through(&state->expr, e->key, tasks_read, (void *)ex, &seen)) {
                found = e;
                break;
            }
        }
        if (!found)
            continue;
        struct slice request = found->key;
        uint32_t of = found->value.second;
        bool mutation = false;
        EACH (m, ex->root.mutations)
            if (slice_equal(m->name, request)) {
                mutation = true;
                break;
            }
        struct slice kind = mutation ? TEXT("mutation") : TEXT("resource");
        struct slice seen_text = mutation ? TEXT("`none`") : TEXT("its placeholder");
        struct slice told =
            mutation ? TEXT("") : TEXT(", set the state from an action that runs once the answer is there");
        struct syntax_span span =
            ex->instances.at[at].span.some ? ex->instances.at[at].span.value : state->span;
        struct slice message =
            format("`state {}` in `{}` starts from a prop that reads the {} `{}` of `{}`: with no `if`, "
                   "`match` or `for` "
                   "between the two, they start together, and a state's initializer runs once, before its "
                   "instance's "
                   "requests are asked, so it would see only {}. Read the prop in a `derive` or in the "
                   "view{}, or use `{}` "
                   "inside an `if` that waits for the answer",
                   tasks_shown(state->name), ex->instances.at[at].component, kind, tasks_shown(request),
                   ex->instances.at[of].component, seen_text, told, ex->instances.at[at].component);
        PUSH(&out, type_error_new(TEXT("type-state-reads-request"), message, span));
    }
    return out;
}

// tasks.rs:57-76
// Whether `e` reads `name`, itself or through the derives and instance expressions `read` gives,
// each looked into once (`seen`). A worklist, not recursion: an alias chain is as long as the app
// makes it.
static bool tasks_reads_through(const struct expr *e, struct slice name,
                                const struct expr *(*read)(void *context, struct slice), void *context,
                                struct slice_set *seen) {
    struct expr_ref_list work = {};
    PUSH(&work, e);
    while (work.count) {
        const struct expr *cur = *POP(&work);
        if (cur->kind != EXPR_IDENT) {
            EACH (operand, expr_operands(cur))
                PUSH(&work, *operand);
            continue;
        }
        if (slice_equal(cur->ident.name, name))
            return true;
        if (slice_set_add(seen, cur->ident.name)) {
            const struct expr *found = read(context, cur->ident.name);
            if (found)
                PUSH(&work, found);
        }
    }
    return false;
}

// tasks.rs:79-92
void tasks_check_tasks(const struct ast_component *c, const struct types_scope *scope,
                       const struct types_shapes *shapes, struct sink_sink *sink) {
    EACH (t, c->tasks) {
        struct types_ty ty = {};
        struct type_error error = {};
        if (!inference_infer(&t->timer.first, scope, shapes, &ty, &error))
            sink_sink_push(sink, error);
        else if (ty.kind != TYPES_TY_NUMBER)
            sink_sink_push(sink,
                           type_error_new(TEXT("type-timer"), TEXT("a task needs a number of milliseconds"),
                                          t->timer.third));
        tasks_check_gate(t->gate.some ? &t->gate.value : nullptr, t->key.some ? &t->key.value : nullptr,
                         TEXT("task"), scope, shapes, sink);
    }
}

// tasks.rs:96-124
void tasks_check_gate(const struct expr *gate, const struct expr *key, struct slice what,
                      const struct types_scope *scope, const struct types_shapes *shapes,
                      struct sink_sink *sink) {
    if (gate) {
        struct types_ty ty = {};
        struct type_error error = {};
        if (!inference_infer(gate, scope, shapes, &ty, &error))
            sink_sink_push(sink, error);
        else if (ty.kind != TYPES_TY_BOOL && ty.kind != TYPES_TY_UNKNOWN)
            sink_sink_push(
                sink, type_error_new(TEXT("type-task-gate"), tasks_gate_message(gate, &ty), expr_span(gate)));
    }
    if (key) {
        struct types_ty ty = {};
        struct type_error error = {};
        if (!inference_infer(key, scope, shapes, &ty, &error)) {
            sink_sink_push(sink, error);
            return;
        }
        switch (ty.kind) {
        case TYPES_TY_STRING:
        case TYPES_TY_ENUM:
        case TYPES_TY_ID:
        case TYPES_TY_NUMBER:
        case TYPES_TY_BOOL:
        case TYPES_TY_UNKNOWN:
            break;
        default:
            sink_sink_push(
                sink,
                type_error_new(
                    TEXT("type-task-key"),
                    format("a {}'s `key=` is a string, number or bool, as a `for` key is; this one is {}",
                           what, types_ty_text(&ty)),
                    expr_span(key)));
        }
    }
}

// tasks.rs:127-141
// "`when` takes a bool; `toast` is a string; write `toast != ""`".
static struct slice tasks_gate_message(const struct expr *gate, const struct types_ty *ty) {
    struct slice what = {};
    struct slice fix = {};
    if (gate->kind == EXPR_IDENT) {
        struct slice name = gate->ident.name;
        what = format("`{}` is a {}", name, types_ty_text(ty));
        switch (ty->kind) {
        case TYPES_TY_STRING:
        case TYPES_TY_ENUM:
            fix = format("; write `{} != \"\"`", name);
            break;
        case TYPES_TY_NUMBER:
            fix = format("; write `{} != 0`", name);
            break;
        case TYPES_TY_LIST:
        case TYPES_TY_BOUNDED_LIST:
            fix = format("; write `{}.length > 0`", name);
            break;
        default:
            break;
        }
    } else {
        what = format("this condition is a {}", types_ty_text(ty));
    }
    return format("`when` takes a bool; {}{}", what, fix);
}
