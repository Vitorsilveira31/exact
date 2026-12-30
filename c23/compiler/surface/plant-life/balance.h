// game/fixtures/plant-life/src/balance.rs
#ifndef COMPILER_SURFACE_PLANT_LIFE_BALANCE_H
#define COMPILER_SURFACE_PLANT_LIFE_BALANCE_H
#include "../game-input.h"
#include <stdint.h>

enum {
    PLANT_HZ = 30,
    PLANT_KINDS = 14,
    PLANT_MAX_SLOTS = 6,
    PLANT_MUTATION_COUNT = 6,
    PLANT_ORDER_COUNT = 5,
    PLANT_START_SIZE = 6,
    PLANT_MAX_SIZE = 256,
    PLANT_WATER = 3,
    PLANT_FOOD = 3,
    PLANT_EXPAND_BY = 2,
};

enum plant_rarity {
    PLANT_COMMON,
    PLANT_UNCOMMON,
    PLANT_RARE,
    PLANT_LEGENDARY,
    PLANT_MYTHICAL,
    PLANT_DIVINE,
};

struct plant_crop {
    struct game_text id, name;
    enum plant_rarity rarity;
    uint64_t price;
    uint32_t grow_s, fruit_s;
    uint8_t slots;
    uint64_t value;
    float weight;
    uint32_t appear, max_stock;
    float height;
};

enum {
    PLANT_GOLD = 1,
    PLANT_RAINBOW = 2,
    PLANT_WET = 4,
    PLANT_CHILLED = 8,
    PLANT_SHOCKED = 16,
    PLANT_FROZEN = 32,
};

struct plant_mutation {
    struct game_text name;
    uint64_t multiplier;
};

struct plant_order {
    uint8_t kind;
    uint32_t count;
    uint64_t bonus;
};

#define PLANT_MILLION UINT64_C(1000000)
#define PLANT_RAINBOW_BELOW UINT64_C(1000)
#define PLANT_GOLD_BELOW UINT64_C(11000)
#define PLANT_RAIN_WET UINT64_C(500000)
#define PLANT_SNOW_CHILLED UINT64_C(400000)
#define PLANT_SNOW_FROZEN UINT64_C(100000)
#define PLANT_STORM_WET UINT64_C(500000)
#define PLANT_STORM_SHOCKED UINT64_C(30000)
#define PLANT_WEIGHT_LOW UINT64_C(800000)
#define PLANT_WEIGHT_SPAN UINT64_C(600000)
#define PLANT_GIANT UINT64_C(20000)
#define PLANT_GIANT_WEIGHT 3.0f
#define PLANT_FED_WEIGHT 1.25f
#define PLANT_RAIN_BELOW UINT64_C(600000)
#define PLANT_SNOW_BELOW UINT64_C(850000)
#define PLANT_START_COINS UINT64_C(20)
#define PLANT_EXPAND_COST UINT64_C(25)
#define PLANT_RESTOCK_S UINT64_C(300)
#define PLANT_DAY_S UINT64_C(600)

extern const struct plant_crop PLANT_CROPS[PLANT_KINDS];
extern const struct plant_mutation PLANT_MUTATIONS[PLANT_MUTATION_COUNT];
extern const struct plant_order PLANT_ORDERS[PLANT_ORDER_COUNT];
extern const uint64_t PLANT_STORMY_S[2], PLANT_CLEAR_S[2];

uint64_t plant_seconds(uint64_t seconds);
const struct plant_crop *plant_crop(uint8_t kind);
bool plant_regrows(const struct plant_crop *crop);
uint64_t plant_value(uint8_t kind, float weight, uint8_t muts);
uint32_t plant_mutation_names(uint8_t muts, struct game_text out[PLANT_MUTATION_COUNT]);
const struct plant_order *plant_order(uint32_t index);
uint64_t plant_expand_cost(uint16_t size);
uint64_t plant_balance_digest(void);
uint64_t plant_balance_digest_of(const struct plant_crop crops[PLANT_KINDS]);
#endif
