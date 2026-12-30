#ifndef COMPILER_WEB_BUILD_RECORD_H
#define COMPILER_WEB_BUILD_RECORD_H
#include "assets.h"

bool web_read_build_record(struct slice bytes, struct json *receipt, struct web_asset_stamp *stamp,
                           struct slice *error);
#endif
