// game/android/src/{product,host,pump}.rs and game/hosted/src/lib.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "product.h"
#include "gpu.h"
#include "save.h"
#include "game/executor.h"
#include <math.h>
#if EXACT_WORLD_VECTOR_SWARM
#include "../../surface/vector-swarm/host.h"
#define GAME(name) swarm_host_##name
#define PRODUCT_NAME "vector-swarm"
typedef struct swarm_host game_host;
#elif EXACT_WORLD_PLANT_LIFE
#include "../../surface/plant-life/host.h"
#include "plant.h"
#define GAME(name) plant_host_##name
#define PRODUCT_NAME "plant-life"
typedef struct plant_host game_host;
#else
#include "../../surface/chronobounce/host.h"
#define GAME(name) chrono_host_##name
#define PRODUCT_NAME "chronobounce"
typedef struct chrono_host game_host;
#endif
#include <stdlib.h>
#include <time.h>

struct game_product {
    const struct world_callbacks *host;
    game_host *simulation;
#if EXACT_WORLD_VECTOR_SWARM
    struct game_pointer last_pointer;
#elif EXACT_WORLD_PLANT_LIFE
    struct plant_sound *audio;
    struct plant_keys keys;
    struct world_bytes assets;
#endif
    struct world_gpu *gpu;
    struct world_save saves;
    uint8_t *previous;
    size_t previous_length;
    ANativeWindow *window;
    struct world_view view;
    uint32_t generation;
    uint64_t serial, wall;
    uint8_t memory, thermal;
    bool mounted, resumed, focused, world_focus, focus_known, stopped;
    const char *failure;
};

static const char *save(struct game_product *game) {
    uint8_t *data = nullptr;
    size_t length = 0;
    if (!GAME(save)(game->simulation, game->wall, &data, &length))
        return "Cannot serialize the game save.";
    const char *error = world_save_write(&game->saves, data, length, false);
    free(data);
    return error;
}

static void close_game(void *opaque) {
    struct game_product *game = opaque;
    if (game->mounted && !game->failure)
        save(game);
#if EXACT_WORLD_PLANT_LIFE
    plant_sound_close(game->audio);
    free(game->keys.items);
#endif
    world_gpu_close(game->gpu);
    if (game->simulation)
        GAME(drop)(game->simulation);
    world_save_close(&game->saves);
    free(game->previous);
    free(game);
}

static const char *bind_gpu(struct game_product *game) {
#if EXACT_WORLD_PLANT_LIFE
    bool astc = (world_gpu_capabilities(game->gpu) & 32) != 0;
    return plant_host_assets(game->simulation, game->assets.data, game->assets.size, astc);
#else
    GAME(android)(game->simulation, game->host);
#if EXACT_WORLD_VECTOR_SWARM
    swarm_host_indirect(game->simulation, (world_gpu_capabilities(game->gpu) & 1) != 0);
#endif
    return nullptr;
#endif
}

static const char *open_game(void **out, const char *files, struct world_bytes shaders,
                             struct world_bytes assets, const struct world_callbacks *host) {
    (void)shaders;
#if EXACT_WORLD_PLANT_LIFE
    if (!assets.size)
        return "Plant Life requires a separate asset bundle.";
#else
    if (assets.size)
        return "This game does not accept a separate asset bundle.";
#endif
    struct game_product *game = calloc(1, sizeof *game);
    if (!game)
        return "Cannot allocate the game mount.";
    game->host = host;
    game->generation = 1;
    game->world_focus = true;
    const char *error = world_save_open(files, &game->saves, &game->previous, &game->previous_length);
    if (!error && !(game->simulation = GAME(new)()))
        error = "Cannot open the game simulation.";
    if (!error)
        error = world_gpu_open(host->bundle, &game->gpu);
#if EXACT_WORLD_PLANT_LIFE
    game->assets = assets;
    if (!error && !(game->audio = plant_sound_open(game->simulation, host)))
        error = "Cannot allocate the Android sound controller.";
#endif
    if (!error)
        error = bind_gpu(game);
    if (error) {
        close_game(game);
        return error;
    }
    game->focus_known = !game->previous;
    *out = game;
    return nullptr;
}

