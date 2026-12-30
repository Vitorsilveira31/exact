// engine/core-engine/src/drawing.rs
#include "drawing-run.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "drawing.h"
#include "draw-resources.h"

struct capability_info drawing_info(const struct drawing_capability *cap) {
    if (cap->value.kind == DRAWING_DOOR_ORDINARY)
        return core_engine_core_engine_info(&cap->value.ordinary.first);
    const struct draw_identity *id = &cap->value.draw;
    return (struct capability_info){
        .ticket = UINT64_MAX - id->version,
        .session = id->session,
        .generation = id->generation,
        .owner = id->node,
        .kind = {.kind = PROTOCOL_KIND_ONE_SHOT},
    };
}

struct slice drawing_url(struct core_drawing *self) {
    return core_engine_core_engine_url(&self->core);
}

struct api_turn_list drawing_turns(struct core_drawing *self, uint64_t from) {
    return core_engine_core_engine_turns(&self->core, from);
}

uint64_t drawing_next_turn_index(struct core_drawing *self) {
    return core_engine_core_engine_next_turn_index(&self->core);
}

void drawing_forget_turns(struct core_drawing *self, uint64_t before) {
    core_engine_core_engine_forget_turns(&self->core, before);
}

enum verdict drawing_post(struct core_drawing *self, struct api_event event) {
    return core_engine_core_engine_post(&self->core, event);
}

// clock_arm.rs:246-253, 464-489. A late worker keeps its original time for ordering.
static double worker_floor(struct core_engine_core_engine *core) {
    double now = core->session.some ? state_session_now(&core->session.value) : 0.;
    EACH (item, core->queue) {
        if (item->arrival.some)
            now = fmax(now, arrival_ms(item->arrival.value));
    }
    if (core->timing.arm.last_arrival.some)
        now = fmax(now, core->timing.arm.last_arrival.value);
    return now;
}

bool drawing_post_worker(struct core_drawing *self, struct api_event event, struct arrival_option arrival,
                         enum verdict *out) {
    struct core_engine_core_engine *core = &self->core;
    core_engine_core_engine_sync_auth_fence(core);
    if (core->queue.count >= QUEUE_BOUND)
        return false;
    struct verdict_option refused = core_engine_core_engine_refuse_posted(core, &event);
    if (refused.some) {
        *out = refused.value;
        return true;
    }
    struct posted_order order = {.kind = arrival.some ? POSTED_ORDER_ARRIVAL : POSTED_ORDER_UNTIMED};
    if (arrival.some && arrival_ms(arrival.value) > MAX_CLOCK) {
        *out = VERDICT_APP_REFUSED;
        return true;
    }
    if (core->timing.clock) {
        double floor = worker_floor(core);
        if (!arrival.some || arrival_ms(arrival.value) < floor) {
            if (arrival.some)
                order = (struct posted_order){.kind = POSTED_ORDER_WORKER, .worker = arrival_ms(arrival.value)};
            struct slice error = {};
            arrival.some = arrival_try_from_f64(floor, &arrival.value, &error);
        }
    }
    *out = core_engine_core_engine_push_input(core, event, false, false, arrival, order);
    return true;
}

static struct u64_option translate(const struct core_drawing *self, uint64_t outer) {
    if (self->shown.some && self->shown.value.outer == outer)
        return (struct u64_option){true, self->shown.value.inner};
    if (self->flight.some && self->flight.value.stamp.outer == outer)
        return (struct u64_option){true, self->flight.value.stamp.inner};
    return (struct u64_option){};
}

