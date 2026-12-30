#ifndef COMPILER_WEB_FRAGMENT_H
#define COMPILER_WEB_FRAGMENT_H
#include "projection.h"

struct slice web_history_adapter(struct slice mode);
struct slice web_shadow_css(struct slice css);
struct slice web_light_scope_css(struct slice hash, struct slice css);
bool web_fragment_root_valid(struct slice id);
bool web_mount_admit(struct web_projection *context, struct slice *error);
bool web_fragment_document(const struct web_projection *context, struct slice layout, struct slice markup,
                           struct slice *html, struct slice *error);
#endif
