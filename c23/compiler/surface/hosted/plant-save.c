// game/core/src/save.rs and game/fixtures/plant-life/src/contract_hud.rs
#include "plant-save.h"
#include "plant-schema.h"
#include "lz.h"
#include "digest.h"
#include "../plant-life/internal.h"
#include <stdlib.h>
#include <string.h>

struct block {
    struct hosted_section section;
    uint8_t *owned;
    bool compact;
};

enum { ALLOCATOR = PT_BAGGED - 1 };

struct snapshot {
    uint64_t tick, seed;
    struct block blocks[PT_END];
    struct plant_sim_input input;
    uint64_t emitted;
};

static void header(struct codec *c, struct snapshot *s) {
    literal(c, "EXACT3GS");
    fixed(c, 5, 4);
    fixed(c, PLANT_LOGIC, 8);
    fixed(c, plant_balance_digest(), 8);
    fixed(c, PLANT_HZ, 4);
    fixed(c, name_id("exact.chance.mix64.1"), 8);
    plant_shape(c, PT_ARGS);
    fixed(c, PT_PLOTS - PT_BAGGED, 4);
    for (enum plant_type t = PT_BAGGED; t < PT_END; ++t) {
        if (t == PT_PLOTS)
            fixed(c, PT_END - PT_PLOTS, 4);
        fixed(c, name_id(plant_types[t].name), 8);
        uint64_t mode = bits(c, s->blocks[t].compact ? 2 : 0, 1);
        if (mode != 0 && mode != 2)
            c->failed = true;
        s->blocks[t].compact = mode == 2;
        plant_shape(c, t);
    }
    s->tick = bits(c, s->tick, 8);
    s->seed = bits(c, s->seed, 8);
    fixed(c, 9, 4);
    s->input.paused = flag(c, s->input.paused);
    s->input.placement = (enum plant_placement)bits(c, s->input.placement, 4);
    if (s->input.placement > PLANT_CHILD)
        c->failed = true;
    fixed(c, 0, 4);
    for (unsigned t = ALLOCATOR; t < PT_END; ++t)
        section(c, &s->blocks[t].section);
    section(c, &s->input.pending);
    for (unsigned i = 0; i < 2; ++i) {
        fixed(c, 4, 4);
        fixed(c, 0, 4);
    }
    s->emitted = bits(c, s->emitted, 8);
    fixed(c, 0, 4);
}

static uint8_t byte(struct codec *c, uint8_t v) {
    return (uint8_t)bits(c, v, 1);
}

static uint32_t word(struct codec *c, uint32_t v) {
    return (uint32_t)bits(c, v, 4);
}

static void vec(struct codec *c, struct plant_vec3 *v) {
    number(c, &v->x);
    number(c, &v->y);
    number(c, &v->z);
}

static plant_entity optional_entity(struct codec *c, plant_entity id) {
    return flag(c, id != PLANT_NONE) ? bits(c, id, 8) : PLANT_NONE;
}

static void counts(struct codec *c, uint32_t *values) {
    for (uint32_t i = 0; i < PLANT_KINDS; ++i)
        values[i] = word(c, values[i]);
}

static bool farm(struct codec *c, struct plant_farm *f) {
    f->coins = bits(c, f->coins, 8);
    f->water = byte(c, f->water);
    f->food = byte(c, f->food);
    counts(c, f->seeds);
    f->held = flag(c, f->held >= 0) ? (int16_t)byte(c, (uint8_t)f->held) : -1;
    f->harvested = bits(c, f->harvested, 8);
    f->earned = bits(c, f->earned, 8);
    f->orders = word(c, f->orders);
    f->bag = word(c, f->bag);
    f->bag_value = bits(c, f->bag_value, 8);
    counts(c, f->bag_kinds);
    f->serial = word(c, f->serial);
    return f->water <= PLANT_WATER && f->food <= PLANT_FOOD && f->held < PLANT_KINDS;
}

static bool plots(struct codec *c, const struct plant_plots *from, struct plant_plots *to) {
    uint32_t size = (uint32_t)bits(c, from->size, 2);
    uint32_t count = word(c, from->count);
    if (!size || size > PLANT_MAX_SIZE || count > size * size)
        return false;
    if (to) {
        to->size = (uint16_t)size;
        to->count = count;
        uint32_t previous = 0;
        for (uint32_t i = 0; i < count; ++i) {
            uint32_t key = word(c, 0);
            if ((i && key <= previous) || key % PLANT_MAX_SIZE >= size || key / PLANT_MAX_SIZE >= size)
                return false;
            previous = key;
            to->tiles[key] = bits(c, 0, 8);
            if (to->tiles[key] == PLANT_NONE)
                return false;
        }
    } else {
        for (uint32_t i = 0; i < size * PLANT_MAX_SIZE; ++i) {
            if (from->tiles[i] != PLANT_NONE) {
                fixed(c, i, 4);
                fixed(c, from->tiles[i], 8);
            }
        }
    }
    return !c->failed;
}

