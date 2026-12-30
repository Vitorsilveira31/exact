// engine/core-plan/src/state/rows.rs
#include "../core-plan.h"

// rows.rs:123-125
struct rows_failure rows_failure_from_core_fault(struct core_fault f) {
    return (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = f};
}

// rows.rs:128-130
struct rows_failure rows_failure_from_trap(struct trap t) {
    return (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = t};
}

// rows.rs:181-183
// The placement is a view of the sites, so a boxed copy of it sees every later change.
struct core_plan_rows_placement *forest_sites_borrow(struct forest_sites *self) {
    return BOX(forest_sites_as_core_plan_rows_placement(self));
}

// rows.rs:187-195
struct slice_slice_pair_option rows_owner(struct slice path, struct slice address) {
    struct slice_slice_pair_option none = {};
    struct slice rest, len;
    if (!slice_strip_prefix(address, path, &rest) || !slice_strip_prefix(rest, TEXT(":"), &rest))
        return none;
    if (!slice_split_once(rest, TEXT(":"), &len, &rest))
        return none;
    bool digits = slice_is(len, "0") || (len.length && len.at[0] >= '1' && len.at[0] <= '9');
    uint32_t count;
    if (!digits || !slice_u32(len, &count) || count > rest.length)
        return none;
    struct slice tail = slice_from(rest, count);
    if (tail.length && tail.at[0] != '/')
        return none;
    return (struct slice_slice_pair_option){true, {slice_to(rest, count), tail}};
}

// rows.rs:246-248
const struct core_plan_rows_rows *rows(struct any kept) {
    return kept.at;
}

// rows.rs:249-251
struct core_plan_rows_rows *rows_mut(struct any kept) {
    return kept.at;
}

// rows.rs:289-296
bool rows_nest_keeps(const struct rows_nest *self, const struct plan *p, uint32_t region, bool needs_parent) {
    if (self->split && (u32_set_has(*self->split, region) || beside_in_row(p, region)))
        return false;
    return !needs_parent || rows_nest_keeps_window(self, region);
}

// rows.rs:298-300
struct size_option rows_nest_roots(const struct rows_nest *self) {
    if (!self->split)
        return (struct size_option){};
    return (struct size_option){true, LEAST};
}

// rows.rs:302-304
bool rows_nest_retain(struct rows_nest *self, struct slice arg1, size_t arg2) {
    (void)arg1;
    (void)arg2;
    return self->split != nullptr;
}

// rows.rs:306-308
bool rows_nest_beside(const struct rows_nest *self, uint32_t region) {
    return !rows_nest_keeps_window(self, region);
}

// rows.rs:310-314
bool rows_nest_keeps_window(const struct rows_nest *self, uint32_t region) {
    struct window_hook *hook = self->program->hook;
    if (!hook)
        return false;
    struct core_plan_rows_placement *placement = hook->borrow(hook->self);
    return placement->keeps_window(placement->self, region);
}

// rows.rs:316-318
bool rows_nest_tracks_owned(const struct rows_nest *self) {
    (void)self;
    return false;
}

// rows.rs:319-319
void rows_nest_entered_fill(const struct rows_nest *self) {
    (void)self;
}

// rows.rs:320-320
void rows_nest_panel_facts(struct rows_nest *self, struct any arg1) {
    (void)self;
    (void)arg1;
}

// rows.rs:321-323
bool rows_nest_collects_panel_facts(const struct rows_nest *self) {
    (void)self;
    return false;
}

// rows.rs:324-326
bool rows_nest_selects_panels(const struct rows_nest *self) {
    (void)self;
    return true;
}

// rows.rs:328-328
void rows_nest_begin(struct rows_nest *self) {
    (void)self;
}

// rows.rs:329-334
bool rows_nest_charge_outer(struct rows_nest *self, const struct plan *p, size_t bytes, struct trap *error) {
    struct window_hook *hook = self->program->hook;
    if (!hook)
        return true;
    struct core_plan_rows_placement *placement = hook->borrow(hook->self);
    return placement->charge_outer(placement->self, p, bytes, error);
}

// rows.rs:335-335
void rows_nest_release_outer(struct rows_nest *self, size_t arg1) {
    (void)self;
    (void)arg1;
}

