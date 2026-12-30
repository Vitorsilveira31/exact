// game/fixtures/plant-life/src/balance.rs
#include "balance.h"
#include <stddef.h>

#define CROP(id, name, rarity, ...) {GAME_TEXT(id), GAME_TEXT(name), PLANT_##rarity, __VA_ARGS__}

// The index of each seed is its saved kind.
const struct plant_crop PLANT_CROPS[PLANT_KINDS] = {
    CROP("carrot", "Carrot", COMMON, 10, 20, 0, 1, 18, 0.25f, 1000, 25, 0.4f),
    CROP("strawberry", "Strawberry", COMMON, 50, 40, 30, 4, 14, 0.25f, 900, 12, 0.5f),
    CROP("blueberry", "Blueberry", UNCOMMON, 400, 60, 40, 5, 40, 0.18f, 700, 8, 0.6f),
    CROP("tomato", "Tomato", RARE, 800, 90, 60, 4, 60, 0.45f, 500, 6, 0.9f),
    CROP("corn", "Corn", RARE, 1300, 120, 80, 3, 75, 0.6f, 400, 5, 1.4f),
    CROP("watermelon", "Watermelon", RARE, 2500, 180, 0, 1, 2700, 7.0f, 300, 4, 0.5f),
    CROP("pumpkin", "Pumpkin", LEGENDARY, 3000, 240, 0, 1, 3400, 6.0f, 250, 3, 0.5f),
    CROP("apple", "Apple", LEGENDARY, 3250, 300, 90, 6, 270, 2.8f, 200, 3, 2.4f),
    CROP("bamboo", "Bamboo", LEGENDARY, 4000, 200, 0, 1, 4000, 3.8f, 200, 5, 2.8f),
    CROP("coconut", "Coconut", MYTHICAL, 6000, 420, 120, 3, 400, 14.0f, 120, 2, 3.2f),
    CROP("cactus", "Cactus", MYTHICAL, 15000, 360, 150, 3, 3400, 7.0f, 100, 2, 1.8f),
    CROP("dragon", "Dragon Fruit", MYTHICAL, 50000, 600, 180, 4, 4750, 11.0f, 60, 2, 1.6f),
    CROP("mango", "Mango", MYTHICAL, 100000, 720, 200, 4, 6300, 14.0f, 40, 1, 2.6f),
    CROP("grape", "Grape", DIVINE, 850000, 900, 240, 6, 7850, 3.0f, 10, 1, 1.4f),
};
#undef CROP

const struct plant_mutation PLANT_MUTATIONS[PLANT_MUTATION_COUNT] = {
    {GAME_TEXT("Gold"), 20},   {GAME_TEXT("Rainbow"), 50},  {GAME_TEXT("Wet"), 2},
    {GAME_TEXT("Chilled"), 2}, {GAME_TEXT("Shocked"), 100}, {GAME_TEXT("Frozen"), 10},
};

const uint64_t PLANT_STORMY_S[2] = {60, 120};
const uint64_t PLANT_CLEAR_S[2] = {180, 420};

const struct plant_order PLANT_ORDERS[PLANT_ORDER_COUNT] = {
    {0, 1, 30}, {1, 4, 400}, {2, 5, 600}, {3, 4, 1300}, {4, 3, 2400},
};

uint64_t plant_seconds(uint64_t seconds) {
    if (seconds > UINT64_MAX / PLANT_HZ)
        __builtin_trap();
    return seconds * PLANT_HZ;
}

const struct plant_crop *plant_crop(uint8_t kind) {
    if (kind >= PLANT_KINDS)
        __builtin_trap();
    return &PLANT_CROPS[kind];
}

bool plant_regrows(const struct plant_crop *crop) {
    return crop->fruit_s > 0;
}

