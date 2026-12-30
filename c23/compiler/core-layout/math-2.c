// engine/core-layout/src/math.rs
#include "core-layout.h"

// Rust `f64 as i32`: truncates toward zero, saturates, and NaN is 0.
static int32_t math_truncate_i32(double v) {
    if (isnan(v))
        return 0;
    if (v >= 2147483647.0)
        return INT32_MAX;
    if (v <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)v;
}

// math.rs:556-597
struct length_value_option math_eval_ops(struct math_op_list ops, uint16_t root, struct math_env env,
                                         bool signed_,
                                         struct calc_id (*intern_calc)(void *context, struct calc_value),
                                         void *context) {
    if (root >= ops.count)
        return (struct length_value_option){};
    struct math_op op = ops.at[root];
    switch (op.kind) {
    case MATH_OP_AUTO:
        return (struct length_value_option){true, {.kind = LENGTH_VALUE_AUTO}};
    case MATH_OP_POINTS:
        return math_clamp_px(op.points, signed_);
    case MATH_OP_PERCENT: {
        double scaled = (double)op.percent * 100.0;
        int32_t bp = math_truncate_i32(scaled + (scaled >= 0.0 ? 0.5 : -0.5));
        if ((float)((double)bp / 100.0) == op.percent)
            return (struct length_value_option){
                true,
                {.kind = LENGTH_VALUE_AUTHORED_PERCENT,
                 .authored_percent = authored_percentage_from_basis_points(bp)}};
        return (struct length_value_option){true,
                                            {.kind = LENGTH_VALUE_PERCENT, .percent = op.percent / 100.0f}};
    }
    case MATH_OP_CALC: {
        if (op.calc.percent == 0.0f)
            return math_expression(ops, root, &env, signed_, intern_calc, context);
        struct calc_expression expr = math_linear(op.calc.percent, op.calc.pixels);
        struct calc_value val = {.kind = CALC_VALUE_LINEAR, .linear = expr};
        if (!signed_) {
            struct calc_value zero = {.kind = CALC_VALUE_LINEAR};
            struct calc_value_list args = LIST_OF(struct calc_value_list, zero, val);
            struct slice error = {};
            if (!calc_value_own_compare(CALC_FUNCTION_MAX, args, &val, &error))
                return (struct length_value_option){};
        }
        return (struct length_value_option){true,
                                            {.kind = LENGTH_VALUE_CALC, .calc = intern_calc(context, val)}};
    }
    case MATH_OP_VIEWPORT:
        return math_clamp_px(math_vp_basis(op.viewport.unit, math_env_deref(&env)->viewport)
                                 * op.viewport.value / 100.0f,
                             signed_);
    default:
        return math_expression(ops, root, &env, signed_, intern_calc, context);
    }
}

