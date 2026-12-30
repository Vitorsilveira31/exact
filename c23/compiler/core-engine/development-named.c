// engine/core-engine/src/development/named.rs
#include "development-views.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "development-menus.h"
#include "development-scene.h"

static bool hidden(const struct snapshot_snapshot *scene, uint32_t node) {
    struct u32_option at = {true, node};
    while (at.some) {
        const struct scene_authored_slice_pair *role =
            u64_scene_authored_slice_pair_map_get(scene->sides.roles, at.value);
        if (role && (role->first.state & STATE_HIDDEN))
            return true;
        at = snapshot_snapshot_parent(scene, at.value);
    }
    return false;
}

static struct screen_shown shown_controls(struct state_session *session) {
    struct slice_list_option modals = state_session_open_modals(session);
    return screen_shown_new(modals.some ? modals.value : (struct slice_list){});
}

bool dev_control_name(struct core_engine_core_engine *self, uint32_t node,
                      struct slice_option *out, struct slice *error) {
    struct snapshot_snapshot scene;
    TRY(dev_read_scene(self, &scene, error));
    *out = (struct slice_option){};
    if (hidden(&scene, node) || core_engine_core_engine_scene_inert(self, &scene, node))
        return true;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_option id = reader_projection_resolve(&reader, node);
    struct screen_shown shown = shown_controls(&self->session.value);
    if (!id.some || !dev_shown_mount(self, &reader, &shown, id.value).some)
        return true;
    *out = dev_view_name(self, id.value, &scene, node);
    if (!out->some) {
        struct scene_role_option role = snapshot_snapshot_role(&scene, node);
        if (role.some && scene_role_control(role.value))
            *out = snapshot_snapshot_name(&scene, node);
    }
    return true;
}

// Disabled controls still take part in lookup. The engine refuses the press.
bool dev_named_controls(struct core_engine_core_engine *self, struct slice name,
                        struct u32_list *out, struct slice *error) {
    struct snapshot_snapshot scene;
    TRY(dev_read_scene(self, &scene, error));
    *out = (struct u32_list){};
    if (!name.length)
        return true;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct screen_shown shown = shown_controls(session);
    EACH (node, snapshot_snapshot_all_reading_order(&scene)) {
        if (core_engine_core_engine_scene_inert(self, &scene, *node))
            continue;
        struct slot_id_option id = reader_projection_resolve(&reader, *node);
        if (!id.some)
            continue;
        struct slice_option label = dev_view_name(self, id.value, &scene, *node);
        if (!label.some)
            label = snapshot_snapshot_name(&scene, *node);
        if (!label.some || !slice_equal(label.value, name) || hidden(&scene, *node))
            continue;
        const struct scene_item *item = snapshot_snapshot_item(&scene, *node);
        if (!item)
            continue;
        bool pressable = (item->node.flags & PRESSABLE)
            || state_session_handler(session, id.value, EVENT_KIND_PRESS).some
            || dev_view_binding(self, id.value, EVENT_KIND_PRESS);
        if (pressable && dev_shown_mount(self, &reader, &shown, id.value).some)
            PUSH(out, *node);
    }
    return true;
}
#endif
