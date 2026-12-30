// contract/cli/src/lowered/host_checks.rs
#include "../driver.h"

// The last attribute named `name`, or null.
static const struct ast_attr *host_checks_last_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs) {
        if (slice_equal(a->name, name))
            return a;
    }
    return nullptr;
}

// The span of the last attribute named `name`, or of `node` when it has none.
static struct syntax_span host_checks_last_span(struct ast_attr_list attrs, struct slice name,
                                                const struct ast_node *node) {
    const struct ast_attr *a = host_checks_last_attr(attrs, name);
    return a ? a->span : ast_node_span(node);
}

// host_checks.rs:6-11
struct slice_option host_checks_word(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *a = host_checks_last_attr(attrs, name);
    if (!a || a->value.kind != EXPR_STR)
        return (struct slice_option){};
    return (struct slice_option){true, a->value.str.text};
}

// Whether the host is none, iOS or macOS.
static bool host_checks_apple(struct slice_option host) {
    return !host.some || slice_in(host.value, "ios", "macos");
}

// Whether the element edits plain text: a text field that is not a search or a password, and takes one value.
static bool host_checks_edits_plain_text(struct slice tag, struct expr_list words,
                                         struct ast_attr_list attrs) {
    if (!controls_edits_text(controls_payload_control(tag, attrs)))
        return false;
    const struct ast_attr *kind = host_checks_last_attr(attrs, TEXT("type"));
    if (kind
        && !(kind->value.kind == EXPR_STR && !slice_equal_ignore_case(kind->value.str.text, TEXT("search"))
             && !slice_equal_ignore_case(kind->value.str.text, TEXT("password"))))
        return false;
    const struct ast_attr *multiple = host_checks_last_attr(attrs, TEXT("multiple"));
    if (multiple && multiple->value.kind == EXPR_BOOL && multiple->value.bool_.value)
        return false;
    if (multiple && multiple->value.kind != EXPR_BOOL)
        return false;
    for (uint32_t i = 0; i < words.count; i++) {
        if (controls_is_input_multiple(tag, &words.at[i]))
            return false;
    }
    return true;
}

// The lists of sibling nodes of a view: the root's first, then those under each node in walk order.
static struct ast_node_list_list host_checks_sibling_lists(struct ast_node_list view) {
    struct ast_node_list_list out = {};
    PUSH(&out, view);
    struct ast_node_ref_list walk = ast_node_walk(view);
    EACH (node, walk) {
        struct ast_node_list_list lists = ast_node_child_lists(*node);
        EACH (list, lists)
            PUSH(&out, *list);
    }
    return out;
}

// One list of siblings for the selection-action check.
static bool host_checks_selection_siblings(struct ast_node_list siblings, struct slice_option host,
                                           struct lower_error *error) {
    struct slice_option editor = {};
    EACH (node, siblings) {
        if (node->kind != AST_NODE_ELEMENT) {
            editor = (struct slice_option){};
            continue;
        }
        struct slice tag = node->element.tag;
        struct expr_list positional = node->element.positional;
        struct ast_attr_list attrs = node->element.attrs;
        struct slice_option menu = {};
        if (slice_is(tag, "button"))
            menu = host_checks_word(attrs, TEXT("-exact-menu"));
        if (!menu.some || !controls_selection_menu(menu.value)) {
            struct slice_option id = host_checks_word(attrs, TEXT("id"));
            editor = (id.some && host_checks_edits_plain_text(tag, positional, attrs))
                         ? id
                         : (struct slice_option){};
            continue;
        }
        struct slice_option controls = host_checks_word(attrs, TEXT("aria-controls"));
        const char *fix = nullptr;
        if (!host_checks_apple(host))
            fix = "requires iOS or macOS. Omit it and keep the button beside the field.";
        else if (!editor.some || !controls.some || !slice_equal(controls.value, editor.value))
            fix =
                "needs the plain `input` or `textarea` that it acts on directly before it. Give that field a "
                "literal id and set the button's aria-controls to it.";
        if (!fix)
            continue;
        *error = (struct lower_error){TEXT("lower-menu-placement"),
                                      format("`-exact-menu=\"{}\"` {}", menu.value, fix),
                                      host_checks_last_span(attrs, TEXT("-exact-menu"), node)};
        return false;
    }
    return true;
}

