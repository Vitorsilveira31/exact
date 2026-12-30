// layout/api/src/style/admission.rs
#include "../layout.h"

static struct node_key_bool_pair_option admission_pending_flag(struct node_key_option parent,
                                                               struct node_key child, uint32_t before,
                                                               uint32_t after);

// admission.rs:9-11
bool style_box_style_has_flex_item_keywords(const struct style_box_style *self) {
    for (size_t axis = 0; axis < 2; axis++)
        if (flex_item_keywords_preferred(self->flex_item_keywords, axis).some)
            return true;
    return false;
}

// admission.rs:22-71
struct layout_refusal_option style_box_style_admission(const struct style_box_style *self,
                                                       const struct style_text_style *text_style,
                                                       struct text_class_option text) {
    if (self->display == STYLE_DISPLAY_NONE)
        return (struct layout_refusal_option){};
    if (types_writing_mode_is_unsupported(self->writing.mode)
        && (self->display != STYLE_DISPLAY_CONTENTS
            || (text.some && text_class_renders(text.value, text_style->white_space))))
        return (struct layout_refusal_option){true, {.kind = LAYOUT_REFUSAL_UNSUPPORTED_WRITING_MODE}};
    if (text_style->properties.some) {
        bool paragraph_flow = self->display == STYLE_DISPLAY_BLOCK || self->display == STYLE_DISPLAY_FLOW_ROOT
                              || self->display == STYLE_DISPLAY_INLINE_BLOCK;
        struct writing_option paragraph =
            paragraph_flow ? (struct writing_option){true, self->writing} : (struct writing_option){};
        struct slice_option property =
            shared_text_properties_unsupported(&text_style->properties.value, text_style, paragraph);
        if (property.some)
            return (struct layout_refusal_option){
                true, {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = property.value}};
    }
    const struct length_value_x2 *groups[] = {&self->size, &self->min_size, &self->max_size};
    for (size_t group = 0; group < 3; group++) {
        for (size_t i = 0; i < 2; i++) {
            const struct length_value *value = &groups[group]->at[i];
            if (value->kind != LENGTH_VALUE_KEYWORD)
                continue;
            enum size_keyword k = value->keyword;
            bool admitted = self->display != STYLE_DISPLAY_CONTENTS
                            && (k == SIZE_KEYWORD_MIN_CONTENT || k == SIZE_KEYWORD_MAX_CONTENT
                                || k == SIZE_KEYWORD_FIT_CONTENT || k == SIZE_KEYWORD_STRETCH);
            if (!admitted)
                return (struct layout_refusal_option){
                    true, {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = size_keyword_name(k)}};
        }
    }
    if (self->flex_basis.kind == LENGTH_VALUE_KEYWORD) {
        enum size_keyword k = self->flex_basis.keyword;
        if ((k != SIZE_KEYWORD_STRETCH && k != SIZE_KEYWORD_CONTENT)
            || flex_item_keywords_basis(self->flex_item_keywords).some)
            return (struct layout_refusal_option){
                true, {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = size_keyword_name(k)}};
    }
    return (struct layout_refusal_option){};
}

// admission.rs:90-100
struct stored_text stored_text_new(struct slice bytes, struct text_version version) {
    struct stored_text text = {bytes, version, TEXT_CLASS_SPACE};
    text.class = stored_text_classify(&text);
    return text;
}

// admission.rs:104-116
enum text_class stored_text_classify(const struct stored_text *self) {
    enum text_class class = TEXT_CLASS_SPACE;
    for (size_t at = 0; at < self->bytes.length; at += TEXT_PART_BYTES) {
        size_t rest = self->bytes.length - at;
        size_t n = rest < TEXT_PART_BYTES ? rest : TEXT_PART_BYTES;
        struct u8_list part = {(uint8_t *)self->bytes.at + at, (uint32_t)n, (uint32_t)n};
        switch (admission_classify_part(part)) {
        case TEXT_CLASS_SPACE:
            break;
        case TEXT_CLASS_NEWLINE:
            class = TEXT_CLASS_NEWLINE;
            break;
        case TEXT_CLASS_VISIBLE:
            return TEXT_CLASS_VISIBLE;
        }
    }
    return class;
}

