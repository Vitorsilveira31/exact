// contract/lower/src/swipe_rows.rs
#include "lower.h"

#define CONTENT TEXT("exact-swipe-row")
static const struct slice_slice_pair HORIZONTAL_1[] = {
    {TEXT("display"), TEXT("flex")},
    {TEXT("flex-direction"), TEXT("row")},
    {TEXT("overflow-x"), TEXT("scroll")},
    {TEXT("overflow-y"), TEXT("hidden")},
    {TEXT("scroll-snap-type"), TEXT("x mandatory")},
};
static const struct slice_slice_pair_list HORIZONTAL = {(void *)HORIZONTAL_1, 5, 0};
static const struct slice SWIPE_ROWS_BOX_1[] = {TEXT("grouped-row-separator")};
const struct slice_list SWIPE_ROWS_BOX = {(void *)SWIPE_ROWS_BOX_1, 1, 0};

static struct expr swipe_rows_suffixed(const struct expr *id);

// Whether `text` has a character that is whitespace.
static bool swipe_rows_has_space(struct slice text) {
    for (uint32_t i = 0; i < text.length;)
        if (is_whitespace(next_code_point(text, &i)))
            return true;
    return false;
}

// Whether `attrs` names a row `name`.
static bool swipe_rows_has(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// The error of a `SwipeActions` that does not fit its scroll.
static struct lower_error swipe_rows_invalid_actions(struct syntax_span span) {
    return (struct lower_error){
        .id = TEXT("lower-attr-value"),
        .message = TEXT("Use SwipeActions(ids=[\"pin\"], allowsFullSwipe=true) on a horizontal snap scroll. "
                        "Give swipeContent and each sibling action button a distinct literal id "
                        "and name each button once."),
        .span = span,
    };
}

// The mark that `grouped` puts on each author's sheet row.
static struct ast_attr swipe_rows_grouped_mark(void *context, struct ast_attr a) {
    (void)context;
    a.name = format("{}{}", GROUPED_MARK, a.name);
    return a;
}

// swipe_rows.rs:20-50
struct slice_list_bool_pair_option swipe_rows_group(const struct expr *value) {
    struct slice_list_option ids = {};
    struct bool_option full = {};
    if (value->kind == EXPR_STR) {
        ids = (struct slice_list_option){true, slice_split_whitespace(value->str.text)};
    } else if (value->kind == EXPR_CALL && slice_equal(value->call.name, TEXT("SwipeActions"))) {
        EACH (field, value->call.args) {
            if (field->kind != EXPR_NAMED_ARG)
                return (struct slice_list_bool_pair_option){};
            const struct expr *arg = field->named_arg.value;
            if (slice_is(field->named_arg.name, "allowsFullSwipe") && arg->kind == EXPR_BOOL && !full.some) {
                full = (struct bool_option){true, arg->bool_.value};
            } else if (slice_is(field->named_arg.name, "ids") && arg->kind == EXPR_LIST && !ids.some) {
                struct slice_list names = {};
                EACH (item, arg->list.items) {
                    if (item->kind != EXPR_STR || !item->str.text.length
                        || swipe_rows_has_space(item->str.text))
                        return (struct slice_list_bool_pair_option){};
                    PUSH(&names, item->str.text);
                }
                ids = (struct slice_list_option){true, names};
            } else {
                return (struct slice_list_bool_pair_option){};
            }
        }
    } else {
        return (struct slice_list_bool_pair_option){};
    }
    if (!ids.some || !ids.value.count)
        return (struct slice_list_bool_pair_option){};
    return (struct slice_list_bool_pair_option){true, {ids.value, full.some && full.value}};
}

// swipe_rows.rs:52-54
bool swipe_rows_edge(const struct ast_attr *a) {
    return slice_in(a->name, "swipeLeading", "swipeTrailing");
}

// swipe_rows.rs:57-61
bool swipe_rows_closes_on_press(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (swipe_rows_edge(a) && !a->written
            && !(a->value.kind == EXPR_STR && slice_equal(a->value.str.text, ACTION)))
            return true;
    return false;
}

// swipe_rows.rs:64-66
bool swipe_rows_opens(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (swipe_rows_edge(a) && !a->written)
            return true;
    return false;
}

// swipe_rows.rs:70-140
bool swipe_rows_actions(struct slice tag, struct ast_attr_list *attrs, struct ast_node_list children,
                        struct ast_node_list_option *out, struct lower_error *error) {
    bool found = false;
    struct syntax_span at = {};
    EACH (a, *attrs)
        if (swipe_rows_edge(a) && a->value.kind == EXPR_CALL
            && slice_equal(a->value.call.name, TEXT("SwipeActions"))) {
            at = a->span;
            found = true;
            break;
        }
    if (!found) {
        *out = (struct ast_node_list_option){};
        return true;
    }
    struct lower_error invalid = swipe_rows_invalid_actions(at);

    struct ast_attr_option content_attr = swipe_rows_last(*attrs, TEXT("swipeContent"));
    if (!content_attr.some || content_attr.value.value.kind != EXPR_STR) {
        *error = invalid;
        return false;
    }
    struct slice content = content_attr.value.value.str.text;
    if (!slice_is(tag, "scroll") || !content.length) {
        *error = invalid;
        return false;
    }
    // The caller's list may share memory with its node: copy it before the first change, as `to_mut` does.
    *attrs = ast_attr_list_clone(*attrs);
    for (uint32_t i = 0; i < HORIZONTAL.count; i++) {
        struct slice_slice_pair row = HORIZONTAL.at[i];
        struct ast_attr_option set = swipe_rows_last(*attrs, row.first);
        if (!set.some) {
            PUSH(attrs, swipe_rows_s(row.first, row.second, at));
        } else if (set.value.value.kind != EXPR_STR || !slice_equal(set.value.value.str.text, row.second)) {
            *error = invalid;
            return false;
        }
    }
    if (!swipe_rows_last(*attrs, TEXT("scrollbar-width")).some)
        PUSH(attrs, swipe_rows_s(TEXT("scrollbar-width"), TEXT("none"), at));

    struct slice_list order = {};
    PUSH(&order, content);
    EACH (a, *attrs) {
        if (!swipe_rows_edge(a))
            continue;
        struct slice_list_bool_pair_option group = swipe_rows_group(&a->value);
        if (!group.some) {
            *error = invalid;
            return false;
        }
        struct slice_list ids = group.value.first;
        struct slice policy = group.value.second ? TEXT("full") : TEXT("reveal");
        struct slice name = a->name;
        struct syntax_span span = a->span;
        *a = swipe_rows_s(name, format("{} {}", policy, slice_join(ids, TEXT(" "))), span);
        if (slice_is(name, "swipeLeading")) {
            for (uint32_t i = 0; i < ids.count; i++)
                INSERT(&order, i, ids.at[i]);
        } else {
            for (uint32_t i = ids.count; i-- > 0;)
                PUSH(&order, ids.at[i]);
        }
    }
    if (order.count != children.count) {
        *error = invalid;
        return false;
    }

    struct slice_u32_map by_id = {};
    for (uint32_t i = 0; i < children.count; i++) {
        const struct ast_node *child = &children.at[i];
        if (child->kind != AST_NODE_ELEMENT) {
            *error = invalid;
            return false;
        }
        struct ast_attr_option id_attr = swipe_rows_last(child->element.attrs, TEXT("id"));
        if (!id_attr.some || id_attr.value.value.kind != EXPR_STR) {
            *error = invalid;
            return false;
        }
        struct slice id = id_attr.value.value.str.text;
        if (!slice_equal(id, content)
            && (!slice_is(child->element.tag, "button")
                || !swipe_rows_last(child->element.attrs, TEXT("press")).some)) {
            *error = invalid;
            return false;
        }
        slice_u32_map_put(&by_id, id, i);
    }
    struct ast_node_list result = {};
    EACH (id, order) {
        uint32_t index = 0;
        if (!slice_u32_map_remove(&by_id, *id, &index)) {
            *error = invalid;
            return false;
        }
        PUSH(&result, ast_node_clone(&children.at[index]));
    }
    *out = (struct ast_node_list_option){true, result};
    return true;
}

// swipe_rows.rs:156-158
struct ast_attr_option swipe_rows_last(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return (struct ast_attr_option){true, ast_attr_clone(a)};
    return (struct ast_attr_option){};
}

// swipe_rows.rs:160-180
static void swipe_rows_erase(struct expr *expr, bool keep_enums) {
    if (expr->kind == EXPR_TYPED) {
        if (keep_enums && type_expr_contains_enum(&expr->typed.type))
            swipe_rows_erase(expr->typed.value, keep_enums);
        else
            *expr = swipe_rows_untyped(expr->typed.value, keep_enums);
    } else {
        EACH (e, expr_operands_mut(expr))
            swipe_rows_erase(*e, keep_enums);
    }
}

struct expr swipe_rows_untyped(const struct expr *expr, bool keep_enums) {
    struct expr copy = expr_clone(expr);
    swipe_rows_erase(&copy, keep_enums);
    return copy;
}

// swipe_rows.rs:182-189
struct ast_attr swipe_rows_implied(struct slice name, struct expr value, struct syntax_span span) {
    return (struct ast_attr){.name = name, .value = value, .span = span, .written = IMPLIED};
}

// swipe_rows.rs:191-193
struct ast_attr swipe_rows_s(struct slice name, struct slice value, struct syntax_span span) {
    return swipe_rows_implied(name, (struct expr){EXPR_STR, .str = {value, span}}, span);
}

// swipe_rows.rs:195-197
struct ast_attr swipe_rows_n(struct slice name, double value, struct syntax_span span) {
    return swipe_rows_implied(name, (struct expr){EXPR_NUMBER, .number = {value, span}}, span);
}

// swipe_rows.rs:200-211
// `testId` with `-delete` after it.
static struct expr swipe_rows_suffixed(const struct expr *id) {
    struct template_part tail = {.kind = TEMPLATE_PART_TEXT, .text = TEXT("-delete")};
    switch (id->kind) {
    case EXPR_STR:
        return (struct expr){EXPR_STR, .str = {format("{}-delete", id->str.text), id->str.span}};
    case EXPR_TEMPLATE: {
        struct template_part_list parts = template_part_list_clone(id->template.parts);
        PUSH(&parts, tail);
        return (struct expr){EXPR_TEMPLATE, .template = {parts, id->template.span}};
    }
    default: {
        struct template_part_list parts = {};
        struct template_part head = {.kind = TEMPLATE_PART_EXPR, .expr = expr_clone(id)};
        PUSH(&parts, head);
        PUSH(&parts, tail);
        return (struct expr){EXPR_TEMPLATE, .template = {parts, expr_span(id)}};
    }
    }
}

// swipe_rows.rs:226-312
struct parts_option swipe_rows_parts(const struct ast_node *node,
                                     struct ast_attr (*sheet)(void *context, struct ast_attr),
                                     void *context) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct parts_option){};
    struct ast_attr_option delete_attr = swipe_rows_last(node->element.attrs, TEXT("delete"));
    if (!delete_attr.some || !swipe_rows_row_delete(node->element.tag, node->element.attrs))
        return (struct parts_option){};
    struct ast_attr delete = delete_attr.value;
    struct syntax_span at = delete.span;
    struct ast_attr_option disabled = swipe_rows_last(node->element.attrs, TEXT("disabled"));
    // A `details` and a popover keep the `toggle` of their own.
    struct ast_attr_option toggle = swipe_rows_last(node->element.attrs, TEXT("toggle"));
    if (slice_is(node->element.tag, "details") || swipe_rows_last(node->element.attrs, TEXT("popover")).some)
        toggle = (struct ast_attr_option){};

    struct ast_attr_list own = {};
    EACH (a, node->element.attrs) {
        bool taken = slice_in(a->name, "delete", "disabled") || (slice_is(a->name, "toggle") && toggle.some);
        if (!taken)
            PUSH(&own, ast_attr_clone(a));
    }
    struct expr name = {};
    struct ast_attr_option id = swipe_rows_last(node->element.attrs, TEXT("id"));
    if (id.some) {
        name = id.value.value;
    } else {
        PUSH(&own, swipe_rows_s(TEXT("id"), CONTENT, node->element.span));
        name = (struct expr){EXPR_STR, .str = {CONTENT, node->element.span}};
    }
    struct syntax_span span = node->element.span;
    struct ast_attr base[] = {
        swipe_rows_s(TEXT("width"), TEXT("100%"), span),
        swipe_rows_n(TEXT("flex-shrink"), 0.0, span),
        swipe_rows_s(TEXT("scroll-snap-align"), TEXT("start"), span),
        swipe_rows_s(TEXT("box-sizing"), TEXT("border-box"), span),
    };
    struct ast_attr_list rows = {};
    for (size_t i = 0; i < sizeof base / sizeof base[0]; i++)
        PUSH(&rows, sheet(context, base[i]));
    EXTEND(&rows, own);
    struct ast_node content = {.kind = AST_NODE_ELEMENT,
                               .element = {
                                   .tag = node->element.tag,
                                   .positional = expr_list_clone(node->element.positional),
                                   .attrs = rows,
                                   .children = ast_node_list_clone(node->element.children),
                                   .span = span,
                                   .instance = node->element.instance,
                               }};

    struct ast_attr_list button = {};
    PUSH(&button, swipe_rows_s(TEXT("id"), ACTION, at));
    PUSH(&button, swipe_rows_implied(TEXT("destructive"), (struct expr){EXPR_BOOL, .bool_ = {true, at}}, at));
    PUSH(&button, swipe_rows_implied(TEXT("press"), expr_clone(&delete.value), at));
    PUSH(&button, swipe_rows_s(TEXT("aria-label"), TEXT("Delete"), at));
    PUSH(&button, swipe_rows_n(TEXT("flex-shrink"), 0.0, at));
    PUSH(&button, swipe_rows_s(TEXT("scroll-snap-align"), TEXT("start"), at));
    PUSH(&button, swipe_rows_s(TEXT("display"), TEXT("flex"), at));
    PUSH(&button, swipe_rows_s(TEXT("align-items"), TEXT("center"), at));
    PUSH(&button, swipe_rows_n(TEXT("padding-left"), 20.0, at));
    PUSH(&button, swipe_rows_n(TEXT("padding-right"), 20.0, at));
    PUSH(&button, swipe_rows_s(TEXT("background-color"), TEXT("-exact-system-red"), at));
    PUSH(&button, swipe_rows_s(TEXT("color"), TEXT("white"), at));
    if (disabled.some) {
        disabled.value.span = at;
        PUSH(&button, disabled.value);
    }
    struct ast_attr_option test_id = swipe_rows_last(node->element.attrs, TEXT("testId"));
    if (test_id.some)
        PUSH(&button, swipe_rows_implied(TEXT("testId"), swipe_rows_suffixed(&test_id.value.value), at));

    struct expr_list text_positional = {};
    struct expr delete_text = {.kind = EXPR_STR, .str = {TEXT("Delete"), at}};
    PUSH(&text_positional, delete_text);
    struct ast_node text = {.kind = AST_NODE_ELEMENT,
                            .element = {
                                .tag = TEXT("text"),
                                .positional = text_positional,
                                .span = at,
                                .instance = node->element.instance,
                            }};
    struct ast_node_list button_children = {};
    PUSH(&button_children, text);
    struct ast_node action = {.kind = AST_NODE_ELEMENT,
                              .element = {
                                  .tag = TEXT("button"),
                                  .attrs = button,
                                  .children = button_children,
                                  .span = at,
                                  .instance = node->element.instance,
                              }};
    return (struct parts_option){true,
                                 {.content = content, .name = name, .action = action, .toggle = toggle}};
}

