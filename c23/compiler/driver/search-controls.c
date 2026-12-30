// contract/cli/src/search_controls.rs
#include "driver.h"

static bool search_controls_scope_options(struct ast_node_list nodes,
                                          struct expr_ref_ast_attr_list_pair_list *out);
static bool search_controls_header_scopes(struct ast_node_list root, struct lower_error *error);
static bool search_controls_uikit_only(struct ast_node_list root, struct slice host,
                                       struct lower_error *error);
static struct slice_set search_controls_search_ids(struct ast_node_ref_list nodes);

// Whether an attribute holds a `disabled` or `inert` that is not `false`.
static bool search_controls_is_off(const struct ast_attr *attr) {
    return slice_in(attr->name, "disabled", "inert")
           && !(attr->value.kind == EXPR_BOOL && !attr->value.bool_.value);
}

static const struct ast_attr *search_controls_off_attr(struct ast_attr_list attrs) {
    EACH (attr, attrs)
        if (search_controls_is_off(attr))
            return attr;
    return nullptr;
}

static bool search_controls_has_attr(struct ast_attr_list attrs, const char *name) {
    EACH (attr, attrs)
        if (slice_is(attr->name, name))
            return true;
    return false;
}

// The last attribute of that name, whatever its value.
static const struct ast_attr *search_controls_last_attr(struct ast_attr_list attrs, const char *name) {
    EACH_BACK (attr, attrs)
        if (slice_is(attr->name, name))
            return attr;
    return nullptr;
}

// The nodes of every view of the file, each before the nodes under it.
static struct ast_node_ref_list search_controls_file_nodes(const struct ast_file *file) {
    struct ast_node_ref_list nodes = {};
    EACH (component, file->components)
        EXTEND(&nodes, ast_node_walk(component->view));
    return nodes;
}

// A search field: an `input` whose `type` is `search`.
static bool search_controls_is_search_input(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "input"))
        return false;
    struct slice_option type = host_checks_word(node->element.attrs, TEXT("type"));
    return type.some && slice_is(type.value, "search");
}

// search_controls.rs:10-27
// The titles and attributes of a scope selector's options. A condition can leave one out.
static bool search_controls_scope_options(struct ast_node_list nodes,
                                          struct expr_ref_ast_attr_list_pair_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "option")
            && node->element.children.count < 2) {
            PUSH(out, {FIRST(node->element.positional), node->element.attrs});
        } else if (node->kind == AST_NODE_WHEN) {
            if (!search_controls_scope_options(node->when.then, out)
                || !search_controls_scope_options(node->when.otherwise, out))
                return false;
        } else {
            return false;
        }
    }
    return true;
}

// search_controls.rs:30-70
// UIKit's search bar takes only titles for its scopes, so a header cannot show one as unavailable.
static bool search_controls_header_scopes(struct ast_node_list root, struct lower_error *error) {
    EACH (header, ast_node_walk(root)) {
        if ((*header)->kind != AST_NODE_ELEMENT || !slice_is((*header)->element.tag, "header"))
            continue;
        EACH (item, ast_node_walk((*header)->element.children)) {
            const struct ast_node *node = *item;
            if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "select"))
                continue;
            struct slice_option placement = host_checks_word(node->element.attrs, TEXT("toolbarPlacement"));
            if (!placement.some || !slice_is(placement.value, "search"))
                continue;
            struct expr_ref_ast_attr_list_pair_list options = {};
            search_controls_scope_options(node->element.children, &options);
            EACH (option, options) {
                const struct ast_attr *off = search_controls_off_attr(option->second);
                if (!off)
                    continue;
                struct slice name = TEXT("one scope");
                if (option->first && option->first->kind == EXPR_STR)
                    name = format("\"{}\"", option->first->str.text);
                *error = (struct lower_error){
                    TEXT("lower-attr-value"),
                    format("The search bar of an iOS header cannot show {} as unavailable. Leave the option "
                           "out with an `if` until it is available, or move the field and its select below "
                           "the header.",
                           name),
                    off->span,
                };
                return false;
            }
        }
    }
    return true;
}

