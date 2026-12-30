// engine/core-engine/src/publish.rs
#include "core-engine.h"
#include "publisher.h"

// The lists and callbacks that one walk hands to the producer and the sites.
struct walk_publish {
    struct publication_sites *sites;
    const struct core_plan_paint_reader *core;
    struct node_numbers *numbers;
    struct helpers_projection *last;
    struct u64_set pushed;
    const struct plan *plan;
    struct slot_id_list removed;
    struct slot_id_stacking_inputs_pair_list fresh;
#if !EXACT_ANDROID
    struct row_pair_config_option pairs;
    struct u32_list lists;
#endif
};

#if EXACT_NATIVE
#if EXACT_INVOKERS
static struct slot_id_option walk_number_slot(void *context, uint32_t number) {
    return node_numbers_id(context, number);
}
#endif

static struct scene_item_ref_list_scene_sides_removal_list_triple walk_staged_parts(
    void *, struct helpers_staged *change) {
    struct scene_item_ref_list refs = {};
    EACH (item, change->items)
        PUSH(&refs, &item->second);
    struct scene_sides rows = TAKE(&change->rows);
    struct removal_list removals = TAKE(&change->removals);
    return (struct scene_item_ref_list_scene_sides_removal_list_triple){refs, rows, removals};
}

static void walk_no_attach(void *, const struct scene_tables *, struct scene_revision *) {}

static bool walk_staged_install(void *context, struct scene_tables *, struct helpers_staged staged,
                                struct scene_sides rows, struct removal_list removals, struct slice *) {
    struct walk_publish *w = context;
    helpers_staged_install(staged, w->last, rows, removals);
    return true;
}

static struct scene_item_ref_list_scene_sides_removal_list_triple walk_built_parts(
    void *, struct structure_built *built) {
    return structure_built_native_change(built);
}

// The replaces of a revision that removes rows, when the row pairs of the product collect them.
static void walk_built_attach(void *context, const struct scene_tables *projection,
                              struct scene_revision *made) {
#if EXACT_ANDROID
    (void)context;
    (void)projection;
    (void)made;
#else
    struct walk_publish *w = context;
    if (w->pairs.some && made->header.whole == 0 && made->removals.count && w->lists.count)
        made->replaces = w->pairs.value.collect(projection, &w->last->rows, w->numbers, w->lists, made);
#endif
}

static bool walk_built_install(void *context, struct scene_tables *, struct structure_built built,
                               struct scene_sides rows, struct removal_list, struct slice *error) {
    struct walk_publish *w = context;
    structure_built_retain_native_rows(&built, rows);
    if (!structure_built_install(built, core_plan_paint_reader_deref(w->core), w->numbers, w->last, w->pushed,
                                 w->plan, error))
        return false;
    publication_sites_update_stacking_inputs(w->sites, w->last, w->removed, w->fresh);
    return true;
}

