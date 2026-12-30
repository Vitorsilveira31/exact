// engine/core/src/layout_seam/env.rs
#include "../core.h"

static struct f32_x4 layout_regions_edges_or(const struct layout_regions *self, uint8_t region,
                                             struct f32_x4 safe_area);

// Whether a length is a finite number that is not negative.
static bool env_nonneg(float v) {
    return isfinite(v) && v >= 0.0f;
}

// env.rs:17-24
struct segment_rect segment_rect_new(float x, float y, float width, float height) {
    return (struct segment_rect){x, y, width, height};
}

// env.rs:27-33
bool segment_rect_is_valid(struct segment_rect self) {
    return isfinite(self.x) && isfinite(self.y) && isfinite(self.width) && isfinite(self.height)
           && self.width >= 0.0f && self.height >= 0.0f;
}

// env.rs:65-67
struct env_viewport_fold env_viewport_fold_default(void) {
    return env_viewport_fold_continuous();
}

// env.rs:72-86
struct env_viewport_fold env_viewport_fold_continuous(void) {
    // Every other field is zero: posture 0, no separation, no hinge and no segments.
    return (struct env_viewport_fold){.cols = 1, .rows = 1};
}

// env.rs:90-119
bool env_viewport_fold_validate(const struct env_viewport_fold *self, struct slice *error) {
    if (self->posture > 1) {
        *error = TEXT("viewport fold posture must be 0 (continuous) or 1 (folded)");
        return false;
    }
    if (self->cols == 0 || self->rows == 0) {
        *error = TEXT("viewport fold cols and rows must each be at least 1");
        return false;
    }
    uint32_t grid = (uint32_t)self->cols * self->rows;
    if (grid > 4) {
        *error = TEXT("viewport fold grid exceeds maximum 4 segments");
        return false;
    }
    if (grid == 1) {
        if (self->segment_count != 0) {
            *error = TEXT("1x1 viewport fold must carry 0 segments");
            return false;
        }
    } else if (self->segment_count != grid) {
        *error = TEXT("viewport fold segment_count must equal cols * rows");
        return false;
    }
    if (!isfinite(self->hinge_x) || !isfinite(self->hinge_w) || !isfinite(self->hinge_y)
        || !isfinite(self->hinge_h) || self->hinge_w < 0.0f || self->hinge_h < 0.0f) {
        *error = TEXT("viewport fold hinge coordinates must be finite and non-negative");
        return false;
    }
    struct segment_rect_list active = env_viewport_fold_active_segments(self);
    EACH (r, active) {
        if (!segment_rect_is_valid(*r)) {
            *error = TEXT("viewport fold segment rect must have finite non-negative dimensions");
            return false;
        }
    }
    return true;
}

// env.rs:122-125
struct segment_rect_list env_viewport_fold_active_segments(const struct env_viewport_fold *self) {
    uint32_t len = self->segment_count < 4 ? self->segment_count : 4;
    return (struct segment_rect_list){(struct segment_rect *)self->segments.at, len, 0};
}

// env.rs:128-135
struct segment_rect_option env_viewport_fold_segment(const struct env_viewport_fold *self, uint8_t x,
                                                     uint8_t y) {
    if (x >= self->cols || y >= self->rows)
        return (struct segment_rect_option){};
    uint32_t idx = (uint32_t)y * self->cols + x;
    struct segment_rect_list active = env_viewport_fold_active_segments(self);
    if (idx >= active.count)
        return (struct segment_rect_option){};
    return (struct segment_rect_option){true, active.at[idx]};
}

// env.rs:142-158
struct f32_f32_f32_triple_option env_viewport_fold_vertical_split_bounds(const struct env_viewport_fold *self,
                                                                         float viewport_width) {
    if (self->cols < 2 || !self->separating || !isfinite(viewport_width) || viewport_width <= 0.0f)
        return (struct f32_f32_f32_triple_option){};
    struct segment_rect_option left = env_viewport_fold_segment(self, 0, 0);
    struct segment_rect_option right = env_viewport_fold_segment(self, 1, 0);
    if (left.some && right.some && left.value.width > 0.0f && right.value.width > 0.0f
        && right.value.x >= left.value.x + left.value.width)
        return (struct f32_f32_f32_triple_option){true, {left.value.width, right.value.x, right.value.width}};
    if (self->hinge_x > 0.0f && self->hinge_x + self->hinge_w < viewport_width) {
        float right_x = self->hinge_x + self->hinge_w;
        float right_w = viewport_width - right_x;
        if (right_w > 0.0f)
            return (struct f32_f32_f32_triple_option){true, {self->hinge_x, right_x, right_w}};
    }
    return (struct f32_f32_f32_triple_option){};
}

