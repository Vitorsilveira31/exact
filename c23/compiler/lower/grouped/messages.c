// contract/lower/src/grouped/messages.rs
#include "../lower.h"

#define HEADER_STAYS                                                                                         \
    TEXT("; one that comes and goes means two `section`s under the condition, where a field in the rows "    \
         "loses its focus as they change")

static struct size_option messages_texts_chosen(const struct ast_node *node);
static bool messages_pictured(const struct ast_node *line);

// messages.rs:10-34
struct slice messages_stray_message(const struct stray *stray) {
    const char *place = slice_is(stray->tag, "header") ? "first" : "last";
    if (!stray->flow.some)
        return format(
            "move `{}` to the section's {} line: a section's `header` comes first and its `footer` last",
            stray->tag, place);
    if (slice_is(stray->flow.value, "for"))
        return format("move `{}` to the section's {} line, outside `for`: a section has one `{}`", stray->tag,
                      place, stray->tag);
    if (slice_in(stray->flow.value, "if", "match") && slice_is(stray->tag, "footer"))
        return format(
            "move `footer` to the section's last line and put the `{}` inside it, around its `text`: "
            "without a text the section has no footer and no space for one, and its rows stay as they are",
            stray->flow.value);
    return format("move `{}` to the section's {} line, outside `{}`: a {} that changes is "
                  "`text (cond ? \"A\" : \"B\")` in it{}",
                  stray->tag, place, stray->flow.value, stray->tag,
                  slice_is(stray->tag, "header") ? HEADER_STAYS : TEXT(""));
}

// messages.rs:40-59
struct slice messages_differs(struct slice tag, struct slice arm, const struct ast_attr *attr, enum how how) {
    struct slice name = attr->name;
    struct slice what = {};
    switch (how) {
    case HOW_ALONE:
        what = format("`{}` is on this `{}`, but not on every `{}` in the `{}`", name, arm, arm, tag);
        break;
    case HOW_VALUE:
        what = format("`{}` has another value on this `{}` than on the one before it in the `{}`", name, arm,
                      tag);
        break;
    case HOW_COMPUTED:
        what = format("`{}` is computed on this `{}`, one of several in the `{}`", name, arm, tag);
        break;
    case HOW_ORDER:
        what = format("`{}` is in another place on this `{}` than on the one before it in the `{}`", name,
                      arm, tag);
        break;
    }
    return format(
        "{}. A section's `{}` is one label, so the texts that a condition chooses take the same attributes, "
        "with the same literal values in the same order; only the words and `testId` can differ. "
        "Make `{}` the same on each, or write one `{}` with it: `{} (cond ? \"A\" : \"B\") {}=…`",
        what, tag, name, arm, arm, name);
}

// messages.rs:61-76: the texts that one arm of a chain shows, when it is one `text` or a nested chain.
static struct size_option messages_arm_texts(struct ast_node_list nodes) {
    if (nodes.count == 1 && grouped_is(&nodes.at[0], TEXT("text")))
        return (struct size_option){true, 1};
    if (nodes.count == 1 && nodes.at[0].kind == AST_NODE_WHEN)
        return messages_texts_chosen(&nodes.at[0]);
    return (struct size_option){};
}

// How many texts an `if` / `else if` / `else` chain chooses between, when every arm is one `text`
// and the chain has an `else`.
static struct size_option messages_texts_chosen(const struct ast_node *node) {
    if (node->kind != AST_NODE_WHEN)
        return (struct size_option){};
    struct size_option then = messages_arm_texts(node->when.then);
    if (!then.some)
        return (struct size_option){};
    struct size_option otherwise = messages_arm_texts(node->when.otherwise);
    if (!otherwise.some)
        return (struct size_option){};
    return (struct size_option){true, then.value + otherwise.value};
}

