// host/{linux,windows}/api: shared SHA-256 package framing.
#ifndef EXACT_SELECTION_DEV_DESKTOP_PACKAGE_H
#define EXACT_SELECTION_DEV_DESKTOP_PACKAGE_H
#include "../base/common.h"

// Builds the 32-byte SHA-256 prefix, JSON header line, and ordered payload chunks.
bool dev_desktop_package_encode(struct slice header, struct slice_list payloads,
                                struct u8_list *out, struct slice *error);
#endif
