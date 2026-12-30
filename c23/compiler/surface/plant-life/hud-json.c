// game/fixtures/plant-life/src/contract_hud.rs (LLP 1225.003 D1)
#include "hud-json.h"
#include "contract.h"
#include "published.h"

struct writer {
    char *at;
    uint32_t length, capacity;
    bool failed;
    const struct plant_runtime *host;
};

static struct game_text view(const struct writer *out) {
    return (struct game_text){out->at, out->length};
}

static void append(struct writer *out, struct game_text text) {
    if (out->failed || !text.length) return;
    // The host applies its record limit to the completed projection. A long
    // refusal still replaces the prior note and participates in deduplication.
    if (!text.at || text.length > UINT32_MAX - out->length) {
        out->failed = true;
        return;
    }
    uint32_t end = out->length + text.length;
    if (end > out->capacity) {
        if (!out->host) {
            out->failed = true;
            return;
        }
        uint32_t capacity = out->capacity ? out->capacity : 128;
        while (capacity < end)
            capacity = capacity <= UINT32_MAX / 2 ? capacity * 2 : end;
        char *next = out->host->resize(out->host->context, out->at, out->capacity, capacity);
        if (!next) {
            out->failed = true;
            return;
        }
        out->at = next;
        out->capacity = capacity;
    }
    __builtin_memcpy(out->at + out->length, text.at, text.length);
    out->length = end;
}

static void clear(struct writer *out) {
    out->length = 0;
    out->failed = false;
}

static void number(struct writer *out, uint64_t value) {
    char bytes[20];
    uint32_t start = sizeof bytes;
    do {
        bytes[--start] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    append(out, (struct game_text){bytes + start, sizeof bytes - start});
}

#define literal(s) append(out, GAME_TEXT(s))
#define field(key) literal("\"" key "\":")
#define integer(key, value) do { field(key); number(out, (value)); literal(","); } while (false)
#define boolean(key, value) do { field(key); append(out, (value) ? GAME_TEXT("true") : GAME_TEXT("false")); } while (false)

static bool utf8(struct game_text text) {
    if (text.length && !text.at) return false;
    uint32_t cursor = 0, code;
    while (cursor < text.length)
        if (!game_next_scalar(text, &cursor, &code)) return false;
    return true;
}

static void quoted(struct writer *out, struct game_text text) {
    static const char hex[] = "0123456789abcdef";
    literal("\"");
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        unsigned char c = (unsigned char)text.at[i];
        if (c >= 32 && c != '"' && c != '\\') continue;
        append(out, (struct game_text){text.at + start, i - start});
        start = i + 1;
        switch (c) {
        case '"': literal("\\\""); break;
        case '\\': literal("\\\\"); break;
        case '\n': literal("\\n"); break;
        case '\r': literal("\\r"); break;
        case '\t': literal("\\t"); break;
        default: {
            char escaped[] = {'\\', 'u', '0', '0', hex[c >> 4], hex[c & 15]};
            append(out, (struct game_text){escaped, sizeof escaped});
        }
        }
    }
    if (start < text.length) append(out, (struct game_text){text.at + start, text.length - start});
    literal("\"");
}

enum {
    IMPACT_LIGHT = 0,
    IMPACT_MEDIUM = 1,
    SELECTION = 3,
    NOTIFY_SUCCESS = 4,
    NOTIFY_WARNING = 5,
};

struct plant_haptic plant_haptic_for_note(const struct plant_note *n) {
    switch (n->what) {
    case PLANT_WHAT_HARVESTED:
    case PLANT_WHAT_HARVESTED_ALL:
    case PLANT_WHAT_DELIVERED:
    case PLANT_WHAT_ORDERS_DONE:
        return (struct plant_haptic){NOTIFY_SUCCESS, 0.9f, 0.7f};
    case PLANT_WHAT_PLANTED:
    case PLANT_WHAT_WATERED:
    case PLANT_WHAT_EXPANDED:
        return (struct plant_haptic){IMPACT_MEDIUM, 0.75f, 0.5f};
    case PLANT_WHAT_BOUGHT:
    case PLANT_WHAT_SOLD:
        return (struct plant_haptic){IMPACT_LIGHT, 0.6f, 0.6f};
    case PLANT_WHAT_HOLDING:
    case PLANT_WHAT_COMPOSTED:
        return (struct plant_haptic){SELECTION, 0.5f, 0.5f};
    default:
        return (struct plant_haptic){NOTIFY_WARNING, 0.7f, 0.4f};
    }
}

