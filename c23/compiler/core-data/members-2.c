// engine/core-data/src/members.rs
#include "core-data.h"

enum : size_t { WRITE_BLOCK = 16 };

// A changed element of a family's calls: the member's id and its capability.
struct dropped_capability {
    size_t id;
    struct core_data_capability cap;
};
LIST(dropped_capability_list, struct dropped_capability);

// What the `keep` closure of `family_ask` reads and changes.
struct members_keep {
    struct members_positions_list *positions;
    struct members_live *live;
    struct dropped_capability_list *dropped;
};

static int by_dropped_id(const void *a, const void *b) {
    size_t first = ((const struct dropped_capability *)a)->id;
    size_t second = ((const struct dropped_capability *)b)->id;
    return (first > second) - (first < second);
}

// Keeps a member that has a position. Otherwise it leaves the members, and its live capability is cancelled.
static bool keep_member(struct members_keep *keep, size_t id) {
    if (members_positions_as_slice(&keep->positions->at[id]).count)
        return true;
    struct member *taken = keep->live->by_id.at[id];
    keep->live->by_id.at[id] = nullptr;
    if (taken && taken->asked.active.some)
        PUSH(keep->dropped, ((struct dropped_capability){id, taken->asked.active.value}));
    return false;
}

// Gives the positions list as many entries as there are members, new ones empty.
static void resize_positions(struct members_positions_list *positions, uint32_t count) {
    if (positions->count > count)
        positions->count = count;
    while (positions->count < count)
        PUSH(positions, (struct members_positions){});
}

// The next vacant member of the family, from `*from` on, in ascending order.
static bool next_hole(const struct family *self, size_t *from, size_t *out) {
    for (; *from < self->live.by_id.count; (*from)++) {
        if (!self->live.by_id.at[*from]) {
            *out = (*from)++;
            return true;
        }
    }
    return false;
}

// The live state that a change works on, cloned from the family's state the first time it is needed.
static struct members_live *live_draft(struct family *self, struct members_live *live, bool *has_live) {
    if (!*has_live) {
        *live = members_live_clone_draft(&self->live);
        *has_live = true;
    }
    return live;
}

// Whether a value of the new order differs from the value at the same position of the old order.
static bool values_moved(struct family *self, struct members_live *live) {
    for (uint32_t k = 0; k < live->order->count; k++) {
        const struct plan_value *now = members_live_value(live, live->order->at[k]);
        const struct plan_value *old = members_live_value(&self->live, self->live.order->at[k]);
        if (!core_eval_equivalent(now, old))
            return true;
    }
    return false;
}

