// session/api/src/lib.rs, engine/api/src/lib.rs and model/src/protocol.rs JSON records
#include "session-wire.h"
#include "../model/verdict.h"

static bool missing(struct slice *error, struct slice field) {
    *error = format("missing field `{}`", field);
    return false;
}

static bool member_u64_of(const struct json *object, struct slice key, uint64_t *out,
                          struct slice *error) {
    const struct json *value = json_get(object, key);
    if (!value)
        return missing(error, key);
    if (value->kind == JSON_UNSIGNED) {
        *out = value->whole;
        return true;
    }
    if (value->kind == JSON_SIGNED && value->negative >= 0) {
        *out = (uint64_t)value->negative;
        return true;
    }
    *error = format("invalid type for field `{}`", key);
    return false;
}

static bool member_u32_of(const struct json *object, struct slice key, uint32_t *out,
                          struct slice *error) {
    uint64_t value = 0;
    if (!member_u64_of(object, key, &value, error))
        return false;
    if (value > UINT32_MAX) {
        *error = format("field `{}` is out of range", key);
        return false;
    }
    *out = (uint32_t)value;
    return true;
}

static bool member_text_of(const struct json *object, struct slice key, struct slice *out,
                           struct slice *error) {
    const struct json *value = json_get(object, key);
    if (!value)
        return missing(error, key);
    if (value->kind != JSON_STRING) {
        *error = format("invalid type for field `{}`", key);
        return false;
    }
    *out = value->string;
    return true;
}

static bool member_f64_of(const struct json *object, struct slice key, double *out,
                          struct slice *error) {
    const struct json *value = json_get(object, key);
    if (!value)
        return missing(error, key);
    if (!json_is_f64(value, out)) {
        *error = format("invalid type for field `{}`", key);
        return false;
    }
    return true;
}

static bool member_f32_of(const struct json *object, struct slice key, float *out,
                          struct slice *error) {
    double value = 0;
    if (!member_f64_of(object, key, &value, error))
        return false;
    *out = (float)value;
    return true;
}

struct slice_list_option session_json_texts_option(const struct json *value) {
    if (!value || value->kind != JSON_ARRAY)
        return (struct slice_list_option){};
    struct slice_list out = {};
    EACH (item, value->array)
        if (item->kind == JSON_STRING)
            PUSH(&out, item->string);
    return (struct slice_list_option){true, out};
}

struct json session_json_capability(struct capability_info info) {
    struct json kind;
    if (info.kind.kind == PROTOCOL_KIND_DURABLE)
        kind = json_text(info.kind.durable == RECOVERY_IDEMPOTENT ? TEXT("Idempotent")
                                                                 : TEXT("Unknown"));
    else if (info.kind.kind == PROTOCOL_KIND_SUBSCRIPTION)
        kind = json_text(TEXT("Subscription"));
    else
        kind = json_text(TEXT("OneShot"));
    if (info.kind.kind == PROTOCOL_KIND_DURABLE)
        kind = OBJECT({TEXT("Durable"), kind});
    return OBJECT({TEXT("ticket"), json_u64(info.ticket)},
                  {TEXT("session"), json_u64(info.session)},
                  {TEXT("generation"), json_u64(info.generation)},
                  {TEXT("owner"), json_u64(info.owner)}, {TEXT("kind"), kind});
}

bool session_json_capability_read(const struct json *value, struct capability_info *out,
                                  struct slice *error) {
    if (!value || value->kind != JSON_OBJECT) {
        *error = TEXT("invalid capability");
        return false;
    }
    struct capability_info info = {};
    if (!member_u64_of(value, TEXT("ticket"), &info.ticket, error)
        || !member_u64_of(value, TEXT("session"), &info.session, error)
        || !member_u64_of(value, TEXT("generation"), &info.generation, error)
        || !member_u64_of(value, TEXT("owner"), &info.owner, error))
        return false;
    const struct json *kind = json_get(value, TEXT("kind"));
    if (!kind) {
        *error = TEXT("missing field `kind`");
        return false;
    }
    if (kind->kind == JSON_STRING) {
        if (slice_is(kind->string, "OneShot"))
            info.kind = (struct protocol_kind){.kind = PROTOCOL_KIND_ONE_SHOT};
        else if (slice_is(kind->string, "Subscription"))
            info.kind = (struct protocol_kind){.kind = PROTOCOL_KIND_SUBSCRIPTION};
        else {
            *error = TEXT("unknown capability kind");
            return false;
        }
    } else if (kind->kind == JSON_OBJECT) {
        const struct json *durable = json_get(kind, TEXT("Durable"));
        if (!durable || durable->kind != JSON_STRING) {
            *error = TEXT("unknown capability kind");
            return false;
        }
        info.kind.kind = PROTOCOL_KIND_DURABLE;
        info.kind.durable = slice_is(durable->string, "Idempotent") ? RECOVERY_IDEMPOTENT : RECOVERY_UNKNOWN;
    } else {
        *error = TEXT("invalid capability kind");
        return false;
    }
    *out = info;
    return true;
}

