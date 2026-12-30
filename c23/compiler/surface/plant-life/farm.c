// game/fixtures/plant-life/src/farm.rs
#include "plant-life.h"

void plant_init_farm(struct plant_world *w) {
    w->farm = (struct plant_farm){
        .coins = PLANT_START_COINS,
        .water = PLANT_WATER,
        .seeds = {1},
        .held = 0,
    };
    w->shop = (struct plant_shop){};
    w->plots.size = PLANT_START_SIZE;
    w->plots.count = 0;
    for (uint32_t i = 0; i < PLANT_MAX_SIZE * PLANT_MAX_SIZE; ++i)
        w->plots.tiles[i] = PLANT_NONE;
}

// A fixed stride keeps the occupied keys stable as the garden grows.
uint32_t plant_plot_key(struct plant_tile tile) {
    return (uint32_t)tile.z * PLANT_MAX_SIZE + tile.x;
}

bool plant_inside(const struct plant_plots *plots, struct plant_tile tile) {
    return tile.x < plots->size && tile.z < plots->size;
}

plant_entity plant_at(const struct plant_plots *plots, struct plant_tile tile) {
    return plant_inside(plots, tile) ? plots->tiles[plant_plot_key(tile)] : PLANT_NONE;
}

bool plant_full(const struct plant_plots *plots) {
    return plots->count >= (uint32_t)plots->size * plots->size;
}

void plant_clear_tile(struct plant_world *w, struct plant_tile tile) {
    if (plant_at(&w->plots, tile) != PLANT_NONE) {
        w->plots.tiles[plant_plot_key(tile)] = PLANT_NONE;
        --w->plots.count;
    }
}

static void plant_offer_order(struct plant_shop *shop, uint32_t orders) {
    const struct plant_order *order = plant_order(orders);
    if (order && !shop->stock[order->kind])
        shop->stock[order->kind] = 1;
}

void plant_restock(struct plant_world *w, uint64_t at) {
    struct plant_shop shop = {.next = at + plant_seconds(PLANT_RESTOCK_S),
                              .restocks = w->shop.restocks + 1};
    for (uint8_t kind = 0; kind < PLANT_KINDS; ++kind) {
        const struct plant_crop *c = plant_crop(kind);
        if (plant_below(w, "plant-life.shop.appear", kind, at, 1000) < c->appear)
            shop.stock[kind] = 1 + (uint32_t)plant_below(w, "plant-life.shop.stock", kind, at, c->max_stock);
    }
    plant_offer_order(&shop, w->farm.orders);
    w->shop = shop;
    plant_schedule(w, shop.next, PLANT_RESTOCK, PLANT_NONE);
}

static struct plant_note plant_crop_note(enum plant_what what, uint8_t kind, uint64_t coins) {
    return (struct plant_note){.what = what, .has_crop = true, .crop = kind, .coins = coins};
}

static struct plant_note plant_fruit_note(enum plant_what what, const struct plant_bagged *item, uint32_t n) {
    return (struct plant_note){.what = what, .count = n,
                               .coins = plant_value(item->kind, item->weight, item->muts),
                               .has_fruit = true, .fruit = plant_named_fruit(item)};
}

static struct plant_note plant_buy(struct plant_world *w, uint8_t kind) {
    if (kind >= PLANT_KINDS)
        return (struct plant_note){.what = PLANT_WHAT_NO_SUCH_SEED};
    if (!w->shop.stock[kind])
        return plant_crop_note(PLANT_WHAT_OUT_OF_STOCK, kind, 0);
    uint64_t price = plant_crop(kind)->price;
    if (w->farm.coins < price)
        return plant_crop_note(PLANT_WHAT_COSTS, kind, price);
    --w->shop.stock[kind];
    w->farm.coins -= price;
    ++w->farm.seeds[kind];
    if (w->farm.held < 0)
        w->farm.held = kind;
    return plant_crop_note(PLANT_WHAT_BOUGHT, kind, price);
}

static struct plant_note plant_hold(struct plant_world *w, uint8_t kind) {
    if (kind >= PLANT_KINDS)
        return (struct plant_note){.what = PLANT_WHAT_NO_SUCH_SEED};
    if (!w->farm.seeds[kind])
        return plant_crop_note(PLANT_WHAT_NO_SEEDS, kind, 0);
    w->farm.held = kind;
    return plant_crop_note(PLANT_WHAT_HOLDING, kind, 0);
}

