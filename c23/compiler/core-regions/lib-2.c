// engine/core-regions/src/lib.rs
#include "core-regions.h"

static bool core_regions_region_try_end_runs(const struct core_regions_region *self,
                                             struct plan_value_list items, const struct exec_body *key,
                                             const struct plan *p, struct core_eval_scope *scope,
                                             uint32_t region, struct template_kept *kept, size_t old_len,
                                             struct occurrences_option *out, struct trap *error);
static bool core_regions_write_key(struct builder *out, size_t pc, const struct plan_value *raw,
                                   struct trap *error);

// The bytes that a key charges for its text: its length and 24.
static size_t core_regions_key_bytes(const struct plan_value *raw) {
    size_t text = plan_value_text_len(raw);
    return text > SIZE_MAX - 24 ? SIZE_MAX : text + 24;
}

// lib.rs:477-544
bool core_regions_region_visit(const struct core_regions_region *self, const struct plan *p,
                               struct core_eval_scope *scope,
                               struct u32_slice_u32_option_plan_value_option_tuple arg3,
                               struct core_regions_run *run,
                               bool (*emit)(void *context, size_t, struct slice, struct core_regions_item *,
                                            struct core_regions_run *, struct trap *error),
                               void *context, struct trap *error) {
    uint32_t region = arg3.first;
    struct slice path = arg3.second;
    struct plan_value subject = {};
    if (arg3.fourth.some) {
        subject = arg3.fourth.value;
    } else if (arg3.third.some) {
        if (!core_regions_run_evaluate(run, &self->subject, p, scope, arg3.third, &subject, error))
            return false;
    } else if (!core_regions_region_subject(self, p, scope, &run->scratch, &subject, error)) {
        return false;
    }
    struct trap mismatch = {.kind = TRAP_TYPE_MISMATCH,
                            .type_mismatch = {exec_body_return_pc(&self->subject), OPCODE_RETURN}};
    if (!self->key.some) {
        size_t branch = 0;
        const struct plan_value *value = nullptr;
        if (p->regions.at[region].kind == REGION_KIND_MATCH) {
            if (subject.kind != PLAN_VALUE_OPTION) {
                *error = mismatch;
                return false;
            }
            branch = subject.option ? 0 : 1;
            value = subject.option;
        } else {
            struct bool_option cond = plan_value_as_bool(&subject);
            if (!cond.some) {
                *error = mismatch;
                return false;
            }
            branch = cond.value ? 0 : 1;
        }
        struct slice prefix = template_address(path, branch == 0 ? TEXT("0") : TEXT("1"));
        struct core_regions_item frame =
            core_regions_item_branch(scope, (struct u32_option){true, region}, value);
        return emit(context, branch, prefix, &frame, run, error);
    }
    if (subject.kind != PLAN_VALUE_LIST) {
        *error = mismatch;
        return false;
    }
    struct plan_value_list items = subject.list;
    const struct exec_body *key = &self->key.value;
    // Every key is validated before any row is initialized, as the kept rows and the
    // current engine validate them: a later row's refused key is the turn's refusal.
    struct core_regions_keys keys = {};
    for (uint32_t index = 0; index < items.count; index++) {
        struct core_regions_item frame =
            core_regions_item_row(scope, (struct u32_option){true, region}, &items.at[index], index);
        struct core_eval_scope frame_scope = core_regions_item_as_core_eval_scope(&frame);
        struct plan_value_size_pair raw = {};
        if (!core_regions_region_raw(self, key, p, &frame_scope, &run->scratch, &run->budget, &raw, error))
            return false;
        if (!core_regions_keys_push(&keys, exec_body_return_pc(key), &raw.first, error))
            return false;
        if (run->hook && !run->hook->charge_outer(run->hook->self, p, raw.second, error))
            return false;
    }
    struct template_fresh fresh = {};
    struct template_kept fresh_kept = template_fresh_as_template_kept(&fresh);
    struct slice_list numbered = core_regions_keys_numbered(&keys, &fresh_kept, 0);
    struct slice_list prefixes = {};
    for (uint32_t i = 0; i < numbered.count; i++)
        PUSH(&prefixes, template_address(path, numbered.at[i]));
    struct siblings_plan_value_mut_size_set_mut_pair_option siblings = scope->siblings(scope->self);
    if (siblings.some)
        siblings_plan_value_occurrences(siblings.value.first, prefixes, items, core_eval_equivalent);
    for (uint32_t index = 0; index < items.count; index++) {
        struct core_regions_item frame =
            core_regions_item_row(scope, (struct u32_option){true, region}, &items.at[index], index);
        if (!emit(context, 0, prefixes.at[index], &frame, run, error))
            return false;
    }
    return true;
}

