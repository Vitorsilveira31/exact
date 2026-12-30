// exact-scene/out/motion.rs
#include "../scene.h"

// motion.rs:576-579
// Whether the row names a timeline, read from its header alone.
bool motion_names_timeline(struct slice wire) {
    if (wire.length < 8)
        return false;
    struct u8_list header = {};
    struct slice error = {};
    if (!shadow_decode_base64((struct slice){wire.at, 8}, &header, &error))
        return false;
    return header.count > 4 && header.at[4] == TIMELINE_VERSION;
}