const char *session_verdict_name(enum verdict verdict) {
    switch (verdict) {
    case VERDICT_ACCEPTED: return "Accepted";
    case VERDICT_QUEUED: return "Queued";
    case VERDICT_IDLE: return "Idle";
    case VERDICT_DELAYED: return "Delayed";
    case VERDICT_DROPPED: return "Dropped";
    case VERDICT_WRONG_SESSION: return "WrongSession";
    case VERDICT_STALE_GENERATION: return "StaleGeneration";
    case VERDICT_SUSPENDED: return "Suspended";
    case VERDICT_OWNER_GONE: return "OwnerGone";
    case VERDICT_OWNER_PAUSED: return "OwnerPaused";
    case VERDICT_OWNER_INACTIVE: return "OwnerInactive";
    case VERDICT_UNKNOWN_CAPABILITY: return "UnknownCapability";
    case VERDICT_CONSUMED: return "Consumed";
    case VERDICT_OUT_OF_ORDER: return "OutOfOrder";
    case VERDICT_CANCELLED: return "Cancelled";
    case VERDICT_COMMIT_REFUSED: return "CommitRefused";
    case VERDICT_APP_REFUSED: return "AppRefused";
    case VERDICT_ENDED: return "Ended";
    case VERDICT_NOT_ENDED: return "NotEnded";
    case VERDICT_INVALID_OWNER: return "InvalidOwner";
    case VERDICT_QUEUE_FULL: return "QueueFull";
    case VERDICT_REPLY_REFUSED: return "ReplyRefused";
    }
    return "Ended";
}

struct json session_json_verdict(enum verdict verdict) {
    return json_text(slice_of(session_verdict_name(verdict)));
}

bool session_verdict_read(struct slice name, enum verdict *out) {
    EACH (v, VERDICT_ALL)
        if (slice_is(name, session_verdict_name(*v))) {
            *out = *v;
            return true;
        }
    return false;
}

struct json session_json_bytes(struct u8_list bytes) {
    struct json_list out = {};
    EACH (byte, bytes)
        PUSH(&out, json_u64(*byte));
    return json_array(out);
}

static struct json headers_json(struct slice_slice_pair_list headers) {
    struct json_list out = {};
    EACH (header, headers)
        PUSH(&out, JSON_LIST(json_text(header->first), json_text(header->second)));
    return json_array(out);
}

struct json session_json_work(struct session_seen seen) {
    return OBJECT({TEXT("capability"), session_json_capability(seen.capability)},
                  {TEXT("target"), json_text(seen.target)},
                  {TEXT("method"), json_text(seen.method)}, {TEXT("url"), json_text(seen.url)},
                  {TEXT("headers"), headers_json(seen.headers)},
                  {TEXT("body"), session_json_bytes(seen.body)},
                  {TEXT("forced"), json_bool(seen.forced)},
                  {TEXT("cacheable"), json_bool(seen.cacheable)});
}

struct json session_json_measure(struct slice text) {
    return json_text(text);
}

static bool scroll_motion_read(const struct json *value, struct scroll_motion *out,
                               struct slice *error) {
    if (!value) {
        *error = TEXT("missing field `motion`");
        return false;
    }
    if (value->kind == JSON_STRING) {
        if (slice_is(value->string, "Start"))
            *out = (struct scroll_motion){.kind = SCROLL_MOTION_START};
        else if (slice_is(value->string, "End"))
            *out = (struct scroll_motion){.kind = SCROLL_MOTION_END};
        else {
            *error = TEXT("unknown scroll motion");
            return false;
        }
        return true;
    }
    if (value->kind != JSON_OBJECT) {
        *error = TEXT("invalid scroll motion");
        return false;
    }
    const struct json *by = json_get(value, TEXT("By"));
    const struct json *offset = json_get(value, TEXT("Offset"));
    double number = 0;
    if (by) {
        if (!json_is_f64(by, &number)) {
            *error = TEXT("invalid scroll motion");
            return false;
        }
        *out = (struct scroll_motion){.kind = SCROLL_MOTION_BY, .by = number};
        return true;
    }
    if (offset) {
        if (!json_is_f64(offset, &number)) {
            *error = TEXT("invalid scroll motion");
            return false;
        }
        *out = (struct scroll_motion){.kind = SCROLL_MOTION_OFFSET, .offset = number};
        return true;
    }
    *error = TEXT("unknown scroll motion");
    return false;
}

static struct json scroll_motion_json(struct scroll_motion motion) {
    switch (motion.kind) {
    case SCROLL_MOTION_START: return json_text(TEXT("Start"));
    case SCROLL_MOTION_END: return json_text(TEXT("End"));
    case SCROLL_MOTION_BY: return OBJECT({TEXT("By"), json_f64(motion.by)});
    case SCROLL_MOTION_OFFSET: return OBJECT({TEXT("Offset"), json_f64(motion.offset)});
    }
    return json_text(TEXT("Start"));
}

static bool event_read(const struct json *value, struct api_event *out, struct slice *error);

