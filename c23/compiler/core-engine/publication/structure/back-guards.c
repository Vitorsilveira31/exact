// engine/core-engine/src/publication/structure/back_guards.rs
#include "../../core-engine.h"

static bool back_guards_entry_back_guarded(const struct reader_projection *reader,
                                           struct slot_id_option (*slot_of)(void *context, uint32_t),
                                           void *slot_of_context, const struct scene_entry *entry,
                                           bool (*guards)(void *context, struct slot_id, bool),
                                           void *guards_context, struct slot_id_bool_map *shared);

// The Back control being searched: its reader, its name and the guards of the entry.
struct back_guard_scope {
    const struct reader_projection *reader;
    const struct scene_delta_text *name;
    bool (*guards)(void *context, struct slot_id, bool);
    void *guards_context;
};

static bool back_guards_guarded(const struct back_guard_scope *scope, struct slot_id root) {
    return state_back_control_unit(scope->reader, root, scope->name, scope->guards, scope->guards_context);
}

static bool back_guards_inert(void *context, struct slot_id id) {
    const struct back_guard_scope *scope = context;
    struct text_node_option row = reader_projection_get(scope->reader, id);
    if (!row.some)
        return false;
    struct bool_option inert = properties_properties_flag(&row.value.properties, IDS_PROP_ID_INERT);
    return inert.some && inert.value;
}

// back_guards.rs:4-41
static bool back_guards_entry_back_guarded(const struct reader_projection *reader,
                                           struct slot_id_option (*slot_of)(void *context, uint32_t),
                                           void *slot_of_context, const struct scene_entry *entry,
                                           bool (*guards)(void *context, struct slot_id, bool),
                                           void *guards_context, struct slot_id_bool_map *shared) {
    if (entry->node == 0 || entry->outlet == 0)
        return false;
    struct slot_id_option node = slot_of(slot_of_context, entry->node);
    struct slot_id_option outlet = slot_of(slot_of_context, entry->outlet);
    if (!node.some || !outlet.some)
        return false;
    struct scene_delta_text_option name = {};
    struct text_node_option row = reader_projection_get(reader, outlet.value);
    if (row.some)
        name = properties_properties_string(&row.value.properties, STRING_PROPERTY_NAVIGATION_BACK);
    if (!name.some || name.value.value.length == 0)
        return false;
    struct back_guard_scope scope = {reader, &name.value, guards, guards_context};
    // Swiping a sheet can bypass Back entirely. Check the shared controls once
    // per outlet, after checking the visit's own controls.
    if (back_guards_guarded(&scope, node.value))
        return true;
    if (entry->modal_group == 0 || slot_id_equal(node.value, outlet.value))
        return false;
    bool fresh = false;
    bool *known = slot_id_bool_map_entry(shared, outlet.value, &fresh);
    if (fresh) {
        struct slot_id_option inert =
            reader_projection_ancestor(reader, outlet.value, back_guards_inert, &scope);
        *known = !inert.some && back_guards_guarded(&scope, outlet.value);
    }
    return *known;
}

// What the guards of one publication read: the sites, the core and the reader, and the
// invocations of the native modal controls.
struct back_intercept {
    struct publication_sites *sites;
    const struct core_session *core;
    const struct reader_projection *reader;
#if EXACT_NATIVE
    struct u64_scene_invocation_slice_pair_map invocations;
#endif
};

static bool back_guards_intercepts(const struct back_intercept *intercept, struct slot_id slot,
                                   bool allow_pop) {
    struct publication_sites *self = intercept->sites;
    struct scene_kind_sites_site_pair_option found = publication_sites_site(self, intercept->core, slot);
    if (found.some && found.value.second.press)
        return !self->uikit || !allow_pop || !sites_site_plain_back(&found.value.second, self->plan);
#if EXACT_NATIVE && EXACT_INVOKERS
    if (self->modal_back) {
        struct u32_option number = reader_projection_number(intercept->reader, slot);
        return number.some && native_modal_target(intercept->invocations, number.value).some;
    }
#endif
    return false;
}

// The guard of one entry: `single` says whether the entry has a predecessor for the gesture.
struct back_guard_intercept {
    const struct back_intercept *intercept;
    bool single;
};

static bool back_guards_guard(void *context, struct slot_id slot, bool disabled) {
    const struct back_guard_intercept *guard = context;
    return back_guards_intercepts(guard->intercept, slot, guard->single && !disabled);
}

// back_guards.rs:44-80
void publication_sites_apply_back_guards(struct publication_sites *self, const struct core_session *core,
                                         struct slot_id_option (*slot_of)(void *context, uint32_t),
                                         void *context,
#if EXACT_NATIVE
                                         struct u64_scene_invocation_slice_pair_map _invocations,
#endif
                                         struct u64_scene_entry_slice_pair_map *entries) {
    if (!self->back_guards || entries->count == 0)
        return;
    struct reader_projection reader = core_session_reader(core);
#if EXACT_NATIVE
    struct back_intercept intercept = {self, core, &reader, _invocations};
#else
    struct back_intercept intercept = {self, core, &reader};
#endif
    struct slot_id_bool_map shared = {};
    EACH (visit, *entries) {
        if ((visit->key & PLACEHOLDER_VISIT_BIT) != 0)
            continue;
        // Only a push has a predecessor for the gesture. Sheet and inspector
        // dismissal can remove several visits in one turn.
        struct scene_entry *entry = &visit->value.first;
        bool single = scene_entry_stack_order(entry) > 0 && entry->modal_group == 0 && entry->column != 3;
        struct back_guard_intercept guard = {&intercept, single};
        bool guarded = back_guards_entry_back_guarded(&reader, slot_of, context, entry, back_guards_guard,
                                                      &guard, &shared);
        *entry = scene_entry_with_back_guarded(*entry, guarded);
    }
}
