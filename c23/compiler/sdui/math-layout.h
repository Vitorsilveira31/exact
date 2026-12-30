#ifndef COMPILER_SDUI_MATH_LAYOUT_H
#define COMPILER_SDUI_MATH_LAYOUT_H
#include "leaf.h"

int32_t sdui_layout_math(struct slice ast, float font, bool bold, struct sdui_leaf *scene);
int32_t sdui_diagram_labels(struct slice bytes, struct sdui_leaf *scene);
#endif
