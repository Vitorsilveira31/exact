// apple/canvas/session.rs
#include "../base/flags.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "canvas-session.h"
#include "canvas-commands.h"
#include "draw-carrier.h"
#include "session-product.h"
#include "../core-engine/drawing.h"
#include "../base/host.h"
#include <stdio.h>

static struct row lower_row(struct core_drawing *engine, const struct canvas_drawing *drawing) {
    uint32_t node = drawing->identity.node;
    struct draw_box box = drawing->content;
    struct row row = {.meta = {node, drawing->identity.generation, box.x, box.y, box.width, box.height,
                               drawing->scale, drawing->reset}};
    struct slice error = {};
    const struct draw_failure *failure = drawing_draw_failure(engine, node);
    if (!failure) {
        if (canvas_commands_lower(drawing->list.lists, &row.commands, &error))
            return row;
        row.commands = (struct command_list){};
    } else {
        switch (failure->kind) {
        case DRAW_FAILURE_UNKNOWN_SURFACE:
            error = TEXT("the drawer is not registered");
            break;
        case DRAW_FAILURE_DRAWER:
            error = failure->drawer;
            break;
        case DRAW_FAILURE_UNAVAILABLE:
            error = failure->unavailable;
            break;
        case DRAW_FAILURE_FULL:
            error = TEXT("a full drawing queue cannot publish a row");
            break;
        }
    }
    struct slice_option surface = drawing_draw_surface(engine, node);
    row.error = format("{}: {}", surface.some ? surface.value : TEXT("Canvas"), error);
    fprintf(stderr, "%.*s\n", (int)row.error.length, row.error.at);
    return row;
}

static struct frame *take(struct session_drawing *drawing, struct core_drawing *engine, struct slice *error) {
    size_t *work = nullptr;
#if EXACT_CANVAS_MEASURE
    work = drawing->work.at;
#endif
    struct canvas_publication_option next = {};
    if (!draw_carrier_pump(drawing->worker, engine, work, error)
        || !drawing_take_canvas_revision(engine, &next, error) || !next.some)
        return nullptr;
    struct frame *frame = NEW(struct frame);
    frame->scene = next.value.scene;
    struct scene_header header = frame->scene.header;
    frame->drawing_only = !header.whole && drawing_only(engine);
    EACH (item, next.value.drawings) {
        struct row row = lower_row(engine, item);
#if EXACT_CANVAS_MEASURE
        work[2]++;
        work[3] += row.commands.count;
#endif
        PUSH(&frame->rows, row);
    }
    struct acknowledgement shown = {header.session, header.revision, header.generation};
    drawing->acknowledgement = (struct acknowledgement_canvas_acknowledgement_pair_option){
        true, {shown, next.value.acknowledgement}};
    return frame;
}

void *exact_canvas_take(void *raw) {
    HOST_CALL;
    apple_canvas_base *session = raw;
    struct core_drawing *engine = apple_canvas_enter(session);
    struct slice error = {};
    struct frame *frame = take(&session->canvas.value, engine, &error);
    apple_canvas_leave(session);
    if (error.length)
        session->error = error;
    return frame ? hold(frame) : nullptr;
}

const void *exact_canvas_scene(const void *raw, size_t *count, bool *drawing_only) {
    const struct frame *frame = raw;
    *count = frame->rows.count;
    *drawing_only = frame->drawing_only;
    return &frame->scene;
}

const struct command *exact_canvas_row(const void *raw, size_t index, struct row_info *meta, size_t *count) {
    const struct frame *frame = raw;
    const struct row *row = &frame->rows.at[index];
    *meta = row->meta;
    *count = row->commands.count;
    return row->commands.at;
}

const uint8_t *exact_canvas_row_error(const void *raw, size_t index, size_t *count) {
    const struct frame *frame = raw;
    struct slice error = frame->rows.at[index].error;
    *count = error.length;
    return (const uint8_t *)error.at;
}

void exact_canvas_free(void *raw) {
    HOST_CALL;
    if (raw)
        let_go(raw);
}

static bool refused(apple_canvas_base *session, struct slice why) {
    session->error = why;
    return false;
}

bool exact_canvas_settle(void *raw, const struct acknowledgement *shown, bool refused_by_host) {
    HOST_CALL;
    apple_canvas_base *session = raw;
    struct session_drawing *drawing = &session->canvas.value;
    if (!drawing->acknowledgement.some)
        return refused(session, TEXT("no Canvas publication awaits presentation"));
    struct acknowledgement_canvas_acknowledgement_pair *pair = &drawing->acknowledgement.value;
    if (pair->first.session != shown->session || pair->first.revision != shown->revision
        || pair->first.generation != shown->generation)
        return refused(session, TEXT("the Canvas acknowledgement names a different scene"));
    struct core_drawing *engine = apple_canvas_enter(session);
    enum verdict v = refused_by_host ? drawing_refuse_canvas(engine, &pair->second)
                                     : drawing_acknowledge_canvas(engine, &pair->second);
    apple_canvas_leave(session);
    if (v != VERDICT_ACCEPTED)
        return refused(session,
                       format("Canvas presentation {}; settle the current frame", session_verdict_debug(v)));
    drawing->acknowledgement = (struct acknowledgement_canvas_acknowledgement_pair_option){};
    return true;
}

