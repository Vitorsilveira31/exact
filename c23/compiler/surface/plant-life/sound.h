#ifndef EXACT_PLANT_LIFE_SOUND_H
#define EXACT_PLANT_LIFE_SOUND_H
#include "plant-life.h"

struct plant_audio_stream;
struct plant_audio_stream *plant_audio_new(struct plant_runtime runtime);
void plant_audio_retain(struct plant_audio_stream *stream);
void plant_audio_drop(void *stream);
bool plant_audio_configure(void *stream, uint32_t sample_rate_hz);
uint32_t plant_audio_render(void *stream, float *left, float *right,
                            uint32_t frames, uint32_t sample_rate_hz);
void plant_audio_pause(void *stream, uint8_t bit, bool paused);

// The frame thread forwards cues in delivery order and publishes at the end
// of the frame. The device thread renders the latest published batches.
void plant_audio_observe(struct plant_audio_stream *stream, const struct plant_cue *cue);
void plant_audio_send(struct plant_audio_stream *stream, const struct plant_world *w);
#endif