// publish.rs:178-512
bool core_engine_core_engine_walk_navigation(struct core_engine_core_engine *self, bool allowed, bool retry,
                                             struct scene_revision_option *out, struct slice *error) {
    allowed = publication_state_delta_allowed(&self->view, allowed);
    if (!self->session.some)
        UNREACHABLE("a booted session");
    struct state_session *session = &self->session.value;
    struct core_plan_paint_reader paint = state_session_style_reader(session);
    struct publication_sites *sites = &self->view.sites;
    struct routing_entries *entries = &self->view.entries;
    const struct core_session *paint_session = core_plan_paint_reader_deref(&paint);
#if EXACT_POSITIONS
    struct positions_ref_positions_ref_pair_option pending_positions =
        core_session_pending_positions(paint_session);
    if (pending_positions.some) {
        const struct positions *base = pending_positions.value.first;
        const struct positions *next = pending_positions.value.second;
        bool direct = allowed && !submit_receiver_needs_text_comparison(&self->receiver)
                      && !host_publication_routed(&self->view.status);
        if (next && direct && self->view.last.some) {
            struct helpers_projection *last = &self->view.last.value;
            uint32_t first = next->first + 1;
            struct scene_revision_option published = {};
            if (!producer_publish_positions(&self->view.scene, &last->tables, first, *base->values,
                                            *next->values, &published, error))
                return false;
            if (published.some)
                return core_engine_core_engine_finish_native_delta(self, published, out, error);
        }
        allowed = false;
    }
#endif
    bool based = allowed && self->view.last.some;
    if (based && sites->snap) {
        uint64_t edits = core_session_pending_edit_count(paint_session);
        uint64_t compared = sites->stacking ? edits : core_session_pending_update_count(paint_session);
        based = edits + (1 + (uint64_t)sites->stacking) * compared < self->view.last.value.tables.items.count;
    }
    struct pending_projection pending =
        publication_state_pending_projection(&self->view, &paint, &self->view.numbers, based);
    bool direct =
        based && producer_based(&self->view.scene) && !submit_receiver_needs_text_comparison(&self->receiver);
#if EXACT_HOST_APPKIT
    bool history = sites->history_policy || entries->history != nullptr;
    // A structural change can replace a guard without touching the root.
    direct = direct && !history;
#endif
    if (direct && !pending.structural && pending.change.some && self->view.last.some) {
        struct pending_change *change = &pending.change.value;
        struct helpers_projection *last = &self->view.last.value;
        uint32_t original = change->updated.count;
        const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
        struct snapshot_snapshot_ref_u64_set_pair native = {scene, entries->pushed};
        struct helpers_staged_option staged = {};
        if (!publication_sites_update_in_place(sites, &paint, &self->view.numbers, last, &change->updated,
                                               true, native, &staged, error))
            return false;
        if (staged.some) {
            if (PUBLICATION_SITES_MOVES)
                scene_sides_merge(&staged.value.rows, TAKE(&pending.moves));
            struct slot_id_stacking_inputs_pair_list stacking_updates = TAKE(&staged.value.stacking_updates);
            struct walk_publish w = {.last = last};
            struct scene_revision_option next = {};
            if (!producer_publish_projected_delta_helpers_staged(
                    &self->view.scene, &last->tables, staged.value, walk_staged_parts, nullptr,
                    walk_no_attach, nullptr, walk_staged_install, &w, &next, error))
                return false;
            publication_sites_update_stacking_inputs(sites, last, (struct slot_id_list){}, stacking_updates);
            return core_engine_core_engine_finish_native_delta(self, next, out, error);
        }
        change->updated.count = original;
    }
    struct helpers_projection projection = {};
    struct node_numbers numbers = {};
    if (pending.change.some && self->view.last.some && pending.structural) {
        struct pending_change change = pending.change.value;
        struct helpers_projection *last = &self->view.last.value;
        struct slot_id_list removed_slots = slot_id_list_clone(change.removed);
        struct slot_id_stacking_inputs_pair_list_option fresh_stacking = pending.stacking;
        struct structure_built_option built = {};
        if (!publication_sites_structure(sites, &paint, &self->view.numbers, last, change, entries->rows,
                                         &built, error))
            return false;
        if (built.some) {
            struct structure_built staged = built.value;
            if (PUBLICATION_SITES_MOVES)
                structure_built_add_rows(&staged, TAKE(&pending.moves));
            const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
            if (fresh_stacking.some && direct
                && publication_sites_keeps_scene_wide(sites, &paint, &self->view.numbers, last, &staged)
                && (!sites->navigation || structure_built_stage_nav(&staged, last, entries->pushed, scene))
                && (!sites->dialogs || structure_built_stage_menus(&staged, last, scene))) {
                struct slot_id_stacking_inputs_pair_list fresh = fresh_stacking.value;
                struct walk_publish w = {
                    .sites = sites,
                    .core = &paint,
                    .last = last,
                    .pushed = entries->pushed,
                    .plan = sites->plan,
                    .removed = removed_slots,
                    .fresh = fresh,
                };
#if !EXACT_ANDROID
                if (self->view.row_pairs.some) {
                    w.pairs = self->view.row_pairs;
                    w.lists =
                        core_engine_core_engine_virtualized_list_node_ids_with(self, &self->view.numbers);
                }
#endif
                struct node_numbers numbers_cell = TAKE(&self->view.numbers);
                w.numbers = &numbers_cell;
                struct scene_revision_option published = {};
                bool ok = producer_publish_projected_delta_structure_built(
                    &self->view.scene, &last->tables, staged, walk_built_parts, nullptr, walk_built_attach,
                    &w, walk_built_install, &w, &published, error);
                self->view.numbers = numbers_cell;
                if (!ok)
                    return false;
                return core_engine_core_engine_finish_native_delta(self, published, out, error);
            }
            struct node_numbers fallback_numbers = node_numbers_clone(&self->view.numbers);
            struct helpers_projection next = helpers_projection_clone(last);
            if (!structure_built_install(staged, paint_session, &fallback_numbers, &next, entries->pushed,
                                         sites->plan, error))
                return false;
            struct scene_tables *tables = &next.tables;
            publication_sites_publish_scene_wide(sites, &paint, &fallback_numbers,
                                                 (struct scene_item_list_option){true, tables->items},
                                                 &tables->sides);
            struct core_engine_navigation_navigation_option nav =
                navigation_with_bar_4294967295_core_engine_navigation_navigation(next.nav);
            if (nav.some) {
                struct reader_projection reader = core_session_reader(paint_session);
                publication_sites_publish_tab_bars(sites, &reader, &fallback_numbers, tables,
                                                   nav.value.tabbed);
            }
            if (fresh_stacking.some) {
                publication_sites_update_stacking_inputs(sites, &next, removed_slots, fresh_stacking.value);
            } else {
                struct slot_id_list_option removed = {pending.stand, removed_slots};
                if (!publication_sites_restack(sites, &paint, &fallback_numbers, &next, removed, error))
                    return false;
            }
            projection = next;
            numbers = fallback_numbers;
        } else {
            struct helpers_projection_node_numbers_pair built_projection = {};
            if (!publication_state_project(&self->view, &paint, &built_projection, error))
                return false;
            projection = built_projection.first;
            numbers = built_projection.second;
        }
    } else if (pending.change.some && self->view.last.some) {
        struct pending_change change = pending.change.value;
        struct helpers_projection *last = &self->view.last.value;
        struct node_numbers next_numbers = node_numbers_clone(&self->view.numbers);
        struct slot_id_stacking_inputs_pair_list_option kept =
            publication_sites_check_stacking_updates(sites, &paint, &next_numbers, last, change.updated);
        struct helpers_projection next = {};
        if (!publication_sites_update(sites, &paint, &next_numbers, last, change.updated, entries, &next,
                                      error))
            return false;
        if (PUBLICATION_SITES_MOVES)
            scene_sides_merge(&next.tables.sides, TAKE(&pending.moves));
        if (kept.some) {
            publication_sites_update_stacking_inputs(sites, &next, (struct slot_id_list){}, kept.value);
        } else if (!publication_sites_restack(sites, &paint, &next_numbers, &next,
                                              (struct slot_id_list_option){}, error)) {
            return false;
        }
        projection = next;
        numbers = next_numbers;
    } else {
        struct helpers_projection_node_numbers_pair built_projection = {};
        if (!publication_state_project(&self->view, &paint, &built_projection, error))
            return false;
        projection = built_projection.first;
        numbers = built_projection.second;
    }
#if EXACT_INVOKERS
    // A staged delta reads the held invocations. Rebuilding a dialog
    // can change the guard even if its button did not change.
    if (sites->back_guards && sites->modal_back && self->view.last.some
        && !u64_scene_invocation_slice_pair_map_equal(self->view.last.value.tables.sides.invocations,
                                                      projection.tables.sides.invocations))
        publication_sites_apply_back_guards(sites, paint_session, walk_number_slot, &numbers,
                                            projection.tables.sides.invocations,
                                            &projection.tables.sides.entries);
#endif
#if EXACT_HOST_APPKIT
    if (history)
        core_engine_core_engine_publish_history(self, &projection.tables, &numbers);
#endif
    if (sites->navigation) {
        struct reader_projection reader = state_session_reader(session);
        struct scene_sides *sides = &projection.tables.sides;
        struct slot_id_bool_option_slot_id_option_triple_list bars = {};
        EACH (e, sides->entries) {
            struct slot_id_option slot = node_numbers_resolve(&numbers, &reader, e->value.first.node);
            if (!slot.some)
                continue;
            struct chrome_slice_pair *bar = u64_chrome_slice_pair_map_get(sides->chrome, e->value.first.node);
            struct bool_option_slot_id_option_pair binding =
                publish_scroll_binding(&reader, bar ? &bar->first : nullptr);
            PUSH(&bars, ((struct slot_id_bool_option_slot_id_option_triple){slot.value, binding.first,
                                                                            binding.second}));
        }
        struct slot_id_set next_covered = {};
        EACH (e, sides->covered) {
            struct slot_id_option id = node_numbers_resolve(&numbers, &reader, (uint32_t)e->key);
            if (id.some)
                slot_id_set_add(&next_covered, id.value);
        }
        struct slot_id_list leaving = {};
        struct slot_id_list entering = {};
        struct slot_id_set *prior = &self->view.covered_headers;
        if (!slot_id_set_equal(*prior, next_covered)) {
            EACH (item, *prior)
                if (!slot_id_set_has(next_covered, *item))
                    PUSH(&leaving, *item);
            EACH (item, next_covered)
                if (!slot_id_set_has(*prior, *item))
                    PUSH(&entering, *item);
        }
        bool settled = false;
        struct core_verdict coverage_error = {};
        if (!state_session_set_navigation_coverage(session, leaving, entering, bars, &settled,
                                                   &coverage_error)) {
            struct builder message = {};
            put(&message, TEXT("navigation coverage: "));
            core_verdict_debug(&message, coverage_error);
            *error = built(&message);
            return false;
        }
        if (settled) {
            self->view.covered_headers = next_covered;
            if (retry) {
                *error = TEXT("navigation coverage did not settle");
                return false;
            }
            return core_engine_core_engine_walk_navigation(self, allowed, true, out, error);
        }
    }
    // Tables::extent is (0, 0) without debug assertions, so the table-work counts and the held
    // counts of this walk are all 0.
    if (!self->view.last.some && producer_based(&self->view.scene)
        && !producer_acknowledged_tables(&self->view.scene)) {
        struct scene_tables restored = snapshot_snapshot_tables(producer_snapshot(&self->view.scene));
        self->view.held.first = 0;
        producer_restore_acknowledged_tables(&self->view.scene, restored);
    }
    struct scene_tables tables = projection.tables;
    struct u32_list retired = submit_receiver_hold_text(&self->receiver, &tables, &numbers, session);
    self->view.held.second = 0;
    const struct scene_tables *base = self->view.last.some ? &self->view.last.value.tables : nullptr;
    struct scene_revision_option next = {};
    if (!producer_walk_projection(&self->view.scene, base, tables, &next, error))
        return false;
    bool has_held = false;
    struct dialogs held = {};
    if (!next.some) {
        if (self->view.last.some) {
            held = TAKE(&self->view.last.value.dialogs);
            has_held = true;
        }
        self->view.held.first = self->view.held.second;
#if EXACT_POSITIONS
        state_session_settle_positions(session);
#endif
    }
#if !EXACT_ANDROID
    core_engine_core_engine_attach_row_pairs(self, next.some ? &next.value : nullptr, &numbers);
#endif
    self->view.numbers = numbers;
    self->view.last = (struct helpers_projection_option){true, projection};
    next = core_engine_core_engine_with_dialog_commands(self, next);
    // Pending edits are relative to the last revision. If an edit is reverted before the next one, no later
    // row will undo its dialog facts. A dialog command can still send a revision, which settles the edits.
    if (!next.some && has_held && self->view.last.some)
        self->view.last.value.dialogs = held;
    if (!core_engine_core_engine_freeze_revision(self, next.some ? &next.value : nullptr, error))
        return false;
    submit_receiver_retire(&self->receiver, retired);
#if EXACT_HOST_APPKIT
    core_engine_core_engine_retire_swipe(self);
#endif
    *out = next;
    return true;
}
#endif

