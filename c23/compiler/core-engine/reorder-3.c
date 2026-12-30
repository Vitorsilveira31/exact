// engine/core-engine/src/reorder.rs
#include "core-engine.h"
#include "publisher.h"

static bool reorder_access_hidden(const struct reader_projection *reader, struct slot_id id);
static struct scene_target_option reorder_naming_heading(
    const struct reader_projection *reader, struct slot_id list,
    struct scene_target_option (*mount)(void *context, struct slot_id), void *context);

// reorder.rs:146-159
struct list_anchor_option core_engine_core_engine_list_anchor(struct core_engine_core_engine *self,
                                                              struct scene_target target) {
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, target.node, target.generation);
    if (!shown.some)
        return (struct list_anchor_option){};
    struct state_session *s = shown.value.first;
    struct slot_id slot = shown.value.second;
    struct reader_projection reader = state_session_reader(s);
    struct keyed_scalar_list path = {};
    for (;;) {
        struct text_node_option row = reader_projection_get(&reader, slot);
        if (!row.some)
            return (struct list_anchor_option){};
        const struct keyed_row *keyed = core_session_repeated_row(state_session_core(s), slot);
        const struct keyed_scalar *key = keyed ? keyed_row_key(keyed, 0) : nullptr;
        if (!key)
            return (struct list_anchor_option){};
        struct keyed_scalar part = keyed_scalar_clone(key);
        PUSH(&path, part);
        if (!row.value.layout.some || !row.value.layout.value.parent.some)
            return (struct list_anchor_option){};
        struct slot_id list = row.value.layout.value.parent.value;
        if (core_engine_core_engine_is_list(self, s, list)) {
            struct list_anchor anchor = {
                .list = list,
                .path = path,
                .item = carried_owned_text(&row.value.properties, GENERATED_PROP_ID_LIST_ITEM_KEY),
            };
            return (struct list_anchor_option){true, anchor};
        }
        slot = list;
    }
}

// The target of a mounted slot at `revision`, or none when the slot is not shown or is covered.
struct reorder_mount {
    struct core_engine_core_engine *self;
    const struct reader_projection *reader;
    uint64_t revision;
};

static struct scene_target_option reorder_mount_slot(void *context, struct slot_id slot) {
    const struct reorder_mount *mount = context;
    struct u32_option node = node_numbers_held(&mount->self->view.numbers, slot);
    if (!node.some || !reorder_slot_live(mount->reader, slot)
        || core_engine_core_engine_covers(mount->self, slot, node.value)
        || reorder_access_hidden(mount->reader, slot))
        return (struct scene_target_option){};
    struct u32_option generation = core_engine_core_engine_slot_generation(mount->self, slot);
    if (!generation.some)
        return (struct scene_target_option){};
    return (struct scene_target_option){true,
                                        scene_target_new(mount->revision, node.value, generation.value)};
}

// Whether the key of the row at `id` is `key`.
static bool reorder_row_key_is(const struct keyed_collection *rows, struct slot_id id,
                               const struct keyed_scalar *key) {
    const struct keyed_row *row = keyed_collection_row(rows, id);
    const struct keyed_scalar *first = row ? keyed_row_key(row, 0) : nullptr;
    return first && keyed_scalar_equal(first, key);
}

