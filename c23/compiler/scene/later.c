// scene/src/later.rs
#include "scene.h"

#define REACH 1.5f

#if EXACT_LATER_ROWS
static void later_leave_out(const struct later *self, struct scene_revision *r);
#endif

#if EXACT_LATER_ROWS
// The tables of plain content and of an ordinary scroller. A node with a row in any other table is
// not held back, because something besides its parent can refer to it.
#define PLAIN                                                                                                \
    TEXT("Text Label Authored Font Slop Site Paint PaintOrder TextColour ClipRect Heading TextStyle "        \
         "ImageSource ImageStyle Effect Href BoxShadow BorderPattern LinearGradient GlyphLines "             \
         "PressFeedback PressCue ColourRoles ButtonFace ParagraphLinks ScrollExtent ScrollEdge "             \
         "ScrollPolicy Refresh TextLanguage ScrollClip HoverFeedback ScrollZoom")
#endif

#if EXACT_LATER_ROWS
// later.rs:42-46
void unplain_side(const struct side *side, struct unplain *self) {
    if (side->by_node
        && !scene_spelled(PLAIN, (struct slice){side->name, (uint32_t)strlen(side->name)}).some) {
        struct side_rows rows = *side_rows(side, self->first);
        EACH_ROW(row, side, rows) {
            u32_set_add(&self->second, (uint32_t)side_key(side, row));
        }
    }
}
#endif

#if EXACT_LATER_ROWS
// later.rs:51-55
void without_side(const struct side *side, struct without *self) {
    if (side->by_node) {
        struct side_rows *rows = side_rows(side, self->first);
        uint32_t kept = 0;
        for (uint32_t i = 0; i < rows->count; i++) {
            void *row = side_row(side, *rows, i);
            if (u32_set_has(self->second, (uint32_t)side_key(side, row)))
                continue;
            if (kept != i)
                memcpy(side_row(side, *rows, kept), row, side->size);
            kept++;
        }
        rows->count = kept;
    }
}
#endif

#if EXACT_LATER_ROWS
// later.rs:60-70
void only_side(const struct side *side, struct only *self) {
    const struct side_map *from = side_of(side, self->first);
    if (side->by_node && from->count != 0) {
        struct side_map *to = side_of_mut(side, &self->third);
        EACH (node, self->second) {
            uint64_t key = *node;
            uint32_t at = side_find(side, from, key);
            if (at != NONE)
                side_insert(side, to, key, side_entry_row(side, from, at), *side_entry_text(side, from, at));
        }
    }
}
#endif

