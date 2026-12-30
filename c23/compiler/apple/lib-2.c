// apple/src/lib.rs
#include "session-product.h"
#include "../base/host.h"

struct clipboard_forward {
    void (*emit)(void *, const uint8_t *, size_t);
    void *context;
};

// The text of Rust's `Utf8Error` for `text`, which is not valid UTF-8.
static struct slice utf8_error_text(struct slice text) {
    uint32_t at = 0;
    while (at < text.length) {
        uint8_t first = text.at[at];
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
            uint8_t next = text.at[at + k];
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
    return TEXT("");
}

// Records one call's outcome: its refusal when it failed.
static bool record_outcome(struct session_state_core_engine_core_engine *self, bool ok, struct slice error) {
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return session_state_core_engine_core_engine_record(self, result);
}

// The clipboard writer is called synchronously inside `take_clipboard_writes`.
#if APPLE_SESSION_CLIPBOARD_WRITER && !EXACT_APPLE_CANVAS
static void clipboard_forward_write(void *context, struct slice text) {
    const struct clipboard_forward *forward = context;
    forward->emit(forward->context, (const uint8_t *)text.at, text.length);
}

#endif

// lib.rs:506-512
bool session_state_core_engine_core_engine_post(struct session_state_core_engine_core_engine *self,
                                                struct api_event event) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(self, &loaded, &error);
    if (ok) {
        enum verdict verdict = loaded_loaded_core_engine_core_engine_callback_post(loaded, event);
        if (verdict != VERDICT_QUEUED) {
            ok = false;
            error = format("post {}; retry input when the queue has room", session_verdict_debug(verdict));
        }
    }
    return record_outcome(self, ok, error);
}

// lib.rs:516-661. Both callbacks use the same admission, link registry and initial navigation.
static bool boot_session(struct u8_list plan, uint64_t id, struct api_viewport viewport,
                         struct measurer *measure, struct links_registry registry,
                         apple_engine_selection select_engine,
                         struct session_state_core_engine_core_engine *out, struct slice *error) {
    if (EXACT_APPLE_CANVAS) {
        *error = TEXT("create this product with its selected canvas constructor");
        return false;
    }
    struct core_engine_core_engine engine = {};
    bool check_seek = !EXACT_CORE_PRODUCT && !registry.list_seek;
    TRY(apple_session_engine(plan, id, measure, viewport, check_seek, &engine, error));
#if !EXACT_CORE_PRODUCT && !EXACT_ANDROID
    links_registry_configure(&registry, &engine);
#endif
    if (select_engine)
        TRY(select_engine(&engine, error));
    return session_state_core_engine_core_engine_prepare(engine, registry.open_at_creation, out, error);
}

static void *create_session(struct u8_ref_size_pair bytes, uint64_t id, float width, float height,
                            float font, struct measurer *measure, void *links,
                            apple_engine_selection select_engine) {
#if EXACT_CORE_PRODUCT
    // For a fixed product a non-null handle only defers navigation to the host.
    struct links_registry registry = {.open_at_creation = !links};
#else
    struct links_registry registry = links_registry_take(links);
#endif
    struct session_state_core_engine_core_engine session = {};
    struct slice error = {};
    bool ok = false;
    if (!bytes.first || bytes.second == 0) {
        error = TEXT("empty plan; embed a compiled plan");
    } else if (bytes.second > UINT32_MAX) {
        error = TEXT("plan exceeds the 32-bit length limit");
    } else if (!measure) {
        error = TEXT("missing text measurer; supply the platform callback");
    } else {
        struct u8_list plan = {.at = (uint8_t *)bytes.first, .count = (uint32_t)bytes.second};
        struct api_viewport viewport = viewport_host_viewport(width, height, font);
        ok = boot_session(plan, id, viewport, measure, registry, select_engine, &session, &error);
    }
    if (!ok)
        session = session_state_core_engine_core_engine_failed(error);
    return hold(BOX(session));
}

void *apple_create(struct u8_ref_size_pair bytes, uint64_t id, float width, float height, float font,
                   void (*measure)(const uint8_t *, size_t, float, float, struct scene_metrics *),
                   void *links) {
    return apple_create_selected(bytes, id, width, height, font, measure, links, nullptr);
}

void *apple_create_selected(struct u8_ref_size_pair bytes, uint64_t id, float width, float height,
                            float font, void (*measure)(const uint8_t *, size_t, float, float,
                                                        struct scene_metrics *),
                            void *links, apple_engine_selection select_engine) {
    HOST_CALL;
    struct measurer *platform = nullptr;
    if (measure) {
        struct platform_measure *callback = BOX((struct platform_measure){measure});
        platform = session_plain_platform(BOX(platform_measure_as_api_platform(callback)));
    }
    return create_session(bytes, id, width, height, font, platform, links, select_engine);
}

