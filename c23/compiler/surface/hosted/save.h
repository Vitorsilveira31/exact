// game/hosted/src/envelope.rs
#ifndef COMPILER_SURFACE_HOSTED_SAVE_H
#define COMPILER_SURFACE_HOSTED_SAVE_H
#include "../chronobounce/chronobounce.h"

// The host owns the serialized input queue. The caller frees the returned envelope.
bool chrono_save(const struct chronobounce *world, uint64_t since, uint64_t returning,
                 uint8_t least_origin, bool focused, const uint8_t *queue, size_t queue_len,
                 uint8_t **out, size_t *len);
// The returned queue borrows from the envelope. The host validates it before committing the mount.
bool chrono_restore(struct chronobounce *world, const uint8_t *bytes, size_t len, uint64_t *since,
                    uint64_t *returning, uint8_t *least_origin, bool *focused,
                    const uint8_t **queue, size_t *queue_len);
#endif
