// game/fixtures/plant-life/src/picture.rs
#include "picture.h"

enum plant_visual_look { ART_PASS, GOLDEN_HOUR, STORYBOOK, CLASSIC };

static struct plant_pose camera_pose(const struct plant_world *w, const struct plant_framing *framing) {
    struct plant_vec3 eye = w->gardener.position, aim = eye;
    if (w->shown.overview) {
        float size = (float)w->plots.size;
        float middle = (size - 1) * PLANT_TILE / 2;
        float reach = size * PLANT_TILE + 4;
        eye = (struct plant_vec3){middle, reach * framing->eye_height, -middle + reach * framing->eye_distance};
        aim = (struct plant_vec3){middle, framing->look_height, -middle};
    } else if (w->style.closeup) {
        eye.y += 2.25f;
        eye.z += 3.6f;
        aim.y += 0.85f;
    } else {
        eye.y += framing->eye_height;
        eye.z += framing->eye_distance;
        aim.y += framing->look_height;
    }
    float dx = aim.x - eye.x, dz = aim.z - eye.z;
    float pitch = game_atan2(aim.y - eye.y, game_sqrt(dx * dx + dz * dz));
    float s, c;
    game_sin_cos(pitch * 0.5f, &s, &c);
    return (struct plant_pose){eye, {s, 0 * s, 0 * s, c}, {1, 1, 1}};
}

struct plant_camera plant_camera(const struct plant_world *w) {
    const struct plant_tuning *tuning = plant_tuning_for(w);
    struct plant_camera view = {
        .framing = w->shown.overview ? tuning->overview : tuning->garden,
        .tone = tuning->tone,
    };
    view.pose = camera_pose(w, &view.framing);
    switch (w->style.look % 4) {
    case ART_PASS:
        view.ao = PLANT_AO_MEDIUM;
        view.tone.exposure += 0.1f;
        view.tone.contrast *= 1.04f;
        view.tone.saturation *= 1.08f;
        break;
    case GOLDEN_HOUR:
        view.ao = PLANT_AO_MEDIUM;
        view.tone.bloom = (struct plant_bloom){0.72f, 0.36f, 2.4f};
        view.tone.exposure += 0.25f;
        view.tone.contrast *= 1.08f;
        view.tone.saturation *= 1.22f;
        view.tone.lift += 0.015f;
        view.tone.gain *= 1.05f;
        break;
    case STORYBOOK:
        view.ao = PLANT_AO_LOW;
        view.outline = true;
        view.outline_width = 1;
        view.outline_threshold = 0.008f;
        view.outline_color[0] = 28;
        view.outline_color[1] = 22;
        view.outline_color[2] = 18;
        view.outline_color[3] = 255;
        view.tone.bloom = (struct plant_bloom){0.82f, 0.28f, 2};
        view.tone.exposure += 0.18f;
        view.tone.contrast *= 1.06f;
        view.tone.saturation *= 1.28f;
        view.tone.lift += 0.02f;
        break;
    case CLASSIC:
        break;
    }
    return view;
}

static void rim(struct plant_sky_light *sky, enum plant_visual_look look) {
    static const float colours[4][3] = {
        [ART_PASS] = {0.95f, 0.88f, 0.72f},
        [GOLDEN_HOUR] = {1.3f, 0.82f, 0.35f},
        [STORYBOOK] = {1.1f, 1.05f, 0.92f},
        [CLASSIC] = {},
    };
    for (unsigned i = 0; i < 3; ++i)
        sky->rim_colour[i] = colours[look][i];
    const float strengths[] = {0.16f * sky->daylight, 0.32f, 0.48f, 0};
    sky->rim_strength = strengths[look];
}

static float sun_position(uint64_t now, float *s, float *c) {
    uint64_t day = plant_seconds(PLANT_DAY_S);
    float fraction = (float)((now % day + day / 12) % day) / (float)day;
    float position = (float)(uint32_t)(fraction * 3600) / 3600;
    game_sin_cos(position * 0x1.921fb6p+2f, s, c);
    return *s < 0 ? 0 : *s > 0.25f ? 1 : *s * 4;
}

