// contract/lower/src/control_roles.rs
#include "lower.h"

static const struct slice PROMINENT_1[] = {
    TEXT("filled"),
    TEXT("bordered-prominent"),
    TEXT("prominent-glass"),
    TEXT("prominent-clear-glass"),
};
static const struct slice_list PROMINENT = {(void *)PROMINENT_1, 4, 0};

// The style rows of the style named `name`, in the order the styles are declared.
static struct ast_attr_ref_list style_rows(struct style_decl_list styles, struct slice_option name) {
    struct ast_attr_ref_list out = {};
    if (!name.some)
        return out;
    EACH (style, styles)
        if (slice_equal(style->name, name.value))
            EACH (attr, style->attrs)
                PUSH(&out, attr);
    return out;
}

// The last attribute of `attrs` named `name`, or null.
static const struct ast_attr *rfind_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (attr, attrs)
        if (slice_equal(attr->name, name))
            return attr;
    return nullptr;
}

// The last attribute of `attrs` named `name`, or null.
static const struct ast_attr *rfind_ref(struct ast_attr_ref_list attrs, struct slice name) {
    EACH_BACK (attr, attrs)
        if (slice_equal((*attr)->name, name))
            return *attr;
    return nullptr;
}

// control_roles.rs:303-339
struct slice control_roles_found_stop(const struct control_roles_found *self) {
    struct icons_target_ref_list native = {};
    EACH (t, self->targets)
        if (!slice_is((*t)->name, "web"))
            PUSH(&native, *t);
    if (!native.count)
        return TEXT("");
    if (native.count == 1) {
        const struct icons_target *t = native.at[0];
        struct slice_option step = icons_without(t->name);
        if (step.some)
            return format(". The app ships {}; not shipping it? {} removes it", icons_target_described(t),
                          step.value);
        return format(". The app ships {}; not shipping it? delete those keys", icons_target_described(t));
    }
    struct slice_list ships = {};
    EACH (t, native)
        PUSH(&ships, icons_target_described(*t));
    struct slice_list steps = {};
    EACH (t, native) {
        struct slice_option step = icons_without((*t)->name);
        if (step.some)
            PUSH(&steps, format("{} removes {}", step.value, (*t)->name));
    }
    if (steps.count < native.count) {
        if (steps.count)
            PUSH(&steps, TEXT("otherwise delete its keys"));
        else
            PUSH(&steps, TEXT("delete its keys"));
    }
    return format(". The app ships {}; not shipping one? {}", control_roles_and(ships),
                  slice_join(steps, TEXT("; ")));
}

// control_roles.rs:352-356
struct ast_attr_ref_list lower_control_roles_rows_all(const struct lower_control_roles_rows *self) {
    struct ast_attr_ref_list out = {};
    for (uint32_t i = 0; i < self->own.count; i++)
        PUSH(&out, &self->own.at[i]);
    EACH (branch, self->branches)
        EACH (attr, *branch)
            PUSH(&out, *attr);
    return out;
}

// control_roles.rs:358-387
struct lower_control_roles_rows lower_control_roles_rows_of(struct ast_attr_list attrs,
                                                            struct style_decl_list styles) {
    struct ast_attr_ref_list_list branches = {};
    PUSH(&branches, (struct ast_attr_ref_list){});
    EACH (attr, attrs) {
        if (!slice_is(attr->name, "class"))
            continue;
        struct slice_option_list names = {};
        struct class_error error = {};
        if (!class_alternatives(&attr->value, &names, &error))
            continue;
        struct ast_attr_ref_list_list next = {};
        EACH (branch, branches)
            EACH (name, names) {
                struct ast_attr_ref_list row = COPY(*branch);
                EXTEND(&row, style_rows(styles, *name));
                PUSH(&next, row);
            }
        branches = next;
        if (!branches.count)
            PUSH(&branches, (struct ast_attr_ref_list){});
    }
    return (struct lower_control_roles_rows){attrs, branches};
}

// control_roles.rs:390-399
struct lower_control_roles_rows_list lower_control_roles_rows_split(struct lower_control_roles_rows self) {
    struct lower_control_roles_rows_list out = {};
    EACH (branch, self.branches)
        PUSH(&out,
             ((struct lower_control_roles_rows){self.own, LIST_OF(struct ast_attr_ref_list_list, *branch)}));
    return out;
}

