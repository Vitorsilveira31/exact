// contract/lower/src/scroll_bounds.rs
#include "lower.h"

const struct parents PARENTS_ROOT = {.value = (1 << 1)};
const struct parents PARENTS_NONE = {.value = 0};
static const struct parents PARENTS_COMPUTED = {.value = (1 << 2)};

static bool scroll_bounds_has_height_limit(struct ast_attr_list attrs);
static bool scroll_bounds_aspect_bounds(struct ast_attr_list attrs);
static bool scroll_bounds_shrinking_scroll(struct ast_attr_list attrs, bool bounded_column, bool scroller);
static bool scroll_bounds_bounded_column(struct slice tag, struct ast_attr_list attrs, bool inherited);

struct scroll_bounds_pending {
    const struct ast_node *node;
    struct parents parents;
};
LIST(scroll_bounds_pending_list, struct scroll_bounds_pending);

// The last attribute named `name`, as the cascade reads it.
static const struct ast_attr *scroll_bounds_last_attr(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

static bool scroll_bounds_has_attr(struct ast_attr_list attrs, struct slice name) {
    return scroll_bounds_last_attr(attrs, name) != nullptr;
}

// The last attribute named `name` when it is written as text.
static struct slice_option scroll_bounds_text_row(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *row = scroll_bounds_last_attr(attrs, name);
    if (row && row->value.kind == EXPR_STR)
        return (struct slice_option){true, row->value.str.text};
    return (struct slice_option){};
}

// The text a box's row reads as: its last written value, lower-cased, or else its fixed value or `css`.
static struct slice_option scroll_bounds_stacks_word(struct ast_attr_list attrs,
                                                     struct generated_style_id_slice_pair_list fixed,
                                                     struct slice name, enum generated_style_id id,
                                                     struct slice css) {
    const struct ast_attr *row = scroll_bounds_last_attr(attrs, name);
    if (row) {
        if (row->value.kind != EXPR_STR)
            return (struct slice_option){};
        return (struct slice_option){true, slice_ascii_lower(slice_trim(row->value.str.text))};
    }
    struct slice text = css;
    EACH (pair, fixed)
        if (pair->first == id) {
            text = pair->second;
            break;
        }
    return (struct slice_option){true, text};
}

static struct ast_attr scroll_bounds_implied_attr(struct slice name, struct slice value,
                                                  struct syntax_span span) {
    return (struct ast_attr){
        .name = name,
        .value = {.kind = EXPR_STR, .str = {value, span}},
        .span = span,
        .written = IMPLIED,
    };
}

// scroll_bounds.rs:17-25
// Whether a `scroll` is the whole content of a dialog: one `scroll`, or a `when` whose arms are scrolls.
static bool scroll_bounds_scrolls(struct ast_node_list nodes) {
    if (nodes.count != 1)
        return false;
    const struct ast_node *node = &nodes.at[0];
    if (node->kind == AST_NODE_ELEMENT)
        return slice_is(node->element.tag, "scroll");
    if (node->kind == AST_NODE_WHEN)
        return scroll_bounds_scrolls(node->when.then)
               && (node->when.otherwise.count == 0 || scroll_bounds_scrolls(node->when.otherwise));
    return false;
}

// scroll_bounds.rs:155-157
static bool scroll_bounds_from_call(const struct ast_component *c, struct syntax_ast_param_ref_list inputs,
                                    struct slice name) {
    EACH (p, inputs)
        if (slice_equal((*p)->name, name))
            return true;
    EACH (d, c->derives)
        if (slice_equal(d->name, name))
            return true;
    return false;
}

// scroll_bounds.rs:14-43
struct ast_attr_list_option scroll_bounds_sheet_column(struct slice tag, struct ast_attr_list attrs,
                                                       struct ast_node_list children,
                                                       struct syntax_span span) {
    bool laid_out = false;
    EACH (a, attrs)
        if (slice_in(a->name, "display", "flex-direction"))
            laid_out = true;
    if (!slice_is(tag, "dialog") || laid_out || !scroll_bounds_scrolls(children))
        return (struct ast_attr_list_option){};
    struct ast_attr_list out = ast_attr_list_clone(attrs);
    PUSH(&out, scroll_bounds_implied_attr(TEXT("display"), TEXT("flex"), span));
    PUSH(&out, scroll_bounds_implied_attr(TEXT("flex-direction"), TEXT("column"), span));
    return (struct ast_attr_list_option){true, out};
}

// scroll_bounds.rs:46-48
bool scroll_bounds_is_keyword(const struct expr *value, struct slice word) {
    return value->kind == EXPR_STR && slice_equal_ignore_case(slice_trim(value->str.text), word);
}

// scroll_bounds.rs:52-56
bool scroll_bounds_limits_height(const struct expr *value) {
    return !(scroll_bounds_is_keyword(value, TEXT("auto")) || scroll_bounds_is_keyword(value, TEXT("none"))
             || (value->kind == EXPR_STR && intrinsic_size_parse(value->str.text).some));
}

// scroll_bounds.rs:58-62
static bool scroll_bounds_has_height_limit(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_in(a->name, "height", "max-height") && scroll_bounds_limits_height(&a->value))
            return true;
    return false;
}

