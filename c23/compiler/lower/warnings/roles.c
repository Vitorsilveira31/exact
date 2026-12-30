// contract/lower/src/warnings/roles.rs
#include "../lower.h"

static bool roles_may_hold_row(struct ast_node_list nodes);
static struct syntax_span_option roles_inner_button(struct ast_node_list nodes);
static struct lower_error_option roles_nested_button(struct ast_node_list children);

// roles.rs:12-32
void roles_elements(struct ast_node_list nodes,
                    void (*visit)(void *context, struct ast_attr_list, struct ast_node_list,
                                  struct syntax_span),
                    void *context) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            visit(context, node->element.attrs, node->element.children, node->element.span);
            roles_elements(node->element.children, visit, context);
        } else if (node->kind != AST_NODE_USE && node->kind != AST_NODE_CHILDREN) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                roles_elements(*list, visit, context);
        }
    }
}

static void roles_controlled_visit(void *context, struct ast_attr_list attrs, struct ast_node_list children,
                                   struct syntax_span span) {
    (void)children;
    struct controlled *out = context;
    const struct ast_attr *value = nullptr;
    EACH_BACK (attr, attrs)
        if (slice_is(attr->name, "aria-controls")) {
            value = attr;
            break;
        }
    if (!value)
        return;
    struct slice_list ids = {};
    warnings_roles_results(&value->value, &ids);
    EACH (id, ids)
        syntax_span_slice_pair_set_add(&out->ids, (struct syntax_span_slice_pair){span, *id});
    if (value->value.kind != EXPR_STR) {
        struct syntax_span_expr_pair pair = {span, roles_unplaced(&value->value)};
        PUSH(&out->exprs, pair);
    }
}

// roles.rs:44-61
struct controlled roles_controlled(struct ast_node_list view) {
    struct controlled out = {};
    roles_elements(view, roles_controlled_visit, &out);
    return out;
}

// roles.rs:66-81
void warnings_roles_results(const struct expr *value, struct slice_list *out) {
    if (value->kind == EXPR_TERNARY) {
        warnings_roles_results(value->ternary.yes, out);
        warnings_roles_results(value->ternary.no, out);
    } else if (value->kind == EXPR_MATCH) {
        warnings_roles_results(value->match.some, out);
        warnings_roles_results(value->match.none, out);
    } else if (value->kind == EXPR_LET) {
        warnings_roles_results(value->let.body, out);
    } else if (value->kind == EXPR_STR) {
        EXTEND(out, slice_split_ascii_whitespace(value->str.text));
    }
}

static void roles_clear_span(void *context, struct syntax_span *span) {
    (void)context;
    *span = (struct syntax_span){};
}

// roles.rs:84-88
struct expr roles_unplaced(const struct expr *value) {
    struct expr copy = expr_clone(value);
    expr_visit_spans(&copy, roles_clear_span, nullptr);
    return copy;
}

// roles.rs:94-102
bool roles_keyed(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            if (warnings_has(node->element.attrs, TEXT("keydown"))
                || warnings_has(node->element.attrs, TEXT("keycapture"))
                || roles_keyed(node->element.children))
                return true;
        } else if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN) {
            return true;
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                if (roles_keyed(*list))
                    return true;
        }
    }
    return false;
}

// roles.rs:108-121
bool roles_unkeyed(struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span,
                   const struct controlled *controlled) {
    const struct ast_attr *id = nullptr;
    EACH_BACK (attr, attrs)
        if (slice_is(attr->name, "id")) {
            id = attr;
            break;
        }
    bool named = false;
    if (id && id->value.kind == EXPR_STR) {
        EACH (item, controlled->ids)
            if (!syntax_span_equal(item->first, span) && slice_equal(item->second, id->value.str.text)) {
                named = true;
                break;
            }
    } else if (id) {
        struct expr written_id = roles_unplaced(&id->value);
        EACH (item, controlled->exprs)
            if (!syntax_span_equal(item->first, span) && expr_equal(&item->second, &written_id)) {
                named = true;
                break;
            }
    }
    return !(named || warnings_has(attrs, TEXT("keydown")) || warnings_has(attrs, TEXT("keycapture"))
             || roles_keyed(children));
}

