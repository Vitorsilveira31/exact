// engine/core-engine/src/covered.rs
#include "core-engine.h"
#include "publisher.h"

#if !EXACT_CORE_PRODUCT
static bool core_engine_core_engine_owns_input(struct core_engine_core_engine *self,
                                               const struct text_node *row);
#endif
static bool core_engine_core_engine_published_covers(struct core_engine_core_engine *self, struct slot_id id,
                                                     uint32_t node, bool authored);

// covered.rs:27-29
uint64_t covered_number(struct slot_id id) {
    return (((uint64_t)id.generation) << 32) | id.slot;
}

// covered.rs:43-48
void covered_covered_clear(struct covered_covered *self) {
    self->held = (struct u64_list){};
    self->preserved = (struct u64_bool_pair_option){};
#if EXACT_NATIVE
    self->input = (struct u64_producer_box_pair_option){};
#endif
}

// covered.rs:51-61
void covered_covered_forget(struct covered_covered *self) {
    // Nothing is kept by either: the Rust only keeps the buffer of `held`, which is memory alone.
    covered_covered_clear(self);
}

// covered.rs:63-72
void covered_covered_hold(struct covered_covered *self, struct u64_list moved, struct slot_id_set nodes) {
    struct u64_list held = TAKE(&self->held);
    held.count = 0;
    PUSH(&held, (uint64_t)moved.count);
    EXTEND(&held, moved);
    uint32_t start = held.count;
    EACH (id, nodes)
        PUSH(&held, covered_number(*id));
    struct u64_list tail = SUBLIST(held, start, held.count);
    SORT(&tail, u64_order);
    self->held = held;
}

// covered.rs:75-83
// What `read` finds in the covered nodes held under `moved`, or nothing.
struct bool_option covered_covered_read(struct covered_covered *self, struct u64_list moved,
                                        bool (*read)(void *context, struct u64_list), void *context) {
    struct u64_list held = TAKE(&self->held);
    struct bool_option found = {};
    if (held.count) {
        uint64_t width = held.at[0];
        struct u64_list rest = SUBLIST(held, 1, held.count);
        struct u64_list change = SUBLIST(rest, 0, width);
        struct u64_list nodes = SUBLIST(rest, width, rest.count);
        if (u64_list_equal(change, moved))
            found = (struct bool_option){true, read(context, nodes)};
    }
    self->held = held;
    return found;
}

// Whether a covered entry holds a scroller, given its slot and its host node.
// covered.rs:90-106
bool core_engine_core_engine_covers(struct core_engine_core_engine *self, struct slot_id id, uint32_t node) {
    return core_engine_core_engine_judged(self, id, node);
}

static bool pending_preserves_visit(void *context, struct pending_item item) {
    return pending_input_preserves(context, item);
}

// Whether the pending core delta since the published scene leaves every
// input-eligibility and coverage fact of the published snapshot intact.
// covered.rs:110-147
bool core_engine_core_engine_pending_preserves_published_input(struct core_engine_core_engine *self,
                                                               struct state_session *session, uint64_t head) {
    struct publication_state *view = &self->view;
    if (host_publication_routed(&view->status) || host_publication_recovering(&view->status))
        return false;
    if (view->covered.preserved.some && view->covered.preserved.value.first == head)
        return view->covered.preserved.value.second;
    if (!view->last.some)
        return false;
    const struct helpers_projection *last = &view->last.value;
#if EXACT_NATIVE
    if (view->sites.navigation && !last->nav.some)
        return false;
#endif
    struct core_plan_paint_reader core = state_session_style_reader(session);
    struct pending_input guard = {
        .view = view,
        .core = &core,
        .last = last,
#if EXACT_NATIVE
        .scene = producer_snapshot(&view->scene),
#else
        .scene = publisher_snapshot(&view->scene),
#endif
    };
    struct bool_option visited =
        core_session_visit_pending(core_plan_paint_reader_deref(&core), pending_preserves_visit, &guard);
    bool preserved = visited.some && visited.value;
    view->covered.preserved = (struct u64_bool_pair_option){true, {head, preserved}};
    return preserved;
}

