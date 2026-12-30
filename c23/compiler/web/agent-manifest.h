#ifndef COMPILER_WEB_AGENT_MANIFEST_H
#define COMPILER_WEB_AGENT_MANIFEST_H
#include "assets.h"

struct plan;
struct web_tool {
    uint32_t index;
    struct json entry;
};
LIST(web_tool_list, struct web_tool);

bool web_agent_tools(const struct plan *plan, struct web_tool_list *tools, struct slice *error);
bool web_agent_manifest(const struct plan *plan, struct web_assets *assets, struct slice *error);
#endif
