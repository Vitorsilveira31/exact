// layout/api/src/job/runs.rs
#include "../layout.h"

// A layout that a parent asked of a child in a cold pass, with the layout of the box's content.
struct runs_content {
    bool some;
    struct fragment_id id;
    struct u64_option run;
};

// A layout of the box's content that the pass found, with its run.
struct runs_again {
    bool some;
    struct fragment_id id;
    uint64_t run;
};

static int runs_by_fragment(const void *a, const void *b) {
    uint32_t x = ((const struct fragment_id *)a)->value, y = ((const struct fragment_id *)b)->value;
    return (x > y) - (x < y);
}

MAP(runs_noted_map, struct fragment_id, uint64_t, runs_by_fragment);
MAP(runs_below_map, struct node_key, uint64_t, node_key_order);

// The index in a pass's list of the run `run`, which counts on from `base`; false before the pass.
static bool runs_at(uint64_t base, uint64_t run, uint64_t *at) {
    if (run <= base)
        return false;
    *at = run - (base + 1);
    return true;
}

static bool observed_covers(const struct observed_node *observed, struct fragment_id id) {
    return observed && observed_node_covers(observed, id);
}

// runs.rs:16-19
struct u64_option runs_shared_with(struct runs_shared self, uint64_t run) {
    uint64_t at;
    if (!runs_at(self.first, run, &at) || at >= self.second.count)
        return (struct u64_option){};
    uint64_t value = self.second.at[at];
    return value != 0 ? (struct u64_option){true, value} : (struct u64_option){};
}

// runs.rs:28-37
struct constraint_space cold_obs_content_space(const struct cold_obs *self,
                                               const struct fragment_arena *arena) {
    const struct fragment *fragment = fragment_arena_get(arena, self->fragment);
    struct constraint_space space = fragment_arena_space(arena, fragment->key.first);
    space.fixed.at[1] = (struct layout_unit_definite_pair_option){};
    space.available.at[1] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    if (self->parent_solver == SOLVER_GRID)
        space.percent_basis.at[1] = (struct layout_unit_option){};
    return space;
}

// runs.rs:43-51
struct fragment_id_option asking_simple_tree_content_layout(const struct asking_simple_tree *self,
                                                            const struct cold_obs *rec) {
    struct node_info info = simple_tree_node_info(self->tree, rec->child);
    const struct fragment_arena *arena = &self->state->arena;
    const struct node_cache *cache =
        layout_pages_pages_node_cache_get(&self->state->caches, node_key_slot(rec->child));
    if (!cache)
        return (struct fragment_id_option){};
    struct constraint_space content = cold_obs_content_space(rec, arena);
    struct space_id asked = fragment_arena_intern_space_for(arena, &content, info.deps, info.hints);
    struct fragment_id_height_proof_pair_option layout = node_cache_lookup(
        cache, rec->child_solver, CACHE_KIND_LAYOUT, (struct space_id_epoch_pair){asked, info.epoch});
    fragment_arena_release_space(arena, asked);
    return layout.some ? (struct fragment_id_option){true, layout.value.first}
                       : (struct fragment_id_option){};
}

