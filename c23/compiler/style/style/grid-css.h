#ifndef STYLE_GRID_CSS_H
#define STYLE_GRID_CSS_H
#include "../style.h"

struct slice grid_placement_css(const struct grid_line *start, const struct grid_line *end);
bool grid_placement_lines(struct slice text, struct grid_line *start, struct grid_line *end);
#endif
