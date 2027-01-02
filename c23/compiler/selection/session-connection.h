// session/src/connection.rs and the socket claim of session/src/lib.rs
#ifndef EXACT_SELECTION_SESSION_CONNECTION_H
#define EXACT_SELECTION_SESSION_CONNECTION_H
#include "../base/common.h"
#include "../base/channel.h"

struct session_reply_message {
    struct slice line;
};

enum session_message_kind : uint8_t {
    SESSION_MSG_CALL,
    SESSION_MSG_CLOSE,
    SESSION_MSG_CARRIED,
};

struct session_message {
    enum session_message_kind kind;
    uint64_t seq;
    struct slice op_json;
    struct slice error_code;
    struct slice error_message;
    struct channel_sender *reply;
    struct channel_receiver *ack;
    struct session_call_job *carried;
};

// The socket name of the session kept under `dir`.
struct slice session_socket_path(struct slice dir);
// Claim `path` by hard-linking a private socket name. On success *listener is open;
// *attached is true when another session already answers there.
bool session_connection_claim(struct slice path, int32_t *listener, bool *attached,
                              struct slice *error);
// Accept connections on `listener`, each on its own thread, sending requests to `inbox`.
bool session_connection_accept(int32_t listener, struct channel_sender *inbox, struct slice *error);
// Resolve an absolute, symlink-free destination for a session directory without requiring the
// directory to exist yet.
bool session_connection_canonical_destination(struct slice path, struct slice *out,
                                              struct slice *error);
#endif
