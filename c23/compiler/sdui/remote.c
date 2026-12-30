// Remote screens and the mobile X3RS ABI (LLP 1222.001 D3).
#include "../base/flags.h"
#if EXACT_SDUI
#include "remote.h"
#include "../base/file.h"

static struct sdui_remote *ensure_remote(ExactSduiHost *host, uint32_t id) {
    struct sdui_arena *arena = sdui_arena(host, id, true);
    if (arena->widget || (arena->recorded && arena->recorded->cur->sandboxed)) return nullptr;
    if (!arena->remote) arena->remote = NEW(struct sdui_remote);
    return arena->remote;
}

static struct sdui_remote *find_remote(const ExactSduiHost *host, uint32_t id) {
    struct sdui_arena *arena = sdui_arena(host, id, false);
    return arena ? arena->remote : nullptr;
}

static struct sdui_islands reconcile_islands(struct sdui_islands old, struct slice_set components,
                                              struct sdui_node_list nodes) {
    struct sdui_islands next = {};
    EACH (node, nodes) {
        if (node->kind != SDUI_COMPONENT_ISLAND) continue;
        EACH (attr, node->attrs) {
            if (attr->kind != SDUI_ISLAND_REF || !slice_set_has(components, attr->component_id))
                continue;
            struct sdui_island_key key = {attr->component_id, attr->slot_name};
            struct slice_f64_map *state = sdui_islands_get(old, key);
            sdui_islands_put(&next, key, state ? *state : (struct slice_f64_map){});
        }
    }
    return next;
}

static int32_t install(ExactSduiHost *host, uint32_t arena_id, struct sdui_remote *remote,
                       struct sdui_checkpoint next) {
    struct sdui_scene *scene = NEW(struct sdui_scene);
    host->revision = sdui_next_revision(host->revision);
    int32_t error = sdui_build_remote(host, next.skeleton, &host->registered_components,
                                      &next.slots, arena_id, host->revision, remote->scene, scene);
    if (error) return error;
    scene->skeleton_id = next.id;
    remote->islands = reconcile_islands(remote->islands, host->registered_components,
                                        next.skeleton->nodes);
    remote->component_count = host->registered_components.count;
    remote->live = next;
    remote->scene = scene;
    return EXACT_SDUI_OK;
}

static bool matches(const struct sdui_checkpoint *current, const struct sdui_frame *frame) {
    return current->skeleton && current->id == frame->skeleton_id;
}

static bool downgrade(const struct sdui_checkpoint *current, const struct sdui_frame *frame) {
    return matches(current, frame) && frame->skeleton.version < current->skeleton->version;
}

static struct sdui_checkpoint replacement(const struct sdui_frame *frame) {
    return (struct sdui_checkpoint){.skeleton = BOX(frame->skeleton), .id = frame->skeleton_id};
}

