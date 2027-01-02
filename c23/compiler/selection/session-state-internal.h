// Internal surface shared by session-state.c, session-selection.c and session-replay.c
#ifndef EXACT_SELECTION_SESSION_STATE_INTERNAL_H
#define EXACT_SELECTION_SESSION_STATE_INTERNAL_H
#include "session-state.h"

void session_state_refuse(struct session_refused *refused, struct slice code, struct slice message);
struct session_selection_edit *session_state_selection_push(struct session_state *state,
                                                             uint64_t after_turn,
                                                             uint64_t after_cursor,
                                                             bool has_mount,
                                                             struct session_identity mount);
uint64_t session_state_selection_before(const struct session_state *state, uint64_t n,
                                        uint64_t cursor);
uint64_t session_state_selection_after(const struct session_state *state, uint64_t n,
                                       uint64_t cursor);
bool session_state_selection_includes(const struct session_state *state, uint64_t n,
                                      uint64_t cursor, uint64_t count);
uint64_t session_state_selection_digest(const struct session_state *state, uint64_t digest,
                                        uint64_t count);
void session_state_checkpoint_parts(struct session_state *state, uint64_t n, uint64_t cursor,
                                    uint64_t *count, uint64_t *digest);
void session_state_step_between(uint64_t *count, uint64_t *digest,
                                const struct session_between *entry);
struct session_book_entry *session_state_book_find(struct session_state *state, uint64_t ticket);
void session_state_take_asked(struct session_state *state, struct session_seen_list *work);
bool session_state_outstanding(const struct session_state *state, uint64_t ticket);
enum verdict session_state_answer(struct session_state *state, struct capability_info capability,
                                  struct api_reply reply);
bool session_state_ticket_remove(struct u64_list *list, uint64_t ticket);
static inline bool session_state_book_is_call(const struct session_book_entry *entry) {
    return slice_is(entry->seen.method, "call");
}
bool session_state_select_query(struct session_state *state, const struct json *query,
                                struct json *selection, struct slice *error);
bool session_state_reopen(struct session_state *state, struct slice id, struct json *answer,
                          struct session_refused *refused);
#endif