// scroll_bounds.rs:76-80
struct bool_bool_pair_list parents_each(struct parents self) {
    struct bool_bool_pair_list out = {};
    for (uint8_t kind = 0; kind < 4; kind++)
        if ((self.value >> kind & 1) == 1)
            PUSH(&out, {(kind & 2) != 0, (kind & 1) != 0});
    return out;
}

// scroll_bounds.rs:82-84
struct parents parents_and(struct parents self, struct parents other) {
    return (struct parents){.value = self.value | other.value};
}

// scroll_bounds.rs:87-94
struct parents parents_inside(struct parents self, struct slice tag,
                              struct generated_style_id_slice_pair_list fixed, struct ast_attr_list attrs) {
    uint8_t stacks = scroll_bounds_stacks(tag, fixed, attrs);
    struct parents all = PARENTS_NONE;
    EACH (kind, parents_each(self))
        all = parents_and(
            all, (struct parents){
                     .value = (uint8_t)(1 << (2 * scroll_bounds_bounded_column(tag, attrs, kind->first)
                                              + stacks))});
    return all;
}

// scroll_bounds.rs:99-139
bool lower_lowerer_fill_parents(struct lower_lowerer *self, struct slice name, struct parents call,
                                struct parents *out, struct lower_error *error) {
    struct slice_parents_pair key = {name, call};
    struct parents *known = slice_parents_pair_parents_map_get(self->components.fill_parents, key);
    if (known) {
        *out = *known;
        return true;
    }
    const struct ast_component *component = nullptr;
    EACH (def, self->components.defs)
        if (slice_equal(def->value.component->name, name)) {
            component = def->value.component;
            break;
        }
    if (!component) {
        *out = PARENTS_NONE;
        return true;
    }
    struct parents found = PARENTS_NONE;
    struct scroll_bounds_pending_list pending = {};
    EACH (node, component->view)
        PUSH(&pending, {node, call});
    while (pending.count) {
        struct scroll_bounds_pending top = *POP(&pending);
        const struct ast_node *node = top.node;
        struct parents inside = top.parents;
        if (node->kind == AST_NODE_CHILDREN) {
            found = parents_and(found, top.parents);
            continue;
        }
        if (node->kind == AST_NODE_ELEMENT && scroll_bounds_sized_by_call(component, node->element.attrs)) {
            inside = PARENTS_COMPUTED;
        } else if (node->kind == AST_NODE_ELEMENT) {
            struct slice_ast_attr_list_pair_option class_rows = {};
            TRY(lower_lowerer_class_rows(self, node->element.attrs, &class_rows, error));
            struct ast_attr_list rows = class_rows.some ? class_rows.value.second : (struct ast_attr_list){};
            struct ast_attr_list own = ast_attr_list_clone(node->element.attrs);
            EXTEND(&rows, own);
            struct tag_option tag = tags_tag(node->element.tag);
            struct generated_style_id_slice_pair_list fixed =
                tag.some ? tag.value.fixed_styles : (struct generated_style_id_slice_pair_list){};
            inside = parents_inside(top.parents, node->element.tag, fixed, rows);
        } else if (node->kind == AST_NODE_USE && node->use.children.count) {
            TRY(lower_lowerer_fill_parents(self, node->use.name, top.parents, &inside, error));
        }
        EACH (list, ast_node_child_lists(node))
            EACH (child, *list)
                PUSH(&pending, {child, inside});
    }
    slice_parents_pair_parents_map_put(&self->components.fill_parents, key, found);
    *out = found;
    return true;
}

