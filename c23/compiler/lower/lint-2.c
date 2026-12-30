// contract/lower/src/lint.rs
#include "lower.h"

enum : size_t { DERIVE_READS = 64 };

LIST(lint_attr_list, const struct ast_attr *);

struct lint_unused_scope {
    const bool *reached;
    const struct ast_file *file;
    uint32_t own;
};

static struct expr_option lint_known_arms(const struct expr *v, const struct substituted *names,
                                          size_t *budget);

// lint.rs:384-495
struct lower_error lint_attr_refusal(struct slice tag, const struct ast_attr *a,
                                     struct slice_option replacement) {
    struct slice hint = {};
    if (slice_is(tag, "list") && lint_list_hint(a).some) {
        hint = lint_list_hint(a).value;
    } else if (replacement.some) {
        struct slice target = replacement.value;
        if (slice_in(target, "press", "change", "input"))
            hint = format("; `{}` is `{}` here: a handler is named for its event", a->name, target);
        else if (slice_is(target, "background-color") && slice_is(a->name, "background"))
            hint = format("; CSS's `background` shorthand is not taken here: a colour is `{}`", target);
        else if (slice_starts(target, TEXT(":active ")))
            hint = lint_active_migration_hint(a->name, target);
        else
            hint = format("; `{}` is spelled `{}` here, the web's name", a->name, target);
    } else if (slice_is(a->name, "swipeIndicator")) {
        hint = TEXT(". Remove `swipeIndicator` and put the action on a visible button");
    } else if (fields_placeholder_hint(a->name).some) {
        hint = fields_placeholder_hint(a->name).value;
    } else if (lint_fragmentation(a->name).some) {
        hint = format(": `{}` {}", a->name, lint_fragmentation(a->name).value);
    } else if (lint_react_native(a->name).some) {
        hint = lint_react_native(a->name).value;
    } else if (slice_is(tag, "dialog") && slice_is(a->name, "open")) {
        hint = TEXT(": in HTML, `open` alone shows a dialog non-modally, which Exact does not support. "
                    "For a modal, give the dialog an `id` and call `showModal(\"id\")` in an action, "
                    "or put `commandfor=\"id\" command=\"show-modal\"` on a button; close it with "
                    "`close(\"id\")` or `commandfor=\"id\" command=\"close\"`. To present an item, bind "
                    "the dialog to optional state with `bind=pending`");
    } else if (slice_starts(a->name, TEXT("-exact-press-"))) {
        hint = TEXT("; a pressed look is paint only: write rows in `:active`; `-exact-press-opacity` "
                    "multiplies the presented value, and `-exact-press-haptic` names the platform feedback");
    } else if (slice_is(a->name, "allowsPictureInPicturePlayback")) {
        hint = TEXT("; use HTML's `disablepictureinpicture` with the inverted boolean "
                    "(`disablepictureinpicture=true` disables Picture-in-Picture)");
    } else if (slice_is(a->name, "entersFullScreenWhenPlaybackBegins")) {
        hint = TEXT("; use HTML's `playsinline` with the inverted boolean "
                    "(`playsinline=true` plays inline instead of entering full screen)");
    } else if (slice_in(a->name, "touchcancel", "lostpointercapture")) {
        hint = TEXT("; a cancelled pointer ends with `pointercancel`, or with `pointerup` (its `buttons` 0) "
                    "on an element without a `pointercancel` handler");
    } else if (slice_is(a->name, "compositionupdate")) {
        hint = TEXT("; each change during a composition is an `input` whose `InputEvent` has `isComposing` "
                    "true. `compositionstart` and `compositionend` mark its two ends");
    } else if (slice_in(a->name, "animationstart", "animationiteration", "animationend", "animationcancel",
                        "transitionend")) {
        // LLP 1055.000 §8: the end of a motion is not an event.
        hint = TEXT("; to run an action when a motion ends, write `motion(\"card\", then=advance)` in the "
                    "action that starts it, with the element's `id`. It runs once, also when nothing plays, "
                    "and never after another action turns the motion around. Web only. On another host use "
                    "a gated task's `after(ms, action)`, its length the one the motion declares "
                    "(docs/recipes/timers.md)");
    } else if (lint_css_hint(a->name).some) {
        hint = lint_css_hint(a->name).value;
    } else if (slice_is(a->name, "className")) {
        hint = TEXT("; `class` names a `style` declared in this file, as in `class=Card`");
    } else if (slice_is(a->name, "style")) {
        hint = lint_style_hint(&a->value);
    } else if (slice_in(a->name, "style-width", "style-height")) {
        struct slice prop = slice_from(a->name, 6);
        hint = format("; use `{}` directly (for example `{}=\"100%\"` or `{}=200`): `{}` has no `style-` "
                      "prefixed size attributes",
                      prop, prop, prop, tag);
    } else if (slice_starts(a->name, TEXT("aria-"))) {
        struct slice_list carried = {};
        EACH (n, ARIA)
            if (tags_attr(*n).some)
                PUSH(&carried, *n);
        struct slice what;
        if (slice_list_has(ARIA, a->name)) {
            what = TEXT("is ARIA's, and Contract does not carry it yet");
        } else {
            struct slice_option similar = spelling_similar_attr(a->name, false);
            if (similar.some)
                what = format("is not ARIA's (did you mean `{}`?)", similar.value);
            else
                what = TEXT("is not ARIA's");
        }
        hint = format("; `{}` {}; Contract carries {}", a->name, what, slice_join(carried, TEXT(", ")));
    } else {
        struct slice_option similar = spelling_similar_attr(a->name, false);
        if (similar.some)
            hint = format("; did you mean `{}`?", similar.value);
    }
    return (struct lower_error){TEXT("lower-unknown-attr"),
                                format("`{}` has no attribute `{}`{}", tag, a->name, hint), a->span};
}