void *apple_create_styled(struct u8_ref_size_pair bytes, uint64_t id, float width, float height, float font,
                          void (*measure)(const struct measure_run *, size_t,
                                          const struct measure_paragraph *, const uint8_t *, size_t, float,
                                          struct scene_metrics *),
                          void *links) {
    return apple_create_styled_selected(bytes, id, width, height, font, measure, links, nullptr);
}

void *apple_create_styled_selected(struct u8_ref_size_pair bytes, uint64_t id, float width, float height,
                                   float font, void (*measure)(const struct measure_run *, size_t,
                                                               const struct measure_paragraph *,
                                                               const uint8_t *, size_t, float,
                                                               struct scene_metrics *),
                                   void *links, apple_engine_selection select_engine) {
    HOST_CALL;
    struct measurer *platform = nullptr;
    if (measure) {
        struct platform_styled_measure *callback = BOX((struct platform_styled_measure){measure});
        platform = session_styled_platform(BOX(platform_styled_measure_as_styled_platform(callback)));
    }
    return create_session(bytes, id, width, height, font, platform, links, select_engine);
}

#if !EXACT_CORE_PRODUCT
bool session_state_core_engine_core_engine_boot_selected(
    bool, struct u8_list bytes, uint64_t id, struct api_viewport viewport, struct api_platform *measure,
    struct links_registry links, struct session_state_core_engine_core_engine *out, struct slice *error) {
    return boot_session(bytes, id, viewport, session_plain_platform(measure), links, nullptr, out, error);
}

bool session_state_core_engine_core_engine_boot_styled_selected(
    bool, struct u8_list bytes, uint64_t id, struct api_viewport viewport, struct styled_platform *measure,
    struct links_registry links, struct session_state_core_engine_core_engine *out, struct slice *error) {
    return boot_session(bytes, id, viewport, session_styled_platform(measure), links, nullptr, out, error);
}
#endif

// lib.rs:663-671
bool apple_read(const uint8_t *bytes, size_t len, struct slice *out, struct slice *error) {
    if (len == 0) {
        *out = TEXT("");
        return true;
    }
    if (len > UINT32_MAX) {
        *error = TEXT("UTF-8 input exceeds the 32-bit length limit");
        return false;
    }
    if (!bytes) {
        *error = TEXT("missing UTF-8 bytes; supply a string");
        return false;
    }
    struct slice text = {(const char *)bytes, (uint32_t)len};
    if (!text_is_utf8(text)) {
        *error = utf8_error_text(text);
        return false;
    }
    *out = text;
    return true;
}

// lib.rs:676-683
bool exact_session_press(void *raw, const struct scene_target *target) {
    HOST_CALL;
    struct api_event *input = BOX((struct api_event){.kind = API_EVENT_PRESS, .press = {target->node}});
    return session_state_core_engine_core_engine_post(
        raw,
        (struct api_event){.kind = API_EVENT_SHOWN, .shown = {target->revision, target->generation, input}});
}

// lib.rs:688-704
bool exact_session_text(void *raw, const struct scene_target *target, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    struct slice text = {};
    struct slice error = {};
    if (!apple_read(bytes, len, &text, &error))
        return record_outcome(s, false, error);
    struct api_event *input =
        BOX((struct api_event){.kind = API_EVENT_TEXT, .text = {target->node, slice_copy(text)}});
    return session_state_core_engine_core_engine_post(
        s,
        (struct api_event){.kind = API_EVENT_SHOWN, .shown = {target->revision, target->generation, input}});
}

// lib.rs:709-714
bool exact_session_take_delivery_check(struct session_state_core_engine_core_engine *raw) {
    HOST_CALL;
    return raw->engine.some && core_engine_core_engine_take_delivery_check(&raw->engine.value.engine);
}

// lib.rs:719-735
bool exact_session_delivery_checked(struct session_state_core_engine_core_engine *raw, uint8_t status,
                                    uint64_t seq, bool staged) {
    HOST_CALL;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(raw, &loaded, &error);
    if (ok) {
        if (core_engine_core_engine_delivery_checked(&loaded->engine, status, seq, staged)
            != VERDICT_ACCEPTED) {
            ok = false;
            error = TEXT("delivery state refused by exactDelivery()");
        } else {
            session_state_core_engine_core_engine_settler(raw, loaded);
        }
    }
    return record_outcome(raw, ok, error);
}

#if APPLE_SESSION_CLIPBOARD_WRITER && !EXACT_APPLE_CANVAS
// lib.rs:744-754
void exact_session_take_clipboard(struct session_state_core_engine_core_engine *raw, void *context,
                                  void (*emit)(void *, const uint8_t *, size_t)) {
    HOST_CALL;
    if (!raw || !raw->engine.some || !emit)
        return;
    struct clipboard_forward forward = {emit, context};
    core_engine_core_engine_take_clipboard_writes(&raw->engine.value.engine, clipboard_forward_write,
                                                  &forward);
}
#endif

