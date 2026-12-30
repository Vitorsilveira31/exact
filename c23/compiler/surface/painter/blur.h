// gpu/painter/src/gpu_blur.rs
#ifndef EXACT_SURFACE_PAINTER_BLUR_H
#define EXACT_SURFACE_PAINTER_BLUR_H
#include "painter.h"

bool painter_blur(struct game_painter *p, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                  float sigma, struct paint_color tint);
#endif
