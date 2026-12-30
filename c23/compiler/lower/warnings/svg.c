// contract/lower/src/warnings/svg.rs
#include "../lower.h"

// svg.rs:6-24
void svg_use_foreign_object(struct ast_node_list view, struct lower_error_list *out) {
    struct references refs = {};
    references_collect(&refs, view, false, false);
    if (refs.dynamic_id)
        return;
    struct syntax_span_set seen = {};
    EACH (use, refs.uses) {
        struct syntax_span_bool_pair_option *target =
            slice_syntax_span_bool_pair_option_map_get(refs.targets, use->first);
        if (target && target->some && target->value.second && syntax_span_set_add(&seen, use->second))
            PUSH(out, {.id = TEXT("lower-svg-use-foreign-object"),
                       .message = format(
                           "the `foreignObject` in `#{}` draws nothing through SVG `use`. Place it directly "
                           "in the SVG for the web; for content on every host, position an ordinary box over "
                           "the SVG",
                           use->first),
                       .span = use->second});
    }
}

// svg.rs:39-87
bool references_collect(struct references *self, struct ast_node_list nodes, bool svg, bool conditional) {
    bool contains = false;
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct ast_attr_list attrs = node->element.attrs;
            bool in_svg = svg || slice_is(tag, "svg");
            bool foreign = in_svg && slice_is(tag, "foreignObject");
            bool child_foreign =
                references_collect(self, node->element.children, in_svg && !foreign, conditional);
            bool element_contains = foreign || child_foreign;
            const struct ast_attr *id = nullptr;
            EACH_BACK (a, attrs)
                if (slice_is(a->name, "id")) {
                    id = a;
                    break;
                }
            if (id) {
                if (id->value.kind == EXPR_STR) {
                    struct syntax_span_bool_pair_option candidate = {in_svg && !conditional,
                                                                     {node->element.span, element_contains}};
                    bool fresh = false;
                    struct syntax_span_bool_pair_option *target =
                        slice_syntax_span_bool_pair_option_map_entry(&self->targets, id->value.str.text,
                                                                     &fresh);
                    if (fresh)
                        *target = candidate;
                    else if (!syntax_span_bool_pair_option_equal(*target, candidate))
                        *target = (struct syntax_span_bool_pair_option){};
                } else {
                    self->dynamic_id = true;
                }
            }
            if (in_svg && slice_is(tag, "use")) {
                struct slice_option href = warnings_literal(attrs, TEXT("href"));
                struct slice target;
                if (href.some && slice_strip_prefix(href.value, TEXT("#"), &target))
                    PUSH(&self->uses, {target, node->element.span});
            }
            contains |= element_contains;
        } else {
            // Every list is collected, so not `any`.
            bool yes = false;
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                yes |= references_collect(self, *list, svg, true);
            contains |= yes;
        }
    }
    return contains;
}
