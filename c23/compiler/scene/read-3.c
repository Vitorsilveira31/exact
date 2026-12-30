// scene/src/read.rs
#include "modal-panels.h"

static struct u32_list snapshot_snapshot_cover_roots(const struct snapshot_snapshot *self);
static float scene_node_drawn_opacity(const struct scene_node *self, float opacity, bool styled);
#if EXACT_SCENE_ADMISSION
static void title_choice_consider(struct title_choice *self, uint32_t node, size_t depth);
static struct u32_size_pair_option snapshot_snapshot_title_scope(const struct snapshot_snapshot *self,
                                                                 uint32_t node,
                                                                 bool (*at_root)(void *context, uint32_t),
                                                                 void *context);
#endif

// read.rs:316-323
// Nodes where a cover starts. Retained trees can hide the subtree at its root.
static struct u32_list snapshot_snapshot_cover_roots(const struct snapshot_snapshot *self) {
    struct u32_list roots = {};
    EACH (id, self->covered)
        PUSH(&roots, *id);
#if EXACT_NATIVE
    EACH (row, self->sides.covered) {
        if (row->value.first.whole != 0)
            PUSH(&roots, row->value.first.node);
    }
#endif
    return roots;
}

#if EXACT_NATIVE
struct dialog_open {
    uint32_t node;
    bool modal;
};

static bool dialog_open_boundary(void *context, const struct snapshot_snapshot *self, uint32_t id) {
    const struct dialog_open *open = context;
    return id == open->node ? open->modal : snapshot_snapshot_inert_boundary(self, id);
}

// read.rs:350-360
bool snapshot_snapshot_dialog_can_open(const struct snapshot_snapshot *self, uint32_t node, bool modal) {
    const struct scene_dialog_slice_pair *dialog =
        u64_scene_dialog_slice_pair_map_get(self->sides.dialogs, node);
    if (!dialog || dialog->first.commanded == 0)
        return false;
    struct dialog_open open = {node, modal};
    return !snapshot_snapshot_inert_reading_skipping(
        self, node, nullptr, snapshot_snapshot_has_authored_inert(self), snapshot_snapshot_has_coverage(self),
        (struct u32_option){}, dialog_open_boundary, &open);
}
#endif

#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
// read.rs:365-371
// A dialog with a popover attribute can be shown either way. Only its presenter knows which
// command opened this generation.
bool snapshot_snapshot_set_modal_panels(struct snapshot_snapshot *self, struct u32_u32_pair_list panels) {
    if (u32_u32_pair_list_equal(self->modal_panels, panels))
        return false;
    self->modal_panels = panels;
    return true;
}
#endif

static bool all_reading_order_enter(void *context, const struct scene_item *item) {
    PUSH((struct u32_list *)context, item->node.node);
    return true;
}

static void all_reading_order_no_visit([[maybe_unused]] void *context, [[maybe_unused]] size_t place) {}

// read.rs:596-606
struct u32_list snapshot_snapshot_all_reading_order(const struct snapshot_snapshot *self) {
    struct u32_list out = {};
    struct u32_bool_pair_list stack = {};
    EACH (r, self->roots) {
        snapshot_snapshot_walk_preorder_with(self, *r, false, &stack, all_reading_order_no_visit, nullptr,
                                             all_reading_order_enter, &out);
    }
    return out;
}

// read.rs:936-943
// `opacity` as a host draws it. A pressable box has no platform look, so it fades while it is
// disabled, unless its author drew that state (`styled`, the `DisabledStyled` mark).
static float scene_node_drawn_opacity(const struct scene_node *self, float opacity, bool styled) {
    bool disabled = self->kind == SCENE_KIND_PRESSABLE && (self->flags & FLAG_DISABLED) != 0;
    return disabled && !styled && opacity == 1.f ? 0.45f : opacity;
}

#if EXACT_SCENE_ADMISSION
// read.rs:965-973
static void title_choice_consider(struct title_choice *self, uint32_t node, size_t depth) {
    if (!self->first.some || depth > self->depth) {
        self->depth = depth;
        self->first = (struct u32_option){true, node};
        self->rest = (struct u32_set){};
    } else if (depth == self->depth && self->first.value != node) {
        u32_set_add(&self->rest, node);
    }
}
#endif

