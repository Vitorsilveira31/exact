// apple/src/app_modules.rs
#include "apple.h"
#include "ibex-carrier.h"
#include "../base/host.h"
#if APPLE_SESSION_APP_MODULES

static bool app_modules_update_modules(void *raw,
                                       bool (*update)(void *context,
                                                      struct app_modules_pending_data_capability *,
                                                      struct core_engine_core_engine *),
                                       void *context);

// A call taken this turn, with what `collect` needs to start it.
struct app_modules_ready {
    struct data_capability capability;
    const struct modules_row *row;
    struct u8_list bytes;
    struct app_modules_completion_option complete;
    bool gesture;
    struct content_owner_id_option origin;
};
LIST(app_modules_ready_list, struct app_modules_ready);

// A call whose arguments did not match, refused through `deliver`.
struct app_modules_rejection {
    struct data_capability capability;
    struct api_call_failure failure;
};
LIST(app_modules_rejection_list, struct app_modules_rejection);

struct app_modules_publish_context {
    uint64_t ticket;
    const uint8_t *bytes;
    size_t length;
    bool accepted;
};

struct app_modules_reply_context {
    uint64_t ticket;
    bool success;
    const uint8_t *bytes;
    size_t length;
};

static struct u8_list_api_call_failure_result app_modules_ok(struct u8_list value) {
    return (struct u8_list_api_call_failure_result){.ok = true, .value = value};
}

static struct u8_list_api_call_failure_result app_modules_failed(struct api_call_failure error) {
    return (struct u8_list_api_call_failure_result){.ok = false, .error = error};
}

// Answers a call that waits for its completion. A call without one has nobody to tell.
static void app_modules_answer(struct app_modules_completion_option complete,
                               struct u8_list_api_call_failure_result_option answer) {
    if (complete.some)
        complete.value.send(complete.value.send_context, answer);
}

static const struct app_modules_completion *app_modules_waiting(
    const struct app_modules_completion_option *complete) {
    return complete->some ? &complete->value : nullptr;
}

static struct u8_list app_modules_bytes(const uint8_t *bytes, size_t length) {
    return (struct u8_list){(uint8_t *)bytes, (uint32_t)length, (uint32_t)length};
}

// The text of Rust's `Utf8Error` for `text`, which is not valid UTF-8.
static struct slice app_modules_utf8_error(struct slice text) {
    for (uint32_t at = 0; at < text.length;) {
        uint8_t first = (uint8_t)text.at[at];
        if (first < 0x80) {
            at++;
            continue;
        }
        uint32_t width = first >= 0xC2 && first <= 0xDF   ? 2
                         : first >= 0xE0 && first <= 0xEF ? 3
                         : first >= 0xF0 && first <= 0xF4 ? 4
                                                          : 0;
        if (!width)
            return format("invalid utf-8 sequence of {} bytes from index {}", 1, at);
        for (uint32_t k = 1; k < width; k++) {
            if (at + k >= text.length)
                return format("incomplete utf-8 byte sequence from index {}", at);
            uint8_t next = (uint8_t)text.at[at + k];
            uint8_t low = 0x80, high = 0xBF;
            if (k == 1) {
                if (first == 0xE0)
                    low = 0xA0;
                else if (first == 0xED)
                    high = 0x9F;
                else if (first == 0xF0)
                    low = 0x90;
                else if (first == 0xF4)
                    high = 0x8F;
            }
            if (next < low || next > high)
                return format("invalid utf-8 sequence of {} bytes from index {}", k, at);
        }
        at += width;
    }
    UNREACHABLE("valid UTF-8 has no error");
}

#if EXACT_HOST_APPKIT
// app_modules.rs:98-103 named_element
static struct slice_option app_modules_named_element(struct slice target, struct u8_list args) {
    if (!slice_starts(target, TEXT("local/@exact/")))
        return (struct slice_option){};
    struct slice text = text_of_bytes(args);
    if (!text_is_utf8(text))
        return (struct slice_option){};
    struct json value = {};
    struct slice error = {};
    if (!json_parse(text, &value, &error))
        return (struct slice_option){};
    struct json *element = json_get(&value, TEXT("element"));
    if (!element || element->kind != JSON_STRING)
        return (struct slice_option){};
    return (struct slice_option){true, element->string};
}

