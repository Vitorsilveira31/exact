// game/fixtures/plant-life/src/published.rs
#include "published.h"

static uint32_t digit(const struct plant_world *w, plant_entity e, unsigned shift) {
    return (w->slots[(uint32_t)e].bagged.serial >> shift) & 255;
}

bool plant_harvest_order(const struct plant_world *w, plant_entity *out, uint32_t capacity) {
    uint32_t count = w->farm.bag;
    if (capacity < count || (count && !out))
        return false;
    uint32_t n = 0, top = 0;
    for (uint32_t i = 0; i < w->count; ++i) {
        const struct plant_slot *slot = &w->slots[i];
        if (slot->kind != PLANT_SLOT_BAGGED)
            continue;
        if (n == count)
            return false;
        out[n++] = slot->id;
        if (slot->bagged.serial > top)
            top = slot->bagged.serial;
    }
    if (n != count)
        return false;
    if (n < 2)
        return true;
    if (SIZE_MAX / n < sizeof *out)
        return false;
    size_t bytes = sizeof *out * n;
    plant_entity *scratch = w->host.resize(w->host.context, nullptr, 0, bytes);
    if (!scratch)
        return false;
    plant_entity *rows = out;
    for (unsigned shift = 0; shift < 32 && (top >> shift); shift += 8) {
        uint32_t at[257] = {};
        for (uint32_t i = 0; i < n; ++i)
            ++at[digit(w, rows[i], shift) + 1];
        for (unsigned i = 0; i < 256; ++i)
            at[i + 1] += at[i];
        plant_entity *placed = rows == out ? scratch : out;
        for (uint32_t i = 0; i < n; ++i)
            placed[at[digit(w, rows[i], shift)]++] = rows[i];
        rows = placed;
    }
    if (rows != out)
        for (uint32_t i = 0; i < n; ++i)
            out[i] = rows[i];
    w->host.resize(w->host.context, scratch, bytes, 0);
    return true;
}
