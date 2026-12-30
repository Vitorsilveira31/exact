// game/fixtures/plant-life/src/published.rs
#ifndef EXACT_PLANT_PUBLISHED_H
#define EXACT_PLANT_PUBLISHED_H
#include "plant-life.h"

// The caller supplies room for w->farm.bag IDs. The result stays valid until the backpack changes.
bool plant_harvest_order(const struct plant_world *w, plant_entity *out, uint32_t capacity);
#endif