static int compare_events(const void *a, const void *b) {
    const struct plant_event *x = a, *y = b;
    if (x->at != y->at)
        return x->at < y->at ? -1 : 1;
    return (x->seq > y->seq) - (x->seq < y->seq);
}

static bool schedule(struct codec *c, const struct plant_schedule *s, struct plant_world *to) {
    uint32_t count = word(c, s->count);
    if (c->failed || count > (c->size - c->at) / 20)
        return false;
    struct plant_event *events = nullptr;
    if (to) {
        struct plant_schedule *out = &to->schedule;
        events = plant_reserve(to, out->queue, &out->capacity, count, sizeof *events);
        if (!events && count)
            return false;
        out->queue = events;
        out->count = count;
    } else if (c->write && count) {
        // A heap exposes only its first deadline. The saved map is fully ordered.
        events = malloc(count * sizeof *events);
        if (!events)
            return false;
        memcpy(events, s->queue, count * sizeof *events);
        qsort(events, count, sizeof *events, compare_events);
    }
    for (uint32_t i = 0; i < count; ++i) {
        struct plant_event e = to ? (struct plant_event){} : (events ? events : s->queue)[i];
        e.at = bits(c, e.at, 8);
        e.seq = bits(c, e.seq, 8);
        e.kind = (enum plant_event_kind)word(c, e.kind);
        if (e.kind == PLANT_GROW || e.kind == PLANT_RIPEN)
            e.entity = bits(c, e.entity, 8);
        else
            e.entity = PLANT_NONE;
        if (to) {
            if (c->failed || e.kind > PLANT_WEATHER || (i && compare_events(&events[i - 1], &e) >= 0))
                return false;
            events[i] = e;
        }
    }
    uint64_t seq = bits(c, s->seq, 8);
    uint64_t processed = bits(c, s->processed, 8);
    if (to) {
        to->schedule.seq = seq;
        to->schedule.processed = processed;
        for (uint32_t i = 0; i < count; ++i)
            if (events[i].seq > seq)
                return false;
    } else {
        free(events);
    }
    return !c->failed;
}

static bool resource(struct codec *c, unsigned t, const struct plant_world *w, struct plant_world *to) {
    fixed(c, 1, 1);
    switch (t) {
    case PT_PLOTS:
        return plots(c, &w->plots, to ? &to->plots : nullptr);
    case PT_FARM: {
        struct plant_farm value = w->farm;
        if (!farm(c, &value))
            return false;
        if (to)
            to->farm = value;
        break;
    }
    case PT_CLOCK: {
        uint64_t away = bits(c, w->clock.away, 8);
        uint64_t seed = bits(c, w->clock.seed, 8);
        if (away > UINT64_MAX - w->tick)
            return false;
        if (to)
            to->clock = (struct plant_clock){away, seed};
        break;
    }
    case PT_RULES: {
        // Placement in Rules survives later changes of the live arguments.
        uint32_t placement = word(c, w->placement);
        if (placement > PLANT_CHILD)
            return false;
        if (to)
            to->placement = (enum plant_placement)placement;
        fixed(c, 0, 4);
        break;
    }
    case PT_WEATHER: {
        struct plant_weather value = w->weather;
        value.sky = (enum plant_sky)word(c, value.sky);
        value.until = bits(c, value.until, 8);
        value.changes = word(c, value.changes);
        if (value.sky > PLANT_SKY_STORM)
            return false;
        if (to)
            to->weather = value;
        break;
    }
    case PT_SHOP: {
        struct plant_shop value = w->shop;
        counts(c, value.stock);
        value.next = bits(c, value.next, 8);
        value.restocks = word(c, value.restocks);
        if (to)
            to->shop = value;
        break;
    }
    case PT_CENSUS: {
        struct plant_census value = w->census;
        value.plants = word(c, value.plants);
        value.fruit = word(c, value.fruit);
        value.ripe = word(c, value.ripe);
        value.mutated = word(c, value.mutated);
        if (to)
            to->census = value;
        break;
    }
    case PT_SCHEDULE:
        return schedule(c, &w->schedule, to);
    default:
        return false;
    }
    return !c->failed;
}

