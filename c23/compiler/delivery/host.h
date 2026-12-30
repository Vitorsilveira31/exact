// delivery/src/host.rs. Callers hold the session through their platform handle.
// Inputs are borrowed for the call. Results belong to the calling heap.
#ifndef COMPILER_DELIVERY_HOST_H
#define COMPILER_DELIVERY_HOST_H
#include "delivery.h"

struct delivery_host;
struct delivery_marker_slot;
struct delivery_generation;
struct delivery_config;
typedef bool delivery_accepts(void *context, const struct delivery_generation *candidate);
typedef bool delivery_prepare(void *context, const struct delivery_generation *generation,
                              const void *mounted, void **replacement, struct slice *error);
typedef void delivery_discard(void *context, void *replacement);
struct delivery_prior delivery_prior_from_boot_id(uint64_t id);
struct delivery_prior delivery_prior_crash(uint64_t id, uint64_t now_ms);

bool delivery_host_launch_admitting(const struct delivery_config *config, struct delivery_prior prior,
                                    delivery_accepts *accepts, void *context, struct delivery_host **out,
                                    struct slice *error);
// No offer returns a null generation. The caller drops a returned generation when finished.
bool delivery_host_live_offer(struct delivery_host *host, struct delivery_id *id,
                              struct delivery_generation **generation, struct slice *error);
// Prepare without side effects. On success the caller retains the old mount and its optional pin.
bool delivery_host_adopt_live(struct delivery_host *host, struct delivery_id expected, void **mounted,
                              delivery_prepare *prepare, delivery_discard *discard, void *context,
                              void **retired, struct delivery_generation **retired_pin, struct slice *error);

bool delivery_host_launch_json(struct slice config, struct delivery_prior prior, struct delivery_host **out,
                               struct slice *error);
bool delivery_host_launch_json_in(struct slice config, struct slice base, struct delivery_prior prior,
                                  struct delivery_host **out, struct slice *error);
bool delivery_host_launch_bootstrap_assets_json(struct slice bootstrap, struct slice root,
                                                struct slice embedded_dir, struct slice assets,
                                                struct delivery_prior prior, struct delivery_host **out,
                                                struct slice *error);
bool delivery_bootstrap_stream(struct slice bootstrap, struct slice *domain, struct slice *channel,
                               struct slice *error);
struct delivery_blob_map delivery_host_embedded_assets(const struct delivery_host *host);
void delivery_host_close(struct delivery_host *host);
uint64_t delivery_host_boot_id(const struct delivery_host *host);
struct delivery_active delivery_host_active_release(const struct delivery_host *host);
struct slice delivery_host_active_release_json(struct delivery_active release);
struct slice delivery_host_status_json(const struct delivery_host *host);

// Each call retains one independent reference. Marking needs no allocator or session lock.
struct delivery_marker_slot *delivery_host_crash_marker_slot(const struct delivery_host *host);
bool delivery_marker_mark(struct delivery_marker_slot *slot, uint64_t now_ms);
bool delivery_marker_armed(struct delivery_marker_slot *slot);
void delivery_marker_release(struct delivery_marker_slot *slot);

bool delivery_host_open_asset(const struct delivery_host *host, struct slice name, struct u8_list *out,
                              bool *missing, struct slice *error);
bool delivery_host_mark_first_pixel(struct delivery_host *host, uint64_t now_ms, struct slice *error);
bool delivery_host_mark_healthy(struct delivery_host *host, uint64_t now_ms, struct slice *error);
bool delivery_host_mark_abnormal_exit(struct delivery_host *host, uint64_t now_ms, struct slice *error);
bool delivery_host_mark_clean_exit(struct delivery_host *host, struct slice *error);
bool delivery_host_suspend(struct delivery_host *host, struct slice *error);
bool delivery_host_resume(struct delivery_host *host, struct slice *error);
void delivery_host_abandon(struct delivery_host *host);
bool delivery_host_reject_launch(struct delivery_host *host, struct delivery_active *out,
                                 struct slice *error);
bool delivery_host_report_unhealthy(struct delivery_host *host, struct slice reason, uint64_t now_ms,
                                    struct delivery_active *out, struct slice *error);

bool delivery_host_stage_metadata_json(struct delivery_host *host, struct slice metadata, uint64_t now_secs,
                                       struct delivery_id *id, struct delivery_blob_list *missing,
                                       struct slice *error);
bool delivery_host_stage_metadata_reply_json(struct delivery_host *host, struct slice metadata,
                                             uint64_t now_secs, struct slice *out, struct slice *error);
bool delivery_host_stage_blob_reader(struct delivery_host *host, struct delivery_id id,
                                     struct delivery_digest digest, int borrowed_fd, struct slice *error);
bool delivery_host_activate(struct delivery_host *host, struct delivery_id id, delivery_clock now,
                            struct slice *error);
bool delivery_host_stage_and_activate_json(struct delivery_host *host, struct slice bundle, uint64_t now_secs,
                                           delivery_clock now, struct delivery_id *out, struct slice *error);
#endif
