// apple/src/viewport.rs
#include "../base/host.h"
#include "session-product.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "canvas-session.h"
#endif

// viewport.rs:14-20
struct api_viewport viewport_host_viewport(float width, float height, float font) {
    return (struct api_viewport){width, height, font};
}

// The arguments of `report_layout`'s closure, kept for the run.
struct viewport_report_call {
    enum verdict (*report)(void *context, struct core_engine_core_engine *);
    void *context;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    apple_canvas_base *session;
#endif
};

static enum verdict viewport_report_run(void *raw,
                                        struct loaded_loaded_core_engine_core_engine_callback *loaded) {
#if CORE_ENGINE_NAMES_ISSUERS
    core_engine_core_engine_take_measure_error(&loaded->engine);
#endif
    const struct viewport_report_call *call = raw;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (call->session->canvas.some)
        return apple_canvas_viewport(call->session, call->report, call->context);
#endif
    return call->report(call->context, &loaded->engine);
}

// viewport.rs:26-51
int32_t session_state_core_engine_core_engine_report_layout(
    struct session_state_core_engine_core_engine *self,
    enum verdict (*report)(void *context, struct core_engine_core_engine *), void *context) {
    struct viewport_report_call call = {.report = report, .context = context};
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    call.session = self;
#endif
    struct verdict_bool_pair outcome = {};
    struct slice error = {};
    if (session_state_core_engine_core_engine_run_recorded(self, viewport_report_run, &call, &outcome,
                                                           &error)) {
        enum verdict verdict = outcome.first;
        if (verdict == VERDICT_IDLE || verdict == VERDICT_STALE_GENERATION) {
            if (!outcome.second)
                return 0;
        }
        if (verdict == VERDICT_ACCEPTED || verdict == VERDICT_IDLE || verdict == VERDICT_STALE_GENERATION) {
            session_state_core_engine_core_engine_record(self, (struct unit_slice_result){.ok = true});
            return 1;
        }
        struct slice why = TEXT("supply finite dimensions and insets and check viewport resources");
#if CORE_ENGINE_NAMES_ISSUERS
        if (self->engine.some) {
            struct slice_option cause =
                core_engine_core_engine_take_measure_error(&self->engine.value.engine);
            if (cause.some)
                why = cause.value;
        }
#endif
        error = format("viewport update {}; {}", session_verdict_debug(verdict), why);
    }
    session_state_core_engine_core_engine_record(self,
                                                 (struct unit_slice_result){.ok = false, .error = error});
    return -1;
}

#if EXACT_NATIVE
// viewport.rs:105-110
bool exact_session_viewport_cover(void *raw) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    return session->engine.some && core_engine_core_engine_viewport_cover(&session->engine.value.engine);
}
#endif

#if !EXACT_APPLE_CANVAS
// viewport.rs:271-275
uint8_t exact_session_next_view_geometry(void *raw, size_t *cursor, struct content_owner_id *out) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return 0;
    struct content_owner_id_u8_pair_option next =
        core_engine_core_engine_next_view_geometry(&loaded->engine, cursor);
    if (!next.some)
        return 0;
    *out = next.value.first;
    return next.value.second;
}

// The arguments of `update_view_geometry`, kept for the report.
struct view_geometry_update {
    uint64_t revision;
    struct content_owner_id id;
    struct layout_regions regions;
    struct safe_area_insets_option guide;
};

static enum verdict viewport_view_geometry_report(void *context, struct core_engine_core_engine *engine) {
    const struct view_geometry_update *update = context;
    return core_engine_core_engine_update_view_geometry(engine, update->revision, update->id, update->regions,
                                                        update->guide);
}

// viewport.rs:271-275
int32_t exact_session_update_view_geometry(void *raw, uint64_t revision, struct content_owner_id id,
                                           const struct layout_regions *regions,
                                           const struct safe_area_insets *guide) {
    HOST_CALL;
    struct view_geometry_update update = {
        revision,
        id,
        regions ? *regions : (struct layout_regions){},
        guide ? (struct safe_area_insets_option){true, *guide} : (struct safe_area_insets_option){},
    };
    return session_state_core_engine_core_engine_report_layout(raw, viewport_view_geometry_report, &update);
}

