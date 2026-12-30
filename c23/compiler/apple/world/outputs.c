// apple/world/src/ffi.rs
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL || EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "world.h"

size_t exact_world_take_anchors(world_host *h, ExactWorldAnchor *out, size_t room) {
    if (!h || !out || !room) return 0;
    pthread_mutex_lock(&h->mutex);
    size_t n = room < h->anchor_count ? room : h->anchor_count;
    memcpy(out, h->anchors, n * sizeof *out);
    h->anchor_count = 0;
    pthread_mutex_unlock(&h->mutex);
    return n;
}

size_t exact_world_take_haptics(world_host *h, ExactWorldHaptic *out, size_t room) {
    if (!h || !out || !room) return 0;
    pthread_mutex_lock(&h->mutex);
    size_t n = room < h->haptic_count ? room : h->haptic_count;
    memcpy(out, h->haptics, n * sizeof *out);
    h->haptic_count = 0;
    pthread_mutex_unlock(&h->mutex);
    return n;
}

ExactWorldAudioHandle *exact_world_audio_retain(world_host *h) {
    if (!h) return nullptr;
    pthread_mutex_lock(&h->mutex);
    ExactWorldAudioHandle *audio = h->ended || h->closed ? nullptr : h->audio;
    if (audio) atomic_fetch_add(&audio->references, 1);
    pthread_mutex_unlock(&h->mutex);
    return audio;
}

bool exact_world_audio_configure(ExactWorldAudioHandle *audio, uint32_t rate) {
    return audio && rate >= 8000 && rate <= 192000 && audio->configure(audio->context, rate);
}

uint32_t exact_world_audio_render_planar(ExactWorldAudioHandle *audio, float *left, float *right,
                                         uint32_t frames, uint32_t rate) {
    if (!audio || !left || !right || !frames) return 0;
    uintptr_t a = (uintptr_t)left, b = (uintptr_t)right;
    if ((a > b ? a - b : b - a) < frames * sizeof(float)) return 0;
    return audio->render(audio->context, left, right, frames, rate);
}

void exact_world_audio_set_interrupted(ExactWorldAudioHandle *audio, bool interrupted) {
    if (audio) audio->pause(audio->context, 8, interrupted);
}

void exact_world_audio_release(ExactWorldAudioHandle *audio) {
    if (audio && atomic_fetch_sub(&audio->references, 1) == 1) {
        audio->drop(audio->context);
        heap_release(audio);
    }
}
#endif