#if EXACT_NATIVE
static void count_pending_projected(void *context, struct table_counters *counts) {
    counts->pending_projected += ((const struct scene_tables *)context)->items.count;
}

// The snapshot that scroll and target checks read: the live one when the session's base is current,
// else a projection of the pending delta, kept for the head it was made at. Null when none can be made.
// Scroll and target checks share one projection per reader epoch and router state.
// covered.rs:151-189
static const struct snapshot_snapshot *core_engine_core_engine_input_scene(
    struct core_engine_core_engine *self) {
    struct publication_state *view = &self->view;
    if (!self->session.some)
        return nullptr;
    struct state_session *session = &self->session.value;
    struct scene_base base = core_session_scene_base(state_session_core(session));
    if (!host_publication_routed(&view->status) && !host_publication_recovering(&view->status)
        && view->last.some
        && (base.head == (base.frozen.some ? base.frozen.value : base.acknowledged)
            || core_engine_core_engine_pending_preserves_published_input(self, session, base.head)))
        return producer_snapshot(&view->scene);
    struct u64_producer_box_pair_option cached = TAKE(&view->covered.input);
    if (cached.some && cached.value.first == base.head && view->last.some) {
        view->covered.input = cached;
        return producer_snapshot(cached.value.second);
    }
    struct core_plan_paint_reader core = state_session_style_reader(session);
    struct slice error = {};
    struct helpers_projection_node_numbers_pair projected = {};
    if (!publication_state_project(view, &core, &projected, &error))
        return nullptr;
    struct scene_tables tables = projected.first.tables;
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(&core)),
                                count_pending_projected, &tables);
    struct producer made = {};
    if (!producer_new(view->scene.session, view->generation, &made, &error))
        return nullptr;
    struct producer *scene = BOX(made);
    struct scene_revision_option revision = {};
    if (!producer_walk_projection(scene, nullptr, tables, &revision, &error))
        return nullptr;
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    producer_inherit_modal_panels(scene, producer_snapshot(&view->scene));
#endif
    view->covered.input = (struct u64_producer_box_pair_option){true, {base.head, scene}};
    return producer_snapshot(scene);
}

// covered.rs:151-189
struct bool_option core_engine_core_engine_with_input_scene_bool(
    struct core_engine_core_engine *self, bool (*read)(void *context, const struct snapshot_snapshot *),
    void *context) {
    const struct snapshot_snapshot *scene = core_engine_core_engine_input_scene(self);
    if (!scene)
        return (struct bool_option){};
    return (struct bool_option){true, read(context, scene)};
}

// covered.rs:151-189
struct slot_id_option_option core_engine_core_engine_with_input_scene_slot_id_option(
    struct core_engine_core_engine *self,
    struct slot_id_option (*read)(void *context, const struct snapshot_snapshot *), void *context) {
    const struct snapshot_snapshot *scene = core_engine_core_engine_input_scene(self);
    if (!scene)
        return (struct slot_id_option_option){};
    return (struct slot_id_option_option){true, read(context, scene)};
}

// covered.rs:151-189
struct u32_u32_pair_u32_u32_pair_pair_option_option
core_engine_core_engine_with_input_scene_u32_u32_pair_u32_u32_pair_pair_option(
    struct core_engine_core_engine *self,
    struct u32_u32_pair_u32_u32_pair_pair_option (*read)(void *context, const struct snapshot_snapshot *),
    void *context) {
    const struct snapshot_snapshot *scene = core_engine_core_engine_input_scene(self);
    if (!scene)
        return (struct u32_u32_pair_u32_u32_pair_pair_option_option){};
    return (struct u32_u32_pair_u32_u32_pair_pair_option_option){true, read(context, scene)};
}
#endif

