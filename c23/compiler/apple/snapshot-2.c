// apple/src/snapshot.rs
#include "apple.h"
#include "../base/host.h"
#if EXACT_IOS
#include "observation.h"
#endif

// snapshot.rs:376-415, the walk inside exact_snapshot_scroll_extent_inset
static struct f32_f32_f32_f32_tuple snapshot_scroll_walk(const struct snapshot_snapshot *scene,
                                                         struct u32_list ids, float ox, float oy) {
    float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
    EACH (id, ids) {
        const struct scene_item *item = snapshot_snapshot_item(scene, *id);
        if (!item)
            continue;
#if EXACT_NATIVE
        // UIKit mounts a commanded dialog in its own controller or storage, outside this scroll view.
        const struct scene_dialog_slice_pair *dialog =
            u64_scene_dialog_slice_pair_map_get(scene_dialog_of(&scene->sides), *id);
        if (dialog && dialog->first.commanded != 0)
            continue;
#endif
        float x = ox + item->node.x;
        float y = oy + item->node.y;
        float w = item->node.width;
        float h = item->node.height;
        if (isfinite(x) && isfinite(w)) {
            min_x = fminf(min_x, x);
            max_x = fmaxf(max_x, x + w);
        }
        if (isfinite(y) && isfinite(h)) {
            min_y = fminf(min_y, y);
            max_y = fmaxf(max_y, y + h);
        }
        if (item->children.count && (item->node.flags & SCROLLS) == 0
            && !u64_clip_rect_slice_pair_map_get(clip_rect_of(&scene->sides), *id)) {
            struct f32_f32_f32_f32_tuple child = snapshot_scroll_walk(scene, item->children, x, y);
            min_x = fminf(min_x, child.first);
            min_y = fminf(min_y, child.second);
            max_x = fmaxf(max_x, child.third);
            max_y = fmaxf(max_y, child.fourth);
        }
    }
    return (struct f32_f32_f32_f32_tuple){min_x, min_y, max_x, max_y};
}

// snapshot.rs:423, the `inner` closure of exact_snapshot_scroll_extent_inset
static float snapshot_scroll_inner(float span, float inset) {
    return fmaxf(span - 2.0f * inset, 0.0f);
}

// snapshot.rs:369-435
void exact_snapshot_scroll_extent_inset(const void *raw, uint32_t scroll, float inset, float *width,
                                        float *height) {
    HOST_CALL;
    const struct snapshot_snapshot *scene = &((const struct snapshot_held *)raw)->scene;
    float w = 0.0f, h = 0.0f;
    const struct scene_item *item = snapshot_snapshot_item(scene, scroll);
    if (item) {
        const struct scroll_extent_slice_pair *extent =
            u64_scroll_extent_slice_pair_map_get(scroll_extent_of(&scene->sides), scroll);
        float extent_w = extent ? extent->first.width : 0.0f;
        float extent_h = extent ? extent->first.height : 0.0f;
        // Published extents include both borders. For inferred axes, move
        // the origin before taking the union so a child can cross that edge.
        if (extent_w > 0.0f && extent_h > 0.0f) {
            w = snapshot_scroll_inner(extent_w, inset);
            h = snapshot_scroll_inner(extent_h, inset);
        } else {
            struct f32_f32_f32_f32_tuple bounds = snapshot_scroll_walk(scene, item->children, -inset, -inset);
            w = extent_w > 0.0f ? snapshot_scroll_inner(extent_w, inset) : bounds.third - bounds.first;
            h = extent_h > 0.0f ? snapshot_scroll_inner(extent_h, inset) : bounds.fourth - bounds.second;
        }
    }
    *width = w;
    *height = h;
}

// snapshot.rs:439-446
const struct scene_entry *exact_snapshot_entries(const void *raw, size_t *count) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    *count = h->entries.count;
    return h->entries.at;
}

// snapshot.rs:450-454
const uint8_t *exact_snapshot_error(const void *raw, size_t *len) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    *len = h->error.length;
    return (const uint8_t *)h->error.at;
}

// snapshot.rs:458-462
void exact_snapshot_free(void *raw) {
    HOST_CALL;
    if (raw)
        let_go(raw);
}

// snapshot.rs:466-473
bool exact_snapshot_seed_base(void *raw, const void *revision) {
    HOST_CALL;
    const struct snapshot_held *held = raw;
    struct scene_revision r = scene_revision_clone(revision);
    r.header.base = held->scene.header.revision;
    return exact_snapshot_apply(raw, &r);
}

// snapshot.rs:477-481
void *exact_revision_wrong_base(const void *raw) {
    HOST_CALL;
    struct scene_revision r = scene_revision_clone(raw);
    r.header.base += 1;
    return hold(BOX(r));
}