static bool translate_front(struct core_drawing *self, struct api_event *event) {
    switch (event->kind) {
    case API_EVENT_SHOWN: {
        struct u64_option inner = translate(self, event->shown.revision);
#if EXACT_NATIVE
        struct api_event *input = event->shown.input;
        if (input->kind == API_EVENT_SUBMIT) {
            // A field can post text and Return against the same displayed revision.
            if (!inner.some && self->previous.some && self->previous.value.outer == event->shown.revision)
                inner = (struct u64_option){true, self->previous.value.inner};
            if (!inner.some || input->submit.target.revision != event->shown.revision)
                return false;
            input->submit.target.revision = inner.value;
        }
#endif
        if (inner.some) {
            event->shown.revision = inner.value;
#if EXACT_NATIVE
            if (input->kind == API_EVENT_NATIVE) {
                struct u64_option target = translate(self, input->native.target.revision);
                if (target.some && target.value == inner.value)
                    input->native.target.revision = inner.value;
            }
#endif
        }
        break;
    }
#if EXACT_NATIVE || EXACT_IOS
    case API_EVENT_TRAVERSE: {
        // An expired outer stamp can equal the core's current revision.
        struct u64_option inner = translate(self, event->traverse.shown.revision);
        if (!inner.some)
            return false;
        event->traverse.shown.revision = inner.value;
        break;
    }
#endif
    case API_EVENT_OBSERVED: {
        struct scene_observation *record = &event->observed.record;
        if (record->session == core_engine_core_engine_session_id(&self->core)
            && record->generation == drawing_scene_generation(self)) {
            struct u64_option inner = translate(self, record->revision);
            if (inner.some)
                record->revision = inner.value;
        }
        break;
    }
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        struct u64_option inner = translate(self, event->native.target.revision);
        if (inner.some)
            event->native.target.revision = inner.value;
        break;
    }
#endif
    default:
        break;
    }
    return true;
}

enum verdict drawing_run(struct core_drawing *self) {
    struct queued_input_list *queue = &self->core.queue;
    if (queue->count && !translate_front(self, &queue->at[0].event)) {
        (void)POP_FRONT(queue);
#if EXACT_BACK_FENCE_ACTIVE
        core_engine_core_engine_advance_back_fence_on_pop(&self->core);
#endif
        return VERDICT_DROPPED;
    }
    bool clean_before = false;
    if (self->observe.observed.some) {
        struct core_stamp_option before = drawing_current_stamp(self);
        clean_before = drawing_stamp_equal(&self->observe.observed, &before);
    }
    enum verdict verdict = core_engine_core_engine_run(&self->core);
    if (verdict == VERDICT_ACCEPTED) {
        if (clean_before && drawing_try_skip_observe_after_run(self)) {
            drawing_wake_ready(self);
            self->observe.observed = drawing_current_stamp(self);
            self->observe.laid_out = false;
        } else {
            drawing_committed_inputs(self);
        }
    }
    return verdict;
}

bool drawing_sync(struct core_drawing *self, struct api_question question, struct answered *out,
                  enum verdict *error) {
    enum verdict drained = drawing_drain_events(self);
    if (drained != VERDICT_ACCEPTED) {
        *error = drained;
        return false;
    }
    return core_engine_core_engine_sync(&self->core, question, out, error);
}

enum verdict drawing_record_external_delivery(struct core_drawing *self, uint64_t ticket, enum verdict verdict) {
    struct api_cause cause = {.kind = API_CAUSE_DELIVER, .deliver = ticket};
    core_engine_core_engine_record(&self->core, cause, verdict, (struct api_write_list){});
    return verdict;
}

enum verdict drawing_deliver(struct core_drawing *self, const struct drawing_capability *cap,
                             struct api_reply reply) {
    if (cap->value.kind == DRAWING_DOOR_DRAW)
        return drawing_draw_reply(self, &cap->value.draw, reply);
    const struct data_capability *ordinary = &cap->value.ordinary.first;
    if (data_capability_info(ordinary).session == core_engine_core_engine_session_id(&self->core)
        && !draw_stamp_equal(&cap->value.ordinary.second, &self->incarnation.stamp))
        return drawing_record_external_delivery(self, data_capability_ticket(ordinary), VERDICT_STALE_GENERATION);
    enum verdict verdict = core_engine_core_engine_deliver(&self->core, ordinary, reply);
#if EXACT_APP_CALLS
    draw_resources_settled(&self->resources, data_capability_ticket(ordinary));
#endif
    drawing_committed_inputs(self);
    return verdict;
}