// covered.rs:191-228
bool core_engine_core_engine_slot_inert(struct core_engine_core_engine *self,
                                        const struct reader_projection *reader, struct slot_id slot) {
    // SELECT has every bit set, so the carried-links test of the Rust never returns early.
    struct publication_state *view = &self->view;
    uint16_t inert = GENERATED_PROP_ID_INERT;
    struct slot_id_option cur = {true, slot};
    while (cur.some) {
        struct text_node_option row = reader_projection_get(reader, cur.value);
        if (!row.some)
            break;
        struct bool_option flag = properties_properties_flag(&row.value.properties, inert);
        if (flag.some && flag.value)
            return true;
#if EXACT_NATIVE
        if (view->sites.dialogs) {
            struct u32_option node = node_numbers_held(&view->numbers, cur.value);
            if (node.some && snapshot_snapshot_modal_dialog(producer_snapshot(&view->scene), node.value))
                return false;
        }
#endif
        if (publication_state_is_active_modal_slot(view, reader, cur.value))
            return false;
#if !EXACT_CORE_PRODUCT
        if (core_engine_core_engine_owns_input(self, &row.value))
            return false;
#endif
        cur = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    }
    return false;
}

#if !EXACT_CORE_PRODUCT
// Whether this row is the open dialog that owns input.
// covered.rs:232-235
static bool core_engine_core_engine_owns_input(struct core_engine_core_engine *self,
                                               const struct text_node *row) {
    struct slice_option top = {};
    if (self->session.some) {
        struct slice_list_option modals = state_session_open_modals(&self->session.value);
        if (modals.some && modals.value.count)
            top = (struct slice_option){true, modals.value.at[modals.value.count - 1]};
    }
    if (!top.some)
        return false;
    struct slot_id_bool_pair_option dialog = screen_dialog(row, top);
    return dialog.some && dialog.value.second;
}

struct scene_inert_reader {
    struct core_engine_core_engine *self;
    bool has_reader;
    struct reader_projection reader;
};

static bool scene_inert_owns_input(void *context, uint32_t at) {
    struct scene_inert_reader *r = context;
    if (!r->has_reader)
        return false;
    struct slot_id_option id = reader_projection_resolve(&r->reader, at);
    if (!id.some)
        return false;
    struct text_node_option row = reader_projection_get(&r->reader, id.value);
    return row.some && core_engine_core_engine_owns_input(r->self, &row.value);
}
#endif

// Whether a cover or authored inertness keeps `node` from input. A scene without native
// dialogs does not say which one is open, so the session does. Linux and Windows present
// dialogs themselves, so theirs is such a scene even in a build with native views.
// covered.rs:240-254
bool core_engine_core_engine_scene_inert(struct core_engine_core_engine *self,
                                         const struct snapshot_snapshot *scene, uint32_t node) {
#if EXACT_CORE_PRODUCT
    (void)self;
#endif
#if EXACT_NATIVE && !EXACT_CORE_PRODUCT
    if (self->view.sites.dialogs)
        return snapshot_snapshot_inert(scene, node);
#endif
#if !EXACT_CORE_PRODUCT
    if (snapshot_snapshot_inert(scene, node) && !snapshot_snapshot_navigation_covered(scene, node)) {
        struct scene_inert_reader reader = {.self = self, .has_reader = self->session.some};
        if (reader.has_reader)
            reader.reader = state_session_reader(&self->session.value);
        return snapshot_snapshot_authored_inert_with(scene, node, scene_inert_owns_input, &reader);
    }
#endif
    return snapshot_snapshot_inert(scene, node);
}

#if EXACT_NATIVE
struct judged_at {
    struct core_engine_core_engine *self;
    struct slot_id id;
    uint32_t node;
};

static bool judged_scene_inert(void *context, const struct snapshot_snapshot *scene) {
    struct judged_at *at = context;
    return core_engine_core_engine_scene_inert(
        at->self, scene, core_engine_core_engine_published_node(at->self, scene, at->id, at->node));
}
#endif