// lib.rs:546-558
bool core_regions_region_raw(const struct core_regions_region *self, const struct exec_body *key,
                             const struct plan *p, struct core_eval_scope *frame,
                             struct core_eval_scratch *scratch, struct core_regions_budget *budget,
                             struct plan_value_size_pair *out, struct trap *error) {
    (void)self;
    struct plan_value raw = {};
    if (!exec_body_run_with(key, scratch, p, frame, &raw, error))
        return false;
    size_t bytes = core_regions_key_bytes(&raw);
    if (!core_regions_budget_charge_pc(budget, bytes, exec_body_return_pc(key), error))
        return false;
    *out = (struct plan_value_size_pair){raw, bytes};
    return true;
}

// lib.rs:562-661
bool core_regions_region_occurrences_with_runs(const struct core_regions_region *self, const struct plan *p,
                                               struct core_eval_scope *scope, uint32_t region,
                                               struct template_kept *kept, struct occurrences *out,
                                               struct trap *error) {
    struct core_eval_scratch scratch = {};
    struct plan_value subject = {};
    if (!core_regions_region_subject(self, p, scope, &scratch, &subject, error))
        return false;
    struct trap mismatch = {.kind = TRAP_TYPE_MISMATCH,
                            .type_mismatch = {exec_body_return_pc(&self->subject), OPCODE_RETURN}};
    if (subject.kind != PLAN_VALUE_LIST || !self->key.some) {
        *error = mismatch;
        return false;
    }
    struct plan_value_list items = subject.list;
    const struct exec_body *key = &self->key.value;
    struct size_option old_len = kept->unique_len(kept->self, false);
    if (old_len.some && old_len.value > 0 && items.count != old_len.value
        && delivered_own_item_only(plan_code_at(p, p->regions.at[region].key))) {
        struct occurrences_option fast = {};
        if (!core_regions_region_try_end_runs(self, items, key, p, scope, region, kept, old_len.value, &fast,
                                              error))
            return false;
        if (fast.some) {
            *out = fast.value;
            return true;
        }
    }
    struct size_template_keyed_pair_list keyed = {};
    struct core_regions_keys keys = {};
    struct core_regions_budget budget = {kept->charged(kept->self)};
    uint32_t key_pc = exec_body_return_pc(key);
    struct u16_option_option direct_item_key = exec_body_direct_item0(key);
    for (uint32_t index = 0; index < items.count; index++) {
        const struct plan_value *value = &items.at[index];
        if (!keys.ends.count) {
            struct size_option stands = kept->stands(kept->self, index, value);
            if (stands.some) {
                if (!core_regions_budget_charge_pc(&budget, stands.value, key_pc, error))
                    return false;
                continue;
            }
        }
        struct plan_value raw = {};
        size_t bytes = 0;
        bool own = true;
        if (direct_item_key.some) {
            if (direct_item_key.value.some) {
                if (!expressions_record_field(value, direct_item_key.value.value, 3, &raw, error))
                    return false;
            } else {
                raw = plan_value_clone(value);
            }
            bytes = core_regions_key_bytes(&raw);
            if (!core_regions_budget_charge_pc(&budget, bytes, key_pc, error))
                return false;
        } else {
            struct own frame = {
                .frame = core_regions_item_row(scope, (struct u32_option){true, region}, value, index)};
            struct core_eval_scope frame_scope = own_as_core_eval_scope(&frame);
            struct plan_value_size_pair rb = {};
            // A key is charged as it is read, before its type is checked, as a whole
            // render charges it: a key that crosses the budget and is not a key at all
            // refuses for its size.
            if (!core_regions_region_raw(self, key, p, &frame_scope, &scratch, &budget, &rb, error))
                return false;
            raw = rb.first;
            bytes = rb.second;
            own = !frame.beyond;
        }
        struct slice_option standing = {};
        if (!keys.ends.count)
            standing = kept->identity(kept->self, index, &raw);
        struct slice identity = {};
        if (standing.some) {
            identity = standing.value;
        } else {
            if (!core_regions_keys_push(&keys, key_pc, &raw, error))
                return false;
        }
        PUSH(&keyed, ((struct size_template_keyed_pair){
                         index, {identity, raw, plan_value_clone(value), bytes, own}}));
    }
    size_t from = keyed.count - keys.ends.count;
    size_t prefix = items.count - keys.ends.count;
    if (prefix < items.count) {
        struct slice_list ids = core_regions_keys_numbered(&keys, kept, prefix);
        for (uint32_t i = 0; i < ids.count; i++)
            keyed.at[from + i].second.identity = ids.at[i];
    }
    *out = (struct occurrences){.len = items.count, .keyed = keyed, .runs = {}};
    return true;
}