static bool scroll_position_read(const struct json *value, struct api_scroll_position_option *out,
                                 struct slice *error) {
    *out = (struct api_scroll_position_option){};
    if (!value || value->kind == JSON_NULL)
        return true;
    if (value->kind != JSON_OBJECT) {
        *error = TEXT("invalid scroll position");
        return false;
    }
    struct api_scroll_position position = {};
    if (!member_f64_of(value, TEXT("offset"), &position.offset, error)
        || !member_f64_of(value, TEXT("maximum"), &position.maximum, error))
        return false;
    *out = (struct api_scroll_position_option){true, position};
    return true;
}

static struct json scroll_position_json(struct api_scroll_position_option option) {
    if (!option.some)
        return json_null();
    return OBJECT({TEXT("offset"), json_f64(option.value.offset)},
                  {TEXT("maximum"), json_f64(option.value.maximum)});
}

static bool mouse_release_read(const struct json *value, struct mouse_release *out,
                               struct slice *error) {
    if (!value || value->kind != JSON_OBJECT) {
        *error = TEXT("invalid mouse release");
        return false;
    }
    const struct json *client = json_get(value, TEXT("client"));
    double x = 0, y = 0;
    if (!client || client->kind != JSON_ARRAY || client->array.count != 2
        || !json_is_f64(&client->array.at[0], &x) || !json_is_f64(&client->array.at[1], &y)) {
        *error = TEXT("invalid mouse release client");
        return false;
    }
    out->client.at[0] = (float)x;
    out->client.at[1] = (float)y;
    const struct json *border = json_get(value, TEXT("border"));
    out->border = (struct f32_x2_option){};
    if (border && border->kind != JSON_NULL) {
        if (border->kind != JSON_ARRAY || border->array.count != 2) {
            *error = TEXT("invalid mouse release border");
            return false;
        }
        double bx = 0, by = 0;
        if (!json_is_f64(&border->array.at[0], &bx) || !json_is_f64(&border->array.at[1], &by)) {
            *error = TEXT("invalid mouse release border");
            return false;
        }
        out->border = (struct f32_x2_option){true, {{(float)bx, (float)by}}};
    }
    uint64_t modifiers = 0, detail = 0;
    if (!member_u64_of(value, TEXT("modifiers"), &modifiers, error)
        || !member_u64_of(value, TEXT("detail"), &detail, error))
        return false;
    out->modifiers = (uint8_t)modifiers;
    out->detail = (uint32_t)detail;
    return true;
}

static bool event_read(const struct json *value, struct api_event *out, struct slice *error) {
    *out = (struct api_event){};
    if (!value) {
        *error = TEXT("missing event");
        return false;
    }
    if (value->kind == JSON_STRING) {
        if (slice_is(value->string, "Back")) {
            *out = (struct api_event){.kind = API_EVENT_BACK};
            return true;
        }
        *error = format("unknown variant `{}`", value->string);
        return false;
    }
    if (value->kind != JSON_OBJECT || value->object.count != 1) {
        *error = TEXT("invalid event");
        return false;
    }
    struct slice name = value->object.at[0].key;
    const struct json *body = &value->object.at[0].value;
    if (slice_is(name, "Press")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Press"));
        out->kind = API_EVENT_PRESS;
        return member_u32_of(body, TEXT("node"), &out->press.node, error);
    }
    if (slice_is(name, "Text")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Text"));
        out->kind = API_EVENT_TEXT;
        return member_u32_of(body, TEXT("node"), &out->text.node, error)
               && member_text_of(body, TEXT("text"), &out->text.text, error);
    }
    if (slice_is(name, "DismissModal")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("DismissModal"));
        out->kind = API_EVENT_DISMISS_MODAL;
        return member_u64_of(body, TEXT("modal_root_visit"), &out->dismiss_modal.modal_root_visit, error);
    }
    if (slice_is(name, "Scroll")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Scroll"));
        out->kind = API_EVENT_SCROLL;
        if (!member_u32_of(body, TEXT("node"), &out->scroll.node, error))
            return false;
        if (!scroll_motion_read(json_get(body, TEXT("motion")), &out->scroll.motion, error))
            return false;
        return scroll_position_read(json_get(body, TEXT("position")), &out->scroll.position, error);
    }
    if (slice_is(name, "Clock")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Clock"));
        out->kind = API_EVENT_CLOCK;
        const struct json *by = json_get(body, TEXT("by_ms"));
        out->clock.by_ms = (struct f64_option){};
        if (by && by->kind != JSON_NULL) {
            double ms = 0;
            if (!json_is_f64(by, &ms)) {
                *error = TEXT("invalid field `by_ms`");
                return false;
            }
            out->clock.by_ms = (struct f64_option){true, ms};
        }
        return true;
    }
    if (slice_is(name, "Enter")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Enter"));
        out->kind = API_EVENT_ENTER;
        return member_u32_of(body, TEXT("node"), &out->enter.node, error);
    }
    if (slice_is(name, "ContextMenu")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("ContextMenu"));
        out->kind = API_EVENT_CONTEXT_MENU;
        return member_u32_of(body, TEXT("node"), &out->context_menu.node, error);
    }
    if (slice_is(name, "KeyboardHeight")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("KeyboardHeight"));
        out->kind = API_EVENT_KEYBOARD_HEIGHT;
        const struct json *points = json_get(body, TEXT("points"));
        out->keyboard_height.points = (struct f32_option){};
        if (points && points->kind != JSON_NULL) {
            double number = 0;
            if (!json_is_f64(points, &number)) {
                *error = TEXT("invalid field `points`");
                return false;
            }
            out->keyboard_height.points = (struct f32_option){true, (float)number};
        }
        return true;
    }
    if (slice_is(name, "Paste")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Paste"));
        out->kind = API_EVENT_PASTE;
        return member_u32_of(body, TEXT("node"), &out->paste.node, error)
               && member_text_of(body, TEXT("text"), &out->paste.text, error);
    }
