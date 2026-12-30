// engine/core-link/src/math.rs
#include "core-link.h"

thread_local struct math_entry_list TABLE = {};

static struct env_env math_to_kernel_env(const struct env_layout_env *env);
static struct length_value_option math_resolve_at(uint32_t id, struct math_env env, bool signed_,
                                                  struct calc_id (*intern_calc)(void *context,
                                                                                struct calc_value),
                                                  void *context);
static enum viewport_axis math_lower_viewport_unit(enum viewport_unit u);
static struct u16_option math_lower_node(const struct calc_node *node, struct math_op_list *ops);
static struct math_op_option math_lower_node_op(const struct calc_node *node, struct math_op_list *ops);

// math.rs:30-30
[[maybe_unused]] static thread_local bool SEGMENTS_LINKED;

// math.rs:32-34
void math_link_segments(void) {
    if (SEGMENTS_LINKED)
        return;
    SEGMENTS_LINKED = true;
    env_link();
}

// math.rs:44-52
const struct u16_math_op_list_pair *math_entry_ops(struct math_entry *self) {
    if (!self->lowered.some) {
        struct math_op_list ops = {};
        struct u16_option root = math_lower_dimension(&self->dim, &ops);
        self->lowered = root.some
                            ? (struct u16_math_op_list_pair_option_option){true, {true, {root.value, ops}}}
                            : (struct u16_math_op_list_pair_option_option){true, {}};
    }
    return self->lowered.value.some ? &self->lowered.value.value : nullptr;
}

// math.rs:57-67
uint32_t math_intern(struct dimension dim) {
    for (uint32_t pos = 0; pos < TABLE.count; pos++) {
        if (dimension_equal(&TABLE.at[pos].dim, &dim))
            return pos + 1;
    }
    if (!TABLE.at)
        clear_at_end(&TABLE, sizeof TABLE);
    struct math_entry entry = {.dim = dim};
    PUSH(&TABLE, entry);
    return TABLE.count;
}

// math.rs:69-72
struct bool_option math_with_entry_bool(uint32_t id,
                                        struct bool_option (*f)(void *context, struct math_entry *),
                                        void *context) {
    if (id == 0 || id > TABLE.count)
        return (struct bool_option){};
    return f(context, &TABLE.at[id - 1]);
}

// math.rs:69-72
struct dimension_option math_with_entry_dimension(
    uint32_t id, struct dimension_option (*f)(void *context, struct math_entry *), void *context) {
    if (id == 0 || id > TABLE.count)
        return (struct dimension_option){};
    return f(context, &TABLE.at[id - 1]);
}

// math.rs:69-72
struct font_calculation_option math_with_entry_font_calculation(
    uint32_t id, struct font_calculation_option (*f)(void *context, struct math_entry *), void *context) {
    if (id == 0 || id > TABLE.count)
        return (struct font_calculation_option){};
    return f(context, &TABLE.at[id - 1]);
}

// math.rs:69-72
struct length_value_option math_with_entry_length_value(
    uint32_t id, struct length_value_option (*f)(void *context, struct math_entry *), void *context) {
    if (id == 0 || id > TABLE.count)
        return (struct length_value_option){};
    return f(context, &TABLE.at[id - 1]);
}

// math.rs:74-76
static struct dimension_option math_clone_dimension(void *context, struct math_entry *entry) {
    (void)context;
    return (struct dimension_option){true, dimension_clone(&entry->dim)};
}

struct dimension_option math_dimension(uint32_t id) {
    return math_with_entry_dimension(id, math_clone_dimension, nullptr);
}

// math.rs:78-89
struct font_resolve_args {
    double input_px;
    struct f32_x2 viewport;
    float root_font;
    float parent;
};

static struct font_calculation_option math_resolve_font_entry(void *context, struct math_entry *entry) {
    struct font_resolve_args *args = context;
    const struct u16_math_op_list_pair *lowered = math_entry_ops(entry);
    if (!lowered)
        return (struct font_calculation_option){};
    return math_eval_font_ops(lowered->second, lowered->first, args->input_px, args->viewport,
                              args->root_font, args->parent);
}

struct font_calculation_option math_resolve_font(uint32_t id, double input_px, struct f32_x2 viewport,
                                                 float root_font, float parent) {
    struct font_resolve_args args = {input_px, viewport, root_font, parent};
    return math_with_entry_font_calculation(id, math_resolve_font_entry, &args);
}

