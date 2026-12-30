// engine/core-engine/src/wake.rs
#include "core-engine.h"
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT

static void wake_holders_rejudge_all(struct wake_holders *self,
                                     struct wake_judged_option (*judge)(void *context, struct slot_id),
                                     void *context);
static void wake_holders_rejudge(struct wake_holders *self, struct slot_id id,
                                 struct wake_judged_option (*judge)(void *context, struct slot_id),
                                 void *context);
static void core_engine_core_engine_revise_wake(struct core_engine_core_engine *self,
                                                struct wake_holders *wake, struct wake_change change);

// The engine's state for one judging pass: the judge reads the reader and the shown dialogs.
struct wake_judge_context {
    struct core_engine_core_engine *self;
    const struct reader_projection *reader;
    struct screen_shown *shown;
};

static struct wake_judged_option wake_judge_each(void *context, struct slot_id id) {
    struct wake_judge_context *judge = context;
    return core_engine_core_engine_judge_wake(judge->self, judge->reader, judge->shown, id);
}

// What the reader says of a row now: whether it is hidden and its parent, or none where the row is gone.
static struct bool_slot_id_option_pair_option wake_now(struct core_engine_core_engine *self,
                                                       const struct reader_projection *reader,
                                                       struct screen_shown *shown, struct slot_id id) {
    struct text_node_option row = reader_projection_get(reader, id);
    if (!row.some)
        return (struct bool_slot_id_option_pair_option){};
    struct slot_id_option parent =
        row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    bool hidden = core_engine_core_engine_hidden(self, &row.value, shown);
    return (struct bool_slot_id_option_pair_option){true, {hidden, parent}};
}

// wake.rs:75-80
struct wake_holders wake_holders_of(const struct plan *plan) {
    return (struct wake_holders){.bound = core_plan_wakelock_required(plan)};
}

// wake.rs:82-84
struct wakelock wake_holders_state(const struct wake_holders *self) {
    return self->state;
}

// wake.rs:95-97
bool wake_holders_is_cold(const struct wake_holders *self) {
    return self->cold;
}

// wake.rs:101-114
void wake_holders_open(struct wake_holders *self) {
    uint64_t incarnation = self->state.incarnation + 1;
    bool bound = self->bound;
    uint64_t visits = self->visits;
    *self = (struct wake_holders){
        .state = {incarnation, 0, false},
        .bound = bound,
        .cold = true,
        .visits = visits,
    };
}

// wake.rs:117-124
void wake_holders_close(struct wake_holders *self) {
    self->holders = (struct slot_id_wake_holder_map){};
    self->chain = (struct slot_id_chain_node_map){};
    self->seen = (struct slot_id_list){};
    self->contributing = 0;
    self->cold = false;
    wake_holders_commit(self);
}

// wake.rs:128-145
bool wake_holders_rebuilt(const struct wake_holders *self,
                          struct slot_id_u32_pair_core_fault_result_list rows,
                          struct wake_judged_option (*judge)(void *context, struct slot_id), void *context,
                          struct wake_holders *out, struct core_fault *error) {
    struct wake_holders fresh = {
        .state = self->state,
        .bound = self->bound,
        .open = slice_list_clone(self->open),
        .visits = self->visits,
    };
    EACH (row, rows) {
        if (!row->ok) {
            *error = row->error;
            return false;
        }
        wake_holders_observe(&fresh, row->value.first, row->value.second, true, judge, context);
    }
    *out = fresh;
    return true;
}

// wake.rs:149-166
void wake_holders_observe(struct wake_holders *self, struct slot_id id, uint32_t mount, bool requests,
                          struct wake_judged_option (*judge)(void *context, struct slot_id), void *context) {
    struct wake_holder *held = slot_id_wake_holder_map_get(self->holders, id);
    if (requests && held && held->mount == mount)
        return;
    if (held)
        wake_holders_withdraw(self, id);
    if (requests)
        wake_holders_admit(self, id, judge, context);
}

// wake.rs:172-194
void wake_holders_changed(struct wake_holders *self,
                          struct slot_id_bool_slot_id_option_pair_option_pair_list rows,
                          struct wake_judged_option (*judge)(void *context, struct slot_id), void *context) {
    struct slot_id_list stale = {};
    EACH (row, rows) {
        if (!row->second.some)
            wake_holders_withdraw(self, row->first);
        struct chain_node *node = slot_id_chain_node_map_get(self->chain, row->first);
        if (!node)
            continue;
        bool same = row->second.some && row->second.value.first == node->hidden
                    && slot_id_option_equal(row->second.value.second, node->parent);
        if (!same)
            EXTEND(&stale, node->holders);
    }
    SORT(&stale, slot_id_order);
    DEDUP(&stale, slot_id_order);
    EACH (id, stale)
        wake_holders_rejudge(self, *id, judge, context);
}

