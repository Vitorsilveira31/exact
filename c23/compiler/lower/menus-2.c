// contract/lower/src/menus.rs
#include "lower.h"

// The function keys `F1` to `F35`, written as their number is: no sign, no leading zero.
static bool menus_function_key(struct slice key) {
    if (key.length < 2 || key.at[0] != 'F')
        return false;
    uint32_t n = 0;
    for (uint32_t i = 1; i < key.length; i++) {
        char c = key.at[i];
        if (c < '0' || c > '9')
            return false;
        n = n * 10 + (uint32_t)(c - '0');
        if (n > 35)
            return false;
    }
    return key.at[1] != '0';
}

// Whether the modifiers and the key, joined as `Meta+Shift+o`, are a chord the host's menu bar holds.
static bool menus_spelled(struct slice_list modifiers, struct slice key) {
    static const struct slice STANDARD[] = {
        TEXT("Meta+q"),
        TEXT("Meta+h"),
        TEXT("Meta+Alt+h"),
        TEXT("Meta+n"),
        TEXT("Meta+o"),
        TEXT("Meta+Shift+o"),
        TEXT("Meta+w"),
        TEXT("Meta+Alt+w"),
        TEXT("Meta+m"),
        TEXT("Meta+Alt+m"),
        TEXT("Meta+,"),
        TEXT("Meta+z"),
        TEXT("Meta+Shift+z"),
        TEXT("Meta+x"),
        TEXT("Meta+c"),
        TEXT("Meta+v"),
        TEXT("Meta+Alt+Shift+v"),
        TEXT("Meta+a"),
        TEXT("Meta+f"),
        TEXT("Meta+Alt+f"),
        TEXT("Meta+g"),
        TEXT("Meta+Shift+g"),
        TEXT("Meta+e"),
        TEXT("Meta+j"),
        TEXT("Meta+:"),
        TEXT("Meta+;"),
        TEXT("Meta+0"),
        TEXT("Meta+plus"),
        TEXT("Meta+="),
        TEXT("Meta+-"),
        TEXT("Meta+Control+s"),
        TEXT("Meta+Control+f"),
        TEXT("Meta+["),
        TEXT("Meta+?"),
        TEXT("Meta+Shift+/"),
        TEXT("Meta+r"),
        TEXT("Meta+d"),
        TEXT("Meta+Alt+t"),
        TEXT("Meta+tab"),
        TEXT("Meta+Shift+tab"),
        TEXT("Meta+`"),
        TEXT("Meta+space"),
        TEXT("Meta+Alt+space"),
        TEXT("Meta+Shift+3"),
        TEXT("Meta+Shift+4"),
        TEXT("Meta+Shift+5"),
        TEXT("Meta+Alt+escape"),
        TEXT("Meta+Control+q"),
        TEXT("Meta+Control+space"),
        TEXT("Meta+Shift+q"),
        TEXT("Meta+Alt+Shift+q"),
        TEXT("Meta+Shift+`"),
        TEXT("Meta+Control+Shift+3"),
        TEXT("Meta+Control+Shift+4"),
        TEXT("Meta+Alt+d"),
    };
    struct slice text = format("{}+{}", slice_join(modifiers, TEXT("+")), key);
    return slice_list_has(LIST_AT(struct slice_list, STANDARD), text);
}

// Rows of `rows` on arm `arm` of choice `choice` of the `if` or `match` at `depth`.
static struct lower_menus_row_ref_list menus_on_arm(struct lower_menus_row_ref_list rows, size_t depth,
                                                    size_t choice, size_t arm) {
    struct lower_menus_row_ref_list out = {};
    for (uint32_t i = 0; i < rows.count; i++)
        if (rows.at[i]->arms.at[depth].first == choice && rows.at[i]->arms.at[depth].second == arm)
            PUSH(&out, rows.at[i]);
    return out;
}

// menus.rs:396-438
struct slice_list_slice_pair_option menus_menu_chord(struct slice chord) {
    struct slice_list_slice_pair split = {};
    struct slice reason;
    if (!shortcut_split_chord(chord, TEXT("Meta"), &split, &reason))
        return (struct slice_list_slice_pair_option){};
    struct slice_list held = split.first;
    struct slice key = split.second;
    bool named =
        slice_in(key, "Enter", "Tab", "Escape", "Space", "Backspace", "Delete", "Insert", "ArrowUp",
                 "ArrowDown", "ArrowLeft", "ArrowRight", "Home", "End", "PageUp", "PageDown", "Plus");
    if (slice_characters(key) != 1 && !named && !menus_function_key(key))
        return (struct slice_list_slice_pair_option){};
    static const struct slice MODIFIERS[] = {TEXT("Meta"), TEXT("Control"), TEXT("Alt"), TEXT("Shift")};
    struct slice_list modifiers = {};
    for (size_t i = 0; i < sizeof MODIFIERS / sizeof *MODIFIERS; i++)
        if (slice_list_has(held, MODIFIERS[i]))
            PUSH(&modifiers, MODIFIERS[i]);
    if (!slice_list_has(modifiers, TEXT("Meta")))
        return (struct slice_list_slice_pair_option){};
    struct slice lowered = slice_is(key, "+") ? TEXT("plus") : slice_lower(key);
    return (struct slice_list_slice_pair_option){true, {modifiers, lowered}};
}

