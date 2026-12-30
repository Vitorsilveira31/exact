// contract/lower/src/controls.rs
#include "lower.h"

#define NEUTRAL_VALUE TEXT("-exact-neutral-value")
#define DROP_ADMISSION                                                                                       \
    TEXT("Name one type of your app, such as `x-exact/landmark`. On the web, use a comma-separated list of " \
         "extensions (`.zip`), MIME types (`application/zip`), `image/*`, `audio/*`, `video/*`, `files` "    \
         "for any file, `text/plain` and `text/uri-list`.")
static const struct generated_style_id_slice_pair FULL_WIDTH_1[] = {{GENERATED_STYLE_ID_WIDTH, TEXT("100%")}};
const struct generated_style_id_slice_pair_list FULL_WIDTH = {(void *)FULL_WIDTH_1, 1, 0};
static const struct generated_style_id_slice_pair CONTAINED_1[] = {
    {GENERATED_STYLE_ID_MAX_WIDTH, TEXT("100%")}};
const struct generated_style_id_slice_pair_list CONTAINED = {(void *)CONTAINED_1, 1, 0};

static bool controls_needs_type_lowercase(const struct expr *value);
static struct expr_option controls_canonical_type_expr(const struct expr *value);

// The first attribute named `name`, or null.
static const struct ast_attr *controls_find(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static uint32_t controls_count(struct ast_attr_list attrs, struct slice name) {
    uint32_t count = 0;
    EACH (a, attrs)
        count += slice_equal(a->name, name);
    return count;
}

static bool controls_err(struct slice id, struct slice message, struct syntax_span span,
                         struct lower_error *error) {
    *error = (struct lower_error){id, message, span};
    return false;
}

static bool controls_refuse_group(struct syntax_span span, struct slice why, struct lower_error *error) {
    return controls_err(TEXT("lower-glass-group"), format("`glassGroup` {}", why), span, error);
}

// The text of a `type` that names a control, which the compiler does not read as a text field.
static struct slice_option controls_without_control_type(const struct expr *value) {
    if (value->kind == EXPR_STR) {
        struct slice kind = value->str.text;
        bool named = slice_is_ignore_case(kind, "password") || slice_is_ignore_case(kind, "hidden")
                     || slice_is_ignore_case(kind, "color");
        return named ? (struct slice_option){true, kind} : (struct slice_option){};
    }
    if (value->kind == EXPR_TERNARY) {
        struct slice_option yes = controls_without_control_type(value->ternary.yes);
        return yes.some ? yes : controls_without_control_type(value->ternary.no);
    }
    if (value->kind == EXPR_LET)
        return controls_without_control_type(value->let.body);
    return (struct slice_option){};
}

static bool controls_is_number(struct slice text) {
    double n = 0;
    return slice_f64(slice_trim(text), &n) && isfinite(n);
}

// controls.rs:22-24
bool controls_labelable(struct slice tag) {
    return slice_in(tag, "input", "textarea", "select");
}

// HTML's `input type` is ASCII-case-insensitive. Keep the prop every host reads in its canonical
// lowercase spelling as well as classifying it that way.
// controls.rs:29-58
struct ast_attr_list_option controls_canonical_type_attrs(struct slice tag, struct ast_attr_list attrs) {
    if (!slice_is(tag, "input"))
        return (struct ast_attr_list_option){};
    const struct ast_attr *type_attr = controls_find(attrs, TEXT("type"));
    if (!type_attr || !controls_needs_type_lowercase(&type_attr->value))
        return (struct ast_attr_list_option){};
    struct expr_option value = controls_canonical_type_expr(&type_attr->value);
    if (!value.some)
        return (struct ast_attr_list_option){};
    struct ast_attr_list out = {};
    EACH (a, attrs) {
        struct ast_attr attr = ast_attr_clone(a);
        if (slice_is(a->name, "type"))
            attr.value = expr_clone(&value.value);
        PUSH(&out, attr);
    }
    return (struct ast_attr_list_option){true, out};
}

// controls.rs:60-67
static bool controls_needs_type_lowercase(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        for (uint32_t i = 0; i < value->str.text.length; i++)
            if (value->str.text.at[i] >= 'A' && value->str.text.at[i] <= 'Z')
                return true;
        return false;
    case EXPR_TERNARY:
        return controls_needs_type_lowercase(value->ternary.yes)
               || controls_needs_type_lowercase(value->ternary.no);
    case EXPR_LET:
        return controls_needs_type_lowercase(value->let.body);
    default:
        return false;
    }
}

