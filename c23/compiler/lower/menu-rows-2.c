// contract/lower/src/menu_rows.rs
#include "lower.h"

static struct slice_bool_pair_option menu_rows_indicator_condition(const struct expr *expr);
static bool menu_rows_shows_symbol(struct ast_node_list nodes);

struct menu_rows_invoker {
    uint32_t instance;
    struct slice tag;
    const struct ast_attr *attr;
};
LIST(menu_rows_invokers, struct menu_rows_invoker);

struct menu_rows_reference {
    struct u32_slice_pair key;
    struct syntax_span span;
};
LIST(menu_rows_references, struct menu_rows_reference);

static int menu_rows_pair_order(const void *a, const void *b) {
    const struct u32_slice_pair *x = a, *y = b;
    if (x->first != y->first)
        return x->first < y->first ? -1 : 1;
    return slice_order(&x->second, &y->second);
}
MAP(menu_targets, struct u32_slice_pair, bool, menu_rows_pair_order);
SET(menu_hints, struct u32_slice_pair, menu_rows_pair_order);

static bool menu_rows_has_whitespace(struct slice text) {
    for (uint32_t at = 0; at < text.length;)
        if (is_whitespace(next_code_point(text, &at)))
            return true;
    return false;
}

// The attribute's literal value is `value`.
static bool menu_rows_is(struct ast_attr_list attrs, struct slice name, const char *value) {
    struct slice_option text = menu_rows_literal(attrs, name);
    return text.some && slice_is(text.value, value);
}

static bool menu_rows_refuse(struct syntax_span span, struct slice reason, struct lower_error *error) {
    return error_err(TEXT("lower-attr-tag"), format("`-exact-menu-indicator` {}", reason), span, error);
}

static bool menu_rows_visible(const struct expr *e, struct syntax_span span, bool *out,
                              struct lower_error *error) {
    if (e->kind == EXPR_STR && slice_is(e->str.text, "visible")) {
        *out = true;
        return true;
    }
    if (e->kind == EXPR_STR && slice_in(e->str.text, "automatic", "hidden")) {
        *out = false;
        return true;
    }
    return menu_rows_refuse(span, TEXT("takes \"automatic\", \"visible\" or \"hidden\", or a choice of two."),
                            error);
}

static bool menu_rows_check(struct syntax_span span, struct ast_node_list nodes, struct lower_error *error) {
    if (menu_rows_shows_symbol(nodes))
        return menu_rows_refuse(
            span, TEXT("uses the button's symbol. Show only text when the indicator is visible."), error);
    return true;
}

// menu_rows.rs:259-349
bool menu_rows_interest(struct ast_node_list view, struct hint_ids *ids, struct syntax_span_option *out,
                        struct lower_error *error) {
    struct ast_node_ref_list walked = ast_node_walk(view);
    bool interested = false;
    for (uint32_t i = 0; i < walked.count && !interested; i++)
        interested = walked.at[i]->kind == AST_NODE_ELEMENT
                     && menu_rows_has(walked.at[i]->element.attrs, TEXT("interestfor"));
    if (!interested) {
        *out = (struct syntax_span_option){};
        return true;
    }
    hint_ids_declare(ids, view);
    struct ast_node_list_list scopes = {};
    PUSH(&scopes, view);
    struct syntax_span_option first = {};
    while (scopes.count) {
        struct ast_node_list scope = scopes.at[--scopes.count];
        struct ast_node_ref_list pending = {};
        for (uint32_t i = 0; i < scope.count; i++)
            PUSH(&pending, &scope.at[i]);
        struct menu_targets targets = {};
        struct menu_rows_invokers invokers = {};
        struct menu_rows_references references = {};
        while (pending.count) {
            const struct ast_node *node = pending.at[--pending.count];
            if (node->kind == AST_NODE_EACH || node->kind == AST_NODE_WHEN || node->kind == AST_NODE_MATCH
                || node->kind == AST_NODE_MATCH_ARMS) {
                EXTEND(&scopes, ast_node_child_lists(node));
                continue;
            }
            EACH (child_list, ast_node_child_lists(node))
                EACH (child, *child_list)
                    PUSH(&pending, child);
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            struct ast_attr_list attrs = node->element.attrs;
            struct slice_option id = menu_rows_literal(attrs, TEXT("id"));
            if (id.some) {
                bool hint = menu_rows_is(attrs, TEXT("popover"), "hint")
                            || (menu_rows_is(attrs, TEXT("popover"), "manual")
                                && menu_rows_is(attrs, TEXT("role"), "tooltip"));
                struct u32_slice_pair key = {node->element.instance, id.value};
                bool fresh;
                bool *unique = menu_targets_entry(&targets, key, &fresh);
                *unique = fresh && hint;
            }
            EACH (attr, attrs) {
                if (menu_rows_names_ids(attr->name) && attr->value.kind == EXPR_STR) {
                    struct slice_list words = slice_split_ascii_whitespace(attr->value.str.text);
                    EACH (word, words)
                        PUSH(&references, {{node->element.instance, *word}, attr->span});
                }
            }
            const struct ast_attr *invoker_attr = nullptr;
            EACH (attr, attrs) {
                if (slice_is(attr->name, "interestfor")) {
                    invoker_attr = attr;
                    break;
                }
            }
            if (invoker_attr)
                PUSH(&invokers, {node->element.instance, node->element.tag, invoker_attr});
        }
        struct menu_hints hints = {};
        EACH (invoker, invokers) {
            struct slice_option name = {};
            if (invoker->attr->value.kind == EXPR_STR) {
                struct slice id = invoker->attr->value.str.text;
                if (id.length && !menu_rows_has_whitespace(id))
                    name = (struct slice_option){true, id};
            }
            bool *target =
                name.some ? menu_targets_get(targets, (struct u32_slice_pair){invoker->instance, name.value})
                          : nullptr;
            if (!slice_in(invoker->tag, "button", "link") || !target || !*target) {
                struct slice shown = name.some ? name.value : TEXT("tip");
                return error_err(
                    TEXT("lower-attr-value"),
                    format(
                        "Write `interestfor=\"{}\"` on a button or link and give one popover in the same "
                        "component, branch and row `id=\"{}\" popover=\"hint\"`. Use matching literal ids.",
                        shown, shown),
                    invoker->attr->span, error);
            }
            if (!first.some)
                first = (struct syntax_span_option){true, invoker->attr->span};
            if (name.some && hint_ids_repeated(ids, name.value))
                menu_hints_add(&hints, (struct u32_slice_pair){invoker->instance, name.value});
        }
        EACH (reference, references)
            if (menu_hints_has(hints, reference->key))
                hint_ids_qualify(ids, reference->span, reference->key.second, true);
    }
    *out = first;
    return true;
}

