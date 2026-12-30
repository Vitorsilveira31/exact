// engine/core-link/src/style.rs
#include "core-link.h"

static struct computed_declaration_option style_terminal_rows(struct bindings_row b,
                                                              const struct plan_value *value,
                                                              enum metrics_column column,
                                                              struct computed_declaration declared);
static struct computed_declaration_option style_parse_metric(const struct plan *plan, struct bindings_row b,
                                                             const struct plan_value *value,
                                                             const struct plan_value *written,
                                                             enum metrics_column column,
                                                             struct style_roles allow_roles);
struct computed_declaration_option style_metric_with_roles(const struct plan *plan, struct bindings_row b,
                                                           const struct plan_value *value,
                                                           enum metrics_column column,
                                                           struct style_roles allow_roles);
static struct slice_u16_pair_list style_stack_keys(const struct plan *plan);

// style.rs:870-872
struct computed_declaration_option style_metric(const struct plan *plan, struct bindings_row b,
                                                const struct plan_value *value, enum metrics_column column) {
    struct metrics_column_option some = {true, column};
    return style_metric_with_roles(plan, b, value, column, style_roles_read(some));
}

// style.rs:918-933
struct computed_declaration_option style_parse_in_column(const struct plan *plan, struct bindings_row b,
                                                         const struct plan_value *value,
                                                         enum metrics_column column) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_SAFE_AREA))
        return style_safe_area(value, column);
    struct metrics_column_option some = {true, column};
    struct style_roles allow_roles = style_roles_read(some);
    struct plan_value_option written = style_in_column(plan, b, value, column);
    struct computed_declaration_option declared;
    if (written.some)
        declared = style_parse_metric(plan, b, value, &written.value, column, allow_roles);
    else
        declared = style_parse_with_roles(plan, b, value, allow_roles);
    if (!declared.some)
        return (struct computed_declaration_option){};
    return style_terminal_rows(b, value, column, declared.value);
}

// style.rs:936-950
// Every line of a terminal is one row, whatever the element's font.
static struct computed_declaration_option style_terminal_rows(struct bindings_row b,
                                                              const struct plan_value *value,
                                                              enum metrics_column column,
                                                              struct computed_declaration declared) {
    bool terminal_math = column == METRICS_COLUMN_TERMINAL && declared.kind == COMPUTED_DECLARATION_SET
                         && declared.set.kind == VALUE_STYLE_VALUE_MATH && math_in_lines(declared.set.math);
    if (!terminal_math)
        return (struct computed_declaration_option){true, declared};
    struct generated_style_id_option style = generated_style_id_from_bit(b.id);
    if (!style.some)
        return (struct computed_declaration_option){};
    struct dimension_option dim = math_dimension(declared.set.math);
    if (!dim.some)
        return (struct computed_declaration_option){};
    struct dimension_option length = cells_terminal_length(style.value, dim.value);
    if (!length.some)
        return (struct computed_declaration_option){};
    struct style_prop_id_option operand = style_selection_style_operand(style.value);
    if (!operand.some)
        return (struct computed_declaration_option){};
    struct value_style_value_option set = box_values_dimension(operand.value, length.value, value);
    if (!set.some)
        return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_SET, .set = set.value}};
}

// Reads the length at basis 0 of a row's value, which the Rust `length(0).ok()??` takes.
static bool style_length_at_zero(const struct value_style_value *v, int32_t *out) {
    struct i32_option length = {};
    struct core_fault error = {};
    if (!value_style_value_length(*v, 0, &length, &error) || !length.some)
        return false;
    *out = length.value;
    return true;
}

