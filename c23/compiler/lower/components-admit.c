// contract/lower/src/components_admit.rs
#include "lower.h"

static const struct slice BAD_TAGS_1[] = {
    TEXT("dialog"), TEXT("dl"),  TEXT("g"),     TEXT("label"), TEXT("ol"),   TEXT("option"), TEXT("p"),
    TEXT("select"), TEXT("svg"), TEXT("table"), TEXT("text"),  TEXT("time"), TEXT("tr"),     TEXT("ul"),
};
const struct slice_list BAD_TAGS = {(void *)BAD_TAGS_1, 14, 0};
static const struct slice BODY_TAGS_1[] = {
    TEXT("view"),   TEXT("column"),   TEXT("row"),  TEXT("text"),     TEXT("image"),
    TEXT("hr"),     TEXT("progress"), TEXT("svg"),  TEXT("g"),        TEXT("path"),
    TEXT("circle"), TEXT("rect"),     TEXT("line"), TEXT("polyline"), TEXT("polygon"),
};
static const struct slice_list BODY_TAGS = {(void *)BODY_TAGS_1, 15, 0};
static const struct slice COMPONENTS_ADMIT_PLAIN_1[] = {
    TEXT("view"),   TEXT("column"),   TEXT("row"),    TEXT("button"),  TEXT("main"),
    TEXT("header"), TEXT("section"),  TEXT("nav"),    TEXT("article"), TEXT("aside"),
    TEXT("footer"), TEXT("fieldset"), TEXT("legend"),
};
const struct slice_list COMPONENTS_ADMIT_PLAIN = {(void *)COMPONENTS_ADMIT_PLAIN_1, 13, 0};
static const struct slice ROOTS_1[] = {TEXT("view"), TEXT("column"), TEXT("row"),
                                       TEXT("text"), TEXT("svg"),    TEXT("progress")};
static const struct slice_list ROOTS = {(void *)ROOTS_1, 6, 0};
static const struct slice PLACED_ATTRS_1[] = {
    TEXT("-exact-menu-keys"), TEXT("-exact-menu-remove"), TEXT("aria-actions"),
    TEXT("aria-details"),     TEXT("contextTarget"),      TEXT("delete"),
    TEXT("historyswipe"),     TEXT("listStyle"),          TEXT("navigate"),
    TEXT("popover"),          TEXT("requires"),           TEXT("role"),
    TEXT("surface"),          TEXT("swipeLeading"),       TEXT("swipeTrailing"),
    TEXT("wrap-flow"),
};
static const struct slice_list PLACED_ATTRS = {(void *)PLACED_ATTRS_1, 16, 0};

static bool components_admit_attr_is_literal(struct ast_attr_list attrs,
                                             struct slice_ast_attr_list_map styles, struct slice name,
                                             struct slice expected);
static bool components_admit_holds_page(struct ast_node_list children);

// components_admit.rs:66-70
bool components_admit_placed(const struct ast_attr *a) {
    return slice_list_has(PLACED_ATTRS, a->name) || slice_starts(a->name, TEXT("navigation"))
           || payload_is_handler(a->name, &a->value);
}

static bool display_only_attr(const struct ast_attr *a, bool classes) {
    if (slice_is(a->name, "a11y-merge") || components_admit_placed(a)
        || (!classes && slice_is(a->name, "class")))
        return false;
    EACH (e, expr_walk(&a->value))
        if ((*e)->kind == EXPR_IDENT && slice_equal((*e)->ident.name, EXACT_RM_RESOURCE))
            return false;
    return true;
}

static bool display_only_node(const struct ast_node *node, bool in_svg, bool classes) {
    if (node->kind == AST_NODE_ELEMENT) {
        struct slice tag = node->element.tag;
        if (!slice_list_has(BODY_TAGS, tag))
            return false;
        bool inner = slice_list_has(SVG_INNER_TAGS, tag);
        if (in_svg ? !(slice_is(tag, "svg") || inner) : inner)
            return false;
        EACH (a, node->element.attrs)
            if (!display_only_attr(a, classes))
                return false;
        return true;
    }
    switch (node->kind) {
    case AST_NODE_WHEN:
    case AST_NODE_MATCH:
    case AST_NODE_EACH:
        return !in_svg;
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
    case AST_NODE_WITH_STYLE:
    case AST_NODE_MATCH_ARMS:
    case AST_NODE_EMPTY:
    case AST_NODE_SECTION:
    case AST_NODE_SLOT:
    case AST_NODE_HOLE:
        return false;
    default:
        return true;
    }
}

