// plan/analysis/src/surface_record.rs
#include "plan-analysis.h"

static bool render_scale_holds(double n) {
    return n > 0. && n <= 1.;
}

static bool max_fps_holds(double n) {
    return n >= 0. && n - trunc(n) == 0.;
}

static bool playback_rate_holds(double n) {
    return n >= 0. && isfinite(n);
}

// surface_record.rs:13-27
bool surface_record_shader_number(struct slice name, struct f64_option value, struct slice *error) {
    bool (*holds)(double);
    struct slice expected;
    if (slice_is(name, "renderScale")) {
        holds = render_scale_holds;
        expected = TEXT("a number above 0 and at most 1");
    } else if (slice_is(name, "maxFps")) {
        holds = max_fps_holds;
        expected = TEXT("a whole number of at least 0");
    } else if (slice_is(name, "playbackRate")) {
        holds = playback_rate_holds;
        expected = TEXT("a number of at least 0");
    } else {
        return true;
    }
    if (value.some && holds(value.value))
        return true;
    *error = format("{}: expected {}", name, expected);
    return false;
}