#if !EXACT_CORE_PRODUCT
    if (slice_is(name, "Key")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Key"));
        out->kind = API_EVENT_KEY;
        return member_u32_of(body, TEXT("node"), &out->key.node, error)
               && member_text_of(body, TEXT("key"), &out->key.key, error);
    }
    if (slice_is(name, "Reveal")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Reveal"));
        out->kind = API_EVENT_REVEAL;
        return member_u32_of(body, TEXT("node"), &out->reveal.node, error);
    }
#endif
    if (slice_is(name, "Pick")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Pick"));
        out->kind = API_EVENT_PICK;
        if (!member_u32_of(body, TEXT("node"), &out->pick.node, error))
            return false;
        const struct json *wire = json_get(body, TEXT("wire"));
        out->pick.wire = (struct slice_option){};
        if (wire && wire->kind != JSON_NULL) {
            if (wire->kind != JSON_STRING) {
                *error = TEXT("invalid field `wire`");
                return false;
            }
            out->pick.wire = (struct slice_option){true, wire->string};
        }
        return true;
    }
    if (slice_is(name, "MousePress")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("MousePress"));
        out->kind = API_EVENT_MOUSE_PRESS;
        return member_u32_of(body, TEXT("node"), &out->mouse_press.node, error)
               && mouse_release_read(json_get(body, TEXT("release")), &out->mouse_press.release, error);
    }
    if (slice_is(name, "Shown")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Shown"));
        out->kind = API_EVENT_SHOWN;
        if (!member_u64_of(body, TEXT("revision"), &out->shown.revision, error)
            || !member_u32_of(body, TEXT("generation"), &out->shown.generation, error))
            return false;
        struct api_event *inner = NEW(struct api_event);
        if (!event_read(json_get(body, TEXT("input")), inner, error))
            return false;
        out->shown.input = inner;
        return true;
    }
    *error = format("unknown variant `{}`", name);
    return false;
}

bool session_json_event_read(const struct json *value, struct api_event *out, struct slice *error) {
    return event_read(value, out, error);
}

static struct json event_json(const struct api_event *event) {
    switch (event->kind) {
    case API_EVENT_PRESS:
        return OBJECT({TEXT("Press"), OBJECT({TEXT("node"), json_u64(event->press.node)})});
    case API_EVENT_TEXT:
        return OBJECT({TEXT("Text"), OBJECT({TEXT("node"), json_u64(event->text.node)},
                                            {TEXT("text"), json_text(event->text.text)})});
    case API_EVENT_BACK:
        return json_text(TEXT("Back"));
    case API_EVENT_DISMISS_MODAL:
        return OBJECT({TEXT("DismissModal"),
                       OBJECT({TEXT("modal_root_visit"),
                               json_u64(event->dismiss_modal.modal_root_visit)})});
    case API_EVENT_SCROLL:
        return OBJECT({TEXT("Scroll"),
                       OBJECT({TEXT("node"), json_u64(event->scroll.node)},
                              {TEXT("motion"), scroll_motion_json(event->scroll.motion)},
                              {TEXT("position"), scroll_position_json(event->scroll.position)})});
    case API_EVENT_CLOCK:
        return OBJECT({TEXT("Clock"),
                       OBJECT({TEXT("by_ms"), event->clock.by_ms.some
                                                  ? json_f64(event->clock.by_ms.value)
                                                  : json_null()})});
    case API_EVENT_ENTER:
        return OBJECT({TEXT("Enter"), OBJECT({TEXT("node"), json_u64(event->enter.node)})});
    case API_EVENT_CONTEXT_MENU:
        return OBJECT({TEXT("ContextMenu"),
                       OBJECT({TEXT("node"), json_u64(event->context_menu.node)})});
    case API_EVENT_KEYBOARD_HEIGHT:
        return OBJECT({TEXT("KeyboardHeight"),
                       OBJECT({TEXT("points"),
                               event->keyboard_height.points.some
                                   ? json_f64(event->keyboard_height.points.value)
                                   : json_null()})});
    case API_EVENT_PASTE:
        return OBJECT({TEXT("Paste"), OBJECT({TEXT("node"), json_u64(event->paste.node)},
                                             {TEXT("text"), json_text(event->paste.text)})});
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY:
        return OBJECT({TEXT("Key"), OBJECT({TEXT("node"), json_u64(event->key.node)},
                                           {TEXT("key"), json_text(event->key.key)})});
    case API_EVENT_REVEAL:
        return OBJECT({TEXT("Reveal"), OBJECT({TEXT("node"), json_u64(event->reveal.node)})});
#endif
    case API_EVENT_PICK:
        return OBJECT({TEXT("Pick"),
                       OBJECT({TEXT("node"), json_u64(event->pick.node)},
                              {TEXT("wire"), event->pick.wire.some
                                                 ? json_text(event->pick.wire.value)
                                                 : json_null()})});
    case API_EVENT_SHOWN:
        return OBJECT({TEXT("Shown"),
                       OBJECT({TEXT("revision"), json_u64(event->shown.revision)},
                              {TEXT("generation"), json_u64(event->shown.generation)},
                              {TEXT("input"), event->shown.input ? event_json(event->shown.input)
                                                                 : json_null()})});
    case API_EVENT_MOUSE_PRESS: {
        const struct mouse_release *release = &event->mouse_press.release;
        struct json border = release->border.some
                                 ? JSON_LIST(json_f64(release->border.value.at[0]),
                                             json_f64(release->border.value.at[1]))
                                 : json_null();
        return OBJECT({TEXT("MousePress"),
                       OBJECT({TEXT("node"), json_u64(event->mouse_press.node)},
                              {TEXT("release"),
                               OBJECT({TEXT("client"),
                                       JSON_LIST(json_f64(release->client.at[0]),
                                                 json_f64(release->client.at[1]))},
                                      {TEXT("border"), border},
                                      {TEXT("modifiers"), json_u64(release->modifiers)},
                                      {TEXT("detail"), json_u64(release->detail)})})});
    }
    default:
        return json_null();
    }
}

