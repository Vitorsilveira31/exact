// contract/syntax/src/normalize_vnext.rs
#include "syntax.h"

static void normalize_vnext_ensure_media_resource(struct ast_file *file, struct slice_slice_pair_list needed);
static bool normalize_vnext_fold_media_rows(struct ast_attr_list *attrs, struct ast_attr_list rows,
                                            struct syntax_error *error);
static bool normalize_vnext_fold_element_media(struct ast_node_list *nodes, bool used,
                                               struct syntax_error *error);

// Whether `shape` has a field for every needed name.
static bool shape_has_fields(const struct ast_shape_decl *shape, struct slice_slice_pair_list needed) {
    EACH (need, needed) {
        bool found = false;
        EACH (field, shape->fields)
            if (slice_equal(field->name, need->first)) {
                found = true;
                break;
            }
        if (!found)
            return false;
    }
    return true;
}

// Whether `value` nests no deeper than `remaining` levels.
static bool media_value_fits(const struct expr *value, size_t remaining) {
    if (!remaining)
        return false;
    EACH (operand, expr_operands(value))
        if (!media_value_fits(*operand, remaining - 1))
            return false;
    return true;
}

// Removes the width rows from `attrs`, keeping the others in order, and returns the removed rows in order.
static struct ast_attr_list extract_width_rows(struct ast_attr_list *attrs) {
    struct ast_attr_list rows = {};
    struct ast_attr_list kept = {};
    EACH (attr, *attrs) {
        if (slice_starts(attr->name, WIDTH_PREFIX))
            PUSH(&rows, *attr);
        else
            PUSH(&kept, *attr);
    }
    *attrs = kept;
    return rows;
}

// normalize_vnext.rs:701-754
// Reuse a viewport only if it answers every query even when the app's gates are closed.
static void normalize_vnext_ensure_media_resource(struct ast_file *file,
                                                  struct slice_slice_pair_list needed) {
    struct ast_component *root = &file->components.at[0];
    EACH (r, root->resources) {
        if (!slice_equal(r->source, TEXT("exactViewport")) || !inline_reads_device(r))
            continue;
        if (r->shape.kind != TYPE_EXPR_NAMED)
            continue;
        struct slice shape = r->shape.named.name;
        bool fits = false;
        EACH (s, file->shapes)
            if (slice_equal(s->name, shape) && shape_has_fields(s, needed)) {
                fits = true;
                break;
            }
        if (fits) {
            name_spans_vnext_mut(&file->names)->media_viewport = (struct slice_option){true, r->name};
            return;
        }
    }
    name_spans_vnext_mut(&file->names)->media_viewport = (struct slice_option){true, EXACT_RM_RESOURCE};
    struct syntax_span span = root->span;
    bool has_shape = false;
    EACH (sh, file->shapes)
        if (slice_equal(sh->name, EXACT_RM_SHAPE))
            has_shape = true;
    if (!has_shape) {
        struct ast_field_list fields = {};
        EACH (need, needed) {
            struct ast_field field = {need->first, {TYPE_EXPR_NAMED, .named = {need->second, span}}, span};
            PUSH(&fields, field);
        }
        struct ast_shape_decl shape_decl = {EXACT_RM_SHAPE, fields, span};
        PUSH(&file->shapes, shape_decl);
    }
    bool has_resource = false;
    EACH (r, root->resources)
        if (slice_equal(r->name, EXACT_RM_RESOURCE))
            has_resource = true;
    if (!has_resource) {
        struct resource_decl resource = {
            .name = EXACT_RM_RESOURCE,
            .source = TEXT("exactViewport"),
            .shape = {TYPE_EXPR_NAMED, .named = {EXACT_RM_SHAPE, span}},
            .span = span,
        };
        PUSH(&root->resources, resource);
    }
}