static const char *recover(struct game_product *game) {
    world_gpu_close(game->gpu);
    game->gpu = nullptr;
    GAME(reset_gpu)(game->simulation);
    if (game->generation == UINT32_MAX)
        return "Vulkan device generations exhausted.";
    game->generation++;
    game->serial = 0;
    const char *error = world_gpu_open(game->host->bundle, &game->gpu);
    if (!error)
        error = bind_gpu(game);
    if (!error && game->window && world_gpu_attach(game->gpu, game->window, game->view.pixels) != VK_SUCCESS)
        error = "Cannot restore the Android surface on the recovered Vulkan device.";
    return error;
}

static const char *attach(void *opaque, ANativeWindow *window, const struct world_view *view) {
    struct game_product *game = opaque;
    if (game->failure)
        return game->failure;
    game->window = window;
    game->view = *view;
    VkResult result = world_gpu_attach(game->gpu, window, view->pixels);
    if (result == VK_ERROR_DEVICE_LOST)
        return recover(game);
    return result == VK_SUCCESS ? nullptr : "Cannot attach the Android Vulkan surface.";
}

static void detach(void *opaque) {
    struct game_product *game = opaque;
    game->window = nullptr;
#if EXACT_WORLD_PLANT_LIFE
    plant_sound_poll(game->audio, false, 0);
#endif
    GAME(stop)(game->simulation);
    if (!game->gpu)
        return;
    VkResult result = world_gpu_detach(game->gpu);
    if (result == VK_ERROR_DEVICE_LOST)
        game->failure = recover(game);
    else if (result != VK_SUCCESS)
        game->failure = "Cannot detach the Android Vulkan surface.";
}

static const char *restore(struct game_product *game, uint64_t wall) {
    game->wall = wall;
    if (game->previous) {
        const char *error = nullptr;
        if (!GAME(load)(game->simulation, wall, game->previous, game->previous_length))
            error = world_save_write(&game->saves, game->previous, game->previous_length, true);
        free(game->previous);
        game->previous = nullptr;
        if (error)
            return error;
    }
    game->mounted = true;
    return nullptr;
}

static const char *focus(struct game_product *game, uint64_t stamp) {
    bool focused = game->resumed && game->focused;
    if (game->focus_known && game->world_focus == focused)
        return nullptr;
    if (!GAME(focus)(game->simulation, stamp, focused))
        return focused ? nullptr : "The game could not accept focus loss.";
    game->focus_known = true;
    game->world_focus = focused;
#if EXACT_WORLD_PLANT_LIFE
    if (!focused)
        game->keys.count = game->keys.held = 0;
#endif
    return focused ? nullptr : save(game);
}

#if EXACT_WORLD_VECTOR_SWARM
static int32_t units(float points) {
    double raw = (double)points * 64;
    if (raw >= INT32_MAX)
        return INT32_MAX;
    if (raw <= INT32_MIN)
        return INT32_MIN;
    return (int32_t)floor(raw + 0.5);
}
#endif

static const char *handle_event(struct game_product *game, const struct world_event *event) {
    if (event->wall_ns > game->wall)
        game->wall = event->wall_ns;
    switch (event->kind) {
    case WORLD_START:
        game->memory = 0;
        game->stopped = false;
        GAME(return)(game->simulation, game->wall);
        break;
    case WORLD_STOP:
        game->stopped = true;
        game->resumed = false;
        GAME(away)(game->simulation, game->wall);
        return save(game);
    case WORLD_PAUSE:
        game->resumed = false;
        return focus(game, event->input_ns);
    case WORLD_RESUME:
        game->resumed = true;
        return focus(game, event->input_ns);
    case WORLD_FOCUS:
        game->focused = event->focus;
        return focus(game, event->input_ns);
    case WORLD_PRESSURE:
        game->memory = event->pressure.memory;
        game->thermal = event->pressure.thermal;
        break;
#if EXACT_WORLD_VECTOR_SWARM
    case WORLD_TOUCH:
    case WORLD_CANCEL: {
        struct game_pointer p = game->last_pointer;
        if (event->kind == WORLD_TOUCH) {
            p.position[0] = units(event->touch.x);
            p.position[1] = units(event->touch.y);
            p.view_size[0] = units(game->view.points[0]);
            p.view_size[1] = units(game->view.points[1]);
            p.phase = (enum game_pointer_phase)event->touch.phase;
            p.player = (uint32_t)event->touch.id;
        } else
            p.phase = GAME_POINTER_CANCEL;
        if (!swarm_host_pointer(game->simulation, event->input_ns, p))
            return "The game input queue is full.";
        game->last_pointer = p;
        break;
    }
#elif EXACT_WORLD_PLANT_LIFE
    case WORLD_KEY:
        return plant_key(&game->keys, game->simulation, event,
                         game->world_focus && game->resumed && game->focused);
#endif
    default:
        break;
    }
    return nullptr;
}

