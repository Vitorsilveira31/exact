// engine/api/src/lib.rs
#include "api.h"


// Both components of a point are finite.
static bool finite_pair(struct f32_x2 point) {
    return isfinite(point.at[0]) && isfinite(point.at[1]);
}

// lib.rs:93-99
bool api_observation_text(struct scene_observation record, struct u8_list value, struct slice *out,
                          enum verdict *error) {
    if (record.value_offset > value.count || record.value_count > value.count - record.value_offset) {
        *error = VERDICT_DROPPED;
        return false;
    }
    struct slice text = {(const char *)value.at + record.value_offset, record.value_count};
    if (!text_is_utf8(text)) {
        *error = VERDICT_DROPPED;
        return false;
    }
    *out = text;
    return true;
}

// lib.rs:327-334
bool mouse_release_valid(struct mouse_release self) {
    return self.detail > 0 && self.modifiers <= 15 && finite_pair(self.client)
           && (!self.border.some || finite_pair(self.border.value));
}

// lib.rs:422-424
double arrival_ms(struct arrival self) {
    return bits_double(~self.ingress_bits);
}

// lib.rs:427-429
struct f64_option arrival_observed_ms(struct arrival self) {
    if (isnan(self.observed_ms))
        return (struct f64_option){};
    return (struct f64_option){true, self.observed_ms};
}

// lib.rs:432-436
bool arrival_with_observation(struct arrival self, double observed_ms, struct arrival *out,
                              struct slice *error) {
    struct arrival checked;
    TRY(arrival_try_from_f64(observed_ms, &checked, error));
    self.observed_ms = observed_ms;
    *out = self;
    return true;
}

// lib.rs:449-451
bool arrival_equal(struct arrival self, struct arrival other) {
    struct f64_option a = arrival_observed_ms(self);
    struct f64_option b = arrival_observed_ms(other);
    return arrival_ms(self) == arrival_ms(other) && a.some == b.some && (!a.some || a.value == b.value);
}

// lib.rs:459-468
bool arrival_try_from_f64(double ms, struct arrival *out, struct slice *error) {
    if (isfinite(ms) && ms >= 0.) {
        *out = (struct arrival){.ingress_bits = ~double_bits(ms), .observed_ms = NAN};
        return true;
    }
    *error = TEXT("supply a finite reading on the session clock");
    return false;
}

// lib.rs:474-482
bool arrival_try_from_arrival_record(struct arrival_record record, struct arrival *out, struct slice *error) {
    if (record.kind == ARRIVAL_RECORD_INGRESS)
        return arrival_try_from_f64(record.ingress, out, error);
    struct arrival ingress;
    TRY(arrival_try_from_f64(record.observed.ingress_ms, &ingress, error));
    return arrival_with_observation(ingress, record.observed.observed_ms, out, error);
}

// lib.rs:486-494
struct arrival_record arrival_record_from_arrival(struct arrival arrival) {
    struct f64_option observed = arrival_observed_ms(arrival);
    if (observed.some)
        return (struct arrival_record){.kind = ARRIVAL_RECORD_OBSERVED,
                                       .observed = {arrival_ms(arrival), observed.value}};
    return (struct arrival_record){.kind = ARRIVAL_RECORD_INGRESS, .ingress = arrival_ms(arrival)};
}

// lib.rs:498-500
double f64_from_arrival(struct arrival arrival) {
    return arrival_ms(arrival);
}

// lib.rs:687-696
struct slice_option api_valid_call_failure_code(struct slice code) {
    if (!code.length || code.length > MAX_CALL_FAILURE_CODE_BYTES)
        return (struct slice_option){};
    // An ASCII graphic byte is 0x21 to 0x7E.
    for (uint32_t i = 0; i < code.length; i++) {
        unsigned char b = (unsigned char)code.at[i];
        if (b < 0x21 || b > 0x7e)
            return (struct slice_option){};
    }
    return (struct slice_option){true, code};
}

// lib.rs:708-714
struct api_call_failure api_call_failure_new(enum api_call_failure_kind kind, struct slice message) {
    return (struct api_call_failure){kind, message, {}};
}

// lib.rs:718-729
struct api_call_failure api_call_failure_with_source_code(enum api_call_failure_kind kind,
                                                          struct slice message,
                                                          struct slice_option source_code) {
    if (source_code.some && !api_valid_call_failure_code(source_code.value).some)
        source_code = (struct slice_option){};
    return (struct api_call_failure){kind, message, source_code};
}

// lib.rs:733-738
struct slice api_call_failure_failure_code(const struct api_call_failure *self) {
    if (self->source_code.some && api_valid_call_failure_code(self->source_code.value).some)
        return self->source_code.value;
    return TEXT("error");
}

// lib.rs:986-988
bool api_no_frame(double frame_ms) {
    return frame_ms == 0.;
}

// lib.rs:1229-1229
const uint32_t WINDOW_INSETS_DISPLAY = 0b111u | (0b11u << 19);
