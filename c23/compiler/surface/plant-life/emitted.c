// game/core/src/outbox.rs and game/fixtures/plant-life/src/hud.rs
#include "internal.h"
#include "../game-hash.h"
#include "../hosted/codec.h"

static void write_note(struct codec *c, const struct plant_note *note) {
    fixed(c, note->what, 4);
    if (flag(c, note->has_crop))
        fixed(c, note->crop, 1);
    fixed(c, note->count, 8);
    fixed(c, note->coins, 8);
    fixed(c, note->bonus, 8);
    if (flag(c, note->has_fruit)) {
        fixed(c, note->fruit.kind, 1);
        fixed(c, note->fruit.grams, 4);
        fixed(c, note->fruit.muts, 1);
        flag(c, note->fruit.fed);
    }
    if (flag(c, note->has_way)) {
        fixed(c, note->way.dir, 4);
        fixed(c, note->way.metres, 4);
    }
}

void plant_fold_cue(struct plant_world *w, const struct plant_cue *cue) {
    static const char *const names[] = {
        "plant-life.note", "plant-life.planted", "plant-life.watered", "plant-life.fed",
        "plant-life.refilled", "plant-life.picked", "plant-life.say_refused",
    };
    uint8_t bytes[96];
    struct codec c = {.write = bytes, .size = sizeof bytes};
    fixed(&c, cue->tick, 8);
    fixed(&c, name_id(names[cue->kind]), 8);
    // A new plant or bag item gets one cue. The only repeatable sources are global.
    if (flag(&c, cue->entity != PLANT_NONE)) {
        fixed(&c, cue->entity, 8);
        fixed(&c, 0, 4);
    } else {
        fixed(&c, w->cue_counts[cue->kind]++, 4);
    }
    size_t length_at = c.at;
    bits(&c, 0, 4);
    struct game_text text = {};
    if (cue->kind == PLANT_CUE_NOTE) {
        write_note(&c, &cue->note);
    } else if (cue->kind == PLANT_CUE_PICKED) {
        struct plant_vec3 at = cue->at;
        number(&c, &at.x);
        number(&c, &at.y);
        number(&c, &at.z);
    } else if (cue->kind == PLANT_CUE_SAY_REFUSED) {
        text = cue->refusal;
        fixed(&c, text.length, 4);
    }
    struct codec header = {.write = bytes, .size = c.at, .at = length_at};
    uint64_t size = (uint64_t)c.at + text.length;
    fixed(&header, size - length_at - 4, 4);
    uint64_t v[4];
    game_hash_begin(v);
    game_hash_absorb(v, w->emitted);
    game_hash_absorb(v, 2);
    game_hash_absorb(v, size);
    uint64_t tail = 0;
    for (uint64_t i = 0; i < size; ++i) {
        uint8_t byte = i < c.at ? bytes[i] : (uint8_t)text.at[i - c.at];
        tail |= (uint64_t)byte << (8 * (i % 8));
        if (i % 8 == 7) {
            game_hash_absorb(v, tail);
            tail = 0;
        }
    }
    w->emitted = game_hash_finish(v, tail | ((size + 24) << 56));
}