// lib.rs:664-710
bool core_regions_region_end_keys(const struct core_regions_region *self, struct plan_value_list slice,
                                  const struct exec_body *key, const struct plan *p,
                                  struct core_eval_scope *scope, uint32_t region, struct template_kept *kept,
                                  size_t start_index, struct core_regions_budget *budget,
                                  struct size_template_keyed_pair_list_option *out, struct trap *error) {
    struct size_template_keyed_pair_list keyed = {};
    // A long run is checked against a set; a short one against the rows already kept.
    bool use_set = slice.count > 8;
    struct slice_set seen = {};
    struct core_eval_scratch scratch = {};
    for (uint32_t offset = 0; offset < slice.count; offset++) {
        size_t index = start_index + offset;
        const struct plan_value *value = &slice.at[offset];
        struct own frame = {
            .frame = core_regions_item_row(scope, (struct u32_option){true, region}, value, index)};
        struct core_eval_scope frame_scope = own_as_core_eval_scope(&frame);
        struct plan_value_size_pair rb = {};
        if (!core_regions_region_raw(self, key, p, &frame_scope, &scratch, budget, &rb, error))
            return false;
        bool own = !frame.beyond;
        struct slice identity = {};
        if (!core_regions_typed(exec_body_return_pc(key), &rb.first, &identity, error))
            return false;
        bool dup = kept->identity_index(kept->self, identity).some;
        if (!dup) {
            if (use_set) {
                dup = !slice_set_add(&seen, identity);
            } else {
                EACH (row, keyed)
                    dup |= slice_equal(row->second.identity, identity);
            }
        }
        if (dup) {
            *out = (struct size_template_keyed_pair_list_option){};
            return true;
        }
        PUSH(&keyed, ((struct size_template_keyed_pair){
                         index, {identity, rb.first, plan_value_clone(value), rb.second, own}}));
    }
    *out = (struct size_template_keyed_pair_list_option){true, keyed};
    return true;
}

// lib.rs:713-765
static bool core_regions_region_try_end_runs(const struct core_regions_region *self,
                                             struct plan_value_list items, const struct exec_body *key,
                                             const struct plan *p, struct core_eval_scope *scope,
                                             uint32_t region, struct template_kept *kept, size_t old_len,
                                             struct occurrences_option *out, struct trap *error) {
    size_t new_len = items.count;
    *out = (struct occurrences_option){};
    if (new_len == 0)
        return true;
    size_t count = old_len < new_len ? old_len : new_len;
    uint32_t key_pc = exec_body_return_pc(key);
    // Try a change at the back, then one at the front. Charge keys in document order.
    for (int attempt = 0; attempt < 2; attempt++) {
        size_t old = attempt == 0 ? 0 : old_len - count;
        size_t new = attempt == 0 ? 0 : new_len - count;
        size_t sum = 0;
        bool stands = true;
        for (size_t i = 0; i < count && stands; i++) {
            struct size_option s = kept->stands(kept->self, old + i, &items.at[new + i]);
            if (!s.some)
                stands = false;
            else
                sum = sum > SIZE_MAX - s.value ? SIZE_MAX : sum + s.value;
        }
        if (!stands)
            continue;
        struct core_regions_budget budget = {};
        if (new == 0 && !core_regions_budget_charge_pc(&budget, sum, key_pc, error))
            return false;
        struct size_template_keyed_pair_list keyed = {};
        if (new_len > count) {
            struct plan_value_list fresh =
                new == 0 ? (struct plan_value_list){items.at + count, items.count - count, 0}
                         : (struct plan_value_list){items.at, new, 0};
            size_t start = new == 0 ? count : 0;
            struct size_template_keyed_pair_list_option rows = {};
            if (!core_regions_region_end_keys(self, fresh, key, p, scope, region, kept, start, &budget, &rows,
                                              error))
                return false;
            if (!rows.some)
                return true;
            keyed = rows.value;
        }
        if (new != 0 && !core_regions_budget_charge_pc(&budget, sum, key_pc, error))
            return false;
        struct size_size_size_triple_list runs = {};
        PUSH(&runs, ((struct size_size_size_triple){old, new, count}));
        *out = (struct occurrences_option){true, {new_len, keyed, {true, runs}}};
        return true;
    }
    return true;
}

