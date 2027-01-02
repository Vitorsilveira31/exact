// Adapter between the POSIX carrier and the hostless verify_world owner.
#ifndef EXACT_SELECTION_VERIFY_PROCESS_H
#define EXACT_SELECTION_VERIFY_PROCESS_H

#include "../verify-world.h"

#include <stddef.h>

struct process_context;
struct process_context *verify_process_open(struct slice app, struct slice checkout,
                                            struct slice *error);
struct process_context *verify_process_open_cancellable(struct slice app, struct slice checkout,
                                                        struct slice *error, void *token,
                                                        bool (*cancelled)(void *));
struct api_reply verify_process_call(struct process_context *context, struct slice source,
                                     struct u8_list args);
void verify_process_close(struct process_context *context);

enum verify_world_process_prepare_kind : uint8_t {
    VERIFY_WORLD_PROCESS_MODULE_ABSENT,
    VERIFY_WORLD_PROCESS_BUILD_REFUSED,
    VERIFY_WORLD_PROCESS_START_REFUSED,
    VERIFY_WORLD_PROCESS_READY,
};

struct verify_world_process_prepared {
    enum verify_world_process_prepare_kind kind;
    struct verify_world *world;
    struct slice reason;
};

// Uses the faithful carrier builder and POSIX adapter. A ready world owns the
// child; verify_world_drop closes, interrupts and joins it.
struct verify_world_process_prepared verify_world_process_prepare(struct slice app,
                                                                  struct slice checkout);

#endif
