// Embedded game page and Contract HUD (LLP 1225.003 D1).
#ifndef COMPILER_WEB_GAME_H
#define COMPILER_WEB_GAME_H
#include "../base/library.h"
struct web_projection;

bool web_game(struct web_projection *context, struct slice *error);
struct json web_game_schema(bool plant);

#endif
