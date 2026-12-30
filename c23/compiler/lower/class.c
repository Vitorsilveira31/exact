// contract/lower/src/class.rs
#include "lower.h"

// The inputs of a class lookup that `class_rows_mapped` and its helpers share: the closures of the
// Rust read them from the function's arguments.
struct class_scope {
    struct ast_attr_list attrs;
    struct slice_list optional;
    struct ast_attr_list_option (*style)(void *context, struct slice name);
    void *context;
};

// One row of the class being projected, with what each arm of the choice gives it.
struct class_row {
    const struct ast_attr *s;
    struct slice_list names;
    struct ast_attr_list_list arms;
    bool grouped;
    struct generated_style_id_expr_pair_list unwritten;
    struct syntax_span span;
};

static bool class_has(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// A name the class's own attributes write, and no optional declaration leaves unset.
// A media query or an optional declaration can leave the class visible.
static bool class_own(const struct class_scope *scope, struct slice name) {
    EACH (row, scope->optional)
        if (slice_equal(*row, name))
            return false;
    EACH (a, scope->attrs)
        if (slice_equal(a->name, name) && !media_unset(&a->value))
            return true;
    return false;
}

static bool class_style_rows(const struct class_scope *scope, struct slice name, struct syntax_span span,
                             struct ast_attr_list *out, struct lower_error *error) {
    if (slice_equal(name, CLASS_NONE)) {
        *out = (struct ast_attr_list){};
        return true;
    }
    struct ast_attr_list_option rows = scope->style(scope->context, name);
    if (!rows.some)
        return error_err(TEXT("lower-unknown-class"),
                         format("`class={}`: no `style {}` in this file", name, name), span, error);
    *out = rows.value;
    return true;
}

static bool class_named(const struct class_scope *scope, struct slice name, struct syntax_span span,
                        struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    struct ast_attr_list rows = {};
    TRY(class_style_rows(scope, name, span, &rows, error));
    struct ast_attr_list kept = {};
    EACH (row, rows)
        if (!class_own(scope, row->name))
            PUSH(&kept, *row);
    *out = (struct slice_ast_attr_list_pair_option){true, {name, kept}};
    return true;
}

static struct ast_attr_list class_arm_rows(struct slice_list names, struct ast_attr_list_list arms,
                                           struct slice name) {
    EACH (n, names)
        if (slice_equal(*n, name))
            return arms.at[n - names.at];
    UNREACHABLE("each leaf is an arm");
}

// The arm's own row of the same name, else what the row takes unwritten in that arm.
static struct expr class_value_in(void *context, struct slice name) {
    struct class_row *c = context;
    struct ast_attr_list arm = class_arm_rows(c->names, c->arms, name);
    const struct ast_attr *found = NULL;
    EACH_BACK (r, arm)
        if (slice_equal(r->name, c->s->name)) {
            found = r;
            break;
        }
    if (found)
        return found->value;
    struct expr_option absent = class_absent(c->s, c->unwritten, c->span);
    return absent.some ? absent.value : (struct expr){EXPR_NONE, .none = c->span};
}

static struct selection_choice class_leaf(void *context, struct slice name) {
    struct class_row *c = context;
    struct ast_attr_list arm = class_arm_rows(c->names, c->arms, name);
    const struct ast_attr *row = NULL;
    EACH_BACK (r, arm)
        if (slice_equal(r->name, c->s->name) && (!c->grouped || r->written)) {
            row = r;
            break;
        }
    if (!row)
        return selection_choice_unwritten(c->s->span);
    struct expr value = class_value_in(c, name);
    return selection_choice_row(&value, row->span);
}

static bool class_any_none(struct class_row *c) {
    EACH (n, c->names)
        if (class_value_in(c, *n).kind == EXPR_NONE)
            return true;
    return false;
}

static const struct ast_attr *class_written_row(struct ast_attr_list_list arms, struct slice name) {
    EACH (arm, arms)
        EACH (row, *arm)
            if (row->written && slice_equal(row->name, name))
                return row;
    return NULL;
}

// The hint that follows an unknown attribute's name: the first explanation that applies, if any.
static struct slice_option declare_styles_hint(const struct ast_attr *a, bool hidden_press_opacity) {
    if (hidden_press_opacity)
        return (struct slice_option){true, TEXT("; the press's opacity is `opacity` in an `:active` part")};
    struct slice_option hint = fields_placeholder_hint(a->name);
    if (!hint.some)
        hint = lint_css_hint(a->name);
    if (!hint.some) {
        struct slice_option renamed = tags_renamed(a->name);
        if (renamed.some) {
            struct slice text = slice_starts(renamed.value, TEXT(":active "))
                                    ? lint_active_migration_hint(a->name, renamed.value)
                                    : format("; `{}` is spelled `{}` here", a->name, renamed.value);
            hint = (struct slice_option){true, text};
        }
    }
    if (!hint.some) {
        struct slice_option similar = spelling_similar_attr(a->name, true);
        if (similar.some)
            hint = (struct slice_option){true, format("; did you mean `{}`?", similar.value)};
    }
    return hint;
}

static struct ast_attr_list_option lower_style_rows(void *context, struct slice name) {
    struct lower_lowerer *self = context;
    struct ast_attr_list *rows = slice_ast_attr_list_map_get(self->styles, name);
    return rows ? (struct ast_attr_list_option){true, *rows} : (struct ast_attr_list_option){};
}

// class.rs:13-22
struct generated_style_id_syntax_span_slice_triple_list class_omitted_style_rows(
    const struct ast_attr *attr) {
    if (attr->value.kind != EXPR_STR)
        UNREACHABLE("an omitted style reads a literal token name");
    struct generated_style_id_syntax_span_slice_triple_list out = {};
    struct generated_style_id_list rows = valued_rows(attr);
    EACH (row, rows)
        PUSH(&out, {*row, attr->span, attr->value.str.text});
    return out;
}

// Validate and index every non-parameterized `style` declaration in `file`.
// class.rs:26-118
void lower_lowerer_declare_styles(struct lower_lowerer *self, const struct ast_file *file) {
    EACH (s, file->styles) {
        if (s->params.count)
            continue;
        EACH (a, s->attrs) {
            // The expanded element supplies the owner for part validation.
            if (slice_starts(a->name, TEXT("::backdrop ")) && dataset_part_key(a->name).some)
                continue;
            // A state part's row is checked as the row it is; `:active`
            // targets resolve directly, and which rows a state takes is the
            // fold's (`states`, LLP 1121 D8).
            struct slice_slice_pair_option state = state_of(a->name);
            struct attr_target_option target = {};
            if (!slice_equal(a->name, PRESS_OPACITY_TO)) {
                target = valued_attr_valued(a->name, &a->value);
                if (!target.some && state.some && !slice_equal(state.value.second, PRESS_OPACITY_TO))
                    target = valued_attr_valued(state.value.second, &a->value);
            }
            struct slice state_row = state.some ? state.value.second : a->name;
            bool hidden_press_opacity = slice_equal(state_row, PRESS_OPACITY_TO);
            if (!target.some) {
                struct slice_option hint = declare_styles_hint(a, hidden_press_opacity);
                PUSH(&self->errors, {TEXT("lower-unknown-attr"),
                                     format("`style {}` has no attribute `{}`{}", s->name, a->name,
                                            hint.some ? hint.value : (struct slice){}),
                                     a->span});
                continue;
            }
            enum attr_target_kind kind = target.value.kind;
            bool styles_ok =
                kind == ATTR_TARGET_STYLES || kind == ATTR_TARGET_FLEX || kind == ATTR_TARGET_SHORTHAND;
            // LLP 1069.011 D12, 1081 Q3
            bool prop_ok = kind == ATTR_TARGET_PROP && generated_prop_id_styleable(target.value.prop);
            // A list's projection, chosen when the view compiles from its class's rows with its own;
            // `grouped::style` keeps it to a `list` after the expansion.
            bool list_style = kind == ATTR_TARGET_PROP && target.value.prop == GENERATED_PROP_ID_LIST_STYLE;
            if (!styles_ok && !prop_ok && !list_style)
                PUSH(&self->errors,
                     {TEXT("lower-style-attr"),
                      format("`{}` cannot be in `style {}`: a style holds style rows and styleable "
                             "props (`backgroundMaterial`, `glassGroup`, `buttonStyle`, a list's "
                             "`listStyle`) only — no `testId`, no handlers, no other props",
                             a->name, s->name),
                      a->span});
        }
        bool capture = self->sites && self->sites->capture_omissions;
        struct ast_attr_list_ast_attr_list_pair parts =
            lower_lowerer_partition_inherited(self, s->attrs, capture);
        struct ast_attr_list kept = parts.first, omitted = parts.second;
        if (!omitted.count)
            slice_ast_attr_list_map_remove(&self->omitted_styles, s->name, NULL);
        else
            slice_ast_attr_list_map_put(&self->omitted_styles, s->name, omitted);
        bool fresh;
        *slice_ast_attr_list_map_entry(&self->styles, s->name, &fresh) = kept;
        if (!fresh)
            PUSH(&self->errors,
                 {TEXT("lower-style-duplicate"), format("`style {}` is declared twice", s->name), s->span});
    }
}

// A node's class rows as attributes ([`rows`]), from this file's
// styles, as a node that takes no row unwritten has them.
// class.rs:122-127
bool lower_lowerer_class_rows(struct lower_lowerer *self, struct ast_attr_list attrs,
                              struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    return lower_lowerer_class_rows_over(self, attrs, (struct generated_style_id_expr_pair_list){}, out,
                                         error);
}

// [`Self::class_rows`] of a tag whose own styles are `unwritten`.
// class.rs:130-142
bool lower_lowerer_class_rows_over(struct lower_lowerer *self, struct ast_attr_list attrs,
                                   struct generated_style_id_expr_pair_list unwritten,
                                   struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    if (!class_has(attrs, TEXT("class"))) {
        *out = (struct slice_ast_attr_list_pair_option){};
        return true;
    }
    struct ast_attr_list_option omitted = lower_lowerer_without_inherited(self, attrs);
    if (omitted.some)
        attrs = omitted.value;
    return class_rows(attrs, lower_style_rows, self, unwritten, out, error);
}

// Project each class row over the choice and keep its source label.
// A missing row uses the tag's fixed value or a link's colour, then
// falls back to the kernel default. Pair shorthands with their longhands
// so a missing value cannot clear a row written under another name.
// The node's own attributes win.
// class.rs:150-156
bool class_rows(struct ast_attr_list attrs, struct ast_attr_list_option (*style)(void *context, struct slice),
                void *context, struct generated_style_id_expr_pair_list unwritten,
                struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    return class_rows_mapped(attrs, (struct ast_node_list){}, style, context, unwritten,
                             (struct slice_list){}, (struct lower_lowerer_ref_slice_pair_option){}, NULL, out,
                             error);
}

// Keep automatic side clearance when no overflow policy is authored, when only y
// is authored and stays vertical, or when authored overflow resolves to a clipped
// x axis and a scrolling y axis (including through a class overridden on the node).
// class.rs:161-177
bool class_default_axes(struct ast_attr_list attrs, struct ast_attr_list class) {
    bool touches_x = false, touches_y = false;
    struct ast_attr_ref_list all = {};
    EACH (a, class)
        PUSH(&all, a);
    EACH (a, attrs)
        PUSH(&all, a);
    EACH (a, all)
        EACH (row, valued_rows(*a)) {
            touches_x |= *row == GENERATED_STYLE_ID_OVERFLOW_X;
            touches_y |= *row == GENERATED_STYLE_ID_OVERFLOW_Y;
        }
    if (!touches_x && !touches_y)
        return true;
    struct overflow_overflow resolved = overflow_overflow_of(all, TEXT("scroll"));
    if (!touches_x) {
        struct bool_option scrolls = overflow_overflow_scrolls_y(&resolved);
        return scrolls.some && scrolls.value;
    }
    return overflow_overflow_clipped_vertical(&resolved);
}

// class.rs:179-184
struct ast_attr_list class_scroll_sheet(struct ast_attr_list attrs, struct ast_attr_list class,
                                        struct syntax_span span) {
    if (!class_default_axes(attrs, class))
        return (struct ast_attr_list){};
    return grouped_split(grouped_side_rows(attrs, class, span)).first;
}

// class.rs:186-356
bool class_rows_mapped(struct ast_attr_list attrs, struct ast_node_list children,
                       struct ast_attr_list_option (*style)(void *context, struct slice), void *context,
                       struct generated_style_id_expr_pair_list unwritten, struct slice_list optional,
                       struct lower_lowerer_ref_slice_pair_option covering,
                       struct slice_selection_choice_map *choices,
                       struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    struct class_scope scope = {attrs, optional, style, context};
    const struct ast_attr *c = NULL;
    EACH (a, attrs)
        if (slice_is(a->name, "class")) {
            c = a;
            break;
        }
    if (!c) {
        *out = (struct slice_ast_attr_list_pair_option){};
        return true;
    }
    if (c->value.kind == EXPR_IDENT)
        return class_named(&scope, c->value.ident.name, c->value.ident.span, out, error);
    struct class_error class_err;
    if (!class_validate(&c->value, &class_err)) {
        struct slice id =
            class_err.kind == CLASS_ERROR_INVALID ? TEXT("lower-class-name") : TEXT("lower-class-limit");
        return error_err(id, class_error_message(class_err), class_error_span(class_err), error);
    }
    // Resolve names even in branches the compiler can discard.
    struct ast_attr_list ignored = {};
    EACH (p, class_style_names(&c->value))
        TRY(class_style_rows(&scope, p->first, p->second, &ignored, error));
    // Inlining may reduce a variant prop to a literal. Keep its class rows
    // literal too, especially appearance and the host-applied state paints.
    struct expr tree = class_fold_expr(&c->value);
    if (tree.kind != EXPR_TERNARY)
        return class_named(&scope, class_arm(&tree), expr_span(&tree), out, error);
    struct syntax_span span = tree.ternary.span;
    struct slice_option_list alternatives = {};
    if (!class_alternatives(&tree, &alternatives, &class_err))
        UNREACHABLE("a folded class tree is valid");
    struct slice_list names = {};
    EACH (alt, alternatives)
        PUSH(&names, alt->some ? alt->value : CLASS_NONE);
    struct ast_attr_list_list styles = {};
    EACH (n, names) {
        struct ast_attr_list rows = {};
        TRY(class_style_rows(&scope, *n, c->span, &rows, error));
        PUSH(&styles, rows);
    }
    struct ast_attr_list projection = class_own(&scope, TEXT("listStyle")) ? attrs : styles.at[0];
    struct generated_style_id_expr_pair_list rows_unwritten = unwritten;
    if (class_has(projection, TEXT("listStyle"))) {
        struct look_option look = {};
        TRY(grouped_looks(TEXT("list"), projection, &look, error));
        struct generated_style_id_expr_pair_list defaults = {};
        EXTEND(&defaults, unwritten);
        if (look.some)
            EXTEND(&defaults, inset_list_space(look.value, children, span));
        rows_unwritten = defaults;
    }
    // Resolve the side defaults on each arm before pairing shorthand
    // and longhand rows. An omitted side then takes its local inset.
    struct lower_lowerer *covered = NULL;
    if (covering.some && slice_is(covering.value.second, "scroll")) {
        bool all_axes = true;
        EACH (s, styles)
            if (!class_default_axes(attrs, *s)) {
                all_axes = false;
                break;
            }
        if (all_axes)
            covered = covering.value.first;
    } else if (covering.some && slice_is(covering.value.second, "list")) {
        bool grouped_all = true;
        EACH (s, styles) {
            bool ok = false;
            TRY(grouped_choice(attrs, styles.at[0], *s, &ok, error));
            grouped_all &= ok;
        }
        if (grouped_all)
            covered = covering.value.first;
    }
    bool grouped = covered != NULL;
    if (covered) {
        struct ast_attr_list_list sided = {};
        EACH (s, styles) {
            struct ast_attr_list with = {};
            TRY(lower_lowerer_class_with_sides(covered, attrs, *s, c->span, &with, error));
            PUSH(&sided, with);
        }
        styles = sided;
    }
    struct ast_attr_ref_list all = {};
    EACH (s, styles)
        EACH (a, *s)
            PUSH(&all, a);
    struct ast_attr_list_list arms = {};
    EACH (s, styles)
        PUSH(&arms, class_by_row(*s, all, rows_unwritten));
    struct ast_attr_list rows = {};
    EACH (arm, arms)
        EACH (row, *arm) {
            const struct ast_attr *s = row;
            if (class_own(&scope, s->name) || class_has(rows, s->name))
                continue;
            // Attribute the choice to a written arm even when the first class
            // takes its value from the list sheet.
            if (grouped && !s->written) {
                const struct ast_attr *written = class_written_row(arms, s->name);
                if (written)
                    s = written;
            }
            struct class_row value_row = {s, names, arms, grouped, rows_unwritten, span};
            // @ref LLP 1069.011 D12 — a prop has no `none` to fall to.
            struct attr_target_option target = tags_attr(s->name);
            bool styleable = target.some && target.value.kind == ATTR_TARGET_PROP
                             && generated_prop_id_styleable(target.value.prop);
            if (styleable && class_any_none(&value_row))
                return error_err(
                    TEXT("lower-style-prop"),
                    format("Only some arms of `class=` set `{}`. Set it on the node, in every style, or "
                           "in none of them",
                           s->name),
                    s->span, error);
            if (choices) {
                struct selection_choice chosen = {};
                TRY(class_choice(&tree, class_leaf, &value_row, c->span, &chosen, error));
                slice_selection_choice_map_put(choices, s->name, chosen);
            }
            struct expr value = class_project(&tree, class_value_in, &value_row);
            // No author's row may hold a metric the compiler writes (an
            // `hr`'s hairline): a choice with a side that takes one
            // unwritten is unwritten, as a state's fold over one is.
            bool written = s->written && !states_metric_in(&value);
            struct ast_attr row_attr = *s;
            row_attr.value = value;
            row_attr.written = written;
            PUSH(&rows, row_attr);
        }
    *out = (struct slice_ast_attr_list_pair_option){true, {slice_join(names, TEXT("/")), rows}};
    return true;
}