// messages.rs:81-89
struct slice_syntax_span_pair messages_label(struct slice tag, struct ast_node_list children,
                                             struct syntax_span span) {
    if (children.count == 1) {
        struct slice arm = messages_arm_tag(tag, &children.at[0]);
        struct expr_ast_attr_list_syntax_span_triple folded = {};
        struct unfolded error = {};
        if (!messages_fold(&children.at[0], arm, &folded, &error) && error.kind == UNFOLDED_DIFFERS)
            return (struct slice_syntax_span_pair){
                messages_differs(tag, arm, &error.differs.first, error.differs.second),
                error.differs.first.span,
            };
    }
    return (struct slice_syntax_span_pair){messages_shape(tag, children), span};
}

// messages.rs:91-112
struct slice messages_shape(struct slice tag, struct ast_node_list children) {
    bool one_when = children.count == 1 && children.at[0].kind == AST_NODE_WHEN;
    if (slice_is(tag, "header") && !one_when)
        return TEXT(
            "Put one `text`, one `strong` for a prominent heading, or a `column` of text labels in the "
            "section header. A label in the column can be a `row` of one `text` and its images.");
    if (children.count != 1)
        return format(
            "a section's `{}` holds one `text`, the words UIKit draws there: join its texts into one, "
            "or move the others into the section's rows",
            tag);
    const struct ast_node *chain = &children.at[0];
    struct size_option texts = messages_texts_chosen(chain);
    if (texts.some)
        return format(
            "write this `{}`'s {} texts as one `text` whose words the same conditions choose, in order: "
            "`text (first ? \"A\" : second ? \"B\" : \"C\")` for `if first` / `else if second` / `else`. "
            "UIKit draws a section's `{}` as one string",
            tag, texts.value, tag);
    struct slice arm = messages_arm_tag(tag, chain);
    if (slice_is(tag, "header") && messages_partial(children))
        return format("give this `header` a `{}` for every case, as an `else` or in one "
                      "`{} (cond ? \"A\" : \"B\")`{}",
                      arm, arm, HEADER_STAYS);
    if (slice_is(arm, "strong"))
        return TEXT(
            "put a `strong` in every case of this `header`, or write one `strong (cond ? \"A\" : \"B\")`: "
            "a heading is prominent in every case or in none");
    if (messages_partial(children))
        return TEXT(
            "a `footer` that comes and goes holds one `text` in each case that shows it; with more than "
            "one such case, their components have no `state`, `resource` or `mutation`");
    return format("a section's `{}` holds one `text`, the words UIKit draws there", tag);
}

// messages.rs:115-122
// Whether `line` is a `row` of one `text` with pictures beside it.
static bool messages_pictured(const struct ast_node *line) {
    if (line->kind != AST_NODE_ELEMENT || !slice_is(line->element.tag, "row"))
        return false;
    uint32_t texts = 0;
    EACH (child, line->element.children) {
        if (grouped_is(child, TEXT("text")))
            texts++;
        else if (!grouped_is(child, TEXT("image")))
            return false;
    }
    return texts == 1;
}

// messages.rs:126-141
bool messages_text_label(struct slice tag, struct ast_node_list children) {
    // A column keeps each header label independent. A conditional label still chooses one text at a time.
    if (children.count == 1 && children.at[0].kind == AST_NODE_ELEMENT && slice_is(tag, "header")
        && slice_is(children.at[0].element.tag, "column")) {
        struct ast_node_list labels = children.at[0].element.children;
        if (!labels.count)
            return false;
        EACH (label, labels)
            if (!grouped_is(label, TEXT("text")) && !messages_pictured(label))
                return false;
        return true;
    }
    if (children.count != 1)
        return false;
    const struct ast_node *only = &children.at[0];
    if (grouped_is(only, TEXT("text")) || (slice_is(tag, "header") && grouped_is(only, TEXT("strong"))))
        return true;
    if (messages_partial(children))
        return false;
    struct expr_ast_attr_list_syntax_span_triple folded = {};
    struct unfolded error = {};
    return messages_fold(only, messages_arm_tag(tag, only), &folded, &error);
}

