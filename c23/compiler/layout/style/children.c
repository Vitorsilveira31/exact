// layout/api/src/style/children.rs
#include "../layout.h"

enum : size_t { BEFORE_TEXT = 18446744073709551615ull };
enum : uint32_t { RAW_BEFORE_TEXT = 4294967294u };
enum : uint32_t { DONE_INDEX = 4294967295u };

static struct node_key_option_option box_children_upgrade_raw_text(struct box_children *self,
                                                                   struct layout_tree *tree);
static void box_children_upgrade_contents(struct box_children *self, struct node_key parent, size_t next,
                                          struct node_key child, bool is_raw);
static struct node_key_option_option box_children_step_slow(struct box_children *self,
                                                            struct layout_tree *tree);

// children.rs:11-14
static const struct raw_ops RAW = {.scan = text_scan_step, .restart = box_children_new};

// children.rs:42-47
struct box_children box_children_new(struct node_key node) {
    return (struct box_children){.value = {.kind = CHILDREN_CURSOR_RAW_INLINE,
                                           .raw_inline = {.parent = node, .index = RAW_BEFORE_TEXT}}};
}

// For stores that represent every text item as a measured leaf.
// children.rs:51-56
struct box_children box_children_measured(struct node_key node) {
    return (struct box_children){
        .value = {.kind = CHILDREN_CURSOR_MEASURED, .measured = {.parent = node, .index = 0}}};
}

// Begin another walk with the same text selection.
// children.rs:59-65
struct box_children box_children_restarted(const struct box_children *self, struct node_key node) {
    if (self->value.kind == CHILDREN_CURSOR_RAW)
        return self->value.raw->ops->restart(node);
    if (self->value.kind == CHILDREN_CURSOR_RAW_INLINE)
        return box_children_new(node);
    return box_children_measured(node);
}

// children.rs:67-69
bool box_children_has_raw_text(const struct box_children *self, struct layout_tree *tree,
                               struct node_key node) {
    bool raw = self->value.kind == CHILDREN_CURSOR_RAW_INLINE || self->value.kind == CHILDREN_CURSOR_RAW;
    return raw && tree->text(tree->self, node).length != 0;
}

// children.rs:71-96
struct bool_option box_children_scan_text(struct box_children *self, struct layout_tree *tree,
                                          struct node_key node) {
    struct children_cursor *cursor = &self->value;
    if (cursor->kind == CHILDREN_CURSOR_RAW)
        return cursor->raw->ops->scan(&cursor->raw->text, tree, node);
    if (cursor->kind != CHILDREN_CURSOR_RAW_INLINE)
        return (struct bool_option){true, false};
    if (!tree->text(tree->self, node).length)
        return (struct bool_option){true, false};
    struct node_key parent = cursor->raw_inline.parent;
    uint32_t index = cursor->raw_inline.index;
    size_t at = index == RAW_BEFORE_TEXT ? BEFORE_TEXT : index;
    struct raw_cursor *raw = NEW(struct raw_cursor);
    raw->ops = &RAW;
    PUSH(&raw->walk, {parent, at});
    self->value = (struct children_cursor){.kind = CHILDREN_CURSOR_RAW, .raw = raw};
    return raw->ops->scan(&raw->text, tree, node);
}

// children.rs:100-110
static struct node_key_option_option box_children_upgrade_raw_text(struct box_children *self,
                                                                   struct layout_tree *tree) {
    struct node_key parent = self->value.raw_inline.parent;
    struct raw_cursor *raw = NEW(struct raw_cursor);
    raw->ops = &RAW;
    PUSH(&raw->walk, {parent, BEFORE_TEXT});
    self->value = (struct children_cursor){.kind = CHILDREN_CURSOR_RAW, .raw = raw};
    return box_children_step_slow(self, tree);
}

