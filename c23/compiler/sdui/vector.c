// vector/src/record.rs, runtime records without app-bound geometry.
#include "../base/flags.h"
#if EXACT_SDUI
#include "vector.h"

void sdui_vector_shape(struct leaf_vector *record, struct record_geometry geometry,
                       uint32_t light, uint32_t dark, float stroke) {
    struct u8_list *out = &record->shapes;
    record->count++;
    leaf_put_word(out, UINT16_MAX);
    PUSH(out, record_geometry_wire_kind(&geometry));
    PUSH(out, stroke ? 8 : 0);
    if (stroke)
        PUSH(out, 0);
    PUSH(out, light == dark ? 2 : 3);
    leaf_put_dword(out, light);
    if (light != dark)
        leaf_put_dword(out, dark);
    if (stroke) {
        leaf_put_float(out, stroke);
        PUSH(out, 1);
        PUSH(out, 1);
        leaf_put_float(out, 4);
    }
    record_geometry_write(&geometry, out);
}

bool sdui_vector_encode(const struct leaf_vector *record, float width, float height,
                        struct slice label, struct u8_list *out) {
    if (label.length > UINT16_MAX)
        return false;
    struct u8_list wire = {};
    PUSH(&wire, 5); // View box and label.
    PUSH(&wire, 5); // Fit, centered in both dimensions.
    leaf_put_word(&wire, record->count);
    leaf_put_word(&wire, 0);
    leaf_put_float(&wire, 0);
    leaf_put_float(&wire, 0);
    leaf_put_float(&wire, width);
    leaf_put_float(&wire, height);
    leaf_put_word(&wire, label.length);
    EXTEND(&wire, bytes_of_text(label));
    EXTEND(&wire, record->shapes);
    *out = wire;
    return true;
}

static bool paint(struct leaf_reader *r, uint16_t rows) {
    switch (leaf_byte(r)) {
    case 0:
    case 1:
        return !r->failed;
    case 2:
        leaf_take(r, 4);
        return !r->failed;
    case 3:
        leaf_take(r, 8);
        return !r->failed;
    case 4:
        return leaf_word(r) < rows && !r->failed;
    default:
        return false;
    }
}

static bool coords(struct leaf_reader *r, float *out, unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        out[i] = leaf_float(r);
        if (r->failed || fabsf(out[i]) > RUNTIME_MAX_COORD)
            return false;
    }
    return true;
}

static bool geometry(struct leaf_reader *r, uint8_t kind, uint32_t *segments, float *length) {
    float values[6];
    if (kind == 2 || kind == 3) {
        *segments += kind == 2 ? 6 : 10;
        if (*segments > RUNTIME_MAX_SEGMENTS || !coords(r, values, kind == 2 ? 4 : 6))
            return false;
        float w = values[2], h = values[3];
        if (length && w > 0 && h > 0)
            *length = kind == 2 ? 6.283185307179586f * hypotf(w, h) : 2 * (w + h);
        return true;
    }
    if (kind != 1)
        return false;
    uint16_t count = leaf_word(r);
    *segments += count;
    if (*segments > RUNTIME_MAX_SEGMENTS)
        return false;
    struct slice verbs = leaf_take(r, count);
    float x = 0, y = 0, start_x = 0, start_y = 0;
    for (uint32_t i = 0; i < verbs.length; i++) {
        uint8_t verb = (uint8_t)verbs.at[i];
        if (verb > 3 || !coords(r, values, verb == 2 ? 6 : verb == 3 ? 0 : 2))
            return false;
        if (!length)
            continue;
        if (!verb) {
            x = start_x = values[0];
            y = start_y = values[1];
        } else if (verb == 3) {
            *length += hypotf(start_x - x, start_y - y);
            x = start_x;
            y = start_y;
        } else {
            float distance = hypotf(values[0] - x, values[1] - y);
            if (verb == 2) {
                distance += hypotf(values[2] - values[0], values[3] - values[1]);
                distance += hypotf(values[4] - values[2], values[5] - values[3]);
            }
            *length += distance;
            x = values[verb == 2 ? 4 : 0];
            y = values[verb == 2 ? 5 : 1];
        }
    }
    return !r->failed;
}

static bool shape(struct leaf_reader *r, uint8_t kind, uint8_t bits, uint16_t rows, uint32_t *segments) {
    TRY(paint(r, rows));
    if (bits & 32)
        leaf_float(r);
    float period = 0, length = 0;
    uint8_t dashes = 0;
    if (bits & 8) {
        TRY(paint(r, rows));
        float width = leaf_float(r);
        leaf_take(r, 2);
        float miter = leaf_float(r);
        if (r->failed || width < 0 || width > 64 || miter < 1 || miter > 10 || (bits & 128))
            return false;
        if (bits & 16) {
            dashes = leaf_byte(r);
            for (uint32_t i = 0; i < dashes; i++) {
                float dash = leaf_float(r);
                if (r->failed || dash < 0)
                    return false;
                period += dash;
            }
            leaf_float(r);
        }
        if (bits & 64)
            leaf_float(r);
    }
    TRY(geometry(r, kind, segments, dashes ? &length : nullptr));
    return !dashes || (isfinite(period) && period >= 0.25f && length / period * dashes <= 1000);
}

bool sdui_validate_vector(struct slice bytes) {
    if (bytes.length > RUNTIME_MAX_WIRE_BYTES)
        return false;
    struct leaf_reader r = {.rest = bytes};
    uint8_t flags = leaf_byte(&r);
    if (flags > 7 || leaf_byte(&r) > 9)
        return false;
    uint16_t nodes = leaf_word(&r);
    uint16_t rows = leaf_word(&r);
    uint8_t meta[256] = {};
    float values[6];
    if (nodes > sizeof meta || ((flags & 1) && !coords(&r, values, 4)))
        return false;
    if (flags & 4)
        leaf_label(&r);
    uint32_t segments = 0;
    for (uint32_t i = 0; i < nodes; i++) {
        uint16_t parent = leaf_word(&r);
        if (parent != UINT16_MAX) {
            if (parent >= i || meta[parent] >= 8)
                return false;
            meta[i] = meta[parent] + 1;
        }
        uint8_t kind = leaf_byte(&r);
        uint8_t bits = leaf_byte(&r);
        if (bits & 1)
            TRY(coords(&r, values, 6));
        if (bits & 2)
            leaf_float(&r);
        if (kind) {
            meta[i] |= 128; // Shapes cannot have children.
            TRY(shape(&r, kind, bits, rows, &segments));
        }
    }
    if (r.failed || r.rest.length != 5u * rows)
        return false;
    for (uint32_t row = 0; row < rows; row++)
        if ((uint8_t)r.rest.at[5 * row + 4] > 2)
            return false;
    return true;
}
#endif