// The derived Debug text of a LayoutRefusalKey.
static struct slice layout_refusal_key_debug_text(enum layout_refusal_key key) {
    switch (key) {
    case LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT:
        return TEXT("GridTrackLimit");
    case LAYOUT_REFUSAL_KEY_WRITING_MODE:
        return TEXT("WritingMode");
    case LAYOUT_REFUSAL_KEY_UNLINKED_FLEX:
        return TEXT("UnlinkedFlex");
    case LAYOUT_REFUSAL_KEY_UNLINKED_GRID:
        return TEXT("UnlinkedGrid");
    case LAYOUT_REFUSAL_KEY_UNLINKED_INLINE:
        return TEXT("UnlinkedInline");
    case LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS:
        return TEXT("UnlinkedColumns");
    case LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER:
        return TEXT("UnlinkedSolver");
    case LAYOUT_REFUSAL_KEY_SPACE:
        return TEXT("Space");
    case LAYOUT_REFUSAL_KEY_FRAGMENTATION:
        return TEXT("Fragmentation");
    case LAYOUT_REFUSAL_KEY_LENGTH:
        return TEXT("Length");
    case LAYOUT_REFUSAL_KEY_LEAF:
        return TEXT("Leaf");
    case LAYOUT_REFUSAL_KEY_NODE:
        return TEXT("Node");
    case LAYOUT_REFUSAL_KEY_FONT_RANGE:
        return TEXT("FontRange");
    case LAYOUT_REFUSAL_KEY_REVERSE_SCROLL:
        return TEXT("ReverseScroll");
#if EXACT_LAYOUT_DIAGNOSTICS
    case LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS:
        return TEXT("UnstableInsets");
#endif
    }
    UNREACHABLE("layout refusal key");
}

