// motion/src/gesture/runtime.rs
#include "../motion.h"

// Clamps `x` to `[lo, hi]` as Rust's `f64::clamp` does: a NaN stays NaN.
static double clamp_f64(double x, double lo, double hi) {
    if (x < lo)
        return lo;
    if (x > hi)
        return hi;
    return x;
}

// `?` on an engine call: the engine's refusal becomes the gesture error.
static bool engine_refused(struct gesture_error *error, struct engine_error refusal) {
    *error = gesture_error_from_engine_error(refusal);
    return false;
}

static bool unobserved_slot(struct gesture_error *error, uint64_t node, enum property_property property) {
    *error = (struct gesture_error){GESTURE_ERROR_UNOBSERVED_SLOT, .unobserved_slot = {node, property}};
    return false;
}

static struct gesture_program_event lifecycle_event(struct program_id pid,
                                                    const struct single_program *program,
                                                    enum gesture_event_kind kind,
                                                    struct motion_property_value_option committed_target,
                                                    bool committed, struct f64_x2 velocity) {
    return (struct gesture_program_event){
        .kind = GESTURE_PROGRAM_EVENT_LIFECYCLE,
        .lifecycle = {.program_id = pid,
                      .node = program->node,
                      .property = program->property,
                      .kind = kind,
                      .committed_target = committed_target,
                      .committed = committed,
                      .velocity = velocity},
    };
}

