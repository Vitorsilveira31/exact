// apple/src/lib.rs:857-1000, links.rs:155-225, native.rs:140-183, viewport.rs:58-683, window.rs:621-1013,
// window/controller.rs and drive.rs:168-215
// What a host calls on a session. A null `raw` is refused only where the host may pass one.
#include "../base/host.h"
#include "session-product.h"
#include "window-entries.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "canvas-session.h"
#endif

typedef struct session_state_core_engine_core_engine session_state;

static struct core_engine_core_engine *entry_engine(void *raw) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    return session_state_core_engine_core_engine_engine(raw, &loaded, &error) ? &loaded->engine : nullptr;
}

static const uint8_t *entry_bytes(struct u8_list output, size_t *count) {
    *count = output.count;
    return output.at;
}

// ---- The session ---------------------------------------------------------------------------------

bool exact_session_open(void *raw, const uint8_t *url, size_t len) {
    HOST_CALL;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (((session_state *)raw)->canvas.some)
        return apple_canvas_open(raw, url, len);
#endif
    return session_state_core_engine_core_engine_open_bytes(raw, url, len);
}

bool exact_session_back(void *raw) {
    HOST_CALL;
    return session_state_core_engine_core_engine_post(raw, (struct api_event){.kind = API_EVENT_BACK});
}

#if EXACT_NATIVE || EXACT_IOS
bool exact_session_traverse(void *raw, struct acknowledgement shown, uint32_t outlet, uint64_t source,
                            uint64_t destination) {
    HOST_CALL;
    return session_state_core_engine_core_engine_post(
        raw,
        (struct api_event){.kind = API_EVENT_TRAVERSE, .traverse = {shown, outlet, source, destination}});
}
#endif

bool exact_session_dismiss_modal(void *raw, uint64_t modal_root_visit, uint32_t count) {
    HOST_CALL;
    return session_state_core_engine_core_engine_dismiss_modal(raw, modal_root_visit, count);
}

bool exact_session_run(void *raw) {
    HOST_CALL;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (((session_state *)raw)->canvas.some)
        return apple_canvas_run(raw, nullptr);
#endif
    return session_state_core_engine_core_engine_run(raw);
}

void exact_session_keep_turns(void *raw) {
    HOST_CALL;
    session_state_core_engine_core_engine_keep_turns(raw);
}

bool exact_session_acknowledge(void *raw, const struct acknowledgement *ack) {
    HOST_CALL;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    // A plain acknowledgement has no drawing incarnation.
    if (((session_state *)raw)->canvas.some) {
        struct core_drawing *engine = apple_canvas_enter(raw);
        enum verdict v = drawing_acknowledge(engine, *ack);
        apple_canvas_leave(raw);
        struct unit_slice_result result = {.ok = v == VERDICT_ACCEPTED};
        if (!result.ok)
            result.error = format("acknowledgement {}; acknowledge the revision presented",
                                  session_verdict_debug(v));
        return session_state_core_engine_core_engine_record_acknowledgement(raw, result);
    }
#endif
    return session_state_core_engine_core_engine_acknowledge_revision(raw, *ack);
}

bool exact_session_refuse(void *raw, const struct acknowledgement *ack) {
    HOST_CALL;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (((session_state *)raw)->canvas.some) {
        struct core_drawing *engine = apple_canvas_enter(raw);
        enum verdict v = drawing_refuse(engine, *ack);
        apple_canvas_leave(raw);
        struct unit_slice_result result = {.ok = v == VERDICT_ACCEPTED};
        if (!result.ok)
            result.error = format("refusal {}; refuse the revision in flight", session_verdict_debug(v));
        return session_state_core_engine_core_engine_record(raw, result);
    }
#endif
    return session_state_core_engine_core_engine_refuse_revision(raw, *ack);
}

const uint8_t *exact_session_error(void *raw, size_t *count) {
    HOST_CALL;
    return entry_bytes(session_state_core_engine_core_engine_error_output(raw), count);
}

bool exact_session_resize(void *raw, float width, float height, float font) {
    HOST_CALL;
    struct unit_slice_result result = {.ok = true};
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (((session_state *)raw)->canvas.some) {
        struct core_drawing *drawing = apple_canvas_enter(raw);
        enum verdict v = drawing_resize(drawing, viewport_host_viewport(width, height, font));
        apple_canvas_leave(raw);
        result.ok = v == VERDICT_ACCEPTED;
        if (!result.ok)
            result.error = format("resize {}; supply positive finite viewport and body font",
                                  session_verdict_debug(v));
        return session_state_core_engine_core_engine_record(raw, result);
    }
#endif
    if (!session_state_core_engine_core_engine_resize(raw, width, height, font, &result.error))
        result.ok = false;
    return session_state_core_engine_core_engine_record(raw, result);
}

