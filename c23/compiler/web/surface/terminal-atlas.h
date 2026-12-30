// gpu/surface/web/src/glyphs.rs
#ifndef COMPILER_WEB_SURFACE_TERMINAL_ATLAS_H
#define COMPILER_WEB_SURFACE_TERMINAL_ATLAS_H
#include "../../surface/atlas.h"

bool terminal_metrics(float font_size, float out[3]);
bool terminal_grid_prepare(struct terminal_cache **cache, const struct surface_terminal_frame *frame,
                           struct terminal_grid *out);
#endif
