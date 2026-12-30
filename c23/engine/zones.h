// The time zones that a plan holds, as TZif data.
#ifndef ENGINE_ZONES_H
#define ENGINE_ZONES_H
#include "plan.h"

// The seconds east of UTC that `zone` has at `epoch_ms`. False for a zone that the
// plan does not hold, for a time out of range, and for data without an offset there.
bool zone_offset(const struct plan *p, struct slice zone, double epoch_ms, int32_t *seconds);
#endif
