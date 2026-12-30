// contract/types/src/checks.rs
#include "types.h"

// The recursion that the match-arm helpers call back, with the context this walk does not need.
static bool checks_collect_owner_scopes_in(void *context, struct ast_node_list nodes,
                                           const struct types_scope *scope, const struct types_shapes *shapes,
                                           struct u32_u8_pair_types_scope_map *scopes) {
    (void)context;
    return checks_collect_owner_scopes(nodes, scope, shapes, scopes);
}

// checks.rs:379-471
bool checks_infer_owned_state_initializers(const struct ast_component *c, struct component_types *ct,
                                           const struct types *types, struct inline_owner_list_option owners,
                                           struct type_error *error) {
    if (!owners.some)
        return true;
    struct inline_owner_list list = owners.value;
    bool all_root = true;
    EACH (owner, list)
        all_root &= owner->kind == INLINE_OWNER_ROOT;
    if (all_root)
        return true;
    struct u32_u8_pair_types_scope_map_bool_pair owned = checks_owner_scopes(c, ct, types);
    struct u32_u8_pair_types_scope_map scopes = owned.first;
    bool complete = owned.second;

    struct slice_ref_types_ty_triple_list names = {};
    for (uint32_t i = 0; i < c->props.count; i++) {
        struct slice_ref_types_ty_triple entry = {
            c->props.at[i].name, {.kind = REF_PROP, .prop = i}, types_ty_clone(&ct->props.at[i])};
        PUSH(&names, entry);
    }
    for (uint32_t j = 0; j < c->injects.count; j++) {
        uint32_t i = c->props.count + j;
        struct slice_ref_types_ty_triple entry = {
            c->injects.at[j].name, {.kind = REF_PROP, .prop = i}, types_ty_clone(&ct->props.at[i])};
        PUSH(&names, entry);
    }

    // What settled before any instance renders: derives and resources.
    struct slice_ref_types_ty_triple_list settled = {};
    for (uint32_t i = 0; i < c->derives.count; i++) {
        struct slice_ref_types_ty_triple entry = {
            c->derives.at[i].name, {.kind = REF_DERIVE, .derive = i}, types_ty_clone(&ct->derives.at[i])};
        PUSH(&settled, entry);
    }
    for (uint32_t i = 0; i < c->resources.count; i++) {
        struct slice_ref_types_ty_triple entry = {c->resources.at[i].name,
                                                  {.kind = REF_RESOURCE, .resource = i},
                                                  types_ty_clone(&ct->resources.at[i])};
        PUSH(&settled, entry);
    }
    for (uint32_t i = 0; i < c->mutations.count; i++) {
        struct types_ty reply = types_ty_clone(&ct->mutations.at[i]);
        struct types_ty mutation = {.kind = TYPES_TY_OPTION, .option = BOX(reply)};
        struct slice_ref_types_ty_triple entry = {
            c->mutations.at[i].name, {.kind = REF_MUTATION, .mutation = i}, mutation};
        PUSH(&settled, entry);
    }

    // One scope for every initializer, its second frame grown as each state
    // settles: copying the names for each state is quadratic in a large root.
    struct types_scope base = types_scope_default();
    base.paginated = pages_indices(c);
    base.send_keys = ct->send_keys;
    types_scope_push(&base, settled);
    types_scope_push(&base, names);

    // The first pass can settle independent siblings while a derive is unresolved.
    struct type_error_option first_error = {};
    for (uint32_t i = 0; i < c->states.count; i++) {
        const struct ast_binding *state = &c->states.at[i];
        struct inline_owner owner =
            i < list.count ? list.at[i] : (struct inline_owner){.kind = INLINE_OWNER_ROOT};
        bool regioned = false;
        struct frame_frame_shared_list regions = {};
        switch (owner.kind) {
        case INLINE_OWNER_ROOT:
            break;
        case INLINE_OWNER_INSTANCE:
            regioned = true;
            break;
        case INLINE_OWNER_ARM: {
            struct types_scope *owner_scope =
                u32_u8_pair_types_scope_map_get(scopes, (struct u32_u8_pair){owner.arm.tag, owner.arm.arm});
            if (owner_scope) {
                regioned = true;
                EACH (frame, owner_scope->frames)
                    if ((*frame)->region)
                        PUSH(&regions, *frame);
            } else if (complete) {
                // The view check diagnoses a skipped region.
                return sink_err(TEXT("type-row-slot"),
                                format("child state `{}` has no owning region", state->name), state->span,
                                error);
            }
            break;
        }
        }
        if (regioned) {
            struct types_scope scope = types_scope_clone(&base);
            EXTEND(&scope.frames, regions);
            struct type_error_option initializer = component_initializer_scope(c, i, &scope, &types->shapes);
            struct types_ty ty = {};
            struct type_error failure = {};
            bool typed = false;
            if (initializer.some)
                failure = initializer.value;
            else
                typed = component_state_type(state, &scope, &types->shapes, &ty, &failure);
            if (typed)
                ct->slots.at[i] = ty;
            else if (!first_error.some)
                first_error = (struct type_error_option){true, failure};
        }
        struct slice_ref_types_ty_triple slot = {
            state->name, {.kind = REF_SLOT, .slot = i}, types_ty_clone(&ct->slots.at[i])};
        types_scope_push_name_at(&base, 1, slot);
    }
    if (first_error.some) {
        *error = first_error.value;
        return false;
    }
    return true;
}

