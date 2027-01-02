// What `format.c` gives to the readers of plans inside other envelopes.
#ifndef PLAN_FORMAT_H
#define PLAN_FORMAT_H
#include "plan.h"

// Checks a plan, and reads and checks one, with only the tables of `admitted` allowed.
bool plan_validate_admitted(const struct plan *self, unsigned __int128 admitted, struct plan_error *error);
bool plan_decode_admitted(struct u8_list bytes, unsigned __int128 admitted, struct plan *out, struct plan_error *error);
bool plan_decode_snapshot(struct u8_list bytes, struct slice kind, struct plan *out, struct plan_error *error);
#endif
