// game/store/src/lib.rs and game/fixtures/plant-life/src/lib.rs
#include "internal.h"

void *plant_reserve(struct plant_world *w, void *block, uint32_t *capacity, uint32_t count, size_t size) {
    if (w->failed)
        return nullptr;
    if (count <= *capacity)
        return block;
    uint32_t room = *capacity ? *capacity : 16;
    while (room < count && room <= UINT32_MAX / 2)
        room *= 2;
    if (room < count || room > SIZE_MAX / size)
        room = count;
    if (room > SIZE_MAX / size) {
        w->failed = true;
        return nullptr;
    }
    void *next = w->host.resize(w->host.context, block, *capacity * size, room * size);
    if (!next) {
        w->failed = true;
        return nullptr;
    }
    *capacity = room;
    return next;
}

plant_entity *plant_scratch(struct plant_world *w, uint32_t count) {
    plant_entity *next = plant_reserve(w, w->scratch, &w->scratch_capacity, count, sizeof *next);
    if (next)
        w->scratch = next;
    return next;
}

static bool live(const struct plant_world *w, plant_entity e) {
    uint32_t index = (uint32_t)e;
    return index < w->count && w->slots[index].id == e && w->slots[index].kind != PLANT_SLOT_EMPTY;
}

void plant_dirty(struct plant_world *w, plant_entity e) {
    if (!live(w, e) || w->slots[(uint32_t)e].dirty)
        return;
    if (w->dirty_count == UINT32_MAX) {
        w->failed = true;
        return;
    }
    plant_entity *dirty = plant_reserve(w, w->dirty, &w->dirty_capacity, w->dirty_count + 1, sizeof *dirty);
    if (!dirty)
        return;
    w->dirty = dirty;
    dirty[w->dirty_count++] = e;
    w->slots[(uint32_t)e].dirty = true;
}

void plant_presented(struct plant_world *w) {
    for (uint32_t i = 0; i < w->dirty_count; ++i) {
        plant_entity e = w->dirty[i];
        if (live(w, e))
            w->slots[(uint32_t)e].dirty = false;
    }
    w->dirty_count = 0;
}

// Entity numbers address ripening draws. Always reuse the lowest available index.
plant_entity plant_spawn(struct plant_world *w, enum plant_slot_kind kind) {
    if (w->failed)
        return PLANT_NONE;
    uint32_t index = w->lowest;
    while (index < w->count && (w->slots[index].kind != PLANT_SLOT_EMPTY
                                || w->slots[index].id >> 32 == UINT32_MAX))
        ++index;
    if (index == UINT32_MAX) {
        w->failed = true;
        return PLANT_NONE;
    }
    plant_entity id;
    if (index == w->count) {
        struct plant_slot *slots = plant_reserve(w, w->slots, &w->capacity, index + 1, sizeof *slots);
        if (!slots)
            return PLANT_NONE;
        w->slots = slots;
        w->count++;
        id = index;
    } else {
        id = w->slots[index].id;
    }
    w->lowest = index + 1;
    w->slots[index] = (struct plant_slot){.id = id, .kind = kind};
    plant_dirty(w, id);
    return id;
}

void plant_despawn(struct plant_world *w, plant_entity e) {
    if (!live(w, e))
        return;
    plant_dirty(w, e);
    uint32_t index = (uint32_t)e;
    w->slots[index].kind = PLANT_SLOT_EMPTY;
    if (e >> 32 != UINT32_MAX)
        w->slots[index].id += UINT64_C(1) << 32;
    if (w->lowest > index)
        w->lowest = index;
}

plant_entity plant_spawn_bagged(struct plant_world *w, struct plant_bagged item) {
    plant_entity e = plant_spawn(w, PLANT_SLOT_BAGGED);
    if (e != PLANT_NONE)
        w->slots[(uint32_t)e].bagged = item;
    return e;
}

const struct plant_plant *plant_get_plant(const struct plant_world *w, plant_entity e) {
    return live(w, e) && w->slots[(uint32_t)e].kind == PLANT_SLOT_PLANT
        ? &w->slots[(uint32_t)e].plant : nullptr;
}

const struct plant_fruit *plant_get_fruit(const struct plant_world *w, plant_entity e) {
    return live(w, e) && w->slots[(uint32_t)e].kind == PLANT_SLOT_FRUIT
        ? &w->slots[(uint32_t)e].fruit : nullptr;
}

const struct plant_bagged *plant_get_bagged(const struct plant_world *w, plant_entity e) {
    return live(w, e) && w->slots[(uint32_t)e].kind == PLANT_SLOT_BAGGED
        ? &w->slots[(uint32_t)e].bagged : nullptr;
}

void plant_publish_cue(struct plant_world *w, struct plant_cue *cue) {
    if (w->failed)
        return;
    cue->tick = w->tick;
    plant_fold_cue(w, cue);
    if (w->host.cue)
        w->host.cue(w->host.context, cue);
}

void plant_emit_note(struct plant_world *w, struct plant_note note) {
    struct plant_cue cue = {.kind = PLANT_CUE_NOTE, .entity = PLANT_NONE, .note = note};
    plant_publish_cue(w, &cue);
}

void plant_emit(struct plant_world *w, enum plant_cue_kind kind, plant_entity e, struct plant_vec3 at) {
    struct plant_cue cue = {.kind = kind, .entity = e, .at = at};
    plant_publish_cue(w, &cue);
}

struct plant_world *plant_world_new(struct plant_runtime host, uint64_t seed, enum plant_placement placement) {
    if (!host.resize || (placement != PLANT_WORLD && placement != PLANT_CHILD))
        return nullptr;
    struct plant_world *w = host.resize(host.context, nullptr, 0, sizeof *w);
    if (!w)
        return nullptr;
    for (size_t i = 0; i < sizeof *w; ++i)
        ((unsigned char *)w)[i] = 0;
    w->host = host;
    w->seed = seed;
    w->clock.seed = plant_garden_seed(seed);
    w->placement = placement;
    w->shown = (struct plant_shown){.entity = PLANT_NONE, .smooth = true};
    w->style.entity = PLANT_NONE;
    plant_init_farm(w);
    plant_spawn(w, PLANT_SLOT_GARDENER);
    plant_restock(w, 0);
    plant_first_weather(w);
    plant_update_light(w, 0);
    if (w->failed) {
        plant_world_drop(w);
        return nullptr;
    }
    return w;
}

void plant_world_drop(struct plant_world *w) {
    if (!w)
        return;
    struct plant_runtime h = w->host;
    if (w->slots)
        h.resize(h.context, w->slots, w->capacity * sizeof *w->slots, 0);
    if (w->schedule.queue)
        h.resize(h.context, w->schedule.queue, w->schedule.capacity * sizeof *w->schedule.queue, 0);
    if (w->dirty)
        h.resize(h.context, w->dirty, w->dirty_capacity * sizeof *w->dirty, 0);
    if (w->scratch)
        h.resize(h.context, w->scratch, w->scratch_capacity * sizeof *w->scratch, 0);
    h.resize(h.context, w, sizeof *w, 0);
}