// menus.rs:448-545
bool menus_standard_chord(const struct slice_list_slice_pair *chord) {
    static const struct slice_slice_pair SHIFTED[] = {
        {TEXT("1"), TEXT("!")},  {TEXT("2"), TEXT("@")}, {TEXT("3"), TEXT("#")},  {TEXT("4"), TEXT("$")},
        {TEXT("5"), TEXT("%")},  {TEXT("6"), TEXT("^")}, {TEXT("7"), TEXT("&")},  {TEXT("8"), TEXT("*")},
        {TEXT("9"), TEXT("(")},  {TEXT("0"), TEXT(")")}, {TEXT("-"), TEXT("_")},  {TEXT("="), TEXT("plus")},
        {TEXT("["), TEXT("{")},  {TEXT("]"), TEXT("}")}, {TEXT("\\"), TEXT("|")}, {TEXT(";"), TEXT(":")},
        {TEXT("'"), TEXT("\"")}, {TEXT(","), TEXT("<")}, {TEXT("."), TEXT(">")},  {TEXT("/"), TEXT("?")},
        {TEXT("`"), TEXT("~")},
    };
    struct slice_list modifiers = chord->first;
    struct slice key = chord->second;
    if (menus_spelled(modifiers, key))
        return true;
    struct slice_list unshifted = {};
    EACH (m, modifiers)
        if (!slice_equal(*m, TEXT("Shift")))
            PUSH(&unshifted, *m);
    if (unshifted.count == modifiers.count)
        return false;
    for (size_t i = 0; i < sizeof SHIFTED / sizeof *SHIFTED; i++)
        if (slice_equal(key, SHIFTED[i].first) && menus_spelled(unshifted, SHIFTED[i].second))
            return true;
    return false;
}

// menus.rs:551-571
bool menus_check_invoker(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    if (slice_is(tag, "button"))
        return true;
    EACH (a, attrs)
        if (slice_in(a->name, "popovertarget", "commandfor"))
            return error_err(
                TEXT("lower-invoker-tag"),
                format(
                    "`{}` opens nothing on a `{}`: HTML honours it on a button only. Make the invoker a "
                    "`button` (`button appearance=\"none\"` keeps a composite's own look: its children and "
                    "layout, with the button's press, focus and role)",
                    a->name, tag),
                a->span, error);
    return true;
}

// menus.rs:600-617
struct ast_attr_list_option menus_implied_closedby(struct slice tag, struct ast_attr_list attrs,
                                                   struct syntax_span span, bool alert) {
    struct slice_option role = menus_literal(attrs, TEXT("role"));
    if (!slice_is(tag, "dialog") || !role.some || !slice_is(role.value, "alertdialog")
        || menus_has(attrs, TEXT("closedby")))
        return (struct ast_attr_list_option){};
    struct slice text = alert ? TEXT("closerequest") : TEXT("any");
    struct ast_attr_list out = ast_attr_list_clone(attrs);
    struct ast_attr closedby = {TEXT("closedby"), {EXPR_STR, .str = {text, span}}, span, IMPLIED};
    PUSH(&out, closedby);
    return (struct ast_attr_list_option){true, out};
}

// menus.rs:621-654
bool menus_menu_only(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                     struct slice_option host, struct ast_attr_list_option *out, struct lower_error *error) {
    *out = (struct ast_attr_list_option){};
    struct slice_option placement = {};
    if (slice_is(tag, "button"))
        placement = menus_literal(attrs, TEXT("-exact-menu"));
    if (!placement.some)
        return true;
    struct slice_list words = controls_menu_words(placement.value).second;
    if (!slice_list_has(words, TEXT("only"))
        || !(slice_list_has(words, TEXT("selection")) || (host.some && slice_is(host.value, "macos"))))
        return true;
    struct ast_attr_list kept = ast_attr_list_clone(attrs);
    if (!slice_is(placement.value, "selection only")) {
        // The other hosts draw the button, so its styles can say how.
        EACH (display, kept)
            if (slice_is(display->name, "display"))
                display->value = (struct expr){EXPR_STR, .str = {TEXT("none"), display->span}};
    } else {
        EACH (display, kept)
            if (slice_is(display->name, "display"))
                return error_err(
                    TEXT("lower-menu-placement"),
                    TEXT(
                        "a button with `-exact-menu=\"selection only\"` has no box, so `display` has no "
                        "effect. "
                        "Remove it. To take the action away, set `disabled`, or put the button and its field "
                        "together inside `if`"),
                    display->span, error);
    }
    struct ast_attr none = {TEXT("display"), {EXPR_STR, .str = {TEXT("none"), span}}, span, IMPLIED};
    PUSH(&kept, none);
    *out = (struct ast_attr_list_option){true, kept};
    return true;
}

