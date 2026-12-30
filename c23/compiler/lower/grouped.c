// contract/lower/src/grouped.rs
#include "lower.h"

#define BUTTON_CONTEXT TEXT("ua:button-context")
#define SEPARATED TEXT("ua:grouped-row-separator")

static bool grouped_has_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs) {
        if (slice_equal(a->name, name))
            return true;
    }
    return false;
}

static bool grouped_has_mark(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (slice_starts(a->name, GROUPED_MARK))
            return true;
    }
    return false;
}

// The sheet rows that a split keeps out of the sheet: they belong to the authored row.
static bool grouped_kept_on_row(struct slice name) {
    return slice_equal(name, BUTTON_CONTEXT) || slice_equal(name, LOWER_GROUPED_ROW)
           || slice_equal(name, SEPARATED) || slice_equal(name, ACTION_MARK) || slice_equal(name, PAIR_PAIR);
}

static bool grouped_rows_has(struct generated_style_id_list rows, enum generated_style_id id) {
    EACH (row, rows) {
        if (*row == id)
            return true;
    }
    return false;
}

static void grouped_strip(struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT) {
        RETAIN(a, &node->element.attrs, !slice_starts(a->name, GROUPED_MARK));
    }
    struct ast_node_list_mut_list lists = ast_node_child_lists_mut(node);
    EACH (lst, lists) {
        EACH (child, **lst)
            grouped_strip(child);
    }
}

static const struct expr *grouped_fn_body(void *context, struct slice name) {
    struct lower_lowerer *self = context;
    struct fn_decl_ref_expr_ref_pair *f = slice_fn_decl_ref_expr_ref_pair_map_get(self->fns, name);
    return f ? f->second : nullptr;
}

static void grouped_add_arm(struct u32_u8_pair_set *out, const struct inline_owner *owner) {
    if (owner->kind == INLINE_OWNER_ARM)
        u32_u8_pair_set_add(out, (struct u32_u8_pair){owner->arm.tag, owner->arm.arm});
}

// grouped.rs:41-53
struct u32_u8_pair_set grouped_declaration_arms(const struct expanded *ex) {
    struct u32_u8_pair_set out = {};
    EACH (owner, ex->owners) {
        grouped_add_arm(&out, owner);
    }
    EACH (e, ex->requests) {
        grouped_add_arm(&out, &e->value.first);
    }
    return out;
}

// grouped.rs:86-88
bool grouped_style(struct slice tag, struct ast_attr_list attrs, struct slice_option *out,
                   struct lower_error *error) {
    struct look_option look;
    if (!grouped_looks(tag, attrs, &look, error))
        return false;
    *out = look.some ? (struct slice_option){true, look.value.style} : (struct slice_option){};
    return true;
}

// grouped.rs:91-136
bool grouped_looks(struct slice tag, struct ast_attr_list attrs, struct look_option *out,
                   struct lower_error *error) {
    if (slice_is(tag, "list")) {
        struct ast_attr *appearance = nullptr;
        EACH_BACK (a, attrs) {
            if (slice_is(a->name, "appearance")) {
                appearance = a;
                break;
            }
        }
        if (appearance) {
            struct slice written = TEXT("`appearance`");
            if (appearance->value.kind == EXPR_STR)
                written = format("`appearance=\"{}\"`", appearance->value.str.text);
            return error_err(
                TEXT("lower-grouped-list"),
                format("{} on a `list`: a list's rows are chosen by `listStyle`, not `appearance`; "
                       "write `listStyle=\"none\"` for rows of your own drawing, or "
                       "`listStyle=\"inset-grouped\"` (`\"grouped\"`, `\"plain\"`) for a grouped list",
                       written),
                appearance->span, error);
        }
    }
    struct ast_attr *named = nullptr;
    EACH_BACK (a, attrs) {
        if (slice_is(a->name, "listStyle")) {
            named = a;
            break;
        }
    }
    if (!named) {
        *out = (struct look_option){};
        return true;
    }
    if (!slice_is(tag, "list"))
        return error_err(
            TEXT("lower-grouped-list"),
            TEXT("`listStyle` chooses a `list`'s rows: write `list listStyle=\"inset-grouped\"`, "
                 "`\"grouped\"`, `\"plain\"` or `\"none\"`"),
            named->span, error);
    if (named->value.kind != EXPR_STR)
        return error_err(
            TEXT("lower-grouped-list"),
            TEXT("`listStyle` is a literal: the sheet Contract writes for the other hosts is chosen "
                 "when the view compiles"),
            named->span, error);
    struct slice named_style = named->value.str.text;
    if (slice_is(named_style, "none")) {
        *out = (struct look_option){};
        return true;
    }
    if (collection_is_virtual_list(tag, attrs) && collection_row_list(attrs))
        return error_err(TEXT("lower-grouped-list"),
                         TEXT("A virtualized grouped list must stack sections vertically. Remove "
                              "`display=\"flex\"` from the list."),
                         named->span, error);
    struct look look;
    if (!inset_look(named_style, named->span, &look, error))
        return false;
    *out = (struct look_option){true, look};
    return true;
}

