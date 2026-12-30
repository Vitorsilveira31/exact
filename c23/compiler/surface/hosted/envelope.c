// game/hosted/src/envelope.rs
#include "codec.h"
#include <stdlib.h>

static bool envelope(struct codec *c, struct hosted_save *save) {
    literal(c, "EXACT3HW\002");
    save->since = bits(c, save->since, 8);
    save->returning = bits(c, save->returning, 8);
    save->least_origin = (uint8_t)bits(c, save->least_origin, 1);
    save->focused = flag(c, save->focused);
    section(c, &save->simulation);
    section(c, &save->settings);
    section(c, &save->queue);
    section(c, &save->record);
    return !c->failed && c->at == c->size && save->least_origin <= 3;
}

bool hosted_pack(const struct hosted_save *save, uint8_t **bytes, size_t *size) {
    size_t length = 9 + 8 + 8 + 2 + 4 * 4;
    const struct hosted_section parts[] = {save->simulation, save->settings, save->queue, save->record};
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; ++i) {
        if (parts[i].size > UINT32_MAX || parts[i].size > SIZE_MAX - length
            || (parts[i].size && !parts[i].bytes))
            return false;
        length += parts[i].size;
    }
    struct codec c = {.write = malloc(length), .size = length};
    struct hosted_save source = *save;
    if (!c.write || !envelope(&c, &source)) {
        free(c.write);
        return false;
    }
    *bytes = c.write;
    *size = length;
    return true;
}

bool hosted_unpack(const uint8_t *bytes, size_t size, struct hosted_save *save) {
    struct codec c = {.read = bytes, .size = size};
    struct hosted_save restored = {};
    if (!bytes || !envelope(&c, &restored))
        return false;
    *save = restored;
    return true;
}
