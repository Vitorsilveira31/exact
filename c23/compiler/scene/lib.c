// scene/src/lib.rs
#include "scene.h"

#if EXACT_NATIVE
// lib.rs:131-135
struct u32_u32_u32_u32_tuple dialog_command_native_arguments(struct dialog_command self) {
    struct u32_u32_pair source = {};
    if (self.popover.some && self.popover.value.source.some)
        source = self.popover.value.source.value;
    uint32_t generation = self.popover.some ? self.popover.value.generation : 0;
    return (struct u32_u32_u32_u32_tuple){scene_dialog_command(self.action), generation, source.first,
                                          source.second};
}
#endif
