// contract/lower/src/menu_rows.rs
#include "lower.h"

// True when an optional text is the literal `lit`.
static bool literal_is(struct slice_option text, const char *lit) {
    return text.some && slice_is(text.value, lit);
}

// menu_rows.rs:14-16
bool menu_rows_has(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return true;
    return false;
}

// menu_rows.rs:19-29
struct slice_option menu_rows_literal(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;) {
        const struct ast_attr *attr = &attrs.at[i];
        if (!slice_equal(attr->name, name))
            continue;
        if (attr->value.kind == EXPR_STR)
            return (struct slice_option){true, attr->value.str.text};
        return (struct slice_option){};
    }
    return (struct slice_option){};
}

// menu_rows.rs:43-45
bool menu_rows_parent_popover(enum menu_rows_parent self) {
    return self == MENU_ROWS_PARENT_MENU || self == MENU_ROWS_PARENT_POPOVER;
}

// menu_rows.rs:49-79
struct menu_rows_parent_option_slice_option_pair menu_rows_parent_step(struct menu_rows_parent_option parent,
                                                                       struct slice tag,
                                                                       struct slice_option control,
                                                                       bool button,
                                                                       struct ast_attr_list attrs) {
    struct slice_option role = menu_rows_literal(attrs, TEXT("role"));
    bool popover = menu_rows_has(attrs, TEXT("popover"));
    struct menu_rows_parent_option next = {};
    if (((slice_is(tag, "dialog") || popover) && literal_is(role, "alertdialog"))
        || (parent.some && parent.value == MENU_ROWS_PARENT_ALERT
            && literal_is(menu_rows_literal(attrs, TEXT("alertPart")), "actions"))) {
        next = (struct menu_rows_parent_option){true, MENU_ROWS_PARENT_ALERT};
    } else if (popover) {
        bool panel = role.some ? !slice_is(role.value, "menu") : !menu_rows_has(attrs, TEXT("role"));
        next =
            (struct menu_rows_parent_option){true, panel ? MENU_ROWS_PARENT_POPOVER : MENU_ROWS_PARENT_MENU};
    } else if (parent.some && menu_rows_parent_popover(parent.value) && !button
               && literal_is(role, "group")) {
        next = (struct menu_rows_parent_option){true, MENU_ROWS_PARENT_SECTION};
    }
    // A nested popover or section supplies its own rows; it is no row of its parent's.
    bool menu_row = parent.some
                    && (parent.value == MENU_ROWS_PARENT_MENU || parent.value == MENU_ROWS_PARENT_POPOVER
                        || parent.value == MENU_ROWS_PARENT_SECTION)
                    && !next.some;
    return (struct menu_rows_parent_option_slice_option_pair){
        next, controls_button_context(tag, control, menu_row)};
}

// menu_rows.rs:94-115
void menu_rows_popovers(struct ast_node_list nodes, struct slice_menu_rows_kind_map *out) {
    EACH (n, ast_node_walk(nodes)) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        struct slice tag = node->element.tag;
        struct ast_attr_list attrs = node->element.attrs;
        struct slice_option id = menu_rows_literal(attrs, TEXT("id"));
        if (!((menu_rows_has(attrs, TEXT("popover")) || slice_is(tag, "dialog")) && id.some))
            continue;
        struct slice_option role = menu_rows_literal(attrs, TEXT("role"));
        enum menu_rows_kind kind;
        if (slice_is(tag, "dialog") || literal_is(role, "menu") || literal_is(role, "alertdialog"))
            kind = MENU_ROWS_KIND_MENU;
        else if (!menu_rows_has(attrs, TEXT("role")) || role.some)
            kind = MENU_ROWS_KIND_OTHER;
        else
            kind = MENU_ROWS_KIND_UNKNOWN;
        // Two arms that say different things leave it unsettled.
        bool fresh = false;
        enum menu_rows_kind *settled = slice_menu_rows_kind_map_entry(out, id.value, &fresh);
        if (fresh)
            *settled = kind;
        if (*settled != kind)
            *settled = MENU_ROWS_KIND_UNKNOWN;
    }
}

// menu_rows.rs:120-134
struct slice_option menu_rows_opens(struct ast_attr_list attrs) {
    // An empty `commandfor` names nothing, and HTML falls back to `popovertarget`.
    struct slice_option commandfor = menu_rows_literal(attrs, TEXT("commandfor"));
    if (menu_rows_has(attrs, TEXT("commandfor")) && !(commandfor.some && commandfor.value.length == 0)) {
        struct slice_option command = menu_rows_literal(attrs, TEXT("command"));
        if (!command.some)
            return (struct slice_option){};
        struct slice lower = slice_ascii_lower(command.value);
        if (slice_in(lower, "show-popover", "toggle-popover"))
            return commandfor;
        return (struct slice_option){};
    }
    if (menu_rows_has(attrs, TEXT("popovertargetaction"))) {
        struct slice_option action = menu_rows_literal(attrs, TEXT("popovertargetaction"));
        if (!action.some)
            return (struct slice_option){};
        if (slice_equal_ignore_case(action.value, TEXT("hide")))
            return (struct slice_option){};
    }
    return menu_rows_literal(attrs, TEXT("popovertarget"));
}

