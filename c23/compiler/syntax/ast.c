// contract/syntax/src/ast.rs
#include "syntax.h"

// ast.rs:56-60
struct syntax_span_syntax_span_pair_option name_spans_expression(const struct name_spans *self,
                                                                 const struct expr *expr) {
    struct u32_option id = expr_expression_id(expr);
    if (!id.some)
        return (struct syntax_span_syntax_span_pair_option){};
    const struct syntax_span_syntax_span_pair_list *spans =
        u32_syntax_span_syntax_span_pair_list_map_get(self->expressions.value, expr_site(expr).source_id);
    size_t index = id.value - 1;
    if (!spans || index >= spans->count)
        return (struct syntax_span_syntax_span_pair_option){};
    return (struct syntax_span_syntax_span_pair_option){true, spans->at[index]};
}

// ast.rs:64-85
bool name_spans_extend(struct name_spans *self, struct name_spans other, uint32_t *error) {
    EACH (e, other.expressions.value)
        if (u32_syntax_span_syntax_span_pair_list_map_has(self->expressions.value, e->key)) {
            *error = e->key;
            return false;
        }
    EACH (e, other.extents)
        syntax_span_syntax_span_map_put(&self->extents, e->key, e->value);
    EACH (e, other.names)
        syntax_span_syntax_span_map_put(&self->names, e->key, e->value);
    EACH (e, other.sources)
        syntax_span_syntax_span_map_put(&self->sources, e->key, e->value);
    EACH (e, other.margin_values)
        syntax_span_syntax_span_slice_pair_map_put(&self->margin_values, e->key, e->value);
    EACH (e, other.expressions.value)
        u32_syntax_span_syntax_span_pair_list_map_put(&self->expressions.value, e->key, e->value);
    if (other.collections) {
        if (!self->collections)
            self->collections = NEW(struct collection_syntax);
        EXTEND(&self->collections->declarations, other.collections->declarations);
        EACH (e, other.collections->writes)
            syntax_span_collection_write_map_put(&self->collections->writes, e->key, e->value);
        EXTEND(&self->collections->reads, other.collections->reads);
    }
    if (other.vnext)
        v_next_syntax_extend(name_spans_vnext_mut(self), *other.vnext);
    return true;
}

// ast.rs:88-90
struct syntax_span name_spans_name(const struct name_spans *self, struct syntax_span span) {
    const struct syntax_span *name = syntax_span_syntax_span_map_get(self->names, span);
    return name ? *name : span;
}

// ast.rs:101-103
const struct ast_attr *authored_attribute_attribute(const struct authored_attribute *self) {
    return self->attribute;
}

// ast.rs:106-111
struct syntax_span_syntax_span_pair_option authored_attribute_condition_range(
    const struct authored_attribute *self) {
    if (self->attribute->value.kind != EXPR_TERNARY)
        return (struct syntax_span_syntax_span_pair_option){};
    return name_spans_expression(self->ranges, self->attribute->value.ternary.condition);
}

// ast.rs:116-129
struct authored_attribute_list ast_file_authored_attributes(const struct ast_file *self) {
    struct authored_attribute_list out = {};
    EACH (component, self->components)
        EACH (node, ast_node_walk(component->view))
            if ((*node)->kind == AST_NODE_ELEMENT)
                EACH (attribute, (*node)->element.attrs)
                    PUSH(&out, {attribute, &self->names});
    return out;
}

static void ast_file_remap_span(void *context, struct syntax_span *span) {
    span->source_id = *(uint32_t *)context;
}

// ast.rs:232-235
void ast_file_remap_source_id(struct ast_file *self, uint32_t source_id) {
    ast_file_visit_spans(self, ast_file_remap_span, &source_id);
}

// ast.rs:239-252
struct slice ast_file_unknown_component_message(const struct ast_file *self, struct slice name) {
    struct slice_list names = {};
    EACH (component, self->components)
        PUSH(&names, format("`{}`", component->name));
    struct slice choices = names.count ? format("declared components: {}", slice_join(names, TEXT(", ")))
                                       : TEXT("no components are declared");
    return format("unknown component `{}`; {}", name, choices);
}