// runtime.rs:634-934
bool runtime_apply_single_event(struct program_id pid, const struct single_program *program,
                                struct active_single_option *active, struct gesture_event ev, double now_s,
                                struct engine *engine, struct gesture_program_event_list *out,
                                struct gesture_error *error) {
    struct f64_x2 raw_input = runtime_extract_channel_input(program->channel, program->property, ev.payload);
    struct engine_error refusal = {};
    switch (ev.kind) {
    case GESTURE_EVENT_KIND_BEGAN: {
        if (!engine_value(engine, program->node, program->property).some) {
            if (!program->initial_value.some)
                return unobserved_slot(error, program->node, program->property);
            if (!engine_advance(engine, now_s, &refusal))
                return engine_refused(error, refusal);
            refusal = (struct engine_error){};
            struct change seed = {program->node, program->property, program->initial_value.value, {}};
            if (!engine_observe(engine, seed, &refusal))
                return engine_refused(error, refusal);
        }
        struct hold_start_option began = {};
        if (!engine_begin_hold(engine, program->node, program->property, now_s,
                               (struct motion_property_value_option){}, &began, &refusal))
            return engine_refused(error, refusal);
        if (!began.some)
            return unobserved_slot(error, program->node, program->property);
        struct hold_start start = began.value;
        double caught_scalar = runtime_read_bound_scalar(program->property, program->channel, start.value);
        bool committed_rest = program->release.kind == RELEASE_RULE_COMMIT_THRESHOLD
                              && program->release.commit_threshold.committed_target.some
                              && fabs(caught_scalar) >= program->release.commit_threshold.threshold;
        double dyn_clamp_min = -INFINITY, dyn_clamp_max = INFINITY;
        if (program->bounds.kind == TRANSFER_BOUNDS_CLAMP) {
            dyn_clamp_min = fmin(program->bounds.clamp.min, caught_scalar);
            dyn_clamp_max = fmax(program->bounds.clamp.max, caught_scalar);
        } else if (program->bounds.kind == TRANSFER_BOUNDS_RUBBER_BAND) {
            if (committed_rest) {
                dyn_clamp_min = fmin(program->bounds.rubber_band.min, caught_scalar);
                dyn_clamp_max = fmax(program->bounds.rubber_band.max, caught_scalar);
            } else {
                dyn_clamp_min = program->bounds.rubber_band.min;
                dyn_clamp_max = program->bounds.rubber_band.max;
            }
        }
        double origin_scalar = caught_scalar;
        if (program->bounds.kind == TRANSFER_BOUNDS_RUBBER_BAND)
            origin_scalar = program_rubber_band_inv(caught_scalar, dyn_clamp_min, dyn_clamp_max,
                                                    program->bounds.rubber_band.resistance);
        struct schmitt_tracker haptics = schmitt_tracker_new(program->haptics, caught_scalar);
        *active = (struct active_single_option){
            true,
            {
                .token = start.token,
                .caught_value = start.value,
                .caught_scalar = caught_scalar,
                .origin_scalar = origin_scalar,
                .began_input = raw_input,
                .last_presented_scalar = caught_scalar,
                .dyn_clamp_min = dyn_clamp_min,
                .dyn_clamp_max = dyn_clamp_max,
                .haptics = haptics,
            },
        };
        PUSH(out, lifecycle_event(pid, program, GESTURE_EVENT_KIND_BEGAN,
                                  (struct motion_property_value_option){}, false, (struct f64_x2){}));
        PUSH(out, ((struct gesture_program_event){
                      .kind = GESTURE_PROGRAM_EVENT_PRESENT,
                      .present = {.program_id = pid,
                                  .node = program->node,
                                  .property = program->property,
                                  .value = start.value},
                  }));
        runtime_emit_companions(pid, program, caught_scalar, now_s, engine, out);
        break;
    }
    case GESTURE_EVENT_KIND_CHANGED: {
        if (!active->some)
            return true;
        struct active_single *a = &active->value;
        double dx = (raw_input.at[0] - a->began_input.at[0]) * program->input_scale;
        double dy = (raw_input.at[1] - a->began_input.at[1]) * program->input_scale;
        struct motion_property_value next_val = {};
        if (program->channel == INPUT_CHANNEL_PAN_XY) {
            next_val = motion_property_value_four(a->caught_value.x + dx, a->caught_value.y + dy,
                                                  a->caught_value.z, a->caught_value.w);
        } else {
            double presented =
                program_eval_scalar_bounds(a->caught_scalar, a->origin_scalar, dx, program->bounds,
                                           program->property, &a->dyn_clamp_min, &a->dyn_clamp_max);
            schmitt_tracker_update(&a->haptics, program->haptics, a->last_presented_scalar, presented,
                                   program->node, out);
            a->last_presented_scalar = presented;
            next_val =
                runtime_patch_bound_scalar(program->property, program->channel, a->caught_value, presented);
        }
        bool updated = false;
        if (!engine_update_hold(engine, a->token, now_s, next_val, &updated, &refusal))
            return engine_refused(error, refusal);
        PUSH(out, lifecycle_event(pid, program, GESTURE_EVENT_KIND_CHANGED,
                                  (struct motion_property_value_option){}, false, (struct f64_x2){}));
        PUSH(out, ((struct gesture_program_event){
                      .kind = GESTURE_PROGRAM_EVENT_PRESENT,
                      .present = {.program_id = pid,
                                  .node = program->node,
                                  .property = program->property,
                                  .value = next_val},
                  }));
        if (program->channel != INPUT_CHANNEL_PAN_XY)
            runtime_emit_companions(pid, program, a->last_presented_scalar, now_s, engine, out);
        break;
    }
    case GESTURE_EVENT_KIND_ENDED: {
        if (!active->some)
            return true;
        struct active_single a = active->value;
        *active = (struct active_single_option){};
        // Measure post-transfer presented velocity directly from Engine's hold tracker!
        struct motion_property_value_option held = engine_hold_velocity(engine, a.token, now_s);
        struct motion_property_value held_v = held.some ? held.value : MOTION_PROPERTY_VALUE_ZERO;
        struct motion_property_value vel_value =
            program_mask_and_clamp_velocity(program->property, program->channel, held_v);
        double scalar_v = runtime_read_bound_scalar(program->property, program->channel, vel_value);

        struct f64_option new_scalar_target = {};
        bool committed = false;
        struct gesture_commit_kind_option commit_kind = {};
        switch (program->release.kind) {
        case RELEASE_RULE_RETURN_TO_REST:
            if (program->property == PROPERTY_PROPERTY_HEIGHT) {
                commit_kind = (struct gesture_commit_kind_option){
                    true,
                    {.kind = GESTURE_COMMIT_KIND_HEIGHT_RELEASE,
                     .height_release = {clamp_f64(a.last_presented_scalar, 0.0, FLT_MAX), scalar_v}},
                };
            }
            break;
        case RELEASE_RULE_SNAP_DETENTS: {
            double chosen = program_select_detent(a.last_presented_scalar, scalar_v,
                                                  program->release.snap_detents.projection_tau_s,
                                                  program->release.snap_detents.detents);
            new_scalar_target = (struct f64_option){true, chosen};
            committed = true;
            if (program->property == PROPERTY_PROPERTY_HEIGHT) {
                commit_kind = (struct gesture_commit_kind_option){
                    true,
                    {.kind = GESTURE_COMMIT_KIND_HEIGHT_RELEASE,
                     .height_release = {clamp_f64(chosen, 0.0, FLT_MAX), scalar_v}},
                };
            } else {
                commit_kind = (struct gesture_commit_kind_option){
                    true,
                    {.kind = GESTURE_COMMIT_KIND_DETENT_RELEASE, .detent_release = {chosen, scalar_v}},
                };
            }
            break;
        }
        case RELEASE_RULE_COMMIT_THRESHOLD: {
            enum commit_direction direction = program->release.commit_threshold.direction;
            double projected =
                a.last_presented_scalar + scalar_v * program->release.commit_threshold.projection_tau_s;
            bool did_commit =
                commit_direction_commits(direction, projected, program->release.commit_threshold.threshold);
            if (!did_commit) {
                new_scalar_target = program->release.commit_threshold.rest_target;
                break;
            }
            struct f64_option committed_target = program->release.commit_threshold.committed_target;
            struct f64_option signed_target = committed_target;
            if (committed_target.some) {
                switch (direction) {
                case COMMIT_DIRECTION_EITHER:
                    signed_target.value = copysign(1.0, projected) * fabs(committed_target.value);
                    break;
                case COMMIT_DIRECTION_NEGATIVE:
                    if (committed_target.value > 0.0)
                        signed_target.value = -committed_target.value;
                    break;
                case COMMIT_DIRECTION_POSITIVE:
                    break;
                }
            }
            if (program->property == PROPERTY_PROPERTY_TRANSLATE) {
                bool is_right = direction == COMMIT_DIRECTION_POSITIVE
                                || (direction == COMMIT_DIRECTION_EITHER && projected >= 0.0);
                commit_kind = (struct gesture_commit_kind_option){
                    true,
                    {.kind = is_right ? GESTURE_COMMIT_KIND_SWIPE_RIGHT : GESTURE_COMMIT_KIND_SWIPE_LEFT},
                };
            }
            new_scalar_target = signed_target;
            committed = true;
            break;
        }
        }

        // Preflight before updating Engine target atomically!
        struct motion_property_value_option committed_val = {};
        if (new_scalar_target.some) {
            struct motion_property_value_option authored =
                engine_target(engine, program->node, program->property);
            struct motion_property_value base_target = authored.some ? authored.value : a.caught_value;
            struct motion_property_value target_val = runtime_patch_bound_scalar(
                program->property, program->channel, base_target, new_scalar_target.value);
            if (engine_has_hold(engine, a.token) && now_s >= engine_now(engine)
                && motion_property_value_fits(target_val, program->property)) {
                if (!engine_advance(engine, now_s, &refusal))
                    return engine_refused(error, refusal);
                refusal = (struct engine_error){};
                struct change target = {program->node, program->property, target_val, {}};
                if (!engine_observe(engine, target, &refusal))
                    return engine_refused(error, refusal);
                committed_val = (struct motion_property_value_option){true, target_val};
            }
        }

        bool ended = false;
        refusal = (struct engine_error){};
        struct hold_end release = {.kind = HOLD_END_RELEASE, .release = {.velocity = vel_value}};
        if (!engine_end_hold_with_fallback(engine, a.token, now_s, release, program->spring, &ended,
                                           &refusal))
            return engine_refused(error, refusal);
        PUSH(out, lifecycle_event(pid, program, GESTURE_EVENT_KIND_ENDED, committed_val, committed,
                                  (struct f64_x2){{vel_value.x, vel_value.y}}));
        if (commit_kind.some) {
            struct gesture_commit commit = {.node = program->node, .kind = commit_kind.value};
            if (gesture_commit_is_valid(&commit))
                PUSH(out, ((struct gesture_program_event){.kind = GESTURE_PROGRAM_EVENT_COMMIT,
                                                          .commit = commit}));
        }
        break;
    }
    case GESTURE_EVENT_KIND_CANCELLED: {
        if (!active->some)
            return true;
        struct active_single a = active->value;
        *active = (struct active_single_option){};
        bool ended = false;
        struct hold_end cancel = {.kind = HOLD_END_CANCEL};
        if (!engine_end_hold(engine, a.token, now_s, cancel, &ended, &refusal))
            return engine_refused(error, refusal);
        PUSH(out, lifecycle_event(pid, program, GESTURE_EVENT_KIND_CANCELLED,
                                  (struct motion_property_value_option){}, false, (struct f64_x2){}));
        break;
    }
    }
    return true;
}