struct relation {
    plant_entity parent, prev, next, first, last;
};

static plant_entity child(const struct plant_plant *p, uint8_t index) {
    if (index >= p->child_count || index >= PLANT_MAX_SLOTS || p->child_order[index] >= PLANT_MAX_SLOTS)
        return PLANT_NONE;
    return p->fruits[p->child_order[index]];
}

static struct relation relation_of(const struct plant_world *w, const struct plant_slot *slot) {
    struct relation row = {PLANT_NONE, PLANT_NONE, PLANT_NONE, PLANT_NONE, PLANT_NONE};
    if (slot->kind == PLANT_SLOT_PLANT) {
        const struct plant_plant *p = &slot->plant;
        row.first = child(p, 0);
        row.last = child(p, p->child_count - 1);
    } else {
        row.parent = slot->fruit.plant;
        const struct plant_plant *p = plant_get_plant(w, row.parent);
        for (uint8_t i = 0; p && i < p->child_count; ++i) {
            if (child(p, i) == slot->id) {
                if (i)
                    row.prev = child(p, i - 1);
                if (i + 1 < p->child_count)
                    row.next = child(p, i + 1);
                break;
            }
        }
    }
    return row;
}

// A regrowing crop attaches its replacement at the end, independent of its slot.
static bool restore_relations(struct plant_world *w, const struct relation *links) {
    uint32_t linked = 0;
    for (uint32_t i = 0; i < w->count; ++i) {
        struct plant_slot *s = &w->slots[i];
        if (s->kind != PLANT_SLOT_PLANT)
            continue;
        struct plant_plant *p = &s->plant;
        unsigned expected = 0;
        for (unsigned j = 0; j < PLANT_MAX_SLOTS; ++j)
            expected += p->fruits[j] != PLANT_NONE;
        if (!expected)
            continue;
        const struct relation *parent = &links[i];
        if (parent->parent != PLANT_NONE || parent->prev != PLANT_NONE || parent->next != PLANT_NONE)
            return false;
        plant_entity prev = PLANT_NONE;
        plant_entity id = parent->first;
        while (id != PLANT_NONE) {
            const struct plant_fruit *f = plant_get_fruit(w, id);
            if (!f || f->plant != s->id || p->child_count >= expected || p->fruits[f->slot] != id)
                return false;
            const struct relation *link = &links[(uint32_t)id];
            if (link->parent != s->id || link->prev != prev
                || link->first != PLANT_NONE || link->last != PLANT_NONE)
                return false;
            p->child_order[p->child_count++] = f->slot;
            prev = id;
            id = link->next;
        }
        if (p->child_count != expected || prev != parent->last)
            return false;
        linked += p->child_count;
    }
    return linked == w->census.fruit;
}

static bool in_column(const struct plant_world *w, const struct plant_slot *s, unsigned t) {
    switch (t) {
    case PT_BAGGED: return s->kind == PLANT_SLOT_BAGGED;
    case PT_PLANT: return s->kind == PLANT_SLOT_PLANT;
    case PT_FRUIT: return s->kind == PLANT_SLOT_FRUIT;
    case PT_GARDENER: return s->kind == PLANT_SLOT_GARDENER;
    case PT_SHOWN: return s->kind == PLANT_SLOT_SHOWN;
    case PT_STYLE: return s->kind == PLANT_SLOT_STYLE;
    case PT_LINKS:
        if (w->placement != PLANT_CHILD)
            return false;
        if (s->kind == PLANT_SLOT_PLANT) {
            for (unsigned j = 0; j < PLANT_MAX_SLOTS; ++j)
                if (s->plant.fruits[j] != PLANT_NONE)
                    return true;
        }
        return s->kind == PLANT_SLOT_FRUIT;
    case PT_TRANSFORM:
        return s->kind == PLANT_SLOT_PLANT || s->kind == PLANT_SLOT_FRUIT || s->kind == PLANT_SLOT_GARDENER;
    default: return s->kind != PLANT_SLOT_EMPTY;
    }
}