// host_checks.rs:15-71
bool host_checks_selection_actions(const struct ast_file *file, struct slice_option host,
                                   struct lower_error *error) {
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_node_list_list groups = host_checks_sibling_lists(file->components.at[i].view);
        EACH (siblings, groups) {
            if (!host_checks_selection_siblings(*siblings, host, error))
                return false;
        }
    }
    return true;
}

// host_checks.rs:75-97
bool host_checks_icon_rows(const struct ast_file *file, struct slice_option host, struct lower_error *error) {
    if (!host.some || !slice_is(host.value, "ios") || !ast_file_collections(file).count)
        return true;
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_node_ref_list walk = ast_node_walk(file->components.at[i].view);
        EACH (node, walk) {
            if ((*node)->kind != AST_NODE_ELEMENT)
                continue;
            struct ast_attr_list attrs = (*node)->element.attrs;
            const struct ast_attr *place = host_checks_last_attr(attrs, TEXT("-exact-menu"));
            struct slice_option words = host_checks_word(attrs, TEXT("-exact-menu"));
            if (!place || !words.some)
                continue;
            struct slice_option_slice_list_pair menu = controls_menu_words(words.value);
            if (slice_list_has(menu.second, TEXT("icon"))) {
                *error = (struct lower_error){
                    TEXT("lower-menu-placement"),
                    TEXT("`-exact-menu=\"icon\"` lists a row on iOS only in an app "
                         "without collections. Write `dock` to list it in the Dock of the Mac"),
                    place->span};
                return false;
            }
        }
    }
    return true;
}

// The menu a command is placed in, and whether the command is an `alternate` one.
struct host_checks_menu_read {
    struct slice_option name;
    bool alternate;
};

// host_checks.rs:103-118
static struct host_checks_menu_read host_checks_read_placement(struct slice placement) {
    struct slice_option_slice_list_pair words = controls_menu_words(placement);
    struct slice_list names = words.second;
    struct host_checks_menu_read out = {{}, slice_list_has(names, TEXT("alternate"))};
    EACH (name, names) {
        if (slice_in(*name, "icon", "dock", "status", "search", "none", "selection"))
            return (struct host_checks_menu_read){{}, out.alternate};
    }
    struct slice_option id = {};
    EACH (name, names) {
        if (!slice_in(*name, "alternate", "separator", "only")) {
            id = (struct slice_option){true, *name};
            break;
        }
    }
    out.name = words.first.some ? words.first : id;
    return out;
}

// The shortcut of a button on a Mac: whether Option is held, the other modifiers, and the key in lower case.
struct host_checks_chord {
    bool option;
    bool others[3];
    struct slice key;
};

// host_checks.rs:120-127
static bool host_checks_chord_of(struct slice keys, struct host_checks_chord *out) {
    struct slice_list words = slice_split_whitespace(keys);
    if (words.count != 1)
        return false;
    struct slice_list_slice_pair split = {};
    struct slice error = {};
    if (!shortcut_split_chord(words.at[0], TEXT("Meta"), &split, &error))
        return false;
    struct slice key = slice_equal(split.second, TEXT("+")) ? TEXT("Plus") : split.second;
    out->option = slice_list_has(split.first, TEXT("Alt"));
    out->others[0] = slice_list_has(split.first, TEXT("Meta"));
    out->others[1] = slice_list_has(split.first, TEXT("Control"));
    out->others[2] = slice_list_has(split.first, TEXT("Shift"));
    out->key = slice_lower(key);
    return true;
}

// Whether `keys` is the shortcut of `base` with Option added, and the same key.
static bool host_checks_folds(struct slice base, struct slice keys) {
    struct host_checks_chord first = {}, second = {};
    if (!host_checks_chord_of(base, &first) || !host_checks_chord_of(keys, &second))
        return false;
    if (first.option || !second.option || !slice_equal(first.key, second.key))
        return false;
    for (uint32_t i = 0; i < 3; i++) {
        if (first.others[i] != second.others[i])
            return false;
    }
    return true;
}

// The button directly before a command in its list, unless that button is itself an `alternate` one.
struct host_checks_above {
    bool some;
    struct slice place;
    struct slice keys;
};

