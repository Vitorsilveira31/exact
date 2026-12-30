// engine/core-plan/src/state.rs
#include "core-plan.h"

static bool failed_trap(struct rows_failure *error, struct trap trap) {
    *error = (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = trap};
    return false;
}

static bool failed_fault(struct rows_failure *error, struct core_fault fault) {
    *error = (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = fault};
    return false;
}

// The placement a window hook lends, as the `Sole` it extends: the same methods over the same self.
static struct sole placement_as_sole(const struct core_plan_rows_placement *placement) {
    return (struct sole){
        .self = placement->self,
        .keeps = placement->keeps,
        .beside = placement->beside,
        .roots = placement->roots,
        .tracks_owned = placement->tracks_owned,
        .row_style = placement->row_style,
        .entered_fill = placement->entered_fill,
        .keeps_window = placement->keeps_window,
        .begin = placement->begin,
        .charge_outer = placement->charge_outer,
        .release_outer = placement->release_outer,
        .outer_bytes = placement->outer_bytes,
        .retain = placement->retain,
        .panel_facts = placement->panel_facts,
        .collects_panel_facts = placement->collects_panel_facts,
        .window_facts = placement->window_facts,
        .selects_panels = placement->selects_panels,
        .render = placement->render,
    };
}

// state.rs:622-655
bool mounted_region_whole(
    const struct plan *p,
    bool (*render)(struct any, const struct plan *, struct core_eval_scope *,
                   const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map,
                   struct sole *,
                   struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                   struct trap *error),
    struct any source, const struct rows_program *program, struct u32_option keyed, struct image *image,
    const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map locals,
    struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple
        *out,
    struct trap *error) {
    if (program && keyed.some) {
        struct core_eval_scope scope = image_as_core_eval_scope(0, image);
        struct instances_instances_plan_value live = {};
        struct core_tree_node_plan_value_list_any_pair whole = {};
        if (!program->links.fns->whole(program, p, keyed.value, &scope, previous, locals, &live, &whole,
                                       error))
            return false;
        *out =
            (struct
             core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple){
                .first = whole.first,
                .second = live,
                .third = {true, {program->links, whole.second}},
            };
        return true;
    }
    struct core_plan_rows_placement *borrowed = nullptr;
    if (program && program->hook)
        borrowed = program->hook->borrow(program->hook->self);
    struct sole hook_sole = {};
    struct sole *hook = nullptr;
    if (borrowed) {
        hook_sole = placement_as_sole(borrowed);
        hook = &hook_sole;
    }
    struct core_eval_scope scope = image_as_core_eval_scope(0, image);
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair rendered = {};
    struct trap trap = {};
    bool ok = render(source, p, &scope, previous, locals, hook, &rendered, &trap);
    if (!ok && !hook && state_restarts(&scope))
        ok = render(source, p, &scope, previous, locals, hook, &rendered, &trap);
    if (!ok) {
        *error = trap;
        return false;
    }
    *out = (struct
            core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple){
        .first = rendered.first,
        .second = rendered.second,
    };
    return true;
}

static void count_rendered_rows(void *context, struct table_counters *count) {
    const struct core_tree_node_plan_value_list *nodes = context;
    count->rows_rendered += nodes->count;
}

