#ifndef EXACT_SURFACE_VECTOR_SWARM_SIM_H
#define EXACT_SURFACE_VECTOR_SWARM_SIM_H
#include "../game-input.h"
#include <stddef.h>

#define VECTOR_SWARM_LOGIC UINT64_C(0x5645435453574152)
#define VECTOR_SWARM_CONTENT UINT64_C(1)
#define VECTOR_SWARM_SEED UINT64_C(0x535741524d31)
#define VECTOR_SWARM_TOPIC GAME_TEXT("vector-swarm.say")
#define VECTOR_SWARM_RADIUS 0.84f
enum { VECTOR_SWARM_HZ = 60, VECTOR_SWARM_MAX_DRONES = 64 };

struct vector_swarm_drone {
    float x, y, vx, vy, radius;
    uint32_t kind;
    bool alive;
};

struct vector_swarm_arena {
    float player_x, player_y, target_x, target_y, pulse_radius, pulse_alpha;
    uint32_t wave, score, combo, destroyed;
    bool blur_enabled;
    uint32_t phase_ticks;
};

struct vector_swarm {
    struct vector_swarm_arena arena;
    // The lowest free slot is reused first. A dead drone still has a slot
    // until the simulation explicitly despawns it to make room for a wave.
    uint64_t occupied;
    struct vector_swarm_drone slots[VECTOR_SWARM_MAX_DRONES];
    uint32_t allocated, generation[VECTOR_SWARM_MAX_DRONES];
    uint32_t initial_drones;
    uint64_t seed;
    bool pointer_down, missing_anchor;
    uint32_t pointer_view;
    int32_t pointer_anchor[2];
};

void vector_swarm_setup(struct vector_swarm *sim, uint32_t initial_drones);
bool vector_swarm_parse_post(struct game_text body, struct game_message *out);
// One fixed step. A null input is an idle tick. A false result marks a
// checked counter overflow, at which point the world must be discarded.
bool vector_swarm_tick(struct vector_swarm *sim, const struct game_input *input);
uint32_t vector_swarm_alive(const struct vector_swarm *sim);
// Snapshot order matches the host's entity query and includes dead drones.
uint32_t vector_swarm_snapshot(const struct vector_swarm *sim,
                               struct vector_swarm_drone out[VECTOR_SWARM_MAX_DRONES]);

struct vector_swarm_telemetry {
    bool indirect_active, painter_ready;
    uint64_t frames_encoded;
    uint32_t last_visible_drones, painter_charged_kib;
    struct game_text glyph_backend;
};

// A null telemetry pointer selects the original defaults. Returns the required
// byte count, excluding the terminator. A short buffer receives no record.
size_t vector_swarm_hud_json(const struct vector_swarm *sim, const struct vector_swarm_telemetry *telemetry,
                              char *out, size_t capacity);
#endif
