// Host-independent Plant Life simulation. A host submits one fixed tick at a time.
#ifndef EXACT_PLANT_LIFE_H
#define EXACT_PLANT_LIFE_H
#include <stddef.h>
#include "garden.h"
#include "hud.h"

#define PLANT_SEED UINT64_C(7)
#define PLANT_LOGIC UINT64_C(0x706c616e7401)

enum plant_command_kind {
    PLANT_CMD_ACT, PLANT_CMD_WATER, PLANT_CMD_REFILL, PLANT_CMD_FEED, PLANT_CMD_BUY, PLANT_CMD_HOLD,
    PLANT_CMD_SELL, PLANT_CMD_SELL_ALL, PLANT_CMD_COMPOST, PLANT_CMD_DELIVER, PLANT_CMD_HARVEST_ALL,
    PLANT_CMD_EXPAND, PLANT_CMD_AWAY,
};

struct plant_command {
    enum plant_command_kind kind;
    union {
        uint8_t crop;
        plant_entity fruit;
        uint64_t ticks;
    };
};

#include "farm.h"

enum plant_slot_kind {
    PLANT_SLOT_EMPTY, PLANT_SLOT_GARDENER, PLANT_SLOT_PLANT, PLANT_SLOT_FRUIT, PLANT_SLOT_BAGGED,
    PLANT_SLOT_SHOWN, PLANT_SLOT_STYLE,
};

struct plant_slot {
    plant_entity id;
    enum plant_slot_kind kind;
    bool dirty;
    union {
        struct plant_plant plant;
        struct plant_fruit fruit;
        struct plant_bagged bagged;
    };
};

enum plant_cue_kind {
    PLANT_CUE_NOTE, PLANT_CUE_PLANTED, PLANT_CUE_WATERED, PLANT_CUE_FED, PLANT_CUE_REFILLED, PLANT_CUE_PICKED,
    PLANT_CUE_SAY_REFUSED,
};

struct plant_cue {
    uint64_t tick;
    enum plant_cue_kind kind;
    plant_entity entity;
    union {
        struct plant_note note;
        struct game_text refusal;
        struct plant_vec3 at;
    };
};

enum plant_placement { PLANT_WORLD, PLANT_CHILD };

struct plant_runtime {
    void *context;
    // Resize preserves the old bytes. Zero new bytes frees a block.
    void *(*resize)(void *context, void *block, size_t old_bytes, size_t new_bytes);
    void (*cue)(void *context, const struct plant_cue *cue);
#if EXACT_WEB_DEVELOPMENT
    const struct plant_tuning *tuning;
#endif
};

struct plant_shown {
    plant_entity entity;
    uint32_t first;
    bool overview, smooth;
};

struct plant_style {
    plant_entity entity;
    uint8_t look;
    bool closeup;
};

struct plant_light {
    uint16_t size;
    uint8_t step;
};

struct plant_world {
    struct plant_runtime host;
    uint64_t seed, tick, emitted;
    uint32_t cue_counts[7];
    struct plant_clock clock;
    struct plant_schedule schedule;
    struct plant_farm farm;
    struct plant_plots plots;
    struct plant_shop shop;
    struct plant_weather weather;
    struct plant_census census;
    struct plant_gardener gardener;
    enum plant_placement placement;
    struct plant_shown shown;
    struct plant_style style;
    struct plant_light light;
    struct plant_slot *slots;
    uint32_t count, capacity, lowest;
    plant_entity *dirty, *scratch;
    uint32_t dirty_count, dirty_capacity, scratch_capacity;
    bool failed;
};

struct plant_world *plant_world_new(struct plant_runtime host, uint64_t seed, enum plant_placement placement);
void plant_world_drop(struct plant_world *w);
bool plant_tick(struct plant_world *w, const struct game_input *input);
bool plant_decode_command(const struct game_message *message, struct plant_command *out);
bool plant_apply_say(struct plant_world *w, struct game_text text);
void plant_presented(struct plant_world *w);
void plant_dirty(struct plant_world *w, plant_entity e);
plant_entity plant_spawn_bagged(struct plant_world *w, struct plant_bagged bagged);
void plant_despawn(struct plant_world *w, plant_entity e);
plant_entity *plant_scratch(struct plant_world *w, uint32_t count);
void plant_emit_note(struct plant_world *w, struct plant_note note);
void plant_emit(struct plant_world *w, enum plant_cue_kind kind, plant_entity e, struct plant_vec3 at);
#endif
