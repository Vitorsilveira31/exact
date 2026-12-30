// contract/lower/src/handlers.rs
#include "lower.h"

static bool lower_lowerer_action_target(struct lower_lowerer *self, const struct expr *action,
                                        struct syntax_span span,
                                        struct slice_expr_list_size_types_ty_list_tuple *out,
                                        struct lower_error *error);

// The refusal of an action name that the component does not declare.
static bool unknown_action(struct slice name, struct syntax_span span, struct lower_error *error) {
    return error_err(TEXT("lower-unknown-action"), format("`{}` is not an action of the component", name),
                     span, error);
}

// Whether the parameters after the `given` arguments do not open with the `ReorderEvent` payload.
static bool reorder_drop_missing(struct types_ty_list params, uint32_t given) {
    struct types_ty_list rest = SUBLIST(params, given, params.count);
    return rest.count < 2 || !types_ty_reorder_drop(SUBLIST(rest, 0, 2));
}

// Whether one of the payload parameters that the event supplies, after the `given` arguments, is not a number.
static bool payload_not_numeric(struct slice event, struct types_ty_list params, uint32_t given) {
    struct size_range_option arity = payload_handler_arity(event, 0);
    if (!arity.some)
        UNREACHABLE("a numeric event");
    struct types_ty_list rest = SUBLIST(params, given, params.count);
    struct types_ty number = {.kind = TYPES_TY_NUMBER};
    for (size_t i = 0; i < rest.count && i < arity.value.start; i++)
        if (!types_ty_equal(&rest.at[i], &number))
            return true;
    return false;
}

// handlers.rs:16-45
struct lower_error_option handlers_unheard_toggle(struct slice tag, struct ast_attr_list attrs,
                                                  const struct ast_attr *a, bool in_header) {
    bool popover = false, swipe = false;
    EACH (x, attrs) {
        popover |= slice_is(x->name, "popover");
        swipe |= slice_starts(x->name, TEXT("swipe"));
    }
    if (!slice_is(a->name, "toggle") || popover || swipe_rows_opens(attrs)
        || (in_header && search_is_search(tag, attrs)))
        return (struct lower_error_option){};
    struct slice instead = TEXT("to act when it is pressed, use `press`");
    if (slice_is(tag, "input"))
        instead =
            TEXT("an `input type=\"search\"` in a route's `header` says that its search opened or closed");
    else if (slice_is(tag, "summary"))
        instead = TEXT("a `summary` runs the `toggle` of its `details`");
    else if (slice_is(tag, "dialog"))
        instead = TEXT("a `dialog` says it closed with `close`");
    else if (swipe)
        instead = TEXT(
            "a `scroll` says that its swipe actions opened when it names them with `SwipeActions(ids=[…])`");
    return (struct lower_error_option){true,
                                       {
                                           TEXT("lower-handler-tag"),
                                           format("`toggle` fires at a popover, a `details` or a row's swipe "
                                                  "actions as they open or close (HTML's "
                                                  "`ToggleEvent`), never at the button that opens them, and "
                                                  "this `{}` is none of these, so its `toggle` "
                                                  "would never run. Write `toggle=` on the element with "
                                                  "`popover`, on the `details`, or on the row with "
                                                  "`delete=` (its `newState` says which way it went); {}",
                                                  tag, instead),
                                           a->span,
                                       }};
}