// The derived Debug text of a CoreFault.
static struct slice core_fault_debug_text(struct core_fault fault) {
    switch (fault.kind) {
    case CORE_FAULT_DIV_BY_ZERO:
        return TEXT("DivByZero");
    case CORE_FAULT_CYCLE_DETECTED:
        return TEXT("CycleDetected");
    case CORE_FAULT_INVALID_PHASE:
        return TEXT("InvalidPhase");
    case CORE_FAULT_STEP_BUDGET_EXCEEDED:
        return TEXT("StepBudgetExceeded");
    case CORE_FAULT_DEPTH_BUDGET_EXCEEDED:
        return TEXT("DepthBudgetExceeded");
    case CORE_FAULT_TYPE_MISMATCH:
        return TEXT("TypeMismatch");
    case CORE_FAULT_OUT_OF_BOUNDS:
        return TEXT("OutOfBounds");
    case CORE_FAULT_ALLOCATION_REFUSED:
        return TEXT("AllocationRefused");
    case CORE_FAULT_RESOURCE_EXHAUSTED:
        return TEXT("ResourceExhausted");
    case CORE_FAULT_INVALID_PLAN:
        return TEXT("InvalidPlan");
    case CORE_FAULT_MALFORMED_RECORD:
        return TEXT("MalformedRecord");
    case CORE_FAULT_MALFORMED_STYLE:
        return TEXT("MalformedStyle");
    case CORE_FAULT_INTEGER_OVERFLOW:
        return TEXT("IntegerOverflow");
    case CORE_FAULT_STALE_SLOT:
        return TEXT("StaleSlot");
    case CORE_FAULT_STALE_BASE:
        return TEXT("StaleBase");
    case CORE_FAULT_BUDGET_EXCEEDED:
        return TEXT("BudgetExceeded");
    case CORE_FAULT_STALE_SCOPE:
        return TEXT("StaleScope");
    case CORE_FAULT_SENDS_WAITING:
        return TEXT("SendsWaiting");
    case CORE_FAULT_LAYOUT_REFUSED:
        return format("LayoutRefused({})", layout_refusal_key_debug_text(fault.layout_refused));
    }
    UNREACHABLE("core fault");
}

