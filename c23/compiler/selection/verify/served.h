// session/verify/src/served.rs: served verification callback contract.
#ifndef EXACT_C23_VERIFY_SERVED_H
#define EXACT_C23_VERIFY_SERVED_H

#include "../cli-op.h"
#include "verify_protocol.h"
#include "../verify-world.h"

// Optional caller-supplied providers and validation policy. A null options
// pointer preserves the hostless CLI defaults.
struct verify_run_options {
    verify_protocol_model_list modeled_protocols;
    struct slice checkout;
    const struct verify_world_carrier *answers;
    const struct verify_world_carrier *process;
    bool strict_lowering;
};

// The session worker owns isolation: route to verify_child_served when
// verify_child_should_isolate() is true, otherwise call this callback. The
// child applies request settings in its exec environment and journal guard;
// this callback never starts a child or mutates the current process environment.
bool verify_run_hostless_cancellable_with_options(
    struct slice app, const struct json *args, const struct verify_run_options *options,
    struct cli_outcome *out, void *token);
bool verify_run_hostless_cancellable(struct slice app, const struct json *args,
                                     struct cli_outcome *out, void *token);
bool verify_run_hostless(struct slice app, const struct json *args,
                         struct cli_outcome *out);

#endif