// children.rs:114-124
static void box_children_upgrade_contents(struct box_children *self, struct node_key parent, size_t next,
                                          struct node_key child, bool is_raw) {
    if (is_raw) {
        struct raw_cursor *raw = NEW(struct raw_cursor);
        raw->ops = &RAW;
        PUSH(&raw->walk, {parent, next});
        PUSH(&raw->walk, {child, BEFORE_TEXT});
        self->value = (struct children_cursor){.kind = CHILDREN_CURSOR_RAW, .raw = raw};
    } else {
        struct node_key_size_pair_list *walk = NEW(struct node_key_size_pair_list);
        PUSH(walk, {parent, next});
        PUSH(walk, {child, 0});
        self->value =
            (struct children_cursor){.kind = CHILDREN_CURSOR_MEASURED_NESTED, .measured_nested = walk};
    }
}

// Advance over at most one tree edge, including display:contents ancestors.
// children.rs:128-165
struct node_key_option_option box_children_step(struct box_children *self, struct layout_tree *tree) {
    struct children_cursor *cursor = &self->value;
    struct node_key parent;
    uint32_t *index;
    bool is_raw;
    if (cursor->kind == CHILDREN_CURSOR_MEASURED) {
        parent = cursor->measured.parent;
        index = &cursor->measured.index;
        is_raw = false;
    } else if (cursor->kind == CHILDREN_CURSOR_RAW_INLINE) {
        parent = cursor->raw_inline.parent;
        index = &cursor->raw_inline.index;
        is_raw = true;
    } else {
        return box_children_step_slow(self, tree);
    }
    if (*index == DONE_INDEX)
        return (struct node_key_option_option){};
    if (is_raw && *index == RAW_BEFORE_TEXT) {
        if (tree->text(tree->self, parent).length)
            return box_children_upgrade_raw_text(self, tree);
        *index = 0;
        return (struct node_key_option_option){true, {}};
    }
    size_t i = *index;
    struct node_key_list kids = tree->children(tree->self, parent);
    if (i >= kids.count) {
        *index = DONE_INDEX;
        return (struct node_key_option_option){true, {}};
    }
    struct node_key child = kids.at[i];
    *index += 1;
    enum style_display display = tree->style(tree->self, child)->display;
    if (display == STYLE_DISPLAY_NONE)
        return (struct node_key_option_option){true, {}};
    if (display == STYLE_DISPLAY_CONTENTS) {
        box_children_upgrade_contents(self, parent, i + 1, child, is_raw);
        return (struct node_key_option_option){true, {}};
    }
    return (struct node_key_option_option){true, {true, child}};
}

// children.rs:169-198
static struct node_key_option_option box_children_step_slow(struct box_children *self,
                                                            struct layout_tree *tree) {
    struct node_key_size_pair_list *walk = nullptr;
    struct raw_cursor *raw = nullptr;
    if (self->value.kind == CHILDREN_CURSOR_MEASURED_NESTED) {
        walk = self->value.measured_nested;
    } else if (self->value.kind == CHILDREN_CURSOR_RAW) {
        raw = self->value.raw;
        walk = &raw->walk;
    } else {
        UNREACHABLE("box children cursor without a nested walk");
    }
    struct node_key_size_pair *last = LAST(*walk);
    if (!last)
        return (struct node_key_option_option){};
    struct node_key parent = last->first;
    size_t i = last->second;
    bool measured = !raw;
    if (i == BEFORE_TEXT) {
        if (!raw)
            UNREACHABLE("box children text scan without a scanner");
        struct bool_option renders = raw->ops->scan(&raw->text, tree, parent);
        if (!renders.some)
            return (struct node_key_option_option){true, {}};
        last->second = 0;
        struct node_key_option anonymous = {};
        if (renders.value)
            anonymous = (struct node_key_option){true, node_key_anonymous_text(parent)};
        return (struct node_key_option_option){true, anonymous};
    }
    struct node_key_list kids = tree->children(tree->self, parent);
    if (i >= kids.count) {
        POP(walk);
        return (struct node_key_option_option){true, {}};
    }
    struct node_key child = kids.at[i];
    last->second += 1;
    enum style_display display = tree->style(tree->self, child)->display;
    if (display == STYLE_DISPLAY_NONE)
        return (struct node_key_option_option){true, {}};
    if (display == STYLE_DISPLAY_CONTENTS) {
        PUSH(walk, {child, measured ? 0 : BEFORE_TEXT});
        return (struct node_key_option_option){true, {}};
    }
    return (struct node_key_option_option){true, {true, child}};
}