// lint.rs:515-519
struct substituted substituted_hiding(const struct substituted *self, struct slice_list names) {
    struct substituted out = substituted_clone(self);
    EXTEND(&out.hidden, names);
    return out;
}

// lint.rs:528-548
bool lint_shorthand(struct lower_cx *cx, const struct ast_attr *a, const struct substituted *names,
                    struct lower_error *error) {
    size_t budget = DERIVE_READS;
    struct expr_option value = lint_known_arms(&a->value, names, &budget);
    if (!value.some)
        return true;
    struct ast_attr judged = *a;
    judged.value = value.value;
    if (slice_is(judged.name, "font")) {
        struct generated_style_id_list_option tokens = {};
        if (!type_tokens_tokens_named(cx, &judged, MEASURE_KIND_TYPE, (struct font_use_list){},
                                      (struct slice_declared_font_map){}, false, &tokens, error))
            return false;
        if (tokens.some)
            return true;
    }
    struct expr out = {};
    return shorthands_component(&judged.value, judged.name, 0, &out, error);
}

// lint.rs:558-612
// `v` with each arm that is a prop or inject taken out and each derive's body in its place, read
// where the derive is declared; `None` when no arm is left. A derive read inside its own body, or
// past `budget`, is taken out as a prop is (a cycle is the type pass's refusal).
static struct expr_option lint_known_arms(const struct expr *v, const struct substituted *names,
                                          size_t *budget) {
    if (v->kind == EXPR_TERNARY) {
        struct expr_option yes = lint_known_arms(v->ternary.yes, names, budget);
        struct expr_option no = lint_known_arms(v->ternary.no, names, budget);
        if (!yes.some || !no.some)
            return yes.some ? yes : no;
        struct expr out = {.kind = EXPR_TERNARY,
                           .ternary = {BOX(expr_clone(v->ternary.condition)), BOX(yes.value), BOX(no.value),
                                       v->ternary.span}};
        return (struct expr_option){true, out};
    }
    if (v->kind == EXPR_MATCH) {
        struct substituted hiding = substituted_hiding(names, LIST_OF(struct slice_list, v->match.var));
        struct expr_option some = lint_known_arms(v->match.some, &hiding, budget);
        struct expr_option none = lint_known_arms(v->match.none, names, budget);
        if (!some.some || !none.some)
            return some.some ? some : none;
        struct expr out = {.kind = EXPR_MATCH,
                           .match = {BOX(expr_clone(v->match.subject)), v->match.var, BOX(some.value),
                                     BOX(none.value), v->match.span}};
        return (struct expr_option){true, out};
    }
    if (v->kind == EXPR_IDENT && !slice_list_has(names->hidden, v->ident.name)) {
        if (slice_list_has(names->values, v->ident.name))
            return (struct expr_option){};
        for (uint32_t i = 0; i < names->derives.count; i++) {
            if (!slice_equal(names->derives.at[i].first, v->ident.name))
                continue;
            if (!*budget)
                return (struct expr_option){};
            (*budget)--;
            struct substituted declared = substituted_clone(names);
            declared.hidden = (struct slice_list){};
            struct slice_expr_ref_pair derive = declared.derives.at[i];
            REMOVE(&declared.derives, i, 1);
            PUSH(&declared.values, derive.first);
            return lint_known_arms(derive.second, &declared, budget);
        }
    }
    return (struct expr_option){true, expr_clone(v)};
}