// members.rs:403-660
bool family_ask(struct family *self, struct resource *resource, const struct plan *plan,
                bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                            struct plan_value *out, struct trap *error),
                struct core_eval_scope *scope, bool force, struct land *prior, struct slice_option seal,
                struct core_data_question_option *out, struct trap *error) {
    struct plan_value listed;
    struct trap cause;
    if (!run(self->list, plan, scope, &listed, &cause)) {
        *error = trap_asking(cause, (struct question_site){.kind = QUESTION_SITE_LIST});
        return false;
    }
    if (listed.kind != PLAN_VALUE_LIST) {
        *error = (struct trap){.kind = TRAP_MALFORMED};
        return false;
    }
    struct plan_value_list items = listed.list;
    struct core_eval_step *last_key = LAST(self->key);
    size_t key_pc = last_key ? last_key->pc : 0;
    bool same_order = !prior && items.count == self->live.order->count;
    struct core_data_capability_list cancel = {};
    bool has_live = !same_order;
    struct members_live live = {};
    if (has_live) {
        if (items.count == 0) {
            // A settled reply no longer needs cancellation. Preserve ordinals across remounts.
            for (uint32_t id = 0; id < self->live.by_id.count; id++) {
                const struct member *slot = self->live.by_id.at[id];
                if (slot && slot->asked.active.some
                    && !(prior && size_members_update_map_has(prior->updates, id)))
                    PUSH(&cancel, slot->asked.active.value);
            }
            live = members_live_default();
            live.join_reads = SHARE(self->live.join_reads);
            live.ordinals = SHARE(self->live.ordinals);
        } else {
            live = members_live_clone_draft(&self->live);
            if (prior)
                members_live_install_reply(&live, land_clone(prior));
        }
    }
    // Only holes from the previous turn can be reused, in ascending order.
    size_t free_from = 0;
    struct members_positions_list positions = {};
    struct size_list order = {};
    if (has_live)
        resize_positions(&positions, live.by_id.count);
    struct size_core_data_work_map calls = {};
    bool changed = false;
    struct size_set argument_reads = {};
    size_t unique_seen = 0;
    for (uint32_t i = 0; i < items.count; i++) {
        struct plan_value *item = &items.at[i];
        struct parameters key_args = {scope, {item, 1, 0}};
        struct core_eval_scope key_scope = parameters_as_core_eval_scope(&key_args);
        struct plan_value keyed;
        if (!run(self->key, plan, &key_scope, &keyed, &cause)) {
            *error = trap_asking(cause, (struct question_site){.kind = QUESTION_SITE_KEY});
            return false;
        }
        struct member_key key;
        TRY(member_key_from_value(keyed, key_pc, &key, error));
        size_t id;
        const size_t *known = same_order ? member_key_size_map_get(*self->live.keys, key) : nullptr;
        if (known && *known == self->live.order->at[i]) {
            id = *known;
            if (members_positions_first(&self->live.positions->at[id]) != i)
                continue;
        } else {
            struct members_live *draft = live_draft(self, &live, &has_live);
            if (same_order) {
                same_order = false;
                EXTEND(&order, SUBLIST(*self->live.order, 0, i));
                resize_positions(&positions, draft->by_id.count);
                for (size_t pos = 0; pos < order.count; pos++) {
                    size_t prev = order.at[pos];
                    if (members_positions_as_slice(&positions.at[prev]).count == 0)
                        unique_seen++;
                    members_positions_push(&positions.at[prev], pos);
                }
            }
            size_t *existing = member_key_size_map_get(*draft->keys, key);
            if (existing) {
                id = *existing;
            } else {
                size_t hole;
                id = next_hole(self, &free_from, &hole) ? hole : draft->by_id.count;
                struct member *member = BOX((struct member){.value = plan_value_clone(&self->initial)});
                if (id == draft->by_id.count) {
                    PUSH(&draft->by_id, member);
                    PUSH(&positions, (struct members_positions){});
                } else {
                    draft->by_id.at[id] = member;
                }
                OWN(&draft->keys, member_key_size_map_clone(*draft->keys));
                member_key_size_map_put(draft->keys, key, id);
            }
            PUSH(&order, id);
            members_positions_push(&positions.at[id], i);
            if (members_positions_as_slice(&positions.at[id]).count > 1)
                continue;
            unique_seen++;
        }
        if (self->visit_inputs) {
            bool entered;
            TRY(scope->enter_visit(scope->self, item, &entered, error));
            if (!entered)
                continue;
        }
        // Keep the list and keys' reads apart until every element has its key.
        struct size_set *reads = family_join_reads(self, scope);
        if (reads)
            SWAP(reads, &argument_reads);
        const struct members_live *source = has_live ? &live : &self->live;
        const struct core_data_asked *asked_ref = &source->by_id.at[id]->asked;
        struct parameters ask_args = {scope, {item, 1, 0}};
        struct core_eval_scope ask_scope = parameters_as_core_eval_scope(&ask_args);
        struct core_data_question_option question = {};
        bool force_read = force || (core_data_asked_owes_read(asked_ref) && !asked_ref->active.some);
        TRY(resource_ask_one(resource, asked_ref, plan, run, &ask_scope, force_read,
                             (struct plan_value_option){}, seal, &question, error));
        reads = family_join_reads(self, scope);
        if (reads)
            SWAP(reads, &argument_reads);
        if (question.some) {
            changed = true;
            struct members_live *draft = live_draft(self, &live, &has_live);
            OWN(&draft->by_id.at[id], member_clone(draft->by_id.at[id]));
            struct member *member = draft->by_id.at[id];
            bool was_pending = member->asked.active.some;
            bool was_stale = !core_data_asked_is_current_asked(&member->asked, resource->context);
            bool had_failure = member->failure.some;
            members_apply_question(member, id, question.value, resource->context, &calls, &cancel);
            if (same_order) {
                draft->pending = draft->pending - was_pending
                                 + (member->asked.active.some || size_core_data_work_map_has(calls, id));
                draft->stale = draft->stale - was_stale
                               + !core_data_asked_is_current_asked(&member->asked, resource->context);
                if (member->failure.some)
                    size_core_data_failure_map_put(&draft->failed, i,
                                                   core_data_failure_clone(&member->failure.value));
                else if (had_failure)
                    size_core_data_failure_map_remove(&draft->failed, i, nullptr);
            }
        }
    }
    struct size_set *joined = family_join_reads(self, scope);
    if (joined) {
        if (!size_set_equal(*self->live.join_reads, *joined)) {
            struct members_live *draft = live_draft(self, &live, &has_live);
            draft->join_reads = BOX(size_set_clone(*joined));
            changed = true;
        }
        EACH (member_id, argument_reads)
            size_set_add(joined, *member_id);
    }
    bool values_changed = false;
    if (!same_order) {
        struct members_live *lv = &live;
        lv->pending = 0;
        lv->stale = 0;
        lv->failed.count = 0;
        for (size_t pos = 0; pos < order.count; pos++) {
            size_t id = order.at[pos];
            if (members_positions_first(&positions.at[id]) != pos)
                continue;
            const struct member *m = lv->by_id.at[id];
            lv->pending += m->asked.active.some || size_core_data_work_map_has(calls, id);
            lv->stale += !core_data_asked_is_current_asked(&m->asked, resource->context);
            if (m->failure.some)
                size_core_data_failure_map_put(&lv->failed, pos, core_data_failure_clone(&m->failure.value));
        }
        if (unique_seen < lv->keys->count) {
            struct dropped_capability_list dropped = {};
            struct members_keep keep = {&positions, lv, &dropped};
            if (unique_seen < lv->keys->count - unique_seen) {
                struct member_key_size_map compact = {};
                EACH (entry, *lv->keys)
                    if (keep_member(&keep, entry->value))
                        PUSH(&compact, *entry);
                lv->keys = BOX(compact);
            } else {
                OWN(&lv->keys, member_key_size_map_clone(*lv->keys));
                RETAIN(entry, lv->keys, keep_member(&keep, entry->value));
            }
            SORT(&dropped, by_dropped_id);
            EACH (dropped_entry, dropped)
                PUSH(&cancel, dropped_entry->cap);
        }
        // Keep the stable ordinals, but do not copy vacant trailing rows on each edit.
        while (lv->by_id.count && !lv->by_id.at[lv->by_id.count - 1])
            lv->by_id.count--;
        if (positions.count > lv->by_id.count)
            positions.count = lv->by_id.count;
        bool order_changed = !size_list_equal(order, *self->live.order);
        lv->order = BOX(order);
        lv->positions = BOX(positions);
        values_changed =
            (prior && prior->changed)
            || (order_changed && (lv->order->count != self->live.order->count || values_moved(self, lv)));
        if (values_changed)
            lv->aggregate = (struct plan_value_option){};
        changed |= order_changed;
    }
    if (!changed) {
        *out = (struct core_data_question_option){};
        return true;
    }
    struct size_core_data_work_pair_list issue = {};
    EACH (work, calls)
        PUSH(&issue, ((struct size_core_data_work_pair){work->key, work->value}));
    struct members_edit *edit = BOX((struct members_edit){.live = live, .issue = issue, .cancel = cancel});
    *out = (struct core_data_question_option){true,
                                              {.kind = CORE_DATA_QUESTION_FAMILY,
                                               .family = {.pending = live.pending != 0,
                                                          .failed = members_live_failed(&live),
                                                          .current = live.stale == 0,
                                                          .changed = values_changed,
                                                          .payload = (struct any){edit, ANY_MEMBERS_EDIT}}}};
    return true;
}