// grouped.rs:150-155
struct bool_option grouped_row_separator(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (slice_equal(a->name, SEPARATED))
            return (struct bool_option){true, a->value.kind == EXPR_BOOL && a->value.bool_.value};
    }
    return (struct bool_option){};
}

// grouped.rs:159-164
struct slice_option grouped_button_context(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (slice_equal(a->name, BUTTON_CONTEXT) && a->value.kind == EXPR_STR)
            return (struct slice_option){true, a->value.str.text};
    }
    return (struct slice_option){};
}

// grouped.rs:166-173
struct ast_attr grouped_attr(struct slice name, struct expr value, struct syntax_span span) {
    return (struct ast_attr){
        .name = format("{}{}", GROUPED_MARK, name), .value = value, .span = span, .written = IMPLIED};
}

// grouped.rs:176-193
struct ast_node_list_option grouped_unsheet(struct ast_node_list children) {
    bool marked = false;
    EACH (node, ast_node_walk(children)) {
        if ((*node)->kind == AST_NODE_ELEMENT && grouped_has_mark((*node)->element.attrs)) {
            marked = true;
            break;
        }
    }
    if (!marked)
        return (struct ast_node_list_option){};
    struct ast_node_list copy = ast_node_list_clone(children);
    EACH (child, copy) {
        grouped_strip(child);
    }
    return (struct ast_node_list_option){true, copy};
}

// grouped.rs:197-226
struct ast_attr_list_ast_attr_list_option_pair grouped_split(struct ast_attr_list attrs) {
    if (!grouped_has_mark(attrs))
        return (struct ast_attr_list_ast_attr_list_option_pair){};
    struct ast_attr_list sheet = {}, rest = {};
    EACH (a, attrs) {
        struct slice stripped;
        if (!slice_strip_prefix(a->name, GROUPED_MARK, &stripped)) {
            PUSH(&rest, ast_attr_clone(a));
        } else if (!grouped_kept_on_row(a->name)) {
            struct ast_attr row = {
                .name = stripped, .value = expr_clone(&a->value), .span = a->span, .written = a->written};
            PUSH(&sheet, row);
        }
    }
    return (struct ast_attr_list_ast_attr_list_option_pair){sheet, {true, rest}};
}

// grouped.rs:227-229
struct ast_attr grouped_s(struct slice name, struct slice value, struct syntax_span span) {
    return grouped_attr(name, (struct expr){EXPR_STR, .str = {value, span}}, span);
}

// grouped.rs:230-232
struct ast_attr grouped_n(struct slice name, double value, struct syntax_span span) {
    return grouped_attr(name, (struct expr){EXPR_NUMBER, .number = {value, span}}, span);
}

// grouped.rs:234-236
struct ast_attr grouped_m(struct slice name, struct slice metric_name, struct syntax_span span) {
    return grouped_s(name, metrics_grouped(metric_name), span);
}

