// session/src/state.rs, state/{between,reads,selection}.rs
#ifndef EXACT_SELECTION_SESSION_STATE_H
#define EXACT_SELECTION_SESSION_STATE_H
#include "session-wire.h"

struct session_refused {
    bool refused;
    struct slice code;
    struct slice message;
};

enum session_entry_kind : uint8_t {
    SESSION_ENTRY_OPEN,
    SESSION_ENTRY_EVENT,
    SESSION_ENTRY_SECURE_INPUT,
    SESSION_ENTRY_CLOCK,
    SESSION_ENTRY_DELIVER,
    SESSION_ENTRY_STREAM,
    SESSION_ENTRY_EDIT,
};

struct session_entry {
    enum session_entry_kind kind;
    struct json detail;
    struct slice open_url;
    uint64_t ticket;
    bool has_reply;
    struct api_reply reply;
    bool has_clock;
    struct clock_firing clock;
    bool has_replay_event;
    struct api_event replay_event;
    struct api_scroll_position_option position;
};
LIST(session_entry_list, struct session_entry);

enum session_between_kind : uint8_t {
    SESSION_BETWEEN_CALL,
    SESSION_BETWEEN_RESIZE,
    SESSION_BETWEEN_RESET,
};

struct session_between {
    uint64_t at_turn;
    enum session_between_kind kind;
    struct json op;
    bool has_edit;
    struct slice edit;
};
LIST(session_between_list, struct session_between);

struct session_place {
    struct slice file;
    uint32_t start, end;
};

struct session_identity {
    struct session_place place;
    bool has_use;
    uint32_t use_id;
    struct slice revision;
    struct slice_list keys;
    bool has_node;
    uint32_t node;
    bool has_test_id;
    struct slice test_id;
};

struct session_selection_edit {
    uint64_t after_turn, after_cursor;
    uint64_t digest;
    bool has_mount;
    struct session_identity mount;
    struct u32_list outer;
    struct slice caller_graph;
    bool has_plan_digest;
    uint8_t plan_digest[32];
};
LIST(session_selection_edit_list, struct session_selection_edit);

struct session_digest {
    uint64_t moved;
    uint64_t digest;
};
LIST(session_digest_list, struct session_digest);

struct session_book_entry {
    struct data_capability capability;
    struct capability_info info;
    struct session_seen seen;
    uint64_t dispatch;
    struct api_reply *saved;
};
LIST(session_book_list, struct session_book_entry);

struct session_engine_factory {
    void *context;
    bool (*create)(void *context, struct core_engine_core_engine **out, struct slice *error);
    bool replay_calls;
};

struct session_state {
    struct core_engine_core_engine *engine;
    const struct session_engine_factory *factory;
    struct slice app;
    struct slice name;
    struct slice dir;
    struct session_entry_list journal;
    struct session_digest_list digests;
    struct session_between_list between;
    bool between_cache_valid;
    uint64_t between_cache_turn, between_cache_cursor, between_cache_count, between_cache_digest;
    struct session_book_list held;
    struct u64_list outstanding;
    struct u64_list retired;
    struct u64_list asked;
    struct u64_list withheld_calls;
    struct u64_list cancelled;
    struct session_seen_list work;
    uint64_t seen_engine, seen_presented;
    struct session_selection_edit_list selection;
    uint64_t edit_serial;
    bool restarted;
    bool has_pending_clock;
    struct api_event pending_clock;
};

uint64_t session_digest(uint64_t from, struct slice bytes);
uint64_t session_digest_fmt(uint64_t from, struct slice text);
struct slice session_checkpoint_string(uint64_t turns, uint64_t digest);

struct session_state *session_state_new(struct core_engine_core_engine *engine,
                                        const struct session_engine_factory *factory,
                                        struct slice app, struct slice name, struct slice dir);
uint64_t session_state_turns(const struct session_state *state);
struct slice session_state_checkpoint(struct session_state *state);
void session_state_checkpoint_now(struct session_state *state, struct slice *out);

void session_state_absorb(struct session_state *state, bool has_admitted, uint64_t admitted_ticket,
                          struct api_reply admitted_reply);
bool session_state_handle(struct session_state *state, const struct json *op, struct json *answer,
                          struct session_refused *refused);
bool session_state_holds(struct session_state *state, const struct json *until, struct slice *seen,
                         bool *met);
bool session_state_admit_wait(struct session_state *state, const struct json *until,
                              struct session_refused *refused);

#endif
