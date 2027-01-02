#ifndef EXACT_SELECTION_SCRIPT_MODULE_H
#define EXACT_SELECTION_SCRIPT_MODULE_H
#include "script-js.h"
#include "../core-engine/core-engine.h"

struct script_module {
    const struct plan *plan;
    struct slice program;
    struct slice_list sources;
    struct script_grants grants;
};

bool script_module_compile(struct script_module *module, struct slice app, const struct plan *plan,
                           struct slice *error);
bool script_module_call(struct script_module *module, struct slice source, bool one_shot,
                        const struct script_fetch *fetch, struct u8_list args,
                        struct api_reply *reply, bool *answered,
                        struct slice *error);
#endif
