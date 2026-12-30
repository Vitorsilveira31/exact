// contract/lower/src/alert_parts.rs
#include "lower.h"

LIST(alert_parts_part_list, enum alert_parts_part);

static bool alert_parts_places_itself(struct slice name);
static bool lower_lowerer_lays_out(struct lower_lowerer *self, struct ast_attr_list attrs,
                                   bool (*layout)(struct slice));

// alert_parts.rs:23-32
bool alert_parts_lays_out_children(struct slice name) {
    bool prefixed = slice_starts(name, TEXT("align-")) || slice_starts(name, TEXT("justify-"))
                    || slice_starts(name, TEXT("place-"));
    return slice_in(name, "display", "gap", "row-gap", "column-gap", "flex-direction", "flex-wrap",
                    "flex-flow")
           || slice_starts(name, TEXT("grid")) || (prefixed && !slice_ends(name, TEXT("-self")));
}

// alert_parts.rs:37-56
// Whether `name` places or sizes a box in its parent: written on a row, the row would land in a
// box that does not read it the same way (a percentage, an offset or a flex item's size is its
// containing box's).
static bool alert_parts_places_itself(struct slice name) {
    return slice_in(name, "position", "top", "right", "bottom", "left", "width", "height", "inline-size",
                    "block-size", "aspect-ratio", "order", "flex")
           || slice_starts(name, TEXT("inset")) || slice_starts(name, TEXT("margin"))
           || slice_starts(name, TEXT("min-")) || slice_starts(name, TEXT("max-"))
           || slice_starts(name, TEXT("flex-")) || slice_starts(name, TEXT("grid-"))
           || slice_ends(name, TEXT("-self"));
}

// alert_parts.rs:60-69
bool alert_parts_check_authored(struct ast_attr_list attrs, struct lower_error *error) {
    for (uint32_t i = 0; i < attrs.count; i++) {
        const struct ast_attr *a = &attrs.at[i];
        if (slice_is(a->name, "alertPart") && a->written)
            return error_err(
                TEXT("lower-alert-part"),
                TEXT("`alertPart` is the compiler's: it groups an alert's title, message and buttons "
                     "itself. Write the alert's texts and buttons as the dialog's rows"),
                a->span, error);
    }
    return true;
}

// alert_parts.rs:92-95 (`words`): the text of a literal that has a word in it.
static struct slice_option alert_parts_words(const struct expr *v) {
    if (v->kind == EXPR_STR && slice_trim(v->str.text).length)
        return (struct slice_option){true, v->str.text};
    return (struct slice_option){};
}

// alert_parts.rs:131-138 (`group`): a group element with the children and attributes the compiler writes.
static struct ast_node alert_parts_group(struct slice tag, struct ast_attr_list attrs,
                                         struct ast_node_list children, struct syntax_span span,
                                         uint32_t instance) {
    return (struct ast_node){
        .kind = AST_NODE_ELEMENT,
        .element = {.tag = tag, .attrs = attrs, .children = children, .span = span, .instance = instance}};
}

// alert_parts.rs:124-130 (`of`): the rows of one part, in order.
static struct ast_node_list alert_parts_of(struct ast_node_list rows, struct alert_parts_part_list parts,
                                           enum alert_parts_part part) {
    struct ast_node_list out = {};
    for (uint32_t i = 0; i < rows.count; i++)
        if (parts.at[i] == part)
            PUSH(&out, ast_node_clone(&rows.at[i]));
    return out;
}