// runs.rs:57-147
struct u64_list_fragment_id_fragment_id_pair_set_pair asking_simple_tree_shared_runs(
    const struct asking_simple_tree *self, struct cold_obs_list records, uint64_t base,
    struct u64_u64_pair_option own, struct fragment_id_u64_pair_list measured) {
    struct job_state *state = self->state;
    struct simple_tree *tree = self->tree;
    struct layout_tree tree_layout = simple_tree_as_layout_tree(tree);
    struct u64_list shared = {};
    for (uint64_t i = 0; i < state->pass_serial - base; i++)
        PUSH(&shared, 0);
    uint64_t own_at;
    if (own.some && runs_at(base, own.value.first, &own_at))
        shared.at[own_at] = own.value.second;
    // A run is 0 where the parent found the layout again that an earlier run had made.
    struct runs_noted_map noted = {};
    EACH (m, measured) {
        bool fresh;
        uint64_t *known = runs_noted_map_entry(&noted, m->first, &fresh);
        *known = fresh || m->second > *known ? m->second : *known;
    }
    // The serial of each box below one that shares its runs in this pass.
    struct runs_below_map below = {};
    struct u64_set shares = {};
    struct fragment_id_fragment_id_pair_set joined = {};
    // A box's answer is recorded after what it asked.
    EACH_BACK (rec, records) {
        const struct observed_node *observed =
            layout_pages_pages_node_cache_observation(&state->caches, rec->child);
        // Of a box without children, no record below it holds what was asked.
        struct runs_content content = {};
        if (rec->measure_unconstrained_block && simple_tree_children(tree, rec->child).count != 0) {
            struct fragment_id_option layout = asking_simple_tree_content_layout(self, rec);
            if (layout.some) {
                uint64_t *run = runs_noted_map_get(noted, layout.value);
                content = (struct runs_content){
                    true, layout.value, run ? (struct u64_option){true, *run} : (struct u64_option){}};
            }
        }
        if (!rec->child_run.some) {
            // A box that did not run keeps the records it has.
            if (content.some && observed_covers(observed, content.id)
                && observed_covers(observed, rec->fragment))
                fragment_id_fragment_id_pair_set_add(
                    &joined, (struct fragment_id_fragment_id_pair){content.id, rec->fragment});
            continue;
        }
        uint64_t run;
        if (!runs_at(base, rec->child_run.value, &run))
            continue;
        struct u64_option joins = {};
        uint64_t parent_at;
        if (runs_at(base, rec->parent_run, &parent_at))
            joins = (struct u64_option){true, shared.at[parent_at]};
        // A caller that shares nothing holds only what stands.
        bool stands = observed && observed->standing != 0;
        bool asked = !(joins.some && joins.value == 0) || stands;
        struct runs_again again = {};
        if (content.some) {
            struct u64_option found = content.run;
            if (found.some && found.value == 0)
                found = job_state_saved_by(state, &tree_layout, rec->child, content.id);
            if (!found.some && observed_covers(observed, content.id))
                found = (struct u64_option){true, observed->run_serial};
            if (found.some)
                again = (struct runs_again){true, content.id, found.value};
        }
        if (!asked && !again.some)
            continue;
        joins = joins.some && joins.value == 0 ? (struct u64_option){} : joins;
        struct observe_caller caller = {
            .node = rec->parent,
            .solver = rec->parent_solver,
            .epoch = simple_tree_epoch(tree, rec->parent),
            .run = joins.some ? joins.value : rec->parent_run,
            .joined = joins.some,
            .earlier = joins.some && joins.value <= state->txn.run_before,
            .measuring = false,
        };
        struct u64_option joined_serial = job_state_joins(state, rec->child, caller);
        if (joined_serial.some && asked)
            shared.at[run] = joined_serial.value;
        // A box above shares its runs of this pass, and each asked this one.
        if (again.some || (u64_set_has(shares, caller.run) && joins.some)) {
            // The records of an earlier run keep its serial.
            struct u64_option earlier = {};
            uint64_t again_at;
            if (again.some && !runs_at(base, again.run, &again_at))
                earlier = (struct u64_option){true, again.run};
            uint64_t own_serial =
                shared.at[run] == 0 ? (earlier.some ? earlier.value : rec->child_run.value) : shared.at[run];
            bool fresh;
            uint64_t *serial_slot = runs_below_map_entry(&below, rec->child, &fresh);
            if (fresh)
                *serial_slot = own_serial;
            uint64_t serial = *serial_slot;
            shared.at[run] = serial;
            u64_set_add(&shares, serial);
            if (again.some && (!earlier.some || earlier.value == serial)) {
                uint64_t first_at;
                if (runs_at(base, again.run, &first_at))
                    shared.at[first_at] = serial;
                fragment_id_fragment_id_pair_set_add(
                    &joined, (struct fragment_id_fragment_id_pair){again.id, rec->fragment});
            }
        }
    }
    return (struct u64_list_fragment_id_fragment_id_pair_set_pair){.first = shared, .second = joined};
}