#if EXACT_LATER_ROWS
// later.rs:83-86
const struct scene_node *page_plain(const struct page *self, uint32_t id) {
    const size_t *at = u32_size_map_get(self->at, id);
    if (!at)
        return nullptr;
    const struct scene_node *node = &self->revision->nodes.at[*at];
    return u32_set_has(self->unplain, id) ? nullptr : node;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:88-90
struct u32_list page_children(const struct page *self, const struct scene_node *node) {
    return (struct u32_list){self->revision->children.at + node->children_offset, node->children_count};
}
#endif

#if EXACT_LATER_ROWS
// later.rs:92-98
const struct scene_node *page_content(const struct page *self, uint32_t id) {
    const uint32_t FLAGS = PRESSABLE | FOCUSABLE | FLAG_DISABLED | LAYOUTRTL | IMAGELAZY;
    const struct slice KINDS = TEXT("Box Text Pressable Button Image");
    const struct scene_node *node = page_plain(self, id);
    if (!node || (node->flags & ~FLAGS) != 0)
        return nullptr;
    struct scene_kind_option kind = scene_kind_of(node->kind);
    if (!kind.some || !scene_spelled(KINDS, scene_kind_name(kind.value)).some)
        return nullptr;
    return node;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:101-110
void page_open(const struct page *self, uint32_t id, struct u32_list *found, struct u32_u32_pair_list *rows) {
    const size_t *at = u32_size_map_get(self->at, id);
    if (!at)
        return;
    struct u32_list children = page_children(self, &self->revision->nodes.at[*at]);
    EACH (child, children) {
        const struct scene_node *plain = page_plain(self, *child);
        if (plain && (plain->flags & SCROLLS) != 0) {
            page_walk(self, plain, 0.f, found, rows);
        } else if (page_content(self, *child)) {
            page_open(self, *child, found, rows);
        }
    }
}
#endif

#if EXACT_LATER_ROWS
// later.rs:113-118
bool page_waits(const struct page *self, uint32_t id, struct u32_list *found) {
    const struct scene_node *node = page_content(self, id);
    if (!node)
        return false;
    PUSH(found, id);
    struct u32_list children = page_children(self, node);
    EACH (child, children) {
        if (!page_waits(self, *child, found))
            return false;
    }
    return true;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:121-135
void page_walk(const struct page *self, const struct scene_node *parent, float top, struct u32_list *found,
               struct u32_u32_pair_list *rows) {
    struct u32_list children = page_children(self, parent);
    EACH (child, children) {
        const struct scene_node *node = page_content(self, *child);
        if (!node)
            continue;
        uint32_t known = found->count;
        float start = top + node->y;
        if (start < self->line) {
            page_walk(self, node, start, found, rows);
        } else if (page_waits(self, *child, found)) {
            struct u32_u32_pair pair = {parent->node, *child};
            PUSH(rows, pair);
        } else {
            found->count = known;
        }
    }
}
#endif

#if EXACT_LATER_ROWS
static bool node_is_new(const struct snapshot_snapshot *walked, const struct scene_node *node) {
    const struct scene_item *item = snapshot_snapshot_item(walked, node->node);
    return !item || item->node.generation != node->generation;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:141-148
void later_opens(struct later *self, const struct snapshot_snapshot *walked, const struct scene_revision *r) {
    struct u32_list opened = {};
    EACH (entry, r->entries) {
        if (entry->modal_group != 0)
            continue;
        for (uint32_t i = 0; i < r->nodes.count; i++) {
            const struct scene_node *node = &r->nodes.at[i];
            if (node->node == entry->node && node_is_new(walked, node)) {
                PUSH(&opened, entry->node);
                break;
            }
        }
    }
    self->opened = opened;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:152-184
void later_hold(struct later *self, struct scene_revision *r, float window, bool more) {
    struct u32_list opened = self->opened;
    self->opened = (struct u32_list){};
    if (r->header.whole != 0) {
        *self = (struct later){};
        return;
    }
    more = more && opened.count != 0 && r->nodes.count > LATER_STEP;
    if (self->nodes.count == 0 && !more)
        return;
    later_forget(self, r);
    struct u32_size_map at = {};
    for (uint32_t i = 0; i < r->nodes.count; i++)
        u32_size_map_put(&at, r->nodes.at[i].node, i);
    struct page page = {.revision = r, .at = at, .line = window * REACH};
    if (self->nodes.count != 0)
        later_follow(self, &page);
    if (more) {
        struct unplain unplain = {.first = r};
        EACH_SIDE(side) unplain_side(side, &unplain);
        page.unplain = unplain.second;
        struct u32_list found = {};
        struct u32_u32_pair_list rows = {};
        EACH (id, opened)
            page_open(&page, *id, &found, &rows);
        if (found.count >= LATER_STEP) {
            self->idle = false;
            self->hurry = false;
            EACH (id, found)
                u32_set_add(&self->nodes, *id);
            EXTEND(&rows, self->rows);
            self->rows = rows;
        }
    }
    if (self->nodes.count != 0)
        later_leave_out(self, r);
}
#endif

#if EXACT_LATER_ROWS
// later.rs:187-199
void later_forget(struct later *self, struct scene_revision *r) {
    struct u32_set gone = {};
    uint32_t kept = 0;
    for (uint32_t i = 0; i < r->removals.count; i++) {
        struct removal x = r->removals.at[i];
        uint32_t node = (uint32_t)x.key;
        bool unknown = x.table != SCENE_TABLE_ENTRY && u32_set_has(self->nodes, node);
        if (unknown && x.table == SCENE_TABLE_NODE)
            u32_set_add(&gone, node);
        if (!unknown)
            r->removals.at[kept++] = x;
    }
    r->removals.count = kept;
    struct u32_set remaining = {};
    EACH (node, self->nodes) {
        if (!u32_set_has(gone, *node))
            u32_set_add(&remaining, *node);
    }
    self->nodes = remaining;
    RETAIN(row, &self->rows, u32_set_has(self->nodes, row->second));
}
#endif

#if EXACT_LATER_ROWS
// later.rs:202-214
void later_follow(struct later *self, const struct page *page) {
    const struct scene_revision *r = page->revision;
    struct u32_list changed = {};
    EACH (node, r->nodes) {
        if (u32_set_has(self->nodes, node->node))
            PUSH(&changed, node->node);
    }
    while (changed.count != 0) {
        uint32_t id = changed.at[--changed.count];
        const size_t *at = u32_size_map_get(page->at, id);
        if (!at)
            continue;
        struct u32_list children = page_children(page, &r->nodes.at[*at]);
        EACH (child, children) {
            if (u32_set_add(&self->nodes, *child))
                PUSH(&changed, *child);
        }
    }
}
#endif

#if EXACT_LATER_ROWS
// later.rs:216-234
static void later_leave_out(const struct later *self, struct scene_revision *r) {
    struct u32_list all = r->children;
    struct u32_list children = {};
    for (uint32_t i = 0; i < r->header.roots; i++)
        PUSH(&children, all.at[i]);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < r->nodes.count; i++) {
        struct scene_node node = r->nodes.at[i];
        uint32_t own_at = node.children_offset, own_count = node.children_count;
        node.children_offset = children.count;
        bool stays = !u32_set_has(self->nodes, node.node);
        if (stays) {
            for (uint32_t j = 0; j < own_count; j++) {
                uint32_t child = all.at[own_at + j];
                if (!u32_set_has(self->nodes, child))
                    PUSH(&children, child);
            }
        }
        node.children_count = children.count - node.children_offset;
        if (stays)
            r->nodes.at[kept++] = node;
    }
    r->nodes.count = kept;
    r->children = children;
#if EXACT_NATIVE
    RETAIN(position, &r->positions, !u32_set_has(self->nodes, position->node));
#endif
    struct without without = {.first = r, .second = self->nodes};
    EACH_SIDE(side) without_side(side, &without);
}
#endif

#if EXACT_LATER_ROWS
// later.rs:237-252
struct u32_set_u32_set_pair later_next(struct later *self, const struct snapshot_snapshot *shown) {
    struct u32_set parents = {}, nodes = {};
    while (nodes.count < LATER_STEP || self->hurry) {
        struct u32_u32_pair *row = POP_FRONT(&self->rows);
        if (!row)
            break;
        u32_set_add(&parents, row->first);
        struct u32_list open = {};
        PUSH(&open, row->second);
        while (open.count != 0) {
            uint32_t id = open.at[--open.count];
            u32_set_remove(&self->nodes, id);
            u32_set_add(&nodes, id);
            const struct scene_item *item = snapshot_snapshot_item(shown, id);
            if (item)
                EXTEND(&open, item->children);
        }
    }
    return (struct u32_set_u32_set_pair){parents, nodes};
}
#endif

#if EXACT_LATER_ROWS
// later.rs:257-259
bool producer_waits(const struct producer *self) {
    return self->later.nodes.count != 0;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:262-264
void producer_hurry(struct producer *self) {
    self->later.hurry = true;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:267-269
bool producer_opens_page(const struct producer *self) {
    return self->later.opened.count != 0;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:273-275
void producer_hold(struct producer *self, struct scene_revision *r, float window, bool more) {
    later_hold(&self->later, r, window, more);
}
#endif

#if EXACT_LATER_ROWS
static void later_push_shown(const struct producer *self, struct scene_item_ref_list *items, uint32_t id) {
    const struct scene_item *item = snapshot_snapshot_item(&self->walked, id);
    if (!item)
        return;
    struct scene_item shown = {.node = item->node};
    EACH (child, item->children) {
        if (!u32_set_has(self->later.nodes, *child))
            PUSH(&shown.children, *child);
    }
    PUSH(items, BOX(shown));
}
#endif

#if EXACT_LATER_ROWS
// later.rs:280-296
bool producer_later(struct producer *self, struct scene_revision_option *out, struct slice *error) {
    *out = (struct scene_revision_option){};
    if (!producer_waits(self) || !producer_based(self))
        return true;
    bool was_idle = self->later.idle;
    self->later.idle = true;
    if (!was_idle)
        return true;
    struct scene_revision empty = {};
    if (!producer_own_effect_revision(self, &empty, error))
        return false;
    self->later.idle = false;
    struct u32_set_u32_set_pair next = later_next(&self->later, &self->walked);
    struct scene_item_ref_list items = {};
    EACH (id, next.first)
        later_push_shown(self, &items, *id);
    EACH (id, next.second)
        later_push_shown(self, &items, *id);
    struct only rows = {.first = &self->walked.sides, .second = next.second};
    EACH_SIDE(side) only_side(side, &rows);
    struct scene_revision made = {};
    if (!scene_encode_iter(empty.header, snapshot_snapshot_roots(&self->walked), items, &rows.third,
                           (struct removal_list){}, &made, error)) {
        return false;
    }
    *out = (struct scene_revision_option){true, made};
    return true;
}
#endif
