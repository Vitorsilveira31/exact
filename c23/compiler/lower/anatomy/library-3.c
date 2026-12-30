// contract/lower/src/anatomy/library.rs
#include "../lower.h"

static const struct slice SAID_1[] = {
    TEXT("aria-selected"), TEXT("aria-pressed"),  TEXT("aria-current"),
    TEXT("aria-checked"),  TEXT("aria-expanded"),
};
static const struct slice_list SAID = {(void *)SAID_1, 5, 0};

static bool library_texted(struct ast_node_list nodes);
static bool library_text_says(struct ast_node_list nodes, const struct buttons *cx, struct slice state,
                              struct slice_list *bound);
static void library_check_control(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                                  struct slice comp, struct syntax_span span, struct controls *controls);

// The error of a library control, at its node's span.
static struct lower_error library_control_error(struct slice comp, struct syntax_span span,
                                                struct slice message) {
    return (struct lower_error){TEXT("lower-library-control"),
                                format("{} in library component `{}`", message, comp), span};
}

// The `aria-hidden` attribute is literally `true`.
static bool library_hidden(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "aria-hidden"))
            return a->value.kind == EXPR_BOOL && a->value.bool_.value;
    return false;
}

// `text.is_none_or(|t| !t.trim().is_empty())`.
static bool library_none_or_filled(struct slice_option text) {
    return !text.some || slice_trim(text.value).length != 0;
}

// Whether the attribute `name` is written and says `state` through `bound`.
static bool library_says(struct ast_attr_list attrs, struct slice name, const struct buttons *cx,
                         struct slice state, struct slice_list bound) {
    EACH (a, attrs)
        if (slice_equal(a->name, name) && buttons_mentions(cx, &a->value, state, bound))
            return true;
    return false;
}

// Whether the attribute draws its value: not an `aria-` name, `id`, `testId`, `keydown` nor a handler.
static bool library_drawn(const struct ast_attr *a) {
    if (slice_starts(a->name, TEXT("aria-")) || slice_in(a->name, "id", "testId", "keydown"))
        return false;
    struct attr_target_option target = tags_attr(a->name);
    return !(target.some && target.value.kind == ATTR_TARGET_HANDLER);
}

// The error of a control drawn with a role that its native control draws.
static struct lower_error library_drawn_error(struct slice tag, struct slice role, struct slice why,
                                              struct slice comp, struct syntax_span span) {
    return library_control_error(
        comp, span,
        format("a `{}` drawn as `role=\"{}\"`{}: a control's role is the native control's (`input`, "
               "`textarea`, `select`, `progress`, a native `button`), which the platform draws",
               tag, role, why));
}

// Refuses a control missing `what`, once per control.
static void library_need(struct slice tag, struct slice comp, struct syntax_span span,
                         struct slice_list *needed, struct lower_error_list *out, struct slice what,
                         bool ok) {
    if (ok || slice_list_has(*needed, what))
        return;
    PUSH(needed, what);
    PUSH(out, library_control_error(comp, span, format("a `{}` without {}", tag, what)));
}

