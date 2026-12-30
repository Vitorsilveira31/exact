// contract/lower/src/swipe_rows.rs
#include "lower.h"

static const struct slice PADDED_ATTRS[] = {TEXT("padding"), TEXT("padding-left"), TEXT("padding-inline"),
                                            TEXT("padding-inline-start"), TEXT("class")};

static bool swipe_rows_shades_nothing(const struct expr *shadow);
struct expr swipe_rows_shadows(const struct expr *value, bool inset);
struct expr swipe_rows_contains(const struct expr *value);
static struct ast_node swipe_rows_expand(const struct ast_node *node,
                                         struct ast_node (*swipe)(void *context, const struct ast_node *),
                                         void *context);
static void swipe_rows_keep_layer(struct builder *kept, uint32_t *count, struct slice layer, bool inset);

// The grouped mark of a row name (`ua:` + name).
static struct slice swipe_rows_marked(struct slice name) {
    return format("{}{}", GROUPED_MARK, name);
}

// `text` without `suffix`, however many times it ends with it.
static struct slice swipe_rows_trim_end(struct slice text, struct slice suffix) {
    struct slice rest;
    while (slice_strip_suffix(text, suffix, &rest))
        text = rest;
    return text;
}

static void swipe_rows_no_span(void *, struct syntax_span *span) {
    *span = (struct syntax_span){};
}

// An expression as the content matcher compares it: untyped, with no spans.
static struct expr swipe_rows_bare(const struct expr *e) {
    struct expr bare = swipe_rows_untyped(e, false);
    expr_visit_spans(&bare, swipe_rows_no_span, nullptr);
    return bare;
}

// Whether the last `id` of the attributes is the swipe's content expression `name` (a bare one).
static bool swipe_rows_names(const struct expr *name, struct ast_attr_list attrs) {
    struct ast_attr_option id = swipe_rows_last(attrs, TEXT("id"));
    if (!id.some)
        return false;
    struct expr bare = swipe_rows_bare(&id.value.value);
    return expr_equal(&bare, name);
}

// The state of one `written` call: the content's expression, the row and its context, the span,
// and the scroll's own rows, which the content's arms add to.
struct swipe_written {
    const struct expr *name;
    struct ast_node (*row)(void *context, const struct ast_node *);
    void *row_context;
    struct syntax_span span;
    struct ast_attr_list outer;
};

static bool swipe_rows_is_named(const struct swipe_written *s, const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && swipe_rows_names(s->name, node->element.attrs);
}

// How many content elements a list holds, where a `for` holding one counts as two.
static size_t swipe_rows_count(struct ast_node_list nodes, const struct swipe_written *s) {
    size_t total = 0;
    EACH (n, nodes) {
        if (swipe_rows_is_named(s, n)) {
            total += 1;
        } else if (n->kind == AST_NODE_ELEMENT) {
            total += swipe_rows_count(n->element.children, s);
        } else if (n->kind == AST_NODE_WHEN) {
            size_t then = swipe_rows_count(n->when.then, s);
            size_t otherwise = swipe_rows_count(n->when.otherwise, s);
            total += then > otherwise ? then : otherwise;
        } else if (n->kind == AST_NODE_MATCH) {
            size_t some = swipe_rows_count(n->match.some.second, s);
            size_t none = swipe_rows_count(n->match.none, s);
            total += some > none ? some : none;
        } else if (n->kind == AST_NODE_EACH && swipe_rows_count(n->each.body, s) > 0) {
            total += 2;
        }
    }
    return total;
}

