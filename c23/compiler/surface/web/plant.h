// game/fixtures/plant-life-contract-web/src/lib.rs
#ifndef EXACT_WEB_PLANT_H
#define EXACT_WEB_PLANT_H
#include "worker.h"
#include "../plant-life/hud-json.h"
#include "../assets/bundle.h"
#if EXACT_WEB_DEVELOPMENT
#include "../plant-life/tuning.h"
#endif

struct web_plant {
    struct plant_world *world;
    struct plant_hud_projector *hud;
    struct plant_visual *visual;
    struct game_asset_family *assets;
    struct web_plant_assets *shelf;
    struct web_plant_sound *sound;
    uint64_t presented;
    enum plant_placement argument_placement;
    bool failed, cues_attached;
#if EXACT_WEB_DEVELOPMENT
    struct plant_tuning tuning;
    uint8_t tuned_rows;
#endif
};

#if EXACT_WEB_DEVELOPMENT
bool web_plant_has_looks(const struct web_plant *p);
#endif
uint64_t web_plant_facts_id(void);
const char *web_plant_shelf_new(struct web_plant *p);
void web_plant_assets_drop(struct web_plant *p);
void web_plant_assets_rebuild(struct web_plant *p);
bool web_plant_arrived(struct game_web *s);
const char *web_plant_advance_assets(struct game_web *s);
void web_plant_sound_observe(struct web_plant *p, const struct plant_cue *cue);
void web_plant_sound_deliver(struct web_plant *p, uint32_t presentations);
void web_plant_sound_reset(struct web_plant *p);
void web_plant_sound_drop(struct web_plant *p);
void web_plant_restored(struct game_web *s);
#endif