// scroll_bounds.rs:143-162
bool scroll_bounds_sized_by_call(const struct ast_component *c, struct ast_attr_list attrs) {
    struct syntax_ast_param_ref_list inputs = components_component_inputs(c);
    EACH (a, attrs) {
        if (!slice_in(a->name, "class", "style", "display", "flex", "flex-direction", "flex-shrink", "height",
                      "max-height", "min-height"))
            continue;
        struct expr_ref_list walked = expr_walk(&a->value);
        EACH (e, walked)
            if ((*e)->kind == EXPR_IDENT && scroll_bounds_from_call(c, inputs, (*e)->ident.name))
                return true;
    }
    return false;
}

// scroll_bounds.rs:166-194
bool scroll_bounds_check(struct ast_attr_list attrs, bool named, struct parents parents,
                         struct syntax_span span, struct lower_error *error) {
    bool clips_y = false;
    EACH (a, attrs)
        clips_y |= slice_is(a->name, "overflow-y") && a->value.kind == EXPR_STR
                   && slice_is(a->value.str.text, "hidden");
    bool every_stack_shrinks = true;
    EACH (kind, parents_each(parents))
        if (kind->second && !scroll_bounds_shrinking_scroll(attrs, kind->first, true))
            every_stack_shrinks = false;
    if (clips_y || scroll_bounds_has_height_limit(attrs) || scroll_bounds_flex_bounds(attrs)
        || scroll_bounds_insets_bound(attrs, false) || scroll_bounds_aspect_bounds(attrs)
        || every_stack_shrinks)
        return true;
    bool page = named;
    EACH (a, attrs)
        if (slice_is(a->name, "document") && !(a->value.kind == EXPR_BOOL && !a->value.bool_.value))
            page = true;
    struct slice message = page ? TEXT("`scroll` grows with its content here. Give it the height of the "
                                       "window, `height=\"100dvh\"`, or use "
                                       "`flex=1` in a bounded column. On the web the page still grows with "
                                       "its content, and the window "
                                       "scrolls it")
                                : TEXT("`scroll` grows with its content here. Give it a height limit such as "
                                       "`max-height=400` or use "
                                       "`flex=1` in a bounded column");
    return error_err(TEXT("lower-scroll-unbounded"), message, span, error);
}

// scroll_bounds.rs:201-225
bool scroll_bounds_stacks(struct slice tag, struct generated_style_id_slice_pair_list fixed,
                          struct ast_attr_list attrs) {
    if (slice_is(tag, "canvas"))
        return false;
    struct slice_option display =
        scroll_bounds_stacks_word(attrs, fixed, TEXT("display"), GENERATED_STYLE_ID_DISPLAY, TEXT("block"));
    if (!display.some || slice_in(display.value, "grid", "inline-grid"))
        return false;
    if (slice_in(display.value, "flex", "inline-flex")) {
        struct slice_option direction = scroll_bounds_stacks_word(
            attrs, fixed, TEXT("flex-direction"), GENERATED_STYLE_ID_FLEX_DIRECTION, TEXT("row"));
        return direction.some && slice_starts(direction.value, TEXT("column"));
    }
    return true;
}

// scroll_bounds.rs:232-252
bool scroll_bounds_flex_bounds(struct ast_attr_list attrs) {
    struct f64_option grow = {true, 0.0};
    struct slice_option basis = {true, TEXT("auto")};
    EACH (a, attrs) {
        if (slice_is(a->name, "flex")) {
            struct f64_f64_slice_triple_option parts = values_flex_longhands(&a->value);
            grow = (struct f64_option){parts.some, parts.value.first};
            basis = (struct slice_option){parts.some, parts.value.third};
        } else if (slice_is(a->name, "flex-grow")) {
            grow = values_numeric_literal(&a->value);
        } else if (slice_is(a->name, "flex-basis")) {
            if (a->value.kind == EXPR_STR) {
                basis = (struct slice_option){true, a->value.str.text};
            } else {
                struct f64_option n = values_numeric_literal(&a->value);
                basis = (struct slice_option){n.some, n.some ? format("{}px", n.value) : TEXT("")};
            }
        }
    }
    return (!grow.some || grow.value > 0.0) || (!basis.some || values_flex_basis_bounds(basis.value));
}

