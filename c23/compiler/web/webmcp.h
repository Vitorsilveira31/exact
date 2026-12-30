#ifndef COMPILER_WEB_WEBMCP_H
#define COMPILER_WEB_WEBMCP_H
#include "agent-manifest.h"

struct web_projection;
bool web_tools_enabled(const struct web_projection *context);
bool web_tool_actions(struct web_projection *context, struct slice *error);
bool web_tool_runtime(struct web_projection *context, struct builder *out, struct slice *error);
#endif
