// contract/cli/src/sources.rs, resolved_use.rs and session/src/edit.rs.
#include "style-resolve.h"
#include "../base/file.h"
#include "../driver/forma-params.h"

struct loaded_unit {
    struct slice path;
    struct slice text;
    struct ast_file file;
    uint8_t state;
};

struct loaded_units {
    struct loaded_unit *at;
    uint32_t count, room;
};

struct style_match {
    uint32_t source;
    const struct ast_node *node;
};
struct style_matches {
    struct style_match *at;
    uint32_t count, room;
};

struct graph_loader {
    struct loaded_units units;
    struct style_resolved_target *result;
    struct slice root;
    struct style_matches matches;
};

struct mapped_compile_input {
    struct slice entry;
    struct slice text;
};

static bool compile_mapped_graph(void *context, struct compile_cx *cx,
                                 struct port_compiled *out, struct compile_error_list *errors) {
    struct mapped_compile_input *input = context;
    return lowered_compile_mapped_in(cx, input->entry, input->text, false, out, errors);
}

static int unit_index(const struct loaded_units *units, struct slice path) {
    for (uint32_t i = 0; i < units->count; i++)
        if (slice_equal(units->at[i].path, path))
            return (int)i;
    return -1;
}

static bool read_unit(struct graph_loader *loader, struct slice path, uint32_t *index) {
    struct slice canonical = {};
    struct file_error io = {};
    if (!path_canonical(path, &canonical, &io)) {
        loader->result->message = format("{}: {}", path, io.text);
        return false;
    }
    int found = unit_index(&loader->units, canonical);
    if (found >= 0) {
        *index = (uint32_t)found;
        return true;
    }
    struct slice text = {};
    if (!file_read_text(canonical, &text, &io)) {
        loader->result->message = format("{}: {}", canonical, io.text);
        return false;
    }
    struct ast_file file = {};
    struct syntax_error parse_error = {};
    if (!parser_parse(text, &file, &parse_error)) {
        loader->result->message = format("{}:{}:{}: {}", canonical, parse_error.span.line,
                                         parse_error.span.col, parse_error.message);
        return false;
    }
    PUSH(&loader->units,
         ((struct loaded_unit){.path = canonical, .text = text, .file = file, .state = 1}));
    *index = loader->units.count - 1;
    return true;
}

static bool load_imports(struct graph_loader *loader, uint32_t source) {
    uint32_t use_count = loader->units.at[source].file.uses.count;
    for (uint32_t i = 0; i < use_count; i++) {
        struct slice importer_path = loader->units.at[source].path;
        struct slice import_path = loader->units.at[source].file.uses.at[i].path;
        if (!import_path.length || import_path.at[0] != '.') {
            loader->result->kind = STYLE_RESOLVE_UNRESOLVED_IMPORT;
            loader->result->message =
                format("`{}` is not a relative Contract import; this resolver only loads app-local sources.",
                       import_path);
            return false;
        }
        struct slice_option parent = path_parent(importer_path);
        struct slice directory = parent.some ? parent.value : importer_path;
        struct slice resolved = path_join(directory, import_path);
        uint32_t target = 0;
        int existing = -1;
        struct slice canonical = {};
        if (path_canonical(resolved, &canonical, nullptr)) {
            if (!path_strip_prefix(canonical, loader->root).some) {
                loader->result->kind = STYLE_RESOLVE_UNRESOLVED_IMPORT;
                loader->result->message =
                    format("`{}` resolves outside the app source root.", import_path);
                return false;
            }
            existing = unit_index(&loader->units, canonical);
        }
        if (existing >= 0 && loader->units.at[existing].state == 1) {
            loader->result->kind = STYLE_RESOLVE_UNRESOLVED_IMPORT;
            loader->result->message =
                format("`{}` closes a cycle in the Contract source graph.", import_path);
            return false;
        }
        if (!read_unit(loader, resolved, &target))
            return false;
        if (loader->units.at[target].state == 2)
            continue;
        loader->units.at[target].state = 1;
        if (!load_imports(loader, target))
            return false;
        loader->units.at[target].state = 2;
    }
    loader->units.at[source].state = 2;
    return true;
}