// The list with the content styled as its row, and the rows of each content added to the scroll.
static struct ast_node_list swipe_rows_styled(struct ast_node_list nodes, struct swipe_written *s) {
    struct ast_node_list out = {};
    EACH (c, nodes) {
        if (swipe_rows_is_named(s, c)) {
            struct ast_node_ast_attr_list_pair swiped = swipe_rows_swiped(c, s->row, s->row_context, s->span);
            EACH (r, swiped.second)
                if (!swipe_rows_last(s->outer, r->name).some)
                    PUSH(&s->outer, *r);
            PUSH(&out, swiped.first);
        } else if (c->kind == AST_NODE_WHEN) {
            struct ast_node_list then = swipe_rows_styled(c->when.then, s);
            struct ast_node_list otherwise = swipe_rows_styled(c->when.otherwise, s);
            struct ast_node styled_when = {.kind = AST_NODE_WHEN,
                                           .when = {.tag = c->when.tag,
                                                    .cond = expr_clone(&c->when.cond),
                                                    .then = then,
                                                    .otherwise = otherwise,
                                                    .span = c->when.span}};
            PUSH(&out, styled_when);
        } else if (c->kind == AST_NODE_MATCH) {
            struct ast_node_list some = swipe_rows_styled(c->match.some.second, s);
            struct ast_node_list none = swipe_rows_styled(c->match.none, s);
            struct ast_node styled_match = {.kind = AST_NODE_MATCH,
                                            .match = {.tag = c->match.tag,
                                                      .subject = expr_clone(&c->match.subject),
                                                      .some = {c->match.some.first, some},
                                                      .none = none,
                                                      .span = c->match.span}};
            PUSH(&out, styled_match);
        } else if (c->kind == AST_NODE_ELEMENT && swipe_rows_count(c->element.children, s) == 1) {
            struct ast_node_list children = swipe_rows_styled(c->element.children, s);
            struct ast_node styled_element = {
                .kind = AST_NODE_ELEMENT,
                .element = {.tag = c->element.tag,
                            .positional = expr_list_clone(c->element.positional),
                            .attrs = ast_attr_list_clone(c->element.attrs),
                            .children = children,
                            .span = c->element.span,
                            .instance = c->element.instance}};
            PUSH(&out, styled_element);
        } else {
            PUSH(&out, ast_node_clone(c));
        }
    }
    return out;
}

// swipe_rows.rs:376-509
struct ast_node_option swipe_rows_written(const struct ast_node *node,
                                          struct ast_node (*row)(void *context, const struct ast_node *),
                                          void *context) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    struct ast_attr_option swipe_content = swipe_rows_last(node->element.attrs, TEXT("swipeContent"));
    if (!swipe_content.some)
        return (struct ast_node_option){};
    struct expr name = swipe_rows_bare(&swipe_content.value.value);
    struct swipe_written s = {.name = &name, .row = row, .row_context = context, .span = node->element.span};
    bool padded = false;
    for (size_t i = 0; i < sizeof PADDED_ATTRS / sizeof PADDED_ATTRS[0]; i++)
        padded = padded || swipe_rows_last(node->element.attrs, PADDED_ATTRS[i]).some;
    if (!slice_is(node->element.tag, "scroll") || padded || swipe_rows_count(node->element.children, &s) != 1)
        return (struct ast_node_option){};
    // Laid out as a row, so its content and actions stand side by side, and sized as the row it stands for.
    struct syntax_span span = node->element.span;
    PUSH(&s.outer, swipe_rows_s(swipe_rows_marked(TEXT("display")), TEXT("flex"), span));
    PUSH(&s.outer, swipe_rows_s(swipe_rows_marked(TEXT("flex-direction")), TEXT("row"), span));
    PUSH(&s.outer, swipe_rows_s(swipe_rows_marked(TEXT("box-sizing")), TEXT("border-box"), span));
    struct ast_node_list children = swipe_rows_styled(node->element.children, &s);
    EACH (a, node->element.attrs)
        PUSH(&s.outer, ast_attr_clone(a));
    struct ast_node out = {.kind = AST_NODE_ELEMENT,
                           .element = {.tag = node->element.tag,
                                       .positional = expr_list_clone(node->element.positional),
                                       .attrs = s.outer,
                                       .children = children,
                                       .span = span,
                                       .instance = node->element.instance}};
    return (struct ast_node_option){true, out};
}

