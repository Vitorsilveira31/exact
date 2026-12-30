// loader/src/loaded.rs
#include "../core-engine/core-engine.h"

// loaded.rs:92-96
void loaded_loaded_core_engine_core_engine_callback_set_now(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t now) {
    if (now > self->now)
        self->now = now;
}

// loaded.rs:98-100
uint64_t loaded_loaded_core_engine_core_engine_callback_now(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    return self->now;
}

// loaded.rs:297-299
bool loaded_loaded_core_engine_core_engine_callback_open_kept(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct slice url, struct u8_list kept,
    struct slice *out, struct model_refusal *error) {
    return core_engine_core_engine_open_kept(&self->engine, url, kept, out, error);
}

// loaded.rs:301-303
struct u8_list_option loaded_loaded_core_engine_core_engine_callback_take_kept(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    return core_engine_core_engine_take_kept(&self->engine);
}
