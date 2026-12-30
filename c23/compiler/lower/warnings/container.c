// contract/lower/src/warnings/container.rs
#include "../lower.h"

static const struct slice FLEX_1[] = {TEXT("flex-direction"), TEXT("flex-wrap")};
static const struct slice_list FLEX = {(void *)FLEX_1, 2, 0};
static const struct slice GRID_1[] = {TEXT("grid-template-columns"), TEXT("grid-template-rows"),
                                      TEXT("grid-auto-flow")};
static const struct slice_list GRID = {(void *)GRID_1, 3, 0};
static const struct slice BOTH_1[] = {
    TEXT("align-items"), TEXT("justify-content"), TEXT("gap"), TEXT("row-gap"), TEXT("column-gap"),
};
const struct slice_list BOTH = {(void *)BOTH_1, 5, 0};

static bool container_auto_width(struct slice value);
static bool container_block_tag(struct slice tag);
static struct slice_option_option container_block_display(struct slice tag, struct ast_attr_ref_list rows);

// container.rs:48-64
bool container_bare(struct ast_attr_ref_list rows) {
    const struct ast_attr *appearance = width_last(rows, TEXT("appearance"));
    if (appearance && appearance->value.kind == EXPR_STR) {
        if (slice_is(appearance->value.str.text, "auto"))
            return false;
        if (slice_is(appearance->value.str.text, "none"))
            return true;
    }
    EACH (a, rows)
        EACH (id, valued_rows(*a))
            if (fields_disables(*id))
                return true;
    return false;
}

// container.rs:66-74
static bool container_auto_width(struct slice value) {
    return slice_equal_ignore_case(slice_trim_of(value, TEXT("\t\n\f\r ")), TEXT("auto"))
           || style_value_text_unsets(value, GENERATED_STYLE_ID_COLUMN_WIDTH);
}

// container.rs:76-97
bool container_multicol(struct ast_attr_ref_list rows) {
    bool width = false, count = false;
    EACH (r, rows) {
        const struct ast_attr *row = *r;
        if (slice_is(row->name, "columns")) {
            struct expr part = {};
            struct lower_error ignored = {};
            bool ok = shorthands_component(&row->value, TEXT("columns"), 0, &part, &ignored);
            width = !(ok && part.kind == EXPR_STR && container_auto_width(part.str.text));
            ok = shorthands_component(&row->value, TEXT("columns"), 1, &part, &ignored);
            count = !(ok && part.kind == EXPR_NUMBER && part.number.value == 0.0);
        } else if (slice_is(row->name, "column-width")) {
            width = !(row->value.kind == EXPR_STR && container_auto_width(row->value.str.text));
        } else if (slice_is(row->name, "column-count")) {
            struct expr part = {};
            struct lower_error ignored = {};
            bool ok = shorthands_component(&row->value, TEXT("column-count"), 0, &part, &ignored);
            count = !(ok && part.kind == EXPR_NUMBER && part.number.value == 0.0);
        }
    }
    return width || count;
}

// container.rs:101-104
// The tags that are a block box unless they say otherwise: the plain boxes, `scroll`, and the
// pressables (`tags.rs`'s `button`).
static bool container_block_tag(struct slice tag) {
    return (slice_list_has(WARNINGS_BOXES, tag) && !slice_in(tag, "row", "column"))
           || slice_in(tag, "scroll", "button", "link");
}

// container.rs:106-114
void container_flex_on_block(struct ast_node_list view, struct style_decl_list styles,
                             struct lower_error_list *out) {
    struct u32_u32_u32_u32_tuple_set seen = {};
    struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map aligned = {};
    container_walk(view, styles, (struct slice_option){}, &seen, &aligned, out);
    // A component can be a flex item in one use and a block's child in another.
    EACH (e, aligned) {
        if (e->value.second.some) {
            struct lower_error_option error = container_align_self(e->value.first, e->value.second.value);
            if (error.some)
                PUSH(out, error.value);
        }
    }
}

