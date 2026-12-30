// sdui/host/src/runtime.rs, ffi.rs and sdui/wire/src/vocab.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "ledger.h"
#include "scene.h"
#include "../base/file.h"
#include "../base/json-reader.h"
#include "../../engine/number.h"

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

static int32_t project(ExactSduiHost *host, uint32_t id, struct sdui_widget *widget) {
    const struct sdui_scene *previous = sdui_last_scene(host, id);
    uint32_t old_slots = previous && previous->sandboxed ? previous->nodes.count : 0;
    uint32_t revision = sdui_next_revision(host->revision);
    struct sdui_scene *scene = NEW(struct sdui_scene);
    int32_t status = sdui_build_widget(host, widget->skeleton, widget->graph, id, revision, scene);
    if (status)
        return status;
    host->sandboxed_slots = host->sandboxed_slots - old_slots + scene->nodes.count;
    scene->skeleton_id = widget->skeleton_id;
    bool acknowledged = sdui_record_scene(host, id, scene);
    if (acknowledged && !widget->revision)
        sdui_bless(host, (struct u64_u64_pair){widget->message_id, widget->widget_hash});
    widget->revision = revision;
    return EXACT_SDUI_OK;
}

static void quarantine_fallback(ExactSduiHost *host, uint32_t id, struct slice summary) {
    struct sdui_scene *scene = NEW(struct sdui_scene);
    scene->arena_id = id;
    scene->sandboxed = true;
    sdui_record_scene(host, id, scene);
    sdui_arena(host, id, false)->event = (struct u8_list){};
    struct builder texts = {};
    put_byte(&texts, '[');
    json_put_string(&texts, summary);
    put_byte(&texts, ']');
    host->last_texts = bytes_of_text(built(&texts));
}

int32_t exact_sdui_mount_x3wd_widget(ExactSduiHost *host, uint32_t id, uint64_t message_id,
                                     uint64_t widget_hash, const uint8_t *frame_ptr, size_t frame_len,
                                     const uint8_t *fallback_ptr, size_t fallback_len) {
    HOST_CALL;
    struct slice fallback;
    if (!host || (frame_len && !frame_ptr) || !sdui_read_string(fallback_ptr, fallback_len, &fallback))
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_arena *arena = sdui_arena(host, id, false);
    if (arena && arena->remote)
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    const struct sdui_widget *previous = arena ? arena->widget : nullptr;
    struct u64_u64_pair key = {message_id, widget_hash};
    if (!sdui_begin_attempt(host, key)) {
        if (!previous)
            quarantine_fallback(host, id, fallback);
        return EXACT_SDUI_ERR_QUARANTINED;
    }
    struct sdui_frame frame = {};
    int32_t status = EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    if (frame_len <= UINT32_MAX) {
        struct u8_list bytes = {(uint8_t *)frame_ptr, (uint32_t)frame_len, (uint32_t)frame_len};
        status = sdui_decode(SDUI_SANDBOXED, bytes, &frame);
    }
    if (status) {
        sdui_quarantine(host, key);
        return status;
    }
    if (frame.kind != SDUI_SKELETON)
        return EXACT_SDUI_ERR_INVALID_DATA;

    // Build off to the side. An old widget remains interactive if the replacement is refused.
    struct sdui_skeleton *skeleton = BOX(frame.skeleton);
    struct sdui_graph *graph = NEW(struct sdui_graph);
    status = sdui_graph_build(skeleton->cells, skeleton->tables, skeleton->calcs, skeleton->series, graph);
    if (!status && previous && previous->message_id == message_id)
        status = sdui_migrate(graph, previous->graph);
    if (status) {
        sdui_quarantine(host, key);
        return status;
    }
    struct sdui_widget *widget = BOX((struct sdui_widget){
        .message_id = message_id,
        .widget_hash = widget_hash,
        .skeleton_id = frame.skeleton_id,
        .graph = graph,
        .skeleton = skeleton,
    });
    uint32_t before = host->revision;
    status = project(host, id, widget);
    if (status) {
        // A refused commit consumes its revision. Formula errors occur before that point.
        if (host->revision != before) {
            sdui_quarantine(host, key);
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
        }
        return status;
    }
    struct sdui_arena *mounted = sdui_arena(host, id, false);
    mounted->widget = widget;
    mounted->event = (struct u8_list){};
    return EXACT_SDUI_OK;
}

static int32_t commit(ExactSduiHost *host, uint32_t id, struct sdui_widget *widget, struct sdui_undo turn) {
    if (!turn.changed)
        return EXACT_SDUI_OK;
    int32_t status = project(host, id, widget);
    if (status)
        sdui_undo(widget->graph, turn);
    return status;
}

