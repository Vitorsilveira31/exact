// game/fixtures/plant-life/src/{look,picture}.rs
#ifndef EXACT_PLANT_PICTURE_H
#define EXACT_PLANT_PICTURE_H
#include "art.h"
#include "plant-life.h"
#include "tuning.h"

static inline const struct plant_tuning *plant_tuning_for(const struct plant_world *w) {
#if EXACT_WEB_DEVELOPMENT
    if (w->host.tuning)
        return w->host.tuning;
#else
    (void)w;
#endif
    return &PLANT_TUNING;
}

struct plant_quat { float x, y, z, w; };
struct plant_pose {
    struct plant_vec3 translation;
    struct plant_quat rotation;
    struct plant_vec3 scale;
};

enum plant_shape {
    PLANT_CUBE, PLANT_BALL, PLANT_SPROUT, PLANT_FRUIT_BALL = PLANT_SPROUT + 5, PLANT_DISC,
};
enum plant_material { PLANT_MATTE, PLANT_SOIL_PAD, PLANT_WATER_MAT };
enum plant_surface_effect { PLANT_EFFECT_NONE, PLANT_EFFECT_RAINBOW, PLANT_EFFECT_GOLD, PLANT_EFFECT_SHOCKED };

struct plant_grow_track {
    uint64_t start_tick;
    uint32_t duration_ticks;
    float from_scale, to_scale;
};

struct plant_piece {
    struct plant_pose pose;
    enum plant_model model;
    enum plant_shape shape;
    enum plant_material material;
    bool has_base, has_emissive;
    float base[3], emissive[3];
    // Model overrides address material 0. Zero scalar values keep its original factors.
    // Growth, sway, clearcoat and effect strength retain ModelLook's packed precision.
    float roughness, metallic, clearcoat;
    float sway, range;
    enum plant_surface_effect effect;
    float effect_strength;
    struct plant_grow_track grow;
};

struct plant_camera {
    struct plant_pose pose;
    struct plant_framing framing;
    struct plant_tone tone;
    enum { PLANT_AO_NONE, PLANT_AO_LOW, PLANT_AO_MEDIUM } ao;
    bool outline;
    float outline_width, outline_threshold;
    uint8_t outline_color[4];
};

struct plant_sky_light {
    float sun_direction[3], sun_colour[3], sun_strength;
    bool shadows;
    float fill_direction[3], fill_colour[3], fill_strength;
    float zenith[3], horizon[3], ground[3], sun_disc, ambient;
    float fog_density, fog_falloff, fog_base;
    float wind[4], dusk_colour[3], dusk_strength, linear_fog[3], tick_hz;
    float rim_colour[3], rim_strength, daylight, weather_gain;
};

struct plant_lamp {
    struct plant_vec3 at;
    float colour[3], strength, radius;
};

struct plant_emitter {
    struct plant_vec3 at;
    uint32_t count, seed;
    bool burst, additive;
    uint64_t began;
    enum { PLANT_SPAWN_BOX, PLANT_SPAWN_CONE, PLANT_SPAWN_SPHERE } spawn;
    struct plant_vec3 half_size;
    float radius;
    struct plant_vec3 velocity, acceleration;
    float spread, turbulence, life[2], colour[2][4], size[2], stretch;
    enum { PLANT_DROPLET, PLANT_SPARKLE, PLANT_STREAK, PLANT_SOFT_DISC } shape;
};

struct plant_scene {
    void *context;
    // Scenery belongs to PLANT_NONE. A crop or fruit owned directly by its entity has part UINT32_MAX.
    bool (*piece)(void *ctx, plant_entity owner, uint32_t part, const struct plant_piece *piece);
    bool (*lamp)(void *ctx, uint32_t part, const struct plant_lamp *lamp);
    bool (*emitter)(void *ctx, plant_entity owner, const struct plant_emitter *emitter);
};

struct plant_camera plant_camera(const struct plant_world *w);
struct plant_sky_light plant_sky_light(const struct plant_world *w);
bool plant_emitters(const struct plant_world *w, const struct plant_scene *scene);
bool plant_picture(const struct plant_world *w, const struct plant_scene *scene);
#endif