static bool invalid_plan(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
    return false;
}

// A member's work to issue, with its ordinal, the index of its edit and the edit's family.
struct issuing_work {
    size_t ordinal, edit_index, family, id;
    struct core_data_work work;
};
LIST(issuing_work_list, struct issuing_work);

static int by_issuing_ordinal(const void *a, const void *b) {
    size_t first = ((const struct issuing_work *)a)->ordinal;
    size_t second = ((const struct issuing_work *)b)->ordinal;
    return (first > second) - (first < second);
}

// A reply that marks its members for a reread: each one is read again, and gets a capability for it.
static bool reread_replies(struct data *data, const struct plan *plan, size_t index, struct any reply,
                           struct core_turn *turn, struct core_data_prepared *prepared,
                           struct core_fault *error) {
    if (data->resources.at[index].context == 0)
        return true;
    struct family *family = resource_family(&data->resources.at[index]);
    if (!family || reply.kind != ANY_LAND)
        return invalid_plan(error);
    struct land *land = reply.at;
    EACH (entry, land->updates) {
        size_t id = entry->key;
        struct members_update *update = &entry->value;
        const struct core_data_asked *held = &members_live_member(&family->live, id)->asked;
        if (!held->reread)
            continue;
        struct plan_value_list_option args = plan_value_list_option_clone(held->asked);
        if (!args.some)
            return invalid_plan(error);
        struct plan_value_list_core_data_work_pair_option reread = data_reread(data, plan, index, args.value);
        if (!reread.some)
            return invalid_plan(error);
        struct core_data_capability cap;
        TRY(core_data_prepared_issue(prepared, turn, &cap, error));
        update->next = (struct core_data_capability_option){true, cap};
        struct core_data_target target = {.kind = CORE_DATA_TARGET_MEMBER, .member = {index, id}};
        PUSH(&prepared->sends, {cap, target, reread.value.second});
    }
    return true;
}

