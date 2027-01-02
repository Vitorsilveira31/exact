#ifndef COMPILER_SCRIPT_JS_H
#define COMPILER_SCRIPT_JS_H

#include "../base/library.h"
#include "../grants/grants.h"

struct script_js;
struct api_reply;

struct script_fetch {
    void *context;
    bool (*request)(void *context, struct slice method, struct slice url,
                    struct slice_slice_pair_list headers, struct u8_list body,
                    struct api_reply *reply, struct slice *error);
};

struct script_grants {
    struct grant_set allowed;
    struct slice_slice_map presence;
};

bool script_js_open(struct slice program, const struct script_grants *grants, struct script_js **out,
                    struct slice *error);
bool script_js_call(struct script_js *self, struct slice source, bool one_shot,
                    const struct script_fetch *fetch, const struct json *arguments,
                    struct json *result, struct slice *error);
void script_js_close(struct script_js *self);

#endif
