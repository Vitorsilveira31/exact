// kernel/style/src/style/calc/text.rs
#include "../../style.h"

// text.rs:10-34
void text_math_function(const struct calc_node *root, struct builder *out) {
    switch (root->kind) {
    case CALC_NODE_MIN:
    case CALC_NODE_MAX: {
        const struct calc_node_list *c = root->kind == CALC_NODE_MIN ? &root->min : &root->max;
        put(out, root->kind == CALC_NODE_MIN ? TEXT("min(") : TEXT("max("));
        struct calc_node_ref_list args = {};
        for (uint32_t i = 0; i < c->count; i++)
            PUSH(&args, &c->at[i]);
        text_arguments(args, out);
        put_byte(out, ')');
        break;
    }
    case CALC_NODE_CLAMP: {
        put(out, TEXT("clamp("));
        struct calc_node_ref_list args = {};
        for (uint32_t i = 0; i < 3; i++) {
            const struct calc_node_option *a = &root->clamp->at[i];
            PUSH(&args, a->some ? &a->value : nullptr);
        }
        text_arguments(args, out);
        put_byte(out, ')');
        break;
    }
    // A non-math function as normal
    case CALC_NODE_ENV:
        text_tree(root, out, true);
        break;
    default:
        put(out, TEXT("calc("));
        text_tree(root, out, false);
        put_byte(out, ')');
        break;
    }
}

// text.rs:38-48
void text_arguments(struct calc_node_ref_list args, struct builder *out) {
    for (uint32_t i = 0; i < args.count; i++) {
        if (i > 0)
            put(out, TEXT(", "));
        if (args.at[i])
            text_tree(args.at[i], out, false);
        else
            put(out, TEXT("none"));
    }
}

// text.rs:51-123
void text_tree(const struct calc_node *n, struct builder *out, bool wrap) {
    switch (n->kind) {
    case CALC_NODE_VALUE:
        text_value(n->value.value, n->value.unit, out, wrap);
        break;
    case CALC_NODE_ENV:
        text_env(n->env, out);
        break;
    case CALC_NODE_MIN:
    case CALC_NODE_MAX:
    case CALC_NODE_CLAMP:
        text_math_function(n, out);
        break;
    case CALC_NODE_NEGATE:
        if (wrap)
            put_byte(out, '(');
        put(out, TEXT("-1 * "));
        text_tree(n->negate, out, true);
        if (wrap)
            put_byte(out, ')');
        break;
    case CALC_NODE_INVERT:
        if (wrap)
            put_byte(out, '(');
        put(out, TEXT("1 / "));
        text_tree(n->invert, out, true);
        if (wrap)
            put_byte(out, ')');
        break;
    case CALC_NODE_SUM:
        if (wrap)
            put_byte(out, '(');
        for (uint32_t i = 0; i < n->sum.count; i++) {
            const struct calc_node *child = &n->sum.at[i];
            if (i == 0) {
                text_tree(child, out, true);
            } else if (child->kind == CALC_NODE_NEGATE) {
                put(out, TEXT(" - "));
                text_tree(child->negate, out, true);
            } else if (child->kind == CALC_NODE_VALUE && signbit(child->value.value)
                       && !isnan(child->value.value) && child->value.value != 0.0) {
                put(out, TEXT(" - "));
                text_value(-child->value.value, child->value.unit, out, true);
            } else {
                put(out, TEXT(" + "));
                text_tree(child, out, true);
            }
        }
        if (wrap)
            put_byte(out, ')');
        break;
    case CALC_NODE_PRODUCT:
        if (wrap)
            put_byte(out, '(');
        for (uint32_t i = 0; i < n->product.count; i++) {
            const struct calc_node *child = &n->product.at[i];
            if (i == 0) {
                text_tree(child, out, true);
            } else if (child->kind == CALC_NODE_INVERT) {
                put(out, TEXT(" / "));
                text_tree(child->invert, out, true);
            } else {
                put(out, TEXT(" * "));
                text_tree(child, out, true);
            }
        }
        if (wrap)
            put_byte(out, ')');
        break;
    }
}

