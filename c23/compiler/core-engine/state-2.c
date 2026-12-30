// engine/core-engine/src/state.rs
#include "core-engine.h"

#if EXACT_NATIVE
// The fields not set here start at their Rust defaults, which are all zero in this program.
// state.rs:589-633
struct publication_state publication_state_new(struct producer scene, uint32_t generation,
                                               struct publication_sites sites, struct slice_size_map _used) {
    return (struct publication_state){
        .scene = scene,
        .generation = generation,
        .moves = terminal_motion_declared(_used),
        .fades = slice_size_map_has(_used, TEXT("style.opacity")),
        .sites = sites,
        .held = {0, 0},
    };
}
#else
// state.rs:589-633
struct publication_state publication_state_new(struct publisher scene, uint32_t generation,
                                               struct publication_sites sites, struct slice_size_map _used) {
    return (struct publication_state){
        .scene = scene,
        .generation = generation,
        .moves = terminal_motion_declared(_used),
        .fades = slice_size_map_has(_used, TEXT("style.opacity")),
        .sites = sites,
    };
}
#endif

// state.rs:635-640
void publication_state_forget_frames(struct publication_state *self) {
    self->frame_epoch = (struct u64_option){};
}

// state.rs:643-648
bool publication_state_delta_allowed(struct publication_state *self, bool allowed) {
    return allowed && !host_publication_recovering(&self->status);
}

// An entry of the modal route of a node: a modal group that is not full screen.
static bool owner_matches(const struct scene_entry *entry, uint32_t node) {
    return entry->node == node && entry->modal_group != 0
           && entry->presentation != SCENE_PRESENTATION_FULL_SCREEN;
}

// state.rs:652-677
struct u32_option publication_state_owner_modal_route(struct publication_state *self,
                                                      const struct snapshot_snapshot *scene, uint32_t node) {
    const struct u64_scene_entry_slice_pair_map *entries = &scene->sides.entries;
    if (!self->last.some) {
        // A design replacement can discard the index before the next publication.
        EACH (pair, *entries) {
            if (owner_matches(&pair->value.first, node))
                return (struct u32_option){true, pair->value.first.route};
        }
        return (struct u32_option){};
    }
    struct u64_u32_pair *published = u32_u64_u32_pair_map_get(self->last.value.keyed.nodes, node);
    if (!published)
        return (struct u32_option){};
    // Several nodes can declare the same key. Only one hosts the visit.
    struct scene_entry_slice_pair *pair = u64_scene_entry_slice_pair_map_get(*entries, published->first);
    if (!pair || !owner_matches(&pair->first, node))
        return (struct u32_option){};
    return (struct u32_option){true, pair->first.route};
}

// A modal entry: in a modal group, or a sheet.
static bool entry_modal(const struct scene_entry *e) {
    return e->modal_group != 0 || e->presentation == SCENE_PRESENTATION_SHEET;
}

// state.rs:679-694
bool publication_state_is_active_modal_slot(struct publication_state *self,
                                            const struct reader_projection *reader, struct slot_id slot) {
    struct u32_option node = node_numbers_held(&self->numbers, slot);
    if (node.some && self->last.some) {
        EACH (e, self->last.value.tables.sides.entries) {
            if (e->value.first.node == node.value && entry_modal(&e->value.first))
                return true;
        }
    }
    struct text_node_option row = reader_projection_get(reader, slot);
    if (!row.some)
        return false;
    struct slice_option key = {};
    struct core_fault fault = {};
    if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_NAVIGATION_KEY, &key, &fault)
        || !key.some)
        return false;
    uint64_t visit = 0;
    if (!slice_u64(key.value, &visit))
        return false;
    struct scene_entry_slice_pair *pair = u64_scene_entry_slice_pair_map_get(self->entries.rows, visit);
    return pair && entry_modal(&pair->first);
}

// A flag of a row that is set to true.
static bool flag_true(const struct properties_properties *props, uint16_t column) {
    struct bool_option flag = properties_properties_flag(props, column);
    return flag.some && flag.value;
}

// state.rs:696-704
bool publication_state_slot_disabled(struct publication_state *self, const struct reader_projection *reader,
                                     struct slot_id slot) {
    // SELECT carries CARRIED in this program, so the row is always read.
    (void)self;
    struct text_node_option row = reader_projection_get(reader, slot);
    return row.some && flag_true(&row.value.properties, GENERATED_PROP_ID_DISABLED);
}

// A row whose id or back action a back guard reads.
static bool publication_guard_row(const struct text_node *row) {
    return properties_properties_string(&row->properties, STRING_PROPERTY_ID).some
           || properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_BACK).some;
}

// A changed row that is navigation, or whose node is held as keyed.
static bool publication_keyed(const struct publication_state *self, const struct node_numbers *numbers,
                              const struct text_node *row) {
    if (helpers_navigates(row))
        return true;
    struct u32_option held = node_numbers_held(numbers, row->id);
    return held.some && self->last.some && helpers_keyed_holds(&self->last.value.keyed, held.value);
}

// Whether the pending change alters the structure of the scene.
static bool publication_structural(const struct publication_state *self, const struct node_numbers *numbers,
                                   const struct pending_change *c) {
    if (!(c->created.count == 0 && c->removed.count == 0 && c->parents.count == 0))
        return true;
    if (host_publication_routed(&self->status))
        return true;
    if (self->sites.back_guards && self->entries.rows.count) {
        EACH (row, c->updated) {
            if (publication_guard_row(row))
                return true;
        }
    }
    EACH (row, c->updated) {
        if (publication_keyed(self, numbers, row))
            return true;
    }
    return false;
}

