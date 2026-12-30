// motion/src/gesture/runtime.rs
#include "../host-style.h"

static void gesture_runtime_unregister_into(struct gesture_runtime *self, struct program_id id,
                                            struct engine *engine, struct gesture_program_event_list *out);
#if EXACT_WASM
struct gesture_program_event_list gesture_runtime_unregister(struct gesture_runtime *self, struct program_id id,
                                                             struct engine *engine) {
    struct gesture_program_event_list events = {};
    gesture_runtime_unregister_into(self, id, engine, &events);
    return events;
}
#endif
static bool gesture_runtime_apply_arena_event(struct gesture_runtime *self, struct gesture_event ev,
                                              struct engine *engine, struct gesture_program_event_list *out,
                                              struct gesture_error *error);

// runtime.rs:100-102
void gesture_runtime_set_platform_feel(struct gesture_runtime *self, struct platform_feel feel) {
    self->feel = (struct platform_feel_option){true, feel};
}

// runtime.rs:105-107
struct platform_feel_option gesture_runtime_platform_feel(const struct gesture_runtime *self) {
    return self->feel;
}

// runtime.rs:110-116
struct gesture_id_option gesture_runtime_primary_gesture_id(const struct gesture_runtime *self,
                                                            struct program_id pid) {
    const struct registered_program *reg = program_id_registered_program_map_get(self->programs, pid);
    if (!reg)
        return (struct gesture_id_option){};
    switch (reg->kind) {
    case REGISTERED_PROGRAM_SINGLE:
        return (struct gesture_id_option){true, reg->single.gesture_id};
    case REGISTERED_PROGRAM_RECOGNIZER:
        return (struct gesture_id_option){true, reg->recognizer.gesture_id};
    case REGISTERED_PROGRAM_TRANSFORM_PAIR:
        return (struct gesture_id_option){true, reg->transform_pair.pan_id};
    }
    UNREACHABLE("registered program kind");
}

// runtime.rs:120-127
bool gesture_runtime_drag_takes_press(const struct gesture_runtime *self, struct program_id pid) {
    const struct registered_program *reg = program_id_registered_program_map_get(self->programs, pid);
    if (!reg)
        return false;
    if (reg->kind == REGISTERED_PROGRAM_SINGLE)
        return reg->single.program.release.kind != RELEASE_RULE_COMMIT_THRESHOLD;
    return true;
}

// runtime.rs:130-139
bool gesture_runtime_knee_takes_press(const struct gesture_runtime *self, struct program_id pid, double x) {
    const struct registered_program *reg = program_id_registered_program_map_get(self->programs, pid);
    if (!reg || reg->kind != REGISTERED_PROGRAM_SINGLE)
        return false;
    const struct single_program *program = &reg->single.program;
    if (!program->press_ends_at_knee || program->release.kind != RELEASE_RULE_COMMIT_THRESHOLD)
        return false;
    return commit_direction_commits(program->release.commit_threshold.direction, x,
                                    program->release.commit_threshold.threshold);
}

// runtime.rs:143-159
struct f64_f64_pair_option gesture_runtime_handoff_detent_bounds(const struct gesture_runtime *self,
                                                                 uint64_t node) {
    EACH (entry, self->programs) {
        const struct registered_program *reg = &entry->value;
        if (reg->kind != REGISTERED_PROGRAM_SINGLE)
            continue;
        const struct single_program *program = &reg->single.program;
        if (program->node != node || program->channel != INPUT_CHANNEL_PAN_Y
            || program->scroll != SCROLL_POLICY_HANDOFF_SCROLL)
            continue;
        if (program->release.kind != RELEASE_RULE_SNAP_DETENTS
            || !program->release.snap_detents.detents.count)
            continue;
        struct f64_list detents = program->release.snap_detents.detents;
        return (struct f64_f64_pair_option){true, {detents.at[0], detents.at[detents.count - 1]}};
    }
    return (struct f64_f64_pair_option){};
}

