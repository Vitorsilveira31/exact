// engine/core-plan/src/translate.rs
#include "core-plan.h"

static struct slice_option translate_role_token(struct slice word);
static struct translate_binding_option translate_binding_in(uint32_t select, const struct plan *plan,
                                                            struct bindings_row binding,
                                                            struct support_lower rule, struct code_value v,
                                                            struct core_plan_links links,
                                                            const struct named_named *names);
static struct translate_binding_option translate_style_binding(const struct plan *plan,
                                                               struct bindings_row binding,
                                                               struct style_prop_id id, struct code_value v,
                                                               struct core_plan_links links,
                                                               const struct named_named *names);

static const struct translate_binding_option translate_none = {};
static const struct translate_binding_option translate_no_layout = {true,
                                                                    {.kind = TRANSLATE_BINDING_NO_LAYOUT}};
static const struct translate_binding_option translate_paint = {true, {.kind = TRANSLATE_BINDING_PAINT}};

// `n as u16` for a double: saturates at both ends, NaN is 0.
static uint16_t saturating_u16(double n) {
    if (!(n > 0))
        return 0;
    if (n >= 65535.0)
        return 65535;
    return (uint16_t)n;
}

// translate.rs:34-39
bool translate_href(struct slice s) {
    return !s.length ||
#if !EXACT_NATIVE || EXACT_COMPILER
           slice_starts(s, TEXT("#")) ||
#endif
           (slice_starts(s, TEXT("/")) && !slice_starts(s, TEXT("//"))) || translate_valid_href_scheme(s);
}

// translate.rs:41-48
bool translate_valid_href_scheme(struct slice s) {
    struct slice scheme;
    if (!slice_split_once(s, TEXT(":"), &scheme, nullptr) || !scheme.length)
        return false;
    for (uint32_t i = 0; i < scheme.length; i++) {
        uint32_t c = (uint8_t)scheme.at[i];
        bool allowed =
            is_ascii_letter(c) || (i > 0 && (is_ascii_digit(c) || c == '+' || c == '-' || c == '.'));
        if (!allowed)
            return false;
    }
    return true;
}

// translate.rs:58-73
static bool fixed_position_word(void *context, struct slice word) {
    (void)context;
    return slice_equal(word, WEB_POSITION);
}

static bool fixed_position_value(void *context, struct plan_value value) {
    bool *fixed = context;
    struct slice_option text = plan_value_as_str(&value);
    if (text.some && slice_equal(text.value, WEB_POSITION))
        *fixed = true;
    return true;
}

bool translate_fixed_position(const struct plan *p, struct bindings_row b) {
    const uint32_t choices = STATEFUL | POSITION_CHOICES | LINKS_GUARD_CALLS;
    if (!bindings_row_is_style(b, GENERATED_STYLE_ID_POSITION_TYPE))
        return false;
    if (domain_result_has(p, b.expr, fixed_position_word, nullptr))
        return true;
    bool fixed = false;
    bool closed = code_binding_closed_values_with(choices, p, b, true, fixed_position_value, &fixed);
    return closed && fixed;
}

// translate.rs:77-80
bool core_plan_links_measures_fixed(const struct core_plan_links *self, const struct plan *p) {
    if (!self->native || !self->native->style_snapshot)
        return false;
    EACH (b, p->bindings)
        if (translate_fixed_position(p, *b))
            return true;
    return false;
}

// translate.rs:116-122
// First authored role recognized by the scene catalogue.
static bool is_role_name(struct slice token) {
    EACH (role, ROLES)
        if (slice_equal_ignore_case(role->first, token))
            return true;
    return false;
}

static struct slice_option translate_role_token(struct slice word) {
    struct slice_list words = slice_split_ascii_whitespace(word);
    EACH (token, words)
        if (is_role_name(*token))
            return (struct slice_option){true, *token};
    return (struct slice_option){};
}

// translate.rs:126-135
// Whether this catalogue accepts the named value on the first revision.
bool translate_first_word(struct support_lower rule, struct slice word) {
    if (rule.kind != SUPPORT_LOWER_PROPERTY)
        return true;
    if (rule.property.kind == PROPERTIES_FIELD_ROLE)
        return slice_trim(word).length == 0 || translate_role_token(word).some;
#if EXACT_NATIVE
    if (rule.property.kind == PROPERTIES_FIELD_STRING
        && rule.property.string == STRING_PROPERTY_NAVIGATION_BAR) {
        uint32_t mode;
        struct core_fault error;
        return properties_properties_navigation_mode(word, &mode, &error);
    }
#endif
    return true;
}