// controls.rs:69-91
static struct expr_option controls_canonical_type_expr(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR: {
        struct expr out = {EXPR_STR, .str = {slice_ascii_lower(value->str.text), value->str.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_TERNARY: {
        struct expr_option yes = controls_canonical_type_expr(value->ternary.yes);
        if (!yes.some)
            return (struct expr_option){};
        struct expr_option no = controls_canonical_type_expr(value->ternary.no);
        if (!no.some)
            return (struct expr_option){};
        struct expr out = {EXPR_TERNARY, .ternary = {.condition = BOX(expr_clone(value->ternary.condition)),
                                                     .yes = BOX(yes.value),
                                                     .no = BOX(no.value),
                                                     .span = value->ternary.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_LET: {
        struct expr_option body = controls_canonical_type_expr(value->let.body);
        if (!body.some)
            return (struct expr_option){};
        struct expr out = {EXPR_LET, .let = {.name = value->let.name,
                                             .value = BOX(expr_clone(value->let.value)),
                                             .body = BOX(body.value),
                                             .span = value->let.span}};
        return (struct expr_option){true, out};
    }
    default:
        return (struct expr_option){};
    }
}

// controls.rs:93-98
bool controls_material_attribute(struct slice name) {
    return slice_in(name, "backgroundMaterial", "glassGroup", "glassInteractive", "-exact-glass-tint");
}

// A backdrop sits behind a box's children. A leaf paints on its own layer, beneath any backdrop
// inserted as a child (LLP 1053.000).
// controls.rs:102-151
bool controls_check_material_placement(struct slice tag, enum generated_node_type kind,
                                       struct ast_attr_list attrs, struct lower_error *error) {
    if (kind == GENERATED_NODE_TYPE_TEXT || kind == GENERATED_NODE_TYPE_IMAGE
        || kind == GENERATED_NODE_TYPE_CANVAS || kind == GENERATED_NODE_TYPE_VIDEO) {
        const struct ast_attr *attr = nullptr;
        EACH (a, attrs)
            if (controls_material_attribute(a->name)) {
                attr = a;
                break;
            }
        if (attr) {
            struct slice id = slice_is(attr->name, "glassGroup") ? TEXT("lower-glass-group")
                                                                 : TEXT("lower-material-placement");
            return controls_err(
                id, format("Move `{}` from `{}` to an enclosing `box`, `row` or `column`.", attr->name, tag),
                attr->span, error);
        }
    }
    const struct ast_attr *group = controls_find(attrs, TEXT("glassGroup"));
    if (!group)
        return true;
    const struct ast_attr *material = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "backgroundMaterial") || slice_is(a->name, "backdrop-filter")) {
            material = a;
            break;
        }
    if (material)
        return controls_refuse_group(group->span,
                                     format("and `{}` on one element: the group's glass would fuse with the "
                                            "element's own; put the group on "
                                            "the parent",
                                            material->name),
                                     error);
    struct ast_attr_ref_list refs = {};
    EACH (a, attrs)
        PUSH(&refs, a);
    struct overflow_overflow overflow = overflow_overflow_of(refs, TEXT("visible"));
    bool scrolls = overflow_overflow_may_scroll(&overflow);
    if (generated_node_type_scrolls_by_default(kind) || scrolls)
        return controls_refuse_group(
            group->span, TEXT("on an element that scrolls: put the group on a child inside the scroll"),
            error);
    return true;
}

// controls.rs:153-238
bool controls_check_link_interactions(struct slice tag, enum generated_node_type kind,
                                      struct ast_attr_list attrs, struct lower_error *error) {
    const struct ast_attr *drag_first = nullptr, *drop_first = nullptr, *springload = nullptr;
    EACH (a, attrs) {
        if (!drag_first
            && slice_in(a->name, "draggable", "dataTransfer", "dragstart", "dragend", "-exact-lift-shape",
                        "-exact-lift-background"))
            drag_first = a;
        else if (!drop_first && slice_in(a->name, "dropAccept", "dropReject"))
            drop_first = a;
        else if (!springload && slice_is(a->name, "springload"))
            springload = a;
    }
    if (drag_first) {
        if (!slice_is(tag, "link") || controls_count(attrs, TEXT("href")) != 1
            || controls_count(attrs, TEXT("draggable")) != 1
            || controls_count(attrs, TEXT("dataTransfer")) != 1)
            return controls_err(TEXT("lower-attr-tag"),
                                TEXT("use draggable and dataTransfer together on a link with an href"),
                                drag_first->span, error);
    }
    if (drop_first) {
        if (kind != GENERATED_NODE_TYPE_VIEW && kind != GENERATED_NODE_TYPE_PRESSABLE
            && kind != GENERATED_NODE_TYPE_SCROLL_VIEW && kind != GENERATED_NODE_TYPE_LIST)
            return controls_err(TEXT("lower-attr-tag"),
                                TEXT("put dropAccept on a container, link, scroll view or list"),
                                drop_first->span, error);
        if (controls_count(attrs, TEXT("drop")) != 1 || controls_count(attrs, TEXT("dropAccept")) != 1
            || controls_count(attrs, TEXT("dropReject")) > 1)
            return controls_err(TEXT("lower-attr-tag"),
                                TEXT("use dropAccept with one drop handler and at most one dropReject list"),
                                drop_first->span, error);
        const struct ast_attr *accept = controls_find(attrs, TEXT("dropAccept"));
        struct slice_option wrong = {};
        if (accept->value.kind == EXPR_STR) {
            struct slice list = accept->value.str.text;
            if (controls_count(attrs, TEXT("dropReject")) == 1
                && (slice_contains(list, TEXT(",")) || !slice_starts(list, TEXT("x-exact/")))) {
                wrong =
                    (struct slice_option){true, TEXT("`dropReject` excludes items of one type of your app.")};
            } else {
                EACH (piece, slice_split(list, TEXT(","))) {
                    struct slice token = slice_trim(*piece);
                    if (!controls_drop_token(token)) {
                        wrong = (struct slice_option){true, format("`dropAccept` cannot name `{}`.", token)};
                        break;
                    }
                }
            }
        } else {
            wrong = (struct slice_option){true, TEXT("Write `dropAccept` as a literal.")};
        }
        if (wrong.some)
            return controls_err(TEXT("lower-attr-value"), format("{} {}", wrong.value, DROP_ADMISSION),
                                accept->span, error);
    }
    if (springload && (!slice_is(tag, "link") || !controls_find(attrs, TEXT("href"))))
        return controls_err(TEXT("lower-attr-tag"), TEXT("use springload on a link with an href"),
                            springload->span, error);
    return true;
}

// controls.rs:242-265
bool controls_check_neutral_value(struct slice_option control, struct ast_attr_list attrs,
                                  struct lower_error *error) {
    const struct ast_attr *a = controls_find(attrs, NEUTRAL_VALUE);
    if (!a)
        return true;
    if (!control.some || !slice_is(control.value, "range"))
        return controls_err(
            TEXT("lower-attr-tag"),
            TEXT("use `-exact-neutral-value` on an `input type=\"range\"`, whose fill starts there"), a->span,
            error);
    if ((a->value.kind == EXPR_STR && !controls_is_number(a->value.str.text)) || a->value.kind == EXPR_BOOL)
        return controls_err(TEXT("lower-attr-value"),
                            TEXT("`-exact-neutral-value` takes a number between `min` and `max`"), a->span,
                            error);
    return true;
}

// HTML's `list` names suggestions for a range or a text field, and does not apply to a password or a
// hidden input. A browser offers them for a date, a time or a colour too, which is not admitted.
// controls.rs:269-301
bool controls_check_suggestions(struct slice tag, struct slice_option control, struct ast_attr_list attrs,
                                struct lower_error *error) {
    const struct ast_attr *list = controls_find(attrs, TEXT("list"));
    if (!list)
        return true;
    const struct ast_attr *kind = controls_find(attrs, TEXT("type"));
    struct slice_option known = control;
    if (!known.some && kind)
        known = controls_without_control_type(&kind->value);
    if (native_is_module_tag(tag))
        return true;
    struct slice why = {};
    if (!slice_is(tag, "input"))
        why = format("`list` names the `datalist` of an `input`, not of `{}`", tag);
    else if (!known.some || slice_is(known.value, "range"))
        return true;
    else if (slice_is(known.value, "stepper"))
        why = TEXT("a stepper has no track to mark. Remove `list`, or remove `appearance=\"-exact-stepper\"` "
                   "to show "
                   "a slider");
    else
        why = format("`list` works on a text field and on `input type=\"range\"`, not on `type=\"{}\"`",
                     known.value);
    return controls_err(TEXT("lower-attr-tag"), why, list->span, error);
}

// @ref LLP 1141.002 D1 — a search tab keeps its tab role. Links and forms use `rel` for HTML link
// types.
// controls.rs:305-339
bool controls_check_rel_and_tab_role(struct slice tag, bool in_text, struct ast_attr_list attrs,
                                     struct lower_error *error) {
    const struct ast_attr *role_attr = controls_find(attrs, TEXT("role"));
    struct slice_option role = {};
    if (role_attr && role_attr->value.kind == EXPR_STR)
        role = (struct slice_option){true, role_attr->value.str.text};
    if (role.some && slice_is(role.value, "search") && controls_find(attrs, TEXT("aria-controls")))
        return controls_err(
            TEXT("lower-attr-value"),
            TEXT("a tablist owns only tabs (WAI-ARIA), so keep `role=\"tab\"`; write `rel=\"search\"` "
                 "to make this the app's search tab"),
            role_attr->span, error);
    const struct ast_attr *rel = controls_find(attrs, TEXT("rel"));
    if (rel) {
        bool inline_link = in_text && slice_is(tag, "text") && controls_find(attrs, TEXT("href")) != nullptr;
        if (!slice_in(tag, "link", "form") && !inline_link && !(role.some && slice_is(role.value, "tab")))
            return controls_err(
                TEXT("lower-attr-tag"),
                TEXT("`rel` belongs to `link` and `form`, to inline `text` with `href`, or to a root "
                     "tab with `role=\"tab\"`. Use `rel=\"search\"` for the app's search tab."),
                rel->span, error);
    }
    return true;
}

// The form control an element is (LLP 1069.001 D1), refusing a bound `type` that could name a
// control: the node type is chosen when the view compiles, from the literal. A choice between text
// fields' types stays a text field and is bound. A `select` is one; it takes no `type`.
// controls.rs:345-504
bool controls_control(struct slice tag, struct ast_attr_list attrs, bool native_button,
                      struct slice_option *out, struct lower_error *error) {
    TRY(text_axis_vertical(tag, attrs, error));
    if (!slice_is(tag, "textarea")) {
        const struct ast_attr *rows = controls_find(attrs, TEXT("rows"));
        if (rows)
            return controls_err(TEXT("lower-attr-tag"), TEXT("HTML rows belongs to textarea"), rows->span,
                                error);
    }
    if (!slice_in(tag, "input", "textarea")) {
        const struct ast_attr *maxlength = controls_find(attrs, TEXT("maxlength"));
        if (maxlength)
            return controls_err(TEXT("lower-attr-tag"), TEXT("HTML maxlength belongs to input or textarea"),
                                maxlength->span, error);
    }
    // @ref LLP 1069.011 D1, D2 — a native button, and its style nowhere else.
    if (slice_is(tag, "button") && native_button) {
        const struct ast_attr *checked = controls_find(attrs, TEXT("checked"));
        if (checked)
            return controls_err(TEXT("lower-attr-tag"),
                                TEXT("`checked` belongs to `input type=\"checkbox\"`, not `button`"),
                                checked->span, error);
        *out = (struct slice_option){true, TEXT("button")};
        return true;
    }
    // An author's: the grouped sheet sizes a row's switch by the platform's metric (LLP 1115.002 D6),
    // which is the compiler's row and not theirs.
    const struct ast_attr *style = nullptr;
    EACH (a, attrs)
        if (a->written
            && slice_in(a->name, "-exact-control-size", "-exact-corner-style", "-exact-sizing-titles")) {
            style = a;
            break;
        }
    if (style)
        return controls_err(
            TEXT("lower-button-style-attr"),
            format("`{}` belongs to a native button: `button appearance=\"auto\"`", style->name), style->span,
            error);
    const struct ast_attr *button_style = controls_find(attrs, TEXT("buttonStyle"));
    if (button_style)
        return controls_err(TEXT("lower-button-style"),
                            TEXT("`buttonStyle` styles a native button: `button appearance=\"auto\"`"),
                            button_style->span, error);
    if (slice_is(tag, "select")) {
        const struct ast_attr *select_attr = controls_find(attrs, TEXT("select"));
        if (select_attr)
            return controls_err(
                TEXT("lower-attr-tag"),
                TEXT("`select` uses `change=handler` when an option is chosen; `select=` is text "
                     "selection"),
                select_attr->span, error);
        const struct ast_attr *taken = nullptr;
        EACH (a, attrs)
            if (slice_in(a->name, "type", "checked", "name")) {
                taken = a;
                break;
            }
        if (taken)
            return controls_err(TEXT("lower-attr-tag"),
                                format("`select` takes no `{}`: its options are its choices", taken->name),
                                taken->span, error);
        if (controls_select_multiple(tag, attrs))
            TRY(multiple_check_multiple(attrs, error));
        *out = (struct slice_option){true, TEXT("select")};
        return true;
    }
    if (!slice_is(tag, "input")) {
        // (An `iframe`'s `name` is HTML's: its frame's browsing context name, the target a page names it
        // by, never in its URL.)
        const struct ast_attr *bad = nullptr;
        EACH (a, attrs)
            if (slice_is(a->name, "checked") || (slice_is(a->name, "name") && !slice_is(tag, "iframe"))) {
                bad = a;
                break;
            }
        if (bad) {
            struct slice owner = slice_is(bad->name, "name") ? TEXT("radio") : TEXT("checkbox");
            return controls_err(
                TEXT("lower-attr-tag"),
                format("`{}` belongs to `input type=\"{}\"`, not `{}`", bad->name, owner, tag), bad->span,
                error);
        }
        *out = (struct slice_option){};
        return true;
    }
    const struct ast_attr *type_attr = controls_find(attrs, TEXT("type"));
    if (type_attr) {
        struct slice_option unsupported = controls_unsupported_input_type(&type_attr->value);
        if (unsupported.some)
            return controls_err(
                TEXT("lower-input-type"),
                format("`input type=\"{}\"` is a non-text control Exact does not support; use `button` "
                       "for an action",
                       unsupported.value),
                type_attr->span, error);
        if (type_attr->value.kind != EXPR_STR && !controls_text_input_type(&type_attr->value))
            return controls_err(
                TEXT("lower-input-type"),
                TEXT("`input`'s `type` is a literal (`type=\"text\"`, `\"password\"`, `\"checkbox\"`, "
                     "…), or a choice between text fields' (`type=shown ? \"text\" : \"password\"`): "
                     "it picks the kind of node when the view compiles"),
                type_attr->span, error);
    }
    struct slice_option input_kind = controls_input_control(tag, attrs);
    bool checkbox_or_radio =
        input_kind.some && (slice_is(input_kind.value, "checkbox") || slice_is(input_kind.value, "radio"));
    if (!checkbox_or_radio) {
        const struct ast_attr *checked = controls_find(attrs, TEXT("checked"));
        if (checked)
            return controls_err(
                TEXT("lower-attr-tag"),
                TEXT("`checked` belongs to `input type=\"checkbox\"` and `\"radio\"`; a text field's "
                     "is `value`"),
                checked->span, error);
    }
    if (!(input_kind.some && slice_is(input_kind.value, "radio"))) {
        const struct ast_attr *group = controls_find(attrs, TEXT("name"));
        if (group)
            return controls_err(
                TEXT("lower-attr-tag"),
                TEXT("`name` groups `input type=\"radio\"`s: the radios of one name are exclusive"),
                group->span, error);
    }
    if (input_kind.some && slice_is(input_kind.value, "file")) {
        TRY(controls_file_input(attrs, error));
    } else {
        const struct ast_attr *bad = nullptr;
        EACH (a, attrs)
            if (slice_in(a->name, "accept", "capture")
                || (slice_is(a->name, "multiple") && !controls_email_input(attrs))) {
                bad = a;
                break;
            }
        if (bad) {
            struct slice message = slice_is(bad->name, "multiple")
                                       ? MULTIPLE_OWNER
                                       : format("`{}` belongs to `input type=\"file\"`", bad->name);
            return controls_err(TEXT("lower-attr-tag"), message, bad->span, error);
        }
    }
    *out = input_kind;
    return true;
}