// snapshot.rs:486-496
void *exact_snapshot_whole(const void *raw) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    struct producer p = {};
    struct slice error = {};
    if (!producer_new(h->scene.header.session, h->scene.header.generation, &p, &error))
        UNREACHABLE("held identity");
    struct scene_revision_option whole = {};
    if (!producer_next(&p, snapshot_snapshot_tables(&h->scene), &whole, &error))
        UNREACHABLE("held tables");
    if (!whole.some)
        UNREACHABLE("whole");
    whole.value.header.revision = h->scene.header.revision;
    return hold(BOX(whole.value));
}

// snapshot.rs:501-504
void *exact_revision_fixture(const uint8_t *bytes, size_t len) {
#if EXACT_IOS
    HOST_CALL;
    struct scene_revision revision = {};
    if (!bytes || len > UINT32_MAX ||
        !apple_read_fixture((struct slice){(const char *)bytes, (uint32_t)len}, &revision))
        return nullptr;
    return hold(BOX(revision));
#else
    (void)bytes;
    (void)len;
    UNTRANSLATED; // macOS needs the fixture reader for its own scene layout.
#endif
}

// snapshot.rs:509-513
const uint32_t *exact_snapshot_all(const void *raw, size_t *count) {
    HOST_CALL;
    struct u32_list all = snapshot_held_ensure_all((struct snapshot_held *)raw);
    *count = all.count;
    return all.at;
}

// snapshot.rs:519-523
int64_t exact_snapshot_place(const void *raw, uint32_t node) {
    HOST_CALL;
    struct u32_list all = snapshot_held_ensure_all((struct snapshot_held *)raw);
    for (uint32_t i = 0; i < all.count; i++) {
        if (all.at[i] == node)
            return i;
    }
    return -1;
}

// snapshot.rs:528-539
const uint32_t *exact_snapshot_children(const void *raw, uint32_t node, size_t *count) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    const struct scene_item *item = snapshot_snapshot_item(&h->scene, node);
    struct u32_list children = item ? item->children : (struct u32_list){};
    *count = children.count;
    return children.at;
}

// snapshot.rs:544-573
const void *exact_snapshot_row(const void *raw, uint32_t table, uint64_t key) {
    HOST_CALL;
    const struct snapshot_snapshot *scene = &((const struct snapshot_held *)raw)->scene;
    EACH_SIDE(side) {
        if (side->table != table || !side->by_node)
            continue;
        const struct side_map *map = side_of(side, &scene->sides);
        uint32_t i = side_find(side, map, (uint32_t)key);
        if (i == NONE)
            return nullptr;
        return side_entry_row(side, map, i);
    }
    return nullptr;
}

// snapshot.rs:579-604
uint64_t exact_snapshot_node_table_mask(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_snapshot *scene = &((const struct snapshot_held *)raw)->scene;
    uint64_t mask = 0;
    EACH_SIDE(side) {
        // `RowTemplate` is an SDUI/catalogue metadata row with no visual effect on rasterization. The table
        // exists only where this condition holds; elsewhere no side carries it.
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
        if (side->table == SCENE_TABLE_ROW_TEMPLATE)
            continue;
#endif
        if (side->by_node && side_find(side, side_of(side, &scene->sides), node) != NONE)
            mask |= scene_header_table_bit(side->table);
    }
    return mask;
}

#if EXACT_NATIVE || EXACT_SHORTCUTS || EXACT_ADVISORY || EXACT_CANVAS_IMAGES || EXACT_TIER2_TEXT             \
    || EXACT_VECTORS
// snapshot.rs:623-625 and the arms of the match in exact_snapshot_side_text. Each arm that reads a
// row's text is listed; GlyphLines is off, and the other tables have no text read here.
static bool snapshot_side_reads_text(uint32_t table) {
    switch (table) {
#if EXACT_VECTORS
    case SCENE_TABLE_VECTOR_PAINT:
#endif
#if EXACT_CANVAS_IMAGES
    case SCENE_TABLE_IMAGE_SOURCE:
#endif
#if EXACT_TIER2_TEXT
    case SCENE_TABLE_GLYPH_LINES:
#endif
#if EXACT_SHORTCUTS || EXACT_NATIVE
    case SCENE_TABLE_SHORTCUT:
#endif
#if EXACT_ADVISORY || EXACT_NATIVE
    case SCENE_TABLE_ADVISORY_TITLE:
#endif
#if EXACT_NATIVE && EXACT_FIELD_DECORATIONS
    case SCENE_TABLE_FIELD_DECORATIONS:
#endif
#if EXACT_NATIVE && EXACT_APPLE_MARKDOWN
    case SCENE_TABLE_MARKDOWN_RUNS:
#endif
#if EXACT_NATIVE
    case SCENE_TABLE_DRAG_OFFER:
    case SCENE_TABLE_DROP_TARGET:
    case SCENE_TABLE_ENTRY:
    case SCENE_TABLE_HREF:
    case SCENE_TABLE_PARAGRAPH_LINKS:
    case SCENE_TABLE_ACCESS_ACTIONS:
    case SCENE_TABLE_ACCESS_DETAILS:
    case SCENE_TABLE_GESTURE:
    case SCENE_TABLE_REORDER:
    case SCENE_TABLE_CHROME:
    case SCENE_TABLE_CHROME_ITEM:
#endif
#if EXACT_NATIVE && EXACT_MAC_TYPE_SELECT
    case SCENE_TABLE_KEYBOARD_HINTS:
#endif
#if EXACT_NATIVE
    case SCENE_TABLE_POINTER_TARGET:
    case SCENE_TABLE_MENU_COMMAND:
    case SCENE_TABLE_DIALOG:
    case SCENE_TABLE_FIELD_HINTS:
    case SCENE_TABLE_WEB_VIEW_SOURCE:
    case SCENE_TABLE_VIDEO_MEDIA:
    case SCENE_TABLE_NATIVE_VIEW_DATA:
#endif
#if EXACT_NATIVE && EXACT_HATCHES
    case SCENE_TABLE_HATCH:
#endif
#if EXACT_NATIVE
    case SCENE_TABLE_TAB_BAR_ITEM:
    case SCENE_TABLE_BOX_SHADOW:
    case SCENE_TABLE_KEYFRAME_ANIM:
#endif
        return true;
    default:
        return false;
    }
}

