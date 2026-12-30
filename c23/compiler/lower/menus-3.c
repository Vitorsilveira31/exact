// contract/lower/src/menus.rs
#include "lower.h"

#define SEVERITY TEXT("-exact-severity")
#define RETURN_PRESSES TEXT("-exact-return-presses")

// The last attribute named `name`, as `attrs.iter().rev().find(…)` gives it.
static const struct ast_attr *last_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static bool literal_is(struct slice_option value, const char *text) {
    return value.some && slice_is(value.value, text);
}

// `get_or_insert`: the first span wins.
static void first_span(struct syntax_span_option *option, struct syntax_span span) {
    if (!option->some)
        *option = (struct syntax_span_option){true, span};
}

static bool refuse_confirmation(struct slice id, struct slice how, const struct lower_menus_row *row,
                                struct slice why, struct lower_error *error) {
    return error_err(
        TEXT("lower-alertdialog"),
        format("alertdialog `{}` cannot be presented as a native confirmation: {}. Its rows are "
               "text, one `image` (in a `dialog`), text fields (`input`), actions (a `button` with "
               "`press` and {}) and at most one cancel (a `button` without `press`, with {})",
               id, why, how, how),
        row->span, error);
}

// Whether a button hides the confirmation `id`: `Some(false)` when it names another, `None` when a
// value is not a literal.
static struct bool_option hides_confirmation(struct ast_attr_list attrs, struct slice target,
                                             struct slice action, struct slice id, struct slice hide) {
    if (!menus_has(attrs, target))
        return (struct bool_option){true, false};
    struct slice_option to = menus_literal(attrs, target);
    if (!to.some)
        return (struct bool_option){};
    struct slice_option how = {true, TEXT("toggle")};
    if (menus_has(attrs, action)) {
        how = menus_literal(attrs, action);
        if (!how.some)
            return (struct bool_option){};
    }
    return (struct bool_option){true, slice_equal(to.value, id) && slice_equal(how.value, hide)};
}

// The rows of one arm of a choice, with the arm on the path.
static void rows_arm(struct lower_lowerer *self, struct ast_node_list branch, bool repeats, size_t choice,
                     size_t arm, struct size_size_pair_list *arms, struct lower_menus_row_list *out) {
    struct size_size_pair pair = {choice, arm};
    PUSH(arms, pair);
    lower_lowerer_rows(self, branch, repeats, arms, out);
    POP(arms);
}

