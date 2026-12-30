// game/web/src/lib.rs, game/session/src/lib.rs
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "../hosted/plant-save.h"
#include "pending.h"
#include <stdlib.h>
#include <string.h>

uint64_t game_web_hash(struct game_web *s) {
    const struct web_plant *p = s->game;
    uint8_t *pending;
    size_t size;
    if (!p || !p->world || p->failed || !web_pending(s, true, &pending, &size))
        return 0;
    struct plant_sim_input input = {
        .pending = {pending, size}, .placement = p->argument_placement, .paused = s->paused,
    };
    uint8_t *anchor, *moves;
    size_t length, move_size;
    if (!web_hash_moves(s, &moves, &move_size) || !web_hash_anchors(s, &anchor, &length)) {
        free(moves);
        free(pending);
        return 0;
    }
    input.moves = (struct hosted_section){moves, move_size};
    input.anchor = (struct hosted_section){anchor, length};
    uint64_t hash = plant_sim_hash(p->world, input);
    free(moves);
    free(anchor);
    free(pending);
    return hash;
}

const char *game_web_save(struct game_web *s) {
    const struct web_plant *p = s->game;
    if (!p || !p->world || p->failed)
        return "The garden is unavailable";
    uint8_t *pending, *bytes;
    size_t size, length;
    if (!web_pending(s, false, &pending, &size))
        return "Could not save the pending garden input";
    struct plant_sim_input input = {
        .pending = {pending, size}, .placement = p->argument_placement, .paused = s->paused,
    };
    bool ok = plant_sim_save(p->world, input, &bytes, &length);
    free(pending);
    if (!ok)
        return "Could not save the garden";
    uint8_t *out = web_output(s, length);
    if (out)
        memcpy(out, bytes, length);
    free(bytes);
    return out ? nullptr : "Could not allocate the garden save";
}

const char *game_web_load(struct game_web *s) {
    struct web_plant *p = s->game;
    if (!p || !p->world || p->failed)
        return "The garden is unavailable";
    struct hosted_section data = {s->bytes, s->length};
    struct plant_sim_input input;
    struct plant_world *next = plant_sim_restore(p->world->host, data, &input);
    if (!next)
        return "E0114";
    if (!web_pending_restore(s, next->tick, input.pending.bytes, input.pending.size)) {
        plant_world_drop(next);
        return "E0114";
    }
    plant_world_drop(p->world);
    p->world = next;
    p->argument_placement = input.placement;
    s->paused = input.paused;
    s->tick = next->tick;
    s->seed = next->seed;
    web_plant_restored(s);
    return nullptr;
}
#endif
