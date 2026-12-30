// engine/core-engine/src/draw_records.rs
#include "draw-records.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "../canvas/list.h"
#if EXACT_APP_CALLS
#include "draw-resources.h"
#endif

static void retire(struct record *record, struct u64_list *retired) {
    if (record->recorder)
        PUSH(retired, TAKE(&record->recorder));
    record->reset = true;
    if (record->gradients.room > 16)
        record->gradients = (struct u32_list){};
    else
        record->gradients.count = 0;
}

static void invalidate(struct record *record, enum draw_cause cause, struct u64_list *retired) {
    if (record->pending || record->list.some || cause == DRAW_CAUSE_GEOMETRY)
        retire(record, retired);
    record->cause = cause;
    record->version = 0;
    record->pending = false;
    record->list = (struct draw_list_option){};
    record->failure = (struct draw_failure_option){};
}

static struct draw_identity identity(const struct record *record, uint64_t session,
                                     const struct draw_stamp *incarnation) {
    return (struct draw_identity){session, *incarnation, record->inputs.node, record->inputs.generation,
                                  record->version};
}

static void schedule_draw(struct sets *sets, struct u32_u32_pair key, const struct record *record) {
#if EXACT_APP_CALLS
    if (record->waiting.some)
        return;
#else
    (void)record;
#endif
    u32_u32_pair_set_add(&sets->due, key);
}

static void remove_record(struct sets *sets, struct u32_u32_pair key, struct record *record) {
    retire(record, &sets->retirements);
#if EXACT_APP_CALLS
    if (record->waiting.some) {
        struct slice resource = record->waiting.value;
        struct u32_u32_pair_set *keys = slice_u32_u32_pair_set_map_get(sets->waiting, resource);
        if (keys) {
            u32_u32_pair_set_remove(keys, key);
            if (!keys->count)
                slice_u32_u32_pair_set_map_remove(&sets->waiting, resource, nullptr);
        }
    }
#endif
    u32_u32_pair_set_remove(&sets->due, key);
    u32_u32_pair_set_remove(&sets->retry, key);
    u32_u32_pair_set_remove(&sets->ready, key);
    u32_u32_pair_set_remove(&sets->cleared, key);
#if EXACT_CANVAS_IMAGES
    u32_u32_pair_set_remove(&sets->mounting, key);
#endif
}

static void changed(struct sets *sets, struct u32_u32_pair key, struct record *record, enum draw_cause cause) {
    invalidate(record, cause, &sets->retirements);
    u32_u32_pair_set_remove(&sets->ready, key);
    u32_u32_pair_set_remove(&sets->retry, key);
    schedule_draw(sets, key, record);
}

static bool apply_inputs(struct sets *sets, struct u32_u32_pair key, struct record *record,
                         const struct draw_layout *inputs) {
    bool moved = !record->content.some || !draw_box_equal(record->content.value, inputs->content);
    if (!moved && draw_environment_equal(record->environment, inputs->environment))
        return false;
    if (record->content.some) {
        if (moved)
            u32_u32_pair_set_add(&sets->cleared, key);
        if (record->environment.p3 != inputs->environment.p3)
            retire(record, &sets->retirements);
        changed(sets, key, record, moved ? DRAW_CAUSE_GEOMETRY : DRAW_CAUSE_STYLE);
    } else {
        schedule_draw(sets, key, record);
    }
    record->content = (struct draw_box_option){true, inputs->content};
    record->environment = inputs->environment;
    return true;
}

// Compact once after a pass. Clear the unused entries so they cannot retain old command lists.
static void shrink_records(struct u32_u32_pair_record_map *records, uint32_t kept) {
    uint32_t removed = records->count - kept;
    if (!removed)
        return;
    records->count = kept;
    if ((records->room > 64 && (uint64_t)kept * 4 < records->room) || (!kept && records->room > 16)) {
        uint32_t room = kept < 16 ? 16 : kept;
        struct u32_u32_pair_record_map_entry *at = allocate(room * sizeof *at);
        memcpy(at, records->at, kept * sizeof *at);
        records->at = at;
        records->room = room;
    } else {
        memset(records->at + kept, 0, removed * sizeof *records->at);
    }
}