// CoreEngine::named_origin (host_commands.rs:870) has no C function: the one element with this id,
// or an origin that no element has.
static struct content_owner_id app_modules_named_origin(struct core_engine_core_engine *engine,
                                                        struct slice id) {
    struct content_owner_id owner = {UINT32_MAX, 0};
    struct command_target *target =
        slice_command_target_map_get(core_engine_core_engine_command_targets(engine), id);
    if (target && target->unique) {
        struct u32_option generation = core_engine_core_engine_node_generation(engine, target->node);
        if (generation.some)
            owner = (struct content_owner_id){target->node, generation.value};
    }
    return owner;
}
#endif

// app_modules.rs:47-55
struct app_modules_pending_data_capability app_modules_pending_data_capability_default(void) {
    return (struct app_modules_pending_data_capability){};
}

// app_modules.rs:31-35
void app_modules_live_data_capability_drop(struct app_modules_live_data_capability *self) {
    app_modules_answer(TAKE(&self->complete), (struct u8_list_api_call_failure_result_option){});
}

// app_modules.rs:74-94
bool app_modules_wire(const struct plan *plan, const struct modules_row *row, struct u8_list args,
                      struct u8_list_js_value_shape_pair *out, struct slice *error) {
    const struct sources_row *source = plan_source(plan, row->source);
    struct plan_value value = {};
    struct plan_error decode_error = {};
    if (!plan_value_from_bytes(args, &value, &decode_error)) {
        struct builder b = {};
        plan_error_put(&b, &decode_error);
        *error = built(&b);
        return false;
    }
    if (value.kind != PLAN_VALUE_LIST) {
        *error = TEXT("native arguments must form a list");
        return false;
    }
    struct plan_value_list values = value.list;
    struct u8_list body = {};
    if (values.count == 0 && source->params.len == 0) {
        body = bytes_of_text(TEXT("{}"));
    } else if (values.count == 1 && source->params.len == 1) {
        uint32_t ty = plan_source_param(plan, source->params.start)->ty;
        struct js_value_shape param_shape = {};
        if (!js_value_shape_from_plan(plan, ty, &param_shape, error))
            return false;
        struct json json = {};
        if (!js_value_to_json(&values.at[0], &param_shape, &json, error))
            return false;
        struct builder b = {};
        json_put(&b, json);
        body = bytes_of_text(built(&b));
    } else {
        *error = TEXT("native arguments must match the declared options");
        return false;
    }
    struct js_value_shape shape = {};
    if (!js_value_shape_from_plan(plan, source->ty, &shape, error))
        return false;
    *out = (struct u8_list_js_value_shape_pair){body, shape};
    return true;
}

// app_modules.rs:104-115
bool app_modules_decode_value(const struct js_value_shape *shape, struct u8_list body, struct u8_list *out,
                              struct api_call_failure_kind_slice_pair *error) {
    struct slice text = text_of_bytes(body);
    if (!text_is_utf8(text)) {
        *error = (struct api_call_failure_kind_slice_pair){API_CALL_FAILURE_KIND_BAD_ARGUMENTS,
                                                           app_modules_utf8_error(text)};
        return false;
    }
    struct plan_value value = {};
    struct slice message = {};
    if (!decode_from_json_text(text, shape, &value, &message)) {
        *error = (struct api_call_failure_kind_slice_pair){API_CALL_FAILURE_KIND_BAD_ARGUMENTS, message};
        return false;
    }
    *out = plan_value_to_bytes(&value);
    return true;
}

