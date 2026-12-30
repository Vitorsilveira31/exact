// engine/core-layout/src/math.rs
#include "core-layout.h"

#define MAX_CALC_PX 33554432.0

static void math_env_mark_font(const struct math_env *self,
                               void (*f)(void *context, struct font_calculation *), void *context);
static void math_env_mark_read(const struct math_env *self, void (*f)(void *context, struct inset_reads *),
                               void *context);
static double math_env_viewport_length(const struct math_env *self, enum viewport_axis axis, double amount);
static struct f64_option math_env_font_percent(const struct math_env *self, double amount);
static double math_env_container_length(const struct math_env *self, enum viewport_axis axis, double n);
static struct f64_option math_env_window_edge(const struct math_env *self, uint8_t edge);
static struct f64_option math_env_window_region(const struct math_env *self, uint8_t region, uint8_t edge);
static struct f64_option math_env_window_inset(const struct math_env *self, bool screen, uint8_t edge,
                                               struct f32_option fallback);
static struct calc_expression_option math_env_title_bar(const struct math_env *self, uint8_t var,
                                                        struct f32_f32_pair_option fallback);
static struct f64_option math_env_region_depth(const struct math_env *self, uint8_t region, uint8_t edge);
static struct f64_option math_segment_wide(const struct env_layout_env *env, uint8_t var, uint8_t x,
                                           uint8_t y);
static double math_pick_f64(double a, double b, bool max);
static struct calc_value math_linear_px(double px);
static struct math_op_option math_op_at(struct math_op_list ops, uint32_t idx);
static struct calc_value_option math_binary(enum calc_operator op, struct calc_value left,
                                            struct calc_value right);
static struct calc_value_option math_compare(enum calc_function function, struct calc_value_list args);

struct region_mark {
    uint8_t region;
    uint8_t edge;
    int32_t value;
};

static void mark_font_viewport(void *context, struct font_calculation *reads) {
    (void)context;
    reads->reads_viewport = true;
}

static void mark_font_root(void *context, struct font_calculation *reads) {
    (void)context;
    reads->reads_root = true;
}

static void mark_font_parent(void *context, struct font_calculation *reads) {
    (void)context;
    reads->reads_parent = true;
}

static void mark_read_container(void *context, struct inset_reads *reads) {
    (void)context;
    reads->container = true;
}

static void mark_read_window(void *context, struct inset_reads *reads) {
    reads->window |= (uint8_t)(1u << *(const uint8_t *)context);
}

static void mark_read_local(void *context, struct inset_reads *reads) {
    reads->local_edges |= (uint8_t)(1u << *(const uint8_t *)context);
}

static void mark_read_region(void *context, struct inset_reads *reads) {
    const struct region_mark *m = context;
    int32_t credit = reads->region_credit.at[m->edge];
    reads->region_credit.at[m->edge] = credit > m->value ? credit : m->value;
    reads->region_edges |= (uint8_t)(1u << m->edge);
    if (m->region != 0)
        reads->view_edges |= (uint16_t)(1u << (4 * (m->region - 1) + m->edge));
}

// math.rs:38-52
struct math_env math_env_from_env_layout_env_ref(const struct env_layout_env *document) {
    return (struct math_env){
        .document = document,
        .root_font = body_font_points(body_font_default()),
    };
}

// math.rs:57-59
const struct env_layout_env *math_env_deref(const struct math_env *self) {
    return self->document;
}

// math.rs:75-81
static void math_env_mark_font(const struct math_env *self,
                               void (*f)(void *context, struct font_calculation *), void *context) {
    if (self->font.some)
        f(context, self->font.value.second);
}

// math.rs:83-89
static void math_env_mark_read(const struct math_env *self, void (*f)(void *context, struct inset_reads *),
                               void *context) {
    if (self->read)
        f(context, self->read);
}

// math.rs:91-94
static double math_env_viewport_length(const struct math_env *self, enum viewport_axis axis, double amount) {
    math_env_mark_font(self, mark_font_viewport, nullptr);
    return (double)math_vp_basis(axis, self->document->viewport) * amount / 100.;
}

