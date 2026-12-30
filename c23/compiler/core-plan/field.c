// engine/core-plan/src/field.rs
#include "core-plan.h"

static bool field_scalar(const struct plan_value *v) {
    return v->kind == PLAN_VALUE_NUMBER || plan_value_as_str(v).some;
}

// A value that the field refuses: text, or a number outside its range, for a field of that kind.
static bool field_invalid(struct properties_field field, const struct plan_value *v) {
    bool string = field.kind == PROPERTIES_FIELD_STRING || field.kind == PROPERTIES_FIELD_ROLE;
    return (string && !field_scalar(v)) || (field.kind == PROPERTIES_FIELD_HEADING && !field_whole(v));
}

// field.rs:15-81
bool field_publish(const struct plan *plan, const struct column_link *columns, struct properties_field field,
                   struct core_turn *turn, struct scene_names_names *names, struct slot_id id,
                   const struct plan_value *value, struct slice_list *journal, struct core_fault *error) {
    if (field.kind == PROPERTIES_FIELD_COLUMN) {
        if (!columns) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        bool written = false;
        return columns->publish(columns->store, turn, id, field.column.first, field.column.second, value,
                                &written, error);
    }
    bool heading = field.kind == PROPERTIES_FIELD_HEADING;
    bool style_or_border = field.kind == PROPERTIES_FIELD_STYLE || field.kind == PROPERTIES_FIELD_BORDER;
    struct slice formatted = {};
    struct operand_option operand = {};
    if (value && value->kind == PLAN_VALUE_NUMBER && heading && field_valid_level(value->number)) {
        operand = (struct operand_option){true, {.kind = OPERAND_LEVEL, .level = (uint32_t)value->number}};
    } else if (value && field_invalid(field, value)) {
        if (journal) {
            struct slice_option named = support_named(field);
            PUSH(journal, format("invalid {} value; unset", named.some ? named.value : TEXT("property")));
        }
    } else if (value && value->kind == PLAN_VALUE_OPTION && !value->option && style_or_border) {
        // An unset style or border: nothing to publish.
    } else if (value && value->kind == PLAN_VALUE_BOOL) {
        operand = (struct operand_option){true, {.kind = OPERAND_BOOL, .bool_ = value->bool_}};
    } else if (value && value->kind == PLAN_VALUE_NUMBER && field.kind == PROPERTIES_FIELD_STRING
               && field.string == STRING_PROPERTY_VALUE) {
        struct builder b = {};
        if (value->number == 0.0) {
            formatted = TEXT("0");
        } else {
            put_f64(&b, value->number);
            formatted = built(&b);
        }
        operand = (struct operand_option){true, {.kind = OPERAND_TEXT, .text = formatted}};
    } else if (value && value->kind == PLAN_VALUE_NUMBER) {
        operand = (struct operand_option){true, {.kind = OPERAND_NUMBER, .number = value->number}};
    } else if (value) {
        struct slice_option text = plan_value_as_str(value);
        if (!text.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
            return false;
        }
        operand = (struct operand_option){true, {.kind = OPERAND_TEXT, .text = text.value}};
    }
    // A literal arrives resolved. A computed token still names a plan row.
    if (field.kind == PROPERTIES_FIELD_STRING && field.string == STRING_PROPERTY_IMAGE_SOURCE && operand.some
        && operand.value.kind == OPERAND_TEXT) {
        struct slice_option symbol = icons_resolve_source(plan, operand.value.text);
        if (symbol.some)
            operand = (struct operand_option){true, {.kind = OPERAND_TEXT, .text = symbol.value}};
    }
    if (!properties_field_publish(field, turn, names, id, operand, ROLES, error))
        return false;
#if EXACT_NATIVE
    if (field.kind == PROPERTIES_FIELD_STRING && field.string == STRING_PROPERTY_SEMANTIC_TAG) {
        bool dialog =
            operand.some && operand.value.kind == OPERAND_TEXT && slice_is(operand.value.text, "dialog");
        if (!core_turn_dialog_block(turn, id, dialog, error))
            return false;
    }
#endif
    return true;
}