// translate.rs:185-199
// A literal of the column's kind, as the current engine's rule for a property value takes it: a number
// is also a string, and an integer has no fraction.
static bool carried_literal(enum columns_kind kind, struct code_value v) {
    switch (kind) {
    case COLUMNS_KIND_STR:
        return v.kind == CODE_VALUE_STR || v.kind == CODE_VALUE_NUMBER;
    case COLUMNS_KIND_BOOL:
        return v.kind == CODE_VALUE_BOOL;
    case COLUMNS_KIND_FLOAT:
        return v.kind == CODE_VALUE_NUMBER;
    case COLUMNS_KIND_INT:
        return v.kind == CODE_VALUE_NUMBER && vocab_f64_fract_is_zero(v.number)
               && v.number >= (double)INT64_MIN && v.number < -(double)INT64_MIN;
    }
    return false;
}

// translate.rs:137-146
struct translate_binding_option translate_binding(uint32_t select, const struct plan *plan,
                                                  struct bindings_row binding, struct support_lower rule,
                                                  struct code_value v, struct core_plan_links links) {
    const struct named_named *names = links.styles ? links.styles->named : nullptr;
    return translate_binding_in(select, plan, binding, rule, v, links, names);
}

// translate.rs:150-353
// A literal's binding where the literal parser holds `names`: a product's own named styles' link,
// or every link where a plan is read to generate one.
static struct translate_binding_option translate_binding_in(uint32_t select, const struct plan *plan,
                                                            struct bindings_row binding,
                                                            struct support_lower rule, struct code_value v,
                                                            struct core_plan_links links,
                                                            const struct named_named *names) {
    const struct style_unit *styles = links.styles;
    if (rule.kind == SUPPORT_LOWER_PROPERTY && rule.property.kind == PROPERTIES_FIELD_HEADING
        && v.kind == CODE_VALUE_NUMBER && field_valid_level(v.number))
        return translate_no_layout;
    if (rule.kind == SUPPORT_LOWER_PROPERTY && rule.property.kind == PROPERTIES_FIELD_STRING
        && rule.property.string == STRING_PROPERTY_HREF && v.kind == CODE_VALUE_STR)
        return translate_href(plan_str(plan, v.str)) ? translate_no_layout : translate_none;
    if (v.kind == CODE_VALUE_STR && (select & PROPERTY_WORDS) != 0
        && !translate_first_word(rule, plan_str(plan, v.str)))
        return translate_none;
    if (rule.kind == SUPPORT_LOWER_CONTROL_TYPE && v.kind == CODE_VALUE_STR)
        return translate_no_layout;
    if (rule.kind == SUPPORT_LOWER_PROPERTY && v.kind == CODE_VALUE_STR
        && (rule.property.kind == PROPERTIES_FIELD_ROLE || rule.property.kind == PROPERTIES_FIELD_STRING))
        return translate_no_layout;
    if (rule.kind == SUPPORT_LOWER_METADATA && (select & LISTS) != 0)
        return translate_no_layout;
    // A style row another host honours: its literal is held by the plan and read by
    // nothing here.
    if (rule.kind == SUPPORT_LOWER_METADATA && (binding.kind == BINDING_KIND_STYLE || support_noted(binding)))
        return translate_no_layout;
    if (rule.kind == SUPPORT_LOWER_PROPERTY && rule.property.kind == PROPERTIES_FIELD_TEXT
        && v.kind == CODE_VALUE_STR)
        return (struct translate_binding_option){true, {.kind = TRANSLATE_BINDING_TEXT, .text = v.str}};
    // A literal of the column's kind, as the current engine's rule for a property
    // value takes it: a number is also a string, and an integer has no fraction.
    if (rule.kind == SUPPORT_LOWER_COLUMN && (select & LINKS_CARRIED) != 0)
        return carried_literal(rule.column.second, v) ? translate_no_layout : translate_none;
    if (rule.kind == SUPPORT_LOWER_PLACEHOLDER_COLOUR && v.kind == CODE_VALUE_STR
        && (select & STYLE_MASK) != 0) {
        struct plan_value raw = {.kind = PLAN_VALUE_STR, .str = plan_str(plan, v.str)};
        struct plan_value value = translate_resolve_theme_literal(plan, binding, &links, raw);
        if (!styles)
            return translate_none;
        struct computed_declaration_option decl = styles->parse(plan, binding, &value);
        if (!decl.some)
            return translate_none;
        struct computed_declaration_list modes = computed_declaration_in_modes(&decl.value);
        return modes.at[0].kind == COMPUTED_DECLARATION_PLACEHOLDER_COLOUR ? translate_no_layout
                                                                           : translate_none;
    }
    if (rule.kind == SUPPORT_LOWER_PAINT && (select & STYLE_MASK) != 0) {
        struct plan_value_option literal = computed_literal_value(plan, binding);
        if (!literal.some)
            return translate_none;
        struct plan_value value = translate_resolve_theme_literal(plan, binding, &links, literal.value);
        struct computed_declaration_option decl = {};
        if (styles && styles->metric && links.style_column.some)
            decl = styles->metric(plan, binding, &value, links.style_column.value);
        if (!decl.some) {
            if (!styles)
                return translate_none;
            decl = styles->parse(plan, binding, &value);
            if (!decl.some)
                return translate_none;
        }
        struct computed_declaration_list modes = computed_declaration_in_modes(&decl.value);
        switch (modes.at[0].kind) {
        case COMPUTED_DECLARATION_PALETTE:
        case COMPUTED_DECLARATION_GRADIENT:
        case COMPUTED_DECLARATION_SHADOWS:
        case COMPUTED_DECLARATION_TIMELINE:
        case COMPUTED_DECLARATION_KEYFRAME_ANIMS:
        case COMPUTED_DECLARATION_PAINT:
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        case COMPUTED_DECLARATION_DASHES:
#endif
            return translate_paint;
        case COMPUTED_DECLARATION_TRANSITION:
        case COMPUTED_DECLARATION_EMPTY_SHADOW:
        case COMPUTED_DECLARATION_EMPTY_ANIM:
        case COMPUTED_DECLARATION_CLEAR:
            return translate_no_layout;
        default:
            return translate_none;
        }
    }
    if (rule.kind == SUPPORT_LOWER_STYLE && style_prop_id_grid_template(rule.style)
        && (!styles || !styles->grid.some))
        return translate_none;
    if (rule.kind == SUPPORT_LOWER_STYLE && (select & STYLE_MASK) != 0)
        return translate_style_binding(plan, binding, rule.style, v, links, names);
    return translate_none;
}

