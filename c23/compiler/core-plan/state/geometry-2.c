// engine/core-plan/src/state/geometry.rs
#include "../core-plan.h"

enum : uint8_t { WANTS_GEN = 1 };
enum : uint8_t { WANTS_GUIDE = 2 };
enum : uint8_t { WANTS_EDGE = 4 };
enum : uint8_t { WANTS_SIDEBAR = 8 };
enum : uint8_t { WANTS_BAR = 16 };
enum : uint8_t { WANTS_REGIONS = 32 };
enum : uint8_t { WANTS_AUXILIARY = 64 };
enum : uint8_t { WANTS_CHAIN_FIELDS = 126 };
static const struct slice AREAS_1[] = {TEXT("auxiliaryTopLeftArea"), TEXT("auxiliaryTopRightArea")};
static const struct slice_list AREAS = {(void *)AREAS_1, 2, 0};

static bool geometry_slot_matches(const struct reader_projection *reader, struct slot_id slot,
                                  struct slice name);

static bool geometry_text_is(void *context, struct slice value) {
    return slice_equal(value, *(const struct slice *)context);
}

static uint8_t geometry_requested_fields(uint8_t fields, uint16_t edges) {
    if (edges == 0)
        return fields;
    uint8_t mask = (uint8_t)(fields | 1);
    for (unsigned family = 0; family < 4; family++) {
        if (edges & (0xf << (family * 4)))
            mask |= (uint8_t)(4u << family);
    }
    return mask;
}

static uint8_t geometry_view_fields(uint8_t fields, const struct view_regions *view) {
    return geometry_requested_fields((uint8_t)(fields | (view->reads_guide ? 2 : 0)), view->edges);
}

static struct slot_id_view_regions_map_option geometry_view_regions(struct state_session *self) {
    struct layout_driver *driver = core_session_layout_driver(&self->core);
    if (!driver)
        return (struct slot_id_view_regions_map_option){};
    return driver->view_regions(driver->self);
}

// geometry.rs:436-446
struct plan_value_option geometry_checked(
    const struct plan *plan, const struct resources_row *row,
    struct plan_value_option (*project)(const struct plan *, const struct resources_row *,
                                        const struct geometry_reading *)) {
    if (!args_range_is_empty(row->each) || row->keep || row->initial.len != 0
        || row->placeholder_value.len != 0)
        return (struct plan_value_option){};
    struct slice_option target = geometry_target(plan, row);
    if (!target.some || target.value.length == 0)
        return (struct plan_value_option){};
    if (!project)
        return (struct plan_value_option){};
    return project(plan, row, nullptr);
}

