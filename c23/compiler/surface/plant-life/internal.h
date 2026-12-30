#ifndef EXACT_PLANT_LIFE_INTERNAL_H
#define EXACT_PLANT_LIFE_INTERNAL_H
#include "plant-life.h"

void plant_fold_cue(struct plant_world *w, const struct plant_cue *cue);
void plant_publish_cue(struct plant_world *w, struct plant_cue *cue);
void *plant_reserve(struct plant_world *w, void *block, uint32_t *capacity, uint32_t count, size_t size);
plant_entity plant_spawn(struct plant_world *w, enum plant_slot_kind kind);
uint64_t plant_garden_seed(uint64_t seed);
void plant_contract_tick(struct plant_world *w, const struct game_input *input);
void plant_update_light(struct plant_world *w, uint64_t tick_offset);
const struct game_action *plant_action(const struct game_input *input, struct game_text name);
uint32_t plant_u32(const uint8_t *bytes);
#endif
