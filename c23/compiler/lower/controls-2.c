// contract/lower/src/controls.rs
#include "lower.h"

#define NEUTRAL_VALUE TEXT("-exact-neutral-value")

static bool controls_valid_filter(struct slice token);

static const struct generated_prop_id_slice_pair CONTROLS_CHECKBOX_PROPS_1[] = {
    {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("checkbox")},
};
static const struct generated_prop_id_slice_pair CONTROLS_RADIO_PROPS_1[] = {
    {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("radio")},
};
static const struct generated_prop_id_slice_pair CONTROLS_SLIDER_PROPS_1[] = {
    {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("slider")},
};
static const struct generated_prop_id_slice_pair CONTROLS_SPINBUTTON_PROPS_1[] = {
    {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("spinbutton")},
};
static const struct generated_prop_id_slice_pair CONTROLS_SELECT_MULTIPLE_PROPS_1[] = {
    {GENERATED_PROP_ID_TYPE, TEXT("select")},
    {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("listbox")},
};

// controls.rs:506-510
bool controls_email_input(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "type") && a->value.kind == EXPR_STR
            && slice_is_ignore_case(a->value.str.text, "email"))
            return true;
    return false;
}

// controls.rs:517-526
bool controls_drop_token(struct slice token) {
    struct slice lower = slice_ascii_lower(token);
    struct slice name;
    if (!slice_strip_prefix(lower, TEXT("x-exact/"), &name))
        return slice_is(lower, "files") || controls_valid_filter(lower);
    if (!name.length)
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint8_t b = name.at[i];
        if (!is_ascii_alphanumeric(b) && b != '-' && b != '.' && b != '_' && b != '+')
            return false;
    }
    return true;
}

// controls.rs:528-565
bool controls_file_input(struct ast_attr_list attrs, struct lower_error *error) {
    EACH (a, attrs)
        if (slice_is(a->name, "capture")) {
            *error = (struct lower_error){
                TEXT("lower-picker-capture"),
                TEXT("`capture` is not admitted on the picker; take a photo with an app native module behind "
                     "the "
                     "`device.camera` grant, as `apps/recorder` is for the microphone"),
                a->span,
            };
            return false;
        }
    const struct ast_attr *accept = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "accept")) {
            accept = a;
            break;
        }
    if (!accept)
        return true;
    if (accept->value.kind != EXPR_STR) {
        *error = (struct lower_error){
            TEXT("lower-picker-accept"),
            format("Write `accept` as a literal. {}", PICKER_ADMISSION),
            accept->span,
        };
        return false;
    }
    struct slice list = accept->value.str.text;
    struct syntax_span span = accept->value.str.span;
    uint32_t start = span.col + 1;
    struct slice_list parts = slice_split(list, TEXT(","));
    EACH (part, parts) {
        struct slice token = slice_trim(*part);
        if (token.length && !controls_valid_filter(token)) {
            uint32_t col = start + (uint32_t)(part->length - slice_trim_start(*part).length);
            // Escapes change the byte offsets in the decoded string.
            bool exact = span.end_col == span.col + (uint32_t)list.length + 2;
            *error = (struct lower_error){
                TEXT("lower-picker-accept"),
                format("Invalid file filter `{}`. {}", token, PICKER_ADMISSION),
                exact ? syntax_span_at(span.line, col, col + (uint32_t)token.length, span.source_id) : span,
            };
            return false;
        }
        start += (uint32_t)part->length + 1;
    }
    return true;
}

static bool controls_mime_word(struct slice s) {
    static const char SYMBOLS[] = "!#$%&'+-.^_`|~";
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = s.at[i];
        if (!is_ascii_alphanumeric(b) && !memchr(SYMBOLS, b, sizeof SYMBOLS - 1))
            return false;
    }
    return true;
}

// controls.rs:567-589
static bool controls_valid_filter(struct slice token) {
    struct slice ext;
    if (slice_strip_prefix(token, TEXT("."), &ext)) {
        if (!ext.length)
            return false;
        for (uint32_t i = 0; i < ext.length;) {
            uint32_t code = next_code_point(ext, &i);
            if (code == '/' || code == '\\' || code == '*' || is_whitespace(code))
                return false;
        }
        return true;
    }
    // MIME type without parameters. Only the media wildcards and */* are filters.
    struct slice kind, sub;
    if (!slice_split_once(token, TEXT("/"), &kind, &sub))
        return false;
    if (slice_is(sub, "*")) {
        struct slice lower = slice_ascii_lower(kind);
        return slice_in(lower, "*", "image", "audio", "video");
    }
    return controls_mime_word(kind) && controls_mime_word(sub);
}