// math.rs:96-99
double math_env_rem(const struct math_env *self, double amount) {
    math_env_mark_font(self, mark_font_root, nullptr);
    return (double)self->root_font * amount;
}

// math.rs:101-109
static struct f64_option math_env_font_percent(const struct math_env *self, double amount) {
    // The scalar path retains an authored zero percentage on the result.
    if (!self->font.some && amount == 0.)
        return (struct f64_option){true, 0.};
    if (!self->font.some)
        return (struct f64_option){};
    math_env_mark_font(self, mark_font_parent, nullptr);
    return (struct f64_option){true, (double)self->font.value.first * amount / 100.};
}

// math.rs:111-119
static double math_env_container_length(const struct math_env *self, enum viewport_axis axis, double n) {
    math_env_mark_read(self, mark_read_container, nullptr);
    struct f32_x2 size = {};
    for (int i = 0; i < 2; i++) {
        struct i32_option pane_size = {};
        if (self->pane)
            pane_size = self->pane->size.at[i];
        size.at[i] = pane_size.some ? (float)pane_size.value / 64.0f : self->document->viewport.at[i];
    }
    return (double)math_vp_basis(axis, size) * n / 100.;
}

// math.rs:121-125
static struct f64_option math_env_window_edge(const struct math_env *self, uint8_t edge) {
    if (edge >= 4)
        return (struct f64_option){};
    float value = self->document->safe_area.at[edge];
    math_env_mark_read(self, mark_read_window, &edge);
    return (struct f64_option){true, (double)value};
}

// math.rs:127-131
static struct f64_option math_env_window_region(const struct math_env *self, uint8_t region, uint8_t edge) {
    struct f32_option value =
        layout_regions_inset_or(&self->document->regions, region, edge, self->document->safe_area);
    if (!value.some)
        return (struct f64_option){};
    math_env_mark_read(self, mark_read_window, &edge);
    return (struct f64_option){true, (double)value.value};
}

// math.rs:135-141
// Resolve before tracking reads. Scroll credit and view subscriptions
// always refer to the physical edge that supplied the value.
struct u8_option math_env_physical(const struct math_env *self, uint8_t edge) {
    switch (edge) {
    case 0:
    case 1:
    case 2:
    case 3:
        return (struct u8_option){true, edge};
    case 4:
    case 5:
        return (struct u8_option){true, (uint8_t)((edge == 5) != self->rtl ? 1 : 3)};
    default:
        return (struct u8_option){};
    }
}

// math.rs:143-153
static struct f64_option math_env_window_inset(const struct math_env *self, bool screen, uint8_t edge,
                                               struct f32_option fallback) {
    struct f32_x4_option band = screen ? self->document->screen : self->document->window_content;
    if (band.some) {
        if (edge >= 4)
            return (struct f64_option){};
        return (struct f64_option){true, (double)band.value.at[edge]};
    }
    if (!fallback.some)
        return (struct f64_option){};
    return (struct f64_option){true, (double)fallback.value};
}

// math.rs:155-165
static struct calc_expression_option math_env_title_bar(const struct math_env *self, uint8_t var,
                                                        struct f32_f32_pair_option fallback) {
    float percent = 0.f;
    float px = 0.f;
    if (self->document->titlebar_area.some) {
        if (var >= 4)
            return (struct calc_expression_option){};
        px = self->document->titlebar_area.value.at[var];
    } else {
        if (!fallback.some)
            return (struct calc_expression_option){};
        percent = fallback.value.first;
        px = fallback.value.second;
    }
    if (percent == 0.f)
        return (struct calc_expression_option){true, calc_expression_pixels((double)px)};
    return (struct calc_expression_option){true, math_linear((double)percent, (double)px)};
}

