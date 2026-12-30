// contract/lower/src/tables.rs
#include "lower.h"

static struct slice tables_content_id(struct slice tag);
static bool tables_holds_row(const struct ast_node *n);

// tables.rs:16-39
struct tag tables_tag(struct slice name) {
    static const struct generated_style_id_slice_pair CENTRED[] = {
        {GENERATED_STYLE_ID_TEXT_ALIGN, TEXT("center")}};
    static const struct generated_style_id_slice_pair HEADER[] = {
        {GENERATED_STYLE_ID_FONT_WEIGHT, TEXT("700")},
        {GENERATED_STYLE_ID_TEXT_ALIGN, TEXT("center")},
    };
    struct tag out = {.node_type = GENERATED_NODE_TYPE_VIEW};
    if (slice_is(name, "th"))
        out.fixed_styles = (struct generated_style_id_slice_pair_list){(void *)HEADER, 2, 0};
    else if (slice_is(name, "caption"))
        out.fixed_styles = (struct generated_style_id_slice_pair_list){(void *)CENTRED, 1, 0};
    struct slice semantic =
        slice_in(name, "table", "caption", "thead", "tbody", "tfoot", "tr", "th", "td", "dl", "dt")
            ? name
            : TEXT("dd");
    PUSH(&out.fixed_props, {GENERATED_PROP_ID_SEMANTIC_TAG, semantic});
    return out;
}

// tables.rs:43-54
struct slice_list_slice_pair_option tables_belongs(struct slice tag) {
    if (slice_in(tag, "caption", "thead", "tbody", "tfoot"))
        return (struct slice_list_slice_pair_option){
            true, {LIST_OF(struct slice_list, TEXT("table")), TEXT("a `table`")}};
    if (slice_is(tag, "tr"))
        return (struct slice_list_slice_pair_option){
            true,
            {LIST_OF(struct slice_list, TEXT("table"), TEXT("thead"), TEXT("tbody"), TEXT("tfoot")),
             TEXT("a `table`, `thead`, `tbody` or `tfoot`")}};
    if (slice_in(tag, "th", "td"))
        return (struct slice_list_slice_pair_option){
            true, {LIST_OF(struct slice_list, TEXT("tr")), TEXT("a `tr`")}};
    if (slice_in(tag, "dt", "dd"))
        return (struct slice_list_slice_pair_option){
            true, {LIST_OF(struct slice_list, TEXT("dl")), TEXT("a `dl`")}};
    return (struct slice_list_slice_pair_option){};
}

// tables.rs:57-71
struct slice_list_slice_pair_option tables_holds(struct slice parent) {
    if (slice_is(parent, "table"))
        return (struct slice_list_slice_pair_option){
            true,
            {LIST_OF(struct slice_list, TEXT("caption"), TEXT("thead"), TEXT("tbody"), TEXT("tfoot"),
                     TEXT("tr")),
             TEXT("`caption`, `thead`, `tbody`, `tfoot` and `tr`")}};
    if (slice_in(parent, "thead", "tbody", "tfoot"))
        return (struct slice_list_slice_pair_option){true,
                                                     {LIST_OF(struct slice_list, TEXT("tr")), TEXT("`tr`s")}};
    if (slice_is(parent, "tr"))
        return (struct slice_list_slice_pair_option){
            true, {LIST_OF(struct slice_list, TEXT("th"), TEXT("td")), TEXT("`th` and `td`")}};
    if (slice_is(parent, "dl"))
        return (struct slice_list_slice_pair_option){
            true,
            {LIST_OF(struct slice_list, TEXT("dt"), TEXT("dd"), TEXT("view"), TEXT("column"), TEXT("row")),
             TEXT("groups of `dt` then `dd`, or a `view`, `column` or `row` around each group")}};
    return (struct slice_list_slice_pair_option){};
}

// tables.rs:74-76
bool tables_is_div(struct slice tag) {
    return slice_in(tag, "view", "column", "row");
}

// tables.rs:78-84
static struct slice tables_content_id(struct slice tag) {
    if (slice_in(tag, "dl", "dt", "dd"))
        return TEXT("lower-dl-content");
    return TEXT("lower-table-content");
}

