// contract/lower/src/style_hosts.rs
#include "lower.h"

LIST(style_hosts_found_list, struct style_hosts_found);

// A node of the walk over the view. `flag` is whether an `svg` encloses it (undrawn) or whether its
// text wraps (wrapped_text_fit).
struct style_hosts_visit {
    const struct ast_node *node;
    bool flag;
};
LIST(style_hosts_visit_list, struct style_hosts_visit);

// The position of a `text-fit` row, as the set of distinct ones is keyed.
struct style_hosts_fit_at {
    uint32_t source_id, line, col;
};
LIST(style_hosts_fit_at_list, struct style_hosts_fit_at);

// Pushes the nodes so that the first one pops first.
static void style_hosts_push_reversed(struct style_hosts_visit_list *stack, struct ast_node_list nodes,
                                      bool flag) {
    for (uint32_t i = nodes.count; i-- > 0;)
        PUSH(stack, ((struct style_hosts_visit){&nodes.at[i], flag}));
}

// The child lists of a node in source order, each one's nodes pushed the same way.
static void style_hosts_push_children(struct style_hosts_visit_list *stack, const struct ast_node *node,
                                      bool flag) {
    struct ast_node_list_list lists = ast_node_child_lists(node);
    for (uint32_t i = lists.count; i-- > 0;)
        style_hosts_push_reversed(stack, lists.at[i], flag);
}

// Whether a `text-fit` can shrink, as `sized` judges a height row: a written value other than `auto`
// and `none`, or any value that is not a literal.
static bool style_hosts_sized(struct ast_attr_ref_list rows, struct slice name) {
    struct expr_ref_option word = style_hosts_word(rows, name);
    if (word.some && word.value && word.value->kind == EXPR_STR)
        return !slice_in(slice_trim(word.value->str.text), "auto", "none");
    return word.some;
}

// style_hosts.rs:31-40
struct slice_option style_hosts_column(struct slice target) {
    if (slice_in(target, "ios", "tvos"))
        return (struct slice_option){true, TEXT("ios")};
    if (slice_is(target, "macos"))
        return (struct slice_option){true, TEXT("macos")};
    if (slice_is(target, "linux"))
        return (struct slice_option){true, TEXT("linux")};
    if (slice_is(target, "windows"))
        return (struct slice_option){true, TEXT("windows")};
    if (slice_is(target, "android"))
        return (struct slice_option){true, TEXT("android")};
    return (struct slice_option){};
}

// style_hosts.rs:44-55
bool style_hosts_sets(enum generated_style_id row, const struct expr *value) {
    if (value->kind == EXPR_NONE)
        return false;
    if (value->kind != EXPR_STR)
        return true;
    struct slice v = slice_trim(value->str.text);
    struct slice_option def = vocab_default(row);
    return !(slice_equal_ignore_case(v, TEXT("none")) || slice_equal_ignore_case(v, TEXT("normal"))
             || (def.some && slice_equal_ignore_case(def.value, v)));
}

// style_hosts.rs:59-67
struct generated_style_id_list style_hosts_rows(const struct ast_attr *a) {
    struct slice_slice_pair_option state = state_of(a->name);
    if (!state.some)
        return valued_rows(a);
    struct attr_target_option target = tags_attr(state.value.second);
    if (target.some && target.value.kind == ATTR_TARGET_STYLES)
        return COPY(target.value.styles);
    return (struct generated_style_id_list){};
}

// style_hosts.rs:70-156
void style_hosts_undrawn(struct lower_cx *cx, struct ast_node_list view, struct style_decl_list styles,
                         struct lower_error_list *out) {
    struct icons_target_list targets = icons_shipped(cx);
    bool judged = false;
    EACH (target, targets)
        judged |= style_hosts_column(target->name).some;
    if (!judged)
        return;
    struct style_hosts_found_list found = {};
    struct style_hosts_visit_list stack = {};
    style_hosts_push_reversed(&stack, view, false);
    while (stack.count) {
        struct style_hosts_visit visit = *POP(&stack);
        const struct ast_node *node = visit.node;
        if (node->kind != AST_NODE_ELEMENT) {
            style_hosts_push_children(&stack, node, visit.flag);
            continue;
        }
        // The `svg` element is its content's root: a row on it is its content's, not a box's.
        bool here = visit.flag || slice_is(node->element.tag, "svg");
        struct slice scope = here ? TEXT("svg") : TEXT("box");
        struct lower_control_roles_rows own = lower_control_roles_rows_of(node->element.attrs, styles);
        struct ast_attr_ref_list all = lower_control_roles_rows_all(&own);
        EACH (ref, all) {
            const struct ast_attr *a = *ref;
            if (!a->written)
                continue;
            struct generated_style_id_list ids = style_hosts_rows(a);
            EACH (row, ids) {
                if (!style_hosts_sets(*row, &a->value))
                    continue;
                struct style_host_list entries = vocab_style_hosts(*row);
                EACH (entry, entries) {
                    if (!entry->none || (entry->on.some && !slice_equal(entry->on.value, scope)))
                        continue;
                    struct icons_target *target = nullptr;
                    EACH (t, targets) {
                        struct slice_option column = style_hosts_column(t->name);
                        if (column.some && slice_equal(column.value, entry->host)) {
                            target = t;
                            break;
                        }
                    }
                    if (!target)
                        continue;
                    struct style_hosts_found *hit = nullptr;
                    EACH (f, found)
                        if (f->row == *row && slice_option_equal(f->on, entry->on)
                            && slice_equal(f->why, entry->why)) {
                            hit = f;
                            break;
                        }
                    if (hit) {
                        bool listed = false;
                        EACH (t, hit->targets)
                            if (slice_equal((*t)->name, target->name))
                                listed = true;
                        if (!listed)
                            PUSH(&hit->targets, target);
                        if (!syntax_span_equal(hit->span, a->span))
                            hit->count++;
                    } else {
                        struct style_hosts_found fresh = {.row = *row,
                                                          .on = entry->on,
                                                          .why = entry->why,
                                                          .name = a->name,
                                                          .span = a->span,
                                                          .line = a->span.line,
                                                          .count = 1};
                        PUSH(&fresh.targets, target);
                        PUSH(&found, fresh);
                    }
                }
            }
        }
        style_hosts_push_reversed(&stack, node->element.children, here);
    }
    EACH (f, found) {
        struct slice_list ships = {};
        EACH (t, f->targets)
            PUSH(&ships, icons_target_described(*t));
        struct slice set = f->count == 1 ? format("set at line {}", f->line)
                                         : format("set {} times, the first at line {}", f->count, f->line);
        PUSH(out, ((struct lower_error){
                      TEXT("style-undrawn"),
                      format("`{}` is not drawn on {}: {}. The node draws there as if it were unset ({}). "
                             "`contract vocab {}` says what each host does",
                             f->name, slice_join(ships, TEXT(" and ")), f->why, set, f->name),
                      f->span}));
    }
}

