// layout/api/src/job/cold/observations.rs
#include "../../layout.h"

static uint64_t shared_or(struct runs_shared shared, uint64_t run) {
    struct u64_option found = runs_shared_with(shared, run);
    return found.some ? found.value : run;
}

static uint32_t add_saturating(uint32_t a, uint32_t b) {
    return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

// observations.rs:5-85
uint64_t asking_simple_tree_drain_cold_observations(struct asking_simple_tree *self, struct job_work *work,
                                                    struct fragment_id_cache_kind_pair arg2,
                                                    struct u64_option joins) {
    struct fragment_id layout = arg2.first;
    enum cache_kind kind = arg2.second;
    // What these rest on is applied here, or needs no record.
    work->cold_obs.kept.count = 0;
    uint64_t serial = work->cold_obs.last_serial;
    if (serial == 0) {
        if (joins.some)
            return joins.value;
        if (kind == CACHE_KIND_LAYOUT) {
            uint64_t next = self->state->pass_serial + 1;
            self->state->pass_serial = next ? next : 1;
            return self->state->pass_serial;
        }
        return 0;
    }
    work->cold_obs.last_serial = 0;
    struct cold_obs_list records = TAKE(&work->cold_obs.records);
    uint64_t base = self->state->pass_serial;
    self->state->pass_serial = work->cold_obs.pass_serial;
    // The records of a pass that waits join nothing, so a resize looks for nothing to join.
    bool waits = self->state->deferred.collecting.some;
    struct fragment_id_u64_pair_list measured = TAKE(&work->cold_obs.measured);
    bool any_measured = work->cold_obs.any_measured && !waits;
    struct runs_shared shared = {base};
    if (joins.some || (self->state->any_standing && !waits) || any_measured) {
        struct u64_u64_pair_option own = {};
        if (joins.some)
            own = (struct u64_u64_pair_option){true, {serial, joins.value}};
        struct u64_list_fragment_id_fragment_id_pair_set_pair found =
            asking_simple_tree_shared_runs(self, records, base, own, measured);
        shared.second = found.first;
        shared.third = found.second;
    }
    // A list of small capacity keeps its contents for the next pass, as the Rust does.
    if (measured.room <= 32)
        work->cold_obs.measured = measured;
    work->cold_obs.drained_questions = add_saturating(work->cold_obs.drained_questions, records.count);
    if (self->state->deferred.collecting.some) {
        asking_simple_tree_keep_records(self, self->state->deferred.collecting.value,
                                        (struct fragment_id_u64_pair){layout, serial}, base, records);
    } else {
        asking_simple_tree_apply_records(self, records, shared);
    }
    struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list bookmarks =
        TAKE(&work->cold_obs.bookmarks);
    EACH (b, bookmarks)
        bookmarks_keep(&self->state->bookmarks, &self->state->arena, b->first, b->second,
                       shared_or(shared, b->third), b->fourth);
    return shared_or(shared, serial);
}

// observations.rs:89-94
bool asking_simple_tree_leaves_gaps(const struct asking_simple_tree *self, struct node_key node) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state->caches, node);
    return obs && observed_node_gaps(obs);
}

