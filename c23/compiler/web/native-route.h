#ifndef COMPILER_WEB_NATIVE_ROUTE_H
#define COMPILER_WEB_NATIVE_ROUTE_H
#include "projection.h"
struct web_link_probe {
    struct slice target;
    bool sent, commanded;
    struct u32_option changed;
};
bool web_probe_link(struct web_projection *context, struct plan_code body, struct web_link_probe *probe);
#endif