// app_modules.rs:118-138
// Only the integer check carries a public message. Provider errors carry at most a category.
bool app_modules_provider_reply(bool success, struct u8_list body, struct u8_list *out,
                                struct api_call_failure *error) {
    if (success) {
        *out = body;
        return true;
    }
    struct slice text = text_of_bytes(body);
    struct slice rest = {};
    if (slice_strip_prefix(text, TEXT("unsafeInteger\0"), &rest) && text_is_utf8(rest) && rest.length) {
        *error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, rest);
        return false;
    }
    enum api_call_failure_kind kind = API_CALL_FAILURE_KIND_UNAVAILABLE;
    struct slice_option code = {};
    if (slice_is(text, "busy")) {
        code = (struct slice_option){true, TEXT("busy")};
    } else if (slice_is(text, "invalidArgument")) {
        kind = API_CALL_FAILURE_KIND_BAD_ARGUMENTS;
        code = (struct slice_option){true, TEXT("invalidArgument")};
    } else if (slice_is(text, "PermissionDenied")) {
        code = (struct slice_option){true, TEXT("PermissionDenied")};
    }
    *error = api_call_failure_with_source_code(kind, TEXT("native provider declined the request"), code);
    return false;
}

// app_modules.rs:148-154
bool app_modules_live(struct core_engine_core_engine *engine, const struct data_capability *cap,
                      const struct app_modules_completion *_finish) {
    (void)_finish;
#if APPLE_SESSION_DATA_ACTOR
    if (_finish && _finish->actor.some)
        return lease_live(&_finish->actor.value, core_engine_core_engine_navigation_epoch(engine));
#endif
    return core_engine_core_engine_accepts_reply(engine, cap);
}

// app_modules.rs:173-199
void notice_send(struct notice self, void *owner,
                 void (*receive)(void *, uint64_t, uint64_t, uint64_t, uint64_t, bool, uint32_t, uint32_t,
                                 const uint8_t *, size_t, const uint8_t *, size_t),
                 void (*cancel)(void *, uint64_t)) {
    if (self.kind == NOTICE_CANCEL) {
        cancel(owner, self.cancel);
        return;
    }
    struct content_owner_id_option origin = self.start.origin;
    receive(owner, self.start.id, self.start.stamp.session, self.start.stamp.generation,
            self.start.stamp.owner, self.start.gesture, origin.some ? origin.value.node : 0,
            origin.some ? origin.value.generation : 0, (const uint8_t *)self.start.target.at,
            self.start.target.length, self.start.args.at, self.start.args.count);
}

// app_modules.rs:218-326
struct notice_list app_modules_pending_data_capability_collect(
    struct app_modules_pending_data_capability *self, struct core_engine_core_engine *engine,
    bool activated) {
    struct notice_list changes = {};
    // Taking the calls can replace the call of a shared stream.
    struct api_call_data_capability_bool_content_owner_id_option_triple_list calls =
        core_engine_core_engine_take_module_calls(engine, activated);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < self->live.count; i++) {
        struct u64_app_modules_live_data_capability_map_entry *entry = &self->live.at[i];
        bool live =
            app_modules_live(engine, &entry->value.capability, app_modules_waiting(&entry->value.complete));
        if (!live) {
            struct notice cancel = {.kind = NOTICE_CANCEL, .cancel = entry->key};
            PUSH(&changes, cancel);
        }
        if (live) {
            if (kept != i)
                self->live.at[kept] = *entry;
            kept++;
        } else {
            app_modules_live_data_capability_drop(&entry->value);
        }
    }
    self->live.count = kept;

    struct app_modules_ready_list ready = {};
    struct app_modules_rejection_list rejections = {};
    EACH (triple, calls) {
        const struct api_call_data_capability *call = &triple->first;
        const struct plan *plan = core_engine_core_engine_plan(engine);
        const struct modules_row *row = plan_module_named(plan, call->source);
        if (row && !slice_starts(plan_str(plan, row->package), TEXT("local/")))
            row = nullptr;
        if (!row) {
            PUSH(&self->ordinary, triple->first);
            continue;
        }
        bool gesture = false;
        if (triple->second) {
            EACH (mutation, plan->mutations) {
                if (slice_equal(plan_str(plan, mutation->name), call->target)) {
                    gesture = true;
                    break;
                }
            }
        }
        struct app_modules_ready ready_call = {call->capability, row, call->args, {}, gesture, triple->third};
        PUSH(&ready, ready_call);
    }