// swipe_rows.rs:513-526
// Whether the border `value` draws nothing in each case it can take: a zero width, the style
// `"none"`, or unset.
bool swipe_rows_borderless(const struct expr *value) {
    switch (value->kind) {
    case EXPR_NUMBER:
        return value->number.value == 0.0;
    case EXPR_STR: {
        struct slice text = slice_trim(value->str.text);
        uint32_t end = text.length;
        while (end && is_ascii_letter((unsigned char)text.at[end - 1]))
            end--;
        double number = 0;
        return slice_is(text, "none") || (slice_f64(slice_to(text, end), &number) && number == 0.0);
    }
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return swipe_rows_borderless(value->ternary.yes) && swipe_rows_borderless(value->ternary.no);
    case EXPR_TYPED:
        return swipe_rows_borderless(value->typed.value);
    default:
        return false;
    }
}

// Whether the attribute is a `border` side (or its width or style) that draws nothing.
static bool swipe_rows_hides(const struct ast_attr *a) {
    struct slice side = swipe_rows_trim_end(swipe_rows_trim_end(a->name, TEXT("-width")), TEXT("-style"));
    return slice_in(side, "border", "border-top", "border-bottom") && swipe_rows_borderless(&a->value);
}

// Whether the attribute is one of the sheet's rows of the grouped row's box in the card.
static bool swipe_rows_boxed(const struct ast_attr *a) {
    EACH (b, SWIPE_ROWS_BOX)
        if (slice_equal(a->name, swipe_rows_marked(*b)))
            return true;
    return false;
}

// `a` with `value` in place of its value.
static struct ast_attr swipe_rows_with(const struct ast_attr *a, struct expr value) {
    struct ast_attr with = *a;
    with.value = value;
    return with;
}

// The `box-shadow` attribute with its layers that `inset` selects, unless none is left.
static struct ast_attr_option swipe_rows_layers(const struct ast_attr *a, bool inset) {
    struct expr value = swipe_rows_shadows(&a->value, inset);
    if (swipe_rows_shades_nothing(&value))
        return (struct ast_attr_option){};
    return (struct ast_attr_option){true, swipe_rows_with(a, value)};
}

// Whether any style row of the attribute says how a box stands in its container.
static bool swipe_rows_places(const struct ast_attr *a) {
    struct generated_style_id_list rows = valued_rows(a);
    EACH (r, rows)
        if (swipe_rows_placed(*r))
            return true;
    return false;
}

// Whether any style row of the attribute is a corner radius.
static bool swipe_rows_corners(const struct ast_attr *a) {
    struct generated_style_id_list rows = valued_rows(a);
    EACH (r, rows)
        if (swipe_rows_rounds(*r))
            return true;
    return false;
}

// Whether the attribute is a `box-shadow`.
static bool swipe_rows_shadowed(const struct ast_attr *a) {
    struct generated_style_id_list rows = valued_rows(a);
    EACH (r, rows)
        if (*r == GENERATED_STYLE_ID_BOX_SHADOW)
            return true;
    return false;
}

// The identity, as a sheet that keeps the attribute as it is.
static struct ast_attr swipe_rows_same(void *, struct ast_attr a) {
    return a;
}

