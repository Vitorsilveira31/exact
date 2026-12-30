// contract/lower/src/controls.rs
#include "lower.h"

#define BUTTON_ALTERNATIVE TEXT("write a custom `button` (without `appearance=\"auto\"`) there")

static const struct generated_style_id_slice_pair CONTROLS_NATIVE_STYLES_1[] = {
    {GENERATED_STYLE_ID_APPEARANCE, TEXT("auto")},
    {GENERATED_STYLE_ID_DISPLAY, TEXT("flex")},
    {GENERATED_STYLE_ID_BOX_SIZING, TEXT("border-box")},
};
static const struct generated_style_id_slice_pair_list CONTROLS_NATIVE_STYLES = {
    (void *)CONTROLS_NATIVE_STYLES_1, 3, 0};
static const struct generated_prop_id_slice_pair CONTROLS_NATIVE_PROPS_1[] = {
    {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("button")},
    {GENERATED_PROP_ID_TYPE, TEXT("button")},
};
static const struct generated_prop_id_slice_pair_list CONTROLS_NATIVE_PROPS = {
    (void *)CONTROLS_NATIVE_PROPS_1, 2, 0};

static const struct slice BUTTON_DISPLAY_VALUES_1[] = {TEXT("flex"), TEXT("none")};
static const struct slice_list BUTTON_DISPLAY_VALUES = {(void *)BUTTON_DISPLAY_VALUES_1, 2, 0};
static const struct slice BUTTON_CENTER_1[] = {TEXT("center")};
static const struct slice_list BUTTON_CENTER = {(void *)BUTTON_CENTER_1, 1, 0};
static const struct slice BUTTON_FLEX_DIRECTIONS_1[] = {TEXT("row"), TEXT("column")};
static const struct slice_list BUTTON_FLEX_DIRECTIONS = {(void *)BUTTON_FLEX_DIRECTIONS_1, 2, 0};
static const struct slice BUTTON_ROLES_1[] = {
    TEXT("button"),           TEXT("tab"),           TEXT("radio"), TEXT("menuitem"),
    TEXT("menuitemcheckbox"), TEXT("menuitemradio"),
};
static const struct slice_list BUTTON_ROLES = {(void *)BUTTON_ROLES_1, 6, 0};
static const struct slice BUTTON_COMMANDS_1[] = {TEXT("close"), TEXT("show-modal"), TEXT("show-popover"),
                                                 TEXT("toggle-popover")};
static const struct slice_list BUTTON_COMMANDS = {(void *)BUTTON_COMMANDS_1, 4, 0};
static const struct slice BUTTON_HANDLERS_1[] = {
    TEXT("press"),      TEXT("focus"),    TEXT("blur"),
    TEXT("focusin"),    TEXT("focusout"), TEXT("accessibilityfocuschange"),
    TEXT("keycapture"), TEXT("key"),      TEXT("keyup"),
    TEXT("hover"),
};
static const struct slice_list BUTTON_HANDLERS = {(void *)BUTTON_HANDLERS_1, 10, 0};
static const struct slice BUTTON_SIZES_1[] = {
    TEXT("width"),
    TEXT("height"),
    TEXT("flex"),
    TEXT("flex-grow"),
    TEXT("flex-basis"),
    TEXT("padding"),
    TEXT("padding-top"),
    TEXT("padding-right"),
    TEXT("padding-bottom"),
    TEXT("padding-left"),
    TEXT("padding-inline"),
    TEXT("padding-inline-start"),
    TEXT("padding-inline-end"),
    TEXT("padding-block"),
    TEXT("min-width"),
    TEXT("min-height"),
};
static const struct slice_list BUTTON_SIZES = {(void *)BUTTON_SIZES_1, 16, 0};

static bool lower_lowerer_check_native_transition(struct lower_lowerer *self, const struct ast_attr *a,
                                                  struct lower_error *error);
static bool lower_lowerer_check_native_animation(struct lower_lowerer *self, const struct ast_attr *a,
                                                 struct lower_error *error);

