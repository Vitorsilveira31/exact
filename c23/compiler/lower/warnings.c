// contract/lower/src/warnings.rs
#include "lower.h"

static const struct slice WARNINGS_BOXES_1[] = {
    TEXT("view"),    TEXT("box"),    TEXT("column"),  TEXT("row"),   TEXT("header"), TEXT("nav"),
    TEXT("section"), TEXT("footer"), TEXT("article"), TEXT("aside"), TEXT("main"),
};
const struct slice_list WARNINGS_BOXES = {(void *)WARNINGS_BOXES_1, 11, 0};

// The nodes a walk still has to visit, with what each one inherits.
struct warnings_frame {
    const struct ast_node *node;
    bool in_root;
    struct slice_option back;
};
LIST(warnings_frame_list, struct warnings_frame);

static void warnings_push_fresh(struct lower_error_list *out, struct lower_error_option error, bool fresh) {
    if (fresh && error.some)
        PUSH(out, error.value);
}

static struct ast_attr_list_option warnings_style_attrs(void *context, struct slice name) {
    const struct style_decl_list *styles = context;
    EACH (style, *styles)
        if (slice_equal(style->name, name))
            return (struct ast_attr_list_option){true, style->attrs};
    return (struct ast_attr_list_option){};
}

// warnings.rs:70-79
struct lower_error_list_lower_error_syntax_span_list_pair_list_pair warnings_refusals_view(
    const struct ast_file *file, const struct expanded *expanded, struct slice_option platform) {
    struct lower_error_list_lower_error_syntax_span_list_pair_list_pair refused =
        names_refusals(file, expanded);
    EXTEND(&refused.first, required_header_refusals(expanded->root.view, file));
    EXTEND(&refused.first, count_refusals(expanded, file, platform));
    return refused;
}

// warnings.rs:82-89
struct lower_error_list warnings(const struct types_checked *checked, struct slice_option platform) {
    struct lower_cx cx = {.shortcut_platform = platform, .named_host = platform};
    return warnings_with_text_styles(
        &cx, checked, (struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map){},
        (struct lower_error_list){});
}

// warnings.rs:92-98
struct ast_attr_list warnings_class_rows(struct ast_attr_list attrs, struct style_decl_list styles) {
    struct ast_attr_ref_list_option rows = width_rows(attrs, styles);
    struct ast_attr_list out = {};
    if (rows.some)
        EACH (row, rows.value)
            PUSH(&out, ast_attr_clone(*row));
    return out;
}

