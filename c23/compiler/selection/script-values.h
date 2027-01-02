#ifndef COMPILER_SELECTION_SCRIPT_VALUES_H
#define COMPILER_SELECTION_SCRIPT_VALUES_H
#include "../core-engine/core-engine.h"
#include "../js-value/js-value.h"

bool script_arguments(const struct plan *plan, struct slice source, struct u8_list args, struct json *out,
                      struct slice *error);
bool script_reply(const struct plan *plan, struct slice source, const struct json *result, struct api_reply *out,
                  struct slice *error);
#endif