#if APPLE_SESSION_IBEX_CARRIER
    struct app_modules_nested_data_capability_list inbox = TAKE(&self->inbox);
    EACH (nested, inbox) {
        const struct ibex_local_request *request = nested->request;
        const struct modules_row *row = ibex_local_operation(core_engine_core_engine_plan(engine),
                                                             request, false);
        struct app_modules_completion_option complete = {true, nested->complete};
        if (!row) {
            struct api_call_failure failure =
                api_call_failure_new(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE, TEXT("unlinked app operation"));
            app_modules_answer(complete, (struct u8_list_api_call_failure_result_option){
                                             true, app_modules_failed(failure)});
            continue;
        }
        PUSH(&ready, {nested->capability, row, request->args, complete, false, {}});
    }
#endif
    EACH (item, ready) {
        if (!app_modules_live(engine, &item->capability, app_modules_waiting(&item->complete))) {
            app_modules_answer(item->complete, (struct u8_list_api_call_failure_result_option){});
            continue;
        }
        const struct plan *plan = core_engine_core_engine_plan(engine);
        struct slice target =
            format("{}.{}", plan_str(plan, item->row->package), plan_str(plan, item->row->declared));
        struct u8_list_js_value_shape_pair wired = {};
        struct slice message = {};
        if (!app_modules_wire(plan, item->row, item->bytes, &wired, &message)) {
            struct api_call_failure failure =
                api_call_failure_new(API_CALL_FAILURE_KIND_BAD_ARGUMENTS, message);
            if (item->complete.some) {
                app_modules_answer(item->complete, (struct u8_list_api_call_failure_result_option){
                                                       true, app_modules_failed(failure)});
            } else {
                struct app_modules_rejection rejection = {item->capability, failure};
                PUSH(&rejections, rejection);
            }
            continue;
        }
        struct content_owner_id_option origin = item->origin;
#if EXACT_HOST_APPKIT
        struct slice_option element = app_modules_named_element(target, wired.first);
        if (element.some)
            origin = (struct content_owner_id_option){true, app_modules_named_origin(engine, element.value)};
#endif
        struct capability_info stamp = core_engine_core_engine_info(&item->capability);
        self->next++;
        uint64_t id = self->next;
        struct app_modules_live_data_capability live_call = {
            .capability = item->capability,
            .shape = wired.second,
            .complete = item->complete,
            .stream = item->row->live,
        };
        u64_app_modules_live_data_capability_map_put(&self->live, id, live_call);
        struct notice start = {
            .kind = NOTICE_START,
            .start = {id, stamp, item->row->live, item->gesture, origin, target, wired.first}};
        PUSH(&changes, start);
    }
    EACH (rejection, rejections) {
        core_engine_core_engine_deliver(
            engine, &rejection->capability,
            (struct api_reply){.kind = API_REPLY_CALLED, .called = app_modules_failed(rejection->failure)});
    }
    return changes;
}

// app_modules.rs:328-340
enum verdict app_modules_pending_data_capability_publish(struct app_modules_pending_data_capability *self,
                                                         struct core_engine_core_engine *engine,
                                                         uint64_t ticket, struct u8_list body) {
    struct app_modules_live_data_capability *request =
        u64_app_modules_live_data_capability_map_get(self->live, ticket);
    if (!request || request->complete.some)
        return VERDICT_DROPPED;
    struct slice text = text_of_bytes(body);
    if (!text_is_utf8(text))
        return VERDICT_DROPPED;
    struct plan_value value = {};
    struct slice message = {};
    if (!decode_from_json_text(text, &request->shape, &value, &message))
        return VERDICT_DROPPED;
    if (request->sequence == UINT64_MAX)
        return VERDICT_DROPPED;
    uint64_t sequence = request->sequence + 1;
    enum verdict outcome =
        core_engine_core_engine_publish_module_value(engine, &request->capability, sequence, value);
    if (outcome == VERDICT_ACCEPTED)
        request->sequence = sequence;
    return outcome;
}