struct covers_context {
    struct state_session *session;
    struct slot_id id;
};

static bool covers_listed_node(void *context, struct slot_id at) {
    const struct u64_list *nodes = context;
    uint64_t n = covered_number(at);
    return sorted_find(nodes->at, nodes->count, sizeof *nodes->at, &n, u64_order) != NONE;
}

static bool covers_in_nodes(void *context, struct u64_list nodes) {
    struct covers_context *c = context;
    struct reader_projection reader = state_session_reader(c->session);
    return reader_projection_ancestor(&reader, c->id, covers_listed_node, &nodes).some;
}

static bool covers_in_set(void *context, struct slot_id at) {
    return slot_id_set_has(*(const struct slot_id_set *)context, at);
}

// covered.rs:256-316
bool core_engine_core_engine_judged(struct core_engine_core_engine *self, struct slot_id id, uint32_t node) {
    struct publication_state *view = &self->view;
    if (!core_engine_core_engine_navigates(self))
#if EXACT_NATIVE
        return core_engine_core_engine_scene_inert(self, producer_snapshot(&view->scene), node);
#else
        return core_engine_core_engine_scene_inert(self, publisher_snapshot(&view->scene), node);
#endif
    if (view->last.some && self->session.some
        && host_publication_offset_only(&view->status, state_session_core(&self->session.value)))
        return core_engine_core_engine_published_covers(self, id, node, true);
#if EXACT_NATIVE
    if (host_publication_dirty(&view->status) && (view->sites.dialogs || view->sites.navigation)) {
        struct judged_at at = {self, id, node};
        struct bool_option scene =
            core_engine_core_engine_with_input_scene_bool(self, judged_scene_inert, &at);
        return scene.some ? scene.value : true;
    }
#endif
    // Authored inertness follows the live state. A clean scene already has it.
    if (!self->session.some)
        UNREACHABLE("a mounted scroller");
    struct state_session *session = &self->session.value;
    bool dirty = host_publication_dirty(&view->status);
    if (dirty) {
        struct reader_projection reader = state_session_reader(session);
        if (core_engine_core_engine_slot_inert(self, &reader, id))
            return true;
    }
    struct u64_list moved = dirty ? core_engine_core_engine_moved(self) : (struct u64_list){};
    if (!host_publication_routed(&view->status) && moved.count == 0)
        return core_engine_core_engine_published_covers(self, id, node, !dirty);
    struct covers_context covers = {session, id};
    struct bool_option covered = covered_covered_read(&view->covered, moved, covers_in_nodes, &covers);
    if (covered.some)
        return covered.value;
    // No live scene can be made, so none takes the scroll.
    struct slot_id_set_option nodes = core_engine_core_engine_live_coverage(self);
    if (!nodes.some)
        return true;
    covered_covered_hold(&view->covered, moved, nodes.value);
    struct reader_projection reader = state_session_reader(session);
    return reader_projection_ancestor(&reader, id, covers_in_set, &nodes.value).some;
}

// Whether a change may cover an entry or uncover it: the plan has a router, or in a
// native catalogue a bar. A product whose links select neither holds none of what
// answers.
// covered.rs:321-327
bool core_engine_core_engine_navigates(struct core_engine_core_engine *self) {
    // SELECT has every bit set, so a native bar counts whenever navigation is on.
#if EXACT_NATIVE
    if (self->view.sites.navigation)
        return true;
#endif
    return self->plan->router.some;
}

// What the published scene covers, with its authored inertness if `authored`.
// covered.rs:330-348
static bool core_engine_core_engine_published_covers(struct core_engine_core_engine *self, struct slot_id id,
                                                     uint32_t node, bool authored) {
#if EXACT_NATIVE
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
    uint32_t target = core_engine_core_engine_published_node(self, scene, id, node);
    if (authored)
        return core_engine_core_engine_scene_inert(self, scene, target);
    return snapshot_snapshot_navigation_covered(scene, target);
}
