// web/src/snapshot.rs
#ifndef COMPILER_WEB_SNAPSHOT_H
#define COMPILER_WEB_SNAPSHOT_H
#include "projection.h"

bool web_snapshot_read(struct web_projection *page, struct slice_slice_pair_list *pages,
                       struct slice *error);
bool web_snapshot_settle(struct web_projection *page, struct slice *error);
#endif