static bool runs(struct codec *c, const struct plant_world *w, struct plant_world *to, unsigned t) {
    uint32_t count = 0;
    size_t offset = c->at;
    uint32_t expected = word(c, 0);
    if (to) {
        if (expected > w->count)
            return false;
        uint32_t end = 0;
        for (uint32_t i = 0; i < expected; ++i) {
            uint32_t key = word(c, 0);
            uint32_t n = word(c, 0);
            if (!n || key >= w->count || n > w->count - key || (i && key <= end))
                return false;
            end = key + n;
            for (uint32_t j = key; j < end; ++j) {
                struct plant_slot *s = &to->slots[j];
                if (t == ALLOCATOR) {
                    if (s->id >> 32 == UINT32_MAX)
                        return false;
                    s->dirty = true;
                } else if (t == PT_TRANSFORM || t == PT_LINKS) {
                    if (!in_column(w, s, t))
                        return false;
                    ++count;
                } else {
                    if (s->kind != PLANT_SLOT_EMPTY || !s->dirty)
                        return false;
                    switch (t) {
                    case PT_BAGGED: s->kind = PLANT_SLOT_BAGGED; break;
                    case PT_PLANT: s->kind = PLANT_SLOT_PLANT; break;
                    case PT_FRUIT: s->kind = PLANT_SLOT_FRUIT; break;
                    case PT_GARDENER:
                        if (j != 0)
                            return false;
                        s->kind = PLANT_SLOT_GARDENER;
                        break;
                    case PT_SHOWN:
                        if (w->shown.entity != PLANT_NONE)
                            return false;
                        s->kind = PLANT_SLOT_SHOWN;
                        to->shown.entity = s->id;
                        break;
                    case PT_STYLE:
                        if (w->style.entity != PLANT_NONE)
                            return false;
                        s->kind = PLANT_SLOT_STYLE;
                        to->style.entity = s->id;
                        break;
                    default: return false;
                    }
                }
            }
        }
        if (t == PT_TRANSFORM || t == PT_LINKS) {
            for (uint32_t i = 0; i < w->count; ++i)
                if (in_column(w, &w->slots[i], t))
                    --count;
        }
        return !c->failed && count == 0;
    }
    uint32_t i = 0;
    while (i < w->count) {
        if (!in_column(w, &w->slots[i], t)) {
            ++i;
            continue;
        }
        uint32_t start = i++;
        while (i < w->count && in_column(w, &w->slots[i], t))
            ++i;
        fixed(c, start, 4);
        fixed(c, i - start, 4);
        ++count;
    }
    struct codec back = *c;
    back.at = offset;
    fixed(&back, count, 4);
    return !c->failed && !back.failed;
}

static bool allocator(struct codec *c, const struct plant_world *w, struct plant_world *to) {
    uint32_t count = word(c, w->count);
    fixed(c, 1, 4);
    fixed(c, 0, 4);
    fixed(c, count, 4);
    if (c->failed || !count || count > (c->size - c->at) / 4)
        return false;
    if (to) {
        struct plant_slot *slots = plant_reserve(to, to->slots, &to->capacity, count, sizeof *slots);
        if (!slots)
            return false;
        to->slots = slots;
        to->count = count;
        to->dirty_count = 0;
        to->lowest = 0;
    }
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t generation = word(c, to ? 0 : (uint32_t)(w->slots[i].id >> 32));
        if (to)
            to->slots[i] = (struct plant_slot){.id = (uint64_t)generation << 32 | i};
    }
    return runs(c, w, to, ALLOCATOR);
}

