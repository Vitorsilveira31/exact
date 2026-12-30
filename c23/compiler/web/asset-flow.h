#ifndef COMPILER_WEB_ASSET_FLOW_H
#define COMPILER_WEB_ASSET_FLOW_H
#include "projection.h"

struct web_asset_flow;
void web_color_sources(const struct plan *plan, struct plan_code code, struct u32_option arm,
                       struct slice_set *out);
void web_asset_sources(struct web_asset_flow **cache, const struct plan *plan, struct plan_code code,
                       struct u32_option arm, struct slice_set *out);
#endif
