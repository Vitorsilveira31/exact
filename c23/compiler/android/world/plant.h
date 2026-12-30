#ifndef EXACT_ANDROID_WORLD_PLANT_H
#define EXACT_ANDROID_WORLD_PLANT_H
#include "product.h"
#include "../../surface/plant-life/host.h"

struct plant_sound;
struct plant_sound *plant_sound_open(struct plant_host *simulation, const struct world_callbacks *host);
void plant_sound_poll(struct plant_sound *sound, bool foreground, uint64_t now);
void plant_sound_close(struct plant_sound *sound);

struct plant_contact {
    int32_t code, device, scan;
};
struct plant_keys {
    struct plant_contact *items;
    size_t count, capacity, held;
};
const char *plant_key(struct plant_keys *keys, struct plant_host *simulation, const struct world_event *event,
                      bool focused);
void plant_publish(struct plant_host *simulation, const struct world_callbacks *host);
#endif