// controls.rs:604-620
bool controls_stepper_attrs(struct slice_option control, struct ast_attr_list attrs,
                            struct ast_attr_list_syntax_span_pair_option *out, struct lower_error *error) {
    const struct ast_attr *stepper = controls_stepper(attrs);
    if (!stepper) {
        *out = (struct ast_attr_list_syntax_span_pair_option){};
        return true;
    }
    struct syntax_span at = stepper->span;
    if (!control.some || !slice_is(control.value, "range")) {
        *error = (struct lower_error){
            TEXT("lower-appearance"),
            TEXT("`appearance=\"-exact-stepper\"` is for an `input type=\"range\"`, whose value is always a "
                 "number "
                 "from `min` to `max`"),
            at,
        };
        return false;
    }
    struct ast_attr_list rest = {};
    EACH (a, attrs)
        if (!slice_is(a->name, "appearance"))
            PUSH(&rest, ast_attr_clone(a));
    *out = (struct ast_attr_list_syntax_span_pair_option){true, {rest, at}};
    return true;
}

// controls.rs:623-628
bool controls_full_width(struct slice tag, struct ast_attr_list attrs) {
    struct slice_option control = controls_input_control(tag, attrs);
    if (control.some && slice_is(control.value, "range") && !controls_stepper(attrs))
        return true;
    if (!slice_is(tag, "progress"))
        return false;
    EACH (a, attrs)
        if (slice_in(a->name, "value", "start"))
            return true;
    return false;
}

// controls.rs:634-699
struct tag controls_tag(struct slice kind, struct tag t) {
    if (slice_is(kind, "button"))
        return controls_native_tag();
    if (slice_is(kind, "select multiple")) {
        t.fixed_props = LIST_AT(struct generated_prop_id_slice_pair_list, CONTROLS_SELECT_MULTIPLE_PROPS_1);
        return t;
    }
    if (slice_is(kind, "file") || slice_in(kind, "date", "time", "datetime-local"))
        return (struct tag){.node_type = GENERATED_NODE_TYPE_CONTROL};
    if (slice_is(kind, "checkbox"))
        return (struct tag){.node_type = GENERATED_NODE_TYPE_CONTROL,
                            .fixed_props =
                                LIST_AT(struct generated_prop_id_slice_pair_list, CONTROLS_CHECKBOX_PROPS_1)};
    if (slice_is(kind, "radio"))
        return (struct tag){.node_type = GENERATED_NODE_TYPE_CONTROL,
                            .fixed_props =
                                LIST_AT(struct generated_prop_id_slice_pair_list, CONTROLS_RADIO_PROPS_1)};
    if (slice_is(kind, "range"))
        return (struct tag){.node_type = GENERATED_NODE_TYPE_CONTROL,
                            .fixed_styles = FULL_WIDTH,
                            .fixed_props =
                                LIST_AT(struct generated_prop_id_slice_pair_list, CONTROLS_SLIDER_PROPS_1)};
    if (slice_is(kind, "stepper"))
        return (struct tag){
            .node_type = GENERATED_NODE_TYPE_CONTROL,
            .fixed_props = LIST_AT(struct generated_prop_id_slice_pair_list, CONTROLS_SPINBUTTON_PROPS_1)};
    return t;
}

// Whether an attribute's value is a number to rewrite: one of the names, or an ARIA range value.
static bool controls_numeric_attr(struct slice_list names, struct slice_list aria, const struct ast_attr *a) {
    return (slice_list_has(names, a->name) || slice_list_has(aria, a->name)) && a->value.kind != EXPR_STR;
}

