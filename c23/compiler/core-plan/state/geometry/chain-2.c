// engine/core-plan/src/state/geometry/chain.rs
#include "../../core-plan.h"

// chain.rs:265-267
// AppKit views can report negative safe area. Screen and content-layout
// obstructions still describe nonnegative distances.
bool native_report_valid_appkit(struct native_report self) {
    return native_report_validate(self, true);
}