// ast.rs:368-370
struct slice use_name_local(const struct use_name *self) {
    return self->alias.some ? self->alias.value : self->name;
}

// ast.rs:457-462
void id_carrier_put(struct builder *b, enum id_carrier self) {
    put(b, self == ID_CARRIER_STRING ? TEXT("string") : TEXT("number"));
}

// ast.rs:497-504
bool type_expr_contains_enum(const struct type_expr *self) {
    switch (self->kind) {
    case TYPE_EXPR_ENUM:
        return true;
    case TYPE_EXPR_OPTION:
        return type_expr_contains_enum(self->option.item);
    case TYPE_EXPR_LIST:
        return type_expr_contains_enum(self->list.item);
    case TYPE_EXPR_BOUNDED_LIST:
        return type_expr_contains_enum(self->bounded_list.item);
    case TYPE_EXPR_ACTION:
        if (self->action.params.some)
            EACH (param, self->action.params.value)
                if (type_expr_contains_enum(param))
                    return true;
        return false;
    default:
        return false;
    }
}

// ast.rs:506-517
struct syntax_span type_expr_span(const struct type_expr *self) {
    switch (self->kind) {
    case TYPE_EXPR_ENUM:
        return self->enum_.span;
    case TYPE_EXPR_ID:
        return self->id.span;
    case TYPE_EXPR_NAMED:
        return self->named.span;
    case TYPE_EXPR_OPTION:
        return self->option.span;
    case TYPE_EXPR_LIST:
        return self->list.span;
    case TYPE_EXPR_BOUNDED_LIST:
        return self->bounded_list.span;
    case TYPE_EXPR_ACTION:
        return self->action.span;
    case TYPE_EXPR_INFER:
        return self->infer;
    }
    UNREACHABLE("type expression kind");
}

// ast.rs:578-580
struct ast_binding_ref_list ast_component_provider_bindings(const struct ast_component *self) {
    struct ast_binding_ref_list out = {};
    EACH (binding, self->provides)
        PUSH(&out, binding);
    EACH (binding, self->exposes)
        PUSH(&out, binding);
    return out;
}

// ast.rs:583-588
struct ast_binding_ref_list ast_component_bindings(const struct ast_component *self) {
    struct ast_binding_ref_list out = {};
    EACH (binding, self->states)
        PUSH(&out, binding);
    EACH (binding, self->derives)
        PUSH(&out, binding);
    EXTEND(&out, ast_component_provider_bindings(self));
    return out;
}

// ast.rs:592-598
struct slice ast_component_declared_name(const struct ast_component *self) {
    struct slice before = {}, after = {};
    if (self->params.identity.some
        && slice_rsplit_once(self->params.identity.value, TEXT("#"), &before, &after))
        return after;
    return self->name;
}

// ast.rs:602-611
struct slice ast_component_missing_props_message(const struct ast_component *self,
                                                 struct ast_attr_list args) {
    struct slice_list missing = {};
    EACH (prop, self->props) {
        bool given = false;
        EACH (arg, args)
            given |= slice_equal(arg->name, prop->name);
        if (syntax_ast_param_is_authored(prop) && !given)
            PUSH(&missing, format("`{}`", prop->name));
    }
    return format("`{}` needs {}", self->name, slice_join(missing, TEXT(", ")));
}

// ast.rs:624-626
bool ast_component_persists(const struct ast_component *self, struct slice name) {
    EACH (persist, self->persist)
        if (slice_equal(persist->name, name))
            return true;
    return false;
}

// ast.rs:743-745
struct slice_syntax_span_pair_ref_list mutation_decl_continuations(const struct mutation_decl *self) {
    struct slice_syntax_span_pair_ref_list out = {};
    if (self->then.some)
        PUSH(&out, &self->then.value);
    if (self->failed.some)
        PUSH(&out, &self->failed.value);
    return out;
}

