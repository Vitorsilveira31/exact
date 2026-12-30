// motion/src/gesture/runtime.rs
#include "../motion.h"

// The value of `std::f64::consts::PI`.
static const double PI_F64 = 3.14159265358979323846264338327950288;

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

// `unwrap_or(Value::ZERO)`.
static struct motion_property_value or_zero(struct motion_property_value_option value) {
    return value.some ? value.value : MOTION_PROPERTY_VALUE_ZERO;
}

static struct gesture_program_event transform_lifecycle(struct program_id pid, uint64_t node,
                                                        enum property_property property,
                                                        enum gesture_event_kind kind,
                                                        struct motion_property_value_option committed_target,
                                                        bool committed, struct f64_x2 velocity) {
    return (struct gesture_program_event){
        .kind = GESTURE_PROGRAM_EVENT_LIFECYCLE,
        .lifecycle = {.program_id = pid,
                      .node = node,
                      .property = property,
                      .kind = kind,
                      .committed_target = committed_target,
                      .committed = committed,
                      .velocity = velocity},
    };
}

static struct gesture_program_event transform_present(struct program_id pid, uint64_t node,
                                                      enum property_property property,
                                                      struct motion_property_value value) {
    return (struct gesture_program_event){
        .kind = GESTURE_PROGRAM_EVENT_PRESENT,
        .present = {.program_id = pid, .node = node, .property = property, .value = value},
    };
}

// The `end_hold` of one token in `cancel_transform_pair`: only a live token is ended, and the
// result is ignored.
static void cancel_hold(struct engine *engine, struct hold_token token, double now_s) {
    bool ended = false;
    struct engine_error refusal = {};
    if (engine_has_hold(engine, token))
        engine_end_hold(engine, token, now_s, (struct hold_end){.kind = HOLD_END_CANCEL}, &ended, &refusal);
}