// runtime.rs:162-164
const struct gesture_arena *gesture_runtime_arena(const struct gesture_runtime *self) {
    return &self->arena;
}

// runtime.rs:182-204
bool gesture_runtime_register_dsl_with_clauses(struct gesture_runtime *self, uint64_t node, struct slice dsl,
                                               struct program_id_list_gesture_dsl_pair *out,
                                               struct gesture_error *error) {
    struct gesture_dsl parsed = {};
    if (!dsl_parse_clauses(dsl, &parsed, error))
        return false;
    uint32_t program = self->next_program_id;
    uint32_t gesture = self->arena.next_gesture_id;
    struct program_id_list ids = {};
    if (!gesture_runtime_register_clauses(self, node, &parsed, &ids, error)) {
        // New IDs have no contacts or holds until registration returns.
        while (self->next_program_id > program) {
            program_id_registered_program_map_remove(&self->programs,
                                                     (struct program_id){self->next_program_id}, nullptr);
            self->next_program_id--;
        }
        while (self->arena.next_gesture_id > gesture) {
            struct gesture_id id = {self->arena.next_gesture_id};
            gesture_id_program_id_map_remove(&self->by_gesture, id, nullptr);
            gesture_arena_unregister(&self->arena, id, gesture_arena_now(&self->arena));
            self->arena.next_gesture_id--;
        }
        return false;
    }
    out->first = ids;
    out->second = parsed;
    return true;
}

// Forgets a recognizer of a program that is being removed; the arena cancels it.
static void gesture_runtime_forget_gesture(struct gesture_runtime *self, struct gesture_id id, double now_s) {
    gesture_id_program_id_map_remove(&self->by_gesture, id, nullptr);
    gesture_arena_unregister(&self->arena, id, now_s);
}

// Ends a live hold as cancelled. A refusal is ignored, as the cancel has no caller to report to.
static void gesture_runtime_cancel_hold(struct engine *engine, struct hold_token token, double now_s) {
    bool ended = false;
    struct engine_error error = {};
    engine_end_hold(engine, token, now_s, (struct hold_end){.kind = HOLD_END_CANCEL}, &ended, &error);
}

// runtime.rs:373-431
static void gesture_runtime_unregister_into(struct gesture_runtime *self, struct program_id id,
                                            struct engine *engine, struct gesture_program_event_list *out) {
    double now_s = fmax(gesture_arena_now(&self->arena), engine_now(engine));
    struct registered_program reg = {};
    if (!program_id_registered_program_map_remove(&self->programs, id, &reg))
        return;
    switch (reg.kind) {
    case REGISTERED_PROGRAM_SINGLE:
        gesture_runtime_forget_gesture(self, reg.single.gesture_id, now_s);
        if (reg.single.active.some) {
            gesture_runtime_cancel_hold(engine, reg.single.active.value.token, now_s);
            PUSH(out, runtime_cancelled_event(id, reg.single.program.node, reg.single.program.property));
        }
        break;
    case REGISTERED_PROGRAM_TRANSFORM_PAIR:
        gesture_runtime_forget_gesture(self, reg.transform_pair.pan_id, now_s);
        gesture_runtime_forget_gesture(self, reg.transform_pair.pinch_id, now_s);
        if (reg.transform_pair.rotate_id.some)
            gesture_runtime_forget_gesture(self, reg.transform_pair.rotate_id.value, now_s);
        if (reg.transform_pair.active.some) {
            runtime_cancel_transform_pair(engine, reg.transform_pair.active.value.pair,
                                          reg.transform_pair.active.value.rotate_token, now_s);
            PUSH(out,
                 runtime_cancelled_event(id, reg.transform_pair.program.node, PROPERTY_PROPERTY_TRANSLATE));
        }
        break;
    case REGISTERED_PROGRAM_RECOGNIZER:
        gesture_runtime_forget_gesture(self, reg.recognizer.gesture_id, now_s);
        if (reg.recognizer.active.some) {
            gesture_runtime_cancel_hold(engine, reg.recognizer.active.value.token, now_s);
            PUSH(out, runtime_cancelled_event(id, reg.recognizer.node, PROPERTY_PROPERTY_TRANSLATE));
        }
        break;
    }
}

