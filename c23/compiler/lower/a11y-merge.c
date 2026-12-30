// contract/lower/src/a11y_merge.rs
#include "lower.h"

#define MERGED_DETAILS TEXT("-exact-merged-details")

static void a11y_merge_walk_nodes(struct ast_node_list *nodes, struct slice_expr_option_map_option templates,
                                  struct lower_error_list *errors);
static void a11y_merge_mark_details(struct ast_node_list *nodes, struct slice names, uint32_t owner);
static bool a11y_merge_extract_node(struct ast_node *node, struct slice_expr_option_map_option templates,
                                    struct expr_option *out, struct lower_error *error);
static bool a11y_merge_extract_element(struct ast_node *node, struct slice_expr_option_map_option templates,
                                       struct expr_option *out, struct lower_error *error);
static struct expr_option a11y_merge_own_label(struct ast_attr_list attrs);
static struct expr_option a11y_merge_join_text(struct expr_list positional, struct expr_option inner,
                                               struct syntax_span span);
static struct expr a11y_merge_while_shown(struct expr text, struct a11y_visibility visibility,
                                          struct syntax_span span);
static bool a11y_merge_extract_when(struct ast_node *node, struct slice_expr_option_map_option templates,
                                    struct expr_option *out, struct lower_error *error);

// a11y_merge.rs:24-29
bool a11y_merge_needs_pass(struct ast_node_list nodes) {
    EACH (n, ast_node_walk(nodes)) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        EACH (attr, node->element.attrs)
            if (slice_is(attr->name, "a11y-merge"))
                return true;
    }
    return false;
}

// a11y_merge.rs:32-34
bool a11y_merge_lower_a11y_merge(struct ast_node_list *nodes, struct lower_error_list *error) {
    return a11y_merge_lower_a11y_merge_with_templates(nodes, (struct slice_expr_option_map_option){}, error);
}

// a11y_merge.rs:38-49
bool a11y_merge_lower_a11y_merge_with_templates(struct ast_node_list *nodes,
                                                struct slice_expr_option_map_option templates,
                                                struct lower_error_list *error) {
    struct lower_error_list errors = {};
    a11y_merge_walk_nodes(nodes, templates, &errors);
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}

// a11y_merge.rs:55-74
bool a11y_merge_component_template(const struct ast_file *file, const struct ast_component *c,
                                   struct expr_option *out, struct lower_error *error) {
    struct ast_binding_ref_expr_pair_list resolved = {};
    struct syntax_error resolve_error = {};
    if (!derives_resolved_derives(c, &resolved, &resolve_error)) {
        *error = (struct lower_error){resolve_error.id, resolve_error.message, resolve_error.span};
        return false;
    }
    struct slice_expr_map derive_map = {};
    EACH (pair, resolved)
        slice_expr_map_put(&derive_map, pair->first->name, pair->second);
    struct ast_node_list view = ast_node_list_clone(c->view);
    struct expr_option extracted = {};
    if (!a11y_merge_extract_nodes(&view, c->span, (struct slice_expr_option_map_option){}, &extracted, error))
        return false;
    *out = (struct expr_option){};
    if (extracted.some) {
        struct expr label = subst_values(&extracted.value, derive_map);
        *out = (struct expr_option){true, ast_file_bind_data(file, label, c)};
    }
    return true;
}

// a11y_merge.rs:78-81
bool a11y_merge_mark_merged_view(struct ast_node_list *nodes, struct syntax_span span,
                                 struct lower_error *error) {
    struct expr_option ignored = {};
    return a11y_merge_extract_nodes(nodes, span, (struct slice_expr_option_map_option){}, &ignored, error);
}

// An element that the user operates: a control, or one with a press handler.
static bool a11y_merge_operates(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    if (names_kind(node->element.tag, node->element.attrs).some)
        return true;
    EACH (a, node->element.attrs)
        if (slice_is(a->name, "press"))
            return true;
    return false;
}