void draw_records_observe(struct draw_records *self, struct canvas_binding_list live, double now_ms) {
    if (++self->observe_epoch == 0) {
        EACH (entry, self->records)
            entry->value.seen = 0;
        self->observe_epoch = 1;
    }
    uint32_t seen = 0;
    EACH (binding, live) {
        struct u32_u32_pair key = {binding->node, binding->generation};
        bool fresh;
        struct record *record = u32_u32_pair_record_map_entry(&self->records, key, &fresh);
        if (fresh) {
            *record = (struct record){
                .inputs = *binding,
                .mounted = now_ms,
                .cause = DRAW_CAUSE_MOUNT,
                .seen = self->observe_epoch,
                .reset = true,
#if EXACT_CANVAS_IMAGES
                .first_draw = true,
#endif
            };
            schedule_draw(&self->sets, key, record);
            seen++;
        } else {
            seen += REPLACE(&record->seen, self->observe_epoch) != self->observe_epoch;
            if (!canvas_binding_equal(&record->inputs, binding)) {
                record->inputs = *binding;
                changed(&self->sets, key, record, DRAW_CAUSE_ARGUMENTS);
            }
        }
    }
    if (seen == self->records.count)
        return;
    uint32_t kept = 0;
    EACH (entry, self->records) {
        if (entry->value.seen == self->observe_epoch)
            self->records.at[kept++] = *entry;
        else
            remove_record(&self->sets, entry->key, &entry->value);
    }
    shrink_records(&self->records, kept);
}

#if EXACT_APP_CALLS
void draw_records_wake(struct draw_records *self, struct slice_set resources) {
    EACH (resource, resources) {
        struct u32_u32_pair_set keys;
        if (!slice_u32_u32_pair_set_map_remove(&self->sets.waiting, *resource, &keys))
            continue;
        EACH (key, keys) {
            struct record *record = u32_u32_pair_record_map_get(self->records, *key);
            if (record) {
                record->waiting = (struct slice_option){};
                u32_u32_pair_set_add(&self->sets.due, *key);
            }
        }
    }
}
#endif

void draw_records_laid_out(struct draw_records *self, const struct core_engine_core_engine *core,
                           struct u32_option accent, draw_layout_reader read) {
    uint32_t kept = 0;
    EACH (entry, self->records) {
        struct draw_layout inputs;
        if (read(core, entry->key, accent, &inputs)) {
            apply_inputs(&self->sets, entry->key, &entry->value, &inputs);
            self->records.at[kept++] = *entry;
        } else {
            remove_record(&self->sets, entry->key, &entry->value);
        }
    }
    shrink_records(&self->records, kept);
}

enum verdict draw_records_check_layout(struct draw_records *self, struct u32_u32_pair key,
                                       const struct draw_layout *inputs) {
    struct record *record = u32_u32_pair_record_map_get(self->records, key);
    if (!inputs || !record)
        return VERDICT_OWNER_GONE;
    return apply_inputs(&self->sets, key, record, inputs) ? VERDICT_STALE_GENERATION : VERDICT_ACCEPTED;
}

