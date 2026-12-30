// engine/core/src/launch.rs
#include "core.h"

// launch.rs:28-33
struct launch_scene launch_scene_new(struct constraints space) {
    return (struct launch_scene){.space = space};
}

// launch.rs:35-49
bool launch_scene_push(struct launch_scene *self, enum layout_kind kind, struct u32_option parent,
                       struct slice text, struct style_rule_list rules, struct core_fault *error) {
    struct style_ir program = {};
    TRY(style_ir_compile(rules, &program, error));
    struct launch_box box = {.kind = kind, .parent = parent, .text = text, .site = style_site_new(program)};
    PUSH(&self->boxes, box);
    return true;
}

// A box holds its child when it has no parent, or its parent was pushed before it and accepts it.
static bool launch_box_holds(const struct launch_scene *self, size_t index) {
    const struct launch_box *node = &self->boxes.at[index];
    if (!node->parent.some)
        return true;
    if (node->parent.value >= index)
        return false;
    return layout_kind_accepts_child(self->boxes.at[node->parent.value].kind, node->kind);
}

// launch.rs:53-66
bool launch_scene_check(struct launch_scene self, struct launch_scene *out, struct core_fault *error) {
    bool ok = self.boxes.count == 0 || (self.space.width >= 0 && self.space.height >= 0);
    for (size_t i = 0; ok && i < self.boxes.count; i++)
        ok = launch_box_holds(&self, i);
    if (!ok) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    *out = self;
    return true;
}

// The launch being mounted, the caller's `shows`, and the names it fills.
struct boot_named_context {
    const struct launch_scene *scene;
    bool (*shows)(void *context, size_t);
    void *shows_context;
    struct scene_names_names *names;
};

static bool boot_named_mount(void *context, struct core_turn *, size_t index, struct slot_id id,
                             struct core_fault *error) {
    struct boot_named_context *boot = context;
    return scene_names_names_show(boot->names, id, boot->shows(boot->shows_context, index), error);
}

static bool boot_named_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    struct boot_named_context *boot = context;
    return core_turn_mount_launch(turn, boot->scene, boot_named_mount, boot, error);
}

// launch.rs:71-79
bool core_session_boot_named(struct core_session *self, const struct launch_scene *scene,
                             bool (*shows)(void *context, size_t), void *context,
                             struct scene_names_names *out, struct core_verdict *error) {
    struct scene_names_names names = scene_names_names_default();
    struct boot_named_context boot = {scene, shows, context, &names};
    if (!core_session_turn_unit(self, boot_named_turn, &boot, error))
        return false;
    *out = names;
    return true;
}

// The reservation of `mounted` is left out: the C lists have no fallible reserve. The stage call
// still runs, for its phase check and the fault a turn keeps.
static bool mount_launch_stage(void *, struct core_session *, struct core_fault *) {
    return true;
}

// launch.rs:112-133
bool core_turn_mount_launch(struct core_turn *self, const struct launch_scene *scene,
                            bool (*mount)(void *context, struct core_turn *, size_t, struct slot_id,
                                          struct core_fault *error),
                            void *context, struct core_fault *error) {
    if (!core_turn_stage_unit(self, mount_launch_stage, nullptr, error))
        return false;
    struct slot_id_list mounted = {};
    for (size_t index = 0; index < scene->boxes.count; index++) {
        const struct launch_box *node = &scene->boxes.at[index];
        struct slot_id_option parent = {};
        if (node->parent.some) {
            if (node->parent.value >= mounted.count) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            parent = (struct slot_id_option){true, mounted.at[node->parent.value]};
        }
        struct slot_id id = {};
        TRY(core_turn_layout_node(self, node->text, parent, node->kind, scene->space,
                                  style_site_clone(&node->site), &id, error));
        struct core_fault fault = {};
        if (!mount(context, self, index, id, &fault)) {
            self->fault = (struct core_fault_option){true, fault};
            *error = fault;
            return false;
        }
        PUSH(&mounted, id);
    }
    return true;
}