// swipe_rows.rs:728-744
// The layers of a card's `box-shadow` that fall inside it, or those that fall outside. A value
// that is no text falls outside.
static struct expr swipe_rows_shadow_one(void *context, const struct expr *value) {
    const bool inset = *(const bool *)context;
    switch (value->kind) {
    case EXPR_STR: {
        struct slice text = value->str.text;
        struct builder kept = {};
        uint32_t count = 0, start = 0;
        int32_t depth = 0;
        for (uint32_t i = 0; i < text.length; i++) {
            depth += (text.at[i] == '(') - (text.at[i] == ')');
            if (text.at[i] == ',' && depth == 0) {
                swipe_rows_keep_layer(&kept, &count, slice_range(text, start, i), inset);
                start = i + 1;
            }
        }
        swipe_rows_keep_layer(&kept, &count, slice_range(text, start, text.length), inset);
        struct slice joined = built(&kept);
        return (struct expr){.kind = EXPR_STR,
                             .str = {joined.length ? joined : TEXT("none"), value->str.span}};
    }
    case EXPR_NONE:
        return expr_clone(value);
    default:
        if (inset)
            return (struct expr){.kind = EXPR_STR, .str = {TEXT("none"), expr_span(value)}};
        return expr_clone(value);
    }
}

// Adds a layer of a `box-shadow` to the kept text, comma-separated, when its `inset` word is `inset`.
static void swipe_rows_keep_layer(struct builder *kept, uint32_t *count, struct slice layer, bool inset) {
    if (slice_list_has(slice_split_whitespace(layer), TEXT("inset")) != inset)
        return;
    if (*count)
        put_byte(kept, ',');
    put(kept, layer);
    (*count)++;
}

struct expr swipe_rows_shadows(const struct expr *value, bool inset) {
    return swipe_rows_each_value(value, swipe_rows_shadow_one, &inset);
}

// swipe_rows.rs:746-752
static bool swipe_rows_shades_nothing(const struct expr *shadow) {
    switch (shadow->kind) {
    case EXPR_TERNARY:
        return swipe_rows_shades_nothing(shadow->ternary.yes)
               && swipe_rows_shades_nothing(shadow->ternary.no);
    case EXPR_STR:
        return slice_is(shadow->str.text, "none");
    case EXPR_NONE:
        return true;
    default:
        return false;
    }
}

static struct expr swipe_rows_contains_one(void *, const struct expr *value) {
    bool positioned_static = value->kind == EXPR_STR && slice_is(value->str.text, "static");
    if (value->kind == EXPR_NONE || positioned_static)
        return (struct expr){.kind = EXPR_STR, .str = {TEXT("relative"), expr_span(value)}};
    return expr_clone(value);
}

// swipe_rows.rs:755-761
// The `position` of a card's scroll. A box that scrolls is never `static`.
struct expr swipe_rows_contains(const struct expr *value) {
    return swipe_rows_each_value(value, swipe_rows_contains_one, nullptr);
}

// swipe_rows.rs:532-569
struct ast_node_ast_attr_list_pair swipe_rows_swiped(const struct ast_node *content,
                                                     struct ast_node (*row)(void *context,
                                                                            const struct ast_node *),
                                                     void *context, struct syntax_span span) {
    struct ast_node node = row(context, content);
    if (node.kind != AST_NODE_ELEMENT)
        UNREACHABLE("row keeps an element");
    struct slice inset = swipe_rows_marked(TEXT("padding-left"));
    struct ast_attr_list outer = {};
    EACH (a, node.element.attrs)
        if (swipe_rows_boxed(a))
            PUSH(&outer, ast_attr_clone(a));
    // An author's border of nothing hides the line under or over the row, which is now the scroll's.
    // It draws nothing on the content.
    EACH (a, node.element.attrs)
        if (swipe_rows_hides(a))
            PUSH(&outer, ast_attr_clone(a));
    PUSH(&outer,
         swipe_rows_s(swipe_rows_marked(TEXT("margin-left")), metrics_grouped(TEXT("swipe-margin")), span));
    // A scroll written as wide as its card still ends with it.
    PUSH(&outer,
         swipe_rows_s(swipe_rows_marked(TEXT("max-width")), metrics_grouped(TEXT("swipe-max-width")), span));
    struct ast_attr_list inner = {};
    PUSH(&inner, swipe_rows_s(inset, metrics_grouped(TEXT("swipe-padding")), span));
    EACH (a, node.element.attrs)
        if (!swipe_rows_boxed(a) && !slice_equal(a->name, inset))
            PUSH(&inner, *a);
    struct ast_node content_node = {.kind = AST_NODE_ELEMENT,
                                    .element = {.tag = node.element.tag,
                                                .positional = node.element.positional,
                                                .attrs = inner,
                                                .children = node.element.children,
                                                .span = node.element.span,
                                                .instance = node.element.instance}};
    return (struct ast_node_ast_attr_list_pair){content_node, outer};
}