static bool row(struct codec *c, unsigned t, const struct plant_world *w, struct plant_world *to,
                uint32_t i, struct relation *links) {
    const struct plant_slot *s = &w->slots[i];
    switch (t) {
    case PT_BAGGED: {
        struct plant_bagged item = to ? (struct plant_bagged){} : s->bagged;
        item.serial = word(c, item.serial);
        item.kind = byte(c, item.kind);
        number(c, &item.weight);
        item.muts = byte(c, item.muts);
        item.fed = flag(c, item.fed);
        if (item.kind >= PLANT_KINDS || !__builtin_isfinite(item.weight) || item.weight <= 0)
            return false;
        if (to)
            to->slots[i].bagged = item;
        break;
    }
    case PT_PLANT: {
        struct plant_plant p = to ? (struct plant_plant){} : s->plant;
        p.kind = byte(c, p.kind);
        p.tile.x = (uint16_t)bits(c, p.tile.x, 2);
        p.tile.z = (uint16_t)bits(c, p.tile.z, 2);
        p.planted = bits(c, p.planted, 8);
        p.grow = bits(c, p.grow, 8);
        p.stage = byte(c, p.stage);
        p.watered = flag(c, p.watered);
        p.fed = flag(c, p.fed);
        for (unsigned j = 0; j < PLANT_MAX_SLOTS; ++j)
            p.fruits[j] = optional_entity(c, p.fruits[j]);
        if (p.kind >= PLANT_KINDS || p.stage > PLANT_MATURE)
            return false;
        if (to)
            to->slots[i].plant = p;
        break;
    }
    case PT_FRUIT: {
        struct plant_fruit f = to ? (struct plant_fruit){} : s->fruit;
        f.kind = byte(c, f.kind);
        f.plant = bits(c, f.plant, 8);
        f.slot = byte(c, f.slot);
        f.set_at = bits(c, f.set_at, 8);
        f.ripe_at = bits(c, f.ripe_at, 8);
        f.ripe = flag(c, f.ripe);
        f.watered = flag(c, f.watered);
        f.fed = flag(c, f.fed);
        number(c, &f.weight);
        f.muts = byte(c, f.muts);
        if (f.kind >= PLANT_KINDS || f.slot >= plant_crop(f.kind)->slots
            || !__builtin_isfinite(f.weight) || f.weight <= 0)
            return false;
        if (to)
            to->slots[i].fruit = f;
        break;
    }
    case PT_LINKS: {
        struct relation r = to ? (struct relation){} : relation_of(w, s);
        r.parent = optional_entity(c, r.parent);
        r.prev = optional_entity(c, r.prev);
        r.next = optional_entity(c, r.next);
        r.first = optional_entity(c, r.first);
        r.last = optional_entity(c, r.last);
        if (to)
            links[i] = r;
        break;
    }
    case PT_GARDENER: {
        struct plant_gardener g = w->gardener;
        vec(c, &g.velocity);
        number(c, &g.heading);
        number(c, &g.stride);
        number(c, &g.pace);
        g.gesture = (enum plant_gesture)word(c, g.gesture);
        g.began = bits(c, g.began, 8);
        vec(c, &g.target);
        if (g.gesture > PLANT_GESTURE_REFILL)
            return false;
        if (to)
            to->gardener = g;
        break;
    }
    case PT_TRANSFORM: {
        struct plant_vec3 pos = w->placement == PLANT_CHILD && s->kind == PLANT_SLOT_FRUIT
            ? plant_fruit_offset(s->fruit.kind, s->fruit.slot) : plant_world_position(w, s->id);
        vec(c, &pos);
        if (!__builtin_isfinite(pos.x) || !__builtin_isfinite(pos.y) || !__builtin_isfinite(pos.z))
            return false;
        if (to && s->kind == PLANT_SLOT_GARDENER)
            to->gardener.position = pos;
        for (unsigned j = 0; j < 7; ++j)
            fixed(c, j < 3 ? 0 : UINT32_C(0x3f800000), 4);
        break;
    }
    case PT_SHOWN: {
        struct plant_shown value = w->shown;
        value.first = word(c, value.first);
        value.overview = flag(c, value.overview);
        value.smooth = flag(c, value.smooth);
        if (to)
            to->shown = value;
        break;
    }
    case PT_STYLE: {
        struct plant_style style = w->style;
        style.look = byte(c, style.look);
        style.closeup = flag(c, style.closeup);
        if (to)
            to->style = style;
        break;
    }
    default:
        return false;
    }
    return !c->failed;
}

static bool block_body(struct codec *c, unsigned t, const struct plant_world *w, struct plant_world *to) {
    if (t == ALLOCATOR)
        return allocator(c, w, to);
    if (t >= PT_PLOTS)
        return resource(c, t, w, to);
    if (!runs(c, w, to, t))
        return false;
    struct relation *links = nullptr;
    if (to && t == PT_LINKS && w->placement == PLANT_CHILD) {
        links = calloc(w->count, sizeof *links);
        if (!links)
            return false;
    }
    bool ok = true;
    for (uint32_t i = 0; i < w->count && ok; ++i) {
        if (in_column(w, &w->slots[i], t))
            ok = row(c, t, w, to, i, links);
    }
    if (ok && links)
        ok = restore_relations(to, links);
    free(links);
    return ok;
}

