// contract/lower/src/warnings/own_list.rs
#include "../lower.h"

// The names a `binds` shadows: its names, then its position.
static struct slice_list own_list_binds_names(struct binds binds) {
    struct slice_list names = {};
    EACH (name, binds.names)
        PUSH(&names, *name);
    if (binds.index.some)
        PUSH(&names, binds.index.value);
    return names;
}

// The type of 'e' in `scope`, unknown when it cannot be inferred.
static struct types_ty own_list_infer(const struct expr *e, const struct types_scope *scope,
                                      const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error;
    if (inference_infer(e, scope, shapes, &ty, &error))
        return ty;
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// own_list.rs:37-60
struct size_list own_list_own_receivers(struct own_list_own *self, struct slice name, size_t depth) {
    if (slice_list_has(WALKS, name))
        return LIST_OF(struct size_list, 0);
    if (depth == 0)
        return (struct size_list){};
    size_t i = 0;
    while (i < self->fns.count && !slice_equal(self->fns.at[i].name, name))
        i++;
    if (i == self->fns.count)
        return (struct size_list){};
    struct size_size_pair key = {i, depth};
    if (!size_size_pair_size_list_map_has(self->walked, key)) {
        const struct fn_decl *f = &self->fns.at[i];
        struct size_list indices = {};
        for (uint32_t p = 0; p < f->params.count; p++)
            if (own_list_own_walks(self, &f->body, f->params.at[p].name, depth - 1))
                PUSH(&indices, p);
        size_size_pair_size_list_map_put(&self->walked, key, indices);
    }
    return *size_size_pair_size_list_map_get(self->walked, key);
}

// own_list.rs:62-74
bool own_list_own_walks(struct own_list_own *self, const struct expr *e, struct slice param, size_t depth) {
    if (e->kind == EXPR_CALL) {
        struct size_list receivers = own_list_own_receivers(self, e->call.name, depth);
        for (size_t k = 0; k < receivers.count; k++) {
            size_t i = receivers.at[k];
            if (i < e->call.args.count && e->call.args.at[i].kind == EXPR_IDENT
                && slice_equal(e->call.args.at[i].ident.name, param))
                return true;
        }
    }
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
    EACH (operand, operands) {
        struct slice_list names = own_list_binds_names(operand->second);
        if (!slice_list_has(names, param) && own_list_own_walks(self, operand->first, param, depth))
            return true;
    }
    return false;
}

// own_list.rs:76-112
void own_list_own_expr(struct own_list_own *self, const struct expr *e, struct slice_slice_pair_list rows) {
    if (!rows.count)
        return;
    if (e->kind == EXPR_CALL) {
        struct size_list receivers = own_list_own_receivers(self, e->call.name, OWN_LIST_DEPTH);
        struct slice_slice_pair list = {};
        bool found = false;
        for (size_t k = 0; k < receivers.count && !found; k++) {
            size_t i = receivers.at[k];
            if (i >= e->call.args.count)
                continue;
            struct slice_slice_pair_option path = rows_path(&e->call.args.at[i]);
            if (!path.some)
                continue;
            EACH (row, rows)
                if (slice_equal(row->first, path.value.first)) {
                    list = path.value;
                    found = true;
                    break;
                }
        }
        if (found && syntax_span_set_add(&self->seen, e->call.span)) {
            bool method = slice_list_has(WALKS, e->call.name) && idioms_is_method(e->call.name);
            struct slice how = method ? format("`.{}`", e->call.name) : format("`{}(…)`", e->call.name);
            PUSH(&self->out,
                 ((struct lower_error){
                     TEXT("lower-row-own-list"),
                     format("each row of `{}` walks `{}` ({}), so a row's work grows with the list: an "
                            "update walks every row times every item, and past 65,536 list steps the "
                            "row's binding is unset; count what a row needs once, in the data module, "
                            "giving each row the field it reads (an offset, a position)",
                            list.first, list.first, how),
                     e->call.span,
                 }));
        }
    }
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
    EACH (operand, operands) {
        struct slice_list names = own_list_binds_names(operand->second);
        struct slice_slice_pair_list inner = names.count ? own_list_without(rows, names) : rows;
        own_list_own_expr(self, operand->first, inner);
    }
}

// own_list.rs:114-215
void own_list_own_nodes(struct own_list_own *self, struct ast_node_list nodes,
                        const struct types_scope *scope, struct slice_slice_pair_list rows) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_EACH: {
            own_list_own_expr(self, &node->each.list, rows);
            struct types_ty list_ty = own_list_infer(&node->each.list, scope, self->shapes);
            struct types_ty item = {.kind = TYPES_TY_UNKNOWN};
            bool short_list = false;
            if (list_ty.kind == TYPES_TY_LIST) {
                item = *list_ty.list;
            } else if (list_ty.kind == TYPES_TY_BOUNDED_LIST) {
                item = *list_ty.bounded_list.item;
                short_list = list_ty.bounded_list.maximum <= SHORT;
            }
            bool records =
                !short_list && item.kind == TYPES_TY_RECORD && slice_set_has(self->declared, item.record);
            struct slice_list binds = LIST_OF(struct slice_list, node->each.var);
            if (node->each.index.some)
                PUSH(&binds, node->each.index.value);
            // A list named by the row's own variable is another list.
            struct slice_slice_pair_list inner = own_list_without(rows, binds);
            struct slice_slice_pair_option path = rows_path(&node->each.list);
            if (path.some && records && !slice_list_has(binds, path.value.second))
                PUSH(&inner, path.value);
            struct types_scope within = types_scope_clone(scope);
            types_scope_push_each(&within, node->each.var, node->each.index, item);
            own_list_own_nodes(self, node->each.body, &within, inner);
            break;
        }
        case AST_NODE_MATCH: {
            own_list_own_expr(self, &node->match.subject, rows);
            struct types_ty subject_ty = own_list_infer(&node->match.subject, scope, self->shapes);
            struct types_ty bound = {.kind = TYPES_TY_UNKNOWN};
            if (subject_ty.kind == TYPES_TY_OPTION)
                bound = *subject_ty.option;
            struct types_scope within = types_scope_clone(scope);
            struct slice_ref_types_ty_triple some = {
                node->match.some.first, {.kind = REF_BOUND, .bound = 0}, bound};
            types_scope_push_region(&within, (struct slice_ref_types_ty_triple_option){true, some});
            own_list_own_nodes(self, node->match.some.second, &within,
                               own_list_without(rows, LIST_OF(struct slice_list, node->match.some.first)));
            struct types_scope none_scope = types_scope_clone(scope);
            types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
            own_list_own_nodes(self, node->match.none, &none_scope, rows);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct expr_ref_list exprs = ast_node_exprs(node);
            EACH (e, exprs)
                own_list_own_expr(self, *e, rows);
            EACH (arm, node->match_arms.arms) {
                struct types_scope within = types_scope_clone(scope);
                types_scope_push_region(&within, (struct slice_ref_types_ty_triple_option){});
                struct slice_list names = {};
                struct slice_list bindings = match_pattern_bindings(&arm->pattern);
                EACH (name, bindings)
                    if (!slice_is(*name, "_"))
                        PUSH(&names, *name);
                struct slice_ref_types_ty_triple_list binds = {};
                for (uint32_t i = 0; i < names.count; i++)
                    PUSH(&binds, ((struct slice_ref_types_ty_triple){
                                     names.at[i],
                                     {.kind = REF_LOCAL, .local = i},
                                     {.kind = TYPES_TY_UNKNOWN},
                                 }));
                if (binds.count)
                    types_scope_push(&within, binds);
                own_list_own_nodes(self, arm->body, &within, own_list_without(rows, names));
            }
            break;
        }
        case AST_NODE_LET: {
            own_list_own_expr(self, &node->let.value, rows);
            struct types_ty ty = own_list_infer(&node->let.value, scope, self->shapes);
            struct types_scope within = types_scope_clone(scope);
            struct slice_ref_types_ty_triple_list binds = {};
            PUSH(&binds,
                 ((struct slice_ref_types_ty_triple){node->let.name, {.kind = REF_LOCAL, .local = 0}, ty}));
            types_scope_push(&within, binds);
            own_list_own_nodes(self, node->let.body, &within,
                               own_list_without(rows, LIST_OF(struct slice_list, node->let.name)));
            break;
        }
        case AST_NODE_SECTION: {
            EACH (attr, node->section.attrs)
                own_list_own_expr(self, &attr->value, rows);
            if (node->section.when.some)
                own_list_own_expr(self, &node->section.when.value, rows);
            own_list_own_nodes(self, node->section.body, scope, rows);
            break;
        }
        default: {
            struct expr_ref_list exprs = ast_node_exprs(node);
            EACH (e, exprs)
                own_list_own_expr(self, *e, rows);
            struct ast_node_list_list children = ast_node_child_lists(node);
            EACH (child_list, children)
                own_list_own_nodes(self, *child_list, scope, rows);
            break;
        }
        }
    }
}

// own_list.rs:219-224
struct slice_slice_pair_list own_list_without(struct slice_slice_pair_list rows, struct slice_list binds) {
    struct slice_slice_pair_list out = {};
    EACH (row, rows)
        if (!slice_list_has(binds, row->second))
            PUSH(&out, *row);
    return out;
}

// own_list.rs:227-247
struct lower_error_list own_list(const struct types_checked *checked) {
    const struct ast_file *file = checked->file;
    if (!file->shapes.count)
        return (struct lower_error_list){};
    const struct ast_component *root = &checked->expanded.root;
    const struct component_types *types = FIRST(checked->types.components);
    if (!types)
        return (struct lower_error_list){};
    struct slice_set declared = {};
    EACH (shape, file->shapes)
        slice_set_add(&declared, shape->name);
    struct own_list_own own = {
        .fns = file->fns,
        .shapes = &checked->types.shapes,
        .declared = declared,
    };
    struct types_scope scope = types_component_scope(&checked->types, root, types);
    own_list_own_nodes(&own, root->view, &scope, (struct slice_slice_pair_list){});
    return own.out;
}