static plant_entity plant_sow(struct plant_world *w, uint8_t kind, struct plant_tile tile, uint64_t now) {
    plant_entity id = plant_plant(w, kind, tile, now);
    if (id != PLANT_NONE) {
        w->plots.tiles[plant_plot_key(tile)] = id;
        ++w->plots.count;
    }
    return id;
}

static struct plant_note plant_held(struct plant_world *w, struct plant_tile tile) {
    struct plant_farm *farm = &w->farm;
    if (farm->held < 0)
        return (struct plant_note){.what = PLANT_WHAT_NO_SEED_IN_HAND};
    uint8_t kind = (uint8_t)farm->held;
    if (!farm->seeds[kind])
        return plant_crop_note(PLANT_WHAT_NO_SEEDS, kind, 0);
    plant_entity id = plant_sow(w, kind, tile, plant_now(w));
    if (id == PLANT_NONE)
        return (struct plant_note){.what = PLANT_WHAT_UNREADABLE};
    if (!--farm->seeds[kind]) {
        farm->held = -1;
        for (uint8_t k = 0; k < PLANT_KINDS; ++k) {
            if (farm->seeds[k]) {
                farm->held = k;
                break;
            }
        }
    }
    plant_gesture(w, PLANT_GESTURE_PLANT, plant_anchor(tile));
    plant_emit(w, PLANT_CUE_PLANTED, id, (struct plant_vec3){});
    return plant_crop_note(PLANT_WHAT_PLANTED, kind, 0);
}

static plant_entity plant_stow(struct plant_world *w, const struct plant_fruit *fruit,
                               struct plant_bagged *item) {
    struct plant_farm *farm = &w->farm;
    *item = (struct plant_bagged){.serial = farm->serial, .kind = fruit->kind, .weight = fruit->weight,
                                  .muts = fruit->muts, .fed = fruit->fed};
    plant_entity id = plant_spawn_bagged(w, *item);
    if (id != PLANT_NONE) {
        ++farm->serial;
        ++farm->harvested;
        ++farm->bag;
        ++farm->bag_kinds[item->kind];
        farm->bag_value += plant_value(item->kind, item->weight, item->muts);
    }
    return id;
}

// A single plant cues each pick. The whole garden shares one harvest note.
static uint32_t plant_harvest(struct plant_world *w, const plant_entity *fruits, uint32_t count,
                              struct plant_bagged *last) {
    uint64_t now = plant_now(w);
    uint32_t picked = 0;
    for (uint32_t i = 0; i < count; ++i) {
        struct plant_vec3 at = {};
        if (last)
            at = plant_world_position(w, fruits[i]);
        struct plant_fruit fruit;
        if (!plant_pick(w, fruits[i], now, &fruit))
            continue;
        struct plant_bagged item;
        plant_entity id = plant_stow(w, &fruit, &item);
        if (id == PLANT_NONE)
            break;
        if (last) {
            *last = item;
            plant_emit(w, PLANT_CUE_PICKED, id, at);
        }
        ++picked;
    }
    return picked;
}

static struct plant_note plant_act(struct plant_world *w) {
    struct plant_tile tile;
    if (!plant_tile_at(w->plots.size, w->gardener.position, &tile))
        return (struct plant_note){.what = PLANT_WHAT_OFF_THE_PLOTS};
    plant_entity id = plant_at(&w->plots, tile);
    if (id == PLANT_NONE)
        return plant_held(w, tile);

    const struct plant_plant *plant = plant_get_plant(w, id);
    plant_entity ripe[PLANT_MAX_SLOTS];
    uint32_t count = 0;
    for (uint32_t i = 0; i < PLANT_MAX_SLOTS; ++i) {
        plant_entity fruit = plant->fruits[i];
        const struct plant_fruit *f = plant_get_fruit(w, fruit);
        if (f && f->ripe)
            ripe[count++] = fruit;
    }
    if (count)
        plant_gesture(w, PLANT_GESTURE_HARVEST, plant_anchor(tile));
    struct plant_bagged last;
    uint32_t picked = plant_harvest(w, ripe, count, &last);
    if (!picked)
        return (struct plant_note){.what = PLANT_WHAT_NOTHING_RIPE};
    return plant_fruit_note(PLANT_WHAT_HARVESTED, &last, picked);
}