// wake.rs:216-224
// The router or the open dialogs moved: whether each holder's route or dialog is shown may have
// changed.
static void wake_holders_rejudge_all(struct wake_holders *self,
                                     struct wake_judged_option (*judge)(void *context, struct slot_id),
                                     void *context) {
    if (!self->holders.count)
        return;
    struct slot_id_list ids = {};
    EACH (entry, self->holders)
        PUSH(&ids, entry->key);
    EACH (id, ids)
        wake_holders_rejudge(self, *id, judge, context);
}

// wake.rs:228-234
bool wake_holders_reopened(struct wake_holders *self, struct slice_list open) {
    if (slice_list_equal(self->open, open))
        return false;
    self->open = slice_list_clone(open);
    return true;
}

// wake.rs:237-245
bool wake_holders_commit(struct wake_holders *self) {
    bool held = self->contributing > 0;
    if (held == self->state.held)
        return false;
    self->state.held = held;
    self->state.revision += 1;
    return true;
}

// wake.rs:247-252
static void wake_holders_rejudge(struct wake_holders *self, struct slot_id id,
                                 struct wake_judged_option (*judge)(void *context, struct slot_id),
                                 void *context) {
    if (slot_id_wake_holder_map_has(self->holders, id)) {
        wake_holders_withdraw(self, id);
        wake_holders_admit(self, id, judge, context);
    }
}

// wake.rs:254-269
void wake_holders_withdraw(struct wake_holders *self, struct slot_id id) {
    struct wake_holder holder = {};
    if (!slot_id_wake_holder_map_remove(&self->holders, id, &holder))
        return;
    if (holder.eligible)
        self->contributing -= 1;
    EACH (at, holder.chain) {
        struct chain_node *node = slot_id_chain_node_map_get(self->chain, *at);
        if (!node)
            continue;
        RETAIN(h, &node->holders, !slot_id_equal(*h, id));
        if (!node->holders.count)
            slot_id_chain_node_map_remove(&self->chain, *at, nullptr);
    }
}

// wake.rs:271-298
void wake_holders_admit(struct wake_holders *self, struct slot_id id,
                        struct wake_judged_option (*judge)(void *context, struct slot_id), void *context) {
    self->visits += 1;
    // A holder that is no longer mounted holds nothing.
    struct wake_judged_option judged = judge(context, id);
    if (!judged.some)
        return;
    if (judged.value.eligible)
        self->contributing += 1;
    struct slot_id_list chain = {};
    EACH (link, judged.value.chain) {
        struct chain_node *node = slot_id_chain_node_map_entry(&self->chain, link->first, nullptr);
        node->hidden = link->second;
        node->parent = link->third;
        PUSH(&node->holders, id);
        PUSH(&chain, link->first);
    }
    struct wake_holder holder = {judged.value.mount, judged.value.eligible, chain};
    slot_id_wake_holder_map_put(&self->holders, id, holder);
}

// wake.rs:315-321
bool wake_requests(const struct text_node *row) {
    struct set *carried = properties_properties_carried(&row->properties);
    if (!carried)
        return false;
    const struct columns_value *word = carried->get(carried->self, GENERATED_PROP_ID_WAKELOCK);
    return word && word->kind == COLUMNS_VALUE_STR && slice_is(word->str.value, "screen");
}

// wake.rs:327-329
struct wakelock core_engine_core_engine_wakelock(struct core_engine_core_engine *self) {
    return wake_holders_state(&self->wake);
}

// wake.rs:336-353
struct wake_change core_engine_core_engine_wake_change(struct core_engine_core_engine *self) {
    if (!self->wake.bound)
        return (struct wake_change){.kind = WAKE_CHANGE_UNBOUND};
    if (!self->session.some)
        return (struct wake_change){.kind = WAKE_CHANGE_ENDED};
    if (wake_holders_is_cold(&self->wake) || host_publication_recovering(&self->view.status))
        return (struct wake_change){.kind = WAKE_CHANGE_WHOLE};
    struct pending_change_option pending =
        core_session_pending_change(state_session_core(&self->session.value));
    if (!pending.some)
        return (struct wake_change){.kind = WAKE_CHANGE_WHOLE};
    bool routed = host_publication_routed(&self->view.status);
    return (struct wake_change){.kind = WAKE_CHANGE_ROWS, .rows = {pending.value, routed}};
}