// menu_rows.rs:353-366
// The boolean that `expr` names, and whether an odd number of `!` negates it. Inlining a
// component can wrap its prop in a type or put a negated argument under another `!`.
static struct slice_bool_pair_option menu_rows_indicator_condition(const struct expr *expr) {
    bool negated = false;
    for (;;) {
        switch (expr->kind) {
        case EXPR_IDENT:
            return (struct slice_bool_pair_option){true, {expr->ident.name, negated}};
        case EXPR_TYPED:
            expr = expr->typed.value;
            break;
        case EXPR_UNARY:
            if (expr->unary.op != UN_OP_NOT)
                return (struct slice_bool_pair_option){};
            negated = !negated;
            expr = expr->unary.operand;
            break;
        default:
            return (struct slice_bool_pair_option){};
        }
    }
}

// menu_rows.rs:369-384
// Whether a branch that can show holds a node that takes the button's symbol slot.
static bool menu_rows_shows_symbol(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT && slice_in(node->element.tag, "image", "progress"))
            return true;
        if (node->kind == AST_NODE_WHEN) {
            struct bool_option settled = arms_settled(&node->when.cond);
            if (settled.some)
                return menu_rows_shows_symbol(settled.value ? node->when.then : node->when.otherwise);
            return menu_rows_shows_symbol(node->when.then) || menu_rows_shows_symbol(node->when.otherwise);
        }
        EACH (child_list, ast_node_child_lists(node))
            if (menu_rows_shows_symbol(*child_list))
                return true;
    }
    return false;
}

