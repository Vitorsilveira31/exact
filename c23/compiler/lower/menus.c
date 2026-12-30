// contract/lower/src/menus.rs
#include "lower.h"

static const struct generated_style_id_slice_pair HR_1[] = {
    {GENERATED_STYLE_ID_BORDER_STYLE_TOP, TEXT("solid")},
    {GENERATED_STYLE_ID_BORDER_WIDTH_TOP, TEXT("-exact-hairline")},
    {GENERATED_STYLE_ID_TEXT_COLOR, TEXT("-exact-separator")},
    {GENERATED_STYLE_ID_OVERFLOW_X, TEXT("hidden")},
    {GENERATED_STYLE_ID_OVERFLOW_Y, TEXT("hidden")},
};
const struct generated_style_id_slice_pair_list HR = {(void *)HR_1, 5, 0};

static const struct slice MENU_STANDARD_NAMES[] = {
    TEXT("about"), TEXT("app"),    TEXT("file"), TEXT("edit"), TEXT("view"),
    TEXT("go"),    TEXT("window"), TEXT("help"), TEXT("none"),
};
static const struct slice_list MENU_STANDARD = {
    (void *)MENU_STANDARD_NAMES, sizeof MENU_STANDARD_NAMES / sizeof MENU_STANDARD_NAMES[0], 0};

static const struct slice MENU_REMOVE_NAMES[] = {
    TEXT("close-all"),
    TEXT("autofill"),
    TEXT("show-tab-bar"),
    TEXT("show-all-tabs"),
    TEXT("enter-full-screen"),
    TEXT("minimize"),
    TEXT("zoom"),
    TEXT("bring-all-to-front"),
    TEXT("show-previous-tab"),
    TEXT("show-next-tab"),
    TEXT("move-tab-to-new-window"),
    TEXT("merge-all-windows"),
    TEXT("back"),
    TEXT("forward"),
    TEXT("develop"),
    TEXT("paste-and-match-style"),
    TEXT("find"),
    TEXT("spelling-and-grammar"),
    TEXT("substitutions"),
    TEXT("transformations"),
    TEXT("app-help"),
    TEXT("actual-size"),
    TEXT("zoom-in"),
    TEXT("zoom-out"),
    // The host's Quit at the end of the status item's menu (LLP 1133.025 D7).
    TEXT("status-quit"),
};
static const struct slice_list MENU_REMOVE = {(void *)MENU_REMOVE_NAMES,
                                              sizeof MENU_REMOVE_NAMES / sizeof MENU_REMOVE_NAMES[0], 0};

static const struct slice MENU_KEYS_NAMES[] = {TEXT("close-window")};
static const struct slice_list MENU_KEYS = {(void *)MENU_KEYS_NAMES,
                                            sizeof MENU_KEYS_NAMES / sizeof MENU_KEYS_NAMES[0], 0};

static const uint32_t MENU_SPACES[] = {
    0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x85, 0xa0, 0x1680, 0x2028, 0x2029, 0x202f, 0x205f, 0x3000, 0xfeff,
};

static bool menus_menu_destination(struct slice id);

static bool menus_placement_invalid(const struct ast_attr *attr, struct lower_error *error) {
    return error_err(
        TEXT("lower-menu-placement"),
        TEXT("`-exact-menu` on a button takes one standard id or `menu(Title)`, optionally with "
             "`icon`, `separator` and `only`, or with `alternate` and `only`. Use `none` for no "
             "menu, `icon` (or `dock`) for the menu of the app's icon alone, `status`, `selection` "
             "or `selection only` alone, or `search`, optionally with `separator`, for the menu of "
             "the toolbar's search field. A link takes only `icon`"),
        attr->span, error);
}

// The byte offset of the first whitespace character, or the length when there is none.
static uint32_t menus_find_whitespace(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i;
        if (is_whitespace(next_code_point(text, &i)))
            return at;
    }
    return text.length;
}

static bool menus_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        if (is_control(next_code_point(text, &i)))
            return true;
    }
    return false;
}

