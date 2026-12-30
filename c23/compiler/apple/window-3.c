// apple/src/window.rs
#include "window-entries.h"

// window.rs:38-42
void wake_box_call(const struct wake_box *self) {
    if (self->wake)
        self->wake((void *)(uintptr_t)self->ctx);
}

// window.rs:73-75
struct slice_option window_read_utf8_slice(const uint8_t *bytes, size_t len) {
    struct slice text = {};
    struct slice error = {};
    if (!apple_read(bytes, len, &text, &error))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// window.rs:66-70
struct slice_option window_read_optional_utf8(const uint8_t *bytes, size_t len) {
    struct slice_option text = window_read_utf8_slice(bytes, len);
    if (!text.some || !text.value.length)
        return (struct slice_option){};
    return text;
}

#if EXACT_APPLE_WORLD
// window.rs:166-181
const uint8_t *window_write_surface_args_out(struct session_state_core_engine_core_engine *s,
                                             struct u8_list_option_u32_option_pair arg1, size_t *len,
                                             uint32_t *pans_out) {
    if (pans_out)
        *pans_out = arg1.second.some ? arg1.second.value : 0;
    struct u8_list_option value = {};
    if (arg1.first.some) {
        struct window_io *io = session_state_core_engine_core_engine_window_io(s);
        io->surface_args = arg1.first.value;
        value = (struct u8_list_option){true, io->surface_args};
    }
    return window_borrowed_bytes(value, len);
}
#endif

#if EXACT_APPLE_WORLD
// window.rs:185-208
bool window_write_surface_message_out(struct session_state_core_engine_core_engine *s,
                                      struct slice_slice_pair_option message, const uint8_t **target_out,
                                      size_t *target_len_out, const uint8_t **text_out,
                                      size_t *text_len_out) {
    window_set_out_u8_ref(target_out, nullptr);
    window_set_out_size(target_len_out, 0);
    window_set_out_u8_ref(text_out, nullptr);
    window_set_out_size(text_len_out, 0);
    if (!message.some)
        return false;
    struct window_io *io = session_state_core_engine_core_engine_window_io(s);
    io->intent_target = message.value.first;
    io->intent_url = message.value.second;
    window_set_out_u8_ref(target_out, (const uint8_t *)io->intent_target.at);
    window_set_out_size(target_len_out, io->intent_target.length);
    window_set_out_u8_ref(text_out, (const uint8_t *)io->intent_url.at);
    window_set_out_size(text_len_out, io->intent_url.length);
    return true;
}
#endif
