#ifndef COMPILER_SDUI_CHART_H
#define COMPILER_SDUI_CHART_H
#include "cells.h"

struct sdui_chart {
    struct u8_list wire;
    struct slice targets;
};

bool sdui_lower_chart(uint8_t mark, uint16_t series_idx, struct slice name, struct sdui_point_list points,
                      uint8_t fmt, float width, float height, bool targets, struct sdui_chart *out);
#endif
