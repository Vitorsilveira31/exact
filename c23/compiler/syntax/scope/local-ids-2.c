// contract/syntax/src/scope/local_ids.rs
#include "../syntax.h"

// local_ids.rs:290-342
void local_ids_calls(struct ast_node_list *nodes, struct slice_set needed, bool root, size_t *site,
                     struct expr_list *keys) {
    EACH (node, *nodes) {
        bool keyed_call = ast_node_is_keyed_use(node);
        if (node->kind == AST_NODE_EACH) {
            size_t before = *site;
            struct slice_option old_index = node->each.index;
            struct expr_slice_option_pair row =
                local_ids_row_key(&node->each.key, keyed_call, &node->each.list, node->each.var,
                                  &node->each.index, keys->count, node->each.span);
            struct ast_binding_option capture =
                local_ids_push_key(keys, row.first, node->each.body, keyed_call, node->each.span);
            local_ids_calls(&node->each.body, needed, root, site, keys);
            POP(keys);
            if (*site != before) {
                local_ids_bind_key(&node->each.body, capture);
                local_ids_bind_source(node, row.second);
            } else {
                node->each.index = old_index;
            }
            continue;
        }
        if (node->kind == AST_NODE_USE && slice_set_has(needed, node->use.name)) {
            ++*site;
            struct expr value = local_ids_path(root, node->use.span, format(":u{}", *site));
            struct ast_attr attr = {LOCAL_ID_PATH, local_ids_keyed(value, *keys, node->use.span),
                                    node->use.span, false};
            PUSH(&node->use.args, attr);
        }
        EACH (children, ast_node_child_lists_mut(node))
            local_ids_calls(*children, needed, root, site, keys);
    }
}

// Equal keys are numbered in list order. Only earlier rows with the same
// key count, so moving a different key past the editor keeps its identity.
// local_ids.rs:346-412
struct expr_slice_option_pair local_ids_row_key(const struct expr *key, bool keyed_call,
                                                const struct expr *list, struct slice var,
                                                struct slice_option *index, size_t depth,
                                                struct syntax_span span) {
    struct expr encoded = {EXPR_CALL,
                           .call = {LOCAL_ID_KEY, LIST_OF(struct expr_list, expr_clone(key)), span}};
    if (keyed_call || slice_equal(var, ROUTE_ENTRY_VAR) || slice_equal(var, ROUTE_TAB_VAR)
        || (list->kind == EXPR_LIST && list->list.items.count <= 1)
        || (key->kind == EXPR_IDENT && index->some && slice_equal(index->value, key->ident.name)))
        return (struct expr_slice_option_pair){encoded, {}};
    if (!index->some)
        *index = (struct slice_option){true, format("@ordinal{}", depth)};
    struct slice position = index->value;
    // In `for row in row.children` the list reads the outer row.
    bool reads_row = false;
    EACH (operand, expr_walk(list)) {
        const struct expr *e = *operand;
        if (e->kind == EXPR_IDENT
            && (slice_equal(e->ident.name, var) || slice_equal(e->ident.name, position)))
            reads_row = true;
    }
    struct slice_option source = {};
    if (reads_row)
        source = (struct slice_option){true, format("@source{}", depth)};
    struct expr source_list =
        reads_row ? (struct expr){EXPR_IDENT, .ident = {source.value, span}} : expr_clone(list);
    struct expr zero = {EXPR_NUMBER, .number = {0., span}};
    struct expr position_ident = {EXPR_IDENT, .ident = {position, span}};
    struct expr prefix = {
        EXPR_CALL,
        .call = {TEXT("slice"), LIST_OF(struct expr_list, source_list, zero, position_ident), span}};
    struct slice_expr_map subst = {};
    slice_expr_map_put(&subst, var, (struct expr){EXPR_IDENT, .ident = {TEXT("@prior"), span}});
    slice_expr_map_put(&subst, position, (struct expr){EXPR_IDENT, .ident = {TEXT("@at"), span}});
    struct expr prior = subst_values(key, subst);
    struct expr equal = {EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(prior), BOX(expr_clone(key)), span}};
    struct expr matches = {EXPR_ARROW, .arrow = {TEXTS(TEXT("@prior"), TEXT("@at")), BOX(equal), span}};
    struct expr same = {EXPR_CALL,
                        .call = {TEXT("filter"), LIST_OF(struct expr_list, prefix, matches), span}};
    struct expr ordinal = {EXPR_CALL, .call = {TEXT("length"), LIST_OF(struct expr_list, same), span}};
    struct template_part encoded_part = {TEMPLATE_PART_EXPR, .expr = encoded};
    struct template_part colon_d = {TEMPLATE_PART_TEXT, .text = TEXT(":d")};
    struct template_part ordinal_part = {TEMPLATE_PART_EXPR, .expr = ordinal};
    struct expr result = {
        EXPR_TEMPLATE,
        .template = {LIST_OF(struct template_part_list, encoded_part, colon_d, ordinal_part), span}};
    return (struct expr_slice_option_pair){result, source};
}

