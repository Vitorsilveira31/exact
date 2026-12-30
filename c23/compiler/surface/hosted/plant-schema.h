// game/fixtures/plant-life/src/{lib,drawn,garden,gardener,paged,schedule}.rs
#ifndef COMPILER_SURFACE_HOSTED_PLANT_SCHEMA_H
#define COMPILER_SURFACE_HOSTED_PLANT_SCHEMA_H
#include "codec.h"
#include "../plant-life/plant-life.h"

enum plant_type {
    PT_BOOL = 0, PT_U8 = 1, PT_U16 = 2, PT_U32 = 3, PT_U64 = 4, PT_F32 = 9,
    PT_ENTITY = 17, PT_VEC3, PT_QUAT, PT_POSE, PT_ENTITY_OPT, PT_HELD, PT_TILE,
    PT_FRUITS, PT_COUNTS, PT_TILES, PT_ENTRIES, PT_ORDERED, PT_DUE, PT_EVENT,
    PT_TILE_ENTRY, PT_GESTURE, PT_SEEDED, PT_PLACEMENT, PT_SKY, PT_ARGS,

    // Save order is ascending unsigned name ID, separately for columns and resources.
    PT_BAGGED, PT_PLANT, PT_LINKS, PT_GARDENER, PT_FRUIT, PT_SHOWN, PT_TRANSFORM, PT_STYLE,
    PT_PLOTS, PT_FARM, PT_CLOCK, PT_RULES, PT_WEATHER, PT_SHOP, PT_CENSUS, PT_SCHEDULE,
    PT_END,
};

struct plant_type_record {
    const char *name;
    uint8_t count;
    uint8_t fields[12];
};

static const struct plant_type_record plant_types[] = {
    [PT_ENTITY] = {"Entity", 2, {PT_U32, PT_U32}},
    [PT_VEC3] = {"Vec3", 3, {PT_F32, PT_F32, PT_F32}},
    [PT_QUAT] = {"Quat", 4, {PT_F32, PT_F32, PT_F32, PT_F32}},
    [PT_POSE] = {"Pose", 3, {PT_VEC3, PT_QUAT, PT_VEC3}},
    [PT_DUE] = {"Due", 2, {PT_U64, PT_U64}},
    [PT_EVENT] = {"Event", 4, {}},
    [PT_TILE_ENTRY] = {"plant-life.tile-entry", 2, {PT_U32, PT_ENTITY}},
    [PT_ORDERED] = {"plant-life.queue-entry", 2, {PT_DUE, PT_EVENT}},
    [PT_GESTURE] = {"Gesture", 6, {}},
    [PT_SEEDED] = {"Seeded", 12, {}},
    [PT_PLACEMENT] = {"Placement", 2, {}},
    [PT_SKY] = {"Sky", 4, {}},
    [PT_ARGS] = {"Args", 3, {PT_BOOL, PT_PLACEMENT, PT_SEEDED}},
    [PT_BAGGED] = {"Bagged", 5, {PT_U32, PT_U8, PT_F32, PT_U8, PT_BOOL}},
    [PT_PLANT] = {"Plant", 8, {PT_U8, PT_TILE, PT_U64, PT_U64, PT_U8, PT_BOOL, PT_BOOL, PT_FRUITS}},
    [PT_LINKS] = {"exact.links", 5, {PT_ENTITY_OPT, PT_ENTITY_OPT, PT_ENTITY_OPT, PT_ENTITY_OPT, PT_ENTITY_OPT}},
    [PT_GARDENER] = {"Gardener", 7, {PT_VEC3, PT_F32, PT_F32, PT_F32, PT_GESTURE, PT_U64, PT_VEC3}},
    [PT_FRUIT] = {"Fruit", 10, {PT_U8, PT_ENTITY, PT_U8, PT_U64, PT_U64, PT_BOOL, PT_BOOL, PT_BOOL, PT_F32, PT_U8}},
    [PT_SHOWN] = {"Shown", 3, {PT_U32, PT_BOOL, PT_BOOL}},
    [PT_TRANSFORM] = {"Transform", 1, {PT_POSE}},
    [PT_STYLE] = {"ViewStyle", 2, {PT_U8, PT_BOOL}},
    [PT_PLOTS] = {"Plots", 2, {PT_U16, PT_TILES}},
    [PT_FARM] = {"Farm", 12, {PT_U64, PT_U8, PT_U8, PT_COUNTS, PT_HELD, PT_U64, PT_U64,
                             PT_U32, PT_U32, PT_U64, PT_COUNTS, PT_U32}},
    [PT_CLOCK] = {"GardenClock", 2, {PT_U64, PT_U64}},
    [PT_RULES] = {"Rules", 2, {PT_PLACEMENT, PT_SEEDED}},
    [PT_WEATHER] = {"Weather", 3, {PT_SKY, PT_U64, PT_U32}},
    [PT_SHOP] = {"Shop", 3, {PT_COUNTS, PT_U64, PT_U32}},
    [PT_CENSUS] = {"Census", 4, {PT_U32, PT_U32, PT_U32, PT_U32}},
    [PT_SCHEDULE] = {"Schedule", 3, {PT_ENTRIES, PT_U64, PT_U64}},
};

static void plant_shape(struct codec *c, enum plant_type t) {
    if (t <= PT_F32) {
        fixed(c, t, 1);
        return;
    }
    if (t == PT_TILES || t == PT_ENTRIES) {
        fixed(c, 12, 1);
        plant_shape(c, t == PT_TILES ? PT_TILE_ENTRY : PT_ORDERED);
        return;
    }
    if (t == PT_TILE || t == PT_COUNTS || t == PT_FRUITS) {
        fixed(c, 13, 1);
        fixed(c, t == PT_TILE ? 2 : t == PT_COUNTS ? PLANT_KINDS : PLANT_MAX_SLOTS, 4);
        plant_shape(c, t == PT_TILE ? PT_U16 : t == PT_COUNTS ? PT_U32 : PT_ENTITY_OPT);
        return;
    }
    if (t == PT_ENTITY_OPT || t == PT_HELD) {
        fixed(c, 14, 1);
        plant_shape(c, t == PT_HELD ? PT_U8 : PT_ENTITY);
        return;
    }
    const struct plant_type_record *record = &plant_types[t];
    bool variants = t == PT_EVENT || (t >= PT_GESTURE && t <= PT_SKY);
    fixed(c, variants ? 16 : 15, 1);
    fixed(c, name_id(record->name), 8);
    fixed(c, record->count, 4);
    for (uint32_t i = 0; i < record->count; ++i) {
        fixed(c, i, 4);
        if (!variants) {
            plant_shape(c, record->fields[i]);
        } else if (t == PT_EVENT && i < 2) {
            fixed(c, 1, 4);
            fixed(c, 0, 4);
            plant_shape(c, PT_ENTITY);
        } else {
            fixed(c, 0, 4);
        }
    }
}
#endif