// style.rs:952-1013
static struct computed_declaration_option style_parse_metric(const struct plan *plan, struct bindings_row b,
                                                             const struct plan_value *value,
                                                             const struct plan_value *written,
                                                             enum metrics_column column,
                                                             struct style_roles allow_roles) {
    if (b.id == GENERATED_STYLE_ID_TEXT_ALIGN && written->kind == PLAN_VALUE_OPTION
        && written->option == nullptr)
        return (struct computed_declaration_option){
            true, {COMPUTED_DECLARATION_SET, .set = VALUE_STYLE_VALUE_UNSET_ALIGNMENT}};
    // A template symbol can inherit its view's live tint even when text uses
    // literal colours. Keep explicit theme colours on the usual path.
    struct slice_option value_text = plan_value_as_str(value);
    struct slice_option written_text = plan_value_as_str(written);
    bool symbol_tint =
        !b.written && value_text.some
        && slice_in(value_text.value, "-exact-grouped-symbol-tint", "-exact-grouped-checkmark-tint")
        && b.id == GENERATED_STYLE_ID_TEXT_COLOR && written_text.some
        && slice_is(written_text.value, "AccentColor");
    if (symbol_tint)
        EACH (r, plan->theme)
            if (slice_equal_ignore_case(plan_str(plan, r->role), TEXT("AccentColor"))) {
                symbol_tint = false;
                break;
            }
    struct style_roles roles = symbol_tint ? (struct style_roles){.kind = STYLE_ROLES_SCENE} : allow_roles;
    struct computed_declaration_option parsed_option = style_parse_with_roles(plan, b, written, roles);
    if (!parsed_option.some)
        return (struct computed_declaration_option){};
    struct computed_declaration parsed = parsed_option.value;
    bool length_like =
        parsed.kind == COMPUTED_DECLARATION_SET
        && (parsed.set.kind == VALUE_STYLE_VALUE_LENGTH || parsed.set.kind == VALUE_STYLE_VALUE_POINTS);
    if (!length_like)
        return parsed_option;
    struct generated_style_id_option id = generated_style_id_from_bit(b.id);
    if (!id.some || !value_text.some)
        return (struct computed_declaration_option){};
    struct slice text = value_text.value;
    struct style_prop_id_option operand = style_selection_style_operand(id.value);
    uint16_t prop = operand.some ? operand.value.value : UINT16_MAX;
    struct value_style_value resolved = {};
    int32_t number = 0;
    if (operand.some
        && ((slice_is(text, "-exact-grouped-card-inset")
             && (prop == STYLE_PROP_ID_MARGIN_LEFT.value || prop == STYLE_PROP_ID_MARGIN_RIGHT.value))
            || (slice_in(text, "-exact-grouped-section-top-first", "-exact-grouped-section-top")
                && prop == STYLE_PROP_ID_MARGIN_TOP.value))) {
        if (!style_length_at_zero(&parsed.set, &number))
            return (struct computed_declaration_option){};
        resolved =
            (struct value_style_value){VALUE_STYLE_VALUE_CONTROLLER_MARGIN, .controller_margin = number};
    } else if (operand.some && slice_is(text, "-exact-grouped-label-inset")
               && (prop == STYLE_PROP_ID_PAD_LEFT.value || prop == STYLE_PROP_ID_PAD_RIGHT.value)
               && column == METRICS_COLUMN_IOS) {
        const struct metric *card = metrics_named(TEXT("-exact-grouped-card-inset"));
        if (!card || card->ios.kind != METRIC_VALUE_NUMBER)
            return (struct computed_declaration_option){};
        int32_t padding = 0;
        struct core_fault fault = {};
        if (!points_point_units((float)card->ios.number, &padding, &fault))
            return (struct computed_declaration_option){};
        resolved = (struct value_style_value){VALUE_STYLE_VALUE_CONTROLLER_PADDING,
                                              .controller_padding = {padding, UIKIT_GROUPED_ROW_INSET * 64}};
    } else if (slice_equal(text, READABLE_ROW_INSET) && column == METRICS_COLUMN_IOS) {
        if (!style_length_at_zero(&parsed.set, &number))
            return (struct computed_declaration_option){};
        resolved = (struct value_style_value){VALUE_STYLE_VALUE_READABLE_INSET, .readable_inset = number};
    } else {
        return parsed_option;
    }
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_SET, .set = resolved}};
}