// math.rs:91-93
bool math_attach(struct layout_driver *driver, struct layout_driver **out, struct slice *error) {
    struct layout_driver *math = nullptr;
    if (!math_with_math(driver, math_resolve_at, &math, error))
        return false;
    return math_with_lines(math, out, error);
}

// math.rs:97-117
// Convert `LayoutEnv` into a `kernel_style::Env` solely for dynamic CSS `env()` fallback
// substitution (when an authored `env(var, fallback)` carries fallback tokens).
static struct env_env math_to_kernel_env(const struct env_layout_env *env) {
    struct env_env k =
        env_env_new(env->safe_area.at[0], env->safe_area.at[1], env->safe_area.at[2], env->safe_area.at[3]);
    k.viewport_width = env->viewport.at[0];
    k.viewport_height = env->viewport.at[1];
    if (env->regions.present)
        k.regions = (struct f32_x4_x5_option){true, env->regions.edges};
    k.titlebar_area = (struct rect_option){};
    if (env->titlebar_area.some) {
        const float *a = env->titlebar_area.value.at;
        k.titlebar_area = (struct rect_option){true, rect_new(a[0], a[1], a[2], a[3])};
    }
    k.cols = env->fold.cols > 1 ? env->fold.cols : 1;
    k.rows = env->fold.rows > 1 ? env->fold.rows : 1;
    if (env->fold.segment_count > 0) {
        struct segment_rect_list active = env_viewport_fold_active_segments(&env->fold);
        k.segments = (struct rect_list){};
        EACH (r, active)
            PUSH(&k.segments, rect_new(r->x, r->y, r->width, r->height));
    }
    return k;
}

// math.rs:132-166
struct resolve_capture {
    bool has;
    struct calc_value value;
};

struct resolve_state {
    struct math_env env;
    bool signed_;
    struct resolve_capture *capture;
};

static struct calc_id math_capture_calc(void *context, struct calc_value value) {
    struct resolve_capture *capture = context;
    capture->has = true;
    capture->value = value;
    return (struct calc_id){};
}

static struct length_value_option math_resolve_entry(void *context, struct math_entry *entry) {
    struct resolve_state *state = context;
    const struct u16_math_op_list_pair *lowered = math_entry_ops(entry);
    if (lowered)
        return math_eval_ops(lowered->second, lowered->first, state->env, state->signed_, math_capture_calc,
                             state->capture);
    // Dynamic-only fallback text (`env(var, fallback)`): substitute once and evaluate
    // through the same `lower_dimension` + `eval_ops` path.
    if (entry->dim.kind != DIMENSION_COMPARE)
        return (struct length_value_option){};
    const struct calc_comparison *comp = &entry->dim.compare;
    if (calc_comparison_node(comp))
        return (struct length_value_option){};
    struct env_env kenv = math_to_kernel_env(state->env.document);
    struct dimension_option sub = calc_comparison_resolve_substituted(comp, &kenv);
    if (!sub.some)
        return (struct length_value_option){};
    struct math_op_list ops = {};
    struct u16_option root = math_lower_dimension(&sub.value, &ops);
    if (!root.some)
        return (struct length_value_option){};
    return math_eval_ops(ops, root.value, state->env, state->signed_, math_capture_calc, state->capture);
}

static struct length_value_option math_resolve_at(uint32_t id, struct math_env env, bool signed_,
                                                  struct calc_id (*intern_calc)(void *context,
                                                                                struct calc_value),
                                                  void *context) {
    // The caller may link another style. Defer its one calculation until the
    // table read ends, then replace the temporary ID with the caller's ID.
    struct resolve_capture capture = {};
    struct resolve_state state = {env, signed_, &capture};
    struct length_value_option value = math_with_entry_length_value(id, math_resolve_entry, &state);
    if (!value.some)
        return (struct length_value_option){};
    if (!capture.has)
        return value;
    return (struct length_value_option){
        true, {.kind = LENGTH_VALUE_CALC, .calc = intern_calc(context, capture.value)}};
}

// math.rs:168-179
static enum viewport_axis math_lower_viewport_unit(enum viewport_unit u) {
    switch (u) {
    case VIEWPORT_UNIT_VW:
    case VIEWPORT_UNIT_SVW:
    case VIEWPORT_UNIT_LVW:
    case VIEWPORT_UNIT_DVW:
        return VIEWPORT_AXIS_WIDTH;
    case VIEWPORT_UNIT_VH:
    case VIEWPORT_UNIT_SVH:
    case VIEWPORT_UNIT_LVH:
    case VIEWPORT_UNIT_DVH:
        return VIEWPORT_AXIS_HEIGHT;
    case VIEWPORT_UNIT_VMIN:
        return VIEWPORT_AXIS_MIN;
    case VIEWPORT_UNIT_VMAX:
        return VIEWPORT_AXIS_MAX;
    }
    UNREACHABLE("viewport unit");
}

