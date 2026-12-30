// apple/canvas/session.rs
#include "../base/flags.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "canvas-session.h"
#include "carrier.h"
#include "draw-carrier.h"
#include "sources.h"
#include "../core-engine/drawing.h"
#include "../base/host.h"
#include "../base/file.h"
#include <stdio.h>

// Apple entry points use the common first member. The drawing adapter moves its engine
// into CoreDrawing only for the duration of an exclusive drawing operation.
struct canvas_session {
    apple_canvas_base common;
    struct core_drawing drawing;
};

struct core_drawing *apple_canvas_enter(apple_canvas_base *session) {
    struct canvas_session *owner = (struct canvas_session *)session;
    owner->drawing.core = TAKE(&session->engine.value.engine);
    return &owner->drawing;
}

void apple_canvas_leave(apple_canvas_base *session) {
    struct canvas_session *owner = (struct canvas_session *)session;
    session->engine.value.engine = TAKE(&owner->drawing.core);
}

void apple_canvas_drop(apple_canvas_base *session) {
    draw_carrier_close(session->canvas.value.worker);
    session->canvas = (struct session_drawing_option){};
}

static bool read_drawers(struct slice_list *drawers, struct slice *error) {
    struct slice executable;
    struct file_error io;
    if (!program_path(&executable, &io)) {
        *error = io.text;
        return false;
    }
    struct slice_option bundle = path_parent(executable);
    if (!bundle.some) {
        *error = TEXT("the canvas host needs an app bundle");
        return false;
    }
    struct u8_list bytes;
    if (!file_read(path_join(bundle.value, TEXT("canvas-drawers.json")), &bytes, &io)) {
        *error = format("read canvas-drawers.json: {}; rebuild the app", io.text);
        return false;
    }
    struct json roster;
    struct slice text = {(const char *)bytes.at, bytes.count};
    if (!valid_utf8(text.at, text.length)) {
        *error = TEXT("canvas-drawers.json needs UTF-8 text");
        return false;
    }
    if (!json_parse(text, &roster, error))
        return false;
    if (roster.kind != JSON_ARRAY) {
        *error = TEXT("canvas-drawers.json must list drawer names");
        return false;
    }
    EACH (name, roster.array) {
        if (name->kind != JSON_STRING) {
            *error = TEXT("canvas-drawers.json must list drawer names");
            return false;
        }
        PUSH(drawers, name->string);
    }
    return true;
}

static bool admit(const struct plan *plan, struct slice_list drawers, bool has_undrawn, struct slice *error) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_CANVAS)
            continue;
        struct slice name =
            node->surface.some ? plan_str(plan, plan_surface(plan, node->surface.value)->name) : TEXT("");
        if (!slice_list_has(drawers, name) && (!has_undrawn || !name.length)) {
            *error =
                format("UIKit cannot present Canvas surface `{}`; register its 2D drawer and rebuild", name);
            return false;
        }
    }
#if EXACT_APP_CALLS && EXACT_RUST_SOURCES && EXACT_CALTRAIN
    if (!apple_sources_register(plan, error))
        return false;
#endif
    return true;
}

