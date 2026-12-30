// contract/lower/src/disclosure.rs
#include "lower.h"

#define FORM                                                                                                 \
    TEXT("write `details open=expanded toggle=changed:` with `summary \"…\"` as its first child, and set "   \
         "the state with `expanded = e.newState == \"open\"` in `action changed(e: ToggleEvent)`")
#define EXPANDED TEXT("aria-expanded")
#define EXPAND_MORE TEXT("icon||0 0 24 24|M16.59 8.59 12 13.17 7.41 8.59 6 10l6 6 6-6Z|")
#define EXPAND_LESS TEXT("icon||0 0 24 24|M12 8l-6 6 1.41 1.41L12 10.83l4.59 4.58L18 14Z|")
#define CHEVRON_DOWN TEXT("icon|chevron.down|0 0 16 16|M3.35 5.65 8 10.3l4.65-4.65.7.7L8 11.7 2.65 6.35Z|")
#define CHEVRON_UP TEXT("icon|chevron.up|0 0 16 16|M3.35 10.35 8 5.7l4.65 4.65.7-.7L8 4.3 2.65 9.65Z|")

static bool disclosure_holds_summary(const struct ast_node *node);
static bool disclosure_trails(struct slice_option host);

static struct expr disclosure_str(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

static struct ast_attr disclosure_text_attr(struct slice name, struct slice text, struct syntax_span span) {
    return disclosure_attr(name, disclosure_str(text, span), span);
}

static struct ast_attr disclosure_number_attr(struct slice name, double value, struct syntax_span span) {
    return disclosure_attr(name, (struct expr){EXPR_NUMBER, .number = {value, span}}, span);
}

// The state of the disclosure as a ternary: `open` picks `now`, otherwise `other`.
static struct expr *disclosure_state(const struct expr *open, struct slice now, struct slice other,
                                     struct syntax_span span) {
    struct expr ternary = {EXPR_TERNARY, .ternary = {BOX(expr_clone(open)), BOX(disclosure_str(now, span)),
                                                     BOX(disclosure_str(other, span)), span}};
    return BOX(ternary);
}

// The first attribute named `name`, if any.
static const struct ast_attr *disclosure_named(struct ast_attr_list list, struct slice name) {
    EACH (a, list)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// The last attribute named `name`, if any.
static const struct ast_attr *disclosure_last(struct ast_attr_list list, struct slice name) {
    EACH_BACK (a, list)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// disclosure.rs:12-14
bool disclosure_refuse(struct slice message, struct syntax_span span, struct lower_error *error) {
    return error_err(TEXT("lower-details"), message, span, error);
}

// disclosure.rs:17-23
// Whether the node is a summary, or a condition or loop that holds one.
static bool disclosure_holds_summary(const struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT)
        return slice_is(node->element.tag, "summary");
    if (node->kind == AST_NODE_USE)
        return false;
    EACH (child, ast_node_children(node))
        if (disclosure_holds_summary(*child))
            return true;
    return false;
}

// disclosure.rs:25-32
struct ast_attr disclosure_attr(struct slice name, struct expr value, struct syntax_span span) {
    return (struct ast_attr){name, value, span, false};
}

// disclosure.rs:35-37
// Whether the platform draws the indicator after the label, at the far edge.
static bool disclosure_trails(struct slice_option host) {
    return host.some && slice_in(host.value, "ios", "android", "windows");
}

// disclosure.rs:52-120
struct ast_node disclosure_indicator(struct slice_option host, const struct expr *open, double gap,
                                     struct syntax_span span, uint32_t instance) {
    struct slice platform = host.some ? host.value : (struct slice){};
    struct ast_attr_list attrs = {};
    PUSH(&attrs, disclosure_text_attr(TEXT("alt"), TEXT(""), span));
    PUSH(&attrs, disclosure_text_attr(TEXT("object-fit"), TEXT("contain"), span));
    PUSH(&attrs, disclosure_number_attr(TEXT("flex-shrink"), 0.0, span));
    PUSH(&attrs, disclosure_number_attr(TEXT("font-weight"), 600.0, span));
    struct slice closed = TEXT("sf/chevron.forward");
    struct slice opened = TEXT("sf/chevron.down");
    if (slice_is(platform, "linux")) {
        closed = TEXT("sf/arrowtriangle.forward.fill");
        opened = TEXT("sf/arrowtriangle.down.fill");
    } else if (slice_is(platform, "android")) {
        closed = EXPAND_MORE;
        opened = EXPAND_LESS;
    } else if (slice_is(platform, "windows")) {
        closed = CHEVRON_DOWN;
        opened = CHEVRON_UP;
    }
    if (slice_is(platform, "ios")) {
        PUSH(&attrs, disclosure_text_attr(TEXT("width"), TEXT("0.82em"), span));
        PUSH(&attrs, disclosure_text_attr(TEXT("height"), TEXT("0.82em"), span));
        PUSH(&attrs, disclosure_text_attr(TEXT("margin-inline-start"), TEXT("auto"), span));
        PUSH(&attrs, disclosure_text_attr(TEXT("color"), TEXT("-exact-secondary-label"), span));
    } else if (slice_is(platform, "android")) {
        PUSH(&attrs, disclosure_number_attr(TEXT("width"), 24.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("height"), 24.0, span));
        PUSH(&attrs, disclosure_text_attr(TEXT("margin-inline-start"), TEXT("auto"), span));
    } else if (slice_is(platform, "windows")) {
        PUSH(&attrs, disclosure_number_attr(TEXT("width"), 16.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("height"), 16.0, span));
        PUSH(&attrs, disclosure_text_attr(TEXT("margin-inline-start"), TEXT("auto"), span));
    } else if (slice_is(platform, "linux")) {
        PUSH(&attrs, disclosure_number_attr(TEXT("width"), 16.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("height"), 16.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("margin-inline-end"), -gap, span));
    } else {
        PUSH(&attrs, disclosure_number_attr(TEXT("width"), 11.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("height"), 11.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("font-size"), 10.0, span));
        PUSH(&attrs, disclosure_number_attr(TEXT("margin-inline-end"), 2.0 - gap, span));
        PUSH(&attrs, disclosure_text_attr(TEXT("color"), TEXT("-exact-tertiary-label"), span));
    }
    struct expr yes = disclosure_str(format("symbol:{}", opened), span);
    struct expr no = disclosure_str(format("symbol:{}", closed), span);
    struct expr symbol = {EXPR_TERNARY, .ternary = {BOX(expr_clone(open)), BOX(yes), BOX(no), span}};
    return (struct ast_node){
        AST_NODE_ELEMENT,
        .element = {TEXT("image"), LIST_OF(struct expr_list, symbol), attrs, {}, span, instance}};
}

// disclosure.rs:124-134
struct ast_attr_option_option disclosure_own(struct slice tag, const struct ast_attr *a, bool native) {
    if (!slice_is(tag, "details"))
        return (struct ast_attr_option_option){};
    if (slice_is(a->name, "open") && !native) {
        struct ast_attr named = ast_attr_clone(a);
        named.name = EXPANDED;
        return (struct ast_attr_option_option){true, {true, named}};
    }
    if (slice_is(a->name, "open") || slice_is(a->name, "toggle"))
        return (struct ast_attr_option_option){true, {}};
    return (struct ast_attr_option_option){};
}

// disclosure.rs:138-274
bool lower_lowerer_disclosure(struct lower_lowerer *self, struct slice_slice_option_pair arg1,
                              struct ast_attr_list attrs, struct ast_node_list children,
                              const struct types_scope *scope, struct syntax_span_u32_pair arg5,
                              struct ast_node_list_option *out, struct lower_error *error) {
    struct slice tag = arg1.first;
    struct slice_option parent = arg1.second;
    struct syntax_span span = arg5.first;
    uint32_t instance = arg5.second;
    *out = (struct ast_node_list_option){};
    if (slice_is(tag, "summary") && !(parent.some && slice_is(parent.value, "details")))
        return disclosure_refuse(TEXT("Put `summary` directly inside a `details`."), span, error);
    if (!slice_is(tag, "details"))
        return true;
    struct slice_option host = self->cx.shortcut_platform;
    if (self->profile == PROFILE_TERMINAL || (host.some && slice_is(host.value, "tvos")))
        return disclosure_refuse(
            TEXT("This host has no `details`. Keep `open` in state, toggle it from a `button` with "
                 "`aria-expanded=open`, show the content `if open`, and call `focus(\"id\")` for the button "
                 "when it closes."),
            span, error);
    bool summary_first = children.count && children.at[0].kind == AST_NODE_ELEMENT
                         && disclosure_holds_summary(&children.at[0]);
    if (!summary_first)
        return disclosure_refuse(
            format("A `details` starts with its `summary`, which names it and opens it: {}.", FORM),
            children.count ? ast_node_span(&children.at[0]) : span, error);
    struct ast_attr_list label = children.at[0].element.attrs;
    for (uint32_t i = 1; i < children.count; i++)
        if (disclosure_holds_summary(&children.at[i]))
            return disclosure_refuse(TEXT("A `details` has one `summary`."), ast_node_span(&children.at[i]),
                                     error);
    const struct ast_attr *press = disclosure_named(label, TEXT("press"));
    if (press)
        return disclosure_refuse(
            TEXT("A `summary` runs the `toggle` of its `details`. Move the action there."), press->span,
            error);
    const struct ast_attr *expanded_attr = disclosure_named(attrs, EXPANDED);
    if (!expanded_attr)
        expanded_attr = disclosure_named(label, EXPANDED);
    if (expanded_attr)
        return disclosure_refuse(
            format("A `details` tells by itself whether it is open. Remove `{}`.", EXPANDED),
            expanded_attr->span, error);
    const struct ast_attr *open_attr = disclosure_last(attrs, TEXT("open"));
    const struct ast_attr *toggle_attr = disclosure_last(attrs, TEXT("toggle"));
    if (!open_attr && !toggle_attr) {
        if (!host.some || slice_is(host.value, "web"))
            return true;
        return disclosure_refuse(
            format("Only a browser keeps the state of a `details`. Here the app holds it: {}.", FORM), span,
            error);
    }
    if (!open_attr || !toggle_attr)
        return disclosure_refuse(
            format(
                "`open` and `toggle` of a `details` come together, so that state follows the disclosure: {}.",
                FORM),
            open_attr ? open_attr->span : toggle_attr->span, error);
    struct types_ty ty = {};
    struct type_error infer_error = {};
    if (inference_infer(&open_attr->value, scope, &self->types->shapes, &ty, &infer_error)
        && ty.kind != TYPES_TY_BOOL)
        return disclosure_refuse(
            format("`open` of a `details` is true or false; this is `{}`.", types_ty_text(&ty)),
            open_attr->span, error);
    struct slice_expr_list_size_types_ty_list_tuple target = {};
    TRY(lower_lowerer_handler_target(self, toggle_attr, &target, error));
    struct expr_list args = expr_list_clone(target.second);
    if (args.count < target.fourth.count) {
        struct expr old_state = {EXPR_NAMED_ARG,
                                 .named_arg = {TEXT("oldState"),
                                               disclosure_state(&open_attr->value, TEXT("open"),
                                                                TEXT("closed"), toggle_attr->span),
                                               toggle_attr->span}};
        struct expr new_state = {EXPR_NAMED_ARG,
                                 .named_arg = {TEXT("newState"),
                                               disclosure_state(&open_attr->value, TEXT("closed"),
                                                                TEXT("open"), toggle_attr->span),
                                               toggle_attr->span}};
        PUSH(&args, ((struct expr){EXPR_CALL, .call = {TEXT("ToggleEvent"),
                                                       LIST_OF(struct expr_list, old_state, new_state),
                                                       toggle_attr->span}}));
    }
    struct ast_attr expanded = disclosure_attr(EXPANDED, expr_clone(&open_attr->value), open_attr->span);
    struct expr press_call = {EXPR_CALL, .call = {target.first, args, toggle_attr->span}};
    struct slice_ast_attr_list_pair_option class_rows = {};
    TRY(lower_lowerer_class_rows(self, label, &class_rows, error));
    bool laid_out = (class_rows.some && disclosure_named(class_rows.value.second, TEXT("display")))
                    || disclosure_named(label, TEXT("display"));
    children = ast_node_list_clone(children);
    struct ast_node *summary = &children.at[0];
    if (summary->kind == AST_NODE_ELEMENT) {
        PUSH(&summary->element.attrs, expanded);
        PUSH(&summary->element.attrs, disclosure_attr(TEXT("press"), press_call, toggle_attr->span));
    }
    if (self->cx.native_scene) {
        if (summary->kind == AST_NODE_ELEMENT) {
            PUSH(&summary->element.attrs,
                 disclosure_attr(TEXT("role"), disclosure_str(TEXT("button"), span), span));
            if (host.some && slice_is(host.value, "macos"))
                PUSH(&summary->element.attrs,
                     disclosure_attr(TEXT("-exact-return-presses"), disclosure_str(TEXT("descendants"), span),
                                     span));
            bool drawn = host.some && !slice_is(host.value, "web") && !laid_out;
            double gap = grouped_summary(&summary->element.attrs, drawn, host, span);
            if (drawn) {
                struct ast_node chevron =
                    disclosure_indicator(host, &open_attr->value, gap, open_attr->span, instance);
                uint32_t at = disclosure_trails(host) ? summary->element.children.count : 0;
                INSERT(&summary->element.children, at, chevron);
            }
        }
        struct expr shown = {EXPR_TERNARY, .ternary = {BOX(expr_clone(&open_attr->value)),
                                                       BOX(disclosure_str(TEXT("flex"), span)),
                                                       BOX(disclosure_str(TEXT("none"), span)), span}};
        struct ast_node_list content = {};
        for (uint32_t i = 1; i < children.count; i++)
            PUSH(&content, children.at[i]);
        children.count = 1;
        struct ast_attr_list column_attrs =
            LIST_OF(struct ast_attr_list, disclosure_attr(TEXT("display"), shown, span));
        struct ast_node column = {AST_NODE_ELEMENT,
                                  .element = {TEXT("column"), {}, column_attrs, content, span, instance}};
        PUSH(&children, column);
    }
    *out = (struct ast_node_list_option){true, children};
    return true;
}