// Check that a `MathOp` subtree is pure-scalar, dimensionally valid, and within `CalcValue`'s
// 64-node cap so `expression` can run `eval_scalar` directly without heap allocations.
// math.rs:601-663
struct i8_size_pair_option math_scalar_check(struct math_op_list ops, uint16_t idx, bool *percent) {
    const size_t max_nodes = 64;
    if (idx >= ops.count)
        return (struct i8_size_pair_option){};
    struct math_op op = ops.at[idx];
    bool zero = (op.kind == MATH_OP_PERCENT && op.percent == 0.0f)
                || (op.kind == MATH_OP_PERCENT_F64 && op.percent_f64 == 0.0)
                || (op.kind == MATH_OP_CALC && op.calc.percent == 0.0f);
    if (zero) {
        *percent = true;
        return (struct i8_size_pair_option){true, {1, 1}};
    }
    switch (op.kind) {
    case MATH_OP_PERCENT:
    case MATH_OP_PERCENT_F64:
    case MATH_OP_CALC:
    case MATH_OP_TITLE_BAR:
    case MATH_OP_AUTO:
        return (struct i8_size_pair_option){};
    case MATH_OP_NUMBER:
        return (struct i8_size_pair_option){true, {0, 1}};
    case MATH_OP_INPUT:
        return math_scalar_check(ops, op.input, percent);
    case MATH_OP_NEGATE:
    case MATH_OP_INVERT: {
        uint16_t idx_inner = op.kind == MATH_OP_INVERT ? op.invert : op.negate;
        struct i8_size_pair_option inner = math_scalar_check(ops, idx_inner, percent);
        if (!inner.some)
            return (struct i8_size_pair_option){};
        int8_t pow = inner.value.first;
        size_t nodes = inner.value.second;
        if (op.kind == MATH_OP_INVERT) {
            if (pow == INT8_MIN)
                return (struct i8_size_pair_option){};
            pow = (int8_t)-pow;
        }
        if (nodes > max_nodes - 2)
            return (struct i8_size_pair_option){};
        return (struct i8_size_pair_option){true, {pow, nodes + 2}};
    }
    case MATH_OP_SUM:
    case MATH_OP_PRODUCT:
    case MATH_OP_MIN:
    case MATH_OP_MAX: {
        uint16_t s = op.sum.first;
        uint16_t l = op.sum.second;
        uint32_t end = (uint32_t)s + l;
        if (end > UINT16_MAX || end <= s)
            return (struct i8_size_pair_option){};
        bool mul = op.kind == MATH_OP_PRODUCT;
        bool cmp = op.kind == MATH_OP_MIN || op.kind == MATH_OP_MAX;
        struct i8_size_pair_option first = math_scalar_check(ops, s, percent);
        if (!first.some)
            return (struct i8_size_pair_option){};
        int8_t pow = first.value.first;
        size_t nodes = first.value.second + (size_t)cmp;
        for (uint32_t i = (uint32_t)s + 1; i < end; i++) {
            struct i8_size_pair_option arm = math_scalar_check(ops, (uint16_t)i, percent);
            if (!arm.some)
                return (struct i8_size_pair_option){};
            if (mul) {
                int sum = pow + arm.value.first;
                if (sum < INT8_MIN || sum > INT8_MAX)
                    return (struct i8_size_pair_option){};
                pow = (int8_t)sum;
            } else if (pow != arm.value.first) {
                return (struct i8_size_pair_option){};
            }
            nodes = nodes + arm.value.second + (size_t)!cmp;
            if (nodes > max_nodes)
                return (struct i8_size_pair_option){};
        }
        if (nodes > max_nodes)
            return (struct i8_size_pair_option){};
        return (struct i8_size_pair_option){true, {pow, nodes}};
    }
    case MATH_OP_CLAMP: {
        uint16_t arms[2] = {op.clamp.first, op.clamp.third};
        struct i8_size_pair_option val = math_scalar_check(ops, op.clamp.second, percent);
        if (!val.some)
            return (struct i8_size_pair_option){};
        int8_t pow = val.value.first;
        size_t nodes = val.value.second;
        for (uint32_t k = 0; k < 2; k++) {
            if (arms[k] == UINT16_MAX)
                continue;
            struct i8_size_pair_option arm = math_scalar_check(ops, arms[k], percent);
            if (!arm.some || arm.value.first != pow)
                return (struct i8_size_pair_option){};
            nodes = nodes + arm.value.second;
        }
        nodes = nodes + (size_t)(arms[0] != UINT16_MAX || arms[1] != UINT16_MAX);
        if (nodes > max_nodes)
            return (struct i8_size_pair_option){};
        return (struct i8_size_pair_option){true, {pow, nodes}};
    }
    default:
        return (struct i8_size_pair_option){true, {1, 1}};
    }
}

// Evaluate all terms before narrowing a length or clamping a size.
// math.rs:666-705
struct length_value_option math_expression(struct math_op_list ops, uint16_t root, const struct math_env *env,
                                           bool signed_,
                                           struct calc_id (*intern_calc)(void *context, struct calc_value),
                                           void *context) {
    struct math_op_option op = math_operation(ops, root, env);
    if (!op.some)
        return (struct length_value_option){};
    struct f64_option_option leaf = math_px_leaf(op.value, env);
    if (leaf.some) {
        if (!leaf.value.some)
            return (struct length_value_option){};
        return math_clamp_px(math_narrow_px(leaf.value.value), signed_);
    }
    bool percent = false;
    if (math_scalar_check(ops, root, &percent).some) {
        struct f64_option scalar = math_eval_scalar(ops, root, env);
        if (!scalar.some)
            return (struct length_value_option){};
        float px = math_narrow_px(scalar.value);
        if (percent) {
            struct calc_expression value = {
                .px = signed_ ? px : fmaxf(px, 0.0f),
                .percent = authored_percentage_from_basis_points(0),
            };
            struct calc_value linear = {.kind = CALC_VALUE_LINEAR, .linear = value};
            return (struct length_value_option){
                true, {.kind = LENGTH_VALUE_CALC, .calc = intern_calc(context, linear)}};
        }
        return math_clamp_px(px, signed_);
    }
    struct calc_value_option calc = math_eval_calc(ops, root, env);
    if (!calc.some)
        return (struct length_value_option){};
    if (!calc_value_reads_basis(&calc.value)) {
        struct f64_option scalar = math_eval_scalar(ops, root, env);
        if (!scalar.some)
            return (struct length_value_option){};
        return math_clamp_px(math_narrow_px(scalar.value), signed_);
    }
    struct calc_value val = calc.value;
    if (!signed_) {
        struct calc_value zero = {.kind = CALC_VALUE_LINEAR};
        struct calc_value_list args = LIST_OF(struct calc_value_list, zero, calc.value);
        struct slice error = {};
        if (!calc_value_own_compare(CALC_FUNCTION_MAX, args, &val, &error))
            return (struct length_value_option){};
    }
    return (struct length_value_option){true, {.kind = LENGTH_VALUE_CALC, .calc = intern_calc(context, val)}};
}

