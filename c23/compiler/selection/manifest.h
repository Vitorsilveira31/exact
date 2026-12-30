#ifndef EXACT_SELECTION_MANIFEST_H
#define EXACT_SELECTION_MANIFEST_H
#include "queries.h"

bool select_clipboard_writer(const struct plan *plan, struct json manifest, struct slice *answer,
                             struct slice *error);
bool select_background_playback(const struct plan *plan, struct json manifest, struct slice *answer,
                                struct slice *error);
#endif