static struct game_text direction(enum plant_dir dir) {
    static const struct game_text words[] = {
        GAME_TEXT("north"), GAME_TEXT("south"), GAME_TEXT("east"), GAME_TEXT("west"),
    };
    return words[dir];
}

static void describe(struct writer *out, const struct plant_note *n) {
    struct game_text name = n->has_crop && n->crop < PLANT_KINDS ? plant_crop(n->crop)->name : GAME_TEXT("crop");
    switch (n->what) {
    case PLANT_WHAT_PLANTED:
        literal("Planted ");
        append(out, name);
        break;
    case PLANT_WHAT_NO_SEED_IN_HAND: literal("No seed in hand — buy one in the Shop"); break;
    case PLANT_WHAT_NO_SEEDS:
        literal("Out of ");
        append(out, name);
        literal(" seeds");
        break;
    case PLANT_WHAT_NO_SUCH_SEED: literal("Unknown seed kind"); break;
    case PLANT_WHAT_OFF_THE_PLOTS: literal("Step onto a garden plot first"); break;
    case PLANT_WHAT_HARVESTED:
    case PLANT_WHAT_HARVESTED_ALL:
        literal("Harvested ");
        if (n->what == PLANT_WHAT_HARVESTED_ALL) {
            number(out, n->count);
            literal(" ripe fruit");
        } else {
            if (n->count > 1) {
                number(out, n->count);
                literal(" × ");
            }
            append(out, name);
        }
        literal(" (+");
        number(out, n->coins);
        literal("c est.)");
        break;
    case PLANT_WHAT_NOTHING_RIPE: literal("No ripe fruit ready to harvest"); break;
    case PLANT_WHAT_BOUGHT:
        literal("Bought ");
        append(out, name);
        literal(" seed (-");
        number(out, n->coins);
        literal("c)");
        break;
    case PLANT_WHAT_OUT_OF_STOCK:
        append(out, name);
        literal(" is out of stock");
        break;
    case PLANT_WHAT_COSTS:
        append(out, name);
        literal(" costs ");
        number(out, n->coins);
        literal("c");
        break;
    case PLANT_WHAT_HOLDING:
        literal("Holding ");
        append(out, name);
        literal(" seeds");
        break;
    case PLANT_WHAT_SOLD:
        literal("Sold ");
        if (n->count > 1) {
            number(out, n->count);
            literal(" ");
        }
        literal("fruit for +");
        number(out, n->coins);
        literal("c");
        break;
    case PLANT_WHAT_FRUIT_GONE: literal("That fruit is no longer in your bag"); break;
    case PLANT_WHAT_COMPOSTED: literal("Composted fruit into +1 plant food"); break;
    case PLANT_WHAT_POUCH_FULL: literal("Plant food pouch is already full"); break;
    case PLANT_WHAT_DELIVERED:
        literal("Delivered ");
        number(out, n->count);
        literal(" × ");
        append(out, name);
        literal(" (+");
        number(out, n->coins);
        literal("c, +");
        number(out, n->bonus);
        literal("c bonus!)");
        break;
    case PLANT_WHAT_BRING:
        literal("Need ");
        number(out, n->count);
        literal(" × ");
        append(out, name);
        literal(" to deliver");
        break;
    case PLANT_WHAT_ORDERS_DONE: literal("All market orders complete!"); break;
    case PLANT_WHAT_EXPANDED:
        literal("Expanded garden to ");
        number(out, n->count);
        literal("×");
        number(out, n->count);
        break;
    case PLANT_WHAT_MAX_SIZE: literal("Garden is already at maximum size"); break;
    case PLANT_WHAT_EXPAND_COSTS:
        literal("Garden expansion costs ");
        number(out, n->coins);
        literal("c");
        break;
    case PLANT_WHAT_WATERED:
        literal("Watered ");
        append(out, name);
        break;
    case PLANT_WHAT_CAN_EMPTY: literal("Watering can is empty — refill at the barrel"); break;
    case PLANT_WHAT_STAND_TO_WATER: literal("Stand on a growing plot to water it"); break;
    case PLANT_WHAT_ALREADY_WATERED: literal("This plant is already watered"); break;
    case PLANT_WHAT_REFILLED: literal("Refilled watering can at the barrel"); break;
    case PLANT_WHAT_BARREL:
        if (n->has_way) {
            literal("Barrel is ");
            append(out, direction(n->way.dir));
            literal(" (");
            number(out, n->way.metres);
            literal("m away)");
        } else literal("Walk to the blue barrel to refill");
        break;
    case PLANT_WHAT_CAN_FULL: literal("Watering can is already full"); break;
    case PLANT_WHAT_FED:
        literal("Fed ");
        append(out, name);
        literal(" with plant food");
        break;
    case PLANT_WHAT_NO_FOOD: literal("No plant food — compost fruit from your bag"); break;
    case PLANT_WHAT_STAND_TO_FEED: literal("Stand on a plant to feed it"); break;
    case PLANT_WHAT_ALREADY_FED: literal("This plant is already fed"); break;
    case PLANT_WHAT_AWAY:
        literal("Fast-forwarded ");
        number(out, n->count / (PLANT_HZ * 60));
        literal("m — ");
        number(out, n->bonus);
        literal(" fruit ripened");
        break;
    case PLANT_WHAT_AWAY_TOO_LONG: literal("Fast-forward span exceeds maximum"); break;
    case PLANT_WHAT_FILLED: literal("Every plot is planted"); break;
    case PLANT_WHAT_UNREADABLE: literal("Ignored unreadable command"); break;
    }
}