// components_admit.rs:74-114
bool components_admit_display_only(const struct ast_component *c, bool classes) {
    if (c->view.count != 1 || c->view.at[0].kind != AST_NODE_ELEMENT)
        return false;
    struct slice root_tag = c->view.at[0].element.tag;
    if (!slice_list_has(ROOTS, root_tag))
        return false;
    bool in_svg = slice_is(root_tag, "svg");
    EACH (node, ast_node_walk(c->view))
        if (!display_only_node(*node, in_svg, classes))
            return false;
    return true;
}

// components_admit.rs:130-154
size_t components_admit_derive_depth(const struct ast_component *c) {
    if (!c->derives.count)
        return 1;
    struct slice_size_map first_index = {};
    for (uint32_t i = 0; i < c->derives.count; i++)
        slice_size_map_put(&first_index, c->derives.at[i].name, i);
    struct slice_set props = {};
    EACH (p, components_component_inputs(c))
        slice_set_add(&props, (*p)->name);
    struct size_list depth = {};
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&depth, 0);
    struct slice_set_size_list_pair reads = components_component_reads(c, true);
    struct expr_ref_list pending = {};
    EACH (i, reads.second) {
        size_t most = 0;
        PUSH(&pending, &c->derives.at[*i].expr);
        while (pending.count) {
            const struct expr *e = *POP(&pending);
            if (e->kind == EXPR_IDENT || e->kind == EXPR_CALL) {
                struct slice name = e->kind == EXPR_IDENT ? e->ident.name : e->call.name;
                const size_t *d = slice_size_map_get(first_index, name);
                if (d && *d != *i) {
                    if (depth.at[*d] > most)
                        most = depth.at[*d];
                } else if (slice_set_has(props, name) && most < 1) {
                    most = 1;
                }
            }
            EACH (operand, expr_operands(e))
                PUSH(&pending, *operand);
        }
        depth.at[*i] = most + 1;
    }
    size_t deepest = 1;
    for (uint32_t i = 0; i < depth.count; i++)
        if (depth.at[i] > deepest)
            deepest = depth.at[i];
    return deepest;
}

// components_admit.rs:157-175
// Whether an element's `class=` or own attributes set `name` to literal `value`.
static bool components_admit_attr_is_literal(struct ast_attr_list attrs,
                                             struct slice_ast_attr_list_map styles, struct slice name,
                                             struct slice expected) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a->value.kind == EXPR_STR && slice_equal(a->value.str.text, expected);
    const struct expr *class_value = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "class")) {
            class_value = &a->value;
            break;
        }
    if (!class_value || class_value->kind != EXPR_IDENT)
        return false;
    struct ast_attr_list *rows = slice_ast_attr_list_map_get(styles, class_value->ident.name);
    if (!rows)
        return false;
    EACH_BACK (a, *rows)
        if (slice_equal(a->name, name))
            return a->value.kind == EXPR_STR && slice_equal(a->value.str.text, expected);
    return false;
}

// components_admit.rs:179-195
// Whether a call's children hold the page's own scroll. The boxes around that scroller decide
// whether the window can scroll it, so the call stays inline and the plan has them all.
static bool components_admit_holds_page(struct ast_node_list children) {
    EACH (n, ast_node_walk(children)) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        EACH (word, node->element.positional)
            if (controls_is_scroll_document(node->element.tag, word))
                return true;
        EACH (a, node->element.attrs)
            if (slice_is(a->name, "document") && !(a->value.kind == EXPR_BOOL && !a->value.bool_.value))
                return true;
    }
    return false;
}

// Whether a use's action props are all supplied, each with an action of the right arity.
static bool use_fully_bound(const struct ast_component *caller, struct slice_size_map first_index,
                            struct slice_slice_types_ty_list_map_map untyped_actions, struct slice name,
                            struct ast_attr_list args) {
    const struct slice_types_ty_list_map *props =
        slice_slice_types_ty_list_map_map_get(untyped_actions, name);
    if (!props)
        return true;
    EACH (prop, *props) {
        const struct ast_attr *arg = nullptr;
        EACH (a, args)
            if (slice_equal(a->name, prop->key)) {
                arg = a;
                break;
            }
        struct slice_expr_list_pair_option split = {};
        if (arg)
            split = components_frames_split_action_arg(&arg->value);
        bool proved = false;
        if (split.some) {
            const size_t *i = slice_size_map_get(first_index, split.value.first);
            proved = i && caller->actions.at[*i].params.count == split.value.second.count + prop->value.count;
        }
        if (!proved)
            return false;
    }
    return true;
}

