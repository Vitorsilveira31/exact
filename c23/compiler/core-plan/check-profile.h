#ifndef EXACT_CORE_PLAN_CHECK_PROFILE_H
#define EXACT_CORE_PLAN_CHECK_PROFILE_H

#include "core-plan.h"

// The CLI links iOS readers, but admission checks the requested host. Select
// the support.rs host-tool rows without changing the layout of engine types.
#if EXACT_COMPILER
#undef HOST_TOOL
#define HOST_TOOL 1
#endif

#endif
