#ifndef EXACT_PLAN_ANALYSIS_ACTIVITY_H
#define EXACT_PLAN_ANALYSIS_ACTIVITY_H
#include "../base/common.h"

enum { ACTIVITY_PAYLOAD_LIMIT = 4096 };
uint64_t activity_payload_bytes(struct slice kind, struct slice generation, struct slice shape,
                                const struct json *state);

#endif