// The host releases each revision once.
void *exact_session_take(void *raw) {
    HOST_CALL;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    session_state *session = raw;
    if (session->canvas.some) {
        struct scene_revision_option next = {};
        struct core_drawing *engine = apple_canvas_enter(session);
        bool ok = drawing_take_revision(engine, &next, &session->error);
        apple_canvas_leave(session);
        return ok && next.some ? hold(BOX(next.value)) : nullptr;
    }
#endif
    struct scene_revision_option revision = session_state_core_engine_core_engine_take(raw);
    return revision.some ? hold(BOX(revision.value)) : nullptr;
}

void exact_session_free(void *raw) {
    HOST_CALL;
    session_state *session = raw;
    if (!session)
        return;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (session->canvas.some)
        apple_canvas_drop(session);
#endif
#if APPLE_SESSION_APP_MODULES
    if (session->modules.some)
        EACH (live, session->modules.value.live)
            app_modules_live_data_capability_drop(&live->value);
#endif
    if (session->engine.some) {
        core_engine_core_engine_drop(&session->engine.value.engine);
        loader_loader_data_capability_drop(&session->engine.value.loader);
    }
#if !EXACT_CORE_PRODUCT
    if (session->window_io.wake_guard.some)
        wake_box_drop(&session->window_io.wake_guard.value);
#endif
    let_go(session);
    collect_soon();
}

// ---- The links that a host selects before it creates a session --------------------------------------

#if !EXACT_CORE_PRODUCT
void exact_links_router(void *raw) {
    HOST_CALL;
    ((struct links_registry *)raw)->router = true;
}

void exact_links_settings(void *raw) {
    HOST_CALL;
#if EXACT_APPLE
    ((struct links_registry *)raw)->settings = settings_install;
#else
    (void)raw;
#endif
}

void exact_links_lists(void *raw) {
    HOST_CALL;
    links_registry_select_lists(raw);
}

void exact_links_list_seek(void *raw) {
    HOST_CALL;
    links_registry_select_seek(raw);
}

// Every session has what these name.
void exact_links_canvas(void *) {
}
void exact_links_format(void *) {
}
void exact_links_geometry(void *) {
}
void exact_links_surface(void *) {
}
void exact_links_keyframes(void *) {
}
void exact_links_components(void *) {
}
#endif

// ---- Development ---------------------------------------------------------------------------------

const uint8_t *exact_session_drive(void *raw, const uint8_t *bytes, size_t len, size_t *count) {
    HOST_CALL;
    return entry_bytes(session_state_core_engine_core_engine_drive_json(raw, bytes, len), count);
}

const uint8_t *exact_session_url(void *raw, size_t *count) {
    HOST_CALL;
    return entry_bytes(session_state_core_engine_core_engine_url_output(raw), count);
}

bool exact_session_fixtures(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    return session_state_core_engine_core_engine_install_fixtures(raw, bytes, len);
}

bool exact_session_development_sites(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct u8_list sites = {(uint8_t *)bytes, (uint32_t)len, (uint32_t)len};
    struct unit_slice_result result = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &result.error)
        || !core_engine_core_engine_development_sites(&loaded->engine, sites, &result.error))
        result.ok = false;
    return session_state_core_engine_core_engine_record(raw, result);
}

// ---- Documents that a web view shows -------------------------------------------------------------

#if EXACT_NATIVE && EXACT_HOST_APPKIT
uint32_t exact_session_webview_policy(void *raw, uint64_t session, const struct scene_target *target) {
    HOST_CALL;
    struct core_engine_core_engine *engine = entry_engine(raw);
    struct u32_option document = {};
    if (engine)
        document = core_engine_core_engine_webview_policy(engine, session, *target);
    return document.some ? document.value : 0;
}

bool exact_session_webview_sizes(void *raw, uint64_t session, const struct scene_target *target,
                                 uint32_t document, float width, float height) {
    HOST_CALL;
    struct core_engine_core_engine *engine = entry_engine(raw);
    return engine
           && core_engine_core_engine_webview_size(engine, session, *target, document, width, height);
}
#endif