// rows.rs:336-397
bool rows_nest_render(struct rows_nest *self, struct forest *forest, struct sole_site site,
                      const struct plan *p, struct core_eval_scope *scope,
                      struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live,
                      struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    struct window_hook *hook = self->program->hook;
    if (hook) {
        struct core_plan_rows_placement *placement = hook->borrow(hook->self);
        if (placement->keeps_window(placement->self, site.region)) {
            if (self->program->enclosing.count) {
                struct enclosing_list frames = enclosing_list_clone(self->program->enclosing);
                EXTEND(&frames, site.frames);
                site.frames = frames;
            }
            // The window registry charges mounted rows separately. A kept row's
            // cached charge stays valid when its window moves or edits alone.
            struct core_tree_node_plan_value_list_size_pair window = {};
            if (!placement->render(placement->self, forest, site, p, scope, writes, live, &window, error))
                return false;
            *out = (struct core_tree_node_plan_value_list_size_pair){window.first, 0};
            return true;
        }
    }
    // The nested region's reads are its own, not its occurrence's.
    struct size_set_option earlier = {};
    struct size_set *now = scope->reads ? scope->reads(scope->self) : nullptr;
    if (now)
        earlier = (struct size_set_option){true, TAKE(now)};
    struct u32_slice_instances_context_plan_value_u16_size_tuple at = {site.region, site.path, site.context,
                                                                       site.depth, site.charged};
    struct enclosing_list enclosing = rows_program_window_frames(self->program, site.frames);
    struct rows_program program = *self->program;
    program.enclosing = enclosing;
    struct core_tree_node_plan_value_list_core_plan_rows_rows_pair whole = {};
    bool ok = rows_program_whole(&program, p, at, scope, self->previous, self->writes, live, &whole, error);
    now = scope->reads ? scope->reads(scope->self) : nullptr;
    if (earlier.some && now)
        *now = earlier.value;
    if (!ok)
        return false;
    struct core_plan_rows_rows rows = whole.second;
    rows.before = site.before;
    size_t bytes = rows.bytes;
    if (self->split && !rows.width.some && rows.kept.count) {
        u32_set_add(self->split, site.region);
        struct size_set *reads = scope->reads ? scope->reads(scope->self) : nullptr;
        if (reads)
            core_plan_rows_rows_cells(&rows, nullptr, reads);
        *out = (struct core_tree_node_plan_value_list_size_pair){whole.first, bytes};
        return true;
    }
    PUSH(&self->found, ((struct nested){.node = site.node, .frames = site.frames, .rows = rows}));
    *out = (struct core_tree_node_plan_value_list_size_pair){whole.first, bytes};
    return true;
}

// Gives the scope fresh reads and returns the reads that stood before, when the scope records them.
static struct size_set_option reading_begin(struct core_eval_scope *scope, struct size_set empty) {
    struct size_set *now = scope->reads ? scope->reads(scope->self) : nullptr;
    if (!now)
        return (struct size_set_option){};
    return (struct size_set_option){true, REPLACE(now, empty)};
}

// rows.rs:402-407
bool rows_reading_occurrences(struct core_eval_scope *scope,
                              bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out,
                                        struct trap *error),
                              void *context, struct occurrences_size_set_pair *out, struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, (struct size_set){});
    struct occurrences value = {};
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct occurrences_size_set_pair){value, mine};
    return true;
}

// rows.rs:402-407
bool rows_reading_tabs_tree(struct core_eval_scope *scope,
                            bool (*f)(void *context, struct core_eval_scope *, struct tabs_tree *out,
                                      struct trap *error),
                            void *context, struct tabs_tree_size_set_pair *out, struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, (struct size_set){});
    struct tabs_tree value = {};
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct tabs_tree_size_set_pair){value, mine};
    return true;
}

// rows.rs:409-418
bool rows_reading_with_bool(struct core_eval_scope *scope, struct size_set empty,
                            bool (*f)(void *context, struct core_eval_scope *, bool *out, struct trap *error),
                            void *context, struct bool_size_set_pair *out, struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, empty);
    bool value = false;
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct bool_size_set_pair){value, mine};
    return true;
}

// rows.rs:409-418
bool rows_reading_with_occurrences(struct core_eval_scope *scope, struct size_set empty,
                                   bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out,
                                             struct trap *error),
                                   void *context, struct occurrences_size_set_pair *out, struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, empty);
    struct occurrences value = {};
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct occurrences_size_set_pair){value, mine};
    return true;
}

