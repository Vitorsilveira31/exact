// contract/syntax/src/normalize_vnext/view.rs
#include "../syntax.h"

enum : size_t { MAIN = 0 };
enum : size_t { STICKY = 3 };
enum : size_t { LOADING = 4 };
enum : size_t { ERROR = 5 };
enum : size_t { FOOTER = 6 };

static struct expr_option view_find_each_list(struct ast_node_list nodes);
static bool view_split_list_sections(struct ast_attr_list list_attrs, struct ast_node_list children,
                                     struct syntax_span span, struct list_sections *out,
                                     struct syntax_error *error);
static struct ast_node view_join_list_sections(struct list_sections sections, struct expr_option empty_list,
                                               struct syntax_span span, uint32_t instance);

// Whether one of the expressions mentions `target` free.
static bool view_any_mentions_free(struct expr_list list, struct slice target) {
    EACH (e, list)
        if (view_expr_mentions_free(e, target))
            return true;
    return false;
}

// view.rs:507-518
void view_wrap_let_in_expr(struct expr *expr, struct slice name, const struct expr *val,
                           struct syntax_span span) {
    if (!view_expr_mentions_free(expr, name))
        return;
    struct expr body = REPLACE(expr, (struct expr){EXPR_NONE, .none = span});
    *expr = (struct expr){EXPR_LET, .let = {name, BOX(expr_clone(val)), BOX(body), span}};
}

// view.rs:520-584
bool view_expr_mentions_free(const struct expr *expr, struct slice target) {
    switch (expr->kind) {
    case EXPR_IDENT:
        return slice_equal(expr->ident.name, target);
    case EXPR_MEMBER:
        return view_expr_mentions_free(expr->member.base, target);
    case EXPR_CALL:
        return view_any_mentions_free(expr->call.args, target);
    case EXPR_LIST:
        return view_any_mentions_free(expr->list.items, target);
    case EXPR_ENUM_VARIANT:
        return view_any_mentions_free(expr->enum_variant.args, target);
    case EXPR_RECORD_UPDATE:
        return view_expr_mentions_free(expr->record_update.base, target)
               || view_any_mentions_free(expr->record_update.fields, target);
    case EXPR_TEMPLATE:
        EACH (part, expr->template.parts)
            if (part->kind == TEMPLATE_PART_EXPR && view_expr_mentions_free(&part->expr, target))
                return true;
        return false;
    case EXPR_SOME:
        return view_expr_mentions_free(expr->some.value, target);
    case EXPR_UNARY:
        return view_expr_mentions_free(expr->unary.operand, target);
    case EXPR_NAMED_ARG:
        return view_expr_mentions_free(expr->named_arg.value, target);
    case EXPR_OUTCOME_IS:
        return view_expr_mentions_free(expr->outcome_is.subject, target);
    case EXPR_PARSE_ID:
        return view_expr_mentions_free(expr->parse_id.expr, target);
    case EXPR_TYPED:
        return view_expr_mentions_free(expr->typed.value, target);
    case EXPR_BINARY:
        return view_expr_mentions_free(expr->binary.left, target)
               || view_expr_mentions_free(expr->binary.right, target);
    case EXPR_TERNARY:
        return view_expr_mentions_free(expr->ternary.condition, target)
               || view_expr_mentions_free(expr->ternary.yes, target)
               || view_expr_mentions_free(expr->ternary.no, target);
    case EXPR_MATCH:
        return view_expr_mentions_free(expr->match.subject, target)
               || (!slice_equal(expr->match.var, target) && view_expr_mentions_free(expr->match.some, target))
               || view_expr_mentions_free(expr->match.none, target);
    case EXPR_ENUM_MATCH: {
        if (view_expr_mentions_free(expr->enum_match.subject, target))
            return true;
        const struct outcome_subject *outcome = expr->enum_match.outcome;
        if (outcome && outcome->gate && view_expr_mentions_free(outcome->gate, target))
            return true;
        EACH (arm, expr->enum_match.arms) {
            bool bound = false;
            EACH (name, match_pattern_bindings(&arm->pattern))
                bound |= slice_equal(*name, target);
            if (!bound && view_expr_mentions_free(&arm->body, target))
                return true;
        }
        return false;
    }
    case EXPR_ARROW: {
        bool bound = false;
        EACH (param, expr->arrow.params)
            bound |= slice_equal(*param, target);
        return !bound && view_expr_mentions_free(expr->arrow.body, target);
    }
    case EXPR_LET:
        return view_expr_mentions_free(expr->let.value, target)
               || (!slice_equal(expr->let.name, target) && view_expr_mentions_free(expr->let.body, target));
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        return false;
    }
    UNREACHABLE("every expression kind is matched");
}