// The first attribute named `name`, or null.
static const struct ast_attr *button_find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// Whether `found` is a literal or a choice of literals, all of them in `allowed`.
static bool button_literals_within(struct slice_list_option found, struct slice_list allowed) {
    if (!found.some)
        return false;
    EACH (text, found.value)
        if (!slice_list_has(allowed, *text))
            return false;
    return true;
}

// Whether some literal of a `border-radius` has a radius per corner or a slash.
static bool button_radius_split(const struct expr *value) {
    struct slice_list_option texts = native_rows_literals(value);
    if (!texts.some)
        return false;
    EACH (text, texts.value)
        if (slice_split_whitespace(*text).count > 1 || slice_contains(*text, TEXT("/")))
            return true;
    return false;
}

// Whether some `-exact-concentric` radius is in `value`.
static bool button_radius_concentric(const struct expr *value) {
    EACH (e, expr_walk(value))
        if ((*e)->kind == EXPR_STR && relative_concentric((*e)->str.text).some)
            return true;
    return false;
}

// Whether `command` names only the commands that close or open a popover or dialog.
static bool button_commandfor_closes(struct ast_attr_list attrs) {
    const struct ast_attr *command = button_find_attr(attrs, TEXT("command"));
    if (!command)
        return false;
    return button_literals_within(native_rows_literals(&command->value), BUTTON_COMMANDS);
}

// A `role` written as a tab's, of a tab that names its panel (LLP 1075.003 §9.9): the last role.
static bool button_panel_tab(struct ast_attr_list attrs) {
    if (!button_find_attr(attrs, TEXT("aria-controls")))
        return false;
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "role")) {
            struct slice_list_option roles = native_rows_literals(&a->value);
            return roles.some && roles.value.count == 1 && slice_is(roles.value.at[0], "tab");
        }
    return false;
}

// Whether a shorthand writes a style row that a native button may not draw itself.
static bool button_shorthand_draws_own(struct slice name) {
    EACH (row, shorthands_rows(name))
        if (!native_rows_native_row(*row))
            return true;
    return false;
}

// Whether the keyframes `name` animate only the opacity and transforms.
static bool button_keyframes_native(const struct lower_lowerer *self, struct slice name) {
    const struct property_property_list *ps = slice_property_property_list_map_get(self->keyframes, name);
    if (!ps)
        return false;
    EACH (p, *ps)
        if (!native_rows_native_motion(*p))
            return false;
    return true;
}

// Whether some face of a native button is the given counts of texts and images.
static bool button_face_is(struct u8_u8_pair_list faces, uint8_t texts, uint8_t images) {
    EACH (f, faces)
        if (f->first == texts && f->second == images)
            return true;
    return false;
}

