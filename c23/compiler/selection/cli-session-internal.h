// Shared declarations between the session client and the open verb.
#ifndef EXACT_SELECTION_CLI_SESSION_INTERNAL_H
#define EXACT_SELECTION_CLI_SESSION_INTERNAL_H
#include "cli-session.h"
#include "../diag/diag.h"
#include <stdio.h>

struct session_client {
    int fd;
    FILE *in;
    uint64_t seq;
    struct slice checkpoint;
    struct slice verb;
};

struct slice cli_session_dir(struct slice cwd, struct slice *error);
bool cli_session_start_process(struct slice app, struct slice dir, struct slice host,
                               struct json *diagnostic);
bool cli_session_connect_at(struct slice cwd, struct slice verb, struct session_client *client);
bool cli_session_argv_flag(const struct cli_session_params *params, struct slice name);
struct cli_outcome cli_session_conflicting(struct slice message);
struct json cli_session_explained(const struct id *id, struct slice message);
struct json cli_session_internal_diag(struct slice message);
struct json cli_session_not_running_diag(void);
struct cli_outcome cli_session_refused_one(struct json diagnostic);
bool cli_session_call_variant(struct session_client *client, struct json op, struct slice variant,
                              struct json *payload, struct json *diagnostic);
bool cli_session_wait_test_data(struct session_client *client, struct json *diagnostic);
bool cli_session_call_progress(struct session_client *client, struct json *progress,
                               struct json *diagnostic);
const struct json *cli_session_variant_payload(const struct json *answer, struct slice key);
struct slice cli_session_member_text(const struct json *object, struct slice key);
bool cli_session_member_u64(const struct json *object, struct slice key, uint64_t *out);
bool cli_session_settle(struct session_client *client, uint64_t from, bool has_reply,
                        uint64_t reply, struct cli_outcome *out, struct json *progress_out,
                        struct json *diagnostic);
struct cli_outcome cli_session_outcome_or_refused(struct session_client *client, bool ok,
                                                 struct cli_outcome outcome,
                                                 struct json diagnostic);
struct cli_outcome cli_session_open_verb(const struct cli_session_params *params);
bool cli_session_call_answer(struct session_client *client, struct json op, struct json *answer,
                             struct json *diagnostic);
bool cli_session_host_answer(const struct json *value, struct json *answered,
                             struct json *diagnostic);
bool cli_session_settle_effects(struct session_client *client, uint64_t from,
                                struct cli_outcome *out, struct json *after,
                                struct json *diagnostic);
struct cli_outcome cli_session_set_token_verb(const struct cli_session_params *params);
struct cli_outcome cli_session_undo_verb(const struct cli_session_params *params);
struct cli_outcome cli_session_set_style_verb(const struct cli_session_params *params);
#endif
