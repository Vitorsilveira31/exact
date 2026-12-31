// session/src/hosts/journal.rs: record journal entries and their Rust Debug digests
#include "session-host-internal.h"
#include "session-hosts.h"

static void debug_string(struct builder *out, struct slice text) {
    put_byte(out, '"');
    for (uint32_t i = 0; i < text.length; i++) {
        unsigned char c = (unsigned char)text.at[i];
        if (c == '"')
            put(out, TEXT("\\\""));
        else if (c == '\\')
            put(out, TEXT("\\\\"));
        else if (c == '\n')
            put(out, TEXT("\\n"));
        else if (c == '\r')
            put(out, TEXT("\\r"));
        else if (c == '\t')
            put(out, TEXT("\\t"));
        else if (c == 0)
            put(out, TEXT("\\0"));
        else if (c < 32 || c == 127)
            put_format(out, "\\u{{{:x}}}", (uint32_t)c);
        else
            put_byte(out, (char)c);
    }
    put_byte(out, '"');
}

static void debug_f64(struct builder *out, double value) {
    if (value == (double)(int64_t)value && fabs(value) < 1e16)
        put_format(out, "{:.1}", value);
    else
        put_format(out, "{}", value);
}

void debug_json_string(struct builder *out, const struct json *value) {
    if (value && value->kind == JSON_STRING)
        debug_string(out, value->string);
    else if (value)
        put(out, json_print(*value));
    else
        put(out, TEXT("\"\""));
}

struct slice record_name(struct json record) {
    if (record.kind == JSON_STRING)
        return record.string;
    if (record.kind == JSON_OBJECT && record.object.count == 1)
        return record.object.at[0].key;
    return (struct slice){};
}

static void debug_motion(struct builder *out, const struct json *motion) {
    if (!motion) {
        put(out, TEXT("Start"));
        return;
    }
    if (motion->kind == JSON_STRING) {
        put(out, motion->string);
        return;
    }
    if (motion->kind != JSON_OBJECT || motion->object.count != 1) {
        put(out, json_print(*motion));
        return;
    }
    struct slice key = motion->object.at[0].key;
    const struct json *value = &motion->object.at[0].value;
    put(out, key);
    put_byte(out, '(');
    double number = 0;
    if (json_is_f64(value, &number))
        debug_f64(out, number);
    else
        put(out, json_print(*value));
    put_byte(out, ')');
}

static struct slice record_variant_name(struct slice name) {
    struct { const char *snake, *variant; } names[] = {
        {"build", "Build"}, {"state", "State"}, {"style_trace", "StyleTrace"},
        {"open", "Open"}, {"open_live", "OpenLive"}, {"start_frames", "StartFrames"},
        {"stop_frames", "StopFrames"}, {"drag", "Drag"}, {"finish_drag", "FinishDrag"},
        {"press", "Press"}, {"type", "Type"}, {"back", "Back"}, {"scroll", "Scroll"},
        {"clock", "Clock"}, {"texts", "Texts"}, {"screenshot", "Screenshot"},
        {"enter", "Enter"}, {"has", "Has"}, {"url", "Url"}, {"requests", "Requests"},
        {"live_requests", "LiveRequests"}, {"cancelled", "Cancelled"}, {"reply", "Reply"},
        {"inspect", "Inspect"}, {"published_site", "PublishedSite"},
        {"select_node", "SelectNode"}, {"selected", "Selected"}, {"mounted", "Mounted"},
        {"mounted_at", "MountedAt"}, {"set_token", "SetToken"}, {"set_style", "SetStyle"},
        {"style", "Style"}, {"revisions", "Revisions"}, {"replay_drafts", "ReplayDrafts"},
        {"relaunch", "Relaunch"}, {"close", "Close"},
    };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (slice_is(name, names[i].snake))
            return slice_of(names[i].variant);
    return name;
}

