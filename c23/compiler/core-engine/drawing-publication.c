// engine/core-engine/src/drawing.rs
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "drawing-publication.h"
#include "app-shared.h"
#include "drawing.h"
#include "publisher.h"
#include "delta.h"
#include "drawing-run.h"

enum verdict drawing_draw_reply(struct core_drawing *self, const struct draw_identity *identity,
                                struct api_reply reply) {
    struct u32_u32_pair key = {identity->node, identity->generation};
    enum verdict verdict;
    if (identity->session != app_window_session(&self->core))
        verdict = VERDICT_WRONG_SESSION;
    else if (!draw_stamp_equal(&identity->incarnation, &self->incarnation.stamp))
        verdict = VERDICT_STALE_GENERATION;
    else {
        verdict = drawing_check_draw_reply(self, key, identity->version);
        if (verdict == VERDICT_ACCEPTED)
            verdict = draw_records_deliver_checked(&self->draws, key, reply);
    }
    return drawing_record_external_delivery(self, UINT64_MAX - identity->version, verdict);
}

enum verdict drawing_check_draw_reply(struct core_drawing *self, struct u32_u32_pair key, uint64_t version) {
    enum verdict verdict = draw_records_check(&self->draws, key, version);
    if (verdict != VERDICT_ACCEPTED)
        return verdict;
    struct draw_layout layout;
    bool found = drawing_inputs_for(&self->core, key, self->platform_accent, &layout);
    verdict = draw_records_check_layout(&self->draws, key, found ? &layout : nullptr);
#if EXACT_APP_CALLS
    if (verdict == VERDICT_ACCEPTED)
        verdict = draw_records_check_resources(&self->draws, key, &self->resources);
#endif
    return verdict;
}

enum verdict drawing_drain_events(struct core_drawing *self) {
    for (;;) {
        enum verdict verdict = drawing_run(self);
        switch (verdict) {
        case VERDICT_IDLE:
            return VERDICT_ACCEPTED;
        case VERDICT_SUSPENDED:
        case VERDICT_QUEUE_FULL:
        case VERDICT_COMMIT_REFUSED:
            return verdict;
        default:
            break;
        }
    }
}

enum verdict drawing_update_viewport(struct core_drawing *self,
                                     enum verdict (*update)(struct core_engine_core_engine *, void *),
                                     void *context) {
    enum verdict verdict = drawing_drain_events(self);
    if (verdict != VERDICT_ACCEPTED)
        return verdict;
    return drawing_after_verdict(self, update(&self->core, context));
}

struct placement {
    struct viewport_sample sample;
    float gap;
    const struct native_report *bands;
};

static enum verdict resize_placement(struct core_engine_core_engine *core, void *context) {
    const struct placement *p = context;
    if (p->bands)
        return core_engine_core_engine_resize_native(core, p->sample, p->gap, *p->bands);
    return core_engine_core_engine_resize_placed(core, p->sample, p->gap);
}

enum verdict drawing_resize_placed(struct core_drawing *self, struct viewport_sample sample, float gap) {
    struct placement p = {sample, gap, nullptr};
    return drawing_update_viewport(self, resize_placement, &p);
}

enum verdict drawing_resize_placed_chain(struct core_drawing *self, struct viewport_sample sample, float gap,
                                         struct native_band_list bands) {
    return drawing_resize_native(self, sample, gap, native_report_chain(bands));
}

enum verdict drawing_resize_native(struct core_drawing *self, struct viewport_sample sample, float gap,
                                   struct native_report bands) {
    struct placement p = {sample, gap, &bands};
    return drawing_update_viewport(self, resize_placement, &p);
}

static enum verdict keyboard_settled(struct core_engine_core_engine *core, void *context) {
    return core_engine_core_engine_keyboard_settled(core, *(float *)context);
}

enum verdict drawing_keyboard_settled(struct core_drawing *self, float height) {
    return drawing_update_viewport(self, keyboard_settled, &height);
}

