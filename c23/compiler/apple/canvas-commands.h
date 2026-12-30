#ifndef COMPILER_APPLE_CANVAS_COMMANDS_H
#define COMPILER_APPLE_CANVAS_COMMANDS_H
#include "../base/flags.h"

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "apple.h"

bool canvas_commands_validate_list(struct u8_list bytes, struct slice *error);
bool canvas_commands_lower(struct u8_list_list lists, struct command_list *out, struct slice *error);
#endif
#endif