// view.rs:587-618
// The `@empty` condition runs outside the rows. Keep the bindings the first loop's list reads.
static struct expr_option view_find_each_list(struct ast_node_list nodes) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_EACH:
            return (struct expr_option){true, expr_clone(&n->each.list)};
        case AST_NODE_LET: {
            struct expr_option list = view_find_each_list(n->let.body);
            if (list.some) {
                view_wrap_let_in_expr(&list.value, n->let.name, &n->let.value, n->let.span);
                return list;
            }
            break;
        }
        case AST_NODE_WITH_STYLE: {
            struct expr_option list = view_find_each_list(n->with_style.body);
            if (list.some)
                return list;
            break;
        }
        case AST_NODE_WHEN: {
            struct expr_option list = view_find_each_list(n->when.then);
            if (!list.some)
                list = view_find_each_list(n->when.otherwise);
            if (list.some)
                return list;
            break;
        }
        default:
            break;
        }
    }
    return (struct expr_option){};
}

// view.rs:648-663
bool view_lower_list_sections(struct ast_attr_list list_attrs, struct ast_node_list children,
                              struct syntax_span span, uint32_t instance, struct slice_style_decl_map styles,
                              struct ast_node *out, struct syntax_error *error) {
    struct list_sections sections = {};
    if (!view_split_list_sections(list_attrs, children, span, &sections, error))
        return false;
    if (!view_normalize(&sections.bodies.at[MAIN], styles, error))
        return false;
    struct expr_syntax_error_result_option taken = TAKE(&sections.empty_list);
    struct expr_option empty_list = {};
    if (taken.some) {
        if (!taken.value.ok) {
            *error = taken.value.error;
            return false;
        }
        empty_list = (struct expr_option){true, taken.value.value};
    }
    for (size_t i = MAIN + 1; i < sizeof sections.bodies.at / sizeof *sections.bodies.at; i++)
        if (!view_normalize(&sections.bodies.at[i], styles, error))
            return false;
    *out = view_join_list_sections(sections, empty_list, span, instance);
    return true;
}