// publish.rs:514-554
bool core_engine_core_engine_freeze_revision(struct core_engine_core_engine *self,
                                             const struct scene_revision *next, struct slice *error) {
    publication_state_forget_frames(&self->view);
    if (!self->session.some)
        UNREACHABLE("a booted session");
    struct state_session *session = &self->session.value;
    struct u64_option revision = {};
    if (next)
        revision = (struct u64_option){true, next->header.revision};
    struct core_fault fault = {};
    if (!state_session_taken(session, &self->view.status, revision, &fault)) {
        *error = format("freeze published core epoch: {}", core_fault_debug_text(fault));
        return false;
    }
    covered_covered_forget(&self->view.covered);
#if EXACT_POSITIONS
    if (next && next->nodes.count)
#if EXACT_NATIVE
        state_session_mount_positions(session, producer_snapshot(&self->view.scene));
#else
        state_session_mount_positions(session, publisher_snapshot(&self->view.scene));
#endif
#endif
    if (next) {
        state_session_release_records(session);
        core_engine_core_engine_retire_image_sizes(self, next);
    }
#if EXACT_MOTION_RESULTS
    if (next)
        core_engine_core_engine_note_motions(self, next);
#endif
    core_engine_core_engine_resolve_host_commands(self);
    if (next) {
        struct acknowledgement ack =
            acknowledgement_new(next->header.session, next->header.revision, next->header.generation);
        struct host_command_list cmds = TAKE(&self->window.resolved_host_commands);
        if (cmds.count)
            self->window.in_flight_host_commands =
                (struct acknowledgement_host_command_list_pair_option){true, {ack, cmds}};
    }
    return true;
}

