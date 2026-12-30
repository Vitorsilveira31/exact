#ifndef COMPILER_SDUI_SCENE_TURN_H
#define COMPILER_SDUI_SCENE_TURN_H
#include "scene.h"

int32_t sdui_commit_scene(ExactSduiHost *host, const struct sdui_scene *prev,
                          struct sdui_scene next, struct sdui_scene *out);
#endif
