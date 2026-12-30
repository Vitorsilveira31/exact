// apple/transport/carrier.rs and apple/inputs/captured.rs (LLP 1240.001 D3 and 1240.002 D2, D4).
#include "../../../apple/transport/Carrier.h"
#include "carrier.h"
#include "canvas-session.h"
#include "../base/host.h"
#include "../base/file.h"

typedef struct loaded_loaded_core_engine_core_engine_callback loaded_session;
typedef struct api_work_exchange request;

size_t exact_carrier_body_ceiling(void) {
    return APPLE_BODY_CEILING;
}

void exact_carrier_poll(void *raw, void *context, void (*start)(void *, void *, uint32_t),
                        void (*cancel)(void *, uint64_t)) {
    HOST_CALL;
    session_state_core_engine_core_engine_advance_live_clock(raw);
    loaded_session *loaded;
    struct slice error;
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        panic(error);
    EACH (ticket, loaded_loaded_core_engine_core_engine_callback_take_cancelled(loaded))
        cancel(context, *ticket);
    EACH (work, loaded_loaded_core_engine_core_engine_callback_take_work(loaded)) {
        uint32_t limit = apple_request_limit(loaded, &work->capability);
        // Swift may retain the request on its wire queue after the session closes.
        start(context, hold(BOX(*work)), limit);
    }
}

void exact_carrier_release(void *raw) {
    HOST_CALL;
    if (raw)
        let_go(raw);
}

uint64_t exact_carrier_ticket(const void *raw) {
    HOST_CALL;
    return ((const request *)raw)->capability.info.ticket;
}

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW && EXACT_IOS_DEVELOPMENT
// apple/transport/tests/bridge.rs. The development carrier records the request before dispatch.
static struct json request_kind(struct protocol_kind kind) {
    switch (kind.kind) {
    case PROTOCOL_KIND_ONE_SHOT:
        return json_text(TEXT("OneShot"));
    case PROTOCOL_KIND_SUBSCRIPTION:
        return json_text(TEXT("Subscription"));
    case PROTOCOL_KIND_DURABLE:
        return OBJECT({TEXT("Durable"),
                       json_text(kind.durable == RECOVERY_IDEMPOTENT ? TEXT("Idempotent") : TEXT("Unknown"))});
    }
    UNREACHABLE("unknown carrier request kind");
}

const uint8_t *exact_carrier_request_debug(const void *raw, size_t *length) {
    HOST_CALL;
    const request *work = raw;
    struct capability_info info = exchange_info(&work->capability);
    struct builder out = {};
    put(&out, TEXT("{\"body\":["));
    for (uint32_t i = 0; i < work->body.count; ++i) {
        if (i)
            put_byte(&out, ',');
        put_unsigned(&out, work->body.at[i]);
    }
    put(&out, TEXT("],\"capability\":"));
    json_put(&out, OBJECT({TEXT("ticket"), json_u64(info.ticket)}, {TEXT("session"), json_u64(info.session)},
                          {TEXT("generation"), json_u64(info.generation)}, {TEXT("owner"), json_u64(info.owner)},
                          {TEXT("kind"), request_kind(info.kind)}));
    put(&out, TEXT(",\"forced\":"));
    json_put(&out, json_bool(work->forced));
    put(&out, TEXT(",\"headers\":["));
    for (uint32_t i = 0; i < work->headers.count; ++i) {
        if (i)
            put_byte(&out, ',');
        struct slice_slice_pair h = work->headers.at[i];
        json_put(&out, JSON_LIST(json_text(h.first), json_text(h.second)));
    }
    put(&out, TEXT("],\"method\":"));
    json_put(&out, json_text(work->method));
    put(&out, TEXT(",\"target\":"));
    json_put(&out, json_text(work->target));
    put(&out, TEXT(",\"url\":"));
    json_put(&out, json_text(work->url));
    put_byte(&out, '}');
    *length = out.length;
    return hold(out.at);
}

void exact_carrier_debug_free(uint8_t *bytes, size_t) {
    HOST_CALL;
    if (bytes)
        let_go(bytes);
}
#endif