// Whether the `(name, span, popover)` site of a use is in `sites` with the same context.
static bool site_covered(struct slice_syntax_span_bool_triple_context_key_map sites, struct slice name,
                         struct syntax_span span, struct context_key_option ctx) {
    if (!ctx.some)
        return false;
    struct slice_syntax_span_bool_triple key = {name, span, ctx.value.popover_child};
    const struct context_key *found = slice_syntax_span_bool_triple_context_key_map_get(sites, key);
    return found && context_key_equal(*found, ctx.value);
}

// A use's walk state: the node and the flags of its nearest elements (see the stack below).
struct admit_use_walk {
    const struct ast_node *node;
    bool plain, pop, merged, bad, cell, canvas;
};
LIST(admit_use_stack, struct admit_use_walk);

static bool is_alertdialog(const struct expr *v) {
    return v->kind == EXPR_STR && slice_is(v->str.text, "alertdialog");
}

// components_admit.rs:202-320
struct slice_syntax_span_context_key_option_slice_option_triple_list_map components_admit_use_contexts(
    const struct ast_component *caller, struct slice_syntax_span_map task_frames,
    struct slice_ast_attr_list_map styles, struct slice_slice_set_map svg_tint_props,
    struct slice_slice_types_ty_list_map_map untyped_actions, bool (*boxed)(void *context, struct slice),
    void *context, bool strict) {
    // The action index is only read for a use with action props, so it is built only then.
    struct slice_size_map first_index = {};
    if (untyped_actions.count) {
        struct slice_list names = {};
        EACH (a, caller->actions)
            PUSH(&names, a->name);
        first_index = root_names_first(names);
    }
    struct slice_syntax_span_context_key_option_slice_option_triple_list_map out = {};
    // (node, nearest element plain, nearest element popover, under a11y-merge, bad ancestor, styled virtual cell,
    // in a canvas)
    struct admit_use_stack stack = {};
    EACH_BACK (n, caller->view) {
        struct admit_use_walk top = {n};
        PUSH(&stack, top);
    }
    while (stack.count) {
        struct admit_use_walk top = *POP(&stack);
        const struct ast_node *n = top.node;
        bool plain = top.plain, pop = top.pop, merged = top.merged, bad = top.bad, cell = top.cell,
             canvas = top.canvas;
        if (n->kind == AST_NODE_USE) {
            bool tint_ok = components_svg_tint_use_tint_proved(n->use.name, n->use.args, svg_tint_props);
            struct context_key_option ctx = {};
            struct slice_option bad_kind = {};
            if (!use_fully_bound(caller, first_index, untyped_actions, n->use.name, n->use.args))
                bad_kind = (struct slice_option){true, TEXT("unproved_action")};
            else if (!tint_ok)
                bad_kind = (struct slice_option){true, TEXT("unproved_tint")};
            else if (components_admit_holds_page(n->use.children))
                bad_kind = (struct slice_option){true, TEXT("page_scroll")};
            else if (plain && !bad && !(canvas && boxed(context, n->use.name))
                     && (!cell || slice_syntax_span_map_has(task_frames, n->use.name)))
                ctx = (struct context_key_option){true, {pop, merged}};
            else
                bad_kind = (struct slice_option){true, TEXT("tainted")};
            struct syntax_span_context_key_option_slice_option_triple_list *list =
                slice_syntax_span_context_key_option_slice_option_triple_list_map_entry(&out, n->use.name,
                                                                                        nullptr);
            struct syntax_span_context_key_option_slice_option_triple site = {n->use.span, ctx, bad_kind};
            PUSH(list, site);
            // Also inspect uses inside slot fill children.
            EACH_BACK (kid, n->use.children) {
                struct admit_use_walk next = {kid, plain, pop, merged, bad, cell, canvas};
                PUSH(&stack, next);
            }
            continue;
        }
        if (n->kind == AST_NODE_WITH_STYLE) {
            bad = bad || strict;
        } else if (n->kind == AST_NODE_ELEMENT) {
            struct slice tag = n->element.tag;
            struct ast_attr_list attrs = n->element.attrs;
            bool bad_button =
                slice_is(tag, "button")
                && !components_admit_attr_is_literal(attrs, styles, TEXT("appearance"), TEXT("none"));
            bool styled_list =
                slice_is(tag, "list")
                && !components_admit_attr_is_literal(attrs, styles, TEXT("listStyle"), TEXT("none"));
            bool virtual_cell = styled_list && collection_is_virtual_list(tag, attrs);
            bool a11y_merge = false, bad_a11y_merge = false, scoped = false;
            EACH (a, attrs) {
                if (slice_is(a->name, "a11y-merge")) {
                    a11y_merge = a11y_merge || (a->value.kind == EXPR_BOOL && a->value.bool_.value);
                    bad_a11y_merge = bad_a11y_merge || a->value.kind != EXPR_BOOL;
                }
                scoped = scoped || (slice_is(a->name, "role") && is_alertdialog(&a->value));
            }
            bool new_plain = slice_list_has(COMPONENTS_ADMIT_PLAIN, tag) && !bad_button;
            bool new_pop = vnext_is_popover(attrs);
            bool new_merged = merged || a11y_merge;
            bool new_bad = bad || slice_list_has(BAD_TAGS, tag) || bad_button
                           || (styled_list && !virtual_cell) || bad_a11y_merge || scoped;
            bool new_cell = cell || virtual_cell;
            bool new_canvas = canvas || slice_is(tag, "canvas");
            plain = new_plain;
            pop = new_pop;
            merged = new_merged;
            bad = new_bad;
            cell = new_cell;
            canvas = new_canvas;
        }
        EACH_BACK (kids, ast_node_child_lists(n))
            EACH_BACK (kid, *kids) {
                struct admit_use_walk next = {kid, plain, pop, merged, bad, cell, canvas};
                PUSH(&stack, next);
            }
    }
    return out;
}