// LLP 1253.001 D1. Spaces inside a menu title belong to that title. The answer names the menu
// of the app's icon `dock`, the word that the hosts read (LLP 1133.023 D1).
//
// AppKit alone hides a command until Option is held (`NSMenuItem.isAlternate`), and only the Mac
// draws no button for `only` in a menu of the bar. The other hosts get neither word.
// File: menus.rs:17-121
bool menus_menu_placement(struct slice tag, const struct ast_attr *attr, struct slice_option host,
                          struct ast_attr *out, struct lower_error *error) {
    if (attr->value.kind != EXPR_STR)
        return menus_placement_invalid(attr, error);
    struct slice value = attr->value.str.text;
    struct syntax_span span = attr->value.str.span;
    struct slice rest = slice_trim(value);
    bool link = slice_is(tag, "link");
    if (!(link || slice_is(tag, "button")) || rest.length == 0)
        return menus_placement_invalid(attr, error);
    if (!link && (slice_is(rest, "status") || controls_selection_menu(value))) {
        *out = ast_attr_clone(attr);
        return true;
    }
    struct slice_option destination = {};
    bool icon = false, separator = false, alternate = false, only = false;
    struct slice_list words = {};
    while (rest.length) {
        uint32_t end;
        if (slice_starts(rest, TEXT("menu("))) {
            uint32_t close = slice_find(rest, TEXT(")"), 0);
            if (close == NONE)
                return menus_placement_invalid(attr, error);
            end = close + 1;
        } else {
            end = menus_find_whitespace(rest);
        }
        struct slice id = slice_to(rest, end);
        struct slice tail = slice_from(rest, end);
        if (tail.length && !is_whitespace(slice_first(tail)))
            return menus_placement_invalid(attr, error);
        rest = slice_trim_start(tail);
        if (!slice_in(id, "alternate", "only")) {
            struct slice word = slice_is(id, "icon") ? TEXT("dock") : id;
            PUSH(&words, word);
        }
        if (slice_is(id, "status") && !link
            && slice_list_has(controls_menu_words(value).second, TEXT("only")))
            return error_err(
                TEXT("lower-menu-placement"),
                TEXT("`status` already takes the button out of the window. Use `status` alone and "
                     "remove `only`"),
                attr->span, error);
        if (slice_is(id, "status") && !link)
            return error_err(
                TEXT("lower-menu-status"),
                TEXT("`-exact-menu=\"status\"` stands alone because a status item takes the button's "
                     "place"),
                attr->span, error);
        if ((slice_is(id, "icon") || slice_is(id, "dock")) && !icon)
            icon = true;
        else if (slice_is(id, "separator") && !separator)
            separator = true;
        else if (slice_is(id, "alternate") && !alternate)
            alternate = true;
        else if (slice_is(id, "only") && !only)
            only = true;
        else if (!destination.some && (slice_is(id, "search") || menus_menu_destination(id)))
            destination = (struct slice_option){true, id};
        else
            return menus_placement_invalid(attr, error);
    }
    if ((icon && destination.some && slice_is(destination.value, "search")) || (link && destination.some))
        return menus_placement_invalid(attr, error);
    if (only && (!destination.some || slice_in(destination.value, "none", "search")))
        return error_err(
            TEXT("lower-menu-placement"),
            TEXT("`only` gives the button's place to an item in the menu bar, so name the menu as in "
                 "`-exact-menu=\"view only\"`. To show the button in the window, remove `only`"),
            attr->span, error);
    // Their menu bars repeat a button that the window shows.
    if (only && host.some && slice_in(host.value, "linux", "windows"))
        return error_err(
            TEXT("lower-menu-placement"),
            TEXT("`only` takes the button out of the window on macOS alone. Remove it here, or put the "
                 "button inside `if page.platform == \"macos\":`, with `page` from `exactPage()`"),
            attr->span, error);
    if (alternate
        && (separator || icon || !destination.some || slice_in(destination.value, "none", "search")))
        return error_err(
            TEXT("lower-menu-placement"),
            TEXT("An alternate needs the same menu bar placement as the command above it, with no "
                 "separator or Dock item. To list both commands, remove `alternate`"),
            attr->span, error);
    if (separator && (!destination.some || slice_is(destination.value, "none")))
        return menus_placement_invalid(attr, error);
    if (host.some && slice_is(host.value, "macos")) {
        // Last, so that a host reads them without parsing the title.
        if (alternate)
            PUSH(&words, TEXT("alternate"));
        if (only)
            PUSH(&words, TEXT("only"));
    }
    struct expr value_out = {EXPR_STR, .str = {slice_join(words, TEXT(" ")), span}};
    *out = *attr;
    out->value = value_out;
    return true;
}

