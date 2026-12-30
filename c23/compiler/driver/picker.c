// contract/cli/src/picker.rs
#include "driver.h"

static struct slice_option picker_share_target_route(const struct ast_file *file,
                                                     const struct manifest *manifest);
static struct compile_error_list picker_missing_targets(const struct ast_file *file);

// Whether a location matches a declared route; no table when the app declares no routes.
static bool picker_matches(const struct route_table *table, struct slice location) {
    return table && route_table_matches_pattern(table, location).some;
}

// The action up to its query or fragment, as `split(['?', '#']).next()` gives it.
static struct slice picker_path(struct slice action) {
    for (uint32_t i = 0; i < action.length; i++)
        if (action.at[i] == '?' || action.at[i] == '#')
            return slice_to(action, i);
    return action;
}

// picker.rs:13-44
// Why the manifest's `share_target.action` cannot be delivered (LLP 1133.024 D1): a share arrives
// as that location, so its path must be one the app's routes match, as a route literal's must, by
// the router's own rule. A browser navigates to the action as written (Web Share Target,
// "Handling incoming shares"), and the router matches a path with a trailing `/` to no pattern,
// so `/share/` is refused for a route `/share`, not rewritten.
static struct slice_option picker_share_target_route(const struct ast_file *file,
                                                     const struct manifest *manifest) {
    struct json *share = json_get(&manifest->json, TEXT("share_target"));
    struct json *action_value = share ? json_get(share, TEXT("action")) : nullptr;
    struct slice action = {};
    if (!action_value || !json_is_text(action_value, &action))
        return (struct slice_option){};
    struct route_table declared = {};
    const struct route_table *table = nullptr;
    if (file->routes.some) {
        declared = routes_table(&file->routes.value);
        table = &declared;
    }
    if (picker_matches(table, action))
        return (struct slice_option){};
    struct slice_list patterns = {};
    if (file->routes.some)
        EACH (row, file->routes.value.rows)
            if (!row->notfound)
                PUSH(&patterns, row->pattern);
    struct slice routes = patterns.count ? slice_join(patterns, TEXT(", ")) : TEXT("it declares none");
    struct slice path = picker_path(action);
    struct slice bare = {};
    struct slice hint = {};
    if (slice_strip_suffix(path, TEXT("/"), &bare) && bare.length && picker_matches(table, bare))
        hint = format("; a path ending in `/` matches no route, so write `{}`", bare);
    return (struct slice_option){true, format("share_target.action `{}` matches none of the app's routes "
                                              "({}): a share arrives as that location{}",
                                              action, routes, hint)};
}

// picker.rs:46-63
bool picker_check_manifest(const struct ast_file *file, const struct manifest *manifest,
                           struct compile_error_list *error) {
    struct compile_error_list errors = picker_missing_targets(file);
    struct slice_option message = picker_share_target_route(file, manifest);
    if (message.some)
        PUSH(&errors, ((struct compile_error){
                          .pass = TEXT("bake"), .id = TEXT("bake-share-target"), .message = message.value}));
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}

// The ids of the file inputs in these nodes; `dynamic` is set by an input whose id is not a literal.
static void picker_input_ids(struct ast_node_list nodes, struct slice_list *found, bool *dynamic) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                picker_input_ids(*list, found, dynamic);
            continue;
        }
        struct slice_option control = controls_input_control(node->element.tag, node->element.attrs);
        if (control.some && slice_is(control.value, "file")) {
            EACH (attr, node->element.attrs)
                if (slice_is(attr->name, "id")) {
                    if (attr->value.kind == EXPR_STR)
                        PUSH(found, attr->value.str.text);
                    else
                        *dynamic = true;
                    break;
                }
        }
        picker_input_ids(node->element.children, found, dynamic);
    }
}

// The `showPicker` commands of these statements that name no file input id.
static void picker_targets(struct stmt_list body, struct slice_list found,
                           struct compile_error_list *errors) {
    EACH (statement, body) {
        if (statement->kind == STMT_COMMAND && slice_is(statement->command.name, "showPicker")) {
            const struct expr *first = FIRST(statement->command.args);
            if (first && first->kind == EXPR_STR && !slice_list_has(found, first->str.text))
                PUSH(errors, ((struct compile_error){
                                 .pass = TEXT("bake"),
                                 .id = TEXT("bake-picker-id"),
                                 .message = format(
                                     "showPicker(\"{}\") names no file input id: give input type=\"file\" "
                                     "id=\"{}\"; testId is a separate identifier used by tests",
                                     first->str.text, first->str.text),
                                 .span = statement->command.span,
                             }));
        } else if (statement->kind == STMT_IF) {
            picker_targets(statement->if_.then, found, errors);
            picker_targets(statement->if_.otherwise, found, errors);
        } else if (statement->kind == STMT_MATCH) {
            picker_targets(statement->match.some.second, found, errors);
            picker_targets(statement->match.none, found, errors);
        } else if (statement->kind == STMT_MATCH_ARMS) {
            EACH (arm, statement->match_arms.arms)
                picker_targets(arm->body, found, errors);
        } else if (statement->kind == STMT_CALL) {
            picker_targets(statement->call.body, found, errors);
        }
    }
}

// picker.rs:67-145
// A literal target is provably absent only when no file input has a dynamic
// id. Conditional inputs can exist later; this checks declarations, not life.
static struct compile_error_list picker_missing_targets(const struct ast_file *file) {
    struct slice_list found = {};
    bool dynamic = false;
    struct compile_error_list errors = {};
    EACH (component, file->components)
        picker_input_ids(component->view, &found, &dynamic);
    if (!dynamic)
        EACH (component, file->components)
            EACH (action, component->actions)
                picker_targets(action->body, found, &errors);
    return errors;
}