bool draw_records_take(struct draw_records *self, uint64_t session, const struct draw_stamp *incarnation,
                       double scale, double time_ms,
#if EXACT_APP_CALLS
                       const struct draw_resources_resources *resources,
#endif
                       struct draw_request_list *out, struct slice *error) {
    struct draw_request_list requests = {};
    struct sets *sets = &self->sets;
    size_t room = TAKE(&self->room);
    struct u32_u32_pair_set due = TAKE(&sets->due);
    // Only previously refused requests consume a queue slot. Retry them before new work.
    while ((room && sets->retry.count) || due.count) {
        struct u32_u32_pair key;
        if (room && sets->retry.count) {
            key = *POP_FRONT(&sets->retry);
            room--;
        } else {
            key = *POP_FRONT(&due);
        }
        struct record *record = u32_u32_pair_record_map_get(self->records, key);
        if (!record)
            continue;
#if EXACT_APP_CALLS
        struct u64_slice_option_pair status = draw_resources_status(resources, record->inputs.name);
        if (status.second.some) {
            struct u32_u32_pair_set *keys =
                slice_u32_u32_pair_set_map_entry(&sets->waiting, status.second.value, nullptr);
            u32_u32_pair_set_add(keys, key);
            record->waiting = status.second;
#if EXACT_CANVAS_IMAGES
            u32_u32_pair_set_remove(&sets->mounting, key);
#endif
            continue;
        }
        record->resource_stamp = status.first;
#endif
        if (!record->content.some)
            continue;
        struct draw_box content = record->content.value;
        if (round(content.width * scale) < 1 || round(content.height * scale) < 1) {
#if EXACT_CANVAS_IMAGES
            u32_u32_pair_set_remove(&sets->mounting, key);
#endif
            continue;
        }
        if (self->sequence == UINT64_MAX) {
            *error = TEXT("draw versions exhausted; reopen the session");
            return false;
        }
        record->version = ++self->sequence;
        if (!record->recorder)
            record->recorder = record->version;
        record->pending = true;
#if EXACT_CANVAS_IMAGES
        if (record->first_draw)
            u32_u32_pair_set_add(&sets->mounting, key);
#endif
        struct draw_identity id = identity(record, session, incarnation);
        struct plan_value args = {.kind = PLAN_VALUE_LIST, .list = record->inputs.values};
        PUSH(&requests, (struct draw_request){
            .capability.value = {.kind = DRAWING_DOOR_DRAW, .draw = id},
            .identity = id,
            .surface = record->inputs.name,
            .args = plan_value_to_bytes(&args),
            .names = COPY(record->inputs.names),
            .content = content,
            .environment = record->environment,
            .scale = scale,
            .time_ms = time_ms,
            .mounted_ms = record->mounted,
            .cause = record->cause,
            .recorder = record->recorder,
        });
    }
    *out = requests;
    return true;
}

void draw_records_queue_room(struct draw_records *self, size_t room) {
    self->room = room;
}

struct u64_list draw_records_retirements(struct draw_records *self) {
    return TAKE(&self->sets.retirements);
}

static const struct record *by_node(const struct draw_records *self, uint32_t node) {
    struct u32_u32_pair key = {node, 0};
    uint32_t i = sorted_place(self->records.at, self->records.count, sizeof *self->records.at,
                              &key, u32_u32_pair_order);
    if (i == self->records.count || self->records.at[i].key.first != node)
        return nullptr;
    return &self->records.at[i].value;
}

struct slice_option draw_records_surface_by_node(const struct draw_records *self, uint32_t node) {
    const struct record *record = by_node(self, node);
    return record ? (struct slice_option){true, record->inputs.name} : (struct slice_option){};
}

const struct draw_failure *draw_records_failure_by_node(const struct draw_records *self, uint32_t node) {
    const struct record *record = by_node(self, node);
    return record && record->failure.some ? &record->failure.value : nullptr;
}

enum verdict draw_records_check(const struct draw_records *self, struct u32_u32_pair key, uint64_t version) {
    const struct record *record = u32_u32_pair_record_map_get(self->records, key);
    if (!record)
        return VERDICT_OWNER_GONE;
    if (record->version != version)
        return VERDICT_STALE_GENERATION;
    return record->pending ? VERDICT_ACCEPTED : VERDICT_CONSUMED;
}

#if EXACT_APP_CALLS
enum verdict draw_records_check_resources(struct draw_records *self, struct u32_u32_pair key,
                                          const struct draw_resources_resources *resources) {
    struct record *record = u32_u32_pair_record_map_get(self->records, key);
    if (!record)
        return VERDICT_OWNER_GONE;
    struct u64_slice_option_pair status = draw_resources_status(resources, record->inputs.name);
    if (record->resource_stamp == status.first && !status.second.some)
        return VERDICT_ACCEPTED;
    changed(&self->sets, key, record, DRAW_CAUSE_ARGUMENTS);
    return VERDICT_STALE_GENERATION;
}
#endif

static enum verdict check_lists(struct record *record, struct api_reply reply,
                                struct draw_list_draw_failure_result *result) {
    struct slice reason = TEXT("use a draw reply for a draw capability");
    if (reply.kind == API_REPLY_DRAWN) {
        *result = reply.drawn;
        if (!result->ok)
            return VERDICT_ACCEPTED;
        EACH (bytes, result->value.lists) {
            struct slice error;
            if (!canvas_list_check(*bytes, &record->gradients, &error)) {
                reason = format("invalid canvas list: {}", error);
                goto refused;
            }
        }
        return VERDICT_ACCEPTED;
    }
refused:
    *result = (struct draw_list_draw_failure_result){
        .ok = false,
        .error = {.kind = DRAW_FAILURE_UNAVAILABLE, .unavailable = reason},
    };
    return VERDICT_COMMIT_REFUSED;
}