static int32_t validate_delta(const struct sdui_checkpoint *current, const struct sdui_frame *frame,
                              bool *changed) {
    if (!matches(current, frame)) return EXACT_SDUI_ERR_INVALID_DATA;
    if (frame->delta.patches.count > SDUI_MAX_SLOT_DELTA_PATCHES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    if (frame->delta.seq <= current->last_seq) return EXACT_SDUI_OK;
    struct sdui_node_list nodes = current->skeleton->nodes;
    EACH (patch, frame->delta.patches) {
        uint32_t idx = patch->cell_idx;
        if (idx >= nodes.count || !sdui_slot_field(nodes.at[idx].kind))
            return EXACT_SDUI_ERR_INVALID_DATA;
        if (!changed || *changed) continue;
        struct sdui_scalar *prev = sdui_slots_get(current->slots, idx);
        if (!prev || !sdui_scalar_equal(*prev, patch->value)) *changed = true;
    }
    return EXACT_SDUI_OK;
}

static void write_slots(struct sdui_checkpoint *next, const struct sdui_frame *frame) {
    EACH (patch, frame->delta.patches)
        sdui_slots_put(&next->slots, patch->cell_idx, patch->value);
    next->last_seq = frame->delta.seq;
}

static int32_t live_delta(ExactSduiHost *host, uint32_t arena_id, struct sdui_remote *remote,
                          const struct sdui_frame *frame) {
    bool changed = false;
    int32_t error = validate_delta(&remote->live, frame, &changed);
    if (error || frame->delta.seq <= remote->live.last_seq) return error;
    if (!changed) {
        remote->live.last_seq = frame->delta.seq;
        return EXACT_SDUI_OK;
    }
    // Registration can reveal an island or hide its fallback, changing the projection topology.
    if (remote->component_count != host->registered_components.count) {
        struct sdui_checkpoint next = remote->live;
        next.slots = COPY(next.slots);
        write_slots(&next, frame);
        return install(host, arena_id, remote, next);
    }
    struct sdui_scene *scene = NEW(struct sdui_scene);
    host->revision = sdui_next_revision(host->revision);
    error = sdui_patch_scene(host, remote->scene, frame->delta.patches, host->revision, scene);
    if (error) return error;
    scene->skeleton_id = remote->live.id;
    remote->scene = scene;
    write_slots(&remote->live, frame);
    return EXACT_SDUI_OK;
}

static int32_t check_init(ExactSduiHost *host, struct sdui_remote *remote, uint64_t stream_id,
                          const struct sdui_frame *frame) {
    if (frame->init.envelope_digest == host->envelope_digest) return EXACT_SDUI_OK;
    remote->rejected = stream_id;
    return EXACT_SDUI_ERR_PROFILE_MISMATCH;
}

// A finite response commits once. Keep sharing the live slot map until the first write.
static int32_t finite_response(ExactSduiHost *host, uint32_t arena_id, struct sdui_remote *remote,
                               uint64_t stream_id, struct sdui_frames frames) {
    struct sdui_checkpoint next = remote->live;
    bool dirty = false;
    EACH (frame, frames) {
        switch (frame->kind) {
        case SDUI_INIT: {
            int32_t error = check_init(host, remote, stream_id, frame);
            if (error) return error;
            break;
        }
        case SDUI_SKELETON:
            if (downgrade(&next, frame)) return EXACT_SDUI_ERR_INVALID_DATA;
            next = replacement(frame);
            dirty = true;
            break;
        case SDUI_SLOT_DELTA: {
            bool changed = false;
            int32_t error = validate_delta(&next, frame, &changed);
            if (error) return error;
            if (frame->delta.seq <= next.last_seq) break;
            if (changed) {
                if (!dirty) next.slots = COPY(next.slots);
                write_slots(&next, frame);
                dirty = true;
            } else {
                next.last_seq = frame->delta.seq;
            }
            break;
        }
        case SDUI_DONE:
            if (!matches(&next, frame)) return EXACT_SDUI_ERR_INVALID_DATA;
            break;
        default:
            return EXACT_SDUI_ERR_PROFILE_MISMATCH;
        }
    }
    if (remote->rejected < stream_id) remote->rejected = 0;
    if (dirty) return install(host, arena_id, remote, next);
    remote->live.last_seq = next.last_seq;
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_deliver_x3rs_stream(ExactSduiHost *host, uint32_t arena_id, uint64_t stream_id,
                                       const uint8_t *ptr, size_t len) {
    HOST_CALL;
    if (!host || (len && !ptr)) return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_remote *remote = ensure_remote(host, arena_id);
    if (!remote) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (stream_id && remote->rejected == stream_id) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (!stream_id || stream_id < remote->active) return EXACT_SDUI_OK;
    struct sdui_chunk chunk = {};
    struct sdui_stream stream = {};
    int32_t error = sdui_read_stream(&stream, ptr, len, true, &chunk);
    if (error) return error;
    struct sdui_scene *prev = remote->scene;
    error = finite_response(host, arena_id, remote, stream_id, chunk.frames);
    if (remote->scene != prev) sdui_record_scene(host, arena_id, remote->scene);
    return error;
}

int32_t exact_sdui_deliver_x3rs_frame(ExactSduiHost *host, uint32_t arena_id, uint64_t stream_id,
                                      const uint8_t *ptr, size_t len) {
    HOST_CALL;
    if (!host || (len && !ptr)) return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_remote *remote = ensure_remote(host, arena_id);
    if (!remote) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (len > SDUI_REMOTE_FRAME_BYTES) return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    struct sdui_frame frame = {};
    struct u8_list raw = {(uint8_t *)ptr, (uint32_t)len, (uint32_t)len};
    int32_t error = sdui_decode(SDUI_FIRST_PARTY, raw, &frame);
    if (error) return error;
    if (stream_id && remote->rejected == stream_id) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (!stream_id || stream_id < remote->active) return EXACT_SDUI_OK;
    struct sdui_scene *prev = remote->scene;
    switch (frame.kind) {
    case SDUI_INIT:
        error = check_init(host, remote, stream_id, &frame);
        if (remote->rejected < stream_id) remote->rejected = 0;
        return error;
    case SDUI_SKELETON:
        if (downgrade(&remote->live, &frame)) return EXACT_SDUI_ERR_INVALID_DATA;
        error = install(host, arena_id, remote, replacement(&frame));
        break;
    case SDUI_SLOT_DELTA:
        error = live_delta(host, arena_id, remote, &frame);
        break;
    case SDUI_DONE:
        return matches(&remote->live, &frame) ? EXACT_SDUI_OK : EXACT_SDUI_ERR_INVALID_DATA;
    default:
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    }
    if (remote->scene != prev) sdui_record_scene(host, arena_id, remote->scene);
    return error;
}

int32_t exact_sdui_remote_push_begin(ExactSduiHost *host, uint32_t arena_id, uint64_t stream_id,
                                     uint64_t epoch) {
    HOST_CALL;
    if (!host) return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_remote *remote = ensure_remote(host, arena_id);
    if (!remote) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (stream_id <= remote->active) return EXACT_SDUI_ERR_INVALID_DATA;
    remote->active = stream_id;
    if (remote->rejected < stream_id) remote->rejected = 0;
    remote->stream = (struct sdui_stream){};
    remote->pending = (struct sdui_checkpoint){};
    remote->pending_epoch = epoch;
    return EXACT_SDUI_OK;
}

static int32_t push_frame(ExactSduiHost *host, uint32_t arena_id, struct sdui_remote *remote,
                          const struct sdui_frame *frame, uint32_t *applied) {
    int32_t error;
    switch (frame->kind) {
    case SDUI_INIT:
        error = check_init(host, remote, remote->active, frame);
        if (error) remote->pending = (struct sdui_checkpoint){};
        return error;
    case SDUI_SKELETON:
        if (remote->pending_epoch && remote->pending_epoch == remote->epoch &&
            downgrade(&remote->live, frame)) {
            remote->pending = (struct sdui_checkpoint){};
            return EXACT_SDUI_ERR_INVALID_DATA;
        }
        remote->pending = replacement(frame);
        return EXACT_SDUI_OK;
    case SDUI_SLOT_DELTA:
        if (remote->pending.skeleton) {
            error = validate_delta(&remote->pending, frame, nullptr);
            if (error) {
                if (!matches(&remote->pending, frame) || error == EXACT_SDUI_ERR_BUDGET_EXCEEDED)
                    remote->pending = (struct sdui_checkpoint){};
                return error;
            }
            if (frame->delta.seq > remote->pending.last_seq) write_slots(&remote->pending, frame);
            return EXACT_SDUI_OK;
        } else {
            uint64_t seq = remote->live.last_seq;
            error = live_delta(host, arena_id, remote, frame);
            if (error || seq == remote->live.last_seq) return error;
        }
        break;
    case SDUI_DONE: {
        struct sdui_checkpoint next = remote->pending;
        if (!next.skeleton)
            return matches(&remote->live, frame) ? EXACT_SDUI_OK : EXACT_SDUI_ERR_INVALID_DATA;
        remote->pending = (struct sdui_checkpoint){};
        if (!matches(&next, frame)) return EXACT_SDUI_ERR_INVALID_DATA;
        error = install(host, arena_id, remote, next);
        if (error) return error;
        break;
    }
    default:
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    }
    // The cursor advances only with a committed checkpoint or a newer live delta.
    if (remote->pending_epoch) remote->epoch = remote->pending_epoch;
    if (*applied < UINT32_MAX) (*applied)++;
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_remote_push_feed(ExactSduiHost *host, uint32_t arena_id, uint64_t stream_id,
                                    const uint8_t *ptr, size_t len, uint32_t *out_applied,
                                    uint32_t *out_keepalives) {
    HOST_CALL;
    if (!host || !out_applied || !out_keepalives) return EXACT_SDUI_ERR_INVALID_ARG;
    *out_applied = 0;
    *out_keepalives = 0;
    if (len && !ptr) return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_remote *remote = ensure_remote(host, arena_id);
    if (!remote) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (stream_id && stream_id == remote->rejected) return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (!stream_id || stream_id < remote->active) return EXACT_SDUI_OK;
    if (!remote->active) remote->active = stream_id;
    if (stream_id != remote->active) return EXACT_SDUI_ERR_INVALID_DATA;
    struct sdui_chunk chunk = {};
    int32_t error = sdui_read_stream(&remote->stream, ptr, len, false, &chunk);
    if (error) return error;
    *out_keepalives = chunk.keepalives;
    struct sdui_scene *prev = remote->scene;
    EACH (frame, chunk.frames) {
        error = push_frame(host, arena_id, remote, frame, out_applied);
        if (error) break;
    }
    // A refused update cannot erase earlier commits from the same push.
    if (remote->scene != prev) sdui_record_scene(host, arena_id, remote->scene);
    return error;
}

int32_t exact_sdui_remote_resume_cursor(const ExactSduiHost *host, uint32_t arena_id,
                                        uint8_t *has_skeleton, uint64_t *epoch,
                                        uint64_t *skeleton_id, uint64_t *last_seq) {
    HOST_CALL;
    if (!host || !has_skeleton || !epoch || !skeleton_id || !last_seq)
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_remote *remote = find_remote(host, arena_id);
    *has_skeleton = remote && remote->live.skeleton;
    *epoch = remote ? remote->epoch : 0;
    *skeleton_id = remote ? remote->live.id : 0;
    *last_seq = remote ? remote->live.last_seq : 0;
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_remote_invoke_server_action(ExactSduiHost *host, uint32_t arena_id,
                                               uint32_t node_idx, uint8_t *ptr, size_t cap,
                                               size_t *len, uint64_t *digest) {
    HOST_CALL;
    if (!host || !len || !digest) return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_remote *remote = find_remote(host, arena_id);
    if (!remote) return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_skeleton *skeleton = remote->live.skeleton;
    if (!skeleton || node_idx >= skeleton->nodes.count) return EXACT_SDUI_ERR_INVALID_DATA;
    const struct sdui_action *action = &skeleton->nodes.at[node_idx].action;
    if (action->kind != SDUI_SERVER_ACTION) return EXACT_SDUI_ERR_INVALID_DATA;
    if (action->envelope_digest != host->envelope_digest ||
        !slice_set_has(host->allowed_actions, action->action_name))
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    *digest = action->envelope_digest;
    return sdui_copy(bytes_of_text(action->action_name), ptr, cap, len);
}

static int32_t island_number(const ExactSduiHost *host, uint32_t arena_id,
                             const uint8_t *component, size_t component_len,
                             const uint8_t *slot, size_t slot_len,
                             const uint8_t *key, size_t key_len, bool set, double *value) {
    struct sdui_island_key id;
    struct slice name;
    if (!host || !value || !sdui_read_string(component, component_len, &id.component) ||
        !sdui_read_string(slot, slot_len, &id.slot) || !sdui_read_string(key, key_len, &name))
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_remote *remote = find_remote(host, arena_id);
    if (!remote) return EXACT_SDUI_ERR_INVALID_ARG;
    struct slice_f64_map *state = sdui_islands_get(remote->islands, id);
    if (!state) return EXACT_SDUI_ERR_INVALID_DATA;
    double *entry = slice_f64_map_get(*state, name);
    if (set) {
        if (entry) *entry = *value;
        else slice_f64_map_put(state, slice_copy(name), *value);
    } else {
        if (!entry) return EXACT_SDUI_ERR_INVALID_DATA;
        *value = *entry;
    }
    return EXACT_SDUI_OK;
}

int32_t exact_sdui_remote_set_island_number(ExactSduiHost *host, uint32_t arena_id,
                                            const uint8_t *component, size_t component_len,
                                            const uint8_t *slot, size_t slot_len,
                                            const uint8_t *key, size_t key_len, double value) {
    HOST_CALL;
    return island_number(host, arena_id, component, component_len, slot, slot_len, key, key_len,
                         true, &value);
}

int32_t exact_sdui_remote_get_island_number(const ExactSduiHost *host, uint32_t arena_id,
                                            const uint8_t *component, size_t component_len,
                                            const uint8_t *slot, size_t slot_len,
                                            const uint8_t *key, size_t key_len, double *value) {
    HOST_CALL;
    return island_number(host, arena_id, component, component_len, slot, slot_len, key, key_len,
                         false, value);
}
#endif