// translate.rs:233-350
static struct translate_binding_option translate_style_binding(const struct plan *plan,
                                                               struct bindings_row binding,
                                                               struct style_prop_id id, struct code_value v,
                                                               struct core_plan_links links,
                                                               const struct named_named *names) {
    const struct style_unit *styles = links.styles;
    // A line-height token can name a number. The linked parser needs its type.
    struct theme_link_option theme = links.theme;
    if (style_prop_id_equal(id, STYLE_PROP_ID_LINE_HEIGHT))
        theme = (struct theme_link_option){};
    struct literal_literal value = {};
    if (v.kind == CODE_VALUE_BOOL) {
        value = (struct literal_literal){.kind = LITERAL_LITERAL_BOOL, .bool_ = v.bool_};
    } else if (v.kind == CODE_VALUE_NUMBER) {
        value = (struct literal_literal){.kind = LITERAL_LITERAL_NUMBER, .number = v.number};
    } else {
        struct slice raw = plan_str(plan, v.str);
        struct u8_slice_pair_option token = {};
        if (theme.some) {
            if (style_prop_id_equal(id, STYLE_PROP_ID_FIELD_SIZING)
                || theme_follows_accent(&links, plan, raw)) {
                token = (struct u8_slice_pair_option){};
            } else if (theme.value.contextual) {
                token = theme_token(plan, raw, true);
            } else if (style_prop_id_equal(id, STYLE_PROP_ID_COLOR)) {
                // Only scalar colours resolve again at mount. Other tokens need a linked declaration.
                struct slice_option colour = theme_colour(plan, raw);
                if (colour.some)
                    token = (struct u8_slice_pair_option){true, {0, colour.value}};
            } else {
                token = theme_fixed_scalar(plan, raw);
            }
        }
        value = token.some ? theme_literal(token.value, theme_takes_number(binding.id))
                           : (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = raw};
    }
    struct value_style_value_option styled = literal_value_in(id, value, names);
    if (styled.some)
        return (struct translate_binding_option){
            true, {.kind = TRANSLATE_BINDING_STYLE, .style = {id, styled.value}}};
    if (style_prop_id_equal(id, STYLE_PROP_ID_FONT_FAMILY)) {
        if (value.kind == LITERAL_LITERAL_NUMBER && isfinite(value.number)
            && vocab_f64_fract_is_zero(value.number) && value.number >= 0.0
            && value.number < (double)plan->stacks.count) {
            struct value_style_value keyword = {.kind = VALUE_STYLE_VALUE_KEYWORD,
                                                .keyword = saturating_u16(value.number)};
            return (struct translate_binding_option){
                true, {.kind = TRANSLATE_BINDING_LINKED, .linked = {id, keyword}}};
        }
        if (value.kind == LITERAL_LITERAL_STR) {
            struct u16_option index;
            if (theme.some && theme.value.contextual) {
                struct slice_option colour = theme.value.colour(plan, value.str);
                index = theme_font_family_stack(plan, colour.some ? colour.value : value.str);
            } else if (theme.some) {
                index = theme_family(plan, value.str);
                if (!index.some)
                    index = theme_font_family_stack(plan, value.str);
            } else {
                index = theme_font_family_stack(plan, value.str);
            }
            if (index.some) {
                struct value_style_value keyword = {.kind = VALUE_STYLE_VALUE_KEYWORD,
                                                    .keyword = index.value};
                return (struct translate_binding_option){
                    true, {.kind = TRANSLATE_BINDING_LINKED, .linked = {id, keyword}}};
            }
        }
    }
    struct plan_value_option literal = computed_literal_value(plan, binding);
    if (!literal.some)
        return translate_none;
    struct plan_value original = literal.value;
    if (theme.some)
        original = translate_resolve_theme_literal(plan, binding, &links, original);
    // The controller supplies outer margins separately. Inside a card
    // the cell and its separator share the platform's text inset.
    struct slice_option text = plan_value_as_str(&original);
    bool grouped =
        !binding.written && text.some
        && (slice_starts(text.value, TEXT("-exact-grouped-row-inset"))
            || slice_in(text.value, "-exact-grouped-row-padding-end", "-exact-grouped-label-inset"));
    struct metrics_column_option column = links.style_column;
    if (!binding.written && links.style_column.some && links.style_column.value == METRICS_COLUMN_WEB
        && core_plan_links_admission_host(links) == ADMISSION_HOST_UI_KIT
        && (style_prop_id_equal(id, STYLE_PROP_ID_FONT_SIZE) || grouped
            || (text.some && slice_is(text.value, "-exact-grouped-list-bottom"))))
        column = (struct metrics_column_option){true, METRICS_COLUMN_IOS};
    struct computed_declaration_option parsed = {};
    if (styles && styles->metric && column.some)
        parsed = styles->metric(plan, binding, &original, column.value);
    if (!parsed.some) {
        if (!styles)
            return translate_none;
        parsed = styles->parse(plan, binding, &original);
        if (!parsed.some)
            return translate_none;
    }
    struct computed_declaration decl = parsed.value;
    // Static products link the default length before a host exists. Replace only
    // its row component, retaining any explicit cardInset in the linked sum.
    if (decl.kind == COMPUTED_DECLARATION_SET && decl.set.kind == VALUE_STYLE_VALUE_FACTOR && !binding.written
        && style_prop_id_border_width_side(id).some && text.some
        && slice_is(text.value, "-exact-grouped-edge-width")
        && core_plan_links_admission_host(links) == ADMISSION_HOST_UI_KIT) {
        // UIKit paints these separators inside the grouped row allocation.
        decl.set = (struct value_style_value){.kind = VALUE_STYLE_VALUE_OVERLAY_WIDTH,
                                              .overlay_width = decl.set.factor};
    } else if (decl.kind == COMPUTED_DECLARATION_SET && links.uikit_row_inset.some && grouped && column.some
               && column.value == METRICS_COLUMN_IOS) {
        int32_t inner = links.uikit_row_inset.value;
        struct value_style_value current = decl.set;
        switch (current.kind) {
        case VALUE_STYLE_VALUE_CONTROLLER_PADDING:
            decl.set.controller_padding.second = inner;
            break;
        case VALUE_STYLE_VALUE_READABLE_INSET:
            decl.set.readable_inset = inner;
            break;
        default: {
            struct i32_option length = {};
            struct core_fault fault = {};
            if (!value_style_value_length(current, 0, &length, &fault) || !length.some)
                return translate_none;
            int32_t fixed = length.value - UIKIT_GROUPED_ROW_INSET * 64;
            if ((inner > 0 && fixed > INT32_MAX - inner) || (inner < 0 && fixed < INT32_MIN - inner))
                return translate_none;
            decl.set = (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = fixed + inner};
            break;
        }
        }
    }
    if (decl.kind == COMPUTED_DECLARATION_SET) {
        if (!styles || style_unit_missing_environment(styles, id, decl.set).some)
            return translate_none;
        return (struct translate_binding_option){
            true, {.kind = TRANSLATE_BINDING_LINKED, .linked = {id, decl.set}}};
    }
    if (decl.kind == COMPUTED_DECLARATION_CLEAR)
        return (struct translate_binding_option){true, {.kind = TRANSLATE_BINDING_CLEAR, .clear = id}};
    return translate_none;
}