// text.rs:126-211
void text_env(struct env_term term, struct builder *out) {
    struct inline_inset source = {};
    struct slice side = {};
    struct u32_option fallback = {};
    bool inset = true;
    switch (term.kind) {
    case ENV_TERM_WINDOW_INSET:
        source =
            (struct inline_inset){.kind = INLINE_INSET_WINDOW, .window.screen = term.window_inset.maximum};
        side = env_edge_name(term.window_inset.edge);
        fallback = term.window_inset.floor;
        break;
    case ENV_TERM_INLINE:
        source = term.inline_.first;
        side = term.inline_.second ? TEXT("end") : TEXT("start");
        fallback = term.inline_.third;
        break;
    default:
        inset = false;
        break;
    }
    if (inset) {
        put(out, TEXT("var(--"));
        put(out, inline_inset_prefix(source));
        put(out, side);
        if (fallback.some)
            put_format(out, ", {}px", bits_float(fallback.value));
        put_byte(out, ')');
        return;
    }
    if (term.kind == ENV_TERM_BAR) {
        put(out, TEXT("var("));
        put(out, BAR_INSETS.at[term.bar]);
        put_byte(out, ')');
        return;
    }
    if (term.kind == ENV_TERM_KEYBOARD_BOTTOM) {
        put(out, TEXT("var("));
        put(out, KEYBOARD_BOTTOM);
        put_byte(out, ')');
        return;
    }
    if (term.kind == ENV_TERM_LOCAL_REGION) {
        put(out, TEXT("var(-"));
        put(out, region_prefix(term.local_region.region));
        put(out, env_edge_name(term.local_region.edge));
        put_byte(out, ')');
        return;
    }
    if (term.kind == ENV_TERM_LOCAL) {
        put(out, TEXT("var("));
        put(out, LOCAL_PREFIX);
        put(out, env_edge_name(term.local));
        put_byte(out, ')');
        return;
    }
    put(out, TEXT("env("));
    switch (term.kind) {
    case ENV_TERM_INPUT:
        UNREACHABLE("binding inputs exist only during linking");
    case ENV_TERM_INSET:
        put(out, TEXT("safe-area-inset-"));
        put(out, env_edge_name(term.inset));
        break;
    case ENV_TERM_SEGMENT:
        put_format(out, "viewport-segment-{} {} {}", segment_var_name(term.segment.first),
                   term.segment.second, term.segment.third);
        break;
    case ENV_TERM_REGION:
        put(out, region_prefix(term.region.region));
        put(out, env_edge_name(term.region.edge));
        break;
    case ENV_TERM_TITLE_BAR:
        put(out, TITLE_BAR_VAR_PREFIX);
        put(out, title_bar_var_name(term.title_bar));
        break;
    case ENV_TERM_TITLE_BAR_OR: {
        put(out, TITLE_BAR_VAR_PREFIX);
        put(out, title_bar_var_name(term.title_bar_or.variable));
        put(out, TEXT(", "));
        float percent = bits_float(term.title_bar_or.first);
        if (percent == 0.) {
            text_value(bits_float(term.title_bar_or.second), (struct calc_unit){.kind = CALC_UNIT_PX}, out,
                       true);
        } else {
            text_value(percent, (struct calc_unit){.kind = CALC_UNIT_PERCENT}, out, true);
        }
        break;
    }
    case ENV_TERM_INLINE:
    case ENV_TERM_BAR:
    case ENV_TERM_KEYBOARD_BOTTOM:
    case ENV_TERM_LOCAL:
    case ENV_TERM_LOCAL_REGION:
    case ENV_TERM_WINDOW_INSET:
        UNREACHABLE("written as var() above");
    }
    put_byte(out, ')');
}

// text.rs:215-252
void text_value(double v, struct calc_unit unit, struct builder *out, bool wrap) {
    struct slice keyword;
    if (isnan(v)) {
        keyword = TEXT("NaN");
    } else if (v == INFINITY) {
        keyword = TEXT("infinity");
    } else if (v == -INFINITY) {
        keyword = TEXT("-infinity");
    } else if (v == 0.0 && signbit(v)) {
        // A zero as written is unsigned; one arithmetic made negative is
        // written as the product that makes it
        if (wrap)
            put_byte(out, '(');
        put(out, TEXT("-1 * 0"));
        put(out, calc_unit_name(unit));
        if (wrap)
            put_byte(out, ')');
        return;
    } else {
        shortest_put(out, (struct shortest){v});
        put(out, calc_unit_name(unit));
        return;
    }
    if (unit.kind == CALC_UNIT_NUMBER) {
        put(out, keyword);
        return;
    }
    if (wrap)
        put_byte(out, '(');
    put(out, keyword);
    put(out, TEXT(" * 1"));
    put(out, calc_unit_name(unit));
    if (wrap)
        put_byte(out, ')');
}
