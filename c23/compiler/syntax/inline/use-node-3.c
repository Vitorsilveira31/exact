// contract/syntax/src/inline/use_node.rs
#include "../syntax.h"

static bool use_node_renders_fill(struct ast_node_list nodes, struct slice_set rendered, bool children_only);

// The position of the prop `name` in a `bind value = edit` declaration.
static bool binding_prop_index(const struct ast_component *self, struct slice name, struct slice value,
                               struct slice edit, struct syntax_span span, size_t *position,
                               struct syntax_error *error) {
    for (uint32_t i = 0; i < self->props.count; i++)
        if (slice_equal(self->props.at[i].name, name)) {
            *position = i;
            return true;
        }
    return inline_err(TEXT("syntax-expected"),
                      format("`bind {} = {}` needs a prop named `{}`. "
                             "Declare it on `{}`",
                             value, edit, name, self->name),
                      span, error);
}

// use_node.rs:1105-1141
bool ast_component_binding_pair(const struct ast_component *self, struct slice value, struct slice edit,
                                struct syntax_span span, struct binding_pair *out,
                                struct syntax_error *error) {
    EACH (prop, self->props)
        if (slice_is(prop->name, "bind"))
            return inline_err(TEXT("syntax-expected"),
                              TEXT("A prop named `bind` already receives `bind=`. "
                                   "Rename that prop or remove the binding declaration"),
                              span, error);
    size_t value_position, edit_position;
    TRY(binding_prop_index(self, value, value, edit, span, &value_position, error));
    TRY(binding_prop_index(self, edit, value, edit, span, &edit_position, error));
    struct type_expr_option ty = self->props.at[value_position].ty;
    if (!ty.some || ty.value.kind == TYPE_EXPR_ACTION)
        return inline_err(
            TEXT("syntax-expected"),
            TEXT("Write `bind value = edit` with a value prop on the left and an action prop on the "
                 "right"),
            span, error);
    *out = (struct binding_pair){value_position, edit_position, span};
    return true;
}

// use_node.rs:1144-1149
struct slice ast_component_no_slot_message(const struct ast_component *self) {
    return format("`{}` declares no `slot`, so nothing can be indented under it",
                  ast_component_declared_name(self));
}

// use_node.rs:1152-1159
struct slice_set use_node_discarded_slots(const struct ast_file *file) {
    struct slice_set rendered = use_node_renderers(file, false);
    struct slice_set out = {};
    EACH (component, file->components)
        if (!slice_set_has(rendered, component->name))
            slice_set_add(&out, component->name);
    return out;
}

// use_node.rs:1163-1165
struct slice_set ast_file_child_renderers(const struct ast_file *self) {
    return use_node_renderers(self, true);
}

// The `includes` test of `use_node_renderers`, with its `children_only` flag in the context.
static bool renders_fill_callback(void *context, struct ast_node_list nodes, struct slice_set rendered) {
    return use_node_renders_fill(nodes, rendered, *(bool *)context);
}

// use_node.rs:1168-1172
struct slice_set use_node_renderers(const struct ast_file *file, bool children_only) {
    return use_node_slot_components(file, renders_fill_callback, &children_only);
}

// use_node.rs:1178-1194
struct slice_set use_node_slot_components(const struct ast_file *file,
                                          bool (*includes)(void *context, struct ast_node_list,
                                                           struct slice_set),
                                          void *context) {
    struct slice_set found = {};
    for (;;) {
        uint32_t before = found.count;
        EACH (component, file->components)
            if (component->slot && !slice_set_has(found, component->name)
                && includes(context, component->view, found))
                slice_set_add(&found, component->name);
        if (found.count == before)
            return found;
    }
}

// use_node.rs:1196-1217
static bool use_node_renders_fill(struct ast_node_list nodes, struct slice_set rendered, bool children_only) {
    struct ast_node_ref_list pending = {};
    EACH (node, nodes)
        PUSH(&pending, node);
    while (pending.count) {
        const struct ast_node *node = *POP(&pending);
        if (node->kind == AST_NODE_CHILDREN || (node->kind == AST_NODE_SLOT && !children_only))
            return true;
        if (node->kind == AST_NODE_USE && !slice_set_has(rendered, node->use.name)) {
            // A named fill can draw the caller's `children` even when the
            // callee has no unnamed slot. Its own placeholder is checked separately.
            if (children_only)
                EACH (child, node->use.children)
                    if (child->kind == AST_NODE_SECTION)
                        PUSH(&pending, child);
            continue;
        }
        EACH (kids, ast_node_child_lists(node))
            EACH (kid, *kids)
                PUSH(&pending, kid);
    }
    return false;
}

// A node still to be checked by `use_node_needs_rename`, with the depth of its parent.
struct node_depth {
    const struct ast_node *node;
    size_t depth;
};
LIST(node_depth_list, struct node_depth);

static void push_children(struct node_depth_list *pending, struct ast_node_list nodes, size_t depth) {
    EACH (node, nodes)
        PUSH(pending, {node, depth});
}

// use_node.rs:1220-1284
struct bool_option use_node_needs_rename(struct ast_node_list nodes, const struct ast_file *file,
                                         struct slice_size_map component_index,
                                         struct slice_set discarded_slots, size_t parent_depth) {
    bool rename = false;
    struct node_depth_list pending = {};
    push_children(&pending, nodes, parent_depth);
    while (pending.count) {
        struct node_depth item = *POP(&pending);
        const struct ast_node *node = item.node;
        bool counts = node->kind != AST_NODE_USE && node->kind != AST_NODE_CHILDREN
                      && node->kind != AST_NODE_SLOT && node->kind != AST_NODE_EMPTY;
        size_t depth = item.depth + counts;
        if (depth > 256)
            return (struct bool_option){};
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            push_children(&pending, node->element.children, depth);
            break;
        case AST_NODE_LET:
            rename = true;
            push_children(&pending, node->let.body, depth);
            break;
        case AST_NODE_WITH_STYLE:
            rename = true;
            push_children(&pending, node->with_style.body, depth);
            break;
        case AST_NODE_SECTION:
            rename = true;
            push_children(&pending, node->section.body, depth);
            break;
        case AST_NODE_WHEN:
            push_children(&pending, node->when.then, depth);
            push_children(&pending, node->when.otherwise, depth);
            break;
        case AST_NODE_EACH:
            rename = true;
            push_children(&pending, node->each.body, depth);
            break;
        case AST_NODE_MATCH:
            rename = true;
            push_children(&pending, node->match.some.second, depth);
            push_children(&pending, node->match.none, depth);
            break;
        case AST_NODE_MATCH_ARMS:
            rename = true;
            EACH (arm, node->match_arms.arms)
                push_children(&pending, arm->body, depth);
            break;
        case AST_NODE_USE: {
            // A discarded slot fill is neither renamed nor emitted. Count a
            // fill only when the callee renders it, including forwarded slots.
            rename |= node->use.children.count > 0 && slice_set_has(discarded_slots, node->use.name);
            size_t *position = slice_size_map_get(component_index, node->use.name);
            if (position) {
                const struct ast_component *component = &file->components.at[*position];
                if (component->slot && !slice_set_has(discarded_slots, node->use.name))
                    push_children(&pending, node->use.children, depth);
            }
            break;
        }
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    return (struct bool_option){true, rename};
}