// math.rs:737-751
struct f64_option math_line_height(const struct text_source *source, struct font_size font) {
    struct f32_option leading = font_size_leading(font);
    struct f32_option_f32_pair line_room =
        leading.some ? named_line_and_room(leading.value) : (struct f32_option_f32_pair){};
    double room = line_room.second;
    if (line_room.first.some)
        return (struct f64_option){true, (double)line_room.first.value + room};
    struct measure_font measure = {.size = font};
    struct text_measurer *measurer = text_source_deref(source);
    struct measurement_f32_x3_option_pair out = {};
    struct core_fault error = {};
    if (!measurer->unwrapped(measurer->self, TEXT("0"), measure, INT32_MAX, &out, &error))
        return (struct f64_option){};
    double height = out.second.some ? (double)out.second.value.at[1] : (double)out.first.height / 64.0;
    return (struct f64_option){true, height + room};
}

// math.rs:755-763
bool math_with_lines(struct layout_driver *driver, struct layout_driver **out, struct slice *error) {
    (void)error;
    if (driver->kind == ANY_CORE_LAYOUT_DRIVER) {
        struct core_layout_driver *inner = driver->self;
        if (inner->math)
            inner->math->lines = math_line_height;
    }
    *out = driver;
    return true;
}

// math.rs:771-790
static struct box_math *math_linked(
    struct core_layout_driver *self,
    struct length_value_option (*resolver)(uint32_t, struct math_env, bool,
                                           struct calc_id (*)(void *context, struct calc_value), void *)) {
    struct slot_id_set nodes = {};
    struct u128_node_meta_box_pair_list entries = layout_pages_pages_node_meta_box_iter(&self->nodes);
    EACH (entry, entries) {
        if (entry->second->key.some && math_has_math(entry->second->style))
            slot_id_set_add(&nodes, (struct slot_id){.slot = (uint32_t)entry->first,
                                                     .generation = (uint32_t)(entry->first >> 32)});
    }
    return BOX((struct box_math){.resolve = resolver, .root = body_font_default(), .nodes = nodes});
}

// math.rs:767-803
bool math_with_math(
    struct layout_driver *driver,
    struct length_value_option (*resolver)(uint32_t, struct math_env, bool,
                                           struct calc_id (*)(void *context, struct calc_value), void *),
    struct layout_driver **out, struct slice *error) {
    (void)error;
    if (driver->kind == ANY_CORE_LAYOUT_DRIVER) {
        struct core_layout_driver *inner = driver->self;
        inner->math = math_linked(inner, resolver);
        layout_job_share_calculations(
            live_job_simple_tree_layout_releases_deref(driver_job_deref(&inner->job)));
    } else if (driver->kind == ANY_TERMINAL_LAYOUT_DRIVER) {
        struct core_layout_driver *inner = &((struct terminal_layout_driver *)driver->self)->value;
        inner->math = math_linked(inner, resolver);
        layout_job_share_calculations(
            live_job_simple_tree_layout_releases_deref(driver_job_deref(&inner->job)));
    }
    *out = driver;
    return true;
}

static bool math_is_math(struct value_style_value value) {
    return value.kind == VALUE_STYLE_VALUE_MATH || value.kind == VALUE_STYLE_VALUE_MATH_PX;
}

static bool math_any(const struct value_style_value *values, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (math_is_math(values[i]))
            return true;
    }
    return false;
}

// math.rs:805-815
bool math_has_math(const struct computed_style *style) {
    if (math_is_math(style->width) || math_is_math(style->height) || math_is_math(style->flex_basis))
        return true;
    for (uint32_t i = 0; i < 2; i++) {
        if (math_any(style->limits.at[i].at, 2))
            return true;
    }
    return math_any(style->insets.at, 4) || math_any(style->padding.at, 4) || math_any(style->margin.at, 4)
           || math_any(style->gap.at, 2);
}