static void accept_posts(struct game_product *game, const struct world_frame *frame,
                         struct world_result *out) {
    size_t bytes;
    size_t pending = GAME(pending)(game->simulation, &bytes);
#if EXACT_WORLD_PLANT_LIFE
    pending += game->keys.held;
#endif
    while (out->consumed < frame->post_count) {
        const struct world_post *post = &frame->posts[out->consumed];
        if (pending >= 64 || post->text.size > 65536 - bytes)
            break;
        struct game_text text = {(const char *)post->text.data, (uint32_t)post->text.size};
        out->consumed++;
        // The mount consumes a refused command and keeps draining the batch.
        if (!GAME(post)(game->simulation, post->input_ns, text))
            continue;
        bytes += post->text.size;
        pending++;
    }
}

static const char *draw_frame(struct game_product *game, const struct world_frame *input,
                              struct world_result *out) {
    struct world_gpu_frame target;
    VkResult result = world_gpu_acquire(game->gpu, &target);
    if (result == VK_NOT_READY || result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_TIMEOUT)
        return nullptr;
    if (result == VK_ERROR_DEVICE_LOST)
        return recover(game);
    if (result != VK_SUCCESS)
        return "Cannot acquire the Android Vulkan image.";
    struct game_frame frame = {};
    struct game_view view = {.width = target.logical_extent.width,
                             .height = target.logical_extent.height,
                             .format = GAME_RGBA8_UNORM,
                             .indirect = (world_gpu_capabilities(game->gpu) & 1) != 0,
                             .generation = game->generation,
                             .submission = ++game->serial};
    GAME(scale)(&view, game->view.scale, game->thermal);
    const char *error = GAME(frame)(game->simulation, &frame, view, input->input_ns);
    if (!error)
        error = world_game_frame(&target, &frame);
    if (!error)
        result = world_gpu_submit(game->gpu);
    game_frame_drop(&frame);
    if (error)
        return error;
    if (result == VK_ERROR_DEVICE_LOST)
        return recover(game);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
        return nullptr;
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        return "Cannot submit the Android Vulkan frame.";
    out->presented = true;
    struct game_text hud = GAME(record)(game->simulation);
    if (hud.length)
        game->host->record(game->host->context, (struct world_bytes){(const uint8_t *)hud.at, hud.length});
#if EXACT_WORLD_PLANT_LIFE
    plant_publish(game->simulation, game->host);
    return plant_host_record_error(game->simulation);
#else
    return nullptr;
#endif
}

static const char *step(void *opaque, const struct world_frame *input, struct world_result *out) {
    struct game_product *game = opaque;
    if (game->failure)
        return game->failure;
    if (!game->mounted) {
        uint64_t wall = input->event_count ? input->events[0].wall_ns : input->wall_ns;
        game->failure = restore(game, wall);
    }
    for (size_t i = 0; i < input->event_count && !game->failure; i++)
        game->failure = handle_event(game, &input->events[i]);
    if (game->failure)
        return game->failure;
    game->resumed = input->resumed;
    game->focused = input->focused;
    if (input->wall_ns > game->wall)
        game->wall = input->wall_ns;
    game->failure = focus(game, input->input_ns);
    if (game->failure)
        return game->failure;
    accept_posts(game, input, out);
#if EXACT_WORLD_PLANT_LIFE
    plant_sound_poll(game->audio, input->attached && !game->stopped, input->input_ns);
#endif
    if (!input->attached || game->stopped || !input->resumed) {
        GAME(stop)(game->simulation);
        return nullptr;
    }

    uint8_t pressure = game->memory > game->thermal ? game->memory : game->thermal;
    uint32_t hz = pressure >= 3 ? 15 : pressure == 2 ? 30 : 120;
    game->failure = draw_frame(game, input, out);
    out->next_ns = input->input_ns + 1000000000 / hz;
    return game->failure;
}

const struct exact_world_product *exact_world_game(void) {
    static const struct exact_world_product product = {.version = 1,
                                                       .name = PRODUCT_NAME,
                                                       .open = open_game,
                                                       .attach = attach,
                                                       .detach = detach,
                                                       .frame = step,
                                                       .close = close_game};
    return &product;
}
#endif
