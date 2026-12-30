// layout/api/src/style_forms.rs
#include "layout.h"

// Defined below; `text_properties_resolve_indent` calls it first.
bool style_forms_paragraph_length(struct length_value value, struct layout_unit_option basis,
                                  const struct calc_table *calc, struct slice property,
                                  struct layout_unit *out, struct layout_refusal *error);

// style_forms.rs:61-67
struct text_indent text_indent_default(void) {
    return (struct text_indent){
        .amount = {.kind = LENGTH_VALUE_PX, .px = 0.f},
        .hanging = false,
        .each_line = false,
    };
}

// style_forms.rs:190-196
bool text_properties_resolve_indent(const struct text_properties *self, struct layout_unit_option basis,
                                    const struct calc_table *calc, struct layout_unit *out,
                                    struct layout_refusal *error) {
    return style_forms_paragraph_length(self->indent.amount, basis, calc, TEXT("text-indent"), out, error);
}

// style_forms.rs:199-215
bool style_forms_paragraph_length(struct length_value value, struct layout_unit_option basis,
                                  const struct calc_table *calc, struct slice property,
                                  struct layout_unit *out, struct layout_refusal *error) {
    struct layout_refusal refused = {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = property};
    if (value.kind == LENGTH_VALUE_CALC && (!calc || value.calc.value >= calc->expressions.count)) {
        *error = refused;
        return false;
    }
    struct calc_table no_calc = {};
    struct layout_unit_option resolved = {};
    enum unit_diagnostic diagnostic;
    if (!resolve_length(value, basis, calc ? calc : &no_calc, &resolved, &diagnostic)) {
        *error = layout_refusal_from_unit_diagnostic(diagnostic);
        return false;
    }
    if (!resolved.some) {
        *error = refused;
        return false;
    }
    *out = resolved.value;
    return true;
}

// style_forms.rs:260-269
struct layout_unit_option style_text_style_used_line_height(const struct style_text_style *self) {
    if (self->properties.some) {
        const struct text_properties *properties = shared_text_properties_deref(&self->properties.value);
        if (properties->line_height_number.some) {
            double px = (double)properties->line_height_number.value * (double)self->font.size;
            struct layout_unit value;
            enum unit_diagnostic diagnostic;
            if (layout_unit_saturating_from_f64(px, ROUNDING_TRUNC, &value, &diagnostic))
                return (struct layout_unit_option){true, value};
            return (struct layout_unit_option){};
        }
    }
    return self->line_height;
}
