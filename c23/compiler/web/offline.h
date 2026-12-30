#ifndef COMPILER_WEB_OFFLINE_H
#define COMPILER_WEB_OFFLINE_H
#include "assets.h"

struct web_offline {
    struct slice directory;
    struct slice start;
    struct slice_list except;
};

bool web_offline_prepare(const struct json *setting, struct web_offline *out, struct slice *error);
bool web_offline_finish(struct web_assets *assets, const struct web_offline *config, struct slice *error);
#endif
