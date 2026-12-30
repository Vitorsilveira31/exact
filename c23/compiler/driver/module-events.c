// contract/cli/src/module_events.rs
#include "driver.h"

// module_events.rs:16-27
struct slice_list module_events_outer_event_names(const struct ast_component *component) {
    struct slice_list names = {};
    EACH (node, component->view) {
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        EACH (attr, node->element.attrs)
            PUSH(&names, attr->name);
    }
    return names;
}

// The outermost node's root action of `name`, or null.
static struct ast_action *module_events_root_action(struct ast_file *file, struct slice name) {
    struct ast_component *root = FIRST(file->components);
    if (!root)
        return nullptr;
    EACH (action, root->actions)
        if (slice_equal(action->name, name))
            return action;
    return nullptr;
}

// module_events.rs:31-112
void module_events_bind(struct ast_file *file, struct syntax_scope_scope_list scopes,
                        struct compile_error_list *errors) {
    struct slice_size_map events = {};
    for (uint32_t i = 0; i < file->modules.count; i++)
        if (file->modules.at[i].kind == MODULE_DECL_MODULE_KIND_EVENT)
            slice_size_map_put(&events, file->modules.at[i].name, i);
    if (!events.count)
        return;

    struct size_ast_attr_pair_list found = {};
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        struct ast_component *component = &file->components.at[ci];
        EACH (node, component->view) {
            bool outermost = ci == 0 && node->kind == AST_NODE_ELEMENT;
            module_events_take(node, events, scopes, outermost, &found, errors);
        }
    }

    EACH (entry, found) {
        struct slice name = entry->second.name;
        struct ast_attr *attr = &entry->second;
        if (attr->value.kind != EXPR_IDENT) {
            PUSH(errors, modules_error(TEXT("contract-event-handler"),
                                       format("`{}=` names an action of the root, `{}=opened`", name, name),
                                       attr->span));
            continue;
        }
        struct slice action = attr->value.ident.name;
        struct module_decl *m = &file->modules.at[entry->first];
        if (m->handler.some) {
            PUSH(errors,
                 modules_error(TEXT("contract-event-root"),
                               format("`{}` is heard once, on the root component's outermost node", name),
                               attr->span));
            continue;
        }
        struct type_expr_list args = m->args;
        struct ast_action *a = module_events_root_action(file, action);
        if (!a) {
            PUSH(errors,
                 modules_error(TEXT("contract-event-handler"),
                               format("`{}={}`: the root component has no action `{}`", name, action, action),
                               attr->span));
            continue;
        }
        if (a->params.count > args.count) {
            PUSH(errors, modules_error(TEXT("contract-event-handler"),
                                       format("`{}` takes {} parameters, and `{}` carries {}", action,
                                              a->params.count, name, args.count),
                                       a->span));
            continue;
        }
        bool ok = true;
        for (uint32_t p = 0; p < a->params.count; p++) {
            struct syntax_ast_param *param = &a->params.at[p];
            struct type_expr *ty = &args.at[p];
            if (!param->ty.some) {
                param->ty = (struct type_expr_option){true, type_expr_clone(ty)};
            } else if (!modules_same(&param->ty.value, ty)) {
                ok = false;
                PUSH(errors,
                     modules_error(TEXT("contract-event-handler"),
                                   format("`{}` of `{}` is `{}` here: `{}` carries `{}`", param->name, action,
                                          modules_written(&param->ty.value), name, modules_written(ty)),
                                   param->span));
            }
        }
        if (ok)
            file->modules.at[entry->first].handler = (struct slice_option){true, action};
    }
}

// module_events.rs:116-156
void module_events_take(struct ast_node *node, struct slice_size_map events,
                        struct syntax_scope_scope_list scopes, bool outermost,
                        struct size_ast_attr_pair_list *found, struct compile_error_list *errors) {
    if (node->kind == AST_NODE_ELEMENT) {
        struct ast_attr_list *attrs = &node->element.attrs;
        uint32_t i = 0;
        while (i < attrs->count) {
            struct ast_attr *attr = &attrs->at[i];
            struct slice *name = scope_kind_slice_pair_slice_map_get(
                scopes.at[attr->span.source_id].names,
                (struct scope_kind_slice_pair){SCOPE_KIND_CALL, attr->name});
            size_t *event = name ? slice_size_map_get(events, *name) : nullptr;
            if (!event) {
                i++;
                continue;
            }
            struct ast_attr taken = attrs->at[i];
            REMOVE(attrs, i, 1);
            if (outermost) {
                PUSH(found, ((struct size_ast_attr_pair){*event, taken}));
            } else {
                PUSH(errors,
                     modules_error(TEXT("contract-event-root"),
                                   format("`{}` is heard on the root component's outermost node, where "
                                          "every app has one",
                                          taken.name),
                                   taken.span));
            }
        }
    }
    struct ast_node_list_mut_list lists = ast_node_child_lists_mut(node);
    EACH (lp, lists) {
        struct ast_node_list *children = *lp;
        EACH (child, *children)
            module_events_take(child, events, scopes, false, found, errors);
    }
}