// The node a registered program is attached to.
static uint64_t registered_program_node(const struct registered_program *reg) {
    switch (reg->kind) {
    case REGISTERED_PROGRAM_SINGLE:
        return reg->single.program.node;
    case REGISTERED_PROGRAM_TRANSFORM_PAIR:
        return reg->transform_pair.program.node;
    case REGISTERED_PROGRAM_RECOGNIZER:
        return reg->recognizer.node;
    }
    UNREACHABLE("registered program kind");
}

// runtime.rs:434-451
struct gesture_program_event_list gesture_runtime_detach_node(struct gesture_runtime *self, uint64_t node,
                                                              struct engine *engine) {
    struct program_id_list pids = {};
    EACH (entry, self->programs) {
        if (registered_program_node(&entry->value) == node)
            PUSH(&pids, entry->key);
    }
    struct gesture_program_event_list out = {};
    EACH (pid, pids)
        gesture_runtime_unregister_into(self, *pid, engine, &out);
    gesture_arena_detach_node(&self->arena, node);
    return out;
}

// runtime.rs:470-472
const struct reorder_session *gesture_runtime_reorder(const struct gesture_runtime *self) {
    return &self->reorder;
}

// runtime.rs:475-477
struct reorder_session *gesture_runtime_reorder_mut(struct gesture_runtime *self) {
    return &self->reorder;
}

// runtime.rs:480-485
struct f64_option gesture_runtime_next_deadline(const struct gesture_runtime *self) {
    struct f64_option arena = gesture_arena_next_deadline(&self->arena);
    struct f64_option reorder = reorder_session_next_deadline(&self->reorder);
    if (arena.some && reorder.some)
        return (struct f64_option){true, fmin(arena.value, reorder.value)};
    return arena.some ? arena : reorder;
}

// Applies the arena's events in order and gives the program events they produce.
static bool gesture_runtime_drive(struct gesture_runtime *self, struct gesture_event_list arena_events,
                                  struct engine *engine, struct gesture_program_event_list *out,
                                  struct gesture_error *error) {
    struct gesture_program_event_list events = {};
    EACH (ev, arena_events) {
        if (!gesture_runtime_apply_arena_event(self, *ev, engine, &events, error))
            return false;
    }
    *out = events;
    return true;
}

// runtime.rs:488-500
bool gesture_runtime_step_down(struct gesture_runtime *self, struct pointer_sample sample,
                               struct u64_list hit_chain, struct engine *engine,
                               struct gesture_program_event_list *out, struct gesture_error *error) {
    struct gesture_event_list arena_events = {};
    if (!gesture_arena_step_down(&self->arena, sample, hit_chain, &arena_events, error))
        return false;
    return gesture_runtime_drive(self, arena_events, engine, out, error);
}

// The position of the sample itself, for every node.
static struct f64_x2_option sample_position(void *context, uint64_t node) {
    (void)node;
    const struct pointer_sample *sample = context;
    return (struct f64_x2_option){true, {.at = {sample->x, sample->y}}};
}

// runtime.rs:503-509
bool gesture_runtime_step(struct gesture_runtime *self, struct pointer_sample sample, struct engine *engine,
                          struct gesture_program_event_list *out, struct gesture_error *error) {
    return gesture_runtime_step_at(self, sample, sample_position, &sample, engine, out, error);
}

// The position of `id` in the host's rows of `[node, x bits, y bits]`; the first row that names it wins.
static struct f64_x2_option input_position(void *context, uint64_t id) {
    const struct u64_list *input = context;
    for (uint32_t i = 0; i + 3 <= input->count; i += 3) {
        if (input->at[i] == id) {
            double x = bits_double(input->at[i + 1]), y = bits_double(input->at[i + 2]);
            return (struct f64_x2_option){true, {.at = {x, y}}};
        }
    }
    return (struct f64_x2_option){};
}