struct api_work_drawing_capability_list drawing_take_work(struct core_drawing *self) {
    struct api_work_data_capability_list work = core_engine_core_engine_take_work(&self->core);
    struct api_work_drawing_capability_list wrapped = {};
    EACH (item, work) {
        PUSH(&wrapped, (struct api_work_drawing_capability){
            .capability = drawing_wrap_ordinary(self, item->capability, item->target),
            .target = item->target,
            .method = item->method,
            .url = item->url,
            .headers = item->headers,
            .body = item->body,
            .forced = item->forced,
            .cacheable = item->cacheable,
        });
    }
    return wrapped;
}

struct api_call_drawing_capability_list drawing_take_calls(struct core_drawing *self) {
    struct api_call_data_capability_list calls = core_engine_core_engine_take_calls(&self->core);
    struct api_call_drawing_capability_list wrapped = {};
    EACH (call, calls) {
        PUSH(&wrapped, (struct api_call_drawing_capability){
            .capability = drawing_wrap_ordinary(self, call->capability, call->target),
            .target = call->target,
            .source = call->source,
            .args = call->args,
        });
    }
    return wrapped;
}

struct u64_list drawing_take_cancelled(struct core_drawing *self) {
    struct u64_list cancelled = core_engine_core_engine_take_cancelled(&self->core);
#if EXACT_APP_CALLS
    if (cancelled.count) {
        EACH (ticket, cancelled)
            draw_resources_settled(&self->resources, *ticket);
        draw_records_wake(&self->draws, TAKE(&self->resources.ready));
    }
#endif
    return cancelled;
}

static enum verdict resize_plain(struct core_engine_core_engine *core, void *context) {
    return core_engine_core_engine_resize(core, *(const struct api_viewport *)context);
}

enum verdict drawing_resize(struct core_drawing *self, struct api_viewport viewport) {
    return drawing_update_viewport(self, resize_plain, &viewport);
}

#if EXACT_NATIVE
struct inset_resize {
    struct api_viewport viewport;
    struct safe_area_insets insets;
    const struct window_insets *window;
};

static enum verdict resize_insets(struct core_engine_core_engine *core, void *context) {
    const struct inset_resize *update = context;
    if (update->window)
        return core_engine_core_engine_resize_with_window_insets(core, update->viewport,
                                                                  update->insets, *update->window);
    return core_engine_core_engine_resize_with_insets(core, update->viewport, update->insets);
}

enum verdict drawing_resize_with_insets(struct core_drawing *self, struct api_viewport viewport,
                                        struct safe_area_insets insets) {
    struct inset_resize update = {viewport, insets, nullptr};
    return drawing_update_viewport(self, resize_insets, &update);
}

enum verdict drawing_resize_with_window_insets(struct core_drawing *self, struct api_viewport viewport,
                                               struct safe_area_insets insets, struct window_insets window) {
    struct inset_resize update = {viewport, insets, &window};
    return drawing_update_viewport(self, resize_insets, &update);
}

enum verdict drawing_resize_with_sample(struct core_drawing *self, struct viewport_sample sample) {
    return drawing_resize_placed(self, sample, 0.f);
}
#endif

// Only the combined canvas acknowledgement can settle a published scene.
enum verdict drawing_acknowledge(struct core_drawing *, struct acknowledgement) {
    return VERDICT_STALE_GENERATION;
}

enum verdict drawing_refuse(struct core_drawing *, struct acknowledgement) {
    return VERDICT_STALE_GENERATION;
}

bool drawing_take_revision(struct core_drawing *, struct scene_revision_option *, struct slice *error) {
    *error = TEXT("take the Canvas 2D engine's scene and drawings together with take_canvas_revision");
    return false;
}

bool drawing_open(struct core_drawing *self, struct slice url, struct slice *out, struct model_refusal *error) {
    TRY(core_engine_core_engine_open(&self->core, url, out, error));
    drawing_committed_inputs(self);
    return true;
}

enum verdict drawing_live_clock(struct core_drawing *self, double (*clock)(void *), void *context) {
    return core_engine_core_engine_live_clock(&self->core, clock, context);
}

enum verdict drawing_present_frames(struct core_drawing *self, double interval_ms) {
    return core_engine_core_engine_present_frames(&self->core, interval_ms);
}