// reorder.rs:161-197
struct list_destination_option core_engine_core_engine_resolve_list_anchor(
    struct core_engine_core_engine *self, const struct list_anchor *anchor) {
    if (!self->session.some)
        return (struct list_destination_option){};
    struct state_session *s = &self->session.value;
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    uint64_t revision = snapshot->header.revision;
    if (host_publication_acknowledged_revision(&self->view.status) != revision)
        return (struct list_destination_option){};
    if (self->queue.count || host_publication_has_scene(&self->view.status, state_session_core(s)))
        return (struct list_destination_option){true, {.kind = LIST_DESTINATION_PENDING}};
    struct reader_projection reader = state_session_reader(s);
    struct reorder_mount mount = {self, &reader, revision};
    struct slot_id slot = anchor->list;
    struct keyed_scalar_list path = anchor->path;
    EACH_BACK (key, path) {
        const struct keyed_collection *rows = core_session_collection(state_session_core(s), slot);
        if (!rows)
            return (struct list_destination_option){};
        struct slot_id_list ids = keyed_collection_iter(rows);
        bool found = false;
        struct slot_id child = {};
        EACH (id, ids) {
            if (reorder_row_key_is(rows, *id, key)) {
                child = *id;
                found = true;
                break;
            }
        }
        if (found) {
            slot = child;
            continue;
        }
        if (!slot_id_equal(slot, anchor->list))
            return (struct list_destination_option){};
        struct scene_target_option list = reorder_mount_slot(&mount, slot);
        if (!list.some || !anchor->item.some)
            return (struct list_destination_option){};
        struct f64_option_option top = state_session_list_item_top(s, slot, anchor->item.value);
        if (!top.some)
            return (struct list_destination_option){};
        if (top.value.some)
            return (struct list_destination_option){
                true, {.kind = LIST_DESTINATION_REVEAL, .reveal = {list.value, top.value.value}}};
        struct scene_target_option heading =
            reorder_naming_heading(&reader, slot, reorder_mount_slot, &mount);
        if (!heading.some)
            return (struct list_destination_option){};
        return (struct list_destination_option){true,
                                                {.kind = LIST_DESTINATION_HEADING, .heading = heading.value}};
    }
    struct scene_target_option control = reorder_mount_slot(&mount, slot);
    if (!control.some)
        return (struct list_destination_option){};
    return (struct list_destination_option){true,
                                            {.kind = LIST_DESTINATION_CONTROL, .control = control.value}};
}

// The row whose role, hidden flag or control status keeps `id` from being reached.
struct reorder_hidden {
    const struct reader_projection *reader;
    struct slot_id id;
};

static bool reorder_hidden_at(void *context, struct slot_id at) {
    const struct reorder_hidden *hidden = context;
    struct text_node_option row = reader_projection_get(hidden->reader, at);
    if (!row.some)
        return true;
    if (!slot_id_equal(at, hidden->id)) {
        struct u32_option role = properties_properties_role(&row.value.properties);
        struct scene_role_option parsed =
            role.some ? scene_role_of(role.value) : (struct scene_role_option){};
        if (parsed.some && (scene_role_control(parsed.value) || parsed.value == SCENE_ROLE_IMAGE))
            return true;
    }
    struct set *columns = properties_properties_carried(&row.value.properties);
    const struct columns_value *value =
        columns ? columns->get(columns->self, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN) : nullptr;
    return value && value->kind == COLUMNS_VALUE_BOOL && value->bool_;
}

// reorder.rs:208-231
static bool reorder_access_hidden(const struct reader_projection *reader, struct slot_id id) {
    struct reorder_hidden hidden = {reader, id};
    return reader_projection_ancestor(reader, id, reorder_hidden_at, &hidden).some;
}

// reorder.rs:233-253
static struct scene_target_option reorder_naming_heading(
    const struct reader_projection *reader, struct slot_id list,
    struct scene_target_option (*mount)(void *context, struct slot_id), void *context) {
    struct text_node_option owner = reader_projection_get(reader, list);
    if (!owner.some)
        return (struct scene_target_option){};
    struct slice_option labelled =
        carried_owned_text(&owner.value.properties, GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY);
    if (!labelled.some)
        return (struct scene_target_option){};
    struct slice_list ids = slice_split_ascii_whitespace(labelled.value);
    if (ids.count != 1)
        return (struct scene_target_option){};
    struct slice id = ids.at[0];
    bool matched = false;
    struct scene_target_option first = {};
    struct u32_option first_role = {};
    for (uint32_t i = 0; i < reader_projection_len(reader); i++) {
        struct text_node_option row = reader_projection_node_at(reader, i);
        if (!row.some || !reorder_named(&row.value, id))
            continue;
        struct scene_target_option target = mount(context, row.value.id);
        if (!target.some)
            continue;
        if (matched)
            return (struct scene_target_option){};
        matched = true;
        first = target;
        first_role = properties_properties_role(&row.value.properties);
    }
    if (!matched || !first_role.some || first_role.value != SCENE_ROLE_HEADING)
        return (struct scene_target_option){};
    return first;
}