// menus.rs:659-680
size_t menus_most(struct lower_menus_row_ref_list rows, size_t depth) {
    size_t here = 0, total = 0;
    struct lower_menus_row_ref_list choosing = {};
    EACH (row, rows) {
        if (depth < (*row)->arms.count)
            PUSH(&choosing, *row);
        else
            here++;
    }
    for (uint32_t i = 0; i < choosing.count; i++) {
        size_t choice = choosing.at[i]->arms.at[depth].first;
        bool seen_before = false;
        for (uint32_t j = 0; j < i && !seen_before; j++)
            seen_before = choosing.at[j]->arms.at[depth].first == choice;
        if (seen_before)
            continue;
        size_t fullest = 0;
        for (uint32_t j = i; j < choosing.count; j++) {
            if (choosing.at[j]->arms.at[depth].first != choice)
                continue;
            size_t arm = choosing.at[j]->arms.at[depth].second;
            size_t most_on_arm = menus_most(menus_on_arm(choosing, depth, choice, arm), depth + 1);
            if (most_on_arm > fullest)
                fullest = most_on_arm;
        }
        total += fullest;
    }
    return here + total;
}

// menus.rs:688-700
bool menus_alert_shaped(struct lower_menus_row_list rows) {
    struct lower_menus_row_ref_list texts = {}, actions = {}, cancels = {};
    EACH (row, rows) {
        if (slice_is(row->tag, "text") || menus_text_field(row) || lower_menus_row_checkbox(row))
            PUSH(&texts, row);
        if (slice_is(row->tag, "button") && menus_has(row->attrs, TEXT("press")))
            PUSH(&actions, row);
        if (slice_is(row->tag, "button") && !menus_has(row->attrs, TEXT("press")))
            PUSH(&cancels, row);
    }
    bool repeats = false;
    EACH (row, actions)
        repeats |= (*row)->repeats;
    EACH (row, cancels)
        repeats |= (*row)->repeats;
    return !repeats && confirmation_is_alert(texts.count, menus_most(actions, 0), menus_most(cancels, 0));
}

// menus.rs:706-711
bool menus_text_field(const struct lower_menus_row *row) {
    if (!slice_is(row->tag, "input"))
        return false;
    struct slice_option type = menus_literal(row->attrs, TEXT("type"));
    return !type.some || slice_in(type.value, "text", "password", "email", "url", "search", "tel", "number");
}

// menus.rs:713-718
struct slice_option menus_literal(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name)) {
            if (a->value.kind == EXPR_STR)
                return (struct slice_option){true, a->value.str.text};
            return (struct slice_option){};
        }
    return (struct slice_option){};
}

// menus.rs:726-728
bool menus_has(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// menus.rs:746-748
bool lower_menus_row_checkbox(const struct lower_menus_row *self) {
    struct slice_option type = menus_literal(self->attrs, TEXT("type"));
    return slice_is(self->tag, "input") && type.some && slice_is(type.value, "checkbox");
}

// menus.rs:752-762
bool lower_menus_row_exclusive(const struct lower_menus_row *self, const struct lower_menus_row *other) {
    uint32_t n = self->arms.count < other->arms.count ? self->arms.count : other->arms.count;
    for (uint32_t i = 0; i < n; i++) {
        struct size_size_pair a = self->arms.at[i], b = other->arms.at[i];
        if (a.first != b.first)
            return false;
        if (a.second != b.second)
            return true;
    }
    return false;
}

// menus.rs:766-792
bool menus_check_button_role(struct slice tag, struct slice_option parent, struct ast_attr_list attrs,
                             struct syntax_span_option *out, struct lower_error *error) {
    *out = (struct syntax_span_option){};
    const struct ast_attr *a = nullptr;
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, BUTTON_ROLE)) {
            a = &attrs.at[i];
            break;
        }
    if (!a)
        return true;
    if (!slice_is(tag, "button") || !parent.some || !slice_is(parent.value, "header")
        || !(menus_has(attrs, TEXT("press")) || menus_has(attrs, TEXT("commandfor"))))
        return error_err(TEXT("lower-attr-tag"),
                         TEXT("`-exact-button-role` needs a button with `press` or `commandfor` directly in "
                              "a route’s `header`. "
                              "Move the action there or remove the attribute"),
                         a->span, error);
    if (!menus_literal(attrs, BUTTON_ROLE).some)
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Write `-exact-button-role` as \"close\", \"cancel\" or \"confirm\". For a "
                              "role that changes, "
                              "put one button in each arm of an `if`"),
                         a->span, error);
    *out = (struct syntax_span_option){true, a->span};
    return true;
}