// ---- The scroll queries, which leave `out` as it was when the node or the revision has expired -------

#if EXACT_APPLE_CANVAS
#define SCROLL_QUERY(name, type, call)                                                                       \
    bool name(void *, uint64_t, uint32_t, struct type *) {                                                   \
        return false;                                                                                        \
    }
#else
#define SCROLL_QUERY(name, type, call)                                                                       \
    bool name(void *raw, uint64_t revision, uint32_t node, struct type *out) {                               \
        HOST_CALL;                                                                                           \
        struct core_engine_core_engine *engine = raw && out ? entry_engine(raw) : nullptr;                   \
        struct type##_option value = {};                                                                     \
        if (engine)                                                                                          \
            value = call(engine, revision, node);                                                            \
        if (value.some)                                                                                      \
            *out = value.value;                                                                              \
        return value.some;                                                                                   \
    }
#endif
SCROLL_QUERY(exact_session_scroll_terms, scroll_terms, core_engine_core_engine_scroll_terms)
SCROLL_QUERY(exact_session_scroll_padding, safe_area_insets, core_engine_core_engine_scroll_padding)
SCROLL_QUERY(exact_session_scroll_clearance, scroll_clearance, core_engine_core_engine_scroll_clearance)
SCROLL_QUERY(exact_session_navigation_clearance, navigation_clearance,
             core_engine_core_engine_navigation_clearance)

// ---- The window's geometry -----------------------------------------------------------------------

size_t exact_session_column_rects(void *raw, struct column_rect_c *out, size_t cap) {
    HOST_CALL;
    struct core_engine_core_engine *engine = raw && out && cap ? entry_engine(raw) : nullptr;
    if (!engine)
        return 0;
    struct column_rect_list rects = core_engine_core_engine_column_rects(engine);
    size_t count = rects.count < cap ? rects.count : cap;
    for (size_t i = 0; i < count; i++) {
        struct column_rect rect = rects.at[i];
        out[i] = (struct column_rect_c){rect.column, rect.x_px, rect.width_px, rect.visible};
    }
    return count;
}

#if EXACT_HOST_APPKIT && !APPLE_SESSION_CAPTURED_ARCHIVE
#if !EXACT_APPLE_CANVAS
struct column_rect_c exact_session_inspector_column(void *raw) {
    HOST_CALL;
    struct core_engine_core_engine *engine = entry_engine(raw);
    struct column_rect_option rect = {};
    if (engine)
        rect = core_engine_core_engine_inspector_column(engine);
    if (!rect.some)
        return (struct column_rect_c){};
    return (struct column_rect_c){rect.value.column, rect.value.x_px, rect.value.width_px,
                                  rect.value.visible};
}
#endif

struct entry_pane {
    struct content_owner_id owner;
    const struct owner_sample *report;
    const struct sheet_geometry *geometry;
    const struct window_frames *frames;
};

static enum verdict entry_report_sheet(void *context, struct core_engine_core_engine *engine) {
    const struct entry_pane *pane = context;
    return core_engine_core_engine_update_sheet(engine, pane->owner, *pane->report, *pane->geometry);
}

int32_t exact_session_update_sheet(void *raw, struct content_owner_id owner,
                                   const struct owner_sample *report, const struct sheet_geometry *geometry) {
    HOST_CALL;
    if (!report || !geometry)
        return -1;
    struct entry_pane pane = {owner, report, geometry, nullptr};
    return session_state_core_engine_core_engine_report_layout(raw, entry_report_sheet, &pane);
}

static enum verdict entry_report_column(void *context, struct core_engine_core_engine *engine) {
    const struct entry_pane *pane = context;
    return core_engine_core_engine_update_column(engine, pane->owner, *pane->report, *pane->geometry,
                                                 *pane->frames);
}

int32_t exact_session_update_column(void *raw, struct content_owner_id owner,
                                    const struct owner_sample *report, const struct sheet_geometry *geometry,
                                    const struct window_frames *frames) {
    HOST_CALL;
    if (!report || !geometry || !frames)
        return -1;
    struct entry_pane pane = {owner, report, geometry, frames};
    return session_state_core_engine_core_engine_report_layout(raw, entry_report_column, &pane);
}

struct entry_window {
    struct api_viewport viewport;
    struct safe_area_insets insets;
    struct window_insets window;
};

static enum verdict entry_report_window(void *context, struct core_engine_core_engine *engine) {
    const struct entry_window *report = context;
    return core_engine_core_engine_resize_with_window_insets(engine, report->viewport, report->insets,
                                                             report->window);
}