// math.rs:181-185
struct u16_option math_push(struct math_op_list *ops, struct math_op op) {
    if (ops->count > UINT16_MAX)
        return (struct u16_option){};
    uint16_t idx = ops->count;
    PUSH(ops, op);
    return (struct u16_option){true, idx};
}

// math.rs:187-190
static struct u16_option math_lower_node(const struct calc_node *node, struct math_op_list *ops) {
    struct math_op_option root = math_lower_node_op(node, ops);
    if (!root.some)
        return (struct u16_option){};
    return math_push(ops, root.value);
}

// math.rs:195-281
// Emit `node`'s descendants directly into `ops` and return `node`'s own `MathOp` without pushing
// it, so composite parents can place direct sibling ops contiguously in a single pass with zero
// intermediate subtree vectors.
static struct math_op_option op_some(struct math_op op) {
    return (struct math_op_option){true, op};
}

// Sum, Product, Min and Max share one layout: `first` is the start of the children, `second` their count.
static struct math_op_option math_lower_children(enum math_op_kind kind,
                                                 const struct calc_node_list *children,
                                                 struct math_op_list *ops) {
    if (children->count == 0 || children->count > UINT16_MAX)
        return (struct math_op_option){};
    struct math_op_list direct = {};
    for (uint32_t i = 0; i < children->count; i++) {
        struct math_op_option child = math_lower_node_op(&children->at[i], ops);
        if (!child.some)
            return (struct math_op_option){};
        PUSH(&direct, child.value);
    }
    if (ops->count > UINT16_MAX)
        return (struct math_op_option){};
    uint16_t start = ops->count;
    EXTEND(ops, direct);
    return op_some((struct math_op){.kind = kind, .sum = {start, (uint16_t)children->count}});
}

static struct u16_option math_lower_bound(const struct calc_node_option *bound, struct math_op_list *ops) {
    if (!bound->some)
        return (struct u16_option){true, UINT16_MAX};
    return math_lower_node(&bound->value, ops);
}

static struct math_op_option math_lower_value(double v, const struct calc_unit *unit) {
    switch (unit->kind) {
    case CALC_UNIT_NUMBER:
        return op_some((struct math_op){.kind = MATH_OP_NUMBER, .number = v});
    case CALC_UNIT_PERCENT:
        return op_some((struct math_op){.kind = MATH_OP_PERCENT_F64, .percent_f64 = v});
    case CALC_UNIT_PX:
        return op_some((struct math_op){.kind = MATH_OP_PX, .px = v});
    case CALC_UNIT_CONTAINER: {
        enum viewport_axis axis = VIEWPORT_AXIS_WIDTH;
        switch (unit->container) {
        case CONTAINER_UNIT_CQW:
        case CONTAINER_UNIT_CQI:
            axis = VIEWPORT_AXIS_WIDTH;
            break;
        case CONTAINER_UNIT_CQH:
        case CONTAINER_UNIT_CQB:
            axis = VIEWPORT_AXIS_HEIGHT;
            break;
        case CONTAINER_UNIT_CQMIN:
            axis = VIEWPORT_AXIS_MIN;
            break;
        case CONTAINER_UNIT_CQMAX:
            axis = VIEWPORT_AXIS_MAX;
            break;
        }
        return op_some((struct math_op){.kind = MATH_OP_CONTAINER, .container = {axis, v}});
    }
    case CALC_UNIT_VIEWPORT:
        return op_some((struct math_op){.kind = MATH_OP_VIEWPORT_F64,
                                        .viewport_f64 = {math_lower_viewport_unit(unit->viewport), v}});
    case CALC_UNIT_REM:
        return op_some((struct math_op){.kind = MATH_OP_REM, .rem = v});
    case CALC_UNIT_LH:
        return op_some((struct math_op){.kind = MATH_OP_LH, .lh = v});
    }
    UNREACHABLE("calc unit");
}