// grouped.rs:238-240
struct expr grouped_mv(struct slice metric_name, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {metrics_grouped(metric_name), span}};
}

// grouped.rs:243-252
bool grouped_may_cover_viewport(struct ast_node_list roots) {
    struct ast_node *first = FIRST(roots);
    if (!first || first->kind != AST_NODE_ELEMENT)
        return false;
    EACH (a, first->element.attrs) {
        if (!slice_is(a->name, "viewport-fit"))
            continue;
        if (a->value.kind != EXPR_STR)
            return true;
        if (slice_is(a->value.str.text, "cover"))
            return true;
    }
    return false;
}

// grouped.rs:256-294
struct ast_attr_list grouped_list_rows(struct inset_sheet list, struct syntax_span span, bool cover,
                                       struct ast_attr_list attrs, struct ast_node_list children) {
    struct slice style = list.look.style;
    struct slice ground = slice_is(style, "plain") ? TEXT("ground-plain") : TEXT("ground");
    struct ast_attr_list sheet = {};
    PUSH(&sheet, grouped_m(TEXT("background-color"), ground, span));
    PUSH(&sheet, grouped_s(TEXT("listStyle"), style, span));
    struct generated_style_id_expr_pair_list space = inset_list_space(list.look, children, span);
    EACH (pair, space) {
        struct slice_option name = vocab_style_longhand(pair->first);
        if (!name.some)
            UNREACHABLE("a padding has a name");
        PUSH(&sheet, grouped_attr(name.value, pair->second, span));
    }
    // Start with one section in the list's 512-point bootstrap window.
    // A single-row estimate could build the entire feed before measurement.
    if (collection_is_virtual_list(TEXT("list"), attrs)
        && !grouped_has_attr(attrs, TEXT("estimated-item-height")))
        PUSH(&sheet, grouped_n(TEXT("estimated-item-height"), 512.0, span));
    if (cover) {
        struct ast_attr_list sides = grouped_side_rows(attrs, (struct ast_attr_list){}, span);
        EXTEND(&sheet, sides);
    }
    struct ast_attr_list rows = grouped_split(sheet).first;
    EACH (a, attrs) {
        if (!slice_equal(a->name, CARD_INSET))
            PUSH(&rows, ast_attr_clone(a));
    }
    // A host reads the style without the words after it.
    EACH (a, rows) {
        if (slice_is(a->name, "listStyle"))
            a->value = (struct expr){EXPR_STR, .str = {style, expr_span(&a->value)}};
    }
    return rows;
}

// grouped.rs:298-304
bool grouped_choice(struct ast_attr_list attrs, struct ast_attr_list a, struct ast_attr_list b, bool *out,
                    struct lower_error *error) {
    // A direct projection wins. Otherwise a class choice supplies a
    // literal projection only when the two arms agree.
    if (grouped_has_attr(attrs, TEXT("listStyle"))) {
        struct look_option look;
        if (!grouped_looks(TEXT("list"), attrs, &look, error))
            return false;
        *out = look.some;
        return true;
    }
    struct look_option first;
    if (!grouped_looks(TEXT("list"), a, &first, error))
        return false;
    if (!first.some) {
        *out = false;
        return true;
    }
    struct look_option second;
    if (!grouped_looks(TEXT("list"), b, &second, error))
        return false;
    *out = second.some && look_equal(first.value, second.value);
    return true;
}