// The node with each element replaced by `swipe`, through the regions that choose or repeat it.
static struct ast_node_list swipe_rows_expand_all(struct ast_node_list nodes,
                                                  struct ast_node (*swipe)(void *context,
                                                                           const struct ast_node *),
                                                  void *context) {
    struct ast_node_list out = {};
    EACH (n, nodes) {
        struct ast_node expanded = swipe_rows_expand(n, swipe, context);
        PUSH(&out, expanded);
    }
    return out;
}

static struct ast_node swipe_rows_expand(const struct ast_node *node,
                                         struct ast_node (*swipe)(void *context, const struct ast_node *),
                                         void *context) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return swipe(context, node);
    case AST_NODE_WHEN: {
        struct ast_node_list then = swipe_rows_expand_all(node->when.then, swipe, context);
        struct ast_node_list otherwise = swipe_rows_expand_all(node->when.otherwise, swipe, context);
        return (struct ast_node){.kind = AST_NODE_WHEN,
                                 .when = {.tag = node->when.tag,
                                          .cond = expr_clone(&node->when.cond),
                                          .then = then,
                                          .otherwise = otherwise,
                                          .span = node->when.span}};
    }
    case AST_NODE_EACH: {
        struct ast_node_list body = swipe_rows_expand_all(node->each.body, swipe, context);
        return (struct ast_node){.kind = AST_NODE_EACH,
                                 .each = {.tag = node->each.tag,
                                          .var = node->each.var,
                                          .index = node->each.index,
                                          .list = expr_clone(&node->each.list),
                                          .key = expr_clone(&node->each.key),
                                          .body = body,
                                          .span = node->each.span}};
    }
    case AST_NODE_MATCH: {
        struct ast_node_list some = swipe_rows_expand_all(node->match.some.second, swipe, context);
        struct ast_node_list none = swipe_rows_expand_all(node->match.none, swipe, context);
        return (struct ast_node){.kind = AST_NODE_MATCH,
                                 .match = {.tag = node->match.tag,
                                           .subject = expr_clone(&node->match.subject),
                                           .some = {node->match.some.first, some},
                                           .none = none,
                                           .span = node->match.span}};
    }
    default:
        return ast_node_clone(node);
    }
}

// swipe_rows.rs:573-625
struct ast_node_list swipe_rows_in_swipes(struct ast_node_list children,
                                          struct ast_node (*swipe)(void *context, const struct ast_node *),
                                          void *context) {
    return swipe_rows_expand_all(children, swipe, context);
}

// swipe_rows.rs:628-631
const struct ast_attr *swipe_rows_row_delete(struct slice tag, struct ast_attr_list attrs) {
    bool selects = false;
    if (slice_is(tag, "list"))
        EACH (a, attrs)
            selects = selects || slice_is(a->name, "bind");
    EACH (a, attrs)
        if (slice_is(a->name, "delete") && !selects)
            return a;
    return nullptr;
}

// swipe_rows.rs:634-640
bool swipe_rows_says(const struct ast_node *child) {
    switch (child->kind) {
    case AST_NODE_ELEMENT:
        return swipe_rows_row_delete(child->element.tag, child->element.attrs) != nullptr;
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return false;
    default: {
        struct ast_node_ref_list regions = ast_node_children(child);
        EACH (c, regions)
            if (swipe_rows_says(*c))
                return true;
        return false;
    }
    }
}

