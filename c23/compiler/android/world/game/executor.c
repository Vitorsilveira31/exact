// gpu/vulkan/src/{lib,resources}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "internal.h"

static struct game_vk_resource **lookup(struct world_game_executor *game, enum game_kind kind,
                                        uint32_t handle) {
    struct game_vk_resource **slot = &game->live[handle % GAME_VK_BUCKETS];
    while (*slot && ((*slot)->handle != handle || (*slot)->kind != kind))
        slot = &(*slot)->next;
    return slot;
}

struct game_vk_resource *game_vk_get(struct game_vk *ctx, enum game_kind kind, uint32_t handle) {
    return handle ? *lookup(ctx->game, kind, handle) : nullptr;
}

static void drop(VkDevice device, struct game_vk_resource *resource) {
    if (resource->kind <= GAME_TEXTURE_VIEW)
        game_vk_drop_data(device, resource);
    else
        game_vk_drop_pipeline_resource(device, resource);
    free(resource);
}

static void retire(struct game_vk_flight *flight, struct game_vk_resource *resource) {
    resource->next = flight->retired;
    flight->retired = resource;
}

struct game_vk_resource *game_vk_temporary(struct game_vk *ctx, enum game_kind kind) {
    struct game_vk_resource *resource = calloc(1, sizeof *resource);
    if (resource) {
        resource->kind = kind;
        retire(ctx->flight, resource);
    }
    return resource;
}

static void retire_all(struct world_game_executor *game, struct game_vk_flight *flight) {
    for (uint32_t i = 0; i < GAME_VK_BUCKETS; ++i) {
        while (game->live[i]) {
            struct game_vk_resource *resource = game->live[i];
            game->live[i] = resource->next;
            retire(flight, resource);
        }
    }
}

static void release_slot(VkDevice device, struct game_vk_flight *flight) {
    while (flight->passes) {
        struct game_vk_pass *pass = flight->passes;
        flight->passes = pass->next;
        vkDestroyFramebuffer(device, pass->framebuffer, nullptr);
        vkDestroyRenderPass(device, pass->pass, nullptr);
        free(pass);
    }
    while (flight->retired) {
        struct game_vk_resource *resource = flight->retired;
        flight->retired = resource->next;
        drop(device, resource);
    }
}

void world_game_resize(struct world_game_executor *game) {
    if (!game)
        return;
    for (unsigned i = 0; i < WORLD_GPU_SLOTS; ++i)
        release_slot(game->device, &game->flight[i]);
    game_vk_drawer_close(game);
}

void world_game_close(struct world_game_executor *game) {
    if (!game)
        return;
    world_game_resize(game);
    retire_all(game, game->flight);
    release_slot(game->device, game->flight);
    free(game);
}

static const char *create(struct game_vk *ctx, const struct game_command *cmd) {
    enum game_kind kind = cmd->op == GAME_CREATE_BAKED_SHADER_MODULE ? GAME_SHADER_MODULE
                          : cmd->op == GAME_CREATE_COMPUTE_PIPELINE  ? GAME_COMPUTE_PIPELINE
                                                                     : (enum game_kind)cmd->op;
    struct game_vk_resource **slot = lookup(ctx->game, kind, cmd->handle);
    if (!cmd->handle || *slot)
        return "Invalid or duplicate Vulkan resource handle.";
    struct game_vk_resource *resource = calloc(1, sizeof *resource);
    if (!resource)
        return "Cannot allocate a Vulkan resource record.";
    resource->kind = kind;
    resource->handle = cmd->handle;
    // An unsuccessful creation may already have recorded a command that uses the resource.
    *slot = resource;
    return kind <= GAME_TEXTURE_VIEW ? game_vk_create_data(ctx, cmd, resource)
                                     : game_vk_create_pipeline_resource(ctx, cmd, resource);
}

static const char *record(struct game_vk *ctx) {
    const struct game_frame *frame = ctx->frame;
    for (uint32_t i = 0; i < frame->count; ++i) {
        const struct game_command *cmd = &frame->commands[i];
        const char *error = nullptr;
        switch (cmd->op) {
        case GAME_CREATE_BUFFER:
        case GAME_CREATE_TEXTURE:
        case GAME_CREATE_TEXTURE_VIEW:
        case GAME_CREATE_SAMPLER:
        case GAME_CREATE_BIND_GROUP_LAYOUT:
        case GAME_CREATE_BIND_GROUP:
        case GAME_CREATE_PIPELINE_LAYOUT:
        case GAME_CREATE_RENDER_PIPELINE:
        case GAME_CREATE_COMPUTE_PIPELINE:
        case GAME_CREATE_BAKED_SHADER_MODULE:
            error = create(ctx, cmd);
            break;
        case GAME_DESTROY: {
            struct game_vk_resource **slot = lookup(ctx->game, cmd->destroy, cmd->handle);
            if (!*slot)
                return "Missing Vulkan resource at destruction.";
            struct game_vk_resource *resource = *slot;
            *slot = resource->next;
            retire(ctx->flight, resource);
            break;
        }
        case GAME_WRITE_BUFFER:
        case GAME_WRITE_TEXTURE:
        case GAME_COPY_TEXTURE:
            error = game_vk_transfer(ctx, cmd);
            break;
        case GAME_BEGIN_RENDER_PASS:
            error = game_vk_render(ctx, &i);
            break;
        case GAME_BEGIN_COMPUTE_PASS:
            error = game_vk_compute(ctx, &i);
            break;
        case GAME_PRESENT:
            if (i + 1 != frame->count || cmd->present.surface != 1 || cmd->present.texture != frame->picture)
                return "Invalid game presentation target.";
            return game_vk_present(ctx, cmd);
        default:
            return "Unexpected game command outside a Vulkan render pass.";
        }
        if (error)
            return error;
    }
    return "Missing presentation command in the game frame.";
}

const char *world_game_frame(const struct world_gpu_frame *gpu, const struct game_frame *frame) {
    if (!gpu || !gpu->game || gpu->slot >= WORLD_GPU_SLOTS || !frame || !frame->commands || !frame->count)
        return "Incomplete Vulkan game frame.";
    struct world_game_executor *game = *gpu->game;
    if (!game) {
        game = calloc(1, sizeof *game);
        if (!game)
            return "Cannot allocate a Vulkan executor.";
        *gpu->game = game;
        game->device = gpu->device;
        vkGetPhysicalDeviceMemoryProperties(gpu->physical, &game->memory);
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(gpu->physical, &props);
        game->limits = props.limits;
    }
    if (game->device != gpu->device)
        return "Vulkan game frame belongs to another device.";
    if (game->opened && game->generation > frame->generation)
        return "Stale Vulkan game generation.";
    struct game_vk_flight *flight = &game->flight[gpu->slot];
    release_slot(game->device, flight);
    if (game->opened && game->generation == frame->generation) {
        if (frame->submission <= game->submission)
            return "Out-of-order Vulkan game submission.";
    } else {
        retire_all(game, flight);
        game->generation = frame->generation;
        game->opened = true;
    }
    game->submission = frame->submission;
    struct game_vk ctx = {.game = game, .gpu = gpu, .flight = flight, .frame = frame};
    const char *error = record(&ctx);
    const char *flush = game_vk_flush(&ctx);
    return error ? error : flush;
}
#endif
