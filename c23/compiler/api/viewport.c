// engine/api/src/viewport.rs
#include "api.h"

// viewport.rs:136-142
struct api_viewport viewport_sample_viewport(const struct viewport_sample *self) {
    return (struct api_viewport){.width = self->width, .height = self->height, .font = self->font};
}

// viewport.rs:145-158
struct viewport_layout_env viewport_sample_layout_env(const struct viewport_sample *self) {
    return (struct viewport_layout_env){
        .safe_area = {.at = {self->safe_area.top, self->safe_area.right, self->safe_area.bottom,
                             self->safe_area.left}},
        .viewport = {.at = {self->width, self->height}},
        .regions = self->regions,
        .fold = self->fold,
        .keyboard_height = self->keyboard_height,
    };
}

// viewport.rs:161-186
bool viewport_sample_validate(const struct viewport_sample *self, struct slice *error) {
    if (!isfinite(self->width) || !isfinite(self->height) || !isfinite(self->font) || self->width <= 0.0f
        || self->height <= 0.0f || self->font <= 0.0f) {
        *error = TEXT("viewport width, height, and font must be finite and positive");
        return false;
    }
    const float edges[4] = {self->safe_area.top, self->safe_area.right, self->safe_area.bottom,
                            self->safe_area.left};
    for (size_t i = 0; i < 4; i++) {
        if (!isfinite(edges[i]) || edges[i] < 0.0f) {
            *error = TEXT("safe area insets must be finite and non-negative");
            return false;
        }
    }
    if (!isfinite(self->keyboard_height) || self->keyboard_height < 0.0f) {
        *error = TEXT("keyboard_height must be finite and non-negative");
        return false;
    }
    TRY(layout_regions_validate(&self->regions, error));
    return env_viewport_fold_validate(&self->fold, error);
}
