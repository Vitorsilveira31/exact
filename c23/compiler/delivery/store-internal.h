#ifndef COMPILER_DELIVERY_STORE_INTERNAL_H
#define COMPILER_DELIVERY_STORE_INTERNAL_H
#include "store.h"

#define STORE_STALE TEXT("release is no longer staged; discard its late completion")
#define STORE_TRUST                                                                                          \
    TEXT("staging predates accepted trust metadata; refresh the signed head before activation")
#define STORE_RECORD TEXT("delivery record has an invalid launch selection; restore a valid store")
#define STORE_MISSING_TRUST                                                                                  \
    TEXT("initialized delivery store lost trust.json; restore its persisted trust state")
#define STORE_OWNER TEXT("delivery store belongs to a different application or update stream")
#define STORE_MISSING_BLOBS TEXT("release still has missing blobs; resume staging before activation")
#define STORE_MANIFEST_LENGTH                                                                                \
    TEXT("manifest length differs from signed targets; republish the exact manifest")
#define STORE_UNEXPECTED TEXT("blob is outside this staging or embedded receipt")
#define STORE_SCHEMA(message) TEXT("release cannot migrate persisted state: " message)
static inline bool store_fail(struct slice *error, struct slice message) {
    if (error)
        *error = message;
    return false;
}
static inline bool store_trust_error(struct slice *error, struct slice reason) {
    return store_fail(error, format("update trust refused; check the signed metadata and clock: {}", reason));
}
static inline void store_close(int *fd) {
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}
static inline void store_unlock(int *fd) {
    if (*fd >= 0)
        delivery_unlock(*fd);
    *fd = -1;
}
static inline void store_unpin(struct delivery_binary *binary) {
    store_unlock(&binary->recovery_pin);
}
static inline int store_take(int *fd) {
    int value = *fd;
    *fd = -1;
    return value;
}
static inline struct u8_list store_bytes(struct slice s) {
    return (struct u8_list){(uint8_t *)s.at, s.length, s.length};
}
#define STORE_FD [[gnu::cleanup(store_close)]] int
#define STORE_LOCK [[gnu::cleanup(store_unlock)]] int
#define STORE_BINARY [[gnu::cleanup(store_unpin)]] struct delivery_binary
#define STORE_TRANSFER [[gnu::cleanup(delivery_transfer_drop)]] struct delivery_transfer
#define STORE_EMPTY_TRANSFER {.lease = -1, .parent = -1, .dir = -1}

bool store_boot_record(const struct delivery_store *store, struct delivery_boot_record *boot,
                       struct slice *error);
bool store_stage_equal(const struct delivery_stage *a, const struct delivery_stage *b);
bool store_stage_for(const struct delivery_store *store, const struct delivery_boot_record *boot,
                     struct delivery_stage *stage, struct delivery_signed_stage *signed_stage, bool *found,
                     struct slice *error);
bool store_manifest_in(int dir, struct delivery_digest digest, uint64_t length, struct delivery_manifest *out,
                       struct slice *error);
bool store_release_directory(const struct delivery_store *store, struct delivery_digest digest, int *out,
                             struct slice *error);
bool store_compatibility_receipt(const struct delivery_store *store, struct delivery_id id,
                                 struct delivery_digest digest, uint64_t length,
                                 struct delivery_manifest *out, struct slice *error);
bool store_inspect_blobs(const struct delivery_store *store, const struct delivery_manifest *manifest,
                         struct delivery_blob_list *missing, struct slice *error);
bool store_read_trust(const struct delivery_store *store, const struct delivery_boot_record *boot,
                      struct trust_state *trust, struct slice *error);
bool store_accept_trust(const struct delivery_store *store, struct delivery_boot_record *boot,
                        const struct trust_state *before, const struct trust_state *next,
                        struct slice *error);
struct delivery_trust_checkpoint store_trust_checkpoint(const struct delivery_store *store,
                                                        const struct trust_state *trust, struct slice body);
bool store_commit_initialization(const struct delivery_store *store, struct slice *error);
#endif