// container.rs:120-160
void container_walk(struct ast_node_list nodes, struct style_decl_list styles, struct slice_option block,
                    struct u32_u32_u32_u32_tuple_set *seen,
                    struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map *aligned,
                    struct lower_error_list *out) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT) {
            EACH (list, ast_node_child_lists(node))
                container_walk(*list, styles, block, seen, aligned, out);
            continue;
        }
        struct slice_option inner = {};
        struct ast_attr_ref_list_option all = width_rows(node->element.attrs, styles);
        if (all.some) {
            container_check(node->element.tag, all.value, node->element.span, seen, out);
            const struct ast_attr *row = width_last(all.value, TEXT("align-self"));
            if (row && row->written) {
                struct u32_u32_u32_triple at = {row->span.source_id, row->span.line, row->span.col};
                bool fresh = false;
                struct ast_attr_ref_slice_option_pair *known =
                    u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map_entry(aligned, at, &fresh);
                struct slice_option parent = container_in_flow(all.value) ? block : (struct slice_option){};
                if (fresh)
                    *known = (struct ast_attr_ref_slice_option_pair){row, parent};
                known->second = known->second.some ? parent : (struct slice_option){};
            }
            if (container_block_display(node->element.tag, all.value).some)
                inner = (struct slice_option){true, node->element.tag};
            if (slice_is(node->element.tag, "button") && container_bare(all.value)
                && container_stacks(all.value, node->element.children, styles))
                container_stacked(node->element.span, seen, out);
        }
        container_walk(node->element.children, styles, inner, seen, aligned, out);
    }
}

// container.rs:163-172
// The written `display` of a box that is certainly a block, or `None` in it for its tag's.
static struct slice_option_option container_block_display(struct slice tag, struct ast_attr_ref_list rows) {
    if (!container_block_tag(tag) || (slice_is(tag, "button") && !container_bare(rows)))
        return (struct slice_option_option){};
    const struct ast_attr *display = width_last(rows, TEXT("display"));
    if (!display)
        return (struct slice_option_option){true, {}};
    if (display->value.kind == EXPR_STR && slice_equal(slice_trim(display->value.str.text), TEXT("block")))
        return (struct slice_option_option){true, {true, TEXT("block")}};
    return (struct slice_option_option){};
}

// container.rs:174-180
bool container_in_flow(struct ast_attr_ref_list rows) {
    const struct ast_attr *position = width_last(rows, TEXT("position"));
    if (!position)
        return true;
    if (position->value.kind != EXPR_STR)
        return false;
    return slice_in(slice_trim(position->value.str.text), "static", "relative", "sticky");
}

// container.rs:182-199
struct lower_error_option container_align_self(const struct ast_attr *row, struct slice parent) {
    if (row->value.kind != EXPR_STR)
        return (struct lower_error_option){};
    struct slice value = slice_trim(row->value.str.text);
    struct slice fix;
    if (slice_in(value, "auto", "normal", "stretch"))
        return (struct lower_error_option){};
    if (slice_is(value, "center"))
        fix = TEXT("To center this box, write `margin-left=\"auto\" margin-right=\"auto\"`");
    else if (slice_in(value, "end", "flex-end", "self-end"))
        fix = TEXT("To put this box at the end, write `margin-left=\"auto\"`");
    else
        fix = TEXT("To make this box only as wide as its content, write `width=\"fit-content\"`");
    return (struct lower_error_option){
        true,
        {TEXT("lower-align-self-on-block"),
         format(
             "`align-self` does nothing here: the `{}` around this box is `display: block`, as in CSS, and "
             "`align-self` places a child of a `row`, a `column` or a grid only. {} in place of `align-self`",
             parent, fix),
         row->span}};
}

// container.rs:201-230
void container_check(struct slice tag, struct ast_attr_ref_list rows, struct syntax_span span,
                     struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out) {
    struct slice_option_option display = container_block_display(tag, rows);
    if (!display.some)
        return;
    bool columns = container_multicol(rows);
    struct slice_list named = {};
    EACH (r, rows) {
        const struct ast_attr *a = *r;
        if (!a->written)
            continue;
        bool container =
            slice_list_has(FLEX, a->name) || slice_list_has(GRID, a->name) || slice_list_has(BOTH, a->name);
        bool multicol = columns && slice_in(a->name, "gap", "column-gap", "row-gap", "justify-content");
        if (container && !multicol && !slice_list_has(named, a->name))
            PUSH(&named, a->name);
    }
    if (!named.count
        || !u32_u32_u32_u32_tuple_set_add(
            seen, (struct u32_u32_u32_u32_tuple){span.source_id, span.line, span.col, span.end_col}))
        return;
    PUSH(out, ((struct lower_error){TEXT("lower-flex-on-block"), container_message(tag, display.value, named),
                                    span}));
}