// control_roles.rs:403-409
struct ast_attr_ref_list lower_control_roles_rows_holds(const struct lower_control_roles_rows *self,
                                                        struct slice name) {
    const struct ast_attr *own = rfind_attr(self->own, name);
    struct ast_attr_ref_list out = {};
    EACH (branch, self->branches)
        PUSH(&out, own ? own : rfind_ref(*branch, name));
    return out;
}

// control_roles.rs:412-418
struct slice_list lower_control_roles_rows_values(const struct lower_control_roles_rows *self,
                                                  struct slice name) {
    struct slice_list out = {};
    EACH (attr, lower_control_roles_rows_holds(self, name))
        if (*attr)
            control_roles_alternatives(&(*attr)->value, &out);
    EACH (text, out)
        *text = slice_ascii_lower(*text);
    return out;
}

// control_roles.rs:422-426
bool lower_control_roles_rows_always(const struct lower_control_roles_rows *self, struct slice name) {
    EACH (attr, lower_control_roles_rows_holds(self, name))
        if (!*attr || control_roles_clears(&(*attr)->value))
            return false;
    return true;
}

// control_roles.rs:429-439
bool lower_control_roles_rows_only(const struct lower_control_roles_rows *self, struct slice name,
                                   struct slice value) {
    EACH (attr, lower_control_roles_rows_holds(self, name)) {
        if (!*attr || control_roles_clears(&(*attr)->value))
            return false;
        struct slice_list words = {};
        control_roles_alternatives(&(*attr)->value, &words);
        if (!words.count)
            return false;
        EACH (word, words)
            if (!slice_equal_ignore_case(*word, value))
                return false;
    }
    return true;
}

// control_roles.rs:443-452
void control_roles_alternatives(const struct expr *e, struct slice_list *out) {
    switch (e->kind) {
    case EXPR_STR:
        PUSH(out, e->str.text);
        break;
    case EXPR_IDENT:
        PUSH(out, e->ident.name);
        break;
    case EXPR_TERNARY:
        control_roles_alternatives(e->ternary.yes, out);
        control_roles_alternatives(e->ternary.no, out);
        break;
    default:
        break;
    }
}

// control_roles.rs:455-459
bool control_roles_may_be(const struct expr *e, struct slice word) {
    struct slice_list words = {};
    control_roles_alternatives(e, &words);
    return slice_list_has(words, word);
}

// control_roles.rs:463-470
bool control_roles_authored(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return !slice_is(e->str.text, "auto");
    case EXPR_NONE:
        return false;
    case EXPR_TERNARY:
        return control_roles_authored(e->ternary.yes) || control_roles_authored(e->ternary.no);
    default:
        return true;
    }
}

// control_roles.rs:473-479
bool control_roles_clears(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return control_roles_clears(e->ternary.yes) || control_roles_clears(e->ternary.no);
    default:
        return false;
    }
}

// Whether a row of `name` is written with a value other than `false`.
static bool written_in(const struct lower_control_roles_rows *rows, struct slice name) {
    EACH (attr, lower_control_roles_rows_holds(rows, name))
        if (*attr && !((*attr)->value.kind == EXPR_BOOL && !(*attr)->value.bool_.value))
            return true;
    return false;
}

// Whether a row of `name` is written in some branch.
static bool holds_some(const struct lower_control_roles_rows *rows, struct slice name) {
    EACH (attr, lower_control_roles_rows_holds(rows, name))
        if (*attr)
            return true;
    return false;
}

// Whether one of `styles` is a prominent button style.
static bool prominent_style(struct slice_list styles) {
    EACH (style, styles)
        if (slice_list_has(PROMINENT, *style))
            return true;
    return false;
}

