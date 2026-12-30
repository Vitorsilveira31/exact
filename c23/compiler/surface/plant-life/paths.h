// game/fixtures/plant-life/src/art.rs
#ifndef EXACT_PLANT_PATHS_H
#define EXACT_PLANT_PATHS_H
#include "art.h"

#define CROP(id) "art/plant-" id "-0.glb", "art/plant-" id "-1.glb", "art/plant-" id "-2.glb", \
                 "art/plant-" id "-3.glb", "art/plant-" id "-4.glb", "art/fruit-" id ".glb"

static const char *const paths[] = {
    nullptr, "art/mound.glb", "art/mound-tree.glb", "art/meadow.glb", "art/stall.glb",
    "art/barrel.glb", "art/can.glb", "art/fence-post.glb", "art/fence-rail.glb", "art/lantern.glb",
    "art/path-0.glb", "art/path-1.glb", "art/path-2.glb", "art/tuft-0.glb", "art/tuft-1.glb",
    "art/tuft-2.glb", "art/tuft-3.glb", "art/grass-0.glb", "art/grass-1.glb",
    "art/farmer-body.glb", "art/farmer-arm.glb", "art/farmer-leg.glb",
    "art/keeper-body.glb", "art/keeper-arm.glb", "art/keeper-leg.glb",
    CROP("carrot"), CROP("strawberry"), CROP("blueberry"), CROP("tomato"), CROP("corn"),
    CROP("watermelon"), CROP("pumpkin"), CROP("apple"), CROP("bamboo"), CROP("coconut"),
    CROP("cactus"), CROP("dragon"), CROP("mango"), CROP("grape"),
};
#undef CROP
static_assert(sizeof paths / sizeof *paths == PLANT_MODEL_COUNT);

#endif
