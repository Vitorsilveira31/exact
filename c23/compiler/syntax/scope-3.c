// contract/syntax/src/scope.rs
#include "syntax.h"

static bool call_in_scope(struct syntax_scope_scope *scope, struct slice name) {
    return scope_kind_slice_pair_slice_map_has(scope->names,
                                               (struct scope_kind_slice_pair){SCOPE_KIND_CALL, name});
}

// The qualifier of a variant pattern is renamed when it names a call in scope (scope.rs:1045-1051).
static bool rename_qualifier(struct syntax_scope_scope *scope, struct match_pattern *pattern,
                             struct syntax_span span, struct syntax_error *error) {
    if (pattern->kind != MATCH_PATTERN_VARIANT || !pattern->variant.qualifier.some)
        return true;
    struct slice *qualifier = &pattern->variant.qualifier.value;
    if (!call_in_scope(scope, *qualifier))
        return true;
    return syntax_scope_scope_rename(scope, SCOPE_KIND_CALL, qualifier, span, error);
}

// scope.rs:957-1068
bool rewriter_stmts(struct rewriter *self, struct stmt_list *stmts, struct syntax_error *error) {
    size_t mark = self->locals.count;
    EACH (stmt, *stmts) {
        switch (stmt->kind) {
        case STMT_LET:
            TRY(rewriter_expr(self, &stmt->let.expr, error));
            rewriter_bind(self, LIST_OF(struct slice_list, stmt->let.name));
            break;
        case STMT_ASSIGN:
            TRY(rewriter_expr(self, &stmt->assign.expr, error));
            break;
        // A send that answers nothing is a statement (LLP 1133.004 D5).
        case STMT_COMMAND: {
            if (self->command)
                self->command(self->command_context, stmt->command.name);
            if (self->dials) {
                bool declared = rewriter_callable(self, TEXT("setDial"));
                dials_words_write(self->dials, &stmt->command.name, &stmt->command.args, stmt->command.span,
                                  declared);
            }
            rewriter_source(self, stmt->command.name, stmt->command.span);
            syntax_scope_scope_rename_source(self->scope, &stmt->command.name, (struct expr_list){},
                                             stmt->command.span);
            if (self->targets.some && slice_is(stmt->command.name, "focus")
                && stmt->command.args.count == 1) {
                bool is_private;
                TRY(rewriter_private_target(self, &stmt->command.args.at[0], false, &is_private, error));
                if (is_private)
                    continue;
            }
            EACH (arg, stmt->command.args) {
                if (arg->kind == EXPR_CALL && !self->dials) {
                    TRY(rewriter_call(self, &arg->call.name, &arg->call.args, arg->call.span,
                                      (struct syntax_span_option){true, stmt->command.span}, error));
                } else {
                    TRY(rewriter_expr(self, arg, error));
                }
            }
            break;
        }
        case STMT_SEND:
            rewriter_source(self, stmt->send.source, stmt->send.span);
            syntax_scope_scope_rename_source(self->scope, &stmt->send.source, stmt->send.args,
                                             stmt->send.span);
            TRY(rewriter_exprs(self, &stmt->send.args, error));
            if (stmt->send.key.some)
                TRY(rewriter_expr(self, &stmt->send.key.value, error));
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            TRY(rewriter_expr(self, &stmt->if_.cond, error));
            TRY(rewriter_stmts(self, &stmt->if_.then, error));
            TRY(rewriter_stmts(self, &stmt->if_.otherwise, error));
            break;
        case STMT_MATCH: {
            TRY(rewriter_expr(self, &stmt->match.subject, error));
            size_t inner = rewriter_bind(self, LIST_OF(struct slice_list, stmt->match.some.first));
            TRY(rewriter_stmts(self, &stmt->match.some.second, error));
            rewriter_unbind(self, inner);
            TRY(rewriter_stmts(self, &stmt->match.none, error));
            break;
        }
        case STMT_MATCH_ARMS:
            TRY(rewriter_expr(self, &stmt->match_arms.subject, error));
            if (stmt->match_arms.outcome && stmt->match_arms.outcome->gate)
                TRY(rewriter_expr(self, stmt->match_arms.outcome->gate, error));
            EACH (arm, stmt->match_arms.arms) {
                TRY(rename_qualifier(self->scope, &arm->pattern, arm->span, error));
                size_t inner = rewriter_bind(self, match_pattern_bindings(&arm->pattern));
                TRY(rewriter_stmts(self, &arm->body, error));
                rewriter_unbind(self, inner);
            }
            break;
        // The parser never makes a call (LLP 1089); expansion does, after every file is in one scope.
        case STMT_CALL:
            TRY(rewriter_exprs(self, &stmt->call.args, error));
            TRY(rewriter_stmts(self, &stmt->call.body, error));
            break;
        }
    }
    rewriter_unbind(self, mark);
    return true;
}

