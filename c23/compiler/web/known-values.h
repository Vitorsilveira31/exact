#ifndef COMPILER_WEB_KNOWN_VALUES_H
#define COMPILER_WEB_KNOWN_VALUES_H
#include "output.h"

bool web_known_values(const struct plan *plan, const struct sites *sites, struct plan *result,
                      struct slice *error);
#endif
