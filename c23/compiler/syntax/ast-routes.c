// contract/syntax/src/ast_routes.rs
#include "syntax.h"

// ast_routes.rs:23-31
void route_param_kind_ast_put(struct builder *b, const struct route_param_kind_ast *self) {
    switch (self->kind) {
    case ROUTE_PARAM_KIND_AST_TEXT:
        put(b, TEXT("string"));
        break;
    case ROUTE_PARAM_KIND_AST_SAFE_UINT:
        put(b, TEXT("uint"));
        break;
    case ROUTE_PARAM_KIND_AST_SAFE_INT:
        put(b, TEXT("int"));
        break;
    case ROUTE_PARAM_KIND_AST_BOOL:
        put(b, TEXT("bool"));
        break;
    case ROUTE_PARAM_KIND_AST_ENUM:
        put(b, self->enum_);
        break;
    }
}

// ast_routes.rs:107-112
bool routes_decl_visible_in(const struct routes_decl *self, struct slice component, bool root) {
    if (root)
        return true;
    EACH (row, self->rows)
        if (row->component.some && slice_equal(row->component.value, component))
            return true;
    return false;
}

// Pushes the screens that a `shell`, `pending` or `empty` field of `fields` names.
static void routes_push_field_components(struct ast_attr_list fields,
                                         struct slice_syntax_span_pair_list *out) {
    EACH (field, fields) {
        if (!slice_in(field->name, "shell", "pending", "empty") || field->value.kind != EXPR_IDENT)
            continue;
        PUSH(out, {field->value.ident.name, field->span});
    }
}

// ast_routes.rs:115-130
struct slice_syntax_span_pair_list routes_decl_components(const struct routes_decl *self) {
    struct slice_syntax_span_pair_list out = {};
    EACH (row, self->rows)
        if (row->component.some)
            PUSH(&out, {row->component.value, row->span});
    routes_push_field_components(self->fields, &out);
    EACH (row, self->rows)
        routes_push_field_components(row->fields, &out);
    return out;
}

// ast_routes.rs:184-202
struct route_param_option route_decl_param(const struct route_decl *self, struct slice name) {
    static const struct route_param_kind_ast text = {ROUTE_PARAM_KIND_AST_TEXT};
    struct slice_list parts = slice_split(self->pattern, TEXT("/"));
    bool captured = false;
    EACH (part, parts) {
        struct slice rest;
        if (slice_strip_prefix(*part, TEXT(":"), &rest) && slice_equal(rest, name)) {
            captured = true;
            break;
        }
    }
    if (captured) {
        const struct route_path_param_decl *typed = nullptr;
        EACH (p, self->path_params)
            if (slice_equal(p->name, name)) {
                typed = p;
                break;
            }
        return (struct route_param_option){
            true,
            {.kind = typed ? &typed->kind : &text,
             .default_value = {},
             .is_query = false,
             .span = typed ? typed->span : self->span},
        };
    }
    const struct route_query_param_decl *query = nullptr;
    EACH (q, self->query_params)
        if (slice_equal(q->name, name)) {
            query = q;
            break;
        }
    if (!query)
        return (struct route_param_option){};
    return (struct route_param_option){
        true,
        {.kind = &query->kind, .default_value = query->default_value, .is_query = true, .span = query->span},
    };
}
