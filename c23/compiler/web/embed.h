// Embedded Web publications (LLP 1212.002).
#ifndef COMPILER_WEB_EMBED_H
#define COMPILER_WEB_EMBED_H
#include "publish.h"

bool web_embed_options(const struct web_recording *options, struct slice *error);
bool web_rewrite_code(struct slice js, struct slice_list from, struct slice_list to,
                      struct slice *out, struct slice *error);
bool web_bundle_module(const struct web_projection *context, struct slice css, struct slice markup,
                       struct slice *out, struct slice *error);
#endif