// viewport.rs:280-294
// # Safety
// The caller supplies three writable outputs for one mounted scroll target.
static int32_t viewport_write_scroll_target(struct content_owner_id_u8_scroll_measurement_option_triple arg0,
                                            struct content_owner_id *out, uint8_t *fields,
                                            struct scroll_measurement *prior) {
    *out = arg0.first;
    *fields = arg0.second;
    if (arg0.third.some) {
        *prior = arg0.third.value;
        return 2;
    }
    return 1;
}

// viewport.rs:332-336
int32_t exact_session_next_scroll_sample(void *raw, size_t *cursor, struct content_owner_id *out,
                                         uint8_t *fields, struct scroll_measurement *prior) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return 0;
    struct content_owner_id_u8_scroll_measurement_option_triple_option target =
        core_engine_core_engine_next_acknowledged_scroll_geometry(&loaded->engine, cursor);
    if (!target.some)
        return 0;
    return viewport_write_scroll_target(target.value, out, fields, prior);
}

// The arguments of `update_scroll_geometry`, kept for the report.
struct scroll_geometry_update {
    uint64_t revision;
    struct content_owner_id id;
    struct scroll_measurement_option sample;
};

static enum verdict viewport_scroll_geometry_report(void *context, struct core_engine_core_engine *engine) {
    const struct scroll_geometry_update *update = context;
    return core_engine_core_engine_update_scroll_geometry(engine, update->revision, update->id,
                                                          update->sample);
}

// viewport.rs:332-336
int32_t exact_session_update_scroll_geometry(void *raw, uint64_t revision, struct content_owner_id id,
                                             const struct scroll_measurement *sample) {
    HOST_CALL;
    struct scroll_geometry_update update = {
        revision,
        id,
        sample ? (struct scroll_measurement_option){true, *sample} : (struct scroll_measurement_option){},
    };
    return session_state_core_engine_core_engine_report_layout(raw, viewport_scroll_geometry_report, &update);
}

#endif

#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
// The host's reader, as the engine calls it: each read asks the host about one range.
static struct f64_x4_option viewport_range_reader(void *context, struct u32_x2 from, struct u32_x2 to) {
    const struct range_host *owner = context;
    struct f64_x4 rect = {};
    bool known = owner->read(owner->host, from.at[0], from.at[1], to.at[0], to.at[1], rect.at);
    return known ? (struct f64_x4_option){true, rect} : (struct f64_x4_option){};
}

// viewport.rs:339-345
void exact_session_read_ranges(void *raw, void *host,
                               bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *),
                               void (*release)(void *)) {
    HOST_CALL;
    // The reader outlives this call when the engine keeps it, so its context is heap memory.
    struct range_host *owner = BOX((struct range_host){host, read, release});
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (session_state_core_engine_core_engine_engine(session, &loaded, &error)) {
        owns(owner, release, host);
        core_engine_core_engine_read_ranges(&loaded->engine, viewport_range_reader, owner);
    } else
        range_host_drop(owner);
}
#endif

// viewport.rs:355-376
struct native_report_option viewport_native_report(const struct native_band *chain, size_t count,
                                                   const struct reserved_regions *regions) {
    if ((count && !chain) || count > UINT32_MAX || count > PTRDIFF_MAX / sizeof(*chain))
        return (struct native_report_option){};
    struct native_report report = native_report_chain(
        (struct native_band_list){(struct native_band *)chain, (uint32_t)count, (uint32_t)count});
    if (regions) {
        if ((regions->count && !regions->rows) || regions->count > UINT32_MAX
            || regions->count > PTRDIFF_MAX / sizeof(*regions->rows))
            return (struct native_report_option){};
        report.reserved = (struct reserved_region_list_option){
            true,
            {(struct reserved_region *)regions->rows, (uint32_t)regions->count, (uint32_t)regions->count}};
    }
    return (struct native_report_option){true, report};
}