// File: menus.rs:123-135
static bool menus_menu_destination(struct slice id) {
    struct slice inner;
    if (!slice_strip_prefix(id, TEXT("menu("), &inner) || !slice_strip_suffix(inner, TEXT(")"), &inner))
        return slice_list_has(MENU_STANDARD, id);
    if (inner.length == 0 || !slice_equal(inner, slice_trim(inner)) || slice_contains(inner, TEXT("("))
        || menus_has_control(inner))
        return false;
    EACH (name, MENU_STANDARD) {
        if (slice_equal_ignore_case(*name, inner))
            return false;
    }
    return true;
}

// LLP 1021 §5.3: a root's bounded opt-out from the Mac's standard items.
// File: menus.rs:138-178
bool menus_check_menu_remove(struct ast_attr_list attrs, bool root, struct lower_error *error) {
    EACH (attr, attrs) {
        if (!slice_is(attr->name, "-exact-menu-remove"))
            continue;
        bool listed = attr->value.kind == EXPR_STR;
        if (listed) {
            EACH (id, slice_split_whitespace(attr->value.str.text)) {
                if (!slice_list_has(MENU_REMOVE, *id)) {
                    listed = false;
                    break;
                }
            }
        }
        if (!root || !listed)
            return error_err(
                TEXT("lower-menu-remove"),
                format("`-exact-menu-remove` belongs to a root and takes a literal whitespace-separated "
                       "list from: {}",
                       slice_join(MENU_REMOVE, TEXT(", "))),
                attr->span, error);
    }
    return true;
}

// Why `host` cannot press a button for this chord of a game controller.
// File: menus.rs:181-210
struct slice_option menus_gamepad(struct slice chord, struct slice_option host) {
    uint32_t at = slice_rfind(chord, TEXT("+"));
    struct slice key = at == NONE ? chord : slice_from(chord, at + 1);
    if (key.length < 7 || !slice_equal_ignore_case(slice_to(key, 7), TEXT("gamepad")))
        return (struct slice_option){};
    if (!slice_list_has(GAMEPAD, key))
        return (struct slice_option){true, format("does not know the controller button `{}`. Use one of {}",
                                                  key, slice_join(GAMEPAD, TEXT(", ")))};
    if (!slice_equal(key, chord))
        return (struct slice_option){true,
                                     format("takes `{}` without a modifier. A controller has no Shift or "
                                            "Control",
                                            key)};
    if (!host.some)
        return (struct slice_option){};
    if (slice_in(host.value, "web", "ios", "macos"))
        return (struct slice_option){};
    struct slice name;
    if (slice_is(host.value, "android"))
        name = TEXT("Android");
    else if (slice_is(host.value, "linux"))
        name = TEXT("Linux");
    else if (slice_is(host.value, "windows"))
        name = TEXT("Windows");
    else if (slice_is(host.value, "tvos"))
        name = TEXT("tvOS");
    else
        name = TEXT("A terminal");
    return (struct slice_option){
        true, format("cannot use `{}` here. {} does not press a button from a game controller. "
                     "The web, iOS and macOS do. Keep `{}` out of this build with a file for "
                     "the platform (`use … by platform`)",
                     key, name, key)};
}

// File: menus.rs:212-233
bool menus_shortcut(struct expr *value, struct slice_option command, struct slice_option host,
                    struct lower_error *error) {
    if (value->kind != EXPR_STR)
        return true;
    struct slice text = value->str.text;
    EACH (chord, slice_split_whitespace(text)) {
        struct slice_option why = {};
        struct slice_list_slice_pair parts = {};
        struct slice reason = {};
        if (!shortcut_split_chord(*chord, TEXT("Mod"), &parts, &reason))
            why = (struct slice_option){true, reason};
        if (!why.some)
            why = menus_gamepad(*chord, host);
        if (why.some)
            return error_err(TEXT("lower-attr-value"), format("`aria-keyshortcuts` {}", why.value),
                             value->str.span, error);
    }
    if (command.some && slice_contains(text, TEXT("Mod+")))
        value->str.text = slice_replace(text, TEXT("Mod+"), format("{}+", command.value));
    return true;
}

static struct str_id menus_text(struct lower_lowerer *self, struct slice s) {
    return plan_builder_str(&self->b, s);
}

static bool menus_written(const struct plan *plan, uint32_t slot) {
    EACH (write, plan->writes) {
        if (write->slot == slot)
            return true;
    }
    return false;
}

