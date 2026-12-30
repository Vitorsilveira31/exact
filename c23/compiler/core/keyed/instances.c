// engine/core/src/keyed/instances.rs
#include "../../core-eval/core-eval.h"

static struct slice_local_plan_value_ref_pair_option instances_context_plan_value_find_slot(
    const struct instances_context_plan_value *self, uint32_t id);

// instances.rs:16-18
struct instances_context_plan_value instances_context_plan_value_clone(
    const struct instances_context_plan_value *self) {
    return (struct instances_context_plan_value){SHARE(self->value)};
}

// instances.rs:29-34
struct local_plan_value *local_plan_value_new(struct plan_value value) {
    return BOX((struct local_plan_value){.value = value, .rendered = false});
}

// instances.rs:39-45
struct local_plan_value *instances_local_slot(struct u32_local_plan_value_shared_pair_list_option locals,
                                              uint32_t id) {
    if (!locals.some)
        return nullptr;
    struct u32_local_plan_value_shared_pair_list entries = locals.value;
    uint32_t lo = 0, hi = entries.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        uint32_t key = entries.at[mid].first;
        if (key == id)
            return entries.at[mid].second;
        if (key < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

// instances.rs:62-73
struct instances_frame_plan_value instances_frame_plan_value_default(void) {
    return (struct instances_frame_plan_value){};
}

// instances.rs:76-78
struct instances_context_plan_value instances_context_plan_value_default(void) {
    return (struct instances_context_plan_value){};
}

// instances.rs:81-83
struct instances_frame_plan_value_ref_list instances_context_plan_value_frames(
    const struct instances_context_plan_value *self) {
    struct instances_frame_plan_value_ref_list out = {};
    for (const struct instances_frame_plan_value *f = self->value; f; f = f->outer.value)
        PUSH(&out, f);
    return out;
}

// instances.rs:86-92
struct u16_option instances_context_plan_value_cut(const struct instances_context_plan_value *self,
                                                   struct u32_option region) {
    size_t depth = 0;
    const struct instances_frame_plan_value *f = self->value;
    if (region.some) {
        while (f && !(f->region.some && f->region.value == region.value)) {
            f = f->outer.value;
            depth++;
        }
        if (!f)
            return (struct u16_option){};
    } else {
        for (; f; f = f->outer.value)
            depth++;
    }
    if (depth > UINT16_MAX)
        return (struct u16_option){};
    return (struct u16_option){true, (uint16_t)depth};
}

// instances.rs:93-98
static struct slice_local_plan_value_ref_pair_option instances_context_plan_value_find_slot(
    const struct instances_context_plan_value *self, uint32_t id) {
    for (const struct instances_frame_plan_value *f = self->value; f; f = f->outer.value) {
        struct local_plan_value *local = instances_local_slot(f->locals, id);
        if (!local)
            continue;
        if (!f->address.some)
            UNREACHABLE("a frame with locals");
        return (struct slice_local_plan_value_ref_pair_option){true, {f->address.value, local}};
    }
    return (struct slice_local_plan_value_ref_pair_option){};
}

// instances.rs:99-102
struct slice_plan_value_ref_pair_option instances_context_plan_value_owner_slot(
    const struct instances_context_plan_value *self, uint32_t id) {
    struct slice_local_plan_value_ref_pair_option found = instances_context_plan_value_find_slot(self, id);
    if (!found.some)
        return (struct slice_plan_value_ref_pair_option){};
    return (struct slice_plan_value_ref_pair_option){true, {found.value.first, &found.value.second->value}};
}

// instances.rs:103-106
struct slice_option instances_context_plan_value_owner_address(
    const struct instances_context_plan_value *self, uint32_t id) {
    struct slice_local_plan_value_ref_pair_option found = instances_context_plan_value_find_slot(self, id);
    if (!found.some)
        return (struct slice_option){};
    return (struct slice_option){true, found.value.first};
}

// instances.rs:110-113
struct slice_list instances_context_plan_value_addresses(const struct instances_context_plan_value *self) {
    struct slice_list out = {};
    for (const struct instances_frame_plan_value *f = self->value; f; f = f->outer.value)
        if (f->address.some)
            PUSH(&out, f->address.value);
    return out;
}

// instances.rs:117-121
const struct plan_value *instances_context_plan_value_render_slot(
    const struct instances_context_plan_value *self, uint32_t id) {
    struct slice_local_plan_value_ref_pair_option found = instances_context_plan_value_find_slot(self, id);
    if (!found.some)
        return nullptr;
    found.value.second->rendered = true;
    return &found.value.second->value;
}

// instances.rs:123-139
bool instances_context_plan_value_stage(const struct instances_context_plan_value *self,
                                        struct slice_u32_plan_value_map_map *changes, uint32_t slot,
                                        struct plan_value value,
                                        bool (*equal)(void *context, const struct plan_value *,
                                                      const struct plan_value *),
                                        void *context, struct core_fault *error) {
    struct slice_plan_value_ref_pair_option owned = instances_context_plan_value_owner_slot(self, slot);
    if (!owned.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
        return false;
    }
    struct slice address = owned.value.first;
    if (!equal(context, owned.value.second, &value)) {
        struct u32_plan_value_map *slots = slice_u32_plan_value_map_map_entry(changes, address, nullptr);
        u32_plan_value_map_put(slots, slot, value);
    }
    return true;
}

// instances.rs:140-142
const struct instances_frame_plan_value *instances_context_plan_value_frame(
    const struct instances_context_plan_value *self, uint16_t depth) {
    const struct instances_frame_plan_value *f = self->value;
    for (uint16_t i = 0; f && i < depth; i++)
        f = f->outer.value;
    return f;
}

// instances.rs:143-146
struct plan_value_ref_size_pair_option instances_context_plan_value_item(
    const struct instances_context_plan_value *self, uint16_t depth) {
    const struct instances_frame_plan_value *f = instances_context_plan_value_frame(self, depth);
    if (!f || !f->value.some || !f->index.some)
        return (struct plan_value_ref_size_pair_option){};
    return (struct plan_value_ref_size_pair_option){true, {&f->value.value, f->index.value}};
}

// instances.rs:147-150
const struct plan_value *instances_context_plan_value_bound(const struct instances_context_plan_value *self,
                                                            uint16_t depth) {
    const struct instances_frame_plan_value *f = instances_context_plan_value_frame(self, depth);
    if (!f || !f->value.some || f->index.some)
        return nullptr;
    return &f->value.value;
}

// instances.rs:151-156
struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list
instances_context_plan_value_component_frames(const struct instances_context_plan_value *self) {
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list out = {};
    for (const struct instances_frame_plan_value *f = self->value; f; f = f->outer.value)
        if (f->component_use.some)
            PUSH(&out, {f->component_use.value.first, f->component_use.value.second,
                        f->component_use.value.third, &f->outer});
    return out;
}

// instances.rs:158-172
bool instances_context_plan_value_same_component_props(
    const struct instances_context_plan_value *self, const struct instances_context_plan_value *other,
    bool (*same)(void *context, const struct plan_value *, const struct plan_value *), void *context) {
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list left =
        instances_context_plan_value_component_frames(self);
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list right =
        instances_context_plan_value_component_frames(other);
    for (uint32_t i = 0; i < left.count; i++) {
        if (i >= right.count)
            return false;
        const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *a = &left.at[i];
        const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *b = &right.at[i];
        if (a->first != b->first || a->second != b->second || a->third.count != b->third.count)
            return false;
        for (uint32_t j = 0; j < a->third.count; j++)
            if (!same(context, &a->third.at[j], &b->third.at[j]))
                return false;
    }
    return right.count == left.count;
}

// instances.rs:174-183
struct schedule_site_size_pair_list instances_context_plan_value_mount_sites(
    const struct instances_context_plan_value *self) {
    struct schedule_site_size_pair_list out = {};
    for (const struct instances_frame_plan_value *f = self->value; f; f = f->outer.value) {
        if (f->component_use.some) {
            struct schedule_site site = {.kind = SCHEDULE_SITE_USE, .use = f->component_use.value.first};
            PUSH(&out, {site, 0});
        } else if (f->region.some) {
            struct schedule_site site = {.kind = SCHEDULE_SITE_BRANCH, .branch = f->region.value};
            PUSH(&out, {site, f->index.some ? f->index.value : 0});
        }
    }
    return out;
}

// instances.rs:185-191
const struct plan_value *instances_context_plan_value_component_prop(
    const struct instances_context_plan_value *self, uint32_t derive) {
    if (!self->value || (uint64_t)derive >= self->value->prop_end)
        return nullptr;
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list frames =
        instances_context_plan_value_component_frames(self);
    for (uint32_t i = 0; i < frames.count; i++) {
        const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *t = &frames.at[i];
        if (derive < t->second)
            continue;
        uint32_t index = derive - t->second;
        if (index < t->third.count)
            return &t->third.at[index];
    }
    return nullptr;
}

// instances.rs:193-197
struct u32_instances_context_plan_value_pair_option instances_context_plan_value_enclosing_component_use(
    const struct instances_context_plan_value *self) {
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list frames =
        instances_context_plan_value_component_frames(self);
    if (!frames.count)
        return (struct u32_instances_context_plan_value_pair_option){};
    const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *t = &frames.at[0];
    return (struct u32_instances_context_plan_value_pair_option){
        true, {t->first, instances_context_plan_value_clone(t->fourth)}};
}

// instances.rs:210-216
struct instances_instances_plan_value instances_instances_plan_value_default(void) {
    return (struct instances_instances_plan_value){
        .fields = directory_directory_properties_field_plan_value_option_pair_list_default(),
        .frames = ordered_ordered_slice_instances_frame_plan_value_shared_default(),
        .sites = ordered_ordered_slice_u32_instances_context_plan_value_pair_default(),
    };
}

// instances.rs:219-225
struct instances_instances_plan_value instances_instances_plan_value_clone(
    const struct instances_instances_plan_value *self) {
    return (struct instances_instances_plan_value){
        .fields = directory_directory_properties_field_plan_value_option_pair_list_clone(&self->fields),
        .frames = ordered_ordered_slice_instances_frame_plan_value_shared_clone(&self->frames),
        .sites = ordered_ordered_slice_u32_instances_context_plan_value_pair_clone(&self->sites),
    };
}

// instances.rs:229-231
struct properties_field_plan_value_option_pair_list instances_instances_plan_value_fields(
    const struct instances_instances_plan_value *self, struct slot_id id) {
    struct properties_field_plan_value_option_pair_list_option found =
        directory_directory_properties_field_plan_value_option_pair_list_get(&self->fields, slot_id_bits(id));
    if (!found.some)
        return (struct properties_field_plan_value_option_pair_list){};
    return found.value;
}

// instances.rs:232-234
bool instances_instances_plan_value_has_fields(const struct instances_instances_plan_value *self) {
    return !directory_directory_properties_field_plan_value_option_pair_list_is_empty(&self->fields);
}

// instances.rs:235-240
void instances_instances_plan_value_set_fields(struct instances_instances_plan_value *self, struct slot_id id,
                                               struct properties_field_plan_value_option_pair_list fields) {
    directory_directory_properties_field_plan_value_option_pair_list_put(&self->fields, slot_id_bits(id),
                                                                         fields);
}

// instances.rs:241-243
bool instances_instances_plan_value_is_empty(const struct instances_instances_plan_value *self) {
    return directory_directory_properties_field_plan_value_option_pair_list_is_empty(&self->fields)
           && ordered_ordered_slice_instances_frame_plan_value_shared_is_empty(&self->frames)
           && ordered_ordered_slice_u32_instances_context_plan_value_pair_is_empty(&self->sites);
}

// instances.rs:246-248
bool instances_instances_plan_value_binds(const struct instances_instances_plan_value *self) {
    return !ordered_ordered_slice_u32_instances_context_plan_value_pair_is_empty(&self->sites);
}

// instances.rs:250-252
size_t instances_instances_plan_value_len(const struct instances_instances_plan_value *self) {
    return ordered_ordered_slice_instances_frame_plan_value_shared_len(&self->frames)
           + ordered_ordered_slice_u32_instances_context_plan_value_pair_len(&self->sites);
}

// Locals of a frame that already exists and has changes: each changed key replaces the old
// cell at that key, or adds one, and the keys stay in order.
static struct u32_local_plan_value_shared_pair_list instances_locals_patched(
    struct u32_local_plan_value_shared_pair_list old, struct u32_plan_value_map changes) {
    struct u32_local_plan_value_shared_pair_list merged = {};
    uint32_t oi = 0, ci = 0;
    while (oi < old.count) {
        struct u32_local_plan_value_shared_pair *o = &old.at[oi];
        if (ci < changes.count && changes.at[ci].key <= o->first) {
            uint32_t ck = changes.at[ci].key;
            PUSH(&merged, {ck, local_plan_value_new(plan_value_clone(&changes.at[ci].value))});
            ci++;
            if (ck == o->first)
                oi++;
        } else {
            PUSH(&merged, {o->first, SHARE(o->second)});
            oi++;
        }
    }
    for (; ci < changes.count; ci++)
        PUSH(&merged, {changes.at[ci].key, local_plan_value_new(plan_value_clone(&changes.at[ci].value))});
    return merged;
}

// instances.rs:260-310
bool instances_instances_plan_value_locals_trap(
    const struct instances_instances_plan_value *self, struct slice address,
    struct slice_u32_plan_value_map_map writes,
    bool (*init)(void *context, struct u32_plan_value_map *out, struct trap *error), void *context,
    struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *out, struct trap *error) {
    struct slice_instances_frame_plan_value_shared_pair_option previous =
        ordered_ordered_slice_instances_frame_plan_value_shared_get_key_value_slice(&self->frames, address);
    struct u32_plan_value_map *changes = slice_u32_plan_value_map_map_get(writes, address);
    if (changes && !changes->count)
        changes = nullptr;
    struct u32_local_plan_value_shared_pair_list_option locals = {};
    if (previous.some && !changes) {
        locals = u32_local_plan_value_shared_pair_list_option_clone(previous.value.second->locals);
    } else if (previous.some) {
        struct u32_local_plan_value_shared_pair_list old = {};
        if (previous.value.second->locals.some)
            old = previous.value.second->locals.value;
        locals = (struct u32_local_plan_value_shared_pair_list_option){
            true, instances_locals_patched(old, *changes)};
    } else {
        struct u32_plan_value_map initial = {};
        if (!init(context, &initial, error))
            return false;
        if (changes)
            for (uint32_t i = 0; i < changes->count; i++)
                u32_plan_value_map_put(&initial, changes->at[i].key, plan_value_clone(&changes->at[i].value));
        if (initial.count) {
            struct u32_local_plan_value_shared_pair_list list = {};
            for (uint32_t i = 0; i < initial.count; i++)
                PUSH(&list, {initial.at[i].key, local_plan_value_new(initial.at[i].value)});
            locals = (struct u32_local_plan_value_shared_pair_list_option){true, list};
        }
    }
    struct slice_option key = {};
    if (locals.some)
        key = previous.some ? (struct slice_option){true, previous.value.first}
                            : (struct slice_option){true, address};
    *out = (struct slice_option_u32_local_plan_value_shared_pair_list_option_pair){key, locals};
    return true;
}

// Adapts a function that cannot fail to the shape the fallible form takes.
struct instances_unit_init {
    bool (*init)(void *context, struct u32_plan_value_map *out);
    void *context;
};
static bool instances_unit_init_as_trap(void *context, struct u32_plan_value_map *out, struct trap *error) {
    (void)error;
    struct instances_unit_init *unit = context;
    return unit->init(unit->context, out);
}

// instances.rs:260-310
bool instances_instances_plan_value_locals_unit(
    const struct instances_instances_plan_value *self, struct slice address,
    struct slice_u32_plan_value_map_map writes, bool (*init)(void *context, struct u32_plan_value_map *out),
    void *context, struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *out) {
    struct instances_unit_init unit = {init, context};
    return instances_instances_plan_value_locals_trap(self, address, writes, instances_unit_init_as_trap,
                                                      &unit, out, nullptr);
}