#if !EXACT_APPLE_CANVAS
// viewport.rs:427-442
// A reusable host receives the same ordering as a fixed build, once per loaded plan.
static void viewport_route_stops(const struct plan *plan, void *context,
                                 void (*emit)(void *, uint32_t, size_t, const char *, double)) {
    for (uint32_t route = 0; route < plan->routes.count; route++) {
        struct slice_list words = plan_sheet_stops(plan, &plan->routes.at[route]);
        struct size_detent_pair_list stops = detents_route_order(words);
        EACH (stop, stops) {
            const char *unit = nullptr;
            double value = 0.;
            switch (stop->second.kind) {
            case DETENT_MEDIUM:
                unit = "medium";
                break;
            case DETENT_LARGE:
                unit = "large";
                break;
            case DETENT_FIT:
                unit = "fit";
                break;
            case DETENT_POINTS:
                unit = "pt";
                value = stop->second.points;
                break;
            case DETENT_PERCENT:
                unit = "pct";
                value = stop->second.percent / 100.;
                break;
            }
            emit(context, route + 1, stop->first, unit, value);
        }
    }
}

// A preference of the sheet table: 0 when absent, 1 for false and 2 for true.
static const bool *viewport_preference(uint8_t value, bool *storage) {
    if (!value)
        return nullptr;
    *storage = value == 2;
    return storage;
}

// viewport.rs:456-482
// The sparse tables preserve absent preferences, including an omitted size. The undimmed limit
// uses a one-based declaration index, as in selected_detent.
static void viewport_sheet_preferences(const struct plan *plan, void *context,
                                       void (*size)(void *, uint32_t, bool, double),
                                       void (*options)(void *, uint32_t, bool, const bool *, const bool *,
                                                       size_t)) {
    struct u32_bool_f64_option_triple_list sizes = plan_sheet_sizes(plan);
    EACH (sheet, sizes)
        size(context, sheet->first + 1, sheet->second, sheet->third.some ? sheet->third.value : 0.);
    EACH (row, plan->route_sheet_options) {
        struct size_option limit =
            plan_sheet_stop(plan, &plan->routes.at[row->route], plan_str(plan, row->undimmed));
        bool expands_storage = false, follows_storage = false;
        const bool *expands = viewport_preference(row->scroll_expands, &expands_storage);
        const bool *follows = viewport_preference(row->width_follows, &follows_storage);
        options(context, row->route + 1, row->edge_attached, expands, follows,
                limit.some ? limit.value + 1 : 0);
    }
}

// viewport.rs:680-683
// # Safety
// The session is exclusive. The callback accepts its context synchronously and does not call back
// into the session.
void exact_session_route_stops(void *raw, void *context,
                               void (*emit)(void *, uint32_t, size_t, const char *, double)) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (session_state_core_engine_core_engine_engine(session, &loaded, &error))
        viewport_route_stops(core_engine_core_engine_plan(&loaded->engine), context, emit);
}

// viewport.rs:680-683
// # Safety
// The session is exclusive. The callbacks borrow the context and preferences for the duration of each
// call and cannot reenter the session.
void exact_session_sheet_preferences(void *raw, void *context, void (*size)(void *, uint32_t, bool, double),
                                     void (*options)(void *, uint32_t, bool, const bool *, const bool *,
                                                     size_t)) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (session_state_core_engine_core_engine_engine(session, &loaded, &error))
        viewport_sheet_preferences(core_engine_core_engine_plan(&loaded->engine), context, size, options);
}
#endif

#if (!EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC) && !EXACT_APPLE_CANVAS
struct inset_readers exact_session_inset_readers(void *raw) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return (struct inset_readers){};
    return inset_readers(core_engine_core_engine_plan(&loaded->engine));
}

#endif

static enum verdict viewport_keyboard_settled_report(void *context, struct core_engine_core_engine *engine) {
    return core_engine_core_engine_keyboard_settled(engine, *(const float *)context);
}

// viewport.rs:680-683
// # Safety
// The session is live and exclusive. Non-null inputs are readable for this call.
int32_t exact_session_keyboard_settled(void *raw, float height) {
    HOST_CALL;
    return session_state_core_engine_core_engine_report_layout(raw, viewport_keyboard_settled_report,
                                                               &height);
}

