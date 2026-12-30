#ifndef EXACT_PLANT_LOOK_H
#define EXACT_PLANT_LOOK_H
#include "picture.h"

#define PLANT_PI 0x1.921fb6p+1f
#define PLANT_TAU 0x1.921fb6p+2f
#define PLANT_MOUND_TOP 0.08f

struct plant_scope {
    const struct plant_scene *scene;
    plant_entity owner;
    uint32_t next;
    struct plant_pose frame;
};

static inline struct plant_vec3 v(float x, float y, float z) {
    return (struct plant_vec3){x, y, z};
}
static inline struct plant_vec3 splat(float a) {
    return v(a, a, a);
}
static inline struct plant_vec3 add(struct plant_vec3 a, struct plant_vec3 b) {
    return v(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline struct plant_vec3 sub(struct plant_vec3 a, struct plant_vec3 b) {
    return v(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline struct plant_vec3 scale(struct plant_vec3 a, float s) {
    return v(a.x * s, a.y * s, a.z * s);
}
static inline struct plant_vec3 times(struct plant_vec3 a, struct plant_vec3 b) {
    return v(a.x * b.x, a.y * b.y, a.z * b.z);
}
static inline struct plant_vec3 rgb(uint8_t red, uint8_t green, uint8_t blue) {
    struct plant_vec3 c = v(red / 255.f, green / 255.f, blue / 255.f);
    return times(c, c);
}
static inline struct plant_quat yaw(float angle) {
    struct plant_quat q = {};
    game_sin_cos(angle * .5f, &q.y, &q.w);
    return q;
}
static inline struct plant_pose pose(struct plant_vec3 at, float angle, struct plant_vec3 size) {
    return (struct plant_pose){at, yaw(angle), size};
}
static inline struct plant_piece model(enum plant_model id, struct plant_vec3 at, float angle, struct plant_vec3 size) {
    return (struct plant_piece){.model = id, .pose = pose(at, angle, size)};
}
static inline struct plant_piece part(enum plant_shape shape, struct plant_vec3 color, struct plant_vec3 at,
                                      struct plant_vec3 size, float glow) {
    return (struct plant_piece){.shape = shape, .pose = pose(at, 0, size), .has_base = true,
                                .base = {color.x, color.y, color.z}, .has_emissive = glow > 0,
                                .emissive = {color.x * glow, color.y * glow, color.z * glow}};
}

struct plant_vec3 plant_rotate(struct plant_quat q, struct plant_vec3 p);
enum plant_model plant_mound(uint8_t kind);
bool plant_declare(struct plant_scope *scope, struct plant_piece piece);
bool plant_draw_keeper(struct plant_scope *scope);
bool plant_draw_gardener(struct plant_scope *scope, const struct plant_world *w);
bool plant_draw_plant(struct plant_scope *scope, const struct plant_world *w, const struct plant_plant *p);
bool plant_draw_fruit(struct plant_scope *scope, const struct plant_world *w, const struct plant_fruit *f);
#endif
