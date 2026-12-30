#include "hud.h"
#include "plant-life.h"

const struct plant_vec3 PLANT_BARREL = {-2.0f, 0.0f, 0.0f};

static uint32_t rounded(float x) {
    float n = game_round(x);
    if (!(n > 0)) return 0;
    return n >= 0x1p32f ? UINT32_MAX : (uint32_t)n;
}

struct plant_bearing plant_bearing(struct plant_vec3 delta) {
    float x = delta.x, z = delta.z;
    enum plant_dir dir;
    if (__builtin_fabsf(x) >= __builtin_fabsf(z))
        dir = x > 0 ? PLANT_DIR_EAST : PLANT_DIR_WEST;
    else
        dir = z > 0 ? PLANT_DIR_SOUTH : PLANT_DIR_NORTH;
    uint32_t metres = rounded(game_sqrt(x * x + z * z));
    return (struct plant_bearing){dir, metres ? metres : 1};
}

static struct plant_vec3 towards(struct plant_vec3 at, struct plant_vec3 target) {
    return (struct plant_vec3){target.x - at.x, 0, target.z - at.z};
}

bool plant_at_barrel(struct plant_vec3 at) {
    struct plant_vec3 d = towards(at, PLANT_BARREL);
    return d.x * d.x + d.z * d.z <= PLANT_BARREL_REACH * PLANT_BARREL_REACH;
}

uint32_t plant_grams(float weight) {
    return rounded(weight * 1000.0f);
}

struct plant_named plant_named_fruit(const struct plant_bagged *item) {
    return (struct plant_named){item->kind, plant_grams(item->weight), item->muts, item->fed};
}

static const struct plant_plant *plant_at_tile(const struct plant_world *w, struct plant_tile tile) {
    plant_entity id = plant_at(&w->plots, tile);
    return id == PLANT_NONE ? nullptr : plant_get_plant(w, id);
}

static float nearest(float along, float last) {
    float t = game_round(along / PLANT_TILE);
    return (t < 0 ? 0 : t > last ? last : t) * PLANT_TILE;
}

static uint32_t ripe_count(const struct plant_world *w, const struct plant_plant *p, uint64_t *until) {
    uint32_t ripe = 0;
    bool found = false;
    for (uint32_t i = 0; i < PLANT_MAX_SLOTS; i++) {
        if (p->fruits[i] == PLANT_NONE) continue;
        const struct plant_fruit *f = plant_get_fruit(w, p->fruits[i]);
        if (!f) continue;
        if (f->ripe) ripe++;
        if (until && (!found || f->ripe_at < *until)) *until = f->ripe_at;
        found = true;
    }
    return ripe;
}

struct plant_prompt plant_prompt(const struct plant_world *w, struct plant_vec3 at) {
    struct plant_tile tile;
    if (!plant_tile_at(w->plots.size, at, &tile)) {
        float last = w->plots.size ? w->plots.size - 1 : 0;
        struct plant_vec3 target = {nearest(at.x, last), 0, -nearest(-at.z, last)};
        return (struct plant_prompt){.tag = PLANT_PROMPT_RETURN,
                                     .way = plant_bearing(towards(at, target))};
    }
    const struct plant_plant *p = plant_at_tile(w, tile);
    if (!p) {
        if (w->farm.held < 0) return (struct plant_prompt){.tag = PLANT_PROMPT_BUY};
        uint8_t kind = (uint8_t)w->farm.held;
        return (struct plant_prompt){PLANT_PROMPT_PLANT, kind, .count = w->farm.seeds[kind]};
    }
    uint64_t until = p->planted + p->grow;
    if (p->stage < PLANT_MATURE)
        return (struct plant_prompt){PLANT_PROMPT_GROWING, p->kind, .until = until};
    uint32_t ripe = ripe_count(w, p, &until);
    if (ripe) return (struct plant_prompt){PLANT_PROMPT_HARVEST, p->kind, .count = ripe};
    return (struct plant_prompt){PLANT_PROMPT_FRUITING, p->kind, .until = until};
}

struct plant_planting plant_planting(const struct plant_world *w, struct plant_vec3 at) {
    const struct plant_plots *plots = &w->plots;
    struct plant_tile here;
    if (w->farm.held < 0 || !plant_tile_at(plots->size, at, &here) || plant_at(plots, here) == PLANT_NONE)
        return (struct plant_planting){.tag = PLANT_PLANTING_QUIET};
    if (plant_full(plots))
        return (struct plant_planting){
            .tag = plots->size < PLANT_MAX_SIZE ? PLANT_PLANTING_FULL : PLANT_PLANTING_MAXED,
        };

