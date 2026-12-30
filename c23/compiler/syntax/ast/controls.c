// contract/syntax/src/ast/controls.rs
#include "../syntax.h"

static const struct slice UNSUPPORTED_INPUT_TYPES[] = {TEXT("button"), TEXT("submit"), TEXT("reset"),
                                                       TEXT("image")};
static const struct slice CONTROL_TYPES[] = {TEXT("checkbox"),      TEXT("radio"), TEXT("file"),
                                             TEXT("range"),         TEXT("date"),  TEXT("time"),
                                             TEXT("datetime-local")};

// The first attribute named `name`, or null.
static const struct ast_attr *attr_named(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// The last attribute named `name`, or null.
static const struct ast_attr *attr_last_named(struct ast_attr_list attrs, const char *name) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// controls.rs:119-121
bool controls_is_scroll_document(struct slice tag, const struct expr *positional) {
    return slice_is(tag, "scroll") && positional->kind == EXPR_IDENT
           && slice_is(positional->ident.name, "document");
}

// controls.rs:126-128
bool controls_is_input_switch(struct slice tag, const struct expr *positional) {
    return slice_is(tag, "input") && positional->kind == EXPR_IDENT
           && slice_is(positional->ident.name, "switch");
}

// controls.rs:133-135
bool controls_is_input_multiple(struct slice tag, const struct expr *positional) {
    return slice_is(tag, "input") && positional->kind == EXPR_IDENT
           && slice_is(positional->ident.name, "multiple");
}

// controls.rs:138-140
bool controls_is_positional_keyword(struct slice tag, const struct expr *value) {
    return controls_is_scroll_document(tag, value) || controls_is_input_switch(tag, value)
           || controls_is_input_multiple(tag, value);
}

// controls.rs:144-146
bool controls_select_multiple(struct slice tag, struct ast_attr_list attrs) {
    return slice_is(tag, "select") && attr_named(attrs, "multiple");
}

// controls.rs:155-169
struct slice_option controls_input_control(struct slice tag, struct ast_attr_list attrs) {
    if (slice_is(tag, "select"))
        return (struct slice_option){true, TEXT("select")};
    if (!slice_is(tag, "input"))
        return (struct slice_option){};
    const struct ast_attr *type = attr_named(attrs, "type");
    if (type && type->value.kind == EXPR_STR)
        return controls_control_type(type->value.str.text);
    return (struct slice_option){};
}

// controls.rs:172-176
const struct ast_attr *controls_stepper(struct ast_attr_list attrs) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "appearance") && a->value.kind == EXPR_STR
            && slice_is(a->value.str.text, "-exact-stepper"))
            return a;
    return nullptr;
}

// controls.rs:179-188
struct slice_option_slice_list_pair controls_menu_words(struct slice placement) {
    uint32_t start = slice_find(placement, TEXT("menu("), 0);
    uint32_t end = NONE;
    if (start != NONE) {
        uint32_t close = slice_find(placement, TEXT(")"), start);
        if (close != NONE)
            end = close + 1;
    }
    struct slice_option title = {};
    struct slice head = placement;
    struct slice tail = TEXT("");
    if (start != NONE && end != NONE) {
        title = (struct slice_option){true, slice_range(placement, start, end)};
        head = slice_to(placement, start);
        tail = slice_from(placement, end);
    }
    struct slice_list words = slice_split_whitespace(head);
    EXTEND(&words, slice_split_whitespace(tail));
    return (struct slice_option_slice_list_pair){title, words};
}

// controls.rs:191-193
bool controls_selection_menu(struct slice placement) {
    return slice_is(placement, "selection") || slice_is(placement, "selection only");
}

// controls.rs:198-216
struct slice_option controls_payload_control(struct slice tag, struct ast_attr_list attrs) {
    if (slice_is(tag, "iframe") && attr_named(attrs, "messageOrigins"))
        return (struct slice_option){true, TEXT("iframe origins")};
    if (slice_is(tag, "iframe"))
        return (struct slice_option){true, TEXT("iframe")};
    if (slice_is(tag, "image"))
        return (struct slice_option){true, TEXT("image")};
    if (slice_is(tag, "button")) {
        const struct ast_attr *menu = attr_last_named(attrs, "-exact-menu");
        if (menu && menu->value.kind == EXPR_STR && controls_selection_menu(menu->value.str.text))
            return (struct slice_option){true, TEXT("selection")};
        return (struct slice_option){};
    }
    if (slice_is(tag, "input") && !controls_input_control(tag, attrs).some)
        return (struct slice_option){true, TEXT("field")};
    if (slice_is(tag, "textarea") && attr_named(attrs, "atoms"))
        return (struct slice_option){true, TEXT("markdown")};
    if (slice_is(tag, "textarea")) {
        const struct ast_attr *markup = attr_named(attrs, "markup");
        bool markdown =
            markup && !(markup->value.kind == EXPR_STR && slice_is(markup->value.str.text, "none"));
        return (struct slice_option){true, markdown ? TEXT("markdown") : TEXT("field")};
    }
    if (controls_select_multiple(tag, attrs))
        return (struct slice_option){true, TEXT("select multiple")};
    return controls_input_control(tag, attrs);
}

// controls.rs:221-223
bool controls_edits_text(struct slice_option control) {
    return control.some && (slice_is(control.value, "field") || slice_is(control.value, "markdown"));
}

// controls.rs:227-239
struct slice_option controls_control_type(struct slice t) {
    for (size_t i = 0; i < sizeof CONTROL_TYPES / sizeof *CONTROL_TYPES; i++) {
        if (slice_equal_ignore_case(t, CONTROL_TYPES[i]))
            return (struct slice_option){true, CONTROL_TYPES[i]};
    }
    return (struct slice_option){};
}

// controls.rs:244-265
struct slice_option controls_unsupported_input_type(const struct expr *value) {
    struct slice_option found = {};
    switch (value->kind) {
    case EXPR_STR:
        for (size_t i = 0; i < sizeof UNSUPPORTED_INPUT_TYPES / sizeof *UNSUPPORTED_INPUT_TYPES; i++) {
            if (slice_equal_ignore_case(value->str.text, UNSUPPORTED_INPUT_TYPES[i]))
                return (struct slice_option){true, value->str.text};
        }
        return found;
    case EXPR_TERNARY:
        found = controls_unsupported_input_type(value->ternary.yes);
        if (!found.some)
            found = controls_unsupported_input_type(value->ternary.no);
        return found;
    case EXPR_MATCH:
        found = controls_unsupported_input_type(value->match.some);
        if (!found.some)
            found = controls_unsupported_input_type(value->match.none);
        return found;
    case EXPR_ENUM_MATCH:
        EACH (arm, value->enum_match.arms) {
            found = controls_unsupported_input_type(&arm->body);
            if (found.some)
                return found;
        }
        return found;
    case EXPR_LET:
        return controls_unsupported_input_type(value->let.body);
    default:
        return found;
    }
}

// controls.rs:274-281
bool controls_text_input_type(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        return !controls_control_type(value->str.text).some && !controls_unsupported_input_type(value).some;
    case EXPR_TERNARY:
        return controls_text_input_type(value->ternary.yes) && controls_text_input_type(value->ternary.no);
    case EXPR_LET:
        return controls_text_input_type(value->let.body);
    default:
        return false;
    }
}
