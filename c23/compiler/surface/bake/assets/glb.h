// Internal types for baking rigid binary glTF models.
#ifndef EXACT_BAKE_GLB_H
#define EXACT_BAKE_GLB_H
#include "model.h"
#include "../../../base/json-reader.h"

struct glb {
    struct json root;
    const uint8_t *bin;
    uint32_t length;
};

static inline struct json field(struct json object, const char *key) {
    return json_member(&object, slice_of(key));
}

static inline bool absent(struct json value) {
    return value.kind == JSON_NULL;
}

static inline struct json_list items(struct json value) {
    if (value.kind != JSON_ARRAY) stop("expected an array");
    return value.array;
}

static inline struct json_list optional_items(struct json value) {
    return absent(value) ? (struct json_list){} : items(value);
}

static inline struct json element(struct json value, uint32_t index) {
    struct json_list list = items(value);
    if (index >= list.count) stop("index past its array");
    return list.at[index];
}

static inline uint32_t integer(struct json value) {
    double n;
    if (!json_is_f64(&value, &n) || !(n >= 0 && n <= UINT32_MAX) || n != (uint32_t)n)
        stop("expected a bounded unsigned integer");
    return (uint32_t)n;
}

static inline uint32_t integer_or(struct json value, uint32_t fallback) {
    return absent(value) ? fallback : integer(value);
}

static inline float scalar(struct json value) {
    double n;
    if (!json_is_f64(&value, &n) || !isfinite((float)n)) stop("expected a finite float");
    return (float)n;
}

static inline float scalar_or(struct json value, float fallback) {
    return absent(value) ? fallback : scalar(value);
}

static inline void floats(struct json value, float *out, unsigned count) {
    if (absent(value)) return;
    struct json_list list = items(value);
    if (list.count != count) stop("wrong vector length");
    for (unsigned i = 0; i < count; i++) out[i] = scalar(list.at[i]);
}

static inline struct slice string_value(struct json value) {
    if (value.kind != JSON_STRING) stop("expected text");
    return value.string;
}

static inline bool flag_value(struct json value) {
    if (absent(value)) return false;
    if (value.kind != JSON_BOOL) stop("expected a boolean");
    return value.boolean;
}

struct glb glb_document(struct writer source);
void glb_materials(struct json root, const char *path, struct game_model_data *model, struct baked_model *out);
#endif