// a11y_merge.rs:86-114
void a11y_merge_one_stop(struct ast_attr_list *attrs, struct ast_node_list *children,
                         struct syntax_span span) {
    bool operated = false;
    EACH (n, ast_node_walk(*children))
        operated |= a11y_merge_operates(*n);
    struct ast_attr *role = nullptr;
    EACH_BACK (a, *attrs) {
        if (slice_is(a->name, "role")) {
            role = a;
            break;
        }
    }
    bool grouped = role && role->value.kind == EXPR_STR && slice_is(role->value.str.text, "group");
    bool named = false;
    EACH (a, *attrs)
        named |= slice_in(a->name, "aria-label", "aria-labelledby");
    if (operated || named || (role && !grouped))
        return;
    struct lower_error failure = {};
    struct expr_option value = {};
    if (!a11y_merge_extract_nodes(children, span, (struct slice_expr_option_map_option){}, &value, &failure)
        || !value.some)
        return;
    PUSH(attrs, {TEXT("aria-label"), value.value, span, false});
    if (!grouped)
        PUSH(attrs, {TEXT("role"), (struct expr){EXPR_STR, .str = {TEXT("group"), span}}, span, false});
}

// a11y_merge.rs:116-189
static void a11y_merge_walk_nodes(struct ast_node_list *nodes, struct slice_expr_option_map_option templates,
                                  struct lower_error_list *errors) {
    EACH (node, *nodes) {
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_mut_binds_pair_list lists = ast_node_scoped_child_lists_mut(node);
            EACH (pair, lists)
                a11y_merge_walk_nodes(pair->first, templates, errors);
            continue;
        }
        struct ast_attr_list *attrs = &node->element.attrs;
        struct ast_node_list *children = &node->element.children;
        // First process nested elements bottom-up so inner merges resolve cleanly.
        a11y_merge_walk_nodes(children, templates, errors);

        uint32_t pos = 0;
        while (pos < attrs->count && !slice_is(attrs->at[pos].name, "a11y-merge"))
            pos++;
        if (pos == attrs->count)
            continue;
        struct ast_attr merge_attr = attrs->at[pos];
        REMOVE(attrs, pos, 1);
        if (merge_attr.value.kind != EXPR_BOOL) {
            PUSH(errors,
                 {TEXT("lower-attr-value"),
                  TEXT("`a11y-merge` expects a boolean literal (`true` or `false`)"), merge_attr.span});
            continue;
        }
        if (!merge_attr.value.bool_.value)
            continue;
        struct ast_attr *existing = nullptr;
        EACH (a, *attrs) {
            if (slice_is(a->name, "aria-label")) {
                existing = a;
                break;
            }
        }
        if (existing) {
            PUSH(errors,
                 {TEXT("lower-a11y-merge-conflict"),
                  TEXT("`a11y-merge=true` conflicts with an explicit `aria-label=` on the same element; "
                       "remove one"),
                  existing->span});
            continue;
        }
        struct slice_option names = menu_rows_literal(*attrs, TEXT("aria-details"));
        if (names.some)
            a11y_merge_mark_details(children, names.value, node->element.instance);
        struct lower_error failure = {};
        struct expr_option label = {};
        if (!a11y_merge_extract_nodes(children, node->element.span, templates, &label, &failure)) {
            PUSH(errors, failure);
        } else if (label.some) {
            PUSH(attrs, {TEXT("aria-label"), label.value, merge_attr.span, false});
        } else {
            PUSH(errors,
                 {TEXT("lower-a11y-merge-empty"),
                  TEXT("`a11y-merge=true` found no visible text or child `aria-label`/`alt` to merge"),
                  merge_attr.span});
        }
    }
}

