// game/fixtures/chronobounce/src/lib.rs
#include "chronobounce.h"
#include "../game-math.h"

// Preserve the individual binary32 roundings in the Rust simulation.
#pragma STDC FP_CONTRACT OFF

static uint16_t add16(uint16_t value, uint16_t delta) {
    return delta > UINT16_MAX - value ? UINT16_MAX : value + delta;
}

static uint32_t add32(uint32_t value, uint32_t delta) {
    return delta > UINT32_MAX - value ? UINT32_MAX : value + delta;
}

static uint8_t max_shots(const struct chronobounce *world) {
    return world->shots ? world->shots : 5;
}

static void recall(struct chrono_orb *orb) {
    *orb = (struct chrono_orb){.pos = {0, -4}};
}

static void reset(struct chronobounce *world) {
    world->score = (struct chrono_score){.shots_left = max_shots(world)};
    world->aim = (struct chrono_aim){};
    recall(&world->orb);
    for (unsigned i = 0; i < CHRONOBOUNCE_CHIMES; ++i)
        world->chimes[i].hit = false;
}

void chronobounce_init(struct chronobounce *world, uint8_t shots) {
    world->tick = 0;
    world->shots = shots;
    world->seed = CHRONOBOUNCE_SEED;
    world->bumpers[0] = (struct chrono_bumper){{-1.8f, -0.5f}, 1.08f};
    world->bumpers[1] = (struct chrono_bumper){{1.8f, -0.5f}, 1.08f};
    world->bumpers[2] = (struct chrono_bumper){{0.0f, 1.2f}, 1.12f};
    world->chimes[0] = (struct chrono_chime){{-3.2f, 2.8f}, 0.70f, false};
    world->chimes[1] = (struct chrono_chime){{-1.6f, 3.4f}, 0.85f, false};
    world->chimes[2] = (struct chrono_chime){{0.0f, 3.6f}, 1.00f, false};
    world->chimes[3] = (struct chrono_chime){{1.6f, 3.4f}, 1.15f, false};
    world->chimes[4] = (struct chrono_chime){{3.2f, 2.8f}, 1.30f, false};
    reset(world);
}

struct chrono_score chronobounce_migrate_score(uint32_t points, uint8_t shots_left) {
    return (struct chrono_score){.points = points, .shots_left = shots_left, .combo = 1, .best_streak = 1};
}

enum command { UNKNOWN, AIM_LEFT, AIM_RIGHT, FIRE, REWIND, RESET };

static enum command command(struct game_text text) {
    if (game_text_equal(text, GAME_TEXT("aim_left")))
        return AIM_LEFT;
    if (game_text_equal(text, GAME_TEXT("aim_right")))
        return AIM_RIGHT;
    if (game_text_equal(text, GAME_TEXT("fire")))
        return FIRE;
    if (game_text_equal(text, GAME_TEXT("rewind")))
        return REWIND;
    if (game_text_equal(text, GAME_TEXT("reset")))
        return RESET;
    return UNKNOWN;
}

bool chronobounce_parse_post(struct game_text body, uint8_t payload[13], struct game_message *out) {
    struct game_text text = game_text_trim(body);
    if (command(text) == UNKNOWN)
        return false;
    payload[0] = (uint8_t)text.length;
    payload[1] = payload[2] = payload[3] = 0;
    for (uint32_t i = 0; i < text.length; ++i)
        payload[4 + i] = (uint8_t)text.at[i];
    *out = (struct game_message){CHRONOBOUNCE_TOPIC, payload, 4 + text.length};
    return true;
}

static void carry(struct chrono_score *score, uint16_t shards) {
    score->shards_carried = add16(score->shards_carried, shards);
    score->points = add32(score->points, 50u * shards);
}

static void apply(struct chronobounce *world, enum command cmd) {
    struct chrono_score *score = &world->score;
    struct chrono_orb *orb = &world->orb;
    switch (cmd) {
    case AIM_LEFT:
    case AIM_RIGHT: {
        float angle = world->aim.angle_rad + (cmd == AIM_LEFT ? -0.14f : 0.14f);
        world->aim.angle_rad = angle < -1.15f ? -1.15f : angle > 1.15f ? 1.15f : angle;
        break;
    }
    case FIRE:
        if (score->shots_left && !orb->active) {
            float sine, cosine;
            game_sin_cos(world->aim.angle_rad, &sine, &cosine);
            recall(orb);
            orb->vel = (struct chrono_vec2){sine * CHRONOBOUNCE_LAUNCH_SPEED, cosine * CHRONOBOUNCE_LAUNCH_SPEED};
            orb->active = true;
            --score->shots_left;
            score->combo = 0;
        }
        break;
    case REWIND:
        recall(orb);
        if (score->shots_left < max_shots(world))
            ++score->shots_left;
        score->combo = 0;
        carry(score, 1);
        break;
    case RESET:
        reset(world);
        break;
    case UNKNOWN:
        break;
    }
}