// geometry.rs:463-465
struct slice geometry_target_name(const struct plan *plan, size_t index) {
    struct slice_option target = geometry_target(plan, &plan->resources.at[index]);
    if (!target.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return target.value;
}

// geometry.rs:467-490
bool geometry_request_slot_id_u32_f32_x4_x3_triple(
    const struct plan *plan, const struct resources_row *row, size_t index, struct slice family,
    struct slice_size_map *targets, struct geometry_request_slot_id_u32_f32_x4_x3_triple_list *requests,
    struct size_option *out, struct slice *error) {
    uint8_t fields = geometry_measurement_fields(plan, row, family);
    if (fields == 0) {
        *out = (struct size_option){};
        return true;
    }
    struct slice_option name = geometry_target(plan, row);
    if (!name.some) {
        *error = TEXT("missing geometry target");
        return false;
    }
    bool fresh = false;
    size_t *id = slice_size_map_entry(targets, name.value, &fresh);
    if (fresh) {
        struct geometry_request_slot_id_u32_f32_x4_x3_triple request = {.first = index};
        PUSH(requests, request);
        *id = requests->count - 1;
    }
    requests->at[*id].fields |= fields;
    *out = (struct size_option){true, *id};
    return true;
}

// geometry.rs:467-490
bool geometry_request_view_measurement(const struct plan *plan, const struct resources_row *row, size_t index,
                                       struct slice family, struct slice_size_map *targets,
                                       struct geometry_request_view_measurement_list *requests,
                                       struct size_option *out, struct slice *error) {
    uint8_t fields = geometry_measurement_fields(plan, row, family);
    if (fields == 0) {
        *out = (struct size_option){};
        return true;
    }
    struct slice_option name = geometry_target(plan, row);
    if (!name.some) {
        *error = TEXT("missing geometry target");
        return false;
    }
    bool fresh = false;
    size_t *id = slice_size_map_entry(targets, name.value, &fresh);
    if (fresh) {
        struct geometry_request_view_measurement request = {.first = index};
        PUSH(requests, request);
        *id = requests->count - 1;
    }
    requests->at[*id].fields |= fields;
    *out = (struct size_option){true, *id};
    return true;
}

// geometry.rs:530-582
bool geometry_samples_new(const struct plan *plan,
                          struct plan_value_option (*project)(const struct plan *,
                                                              const struct resources_row *,
                                                              const struct geometry_reading *),
                          struct geometry_samples **out, struct slice *error) {
    if (!project) {
        *out = nullptr;
        return true;
    }
    struct size_geometry_entry_pair_list entries = {};
    struct geometry_request_view_measurement_list views = {};
    struct geometry_request_slot_id_u32_f32_x4_x3_triple_list scrolls = {};
    struct slice_size_map requests = {};
    struct slice_size_map ports = {};
    bool safe = false, chain = false, hierarchy = false;
    for (size_t index = 0; index < plan->resources.count; index++) {
        const struct resources_row *row = &plan->resources.at[index];
        struct slice source = plan_str(plan, row->source);
        if (!slice_in(source, "exactGeometry", "exactNativeChain"))
            continue;
        bool area = false;
        EACH (name, AREAS) {
            if (geometry_wants(plan, row, TEXT("chrome"), *name)) {
                area = true;
                break;
            }
        }
        uint8_t flags =
            (uint8_t)((plan_field_index(plan, row->ty, TEXT("generation")).some ? WANTS_GEN : 0)
                      | (geometry_wants_guide(plan, row) ? WANTS_GUIDE : 0) | (area ? WANTS_AUXILIARY : 0)
                      | (geometry_wants(plan, row, TEXT("chrome"), TEXT("verticalBarEdge")) ? WANTS_EDGE : 0)
                      | (geometry_wants(plan, row, TEXT("chrome"), TEXT("sidebarAvailable")) ? WANTS_SIDEBAR
                                                                                             : 0)
                      | (geometry_wants(plan, row, TEXT("observations"), TEXT("bar")) ? WANTS_BAR : 0)
                      | (plan_field_index(plan, row->ty, TEXT("regions")).some ? WANTS_REGIONS : 0));
        hierarchy = hierarchy || slice_is(source, "exactNativeChain");
        chain = chain || (flags & WANTS_CHAIN_FIELDS) != 0;
        safe = safe || plan_field_index(plan, row->ty, TEXT("observations")).some;
        struct geometry_reading empty = {};
        struct plan_value_option answer = project(plan, row, &empty);
        if (!answer.some) {
            *error = TEXT("invalid geometry shape");
            return false;
        }
        struct size_option view_id = {};
        if (!geometry_request_view_measurement(plan, row, index, TEXT("observations"), &requests, &views,
                                               &view_id, error))
            return false;
        struct size_option scroll_id = {};
        if (!geometry_request_slot_id_u32_f32_x4_x3_triple(plan, row, index, TEXT("scroll"), &ports, &scrolls,
                                                           &scroll_id, error))
            return false;
        struct size_geometry_entry_pair pair = {.first = index};
        pair.second.view = view_id;
        pair.second.scroll = scroll_id;
        pair.second.rows = watch_new(plan, row);
        pair.second.flags = flags;
        pair.second.answer = answer.value;
        PUSH(&entries, pair);
    }
    if (entries.count == 0) {
        *out = nullptr;
        return true;
    }
    struct geometry_samples value = {
        .project = project,
        .safe = safe,
        .keyboard = state_geometry_geometry_keyboard(plan),
        .chain = hierarchy || chain,
        .hierarchy = hierarchy,
        .entries = entries,
        .views = views,
        .scrolls = scrolls,
    };
    *out = BOX(value);
    return true;
}

// geometry.rs:584-590
struct geometry_entry *geometry_samples_entry(const struct geometry_samples *self, size_t index) {
    size_t low = 0, high = self->entries.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        struct size_geometry_entry_pair *pair = &self->entries.at[mid];
        if (pair->first == index)
            return &pair->second;
        if (pair->first < index)
            low = mid + 1;
        else
            high = mid;
    }
    return nullptr;
}

