// contract/types/src/collections/bindings.rs
#include "../types.h"

// The collections and the names of one component, which the checks read.
struct bindings_scope {
    const struct collections *self;
    const struct slice_syntax_span_map *results;
};

// bindings.rs:11-32
static bool bindings_bind(const struct bindings_scope *s, struct slice name, struct syntax_span at,
                          struct syntax_span_option action, struct type_error *error) {
    const struct syntax_span *found = slice_syntax_span_map_get(*s->results, name);
    if (!found || found->source_id != at.source_id)
        return true;
    struct syntax_span site = *found;
    const struct collection_write *write = syntax_span_collection_write_map_get(s->self->writes, site);
    struct syntax_span span;
    struct slice message;
    if (action.some && syntax_span_equal(action.value, write->action)) {
        span = write->result.value.second;
        message = format("`{}` is already visible here; choose a distinct write result name", name);
    } else {
        span = at;
        message = format("`{}` already names a write at {}; choose a distinct local name", name,
                         syntax_span_text(site));
    }
    *error = type_error_new(TEXT("type-write-result-name"), message, span);
    return false;
}

// bindings.rs:60, the closure `check`: a binding with no action
static bool bindings_check(void *context, struct slice name, struct syntax_span at,
                           struct type_error *error) {
    return bindings_bind(context, name, at, (struct syntax_span_option){}, error);
}

// bindings.rs:33, the closure `named`
static struct syntax_span bindings_named(void *context, struct syntax_span at) {
    const struct bindings_scope *s = context;
    const struct syntax_span *name = syntax_span_syntax_span_map_get(s->self->names, at);
    return name ? *name : at;
}

// bindings.rs:34-59, the closure `expression`
static bool bindings_expression(void *context, const struct expr *expr, struct type_error *error) {
    struct bindings_scope *s = context;
    EACH (walked, expr_walk(expr)) {
        const struct expr *e = *walked;
        switch (e->kind) {
        case EXPR_MATCH:
            if (!bindings_bind(s, e->match.var, bindings_named(s, expr_span(e)),
                               (struct syntax_span_option){}, error))
                return false;
            break;
        case EXPR_ENUM_MATCH:
            EACH (arm, e->enum_match.arms) {
                EACH (name, match_pattern_bindings(&arm->pattern)) {
                    if (!slice_is(*name, "_")
                        && !bindings_bind(s, *name, arm->span, (struct syntax_span_option){}, error))
                        return false;
                }
            }
            break;
        case EXPR_ARROW:
            EACH (name, e->arrow.params) {
                if (!bindings_bind(s, *name, expr_span(e), (struct syntax_span_option){}, error))
                    return false;
            }
            break;
        default:
            break;
        }
    }
    return true;
}

// bindings.rs:7-155
bool collections_check_bindings(const struct collections *self, const struct ast_component *component,
                                struct type_error *error) {
    const struct slice_syntax_span_map *results =
        syntax_span_slice_syntax_span_map_map_get(self->results, component->span);
    if (!results)
        return true;
    struct bindings_scope s = {self, results};
    EACH (action, component->actions) {
        EACH (param, action->params) {
            if (!bindings_bind(&s, param->name, param->span, (struct syntax_span_option){true, action->span},
                               error))
                return false;
        }
        EACH (req, action->requires) {
            if (!bindings_expression(&s, &req->expr, error))
                return false;
        }
        if (!collections_bindings_statements(action->body, bindings_check, &s, bindings_expression, &s,
                                             bindings_named, &s, error))
            return false;
    }
    struct ast_node_ref_list nodes = ast_node_walk(component->view);
    EACH (walked, nodes) {
        const struct ast_node *node = *walked;
        switch (node->kind) {
        case AST_NODE_EACH: {
            struct syntax_span at = bindings_named(&s, node->each.span);
            if (node->each.index.some) {
                if (!bindings_check(&s, node->each.var, bindings_named(&s, at), error))
                    return false;
                if (!bindings_check(&s, node->each.index.value, at, error))
                    return false;
            } else if (!bindings_check(&s, node->each.var, at, error)) {
                return false;
            }
            break;
        }
        case AST_NODE_MATCH:
            if (!bindings_check(&s, node->match.some.first, bindings_named(&s, node->match.span), error))
                return false;
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms) {
                EACH (name, match_pattern_bindings(&arm->pattern)) {
                    if (!slice_is(*name, "_") && !bindings_check(&s, *name, arm->span, error))
                        return false;
                }
            }
            break;
        case AST_NODE_LET:
            if (!bindings_check(&s, node->let.name, node->let.span, error))
                return false;
            break;
        default:
            break;
        }
        EACH (e, ast_node_exprs(node)) {
            if (!bindings_expression(&s, *e, error))
                return false;
        }
    }
    EACH (resource, component->resources) {
        if (resource->each.some) {
            const struct resource_each *each = &resource->each.value;
            if (!bindings_check(&s, each->item, bindings_named(&s, each->span), error))
                return false;
            if (!bindings_expression(&s, &each->list, error))
                return false;
            if (each->key.some && !bindings_expression(&s, &each->key.value, error))
                return false;
        }
        if (resource->pages.some) {
            const struct resource_pages *pages = &resource->pages.value;
            if (!bindings_check(&s, pages->cursor, pages->span, error))
                return false;
            if (!bindings_check(&s, pages->page, pages->span, error))
                return false;
            if (pages->prev.some && !bindings_check(&s, pages->prev.value, pages->span, error))
                return false;
            if (!bindings_expression(&s, &pages->next, error))
                return false;
        }
        EACH (arg, resource->args) {
            if (!bindings_expression(&s, arg, error))
                return false;
        }
        if (resource->gate.some && !bindings_expression(&s, &resource->gate.value, error))
            return false;
        if (resource->placeholder.some) {
            EACH (arg, resource->placeholder.value.args) {
                if (!bindings_expression(&s, arg, error))
                    return false;
            }
        }
    }
    struct ast_binding_ref_list binding_refs = ast_component_bindings(component);
    EACH (binding, binding_refs) {
        if (!bindings_expression(&s, &(*binding)->expr, error))
            return false;
    }
    EACH (requirement, component->requires) {
        if (!bindings_expression(&s, &requirement->expr, error))
            return false;
    }
    EACH (task, component->tasks) {
        if (!bindings_expression(&s, &task->timer.first, error))
            return false;
        if (task->gate.some && !bindings_expression(&s, &task->gate.value, error))
            return false;
        if (task->key.some && !bindings_expression(&s, &task->key.value, error))
            return false;
        EACH (option, task->options) {
            if (!bindings_expression(&s, &option->second, error))
                return false;
        }
    }
    EACH (sequence, component->sequences) {
        if (!bindings_expression(&s, &sequence->tracks, error))
            return false;
        if (sequence->gate.some && !bindings_expression(&s, &sequence->gate.value, error))
            return false;
        if (sequence->key.some && !bindings_expression(&s, &sequence->key.value, error))
            return false;
        EACH (option, sequence->options) {
            if (!bindings_expression(&s, &option->second, error))
                return false;
        }
    }
    EACH (property, component->properties) {
        EACH (line, property->lines) {
            if (line->form.kind == PROPERTY_FORM_EXPR && !bindings_expression(&s, &line->form.expr, error))
                return false;
        }
    }
    return true;
}

