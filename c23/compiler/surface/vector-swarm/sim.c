// game/fixtures/vector-swarm/src/sim.rs (LLP 1239)
#include "sim.h"
#include "../game-math.h"

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

enum command : uint8_t { PULSE = 1, SPAWN = 2, TOGGLE_BLUR = 4, RESET = 8 };

static enum command command_of(struct game_text body) {
    struct game_text name = game_text_trim(body);
    if (game_text_equal(name, GAME_TEXT("pulse")))
        return PULSE;
    if (game_text_equal(name, GAME_TEXT("spawn")))
        return SPAWN;
    if (game_text_equal(name, GAME_TEXT("toggle_blur")))
        return TOGGLE_BLUR;
    if (game_text_equal(name, GAME_TEXT("reset")))
        return RESET;
    return 0;
}

bool vector_swarm_parse_post(struct game_text body, struct game_message *out) {
    // Canonical Data strings are a little-endian u32 length followed by UTF-8.
    struct game_text payload;
    switch (command_of(body)) {
    case PULSE: payload = GAME_TEXT("\005\0\0\0pulse"); break;
    case SPAWN: payload = GAME_TEXT("\005\0\0\0spawn"); break;
    case TOGGLE_BLUR: payload = GAME_TEXT("\013\0\0\0toggle_blur"); break;
    case RESET: payload = GAME_TEXT("\005\0\0\0reset"); break;
    default: return false;
    }
    *out = (struct game_message){VECTOR_SWARM_TOPIC, (const uint8_t *)payload.at, payload.length};
    return true;
}

static uint8_t commands(const struct game_input *input) {
    uint8_t flags = 0;
    for (uint32_t i = 0; input && i < input->message_count; ++i) {
        const struct game_message *message = &input->messages[i];
        struct game_text text;
        if (game_text_equal(message->topic, VECTOR_SWARM_TOPIC) && game_message_text(message, &text))
            flags |= command_of(text);
    }
    return flags;
}

static uint64_t slot_bit(uint32_t i) {
    return UINT64_C(1) << i;
}

static void spawn_ring(struct vector_swarm *sim, uint32_t count, uint32_t wave, uint32_t phase) {
    const float tau = 0x1.921fb6p+2f;
    uint32_t i = 0;
    for (uint32_t slot = 0; slot < VECTOR_SWARM_MAX_DRONES && i < count; ++slot) {
        if (sim->occupied & slot_bit(slot))
            continue;
        if (slot == sim->allocated) {
            sim->generation[slot] = 0;
            sim->allocated++;
        }
        float angle = ((float)i / (float)count) * tau + (float)wave * 0.37f + (float)phase * 0.01f;
        float radius = 0.42f + 0.34f * ((float)(i % 4) / 3.0f);
        float sine, cosine;
        game_sin_cos(angle, &sine, &cosine);
        sim->slots[slot] = (struct vector_swarm_drone){
            .x = cosine * radius, .y = sine * radius,
            .vx = -sine * 0.25f, .vy = cosine * 0.25f,
            .radius = 0.032f + 0.009f * (float)(i % 3),
            .kind = (i + wave) % 3, .alive = true,
        };
        sim->occupied |= slot_bit(slot);
        i++;
    }
}

static void start(struct vector_swarm *sim, uint32_t initial_drones) {
    sim->arena = (struct vector_swarm_arena){
        .player_y = 0.08f, .target_y = 0.08f, .wave = 1, .combo = 1, .blur_enabled = true,
    };
    sim->occupied = 0;
    uint32_t count = initial_drones ? initial_drones : 24;
    spawn_ring(sim, count > VECTOR_SWARM_MAX_DRONES ? VECTOR_SWARM_MAX_DRONES : count, 1, 0);
}

void vector_swarm_setup(struct vector_swarm *sim, uint32_t initial_drones) {
    sim->allocated = 0;
    sim->initial_drones = initial_drones;
    sim->seed = VECTOR_SWARM_SEED;
    sim->pointer_down = false;
    sim->missing_anchor = false;
    sim->pointer_view = 0;
    sim->pointer_anchor[0] = 0;
    sim->pointer_anchor[1] = 0;
    start(sim, initial_drones);
}

static bool despawn(struct vector_swarm *sim, uint64_t removed) {
    for (uint32_t i = 0; i < sim->allocated; ++i)
        if ((removed & slot_bit(i)) && ++sim->generation[i] == UINT32_MAX)
            return false;
    sim->occupied &= ~removed;
    return true;
}

static float coordinate(int32_t position, uint32_t size, float low) {
    float extent = (float)(size ? size : 1) / 64.0f;
    float point = (float)position / 64.0f;
    float value = point / extent * 2.0f - 1.0f;
    return value < low ? low : value > 0.72f ? 0.72f : value;
}

static const struct game_pointer *pointer_events(struct vector_swarm *sim, const struct game_input *input) {
    const struct game_pointer *last = nullptr;
    for (uint32_t i = 0; input && i < input->pointer_count; i++) {
        const struct game_pointer *sample = &input->pointers[i];
        if (sample->player != 0)
            continue;
        if (sample->phase != GAME_POINTER_DOWN
            && (!sim->pointer_down || sample->view != sim->pointer_view))
            continue;
        if (sample->phase == GAME_POINTER_DOWN) {
            sim->pointer_down = true;
            sim->missing_anchor = false;
            sim->pointer_view = sample->view;
            sim->pointer_anchor[0] = sample->position[0];
            sim->pointer_anchor[1] = sample->position[1];
        } else if (sample->phase == GAME_POINTER_UP || sample->phase == GAME_POINTER_CANCEL) {
            sim->pointer_down = false;
        }
        last = sample;
    }
    return last;
}

