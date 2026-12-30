// contract/cli/src/text_ranges.rs
#include "driver.h"

// An action receives every range, so its parameter shows the use of one.
// text_ranges.rs:6-12
struct syntax_span_option text_ranges_parameter(const struct ast_action *action) {
    for (uint32_t i = 0; i < action->params.count; i++) {
        const struct syntax_ast_param *param = &action->params.at[i];
        if (param->ty.some && param->ty.value.kind == TYPE_EXPR_NAMED
            && slice_equal(param->ty.value.named.name, TEXT_RANGE))
            return (struct syntax_span_option){true, param->span};
    }
    return (struct syntax_span_option){};
}

// text_ranges.rs:14-63
bool text_ranges_refuse(const struct ast_file *file, struct slice_option host, struct lower_error *error) {
    EACH (shape, file->shapes)
        if (slice_equal(shape->name, TEXT_RANGE))
            return true;
    bool elsewhere = host.some && !slice_in(host.value, "ios", "macos");
    for (uint32_t c = 0; c < file->components.count; c++) {
        const struct ast_component *component = &file->components.at[c];
        struct syntax_span_option first = {};
        for (uint32_t a = 0; a < component->actions.count && !first.some; a++)
            first = text_ranges_parameter(&component->actions.at[a]);
        if (first.some && elsewhere) {
            *error = (struct lower_error){TEXT("lower-text-range"),
                                          TEXT("`TextRange` requires iOS or macOS, where the editor checks "
                                               "and undoes the edit. On this host "
                                               "take the `InputEvent` and write the field's whole value."),
                                          first.value};
            return false;
        }
        struct ast_node_ref_list nodes = ast_node_walk(component->view);
        for (uint32_t n = 0; n < nodes.count; n++) {
            const struct ast_node *node = nodes.at[n];
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            struct slice_option kind = host_checks_word(node->element.attrs, TEXT("type"));
            if (!slice_is(node->element.tag, "input") || !kind.some
                || !slice_equal_ignore_case(kind.value, TEXT("password")))
                continue;
            const struct ast_attr *taken = nullptr;
            for (uint32_t k = 0; k < node->element.attrs.count && !taken; k++) {
                const struct ast_attr *attr = &node->element.attrs.at[k];
                struct slice handler = {};
                if (attr->value.kind == EXPR_IDENT)
                    handler = attr->value.ident.name;
                else if (attr->value.kind == EXPR_CALL)
                    handler = attr->value.call.name;
                else
                    continue;
                if (!slice_is(attr->name, "selectionchange"))
                    continue;
                for (uint32_t a = 0; a < component->actions.count; a++)
                    if (text_ranges_parameter(&component->actions.at[a]).some
                        && slice_equal(component->actions.at[a].name, handler)) {
                        taken = attr;
                        break;
                    }
            }
            if (taken) {
                *error = (struct lower_error){TEXT("lower-text-range"),
                                              TEXT("A password field gives no `TextRange`, because the range "
                                                   "would lead back to the secret. Let "
                                                   "the person edit the field."),
                                              taken->span};
                return false;
            }
        }
    }
    return true;
}