// bindings.rs:158-220
bool collections_bindings_statements(
    struct stmt_list stmts,
    bool (*binding)(void *context, struct slice, struct syntax_span, struct type_error *error),
    void *binding_context, bool (*expression)(void *context, const struct expr *, struct type_error *error),
    void *expression_context, struct syntax_span (*named)(void *context, struct syntax_span),
    void *named_context, struct type_error *error) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_LET:
            if (!binding(binding_context, stmt->let.name, stmt->let.span, error))
                return false;
            if (!expression(expression_context, &stmt->let.expr, error))
                return false;
            break;
        case STMT_ASSIGN:
            if (!expression(expression_context, &stmt->assign.expr, error))
                return false;
            break;
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_CALL: {
            struct expr_list args = stmt->kind == STMT_COMMAND ? stmt->command.args
                                    : stmt->kind == STMT_SEND  ? stmt->send.args
                                                               : stmt->call.args;
            EACH (arg, args) {
                if (!expression(expression_context, arg, error))
                    return false;
            }
            const struct expr *key = stmt_send_key(stmt);
            if (key && !expression(expression_context, key, error))
                return false;
            break;
        }
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            if (!expression(expression_context, &stmt->if_.cond, error))
                return false;
            if (!collections_bindings_statements(stmt->if_.then, binding, binding_context, expression,
                                                 expression_context, named, named_context, error))
                return false;
            if (!collections_bindings_statements(stmt->if_.otherwise, binding, binding_context, expression,
                                                 expression_context, named, named_context, error))
                return false;
            break;
        case STMT_MATCH:
            if (!expression(expression_context, &stmt->match.subject, error))
                return false;
            if (!binding(binding_context, stmt->match.some.first, named(named_context, stmt->match.span),
                         error))
                return false;
            if (!collections_bindings_statements(stmt->match.some.second, binding, binding_context,
                                                 expression, expression_context, named, named_context, error))
                return false;
            if (!collections_bindings_statements(stmt->match.none, binding, binding_context, expression,
                                                 expression_context, named, named_context, error))
                return false;
            break;
        case STMT_MATCH_ARMS: {
            if (!expression(expression_context, &stmt->match_arms.subject, error))
                return false;
            const struct outcome_subject *outcome = stmt->match_arms.outcome;
            if (outcome && outcome->gate && !expression(expression_context, outcome->gate, error))
                return false;
            EACH (arm, stmt->match_arms.arms) {
                EACH (name, match_pattern_bindings(&arm->pattern)) {
                    if (!slice_is(*name, "_") && !binding(binding_context, *name, arm->span, error))
                        return false;
                }
                if (!collections_bindings_statements(arm->body, binding, binding_context, expression,
                                                     expression_context, named, named_context, error))
                    return false;
            }
            break;
        }
        }
    }
    return true;
}
