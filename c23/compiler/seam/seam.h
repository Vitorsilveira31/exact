// Engine-independent data-source seam (LLP 1004 D4, LLP 1230 D2).
#ifndef COMPILER_SEAM_H
#define COMPILER_SEAM_H
#include "../diag/diag.h"

// The image type and quality a capture asks for, as `toBlob` takes them.
struct encoding {
    // A MIME type in lower case; `image/png` when none was given.
    struct slice media_type;
    // A lossy type's quality in `[0, 1]`; `None` when none was given, or when what was given
    // is not a number in range, which `toBlob` ignores.
    struct f64_option quality;
};

// pending → snapshotted → answered, or retired on unmount, replacement or session end. Later
// commits and frames update the pending drawing. The host copies pixels after replay, then marks
// the job snapshotted before publication.
struct capture_job {
    struct capture_state *first;
    void *second;
};

struct capture_job_option {
    bool some;
    struct capture_job value;
};

// The canvas a capture names, as the runner resolved it: the host encodes this view's kept
// bitmap, which is `width` × `height` px in generation `generation` of `lifetime`, after the
// requesting turn's drawing has run. A generation whose draw is still owed must wait; a completed
// empty draw keeps the bitmap, transparent if nothing has painted it.
struct canvas_capture {
    // The canvas node.
    uint32_t view;
    // Its lifetime.
    uint64_t lifetime;
    // Its size generation.
    uint32_t generation;
    // The completed drawing within this lifetime.
    uint64_t sequence;
    // The pending job, absent for an inspection without a request.
    struct capture_job_option job;
    // The `app:/` path to write.
    struct slice path;
    // The backing width, px.
    uint32_t width;
    // The backing height, px.
    uint32_t height;
    // Device pixels per CSS px.
    double scale;
    // The type and quality asked for.
    struct encoding encoding;
};

enum surface_outcome_kind : uint8_t {
    SURFACE_OUTCOME_CAPTURED,
    SURFACE_OUTCOME_RESTORED,
};
// The result of presenter-owned surface work.
struct surface_outcome {
    enum surface_outcome_kind kind;
    union {
        // The complete carried state.
        struct u8_list captured;
    };
};

// What the host brought back for a request.
struct response {
    // The HTTP status.
    uint16_t status;
    // Header name–value pairs, as received.
    struct slice_slice_pair_list headers;
    // The body bytes.
    struct u8_list body;
};

// One message of an answer that keeps coming: a server-sent event.
struct request_message {
    // The event's type (`event:`); empty is `message`.
    struct slice event;
    // The last event id (`id:`), the cursor a re-ask sends back as `Last-Event-ID` (LLP
    // 1016.000 D6); empty when the stream set none.
    struct slice id;
    // The event's data (`data:` lines joined by newlines).
    struct slice data;
    // Messages the host folded into this one because the runner had not taken them yet. Only
    // an upload's progress folds (LLP 1016.000 D10); every other message reaches the source
    // (D4), so this is 0 for it.
    uint32_t coalesced;
    // The negotiated WebSocket protocol; empty for other streams or no offer.
    struct slice protocol;
    // A two-way socket's binary frame (LLP 1016.000 D7): its bytes, with `data` empty. `None`
    // for text and for every server-sent event.
    struct u8_list_option binary;
};

struct request_message_list {
    struct request_message *at;
    uint32_t count, room;
};

// Why a request produced no response.
enum failure_kind : uint8_t {
    // No connection, TLS, a rejected fetch.
    FAILURE_KIND_NETWORK,
    // Outside the app's grant (LLP 1016 D6) or its limits: admission, or a response over its
    // size limit, on every host (LLP 1109 D3).
    FAILURE_KIND_REFUSED,
    // The host has no executor (Linux before its transport).
    FAILURE_KIND_UNSUPPORTED,
    // The executor aborted it.
    FAILURE_KIND_ABORTED,
    // Its deadline (`Request::timeout_ms`) passed; the host cancelled it.
    FAILURE_KIND_TIMEOUT,
    // What it names does not exist: a program a spawn could not find (`ENOENT`, LLP 1133.007
    // D2).
    FAILURE_KIND_NOT_FOUND,
};

enum request_outcome_kind : uint8_t {
    REQUEST_OUTCOME_STORAGE,
    REQUEST_OUTCOME_SURFACE,
    REQUEST_OUTCOME_RESPONSE,
    REQUEST_OUTCOME_MESSAGE,
    REQUEST_OUTCOME_MESSAGES,
    REQUEST_OUTCOME_CLOSED,
    REQUEST_OUTCOME_FAILED,
};
// A request's outcome: a response (any status), or no response at all.
struct request_outcome {
    enum request_outcome_kind kind;
    union {
        // A portable storage operation completed (LLP 1027.001 D2).
        struct u8_list storage;
        // Named surface work completed.
        struct surface_outcome surface;
        // The server answered.
        struct response response;
        // One message of a stream (LLP 1016.000 D1): the stream stays open. Every other
        // outcome delivered to a stream's ticket ends it.
        struct request_message message;
        // Messages of one stream that waited for the runner together, in arrival order
        // (LLP 1016.000 D4): the source parses each in turn, and they commit once, as the
        // last one's answer. Only a host delivers this; a source's `parse` is never given
        // it.
        struct request_message_list messages;
        // A two-way socket's end (LLP 1016.000 D7): the closing handshake's code and
        // reason, or 1006 when the connection dropped without one.
        struct {
            // The close code.
            uint16_t code;
            // The close reason.
            struct slice reason;
            // The closing handshake completed.
            bool was_clean;
        } closed;
        // Nothing came back: the executor says why.
        struct {
            // The kind.
            enum failure_kind kind;
            // The executor's message.
            struct slice message;
        } failed;
    };
};