// app_modules.rs:342-360
enum verdict app_modules_pending_data_capability_complete(struct app_modules_pending_data_capability *self,
                                                          struct core_engine_core_engine *engine,
                                                          uint64_t ticket,
                                                          struct u8_list_api_call_failure_result result) {
    struct app_modules_live_data_capability request = {};
    if (!u64_app_modules_live_data_capability_map_remove(&self->live, ticket, &request))
        return VERDICT_DROPPED;
    if (!app_modules_live(engine, &request.capability, app_modules_waiting(&request.complete))) {
        app_modules_live_data_capability_drop(&request);
        return VERDICT_DROPPED;
    }
    struct u8_list_api_call_failure_result value = result;
    if (result.ok) {
        struct u8_list decoded = {};
        struct api_call_failure_kind_slice_pair decode_error = {};
        if (app_modules_decode_value(&request.shape, result.value, &decoded, &decode_error))
            value = app_modules_ok(decoded);
        else
            value = app_modules_failed(api_call_failure_new(decode_error.first, decode_error.second));
    }
    struct app_modules_completion_option finish = TAKE(&request.complete);
    if (finish.some) {
        app_modules_answer(finish, (struct u8_list_api_call_failure_result_option){true, value});
        return VERDICT_IDLE;
    }
    return core_engine_core_engine_deliver(engine, &request.capability,
                                           (struct api_reply){.kind = API_REPLY_CALLED, .called = value});
}

// app_modules.rs:367-390
void exact_app_modules_take(void *raw, void *owner, bool activated,
                            void (*receive)(void *, uint64_t, uint64_t, uint64_t, uint64_t, bool, uint32_t,
                                            uint32_t, const uint8_t *, size_t, const uint8_t *, size_t),
                            void (*cancel)(void *, uint64_t)) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    if (!session || !session->engine.some)
        return;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = &session->engine.value;
    if (!session->modules.some)
        session->modules = (struct app_modules_pending_data_capability_option){
            true, app_modules_pending_data_capability_default()};
    struct app_modules_pending_data_capability *pending = &session->modules.value;
    uint64_t before = core_engine_core_engine_next_turn_index(&loaded->engine);
    struct notice_list notices =
        app_modules_pending_data_capability_collect(pending, &loaded->engine, activated);
    EACH (n, notices) {
        notice_send(*n, owner, receive, cancel);
    }
    if (before != core_engine_core_engine_next_turn_index(&loaded->engine))
        session_state_core_engine_core_engine_settler(session, loaded);
}

// app_modules.rs:395-406
bool exact_app_modules_live(void *raw, uint64_t ticket) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    if (!session || !session->modules.some)
        return false;
    struct app_modules_live_data_capability *request =
        u64_app_modules_live_data_capability_map_get(session->modules.value.live, ticket);
    if (!request || !session->engine.some)
        return false;
    return app_modules_live(&session->engine.value.engine, &request->capability,
                            app_modules_waiting(&request->complete));
}

// app_modules.rs:413-419
bool exact_app_modules_settled(void *raw) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    if (!session)
        return false;
    if (!session->modules.some)
        return true;
    EACH (entry, session->modules.value.live) {
        if (!entry->value.stream)
            return false;
    }
    return true;
}

// app_modules.rs:427-439
const uint8_t *exact_app_modules_issuer(void *raw, uint64_t ticket, size_t *length) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct slice_option name = {};
    if (session && session->modules.some && session->engine.some) {
        struct app_modules_live_data_capability *request =
            u64_app_modules_live_data_capability_map_get(session->modules.value.live, ticket);
        if (request)
            name = core_engine_core_engine_issuer(&session->engine.value.engine, &request->capability);
    }
    *length = name.some ? name.value.length : 0;
    return name.some ? (const uint8_t *)name.value.at : nullptr;
}

