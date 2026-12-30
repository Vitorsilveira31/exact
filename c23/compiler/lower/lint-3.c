// contract/lower/src/lint.rs
#include "lower.h"

// lint.rs:835-875
// The check of one attribute's value, as lowering checks it.
static bool lint_attr_check(struct lower_cx *cx, struct slice tag, const struct ast_attr *a,
                            const struct substituted *names, struct lower_error *error) {
    struct attr_target_option target = valued_attr_valued(a->name, &a->value);
    if (!target.some) {
        *error = lint_unknown_attr(tag, a);
        return false;
    }
    // A family is resolved against declared fonts.
    if (target.value.kind == ATTR_TARGET_STYLES
        && !(target.value.styles.count == 1 && target.value.styles.at[0] == GENERATED_STYLE_ID_FONT_FAMILY))
        return values_check_style_value(
            cx, a, target.value.styles, &(struct types_ty){.kind = TYPES_TY_UNKNOWN},
            (struct font_use_list){}, &(struct types_scope){}, &(struct types_shapes){}, error);
    // The shorthand's parts, as lowering checks them: `flex="none"`
    // must not be refused as a grow number beside another error.
    if (target.value.kind == ATTR_TARGET_FLEX) {
        static const enum generated_style_id ROWS[] = {
            GENERATED_STYLE_ID_FLEX_GROW, GENERATED_STYLE_ID_FLEX_SHRINK, GENERATED_STYLE_ID_FLEX_BASIS};
        for (size_t index = 0; index < 3; index++) {
            struct expr value = {};
            if (!values_flex_component(&a->value, index, &value, error))
                return false;
            struct ast_attr part = *a;
            part.value = value;
            enum generated_style_id row = ROWS[index];
            if (!values_check_style_value(cx, &part, LIST_OF(struct generated_style_id_list, row),
                                          &(struct types_ty){.kind = TYPES_TY_UNKNOWN},
                                          (struct font_use_list){}, &(struct types_scope){},
                                          &(struct types_shapes){}, error))
                return false;
        }
        return true;
    }
    if (target.value.kind == ATTR_TARGET_SHORTHAND)
        return lint_shorthand(cx, a, names, error);
    return true;
}

// lint.rs:876-880
// Whether a value is an expression over a token: folded by the build (a
// synthetic token, LLP 1121 D3), not here.
static bool lint_folded(struct slice text) {
    if (!slice_contains(text, TEXT("(")))
        return false;
    struct slice_list words = scan_words(text);
    EACH (word, words) {
        if (theme_names(*word))
            return true;
    }
    return false;
}

// lint.rs:764-778
static bool lint_listed(struct lower_cx *cx, struct slice tag, const struct ast_attr *a,
                        const struct substituted *names) {
    return !slice_is(a->name, "class") && !slice_is(a->name, "delete")
           && !(slice_is(tag, "dialog") && slice_is(a->name, "bind")) && !slice_is(a->name, "slot")
           && !(slice_is(tag, "details") && slice_is(a->name, "open"))
           && !(slice_is(tag, "optgroup") && slice_is(a->name, "label"))
           && !(slice_is(tag, "button") && slice_equal(a->name, INDICATOR)) && !slice_equal(a->name, ROW_LOOK)
           && !slice_equal(a->name, CARD_INSET) && !native_leftover(tag, a) && !native_declared(cx, tag, a)
           && !slice_list_has(names->imported, a->name) && !var_tokens_reads_property(&a->value);
}

// lint.rs:831-834
static bool lint_unsaid(struct slice_measure_kind_pair_list inherited, struct slice name,
                        const struct ast_attr *a) {
    EACH (pair, inherited) {
        if (slice_equal(pair->first, name) && inherit_unsaid_kind(pair->second, a))
            return true;
    }
    return false;
}

