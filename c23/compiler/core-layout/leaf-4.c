// engine/core-layout/src/leaf.rs
#include "core-layout.h"

// leaf.rs:981-983
bool leaf_with_typography(struct layout_driver *driver, struct layout_driver **out, struct slice *error) {
    return leaf_with(driver, leaf_typographic, out, error);
}