// scope.rs:1070-1198
bool rewriter_nodes(struct rewriter *self, struct ast_node_list *nodes, struct syntax_error *error) {
    EACH (node, *nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice_option to =
                syntax_scope_scope_get(self->scope, SCOPE_KIND_COMPONENT, node->element.tag);
            if (to.some)
                node->element.tag = to.value;
            EACH (value, node->element.positional) {
                if (!controls_is_positional_keyword(node->element.tag, value))
                    TRY(rewriter_expr(self, value, error));
            }
            TRY(rewriter_element_attrs(self, (struct slice_option){true, node->element.tag},
                                       &node->element.attrs, error));
            TRY(rewriter_nodes(self, &node->element.children, error));
            break;
        }
        case AST_NODE_USE: {
            TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &node->use.name, node->use.span,
                                          error));
            // A component's argument is a value: `class`, `animation`
            // and the like are the child's props. A size names styles.
            bool sized = slice_set_has(*self->scope->sized, node->use.name);
            EACH (arg, node->use.args) {
                if (sized && slice_is(arg->name, "style"))
                    TRY(rewriter_style_list(self, &arg->value, error));
                else
                    TRY(rewriter_expr(self, &arg->value, error));
            }
            TRY(rewriter_region_nodes(self, (struct slice_option){true, node->use.name}, &node->use.children,
                                      error));
            break;
        }
        case AST_NODE_CHILDREN:
            break;
        case AST_NODE_WHEN:
            TRY(rewriter_expr(self, &node->when.cond, error));
            TRY(rewriter_nodes(self, &node->when.then, error));
            TRY(rewriter_nodes(self, &node->when.otherwise, error));
            break;
        case AST_NODE_EACH: {
            TRY(rewriter_expr(self, &node->each.list, error));
            struct binds var = {LIST_OF(struct slice_list, node->each.var), node->each.index};
            size_t mark = rewriter_bind(self, binds_iter(var));
            TRY(rewriter_expr(self, &node->each.key, error));
            TRY(rewriter_region_nodes(self, (struct slice_option){}, &node->each.body, error));
            rewriter_unbind(self, mark);
            break;
        }
        case AST_NODE_MATCH: {
            TRY(rewriter_expr(self, &node->match.subject, error));
            size_t mark = rewriter_bind(self, LIST_OF(struct slice_list, node->match.some.first));
            TRY(rewriter_nodes(self, &node->match.some.second, error));
            rewriter_unbind(self, mark);
            TRY(rewriter_nodes(self, &node->match.none, error));
            break;
        }
        case AST_NODE_MATCH_ARMS:
            TRY(rewriter_expr(self, &node->match_arms.subject, error));
            if (node->match_arms.outcome && node->match_arms.outcome->gate)
                TRY(rewriter_expr(self, node->match_arms.outcome->gate, error));
            EACH (arm, node->match_arms.arms) {
                TRY(rename_qualifier(self->scope, &arm->pattern, arm->span, error));
                size_t mark = rewriter_bind(self, match_pattern_bindings(&arm->pattern));
                TRY(rewriter_nodes(self, &arm->body, error));
                rewriter_unbind(self, mark);
            }
            break;
        case AST_NODE_LET: {
            TRY(rewriter_expr(self, &node->let.value, error));
            size_t mark = rewriter_bind(self, LIST_OF(struct slice_list, node->let.name));
            TRY(rewriter_nodes(self, &node->let.body, error));
            rewriter_unbind(self, mark);
            break;
        }
        case AST_NODE_WITH_STYLE:
            TRY(rewriter_attrs(self, &node->with_style.attrs, error));
            TRY(rewriter_nodes(self, &node->with_style.body, error));
            break;
        case AST_NODE_SECTION:
            TRY(rewriter_attrs(self, &node->section.attrs, error));
            if (node->section.when.some)
                TRY(rewriter_expr(self, &node->section.when.value, error));
            TRY(rewriter_nodes(self, &node->section.body, error));
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    return true;
}

// scope.rs:1200-1202
bool rewriter_attrs(struct rewriter *self, struct ast_attr_list *attrs, struct syntax_error *error) {
    return rewriter_element_attrs(self, (struct slice_option){}, attrs, error);
}

