// engine/core-engine/src/origin_hooks.rs
#include "core-engine.h"
#include "development-state.h"
#include "development-table.h"
#include "development-scene.h"
#include "publisher.h"

#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
static struct f64_x6_option core_engine_core_engine_scroll_metrics(struct state_session *session,
                                                                   struct slot_id id, struct f64_x2 travel,
                                                                   struct f32_x4 insets);
#endif
static bool core_engine_core_engine_scrolls_across(const struct computed_style *style,
                                                   const struct scroll_port *port);

// origin_hooks.rs:13-17
// The `lang` of an element, or of the nearest element around it that has one.
struct slice_option origin_hooks_lang(const struct reader_projection *reader, struct slot_id element) {
    struct slot_id id = element;
    for (;;) {
        struct text_node_option node = reader_projection_get(reader, id);
        if (!node.some)
            return (struct slice_option){};
        struct slice_option lang = carried_owned_text(&node.value.properties, GENERATED_PROP_ID_LANG);
        if (lang.some)
            return lang;
        if (!node.value.layout.some || !node.value.layout.value.parent.some)
            return (struct slice_option){};
        id = node.value.layout.value.parent.value;
    }
}

// origin_hooks.rs:64-66
bool core_engine_core_engine_is_open(struct core_engine_core_engine *self) {
    return self->session.some;
}

// origin_hooks.rs:74-76
const struct plan *core_engine_core_engine_plan(struct core_engine_core_engine *self) {
    return self->plan;
}

// origin_hooks.rs:84-86
double core_engine_core_engine_now_ms(struct core_engine_core_engine *self) {
    return self->session.some ? state_session_now(&self->session.value) : 0.;
}

#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
// origin_hooks.rs:118-121
void core_engine_core_engine_read_ranges(struct core_engine_core_engine *self,
                                         struct f64_x4_option (*reader)(void *context, struct u32_x2,
                                                                        struct u32_x2),
                                         void *context) {
    if (!self->view.measured)
        self->view.measured = NEW(struct state_measured);
    self->view.measured->ranges = reader;
    self->view.measured->ranges_context = context;
    publication_state_forget_frames(&self->view);
}
#endif

// origin_hooks.rs:124-128
void core_engine_core_engine_sync_geometry_frames(struct core_engine_core_engine *self) {
    if (self->session.some)
        core_engine_core_engine_refresh_frames(&self->session.value, &self->view, &self->inspect);
}

struct refresh_frames_context {
    struct state_session *session;
    struct publication_state *view;
    struct layout_reads reads;
    const struct reader_projection *reader;
    struct geometry_geometry *geometry;
};

// The closure of `tables.action_frames`: the node's place and what the open actions read of it.
static struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option refresh_node(
    void *context, const struct scene_node *node) {
    struct refresh_frames_context *c = context;
    struct slot_id_option slot = reader_projection_resolve(c->reader, node->node);
    if (!slot.some)
        return (struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option){};
    struct text_node_option row = reader_projection_get(c->reader, slot.value);
    if (!row.some)
        return (struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option){};
    struct slice_option name = {};
    struct core_fault fault = {};
    if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_ID, &name, &fault))
        name = (struct slice_option){};
    if (name.some && c->reads.langs)
        PUSH(&c->geometry->langs,
             ((struct slice_slice_option_pair){name.value, origin_hooks_lang(c->reader, row.value.id)}));
    struct f64_x2 travel = {};
    if (node->flags & SCROLLS)
        travel = core_engine_core_engine_travel(c->session, &c->view->numbers, row.value.id);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    if (name.some && c->reads.scrollers) {
        // A later element with the same id replaces an earlier one, as in `frames`.
        slice_f64_x6_map_remove(&c->geometry->scrollers, name.value, nullptr);
        struct state_measured *measured = c->view->measured;
        struct u32_f32_x4_pair *insets = nullptr;
        if (measured)
            insets = slot_id_u32_f32_x4_pair_map_get(measured->insets, row.value.id);
        struct f32_x4 edges = {};
        if (insets && insets->first == node->generation)
            edges = insets->second;
        struct f64_x6_option numbers =
            core_engine_core_engine_scroll_metrics(c->session, row.value.id, travel, edges);
        if (numbers.some)
            slice_f64_x6_map_put(&c->geometry->scrollers, name.value, numbers.value);
    }
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    if (name.some && node->kind == SCENE_KIND_FIELD)
        slice_u32_x2_map_put(&c->geometry->fields, name.value,
                             (struct u32_x2){{node->node, node->generation}});