struct math_line_context {
    const struct text_source *measurer;
    struct font_size font;
};

static struct f64_option math_line_context_height(void *context) {
    const struct math_line_context *line = context;
    return math_line_height(line->measurer, line->font);
}

static struct calc_id math_intern_calc(void *context, struct calc_value value) {
    struct core_layout_driver *self = context;
    return layout_job_intern_calc_value(
        live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)), value);
}

static bool math_invalid_plan(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
    return false;
}

// math.rs:818-903
bool core_layout_driver_resolve_before_extension(struct core_layout_driver *self, struct u32_f64_pair arg1,
                                                 bool signed_, struct length_value initial,
                                                 struct size_option padding, struct i32_x4 by,
                                                 struct length_value_i32_option_pair *out,
                                                 struct core_fault *error) {
    struct box_math *math = self->math;
    if (!math) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    struct f32_x2 vp = core_layout_driver_viewport_px(self);
    struct env_layout_env env = {};
    if (self->env) {
        env = *self->env;
        if (!(env.viewport.at[0] > 0.0f && env.viewport.at[1] > 0.0f))
            env.viewport = vp;
    } else {
        env = env_layout_env_default();
        for (uint32_t i = 0; i < 4; i++)
            env.safe_area.at[i] = (float)self->safe_area.at[i] / 64.0f;
        env.viewport = vp;
    }
    struct inset_reads read = {};
    struct slot_id_option slot = {};
    if (self->math_slot.some)
        slot = (struct slot_id_option){true, self->math_slot.value.first};
    const struct depths *reader = nullptr;
    if (slot.some && self->observations)
        reader = slot_id_depths_map_get(self->observations->readers, slot.value);
    struct i32_x5 local = reader ? reader->insets : (struct i32_x5){};
    if (by.at[0] != 0 || by.at[1] != 0 || by.at[2] != 0 || by.at[3] != 0) {
        for (uint32_t i = 0; i < 4; i++) {
            int32_t kept = local.at[i] - by.at[i];
            local.at[i] = kept > 0 ? kept : 0;
        }
        int32_t kept = local.at[4] - by.at[2];
        local.at[4] = kept > 0 ? kept : 0;
    }
    struct math_line_context line_context = {self->measurer, math->font.value};
    struct math_env input = {
        .document = &env,
        .input_px = arg1.second,
        .root_font = body_font_points(math->root),
        .line = math->lines && math->font.some ? math_line_context_height : nullptr,
        .line_context = &line_context,
        .local = local,
        .regional = reader ? reader->regions : nullptr,
        .extension = by,
        .pane = slot.some && self->observations
                    ? slot_id_pane_query_map_get(self->observations->queries, slot.value)
                    : nullptr,
        .rtl = self->math_slot.some && self->math_slot.value.second,
        .read = &read,
    };
    struct length_value_option resolved = math->resolve(arg1.first, input, signed_, math_intern_calc, self);
    struct inset_reads sources = read;
    if (sources.container) {
        if (!slot.some)
            return math_invalid_plan(error);
        core_layout_driver_observe_query(self, slot.value);
    }
    if (sources.local_edges != 0 || sources.region_edges != 0) {
        if (!slot.some)
            return math_invalid_plan(error);
        self->inset_changes.reads |= sources.local_edges;
        core_layout_driver_observe_reader(self, slot.value, sources.region_edges != 0, sources.view_edges);
    }
    int32_t limit = 0;
    bool matched = false;
    if (padding.some) {
        size_t edge = padding.value;
        uint32_t bit = 1u << edge;
        matched = ((sources.local_edges | sources.window | sources.region_edges) & bit) != 0;
        if ((sources.window & bit) != 0)
            limit = self->safe_area.at[edge];
        if ((sources.local_edges & bit) != 0 && local.at[edge] > limit)
            limit = local.at[edge];
        // The part beyond the safe band is an ordinary layout margin.
        int32_t credit =
            sources.region_credit.at[edge] < local.at[edge] ? sources.region_credit.at[edge] : local.at[edge];
        if (credit > limit)
            limit = credit;
        if (edge == 2 && (sources.local_edges & (1u << 4)) != 0) {
            matched = true;
            if (local.at[4] > limit)
                limit = local.at[4];
        }
    }
    out->first = resolved.some ? resolved.value : initial;
    out->second = (struct i32_option){matched, limit};
    return true;
}

