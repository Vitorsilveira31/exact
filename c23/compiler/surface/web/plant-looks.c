// game/core/src/look_rows.rs and game/fixtures/plant-life/src/tuning.rs
#if EXACT_WORLD_PLANT_LIFE && EXACT_WEB_DEVELOPMENT
#include "plant.h"
#include "../../../engine/base.h"
#include "../plant-life/draw.h"
#include "../plant-life/look-codec.h"

// Every supplied value must decode. Unused keys need no retained copy.
static bool read_row(struct plant_tuning *t, uint8_t *present, uint64_t row, uint64_t key,
                     struct hosted_section bytes) {
    for (unsigned i = 0; i < sizeof look_types / sizeof *look_types; ++i) {
        const struct look_type *type = &look_types[i];
        if (row != name_id(type->name))
            continue;
        struct plant_tuning unused = {};
        uint8_t *dest = (uint8_t *)&unused + type->keys[0].offset;
        for (unsigned j = 0; j < 4 && type->keys[j].name; ++j) {
            const struct look_key *slot = &type->keys[j];
            if (key == name_id(slot->name)) {
                dest = (uint8_t *)t + slot->offset;
                *present |= slot->bit;
                break;
            }
        }
        struct codec c = {.read = bytes.bytes, .size = bytes.size};
        look_fields(&c, type->record, dest);
        return !c.failed && c.at == c.size;
    }
    return false;
}

bool web_plant_has_looks(const struct web_plant *p) {
    const struct plant_world *w = p->world;
    uint8_t used = LOOK_NIGHT | LOOK_TONE | (w->shown.overview ? LOOK_OVERVIEW : LOOK_GARDEN) | (1u << w->weather.sky);
    return (p->tuned_rows & used) == used;
}

static const char *decode(struct plant_tuning *out, uint8_t *present, const uint8_t *bytes, size_t length) {
    if (!bytes || length < 20)
        return "E0120";
    struct codec c = {.read = bytes, .size = length};
    uint64_t description = bits(&c, 0, 8);
    uint64_t checksum = bits(&c, 0, 8);
    size_t start = c.at;
    uint32_t count = bits(&c, 0, 4);
    uint64_t previous_row = 0, previous_key = 0;
    bool invalid = false;
    for (uint32_t i = 0; i < count; ++i) {
        uint64_t row = bits(&c, 0, 8), key = bits(&c, 0, 8);
        struct hosted_section value = {}, spelling = {};
        section(&c, &value);
        section(&c, &spelling);
        if (c.failed)
            return "E0120";
        if (!valid_utf8((const char *)spelling.bytes, spelling.size))
            return "E0121";
        if (row < previous_row || (row == previous_row && key <= previous_key)
            || key != game_asset_hash(spelling.bytes, spelling.size)
            || !read_row(out, present, row, key, value))
            invalid = true;
        previous_row = row;
        previous_key = key;
    }
    if (c.at != c.size)
        return "E0121";
    if (description != EXACT_PLANT_LOOK_DESCRIPTION)
        return "E0752";
    if (invalid || checksum != look_digest(description, bytes + start, length - start))
        return "E0753";
    return nullptr;
}

WEB_EXPORT(looks) uint32_t web_plant_looks(struct game_web *s) {
    struct web_plant *p = s->game;
    if (!p || !p->world)
        return web_result(s, "The garden is unavailable");
    struct plant_tuning next = {};
    uint8_t present = 0;
    const char *error = decode(&next, &present, s->bytes, s->length);
    if (!error) {
        p->tuning = next;
        p->tuned_rows = present;
        plant_visual_invalidate(p->visual);
        if (web_plant_arrived(s) && !web_plant_has_looks(p))
            error = "E0751";
    }
    return web_result(s, error);
}
#endif