// Every effect of `stmts`, through every branch; `call` is the outermost call made through, if any.
static void effects_walk(struct stmt_list stmts, struct slice_syntax_span_pair_option call,
                         struct effect_list *out) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_ASSIGN:
            PUSH(out, {stmt->assign.target, stmt->assign.span, false, false, call});
            break;
        case STMT_SEND:
            PUSH(out, {stmt->send.target, stmt->send.span, true, stmt->send.key.some, call});
            break;
        case STMT_IF:
            effects_walk(stmt->if_.then, call, out);
            effects_walk(stmt->if_.otherwise, call, out);
            break;
        case STMT_MATCH:
            effects_walk(stmt->match.some.second, call, out);
            effects_walk(stmt->match.none, call, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                effects_walk(arm->body, call, out);
            break;
        case STMT_CALL: {
            // The outermost call keeps the name it was made through.
            struct slice_syntax_span_pair_option inner = call;
            if (!inner.some)
                inner = (struct slice_syntax_span_pair_option){true, {stmt->call.action, stmt->call.span}};
            effects_walk(stmt->call.body, inner, out);
            break;
        }
        case STMT_LET:
        case STMT_COMMAND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// ast.rs:808-855
struct effect_list ast_action_effects(const struct ast_action *self) {
    struct effect_list out = {};
    effects_walk(self->body, (struct slice_syntax_span_pair_option){}, &out);
    return out;
}

// ast.rs:988-999
struct stmt stmt_rename_resource(const struct stmt *self, struct slice (*rename)(void *context, struct slice),
                                 void *context) {
    struct stmt result = stmt_clone(self);
    struct slice *target = nullptr;
    switch (result.kind) {
    case STMT_REFRESH:
        target = &result.refresh.target;
        break;
    case STMT_MORE:
        target = &result.more.target;
        break;
    case STMT_RETRY:
        target = &result.retry.target;
        break;
    default:
        break;
    }
    if (target)
        *target = rename(context, *target);
    return result;
}

// ast.rs:1002-1007
const struct expr *stmt_send_key(const struct stmt *self) {
    return self->kind == STMT_SEND && self->send.key.some ? &self->send.key.value : nullptr;
}

// ast.rs:1010-1024
struct syntax_span stmt_span(const struct stmt *self) {
    switch (self->kind) {
    case STMT_LET:
        return self->let.span;
    case STMT_ASSIGN:
        return self->assign.span;
    case STMT_COMMAND:
        return self->command.span;
    case STMT_SEND:
        return self->send.span;
    case STMT_REFRESH:
        return self->refresh.span;
    case STMT_MORE:
        return self->more.span;
    case STMT_RETRY:
        return self->retry.span;
    case STMT_IF:
        return self->if_.span;
    case STMT_MATCH:
        return self->match.span;
    case STMT_MATCH_ARMS:
        return self->match_arms.span;
    case STMT_CALL:
        return self->call.span;
    }
    UNREACHABLE("statement kind");
}

// ast.rs:1217-1219
bool ast_node_is_keyed_use(const struct ast_node *self) {
    return self->kind == AST_NODE_EACH && slice_starts(self->each.var, AST_NODE_USE_BINDER);
}

// ast.rs:1222-1238
struct syntax_span ast_node_span(const struct ast_node *self) {
    switch (self->kind) {
    case AST_NODE_ELEMENT:
        return self->element.span;
    case AST_NODE_USE:
        return self->use.span;
    case AST_NODE_CHILDREN:
        return self->children.span;
    case AST_NODE_WHEN:
        return self->when.span;
    case AST_NODE_EACH:
        return self->each.span;
    case AST_NODE_MATCH:
        return self->match.span;
    case AST_NODE_MATCH_ARMS:
        return self->match_arms.span;
    case AST_NODE_EMPTY:
        return self->empty;
    case AST_NODE_HOLE:
        return self->hole;
    case AST_NODE_LET:
        return self->let.span;
    case AST_NODE_WITH_STYLE:
        return self->with_style.span;
    case AST_NODE_SECTION:
        return self->section.span;
    case AST_NODE_SLOT:
        return self->slot.span;
    }
    UNREACHABLE("view node kind");
}