// runtime.rs:937-1292
bool runtime_apply_transform_event(struct program_id pid, struct gesture_id pan_id,
                                   struct gesture_id pinch_id, struct gesture_id_option rotate_id,
                                   const struct transform_program *program,
                                   struct active_transform_option *active, struct gesture_event ev,
                                   double now_s, const struct gesture_arena *arena, struct engine *engine,
                                   struct gesture_program_event_list *out, struct gesture_error *error) {
    bool is_pan = ev.gesture_id.value == pan_id.value;
    bool is_pinch = ev.gesture_id.value == pinch_id.value;
    bool is_rotate = rotate_id.some && ev.gesture_id.value == rotate_id.value.value;
    if (!is_pan && !is_pinch && !is_rotate)
        return true;
    struct engine_error refusal = {};
    enum gesture_event_kind kind = ev.kind;

    if (kind == GESTURE_EVENT_KIND_BEGAN && (!is_pinch || !active->some)) {
        if (!active->some) {
            if (!engine_value(engine, program->node, PROPERTY_PROPERTY_TRANSLATE).some)
                return unobserved_slot(error, program->node, PROPERTY_PROPERTY_TRANSLATE);
            if (!engine_value(engine, program->node, PROPERTY_PROPERTY_SCALE).some)
                return unobserved_slot(error, program->node, PROPERTY_PROPERTY_SCALE);
            struct transform_hold_option begun = {};
            if (!engine_begin_transform_hold(engine, program->node, now_s,
                                             (struct motion_property_value_x2_option){}, &begun, &refusal))
                return engine_refused(error, refusal);
            if (!begun.some)
                return unobserved_slot(error, program->node, PROPERTY_PROPERTY_TRANSLATE);
            struct transform_hold pair = begun.value;

            struct hold_token_option rotate_token = {};
            double r_deg = 0.0;
            if (rotate_id.some && engine_value(engine, program->node, PROPERTY_PROPERTY_ROTATE).some) {
                struct hold_start_option rotate = {};
                if (!engine_begin_hold(engine, program->node, PROPERTY_PROPERTY_ROTATE, now_s,
                                       (struct motion_property_value_option){}, &rotate, &refusal))
                    return engine_refused(error, refusal);
                if (rotate.some) {
                    rotate_token = (struct hold_token_option){true, rotate.value.token};
                    r_deg = rotate.value.value.x;
                }
            }

            struct motion_property_value t = pair.translate.value;
            double s = pair.scale.value.x;
            if (rotate_id.some)
                s = fmax(s, 1e-4);

            struct f64_x2 focal = program->center;
            if (ev.payload.kind == GESTURE_PAYLOAD_PAN) {
                focal = (struct f64_x2){{ev.payload.pan.x, ev.payload.pan.y}};
            } else if (ev.payload.kind == GESTURE_PAYLOAD_PINCH) {
                // The first move past slop already changes both span and midpoint.
                struct f64_x2_option anchor = gesture_arena_pinch_anchor(arena, pinch_id);
                focal = anchor.some ? anchor.value : ev.payload.pinch.focal;
            } else if (ev.payload.kind == GESTURE_PAYLOAD_ROTATE) {
                focal = ev.payload.rotate.focal;
            }
            double last_rotate_rad =
                ev.payload.kind == GESTURE_PAYLOAD_ROTATE ? ev.payload.rotate.rotation_rad : 0.0;

            active->some = true;
            active->value = (struct active_transform){
                .pair = pair,
                .rotate_token = rotate_token,
                .caught_translate = t,
                .anchor_focal = focal,
                .last_pinch_scale = 1.0,
                .last_rotate_rad = last_rotate_rad,
                .pan_active = is_pan,
                .pinch_active = is_pinch,
                .rotate_active = is_rotate,
                .cur_translate = (struct f64_x2){{t.x, t.y}},
                .cur_scale = s,
                .cur_rotate_deg = r_deg,
            };
            PUSH(out, transform_lifecycle(pid, program->node, PROPERTY_PROPERTY_TRANSLATE,
                                          GESTURE_EVENT_KIND_BEGAN, (struct motion_property_value_option){},
                                          false, (struct f64_x2){}));
            PUSH(out, transform_present(pid, program->node, PROPERTY_PROPERTY_TRANSLATE, t));
            PUSH(out, transform_present(pid, program->node, PROPERTY_PROPERTY_SCALE,
                                        motion_property_value_scalar(s)));
        } else {
            // A new pan or rotation starts from the current presentation.
            struct active_transform *a = &active->value;
            if (is_pan) {
                a->pan_active = true;
                if (ev.payload.kind == GESTURE_PAYLOAD_PAN) {
                    a->anchor_focal = (struct f64_x2){{ev.payload.pan.x, ev.payload.pan.y}};
                    a->last_pan_tr = ev.payload.pan.translation;
                }
            }
            if (is_rotate) {
                a->rotate_active = true;
                if (ev.payload.kind == GESTURE_PAYLOAD_ROTATE) {
                    a->anchor_focal = ev.payload.rotate.focal;
                    a->last_rotate_rad = ev.payload.rotate.rotation_rad;
                }
            }
        }
    } else if (kind == GESTURE_EVENT_KIND_BEGAN || kind == GESTURE_EVENT_KIND_CHANGED) {
        if (!active->some)
            return true;
        struct active_transform *a = &active->value;
        if (ev.payload.kind == GESTURE_PAYLOAD_PAN) {
            struct f64_x2 translation = ev.payload.pan.translation;
            double dx = translation.at[0] - a->last_pan_tr.at[0];
            double dy = translation.at[1] - a->last_pan_tr.at[1];
            a->last_pan_tr = translation;
            a->cur_translate.at[0] += dx;
            a->cur_translate.at[1] += dy;
            a->anchor_focal.at[0] += dx;
            a->anchor_focal.at[1] += dy;
        } else if (ev.payload.kind == GESTURE_PAYLOAD_PINCH) {
            // A pinch joining an active pan already has a scale relative to the original span. The
            // pan has moved the midpoint.
            struct f64_x2 focal = ev.payload.pinch.focal;
            double scale = ev.payload.pinch.scale;
            if (kind == GESTURE_EVENT_KIND_BEGAN) {
                a->pinch_active = true;
                a->anchor_focal = focal;
                a->last_pinch_scale = 1.0;
            }
            double ratio = fmax(scale / fmax(a->last_pinch_scale, 1e-6), 1e-6);
            a->last_pinch_scale = scale;
            double next_scale = 0.0;
            double k = 0.0;
            if (!rotate_id.some) {
                next_scale = clamp_f64(a->cur_scale * ratio, program->min_scale, program->max_scale);
                k = next_scale / a->cur_scale;
            } else {
                next_scale = program_scale_rubber_band(
                    program_scale_rubber_band_inv(a->cur_scale, program->min_scale, program->max_scale,
                                                  program->scale_resistance)
                        * ratio,
                    program->min_scale, program->max_scale, program->scale_resistance);
                k = next_scale / fmax(a->cur_scale, 1e-6);
            }
            // Focal-point coupling using post-rubber-band scale ratio k.
            double fx = focal.at[0] - program->center.at[0];
            double fy = focal.at[1] - program->center.at[1];
            double afx = a->anchor_focal.at[0] - program->center.at[0];
            double afy = a->anchor_focal.at[1] - program->center.at[1];
            a->cur_translate = (struct f64_x2){
                {fx - k * (afx - a->cur_translate.at[0]), fy - k * (afy - a->cur_translate.at[1])}};
            a->cur_scale = next_scale;
            a->anchor_focal = focal;
        } else if (ev.payload.kind == GESTURE_PAYLOAD_ROTATE) {
            struct f64_x2 focal = ev.payload.rotate.focal;
            double rotation_rad = ev.payload.rotate.rotation_rad;
            double d_rad = rotation_rad - a->last_rotate_rad;
            a->last_rotate_rad = rotation_rad;
            a->cur_rotate_deg += d_rad * (180.0 / PI_F64);
            double fx = focal.at[0] - program->center.at[0];
            double fy = focal.at[1] - program->center.at[1];
            double sin_r = sin(d_rad);
            double cos_r = cos(d_rad);
            double vx = a->cur_translate.at[0] - fx;
            double vy = a->cur_translate.at[1] - fy;
            a->cur_translate = (struct f64_x2){{fx + vx * cos_r - vy * sin_r, fy + vx * sin_r + vy * cos_r}};
            if (a->rotate_token.some) {
                struct motion_property_value r_val = motion_property_value_scalar(a->cur_rotate_deg);
                bool updated = false;
                if (!engine_update_hold(engine, a->rotate_token.value, now_s, r_val, &updated, &refusal))
                    return engine_refused(error, refusal);
                PUSH(out, transform_present(pid, program->node, PROPERTY_PROPERTY_ROTATE, r_val));
            }
        }
        struct motion_property_value t_val = motion_property_value_four(
            a->cur_translate.at[0], a->cur_translate.at[1], a->caught_translate.z, a->caught_translate.w);
        struct motion_property_value s_val = motion_property_value_scalar(a->cur_scale);
        bool updated = false;
        if (!engine_update_transform_hold(engine, a->pair, now_s,
                                          (struct motion_property_value_x2){{t_val, s_val}}, &updated,
                                          &refusal))
            return engine_refused(error, refusal);
        PUSH(out, transform_present(pid, program->node, PROPERTY_PROPERTY_TRANSLATE, t_val));
        PUSH(out, transform_present(pid, program->node, PROPERTY_PROPERTY_SCALE, s_val));
    } else if (kind == GESTURE_EVENT_KIND_ENDED) {
        if (!active->some)
            return true;
        struct active_transform *live = &active->value;
        if (is_pan)
            live->pan_active = false;
        if (is_pinch)
            live->pinch_active = false;
        if (is_rotate)
            live->rotate_active = false;
        if (live->pan_active || live->pinch_active || live->rotate_active)
            return true;
        struct active_transform a = TAKE(active).value;

        struct hold_token t_tok = a.pair.translate.token;
        struct hold_token s_tok = a.pair.scale.token;
        struct motion_property_value tv =
            program_clamp_velocity(or_zero(engine_hold_velocity(engine, t_tok, now_s)));
        struct motion_property_value sv =
            program_clamp_velocity(or_zero(engine_hold_velocity(engine, s_tok, now_s)));
        double clamped_scale = clamp_f64(a.cur_scale, program->min_scale, program->max_scale);
        double tx = a.cur_translate.at[0];
        double ty = a.cur_translate.at[1];
        if (program->pan_bounds.some) {
            tx = clamp_f64(tx, program->pan_bounds.value.at[0], program->pan_bounds.value.at[1]);
            ty = clamp_f64(ty, program->pan_bounds.value.at[2], program->pan_bounds.value.at[3]);
        }
        struct motion_property_value_option target_opt =
            engine_target(engine, program->node, PROPERTY_PROPERTY_TRANSLATE);
        struct motion_property_value base_t = target_opt.some ? target_opt.value : a.caught_translate;
        struct motion_property_value target_t = motion_property_value_four(tx, ty, base_t.z, base_t.w);
        struct motion_property_value target_s = motion_property_value_scalar(clamped_scale);

        if (!engine_advance(engine, now_s, &refusal))
            return engine_refused(error, refusal);
        if (engine_has_hold(engine, t_tok)) {
            struct change translate = {
                .node = program->node, .property = PROPERTY_PROPERTY_TRANSLATE, .value = target_t};
            if (!engine_observe(engine, translate, &refusal))
                return engine_refused(error, refusal);
            bool ended = false;
            struct hold_end release = {.kind = HOLD_END_RELEASE,
                                       .release = {.velocity = motion_property_value_new(tv.x, tv.y)}};
            if (!engine_end_hold_with_fallback(engine, t_tok, now_s, release, program->spring, &ended,
                                               &refusal))
                return engine_refused(error, refusal);
        }
        if (engine_has_hold(engine, s_tok)) {
            struct change scale = {
                .node = program->node, .property = PROPERTY_PROPERTY_SCALE, .value = target_s};
            if (!engine_observe(engine, scale, &refusal))
                return engine_refused(error, refusal);
            bool ended = false;
            struct hold_end release = {.kind = HOLD_END_RELEASE,
                                       .release = {.velocity = motion_property_value_scalar(sv.x)}};
            if (!engine_end_hold_with_fallback(engine, s_tok, now_s, release, program->spring, &ended,
                                               &refusal))
                return engine_refused(error, refusal);
        }
        if (a.rotate_token.some && engine_has_hold(engine, a.rotate_token.value)) {
            struct hold_token r_tok = a.rotate_token.value;
            struct motion_property_value rv =
                program_clamp_velocity(or_zero(engine_hold_velocity(engine, r_tok, now_s)));
            struct change rotate = {.node = program->node,
                                    .property = PROPERTY_PROPERTY_ROTATE,
                                    .value = motion_property_value_scalar(a.cur_rotate_deg)};
            if (!engine_observe(engine, rotate, &refusal))
                return engine_refused(error, refusal);
            bool ended = false;
            struct hold_end release = {.kind = HOLD_END_RELEASE,
                                       .release = {.velocity = motion_property_value_scalar(rv.x)}};
            if (!engine_end_hold_with_fallback(engine, r_tok, now_s, release, program->spring, &ended,
                                               &refusal))
                return engine_refused(error, refusal);
        }
        PUSH(out,
             transform_lifecycle(pid, program->node, PROPERTY_PROPERTY_TRANSLATE, GESTURE_EVENT_KIND_ENDED,
                                 (struct motion_property_value_option){true, target_t}, true,
                                 (struct f64_x2){{tv.x, tv.y}}));
        PUSH(out, transform_lifecycle(pid, program->node, PROPERTY_PROPERTY_SCALE, GESTURE_EVENT_KIND_ENDED,
                                      (struct motion_property_value_option){true, target_s}, true,
                                      (struct f64_x2){{sv.x, 0.0}}));
        struct gesture_commit commit = {
            .node = program->node,
            .kind = {.kind = GESTURE_COMMIT_KIND_TRANSFORM_RELEASE,
                     .transform_release =
                         {.x = tx, .y = ty, .scale = clamped_scale, .vx = tv.x, .vy = tv.y, .vscale = sv.x}},
        };
        if (gesture_commit_is_valid(&commit))
            PUSH(out,
                 ((struct gesture_program_event){.kind = GESTURE_PROGRAM_EVENT_COMMIT, .commit = commit}));
    } else {
        if (!active->some)
            return true;
        struct active_transform taken = TAKE(active).value;
        runtime_cancel_transform_pair(engine, taken.pair, taken.rotate_token, now_s);
        PUSH(out, runtime_cancelled_event(pid, program->node, PROPERTY_PROPERTY_TRANSLATE));
    }
    return true;
}