struct json session_json_event(const struct api_event *event) {
    return event_json(event);
}

bool session_json_question_read(const struct json *value, struct api_question *out,
                                struct slice *error) {
    *out = (struct api_question){};
    if (!value) {
        *error = TEXT("missing question");
        return false;
    }
    if (value->kind == JSON_STRING) {
        if (slice_is(value->string, "Sources")) {
            out->kind = API_QUESTION_SOURCES;
            return true;
        }
        if (slice_is(value->string, "Wakelock")) {
            out->kind = API_QUESTION_WAKELOCK;
            return true;
        }
        *error = format("unknown variant `{}`", value->string);
        return false;
    }
    if (value->kind != JSON_OBJECT || value->object.count != 1) {
        *error = TEXT("invalid question");
        return false;
    }
    struct slice name = value->object.at[0].key;
    const struct json *body = &value->object.at[0].value;
    if (slice_is(name, "Find")) {
        out->kind = API_QUESTION_FIND;
        return member_text_of(body, TEXT("test_id"), &out->find.test_id, error);
    }
    if (slice_is(name, "Text")) {
        out->kind = API_QUESTION_TEXT;
        return member_u32_of(body, TEXT("node"), &out->text.node, error);
    }
    if (slice_is(name, "Site")) {
        out->kind = API_QUESTION_SITE;
        return member_u32_of(body, TEXT("node"), &out->site.node, error);
    }
    if (slice_is(name, "SetToken")) {
        out->kind = API_QUESTION_SET_TOKEN;
        return member_text_of(body, TEXT("name"), &out->set_token.name, error)
               && member_text_of(body, TEXT("value"), &out->set_token.value, error);
    }
    if (slice_is(name, "Disabled")) {
        out->kind = API_QUESTION_DISABLED;
        return member_text_of(body, TEXT("test_id"), &out->disabled.test_id, error);
    }
    *error = format("unknown variant `{}`", name);
    return false;
}

static struct json result_ok(struct json value) {
    return OBJECT({TEXT("Ok"), value});
}

static struct json result_err(struct json value) {
    return OBJECT({TEXT("Err"), value});
}

static struct json source_json(struct protocol_source source) {
    return OBJECT({TEXT("file"), json_u64(source.file)}, {TEXT("start"), json_u64(source.start)},
                  {TEXT("end"), json_u64(source.end)});
}

struct json session_json_site(const struct api_site *site) {
    struct json out = json_object();
    if (site->declaration.some)
        json_set(&out, TEXT("declaration"), json_u64(site->declaration.value));
    json_set(&out, TEXT("source"), source_json(site->source));
    struct json_list tokens = {};
    EACH (token, site->tokens)
        PUSH(&tokens, JSON_LIST(json_text(token->first), json_text(token->second)));
    json_set(&out, TEXT("tokens"), json_array(tokens));
    if (site->contract_revision.some)
        json_set(&out, TEXT("contract_revision"), json_text(site->contract_revision.value));
    if (site->instance.some) {
        struct json instance = json_object();
        json_set(&instance, TEXT("use_id"), json_u64(site->instance.value.use_id));
        json_set(&instance, TEXT("source"), source_json(site->instance.value.source));
        if (site->instance.value.file.some)
            json_set(&instance, TEXT("file"), json_text(site->instance.value.file.value));
        json_set(&out, TEXT("instance"), instance);
    }
#if !EXACT_CORE_PRODUCT
    if (site->header.some) {
        struct json header;
        if (site->header.value.ok)
            header = result_ok(json_null());
        else
            header = result_err(JSON_LIST(json_u64(site->header.value.error.first),
                                          json_text(site->header.value.error.second)));
        json_set(&out, TEXT("header"), header);
    }
    if (site->presenter.some) {
        struct json presenter;
        switch (site->presenter.value.kind) {
        case PRESENTER_LABELS:
            presenter = OBJECT({TEXT("Labels"),
                                OBJECT({TEXT("count"), json_u64(site->presenter.value.labels.count)},
                                       {TEXT("accessibility"),
                                        json_bool(site->presenter.value.labels.accessibility)})});
            break;
        case PRESENTER_NAVIGATION_BAR:
            presenter = OBJECT({TEXT("NavigationBar"),
                                OBJECT({TEXT("accessibility"),
                                        json_bool(site->presenter.value.navigation_bar.accessibility)})});
            break;
        case PRESENTER_CONTENT:
            presenter = json_text(TEXT("Content"));
            break;
        case PRESENTER_UNMOUNTED:
            presenter = json_text(TEXT("Unmounted"));
            break;
        }
        json_set(&out, TEXT("presenter"), presenter);
    }
#endif
    return out;
}