// members.rs:664-754
bool members_edit_prepare(struct data *data, const struct plan *plan, struct size_any_pair_list changes,
                          struct core_turn *turn, struct core_data_prepared *prepared,
                          struct size_size_map repeats,
                          struct root_reads_option (*reads)(void *context, size_t), void *context,
                          struct core_fault *error) {
    // Declared resources precede every member. A member keeps its runtime
    // row across refreshes, also when a later row joins an earlier family.
    struct size_members_edit_box_pair_list edits = {};
    EACH (change, changes) {
        if (change->second.kind == ANY_MEMBERS_EDIT) {
            PUSH(&edits, ((struct size_members_edit_box_pair){change->first, change->second.at}));
            continue;
        }
        TRY(reread_replies(data, plan, change->first, change->second, turn, prepared, error));
        PUSH(&prepared->lists, *change);
    }
    sweeps_order(data, plan, &edits, reads, context);
    struct issuing_work_list issuing = {};
    for (uint32_t at = 0; at < edits.count; at++) {
        size_t family = edits.at[at].first;
        struct members_edit *edit = edits.at[at].second;
        EACH (old, edit->cancel)
            TRY(core_data_prepared_retire(prepared, turn, *old, error));
        edit->cancel = (struct core_data_capability_list){};
        if (edit->live.ordinals->count < edit->live.by_id.count) {
            OWN(&edit->live.ordinals, size_list_clone(*edit->live.ordinals));
            struct size_list *ordinals = edit->live.ordinals;
            size_t added = edit->live.by_id.count - ordinals->count;
            if (added > SIZE_MAX - prepared->member_rows) {
                *error = (struct core_fault){.kind = CORE_FAULT_RESOURCE_EXHAUSTED};
                return false;
            }
            size_t end = prepared->member_rows + added;
            for (size_t n = prepared->member_rows; n < end; n++)
                PUSH(ordinals, n);
            prepared->member_rows = end;
        }
        EACH (pair, edit->issue)
            PUSH(&issuing, ((struct issuing_work){edit->live.ordinals->at[pair->first], at, family,
                                                  pair->first, pair->second}));
        edit->issue = (struct size_core_data_work_pair_list){};
    }
    SORT(&issuing, by_issuing_ordinal);
    EACH (row, issuing) {
        struct core_data_target target = {.kind = CORE_DATA_TARGET_MEMBER, .member = {row->family, row->id}};
        size_t *repeat = size_size_map_get(repeats, row->family);
        for (size_t n = 1; n < (repeat ? *repeat : 0); n++) {
            struct core_data_capability cap;
            TRY(core_data_prepared_issue(prepared, turn, &cap, error));
            TRY(core_data_prepared_retire(prepared, turn, cap, error));
            PUSH(&prepared->sends, {cap, target, core_data_work_clone(&row->work)});
        }
        struct core_data_capability cap;
        TRY(core_data_prepared_issue(prepared, turn, &cap, error));
        members_live_member_mut(&edits.at[row->edit_index].second->live, row->id)->asked.active =
            (struct core_data_capability_option){true, cap};
        PUSH(&prepared->sends, {cap, target, row->work});
    }
    EACH (pair, edits)
        PUSH(&prepared->lists, ((struct size_any_pair){pair->first, {pair->second, ANY_MEMBERS_EDIT}}));
    return true;
}