struct canvas_capture_request_outcome_result {
    bool ok;
    union {
        struct canvas_capture value;
        struct request_outcome error;
    };
};

struct canvas_capture_request_outcome_result_option {
    bool some;
    struct canvas_capture_request_outcome_result value;
};

enum capture_state_kind : uint8_t {
    CAPTURE_STATE_PENDING,
    CAPTURE_STATE_SNAPSHOTTED,
    CAPTURE_STATE_ANSWERED,
    CAPTURE_STATE_RETIRED,
};
struct capture_state {
    enum capture_state_kind kind;
    union {
        struct {
            struct u32_u64_u64_triple_option target;
            struct canvas_capture_request_outcome_result_option result;
        } pending;
    };
};

// The closed failure vocabulary.
enum failure_code : uint8_t {
    // A request the source made reached no server: no connection, DNS, TLS, a reset
    // (`FailureKind::Network`, the driver's `fail fetch`).
    FAILURE_CODE_OFFLINE,
    // A request's deadline (`exactTimeout`) passed (`FailureKind::Timeout`).
    FAILURE_CODE_TIMEOUT,
    // The host refused a request outside the app's grants or limits: its admission, or a
    // response over its size limit, the same on every host (`FailureKind::Refused`).
    FAILURE_CODE_REFUSED,
    // The answer is outside the resource's declared shape.
    FAILURE_CODE_SHAPE,
    // A storage call failed (a coded storage refusal: `denied`, `full`, `EBUSY`, a filesystem
    // error, storage unavailable here).
    FAILURE_CODE_STORAGE,
    // Anything else: the source's own error, an aborted request, a host that cannot make it,
    // a module's budget, a seam that cannot carry it.
    FAILURE_CODE_ERROR,
};

// A grant spec that parsed: its lines, in order.
struct grants {
    struct slice_list lines;
};

// One generation of a module. Outstanding work retains it across retirement.
struct module_instance {
    struct slice_option *value;
};

enum data_error_kind : uint8_t {
    DATA_ERROR_UNKNOWN_SOURCE,
    DATA_ERROR_BAD_ARGUMENTS,
    DATA_ERROR_UNAVAILABLE,
    DATA_ERROR_DEFERRED_AT_BAKE,
    DATA_ERROR_INTERFACE,
    DATA_ERROR_FAILED,
    DATA_ERROR_OVERRUN,
};
// Why a data source could not answer.
struct data_error {
    enum data_error_kind kind;
    union {
        struct slice unknown_source;
        struct slice bad_arguments;
        struct slice unavailable;
        // A build-time call cannot answer; use the resource placeholder until activation.
        struct {
            struct slice message;
            // An invalid option needs a build warning; ordinary deferral does not.
            bool warning;
        } deferred_at_bake;
        // The seam to a loaded Rust module could not carry the call (an answer over its
        // bound, a trap): the source is there but cannot answer now. A resource asked
        // this fails; it does not refuse the commit (LLP 1071 §7).
        struct slice interface;
        // A failure whose class `failure(x)` names (LLP 1109 D3): a request's or a
        // storage call's that a TypeScript module let through, or an answer its seam
        // found outside its shape, or a runtime TypeScript throw (`error`). The resource
        // fails or the send ends unsent; the asking commit stands (LLP 1027.000 D3). Bake
        // and replacement validation still refuse it. A Rust source's own error is
        // `Unavailable`. The third field carries an application reason
        // (`failure(x).reason`).
        struct {
            enum failure_code first;
            struct slice second;
            struct slice third;
        } failed;
        // A turn the source ran over its budget (exact-js's own time, or its wall
        // backstop): transient, the machine's load as much as the source's, so a resource
        // refused by it is asked again, twice at most, before it fails (LLP 1027). Never
        // a mutation's.
        struct slice overrun;
    };
};

enum scope_reader_kind : uint8_t {
    SCOPE_READER_MODULE,
    SCOPE_READER_STRICT,
};
struct scope_reader {
    enum scope_reader_kind kind;
    union {
        bool (*strict)(struct slice, struct slice *error);
    };
};

struct failure_code_x6 {
    enum failure_code at[6];
};

struct failure_code_list {
    enum failure_code *at;
    uint32_t count, room;
};

#include "support.h"
#include "debug.h"

// ---- data/seam/src/canvas_capture.rs -----------------------------------------------------------