// scroll_bounds.rs:255-267
bool scroll_bounds_insets_bound(struct ast_attr_list attrs, bool include_inline) {
    const struct ast_attr *position = scroll_bounds_last_attr(attrs, TEXT("position"));
    bool positioned = position
                      && !(position->value.kind == EXPR_STR
                           && slice_in(position->value.str.text, "static", "relative", "sticky"));
    bool block = (scroll_bounds_has_attr(attrs, TEXT("top"))
                  || scroll_bounds_has_attr(attrs, TEXT("inset-block-start")))
                 && (scroll_bounds_has_attr(attrs, TEXT("bottom"))
                     || scroll_bounds_has_attr(attrs, TEXT("inset-block-end")));
    bool inline_ =
        include_inline
        && ((scroll_bounds_has_attr(attrs, TEXT("left")) && scroll_bounds_has_attr(attrs, TEXT("right")))
            || (scroll_bounds_has_attr(attrs, TEXT("inset-inline-start"))
                && scroll_bounds_has_attr(attrs, TEXT("inset-inline-end"))));
    return positioned && (scroll_bounds_has_attr(attrs, TEXT("inset")) || block || inline_);
}

// scroll_bounds.rs:271-277
// A width with an `aspect-ratio` gives the box its height (CSS Box Sizing 4 §5.1).
static bool scroll_bounds_aspect_bounds(struct ast_attr_list attrs) {
    const struct ast_attr *ratio = scroll_bounds_last_attr(attrs, TEXT("aspect-ratio"));
    const struct ast_attr *width = scroll_bounds_last_attr(attrs, TEXT("width"));
    return ratio && !scroll_bounds_is_keyword(&ratio->value, TEXT("auto")) && width
           && !scroll_bounds_is_keyword(&width->value, TEXT("auto"));
}

// scroll_bounds.rs:284-298
// A shrinking flex item with a zero minimum fits a bounded flex column. Its shrink is the
// `flex-shrink` longhand's, or else the `flex` shorthand's (`flex="none"` does not shrink). A
// scroll container's automatic minimum is zero (CSS Flexbox 1 §4.5), so for one (`scroller`) an
// unwritten `min-height` is zero too.
static bool scroll_bounds_shrinking_scroll(struct ast_attr_list attrs, bool bounded_column, bool scroller) {
    bool shrinks = true;
    const struct ast_attr *row = scroll_bounds_last_attr(attrs, TEXT("flex-shrink"));
    if (row) {
        struct f64_option shrink = values_numeric_literal(&row->value);
        shrinks = !shrink.some || shrink.value > 0.0;
    } else if ((row = scroll_bounds_last_attr(attrs, TEXT("flex")))) {
        struct f64_f64_slice_triple_option parts = values_flex_longhands(&row->value);
        shrinks = !parts.some || parts.value.second > 0.0;
    }
    bool min_zero = scroller;
    row = scroll_bounds_last_attr(attrs, TEXT("min-height"));
    if (row) {
        struct f64_option min = values_numeric_literal(&row->value);
        min_zero = min.some && min.value == 0.0;
    }
    return bounded_column && min_zero && shrinks;
}

// scroll_bounds.rs:300-316
static bool scroll_bounds_bounded_column(struct slice tag, struct ast_attr_list attrs, bool inherited) {
    bool column_tag = slice_is(tag, "column") || slice_is(tag, "button");
    struct slice_option display = scroll_bounds_text_row(attrs, TEXT("display"));
    struct slice_option direction = scroll_bounds_text_row(attrs, TEXT("flex-direction"));
    bool column = (display.some ? slice_equal(display.value, TEXT("flex")) : column_tag)
                  && (direction.some ? slice_starts(direction.value, TEXT("column")) : column_tag);
    return column
           && (scroll_bounds_has_height_limit(attrs)
               || scroll_bounds_shrinking_scroll(attrs, inherited, slice_is(tag, "scroll")));
}