// warnings.rs:102-283
struct lower_error_list warnings_with_text_styles(
    struct lower_cx *cx, const struct types_checked *checked,
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
    struct lower_error_list out) {
    const struct ast_component *root = &checked->expanded.root;
    struct controlled controlled = roles_controlled(root->view);
    bool ios = icons_concerns_ios(cx);
    if (ios)
        routeless_header_check(checked, &out);
    // Track the navigation root (the outermost `navigationKey`) and its `navigationBack`.
    menu_rows_notes(root->view, &out);
    tint_tints(root->view, checked->file, lowered, &out);
    struct warnings_frame_list stack = {};
    EACH_BACK (node, root->view)
        PUSH(&stack, ((struct warnings_frame){node, false, {}}));
    struct u32_u32_u32_u32_tuple_set seen = {};
    struct lower_error_list platform = {};
    struct syntax_span_slice_pair_set symbols = {};
    bool transform_drag = false;
    while (stack.count) {
        struct warnings_frame frame = *POP(&stack);
        const struct ast_node *node = frame.node;
        bool in_root = frame.in_root;
        struct slice_option back = frame.back;
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct expr_list positional = node->element.positional;
            struct ast_attr_list attrs = node->element.attrs;
            struct ast_node_list children = node->element.children;
            // A component used twice is inlined twice: one line for its source.
            struct syntax_span span = ast_node_span(node);
            bool fresh = u32_u32_u32_u32_tuple_set_add(
                &seen, (struct u32_u32_u32_u32_tuple){span.source_id, span.line, span.col, span.end_col});
            // @ref LLP 1116.007 D3.1 — a symbol by another spelling than its role.
            const struct expr *image =
                slice_is(tag, "image") && positional.count ? &positional.at[0] : nullptr;
            const struct ast_attr *tip = nullptr;
            EACH (attr, attrs)
                if (slice_is(attr->name, "tipImage")) {
                    tip = attr;
                    break;
                }
            if (image)
                EXTEND(&out, symbols_aliases(cx, image, &platform, &symbols));
            if (tip)
                EXTEND(&out, symbols_aliases(cx, &tip->value, &platform, &symbols));
            warnings_push_fresh(&out, roles_button(tag, children), fresh);
            warnings_push_fresh(&out, roles_dialog_role(tag, attrs, span), fresh);
            warnings_push_fresh(&out, roles_level_without_heading(tag, attrs), fresh);
            warnings_push_fresh(&out, roles_keys(attrs, children, span, &controlled), fresh);
            if (fresh)
                line_height_multiplier(attrs, &out);
            transform_drag |= warnings_has(attrs, TEXT("transformDragFor"));
            bool keyed = warnings_has(attrs, TEXT("navigationKey"));
            // @ref LLP 1116.010 D5 — a name or a key that meets nothing.
            miswiring_swipe(attrs, children, fresh, &out);
            if (slice_is(tag, "image"))
                miswiring_image_source(positional.count ? positional.at : nullptr, fresh, &out);
            if (keyed && !in_root) {
                struct syntax_span_option declared = {};
                if (checked->file->routes.some)
                    declared = (struct syntax_span_option){true, checked->file->routes.value.span};
                miswiring_navigation_keys(attrs, children, declared, fresh, &out);
            }
            miswiring_navigation_split(tag, attrs, keyed, keyed && !in_root, fresh, &out);
            bool route = in_root && keyed && !warnings_has(attrs, TEXT("navigationBack"));
            // A route that says it has no bar (LLP 1115.000 D5.2) draws its header as written.
            struct slice_option bar = warnings_literal(attrs, TEXT("navigationBar"));
            bool no_bar = bar.some && slice_is(bar.value, "none");
            if (ios && route && !no_bar) {
                header_bar_route_header(children, (struct ast_node_ref_list){}, checked->file->styles, &out);
                nested_header(children, &out);
                fixed_beside((struct slice_ast_attr_list_pair){tag, attrs}, children, checked->file->styles,
                             &out);
            }
            if (ios && route && back.some)
                warnings_drawn_back(attrs, children, back.value, &out);
            if (ios && fresh)
                tabs_above_tabs(children, checked->file->styles, &out);
            struct slice_option role = warnings_literal(attrs, TEXT("role"));
            if (role.some && slice_is(role.value, "tablist")) {
                tabs_single_tab(node, &out);
                tabs_search_tab(node, &out);
            }
            struct slice_option next_back = back;
            if (keyed && !in_root) {
                next_back = warnings_literal(attrs, TEXT("navigationBack"));
                if (next_back.some && !next_back.value.length)
                    next_back = (struct slice_option){};
            }
            bool next_in_root = in_root || keyed;
            EACH_BACK (child, children)
                PUSH(&stack, ((struct warnings_frame){child, next_in_root, next_back}));
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            for (uint32_t i = lists.count; i-- > 0;) {
                EACH_BACK (child, lists.at[i])
                    PUSH(&stack, ((struct warnings_frame){child, in_root, back}));
            }
        }
    }
    data_in_data(cx, checked->file, &platform, &symbols, &out);
    EACH (style, checked->file->styles)
        line_height_multiplier(style->attrs, &out);
    EXTEND(&out, screens_screen_by_state(checked));
    // A `replace` the router refuses on a root route's screen, a `select` after a push.
    EXTEND(&out, root_replace_router(checked));
    EXTEND(&out, counts_count_plural(checked));
    // @ref LLP 1116.016 D4 — a row that searches another data list; LLP 1017.003 D3, its own; LLP 1142 D6, a key by position.
    EXTEND(&out, rows_row_lookup(checked));
    // @ref LLP 1116.020 D1 — a `delete=` no list row holds.
    EXTEND(&out, swipe_rows_unplaced(root->view, checked->file->styles, cx->shortcut_platform));
    // @ref LLP 1116.011 D2.1 — a RoundButton label of more than a word.
    EXTEND(&out, parts_round_button_label(checked));
    // @ref LLP 1116.020 D5 — an empty state drawn as a list's row.
    EXTEND(&out, parts_empty_state_in_list(checked));
    // @ref LLP 1116.021 D7 — a summary card in a grouped list's card.
    EXTEND(&out, parts_summary_card_in_list(checked));
    // @ref LLP 1121 D8 — a node's own state part it never meets.
    states_dead(checked, &out);
    clock_performance_now(root, checked->file, &out);
    warnings_sounds_undeclared(checked, &out);
    geometry_unnamed(checked, &out);
    navigation_back_unnamed(checked, &out);
    if (transform_drag) {
        transform_owners(checked, &out);
        transform_drag_check(root->view, checked->file->styles, &out);
    }
    // @ref LLP 1027.005 D6 — an identifying argument of the launch's own.
    launch_identity(root, checked->file, &out);
    // @ref LLP 1240.002 D4 — gating a `keep` resource on `!pending(r)` / `r is Ok` hides commit 0.
    launch_keep_gated_by_pending(root, &out);
    stale_answer_check(checked, &out);
    signed_out_answer_check(checked, &out);
    first_page_check(checked, &out);
    saved_size_check(checked, &out);
    unheard_failure_check(checked, &out);
    byte_bound_check(checked, &out);
    shared_then_check(checked, &out);
    struct width_style_index styles = width_style_index_new(checked->file->styles);
    width_padding(root->view, &styles, &out);
    scroll_bound_scroll_grows(root->view, checked->file->styles, &out);
    container_flex_on_block(root->view, checked->file->styles, &out);
    width_text_px_width(root->view, &styles, lowered, &out);
    svg_use_foreign_object(root->view, &out);
    borders_check(root->view, checked->file->styles, &out);
    if (cx->ios_target)
        plain_field_check(root, checked->file->styles, &out);
    EACH (warning, analyze_warnings(checked))
        PUSH(&out, ((struct lower_error){warning->id, warning->message, warning->span}));
    // @ref LLP 1121 D15 — the design's values of params the app no longer has.
    if (checked->file->design.some) {
        const struct design_source *source = &checked->file->design.value;
        struct design design = {};
        struct forma_diagnostic_list diagnostics = {};
        if (syntax_parse(source->text, &design, &diagnostics))
            EXTEND(&out, anatomy_unknown_params(&design, params_tokens(checked->file), checked->file,
                                                source->source_id));
    }
    warning_rank_keep_first(&out);
    EXTEND(&out, platform);
    control_roles_unreachable(cx, root->view, checked->file->styles, &out);
    style_hosts_undrawn(cx, root->view, checked->file->styles, &out);
    style_hosts_wrapped_text_fit(cx, root->view, checked->file->styles, &out);
    struct theme_decl_option theme = theme_decl(checked->file);
    struct warnings_tokens tokens = {scheme_one_scheme_tokens(checked->file), !checked->file->theme.some};
    warnings_one_scheme(root, checked->file->styles, checked->file->fns, theme.some ? &theme.value : nullptr,
                        &tokens, &out);
    return error_distinct_errors(theme_shown_errors(cx, out));
}