// math.rs:167-183
static struct f64_option math_env_region_depth(const struct math_env *self, uint8_t region, uint8_t edge) {
    if (edge >= 4)
        return (struct f64_option){};
    int32_t extension = self->extension.at[edge];
    if (region >= 5)
        return (struct f64_option){};
    int32_t value = 0;
    if (self->regional) {
        value = self->regional->at[region].at[edge] - extension;
        if (value < 0)
            value = 0;
    }
    struct region_mark mark = {region, edge, value};
    math_env_mark_read(self, mark_read_region, &mark);
    return (struct f64_option){true, (double)value / 64.};
}

// math.rs:185-188
struct f64_option math_env_depth(const struct math_env *self, uint8_t edge) {
    math_env_mark_read(self, mark_read_local, &edge);
    if (edge >= 5)
        return (struct f64_option){};
    return (struct f64_option){true, (double)self->local.at[edge] / 64.};
}

// math.rs:268-274
float math_narrow_px(double v) {
    if (isnan(v))
        return 0.0f;
    double clamped = v < -MAX_CALC_PX ? -MAX_CALC_PX : v > MAX_CALC_PX ? MAX_CALC_PX : v;
    return (float)clamped + 0.0f;
}

// math.rs:277-282
struct length_value_option math_clamp_px(float v, bool signed_) {
    if (!isfinite(v))
        return (struct length_value_option){};
    float px = signed_ ? v : fmaxf(v, 0.0f);
    return (struct length_value_option){true, {.kind = LENGTH_VALUE_PX, .px = px}};
}

// math.rs:285-292
float math_vp_basis(enum viewport_axis axis, struct f32_x2 vp) {
    switch (axis) {
    case VIEWPORT_AXIS_WIDTH:
        return vp.at[0];
    case VIEWPORT_AXIS_HEIGHT:
        return vp.at[1];
    case VIEWPORT_AXIS_MIN:
        return fminf(vp.at[0], vp.at[1]);
    case VIEWPORT_AXIS_MAX:
        return fmaxf(vp.at[0], vp.at[1]);
    }
    UNREACHABLE("viewport axis");
}

// math.rs:295-306
static struct f64_option math_segment_wide(const struct env_layout_env *env, uint8_t var, uint8_t x,
                                           uint8_t y) {
    struct segment_rect_option rect = env_viewport_fold_segment(&env->fold, x, y);
    if (!rect.some)
        return (struct f64_option){};
    struct segment_rect r = rect.value;
    double value;
    switch (var) {
    case 0:
        value = (double)r.width;
        break;
    case 1:
        value = (double)r.height;
        break;
    case 2:
        value = (double)r.y;
        break;
    case 3:
        value = (double)r.x;
        break;
    case 4:
        value = (double)r.y + (double)r.height;
        break;
    case 5:
        value = (double)r.x + (double)r.width;
        break;
    default:
        return (struct f64_option){};
    }
    return (struct f64_option){true, value};
}

// math.rs:309-323
static double math_pick_f64(double a, double b, bool max) {
    if (isnan(a) || isnan(b))
        return NAN;
    bool a_first;
    if (a == b) {
        bool negative = signbit(a) != 0;
        a_first = negative != max;
    } else {
        a_first = (a < b) != max;
    }
    return a_first ? a : b;
}