// menus.rs:806-1117
bool lower_lowerer_check_menu_shapes(struct lower_lowerer *self, struct slice tag, struct slice_option parent,
                                     struct ast_attr_list attrs, struct ast_node_list children,
                                     struct syntax_span span, bool *out, struct lower_error *error) {
    if (slice_is(tag, "hr") && children.count)
        return error_err(TEXT("lower-void"),
                         TEXT("`hr` is a void element, HTML's separator: it takes no children"),
                         ast_node_span(children.at), error);
    const struct ast_attr *a = last_attr(attrs, RETURN_PRESSES);
    if (a) {
        if (literal_is(menus_literal(attrs, RETURN_PRESSES), "default")) {
            bool header = parent.some && slice_is(parent.value, "header") && menus_has(attrs, TEXT("press"))
                          && !menus_has(attrs, TEXT("popovertarget"))
                          && !menus_has(attrs, TEXT("commandfor"));
            if (!slice_is(tag, "button")
                || (!header
                    && !(self->menu_parent.some && self->menu_parent.value == MENU_ROWS_PARENT_ALERT)))
                return error_err(
                    TEXT("lower-attr-tag"),
                    TEXT("`-exact-return-presses=\"default\"` needs an alert button or a button with "
                         "a `press` handler directly in a route’s `header`. Move the action there or "
                         "remove the attribute"),
                    a->span, error);
            if (self->sites)
                first_span(&self->sites->return_default, a->span);
        } else if (slice_is(tag, "button")) {
            return error_err(TEXT("lower-attr-value"),
                             TEXT("On a button, write `-exact-return-presses=\"default\"` literally. Put "
                                  "\"descendants\" or \"none\" on its container"),
                             a->span, error);
        }
    }
    struct syntax_span_option button_role = {};
    if (!menus_check_button_role(tag, parent, attrs, &button_role, error))
        return false;
    if (button_role.some && self->sites)
        first_span(&self->sites->button_role, button_role.value);
    if (slice_is(tag, "header")) {
        struct lower_menus_row_list rows = {};
        struct size_size_pair_list no_arms = {};
        lower_lowerer_rows(self, children, false, &no_arms, &rows);
        struct lower_menus_row_ref_list defaults = {};
        EACH (row, rows)
            if (literal_is(menus_literal(row->attrs, RETURN_PRESSES), "default"))
                PUSH(&defaults, row);
        if (defaults.count) {
            const struct lower_menus_row *first = defaults.at[0];
            if (!(self->nav_place.kind == NAV_PLACE_IN_ROUTE && self->nav_place.in_route.bar_child)
                || literal_is(menus_literal(attrs, TEXT("appearance")), "none"))
                return error_err(
                    TEXT("lower-attr-tag"),
                    TEXT("`-exact-return-presses=\"default\"` needs a native navigation bar. Put the "
                         "header first in a keyed route with `navigationBar=\"auto\"` and remove "
                         "`appearance=\"none\"`"),
                    first->span, error);
            bool repeats = false;
            EACH (d, defaults)
                repeats |= (*d)->repeats;
            if (repeats || menus_most(defaults, 0) > 1)
                return error_err(
                    TEXT("lower-attr-value"),
                    TEXT("Only one visible header button can take `-exact-return-presses=\"default\"`. "
                         "Remove it from the other buttons and keep it outside repeated rows"),
                    first->span, error);
        }
    }
    bool dialog = slice_is(tag, "dialog");
    bool confirmation = literal_is(menus_literal(attrs, TEXT("role")), "alertdialog")
                        && (dialog || menus_has(attrs, TEXT("popover")));
    const struct ast_attr *severity = last_attr(attrs, SEVERITY);
    if (severity) {
        if (!confirmation)
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT("`-exact-severity` needs a `dialog` with `role=\"alertdialog\"`. Write it there "
                     "or remove it"),
                severity->span, error);
        if (!literal_is(menus_literal(attrs, SEVERITY), "critical"))
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("Write `-exact-severity=\"critical\"`, or leave it out for an ordinary alert. For "
                     "a severity that changes, use two dialogs"),
                severity->span, error);
        if (self->sites)
            first_span(&self->sites->severity, severity->span);
    }
    if (!confirmation) {
        *out = false;
        return true;
    }
    struct lower_menus_row_list rows = {};
    struct size_size_pair_list no_arms = {};
    lower_lowerer_rows(self, children, false, &no_arms, &rows);
    bool alert = menus_alert_shaped(rows);
    for (uint32_t i = 0; i < rows.count; i++) {
        const struct lower_menus_row *row = &rows.at[i];
        if (!lower_menus_row_checkbox(row))
            continue;
        bool earlier_control = false;
        for (uint32_t j = 0; j < i && !earlier_control; j++)
            earlier_control = lower_menus_row_checkbox(&rows.at[j]) || slice_is(rows.at[j].tag, "button");
        bool closedby_closerequest = literal_is(menus_literal(attrs, TEXT("closedby")), "closerequest");
        if (row->repeats || row->arms.count || earlier_control || !alert || !dialog
            || menus_has(attrs, TEXT("popover"))
            || (menus_has(attrs, TEXT("closedby")) && !closedby_closerequest))
            return error_err(
                TEXT("lower-alertdialog"),
                TEXT("An alert takes one direct checkbox before its buttons, outside `if`, `match` "
                     "and `for`. Include a Cancel button and at most two actions. For other layouts "
                     "use a plain `dialog`."),
                row->span, error);
        bool input_switch = false;
        EACH (word, row->positional)
            input_switch |= controls_is_input_switch(row->tag, word);
        struct slice_option label = menus_literal(row->attrs, TEXT("aria-label"));
        if (!menus_has(row->attrs, TEXT("aria-label")) || (label.some && slice_trim(label.value).length == 0)
            || !menus_has(row->attrs, TEXT("checked")) || !menus_has(row->attrs, TEXT("change"))
            || input_switch || literal_is(menus_literal(row->attrs, TEXT("role")), "switch"))
            return error_err(
                TEXT("lower-alertdialog"),
                TEXT("Use a labelled, bound checkbox without `switch`, as in `input type=\"checkbox\" "
                     "bind=suppress aria-label=\"Do not ask again\"`."),
                row->span, error);
        if (self->sites)
            syntax_span_set_add(&self->sites->alert_checkboxes, row->span);
    }
    struct lower_menus_row_ref_list icons = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        const struct lower_menus_row *row = &rows.at[i];
        if (!slice_is(row->tag, "image") || !(alert && dialog))
            continue;
        bool clash = false;
        EACH (earlier, icons)
            clash |= !lower_menus_row_exclusive(*earlier, row);
        if (row->repeats || clash)
            return error_err(
                TEXT("lower-alertdialog"),
                TEXT("An alert has room for one `image`, outside `for`. Remove this one, or use a "
                     "plain `dialog`."),
                row->span, error);
        PUSH(&icons, row);
        if (self->sites)
            first_span(&self->sites->alert_icon, row->span);
    }
    struct lower_menus_row_ref_list defaults = {};
    EACH (row, rows) {
        if (!literal_is(menus_literal(row->attrs, RETURN_PRESSES), "default"))
            continue;
        if (!alert
            || (menus_has(attrs, TEXT("closedby"))
                && !literal_is(menus_literal(attrs, TEXT("closedby")), "closerequest")))
            return error_err(
                TEXT("lower-alertdialog"),
                TEXT("An action sheet cannot take `-exact-return-presses=\"default\"`. Remove it or "
                     "use an alert with text, one cancel and at most three buttons"),
                row->span, error);
        EACH (earlier, defaults)
            if (!lower_menus_row_exclusive(*earlier, row))
                return error_err(
                    TEXT("lower-alertdialog"),
                    TEXT("Only one visible alert button can take `-exact-return-presses=\"default\"`. "
                         "Remove it from the other button"),
                    row->span, error);
        PUSH(&defaults, row);
    }
    // A prompt asks one thing, whatever its `id`:
    // fields on arms of one `if` or `match` never show together.
    struct lower_menus_row_ref_list fields = {};
    EACH (row, rows)
        if (menus_text_field(row))
            PUSH(&fields, row);
    EACH (field, fields)
        if ((*field)->repeats)
            return error_err(
                TEXT("lower-alertdialog"),
                TEXT("alertdialog has a text field inside `for`, which can repeat, and a prompt has one"),
                (*field)->span, error);
    if (menus_most(fields, 0) > 1) {
        const struct lower_menus_row *second = fields.at[1];
        for (uint32_t i = 0; i < fields.count; i++) {
            bool clash = false;
            for (uint32_t j = 0; j < i && !clash; j++)
                clash = !lower_menus_row_exclusive(fields.at[j], fields.at[i]);
            if (clash) {
                second = fields.at[i];
                break;
            }
        }
        return error_err(
            TEXT("lower-alertdialog"),
            TEXT("alertdialog has a second text field; a prompt asks one thing (one `input`, or one on "
                 "each arm of an `if` or `match`)"),
            second->span, error);
    }
    struct slice_option id_literal = menus_literal(attrs, TEXT("id"));
    if (!id_literal.some) {
        *out = alert;
        return true;
    }
    struct slice id = id_literal.value;
    // An unwritten `closedby` is implied (`implied_closedby`); one written
    // otherwise asks for what the native confirmation of this shape
    // cannot do (LLP 1115.000 D13.4). An alert has no outside and always
    // has its cancel: `closerequest`, or `any` for the platform's
    // dismissible form. A chooser is dismissed by a tap outside: `any`.
    const struct ast_attr *closedby = last_attr(attrs, TEXT("closedby"));
    if (dialog && closedby && closedby->value.kind == EXPR_STR) {
        struct slice value = closedby->value.str.text;
        bool refused = true;
        struct slice why = {};
        if (slice_is(value, "any") || (alert && slice_is(value, "closerequest")))
            refused = false;
        else if (alert && slice_is(value, "none"))
            why = TEXT(
                "an alert always has its cancel, which Escape and Back press, so it is "
                "`closedby=\"closerequest\"` (leave it unwritten: a tap outside does nothing), or "
                "`closedby=\"any\"` for the platform's dismissible form, an action sheet or a light-dismiss "
                "dialog");
        else if (alert)
            why = TEXT(
                "an alert's is `closerequest` (leave it unwritten: Escape and Back cancel it, a tap outside "
                "does nothing) or `any`, the platform's dismissible form");
        else
            why = TEXT(
                "with no explanatory text, no cancel, more than three buttons or a button under `for` it is "
                "the platform's chooser (an action sheet, a menu), which a tap outside dismisses, so it is "
                "`closedby=\"any\"` (leave it unwritten)");
        if (refused)
            return error_err(TEXT("lower-alertdialog"),
                             format("alertdialog `{}` cannot take `closedby=\"{}\"`: {}", id, value, why),
                             span, error);
    }
    // How it hides this one: the popover's `popovertarget` with
    // `popovertargetaction="hide"`, the dialog's `commandfor` with
    // `command="close"`. `None` when a value is not a literal.
    struct slice target = dialog ? TEXT("commandfor") : TEXT("popovertarget");
    struct slice action = dialog ? TEXT("command") : TEXT("popovertargetaction");
    struct slice hide = dialog ? TEXT("close") : TEXT("hide");
    struct slice how = format("`{}=\"{}\" {}=\"{}\"`", target, id, action, hide);
    uint32_t actions = 0;
    struct lower_menus_row_ref_list cancels = {};
    EACH (row, rows) {
        if (slice_is(row->tag, "text"))
            continue;
        if (slice_is(row->tag, "image") && alert && dialog)
            continue;
        // A prompt (a rename's): the alert with a text field, whose
        // edits are the field's `input` as typing in place is.
        if (slice_is(row->tag, "input") && (menus_text_field(row) || lower_menus_row_checkbox(row)))
            continue;
        // The hosts present buttons only; a `link` is refused as
        // any other element row is.
        if (slice_is(row->tag, "button") && menus_has(row->attrs, TEXT("press"))) {
            struct bool_option hides_it = hides_confirmation(row->attrs, target, action, id, hide);
            if (hides_it.some && !hides_it.value)
                return refuse_confirmation(
                    id, how, row, format("this action's `press` does not also hide it ({})", how), error);
            actions++;
            continue;
        }
        if (slice_is(row->tag, "button")) {
            struct bool_option hides_it = hides_confirmation(row->attrs, target, action, id, hide);
            if (hides_it.some && !hides_it.value)
                return refuse_confirmation(id, how, row,
                                           TEXT("this `button` has no `press` and does not hide it, so it is "
                                                "neither an action nor the cancel"),
                                           error);
            if (row->repeats)
                return refuse_confirmation(
                    id, how, row, TEXT("a cancel inside `for` can repeat, and there is at most one"), error);
            PUSH(&cancels, row);
            continue;
        }
        // A modal laid out as a column of rows is a sheet.
        return refuse_confirmation(
            id, how, row,
            format(
                "a `{}` row is not text, an action or the cancel; a modal you lay out yourself is a sheet, a "
                "route with `navigationPresentation=\"modal\"` (docs/recipes/navigation-stack.md)",
                row->tag),
            error);
    }
    for (uint32_t i = 0; i < cancels.count; i++)
        for (uint32_t j = 0; j < i; j++)
            if (!lower_menus_row_exclusive(cancels.at[j], cancels.at[i]))
                return refuse_confirmation(id, how, cancels.at[i],
                                           TEXT("a second cancel; there is at most one"), error);
    if (fields.count && !alert)
        return refuse_confirmation(
            id, how, fields.at[0],
            TEXT("a text field belongs to the alert's shape, a prompt: with it one cancel and "
                 "at most three buttons in all, none under `for`"),
            error);
    // A chooser with nothing to choose is no presentation, and a
    // prompt's answer goes to an action; an alert's one button (text
    // and its cancel) is the platform's own.
    if (actions == 0 && (!alert || fields.count))
        return error_err(
            TEXT("lower-alertdialog"),
            format("alertdialog `{}` has no action: give it a `button` with `press` and {}, or make it "
                   "an alert that tells, with explanatory `text` and its one closing `button`",
                   id, how),
            span, error);
    *out = alert;
    return true;
}