bool plant_describe_note(const struct plant_note *note, char *buffer, uint32_t capacity, struct game_text *result) {
    if (!note || !buffer || !result) return false;
    struct writer out = {.at = buffer, .capacity = capacity};
    describe(&out, note);
    *result = out.failed ? (struct game_text){} : view(&out);
    return !out.failed;
}

static uint64_t remaining(uint64_t until, uint64_t now) {
    return until > now ? until - now : 0;
}

static uint64_t seconds_left(uint64_t until, uint64_t now) {
    uint64_t ticks = remaining(until, now);
    return ticks / PLANT_HZ + (ticks % PLANT_HZ != 0);
}

static void prompt(struct writer *out, struct plant_prompt p, uint64_t now) {
    switch (p.tag) {
    case PLANT_PROMPT_PLANT:
        literal("Plant ");
        append(out, plant_crop(p.kind)->name);
        literal(" (");
        number(out, p.count);
        literal(" left)");
        break;
    case PLANT_PROMPT_BUY:
        literal("Empty plot — buy seeds in the Shop");
        break;
    case PLANT_PROMPT_GROWING:
    case PLANT_PROMPT_FRUITING:
        append(out, plant_crop(p.kind)->name);
        if (p.tag == PLANT_PROMPT_GROWING) literal(" growing (");
        else literal(" fruiting (");
        number(out, seconds_left(p.until, now));
        literal("s)");
        break;
    case PLANT_PROMPT_HARVEST:
        literal("Harvest ");
        number(out, p.count);
        literal(" × ");
        append(out, plant_crop(p.kind)->name);
        break;
    case PLANT_PROMPT_RETURN:
        literal("Garden plots are ");
        append(out, direction(p.way.dir));
        literal(" (");
        number(out, p.way.metres);
        literal("m)");
        break;
    }
}