// math.rs:325-362
struct f64_option_option math_px_leaf(struct math_op op, const struct math_env *env) {
    switch (op.kind) {
    case MATH_OP_INPUT_PX:
        return (struct f64_option_option){true, {true, env->input_px}};
    case MATH_OP_PX:
        return (struct f64_option_option){true, {true, op.px}};
    case MATH_OP_POINTS:
        return (struct f64_option_option){true, {true, (double)op.points}};
    case MATH_OP_REM:
        return (struct f64_option_option){true, {true, math_env_rem(env, op.rem)}};
    case MATH_OP_LH:
        // Every line of a terminal is one row, and its driver measures none.
        if (!env->line)
            return (struct f64_option_option){true, {true, (double)ROW_PX * op.lh}};
        {
            struct f64_option line = env->line(env->line_context);
            if (!line.some)
                return (struct f64_option_option){true, {}};
            return (struct f64_option_option){true, {true, line.value * op.lh}};
        }
    case MATH_OP_VIEWPORT:
        return (struct f64_option_option){
            true, {true, math_env_viewport_length(env, op.viewport.unit, (double)op.viewport.value)}};
    case MATH_OP_CONTAINER:
        return (struct f64_option_option){
            true, {true, math_env_container_length(env, op.container.first, op.container.second)}};
    case MATH_OP_VIEWPORT_F64:
        return (struct f64_option_option){
            true, {true, math_env_viewport_length(env, op.viewport_f64.first, op.viewport_f64.second)}};
    case MATH_OP_ENV: {
        struct f64_option v = math_env_window_edge(env, op.env.edge);
        if (!v.some)
            return (struct f64_option_option){true, {}};
        return (struct f64_option_option){true, {true, v.value + (double)op.env.fallback}};
    }
    case MATH_OP_LOCAL_INSET: {
        struct u8_option edge = math_env_physical(env, op.local_inset);
        if (!edge.some)
            return (struct f64_option_option){};
        return (struct f64_option_option){true, math_env_depth(env, edge.value)};
    }
    case MATH_OP_WINDOW_INSET: {
        struct u8_option edge = math_env_physical(env, op.window_inset.edge);
        if (!edge.some)
            return (struct f64_option_option){};
        return (struct f64_option_option){
            true, math_env_window_inset(env, op.window_inset.maximum, edge.value, op.window_inset.floor)};
    }
    case MATH_OP_LOCAL_REGION: {
        struct u8_option edge = math_env_physical(env, op.local_region.edge);
        if (!edge.some)
            return (struct f64_option_option){};
        return (struct f64_option_option){true,
                                          math_env_region_depth(env, op.local_region.region, edge.value)};
    }
    case MATH_OP_KEYBOARD_BOTTOM:
        return (struct f64_option_option){true, math_env_depth(env, 4)};
    case MATH_OP_BAR: {
        math_env_mark_read(env, mark_read_container, nullptr);
        size_t side = op.bar != env->rtl ? 1 : 0;
        int32_t bar = 0;
        if (env->pane)
            bar = env->pane->bar.at[side];
        return (struct f64_option_option){true, {true, (double)bar / 64.}};
    }
    case MATH_OP_ENV_INSET:
        return (struct f64_option_option){true, math_env_window_edge(env, op.env_inset)};
    case MATH_OP_REGION:
        return (struct f64_option_option){true,
                                          math_env_window_region(env, op.region.region, op.region.edge)};
    case MATH_OP_REGION_PLUS: {
        struct f64_option v = math_env_window_region(env, op.region_plus.first, op.region_plus.second);
        if (!v.some)
            return (struct f64_option_option){true, {}};
        return (struct f64_option_option){true, {true, v.value + (double)op.region_plus.third}};
    }
    case MATH_OP_SEGMENT:
        return (struct f64_option_option){
            true, math_segment_wide(env->document, op.segment.first, op.segment.second, op.segment.third)};
    case MATH_OP_SEGMENT_PLUS: {
        struct f64_option v = math_segment_wide(env->document, op.segment_plus.first, op.segment_plus.second,
                                                op.segment_plus.third);
        if (!v.some)
            return (struct f64_option_option){true, {}};
        return (struct f64_option_option){true, {true, v.value + (double)op.segment_plus.fourth}};
    }
    default:
        return (struct f64_option_option){};
    }
}

static struct math_op_option math_op_at(struct math_op_list ops, uint32_t idx) {
    if (idx >= ops.count)
        return (struct math_op_option){};
    return (struct math_op_option){true, ops.at[idx]};
}

