// game/web/src/exports.rs
#ifndef EXACT_WEB_GAME_WORKER_H
#define EXACT_WEB_GAME_WORKER_H
#include "../render-core/render.h"

#define WEB_EXPORT(name) __attribute__((export_name(#name)))

struct game_web {
    void *game;
    uint8_t *bytes;
    uint32_t length, generation, capabilities;
    uint64_t identity, seed, tick;
    float width, height, scale;
    bool paused, made, attached;
    uint64_t history;
    struct web_inputs *inputs;
    struct web_bridge *bridge;
    struct game_view view;
    struct web_state *state;
};

// Worker services. Output and refusal storage belong to this session.
struct web_problem {
    const char *code, *cause;
    uint32_t count;
    uint64_t numbers[2];
    struct game_text text;
};

uint8_t *web_output(struct game_web *s, size_t length);
uint32_t web_result(struct game_web *s, const char *refusal);
uint32_t web_frame(struct game_web *s, struct game_frame *frame);

void web_history_reset(struct game_web *s);
bool web_pending(struct game_web *s, bool hash, uint8_t **out, size_t *length);
bool web_pending_restore(struct game_web *s, uint64_t tick, const uint8_t *bytes, size_t length);
bool web_pointer_held(struct game_web *s, uint32_t *view, int32_t anchor[2]);
bool web_holding(struct game_web *s);
bool web_paused(const struct game_web *s);
void web_bridge_drop(struct game_web *s);

// Each worker links the hooks of exactly one game. Null means success.
const char *game_web_new(struct game_web *s);
const char *game_web_arguments(struct game_web *s, const uint8_t *bytes, uint32_t len);
const char *game_web_make(struct game_web *s, const uint8_t *args, uint32_t len, uint64_t seed);
void game_web_drop(struct game_web *s);
uint32_t game_web_hz(void);
const char *game_web_tick(struct game_web *s, const struct game_input *input, bool last);
const char *game_web_draw(struct game_web *s, struct game_frame *frame, struct game_view view);
void game_web_rebuild(struct game_web *s);
uint64_t game_web_hash(struct game_web *s);
const char *game_web_save(struct game_web *s); // Write canonical bytes via web_output.
const char *game_web_load(struct game_web *s); // Read s->bytes and s->length, restore s->tick.
const char *game_web_hud(struct game_web *s, bool snapshot, struct game_text *out);
#endif