// state.rs:658-727
bool mounted_region_render_whole(struct mounted_region *self, const struct plan *plan,
                                 const struct rows_program *program, struct image *image,
                                 struct slice_u32_plan_value_map_map writes, struct core_turn *turn,
                                 struct forest_sites *sites,
                                 bool (*publish)(void *context, struct properties_field, struct core_turn *,
                                                 struct slot_id, const struct plan_value *,
                                                 struct core_fault *error),
                                 void *context, struct region_change_size_pair *out,
                                 struct rows_failure *error) {
#if EXACT_POSITIONS
    core_turn_retire_positions(turn);
#endif
    struct u32_option keyed = {};
    if (program && self->rows.some)
        keyed = program->links.rows(program->program);
    struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple
        whole = {};
    struct trap trap = {};
    if (!mounted_region_whole(plan, self->render, mounted_region_program(self), program, keyed, image,
                              &self->live, writes, &whole, &trap))
        return failed_trap(error, trap);
    // rendered_fields counts bindings only in debug builds, so it adds nothing here.
    table_work_table_work_count(core_turn_table_work(turn), count_rendered_rows, &whole.first);
    struct core_fault fault = {};
    if (sites) {
        if (!forest_sites_place(sites, turn, self->position.parent, whole.first, &self->live, &whole.second,
                                image->siblings, &fault))
            return failed_fault(error, fault);
    } else if (!self->tree->reconcile(turn, self->position.parent, whole.first, &self->live, &whole.second,
                                      image->siblings, publish, context,
                                      state_state_row_literals(image->state).call, &fault)) {
        return failed_fault(error, fault);
    }
    struct kept_links_any_pair_option rows = whole.third;
    if (rows.some)
        rows.value.first.fns->placed(rows.value.second, turn, self->position.parent);
    struct siblings_plan_value *siblings = TAKE(&image->siblings);
    struct refreshed_plan_value_list refreshed = state_refreshes(turn, siblings);
    struct siblings_subscriptions_plan_value reads =
        siblings_subscriptions_plan_value_new(TAKE(&image->reads), siblings);
    out->first = (struct region_change){
        .kind = REGION_CHANGE_WHOLE,
        .whole = {reads, whole.second, refreshed, rows},
    };
    // The count of rendered nodes is kept only in test builds.
    out->second = 0;
    return true;
}

// state.rs:730-770
bool mounted_region_finish_windows(struct mounted_region *self, const struct plan *plan,
                                   struct rows_program base, struct image *image,
                                   struct slice_u32_plan_value_map_map writes, struct core_turn *turn,
                                   struct forest_sites sites, struct region_change_option *change, bool whole,
                                   struct forest_changes_size_pair *out, struct rows_failure *error) {
    struct slice_u32_plan_value_map_map asked = slice_u32_plan_value_map_map_clone(writes);
    size_t rendered = 0;
    struct core_eval_scope scope = image_as_core_eval_scope(0, image);
    for (;;) {
        struct ready ready = {};
        if (!forest_sites_ready(&sites, whole, plan, turn, &scope, change->some ? &change->value : nullptr,
                                &ready, error))
            return false;
        RETAIN(site, &ready.openings, !slice_u32_plan_value_map_map_has(asked, site->key));
        if (!ready.openings.count) {
            struct forest_changes changes = {};
            if (!forest_sites_stage_ready(sites, ready, turn, &changes, error))
                return false;
            out->first = changes;
            out->second = rendered;
            return true;
        }
        EACH (opening, ready.openings)
            slice_u32_plan_value_map_map_put(&asked, opening->key, opening->value);
        ready.openings.count = 0;
        forest_sites_preserve(&sites, ready);
        struct rows_program program = base;
        struct window_hook hook = forest_sites_as_window_hook(&sites);
        program.hook = &hook;
        struct region_change_size_pair render = {};
        if (!mounted_region_render_whole(self, plan, &program, image, asked, turn, &sites, program.publish,
                                         program.publish_context, &render, error))
            return false;
        *change = (struct region_change_option){true, render.first};
        rendered += render.second;
        whole = true;
    }
}

// state.rs:772-792
void mounted_region_install_region(struct mounted_region *self, struct region_change change) {
    switch (change.kind) {
    case REGION_CHANGE_UNREAD:
        instances_instances_plan_value_install_unread(&self->live, change.unread);
        return;
    case REGION_CHANGE_WHOLE:
        self->reads = change.whole.reads;
        self->live = change.whole.live;
        instances_instances_plan_value_install_refreshed(&self->live, change.whole.refreshed);
        self->rows = change.whole.rows;
        return;
    case REGION_CHANGE_ROWS:
        if (!self->rows.some)
            UNREACHABLE("kept region");
        self->rows.value.first.fns->install(self->rows.value.second, change.rows, &self->live, &self->reads);
        return;
    case REGION_CHANGE_WITH_WINDOWS:
        UNREACHABLE("outer region change");
    }
}

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
static struct slice_list next_around(struct slice_list_list *around, uint32_t *next) {
    return *next < around->count ? around->at[(*next)++] : (struct slice_list){};
}
#endif

