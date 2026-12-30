// game/fixtures/{plant-life,vector-swarm}-contract-web/src/lib.rs
#include "worker.h"
#include "../hosted/codec.h"
#include <stdlib.h>
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "../plant-life/contract.h"
enum { HUD_MAX = PLANT_HUD_JSON_MAX_BYTES };
#else
enum { HUD_MAX = 4096 };
#endif

struct web_bridge {
    uint64_t epoch;
    bool publications, omit_hud;
};

static const struct game_text hud_name = GAME_TEXT("hud_json");

void web_bridge_drop(struct game_web *s) {
    free(s->bridge);
    s->bridge = nullptr;
}

WEB_EXPORT(bridge_new) struct web_bridge *bridge_new(struct game_web *s, bool publications) {
    struct web_bridge *reader = calloc(1, sizeof *reader);
    if (!reader)
        return nullptr;
    reader->publications = publications;
    web_bridge_drop(s);
    s->bridge = reader;
#if EXACT_WORLD_PLANT_LIFE
    struct web_plant *p = s->game;
    p->cues_attached = publications;
    plant_hud_reset(p->hud);
#endif
    return reader;
}

#if EXACT_WORLD_PLANT_LIFE
WEB_EXPORT(messages_attach) uint32_t messages_attach(struct game_web *s, struct web_bridge *reader) {
    if (!reader || reader != s->bridge)
        return web_result(s, "E0117");
    struct web_plant *p = s->game;
    p->cues_attached = true;
    return 0;
}
#endif

WEB_EXPORT(bridge_omit) uint32_t bridge_omit(struct game_web *s, struct web_bridge *reader) {
    if (!reader || reader != s->bridge || !s->bytes)
        return 1;
    struct codec input = {.read = s->bytes, .size = s->length};
    struct hosted_section part = {};
    section(&input, &part);
    if (input.failed || input.at != input.size)
        return 1;
    struct game_text name = {(const char *)part.bytes, part.size};
    uint32_t cursor = 0, code;
    while (cursor < name.length)
        if (!game_next_scalar(name, &cursor, &code))
            return 1;
    if (game_text_equal(name, hud_name))
        reader->omit_hud = true;
    return 0;
}

WEB_EXPORT(bridge_holding) uint32_t bridge_holding(struct game_web *s) {
    if (!s->made)
        return web_result(s, "E0100");
    return web_result(s, web_holding(s) ? nullptr : "Could not encode held inputs");
}

WEB_EXPORT(bridge_history) uint64_t bridge_history(struct game_web *s, const struct web_bridge *reader) {
    return reader && reader == s->bridge && reader->publications ? s->history : 0;
}

// A HostRecord contains its kind, a length-prefixed name and a length-prefixed
// payload. The publication itself is a Data string with its own length.
static void packet(struct codec *out, struct game_text text, bool snapshot) {
    if (!text.at && !snapshot)
        return;
    fixed(out, (unsigned)snapshot + (text.at != nullptr), 4);
    if (text.at) {
        bool refuse = text.length > HUD_MAX;
        fixed(out, refuse ? 4 : 0, 1);
        struct hosted_section name = {(const uint8_t *)hud_name.at, hud_name.length};
        section(out, &name);
        if (refuse) {
            fixed(out, 9 + name.size, 4);
            fixed(out, 0, 1);
            fixed(out, text.length + 4, 4);
            fixed(out, HUD_MAX, 4);
            literal(out, hud_name.at);
        } else {
            struct hosted_section json = {(const uint8_t *)text.at, text.length};
            fixed(out, text.length + 4, 4);
            section(out, &json);
        }
    }
    if (snapshot) {
        fixed(out, 5, 1);
        fixed(out, 0, 4);
        fixed(out, 0, 4);
    }
}

WEB_EXPORT(bridge_take) uint32_t bridge_take(struct game_web *s, struct web_bridge *reader) {
    if (!reader || reader != s->bridge)
        return web_result(s, "E0117");
    uint64_t epoch = bridge_history(s, reader);
    bool snapshot = epoch != reader->epoch;
    struct game_text text = {};
    if (reader->publications && !reader->omit_hud) {
        if (!s->made)
            return web_result(s, "E0100");
        const char *error = game_web_hud(s, snapshot, &text);
        if (error)
            return web_result(s, error);
    }
    struct codec measure = {.size = SIZE_MAX};
    packet(&measure, text, snapshot);
    struct codec out = {.write = web_output(s, measure.at), .size = measure.at};
    if (!out.write)
        return web_result(s, "Could not allocate a publication packet");
    packet(&out, text, snapshot);
    reader->epoch = epoch;
    return 0;
}