// swipe_rows.rs:314-334
// The scroll holding `content` and `action`, with `rows` under its own.
struct ast_node swipe_rows_scroll(struct parts parts, struct ast_attr_list rows, struct slice trailing,
                                  struct syntax_span span, uint32_t instance) {
    struct ast_attr_list attrs = rows;
    for (size_t i = 0; i < HORIZONTAL.count; i++)
        if (!swipe_rows_has(attrs, HORIZONTAL.at[i].first))
            PUSH(&attrs, swipe_rows_s(HORIZONTAL.at[i].first, HORIZONTAL.at[i].second, span));
    PUSH(&attrs, swipe_rows_implied(TEXT("swipeContent"), parts.name, span));
    PUSH(&attrs, swipe_rows_s(TEXT("swipeTrailing"), trailing, span));
    PUSH(&attrs, swipe_rows_s(TEXT("scrollbar-width"), TEXT("none"), span));
    if (parts.toggle.some)
        PUSH(&attrs, parts.toggle.value);
    struct ast_node_list children = {};
    PUSH(&children, parts.content);
    PUSH(&children, parts.action);
    return (struct ast_node){.kind = AST_NODE_ELEMENT,
                             .element = {
                                 .tag = TEXT("scroll"),
                                 .attrs = attrs,
                                 .children = children,
                                 .span = span,
                                 .instance = instance,
                             }};
}

