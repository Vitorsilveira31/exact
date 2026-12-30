#ifndef COMPILER_DRIVER_MANIFEST_STREAM_H
#define COMPILER_DRIVER_MANIFEST_STREAM_H
#include "driver.h"

bool manifest_event_stream(const struct json *value, struct event_stream *out, struct slice *error);
#endif