// state.rs:844-960
void state_install(struct state_state *state, struct mounted_sites *sites, struct slice_list *journal,
                   struct state_prepared prepared) {
    state->settled_ms = state->now_ms;
    sites->names = prepared.names;
    EXTEND(journal, prepared.lines);
    struct prepared_effects none = {};
    struct prepared_effects *effects = prepared.effects ? prepared.effects : &none;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    uint32_t around_next = 0;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
    state->stopped_key = false;
#endif
    EACH (command, effects->commands) {
        struct slice name = command->first;
        struct plan_value_list args = command->second;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        if (plan_command_result(name).some) {
            struct slice_list around = next_around(&effects->around, &around_next);
#if EXACT_MOTION_RESULTS
            struct plan_value_option_plan_value_list_pair moved = reveals_moved(name, args);
            args = moved.second;
#endif
            uint32_t ticket = reveals_waiting_wait(&state->reveals, name, args, around);
            struct plan_value_list sent = {};
            PUSH(&sent, ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = ticket}));
#if EXACT_MOTION_RESULTS
            if (moved.first.some)
                PUSH(&sent, moved.first.value);
#endif
            struct slice_plan_value_list_pair entry = {name, sent};
            PUSH(&state->commands, entry);
            continue;
        }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
        if (slice_is(name, "stopPropagation")) {
            state->stopped_key = true;
            continue;
        }
#endif
        if (slice_in(name, "showModal", "close")) {
            struct slice_option id = args.count ? plan_value_as_str(args.at) : (struct slice_option){};
            if (id.some) {
                if (slice_is(name, "showModal")) {
                    modals_show(&state->modals, id.value);
                } else {
                    // A host that takes dialog commands reports the close itself.
                    bool keep = !state->dialog_host.some;
                    modals_close_from_action(&state->modals, id.value, keep);
                }
            }
        }
        struct slice_plan_value_list_pair entry = {name, args};
        PUSH(&state->commands, entry);
    }
    if (state->baked.count) {
        struct size_plan_value_map changes = prepared.candidate.changes;
        RETAIN(baked, &state->baked, !size_plan_value_map_has(changes, baked->value.cell));
    }
    bindings_candidate_plan_value_install(prepared.candidate, &state->graph);
    if (effects->timer_updates.count)
        timers_apply(&state->timers, effects->timer_updates);
    if (effects->instance_timers.some)
        state->instance_timers = effects->instance_timers.value;
    if (prepared.work.at) {
        if (!state->data)
            UNREACHABLE("prepared resource work");
        state->data->install(state->data->self, prepared.work, state->now_ms);
    }
    if (state->data)
        state->data->settled_failures(state->data->self);
    struct region_change_option region_reads = prepared.region_reads;
    if (region_reads.some && region_reads.value.kind == REGION_CHANGE_WITH_WINDOWS) {
        struct region_change_option_forest_changes_pair *pair = region_reads.value.with_windows.at;
        if (!state->region.some)
            UNREACHABLE("mounted windows");
        struct forest_payload *payload = state->region.value.program.at;
        forest_changes_install(pair->second, &payload->windows);
        region_reads = pair->first;
    }
    if (region_reads.some) {
        if (!state->region.some)
            UNREACHABLE("mounted region");
        mounted_region_install_region(&state->region.value, region_reads.value);
    }
    if (effects->live_times)
        state->live_times = effects->live_times;
}

// state.rs:979-995
struct image image_new(uint32_t select, struct state_state *state, struct size_plan_value_map changes) {
    (void)select;
    return (struct image){
        .turn = {},
        .context = instances_context_plan_value_default(),
        .state = state,
        .deriving = UINT32_MAX,
        .changes = changes,
    };
}

// state.rs:996-1002
bool image_read_cell(uint32_t select, struct image *self, size_t cell, size_t pc, struct plan_value *out,
                     struct trap *error) {
    (void)select;
    const struct plan_value *value = bindings_bindings_plan_value_unit_destination_read(
        &self->state->graph, cell, self->changes, &self->reads);
    if (!value) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
        return false;
    }
    *out = plan_value_clone(value);
    return true;
}

// state.rs:1005-1017
struct bindings_source_plan_value_list_size_plan_value_map_pair_option image_slot_changes(
    uint32_t select, const struct image *self) {
    (void)select;
    struct bindings_source_plan_value_list_size_plan_value_map_pair_option out = {};
    // A scroll can mount rows against a direct write before it settles.
    if (self->state->pending_direct_slots.count)
        return out;
    if (self->selecting) {
        out.some = true;
        out.value.first = self->state->graph.slots;
        out.value.second = self->changes;
    }
    return out;
}