#if EXACT_SCENE_ADMISSION
// read.rs:975-987
struct slice_option title_choice_resolve(const struct title_choice *self,
                                         const struct snapshot_snapshot *scene,
                                         struct u32_list (*order)(void *context), void *context) {
    if (!self->first.some)
        return (struct slice_option){};
    uint32_t first = self->first.value;
    uint32_t id = first;
    if (self->rest.count != 0) {
        struct u32_list ids = order(context);
        bool found = false;
        EACH_BACK (x, ids) {
            if (*x == first || u32_set_has(self->rest, *x)) {
                id = *x;
                found = true;
                break;
            }
        }
        if (!found)
            return (struct slice_option){};
    }
    const struct document_title_slice_pair *title =
        u64_document_title_slice_pair_map_get(scene->sides.titles, id);
    return title ? (struct slice_option){true, title->second} : (struct slice_option){};
}
#endif

#if EXACT_SCENE_ADMISSION
// read.rs:992-1018
static struct u32_size_pair_option snapshot_snapshot_title_scope(const struct snapshot_snapshot *self,
                                                                 uint32_t node,
                                                                 bool (*at_root)(void *context, uint32_t),
                                                                 void *context) {
    if (snapshot_snapshot_authored_inert(self, node))
        return (struct u32_size_pair_option){};
    size_t depth = 0;
    uint32_t id = node;
    for (;;) {
        if (at_root(context, id))
            return (struct u32_size_pair_option){true, {id, depth}};
        if (u32_set_has(self->covered, id))
            return (struct u32_size_pair_option){};
        struct u32_option parent = snapshot_snapshot_parent(self, id);
        // A bar replaces the header's views, leaving its metadata on the route.
#if EXACT_NATIVE
        const struct scene_covered_slice_pair *cover =
            u64_scene_covered_slice_pair_map_get(self->sides.covered, id);
        if (snapshot_snapshot_has_covered(self) && cover && cover->first.whole != 0) {
            if (!parent.some)
                return (struct u32_size_pair_option){};
            const struct chrome_slice_pair *chrome =
                u64_chrome_slice_pair_map_get(self->sides.chrome, parent.value);
            if (!chrome)
                return (struct u32_size_pair_option){};
            if (chrome->first.header != id || chrome->first.bar != BARS_BAR_HEADER)
                return (struct u32_size_pair_option){};
        }
#endif
        if (!parent.some)
            return (struct u32_size_pair_option){true, {id, depth}};
        id = parent.value;
        depth++;
    }
}
#endif

#if EXACT_SCENE_ADMISSION
static bool title_scope_no_root([[maybe_unused]] void *context, [[maybe_unused]] uint32_t id) {
    return false;
}

// read.rs:1020-1029
// The deepest active title, with later structural document order winning a tie.
struct slice_option snapshot_snapshot_document_title(const struct snapshot_snapshot *self,
                                                     struct u32_list (*order)(void *context), void *context) {
    struct title_choice choice = {};
    EACH (entry, self->sides.titles) {
        struct u32_size_pair_option scope =
            snapshot_snapshot_title_scope(self, entry->value.first.node, title_scope_no_root, nullptr);
        if (scope.some)
            title_choice_consider(&choice, entry->value.first.node, scope.value.second);
    }
    return title_choice_resolve(&choice, self, order, context);
}
#endif

#if EXACT_SCENE_ADMISSION
struct title_visit {
    uint64_t visit;
    struct title_choice choice;
};
MAP(title_visit_map, uint32_t, struct title_visit, u32_order);

static bool title_visit_has_root(void *context, uint32_t id) {
    return title_visit_map_has(*(struct title_visit_map *)context, id);
}

// read.rs:1031-1057
// Resolve metadata within each mounted visit, including pages below the top.
// Emit an absent title too so a retained item can return to its native default.
void snapshot_snapshot_visit_titles(const struct snapshot_snapshot *self,
                                    struct u32_list (*order)(void *context), void *order_context,
                                    void (*emit)(void *context, uint64_t, struct slice_option),
                                    void *emit_context) {
    struct title_visit_map visits = {};
    EACH (entry, self->sides.entries) {
        if (entry->value.first.node == 0)
            continue;
        title_visit_map_put(&visits, entry->value.first.node,
                            (struct title_visit){entry->value.first.visit, {}});
    }
    EACH (entry, self->sides.titles) {
        struct u32_size_pair_option scope =
            snapshot_snapshot_title_scope(self, entry->value.first.node, title_visit_has_root, &visits);
        if (!scope.some)
            continue;
        struct title_visit *visit = title_visit_map_get(visits, scope.value.first);
        if (visit)
            title_choice_consider(&visit->choice, entry->value.first.node, scope.value.second);
    }
    EACH (entry, visits) {
        emit(emit_context, entry->value.visit,
             title_choice_resolve(&entry->value.choice, self, order, order_context));
    }
}
#endif