// lint.rs:757-898
// The attributes of one element that is a known tag or a module tag.
static void lint_element_attrs(struct lower_cx *cx, struct slice tag, struct ast_attr_list attrs,
                               const struct substituted *names, struct slice_measure_kind_pair_list inherited,
                               struct lower_error_list *errors) {
    // Activity compilation consumes `slot` before lowering (LLP 1126.001 WP8).
    // `delete=` is lowering's, a list row's swipe (`swipe_rows.rs`).
    struct ast_attr_list_option coerced = lengths_coerce_lengths(tag, false, attrs);
    if (coerced.some)
        attrs = coerced.value;
    EACH (attr, attrs) {
        if (!lint_listed(cx, tag, attr, names))
            continue;
        if (slice_equal(attr->name, VIDEO_POLICY)) {
            struct lower_error e = {};
            if (!media_check_video_policy(tag, attr, &e))
                PUSH(errors, e);
            continue;
        }
        if (slice_is(attr->name, "a11y-merge")) {
            if (attr->value.kind != EXPR_BOOL)
                PUSH(errors,
                     ((struct lower_error){
                         TEXT("lower-attr-value"),
                         TEXT("`a11y-merge` requires a boolean literal (`true` or `false`)"), attr->span}));
            continue;
        }
        struct lower_error_option refused = native_refused(cx, tag, attr);
        if (refused.some) {
            PUSH(errors, refused.value);
            continue;
        }
        if (slice_is(attr->name, "gesture") || dataset_paint_part(attr->name)
            || dataset_authored(tag, attr->name)) {
            struct lower_error_option e = dataset_refused(attr);
            if (e.some)
                PUSH(errors, e.value);
            continue;
        }
        // A state part's row (`:hover opacity`, LLP 1121 D8): one
        // its state takes, checked as the row the fold lowers it to.
        struct ast_attr row = {};
        const struct ast_attr *a = attr;
        struct slice_slice_pair_option state = state_of(attr->name);
        if (state.some) {
            struct ast_attr written = *attr;
            written.name = state.value.second;
            struct lower_error_option refusal = states_refusal(state.value.first, &written, false);
            if (refusal.some) {
                PUSH(errors, refusal.value);
                continue;
            }
            // A named child takes it as a row of its own.
            struct slice_option child = state_child_of(attr->name);
            row = written;
            row.name = child.some ? written.name : states_checked_as(state.value.first, state.value.second);
            a = &row;
        }
        if (a->value.kind == EXPR_STR && lint_unsaid(inherited, a->value.str.text, a))
            continue;
        // An expression over a token is folded by the
        // build (a synthetic token, LLP 1121 D3), not here,
        // in a choice's arm as in a whole value; the other
        // arms are checked here.
        struct slice_syntax_span_pair_list leaves = {};
        scan_literal_leaves(&a->value, &leaves);
        bool folded = false;
        EACH (leaf, leaves) {
            if (lint_folded(leaf->first))
                folded = true;
        }
        struct lower_error error = {};
        if (folded) {
            EACH (leaf, leaves) {
                if (lint_folded(leaf->first))
                    continue;
                struct ast_attr part = *a;
                part.value = (struct expr){EXPR_STR, .str = {leaf->first, leaf->second}};
                if (!lint_attr_check(cx, tag, &part, names, &error))
                    PUSH(errors, error);
            }
        } else if (!lint_attr_check(cx, tag, a, names, &error)) {
            PUSH(errors, error);
        }
    }
}

// lint.rs:741-911
// The view nodes of a component, with the names that expansion replaces in them.
static void lint_walk(struct lower_cx *cx, struct ast_node_list nodes, const struct substituted *names,
                      struct slice_measure_kind_pair_list inherited, struct lower_error_list *errors) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_ELEMENT) {
            struct slice tag = n->element.tag;
            if (!tags_tag(tag).some && !native_is_module_tag(tag))
                PUSH(errors, lint_unknown_tag(tag, n->element.span));
            else
                lint_element_attrs(cx, tag, n->element.attrs, names, inherited, errors);
            lint_walk(cx, n->element.children, names, inherited, errors);
            continue;
        }
        EACH (pair, ast_node_scoped_child_lists(n)) {
            if (pair->second.names.count == 0 && !pair->second.index.some) {
                lint_walk(cx, pair->first, names, inherited, errors);
                continue;
            }
            struct slice_list bound = slice_list_clone(pair->second.names);
            if (pair->second.index.some)
                PUSH(&bound, pair->second.index.value);
            struct substituted hiding = substituted_hiding(names, bound);
            lint_walk(cx, pair->first, &hiding, inherited, errors);
        }
    }
}