// lib.rs:775-777
void own_outside(struct own *self) {
    self->beyond = true;
}

// lib.rs:780-780
struct f64_option own_clock(struct own *self) {
    own_outside(self);
    return core_regions_item_clock(&self->frame);
}

// lib.rs:780-780
bool own_derive(struct own *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error) {
    own_outside(self);
    return core_regions_item_derive(&self->frame, id, pc, out, error);
}

// lib.rs:780-780
struct core_eval_step_list_option own_executable(struct own *self, uint32_t id) {
    return core_regions_item_executable(&self->frame, id);
}

// lib.rs:780-780
bool own_mutation(struct own *self, size_t id, bool failed, size_t pc, struct plan_value *out,
                  struct trap *error) {
    own_outside(self);
    return core_regions_item_mutation(&self->frame, id, failed, pc, out, error);
}

// lib.rs:780-780
bool own_mutation_failure(struct own *self, size_t id, size_t pc, struct plan_value *out,
                          struct trap *error) {
    own_outside(self);
    return core_regions_item_mutation_failure(&self->frame, id, pc, out, error);
}

// lib.rs:780-780
struct size_set *own_reads(struct own *self) {
    own_outside(self);
    return core_regions_item_reads(&self->frame);
}

// lib.rs:780-780
void own_refuse(struct own *self, struct slice intent, struct slice message) {
    own_outside(self);
    core_regions_item_refuse(&self->frame, intent, message);
}

// lib.rs:780-780
bool own_resource(struct own *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out,
                  struct trap *error) {
    own_outside(self);
    return core_regions_item_resource(&self->frame, id, part, pc, out, error);
}

// lib.rs:780-780
bool own_resource_failure(struct own *self, size_t id, size_t pc, struct plan_value *out,
                          struct trap *error) {
    own_outside(self);
    return core_regions_item_resource_failure(&self->frame, id, pc, out, error);
}

// lib.rs:780-780
struct core_route_routes *own_routes(struct own *self) {
    own_outside(self);
    return core_regions_item_routes(&self->frame);
}

// lib.rs:780-780
struct bindings_source_plan_value_list_size_plan_value_map_pair_option own_slot_changes(struct own *self) {
    return core_regions_item_slot_changes(&self->frame);
}

// lib.rs:781-783
bool own_bound(struct own *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    own_outside(self);
    return core_regions_item_bound(&self->frame, depth, pc, out, error);
}

// lib.rs:781-783
bool own_component_prop(struct own *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth,
                        struct plan_value_option *out, struct trap *error) {
    own_outside(self);
    return core_regions_item_component_prop(&self->frame, plan, derive, pc, depth, out, error);
}

// lib.rs:781-783
bool own_demand(struct own *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    own_outside(self);
    struct core_eval_scope scope = core_regions_item_as_core_eval_scope(&self->frame);
    return scope.demand(scope.self, resource, demand, pc, error);
}

// lib.rs:781-783
bool own_param(struct own *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    own_outside(self);
    struct core_eval_scope scope = core_regions_item_as_core_eval_scope(&self->frame);
    return scope.param(scope.self, index, pc, out, error);
}

// lib.rs:781-783
bool own_send(struct own *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc,
              struct trap *error) {
    own_outside(self);
    struct core_eval_scope scope = core_regions_item_as_core_eval_scope(&self->frame);
    return scope.send(scope.self, index, source, args, pc, error);
}

// lib.rs:781-783
bool own_slot(struct own *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error) {
    own_outside(self);
    return core_regions_item_slot(&self->frame, id, pc, out, error);
}