// style.rs:1015-1073
struct computed_declaration_option style_metric_with_roles(const struct plan *plan, struct bindings_row b,
                                                           const struct plan_value *value,
                                                           enum metrics_column column,
                                                           struct style_roles allow_roles) {
    struct generated_style_id_option id_option = generated_style_id_from_bit(b.id);
    if (!id_option.some)
        return (struct computed_declaration_option){};
    enum generated_style_id id = id_option.value;
    bool is_paint = paint_field_field(generated_style_id_name(id)).some;
    bool length = false;
    if (!is_paint) {
        struct style_prop_id_option operand = style_selection_style_operand(id);
        if (!operand.some)
            return (struct computed_declaration_option){};
        length = style_prop_id_font_relative_length(operand.value);
    }
    struct plan_value_option written = style_in_column(plan, b, value, column);
    // A ramp can be written directly or supplied by the selected column.
    if (length) {
        const struct plan_value *text_value = written.some ? &written.value : value;
        struct slice_option text = plan_value_as_str(text_value);
        if (text.some) {
            struct relative_unit_option unit = relative_named_length(text.value);
            if (unit.some && unit.value.kind == RELATIVE_UNIT_RAMP)
                return (struct computed_declaration_option){
                    true,
                    {COMPUTED_DECLARATION_SET,
                     .set = {VALUE_STYLE_VALUE_LENGTH_RAMP, .length_ramp = unit.value.ramp}}};
        }
    }
    if (!written.some)
        return (struct computed_declaration_option){};
    struct slice_option value_text = plan_value_as_str(value);
    bool row_length = length && !b.written && value_text.some && metrics_sheet(value_text.value).some;
    struct computed_declaration_option declared =
        style_parse_metric(plan, b, value, &written.value, column, allow_roles);
    if (!declared.some)
        return (struct computed_declaration_option){};
    struct computed_declaration_option placed = style_terminal_rows(b, value, column, declared.value);
    if (!placed.some)
        return (struct computed_declaration_option){};
    struct computed_declaration d = placed.value;
    bool keep = false;
    if (d.kind == COMPUTED_DECLARATION_CLEAR) {
        keep = true;
    } else if (d.kind == COMPUTED_DECLARATION_PAINT) {
        keep = is_paint;
    } else if (d.kind == COMPUTED_DECLARATION_SET) {
        enum value_style_value_kind kind = d.set.kind;
        if (kind == VALUE_STYLE_VALUE_EM && row_length)
            keep = true;
        else if (kind == VALUE_STYLE_VALUE_REM && id == GENERATED_STYLE_ID_FONT_SIZE)
            keep = true;
        else if ((kind == VALUE_STYLE_VALUE_MATH || kind == VALUE_STYLE_VALUE_EM)
                 && id == GENERATED_STYLE_ID_LINE_HEIGHT)
            keep = true;
        else if (kind == VALUE_STYLE_VALUE_MATH && math_in_lines(d.set.math))
            keep = true;
        else
            switch (kind) {
            case VALUE_STYLE_VALUE_LENGTH:
            case VALUE_STYLE_VALUE_CONTROLLER_MARGIN:
            case VALUE_STYLE_VALUE_CONTROLLER_PADDING:
            case VALUE_STYLE_VALUE_READABLE_INSET:
            case VALUE_STYLE_VALUE_POINTS:
            case VALUE_STYLE_VALUE_CALC:
            case VALUE_STYLE_VALUE_PERCENT:
            case VALUE_STYLE_VALUE_AUTO:
            case VALUE_STYLE_VALUE_KEYWORD:
            case VALUE_STYLE_VALUE_FACTOR:
            case VALUE_STYLE_VALUE_HAIRLINE:
            case VALUE_STYLE_VALUE_NAMED_FONT:
            case VALUE_STYLE_VALUE_CAPPED_FONT:
            case VALUE_STYLE_VALUE_COLOR:
            case VALUE_STYLE_VALUE_COLOR_PAIR:
            case VALUE_STYLE_VALUE_COLOR_ROLE:
                keep = true;
                break;
            default:
                break;
            }
    }
    if (!keep)
        return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, d};
}