// The text of the row of `table` at `node`. A navigation entry is keyed by the whole node; the other
// tables by its low 32 bits, as `row` takes it.
static struct slice snapshot_side_text_of(const struct snapshot_snapshot *scene, uint32_t table,
                                          uint64_t node) {
    EACH_SIDE(side) {
        if (side->table != table)
            continue;
        const struct side_map *map = side_of(side, &scene->sides);
        uint64_t key = table == SCENE_TABLE_ENTRY ? node : (uint32_t)node;
        uint32_t i = side_find(side, map, key);
        if (i == NONE)
            return TEXT("");
        return *side_entry_text(side, map, i);
    }
    return TEXT("");
}
#endif

#if EXACT_NATIVE || EXACT_SHORTCUTS || EXACT_ADVISORY || EXACT_CANVAS_IMAGES || EXACT_TIER2_TEXT             \
    || EXACT_VECTORS
// snapshot.rs:617-681
const uint8_t *exact_snapshot_side_text(const void *raw, uint32_t table, uint64_t node, size_t *count) {
    HOST_CALL;
    const struct snapshot_snapshot *scene = &((const struct snapshot_held *)raw)->scene;
    struct slice text = TEXT("");
    if (snapshot_side_reads_text(table))
        text = snapshot_side_text_of(scene, table, node);
    *count = text.length;
    return (const uint8_t *)text.at;
}
#endif

#if EXACT_NATIVE
// snapshot.rs:690-732
void exact_snapshot_visit_reorders(const void *raw, void *ctx,
                                   void (*emit)(void *, const struct exact_reorder_row *, const uint8_t *,
                                                size_t)) {
    HOST_CALL;
    if (!raw)
        return;
    if (!emit)
        return;
    const struct snapshot_snapshot *scene = &((const struct snapshot_held *)raw)->scene;
    EACH (e, reorder_of(&scene->sides)) {
        const struct reorder *row = &e->value.first;
        const struct slice *text = &e->value.second;
        float row_y = row->first_y;
        float row_height = 0.0f;
        if (row->role == 1) {
            // Include the section and card offsets in the scroll document.
            const struct scene_item *item = snapshot_snapshot_item(scene, row->row_node);
            if (!item)
                continue;
            float y = item->node.y;
            uint32_t node = row->row_node;
            if (SECTION_REORDER && row->flags != 0) {
                struct u32_option parent = snapshot_snapshot_parent(scene, node);
                while (parent.some && parent.value != row->parent_list) {
                    const struct scene_item *ancestor = snapshot_snapshot_item(scene, parent.value);
                    if (!ancestor)
                        UNREACHABLE("mounted ancestor");
                    y += ancestor->node.y;
                    node = parent.value;
                    parent = snapshot_snapshot_parent(scene, node);
                }
            }
            row_y = y;
            row_height = item->node.height;
        }
        struct exact_reorder_row out = {
            .node = row->node,
            .role = row->role,
            .parent_list = row->parent_list,
            .row_node = row->row_node,
            .flags = row->flags,
            .index = row->index,
            .id_len = row->id_len,
            .row_y = row_y,
            .row_height = row_height,
        };
        emit(ctx, &out, (const uint8_t *)text->at, text->length);
    }
}
#endif

#if EXACT_APPLE_CANVAS || EXACT_APPLE_WORLD
// WorldView requires this symbol so a non-canvas library fails at link time (snapshot.rs:194).
bool exact_snapshot_admits_canvas(void) {
    return true;
}
#endif

// snapshot.rs:853-862
bool snapshot_uikit_presentation(const struct scene_revision *r, struct slice *error) {
    enum host host = EXACT_HOST_APPKIT ? HOST_APPKIT : HOST_UIKIT;
#if EXACT_APPLE_CANVAS || EXACT_APPLE_WORLD
    return scene_revision_presentable_with_canvas(r, host, error);
#else
    return scene_revision_presentable(r, host, error);
#endif
}