// library.rs:802-870
void library_check_button(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                          const struct buttons *cx, struct slice_list bound, struct syntax_span span,
                          struct lower_error_list *out) {
    struct slice comp = cx->comp;
    struct slice what =
        slice_is(tag, "button") ? TEXT("a `button`") : format("a `{}` of `role=\"button\"`", tag);
    bool labelled = (library_has(attrs, TEXT("aria-label"))
                     && library_none_or_filled(library_text(attrs, TEXT("aria-label"))))
                    || library_has(attrs, TEXT("aria-labelledby"));
    if (!labelled && !library_texted(children))
        PUSH(out, library_control_error(
                      comp, span,
                      format("{} without a name: write `aria-label` (or `aria-labelledby`), or give it a "
                             "text, which assistive technology reads as the control it stands in for",
                             what)));
    // The states its look reads: inside a `?:` or `match` anywhere in it but
    // the attributes that say things aloud, itself or through a derive.
    // (A derive reached reads in its own scope: a binding here doesn't hide it.)
    struct slice_list look = {};
    struct slice_list scratch = slice_list_clone(bound);
    library_looks(attrs, children, cx, &scratch, &look);
    EACH (state, cx->states) {
        if (!slice_list_has(look, *state))
            continue;
        // What names it says it: `aria-labelledby` first (the texts its ids
        // name in this view; one the view doesn't settle is taken as saying
        // it), else a non-empty `aria-label`, else its own text.
        // (A text it names reads in its own scope, with its own bindings,
        // not the button's; an empty `aria-labelledby` names nothing.)
        struct slice_option ids = library_text(attrs, TEXT("aria-labelledby"));
        if (ids.some && slice_trim(ids.value).length == 0)
            ids.some = false;
        bool name_says = false;
        if (ids.some) {
            EACH (id, slice_split_whitespace(ids.value)) {
                const struct expr_ref_slice_list_pair_option *label =
                    slice_expr_ref_slice_list_pair_option_map_get(cx->labels, *id);
                if (!label || !label->some
                    || buttons_mentions(cx, label->value.first, *state, label->value.second)) {
                    name_says = true;
                    break;
                }
            }
        } else if (library_has(attrs, TEXT("aria-labelledby"))
                   && !library_text(attrs, TEXT("aria-labelledby")).some) {
            name_says = true;
        } else if (library_has(attrs, TEXT("aria-label"))
                   && library_none_or_filled(library_text(attrs, TEXT("aria-label")))) {
            name_says = library_says(attrs, TEXT("aria-label"), cx, *state, bound);
        } else {
            struct slice_list text_bound = slice_list_clone(bound);
            name_says = library_text_says(children, cx, *state, &text_bound);
        }
        bool said = false;
        EACH (name, SAID)
            if (library_says(attrs, *name, cx, *state, bound)) {
                said = true;
                break;
            }
        if (!said && !name_says)
            PUSH(out, library_control_error(
                          comp, span,
                          format("{} whose look says a state it doesn't say aloud: its look reads `{}`, so "
                                 "say it through `aria-selected`, `aria-pressed`, `aria-current`, "
                                 "`aria-checked` or `aria-expanded` from `{}`, or a label that reads it",
                                 what, *state, *state)));
    }
}

// library.rs:876-912
// Whether `nodes` name a button whatever their arms: a text of its own (not empty, not
// `aria-hidden`), the slot (its caller's content, which can't be known here), or a used component
// given a text to draw (`text`, `label` or `title`).
static bool library_texted(struct ast_node_list nodes) {
    EACH (node, nodes) {
        bool hit = false;
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            bool hidden = library_hidden(node->element.attrs);
            const struct expr *first = FIRST(node->element.positional);
            bool empty = first && first->kind == EXPR_STR && slice_trim(first->str.text).length == 0;
            hit = (slice_is(node->element.tag, "text") && !hidden && !empty)
                  || (!hidden && library_texted(node->element.children));
            break;
        }
        case AST_NODE_USE:
            EACH (arg, node->use.args)
                if (slice_in(arg->name, "text", "label", "title")) {
                    hit = true;
                    break;
                }
            hit = hit || library_texted(node->use.children);
            break;
        case AST_NODE_CHILDREN:
            hit = true;
            break;
        case AST_NODE_WHEN:
            hit = library_texted(node->when.then) && library_texted(node->when.otherwise);
            break;
        case AST_NODE_EACH:
            hit = library_texted(node->each.body);
            break;
        case AST_NODE_MATCH:
            hit = library_texted(node->match.some.second) && library_texted(node->match.none);
            break;
        case AST_NODE_MATCH_ARMS:
            hit = node->match_arms.arms.count > 0;
            EACH (arm, node->match_arms.arms)
                if (!library_texted(arm->body)) {
                    hit = false;
                    break;
                }
            break;
        case AST_NODE_LET:
            hit = library_texted(node->let.body);
            break;
        case AST_NODE_WITH_STYLE:
            hit = library_texted(node->with_style.body);
            break;
        case AST_NODE_SECTION:
            hit = library_texted(node->section.body);
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
        if (hit)
            return true;
    }
    return false;
}

