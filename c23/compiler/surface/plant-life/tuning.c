// game/fixtures/plant-life/src/contract_hud.rs, default_look_rows
#include "tuning.h"

#define PLANT_DAYLIGHT(sun, fill, cloud, fog)                                                                \
    {                                                                                                        \
        .sun_strength = (sun),                                                                               \
        .sun_noon = {1.0f, 1.0f, 1.0f},                                                                      \
        .sun_horizon = {1.0f, 0.85f, 0.7f},                                                                  \
        .sun_shadows = true,                                                                                 \
        .fill_night = 0.25f,                                                                                 \
        .fill_day = (fill),                                                                                  \
        .fill_colour = {0.75f, 0.85f, 1.0f},                                                                 \
        .fill_direction = {0.5f, -0.6f, -0.6f},                                                              \
        .sky_zenith = {0.22f, 0.38f, 0.75f},                                                                 \
        .sky_horizon = {0.7f, 0.76f, 0.84f},                                                                 \
        .sky_ground = {0.3f, 0.27f, 0.2f},                                                                   \
        .sky_grey = {0.45f, 0.6f, 0.25f},                                                                    \
        .cloud_cover = (cloud),                                                                              \
        .sun_disc = 0.03f,                                                                                   \
        .ambient = 1.0f,                                                                                     \
        .fog_density = (fog),                                                                                \
        .fog_falloff = 0.05f,                                                                                \
        .fog_base = 0.0f,                                                                                    \
    }

const struct plant_tuning PLANT_TUNING = {
    .clear = PLANT_DAYLIGHT(3.4f, 0.7f, 0.0f, 0.004f),
    .rain = PLANT_DAYLIGHT(1.36f, 0.43f, 0.6f, 0.01f),
    .snow = PLANT_DAYLIGHT(1.36f, 0.43f, 0.6f, 0.01f),
    .storm = PLANT_DAYLIGHT(0.85f, 0.3625f, 0.75f, 0.0115f),
    .night =
        {
            .lantern_colour = {1.0f, 0.625f, 0.25f},
            .lantern_strength = 3.2f,
            .moon_strength = 0.25f,
            .moon_colour = {0.6f, 0.7f, 1.0f},
            .begins_below_horizon = -0.05f,
        },
    .garden =
        {
            .eye_height = 6.0f,
            .eye_distance = 7.5f,
            .look_height = 0.8f,
            .lens_angle = 0.9f,
            .near_plane = 0.1f,
        },
    .overview =
        {
            .eye_height = 0.95f,
            .eye_distance = 0.75f,
            .look_height = 0.0f,
            .lens_angle = 0.9f,
            .near_plane = 0.1f,
        },
    .tone =
        {
            .bloom = {.threshold = 0.9f, .intensity = 0.22f, .radius = 1.8f},
            .curve = PLANT_TONE_FILMIC,
            .exposure = 0.0f,
            .contrast = 1.0f,
            .saturation = 1.0f,
            .lift = 0.0f,
            .gain = 1.0f,
        },
};

#undef PLANT_DAYLIGHT