// handlers.rs:49-165
bool lower_lowerer_handler(struct lower_lowerer *self, struct slice tag, struct slice event,
                           struct slice_option control, const struct ast_attr *a,
                           const struct types_scope *scope, uint16_t locals,
                           struct event_kind_u32_plan_code_list_triple_list *handlers,
                           struct lower_error *error) {
    if (slice_is(event, "submit") && slice_is(tag, "textarea"))
        return error_err(
            TEXT("lower-handler-tag"),
            TEXT("a `textarea` has no `submit` because Return inserts a newline. "
                 "For multiline text, use `textarea bind=draft` followed by `button \"Send\" press=send`. "
                 "To send on Return, use a single-line `input bind=draft submit=send`. "
                 "Keep the field's label."),
            a->span, error);
    bool text_event = slice_in(event, "beforeinput", "compositionstart", "compositionend")
                      || (slice_is(event, "selectionchange") && slice_in(tag, "input", "textarea"));
    if (text_event && !controls_edits_text(control))
        return error_err(TEXT("lower-attr-tag"),
                         format("`{}` requires a plain text input or textarea", event), a->span, error);
    if (slice_is(event, "scrollsnapchange") && !slice_in(tag, "scroll", "list"))
        return error_err(TEXT("lower-attr-tag"),
                         format("`scrollsnapchange` fires at the scroller that snaps, and this is a `{}`. "
                                "Put it on the `scroll` or `list` with `scroll-snap-type`",
                                tag),
                         a->span, error);
    struct expr_ref_handler_switch_option_pair switched = syntax_switched_handler(event, &a->value);
    struct slice_expr_list_size_types_ty_list_tuple target = {};
    TRY(lower_lowerer_action_target(self, switched.first, a->span, &target, error));
    struct slice name = target.first;
    struct expr_list args = target.second;
    size_t ai = target.third;
    struct types_ty_list action_param_tys = target.fourth;
    // The view is inlined, so a handler behind a child's `action`
    // prop names the real action here: its arity is checked now,
    // not at dispatch (LLP 1006 §8's circle-back; LLP 1017 P1b).
    bool valid = payload_handler_accepts(syntax_typed_event(event, control), args.count, action_param_tys);
    if (!valid) {
        struct slice_types_ty_pair_list params = {};
        if (ai < self->root->actions.count) {
            struct syntax_ast_param_list decl = self->root->actions.at[ai].params;
            for (size_t i = 0; i < decl.count && i < action_param_tys.count; i++)
                PUSH(&params, {decl.at[i].name, types_ty_clone(&action_param_tys.at[i])});
        } else {
            for (size_t i = 0; i < action_param_tys.count; i++)
                PUSH(&params, {format("arg{}", (uint32_t)i), types_ty_clone(&action_param_tys.at[i])});
        }
        struct types_ty_option_list arg_types = {};
        for (uint32_t i = 0; i < args.count; i++) {
            struct types_ty ty = {};
            struct slice_syntax_span_pair probe_error = {};
            bool known = types_scope_probe(scope, &args.at[i], &self->types->shapes, &ty, &probe_error);
            PUSH(&arg_types, ((struct types_ty_option){known, ty}));
        }
        return error_err(TEXT("lower-handler-arity"),
                         payload_handler_arity_message(event, control, name, args, params, arg_types),
                         a->span, error);
    }
    // Then optionally its `ReorderEvent` (LLP 1094 D2), which the
    // arity rule holds to its type.
    if (slice_is(event, "reorderdrop") && reorder_drop_missing(action_param_tys, args.count))
        return error_err(
            TEXT("lower-handler-type"),
            TEXT("`reorderdrop` supplies string and option<string>, then optionally a `ReorderEvent`. "
                 "To move all the rows that the list's `bind` selects, take their keys as `string[]` "
                 "in place of the string"),
            a->span, error);
    if (slice_in(event, "pan", "panrelease", "detentrelease", "heightrelease", "transformgeometry",
                 "transformrelease")
        && payload_not_numeric(event, action_param_tys, args.count))
        return error_err(TEXT("lower-handler-type"),
                         format("`{}` supplies only numeric payload parameters", event), a->span, error);
    struct plan_code_list codes = {};
    if (types_ty_list_action(action_param_tys))
        TRY(lower_lowerer_list_event(self, tag, ai, a->span, scope, locals, &codes, error));
    else
        TRY(lower_lowerer_handler_args(self, args, scope, locals, &codes, error));
    struct event_kind_option kind = event_kind_from_name(event);
    if (!kind.some)
        UNREACHABLE("tag table admitted an unknown handler");
    PUSH(handlers, ((struct event_kind_u32_plan_code_list_triple){kind.value, self->actions.at[ai], codes}));
    return true;
}

// handlers.rs:167-172
bool lower_lowerer_handler_target(struct lower_lowerer *self, const struct ast_attr *a,
                                  struct slice_expr_list_size_types_ty_list_tuple *out,
                                  struct lower_error *error) {
    return lower_lowerer_action_target(self, &a->value, a->span, out, error);
}

// handlers.rs:174-212
static bool lower_lowerer_action_target(struct lower_lowerer *self, const struct expr *action,
                                        struct syntax_span span,
                                        struct slice_expr_list_size_types_ty_list_tuple *out,
                                        struct lower_error *error) {
    struct slice_expr_list_pair_option split = components_frames_split_action_arg(action);
    if (!split.some)
        return error_err(TEXT("lower-handler"), TEXT("a handler is an action name or `action(args)`"), span,
                         error);
    struct slice name = split.value.first;
    struct expr_list args = split.value.second;
    size_t *found = slice_size_map_get(self->action_names, name);
    if (!found)
        return unknown_action(name, span, error);
    size_t ai = *found;
    const struct component_types *component = &self->types->components.at[self->components.active_component];
    struct types_ty_list params = {};
    if (ai < component->actions.count) {
        params = component->actions.at[ai];
    } else {
        size_t *prop = size_size_map_get(self->components.active_action_prop_types, ai);
        if (!prop)
            return unknown_action(name, span, error);
        struct types_ty_list_option prop_params =
            components_frames_action_prop_params(&component->props.at[*prop]);
        if (!prop_params.some)
            return error_err(TEXT("lower-unknown-action"), format("`{}` is not a typed action prop", name),
                             span, error);
        params = prop_params.value;
    }
    *out = (struct slice_expr_list_size_types_ty_list_tuple){name, args, ai, params};
    return true;
}

// handlers.rs:214-223
bool lower_lowerer_handler_args(struct lower_lowerer *self, struct expr_list args,
                                const struct types_scope *scope, uint16_t locals, struct plan_code_list *out,
                                struct lower_error *error) {
    struct plan_code_list codes = {};
    EACH (arg, args) {
        struct plan_code code = {};
        TRY(lower_lowerer_expr_code(self, arg, scope, locals, &code, error));
        PUSH(&codes, code);
    }
    *out = codes;
    return true;
}