// geometry.rs:592-594
struct plan_value_option geometry_samples_answer(const struct geometry_samples *self, size_t index) {
    struct geometry_entry *entry = geometry_samples_entry(self, index);
    if (!entry)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_clone(&entry->answer)};
}

// geometry.rs:597-602
static bool geometry_slot_matches(const struct reader_projection *reader, struct slot_id slot,
                                  struct slice name) {
    struct text_node_option node = reader_projection_get(reader, slot);
    if (!node.some)
        return false;
    struct scene_delta_text_option id =
        properties_properties_string(&node.value.properties, STRING_PROPERTY_ID);
    return id.some && scene_delta_text_with_str_bool(&id.value, geometry_text_is, &name);
}

struct geometry_claim_context {
    struct slice_slot_id_option_map *ids;
    size_t *missing;
    struct slot_id id;
};

static bool geometry_claim_name(void *context, struct slice name) {
    struct geometry_claim_context *claim = context;
    struct slot_id_option *slot = slice_slot_id_option_map_get(*claim->ids, name);
    if (slot && !slot->some) {
        *slot = (struct slot_id_option){true, claim->id};
        *claim->missing -= 1;
    }
    return true;
}

// geometry.rs:606-644
struct slice_slot_id_option_map_option geometry_targets(const struct plan *plan,
                                                        const struct reader_projection *reader,
                                                        const struct geometry_samples *samples) {
    bool all = true;
    EACH (pair, samples->entries) {
        if (!pair->second.target.some
            || !geometry_slot_matches(reader, pair->second.target.value,
                                      geometry_target_name(plan, pair->first))) {
            all = false;
            break;
        }
    }
    if (all)
        return (struct slice_slot_id_option_map_option){};
    struct slice_slot_id_option_map ids = {};
    size_t missing = 0;
    EACH (pair, samples->entries) {
        struct slice name = geometry_target_name(plan, pair->first);
        bool fresh = false;
        struct slot_id_option *slot = slice_slot_id_option_map_entry(&ids, name, &fresh);
        if (!fresh)
            continue;
        if (pair->second.target.some && geometry_slot_matches(reader, pair->second.target.value, name))
            *slot = pair->second.target;
        missing += slot->some ? 0 : 1;
    }
    uint32_t count = reader_projection_len(reader);
    for (uint32_t index = 0; index < count; index++) {
        if (missing == 0)
            break;
        struct text_node_option node = reader_projection_node_at(reader, index);
        if (!node.some)
            continue;
        struct scene_delta_text_option id =
            properties_properties_string(&node.value.properties, STRING_PROPERTY_ID);
        if (!id.some)
            continue;
        struct geometry_claim_context claim = {&ids, &missing, node.value.id};
        scene_delta_text_with_str_bool(&id.value, geometry_claim_name, &claim);
    }
    return (struct slice_slot_id_option_map_option){true, ids};
}

// geometry.rs:647-649
const struct geometry_samples *state_session_geometry_samples(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    return state ? state->geometry : nullptr;
}

// geometry.rs:651-653
bool state_session_reads_geometry(struct state_session *self) {
    return state_session_geometry_samples(self) != nullptr;
}

// geometry.rs:655-657
bool state_session_reads_native_chain(struct state_session *self) {
    const struct geometry_samples *geometry = state_session_geometry_samples(self);
    return geometry && geometry->chain;
}

// geometry.rs:659-661
bool state_session_reads_native_hierarchy(struct state_session *self) {
    const struct geometry_samples *geometry = state_session_geometry_samples(self);
    return geometry && geometry->hierarchy;
}