// style_hosts.rs:159-163
struct expr_ref_option style_hosts_word(struct ast_attr_ref_list rows, struct slice name) {
    for (uint32_t i = rows.count; i-- > 0;) {
        const struct ast_attr *last = rows.at[i];
        if (!slice_equal(last->name, name))
            continue;
        bool literal = last->value.kind == EXPR_STR || last->value.kind == EXPR_NUMBER;
        return (struct expr_ref_option){true, literal ? &last->value : nullptr};
    }
    return (struct expr_ref_option){};
}

// style_hosts.rs:167-228
void style_hosts_wrapped_text_fit(struct lower_cx *cx, struct ast_node_list view,
                                  struct style_decl_list styles, struct lower_error_list *out) {
    bool web = false;
    if (cx->named_host.some) {
        web = slice_is(cx->named_host.value, "web");
    } else {
        EACH (t, cx->targets)
            if (slice_is(t->name, "web")) {
                web = true;
                break;
            }
    }
    if (!web)
        return;
    bool found = false;
    struct syntax_span span = {};
    struct style_hosts_fit_at_list all = {};
    struct style_hosts_visit_list stack = {};
    style_hosts_push_reversed(&stack, view, true);
    while (stack.count) {
        struct style_hosts_visit visit = *POP(&stack);
        const struct ast_node *node = visit.node;
        bool wraps = visit.flag;
        if (node->kind == AST_NODE_ELEMENT) {
            // The styles of a `class` that is a choice stay unknown.
            struct ast_attr_ref_list_option drawn = width_rows(node->element.attrs, styles);
            struct ast_attr_ref_list rows = drawn.some ? drawn.value : (struct ast_attr_ref_list){};
            struct expr_ref_option white = style_hosts_word(rows, TEXT("white-space"));
            if (white.some)
                wraps = white.value && white.value->kind == EXPR_STR
                        && !slice_in(slice_trim(white.value->str.text), "nowrap", "pre");
            struct expr_ref_option clamp = style_hosts_word(rows, TEXT("line-clamp"));
            bool lines = clamp.some && clamp.value && clamp.value->kind == EXPR_NUMBER
                         && clamp.value->number.value > 1.;
            const struct ast_attr *fit = nullptr;
            for (uint32_t i = rows.count; i-- > 0;)
                if (slice_is(rows.at[i]->name, "text-fit")) {
                    fit = rows.at[i];
                    break;
                }
            if (fit && slice_is(node->element.tag, "text") && wraps
                && style_hosts_sets(GENERATED_STYLE_ID_FIT, &fit->value)) {
                if (lines || style_hosts_sized(rows, TEXT("height"))
                    || style_hosts_sized(rows, TEXT("max-height"))) {
                    if (!found) {
                        found = true;
                        span = fit->span;
                    }
                    struct style_hosts_fit_at at = {fit->span.source_id, fit->span.line, fit->span.col};
                    bool seen = false;
                    EACH (known, all)
                        if (known->source_id == at.source_id && known->line == at.line
                            && known->col == at.col)
                            seen = true;
                    if (!seen)
                        PUSH(&all, at);
                }
            }
        }
        style_hosts_push_children(&stack, node, wraps);
    }
    if (!found)
        return;
    struct slice set = all.count == 1 ? format("set at line {}", span.line)
                                      : format("set {} times, the first at line {}", all.count, span.line);
    PUSH(out, ((struct lower_error){
                  TEXT("style-undrawn"),
                  format("`text-fit` is not drawn on web for a text that wraps: browsers shrink only a line "
                         "that does not wrap, so they cut this text off at its own font size ({}). iOS and "
                         "macOS shrink it. For the web, choose a `font-size` that fits, or write "
                         "`white-space=\"nowrap\"` for one line",
                         set),
                  span}));
}
