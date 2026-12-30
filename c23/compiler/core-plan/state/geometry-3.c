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

// One changed reader of a turn: its position, the index of its resource, and the answer to write.
struct geometry_update {
    size_t pos;
    size_t index;
    struct slot_id_option target;
    struct geometry_reading reading;
    struct plan_value answer;
};
LIST(geometry_update_list, struct geometry_update);

static struct geometry_reading_option state_session_read_box(struct state_session *self, struct slot_id slot,
                                                             struct owner_block_option document);

// geometry.rs:839-854
struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option state_session_next_scroll_target(
    struct state_session *self, size_t *cursor) {
    const struct geometry_samples *samples = state_session_geometry_samples(self);
    if (!samples)
        return (struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option){};
    while (*cursor < samples->scrolls.count) {
        const struct geometry_request_slot_id_u32_f32_x4_x3_triple *request = &samples->scrolls.at[*cursor];
        *cursor += 1;
        const struct geometry_entry *entry = geometry_samples_entry(samples, request->first);
        if (!entry)
            return (struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option){};
        if (entry->target.some) {
            struct u32_f32_x4_x3_pair_option prior = {};
            if (request->measured.some && slot_id_equal(request->measured.value.first, entry->target.value))
                prior = (struct u32_f32_x4_x3_pair_option){
                    true, {request->measured.value.second, request->measured.value.third}};
            return (struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option){
                true, {entry->target.value, request->fields, prior}};
        }
    }
    return (struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option){};
}

// geometry.rs:857-865
struct u8_u32_f32_x4_x3_pair_option_pair_option state_session_scroll_request(struct state_session *self,
                                                                             struct slot_id slot) {
    const struct geometry_samples *samples = state_session_geometry_samples(self);
    if (!samples)
        return (struct u8_u32_f32_x4_x3_pair_option_pair_option){};
    size_t *index = slot_id_size_map_get(samples->scroll_targets, slot);
    if (!index)
        return (struct u8_u32_f32_x4_x3_pair_option_pair_option){};
    const struct geometry_request_slot_id_u32_f32_x4_x3_triple *request = &samples->scrolls.at[*index];
    struct u32_f32_x4_x3_pair_option measured = {};
    if (request->measured.some && slot_id_equal(request->measured.value.first, slot))
        measured = (struct u32_f32_x4_x3_pair_option){
            true, {request->measured.value.second, request->measured.value.third}};
    return (struct u8_u32_f32_x4_x3_pair_option_pair_option){true, {request->fields, measured}};
}

// geometry.rs:867-898
bool state_session_set_scroll_geometry(struct state_session *self, struct slot_id slot, uint32_t generation,
                                       struct f32_x4_x3_option values) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    struct geometry_samples *samples = state ? state->geometry : nullptr;
    if (!samples)
        return false;
    size_t *index = slot_id_size_map_get(samples->scroll_targets, slot);
    if (!index)
        return false;
    struct geometry_request_slot_id_u32_f32_x4_x3_triple *req = &samples->scrolls.at[*index];
    struct slot_id_u32_f32_x4_x3_triple_option next = {};
    if (values.some) {
        struct f32_x4_x3 rows = values.value;
        for (int i = 0; i < 3; i++)
            if (!(req->fields & (1 << i)))
                rows.at[i] = (struct f32_x4){};
        for (int i = 0; i < 2; i++) {
            uint8_t shift = i == 0 ? 3 : 5;
            struct f32_x4 *row = &rows.at[i + 1];
            uint8_t axes = req->fields >> shift;
            if (!(axes & 1))
                row->at[0] = 0.f;
            if (!(axes & 2))
                row->at[1] = 0.f;
        }
        next = (struct slot_id_u32_f32_x4_x3_triple_option){true, {slot, generation, rows}};
    }
    struct slot_id_u32_f32_x4_x3_triple_option old = REPLACE(&req->measured, next);
    return !slot_id_u32_f32_x4_x3_triple_option_equal(old, next);
}

// The clip of one band to the frame of a block; nothing is visible once the frame is consumed.
static struct i32_x4 geometry_clip(const struct owner_frame *frame, const struct owner_block *owner,
                                   struct i32_x4 band) {
    if (frame->consumed)
        return (struct i32_x4){};
    return owner_block_overlap_with(owner, band, frame->rect.at[0], frame->rect.at[1], frame->rect.at[2],
                                    frame->rect.at[3]);
}