// normalize_vnext.rs:757-787
// Each later guard falls back to the value selected by preceding rows.
static bool normalize_vnext_fold_media_rows(struct ast_attr_list *attrs, struct ast_attr_list rows,
                                            struct syntax_error *error) {
    EACH (row, rows) {
        if (slice_starts(row->name, WIDTH_PREFIX))
            row->name = slice_from(row->name, WIDTH_PREFIX.length);
        struct ast_attr *folded = nullptr;
        EACH (existing, *attrs)
            if (slice_equal(existing->name, row->name)) {
                folded = existing;
                break;
            }
        if (folded) {
            struct expr base = REPLACE(&folded->value, row->value);
            if (folded->value.kind != EXPR_TERNARY)
                UNREACHABLE("the parser guards every media row");
            *folded->value.ternary.no = base;
        } else {
            PUSH(attrs, *row);
            folded = LAST(*attrs);
        }
        if (!media_value_fits(&folded->value, MAX_TREE_DEPTH)) {
            *error = (struct syntax_error){
                TEXT("syntax-expression-depth"),
                format("reduce the number of media queries or simplify the values for `{}`", folded->name),
                expr_span(&folded->value),
            };
            return false;
        }
    }
    return true;
}

// normalize_vnext.rs:789-827
bool normalize_vnext_fold_media(struct ast_file *file, struct syntax_error *error) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    bool has_elements = vnext && vnext->element_media;
    bool has_media = false;
    EACH (style, file->styles)
        has_media |= style->media.count > 0;
    if (!has_elements && !has_media)
        return true;
    struct slice_set_slice_set_pair uses = normalize_vnext_media_uses(file);
    struct slice_set styles = uses.first;
    struct slice_set elements = uses.second;
    bool width = elements.count > 0;
    bool motion = false;
    EACH (style, file->styles) {
        if (!slice_set_has(styles, style->name))
            continue;
        struct ast_attr_list rows = TAKE(&style->media);
        EACH (row, rows) {
            if (slice_starts(row->name, WIDTH_PREFIX))
                width = true;
            else
                motion = true;
        }
        TRY(normalize_vnext_fold_media_rows(&style->attrs, rows, error));
    }
    if (has_elements) {
        EACH (c, file->components)
            TRY(normalize_vnext_fold_element_media(&c->view, slice_set_has(elements, c->name), error));
    }
    struct slice_slice_pair_list needed = {};
    if (motion)
        PUSH(&needed, {TEXT("prefersReducedMotion"), TEXT("bool")});
    if (width)
        PUSH(&needed, {TEXT("width"), TEXT("number")});
    if (needed.count)
        normalize_vnext_ensure_media_resource(file, needed);
    return true;
}

// normalize_vnext.rs:829-845
static bool normalize_vnext_fold_element_media(struct ast_node_list *nodes, bool used,
                                               struct syntax_error *error) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct ast_attr_list *attrs = &node->element.attrs;
            struct ast_attr_list rows = extract_width_rows(attrs);
            if (used)
                TRY(normalize_vnext_fold_media_rows(attrs, rows, error));
        }
        EACH (kids, ast_node_child_lists_mut(node))
            TRY(normalize_vnext_fold_element_media(*kids, used, error));
    }
    return true;
}

// normalize_vnext.rs:848-862
struct ast_attr_list normalize_vnext_merge_attrs(struct ast_attr_list base, struct ast_attr_list overrides) {
    struct ast_attr_list out = {};
    EACH (a, base) {
        bool overridden = false;
        EACH (o, overrides)
            if (slice_equal(o->name, a->name)) {
                overridden = true;
                break;
            }
        if (!overridden)
            PUSH(&out, ast_attr_clone(a));
    }
    EACH (o, overrides) {
        struct ast_attr row = ast_attr_clone(o);
        const struct ast_attr *under = nullptr;
        EACH_BACK (a, base)
            if (slice_equal(a->name, row.name)) {
                under = a;
                break;
            }
        if (under)
            media_over(&row.value, &under->value);
        PUSH(&out, row);
    }
    return out;
}