struct json session_json_answered(const struct answered *answer) {
    switch (answer->kind) {
    case ANSWERED_NODE:
        return OBJECT({TEXT("Node"), answer->node.some ? json_u64(answer->node.value) : json_null()});
    case ANSWERED_TEXTS:
        return OBJECT({TEXT("Texts"), json_texts(answer->texts)});
    case ANSWERED_SITE:
        return OBJECT({TEXT("Site"), session_json_site(&answer->site)});
    case ANSWERED_WAKELOCK:
        return OBJECT({TEXT("Wakelock"),
                       OBJECT({TEXT("incarnation"), json_u64(answer->wakelock.incarnation)},
                              {TEXT("revision"), json_u64(answer->wakelock.revision)},
                              {TEXT("held"), json_bool(answer->wakelock.held)})});
    case ANSWERED_DISABLED:
        return OBJECT({TEXT("Disabled"),
                       answer->disabled.some ? json_bool(answer->disabled.value) : json_null()});
    }
    return json_null();
}

static bool bytes_read(const struct json *value, struct u8_list *out, struct slice *error) {
    *out = (struct u8_list){};
    if (!value || value->kind != JSON_ARRAY) {
        *error = TEXT("invalid byte list");
        return false;
    }
    EACH (item, value->array) {
        if (item->kind != JSON_UNSIGNED || item->whole > 255) {
            *error = TEXT("invalid byte");
            return false;
        }
        PUSH(out, (uint8_t)item->whole);
    }
    return true;
}

static bool headers_read(const struct json *value, struct slice_slice_pair_list *out,
                         struct slice *error) {
    *out = (struct slice_slice_pair_list){};
    if (!value || value->kind != JSON_ARRAY)
        return true;
    EACH (item, value->array) {
        if (item->kind != JSON_ARRAY || item->array.count != 2
            || item->array.at[0].kind != JSON_STRING || item->array.at[1].kind != JSON_STRING)
            return missing(error, TEXT("headers"));
        PUSH(out, ((struct slice_slice_pair){item->array.at[0].string, item->array.at[1].string}));
    }
    return true;
}

static bool failure_kind_read(struct slice name, enum api_failure_kind *out) {
    static const struct {
        const char *name;
        enum api_failure_kind kind;
    } KINDS[] = {
        {"Network", API_FAILURE_KIND_NETWORK}, {"Timeout", API_FAILURE_KIND_TIMEOUT},
        {"Refused", API_FAILURE_KIND_REFUSED}, {"Status", API_FAILURE_KIND_STATUS},
        {"Decode", API_FAILURE_KIND_DECODE},
    };
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++)
        if (slice_is(name, KINDS[i].name)) {
            *out = KINDS[i].kind;
            return true;
        }
    return false;
}

static bool call_failure_kind_read(struct slice name, enum api_call_failure_kind *out) {
    static const struct {
        const char *name;
        enum api_call_failure_kind kind;
    } KINDS[] = {
        {"UnknownSource", API_CALL_FAILURE_KIND_UNKNOWN_SOURCE},
        {"BadArguments", API_CALL_FAILURE_KIND_BAD_ARGUMENTS},
        {"Unavailable", API_CALL_FAILURE_KIND_UNAVAILABLE},
    };
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++)
        if (slice_is(name, KINDS[i].name)) {
            *out = KINDS[i].kind;
            return true;
        }
    return false;
}