// geometry.rs:900-933
static struct geometry_reading_option state_session_read_box(struct state_session *self, struct slot_id slot,
                                                             struct owner_block_option document) {
    struct owner_frame_option found = state_session_owner_frame(self, slot, document);
    if (!found.some)
        return (struct geometry_reading_option){};
    const struct owner_frame *frame = &found.value;
    struct f64_x4 rect = {};
    for (int i = 0; i < 4; i++)
        rect.at[i] = (double)frame->rect.at[i] / 64.;
    struct i32_x4_x5_option layout = {};
    if (frame->owner.some && frame->owner.value.regions.some) {
        layout.some = true;
        for (int i = 0; i < 5; i++)
            layout.value.at[i] =
                geometry_clip(frame, &frame->owner.value, frame->owner.value.regions.value.at[i]);
    }
    struct geometry_reading reading = {};
    reading.frame = (struct f64_x4_option){true, rect};
    if (frame->owner.some) {
        const struct owner_block *owner = &frame->owner.value;
        reading.owner_size = (struct i32_x2_option){true, {.at = {owner->size.width, owner->size.height}}};
    }
    reading.safe = frame->safe;
    if (frame->owner.some && frame->owner.value.minimum_margins.some) {
        const struct owner_block *owner = &frame->owner.value;
        int32_t left = owner->minimum_margins.value.at[0];
        int32_t right = owner->minimum_margins.value.at[1];
        reading.minimum = (struct i32_x4_option){
            true, geometry_clip(frame, owner, (struct i32_x4){.at = {0, right, 0, left}})};
    }
    if (frame->owner.some && frame->owner.value.keyboard.some) {
        const struct owner_block *owner = &frame->owner.value;
        int32_t depth = owner->keyboard.value;
        struct keyboard keys = {
            .docked = depth > 0,
            .occupancy = {.at = {0, owner->size.height - depth, owner->size.width, depth}},
            .bottom = geometry_clip(frame, owner, (struct i32_x4){.at = {0, 0, depth, 0}}).at[2],
        };
        reading.keyboard = (struct keyboard_option){true, keys};
    }
    if (layout.some) {
        reading.safe_corners = (struct i32_x4_option){true, layout.value.at[0]};
        reading.regions = (struct i32_x4_x4_option){
            true, {.at = {layout.value.at[1], layout.value.at[2], layout.value.at[3], layout.value.at[4]}}};
    }
    return (struct geometry_reading_option){true, reading};
}

// The native chain of a target, read beside the document of its block.
static const struct native_snapshot *geometry_native_chain(struct state_session *self,
                                                           struct slot_id_option target,
                                                           const struct native_snapshot *document) {
    if (!target.some)
        return nullptr;
    return state_session_native_chain(self, target.value, document);
}

// The samples of a session; the state and its geometry are present while geometry is read.
static struct geometry_samples *geometry_samples_mut(struct state_session *self) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    if (!state->geometry)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return state->geometry;
}

// Whether a measurement of the target still answers for the mounted slot and generation.
static bool geometry_current(struct state_session *self, const struct reader_projection *reader,
                             struct slot_id_option target, const struct geometry_entry *entry,
                             const struct geometry_reading *reading, uint32_t generation) {
    if (!target.some || !slot_id_option_equal(entry->target, target) || !reading->frame.some)
        return false;
    struct u32_option stamp = state_session_mount_stamp(self, reader, target.value);
    return stamp.some && stamp.value == generation;
}

// The projection of an admitted row; the plan admits every row that is read here.
static struct plan_value geometry_project_admitted(const struct geometry_samples *samples,
                                                   const struct plan *plan, const struct resources_row *row,
                                                   const struct geometry_reading *reading) {
    struct plan_value_option value = samples->project(plan, row, reading);
    if (!value.some)
        UNREACHABLE("admitted geometry");
    return value.value;
}

// Saturating `as i32` of a double: NaN is 0.
static int32_t geometry_saturating_i32(double n) {
    if (n != n)
        return 0;
    if (n >= 2147483647.0)
        return INT32_MAX;
    if (n <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)n;
}

// The docked keyboard height of the document, in layout units, within the block's height.
static int32_t geometry_keyboard_units(float height, float gap, int32_t limit) {
    int32_t units = geometry_saturating_i32((double)(height - gap) * 64. + 0.5);
    return units < 0 ? 0 : units > limit ? limit : units;
}

// Exchanges the entries with the updates of a turn; after it, the updates hold the answers replaced.
static void geometry_swap_updates(struct state_session *self, struct geometry_update_list *updates) {
    struct geometry_samples *samples = geometry_samples_mut(self);
    EACH (update, *updates) {
        struct geometry_entry *entry = &samples->entries.at[update->pos].second;
        SWAP(&entry->target, &update->target);
        SWAP(&entry->reading, &update->reading);
        SWAP(&entry->answer, &update->answer);
    }
}

static bool geometry_settle_writes(void *context, const struct plan *plan, struct state_state *state,
                                   struct action_intents *out,
                                   struct action_fault_u32_event_error_trap *error) {
    (void)plan;
    (void)state;
    (void)error;
    *out = (struct action_intents){.demands = *(const struct size_demand_map *)context};
    return true;
}

