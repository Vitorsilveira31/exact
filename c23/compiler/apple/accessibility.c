// apple/src/accessibility.rs
#include "apple.h"
#include "../base/host.h"

#if !EXACT_CORE_PRODUCT
// accessibility.rs:8-10
void exact_links_accessibility_walk(void *raw) {
    HOST_CALL;
    ((struct links_registry *)raw)->accessible = true;
}

// accessibility.rs:15-17
void exact_links_accessibility_receipts(void *raw) {
    HOST_CALL;
    ((struct links_registry *)raw)->accessible = true;
}

// accessibility.rs:22-24
void exact_links_accessibility_row_pairs(void *raw) {
    HOST_CALL;
    ((struct links_registry *)raw)->accessible = true;
}
#endif