// app_modules.rs:441-452
static bool app_modules_update_modules(void *raw,
                                       bool (*update)(void *context,
                                                      struct app_modules_pending_data_capability *,
                                                      struct core_engine_core_engine *),
                                       void *context) {
    struct session_state_core_engine_core_engine *session = raw;
    if (!session || !session->modules.some || !session->engine.some)
        return false;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = &session->engine.value;
    if (!update(context, &session->modules.value, &loaded->engine))
        return false;
    session_state_core_engine_core_engine_settler(session, loaded);
    return true;
}

#if !EXACT_MACOS
// app_modules.rs:458-463
static bool app_modules_retire_update(void *context, struct app_modules_pending_data_capability *pending,
                                      struct core_engine_core_engine *engine) {
    uint64_t *ticket = context;
    struct app_modules_live_data_capability request = {};
    if (!u64_app_modules_live_data_capability_map_remove(&pending->live, *ticket, &request))
        return false;
    bool accepted =
        core_engine_core_engine_retire_module_call(engine, &request.capability) == VERDICT_ACCEPTED;
    app_modules_live_data_capability_drop(&request);
    return accepted;
}

bool exact_app_modules_retire(void *raw, uint64_t ticket) {
    HOST_CALL;
    return app_modules_update_modules(raw, app_modules_retire_update, &ticket);
}
#endif

// app_modules.rs:469-486
static bool app_modules_publish_update(void *context, struct app_modules_pending_data_capability *pending,
                                       struct core_engine_core_engine *engine) {
    struct app_modules_publish_context *publish = context;
    uint64_t before = core_engine_core_engine_next_turn_index(engine);
    publish->accepted =
        publish->bytes && publish->length <= UINT32_MAX
        && app_modules_pending_data_capability_publish(pending, engine, publish->ticket,
                                                       app_modules_bytes(publish->bytes, publish->length))
               == VERDICT_ACCEPTED;
    return publish->accepted || before != core_engine_core_engine_next_turn_index(engine);
}

bool exact_app_modules_publish(void *raw, uint64_t ticket, const uint8_t *bytes, size_t length,
                               bool *needs_take) {
    HOST_CALL;
    struct app_modules_publish_context publish = {ticket, bytes, length, false};
    *needs_take = app_modules_update_modules(raw, app_modules_publish_update, &publish);
    return publish.accepted;
}

#if EXACT_AUDIO_LEVEL
// app_modules.rs:495-508
void exact_app_modules_elements(void *raw, const uint8_t *id, size_t length, void *context,
                                void (*each)(void *, uint32_t)) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    if (!session || !session->engine.some || !id || length > UINT32_MAX)
        return;
    struct slice text = {(const char *)id, (uint32_t)length};
    if (!text_is_utf8(text))
        return;
    core_engine_core_engine_named_elements(&session->engine.value.engine, text, each, context);
}
#endif

// app_modules.rs:514-528
static bool app_modules_reply_update(void *context, struct app_modules_pending_data_capability *pending,
                                     struct core_engine_core_engine *engine) {
    struct app_modules_reply_context *reply = context;
    struct u8_list body = reply->bytes ? app_modules_bytes(reply->bytes, reply->length) : (struct u8_list){};
    struct u8_list bytes = {};
    struct api_call_failure failure = {};
    struct u8_list_api_call_failure_result answer = {};
    if (app_modules_provider_reply(reply->success, body, &bytes, &failure))
        answer = app_modules_ok(bytes);
    else
        answer = app_modules_failed(failure);
    uint64_t before = core_engine_core_engine_next_turn_index(engine);
    app_modules_pending_data_capability_complete(pending, engine, reply->ticket, answer);
    return before != core_engine_core_engine_next_turn_index(engine);
}

bool exact_app_modules_reply(void *raw, uint64_t ticket, bool success, const uint8_t *bytes, size_t length) {
    HOST_CALL;
    if (bytes && length > UINT32_MAX)
        return false;
    struct app_modules_reply_context reply = {ticket, success, bytes, length};
    return app_modules_update_modules(raw, app_modules_reply_update, &reply);
}
#endif