static bool literal_test_id(const struct ast_node *node, struct slice wanted) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    for (uint32_t i = 0; i < node->element.attrs.count; i++) {
        const struct ast_attr *attr = &node->element.attrs.at[i];
        if (attr->written && slice_is(attr->name, "testId")
            && attr->value.kind == EXPR_STR && slice_equal(attr->value.str.text, wanted))
            return true;
    }
    return false;
}

static bool computed_test_id(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    for (uint32_t i = 0; i < node->element.attrs.count; i++) {
        const struct ast_attr *attr = &node->element.attrs.at[i];
        if (attr->written && slice_is(attr->name, "testId")
            && attr->value.kind != EXPR_STR)
            return true;
    }
    return false;
}

static uint32_t span_byte(struct slice text, struct syntax_span span) {
    uint32_t at = 0;
    for (uint32_t line = 1; line < span.line && at < text.length; line++)
        while (at < text.length && text.at[at++] != '\n') {}
    uint32_t column = span.col ? span.col - 1 : 0;
    return at + (column < text.length - at ? column : text.length - at);
}

static uint32_t span_end_byte(struct slice text, struct syntax_span span) {
    uint32_t start = span_byte(text, span);
    uint32_t width = span.end_col > span.col ? span.end_col - span.col : 0;
    return start + (width < text.length - start ? width : text.length - start);
}

struct style_param_value {
    struct slice name;
    struct slice value;
};
struct style_param_values {
    struct style_param_value *at;
    uint32_t count, room;
};
struct style_component_key {
    uint32_t source;
    uint32_t component;
};
struct style_component_stack {
    struct style_component_key *at;
    uint32_t count, room;
};

static struct slice param_value(struct style_param_values values, struct slice name) {
    for (uint32_t i = values.count; i > 0; i--)
        if (slice_equal(values.at[i - 1].name, name))
            return values.at[i - 1].value;
    return (struct slice){};
}

static struct slice expression_literal(const struct expr *expr, struct style_param_values values) {
    if (expr->kind == EXPR_STR)
        return expr->str.text;
    if (expr->kind == EXPR_IDENT)
        return param_value(values, expr->ident.name);
    return (struct slice){};
}

static bool resolve_component(struct graph_loader *loader, uint32_t source, struct slice name,
                              uint32_t *target_source, uint32_t *target_component) {
    const struct ast_file *file = &loader->units.at[source].file;
    for (uint32_t i = 0; i < file->components.count; i++)
        if (slice_equal(file->components.at[i].name, name)) {
            *target_source = source;
            *target_component = i;
            return true;
        }
    for (uint32_t i = 0; i < file->uses.count; i++) {
        const struct use_decl *use = &file->uses.at[i];
        struct slice path = path_join(path_parent(loader->units.at[source].path).value, use->path);
        struct slice canonical = {};
        if (!path_canonical(path, &canonical, nullptr))
            continue;
        int imported = unit_index(&loader->units, canonical);
        if (imported < 0)
            continue;
        for (uint32_t n = 0; n < use->names.count; n++) {
            const struct use_name *used = &use->names.at[n];
            struct slice local = used->alias.some ? used->alias.value : used->name;
            if (!slice_equal(local, name))
                continue;
            for (uint32_t c = 0; c < loader->units.at[imported].file.components.count; c++)
                if (slice_equal(loader->units.at[imported].file.components.at[c].name,
                                used->name)) {
                    *target_source = (uint32_t)imported;
                    *target_component = c;
                    return true;
                }
        }
    }
    return false;
}

static void record_component(struct graph_loader *loader, uint32_t source, uint32_t component,
                             struct style_param_values values,
                             struct style_component_stack *stack);

