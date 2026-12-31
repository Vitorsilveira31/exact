// session/src/hosts.rs, hosts/{running,journal,style,undo,replay}.rs and handles.rs
#ifndef EXACT_SELECTION_SESSION_HOSTS_H
#define EXACT_SELECTION_SESSION_HOSTS_H
#include "session-state.h"

enum session_host_disposition : uint8_t {
    HOST_JOURNAL_KEEP,
    HOST_JOURNAL_SECURE_TYPE,
    HOST_JOURNAL_OMIT,
};

struct session_web;

enum session_host_kind : uint8_t {
    SESSION_HOST_WEB,
};

enum session_sent_kind : uint8_t {
    SENT_RECORD,
    SENT_SECURE_TYPE,
    SENT_STYLED,
    SENT_REOPENED_TOKEN,
    SENT_INVERSE,
    SENT_REPLY,
    SENT_CARRIER,
    SENT_SELECTION,
};

struct session_sent {
    enum session_sent_kind kind;
    struct json record;
    struct slice debug;
    uint32_t position;
    struct json reply;
    struct slice verdict;
    struct json selection;
    bool has_selection;
    struct slice file;
    struct json place;
};

struct session_point {
    uint64_t digest;
    uint32_t reached;
};

struct session_reached {
    struct slice url;
    struct json work;
};

struct session_read {
    uint32_t after;
    struct slice test_id;
    struct json texts;
};

struct session_selection_record {
    uint32_t after;
    bool has_identity;
    struct json identity;
};

LIST(session_sent_list, struct session_sent);
LIST(session_point_list, struct session_point);
LIST(session_reached_list, struct session_reached);
LIST(session_read_list, struct session_read);
LIST(session_selection_record_list, struct session_selection_record);

struct session_edit {
    uint32_t point;
    struct slice id;
    struct slice file;
    struct slice before_text;
    struct slice after_text;
    struct slice was;
    struct slice written;
    uint32_t start;
    bool barrier;
    int head;
    int previous;
    int undid;
    struct json record;
};
LIST(session_edit_list, struct session_edit);

struct session_host {
    struct slice name;
    enum session_host_kind kind;
    struct session_web *web;
    struct slice dir;
    struct slice source_revision, design_revision;
    uint64_t at_applied, at_presented;
    struct session_sent_list journal;
    struct session_point_list points;
    struct session_reached_list reacheds;
    struct json_list released;
    struct session_read_list reads;
    struct session_selection_record_list selections;
    bool has_first_secure;
    uint32_t first_secure_type;
    uint64_t edit_serial;
    bool live;
    struct slice live_name;
    bool closed;
    struct session_edit_list edits;
};

LIST(session_host_list, struct session_host *);

struct session_open_work {
    struct slice handle, kind, host, url;
    uint64_t started_at_ms;
    struct slice state;
    struct slice stage;
    uint64_t stage_elapsed_ms;
    bool has_verdict;
    struct json verdict;
    bool finished;
    int64_t finished_at_ns;
};

LIST(session_open_work_list, struct session_open_work);

struct session_hosts {
    struct slice app;
    struct slice dir;
    struct session_host_list held;
    struct session_open_work_list work;
    uint64_t sent;
    bool closing;
    uint64_t edit_serial;
};

struct session_hosts *session_hosts_new(struct slice app, struct slice dir);

// Whether `op` names a host handled by this module, and its target host name.
bool session_hosts_target(const struct json *op, struct slice *name);
// Handle one session operation aimed at a host or a handle. Returns true when handled;
// *answer is the outer Answer payload and *refused an error code/message.
bool session_hosts_handle(struct session_hosts *hosts, const struct json *op, struct json *answer,
                          struct session_refused *refused, struct slice *checkpoint);
struct slice session_hosts_checkpoint(struct session_hosts *hosts, struct slice name);
void session_hosts_close_all(struct session_hosts *hosts, struct json_list *closed);

// Host waits.
bool session_hosts_admit_wait(struct session_hosts *hosts, struct slice name, struct json *until,
                              struct session_refused *refused);
bool session_hosts_holds(struct session_hosts *hosts, struct slice name, const struct json *until,
                         struct slice *seen, bool *met, struct session_refused *refused);

#endif
