// kernel/schema/src/gradient.rs
#include "schema.h"

// gradient.rs:6-17
struct f32_f32_pair_x2 gradient_line(struct f32_x2 arg0, struct f32_x2 arg1, bool corner) {
    float w = arg0.at[0], h = arg0.at[1];
    float x = arg1.at[0], y = arg1.at[1];
    float cx = w / 2.0f, cy = h / 2.0f;
    float dx, dy;
    if (corner) {
        float norm = w * w + h * h;
        float scale = norm == 0.0f ? 0.0f : w * h / norm;
        dx = x * h * scale;
        dy = y * w * scale;
    } else {
        float half = (w * fabsf(x) + h * fabsf(y)) / 2.0f;
        dx = x * half;
        dy = y * half;
    }
    return (struct f32_f32_pair_x2){{{cx - dx, cy - dy}, {cx + dx, cy + dy}}};
}

// gradient.rs:33-38
float gradient_length_resolve(struct gradient_length self, float side) {
    if (self.kind == GRADIENT_LENGTH_PX)
        return self.px;
    return side * self.percent / 100.0f;
}

// gradient.rs:77-104
struct f32_f32_pair_x2 radial_place(struct radial self, struct f32_x2 arg1, float (*hypot)(float, float)) {
    float w = arg1.at[0], h = arg1.at[1];
    float cx = gradient_length_resolve(self.at.at[0], w);
    float cy = gradient_length_resolve(self.at.at[1], h);
    if (self.size.kind == RADIAL_SIZE_RADII) {
        struct gradient_length_x2 radii = self.size.radii;
        float rx = gradient_length_resolve(radii.at[0], w);
        float ry = gradient_length_resolve(radii.at[1], h);
        return (struct f32_f32_pair_x2){{{cx, cy}, {rx, ry}}};
    }
    enum extent extent = self.size.extent;
    float left = fabsf(cx), right = fabsf(w - cx);
    float top = fabsf(cy), bottom = fabsf(h - cy);
    struct f32_f32_pair near = {fminf(left, right), fminf(top, bottom)};
    struct f32_f32_pair far = {fmaxf(left, right), fmaxf(top, bottom)};
    // An ellipse through the corner has the ratio of the side form.
    const float scale = sqrtf(2.0f);
    struct f32_f32_pair radii = {};
    if (self.circle) {
        float r = 0.0f;
        switch (extent) {
        case EXTENT_CLOSEST_SIDE:
            r = fminf(near.first, near.second);
            break;
        case EXTENT_FARTHEST_SIDE:
            r = fmaxf(far.first, far.second);
            break;
        case EXTENT_CLOSEST_CORNER:
            r = (hypot)(near.first, near.second);
            break;
        case EXTENT_FARTHEST_CORNER:
            r = (hypot)(far.first, far.second);
            break;
        }
        radii = (struct f32_f32_pair){r, r};
    } else {
        switch (extent) {
        case EXTENT_CLOSEST_SIDE:
            radii = near;
            break;
        case EXTENT_FARTHEST_SIDE:
            radii = far;
            break;
        case EXTENT_CLOSEST_CORNER:
            radii = (struct f32_f32_pair){near.first * scale, near.second * scale};
            break;
        case EXTENT_FARTHEST_CORNER:
            radii = (struct f32_f32_pair){far.first * scale, far.second * scale};
            break;
        }
    }
    return (struct f32_f32_pair_x2){{{cx, cy}, radii}};
}
