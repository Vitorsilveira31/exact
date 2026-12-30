#ifndef EXACT_GAME_RENDER_POST_H
#define EXACT_GAME_RENDER_POST_H
#include "render-3d.h"

struct game_scene_targets;

const char *game_post(struct game_frame *frame, const struct game_3d_scene *scene,
                      const struct game_scene_targets *targets, bool fresh, bool resized, void **post);
void game_post_drop(void *post);
#endif