// menus.rs:1121-1183
void lower_lowerer_rows(struct lower_lowerer *self, struct ast_node_list nodes, bool repeats,
                        struct size_size_pair_list *arms, struct lower_menus_row_list *out) {
    EACH (node, nodes) {
        size_t choice = (size_t)node;
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice_ast_attr_list_pair_option classes = {};
            struct lower_error ignored = {};
            struct ast_attr_list all = {};
            if (lower_lowerer_class_rows(self, node->element.attrs, &classes, &ignored) && classes.some)
                all = classes.value.second;
            EXTEND(&all, ast_attr_list_clone(node->element.attrs));
            struct lower_menus_row row = {
                .tag = node->element.tag,
                .positional = node->element.positional,
                .attrs = all,
                .span = node->element.span,
                .repeats = repeats,
                .arms = size_size_pair_list_clone(*arms),
            };
            PUSH(out, row);
            continue;
        }
        case AST_NODE_WHEN:
            rows_arm(self, node->when.then, repeats, choice, 0, arms, out);
            rows_arm(self, node->when.otherwise, repeats, choice, 1, arms, out);
            break;
        case AST_NODE_MATCH:
            rows_arm(self, node->match.some.second, repeats, choice, 0, arms, out);
            rows_arm(self, node->match.none, repeats, choice, 1, arms, out);
            break;
        case AST_NODE_MATCH_ARMS:
            for (size_t i = 0; i < node->match_arms.arms.count; i++)
                rows_arm(self, node->match_arms.arms.at[i].body, repeats, choice, i, arms, out);
            break;
        case AST_NODE_LET:
            lower_lowerer_rows(self, node->let.body, repeats, arms, out);
            break;
        case AST_NODE_WITH_STYLE:
            lower_lowerer_rows(self, node->with_style.body, repeats, arms, out);
            break;
        case AST_NODE_SECTION:
            lower_lowerer_rows(self, node->section.body, repeats, arms, out);
            break;
        case AST_NODE_EACH:
            lower_lowerer_rows(self, node->each.body, true, arms, out);
            break;
        // A component's use is inlined before lowering; a slot's
        // fill is its caller's to check.
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}