// publish.rs:123. Reset the producer's base to include native overlays in a whole revision.
static bool take_whole_revision(struct core_engine_core_engine *core, struct scene_revision_option *out,
                                struct slice *error) {
    if (!core->session.some || host_publication_in_flight(&core->view.status)) {
        *out = (struct scene_revision_option){};
        return true;
    }
#if EXACT_NATIVE
    producer_refused(&core->view.scene);
    return core_engine_core_engine_walk_native(core, false, out, error);
#else
    publisher_refused(&core->view.scene);
    TRY(core_engine_core_engine_delta(core, false, out, error));
    return core_engine_core_engine_freeze_revision(core, out->some ? &out->value : nullptr, error);
#endif
}

// A refused drawing-only frame can require a full replay without a new core receipt.
static bool republish_tables(struct core_engine_core_engine *core, struct scene_revision_option *out,
                             struct slice *error) {
    if (!core->session.some) {
        *error = TEXT("open the app before republishing");
        return false;
    }
    struct core_plan_paint_reader reader = state_session_style_reader(&core->session.value);
    struct helpers_projection_node_numbers_pair projected;
    TRY(publication_state_project(&core->view, &reader, &projected, error));
    struct producer producer;
    TRY(producer_new(app_window_session(core), 1, &producer, error));
    return producer_next(&producer, projected.first.tables, out, error);
}

static struct acknowledgement record_scene(struct core_drawing *self, const struct scene_revision *scene) {
    struct scene_header h = scene->header;
    if (h.roots > scene->children.count)
        panic(TEXT("scene has fewer children than roots"));
    self->scene.some = true;
    struct scene_head *head = &self->scene.value;
    head->header = h;
    head->roots.count = 0;
    struct u32_list roots = scene->children;
    roots.count = h.roots;
    EXTEND(&head->roots, roots);
    return acknowledgement_new(h.session, h.revision, h.generation);
}

static bool publish_canvas(struct core_drawing *self, struct terminal_companion *display,
                           bool bindings_changed, struct canvas_publication_option *out,
                           struct slice *error) {
    *out = (struct canvas_publication_option){};
    if (self->flight.some)
        return true;
    drawing_refresh(self);
    if (draw_records_waiting_for_scale(&self->draws))
        return true;
#if EXACT_CANVAS_IMAGES
    if (drawing_waiting_on_canvas_mount(self))
        return true;
#endif
    if (self->issued == UINT64_MAX) {
        *error = TEXT("canvas revisions exhausted; reopen the session");
        return false;
    }
    uint64_t revision = self->issued + 1;
    bool whole = self->whole;
    if (display && (!display->take_revision_with_display || !display->extract)) {
        *error = TEXT("a canvas display requires a terminal companion reader");
        return false;
    }
    struct scene_revision_option next = {};
    struct acknowledgement_option scene_ack = {};
    if (whole)
        TRY(take_whole_revision(&self->core, &next, error));
    else if (display)
        TRY(display->take_revision_with_display(&self->core, display, &next, error));
    else
        TRY(core_engine_core_engine_take_revision(&self->core, &next, error));

    struct scene_revision *scene = &next.value;
    if (next.some)
        scene_ack = (struct acknowledgement_option){true, record_scene(self, scene)};
    else if (whole) {
        TRY(republish_tables(&self->core, &next, error));
        if (!next.some)
            return true;
    } else if (bindings_changed || draw_records_ready(&self->draws)) {
        if (!self->scene.some) {
            *error = TEXT("publish the canvas nodes before their lists");
            return false;
        }
        const struct scene_head *last = &self->scene.value;
        *scene = (struct scene_revision){.header = last->header, .children = u32_list_clone(last->roots)};
        scene->header.whole = 0;
        scene->header.tables = 0;
    } else {
        return true;
    }

    // The host acknowledges the outer frame. Only a new core revision has an inner receipt.
    if (!self->scene.some)
        panic(TEXT("a canvas frame needs the published core scene"));
    self->whole = false;
    struct scene_header *h = &scene->header;
    h->revision = revision;
    h->generation = drawing_scene_generation(self);
    if (!h->whole)
        h->base = self->shown.some ? self->shown.value.outer : 0;
    struct canvas_drawing_list drawings = draw_records_publish(
        &self->draws, app_window_session(&self->core), &self->incarnation.stamp, self->scale, revision);
    self->issued = revision;
    self->flight = (struct flight_option){
        true, {.stamp = {revision, self->scene.value.header.revision}, .scene = scene_ack}};
    struct acknowledgement ack = acknowledgement_new(h->session, h->revision, h->generation);
    out->some = true;
    out->value = (struct canvas_publication){
        .scene = *scene, .drawings = drawings, .acknowledgement = {self->incarnation.stamp, ack}};
    if (display) {
        if (whole)
            display->extract(&self->core, display, revision);
        display->revision = revision;
    }
    return true;
}