static bool pack_block(struct block *block, unsigned t, const struct plant_world *w) {
    struct codec measure = {.size = HOSTED_LZ_MAX_DECODED};
    if (!block_body(&measure, t, w, nullptr) || measure.failed)
        return false;
    struct codec c = {.write = malloc(measure.at), .size = measure.at};
    if (!c.write)
        return false;
    block->owned = c.write;
    if (!block_body(&c, t, w, nullptr) || c.failed || c.at != c.size)
        return false;
    block->section = (struct hosted_section){c.write, c.size};
    if (t != ALLOCATOR && c.size >= HOSTED_LZ_MIN_BYTES) {
        uint8_t *packed = malloc(c.size);
        if (!packed)
            return false;
        size_t size = hosted_lz_compress(c.write, c.size, packed, c.size);
        if (size) {
            free(block->owned);
            block->owned = packed;
            block->section = (struct hosted_section){packed, size};
            block->compact = true;
        } else {
            free(packed);
        }
    }
    return true;
}

static bool read_block(const struct block *block, unsigned t, struct plant_world *w) {
    struct codec c = {.read = block->section.bytes, .size = block->section.size};
    uint8_t *raw = nullptr;
    if (block->compact) {
        if (c.size < 4)
            return false;
        size_t size = plant_u32(c.read), length;
        if (!size || size > HOSTED_LZ_MAX_DECODED)
            return false;
        raw = malloc(size);
        if (!raw || !hosted_lz_decompress(c.read, c.size, raw, size, &length) || length != size) {
            free(raw);
            return false;
        }
        c.read = raw;
        c.size = length;
    }
    bool ok = block_body(&c, t, w, w) && !c.failed && c.at == c.size;
    free(raw);
    return ok;
}

// Rebuild the free list and cross-check the materialized counters before a command uses them.
static bool check_rows(struct plant_world *w) {
    if (w->slots[0].kind != PLANT_SLOT_GARDENER || w->slots[0].id != 0)
        return false;
    struct plant_census counts = {};
    uint32_t bag = 0, kinds[PLANT_KINDS] = {};
    uint64_t total = 0;
    w->lowest = w->count;
    for (uint32_t i = 0; i < w->count; ++i) {
        struct plant_slot *s = &w->slots[i];
        if (s->dirty != (s->kind != PLANT_SLOT_EMPTY))
            return false;
        if (s->kind == PLANT_SLOT_EMPTY) {
            if (w->lowest == w->count && (s->id >> 32) != UINT32_MAX)
                w->lowest = i;
            continue;
        }
        if (s->kind == PLANT_SLOT_PLANT) {
            ++counts.plants;
            if (plant_at(&w->plots, s->plant.tile) != s->id)
                return false;
            for (uint32_t j = 0; j < PLANT_MAX_SLOTS; ++j) {
                if (s->plant.fruits[j] == PLANT_NONE)
                    continue;
                const struct plant_fruit *f = plant_get_fruit(w, s->plant.fruits[j]);
                if (!f || f->plant != s->id || f->slot != j)
                    return false;
            }
        } else if (s->kind == PLANT_SLOT_FRUIT) {
            const struct plant_fruit *f = &s->fruit;
            const struct plant_plant *p = plant_get_plant(w, f->plant);
            if (!p || p->kind != f->kind || p->fruits[f->slot] != s->id)
                return false;
            ++counts.fruit;
            counts.ripe += f->ripe;
            counts.mutated += f->ripe && f->muts;
        } else if (s->kind == PLANT_SLOT_BAGGED) {
            ++bag;
            ++kinds[s->bagged.kind];
            total += plant_value(s->bagged.kind, s->bagged.weight, s->bagged.muts);
        }
        s->dirty = false;
        plant_dirty(w, s->id);
    }
    if (w->failed || total != w->farm.bag_value || bag != w->farm.bag || counts.plants != w->plots.count)
        return false;
    for (uint32_t i = 0; i < PLANT_KINDS; ++i)
        if (kinds[i] != w->farm.bag_kinds[i])
            return false;
    return counts.plants == w->census.plants && counts.fruit == w->census.fruit
        && counts.ripe == w->census.ripe && counts.mutated == w->census.mutated;
}

// PlayerSettings::new(Some(drawn::bindings())). The custom record callback owns
// the HUD, so the publication map contains no per-field entries.
static const uint8_t settings[] =
    "EXACT3PS\001\001\113\001\000\000"
    "p0 action south ArrowDown\n"
    "p0 action west ArrowLeft\n"
    "p0 action east ArrowRight\n"
    "p0 action north ArrowUp\n"
    "p0 action closeup KeyC\n"
    "p0 action act KeyE\n"
    "p0 action feed KeyF\n"
    "p0 action smooth KeyG\n"
    "p0 action water KeyQ\n"
    "p0 action refill KeyR\n"
    "p0 action look KeyV\n"
    "p0 action overview KeyZ\n"
    "p0 action jump Space\n"
    "p0 composite move KeyW KeyS KeyA KeyD\n"
    "\000\000\000\000";
