// engine/core-link/src/style.rs
#include "core-link.h"

struct computed_declaration_option style_metric_with_roles(const struct plan *plan, struct bindings_row b,
                                                           const struct plan_value *value,
                                                           enum metrics_column column,
                                                           struct style_roles allow_roles);
bool style_is_length(enum generated_style_id id);

// style.rs:71-119
// A class choice can omit a list's own padding on one arm, and a windowed section's footer
// chooses the margin below it. The product evaluates each arm through the parser instead of
// the literal metric link.
struct computed_declaration_option style_product_literal(const struct plan *plan, struct bindings_row b,
                                                         const struct plan_value *value,
                                                         enum metrics_column column, bool literal_colours) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_SAFE_AREA))
        return style_safe_area(value, column);
    struct style_roles allow_roles = literal_colours ? style_roles_pairs(column == METRICS_COLUMN_MAC)
                                                     : style_roles_read((struct metrics_column_option){});
    // A Mac session opens in the web column.
    enum metrics_column session = column == METRICS_COLUMN_MAC ? METRICS_COLUMN_WEB : column;
    struct slice_option text = plan_value_as_str(value);
    if (text.some && !b.written) {
        if (slice_in(text.value, "-exact-grouped-list-bottom", "-exact-grouped-compact-list-top"))
            return style_metric_with_roles(plan, b, value, column, allow_roles);
        // The section's top margin is a literal, which the session's column decides.
        if (slice_in(text.value, "-exact-grouped-section-bottom", "-exact-grouped-section-bottom-footer",
                     "-exact-grouped-compact-section-bottom"))
            return style_metric_with_roles(plan, b, value, session, allow_roles);
    }
    bool calculation = text.some && parse_math_function(text.value).some;
    struct generated_style_id_option id = bindings_row_style_id(b);
    if ((calculation || (literal_colours && b.written)) && id.some && style_is_length(id.value)
        && id.value != GENERATED_STYLE_ID_LINE_HEIGHT) {
        // An Apple product reads the lengths that its source writes in the web column.
        enum metrics_column read = literal_colours && b.written ? METRICS_COLUMN_WEB : session;
        return style_parse_in_column(plan, b, value, read);
    }
    return style_parse_with_roles(plan, b, value, allow_roles);
}

// style.rs:1338-1343
bool style_is_length(enum generated_style_id id) {
    struct style_prop_id_option operand = style_selection_style_operand(id);
    return operand.some && computed_open_style_supported(operand.value)
           && (id == GENERATED_STYLE_ID_FONT_SIZE || id == GENERATED_STYLE_ID_LINE_HEIGHT
               || style_prop_id_font_relative_length(operand.value));
}
