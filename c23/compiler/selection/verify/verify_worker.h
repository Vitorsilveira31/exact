// session/src/handles.rs: execution adapter for one already-owned verify job.
#ifndef EXACT_C23_VERIFY_WORKER_H
#define EXACT_C23_VERIFY_WORKER_H

#include "../cli-op.h"

// The caller owns token and keeps it live until this function returns. When token is non-null,
// is_cancelled must observe cancellation for that same token. A true return means the job ended
// with an outcome (including a refusal or cancellation); false means execution/child failure.
bool verify_worker_run(struct slice app, const struct json *request, void *token,
                       bool (*is_cancelled)(void *), struct cli_outcome *outcome,
                       struct slice *error);

#endif