    struct plant_planting result = {};
    float best = 0;
    uint32_t order = 0;
    int cx = here.x, cz = here.z;
    for (int ring = 1; ring < plots->size; ring++) {
        // Bound the next ring by its inner edge, retaining ties for row order.
        float near = (float)(ring - 1) * PLANT_TILE;
        if (result.tag == PLANT_PLANTING_EMPTY && near * near > best) break;
        int left = cx > ring ? cx - ring : 0;
        int top = cz > ring ? cz - ring : 0;
        for (int z = top; z <= cz + ring && z < plots->size; z++) {
            for (int x = left; x <= cx + ring && x < plots->size; x++) {
                if (x != cx - ring && x != cx + ring && z != cz - ring && z != cz + ring) continue;
                struct plant_tile tile = {(uint16_t)x, (uint16_t)z};
                if (plant_at(plots, tile) != PLANT_NONE) continue;
                struct plant_vec3 d = towards(at, plant_tile_center(tile));
                float distance = d.x * d.x + d.z * d.z;
                uint32_t key = plant_plot_key(tile);
                if (result.tag != PLANT_PLANTING_EMPTY || distance < best || (distance == best && key < order)) {
                    best = distance;
                    order = key;
                    result.tag = PLANT_PLANTING_EMPTY;
                    result.tile = tile;
                }
            }
        }
    }
    if (result.tag == PLANT_PLANTING_EMPTY)
        result.way = plant_bearing(towards(at, plant_tile_center(result.tile)));
    return result;
}

struct plant_care plant_care(const struct plant_world *w, struct plant_vec3 at) {
    bool barrel = plant_at_barrel(at);
    struct plant_care care = {
        .at_barrel = barrel,
        .barrel = plant_bearing(towards(at, PLANT_BARREL)),
        .refill_ready = barrel && w->farm.water < PLANT_WATER,
    };
    care.has_plot = plant_tile_at(w->plots.size, at, &care.tile);
    if (!care.has_plot) return care;
    const struct plant_plant *p = plant_at_tile(w, care.tile);
    if (!p) return care;
    bool needs_water = plant_needs_water(w, p);
    care.has_crop = true;
    care.crop = p->kind;
    care.fed = plant_is_fed(w, p);
    care.water_ready = w->farm.water > 0 && needs_water;
    care.feed_ready = w->farm.food > 0 && plant_needs_feed(w, p);
    if (ripe_count(w, p, nullptr)) care.tended = PLANT_TENDED_RIPE;
    else if (care.fed) care.tended = PLANT_TENDED_FED;
    else if (!needs_water) care.tended = PLANT_TENDED_WATERED;
    else care.tended = PLANT_TENDED_GROWING;
    return care;
}

struct plant_hint plant_hint(const struct plant_world *w, struct plant_vec3 at) {
    const struct plant_farm *farm = &w->farm;
    const struct plant_order *order = plant_order(farm->orders);
    if (!order) return (struct plant_hint){.tag = PLANT_HINT_EXPLORE};
    uint8_t k = order->kind;
    if (farm->bag_kinds[k] >= order->count)
        return (struct plant_hint){.tag = PLANT_HINT_DELIVER, .kind = k};
    struct plant_tile tile;
    bool on_plot = plant_tile_at(w->plots.size, at, &tile);
    const struct plant_plant *p = on_plot ? plant_at_tile(w, tile) : nullptr;
    struct plant_hint hint = {.kind = k};
    if (p && p->kind == k) {
        hint.tag = plant_prompt(w, at).tag == PLANT_PROMPT_HARVEST
                       ? PLANT_HINT_HARVEST_HERE : PLANT_HINT_WAIT_HERE;
    } else if (farm->seeds[k]) {
        if (farm->held != k) hint.tag = PLANT_HINT_HOLD_SEED;
        else if (!on_plot) hint.tag = PLANT_HINT_WALK_ON;
        else if (p) {
            hint.tag = PLANT_HINT_MOVE;
            hint.other = p->kind;
        } else hint.tag = PLANT_HINT_PLANT_HERE;
    } else if (!w->shop.stock[k]) {
        hint.tag = PLANT_HINT_SOLD_OUT;
        hint.until = w->shop.next;
    } else if (farm->coins < plant_crop(k)->price) {
        hint.tag = PLANT_HINT_COSTS;
        hint.price = plant_crop(k)->price;
    } else hint.tag = PLANT_HINT_BUY;
    return hint;
}