enum verdict draw_records_deliver_checked(struct draw_records *self, struct u32_u32_pair key, struct api_reply reply) {
    struct record *record = u32_u32_pair_record_map_get(self->records, key);
    if (!record)
        return VERDICT_OWNER_GONE;
    record->pending = false;
    struct draw_list_draw_failure_result result;
    enum verdict verdict = check_lists(record, reply, &result);
    if (!result.ok && result.error.kind == DRAW_FAILURE_FULL) {
        u32_u32_pair_set_add(&self->sets.retry, key);
        return verdict;
    }
#if EXACT_CANVAS_IMAGES
    u32_u32_pair_set_remove(&self->sets.mounting, key);
    record->first_draw = false;
#endif
    if (result.ok) {
        record->failure = (struct draw_failure_option){};
        record->list = (struct draw_list_option){true, result.value};
        u32_u32_pair_set_add(&self->sets.ready, key);
    } else {
        retire(record, &self->sets.retirements);
        if (verdict == VERDICT_ACCEPTED) {
            record->list = (struct draw_list_option){.some = true};
            u32_u32_pair_set_add(&self->sets.ready, key);
        }
        record->failure = (struct draw_failure_option){true, result.error};
    }
    return verdict;
}

#if EXACT_CANVAS_IMAGES
bool draw_records_mounting(const struct draw_records *self) {
    return self->sets.mounting.count != 0;
}
#endif

bool draw_records_ready(const struct draw_records *self) {
    return self->sets.ready.count || self->sets.cleared.count;
}

struct canvas_drawing_list draw_records_publish(struct draw_records *self, uint64_t session,
                                               const struct draw_stamp *incarnation, double scale, uint64_t revision) {
    self->rescaling = false;
    struct canvas_drawing_list drawings = {};
    struct u32_u32_pair_set ready = TAKE(&self->sets.ready);
    struct u32_u32_pair_set cleared = TAKE(&self->sets.cleared);
    // The sets are ordered. A node with both an old backing and a replacement is published once.
    while (ready.count || cleared.count) {
        int order = !ready.count ? 1 : !cleared.count ? -1 : u32_u32_pair_compare(*ready.at, *cleared.at);
        struct u32_u32_pair key = order <= 0 ? *ready.at : *cleared.at;
        if (order <= 0)
            (void)POP_FRONT(&ready);
        if (order >= 0)
            (void)POP_FRONT(&cleared);
        struct record *record = u32_u32_pair_record_map_get(self->records, key);
        if (!record)
            continue;
        struct draw_list_option list = TAKE(&record->list);
        bool reset = !list.some || TAKE(&record->reset);
        PUSH(&drawings, (struct canvas_drawing){
            .identity = identity(record, session, incarnation),
            .content = record->content.value,
            .scale = scale,
            .revision = revision,
            .reset = reset,
            .list = list.some ? list.value : (struct draw_list){},
        });
    }
    return drawings;
}

void draw_records_rescale(struct draw_records *self) {
    draw_records_repaint(self);
    self->rescaling = self->sets.cleared.count != 0;
}

bool draw_records_waiting_for_scale(const struct draw_records *self) {
    if (!self->rescaling)
        return false;
    EACH (key, self->sets.cleared) {
        if (u32_u32_pair_set_has(self->sets.due, *key) || u32_u32_pair_set_has(self->sets.retry, *key))
            return true;
        const struct record *record = u32_u32_pair_record_map_get(self->records, *key);
        if (record && record->pending)
            return true;
    }
    return false;
}

void draw_records_repaint(struct draw_records *self) {
    EACH (entry, self->records) {
        struct record *record = &entry->value;
        invalidate(record, DRAW_CAUSE_GEOMETRY, &self->sets.retirements);
        schedule_draw(&self->sets, entry->key, record);
        if (record->content.some)
            u32_u32_pair_set_add(&self->sets.cleared, entry->key);
    }
    self->sets.ready.count = 0;
    self->sets.retry.count = 0;
    self->room = 0;
}
#endif