static void menus_if_suffix(struct lower_lowerer *self, struct asm_ *asm_, uint16_t chord,
                            struct slice suffix, struct label label) {
    asm__load_local(asm_, chord);
    asm__str(asm_, menus_text(self, suffix));
    asm__call(asm_, STDLIB_ENDS_WITH);
    asm__simple(asm_, OPCODE_NOT);
    asm__jump_if_false(asm_, label);
}

static void menus_replace_space(struct lower_lowerer *self, struct asm_ *asm_, uint32_t space) {
    asm__str(asm_, menus_text(self, character_text(space)));
    asm__str(asm_, menus_text(self, TEXT(" ")));
    asm__call(asm_, STDLIB_REPLACE_ALL);
}

// The authored expression is already checked and on the stack. A fixed
// explicit chord needs no program. An editable list can acquire Mod later.
// File: menus.rs:238-352
bool lower_lowerer_computed_shortcuts(struct lower_lowerer *self, struct asm_ *asm_, const struct expr *value,
                                      const struct types_scope *scope, uint16_t depth, struct slice command,
                                      struct lower_error *error) {
    if (value->kind == EXPR_IDENT) {
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, value->ident.name);
        if (found.some && found.value.first.kind == REF_SLOT) {
            uint32_t i = found.value.first.slot;
            uint32_t slot = self->slots.at[i];
            const struct plan *plan = plan_builder_plan(&self->b);
            const struct expr *state = &self->root->states.at[i].expr;
            if (!plan_slot(plan, slot)->persist && !menus_written(plan, slot) && state->kind == EXPR_STR
                && !slice_contains(state->str.text, TEXT("Mod")))
                return true;
        }
    }
    struct syntax_span span = expr_span(value);
    uint16_t input;
    TRY(error_next_local(&depth, span, &input, error));
    struct label unchanged = asm__label(asm_);
    struct label done = asm__label(asm_);
    asm__bind_local(asm_);
    asm__load_local(asm_, input);
    asm__str(asm_, menus_text(self, TEXT("Mod")));
    asm__call(asm_, STDLIB_INCLUDES);
    asm__jump_if_false(asm_, unchanged);
    asm__load_local(asm_, input);
    // Accept the separators of split_whitespace and the web's U+FEFF.
    for (size_t i = 0; i < sizeof MENU_SPACES / sizeof MENU_SPACES[0]; i++)
        menus_replace_space(self, asm_, MENU_SPACES[i]);
    for (uint32_t space = 0x2000; space <= 0x200a; space++)
        menus_replace_space(self, asm_, space);
    asm__str(asm_, menus_text(self, TEXT(" ")));
    asm__call(asm_, STDLIB_SPLIT);
    uint16_t chord, skipped, scratch, modifier;
    TRY(error_next_local(&depth, span, &chord, error));
    TRY(error_next_local(&depth, span, &skipped, error));
    TRY(error_next_local(&depth, span, &scratch, error));
    TRY(error_next_local(&depth, span, &modifier, error));
    TRY(error_next_local(&depth, span, &skipped, error));
    struct label filtered = asm__label(asm_);
    struct label invalid = asm__label(asm_);
    struct label plus = asm__label(asm_);
    struct label check = asm__label(asm_);
    asm__each_item(asm_, OPCODE_FILTER, filtered);
    asm__load_local(asm_, chord);
    asm__str(asm_, menus_text(self, TEXT("")));
    asm__simple(asm_, OPCODE_NE);
    asm__jump_if_false(asm_, invalid);
    asm__load_local(asm_, chord);
    asm__str(asm_, menus_text(self, TEXT("Mod")));
    asm__simple(asm_, OPCODE_NE);
    asm__jump_if_false(asm_, invalid);
    // Slice off the key. A literal plus occupies two empty fields.
    asm__load_local(asm_, chord);
    asm__str(asm_, menus_text(self, TEXT("+")));
    asm__simple(asm_, OPCODE_NE);
    asm__jump_if_false(asm_, plus);
    menus_if_suffix(self, asm_, chord, TEXT("++"), plus);
    menus_if_suffix(self, asm_, chord, TEXT("+"), invalid);
    menus_if_suffix(self, asm_, chord, TEXT("+Mod"), invalid);
    asm__number(asm_, -1.);
    asm__jump(asm_, check);
    asm__place(asm_, plus);
    asm__number(asm_, -2.);
    asm__place(asm_, check);
    asm__bind_local(asm_);
    asm__load_local(asm_, chord);
    asm__str(asm_, menus_text(self, TEXT("+")));
    asm__call(asm_, STDLIB_SPLIT);
    asm__number(asm_, 0.);
    asm__load_local(asm_, scratch);
    asm__call(asm_, STDLIB_SLICE);
    asm__drop_local(asm_);
    // Keep the chord if no modifier falls outside its allowed set.
    struct label explicit = asm__label(asm_);
    struct label ready = asm__label(asm_);
    asm__str(asm_, menus_text(self, TEXT("Alt")));
    asm__str(asm_, menus_text(self, TEXT("Shift")));
    asm__load_local(asm_, chord);
    asm__str(asm_, menus_text(self, TEXT("Mod+")));
    asm__call(asm_, STDLIB_INCLUDES);
    asm__jump_if_false(asm_, explicit);
    asm__str(asm_, menus_text(self, TEXT("Mod")));
    asm__list(asm_, 3);
    asm__jump(asm_, ready);
    asm__place(asm_, explicit);
    asm__str(asm_, menus_text(self, TEXT("Meta")));
    asm__str(asm_, menus_text(self, TEXT("Control")));
    asm__list(asm_, 4);
    struct label modifiers = asm__label(asm_);
    asm__place(asm_, ready);
    asm__bind_local(asm_);
    asm__each_item(asm_, OPCODE_FILTER, modifiers);
    asm__load_local(asm_, scratch);
    asm__load_local(asm_, modifier);
    asm__call(asm_, STDLIB_INCLUDES);
    asm__simple(asm_, OPCODE_NOT);
    asm__place(asm_, modifiers);
    asm__drop_local(asm_);
    asm__call(asm_, STDLIB_IS_EMPTY);
    asm__jump(asm_, filtered);
    asm__place(asm_, invalid);
    asm__bool(asm_, false);
    asm__place(asm_, filtered);
    asm__str(asm_, menus_text(self, TEXT(" ")));
    asm__call(asm_, STDLIB_JOIN);
    asm__str(asm_, menus_text(self, TEXT("Mod+")));
    asm__str(asm_, menus_text(self, format("{}+", command)));
    asm__call(asm_, STDLIB_REPLACE_ALL);
    asm__jump(asm_, done);
    asm__place(asm_, unchanged);
    asm__load_local(asm_, input);
    asm__place(asm_, done);
    asm__drop_local(asm_);
    return true;
}

