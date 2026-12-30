// The functions of directories (engine/core/src/directory.rs) that name types of this crate.
#include "core-plan.h"
#include "../core/directory.h"

DIRECTORY_CLONED(forest_window_shared, struct forest_window *, SHARE(*from))
DIRECTORY_GET_POINTER(forest_window_shared, struct forest_window *)
DIRECTORY_GET_MUT(forest_window_shared, struct forest_window *)
DIRECTORY_PUT(forest_window_shared, struct forest_window *)
DIRECTORY_ITER(forest_window_shared, struct forest_window *, struct u64_forest_window_shared_pair, *value)
