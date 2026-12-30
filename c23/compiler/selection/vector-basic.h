#ifndef EXACT_SELECTION_VECTOR_BASIC_H
#define EXACT_SELECTION_VECTOR_BASIC_H
#include "../vector/vector.h"

struct f32_option lower_geometry_length(void *context, enum ids_style_id style);
struct record_geometry_option lower_basic_shape(enum ids_node_type ty,
                                                struct f32_option (*len)(void *, enum ids_style_id),
                                                void *context, bool flat);
#endif
