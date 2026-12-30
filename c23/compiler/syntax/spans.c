// contract/syntax/src/spans.rs
// Visits every source range, nested expressions and types included.
#include "syntax.h"

void fetch_assertion_visit_spans(struct fetch_assertion *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    (void)self;
    (void)visit;
    (void)context;
}

void name_spans_visit_spans(struct name_spans *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    {
        // A moved key can sort elsewhere.
        struct syntax_span_syntax_span_map old0 = TAKE(&self->extents);
        EACH (entry, old0) {
            visit(context, &entry->key);
            visit(context, &entry->value);
            syntax_span_syntax_span_map_put(&self->extents, entry->key, entry->value);
        }
    }
    {
        // A moved key can sort elsewhere.
        struct syntax_span_syntax_span_map old0 = TAKE(&self->names);
        EACH (entry, old0) {
            visit(context, &entry->key);
            visit(context, &entry->value);
            syntax_span_syntax_span_map_put(&self->names, entry->key, entry->value);
        }
    }
    {
        // A moved key can sort elsewhere.
        struct syntax_span_syntax_span_map old0 = TAKE(&self->sources);
        EACH (entry, old0) {
            visit(context, &entry->key);
            visit(context, &entry->value);
            syntax_span_syntax_span_map_put(&self->sources, entry->key, entry->value);
        }
    }
    {
        // A moved key can sort elsewhere.
        struct syntax_span_syntax_span_slice_pair_map old0 = TAKE(&self->margin_values);
        EACH (entry, old0) {
            visit(context, &entry->key);
            visit(context, &entry->value.first);
            syntax_span_syntax_span_slice_pair_map_put(&self->margin_values, entry->key, entry->value);
        }
    }
    expression_ranges_visit_spans(&self->expressions, visit, context);
    if (self->collections)
        collection_syntax_visit_spans(self->collections, visit, context);
    if (self->vnext)
        v_next_syntax_visit_spans(self->vnext, visit, context);
}

void collection_syntax_visit_spans(struct collection_syntax *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->declarations) {
        collection_decl_visit_spans(item, visit, context);
    }
    {
        // A moved key can sort elsewhere.
        struct syntax_span_collection_write_map old0 = TAKE(&self->writes);
        EACH (entry, old0) {
            visit(context, &entry->key);
            collection_write_visit_spans(&entry->value, visit, context);
            syntax_span_collection_write_map_put(&self->writes, entry->key, entry->value);
        }
    }
    EACH (item, self->reads) {
        visit(context, &(*item));
    }
}

void collection_decl_visit_spans(struct collection_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->shape_span);
    visit(context, &self->key_kw_span);
    if (self->second_key.some) {
        visit(context, &self->second_key.value.second);
    }
    visit(context, &self->order_span);
    visit(context, &self->span);
    visit(context, &self->origin_span);
    if (self->served.some) {
        served_from_visit_spans(&self->served.value, visit, context);
    }
    if (self->partition.some) {
        collection_partition_visit_spans(&self->partition.value, visit, context);
    }
    visit(context, &self->key_span);
    EACH (item, self->field_paths) {
        collection_field_path_visit_spans(item, visit, context);
    }
}

void collection_partition_visit_spans(struct collection_partition *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void collection_field_path_visit_spans(struct collection_field_path *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->field_span);
    visit(context, &self->pointer_span);
}

void served_from_visit_spans(struct served_from *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
    EACH (item, self->arguments) {
        expr_visit_spans(item, visit, context);
    }
}

void collection_write_visit_spans(struct collection_write *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->action);
    visit(context, &self->target_span);
    visit(context, &self->op_span);
    if (self->result.some) {
        visit(context, &self->result.value.second);
    }
}

void ast_file_visit_spans(struct ast_file *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    name_spans_visit_spans(&self->names, visit, context);
    if (self->routes.some) {
        routes_decl_visit_spans(&self->routes.value, visit, context);
    }
    EACH (item, self->uses) {
        use_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->fonts) {
        font_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->sounds) {
        sound_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->shapes) {
        ast_shape_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->enums) {
        ast_enum_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->styles) {
        style_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->decorations) {
        style_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->atoms) {
        style_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->keyframes) {
        keyframes_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->timelines) {
        timeline_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->color_profiles) {
        color_profile_decl_visit_spans(item, visit, context);
    }
    if (self->theme.some) {
        theme_decl_visit_spans(&self->theme.value, visit, context);
    }
    if (self->design.some) {
        design_source_visit_spans(&self->design.value, visit, context);
    }
    EACH (item, self->package_designs) {
        design_source_visit_spans(item, visit, context);
    }
    EACH (item, self->fns) {
        fn_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->sources) {
        source_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->modules) {
        module_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->tests) {
        test_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->properties) {
        property_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->launch) {
        test_steps_step_visit_spans(item, visit, context);
    }
    EACH (item, self->components) {
        ast_component_visit_spans(item, visit, context);
    }
    if (self->members.some) {
        ast_component_visit_spans(&self->members.value, visit, context);
    }
    EACH (item, self->deferred) {
        deferred_visit_spans(item, visit, context);
    }
}

