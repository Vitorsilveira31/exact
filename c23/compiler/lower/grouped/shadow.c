// contract/lower/src/grouped/shadow.rs
#include "../lower.h"

// shadow.rs:11-19
struct bool_option shadow_part(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        struct slice name = a->name, rest;
        if (slice_strip_prefix(a->name, GROUPED_MARK, &rest))
            name = rest;
        if (slice_equal(name, SHADOW_SECTION))
            return (struct bool_option){true, false};
        if (slice_equal(name, SHADOW_CARD))
            return (struct bool_option){true, true};
    }
    return (struct bool_option){};
}

// shadow.rs:21-23
struct ast_attr shadow_mark(bool card, struct syntax_span span) {
    return grouped_s(card ? SHADOW_CARD : SHADOW_SECTION, TEXT(""), span);
}

// shadow.rs:25-27
bool shadow_keeps(const struct ast_attr *a, bool card) {
    return slice_is(a->name, "transition") || shadow_moves_to_card(a) == card;
}

// shadow.rs:29-34
void shadow_class_rows(struct ast_attr_list *rows, bool card) {
    RETAIN(a, rows, shadow_keeps(a, card));
    EACH (a, *rows)
        if (slice_is(a->name, "transition"))
            *a = shadow_transition(a, card);
}

// shadow.rs:36-39
bool shadow_is_shadow(const struct ast_attr *a) {
    if (state_child_of(a->name).some)
        return false;
    if (slice_is(a->name, "box-shadow"))
        return true;
    struct slice_slice_pair_option state = state_of(a->name);
    return state.some && slice_is(state.value.second, "box-shadow");
}

// shadow.rs:41-43
bool shadow_moves_to_card(const struct ast_attr *a) {
    if (!shadow_is_shadow(a))
        return false;
    struct slice_slice_pair_option state = state_of(a->name);
    return !(state.some && slice_in(state.value.first, "hover", "focus-visible"));
}

// Whether the authored rows hold `state` on a box shadow row.
static bool shadow_has_state(struct ast_attr_list authored, struct slice state) {
    EACH (a, authored) {
        struct slice_slice_pair_option s = state_of(a->name);
        if (s.some && slice_equal(s.value.first, state) && slice_is(s.value.second, "box-shadow"))
            return true;
    }
    return false;
}

// shadow.rs:47-70
struct ast_attr_list shadow_card(struct ast_attr_list attrs, struct ast_attr_list authored) {
    bool disabled = shadow_has_state(authored, TEXT("disabled"));
    bool checked = shadow_has_state(authored, TEXT("checked"));
    struct ast_attr_list out = {};
    EACH (a, attrs) {
        if (slice_is(a->name, "transition")) {
            PUSH(&out, shadow_transition(a, true));
            continue;
        }
        bool predicate =
            (disabled && slice_is(a->name, "disabled"))
            || (checked && slice_in(a->name, "checked", "aria-checked", "aria-selected", "aria-pressed"));
        if (shadow_moves_to_card(a) || predicate || slice_is(a->name, "class"))
            PUSH(&out, ast_attr_clone(a));
    }
    return out;
}

// shadow.rs:72-77
struct ast_attr shadow_transition(const struct ast_attr *a, bool card) {
    struct ast_attr out = *a;
    out.value = shadow_select(&a->value, card);
    return out;
}

// shadow.rs:79-136
struct expr shadow_select(const struct expr *value, bool card) {
    struct expr out = expr_clone(value);
    switch (out.kind) {
    case EXPR_STR: {
        struct transitions parsed = {};
        struct parse_error error;
        if (!transitions_parse(out.str.text, &parsed, &error))
            return out;
        // Split at the commas outside parentheses; the bytes checked are ASCII, so bytes are characters.
        struct slice text = out.str.text;
        struct slice_list entries = {};
        int32_t depth = 0;
        uint32_t start = 0;
        for (uint32_t i = 0; i < text.length; i++) {
            if (text.at[i] == '(')
                depth++;
            else if (text.at[i] == ')')
                depth--;
            if (text.at[i] == ',' && depth == 0) {
                PUSH(&entries, slice_range(text, start, i));
                start = i + 1;
            }
        }
        PUSH(&entries, slice_range(text, start, text.length));
        struct slice_list kept = {};
        for (uint32_t k = 0; k < entries.count && k < parsed.value.count; k++) {
            struct slice entry = entries.at[k];
            const struct transition *t = &parsed.value.at[k];
            if (card) {
                if (!transition_property_covers(t->property, PROPERTY_PROPERTY_BOX_SHADOW))
                    continue;
                if (t->property.kind == TRANSITION_PROPERTY_ALL) {
                    struct slice_list words = {};
                    EACH (word, slice_split_whitespace(entry))
                        if (!slice_equal_ignore_case(*word, TEXT("all")))
                            PUSH(&words, *word);
                    PUSH(&kept, format("box-shadow {}", slice_join(words, TEXT(" "))));
                    continue;
                }
            } else if (t->property.kind == TRANSITION_PROPERTY_PROPERTY
                       && t->property.property == PROPERTY_PROPERTY_BOX_SHADOW) {
                continue;
            }
            PUSH(&kept, slice_trim(entry));
        }
        out.str.text = kept.count ? slice_join(kept, TEXT(", ")) : TEXT("none");
        break;
    }
    case EXPR_TERNARY:
        *out.ternary.yes = shadow_select(out.ternary.yes, card);
        *out.ternary.no = shadow_select(out.ternary.no, card);
        break;
    case EXPR_MATCH:
        *out.match.some = shadow_select(out.match.some, card);
        *out.match.none = shadow_select(out.match.none, card);
        break;
    case EXPR_LET:
        *out.let.body = shadow_select(out.let.body, card);
        break;
    default:
        // A runtime string keeps its full list on both boxes. Only the section's shadow moves; the card
        // has no other authored targets.
        break;
    }
    return out;
}