// search_controls.rs:73-99
// The choices that only the search bar of UIKit has.
static bool search_controls_uikit_only(struct ast_node_list root, struct slice host,
                                       struct lower_error *error) {
    EACH (item, ast_node_walk(root)) {
        const struct ast_node *node = *item;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        EACH (a, node->element.attrs) {
            struct slice why;
            if (slice_in(a->name, "searchBarPlacement", "searchScopeActivation"))
                why = TEXT("places a search field and its scopes itself");
            else if (slice_is(a->name, "toggle") && slice_is(node->element.tag, "input")
                     && !search_controls_has_attr(node->element.attrs, "popover"))
                why = TEXT("has no search that stays open without its field");
            else
                continue;
            *error = (struct lower_error){
                TEXT("lower-attr-tag"),
                format("`{}` {}. Remove {}, or use it in an iOS entry.", host, why, a->name),
                a->span,
            };
            return false;
        }
    }
    return true;
}

// search_controls.rs:102-113
// The ids of the search fields under `nodes`.
static struct slice_set search_controls_search_ids(struct ast_node_ref_list nodes) {
    struct slice_set ids = {};
    EACH (node, nodes) {
        if (!search_controls_is_search_input(*node))
            continue;
        struct slice_option id = host_checks_word((*node)->element.attrs, TEXT("id"));
        if (id.some)
            slice_set_add(&ids, id.value);
    }
    return ids;
}

// search_controls.rs:116-151
// `close("q")` ends a search that UIKit presents, not the editing of a field.
bool search_controls_closes(const struct ast_file *file, struct slice host, struct lower_error *error) {
    struct ast_node_ref_list nodes = search_controls_file_nodes(file);
    struct ast_node_ref_list header_nodes = {};
    EACH (node, nodes)
        if ((*node)->kind == AST_NODE_ELEMENT && slice_is((*node)->element.tag, "header"))
            EXTEND(&header_nodes, ast_node_walk((*node)->element.children));
    struct slice_set presented = search_controls_search_ids(header_nodes);
    struct slice_set fields = search_controls_search_ids(nodes);
    EACH (node, nodes) {
        if ((*node)->kind == AST_NODE_ELEMENT && slice_is((*node)->element.tag, "dialog")) {
            struct slice_option id = host_checks_word((*node)->element.attrs, TEXT("id"));
            if (id.some)
                slice_set_remove(&fields, id.value);
        }
    }
    EACH (component, file->components)
        EACH (action, component->actions)
            EACH (statement, gates_statements(action->body)) {
                const struct stmt *command = *statement;
                if (command->kind != STMT_COMMAND)
                    continue;
                struct expr_list args = command->command.args;
                if (!slice_is(command->command.name, "close") || args.count != 1
                    || args.at[0].kind != EXPR_STR)
                    continue;
                struct slice id = args.at[0].str.text;
                if (!slice_set_has(fields, id) || (slice_is(host, "ios") && slice_set_has(presented, id)))
                    continue;
                *error = (struct lower_error){
                    TEXT("lower-command"),
                    format("`close(\"{}\")` ends the search of a route's `header` on iOS. Use `blur(\"{}\")` "
                           "to leave this field.",
                           id, id),
                    command->command.span,
                };
                return false;
            }
    return true;
}

static bool search_controls_may_be_search(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        return slice_is(value->str.text, "search");
    case EXPR_TERNARY:
        return search_controls_may_be_search(value->ternary.yes)
               || search_controls_may_be_search(value->ternary.no);
    default:
        return true;
    }
}

// Writes the refusal of a `toolbarPlacement="search"` that `fix` explains.
static bool search_controls_refuse(struct slice fix, struct syntax_span span, struct lower_error *error) {
    *error =
        (struct lower_error){TEXT("lower-attr-value"), format("toolbarPlacement=\"search\" {}", fix), span};
    return false;
}