static void record_nodes(struct graph_loader *loader, uint32_t source, struct ast_node_list nodes,
                         struct style_param_values values, struct style_component_stack *stack) {
    const struct loaded_unit *unit = &loader->units.at[source];
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = &nodes.at[i];
        if (node->kind == AST_NODE_ELEMENT) {
            for (uint32_t a = 0; a < node->element.attrs.count; a++) {
                const struct ast_attr *attr = &node->element.attrs.at[a];
                if (!attr->written || !slice_is(attr->name, "testId"))
                    continue;
                struct slice literal = expression_literal(&attr->value, values);
                if (literal.length && slice_equal(literal, loader->result->requested)) {
                    bool seen = false;
                    for (uint32_t m = 0; m < loader->matches.count; m++)
                        if (loader->matches.at[m].source == source
                            && loader->matches.at[m].node == node)
                            seen = true;
                    if (!seen) {
                        PUSH(&loader->matches, ((struct style_match){source, node}));
                        loader->result->matches++;
                    }
                    if (loader->result->matches == 1 && !seen) {
                        loader->result->source = source;
                        loader->result->node = node;
                        loader->result->path = unit->path;
                        const struct syntax_span *extent = syntax_span_syntax_span_map_get(
                            unit->file.names.extents, node->element.span);
                        struct syntax_span end = extent ? *extent : node->element.span;
                        loader->result->start = span_byte(unit->text, node->element.span);
                        loader->result->end = span_end_byte(unit->text, end);
                    }
                } else if (!literal.length && attr->value.kind != EXPR_STR) {
                    loader->result->kind = STYLE_RESOLVE_COMPUTED_ID;
                }
            }
        }
        if (node->kind == AST_NODE_USE) {
            uint32_t callee_source = 0, callee_component = 0;
            if (resolve_component(loader, source, node->use.name, &callee_source,
                                  &callee_component)) {
                const struct ast_component *callee =
                    &loader->units.at[callee_source].file.components.at[callee_component];
                const struct ast_file *callee_file = &loader->units.at[callee_source].file;
                struct style_param_values child = {};
                for (uint32_t p = 0; p < callee->props.count; p++) {
                    const struct syntax_ast_param *prop = &callee->props.at[p];
                    struct slice value = {};
                    bool supplied = false;
                    for (uint32_t a = 0; a < node->use.args.count; a++)
                        if (slice_equal(node->use.args.at[a].name, prop->name)) {
                            supplied = true;
                            value = expression_literal(&node->use.args.at[a].value, values);
                        }
                    if (!supplied) {
                        struct expr_option default_value =
                            ast_file_filled_default(callee_file, callee->name, prop->name);
                        if (default_value.some && default_value.value.kind == EXPR_STR)
                            value = default_value.value.str.text;
                    }
                    if (value.length)
                        PUSH(&child, ((struct style_param_value){prop->name, value}));
                }
                record_component(loader, callee_source, callee_component, child, stack);
            }
        }
        EACH (child_list, ast_node_scoped_child_lists(node)) {
            struct style_param_values scoped = {};
            for (uint32_t p = 0; p < values.count; p++)
                if (!binds_contains(child_list->second, values.at[p].name))
                    PUSH(&scoped, values.at[p]);
            record_nodes(loader, source, child_list->first, scoped, stack);
        }
    }
}

static void record_component(struct graph_loader *loader, uint32_t source, uint32_t component,
                             struct style_param_values values,
                             struct style_component_stack *stack) {
    for (uint32_t i = 0; i < stack->count; i++)
        if (stack->at[i].source == source && stack->at[i].component == component)
            return;
    PUSH(stack, ((struct style_component_key){source, component}));
    const struct ast_component *declaration = &loader->units.at[source].file.components.at[component];
    record_nodes(loader, source, declaration->view, values, stack);
    stack->count--;
}

static struct slice mapped_range_path(const struct source_map *map, size_t node,
                                      struct syntax_span *start, struct syntax_span *end) {
    struct slice_syntax_span_syntax_span_pair_pair_option site = source_map_node(map, node);
    if (!site.some)
        return (struct slice){};
    *start = site.value.second.first;
    *end = site.value.second.second;
    return site.value.first;
}

