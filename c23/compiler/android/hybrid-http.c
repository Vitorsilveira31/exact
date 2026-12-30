// android/hybrid/src/http.rs, loader.rs and jni.rs (LLP 1240.001 D4).
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "hybrid-frame.h"
#include "hybrid-ibex.h"
#if EXACT_APP_HTTP
#include "hybrid-app-http.h"
#endif
#include "hybrid-dialogs.h"
#include "../base/file.h"
#include "../loader/transport.h"

struct pending_http {
    uint64_t id;
    struct api_work_unit request;
};
LIST(pending_http_list, struct pending_http);
MAP(http_exchanges, uint64_t, struct exchange, u64_order);

struct hybrid_http {
    struct loader_loader_data_capability loader;
    uint64_t next_id;
    struct http_exchanges exchanges;
    struct pending_http_list started;
    struct u64_list aborted;
};

bool hybrid_http_pending(const struct hybrid_session *s) {
    return s->http && (s->http->started.count || s->http->aborted.count);
}

#if EXACT_RUST_SOURCES
struct u32_u32_pair hybrid_http_counts(const struct hybrid_session *s) {
    return s->http ? (struct u32_u32_pair){s->http->started.count, s->http->aborted.count}
                   : (struct u32_u32_pair){};
}
#endif

static void start_request(void *context, struct exchange exchange, const struct api_work_unit *request) {
    struct hybrid_http *http = context;
    uint64_t id = ++http->next_id;
    http_exchanges_put(&http->exchanges, id, exchange);
    PUSH(&http->started, {id, api_work_unit_clone(request)});
}

static void abort_request(void *context, const struct exchange *exchange) {
    struct hybrid_http *http = context;
    EACH (entry, http->exchanges) {
        if (entry->value.info.ticket != exchange->info.ticket)
            continue;
        uint64_t id = entry->key;
        http_exchanges_remove(&http->exchanges, id, nullptr);
        for (uint32_t i = 0; i < http->started.count; i++) {
            if (http->started.at[i].id != id)
                continue;
            REMOVE(&http->started, i, 1);
            // The collector scans unused capacity too. Release the cancelled body.
            http->started.at[http->started.count] = (struct pending_http){};
            return;
        }
        // Kotlin only needs to cancel requests it has already received.
        PUSH(&http->aborted, id);
        return;
    }
}

void hybrid_pump_loader(struct hybrid_session *s, uint64_t now_ms) {
#if EXACT_DIALOGS
    hybrid_dialog_time(s, now_ms);
#endif
#if EXACT_GEOMETRY_OBSERVERS
    if (now_ms > s->sizes.now_ms)
        s->sizes.now_ms = now_ms;
#endif
    if (!s->http) {
        s->http = NEW(struct hybrid_http);
        s->http->loader = loader_loader_data_capability_new(1048576);
    }
    struct loader_transport transport = {s->http, start_request, abort_request};
    for (unsigned round = 0; round < (EXACT_LOCAL_CALLS || ANDROID_IBEX_CARRIER ? 16 : 1); ++round) {
#if EXACT_LOCAL_CALLS || ANDROID_IBEX_CARRIER
        core_engine_core_engine_sync_auth_fence(s->engine);
#endif
#if EXACT_LOCAL_CALLS
#if EXACT_APP_HTTP
        bool progressed = hybrid_drain_app_http(s);
#else
        bool progressed = false;
#endif
#endif
        size_t held = 0;
        loader_pump_ready(&s->http->loader.state, s->engine, transport, now_ms, &held);
#if EXACT_LOCAL_CALLS
        if (!hybrid_dispatch_local(s) && !progressed)
            break;
#elif ANDROID_IBEX_CARRIER
        if (!hybrid_drive_ibex(s))
            break;
        if (round == 15) {
            core_engine_core_engine_sync_auth_fence(s->engine);
            loader_pump_ready(&s->http->loader.state, s->engine, transport, now_ms, &held);
        }
#endif
    }
    uint64_t end = core_engine_core_engine_next_turn_index(s->engine);
    core_engine_core_engine_forget_turns(s->engine, end);
#if EXACT_RUST_SOURCES
    hybrid_dispatch_sources(s, now_ms);
#endif
}

void hybrid_close_loader(struct hybrid_session *s) {
    if (s->http) {
        loader_loader_data_capability_drop(&s->http->loader);
        s->http = nullptr;
    }
}

static uint32_t request_limit(struct hybrid_session *s, uint64_t id) {
    const struct exchange *exchange = http_exchanges_get(s->http->exchanges, id);
    if (!exchange)
        return 0;
    const struct data_capability *asker = loader_loader_data_capability_asker(&s->http->loader, exchange);
    if (!asker)
        return 0;
    struct u32_option limit = core_engine_core_engine_request_limit(s->engine, asker);
    return limit.some ? limit.value : 0;
}

static bool allocate_frame(JNIEnv *env, uint64_t size, struct u8_list *frame) {
    if (size > INT32_MAX) {
        hybrid_refuse(env, format("jni.array-overflow: {} bytes", size));
        return false;
    }
    *frame = (struct u8_list){allocate(size), 0, (uint32_t)size};
    return true;
}

