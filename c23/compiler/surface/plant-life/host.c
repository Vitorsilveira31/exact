// game/fixtures/plant-life/src/{contract_hud,drawn}.rs and game/hosted/src/lib.rs
#if EXACT_WORLD_PLANT_LIFE && !defined(__wasm32__)
#include "host.h"
#include "contract.h"
#include "keyboard.h"
#include "draw.h"
#include "../assets/bundle.h"
#include "../hosted/frame.h"
#include "../hosted/plant-save.h"

struct plant_host {
    struct hosted_frame time;
    struct plant_keyboard keyboard;
    struct plant_world *world;
    struct plant_hud_projector *hud;
    struct plant_audio_stream *audio;
    struct game_asset_family *assets;
    struct plant_visual *visual;
    const char *record_error;
    bool absence, failed;
};

static void *resize(void *context, void *block, size_t old_size, size_t new_size) {
    (void)context;
    (void)old_size;
    if (new_size)
        return realloc(block, new_size);
    free(block);
    return nullptr;
}

static void observe(void *context, const struct plant_cue *cue) {
    struct plant_host *h = context;
    if (!plant_hud_observe(h->hud, cue))
        h->failed = true;
    plant_audio_observe(h->audio, cue);
}

struct plant_host *plant_host_new(void) {
    struct plant_host *h = calloc(1, sizeof *h);
    if (!h)
        return nullptr;
    h->time.focused = true;
    h->time.origin = GAME_ORIGIN_APP;
    struct plant_runtime allocator = {.resize = resize};
    h->hud = plant_hud_create(allocator);
    h->audio = plant_audio_new(allocator);
    if (h->hud && h->audio) {
        struct plant_runtime host = {.context = h, .resize = resize, .cue = observe};
        h->world = plant_world_new(host, PLANT_SEED, PLANT_WORLD);
    }
    if (!h->world) {
        plant_host_drop(h);
        return nullptr;
    }
    return h;
}

void plant_host_reset_gpu(struct plant_host *h) {
    if (h->visual) {
        plant_visual_drop(h->visual);
        h->visual = nullptr;
    }
}

void plant_host_drop(struct plant_host *h) {
    if (!h)
        return;
    plant_host_reset_gpu(h);
    if (h->assets)
        game_assets_drop(h->assets);
    if (h->hud)
        plant_hud_drop(h->hud);
    if (h->audio)
        plant_audio_drop(h->audio);
    plant_world_drop(h->world);
    hosted_queue_clear(&h->time.queue);
    free(h);
}

const char *plant_host_assets(struct plant_host *h, const uint8_t *bytes, size_t length, bool astc) {
    struct game_asset_family *family = nullptr;
    const char *error = game_select_assets(bytes, length, astc, &family);
    if (error)
        return error;
    plant_host_reset_gpu(h);
    if (h->assets)
        game_assets_drop(h->assets);
    h->assets = family;
    return nullptr;
}

struct plant_audio_stream *plant_host_audio(struct plant_host *h) {
    plant_audio_retain(h->audio);
    return h->audio;
}

size_t plant_host_haptics(struct plant_host *h, struct plant_haptic *out, size_t room) {
    size_t count = plant_hud_take_haptics(h->hud, out, room > UINT32_MAX ? UINT32_MAX : (uint32_t)room);
    if (out && count == room) {
        // Both mobile queues drop the rest of a full burst before the next frame.
        struct plant_haptic extra[32];
        while (plant_hud_take_haptics(h->hud, extra, 32) == 32) {}
    }
    return count;
}

bool plant_host_post(struct plant_host *h, uint64_t stamp, struct game_text text) {
    return !h->failed && hosted_post(&h->time, stamp, text, nullptr);
}

bool plant_host_focus(struct plant_host *h, uint64_t stamp, bool focused) {
    return !h->failed && hosted_focus(&h->time, stamp, focused);
}

bool plant_host_key(struct plant_host *h, uint64_t stamp, struct game_text code, bool down) {
    if (h->failed || !code.at)
        return false;
    uint32_t key = plant_key_bit(code);
    return !key || hosted_key(&h->time, stamp, key, down);
}

static void actions(const struct hosted_frame *h, struct game_action *out) {
    const int x = !!(h->held & 8) - !!(h->held & 4);
    const int y = !!(h->held & 1) - !!(h->held & 2);
    // game/input/src/hub.rs normalizes the composite then rounds to 1/256.
    const float unit = x && y ? 181.0f / 256.0f : 1.0f;
    out[0] = (struct game_action){.name = GAME_TEXT("move"), .axis = {x * unit, y * unit}};
    for (uint32_t i = 0; i < ACTIONS; ++i) {
        uint32_t bit = 1u << (i + MOVEMENT);
        out[i + 1] = (struct game_action){
            .name = shortcuts[i].name, .held = (h->held & bit) != 0, .pressed = (h->pressed & bit) != 0,
            .released = (h->released & bit) != 0,
        };
    }
}

size_t plant_host_pending(const struct plant_host *h, size_t *bytes) {
    if (bytes)
        *bytes = h->time.queue.bytes;
    return h->time.queue.count;
}

void plant_host_stop(struct plant_host *h) {
    hosted_stop(&h->time);
}

void plant_host_away(struct plant_host *h, uint64_t wall) {
    hosted_away(&h->time, wall);
}

