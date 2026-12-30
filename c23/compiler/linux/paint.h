#ifndef EXACT_LINUX_PAINT_H
#define EXACT_LINUX_PAINT_H
#include "frame.h"
#include "../scene/scene.h"

enum { LINUX_FONT_SIZE = 16 };
struct scene_metrics linux_measure(void *context, const struct text_measure_request *request);
bool linux_paint(const struct snapshot_snapshot *scene, uint32_t width, uint32_t height,
                 uint32_t *pixels, struct slice *error);
#endif
