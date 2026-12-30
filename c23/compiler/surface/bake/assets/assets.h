// game/asset-bake/src/gltf.rs and game/fixtures/plant-life/examples/bake_shaders.rs
#ifndef EXACT_BAKE_ASSETS_H
#define EXACT_BAKE_ASSETS_H
#include "../game.h"
#include "../../assets/model.h"

struct baked_picture {
    char *path;
    bool srgb;
};

struct baked_model {
    struct writer record;
    struct baked_picture *pictures;
    size_t count;
};

struct baked_web {
    struct writer names;
    struct game_asset_family *family;
};

struct writer bake_plant_assets(const char *root, struct baked_web *web);
struct baked_model bake_glb(struct writer source, const char *path);
struct writer bake_rgba_chain(struct writer png, bool srgb, uint32_t *side);
struct writer bake_astc_chain(struct writer rgba, uint32_t side, bool srgb);

#endif