bool session_json_reply_read(const struct json *value, struct api_reply *out, struct slice *error) {
    *out = (struct api_reply){};
    if (!value || value->kind != JSON_OBJECT || value->object.count != 1) {
        *error = TEXT("invalid reply");
        return false;
    }
    struct slice name = value->object.at[0].key;
    const struct json *body = &value->object.at[0].value;
    if (slice_is(name, "Response")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Response"));
        uint64_t status = 0;
        if (!member_u64_of(body, TEXT("status"), &status, error))
            return false;
        out->kind = API_REPLY_RESPONSE;
        out->response.status = (uint16_t)status;
        return headers_read(json_get(body, TEXT("headers")), &out->response.headers, error)
               && bytes_read(json_get(body, TEXT("body")), &out->response.body, error);
    }
    if (slice_is(name, "Failed")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Failed"));
        struct slice kind = {};
        if (!member_text_of(body, TEXT("kind"), &kind, error)
            || !failure_kind_read(kind, &out->failed.kind)) {
            if (!error->length)
                *error = format("unknown failure kind `{}`", kind);
            return false;
        }
        out->kind = API_REPLY_FAILED;
        return member_text_of(body, TEXT("message"), &out->failed.message, error);
    }
    if (slice_is(name, "Called")) {
        if (!body || body->kind != JSON_OBJECT)
            return missing(error, TEXT("Called"));
        out->kind = API_REPLY_CALLED;
        const struct json *ok = json_get(body, TEXT("Ok"));
        if (ok) {
            out->called.ok = true;
            return bytes_read(ok, &out->called.value, error);
        }
        const struct json *err = json_get(body, TEXT("Err"));
        if (!err || err->kind != JSON_OBJECT) {
            *error = TEXT("invalid Called reply");
            return false;
        }
        out->called.ok = false;
        struct slice kind = {};
        if (!member_text_of(err, TEXT("kind"), &kind, error)
            || !call_failure_kind_read(kind, &out->called.error.kind))
            return false;
        if (!member_text_of(err, TEXT("message"), &out->called.error.message, error))
            return false;
        const struct json *code = json_get(err, TEXT("source_code"));
        if (code && code->kind == JSON_STRING)
            out->called.error.source_code = (struct slice_option){true, code->string};
        return true;
    }
    *error = format("unknown reply variant `{}`", name);
    return false;
}

struct json session_json_reply(const struct api_reply *reply) {
    switch (reply->kind) {
    case API_REPLY_RESPONSE:
        return OBJECT({TEXT("Response"),
                       OBJECT({TEXT("status"), json_u64(reply->response.status)},
                              {TEXT("headers"), headers_json(reply->response.headers)},
                              {TEXT("body"), session_json_bytes(reply->response.body)})});
    case API_REPLY_FAILED: {
        const char *kind = "Network";
        switch (reply->failed.kind) {
        case API_FAILURE_KIND_NETWORK: kind = "Network"; break;
        case API_FAILURE_KIND_TIMEOUT: kind = "Timeout"; break;
        case API_FAILURE_KIND_REFUSED: kind = "Refused"; break;
        case API_FAILURE_KIND_STATUS: kind = "Status"; break;
        case API_FAILURE_KIND_DECODE: kind = "Decode"; break;
        }
        return OBJECT({TEXT("Failed"), OBJECT({TEXT("kind"), json_text(slice_of(kind))},
                                              {TEXT("message"), json_text(reply->failed.message)})});
    }
    case API_REPLY_CALLED: {
        struct json result;
        if (reply->called.ok)
            result = result_ok(session_json_bytes(reply->called.value));
        else {
            const char *kind = "UnknownSource";
            switch (reply->called.error.kind) {
            case API_CALL_FAILURE_KIND_UNKNOWN_SOURCE: kind = "UnknownSource"; break;
            case API_CALL_FAILURE_KIND_BAD_ARGUMENTS: kind = "BadArguments"; break;
            case API_CALL_FAILURE_KIND_UNAVAILABLE: kind = "Unavailable"; break;
            }
            struct json error = json_object();
            json_set(&error, TEXT("kind"), json_text(slice_of(kind)));
            json_set(&error, TEXT("message"), json_text(reply->called.error.message));
            if (reply->called.error.source_code.some)
                json_set(&error, TEXT("source_code"), json_text(reply->called.error.source_code.value));
            result = result_err(error);
        }
        return OBJECT({TEXT("Called"), result});
    }
    default:
        return json_null();
    }
}

bool session_json_acknowledgement_read(const struct json *value, struct acknowledgement *out,
                                       struct slice *error) {
    if (!value || value->kind != JSON_OBJECT) {
        *error = TEXT("invalid acknowledgement");
        return false;
    }
    uint64_t revision = 0, generation = 0;
    if (!member_u64_of(value, TEXT("session"), &out->session, error)
        || !member_u64_of(value, TEXT("revision"), &revision, error)
        || !member_u64_of(value, TEXT("generation"), &generation, error))
        return false;
    out->revision = revision;
    out->generation = (uint32_t)generation;
    return true;
}

struct json session_json_acknowledgement(struct acknowledgement ack) {
    return OBJECT({TEXT("session"), json_u64(ack.session)}, {TEXT("revision"), json_u64(ack.revision)},
                  {TEXT("generation"), json_u64(ack.generation)});
}

bool session_json_viewport_read(const struct json *value, struct api_viewport *out,
                                struct slice *error) {
    if (!value || value->kind != JSON_OBJECT) {
        *error = TEXT("invalid viewport");
        return false;
    }
    return member_f32_of(value, TEXT("width"), &out->width, error)
           && member_f32_of(value, TEXT("height"), &out->height, error)
           && member_f32_of(value, TEXT("font"), &out->font, error);
}