// components_admit.rs:332-371
struct site_step components_admit_site_step(
    struct slice_syntax_span_context_key_option_slice_option_triple_list_map contexts,
    struct slice_syntax_span_context_key_option_slice_tuple_list body_sites,
    struct slice_syntax_span_bool_triple_context_key_map_option allowed,
    struct slice_syntax_span_bool_triple_context_key_map sites) {
    // A nested call needs its caller's context. Reconsider the child after
    // expanding the parent, which may expose other shareable calls.
    struct slice_set uncovered = {};
    EACH (b, body_sites)
        if (!site_covered(sites, b->first, b->second, b->third))
            slice_set_add(&uncovered, b->fourth);
    if (uncovered.count)
        return (struct site_step){.kind = SITE_STEP_INLINE, .inline_ = {uncovered, true}};
    bool allowed_is_sites =
        allowed.some && slice_syntax_span_bool_triple_context_key_map_equal(allowed.value, sites);
    EACH (e, contexts) {
        bool any = false;
        EACH (t, e->value)
            if (!site_covered(sites, e->key, t->first, t->second)) {
                any = true;
                break;
            }
        if (any) {
            if (!uncovered.count && !allowed_is_sites)
                return (struct site_step){.kind = SITE_STEP_FILTER};
            slice_set_add(&uncovered, e->key);
        }
    }
    if (!uncovered.count)
        return (struct site_step){.kind = SITE_STEP_READY};
    return (struct site_step){.kind = SITE_STEP_INLINE, .inline_ = {uncovered, false}};
}

// The repeated `id=` literals of an expanded root, scanned at most once.
struct admit_ids {
    const struct expanded *expanded;
    bool scanned;
    struct slice_set repeated;
};

static void admit_ids_scan(struct admit_ids *check) {
    check->scanned = true;
    struct slice_set seen = {};
    EACH (n, ast_node_walk(check->expanded->root.view)) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        EACH (a, node->element.attrs)
            if (slice_is(a->name, "id") && a->value.kind == EXPR_STR
                && !slice_set_add(&seen, a->value.str.text))
                slice_set_add(&check->repeated, a->value.str.text);
    }
}

static bool admit_id_command(void *context, struct slice name, struct expr_list args) {
    struct admit_ids *check = context;
    if (!slice_in(name, "focus", "selectText", "scrollIntoView") || !args.count
        || args.at[0].kind != EXPR_STR)
        return false;
    if (check->expanded->unexpanded.count)
        return true;
    if (!check->scanned)
        admit_ids_scan(check);
    return slice_set_has(check->repeated, args.at[0].str.text);
}

// components_admit.rs:440-466
bool components_admit_needs_expanded_ids(const struct ast_file *file, const struct expanded *expanded) {
    struct admit_ids check = {expanded, false, {}};
    EACH (c, file->components)
        EACH (a, c->actions)
            if (inline_any_command(a->body, admit_id_command, &check))
                return true;
    return false;
}