static void refine_with_source_map(struct graph_loader *loader, struct plan *plan,
                                   struct source_map *map) {
    if (loader->result->kind != STYLE_RESOLVE_UNIQUE || !loader->result->node)
        return;
    const struct loaded_unit *unit = &loader->units.at[loader->result->source];
    struct syntax_span wanted = loader->result->node->element.span;
    for (size_t i = 0; i < plan->nodes.count; i++) {
        struct syntax_span head = {}, tail = {};
        struct slice path = mapped_range_path(map, i, &head, &tail);
        if (!slice_equal(path, unit->path) || head.line != wanted.line || head.col != wanted.col)
            continue;
        loader->result->start = span_byte(unit->text, head);
        loader->result->end = span_end_byte(unit->text, tail);
        return;
    }
}

struct style_resolved_target style_resolve_test_id_in(struct slice entry, struct slice test_id) {
    struct style_resolved_target result = {.kind = STYLE_RESOLVE_NONE, .requested = test_id};
    struct graph_loader loader = {.result = &result};
    uint32_t root = 0;
    if (!read_unit(&loader, entry, &root))
        return result;
    struct slice_option root_parent = path_parent(loader.units.at[root].path);
    loader.root = root_parent.some ? root_parent.value : loader.units.at[root].path;
    if (!load_imports(&loader, root))
        return result;
    if (!loader.units.at[root].file.components.count) {
        result.message = TEXT("The entry source declares no component view.");
        return result;
    }
    struct style_component_stack stack = {};
    record_component(&loader, root, 0, (struct style_param_values){}, &stack);
    if (result.matches > 1) {
        result.kind = STYLE_RESOLVE_AMBIGUOUS;
        result.message = format("testId \"{}\" is ambiguous across {} authored elements.",
                                test_id, result.matches);
        return result;
    }
    if (result.matches == 0) {
        if (result.kind != STYLE_RESOLVE_COMPUTED_ID)
            result.kind = STYLE_RESOLVE_NONE;
        result.message = result.kind == STYLE_RESOLVE_COMPUTED_ID
                             ? format("No literal testId \"{}\" is proved; the source graph contains a computed testId.",
                                      test_id)
                             : format("No source in the graph writes testId \"{}\" literally.",
                                      test_id);
        return result;
    }
    if (result.kind == STYLE_RESOLVE_COMPUTED_ID) {
        result.message =
            format("testId \"{}\" may also match a computed testId; select the mounted node to target it.",
                   test_id);
        return result;
    }
    result.kind = STYLE_RESOLVE_UNIQUE;
    struct mapped_compile_input input = {.entry = loader.units.at[root].path,
                                         .text = loader.units.at[root].text};
    struct compile_session session = compile_session_for_target((struct slice_option){});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (compile_session_with_cx_port_compiled_compile_error_list_result(
            &session, compile_mapped_graph, &input, &compiled, &errors)
        && compiled.kind == PORT_COMPILED_ORDINARY) {
        refine_with_source_map(&loader, &compiled.ordinary.first, &compiled.ordinary.second);
    }
    return result;
}

struct slice_option style_resolve_literal_argument(const struct ast_component *callee,
                                                   const struct ast_node *use,
                                                   struct slice parameter) {
    if (!callee || !use || use->kind != AST_NODE_USE)
        return (struct slice_option){};
    bool declared = false;
    for (uint32_t i = 0; i < callee->props.count; i++)
        if (slice_equal(callee->props.at[i].name, parameter))
            declared = true;
    if (!declared)
        return (struct slice_option){};
    for (uint32_t i = 0; i < use->use.args.count; i++) {
        const struct ast_attr *arg = &use->use.args.at[i];
        if (!slice_equal(arg->name, parameter))
            continue;
        if (arg->value.kind == EXPR_STR)
            return (struct slice_option){.some = true, .value = arg->value.str.text};
        return (struct slice_option){};
    }
    return (struct slice_option){};
}