#endif
    struct slot_id_option parent =
        row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    return (struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option){
        true, {row.value.id, parent, name, travel}};
}

// origin_hooks.rs:130-199
void core_engine_core_engine_refresh_frames(struct state_session *session, struct publication_state *view,
                                            [[maybe_unused]] const struct inspection_state *_inspect) {
    uint64_t epoch = core_session_scene_base(state_session_core(session)).head;
    struct layout_reads reads = state_session_layout_reads(session);
    if (!reads.any)
        return;
    // A hostless session can run actions without ever taking a revision.
#if EXACT_ENGINE_DEVELOPMENT
    struct scene_tables walked = {};
#endif
    const struct scene_tables *tables = nullptr;
    if (view->last.some) {
        if (view->frame_epoch.some && view->frame_epoch.value == epoch)
            return;
        tables = &view->last.value.tables;
    }
#if EXACT_ENGINE_DEVELOPMENT
    else if (_inspect->dev) {
        struct slice walk_error = {};
        if (!dev_walked(session, view, _inspect->dev, &walked, &walk_error))
            return;
        tables = &walked;
    }
#endif
    if (!tables)
        return;
    struct reader_projection reader = state_session_reader(session);
    struct geometry_geometry geometry = {};
    struct refresh_frames_context context = {session, view, reads, &reader, &geometry};
    struct slice_f64_x4_map_slice_f64_x4_map_pair frames =
        scene_tables_action_frames(tables, refresh_node, &context);
    geometry.frames = frames.first;
    geometry.transformed = frames.second;
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    geometry.ranges = view->measured ? view->measured->ranges : nullptr;
    geometry.ranges_context = view->measured ? view->measured->ranges_context : nullptr;
#endif
    state_session_set_action_geometry(session, geometry);
    view->frame_epoch = view->last.some ? (struct u64_option){true, epoch} : (struct u64_option){};
}

#if !EXACT_ANDROID && !EXACT_IOS
// origin_hooks.rs:215-235
// The place of a pointer in the padding box of an element.
struct release_travel {
    struct publication_state *view;
    struct state_session *session;
    const struct reader_projection *reader;
};

static struct f64_x2 release_travel_offset(void *context, uint32_t port) {
    struct release_travel *c = context;
    struct slot_id_option slot = node_numbers_resolve(&c->view->numbers, c->reader, port);
    if (!slot.some)
        return (struct f64_x2){};
    return core_engine_core_engine_travel(c->session, &c->view->numbers, slot.value);
}

// origin_hooks.rs:202-211
struct plan_value core_engine_core_engine_mouse_record(struct publication_state *view,
                                                       struct state_session *session, uint32_t node,
                                                       struct mouse_release release) {
    double x = release.client.at[0], y = release.client.at[1];
    struct f64_x2 offset = core_engine_core_engine_release_offset(view, session, node, release);
    return actions_mouse_record(release.modifiers, x, y, release.detail, offset);
}

struct f64_x2 core_engine_core_engine_release_offset(struct publication_state *view,
                                                     struct state_session *session, uint32_t node,
                                                     struct mouse_release release) {
#if EXACT_NATIVE
    const struct snapshot_snapshot *scene = producer_snapshot(&view->scene);
#else
    const struct snapshot_snapshot *scene = publisher_snapshot(&view->scene);
#endif
    if (release.border.some) {
        struct f64_x2 edge = snapshot_snapshot_padding_edge(scene, node);
        return (struct f64_x2){{(double)release.border.value.at[0] - edge.at[0],
                                (double)release.border.value.at[1] - edge.at[1]}};
    }
    struct reader_projection reader = state_session_reader(session);
    struct release_travel context = {view, session, &reader};
    struct f64_x2 client = {{release.client.at[0], release.client.at[1]}};
    struct f64_x2_option offset =
        snapshot_snapshot_press_offset(scene, node, client, release_travel_offset, &context);
    return offset.some ? offset.value : (struct f64_x2){};
}
#endif