// geometry.rs:663-665
bool state_session_reads_keyboard_geometry(struct state_session *self) {
    const struct geometry_samples *geometry = state_session_geometry_samples(self);
    return geometry && geometry->keyboard;
}

// geometry.rs:667-669
bool state_session_reads_safe_geometry(struct state_session *self) {
    const struct geometry_samples *geometry = state_session_geometry_samples(self);
    return geometry && geometry->safe;
}

// geometry.rs:671-678
struct u32_option state_session_mount_stamp(struct state_session *self,
                                            const struct reader_projection *reader, struct slot_id slot) {
    struct core_plan_paint_reader style = state_session_style_reader(self);
    struct u32_option list = core_plan_paint_reader_list_generation(&style, slot);
    if (list.some)
        return list;
    struct text_node_option node = reader_projection_get(reader, slot);
    if (!node.some)
        return (struct u32_option){};
    return (struct u32_option){true, node.value.mount_generation};
}

// The turn that sets the report of each pending view.
static bool commit_view_regions_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    struct slot_id_view_report_map *reports = context;
    EACH (report, *reports)
        if (!core_turn_set_view_regions(turn, report->key, report->value, error))
            return false;
    return true;
}

// geometry.rs:680-719
bool state_session_commit_view_regions(struct state_session *self, struct slice *error) {
    struct slot_id_view_report_map *pending = TAKE(&self->pending_views);
    struct slot_id_view_regions_map_option views = geometry_view_regions(self);
    if (!views.some || views.value.count == 0 || (!pending && !state_session_window_reader(self).some))
        return true;
    struct reader_projection reader = state_session_reader(self);
    if (pending) {
        for (uint32_t i = pending->count; i-- > 0;) {
            struct slot_id slot = pending->at[i].key;
            bool keep = slot_id_view_regions_map_has(views.value, slot);
            if (keep) {
                struct u32_option stamp = state_session_mount_stamp(self, &reader, slot);
                keep = stamp.some && stamp.value == pending->at[i].value.generation;
            }
            if (!keep)
                slot_id_view_report_map_remove(pending, slot, nullptr);
        }
    }
    // A collection can reuse a slot for a different mounted view.
    if (state_session_window_reader(self).some) {
        EACH (entry, views.value) {
            const struct view_regions *view = &entry->value;
            if (!view->measured && !view->guide.some)
                continue;
            struct u32_option stamp = state_session_mount_stamp(self, &reader, entry->key);
            if (stamp.some && stamp.value == view->generation)
                continue;
            if (!pending)
                pending = NEW(struct slot_id_view_report_map);
            slot_id_view_report_map_entry(pending, entry->key, nullptr);
        }
    }
    if (!pending || pending->count == 0)
        return true;
    struct core_verdict verdict = {};
    if (!core_session_turn_unit(&self->core, commit_view_regions_turn, pending, &verdict)) {
        struct builder b = {};
        put(&b, TEXT("view region commit refused: "));
        core_verdict_debug(&b, verdict);
        *error = built(&b);
        return false;
    }
    return true;
}

// geometry.rs:722-760
struct slot_id_u8_pair_option state_session_next_view_target(struct state_session *self, size_t *cursor) {
    const struct geometry_samples *resources = state_session_geometry_samples(self);
    struct slot_id_view_regions_map_option views = geometry_view_regions(self);
    size_t count = resources ? resources->views.count : 0;
    if (resources) {
        while (*cursor < resources->views.count) {
            const struct geometry_request_view_measurement *req = &resources->views.at[*cursor];
            *cursor += 1;
            struct geometry_entry *entry = geometry_samples_entry(resources, req->first);
            if (!entry)
                return (struct slot_id_u8_pair_option){};
            if (entry->target.some) {
                struct view_regions *view =
                    views.some ? slot_id_view_regions_map_get(views.value, entry->target.value) : nullptr;
                uint8_t fields = view ? geometry_view_fields(req->fields, view) : req->fields;
                return (struct slot_id_u8_pair_option){true, {entry->target.value, fields}};
            }
        }
    }
    size_t offset = *cursor - count;
    if (offset > UINT32_MAX || !views.some)
        return (struct slot_id_u8_pair_option){};
    struct slot_id start = slot_id_initial((uint32_t)offset);
    EACH (entry, views.value) {
        if (slot_id_order(&entry->key, &start) < 0)
            continue;
        *cursor = count + entry->key.slot + 1;
        uint8_t fields = geometry_view_fields(0, &entry->value);
        if (fields != 0 && !(resources && slot_id_size_map_has(resources->view_targets, entry->key)))
            return (struct slot_id_u8_pair_option){true, {entry->key, fields}};
    }
    return (struct slot_id_u8_pair_option){};
}

