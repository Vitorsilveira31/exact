// Little-endian records read by the Kotlin host.
#ifndef EXACT_ANDROID_HYBRID_FRAME_H
#define EXACT_ANDROID_HYBRID_FRAME_H
#include "../base/common.h"

static inline void push_u32(struct u8_list *frame, uint32_t value) {
    for (unsigned i = 0; i < 4; i++)
        PUSH(frame, (uint8_t)(value >> (8 * i)));
}

static inline void push_u64(struct u8_list *frame, uint64_t value) {
    push_u32(frame, (uint32_t)value);
    push_u32(frame, (uint32_t)(value >> 32));
}

static inline void push_field(struct u8_list *frame, struct u8_list bytes) {
    push_u32(frame, bytes.count);
    EXTEND(frame, bytes);
}
#endif