// Marks a list of details inside the merged element that offers them.
// a11y_merge.rs:191-219
static void a11y_merge_mark_details(struct ast_node_list *nodes, struct slice names, uint32_t owner) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice_option id = menu_rows_literal(node->element.attrs, TEXT("id"));
            bool named = id.some && slice_list_has(slice_split_ascii_whitespace(names), id.value);
            if (slice_is(node->element.tag, "dl") && named && node->element.instance == owner)
                PUSH(&node->element.attrs,
                     {MERGED_DETAILS, (struct expr){EXPR_BOOL, .bool_ = {true, node->element.span}},
                      node->element.span, false});
        }
        struct ast_node_list_mut_binds_pair_list lists = ast_node_scoped_child_lists_mut(node);
        EACH (pair, lists)
            a11y_merge_mark_details(pair->first, names, owner);
    }
}

// a11y_merge.rs:224-231
struct ast_attr_option_option a11y_merge_details(const struct ast_attr *attr, bool native_scene) {
    if (!slice_equal(attr->name, MERGED_DETAILS))
        return (struct ast_attr_option_option){};
    if (!native_scene)
        return (struct ast_attr_option_option){true, {}};
    struct ast_attr hidden = ast_attr_clone(attr);
    hidden.name = TEXT("aria-hidden");
    return (struct ast_attr_option_option){true, {true, hidden}};
}

// a11y_merge.rs:235-247
bool a11y_merge_extract_nodes(struct ast_node_list *nodes, struct syntax_span span,
                              struct slice_expr_option_map_option templates, struct expr_option *out,
                              struct lower_error *error) {
    struct expr_list parts = {};
    EACH (node, *nodes) {
        struct expr_option part = {};
        if (!a11y_merge_extract_node(node, templates, &part, error))
            return false;
        if (part.some)
            PUSH(&parts, part.value);
    }
    *out = a11y_merge_join_parts(parts, span);
    return true;
}

// a11y_merge.rs:251-268
// Views nest hundreds of levels deep and each level is on the stack, so every arm that holds
// expressions has a function of its own.
static bool a11y_merge_extract_node(struct ast_node *node, struct slice_expr_option_map_option templates,
                                    struct expr_option *out, struct lower_error *error) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return a11y_merge_extract_element(node, templates, out, error);
    case AST_NODE_WHEN:
        return a11y_merge_extract_when(node, templates, out, error);
    case AST_NODE_MATCH:
        return a11y_merge_extract_match(node, templates, out, error);
    case AST_NODE_MATCH_ARMS:
        return a11y_merge_extract_match_arms(node, templates, out, error);
    case AST_NODE_LET:
        return a11y_merge_extract_let(node, templates, out, error);
    case AST_NODE_USE:
        return a11y_merge_extract_use(node, templates, out, error);
    case AST_NODE_EACH:
        return a11y_merge_refuse_each(node, out, error);
    case AST_NODE_WITH_STYLE:
        return a11y_merge_extract_nodes(&node->with_style.body, node->with_style.span, templates, out, error);
    case AST_NODE_SECTION:
        return a11y_merge_extract_nodes(&node->section.body, node->section.span, templates, out, error);
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        *out = (struct expr_option){};
        return true;
    }
    UNREACHABLE("every node kind has an arm");
}

