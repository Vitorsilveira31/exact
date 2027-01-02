#ifndef COMPILER_SCRIPT_JS_H
#define COMPILER_SCRIPT_JS_H

#include "../base/library.h"

struct script_js;

bool script_js_open(struct slice program, struct script_js **out, struct slice *error);
bool script_js_call(struct script_js *self, struct slice source, const struct json *arguments,
                    struct json *result, struct slice *error);
void script_js_close(struct script_js *self);

#endif
