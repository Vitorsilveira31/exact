// contract/lower/src/warnings/title.rs
#include "../lower.h"

static void title_clear_span(void *context, struct syntax_span *span) {
    (void)context;
    *span = (struct syntax_span){};
}

static struct says title_words(struct slice text) {
    return (struct says){.kind = SAYS_WORDS, .words = slice_join(slice_split_whitespace(text), TEXT(" "))};
}

// title.rs:19-42
struct says_option title_says(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct says_option){};
    const struct expr *first = FIRST(node->element.positional);
    if (!first)
        return (struct says_option){};
    if (first->kind == EXPR_STR)
        return (struct says_option){true, title_words(first->str.text)};
    bool text_only = first->kind == EXPR_TEMPLATE;
    if (text_only) {
        EACH (part, first->template.parts) {
            if (part->kind != TEMPLATE_PART_TEXT)
                text_only = false;
        }
    }
    if (text_only) {
        struct builder text = {};
        EACH (part, first->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                put(&text, part->text);
        }
        return (struct says_option){true, title_words(built(&text))};
    }
    struct expr bound = expr_clone(first);
    expr_visit_spans(&bound, title_clear_span, nullptr);
    return (struct says_option){true, {.kind = SAYS_BOUND, .bound = bound}};
}

// title.rs:46-48
bool title_heading(struct slice tag, struct ast_attr_list attrs) {
    struct slice_option role = warnings_literal(attrs, TEXT("role"));
    return slice_is(tag, "text") && role.some && slice_is(role.value, "heading");
}

// title.rs:65-106
void title_walk_walk(struct title_walk *self, struct ast_node_list nodes, bool bound, bool section,
                     bool *passed) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct ast_attr_list attrs = node->element.attrs;
            struct slice_option display = warnings_literal(attrs, TEXT("display"));
            if ((display.some && slice_is(display.value, "none")) || warnings_computed(attrs, TEXT("display"))
                || warnings_has(attrs, TEXT("popover")) || warnings_has(attrs, TEXT("navigationKey"))
                || slice_is(tag, "dialog"))
                continue;
            if (title_heading(tag, attrs)) {
                struct says_option says = title_says(node);
                bool same = says.some && says_equal(&says.value, self->title)
                            && (says.value.kind == SAYS_WORDS || !bound);
                if (same && !*passed && !section)
                    PUSH(&self->out, ast_node_span(node));
                *passed = true;
            }
            title_walk_walk(self, node->element.children, bound, section || slice_is(tag, "section"), passed);
        } else if (node->kind == AST_NODE_USE) {
            title_walk_walk(self, node->use.children, bound, section, passed);
        } else {
            EACH (scoped, ast_node_scoped_child_lists(node)) {
                bool inner = *passed;
                title_walk_walk(self, scoped->first, bound || !binds_is_empty(scoped->second), section,
                                &inner);
            }
        }
    }
}

// title.rs:112-151
void title_twice(const struct ast_node *title, struct ast_node_ref_list content,
                 struct lower_error_list *out) {
    struct says_option says_title = title_says(title);
    if (!says_title.some)
        return;
    bool large = false;
    if (title->kind == AST_NODE_ELEMENT) {
        const struct ast_attr *level = nullptr;
        EACH_BACK (attr, title->element.attrs) {
            if (slice_is(attr->name, "aria-level")) {
                level = attr;
                break;
            }
        }
        struct slice_option literal_level = warnings_literal(title->element.attrs, TEXT("aria-level"));
        large = (level && level->value.kind == EXPR_NUMBER && level->value.number.value == 1.0)
                || (literal_level.some && slice_is(literal_level.value, "1"));
    }
    struct slice words = says_title.value.kind == SAYS_WORDS ? format("\"{}\"", says_title.value.words)
                                                             : TEXT("the same value");
    struct slice bar = large ? TEXT("once large in the navigation bar") : TEXT("once in the navigation bar");
    struct title_walk walk = {.title = &says_title.value, .out = {}};
    bool passed = false;
    EACH (node, content) {
        title_walk_walk(&walk, (struct ast_node_list){(struct ast_node *)*node, 1}, false, false, &passed);
    }
    EACH (span, walk.out) {
        PUSH(out, ((struct lower_error){
                      .id = TEXT("lower-title-twice"),
                      .message = format(
                          "this heading says {}, as the route's `header` heading does, so the title "
                          "shows twice: on iOS {} and once in the page, and on the web just under the "
                          "header that says it. Drop this heading, or make it say something else (a "
                          "section's own name, \"Results\") — the bar's title already names the screen "
                          "(docs/recipes/navigation-stack.md)",
                          words, bar),
                      .span = *span,
                  }));
    }
}