// view.rs:666-827
static bool view_split_list_sections(struct ast_attr_list list_attrs, struct ast_node_list children,
                                     struct syntax_span span, struct list_sections *out,
                                     struct syntax_error *error) {
    struct ast_node_list_x7 bodies = {};
    // The section that gave each group its first node; for `@empty`, the last section.
    struct syntax_span spans[7] = {span, span, span, span, span, span, span};
    const struct ast_node *grid_section = nullptr;

    EACH (ch, children) {
        if (ch->kind != AST_NODE_SECTION) {
            PUSH(&bodies.at[MAIN], *ch);
            continue;
        }
        struct slice name = ch->section.name;
        if (slice_is(name, "grid")) {
            grid_section = ch;
            continue;
        }
        size_t group = MAIN;
        if (slice_is(name, "header"))
            group = VIEW_HEADER;
        else if (slice_is(name, "sticky"))
            group = STICKY;
        else if (slice_in(name, "loading", "loading-more"))
            group = LOADING;
        else if (slice_in(name, "error", "error-more"))
            group = ERROR;
        else if (slice_is(name, "footer"))
            group = FOOTER;
        else if (slice_is(name, "empty"))
            group = VIEW_EMPTY;
        struct ast_node_list body = ch->section.body;
        if (ch->section.when.some) {
            struct ast_node guarded = {
                AST_NODE_WHEN,
                .when = {.tag = 0, .cond = ch->section.when.value, .then = body, .span = ch->section.span}};
            body = LIST_OF(struct ast_node_list, guarded);
        }
        if (group == VIEW_EMPTY || !bodies.at[group].count)
            spans[group] = ch->section.span;
        EXTEND(&bodies.at[group], body);
    }

    bool virtualized = false;
    EACH (attr, list_attrs) {
        if (slice_is(attr->name, "virtualized") && attr->value.kind == EXPR_BOOL && attr->value.bool_.value) {
            virtualized = true;
            break;
        }
    }

    if (virtualized) {
        if (grid_section) {
            *error = (struct syntax_error){TEXT("lower-grid-virtualized"),
                                           TEXT("`@grid` cannot be combined with `virtualized=true`: remove "
                                                "`virtualized=true` for a CSS grid "
                                                "scroller"),
                                           grid_section->section.span};
            return false;
        }
        const size_t non_rows[] = {VIEW_HEADER, STICKY, FOOTER, LOADING, ERROR};
        for (size_t i = 0; i < sizeof non_rows / sizeof *non_rows; i++) {
            if (!bodies.at[non_rows[i]].count)
                continue;
            *error = (struct syntax_error){
                TEXT("lower-virtualized-list-slot"),
                TEXT("`virtualized=true` `list` only accepts `@rows` and `@empty`; place headers, sticky "
                     "bars, or "
                     "footers outside the virtualized `list` or omit `virtualized=true`"),
                spans[non_rows[i]]};
            return false;
        }
    }

    // Non-virtualized `@grid`: a CSS grid box replaces the rows.
    struct ast_attr_list_expr_option_syntax_span_triple_option grid = {};
    if (grid_section) {
        struct ast_attr_list grid_attrs = grid_section->section.attrs;
        struct syntax_span grid_span = grid_section->section.span;
        EACH (attr, list_attrs) {
            if (slice_in(attr->name, "reachend", "reach-margin")) {
                *error = (struct syntax_error){
                    TEXT("lower-grid-reachend"),
                    format("`{}` is not supported on a non-virtualized `@grid` list; "
                           "use a virtualized `@rows` list or an explicit load-more button",
                           attr->name),
                    attr->span.line == 0 ? grid_span : attr->span};
                return false;
            }
        }
        enum : size_t { MAX_GRID_COLUMNS = 64 };
        size_t cols = 2;
        const struct ast_attr *columns = nullptr;
        EACH (attr, grid_attrs) {
            if (slice_is(attr->name, "columns")) {
                columns = attr;
                break;
            }
        }
        if (columns) {
            const struct expr *value = &columns->value;
            struct syntax_span err_span = columns->span.line == 0 ? grid_span : columns->span;
            bool integer = value->kind == EXPR_NUMBER && isfinite(value->number.value)
                           && trunc(value->number.value) == value->number.value && value->number.value >= 1.0
                           && value->number.value <= MAX_GRID_COLUMNS;
            if (!integer) {
                *error = (struct syntax_error){
                    TEXT("lower-grid-columns"),
                    format("`@grid(columns=...)` requires an integer literal from 1 to {}", MAX_GRID_COLUMNS),
                    err_span};
                return false;
            }
            cols = (size_t)value->number.value;
        }
        struct slice_list column_sizes = {};
        for (size_t i = 0; i < cols; i++)
            PUSH(&column_sizes, TEXT("minmax(0, 1fr)"));
        struct slice grid_template = slice_join(column_sizes, TEXT(" "));
        struct ast_attr_list view_attrs = {};
        PUSH(&view_attrs,
             ((struct ast_attr){.name = TEXT("display"),
                                .value = (struct expr){EXPR_STR, .str = {TEXT("grid"), grid_span}},
                                .span = grid_span}));
        PUSH(&view_attrs,
             ((struct ast_attr){.name = TEXT("grid-template-columns"),
                                .value = (struct expr){EXPR_STR, .str = {grid_template, grid_span}},
                                .span = grid_span}));
        EACH (attr, grid_attrs)
            if (!slice_is(attr->name, "columns"))
                PUSH(&view_attrs, *attr);
        bodies.at[MAIN] = grid_section->section.body;
        grid = (struct ast_attr_list_expr_option_syntax_span_triple_option){
            true, {view_attrs, grid_section->section.when, grid_span}};
    }

    // The `@empty` test reads the loop as written, before the rows are lowered.
    struct expr_syntax_error_result_option empty_list = {};
    if (bodies.at[VIEW_EMPTY].count) {
        struct expr_option found = view_find_each_list(bodies.at[MAIN]);
        struct expr_syntax_error_result result = {};
        if (found.some) {
            result.ok = true;
            result.value = found.value;
        } else {
            result.error = (struct syntax_error){
                TEXT("syntax-list-empty-no-loop"),
                TEXT("`@empty` requires a `for` loop in `@rows` or `@grid` to check emptiness"),
                spans[VIEW_EMPTY]};
        }
        empty_list = (struct expr_syntax_error_result_option){true, result};
    }
    struct syntax_span_option sticky = {};
    if (bodies.at[STICKY].count)
        sticky = (struct syntax_span_option){true, spans[STICKY]};
    *out = (struct list_sections){.attrs = list_attrs,
                                  .virtualized = virtualized,
                                  .bodies = bodies,
                                  .grid = grid,
                                  .sticky = sticky,
                                  .empty_list = empty_list};
    return true;
}

// `if length(iter_list) == 0 { empty } else { otherwise }`: the `@empty` condition of a list.
static struct ast_node view_when_empty(struct expr iter_list, struct ast_node_list empty,
                                       struct ast_node_list otherwise, struct syntax_span span) {
    struct expr length = {EXPR_CALL, .call = {TEXT("length"), LIST_OF(struct expr_list, iter_list), span}};
    struct expr zero = {EXPR_NUMBER, .number = {0.0, span}};
    struct expr cond = {EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(length), BOX(zero), span}};
    return (struct ast_node){
        AST_NODE_WHEN, .when = {.tag = 0, .cond = cond, .then = empty, .otherwise = otherwise, .span = span}};
}

