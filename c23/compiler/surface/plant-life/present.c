#include "present.h"
#include "plant-life.h"

struct plant_plant_look plant_plant_look(const struct plant_plant *p) {
    return (struct plant_plant_look){
        .kind = p->kind,
        .tile = p->tile,
        .stage = p->stage,
        .watered = p->watered,
        .fed = p->fed,
        .since = p->planted,
        .until = p->planted + p->grow,
    };
}

struct plant_fruit_look plant_fruit_look(const struct plant_fruit *f) {
    return (struct plant_fruit_look){
        .kind = f->kind,
        .slot = f->slot,
        .ripe = f->ripe,
        .muts = f->muts,
        .fed = f->fed,
        .size = game_sqrt(f->weight / plant_crop(f->kind)->weight),
        .since = f->set_at,
        .until = f->ripe_at,
    };
}

struct plant_bag_row plant_bag_row(const struct plant_bagged *item) {
    return (struct plant_bag_row){
        .serial = item->serial,
        .kind = item->kind,
        .grams = plant_grams(item->weight),
        .muts = item->muts,
        .fed = item->fed,
        .value = plant_value(item->kind, item->weight, item->muts),
    };
}

struct plant_gardener_look plant_gardener_look(const struct plant_gardener *g) {
    return (struct plant_gardener_look){
        .heading = g->heading,
        .stride = g->stride,
        .pace = g->pace,
        .gesture = g->gesture,
        .began = g->began,
        .grounded = g->position.y == 0.0f && g->velocity.y == 0.0f,
    };
}

struct plant_plot_hud plant_plot_hud(const struct plant_world *w, struct plant_vec3 at) {
    return (struct plant_plot_hud){
        .prompt = plant_prompt(w, at),
        .planting = plant_planting(w, at),
        .care = plant_care(w, at),
        .hint = plant_hint(w, at),
    };
}

struct plant_status plant_status(const struct plant_world *w) {
    const struct plant_farm *f = &w->farm;
    const struct plant_order *order = plant_order(f->orders);
    uint16_t size = w->plots.size;
    struct plant_status s = {
        .coins = f->coins,
        .earned = f->earned,
        .held = f->held,
        .water = f->water,
        .water_max = PLANT_WATER,
        .food = f->food,
        .food_max = PLANT_FOOD,
        .size = size,
        .has_expand_cost = size < PLANT_MAX_SIZE,
        .expand_cost = size < PLANT_MAX_SIZE ? plant_expand_cost(size) : 0,
        .orders = f->orders,
        .order = order,
        .carried = order ? f->bag_kinds[order->kind] : 0,
        .bag = f->bag,
        .bag_value = f->bag_value,
        .harvested = f->harvested,
        .census = w->census,
    };
    for (uint8_t k = 0; k < PLANT_KINDS; k++) s.seeds[k] = f->seeds[k];
    return s;
}

struct plant_timers plant_timers(const struct plant_world *w) {
    return (struct plant_timers){
        .sky = w->weather.sky,
        .sky_until = w->weather.until,
        .restock_at = w->shop.next,
        .restocks = w->shop.restocks,
    };
}

struct plant_shop_row plant_shop_row(const struct plant_world *w, uint8_t kind) {
    uint64_t price = plant_crop(kind)->price;
    return (struct plant_shop_row){
        .kind = kind,
        .price = price,
        .stock = w->shop.stock[kind],
        .owned = w->farm.seeds[kind],
        .affordable = w->farm.coins >= price,
        .held = w->farm.held == kind,
    };
}

struct plant_clock_look plant_clock_look(const struct plant_world *w) {
    uint64_t now = plant_now(w);
    uint64_t day = plant_seconds(PLANT_DAY_S);
    return (struct plant_clock_look){now, (float)((now % day + day / 12) % day) / (float)day};
}

