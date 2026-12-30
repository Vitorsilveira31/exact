#ifndef COMPILER_SURFACE_PLANT_LIFE_GARDENER_H
#define COMPILER_SURFACE_PLANT_LIFE_GARDENER_H
#include <stdint.h>
#include "../game-math.h"

struct plant_world;
struct plant_vec3 {
    float x, y, z;
};

enum plant_gesture {
    PLANT_GESTURE_NONE,
    PLANT_GESTURE_PLANT,
    PLANT_GESTURE_WATER,
    PLANT_GESTURE_HARVEST,
    PLANT_GESTURE_FEED,
    PLANT_GESTURE_REFILL,
};

struct plant_gardener {
    struct plant_vec3 position, velocity;
    float heading, stride, pace;
    enum plant_gesture gesture;
    uint64_t began;
    struct plant_vec3 target;
};

struct plant_tile {
    uint16_t x, z;
};

bool plant_tile_at(uint16_t size, struct plant_vec3 p, struct plant_tile *out);
uint64_t plant_gesture_ticks(enum plant_gesture gesture);
void plant_gesture(struct plant_world *world, enum plant_gesture gesture, struct plant_vec3 target);
void plant_walk(struct plant_world *world, float x, float y, bool jump);

#endif
