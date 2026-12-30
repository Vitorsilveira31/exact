// game/fixtures/plant-life/src/garden.rs
#include "internal.h"

struct plant_vec3 plant_tile_center(struct plant_tile tile) {
    return (struct plant_vec3){tile.x * PLANT_TILE, 0, -(float)tile.z * PLANT_TILE};
}

struct plant_vec3 plant_anchor(struct plant_tile tile) {
    struct plant_vec3 center = plant_tile_center(tile);
    center.x += 0.65f;
    center.z -= 0.35f;
    return center;
}

struct plant_vec3 plant_fruit_offset(uint8_t kind, uint8_t slot) {
    const struct plant_crop *crop = plant_crop(kind);
    if (crop->slots == 1)
        return (struct plant_vec3){0, crop->height, 0};
    float turn = (float)slot / (float)crop->slots * 0x1.921fb6p+2f;
    float s, c;
    game_sin_cos(turn, &s, &c);
    float y = crop->height * (0.55f + 0.2f * (float)(slot % 3));
    return (struct plant_vec3){c * 0.42f, y, s * 0.42f};
}

struct plant_vec3 plant_world_position(const struct plant_world *w, plant_entity e) {
    if (e == 0)
        return w->gardener.position;
    const struct plant_fruit *fruit = plant_get_fruit(w, e);
    const struct plant_plant *p = plant_get_plant(w, fruit ? fruit->plant : e);
    if (!p)
        return (struct plant_vec3){};
    struct plant_vec3 anchor = plant_anchor(p->tile);
    if (!fruit)
        return anchor;
    struct plant_vec3 offset = plant_fruit_offset(fruit->kind, fruit->slot);
    return (struct plant_vec3){anchor.x + offset.x, anchor.y + offset.y, anchor.z + offset.z};
}

uint64_t plant_next_stage(const struct plant_plant *p) {
    return p->planted + p->grow * (p->stage + 1) / PLANT_MATURE;
}

plant_entity plant_plant(struct plant_world *w, uint8_t kind, struct plant_tile tile, uint64_t now) {
    if (kind >= PLANT_KINDS)
        return PLANT_NONE;
    plant_entity e = plant_spawn(w, PLANT_SLOT_PLANT);
    if (e == PLANT_NONE)
        return PLANT_NONE;
    struct plant_plant *p = &w->slots[(uint32_t)e].plant;
    *p = (struct plant_plant){.kind = kind, .tile = tile, .planted = now,
                              .grow = plant_seconds(plant_crop(kind)->grow_s)};
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i)
        p->fruits[i] = PLANT_NONE;
    plant_schedule(w, plant_next_stage(p), PLANT_GROW, e);
    ++w->census.plants;
    return e;
}

static bool odds(const struct plant_world *w, const char *purpose, plant_entity e, uint64_t at, uint64_t limit) {
    return plant_below(w, purpose, e, at, PLANT_MILLION) < limit;
}

bool plant_ripen_due(struct plant_world *w, plant_entity e, uint64_t at) {
    const struct plant_fruit *current = plant_get_fruit(w, e);
    if (!current || current->ripe || current->ripe_at != at)
        return false;
    struct plant_fruit *fruit = &w->slots[(uint32_t)e].fruit;
    uint64_t variant = plant_below(w, "plant-life.ripen.variant", e, at, PLANT_MILLION);
    uint8_t muts = variant < PLANT_RAINBOW_BELOW ? PLANT_RAINBOW : variant < PLANT_GOLD_BELOW ? PLANT_GOLD : 0;
    switch (w->weather.sky) {
    case PLANT_SKY_CLEAR:
        break;
    case PLANT_SKY_RAIN:
        if (odds(w, "plant-life.ripen.wet", e, at, PLANT_RAIN_WET))
            muts |= PLANT_WET;
        break;
    case PLANT_SKY_SNOW:
        if (odds(w, "plant-life.ripen.chilled", e, at, PLANT_SNOW_CHILLED))
            muts |= PLANT_CHILLED;
        else if (odds(w, "plant-life.ripen.frozen", e, at, PLANT_SNOW_FROZEN))
            muts |= PLANT_FROZEN;
        break;
    case PLANT_SKY_STORM:
        if (odds(w, "plant-life.ripen.wet", e, at, PLANT_STORM_WET))
            muts |= PLANT_WET;
        if (odds(w, "plant-life.ripen.shocked", e, at, PLANT_STORM_SHOCKED))
            muts |= PLANT_SHOCKED;
        break;
    }
    uint64_t spread = plant_below(w, "plant-life.ripen.weight", e, at, PLANT_WEIGHT_SPAN);
    float draw = (float)(PLANT_WEIGHT_LOW + spread) / (float)PLANT_MILLION;
    float weight = plant_crop(fruit->kind)->weight * draw;
    if (odds(w, "plant-life.ripen.giant", e, at, PLANT_GIANT))
        weight *= PLANT_GIANT_WEIGHT;
    if (fruit->fed)
        weight *= PLANT_FED_WEIGHT;
    fruit->ripe = true;
    fruit->muts = muts;
    fruit->weight = weight;
    ++w->census.ripe;
    w->census.mutated += muts != 0;
    plant_dirty(w, e);
    return true;
}

