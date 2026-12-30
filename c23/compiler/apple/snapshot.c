// apple/src/snapshot.rs
#include "apple.h"
#include "../base/host.h"

static void snapshot_trim_vec_scene_entry(struct scene_entry_list *v, size_t high, size_t keep);
static void snapshot_trim_vec_u32(struct u32_list *v, size_t high, size_t keep);
static void snapshot_held_sync_applied(struct snapshot_held *self, const struct scene_revision *r);
static struct u32_list snapshot_held_ensure_order(struct snapshot_held *self);
void snapshot_held_collect_all(struct snapshot_held *self, void (*visit)(void *context),
                                      void *context);

// snapshot.rs:36-61
const uint32_t *exact_snapshot_grid_update(void *raw, const void *revision, double scale,
                                           const uint32_t *dirty, size_t len, size_t *count) {
    HOST_CALL;
    struct snapshot_held *h = raw;
    const struct scene_revision *r = revision;
    struct u32_list ids =
        len == 0 ? (struct u32_list){}
                 : (struct u32_list){.at = (uint32_t *)dirty, .count = (uint32_t)len, .room = (uint32_t)len};
    struct u32_list removed = {};
    EACH (row, r->removals)
        if (row->table == SCENE_TABLE_NODE)
            PUSH(&removed, (uint32_t)row->key);
    struct u32_list updated =
        pixel_grid_update(&h->grid, &h->scene, r->header.whole != 0, scale, ids, removed);
    *count = updated.count;
    return updated.at;
}

// snapshot.rs:66-80
struct exact_pixel_rect exact_snapshot_pixel_rect(const void *raw, int64_t parent,
                                                  struct exact_pixel_rect r) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    struct u32_option node = parent >= 0 && parent <= UINT32_MAX ? (struct u32_option){true, (uint32_t)parent}
                                                                 : (struct u32_option){};
    struct f64_x4 frame =
        pixel_grid_frame(&h->grid, node, (struct f64_x4){.at = {r.x, r.y, r.width, r.height}});
    return (struct exact_pixel_rect){
        .x = frame.at[0],
        .y = frame.at[1],
        .width = frame.at[2],
        .height = frame.at[3],
    };
}

// snapshot.rs:82-87
static void snapshot_trim_vec_scene_entry(struct scene_entry_list *v, size_t high, size_t keep) {
    // Capacity only: nothing the scene reads depends on it.
    (void)v;
    (void)high;
    (void)keep;
}

// snapshot.rs:82-87
static void snapshot_trim_vec_u32(struct u32_list *v, size_t high, size_t keep) {
    // Capacity only: nothing the scene reads depends on it.
    (void)v;
    (void)high;
    (void)keep;
}

// snapshot.rs:103-143
static void snapshot_held_sync_applied(struct snapshot_held *self, const struct scene_revision *r) {
    self->name = (struct slice){};
    bool whole = r->header.whole != 0;
    if (whole)
        self->modal_nodes.count = 0;
    // A generation replacement can remove and reintroduce the same node.
    bool entries_changed = whole || r->entries.count != 0;
    EACH (rem, r->removals) {
        entries_changed |= rem->table == SCENE_TABLE_ENTRY;
        if (rem->table == SCENE_TABLE_NODE || rem->table == SCENE_TABLE_AUTHORED)
            u32_set_remove(&self->modal_nodes, (uint32_t)rem->key);
    }
    if (entries_changed) {
        self->entries.count = 0;
        EACH (entry, snapshot_snapshot_entries(&self->scene))
            PUSH(&self->entries, (*entry)->first);
        snapshot_trim_vec_scene_entry(&self->entries, 64, 16);
    }
    EACH (row, scene_authored_rows(r)) {
        if (row->role == SCENE_ROLE_ALERTDIALOG)
            u32_set_add(&self->modal_nodes, row->node);
        else
            u32_set_remove(&self->modal_nodes, row->node);
    }
    if (whole || r->removals.count != 0) {
        // A scroll can replace as many nodes as it removes. Size the
        // invalidated traversal buffers against the applied tree.
        size_t live = snapshot_snapshot_node_count(&self->scene);
        struct u32_list *buffers[] = {&self->order, &self->all, &self->stack};
        for (size_t i = 0; i < sizeof buffers / sizeof buffers[0]; i++) {
            buffers[i]->count = 0;
            snapshot_trim_vec_u32(buffers[i], 128, live > 32 ? live : 32);
        }
    }
}

// snapshot.rs:144-155
static struct u32_list snapshot_held_ensure_order(struct snapshot_held *self) {
    if (!self->order_ready) {
        self->order = snapshot_snapshot_reading_order(&self->scene);
        self->order_ready = true;
    }
    return self->order;
}

// snapshot.rs:156-164
struct u32_list snapshot_held_ensure_all(struct snapshot_held *self) {
    if (!self->all_ready)
        snapshot_held_collect_all(self, nullptr, nullptr);
    return self->all;
}