// tables.rs:89-138
bool lower_tables_check(struct slice tag, struct slice_option parent, bool in_dl_group,
                        struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span,
                        struct lower_error *error) {
    if (in_dl_group) {
        if (!slice_in(tag, "dt", "dd"))
            return error_err(TEXT("lower-dl-content"),
                             format("a `{}` in a `dl` holds one group, `dt` then `dd`, not `{}`",
                                    parent.some ? parent.value : TEXT("view"), tag),
                             span, error);
    } else {
        struct slice_list_slice_pair_option belongs = tables_belongs(tag);
        if (belongs.some && !(parent.some && slice_list_has(belongs.value.first, parent.value)))
            return error_err(tables_content_id(tag), format("`{}` belongs in {}", tag, belongs.value.second),
                             span, error);
    }
    if (parent.some) {
        struct slice_list_slice_pair_option holds = tables_holds(parent.value);
        if (holds.some && !slice_list_has(holds.value.first, tag)) {
            struct slice remedy = TEXT("");
            if (slice_is(parent.value, "dl") && slice_is(tag, "link"))
                remedy = TEXT(": put the `link` around a `dl` of its own");
            return error_err(
                tables_content_id(parent.value),
                format("a `{}` holds {}, not `{}`{}", parent.value, holds.value.second, tag, remedy), span,
                error);
        }
    }
    EACH (a, attrs) {
        TRY(tables_attribute(tag, a, error));
    }
    if (slice_is(tag, "dl")) {
        TRY(tables_divided(children, error));
        TRY(tables_grouped(children, error));
    }
    if (parent.some && slice_is(parent.value, "dl") && tables_is_div(tag))
        TRY(tables_grouped(children, error));
    return true;
}

