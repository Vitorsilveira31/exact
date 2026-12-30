// sdui/host/src/ffi.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "host.h"
#include "scene.h"
#include "../base/file.h"
#include "../core/core.h"

struct sdui_arena *sdui_arena(const ExactSduiHost *host, uint32_t id, bool create) {
    if (!host)
        return nullptr;
    if (create)
        return sdui_arena_map_entry(&((ExactSduiHost *)host)->arenas, id, nullptr);
    return sdui_arena_map_get(host->arenas, id);
}

bool sdui_read_string(const uint8_t *bytes, size_t len, struct slice *out) {
    if (len > UINT32_MAX || (len && (!bytes || !valid_utf8((const char *)bytes, len))))
        return false;
    *out = len ? (struct slice){(const char *)bytes, (uint32_t)len} : TEXT("");
    return true;
}

int32_t sdui_copy(struct u8_list data, uint8_t *ptr, size_t cap, size_t *len) {
    if (!len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    *len = data.count;
    if (cap < data.count)
        return EXACT_SDUI_ERR_BUFFER_TOO_SMALL;
    if (data.count) {
        if (!ptr)
            return EXACT_SDUI_ERR_INVALID_ARG;
        memcpy(ptr, data.at, data.count);
    }
    return EXACT_SDUI_OK;
}

static bool acknowledge(ExactSduiHost *host) {
    struct core_session *session = host->session;
    if (core_session_has_revision(session)) {
        uint64_t epoch;
        struct core_fault fault;
        if (!core_session_freeze_reader(session, (struct u64_option){}, &epoch, &fault)
            || !core_session_acknowledge(session, epoch, &fault))
            return false;
    }
    core_session_forget_settled_outcomes(session);
    return true;
}

const struct sdui_scene *sdui_last_scene(const ExactSduiHost *host, uint32_t id) {
    const struct sdui_arena *arena = sdui_arena(host, id, false);
    return arena && arena->recorded ? arena->recorded->cur : nullptr;
}

bool sdui_record_scene(ExactSduiHost *host, uint32_t id, struct sdui_scene *scene) {
    struct sdui_arena *arena = sdui_arena(host, id, true);
    if (arena->recorded)
        sdui_replace(arena->recorded, scene);
    else
        arena->recorded = BOX((struct sdui_recorded){.cur = scene});
    host->last_arena_id = (struct u32_option){true, id};
    host->last_texts = (struct u8_list){};
    return acknowledge(host);
}

ExactSduiHost *exact_sdui_host_create(uint64_t session_id, uint64_t envelope_digest, float height) {
    HOST_CALL;
    ExactSduiHost *host = NEW(ExactSduiHost);
    host->session_id = session_id;
    host->session = BOX(core_session_unlinked(session_id));
    host->envelope_digest = envelope_digest;
    host->viewport_height_px = isfinite(height) && height > 0 ? height : 800;
    host->last_texts = bytes_of_text(TEXT("[]"));
    return hold(host);
}

void exact_sdui_host_destroy(ExactSduiHost *host) {
    HOST_CALL;
    if (host) {
        let_go(host);
        collect_soon();
    }
}

static int32_t register_name(ExactSduiHost *host, const uint8_t *ptr, size_t len, bool action) {
    struct slice name;
    if (!host || !sdui_read_string(ptr, len, &name))
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct slice_set *names = action ? &host->allowed_actions : &host->registered_components;
    if (!slice_set_has(*names, name))
        slice_set_add(names, slice_copy(name));
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_register_component(ExactSduiHost *host, const uint8_t *name, size_t len) {
    HOST_CALL;
    return register_name(host, name, len, false);
}

int32_t exact_sdui_register_action(ExactSduiHost *host, const uint8_t *name, size_t len) {
    HOST_CALL;
    return register_name(host, name, len, true);
}

// Cache on first use so a length query and the following copy see identical bytes.
static struct u8_list last_texts(const ExactSduiHost *host) {
    if (!host->last_texts.count && host->last_arena_id.some) {
        const struct sdui_scene *scene = sdui_last_scene(host, host->last_arena_id.value);
        ((ExactSduiHost *)host)->last_texts = sdui_texts_json(scene);
    }
    return host->last_texts;
}

int32_t exact_sdui_unmount_arena(ExactSduiHost *host, uint32_t id) {
    HOST_CALL;
    if (!host)
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_scene *scene = sdui_last_scene(host, id);
    if (scene && scene->nodes.count) {
        if (sdui_evict_scene(host, scene))
            return EXACT_SDUI_ERR_INVALID_DATA;
        acknowledge(host);
        if (scene->sandboxed)
            host->sandboxed_slots -= scene->nodes.count;
    }
    if (host->last_arena_id.some && host->last_arena_id.value == id) {
        last_texts(host);
        host->last_arena_id.some = false;
    }
    // The collector scans the full allocation, including the vacated last entry.
    if (sdui_arena_map_remove(&host->arenas, id, nullptr))
        host->arenas.at[host->arenas.count].value = (struct sdui_arena){};
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_open_artifact_sheet(ExactSduiHost *host, const uint8_t *ptr, size_t len, bool large) {
    HOST_CALL;
    struct slice id;
    if (!host || !sdui_read_string(ptr, len, &id))
        return EXACT_SDUI_ERR_INVALID_ARG;
    host->artifact_id = (struct slice_option){true, slice_copy(id)};
    host->large_detent = large;
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_dismiss_artifact_sheet(ExactSduiHost *host) {
    HOST_CALL;
    if (!host)
        return EXACT_SDUI_ERR_INVALID_ARG;
    host->artifact_id = (struct slice_option){};
    host->large_detent = false;
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_copy_last_texts_json(const ExactSduiHost *host, uint8_t *ptr, size_t cap, size_t *len) {
    HOST_CALL;
    if (!host || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    return sdui_copy(last_texts(host), ptr, cap, len);
}

int32_t exact_sdui_copy_projected_scene_json(const ExactSduiHost *host, uint8_t *ptr, size_t cap,
                                             size_t *len) {
    HOST_CALL;
    if (!host || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_scene *scene =
        host->last_arena_id.some ? sdui_last_scene(host, host->last_arena_id.value) : nullptr;
    return sdui_copy(scene ? sdui_scene_json(scene) : bytes_of_text(TEXT("{}")), ptr, cap, len);
}

int32_t exact_sdui_copy_arena_projected_scene_json(const ExactSduiHost *host, uint32_t id, uint8_t *ptr,
                                                   size_t cap, size_t *len) {
    HOST_CALL;
    const struct sdui_scene *scene = sdui_last_scene(host, id);
    if (!scene || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    return sdui_copy(sdui_scene_json(scene), ptr, cap, len);
}

int32_t exact_sdui_copy_arena_projected_scene_bin(const ExactSduiHost *host, uint32_t id, uint32_t since,
                                                  uint8_t *ptr, size_t cap, size_t *len) {
    HOST_CALL;
    const struct sdui_arena *arena = sdui_arena(host, id, false);
    if (!arena || !arena->recorded || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct u8_list bytes;
    int32_t status = sdui_prj1(arena->recorded, since, &bytes);
    if (status) {
        *len = 0;
        return status;
    }
    return sdui_copy(bytes, ptr, cap, len);
}
#endif
