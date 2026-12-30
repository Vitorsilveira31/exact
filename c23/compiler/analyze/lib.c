// contract/analyze/src/lib.rs
#include "analyze.h"

static struct analyze_error_list analyze_check_mutation_continuations(const struct ast_component *c,
                                                                      const struct component_types *ct);
static struct analyze_error analyze_surface_finding(struct slice message, struct syntax_span span);

// lib.rs:77-84
bool analyze_err(struct slice id, struct slice message, struct syntax_span span,
                 struct analyze_error *error) {
    *error = (struct analyze_error){id, message, span};
    return false;
}

// lib.rs:93-100
static struct analyze_error analyze_surface_finding(struct slice message, struct syntax_span span) {
    return (struct analyze_error){TEXT("analyze-surface-arguments"), message, span};
}

// lib.rs:89-156
bool analyze_check_surface_arguments(const struct ast_file *file, struct slice_slice_list_map declared,
                                     struct analyze_error_list *error) {
    struct analyze_error_list out = {};
    EACH (component, file->components)
        EACH (n, ast_node_walk(component->view)) {
            const struct ast_node *node = *n;
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            struct slice tag = node->element.tag;
            EACH (attr, node->element.attrs) {
                if (!slice_is(tag, "canvas") || !slice_is(attr->name, "surface"))
                    continue;
                if (attr->value.kind != EXPR_CALL)
                    continue;
                struct slice name = attr->value.call.name;
                struct expr_list args = attr->value.call.args;
                struct syntax_span span = attr->value.call.span;
                // A package's surface is not the game's.
                if (slice_starts(name, TEXT("@")))
                    continue;
                const struct slice_list *fields = slice_slice_list_map_get(declared, name);
                if (!fields) {
                    PUSH(&out, analyze_surface_finding(format("unknown surface `{}`", name), span));
                    continue;
                }
                EACH (arg, args) {
                    if (arg->kind != EXPR_NAMED_ARG)
                        continue;
                    struct slice field = arg->named_arg.name;
                    if (!slice_list_has(*fields, field))
                        PUSH(&out, analyze_surface_finding(
                                       format("unknown surface argument `{}` for `{}`; the game declares: {} "
                                              "(.shells/surfaces.json, from its last GPU build)",
                                              field, name, slice_join(*fields, TEXT(", "))),
                                       arg->named_arg.span));
                }
                bool named = false;
                EACH (arg, args)
                    named |= arg->kind == EXPR_NAMED_ARG;
                if (!named && args.count > fields->count)
                    PUSH(&out, analyze_surface_finding(
                                   format("surface `{}` expected at most {} arguments ({}), got {}", name,
                                          fields->count, slice_join(*fields, TEXT(", ")), args.count),
                                   span));
            }
        }
    if (!out.count)
        return true;
    *error = out;
    return false;
}

// lib.rs:165-196
bool analyze_check_routes_root(const struct ast_file *file, bool root_file, struct analyze_error *error) {
    if (file->routes.some && (!root_file || !file->components.count))
        return analyze_err(TEXT("analyze-routes-not-root"), TEXT("`routes` belongs to the app's root file"),
                           file->routes.value.span, error);
    // @ref LLP 1095 D4 — the theme is the app's, declared once at its root;
    // a package's own tokens wait on LLP 1121 D11.
    if (file->theme.some && !root_file)
        return analyze_err(
            TEXT("analyze-theme-not-root"),
            TEXT("`theme` belongs to the app's root file: a package's views use the app's names"),
            file->theme.value.span, error);
    const struct app_decl *app = ast_file_app_decl(file);
    if (app && !root_file)
        return analyze_err(TEXT("analyze-app-not-root"),
                           TEXT("`app ... uses [...]` belongs to the app's root file"), app->span, error);
    return true;
}

// lib.rs:202-204
struct analyze_error_list analyze_read_after_assign(const struct types_checked *checked) {
    return rereads_check(checked->file, &checked->expanded);
}

// lib.rs:209-211
struct analyze_error_list analyze_send_assigned(const struct types_checked *checked) {
    return sends_send_assigned(&checked->expanded.root);
}

// lib.rs:215-217
struct analyze_error_list analyze_warnings(const struct types_checked *checked) {
    return analyze_send_assigned(checked);
}