// normalize_vnext.rs:864-953
bool normalize_vnext_normalize_component(struct ast_component *c, const struct v_next_syntax *vnext,
                                         struct slice_style_decl_map styles,
                                         struct slice_slice_slice_type_expr_triple_map pairs,
                                         struct ast_shape_decl_list shapes, bool is_route,
                                         struct syntax_error *error) {
    // 1. Resolve `TypeExpr::Infer` on resources from `source_shapes` or built-in host shapes (`LLP 1259.004`).
    EACH (r, c->resources) {
        if (r->shape.kind != TYPE_EXPR_INFER)
            continue;
        struct syntax_span span = r->shape.infer;
        const struct type_expr *inferred = slice_type_expr_map_get(vnext->source_shapes, r->source);
        if (inferred)
            r->shape = type_expr_clone(inferred);
        else if (slice_is(r->source, "exactTime"))
            r->shape = (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("ExactTime"), span}};
        else if (slice_is(r->source, "exactAccount"))
            r->shape = (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("ExactAccount"), span}};
        else {
            *error = (struct syntax_error){
                TEXT("syntax-expected"),
                format("resource `{}` calls external source `{}` without `as shape T`: add `as shape <Type>` "
                       "or declare `source {}` in this file",
                       r->name, r->source, r->source),
                r->span,
            };
            return false;
        }
    }

    // 2. Normalize view nodes (`style=[...]`, `list` `@section`s, `with style` validation, `Empty`).
    struct ast_node_list view = {};
    TRY(view_normalize_view_nodes(c->view, styles, &view, error));
    c->view = view;

    TRY(bind_desugar_binds(c, pairs, error));

    // 2b. Attach `chrome` `title`/`bar` on single-element route roots pre-inlining so dynamic
    //     references to props/state/resources get rewritten by `rewrite_component_outcomes` and
    //     `inline::expand`. `scroll-edge = primary`, `tab-bar`, and `lower-chrome-*` checks stay
    //     post-inlining in `contract/lower/src/chrome.rs`.
    if (is_route) {
        const struct chrome_decl *chrome = slice_chrome_decl_map_get(vnext->chrome, c->name);
        if (chrome && c->view.count == 1 && c->view.at[0].kind == AST_NODE_ELEMENT) {
            struct ast_node *node = &c->view.at[0];
            struct ast_attr_list *attrs = &node->element.attrs;
            struct ast_node_list *children = &node->element.children;
            if (chrome->title.some) {
                bool has_head = false;
                EACH (child, *children)
                    if (child->kind == AST_NODE_ELEMENT && slice_is(child->element.tag, "head"))
                        has_head = true;
                if (!has_head) {
                    struct ast_attr title = {
                        .name = TEXT("title"),
                        .value = expr_clone(&chrome->title.value),
                        .span = expr_span(&chrome->title.value),
                        .written = true,
                    };
                    struct ast_node head = {
                        .kind = AST_NODE_ELEMENT,
                        .element =
                            {
                                .tag = TEXT("head"),
                                .attrs = LIST_OF(struct ast_attr_list, title),
                                .span = chrome->span,
                            },
                    };
                    INSERT(children, 0, head);
                }
            }
            if (chrome->bar.some) {
                bool has_bar = false;
                EACH (a, *attrs)
                    if (slice_is(a->name, "navigationBar"))
                        has_bar = true;
                if (!has_bar) {
                    struct ast_attr bar = {
                        .name = TEXT("navigationBar"),
                        .value = expr_clone(&chrome->bar.value),
                        .span = expr_span(&chrome->bar.value),
                        .written = true,
                    };
                    PUSH(attrs, bar);
                }
            }
        }
    }

    // 3. Hoist gated resource `when cond` into declaring component's `derives` (`__gate_<r>`),
    //    then run lexically hygienic `Outcome` rewriting (`.ok`/`.err`/`is`/match subjects).
    outcome_rewrite_component_outcomes(c, shapes);

    return true;
}