// messages.rs:144-151
struct slice messages_arm_tag(struct slice tag, const struct ast_node *chain) {
    struct ast_node_list one = {(struct ast_node *)chain, 1, 1};
    bool strong = false;
    EACH (node, ast_node_walk(one))
        strong |= grouped_is(*node, TEXT("strong"));
    return (slice_is(tag, "header") && strong) ? TEXT("strong") : TEXT("text");
}

// messages.rs:154-160
bool messages_prominent(struct ast_node_list label) {
    if (label.count != 1)
        return false;
    const struct ast_node *only = &label.at[0];
    if (only->kind == AST_NODE_WHEN || only->kind == AST_NODE_MATCH)
        return slice_is(messages_arm_tag(TEXT("header"), only), "strong");
    return grouped_is(only, TEXT("strong"));
}

// messages.rs:163-171
struct ast_node_list_ast_node_list_pair_option messages_arms(const struct ast_node *node) {
    if (node->kind == AST_NODE_WHEN)
        return (struct ast_node_list_ast_node_list_pair_option){true,
                                                                {node->when.then, node->when.otherwise}};
    if (node->kind == AST_NODE_MATCH)
        return (struct ast_node_list_ast_node_list_pair_option){true,
                                                                {node->match.some.second, node->match.none}};
    return (struct ast_node_list_ast_node_list_pair_option){};
}

// messages.rs:175-187
bool messages_partial(struct ast_node_list nodes) {
    if (nodes.count == 0)
        return true;
    if (nodes.count != 1)
        return false;
    const struct ast_node *only = &nodes.at[0];
    if (only->kind == AST_NODE_WHEN && only->when.cond.kind == EXPR_BOOL && only->when.cond.bool_.value
        && !only->when.otherwise.count)
        return messages_partial(only->when.then);
    struct ast_node_list_ast_node_list_pair_option pair = messages_arms(only);
    return pair.some && (messages_partial(pair.value.first) || messages_partial(pair.value.second));
}

// messages.rs:190-198
struct expr messages_shown(struct ast_node_list nodes, struct syntax_span span) {
    if (nodes.count == 1 && messages_partial(nodes)) {
        const struct ast_node *chain = &nodes.at[0];
        struct ast_node_list_ast_node_list_pair_option pair = messages_arms(chain);
        if (!pair.some)
            UNREACHABLE("only a chain is partial");
        struct expr yes = messages_shown(pair.value.first, span);
        struct expr no = messages_shown(pair.value.second, span);
        return messages_choose(chain, yes, no);
    }
    return (struct expr){EXPR_BOOL, .bool_ = {nodes.count > 0, span}};
}

// messages.rs:203-214: whether the section can read the condition that leaves a footer's text out,
// where an arm declares names of its own.
static bool messages_reads(struct ast_node_list nodes, struct u32_u8_pair_set declaration_arms) {
    if (nodes.count != 1)
        return true;
    const struct ast_node *chain = &nodes.at[0];
    struct ast_node_list_ast_node_list_pair_option pair = messages_arms(chain);
    if (!pair.some || (chain->kind != AST_NODE_WHEN && chain->kind != AST_NODE_MATCH))
        return true;
    uint32_t tag = chain->kind == AST_NODE_WHEN ? chain->when.tag : chain->match.tag;
    for (uint8_t side = 0; side < 2; side++) {
        struct ast_node_list arm = side ? pair.value.second : pair.value.first;
        bool ok = !messages_partial(arm) || arm.count == 0
                  || (!u32_u8_pair_set_has(declaration_arms, (struct u32_u8_pair){tag, side})
                      && messages_reads(arm, declaration_arms));
        if (!ok)
            return false;
    }
    return true;
}

// messages.rs:202-220
struct expr_option messages_footer_shown(const struct ast_node *footer,
                                         struct u32_u8_pair_set declaration_arms) {
    if (footer->kind != AST_NODE_ELEMENT)
        return (struct expr_option){};
    if (!messages_reads(footer->element.children, declaration_arms))
        return (struct expr_option){};
    return (struct expr_option){true, messages_shown(footer->element.children, footer->element.span)};
}
