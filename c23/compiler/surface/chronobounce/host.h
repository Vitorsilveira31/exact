// Frame-thread entry points shared by the mobile products.
#ifndef EXACT_SURFACE_CHRONO_HOST_H
#define EXACT_SURFACE_CHRONO_HOST_H
#include "../render-core/render.h"

struct chrono_host;
#ifdef __ANDROID__
struct world_callbacks;
void chrono_host_android(struct chrono_host *host, const struct world_callbacks *callbacks);
#endif
struct chrono_host *chrono_host_new(void);
void chrono_host_drop(struct chrono_host *host);

bool chrono_host_post(struct chrono_host *host, uint64_t input_ns, struct game_text text);
bool chrono_host_focus(struct chrono_host *host, uint64_t input_ns, bool focus);
size_t chrono_host_pending(const struct chrono_host *host, size_t *post_bytes);
void chrono_host_stop(struct chrono_host *host);
void chrono_host_away(struct chrono_host *host, uint64_t wall_ns);
void chrono_host_return(struct chrono_host *host, uint64_t wall_ns);

// The caller drops the frame after submitting, including on error.
// A new generation needs a renderer reset even if the simulation survived.
const char *chrono_host_frame(struct chrono_host *host, struct game_frame *frame, struct game_view view,
                             uint64_t input_ns);
void chrono_host_reset_gpu(struct chrono_host *host);
void chrono_host_scale(struct game_view *view, float pixels_per_point, uint8_t thermal);
// Borrowed until the next record. An empty slice means no change.
struct game_text chrono_host_record(struct chrono_host *host);

// Save returns a buffer owned by the caller. Load leaves a fresh host intact on failure.
bool chrono_host_save(struct chrono_host *host, uint64_t wall_ns, uint8_t **out, size_t *length);
bool chrono_host_load(struct chrono_host *host, uint64_t wall_ns, const uint8_t *bytes, size_t length);
#endif