// Decodes the instruction at `code` if it is `op` followed by `Return`, and gives its first operand.
static struct size_option indexed_read(const struct plan *plan, struct plan_code code, enum opcode op) {
    struct bytes_reader wire = bytes_reader_new(plan_code_at(plan, code));
    struct opcode_u64_x3_pair first, last;
    struct trap cause;
    if (!steps_instruction(&wire, &first, &cause))
        return (struct size_option){};
    if (!steps_instruction(&wire, &last, &cause))
        return (struct size_option){};
    bool matches = first.first == op && last.first == OPCODE_RETURN && bytes_reader_is_empty(&wire);
    return matches ? (struct size_option){true, first.second.at[0]} : (struct size_option){};
}

// members.rs:757-771
struct size_option members_indexed_family(const struct plan *plan, uint32_t region) {
    if (region >= plan->regions.count)
        return (struct size_option){};
    const struct regions_row *row = &plan->regions.at[region];
    struct size_option index = indexed_read(plan, row->key, OPCODE_LOAD_INDEX);
    if (!index.some || index.value != 0)
        return (struct size_option){};
    return indexed_read(plan, row->subject, OPCODE_LOAD_RESOURCE);
}

// members.rs:774-782
void land_invalidate(struct land *self, struct members_live *live, struct slice_list *blocks) {
    EACH (update, self->updates) {
        if (!update->value.value.some)
            continue;
        EACH (position, members_positions_as_slice(&live->positions->at[update->key]))
            blocks->at[*position / WRITE_BLOCK] = (struct slice){};
    }
}

// members.rs:784-794
struct size_plan_value_map land_positions(struct land *self, struct members_live *live) {
    struct size_plan_value_map items = {};
    EACH (update, self->updates) {
        if (!update->value.value.some)
            continue;
        EACH (position, members_positions_as_slice(&live->positions->at[update->key]))
            size_plan_value_map_put(&items, *position, plan_value_clone(&update->value.value.value));
    }
    return items;
}

// members.rs:795-809
const struct core_data_failure *land_cause(struct land *self, struct members_live *live) {
    const struct core_data_failure *cause = nullptr;
    size_t cause_pos = 0;
    EACH (failed, live->failed) {
        if (!size_members_update_map_has(self->updates, live->order->at[failed->key])) {
            cause = &failed->value;
            cause_pos = failed->key;
            break;
        }
    }
    EACH (update, self->updates) {
        if (!update->value.failure.some)
            continue;
        size_t pos = members_positions_first(&live->positions->at[update->key]);
        if (!cause || pos < cause_pos) {
            cause = &update->value.failure.value;
            cause_pos = pos;
        }
    }
    return cause;
}

// members.rs:810-819
struct land land_new(struct members_live *live) {
    return (struct land){.pending = live->pending, .stale = live->stale, .failed = live->failed.count};
}