// wake.rs:357-365
void core_engine_core_engine_refresh_wake(struct core_engine_core_engine *self, struct wake_change change) {
    if (change.kind == WAKE_CHANGE_UNBOUND)
        return;
    struct wake_holders wake = TAKE(&self->wake);
    core_engine_core_engine_revise_wake(self, &wake, change);
    wake_holders_commit(&wake);
    self->wake = wake;
}

// wake.rs:367-416
static void core_engine_core_engine_revise_wake(struct core_engine_core_engine *self,
                                                struct wake_holders *wake, struct wake_change change) {
    if (!self->session.some) {
        wake_holders_close(wake);
        return;
    }
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slice_list_option modals = state_session_open_modals(session);
    struct slice_list open = modals.some ? modals.value : (struct slice_list){};
    bool moved = wake_holders_reopened(wake, open);
    struct screen_shown shown = screen_shown_new(open);
    struct wake_judge_context judge = {self, &reader, &shown};
    switch (change.kind) {
    case WAKE_CHANGE_UNBOUND:
        break;
    case WAKE_CHANGE_ENDED:
        wake_holders_close(wake);
        break;
    case WAKE_CHANGE_WHOLE: {
        struct text_node_slot_id_list_pair_core_fault_result_list visited =
            reader_projection_preorder(&reader, self->view.sites.roots);
        struct slot_id_u32_pair_core_fault_result_list rows = {};
        EACH (item, visited) {
            struct slot_id_u32_pair_core_fault_result result = {};
            if (!item->ok) {
                result.error = item->error;
            } else if (wake_requests(&item->value.first)) {
                result.ok = true;
                result.value =
                    (struct slot_id_u32_pair){item->value.first.id, item->value.first.mount_generation};
            } else {
                continue;
            }
            PUSH(&rows, result);
        }
        struct wake_holders fresh = {};
        struct core_fault error = {};
        if (wake_holders_rebuilt(wake, rows, wake_judge_each, &judge, &fresh, &error))
            *wake = fresh;
        break;
    }
    case WAKE_CHANGE_ROWS: {
        struct pending_change pending = change.rows.change;
        bool routed = change.rows.routed;
        struct slot_id_list changed = {};
        EXTEND(&changed, pending.created);
        EACH (row, pending.updated)
            PUSH(&changed, row->id);
        struct slot_id_list seen = TAKE(&wake->seen);
        // A pending record can carry its properties without the layout the turn
        // settled, so each row is read as the reader holds it now.
        struct slot_id_list rows = {};
        EXTEND(&rows, seen);
        EXTEND(&rows, changed);
        if (wake->holders.count) {
            struct slot_id_bool_slot_id_option_pair_option_pair_list entries = {};
            EACH (id, pending.removed)
                PUSH(&entries, ((struct slot_id_bool_slot_id_option_pair_option_pair){*id, {}}));
            EACH (id, rows)
                PUSH(&entries, ((struct slot_id_bool_slot_id_option_pair_option_pair){
                                   *id, wake_now(self, &reader, &shown, *id)}));
            wake_holders_changed(wake, entries, wake_judge_each, &judge);
        }
        EACH (id, rows) {
            struct text_node_option row = reader_projection_get(&reader, *id);
            if (row.some)
                wake_holders_observe(wake, *id, row.value.mount_generation, wake_requests(&row.value),
                                     wake_judge_each, &judge);
        }
        wake->seen = changed;
        if ((routed || moved) && wake->holders.count)
            wake_holders_rejudge_all(wake, wake_judge_each, &judge);
        break;
    }
    }
}

// wake.rs:419-445
struct wake_judged_option core_engine_core_engine_judge_wake(struct core_engine_core_engine *self,
                                                             const struct reader_projection *reader,
                                                             struct screen_shown *shown, struct slot_id id) {
    struct text_node_option row = reader_projection_get(reader, id);
    if (!row.some)
        return (struct wake_judged_option){};
    // A node the layout has not placed is not displayed.
    bool eligible = row.value.layout.some;
    struct slot_id_bool_slot_id_option_triple_list chain = {};
    struct slot_id_option at = {true, id};
    while (at.some) {
        struct text_node_option node = reader_projection_get(reader, at.value);
        if (!node.some)
            break;
        struct slot_id_option parent =
            node.value.layout.some ? node.value.layout.value.parent : (struct slot_id_option){};
        bool hidden = core_engine_core_engine_hidden(self, &node.value, shown);
        eligible = eligible && !hidden;
        PUSH(&chain, ((struct slot_id_bool_slot_id_option_triple){at.value, hidden, parent}));
        at = parent;
    }
    return (struct wake_judged_option){true, {row.value.mount_generation, eligible, chain}};
}
#endif