uint32_t plant_harvest_all(struct plant_world *w) {
    if (!w->census.ripe)
        return 0;
    // Picking can recycle an entity index for the fruit that replaces it.
    plant_entity *ripe = plant_scratch(w, w->census.ripe);
    if (!ripe)
        return 0;
    uint32_t count = 0;
    for (uint32_t i = 0; i < w->count; ++i) {
        const struct plant_slot *slot = &w->slots[i];
        if (slot->kind == PLANT_SLOT_FRUIT && slot->fruit.ripe)
            ripe[count++] = slot->id;
    }
    return plant_harvest(w, ripe, count, nullptr);
}

static bool plant_unstow(struct plant_world *w, plant_entity id, struct plant_bagged *item) {
    const struct plant_bagged *found = plant_get_bagged(w, id);
    if (!found)
        return false;
    *item = *found;
    plant_despawn(w, id);
    --w->farm.bag;
    --w->farm.bag_kinds[item->kind];
    w->farm.bag_value -= plant_value(item->kind, item->weight, item->muts);
    return true;
}

static uint64_t plant_sell_many(struct plant_world *w, const plant_entity *ids, uint32_t count) {
    uint64_t total = 0;
    for (uint32_t i = 0; i < count; ++i) {
        struct plant_bagged item;
        if (plant_unstow(w, ids[i], &item))
            total += plant_value(item.kind, item.weight, item.muts);
    }
    return total;
}

static struct plant_note plant_sell(struct plant_world *w, const plant_entity *fruit) {
    uint64_t total = 0;
    if (fruit) {
        struct plant_bagged item;
        if (!plant_unstow(w, *fruit, &item))
            return (struct plant_note){.what = PLANT_WHAT_FRUIT_GONE};
        total = plant_value(item.kind, item.weight, item.muts);
    } else if (w->farm.bag) {
        plant_entity *all = plant_scratch(w, w->farm.bag);
        if (!all)
            return (struct plant_note){.what = PLANT_WHAT_UNREADABLE};
        uint32_t count = 0;
        for (uint32_t i = 0; i < w->count; ++i) {
            if (w->slots[i].kind == PLANT_SLOT_BAGGED)
                all[count++] = w->slots[i].id;
        }
        total = plant_sell_many(w, all, count);
    }
    w->farm.coins += total;
    w->farm.earned += total;
    return (struct plant_note){.what = PLANT_WHAT_SOLD, .coins = total};
}

static struct plant_note plant_compost(struct plant_world *w, plant_entity id) {
    if (w->farm.food >= PLANT_FOOD)
        return (struct plant_note){.what = PLANT_WHAT_POUCH_FULL};
    struct plant_bagged item;
    if (!plant_unstow(w, id, &item))
        return (struct plant_note){.what = PLANT_WHAT_FRUIT_GONE};
    ++w->farm.food;
    return plant_fruit_note(PLANT_WHAT_COMPOSTED, &item, 0);
}

static struct plant_note plant_deliver(struct plant_world *w) {
    struct plant_farm *farm = &w->farm;
    const struct plant_order *order = plant_order(farm->orders);
    if (!order)
        return (struct plant_note){.what = PLANT_WHAT_ORDERS_DONE};
    struct plant_note result = plant_crop_note(PLANT_WHAT_BRING, order->kind, 0);
    result.count = order->count;
    if (farm->bag_kinds[order->kind] < order->count)
        return result;