// control_roles.rs:484-559
struct slice_list control_roles_control(struct slice tag, struct expr_list positional,
                                        const struct lower_control_roles_rows *rows) {
    // A control always of the author's own (`appearance="none"`) paints its rows.
    if (lower_control_roles_rows_only(rows, TEXT("appearance"), TEXT("none")))
        return (struct slice_list){};
    bool is_switch = false;
    EACH (p, positional)
        if (controls_is_input_switch(tag, p)) {
            is_switch = true;
            break;
        }
    if (!is_switch)
        is_switch = slice_list_has(lower_control_roles_rows_values(rows, TEXT("role")), TEXT("switch"));
    struct slice_list kinds = {};
    if (slice_is(tag, "input")) {
        // Each `type` it may have (none written: a text field; a computed
        // one: no control this can name).
        struct slice_list types = lower_control_roles_rows_values(rows, TEXT("type"));
        if (!types.count && holds_some(rows, TEXT("type")))
            return (struct slice_list){};
        if (!types.count)
            PUSH(&types, TEXT(""));
        EACH (type, types) {
            if (slice_is(*type, "checkbox"))
                PUSH(&kinds, is_switch ? TEXT("switch") : TEXT("checkbox"));
            else if (slice_is(*type, "radio"))
                PUSH(&kinds, TEXT("radio"));
            else if (slice_is(*type, "range"))
                PUSH(&kinds, TEXT("range"));
            else if (slice_in(*type, "", "text", "search", "email", "url", "tel", "password", "number"))
                PUSH(&kinds, TEXT("field"));
        }
    } else if (slice_is(tag, "textarea")) {
        PUSH(&kinds, TEXT("textarea"));
    } else if (slice_is(tag, "progress")) {
        // A value: a bar. A timed progress (`start`, no value) is a bar on
        // the web and a spinner elsewhere (`progress:timed`, judged so).
        if (written_in(rows, TEXT("value")))
            PUSH(&kinds, TEXT("progress"));
        else if (written_in(rows, TEXT("start")))
            PUSH(&kinds, TEXT("progress:timed"));
        else
            PUSH(&kinds, TEXT("spinner"));
    } else if (slice_is(tag, "select")) {
        PUSH(&kinds, TEXT("select"));
    } else if (slice_is(tag, "button")
               && prominent_style(lower_control_roles_rows_values(rows, TEXT("buttonStyle")))) {
        PUSH(&kinds, TEXT("button-prominent"));
    }
    // A control that writes `disabled` is its `:disabled` row's, where the
    // table has one.
    struct slice_list out = {};
    bool disabled = written_in(rows, TEXT("disabled"));
    EACH (kind, kinds) {
        bool has_row = false;
        EACH (row, GENERATED_CONTROLS)
            if (slice_equal(row->control, *kind) && row->state.some
                && slice_is(row->state.value, "disabled")) {
                has_row = true;
                break;
            }
        if (disabled && has_row)
            PUSH(&out, format("{}:disabled", *kind));
        else
            PUSH(&out, *kind);
    }
    DEDUP(&out, slice_order);
    return out;
}

// control_roles.rs:562-571
struct slice control_roles_and(struct slice_list names) {
    if (!names.count)
        return TEXT("");
    if (names.count == 1)
        return names.at[0];
    struct slice rest = slice_join(SUBLIST(names, 0, names.count - 1), TEXT(", "));
    return format("{} and {}", rest, names.at[names.count - 1]);
}

// control_roles.rs:573-584
struct slice control_roles_host_name(struct slice host) {
    if (slice_is(host, "ios"))
        return TEXT("iOS");
    if (slice_is(host, "macos"))
        return TEXT("macOS");
    if (slice_is(host, "web"))
        return TEXT("the web's");
    if (slice_is(host, "linux"))
        return TEXT("Linux");
    if (slice_is(host, "windows"))
        return TEXT("Windows");
    if (slice_is(host, "terminal"))
        return TEXT("the terminal's");
    if (slice_is(host, "android"))
        return TEXT("Android");
    return host;
}

// control_roles.rs:586-597
struct slice control_roles_plural(struct slice control) {
    struct slice base = {};
    if (slice_strip_suffix(control, TEXT(":disabled"), &base))
        return format("disabled {}", control_roles_plural(base));
    if (slice_is(control, "switch"))
        return TEXT("switches");
    if (slice_is(control, "checkbox"))
        return TEXT("checkboxes");
    if (slice_is(control, "progress"))
        return TEXT("progress bars");
    if (slice_is(control, "button-prominent"))
        return TEXT("prominent buttons");
    return format("{}s", control);
}
