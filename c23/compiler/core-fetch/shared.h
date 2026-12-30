// Names that more than one file shares and that the generated header does not declare.
#ifndef CORE_FETCH_SHARED_H
#define CORE_FETCH_SHARED_H
#include "core-fetch.h"

// lib.c: the failures of a declared fetch, with the plan's own messages for refusals.
extern const struct fetch_failures REFUSAL_FAILURES;
#endif
