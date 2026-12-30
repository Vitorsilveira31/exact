// contract/analyze/src/shortcuts.rs
#include "analyze.h"

static struct slice_list_slice_list_pair shortcuts_chord_codes_for(struct slice chord, struct slice command);
static struct slice_list shortcuts_key_codes(struct slice key, bool shift);
static struct button_shortcut_list shortcuts_button_shortcuts(const struct ast_file *file);
static struct slice_option shortcuts_windows_keeps(struct slice_list modifiers, struct slice key);
static struct slice shortcuts_control_sibling(struct slice_list modifiers, struct slice key);

// The first attribute named `name`, or null.
static const struct ast_attr *shortcuts_attr(struct ast_attr_list attrs, const char *name) {
    EACH (attr, attrs)
        if (slice_is(attr->name, name))
            return attr;
    return nullptr;
}

// Whether any attribute is one that makes a component read keys itself.
static bool shortcuts_reads_keys(struct ast_attr_list attrs) {
    EACH (attr, attrs)
        if (slice_in(attr->name, "keydown", "keyup", "keycapture"))
            return true;
    return false;
}

// shortcuts.rs:33-105
// Each printable key's main-row code with the Shift state that types it, and the keypad's, which
// types it either way.
struct shortcut_key_code {
    uint32_t key;
    struct slice main;
    bool shifted;
    struct slice numpad;
};

static const struct shortcut_key_code SHORTCUT_KEY_CODES[] = {
    {'-', TEXT("Minus"), false, TEXT("NumpadSubtract")},
    {'_', TEXT("Minus"), true},
    {'=', TEXT("Equal"), false},
    {'+', TEXT("Equal"), true, TEXT("NumpadAdd")},
    {'[', TEXT("BracketLeft"), false},
    {'{', TEXT("BracketLeft"), true},
    {']', TEXT("BracketRight"), false},
    {'}', TEXT("BracketRight"), true},
    {'\\', TEXT("Backslash"), false},
    {'|', TEXT("Backslash"), true},
    {';', TEXT("Semicolon"), false},
    {':', TEXT("Semicolon"), true},
    {'\'', TEXT("Quote"), false},
    {'"', TEXT("Quote"), true},
    {'`', TEXT("Backquote"), false},
    {'~', TEXT("Backquote"), true},
    {',', TEXT("Comma"), false},
    {'<', TEXT("Comma"), true},
    {'.', TEXT("Period"), false, TEXT("NumpadDecimal")},
    {'>', TEXT("Period"), true},
    {'/', TEXT("Slash"), false, TEXT("NumpadDivide")},
    {'?', TEXT("Slash"), true},
};

// shortcuts.rs:22-28
static struct slice_list_slice_list_pair shortcuts_chord_codes_for(struct slice chord, struct slice command) {
    struct slice_list_slice_pair split = {};
    struct slice error = {};
    if (!shortcut_split_chord(chord, command, &split, &error))
        return (struct slice_list_slice_list_pair){};
    bool shift = slice_list_has(split.first, TEXT("Shift"));
    return (struct slice_list_slice_list_pair){split.first, shortcuts_key_codes(split.second, shift)};
}