// One attribute of a native button, checked as the Rust's match on its name and value does, in
// order. False, with `error` written, when it is refused.
static bool lower_lowerer_check_native_attr(struct lower_lowerer *self, struct ast_attr_list attrs,
                                            const struct ast_attr *a, struct lower_error *error) {
    struct slice name = a->name;
    // A menu's invoker is a custom button in this version (LLP 1069.011.000 D5); a row that only
    // closes its popover or dialog is not an invoker.
    if (slice_is(name, "popovertarget")) {
    } else if (slice_is(name, "commandfor") && button_commandfor_closes(attrs)) {
    } else if (slice_in(name, "commandfor", "href", "action", "swipeContent", "swipeLeading", "swipeTrailing",
                        "popover")) {
        return error_err(
            TEXT("lower-button-context"),
            format("a native button takes no `{}` in this version: {}", name, BUTTON_ALTERNATIVE), a->span,
            error);
    } else if (slice_is(name, "type")
               && !(a->value.kind == EXPR_STR && slice_is(a->value.str.text, "button"))) {
        return error_err(TEXT("lower-button-context"),
                         TEXT("a native button's `type` is `\"button\"`: it is what makes it one"), a->span,
                         error);
    } else if (slice_is(name, "role")
               && !button_literals_within(native_rows_literals(&a->value), BUTTON_ROLES)) {
        return error_err(TEXT("lower-button-context"),
                         format("a native button's role is `button`, `tab`, `radio`, `menuitem`, "
                                "`menuitemcheckbox` or `menuitemradio`, written as a literal or a choice: {}",
                                BUTTON_ALTERNATIVE),
                         a->span, error);
    } else if (controls_material_attribute(name)) {
        return error_err(
            TEXT("lower-button-style-attr"),
            format("a native button draws its own glass: no `{}` on it (put a `glassGroup` on its "
                   "parent); {}",
                   name, BUTTON_ALTERNATIVE),
            a->span, error);
    } else if (slice_is(name, "display")
               && !button_literals_within(native_rows_literals(&a->value), BUTTON_DISPLAY_VALUES)) {
        return error_err(
            TEXT("lower-button-style-attr"),
            format("a native button's `display` is its own `\"flex\"` or `\"none\"` (or a choice "
                   "between them): {}",
                   BUTTON_ALTERNATIVE),
            a->span, error);
    } else if ((slice_is(name, "align-items") || slice_is(name, "justify-content"))
               && !button_literals_within(native_rows_literals(&a->value), BUTTON_CENTER)) {
        return error_err(TEXT("lower-button-style-attr"),
                         format("a native button's `{}` only accepts `center`; use `text-align` to place the "
                                "face, or {}",
                                name, BUTTON_ALTERNATIVE),
                         a->span, error);
    } else if (slice_is(name, "flex-direction")
               && !button_literals_within(native_rows_literals(&a->value), BUTTON_FLEX_DIRECTIONS)) {
        return error_err(
            TEXT("lower-button-style-attr"),
            format("a native button's `flex-direction` is `row` or `column`: {}", BUTTON_ALTERNATIVE),
            a->span, error);
    } else if (slice_in(name, "border-top-left-radius", "border-top-right-radius",
                        "border-bottom-right-radius", "border-bottom-left-radius")) {
        return error_err(TEXT("lower-button-style-attr"),
                         format("a native button uses one uniform `border-radius` or `-exact-corner-style`, "
                                "not `{}`: {}",
                                name, BUTTON_ALTERNATIVE),
                         a->span, error);
    } else if (slice_is(name, "border-radius") && button_radius_concentric(&a->value)) {
        return error_err(
            TEXT("lower-button-style-attr"),
            format("a native button has one radius for all corners, and `-exact-concentric` gives "
                   "each corner its own: write the radius, or {}",
                   BUTTON_ALTERNATIVE),
            a->span, error);
    } else if (slice_is(name, "border-radius") && button_radius_split(&a->value)) {
        return error_err(TEXT("lower-button-style-attr"),
                         format("a native button requires a uniform `border-radius` (one radius for all "
                                "corners): {}",
                                BUTTON_ALTERNATIVE),
                         a->span, error);
    } else if ((slice_is(name, "line-clamp") || slice_is(name, "numberOfLines"))
               && !native_rows_button_line_clamp_ok(&a->value)) {
        return error_err(TEXT("lower-button-style-attr"),
                         format("a native button supports `line-clamp` of 1 (single-line truncation), not "
                                "multi-line clamping: {}",
                                BUTTON_ALTERNATIVE),
                         a->span, error);
    } else if (slice_is(name, "buttonStyle")) {
        struct slice_list_option names = native_rows_literals(&a->value);
        if (!names.some)
            return error_err(
                TEXT("lower-button-style"),
                TEXT("`buttonStyle` is a style's name, or a choice between names, so each can be checked"),
                a->span, error);
        EACH (n, names.value)
            if (!generated_button_style(*n).some)
                return error_err(TEXT("lower-button-style"),
                                 format("`buttonStyle=\"{}\"` is not a button style; styles: {}", *n,
                                        slice_join(BUTTON_STYLES, TEXT(", "))),
                                 a->span, error);
    }

    struct attr_target_option target = valued_attr_valued(name, &a->value);
    if (target.some && target.value.kind == ATTR_TARGET_STYLES) {
        struct generated_style_id_list rows = target.value.styles;
        EACH (row, rows)
            if (!native_rows_native_row(*row))
                return error_err(TEXT("lower-button-style-attr"),
                                 format("a native button draws its own `{}`: {}", name, BUTTON_ALTERNATIVE),
                                 a->span, error);
        bool transition = false, animation = false;
        EACH (row, rows) {
            transition |= *row == GENERATED_STYLE_ID_TRANSITION;
            animation |= *row == GENERATED_STYLE_ID_ANIMATION || *row == GENERATED_STYLE_ID_EXIT_ANIMATION;
        }
        if (transition && !lower_lowerer_check_native_transition(self, a, error))
            return false;
        if (animation && !lower_lowerer_check_native_animation(self, a, error))
            return false;
    } else if (target.some && target.value.kind == ATTR_TARGET_SHORTHAND
               && button_shorthand_draws_own(name)) {
        return error_err(TEXT("lower-button-style-attr"),
                         format("a native button draws its own `{}`: {}", name, BUTTON_ALTERNATIVE), a->span,
                         error);
    } else if (target.some && target.value.kind == ATTR_TARGET_HANDLER
               && slice_is(target.value.handler, "toggle")) {
        // Nothing fires `toggle` at a button: say that, not that a native one refuses it.
        struct lower_error_option unheard = handlers_unheard_toggle(TEXT("button"), attrs, a, false);
        if (unheard.some) {
            *error = unheard.value;
            return false;
        }
    } else if (target.some && target.value.kind == ATTR_TARGET_HANDLER
               && !slice_list_has(BUTTON_HANDLERS, target.value.handler)) {
        return error_err(TEXT("lower-button-context"),
                         format("a native button takes `press`, `focus`, `blur`, `focusin`, `focusout`, "
                                "`accessibilityfocuschange`, `keydown`, `keycapture`, `keyup` and `hover` "
                                "handlers, not `{}`: {}",
                                name, BUTTON_ALTERNATIVE),
                         a->span, error);
    }
    return true;
}

