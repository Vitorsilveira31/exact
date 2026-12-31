// cli/src/ops/cache.rs and js/native-cache/src/lib.rs (LLP 1172.008.002)
#ifndef EXACT_SELECTION_CLI_CACHE_H
#define EXACT_SELECTION_CLI_CACHE_H
#include "cli-op.h"

// `exact cache [stats|why|verify|prune]`: reports or prunes the native build product cache.
struct cli_outcome cli_cache_run(struct slice_option target);
#endif