// rows.rs:409-418
bool rows_reading_with_plan_value_option(struct core_eval_scope *scope, struct size_set empty,
                                         bool (*f)(void *context, struct core_eval_scope *,
                                                   struct plan_value_option *out, struct trap *error),
                                         void *context, struct plan_value_option_size_set_pair *out,
                                         struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, empty);
    struct plan_value_option value = {};
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct plan_value_option_size_set_pair){value, mine};
    return true;
}

// rows.rs:409-418
bool rows_reading_with_size_option(struct core_eval_scope *scope, struct size_set empty,
                                   bool (*f)(void *context, struct core_eval_scope *, struct size_option *out,
                                             struct trap *error),
                                   void *context, struct size_option_size_set_pair *out, struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, empty);
    struct size_option value = {};
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct size_option_size_set_pair){value, mine};
    return true;
}

// rows.rs:409-418
bool rows_reading_with_tabs_tree(struct core_eval_scope *scope, struct size_set empty,
                                 bool (*f)(void *context, struct core_eval_scope *, struct tabs_tree *out,
                                           struct trap *error),
                                 void *context, struct tabs_tree_size_set_pair *out, struct trap *error) {
    struct size_set_option earlier = reading_begin(scope, empty);
    struct tabs_tree value = {};
    bool ok = f(context, scope, &value, error);
    struct size_set mine = core_regions_finish_reads(scope, earlier);
    if (!ok)
        return false;
    *out = (struct tabs_tree_size_set_pair){value, mine};
    return true;
}

// rows.rs:421-423
struct forest *rows_program_forest(const struct rows_program *self) {
    struct forest *forest = nullptr;
    struct trap error = {};
    if (!tabs_forest(cells_authored(self->program), &forest, &error))
        return nullptr;
    return forest;
}

// rows.rs:425-444
struct rows_program rows_program_new(struct state_state *state, struct kept_links links, struct any program,
                                     bool positions,
                                     bool (*publish)(void *context, struct properties_field,
                                                     struct core_turn *, struct slot_id,
                                                     const struct plan_value *, struct core_fault *error),
                                     void *context) {
    return (struct rows_program){
        .links = links,
        .program = program,
        .bodies = &state->bodies,
        .positions = positions,
        .publish = publish,
        .publish_context = context,
        .literals = state_state_row_literals(state).call,
    };
}

// rows.rs:446-450
struct enclosing_list rows_program_window_frames(const struct rows_program *self,
                                                 struct enclosing_list frames) {
    if (!self->hook)
        return (struct enclosing_list){};
    struct enclosing_list out = enclosing_list_clone(self->enclosing);
    EXTEND(&out, enclosing_list_clone(frames));
    return out;
}

static bool rows_placed_key(void *context, struct slice key, struct slot_id id) {
    struct core_plan_rows_placement *placement = context;
    return placement->placed(placement->self, key, id);
}

// rows.rs:452-478
bool rows_program_place(const struct rows_program *self, struct core_turn *turn, struct slot_id parent,
                        struct tree_placed_plan_value_list edits,
                        const struct instances_instances_plan_value *previous,
                        struct instances_instances_plan_value *live, struct slot_id_list replaced,
                        struct slot_id_list *out, struct core_fault *error) {
    struct core_plan_rows_placement *placement = self->hook ? self->hook->borrow(self->hook->self) : nullptr;
    if (placement)
        placement->replaced(placement->self, replaced);
    return tree_place_prepared(turn, parent, edits, previous, live, plan_value_text, links_held,
                               self->publish, self->publish_context, placement ? rows_placed_key : nullptr,
                               placement, self->literals, out, error);
}

// rows.rs:482-513
bool rows_program_render(const struct rows_program *self, const struct plan *p,
                         const struct core_plan_rows_rows *rows, struct core_eval_scope *scope,
                         const struct instances_instances_plan_value *previous,
                         struct slice_u32_plan_value_map_map writes,
                         struct instances_instances_plan_value *live, const struct template_keyed *keyed,
                         size_t index, size_t charged, struct rendered_nested_list_pair *out,
                         struct trap *error) {
    struct template_occurrence row = {
        .plan = p,
        .at = {rows->region, rows->path, &rows->context},
        .depth = rows->depth,
        .previous = previous,
        .writes = writes,
        .keyed = keyed,
        .index = index,
        .charged = charged,
    };
    struct rows_nest nest = {.program = self, .previous = previous, .writes = writes};
    struct sole sole_view = rows_nest_as_sole(&nest);
    struct rendered one = {};
    if (!self->links.occurrence(self->program, &row, scope, live, &sole_view, &one, error))
        return false;
    *out = (struct rendered_nested_list_pair){one, nest.found};
    return true;
}

