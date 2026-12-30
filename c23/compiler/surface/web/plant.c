// game/fixtures/plant-life-contract-web/src/lib.rs and game/session/src/origin.rs
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "../hosted/codec.h"
#include "../plant-life/draw.h"
#include <stdlib.h>

static void *resize(void *context, void *block, size_t old_size, size_t new_size) {
    (void)context;
    (void)old_size;
    if (new_size)
        return realloc(block, new_size);
    free(block);
    return nullptr;
}

static void observe(void *context, const struct plant_cue *cue) {
    struct web_plant *p = context;
    if (p->cues_attached) {
        if (!plant_hud_observe(p->hud, cue))
            p->failed = true;
        // The browser bridge publishes the note only. Native haptics have no reader here.
        struct plant_haptic unused;
        plant_hud_take_haptics(p->hud, &unused, 1);
    }
    web_plant_sound_observe(p, cue);
}

const char *game_web_new(struct game_web *s) {
    struct web_plant *p = calloc(1, sizeof *p);
    if (!p)
        return "Could not allocate the garden session";
    p->hud = plant_hud_create((struct plant_runtime){.resize = resize});
    if (!p->hud) {
        free(p);
        return "Could not allocate the garden HUD";
    }
    s->game = p;
    return nullptr;
}

static void drop_visual(struct web_plant *p) {
    if (p->visual) {
        plant_visual_drop(p->visual);
        p->visual = nullptr;
    }
}

void game_web_drop(struct game_web *s) {
    struct web_plant *p = s->game;
    if (!p)
        return;
    drop_visual(p);
    web_plant_sound_drop(p);
    web_plant_assets_drop(p);
    plant_hud_drop(p->hud);
    plant_world_drop(p->world);
    free(p);
    s->game = nullptr;
}

uint32_t game_web_hz(void) {
    return PLANT_HZ;
}

static bool decode_args(const uint8_t *bytes, size_t len, bool *paused, enum plant_placement *placement) {
    struct codec args = {.read = bytes, .size = len};
    *paused = flag(&args, false);
    uint32_t kind = bits(&args, 0, 4);
    fixed(&args, 0, 4);
    if (args.failed || args.at != args.size || kind > PLANT_CHILD)
        return false;
    *placement = (enum plant_placement)kind;
    return true;
}

const char *game_web_make(struct game_web *s, const uint8_t *args, uint32_t len, uint64_t seed) {
    struct web_plant *p = s->game;
    if (!p || p->world)
        return "The garden session already has a world";
    if (!args)
        return "Missing garden arguments";
    bool paused;
    enum plant_placement placement;
    if (!decode_args(args, len, &paused, &placement))
        return "E0104";
    struct plant_runtime host = {.context = p, .resize = resize, .cue = observe};
#if EXACT_WEB_DEVELOPMENT
    p->tuning = PLANT_TUNING;
    p->tuned_rows = UINT8_MAX;
    host.tuning = &p->tuning;
#endif
    struct plant_world *world = plant_world_new(host, seed, placement);
    if (!world)
        return "Could not allocate the garden";
    const char *error = web_plant_shelf_new(p);
    if (error) {
        plant_world_drop(world);
        return error;
    }
    p->world = world;
    p->presented = 1;
    s->paused = paused;
    p->argument_placement = placement;
    return nullptr;
}

const char *game_web_arguments(struct game_web *s, const uint8_t *args, uint32_t len) {
    struct web_plant *p = s->game;
    bool paused;
    enum plant_placement placement;
    if (!p || !p->world || !args || !decode_args(args, len, &paused, &placement))
        return "Invalid garden arguments";
    // Rules takes placement at setup. Only the pause argument is live.
    s->paused = paused;
    p->argument_placement = placement;
    return nullptr;
}

const char *game_web_tick(struct game_web *s, const struct game_input *input, bool last) {
    struct web_plant *p = s->game;
    if (!p || !p->world || p->failed)
        return "The garden is unavailable";
    if (last) {
#if EXACT_WEB_DEVELOPMENT
        if (!web_plant_has_looks(p))
            return "E0751";
#endif
        const char *error = plant_visual_capture(&p->visual, p->world);
        if (error)
            return error;
    }
    if (!plant_tick(p->world, input) || p->failed)
        return "Could not advance the garden";
    return nullptr;
}

const char *game_web_draw(struct game_web *s, struct game_frame *frame, struct game_view view) {
    struct web_plant *p = s->game;
    if (!p || !p->world || p->failed)
        return "The garden is unavailable";
    if (!web_plant_arrived(s))
        return "E0171";
#if EXACT_WEB_DEVELOPMENT
    if (!web_plant_has_looks(p))
        return "E0751";
#endif
    const char *error = plant_draw(&p->visual, p->assets, p->world, frame, view);
    if (!error)
        plant_presented(p->world);
    return error;
}

void game_web_rebuild(struct game_web *s) {
    struct web_plant *p = s->game;
    if (p) {
        drop_visual(p);
        web_plant_assets_rebuild(p);
    }
}

void web_plant_restored(struct game_web *s) {
    struct web_plant *p = s->game;
    plant_visual_invalidate(p->visual);
    web_plant_sound_reset(p);
    plant_hud_reset(p->hud);
    p->failed = false;
}

const char *game_web_hud(struct game_web *s, bool snapshot, struct game_text *out) {
    struct web_plant *p = s->game;
    if (!p || !p->world || p->failed || !plant_hud_project(p->hud, p->world, snapshot, out))
        return "Could not project the garden HUD";
    return nullptr;
}

// Drawn reads the immutable art from the catalogue and registers no supplied
// simulation resource. Session::supply therefore reports no content source.
WEB_EXPORT(content) uint32_t web_plant_content(struct game_web *s) {
    return web_result(s, "E0191");
}
#endif
