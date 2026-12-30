// Frame-thread entry points shared by the mobile products.
#ifndef EXACT_SURFACE_PLANT_HOST_H
#define EXACT_SURFACE_PLANT_HOST_H
#include "../render-core/render.h"

#include "hud-json.h"
#include "sound.h"

struct plant_host;
const char *plant_host_assets(struct plant_host *host, const uint8_t *bytes, size_t len, bool astc);
size_t plant_host_haptics(struct plant_host *host, struct plant_haptic *out, size_t room);
// One reference for the audio device, released via plant_audio_drop.
struct plant_audio_stream *plant_host_audio(struct plant_host *host);
bool plant_host_key(struct plant_host *host, uint64_t input_ns, struct game_text code, bool down);

struct plant_host *plant_host_new(void);
void plant_host_drop(struct plant_host *host);

bool plant_host_post(struct plant_host *host, uint64_t input_ns, struct game_text text);
bool plant_host_focus(struct plant_host *host, uint64_t input_ns, bool focus);
size_t plant_host_pending(const struct plant_host *host, size_t *post_bytes);
void plant_host_stop(struct plant_host *host);
void plant_host_away(struct plant_host *host, uint64_t wall_ns);
void plant_host_return(struct plant_host *host, uint64_t wall_ns);

// The caller drops the frame after submitting, including on error.
// A new generation needs a renderer reset even if the simulation survived.
const char *plant_host_frame(struct plant_host *host, struct game_frame *frame, struct game_view view,
                             uint64_t input_ns);
void plant_host_reset_gpu(struct plant_host *host);
void plant_host_scale(struct game_view *view, float pixels_per_point, uint8_t thermal);
// Borrowed until the next record. An empty slice means no change.
struct game_text plant_host_record(struct plant_host *host);
const char *plant_host_record_error(const struct plant_host *host);

// Save returns a buffer owned by the caller. Load leaves a fresh host intact on failure.
bool plant_host_save(struct plant_host *host, uint64_t wall_ns, uint8_t **out, size_t *length);
bool plant_host_load(struct plant_host *host, uint64_t wall_ns, const uint8_t *bytes, size_t length);
#endif