static bool bounce(struct chrono_orb *orb, const struct chrono_bumper *bumper) {
    float dx = orb->pos.x - bumper->pos.x;
    float dy = orb->pos.y - bumper->pos.y;
    float squared = dx * dx + dy * dy;
    const float distance = CHRONOBOUNCE_BALL_RADIUS + CHRONOBOUNCE_BUMPER_RADIUS;
    if (!(squared < distance * distance && squared > 1e-6f))
        return false;
    float inverse = 1.0f / game_sqrt(squared);
    float nx = dx * inverse, ny = dy * inverse;
    float speed = orb->vel.x * nx + orb->vel.y * ny;
    if (!(speed < 0))
        return false;
    orb->vel.x = (orb->vel.x - nx * (2.0f * speed)) * bumper->bounce;
    orb->vel.y = (orb->vel.y - ny * (2.0f * speed)) * bumper->bounce;
    orb->pos.x = bumper->pos.x + nx * distance;
    orb->pos.y = bumper->pos.y + ny * distance;
    return true;
}

static void step(struct chronobounce *world) {
    struct chrono_orb *orb = &world->orb;
    if (!orb->active)
        return;
    const float dt = 1.0f / CHRONOBOUNCE_HZ;
    orb->ticks_flying = add16(orb->ticks_flying, 1);
    orb->pos.x += orb->vel.x * dt;
    orb->pos.y += orb->vel.y * dt;
    orb->vel.y -= 2.4f * dt;

    struct chrono_aim *aim = &world->aim;
    const float bound = CHRONOBOUNCE_ARENA_HALF - CHRONOBOUNCE_BALL_RADIUS;
    if (orb->pos.x < -bound || orb->pos.x > bound) {
        bool left = orb->pos.x < -bound;
        orb->pos.x = left ? -bound : bound;
        orb->vel.x = __builtin_fabsf(orb->vel.x) * (left ? 0.94f : -0.94f);
        aim->wall_hits = add32(aim->wall_hits, 1);
    }
    if (orb->pos.y > bound) {
        orb->pos.y = bound;
        orb->vel.y = -__builtin_fabsf(orb->vel.y) * 0.94f;
        aim->wall_hits = add32(aim->wall_hits, 1);
    } else if (orb->pos.y < -bound || orb->ticks_flying >= 240) {
        // A spent shot keeps its flight time until a launch, rewind or reset.
        orb->active = false;
        orb->pos = (struct chrono_vec2){0, -4};
        orb->vel = (struct chrono_vec2){};
        return;
    }
    for (unsigned i = 0; i < CHRONOBOUNCE_BUMPERS; ++i)
        if (bounce(orb, &world->bumpers[i]))
            aim->bumper_hits = add32(aim->bumper_hits, 1);

    struct chrono_score *score = &world->score;
    const float radius = CHRONOBOUNCE_BALL_RADIUS + CHRONOBOUNCE_CHIME_RADIUS;
    for (unsigned i = 0; i < CHRONOBOUNCE_CHIMES; ++i) {
        struct chrono_chime *chime = &world->chimes[i];
        float dx = orb->pos.x - chime->pos.x;
        float dy = orb->pos.y - chime->pos.y;
        if (!chime->hit && dx * dx + dy * dy <= radius * radius) {
            chime->hit = true;
            aim->chime_hits = add32(aim->chime_hits, 1);
            score->combo = add16(score->combo, 1);
            if (score->combo > score->best_streak)
                score->best_streak = score->combo;
            score->points = add32(score->points, 100u * score->combo);
        }
    }
}

static uint16_t carried_shards(const struct game_message *message) {
    // CarryEnvelope is a little-endian u64 tag followed by a length-prefixed u16.
    if (message->size != 14 || !message->payload)
        return 0;
    const uint8_t *p = message->payload;
    for (unsigned i = 0; i < 8; ++i)
        if (p[i] != (uint8_t)(CHRONOBOUNCE_SHARD_TAG >> (8 * i)))
            return 0;
    if (p[8] != 2 || p[9] || p[10] || p[11])
        return 0;
    return (uint16_t)(p[12] | (uint16_t)p[13] << 8);
}

void chronobounce_tick(struct chronobounce *world, const struct game_input *input) {
    // Shards land before every command of this tick, including reset.
    uint16_t shards = 0;
    for (uint32_t i = 0; i < input->message_count; ++i) {
        const struct game_message *message = &input->messages[i];
        if (game_text_equal(message->topic, CHRONOBOUNCE_TOPIC))
            shards = add16(shards, carried_shards(message));
    }
    if (shards)
        carry(&world->score, shards);
    for (uint32_t i = 0; i < input->message_count; ++i) {
        const struct game_message *message = &input->messages[i];
        struct game_text text;
        if (game_text_equal(message->topic, CHRONOBOUNCE_TOPIC) && game_message_text(message, &text))
            apply(world, command(text));
    }
    step(world);
    world->tick = input->tick + 1;
}