#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
// origin_hooks.rs:241-293
// The answer of `scrollMetrics`, in the order of its record. A browser counts the content and the
// part of the box that shows it, so the edges under a bar of the host count as neither, and a
// scroller that reads from the right counts below zero.
static struct f64_x6_option core_engine_core_engine_scroll_metrics(struct state_session *session,
                                                                   struct slot_id id, struct f64_x2 travel,
                                                                   struct f32_x4 insets) {
    const uint16_t HIDDEN = 1;
    const struct core_session *core = state_session_core(session);
    const struct computed_style *style = core_session_computed_style(core, id);
    if (!style)
        return (struct f64_x6_option){};
    struct f64_f64_pair_option window = state_session_observed_window_position(session, id);
    if (!core_session_is_scroller(core, id) && style->overflow.at[0] != HIDDEN
        && style->overflow.at[1] != HIDDEN)
        return (struct f64_x6_option){};
    struct scroll_port_option port_option = core_session_scroll_port(core, id);
    if (!port_option.some)
        return (struct f64_x6_option){};
    struct scroll_port port = port_option.value;
    double top = insets.at[0], right = insets.at[1], bottom = insets.at[2], left = insets.at[3];
    struct f64_x2 covered = {{left + right, top + bottom}};
    struct f64_x2 size = {{port.width, port.height}};
    struct f64_x2 maximum = {{port.horizontal_maximum, window.some ? window.value.second : port.maximum}};
    struct f64_x2 offset = travel;
    // Such a scroller starts at its right end, and a browser counts down from there.
    bool leftward = core_session_is_scroller(core, id) && computed_style_scrolls_left(style)
                    && core_engine_core_engine_scrolls_across(style, &port);
    if (leftward)
        offset.at[0] = port.horizontal_maximum - offset.at[0];
    struct f64_x2 content = {}, client = {};
    for (int axis = 0; axis < 2; axis++) {
        client.at[axis] = fmax(size.at[axis] - covered.at[axis], 0.);
        if (maximum.at[axis] > 0. || covered.at[axis] == 0.) {
            content.at[axis] = size.at[axis] + maximum.at[axis];
        } else {
            struct f64_option rows = state_session_window_extent(session, id);
            if (axis == 1 && rows.some) {
                content.at[axis] = rows.value;
            } else {
                double padding = port.padding.at[axis == 0 ? 1 : 2];
                content.at[axis] =
                    core_engine_core_engine_children_end(session, id, &port, axis == 0) + padding;
            }
        }
        content.at[axis] = fmax(content.at[axis], client.at[axis]);
        double end = content.at[axis] - client.at[axis];
        // A device stops at a whole pixel, just before or after a fractional end.
        if (offset.at[axis] > 0. && offset.at[axis] > end - 1.)
            offset.at[axis] = end;
    }
    if (leftward && offset.at[0] != 0.)
        offset.at[0] = -offset.at[0];
    struct f64_x6 result = {
        {offset.at[0], offset.at[1], content.at[0], content.at[1], client.at[0], client.at[1]}};
    return (struct f64_x6_option){true, result};
}
#endif

// origin_hooks.rs:296-304
// Content that overflows on one side only cannot move along the other.
static bool core_engine_core_engine_scrolls_across(const struct computed_style *style,
                                                   const struct scroll_port *port) {
    bool across = port->horizontal_maximum > 0.;
    bool down = port->maximum > 0.;
    if (across != down)
        return across;
    return computed_style_horizontal_scroll(style);
}

// origin_hooks.rs:307-328
struct f64_x2 core_engine_core_engine_travel(struct state_session *session,
                                             const struct node_numbers *numbers, struct slot_id id) {
    struct f64_f64_pair_option window = state_session_observed_window_position(session, id);
    if (window.some)
        return (struct f64_x2){{0., window.value.first}};
    double offset = node_numbers_scroll_offset(numbers, id);
    const struct core_session *core = state_session_core(session);
    const struct computed_style *style = core_session_computed_style(core, id);
    struct scroll_port_option port = core_session_scroll_port(core, id);
    if (!style || !port.some)
        return (struct f64_x2){{0., offset}};
    if (!core_engine_core_engine_scrolls_across(style, &port.value))
        return (struct f64_x2){{0., offset}};
    if (computed_style_horizontal_scroll(style) && computed_style_scrolls_left(style)) {
        // The children lie to the right of the left edge that a host scrolls from.
        return (struct f64_x2){{port.value.horizontal_maximum - offset, 0.}};
    }
    return (struct f64_x2){{offset, 0.}};
}

// origin_hooks.rs:367-369
// Read a root slot's committed value by its declared Contract name.
const struct plan_value *core_engine_core_engine_slot_by_name(struct core_engine_core_engine *self,
                                                              struct slice name) {
    if (!self->session.some)
        return nullptr;
    return state_session_slot_by_name(&self->session.value, name);
}