// alert_parts.rs:80-169
struct ast_node_list_option lower_lowerer_alert_parts(struct lower_lowerer *self, struct slice tag,
                                                      struct ast_attr_list attrs,
                                                      struct ast_node_list children, bool alert,
                                                      struct syntax_span span, uint32_t instance) {
    if (!slice_is(tag, "dialog") || !alert
        || lower_lowerer_lays_out(self, attrs, alert_parts_lays_out_children))
        return (struct ast_node_list_option){};
    const struct ast_node *title = nullptr;
    struct slice name = {};
    struct ast_node_list rows = {};
    const struct ast_attr *label = nullptr;
    for (uint32_t i = attrs.count; i-- > 0;) {
        if (slice_is(attrs.at[i].name, "aria-label")) {
            label = &attrs.at[i];
            break;
        }
    }
    if (label) {
        struct slice_option text = alert_parts_words(&label->value);
        if (!text.some)
            return (struct ast_node_list_option){};
        name = text.value;
        rows = children;
    } else {
        if (!children.count)
            return (struct ast_node_list_option){};
        const struct ast_node *first = &children.at[0];
        if (first->kind != AST_NODE_ELEMENT || !slice_is(first->element.tag, "text")
            || first->element.children.count
            || lower_lowerer_lays_out(self, first->element.attrs, alert_parts_places_itself))
            return (struct ast_node_list_option){};
        if (first->element.positional.count != 1)
            return (struct ast_node_list_option){};
        struct slice_option text = alert_parts_words(&first->element.positional.at[0]);
        if (!text.some)
            return (struct ast_node_list_option){};
        title = first;
        name = text.value;
        rows = SUBLIST(children, 1, children.count);
    }
    struct alert_parts_part_list parts = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        struct alert_parts_part_option part = lower_lowerer_part(self, &rows.at[i]);
        if (!part.some)
            return (struct ast_node_list_option){};
        PUSH(&parts, part.value);
    }
    for (uint32_t i = 1; i < parts.count; i++)
        if (parts.at[i] < parts.at[i - 1])
            return (struct ast_node_list_option){};

    struct ast_node_list out = {};
    if (title) {
        struct ast_node heading = ast_node_clone(title);
        if (heading.kind == AST_NODE_ELEMENT)
            PUSH(&heading.element.attrs,
                 alert_parts_implied(TEXT("alertPart"), TEXT("title"), heading.element.span));
        PUSH(&out, heading);
    }
    // A group named by the title, so a page rendered ahead names it before its runtime loads
    struct ast_node_list message = alert_parts_of(rows, parts, ALERT_PARTS_PART_MESSAGE);
    if (message.count) {
        struct ast_attr_list group_attrs = {};
        PUSH(&group_attrs, alert_parts_implied(TEXT("alertPart"), TEXT("message"), span));
        PUSH(&group_attrs, alert_parts_implied(TEXT("role"), TEXT("group"), span));
        PUSH(&group_attrs, alert_parts_implied(TEXT("aria-label"), name, span));
        PUSH(&out, alert_parts_group(TEXT("column"), group_attrs, message, span, instance));
    }
    struct ast_node_list inputs = alert_parts_of(rows, parts, ALERT_PARTS_PART_INPUT);
    EXTEND(&out, inputs);
    struct ast_attr_list actions_attrs = {};
    PUSH(&actions_attrs, alert_parts_implied(TEXT("alertPart"), TEXT("actions"), span));
    struct ast_node_list actions = alert_parts_of(rows, parts, ALERT_PARTS_PART_ACTIONS);
    PUSH(&out, alert_parts_group(TEXT("row"), actions_attrs, actions, span, instance));
    return (struct ast_node_list_option){true, out};
}

// alert_parts.rs:173-197
struct alert_parts_part_option lower_lowerer_part(struct lower_lowerer *self, const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        if (lower_lowerer_lays_out(self, node->element.attrs, alert_parts_places_itself))
            return (struct alert_parts_part_option){};
        if (slice_is(node->element.tag, "text"))
            return (struct alert_parts_part_option){true, ALERT_PARTS_PART_MESSAGE};
        if (slice_is(node->element.tag, "input"))
            return (struct alert_parts_part_option){true, ALERT_PARTS_PART_INPUT};
        if (slice_is(node->element.tag, "button"))
            return (struct alert_parts_part_option){true, ALERT_PARTS_PART_ACTIONS};
        return (struct alert_parts_part_option){};
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return (struct alert_parts_part_option){};
    default: {
        // Every row of the node's children, in order, must be of one part.
        struct ast_node_list_list lists = ast_node_child_lists(node);
        bool started = false;
        enum alert_parts_part first = ALERT_PARTS_PART_MESSAGE;
        for (uint32_t i = 0; i < lists.count; i++) {
            for (uint32_t j = 0; j < lists.at[i].count; j++) {
                struct alert_parts_part_option part = lower_lowerer_part(self, &lists.at[i].at[j]);
                if (!part.some)
                    return (struct alert_parts_part_option){};
                if (!started) {
                    first = part.value;
                    started = true;
                } else if (part.value != first) {
                    return (struct alert_parts_part_option){};
                }
            }
        }
        if (!started)
            return (struct alert_parts_part_option){};
        return (struct alert_parts_part_option){true, first};
    }
    }
}

// alert_parts.rs:200-211
// Whether `attrs`, or a class they name, write a property `layout` picks.
static bool lower_lowerer_lays_out(struct lower_lowerer *self, struct ast_attr_list attrs,
                                   bool (*layout)(struct slice)) {
    struct slice_ast_attr_list_pair_option found = {};
    struct lower_error error = {};
    struct ast_attr_list class_rows = {};
    if (lower_lowerer_class_rows(self, attrs, &found, &error) && found.some)
        class_rows = found.value.second;
    for (uint32_t i = 0; i < attrs.count; i++)
        if (attrs.at[i].written && layout(attrs.at[i].name))
            return true;
    for (uint32_t i = 0; i < class_rows.count; i++)
        if (layout(class_rows.at[i].name))
            return true;
    return false;
}

// alert_parts.rs:215-222
struct ast_attr alert_parts_implied(struct slice name, struct slice value, struct syntax_span span) {
    return (struct ast_attr){
        .name = name, .value = {.kind = EXPR_STR, .str = {value, span}}, .span = span, .written = IMPLIED};
}