// state.rs:707-783
struct pending_projection publication_state_pending_projection(struct publication_state *self,
                                                               const struct core_plan_paint_reader *core,
                                                               const struct node_numbers *numbers,
                                                               bool based) {
    // EDITS is true in this program, and SELECT carries every bit.
#if EXACT_NATIVE
    struct u16_option field = self->sites.moves;
#else
    struct u16_option field = {};
#endif
    struct pending_change_option change = {};
    if (based)
        change = core_session_pending_change_moving(core_plan_paint_reader_deref(core), field);
#if EXACT_NATIVE
    struct scene_sides moved = {};
    if (PUBLICATION_SITES_MOVES && change.some && self->last.some)
        moved = publication_sites_moves(&self->sites, core, &self->last.value, &change.value);
#endif
    // The last publication and the changed rows, when both exist.
    struct helpers_projection_ref_text_node_list_mut_pair_option zipped = {};
    if (self->last.some && change.some)
        zipped = (struct helpers_projection_ref_text_node_list_mut_pair_option){
            true, {&self->last.value, &change.value.updated}};
    publication_sites_add_concentric(&self->sites, core, numbers, zipped);
    if (zipped.some)
        publication_sites_add_accented(&self->sites, core, numbers, zipped.value.first, zipped.value.second);
    bool structural = change.some && publication_structural(self, numbers, &change.value);
    bool stand = false;
    struct slot_id_stacking_inputs_pair_list_option stacking = {};
    if (change.some && self->last.some && structural) {
        struct slot_id_stacking_inputs_pair_list_option checked = publication_sites_check_stacking_updates(
            &self->sites, core, nullptr, &self->last.value, change.value.updated);
        stand = checked.some;
        if (stand)
            stacking = publication_sites_structure_keeps_stacking(&self->sites, core, &self->last.value,
                                                                  &change.value, numbers);
    }
    return (struct pending_projection){
        .change = change,
        .structural = structural,
        .stand = stand,
        .stacking = stacking,
#if EXACT_NATIVE
        .moves = moved,
#endif
    };
}

// state.rs:821-833
void call_metrics_reset(struct call_metrics *self) {
#if CORE_ENGINE_APP_MODULES
    self->activated.count = 0;
    self->streams = (struct streams){};
#endif
#if EXACT_LIVE_STREAMS
    events_live_reset(&self->live);
#endif
#if CORE_ENGINE_NAMES_ISSUERS
    self->issuers.count = 0;
#endif
    self->refusals.count = 0;
    self->settled = 0;
}

// The walk of `back_control`: the nodes below the root in preorder, held on a stack.
struct back_control_walk {
    const struct reader_projection *reader;
    struct slot_id root;
    const struct scene_delta_text *name;
    struct slot_id_list stack;
};

static struct back_control_walk back_control_start(const struct reader_projection *reader,
                                                   struct slot_id root, const struct scene_delta_text *name) {
    struct back_control_walk walk = {reader, root, name, {}};
    PUSH(&walk.stack, root);
    return walk;
}

// The next control named `name`, with whether it is disabled. A nested key starts a separate
// scope, so its node and the nodes below it are not visited.
static bool back_control_next(struct back_control_walk *walk, struct slot_id *slot, bool *disabled) {
    struct slot_id *top;
    while ((top = POP(&walk->stack))) {
        struct slot_id id = *top;
        struct text_node_option row = reader_projection_get(walk->reader, id);
        if (!row.some)
            continue;
        const struct properties_properties *props = &row.value.properties;
        if ((!slot_id_equal(id, walk->root)
             && properties_properties_string(props, STRING_PROPERTY_NAVIGATION_KEY).some)
            || flag_true(props, GENERATED_PROP_ID_INERT))
            continue;
        struct scene_delta_text_option text = properties_properties_string(props, STRING_PROPERTY_ID);
        bool named = text.some && scene_delta_text_equal(&text.value, walk->name);
        struct child_order order = reader_projection_child_order(walk->reader, id);
        for (uint32_t i = child_order_len(&order); i-- > 0;) {
            struct slot_id_option child = child_order_get(&order, i);
            if (child.some)
                PUSH(&walk->stack, child.value);
        }
        if (named) {
            *slot = id;
            *disabled = flag_true(props, GENERATED_PROP_ID_DISABLED);
            return true;
        }
    }
    return false;
}

// state.rs:884-911
struct back_guard_option state_back_control_back_guard(
    const struct reader_projection *reader, struct slot_id root, const struct scene_delta_text *name,
    struct back_guard_option (*resolve)(void *context, struct slot_id, bool), void *context) {
    struct back_control_walk walk = back_control_start(reader, root, name);
    struct slot_id slot;
    bool disabled;
    while (back_control_next(&walk, &slot, &disabled)) {
        struct back_guard_option control = resolve(context, slot, disabled);
        if (control.some)
            return control;
    }
    return (struct back_guard_option){};
}

// state.rs:884-911
bool state_back_control_unit(const struct reader_projection *reader, struct slot_id root,
                             const struct scene_delta_text *name,
                             bool (*resolve)(void *context, struct slot_id, bool), void *context) {
    struct back_control_walk walk = back_control_start(reader, root, name);
    struct slot_id slot;
    bool disabled;
    while (back_control_next(&walk, &slot, &disabled)) {
        if (resolve(context, slot, disabled))
            return true;
    }
    return false;
}