// Whether the keyframes of `name` animate the box shadow.
static bool shadow_animates(struct slice_property_property_list_map keyframes, struct slice name) {
    const struct property_property_list *rows = slice_property_property_list_map_get(keyframes, name);
    if (!rows)
        return false;
    EACH (p, *rows)
        if (*p == PROPERTY_PROPERTY_BOX_SHADOW)
            return true;
    return false;
}

// Whether an animation value, through each arm of a choice, leaves the box shadow alone.
static bool shadow_allowed(const struct expr *value, bool names, const struct expr *absent,
                           struct slice_property_property_list_map keyframes) {
    struct slice_option text = keyframes_constant(value, (struct fn_decl_list){});
    if (text.some) {
        if (names) {
            struct slice_list parts = slice_split(text.value, TEXT(","));
            EACH (part, parts)
                if (shadow_animates(keyframes, slice_trim(*part)))
                    return false;
            return true;
        }
        struct parse_error error;
        struct animations list = {};
        if (!animations_parse(text.value, &list, &error))
            return true;
        EACH (a, list.value)
            if (shadow_animates(keyframes, a->name))
                return false;
        return true;
    }
    switch (value->kind) {
    case EXPR_TERNARY:
        return shadow_allowed(value->ternary.yes, names, absent, keyframes)
               && shadow_allowed(value->ternary.no, names, absent, keyframes);
    case EXPR_MATCH:
        return shadow_allowed(value->match.some, names, absent, keyframes)
               && shadow_allowed(value->match.none, names, absent, keyframes);
    case EXPR_TYPED:
        return shadow_allowed(value->typed.value, names, absent, keyframes);
    case EXPR_NONE:
        return !absent || shadow_allowed(absent, false, nullptr, keyframes);
    default:
        return false;
    }
}

// The first attribute called `name`, or null.
static const struct ast_attr *shadow_find(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// shadow.rs:139-193
bool shadow_check_animations(struct ast_attr_list attrs, struct slice_property_property_list_map keyframes,
                             struct lower_error *error) {
    bool animates = false;
    EACH (e, keyframes)
        if (shadow_animates(keyframes, e->key)) {
            animates = true;
            break;
        }
    if (!animates)
        return true;
    const struct ast_attr *short_ = shadow_find(attrs, TEXT("animation"));
    const struct ast_attr *names = shadow_find(attrs, TEXT("animation-name"));
    const struct ast_attr *exit = shadow_find(attrs, TEXT("-exact-exit-animation"));
    // Longhands replace the shorthand's names, independently of its timing.
    // An absent longhand arm uses the shorthand's name, as composition does.
    const struct ast_attr *checked[] = {names ? names : short_, exit};
    for (size_t i = 0; i < 2; i++) {
        const struct ast_attr *a = checked[i];
        if (!a)
            continue;
        bool is_names = slice_is(a->name, "animation-name");
        const struct expr *absent = is_names && short_ ? &short_->value : nullptr;
        if (!shadow_allowed(&a->value, is_names, absent, keyframes))
            return error_err(
                TEXT("lower-grouped-shadow-animation"),
                TEXT("a grouped section's shadow belongs to the card; keyframe shadow animation on a "
                     "grouped section is not supported yet. Use `transition` for shadow changes. Name "
                     "other animations with literals or choices of literals so their keyframes can be "
                     "checked"),
                a->span, error);
    }
    return true;
}
