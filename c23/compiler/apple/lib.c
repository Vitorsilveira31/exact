// apple/src/lib.rs
#include "carrier.h"
#include "../base/host.h"
#include <stdio.h>
#if EXACT_IOS_DEVELOPMENT
#include <syslog.h>
#endif

// The Debug text of a refusal's reason.
static struct slice session_reason_debug(enum reason reason) {
    switch (reason) {
    case REASON_TABLE:
        return TEXT("Table");
    case REASON_SYNTAX:
        return TEXT("Syntax");
    case REASON_ESCAPE:
        return TEXT("Escape");
    case REASON_UTF8:
        return TEXT("Utf8");
    case REASON_UNKNOWN_ROUTE:
        return TEXT("UnknownRoute");
    case REASON_UNKNOWN_PARAMETER:
        return TEXT("UnknownParameter");
    case REASON_DUPLICATE:
        return TEXT("Duplicate");
    case REASON_MISSING:
        return TEXT("Missing");
    case REASON_TYPE:
        return TEXT("Type");
    case REASON_PLACEMENT:
        return TEXT("Placement");
    case REASON_LIMIT:
        return TEXT("Limit");
    }
    UNREACHABLE("reason");
}

// The Debug text of a model refusal, as `{:?}` writes it.
static struct slice session_refusal_debug(const struct model_refusal *refusal) {
    struct builder b = {};
    put_format(&b, "Refusal {{ reason: {}, detail: {:?}, fix: {:?} }}", session_reason_debug(refusal->reason),
               refusal->detail, refusal->fix);
    return built(&b);
}

// The session's hook ran by `settler` when it has nothing to run.
static void session_no_settle(struct loaded_loaded_core_engine_core_engine_callback *loaded) {
    (void)loaded;
}

// The turn count of a loaded engine: its next turn index.
static size_t session_turn_count(struct core_engine_core_engine *engine) {
    return core_engine_core_engine_next_turn_index(engine);
}

// lib.rs:112-117
// Runs the session's hook; a forgetting session then leaves the engine its newest record.
void turn_retention_settle(enum turn_retention self,
                           struct loaded_loaded_core_engine_core_engine_callback *loaded,
                           void (*hook)(struct loaded_loaded_core_engine_core_engine_callback *)) {
    hook(loaded);
    if (self == TURN_RETENTION_FORGETTING)
        loaded_loaded_core_engine_core_engine_callback_forget_turns(
            loaded, loaded_loaded_core_engine_core_engine_callback_next_turn_index(loaded));
}

// lib.rs:123-132
struct scene_metrics platform_measure_measure(const struct platform_measure *self, struct slice text,
                                              float size, float width) {
    struct scene_metrics m = {NAN, NAN, NAN};
    // The platform lends the callback until the session closes.
    self->value((const uint8_t *)text.at, text.length, size, width, &m);
    return m;
}

// lib.rs:168-179
struct slice apple_strip_app_scheme(struct slice original) {
    struct slice scheme;
    if (slice_split_once(original, TEXT(":"), &scheme, nullptr) && !slice_contains(scheme, TEXT("/"))
        && !slice_equal_ignore_case(scheme, TEXT("http")) && !slice_equal_ignore_case(scheme, TEXT("https")))
        return url_location_of(original);
    return original;
}

// lib.rs:183-188
bool apple_validate_live_clock_sample(double sample, double *out, struct slice *error) {
    if (!isfinite(sample)) {
        *error = TEXT("live clock returned a non-finite timestamp; supply finite monotonic milliseconds");
        return false;
    }
    *out = sample;
    return true;
}

// lib.rs:197-199
bool session_state_core_engine_core_engine_prepare(struct core_engine_core_engine engine, bool open,
                                                   struct session_state_core_engine_core_engine *out,
                                                   struct slice *error) {
    return session_state_core_engine_core_engine_prepare_with_url(
        engine, open ? (struct slice_option){true, TEXT("/")} : (struct slice_option){}, out, error);
}

// lib.rs:201-226
struct session_state_core_engine_core_engine session_state_core_engine_core_engine_new(
    struct loaded_loaded_core_engine_core_engine_callback_option engine, struct slice error,
    struct i64_option clock_origin) {
    return (struct session_state_core_engine_core_engine){
        .engine = engine,
        .error = error,
        .clock_origin = clock_origin,
        .settle = session_no_settle,
        .turns = TURN_RETENTION_FORGETTING,
    };
}