// geometry.rs:762-836
bool state_session_set_view_geometry(struct state_session *self, struct slot_id slot, uint32_t generation,
                                     struct i32_x4_x5_option regions, struct i32_x4_option guide) {
    struct i32_x4_x4_option local = {};
    if (regions.some) {
        local.some = true;
        for (size_t band = 0; band < 4; band++)
            local.value.at[band] = regions.value.at[band + 1];
    }
    bool changed = false;
    struct slot_id_view_regions_map_option views = geometry_view_regions(self);
    const struct view_regions *reader =
        views.some ? slot_id_view_regions_map_get(views.value, slot) : nullptr;
    if (reader && (reader->edges != 0 || reader->reads_guide)) {
        struct i32_x4_x4_option kept_local = reader->edges != 0 ? local : (struct i32_x4_x4_option){};
        struct i32_x4_option kept_guide = reader->reads_guide ? guide : (struct i32_x4_option){};
        const struct view_report *pending =
            self->pending_views ? slot_id_view_report_map_get(*self->pending_views, slot) : nullptr;
        uint32_t stamp;
        uint16_t edges;
        const struct i32_x4_x4 *old;
        struct i32_x4_option old_guide;
        if (pending) {
            stamp = pending->generation;
            edges = pending->edges;
            old = pending->bands.some ? &pending->bands.value : nullptr;
            old_guide = pending->guide;
        } else {
            stamp = reader->generation;
            edges = reader->measured_edges;
            old = reader->measured;
            old_guide = reader->guide;
        }
        bool missing = (reader->edges & (uint16_t)~edges) != 0;
        if ((stamp != generation && (old || old_guide.some)) || !i32_x4_option_equal(old_guide, kept_guide)
            || (missing && kept_local.some)
            || view_regions_changed(reader, old, kept_local.some ? &kept_local.value : nullptr)) {
            struct view_report report = {
                .generation = generation,
                .edges = kept_local.some ? reader->edges : 0,
                .bands = kept_local,
                .guide = kept_guide,
            };
            if (!self->pending_views)
                self->pending_views = NEW(struct slot_id_view_report_map);
            slot_id_view_report_map_put(self->pending_views, slot, report);
            changed = true;
        }
    }
    struct state_state *state = mounted_state_as_mut(&self->state);
    struct geometry_samples *samples = state ? state->geometry : nullptr;
    if (!samples)
        return changed;
    size_t *found = slot_id_size_map_get(samples->view_targets, slot);
    if (!found)
        return changed;
    struct geometry_request_view_measurement *view = &samples->views.at[*found];
    struct i32_x4_x4_option bands = {};
    if (local.some && (view->fields & 1)) {
        bands = local;
        for (size_t band = 0; band < 4; band++) {
            if (!(view->fields & (4u << band)))
                bands.value.at[band] = (struct i32_x4){};
        }
    }
    struct i32_x4_option view_guide = (guide.some && (view->fields & 2)) ? guide : (struct i32_x4_option){};
    struct view_measurement_option next = {};
    if (bands.some || view_guide.some) {
        struct view_measurement measurement = {
            .slot = slot,
            .generation = generation,
            .regions = bands,
            .guide = view_guide,
        };
        next = (struct view_measurement_option){true, measurement};
    }
    struct view_measurement_option previous = REPLACE(&view->measured, next);
    return !view_measurement_option_equal(previous, next) || changed;
}
