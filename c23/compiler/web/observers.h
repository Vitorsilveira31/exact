#ifndef COMPILER_WEB_OBSERVERS_H
#define COMPILER_WEB_OBSERVERS_H
#include "../plan/plan.h"

bool web_observer_listener(enum event_kind event, uint32_t node, struct builder *out);
bool web_observer_arguments(enum event_kind event, uint32_t count, struct builder *out);
// Returns whether removing a mounted subtree needs to release listeners.
bool web_observer_runtime(const struct plan *plan, bool dom, bool swaps, bool fields, struct builder *out);
void web_branch_swap(bool retire, bool source_branches, bool offsets, struct builder *out);
#endif