static void steer(struct vector_swarm_arena *arena, const struct game_pointer *last) {
    if (last) {
        arena->target_x = coordinate(last->position[0], last->view_size[0], -0.72f);
        arena->target_y = coordinate(last->position[1], last->view_size[1], -0.55f);
    } else {
        float t = (float)arena->phase_ticks * 0.03f;
        arena->target_x = 0.28f * game_sin(t);
        arena->target_y = 0.10f + 0.16f * game_sin(t * 2.0f);
    }
    arena->player_x += (arena->target_x - arena->player_x) * 0.14f;
    arena->player_y += (arena->target_y - arena->player_y) * 0.14f;
}

static void pulse(struct vector_swarm_arena *arena, bool now) {
    if (now || arena->phase_ticks % 90 == 30) {
        arena->pulse_radius = 0.06f;
        arena->pulse_alpha = 1.0f;
    }
    if (arena->pulse_alpha > 0.0f) {
        arena->pulse_radius += 0.028f;
        arena->pulse_alpha -= 0.032f;
        if (arena->pulse_alpha < 0.0f)
            arena->pulse_alpha = 0.0f;
    }
}

static void update(struct vector_swarm_drone *d, const struct vector_swarm_arena *arena) {
    const float dt = 1.0f / VECTOR_SWARM_HZ;
    float dx = arena->player_x - d->x;
    float dy = arena->player_y - d->y;
    // The pulse tests distance at the beginning of the step.
    float distance = game_sqrt(dx * dx + dy * dy + 0.0025f);
    float inverse = 1.0f / distance;
    float swirl_x = -dy * inverse;
    float swirl_y = dx * inverse;
    float accel = 0.16f + 0.04f * (float)d->kind;
    d->vx = (d->vx + (dx * inverse * 0.22f + swirl_x * accel) * dt) * 0.992f;
    d->vy = (d->vy + (dy * inverse * 0.22f + swirl_y * accel) * dt) * 0.992f;
    float speed = game_sqrt(d->vx * d->vx + d->vy * d->vy);
    float limit = 0.55f + 0.08f * (float)d->kind;
    if (speed > limit) {
        float factor = limit / speed;
        d->vx *= factor;
        d->vy *= factor;
    }
    d->x += d->vx * dt;
    d->y += d->vy * dt;
    float radius = game_sqrt(d->x * d->x + d->y * d->y);
    if (radius > VECTOR_SWARM_RADIUS) {
        float factor = VECTOR_SWARM_RADIUS / radius;
        d->x *= factor;
        d->y *= factor;
        d->vx = -d->vx * 0.7f;
        d->vy = -d->vy * 0.7f;
    }
    float delta = distance - arena->pulse_radius;
    if (arena->pulse_alpha > 0.18f && delta > -0.065f && delta < 0.065f)
        d->alive = false;
}

bool vector_swarm_tick(struct vector_swarm *sim, const struct game_input *input) {
    uint8_t flags = commands(input);
    const struct game_pointer *last = pointer_events(sim, input);
    if (flags & RESET) {
        if (!despawn(sim, sim->occupied))
            return false;
        start(sim, 24);
        return true;
    }
    struct vector_swarm_arena *arena = &sim->arena;
    arena->phase_ticks++;
    if (flags & TOGGLE_BLUR)
        arena->blur_enabled = !arena->blur_enabled;
    steer(arena, last);
    pulse(arena, flags & PULSE);

    uint32_t count = 0, alive = 0, hits = 0;
    uint64_t dead = 0;
    for (uint32_t i = 0; i < VECTOR_SWARM_MAX_DRONES; ++i) {
        if (!(sim->occupied & slot_bit(i)))
            continue;
        count++;
        struct vector_swarm_drone *drone = &sim->slots[i];
        if (drone->alive) {
            update(drone, arena);
            hits += !drone->alive;
        }
        if (drone->alive)
            alive++;
        else
            dead |= slot_bit(i);
    }
    if (hits) {
        uint32_t combo = arena->combo + hits;
        arena->combo = combo < 32 ? combo : 32;
        uint32_t gain = hits * 100 * arena->combo;
        if (UINT32_MAX - arena->destroyed < hits || UINT32_MAX - arena->score < gain)
            return false;
        arena->destroyed += hits;
        arena->score += gain;
    }
    if ((flags & SPAWN) || alive < 10) {
        if (arena->wave == UINT32_MAX)
            return false;
        arena->wave++;
        if (VECTOR_SWARM_MAX_DRONES - count < 12) {
            if (!despawn(sim, dead))
                return false;
            count = alive;
        }
        uint32_t room = VECTOR_SWARM_MAX_DRONES - count;
        uint32_t batch = room < 16 ? room : 16;
        if (batch && UINT32_MAX - arena->wave < batch - 1)
            return false;
        spawn_ring(sim, batch, arena->wave, arena->phase_ticks);
    }
    return true;
}

uint32_t vector_swarm_alive(const struct vector_swarm *sim) {
    uint32_t alive = 0;
    for (uint32_t i = 0; i < VECTOR_SWARM_MAX_DRONES; ++i)
        if ((sim->occupied & slot_bit(i)) && sim->slots[i].alive)
            alive++;
    return alive;
}

uint32_t vector_swarm_snapshot(const struct vector_swarm *sim,
                               struct vector_swarm_drone out[VECTOR_SWARM_MAX_DRONES]) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < VECTOR_SWARM_MAX_DRONES; ++i)
        if (sim->occupied & slot_bit(i))
            out[count++] = sim->slots[i];
    return count;
}
