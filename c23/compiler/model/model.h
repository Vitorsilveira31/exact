// # The executable door contract
#ifndef COMPILER_MODEL_H
#define COMPILER_MODEL_H
#include "../base/common.h"

enum fixture : uint8_t {
    FIXTURE_COUNTER,
    FIXTURE_RETIRED_REPLY,
    FIXTURE_MUTATION_REFETCH,
    FIXTURE_OVERLAP,
    FIXTURE_SUBSCRIPTION,
    FIXTURE_TIMER,
    FIXTURE_DURABLE,
    FIXTURE_REFUSED_COMMIT,
    FIXTURE_UNRECOVERABLE,
    FIXTURE_DURABLE_ORDERED,
};

enum recovery : uint8_t {
    RECOVERY_IDEMPOTENT,
    RECOVERY_UNKNOWN,
};

enum protocol_kind_kind : uint8_t {
    PROTOCOL_KIND_ONE_SHOT,
    PROTOCOL_KIND_SUBSCRIPTION,
    PROTOCOL_KIND_DURABLE,
};
struct protocol_kind {
    enum protocol_kind_kind kind;
    union {
        enum recovery durable;
    };
};

// Serializable metadata is not authority. Process adapters can construct an observation without
// being able to manufacture an engine capability.
struct capability_info {
    uint64_t ticket;
    uint64_t session;
    uint64_t generation;
    uint64_t owner;
    struct protocol_kind kind;
};

struct protocol_source {
    uint32_t file;
    uint32_t start;
    uint32_t end;
};

enum sync_call : uint8_t {
    SYNC_CALL_BOOT,
    SYNC_CALL_PLAN_SWAP,
    SYNC_CALL_RESIZE,
    SYNC_CALL_AGENT,
    SYNC_CALL_PRESS,
};

enum verdict : uint8_t {
    VERDICT_ACCEPTED,
    VERDICT_QUEUED,
    VERDICT_IDLE,
    VERDICT_DELAYED,
    VERDICT_DROPPED,
    VERDICT_WRONG_SESSION,
    VERDICT_STALE_GENERATION,
    VERDICT_SUSPENDED,
    VERDICT_OWNER_GONE,
    VERDICT_OWNER_PAUSED,
    VERDICT_OWNER_INACTIVE,
    VERDICT_UNKNOWN_CAPABILITY,
    VERDICT_CONSUMED,
    VERDICT_OUT_OF_ORDER,
    VERDICT_CANCELLED,
    VERDICT_COMMIT_REFUSED,
    VERDICT_APP_REFUSED,
    VERDICT_ENDED,
    VERDICT_NOT_ENDED,
    VERDICT_INVALID_OWNER,
    VERDICT_QUEUE_FULL,
    VERDICT_REPLY_REFUSED,
};

struct verdict_list {
    enum verdict *at;
    uint32_t count, room;
};

struct fixture_x10 {
    enum fixture at[10];
};

struct sync_call_list {
    enum sync_call *at;
    uint32_t count, room;
};

struct u64_verdict_pair {
    uint64_t first;
    enum verdict second;
};

struct u64_verdict_pair_option {
    bool some;
    struct u64_verdict_pair value;
};

struct protocol_source_option {
    bool some;
    struct protocol_source value;
};

struct verdict_option {
    bool some;
    enum verdict value;
};

struct verdict_bool_pair {
    enum verdict first;
    bool second;
};

struct slice_protocol_kind_pair {
    struct slice first;
    struct protocol_kind second;
};

struct slice_protocol_kind_pair_option {
    bool some;
    struct slice_protocol_kind_pair value;
};

struct fixture_list {
    enum fixture *at;
    uint32_t count, room;
};

#include "support.h"

// ---- model/src/fixtures.rs ---------------------------------------------------------------------

extern const struct protocol_source FIXTURES_SOURCE;
extern const struct fixture_list FIXTURE_ALL;
// ---- model/src/protocol.rs ---------------------------------------------------------------------

struct protocol_kind capability_info_kind(const struct capability_info *self);
extern const struct sync_call_list SYNC_CALL_ALL;
extern const struct verdict_list VERDICT_ALL;
// Whether a reply was admitted and spent.
bool verdict_delivered(enum verdict self);
struct slice verdict_fix(enum verdict self);
#endif
