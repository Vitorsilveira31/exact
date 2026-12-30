// sdui/host/src/leaf_scene.rs and ffi.rs (LLP 1210.000 D6.1)
#include "../base/flags.h"
#if EXACT_SDUI
#include "leaf.h"
#include "math-layout.h"
#include "remote.h"
#include "vector.h"

enum { MAX_SDV1_RUNS = 512, MAX_SDV1_BYTES = 65536 };

static bool dimensions(float width, float height) {
    return isfinite(width) && isfinite(height) && width > 0 && height > 0;
}

static bool valid_run(const struct sdui_text_run *run) {
    return isfinite(run->x) && isfinite(run->y) && isfinite(run->width) && isfinite(run->height)
           && isfinite(run->font) && run->width >= 0 && run->height >= 0 && run->font > 0;
}

static int32_t encode(const struct sdui_leaf *scene, struct u8_list *out) {
    if (!dimensions(scene->width, scene->height))
        return EXACT_SDUI_ERR_INVALID_DATA;
    if (scene->runs.count > MAX_SDV1_RUNS || scene->vector.length > MAX_SDV1_BYTES - 18)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    struct u8_list data = {};
    EXTEND(&data, bytes_of_text(TEXT("SDV1")));
    leaf_put_float(&data, scene->width);
    leaf_put_float(&data, scene->height);
    leaf_put_dword(&data, scene->vector.length);
    EXTEND(&data, bytes_of_text(scene->vector));
    leaf_put_word(&data, scene->runs.count);
    EACH (run, scene->runs) {
        if (!valid_run(run) || !valid_utf8(run->text.at, run->text.length))
            return EXACT_SDUI_ERR_INVALID_DATA;
        if (run->text.length > UINT16_MAX || data.count + 23 + run->text.length > MAX_SDV1_BYTES)
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
        leaf_put_float(&data, run->x);
        leaf_put_float(&data, run->y);
        leaf_put_float(&data, run->width);
        leaf_put_float(&data, run->height);
        leaf_put_float(&data, run->font);
        PUSH(&data, run->flags);
        leaf_put_word(&data, run->text.length);
        EXTEND(&data, bytes_of_text(run->text));
    }
    *out = data;
    return EXACT_SDUI_OK;
}

int32_t sdui_encode_sdv1(const struct sdui_leaf *scene, struct u8_list *out) {
    if (!sdui_validate_vector(scene->vector))
        return EXACT_SDUI_ERR_INVALID_DATA;
    return encode(scene, out);
}

int32_t sdui_decode_sdv1(struct slice bytes, struct sdui_leaf *out) {
    if (bytes.length > MAX_SDV1_BYTES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    if (bytes.length < 18 || !slice_starts(bytes, TEXT("SDV1")))
        return EXACT_SDUI_ERR_INVALID_DATA;
    struct leaf_reader r = {.rest = slice_from(bytes, 4)};
    struct sdui_leaf scene = {};
    scene.width = leaf_float(&r);
    scene.height = leaf_float(&r);
    uint32_t size = leaf_dword(&r);
    scene.vector = leaf_take(&r, size);
    if (r.failed || !dimensions(scene.width, scene.height) || !sdui_validate_vector(scene.vector))
        return EXACT_SDUI_ERR_INVALID_DATA;
    uint16_t count = leaf_word(&r);
    if (count > MAX_SDV1_RUNS)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    for (unsigned i = 0; i < count; i++) {
        struct sdui_text_run run = {};
        run.x = leaf_float(&r);
        run.y = leaf_float(&r);
        run.width = leaf_float(&r);
        run.height = leaf_float(&r);
        run.font = leaf_float(&r);
        run.flags = leaf_byte(&r);
        run.text = leaf_label(&r);
        if (r.failed || !valid_run(&run))
            return EXACT_SDUI_ERR_INVALID_DATA;
        PUSH(&scene.runs, run);
    }
    if (r.failed || r.rest.length)
        return EXACT_SDUI_ERR_INVALID_DATA;
    *out = scene;
    return EXACT_SDUI_OK;
}

static const struct slice *attr(const struct sdui_node *node, enum sdui_attr_kind kind) {
    EACH (a, node->attrs)
        if (a->kind == kind)
            return &a->bytes;
    return nullptr;
}

int32_t sdui_lower_leaf(const struct sdui_node *node, float font, struct u8_list *out) {
    struct sdui_leaf scene = {};
    if (node->kind == SDUI_MATH) {
        const struct slice *ast = attr(node, SDUI_MATH_AST);
        if (!ast)
            return EXACT_SDUI_ERR_INVALID_DATA;
        int32_t error = sdui_layout_math(*ast, font, false, &scene);
        return error ? error : sdui_encode_sdv1(&scene, out);
    }
    if (node->kind != SDUI_DIAGRAM)
        return EXACT_SDUI_ERR_INVALID_DATA;
    const struct slice *vector = attr(node, SDUI_VECTOR_SCENE);
    if (!vector || !sdui_validate_vector(*vector))
        return EXACT_SDUI_ERR_INVALID_DATA;
    scene.vector = *vector;
    const struct slice *labels = attr(node, SDUI_DIAGRAM_SPEC);
    if (labels) {
        int32_t error = sdui_diagram_labels(*labels, &scene);
        if (error)
            return error;
    } else {
        if (vector->length >= 22 && (vector->at[0] & 1)) {
            struct leaf_reader r = {.rest = slice_from(*vector, 14)};
            scene.width = leaf_float(&r);
            scene.height = leaf_float(&r);
        }
        if (!dimensions(scene.width, scene.height)) {
            scene.width = 360;
            scene.height = 200;
        }
    }
    return encode(&scene, out);
}

int32_t exact_sdui_copy_arena_leaf_scene(const ExactSduiHost *host, uint32_t id, uint32_t index, float font,
                                         uint8_t *ptr, size_t cap, size_t *len) {
    HOST_CALL;
    const struct sdui_arena *arena = sdui_arena(host, id, false);
    if (!arena || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_skeleton *skeleton = arena->widget ? arena->widget->skeleton : nullptr;
    if ((!skeleton || index >= skeleton->nodes.count) && arena->remote)
        skeleton = arena->remote->live.skeleton;
    if (!skeleton || index >= skeleton->nodes.count)
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct u8_list data;
    int32_t error = sdui_lower_leaf(&skeleton->nodes.at[index], font, &data);
    if (error) {
        *len = 0;
        return error;
    }
    return sdui_copy(data, ptr, cap, len);
}
#endif