static void hint(struct writer *out, struct plant_hint h, uint64_t now) {
    if (h.tag == PLANT_HINT_EXPLORE) {
        literal("All market orders complete — grow rare crops!");
        return;
    }
    struct game_text name = plant_crop(h.kind)->name;
    switch (h.tag) {
    case PLANT_HINT_EXPLORE: break;
    case PLANT_HINT_DELIVER:
        literal("Market ready! Deliver ");
        append(out, name);
        literal(" for bonus coins");
        break;
    case PLANT_HINT_HARVEST_HERE:
        literal("Press E to harvest ");
        append(out, name);
        literal(" here");
        break;
    case PLANT_HINT_WAIT_HERE:
        literal("Water or wait for ");
        append(out, name);
        literal(" to ripen");
        break;
    case PLANT_HINT_HOLD_SEED:
        literal("Hold ");
        append(out, name);
        literal(" seeds to plant for the market");
        break;
    case PLANT_HINT_WALK_ON:
        literal("Walk onto a plot to plant ");
        append(out, name);
        break;
    case PLANT_HINT_MOVE:
        literal("This plot has ");
        append(out, plant_crop(h.other)->name);
        literal(" — step to an empty plot for ");
        append(out, name);
        break;
    case PLANT_HINT_PLANT_HERE:
        literal("Press E to plant ");
        append(out, name);
        literal(" here");
        break;
    case PLANT_HINT_SOLD_OUT:
        append(out, name);
        literal(" sold out — restock in ");
        number(out, seconds_left(h.until, now));
        literal("s");
        break;
    case PLANT_HINT_COSTS:
        literal("Save ");
        number(out, h.price);
        literal("c to buy ");
        append(out, name);
        break;
    case PLANT_HINT_BUY:
        literal("Buy ");
        append(out, name);
        literal(" in the Shop for the next market order");
        break;
    }
}

struct bag_page {
    uint64_t fingerprint;
    uint32_t count, pages, index, first;
};

struct plant_hud_projector {
    struct plant_runtime runtime;
    struct writer note, json, previous, rows;
    struct plant_haptic *pending;
    uint32_t count, capacity;
    bool cached;
    uint64_t fingerprint, sorts;
    uint32_t index;
};

static uint64_t mix(uint64_t hash, uint32_t value, unsigned bytes) {
    for (unsigned i = 0; i < bytes; i++) {
        hash ^= value & 255;
        hash *= UINT64_C(0x100000001b3);
        value >>= 8;
    }
    return hash;
}

static struct bag_page bag_page(const struct plant_world *w) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    uint32_t count = 0;
    for (uint32_t i = 0; i < w->count; i++) {
        const struct plant_slot *slot = &w->slots[i];
        if (slot->kind != PLANT_SLOT_BAGGED) continue;
        const struct plant_bagged *b = &slot->bagged;
        count++;
        hash = mix(hash, b->serial, 4);
        hash = mix(hash, b->kind, 1);
        hash = mix(hash, b->muts, 1);
        hash = mix(hash, b->fed, 1);
        hash = mix(hash, plant_grams(b->weight), 4);
    }
    uint32_t pages = count ? (count - 1) / PLANT_BAG_PAGE_SIZE + 1 : 1;
    uint32_t index = w->shown.first / PLANT_BAG_PAGE_SIZE;
    if (index >= pages) index = pages - 1;
    return (struct bag_page){mix(hash, count, 4), count, pages, index, index * PLANT_BAG_PAGE_SIZE};
}

#define string(key, value) do { field(key); quoted(out, (value)); literal(","); } while (false)
#define flag(key, value) do { boolean(key, value); literal(","); } while (false)

static void bag_row(struct writer *out, const struct plant_bagged *item) {
    char label[128];
    struct writer mutations = {.at = label, .capacity = sizeof label};
    struct game_text names[PLANT_MUTATION_COUNT];
    uint32_t count = plant_mutation_names(item->muts, names);
    for (uint32_t i = 0; i < count; i++) {
        if (i) append(&mutations, GAME_TEXT(" · "));
        append(&mutations, names[i]);
    }
    if (mutations.failed) out->failed = true;
    literal("{");
    integer("serial", item->serial);
    string("name", plant_crop(item->kind)->name);
    string("muts", view(&mutations));
    integer("grams", plant_grams(item->weight));
    integer("value", plant_value(item->kind, item->weight, item->muts));
    boolean("fed", item->fed);
    literal("}");
}