int32_t exact_session_resize_with_window_insets(void *raw, float width, float height, float font,
                                                struct safe_area_insets insets, bool has_content,
                                                struct safe_area_insets content, bool has_screen,
                                                struct safe_area_insets screen,
                                                const struct window_frames *frames) {
    HOST_CALL;
    struct entry_window report = {viewport_host_viewport(width, height, font), insets, {}};
    if (has_content)
        report.window.content = (struct safe_area_insets_option){true, content};
    if (has_screen)
        report.window.screen = (struct safe_area_insets_option){true, screen};
    if (frames)
        report.window.frames = (struct window_frames_option){true, *frames};
    return session_state_core_engine_core_engine_report_layout(raw, entry_report_window, &report);
}

int32_t exact_session_resize_with_window_insets_and_preferences(
    void *raw, float width, float height, float font, struct safe_area_insets insets, bool has_content,
    struct safe_area_insets content, bool has_screen, struct safe_area_insets screen,
    const struct window_frames *frames, bool has_scheme, bool dark, bool has_reader, bool reader,
    bool fullscreen, uint32_t display) {
    HOST_CALL;
    struct entry_window report = {viewport_host_viewport(width, height, font), insets, {}};
    if (has_content)
        report.window.content = (struct safe_area_insets_option){true, content};
    if (has_screen)
        report.window.screen = (struct safe_area_insets_option){true, screen};
    if (frames)
        report.window.frames = (struct window_frames_option){true, *frames};
    if (has_scheme)
        report.window.system_dark = (struct bool_option){true, dark};
    if (has_reader)
        report.window.screen_reader = (struct bool_option){true, reader};
    report.window.fullscreen = (struct bool_option){true, fullscreen};
    report.window.display = (struct u32_option){true, display};
    return session_state_core_engine_core_engine_report_layout(raw, entry_report_window, &report);
}
#endif

// A hinge of no width clears the fold. The hinge is in the outlet's coordinates.
void exact_session_set_fold_geometry(void *raw, bool dual_screen, uint32_t hinge_x, uint32_t hinge_w) {
    HOST_CALL;
#if EXACT_CORE_PRODUCT
    struct core_engine_core_engine *engine = entry_engine(raw);
    if (engine)
        core_engine_core_engine_set_fold_geometry(engine, dual_screen, hinge_x, hinge_w);
#else
    (void)raw, (void)dual_screen, (void)hinge_x, (void)hinge_w;
#endif
}

void exact_session_set_dual_screen(void *raw, bool dual_screen) {
    exact_session_set_fold_geometry(raw, dual_screen, 0, 0);
}

int32_t exact_session_update_controller(void *raw, struct content_owner_id owner,
                                        const struct owner_sample *sample,
                                        struct viewport_controller_margins margins, const float *keyboard) {
    return exact_session_update_controller_native(raw, owner, sample, margins, keyboard, nullptr, nullptr, 0,
                                                  nullptr);
}

int32_t exact_session_update_controller_regions(void *raw, struct content_owner_id owner,
                                                const struct owner_sample *sample,
                                                struct viewport_controller_margins margins,
                                                const float *keyboard, const struct layout_regions *regions) {
    return exact_session_update_controller_native(raw, owner, sample, margins, keyboard, regions, nullptr, 0,
                                                  nullptr);
}

int32_t exact_session_update_controller_chain(void *raw, struct content_owner_id owner,
                                              const struct owner_sample *sample,
                                              struct viewport_controller_margins margins,
                                              const float *keyboard, const struct layout_regions *regions,
                                              const struct native_band *chain, size_t count) {
    return exact_session_update_controller_native(raw, owner, sample, margins, keyboard, regions, chain,
                                                  count, nullptr);
}

// ---- The app that the window belongs to ----------------------------------------------------------

// True after a reset by another window, and after this window took a setting that another one saved.
bool exact_session_sync_auth_fence(void *raw) {
    HOST_CALL;
#if EXACT_CORE_PRODUCT
    struct core_engine_core_engine *engine = entry_engine(raw);
    if (!engine)
        return false;
    bool fenced = core_engine_core_engine_sync_auth_fence(engine);
    return core_engine_core_engine_take_adopted_settings(engine) || fenced;
#else
    (void)raw;
    return false;
#endif
}

