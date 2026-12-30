// contract/types/src/component.rs
#include "types.h"

static bool component_refine_element_handlers(struct slice tag, struct ast_attr_list attrs,
                                              const struct types_scope *scope, const struct ast_component *c,
                                              struct handlers *names, struct component_types *ct,
                                              const struct types_shapes *shapes,
                                              struct size_type_error_pair_list *miscounted,
                                              struct type_error *error);

static void push_numbers(struct types_ty_list *list, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        PUSH(list, ((struct types_ty){.kind = TYPES_TY_NUMBER}));
}

static bool miscounted_has(const struct size_type_error_pair_list *miscounted, size_t ai) {
    for (uint32_t i = 0; i < miscounted->count; i++)
        if (miscounted->at[i].first == ai)
            return true;
    return false;
}

// component.rs:789-818
struct bool_bool_pair component_probe_writes(const struct actions_names *names, struct component_types *ct,
                                             const struct types *types) {
    struct component_types probe = component_types_clone(ct);
    struct sink_sink scratch = {};
    const struct ast_component *c = names->c;
    struct types_scope scope = types_component_scope(types, c, &probe);
    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *a = &c->actions.at[ai];
        types_scope_enter_body(&scope, a, probe.actions.at[ai]);
        struct size_list written = actions_check_body(a, &scope, names, &probe, &types->shapes,
                                                      &(struct calls_bindings){}, &scratch);
        if (a->params.count)
            types_scope_pop(&scope);
        types_scope_retype_written(&scope, c, &probe, written);
    }
    bool changed_slots = !types_ty_list_equal(probe.slots, ct->slots);
    bool changed_keys = !size_types_ty_map_equal(*probe.send_keys, *ct->send_keys);
    ct->send_keys = probe.send_keys;
    ct->slots = probe.slots;
    return (struct bool_bool_pair){changed_slots, changed_keys};
}

// component.rs:820-903
bool component_refine_params_from_view(struct ast_node_list nodes, const struct types_scope *scope,
                                       const struct ast_component *c, struct handlers *names,
                                       struct component_types *ct, const struct types_shapes *shapes,
                                       struct size_type_error_pair_list *miscounted,
                                       struct type_error *error) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        case AST_NODE_ELEMENT:
            TRY(component_refine_element_handlers(n->element.tag, n->element.attrs, scope, c, names, ct,
                                                  shapes, miscounted, error));
            TRY(component_refine_params_from_view(n->element.children, scope, c, names, ct, shapes,
                                                  miscounted, error));
            break;
        case AST_NODE_USE:
            TRY(component_refine_params_from_view(n->use.children, scope, c, names, ct, shapes, miscounted,
                                                  error));
            break;
        case AST_NODE_WHEN:
            TRY(component_refine_params_from_view(n->when.then, scope, c, names, ct, shapes, miscounted,
                                                  error));
            TRY(component_refine_params_from_view(n->when.otherwise, scope, c, names, ct, shapes, miscounted,
                                                  error));
            break;
        case AST_NODE_EACH:
            TRY(component_refine_each(n->each.var, n->each.index, &n->each.list, n->each.body, scope, c,
                                      names, ct, shapes, miscounted, error));
            break;
        case AST_NODE_MATCH:
            TRY(component_refine_match(&n->match.subject, &n->match.some, n->match.none, scope, c, names, ct,
                                       shapes, miscounted, error));
            break;
        case AST_NODE_MATCH_ARMS:
            TRY(component_refine_match_arms(&n->match_arms.subject, n->match_arms.outcome, n->match_arms.arms,
                                            scope, c, names, ct, shapes, miscounted, error));
            break;
        case AST_NODE_LET:
            TRY(component_refine_let(n->let.name, &n->let.value, n->let.body, scope, c, names, ct, shapes,
                                     miscounted, error));
            break;
        case AST_NODE_WITH_STYLE:
            TRY(component_refine_params_from_view(n->with_style.body, scope, c, names, ct, shapes, miscounted,
                                                  error));
            break;
        case AST_NODE_SECTION:
            TRY(component_refine_params_from_view(n->section.body, scope, c, names, ct, shapes, miscounted,
                                                  error));
            break;
        }
    }
    return true;
}