plant_entity plant_bear(struct plant_world *w, plant_entity plant, uint8_t slot, uint64_t at) {
    const struct plant_plant *p = plant_get_plant(w, plant);
    if (!p || slot >= plant_crop(p->kind)->slots || p->fruits[slot] != PLANT_NONE)
        return PLANT_NONE;
    const struct plant_crop *crop = plant_crop(p->kind);
    struct plant_fruit fruit = {
        .kind = p->kind,
        .plant = plant,
        .slot = slot,
        .set_at = at,
        .ripe_at = at + plant_seconds(crop->fruit_s),
        .fed = p->fed,
        .weight = crop->weight,
    };
    // Spawning can move the slot array. Reacquire the plant by index afterwards.
    plant_entity e = plant_spawn(w, PLANT_SLOT_FRUIT);
    if (e == PLANT_NONE)
        return PLANT_NONE;
    w->slots[(uint32_t)e].fruit = fruit;
    struct plant_plant *parent = &w->slots[(uint32_t)plant].plant;
    parent->fruits[slot] = e;
    if (w->placement == PLANT_CHILD)
        parent->child_order[parent->child_count++] = slot;
    ++w->census.fruit;
    plant_dirty(w, plant);
    if (fruit.ripe_at <= at)
        plant_ripen_due(w, e, at);
    else
        plant_schedule(w, fruit.ripe_at, PLANT_RIPEN, e);
    return e;
}

void plant_grow(struct plant_world *w, plant_entity e, uint64_t at) {
    const struct plant_plant *current = plant_get_plant(w, e);
    // Watering changes the deadline and leaves the previous event in the queue.
    if (!current || current->stage >= PLANT_MATURE || plant_next_stage(current) != at)
        return;
    struct plant_plant *p = &w->slots[(uint32_t)e].plant;
    ++p->stage;
    plant_dirty(w, e);
    if (p->stage < PLANT_MATURE) {
        plant_schedule(w, plant_next_stage(p), PLANT_GROW, e);
        return;
    }
    uint8_t slots = plant_crop(p->kind)->slots;
    for (uint8_t i = 0; i < slots && !w->failed; ++i)
        plant_bear(w, e, i, at);
    w->slots[(uint32_t)e].plant.fed = false;
}

bool plant_needs_water(const struct plant_world *w, const struct plant_plant *p) {
    if (p->stage < PLANT_MATURE)
        return !p->watered;
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        const struct plant_fruit *f = plant_get_fruit(w, p->fruits[i]);
        if (f && !f->ripe && !f->watered)
            return true;
    }
    return false;
}

bool plant_needs_feed(const struct plant_world *w, const struct plant_plant *p) {
    if (p->stage < PLANT_MATURE)
        return !p->fed;
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        const struct plant_fruit *f = plant_get_fruit(w, p->fruits[i]);
        if (f && !f->ripe && !f->fed)
            return true;
    }
    return false;
}

bool plant_is_fed(const struct plant_world *w, const struct plant_plant *p) {
    if (p->fed)
        return true;
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        const struct plant_fruit *f = plant_get_fruit(w, p->fruits[i]);
        if (f && f->fed)
            return true;
    }
    return false;
}