// lib.rs:226-292
bool analyze_check_all(const struct types_checked *checked, struct analysis *out,
                       struct analyze_error_list *error) {
    const struct ast_file *file = checked->file;
    const struct types *types = &checked->types;
    const struct expanded *expanded = &checked->expanded;
    struct analyze_error_list errors = {};
    struct analyze_error refusal;
    if (!analyze_check_routes_root(file, true, &refusal))
        PUSH(&errors, refusal);
    vnext_check_capabilities(file, &expanded->root, &errors);
    if (!file->components.count) {
        *error = (struct analyze_error_list){};
        PUSH(error,
             {TEXT("analyze-no-component"), TEXT("a file needs a component"), syntax_span_point(1, 1)});
        return false;
    }
    const struct ast_component *root = &file->components.at[0];
    if (ast_file_prop_names(file, root).count) {
        // A helper written above the root becomes the root (LLP 1156.002 D9).
        struct slice below =
            file->components.count > 1
                ? format("; if `{}` is a helper, move it below the component the app starts from", root->name)
                : (struct slice){};
        PUSH(&errors,
             {TEXT("analyze-root-props"),
              format("the root component (the first in the file) takes no props{}", below), root->span});
    }
    // Check timer targets against the actions declared in the same component.
    // Gates and keys see the expanded root so they include the caller's props.
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        const struct component_types *ct = &types->components.at[ci];
        const struct ast_component *scoped = ci == 0 ? &expanded->root : c;
        struct types_scope scope = types_scope_for_probe(types_component_scope(types, scoped, ct));
        EXTEND(&errors, analyze_check_tasks(c));
        // The root's actions with every call expanded: a caller's sends and
        // writes and its callees' are one commit (LLP 1088 D8, LLP 1089 D3,
        // D5, D6).
        EXTEND(&errors, analyze_check_mutation_continuations(scoped, ct));
        EXTEND(&errors, sends_check(scoped));
        if (ci == 0)
            EXTEND(&errors, gates_check(expanded, file->fns));
        struct view view = {.file = file, .actions = scoped, .shapes = &types->shapes};
        EXTEND(&errors, analyze_check_view(c->view, &scope, &view));
    }
    if (!analyze_check_controls(expanded->root.view, false, &refusal))
        PUSH(&errors, refusal);
    if (!arity_check(file, types, &expanded->root, &refusal))
        PUSH(&errors, refusal);
    EXTEND(&errors, analyze_read_after_assign(checked));
    if (errors.count) {
        *error = errors;
        return false;
    }
    *out = (struct analysis){};
    return true;
}

// lib.rs:295-367
// A synchronous request error can arm another turn at the same clock.
static struct analyze_error_list analyze_check_mutation_continuations(const struct ast_component *c,
                                                                      const struct component_types *ct) {
    struct analyze_error_list errors = {};
    for (uint32_t mi = 0; mi < c->mutations.count; mi++) {
        const struct mutation_decl *m = &c->mutations.at[mi];
        EACH (continuation, mutation_decl_continuations(m)) {
            struct slice name = (*continuation)->first;
            struct syntax_span span = (*continuation)->second;
            bool failed = m->failed.some && slice_equal(m->failed.value.first, name);
            uint32_t ai = 0;
            while (ai < c->actions.count && !slice_equal(c->actions.at[ai].name, name))
                ai++;
            if (ai == c->actions.count) {
                PUSH(&errors, {TEXT("analyze-unknown-action"), format("`{}` is not an action", name), span});
                continue;
            }
            const struct ast_action *a = &c->actions.at[ai];
            // The type check has compared a `parallel` one with the reply and the key it receives.
            const struct types_ty *answer = &ct->mutations.at[mi];
            const struct types_ty_list *takes = &ct->actions.at[ai];
            bool checked = failed || m->mode == AST_MUTATION_MODE_PARALLEL;
            if (!checked && takes->count && !(takes->count == 1 && types_ty_equal(&takes->at[0], answer))) {
                struct slice shown = calls_shown(name);
                PUSH(&errors, {TEXT("analyze-handler-arity"),
                               format("After `then`, `{}` takes no parameter or only the answer of `{}`: "
                                      "`action {}(reply: {})`",
                                      shown, calls_shown(m->name), shown, types_ty_text(answer)),
                               span});
                continue;
            }
            struct effect_list effects = ast_action_effects(a);
            const struct effect *send = nullptr;
            EACH (effect, effects) {
                if (effect->send && slice_equal(effect->target, m->name)) {
                    send = effect;
                    break;
                }
            }
            if (!send)
                continue;
            struct slice through = {};
            if (send->call.some)
                through = format(" (it calls `{}` at line {}, which sends it)",
                                 calls_shown(send->call.value.first), send->call.value.second.line);
            struct slice message;
            if (failed) {
                message = format("The failure handler for `{}` cannot send it again{}. Retry from a separate "
                                 "action after user input",
                                 m->name, through);
            } else {
                struct slice queue =
                    m->mode == AST_MUTATION_MODE_QUEUE
                        ? format("`{}` is a `queue`, so", m->name)
                        : format("To send several writes in order, declare `mutation {} … queue then {}` and",
                                 m->name, a->name);
                message = format(
                    "`{}` cannot send `{}`{}: `then {}` at line {} runs it when `{}` answers. "
                    "{} send each write from the action that makes it. The next one goes out when the one "
                    "before it answers. "
                    "To repeat while a condition holds, take `{}` out of `then` and run it from a root task: "
                    "`task NAME when COND:`, with `every(1000, {})` on the next indented line",
                    a->name, m->name, through, a->name, span.line, m->name, queue, a->name, a->name);
            }
            PUSH(&errors, {TEXT("analyze-then-self-send"), message, send->span});
        }
    }
    return errors;
}
