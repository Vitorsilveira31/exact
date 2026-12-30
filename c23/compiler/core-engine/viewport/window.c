// engine/core-engine/src/viewport/window.rs
#include "../core-engine.h"

// Defined in owner.c: `window::clearance` (window.rs:5-8).
struct safe_area_insets owner_window_clearance(struct safe_area_insets raw);

// window.rs:73-91
enum verdict core_engine_core_engine_resize_with_insets(struct core_engine_core_engine *self,
                                                        struct api_viewport viewport,
                                                        struct safe_area_insets insets) {
#if EXACT_HOST_APPKIT
    insets = owner_window_clearance(insets);
#endif
    // An exactViewport resource can read the edges without any linked inset style.
    if (self->window.env || self->window.points.some) {
        struct viewport_sample next = core_engine_core_engine_viewport_sample(self);
        next.width = viewport.width;
        next.height = viewport.height;
        next.font = viewport.font;
        next.safe_area = insets;
        float gap = window_state_layout_env(&self->window).keyboard_gap;
        return core_engine_core_engine_resize_placed_at(self, next, gap, (struct window_insets_option){},
                                                        (struct native_report_option){}, false);
    }
    self->log.resize_refused = (struct layout_refusal_key_option){};
    struct i32_x4_option values = env_layout_env_edges_units(viewport_inset_edges(insets));
    if (!values.some)
        return VERDICT_APP_REFUSED;
    return core_engine_core_engine_resize_viewport(true, self, viewport, values);
}

// window.rs:95-107
struct env_layout_env_native_snapshot_option_bool_triple window_state_geometry(
    const struct window_state *self) {
    struct env_layout_env env = window_state_layout_env(self);
    struct native_snapshot_option chain = {};
    if (self->env)
        chain = native_snapshot_option_clone(self->env->chain);
    bool keyboard_reported = self->env && self->env->keyboard_reported;
    return (struct env_layout_env_native_snapshot_option_bool_triple){env, chain, keyboard_reported};
}
