#ifndef COMPILER_WEB_WOFF2_H
#define COMPILER_WEB_WOFF2_H
#include "../base/common.h"

// Encode a single TrueType or OpenType face for static publication (LLP 1019).
bool web_woff2(struct slice source, struct slice *out, struct slice *error);
#endif
