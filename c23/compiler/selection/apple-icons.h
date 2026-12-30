#ifndef COMPILER_SELECTION_APPLE_ICONS_H
#define COMPILER_SELECTION_APPLE_ICONS_H
#include "../base/common.h"

struct apple_icon {
    struct slice name;
    struct u8_list png;
};

struct apple_catalog {
    struct apple_icon *at;
    uint32_t count, room;
    struct json launch;
};

bool apple_catalog_read(struct slice app, struct json manifest, struct apple_catalog *out, struct slice *error);
bool apple_asset_path(struct slice app, struct slice source, struct slice *out);
bool apple_icons(struct slice app, struct slice destination, bool *written, struct slice *error);
#endif