// field.rs:83-86
bool field_whole(const struct plan_value *value) {
    if (value->kind != PLAN_VALUE_NUMBER)
        return false;
    double n = value->number;
    return isfinite(n) && vocab_f64_fract_is_zero(n) && n >= -9223372036854775808.0
           && n < 9223372036854775808.0;
}

// field.rs:89-92
bool field_valid_level(double n) {
    return vocab_f64_fract_is_zero(n) && n >= HEADING_LEVEL.at[0] && n <= HEADING_LEVEL.at[1];
}

// field.rs:99-112
struct slice field_style_refusal(const struct plan *plan, uint32_t binding) {
    struct bindings_row b = plan_binding(plan, binding);
    struct slice_option style = support_style_name(b.id);
    struct slice name = slice_replace(style.some ? style.value : TEXT("style"), TEXT("_"), TEXT("-"));
    struct slice target = {};
    EACH (n, plan->nodes) {
        if (binding >= n->bindings.start && binding < n->bindings.start + n->bindings.len) {
            struct str_id_option id = sites_literal_prop(plan, n, GENERATED_PROP_ID_TEST_ID);
            if (id.some)
                target = format(" on testId {:?}", plan_str(plan, id.value));
            break;
        }
    }
    return format("Invalid `{}` binding {}{}. Check the computed value and its units.", name, binding,
                  target);
}

// What the closure of a repeated row captures: the plan, the columns, the paint and sheet headers of the
// operands, the theme, the descriptions and the refusal cell.
struct repeated_row {
    const struct plan *plan;
    const struct column_link *columns;
    struct paint_rows *paint;
    struct style_site_lookup sheet_headers;
    const struct session_theme *theme;
    const struct description_margins *descriptions;
    struct u32_option *refused;
};

#if !EXACT_CORE_PRODUCT
// The context of the lenient write, which may clear the field.
struct repeated_clear {
    const struct repeated_row *row;
    struct properties_field field;
    struct slot_id node;
    const struct plan_value *value;
};
#endif

// The `note` closure of field.rs:139-145: the style binding of the row that the diagnostics refuse.
#if EXACT_ANDROID_DIAGNOSTICS
static void repeated_note(const struct repeated_row *row, uint32_t declaration, uint16_t ordinal) {
    struct bindings_range ids = plan_node(row->plan, declaration).bindings;
    *row->refused = (struct u32_option){};
    for (uint32_t id = ids.start; id < ids.start + ids.len; id++) {
        struct bindings_row b = plan_binding(row->plan, id);
        if (b.kind == BINDING_KIND_STYLE && b.id == ordinal) {
            *row->refused = (struct u32_option){true, id};
            return;
        }
    }
}
#endif

