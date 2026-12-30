#ifndef EXACT_PLANT_SOLIDS_H
#define EXACT_PLANT_SOLIDS_H
#include "../render-core/render-3d.h"
#include "picture.h"

// Pass zeroed meshes and drop them even after a partial allocation.
// The second half of each index array draws the same shape with mirrored winding.
bool plant_solids(struct game_3d_mesh meshes[PLANT_DISC + 1]);
void plant_solids_drop(struct game_3d_mesh meshes[PLANT_DISC + 1]);
#endif
