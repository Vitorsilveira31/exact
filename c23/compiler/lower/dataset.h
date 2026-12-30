// Contract custom properties use the same grammar at lowering and publication.
#ifndef COMPILER_LOWER_DATASET_H
#define COMPILER_LOWER_DATASET_H
#include "../base/base.h"

bool dataset_custom_name(struct slice name, struct slice *error);
bool dataset_custom_value(struct slice text);
const struct slice_slice_slice_triple *dataset_part_for_key(struct slice key);
struct slice_option part_colors_property(struct slice key);
#endif