static struct json arrival_json(struct arrival arrival) {
    union {
        uint64_t bits;
        double number;
    } ingress = {.bits = ~arrival.ingress_bits};
    if (arrival.observed_ms != arrival.observed_ms)
        return json_f64(ingress.number);
    return OBJECT({TEXT("ingress_ms"), json_f64(ingress.number)},
                  {TEXT("observed_ms"), json_f64(arrival.observed_ms)});
}

static const char *read_kind_name(enum read_kind kind) {
    switch (kind) {
    case READ_KIND_STATE: return "State";
    case READ_KIND_DERIVE: return "Derive";
    case READ_KIND_RESOURCE: return "Resource";
    case READ_KIND_MUTATION: return "Mutation";
    case READ_KIND_PARAM: return "Param";
    }
    return "State";
}

struct json session_json_commit(enum verdict verdict, struct slice refusal) {
    struct slice cause = refusal.length ? refusal : verdict_fix(verdict);
    switch (verdict) {
    case VERDICT_ACCEPTED:
        return json_text(TEXT("accepted"));
    case VERDICT_REPLY_REFUSED:
        return OBJECT({TEXT("reply_refused"), OBJECT({TEXT("cause"), json_text(cause)})});
    case VERDICT_COMMIT_REFUSED:
    case VERDICT_APP_REFUSED:
        return OBJECT({TEXT("refused"), OBJECT({TEXT("cause"), json_text(cause)})});
    default:
        return OBJECT({TEXT("door"),
                       OBJECT({TEXT("verdict"), json_text(slice_of(session_verdict_name(verdict)))})});
    }
}

struct json session_json_cause(const struct api_cause *cause) {
    switch (cause->kind) {
    case API_CAUSE_OPEN:
        return OBJECT({TEXT("Open"), json_text(cause->open)});
    case API_CAUSE_EVENT:
        return OBJECT({TEXT("Event"), event_json(&cause->event)});
    case API_CAUSE_DELIVER:
        return OBJECT({TEXT("Deliver"), json_u64(cause->deliver)});
    case API_CAUSE_EDIT:
        return OBJECT({TEXT("Edit"), json_text(cause->edit)});
    case API_CAUSE_CLOCK_FIRED: {
        const struct clock_firing *firing = cause->clock_fired;
        struct json out = json_object();
        if (firing) {
            struct json time = OBJECT({TEXT("at_ms"), json_f64(firing->arm.time.at_ms)},
                                      {TEXT("now_ms"), json_f64(firing->arm.time.now_ms)},
                                      {TEXT("tolerance_ms"), json_f64(firing->arm.time.tolerance_ms)});
            struct json construction =
                OBJECT({TEXT("session"), json_u64(firing->arm.construction.session)},
                       {TEXT("generation"), json_u64(firing->arm.construction.generation)},
                       {TEXT("stamp"), OBJECT({TEXT("value"), json_u64(firing->arm.construction.stamp.value)})});
            struct json arm = OBJECT({TEXT("time"), time}, {TEXT("construction"), construction},
                                     {TEXT("owner"), json_u64(firing->arm.owner)});
            json_set(&out, TEXT("arm"), arm);
            json_set(&out, TEXT("now_ms"), json_f64(firing->now_ms));
        }
        return OBJECT({TEXT("ClockFired"), out});
    }
    }
    return json_null();
}

struct json session_json_turn(const struct api_turn *turn) {
    struct json reads = json_array((struct json_list){});
    struct json_list read_items = {};
    EACH (read, turn->reads)
        PUSH(&read_items, OBJECT({TEXT("kind"), json_text(slice_of(read_kind_name(read->kind)))},
                                 {TEXT("name"), json_text(read->name)},
                                 {TEXT("scope"), json_text(read->scope)}));
    reads = json_array(read_items);
    struct json_list write_items = {};
    EACH (write, turn->writes) {
        struct json source = write->source.some ? source_json(write->source.value) : json_null();
        PUSH(&write_items, OBJECT({TEXT("slot"), json_text(write->slot)},
                                  {TEXT("value"), json_text(write->value)},
                                  {TEXT("source"), source}));
    }
    struct json_list released = {}, cancelled = {};
    EACH (ticket, turn->released)
        PUSH(&released, json_u64(*ticket));
    EACH (ticket, turn->cancelled)
        PUSH(&cancelled, json_u64(*ticket));
    struct json out = OBJECT({TEXT("index"), json_u64(turn->index)},
                             {TEXT("cause"), session_json_cause(&turn->cause)},
                             {TEXT("reads"), reads},
                             {TEXT("writes"), json_array(write_items)},
                             {TEXT("verdict"), session_json_verdict(turn->verdict)},
                             {TEXT("released"), json_array(released)},
                             {TEXT("cancelled"), json_array(cancelled)},
                             {TEXT("url"), json_text(turn->url)});
    if (turn->arrival.some)
        json_set(&out, TEXT("arrival"), arrival_json(turn->arrival.value));
    return out;
}

struct json session_json_turns(struct api_turn_list turns) {
    struct json_list out = {};
    EACH (turn, turns)
        PUSH(&out, session_json_turn(turn));
    return json_array(out);
}

struct json session_json_selection_unselected(void) {
    return OBJECT({TEXT("reason"), json_text(TEXT("unselected"))});
}