static struct math_op_option math_lower_env(const struct env_term *env, struct math_op_list *ops) {
    switch (env->kind) {
    case ENV_TERM_INSET:
        return op_some((struct math_op){.kind = MATH_OP_ENV_INSET, .env_inset = env->inset});
    case ENV_TERM_SEGMENT:
        return op_some(
            (struct math_op){.kind = MATH_OP_SEGMENT,
                             .segment = {env->segment.first, env->segment.second, env->segment.third}});
    case ENV_TERM_REGION:
        return op_some(
            (struct math_op){.kind = MATH_OP_REGION, .region = {env->region.region, env->region.edge}});
    case ENV_TERM_TITLE_BAR:
        return op_some((struct math_op){.kind = MATH_OP_TITLE_BAR, .title_bar = {env->title_bar, {}}});
    case ENV_TERM_TITLE_BAR_OR: {
        struct f32_f32_pair fallback = {bits_float(env->title_bar_or.first),
                                        bits_float(env->title_bar_or.second)};
        return op_some((struct math_op){.kind = MATH_OP_TITLE_BAR,
                                        .title_bar = {env->title_bar_or.variable, {true, fallback}}});
    }
    case ENV_TERM_LOCAL:
        return op_some((struct math_op){.kind = MATH_OP_LOCAL_INSET, .local_inset = env->local});
    case ENV_TERM_LOCAL_REGION:
        return op_some((struct math_op){.kind = MATH_OP_LOCAL_REGION,
                                        .local_region = {env->local_region.region, env->local_region.edge}});
    case ENV_TERM_WINDOW_INSET: {
        struct f32_option floor = {};
        if (env->window_inset.floor.some)
            floor = (struct f32_option){true, bits_float(env->window_inset.floor.value)};
        return op_some(
            (struct math_op){.kind = MATH_OP_WINDOW_INSET,
                             .window_inset = {env->window_inset.maximum, env->window_inset.edge, floor}});
    }
    case ENV_TERM_KEYBOARD_BOTTOM:
        return op_some((struct math_op){.kind = MATH_OP_KEYBOARD_BOTTOM});
    case ENV_TERM_BAR:
        return op_some((struct math_op){.kind = MATH_OP_BAR, .bar = env->bar});
    case ENV_TERM_INLINE: {
        uint8_t edge = env->inline_.second ? 5 : 4;
        const struct inline_inset *source = &env->inline_.first;
        switch (source->kind) {
        case INLINE_INSET_SAFE_AREA:
            return op_some((struct math_op){.kind = MATH_OP_LOCAL_INSET, .local_inset = edge});
        case INLINE_INSET_REGION:
            return op_some(
                (struct math_op){.kind = MATH_OP_LOCAL_REGION, .local_region = {source->region, edge}});
        case INLINE_INSET_WINDOW: {
            struct f32_option floor = {};
            if (env->inline_.third.some)
                floor = (struct f32_option){true, bits_float(env->inline_.third.value)};
            return op_some((struct math_op){.kind = MATH_OP_WINDOW_INSET,
                                            .window_inset = {source->window.screen, edge, floor}});
        }
        }
        UNREACHABLE("inline inset");
    }
    case ENV_TERM_INPUT:
        if (env->input.kind == CALC_UNIT_PX)
            return op_some((struct math_op){.kind = MATH_OP_INPUT_PX});
        {
            struct calc_node one = {.kind = CALC_NODE_VALUE, .value = {1.0, env->input}};
            struct u16_option idx = math_lower_node(&one, ops);
            if (!idx.some)
                return (struct math_op_option){};
            return op_some((struct math_op){.kind = MATH_OP_INPUT, .input = idx.value});
        }
    }
    UNREACHABLE("env term");
}

