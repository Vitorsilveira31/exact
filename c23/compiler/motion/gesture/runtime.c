// motion/src/gesture/runtime.rs
#include "../host-style.h"

static bool gesture_runtime_register_program(struct gesture_runtime *self, struct gesture_program program,
                                             bool clipped_photo, struct program_id *out,
                                             struct gesture_error *error);

#if EXACT_WASM
bool gesture_runtime_register_photo_drag(struct gesture_runtime *self, uint64_t node, struct program_id *out,
                                         struct gesture_error *error) {
    struct gesture_program program = gesture_program_photo_transform(node, (struct f64_x2){},
                                                                     FLT_TRUE_MIN, FLT_MAX);
    return gesture_runtime_register_program(self, program, true, out, error);
}
#endif

// runtime.rs:95-97
struct gesture_runtime gesture_runtime_new(void) {
    return (struct gesture_runtime){};
}

// runtime.rs:206-254
bool gesture_runtime_register_clauses(struct gesture_runtime *self, uint64_t node,
                                      const struct gesture_dsl *parsed, struct program_id_list *out,
                                      struct gesture_error *error) {
    struct program_id_list program_ids = {};
    struct u32_range_list groups = {};
    for (uint32_t i = 0; i < parsed->clauses.count; i++) {
        const struct gesture_clause *clause = &parsed->clauses.at[i];
        uint32_t before = self->arena.next_gesture_id;
        struct program_id pid = {};
        if (clause->kind == GESTURE_CLAUSE_PROGRAM) {
            struct gesture_program program = gesture_program_with_node(&clause->program, node);
            if (!gesture_runtime_register(self, program, &pid, error))
                return false;
        } else {
            struct gesture_spec spec = clause->recognizer.spec;
            if (self->feel.some)
                gesture_spec_raise_to_slop(&spec, self->feel.value.slop);
            if (self->next_program_id == UINT32_MAX) {
                *error = (struct gesture_error){.kind = GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED};
                return false;
            }
            uint32_t next = self->next_program_id + 1;
            // A simultaneous photo already drives Translate. A second hold
            // would reset its caught offset on the very first pan sample.
            bool release_only = spec.kind == GESTURE_SPEC_PAN && gesture_dsl_shares_transform(parsed, i);
            struct gesture_id gid = {};
            if (!gesture_arena_register(&self->arena, node, spec, clause->recognizer.scroll, &gid, error))
                return false;
            self->next_program_id = next;
            pid = (struct program_id){next};
            gesture_id_program_id_map_put(&self->by_gesture, gid, pid);
            struct registered_program value = {
                .kind = REGISTERED_PROGRAM_RECOGNIZER,
                .recognizer = {pid, gid, node, i, {}, release_only},
            };
            program_id_registered_program_map_put(&self->programs, pid, value);
        }
        PUSH(&program_ids, pid);
        PUSH(&groups, {before + 1, self->arena.next_gesture_id});
    }
    if (!dsl_add_relations(&self->arena, parsed->relations, groups, error))
        return false;
    *out = program_ids;
    return true;
}

// runtime.rs:257-259
bool gesture_runtime_register(struct gesture_runtime *self, struct gesture_program program,
                              struct program_id *out, struct gesture_error *error) {
    return gesture_runtime_register_program(self, program, false, out, error);
}

// runtime.rs:274-364
static bool gesture_runtime_register_program(struct gesture_runtime *self, struct gesture_program program,
                                             bool clipped_photo, struct program_id *out,
                                             struct gesture_error *error) {
    if (!gesture_program_validate(&program, error))
        return false;
    if (self->next_program_id == UINT32_MAX) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED};
        return false;
    }
    uint32_t next = self->next_program_id + 1;
    struct program_id pid = {next};
    switch (program.kind) {
    case GESTURE_PROGRAM_SINGLE: {
        struct single_program p = program.single;
        struct gesture_spec spec = {};
        switch (p.channel) {
        case INPUT_CHANNEL_PAN_X:
            spec = gesture_spec_pan(PAN_AXES_HORIZONTAL);
            break;
        case INPUT_CHANNEL_PAN_Y:
            spec = gesture_spec_pan(PAN_AXES_VERTICAL);
            break;
        case INPUT_CHANNEL_PAN_XY:
            spec = gesture_spec_pan(PAN_AXES_ANY);
            break;
        case INPUT_CHANNEL_PINCH_SCALE:
            spec = gesture_spec_pinch();
            break;
        case INPUT_CHANNEL_ROTATE_RADIANS:
            spec = gesture_spec_rotate();
            break;
        }
        if (self->feel.some) {
            if (spec.kind == GESTURE_SPEC_PAN)
                spec.pan.min_distance = self->feel.value.slop;
            if (!p.spring.some)
                p.spring = (struct spring_config_option){true, self->feel.value.spring};
            if (p.release.kind == RELEASE_RULE_SNAP_DETENTS)
                p.release.snap_detents.projection_tau_s = self->feel.value.deceleration_tau_s;
        }
        struct gesture_id gid = {};
        if (!gesture_arena_register(&self->arena, p.node, spec, p.scroll, &gid, error))
            return false;
        self->next_program_id = next;
        gesture_id_program_id_map_put(&self->by_gesture, gid, pid);
        struct registered_program value = {
            .kind = REGISTERED_PROGRAM_SINGLE,
            .single = {pid, gid, p, {}},
        };
        program_id_registered_program_map_put(&self->programs, pid, value);
        break;
    }
    case GESTURE_PROGRAM_TRANSFORM_PAIR: {
        struct transform_program p = program.transform_pair;
        struct gesture_spec pan_spec = gesture_spec_pan(PAN_AXES_ANY);
        pan_spec.pan.max_pointers = 2;
        if (self->feel.some)
            pan_spec.pan.min_distance = self->feel.value.slop;
        // The handle's release action owns the settled transform.
        if (clipped_photo)
            p.spring = (struct spring_config_option){};
        else if (self->feel.some && !p.spring.some)
            p.spring = (struct spring_config_option){true, self->feel.value.spring};
        struct gesture_id_gesture_id_gesture_id_option_triple ids = {};
        if (!gesture_arena_register_photo_pair(&self->arena, p.node, pan_spec, p.scroll, clipped_photo, &ids,
                                               error))
            return false;
        self->next_program_id = next;
        gesture_id_program_id_map_put(&self->by_gesture, ids.first, pid);
        gesture_id_program_id_map_put(&self->by_gesture, ids.second, pid);
        if (ids.third.some)
            gesture_id_program_id_map_put(&self->by_gesture, ids.third.value, pid);
        struct registered_program value = {
            .kind = REGISTERED_PROGRAM_TRANSFORM_PAIR,
            .transform_pair = {pid, ids.first, ids.second, ids.third, p, {}},
        };
        program_id_registered_program_map_put(&self->programs, pid, value);
        break;
    }
    }
    *out = pid;
    return true;
}
