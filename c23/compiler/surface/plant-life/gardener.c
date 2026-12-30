// game/fixtures/plant-life/src/gardener.rs
#include "plant-life.h"

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

static const float SPEED = 4.0f, ACCEL = 12.0f, BRAKE = 20.0f;
static const float TURN = 14.0f, JUMP = 1.2f, GRAVITY = 9.81f;
static const float TAU = 0x1.921fb6p2f;

uint64_t plant_gesture_ticks(enum plant_gesture gesture) {
    uint64_t ms = gesture == PLANT_GESTURE_HARVEST ? 800 : 650;
    return (ms * PLANT_HZ + 999) / 1000;
}

bool plant_tile_at(uint16_t size, struct plant_vec3 p, struct plant_tile *out) {
    float x = game_round(p.x / PLANT_TILE);
    float z = game_round(-p.z / PLANT_TILE);
    if (!(x >= 0.0f && z >= 0.0f && x < size && z < size))
        return false;
    *out = (struct plant_tile){(uint16_t)x, (uint16_t)z};
    return true;
}

void plant_gesture(struct plant_world *world, enum plant_gesture gesture, struct plant_vec3 target) {
    world->gardener.gesture = gesture;
    world->gardener.began = world->tick;
    world->gardener.target = target;
    plant_dirty(world, 0);
}

static float limit(float value, float span) {
    return value < -span ? -span : value > span ? span : value;
}

static float turn_toward(float heading, float x, float z, float dt) {
    if (x * x + z * z <= 1e-5f)
        return heading;
    float s, c;
    game_sin_cos(game_atan2(x, z) - heading, &s, &c);
    return heading + limit(game_atan2(s, c), TURN * dt);
}

static void planar(struct plant_vec3 *velocity, float x, float z, float dt) {
    float length = game_sqrt(x * x + z * z);
    if (length > 1.0f) {
        x /= length;
        z /= length;
    }
    float step = (x == 0.0f && z == 0.0f ? BRAKE : ACCEL) * dt;
    float dx = x * SPEED - velocity->x, dz = z * SPEED - velocity->z;
    float distance = game_sqrt(dx * dx + dz * dz);
    if (distance <= step) {
        velocity->x = x * SPEED;
        velocity->z = z * SPEED;
    } else {
        float scale = step / distance;
        velocity->x += dx * scale;
        velocity->z += dz * scale;
    }
}

static void advance(float *position, float *velocity, float dt, float span) {
    float next = limit(*position + *velocity * dt, span);
    if ((next == -span && *velocity < 0.0f) || (next == span && *velocity > 0.0f))
        *velocity = 0.0f;
    *position = next;
}

static void vertical(float *height, float *velocity, bool jump, float dt) {
    bool grounded = *height <= 0.0f && *velocity <= 0.0f;
    if (*height < 0.0f)
        *height = 0.0f;
    if (grounded) {
        *velocity = 0.0f;
        if (!jump)
            return;
        *velocity = game_sqrt(2.0f * GRAVITY * JUMP);
    }
    *height += *velocity * dt - 0.5f * GRAVITY * dt * dt;
    *velocity -= GRAVITY * dt;
    if (*height <= 0.0f) {
        *height = 0.0f;
        *velocity = 0.0f;
    }
}

static bool changed(struct plant_vec3 a, struct plant_vec3 b) {
    return a.x != b.x || a.y != b.y || a.z != b.z;
}

void plant_walk(struct plant_world *world, float x, float y, bool jump) {
    struct plant_gardener *g = &world->gardener;
    float dt = 1.0f / PLANT_HZ;
    float span = world->plots.size * PLANT_TILE;
    struct plant_vec3 to = g->position, velocity = g->velocity;
    planar(&velocity, x, -y, dt);
    advance(&to.x, &velocity.x, dt, span);
    advance(&to.z, &velocity.z, dt, span);
    vertical(&to.y, &velocity.y, jump, dt);
    float dx = to.x - g->position.x, dz = to.z - g->position.z;
    float distance = game_sqrt(dx * dx + dz * dz);
    enum plant_gesture gesture = g->gesture;
    if (gesture != PLANT_GESTURE_NONE && world->tick >= g->began
        && world->tick - g->began >= plant_gesture_ticks(gesture))
        gesture = PLANT_GESTURE_NONE;
    if (gesture != PLANT_GESTURE_NONE) {
        dx = g->target.x - to.x;
        dz = g->target.z - to.z;
    }
    float heading = turn_toward(g->heading, dx, dz, dt);
    float pace = distance / (dt * SPEED);
    if (pace > 1.0f)
        pace = 1.0f;
    float stride = g->stride;
    if (distance > 0.0f) {
        // A full-speed tick advances less than one turn.
        stride += distance * 3.5f;
        if (stride >= TAU)
            stride -= TAU;
    }
    bool moved = changed(to, g->position);
    if (moved)
        g->position = to;
    bool active = changed(velocity, g->velocity) || gesture != g->gesture || heading != g->heading
                  || stride != g->stride || pace != g->pace;
    if (active) {
        g->velocity = velocity;
        g->gesture = gesture;
        g->heading = heading;
        g->pace = pace;
        g->stride = stride;
    }
    if (moved || active)
        plant_dirty(world, 0);
}
