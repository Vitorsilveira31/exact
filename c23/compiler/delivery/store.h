// delivery/src/store.rs
#ifndef COMPILER_DELIVERY_STORE_H
#define COMPILER_DELIVERY_STORE_H
#include "boot.h"

struct delivery_store {
    struct slice root;
    struct delivery_digest owner, binary;
    struct delivery_envelope envelope;
    struct delivery_schema embedded;
    struct delivery_blob_map embedded_assets;
    struct slice embedded_directory;
    struct trust_state bootstrap;
    struct delivery_launch_owner *launch_owner;
};
struct delivery_selection {
    struct delivery_active release;
    uint64_t activation;
};
enum delivery_binary_selection { DELIVERY_CURRENT, DELIVERY_CHANGED, DELIVERY_EMBEDDED_ONLY };
struct delivery_binary {
    enum delivery_binary_selection kind;
    int recovery_pin;
};
bool delivery_store_open(struct slice root, struct delivery_envelope envelope,
                         struct delivery_embedded embedded, struct trust_state bootstrap,
                         struct delivery_store *out, struct slice *error);
bool delivery_store_open_locked(struct slice root, struct delivery_envelope envelope,
                                struct delivery_embedded embedded, struct trust_state bootstrap,
                                struct delivery_store *out, int *lock, struct delivery_boot_record *boot,
                                struct slice *error);
bool delivery_store_open_and_begin_launch(struct slice root, struct delivery_envelope envelope,
                                          struct delivery_embedded embedded, struct trust_state bootstrap,
                                          uint32_t version, struct delivery_prior prior,
                                          struct delivery_store *out, struct delivery_launch *launch,
                                          struct slice *error);
bool delivery_store_selection(const struct delivery_store *store, struct delivery_selection *out,
                              struct slice *error);
bool delivery_store_select_launch(const struct delivery_store *store, struct delivery_active *out,
                                  struct slice *error);
bool delivery_store_stage_published_update(struct delivery_store *store, struct delivery_update update,
                                           uint32_t schema, struct delivery_id *out, struct slice *error);
bool delivery_store_stage_update(struct delivery_store *store, struct delivery_update update, uint32_t schema,
                                 struct delivery_id *out, struct slice *error);
bool delivery_store_staged_asset(const struct delivery_store *store, struct delivery_id id, struct slice name,
                                 struct delivery_asset *out, struct slice *error);
bool delivery_store_missing_blobs(const struct delivery_store *store, struct delivery_id id,
                                  struct delivery_blob_list *out, struct slice *error);
bool delivery_store_missing_blobs_importing_embedded(struct delivery_store *store, struct delivery_id id,
                                                     struct delivery_blob_list *out, struct slice *error);
bool delivery_store_stage_blob(struct delivery_store *store, struct delivery_id id,
                               struct delivery_digest digest, int input, struct slice *error);
bool delivery_store_stage_bytes(struct delivery_store *store, struct delivery_id id,
                                struct delivery_digest digest, struct slice bytes, struct slice *error);
bool delivery_store_import_embedded_blob(struct delivery_store *store, struct delivery_digest digest,
                                         int input, struct slice *error);
bool delivery_store_activate_if_current_at(struct delivery_store *store, struct delivery_id id,
                                           uint32_t schema, struct delivery_selection expected,
                                           delivery_clock now, struct slice *error);
bool delivery_store_activate_at(struct delivery_store *store, struct delivery_id id, uint32_t schema,
                                delivery_clock now, struct slice *error);
bool delivery_store_activate(struct delivery_store *store, struct delivery_id id, uint32_t schema,
                             struct slice *error);
bool delivery_store_quarantined(const struct delivery_store *store, struct delivery_quarantined_list *out,
                                struct slice *error);
bool delivery_store_open_generation(struct delivery_store *store, struct delivery_active selection,
                                    struct delivery_generation *out, struct slice *error);
bool delivery_store_prune_unreferenced(struct delivery_store *store, size_t *removed, struct slice *error);

// On success the caller owns the lock and any recovery pin. Checking a binary can
// release and reacquire the transaction lock, so it consumes *lock even on failure.
bool delivery_store_transaction(const struct delivery_store *store, int *lock, struct slice *error);
bool delivery_store_lock_open_boot(const struct delivery_store *store, int *lock,
                                   struct delivery_boot_record *boot, struct slice *error);
bool delivery_store_check_binary(const struct delivery_store *store, int *lock,
                                 struct delivery_boot_record *boot, struct u32_option schema,
                                 struct delivery_binary *binary, struct slice *error);
bool delivery_store_lock_boot(const struct delivery_store *store, int *lock,
                              struct delivery_boot_record *boot, struct u32_option schema,
                              struct delivery_binary *binary, struct slice *error);
bool delivery_store_lock_selection(const struct delivery_store *store, int *lock,
                                   struct delivery_boot_record *boot, struct u32_option schema,
                                   struct delivery_binary *binary, struct slice *error);
struct delivery_active delivery_store_launch_selection(const struct delivery_boot_record *boot,
                                                       const struct delivery_binary *binary);
bool delivery_store_write_boot(const struct delivery_store *store, const struct delivery_boot_record *boot,
                               struct slice *error);
bool delivery_store_verify_recovery(const struct delivery_store *store, struct delivery_release release,
                                    int *pin, struct slice *error);
struct slice delivery_store_quarantine_path(const struct delivery_store *store, uint64_t entry);
bool delivery_store_preview(const struct delivery_store *store, const struct delivery_release *selected,
                            struct delivery_generation *out, struct slice *error);
#endif
