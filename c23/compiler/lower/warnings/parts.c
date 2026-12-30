// contract/lower/src/warnings/parts.rs
#include "../lower.h"

static const struct slice PROPS_1[] = {TEXT("label"), TEXT("tint"), TEXT("press"), TEXT("disabled"),
                                       TEXT("testId")};
const struct slice_list PROPS = {(void *)PROPS_1, 5, 0};
static const struct slice EMPTY_PROPS_1[] = {TEXT("symbol"), TEXT("title"), TEXT("message")};
static const struct slice_list EMPTY_PROPS = {(void *)EMPTY_PROPS_1, 3, 0};
static const struct slice SUMMARY_PROPS_1[] = {TEXT("label"), TEXT("value"), TEXT("detail"), TEXT("progress"),
                                               TEXT("symbol")};
static const struct slice_list SUMMARY_PROPS = {(void *)SUMMARY_PROPS_1, 5, 0};

struct parts_empty_frame {
    const struct ast_node *node;
    bool in_list;
};
LIST(parts_empty_frame_list, struct parts_empty_frame);

enum parts_in { PARTS_IN_PAGE, PARTS_IN_GROUPED, PARTS_IN_CARD };
struct parts_card_frame {
    const struct ast_node *node;
    enum parts_in at;
};
LIST(parts_card_frame_list, struct parts_card_frame);

// Whether a part's props are exactly `names`, in their order.
static bool parts_props_are(struct syntax_ast_param_list props, struct slice_list names) {
    if (props.count != names.count)
        return false;
    for (uint32_t i = 0; i < props.count; i++)
        if (!slice_equal(props.at[i].name, names.at[i]))
            return false;
    return true;
}

// Whether the file declares the part `name` with exactly these props.
static bool parts_declared(struct ast_component_list components, const char *name, struct slice_list props) {
    EACH (c, components)
        if (slice_is(c->name, name) && parts_props_are(c->props, props))
            return true;
    return false;
}

// Whether a `background-color` attribute, the last one written, is the transparent one.
static bool parts_cardless(struct ast_attr_list attrs) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "background-color"))
            return a->value.kind == EXPR_STR && slice_is(a->value.str.text, "transparent");
    return false;
}

// parts.rs:29-65
struct lower_error_list parts_round_button_label(const struct types_checked *checked) {
    struct ast_component_list components = checked->file->components;
    struct lower_error_list out = {};
    if (!parts_declared(components, "RoundButton", PROPS))
        return out;
    EACH (component, components) {
        struct ast_node_ref_list stack = {};
        EACH_BACK (node, component->view)
            PUSH(&stack, node);
        const struct ast_node **top;
        while ((top = POP(&stack))) {
            const struct ast_node *node = *top;
            if (node->kind == AST_NODE_USE && slice_is(node->use.name, "RoundButton")) {
                const struct ast_attr *label = NULL;
                EACH_BACK (a, node->use.args)
                    if (slice_is(a->name, "label")) {
                        label = a;
                        break;
                    }
                if (label && label->value.kind == EXPR_STR) {
                    struct slice text = slice_trim(label->value.str.text);
                    uint32_t chars = slice_characters(text);
                    if (chars > PARTS_HOLDS)
                        PUSH(&out,
                             {
                                 .id = TEXT("lower-round-button-label"),
                                 .message = format(
                                     "`RoundButton` is the Clock's circle for a word (Start, Stop, Lap): "
                                     "\"{}\" is {} characters and the 80-point circle holds about {}, so it "
                                     "is cut short. A screen's main action of more words is a `button` with "
                                     "`buttonStyle=\"filled\"` (docs/recipes/content-design.md)",
                                     text, chars, PARTS_HOLDS),
                                 .span = label->value.str.span,
                             });
                }
            }
            EACH_BACK (arm, ast_node_child_lists(node))
                EACH_BACK (child, *arm)
                    PUSH(&stack, child);
        }
    }
    return out;
}

// parts.rs:71-100
struct lower_error_list parts_empty_state_in_list(const struct types_checked *checked) {
    struct ast_component_list components = checked->file->components;
    struct lower_error_list out = {};
    if (!parts_declared(components, "EmptyState", EMPTY_PROPS))
        return out;
    EACH (component, components) {
        struct parts_empty_frame_list stack = {};
        EACH_BACK (node, component->view)
            PUSH(&stack, ((struct parts_empty_frame){node, false}));
        const struct parts_empty_frame *top;
        while ((top = POP(&stack))) {
            const struct ast_node *node = top->node;
            bool in_list = top->in_list;
            if (node->kind == AST_NODE_USE && in_list && slice_is(node->use.name, "EmptyState"))
                PUSH(&out, {
                               .id = TEXT("lower-empty-state-in-list"),
                               .message = TEXT(
                                   "`EmptyState` inside a `list` is drawn as one of its rows; it centres in "
                                   "the screen "
                                   "in place of the list: `if items.length == 0 and not pending(items)`, the "
                                   "`EmptyState`, `else` the `list` (pattern list-detail)"),
                               .span = node->use.span,
                           });
            in_list = in_list || (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "list"));
            EACH_BACK (arm, ast_node_child_lists(node))
                EACH_BACK (child, *arm)
                    PUSH(&stack, ((struct parts_empty_frame){child, in_list}));
        }
    }
    return out;
}

// parts.rs:109-166
struct lower_error_list parts_summary_card_in_list(const struct types_checked *checked) {
    struct ast_component_list components = checked->file->components;
    struct lower_error_list out = {};
    if (!parts_declared(components, "SummaryCard", SUMMARY_PROPS))
        return out;
    EACH (component, components) {
        struct parts_card_frame_list stack = {};
        EACH_BACK (node, component->view)
            PUSH(&stack, ((struct parts_card_frame){node, PARTS_IN_PAGE}));
        const struct parts_card_frame *top;
        while ((top = POP(&stack))) {
            const struct ast_node *node = top->node;
            enum parts_in at = top->at;
            if (node->kind == AST_NODE_USE && at == PARTS_IN_CARD && slice_is(node->use.name, "SummaryCard"))
                PUSH(
                    &out,
                    {
                        .id = TEXT("lower-summary-card-in-list"),
                        .message = TEXT(
                            "`SummaryCard` in a grouped list's section is a grey card inside its white cell: "
                            "put it above the `list`, or in a first `section "
                            "background-color=\"transparent\"`, "
                            "which has no card (pattern one-screen)"),
                        .span = node->use.span,
                    });
            if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "list")) {
                struct slice_option style = {};
                struct lower_error error;
                bool grouped =
                    grouped_style(node->element.tag, node->element.attrs, &style, &error) && style.some;
                at = grouped ? PARTS_IN_GROUPED : PARTS_IN_PAGE;
            } else if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "section")
                       && at == PARTS_IN_GROUPED) {
                at = parts_cardless(node->element.attrs) ? PARTS_IN_PAGE : PARTS_IN_CARD;
            }
            EACH_BACK (arm, ast_node_child_lists(node))
                EACH_BACK (child, *arm)
                    PUSH(&stack, ((struct parts_card_frame){child, at}));
        }
    }
    return out;
}
