#ifndef EXACT_SURFACE_VECTOR_SWARM_OVERLAY_H
#define EXACT_SURFACE_VECTOR_SWARM_OVERLAY_H
#include "sim.h"
#include "../painter/painter.h"
#include "../render-core/render.h"

struct swarm_overlay {
    struct game_painter painter;
#if defined(__ANDROID__)
    const struct world_callbacks *callbacks;
#endif
};

void swarm_overlay_drop(struct swarm_overlay *overlay);
const char *swarm_overlay_draw(struct swarm_overlay *overlay, const struct vector_swarm *simulation,
                               struct game_frame *frame, struct game_view view,
                               struct vector_swarm_telemetry *telemetry);
#if defined(__ANDROID__)
void swarm_overlay_android(struct swarm_overlay *overlay, const struct world_callbacks *callbacks);
#endif
#endif
