#ifndef COMPILER_SURFACE_PLANT_LIFE_HUD_H
#define COMPILER_SURFACE_PLANT_LIFE_HUD_H
#include "garden.h"

extern const struct plant_vec3 PLANT_BARREL;
#define PLANT_BARREL_REACH 2.5f

enum plant_dir {
    PLANT_DIR_NORTH,
    PLANT_DIR_SOUTH,
    PLANT_DIR_EAST,
    PLANT_DIR_WEST,
};

struct plant_bearing {
    enum plant_dir dir;
    uint32_t metres;
};

enum plant_what {
    PLANT_WHAT_PLANTED,
    PLANT_WHAT_NO_SEED_IN_HAND,
    PLANT_WHAT_NO_SEEDS,
    PLANT_WHAT_NO_SUCH_SEED,
    PLANT_WHAT_OFF_THE_PLOTS,
    PLANT_WHAT_HARVESTED,
    PLANT_WHAT_HARVESTED_ALL,
    PLANT_WHAT_NOTHING_RIPE,
    PLANT_WHAT_BOUGHT,
    PLANT_WHAT_OUT_OF_STOCK,
    PLANT_WHAT_COSTS,
    PLANT_WHAT_HOLDING,
    PLANT_WHAT_SOLD,
    PLANT_WHAT_FRUIT_GONE,
    PLANT_WHAT_COMPOSTED,
    PLANT_WHAT_POUCH_FULL,
    PLANT_WHAT_DELIVERED,
    PLANT_WHAT_BRING,
    PLANT_WHAT_ORDERS_DONE,
    PLANT_WHAT_EXPANDED,
    PLANT_WHAT_MAX_SIZE,
    PLANT_WHAT_EXPAND_COSTS,
    PLANT_WHAT_WATERED,
    PLANT_WHAT_CAN_EMPTY,
    PLANT_WHAT_STAND_TO_WATER,
    PLANT_WHAT_ALREADY_WATERED,
    PLANT_WHAT_REFILLED,
    PLANT_WHAT_BARREL,
    PLANT_WHAT_CAN_FULL,
    PLANT_WHAT_FED,
    PLANT_WHAT_NO_FOOD,
    PLANT_WHAT_STAND_TO_FEED,
    PLANT_WHAT_ALREADY_FED,
    PLANT_WHAT_AWAY,
    PLANT_WHAT_AWAY_TOO_LONG,
    PLANT_WHAT_FILLED,
    PLANT_WHAT_UNREADABLE,
};

struct plant_named {
    uint8_t kind;
    uint32_t grams;
    uint8_t muts;
    bool fed;
};

struct plant_note {
    enum plant_what what;
    bool has_crop;
    uint8_t crop;
    uint64_t count, coins, bonus;
    bool has_fruit;
    struct plant_named fruit;
    bool has_way;
    struct plant_bearing way;
};

enum plant_prompt_tag {
    PLANT_PROMPT_PLANT,
    PLANT_PROMPT_BUY,
    PLANT_PROMPT_GROWING,
    PLANT_PROMPT_FRUITING,
    PLANT_PROMPT_HARVEST,
    PLANT_PROMPT_RETURN,
};

struct plant_prompt {
    enum plant_prompt_tag tag;
    uint8_t kind;
    union {
        uint32_t count;
        uint64_t until;
        struct plant_bearing way;
    };
};

enum plant_planting_tag {
    PLANT_PLANTING_QUIET,
    PLANT_PLANTING_EMPTY,
    PLANT_PLANTING_FULL,
    PLANT_PLANTING_MAXED,
};

struct plant_planting {
    enum plant_planting_tag tag;
    struct plant_tile tile;
    struct plant_bearing way;
};

enum plant_tended {
    PLANT_TENDED_EMPTY,
    PLANT_TENDED_GROWING,
    PLANT_TENDED_WATERED,
    PLANT_TENDED_FED,
    PLANT_TENDED_RIPE,
};

struct plant_care {
    bool water_ready, refill_ready, feed_ready, at_barrel;
    struct plant_bearing barrel;
    bool has_plot;
    struct plant_tile tile;
    enum plant_tended tended;
    bool has_crop;
    uint8_t crop;
    bool fed;
};

enum plant_hint_tag {
    PLANT_HINT_EXPLORE,
    PLANT_HINT_DELIVER,
    PLANT_HINT_HARVEST_HERE,
    PLANT_HINT_WAIT_HERE,
    PLANT_HINT_HOLD_SEED,
    PLANT_HINT_WALK_ON,
    PLANT_HINT_MOVE,
    PLANT_HINT_PLANT_HERE,
    PLANT_HINT_SOLD_OUT,
    PLANT_HINT_COSTS,
    PLANT_HINT_BUY,
};

struct plant_hint {
    enum plant_hint_tag tag;
    uint8_t kind;
    union {
        uint8_t other;
        uint64_t until;
        uint64_t price;
    };
};

struct plant_bearing plant_bearing(struct plant_vec3 delta);
bool plant_at_barrel(struct plant_vec3 at);
uint32_t plant_grams(float weight);
struct plant_named plant_named_fruit(const struct plant_bagged *item);
struct plant_prompt plant_prompt(const struct plant_world *w, struct plant_vec3 at);
struct plant_planting plant_planting(const struct plant_world *w, struct plant_vec3 at);
struct plant_care plant_care(const struct plant_world *w, struct plant_vec3 at);
struct plant_hint plant_hint(const struct plant_world *w, struct plant_vec3 at);
#endif
