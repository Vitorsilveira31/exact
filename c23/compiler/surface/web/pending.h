// game/core/src/input.rs
#ifndef EXACT_WEB_GAME_PENDING_H
#define EXACT_WEB_GAME_PENDING_H
#include "worker.h"

// Hashing writes sorted moves and anchors outside Pending. The caller owns the buffers.
bool web_hash_moves(struct game_web *s, uint8_t **out, size_t *length);
bool web_hash_anchors(struct game_web *s, uint8_t **out, size_t *length);
#endif
