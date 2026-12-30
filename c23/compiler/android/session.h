// android/session/src/lib.rs, session.rs and ranges.rs. Every call runs inside HOST_CALL.
#ifndef EXACT_ANDROID_SESSION_H
#define EXACT_ANDROID_SESSION_H
#include "../base/common.h"

struct android_app;
struct android_session;
struct android_wake {
    void *context;
    void (*invoke)(void *);
    void (*release)(void *);
};

struct android_app *android_app_create(struct u8_list bytes, struct slice files, struct slice cache,
                                       struct slice *error);
void android_app_destroy(struct android_app *app);

// Consumes wake on both success and failure. Only the worker calls invoke.
struct android_session *android_session_create(struct android_app *app, uint64_t id, float width,
                                               float height, float density, float font_scale,
                                               const uint32_t palette[24], struct android_wake wake,
                                               struct slice *error);
void android_session_destroy(struct android_session *session);

// Keep the control record until the caller succeeds in making its direct buffer.
bool android_session_drain(struct android_session *session, struct u8_list *bytes, struct slice *error);
void android_session_drained(struct android_session *session);
bool android_session_range(struct android_session *session, uint64_t low, uint64_t high, int32_t array,
                           const uint8_t **address, size_t *length, struct slice *error);
bool android_session_acknowledge(struct android_session *session, uint64_t low, uint64_t high,
                                 uint64_t revision, uint32_t generation, uint64_t micros, bool ok,
                                 uint64_t *sequence, struct slice *error);
bool android_session_post_input(struct android_session *session, struct u8_list input, uint64_t *sequence,
                                struct slice *error);
#endif