// swipe_rows.rs:342-360
struct ast_node swipe_rows_grouped(const struct ast_node *node,
                                   struct ast_node (*row)(void *context, const struct ast_node *),
                                   void *context) {
    struct ast_node_option styled = swipe_rows_written(node, row, context);
    if (styled.some)
        return styled.value;
    struct parts_option parts = swipe_rows_parts(node, swipe_rows_grouped_mark, nullptr);
    if (!parts.some)
        return row(context, node);
    struct syntax_span span = node->element.span;
    uint32_t instance = node->element.instance;
    struct ast_node_ast_attr_list_pair swiped = swipe_rows_swiped(&parts.value.content, row, context, span);
    parts.value.content = swiped.first;
    return swipe_rows_scroll(parts.value, swiped.second, ACTION, span, instance);
}

// `e` with its type ascriptions erased and its spans cleared, for comparing what it says.
static void swipe_rows_clear_span(void *context, struct syntax_span *span) {
    (void)context;
    *span = (struct syntax_span){};
}

static struct expr swipe_rows_bare(const struct expr *e) {
    struct expr out = swipe_rows_untyped(e, false);
    expr_visit_spans(&out, swipe_rows_clear_span, nullptr);
    return out;
}

// swipe_rows.rs:362-370
// The Rust returns the closure that tests an attribute list's `id` against `name`; this applies it to `arg1`.
bool swipe_rows_content_matcher(const struct expr *name, struct ast_attr_list arg1) {
    struct ast_attr_option id = swipe_rows_last(arg1, TEXT("id"));
    if (!id.some)
        return false;
    struct expr wanted = swipe_rows_bare(name);
    struct expr value = swipe_rows_bare(&id.value.value);
    return expr_equal(&value, &wanted);
}
