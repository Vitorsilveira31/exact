// game/fixtures/plant-life/src/schedule.rs and game/core/src/chance.rs
#include "internal.h"

uint64_t plant_now(const struct plant_world *w) {
    return w->tick + w->clock.away;
}

static uint64_t name_id(const char *s) {
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    while (*s)
        h = (h ^ (uint8_t)*s++) * UINT64_C(0x100000001b3);
    return h;
}

static uint64_t mix(uint64_t h, uint64_t word) {
    uint64_t x = (h + UINT64_C(0x9e3779b97f4a7c15)) ^ word;
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    return x ^ (x >> 31);
}

uint64_t plant_garden_seed(uint64_t seed) {
    uint64_t h = mix(seed, name_id("plant-life.garden.seed"));
    h = mix(mix(h, 3), name_id("plant-life.garden"));
    return mix(mix(h, 0), 0);
}

uint64_t plant_below(const struct plant_world *w, const char *purpose, uint64_t key, uint64_t at, uint64_t n) {
    uint64_t h = mix(w->clock.seed, name_id(purpose));
    return mix(mix(h, key), at) % n;
}

// A heap ordered by (garden tick, scheduling sequence) also orders ties across an absence.
static bool earlier(struct plant_event a, struct plant_event b) {
    return a.at < b.at || (a.at == b.at && a.seq < b.seq);
}

void plant_schedule(struct plant_world *w, uint64_t at, enum plant_event_kind kind, plant_entity e) {
    struct plant_schedule *s = &w->schedule;
    if (s->count == UINT32_MAX || s->seq == UINT64_MAX) {
        w->failed = true;
        return;
    }
    struct plant_event *queue = plant_reserve(w, s->queue, &s->capacity, s->count + 1, sizeof *queue);
    if (!queue)
        return;
    s->queue = queue;
    struct plant_event next = {at, ++s->seq, kind, e};
    uint32_t i = s->count++;
    while (i != 0) {
        uint32_t parent = (i - 1) / 2;
        if (!earlier(next, queue[parent]))
            break;
        queue[i] = queue[parent];
        i = parent;
    }
    queue[i] = next;
}

static struct plant_event pop(struct plant_schedule *s) {
    struct plant_event *queue = s->queue;
    struct plant_event first = queue[0];
    struct plant_event last = queue[--s->count];
    uint32_t i = 0;
    while (i < s->count / 2) {
        uint32_t child = i * 2 + 1;
        if (child + 1 < s->count && earlier(queue[child + 1], queue[child]))
            ++child;
        if (!earlier(queue[child], last))
            break;
        queue[i] = queue[child];
        i = child;
    }
    if (s->count)
        queue[i] = last;
    return first;
}

struct plant_ran plant_run_due(struct plant_world *w, uint64_t until) {
    struct plant_schedule *s = &w->schedule;
    struct plant_ran ran = {};
    while (!w->failed && s->count && s->queue[0].at <= until) {
        struct plant_event event = pop(s);
        ++ran.events;
        switch (event.kind) {
        case PLANT_GROW:
            plant_grow(w, event.entity, event.at);
            break;
        case PLANT_RIPEN:
            ran.ripened += plant_ripen_due(w, event.entity, event.at);
            break;
        case PLANT_RESTOCK:
            plant_restock(w, event.at);
            break;
        case PLANT_WEATHER:
            plant_change_weather(w, event.at);
            break;
        }
    }
    s->processed += ran.events;
    return ran;
}