// controls.rs:707-752
struct ast_attr_list_option controls_range_attrs(struct slice tag, struct slice_option control,
                                                 struct ast_attr_list attrs) {
    // A text field's bounds take numbers as a range's do (LLP 1102 §3.12), a
    // number field's and a decimal pad's alike (`type="text" inputmode="decimal"
    // min=-1000`, whose negative bound gives the pad its ± key): `min`, `max`
    // and `step` are HTML's strings, and a number written for one is its text,
    // negative or positive. Its `value` stays its text: the field edits text,
    // and `1.` is on the way to `1.5`.
    struct slice_list names = {};
    if (control.some && slice_is(control.value, "range"))
        names =
            LIST_OF(struct slice_list, TEXT("value"), TEXT("min"), TEXT("max"), TEXT("step"), NEUTRAL_VALUE);
    else if (!control.some && slice_is(tag, "input"))
        names = LIST_OF(struct slice_list, TEXT("min"), TEXT("max"), TEXT("step"));
    else if (!control.some && slice_is(tag, "progress"))
        names = LIST_OF(struct slice_list, TEXT("value"), TEXT("max"));
    struct slice_list aria =
        LIST_OF(struct slice_list, TEXT("aria-valuenow"), TEXT("aria-valuemin"), TEXT("aria-valuemax"));
    bool any = false;
    EACH (a, attrs)
        if (controls_numeric_attr(names, aria, a)) {
            any = true;
            break;
        }
    if (!any)
        return (struct ast_attr_list_option){};
    struct ast_attr_list out = {};
    EACH (a, attrs) {
        if (!controls_numeric_attr(names, aria, a)) {
            PUSH(&out, ast_attr_clone(a));
            continue;
        }
        // A literal, negative or not, is its text at compile time; any
        // other number is written at run time.
        struct ast_attr attr = ast_attr_clone(a);
        struct f64_option n = values_numeric_literal(&a->value);
        if (n.some) {
            attr.value = (struct expr){.kind = EXPR_STR, .str = {js(n.value), expr_span(&a->value)}};
        } else {
            struct template_part part = {.kind = TEMPLATE_PART_EXPR, .expr = expr_clone(&a->value)};
            struct template_part_list parts = {};
            PUSH(&parts, part);
            attr.value = (struct expr){.kind = EXPR_TEMPLATE, .template = {parts, expr_span(&a->value)}};
        }
        PUSH(&out, attr);
    }
    return (struct ast_attr_list_option){true, out};
}

// controls.rs:761-796
bool controls_check_progress(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                             struct lower_error *error) {
    if (!slice_is(tag, "progress"))
        return true;
    bool valued = false;
    EACH (a, attrs)
        if (slice_in(a->name, "value", "start")) {
            valued = true;
            break;
        }
    const struct ast_attr *bad = nullptr;
    EACH (a, attrs)
        if (slice_in(a->name, "type", "aria-valuenow", "aria-valuemin", "aria-valuemax")
            || (slice_is(a->name, "max") && !valued)) {
            bad = a;
            break;
        }
    if (bad) {
        struct slice why;
        if (slice_is(bad->name, "type"))
            why = TEXT(
                "it is the platform's progress bar with a `value` and its activity indicator without one");
        else if (slice_is(bad->name, "max"))
            why =
                TEXT("`max` is the top of the bar a `value` makes; without one it is the platform's activity "
                     "indicator");
        else
            why =
                format("its `value` and `max` are its range, which every platform reads (`{}` is for a drawn "
                       "`role=\"progressbar\"`)",
                       bad->name);
        *error = (struct lower_error){
            TEXT("lower-attr-tag"),
            format("`progress` takes no `{}`: {}", bad->name, why),
            bad->span,
        };
        return false;
    }
    const struct ast_node *child = FIRST(children);
    if (child) {
        *error = (struct lower_error){
            TEXT("lower-void"),
            TEXT(
                "`progress` takes no children: it is the platform's own control (name it with `aria-label`)"),
            ast_node_span(child),
        };
        return false;
    }
    return true;
}

// controls.rs:802-830
bool lower_lowerer_control_word(struct lower_lowerer *self, struct slice tag, const struct expr *word,
                                struct slice_option control, struct ast_attr_list attrs,
                                struct bindings_row_list *bindings, bool *out, struct lower_error *error) {
    enum generated_prop_id id;
    struct plan_code expr;
    if (controls_is_input_switch(tag, word)) {
        if (!control.some || !slice_is(control.value, "checkbox")) {
            *error = (struct lower_error){
                TEXT("lower-attr-tag"),
                TEXT("`switch` belongs to `input type=\"checkbox\"`"),
                expr_span(word),
            };
            return false;
        }
        id = GENERATED_PROP_ID_ACCESSIBILITY_ROLE;
        expr = lower_lowerer_fixed(self, false, TEXT("switch"));
    } else if (controls_is_input_multiple(tag, word)) {
        if ((!control.some || !slice_is(control.value, "file")) && !controls_email_input(attrs)) {
            *error = (struct lower_error){TEXT("lower-attr-tag"), MULTIPLE_OWNER, expr_span(word)};
            return false;
        }
        id = GENERATED_PROP_ID_MULTIPLE;
        expr = plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = true});
    } else {
        *out = false;
        return true;
    }
    // The word is the author's.
    PUSH(bindings, lower_prop_row(id, expr, true));
    *out = true;
    return true;
}

// controls.rs:836-849
bool controls_derived_rows(struct bindings_row_list *bindings) {
    uint16_t checked = GENERATED_PROP_ID_CHECKED;
    const struct bindings_row *found = nullptr;
    EACH_BACK (b, *bindings)
        if (b->kind == BINDING_KIND_PROP && b->id == checked) {
            found = b;
            break;
        }
    if (!found)
        return false;
    struct plan_code expr = found->expr;
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_ACCESSIBILITY_CHECKED, expr, IMPLIED));
    return true;
}
