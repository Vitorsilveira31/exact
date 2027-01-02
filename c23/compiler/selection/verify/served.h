// session/verify/src/served.rs: served verification callback contract.
#ifndef EXACT_C23_VERIFY_SERVED_H
#define EXACT_C23_VERIFY_SERVED_H

#include "../cli-op.h"

// The session worker owns isolation: route to verify_child_served when
// verify_child_should_isolate() is true, otherwise call this callback. The
// child applies request settings in its exec environment and journal guard;
// this callback never starts a child or mutates the current process environment.
bool verify_run_hostless_cancellable(struct slice app, const struct json *args,
                                     struct cli_outcome *out, void *token);
bool verify_run_hostless(struct slice app, const struct json *args,
                         struct cli_outcome *out);

#endif