// scope.rs:1207-1246
// `canvas` owns `surface` (lower/src/lib.rs): only there is a
// `surface=name(args)` head the drawing module's; on any other element
// or component argument it is a call like any other.
bool rewriter_element_attrs(struct rewriter *self, struct slice_option tag, struct ast_attr_list *attrs,
                            struct syntax_error *error) {
    EACH (a, *attrs) {
        struct slice name = a->name;
        slice_strip_prefix(a->name, WIDTH_PREFIX, &name);
        if (slice_is(name, "id") && tag.some && self->targets.some) {
            bool is_private;
            TRY(rewriter_private_target(self, &a->value, true, &is_private, error));
            if (is_private)
                continue;
        }
        if (slice_is(name, "class") || slice_equal(name, STYLE_LIST_ATTR)) {
            TRY(rewriter_style_list(self, &a->value, error));
            continue;
        }
        if (slice_in(name, "animation", "-exact-exit-animation")) {
            TRY(rewriter_animation(self, &a->value, true, error));
        } else if (slice_in(name, "animation-name", "animationName")) {
            TRY(rewriter_animation(self, &a->value, false, error));
        } else if (slice_in(name, "animation-timeline", "animationTimeline")) {
            TRY(rewriter_timeline(self, &a->value, error));
        } else if (slice_is(name, "surface") && tag.some && slice_is(tag.value, "canvas")) {
            // `surface=name(args)`: the name is the drawing module's, not
            // a function (types/checks.rs); only its arguments are Contract.
            // A package's surface is a name `use` brings.
            if (a->value.kind == EXPR_CALL) {
                struct slice_option to =
                    syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, a->value.call.name);
                if (to.some && slice_set_has(*self->scope->modules, to.value))
                    a->value.call.name = to.value;
                TRY(rewriter_exprs(self, &a->value.call.args, error));
            }
            continue;
        }
        TRY(rewriter_expr(self, &a->value, error));
    }
    return true;
}

// scope.rs:1248-1253
bool rewriter_exprs(struct rewriter *self, struct expr_list *exprs, struct syntax_error *error) {
    EACH (e, *exprs)
        TRY(rewriter_expr(self, e, error));
    return true;
}

// scope.rs:1255-1357
bool rewriter_expr(struct rewriter *self, struct expr *e, struct syntax_error *error) {
    if (self->targets.some) {
        bool is_private;
        TRY(rewriter_private_target(self, e, false, &is_private, error));
        if (is_private) {
            *error = local_ids_escape(expr_span(e));
            return false;
        }
    }
    if (self->dials) {
        bool set = e->kind == EXPR_CALL && slice_is(e->call.name, "setDial")
                   && !rewriter_callable(self, TEXT("setDial"));
        bool handler = rewriter_callable(self, TEXT("dial"));
        if ((set && dials_words_written_as_value(self->dials, e))
            || dials_words_read(self->dials, e, handler))
            return true;
    }
    switch (e->kind) {
    case EXPR_IDENT: {
        struct slice name = e->ident.name;
        if (rewriter_local(self, name))
            return true;
        if (self->data.some && slice_set_has(self->data.value, name)) {
            e->ident.name = format("{}@", name);
            return true;
        }
        struct slice_option to = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, name);
        if (to.some) {
            if (slice_set_has(*self->scope->data_bindings, to.value) && !slice_equal(to.value, name))
                e->ident.name = to.value;
            return true;
        }
        const struct elsewhere *elsewhere = syntax_scope_scope_elsewhere(self->scope, SCOPE_KIND_CALL, name);
        if (elsewhere
            && (slice_set_has(*self->scope->data_bindings, elsewhere->declared)
                || slice_set_has(*self->scope->data_bindings, name))) {
            struct slice_option resolved = {};
            TRY(syntax_scope_scope_resolve(self->scope, SCOPE_KIND_CALL, name, e->ident.span, &resolved,
                                           error));
        }
        return true;
    }
    case EXPR_CALL:
        return rewriter_call(self, &e->call.name, &e->call.args, e->call.span, (struct syntax_span_option){},
                             error);
    case EXPR_TYPED:
        TRY(rewriter_expr(self, e->typed.value, error));
        return rewriter_ty(self, &e->typed.type, error);
    case EXPR_PARSE_ID: {
        struct slice_option to = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, e->parse_id.entity);
        if (to.some && slice_set_has(*self->scope->shapes, to.value))
            TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &e->parse_id.entity, e->parse_id.span,
                                          error));
        return rewriter_expr(self, e->parse_id.expr, error);
    }
    case EXPR_ENUM_VARIANT:
        if (call_in_scope(self->scope, e->enum_variant.enum_name))
            TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &e->enum_variant.enum_name,
                                          e->enum_variant.span, error));
        return rewriter_exprs(self, &e->enum_variant.args, error);
    case EXPR_RECORD_UPDATE:
        TRY(rewriter_expr(self, e->record_update.base, error));
        return rewriter_exprs(self, &e->record_update.fields, error);
    case EXPR_ENUM_MATCH:
        TRY(rewriter_expr(self, e->enum_match.subject, error));
        if (e->enum_match.outcome && e->enum_match.outcome->gate)
            TRY(rewriter_expr(self, e->enum_match.outcome->gate, error));
        EACH (arm, e->enum_match.arms) {
            TRY(rename_qualifier(self->scope, &arm->pattern, arm->span, error));
            size_t mark = rewriter_bind(self, match_pattern_bindings(&arm->pattern));
            TRY(rewriter_expr(self, &arm->body, error));
            rewriter_unbind(self, mark);
        }
        return true;
    default: {
        struct expr_mut_binds_pair_list operands = expr_scoped_operands_mut(e);
        EACH (operand, operands) {
            size_t mark = rewriter_bind(self, binds_iter(operand->second));
            TRY(rewriter_expr(self, operand->first, error));
            rewriter_unbind(self, mark);
        }
        return true;
    }
    }
}