// Whether every option has a literal `value`, and no two options share one.
static bool search_controls_distinct_values(struct expr_ref_ast_attr_list_pair_list options) {
    struct slice_set values = {};
    EACH (option, options) {
        struct slice_option value = host_checks_word(option->second, TEXT("value"));
        if (!value.some || !slice_set_add(&values, value.value))
            return false;
    }
    return true;
}

// The controls of one sibling list. Each `toolbarPlacement="search"` control needs its own input
// type="search" beside it.
static bool search_controls_check_siblings(struct ast_node_list siblings, struct slice_option host,
                                           struct lower_error *error) {
    bool placed = false;
    EACH (item, siblings) {
        if (item->kind != AST_NODE_ELEMENT)
            continue;
        struct slice tag = item->element.tag;
        struct ast_attr_list attrs = item->element.attrs;
        const struct ast_attr *request = search_controls_last_attr(attrs, "toolbarPlacement");
        if (!request || !search_controls_may_be_search(&request->value))
            continue;
        if (request->value.kind != EXPR_STR)
            return search_controls_refuse(
                TEXT("must be literal. Set toolbarPlacement to a fixed string or omit it."), request->span,
                error);
        if (host.some && !slice_in(host.value, "ios", "macos"))
            return search_controls_refuse(
                TEXT("requires iOS or macOS. Omit the placement and put the control beside the field."),
                request->span, error);
        if (slice_is(tag, "select") && search_controls_has_attr(attrs, "value")
            && search_controls_has_attr(attrs, "change") && !search_controls_has_attr(attrs, "multiple")) {
            struct expr_ref_ast_attr_list_pair_list options = {};
            if (!search_controls_scope_options(item->element.children, &options) || !options.count
                || !search_controls_distinct_values(options))
                return search_controls_refuse(TEXT("needs options with one title and distinct literal "
                                                   "values. Give each option its own value."),
                                              request->span, error);
        } else if (!(slice_is(tag, "button") && search_controls_has_attr(attrs, "aria-pressed")
                     && search_controls_has_attr(attrs, "press"))) {
            return search_controls_refuse(
                TEXT("needs a button with aria-pressed and press or a single select with value and change."),
                request->span, error);
        }
        struct slice_option owner = host_checks_word(attrs, TEXT("aria-controls"));
        bool has_owner = owner.some && slice_trim(owner.value).length > 0;
        const struct ast_node *first = nullptr;
        uint32_t inputs = 0;
        EACH (other, siblings) {
            if (!search_controls_is_search_input(other))
                continue;
            if (!first)
                first = other;
            inputs++;
        }
        struct slice_option first_id = {};
        if (first)
            first_id = host_checks_word(first->element.attrs, TEXT("id"));
        if (placed || !has_owner || !first_id.some || !slice_equal(first_id.value, owner.value) || inputs > 1)
            return search_controls_refuse(TEXT("needs one control beside one input type=\"search\". Set "
                                               "aria-controls to that input's id."),
                                          request->span, error);
        placed = true;
    }
    return true;
}

// search_controls.rs:153-242
bool search_controls_check(const struct ast_file *file, struct slice_option host, struct lower_error *error) {
    if (host.some && !search_controls_closes(file, host.value, error))
        return false;
    EACH (component, file->components) {
        struct ast_node_list root = component->view;
        if (host.some && slice_is(host.value, "ios")) {
            if (!search_controls_header_scopes(root, error))
                return false;
        } else if (host.some) {
            if (!search_controls_uikit_only(root, host.value, error))
                return false;
        }
        if (!search_controls_check_siblings(root, host, error))
            return false;
        EACH (node, ast_node_walk(root))
            EACH (kids, ast_node_child_lists(*node))
                if (!search_controls_check_siblings(*kids, host, error))
                    return false;
    }
    return true;
}
