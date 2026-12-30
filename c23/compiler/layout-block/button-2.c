// layout/block/src/button.rs
#include "layout-block.h"

// button.rs:112-115
struct button_frame button_frame_with_inline_labels(struct button_frame self) {
    self.inline_labels = true;
    return self;
}
