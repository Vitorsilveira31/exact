// game/fixtures/plant-life/src/tuning.rs
#ifndef COMPILER_SURFACE_PLANT_LIFE_TUNING_H
#define COMPILER_SURFACE_PLANT_LIFE_TUNING_H

struct plant_daylight {
    float sun_strength;
    float sun_noon[3], sun_horizon[3];
    bool sun_shadows;
    float fill_night, fill_day;
    float fill_colour[3], fill_direction[3];
    float sky_zenith[3], sky_horizon[3], sky_ground[3], sky_grey[3];
    float cloud_cover, sun_disc, ambient;
    float fog_density, fog_falloff, fog_base;
};

struct plant_night {
    float lantern_colour[3], lantern_strength;
    float moon_strength, moon_colour[3];
    float begins_below_horizon;
};

struct plant_framing {
    float eye_height, eye_distance, look_height;
    float lens_angle, near_plane;
};

enum plant_tone_curve {
    PLANT_TONE_NONE,
    PLANT_TONE_REINHARD,
    PLANT_TONE_FILMIC,
};

struct plant_bloom {
    float threshold, intensity, radius;
};

struct plant_tone {
    struct plant_bloom bloom;
    enum plant_tone_curve curve;
    float exposure, contrast, saturation, lift, gain;
};

struct plant_tuning {
    struct plant_daylight clear, rain, snow, storm;
    struct plant_night night;
    struct plant_framing garden, overview;
    struct plant_tone tone;
};

extern const struct plant_tuning PLANT_TUNING;
#endif
