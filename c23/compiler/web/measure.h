#ifndef COMPILER_WEB_MEASURE_H
#define COMPILER_WEB_MEASURE_H
#include "output.h"
bool web_brotli_size(struct slice bytes, uint32_t quality, size_t *size);
bool web_measure(struct slice_slice_map files, struct slice_u32_map statuses, bool compress,
                 struct json *result, struct slice *error);
#endif