struct slice record_debug(const struct json *record) {
    struct slice name = record_name(*record);
    struct slice variant = record_variant_name(name);
    struct builder out = {};
    put(&out, TEXT("Record("));
    put(&out, variant);
    if (slice_is(name, "open") || slice_is(name, "open_live") || slice_is(name, "press")
        || slice_is(name, "enter") || slice_is(name, "texts") || slice_is(name, "has")
        || slice_is(name, "inspect") || slice_is(name, "stop_frames")) {
        // Replace the opening parenthesis style for tuple variants.
        struct builder tuple = {};
        put(&tuple, variant);
        put_byte(&tuple, '(');
        struct json body = *record;
        const struct json *value = record->kind == JSON_OBJECT ? json_get(record, name) : nullptr;
        if (!value)
            value = &body;
        debug_json_string(&tuple, value);
        put_byte(&tuple, ')');
        out = (struct builder){};
        put_format(&out, "Record({})", built(&tuple));
        return built(&out);
    }
    if (slice_is(name, "type")) {
        const struct json *body = json_get(record, TEXT("type"));
        const struct json *test_id = body ? json_get(body, TEXT("test_id")) : nullptr;
        const struct json *text = body ? json_get(body, TEXT("text")) : nullptr;
        struct builder detail = {};
        put(&detail, TEXT("Type { test_id: "));
        debug_json_string(&detail, test_id);
        put(&detail, TEXT(", text: "));
        debug_json_string(&detail, text);
        put(&detail, TEXT(" }"));
        return format("Record({})", built(&detail));
    }
    if (slice_is(name, "clock")) {
        const struct json *body = json_get(record, TEXT("clock"));
        const struct json *by = body ? json_get(body, TEXT("by_ms")) : nullptr;
        struct builder detail = {};
        put(&detail, TEXT("Clock { by_ms: "));
        if (!by || by->kind == JSON_NULL) {
            put(&detail, TEXT("None"));
        } else {
            double number = 0;
            put(&detail, TEXT("Some("));
            if (json_is_f64(by, &number))
                debug_f64(&detail, number);
            else
                put(&detail, json_print(*by));
            put_byte(&detail, ')');
        }
        put(&detail, TEXT(" }"));
        return format("Record({})", built(&detail));
    }
    if (slice_is(name, "scroll")) {
        const struct json *body = json_get(record, TEXT("scroll"));
        const struct json *test_id = body ? json_get(body, TEXT("test_id")) : nullptr;
        const struct json *motion = body ? json_get(body, TEXT("motion")) : nullptr;
        struct builder detail = {};
        put(&detail, TEXT("Scroll { test_id: "));
        debug_json_string(&detail, test_id);
        put(&detail, TEXT(", motion: "));
        debug_motion(&detail, motion);
        put(&detail, TEXT(" }"));
        return format("Record({})", built(&detail));
    }
    if (slice_is(name, "set_token")) {
        const struct json *body = json_get(record, TEXT("set_token"));
        const struct json *token = body ? json_get(body, TEXT("name")) : nullptr;
        const struct json *value = body ? json_get(body, TEXT("value")) : nullptr;
        const struct json *range = body ? json_get(body, TEXT("range")) : nullptr;
        struct builder detail = {};
        put(&detail, TEXT("SetToken { name: "));
        debug_json_string(&detail, token);
        put(&detail, TEXT(", value: "));
        debug_json_string(&detail, value);
        put(&detail, TEXT(", range: "));
        if (!range || range->kind == JSON_NULL) {
            put(&detail, TEXT("None"));
        } else {
            const struct json *bounds = json_get(range, TEXT("bounds"));
            const struct json *step = json_get(range, TEXT("step"));
            put(&detail, TEXT("Some(DialRange { bounds: "));
            debug_json_string(&detail, bounds);
            put(&detail, TEXT(", step: "));
            if (step && step->kind != JSON_NULL) {
                put(&detail, TEXT("Some("));
                debug_json_string(&detail, step);
                put_byte(&detail, ')');
            } else {
                put(&detail, TEXT("None"));
            }
            put(&detail, TEXT(" })"));
        }
        put(&detail, TEXT(" }"));
        return format("Record({})", built(&detail));
    }
    if (slice_is(name, "set_style")) {
        const struct json *body = json_get(record, TEXT("set_style"));
        const struct json *test_id = body ? json_get(body, TEXT("test_id")) : nullptr;
        const struct json *property = body ? json_get(body, TEXT("property")) : nullptr;
        const struct json *value = body ? json_get(body, TEXT("value")) : nullptr;
        struct builder detail = {};
        put(&detail, TEXT("SetStyle { test_id: "));
        debug_json_string(&detail, test_id);
        put(&detail, TEXT(", property: "));
        debug_json_string(&detail, property);
        put(&detail, TEXT(", value: "));
        if (value && value->kind == JSON_STRING) {
            put(&detail, TEXT("Set("));
            debug_json_string(&detail, value);
            put_byte(&detail, ')');
        } else if (value && value->kind == JSON_OBJECT) {
            if (json_get(value, TEXT("remove"))) {
                put(&detail, TEXT("Remove"));
            } else if (json_get(value, TEXT("Remove"))) {
                put(&detail, TEXT("Remove"));
            } else {
                put(&detail, TEXT("Set("));
                debug_json_string(&detail, json_get(value, TEXT("set")));
                put_byte(&detail, ')');
            }
        } else {
            put(&detail, TEXT("Remove"));
        }
        put(&detail, TEXT(" }"));
        return format("Record({})", built(&detail));
    }
    // Unit variants and any remaining record use the variant name alone.
    return format("Record({})", variant);
}

// ---- JSON helpers ---------------------------------------------------------------

struct slice debug_vec_ints(const struct json *values) {
    struct builder out = {};
    put_byte(&out, '[');
    if (values && values->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < values->array.count; i++) {
            if (i)
                put(&out, TEXT(", "));
            const struct json *item = &values->array.at[i];
            if (item->kind == JSON_UNSIGNED)
                put_format(&out, "{}", item->whole);
            else if (item->kind == JSON_SIGNED)
                put_format(&out, "{}", item->negative);
            else
                put(&out, json_print(*item));
        }
    put_byte(&out, ']');
    return built(&out);
}

struct slice debug_texts(const struct json *values) {
    struct builder out = {};
    put_byte(&out, '[');
    if (values && values->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < values->array.count; i++) {
            if (i)
                put(&out, TEXT(", "));
            debug_json_string(&out, &values->array.at[i]);
        }
    put_byte(&out, ']');
    return built(&out);
}