// origin_hooks.rs:372-374
// Read a root derive's committed value by its declared Contract name.
const struct plan_value *core_engine_core_engine_derive_by_name(struct core_engine_core_engine *self,
                                                                struct slice name) {
    if (!self->session.some)
        return nullptr;
    return state_session_derive_by_name(&self->session.value, name);
}

// origin_hooks.rs:377-379
// Read a scalar resource's settled value by its declared Contract name.
const struct plan_value *core_engine_core_engine_resource_by_name(struct core_engine_core_engine *self,
                                                                  struct slice name) {
    if (!self->session.some)
        return nullptr;
    return state_session_resource_by_name(&self->session.value, name);
}

// origin_hooks.rs:382-385
// Whether the resource `name` shows an answer for its present arguments.
bool core_engine_core_engine_resource_is_current(struct core_engine_core_engine *self, struct slice name) {
    struct bool_bool_bool_plan_value_slice_option_tuple_option shown = {};
    if (self->session.some)
        shown = state_session_resource_snapshot(&self->session.value, name);
    return shown.some && shown.value.third;
}

// origin_hooks.rs:573-584
struct slot_id_list core_engine_core_engine_mounted_slots(struct core_engine_core_engine *self,
                                                          const struct reader_projection *reader) {
    struct slot_id_list stack = {};
    for (uint32_t i = self->view.sites.roots.count; i-- > 0;)
        PUSH(&stack, self->view.sites.roots.at[i]);
    struct slot_id_list slots = {};
    for (;;) {
        struct slot_id *top = POP(&stack);
        if (!top)
            break;
        PUSH(&slots, *top);
        struct child_order children = reader_projection_child_order(reader, *top);
        for (uint32_t i = child_order_len(&children); i-- > 0;) {
            struct slot_id_option child = child_order_get(&children, i);
            if (child.some)
                PUSH(&stack, child.value);
        }
    }
    return slots;
}

// origin_hooks.rs:691-698
// Install the delivered plan's development site table; release products omit this call.
bool core_engine_core_engine_development_sites(struct core_engine_core_engine *self, struct u8_list bytes,
                                               struct slice *error) {
    struct u8_list encoded = plan_encode(self->plan);
    struct development_sites table = {};
    if (!development_sites_read(bytes, encoded, &table, error))
        return false;
    self->inspect.sites = (struct development_sites_option){true, table};
#if EXACT_ENGINE_DEVELOPMENT
    struct locations *locations = NEW(struct locations);
    TRY(dev_read_table(bytes, encoded, &locations->table, error));
    self->inspect.dev = BOX(dev_state_new(locations, dev_current_viewport(self)));
#endif
    return true;
}

struct test_identifier_context {
    const struct reader_projection *reader;
    void (*f)(void *context, uint32_t, uint32_t, struct slice);
    void *context;
};

static void test_identifier_visit(void *context, struct slot_id id, struct slice name) {
    struct test_identifier_context *c = context;
    struct u32_option number = reader_projection_number(c->reader, id);
    if (number.some)
        c->f(c->context, id.slot, number.value, name);
}

// origin_hooks.rs:702-719
// Visit each live node's `(slot, host_id, test_id)` when the session or epoch moved past
// `since`, returning the new `(session_id, epoch)`.
struct u64_u64_pair_option core_engine_core_engine_test_identifiers(
    struct core_engine_core_engine *self, struct u64_u64_pair_option since,
    void (*f)(void *context, uint32_t, uint32_t, struct slice), void *context) {
    if (!self->session.some)
        return (struct u64_u64_pair_option){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
#if EXACT_NATIVE
    struct u64_u64_pair state = {producer_session(&self->view.scene), reader_projection_epoch(&reader)};
#else
    struct u64_u64_pair state = {publisher_session(&self->view.scene), reader_projection_epoch(&reader)};
#endif
    if (since.some && since.value.first == state.first && since.value.second == state.second)
        return (struct u64_u64_pair_option){};
    struct test_identifier_context visit = {&reader, f, context};
    state_session_for_each_test_identifier(session, test_identifier_visit, &visit);
    return (struct u64_u64_pair_option){true, state};
}

// origin_hooks.rs:728-731
// The instant of a published `time` node, in Unix milliseconds, and its format.
struct f64_slice_pair_option core_engine_core_engine_live_time(struct core_engine_core_engine *self,
                                                               uint32_t node) {
    struct slot_id_option slot = node_numbers_id(&self->view.numbers, node);
    if (!slot.some || !self->session.some)
        return (struct f64_slice_pair_option){};
    return state_session_live_time(&self->session.value, slot.value);
}