// checks.rs:473-566
bool checks_collect_owner_scopes(struct ast_node_list nodes, const struct types_scope *scope,
                                 const struct types_shapes *shapes,
                                 struct u32_u8_pair_types_scope_map *scopes) {
    bool complete = true;
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            complete &= checks_collect_owner_scopes(node->element.children, scope, shapes, scopes);
            break;
        case AST_NODE_USE:
            complete &= checks_collect_owner_scopes(node->use.children, scope, shapes, scopes);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        case AST_NODE_WHEN:
            u32_u8_pair_types_scope_map_put(scopes, (struct u32_u8_pair){node->when.tag, 0},
                                            types_scope_clone(scope));
            u32_u8_pair_types_scope_map_put(scopes, (struct u32_u8_pair){node->when.tag, 1},
                                            types_scope_clone(scope));
            complete &= checks_collect_owner_scopes(node->when.then, scope, shapes, scopes);
            complete &= checks_collect_owner_scopes(node->when.otherwise, scope, shapes, scopes);
            break;
        case AST_NODE_EACH:
            complete &= match_arms_collect_owner_each(node->each.tag, node->each.var, node->each.index,
                                                      &node->each.list, node->each.body, scope, shapes,
                                                      scopes, checks_collect_owner_scopes_in, nullptr);
            break;
        case AST_NODE_MATCH: {
            struct types_scope_types_scope_pair_option arms = match_arms_prepare_owner_match(
                node->match.tag, &node->match.subject, node->match.some.first, scope, shapes, scopes);
            if (!arms.some) {
                complete = false;
                continue;
            }
            complete &=
                checks_collect_owner_scopes(node->match.some.second, &arms.value.first, shapes, scopes);
            complete &= checks_collect_owner_scopes(node->match.none, &arms.value.second, shapes, scopes);
            break;
        }
        case AST_NODE_MATCH_ARMS:
            complete &= match_arms_collect_owner_match_arms(
                node->match_arms.tag, &node->match_arms.subject, node->match_arms.outcome,
                node->match_arms.arms, scope, shapes, scopes, checks_collect_owner_scopes_in, nullptr);
            break;
        case AST_NODE_LET: {
            struct types_ty ty = {};
            struct slice_syntax_span_pair refusal = {};
            if (!types_scope_probe(scope, &node->let.value, shapes, &ty, &refusal))
                ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
            struct types_scope inner = types_scope_clone(scope);
            struct slice_ref_types_ty_triple binding = {node->let.name, {.kind = REF_LOCAL, .local = 0}, ty};
            types_scope_push(&inner, LIST_OF(struct slice_ref_types_ty_triple_list, binding));
            complete &= checks_collect_owner_scopes(node->let.body, &inner, shapes, scopes);
            break;
        }
        case AST_NODE_WITH_STYLE:
            complete &= checks_collect_owner_scopes(node->with_style.body, scope, shapes, scopes);
            break;
        case AST_NODE_SECTION:
            complete &= checks_collect_owner_scopes(node->section.body, scope, shapes, scopes);
            break;
        }
    }
    return complete;
}

