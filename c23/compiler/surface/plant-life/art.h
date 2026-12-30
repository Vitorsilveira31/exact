// game/fixtures/plant-life/src/art.rs
#ifndef EXACT_PLANT_ART_H
#define EXACT_PLANT_ART_H
#include "../assets/model.h"
#include "balance.h"

enum plant_model {
    PLANT_MODEL_NONE,
    PLANT_MOUND, PLANT_MOUND_TREE, PLANT_MEADOW, PLANT_STALL, PLANT_BARREL_MODEL, PLANT_CAN,
    PLANT_FENCE_POST, PLANT_FENCE_RAIL, PLANT_LANTERN,
    PLANT_PATH_0, PLANT_PATH_1, PLANT_PATH_2,
    PLANT_TUFT_0, PLANT_TUFT_1, PLANT_TUFT_2, PLANT_TUFT_3, PLANT_GRASS_0, PLANT_GRASS_1,
    PLANT_FARMER_BODY, PLANT_FARMER_ARM, PLANT_FARMER_LEG,
    PLANT_KEEPER_BODY, PLANT_KEEPER_ARM, PLANT_KEEPER_LEG,
    PLANT_MODEL_CROPS,
    PLANT_MODEL_COUNT = PLANT_MODEL_CROPS + PLANT_KINDS * 6,
};

static inline enum plant_model plant_crop_model(uint8_t kind, uint8_t stage) {
    return PLANT_MODEL_CROPS + kind * 6 + stage;
}
static inline enum plant_model plant_fruit_model(uint8_t kind) {
    return plant_crop_model(kind, 5);
}

struct plant_art {
    struct game_model models[PLANT_MODEL_COUNT];
    const struct game_asset_entry *entries[PLANT_MODEL_COUNT];
};

// Models borrow the family's records through the last draw.
const char *plant_art_load(const struct game_asset_family *family, struct plant_art *out);
const char *plant_art_groups(uint64_t groups[PLANT_KINDS + 1]);
const char *plant_art_order(const struct game_asset_family *family, const uint64_t groups[PLANT_KINDS + 1],
                            uint32_t order[PLANT_MODEL_COUNT - 1]);
#endif
