// gpu/device/src/wire.rs and gpu/surface/src/gpu.rs
#ifndef EXACT_WEB_SURFACE_FRAME_H
#define EXACT_WEB_SURFACE_FRAME_H
#include "../../surface/meter.h"

struct meter_frame {
    uint32_t generation, texture, width, height;
    bool made, pictured, staging;
    uint32_t length, arena, commands;
    uint8_t bytes[4096];
};

void meter_frame_encode(struct meter_frame *frame, const struct surface_meter *meter,
                        uint32_t width, uint32_t height, bool draw, bool present, bool present_only);
#endif