void plant_water(struct plant_world *w, plant_entity e, uint64_t now) {
    if (!plant_get_plant(w, e))
        return;
    struct plant_plant *p = &w->slots[(uint32_t)e].plant;
    if (p->stage < PLANT_MATURE) {
        p->watered = true;
        if (now > p->planted)
            p->planted += (now - p->planted) / 4;
        p->grow = p->grow * 3 / 4;
        plant_dirty(w, e);
        plant_schedule(w, plant_next_stage(p), PLANT_GROW, e);
        return;
    }
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        plant_entity id = p->fruits[i];
        const struct plant_fruit *old = plant_get_fruit(w, id);
        if (!old || old->ripe || old->watered)
            continue;
        struct plant_fruit *f = &w->slots[(uint32_t)id].fruit;
        uint64_t span = (f->ripe_at - f->set_at) * 3 / 4;
        if (now > f->set_at)
            f->set_at += (now - f->set_at) / 4;
        f->ripe_at = f->set_at + span;
        f->watered = true;
        plant_dirty(w, id);
        plant_schedule(w, f->ripe_at, PLANT_RIPEN, id);
    }
}

void plant_feed(struct plant_world *w, plant_entity e) {
    if (!plant_get_plant(w, e))
        return;
    struct plant_plant *p = &w->slots[(uint32_t)e].plant;
    if (p->stage < PLANT_MATURE) {
        p->fed = true;
        plant_dirty(w, e);
        return;
    }
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        plant_entity id = p->fruits[i];
        const struct plant_fruit *f = plant_get_fruit(w, id);
        if (f && !f->ripe) {
            w->slots[(uint32_t)id].fruit.fed = true;
            plant_dirty(w, id);
        }
    }
}

static void remove_fruit(struct plant_world *w, plant_entity e, const struct plant_fruit *f) {
    --w->census.fruit;
    w->census.ripe -= f->ripe;
    w->census.mutated -= f->ripe && f->muts != 0;
    plant_despawn(w, e);
}

bool plant_pick(struct plant_world *w, plant_entity e, uint64_t now, struct plant_fruit *out) {
    const struct plant_fruit *fruit = plant_get_fruit(w, e);
    if (!fruit || !fruit->ripe)
        return false;
    *out = *fruit;
    remove_fruit(w, e, out);
    if (plant_get_plant(w, out->plant)) {
        struct plant_plant *p = &w->slots[(uint32_t)out->plant].plant;
        p->fruits[out->slot] = PLANT_NONE;
        if (w->placement == PLANT_CHILD) {
            // The new child joins the end of the sibling list even when it
            // occupies the same fruit slot as the one just picked.
            uint8_t remaining = 0;
            for (uint8_t i = 0; i < p->child_count; ++i)
                if (p->child_order[i] != out->slot)
                    p->child_order[remaining++] = p->child_order[i];
            p->child_count = remaining;
        }
        if (plant_regrows(plant_crop(out->kind)))
            plant_bear(w, out->plant, out->slot, now);
        else
            plant_remove_plant(w, out->plant);
    }
    return true;
}

void plant_remove_plant(struct plant_world *w, plant_entity e) {
    const struct plant_plant *p = plant_get_plant(w, e);
    if (!p)
        return;
    for (uint8_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        plant_entity id = p->fruits[i];
        const struct plant_fruit *fruit = plant_get_fruit(w, id);
        if (fruit)
            remove_fruit(w, id, fruit);
    }
    plant_clear_tile(w, p->tile);
    plant_despawn(w, e);
    --w->census.plants;
}

static uint64_t between(const struct plant_world *w, const char *purpose, uint64_t at, const uint64_t span[2]) {
    return span[0] + plant_below(w, purpose, w->weather.changes, at, span[1] - span[0] + 1);
}

void plant_change_weather(struct plant_world *w, uint64_t at) {
    enum plant_sky next = PLANT_SKY_CLEAR;
    uint64_t length;
    if (w->weather.sky == PLANT_SKY_CLEAR) {
        uint64_t roll = plant_below(w, "plant-life.weather.sky", w->weather.changes, at, PLANT_MILLION);
        next = roll < PLANT_RAIN_BELOW ? PLANT_SKY_RAIN : roll < PLANT_SNOW_BELOW ? PLANT_SKY_SNOW : PLANT_SKY_STORM;
        length = between(w, "plant-life.weather.stormy", at, PLANT_STORMY_S);
    } else {
        length = between(w, "plant-life.weather.clear", at, PLANT_CLEAR_S);
    }
    w->weather.sky = next;
    ++w->weather.changes;
    w->weather.until = at + plant_seconds(length);
    plant_schedule(w, w->weather.until, PLANT_WEATHER, PLANT_NONE);
}

void plant_first_weather(struct plant_world *w) {
    w->weather.until = plant_seconds(between(w, "plant-life.weather.first", 0, PLANT_CLEAR_S));
    plant_schedule(w, w->weather.until, PLANT_WEATHER, PLANT_NONE);
}