// snapshot.rs:166-183
void snapshot_held_collect_all(struct snapshot_held *self, void (*visit)(void *context),
                                      void *context) {
    // A valid scene can have an arbitrarily deep chain. Reuse the stack
    // across reads and keep only siblings that still need visiting.
    struct u32_list *stack = &self->stack;
    struct u32_list *all = &self->all;
    all->count = 0;
    EACH_BACK (root, snapshot_snapshot_roots(&self->scene))
        PUSH(stack, *root);
    uint32_t *popped;
    while ((popped = POP(stack))) {
        uint32_t id = *popped;
        if (visit)
            visit(context);
        PUSH(all, id);
        const struct scene_item *item = snapshot_snapshot_item(&self->scene, id);
        if (item)
            EACH_BACK (child, item->children)
                PUSH(stack, *child);
    }
    snapshot_trim_vec_u32(all, 128, 32);
    snapshot_trim_vec_u32(stack, 128, all->count > 32 ? all->count : 32);
    self->all_ready = true;
}

// snapshot.rs:188-190
void *exact_snapshot_create(void) {
    HOST_CALL;
    return hold(NEW(struct snapshot_held));
}

// snapshot.rs:204-227
bool exact_snapshot_apply(void *raw, const void *revision) {
    HOST_CALL;
    struct snapshot_held *h = raw;
    const struct scene_revision *r = revision;
    struct slice error = {};
    if (!snapshot_uikit_presentation(r, &error)) {
        h->error = error;
        return false;
    }
    if (!snapshot_snapshot_apply(&h->scene, r, &error)) {
        h->error = format("{}; request a whole snapshot with Engine::refuse", error);
        return false;
    }
    h->order_ready = false;
    h->all_ready = false;
    snapshot_held_sync_applied(h, r);
    return true;
}

// snapshot.rs:231-233
const struct scene_header *exact_snapshot_header(const void *raw) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    return &h->scene.header;
}

// snapshot.rs:237-242
const struct scene_node *exact_snapshot_node(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    const struct scene_item *item = snapshot_snapshot_item(&h->scene, node);
    return item ? &item->node : nullptr;
}

// snapshot.rs:246-249
int64_t exact_snapshot_parent(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    struct u32_option parent = snapshot_snapshot_parent(&h->scene, node);
    return parent.some ? (int64_t)parent.value : -1;
}

// snapshot.rs:253-258
const struct scene_font *exact_snapshot_font(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    const struct scene_font_slice_pair *row =
        u64_scene_font_slice_pair_map_get(scene_font_of(&h->scene.sides), node);
    return row ? &row->first : nullptr;
}

// snapshot.rs:262-273
const uint8_t *exact_snapshot_text(const void *raw, uint32_t node, size_t *len) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    const struct scene_text_slice_pair *row =
        u64_scene_text_slice_pair_map_get(scene_text_of(&h->scene.sides), node);
    struct slice text = row ? row->second : (struct slice){};
    *len = text.length;
    return (const uint8_t *)text.at;
}

// snapshot.rs:277-289
const uint8_t *exact_snapshot_name(void *raw, uint32_t node, size_t *len) {
    HOST_CALL;
    struct snapshot_held *h = raw;
    struct slice_option name = snapshot_snapshot_name(&h->scene, node);
    h->name = name.some ? name.value : (struct slice){};
    *len = h->name.length;
    return (const uint8_t *)h->name.at;
}

// snapshot.rs:293-295
uint32_t exact_snapshot_role(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    struct scene_role_option role = snapshot_snapshot_role(&h->scene, node);
    return role.some ? (uint32_t)role.value : (uint32_t)SCENE_ROLE_NONE;
}

// snapshot.rs:299-301
bool exact_snapshot_inert(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    return snapshot_snapshot_inert(&h->scene, node);
}

// snapshot.rs:307-309
bool exact_snapshot_navigation_covered(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    return snapshot_snapshot_navigation_covered(&h->scene, node);
}

// snapshot.rs:314-321
bool exact_snapshot_native_chrome_control_exposed(const void *raw, uint32_t node) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    return snapshot_snapshot_native_chrome_control_exposed(&h->scene, node);
}

// snapshot.rs:328-339
bool exact_snapshot_accepts_target(const void *raw, uint32_t node, uint32_t generation) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    return snapshot_snapshot_accepts_target(&h->scene,
                                            scene_target_new(h->scene.header.revision, node, generation));
}

// snapshot.rs:343-347
const uint32_t *exact_snapshot_order(const void *raw, size_t *count) {
    HOST_CALL;
    struct snapshot_held *h = (struct snapshot_held *)raw;
    struct u32_list order = snapshot_held_ensure_order(h);
    *count = order.count;
    return order.at;
}

// snapshot.rs:351-353
bool exact_snapshot_has_modal(const void *raw) {
    HOST_CALL;
    const struct snapshot_held *h = raw;
    return h->modal_nodes.count != 0;
}

// snapshot.rs:357-364
void exact_snapshot_scroll_extent(const void *raw, uint32_t scroll, float *width, float *height) {
    exact_snapshot_scroll_extent_inset(raw, scroll, 0.0f, width, height);
}