static bool format_rows(struct writer *out, const struct plant_world *w, struct bag_page page) {
    if (!page.count) return true;
    if (!w->host.resize || SIZE_MAX / page.count < sizeof(plant_entity)) return false;
    size_t bytes = sizeof(plant_entity) * page.count;
    plant_entity *rows = w->host.resize(w->host.context, nullptr, 0, bytes);
    if (!rows) return false;
    bool ok = plant_harvest_order(w, rows, page.count);
    for (uint32_t i = 0; ok && i < PLANT_BAG_PAGE_SIZE && i < page.count - page.first; i++) {
        const struct plant_bagged *item = plant_get_bagged(w, rows[page.first + i]);
        if (!item) {
            ok = false;
            break;
        }
        if (i) literal(",");
        bag_row(out, item);
    }
    w->host.resize(w->host.context, rows, bytes, 0);
    return ok && !out->failed;
}

static bool bag_rows(struct writer *out, struct plant_hud_projector *p,
                     const struct plant_world *w, struct bag_page page) {
    if (!p) return format_rows(out, w, page);
    if (!p->cached || p->fingerprint != page.fingerprint || p->index != page.index) {
        p->cached = false;
        clear(&p->rows);
        if (!format_rows(&p->rows, w, page)) return false;
        p->fingerprint = page.fingerprint;
        p->index = page.index;
        p->cached = true;
        if (p->sorts != UINT64_MAX) p->sorts++;
    }
    append(out, view(&p->rows));
    return !out->failed;
}

static void shop_rows(struct writer *out, const struct plant_world *w) {
    static const struct game_text rarity[] = {
        GAME_TEXT("Common"), GAME_TEXT("Uncommon"), GAME_TEXT("Rare"),
        GAME_TEXT("Legendary"), GAME_TEXT("Mythical"), GAME_TEXT("Divine"),
    };
    for (uint8_t k = 0; k < PLANT_KINDS; k++) {
        const struct plant_crop *c = plant_crop(k);
        uint32_t stock = w->shop.stock[k];
        if (k) literal(",");
        literal("{");
        integer("kind", k);
        string("name", c->name);
        string("rarity", rarity[c->rarity]);
        integer("price", c->price);
        integer("growS", c->grow_s);
        integer("stock", stock);
        integer("owned", w->farm.seeds[k]);
        flag("affordable", w->farm.coins >= c->price && stock > 0);
        boolean("held", w->farm.held == k);
        literal("}");
    }
}

static void market_rows(struct writer *out, const struct plant_world *w) {
    for (uint32_t i = 0; i < PLANT_ORDER_COUNT; i++) {
        const struct plant_order *order = plant_order(i);
        if (i) literal(",");
        literal("{");
        integer("index", i + 1);
        integer("kind", order->kind);
        string("name", plant_crop(order->kind)->name);
        integer("count", order->count);
        integer("bonus", order->bonus);
        flag("done", i < w->farm.orders);
        boolean("current", i == w->farm.orders);
        literal("}");
    }
}

static struct game_text time_label(uint64_t now, char text[5]) {
    uint64_t day = plant_seconds(PLANT_DAY_S);
    uint32_t minutes = (uint32_t)(((now % day + day / 12) % day) * 1440 / day);
    uint32_t hour = minutes / 60;
    text[0] = '0' + hour / 10;
    text[1] = '0' + hour % 10;
    text[2] = ':';
    text[3] = '0' + minutes % 60 / 10;
    text[4] = '0' + minutes % 10;
    return (struct game_text){text, 5};
}

