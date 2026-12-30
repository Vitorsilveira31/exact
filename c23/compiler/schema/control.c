// kernel/schema/src/control.rs
#include "schema.h"

// Whether an option holds `text`.
static bool option_is(struct slice_option option, struct slice text) {
    return option.some && slice_equal(option.value, text);
}

// control.rs:40-65
struct control_kind_option control_kind_from_parts(enum generated_node_type node_type,
                                                   struct slice_option control_type, struct slice_option role,
                                                   bool has_value_or_start) {
    if (node_type != GENERATED_NODE_TYPE_CONTROL) {
        bool color = node_type == GENERATED_NODE_TYPE_TEXT_INPUT && option_is(control_type, TEXT("color"));
        if (color)
            return (struct control_kind_option){true, CONTROL_KIND_COLOR};
        return (struct control_kind_option){};
    }
    // An absent type matches none of the names below, as an empty text does.
    struct slice type = control_type.some ? control_type.value : (struct slice){};
    enum control_kind kind = CONTROL_KIND_CHECKBOX;
    if (slice_is(type, "button"))
        kind = CONTROL_KIND_BUTTON;
    else if (slice_is(type, "progress"))
        kind = has_value_or_start ? CONTROL_KIND_PROGRESS_BAR : CONTROL_KIND_PROGRESS;
    else if (slice_is(type, "file"))
        kind = CONTROL_KIND_FILE;
    else if (slice_is(type, "select"))
        kind = CONTROL_KIND_SELECT;
    else if (slice_is(type, "range"))
        kind = option_is(role, TEXT("spinbutton")) ? CONTROL_KIND_STEPPER : CONTROL_KIND_RANGE;
    else if (slice_is(type, "date"))
        kind = CONTROL_KIND_DATE;
    else if (slice_is(type, "time"))
        kind = CONTROL_KIND_TIME;
    else if (slice_is(type, "datetime-local"))
        kind = CONTROL_KIND_DATE_TIME_LOCAL;
    else if (slice_is(type, "radio"))
        kind = CONTROL_KIND_RADIO;
    else if (option_is(role, TEXT("switch")))
        kind = CONTROL_KIND_SWITCH;
    return (struct control_kind_option){true, kind};
}

// control.rs:71-76
struct size_option control_text_maxlength(struct slice input_type, int64_t value) {
    if (slice_in(input_type, "text", "search", "url", "tel", "email", "password") && value >= 0)
        return (struct size_option){true, (size_t)value};
    return (struct size_option){};
}