static struct math_op_option math_lower_node_op(const struct calc_node *node, struct math_op_list *ops) {
    switch (node->kind) {
    case CALC_NODE_VALUE:
        return math_lower_value(node->value.value, &node->value.unit);
    case CALC_NODE_ENV:
        return math_lower_env(&node->env, ops);
    case CALC_NODE_SUM:
        return math_lower_children(MATH_OP_SUM, &node->sum, ops);
    case CALC_NODE_PRODUCT:
        return math_lower_children(MATH_OP_PRODUCT, &node->product, ops);
    case CALC_NODE_NEGATE: {
        struct u16_option inner = math_lower_node(node->negate, ops);
        if (!inner.some)
            return (struct math_op_option){};
        return op_some((struct math_op){.kind = MATH_OP_NEGATE, .negate = inner.value});
    }
    case CALC_NODE_INVERT: {
        struct u16_option inner = math_lower_node(node->invert, ops);
        if (!inner.some)
            return (struct math_op_option){};
        return op_some((struct math_op){.kind = MATH_OP_INVERT, .invert = inner.value});
    }
    case CALC_NODE_MIN:
        return math_lower_children(MATH_OP_MIN, &node->min, ops);
    case CALC_NODE_MAX:
        return math_lower_children(MATH_OP_MAX, &node->max, ops);
    case CALC_NODE_CLAMP: {
        const struct calc_node_option_x3 *c = node->clamp;
        if (!c->at[1].some)
            return (struct math_op_option){};
        struct u16_option val = math_lower_node(&c->at[1].value, ops);
        if (!val.some)
            return (struct math_op_option){};
        struct u16_option lower = math_lower_bound(&c->at[0], ops);
        if (!lower.some)
            return (struct math_op_option){};
        struct u16_option upper = math_lower_bound(&c->at[2], ops);
        if (!upper.some)
            return (struct math_op_option){};
        return op_some(
            (struct math_op){.kind = MATH_OP_CLAMP, .clamp = {lower.value, val.value, upper.value}});
    }
    }
    UNREACHABLE("calc node");
}

// math.rs:284-303
struct u16_option math_lower_dimension(const struct dimension *dim, struct math_op_list *ops) {
    switch (dim->kind) {
    case DIMENSION_AUTO:
        return math_push(ops, (struct math_op){.kind = MATH_OP_AUTO});
    case DIMENSION_INTRINSIC:
        return (struct u16_option){};
    case DIMENSION_POINTS:
        return math_push(ops, (struct math_op){.kind = MATH_OP_POINTS, .points = dim->points});
    case DIMENSION_PERCENT:
        return math_push(ops, (struct math_op){.kind = MATH_OP_PERCENT, .percent = dim->percent});
    case DIMENSION_CALC:
        return math_push(
            ops, (struct math_op){.kind = MATH_OP_CALC, .calc = {dim->calc.percent, dim->calc.pixels}});
    case DIMENSION_ENV:
        return math_push(ops,
                         (struct math_op){.kind = MATH_OP_ENV, .env = {dim->env.edge, dim->env.fallback}});
    case DIMENSION_REGION:
        if (dim->region.third == 0.0f)
            return math_push(ops, (struct math_op){.kind = MATH_OP_REGION,
                                                   .region = {dim->region.first, dim->region.second}});
        return math_push(
            ops, (struct math_op){.kind = MATH_OP_REGION_PLUS,
                                  .region_plus = {dim->region.first, dim->region.second, dim->region.third}});
    case DIMENSION_SEGMENT:
        if (dim->segment.fourth == 0.0f)
            return math_push(ops, (struct math_op){.kind = MATH_OP_SEGMENT,
                                                   .segment = {dim->segment.first, dim->segment.second,
                                                               dim->segment.third}});
        return math_push(ops, (struct math_op){.kind = MATH_OP_SEGMENT_PLUS,
                                               .segment_plus = {dim->segment.first, dim->segment.second,
                                                                dim->segment.third, dim->segment.fourth}});
    case DIMENSION_VIEWPORT:
        return math_push(ops, (struct math_op){.kind = MATH_OP_VIEWPORT,
                                               .viewport = {math_lower_viewport_unit(dim->viewport.unit),
                                                            dim->viewport.value}});
    case DIMENSION_COMPARE: {
        const struct calc_node *node = calc_comparison_node(&dim->compare);
        if (node)
            return math_lower_node(node, ops);
        struct calc_node_option owner = calc_comparison_owner_expression(&dim->compare);
        if (!owner.some)
            return (struct u16_option){};
        return math_lower_node(&owner.value, ops);
    }
    }
    UNREACHABLE("dimension");
}

// math.rs:306-308
static struct bool_option math_lines_entry(void *context, struct math_entry *entry) {
    (void)context;
    const struct u16_math_op_list_pair *lowered = math_entry_ops(entry);
    if (!lowered)
        return (struct bool_option){};
    return (struct bool_option){true, math_reads_lines(lowered->second)};
}

bool math_in_lines(uint32_t id) {
    struct bool_option r = math_with_entry_bool(id, math_lines_entry, nullptr);
    return r.some && r.value;
}

// math.rs:311-313
bool math_reads_lines(struct math_op_list ops) {
    EACH (op, ops) {
        if (op->kind == MATH_OP_LH)
            return true;
    }
    return false;
}