// runtime.rs:1294-1304
struct gesture_program_event runtime_cancelled_event(struct program_id program_id, uint64_t node,
                                                     enum property_property property) {
    return transform_lifecycle(program_id, node, property, GESTURE_EVENT_KIND_CANCELLED,
                               (struct motion_property_value_option){}, false, (struct f64_x2){});
}

// runtime.rs:1306-1323
void runtime_cancel_transform_pair(struct engine *engine, struct transform_hold pair,
                                   struct hold_token_option rotate_token, double now_s) {
    cancel_hold(engine, pair.translate.token, now_s);
    cancel_hold(engine, pair.scale.token, now_s);
    if (rotate_token.some)
        cancel_hold(engine, rotate_token.value, now_s);
}

// runtime.rs:1325-1359
void runtime_emit_companions(struct program_id pid, const struct single_program *program,
                             double primary_scalar, double now_s, struct engine *engine,
                             struct gesture_program_event_list *out) {
    EACH (c, program->companions) {
        double mapped = range_map_eval(c->map, primary_scalar);
        struct f64_option_f64_option_pair floors = program_domain_floors(c->property);
        if (floors.first.some)
            mapped = fmax(mapped, floors.first.value);
        if (floors.second.some)
            mapped = fmin(mapped, floors.second.value);
        struct motion_property_value val = motion_property_value_scalar(mapped);
        if (engine_value(engine, c->node, c->property).some) {
            struct engine_error refusal = {};
            engine_advance(engine, now_s, &refusal);
            struct change change = {.node = c->node, .property = c->property, .value = val};
            engine_observe(engine, change, &refusal);
        }
        PUSH(out, transform_present(pid, c->node, c->property, val));
    }
}

