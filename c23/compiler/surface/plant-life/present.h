#ifndef COMPILER_SURFACE_PLANT_LIFE_PRESENT_H
#define COMPILER_SURFACE_PLANT_LIFE_PRESENT_H
#include "hud.h"
#include "farm.h"

struct plant_plant_look {
    uint8_t kind;
    struct plant_tile tile;
    uint8_t stage;
    bool watered, fed;
    uint64_t since, until;
};

struct plant_fruit_look {
    uint8_t kind, slot;
    bool ripe;
    uint8_t muts;
    bool fed;
    float size;
    uint64_t since, until;
};

struct plant_bag_row {
    uint32_t serial;
    uint8_t kind;
    uint32_t grams;
    uint8_t muts;
    bool fed;
    uint64_t value;
};

struct plant_gardener_look {
    float heading, stride, pace;
    enum plant_gesture gesture;
    uint64_t began;
    bool grounded;
};

struct plant_plot_hud {
    struct plant_prompt prompt;
    struct plant_planting planting;
    struct plant_care care;
    struct plant_hint hint;
};

struct plant_status {
    uint64_t coins, earned;
    int16_t held;
    uint32_t seeds[PLANT_KINDS];
    uint8_t water, water_max, food, food_max;
    uint16_t size;
    bool has_expand_cost;
    uint64_t expand_cost;
    uint32_t orders;
    const struct plant_order *order;
    uint32_t carried, bag;
    uint64_t bag_value, harvested;
    struct plant_census census;
};

struct plant_timers {
    enum plant_sky sky;
    uint64_t sky_until, restock_at;
    uint32_t restocks;
};

struct plant_shop_row {
    uint8_t kind;
    uint64_t price;
    uint32_t stock, owned;
    bool affordable, held;
};

struct plant_clock_look {
    uint64_t now;
    float day;
};

struct plant_plant_look plant_plant_look(const struct plant_plant *p);
struct plant_fruit_look plant_fruit_look(const struct plant_fruit *f);
struct plant_bag_row plant_bag_row(const struct plant_bagged *item);
struct plant_gardener_look plant_gardener_look(const struct plant_gardener *g);
struct plant_plot_hud plant_plot_hud(const struct plant_world *w, struct plant_vec3 at);
struct plant_status plant_status(const struct plant_world *w);
struct plant_timers plant_timers(const struct plant_world *w);
struct plant_shop_row plant_shop_row(const struct plant_world *w, uint8_t kind);
struct plant_clock_look plant_clock_look(const struct plant_world *w);

// Keep a zero-initialized cache per consumer, outside saved state.
struct plant_previous {
    bool ready;
    plant_entity gardener;
    struct plant_gardener g;
    struct plant_farm farm;
    struct plant_census census;
    struct plant_shop shop;
    struct plant_weather weather;
    uint16_t size;
    uint32_t planted;
    uint64_t now;
};

// Callback arguments are borrowed until the callback returns. Request a full
// presentation on first attachment or restore. Call plant_presented once all
// consumers have accepted a turn, including removals of earlier generations.
struct plant_presentation {
    void *context;
    struct plant_previous *previous;
    bool full;
    bool (*removed)(void *, plant_entity);
    bool (*bag)(void *, plant_entity, const struct plant_bag_row *);
    bool (*plant)(void *, plant_entity, const struct plant_plant_look *);
    bool (*fruit)(void *, plant_entity, const struct plant_fruit_look *);
    bool (*gardener)(void *, plant_entity, const struct plant_gardener_look *);
    bool (*plot)(void *, plant_entity, const struct plant_plot_hud *);
    bool (*status)(void *, const struct plant_status *);
    bool (*timers)(void *, const struct plant_timers *);
    bool (*shop)(void *, const struct plant_shop_row *);
    bool (*clock)(void *, const struct plant_clock_look *);
};

bool plant_present(const struct plant_world *w, const struct plant_presentation *out);
bool plant_present_backpack(const struct plant_world *w, const struct plant_presentation *out);
bool plant_present_garden(const struct plant_world *w, const struct plant_presentation *out);
bool plant_gardener_and_status(const struct plant_world *w, const struct plant_presentation *out);
#endif
