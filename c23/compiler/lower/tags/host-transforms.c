// contract/lower/src/tags/host_transforms.rs
#include "../lower.h"

struct host_box_site {
    struct syntax_span_u32_pair key;
    struct u32_option parent;
    struct ast_attr_list attrs;
    bool absolute, maybe_absolute, scrolls, repeated;
};
LIST(host_box_site_list, struct host_box_site);

static void host_collect(struct lower_lowerer *lower, struct ast_node_list nodes, struct u32_option parent,
                         bool repeated, struct host_box_site_list *boxes);

// The first attribute with this name.
static const struct ast_attr *host_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// host_transforms.rs:21-80
static void host_collect(struct lower_lowerer *lower, struct ast_node_list nodes, struct u32_option parent,
                         bool repeated, struct host_box_site_list *boxes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            // Normal lowering reports class errors with its other refusals.
            struct ast_attr_list rows = {};
            struct slice_ast_attr_list_pair_option classes = {};
            struct lower_error error = {};
            if (lower_lowerer_class_rows(lower, node->element.attrs, &classes, &error) && classes.some)
                rows = classes.value.second;
            EXTEND(&rows, node->element.attrs);

            const struct ast_attr *position = nullptr;
            EACH_BACK (a, rows) {
                if (slice_is(a->name, "position")) {
                    position = a;
                    break;
                }
            }
            struct tag_option t = tags_tag(node->element.tag);
            bool fixed = false;
            if (t.some) {
                EACH (style, t.value.fixed_styles) {
                    if (style->first == GENERATED_STYLE_ID_POSITION_TYPE
                        && slice_is(style->second, "absolute")) {
                        fixed = true;
                        break;
                    }
                }
            }
            bool absolute =
                position ? position->value.kind == EXPR_STR && slice_is(position->value.str.text, "absolute")
                         : fixed;
            bool maybe_absolute = absolute || (position && position->value.kind != EXPR_STR);

            struct ast_attr_ref_list refs = {};
            EACH (a, rows)
                PUSH(&refs, a);
            struct overflow_overflow overflow = overflow_overflow_of(refs, TEXT("visible"));
            bool scrolls = (t.some && generated_node_type_scrolls_by_default(t.value.node_type))
                           || overflow_overflow_may_scroll_y(&overflow);

            uint32_t index = boxes->count;
            PUSH(boxes, ((struct host_box_site){
                            .key = {node->element.span, node->element.instance},
                            .parent = parent,
                            .attrs = rows,
                            .absolute = absolute,
                            .maybe_absolute = maybe_absolute,
                            .scrolls = scrolls,
                            .repeated = repeated,
                        }));
            host_collect(lower, node->element.children, (struct u32_option){true, index}, false, boxes);
        } else if (node->kind != AST_NODE_USE && node->kind != AST_NODE_CHILDREN) {
            bool inner = repeated || node->kind == AST_NODE_EACH;
            EACH (child, ast_node_child_lists(node))
                host_collect(lower, *child, parent, inner, boxes);
        }
    }
}

// host_transforms.rs:7-137
struct syntax_span_u32_pair_set host_transforms_host_transform_recipients(struct lower_lowerer *lower,
                                                                          struct ast_node_list nodes) {
    struct host_box_site_list boxes = {};
    host_collect(lower, nodes, (struct u32_option){}, false, &boxes);
    struct syntax_span_u32_pair_set recipients = {};
    for (uint32_t preview = 0; preview < boxes.count; preview++) {
        const struct ast_attr *target = host_attr(boxes.at[preview].attrs, TEXT("contextTarget"));
        if (!target)
            continue;
        // The authored root is below the host carrier: inspect it too.
        bool panel = false;
        for (uint32_t child = preview; boxes.at[child].parent.some; child = boxes.at[child].parent.value) {
            uint32_t parent = boxes.at[child].parent.value;
            panel |= boxes.at[parent].maybe_absolute;
            if (boxes.at[parent].absolute)
                break;
        }
        if (!panel)
            continue;
        for (uint32_t child = preview; boxes.at[child].parent.some; child = boxes.at[child].parent.value) {
            uint32_t parent = boxes.at[child].parent.value;
            // Other instances of this same template are runtime siblings.
            // In a virtual list the flow root also shields its descendants
            // from the generated wrapper that the host transforms.
            if (boxes.at[child].repeated)
                syntax_span_u32_pair_set_add(&recipients, boxes.at[child].key);
            for (uint32_t index = 0; index < boxes.count; index++) {
                const struct host_box_site *sibling = &boxes.at[index];
                if (sibling->parent.some && sibling->parent.value == parent && index != child)
                    syntax_span_u32_pair_set_add(&recipients, sibling->key);
            }
            if (boxes.at[parent].absolute)
                break;
        }
        // contextContent(target): the source's child of its nearest scroll
        // ancestor moves too. Literal IDs narrow this exactly; bound IDs may
        // name any authored ID, but never an anonymous, unrelated subtree.
        for (uint32_t source = 0; source < boxes.count; source++) {
            const struct ast_attr *id = host_attr(boxes.at[source].attrs, TEXT("id"));
            if (!id)
                continue;
            if (target->value.kind == EXPR_STR && id->value.kind == EXPR_STR
                && !slice_equal(target->value.str.text, id->value.str.text))
                continue;
            for (uint32_t child = source; boxes.at[child].parent.some; child = boxes.at[child].parent.value) {
                uint32_t parent = boxes.at[child].parent.value;
                if (boxes.at[parent].scrolls) {
                    syntax_span_u32_pair_set_add(&recipients, boxes.at[child].key);
                    break;
                }
            }
        }
    }
    return recipients;
}