    // Keep the earliest harvested items in the slots in which the scan selected them.
    plant_entity *chosen = plant_scratch(w, order->count);
    if (!chosen)
        return (struct plant_note){.what = PLANT_WHAT_UNREADABLE};
    uint32_t count = 0;
    for (uint32_t i = 0; i < w->count; ++i) {
        const struct plant_slot *slot = &w->slots[i];
        if (slot->kind != PLANT_SLOT_BAGGED || slot->bagged.kind != order->kind)
            continue;
        if (count < order->count) {
            chosen[count++] = slot->id;
            continue;
        }
        uint32_t latest = 0;
        for (uint32_t j = 1; j < count; ++j) {
            if (plant_get_bagged(w, chosen[j])->serial >= plant_get_bagged(w, chosen[latest])->serial)
                latest = j;
        }
        if (plant_get_bagged(w, chosen[latest])->serial > slot->bagged.serial)
            chosen[latest] = slot->id;
    }
    if (count < order->count)
        return result;
    result.what = PLANT_WHAT_DELIVERED;
    result.bonus = order->bonus;
    result.coins = order->bonus + plant_sell_many(w, chosen, count);
    farm->coins += result.coins;
    farm->earned += result.coins;
    ++farm->orders;
    plant_offer_order(&w->shop, farm->orders);
    return result;
}

void plant_resize(struct plant_world *w, uint16_t size) {
    if (size > PLANT_MAX_SIZE)
        size = PLANT_MAX_SIZE;
    if (size > w->plots.size)
        w->plots.size = size;
}

static struct plant_note plant_expand(struct plant_world *w) {
    uint16_t size = w->plots.size;
    if (size >= PLANT_MAX_SIZE)
        return (struct plant_note){.what = PLANT_WHAT_MAX_SIZE};
    uint64_t cost = plant_expand_cost(size);
    if (w->farm.coins < cost)
        return (struct plant_note){.what = PLANT_WHAT_EXPAND_COSTS, .coins = cost};
    w->farm.coins -= cost;
    plant_resize(w, size + PLANT_EXPAND_BY);
    return (struct plant_note){.what = PLANT_WHAT_EXPANDED, .count = size + PLANT_EXPAND_BY, .coins = cost};
}

#if PLANT_DEVELOPMENT
uint32_t plant_fill(struct plant_world *w, uint32_t n) {
    uint32_t plants = w->census.plants;
    uint32_t room = PLANT_MAX_SIZE * PLANT_MAX_SIZE;
    room = plants < room ? room - plants : 0;
    if (n > room)
        n = room;
    uint16_t need = 1;
    while (need < PLANT_MAX_SIZE && (uint32_t)need * need < plants + n)
        ++need;
    plant_resize(w, need);
    uint64_t now = plant_now(w);
    uint32_t planted = 0;
    for (uint16_t z = 0; z < w->plots.size; ++z) {
        for (uint16_t x = 0; x < w->plots.size; ++x) {
            if (planted == n)
                return planted;
            struct plant_tile tile = {x, z};
            if (plant_at(&w->plots, tile) != PLANT_NONE)
                continue;
            if (plant_sow(w, planted % PLANT_KINDS, tile, now) == PLANT_NONE)
                return planted;
            ++planted;
        }
    }
    return planted;
}
#endif

struct plant_note plant_away(struct plant_world *w, uint64_t ticks) {
    if (ticks > PLANT_MAX_AWAY || ticks > UINT64_MAX - w->clock.away
        || w->tick > UINT64_MAX - (w->clock.away + ticks))
        return (struct plant_note){.what = PLANT_WHAT_AWAY_TOO_LONG, .count = PLANT_MAX_AWAY};
    uint32_t before = w->census.ripe;
    w->clock.away += ticks;
    struct plant_ran ran = plant_run_due(w, plant_now(w));
    uint32_t after = w->census.ripe;
    return (struct plant_note){.what = PLANT_WHAT_AWAY, .count = ticks, .coins = ran.events,
                               .bonus = after > before ? after - before : 0};
}

static plant_entity plant_here(const struct plant_world *w) {
    struct plant_tile tile;
    if (!plant_tile_at(w->plots.size, w->gardener.position, &tile))
        return PLANT_NONE;
    return plant_at(&w->plots, tile);
}