// container.rs:234-271
bool container_stacks(struct ast_attr_ref_list button, struct ast_node_list children,
                      struct style_decl_list styles) {
    if (width_last(button, TEXT("display")) || width_last(button, TEXT("text-align"))
        || width_last(button, TEXT("columns")) || width_last(button, TEXT("column-count"))
        || width_last(button, TEXT("column-width")))
        return false;
    bool icon = false, label = false;
    EACH (child, children) {
        if (child->kind != AST_NODE_ELEMENT)
            return false;
        struct ast_attr_ref_list_option own = width_rows(child->element.attrs, styles);
        if (!own.some)
            return false;
        bool placed = false;
        EACH (r, own.value) {
            const struct ast_attr *a = *r;
            if (slice_in(a->name, "position", "display", "float") || slice_starts(a->name, TEXT("margin"))
                || slice_starts(a->name, TEXT("inset"))) {
                placed = true;
                break;
            }
        }
        if (placed)
            return false;
        // A picture as wide as the button has no edge to stand at.
        const struct ast_attr *width = width_last(own.value, TEXT("width"));
        bool sized = width && width->value.kind == EXPR_NUMBER;
        if (slice_in(child->element.tag, "svg", "image") && sized)
            icon = true;
        else if (slice_is(child->element.tag, "text"))
            label = true;
        else
            return false;
    }
    return icon && label;
}

// container.rs:273-282
void container_stacked(struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen,
                       struct lower_error_list *out) {
    if (!u32_u32_u32_u32_tuple_set_add(
            seen, (struct u32_u32_u32_u32_tuple){span.source_id, span.line, span.col, span.end_col}))
        return;
    PUSH(out,
         ((struct lower_error){
             TEXT("lower-button-stacks"),
             TEXT("this `button` stacks its children, so the icon is on a line of its own and not beside the "
                  "text; "
                  "the native hosts put it at the left edge. Write `display=\"flex\" align-items=\"center\" "
                  "justify-content=\"center\" gap=8` on the `button` to put them side by side, and "
                  "`flex-direction=\"column\"` as well to centre the icon over the text"),
             span}));
}

// container.rs:284-303
struct slice container_message(struct slice tag, struct slice_option display, struct slice_list named) {
    if (!named.count)
        UNREACHABLE("a flex container message names a property");
    struct slice_list ticked = {};
    EACH (n, named)
        PUSH(&ticked, format("`{}`", *n));
    struct slice last = ticked.at[ticked.count - 1];
    struct slice list = last, verb = TEXT("does");
    if (ticked.count > 1) {
        list = format("{} and {}", slice_join(SUBLIST(ticked, 0, ticked.count - 1), TEXT(", ")), last);
        verb = TEXT("do");
    }
    bool grid = true;
    EACH (n, named)
        grid = grid && slice_list_has(GRID, *n);
    struct slice fix;
    if (grid)
        fix = TEXT("write `display=\"grid\"`");
    else if (!display.some && slice_in(tag, "view", "box"))
        fix = format("write `column` (children stacked) or `row` in place of `{}`, or `display=\"flex\"` (a "
                     "row unless `flex-direction` says otherwise)",
                     tag);
    else if (slice_is(tag, "button"))
        fix = TEXT("write `display=\"flex\"` (a row unless `flex-direction` says otherwise), and "
                   "`text-align=\"left\"` where its text should not be centred, as a button's is");
    else
        fix = TEXT(
            "write `display=\"flex\"` (a row unless `flex-direction` says otherwise) or `display=\"grid\"`");
    struct slice shown = display.some ? display.value : TEXT("block");
    return format("{} {} nothing on this `{}`: it is `display: {}`, as in CSS, and they lay out the children "
                  "of a flex or grid container only; {}",
                  list, verb, tag, shown, fix);
}