struct rows_occurrences_call {
    const struct rows_program *self;
    const struct plan *p;
    uint32_t region;
    struct template_kept *kept;
};

static bool rows_occurrences_run(void *context, struct core_eval_scope *scope, struct occurrences *out,
                                 struct trap *error) {
    struct rows_occurrences_call *call = context;
    return rows_program_occurrences(call->self, call->p, call->region, scope, call->kept, out, error);
}

// rows.rs:517-584
bool rows_program_whole(const struct rows_program *self, const struct plan *p,
                        struct u32_slice_instances_context_plan_value_u16_size_tuple at,
                        struct core_eval_scope *scope, const struct instances_instances_plan_value *previous,
                        struct slice_u32_plan_value_map_map writes,
                        struct instances_instances_plan_value *live,
                        struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *out,
                        struct trap *error) {
    uint32_t region = at.first;
    struct template_fresh fresh = {at.fifth};
    struct template_kept kept = template_fresh_as_template_kept(&fresh);
    struct rows_occurrences_call call = {self, p, region, &kept};
    struct occurrences_size_set_pair found = {};
    if (!rows_reading_occurrences(scope, rows_occurrences_run, &call, &found, error))
        return false;
    struct occurrences items = found.first;
    size_t charged = at.fifth;
    // Every key counts before the first row renders.
    EACH (entry, items.keyed)
        charged += entry->second.bytes;
    struct core_plan_rows_rows rows = core_plan_rows_rows_default();
    rows.region = region;
    rows.path = at.second;
    rows.context = at.third;
    rows.depth = at.fourth;
    rows.subject = found.second;
    rows.positions = self->positions;
    rows.limit = MAX_STRING;
    struct core_tree_node_plan_value_list nodes = {};
    // The node count every occurrence places, while they agree.
    bool widths_seen = false;
    struct size_option width = {};
    struct readers_edits readers = {};
    struct readers_edits inner = {};
    struct size_set *prev_reads = nullptr;
    EACH (entry, items.keyed) {
        size_t index = entry->first;
        const struct template_keyed *keyed = &entry->second;
        // The row counts its key itself.
        charged -= keyed->bytes;
        struct rendered_nested_list_pair rendered = {};
        if (!rows_program_render(self, p, &rows, scope, previous, writes, live, keyed, index, charged,
                                 &rendered, error))
            return false;
        charged += rendered.first.bytes;
        rows.bytes += rendered.first.bytes;
        size_t count = rendered.first.nodes.count;
        if (!widths_seen) {
            widths_seen = true;
            width = (struct size_option){true, count};
        } else if (!width.some || width.value != count) {
            width = (struct size_option){};
        }
        EXTEND(&nodes, rendered.first.nodes);
        struct slice identity = keyed->identity;
        readers_edits_change(&readers, identity, (struct size_set){}, rendered.first.reads);
        if (rendered.second.count)
            readers_edits_change(&inner, identity, (struct size_set){}, rows_nested_cells(rendered.second));
        struct size_set *reads = rows_share_reads(&prev_reads, rendered.first.reads);
        rows.duplicates |= slice_starts(identity, TEXT("d"));
        ordered_ordered_slice_size_insert(&rows.at, identity, index);
        PUSH(&rows.kept, ((struct rows_kept){
                             .identity = identity,
                             .key = keyed->key,
                             .item = keyed->item,
                             .first_else = rendered.first.first_else,
                             .reads = reads,
                             .key_bytes = keyed->bytes,
                             .own = keyed->own,
                             .bytes = rendered.first.bytes,
                             .nested = rendered.second,
                         }));
    }
    readers_edits_apply(readers, &rows.readers);
    readers_edits_apply(inner, &rows.inner);
    rows.width = width;
    *out = (struct core_tree_node_plan_value_list_core_plan_rows_rows_pair){nodes, rows};
    return true;
}

// rows.rs:587-593
struct size_set rows_nested_cells(struct nested_list nested) {
    struct size_set cells = {};
    EACH (n, nested) {
        core_plan_rows_rows_cells(&n->rows, nullptr, &cells);
    }
    return cells;
}
