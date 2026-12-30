// game/host/src/queue.rs. Device samples expire on suspension. Commands and focus cross launches.
#if EXACT_WORLD_CHRONOBOUNCE
#include "host-private.h"
#include "../hosted/save.h"
#include <stdlib.h>
#include <string.h>

bool chrono_host_save(struct chrono_host *h, uint64_t wall, uint8_t **out, size_t *length) {
    if (wall < h->time.last_save || !out || !length) return false;
    size_t n;
    uint8_t *queue = hosted_encode_queue(&h->time.queue, &n);
    if (!queue) return false;
    bool ok = chrono_save(&h->simulation, h->time.away ? h->time.since : wall, h->time.returning, h->time.origin,
                          h->time.focused, queue, n, out, length);
    free(queue);
    if (ok) {
        hosted_release_devices(&h->time);
        h->time.last_save = wall;
    }
    return ok;
}

bool chrono_host_load(struct chrono_host *h, uint64_t wall, const uint8_t *bytes, size_t length) {
    struct chronobounce restored;
    uint64_t since, returning;
    uint8_t origin;
    bool focused;
    const uint8_t *pending;
    size_t n;
    if (!chrono_restore(&restored, bytes, length, &since, &returning, &origin, &focused, &pending, &n))
        return false;
    struct hosted_queue queue = {};
    if (!hosted_restore_queue(&queue, pending, n, chronobounce_parse_post)) {
        hosted_queue_clear(&queue);
        return false;
    }
    hosted_queue_clear(&h->time.queue);
    h->simulation = restored;
    h->time.queue = queue;
    h->time.origin = origin;
    h->time.focused = focused;
    h->time.returning = hosted_elapsed(returning, wall, since);
    h->record[0] = 0;
    return true;
}
#endif
