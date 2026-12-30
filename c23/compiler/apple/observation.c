// apple/src/observation.rs
#include "apple.h"
#include "../base/host.h"
#if EXACT_IOS
#include "observation.h"
#include "../base/serde.h"
#include <stdio.h>

static bool field_zero(const void *value) {
    return *(const uint32_t *)value == 0;
}

#define RECORD(R, N, ...)                                                                           \
    static const struct serde_type fixture_##R = {                                                   \
        .kind = SERDE_STRUCT, .name = #R, .size = sizeof(fixture_type_##R), .count = N,              \
        .fields = (const struct serde_field[]){__VA_ARGS__}}
#define MEMBER(R, F, T, Z, S)                                                                      \
    {.name = #F, .type = T, .at = offsetof(fixture_type_##R, F), .zero = Z, .skip = S}
#define FIELD_TYPE(R, F) typeof(((fixture_type_##R *)nullptr)->F)
#define VECTOR(R, F, T)                                                                            \
    &(const struct serde_type){.kind = SERDE_LIST, .size = sizeof(FIELD_TYPE(R, F)),                \
                               .step = sizeof(FIELD_TYPE(R, F.at[0])), .of = T}
#define FIXED(R, F, T, N)                                                                          \
    &(const struct serde_type){.kind = SERDE_ARRAY, .size = sizeof(FIELD_TYPE(R, F)),                \
                               .step = sizeof(FIELD_TYPE(R, F.at[0])), .count = N, .of = T}
// Rows<R> maps a numeric key to a pair of the row and its resolved string.
#define ROWS(R, F, T)                                                                              \
    &(const struct serde_type){                                                                    \
        .kind = SERDE_MAP, .size = sizeof(FIELD_TYPE(R, F)), .key = &serde_u64, .by = u64_order,    \
        .step = sizeof(FIELD_TYPE(R, F.at[0])), .at = offsetof(FIELD_TYPE(R, F.at[0]), value),       \
        .of = &(const struct serde_type){                                                          \
            .kind = SERDE_TUPLE, .size = sizeof(FIELD_TYPE(R, F.at[0].value)), .count = 2,          \
            .fields = (const struct serde_field[]){                                                \
                {.type = T, .at = offsetof(FIELD_TYPE(R, F.at[0].value), first)},                   \
                {.type = &serde_text, .at = offsetof(FIELD_TYPE(R, F.at[0].value), second)}}}}

static const struct serde_type fixture_SparseSides;
static const struct serde_type fixture_sparse = {
    .kind = SERDE_NULLABLE, .size = sizeof(struct scene_sparse), .of = &fixture_SparseSides};
#include "ios-scene/observation.inc"

bool apple_read_fixture(struct slice bytes, struct scene_revision *revision) {
    struct slice error;
    return serde_read_bytes(&fixture_Revision, bytes, revision, &error);
}

static struct json record_value(const struct serde_type *type, const void *row) {
    struct json value;
    struct slice error;
    if (!serde_value(type, row, &value, &error))
        panic(error);
    return value;
}

static struct json node_number(struct u32_option id) {
    return id.some ? json_u64(id.value) : json_null();
}

static struct json node_name(const struct snapshot_snapshot *scene, uint32_t id) {
    struct slice_option name = snapshot_snapshot_name(scene, id);
    return name.some ? json_text(name.value) : json_null();
}

static struct json observe_node(const struct snapshot_snapshot *scene, const struct scene_node *node,
                                struct f32_f32_f32_f32_tuple frame) {
    uint32_t id = node->node;
    const struct scene_text_slice_pair *text =
        u64_scene_text_slice_pair_map_get(scene_text_of(&scene->sides), id);
    struct scene_role_option role = snapshot_snapshot_role(scene, id);
    struct tier_option tier = snapshot_snapshot_tier(scene, id, HOST_UIKIT);
    return OBJECT({TEXT("node"), json_u64(id)},
                  {TEXT("record"), record_value(&fixture_Node, node)},
                  {TEXT("parent"), node_number(snapshot_snapshot_parent(scene, id))},
                  {TEXT("text"), json_text(text ? text->second : TEXT(""))},
                  {TEXT("name"), node_name(scene, id)},
                  {TEXT("role"), role.some ? json_text(slice_of(fixture_Role[role.value])) : json_null()},
                  {TEXT("tier"), tier.some ? json_text(slice_of(fixture_Tier[tier.value])) : json_null()},
                  {TEXT("inert"), json_bool(snapshot_snapshot_inert(scene, id))},
                  {TEXT("frame"), JSON_LIST(json_f64(frame.first), json_f64(frame.second),
                                            json_f64(frame.third), json_f64(frame.fourth))});
}

static struct f32_f32_pair scroll_offset(void *context, uint32_t id) {
    const struct json *offsets = context;
    if (offsets->kind != JSON_OBJECT || !offsets->object.count)
        return (struct f32_f32_pair){};
    char key[11];
    uint32_t length = snprintf(key, sizeof key, "%u", id);
    struct json pair = json_member(offsets, (struct slice){key, length});
    const struct json *x = json_at(&pair, 0), *y = json_at(&pair, 1);
    double dx = 0, dy = 0;
    if (x)
        json_is_f64(x, &dx);
    if (y)
        json_is_f64(y, &dy);
    return (struct f32_f32_pair){(float)dx, (float)dy};
}

static void probe_grid(const struct snapshot_snapshot *scene, struct json *offsets,
                       const float *xs, const float *ys, size_t count, struct json_list *points) {
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < count; j++) {
            struct u32_option hit = snapshot_snapshot_hit(scene, xs[i], ys[j], scroll_offset, offsets);
            PUSH(points, JSON_LIST(json_f64(xs[i]), json_f64(ys[j]), node_number(hit)));
        }
    }
}

