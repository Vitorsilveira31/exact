#ifndef COMPILER_WEB_REGION_WAKE_H
#define COMPILER_WEB_REGION_WAKE_H
#include "projection.h"

struct slice web_region_module(const struct web_projection *context, struct slice script);
bool web_region_can_wait(const struct web_projection *context);
void web_region_lazy(struct web_projection *context, struct slice script);
struct slice web_region_shared(const struct web_projection *context, struct slice script);
struct slice web_region_queue(const struct web_projection *context, struct slice initial);
void web_region_wake(struct web_projection *context, struct slice boot_path, struct slice integrity, bool asleep);
struct slice web_region_capture(const struct web_projection *context, struct slice start);
#endif