struct plant_sky_light plant_sky_light(const struct plant_world *w) {
    const struct plant_tuning *tuning = plant_tuning_for(w);
    const struct plant_daylight *const conditions[] = {
        [PLANT_SKY_CLEAR] = &tuning->clear,
        [PLANT_SKY_RAIN] = &tuning->rain,
        [PLANT_SKY_SNOW] = &tuning->snow,
        [PLANT_SKY_STORM] = &tuning->storm,
    };
    static const float wind[][2] = {
        [PLANT_SKY_CLEAR] = {0.06f, 2},
        [PLANT_SKY_RAIN] = {0.14f, 3.2f},
        [PLANT_SKY_SNOW] = {0.09f, 1.5f},
        [PLANT_SKY_STORM] = {0.26f, 4.6f},
    };
    enum plant_sky weather = w->weather.sky;
    const struct plant_daylight *light = conditions[weather];
    const struct plant_night *night = &tuning->night;
    enum plant_visual_look look = w->style.look % 4;
    uint64_t now = plant_now(w);
    float s, c, daylight = sun_position(now, &s, &c);
    if (look == GOLDEN_HOUR) {
        s = 0.24f;
        c = -0.92f;
        daylight = 0.55f;
    }
    uint64_t phase = weather == PLANT_SKY_STORM ? now / 4 % 75 : 0;
    float lightning = phase == 11 ? 1.6f : phase == 12 ? 0.7f : 0;
    bool sun = s > night->begins_below_horizon;
    float overcast = 1 - light->cloud_cover;
    float k = 0.04f + 0.86f * daylight * (0.5f + 0.5f * overcast) + lightning * 0.35f;
    float low = __builtin_fabsf(s) * 3.2f;
    float dusk = (1 - (low < 1 ? low : 1)) * (1 - light->cloud_cover * 0.6f);
    if (look == GOLDEN_HOUR && dusk < 0.9f)
        dusk = 0.9f;

    struct plant_sky_light sky = {
        .sun_direction = {sun ? -c : c, sun ? -s : s, -0.35f},
        .sun_strength = sun ? light->sun_strength * daylight + 0.01f + lightning * 2.2f
                            : night->moon_strength + lightning * 1.8f,
        .shadows = light->sun_shadows,
        .fill_strength = light->fill_night + (light->fill_day - light->fill_night) * daylight + lightning * 0.4f,
        .sun_disc = s > 0 ? light->sun_disc : 0,
        .ambient = light->ambient,
        .fog_density = light->fog_density * (w->shown.overview ? 0.32f : 1),
        .fog_falloff = light->fog_falloff,
        .fog_base = light->fog_base,
        .wind = {0.82f, 0.57f, wind[weather][0], wind[weather][1]},
        .dusk_colour = {1.35f, 0.52f, 0.18f},
        .dusk_strength = dusk * 0.85f,
        .tick_hz = PLANT_HZ,
        .daylight = daylight,
        .weather_gain = weather == PLANT_SKY_CLEAR ? 0 : weather == PLANT_SKY_STORM ? 0.2f : 0.1f,
    };
    static const float golden[] = {1, 0.72f, 0.38f};
    static const float linear[] = {38, 120, 0.25f};
    for (unsigned i = 0; i < 3; ++i) {
        float horizon = light->sun_horizon[i];
        float colour = horizon + (light->sun_noon[i] - horizon) * daylight;
        sky.sun_colour[i] = !sun ? night->moon_colour[i] : look == GOLDEN_HOUR ? golden[i] : colour;
        sky.fill_direction[i] = light->fill_direction[i];
        sky.fill_colour[i] = light->fill_colour[i];
        sky.zenith[i] = (light->sky_zenith[i] * overcast + light->sky_grey[0] * light->cloud_cover) * k;
        sky.horizon[i] = (light->sky_horizon[i] * overcast + light->sky_grey[1] * light->cloud_cover) * k;
        sky.ground[i] = (light->sky_ground[i] * overcast + light->sky_grey[2] * light->cloud_cover) * k;
        sky.linear_fog[i] = w->shown.overview ? 0 : linear[i];
    }
    rim(&sky, look);
    return sky;
}
