// game/fixtures/plant-life/src/farm.rs
#ifndef COMPILER_SURFACE_PLANT_LIFE_FARM_H
#define COMPILER_SURFACE_PLANT_LIFE_FARM_H
#include "garden.h"

struct plant_command;
struct plant_note;

struct plant_farm {
    uint64_t coins;
    uint8_t water, food;
    uint32_t seeds[PLANT_KINDS];
    int16_t held; // -1 when the gardener has no seeds in hand.
    uint64_t harvested, earned;
    uint32_t orders;
    uint32_t bag;
    uint64_t bag_value;
    uint32_t bag_kinds[PLANT_KINDS];
    uint32_t serial;
};

struct plant_plots {
    uint16_t size;
    uint32_t count;
    plant_entity tiles[PLANT_MAX_SIZE * PLANT_MAX_SIZE];
};

struct plant_shop {
    uint32_t stock[PLANT_KINDS];
    uint64_t next;
    uint32_t restocks;
};

#define PLANT_MAX_AWAY (UINT64_C(30) * 24 * 60 * 60 * PLANT_HZ)

void plant_init_farm(struct plant_world *w);
uint32_t plant_plot_key(struct plant_tile tile);
bool plant_inside(const struct plant_plots *plots, struct plant_tile tile);
plant_entity plant_at(const struct plant_plots *plots, struct plant_tile tile);
bool plant_full(const struct plant_plots *plots);
void plant_clear_tile(struct plant_world *w, struct plant_tile tile);
void plant_restock(struct plant_world *w, uint64_t at);
void plant_apply(struct plant_world *w, struct plant_command command);
uint32_t plant_harvest_all(struct plant_world *w);
void plant_resize(struct plant_world *w, uint16_t size);
#if PLANT_DEVELOPMENT
uint32_t plant_fill(struct plant_world *w, uint32_t n);
#endif
struct plant_note plant_away(struct plant_world *w, uint64_t ticks);
plant_entity plant_gardener_entity(const struct plant_world *w);
#endif
