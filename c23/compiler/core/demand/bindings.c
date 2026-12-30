// engine/core/src/demand/bindings.rs
#include "../../core-plan/core-plan.h"

// bindings.rs:32-34
void bindings_readers_insert(struct bindings_readers *self, size_t binding) {
    directory_directory_unit_put(&self->value, binding);
}

// bindings.rs:35-37
void bindings_readers_remove(struct bindings_readers *self, size_t binding) {
    directory_directory_unit_remove(&self->value, binding);
}

// bindings.rs:42-44
struct size_list bindings_readers_iter(const struct bindings_readers *self) {
    struct size_list out = {};
    EACH (binding, directory_directory_unit_iter(&self->value))
        PUSH(&out, (size_t)*binding);
    return out;
}

// bindings.rs:47-53
struct bindings_bindings_plan_value_unit_destination bindings_bindings_plan_value_unit_destination_new(
    size_t sources) {
    struct bindings_bindings_plan_value_unit_destination out = {};
    for (size_t i = 0; i <= sources; i++)
        PUSH(&out.readers, bindings_readers_default());
    return out;
}

// bindings.rs:54-56
size_t bindings_bindings_plan_value_unit_destination_clock_source(
    const struct bindings_bindings_plan_value_unit_destination *self) {
    return self->readers.count - 1;
}

// bindings.rs:58-64
struct size_set bindings_bindings_plan_value_unit_destination_clock_readers(
    const struct bindings_bindings_plan_value_unit_destination *self, bool changed) {
    struct size_set out = {};
    if (changed) {
        size_t clock = bindings_bindings_plan_value_unit_destination_clock_source(self);
        EACH (binding, bindings_readers_iter(&self->readers.at[clock]))
            size_set_add(&out, *binding);
    }
    return out;
}

// bindings.rs:66-78
const struct plan_value *bindings_bindings_plan_value_unit_destination_read(
    const struct bindings_bindings_plan_value_unit_destination *self, size_t id,
    struct size_plan_value_map changes, struct size_set *reads) {
    struct plan_value *value = size_plan_value_map_get(changes, id);
    if (!value) {
        if (id >= self->slots.count)
            return nullptr;
        value = &self->slots.at[id].value;
    }
    size_set_add(reads, id);
    return value;
}

// bindings.rs:79-87
bool bindings_bindings_plan_value_unit_destination_source(
    struct bindings_bindings_plan_value_unit_destination *self, struct core_session *core,
    struct plan_value value, uint32_t *out, struct core_fault *error) {
    uint32_t id = self->slots.count;
    struct demand_cell_id cell;
    TRY(core_session_source(core, (struct demand_value){DEMAND_VALUE_BOOL, .bool_ = false}, &cell, error));
    struct bindings_source_plan_value source = {{true, cell}, value};
    PUSH(&self->slots, source);
    *out = id;
    return true;
}

// bindings.rs:88-93
void bindings_bindings_plan_value_unit_destination_subscribe(
    struct bindings_bindings_plan_value_unit_destination *self,
    struct bindings_binding_unit_destination binding) {
    EACH (id, binding.reads)
        bindings_readers_insert(&self->readers.at[*id], self->bindings.count);
    PUSH(&self->bindings, binding);
}

// bindings.rs:96-98
struct bindings_bindings_plan_value_unit_destination bindings_bindings_plan_value_unit_destination_default(
    void) {
    return bindings_bindings_plan_value_unit_destination_new(0);
}

// bindings.rs:115-125
struct bindings_candidate_plan_value bindings_candidate_plan_value_default(void) {
    return (struct bindings_candidate_plan_value){};
}

// bindings.rs:129-131
struct u32_list bindings_candidate_plan_value_written(const struct bindings_candidate_plan_value *self,
                                                      size_t slots) {
    struct u32_list out = {};
    EACH (change, self->changes) {
        if (change->key >= slots)
            break;
        PUSH(&out, (uint32_t)change->key);
    }
    return out;
}