// observations.rs:97-244
void asking_simple_tree_apply_records(struct asking_simple_tree *self, struct cold_obs_list records,
                                      struct runs_shared shared) {
    struct node_key_list gaps = {};
    // The epoch of a parent is read once for each run of records that share it.
    struct node_key_epoch_pair_option last_parent = {};
    EACH (rec, records) {
        struct node_info info = simple_tree_node_info(self->tree, rec->child);
        if (!last_parent.some || !node_key_equal(last_parent.value.first, rec->parent))
            last_parent = (struct node_key_epoch_pair_option){
                true, {rec->parent, simple_tree_epoch(self->tree, rec->parent)}};
        struct epoch parent_epoch = last_parent.value.second;
        struct u64_option joins = runs_shared_with(shared, rec->parent_run);
        struct observe_caller caller = {
            .node = rec->parent,
            .solver = rec->parent_solver,
            .epoch = parent_epoch,
            .run = joins.some ? joins.value : rec->parent_run,
            .joined = joins.some,
            .earlier = joins.some && joins.value <= self->state->txn.run_before,
            .measuring = false,
        };
        struct observe_caller_option caller_opt = {true, caller};
        struct u64_option child_run = {};
        if (rec->child_run.some)
            child_run = (struct u64_option){true, shared_or(shared, rec->child_run.value)};
        struct space_id space_id = fragment_arena_get(&self->state->arena, rec->fragment)->key.first;

        // Intrinsic widths are read before the layouts below are stored.
        bool has_intrinsic = rec->intrinsic_sizes.some;
        struct intrinsic_input intrinsic = {};
        if (has_intrinsic) {
            struct constraint_space space = fragment_arena_space(&self->state->arena, space_id);
            struct intrinsic_input raw = {
                .writing = info.style->writing,
                .env = space.env,
                // A grid asks before its columns have a width.
                .percent_basis = rec->parent_solver == SOLVER_GRID ? (struct layout_unit_option_x2){}
                                                                   : space.percent_basis,
                .orthogonal_flow = space.orthogonal_flow,
                .epoch = info.epoch,
                .max_content_only = rec->max_content_only,
            };
            intrinsic = intrinsic_input_normalize_for(&raw, rec->child_solver, info.deps, info.hints,
                                                      info.style, info.has_leaf);
        }

        bool measures = rec->measure_unconstrained_block;
        struct space_id ms_id = {};
        struct fragment_id_option ms_layout = {};
        if (measures) {
            struct constraint_space space = cold_obs_content_space(rec, &self->state->arena);
            bool is_leaf = info.children.count == 0;
            bool in_grid = rec->parent_solver == SOLVER_GRID;
            space.ignore_own_size.at[1] |= is_leaf && !in_grid;
            ms_id = fragment_arena_intern_space_for(&self->state->arena, &space, info.deps, info.hints);
            if (is_leaf && !rec->content_kept) {
                ms_layout = (struct fragment_id_option){true, rec->fragment};
            } else {
                bool kept = is_leaf || shared.third.count != 0;
                if (kept)
                    ms_layout = asking_simple_tree_content_layout(self, rec);
                if (ms_layout.some) {
                    // The layouts stored below would push it out.
                    struct node_cache *cache = layout_pages_pages_node_cache_cache_for(
                        &self->state->caches, &self->state->arena, rec->child);
                    node_cache_store(cache, rec->child_solver, CACHE_KIND_LAYOUT, ms_layout.value);
                }
                bool joined =
                    is_leaf
                    || fragment_id_fragment_id_pair_set_has(
                        shared.third, (struct fragment_id_fragment_id_pair){ms_layout.value, rec->fragment});
                if (ms_layout.some && !joined)
                    ms_layout = (struct fragment_id_option){};
            }
        }

        if (rec->child_run.some) {
            struct node_cache *cache = layout_pages_pages_node_cache_cache_for(
                &self->state->caches, &self->state->arena, rec->child);
            node_cache_store(cache, rec->child_solver, CACHE_KIND_LAYOUT, rec->fragment);
        }
        bool ineligible = rec->ineligible || (measures && !ms_layout.some);
        if (ineligible)
            PUSH(&gaps, rec->parent);
        struct epoch child_epoch = info.epoch;
        enum observe_reads reads = ineligible ? OBSERVE_READS_MORE : OBSERVE_READS_ANSWER;
        if (has_intrinsic) {
            bool limits = rec->allows && !ineligible;
            asking_simple_tree_record_observation_inner(
                self, caller_opt, rec->child, rec->child_solver,
                (struct cache_input){.kind = CACHE_INPUT_INTRINSIC, .intrinsic = intrinsic},
                (struct frame_answer){.kind = FRAME_ANSWER_INTRINSIC,
                                      .intrinsic = rec->intrinsic_sizes.value},
                (struct u64_option){}, limits ? OBSERVE_READS_LIMITS : reads);
        }
        if (measures) {
            asking_simple_tree_record_observation_inner(
                self, caller_opt, rec->child, rec->child_solver,
                (struct cache_input){.kind = CACHE_INPUT_BOX,
                                     .box = {CACHE_KIND_MEASURE, ms_id, child_epoch}},
                (struct frame_answer){.kind = FRAME_ANSWER_LAYOUT,
                                      .layout = ms_layout.some ? ms_layout.value : rec->fragment},
                (struct u64_option){}, reads);
            fragment_arena_release_space(&self->state->arena, ms_id);
        }
        asking_simple_tree_record_observation_inner(
            self, caller_opt, rec->child, rec->child_solver,
            (struct cache_input){.kind = CACHE_INPUT_BOX, .box = {CACHE_KIND_LAYOUT, space_id, child_epoch}},
            (struct frame_answer){.kind = FRAME_ANSWER_LAYOUT, .layout = rec->fragment}, child_run, reads);
        if (rec->intrinsic_sizes.some && simple_tree_children(self->tree, rec->child).count)
            asking_simple_tree_note_unrecorded_widths(self, rec->child);
    }
    // A box's own record follows those of its children.
    EACH (node, gaps) {
        struct observed_node *obs =
            layout_pages_pages_node_cache_observation_mut(&self->state->caches, *node);
        if (obs)
            observed_node_set_gaps(obs);
    }
}
