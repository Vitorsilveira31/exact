// kernel/style/src/style/calc/mod.rs
#include "../style.h"

static const enum container_unit CONTAINER_UNIT_ALL_1[] = {
    CONTAINER_UNIT_CQW, CONTAINER_UNIT_CQH,   CONTAINER_UNIT_CQI,
    CONTAINER_UNIT_CQB, CONTAINER_UNIT_CQMIN, CONTAINER_UNIT_CQMAX,
};
const struct container_unit_list CONTAINER_UNIT_ALL = {(void *)CONTAINER_UNIT_ALL_1, 6, 0};

// The bit patterns, so that -0 and 0 and the NaNs differ as they do in Rust.
static uint64_t calc_double_bits(double x) {
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

static float calc_float_from_bits(uint32_t bits) {
    float x;
    memcpy(&x, &bits, sizeof x);
    return x;
}

// mod.rs:65-67
struct slice container_unit_name(enum container_unit self) {
    static const struct slice NAMES[] = {
        TEXT("cqw"), TEXT("cqh"), TEXT("cqi"), TEXT("cqb"), TEXT("cqmin"), TEXT("cqmax"),
    };
    return NAMES[self];
}

// mod.rs:70-74
struct container_unit_option container_unit_parse(struct slice name) {
    for (uint32_t i = 0; i < CONTAINER_UNIT_ALL.count; i++) {
        enum container_unit unit = CONTAINER_UNIT_ALL.at[i];
        if (slice_equal_ignore_case(name, container_unit_name(unit)))
            return (struct container_unit_option){true, unit};
    }
    return (struct container_unit_option){};
}

// mod.rs:76-84
float container_unit_basis(enum container_unit self, const struct env_env *env) {
    float w = env->viewport_width, h = env->viewport_height;
    switch (self) {
    case CONTAINER_UNIT_CQW:
    case CONTAINER_UNIT_CQI:
        return w;
    case CONTAINER_UNIT_CQH:
    case CONTAINER_UNIT_CQB:
        return h;
    case CONTAINER_UNIT_CQMIN:
        return fminf(w, h);
    case CONTAINER_UNIT_CQMAX:
        return fmaxf(w, h);
    }
    UNREACHABLE("container unit");
}

// mod.rs:111-121
struct slice calc_unit_name(struct calc_unit self) {
    switch (self.kind) {
    case CALC_UNIT_NUMBER:
        return TEXT("");
    case CALC_UNIT_PERCENT:
        return TEXT("%");
    case CALC_UNIT_PX:
        return TEXT("px");
    case CALC_UNIT_VIEWPORT:
        return viewport_unit_name(self.viewport);
    case CALC_UNIT_CONTAINER:
        return container_unit_name(self.container);
    case CALC_UNIT_REM:
        return TEXT("rem");
    case CALC_UNIT_LH:
        return TEXT("lh");
    }
    UNREACHABLE("calc unit");
}

// mod.rs:163-181
struct f64_option env_term_value(struct env_term self, const struct env_env *env) {
    switch (self.kind) {
    case ENV_TERM_INSET:
        return (struct f64_option){true, env_env_inset(env, self.inset)};
    case ENV_TERM_SEGMENT:
        return env_resolve_wide(self.segment.first, self.segment.second, self.segment.third, env);
    case ENV_TERM_REGION:
        return (struct f64_option){true, env_env_region_inset(env, self.region.region, self.region.edge)};
    case ENV_TERM_TITLE_BAR: {
        struct f32_option area = env_env_titlebar(env, self.title_bar);
        return area.some ? (struct f64_option){true, area.value} : (struct f64_option){};
    }
    case ENV_TERM_TITLE_BAR_OR: {
        struct f32_option area = env_env_titlebar(env, self.title_bar_or.variable);
        if (area.some)
            return (struct f64_option){true, area.value};
        if (calc_float_from_bits(self.title_bar_or.first) != 0.0f)
            return (struct f64_option){};
        return (struct f64_option){true, calc_float_from_bits(self.title_bar_or.second)};
    }
    case ENV_TERM_LOCAL:
        return (struct f64_option){true, env_env_local_inset(env, self.local)};
    case ENV_TERM_WINDOW_INSET:
        if (!self.window_inset.floor.some)
            return (struct f64_option){};
        return (struct f64_option){true, calc_float_from_bits(self.window_inset.floor.value)};
    case ENV_TERM_LOCAL_REGION:
    case ENV_TERM_KEYBOARD_BOTTOM:
    case ENV_TERM_BAR:
    case ENV_TERM_INLINE:
    case ENV_TERM_INPUT:
        return (struct f64_option){};
    }
    UNREACHABLE("env term");
}

static struct calc_node_list calc_replace_all(const struct calc_node_list *list,
                                              struct f64_option (*px)(void *context,
                                                                      const struct calc_node *),
                                              void *context) {
    struct calc_node_list out = {};
    for (uint32_t i = 0; i < list->count; i++) {
        struct calc_node child = calc_replace(&list->at[i], px, context);
        PUSH(&out, child);
    }
    return out;
}

// mod.rs:185-201
struct calc_node calc_replace(const struct calc_node *node,
                              struct f64_option (*px)(void *context, const struct calc_node *),
                              void *context) {
    switch (node->kind) {
    case CALC_NODE_VALUE:
    case CALC_NODE_ENV: {
        struct f64_option points = px(context, node);
        if (!points.some)
            return calc_node_clone(node);
        return (struct calc_node){.kind = CALC_NODE_VALUE,
                                  .value = {.value = points.value, .unit = {.kind = CALC_UNIT_PX}}};
    }
    case CALC_NODE_SUM:
        return (struct calc_node){.kind = CALC_NODE_SUM, .sum = calc_replace_all(&node->sum, px, context)};
    case CALC_NODE_PRODUCT:
        return (struct calc_node){.kind = CALC_NODE_PRODUCT,
                                  .product = calc_replace_all(&node->product, px, context)};
    case CALC_NODE_MIN:
        return (struct calc_node){.kind = CALC_NODE_MIN, .min = calc_replace_all(&node->min, px, context)};
    case CALC_NODE_MAX:
        return (struct calc_node){.kind = CALC_NODE_MAX, .max = calc_replace_all(&node->max, px, context)};
    case CALC_NODE_NEGATE: {
        struct calc_node inner = calc_replace(node->negate, px, context);
        return (struct calc_node){.kind = CALC_NODE_NEGATE, .negate = BOX(inner)};
    }
    case CALC_NODE_INVERT: {
        struct calc_node inner = calc_replace(node->invert, px, context);
        return (struct calc_node){.kind = CALC_NODE_INVERT, .invert = BOX(inner)};
    }
    case CALC_NODE_CLAMP: {
        struct calc_node_option_x3 *clamp = NEW(struct calc_node_option_x3);
        for (int i = 0; i < 3; i++) {
            if (!node->clamp->at[i].some)
                continue;
            clamp->at[i].some = true;
            clamp->at[i].value = calc_replace(&node->clamp->at[i].value, px, context);
        }
        return (struct calc_node){.kind = CALC_NODE_CLAMP, .clamp = clamp};
    }
    }
    UNREACHABLE("calc node");
}

// mod.rs:232-244
bool calc_node_equal(const struct calc_node *self, const struct calc_node *other) {
    if (self->kind != other->kind)
        return false;
    switch (self->kind) {
    case CALC_NODE_VALUE:
        return calc_double_bits(self->value.value) == calc_double_bits(other->value.value)
               && calc_unit_equal(self->value.unit, other->value.unit);
    case CALC_NODE_ENV:
        return env_term_equal(&self->env, &other->env);
    case CALC_NODE_SUM:
        return calc_node_list_equal(self->sum, other->sum);
    case CALC_NODE_PRODUCT:
        return calc_node_list_equal(self->product, other->product);
    case CALC_NODE_NEGATE:
        return calc_node_equal(self->negate, other->negate);
    case CALC_NODE_INVERT:
        return calc_node_equal(self->invert, other->invert);
    case CALC_NODE_MIN:
        return calc_node_list_equal(self->min, other->min);
    case CALC_NODE_MAX:
        return calc_node_list_equal(self->max, other->max);
    case CALC_NODE_CLAMP:
        for (int i = 0; i < 3; i++) {
            const struct calc_node_option *a = &self->clamp->at[i], *b = &other->clamp->at[i];
            if (a->some != b->some || (a->some && !calc_node_equal(&a->value, &b->value)))
                return false;
        }
        return true;
    }
    UNREACHABLE("calc node");
}

static void calc_push_refs(struct calc_node_ref_list *out, const struct calc_node_list *list) {
    for (uint32_t i = 0; i < list->count; i++)
        PUSH(out, &list->at[i]);
}

// mod.rs:249-257
struct calc_node_ref_list calc_node_children(const struct calc_node *self) {
    struct calc_node_ref_list out = {};
    switch (self->kind) {
    case CALC_NODE_VALUE:
    case CALC_NODE_ENV:
        break;
    case CALC_NODE_SUM:
        calc_push_refs(&out, &self->sum);
        break;
    case CALC_NODE_PRODUCT:
        calc_push_refs(&out, &self->product);
        break;
    case CALC_NODE_MIN:
        calc_push_refs(&out, &self->min);
        break;
    case CALC_NODE_MAX:
        calc_push_refs(&out, &self->max);
        break;
    case CALC_NODE_NEGATE:
        PUSH(&out, self->negate);
        break;
    case CALC_NODE_INVERT:
        PUSH(&out, self->invert);
        break;
    case CALC_NODE_CLAMP:
        for (int i = 0; i < 3; i++)
            if (self->clamp->at[i].some)
                PUSH(&out, &self->clamp->at[i].value);
        break;
    }
    return out;
}

// The test of `font_operands`: a leaf that is not a font-independent length.
static bool calc_font_operand_bad(void *context, const struct calc_node *n) {
    enum generated_style_id id = *(enum generated_style_id *)context;
    const struct calc_unit *unit = NULL;
    if (n->kind == CALC_NODE_VALUE)
        unit = &n->value.unit;
    else if (n->kind == CALC_NODE_ENV && n->env.kind == ENV_TERM_INPUT)
        unit = &n->env.input;
    if (unit)
        return unit->kind == CALC_UNIT_CONTAINER || unit->kind == CALC_UNIT_LH
               || (id == GENERATED_STYLE_ID_LINE_HEIGHT && unit->kind == CALC_UNIT_PERCENT);
    return n->kind == CALC_NODE_ENV;
}

// mod.rs:271-273
bool calc_node_any(const struct calc_node *self, bool (*f)(void *context, const struct calc_node *),
                   void *context) {
    if (f(context, self))
        return true;
    struct calc_node_ref_list children = calc_node_children(self);
    for (uint32_t i = 0; i < children.count; i++)
        if (calc_node_any(children.at[i], f, context))
            return true;
    return false;
}

// mod.rs:259-268
bool calc_node_font_operands(const struct calc_node *self, enum generated_style_id id) {
    return !calc_node_any(self, calc_font_operand_bad, &id);
}

// mod.rs:280-328
struct f64_option calc_node_value(const struct calc_node *self, const struct env_env *env,
                                  struct f64_option basis) {
    switch (self->kind) {
    case CALC_NODE_VALUE: {
        double v = self->value.value;
        struct calc_unit unit = self->value.unit;
        switch (unit.kind) {
        case CALC_UNIT_NUMBER:
        case CALC_UNIT_PX:
            return (struct f64_option){true, v};
        case CALC_UNIT_PERCENT:
            if (!basis.some)
                return (struct f64_option){};
            return (struct f64_option){true, basis.value * v / 100.0};
        case CALC_UNIT_VIEWPORT:
            return (struct f64_option){true, (double)viewport_unit_basis(unit.viewport, env) * v / 100.0};
        case CALC_UNIT_CONTAINER:
            return (struct f64_option){true, (double)container_unit_basis(unit.container, env) * v / 100.0};
        case CALC_UNIT_REM:
            return (struct f64_option){true, (double)env->root_font_size * v};
        case CALC_UNIT_LH:
            return (struct f64_option){true, (double)CELLS_ROW * v};
        }
        UNREACHABLE("calc unit");
    }
    case CALC_NODE_ENV:
        return env_term_value(self->env, env);
    case CALC_NODE_SUM: {
        double total = 0.0;
        for (uint32_t i = 0; i < self->sum.count; i++) {
            struct f64_option v = calc_node_value(&self->sum.at[i], env, basis);
            if (!v.some)
                return (struct f64_option){};
            total += v.value;
        }
        return (struct f64_option){true, total};
    }
    case CALC_NODE_PRODUCT: {
        double total = 1.0;
        for (uint32_t i = 0; i < self->product.count; i++) {
            struct f64_option v = calc_node_value(&self->product.at[i], env, basis);
            if (!v.some)
                return (struct f64_option){};
            total *= v.value;
        }
        return (struct f64_option){true, total};
    }
    case CALC_NODE_NEGATE: {
        struct f64_option v = calc_node_value(self->negate, env, basis);
        if (!v.some)
            return (struct f64_option){};
        return (struct f64_option){true, -v.value};
    }
    case CALC_NODE_INVERT: {
        struct f64_option v = calc_node_value(self->invert, env, basis);
        if (!v.some)
            return (struct f64_option){};
        return (struct f64_option){true, 1.0 / v.value};
    }
    case CALC_NODE_MIN:
    case CALC_NODE_MAX: {
        bool max = self->kind == CALC_NODE_MAX;
        const struct calc_node_list *list = max ? &self->max : &self->min;
        struct f64_option out = {};
        for (uint32_t i = 0; i < list->count; i++) {
            struct f64_option v = calc_node_value(&list->at[i], env, basis);
            if (!v.some)
                return (struct f64_option){};
            out = (struct f64_option){true, out.some ? calc_pick(out.value, v.value, max) : v.value};
        }
        return out;
    }
    case CALC_NODE_CLAMP: {
        const struct calc_node_option *lo = &self->clamp->at[0];
        const struct calc_node_option *mid = &self->clamp->at[1];
        const struct calc_node_option *hi = &self->clamp->at[2];
        if (!mid->some)
            return (struct f64_option){};
        struct f64_option middle = calc_node_value(&mid->value, env, basis);
        if (!middle.some)
            return (struct f64_option){};
        double v = middle.value;
        if (hi->some) {
            struct f64_option hi_value = calc_node_value(&hi->value, env, basis);
            if (!hi_value.some)
                return (struct f64_option){};
            v = calc_pick(v, hi_value.value, false);
        }
        if (lo->some) {
            struct f64_option lo_value = calc_node_value(&lo->value, env, basis);
            if (!lo_value.some)
                return (struct f64_option){};
            v = calc_pick(lo_value.value, v, true);
        }
        return (struct f64_option){true, v};
    }
    }
    UNREACHABLE("calc node");
}

// mod.rs:333-347
double calc_pick(double a, double b, bool max) {
    if (isnan(a) || isnan(b))
        return NAN;
    bool a_first;
    if (a == b)
        a_first = (signbit(a) != 0) != max;
    else
        a_first = (a < b) != max;
    return a_first ? a : b;
}

// mod.rs:360-366
float calc_narrow(double v) {
    if (isnan(v))
        return 0.0f;
    double clamped = v < -LARGEST ? -LARGEST : v > LARGEST ? LARGEST : v;
    return (float)clamped + 0.0f;
}

// mod.rs:369-371
bool calc_exact(double v) {
    double narrowed = (float)v;
    return calc_double_bits(narrowed) == calc_double_bits(v);
}

// mod.rs:376-398
struct dimension calc_dimension(struct calc_node tree) {
    struct dimension_option compact = {};
    if (tree.kind == CALC_NODE_VALUE) {
        double v = tree.value.value;
        enum calc_unit_kind unit = tree.value.unit.kind;
        if (unit == CALC_UNIT_PX)
            compact = (struct dimension_option){true, {.kind = DIMENSION_POINTS, .points = calc_narrow(v)}};
        else if (unit == CALC_UNIT_PERCENT && calc_exact(v))
            compact = (struct dimension_option){true, {.kind = DIMENSION_PERCENT, .percent = (float)v}};
        else if (unit == CALC_UNIT_VIEWPORT && calc_exact(v))
            compact = (struct dimension_option){
                true, {.kind = DIMENSION_VIEWPORT, .viewport = {tree.value.unit.viewport, (float)v}}};
    } else if (tree.kind == CALC_NODE_ENV) {
        compact = calc_env_dimension(tree.env, 0.0f);
    } else if (tree.kind == CALC_NODE_SUM && tree.sum.count == 2) {
        const struct calc_node *first = &tree.sum.at[0];
        const struct calc_node *second = &tree.sum.at[1];
        if (first->kind == CALC_NODE_VALUE && first->value.unit.kind == CALC_UNIT_PERCENT
            && second->kind == CALC_NODE_VALUE && second->value.unit.kind == CALC_UNIT_PX
            && calc_exact(first->value.value) && calc_exact(second->value.value)) {
            compact = (struct dimension_option){
                true,
                {.kind = DIMENSION_CALC, .calc = {(float)first->value.value, (float)second->value.value}}};
        } else if (first->kind == CALC_NODE_VALUE && first->value.unit.kind == CALC_UNIT_PX
                   && calc_exact(first->value.value) && first->value.value != 0.0
                   && second->kind == CALC_NODE_ENV) {
            compact = calc_env_dimension(second->env, (float)first->value.value);
        }
    }
    if (compact.some)
        return compact.value;
    return (struct dimension){.kind = DIMENSION_COMPARE, .compare = calc_comparison_intern(tree)};
}