static bool geometry_settle_nothing(void *context, struct core_turn *turn, struct state_state *state,
                                    struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

// The text of a refused commit: `format!("geometry commit refused: {error:?}")`.
static struct slice geometry_commit_refused(struct action_fault_u32_event_error_trap fault) {
    struct builder b = {};
    put(&b, TEXT("geometry commit refused: "));
    action_fault_u32_event_error_trap_debug(&b, &fault);
    return built(&b);
}

// Moves a target of a reader's rebinding: the old slot is released if it still names this reader, and the new
// slot names it.
static void geometry_rebind(struct slot_id_size_map *targets, struct slot_id_option prior,
                            struct slot_id_option target, size_t id) {
    if (prior.some) {
        size_t *owner = slot_id_size_map_get(*targets, prior.value);
        if (owner && *owner == id)
            slot_id_size_map_remove(targets, prior.value, nullptr);
    }
    if (target.some)
        slot_id_size_map_put(targets, target.value, id);
}

// geometry.rs:938-1137
bool state_session_prepare_geometry(
    struct state_session *self, struct host_publication *host,
    struct env_layout_env_native_snapshot_option_bool_triple (*environment)(void *context),
    void *environment_context, struct f64_x2 (*travel)(void *context, struct state_session *, struct slot_id),
    void *travel_context, struct slice *error) {
    if (!host_publication_dirty(host) || host_publication_in_flight(host))
        return true;
    // A single native layout can report several views. Commit them together
    // before projecting geometry, even for a plan without data resources.
    if (!state_session_commit_view_regions(self, error))
        return false;
    if (!state_session_reads_geometry(self))
        return true;
    struct env_layout_env_native_snapshot_option_bool_triple read = environment(environment_context);
    struct env_layout_env env = read.first;
    struct native_snapshot_option bands = read.second;
    bool measured_keyboard = read.third;
    struct owner_block_option document =
        owner_block_from_points(env.viewport.at[0], env.viewport.at[1], env.safe_area, true);
    if (document.some) {
        struct owner_block *owner = &document.value;
        owner->regions = layout_regions_units(&env.regions);
        owner->keyboard =
            measured_keyboard
                ? (struct i32_option){true, geometry_keyboard_units(env.keyboard_height, env.keyboard_gap,
                                                                    owner->size.height)}
                : (struct i32_option){};
    }
    const struct native_snapshot *snapshot = bands.some ? &bands.value : nullptr;
    for (int turn = 0; turn <= 8; turn++) {
        struct geometry_samples *samples = geometry_samples_mut(self);
        struct reader_projection reader = state_session_reader(self);
        struct slice_slot_id_option_map_option ids = geometry_targets(self->plan, &reader, samples);
        uint64_t epoch = reader_projection_epoch(&reader);
        uint64_t floor = samples->generation + 1;
        uint64_t generation = epoch > floor ? epoch : floor;
        struct geometry_update_list updates = {};
        for (size_t pos = 0; pos < samples->entries.count; pos++) {
            size_t index = samples->entries.at[pos].first;
            struct geometry_entry *entry = &samples->entries.at[pos].second;
            const struct resources_row *row = &self->plan->resources.at[index];
            struct slot_id_option target = entry->target;
            if (ids.some) {
                struct slot_id_option *named =
                    slice_slot_id_option_map_get(ids.value, geometry_target_name(self->plan, index));
                if (!named)
                    UNREACHABLE("no entry found for key");
                target = *named;
            }
            struct geometry_reading reading = {};
            if (slice_is(plan_str(self->plan, row->source), "exactNativeChain")) {
                const struct native_snapshot *chain = geometry_native_chain(self, target, snapshot);
                if (chain)
                    reading.chain =
                        (struct native_band_list_option){true, native_band_list_clone(chain->bands)};
            } else {
                struct geometry_reading_option box = {};
                if (target.some)
                    box = state_session_read_box(self, target.value, document);
                if (box.some)
                    reading = box.value;
            }
            if (reading.frame.some && (entry->flags & WANTS_CHAIN_FIELDS) != 0) {
                struct f64_x4 frame = reading.frame.value;
                const struct native_snapshot *sample = geometry_native_chain(self, target, snapshot);
                if ((entry->flags & WANTS_AUXILIARY) != 0)
                    reading.auxiliary = sample && sample->auxiliary ? SHARE(sample->auxiliary) : nullptr;
                if ((entry->flags & WANTS_REGIONS) != 0)
                    reading.reserved = sample ? reserved_region_list_option_clone(sample->reserved)
                                              : (struct reserved_region_list_option){};
                if (sample && sample->bands.count) {
                    const struct native_band *owner = &sample->bands.at[0];
                    if ((entry->flags & WANTS_GUIDE) != 0 && reading.keyboard.some)
                        keyboard_follow(&reading.keyboard.value, owner, frame);
                    if ((entry->flags & WANTS_BAR) != 0) {
                        struct i32_x2_option widths = native_band_bar_widths(owner);
                        reading.bar = widths.some ? (struct i32_x4_option){true,
                                                                           {.at = {0, widths.value.at[1], 0,
                                                                                   widths.value.at[0]}}}
                                                  : (struct i32_x4_option){};
                    }
                    if ((entry->flags & WANTS_EDGE) != 0)
                        reading.vertical_bar_edge = owner->vertical_bar_edge;
                    if ((entry->flags & WANTS_SIDEBAR) != 0)
                        reading.sidebar_available = owner->sidebar_available;
                }
            }
            // A recycled row can retain its slot while changing mount generation.
            if (entry->view.some && samples->views.at[entry->view.value].measured.some) {
                struct view_measurement *v = &samples->views.at[entry->view.value].measured.value;
                if (target.some && slot_id_equal(target.value, v->slot)
                    && geometry_current(self, &reader, target, entry, &reading, v->generation)) {
                    reading.guide = v->guide;
                    if (v->regions.some)
                        reading.regions = v->regions;
                }
            }
            reading.scroll = (struct f32_x4_x3_option){};
            if (entry->scroll.some) {
                struct slot_id_u32_f32_x4_x3_triple_option measured =
                    samples->scrolls.at[entry->scroll.value].measured;
                if (measured.some && target.some && slot_id_equal(measured.value.first, target.value)
                    && geometry_current(self, &reader, target, entry, &reading, measured.value.second))
                    reading.scroll = (struct f32_x4_x3_option){true, measured.value.third};
            }
            if (entry->rows.some) {
                struct watch *watch = &entry->rows.value;
                struct plan_value_list_option visible = {};
                // Hold the last answer until the rows are measured.
                if (target.some && slot_id_option_equal(entry->target, target)
                    && state_session_rows_unsettled(self, target.value)) {
                    watch->quiet = (struct f64_f64_pair_option){};
                    visible = plan_value_list_option_clone(entry->reading.visible);
                } else if (target.some) {
                    struct visible_shown_option shown = state_session_shown_rows(
                        self, target.value, watch->threshold, document, travel, travel_context);
                    if (shown.some) {
                        watch->quiet = shown.value.quiet;
                        visible = (struct plan_value_list_option){true, shown.value.keys};
                    }
                }
                reading.visible = visible;
            }
            reading.generation = entry->reading.generation;
            struct plan_value_option reused = {};
            if (slot_id_option_equal(entry->target, target)) {
                if (geometry_reading_equal(&reading, &entry->reading))
                    continue;
                struct plan_value projected = geometry_project_admitted(samples, self->plan, row, &reading);
                if (plan_value_equal(&projected, &entry->answer))
                    continue;
                if ((entry->flags & WANTS_GEN) == 0)
                    reused = (struct plan_value_option){true, projected};
            }
            reading.generation = generation;
            struct plan_value answer =
                reused.some ? reused.value : geometry_project_admitted(samples, self->plan, row, &reading);
            struct geometry_update update = {
                .pos = pos, .index = index, .target = target, .reading = reading, .answer = answer};
            PUSH(&updates, update);
        }
        if (updates.count == 0)
            break;
        if (turn == 8)
            break;
        struct size_demand_map demands = {};
        EACH (update, updates)
            size_demand_map_put(&demands, update->index, DEMAND_REFRESH);
        geometry_swap_updates(self, &updates);
        struct u32_list out = {};
        struct action_fault_u32_event_error_trap fault = {};
        if (!state_session_settle(self, &(struct instances_context_plan_value){}, geometry_settle_writes,
                                  &demands, geometry_settle_nothing, nullptr, &out, &fault)) {
            geometry_swap_updates(self, &updates);
            *error = geometry_commit_refused(fault);
            return false;
        }
        samples = geometry_samples_mut(self);
        EACH (update, updates) {
            struct geometry_entry *entry = &samples->entries.at[update->pos].second;
            struct slot_id_option target = entry->target;
            struct size_option scroll = entry->scroll;
            struct size_option view = entry->view;
            if (slot_id_option_equal(update->target, target))
                continue;
            if (scroll.some && samples->scrolls.at[scroll.value].first == update->index) {
                samples->scrolls.at[scroll.value].measured = (struct slot_id_u32_f32_x4_x3_triple_option){};
                geometry_rebind(&samples->scroll_targets, update->target, target, scroll.value);
            }
            if (view.some && samples->views.at[view.value].first == update->index) {
                samples->views.at[view.value].measured = (struct view_measurement_option){};
                geometry_rebind(&samples->view_targets, update->target, target, view.value);
            }
        }
        samples->generation = generation;
    }
    return true;
}
