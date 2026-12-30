// scene/src/wheel_payload.rs
#include "scene.h"

#if EXACT_NATIVE
static bool wheel_payload_accumulate_wheel(struct slice previous, struct builder *incoming);
#endif

#if EXACT_NATIVE
// The next comma-separated field, as `str::split(',')` gives it; false past the last one.
static bool wheel_field_next(struct slice_list fields, uint32_t *at, struct slice *field) {
    if (*at >= fields.count)
        return false;
    *field = fields.at[(*at)++];
    return true;
}

// The next field, read as a number.
static bool wheel_number_next(struct slice_list fields, uint32_t *at, double *out) {
    struct slice field;
    if (!wheel_field_next(fields, at, &field))
        return false;
    struct f64_option n = wheel_payload_number(field);
    if (!n.some)
        return false;
    *out = n.value;
    return true;
}

static bool wheel_kind_same(struct wheel_kind a, struct wheel_kind b) {
    return a.discrete == b.discrete && a.mode == b.mode && a.flags == b.flags && a.momentum == b.momentum;
}
#endif

#if EXACT_NATIVE
// wheel_payload.rs:5-8
struct f64_option wheel_payload_number(struct slice field) {
    double n;
    if (!slice_f64(field, &n) || !isfinite((float)n))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}
#endif

#if EXACT_NATIVE
// wheel_payload.rs:10-12
struct slice_option wheel_payload_phase(struct slice field) {
    if (slice_in(field, "began", "changed", "ended", "cancelled"))
        return (struct slice_option){true, field};
    return (struct slice_option){};
}
#endif

#if EXACT_NATIVE
// wheel_payload.rs:23-39
struct history_swipe_payload_option history_swipe_payload_parse(struct slice value) {
    if (value.length > 256)
        return (struct history_swipe_payload_option){};
    struct slice_list fields = slice_split(value, TEXT(","));
    uint32_t at = 0;
    struct history_swipe_payload sample = {};
    struct slice field;
    if (!wheel_number_next(fields, &at, &sample.x) || !wheel_number_next(fields, &at, &sample.y)
        || !wheel_number_next(fields, &at, &sample.amount))
        return (struct history_swipe_payload_option){};
    if (!wheel_field_next(fields, &at, &field))
        return (struct history_swipe_payload_option){};
    struct slice_option phase = wheel_payload_phase(field);
    if (!phase.some)
        return (struct history_swipe_payload_option){};
    sample.phase = phase.value;
    if (!wheel_field_next(fields, &at, &sample.direction))
        return (struct history_swipe_payload_option){};
    bool in_range = sample.amount >= 0.0 && sample.amount <= 1.0;
    bool direction_ok = slice_in(sample.direction, "back", "forward");
    if (at != fields.count || !in_range || !direction_ok)
        return (struct history_swipe_payload_option){};
    return (struct history_swipe_payload_option){true, sample};
}
#endif

#if EXACT_NATIVE
// wheel_payload.rs:54-81
struct wheel_payload_option wheel_payload_parse(struct slice value) {
    if (value.length > 256)
        return (struct wheel_payload_option){};
    struct slice_list fields = slice_split(value, TEXT(","));
    uint32_t at = 0;
    struct wheel_payload sample = {};
    struct slice field;
    if (!wheel_number_next(fields, &at, &sample.x) || !wheel_number_next(fields, &at, &sample.y)
        || !wheel_number_next(fields, &at, &sample.dx) || !wheel_number_next(fields, &at, &sample.dy))
        return (struct wheel_payload_option){};
    if (!wheel_field_next(fields, &at, &field))
        return (struct wheel_payload_option){};
    if (slice_is(field, "0"))
        sample.mode = 0;
    else if (slice_is(field, "1"))
        sample.mode = 1;
    else
        return (struct wheel_payload_option){};
    if (!wheel_field_next(fields, &at, &field) || !slice_u8(field, &sample.flags) || sample.flags >= 16)
        return (struct wheel_payload_option){};
    if (!wheel_field_next(fields, &at, &field))
        return (struct wheel_payload_option){};
    if (slice_is(field, "none")) {
        sample.phase = TEXT("none");
    } else {
        struct slice_option phase = wheel_payload_phase(field);
        if (!phase.some)
            return (struct wheel_payload_option){};
        sample.phase = phase.value;
    }
    if (!wheel_field_next(fields, &at, &field))
        return (struct wheel_payload_option){};
    if (slice_is(field, "0"))
        sample.momentum = false;
    else if (slice_is(field, "1"))
        sample.momentum = true;
    else
        return (struct wheel_payload_option){};
    if (at != fields.count)
        return (struct wheel_payload_option){};
    return (struct wheel_payload_option){true, sample};
}
#endif

#if EXACT_NATIVE
// wheel_payload.rs:83-91
static struct wheel_kind_option wheel_payload_repeatable(const struct wheel_payload *self) {
    bool discrete = slice_is(self->phase, "none") && self->mode == 1 && !self->momentum;
    if (!slice_is(self->phase, "changed") && !discrete)
        return (struct wheel_kind_option){};
    return (struct wheel_kind_option){true, {discrete, self->mode, self->flags, self->momentum}};
}
#endif

#if EXACT_NATIVE
// wheel_payload.rs:176-194
// Only rewrite the incoming sample. A failed clock read must leave the tail intact.
static bool wheel_payload_accumulate_wheel(struct slice previous, struct builder *incoming) {
    struct wheel_payload_option a_sample = wheel_payload_parse(previous);
    struct wheel_payload_option b_sample = wheel_payload_parse(built(incoming));
    if (!a_sample.some || !b_sample.some)
        return false;
    struct wheel_payload a = a_sample.value, b = b_sample.value;
    struct wheel_kind_option kind = wheel_payload_repeatable(&b);
    if (!kind.some)
        return false;
    struct wheel_kind_option a_kind = wheel_payload_repeatable(&a);
    if (!a_kind.some || !wheel_kind_same(a_kind.value, kind.value))
        return false;
    double dx = a.dx + b.dx, dy = a.dy + b.dy;
    if (!isfinite((float)dx) || !isfinite((float)dy))
        return false;
    double x = b.x, y = b.y;
    uint8_t mode = b.mode, flags = b.flags;
    bool momentum = b.momentum;
    struct slice phase = kind.value.discrete ? TEXT("none") : TEXT("changed");
    // Debug formatting round-trips binary64 and bounds the length of tiny fractions.
    incoming->length = 0;
    put_format(incoming, "{:?},{:?},{:?},{:?},{},{},{},{}", x, y, dx, dy, (uint32_t)mode, (uint32_t)flags,
               phase, (uint32_t)momentum);
    return true;
}
#endif