static const uint8_t *field(struct slice value, size_t *length) {
    *length = value.length;
    return (const uint8_t *)(value.length ? value.at : "");
}

const uint8_t *exact_carrier_url(const void *raw, size_t *length) {
    HOST_CALL;
    return field(((const request *)raw)->url, length);
}

const uint8_t *exact_carrier_method(const void *raw, size_t *length) {
    HOST_CALL;
    return field(((const request *)raw)->method, length);
}

const uint8_t *exact_carrier_request_body(const void *raw, size_t *length) {
    HOST_CALL;
    return field(text_of_bytes(((const request *)raw)->body), length);
}

size_t exact_carrier_header_count(const void *raw) {
    HOST_CALL;
    return ((const request *)raw)->headers.count;
}

const uint8_t *exact_carrier_header_name(const void *raw, size_t index, size_t *length) {
    HOST_CALL;
    return field(((const request *)raw)->headers.at[index].first, length);
}

const uint8_t *exact_carrier_header_value(const void *raw, size_t index, size_t *length) {
    HOST_CALL;
    return field(((const request *)raw)->headers.at[index].second, length);
}

void *exact_carrier_response(uint16_t status) {
    HOST_CALL;
    return hold(BOX((struct api_reply){.kind = API_REPLY_RESPONSE, .response.status = status}));
}

void exact_carrier_header(void *raw, const char *name, const char *value) {
    HOST_CALL;
    struct api_reply *reply = raw;
    if (reply->kind == API_REPLY_RESPONSE)
        PUSH(&reply->response.headers, {lossy_utf8(name, strlen(name)), lossy_utf8(value, strlen(value))});
}

void exact_carrier_body(void *raw, const uint8_t *bytes, size_t length) {
    HOST_CALL;
    struct api_reply *reply = raw;
    if (reply->kind != API_REPLY_RESPONSE || !length)
        return;
    if (length > UINT32_MAX)
        UNREACHABLE("admit the response body before passing it to the session");
    reply->response.body = (struct u8_list){copied(bytes, length), (uint32_t)length, (uint32_t)length};
}

void *exact_carrier_failure(const char *message, uint32_t kind) {
    HOST_CALL;
    enum api_failure_kind reason;
    switch (kind) {
    case 0:
        reason = API_FAILURE_KIND_NETWORK;
        break;
    case 1:
        reason = API_FAILURE_KIND_REFUSED;
        break;
    case 2:
        reason = API_FAILURE_KIND_TIMEOUT;
        break;
    default:
        UNREACHABLE("unknown carrier failure; use network, refused or timeout");
    }
    struct slice detail = lossy_utf8(message, strlen(message));
    return hold(BOX((struct api_reply){.kind = API_REPLY_FAILED, .failed = {reason, detail}}));
}

const uint8_t *exact_carrier_deliver(void *raw, const void *work, void *response, size_t *length) {
    HOST_CALL;
    session_state_core_engine_core_engine_advance_live_clock(raw);
    loaded_session *loaded;
    struct slice value;
    if (session_state_core_engine_core_engine_engine(raw, &loaded, &value)) {
        const request *held = work;
        enum verdict v = loaded_loaded_core_engine_core_engine_callback_deliver(
            loaded, &held->capability, *(struct api_reply *)response);
        value = session_verdict_debug(v);
    }
    let_go(response);
    struct u8_list bytes = session_state_core_engine_core_engine_output(raw, value);
    *length = bytes.count;
    return bytes.at;
}