// library.rs:918-988
// Whether a text under `nodes`, one that names the button, reads `state` whatever their arms
// (`text (following ? "Unfollow" : "Follow")` says it as a label does): not an `aria-hidden` one,
// and in both arms of an `if` or `match`, or beside them. `bound`: the names a `for` or `match`
// binds.
static bool library_text_says(struct ast_node_list nodes, const struct buttons *cx, struct slice state,
                              struct slice_list *bound) {
    EACH (node, nodes) {
        bool says = false;
        size_t mark = bound->count;
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            bool reads = false;
            if (slice_is(node->element.tag, "text")) {
                EACH (e, node->element.positional)
                    if (buttons_mentions(cx, e, state, *bound)) {
                        reads = true;
                        break;
                    }
            }
            says = !library_hidden(node->element.attrs)
                   && (reads || library_text_says(node->element.children, cx, state, bound));
            break;
        }
        case AST_NODE_EACH:
            PUSH(bound, node->each.var);
            if (node->each.index.some)
                PUSH(bound, node->each.index.value);
            says = library_text_says(node->each.body, cx, state, bound);
            break;
        case AST_NODE_WHEN:
            says = library_text_says(node->when.then, cx, state, bound)
                   && library_text_says(node->when.otherwise, cx, state, bound);
            break;
        case AST_NODE_MATCH:
            PUSH(bound, node->match.some.first);
            says = library_text_says(node->match.some.second, cx, state, bound);
            bound->count = mark;
            says = says && library_text_says(node->match.none, cx, state, bound);
            break;
        case AST_NODE_MATCH_ARMS:
            says = node->match_arms.arms.count > 0;
            EACH (arm, node->match_arms.arms) {
                size_t arm_mark = bound->count;
                EACH (name, match_pattern_bindings(&arm->pattern))
                    if (!slice_is(*name, "_"))
                        PUSH(bound, *name);
                bool arm_says = library_text_says(arm->body, cx, state, bound);
                bound->count = arm_mark;
                if (!arm_says) {
                    says = false;
                    break;
                }
            }
            break;
        case AST_NODE_LET:
            PUSH(bound, node->let.name);
            says = library_text_says(node->let.body, cx, state, bound);
            break;
        case AST_NODE_WITH_STYLE:
            says = library_text_says(node->with_style.body, cx, state, bound);
            break;
        case AST_NODE_SECTION:
            says = library_text_says(node->section.body, cx, state, bound);
            break;
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
        bound->count = mark;
        if (says)
            return true;
    }
    return false;
}

// library.rs:994-1030
void library_looks(struct ast_attr_list attrs, struct ast_node_list children, const struct buttons *cx,
                   struct slice_list *bound, struct slice_list *out) {
    // What draws: not what it says aloud, its handlers (`press=(selected ?
    // deselect : select)` draws nothing) nor its names.
    EACH (a, attrs) {
        if (!library_drawn(a))
            continue;
        struct slice_list seen = {};
        buttons_look_names(cx, &a->value, bound, out, &seen);
    }
    EACH (node, children) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            library_looks(node->element.attrs, node->element.children, cx, bound, out);
            break;
        case AST_NODE_USE:
            library_looks(node->use.args, node->use.children, cx, bound, out);
            break;
        default:
            EACH (scoped, ast_node_scoped_child_lists(node)) {
                size_t mark = bound->count;
                EACH (name, scoped->second.names)
                    PUSH(bound, *name);
                if (scoped->second.index.some)
                    PUSH(bound, scoped->second.index.value);
                library_looks((struct ast_attr_list){}, scoped->first, cx, bound, out);
                bound->count = mark;
            }
            break;
        }
    }
}

// library.rs:1032-1055
void library_walk_controls(struct ast_node_list nodes, struct slice comp, struct controls *out) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            library_check_control(node->element.tag, node->element.attrs, node->element.children, comp,
                                  node->element.span, out);
            library_walk_controls(node->element.children, comp, out);
            break;
        case AST_NODE_USE:
            library_walk_controls(node->use.children, comp, out);
            break;
        case AST_NODE_EACH:
            library_walk_controls(node->each.body, comp, out);
            break;
        default:
            EACH (list, ast_node_child_lists(node))
                library_walk_controls(*list, comp, out);
            break;
        }
    }
}