static_assert(sizeof settings - 1 == 18 + 331);
static const uint8_t record[] = "{}";

bool plant_sim_save(const struct plant_world *world, struct plant_sim_input input,
                    uint8_t **out, size_t *len) {
    if (!world || world->failed || !out || !len || !input.pending.bytes || input.pending.size < 16)
        return false;
    struct snapshot s = {.tick = world->tick, .seed = world->seed,
                         .emitted = world->emitted, .input = input};
    bool ok = true;
    for (unsigned t = ALLOCATOR; ok && t < PT_END; ++t)
        ok = pack_block(&s.blocks[t], t, world);
    struct codec measure = {.size = UINT32_MAX};
    if (ok)
        header(&measure, &s);
    uint8_t *simulation = ok && !measure.failed ? malloc(measure.at) : nullptr;
    if (simulation) {
        struct codec c = {.write = simulation, .size = measure.at};
        header(&c, &s);
        ok = !c.failed && c.at == c.size;
    }
    for (unsigned t = ALLOCATOR; t < PT_END; ++t)
        free(s.blocks[t].owned);
    if (!ok || !simulation) {
        free(simulation);
        return false;
    }
    *out = simulation;
    *len = measure.at;
    return true;
}

bool plant_save(const struct plant_world *world, uint64_t since, uint64_t returning,
                uint8_t least_origin, bool focused, const uint8_t *queue, size_t queue_len,
                struct hosted_section pending, uint8_t **out, size_t *len) {
    uint8_t *simulation;
    size_t size;
    if (!world)
        return false;
    struct plant_sim_input input = {
        .pending = pending, .placement = world->placement,
    };
    if (!plant_sim_save(world, input, &simulation, &size))
        return false;
    struct hosted_save save = {
        .since = since,
        .returning = returning,
        .least_origin = least_origin,
        .focused = focused,
        .simulation = {simulation, size},
        .settings = {settings, sizeof settings - 1},
        .queue = {queue, queue_len},
        .record = {record, sizeof record - 1},
    };
    bool ok = hosted_pack(&save, out, len);
    free(simulation);
    return ok;
}

struct plant_world *plant_restore(struct plant_runtime host, const uint8_t *bytes, size_t len,
                                  uint64_t *since, uint64_t *returning, uint8_t *least_origin,
                                  bool *focused, const uint8_t **queue, size_t *queue_len,
                                  struct hosted_section *pending) {
    struct hosted_save save;
    if (!since || !returning || !least_origin || !focused || !queue || !queue_len || !pending
        || !hosted_unpack(bytes, len, &save)
        || save.settings.size != sizeof settings - 1 || memcmp(save.settings.bytes, settings, sizeof settings - 1)
        || save.record.size != sizeof record - 1 || memcmp(save.record.bytes, record, sizeof record - 1))
        return nullptr;
    struct plant_sim_input input;
    struct plant_world *w = plant_sim_restore(host, save.simulation, &input);
    if (!w)
        return nullptr;
    if (input.paused || input.placement != w->placement) {
        plant_world_drop(w);
        return nullptr;
    }
    *since = save.since;
    *returning = save.returning;
    *least_origin = save.least_origin;
    *focused = save.focused;
    *queue = save.queue.bytes;
    *queue_len = save.queue.size;
    *pending = input.pending;
    return w;
}

struct plant_world *plant_sim_restore(struct plant_runtime host, struct hosted_section data,
                                      struct plant_sim_input *input) {
    if (!data.bytes || !input)
        return nullptr;
    struct snapshot s = {};
    struct codec c = {.read = data.bytes, .size = data.size};
    header(&c, &s);
    if (c.failed || c.at != c.size || s.input.pending.size < 16)
        return nullptr;
    struct plant_world *w = plant_world_new(host, s.seed, s.input.placement);
    if (!w)
        return nullptr;
    w->tick = s.tick;
    w->emitted = s.emitted;
    // Read entity data before links, so a child can verify its parent's fruit slot.
    bool ok = true;
    for (unsigned t = ALLOCATOR; ok && t < PT_END; ++t) {
        if (t != PT_LINKS && t != PT_TRANSFORM)
            ok = read_block(&s.blocks[t], t, w);
    }
    if (!ok || !check_rows(w) || !read_block(&s.blocks[PT_LINKS], PT_LINKS, w)
        || !read_block(&s.blocks[PT_TRANSFORM], PT_TRANSFORM, w)) {
        plant_world_drop(w);
        return nullptr;
    }
    plant_update_light(w, 0);
    *input = s.input;
    return w;
}