bool drawing_take_canvas_revision(struct core_drawing *self, struct canvas_publication_option *out,
                                  struct slice *error) {
    return publish_canvas(self, nullptr, false, out, error);
}

bool drawing_take_canvas_with_display(struct core_drawing *self, struct terminal_companion *display,
                                      struct canvas_publication_option *out, struct slice *error) {
    return publish_canvas(self, display, false, out, error);
}

static bool bindings_equal(struct canvas_binding_list left, struct canvas_binding_list right) {
    if (left.count != right.count)
        return false;
    for (uint32_t i = 0; i < left.count; ++i)
        if (!canvas_binding_equal(&left.at[i], &right.at[i]))
            return false;
    return true;
}

bool drawing_take_canvas_with_bindings(struct core_drawing *self, struct terminal_companion *display,
                                       struct slice_set providers, struct canvas_binding_list *bindings,
                                       struct canvas_publication_option *out, struct slice *error) {
    if (self->flight.some) {
        *out = (struct canvas_publication_option){};
        return true;
    }
    if (!providers.count && !bindings->count)
        return drawing_take_canvas_with_display(self, display, out, error);
    EACH (name, providers) {
        if (slice_set_has(self->drawers, *name)) {
            *error = TEXT("a canvas surface cannot have both a drawer and a host provider");
            return false;
        }
    }
    struct canvas_binding_list next = drawing_evaluate_bindings(self, providers, nullptr, nullptr);
    TRY(publish_canvas(self, display, !bindings_equal(next, *bindings), out, error));
    if (out->some)
        *bindings = next;
    return true;
}

bool drawing_take_draws(struct core_drawing *self, struct draw_request_list *out, struct slice *error) {
    drawing_refresh(self);
    if (!self->core.session.some) {
        *out = (struct draw_request_list){};
        return true;
    }
    return draw_records_take(&self->draws, app_window_session(&self->core), &self->incarnation.stamp,
                             self->scale, state_session_now(&self->core.session.value),
#if EXACT_APP_CALLS
                             &self->resources,
#endif
                             out, error);
}

struct u64_list drawing_take_draw_retirements(struct core_drawing *self) {
    return draw_records_retirements(&self->draws);
}

const struct draw_failure *drawing_draw_failure(const struct core_drawing *self, uint32_t node) {
    return draw_records_failure_by_node(&self->draws, node);
}

enum verdict drawing_acknowledge_canvas(struct core_drawing *self,
                                        const struct canvas_acknowledgement *shown) {
    enum verdict error;
    return drawing_settle_canvas(self, shown, nullptr, &error) ? VERDICT_ACCEPTED : error;
}

enum verdict drawing_refuse_canvas(struct core_drawing *self, const struct canvas_acknowledgement *shown) {
    struct acknowledgement ack;
    struct flight flight;
    enum verdict error;
    if (!drawing_for_incarnation(shown, &self->incarnation, &ack, &error)
        || !drawing_check_ack(self, ack, &flight, &error))
        return error;
    if (flight.scene.some) {
        enum verdict verdict = core_engine_core_engine_refuse(&self->core, flight.scene.value);
        if (verdict != VERDICT_ACCEPTED)
            return verdict;
    } else {
        self->whole = true;
    }
    self->flight = (struct flight_option){};
    self->observe.laid_out = false;
    draw_records_repaint(&self->draws);
    return VERDICT_ACCEPTED;
}
#endif