void keyframes_decl_visit_spans(struct keyframes_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->frames) {
        keyframe_decl_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void timeline_decl_visit_spans(struct timeline_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void color_profile_decl_visit_spans(struct color_profile_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->attrs) {
        ast_attr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void theme_decl_visit_spans(struct theme_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->entries) {
        ast_attr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void design_source_visit_spans(struct design_source *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    (void)self;
    (void)visit;
    (void)context;
}

void keyframe_decl_visit_spans(struct keyframe_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->attrs) {
        ast_attr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void routes_decl_visit_spans(struct routes_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->fields) {
        ast_attr_visit_spans(item, visit, context);
    }
    EACH (item, self->rows) {
        route_decl_visit_spans(item, visit, context);
    }
    EACH (entry, self->fragments) {
        visit(context, &entry->value.first);
        EACH (item2, entry->value.second) {
            visit(context, &(*item2));
        }
    }
    EACH (item, self->unused_rows) {
        route_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->redirects) {
        route_redirect_decl_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void route_decl_visit_spans(struct route_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    if (self->mount.some) {
        visit(context, &self->mount.value);
    }
    EACH (item, self->path_params) {
        route_path_param_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->query_params) {
        route_query_param_decl_visit_spans(item, visit, context);
    }
    if (self->guard.some) {
        route_guard_decl_visit_spans(&self->guard.value, visit, context);
    }
    EACH (item, self->fields) {
        ast_attr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void route_path_param_decl_visit_spans(struct route_path_param_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void route_query_param_decl_visit_spans(struct route_query_param_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void route_redirect_decl_visit_spans(struct route_redirect_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->typed_params) {
        route_path_param_decl_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void route_guard_decl_visit_spans(struct route_guard_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    expr_visit_spans(&self->condition, visit, context);
    visit(context, &self->span);
}

void font_decl_visit_spans(struct font_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->faces) {
        font_face_decl_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void sound_decl_visit_spans(struct sound_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void font_face_decl_visit_spans(struct font_face_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void drag_leg_visit_spans(struct drag_leg *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->during) {
        during_op_visit_spans(item, visit, context);
    }
}

void test_decl_visit_spans(struct test_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->steps) {
        test_steps_step_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void property_decl_visit_spans(struct property_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
    EACH (item, self->lines) {
        property_line_visit_spans(item, visit, context);
    }
}

void property_line_visit_spans(struct property_line *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
    property_form_visit_spans(&self->form, visit, context);
}

void fn_decl_visit_spans(struct fn_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->params) {
        syntax_ast_param_visit_spans(item, visit, context);
    }
    type_expr_visit_spans(&self->ret, visit, context);
    expr_visit_spans(&self->body, visit, context);
    visit(context, &self->span);
}

void source_decl_visit_spans(struct source_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->params) {
        syntax_ast_param_visit_spans(item, visit, context);
    }
    type_expr_visit_spans(&self->shape, visit, context);
    EACH (item, self->lines) {
        source_line_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void source_line_visit_spans(struct source_line *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void module_decl_visit_spans(struct module_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->options) {
        ast_field_visit_spans(item, visit, context);
    }
    EACH (item, self->words) {
        platform_words_visit_spans(item, visit, context);
    }
    if (self->answers.some) {
        type_expr_visit_spans(&self->answers.value, visit, context);
    }
    EACH (item, self->args) {
        type_expr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void platform_words_visit_spans(struct platform_words *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->words) {
        ast_field_visit_spans(item, visit, context);
    }
}

void use_decl_visit_spans(struct use_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->names) {
        use_name_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void use_name_visit_spans(struct use_name *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void style_decl_visit_spans(struct style_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->params) {
        syntax_ast_param_visit_spans(item, visit, context);
    }
    EACH (item, self->attrs) {
        ast_attr_visit_spans(item, visit, context);
    }
    EACH (item, self->media) {
        ast_attr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void ast_shape_decl_visit_spans(struct ast_shape_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->fields) {
        ast_field_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void ast_enum_decl_visit_spans(struct ast_enum_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->variants) {
        variant_decl_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void variant_decl_visit_spans(struct variant_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->fields) {
        ast_field_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void outcome_subject_visit_spans(struct outcome_subject *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    if (self->gate)
        expr_visit_spans(self->gate, visit, context);
}

void enum_match_arm_visit_spans(struct enum_match_arm *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    expr_visit_spans(&self->body, visit, context);
    visit(context, &self->span);
}

void view_match_arm_visit_spans(struct view_match_arm *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->body) {
        ast_node_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void stmt_match_arm_visit_spans(struct stmt_match_arm *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->body) {
        stmt_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void ast_field_visit_spans(struct ast_field *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    type_expr_visit_spans(&self->ty, visit, context);
    visit(context, &self->span);
}

void binding_pair_visit_spans(struct binding_pair *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void ast_component_visit_spans(struct ast_component *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->props) {
        syntax_ast_param_visit_spans(item, visit, context);
    }
    if (self->binding)
        binding_pair_visit_spans(self->binding, visit, context);
    EACH (item, self->injects) {
        syntax_ast_param_visit_spans(item, visit, context);
    }
    EACH (item, self->provides) {
        ast_binding_visit_spans(item, visit, context);
    }
    EACH (item, self->exposes) {
        ast_binding_visit_spans(item, visit, context);
    }
    EACH (item, self->states) {
        ast_binding_visit_spans(item, visit, context);
    }
    EACH (item, self->persist) {
        persist_visit_spans(item, visit, context);
    }
    EACH (item, self->derives) {
        ast_binding_visit_spans(item, visit, context);
    }
    EACH (item, self->resources) {
        resource_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->mutations) {
        mutation_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->actions) {
        ast_action_visit_spans(item, visit, context);
    }
    EACH (item, self->tools) {
        tool_visit_spans(item, visit, context);
    }
    EACH (item, self->requires) {
        requires_clause_visit_spans(item, visit, context);
    }
    EACH (item, self->properties) {
        property_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->tasks) {
        task_visit_spans(item, visit, context);
    }
    EACH (item, self->sequences) {
        sequence_visit_spans(item, visit, context);
    }
    EACH (item, self->view) {
        ast_node_visit_spans(item, visit, context);
    }
    syntax_params_params_visit_spans(&self->params, visit, context);
    anatomy_visit_spans(&self->anatomy, visit, context);
    members_members_visit_spans(&self->members, visit, context);
    visit(context, &self->span);
}

void requires_clause_visit_spans(struct requires_clause *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    expr_visit_spans(&self->expr, visit, context);
    visit(context, &self->span);
}

void tool_visit_spans(struct tool *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->action.second);
    if (self->returns.some) {
        expr_visit_spans(&self->returns.value, visit, context);
    }
    if (self->fails.some) {
        expr_visit_spans(&self->fails.value, visit, context);
    }
    if (self->available.some) {
        expr_visit_spans(&self->available.value, visit, context);
    }
    visit(context, &self->span);
}

void members_members_visit_spans(struct members_members *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->lines) {
        members_line_visit_spans(item, visit, context);
    }
}

void deferred_visit_spans(struct deferred *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    syntax_error_visit_spans(&self->error, visit, context);
}

void syntax_error_visit_spans(struct syntax_error *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void members_line_visit_spans(struct members_line *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void anatomy_visit_spans(struct anatomy *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->parts) {
        part_decl_visit_spans(item, visit, context);
    }
    EACH (item, self->marks) {
        mark_visit_spans(item, visit, context);
    }
}

void part_decl_visit_spans(struct part_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->groups) {
        visit(context, &(*item).second);
    }
    visit(context, &self->span);
}

void mark_visit_spans(struct mark *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
    visit(context, &self->node);
}

void syntax_params_params_visit_spans(struct syntax_params_params *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->list) {
        component_param_visit_spans(item, visit, context);
    }
}

void component_param_visit_spans(struct component_param *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->default_span);
    EACH (item, self->attrs) {
        param_attr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void param_attr_visit_spans(struct param_attr *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void sequence_visit_spans(struct sequence *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    if (self->gate.some) {
        expr_visit_spans(&self->gate.value, visit, context);
    }
    if (self->key.some) {
        expr_visit_spans(&self->key.value, visit, context);
    }
    expr_visit_spans(&self->tracks, visit, context);
    EACH (item, self->options) {
        expr_visit_spans(&(*item).second, visit, context);
        visit(context, &(*item).third);
    }
    if (self->ended.some) {
        visit(context, &self->ended.value.second);
    }
    visit(context, &self->span);
}

void persist_visit_spans(struct persist *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    visit(context, &self->span);
}

void ast_binding_visit_spans(struct ast_binding *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    expr_visit_spans(&self->expr, visit, context);
    visit(context, &self->span);
}

void resource_decl_visit_spans(struct resource_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->args) {
        expr_visit_spans(item, visit, context);
    }
    type_expr_visit_spans(&self->shape, visit, context);
    if (self->placeholder.some) {
        placeholder_visit_spans(&self->placeholder.value, visit, context);
    }
    if (self->each.some) {
        resource_each_visit_spans(&self->each.value, visit, context);
    }
    if (self->pages.some) {
        resource_pages_visit_spans(&self->pages.value, visit, context);
    }
    if (self->gate.some) {
        expr_visit_spans(&self->gate.value, visit, context);
    }
    visit(context, &self->span);
}

void resource_pages_visit_spans(struct resource_pages *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    type_expr_visit_spans(&self->cursor_ty, visit, context);
    EACH (item, self->params) {
        visit(context, &(*item));
    }
    expr_visit_spans(&self->next, visit, context);
    visit(context, &self->span);
}

void resource_each_visit_spans(struct resource_each *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    expr_visit_spans(&self->list, visit, context);
    if (self->key.some) {
        expr_visit_spans(&self->key.value, visit, context);
    }
    visit(context, &self->span);
}

void placeholder_visit_spans(struct placeholder *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->args) {
        expr_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void mutation_decl_visit_spans(struct mutation_decl *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    type_expr_visit_spans(&self->shape, visit, context);
    EACH (item, self->refreshes) {
        visit(context, &(*item).second);
    }
    if (self->then.some) {
        visit(context, &self->then.value.second);
    }
    if (self->failed.some) {
        visit(context, &self->failed.value.second);
    }
    visit(context, &self->span);
}

void syntax_ast_param_visit_spans(struct syntax_ast_param *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    if (self->ty.some) {
        type_expr_visit_spans(&self->ty.value, visit, context);
    }
    visit(context, &self->span);
}

void ast_action_visit_spans(struct ast_action *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (item, self->params) {
        syntax_ast_param_visit_spans(item, visit, context);
    }
    EACH (item, self->requires) {
        requires_clause_visit_spans(item, visit, context);
    }
    EACH (item, self->body) {
        stmt_visit_spans(item, visit, context);
    }
    visit(context, &self->span);
}

void task_visit_spans(struct task *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    if (self->gate.some) {
        expr_visit_spans(&self->gate.value, visit, context);
    }
    if (self->key.some) {
        expr_visit_spans(&self->key.value, visit, context);
    }
    expr_visit_spans(&self->timer.first, visit, context);
    visit(context, &self->timer.third);
    EACH (item, self->options) {
        expr_visit_spans(&(*item).second, visit, context);
        visit(context, &(*item).third);
    }
    visit(context, &self->span);
}

void ast_attr_visit_spans(struct ast_attr *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    expr_visit_spans(&self->value, visit, context);
    visit(context, &self->span);
}

void test_steps_step_visit_spans(struct test_steps_step *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case TEST_STEPS_STEP_BURST:
        EACH (item, self->burst.steps) {
            test_steps_step_visit_spans(item, visit, context);
        }
        visit(context, &self->burst.span);
        break;
    case TEST_STEPS_STEP_TAP:
        visit(context, &self->tap.span);
        break;
    case TEST_STEPS_STEP_TAP_REFUSAL:
        visit(context, &self->tap_refusal.span);
        break;
    case TEST_STEPS_STEP_DRAG:
        EACH (item, self->drag.during) {
            during_op_visit_spans(item, visit, context);
        }
        EACH (item, self->drag.path) {
            drag_leg_visit_spans(item, visit, context);
        }
        visit(context, &self->drag.span);
        break;
    case TEST_STEPS_STEP_SIZE:
        visit(context, &self->size.span);
        break;
    case TEST_STEPS_STEP_STORED:
        visit(context, &self->stored.span);
        break;
    case TEST_STEPS_STEP_STORED_SECRET:
        visit(context, &self->stored_secret.span);
        break;
    case TEST_STEPS_STEP_EXPECT_STORED_SECRET:
        visit(context, &self->expect_stored_secret.span);
        break;
    case TEST_STEPS_STEP_EPOCH:
        visit(context, &self->epoch.span);
        break;
    case TEST_STEPS_STEP_TIME_ZONE:
        visit(context, &self->time_zone.span);
        break;
    case TEST_STEPS_STEP_AT:
        visit(context, &self->at.span);
        break;
    case TEST_STEPS_STEP_LOCALE:
        visit(context, &self->locale.span);
        break;
    case TEST_STEPS_STEP_PREFER:
        visit(context, &self->prefer.span);
        break;
    case TEST_STEPS_STEP_BEFORE_DATA:
        visit(context, &self->before_data.span);
        break;
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        visit(context, &self->answer_events.span);
        break;
    case TEST_STEPS_STEP_ANSWER_FETCH:
        visit(context, &self->answer_fetch.span);
        break;
    case TEST_STEPS_STEP_FAIL_FETCH:
        visit(context, &self->fail_fetch.span);
        break;
    case TEST_STEPS_STEP_ANSWER_CALL:
        visit(context, &self->answer_call.span);
        break;
    case TEST_STEPS_STEP_FAIL_CALL:
        visit(context, &self->fail_call.span);
        break;
    case TEST_STEPS_STEP_FAIL_SECRET:
        visit(context, &self->fail_secret.span);
        break;
    case TEST_STEPS_STEP_DEFER_SEND:
        visit(context, &self->defer_send.span);
        break;
    case TEST_STEPS_STEP_RELEASE_SEND:
        visit(context, &self->release_send.span);
        break;
    case TEST_STEPS_STEP_EMIT:
        visit(context, &self->emit.span);
        break;
    case TEST_STEPS_STEP_RELEASE_EMIT:
        visit(context, &self->release_emit.span);
        break;
    case TEST_STEPS_STEP_DEFER_FETCH:
        visit(context, &self->defer_fetch.span);
        break;
    case TEST_STEPS_STEP_RELEASE_FETCH:
        visit(context, &self->release_fetch.span);
        break;
    case TEST_STEPS_STEP_DEFER_CALL:
        visit(context, &self->defer_call.span);
        break;
    case TEST_STEPS_STEP_RELEASE_CALL:
        visit(context, &self->release_call.span);
        break;
    case TEST_STEPS_STEP_PASS_FETCH:
        visit(context, &self->pass_fetch.span);
        break;
    case TEST_STEPS_STEP_REQUEST:
        visit(context, &self->request.span);
        break;
    case TEST_STEPS_STEP_FRESH:
        visit(context, &self->fresh.span);
        break;
    case TEST_STEPS_STEP_SEED:
        visit(context, &self->seed.span);
        break;
    case TEST_STEPS_STEP_TYPE:
        visit(context, &self->type.span);
        break;
    case TEST_STEPS_STEP_TYPE_REFUSAL:
        visit(context, &self->type_refusal.span);
        break;
    case TEST_STEPS_STEP_KEY:
        visit(context, &self->key.span);
        break;
    case TEST_STEPS_STEP_PICK:
        visit(context, &self->pick.span);
        break;
    case TEST_STEPS_STEP_AUTHORIZE:
        visit(context, &self->authorize.span);
        break;
    case TEST_STEPS_STEP_CLIPBOARD:
        visit(context, &self->clipboard.span);
        break;
    case TEST_STEPS_STEP_CLOCK:
        visit(context, &self->clock.span);
        break;
    case TEST_STEPS_STEP_ROTATE:
        visit(context, &self->rotate.span);
        break;
    case TEST_STEPS_STEP_FOLD:
        visit(context, &self->fold.span);
        break;
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT:
        visit(context, &self->keyboard_height.span);
        break;
    case TEST_STEPS_STEP_AWAIT_KEYBOARD:
        visit(context, &self->await_keyboard.span);
        break;
    case TEST_STEPS_STEP_RESIZE:
        visit(context, &self->resize.span);
        break;
    case TEST_STEPS_STEP_SCREENSHOT:
        visit(context, &self->screenshot.span);
        break;
    case TEST_STEPS_STEP_SCREENSHOT_REGION:
        visit(context, &self->screenshot_region.span);
        break;
    case TEST_STEPS_STEP_EXPECT_REFUSAL:
        visit(context, &self->expect_refusal.span);
        break;
    case TEST_STEPS_STEP_EXPECT_TREE:
        visit(context, &self->expect_tree.span);
        break;
    case TEST_STEPS_STEP_EXPECT_DISABLED:
        visit(context, &self->expect_disabled.span);
        break;
    case TEST_STEPS_STEP_EXPECT_FOCUSED:
        visit(context, &self->expect_focused.span);
        break;
    case TEST_STEPS_STEP_REMEMBER_LAYOUT:
        visit(context, &self->remember_layout.span);
        break;
    case TEST_STEPS_STEP_EXPECT_LAYOUT:
        visit(context, &self->expect_layout.span);
        break;
    case TEST_STEPS_STEP_EXPECT_TEXT:
        visit(context, &self->expect_text.span);
        break;
    case TEST_STEPS_STEP_DISMISS_BROWSER:
        visit(context, &self->dismiss_browser.span);
        break;
    case TEST_STEPS_STEP_SCROLL:
        visit(context, &self->scroll.span);
        break;
    case TEST_STEPS_STEP_EXPECT_SENT:
        expr_visit_spans(&self->expect_sent.value, visit, context);
        visit(context, &self->expect_sent.span);
        break;
    case TEST_STEPS_STEP_EXPECT_NAME:
        visit(context, &self->expect_name.span);
        break;
    case TEST_STEPS_STEP_EXPECT_DRAG:
        visit(context, &self->expect_drag.span);
        break;
    case TEST_STEPS_STEP_RELOAD:
        visit(context, &self->reload.span);
        break;
    case TEST_STEPS_STEP_CLOSE:
        visit(context, &self->close.span);
        break;
    case TEST_STEPS_STEP_BACK:
        visit(context, &self->back.span);
        break;
    case TEST_STEPS_STEP_EXPECT_STATE:
        expr_visit_spans(&self->expect_state.value, visit, context);
        visit(context, &self->expect_state.span);
        break;
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION:
        visit(context, &self->expect_media_session.span);
        break;
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION_ACTION:
        visit(context, &self->expect_media_session_action.span);
        break;
    case TEST_STEPS_STEP_EXPECT_SOUND:
        visit(context, &self->expect_sound.span);
        break;
    case TEST_STEPS_STEP_EXPECT_WAKELOCK:
        visit(context, &self->expect_wakelock.span);
        break;
    case TEST_STEPS_STEP_MIDI:
        visit(context, &self->midi.span);
        break;
    case TEST_STEPS_STEP_PERF:
        EACH (item, self->perf.steps) {
            test_steps_step_visit_spans(item, visit, context);
        }
        visit(context, &self->perf.span);
        break;
    case TEST_STEPS_STEP_EXPECT_PERF:
        visit(context, &self->expect_perf.span);
        break;
    case TEST_STEPS_STEP_EXPECT_FETCH:
        fetch_assertion_visit_spans(&self->expect_fetch.assertion, visit, context);
        visit(context, &self->expect_fetch.span);
        break;
    case TEST_STEPS_STEP_EXPECT_REQUEST:
        visit(context, &self->expect_request.span);
        break;
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
        visit(context, &self->expect_no_requests.span);
        break;
    case TEST_STEPS_STEP_EXPECT_NO_FAILURES:
        visit(context, &self->expect_no_failures.span);
        break;
    default:
        break;
    }
}

void stmt_visit_spans(struct stmt *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case STMT_LET:
        expr_visit_spans(&self->let.expr, visit, context);
        visit(context, &self->let.span);
        break;
    case STMT_ASSIGN:
        expr_visit_spans(&self->assign.expr, visit, context);
        visit(context, &self->assign.span);
        break;
    case STMT_COMMAND:
        EACH (item, self->command.args) {
            expr_visit_spans(item, visit, context);
        }
        visit(context, &self->command.span);
        break;
    case STMT_SEND:
        EACH (item, self->send.args) {
            expr_visit_spans(item, visit, context);
        }
        if (self->send.key.some) {
            expr_visit_spans(&self->send.key.value, visit, context);
        }
        visit(context, &self->send.span);
        break;
    case STMT_REFRESH:
        visit(context, &self->refresh.span);
        break;
    case STMT_MORE:
        visit(context, &self->more.span);
        break;
    case STMT_RETRY:
        visit(context, &self->retry.span);
        break;
    case STMT_IF:
        expr_visit_spans(&self->if_.cond, visit, context);
        EACH (item, self->if_.then) {
            stmt_visit_spans(item, visit, context);
        }
        EACH (item, self->if_.otherwise) {
            stmt_visit_spans(item, visit, context);
        }
        visit(context, &self->if_.span);
        break;
    case STMT_MATCH:
        expr_visit_spans(&self->match.subject, visit, context);
        EACH (item, self->match.some.second) {
            stmt_visit_spans(item, visit, context);
        }
        EACH (item, self->match.none) {
            stmt_visit_spans(item, visit, context);
        }
        visit(context, &self->match.span);
        break;
    case STMT_MATCH_ARMS:
        expr_visit_spans(&self->match_arms.subject, visit, context);
        if (self->match_arms.outcome)
            outcome_subject_visit_spans(self->match_arms.outcome, visit, context);
        EACH (item, self->match_arms.arms) {
            stmt_match_arm_visit_spans(item, visit, context);
        }
        visit(context, &self->match_arms.span);
        break;
    case STMT_CALL:
        EACH (item, self->call.args) {
            expr_visit_spans(item, visit, context);
        }
        EACH (item, self->call.body) {
            stmt_visit_spans(item, visit, context);
        }
        if (self->call.binding.some) {
            visit(context, &self->call.binding.value);
        }
        visit(context, &self->call.span);
        break;
    default:
        break;
    }
}

void ast_node_visit_spans(struct ast_node *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case AST_NODE_ELEMENT:
        EACH (item, self->element.positional) {
            expr_visit_spans(item, visit, context);
        }
        EACH (item, self->element.attrs) {
            ast_attr_visit_spans(item, visit, context);
        }
        EACH (item, self->element.children) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->element.span);
        break;
    case AST_NODE_USE:
        EACH (item, self->use.args) {
            ast_attr_visit_spans(item, visit, context);
        }
        EACH (item, self->use.children) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->use.span);
        break;
    case AST_NODE_CHILDREN:
        visit(context, &self->children.span);
        break;
    case AST_NODE_WHEN:
        expr_visit_spans(&self->when.cond, visit, context);
        EACH (item, self->when.then) {
            ast_node_visit_spans(item, visit, context);
        }
        EACH (item, self->when.otherwise) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->when.span);
        break;
    case AST_NODE_EACH:
        expr_visit_spans(&self->each.list, visit, context);
        expr_visit_spans(&self->each.key, visit, context);
        EACH (item, self->each.body) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->each.span);
        break;
    case AST_NODE_MATCH:
        expr_visit_spans(&self->match.subject, visit, context);
        EACH (item, self->match.some.second) {
            ast_node_visit_spans(item, visit, context);
        }
        EACH (item, self->match.none) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->match.span);
        break;
    case AST_NODE_MATCH_ARMS:
        expr_visit_spans(&self->match_arms.subject, visit, context);
        if (self->match_arms.outcome)
            outcome_subject_visit_spans(self->match_arms.outcome, visit, context);
        EACH (item, self->match_arms.arms) {
            view_match_arm_visit_spans(item, visit, context);
        }
        visit(context, &self->match_arms.span);
        break;
    case AST_NODE_EMPTY:
        visit(context, &self->empty);
        break;
    case AST_NODE_HOLE:
        visit(context, &self->hole);
        break;
    case AST_NODE_LET:
        expr_visit_spans(&self->let.value, visit, context);
        EACH (item, self->let.body) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->let.span);
        break;
    case AST_NODE_WITH_STYLE:
        EACH (item, self->with_style.attrs) {
            ast_attr_visit_spans(item, visit, context);
        }
        EACH (item, self->with_style.body) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->with_style.span);
        break;
    case AST_NODE_SECTION:
        EACH (item, self->section.attrs) {
            ast_attr_visit_spans(item, visit, context);
        }
        if (self->section.when.some) {
            expr_visit_spans(&self->section.when.value, visit, context);
        }
        EACH (item, self->section.body) {
            ast_node_visit_spans(item, visit, context);
        }
        visit(context, &self->section.span);
        break;
    case AST_NODE_SLOT:
        visit(context, &self->slot.span);
        break;
    default:
        break;
    }
}

void type_expr_visit_spans(struct type_expr *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case TYPE_EXPR_ENUM:
        visit(context, &self->enum_.span);
        break;
    case TYPE_EXPR_ID:
        visit(context, &self->id.span);
        break;
    case TYPE_EXPR_NAMED:
        visit(context, &self->named.span);
        break;
    case TYPE_EXPR_OPTION:
        type_expr_visit_spans(self->option.item, visit, context);
        visit(context, &self->option.span);
        break;
    case TYPE_EXPR_LIST:
        type_expr_visit_spans(self->list.item, visit, context);
        visit(context, &self->list.span);
        break;
    case TYPE_EXPR_BOUNDED_LIST:
        type_expr_visit_spans(self->bounded_list.item, visit, context);
        visit(context, &self->bounded_list.span);
        break;
    case TYPE_EXPR_ACTION:
        if (self->action.params.some) {
            EACH (item, self->action.params.value) {
                type_expr_visit_spans(item, visit, context);
            }
        }
        visit(context, &self->action.span);
        break;
    case TYPE_EXPR_INFER:
        visit(context, &self->infer);
        break;
    default:
        break;
    }
}

void template_part_visit_spans(struct template_part *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case TEMPLATE_PART_EXPR:
        expr_visit_spans(&self->expr, visit, context);
        break;
    default:
        break;
    }
}

void expr_visit_spans(struct expr *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case EXPR_NUMBER:
        visit(context, &self->number.span);
        break;
    case EXPR_STR:
        visit(context, &self->str.span);
        break;
    case EXPR_TEMPLATE:
        EACH (item, self->template.parts) {
            template_part_visit_spans(item, visit, context);
        }
        visit(context, &self->template.span);
        break;
    case EXPR_BOOL:
        visit(context, &self->bool_.span);
        break;
    case EXPR_NONE:
        visit(context, &self->none);
        break;
    case EXPR_LIST:
        EACH (item, self->list.items) {
            expr_visit_spans(item, visit, context);
        }
        visit(context, &self->list.span);
        break;
    case EXPR_SOME:
        expr_visit_spans(self->some.value, visit, context);
        visit(context, &self->some.span);
        break;
    case EXPR_IDENT:
        visit(context, &self->ident.span);
        break;
    case EXPR_MEMBER:
        expr_visit_spans(self->member.base, visit, context);
        visit(context, &self->member.span);
        break;
    case EXPR_RECORD_UPDATE:
        expr_visit_spans(self->record_update.base, visit, context);
        EACH (item, self->record_update.fields) {
            expr_visit_spans(item, visit, context);
        }
        visit(context, &self->record_update.span);
        break;
    case EXPR_CALL:
        EACH (item, self->call.args) {
            expr_visit_spans(item, visit, context);
        }
        visit(context, &self->call.span);
        break;
    case EXPR_NAMED_ARG:
        expr_visit_spans(self->named_arg.value, visit, context);
        visit(context, &self->named_arg.span);
        break;
    case EXPR_UNARY:
        expr_visit_spans(self->unary.operand, visit, context);
        visit(context, &self->unary.span);
        break;
    case EXPR_BINARY:
        expr_visit_spans(self->binary.left, visit, context);
        expr_visit_spans(self->binary.right, visit, context);
        visit(context, &self->binary.span);
        break;
    case EXPR_TERNARY:
        expr_visit_spans(self->ternary.condition, visit, context);
        expr_visit_spans(self->ternary.yes, visit, context);
        expr_visit_spans(self->ternary.no, visit, context);
        visit(context, &self->ternary.span);
        break;
    case EXPR_MATCH:
        expr_visit_spans(self->match.subject, visit, context);
        expr_visit_spans(self->match.some, visit, context);
        expr_visit_spans(self->match.none, visit, context);
        visit(context, &self->match.span);
        break;
    case EXPR_PARSE_ID:
        expr_visit_spans(self->parse_id.expr, visit, context);
        visit(context, &self->parse_id.span);
        break;
    case EXPR_ENUM_VARIANT:
        EACH (item, self->enum_variant.args) {
            expr_visit_spans(item, visit, context);
        }
        visit(context, &self->enum_variant.span);
        break;
    case EXPR_ENUM_MATCH:
        expr_visit_spans(self->enum_match.subject, visit, context);
        if (self->enum_match.outcome)
            outcome_subject_visit_spans(self->enum_match.outcome, visit, context);
        EACH (item, self->enum_match.arms) {
            enum_match_arm_visit_spans(item, visit, context);
        }
        visit(context, &self->enum_match.span);
        break;
    case EXPR_HOLE:
        visit(context, &self->hole);
        break;
    case EXPR_OUTCOME_IS:
        expr_visit_spans(self->outcome_is.subject, visit, context);
        visit(context, &self->outcome_is.span);
        break;
    case EXPR_ARROW:
        expr_visit_spans(self->arrow.body, visit, context);
        visit(context, &self->arrow.span);
        break;
    case EXPR_LET:
        expr_visit_spans(self->let.value, visit, context);
        expr_visit_spans(self->let.body, visit, context);
        visit(context, &self->let.span);
        break;
    case EXPR_TYPED:
        expr_visit_spans(self->typed.value, visit, context);
        type_expr_visit_spans(&self->typed.type, visit, context);
        visit(context, &self->typed.span);
        break;
    default:
        break;
    }
}

void property_form_visit_spans(struct property_form *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case PROPERTY_FORM_EXPR:
        expr_visit_spans(&self->expr, visit, context);
        break;
    default:
        break;
    }
}

void during_op_visit_spans(struct during_op *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    switch (self->kind) {
    case DURING_OP_EXPECT:
        test_steps_step_visit_spans(self->expect, visit, context);
        break;
    default:
        break;
    }
}

struct syntax_span test_steps_step_span(const struct test_steps_step *self) {
    switch (self->kind) {
    case TEST_STEPS_STEP_BURST:
        return self->burst.span;
    case TEST_STEPS_STEP_TAP:
        return self->tap.span;
    case TEST_STEPS_STEP_TAP_REFUSAL:
        return self->tap_refusal.span;
    case TEST_STEPS_STEP_DRAG:
        return self->drag.span;
    case TEST_STEPS_STEP_SIZE:
        return self->size.span;
    case TEST_STEPS_STEP_STORED:
        return self->stored.span;
    case TEST_STEPS_STEP_STORED_SECRET:
        return self->stored_secret.span;
    case TEST_STEPS_STEP_EXPECT_STORED_SECRET:
        return self->expect_stored_secret.span;
    case TEST_STEPS_STEP_EPOCH:
        return self->epoch.span;
    case TEST_STEPS_STEP_TIME_ZONE:
        return self->time_zone.span;
    case TEST_STEPS_STEP_AT:
        return self->at.span;
    case TEST_STEPS_STEP_LOCALE:
        return self->locale.span;
    case TEST_STEPS_STEP_PREFER:
        return self->prefer.span;
    case TEST_STEPS_STEP_BEFORE_DATA:
        return self->before_data.span;
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        return self->answer_events.span;
    case TEST_STEPS_STEP_ANSWER_FETCH:
        return self->answer_fetch.span;
    case TEST_STEPS_STEP_FAIL_FETCH:
        return self->fail_fetch.span;
    case TEST_STEPS_STEP_ANSWER_CALL:
        return self->answer_call.span;
    case TEST_STEPS_STEP_FAIL_CALL:
        return self->fail_call.span;
    case TEST_STEPS_STEP_FAIL_SECRET:
        return self->fail_secret.span;
    case TEST_STEPS_STEP_DEFER_SEND:
        return self->defer_send.span;
    case TEST_STEPS_STEP_RELEASE_SEND:
        return self->release_send.span;
    case TEST_STEPS_STEP_EMIT:
        return self->emit.span;
    case TEST_STEPS_STEP_RELEASE_EMIT:
        return self->release_emit.span;
    case TEST_STEPS_STEP_DEFER_FETCH:
        return self->defer_fetch.span;
    case TEST_STEPS_STEP_RELEASE_FETCH:
        return self->release_fetch.span;
    case TEST_STEPS_STEP_DEFER_CALL:
        return self->defer_call.span;
    case TEST_STEPS_STEP_RELEASE_CALL:
        return self->release_call.span;
    case TEST_STEPS_STEP_PASS_FETCH:
        return self->pass_fetch.span;
    case TEST_STEPS_STEP_REQUEST:
        return self->request.span;
    case TEST_STEPS_STEP_FRESH:
        return self->fresh.span;
    case TEST_STEPS_STEP_SEED:
        return self->seed.span;
    case TEST_STEPS_STEP_TYPE:
        return self->type.span;
    case TEST_STEPS_STEP_TYPE_REFUSAL:
        return self->type_refusal.span;
    case TEST_STEPS_STEP_KEY:
        return self->key.span;
    case TEST_STEPS_STEP_PICK:
        return self->pick.span;
    case TEST_STEPS_STEP_AUTHORIZE:
        return self->authorize.span;
    case TEST_STEPS_STEP_CLIPBOARD:
        return self->clipboard.span;
    case TEST_STEPS_STEP_CLOCK:
        return self->clock.span;
    case TEST_STEPS_STEP_ROTATE:
        return self->rotate.span;
    case TEST_STEPS_STEP_FOLD:
        return self->fold.span;
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT:
        return self->keyboard_height.span;
    case TEST_STEPS_STEP_AWAIT_KEYBOARD:
        return self->await_keyboard.span;
    case TEST_STEPS_STEP_RESIZE:
        return self->resize.span;
    case TEST_STEPS_STEP_SCREENSHOT:
        return self->screenshot.span;
    case TEST_STEPS_STEP_SCREENSHOT_REGION:
        return self->screenshot_region.span;
    case TEST_STEPS_STEP_EXPECT_REFUSAL:
        return self->expect_refusal.span;
    case TEST_STEPS_STEP_EXPECT_TREE:
        return self->expect_tree.span;
    case TEST_STEPS_STEP_EXPECT_DISABLED:
        return self->expect_disabled.span;
    case TEST_STEPS_STEP_EXPECT_FOCUSED:
        return self->expect_focused.span;
    case TEST_STEPS_STEP_REMEMBER_LAYOUT:
        return self->remember_layout.span;
    case TEST_STEPS_STEP_EXPECT_LAYOUT:
        return self->expect_layout.span;
    case TEST_STEPS_STEP_EXPECT_TEXT:
        return self->expect_text.span;
    case TEST_STEPS_STEP_DISMISS_BROWSER:
        return self->dismiss_browser.span;
    case TEST_STEPS_STEP_SCROLL:
        return self->scroll.span;
    case TEST_STEPS_STEP_EXPECT_SENT:
        return self->expect_sent.span;
    case TEST_STEPS_STEP_EXPECT_NAME:
        return self->expect_name.span;
    case TEST_STEPS_STEP_EXPECT_DRAG:
        return self->expect_drag.span;
    case TEST_STEPS_STEP_RELOAD:
        return self->reload.span;
    case TEST_STEPS_STEP_CLOSE:
        return self->close.span;
    case TEST_STEPS_STEP_BACK:
        return self->back.span;
    case TEST_STEPS_STEP_EXPECT_STATE:
        return self->expect_state.span;
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION:
        return self->expect_media_session.span;
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION_ACTION:
        return self->expect_media_session_action.span;
    case TEST_STEPS_STEP_EXPECT_SOUND:
        return self->expect_sound.span;
    case TEST_STEPS_STEP_EXPECT_WAKELOCK:
        return self->expect_wakelock.span;
    case TEST_STEPS_STEP_MIDI:
        return self->midi.span;
    case TEST_STEPS_STEP_PERF:
        return self->perf.span;
    case TEST_STEPS_STEP_EXPECT_PERF:
        return self->expect_perf.span;
    case TEST_STEPS_STEP_EXPECT_FETCH:
        return self->expect_fetch.span;
    case TEST_STEPS_STEP_EXPECT_REQUEST:
        return self->expect_request.span;
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
        return self->expect_no_requests.span;
    case TEST_STEPS_STEP_EXPECT_NO_FAILURES:
        return self->expect_no_failures.span;
    }
    UNREACHABLE("a step is one of its kinds");
}
void expression_ranges_visit_spans(struct expression_ranges *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    struct expression_ranges old = TAKE(self);
    EACH (entry, old.value) {
        uint32_t id = entry->key;
        EACH (range, entry->value) {
            visit(context, &range->first);
            visit(context, &range->second);
        }
        if (entry->value.count) {
            id = entry->value.at[0].first.source_id;
        } else {
            // Expressionless files still reserve their source IDs for merges.
            struct syntax_span start = syntax_span_at(1, 1, 1, id);
            visit(context, &start);
            id = start.source_id;
        }
        u32_syntax_span_syntax_span_pair_list_map_put(&self->value, id, entry->value);
    }
}

static void visit_option(struct expr_option *e, void (*visit)(void *context, struct syntax_span *), void *context) {
    if (e->some)
        expr_visit_spans(&e->value, visit, context);
}

static void visit_attributes(struct ast_attr_list attributes, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (attribute, attributes)
        ast_attr_visit_spans(attribute, visit, context);
}

static void visit_previews(struct preview_decl_list previews, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (p, previews) {
        visit_attributes(p->options, visit, context);
        EACH (binding, p->provides)
            ast_binding_visit_spans(binding, visit, context);
        EACH (node, p->body)
            ast_node_visit_spans(node, visit, context);
        visit(context, &p->span);
    }
}

static struct syntax_span *capability_span(struct app_capability *c) {
    switch (c->kind) {
    case APP_CAPABILITY_HTTP:
        return &c->http.span;
    case APP_CAPABILITY_ROUTES:
        return &c->routes;
    case APP_CAPABILITY_TIMERS:
        return &c->timers;
    case APP_CAPABILITY_STORAGE:
        return &c->storage;
    case APP_CAPABILITY_NAMED:
        return &c->named.span;
    }
    UNREACHABLE("a capability is one of its kinds");
}

void v_next_syntax_visit_spans(struct v_next_syntax *self, void (*visit)(void *context, struct syntax_span *), void *context) {
    EACH (setting, self->api_settings)
        visit(context, &setting->second);
    EACH (entry, self->prop_defaults)
        expr_visit_spans(&entry->value, visit, context);
    EACH (entry, self->field_defaults)
        visit(context, &entry->value.span);
    EACH (entry, self->enum_vocabs)
        visit(context, &entry->value.span);
    EACH (r, self->refinements)
        visit(context, &r->span);
    EACH (entry, self->fragments) {
        struct fragment_decl *f = &entry->value;
        EACH (p, f->params)
            syntax_ast_param_visit_spans(p, visit, context);
        EACH (node, f->body)
            ast_node_visit_spans(node, visit, context);
        visit(context, &f->span);
    }
    EACH (entry, self->chrome) {
        struct chrome_decl *c = &entry->value;
        visit_option(&c->title, visit, context);
        visit_option(&c->tab_bar, visit, context);
        visit_option(&c->bar, visit, context);
        visit(context, &c->span);
    }
    EACH (a, self->asserts) {
        expr_visit_spans(&a->lhs, visit, context);
        visit_option(&a->rhs, visit, context);
        visit(context, &a->span);
    }
    EACH (scenario, self->assert_scenarios) {
        visit_attributes(scenario->args, visit, context);
        EACH (step, scenario->steps) {
            if (step->kind == ASSERT_STEP_DO) {
                EACH (arg, step->do_.args)
                    expr_visit_spans(arg, visit, context);
                visit(context, &step->do_.span);
            } else {
                expr_visit_spans(&step->expect.lhs, visit, context);
                visit_option(&step->expect.rhs, visit, context);
                visit(context, &step->expect.span);
            }
        }
        visit(context, &scenario->span);
    }
    EACH (entry, self->sized)
        visit(context, &entry->value);
    if (self->unsized_app)
        EACH (c, self->unsized_app->components)
            ast_component_visit_spans(c, visit, context);
    visit_previews(self->previews, visit, context);
    if (self->unsized_app)
        visit_previews(self->unsized_app->previews, visit, context);
    if (self->app.some) {
        visit(context, &self->app.value.span);
        EACH (c, self->app.value.capabilities)
            visit(context, capability_span(c));
    }
    EACH (hole, self->holes)
        visit(context, hole);
    EACH (entry, self->source_shapes)
        type_expr_visit_spans(&entry->value, visit, context);
    EACH (d, self->data_decls) {
        type_expr_visit_spans(&d->ty, visit, context);
        visit_option(&d->inline_expr, visit, context);
        visit(context, &d->span);
        visit(context, &d->path_span);
    }
}