// controls.rs:854-868
struct tag controls_native_tag(void) {
    return (struct tag){.node_type = GENERATED_NODE_TYPE_CONTROL,
                        .fixed_styles = CONTROLS_NATIVE_STYLES,
                        .fixed_props = CONTROLS_NATIVE_PROPS};
}

// controls.rs:874-894
struct slice_option controls_button_context(struct slice tag, struct slice_option control, bool menu_row) {
    if (slice_is(tag, "canvas"))
        return (struct slice_option){true, TEXT("a `canvas`")};
    if (control.some && slice_is(control.value, "button"))
        return (struct slice_option){true, TEXT("a native button")};
    // A projection makes one item of a custom button, whatever it holds (a
    // toolbar's, a tab bar's): a native button inside one would be dropped.
    if (slice_is(tag, "button"))
        return (struct slice_option){true, TEXT("a custom `button`")};
    if (menu_row)
        return (struct slice_option){
            true, TEXT("a menu row (put the button directly in the popover or its section)")};
    return (struct slice_option){};
}

// controls.rs:899-1145
bool lower_lowerer_check_native_button(struct lower_lowerer *self, struct ast_attr_list attrs,
                                       struct ast_node_list children, struct syntax_span span,
                                       struct lower_error *error) {
    if (self->button_context.some)
        return error_err(TEXT("lower-button-context"),
                         format("a native button cannot be inside {} in this version: {}",
                                self->button_context.value, BUTTON_ALTERNATIVE),
                         span, error);
    EACH (a, attrs)
        if (!lower_lowerer_check_native_attr(self, attrs, a, error))
            return false;
    bool labelled = false;
    EACH (a, attrs)
        labelled |= slice_is(a->name, "aria-label") && !native_rows_may_be_empty(&a->value);
    // A tab that names its panel may hold its badge beside its face (LLP 1075.003 §9.9).
    bool panel_tab = button_panel_tab(attrs);
    if (panel_tab && face_badges(children) > 1)
        return error_err(
            TEXT("lower-button-style-attr"),
            TEXT("a tab shows one badge: a filled box holding one `text`; write a custom `button` for more"),
            span, error);
    struct u8_u8_pair_list faces = {};
    if (!face_counts(self, children, panel_tab, &faces, error))
        return false;
    // Before the counts below, which miss the titles in a `match` on patterns.
    const struct ast_attr *sizing = button_find_attr(attrs, TEXT("-exact-sizing-titles"));
    if (sizing) {
        struct slice_option edit = face_sizing_titles_edit(children, faces);
        if (edit.some)
            return error_err(
                TEXT("lower-button-style-attr"),
                format("{}; or remove `-exact-sizing-titles`, and the button is as wide as the title it "
                       "shows",
                       edit.value),
                sizing->span, error);
    }
    if (button_face_is(faces, 0, 0))
        return error_err(
            TEXT("lower-button-content"),
            TEXT("a native button shows a title (`text`), a symbol (`image \"symbol:…\"`), or both: "
                 "this one can show neither"),
            span, error);
    EACH (f, faces)
        if (f->first > 2 || f->second > 1)
            return error_err(
                TEXT("lower-button-style-attr"),
                TEXT("a native button shows at most two `text`s and one `image` at a time; write a "
                     "custom `button` (without `appearance=\"auto\"`) for more"),
                span, error);
    if (!labelled && button_face_is(faces, 0, 1))
        return error_err(
            TEXT("lower-button-content"),
            TEXT("a native button that shows only an image needs an `aria-label` that is never empty"), span,
            error);
    return true;
}