// One list of siblings for the alternates check.
static bool host_checks_alternate_siblings(struct ast_node_list siblings, struct lower_error *error) {
    struct host_checks_above above = {};
    EACH (node, siblings) {
        struct host_checks_above before = above;
        above = (struct host_checks_above){};
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        struct ast_attr_list attrs = node->element.attrs;
        struct slice_option words = {};
        if (slice_is(node->element.tag, "button"))
            words = host_checks_word(attrs, TEXT("-exact-menu"));
        if (!words.some)
            continue;
        struct host_checks_menu_read placed = host_checks_read_placement(words.value);
        struct slice_option keys_word = host_checks_word(attrs, TEXT("aria-keyshortcuts"));
        struct slice keys = keys_word.some ? keys_word.value : (struct slice){};
        if (!placed.alternate) {
            above = placed.name.some ? (struct host_checks_above){true, placed.name.value, keys}
                                     : (struct host_checks_above){};
            continue;
        }
        if (before.some && placed.name.some && slice_equal(before.place, placed.name.value)
            && host_checks_folds(before.keys, keys))
            continue;
        *error = (struct lower_error){TEXT("lower-menu-placement"),
                                      TEXT("A command with `alternate` replaces the button directly before "
                                           "it while Option is held. Put both "
                                           "in the same menu, give that button one shortcut, and give this "
                                           "one the same shortcut with Alt, as in "
                                           "`aria-keyshortcuts=\"Mod+Shift+C\"` and `\"Mod+Alt+Shift+C\"`. "
                                           "To list both commands, remove "
                                           "`alternate`"),
                                      host_checks_last_span(attrs, TEXT("-exact-menu"), node)};
        return false;
    }
    return true;
}

// host_checks.rs:101-163
bool host_checks_alternates(const struct ast_file *file, struct lower_error *error) {
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_node_list_list groups = host_checks_sibling_lists(file->components.at[i].view);
        EACH (siblings, groups) {
            if (!host_checks_alternate_siblings(*siblings, error))
                return false;
        }
    }
    return true;
}

// host_checks.rs:167-195
bool host_checks_sidebar_tabs(const struct ast_file *file, struct slice_option host,
                              struct lower_error *error) {
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_node_ref_list walk = ast_node_walk(file->components.at[i].view);
        EACH (node, walk) {
            if ((*node)->kind != AST_NODE_ELEMENT)
                continue;
            struct ast_attr_list attrs = (*node)->element.attrs;
            struct slice_option placement = host_checks_word(attrs, TEXT("toolbarPlacement"));
            if (!placement.some || !slice_is(placement.value, "sidebar-adaptable"))
                continue;
            struct slice_option role = host_checks_word(attrs, TEXT("role"));
            const char *fix = nullptr;
            if (!role.some || !slice_is(role.value, "tablist"))
                fix = "needs the root `row role=\"tablist\"`";
            else if (!host_checks_apple(host))
                fix = "requires iOS or macOS. Write toolbarPlacement=(page.platform == \"ios\" || "
                      "page.platform == "
                      "\"macos\" ? \"sidebar-adaptable\" : \"\"). Here the tablist stays a row; show "
                      "ordinary links to "
                      "the tabs beside the page in a wide window.";
            if (!fix)
                continue;
            *error = (struct lower_error){TEXT("lower-attr-value"),
                                          format("toolbarPlacement=\"sidebar-adaptable\" {}", fix),
                                          host_checks_last_span(attrs, TEXT("toolbarPlacement"), *node)};
            return false;
        }
    }
    return true;
}

// host_checks.rs:198-220
bool host_checks_multiple_selects(const struct ast_file *file, struct slice_option host,
                                  struct lower_error *error) {
    if (!host.some || slice_is(host.value, "web"))
        return true;
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_node_ref_list walk = ast_node_walk(file->components.at[i].view);
        EACH (node, walk) {
            if ((*node)->kind != AST_NODE_ELEMENT || !slice_is((*node)->element.tag, "select"))
                continue;
            struct ast_attr_list attrs = (*node)->element.attrs;
            EACH (a, attrs) {
                if (slice_equal(a->name, TEXT("multiple"))) {
                    *error = (struct lower_error){
                        TEXT("lower-attr-tag"),
                        TEXT("`select multiple` works only on the web. On this host, write an "
                             "`input type=\"checkbox\" switch` for each choice, with `checked=` "
                             "and `change=`, or a `select` of one value"),
                        a->span};
                    return false;
                }
            }
        }
    }
    return true;
}