void hybrid_http_request(struct u8_list *frame, uint64_t id, const struct api_work_unit *r, uint32_t limit) {
    push_u64(frame, id);
    push_u32(frame, limit);
    push_field(frame, bytes_of_text(r->method));
    push_field(frame, bytes_of_text(r->url));
    push_u32(frame, r->headers.count);
    EACH (header, r->headers) {
        push_field(frame, bytes_of_text(header->first));
        push_field(frame, bytes_of_text(header->second));
    }
    push_field(frame, r->body);
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_Native_takeHttpRequests(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || !s->http || !s->http->started.count)
        return nullptr;
    uint64_t size = 4;
    EACH (pending, s->http->started) {
        const struct api_work_unit *r = &pending->request;
        // One id, one timeout and four length prefixes per request.
        size += 28ull + r->method.length + r->url.length + r->body.count;
        EACH (header, r->headers)
            size += 8ull + header->first.length + header->second.length;
    }
    struct u8_list frame;
    if (!allocate_frame(env, size, &frame))
        return nullptr;
    push_u32(&frame, s->http->started.count);
    EACH (pending, s->http->started)
        hybrid_http_request(&frame, pending->id, &pending->request, request_limit(s, pending->id));
    jbyteArray bytes = hybrid_bytes(env, frame);
    if (bytes)
        s->http->started = (struct pending_http_list){};
    return bytes;
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_Native_takeAbortedHttp(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || !s->http || !s->http->aborted.count)
        return nullptr;
    struct u8_list frame;
    if (!allocate_frame(env, 4 + 8ull * s->http->aborted.count, &frame))
        return nullptr;
    push_u32(&frame, s->http->aborted.count);
    EACH (id, s->http->aborted)
        push_u64(&frame, *id);
    jbyteArray bytes = hybrid_bytes(env, frame);
    if (bytes)
        s->http->aborted = (struct u64_list){};
    return bytes;
}

static bool read_length(struct u8_list *frame, uint32_t *value, struct slice *error) {
    if (frame->count < 4) {
        *error = TEXT("http.header-frame: truncated length");
        return false;
    }
    *value = 0;
    for (unsigned i = 0; i < 4; i++)
        *value |= (uint32_t)frame->at[i] << (8 * i);
    frame->at += 4;
    frame->count -= 4;
    return true;
}

static bool read_field(struct u8_list *frame, struct slice *field, struct slice *error) {
    uint32_t length;
    TRY(read_length(frame, &length, error));
    if (length > frame->count) {
        *error = TEXT("http.header-frame: truncated string");
        return false;
    }
    const char *text = (const char *)frame->at;
    if (!valid_utf8(text, length)) {
        *error = TEXT("http.header-frame: invalid UTF-8");
        return false;
    }
    *field = (struct slice){text, length};
    frame->at += length;
    frame->count -= length;
    return true;
}

bool hybrid_http_headers(struct u8_list frame, struct slice_slice_pair_list *out, struct slice *error) {
    if (!frame.count)
        return true;
    uint32_t count;
    TRY(read_length(&frame, &count, error));
    if (count > 256) {
        *error = format("http.header-frame: header count {} exceeds 256", count);
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        struct slice_slice_pair header;
        TRY(read_field(&frame, &header.first, error));
        TRY(read_field(&frame, &header.second, error));
        PUSH(out, header);
    }
    if (frame.count) {
        *error = TEXT("http.header-frame: trailing bytes");
        return false;
    }
    return true;
}

static bool finish_request(struct hybrid_session *s, uint64_t id, struct api_reply reply, jlong now) {
    struct exchange exchange;
    if (!s->http || !http_exchanges_remove(&s->http->exchanges, id, &exchange))
        return false;
    uint64_t now_ms = now < 0 ? 0 : (uint64_t)now;
    enum verdict verdict = loader_loader_data_capability_complete(&s->http->loader, &exchange, reply, now_ms);
    hybrid_pump_loader(s, now_ms);
    return verdict == VERDICT_QUEUED || verdict == VERDICT_ACCEPTED;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_completeHttp(JNIEnv *env, jclass, jlong handle,
                                                                  jlong id, jint status, jbyteArray headers,
                                                                  jbyteArray body, jlong now) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct api_reply reply = {.kind = API_REPLY_RESPONSE, .response.status = (uint16_t)status};
    if (!s || !hybrid_read_bytes(env, body, &reply.response.body))
        return false;
    if (headers) {
        struct u8_list bytes;
        if (!hybrid_read_bytes(env, headers, &bytes))
            return false;
        struct slice error;
        if (!hybrid_http_headers(bytes, &reply.response.headers, &error)) {
            hybrid_refuse(env, error);
            return false;
        }
    }
    return finish_request(s, (uint64_t)id, reply, now);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_failHttp(JNIEnv *env, jclass, jlong handle, jlong id,
                                                              jint kind, jstring message, jlong now) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct slice detail = TEXT("network error");
    if (!s || (message && !hybrid_read_string(env, message, &detail)))
        return false;
    enum api_failure_kind reason = kind == 1   ? API_FAILURE_KIND_REFUSED
                                   : kind == 2 ? API_FAILURE_KIND_TIMEOUT
                                               : API_FAILURE_KIND_NETWORK;
    struct api_reply reply = {.kind = API_REPLY_FAILED, .failed = {reason, detail}};
    return finish_request(s, (uint64_t)id, reply, now);
}
#endif