// lib.rs:229-245
bool session_state_core_engine_core_engine_prepare_with_url(struct core_engine_core_engine engine,
                                                            struct slice_option open_url,
                                                            struct session_state_core_engine_core_engine *out,
                                                            struct slice *error) {
#if APPLE_SESSION_IBEX_CARRIER
    struct i64_option clock_origin = {true, clock_monotonic()};
#else
    struct i64_option clock_origin = {};
#endif
    struct loaded_loaded_core_engine_core_engine_callback loaded =
        loaded_loaded_core_engine_core_engine_callback_with_counter(engine, (struct faults){}, APPLE_BODY_CEILING,
                                                                    session_turn_count);
    if (open_url.some) {
        struct slice opened;
        struct model_refusal refusal;
        if (!loaded_loaded_core_engine_core_engine_callback_open(&loaded, open_url.value, &opened,
                                                                 &refusal)) {
            *error = session_refusal_debug(&refusal);
            core_engine_core_engine_drop(&loaded.engine);
            loader_loader_data_capability_drop(&loaded.loader);
            return false;
        }
    }
    *out = session_state_core_engine_core_engine_new(
        (struct loaded_loaded_core_engine_core_engine_callback_option){true, loaded}, (struct slice){},
        clock_origin);
    return true;
}

// lib.rs:248-255
struct session_state_core_engine_core_engine session_state_core_engine_core_engine_failed(
    struct slice error) {
    return session_state_core_engine_core_engine_new(
        (struct loaded_loaded_core_engine_core_engine_callback_option){}, error, (struct i64_option){});
}

// A platform adapter lends its reply bytes until the next session output.
struct u8_list session_state_core_engine_core_engine_output(
    struct session_state_core_engine_core_engine *self, struct slice value) {
    self->output = value;
    return bytes_of_text(self->output);
}

// lib.rs:276-278
struct window_io *session_state_core_engine_core_engine_window_io(
    struct session_state_core_engine_core_engine *self) {
    return &self->window_io;
}

// lib.rs:327-329
double session_state_core_engine_core_engine_uptime_at_zero(
    struct session_state_core_engine_core_engine *self) {
    return self->uptime_at_zero.some ? self->uptime_at_zero.value : 0.;
}

// lib.rs:332-355
// Borrow the session engine exclusively for one platform turn.
bool session_state_core_engine_core_engine_engine(struct session_state_core_engine_core_engine *self,
                                                  struct loaded_loaded_core_engine_core_engine_callback **out,
                                                  struct slice *error) {
    // The host's next call after a refused reply comes here. `exact dev macos` shows stderr.
#if EXACT_MACOS && (EXACT_NAMES_ISSUERS || EXACT_CORE_DEVELOPMENT)
    while (self->engine.some) {
        struct slice_option why = core_engine_core_engine_next_limit(&self->engine.value.engine);
        if (!why.some)
            break;
        fprintf(stderr, "exact-macos refusal: %.*s\n", (int)why.value.length, why.value.at);
    }
#endif
    // `exact dev ios` shows this log.
#if EXACT_IOS_DEVELOPMENT
    while (self->engine.some) {
        struct slice_option why = core_engine_core_engine_next_limit(&self->engine.value.engine);
        if (!why.some)
            break;
        syslog(4, "Exact refused: %.*s", (int)why.value.length, why.value.at);
    }
#endif
    if (self->engine.some) {
        *out = &self->engine.value;
        return true;
    }
    *error = self->error.length ? self->error : TEXT("session did not boot; recreate it with a valid plan");
    return false;
}

// lib.rs:369-378
bool session_state_core_engine_core_engine_resize(struct session_state_core_engine_core_engine *self,
                                                  float width, float height, float font,
                                                  struct slice *error) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    if (!session_state_core_engine_core_engine_engine(self, &loaded, error))
        return false;
    enum verdict v = loaded_loaded_core_engine_core_engine_callback_resize(
        loaded, viewport_host_viewport(width, height, font));
    if (v == VERDICT_ACCEPTED)
        return true;
    *error = format("resize {}; supply positive finite viewport and body font", session_verdict_debug(v));
    return false;
}

struct slice apple_open_refusal(struct slice original, const struct model_refusal *refusal) {
    return format("unknown location {}: {}; open exact3:///", original, session_refusal_debug(refusal));
}

// lib.rs:380-390
bool session_state_core_engine_core_engine_open(struct session_state_core_engine_core_engine *self,
                                                struct slice original) {
    struct slice url = apple_strip_app_scheme(original);
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct unit_slice_result result = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(self, &loaded, &result.error)) {
        result.ok = false;
    } else {
        struct slice opened;
        struct model_refusal refusal;
        if (!loaded_loaded_core_engine_core_engine_callback_open(loaded, url, &opened, &refusal)) {
            result = (struct unit_slice_result){.ok = false, .error = apple_open_refusal(original, &refusal)};
        } else {
            session_state_core_engine_core_engine_settler(self, loaded);
        }
    }
    return session_state_core_engine_core_engine_record(self, result);
}