uint64_t plant_value(uint8_t kind, float weight, uint8_t muts) {
    const struct plant_crop *crop = plant_crop(kind);
    uint64_t variant = 1;
    if (muts & PLANT_RAINBOW)
        variant = PLANT_MUTATIONS[1].multiplier;
    else if (muts & PLANT_GOLD)
        variant = PLANT_MUTATIONS[0].multiplier;
    double environment = 0;
    for (uint32_t bit = 2; bit < PLANT_MUTATION_COUNT; ++bit)
        if (muts & (1u << bit))
            environment += (double)(PLANT_MUTATIONS[bit].multiplier - 1);

    // The weight ratio rounds to binary32 before multiplication in binary64.
    double ratio = (float)(weight / crop->weight);
    double coins = (double)crop->value * ratio * ratio * (double)variant * (1.0 + environment);
    if (!(coins > 1.0))
        return 1;
    if (coins >= 0x1p64)
        return UINT64_MAX;
    uint64_t whole = (uint64_t)coins;
    return whole + (coins - (double)whole >= 0.5);
}

uint32_t plant_mutation_names(uint8_t muts, struct game_text out[PLANT_MUTATION_COUNT]) {
    uint32_t count = 0;
    for (uint32_t bit = 0; bit < PLANT_MUTATION_COUNT; ++bit)
        if (muts & (1u << bit))
            out[count++] = PLANT_MUTATIONS[bit].name;
    return count;
}

const struct plant_order *plant_order(uint32_t index) {
    return index < PLANT_ORDER_COUNT ? &PLANT_ORDERS[index] : nullptr;
}

uint64_t plant_expand_cost(uint16_t size) {
    return (uint64_t)size * size * size * PLANT_EXPAND_COST;
}

static uint32_t float_bits(float value) {
    union {
        float number;
        uint32_t bits;
    } word = {.number = value};
    return word.bits;
}

static uint64_t fold(uint64_t hash, uint64_t word) {
    return (hash ^ word) * UINT64_C(0x100000001b3);
}

uint64_t plant_balance_digest_of(const struct plant_crop crops[PLANT_KINDS]) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (uint32_t i = 0; i < PLANT_KINDS; ++i) {
        const struct plant_crop *c = &crops[i];
        const uint64_t words[] = {
            c->price,  c->grow_s,    c->fruit_s,
            c->slots,  c->value,     float_bits(c->weight),
            c->appear, c->max_stock, float_bits(c->height),
        };
        for (size_t j = 0; j < sizeof words / sizeof words[0]; ++j)
            hash = fold(hash, words[j]);
    }
    for (uint32_t i = 0; i < PLANT_MUTATION_COUNT; ++i)
        hash = fold(hash, PLANT_MUTATIONS[i].multiplier);
    for (uint32_t i = 0; i < PLANT_ORDER_COUNT; ++i) {
        const struct plant_order *o = &PLANT_ORDERS[i];
        hash = fold(fold(fold(hash, o->kind), o->count), o->bonus);
    }
    const uint64_t odds[] = {
        PLANT_RAINBOW_BELOW,
        PLANT_GOLD_BELOW,
        PLANT_RAIN_WET,
        PLANT_SNOW_CHILLED,
        PLANT_SNOW_FROZEN,
        PLANT_STORM_WET,
        PLANT_STORM_SHOCKED,
        PLANT_WEIGHT_LOW,
        PLANT_WEIGHT_SPAN,
        PLANT_GIANT,
        float_bits(PLANT_GIANT_WEIGHT),
        float_bits(PLANT_FED_WEIGHT),
        PLANT_RAIN_BELOW,
        PLANT_SNOW_BELOW,
        PLANT_STORMY_S[0],
        PLANT_STORMY_S[1],
        PLANT_CLEAR_S[0],
        PLANT_CLEAR_S[1],
        PLANT_START_SIZE,
        PLANT_MAX_SIZE,
        PLANT_START_COINS,
        PLANT_WATER,
        PLANT_FOOD,
        PLANT_EXPAND_COST,
        PLANT_EXPAND_BY,
        PLANT_RESTOCK_S,
        PLANT_DAY_S,
    };
    for (size_t i = 0; i < sizeof odds / sizeof odds[0]; ++i)
        hash = fold(hash, odds[i]);
    return hash;
}

uint64_t plant_balance_digest(void) {
    return plant_balance_digest_of(PLANT_CROPS);
}
