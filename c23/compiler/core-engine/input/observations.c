// engine/core-engine/src/input/observations.rs
#include "../core-engine.h"

#if EXACT_GEOMETRY_OBSERVERS
static void observations_root_margin(const struct plan *plan, const struct nodes_row *node,
                                     struct scene_site *site);
static struct f32_f32_pair_option core_engine_core_engine_live_size(struct core_engine_core_engine *self,
                                                                    struct slot_id id);

static struct plan_value observations_number(double n) {
    return (struct plan_value){PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value observations_bool(bool b) {
    return (struct plan_value){PLAN_VALUE_BOOL, .bool_ = b};
}

// The side table of the sites: one `scene_site` row per node.
static const struct side *observations_site_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_SITE)
            return side;
    }
    UNREACHABLE("scene table without a side");
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// observations.rs:9-28
void observations_measure(const struct core_session *core, const struct text_node *row,
                          struct scene_site *site) {
    struct f32_x4 frame = core_session_host_frame(core, row);
    float width = frame.at[2], height = frame.at[3];
    struct f32_x4 padding = {};
    struct layout_driver *layout = core_session_layout_driver(core);
    if (layout) {
        struct i32_x4_i32_option_x4_pair scroll = layout->scroll_padding(layout->self, row->id);
        for (uint32_t i = 0; i < 4; i++)
            padding.at[i] = (float)scroll.first.at[i] / 64.f;
    }
    struct f32_x4 border = {};
    const struct computed_style *style = core_session_computed_style(core, row->id);
    if (style)
        border = computed_style_layout_border(style);
    float top = padding.at[0], right = padding.at[1], bottom = padding.at[2], left = padding.at[3];
    float bt = border.at[0], br = border.at[1], bb = border.at[2], bl = border.at[3];
    site->content_x = left;
    site->content_y = top;
    site->content_width = fmaxf(width - left - right - bl - br, 0.f);
    site->content_height = fmaxf(height - top - bottom - bt - bb, 0.f);
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// observations.rs:30-56
static void observations_root_margin(const struct plan *plan, const struct nodes_row *node,
                                     struct scene_site *site) {
    EACH (id, bindings_range_iter(node->bindings)) {
        struct bindings_row binding = plan_binding(plan, *id);
        if (binding.kind != BINDING_KIND_PROP || binding.id != GENERATED_PROP_ID_INTERSECT_MARGIN)
            continue;
        struct plan_value_option literal = computed_literal_value(plan, binding);
        if (!literal.some)
            return;
        struct slice_option text = plan_value_as_str(&literal.value);
        if (!text.some)
            return;
        struct slice_list parts = slice_split_ascii_whitespace(text.value);
        if (parts.count == 0)
            return;
        struct slice top = parts.at[0];
        struct slice right = parts.count > 1 ? parts.at[1] : top;
        struct slice bottom = parts.count > 2 ? parts.at[2] : top;
        struct slice left = parts.count > 3 ? parts.at[3] : right;
        struct slice edges[4] = {top, right, bottom, left};
        for (uint32_t i = 0; i < 4; i++) {
            struct slice number = edges[i];
            struct slice percent;
            if (slice_strip_suffix(edges[i], TEXT("%"), &percent)) {
                site->margin_percent |= 1u << i;
                number = percent;
            } else {
                struct slice rest;
                while (slice_strip_suffix(number, TEXT("px"), &rest))
                    number = rest;
            }
            double value = 0.;
            if (!slice_f64(number, &value))
                value = 0.;
            value = value < -1e30 ? -1e30 : value > 1e30 ? 1e30 : value;
            site->margin.at[i] = (float)value;
        }
    }
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// observations.rs:58-93
void observations_project(const struct plan *plan, uint32_t declaration, const struct core_session *core,
                          const struct text_node *row, uint32_t node, struct scene_sides *sides) {
    if (declaration == VIEW)
        return;
    struct scene_site site = scene_site_new(node, declaration);
    struct nodes_row item = plan_node(plan, declaration);
    EACH (id, handlers_range_iter(item.handlers)) {
        switch (plan_handler(plan, *id)->event) {
        case EVENT_KIND_RESIZE:
            site.resize = 1;
            break;
        case EVENT_KIND_INTERSECT:
            site.intersect = 1;
            break;
        default:
            break;
        }
    }
    if (site.resize != 0)
        observations_measure(core, row, &site);
    if (site.intersect != 0)
        observations_root_margin(plan, &item, &site);
    bool scrolls = false;
    const struct computed_style *style = core_session_computed_style(core, row->id);
    if (style)
        for (uint32_t i = 0; i < 2 && !scrolls; i++)
            scrolls = style->overflow.at[i] >= 1 && style->overflow.at[i] <= 3;
    site.observer_root = scrolls;
    if ((site.resize | site.intersect | site.observer_root) != 0) {
        struct scene_site_slice_pair *entry =
            u64_scene_site_slice_pair_map_entry(&sides->sites, node, nullptr);
        site.grouped_edges = entry->first.grouped_edges;
        entry->first = site;
    }
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// observations.rs:95-125
struct plan_value_list_option observations_arguments(enum event_kind kind, struct scene_site site,
                                                     struct slice value) {
    switch (kind) {
    case EVENT_KIND_RESIZE:
        if (site.resize != 0 && value.length == 0) {
            double x = site.content_x, y = site.content_y, w = site.content_width, h = site.content_height;
            struct plan_value rect = plan_value_record(
                LIST_OF(struct plan_value_list, observations_number(x), observations_number(y),
                        observations_number(w), observations_number(h), observations_number(y),
                        observations_number(x + w), observations_number(y + h), observations_number(x)));
            return (struct plan_value_list_option){
                true, LIST_OF(struct plan_value_list, observations_number(w), observations_number(h), rect)};
        }
        break;
    case EVENT_KIND_INTERSECT:
        if (site.intersect != 0 && value.length <= 32) {
            struct slice inside_text, number_text;
            if (!slice_split_once(value, TEXT(","), &inside_text, &number_text))
                return (struct plan_value_list_option){};
            double ratio = 0.;
            if (!slice_f64(number_text, &ratio))
                return (struct plan_value_list_option){};
            bool inside = false;
            if (slice_is(inside_text, "1"))
                inside = true;
            else if (slice_is(inside_text, "0") && ratio == 0.)
                inside = false;
            else
                return (struct plan_value_list_option){};
            if (!(ratio >= 0. && ratio <= 1.))
                return (struct plan_value_list_option){};
            return (struct plan_value_list_option){
                true, LIST_OF(struct plan_value_list,
                              plan_value_record(LIST_OF(struct plan_value_list, observations_bool(inside),
                                                        observations_number(ratio))))};
        }
        break;
    default:
        break;
    }
    return (struct plan_value_list_option){};
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// observations.rs:137-192
enum verdict core_engine_core_engine_observe(struct core_engine_core_engine *self, struct scene_target target,
                                             enum event_kind event, uint64_t request, struct slice value,
                                             struct api_write_list *writes) {
    if (!self->session.some)
        return VERDICT_ENDED;
    struct state_session *session = &self->session.value;
    struct slot_id_option shown =
        state_session_shown_target(session, &self->view.numbers, target.node, target.generation);
    if (!shown.some)
        return VERDICT_DROPPED;
    struct slot_id id = shown.value;
    struct scene_site site = {};
    {
        const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
        const struct scene_item *item = snapshot_snapshot_item(scene, target.node);
        if (host_publication_recovering(&self->view.status) || host_publication_in_flight(&self->view.status)
            || target.revision != scene->header.revision
            || !(item && item->node.generation == target.generation))
            return VERDICT_DROPPED;
        const struct scene_site *row = snapshot_snapshot_row(observations_site_side(), scene, target.node);
        if (!row)
            return VERDICT_DROPPED;
        site = *row;
    }
    struct plan_value_list_option args = observations_arguments(event, site, value);
    if (!args.some)
        return VERDICT_APP_REFUSED;
    if (request != 0 || !state_session_handler(session, id, event).some)
        return VERDICT_DROPPED;
    struct f32_f32_pair_option before = {};
    if (event == EVENT_KIND_RESIZE) {
        if (!readings_accept(&self->receiver.readings, target, site))
            return VERDICT_DROPPED;
        before = core_engine_core_engine_live_size(self, id);
    }
    enum verdict result = core_engine_core_engine_deliver_action_args(self, id, event, args.value, writes);
    if (before.some && result == VERDICT_ACCEPTED) {
        struct f32_f32_pair_option size = core_engine_core_engine_live_size(self, id);
        if (size.some && (size.value.first != before.value.first || size.value.second != before.value.second))
            u32_u64_u32_f32_f32_pair_triple_map_put(
                &self->receiver.readings.feedback, target.node,
                (struct u64_u32_f32_f32_pair_triple){target.revision + 1, target.generation, size.value});
    }
    return result;
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// A previous listener can already have changed this box since publication.
// observations.rs:195-201
static struct f32_f32_pair_option core_engine_core_engine_live_size(struct core_engine_core_engine *self,
                                                                    struct slot_id id) {
    if (!self->session.some)
        return (struct f32_f32_pair_option){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some)
        return (struct f32_f32_pair_option){};
    struct scene_site site = {};
    observations_measure(state_session_core(session), &row.value, &site);
    return (struct f32_f32_pair_option){true, {site.content_width, site.content_height}};
}
#endif

#if EXACT_GEOMETRY_OBSERVERS
// observations.rs:205-215
bool readings_accept(struct readings *self, struct scene_target target, struct scene_site site) {
    if (self->revision != target.revision) {
        self->resized.count = 0;
        RETAIN(entry, &self->feedback, entry->value.first == target.revision);
        self->revision = target.revision;
    }
    float width = site.content_width, height = site.content_height;
    if (!u32_set_add(&self->resized, target.node))
        return false;
    struct u64_u32_f32_f32_pair_triple removed = {};
    bool found = u32_u64_u32_f32_f32_pair_triple_map_remove(&self->feedback, target.node, &removed);
    bool same = found && removed.first == target.revision && removed.second == target.generation
                && removed.third.first == width && removed.third.second == height;
    return !same;
}
#endif
