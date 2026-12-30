// engine/core/src/scene_delta.rs
#include "core.h"

// scene_delta.rs:33-35
struct bool_option scene_delta_text_with_str_bool_option(const struct scene_delta_text *self,
                                                         struct bool_option (*read)(void *context,
                                                                                    struct slice),
                                                         void *context) {
    return read(context, self->value);
}
