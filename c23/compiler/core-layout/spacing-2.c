// engine/core-layout/src/spacing.rs
#include "core-layout.h"

// spacing.rs:9-9
#if EXACT_APPLE
#if EXACT_HOST_APPKIT
[[maybe_unused]] static const struct spacing_face FACE = {
    .ascent = 0.9667969f, .descent = 0.2109375f, .capital = 0.70458984f, .whole_points = true};
#else
[[maybe_unused]] static const struct spacing_face FACE = {
    .ascent = 0.95214844f, .descent = 0.24121094f, .capital = 0.70458984f, .whole_points = false};
#endif
#endif