// members.rs:820-854
void land_add(struct land *self, struct members_live *live, size_t id,
              struct plan_value_core_data_failure_result answer, size_t context) {
    const struct member *member = members_live_member(live, id);
    bool was_stale = !core_data_asked_is_current_asked(&member->asked, context);
    bool reread = core_data_asked_owes_read(&member->asked);
    struct plan_value_option value = {};
    struct core_data_failure_option failure = {};
    if (answer.ok) {
        if (!core_eval_equivalent(&member->value, &answer.value))
            value = (struct plan_value_option){true, answer.value};
    } else if (!reread) {
        failure = (struct core_data_failure_option){true, answer.error};
    }
    bool answered = answer.ok;
    bool now_stale = answered ? (member->asked.closed || !member->asked.asked.some) : was_stale;
    self->pending -= member->asked.active.some && !reread;
    self->stale = self->stale - was_stale + now_stale;
    self->failed = self->failed - member->failure.some + failure.some;
    self->changed |= value.some;
    size_members_update_map_put(
        &self->updates, id,
        (struct members_update){.value = value, .failure = failure, .answered = answered});
    self->projection = (struct plan_value_option){};
}

// members.rs:855-874
const struct plan_value *land_aggregate(struct land *self, struct members_live *live) {
    if (!self->changed)
        return members_live_aggregate(live);
    if (!self->projection.some) {
        live->previous = (struct plan_value_option){};
        struct plan_value_list items = {};
        EACH (id, *live->order) {
            const struct members_update *update = size_members_update_map_get(self->updates, *id);
            const struct plan_value *value =
                update && update->value.some ? &update->value.value : members_live_value(live, *id);
            PUSH(&items, plan_value_clone(value));
        }
        self->projection = (struct plan_value_option){true, plan_value_list(items)};
    }
    return &self->projection.value;
}

// members.rs:879-884
bool parameters_param(const struct parameters *self, uint16_t index, size_t pc, struct plan_value *out,
                      struct trap *error) {
    if (index >= self->second.count) {
        *error = (struct trap){.kind = TRAP_BAD_PARAM, .bad_param = {pc, index}};
        return false;
    }
    *out = plan_value_clone(&self->second.at[index]);
    return true;
}

// members.rs:885-888
struct f64_option parameters_clock(struct parameters *self) {
    return self->first->clock(self->first->self);
}

// members.rs:885-888
struct u16_option parameters_cut(const struct parameters *self, struct u32_option region) {
    return self->first->cut(self->first->self, region);
}

// members.rs:885-888
bool parameters_derive(struct parameters *self, uint32_t id, size_t pc, struct plan_value *out,
                       struct trap *error) {
    return self->first->derive(self->first->self, id, pc, out, error);
}

// members.rs:885-888
struct core_eval_step_list_option parameters_executable(const struct parameters *self, uint32_t id) {
    return self->first->executable(self->first->self, id);
}

// members.rs:885-888
bool parameters_mutation(struct parameters *self, size_t id, bool failed, size_t pc, struct plan_value *out,
                         struct trap *error) {
    return self->first->mutation(self->first->self, id, failed, pc, out, error);
}

// members.rs:885-888
bool parameters_mutation_failure(struct parameters *self, size_t id, size_t pc, struct plan_value *out,
                                 struct trap *error) {
    return self->first->mutation_failure(self->first->self, id, pc, out, error);
}

// members.rs:885-888
bool parameters_resource(struct parameters *self, uint32_t id, enum resource_part part, size_t pc,
                         struct plan_value *out, struct trap *error) {
    return self->first->resource(self->first->self, id, part, pc, out, error);
}

// members.rs:885-888
bool parameters_resource_failure(struct parameters *self, size_t id, size_t pc, struct plan_value *out,
                                 struct trap *error) {
    return self->first->resource_failure(self->first->self, id, pc, out, error);
}

// members.rs:885-888
struct core_route_routes *parameters_routes(const struct parameters *self) {
    return self->first->routes(self->first->self);
}

// members.rs:885-888
bool parameters_slot(struct parameters *self, uint32_t id, size_t pc, struct plan_value *out,
                     struct trap *error) {
    return self->first->slot(self->first->self, id, pc, out, error);
}