bool exact_canvas_appearance(void *raw, bool dark) {
    HOST_CALL;
    apple_canvas_base *session = raw;
    struct core_drawing *engine = apple_canvas_enter(session);
    bool changed = drawing_set_platform_dark(engine, dark);
    apple_canvas_leave(session);
    return changed;
}

uint32_t exact_canvas_test_node(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    if (len > UINT32_MAX || (len && (!bytes || !valid_utf8((const char *)bytes, len))))
        return 0;
    struct slice text = {(const char *)bytes, (uint32_t)len};
    struct api_question q = {.kind = API_QUESTION_FIND, .find.test_id = slice_copy(text)};
    struct answered answer;
    enum verdict error;
    struct core_drawing *engine = apple_canvas_enter(raw);
    bool ok = drawing_sync(engine, q, &answer, &error);
    apple_canvas_leave(raw);
    return ok && answer.kind == ANSWERED_NODE && answer.node.some ? answer.node.value : 0;
}

#if EXACT_CANVAS_MEASURE
void exact_canvas_work(const void *raw, size_t *out) {
    const apple_canvas_base *session = raw;
    memcpy(out, session->canvas.value.work.at, 5 * sizeof *out);
}
#endif

// A drawing-only revision changes no node or side row. Its roots have already been presented.
static bool advance(struct snapshot_snapshot *scene, const struct scene_revision *r, struct slice *error) {
    const struct scene_header *h = &r->header, *held = &scene->header;
    if (h->schema != SCENE_SCHEMA)
        *error = format("schema {} is not {}; rebuild the host's readers", h->schema, (uint32_t)SCENE_SCHEMA);
    else if (!held->revision && !h->whole)
        *error = TEXT("a change before any whole snapshot; publish whole first");
    else if (held->revision && (h->session != held->session || h->generation != held->generation))
        *error = TEXT("another session or generation's revision; restart this consumer");
    else if ((!h->whole && h->base != held->revision) || h->revision <= held->revision)
        *error = format(
            "revision {} on base {} does not follow the held {}; publish against the last acknowledged",
            h->revision, h->base, held->revision);
    else if (h->whole || h->tables || h->roots != held->roots || r->children.count != h->roots
             || scene_revision_size(r) != sizeof *h + sizeof(uint32_t) * h->roots)
        *error = TEXT("a drawing-only publication changes the scene; apply its scene rows first");
    else {
        scene->header = *h;
        return true;
    }
    return false;
}

bool exact_canvas_apply_drawing(void *raw, void *snapshot, const void *revision) {
    HOST_CALL;
    (void)raw;
    struct snapshot_held *held = snapshot;
    struct slice error;
    if (advance(&held->scene, revision, &error))
        return true;
    held->error = format("{}; request a whole snapshot with Engine::refuse", error);
    return false;
}

uint32_t exact_canvas_backing_limit(uint64_t width, uint64_t height, uint64_t charged, uint64_t physical) {
    if (width > 65535 || height > 65535)
        return 1;
    uint64_t area = width * height;
    if (area > 67108864)
        return 2;
    uint64_t budget = physical / 4;
    return charged > budget || 8 * area > budget - charged ? 3 : 0;
}

#if EXACT_CANVAS_IMAGES
bool exact_canvas_waiting_on_mount(const void *raw) {
    HOST_CALL;
    const apple_canvas_base *session = raw;
    if (!session->engine.some)
        return false;
    struct core_drawing *engine = apple_canvas_enter((apple_canvas_base *)session);
    bool waiting = drawing_waiting_on_canvas_mount(engine);
    apple_canvas_leave((apple_canvas_base *)session);
    return waiting;
}

bool exact_canvas_image_sizes(void *raw, const void *snapshot, const struct natural_image_size *records,
                              size_t count, const uint8_t *arena, size_t bytes) {
    HOST_CALL;
    if (!count)
        return true;
    apple_canvas_base *session = raw;
    if (!snapshot || !records || (!arena && bytes) || count > UINT32_MAX || bytes > UINT32_MAX)
        return refused(session, TEXT("image sizes need the shown snapshot and their source arena"));
    const struct snapshot_held *held = snapshot;
    struct natural_image_size_list sizes = {(struct natural_image_size *)records, (uint32_t)count,
                                            (uint32_t)count};
    struct u8_list source = {(uint8_t *)arena, (uint32_t)bytes, (uint32_t)bytes};
    struct core_drawing *engine = apple_canvas_enter(session);
    enum verdict v = drawing_image_sizes(engine, &held->scene, sizes, source);
    apple_canvas_leave(session);
    if (v != VERDICT_ACCEPTED && v != VERDICT_IDLE && v != VERDICT_DROPPED)
        return refused(session, format("image size {}; report dimensions for the shown source",
                                       session_verdict_debug(v)));
    session->error = (struct slice){};
    return true;
}
#endif

bool exact_canvas_field_edit_queued(void *raw, uint32_t node, uint32_t generation) {
    HOST_CALL;
    return session_state_core_engine_core_engine_field_edit_queued(
        raw, (struct scene_target){0, node, generation});
}
#endif
