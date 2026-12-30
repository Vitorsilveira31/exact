// exact-scene/out/motion.rs
#include "../scene.h"

// A refusal: the message is the error.
static bool wire_err(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

// The value of one base64 digit, or false for a character outside the alphabet.
static bool base64_value(char c, uint32_t *out) {
    uint8_t b = (uint8_t)c;
    if (b >= 'A' && b <= 'Z')
        *out = b - 'A';
    else if (b >= 'a' && b <= 'z')
        *out = b - 'a' + 26;
    else if (b >= '0' && b <= '9')
        *out = b - '0' + 52;
    else if (b == '+')
        *out = 62;
    else if (b == '/')
        *out = 63;
    else
        return false;
    return true;
}

// motion.rs:326-340
struct slice motion_encode_base64(struct u8_list bytes) {
    static const char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    struct builder b = {};
    for (uint32_t i = 0; i < bytes.count; i += 3) {
        uint32_t left = bytes.count - i;
        uint32_t b0 = bytes.at[i];
        uint32_t b1 = left > 1 ? bytes.at[i + 1] : 0;
        uint32_t b2 = left > 2 ? bytes.at[i + 2] : 0;
        uint32_t n = (b0 << 16) | (b1 << 8) | b2;
        put_byte(&b, TABLE[(n >> 18) & 0x3f]);
        put_byte(&b, TABLE[(n >> 12) & 0x3f]);
        put_byte(&b, left > 1 ? TABLE[(n >> 6) & 0x3f] : '=');
        put_byte(&b, left > 2 ? TABLE[n & 0x3f] : '=');
    }
    return built(&b);
}

// motion.rs:342-388
bool motion_decode_base64(struct slice input, struct u8_list *out, struct slice *error) {
    if (!input.length || input.length % 4)
        return wire_err(error, TEXT("invalid base64 motion wire length"));
    struct u8_list bytes = {};
    uint32_t chunks = input.length / 4;
    for (uint32_t idx = 0; idx < chunks; idx++) {
        const char *chunk = input.at + 4 * idx;
        bool last = idx + 1 == chunks;
        uint32_t a = 0, b = 0, c = 0, d = 0;
        if (!base64_value(chunk[0], &a) || !base64_value(chunk[1], &b))
            return wire_err(error, TEXT("invalid base64 char"));
        bool has_c = chunk[2] != '=';
        if (!has_c) {
            if (!last || chunk[3] != '=')
                return wire_err(error, TEXT("misplaced base64 padding"));
        } else if (!base64_value(chunk[2], &c)) {
            return wire_err(error, TEXT("invalid base64 char"));
        }
        bool has_d = chunk[3] != '=';
        if (!has_d) {
            if (!last)
                return wire_err(error, TEXT("misplaced base64 padding"));
        } else if (!base64_value(chunk[3], &d)) {
            return wire_err(error, TEXT("invalid base64 char"));
        }
        uint32_t n = (a << 18) | (b << 12) | (c << 6) | d;
        PUSH(&bytes, (uint8_t)((n >> 16) & 0xff));
        if (has_c)
            PUSH(&bytes, (uint8_t)((n >> 8) & 0xff));
        if (has_d)
            PUSH(&bytes, (uint8_t)(n & 0xff));
    }
    *out = bytes;
    return true;
}

// motion.rs:393-398
bool wire_cursor_take(struct wire_cursor *self, size_t n, struct u8_list *out, struct slice *error) {
    if (n > SIZE_MAX - self->second)
        return wire_err(error, TEXT("motion wire overflow"));
    size_t end = self->second + n;
    if (end > self->first.count)
        return wire_err(error, TEXT("truncated motion wire"));
    *out = (struct u8_list){self->first.at + self->second, (uint32_t)n, 0};
    self->second = end;
    return true;
}

// motion.rs:399-401
bool wire_cursor_u8(struct wire_cursor *self, uint8_t *out, struct slice *error) {
    struct u8_list s = {};
    TRY(wire_cursor_take(self, 1, &s, error));
    *out = s.at[0];
    return true;
}

// motion.rs:402-404
bool wire_cursor_u16(struct wire_cursor *self, uint16_t *out, struct slice *error) {
    struct u8_list s = {};
    TRY(wire_cursor_take(self, 2, &s, error));
    *out = (uint16_t)(s.at[0] | (s.at[1] << 8));
    return true;
}

// motion.rs:405-407
bool wire_cursor_u32(struct wire_cursor *self, uint32_t *out, struct slice *error) {
    struct u8_list s = {};
    TRY(wire_cursor_take(self, 4, &s, error));
    *out =
        (uint32_t)s.at[0] | ((uint32_t)s.at[1] << 8) | ((uint32_t)s.at[2] << 16) | ((uint32_t)s.at[3] << 24);
    return true;
}

// motion.rs:408-410
bool wire_cursor_f32(struct wire_cursor *self, float *out, struct slice *error) {
    uint32_t bits = 0;
    TRY(wire_cursor_u32(self, &bits, error));
    *out = bits_float(bits);
    return true;
}

// motion.rs:411-439
bool wire_cursor_easing(struct wire_cursor *self, struct wire_easing *out, struct slice *error) {
    uint8_t kind = 0;
    TRY(wire_cursor_u8(self, &kind, error));
    struct wire_easing e = {};
    switch (kind) {
    case 0:
        e.kind = WIRE_EASING_LINEAR;
        break;
    case 1:
        e.kind = WIRE_EASING_EASE;
        break;
    case 2:
        e.kind = WIRE_EASING_EASE_IN;
        break;
    case 3:
        e.kind = WIRE_EASING_EASE_OUT;
        break;
    case 4:
        e.kind = WIRE_EASING_EASE_IN_OUT;
        break;
    case 5:
        e.kind = WIRE_EASING_CUBIC_BEZIER;
        TRY(wire_cursor_f32(self, &e.cubic_bezier.x1, error));
        TRY(wire_cursor_f32(self, &e.cubic_bezier.y1, error));
        TRY(wire_cursor_f32(self, &e.cubic_bezier.x2, error));
        TRY(wire_cursor_f32(self, &e.cubic_bezier.y2, error));
        break;
    case 6: {
        uint8_t count = 0;
        TRY(wire_cursor_u8(self, &count, error));
        if (count < 2 || count > MOTION_MAX_LINEAR_STOPS)
            return wire_err(error, TEXT("invalid piecewise-linear stop count"));
        e.kind = WIRE_EASING_PIECEWISE_LINEAR;
        for (uint32_t i = 0; i < count; i++) {
            struct f32_f32_pair stop = {};
            TRY(wire_cursor_f32(self, &stop.first, error));
            TRY(wire_cursor_f32(self, &stop.second, error));
            PUSH(&e.piecewise_linear, stop);
        }
        break;
    }
    default:
        return wire_err(error, TEXT("unknown easing kind"));
    }
    TRY(motion_validate_easing(&e, error));
    *out = e;
    return true;
}

// motion.rs:440-511
bool wire_cursor_anim(struct wire_cursor *self, struct wire_anim *out, struct slice *error) {
    uint16_t nlen = 0;
    TRY(wire_cursor_u16(self, &nlen, error));
    struct u8_list name_bytes = {};
    TRY(wire_cursor_take(self, nlen, &name_bytes, error));
    if (!text_is_utf8(text_of_bytes(name_bytes)))
        return wire_err(error, TEXT("invalid animation name utf8"));
    struct wire_anim anim = {};
    anim.name = text_of_bytes(name_bytes);
    TRY(wire_cursor_f32(self, &anim.duration_ms, error));
    TRY(wire_cursor_f32(self, &anim.delay_ms, error));
    TRY(wire_cursor_f32(self, &anim.iterations, error));
    TRY(wire_cursor_u8(self, &anim.direction, error));
    TRY(wire_cursor_u8(self, &anim.fill_mode, error));
    uint8_t flags = 0;
    TRY(wire_cursor_u8(self, &flags, error));
    if (flags & ~ENTRY_VALID_MASK)
        return wire_err(error, TEXT("unknown animation entry flags"));
    TRY(wire_cursor_easing(self, &anim.easing, error));
    uint8_t stop_count = 0;
    TRY(wire_cursor_u8(self, &stop_count, error));
    if (stop_count > MOTION_MAX_STOPS)
        return wire_err(error, TEXT("too many keyframe stops"));
    for (uint32_t i = 0; i < stop_count; i++) {
        struct wire_stop stop = {};
        TRY(wire_cursor_f32(self, &stop.offset, error));
        uint8_t stop_flag = 0;
        TRY(wire_cursor_u8(self, &stop_flag, error));
        switch (stop_flag) {
        case 0:
            break;
        case 1:
            stop.easing.some = true;
            TRY(wire_cursor_easing(self, &stop.easing.value, error));
            break;
        default:
            return wire_err(error, TEXT("invalid stop easing flag"));
        }
        uint8_t mask = 0;
        TRY(wire_cursor_u8(self, &mask, error));
        if (mask & ~PROP_VALID_MASK)
            return wire_err(error, TEXT("unknown keyframe property mask"));
        if (mask & PROP_OPACITY) {
            stop.opacity.some = true;
            TRY(wire_cursor_f32(self, &stop.opacity.value, error));
        }
        if (mask & PROP_TRANSLATE) {
            stop.translate.some = true;
            for (uint32_t k = 0; k < 4; k++)
                TRY(wire_cursor_f32(self, &stop.translate.value.at[k], error));
        }
        bool scale_x = (mask & PROP_SCALE) != 0;
        bool scale_y = (mask & PROP_SCALE_Y) != 0;
        if (scale_y && !scale_x)
            return wire_err(error, TEXT("second keyframe scale without a first"));
        if (scale_x) {
            stop.scale.some = true;
            TRY(wire_cursor_f32(self, &stop.scale.value.at[0], error));
            if (scale_y)
                TRY(wire_cursor_f32(self, &stop.scale.value.at[1], error));
            else
                stop.scale.value.at[1] = stop.scale.value.at[0];
        }
        if (mask & PROP_ROTATE) {
            stop.rotate.some = true;
            TRY(wire_cursor_f32(self, &stop.rotate.value, error));
        }
        if (mask & PROP_BACKGROUND) {
            stop.background.some = true;
            TRY(wire_cursor_u32(self, &stop.background.value.at[0], error));
            TRY(wire_cursor_u32(self, &stop.background.value.at[1], error));
        }
        PUSH(&anim.stops, stop);
    }
    anim.infinite = (flags & ENTRY_INFINITE) != 0;
    anim.paused = (flags & ENTRY_PAUSED) != 0;
    TRY(motion_validate_anim(&anim, error));
    *out = anim;
    return true;
}

// motion.rs:518-520
bool motion_encode_base64_motion(struct wire_anim_list enter, struct wire_anim_list exit,
                                 const struct wire_timeline *timeline, struct slice *out,
                                 struct slice *error) {
    struct u8_list bytes = {};
    TRY(motion_encode_motion(enter, exit, timeline, &bytes, error));
    *out = motion_encode_base64(bytes);
    return true;
}

// motion.rs:528-573
bool motion_decode_wire(struct u8_list bytes, struct wire_motion *out, struct slice *error) {
    if (bytes.count < WIRE_HEADER_BYTES)
        return wire_err(error, TEXT("truncated motion header"));
    struct wire_cursor c = {bytes, 0};
    struct u8_list magic = {};
    TRY(wire_cursor_take(&c, 4, &magic, error));
    if (!u8_list_equal(magic, WIRE_MAGIC))
        return wire_err(error, TEXT("invalid motion magic"));
    uint8_t version = 0;
    TRY(wire_cursor_u8(&c, &version, error));
    if (version != WIRE_VERSION && version != TIMELINE_VERSION)
        return wire_err(error, TEXT("unsupported motion version"));
    uint8_t enter_count = 0, exit_count = 0;
    TRY(wire_cursor_u8(&c, &enter_count, error));
    TRY(wire_cursor_u8(&c, &exit_count, error));
    if (enter_count > MAX_ANIMS || exit_count > MAX_ANIMS)
        return wire_err(error, TEXT("too many animations"));
    struct wire_motion motion = {};
    if (version == TIMELINE_VERSION) {
        struct wire_timeline t = {};
        TRY(wire_cursor_u32(&c, &t.source, error));
        TRY(wire_cursor_u32(&c, &t.consumer, error));
        uint8_t axis = 0;
        TRY(wire_cursor_u8(&c, &axis, error));
        if (axis & ~(AXIS_HORIZONTAL | AXIS_DRAG))
            return wire_err(error, TEXT("invalid timeline axis"));
        t.horizontal = (axis & AXIS_HORIZONTAL) != 0;
        t.drag = (axis & AXIS_DRAG) != 0;
        TRY(wire_cursor_u8(&c, &t.percent_mask, error));
        TRY(wire_cursor_f32(&c, &t.range.at[0], error));
        TRY(wire_cursor_f32(&c, &t.range.at[1], error));
        uint16_t count = 0;
        TRY(wire_cursor_u16(&c, &count, error));
        for (uint32_t i = 0; i < count; i++) {
            uint32_t scope = 0;
            TRY(wire_cursor_u32(&c, &scope, error));
            PUSH(&t.scope, scope);
        }
        TRY(wire_timeline_validate(&t, error));
        motion.timeline = (struct wire_timeline_option){true, t};
    }
    for (uint32_t i = 0; i < enter_count; i++) {
        struct wire_anim anim = {};
        TRY(wire_cursor_anim(&c, &anim, error));
        PUSH(&motion.enter, anim);
    }
    for (uint32_t i = 0; i < exit_count; i++) {
        struct wire_anim anim = {};
        TRY(wire_cursor_anim(&c, &anim, error));
        PUSH(&motion.exit, anim);
    }
    if (c.second != bytes.count)
        return wire_err(error, TEXT("trailing bytes in motion wire"));
    *out = motion;
    return true;
}

// motion.rs:581-583
bool motion_decode_base64_wire(struct slice wire, struct wire_motion *out, struct slice *error) {
    struct u8_list bytes = {};
    TRY(motion_decode_base64(wire, &bytes, error));
    return motion_decode_wire(bytes, out, error);
}