// LLP 1021 §5.3.3: a root's chord for File ▸ Close Window, the one host item
// that takes a declared chord, `close-window=chord` (one `aria-keyshortcuts`
// chord with `Meta`, not one of the host's or the system's standard chords)
// or `close-window=none`.
// File: menus.rs:359-386
static bool menus_key_chord_ok(struct slice chord) {
    struct slice_list_slice_pair_option pairs = menus_menu_chord(chord);
    return pairs.some && !menus_standard_chord(&pairs.value);
}

// Every word is id=chord with a known id, each id once, and a chord that is `none` or a valid one.
static bool menus_key_pairs_valid(struct slice value) {
    struct slice_list words = slice_split_whitespace(value);
    for (uint32_t i = 0; i < words.count; i++) {
        struct slice id, chord;
        if (!slice_split_once(words.at[i], TEXT("="), &id, &chord))
            return false;
        if (!slice_list_has(MENU_KEYS, id) || (!slice_is(chord, "none") && !menus_key_chord_ok(chord)))
            return false;
        for (uint32_t j = 0; j < i; j++) {
            struct slice earlier;
            slice_split_once(words.at[j], TEXT("="), &earlier, NULL);
            if (slice_equal(earlier, id))
                return false;
        }
    }
    return true;
}

bool menus_check_menu_keys(struct ast_attr_list attrs, bool root, struct lower_error *error) {
    EACH (attr, attrs) {
        if (!slice_is(attr->name, "-exact-menu-keys"))
            continue;
        bool valid = root && attr->value.kind == EXPR_STR && menus_key_pairs_valid(attr->value.str.text);
        if (!valid)
            return error_err(
                TEXT("lower-menu-keys"),
                format("`-exact-menu-keys` belongs to a root and takes a literal whitespace-separated "
                       "list of id=chord, each id once, the chord `none` or one `aria-keyshortcuts` "
                       "chord with Meta or Mod (`Meta+Shift+W`) that is not one of the host's or the "
                       "system's own (⌘Q, ⌘W, ⌘H, ⌘M, ⌘-comma and the like); the ids: {}",
                       slice_join(MENU_KEYS, TEXT(", "))),
                attr->span, error);
    }
    return true;
}