// roles.rs:124-140
// Whether an element under `nodes` is, or may be, a row of a grid.
static bool roles_may_hold_row(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct ast_attr_list attrs = node->element.attrs;
            struct slice_option written = warnings_literal(attrs, TEXT("role"));
            struct slice_option applied =
                written.some ? roles_applied(written.value) : (struct slice_option){};
            if (slice_is(node->element.tag, "tr") || warnings_computed(attrs, TEXT("role"))
                || (applied.some && slice_is(applied.value, "row"))
                || roles_may_hold_row(node->element.children))
                return true;
        } else if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN) {
            return true;
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                if (roles_may_hold_row(*list))
                    return true;
        }
    }
    return false;
}

static bool roles_has_keys(struct slice role) {
    EACH (row, ROLE_KEYS)
        if (slice_equal(row->role, role))
            return true;
    return false;
}

// roles.rs:146-195
struct lower_error_option roles_keys(struct ast_attr_list attrs, struct ast_node_list children,
                                     struct syntax_span span, const struct controlled *controlled) {
    struct slice_option written = warnings_literal(attrs, TEXT("role"));
    if (!written.some)
        return (struct lower_error_option){};
    struct slice_option applied = roles_applied(written.value);
    if (!applied.some)
        return (struct lower_error_option){};
    struct slice role = applied.value;
    bool supplied = roles_has_keys(written.value);
    bool composite = slice_in(role, "radiogroup", "tablist", "menu", "listbox", "tree", "treegrid", "grid",
                              "toolbar", "menubar");
    if (!composite || (supplied && (!slice_is(role, "grid") || roles_may_hold_row(children)))
        || (slice_is(role, "toolbar") && warnings_has(attrs, TEXT("toolbarPlacement")))
        || !roles_unkeyed(attrs, children, span, controlled))
        return (struct lower_error_option){};
    struct slice message;
    if (supplied) {
        message =
            TEXT("this `role=\"grid\"` holds no `role=\"row\"`, so the arrows do nothing. Put each line of "
                 "cells in a "
                 "`row role=\"row\"`, and give a cell the role `gridcell`, `columnheader` or `rowheader`");
    } else {
        struct slice exactly =
            roles_has_keys(role)
                ? format("; or write `role=\"{}\"`, in lower case and alone, for the keys Exact supplies",
                         role)
                : TEXT(".");
        message = format(
            "Exact supplies no keys for `role=\"{}\"`: the arrows do nothing. Give the group one Tab stop "
            "(a `tabindex=0` that follows the active member, or `aria-activedescendant` on the group) and "
            "write the keys in a `keydown` action{}",
            written.value, exactly);
    }
    return (struct lower_error_option){true, {TEXT("lower-role-keys"), message, span}};
}

struct roles_unsupplied_context {
    struct controlled controlled;
    struct slice host_word;
    struct slice host_name;
    struct syntax_span_set seen;
    struct lower_error_list out;
};

static void roles_unsupplied_visit(void *context, struct ast_attr_list attrs, struct ast_node_list children,
                                   struct syntax_span span) {
    struct roles_unsupplied_context *cx = context;
    struct slice_option written = warnings_literal(attrs, TEXT("role"));
    if (!written.some || !slice_in(written.value, "toolbar", "grid"))
        return;
    struct slice role = written.value;
    if ((slice_is(role, "toolbar") && warnings_has(attrs, TEXT("toolbarPlacement")))
        || !roles_unkeyed(attrs, children, span, &cx->controlled) || !syntax_span_set_add(&cx->seen, span))
        return;
    struct lower_error error = {
        TEXT("lower-role-keys"),
        format("Only the web and macOS give `role=\"{}\"` one Tab stop and arrow keys. On {}, write the keys "
               "in a "
               "`keydown` action, or write `role=(page.platform == \"{}\" ? \"group\" : \"{}\")` to leave "
               "each control "
               "to the Tab order",
               role, cx->host_name, cx->host_word, role),
        span,
    };
    PUSH(&cx->out, error);
}

// roles.rs:199-227
// A toolbar or a grid without keys of its own, for a target that supplies none. UIKit
// refuses both roles itself.
struct lower_error_list roles_unsupplied(struct ast_node_list view, struct slice_option target) {
    struct lower_error_list out = {};
    if (!target.some || slice_in(target.value, "web", "macos", "ios"))
        return out;
    struct roles_unsupplied_context cx = {
        .controlled = roles_controlled(view),
        .host_word = target.value,
        .host_name = control_roles_host_name(target.value),
    };
    roles_elements(view, roles_unsupplied_visit, &cx);
    return cx.out;
}

