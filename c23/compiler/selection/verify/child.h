// session/verify/src/child.rs: journal state and operations for panic-isolated verification.
#ifndef EXACT_C23_VERIFY_CHILD_H
#define EXACT_C23_VERIFY_CHILD_H
#include "../../base/file.h"
#include "../cli-op.h"

struct verify_child_reached {
    uint64_t key;
    struct slice checkpoint;
    struct slice_list inputs;
};

struct verify_child_fork_record {
    struct slice path;
    struct slice message;
};
LIST(verify_child_fork_record_list, struct verify_child_fork_record);

struct verify_child_end_record {
    struct slice path;
    struct verify_child_reached reached;
};
LIST(verify_child_end_record_list, struct verify_child_end_record);

struct verify_child_journal {
    struct slice path;
    int32_t append_file; // -1 when journaling is disabled.
    struct verify_child_fork_record_list panicked;
    struct verify_child_end_record_list ended;
};

bool verify_child_journal_from_env(struct verify_child_journal *out, struct slice *error);
bool verify_child_panicked(const struct verify_child_journal *journal, struct slice path,
                           struct slice *message);
// False means an earlier child ended in this fork; message names that refusal.
bool verify_child_fork_begin(struct verify_child_journal *journal, struct slice path,
                             struct slice *message);
void verify_child_fork_end(struct verify_child_journal *journal);
void verify_child_fork(struct verify_child_journal *journal, struct slice path);
void verify_child_done(struct verify_child_journal *journal);
bool verify_child_ended(const struct verify_child_journal *journal, struct slice path,
                        const struct verify_child_reached **out);
bool verify_child_replay_cached(const struct verify_child_journal *journal, struct slice path,
                                bool panics, const struct verify_child_reached **out);
void verify_child_reached(struct verify_child_journal *journal, struct slice path,
                          const struct verify_child_reached *reached);
void verify_child_replay_reached(struct verify_child_journal *journal, struct slice path,
                                 const struct verify_child_reached *reached);
bool verify_child_note_exit(struct verify_child_journal *journal, struct slice printed,
                            bool *noted, struct slice *error);
void verify_child_journal_close(struct verify_child_journal *journal);
bool verify_child_served(struct slice app, const struct json *request, void *cancel_token,
                         bool (*is_cancelled)(void *), struct cli_outcome *outcome,
                         struct slice *error);
// Native C panic() aborts. The environment journal is the recursion guard for a child.
bool verify_child_should_isolate(void);
#endif