static bool project(struct writer *out, const struct plant_world *w, struct game_text note,
                    struct plant_hud_projector *p) {
    static const struct game_text skies[] = {
        GAME_TEXT("Clear"), GAME_TEXT("Rain"), GAME_TEXT("Snow"), GAME_TEXT("Storm"),
    };
    const struct plant_farm *farm = &w->farm;
    const struct plant_order *order = plant_order(farm->orders);
    uint32_t carried = order ? farm->bag_kinds[order->kind] : 0;
    uint16_t size = w->plots.size;
    uint64_t expand_cost = size < PLANT_MAX_SIZE ? plant_expand_cost(size) : 0;
    bool held = farm->held >= 0;
    uint64_t now = plant_now(w);
    struct plant_vec3 at = w->gardener.position;
    struct plant_prompt action = plant_prompt(w, at);
    struct plant_care care = plant_care(w, at);
    struct bag_page page = bag_page(w);

    literal("{");
    integer("coins", farm->coins);
    integer("earned", farm->earned);
    integer("bag", farm->bag);
    integer("bagValue", farm->bag_value);
    integer("harvested", farm->harvested);
    integer("water", farm->water);
    integer("waterMax", PLANT_WATER);
    integer("food", farm->food);
    integer("foodMax", PLANT_FOOD);
    integer("size", size);
    integer("expandCost", expand_cost);
    flag("canExpand", expand_cost && farm->coins >= expand_cost);
    integer("orders", farm->orders);
    integer("ordersTotal", PLANT_ORDER_COUNT);
    integer("carried", carried);
    integer("plants", w->census.plants);
    integer("fruit", w->census.fruit);
    integer("ripe", w->census.ripe);
    integer("mutated", w->census.mutated);
    integer("skyUntilS", remaining(w->weather.until, now) / PLANT_HZ);
    integer("restockS", remaining(w->shop.next, now) / PLANT_HZ);
    if (held) integer("heldKind", farm->held);
    else literal("\"heldKind\":-1,");
    integer("heldCount", held ? farm->seeds[farm->held] : 0);
    integer("look", w->style.look);
    flag("closeup", w->style.closeup);
    flag("overview", w->shown.overview);
    flag("smooth", w->shown.smooth);
    if (order) integer("orderKind", order->kind);
    else literal("\"orderKind\":-1,");
    integer("orderCount", order ? order->count : 0);
    integer("orderBonus", order ? order->bonus : 0);
    flag("orderReady", order && carried >= order->count);
    flag("ordersDone", !order);
    flag("canAct", action.tag == PLANT_PROMPT_PLANT || action.tag == PLANT_PROMPT_HARVEST);
    flag("waterReady", care.water_ready);
    flag("refillReady", care.refill_ready);
    flag("feedReady", care.feed_ready);
    integer("bagPage", page.index + 1);
    integer("bagPages", page.pages);
    integer("bagPrevFirst", page.index ? page.first - PLANT_BAG_PAGE_SIZE : 0);
    integer("bagNextFirst", page.index + 1 < page.pages ? page.first + PLANT_BAG_PAGE_SIZE : page.first);
    char clock[5];
    string("timeLabel", time_label(now, clock));
    string("sky", skies[w->weather.sky]);
    string("heldName", held ? plant_crop((uint8_t)farm->held)->name : GAME_TEXT("None"));
    string("lookName", plant_look_name(w->style.look));
    string("orderName", order ? plant_crop(order->kind)->name : GAME_TEXT("Complete"));

    char text[256];
    struct writer words = {.at = text, .capacity = sizeof text};
    prompt(&words, action, now);
    if (words.failed) return false;
    string("prompt", view(&words));
    clear(&words);
    hint(&words, plant_hint(w, at), now);
    if (words.failed) return false;
    string("hint", view(&words));
    string("note", note);
    literal("\"shop\":[");
    shop_rows(out, w);
    literal("],\"bagRows\":[");
    if (out->failed || !bag_rows(out, p, w, page)) return false;
    literal("],\"marketRows\":[");
    market_rows(out, w);
    literal("]}");
    return !out->failed;
}

bool plant_hud_json(const struct plant_world *w, struct game_text note, char *buffer,
                    uint32_t capacity, struct game_text *result) {
    if (!w || w->failed || !buffer || !result || !utf8(note)) return false;
    struct writer out = {.at = buffer, .capacity = capacity};
    if (!project(&out, w, note, nullptr)) return false;
    *result = view(&out);
    return true;
}

