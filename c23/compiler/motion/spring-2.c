// motion/src/spring.rs
#include "motion.h"

static size_t saturating_size(double x) {
    if (!(x > 0.0))
        return 0;
    if (x >= 18446744073709551615.0)
        return SIZE_MAX;
    return (size_t)x;
}

// spring.rs:240-256
struct f64_x4_f64_x4_pair spring_config_sample_components(struct spring_config self, struct f64_x4 d,
                                                          struct f64_x4 v, double elapsed) {
    struct regime regime = regime_new(self);
    struct time_eval time = regime_at(regime, elapsed);
    struct f64_x4 moved = {}, speed = {};
    for (size_t i = 0; i < 4; i++) {
        if (d.at[i] != 0.0 || v.at[i] != 0.0) {
            struct spring_sample s =
                lane_sample_at(lane_new(regime, d.at[i], v.at[i]), time, self, d.at[i], v.at[i], elapsed);
            moved.at[i] = s.displacement;
            speed.at[i] = s.velocity;
        }
    }
    return (struct f64_x4_f64_x4_pair){moved, speed};
}

// spring.rs:260-282
void spring_config_push_component_frames(struct spring_config self, struct f64_x4 d, struct f64_x4 v,
                                         size_t count, void (*push)(void *context, struct f64_x4),
                                         void *context) {
    struct regime regime = regime_new(self);
    struct lane lanes[4] = {};
    bool present[4] = {};
    for (size_t i = 0; i < 4; i++) {
        present[i] = d.at[i] != 0.0 || v.at[i] != 0.0;
        if (present[i])
            lanes[i] = lane_new(regime, d.at[i], v.at[i]);
    }
    for (size_t n = 0; n < count; n++) {
        double t = (double)n / SAMPLE_RATE;
        struct time_eval time = regime_at(regime, t);
        struct f64_x4 moved = {};
        for (size_t i = 0; i < 4; i++)
            if (present[i])
                moved.at[i] = lane_sample_at(lanes[i], time, self, d.at[i], v.at[i], t).displacement;
        push(context, moved);
    }
}

// A value past f32::MAX rounds to infinity in Rust; a C cast of it is undefined. The threshold is
// f32::MAX plus half its last place: a value at or above it rounds away.
static double as_f32(double v) {
    if (fabs(v) >= 0x1p128 - 0x1p103)
        return copysign(INFINITY, v);
    return (float)v;
}

// spring.rs:432-455
struct f64_easing_pair spring_config_easing(struct spring_config self) {
    struct regime regime = regime_new(self);
    struct lane lane = lane_new(regime, 1.0, 0.0);
    double duration = lane_settle_time(lane, regime, self, 1.0, 0.0);
    size_t count = saturating_size(round(duration * SAMPLE_RATE));
    size_t frames_len = count + 1;
    size_t per_second = saturating_size(fmax(ceil(duration * 60.0), 1.0));
    size_t step = frames_len / per_second;
    if (step < 1)
        step = 1;
    struct linear_stop_list stops = {};
    for (size_t i = 0; i < count; i += step) {
        double t = (double)i / SAMPLE_RATE;
        double value = lane_sample_at(lane, regime_at(regime, t), self, 1.0, 0.0, t).displacement;
        struct linear_stop stop = {as_f32(t / duration), as_f32(1.0 - value)};
        PUSH(&stops, stop);
    }
    struct linear_stop last = {1.0, 1.0};
    PUSH(&stops, last);
    struct easing curve = {.kind = EASING_PIECEWISE_LINEAR, .piecewise_linear = stops};
    return (struct f64_easing_pair){duration, curve};
}
