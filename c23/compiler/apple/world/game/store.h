// apple/world/src/store.rs (LLP 1187.000 A14)
#ifndef EXACT_APPLE_GAME_STORE_H
#define EXACT_APPLE_GAME_STORE_H
#include <stdint.h>
#include <stddef.h>

struct game_store;
const char *game_store_open(struct game_store **store, const char *directory, const char *surface);
const char *game_store_load(struct game_store *store, uint8_t **bytes, size_t *length);
const char *game_store_aside(struct game_store *store, const uint8_t *bytes, size_t length);
const char *game_store_keep(struct game_store *store, const uint8_t *bytes, size_t length);
void game_store_close(struct game_store *store);
#endif
