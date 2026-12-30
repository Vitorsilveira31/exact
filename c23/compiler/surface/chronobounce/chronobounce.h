// game/fixtures/chronobounce/src/lib.rs
#ifndef COMPILER_SURFACE_CHRONOBOUNCE_H
#define COMPILER_SURFACE_CHRONOBOUNCE_H
#include "../game-input.h"
#include <stddef.h>

#define CHRONOBOUNCE_TOPIC GAME_TEXT("chronobounce.cmd")
#define CHRONOBOUNCE_SHARD_TAG UINT64_C(0x43425348)
#define CHRONOBOUNCE_SEED UINT64_C(0xc800b00c)
#define CHRONOBOUNCE_LOGIC_V1 UINT64_C(0xc8000001)
#define CHRONOBOUNCE_LOGIC_V2 UINT64_C(0xc8000002)
#define CHRONOBOUNCE_CONTENT UINT64_C(1)
#define CHRONOBOUNCE_ARENA_HALF 5.0f
#define CHRONOBOUNCE_LAUNCH_SPEED 12.0f
#define CHRONOBOUNCE_BALL_RADIUS 0.25f
#define CHRONOBOUNCE_BUMPER_RADIUS 0.55f
#define CHRONOBOUNCE_CHIME_RADIUS 0.45f

enum { CHRONOBOUNCE_HZ = 60, CHRONOBOUNCE_BUMPERS = 3, CHRONOBOUNCE_CHIMES = 5 };

struct chrono_vec2 {
    float x, y;
};

struct chrono_orb {
    struct chrono_vec2 pos, vel;
    bool active;
    uint16_t ticks_flying;
};

struct chrono_chime {
    struct chrono_vec2 pos;
    float pitch_scale;
    bool hit;
};

struct chrono_bumper {
    struct chrono_vec2 pos;
    float bounce;
};

struct chrono_aim {
    float angle_rad;
    uint32_t wall_hits, bumper_hits, chime_hits;
};

struct chrono_score {
    uint32_t points;
    uint8_t shots_left;
    uint16_t combo, best_streak, shards_carried;
};

struct chronobounce {
    uint64_t tick;
    uint8_t shots;
    struct chrono_score score;
    struct chrono_aim aim;
    struct chrono_orb orb;
    struct chrono_bumper bumpers[CHRONOBOUNCE_BUMPERS];
    struct chrono_chime chimes[CHRONOBOUNCE_CHIMES];
    uint64_t seed;
};

void chronobounce_init(struct chronobounce *world, uint8_t shots);
struct chrono_score chronobounce_migrate_score(uint32_t points, uint8_t shots_left);
void chronobounce_tick(struct chronobounce *world, const struct game_input *input);

// The message borrows payload until the host consumes or copies it.
bool chronobounce_parse_post(struct game_text body, uint8_t payload[13], struct game_message *out);
// Returns the UTF-8 byte count excluding the terminator. A short buffer receives an empty string.
size_t chronobounce_hud_json(const struct chronobounce *world, struct game_text note, char *out, size_t capacity);
#endif
