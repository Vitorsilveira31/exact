// The Canvas product links its provider into the same archive as the session.
#ifndef EXACT_APPLE_SOURCES_H
#define EXACT_APPLE_SOURCES_H

#include "apple.h"

#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
bool apple_sources_register(const struct plan *plan, struct slice *error);
struct api_reply apple_sources_reply(struct slice source, struct u8_list args);
#endif
#endif