// style.rs:1075-1086
// Whether `value` is a CSS-wide keyword that leaves row `id` unset.
bool style_unsets(uint16_t id, const struct plan_value *value) {
    struct slice_option text = plan_value_as_str(value);
    if (!text.some)
        return false;
    struct generated_style_id_option style = generated_style_id_from_bit(id);
    if (!style.some)
        return false;
    if (style_value_text_unsets(text.value, style.value))
        return true;
    if (style.value != GENERATED_STYLE_ID_FONT_FAMILY)
        return false;
    struct slice trimmed = slice_trim(text.value);
    return slice_equal_ignore_case(trimmed, TEXT("revert"))
           || slice_equal_ignore_case(trimmed, TEXT("revert-layer"));
}

// style.rs:1088-1094
struct declaration_scope style_bind_profiles(const struct plan *plan) {
    struct slice_slice_slice_triple_list rows = {};
    EACH (r, plan->profiles)
        PUSH(&rows, {plan_str(plan, r->name), plan_str(plan, r->src), plan_str(plan, r->intent)});
    return profiled_declarations(rows);
}

// style.rs:1097-1171
static bool style_set_binding_style_input(struct style_props *patch, struct bindings_row binding,
                                          const struct plan_value *value, const struct plan *plan,
                                          enum generated_style_id *out) {
    struct generated_style_id_option style_option = generated_style_id_from_bit(binding.id);
    if (!style_option.some)
        return false;
    enum generated_style_id style = style_option.value;
    struct style_value input = {};
    if (value->kind == PLAN_VALUE_NUMBER) {
        double n = value->number;
        if (style == GENERATED_STYLE_ID_FONT_FAMILY
            && (!isfinite(n) || n != trunc(n) || n < 0.0 || n >= (double)plan->stacks.count))
            return false;
        input = (struct style_value){STYLE_VALUE_NUMBER, .number = n};
    } else if (value->kind == PLAN_VALUE_STR) {
        struct slice t = value->str;
        if (style == GENERATED_STYLE_ID_FONT_FAMILY) {
            struct slice family = slice_trim(t);
            if (slice_equal_ignore_case(family, TEXT("initial"))) {
                // The default style has font family 0.
                input = (struct style_value){STYLE_VALUE_NUMBER, .number = 0.0};
            } else if (theme_names(family)) {
                input = (struct style_value){STYLE_VALUE_TEXT, .text = family};
            } else {
                struct u16_option stack = style_font_stack(plan, family);
                if (!stack.some)
                    return false;
                input = (struct style_value){STYLE_VALUE_NUMBER, .number = (double)stack.value};
            }
        } else if (generated_style_id_codec(style) == STYLE_CODEC_DIMENSION
                   && slice_equal_ignore_case(slice_trim_of(t, TEXT("\t\n\f\r ")), TEXT("auto"))) {
            input = (struct style_value){STYLE_VALUE_AUTO};
        } else {
            struct slice number;
            double p = 0.0;
            struct parse_float_error error = {};
            if (slice_strip_suffix(t, TEXT("%"), &number) && num_parse_f64(number, &p, &error))
                input = (struct style_value){STYLE_VALUE_PERCENT, .percent = p};
            else
                input = (struct style_value){STYLE_VALUE_TEXT, .text = t};
        }
    } else {
        return false;
    }
    struct style_value_error error = {};
    if (!style_props_set_dynamic(patch, style, &input, &error))
        return false;
    if (binding.written)
        style_mask_set(&patch->written, style);
    else
        style_mask_clear(&patch->written, style);
    *out = style;
    return true;
}

// style.rs:1097-1171
bool style_set_binding_style(struct style_props *patch, struct bindings_row binding,
                             const struct plan_value *value, const struct plan *plan,
                             enum generated_style_id *out) {
    struct slice_option text = plan_value_as_str(value);
    if (binding.written && text.some && metrics_sheet(text.value).some)
        return false;
    if (text.some && slice_contains(text.value, TEXT("-exact-platform-color("))) {
        bool listed = false;
        EACH (s, plan->strings)
            if (slice_equal(*s, text.value)) {
                listed = true;
                break;
            }
        if (!listed)
            return false;
    }
    // The scopes are undone when the function ends, in the reverse order they were made.
    bool has_profile_fn = text.some && slice_contains(slice_ascii_lower(text.value), TEXT("color(--"));
    bool has_profiles = has_profile_fn || (plan->theme.count && plan->profiles.count);
    struct declaration_scope profiles = {};
    if (has_profiles)
        profiles = style_bind_profiles(plan);
    bool has_theme = plan->theme.count && value->kind == PLAN_VALUE_STR;
    struct theme_scope theme = {};
    if (has_theme)
        theme = theme_batch_bind(plan);
    bool ok = style_set_binding_style_input(patch, binding, value, plan, out);
    if (has_theme)
        theme_scope_drop(&theme);
    if (has_profiles)
        declaration_scope_drop(&profiles);
    return ok;
}

