#ifndef COMPILER_WEB_SOURCE_RANGE_H
#define COMPILER_WEB_SOURCE_RANGE_H
#include "../driver/driver.h"

struct json web_source_range(const struct source_map *map, struct slice directory,
                             struct syntax_span start, struct syntax_span end);
#endif
