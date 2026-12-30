// apple/transport/carrier.rs and engine/core-engine/src/drawing.rs
#include "canvas-session.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "draw-carrier.h"
#include "../core-engine/drawing.h"
#include "../loader/transport.h"

struct canvas_http {
    apple_canvas_base *session;
    struct draw_stamp stamp;
};

static struct u64_list take_cancelled(void *context) {
    const struct canvas_http *http = context;
    apple_canvas_base *session = http->session;
    struct core_drawing *drawing = apple_canvas_enter(session);
    struct u64_list cancelled = draw_carrier_take_cancelled(session->canvas.value.worker, drawing);
    apple_canvas_leave(session);
    return cancelled;
}

#if EXACT_APP_CALLS
static void issued(void *context, const struct api_work_data_capability *work) {
    const struct canvas_http *http = context;
    struct core_drawing *drawing = apple_canvas_enter(http->session);
    (void)drawing_wrap_ordinary(drawing, work->capability, work->target);
    apple_canvas_leave(http->session);
}
#endif

static enum verdict deliver(void *context, const struct data_capability *capability, struct api_reply reply) {
    const struct canvas_http *http = context;
    struct core_drawing *drawing = apple_canvas_enter(http->session);
    // Restore the issuing loader's stamp, even when a reply arrives after its view was replaced.
    struct drawing_capability door = {
        .value = {.kind = DRAWING_DOOR_ORDINARY, .ordinary = {*capability, http->stamp}}};
    enum verdict verdict = drawing_deliver(drawing, &door, reply);
    apple_canvas_leave(http->session);
    return verdict;
}

void apple_canvas_bind_http(apple_canvas_base *session, struct draw_stamp stamp) {
    struct loader_engine engine = {
        .context = BOX((struct canvas_http){session, stamp}),
        .take_cancelled = take_cancelled,
#if EXACT_APP_CALLS
        .issued = issued,
#endif
        .deliver = deliver,
    };
    loader_bind_engine(&session->engine.value.loader.state, engine);
}

void apple_canvas_kept_opened(apple_canvas_base *session) {
    struct core_drawing *drawing = apple_canvas_enter(session);
    drawing_committed_inputs(drawing);
    apple_canvas_leave(session);
}
#endif