// checks.rs:568-848
// A host command's name and arguments (`name(args)` in an action body).
bool checks_check_command(struct slice name, struct expr_list args, const struct types_scope *scope,
                          const struct types_shapes *shapes, struct slice component, struct syntax_span span,
                          struct type_error *error) {
    if (!slice_list_has(HOST_COMMANDS, name)) {
        // A name some component declares as an action is told where it is
        // (LLP 1089 D10): this component's own and its action props and
        // injects are calls, which never reach here.
        const struct slice *owner = slice_slice_map_get(shapes->actions, name);
        struct slice message;
        if (owner && !slice_equal(*owner, component))
            message = format("`{}` is an action of `{}`, not in `{}`'s scope; pass it as an `action` prop or "
                             "`provide` it",
                             name, *owner, component);
        else if (!owner && slice_in(name, "setAppBadge", "clearAppBadge"))
            message = format("`{}` is an operation of a package; add `use {} from \"@exact/notifications\"`",
                             name, name);
        else if (!owner && slice_in(name, "showNotification", "closeNotification"))
            message =
                format("`{}` is not a built-in host command; Exact's `@exact/notifications` package provides "
                       "`scheduleLocal`, `subscribePush`, and `unsubscribePush` "
                       "(`modules/registry/declarations/notifications.json`)",
                       name);
        else
            message = format(
                "`{}` is not a host command; the hosts answer {}; add a module's operation to its `use` "
                "line",
                name, slice_join(HOST_COMMANDS, TEXT(", ")));
        return sink_err_dependent(slice_is(name, "?"), TEXT("type-unknown-command"), message, span, error);
    }
    if (frame_commands_is(name))
        return frame_commands_command_args(name, args, scope, shapes, span, error);
    if (slice_is(name, "copyText") && args.count != 1)
        return sink_err(TEXT("type-arity"), TEXT("`copyText(value)` takes one argument"), span, error);
    if (slice_is(name, "motion")) {
        bool fits = false;
        if (args.count == 1 && args.at[0].kind == EXPR_NAMED_ARG) {
            const struct expr *value = args.at[0].named_arg.value;
            fits = slice_is(args.at[0].named_arg.name, "transition") && value->kind == EXPR_STR
                   && slice_is(value->str.text, "none");
        } else if (args.count == 2 && args.at[0].kind != EXPR_NAMED_ARG && args.at[1].kind == EXPR_NAMED_ARG
                   && slice_is(args.at[1].named_arg.name, "then")) {
            TRY(commands_then_option(TEXT("type-motion"), args.at[1].named_arg.value,
                                     args.at[1].named_arg.span, scope, shapes, error));
            struct types_ty id = {};
            TRY(inference_infer(&args.at[0], scope, shapes, &id, error));
            fits = types_ty_is_string(&id);
        }
        if (fits)
            return true;
        return sink_err(
            TEXT("type-motion"),
            TEXT("`motion` has two forms: `motion(transition=\"none\")` shows the changes of this action "
                 "at once, and `motion(\"card\", then=advance)` runs `action advance` when the element "
                 "with that `id` has finished the motion that this action starts"),
            span, error);
    }
    if (slice_is(name, "relaunch") && args.count != 0)
        return sink_err(TEXT("type-relaunch"), TEXT("`relaunch()` takes no arguments"), span, error);
    if (slice_is(name, "preventDefault") && args.count != 0)
        return sink_err(
            TEXT("type-prevent-default"),
            TEXT("`preventDefault()` takes no arguments: it prevents the default action of the event that "
                 "ran this action (a key's, a wheel's scroll, a `beforeunload`'s close)"),
            span, error);
    if (slice_in(name, "showPopover", "hidePopover", "togglePopover"))
        return selection_popover_args(name, args, scope, shapes, span, error);
    if (slice_is(name, "exitFullscreen") && args.count != 0)
        return sink_err(TEXT("type-exit-fullscreen"),
                        TEXT("`exitFullscreen()` takes no arguments: the page or window leaves full screen"),
                        span, error);
    // @ref LLP 1069.010 — one opacity, 0 (unseen) to 1 (opaque).
    if (slice_is(name, "setWindowOpacity")) {
        bool fits = false;
        if (args.count == 1 && args.at[0].kind == EXPR_NUMBER) {
            double opacity = args.at[0].number.value;
            fits = opacity >= 0.0 && opacity <= 1.0;
        } else if (args.count == 1 && args.at[0].kind == EXPR_UNARY && args.at[0].unary.op == UN_OP_NEG) {
            const struct expr *inner = args.at[0].unary.operand;
            fits = inner->kind == EXPR_NUMBER && inner->number.value == 0.0;
        } else if (args.count == 1) {
            struct types_ty opacity = {};
            TRY(inference_infer(&args.at[0], scope, shapes, &opacity, error));
            fits = opacity.kind == TYPES_TY_NUMBER;
        }
        if (fits)
            return true;
        return sink_err(
            TEXT("type-window-opacity"),
            TEXT("`setWindowOpacity(opacity)` takes the window's opacity as a number from 0 (unseen) to 1 "
                 "(opaque)"),
            span, error);
    }
    if (slice_is(name, "openWindow"))
        return routes_check_open_window(args, scope, shapes, span, error);
    if (slice_in(name, "showPane", "hidePane")) {
        if (args.count != 1)
            return sink_err(
                TEXT("type-argument"),
                format("{} takes the literal name of a declared split, as in {}(\"home\")", name, name), span,
                error);
        return calls_split_name(&args.at[0], name, shapes, error);
    }
    if (slice_is(name, "hideWindow") && args.count != 0)
        return sink_err(
            TEXT("type-hide-window"),
            TEXT("`hideWindow()` takes no arguments: the session's window is put away and the app keeps "
                 "running, as when the person closes it under `keepRunning`; bare `focus()` shows it "
                 "again"),
            span, error);
    if (slice_is(name, "close") && args.count > 1)
        return sink_err(
            TEXT("type-close"),
            TEXT("`close()` closes the window this session shows, without asking its `beforeunload` "
                 "again; `close(id)` closes the dialog with that `id`, or on iOS the search of a header "
                 "whose field has it; nothing else"),
            span, error);
    if (slice_is(name, "stopPropagation") && args.count != 0)
        return sink_err(
            TEXT("type-stop-propagation"),
            TEXT("`stopPropagation()` takes no arguments: it stops the event that ran this action (a key, "
                 "focus, the pointer's down or up, a wheel) at this handler, so no ancestor's handler "
                 "hears it"),
            span, error);
    if (slice_is(name, "share"))
        return commands_share_args(args, scope, shapes, span, error);
    if (slice_is(name, "saveFile"))
        return commands_save_file_args(args, scope, shapes, span, error);
    if (slice_is(name, "requestPermission"))
        return permission_args(args, scope, shapes, span, error);
    if (slice_is(name, "openURL"))
        return open_url_args(args, scope, shapes, span, error);
    if (slice_starts(name, TEXT("show")) && slice_ends(name, TEXT("Picker")) && !slice_is(name, "showPicker"))
        return commands_picker_args(name, args, scope, shapes, span, error);
    if (slice_is(name, "scrollIntoView"))
        return commands_into_view_args(args, scope, shapes, span, error);
    // `Element.scrollBy(x, y)` by the element's `id`: pixels, as the web's
    // (in a terminal a row is 16, a column 8). Without an `id` it is `window.scrollBy(x, y)`.
    if (slice_is(name, "scrollBy")) {
        bool ok = false;
        if (args.count == 2) {
            struct types_ty x = {};
            TRY(inference_infer(&args.at[0], scope, shapes, &x, error));
            if (x.kind == TYPES_TY_NUMBER) {
                struct types_ty y = {};
                TRY(inference_infer(&args.at[1], scope, shapes, &y, error));
                ok = y.kind == TYPES_TY_NUMBER;
            }
        } else if (args.count == 3) {
            struct types_ty id = {};
            TRY(inference_infer(&args.at[0], scope, shapes, &id, error));
            if (types_ty_is_string(&id)) {
                struct types_ty x = {};
                TRY(inference_infer(&args.at[1], scope, shapes, &x, error));
                if (x.kind == TYPES_TY_NUMBER) {
                    struct types_ty y = {};
                    TRY(inference_infer(&args.at[2], scope, shapes, &y, error));
                    ok = y.kind == TYPES_TY_NUMBER;
                }
            }
        }
        if (!ok)
            return sink_err(
                TEXT("type-scroll-by"),
                TEXT("`scrollBy(\"element-id\", x, y)`, or `scrollBy(x, y)` for the page, pixels to move "
                     "by: an `id` string if a box scrolls, and two numbers"),
                span, error);
        return true;
    }
    if (slice_in(name, "fastSeek", "load", "requestFullscreen", "requestPictureInPicture",
                 "exitPictureInPicture"))
        return media_command_args(name, args, scope, shapes, span, error);
    if (slice_is(name, "removeAllRanges") && args.count != 0)
        return sink_err(TEXT("type-remove-all-ranges"), TEXT("`removeAllRanges()` takes no arguments"), span,
                        error);
    if (slice_is(name, "setSelectionRange"))
        return selection_range_args(args, scope, shapes, span, error);
    if (slice_is(name, "setRangeText"))
        return selection_range_text_args(args, scope, shapes, span, error);
    if (slice_is(name, "setRootFontSize"))
        return commands_root_font_size_args(args, scope, shapes, span, error);
    if (slice_is(name, "setLocale"))
        return strings_set_locale_args(args, scope, shapes, span, error);
    // @ref LLP 1021 §5.3.1 — one factor, CSS px per device-independent
    // pixel: 1 is Actual Size.
    if (slice_is(name, "setPageZoom")) {
        bool fits = false;
        if (args.count == 1 && args.at[0].kind == EXPR_NUMBER) {
            fits = args.at[0].number.value > 0.0;
        } else if (args.count == 1) {
            struct types_ty factor = {};
            TRY(inference_infer(&args.at[0], scope, shapes, &factor, error));
            fits = factor.kind == TYPES_TY_NUMBER;
        }
        if (fits)
            return true;
        return sink_err(
            TEXT("type-page-zoom"),
            TEXT("`setPageZoom(factor)` takes the page zoom as a number above 0: `setPageZoom(1.25)` is "
                 "125%, `setPageZoom(1)` Actual Size"),
            span, error);
    }
    // @ref LLP 1121 D5 — an axis and its value; lowering checks literal
    // ones against the design's axes.
    if (slice_is(name, "setMode")) {
        if (args.count != 2)
            return sink_err(
                TEXT("type-set-mode"),
                TEXT("`setMode(axis, value)` takes an axis of the app's design and one of its values: "
                     "`setMode(\"dark-style\", \"dim\")`"),
                span, error);
        for (uint32_t i = 0; i < 2; i++) {
            const struct expr *a = &args.at[i];
            struct types_ty ty = {};
            TRY(inference_infer(a, scope, shapes, &ty, error));
            if (!types_ty_is_string(&ty))
                return sink_err(
                    TEXT("type-set-mode"),
                    TEXT("`setMode(axis, value)` takes two strings: `setMode(\"dark-style\", \"dim\")`"),
                    expr_span(a), error);
        }
        return true;
    }
    if (slice_in(name, "playSound", "playSounds", "stopSounds", "setSounds", "haptic"))
        return sounds_args(name, args, scope, shapes, span, error);
    if (slice_in(name, "requestMIDIAccess", "sendMIDI"))
        return midi_args(name, args, scope, shapes, span, error);
    if (slice_starts(name, TEXT("observe")))
        return observe_args(name, args, scope, shapes, span, error);
    if (slice_is(name, "postMessage")) {
        // The web's argument order, `postMessage(message, target)`: the target
        // is a surface name or the id of an iframe.
        struct slice usage = TEXT("`postMessage(text, \"world\")`");
        if (args.count != 2)
            return sink_err(TEXT("type-post-message"),
                            format("{}: the message, then a canvas surface name or iframe id", usage), span,
                            error);
        const struct expr *text = &args.at[0];
        const struct expr *surface = &args.at[1];
        struct types_ty ty = {};
        TRY(inference_infer(text, scope, shapes, &ty, error));
        if (!types_ty_is_string(&ty))
            return sink_err(TEXT("type-post-message"), format("the message is a string: {}", usage),
                            expr_span(text), error);
        TRY(inference_infer(surface, scope, shapes, &ty, error));
        if (!types_ty_is_string(&ty))
            return sink_err(TEXT("type-post-message"),
                            format("the target is a string naming a canvas surface or iframe id: {}", usage),
                            expr_span(surface), error);
        return true;
    }
    struct types_ty ignored = {};
    EACH (arg, args)
        TRY(inference_infer(arg, scope, shapes, &ignored, error));
    return true;
}