// component.rs:907-1135
static bool component_refine_element_handlers(struct slice tag, struct ast_attr_list attrs,
                                              const struct types_scope *scope, const struct ast_component *c,
                                              struct handlers *names, struct component_types *ct,
                                              const struct types_shapes *shapes,
                                              struct size_type_error_pair_list *miscounted,
                                              struct type_error *error) {
    struct slice_option control = controls_input_control(tag, attrs);
    bool checkbox = control.some && slice_is(control.value, "checkbox");
    struct slice_option payload_control = controls_payload_control(tag, attrs);
    bool field = payload_control.some && slice_is(payload_control.value, "field");
    bool file = control.some && slice_is(control.value, "file");
    bool range = control.some && slice_is(control.value, "range");
    bool select_control = control.some && slice_is(control.value, "select");
    struct types_ty choice = {.kind = TYPES_TY_STRING};
    if (select_control && controls_select_multiple(tag, attrs))
        choice =
            (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX((struct types_ty){.kind = TYPES_TY_STRING})};
    else if (select_control)
        choice = ids_choice_ty(attrs, scope, shapes);
    if (choice.kind == TYPES_TY_UNKNOWN)
        names->late_select = true;
    bool bound_type = false;
    if (slice_is(tag, "input")) {
        EACH (a, attrs) {
            if (slice_is(a->name, "type") && a->value.kind != EXPR_STR
                && !controls_text_input_type(&a->value)) {
                bound_type = true;
                break;
            }
        }
    }
    EACH (a, attrs) {
        if (slice_is(tag, "select") && slice_is(a->name, "select"))
            return sink_err(
                TEXT("type-handler-event"),
                TEXT("`select` uses `change=handler` when an option is chosen (receiving the option's "
                     "`value`); `select=` is the text-selection event (`MarkdownSelection` / `InputEvent`)"),
                a->span, error);
        if (!types_shapes_is_host_handler(shapes, tag, a))
            continue;
        struct expr_ref_handler_switch_option_pair switched = syntax_switched_handler(a->name, &a->value);
        const struct expr *action = switched.first;
        struct slice name;
        struct expr_list args = {};
        if (action->kind == EXPR_IDENT) {
            name = action->ident.name;
        } else if (action->kind == EXPR_CALL) {
            name = action->call.name;
            args = action->call.args;
        } else {
            continue;
        }
        size_t *found = slice_size_map_get(names->actions, name);
        if (!found)
            continue;
        size_t ai = *found;
        handlers_refine_siblings(names, ai, c->actions.at[ai].body, scope, shapes, ct);
        for (uint32_t i = 0; i < args.count; i++) {
            const struct expr *arg = &args.at[i];
            if (i >= ct->actions.at[ai].count)
                continue;
            struct types_ty t;
            TRY(inference_infer(arg, scope, shapes, &t, error));
            struct types_ty *declared = &ct->actions.at[ai].at[i];
            bool constrained =
                types_ty_contains_enum(declared)
                || (c->actions.at[ai].params.at[i].ty.some && types_ty_contains_list_maximum(declared));
            if (constrained && !enums_accepts_expr(declared, arg, &t, scope, shapes))
                return sink_err(TEXT("type-argument"),
                                format("`{}` expects `{}`, given `{}`{}", calls_shown(name),
                                       types_ty_text(declared), types_ty_text(&t),
                                       enums_rejection(declared, arg)),
                                expr_span(arg), error);
            if (constrained)
                continue;
            struct types_ty_option unified = types_ty_unify(declared, &t);
            if (unified.some)
                *declared = unified.value;
        }
        if (bound_type && slice_in(a->name, "change", "input") && args.count < ct->actions.at[ai].count
            && !types_ty_is_complete(&ct->actions.at[ai].at[ct->actions.at[ai].count - 1])) {
            struct syntax_span at = a->span;
            EACH (t, attrs) {
                if (slice_is(t->name, "type")) {
                    at = t->span;
                    break;
                }
            }
            return sink_err(
                TEXT("type-cannot-infer"),
                format("cannot infer what `{}=` carries to `{}`: this `input`'s `type` is neither a literal "
                       "nor a choice between text fields' (`shown ? \"text\" : \"password\"`)",
                       a->name, name),
                at, error);
        }
        struct slice event = syntax_typed_event(a->name, payload_control);
        bool change_input = slice_in(a->name, "change", "input");
        struct types_ty_list payload = {};
        if (slice_in(event, "framenavigate", "framemessage")) {
        } else if (change_input && bound_type) {
        } else if (change_input && checkbox) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_BOOL}));
        } else if (change_input && range) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_NUMBER}));
        } else if (change_input && choice.kind != TYPES_TY_STRING) {
            PUSH(&payload, types_ty_clone(&choice));
        } else if (change_input && file) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_LIST,
                                              .list = BOX((struct types_ty){.kind = TYPES_TY_RECORD,
                                                                            .record = TEXT("Picked")})}));
        } else if (slice_in(a->name, "change", "input", "compositionstart", "compositionend", "keydown",
                            "key", "keycapture", "keyup", "message", "navigate", "error",
                            "pictureinpictureerror")) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_STRING}));
        } else if (slice_in(a->name, "timeupdate", "durationchange")) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_NUMBER}));
        } else if (slice_in(a->name, "hover", "fullscreenchange", "accessibilityfocuschange")) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_BOOL}));
        } else if (slice_is(a->name, "select") && field) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("InputEvent")}));
        } else if (slice_is(a->name, "select")) {
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("MarkdownSelection")}));
        } else if (slice_in(a->name, "scroll", "pan", "panrelease", "detentrelease", "heightrelease",
                            "resize")) {
            push_numbers(&payload, 2);
        } else if (slice_is(a->name, "transformgeometry")) {
            push_numbers(&payload, 4);
        } else if (slice_is(a->name, "transformrelease")) {
            push_numbers(&payload, 6);
        } else if (slice_is(a->name, "reorderdrop")) {
            size_t len = ct->actions.at[ai].count;
            bool keys = args.count < len && ct->actions.at[ai].at[args.count].kind == TYPES_TY_LIST;
            struct types_ty item = {.kind = TYPES_TY_STRING};
            if (keys)
                item = (struct types_ty){.kind = TYPES_TY_LIST,
                                         .list = BOX((struct types_ty){.kind = TYPES_TY_STRING})};
            PUSH(&payload, item);
            PUSH(&payload, ((struct types_ty){.kind = TYPES_TY_OPTION,
                                              .option = BOX((struct types_ty){.kind = TYPES_TY_STRING})}));
        }
        if (slice_in(event, "press", "delete") && args.count == 0
            && types_ty_list_action(ct->actions.at[ai])) {
            PUSH(&payload, types_ty_clone(&ct->actions.at[ai].at[0]));
        } else {
            struct slice_option record = selection_event_record(event);
            if (record.some) {
                size_t n = args.count + payload.count + 1;
                bool fits = false;
                if (ct->actions.at[ai].count == n) {
                    const struct types_ty *last = &ct->actions.at[ai].at[n - 1];
                    fits = last->kind == TYPES_TY_UNKNOWN
                           || (last->kind == TYPES_TY_RECORD && selection_event_hands(event, last->record));
                }
                if (fits && slice_in(event, "dblclick", "panrelease", "hover", "imageload")
                    && slice_set_has(shapes->declared, record.value))
                    return sink_err(TEXT("type-handler-payload"),
                                    format("`{}` supplies the built-in `{}`. Please rename the app's `{}` "
                                           "type to read the event, or omit the event parameter.",
                                           a->name, record.value, record.value),
                                    a->span, error);
                if (fits) {
                    const struct types_ty *last = &ct->actions.at[ai].at[n - 1];
                    struct types_ty pushed =
                        last->kind == TYPES_TY_UNKNOWN
                            ? (struct types_ty){.kind = TYPES_TY_RECORD, .record = record.value}
                            : types_ty_clone(last);
                    PUSH(&payload, pushed);
                }
            }
        }
        bool counted = args.count + payload.count == ct->actions.at[ai].count;
        bool unknown = payload.count == 0 && bound_type && change_input;
        if (!counted && payload.count && payload.at[0].kind == TYPES_TY_ID) {
            struct slice message = format("declare `{}` with the arguments written in `{}=`, then `value: "
                                          "{}`, the `select`'s new value, and optionally `event: InputEvent`",
                                          calls_shown(name), a->name, types_ty_text(&payload.at[0]));
            PUSH(miscounted, ((struct size_type_error_pair){
                                 ai, type_error_new(TEXT("type-handler-payload"), message, a->span)}));
        } else if (!counted && !unknown && !miscounted_has(miscounted, ai)) {
            struct slice_types_ty_pair_list params = {};
            for (uint32_t p = 0; p < c->actions.at[ai].params.count && p < ct->actions.at[ai].count; p++)
                PUSH(&params, ((struct slice_types_ty_pair){c->actions.at[ai].params.at[p].name,
                                                            types_ty_clone(&ct->actions.at[ai].at[p])}));
            struct types_ty_option_list arg_types = {};
            for (uint32_t i = 0; i < args.count; i++) {
                struct types_ty inferred;
                struct type_error ignored = {};
                struct types_ty_option option = {};
                if (inference_infer(&args.at[i], scope, shapes, &inferred, &ignored))
                    option = (struct types_ty_option){true, inferred};
                PUSH(&arg_types, option);
            }
            struct slice message =
                payload_handler_arity_message(a->name, payload_control, name, args, params, arg_types);
            PUSH(miscounted, ((struct size_type_error_pair){
                                 ai, type_error_new(TEXT("analyze-handler-arity"), message, a->span)}));
        }
        uint32_t start =
            ct->actions.at[ai].count > payload.count ? ct->actions.at[ai].count - payload.count : 0;
        for (uint32_t offset = 0; offset < payload.count; offset++) {
            struct types_ty *ty = &payload.at[offset];
            uint32_t last = start + offset;
            if (args.count < ct->actions.at[ai].count && last < ct->actions.at[ai].count) {
                struct types_ty declared = types_ty_clone(&ct->actions.at[ai].at[last]);
                bool bounded =
                    c->actions.at[ai].params.at[last].ty.some && types_ty_contains_list_maximum(&declared);
                struct types_ty_option unified = types_ty_unify(&declared, ty);
                if (unified.some
                    && (!(types_ty_contains_enum(&declared) || bounded || ids_contains(&declared))
                        || checks_can_unify(&declared, ty))) {
                    ct->actions.at[ai].at[last] = bounded ? declared : unified.value;
                } else {
                    if (!counted)
                        continue;
                    struct slice message =
                        payload_type_message(a->name, payload_control, &c->actions.at[ai], last,
                                             (struct types_ty_ref_types_ty_ref_pair){ty, &declared});
                    return sink_err(TEXT("type-handler-payload"), message, a->span, error);
                }
            }
        }
    }
    return true;
}