// a11y_merge.rs:270-316
static bool a11y_merge_extract_element(struct ast_node *node, struct slice_expr_option_map_option templates,
                                       struct expr_option *out, struct lower_error *error) {
    struct ast_attr_list *attrs = &node->element.attrs;
    struct ast_node_list *children = &node->element.children;
    struct syntax_span span = node->element.span;
    struct a11y_visibility visibility = a11y_merge_a11y_visibility(*attrs);
    bool details = false;
    EACH (attr, *attrs)
        details |= slice_equal(attr->name, MERGED_DETAILS);
    if (details || visibility.kind == A11Y_VISIBILITY_HIDDEN) {
        *out = (struct expr_option){};
        return true;
    }
    bool interactive = slice_is(node->element.tag, "label") || names_kind(node->element.tag, *attrs).some;
    // Explicit child `aria-label` or `alt` takes precedence as this subtree's label.
    struct expr_option label = a11y_merge_own_label(*attrs);
    if (label.some) {
        if (!interactive)
            a11y_merge_mark_aria_hidden(attrs, *children, span);
        *out = (struct expr_option){true, a11y_merge_while_shown(label.value, visibility, span)};
        return true;
    }
    bool is_text = slice_in(node->element.tag, "text", "p", "strong", "em", "time");
    struct expr_option inner = {};
    // Interactive descendants stay accessible; read their text without hiding them.
    if (interactive && !is_text) {
        if (!a11y_merge_extract_nodes_readonly(children, span, templates, &inner, error))
            return false;
    } else if (!a11y_merge_extract_nodes(children, span, templates, &inner, error)) {
        return false;
    }
    if (!is_text) {
        *out = (struct expr_option){};
        if (inner.some)
            *out = (struct expr_option){true, a11y_merge_while_shown(inner.value, visibility, span)};
        return true;
    }
    if (!node->element.positional.count && !inner.some) {
        *out = (struct expr_option){};
        return true;
    }
    if (!interactive)
        a11y_merge_mark_aria_hidden(attrs, *children, span);
    struct expr_option text = a11y_merge_join_text(node->element.positional, inner, span);
    *out = (struct expr_option){};
    if (text.some)
        *out = (struct expr_option){true, a11y_merge_while_shown(text.value, visibility, span)};
    return true;
}

// a11y_merge.rs:318-323
static struct expr_option a11y_merge_own_label(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "aria-label") || slice_is(a->name, "alt"))
            return (struct expr_option){true, expr_clone(&a->value)};
    return (struct expr_option){};
}

// a11y_merge.rs:325-328
static struct expr_option a11y_merge_join_text(struct expr_list positional, struct expr_option inner,
                                               struct syntax_span span) {
    struct expr_list parts = {};
    EACH (p, positional)
        PUSH(&parts, a11y_merge_as_string_expr(p, span));
    if (inner.some)
        PUSH(&parts, inner.value);
    return a11y_merge_join_parts(parts, span);
}

// a11y_merge.rs:331-336
// The text of an element, empty while an expression hides the element.
static struct expr a11y_merge_while_shown(struct expr text, struct a11y_visibility visibility,
                                          struct syntax_span span) {
    if (visibility.kind == A11Y_VISIBILITY_CONDITIONAL)
        return a11y_merge_either(visibility.conditional, (struct expr_option){true, text},
                                 (struct expr_option){}, span);
    return text;
}

// a11y_merge.rs:339-342
struct expr a11y_merge_either(struct expr cond, struct expr_option then, struct expr_option otherwise,
                              struct syntax_span span) {
    struct expr yes = then.some ? then.value : (struct expr){EXPR_STR, .str = {{}, span}};
    struct expr no = otherwise.some ? otherwise.value : (struct expr){EXPR_STR, .str = {{}, span}};
    return (struct expr){EXPR_TERNARY,
                         .ternary = {.condition = BOX(cond), .yes = BOX(yes), .no = BOX(no), .span = span}};
}

// a11y_merge.rs:344-364
static bool a11y_merge_extract_when(struct ast_node *node, struct slice_expr_option_map_option templates,
                                    struct expr_option *out, struct lower_error *error) {
    struct expr_option then = {};
    struct expr_option otherwise = {};
    if (!a11y_merge_extract_nodes(&node->when.then, node->when.span, templates, &then, error))
        return false;
    if (!a11y_merge_extract_nodes(&node->when.otherwise, node->when.span, templates, &otherwise, error))
        return false;
    *out = (struct expr_option){};
    if (then.some || otherwise.some)
        *out = (struct expr_option){
            true, a11y_merge_either(expr_clone(&node->when.cond), then, otherwise, node->when.span)};
    return true;
}