// local_ids.rs:414-427
void local_ids_bind_source(struct ast_node *node, struct slice_option source) {
    if (!source.some || node->kind != AST_NODE_EACH)
        return;
    struct syntax_span span = node->each.span;
    struct expr value = node->each.list;
    node->each.list = (struct expr){EXPR_IDENT, .ident = {source.value, span}};
    struct ast_node each = *node;
    *node = (struct ast_node){.kind = AST_NODE_LET,
                              .let = {source.value, value, LIST_OF(struct ast_node_list, each), span}};
}

static bool binds_has(struct binds binds, struct slice name) {
    return slice_list_has(binds.names, name) || (binds.index.some && slice_equal(binds.index.value, name));
}

// Whether `value` reads a name that a child list under `body`, at any depth, binds.
static bool shadows_value(struct ast_node_list body, const struct expr *value) {
    EACH (node, ast_node_walk(body))
        EACH (scope, ast_node_scoped_child_lists(*node)) {
            struct binds binds = scope->second;
            if (!binds.names.count && !binds.index.some)
                continue;
            EACH (operand, expr_walk(value))
                if ((*operand)->kind == EXPR_IDENT && binds_has(binds, (*operand)->ident.name))
                    return true;
        }
    return false;
}

// Keep the direct row element visible to collection and swipe lowering.
// Only a name shadowed on the way to a target needs a separate binding.
// local_ids.rs:431-459
struct ast_binding_option local_ids_push_key(struct expr_list *keys, struct expr value,
                                             struct ast_node_list body, bool keyed_call,
                                             struct syntax_span span) {
    bool shadowed = !keyed_call && shadows_value(body, &value);
    if (shadowed) {
        struct slice name = format("@row{}", keys->count);
        PUSH(keys, ((struct expr){EXPR_IDENT, .ident = {name, span}}));
        return (struct ast_binding_option){true, {name, value, span}};
    }
    PUSH(keys, value);
    return (struct ast_binding_option){};
}

// local_ids.rs:461-474
void local_ids_bind_key(struct ast_node_list *body, struct ast_binding_option capture) {
    if (!capture.some)
        return;
    struct ast_node_list *target = body;
    if (body->count == 1 && body->at->kind == AST_NODE_ELEMENT)
        target = &body->at->element.children;
    struct ast_node_list children = TAKE(target);
    struct ast_node let = {.kind = AST_NODE_LET,
                           .let = {capture.value.name, capture.value.expr, children, capture.value.span}};
    *target = LIST_OF(struct ast_node_list, let);
}

// local_ids.rs:476-486
struct expr local_ids_keyed(struct expr value, struct expr_list keys, struct syntax_span span) {
    if (!keys.count)
        return value;
    struct template_part_list parts = {};
    PUSH(&parts, ((struct template_part){TEMPLATE_PART_EXPR, .expr = value}));
    EACH (key, keys) {
        PUSH(&parts, ((struct template_part){TEMPLATE_PART_TEXT, .text = TEXT(":k")}));
        PUSH(&parts, ((struct template_part){TEMPLATE_PART_EXPR, .expr = expr_clone(key)}));
    }
    return (struct expr){EXPR_TEMPLATE, .template = {parts, span}};
}

// local_ids.rs:490-495
bool ast_node_has_local_id_calls(struct ast_node_list nodes) {
    EACH (node, ast_node_walk(nodes))
        if ((*node)->kind == AST_NODE_USE)
            EACH (arg, (*node)->use.args)
                if (slice_equal(arg->name, LOCAL_ID_PATH))
                    return true;
    return false;
}

// local_ids.rs:498-516
void local_ids_qualify_fill(struct ast_node_list *nodes, size_t site, struct expr_list keys) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_USE) {
            struct ast_attr *found = nullptr;
            EACH (arg, node->use.args)
                if (slice_equal(arg->name, LOCAL_ID_PATH)) {
                    found = arg;
                    break;
                }
            if (found) {
                struct template_part path_part = {TEMPLATE_PART_EXPR, .expr = found->value};
                struct template_part site_part = {TEMPLATE_PART_TEXT, .text = format(":s{}", site)};
                struct expr value = {
                    EXPR_TEMPLATE,
                    .template = {LIST_OF(struct template_part_list, path_part, site_part), node->use.span}};
                found->value = local_ids_keyed(value, keys, node->use.span);
            }
        }
        EACH (children, ast_node_child_lists_mut(node))
            local_ids_qualify_fill(*children, site, keys);
    }
}

// local_ids.rs:518-520
struct syntax_error local_ids_escape(struct syntax_span span) {
    return local_ids_error(
        span, TEXT("A localId is private. Use it only as an element's id and the argument of focus or "
                   "langOf in this component. Pass a public ID to another component."));
}