// lint.rs:728-969
struct lower_error_list lint_components(const struct ast_file *file,
                                        struct slice_declared_view_map_option views,
                                        bool (*checked)(void *context, size_t), void *context) {
    struct lower_cx cx = {};
    if (views.some)
        cx.declared_views = slice_declared_view_map_clone(views.value);
    // A theme's names are colours (LLP 1095 D4); the lint asks only whether a
    // row's value is one, so each stands for any.
    theme_bind_axes(&cx, file);
    struct theme_scope_slice_measure_kind_pair_list_pair scope = theme_lint_scope(&cx, file);
    struct slice_measure_kind_pair_list inherited = scope.second;
    struct slice_list imported = {};
    EACH (use, file->uses) {
        if (slice_starts(use->path, TEXT("@"))) {
            EACH (name, use->names)
                PUSH(&imported, use_name_local(name));
        }
    }
    struct lower_error_list errors = {};
    for (size_t i = 0; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (!checked(context, i))
            continue;
        struct substituted names = {.imported = slice_list_clone(imported)};
        if (i != 0) {
            EACH (p, c->props)
                PUSH(&names.values, p->name);
            EACH (p, c->injects)
                PUSH(&names.values, p->name);
            EACH (d, c->derives)
                PUSH(&names.derives, ((struct slice_expr_ref_pair){d->name, &d->expr}));
        }
        struct ast_node_list view = c->view;
        if (i == 0) {
            struct ast_node_list_option expanded = routes_expand_outlets(file, c->view);
            if (expanded.some)
                view = expanded.value;
        }
        lint_walk(&cx, view, &names, inherited, &errors);
    }
    // A component's anatomy, which no type is needed to check (LLP 1139 D2).
    for (size_t i = 0; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (checked(context, i) && !anatomy_is_empty(&c->anatomy))
            EXTEND(&errors, anatomy_check(c, file));
    }
    // A library package's host reads (LLP 1139 D6), said beside the type
    // error a child's resource is.
    if (checked(context, 0))
        EXTEND(&errors, anatomy_platform(file));
    // A param by its full name, never its token's (LLP 1121 D15).
    struct param_token_list params = params_tokens(file);
    EACH (e, errors)
        e->message = params_shown(e->message, params);
    return errors;
}

// lint.rs:972-1006
// What to write for a CSS property Exact does not take, on an element or in a `style`.
struct slice_option lint_css_hint(struct slice name) {
    if (slice_is(name, "contain-intrinsic-size"))
        return (struct slice_option){
            true, TEXT("; `contain-intrinsic-size` is not admitted because one value estimates "
                       "the width as well as the height; write `contain-intrinsic-height=\"auto "
                       "<n>px\"` (or `\"none\"`) instead")};
    if (slice_in(name, "contain-intrinsic-width", "contain-intrinsic-inline-size"))
        return (struct slice_option){
            true, TEXT("; only vertical intrinsic sizing is admitted; write "
                       "`contain-intrinsic-height=\"auto <n>px\"` (or `\"none\"`) instead")};
    if (slice_is(name, "contain-intrinsic-block-size"))
        return (struct slice_option){
            true, TEXT(". Boxes flow horizontally. Write "
                       "`contain-intrinsic-height=\"auto <n>px\"` (or `\"none\"`) instead")};
    // CSS 2.1 §17.6.2's collapsing model is not implemented; the separated one with no spacing
    // is what a table drawn with rules between its rows needs.
    if (slice_is(name, "border-collapse"))
        return (struct slice_option){
            true, TEXT("; tables use the separated model: `border-spacing=0` puts the cells "
                       "edge to edge, and a `border-bottom` on each cell draws a rule between "
                       "rows")};
    if (slice_is(name, "word-break"))
        return (struct slice_option){
            true, TEXT("; `word-break` is not admitted: use `overflow-wrap=\"break-word\"` to "
                       "wrap only words wider than their line, or `overflow-wrap=\"anywhere\"` "
                       "for URLs and tokens (unlike CSS `word-break: break-all`, `break-word` "
                       "preserves ordinary word boundaries)")};
    // No `::marker` (CSS Lists 3 §3): every list is `list-style: none`, which is taken
    // (`tags::attr_valued`); any other value is not.
    if (slice_starts(name, TEXT("list-style")))
        return (struct slice_option){true,
                                     TEXT("; a list here draws no marker, as `list-style=\"none\"` has it; a "
                                          "bullet is a `text \"•\"` before the item's text in a row")};
    struct slice_option sides = lint_logical(name);
    if (!sides.some)
        return (struct slice_option){};
    return (struct slice_option){true,
                                 format("; CSS's logical `{}` is not admitted: write {}", name, sides.value)};
}