struct deadline_option drawing_deadline(struct core_drawing *self) {
    return core_engine_core_engine_deadline(&self->core);
}

struct armed_deadline_option drawing_armed_deadline(struct core_drawing *self) {
    return core_engine_core_engine_armed_deadline(&self->core);
}

enum verdict drawing_post_deadline(struct core_drawing *self, struct armed_deadline arm, double now_ms) {
    return core_engine_core_engine_post_deadline(&self->core, arm, now_ms);
}

struct shown_identity drawing_shown_identity(struct core_drawing *self) {
    return core_engine_core_engine_shown_identity(&self->core);
}

enum verdict drawing_post_shown(struct core_drawing *self, struct shown_identity identity, uint64_t revision,
                                uint32_t generation, struct shown_input input) {
    return core_engine_core_engine_post_shown(&self->core, identity, revision, generation, input);
}

uint64_t drawing_lifecycle_session(struct core_drawing *self) {
    return core_engine_core_engine_session_id(&self->core);
}

size_t drawing_lifecycle_posted_len(const struct core_drawing *self) {
    return self->core.queue.count;
}

bool drawing_lifecycle_clock_selected(const struct core_drawing *self) {
    return self->core.timing.arm.selected || self->core.timing.clock != nullptr;
}

struct u64_option drawing_lifecycle_queued_wake_owner(const struct core_drawing *self) {
    const struct queued_input_list *queue = &self->core.queue;
    if (queue->count && queue->at[0].wake.some)
        return (struct u64_option){true, queue->at[0].wake.value.first.owner};
    return (struct u64_option){};
}

struct api_turn_list drawing_lifecycle_turns_from_mut(struct core_drawing *self, uint64_t from) {
    struct turn_log *log = &self->core.log;
    uint64_t forgotten = turn_log_forgotten(log);
    uint64_t start = from > forgotten ? from - forgotten : 0;
    if (start >= log->turns.count)
        return (struct api_turn_list){};
    uint32_t count = log->turns.count - (uint32_t)start;
    return (struct api_turn_list){log->turns.at + start, count, count};
}

enum verdict drawing_apply_posted_viewport(struct core_drawing *self, struct api_viewport viewport) {
    enum verdict verdict = core_engine_core_engine_resize_viewport_posted(&self->core, viewport);
    return drawing_after_verdict(self, verdict);
}

bool drawing_lifecycle_take_draws(struct drawing_lifecycle *self, struct draw_request_list *out,
                                  struct slice *error) {
    if (self->suspended) {
        *out = (struct draw_request_list){};
        return true;
    }
    return drawing_take_draws(self->engine, out, error);
}

struct u64_list drawing_lifecycle_take_draw_retirements(struct drawing_lifecycle *self) {
    return drawing_take_draw_retirements(self->engine);
}

const struct draw_failure *drawing_lifecycle_draw_failure(const struct drawing_lifecycle *self, uint32_t node) {
    return drawing_draw_failure(self->engine, node);
}

bool drawing_lifecycle_take_canvas_revision(struct drawing_lifecycle *self,
                                            struct canvas_publication_option *out, struct slice *error) {
    return drawing_take_canvas_revision(self->engine, out, error);
}

enum verdict drawing_lifecycle_acknowledge_canvas(struct drawing_lifecycle *self,
                                                  const struct canvas_acknowledgement *shown) {
    enum verdict verdict = drawing_acknowledge_canvas(self->engine, shown);
    if (verdict == VERDICT_ACCEPTED)
        self->presented = true;
    return verdict;
}

enum verdict drawing_lifecycle_refuse_canvas(struct drawing_lifecycle *self,
                                             const struct canvas_acknowledgement *shown) {
    return drawing_refuse_canvas(self->engine, shown);
}

#if EXACT_NATIVE
bool drawing_lifecycle_acknowledge_canvas_dialogs(struct drawing_lifecycle *self,
                                                  const struct canvas_acknowledgement *shown,
                                                  struct dialog_command_list *out, enum verdict *error) {
    TRY(drawing_acknowledge_canvas_dialogs(self->engine, shown, out, error));
    self->presented = true;
    return true;
}
#endif
#endif