// field.rs:126-176: publish one field of a repeated row.
static bool repeated_write(const struct repeated_row *row, struct core_turn *turn,
                           struct properties_field field, struct slot_id node, const struct plan_value *value,
                           struct core_fault *error) {
    const struct plan *plan = row->plan;
    if (field.kind == PROPERTIES_FIELD_STRING && field.string == STRING_PROPERTY_SEMANTIC_TAG) {
        if (row->descriptions && !row->descriptions->mount(plan, turn, node, value, error))
            return false;
        if (row->sheet_headers.call) {
            struct u32_option id = core_turn_declaration(turn, node);
            if (!id.some) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            struct style_site_option style = row->sheet_headers.call(row->sheet_headers.context, id.value);
            if (style.some && !core_turn_set_layout_style(turn, node, style.value, error))
                return false;
        }
    }
    // Keep token names in the row so a later design can resolve the same choice.
    struct plan_value_option resolved = {};
    if (row->theme && value)
        resolved = session_theme_resolve(row->theme, plan, field, value);
    if (resolved.some)
        value = &resolved.value;
    if (field.kind == PROPERTIES_FIELD_HOST_STYLE) {
        struct plan_value none = {.kind = PLAN_VALUE_OPTION};
        const struct plan_value *val = value ? value : &none;
        struct u32_option decl = core_turn_declaration(turn, node);
        if (!decl.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        if (!row->paint) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        struct core_fault publish_error = {};
        bool published = paint_rows_publish_host_style(row->paint, plan, decl.value, field.host_style, val,
                                                       turn, node, &publish_error);
#if EXACT_ANDROID_DIAGNOSTICS
        if (field_unreadable(field, (struct unit_core_fault_result){.ok = published, .error = publish_error}))
            repeated_note(row, decl.value, field.host_style);
#endif
        if (!published)
            *error = publish_error;
        return published;
    }
    struct scene_names_names names = {};
    struct core_fault publish_error = {};
    bool published =
        field_publish(plan, row->columns, field, turn, &names, node, value, nullptr, &publish_error);
    if (!published && publish_error.kind == CORE_FAULT_MALFORMED_STYLE
        && field.kind == PROPERTIES_FIELD_STYLE) {
        struct u32_option decl = core_turn_declaration(turn, node);
        if (decl.some) {
            struct bindings_range range = plan_node(plan, decl.value).bindings;
            struct u32_bindings_row_pair_option binding =
                baked_style_binding(plan, range, field.style.id, field.style.value);
            *row->refused =
                binding.some ? (struct u32_option){true, binding.value.first} : (struct u32_option){};
        }
    }
#if EXACT_ANDROID_DIAGNOSTICS
    if (!published
        && (publish_error.kind == CORE_FAULT_MALFORMED_STYLE || publish_error.kind == CORE_FAULT_INVALID_PLAN)
        && field.kind == PROPERTIES_FIELD_BORDER) {
        struct u32_option decl = core_turn_declaration(turn, node);
        if (decl.some)
            repeated_note(row, decl.value, field.border.ordinal);
    }
#endif
    if (!published)
        *error = publish_error;
    return published;
}

#if !EXACT_CORE_PRODUCT
// The lenient write of authored.rs, with `clear` set the value is cleared.
static bool repeated_write_clear(void *context, struct core_turn *turn, bool clear,
                                 struct core_fault *error) {
    struct repeated_clear *c = context;
    return repeated_write(c->row, turn, c->field, c->node, clear ? nullptr : c->value, error);
}
#endif

// field.rs:115-193
bool field_repeated(const struct plan *plan, const struct column_link *columns, struct operands *styles,
                    const struct session_theme *theme, const struct description_margins *descriptions,
                    struct u32_option *refused, struct properties_field arg6, struct core_turn *arg7,
                    struct slot_id arg8, const struct plan_value *arg9, struct core_fault *error) {
    struct repeated_row row = {
        .plan = plan,
        .columns = columns,
        .paint = styles ? styles->paint(styles->self) : nullptr,
        .sheet_headers = baked_sheet_headers(styles),
        .theme = theme,
        .descriptions = descriptions,
        .refused = refused,
    };
#if EXACT_CORE_PRODUCT
    return repeated_write(&row, arg7, arg6, arg8, arg9, error);
#else
    if (!columns || !columns->lenient)
        return repeated_write(&row, arg7, arg6, arg8, arg9, error);
    struct repeated_clear clear = {&row, arg6, arg8, arg9};
    bool written = authored_write_row(plan, columns, arg7, (struct slot_id_properties_field_pair){arg8, arg6},
                                      repeated_write_clear, &clear, error);
    if (written)
        *refused = (struct u32_option){};
    return written;
#endif
}

// field.rs:195-202
bool field_unreadable(struct properties_field field, struct unit_core_fault_result result) {
#if EXACT_ANDROID_DIAGNOSTICS
    bool host_style = field.kind == PROPERTIES_FIELD_HOST_STYLE
                      && (field.host_style == GENERATED_STYLE_ID_ANIMATION
                          || field.host_style == GENERATED_STYLE_ID_BACKGROUND_IMAGE
                          || field.host_style == GENERATED_STYLE_ID_Z_INDEX);
    bool border =
        field.kind == PROPERTIES_FIELD_STYLE && style_prop_id_border_width_side(field.style.id).some;
    return !result.ok && result.error.kind == CORE_FAULT_INVALID_PLAN && (host_style || border);
#else
    (void)field;
    (void)result;
    return false;
#endif
}