// lib.rs:781-783
bool own_store(struct own *self, uint32_t slot, struct plan_value value, size_t pc, struct trap *error) {
    own_outside(self);
    struct core_eval_scope scope = core_regions_item_as_core_eval_scope(&self->frame);
    return scope.store(scope.self, slot, value, pc, error);
}

// lib.rs:785-785
struct u16_option own_cut(struct own *self, struct u32_option region) {
    return core_regions_item_cut(&self->frame, region);
}

// lib.rs:787-787
struct shareable *own_shareable(struct own *self) {
    return core_regions_item_shareable(&self->frame);
}

// lib.rs:787-787
struct cache_shared *own_values(struct own *self, struct u32_option region) {
    return core_regions_item_values(&self->frame, region);
}

// lib.rs:788-793
bool own_index(struct own *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    if (depth != 0)
        own_outside(self);
    return core_regions_item_index(&self->frame, depth, pc, out, error);
}

// lib.rs:794-799
bool own_item(struct own *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    if (depth != 0)
        own_outside(self);
    return core_regions_item_item(&self->frame, depth, pc, out, error);
}

// lib.rs:803-805
struct slice_option core_regions_key_identity(const struct plan_value *raw) {
    struct slice out = {};
    struct trap error = {};
    if (!core_regions_typed(0, raw, &out, &error))
        return (struct slice_option){};
    return (struct slice_option){true, out};
}

// lib.rs:807-811
bool core_regions_typed(size_t pc, const struct plan_value *raw, struct slice *out, struct trap *error) {
    struct builder b = {};
    if (!core_regions_write_key(&b, pc, raw, error))
        return false;
    *out = built(&b);
    return true;
}

// lib.rs:813-838
static bool core_regions_write_key(struct builder *out, size_t pc, const struct plan_value *raw,
                                   struct trap *error) {
    switch (raw->kind) {
    case PLAN_VALUE_NUMBER:
        if (!isfinite(raw->number)) {
            *error = (struct trap){.kind = TRAP_NON_FINITE_KEY, .non_finite_key = {pc}};
            return false;
        }
        put(out, TEXT("n:"));
        if (raw->number >= 0.0 && raw->number < 1e15 && (double)(uint64_t)raw->number == raw->number)
            put_format(out, "{}", (uint64_t)raw->number);
        else
            shortest_put(out, (struct shortest){raw->number});
        return true;
    case PLAN_VALUE_BOOL:
        put(out, raw->bool_ ? TEXT("b:true") : TEXT("b:false"));
        return true;
    case PLAN_VALUE_STR:
        put(out, TEXT("s:"));
        put(out, raw->str);
        return true;
    default:
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {pc, OPCODE_RETURN}};
        return false;
    }
}

// lib.rs:849-853
bool core_regions_keys_push(struct core_regions_keys *self, size_t pc, const struct plan_value *value,
                            struct trap *error) {
    struct builder b = {};
    put(&b, self->text);
    if (!core_regions_write_key(&b, pc, value, error))
        return false;
    self->text = built(&b);
    PUSH(&self->ends, (size_t)self->text.length);
    return true;
}

// lib.rs:855-888
struct slice_list core_regions_keys_numbered(const struct core_regions_keys *self, struct template_kept *kept,
                                             size_t prefix) {
    struct slice_size_map counts = {};
    for (size_t i = 0; i < prefix; i++) {
        struct slice id = kept->at(kept->self, i);
        struct slice key = id;
        size_t next = 1;
        if (id.length && id.at[0] == 'd') {
            struct slice number = {}, after = {};
            uint64_t n = 0;
            if (slice_split_once(slice_from(id, 1), TEXT(":"), &number, &after) && slice_u64(number, &n)) {
                key = after;
                next = n + 1;
            }
        }
        size_t *count = slice_size_map_entry(&counts, key, nullptr);
        if (*count < next)
            *count = next;
    }
    struct slice_list out = {};
    size_t start = 0;
    for (uint32_t i = 0; i < self->ends.count; i++) {
        size_t end = self->ends.at[i];
        struct slice key = slice_range(self->text, start, end);
        start = end;
        size_t *n = slice_size_map_entry(&counts, key, nullptr);
        PUSH(&out, *n == 0 ? key : format("d{}:{}", *n, key));
        (*n)++;
    }
    return out;
}
