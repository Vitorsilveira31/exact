// android/hybrid/src/app_http.rs and jni/app_http.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_APP_HTTP
#include "hybrid-app-transport.h"
#include "hybrid-frame.h"

enum http_step { HTTP_OPEN, HTTP_WRITE, HTTP_HEAD, HTTP_READ, HTTP_CLOSE, HTTP_FILE, HTTP_DATA };

static bool step(struct hybrid_http_client *client, enum http_step action, uint64_t id,
                 struct u8_list bytes, struct u8_list *out) {
    const struct hybrid_callback *handler = client->step;
    bool attached;
    JNIEnv *env = hybrid_attach(handler, &attached);
    if (!env)
        return false;
    // NewDirectByteBuffer needs a non-null address even for an empty buffer.
    uint8_t empty = 0;
    jobject data = (*env)->NewDirectByteBuffer(env, bytes.count ? bytes.at : &empty, bytes.count);
    jbyteArray result = nullptr;
    if (data)
        result = (*env)->CallObjectMethod(env, handler->receiver, handler->method, (jint)action, (jlong)id, data);
    bool ok = data && !(*env)->ExceptionCheck(env);
    if (!ok)
        result = nullptr;
    if (out)
        ok = result && hybrid_read_bytes(env, result, out);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        ok = false;
    }
    if (result)
        (*env)->DeleteLocalRef(env, result);
    if (data)
        (*env)->DeleteLocalRef(env, data);
    hybrid_detach(handler, attached);
    return ok;
}

void hybrid_http_wake(struct hybrid_http_client *client) {
    const struct hybrid_callback *wake = client->wake;
    if (!wake)
        return;
    bool attached;
    JNIEnv *env = hybrid_attach(wake, &attached);
    if (!env)
        return;
    (*env)->CallVoidMethod(env, wake->receiver, wake->method);
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    hybrid_detach(wake, attached);
}

static bool resolve(struct slice host, struct socket_address_list *out, struct file_error *error) {
    return socket_resolve(host, 0, out, error);
}

static bool open_hop(struct hybrid_http_client *client, const struct api_work_unit *request,
                     struct ip_address address, uint64_t length, uint64_t *hop, struct slice *error) {
    if (address.version != IP_V4 && address.version != IP_V6) {
        *error = TEXT("the HTTP request needs an address");
        return false;
    }
    uint64_t id = ++client->next;
    struct u8_list frame = {};
    // The length and address use network order. The nested request uses the host's little-endian frame.
    for (int shift = 56; shift >= 0; shift -= 8)
        PUSH(&frame, (uint8_t)(length >> shift));
    uint8_t size = address.version == IP_V4 ? 4 : 16;
    PUSH(&frame, size);
    for (uint8_t i = 0; i < size; ++i)
        PUSH(&frame, address.bytes[i]);
    push_u32(&frame, 1);
    struct api_work_unit head = *request;
    head.body = (struct u8_list){};
    hybrid_http_request(&frame, id, &head, 0);
    // Open registers a request without sending. Cancellation must never race ahead of registration.
    mutex_lock(client->lock);
    bool opened = u64_set_has(client->issued, client->ticket)
                  && step(client, HTTP_OPEN, id, frame, nullptr);
    if (opened)
        u64_u64_map_put(&client->hops, id, client->ticket);
    mutex_unlock(client->lock);
    if (!opened) {
        *error = TEXT("HTTP call cancelled");
        return false;
    }
    *hop = id;
    return true;
}

static bool write_body(struct hybrid_http_client *client, uint64_t hop, struct u8_list bytes) {
    while (bytes.count) {
        uint32_t size = bytes.count < 65536 ? bytes.count : 65536;
        struct u8_list part = {bytes.at, size, size}, result = {};
        if (!step(client, HTTP_WRITE, hop, part, &result))
            return false;
        bytes.at += size;
        bytes.count -= size;
    }
    return true;
}

static bool response_head(struct hybrid_http_client *client, uint64_t hop, uint16_t *status,
                          struct slice_slice_pair_list *headers, struct slice *error) {
    struct u8_list head = {};
    if (!step(client, HTTP_HEAD, hop, (struct u8_list){}, &head)) {
        *error = TEXT("HTTP call cancelled");
        return false;
    }
    *headers = (struct slice_slice_pair_list){};
    TRY(hybrid_http_headers(head, headers, error));
    if (!headers->count) {
        *error = TEXT("the HTTP client sent no status");
        return false;
    }
    struct slice_slice_pair first = headers->at[0];
    if (!slice_equal(first.first, TEXT(":status")) || !slice_u16(first.second, status)) {
        *error = first.second;
        return false;
    }
    REMOVE(headers, 0, 1);
    return true;
}

static bool read_body(struct hybrid_http_client *client, uint64_t hop, struct u8_list *bytes) {
    return step(client, HTTP_READ, hop, (struct u8_list){}, bytes);
}

static void close_hop(struct hybrid_http_client *client, uint64_t hop) {
    mutex_lock(client->lock);
    bool live = u64_u64_map_remove(&client->hops, hop, nullptr);
    mutex_unlock(client->lock);
    if (live)
        step(client, HTTP_CLOSE, hop, (struct u8_list){}, nullptr);
}

void hybrid_http_retire(struct hybrid_http_client *client, uint64_t ticket) {
    struct u64_list closing = {};
    mutex_lock(client->lock);
    u64_set_remove(&client->issued, ticket);
    EACH (hop, client->hops)
        if (hop->value == ticket)
            PUSH(&closing, hop->key);
    mutex_unlock(client->lock);
    EACH (id, closing)
        close_hop(client, *id);
}

#if EXACT_APP_UPLOAD
static bool resolve_file(struct hybrid_http_client *client, struct slice path, struct u8_list *file) {
    return step(client, HTTP_FILE, 0, bytes_of_text(path), file);
}
#endif
#if EXACT_APP_DOWNLOAD
static bool data_folder(struct hybrid_http_client *client, struct u8_list *path) {
    return step(client, HTTP_DATA, 0, (struct u8_list){}, path);
}
#endif

struct hybrid_http_transport hybrid_transport(struct hybrid_http_client *client) {
    return (struct hybrid_http_transport){
        .client = client, .resolve = resolve, .open = open_hop, .write = write_body,
        .head = response_head, .read = read_body, .close = close_hop,
#if EXACT_APP_UPLOAD
        .file = resolve_file,
#endif
#if EXACT_APP_DOWNLOAD
        .folder = data_folder,
#endif
    };
}
#endif