// math.rs:365-380
struct math_op_option math_operation(struct math_op_list ops, uint16_t idx, const struct math_env *env) {
    struct math_op_option first = math_op_at(ops, idx);
    if (!first.some)
        return (struct math_op_option){};
    struct math_op op = first.value;
    if (op.kind != MATH_OP_INPUT)
        return (struct math_op_option){true, op};
    double n = env->input_px;
    struct math_op_option leaf = math_op_at(ops, op.input);
    if (!leaf.some)
        return (struct math_op_option){};
    struct math_op out = leaf.value;
    switch (leaf.value.kind) {
    case MATH_OP_NUMBER:
        out.number = n;
        break;
    case MATH_OP_PERCENT_F64:
        out.percent_f64 = n;
        break;
    case MATH_OP_REM:
        out.rem = n;
        break;
    case MATH_OP_LH:
        out.lh = n;
        break;
    case MATH_OP_VIEWPORT_F64:
        out.viewport_f64.second = n;
        break;
    case MATH_OP_CONTAINER:
        out.container.second = n;
        break;
    default:
        return (struct math_op_option){};
    }
    return (struct math_op_option){true, out};
}

// math.rs:382-429
struct f64_option math_eval_scalar(struct math_op_list ops, uint16_t idx, const struct math_env *env) {
    struct math_op_option operation = math_operation(ops, idx, env);
    if (!operation.some)
        return (struct f64_option){};
    struct math_op op = operation.value;
    struct f64_option_option leaf = math_px_leaf(op, env);
    if (leaf.some)
        return leaf.value;
    switch (op.kind) {
    case MATH_OP_NUMBER:
        return (struct f64_option){true, op.number};
    case MATH_OP_TITLE_BAR: {
        struct calc_expression_option area = math_env_title_bar(env, op.title_bar.first, op.title_bar.second);
        if (!area.some)
            return (struct f64_option){};
        return (struct f64_option){true, area.value.px};
    }
    case MATH_OP_SUM:
    case MATH_OP_PRODUCT: {
        bool mul = op.kind == MATH_OP_PRODUCT;
        uint16_t start = mul ? op.product.first : op.sum.first;
        uint16_t len = mul ? op.product.second : op.sum.second;
        uint32_t end = (uint32_t)start + len;
        if (end > UINT16_MAX)
            return (struct f64_option){};
        double total = mul ? 1.0 : 0.0;
        for (uint32_t i = start; i < end; i++) {
            struct f64_option v = math_eval_scalar(ops, (uint16_t)i, env);
            if (!v.some)
                return (struct f64_option){};
            total = mul ? total * v.value : total + v.value;
        }
        return (struct f64_option){true, total};
    }
    case MATH_OP_NEGATE: {
        struct f64_option v = math_eval_scalar(ops, op.negate, env);
        if (!v.some)
            return (struct f64_option){};
        return (struct f64_option){true, -v.value};
    }
    case MATH_OP_INVERT: {
        struct f64_option v = math_eval_scalar(ops, op.invert, env);
        if (!v.some)
            return (struct f64_option){};
        return (struct f64_option){true, 1.0 / v.value};
    }
    case MATH_OP_MIN:
    case MATH_OP_MAX: {
        bool is_max = op.kind == MATH_OP_MAX;
        uint16_t start = is_max ? op.max.first : op.min.first;
        uint16_t len = is_max ? op.max.second : op.min.second;
        uint32_t end = (uint32_t)start + len;
        if (end > UINT16_MAX)
            return (struct f64_option){};
        struct f64_option out = {};
        for (uint32_t i = start; i < end; i++) {
            struct f64_option v = math_eval_scalar(ops, (uint16_t)i, env);
            if (!v.some)
                return (struct f64_option){};
            out = out.some ? (struct f64_option){true, math_pick_f64(out.value, v.value, is_max)} : v;
        }
        return out;
    }
    case MATH_OP_CLAMP: {
        // Visit the arms in eval_calc order so an undefined arm stops
        // observation at the same inset in either evaluator.
        struct f64_option val = math_eval_scalar(ops, op.clamp.second, env);
        if (!val.some)
            return (struct f64_option){};
        double v = val.value;
        struct f64_option lower = {};
        if (op.clamp.first != UINT16_MAX) {
            lower = math_eval_scalar(ops, op.clamp.first, env);
            if (!lower.some)
                return (struct f64_option){};
        }
        if (op.clamp.third != UINT16_MAX) {
            struct f64_option hi = math_eval_scalar(ops, op.clamp.third, env);
            if (!hi.some)
                return (struct f64_option){};
            v = math_pick_f64(v, hi.value, false);
        }
        if (lower.some)
            return (struct f64_option){true, math_pick_f64(lower.value, v, true)};
        return (struct f64_option){true, v};
    }
    case MATH_OP_PERCENT:
        return math_env_font_percent(env, (double)op.percent);
    case MATH_OP_PERCENT_F64:
        return math_env_font_percent(env, op.percent_f64);
    case MATH_OP_CALC: {
        struct f64_option p = math_env_font_percent(env, (double)op.calc.percent);
        if (!p.some)
            return (struct f64_option){};
        return (struct f64_option){true, p.value + (double)op.calc.pixels};
    }
    default:
        return (struct f64_option){};
    }
}