// runtime.rs:1361-1381
struct f64_x2 runtime_extract_channel_input(enum input_channel channel, enum property_property property,
                                            struct gesture_payload payload) {
    if (payload.kind == GESTURE_PAYLOAD_PAN) {
        if (channel == INPUT_CHANNEL_PAN_X)
            return (struct f64_x2){{payload.pan.translation.at[0], 0.0}};
        if (channel == INPUT_CHANNEL_PAN_Y)
            return (struct f64_x2){{payload.pan.translation.at[1], 0.0}};
        if (channel == INPUT_CHANNEL_PAN_XY)
            return payload.pan.translation;
    } else if (payload.kind == GESTURE_PAYLOAD_PINCH) {
        if (channel == INPUT_CHANNEL_PINCH_SCALE)
            return (struct f64_x2){{payload.pinch.scale - 1.0, 0.0}};
    } else if (payload.kind == GESTURE_PAYLOAD_ROTATE) {
        if (channel == INPUT_CHANNEL_ROTATE_RADIANS) {
            double v = property == PROPERTY_PROPERTY_ROTATE ? payload.rotate.rotation_rad * (180.0 / PI_F64)
                                                            : payload.rotate.rotation_rad;
            return (struct f64_x2){{v, 0.0}};
        }
    }
    return (struct f64_x2){};
}

// runtime.rs:1383-1389
double runtime_read_bound_scalar(enum property_property property, enum input_channel channel,
                                 struct motion_property_value value) {
    if (property == PROPERTY_PROPERTY_TRANSLATE && channel == INPUT_CHANNEL_PAN_Y)
        return value.y;
    return value.x;
}

// runtime.rs:1391-1402
struct motion_property_value runtime_patch_bound_scalar(enum property_property property,
                                                        enum input_channel channel,
                                                        struct motion_property_value base, double scalar) {
    if (property == PROPERTY_PROPERTY_TRANSLATE && channel == INPUT_CHANNEL_PAN_Y)
        return motion_property_value_four(base.x, scalar, base.z, base.w);
    if (property == PROPERTY_PROPERTY_TRANSLATE)
        return motion_property_value_four(scalar, base.y, base.z, base.w);
    return motion_property_value_scalar(scalar);
}
