// engine/core/src/table_work.rs
#include "core.h"

// table_work.rs:70-77
void table_work_table_work_count(const struct table_work_table_work *self, void (*_add)(void *context, struct table_counters *), void *context) {
    // The counts are kept only in debug builds, which are off: nothing is counted.
    (void)self;
    (void)_add;
    (void)context;
}