// menu_rows.rs:389-529
bool lower_lowerer_menu_indicator(struct lower_lowerer *self, const struct ast_attr *a,
                                  struct ast_attr_list attrs, bool native, struct ast_node_list children,
                                  uint32_t instance, struct ast_node_list_option *out,
                                  struct lower_error *error) {
    struct syntax_span span = a->span;
    if (self->cx.shortcut_platform.some && !slice_in(self->cx.shortcut_platform.value, "ios", "macos"))
        return menu_rows_refuse(span, TEXT("requires iOS or macOS. Omit it on this host."), error);
    bool menu = false;
    struct slice_option opened = menu_rows_opens(attrs);
    if (opened.some) {
        struct ast_node_ref_list walked = ast_node_walk(self->reveal_view);
        uint32_t targets = 0;
        bool all_menus = true;
        for (uint32_t i = 0; i < walked.count; i++) {
            const struct ast_node *node = walked.at[i];
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            struct slice_option id = menu_rows_literal(node->element.attrs, TEXT("id"));
            if (!id.some || !slice_equal(id.value, opened.value))
                continue;
            targets++;
            all_menus = all_menus && menu_rows_has(node->element.attrs, TEXT("popover"))
                        && menu_rows_is(node->element.attrs, TEXT("role"), "menu");
        }
        menu = targets > 0 && all_menus;
    }
    if (self->in_header || self->in_bottom_toolbar)
        return menu_rows_refuse(span, TEXT("needs a page button. Omit it in a native bar."), error);
    if (!native || !menu
        || (self->menu_parent.some
            && (self->menu_parent.value == MENU_ROWS_PARENT_MENU
                || self->menu_parent.value == MENU_ROWS_PARENT_SECTION
                || self->menu_parent.value == MENU_ROWS_PARENT_ALERT))
        || menu_rows_has(attrs, TEXT("commandfor")) || menu_rows_has(attrs, TEXT("contextPopover")))
        return menu_rows_refuse(span,
                                TEXT("needs a native button whose popovertarget opens a popover with "
                                     "role=\"menu\". Omit the indicator "
                                     "on other buttons."),
                                error);
    const struct ast_attr *direction = nullptr;
    EACH_BACK (candidate, attrs) {
        if (slice_is(candidate->name, "flex-direction")) {
            direction = candidate;
            break;
        }
    }
    if (direction) {
        struct slice_list_option arms = native_rows_literals(&direction->value);
        if (arms.some && slice_list_has(arms.value, TEXT("column")))
            return menu_rows_refuse(
                span, TEXT("needs a horizontal button. Remove \"column\" from its flex-direction."), error);
    }
    bool yes = false, no = false;
    const struct expr *condition = nullptr;
    if (a->value.kind == EXPR_TERNARY) {
        if (!menu_rows_visible(a->value.ternary.yes, span, &yes, error))
            return false;
        if (!menu_rows_visible(a->value.ternary.no, span, &no, error))
            return false;
        struct bool_option settled = arms_settled(a->value.ternary.condition);
        if (settled.some) {
            yes = settled.value ? yes : no;
            no = false;
        } else {
            condition = a->value.ternary.condition;
        }
    } else if (!menu_rows_visible(&a->value, span, &yes, error)) {
        return false;
    }
    if (condition) {
        if (!menu_rows_indicator_condition(condition).some)
            return menu_rows_refuse(span,
                                    TEXT("does not accept compound conditions. Derive a boolean and use its "
                                         "name or its negation."),
                                    error);
        if (yes != no && menu_rows_has(attrs, TEXT("-exact-sizing-titles")))
            return menu_rows_refuse(
                span,
                TEXT("changes the button's symbol. Remove `-exact-sizing-titles` or use a fixed indicator."),
                error);
    }
    if (!yes && !no) {
        *out = (struct ast_node_list_option){};
        return true;
    }
    // The native caption measures its symbol and gap together. Keep an icon-only
    // alternative in the same region so the button never has two symbols.
    struct expr symbol = {.kind = EXPR_STR, .str = {.text = TEXT("symbol:sf/chevron.down"), .span = span}};
    struct ast_node arrow = {.kind = AST_NODE_ELEMENT,
                             .element = {.tag = TEXT("image"),
                                         .positional = LIST_OF(struct expr_list, symbol),
                                         .instance = instance,
                                         .span = span}};
    struct ast_node_list face = ast_node_list_clone(children);
    if (condition && yes != no) {
        if (face.count == 1 && face.at[0].kind == AST_NODE_WHEN) {
            struct ast_node *branch_node = &face.at[0];
            struct slice_bool_pair_option cond_name = menu_rows_indicator_condition(condition);
            struct slice_bool_pair_option branch_name =
                menu_rows_indicator_condition(&branch_node->when.cond);
            if (cond_name.some && branch_name.some
                && slice_equal(cond_name.value.first, branch_name.value.first)) {
                bool invert = cond_name.value.second, reversed = branch_name.value.second;
                struct ast_node_list *shown =
                    (yes ^ invert ^ reversed) ? &branch_node->when.then : &branch_node->when.otherwise;
                if (!menu_rows_check(span, *shown, error))
                    return false;
                PUSH(shown, arrow);
                *out = (struct ast_node_list_option){true, face};
                return true;
            }
        }
        if (!menu_rows_check(span, children, error))
            return false;
        struct ast_node_list then = {}, otherwise = {};
        if (yes)
            PUSH(&then, arrow);
        else
            PUSH(&otherwise, arrow);
        // No authored slot can refer to this generated region.
        struct ast_node when = {.kind = AST_NODE_WHEN,
                                .when = {.tag = UINT32_MAX,
                                         .cond = expr_clone(condition),
                                         .then = then,
                                         .otherwise = otherwise,
                                         .span = span}};
        PUSH(&face, when);
    } else {
        if (!menu_rows_check(span, children, error))
            return false;
        PUSH(&face, arrow);
    }
    *out = (struct ast_node_list_option){true, face};
    return true;
}
