// contract/lower/src/labelled_by.rs
#include "lower.h"

#define REMEDY                                                                                               \
    TEXT("Give each setting a separate `label` containing its title and one control. Put links and buttons " \
         "outside it.")

static bool labelled_by_collect_label(struct ast_node_list *nodes, struct expr_option *title,
                                      struct ast_attr_list **control, const struct lower_cx *cx,
                                      struct lower_error *error);

static struct expr labelled_by_str(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

static struct expr labelled_by_call(struct slice name, struct expr_list args, struct syntax_span span) {
    return (struct expr){EXPR_CALL, .call = {name, args, span}};
}

// The known title of `id`: `None` when the page has no title for it, or one that is not there.
static const struct expr_slice_u32_bool_triple_list_pair *labelled_by_known(
    struct slice_expr_slice_u32_bool_triple_list_pair_option_map titles, struct slice id) {
    const struct expr_slice_u32_bool_triple_list_pair_option *entry =
        slice_expr_slice_u32_bool_triple_list_pair_option_map_get(titles, id);
    return entry && entry->some ? &entry->value : nullptr;
}

// labelled_by.rs:292-346
void labelled_by_refer(struct ast_attr_list *attrs, struct slice from, struct slice to, bool in_label,
                       struct slice_expr_slice_u32_bool_triple_list_pair_option_map titles,
                       struct slice_u32_bool_triple_list place, struct labelled_by_calls *calls) {
    const struct expr *reference = labelled_by_attr(*attrs, from);
    if (!reference)
        return;
    struct syntax_span span = expr_span(reference);
    struct slice_list ids = {};
    const struct expr *untyped = labelled_by_untyped(reference);
    if (untyped->kind == EXPR_STR)
        ids = slice_split_ascii_whitespace(untyped->str.text);
    else
        PUSH(&ids, labelled_by_id_of(reference));
    if (calls)
        EACH (id, ids)
            if (!slice_expr_slice_u32_bool_triple_list_pair_option_map_has(titles, *id))
                calls->missing = true;
    // Part of a name can mislead. Each text of a description helps without the others.
    bool described = slice_is(to, "aria-description");
    if (!described)
        EACH (id, ids)
            if (!labelled_by_known(titles, *id))
                return;
    struct expr value = {};
    bool first = true;
    EACH (id, ids) {
        const struct expr_slice_u32_bool_triple_list_pair *known = labelled_by_known(titles, *id);
        if (!known)
            continue;
        if (calls)
            labelled_by_calls_join(calls, known->second, place);
        value = first ? known->first : a11y_merge_join_two(value, known->first, TEXT(" "), span);
        first = false;
    }
    if (first)
        return;
    if (value.kind == EXPR_STR && !value.str.text.length)
        return;
    // Keep an empty reference until the wrapping label can supply its title.
    // Elsewhere an absent string lets the scene read the current caption.
    struct ast_attr *own = nullptr;
    EACH_BACK (a, *attrs)
        if (slice_equal(a->name, to)) {
            own = a;
            break;
        }
    if (own) {
        own->value = labelled_by_fallback(value, expr_clone(&own->value));
        return;
    }
    struct expr written =
        in_label ? value : labelled_by_fallback(value, (struct expr){EXPR_NONE, .none = span});
    PUSH(attrs, {to, written, span, false});
}

// labelled_by.rs:348-372
struct expr labelled_by_fallback(struct expr value, struct expr other) {
    if (value.kind == EXPR_STR)
        return value.str.text.length ? value : other;
    struct syntax_span span = expr_span(&value);
    struct expr title = {EXPR_IDENT, .ident = {TEXT("$title"), span}};
    struct expr empty = {EXPR_BINARY,
                         .binary = {BIN_OP_EQ, BOX(title), BOX(labelled_by_str(TEXT(""), span)), span}};
    struct expr ternary = {EXPR_TERNARY, .ternary = {BOX(empty), BOX(other), BOX(title), span}};
    return (struct expr){EXPR_LET, .let = {TEXT("$title"), BOX(value), BOX(ternary), span}};
}

// labelled_by.rs:374-386
struct expr labelled_by_flat(const struct expr *e) {
    struct syntax_span span = expr_span(e);
    switch (e->kind) {
    case EXPR_STR:
        return labelled_by_str(slice_join(slice_split_ascii_whitespace(e->str.text), TEXT(" ")), span);
    case EXPR_TERNARY:
        return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(e->ternary.condition)),
                                                       BOX(labelled_by_flat(e->ternary.yes)),
                                                       BOX(labelled_by_flat(e->ternary.no)), span}};
    default:
        return labelled_by_words(a11y_merge_as_string_expr(e, span), span);
    }
}