// math.rs:905-910
struct f32_x2 core_layout_driver_viewport_px(struct core_layout_driver *self) {
    return (struct f32_x2){
        {(float)self->viewport_space.width / 64.0f, (float)self->viewport_space.height / 64.0f}};
}

// math.rs:912-923
bool core_layout_driver_update_safe_area(struct core_layout_driver *self, struct i32_x4 values,
                                         struct core_fault *error) {
    struct f32_x4 safe_area = {};
    for (uint32_t i = 0; i < 4; i++)
        safe_area.at[i] = (float)values.at[i] / 64.0f;
    struct env_layout_env env = {};
    if (self->env) {
        env = *self->env;
        env.safe_area = safe_area;
    } else {
        env = env_layout_env_default();
        env.safe_area = safe_area;
        env.viewport = core_layout_driver_viewport_px(self);
    }
    return core_layout_driver_update_env(self, &env, error);
}

// math.rs:925-939
void core_layout_driver_set_math_tracked(struct core_layout_driver *self, struct slot_id slot, bool present) {
    if (!self->math)
        return;
    bool changed =
        present ? slot_id_set_add(&self->math->nodes, slot) : slot_id_set_remove(&self->math->nodes, slot);
    if (changed && !present) {
        // A shared fixed style skips conversion, including its padding read.
        core_layout_driver_record_padding(self, slot, (struct i32_option_x4){});
    }
    if (changed && self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){.kind = DRIVER_UNDO_MATH_READER, .math_reader = {slot, !present}});
}

// math.rs:943-951
bool core_layout_driver_track_math(struct core_layout_driver *self, struct slot_id slot,
                                   const struct computed_style *style) {
    bool present = self->math && math_has_math(style);
    core_layout_driver_set_math_tracked(self, slot, present);
    if (present && self->math->lines)
        self->math->font = (struct font_size_option){true, points_font_size(LAYOUT_KIND_TEXT, style)};
    return present;
}

// math.rs:954-960
void core_layout_driver_restyle_lines(struct core_layout_driver *self) {
    if (self->math && self->math->lines) {
        // These styles solved before, and a face changes nothing that can refuse one.
        struct core_fault error = {};
        core_layout_driver_restyle_math_nodes(self, &error);
    }
}

// math.rs:962-966
void core_layout_driver_commit_math(struct core_layout_driver *self) {
    if (self->math)
        self->math->before = (struct body_font_option){};
}

// math.rs:968-974
void core_layout_driver_rollback_math(struct core_layout_driver *self) {
    if (!self->math)
        return;
    struct body_font_option before = TAKE(&self->math->before);
    if (before.some)
        self->math->root = before.value;
}

// math.rs:976-989
bool core_layout_driver_update_root_font(struct core_layout_driver *self, struct body_font root, bool *out,
                                         struct core_fault *error) {
    if (!self->math || body_font_equal(self->math->root, root)) {
        *out = false;
        return true;
    }
    if (self->txn_active && !self->math->before.some)
        self->math->before = (struct body_font_option){true, self->math->root};
    self->math->root = root;
    if (!core_layout_driver_restyle_math_nodes(self, error))
        return false;
    *out = true;
    return true;
}

// math.rs:991-1009
bool core_layout_driver_update_env(struct core_layout_driver *self, const struct env_layout_env *next,
                                   struct core_fault *error) {
    struct i32_x4_option units = env_layout_env_safe_area_units(next);
    if (!units.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    bool env_changed = !self->env || !env_layout_env_equal(self->env, next);
    bool safe_changed = !i32_x4_equal(&self->safe_area, &units.value);
    if (!env_changed && !safe_changed)
        return true;
    if (self->txn_active) {
        if (!self->safe_area_before.some)
            self->safe_area_before = (struct i32_x4_option){true, self->safe_area};
        if (!self->env_before.some)
            self->env_before = (struct env_layout_env_box_option){
                true, self->env ? BOX(env_layout_env_clone(self->env)) : nullptr};
    }
    self->safe_area = units.value;
    self->env = BOX(*next);
    return core_layout_driver_restyle_math_nodes(self, error);
}

// math.rs:1011-1020
bool core_layout_driver_restyle_math_nodes(struct core_layout_driver *self, struct core_fault *error) {
    if (!self->math || !self->math->nodes.count)
        return true;
    struct slot_id_set slots = COPY(self->math->nodes);
    for (uint32_t i = 0; i < slots.count; i++) {
        bool changed = false;
        if (!core_layout_driver_restyle_slot(self, slots.at[i], &changed, error))
            return false;
    }
    return true;
}