// math.rs:431-455
struct font_calculation_option math_eval_font_ops(struct math_op_list ops, uint16_t root, double input_px,
                                                  struct f32_x2 viewport, float root_font, float parent) {
    struct env_layout_env document = env_layout_env_default();
    document.viewport = viewport;
    struct math_env env = math_env_from_env_layout_env_ref(&document);
    env.input_px = input_px;
    env.root_font = root_font;
    struct font_calculation reads = {};
    env.font = (struct f32_font_calculation_mut_pair_option){true, {parent, &reads}};
    struct f64_option value = math_eval_scalar(ops, root, &env);
    if (!value.some)
        return (struct font_calculation_option){};
    reads.points = fmaxf(math_narrow_px(value.value), 0.0f);
    return (struct font_calculation_option){true, reads};
}

// math.rs:472-478
struct calc_expression math_linear(double percent, double px) {
    return (struct calc_expression){
        .px = px,
        .fraction = percent / 100.,
        .percent = authored_percentage_from_basis_points(0),
    };
}

// math.rs:481-483
static struct calc_value math_linear_px(double px) {
    return calc_value_from_calc_expression(calc_expression_pixels(px));
}

static struct calc_value_option math_binary(enum calc_operator op, struct calc_value left,
                                            struct calc_value right) {
    struct calc_value out = {};
    struct slice error = {};
    if (!calc_value_binary(op, left, right, &out, &error))
        return (struct calc_value_option){};
    return (struct calc_value_option){true, out};
}

static struct calc_value_option math_compare(enum calc_function function, struct calc_value_list args) {
    struct calc_value out = {};
    struct slice error = {};
    if (!calc_value_own_compare(function, args, &out, &error))
        return (struct calc_value_option){};
    return (struct calc_value_option){true, out};
}

