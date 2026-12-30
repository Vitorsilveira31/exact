// game/fixtures/vector-swarm/src/lib.rs (LLP 1239 D3)
#ifndef EXACT_SURFACE_SWARM_HOST_H
#define EXACT_SURFACE_SWARM_HOST_H
#include "../render-core/render.h"

struct swarm_host;
struct swarm_host *swarm_host_new(void);
void swarm_host_drop(struct swarm_host *host);
#ifdef __ANDROID__
struct world_callbacks;
void swarm_host_android(struct swarm_host *host, const struct world_callbacks *callbacks);
#endif
void swarm_host_indirect(struct swarm_host *host, bool available);
bool swarm_host_post(struct swarm_host *host, uint64_t input_ns, struct game_text text);
bool swarm_host_focus(struct swarm_host *host, uint64_t input_ns, bool focused);
bool swarm_host_pointer(struct swarm_host *host, uint64_t input_ns, struct game_pointer pointer);
size_t swarm_host_pending(const struct swarm_host *host, size_t *post_bytes);
void swarm_host_stop(struct swarm_host *host);
void swarm_host_away(struct swarm_host *host, uint64_t wall_ns);
void swarm_host_return(struct swarm_host *host, uint64_t wall_ns);

// The caller owns the frame and releases its commands even on failure.
const char *swarm_host_frame(struct swarm_host *host, struct game_frame *frame, struct game_view view,
                             uint64_t input_ns);
void swarm_host_reset_gpu(struct swarm_host *host);
void swarm_host_scale(struct game_view *view, float pixels_per_point, uint8_t thermal);
// Borrowed until the next record. Empty when the HUD has not changed.
struct game_text swarm_host_record(struct swarm_host *host);

bool swarm_host_save(struct swarm_host *host, uint64_t wall_ns, uint8_t **out, size_t *length);
bool swarm_host_load(struct swarm_host *host, uint64_t wall_ns, const uint8_t *bytes, size_t length);
#endif
