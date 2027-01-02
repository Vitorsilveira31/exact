// session/src/handles.rs: execute one hostless verify job, isolated where supported.
#include "verify_worker.h"
#include "served.h"
#include "child.h"

static bool verify_worker_cancelled(void *token, bool (*is_cancelled)(void *)) {
    return token && is_cancelled && is_cancelled(token);
}

bool verify_worker_run(struct slice app, const struct json *request, void *token,
                       bool (*is_cancelled)(void *), struct cli_outcome *outcome,
                       struct slice *error) {
    if (!outcome || !error)
        return false;
    *outcome = (struct cli_outcome){};
    *error = (struct slice){};
    if (token && !is_cancelled) {
        *error = TEXT("a cancellable verify token requires its cancellation predicate");
        return false;
    }
    if (verify_worker_cancelled(token, is_cancelled))
        return true;

    bool completed;
    if (verify_child_should_isolate()) {
        completed = verify_child_served(app, request, token, is_cancelled, outcome, error);
    } else {
        completed = verify_run_hostless_cancellable(app, request, outcome, token);
        if (!completed && !error->length)
            *error = TEXT("the served verify callback did not complete");
    }

    // Cancellation wins over a child shutdown or an in-process partial receipt.
    if (verify_worker_cancelled(token, is_cancelled)) {
        *outcome = (struct cli_outcome){};
        *error = (struct slice){};
        return true;
    }
    return completed;
}
