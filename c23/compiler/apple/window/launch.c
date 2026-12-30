// apple/src/window/launch.rs
#include "../../base/host.h"
#include "../session-product.h"

#if EXACT_CORE_PRODUCT
// launch.rs:12-14
struct launch_app_handle_option launch_retain_app(void *raw) {
    struct launch_app_handle *handle = raw;
    if (!handle)
        return (struct launch_app_handle_option){};
    struct launch_app_handle copy = *handle;
    copy.product = SHARE(copy.product);
    return (struct launch_app_handle_option){true, copy};
}
#endif

#if EXACT_CORE_PRODUCT
// launch.rs:17-30
// Windows share the app's plan (LLP 1212.000 D1).
bool launch_window(const struct launch_app_handle *handle, uint64_t id, bool primary, bool rooted,
                   struct api_viewport viewport, struct measurer *platform, void (*wake)(void *context),
                   void *context, struct core_engine_core_engine *out, struct slice *error) {
    if (!window_product_window(handle->product, id, platform, viewport, out, error))
        return false;
    core_engine_core_engine_set_rooted(out, rooted);
    core_engine_core_engine_attach_app(out, SHARE(handle->product->app), primary, wake, context);
    return true;
}

// launch.rs:33-49
bool launch_styled_window(struct launch_app_handle handle, uint64_t id, bool primary, bool rooted,
                          struct api_viewport viewport, struct styled_platform *platform,
                          void (*wake)(void *context), void *context, struct core_engine_core_engine *out,
                          struct slice *error) {
    struct measurer *measure = session_styled_platform(platform);
    if (!launch_window(&handle, id, primary, rooted, viewport, measure, wake, context, out, error))
        return false;
#if EXACT_HOST_APPKIT
    if (handle.window_name.some)
        core_engine_core_engine_set_window_name(out, handle.window_name.value);
#endif
    return true;
}
#endif

#if EXACT_CORE_PRODUCT && EXACT_HOST_APPKIT
void *exact_app_for_window(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct launch_app_handle_option app = launch_retain_app(raw);
    struct slice name = {}, error = {};
    if (!app.some || !apple_read(bytes, len, &name, &error))
        return nullptr;
    app.value.window_name = (struct slice_option){true, slice_copy(name)};
    return hold(BOX(app.value));
}

// launch.rs:84-115
bool exact_app_protocol_window(void *raw, const uint8_t *bytes, size_t len,
                               const struct exact_window_candidate *candidates, size_t count,
                               uint64_t *recipient) {
    HOST_CALL;
    struct slice url = {};
    struct slice read_error = {};
    bool read_ok = apple_read(bytes, len, &url, &read_error);
    struct launch_app_handle *handle = raw;
    if (!handle || !read_ok || !recipient || (count && !candidates) || count > UINT32_MAX)
        return false;
    struct u64_slice_option_pair_list windows = {};
    for (size_t i = 0; i < count; i++) {
        const struct exact_window_candidate *row = &candidates[i];
        struct slice_option start = {};
        if (row->opening) {
            struct slice opening = {row->opening, (uint32_t)strlen(row->opening)};
            if (text_is_utf8(opening))
                start = (struct slice_option){true, opening};
        }
        PUSH(&windows, ((struct u64_slice_option_pair){row->id, start}));
    }
    struct slice error = {};
    struct u64_option id = {};
    if (!exact_app_inbound_window(handle->product->app, url, windows, &id, &error))
        return false;
    *recipient = id.some ? id.value : 0;
    return true;
}
#endif