bool capture_job_equal(const struct capture_job *self, const struct capture_job *other);
// ---- data/seam/src/failure.rs ------------------------------------------------------------------

// Every code, in the grammar's order.
extern const struct failure_code_list FAILURE_CODE_ALL;
// ---- data/seam/src/fetch_template.rs -----------------------------------------------------------

// RFC 6570 §3.2.2's simple string expansion: every byte of the UTF-8 text but RFC 3986's
// unreserved characters (`A–Z a–z 0–9 -. _ ~`), as `%XX`.
struct slice fetch_template_encode(struct slice text);
// ---- data/seam/src/grants.rs -------------------------------------------------------------------

// Every grant line, trimmed, in declaration order.
struct slice_list grants_lines(const struct grants *self);
// The names `secret.keep` grants, in declaration order: the store's load list (LLP 1018 D3).
struct slice_list grants_secrets(const struct grants *self);
// Read one I/O grant line: `GrantsLink`'s linked value.
bool grants_validate(struct slice line, struct slice *error);
// Parse `spec` whole: its grants, or every line that is not one, each as `line N: why`.
bool grants_parse(struct slice spec, struct grants *out, struct slice_list *error);
// `parse` with the I/O grammar `link` names; without one, an I/O line is refused by name.
bool grants_parse_with(struct slice spec, bool (*link)(struct slice, struct slice *error), struct grants *out, struct slice_list *error);
// The line that admits a request to `url`, of the app's grants `spec` narrowed by a source's
// `scope` (which may only select lines the app has): the first `net.websocket` line for a `ws:`
// or `wss:` URL, as every executor opens one, else the first `net.fetch` line. `state.streams`
// names it (LLP 1016.000 D7).
struct slice_option grants_admitting(struct slice spec, struct slice_option scope, struct slice url);
// A setting a launch may give (LLP 1153.002 D2): `env.launch <NAME>`, one line for each name
// app.json's `env` marks, which the bake writes (an authored one is refused there). A host
// answers a launch's value only for a name its module's grants carry, so no other variable of the
// process is read, and an update, which carries exactly the binary's grants, adds none.
#define GRANTS_LAUNCH TEXT("env.launch")
// Why an `env.launch` line is not one, if it is not: its one target is a setting's name
// (`[A-Z][A-Z0-9_]*`) and not the host's (`EXACT_…`).
struct slice_option grants_launch_refusal(struct slice line);
// Why an own line naming `net.listen` is not one, if it is not.
struct slice_option grants_listen_refusal(struct slice line);
// ---- data/seam/src/launch_env.rs ---------------------------------------------------------------

// What this process's launch gave, by name, once asked.
extern thread_local struct slice_slice_option_map_option READ;
// ---- data/seam/src/listen.rs -------------------------------------------------------------------

// The path of a `unix:` address, or why it is refused before anything is created (D4): an address
// of another scheme, a relative path, a NUL, or a path `sun_path` cannot hold.
bool listen_unix_path(struct slice address, struct slice *out, struct slice *error);
// Why a line that begins `net.listen` is not one (D11), if it is not.
struct slice_option listen_grant_refusal(struct slice line);
// Whether `path` is `prefix` or under it, by whole segments.
bool listen_under(struct slice path, struct slice prefix);
// The `net.listen` line that admits `path` (its ancestors resolved), of the app's grants `spec`
// narrowed by a source's `scope`, which may only select lines the app has. `resolve` resolves a
// prefix as the path was (D4), so `/tmp/…` and `/private/tmp/…` on macOS are one path.
struct slice_option listen_admitting(struct slice spec, struct slice_option scope, struct slice path, struct slice (*resolve)(void *context, struct slice), void *context);
// ---- data/seam/src/process.rs ------------------------------------------------------------------

// Each kind of process request a host runs, with the name in `@exact/child-process`'s declaration
// that admits it: a kind not listed here is refused before it reaches a host.
extern const struct slice_slice_pair_list PROCESS_KINDS;
// ---- data/seam/src/request.rs ------------------------------------------------------------------

// Maximum bytes in one portable host-work request or outcome.
enum : size_t { MAX_HOST_WORK_BYTES = 16777216 };
// ---- data/seam/src/retirement.rs ---------------------------------------------------------------

bool module_instance_equal(const struct module_instance *self, const struct module_instance *other);
// ---- data/seam/src/store.rs --------------------------------------------------------------------

bool scope_reader_equal(struct scope_reader self, struct scope_reader other);
// The runner's own names (LLP 1027 D4): a kept answer for a store-reading resource lives beside
// the app's secrets under this prefix, persisted by the host like any write, never granted to the
// app — `get` sees nothing there, `set` refuses — and never counted as a read or a revision.
#define STORE_KEPT TEXT("exact.kept.")
// ---- data/seam/src/store/presence.rs -----------------------------------------------------------

// The runner's own prefix for presence occupancy (LLP 1133.010 D4); the prefix alone is the entry
// that says the host keeps locked secrets.
extern const struct slice STORE_PRESENCE;
// ---- data/seam/src/store/socket.rs -------------------------------------------------------------

enum : size_t { SOCKET_BYTES = 1048576 };
#endif
