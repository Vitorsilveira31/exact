// layout/block/src/button_scope.rs
#include "layout-block.h"

// The closure `|node| tree.style(node)` that both entry points pass to `button_scope_check`.
static const struct style_box_style *button_scope_tree_style(void *context, struct node_key node) {
    struct layout_tree *tree = context;
    return tree->style(tree->self, node);
}

// button_scope.rs:8-10
bool button_scope_check_button_contents(struct layout_tree *tree, struct node_key owner,
                                        struct layout_refusal *error) {
    return button_scope_check(tree, owner, false, button_scope_tree_style, tree, error);
}

// button_scope.rs:14-19
bool button_scope_check_button_contents_with_inline_labels(struct layout_tree *tree, struct node_key owner,
                                                           struct layout_refusal *error) {
    return button_scope_check(tree, owner, true, button_scope_tree_style, tree, error);
}

static bool button_scope_items(const struct style_box_style *s) {
    return s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_GRID;
}

static bool button_scope_in_flow(const struct style_box_style *s) {
    return s->position == STYLE_POSITION_STATIC || s->position == STYLE_POSITION_RELATIVE;
}

static bool button_scope_px_or_auto(struct length_value v) {
    return v.kind == LENGTH_VALUE_PX || v.kind == LENGTH_VALUE_AUTO;
}

// `style.size == [LengthValue::Auto; 2]`
static bool button_scope_auto_size(const struct style_box_style *s) {
    return length_value_is_auto(s->size.at[0]) && length_value_is_auto(s->size.at[1]);
}

// A place in the walk: the node whose children are read next, and the flags its parent gave.
struct button_scope_frame {
    struct node_key parent;
    size_t index;
    bool compound;
    bool fragmented;
};

LIST(button_scope_frame_list, struct button_scope_frame);

// button_scope.rs:21-136
bool button_scope_check(struct layout_tree *tree, struct node_key owner, bool inline_labels,
                        const struct style_box_style *(*read)(void *context, struct node_key), void *context,
                        struct layout_refusal *error) {
    const struct style_box_style *button = read(context, owner);
    struct node_key_list children = tree->children(tree->self, owner);
    if (children.count == 0 && !style_box_style_establishes_columns(button))
        return true;
    // An atomic non-inline child without layout text has no label context to resolve.
    const struct style_box_style *sole = nullptr;
    if (children.count == 1) {
        struct node_key only = children.at[0];
        if (!style_box_style_establishes_columns(button) && tree->children(tree->self, only).count == 0
            && tree->text(tree->self, only).length == 0) {
            const struct style_box_style *style = read(context, only);
            if (!geometry_is_inline(style))
                return true;
            sole = style;
        }
    }
    struct node_key_option parent = tree->parent(tree->self, owner);
    bool columns = false;
    bool parent_item = false;
    bool scrolling_item = false;
    struct bool_option outer_button = {};
    for (struct node_key_option link = parent; link.some; link = tree->parent(tree->self, link.value)) {
        const struct style_box_style *s = read(context, link.value);
        columns |= style_box_style_establishes_columns(s);
        if (node_key_equal(link.value, parent.value)) {
            parent_item = button_scope_items(s);
            scrolling_item = parent_item && style_box_style_is_scroll_container(s)
                             && length_value_is_percentage(s->size.at[1]) && button_scope_auto_size(button);
        }
        if (s->leaf_sizing.kind == LEAF_SIZING_BUTTON && !outer_button.some)
            outer_button = (struct bool_option){.some = true,
                                                .value = length_value_is_percentage(s->size.at[1])
                                                         || s->position == STYLE_POSITION_ABSOLUTE
                                                         || s->position == STYLE_POSITION_FIXED};
    }
    if (style_box_style_establishes_columns(button) && (columns || parent_item)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION,
                                         .unsupported_fragmentation =
                                             TEXT("column button in a flex, grid or fragmented flow")};
        return false;
    }
    if (children.count == 0)
        return true;
    bool fixed = button_scope_in_flow(button) && !style_box_style_is_scroll_container(button)
                 && button->size.at[0].kind == LENGTH_VALUE_PX && button->size.at[1].kind == LENGTH_VALUE_PX;
    struct button_scope_frame_list stack = {};
    struct button_scope_frame root = {
        .parent = owner,
        .compound = !(outer_button.some && outer_button.value) && !scrolling_item,
        .fragmented = columns || style_box_style_establishes_columns(button),
    };
    for (;;) {
        struct button_scope_frame *top = LAST(stack);
        if (!top)
            top = &root;
        struct node_key_list kids = tree->children(tree->self, top->parent);
        if (top->index >= kids.count) {
            if (!POP(&stack))
                break;
            continue;
        }
        struct node_key node = kids.at[top->index];
        top->index++;
        const struct style_box_style *style = sole;
        sole = nullptr;
        if (!style)
            style = read(context, node);
        if (style->display == STYLE_DISPLAY_NONE || style->leaf_sizing.kind == LEAF_SIZING_BUTTON)
            continue;
        bool direct = node_key_equal(top->parent, owner);
        bool automatic = button_scope_auto_size(style);
        bool text = tree->text(tree->self, node).length != 0;
        if ((text || geometry_is_inline(style))
            && (top->fragmented
                || (!inline_labels
                    && ((!top->compound && !(direct && style->display == STYLE_DISPLAY_BLOCK && automatic))
                        || !(style->display == STYLE_DISPLAY_BLOCK
                             || (button_scope_items(style) && !style_box_style_is_scroll_container(button)
                                 && !(direct && length_value_is_percentage(button->size.at[1]))))
                        || !button_scope_in_flow(style)
                        || !(automatic
                             || (fixed && button_scope_px_or_auto(style->size.at[0])
                                 && button_scope_px_or_auto(style->size.at[1])))
                        || tree->paragraph_limit(tree->self, node).some)))) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION,
                                             .unsupported_fragmentation =
                                                 TEXT("button label in a nested formatting context")};
            return false;
        }
        if (tree->children(tree->self, node).count == 0)
            continue;
        struct button_scope_frame next = {
            .parent = node,
            .compound = top->compound && !style_box_style_is_scroll_container(style),
            .fragmented = top->fragmented || style_box_style_establishes_columns(style),
        };
        PUSH(&stack, next);
    }
    return true;
}