void *apple_canvas_create(const uint8_t *bytes, size_t len, uint64_t id, struct api_viewport viewport,
                          apple_canvas_measure measure, void *links, double scale, uintptr_t wake,
                          void (*signal)(uintptr_t), void (*release)(uintptr_t), bool has_undrawn) {
    HOST_CALL;
#if !EXACT_CORE_PRODUCT
    links_registry_take(links);
#else
    (void)links;
#endif
    struct slice error = {};
    struct slice_list drawers = {};
    if (!bytes || !len || len > UINT32_MAX || !measure || !signal || !release) {
        error = TEXT("the canvas session needs a plan, styled measurement and wake callbacks");
        goto release_wake;
    }
    if (!read_drawers(&drawers, &error))
        goto release_wake;
    struct platform_styled_measure *callback = BOX((struct platform_styled_measure){measure});
    struct styled_platform *platform = BOX(platform_styled_measure_as_styled_platform(callback));
    struct u8_list plan = {(uint8_t *)bytes, (uint32_t)len, (uint32_t)len};
    struct core_engine_core_engine core = {};
    if (!core_product_engine_styled_platform_mut(plan, id, platform, viewport, false, &core, &error))
        goto release_wake;
    struct canvas_session *owner = NEW(struct canvas_session);
    if (!admit(core.plan, drawers, has_undrawn, &error)
        || !drawing_new(&core, drawing_incarnation(id), drawers, scale, &owner->drawing, &error)) {
        core_engine_core_engine_drop(&core);
        goto release_wake;
    }
    struct draw_carrier *worker = draw_carrier_start(wake, signal, release, &error);
    if (!worker) {
        core_engine_core_engine_drop(&owner->drawing.core);
        goto fail;
    }
    if (!session_state_core_engine_core_engine_prepare(TAKE(&owner->drawing.core), false, &owner->common,
                                                       &error)) {
        draw_carrier_close(worker);
        goto fail;
    }
    owner->common.canvas.some = true;
    owner->common.canvas.value.worker = worker;
    apple_canvas_bind_http(&owner->common, owner->drawing.incarnation.stamp);
    return hold(owner);
release_wake:
    if (release)
        release(wake);
fail:
    fprintf(stderr, "canvas host refused: %.*s\n", (int)error.length, error.at);
    return nullptr;
}

bool apple_canvas_open(apple_canvas_base *session, const uint8_t *bytes, size_t len) {
    struct slice original, opened;
    struct unit_slice_result result = {};
    if (apple_read(bytes, len, &original, &result.error)) {
        struct core_drawing *drawing = apple_canvas_enter(session);
        struct model_refusal refusal;
        result.ok = drawing_open(drawing, apple_strip_app_scheme(original), &opened, &refusal);
        apple_canvas_leave(session);
        if (result.ok)
            session_state_core_engine_core_engine_settler(session, &session->engine.value);
        else
            result.error = apple_open_refusal(original, &refusal);
    }
    return session_state_core_engine_core_engine_record(session, result);
}

bool apple_canvas_run(apple_canvas_base *session, bool *ran) {
    struct core_drawing *drawing = apple_canvas_enter(session);
    enum verdict v = drawing_run(drawing);
    apple_canvas_leave(session);
    struct loaded_loaded_core_engine_core_engine_callback *loaded = &session->engine.value;
    if (ran) {
        *ran = v == VERDICT_ACCEPTED;
        if (*ran || v == VERDICT_COMMIT_REFUSED)
            session_state_core_engine_core_engine_settler(session, loaded);
        if (v == VERDICT_DROPPED || v == VERDICT_WRONG_SESSION || v == VERDICT_STALE_GENERATION)
            return true;
    }
    struct unit_slice_result result = {.ok = v == VERDICT_ACCEPTED || v == VERDICT_IDLE
                                             || v == VERDICT_DROPPED};
    if (!result.ok)
        result.error = ran ? format("turn {}; inspect the engine record", session_verdict_debug(v))
                           : core_engine_core_engine_turn_error(&loaded->engine, v);
    if (!ran)
        session_state_core_engine_core_engine_settler(session, loaded);
    return session_state_core_engine_core_engine_record(session, result);
}

struct layout_update {
    enum verdict (*report)(void *, struct core_engine_core_engine *);
    void *context;
};
static enum verdict report_layout(struct core_engine_core_engine *core, void *raw) {
    struct layout_update *update = raw;
    return update->report(update->context, core);
}
enum verdict apple_canvas_viewport(apple_canvas_base *session,
                                   enum verdict (*report)(void *, struct core_engine_core_engine *),
                                   void *context) {
    struct core_drawing *drawing = apple_canvas_enter(session);
    struct layout_update update = {report, context};
    enum verdict verdict = drawing_update_viewport(drawing, report_layout, &update);
    apple_canvas_leave(session);
    return verdict;
}
#endif
