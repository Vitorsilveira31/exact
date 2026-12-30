// Constants of files that have no other C of their own.
#include "seam.h"

// data/seam/src/failure.rs
static const enum failure_code FAILURE_CODE_ALL_1[] = {
    FAILURE_CODE_OFFLINE, FAILURE_CODE_TIMEOUT, FAILURE_CODE_REFUSED, FAILURE_CODE_SHAPE,
    FAILURE_CODE_STORAGE, FAILURE_CODE_ERROR,
};
const struct failure_code_list FAILURE_CODE_ALL = {(void *)FAILURE_CODE_ALL_1, 6, 0};

// data/seam/src/launch_env.rs
thread_local struct slice_slice_option_map_option READ = {};

// data/seam/src/process.rs
static const struct slice_slice_pair PROCESS_KINDS_1[] = {
    {TEXT("spawn"), TEXT("spawn")}, {TEXT("execFile"), TEXT("execFile")},
    {TEXT("execPath"), TEXT("execPath")}, {TEXT("loginEnv"), TEXT("loginShellEnvironment")},
    {TEXT("appEnv"), TEXT("appEnvironment")},
};
const struct slice_slice_pair_list PROCESS_KINDS = {(void *)PROCESS_KINDS_1, 5, 0};

// data/seam/src/store/presence.rs
const struct slice STORE_PRESENCE = TEXT("exact.presence.");