static bool same_position(struct plant_vec3 a, struct plant_vec3 b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

static bool same_gardener(const struct plant_gardener *a, const struct plant_gardener *b) {
    return same_position(a->position, b->position) && same_position(a->velocity, b->velocity) &&
           a->heading == b->heading && a->stride == b->stride && a->pace == b->pace &&
           a->gesture == b->gesture && a->began == b->began && same_position(a->target, b->target);
}

static bool same_resources(const struct plant_world *w, const struct plant_previous *prev) {
    const struct plant_farm *a = &w->farm, *b = &prev->farm;
    if (a->coins != b->coins || a->earned != b->earned || a->held != b->held ||
        a->water != b->water || a->food != b->food || a->orders != b->orders ||
        a->bag != b->bag || a->bag_value != b->bag_value || a->harvested != b->harvested ||
        a->serial != b->serial || w->plots.size != prev->size || w->plots.count != prev->planted)
        return false;
    for (uint8_t k = 0; k < PLANT_KINDS; k++)
        if (a->seeds[k] != b->seeds[k] || a->bag_kinds[k] != b->bag_kinds[k] ||
            w->shop.stock[k] != prev->shop.stock[k])
            return false;
    return w->shop.next == prev->shop.next && w->shop.restocks == prev->shop.restocks &&
           w->weather.sky == prev->weather.sky && w->weather.until == prev->weather.until &&
           w->weather.changes == prev->weather.changes && w->census.plants == prev->census.plants &&
           w->census.fruit == prev->census.fruit && w->census.ripe == prev->census.ripe &&
           w->census.mutated == prev->census.mutated;
}

bool plant_gardener_and_status(const struct plant_world *w, const struct plant_presentation *out) {
    struct plant_previous *prev = out->previous;
    bool all = out->full || !prev || !prev->ready;
    bool global = all || !same_resources(w, prev);
    plant_entity id = plant_gardener_entity(w);
    bool changed = all || prev->gardener != id || !same_gardener(&w->gardener, &prev->g);
    if (id != PLANT_NONE) {
        if (out->gardener && changed) {
            struct plant_gardener_look look = plant_gardener_look(&w->gardener);
            if (!out->gardener(out->context, id, &look)) return false;
        }
        if (out->plot && (changed || global || w->dirty_count)) {
            struct plant_plot_hud plot = plant_plot_hud(w, w->gardener.position);
            if (!out->plot(out->context, id, &plot)) return false;
        }
    }
    if (global && out->status) {
        struct plant_status status = plant_status(w);
        if (!out->status(out->context, &status)) return false;
    }
    if (global && out->timers) {
        struct plant_timers timers = plant_timers(w);
        if (!out->timers(out->context, &timers)) return false;
    }
    if (global && out->shop) {
        for (uint8_t k = 0; k < PLANT_KINDS; k++) {
            struct plant_shop_row row = plant_shop_row(w, k);
            if (!out->shop(out->context, &row)) return false;
        }
    }
    uint64_t now = plant_now(w);
    if (out->clock && (all || prev->now != now)) {
        struct plant_clock_look clock = plant_clock_look(w);
        if (!out->clock(out->context, &clock)) return false;
    }
    if (prev) {
        prev->ready = true;
        prev->gardener = id;
        prev->g = w->gardener;
        prev->now = now;
        if (global) {
            prev->farm = w->farm;
            prev->shop = w->shop;
            prev->census = w->census;
            prev->weather = w->weather;
            prev->size = w->plots.size;
            prev->planted = w->plots.count;
        }
    }
    return true;
}

static const struct plant_slot *changed_slot(const struct plant_world *w, plant_entity id) {
    uint32_t index = (uint32_t)id;
    if (index >= w->count) return nullptr;
    const struct plant_slot *s = &w->slots[index];
    return s->id == id && s->kind != PLANT_SLOT_EMPTY ? s : nullptr;
}

static bool present_rows(const struct plant_world *w, const struct plant_presentation *out,
                         enum plant_slot_kind kind) {
    bool full = out->full || (out->previous && !out->previous->ready);
    uint32_t n = full ? w->count : w->dirty_count;
    for (uint32_t i = 0; i < n; i++) {
        const struct plant_slot *s = full ? &w->slots[i] : changed_slot(w, w->dirty[i]);
        if (!s || s->kind != kind) continue;
        if (kind == PLANT_SLOT_BAGGED) {
            struct plant_bag_row row = plant_bag_row(&s->bagged);
            if (!out->bag(out->context, s->id, &row)) return false;
        } else if (kind == PLANT_SLOT_PLANT) {
            struct plant_plant_look look = plant_plant_look(&s->plant);
            if (!out->plant(out->context, s->id, &look)) return false;
        } else if (kind == PLANT_SLOT_FRUIT) {
            struct plant_fruit_look look = plant_fruit_look(&s->fruit);
            if (!out->fruit(out->context, s->id, &look)) return false;
        }
    }
    return true;
}

bool plant_present_backpack(const struct plant_world *w, const struct plant_presentation *out) {
    return !out->bag || present_rows(w, out, PLANT_SLOT_BAGGED);
}

bool plant_present_garden(const struct plant_world *w, const struct plant_presentation *out) {
    if (out->plant && !present_rows(w, out, PLANT_SLOT_PLANT)) return false;
    if (out->fruit && !present_rows(w, out, PLANT_SLOT_FRUIT)) return false;
    return plant_gardener_and_status(w, out);
}

bool plant_present(const struct plant_world *w, const struct plant_presentation *out) {
    if (!w || w->failed || !out) return false;
    if (out->removed && !out->full) {
        for (uint32_t i = 0; i < w->dirty_count; i++) {
            plant_entity id = w->dirty[i];
            if (!changed_slot(w, id) && !out->removed(out->context, id)) return false;
        }
    }
    return plant_present_backpack(w, out) && plant_present_garden(w, out);
}
