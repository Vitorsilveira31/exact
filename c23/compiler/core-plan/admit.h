#ifndef CORE_PLAN_ADMIT_H
#define CORE_PLAN_ADMIT_H
#include "core-plan.h"

// engine/core-plan/src/state/boot.rs, Admitted::new. Use the links after the host has
// selected routing and metrics. A refusal leaves the caller's previous selection intact.
static inline bool boot_admitted_new(void *, struct plan_input input, struct core_plan_links links,
                                     struct boot_admitted *out, struct slice *error) {
    struct vm_admission admission = {};
    struct plan_view view = {input.plan, input.digest};
    TRY(core_plan_links_inspect_input(links, view, &admission, error));
    TRY(admission_support_require_supported(&admission, error));
    *out = (struct boot_admitted){.plan = input.plan, .links = links, .used = admission.used};
    return true;
}
#endif
