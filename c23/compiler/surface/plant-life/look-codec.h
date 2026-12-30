// game/core/src/look_rows.rs and game/fixtures/plant-life/src/tuning.rs
#ifndef COMPILER_SURFACE_PLANT_LIFE_LOOK_CODEC_H
#define COMPILER_SURFACE_PLANT_LIFE_LOOK_CODEC_H
#include "tuning.h"
#include "../game-hash.h"
#include "../hosted/codec.h"

// Identity of the Drawn/Tuning development description, format 2.
// This changes with the schema and model declarations, never with picture.scene.
#ifndef EXACT_PLANT_LOOK_DESCRIPTION
#define EXACT_PLANT_LOOK_DESCRIPTION UINT64_C(0xc06df0ceacf74068)
#endif

enum look_value { LOOK_FLOAT, LOOK_TRIPLE, LOOK_FLAG, LOOK_CURVE, LOOK_BLOOM };
struct look_field {
    const char *name;
    enum look_value kind;
    size_t offset;
};

struct look_record {
    const struct look_field *fields;
    unsigned count;
};

struct look_key {
    const char *name;
    size_t offset;
    uint8_t bit;
};

struct look_type {
    const char *name;
    struct look_record record;
    struct look_key keys[4];
};

#define FIELD(type, member, kind) {#member, LOOK_##kind, offsetof(struct plant_##type, member)}
static const struct look_field daylight_fields[] = {
    FIELD(daylight, sun_strength, FLOAT),
    FIELD(daylight, sun_noon, TRIPLE),
    FIELD(daylight, sun_horizon, TRIPLE),
    FIELD(daylight, sun_shadows, FLAG),
    FIELD(daylight, fill_night, FLOAT),
    FIELD(daylight, fill_day, FLOAT),
    FIELD(daylight, fill_colour, TRIPLE),
    FIELD(daylight, fill_direction, TRIPLE),
    FIELD(daylight, sky_zenith, TRIPLE),
    FIELD(daylight, sky_horizon, TRIPLE),
    FIELD(daylight, sky_ground, TRIPLE),
    FIELD(daylight, sky_grey, TRIPLE),
    FIELD(daylight, cloud_cover, FLOAT),
    FIELD(daylight, sun_disc, FLOAT),
    FIELD(daylight, ambient, FLOAT),
    FIELD(daylight, fog_density, FLOAT),
    FIELD(daylight, fog_falloff, FLOAT),
    FIELD(daylight, fog_base, FLOAT),
};
static const struct look_field night_fields[] = {
    FIELD(night, lantern_colour, TRIPLE),
    FIELD(night, lantern_strength, FLOAT),
    FIELD(night, moon_strength, FLOAT),
    FIELD(night, moon_colour, TRIPLE),
    FIELD(night, begins_below_horizon, FLOAT),
};
static const struct look_field framing_fields[] = {
    FIELD(framing, eye_height, FLOAT),
    FIELD(framing, eye_distance, FLOAT),
    FIELD(framing, look_height, FLOAT),
    FIELD(framing, lens_angle, FLOAT),
    FIELD(framing, near_plane, FLOAT),
};
static const struct look_field bloom_fields[] = {
    FIELD(bloom, threshold, FLOAT),
    FIELD(bloom, intensity, FLOAT),
    FIELD(bloom, radius, FLOAT),
};
static const struct look_field tone_fields[] = {
    FIELD(tone, bloom, BLOOM),
    FIELD(tone, curve, CURVE),
    FIELD(tone, exposure, FLOAT),
    FIELD(tone, contrast, FLOAT),
    FIELD(tone, saturation, FLOAT),
    FIELD(tone, lift, FLOAT),
    FIELD(tone, gain, FLOAT),
};
#undef FIELD

enum {
    LOOK_NIGHT = 1 << 4,
    LOOK_GARDEN = 1 << 5,
    LOOK_OVERVIEW = 1 << 6,
    LOOK_TONE = 1 << 7,
};

#define RECORD(fields) {fields, sizeof(fields) / sizeof((fields)[0])}
#define KEY(field, bit) {#field, offsetof(struct plant_tuning, field), bit}
static const struct look_record bloom_record = RECORD(bloom_fields);
static const struct look_type look_types[] = {
    {"Daylight", RECORD(daylight_fields), {KEY(clear, 1), KEY(rain, 2), KEY(snow, 4), KEY(storm, 8)}},
    {"Night", RECORD(night_fields), {KEY(night, LOOK_NIGHT)}},
    {"Framing", RECORD(framing_fields), {KEY(garden, LOOK_GARDEN), KEY(overview, LOOK_OVERVIEW)}},
    {"Tone", RECORD(tone_fields), {{"default", offsetof(struct plant_tuning, tone), LOOK_TONE}}},
};
#undef KEY
#undef RECORD

// The field declaration order is the wire order, regardless of padding or
// the order in which the source spells named fields.
static inline void look_fields(struct codec *c, struct look_record record, uint8_t *at) {
    for (unsigned i = 0; i < record.count; ++i) {
        const struct look_field *field = &record.fields[i];
        void *dest = at + field->offset;
        switch (field->kind) {
        case LOOK_FLAG:
            *(bool *)dest = flag(c, *(bool *)dest);
            break;
        case LOOK_CURVE: {
            uint32_t curve = bits(c, *(enum plant_tone_curve *)dest, 4);
            if (curve > PLANT_TONE_FILMIC)
                c->failed = true;
            else
                *(enum plant_tone_curve *)dest = (enum plant_tone_curve)curve;
            break;
        }
        case LOOK_BLOOM:
            look_fields(c, bloom_record, dest);
            break;
        case LOOK_FLOAT:
        case LOOK_TRIPLE:
            for (unsigned k = 0; k < (field->kind == LOOK_FLOAT ? 1u : 3u); ++k) {
                float *value = (float *)dest + k;
                number(c, value);
                uint32_t word;
                __builtin_memcpy(&word, value, sizeof word);
                if ((word & UINT32_C(0x7fffffff)) > UINT32_C(0x7f800000) && word != UINT32_C(0x7fc00000))
                    c->failed = true;
            }
            break;
        }
    }
}

// LookPart hashes two byte slices. The encoded length of each slice is a u64.
static inline uint64_t look_digest(uint64_t description, const uint8_t *rows, size_t length) {
    uint64_t v[4];
    game_hash_begin(v);
    game_hash_absorb(v, 8);
    game_hash_absorb(v, description);
    game_hash_absorb(v, length);
    struct codec c = {.read = rows, .size = length};
    while (length - c.at >= 8)
        game_hash_absorb(v, bits(&c, 0, 8));
    uint64_t tail = bits(&c, 0, length - c.at);
    return game_hash_finish(v, tail | (((uint64_t)length + 24) << 56));
}
#endif