// tables.rs:143-185
bool tables_attribute(struct slice tag, const struct ast_attr *a, struct lower_error *error) {
    if (slice_is(a->name, "scope")) {
        if (!slice_is(tag, "th"))
            return error_err(TEXT("lower-attr-tag"), TEXT("`scope` belongs to `th`"), a->span, error);
        if ((a->value.kind == EXPR_STR && !slice_in(a->value.str.text, "col", "row"))
            || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_BOOL)
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`scope` takes \"col\" (the header of its column) or \"row\" (of its row)"),
                             a->span, error);
        return true;
    }
    double least, most;
    struct slice said;
    if (slice_is(a->name, "colspan")) {
        least = 1.0;
        most = 1000.0;
        said = TEXT("columns from 1");
    } else if (slice_is(a->name, "rowspan")) {
        least = 0.0;
        most = 65534.0;
        said = TEXT("rows from 0 (the rest of its row group)");
    } else {
        return true;
    }
    if (!slice_in(tag, "th", "td"))
        return error_err(TEXT("lower-attr-tag"), format("`{}` belongs to `th` or `td`", a->name), a->span,
                         error);
    if (a->value.kind == EXPR_NUMBER) {
        double n = a->value.number.value;
        if (n - trunc(n) == 0.0 && least <= n && n <= most)
            return true;
    }
    if (a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_STR || a->value.kind == EXPR_BOOL)
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}` is a whole number of {} to {} (HTML's limit), written as a number: `{}=2`", a->name,
                   said, most, a->name),
            a->span, error);
    return true;
}

// tables.rs:195-202
struct ast_node_list_option tables_implied_bodies(struct slice tag, struct ast_node_list children,
                                                  struct syntax_span span, uint32_t instance) {
    if (!slice_is(tag, "table"))
        return (struct ast_node_list_option){};
    EACH (child, children)
        if (tables_holds_row(child))
            return (struct ast_node_list_option){true, tables_bodies(children, span, instance)};
    return (struct ast_node_list_option){};
}

// The run of rows as one `tbody` at the table's place in the source.
static struct ast_node tables_tbody(struct ast_node_list children, struct syntax_span span,
                                    uint32_t instance) {
    return (struct ast_node){
        .kind = AST_NODE_ELEMENT,
        .element = {.tag = TEXT("tbody"), .children = children, .span = span, .instance = instance}};
}

// tables.rs:204-275
struct ast_node_list tables_bodies(struct ast_node_list children, struct syntax_span span,
                                   uint32_t instance) {
    struct ast_node_list out = {};
    struct ast_node_list run = {};
    EACH (c, children) {
        if (tables_rows(c)) {
            PUSH(&run, ast_node_clone(c));
            continue;
        }
        if (run.count) {
            struct ast_node body = tables_tbody(TAKE(&run), span, instance);
            PUSH(&out, body);
        }
        switch (c->kind) {
        case AST_NODE_WHEN: {
            struct ast_node node = {.kind = AST_NODE_WHEN,
                                    .when = {.tag = c->when.tag,
                                             .cond = expr_clone(&c->when.cond),
                                             .then = tables_bodies(c->when.then, span, instance),
                                             .otherwise = tables_bodies(c->when.otherwise, span, instance),
                                             .span = c->when.span}};
            PUSH(&out, node);
            break;
        }
        case AST_NODE_EACH: {
            struct ast_node node = {.kind = AST_NODE_EACH,
                                    .each = {.tag = c->each.tag,
                                             .var = c->each.var,
                                             .index = c->each.index,
                                             .list = expr_clone(&c->each.list),
                                             .key = expr_clone(&c->each.key),
                                             .body = tables_bodies(c->each.body, span, instance),
                                             .span = c->each.span}};
            PUSH(&out, node);
            break;
        }
        case AST_NODE_MATCH: {
            struct ast_node node = {
                .kind = AST_NODE_MATCH,
                .match = {.tag = c->match.tag,
                          .subject = expr_clone(&c->match.subject),
                          .some = {c->match.some.first, tables_bodies(c->match.some.second, span, instance)},
                          .none = tables_bodies(c->match.none, span, instance),
                          .span = c->match.span}};
            PUSH(&out, node);
            break;
        }
        default:
            PUSH(&out, ast_node_clone(c));
            break;
        }
    }
    if (run.count) {
        struct ast_node body = tables_tbody(run, span, instance);
        PUSH(&out, body);
    }
    return out;
}

// tables.rs:278-284
// Whether `n` is a `tr` or makes one in some branch.
static bool tables_holds_row(const struct ast_node *n) {
    switch (n->kind) {
    case AST_NODE_ELEMENT:
        return slice_is(n->element.tag, "tr");
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return false;
    default:
        break;
    }
    struct ast_node_ref_list kids = ast_node_children(n);
    for (uint32_t i = 0; i < kids.count; i++)
        if (tables_holds_row(kids.at[i]))
            return true;
    return false;
}

// tables.rs:288-294
bool tables_rows(const struct ast_node *n) {
    switch (n->kind) {
    case AST_NODE_ELEMENT:
        return slice_is(n->element.tag, "tr");
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return false;
    default:
        break;
    }
    struct ast_node_ref_list kids = ast_node_children(n);
    for (uint32_t i = 0; i < kids.count; i++)
        if (!tables_rows(kids.at[i]))
            return false;
    return true;
}

// tables.rs:297-314
bool tables_divided(struct ast_node_list children, struct lower_error *error) {
    bool any_div = false;
    EACH (n, children)
        if (n->kind == AST_NODE_ELEMENT && tables_is_div(n->element.tag))
            any_div = true;
    if (!any_div)
        return true;
    EACH (n, children)
        if (n->kind == AST_NODE_ELEMENT && !tables_is_div(n->element.tag))
            return error_err(TEXT("lower-dl-content"),
                             format("a `dl` whose groups are each in a `view`, `column` or `row` holds no "
                                    "bare `{}`: put it in a group too",
                                    n->element.tag),
                             n->element.span, error);
    return true;
}

// tables.rs:321-343
bool tables_grouped(struct ast_node_list children, struct lower_error *error) {
    const struct ast_node *first = FIRST(children);
    if (first && first->kind == AST_NODE_ELEMENT && slice_is(first->element.tag, "dd"))
        return error_err(TEXT("lower-dl-content"),
                         TEXT("a `dl`'s first group starts with its `dt`: each group is one or more `dt` "
                              "(the terms) then one or more `dd` (their descriptions)"),
                         first->element.span, error);
    const struct ast_node *last = LAST(children);
    if (last && last->kind == AST_NODE_ELEMENT && slice_is(last->element.tag, "dt"))
        return error_err(TEXT("lower-dl-content"),
                         TEXT("a `dt` is followed by its `dd`: each group in a `dl` is one or more `dt` then "
                              "one or more `dd`"),
                         last->element.span, error);
    return true;
}
