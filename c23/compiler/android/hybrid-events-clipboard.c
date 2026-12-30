// android/hybrid/src/clipboard.rs and jni/clipboard.rs
#include "../base/flags.h"
#if EXACT_ANDROID && (ANDROID_CLIPBOARD_WRITER || ANDROID_CLIPBOARD_HTML)
#include "hybrid.h"
#endif

#if EXACT_ANDROID && ANDROID_CLIPBOARD_HTML
#include "../clipboard/clipboard.h"

// The linked module calls these even when the session has no text writer.
static jbyteArray clipboard_answer(
    JNIEnv *env, jbyteArray input,
    int32_t (*transform)(const uint8_t *, size_t, struct exact_clipboard_buffer *)) {
    HOST_CALL;
    struct u8_list bytes;
    if (!hybrid_read_bytes(env, input, &bytes))
        return nullptr;
    struct exact_clipboard_buffer output = {};
    int32_t status = input ? transform(bytes.at, bytes.count, &output) : EXACT_CLIPBOARD_STATUS_NULL_ARGUMENT;
    if (status != EXACT_CLIPBOARD_STATUS_OK) {
        jclass problem = (*env)->FindClass(env, "java/lang/IllegalArgumentException");
        if (problem) {
            (*env)->ThrowNew(env, problem, exact_clipboard_status_code(status));
            (*env)->DeleteLocalRef(env, problem);
        }
        return nullptr;
    }
    jbyteArray result = hybrid_bytes(env, (struct u8_list){output.ptr, (uint32_t)output.len, 0});
    exact_clipboard_buffer_free(&output);
    return result;
}

JNIEXPORT jbyteArray JNICALL Java_exact_modules_exact_1clipboard_ExactClipboardSanitizer_sanitizeHtml(
    JNIEnv *env, jclass, jbyteArray input) {
    return clipboard_answer(env, input, exact_clipboard_sanitize_html);
}

JNIEXPORT jbyteArray JNICALL Java_exact_modules_exact_1clipboard_ExactClipboardSanitizer_plainText(
    JNIEnv *env, jclass, jbyteArray input) {
    return clipboard_answer(env, input, exact_clipboard_plain_text);
}
#endif

#if EXACT_ANDROID && ANDROID_CLIPBOARD_WRITER
#include "../clipboard/writer.h"

struct hybrid_clipboard {
    uint64_t session, ticket;
    uint32_t generation;
    jlong lifecycle, account;
    struct slice_list pending;
    uint32_t next;
    struct clipboard_writer_option writer;
    struct u64_option request;
};

void hybrid_close_clipboard(struct hybrid_session *s) {
    if (s->clipboard && s->clipboard->writer.some)
        clipboard_writer_drop(&s->clipboard->writer.value);
    s->clipboard = nullptr;
}

static struct hybrid_clipboard *mount(struct hybrid_session *s, jlong lifecycle, jlong account) {
    const struct scene_header *h = &s->delta.snapshot.header;
    struct hybrid_clipboard *writes = s->clipboard;
    if (writes && writes->session == h->session && writes->generation == h->generation
        && writes->lifecycle == lifecycle && writes->account == account)
        return writes;
    // The old acknowledgement must not release a write issued on the new mount.
    uint64_t ticket = writes ? writes->ticket : 0;
    hybrid_close_clipboard(s);
    writes = NEW(struct hybrid_clipboard);
    writes->session = h->session;
    writes->generation = h->generation;
    writes->lifecycle = lifecycle;
    writes->account = account;
    writes->ticket = ticket;
    s->clipboard = writes;
    return writes;
}

static void enqueue(void *context, struct slice text) {
    struct hybrid_clipboard *writes = context;
    if ((writes->lifecycle & 1) && writes->account >= 0 && text.length <= MAX_CLIPBOARD_BYTES)
        PUSH(&writes->pending, slice_copy(text));
}

static struct slice_option begin_write(struct hybrid_clipboard *writes) {
    if (writes->request.some || writes->next == writes->pending.count)
        return (struct slice_option){};
    struct slice text = TAKE(&writes->pending.at[writes->next]);
    writes->next++;
    if (writes->next == writes->pending.count) {
        writes->next = 0;
        writes->pending.count = 0;
    }
    if (!writes->writer.some)
        writes->writer = clipboard_writer_open(writes->session, writes->generation, MODULES_TARGET_ANDROID, true);
    if (!writes->writer.some || writes->ticket == UINT64_MAX)
        return (struct slice_option){};
    writes->request = clipboard_writer_begin(&writes->writer.value, text, true);
    if (!writes->request.some)
        return (struct slice_option){};
    writes->ticket++;
    return (struct slice_option){true, text};
}

static void finish_write(struct hybrid_clipboard *writes, uint64_t ticket, jint outcome) {
    if (!writes || !writes->request.some || writes->ticket != ticket)
        return;
    struct unit_slice_result result = {.ok = outcome == 1};
    if (!result.ok)
        result.error = outcome == 2 ? IDENTITY_TOO_LARGE : TEXT("PASTEBOARD_WRITE_FAILED");
    clipboard_writer_finish_with(&writes->writer.value, writes->request.value, result);
    writes->request.some = false;
}

JNIEXPORT jstring JNICALL Java_exact_android_ClipboardNative_next(
    JNIEnv *env, jclass, jlong handle, jlong lifecycle, jlong account, jlongArray stamp) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || !stamp || (*env)->GetArrayLength(env, stamp) != 1)
        return nullptr;
    struct hybrid_clipboard *writes = mount(s, lifecycle, account);
    core_engine_core_engine_take_clipboard_writes(s->engine, enqueue, writes);
    struct slice_option next = begin_write(writes);
    jlong ticket = writes->request.some ? (jlong)writes->ticket : 0;
    (*env)->SetLongArrayRegion(env, stamp, 0, 1, &ticket);
    if (!next.some)
        return nullptr;
    jstring text = (*env)->ExceptionCheck(env) ? nullptr : hybrid_string(env, next.value);
    if (!text)
        finish_write(writes, writes->ticket, 0);
    return text;
}

JNIEXPORT void JNICALL Java_exact_android_ClipboardNative_finish(JNIEnv *, jclass, jlong handle,
                                                                 jlong ticket, jint outcome) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (s)
        finish_write(s->clipboard, (uint64_t)ticket, outcome);
}
#endif