static void observe_points(const struct snapshot_snapshot *scene, uint32_t id,
                           struct f32_f32_f32_f32_tuple frame, struct json *offsets, struct json_list *points) {
    float x = frame.first, y = frame.second, width = frame.third, height = frame.fourth;
    for (struct u32_option p = snapshot_snapshot_parent(scene, id); p.some;
         p = snapshot_snapshot_parent(scene, p.value)) {
        if (snapshot_snapshot_item(scene, p.value)->node.flags & SCROLLS) {
            struct f32_f32_pair delta = scroll_offset(offsets, p.value);
            x -= delta.first;
            y -= delta.second;
        }
    }
    const float xs[] = {x - .25f, x + .25f, x + width / 2.f, x + width - .25f, x + width + .25f};
    const float ys[] = {y - .25f, y + .25f, y + height / 2.f, y + height - .25f, y + height + .25f};
    probe_grid(scene, offsets, xs, ys, 5, points);
    const struct clip_rect_slice_pair *clip =
        u64_clip_rect_slice_pair_map_get(clip_rect_of(&scene->sides), id);
    if (clip) {
        const struct clip_rect *r = &clip->first;
        const float cx[] = {x + r->x - .25f, x + r->x + .25f,
                            x + r->x + r->width - .25f, x + r->x + r->width + .25f};
        const float cy[] = {y + r->y - .25f, y + r->y + .25f,
                            y + r->y + r->height - .25f, y + r->y + r->height + .25f};
        probe_grid(scene, offsets, cx, cy, 4, points);
    }
}

static bool accessible(const struct snapshot_snapshot *scene, uint32_t id) {
    struct scene_role_option role = snapshot_snapshot_role(scene, id);
    if (!role.some || role.value == SCENE_ROLE_NONE)
        return false;
    if (role.value != SCENE_ROLE_TEXT && role.value != SCENE_ROLE_HEADING)
        return true;
    for (struct u32_option p = snapshot_snapshot_parent(scene, id); p.some;
         p = snapshot_snapshot_parent(scene, p.value)) {
        struct scene_role_option ancestor = snapshot_snapshot_role(scene, p.value);
        if (ancestor.some && ancestor.value == SCENE_ROLE_BUTTON)
            return false;
    }
    return true;
}
#endif

// observation.rs:9-87
size_t exact_snapshot_observe(const void *raw, const uint8_t *bytes, size_t len, uint8_t *out,
                              size_t capacity) {
#if EXACT_IOS
    HOST_CALL;
    const struct snapshot_held *held = raw;
    const struct snapshot_snapshot *scene = &held->scene;
    struct json offsets;
    struct slice error;
    if (len > UINT32_MAX || !json_parse((struct slice){(const char *)bytes, (uint32_t)len}, &offsets, &error))
        UNREACHABLE("fixture offsets");
    struct scene_tables tables = snapshot_snapshot_tables(scene);
    struct json_list nodes = {}, points = {}, ax = {};
    EACH (item, tables.items) {
        uint32_t id = item->node.node;
        struct f32_f32_f32_f32_tuple_option frame = snapshot_snapshot_window_frame(scene, id);
        if (!frame.some)
            UNREACHABLE("fixture frame");
        PUSH(&nodes, observe_node(scene, &item->node, frame.value));
        observe_points(scene, id, frame.value, &offsets, &points);
    }
    struct u32_list order = snapshot_snapshot_reading_order(scene);
    EACH (id, order) {
        if (accessible(scene, *id))
            PUSH(&ax, OBJECT({TEXT("node"), json_u64(*id)}, {TEXT("label"), node_name(scene, *id)}));
    }
    struct json result = OBJECT({TEXT("header"), record_value(&fixture_Header, &scene->header)},
                                {TEXT("nodes"), json_array(nodes)},
                                {TEXT("accessibility"), json_array(ax)},
                                {TEXT("points"), json_array(points)},
                                {TEXT("sides"), record_value(&fixture_Sides, &tables.sides)});
    struct slice output = json_print(result);
    if (output.length <= capacity)
        memcpy(out, output.at, output.length);
    return output.length;
#else
    (void)raw;
    (void)bytes;
    (void)len;
    (void)out;
    (void)capacity;
    UNTRANSLATED; // macOS needs observation records for its own scene layout.
#endif
}