// labelled_by.rs:388-411
struct expr labelled_by_words(struct expr text, struct syntax_span span) {
    static const struct slice SPACES[] = {TEXT("\t"), TEXT("\r"), TEXT("\n"), TEXT("\x0c")};
    for (uint32_t i = 0; i < sizeof SPACES / sizeof *SPACES; i++)
        text = labelled_by_call(TEXT("replaceAll"),
                                LIST_OF(struct expr_list, text, labelled_by_str(SPACES[i], span),
                                        labelled_by_str(TEXT(" "), span)),
                                span);
    struct expr list = labelled_by_call(
        TEXT("split"), LIST_OF(struct expr_list, text, labelled_by_str(TEXT(" "), span)), span);
    struct expr nonempty = {
        EXPR_ARROW,
        .arrow = {LIST_OF(struct slice_list, TEXT("$word")),
                  BOX((struct expr){EXPR_BINARY,
                                    .binary = {BIN_OP_NE,
                                               BOX((struct expr){EXPR_IDENT, .ident = {TEXT("$word"), span}}),
                                               BOX(labelled_by_str(TEXT(""), span)), span}}),
                  span}};
    struct expr filtered = labelled_by_call(TEXT("filter"), LIST_OF(struct expr_list, list, nonempty), span);
    return labelled_by_call(TEXT("join"),
                            LIST_OF(struct expr_list, filtered, labelled_by_str(TEXT(" "), span)), span);
}

// labelled_by.rs:416-489
// Walk only the title and static containers. A select's choices never name it.
static bool labelled_by_collect_label(struct ast_node_list *nodes, struct expr_option *title,
                                      struct ast_attr_list **control, const struct lower_cx *cx,
                                      struct lower_error *error) {
    EACH (node, *nodes) {
        if (node->kind != AST_NODE_ELEMENT)
            return error_err(TEXT("lower-attr-tag"), REMEDY, ast_node_span(node), error);
        struct slice tag = node->element.tag;
        struct ast_attr_list *attrs = &node->element.attrs;
        struct syntax_span span = node->element.span;
        if (controls_labelable(tag) && names_kind(tag, *attrs).some) {
            if (*control)
                return error_err(TEXT("lower-attr-tag"), format("Multiple controls in one label. {}", REMEDY), span,
                                 error);
            struct slice_option name = controls_input_control(tag, *attrs);
            if (name.some && cx->android_target && !slice_is(name.value, "checkbox")
                && !slice_is(name.value, "range"))
                return error_err(TEXT("lower-attr-tag"),
                                 format("Android cannot present a labeled `{}` control. Use named buttons for the "
                                        "choices.",
                                        name.value),
                                 span, error);
            *control = attrs;
            continue;
        }
        bool refused = slice_is(tag, "label") || names_kind(tag, *attrs).some;
        EACH (a, *attrs)
            refused |= slice_is(a->name, "press") || slice_is(a->name, "href");
        if (refused)
            return error_err(TEXT("lower-attr-tag"), format("A label cannot contain `{}` here. {}", tag, REMEDY), span,
                             error);
        struct a11y_visibility visibility = a11y_merge_a11y_visibility(*attrs);
        struct expr_option own = {};
        if (slice_is(tag, "text") && visibility.kind != A11Y_VISIBILITY_HIDDEN) {
            if (node->element.positional.count)
                own = (struct expr_option){true, labelled_by_flat(&node->element.positional.at[0])};
            if (cx->native_scene)
                a11y_merge_mark_aria_hidden(attrs, node->element.children, span);
        }
        TRY(labelled_by_collect_label(&node->element.children, &own, control, cx, error));
        if (!own.some || visibility.kind == A11Y_VISIBILITY_HIDDEN)
            continue;
        struct expr shown = own.value;
        if (visibility.kind == A11Y_VISIBILITY_CONDITIONAL)
            shown = (struct expr){EXPR_TERNARY,
                                  .ternary = {BOX(visibility.conditional), BOX(own.value),
                                              BOX(labelled_by_str(TEXT(""), span)), span}};
        *title = (struct expr_option){
            true, title->some ? a11y_merge_join_two(title->value, shown, TEXT(" "), span) : shown};
    }
    return true;
}

// labelled_by.rs:492-538
bool lower_lowerer_control_children(struct lower_lowerer *self, struct slice tag, struct slice_option control,
                                    struct ast_node_list children, struct syntax_span span,
                                    struct ast_node_list_option *out, struct lower_error *error) {
    *out = (struct ast_node_list_option){};
    if (!slice_is(tag, "label")) {
        if (!control.some || !slice_is(control.value, "button"))
            return true;
        struct ast_node_list_option face = grouped_unsheet(children), spinner = {};
        struct ast_node_list shown = face.some ? face.value : children;
        if (self->cx.shortcut_platform.some && slice_is(self->cx.shortcut_platform.value, "web"))
            spinner = button_spinner_narrow_progress(shown);
        else
            TRY(button_spinner_spinner_as_image(shown, &spinner, error));
        *out = spinner.some ? spinner : face;
        return true;
    }
    children = ast_node_list_clone(children);
    struct expr_option title = {};
    struct ast_attr_list *input = nullptr;
    TRY(labelled_by_collect_label(&children, &title, &input, &self->cx, error));
    if (!title.some || !input)
        return error_err(TEXT("lower-attr-tag"), REMEDY, span, error);
    if (title.value.kind == EXPR_STR && !title.value.str.text.length)
        return error_err(TEXT("lower-control-unnamed"), TEXT("Give the `label` a nonempty text title."), span, error);
    if (self->cx.native_scene) {
        struct ast_attr *label = nullptr;
        EACH (a, *input)
            if (slice_is(a->name, "aria-label"))
                label = a;
        if (label)
            label->value = labelled_by_fallback(labelled_by_flat(&label->value), title.value);
        else
            PUSH(input, ((struct ast_attr){TEXT("aria-label"), title.value, span, false}));
    }
    *out = (struct ast_node_list_option){true, children};
    return true;
}
