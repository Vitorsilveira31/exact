// android/sound/src/wav.rs
#include "mixer.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint16_t little16(const uint8_t *p) {
    return p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t little32(const uint8_t *p) {
    return little16(p) | ((uint32_t)little16(p + 2) << 16);
}

struct sound_clip sound_read_wav(const uint8_t *bytes, size_t length) {
    if (length < 12 || memcmp(bytes, "RIFF", 4) || memcmp(bytes + 8, "WAVE", 4))
        return (struct sound_clip){};
    uint16_t code = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    size_t at = 12;
    while (length - at >= 8) {
        const uint8_t *name = bytes + at;
        size_t size = little32(name + 4);
        at += 8;
        const uint8_t *body = bytes + at;
        size_t left = length - at;
        if (!memcmp(name, "fmt ", 4)) {
            if (left < 16)
                break;
            code = little16(body);
            if (code == 0xfffe) {
                if (left < 26)
                    break;
                code = little16(body + 24);
            }
            channels = little16(body + 2);
            rate = little32(body + 4);
            bits = little16(body + 14);
        } else if (!memcmp(name, "data", 4)) {
            if (!rate || !channels || channels > 2 || !((code == 1 && bits == 16) || (code == 3 && bits == 32)))
                break;
            // A streaming encoder can leave the chunk length unset.
            size_t frames = (left < size ? left : size) / (bits / 8) / channels;
            if (!frames)
                break;
            float *samples = calloc(frames * channels, sizeof(*samples));
            if (!samples)
                break;
            for (size_t i = 0; i < frames * channels; i++) {
                if (code == 1) {
                    samples[i] = (int16_t)little16(body + i * 2) / 32768.f;
                } else {
                    uint32_t word = little32(body + i * 4);
                    float sample;
                    memcpy(&sample, &word, sizeof sample);
                    samples[i] = isfinite(sample) ? sample : 0.f;
                }
            }
            return (struct sound_clip){samples, frames, channels, rate};
        }
        if (size > left || (size & 1) > left - size)
            break;
        at += size + (size & 1);
    }
    return (struct sound_clip){};
}
