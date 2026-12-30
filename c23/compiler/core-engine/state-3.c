// engine/core-engine/src/state.rs
#include "core-engine.h"

// state.rs:466-468
struct model_refusal_option turn_log_resize_refusal(const struct turn_log *self) {
    if (!self->resize_refused.some)
        return (struct model_refusal_option){};
    return (struct model_refusal_option){true, viewport_layout_refusal(self->resize_refused.value)};
}

// state.rs:862-864
bool core_engine_core_engine_open_kept(struct core_engine_core_engine *self, struct slice url,
                                       struct u8_list kept, struct slice *out, struct model_refusal *error) {
    return core_engine_core_engine_open_kept_scoped(self, url, kept, (struct slice_option){}, out, error);
}

// state.rs:866-879
struct u8_list_option core_engine_core_engine_take_kept(struct core_engine_core_engine *self) {
    struct kept_store *store = self->kept;
    if (!store || !store->dirty)
        return (struct u8_list_option){};
    store->dirty = false;
    if (!store->image.entries.count)
        return (struct u8_list_option){true, {}};
    return (struct u8_list_option){true, kept_image_encode(&store->image)};
}