// roles.rs:230-232
struct lower_error_option roles_button(struct slice tag, struct ast_node_list children) {
    if (!slice_is(tag, "button"))
        return (struct lower_error_option){};
    return roles_nested_button(children);
}

// roles.rs:236-249
// The first `button` among `nodes` or under them, through `if`, `for` and `match`: its span.
static struct syntax_span_option roles_inner_button(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            if (slice_is(node->element.tag, "button"))
                return (struct syntax_span_option){true, node->element.span};
            struct syntax_span_option found = roles_inner_button(node->element.children);
            if (found.some)
                return found;
        } else if (node->kind != AST_NODE_USE && node->kind != AST_NODE_CHILDREN) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists) {
                struct syntax_span_option found = roles_inner_button(*list);
                if (found.some)
                    return found;
            }
        }
    }
    return (struct syntax_span_option){};
}

// roles.rs:256-262
// `lower-nested-button`: a `button` inside a `button`, at the inner one. HTML allows no
// interactive content in a button (HTML § 4.10.6). Every host gives a press to the innermost
// button alone, but the outer button's accessible name takes in the inner one's words: the web
// reads a row labelled "Note" with a nested "Listen" button as "Note Listen".
static struct lower_error_option roles_nested_button(struct ast_node_list children) {
    struct syntax_span_option span = roles_inner_button(children);
    if (!span.some)
        return (struct lower_error_option){};
    return (struct lower_error_option){
        true,
        {TEXT("lower-nested-button"),
         TEXT("this `button` is inside another `button`. A press on it is its own (the outer one does not "
              "hear it, on "
              "every host), but the outer button's accessible name reads this one's words with its own, and "
              "HTML allows "
              "no button in a button. Put the two side by side: a `row` holding the outer's content as one "
              "`button` "
              "(`flex=1`) and this one after it, as a table cell holds its accessory button"),
         span.value},
    };
}

// roles.rs:271-287
struct lower_error_option roles_dialog_role(struct slice tag, struct ast_attr_list attrs,
                                            struct syntax_span span) {
    if (slice_is(tag, "dialog") || warnings_computed(attrs, TEXT("role"))
        || warnings_has(attrs, TEXT("popover")) || warnings_has(attrs, TEXT("navigationPresentation")))
        return (struct lower_error_option){};
    struct slice_option written = warnings_literal(attrs, TEXT("role"));
    if (!written.some || !slice_in(written.value, "dialog", "alertdialog"))
        return (struct lower_error_option){};
    struct slice role = written.value;
    return (struct lower_error_option){
        true,
        {TEXT("lower-dialog-role"),
         format("`role=\"{}\"` on a `{}` names a dialog without making one: the box is drawn as written, "
                "with no "
                "Escape, no focus kept inside it (Tab reaches the page behind) and no iOS sheet. A modal you "
                "lay out (a "
                "form, an editor) is a sheet, a route with `navigationPresentation=\"modal\"`: UIKit's sheet "
                "on iOS, "
                "closed by Escape on the web, the page under it inert. A confirmation of text and buttons is "
                "`dialog "
                "role=\"alertdialog\"`, opened with `showModal(id)` (docs/recipes/navigation-stack.md)",
                role, tag),
         span},
    };
}

// roles.rs:298-310
struct lower_error_option roles_level_without_heading(struct slice tag, struct ast_attr_list attrs) {
    const struct ast_attr *level = nullptr;
    EACH (attr, attrs)
        if (slice_is(attr->name, "aria-level")) {
            level = attr;
            break;
        }
    if (!level || warnings_has(attrs, TEXT("role")))
        return (struct lower_error_option){};
    return (struct lower_error_option){
        true,
        {TEXT("lower-level-without-heading"),
         format(
             "`aria-level` on a `{}` with no `role=\"heading\"` does not make a heading: a screen reader is "
             "not told "
             "it is one on any platform, it gets no heading style, and the iOS navigation bar does not take "
             "it for "
             "the screen's title. Write the role beside it: `text \"Results\" role=\"heading\" aria-level=2`",
             tag),
         level->span},
    };
}