// view.rs:830-957
static struct ast_node view_join_list_sections(struct list_sections sections, struct expr_option empty_list,
                                               struct syntax_span span, uint32_t instance) {
    struct ast_node_list main = sections.bodies.at[MAIN];
    struct ast_node_list empty = sections.bodies.at[VIEW_EMPTY];
    struct ast_node_list header = sections.bodies.at[VIEW_HEADER];
    struct ast_node_list sticky = sections.bodies.at[STICKY];
    struct ast_node_list loading = sections.bodies.at[LOADING];
    struct ast_node_list error = sections.bodies.at[ERROR];
    struct ast_node_list footer = sections.bodies.at[FOOTER];

    if (sections.virtualized) {
        struct ast_node list_node = {AST_NODE_ELEMENT, .element = {.tag = TEXT("list"),
                                                                   .attrs = sections.attrs,
                                                                   .children = main,
                                                                   .span = span,
                                                                   .instance = instance}};
        if (empty_list.some)
            return view_when_empty(empty_list.value, empty, LIST_OF(struct ast_node_list, list_node), span);
        return list_node;
    }

    // Non-virtualized `list`: lower all sections inside ONE `<scroll><column>...</column></scroll>`.
    struct ast_node_list main_section = {};
    if (sections.grid.some) {
        struct ast_attr_list view_attrs = sections.grid.value.first;
        struct expr_option grid_when = sections.grid.value.second;
        struct syntax_span grid_span = sections.grid.value.third;
        struct ast_node grid_box = {AST_NODE_ELEMENT, .element = {.tag = TEXT("view"),
                                                                  .attrs = view_attrs,
                                                                  .children = main,
                                                                  .span = grid_span,
                                                                  .instance = instance}};
        struct ast_node grid_or_empty = grid_box;
        if (empty_list.some)
            grid_or_empty =
                view_when_empty(empty_list.value, empty, LIST_OF(struct ast_node_list, grid_box), span);
        if (grid_when.some) {
            struct ast_node guarded = {AST_NODE_WHEN,
                                       .when = {.tag = 0,
                                                .cond = grid_when.value,
                                                .then = LIST_OF(struct ast_node_list, grid_or_empty),
                                                .span = grid_span}};
            PUSH(&main_section, guarded);
        } else {
            PUSH(&main_section, grid_or_empty);
        }
    } else if (empty_list.some) {
        PUSH(&main_section, view_when_empty(empty_list.value, empty, main, span));
    } else {
        main_section = main;
    }

    struct ast_node_list scroll_children = header;
    if (sections.sticky.some) {
        struct syntax_span sspan = sections.sticky.value;
        struct ast_attr_list sticky_attrs =
            LIST_OF(struct ast_attr_list,
                    ((struct ast_attr){.name = TEXT("position"),
                                       .value = (struct expr){EXPR_STR, .str = {TEXT("sticky"), sspan}},
                                       .span = sspan}),
                    ((struct ast_attr){.name = TEXT("top"),
                                       .value = (struct expr){EXPR_NUMBER, .number = {0.0, sspan}},
                                       .span = sspan}),
                    ((struct ast_attr){.name = TEXT("z-index"),
                                       .value = (struct expr){EXPR_NUMBER, .number = {1.0, sspan}},
                                       .span = sspan}));
        struct ast_node sticky_column = {AST_NODE_ELEMENT, .element = {.tag = TEXT("column"),
                                                                       .attrs = sticky_attrs,
                                                                       .children = sticky,
                                                                       .span = sspan,
                                                                       .instance = instance}};
        PUSH(&scroll_children, sticky_column);
    }
    EXTEND(&scroll_children, main_section);
    EXTEND(&scroll_children, loading);
    EXTEND(&scroll_children, error);
    EXTEND(&scroll_children, footer);

    struct ast_attr_list scroll_attrs = {};
    EACH (attr, sections.attrs)
        if (!slice_in(attr->name, "virtualized", "listStyle", "estimated-item-height"))
            PUSH(&scroll_attrs, *attr);
    struct ast_node column = {
        AST_NODE_ELEMENT,
        .element = {.tag = TEXT("column"), .children = scroll_children, .span = span, .instance = instance}};
    return (struct ast_node){AST_NODE_ELEMENT, .element = {.tag = TEXT("scroll"),
                                                           .attrs = scroll_attrs,
                                                           .children = LIST_OF(struct ast_node_list, column),
                                                           .span = span,
                                                           .instance = instance}};
}
