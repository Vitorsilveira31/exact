// engine/core-plan/src/inspection/literals.rs
#include "../core-plan.h"

// literals.rs:7-83
void literals_inspect(const struct plan *p, struct core_plan_links links, struct bindings_row b,
                      struct slice key, struct support_lower rule, struct code_value value,
                      struct checked_binding *c, void (*emit)(void *context, struct slice), void *context) {
    const struct style_unit *styles = links.styles;
    const struct named_named *named = styles ? styles->named : nullptr;
    c->literal = translate_binding(UINT32_MAX, p, b, rule, value, links);
    if (c->literal.some && c->literal.value.kind == TRANSLATE_BINDING_TEXT)
        c->literal = (struct translate_binding_option){true, {.kind = TRANSLATE_BINDING_NO_LAYOUT}};
    struct slice_option word = {};
    if (value.kind == CODE_VALUE_STR)
        word = (struct slice_option){true, plan_str(p, value.str)};

    bool is_style = rule.kind == SUPPORT_LOWER_STYLE;
    bool is_paint = rule.kind == SUPPORT_LOWER_PAINT;
    bool missing_name = false;
    if (!c->literal.some) {
        // A named font size or its alias starts with '-'.
        if (!named && is_style && style_prop_id_equal(rule.style, STYLE_PROP_ID_FONT_SIZE))
            missing_name = word.some && slice_starts(slice_trim_start(word.value), TEXT("-"));
    } else if (c->literal.value.kind == TRANSLATE_BINDING_LINKED) {
        struct value_style_value v = c->literal.value.linked.second;
        if (v.kind == VALUE_STYLE_VALUE_LENGTH_RAMP)
            missing_name = !named || !named_named_has_length(named, v.length_ramp);
        else
            missing_name = !named && value_style_value_named_font(v).some;
    }

    bool literal_style = c->literal.some && c->literal.value.kind == TRANSLATE_BINDING_STYLE;
    bool literal_clear = c->literal.some && c->literal.value.kind == TRANSLATE_BINDING_CLEAR;
    bool literal_no_layout = c->literal.some && c->literal.value.kind == TRANSLATE_BINDING_NO_LAYOUT;
    if (is_style
        && (style_prop_id_equal(rule.style, STYLE_PROP_ID_COLOR)
            || style_prop_id_equal(rule.style, STYLE_PROP_ID_FONT_FAMILY))
        && !links.theme.some && word.some && theme_entry(p, word.value)) {
        // The token takes its colour or family from the missing theme.
    } else if (missing_name) {
        emit(context, TEXT("style.named-unlinked"));
    } else if (links.product.some && !b.written && !c->literal.some && is_style && word.some
               && slice_starts(word.value, TEXT("-exact-"))) {
        emit(context, TEXT("style.metric-unlinked"));
    } else if (is_style && !literal_style && !(literal_clear && baked_scalar_clear(p, word))
               && ((c->literal.some || links.product.some) && (!styles || !styles->baked))) {
        emit(context, TEXT("style-literal.unlinked"));
    } else if (((is_paint && !literal_no_layout) || rule.kind == SUPPORT_LOWER_PLACEHOLDER_COLOUR)
               && (!styles || !styles->paint)) {
        emit(context, TEXT("paint.unlinked"));
    } else if (!c->literal.some) {
        if (theme_contextual(links) && is_paint && word.some
            && slice_starts(slice_trim_start(word.value), TEXT("color("))) {
            // Deferred to scene projection when mounted.
        } else if (links.product.some && b.kind == BINDING_KIND_STYLE) {
            emit(context, TEXT("style.value-unlinked"));
        } else if (slice_is(key, "style.transition")) {
            c->refused_transition = true;
        } else {
            emit(context, format("value.{}", key));
        }
    }
}