// warnings.rs:294-296
bool warnings_has(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return true;
    return false;
}

// warnings.rs:298-323
struct ast_attr_list_option warnings_styled_attrs(struct slice tag, struct ast_attr_list attrs,
                                                  struct style_decl_list styles) {
    struct tag_option element = tags_tag(tag);
    if (!element.some)
        return (struct ast_attr_list_option){};
    struct generated_style_id_expr_pair_list unwritten = {};
    EACH (fixed, element.value.fixed_styles)
        PUSH(&unwritten, ((struct generated_style_id_expr_pair){
                             fixed->first, {.kind = EXPR_STR, .str = {.text = fixed->second}}}));
    struct slice_ast_attr_list_pair_option rows = {};
    struct lower_error error = {};
    if (!class_rows(attrs, warnings_style_attrs, &styles, unwritten, &rows, &error))
        return (struct ast_attr_list_option){};
    struct ast_attr_list class = rows.some ? rows.value.second : (struct ast_attr_list){};
    struct ast_attr_list result = {};
    EACH (row, class)
        PUSH(&result, *row);
    EACH (attr, attrs)
        if (!slice_is(attr->name, "class"))
            PUSH(&result, ast_attr_clone(attr));
    return (struct ast_attr_list_option){true, result};
}

// warnings.rs:326-336
struct slice_option warnings_literal(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (attr, attrs)
        if (slice_equal(attr->name, name))
            return attr->value.kind == EXPR_STR ? (struct slice_option){true, attr->value.str.text}
                                                : (struct slice_option){};
    return (struct slice_option){};
}

// warnings.rs:339-345
bool warnings_computed(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (attr, attrs)
        if (slice_equal(attr->name, name))
            return attr->value.kind != EXPR_STR;
    return false;
}

// warnings.rs:353-358
struct ast_node_list warnings_kids(const struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT)
        return node->element.children;
    return (struct ast_node_list){};
}

// warnings.rs:361-375
bool warnings_metadata(const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT: {
        struct tag_option element = tags_tag(node->element.tag);
        return element.some && generated_node_type_is_metadata(element.value.node_type);
    }
    case AST_NODE_WHEN:
    case AST_NODE_MATCH:
    case AST_NODE_MATCH_ARMS:
    case AST_NODE_EACH:
    case AST_NODE_LET:
    case AST_NODE_WITH_STYLE: {
        struct ast_node_ref_list children = ast_node_children(node);
        EACH (child, children)
            if (!warnings_metadata(*child))
                return false;
        return true;
    }
    case AST_NODE_EMPTY:
        return true;
    default:
        return false;
    }
}

// warnings.rs:377-379
struct ast_node_list warnings_after_metadata(struct ast_node_list nodes) {
    uint32_t taken = 0;
    while (taken < nodes.count && warnings_metadata(&nodes.at[taken]))
        taken++;
    return SUBLIST(nodes, taken, nodes.count);
}
