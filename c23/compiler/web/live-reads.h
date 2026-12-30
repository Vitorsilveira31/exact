#ifndef COMPILER_WEB_LIVE_READS_H
#define COMPILER_WEB_LIVE_READS_H
#include "projection.h"

bool web_live_reads(const struct plan *plan);
bool web_live_runtime(const struct web_projection *page, struct builder *out, struct slice *error);
#endif
