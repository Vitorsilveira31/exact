// scene/src/text.rs
#include "scene.h"

// text.rs:45-47
int32_t text_line_offer(int32_t units) {
    return units == INT32_MAX ? INT32_MAX : units + 1;
}
