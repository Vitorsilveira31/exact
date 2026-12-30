#ifndef COMPILER_WEB_WITNESS_H
#define COMPILER_WEB_WITNESS_H
#include "output.h"

struct slice web_artifact_digest(struct slice_slice_map files);
struct json web_lowering_witness(const struct plan *plan, struct slice_slice_map files, struct slice recipe);
#endif
