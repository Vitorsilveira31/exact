#ifndef EXACT_GAME_BAKE_PLANT_H
#define EXACT_GAME_BAKE_PLANT_H
#include "game.h"

enum { PLANT_MODULES = 5 };
char *plant_file(const char *root, const char *relative);
char *plant_solids(const char *root);
char *plant_post(const char *root);
char *plant_particles(const char *root);
void plant_sources(struct shader *shaders, const char *root);
#endif