// menu_rows.rs:137-141
void menu_rows_notes(struct ast_node_list nodes, struct lower_error_list *out) {
    struct slice_menu_rows_kind_map ids = {};
    menu_rows_popovers(nodes, &ids);
    menu_rows_walk(nodes, false, ids, out);
}

// menu_rows.rs:143-172
void menu_rows_walk(struct ast_node_list nodes, bool in_menu, struct slice_menu_rows_kind_map ids,
                    struct lower_error_list *out) {
    EACH (n, nodes) {
        if (n->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(n);
            EACH (list, lists)
                menu_rows_walk(*list, in_menu, ids, out);
            continue;
        }
        struct slice tag = n->element.tag;
        struct ast_attr_list attrs = n->element.attrs;
        struct slice_option target = {};
        if (in_menu && slice_is(tag, "button"))
            target = menu_rows_opens(attrs);
        if (target.some) {
            enum menu_rows_kind *kind = slice_menu_rows_kind_map_get(ids, target.value);
            if (kind && *kind == MENU_ROWS_KIND_OTHER)
                PUSH(out, ((struct lower_error){
                              TEXT("lower-menu-row-popover"),
                              format("note: this menu row's `{}` opens from the menu's own invoker (the "
                                     "button that opened the menu, or the node its context menu opened on), "
                                     "not nested in the menu, so it stays open as the menu closes on choose, "
                                     "unless it is written inside the menu",
                                     target.value),
                              ast_node_span(n),
                          }));
        }
        bool menu = in_menu
                    || (menu_rows_has(attrs, TEXT("popover"))
                        && literal_is(menu_rows_literal(attrs, TEXT("role")), "menu"));
        menu_rows_walk(n->element.children, menu, ids, out);
    }
}

// menu_rows.rs:184-199
bool menu_rows_names_ids(struct slice attr) {
    return slice_in(attr, "interestfor", "id", "aria-actions", "aria-details", "aria-describedby",
                    "aria-labelledby", "aria-controls", "aria-activedescendant", "popovertarget",
                    "commandfor", "list");
}

// menu_rows.rs:203-217
void hint_ids_declare(struct hint_ids *self, struct ast_node_list view) {
    if (self->declared.count)
        return;
    EACH (n, ast_node_walk(view)) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        struct slice_option id = menu_rows_literal(node->element.attrs, TEXT("id"));
        if (!id.some)
            continue;
        bool fresh = false;
        bool *repeated = slice_bool_map_entry(&self->declared, id.value, &fresh);
        if (!fresh)
            *repeated = true;
    }
}

// menu_rows.rs:219-221
bool hint_ids_repeated(const struct hint_ids *self, struct slice id) {
    bool *repeated = slice_bool_map_get(self->declared, id);
    return repeated && *repeated;
}

// menu_rows.rs:223-226
void hint_ids_qualify(struct hint_ids *self, struct syntax_span attr, struct slice id, bool by_arm) {
    struct slice_bool_map *names = syntax_span_slice_bool_map_map_entry(&self->local, attr, nullptr);
    slice_bool_map_put(names, id, by_arm);
}

// menu_rows.rs:228-254
struct ast_attr_option hint_ids_scoped(const struct hint_ids *self, const struct ast_attr *attr,
                                       uint32_t instance, struct u32_option arm) {
    struct slice_bool_map *names = syntax_span_slice_bool_map_map_get(self->local, attr->span);
    if (!names)
        return (struct ast_attr_option){};
    if (attr->value.kind != EXPR_STR)
        return (struct ast_attr_option){};
    struct slice value = attr->value.str.text;
    struct slice_list words = {};
    EACH (word, slice_split_ascii_whitespace(value)) {
        struct slice id = *word;
        bool *by_arm = slice_bool_map_get(*names, *word);
        if (by_arm) {
            uint32_t arm_slot = arm.some && *by_arm ? arm.value + 1 : 0;
            id = format("{}@{}.{}", *word, instance, arm_slot);
            while (slice_bool_map_has(self->declared, id))
                id = format("{}_", id);
        }
        PUSH(&words, id);
    }
    struct ast_attr out = *attr;
    out.value = (struct expr){EXPR_STR, .str = {slice_join(words, TEXT(" ")), attr->value.str.span}};
    return (struct ast_attr_option){true, out};
}