void plant_host_return(struct plant_host *h, uint64_t wall) {
    h->absence |= h->time.away;
    hosted_return(&h->time, wall);
}

void plant_host_scale(struct game_view *view, float scale, uint8_t thermal) {
    hosted_scale(view, scale, thermal);
}

static const char *advance(struct plant_host *h, uint64_t now, float *phase) {
    uint32_t ticks = hosted_ticks_due(&h->time, now, PLANT_HZ, phase);
    struct game_action controls[ACTIONS + 1];
    struct game_message messages[HOSTED_SLOTS + 2];
    size_t next = 0;
    for (uint32_t left = ticks; left; --left) {
        if (left == 1) {
            const char *error = plant_visual_capture(&h->visual, h->world);
            if (error)
                return error;
        }
        struct game_input input = {.tick = h->world->tick, .actions = controls, .action_count = ACTIONS + 1};
        hosted_admit(&h->time, now, left, PLANT_HZ, &next, &input, messages, nullptr);
        actions(&h->time, controls);
        bool moved = ((h->time.held | h->time.pressed | h->time.released) & 15) != 0;
        plant_keys_tick(&h->keyboard, controls, input.tick, moved);
        for (uint32_t i = 0; i < input.message_count; ++i)
            messages[i].topic = PLANT_SAY_TOPIC;
        uint8_t payload[8];
        if (h->absence) {
            uint64_t ms = h->time.returning / 1000000;
            for (unsigned k = 0; k < 8; ++k)
                payload[k] = ms >> (8 * k);
            messages[input.message_count++] = (struct game_message){GAME_TEXT("plant-life.away"), payload, 8};
        }
        if (!plant_tick(h->world, &input) || h->failed)
            return "could not advance the plant-life simulation";
        h->absence = false;
        h->time.returning = 0;
    }
    if (ticks)
        hosted_queue_clear(&h->time.queue);
    return nullptr;
}

const char *plant_host_frame(struct plant_host *h, struct game_frame *frame, struct game_view view,
                             uint64_t input_ns) {
    if (!h || !frame || !view.width || !view.height)
        return "invalid plant-life frame";
    if (h->failed)
        return "the plant-life session has stopped";
    if (h->time.away)
        return "restore the world before drawing";
    if (!h->assets)
        return "select the plant-life assets before drawing";
    const char *error = advance(h, input_ns, &view.phase);
    if (error) {
        h->failed = true;
        return error;
    }
    error = plant_draw(&h->visual, h->assets, h->world, frame, view);
    if (!error) {
        plant_presented(h->world);
        plant_audio_send(h->audio, h->world);
    }
    return error;
}

struct game_text plant_host_record(struct plant_host *h) {
    struct game_text record = {};
    h->record_error = nullptr;
    if (h->failed || !plant_hud_project(h->hud, h->world, false, &record)) {
        h->record_error = "could not project the plant-life record";
        return (struct game_text){};
    }
    if (record.length > 65536) {
        h->record_error = "surface record exceeds MAX_RECORD_BYTES";
        return (struct game_text){};
    }
    return record;
}

const char *plant_host_record_error(const struct plant_host *h) {
    return h->record_error;
}

bool plant_host_save(struct plant_host *h, uint64_t wall, uint8_t **out, size_t *length) {
    if (!h || h->failed || !out || !length || wall < h->time.last_save)
        return false;
    uint8_t keys[512];
    struct codec c = {.write = keys, .size = sizeof keys};
    if (!plant_keyboard_codec(&c, &h->keyboard))
        return false;
    size_t n;
    uint8_t *queue = hosted_encode_queue(&h->time.queue, &n);
    if (!queue)
        return false;
    bool ok = plant_save(h->world, h->time.away ? h->time.since : wall, h->time.returning,
                         h->time.origin, h->time.focused, queue, n,
                         (struct hosted_section){keys, c.at}, out, length);
    free(queue);
    if (ok) {
        hosted_release_devices(&h->time);
        h->time.last_save = wall;
    }
    return ok;
}

bool plant_host_load(struct plant_host *h, uint64_t wall, const uint8_t *bytes, size_t length) {
    if (!h || !bytes)
        return false;
    uint64_t since, returning;
    const uint8_t *queue;
    size_t n;
    struct hosted_frame time = {};
    struct hosted_section pending;
    struct plant_world *world = plant_restore(h->world->host, bytes, length, &since, &returning,
                                               &time.origin, &time.focused, &queue, &n, &pending);
    if (!world)
        return false;
    struct codec c = {.read = pending.bytes, .size = pending.size};
    struct plant_keyboard keyboard;
    if (!plant_keyboard_codec(&c, &keyboard) || !hosted_restore_queue(&time.queue, queue, n, nullptr)) {
        hosted_queue_clear(&time.queue);
        plant_world_drop(world);
        return false;
    }
    time.returning = hosted_elapsed(returning, wall, since);
    plant_host_reset_gpu(h);
    plant_hud_reset(h->hud);
    plant_world_drop(h->world);
    hosted_queue_clear(&h->time.queue);
    h->world = world;
    h->time = time;
    h->keyboard = keyboard;
    h->absence = true;
    h->record_error = nullptr;
    h->failed = false;
    return true;
}
#endif