// admission.rs:127-133
bool text_class_renders(enum text_class self, enum style_white_space rule) {
    switch (rule) {
    case STYLE_WHITE_SPACE_NORMAL:
    case STYLE_WHITE_SPACE_NOWRAP:
        return self == TEXT_CLASS_VISIBLE;
    case STYLE_WHITE_SPACE_PRE_LINE:
        return self != TEXT_CLASS_SPACE;
    default:
        return true;
    }
}

// admission.rs:137-139
struct text_class_option tree_node_text_class(struct tree_node *self) {
    if (!self->text)
        return (struct text_class_option){};
    return (struct text_class_option){true, self->text->class};
}

// admission.rs:142-148
struct u32_u32_pair tree_node_replace_refusal(struct tree_node *self, struct layout_refusal_option refusal) {
    struct layout_refusal_option old = self->refusal ? (struct layout_refusal_option){true, *self->refusal}
                                                     : (struct layout_refusal_option){};
    if (!layout_refusal_option_equal(old, refusal))
        self->refusal = refusal.some ? BOX(refusal.value) : nullptr;
    return (struct u32_u32_pair){old.some, refusal.some};
}

// admission.rs:150-153
void tree_node_apply_refusal(struct tree_node *self, struct layout_refusal_option refusal) {
    struct u32_u32_pair change = tree_node_replace_refusal(self, refusal);
    self->unsupported_boxes = self->unsupported_boxes - change.first + change.second;
}

// admission.rs:158-177
// One body for the edits that read it: the count is kept by every edit of the
// tree and each undo, and a tree with no keyword pays for it in code alone.
struct keyword_uses tree_node_keyword_uses(struct tree_node *self) {
    struct keyword_uses uses = self->keyword_children;
    uint32_t authored = style_box_style_has_flex_item_keywords(self->style);
    switch (self->style->display) {
    case STYLE_DISPLAY_CONTENTS:
        uses.unread += authored;
        return uses;
    case STYLE_DISPLAY_FLEX:
    case STYLE_DISPLAY_INLINE_FLEX:
        break;
    default:
        uses.unread += uses.items;
        break;
    }
    uses.items = authored;
    if (self->style->display == STYLE_DISPLAY_NONE || self->style->position == STYLE_POSITION_FIXED
        || self->style->position == STYLE_POSITION_ABSOLUTE) {
        uses.unread += uses.items;
        uses.items = 0;
    }
    return uses;
}

// admission.rs:181-191
uint32_t simple_tree_unsupported_boxes(struct simple_tree *self, struct node_key k) {
    if (node_key_is_anonymous_text(k))
        return style_box_style_admission(simple_tree_style(self, k), simple_tree_text_style(self, k),
                                         (struct text_class_option){})
            .some;
    struct tree_node *node = simple_tree_node(self, k);
    if (node->style->display == STYLE_DISPLAY_NONE)
        return 0;
    return node->unsupported_boxes;
}

// admission.rs:193-221
// Follow only a child whose subtree contains a participating refused box.
struct layout_refusal_option simple_tree_subtree_refusal(struct simple_tree *self, struct node_key key) {
    if (node_key_is_anonymous_text(key))
        return style_box_style_admission(simple_tree_style(self, key), simple_tree_text_style(self, key),
                                         (struct text_class_option){});
    struct node_key root = key;
    size_t next = 0;
    while (true) {
        struct tree_node *node = simple_tree_node(self, key);
        if (node->unsupported_boxes != 0 && node->style->display != STYLE_DISPLAY_NONE) {
            if (node->refusal)
                return (struct layout_refusal_option){true, *node->refusal};
            struct size_option child = refusing_children_next(&node->refusing_children, next);
            if (child.some && child.value < node->children.count) {
                key = node->children.at[child.value];
                next = 0;
                continue;
            }
        }
        if (node_key_equal(key, root))
            return (struct layout_refusal_option){};
        next = simple_tree_child_index(self, key).value + 1;
        key = node->parent.value;
    }
}