// swipe_rows.rs:642-650
struct ast_node swipe_rows_cell(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    struct parts_option parts = swipe_rows_parts(node, swipe_rows_same, nullptr);
    if (!parts.some)
        return ast_node_clone(node);
    return swipe_rows_scroll(parts.value, (struct ast_attr_list){}, ACTION, node->element.span,
                             node->element.instance);
}

// swipe_rows.rs:658-724
// A card that says `delete=`, in its swipe: the scroll takes the card's place in its
// container, a copy of its corners, so that Delete stands inside them, and its shadow, which the
// scroll would clip. `class` gives the rows of the card's class over its tag's own styles.
// @ref LLP 1263.004 D13
struct ast_node swipe_rows_card(
    const struct ast_node *node,
    struct ast_attr_list_option (*class)(void *context, struct ast_attr_list,
                                         struct generated_style_id_expr_pair_list),
    void *context) {
    // A list outside another list is no card: its `delete=` asks for a selection.
    if (node->kind != AST_NODE_ELEMENT || slice_is(node->element.tag, "list"))
        return ast_node_clone(node);
    struct ast_attr_list attrs = ast_attr_list_clone(node->element.attrs);
    struct generated_style_id_expr_pair_list fixed = {};
    struct tag_option tag = tags_tag(node->element.tag);
    if (tag.some)
        EACH (row, tag.value.fixed_styles) {
            struct expr value = {.kind = EXPR_STR, .str = {row->second, node->element.span}};
            struct generated_style_id_expr_pair pair = {row->first, value};
            PUSH(&fixed, pair);
        }
    struct ast_attr_list_option rows = class(context, attrs, fixed);
    if (rows.some) {
        RETAIN(a, &attrs, !slice_is(a->name, "class"));
        struct ast_attr_list merged = {};
        EXTEND(&merged, rows.value);
        EXTEND(&merged, attrs);
        attrs = merged;
    }
    // The card fills the scroll with the `box-sizing` of every swipe's content.
    RETAIN(a, &attrs, !slice_is(a->name, "box-sizing"));
    struct ast_attr_list outer = {};
    EACH (a, attrs) {
        if (slice_is(a->name, "position"))
            PUSH(&outer, swipe_rows_with(a, swipe_rows_contains(&a->value)));
        else if (swipe_rows_places(a) || swipe_rows_corners(a))
            PUSH(&outer, ast_attr_clone(a));
        else if (swipe_rows_shadowed(a)) {
            struct ast_attr_option layer = swipe_rows_layers(a, false);
            if (layer.some)
                PUSH(&outer, layer.value);
        } else if (slice_is(a->name, "display"))
            PUSH(&outer, swipe_rows_with(a, swipe_rows_shown(&a->value)));
    }
    bool positioned = swipe_rows_last(attrs, TEXT("position")).some;
    struct ast_attr_list inner = {};
    EACH (a, attrs) {
        if (swipe_rows_places(a))
            continue;
        if (swipe_rows_shadowed(a)) {
            struct ast_attr_option layer = swipe_rows_layers(a, true);
            if (layer.some)
                PUSH(&inner, layer.value);
        } else {
            PUSH(&inner, ast_attr_clone(a));
        }
    }
    // The card still holds its absolutely positioned children.
    if (positioned)
        PUSH(&inner, swipe_rows_s(TEXT("position"), TEXT("relative"), node->element.span));
    struct ast_node card = {.kind = AST_NODE_ELEMENT,
                            .element = {.tag = node->element.tag,
                                        .positional = expr_list_clone(node->element.positional),
                                        .attrs = inner,
                                        .children = ast_node_list_clone(node->element.children),
                                        .span = node->element.span,
                                        .instance = node->element.instance}};
    struct parts_option parts = swipe_rows_parts(&card, swipe_rows_same, nullptr);
    if (!parts.some)
        return ast_node_clone(node);
    return swipe_rows_scroll(parts.value, outer, SWIPE_ROWS_CARD, node->element.span, node->element.instance);
}
