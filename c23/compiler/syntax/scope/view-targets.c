// contract/syntax/src/scope/view_targets.rs
#include "../syntax.h"

// view_targets.rs:12-38
void view_targets_commands(struct stmt_list *body,
                           void (*visit)(void *context, struct slice, struct expr_list *), void *context) {
    EACH (stmt, *body) {
        switch (stmt->kind) {
        case STMT_COMMAND:
            visit(context, stmt->command.name, &stmt->command.args);
            break;
        case STMT_SEND:
            visit(context, stmt->send.source, &stmt->send.args);
            break;
        case STMT_IF:
            view_targets_commands(&stmt->if_.then, visit, context);
            view_targets_commands(&stmt->if_.otherwise, visit, context);
            break;
        case STMT_MATCH:
            view_targets_commands(&stmt->match.some.second, visit, context);
            view_targets_commands(&stmt->match.none, visit, context);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                view_targets_commands(&arm->body, visit, context);
            break;
        case STMT_CALL:
            view_targets_commands(&stmt->call.body, visit, context);
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// view_targets.rs:40-51
struct expr_mut_slice_slice_pair_pair_option view_targets_target(struct expr_list *args, struct slice tag) {
    EACH (arg, *args) {
        if (arg->kind != EXPR_NAMED_ARG || !slice_is(arg->named_arg.name, "target"))
            continue;
        struct expr *value = arg->named_arg.value;
        if (value->kind == EXPR_STR && value->str.text.length) {
            struct slice_slice_pair target = {tag, value->str.text};
            return (struct expr_mut_slice_slice_pair_pair_option){true, {.first = value, .second = target}};
        }
    }
    return (struct expr_mut_slice_slice_pair_pair_option){};
}

// view_targets.rs:53-68
void view_targets_placed(struct ast_node_list nodes, uint8_t copies, struct slice_slice_u8_map_map slots,
                         struct slice_slice_pair_u8_map *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            EACH (a, node->element.attrs) {
                if (!slice_is(a->name, "id") || a->value.kind != EXPR_STR)
                    continue;
                struct slice_slice_pair target = {node->element.tag, a->value.str.text};
                uint8_t *n = slice_slice_pair_u8_map_entry(out, target, nullptr);
                uint32_t sum = *n + copies;
                *n = sum < 2 ? sum : 2;
            }
        }
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (children, lists) {
            EACH (child, *children) {
                uint32_t child_copies = copies * local_ids_copies(node, child, slots);
                struct ast_node_list single = {.at = child, .count = 1, .room = 1};
                view_targets_placed(single, child_copies < 2 ? child_copies : 2, slots, out);
            }
        }
    }
}

// view_targets.rs:70-81
struct expr view_targets_address(struct slice_slice_pair target, struct syntax_span at) {
    struct expr id = {EXPR_STR, .str = {target.second, at}};
    struct expr address = local_ids_path(false, at, TEXT(":t"));
    if (address.kind == EXPR_TEMPLATE)
        PUSH(&address.template.parts,
             {TEMPLATE_PART_EXPR,
              .expr = {EXPR_CALL, .call = {LOCAL_ID_KEY, LIST_OF(struct expr_list, id), at}}});
    return address;
}

// view_targets.rs:84-87
bool view_targets_is_view_address(const struct expr *target) {
    if (target->kind != EXPR_TEMPLATE)
        return false;
    const struct template_part *last = LAST(target->template.parts);
    return last && last->kind == TEMPLATE_PART_EXPR && last->expr.kind == EXPR_CALL
           && slice_equal(last->expr.call.name, LOCAL_ID_KEY);
}

// The state of one pass over the commands of a component: the module tags, and the targets found.
struct qualify_targets {
    struct slice_slice_map *tags;
    struct slice_slice_pair_set *targets;
};

// Adds the target a command names, when its module has a command view.
static void qualify_collect(void *context, struct slice name, struct expr_list *args) {
    struct qualify_targets *cx = context;
    struct slice *tag = slice_slice_map_get(*cx->tags, name);
    if (!tag)
        return;
    struct expr_mut_slice_slice_pair_pair_option found = view_targets_target(args, *tag);
    if (found.some)
        slice_slice_pair_set_add(cx->targets, found.value.second);
}

// Gives the command that names one of the targets its address.
static void qualify_rewrite(void *context, struct slice name, struct expr_list *args) {
    struct qualify_targets *cx = context;
    struct slice *tag = slice_slice_map_get(*cx->tags, name);
    if (!tag)
        return;
    struct expr_mut_slice_slice_pair_pair_option found = view_targets_target(args, *tag);
    if (found.some && slice_slice_pair_set_has(*cx->targets, found.value.second))
        *found.value.first = view_targets_address(found.value.second, expr_span(found.value.first));
}

// view_targets.rs:95-155
struct slice_set view_targets_qualify(struct ast_file *file) {
    struct slice_slice_map tags = {};
    EACH (m, file->modules) {
        if (m->command_view.some)
            slice_slice_map_put(&tags, m->name, m->command_view.value);
    }
    struct slice_set needed = {};
    if (!tags.count)
        return needed;

    // Pass one finds the targets that no view places once, and each component's own targets.
    struct slice_slice_pair_set foreign = {};
    struct slice_slice_pair_set *own = allocate(file->components.count * sizeof *own);
    struct slice_slice_u8_map_map slots = local_ids_slot_counts(file);
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_component *c = &file->components.at[i];
        struct slice_slice_pair_set targets = {};
        struct qualify_targets cx = {&tags, &targets};
        EACH (action, c->actions)
            view_targets_commands(&action->body, qualify_collect, &cx);
        if (!targets.count)
            continue;
        struct slice_slice_pair_u8_map places = {};
        view_targets_placed(c->view, 1, slots, &places);
        EACH (target, targets) {
            uint8_t *n = slice_slice_pair_u8_map_get(places, *target);
            if (!n || !*n) {
                slice_slice_pair_set_add(&foreign, *target);
                continue;
            }
            // An element with another tag makes the id ambiguous too.
            uint32_t same_id = 0;
            EACH (entry, places) {
                if (slice_equal(entry->key.second, target->second))
                    same_id += entry->value;
            }
            if (i != 0 && same_id == 1)
                slice_slice_pair_set_add(&own[i], *target);
        }
    }

    // Pass two gives the targets that are not foreign their addresses, in their components.
    for (uint32_t i = 0; i < file->components.count; i++) {
        RETAIN(target, &own[i], !slice_slice_pair_set_has(foreign, *target));
        if (!own[i].count)
            continue;
        struct ast_component *c = &file->components.at[i];
        struct qualify_targets cx = {&tags, &own[i]};
        EACH (action, c->actions)
            view_targets_commands(&action->body, qualify_rewrite, &cx);
        view_targets_mark(&c->view, own[i]);
        slice_set_add(&needed, c->name);
    }
    return needed;
}

// view_targets.rs:157-180
void view_targets_mark(struct ast_node_list *nodes, struct slice_slice_pair_set targets) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct expr_option found = {};
            EACH (a, node->element.attrs) {
                if (a->value.kind != EXPR_STR || !slice_is(a->name, "id"))
                    continue;
                struct slice_slice_pair target = {node->element.tag, a->value.str.text};
                if (slice_slice_pair_set_has(targets, target)) {
                    found.some = true;
                    found.value = view_targets_address(target, a->value.str.span);
                    break;
                }
            }
            if (found.some) {
                struct ast_attr attr = {.name = VIEW_ADDRESS,
                                        .value = found.value,
                                        .span = expr_span(&found.value),
                                        .written = false};
                PUSH(&node->element.attrs, attr);
            }
        }
        struct ast_node_list_mut_list lists = ast_node_child_lists_mut(node);
        EACH (children, lists)
            view_targets_mark(*children, targets);
    }
}
