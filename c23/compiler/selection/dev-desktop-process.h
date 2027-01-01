// cli/src/ops/dev/{linux,windows}.rs: ownership of a launched desktop app process.
#ifndef EXACT_SELECTION_DEV_DESKTOP_PROCESS_H
#define EXACT_SELECTION_DEV_DESKTOP_PROCESS_H
#include "../base/common.h"

struct dev_desktop_process {
    intptr_t native;
    bool owned;
};

enum dev_desktop_process_state {
    DEV_DESKTOP_PROCESS_RUNNING,
    DEV_DESKTOP_PROCESS_EXITED,
};

// Arguments exclude argv[0]. The child inherits the parent's standard streams.
bool dev_desktop_process_start(struct dev_desktop_process *self, struct slice executable,
                               struct slice_list arguments, struct slice directory,
                               struct file_error *error);
bool dev_desktop_process_poll(struct dev_desktop_process *self,
                              enum dev_desktop_process_state *state, int *exit_code,
                              struct file_error *error);
bool dev_desktop_process_wait(struct dev_desktop_process *self, int *exit_code,
                              struct file_error *error);
bool dev_desktop_process_terminate(struct dev_desktop_process *self, struct file_error *error);
// Disposes only an already-reaped or never-started process. It never abandons a live child.
bool dev_desktop_process_dispose(struct dev_desktop_process *self, struct file_error *error);
#endif
