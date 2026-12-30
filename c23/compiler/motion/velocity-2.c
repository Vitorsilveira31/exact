// motion/src/velocity.rs
#include "motion.h"

enum : size_t { CAPACITY = 16 };

// velocity.rs:68-73
void velocity_tracker_shift(struct velocity_tracker *self, struct motion_property_value offset) {
    EACH (sample, self->samples) {
        sample->second += offset.x;
        sample->third += offset.y;
    }
}

// velocity.rs:77-117
struct motion_property_value velocity_tracker_estimate(const struct velocity_tracker *self, double now) {
    if (isnan(now))
        return MOTION_PROPERTY_VALUE_ZERO;
    size_t len = self->samples.count;
    size_t start = 0;
    while (start < len) {
        struct f64_f64_f64_triple sample = self->samples.at[(self->head + start) & (CAPACITY - 1)];
        if (now - sample.first <= WINDOW)
            break;
        start++;
    }
    if (len - start < 2)
        return MOTION_PROPERTY_VALUE_ZERO;
    // Weighted least-squares slope; weight decays linearly with age.
    double sw = 0.0, st = 0.0, sx = 0.0, sy = 0.0;
    for (size_t i = start; i < len; i++) {
        struct f64_f64_f64_triple sample = self->samples.at[(self->head + i) & (CAPACITY - 1)];
        double w = 1.0 - (now - sample.first) / WINDOW;
        sw += w;
        st += w * sample.first;
        sx += w * sample.second;
        sy += w * sample.third;
    }
    double mt = st / sw, mx = sx / sw, my = sy / sw;
    double stt = 0.0, stx = 0.0, sty = 0.0;
    for (size_t i = start; i < len; i++) {
        struct f64_f64_f64_triple sample = self->samples.at[(self->head + i) & (CAPACITY - 1)];
        double w = 1.0 - (now - sample.first) / WINDOW;
        double dt = sample.first - mt;
        stt += w * dt * dt;
        stx += w * dt * (sample.second - mx);
        sty += w * dt * (sample.third - my);
    }
    if (stt <= 0.0)
        return MOTION_PROPERTY_VALUE_ZERO;
    return motion_property_value_new(stx / stt, sty / stt);
}