// lib.rs:392-400
// # Safety
// `url` is readable for `len` bytes when non-null.
bool session_state_core_engine_core_engine_open_bytes(
    struct session_state_core_engine_core_engine *self, const uint8_t *url, size_t len) {
    struct slice text, error;
    if (apple_read(url, len, &text, &error))
        return session_state_core_engine_core_engine_open(self, text);
    return session_state_core_engine_core_engine_record(
        self, (struct unit_slice_result){.ok = false, .error = error});
}

// lib.rs:403-416
bool session_state_core_engine_core_engine_run_recorded(
    struct session_state_core_engine_core_engine *self,
    enum verdict (*run)(void *context, struct loaded_loaded_core_engine_core_engine_callback *),
    void *context, struct verdict_bool_pair *out, struct slice *error) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    if (!session_state_core_engine_core_engine_engine(self, &loaded, error))
        return false;
    uint64_t before = core_engine_core_engine_next_turn_index(&loaded->engine);
    enum verdict verdict = run(context, loaded);
    bool recorded = core_engine_core_engine_next_turn_index(&loaded->engine) != before;
    if (recorded)
        session_state_core_engine_core_engine_settler(self, loaded);
    *out = (struct verdict_bool_pair){verdict, recorded};
    return true;
}

// lib.rs:419-422
void session_state_core_engine_core_engine_settler(
    struct session_state_core_engine_core_engine *self,
    struct loaded_loaded_core_engine_core_engine_callback *arg1) {
    turn_retention_settle(self->turns, arg1, self->settle);
}

// lib.rs:425-427
void session_state_core_engine_core_engine_keep_turns(
    struct session_state_core_engine_core_engine *self) {
    self->turns = TURN_RETENTION_KEEPING;
}

// lib.rs:439-443
void session_state_core_engine_core_engine_finish_reading_turns(
    struct session_state_core_engine_core_engine *self) {
    if (self->turns == TURN_RETENTION_READING)
        self->turns = TURN_RETENTION_FORGETTING;
}

// lib.rs:445-454
bool session_state_core_engine_core_engine_record(struct session_state_core_engine_core_engine *self,
                                                  struct unit_slice_result result) {
    if (!result.ok) {
        self->error = result.error;
        return false;
    }
    self->error = (struct slice){};
    return true;
}

// lib.rs:457-463
bool session_state_core_engine_core_engine_record_acknowledgement(
    struct session_state_core_engine_core_engine *self, struct unit_slice_result result) {
    if (!result.ok)
        session_state_core_engine_core_engine_finish_reading_turns(self);
    return session_state_core_engine_core_engine_record(self, result);
}

// lib.rs:466-474
bool session_state_core_engine_core_engine_acknowledge_revision(
    struct session_state_core_engine_core_engine *self, struct acknowledgement ack) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct unit_slice_result r = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(self, &loaded, &r.error)) {
        r.ok = false;
    } else {
        enum verdict v = loaded_loaded_core_engine_core_engine_callback_acknowledge(loaded, ack);
        if (v != VERDICT_ACCEPTED) {
            r.ok = false;
            r.error =
                format("acknowledgement {}; acknowledge the revision presented", session_verdict_debug(v));
        }
    }
    return session_state_core_engine_core_engine_record_acknowledgement(self, r);
}

// lib.rs:477-483
bool session_state_core_engine_core_engine_refuse_revision(
    struct session_state_core_engine_core_engine *self, struct acknowledgement ack) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct unit_slice_result r = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(self, &loaded, &r.error)) {
        r.ok = false;
    } else {
        enum verdict v = loaded_loaded_core_engine_core_engine_callback_refuse(loaded, ack);
        if (v != VERDICT_ACCEPTED) {
            r.ok = false;
            r.error = format("refusal {}; refuse the revision in flight", session_verdict_debug(v));
        }
    }
    return session_state_core_engine_core_engine_record(self, r);
}

// lib.rs:486-488
bool session_state_core_engine_core_engine_dismiss_modal(
    struct session_state_core_engine_core_engine *self, uint64_t modal_root_visit, uint32_t _count) {
    (void)_count;
    return session_state_core_engine_core_engine_post(
        self, (struct api_event){.kind = API_EVENT_DISMISS_MODAL, .dismiss_modal = {modal_root_visit}});
}

// lib.rs:491-494
struct u8_list session_state_core_engine_core_engine_error_output(
    struct session_state_core_engine_core_engine *self) {
    self->output = self->error;
    self->error = (struct slice){};
    return bytes_of_text(self->output);
}

// lib.rs:496-504
struct scene_revision_option session_state_core_engine_core_engine_take(
    struct session_state_core_engine_core_engine *self) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct scene_revision_option revision = {};
    struct slice error = {};
    if (session_state_core_engine_core_engine_engine(self, &loaded, &error)
        && loaded_loaded_core_engine_core_engine_callback_take_revision(loaded, &revision, &error))
        return revision;
    self->error = error;
    return (struct scene_revision_option){};
}