struct plant_hud_projector *plant_hud_create(struct plant_runtime host) {
    if (!host.resize) return nullptr;
    struct plant_hud_projector *p = host.resize(host.context, nullptr, 0, sizeof *p);
    if (!p) return nullptr;
    *p = (struct plant_hud_projector){.runtime = host};
    p->note.host = p->rows.host = p->previous.host = p->json.host = &p->runtime;
    return p;
}

void plant_hud_drop(struct plant_hud_projector *p) {
    if (!p) return;
    struct plant_runtime rt = p->runtime;
    struct writer *writers[] = {&p->note, &p->rows, &p->previous, &p->json};
    for (uint32_t i = 0; i < sizeof writers / sizeof *writers; i++) {
        struct writer *w = writers[i];
        if (w->at) rt.resize(rt.context, w->at, w->capacity, 0);
    }
    if (p->pending) rt.resize(rt.context, p->pending, sizeof *p->pending * p->capacity, 0);
    rt.resize(rt.context, p, sizeof *p, 0);
}

void plant_hud_reset(struct plant_hud_projector *p) {
    clear(&p->note);
    clear(&p->previous);
    clear(&p->rows);
    clear(&p->json);
    p->cached = false;
    p->count = 0;
}

static bool reserve_haptic(struct plant_hud_projector *p) {
    if (p->count < p->capacity) return true;
    if (p->capacity > UINT32_MAX / 2) return false;
    uint32_t capacity = p->capacity ? p->capacity * 2 : 8;
    if (SIZE_MAX / capacity < sizeof *p->pending) return false;
    struct plant_haptic *next = p->runtime.resize(p->runtime.context, p->pending,
        sizeof *p->pending * p->capacity, sizeof *p->pending * capacity);
    if (!next) return false;
    p->pending = next;
    p->capacity = capacity;
    return true;
}

bool plant_hud_observe(struct plant_hud_projector *p, const struct plant_cue *cue) {
    if (!p || !cue) return false;
    if (cue->kind != PLANT_CUE_NOTE && cue->kind != PLANT_CUE_SAY_REFUSED) return true;
    if (!reserve_haptic(p)) return false;
    clear(&p->note);
    if (cue->kind == PLANT_CUE_NOTE) {
        describe(&p->note, &cue->note);
        p->pending[p->count] = plant_haptic_for_note(&cue->note);
    } else {
        if (!utf8(cue->refusal)) return false;
        append(&p->note, cue->refusal);
        p->pending[p->count] = (struct plant_haptic){NOTIFY_WARNING, 0.7f, 0.5f};
    }
    if (p->note.failed) return false;
    p->count++;
    return true;
}

uint32_t plant_hud_take_haptics(struct plant_hud_projector *p, struct plant_haptic *out, uint32_t capacity) {
    if (!out) return p->count;
    uint32_t count = p->count < capacity ? p->count : capacity;
    if (count) {
        __builtin_memcpy(out, p->pending, count * sizeof *out);
        p->count -= count;
        for (uint32_t i = 0; i < p->count; i++) p->pending[i] = p->pending[count + i];
    }
    return count;
}

struct game_text plant_hud_last_note(const struct plant_hud_projector *p) {
    return view(&p->note);
}

uint64_t plant_hud_sort_count(const struct plant_hud_projector *p) {
    return p->sorts;
}

bool plant_hud_project_read(struct plant_hud_projector *p, const struct plant_world *w,
                            struct game_text *result) {
    if (!p || !w || w->failed || !result || p->note.failed) return false;
    clear(&p->json);
    if (!project(&p->json, w, view(&p->note), p)) return false;
    *result = view(&p->json);
    return true;
}

bool plant_hud_project(struct plant_hud_projector *p, const struct plant_world *w,
                       bool force, struct game_text *result) {
    if (!plant_hud_project_read(p, w, result)) return false;
    if (!force && game_text_equal(*result, view(&p->previous))) {
        *result = (struct game_text){};
        return true;
    }
    struct writer previous = p->previous;
    p->previous = p->json;
    p->json = previous;
    return true;
}
