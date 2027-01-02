// session/verify/src/child.rs: C23 session and process adapter for the isolated verifier.
#ifndef EXACT_C23_VERIFY_CHILD_SESSION_H
#define EXACT_C23_VERIFY_CHILD_SESSION_H
#include "child.h"
#include <stdio.h>

struct verify_child_process {
    int32_t pid;
    FILE *ready;
    struct slice stderr_path;
};

struct verify_child_client {
    int32_t fd;
    FILE *input;
    uint64_t seq;
};

enum verify_child_wait_kind : uint8_t {
    VERIFY_CHILD_WAIT_DONE,
    VERIFY_CHILD_WAIT_MISSED,
    VERIFY_CHILD_WAIT_FAILED,
};

struct verify_child_wait_result {
    enum verify_child_wait_kind kind;
    struct json verdict;
    struct slice error;
};

bool verify_child_process_start(struct slice app, struct slice session_dir,
                                struct slice journal_path,
                                const struct json *settings,
                                struct verify_child_process *out, struct slice *error);
bool verify_child_process_ready(struct verify_child_process *process, struct slice *line,
                                struct slice *error);
bool verify_child_process_wait(struct verify_child_process *process, int32_t *status,
                               struct slice *error);
bool verify_child_process_stderr(const struct verify_child_process *process,
                                 struct slice *out);

bool verify_child_client_connect(struct slice session_dir, struct verify_child_client *out,
                                 struct slice *error);
bool verify_child_client_start(struct verify_child_client *client, const struct json *request,
                               struct slice *handle, struct slice *error);
struct verify_child_wait_result verify_child_client_wait(struct verify_child_client *client,
                                                         struct slice handle,
                                                         uint64_t within_ms);
bool verify_child_client_close(struct verify_child_client *client, struct slice *error);
bool verify_child_open_verdict(const struct json *wire, struct cli_outcome *outcome,
                               struct slice *error);
void verify_child_client_disconnect(struct verify_child_client *client);
#endif