// math.rs:485-552
struct calc_value_option math_eval_calc(struct math_op_list ops, uint16_t idx, const struct math_env *env) {
    struct math_op_option operation = math_operation(ops, idx, env);
    if (!operation.some)
        return (struct calc_value_option){};
    struct math_op op = operation.value;
    struct f64_option_option leaf = math_px_leaf(op, env);
    if (leaf.some) {
        if (!leaf.value.some)
            return (struct calc_value_option){};
        return (struct calc_value_option){true, math_linear_px(leaf.value.value)};
    }
    switch (op.kind) {
    case MATH_OP_PERCENT:
        return (struct calc_value_option){
            true, calc_value_from_calc_expression(math_linear((double)op.percent, 0.))};
    case MATH_OP_PERCENT_F64:
        return (struct calc_value_option){true,
                                          calc_value_from_calc_expression(math_linear(op.percent_f64, 0.))};
    case MATH_OP_NUMBER:
        return (struct calc_value_option){true, {.kind = CALC_VALUE_NUMBER, .number = op.number}};
    case MATH_OP_TITLE_BAR: {
        struct calc_expression_option area = math_env_title_bar(env, op.title_bar.first, op.title_bar.second);
        if (!area.some)
            return (struct calc_value_option){};
        return (struct calc_value_option){true, calc_value_from_calc_expression(area.value)};
    }
    case MATH_OP_CALC:
        return (struct calc_value_option){true, calc_value_from_calc_expression(math_linear(
                                                    (double)op.calc.percent, (double)op.calc.pixels))};
    case MATH_OP_SUM:
    case MATH_OP_PRODUCT: {
        bool mul = op.kind == MATH_OP_PRODUCT;
        uint16_t start = mul ? op.product.first : op.sum.first;
        uint16_t len = mul ? op.product.second : op.sum.second;
        uint32_t end = (uint32_t)start + len;
        if (end > UINT16_MAX || start >= end)
            return (struct calc_value_option){};
        enum calc_operator bin = mul ? CALC_OPERATOR_MULTIPLY : CALC_OPERATOR_ADD;
        struct calc_value_option first = math_eval_calc(ops, start, env);
        if (!first.some)
            return (struct calc_value_option){};
        struct calc_value acc = first.value;
        for (uint32_t i = start + 1; i < end; i++) {
            struct calc_value_option next = math_eval_calc(ops, (uint16_t)i, env);
            if (!next.some)
                return (struct calc_value_option){};
            struct calc_value_option combined = math_binary(bin, acc, next.value);
            if (!combined.some)
                return (struct calc_value_option){};
            acc = combined.value;
        }
        return (struct calc_value_option){true, acc};
    }
    case MATH_OP_NEGATE: {
        struct calc_value_option inner = math_eval_calc(ops, op.negate, env);
        if (!inner.some)
            return (struct calc_value_option){};
        struct calc_value minus_one = {.kind = CALC_VALUE_NUMBER, .number = -1.0};
        return math_binary(CALC_OPERATOR_MULTIPLY, minus_one, inner.value);
    }
    case MATH_OP_INVERT: {
        struct calc_value_option inner = math_eval_calc(ops, op.invert, env);
        if (!inner.some)
            return (struct calc_value_option){};
        struct calc_value one = {.kind = CALC_VALUE_NUMBER, .number = 1.0};
        return math_binary(CALC_OPERATOR_DIVIDE, one, inner.value);
    }
    case MATH_OP_MIN:
    case MATH_OP_MAX: {
        bool is_max = op.kind == MATH_OP_MAX;
        uint16_t start = is_max ? op.max.first : op.min.first;
        uint16_t len = is_max ? op.max.second : op.min.second;
        uint32_t end = (uint32_t)start + len;
        if (end > UINT16_MAX)
            return (struct calc_value_option){};
        enum calc_function func = is_max ? CALC_FUNCTION_MAX : CALC_FUNCTION_MIN;
        struct calc_value_list args = {};
        for (uint32_t i = start; i < end; i++) {
            struct calc_value_option arg = math_eval_calc(ops, (uint16_t)i, env);
            if (!arg.some)
                return (struct calc_value_option){};
            PUSH(&args, arg.value);
        }
        return math_compare(func, args);
    }
    case MATH_OP_CLAMP: {
        struct calc_value_option val = math_eval_calc(ops, op.clamp.second, env);
        if (!val.some)
            return (struct calc_value_option){};
        bool has_lo = op.clamp.first != UINT16_MAX;
        bool has_hi = op.clamp.third != UINT16_MAX;
        if (!has_lo && !has_hi)
            return (struct calc_value_option){true, val.value};
        struct calc_value_list args = {};
        if (has_lo) {
            struct calc_value_option lo = math_eval_calc(ops, op.clamp.first, env);
            if (!lo.some)
                return (struct calc_value_option){};
            PUSH(&args, lo.value);
        }
        PUSH(&args, val.value);
        if (has_hi) {
            struct calc_value_option hi = math_eval_calc(ops, op.clamp.third, env);
            if (!hi.some)
                return (struct calc_value_option){};
            PUSH(&args, hi.value);
        }
        enum calc_function func = has_lo && has_hi ? CALC_FUNCTION_CLAMP
                                  : has_lo         ? CALC_FUNCTION_MAX
                                                   : CALC_FUNCTION_MIN;
        return math_compare(func, args);
    }
    default:
        return (struct calc_value_option){};
    }
}