// shortcuts.rs:33-105
static struct slice_list shortcuts_key_codes(struct slice key, bool shift) {
    if (slice_is(key, "Plus"))
        key = TEXT("+");
    else if (slice_is(key, "Space"))
        key = TEXT(" ");
    uint32_t offset = 0;
    uint32_t c = key.length ? next_code_point(key, &offset) : 0;
    if (!key.length || offset != key.length) {
        struct slice rest = {};
        uint8_t number = 0;
        bool function = slice_strip_prefix(key, TEXT("F"), &rest) && slice_u8(rest, &number) && number >= 1
                        && number <= 35;
        if (slice_is(key, "Enter"))
            return LIST_OF(struct slice_list, TEXT("Enter"), TEXT("NumpadEnter"));
        if (function
            || slice_in(key, "Tab", "Escape", "Backspace", "Delete", "Insert", "ArrowUp", "ArrowDown",
                        "ArrowLeft", "ArrowRight", "Home", "End", "PageUp", "PageDown"))
            return LIST_OF(struct slice_list, key);
        return (struct slice_list){};
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
        return LIST_OF(struct slice_list, format("Key{}", CHAR(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c)));
    if (c == ' ')
        return LIST_OF(struct slice_list, TEXT("Space"));
    if (c >= '0' && c <= '9') {
        if (shift)
            return (struct slice_list){};
        return LIST_OF(struct slice_list, format("Digit{}", CHAR(c)), format("Numpad{}", CHAR(c)));
    }
    struct slice symbols = TEXT(")!@#$%^&*(");
    for (uint32_t digit = 0; c < 128 && digit < symbols.length; digit++) {
        if (symbols.at[digit] != (char)c)
            continue;
        struct slice_list out = {};
        if (shift)
            PUSH(&out, format("Digit{}", digit));
        if (c == '*')
            PUSH(&out, TEXT("NumpadMultiply"));
        return out;
    }
    for (size_t i = 0; i < sizeof SHORTCUT_KEY_CODES / sizeof *SHORTCUT_KEY_CODES; i++) {
        const struct shortcut_key_code *code = &SHORTCUT_KEY_CODES[i];
        if (code->key != c)
            continue;
        struct slice_list out = {};
        if (code->shifted == shift)
            PUSH(&out, code->main);
        if (code->numpad.length)
            PUSH(&out, code->numpad);
        return out;
    }
    return (struct slice_list){};
}

// shortcuts.rs:107-116
bool shortcuts_declares_shortcuts(const struct ast_file *file) {
    EACH (component, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(component->view);
        EACH (node, nodes)
            if ((*node)->kind == AST_NODE_ELEMENT && slice_in((*node)->element.tag, "button", "link")
                && shortcuts_attr((*node)->element.attrs, "aria-keyshortcuts"))
                return true;
    }
    return false;
}

// shortcuts.rs:128-136
struct analyze_related_list button_shortcut_related(const struct button_shortcut *self, struct slice text,
                                                    struct syntax_span written) {
    struct analyze_related_list out = {};
    if (self->shortcut->value.kind != EXPR_STR)
        PUSH(&out, {written, format("\"{}\" is passed here", text)});
    return out;
}

static void shortcuts_literals(const struct ast_file *file, const struct expr *value, struct slice component,
                               uint8_t depth, struct slice_syntax_span_pair_list *out);

// Whether the last component named `component` declares the prop `prop`: a map of components keeps the
// last one of each name.
static bool shortcuts_declares_prop(const struct ast_file *file, struct slice component, struct slice prop) {
    const struct ast_component *found = nullptr;
    EACH (c, file->components)
        if (slice_equal(c->name, component))
            found = c;
    if (!found)
        return false;
    EACH (p, found->props)
        if (slice_equal(p->name, prop))
            return true;
    return false;
}

// shortcuts.rs:145-163
// The literal values of the arguments that the uses of `component`'s prop `prop` give, in the order
// the uses are written.
static void shortcuts_literals_of_prop(const struct ast_file *file, struct slice component, struct slice prop,
                                       uint8_t depth, struct slice_syntax_span_pair_list *out) {
    EACH (user, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(user->view);
        EACH (node, nodes) {
            if ((*node)->kind != AST_NODE_USE || !slice_equal((*node)->use.name, component))
                continue;
            EACH (arg, (*node)->use.args)
                if (slice_equal(arg->name, prop))
                    shortcuts_literals(file, &arg->value, user->name, (uint8_t)(depth + 1), out);
        }
    }
}

// shortcuts.rs:177-205
// The literal values `value` can take in `component`, each with the span that wrote it.
static void shortcuts_literals(const struct ast_file *file, const struct expr *value, struct slice component,
                               uint8_t depth, struct slice_syntax_span_pair_list *out) {
    switch (value->kind) {
    case EXPR_STR:
        PUSH(out, {value->str.text, value->str.span});
        break;
    case EXPR_TERNARY:
        shortcuts_literals(file, value->ternary.yes, component, depth, out);
        shortcuts_literals(file, value->ternary.no, component, depth, out);
        break;
    case EXPR_IDENT:
        if (depth < 8 && shortcuts_declares_prop(file, component, value->ident.name))
            shortcuts_literals_of_prop(file, component, value->ident.name, depth, out);
        break;
    default:
        break;
    }
}

// Pushes `nodes` on a walk stack, so that the first of them is popped last.
static void shortcuts_push(struct ast_node_ref_list *stack, struct ast_node_list nodes) {
    EACH (node, nodes)
        PUSH(stack, node);
}

// shortcuts.rs:142-265
// Every button or link with `aria-keyshortcuts` in `file`, with the values it can take: a
// literal, a conditional's two literals, and a component prop's literal arguments at each use; a
// value computed otherwise has none.
static struct button_shortcut_list shortcuts_button_shortcuts(const struct ast_file *file) {
    struct button_shortcut_list out = {};
    EACH (component, file->components) {
        struct ast_node_ref_list stack = {};
        EACH (node, component->view)
            PUSH(&stack, node);
        const struct ast_node **top;
        while ((top = POP(&stack))) {
            const struct ast_node *node = *top;
            switch (node->kind) {
            case AST_NODE_ELEMENT: {
                shortcuts_push(&stack, node->element.children);
                if (!slice_in(node->element.tag, "button", "link"))
                    continue;
                const struct ast_attr *shortcut = shortcuts_attr(node->element.attrs, "aria-keyshortcuts");
                if (!shortcut)
                    continue;
                struct button_shortcut button = {node->element.attrs, shortcut, {}};
                shortcuts_literals(file, &shortcut->value, component->name, 0, &button.values);
                PUSH(&out, button);
                break;
            }
            case AST_NODE_USE:
                shortcuts_push(&stack, node->use.children);
                break;
            case AST_NODE_EACH:
                shortcuts_push(&stack, node->each.body);
                break;
            case AST_NODE_WHEN:
                shortcuts_push(&stack, node->when.then);
                shortcuts_push(&stack, node->when.otherwise);
                break;
            case AST_NODE_MATCH:
                shortcuts_push(&stack, node->match.some.second);
                shortcuts_push(&stack, node->match.none);
                break;
            case AST_NODE_MATCH_ARMS:
                EACH (arm, node->match_arms.arms)
                    shortcuts_push(&stack, arm->body);
                break;
            case AST_NODE_LET:
                shortcuts_push(&stack, node->let.body);
                break;
            case AST_NODE_WITH_STYLE:
                shortcuts_push(&stack, node->with_style.body);
                break;
            case AST_NODE_SECTION:
                shortcuts_push(&stack, node->section.body);
                break;
            case AST_NODE_CHILDREN:
            case AST_NODE_EMPTY:
            case AST_NODE_HOLE:
            case AST_NODE_SLOT:
                break;
            }
        }
    }
    return out;
}

// Orders refusals by their place in the file.
static int shortcuts_error_order(const void *a, const void *b) {
    const struct analyze_error *x = a, *y = b;
    if (x->span.line != y->span.line)
        return x->span.line < y->span.line ? -1 : 1;
    return (x->span.col > y->span.col) - (x->span.col < y->span.col);
}

// Zero for two refusals at one span with one message, which `Vec::dedup_by` drops.
static int shortcuts_same_error(const void *a, const void *b) {
    const struct analyze_error *x = a, *y = b;
    return syntax_span_equal(x->span, y->span) && slice_equal(x->message, y->message) ? 0 : 1;
}

// shortcuts.rs:271-332
struct analyze_error_list shortcuts_check_shortcut_keys(const struct ast_file *file,
                                                        struct slice_slice_slice_list_map_map bound,
                                                        struct slice_option host) {
    struct analyze_error_list out = {};
    struct slice_option modifier = host.some ? shortcut_modifier(host) : (struct slice_option){};
    struct slice command = modifier.some ? modifier.value : TEXT("Mod");
    struct button_shortcut_list buttons = shortcuts_button_shortcuts(file);
    EACH (button, buttons) {
        const struct ast_attr *action = shortcuts_attr(button->attrs, "action");
        struct slice_option own = {};
        if (action && action->value.kind == EXPR_STR)
            own = (struct slice_option){true, action->value.str.text};
        EACH (value, button->values) {
            struct slice_list chords = slice_split_whitespace(value->first);
            EACH (chord, chords) {
                struct slice_list_slice_list_pair parts = shortcuts_chord_codes_for(*chord, command);
                EACH (code, parts.second) {
                    EACH (entry, bound) {
                        const struct slice_list *actions = slice_slice_list_map_get(entry->value, *code);
                        if (!actions)
                            continue;
                        struct slice_list quoted = {};
                        EACH (name, *actions)
                            PUSH(&quoted, format("`{}`", *name));
                        struct slice names = slice_join(quoted, TEXT(", "));
                        bool same = own.some && slice_list_has(*actions, own.value);
                        struct slice fix =
                            same ? format("the button's own `action` is one of them, so the key already "
                                          "reaches the world through it while it shows; drop {} from "
                                          "`Actions` or the shortcut",
                                          *code)
                                 : format("drop {} from `Actions` or the shortcut, or bind another key",
                                          *code);
                        struct slice_list modifiers = parts.first;
                        struct slice joined = slice_join(modifiers, TEXT("+"));
                        struct slice held = TEXT("no modifier");
                        if (modifiers.count && slice_list_has(modifiers, TEXT("Mod")))
                            held = format("exactly {} (Meta on Apple platforms, Control elsewhere)", joined);
                        else if (modifiers.count)
                            held = format("exactly {}", joined);
                        struct analyze_error error = {
                            TEXT("analyze-shortcut-world-key"),
                            format("`aria-keyshortcuts` \"{}\" takes {} pressed with {} held: while this "
                                   "control shows, surface `{}` does not hear that press as {}, though {} "
                                   "with other modifiers still reaches it; the shortcut activates the "
                                   "control first on every host; {}",
                                   *chord, *code, held, entry->key, names, *code, fix),
                            button->shortcut->span,
                            button_shortcut_related(button, value->first, value->second),
                        };
                        PUSH(&out, error);
                    }
                }
            }
        }
    }
    SORT(&out, shortcuts_error_order);
    DEDUP(&out, shortcuts_same_error);
    return out;
}

// Whether `modifiers` are exactly the modifiers `wanted`, each held and no others.
static bool shortcuts_only(struct slice_list modifiers, struct slice_list wanted) {
    if (modifiers.count != wanted.count)
        return false;
    EACH (name, wanted)
        if (!slice_list_has(modifiers, *name))
            return false;
    return true;
}

// shortcuts.rs:337-349
// What Windows does with a chord holding no Windows key (`Meta`) instead of giving it to the app,
// for the chords it keeps; `key` as `split_chord` gives it.
static struct slice_option shortcuts_windows_keeps(struct slice_list modifiers, struct slice key) {
    struct slice lower = slice_ascii_lower(key);
    if (slice_is(lower, "tab") && slice_list_has(modifiers, TEXT("Alt")))
        return (struct slice_option){true, TEXT("switching windows")};
    if (slice_is(lower, "escape")
        && shortcuts_only(modifiers, LIST_OF(struct slice_list, TEXT("Control"), TEXT("Shift"))))
        return (struct slice_option){true, TEXT("opening Task Manager")};
    if (slice_is(lower, "escape") && shortcuts_only(modifiers, LIST_OF(struct slice_list, TEXT("Control"))))
        return (struct slice_option){true, TEXT("opening Start")};
    if (slice_is(lower, "delete")
        && shortcuts_only(modifiers, LIST_OF(struct slice_list, TEXT("Control"), TEXT("Alt"))))
        return (struct slice_option){true, TEXT("its security screen")};
    if (slice_is(lower, "f4") && shortcuts_only(modifiers, LIST_OF(struct slice_list, TEXT("Alt"))))
        return (struct slice_option){true, TEXT("closing the window")};
    if (slice_is(lower, "space") && shortcuts_only(modifiers, LIST_OF(struct slice_list, TEXT("Alt"))))
        return (struct slice_option){true, TEXT("the window's system menu")};
    return (struct slice_option){};
}

// shortcuts.rs:353-363
// The chord with `Control` held where it holds `Meta`: its key and other modifiers kept, and
// `Meta` only dropped where `Control` is held too.
static struct slice shortcuts_control_sibling(struct slice_list modifiers, struct slice key) {
    struct slice_list chord = {};
    EACH (m, modifiers) {
        struct slice name = slice_equal(*m, TEXT("Meta")) ? TEXT("Control") : *m;
        if (!slice_list_has(chord, name))
            PUSH(&chord, name);
    }
    PUSH(&chord, slice_is(key, "+") ? TEXT("Plus") : key);
    return slice_join(chord, TEXT("+"));
}

// Whether one of `chords` is `sibling`.
static bool shortcuts_any_same(struct slice_list chords, struct slice sibling) {
    EACH (c, chords)
        if (shortcut_same_chord(*c, sibling))
            return true;
    return false;
}

// shortcuts.rs:374-427
struct analyze_error_list shortcuts_check_windows_shortcuts(const struct ast_file *file) {
    struct analyze_error_list out = {};
    struct button_shortcut_list buttons = shortcuts_button_shortcuts(file);
    EACH (button, buttons) {
        EACH (value, button->values) {
            struct slice_list chords = slice_split_whitespace(value->first);
            EACH (chord, chords) {
                struct slice_list_slice_pair split = {};
                struct slice split_error = {};
                if (!shortcut_split_chord(*chord, TEXT("Control"), &split, &split_error))
                    continue;
                struct slice id = {};
                struct slice message = {};
                if (slice_list_has(split.first, TEXT("Meta"))) {
                    struct slice sibling = shortcuts_control_sibling(split.first, split.second);
                    if (shortcuts_any_same(chords, sibling))
                        continue;
                    struct slice_list_slice_pair sibling_split = {};
                    if (!shortcut_split_chord(sibling, TEXT("Control"), &sibling_split, &split_error))
                        UNREACHABLE("the Control sibling of a chord splits");
                    struct slice_option kept =
                        shortcuts_windows_keeps(sibling_split.first, sibling_split.second);
                    struct slice advice = {};
                    if (kept.some) {
                        advice = format("its Control chord, \"{}\", Windows keeps for {}, so add another",
                                        sibling, kept.value);
                    } else {
                        struct slice_list list = {};
                        EACH (c, chords) {
                            PUSH(&list, *c);
                            if (slice_equal(*c, *chord))
                                PUSH(&list, sibling);
                        }
                        advice = format("add \"{}\" beside it: \"{}\"", sibling, slice_join(list, TEXT(" ")));
                    }
                    id = TEXT("analyze-shortcut-meta-only");
                    message = format(
                        "`aria-keyshortcuts` \"{}\" has no Control chord beside it: on Windows `Meta` is the "
                        "Windows key, whose chords the shell takes before the app hears them, and a host "
                        "matches a chord as written, so this shortcut never fires there; {}",
                        *chord, advice);
                } else {
                    struct slice_option kept = shortcuts_windows_keeps(split.first, split.second);
                    if (!kept.some)
                        continue;
                    id = TEXT("analyze-shortcut-windows-reserved");
                    message = format("`aria-keyshortcuts` \"{}\" is a chord Windows keeps for {}, so on "
                                     "Windows it never activates this control; choose another",
                                     *chord, kept.value);
                }
                struct analyze_error error = {id, message, button->shortcut->span,
                                              button_shortcut_related(button, value->first, value->second)};
                PUSH(&out, error);
            }
        }
    }
    SORT(&out, shortcuts_error_order);
    DEDUP(&out, shortcuts_same_error);
    return out;
}

// The first chord of `text` that does not hold `Meta`, which a browser hears.
static bool shortcuts_heard_chord(struct slice text, struct slice *chord) {
    struct slice_list chords = slice_split_whitespace(text);
    EACH (c, chords)
        if (!slice_contains(*c, TEXT("Meta"))) {
            *chord = *c;
            return true;
        }
    return false;
}

// Whether span `a` is written before span `b`.
static bool shortcuts_before(struct syntax_span a, struct syntax_span b) {
    return a.line < b.line || (a.line == b.line && a.col < b.col);
}

// shortcuts.rs:432-457
struct analyze_error_option shortcuts_check_web_shortcuts(const struct ast_file *file) {
    EACH (component, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(component->view);
        EACH (node, nodes)
            if ((*node)->kind == AST_NODE_ELEMENT && shortcuts_reads_keys((*node)->element.attrs))
                return (struct analyze_error_option){};
    }
    struct button_shortcut_list buttons = shortcuts_button_shortcuts(file);
    const struct button_shortcut *first = nullptr;
    const struct slice_syntax_span_pair *heard = nullptr;
    struct slice chord = {};
    EACH (button, buttons) {
        EACH (value, button->values) {
            struct slice found = {};
            if (!shortcuts_heard_chord(value->first, &found))
                continue;
            if (!first || shortcuts_before(button->shortcut->span, first->shortcut->span)) {
                first = button;
                heard = value;
                chord = found;
            }
            break;
        }
    }
    if (!first)
        return (struct analyze_error_option){};
    struct analyze_error error = {
        TEXT("analyze-shortcut-web-off"),
        format("`aria-keyshortcuts` \"{}\" does nothing in a browser until app.json turns shortcuts on; add "
               "`\"web_shortcuts\": {{}}` to app.json",
               chord),
        first->shortcut->span,
        button_shortcut_related(first, heard->first, heard->second),
    };
    return (struct analyze_error_option){true, error};
}
