// engine/core/src/scene_delta_host.rs
#include "core.h"

// scene_delta_host.rs:22-26
void host_publication_changed(struct host_publication *self, bool route) {
    self->offset_only = false;
    self->dirty = true;
    self->route = self->route || route;
}

// scene_delta_host.rs:36-39
void host_publication_scrolled(struct host_publication *self, const struct core_session *core) {
    self->offset_only = (!self->dirty || self->offset_only) && !scene_delta_pending_any(&core->scene.pending);
    self->dirty = true;
}

// scene_delta_host.rs:41-43
bool host_publication_offset_only(const struct host_publication *self, const struct core_session *core) {
    return self->offset_only && !host_publication_recovering(self) && !self->route
           && !scene_delta_pending_any(&core->scene.pending);
}

// scene_delta_host.rs:45-47
bool host_publication_dirty(const struct host_publication *self) {
    return self->dirty;
}

// scene_delta_host.rs:49-51
bool host_publication_routed(const struct host_publication *self) {
    return self->route;
}

// scene_delta_host.rs:52-58
bool host_publication_recovering(const struct host_publication *self) {
#if EXACT_TIER2_TEXT
    if (self->force_whole)
        return true;
#endif
    return self->recovery.some;
}

// scene_delta_host.rs:60-62
uint64_t host_publication_acknowledged_revision(const struct host_publication *self) {
    return self->acknowledged;
}

// scene_delta_host.rs:63-65
bool host_publication_in_flight(const struct host_publication *self) {
    return self->flight.some;
}

// scene_delta_host.rs:68-72
bool host_publication_has_scene(const struct host_publication *self, const struct core_session *core) {
    return !self->flight.some && self->dirty
           && (self->route || host_publication_recovering(self) || core_session_has_revision(core));
}

// scene_delta_host.rs:74-81
bool host_publication_ready(struct host_publication *self, const struct core_session *core) {
    bool ready = host_publication_has_scene(self, core);
    if (!self->flight.some) {
        self->dirty = ready;
        self->offset_only = self->offset_only && ready;
    }
    return ready;
}

// scene_delta_host.rs:82-100
bool host_publication_taken(struct host_publication *self, struct core_session *core,
                            struct u64_option revision, struct core_fault *error) {
    if (revision.some) {
        uint64_t epoch = 0;
        if (!core_session_freeze_reader(core, self->recovery, &epoch, error))
            return false;
        self->flight = (struct u64_u64_pair_option){true, {revision.value, epoch}};
        self->recovery = (struct u64_option){};
    }
    self->offset_only = false;
    self->dirty = false;
    self->route = false;
#if EXACT_TIER2_TEXT
    self->force_whole = false;
#endif
    return true;
}

// scene_delta_host.rs:101-125
bool host_publication_settle(struct host_publication *self, struct core_session *core, uint64_t revision,
                             bool present, struct core_fault *error) {
    if (present && revision != 0 && revision == self->acknowledged)
        return true;
    if (!self->flight.some || self->flight.value.first != revision) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    uint64_t epoch = self->flight.value.second;
    if (present) {
        if (!core_session_acknowledge(core, epoch, error))
            return false;
        self->acknowledged = revision;
    } else {
        uint64_t whole = 0;
        if (!core_session_republish_whole(core, epoch, &whole, error))
            return false;
        self->recovery = (struct u64_option){true, whole};
        self->acknowledged = 0;
        self->offset_only = false;
        self->dirty = true;
    }
    self->flight = (struct u64_u64_pair_option){};
    return true;
}