static int32_t set_cell(ExactSduiHost *host, uint32_t id, uint16_t cell, struct sdui_scalar value) {
    struct sdui_arena *arena = sdui_arena(host, id, false);
    if (!arena || !arena->widget)
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_graph *graph = arena->widget->graph;
    if (value.kind == SDUI_STR && value.str.length > SDUI_MAX_STRING_BYTES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    struct sdui_undo turn = {};
    int32_t status = sdui_stage_cell(graph, cell, value, &turn);
    return status ? status : commit(host, id, arena->widget, turn);
}

int32_t exact_sdui_widget_set_number_cell(ExactSduiHost *host, uint32_t id, uint16_t cell, double value) {
    HOST_CALL;
    return set_cell(host, id, cell, (struct sdui_scalar){.kind = SDUI_NUMBER, .number = value});
}

int32_t exact_sdui_widget_set_bool_cell(ExactSduiHost *host, uint32_t id, uint16_t cell, bool value) {
    HOST_CALL;
    return set_cell(host, id, cell, (struct sdui_scalar){.kind = SDUI_BOOL, .boolean = value});
}

int32_t exact_sdui_widget_set_string_cell(ExactSduiHost *host, uint32_t id, uint16_t cell, const uint8_t *ptr,
                                          size_t len) {
    HOST_CALL;
    struct slice value;
    if (!host || !sdui_read_string(ptr, len, &value))
        return EXACT_SDUI_ERR_INVALID_ARG;
    return set_cell(host, id, cell, (struct sdui_scalar){.kind = SDUI_STR, .str = value});
}

static int32_t event_bytes(const struct sdui_graph *graph, const struct sdui_action *action,
                           struct u8_list *out) {
    // X3WD admits up to sixteen unique event fields. Evaluate all before serialization.
    struct sdui_scalar values[16];
    if (action->fields.count > 16)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    for (uint32_t i = 0; i < action->fields.count; i++) {
        int32_t status = sdui_eval(graph, &action->fields.at[i].expr, &values[i]);
        if (status)
            return status;
    }
    struct builder json = {};
    put_byte(&json, '{');
    EACH (field, action->fields) {
        struct sdui_scalar value = values[field - action->fields.at];
        if (field != action->fields.at)
            put_byte(&json, ',');
        json_put_string(&json, field->key);
        put_byte(&json, ':');
        switch (value.kind) {
        case SDUI_NUMBER:
            if (isfinite(value.number))
                put_number(&json, value.number);
            else
                put(&json, TEXT("null"));
            break;
        case SDUI_BOOL:
            put(&json, value.boolean ? TEXT("true") : TEXT("false"));
            break;
        case SDUI_STR:
            if (value.str.length > SDUI_MAX_STRING_BYTES)
                return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
            json_put_string(&json, value.str);
            break;
        default:
            return EXACT_SDUI_ERR_INVALID_DATA;
        }
        if (json.length > SDUI_MAX_EVENT_PAYLOAD_BYTES)
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    }
    put_byte(&json, '}');
    struct slice name = action->action_name, payload = built(&json);
    if (name.length > UINT16_MAX || payload.length > SDUI_MAX_EVENT_PAYLOAD_BYTES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    uint16_t action_len = (uint16_t)name.length;
    uint32_t count = 6 + name.length + payload.length;
    uint8_t *bytes = allocate(count);
    memcpy(bytes, &action_len, 2);
    if (action_len)
        memcpy(bytes + 2, name.at, action_len);
    memcpy(bytes + 2 + action_len, &payload.length, 4);
    memcpy(bytes + 6 + action_len, payload.at, payload.length);
    *out = (struct u8_list){bytes, count, count};
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_widget_press_node(ExactSduiHost *host, uint32_t id, uint32_t node, bool gesture) {
    HOST_CALL;
    struct sdui_arena *arena = sdui_arena(host, id, false);
    if (!arena || !arena->widget)
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_widget *widget = arena->widget;
    if (node >= widget->skeleton->nodes.count)
        return EXACT_SDUI_ERR_INVALID_DATA;
    const struct sdui_action *action = &widget->skeleton->nodes.at[node].action;
    if (action->kind != SDUI_LOCAL)
        return EXACT_SDUI_OK;
    if (action->emit && !gesture)
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;

    struct sdui_undo turn = {};
    if (action->assignments.count) {
        int32_t status = sdui_stage_assignments(widget->graph, action->assignments, &turn);
        if (status)
            return status;
    }
    // Evaluate the payload against staged values and publish it only after the turn settles.
    struct u8_list bytes = {};
    if (action->emit) {
        int32_t status = event_bytes(widget->graph, action, &bytes);
        if (status) {
            if (turn.previous)
                sdui_undo(widget->graph, turn);
            return status;
        }
    }
    int32_t status = commit(host, id, widget, turn);
    if (!status && action->emit)
        arena->event = bytes;
    return status;
}

int32_t exact_sdui_widget_take_event(ExactSduiHost *host, uint32_t id, uint8_t *ptr, size_t cap,
                                     size_t *len) {
    HOST_CALL;
    if (!host || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_arena *arena = sdui_arena(host, id, false);
    *len = arena ? arena->event.count : 0;
    if (!*len)
        return EXACT_SDUI_OK;
    if (!ptr || *len > cap)
        return EXACT_SDUI_ERR_BUFFER_TOO_SMALL;
    memcpy(ptr, arena->event.at, *len);
    arena->event = (struct u8_list){};
    return EXACT_SDUI_OK;
}
#endif