// env.rs:174-179
struct layout_regions layout_regions_none(void) {
    return (struct layout_regions){};
}

// env.rs:181-186
struct layout_regions layout_regions_some(struct f32_x4_x5 edges) {
    return (struct layout_regions){true, edges};
}

// env.rs:189-194
bool layout_regions_validate(const struct layout_regions *self, struct slice *error) {
    if (self->present) {
        for (uint32_t band = 0; band < 5; band++) {
            for (uint32_t edge = 0; edge < 4; edge++) {
                if (!isfinite(self->edges.at[band].at[edge])) {
                    *error = TEXT("layout region inset must be finite");
                    return false;
                }
            }
        }
    }
    return true;
}

// env.rs:197-206
struct i32_x4_x5_option layout_regions_units(const struct layout_regions *self) {
    if (!self->present)
        return (struct i32_x4_x5_option){};
    struct i32_x4_x5 bands = {};
    for (uint32_t band = 0; band < 5; band++) {
        struct i32_x4_option units = env_layout_env_edges_units(self->edges.at[band]);
        if (!units.some)
            return (struct i32_x4_x5_option){};
        bands.at[band] = units.value;
    }
    return (struct i32_x4_x5_option){true, bands};
}

// env.rs:210-215
// Return the four `[top, right, bottom, left]` insets for `region` (`0..5`) when `present` is
// true, otherwise fall back to `safe_area`.
static struct f32_x4 layout_regions_edges_or(const struct layout_regions *self, uint8_t region,
                                             struct f32_x4 safe_area) {
    if (self->present && region < 5)
        return self->edges.at[region];
    return safe_area;
}

// env.rs:218-221
struct f32_option layout_regions_inset_or(const struct layout_regions *self, uint8_t region, uint8_t edge,
                                          struct f32_x4 safe_area) {
    struct f32_x4 edges = layout_regions_edges_or(self, region, safe_area);
    if (edge >= 4)
        return (struct f32_option){};
    return (struct f32_option){true, edges.at[edge]};
}

// env.rs:254-260
struct i32_x4_option env_layout_env_edges_units(struct f32_x4 edges) {
    struct i32_x4 out = {};
    for (uint32_t i = 0; i < 4; i++) {
        struct core_fault fault = {};
        if (!points_point_units(edges.at[i], &out.at[i], &fault))
            return (struct i32_x4_option){};
    }
    return (struct i32_x4_option){true, out};
}

// env.rs:263-265
struct i32_x4_option env_layout_env_safe_area_units(const struct env_layout_env *self) {
    return env_layout_env_edges_units(self->safe_area);
}

// env.rs:268-295
bool env_layout_env_validate(const struct env_layout_env *self, struct slice *error) {
    for (uint32_t i = 0; i < 4; i++) {
        if (!env_nonneg(self->safe_area.at[i])) {
            *error = TEXT("safe_area inset must be finite and non-negative");
            return false;
        }
    }
    for (uint32_t i = 0; i < 2; i++) {
        if (!env_nonneg(self->viewport.at[i])) {
            *error = TEXT("viewport dimension must be finite and non-negative");
            return false;
        }
    }
    if (!env_nonneg(self->keyboard_gap)) {
        *error = TEXT("keyboard_gap must be finite and non-negative");
        return false;
    }
    if (!env_nonneg(self->keyboard_height)) {
        *error = TEXT("keyboard_height must be finite and non-negative");
        return false;
    }
    const struct f32_x4_option lengths[] = {self->window_content, self->screen, self->titlebar_area};
    for (uint32_t i = 0; i < 3; i++) {
        if (!lengths[i].some)
            continue;
        for (uint32_t j = 0; j < 4; j++) {
            float v = lengths[i].value.at[j];
            if (!env_nonneg(v) || v > (float)INT32_MAX / 64.0f) {
                *error = TEXT("window, screen and title-bar lengths must be finite and non-negative");
                return false;
            }
        }
    }
    TRY(layout_regions_validate(&self->regions, error));
    return env_viewport_fold_validate(&self->fold, error);
}