// runtime.rs:513-533
bool gesture_runtime_step_host(struct gesture_runtime *self, struct pointer_sample sample,
                               struct u64_list input, struct engine *engine,
                               struct gesture_program_event_list *out, struct gesture_error *error) {
    if (sample.phase == POINTER_PHASE_DOWN)
        return gesture_runtime_step_down(self, sample, input, engine, out, error);
    // A host with no position handlers sends only the down chain.
    if (!input.count)
        return gesture_runtime_step(self, sample, engine, out, error);
    return gesture_runtime_step_at(self, sample, input_position, &input, engine, out, error);
}

// runtime.rs:536-548
bool gesture_runtime_step_at(struct gesture_runtime *self, struct pointer_sample sample,
                             struct f64_x2_option (*local)(void *context, uint64_t), void *context,
                             struct engine *engine, struct gesture_program_event_list *out,
                             struct gesture_error *error) {
    struct gesture_event_list arena_events = {};
    if (!gesture_arena_step_at(&self->arena, sample, local, context, &arena_events, error))
        return false;
    return gesture_runtime_drive(self, arena_events, engine, out, error);
}

// runtime.rs:551-567
bool gesture_runtime_advance(struct gesture_runtime *self, double now_s, struct engine *engine,
                             struct gesture_program_event_list *out, struct gesture_error *error) {
    struct gesture_event_list arena_events = {};
    if (!gesture_arena_advance(&self->arena, now_s, &arena_events, error))
        return false;
    if (!gesture_runtime_drive(self, arena_events, engine, out, error))
        return false;
    struct gesture_program_event_list reorder_events = reorder_session_advance(&self->reorder, now_s, engine);
    EXTEND(out, reorder_events);
    return true;
}

// runtime.rs:570-582
struct u64_list gesture_runtime_height_program_nodes(const struct gesture_runtime *self) {
    struct u64_list nodes = {};
    EACH (entry, self->programs) {
        const struct registered_program *reg = &entry->value;
        if (reg->kind == REGISTERED_PROGRAM_SINGLE
            && reg->single.program.property == PROPERTY_PROPERTY_HEIGHT)
            PUSH(&nodes, reg->single.program.node);
    }
    return nodes;
}

// runtime.rs:584-631
static bool gesture_runtime_apply_arena_event(struct gesture_runtime *self, struct gesture_event ev,
                                              struct engine *engine, struct gesture_program_event_list *out,
                                              struct gesture_error *error) {
    struct program_id *indexed = gesture_id_program_id_map_get(self->by_gesture, ev.gesture_id);
    if (!indexed)
        return true;
    struct program_id pid = *indexed;
    double now_s = fmax(ev.time_s, engine_now(engine));
    struct registered_program *reg = program_id_registered_program_map_get(self->programs, pid);
    if (!reg)
        UNREACHABLE("indexed program");
    switch (reg->kind) {
    case REGISTERED_PROGRAM_SINGLE:
        return runtime_apply_single_event(reg->single.id, &reg->single.program, &reg->single.active, ev,
                                          now_s, engine, out, error);
    case REGISTERED_PROGRAM_TRANSFORM_PAIR:
        return runtime_apply_transform_event(reg->transform_pair.id, reg->transform_pair.pan_id,
                                             reg->transform_pair.pinch_id, reg->transform_pair.rotate_id,
                                             &reg->transform_pair.program, &reg->transform_pair.active, ev,
                                             now_s, &self->arena, engine, out, error);
    case REGISTERED_PROGRAM_RECOGNIZER:
        if (reg->recognizer.release_only && ev.kind != GESTURE_EVENT_KIND_ENDED)
            return true;
        return commit_apply_recognizer_event(reg->recognizer.id, reg->recognizer.clause,
                                             &reg->recognizer.active, ev, now_s, engine, out, error);
    }
    UNREACHABLE("registered program kind");
}