// controls.rs:1148-1175
// A native button's `transition`: only its opacity and transforms.
static bool lower_lowerer_check_native_transition(struct lower_lowerer *self, const struct ast_attr *a,
                                                  struct lower_error *error) {
    (void)self;
    struct slice_list_option texts = native_rows_literals(&a->value);
    if (!texts.some)
        return error_err(
            TEXT("lower-button-style-attr"),
            TEXT("a native button's `transition` is a literal, so its properties can be checked; write a "
                 "custom `button` for other motion"),
            a->span, error);
    EACH (text, texts.value) {
        struct transitions ts = {};
        struct parse_error parse_failure;
        // The row's own check names the error.
        if (!transitions_parse(*text, &ts, &parse_failure))
            continue;
        EACH (t, ts.value) {
            bool ok = t->property.kind == TRANSITION_PROPERTY_PROPERTY
                          ? native_rows_native_motion(t->property.property)
                          : t->property.kind == TRANSITION_PROPERTY_TRANSFORM;
            if (!ok)
                return error_err(
                    TEXT("lower-button-style-attr"),
                    TEXT("a native button transitions only its `opacity` and transforms (`translate`, "
                         "`scale`, `rotate`, `transform`): write a custom `button` for other motion"),
                    a->span, error);
        }
    }
    return true;
}

// controls.rs:1179-1207
// A native button's `animation` or `-exact-exit-animation`: keyframes, looked up by name, that
// touch only its opacity and transforms.
static bool lower_lowerer_check_native_animation(struct lower_lowerer *self, const struct ast_attr *a,
                                                 struct lower_error *error) {
    struct slice_list_option texts = native_rows_literals(&a->value);
    if (!texts.some)
        return error_err(
            TEXT("lower-button-style-attr"),
            TEXT("a native button's animation is a literal, so its keyframes can be checked; write a "
                 "custom `button` for other motion"),
            a->span, error);
    EACH (text, texts.value) {
        struct animations anims = {};
        struct parse_error parse_failure;
        if (!animations_parse(*text, &anims, &parse_failure))
            continue;
        EACH (anim, anims.value) {
            bool ok = slice_is(anim->name, "none") || button_keyframes_native(self, anim->name);
            if (!ok)
                return error_err(
                    TEXT("lower-button-style-attr"),
                    format("a native button animates only its `opacity` and transforms; `{}` animates "
                           "more (or is not declared here); write a custom `button` for other motion",
                           anim->name),
                    a->span, error);
        }
    }
    return true;
}

// controls.rs:1212-1250
bool controls_check_zero_size(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                              struct syntax_span span, struct lower_error *error) {
    bool sized = false;
    EACH (a, attrs)
        sized |= slice_list_has(BUTTON_SIZES, a->name) || slice_equal(a->name, BUTTON_ROLE);
    if (slice_in(tag, "button", "link") && children.count == 0 && !scroll_bounds_insets_bound(attrs, true)
        && !sized)
        return error_err(
            TEXT("lower-zero-size"),
            format("`{}` has no children and no size, so it has zero area and nothing to press: give it "
                   "children or a size",
                   tag),
            span, error);
    return true;
}
