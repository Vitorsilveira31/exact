// apple/src/window.rs
#include "../base/host.h"
#include "window-entries.h"
#include "session-product.h"

// window.rs:26-36
struct wake_box wake_box_new(void *ctx, void (*wake)(void *), void (*drop_fn)(void *)) {
    return (struct wake_box){(size_t)(uintptr_t)ctx, wake, drop_fn};
}

// window.rs:46-50
void wake_box_drop(struct wake_box *self) {
    if (self->drop_fn)
        self->drop_fn((void *)(uintptr_t)self->ctx);
}

// window.rs:78-85
const uint8_t *window_write_target_id_out(struct session_state_core_engine_core_engine *s,
                                          struct slice_option target, size_t *len) {
    if (!target.some || !target.value.length)
        return window_borrowed_bytes((struct u8_list_option){}, len);
    struct u8_list bytes = session_state_core_engine_core_engine_output(s, target.value);
    return window_borrowed_bytes((struct u8_list_option){true, bytes}, len);
}

// window.rs:87-90
const uint8_t *window_borrowed_bytes(struct u8_list_option bytes, size_t *len) {
    if (!bytes.some) {
        *len = 0;
        return nullptr;
    }
    *len = bytes.value.count;
    return bytes.value.at;
}

// window.rs:93-97
void window_set_out_bool(bool *out, bool value) {
    if (out)
        *out = value;
}

// window.rs:93-97
void window_set_out_size(size_t *out, size_t value) {
    if (out)
        *out = value;
}

// window.rs:93-97
void window_set_out_u64(uint64_t *out, uint64_t value) {
    if (out)
        *out = value;
}

// window.rs:93-97
void window_set_out_u8_ref(const uint8_t **out, const uint8_t *value) {
    if (out)
        *out = value;
}

// window.rs:101-148
uint32_t window_write_window_intent_out(struct window_io *io, struct window_intent_option intent,
                                        const uint8_t **url_out, size_t *url_len_out,
                                        const uint8_t **target_out, size_t *target_len_out, bool *flag_out,
                                        uint64_t *epoch_out) {
    window_set_out_u8_ref(url_out, nullptr);
    window_set_out_size(url_len_out, 0);
    window_set_out_u8_ref(target_out, nullptr);
    window_set_out_size(target_len_out, 0);
    window_set_out_bool(flag_out, false);
    window_set_out_u64(epoch_out, 0);
    if (!intent.some)
        return 0;
    switch (intent.value.kind) {
    case WINDOW_INTENT_OPEN:
        io->intent_url = intent.value.open.url;
        io->intent_target =
            intent.value.open.target_id.some ? intent.value.open.target_id.value : (struct slice){};
        window_set_out_u8_ref(url_out, (const uint8_t *)io->intent_url.at);
        window_set_out_size(url_len_out, io->intent_url.length);
        if (io->intent_target.length) {
            window_set_out_u8_ref(target_out, (const uint8_t *)io->intent_target.at);
            window_set_out_size(target_len_out, io->intent_target.length);
        }
        window_set_out_bool(flag_out, intent.value.open.reuse);
        window_set_out_u64(epoch_out, intent.value.open.issued_epoch);
        return 1;
    case WINDOW_INTENT_CLOSE:
        window_set_out_bool(flag_out, intent.value.close.force);
        window_set_out_u64(epoch_out, intent.value.close.issued_epoch);
        return 2;
    }
    UNREACHABLE("every window intent is open or close");
}

// window.rs:151-162
const uint8_t *window_write_export_nav_out(struct session_state_core_engine_core_engine *s,
                                           struct u8_list_option exported, size_t *len) {
    if (!exported.some || !exported.value.count)
        return window_borrowed_bytes((struct u8_list_option){}, len);
    struct window_io *io = session_state_core_engine_core_engine_window_io(s);
    io->nav_bytes = exported.value;
    return window_borrowed_bytes((struct u8_list_option){true, io->nav_bytes}, len);
}

// window.rs:246-252
bool window_initial_location(const uint8_t *bytes, size_t len, struct slice_option *out,
                             struct slice *error) {
    if (!bytes || !len) {
        *out = (struct slice_option){};
        return true;
    }
    struct slice text = {};
    if (!apple_read(bytes, len, &text, error))
        return false;
    *out = (struct slice_option){true, text};
    return true;
}

// window.rs:287-313
void *exact_app_create(const uint8_t *bytes, size_t len) {
    HOST_CALL;
    if (!bytes || !len || len > UINT32_MAX)
        return nullptr;
#if EXACT_CORE_PRODUCT
    struct u8_list plan = {(uint8_t *)copied(bytes, len), (uint32_t)len, (uint32_t)len};
    struct plan_input input = {};
    struct slice error = {};
    if (!core_product_decode(session_inspection_tables(), plan, false, &input, &error))
        return nullptr;
#if EXACT_HOST_APPKIT
    struct launch_app_handle app = {.product = BOX(window_product_new(input)), .window_name = {}};
#else
    struct launch_app_handle app = {.product = BOX(window_product_new(input))};
#endif
    struct launch_app_handle *handle = BOX(app);
    return hold(handle);
#else
    // Without the core product the handle keeps a copy of the plan's bytes.
    struct app_handle *handle = BOX((struct app_handle){{(uint8_t *)copied(bytes, len), len, len}});
    return hold(handle);
#endif
}

// window.rs:318-322
void exact_app_destroy(void *raw) {
    HOST_CALL;
    if (raw) {
        let_go(raw);
        collect_soon();
    }
}

// window.rs:328-350
uint64_t exact_app_find_window_by_target(void *raw, const uint8_t *target_ptr, size_t target_len) {
    HOST_CALL;
    if (!raw || !target_ptr || !target_len)
        return 0;
    struct slice target = {};
    struct slice error = {};
    if (!apple_read(target_ptr, target_len, &target, &error))
        return 0;
#if EXACT_CORE_PRODUCT
    struct launch_app_handle *handle = raw;
    struct u64_option found = exact_app_own_find_window_by_target(handle->product->app, target);
    return found.some ? found.value : 0;
#else
    // Without the core product no window is live, so every target is absent.
    (void)target;
    return 0;
#endif
}

// window.rs:355-361
uint64_t exact_app_auth_epoch(void *_raw) {
    HOST_CALL;
#if EXACT_CORE_PRODUCT
    struct launch_app_handle *handle = _raw;
    if (handle)
        return exact_app_own_auth_epoch(handle->product->app);
#else
    (void)_raw;
#endif
    return 0;
}

// window.rs:367-373
uint8_t exact_app_scheme(void *_raw) {
    HOST_CALL;
#if EXACT_CORE_PRODUCT
    struct launch_app_handle *handle = _raw;
    if (handle)
        return exact_app_app_scheme(handle->product->app);
#else
    (void)_raw;
#endif
    return 0;
}
