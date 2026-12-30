// game/fixtures/plant-life/src/{garden,schedule}.rs
#ifndef EXACT_PLANT_GARDEN_H
#define EXACT_PLANT_GARDEN_H
#include "gardener.h"
#include "balance.h"

typedef uint64_t plant_entity;
#define PLANT_NONE UINT64_MAX
#define PLANT_TILE 2.0f
enum { PLANT_MATURE = 4 };

struct plant_plant {
    uint8_t kind;
    struct plant_tile tile;
    uint64_t planted, grow;
    uint8_t stage;
    bool watered, fed;
    plant_entity fruits[PLANT_MAX_SLOTS];
    uint8_t child_order[PLANT_MAX_SLOTS], child_count;
};

struct plant_fruit {
    uint8_t kind;
    plant_entity plant;
    uint8_t slot;
    uint64_t set_at, ripe_at;
    bool ripe, watered, fed;
    float weight;
    uint8_t muts;
};

struct plant_bagged {
    uint32_t serial;
    uint8_t kind;
    float weight;
    uint8_t muts;
    bool fed;
};

struct plant_census {
    uint32_t plants, fruit, ripe, mutated;
};

enum plant_sky { PLANT_SKY_CLEAR, PLANT_SKY_RAIN, PLANT_SKY_SNOW, PLANT_SKY_STORM };

struct plant_weather {
    enum plant_sky sky;
    uint64_t until;
    uint32_t changes;
};

struct plant_clock {
    uint64_t away, seed;
};

enum plant_event_kind { PLANT_GROW, PLANT_RIPEN, PLANT_RESTOCK, PLANT_WEATHER };

struct plant_event {
    uint64_t at, seq;
    enum plant_event_kind kind;
    plant_entity entity;
};

struct plant_schedule {
    struct plant_event *queue;
    uint32_t count, capacity;
    uint64_t seq, processed;
};

struct plant_ran {
    uint64_t events;
    uint32_t ripened;
};

struct plant_world;
uint64_t plant_now(const struct plant_world *w);
uint64_t plant_below(const struct plant_world *w, const char *purpose, uint64_t key, uint64_t at, uint64_t n);
void plant_schedule(struct plant_world *w, uint64_t at, enum plant_event_kind kind, plant_entity e);
struct plant_ran plant_run_due(struct plant_world *w, uint64_t until);

struct plant_vec3 plant_tile_center(struct plant_tile tile);
struct plant_vec3 plant_anchor(struct plant_tile tile);
struct plant_vec3 plant_fruit_offset(uint8_t kind, uint8_t slot);
struct plant_vec3 plant_world_position(const struct plant_world *w, plant_entity e);
const struct plant_plant *plant_get_plant(const struct plant_world *w, plant_entity e);
const struct plant_fruit *plant_get_fruit(const struct plant_world *w, plant_entity e);
const struct plant_bagged *plant_get_bagged(const struct plant_world *w, plant_entity e);
plant_entity plant_plant(struct plant_world *w, uint8_t kind, struct plant_tile tile, uint64_t now);
uint64_t plant_next_stage(const struct plant_plant *plant);
void plant_grow(struct plant_world *w, plant_entity e, uint64_t at);
plant_entity plant_bear(struct plant_world *w, plant_entity plant, uint8_t slot, uint64_t at);
bool plant_ripen_due(struct plant_world *w, plant_entity e, uint64_t at);
bool plant_needs_water(const struct plant_world *w, const struct plant_plant *plant);
bool plant_needs_feed(const struct plant_world *w, const struct plant_plant *plant);
bool plant_is_fed(const struct plant_world *w, const struct plant_plant *plant);
void plant_water(struct plant_world *w, plant_entity plant, uint64_t now);
void plant_feed(struct plant_world *w, plant_entity plant);
bool plant_pick(struct plant_world *w, plant_entity fruit, uint64_t now, struct plant_fruit *out);
void plant_remove_plant(struct plant_world *w, plant_entity plant);
void plant_change_weather(struct plant_world *w, uint64_t at);
void plant_first_weather(struct plant_world *w);
#endif
