// delivery/src/boot.rs
#ifndef EXACT_DELIVERY_BOOT_H
#define EXACT_DELIVERY_BOOT_H
#include "assets.h"
#include "record.h"

#define DELIVERY_STABILITY_MS 30000u

struct delivery_store;
struct delivery_launch_owner {
    uint64_t activation, id;
    int lease;
};
struct delivery_launch {
    struct delivery_active active;
    uint64_t boot_id, activation_epoch;
};
struct delivery_suspended_launch {
    struct slice root;
    struct delivery_launch launch;
};
struct delivery_crash_marker {
    int fd;
    struct u64_option first_pixel_ms;
};

// The receiver takes ownership of the generation. A failed preview supplies only the error.
typedef bool delivery_admit(void *context, struct delivery_generation *candidate, struct slice preview_error);

void delivery_release_owner(struct delivery_store *store);
bool delivery_crash_mark(const struct delivery_crash_marker *marker, uint64_t now_ms);
void delivery_crash_marker_drop(struct delivery_crash_marker *marker);
bool delivery_begin_launch(struct delivery_store *store, uint32_t version, struct delivery_launch *out,
                           struct slice *error);
bool delivery_begin_launch_with_termination(struct delivery_store *store, uint32_t version,
                                            struct delivery_prior prior, struct delivery_launch *out,
                                            struct slice *error);
// Both entry points consume the transaction lock on all paths.
bool delivery_begin_launch_locked(struct delivery_store *store, int lock, struct delivery_boot_record before,
                                  uint32_t version, struct delivery_prior prior, struct delivery_launch *out,
                                  struct slice *error);
bool delivery_begin_checked(struct delivery_store *store, int lock, struct delivery_boot_record before,
                            uint32_t version, struct delivery_prior prior, delivery_admit *admit,
                            void *context, struct delivery_launch *out, struct slice *error);
bool delivery_live_selection(const struct delivery_store *store, struct delivery_active running,
                             struct delivery_active expected, uint32_t version, int *lock,
                             struct delivery_boot_record *boot, struct slice *error);
bool delivery_begin_live(struct delivery_store *store, struct delivery_active running,
                         struct delivery_active expected, uint32_t version, uint64_t epoch,
                         struct delivery_launch *out, struct delivery_crash_marker *marker,
                         struct slice *error);
bool delivery_mark_first_pixel(struct delivery_store *store, uint64_t id, uint64_t now_ms,
                               struct slice *error);
bool delivery_get_crash_marker(const struct delivery_store *store, uint64_t id,
                               struct delivery_crash_marker *out, struct slice *error);
bool delivery_open_crash_marker_if_open(const struct delivery_store *store, uint64_t id,
                                        struct delivery_crash_marker *out, struct slice *error);
bool delivery_mark_abnormal_exit(struct delivery_store *store, uint64_t id, uint64_t now_ms,
                                 struct slice *error);
bool delivery_mark_clean_exit(struct delivery_store *store, uint64_t id, struct slice *error);
bool delivery_mark_backgrounded(struct delivery_store *store, uint64_t id, struct slice *error);
bool delivery_suspend(struct delivery_store *store, const struct delivery_launch *launch,
                      struct delivery_generation *generation, struct delivery_suspended_launch *out,
                      struct slice *error);
void delivery_abandon_launch(struct delivery_store *store, const struct delivery_launch *launch,
                             struct delivery_generation *generation);
bool delivery_resume(struct delivery_store *store, const struct delivery_suspended_launch *suspended,
                     uint32_t version, struct delivery_generation *out, struct slice *error);
bool delivery_mark_healthy(struct delivery_store *store, uint64_t id, uint64_t now_ms, struct slice *error);
bool delivery_report_unhealthy(struct delivery_store *store, uint64_t id, struct slice reason,
                               uint32_t version, uint64_t now_ms, struct delivery_active *out,
                               struct slice *error);
bool delivery_report_unhealthy_launch(struct delivery_store *store, uint64_t id, struct slice reason,
                                      uint32_t version, struct u64_option now_ms, bool live,
                                      struct delivery_launch *out, struct slice *error);
#endif