bool exact_carrier_open_kept(void *raw, const uint8_t *url, size_t length, const uint8_t *kept,
                             size_t kept_length) {
    HOST_CALL;
    struct slice original = TEXT("/");
    struct unit_slice_result result = {};
    if (url && length && !apple_read(url, length, &original, &result.error))
        return false;
    loaded_session *loaded;
    if (session_state_core_engine_core_engine_engine(raw, &loaded, &result.error)) {
        struct u8_list seed = {};
        if (kept && kept_length && kept_length <= UINT32_MAX)
            seed = (struct u8_list){copied(kept, kept_length), (uint32_t)kept_length, (uint32_t)kept_length};
        struct slice opened;
        struct model_refusal refusal;
        result.ok = loaded_loaded_core_engine_core_engine_callback_open_kept(
            loaded, apple_strip_app_scheme(slice_copy(original)), seed, &opened, &refusal);
        if (result.ok) {
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
            apple_canvas_base *session = raw;
            if (session->canvas.some)
                apple_canvas_kept_opened(session);
#endif
            session_state_core_engine_core_engine_settler(raw, loaded);
        } else
            result.error = apple_open_refusal(original, &refusal);
    }
    return session_state_core_engine_core_engine_record(raw, result);
}

const uint8_t *exact_carrier_take_kept(void *raw, size_t *length) {
    HOST_CALL;
    *length = 0;
    loaded_session *loaded;
    struct slice error;
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return nullptr;
    struct u8_list_option pending = loaded_loaded_core_engine_core_engine_callback_take_kept(loaded);
    if (!pending.some)
        return nullptr;
    *length = pending.value.count;
    // A non-null empty image tells the host to erase the saved answers.
    return hold(pending.value.count ? pending.value.at : NEW(uint8_t));
}

void exact_carrier_free_bytes(uint8_t *bytes, size_t) {
    HOST_CALL;
    if (bytes)
        let_go(bytes);
}

void exact_carrier_launch_requests(
    const uint8_t *plan, size_t size, const uint8_t *url, size_t length, void *context,
    void (*emit)(void *, uint32_t, const uint8_t *, size_t, const uint8_t *, size_t,
                 const uint8_t *, size_t, const uint8_t *, size_t)) {
    HOST_CALL;
    struct slice location, error;
    if (!plan || !size || size > UINT32_MAX || !url || !apple_read(url, length, &location, &error))
        return;
    struct u8_list bytes = {(uint8_t *)plan, (uint32_t)size, (uint32_t)size};
    EACH (row, launch_requests_with(bytes, apple_strip_app_scheme(location))) {
        const struct api_work_unit *r = &row->first;
        if (!slice_in(r->method, "GET", "POST"))
            continue;
        struct builder headers = {};
        EACH (header, r->headers) {
            put(&headers, header->first);
            put_byte(&headers, 0);
            put(&headers, header->second);
            put_byte(&headers, 0);
        }
        struct slice block = built(&headers);
        emit(context, row->second, (const uint8_t *)r->method.at, r->method.length,
             (const uint8_t *)r->url.at, r->url.length, (const uint8_t *)block.at, block.length,
             r->body.at, r->body.count);
    }
}

void exact_clock_shown_carrier_poll(void *raw, void *context, void (*start)(void *, void *, uint32_t),
                                    void (*cancel)(void *, uint64_t)) {
    exact_carrier_poll(raw, context, start, cancel);
}

const uint8_t *exact_clock_shown_carrier_deliver(void *raw, const void *work, void *response, size_t *length) {
    return exact_carrier_deliver(raw, work, response, length);
}

bool exact_clock_shown_carrier_open_kept(void *raw, const uint8_t *url, size_t length, const uint8_t *kept,
                                         size_t kept_length) {
    return exact_carrier_open_kept(raw, url, length, kept, kept_length);
}

const uint8_t *exact_clock_shown_carrier_take_kept(void *raw, size_t *length) {
    return exact_carrier_take_kept(raw, length);
}

// Request readers use the shared Work record, independently of the owner that issued the work.
const uint8_t *exact_worker_carrier_url(const void *raw, size_t *length) {
    return exact_carrier_url(raw, length);
}

const uint8_t *exact_worker_carrier_method(const void *raw, size_t *length) {
    return exact_carrier_method(raw, length);
}

const uint8_t *exact_worker_carrier_request_body(const void *raw, size_t *length) {
    return exact_carrier_request_body(raw, length);
}

size_t exact_worker_carrier_header_count(const void *raw) {
    return exact_carrier_header_count(raw);
}