// bindings.rs:132-160
bool bindings_candidate_plan_value_stage(struct bindings_candidate_plan_value *self,
                                         const struct bindings_bindings_plan_value_unit_destination *sources,
                                         struct core_turn *turn, size_t id, struct plan_value value,
                                         struct size_set *affected,
                                         bool (*equal)(const struct plan_value *, const struct plan_value *),
                                         struct core_fault *error) {
    const struct bindings_source_plan_value *slot = &sources->slots.at[id];
    struct plan_value *previous = size_plan_value_map_get(self->changes, id);
    if (equal(previous ? previous : &slot->value, &value))
        return true;
    bool changed = !equal(&slot->value, &value);
    if (changed != (previous != nullptr)) {
        if (!slot->cell.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
            return false;
        }
        struct demand_value read;
        TRY(core_turn_read_cell(turn, slot->cell.value, &read, error));
        bool before = demand_value_equal(read, (struct demand_value){DEMAND_VALUE_BOOL, .bool_ = true});
        bool next = changed ? !before : before;
        TRY(core_turn_write_cell(turn, slot->cell.value,
                                 (struct demand_value){DEMAND_VALUE_BOOL, .bool_ = next}, error));
    }
    EACH (reader, bindings_readers_iter(&sources->readers.at[id]))
        size_set_add(affected, *reader);
    if (changed)
        size_plan_value_map_put(&self->changes, id, value);
    else
        size_plan_value_map_remove(&self->changes, id, nullptr);
    return true;
}

// bindings.rs:161-195
void bindings_candidate_plan_value_subscribe(
    struct bindings_candidate_plan_value *self,
    const struct bindings_bindings_plan_value_unit_destination *graph, size_t index, struct size_set reads) {
    struct size_set *saved = size_size_set_map_get(self->dependencies, index);
    const struct size_set *prior = saved ? saved : &graph->bindings.at[index].reads;
    if (size_set_equal(reads, *prior))
        return;
    // The ids in exactly one of the two sets, ascending.
    size_t i = 0, j = 0;
    while (i < reads.count || j < prior->count) {
        size_t id;
        bool reads_it;
        if (j == prior->count || (i < reads.count && reads.at[i] < prior->at[j])) {
            id = reads.at[i++];
            reads_it = true;
        } else if (i == reads.count || prior->at[j] < reads.at[i]) {
            id = prior->at[j++];
            reads_it = false;
        } else {
            i++;
            j++;
            continue;
        }
        bool fresh;
        struct bindings_readers *set = size_bindings_readers_map_entry(&self->readers, id, &fresh);
        if (fresh)
            *set = bindings_readers_clone(&graph->readers.at[id]);
        if (reads_it)
            bindings_readers_insert(set, index);
        else
            bindings_readers_remove(set, index);
    }
    size_size_set_map_put(&self->dependencies, index, reads);
}

// bindings.rs:196-204
struct size_set bindings_candidate_plan_value_reads(
    const struct bindings_candidate_plan_value *self,
    const struct bindings_bindings_plan_value_unit_destination *graph, size_t binding) {
    struct size_set *saved = size_size_set_map_get(self->dependencies, binding);
    return saved ? *saved : graph->bindings.at[binding].reads;
}

// bindings.rs:212-222
void bindings_candidate_plan_value_install(struct bindings_candidate_plan_value self,
                                           struct bindings_bindings_plan_value_unit_destination *graph) {
    EACH (change, self.changes)
        graph->slots.at[change->key].value = change->value;
    EACH (readers, self.readers)
        graph->readers.at[readers->key] = readers->value;
    EACH (dependency, self.dependencies)
        graph->bindings.at[dependency->key].reads = dependency->value;
}

// bindings.rs:231-236
struct dependency_order dependency_order_new(size_t n) {
    struct dependency_order out = {};
    for (size_t i = 0; i < n; i++) {
        PUSH(&out.successors, (struct size_list){});
        PUSH(&out.needed, 0);
    }
    return out;
}

// bindings.rs:237-240
void dependency_order_reads(struct dependency_order *self, size_t body, size_t source) {
    PUSH(&self->successors.at[source], body);
    self->needed.at[body] += 1;
}

// bindings.rs:241-245
struct size_list_option dependency_order_finish(struct dependency_order self) {
    size_t count = self.needed.count;
    struct size_list ready = dependency_order_resolvable(self);
    if (ready.count == count)
        return (struct size_list_option){true, ready};
    return (struct size_list_option){};
}

// bindings.rs:247-265
struct size_list dependency_order_resolvable(struct dependency_order self) {
    struct size_list ready = {};
    for (size_t i = 0; i < self.needed.count; i++)
        if (self.needed.at[i] == 0)
            PUSH(&ready, i);
    for (size_t at = 0; at < ready.count; at++) {
        EACH (j, self.successors.at[ready.at[at]]) {
            self.needed.at[*j] -= 1;
            if (self.needed.at[*j] == 0)
                PUSH(&ready, *j);
        }
    }
    return ready;
}
