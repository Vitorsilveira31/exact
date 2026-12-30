#ifndef COMPILER_SELECTION_IOS_HEADER_H
#define COMPILER_SELECTION_IOS_HEADER_H
#include "ios-links.h"

struct ios_header {
    struct slice text;
};

bool ios_header(struct ios_links *h, struct ios_header *out);
void ios_header_fields(struct ios_links *h, struct builder *header);
bool ios_haptic_commands(const struct ios_links *h);
#endif