// style.rs:1173-1184
static struct slice_u16_pair_list style_stack_keys(const struct plan *plan) {
    struct slice_u16_pair_list keys = {};
    for (uint32_t id = 0; id < plan->stacks.count; id++) {
        const struct stacks_row *stack = &plan->stacks.at[id];
        struct bool_slice_pair_list names = {};
        for (uint32_t k = 0; k < stack->members.len; k++) {
            const struct stack_members_row *member = plan_stack_member(plan, stack->members.start + k);
            if (member->family.some) {
                const struct families_row *family = plan_familie(plan, member->family.value);
                PUSH(&names, {true, plan_str(plan, family->name)});
            } else {
                PUSH(&names, {false, stack_member_kind_name(member->kind)});
            }
        }
        PUSH(&keys, {typeface_family_key(names), (uint16_t)id});
    }
    return keys;
}

// style.rs:1187-1193
struct u16_option style_font_stack(const struct plan *plan, struct slice family) {
    struct slice key = typeface_family_key_of(family);
    struct slice_u16_pair_list keys = style_stack_keys(plan);
    EACH (k, keys)
        if (slice_equal(k->first, key))
            return (struct u16_option){true, k->second};
    struct stack_member_kind_u16_pair_option generic = theme_generic_font_stack(family);
    if (!generic.some)
        return (struct u16_option){};
    return (struct u16_option){true, generic.value.second};
}

// style.rs:1201-1251
struct theme_stack_scope {
    const struct slice_u16_pair_list *stacks;
};

static struct u16_option theme_stack_lookup(void *context, struct slice family) {
    const struct theme_stack_scope *scope = context;
    struct slice key = typeface_family_key_of(family);
    EACH (k, *scope->stacks)
        if (slice_equal(k->first, key))
            return (struct u16_option){true, k->second};
    return (struct u16_option){};
}

struct style_style_theme_entry_list style_plan_theme_table(const struct plan *plan, size_t tuple,
                                                           struct theme_batch_read read) {
    struct slice_u16_pair_list stacks = style_stack_keys(plan);
    struct theme_stack_scope scope = {&stacks};
    struct slice_slice_bool_theme_kind_bool_tuple_list entries = {};
    for (uint32_t index = 0; index < plan->theme.count; index++) {
        const struct theme_row *row = &plan->theme.at[index];
        struct theme_kind_option kind = theme_kind_of(row->kind);
        if (!kind.some)
            continue;
        struct slice role = plan_str(plan, row->role);
        struct u8_option role_id = roles_role(role);
        if (role_id.some && roles_tint(role_id.value))
            continue;
        bool varies = row->slices.len > 0;
        struct slice raw = varies ? plan_str(plan, plan->theme_slices.at[row->slices.start + tuple].value)
                                  : plan_str(plan, row->value);
        struct slice value = raw;
        if (kind.value == THEME_KIND_TYPE || kind.value == THEME_KIND_FAMILY) {
            struct slice_option entry = typeface_entry(kind.value, raw, theme_stack_lookup, &scope);
            if (entry.some)
                value = entry.value;
        } else if (kind.value == THEME_KIND_COLOR) {
            struct slice_option dialed = dials_read(plan, index, raw, read);
            if (dialed.some)
                value = dialed.value;
        }
        PUSH(&entries, {plan_str(plan, row->name), value, false, kind.value, varies});
        if (kind.value == THEME_KIND_COLOR && role.length)
            PUSH(&entries, {role, raw, true, kind.value, varies});
    }
    return theme_kinded(entries);
}