// viewport.rs:680-683
// # Safety
// The caller owns the live session.
#if !EXACT_APPLE_CANVAS
bool exact_session_reads_native_hierarchy(void *raw, bool routed) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    return session_state_core_engine_core_engine_engine(session, &loaded, &error)
           && core_engine_core_engine_reads_native_hierarchy(&loaded->engine, routed);
}

#endif

// The arguments of `resize_native`, kept for the report.
struct resize_native_update {
    struct viewport_sample sample;
    float gap;
    struct native_report bands;
};

static enum verdict viewport_resize_native_report(void *context, struct core_engine_core_engine *engine) {
    const struct resize_native_update *update = context;
    return core_engine_core_engine_resize_native(engine, update->sample, update->gap, update->bands);
}

// viewport.rs:680-683
// # Safety
// The session is exclusive. The sample and all count entries are readable during the call.
int32_t exact_session_resize_native(void *raw, const struct viewport_sample *sample, float gap,
                                    const struct native_band *chain, size_t count,
                                    const struct reserved_regions *reserved) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct native_report_option bands = {};
    if (sample)
        bands = viewport_native_report(chain, count, reserved);
    if (!sample || !bands.some) {
        session_state_core_engine_core_engine_record(
            session, (struct unit_slice_result){
                         .ok = false, .error = TEXT("supply a viewport sample and its document hierarchy")});
        return -1;
    }
    struct resize_native_update update = {*sample, gap, bands.value};
    return session_state_core_engine_core_engine_report_layout(raw, viewport_resize_native_report, &update);
}

// viewport.rs:680-683
// # Safety
// The session is live and exclusive. The sample and all count entries are readable during the call.
int32_t exact_session_resize_placed_chain(void *raw, const struct viewport_sample *sample, float gap,
                                          const struct native_band *chain, size_t count) {
    return exact_session_resize_native(raw, sample, gap, chain, count, nullptr);
}

// The arguments of `resize_placed`, kept for the report.
struct resize_placed_update {
    struct viewport_sample sample;
    float gap;
};

static enum verdict viewport_resize_placed_report(void *context, struct core_engine_core_engine *engine) {
    const struct resize_placed_update *update = context;
    return core_engine_core_engine_resize_placed(engine, update->sample, update->gap);
}

// viewport.rs:680-683
// # Safety
// The session is live and exclusive. The sample is readable for this call.
int32_t exact_session_resize_placed(void *raw, const struct viewport_sample *sample, float gap) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    if (!sample) {
        session_state_core_engine_core_engine_record(
            session,
            (struct unit_slice_result){
                .ok = false,
                .error = TEXT("viewport sample pointer must be non-null; pass a valid ExactViewportSample")});
        return -1;
    }
    struct resize_placed_update update = {*sample, gap};
    return session_state_core_engine_core_engine_report_layout(raw, viewport_resize_placed_report, &update);
}

// viewport.rs:680-683
// # Safety
// The session is live and exclusive. The sample is readable for this call.
int32_t exact_session_resize_with_sample(void *raw, const struct viewport_sample *sample) {
    return exact_session_resize_placed(raw, sample, 0.0f);
}

// The arguments of `resize_with_insets`, kept for the report.
struct resize_insets_update {
    struct api_viewport viewport;
    struct safe_area_insets insets;
};

static enum verdict viewport_resize_insets_report(void *context, struct core_engine_core_engine *engine) {
    const struct resize_insets_update *update = context;
    return core_engine_core_engine_resize_with_insets(engine, update->viewport, update->insets);
}

// viewport.rs:680-683
// # Safety
// The session is live and exclusive. Non-null inputs are readable for this call.
int32_t exact_session_resize_with_insets(void *raw, float width, float height, float font,
                                         struct safe_area_insets insets) {
    HOST_CALL;
    struct resize_insets_update update = {viewport_host_viewport(width, height, font), insets};
    return session_state_core_engine_core_engine_report_layout(raw, viewport_resize_insets_report, &update);
}

// viewport.rs:680-683
// # Safety
// The session is live and exclusive.
uint64_t exact_session_viewport_layout_pass(void *raw) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return 0;
    return core_engine_core_engine_viewport_layout_pass(&loaded->engine);
}