// library.rs:1057-1167
static void library_check_control(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                                  struct slice comp, struct syntax_span span, struct controls *controls) {
    bool native = false;
    if (slice_in(tag, "input", "textarea", "select", "progress")) {
        native = true;
    } else if (slice_is(tag, "button")) {
        struct slice_option appearance = library_text(attrs, TEXT("appearance"));
        native = !(appearance.some && slice_is(appearance.value, "none"));
    }
    // Any role the value may be: each leaf of a `?:`, `match` or `let`.
    struct slice_list_option leaf_roles = library_leaf_texts(attrs, TEXT("role"));
    struct slice_list roles = leaf_roles.some ? leaf_roles.value : (struct slice_list){};
    bool has_role = false;
    struct slice role = {};
    EACH (r, roles)
        if (slice_list_has(LIBRARY_ROLES, *r)) {
            role = *r;
            has_role = true;
            break;
        }
    if (has_role) {
        if (!native) {
            PUSH(&controls->refused, library_drawn_error(tag, role, TEXT(""), comp, span));
            return;
        }
        if (slice_is(tag, "button"))
            PUSH(&controls->buttons,
                 library_drawn_error(tag, role, TEXT(", which lowering draws as a bare box here"), comp,
                                     span));
    }
    struct lower_error_list *out = &controls->refused;
    // Contract has no `label` element: a field is named by `aria-label`, or
    // `aria-labelledby` with its text's `id`.
    bool named = library_has(attrs, TEXT("aria-label")) || library_has(attrs, TEXT("aria-labelledby"));
    struct slice_list needed = {};
#define NEED(what, ok) library_need(tag, comp, span, &needed, out, TEXT(what), (ok))
    if (slice_is(tag, "input")) {
        // Each type the value may be (a choice's every leaf), each held to its row.
        struct slice_list_option types = library_leaf_texts(attrs, TEXT("type"));
        struct slice_list kinds = types.some ? types.value : LIST_OF(struct slice_list, TEXT("text"));
        EACH (kind, kinds) {
            struct slice lower = slice_ascii_lower(*kind);
            if (slice_is(lower, "file")) {
                // The platform's picker: nothing D6's table asks of it.
            } else if (slice_in(lower, "checkbox", "radio")) {
                NEED("`checked`", library_has(attrs, TEXT("checked")));
                NEED("`aria-label` or `aria-labelledby`", named);
            } else if (slice_is(lower, "range")) {
                NEED("`value`", library_has(attrs, TEXT("value")));
                NEED("`min`", library_has(attrs, TEXT("min")));
                NEED("`max`", library_has(attrs, TEXT("max")));
                NEED("`aria-label` or `aria-labelledby`", named);
            } else if (slice_in(lower, "date", "time", "datetime-local")) {
                NEED("`value`", library_has(attrs, TEXT("value")));
                NEED("`aria-label` or `aria-labelledby`", named);
            } else {
                NEED("`value`", library_has(attrs, TEXT("value")));
                NEED("`aria-label`, `aria-labelledby` or `placeholder`",
                     named || library_has(attrs, TEXT("placeholder")));
            }
        }
    } else if (slice_is(tag, "textarea")) {
        NEED("`value`", library_has(attrs, TEXT("value")));
        NEED("`aria-label`, `aria-labelledby` or `placeholder`",
             named || library_has(attrs, TEXT("placeholder")));
    } else if (slice_is(tag, "select")) {
        if (!controls_select_multiple(tag, attrs))
            NEED("`value`", library_has(attrs, TEXT("value")));
        bool options = false;
        EACH (child, children)
            if (child->kind != AST_NODE_ELEMENT || slice_in(child->element.tag, "option", "optgroup")) {
                options = true;
                break;
            }
        NEED("its `option`s", options);
        NEED("`aria-label` or `aria-labelledby`", named);
    } else if (slice_is(tag, "progress")) {
        NEED("`aria-label` or `aria-labelledby`", named);
        // Determinate: its share is `value` of `max`.
        if (library_has(attrs, TEXT("value")))
            NEED("`max` (it shows progress, `value` of `max`)", library_has(attrs, TEXT("max")));
    }
#undef NEED
}
