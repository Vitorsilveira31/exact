// Host selection for a compiled plan, engine/core-link/src/bin/exact-core-link.rs.
#ifndef COMPILER_SELECTION_QUERIES_H
#define COMPILER_SELECTION_QUERIES_H
#include "../core-link/core-link.h"

#define QUERY(flag, name) bool select_##name(const struct plan *plan);
#include "queries.def"
#undef QUERY

bool selection_read(struct slice input, struct plan *plan, struct u8_list *bytes, struct slice *error);
bool select_android_windows(const struct plan *plan);
bool select_may_continue_video(const struct plan *plan, const struct nodes_row *node);
int selection_run(int argc, char **argv);
struct slice select_material_sp(const struct plan *plan);
struct slice_option select_font_stacks(const struct plan *plan);
enum query_status { QUERY_OK, QUERY_FAILED, QUERY_UNKNOWN };
enum query_status select_manifest(const struct plan *plan, struct slice flag, struct slice path,
                                  struct slice *answer, struct slice *error);
#endif