// lint.rs:623-628
static bool lint_checked_all(void *context, size_t index) {
    (void)context;
    (void)index;
    return true;
}

struct lower_error_list lint_with_views(const struct ast_file *file, struct slice_declared_view_map views) {
    return lint_components(file, (struct slice_declared_view_map_option){true, views}, lint_checked_all,
                           nullptr);
}

// lint.rs:639-726
static void lint_uses(struct ast_node_list nodes, struct slice_list *out) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_USE) {
            PUSH(out, n->use.name);
            lint_uses(n->use.children, out);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(n);
            EACH (list, lists)
                lint_uses(*list, out);
        }
    }
}

static void lint_literal_attrs(struct ast_node_list nodes, struct lint_attr_list *out) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_ELEMENT) {
            EACH (a, n->element.attrs)
                if (slice_starts(a->name, TEXT("--"))
                    || (!slice_is(n->element.tag, "svg")
                        && (a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER)))
                    PUSH(out, a);
            if (!slice_is(n->element.tag, "svg"))
                lint_literal_attrs(n->element.children, out);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(n);
            EACH (list, lists)
                lint_literal_attrs(*list, out);
        }
    }
}

static bool lint_unused_component(void *context, size_t index) {
    const struct lint_unused_scope *scope = context;
    return !scope->reached[index] && scope->file->components.at[index].span.source_id == scope->own;
}

static bool lint_literal_error(const struct lower_error *e, struct lint_attr_list literals) {
    EACH (a, literals) {
        const struct ast_attr *attr = *a;
        if (slice_is(e->id, "lower-attr-value") && syntax_span_equal(attr->span, e->span))
            return true;
        if (slice_equal(attr->name, VIDEO_POLICY)
            && (syntax_span_equal(attr->span, e->span)
                || syntax_span_equal(expr_span(&attr->value), e->span)))
            return true;
    }
    return false;
}

struct lower_error_list lint_unused_with_views(const struct ast_file *file,
                                               struct slice_declared_view_map_option views) {
    if (!file->components.count)
        return (struct lower_error_list){};
    bool *reached = allocate(file->components.count * sizeof *reached);
    reached[0] = true;
    struct u32_list todo = {};
    PUSH(&todo, 0);
    uint32_t *top;
    while ((top = POP(&todo))) {
        struct slice_list names = {};
        lint_uses(file->components.at[*top].view, &names);
        EACH (name, names)
            for (uint32_t j = 0; j < file->components.count; j++)
                if (slice_equal(file->components.at[j].name, *name) && !reached[j]) {
                    reached[j] = true;
                    PUSH(&todo, j);
                }
    }
    struct lint_unused_scope scope = {reached, file, file->components.at[0].span.source_id};
    struct lint_attr_list literals = {};
    for (uint32_t i = 0; i < file->components.count; i++)
        if (lint_unused_component(&scope, i))
            lint_literal_attrs(file->components.at[i].view, &literals);
    if (!literals.count)
        return (struct lower_error_list){};
    struct lower_error_list errors = lint_components(file, views, lint_unused_component, &scope);
    RETAIN(e, &errors, lint_literal_error(e, literals));
    return errors;
}