void exact_session_set_webpage_origin(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct slice_option origin = window_read_optional_utf8(bytes, len);
    struct core_engine_core_engine *engine = entry_engine(raw);
    if (engine)
        core_engine_core_engine_set_webpage_origin(engine, origin);
}

uint8_t exact_session_app_scheme(void *raw) {
#if EXACT_CORE_PRODUCT
    HOST_CALL;
    struct core_engine_core_engine *engine = raw ? entry_engine(raw) : nullptr;
    return engine ? core_engine_core_engine_app_scheme(engine) : 0;
#else
    (void)raw;
    return 0;
#endif
}

// Command-only turns reach the receiver in wire order.
uint32_t exact_session_take_host_commands(void *raw, void *context,
                                          void (*receive)(void *, uint32_t, uint32_t)) {
    HOST_CALL;
    struct core_engine_core_engine *engine = raw ? entry_engine(raw) : nullptr;
    if (!engine)
        return 0;
    return window_deliver_host_commands(engine, (struct acknowledgement_option){}, context, receive);
}

uint32_t exact_session_acknowledge_host_commands(void *raw, const struct acknowledgement *shown,
                                                 void *context, void (*receive)(void *, uint32_t, uint32_t)) {
    HOST_CALL;
    struct core_engine_core_engine *engine = raw && shown ? entry_engine(raw) : nullptr;
    if (!engine)
        return 0;
    return window_deliver_host_commands(engine, (struct acknowledgement_option){true, *shown}, context,
                                        receive);
}

// ---- Surfaces that a canvas of the page embeds ---------------------------------------------------

#if EXACT_APPLE_WORLD
bool exact_session_set_surface_record(void *raw, const uint8_t *name, size_t name_len, const uint8_t *json,
                                      size_t json_len) {
    HOST_CALL;
    struct slice_option named = window_read_utf8_slice(name, name_len);
    struct slice_option record = {};
    if (!named.some)
        return false;
    if (json) {
        record = window_read_utf8_slice(json, json_len);
        if (!record.some)
            return false;
    }
    struct core_engine_core_engine *engine = raw ? entry_engine(raw) : nullptr;
    if (!engine || (record.some && record.value.length > MAX_SURFACE_BYTES))
        return false;
    // The host's byte buffers expire on return. The engine keeps the current record between turns.
    if (record.some)
        record.value = slice_copy(record.value);
    return core_engine_core_engine_set_surface_record(engine, slice_copy(named.value), record)
           == VERDICT_ACCEPTED;
}

bool exact_session_take_surface_message(void *raw, const uint8_t **target_out, size_t *target_len_out,
                                        const uint8_t **text_out, size_t *text_len_out) {
    HOST_CALL;
    struct slice_slice_pair_option message = {};
    struct core_engine_core_engine *engine = entry_engine(raw);
    struct surface_message_option taken = {};
    if (engine)
        taken = core_engine_core_engine_pop_surface_message(engine);
    if (taken.some)
        message = (struct slice_slice_pair_option){true, {taken.value.target, taken.value.text}};
    return window_write_surface_message_out(raw, message, target_out, target_len_out, text_out, text_len_out);
}

// `pans` gets the scrolls that stay with the page: 1 for left and right, plus 2 for up and down.
const uint8_t *exact_session_surface_args(void *raw, uint32_t node, uint32_t generation, size_t *len,
                                          uint32_t *pans) {
    HOST_CALL;
    struct u8_list_option_u32_option_pair shown = {};
    struct core_engine_core_engine *engine = entry_engine(raw);
    if (engine) {
        shown.first = core_engine_core_engine_surface_args(engine, node, generation);
        shown.second = core_engine_core_engine_surface_pans(engine, node, generation);
    }
    return window_write_surface_args_out(raw, shown, len, pans);
}

bool exact_clock_shown_set_surface_record(void *raw, const uint8_t *name, size_t name_len,
                                          const uint8_t *json, size_t json_len) {
    return exact_session_set_surface_record(raw, name, name_len, json, json_len);
}

bool exact_clock_shown_take_surface_message(void *raw, const uint8_t **target, size_t *target_len,
                                            const uint8_t **text, size_t *text_len) {
    return exact_session_take_surface_message(raw, target, target_len, text, text_len);
}

const uint8_t *exact_clock_shown_surface_args(void *raw, uint32_t node, uint32_t generation, size_t *len,
                                             uint32_t *pans) {
    return exact_session_surface_args(raw, node, generation, len, pans);
}
#endif