// admission.rs:223-226
void simple_tree_adjust_unsupported(struct simple_tree *self, struct node_key_option parent, uint32_t old,
                                    uint32_t new) {
    size_t left = SIZE_MAX;
    struct refusal_walk walk = refusal_walk_new(parent, old, new);
    simple_tree_advance_refusal(self, &walk, &left);
}

// admission.rs:228-232
void simple_tree_adjust_child_refusal(struct simple_tree *self, struct node_key child, uint32_t old,
                                      uint32_t new) {
    size_t left = SIZE_MAX;
    struct refusal_walk walk =
        refusal_walk_with_child(refusal_walk_new(simple_tree_parent(self, child), old, new), child);
    simple_tree_advance_refusal(self, &walk, &left);
}

// admission.rs:235-267
bool simple_tree_advance_refusal(struct simple_tree *self, struct refusal_walk *walk, size_t *left) {
    while (walk->next.some) {
        struct node_key key = walk->next.value;
        if (*left == 0)
            return false;
        if (walk->flag.some) {
            struct node_key child = walk->flag.value.first;
            bool refused = walk->flag.value.second;
            size_t index = simple_tree_child_index(self, child).value;
            struct refusing_children *flags = &simple_tree_node_mut(self, key)->refusing_children;
            if (!refusing_children_write_flag(flags, index, refused, left))
                return false;
            walk->flag = (struct node_key_bool_pair_option){};
        }
        if (*left == 0)
            return false;
        *left -= 1;
        struct tree_node *n = simple_tree_node_mut(self, key);
        uint32_t before = n->unsupported_boxes;
        n->unsupported_boxes = before - walk->old + walk->new;
        if (n->style->display == STYLE_DISPLAY_NONE) {
            walk->next = (struct node_key_option){};
            break;
        }
        uint32_t after = n->unsupported_boxes;
        walk->next = n->parent;
        walk->flag = admission_pending_flag(walk->next, key, before, after);
    }
    return true;
}

// admission.rs:279-286
struct refusal_walk refusal_walk_new(struct node_key_option next, uint32_t old, uint32_t new) {
    return (struct refusal_walk){
        .next = old != new ? next : (struct node_key_option){}, .old = old, .new = new};
}

// admission.rs:288-291
struct refusal_walk refusal_walk_with_child(struct refusal_walk self, struct node_key child) {
    self.flag = admission_pending_flag(self.next, child, self.old, self.new);
    return self;
}

// admission.rs:294-301
static struct node_key_bool_pair_option admission_pending_flag(struct node_key_option parent,
                                                               struct node_key child, uint32_t before,
                                                               uint32_t after) {
    if (parent.some && (before == 0) != (after == 0))
        return (struct node_key_bool_pair_option){true, {child, after != 0}};
    return (struct node_key_bool_pair_option){};
}

// admission.rs:304-319
bool simple_tree_edit_refusal_flags_bool(struct simple_tree *self, struct node_key parent,
                                         bool (*edit)(void *context, struct refusing_children *),
                                         void *context) {
    return edit(context, &simple_tree_node_mut(self, parent)->refusing_children);
}

// admission.rs:304-319
void simple_tree_edit_refusal_flags_unit(struct simple_tree *self, struct node_key parent,
                                         void (*edit)(void *context, struct refusing_children *),
                                         void *context) {
    edit(context, &simple_tree_node_mut(self, parent)->refusing_children);
}

// admission.rs:322-329
bool simple_tree_advance_bitmap(struct simple_tree *self, struct node_key parent, struct bitmap_edit *edit,
                                size_t *left) {
    return refusing_children_advance(&simple_tree_node_mut(self, parent)->refusing_children, edit, left);
}
