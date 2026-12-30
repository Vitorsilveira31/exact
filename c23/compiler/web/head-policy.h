#ifndef COMPILER_WEB_HEAD_POLICY_H
#define COMPILER_WEB_HEAD_POLICY_H
#include "projection.h"

bool web_region_policy(const struct web_projection *context, struct slice path, struct json *policies,
                       bool imports, struct slice *error);

bool web_policy_origin(struct web_projection *context, struct slice directive, struct slice origin,
                       struct slice *error);
bool web_policy_configure(struct web_projection *context, const struct json *web, struct slice *error);
bool web_head_policies(const struct web_projection *context, struct slice_slice_pair_list pages,
                       struct web_build *build, struct slice *error);
#endif
