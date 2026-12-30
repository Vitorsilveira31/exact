// delivery/src/record.rs
#ifndef COMPILER_DELIVERY_RECORD_H
#define COMPILER_DELIVERY_RECORD_H
#include "directory.h"
#include "trust.h"

enum {
    DELIVERY_BOOT_BYTES = 1024,
    DELIVERY_TRUST_BYTES = 4 * TRUST_ROOT_LIMIT + 4 * TRUST_MAX_ROLE_KEYS * 67 + 1024,
    DELIVERY_CHECKPOINT_BYTES = 384,
    DELIVERY_STAGE_BYTES = 4 * (TRUST_TIMESTAMP_LIMIT + TRUST_TARGETS_LIMIT) + 1024,
    DELIVERY_QUARANTINE_BYTES = 4096,
};

struct delivery_release {
    struct delivery_id id;
    struct delivery_schema schema;
    struct delivery_digest envelope_sha256;
    uint64_t envelope_bytes, manifest_bytes;
};

struct delivery_attempt {
    uint64_t id;
    enum delivery_boot_stage stage;
    bool armed, crashed;
    uint64_t first_pixel_ms;
};

struct delivery_boot_record {
    struct delivery_digest owner, binary;
    uint64_t root_floor, targets_floor, bootstrap_time_floor;
    bool active_some, healthy_some;
    struct delivery_release active, healthy;
    uint64_t quarantine, last_boot_id;
    bool pending_some;
    struct delivery_attempt pending;
    uint8_t abnormal;
    bool stable;
    uint64_t installed_stage, activation;
    bool failed_recovery_some;
    uint64_t failed_recovery;
};

struct delivery_stage {
    uint64_t epoch;
    struct delivery_id id;
    uint64_t root_version, manifest_bytes;
    struct delivery_digest trust_sha256;
};

struct delivery_signed_stage {
    bool timestamp_some;
    struct slice timestamp, targets;
};

struct delivery_trust_checkpoint {
    struct delivery_digest owner, digest;
    uint64_t root_version, targets_floor, time_floor;
};

struct delivery_checkpoint {
    int fd;
    uint64_t length;
    int64_t modified_sec, modified_nsec;
};

bool delivery_release_equal(const struct delivery_release *a, const struct delivery_release *b);
bool delivery_boot_equal(const struct delivery_boot_record *a, const struct delivery_boot_record *b);
bool delivery_same_recovery(const struct delivery_boot_record *a, const struct delivery_boot_record *b);
struct delivery_active delivery_selection(const struct delivery_boot_record *boot);
uint64_t delivery_targets_floor(const struct delivery_boot_record *boot);
bool delivery_boot_next_activation(struct delivery_boot_record *boot, struct slice *error);
bool delivery_read_boot(struct slice root, struct delivery_digest owner, struct delivery_boot_record *out,
                        bool *found, struct slice *error);
bool delivery_write_boot(struct slice root, const struct delivery_boot_record *boot, struct slice *error);
bool delivery_read_quarantine(struct slice path, struct delivery_quarantined *out, bool *found,
                              struct slice *error);
bool delivery_write_quarantine(struct slice path, const struct delivery_quarantined *value, struct slice *error);

struct slice delivery_serialize_trust(const struct trust_state *body);
struct slice delivery_serialize_stage(const struct delivery_signed_stage *body);
bool delivery_write_trust(struct slice path, const struct delivery_trust_checkpoint *header,
                          struct slice body, struct slice *error);
bool delivery_write_stage(struct slice path, const struct delivery_stage *header, struct slice body,
                          struct slice *error);
bool delivery_read_trust(struct slice path, struct delivery_trust_checkpoint *header,
                         struct trust_state *body, bool *found, struct slice *error);
bool delivery_read_stage(struct slice path, struct delivery_stage *header,
                         struct delivery_signed_stage *body, bool *found, struct slice *error);
bool delivery_read_trust_header(struct slice path, struct delivery_trust_checkpoint *header,
                                struct delivery_checkpoint *checkpoint, bool *found, struct slice *error);
bool delivery_read_stage_header(struct slice path, struct delivery_stage *header,
                                struct delivery_checkpoint *checkpoint, bool *found, struct slice *error);
bool delivery_checkpoint_current(const struct delivery_checkpoint *checkpoint, struct slice path,
                                 bool *out, struct slice *error);
void delivery_checkpoint_close(struct delivery_checkpoint *checkpoint);

bool delivery_open(struct slice path, int *out, struct slice *error);
bool delivery_open_existing(struct slice path, bool write, int *out, struct slice *error);
bool delivery_write_bytes(struct slice path, struct slice bytes, struct slice *error);
bool delivery_sync_dir(struct slice path, struct slice *error);
bool delivery_lock_file(struct slice path, int *out, struct slice *error);
// The input descriptor is consumed on every path. A busy lease returns success and -1.
bool delivery_try_lock(int fd, bool shared, int *out, struct slice *error);
bool delivery_transaction(struct slice root, int *out, struct slice *error);
void delivery_unlock(int fd);
#endif