static struct plant_note plant_water_here(struct plant_world *w) {
    if (!w->farm.water)
        return (struct plant_note){.what = PLANT_WHAT_CAN_EMPTY};
    plant_entity id = plant_here(w);
    const struct plant_plant *p = plant_get_plant(w, id);
    if (!p)
        return (struct plant_note){.what = PLANT_WHAT_STAND_TO_WATER};
    if (!plant_needs_water(w, p))
        return (struct plant_note){.what = PLANT_WHAT_ALREADY_WATERED};
    struct plant_vec3 at = plant_anchor(p->tile);
    uint8_t kind = p->kind;
    plant_water(w, id, plant_now(w));
    --w->farm.water;
    plant_gesture(w, PLANT_GESTURE_WATER, at);
    plant_emit(w, PLANT_CUE_WATERED, id, (struct plant_vec3){});
    return plant_crop_note(PLANT_WHAT_WATERED, kind, 0);
}

static struct plant_note plant_refill(struct plant_world *w) {
    struct plant_vec3 pos = w->gardener.position;
    if (!plant_at_barrel(pos)) {
        struct plant_vec3 delta = {PLANT_BARREL.x - pos.x, PLANT_BARREL.y - pos.y, PLANT_BARREL.z - pos.z};
        return (struct plant_note){.what = PLANT_WHAT_BARREL, .has_way = true, .way = plant_bearing(delta)};
    }
    if (w->farm.water == PLANT_WATER)
        return (struct plant_note){.what = PLANT_WHAT_CAN_FULL};
    w->farm.water = PLANT_WATER;
    plant_gesture(w, PLANT_GESTURE_REFILL, PLANT_BARREL);
    plant_emit(w, PLANT_CUE_REFILLED, PLANT_NONE, (struct plant_vec3){});
    return (struct plant_note){.what = PLANT_WHAT_REFILLED, .count = PLANT_WATER};
}

static struct plant_note plant_feed_here(struct plant_world *w) {
    if (!w->farm.food)
        return (struct plant_note){.what = PLANT_WHAT_NO_FOOD};
    plant_entity id = plant_here(w);
    const struct plant_plant *p = plant_get_plant(w, id);
    if (!p)
        return (struct plant_note){.what = PLANT_WHAT_STAND_TO_FEED};
    if (!plant_needs_feed(w, p))
        return (struct plant_note){.what = PLANT_WHAT_ALREADY_FED};
    struct plant_vec3 at = plant_anchor(p->tile);
    uint8_t kind = p->kind;
    plant_feed(w, id);
    --w->farm.food;
    plant_gesture(w, PLANT_GESTURE_FEED, at);
    plant_emit(w, PLANT_CUE_FED, id, (struct plant_vec3){});
    return plant_crop_note(PLANT_WHAT_FED, kind, 0);
}

static struct plant_note plant_run_command(struct plant_world *w, struct plant_command command) {
    switch (command.kind) {
    case PLANT_CMD_ACT:
        return plant_act(w);
    case PLANT_CMD_WATER:
        return plant_water_here(w);
    case PLANT_CMD_REFILL:
        return plant_refill(w);
    case PLANT_CMD_FEED:
        return plant_feed_here(w);
    case PLANT_CMD_BUY:
        return plant_buy(w, command.crop);
    case PLANT_CMD_HOLD:
        return plant_hold(w, command.crop);
    case PLANT_CMD_SELL:
        return plant_sell(w, &command.fruit);
    case PLANT_CMD_SELL_ALL:
        return plant_sell(w, nullptr);
    case PLANT_CMD_COMPOST:
        return plant_compost(w, command.fruit);
    case PLANT_CMD_DELIVER:
        return plant_deliver(w);
    case PLANT_CMD_HARVEST_ALL:
        return (struct plant_note){.what = PLANT_WHAT_HARVESTED_ALL, .count = plant_harvest_all(w)};
    case PLANT_CMD_EXPAND:
        return plant_expand(w);
    case PLANT_CMD_AWAY:
        return plant_away(w, command.ticks);
    }
    return (struct plant_note){.what = PLANT_WHAT_UNREADABLE};
}

void plant_apply(struct plant_world *w, struct plant_command command) {
    struct plant_note note = plant_run_command(w, command);
    if (!w->failed)
        plant_emit_note(w, note);
}

plant_entity plant_gardener_entity(const struct plant_world *w) {
    for (uint32_t i = 0; i < w->count; ++i) {
        if (w->slots[i].kind == PLANT_SLOT_GARDENER)
            return w->slots[i].id;
    }
    return PLANT_NONE;
}