static uint64_t allocator_hash(const struct plant_world *w) {
    uint64_t generations = 0, alive = 0;
    for (uint32_t i = 0; i < w->count; ++i) {
        uint8_t bytes[4];
        struct codec c = {.write = bytes, .size = sizeof bytes};
        fixed(&c, w->slots[i].id >> 32, sizeof bytes);
        generations += row_hash(i, bytes, c.at);
        if (w->slots[i].kind != PLANT_SLOT_EMPTY)
            alive += row_hash(i, nullptr, 0);
    }
    struct digest h = begin_digest();
    add_word(&h, w->count);
    add_word(&h, column_root("exact.generations", generations));
    add_word(&h, column_root("exact.alive", alive));
    return finish_digest(&h);
}

static uint64_t mix(uint64_t x) {
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    return x ^ (x >> 31);
}

static uint64_t resource_hash(const struct plant_world *w, unsigned t) {
    uint8_t bytes[192];
    uint64_t sum = 0;
    if (t == PT_PLOTS) {
        for (uint32_t i = 0; i < w->plots.size * PLANT_MAX_SIZE; ++i) {
            if (w->plots.tiles[i] == PLANT_NONE)
                continue;
            struct codec c = {.write = bytes, .size = sizeof bytes};
            fixed(&c, i, 4);
            fixed(&c, w->plots.tiles[i], 8);
            sum += row_hash(c.at, bytes, c.at);
        }
        return sum ^ (w->plots.size * UINT64_C(0x9e3779b97f4a7c15));
    }
    if (t == PT_SCHEDULE) {
        const struct plant_schedule *s = &w->schedule;
        for (uint32_t i = 0; i < s->count; ++i) {
            struct codec c = {.write = bytes, .size = sizeof bytes};
            const struct plant_event *e = &s->queue[i];
            fixed(&c, e->at, 8);
            fixed(&c, e->seq, 8);
            fixed(&c, e->kind, 4);
            if (e->kind == PLANT_GROW || e->kind == PLANT_RIPEN)
                fixed(&c, e->entity, 8);
            sum += row_hash(c.at, bytes, c.at);
        }
        return mix(sum ^ mix(s->seq) ^ game_hash_rotate(mix(s->processed), 17));
    }
    struct codec c = {.write = bytes, .size = sizeof bytes};
    return resource(&c, t, w, nullptr) && !c.failed ? row_hash(c.at, bytes, c.at) : 0;
}

uint64_t plant_sim_hash(const struct plant_world *w, struct plant_sim_input input) {
    struct digest h = begin_digest();
    add_word(&h, w->tick);
    add_word(&h, PLANT_HZ);
    add_word(&h, w->seed);
    add_word(&h, name_id("exact.chance.mix64.1"));
    uint8_t args[9] = {input.paused, (uint8_t)input.placement};
    add_word(&h, sizeof args);
    add_bytes(&h, args, sizeof args);
    add_word(&h, allocator_hash(w));
    for (unsigned t = PT_PLOTS; t < PT_END; ++t) {
        add_word(&h, name_id(plant_types[t].name));
        add_word(&h, resource_hash(w, t));
    }
    add_word(&h, row_hash(input.pending.size, input.pending.bytes, input.pending.size));
    if (input.moves.size) {
        add_word(&h, input.moves.size);
        add_bytes(&h, input.moves.bytes, input.moves.size);
    }
    if (input.anchor.size) {
        add_word(&h, input.anchor.size);
        add_bytes(&h, input.anchor.bytes, input.anchor.size);
    }
    add_word(&h, w->emitted);
    for (unsigned t = PT_BAGGED; t < PT_PLOTS; ++t) {
        uint64_t sum = 0;
        for (uint32_t i = 0; i < w->count; ++i) {
            if (!in_column(w, &w->slots[i], t))
                continue;
            uint8_t bytes[96];
            struct codec c = {.write = bytes, .size = sizeof bytes};
            if (!row(&c, t, w, nullptr, i, nullptr))
                return 0;
            sum += row_hash(i, bytes, c.at);
        }
        uint64_t root = column_root(plant_types[t].name, sum);
        if (root)
            add_word(&h, root);
    }
    return finish_digest(&h);
}
