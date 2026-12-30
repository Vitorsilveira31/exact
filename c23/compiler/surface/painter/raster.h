#ifndef EXACT_SURFACE_PAINTER_RASTER_H
#define EXACT_SURFACE_PAINTER_RASTER_H
#include "painter.h"

// A zero-width stroke fills the contour. Each line is an independent open path.
bool painter_shape(struct game_painter *p, struct paint_shape shape, float stroke, struct paint_color color);
#endif