#if EXACT_WAKELOCK && !EXACT_APPLE_CANVAS
// lib.rs:769-776
struct wake_record wake_record_read(struct core_engine_core_engine *engine) {
    struct wakelock state = core_engine_core_engine_wakelock(engine);
    return (struct wake_record){
        .incarnation = state.incarnation, .revision = state.revision, .held = state.held};
}

// lib.rs:784-791
bool exact_session_wakelock(struct session_state_core_engine_core_engine *raw, struct wake_record *out) {
    HOST_CALL;
    if (!raw || !raw->engine.some || !out)
        return false;
    *out = wake_record_read(&raw->engine.value.engine);
    return true;
}
#endif

#if EXACT_ORIENTATIONLOCK && !EXACT_APPLE_CANVAS
// lib.rs:811-830
bool exact_session_orientationlock(struct session_state_core_engine_core_engine *raw,
                                   struct orientation_sample sample, struct orientation *out) {
    HOST_CALL;
    if (!raw || !raw->engine.some || !out)
        return false;
    struct orientation_option state = core_engine_core_engine_observe_orientation(
        &raw->engine.value.engine, sample.manifest, sample.platform, sample.natural, sample.observed);
    if (!state.some)
        return false;
    *out = state.value;
    return true;
}
#endif

// lib.rs:849-860
void exact_session_take_haptics(struct session_state_core_engine_core_engine *raw, void *context,
                                void (*emit)(void *, uint8_t)) {
    HOST_CALL;
    if (!raw || !emit)
        return;
    if (raw->engine.some)
        core_engine_core_engine_take_haptics(&raw->engine.value.engine, emit, context);
}

// lib.rs:959-963
void *apple_exact_session_take(void *raw) {
    return exact_session_take(raw);
}

// lib.rs:1028-1028
void *exact_session_create(const uint8_t *bytes, size_t len, uint64_t id, float width, float height,
                           float font,
                           void (*measure)(const uint8_t *, size_t, float, float, struct scene_metrics *),
                           void *links) {
    return apple_create((struct u8_ref_size_pair){bytes, len}, id, width, height, font, measure, links);
}

// lib.rs:1077-1096
struct u8_list_option apple_bundled_plan(struct u8_list bytes) {
#if EXACT_HOST_APPKIT && EXACT_CORE_PRODUCT
    const uint8_t *exact_mac_bundled_plan(size_t *count);
    size_t count = 0;
    // The host returns either null or its permanent immutable buffer; borrow from it only on a complete match.
    const uint8_t *base = exact_mac_bundled_plan(&count);
    if (base == bytes.at && count == bytes.count)
        return (struct u8_list_option){true, {(uint8_t *)base, (uint32_t)count, (uint32_t)count}};
#endif
    (void)bytes;
    return (struct u8_list_option){};
}

#if !EXACT_ANDROID
// lib.rs:1164-1166
struct row_pair_config apple_default_row_pairs(void) {
    return ROW_PAIR_CONFIG_DEFAULT;
}
#endif

#if EXACT_CANVAS_IMAGES
// lib.rs:1190-1221
bool exact_session_image_sizes(void *raw, const struct natural_image_size *records, size_t n,
                               const uint8_t *arena, size_t len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    if (n == 0)
        return true;
    struct image_size_list decoded = {};
    struct slice error = {};
    if (!image_sizes_decode_image_sizes(records, n, arena, len, &decoded, &error))
        return record_outcome(s, false, error);
    enum verdict verdict = VERDICT_ENDED;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    if (session_state_core_engine_core_engine_engine(s, &loaded, &error)) {
        verdict = core_engine_core_engine_image_sizes(&loaded->engine, decoded);
        if (verdict == VERDICT_ACCEPTED)
            (void)core_engine_core_engine_run(&loaded->engine);
    }
    switch (verdict) {
    case VERDICT_ACCEPTED:
    case VERDICT_IDLE:
    case VERDICT_DROPPED:
        return record_outcome(s, true, error);
    default:
        return record_outcome(s, false,
                              format("image size {}; report positive finite dimensions for the shown source, "
                                     "or zero for a cleared one",
                                     session_verdict_debug(verdict)));
    }
}
#endif

// lib.rs:1315-1315
bool session_state_core_engine_core_engine_run(struct session_state_core_engine_core_engine *self) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(self, &loaded, &error);
    if (ok) {
        enum verdict verdict = loaded_loaded_core_engine_core_engine_callback_run(loaded);
        switch (verdict) {
        case VERDICT_ACCEPTED:
        case VERDICT_IDLE:
        case VERDICT_DROPPED:
            break;
        default:
            ok = false;
            error = core_engine_core_engine_turn_error(&loaded->engine, verdict);
            break;
        }
        session_state_core_engine_core_engine_settler(self, loaded);
    }
    return record_outcome(self, ok, error);
}