// publish.rs:680-706
void publication_sites_update_stacking_inputs(struct publication_sites *self,
                                              struct helpers_projection *projection,
                                              struct slot_id_list removed,
                                              struct slot_id_stacking_inputs_pair_list created) {
    if (!removed.count && !created.count)
        return;
    if (!projection->stacking_inputs && created.count)
        projection->stacking_inputs = BOX(scene_stacking_retained_slot_id_new(self->stacking_written));
    if (!projection->stacking_inputs)
        return;
    OWN(&projection->stacking_inputs, scene_stacking_retained_slot_id_clone(projection->stacking_inputs));
    struct scene_stacking_retained_slot_id *map = projection->stacking_inputs;
    EACH (id, removed)
        scene_stacking_retained_slot_id_remove(map, *id);
    EACH (pair, created)
        scene_stacking_retained_slot_id_insert(map, pair->first, pair->second);
    if (scene_stacking_retained_slot_id_is_empty(map))
        projection->stacking_inputs = nullptr;
}

#if EXACT_NATIVE
static void add_entries_compared(void *context, struct table_counters *c) {
    c->entries_compared += *(uint64_t *)context;
}

// publish.rs:713-746
// A new stacking context can change ranks outside the edited subtree. Recompute ranks from the
// staged projection in tree order. Its host records and side tables already reflect the pending
// delta. With `removed`, the retained inputs of every other node stand.
bool publication_sites_restack(struct publication_sites *self, const struct core_plan_paint_reader *core,
                               const struct node_numbers *numbers, struct helpers_projection *next,
                               struct slot_id_list_option removed, struct slice *error) {
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    struct stacking order = stacking_with_capacity(next->tables.items.count);
    struct slot_id_stacking_inputs_pair_list fresh = {};
    if (!removed.some)
        next->stacking_inputs = nullptr;
    const struct scene_stacking_retained_slot_id *retained = next->stacking_inputs;
    EACH (item, next->tables.items) {
        struct slot_id_option id = node_numbers_id(numbers, item->node.node);
        if (!id.some) {
            *error = TEXT("missing stacking node");
            return false;
        }
        struct stacking_inputs_option held = {};
        if (retained)
            held = scene_stacking_retained_slot_id_get(retained, id.value);
        if (held.some) {
            stacking_visit(&order, held.value);
            continue;
        }
        struct text_node_option row = reader_projection_get(&reader, id.value);
        if (!row.some) {
            *error = TEXT("missing stacking row");
            return false;
        }
        struct scene_kind_sites_site_pair_option mounted =
            publication_sites_site(self, core_plan_paint_reader_deref(core), id.value);
        if (!mounted.some) {
            *error = TEXT("missing mounted site");
            return false;
        }
        enum scene_kind kind = mounted.value.first;
        struct sites_site site = mounted.value.second;
        struct stacking_inputs inputs = publication_sites_stacking_inputs(core, &row.value, kind, site);
        if (stacking_can_change(self->plan, site))
            PUSH(&fresh, {id.value, inputs});
        stacking_visit(&order, inputs);
    }
    uint64_t compared = stacking_publish(order, &next->tables);
    const struct table_work_table_work *work = core_session_table_work(core_plan_paint_reader_deref(core));
    table_work_table_work_count(work, add_entries_compared, &compared);
    publication_sites_update_stacking_inputs(self, next,
                                             removed.some ? removed.value : (struct slot_id_list){}, fresh);
    return true;
}
#endif