// grouped.rs:306-337
struct ast_attr_list grouped_side_rows(struct ast_attr_list attrs, struct ast_attr_list class,
                                       struct syntax_span span) {
    struct ast_attr_list sheet = {};
    // Leaving both sides to scroll insets gives full-width rows sideways travel.
    struct generated_style_id_list rows = {};
    EACH (a, attrs) {
        EXTEND(&rows, valued_rows(a));
    }
    EACH (a, class) {
        EXTEND(&rows, valued_rows(a));
    }
    // Either inline edge can occupy either side after a direction change.
    if (grouped_rows_has(rows, GENERATED_STYLE_ID_PADDING_INLINE_START)
        || grouped_rows_has(rows, GENERATED_STYLE_ID_PADDING_INLINE_END))
        return sheet;
    bool left = !grouped_rows_has(rows, GENERATED_STYLE_ID_PADDING_LEFT);
    bool right = !grouped_rows_has(rows, GENERATED_STYLE_ID_PADDING_RIGHT);
    bool sized = grouped_rows_has(rows, GENERATED_STYLE_ID_WIDTH)
                 || grouped_rows_has(rows, GENERATED_STYLE_ID_MIN_WIDTH)
                 || grouped_rows_has(rows, GENERATED_STYLE_ID_MAX_WIDTH);
    if ((left || right) && sized && !grouped_rows_has(rows, GENERATED_STYLE_ID_BOX_SIZING))
        PUSH(&sheet, grouped_s(TEXT("box-sizing"), TEXT("border-box"), span));
    if (left)
        PUSH(&sheet, grouped_s(TEXT("padding-left"), TEXT("var(--exact-safe-area-inset-left, 0px)"), span));
    if (right)
        PUSH(&sheet, grouped_s(TEXT("padding-right"), TEXT("var(--exact-safe-area-inset-right, 0px)"), span));
    return sheet;
}

// grouped.rs:340-375
bool lower_lowerer_class_with_sides(struct lower_lowerer *self, struct ast_attr_list attrs,
                                    struct ast_attr_list class, struct syntax_span span,
                                    struct ast_attr_list *out, struct lower_error *error) {
    struct ast_attr_list rows = grouped_split(grouped_side_rows(attrs, class, span)).first;
    EACH (a, class) {
        if (grouped_has_attr(attrs, a->name))
            continue;
        if (!slice_in(a->name, "padding", "padding-inline", "padding-block")) {
            PUSH(&rows, ast_attr_clone(a));
            continue;
        }
        // Derived classes allow expressions. Validate before projecting a
        // single computed length onto each side, as attribute lowering does.
        if (!shorthands_computed_list(a->name, &a->value, grouped_fn_body, self, error))
            return false;
        struct expr_list_option values = {};
        if (!shorthands_sides(a->name, &a->value, &values, error))
            return false;
        struct slice_list names = shorthands_longhands(a->name);
        for (uint32_t i = 0; i < names.count; i++) {
            struct expr value = values.some ? expr_clone(&values.value.at[i]) : expr_clone(&a->value);
            struct ast_attr row = {
                .name = names.at[i], .value = value, .span = a->span, .written = a->written};
            PUSH(&rows, row);
        }
    }
    *out = rows;
    return true;
}

// grouped.rs:393-395
bool grouped_class_rows_expand(const struct grouped_class_rows *self, struct ast_attr_list attrs,
                               struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    return self->rows(self->rows_context, attrs, out, error);
}

// grouped.rs:397-402
struct ast_attr_list grouped_class_rows_own(const struct grouped_class_rows *self,
                                            struct ast_attr_list attrs) {
    struct ast_attr_list_option kept = self->without_inherited(self->without_inherited_context, attrs);
    return kept.some ? kept.value : attrs;
}

// grouped.rs:405-408
struct ast_attr_list grouped_class_rows_classed(const struct grouped_class_rows *self,
                                                struct ast_attr_list attrs) {
    struct slice_ast_attr_list_pair_option class = {};
    struct lower_error error;
    if (!grouped_class_rows_expand(self, grouped_class_rows_own(self, attrs), &class, &error) || !class.some)
        return (struct ast_attr_list){};
    return class.value.second;
}

// grouped.rs:411-415
struct ast_attr_list grouped_class_rows_written(const struct grouped_class_rows *self,
                                                struct ast_attr_list attrs) {
    struct ast_attr_list rows = grouped_class_rows_classed(self, attrs);
    struct ast_attr_list own = grouped_class_rows_own(self, attrs);
    EACH (a, own) {
        PUSH(&rows, ast_attr_clone(a));
    }
    return rows;
}
