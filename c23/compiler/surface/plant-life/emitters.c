// game/fixtures/plant-life/src/picture.rs
#include "picture.h"

static bool gesture(const struct plant_world *w, const struct plant_scene *scene) {
    const struct plant_gardener *g = &w->gardener;
    struct plant_emitter e;
    switch (g->gesture) {
    case PLANT_GESTURE_NONE:
        return true;
    case PLANT_GESTURE_PLANT:
        e = (struct plant_emitter){
            .count = 24, .spawn = PLANT_SPAWN_CONE, .radius = 0.28f,
            .velocity.y = 2.2f, .spread = 1.4f, .acceleration.y = -8.5f,
            .life = {0.35f, 0.65f},
            .colour = {{0.36f, 0.22f, 0.12f, 0.95f}, {0.24f, 0.14f, 0.08f, 0}},
            .size = {0.11f, 0.05f}, .stretch = 1, .shape = PLANT_DROPLET,
        };
        break;
    case PLANT_GESTURE_WATER:
    case PLANT_GESTURE_REFILL:
        e = (struct plant_emitter){
            .count = 36, .spawn = PLANT_SPAWN_CONE, .radius = 0.32f,
            .velocity.y = 2.6f, .spread = 1.6f, .acceleration.y = -7.8f,
            .life = {0.32f, 0.62f},
            .colour = {{0.45f, 1.35f, 2.4f, 0.92f}, {0.25f, 0.85f, 1.8f, 0}},
            .size = {0.09f, 0.04f}, .stretch = 2.2f, .shape = PLANT_DROPLET,
        };
        break;
    case PLANT_GESTURE_FEED:
        e = (struct plant_emitter){
            .count = 28, .spawn = PLANT_SPAWN_SPHERE, .radius = 0.35f,
            .velocity.y = 1.6f, .spread = 1.1f, .acceleration.y = -1.5f, .turbulence = 0.18f,
            .life = {0.45f, 0.85f},
            .colour = {{1.8f, 0.75f, 2.6f, 0.95f}, {0.55f, 2.2f, 1.1f, 0}},
            .size = {0.16f, 0.06f}, .stretch = 1, .shape = PLANT_SPARKLE, .additive = true,
        };
        break;
    case PLANT_GESTURE_HARVEST:
        e = (struct plant_emitter){
            .count = 38, .spawn = PLANT_SPAWN_SPHERE, .radius = 0.42f,
            .velocity.y = 2.4f, .spread = 1.7f, .acceleration.y = -2.2f, .turbulence = 0.14f,
            .life = {0.45f, 0.85f},
            .colour = {{3.2f, 2.4f, 0.55f, 1}, {2.4f, 1.1f, 0.2f, 0}},
            .size = {0.22f, 0.06f}, .stretch = 1, .shape = PLANT_SPARKLE, .additive = true,
        };
        break;
    default:
        return false;
    }
    e.at = g->target;
    e.at.y += 0.35f;
    e.burst = true;
    e.began = g->began;
    e.seed = (uint32_t)g->began * UINT32_C(2654435761) ^ g->gesture;
    return scene->emitter(scene->context, plant_gardener_entity(w), &e);
}

static bool weather(const struct plant_world *w, const struct plant_scene *scene) {
    float size = w->plots.size;
    float centre = (size - 1) * PLANT_TILE * 0.5f;
    float half = size * PLANT_TILE * 0.65f;
    half = half < 8 ? 8 : half > 26 ? 26 : half;
    struct plant_emitter e;
    switch (w->weather.sky) {
    case PLANT_SKY_RAIN:
        e = (struct plant_emitter){
            .count = 320, .seed = 101, .at.y = 8.5f, .half_size.y = 3.5f,
            .velocity = {1.2f, -13.5f, 0.7f}, .spread = 1,
            .life = {0.65f, 1.05f},
            .colour = {{0.82f, 0.94f, 1.18f, 0.68f}, {0.70f, 0.86f, 1.08f, 0}},
            .size = {0.052f, 0.052f}, .stretch = 11, .shape = PLANT_STREAK,
        };
        break;
    case PLANT_SKY_STORM:
        e = (struct plant_emitter){
            .count = 420, .seed = 202, .at.y = 9, .half_size.y = 3.8f,
            .velocity = {3.4f, -15.5f, 1.8f}, .spread = 1.4f,
            .life = {0.55f, 0.92f},
            .colour = {{0.82f, 0.94f, 1.22f, 0.82f}, {0.68f, 0.84f, 1.12f, 0}},
            .size = {0.06f, 0.06f}, .stretch = 13, .shape = PLANT_STREAK,
        };
        break;
    case PLANT_SKY_SNOW:
        e = (struct plant_emitter){
            .count = 240, .seed = 303, .at.y = 9, .half_size.y = 4,
            .velocity = {0.5f, -1.6f, 0.3f}, .spread = 0.35f, .turbulence = 0.65f,
            .life = {3.8f, 6.2f},
            .colour = {{1.15f, 1.22f, 1.35f, 0.88f}, {1, 1.08f, 1.2f, 0}},
            .size = {0.11f, 0.08f}, .stretch = 1, .shape = PLANT_SOFT_DISC,
        };
        break;
    case PLANT_SKY_CLEAR:
        half *= 0.85f;
        if (plant_sky_light(w).daylight < 0.35f) {
            e = (struct plant_emitter){
                .count = 64, .seed = 404, .at.y = 1.3f, .half_size.y = 1.1f,
                .velocity.y = 0.12f, .spread = 0.25f, .turbulence = 0.55f,
                .life = {3.2f, 5.8f},
                .colour = {{2.8f, 2.2f, 0.55f, 0.95f}, {2, 1.2f, 0.2f, 0}},
                .size = {0.12f, 0.06f}, .stretch = 1, .shape = PLANT_SOFT_DISC, .additive = true,
            };
        } else if (w->style.look % 4 == 1) {
            e = (struct plant_emitter){
                .count = 56, .seed = 505, .at.y = 2.2f, .half_size.y = 1.8f,
                .velocity = {0.45f, 0.08f, 0.22f}, .spread = 0.22f, .turbulence = 0.45f,
                .life = {4, 6.5f},
                .colour = {{2.1f, 1.6f, 0.75f, 0.65f}, {1.8f, 1.2f, 0.45f, 0}},
                .size = {0.09f, 0.05f}, .stretch = 1, .shape = PLANT_SOFT_DISC, .additive = true,
            };
        } else return true;
        break;
    default:
        return false;
    }
    e.at.x = centre;
    e.at.z = -centre;
    e.spawn = PLANT_SPAWN_BOX;
    e.half_size.x = e.half_size.z = half;
    return scene->emitter(scene->context, PLANT_NONE, &e);
}

bool plant_emitters(const struct plant_world *w, const struct plant_scene *scene) {
    return !scene->emitter || (gesture(w, scene) && weather(w, scene));
}
