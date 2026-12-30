// contract/types/src/payload.rs
#include "types.h"

static bool payload_control_is(struct slice_option control, const char *name) {
    return control.some && slice_is(control.value, name);
}

static struct slice_slice_slice_triple_list payload_one(struct slice name, struct slice ty,
                                                        struct slice said) {
    struct slice_slice_slice_triple_list out = {};
    PUSH(&out, {name, ty, said});
    return out;
}

static struct slice_slice_slice_triple_list payload_numbers(struct slice_list names) {
    struct slice_slice_slice_triple_list out = {};
    EACH (name, names)
        PUSH(&out, {*name, TEXT("number"), TEXT("")});
    return out;
}

// payload.rs:284-344
struct slice_slice_slice_triple_list payload(struct slice event, struct slice_option control) {
    bool input = slice_in(event, "change", "input");
    if (input && payload_control_is(control, "checkbox"))
        return payload_one(TEXT("checked"), TEXT("bool"), TEXT("the checkbox's new `checked`"));
    if (input && payload_control_is(control, "radio"))
        return payload_one(TEXT("value"), TEXT("string"), TEXT("the radio's `value`"));
    if (input && payload_control_is(control, "range"))
        return payload_one(TEXT("value"), TEXT("number"), TEXT("the range's new `value`"));
    if (input && payload_control_is(control, "file"))
        return payload_one(TEXT("files"), TEXT("Picked[]"), TEXT("the picked `files`"));
    if (input && payload_control_is(control, "select"))
        return payload_one(TEXT("value"), TEXT("string"), TEXT("the select's new `value`"));
    if (slice_is(event, "change") && payload_control_is(control, "select multiple"))
        return payload_one(TEXT("values"), TEXT("string[]"), TEXT("the chosen options' values"));
    if (slice_is(event, "compositionstart"))
        return payload_one(TEXT("value"), TEXT("string"), TEXT("the field’s value before the composition"));
    if (slice_is(event, "compositionend"))
        return payload_one(TEXT("value"), TEXT("string"), TEXT("the field’s settled value"));
    if (input)
        return payload_one(TEXT("value"), TEXT("string"), TEXT("the field's new `value`"));
    if (slice_in(event, "keydown", "key", "keycapture", "keyup"))
        return payload_one(TEXT("key"), TEXT("string"), TEXT("the key's name, `key`"));
    if (slice_is(event, "message") && payload_control_is(control, "iframe origins"))
        return (struct slice_slice_slice_triple_list){};
    if (slice_is(event, "message"))
        return payload_one(TEXT("data"), TEXT("string"), TEXT("the message's `data`"));
    if (slice_is(event, "error"))
        return payload_one(TEXT("message"), TEXT("string"), TEXT("the error's `message`"));
    if (slice_is(event, "pictureinpictureerror"))
        return payload_one(TEXT("message"), TEXT("string"),
                           TEXT("why the platform's window did not open or ended"));
    if (slice_is(event, "hover"))
        return payload_one(TEXT("hovered"), TEXT("bool"), TEXT("whether the pointer is over, `hovered`"));
    if (slice_is(event, "accessibilityfocuschange"))
        return payload_one(TEXT("within"), TEXT("bool"),
                           TEXT("whether VoiceOver is on the element or inside it, `within`"));
    if (slice_is(event, "timeupdate"))
        return payload_one(TEXT("currentTime"), TEXT("number"), TEXT("the media's `currentTime`"));
    if (slice_is(event, "durationchange"))
        return payload_one(TEXT("duration"), TEXT("number"), TEXT("the media's `duration`"));
    if (slice_is(event, "select") && payload_control_is(control, "field"))
        return payload_one(TEXT("event"), TEXT("InputEvent"), TEXT("the field's `InputEvent`"));
    if (slice_is(event, "fullscreenchange"))
        return payload_one(TEXT("fullscreen"), TEXT("bool"), TEXT("whether the element is now full screen"));
    if (slice_is(event, "select"))
        return payload_one(TEXT("selection"), TEXT("MarkdownSelection"), TEXT("the editor's `selection`"));
    if (slice_is(event, "navigate") && control.some && slice_in(control.value, "iframe", "iframe origins"))
        return (struct slice_slice_slice_triple_list){};
    if (slice_is(event, "navigate"))
        return payload_one(TEXT("location"), TEXT("string"), TEXT("the location"));
    if (slice_is(event, "scroll"))
        return payload_numbers(TEXTS(TEXT("scrollLeft"), TEXT("scrollTop")));
    if (slice_is(event, "resize"))
        return payload_numbers(TEXTS(TEXT("width"), TEXT("height")));
    if (slice_is(event, "pan"))
        return payload_numbers(TEXTS(TEXT("dx"), TEXT("dy")));
    if (slice_is(event, "panrelease"))
        return payload_numbers(TEXTS(TEXT("vx"), TEXT("vy")));
    if (slice_is(event, "detentrelease"))
        return payload_numbers(TEXTS(TEXT("target"), TEXT("velocity")));
    if (slice_is(event, "heightrelease"))
        return payload_numbers(TEXTS(TEXT("height"), TEXT("velocity")));
    if (slice_is(event, "transformgeometry"))
        return payload_numbers(TEXTS(TEXT("bw"), TEXT("bh"), TEXT("pw"), TEXT("ph")));
    if (slice_is(event, "transformrelease"))
        return payload_numbers(
            TEXTS(TEXT("x"), TEXT("y"), TEXT("scale"), TEXT("vx"), TEXT("vy"), TEXT("vscale")));
    if (slice_is(event, "reorderdrop")) {
        struct slice_slice_slice_triple_list out = {};
        PUSH(&out, {TEXT("item"), TEXT("string"), TEXT("")});
        PUSH(&out, {TEXT("before"), TEXT("option<string>"), TEXT("")});
        return out;
    }
    return (struct slice_slice_slice_triple_list){};
}

// payload.rs:350-355
struct slice_slice_pair_list payload_handler_parameters(struct slice event, struct slice_option control) {
    struct slice_slice_slice_triple_list all = payload(event, control);
    struct slice_slice_pair_list out = {};
    EACH (p, all)
        PUSH(&out, {p->first, p->second});
    return out;
}

// payload.rs:358-367
struct slice_option payload_written(const struct expr *e) {
    switch (e->kind) {
    case EXPR_IDENT: {
        struct slice name = e->ident.name;
        uint32_t end = 0;
        while (end < name.length && name.at[end] != '#' && name.at[end] != '@')
            end++;
        return (struct slice_option){true, slice_to(name, end)};
    }
    case EXPR_MEMBER: {
        struct slice_option base = payload_written(e->member.base);
        if (!base.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("{}.{}", base.value, e->member.field)};
    }
    case EXPR_NUMBER:
        return (struct slice_option){true, format("{}", e->number.value)};
    case EXPR_STR:
        return (struct slice_option){true, format("{:?}", e->str.text)};
    case EXPR_BOOL:
        return (struct slice_option){true, format("{}", e->bool_.value)};
    default:
        return (struct slice_option){};
    }
}

// The name an unnamed argument declares: its last dotted part, when that starts with a letter.
static struct slice payload_guessed_name(const struct expr *arg, uint32_t index) {
    struct slice_option written = payload_written(arg);
    if (written.some) {
        uint32_t dot = slice_rfind(written.value, TEXT("."));
        struct slice last = dot == NONE ? written.value : slice_from(written.value, dot + 1);
        uint32_t first = slice_first(last);
        if (first != NONE && is_alphabetic(first))
            return last;
    }
    return format("arg{}", index + 1);
}

// The declaration of an action with the parameters `declared`, which a prop's callback writes
// without names.
static struct slice payload_declare(struct slice name, bool callback, struct slice_list declared) {
    if (callback) {
        struct slice_list types = {};
        EACH (d, declared) {
            struct slice before = {}, after = {};
            if (slice_split_once(*d, TEXT(": "), &before, &after))
                PUSH(&types, after);
        }
        return format("`{}: action({})`", name, slice_join(types, TEXT(", ")));
    }
    if (!declared.count)
        return format("`action {}`", name);
    return format("`action {}({})`", name, slice_join(declared, TEXT(", ")));
}

// payload.rs:373-479
struct slice payload_handler_arity_message(struct slice event, struct slice_option control, struct slice name,
                                           struct expr_list args, struct slice_types_ty_pair_list params,
                                           struct types_ty_option_list arg_types) {
    uint32_t captures = 0;
    while (captures < params.count && slice_starts(params.at[captures].first, TYPES_CALLS_CAPTURE))
        captures++;
    params = SUBLIST(params, captures, params.count);
    args = SUBLIST(args, captures < args.count ? captures : args.count, args.count);
    arg_types = SUBLIST(arg_types, captures < arg_types.count ? captures : arg_types.count, arg_types.count);
    bool callback = slice_starts(name, NOOP);
    name = calls_shown(name);

    struct slice_list quoted = {};
    struct slice_list written_args = {};
    bool all_written = true;
    EACH (arg, args) {
        struct slice_option written = payload_written(arg);
        if (written.some)
            PUSH(&written_args, written.value);
        else
            all_written = false;
        struct slice quote = written.some ? format("`{}`", written.value) : TEXT("…");
        PUSH(&quoted, quote);
    }
    struct slice site;
    if (!all_written)
        site = format("`{}={}(…)`", event, name);
    else if (args.count)
        site = format("`{}={}({})`", event, name, slice_join(written_args, TEXT(", ")));
    else
        site = format("`{}={}`", event, name);

    struct slice_slice_slice_triple_list appended = payload(event, control);
    struct slice_option then = {};
    if (appended.count == 1)
        then = (struct slice_option){true, format("{} ({})", appended.at[0].third, appended.at[0].second)};
    else if (appended.count) {
        struct slice_list parts = {};
        EACH (p, appended)
            PUSH(&parts, format("`{}` ({})", p->first, p->second));
        then = (struct slice_option){true, slice_join(parts, TEXT(", "))};
    }

    struct slice typed = syntax_typed_event(event, control);
    struct slice_option record = selection_event_record(typed);

    struct slice calls;
    if (!quoted.count && !then.some)
        calls = format("{} calls `{}` with nothing", site, name);
    else if (!quoted.count)
        calls = format("{} calls `{}` with {}", site, name, then.value);
    else if (!then.some)
        calls = format("{} calls `{}` with {} and nothing more", site, name, slice_join(quoted, TEXT(", ")));
    else
        calls = format("{} calls `{}` with {} and then {}", site, name, slice_join(quoted, TEXT(", ")),
                       then.value);

    struct slice_list declared = {};
    for (uint32_t i = 0; i < args.count; i++) {
        const struct slice_types_ty_pair *param = i < params.count ? &params.at[i] : nullptr;
        struct slice pname = param ? param->first : payload_guessed_name(&args.at[i], i);
        const struct types_ty *ty = nullptr;
        if (param && types_ty_is_complete(&param->second))
            ty = &param->second;
        else if (i < arg_types.count && arg_types.at[i].some && types_ty_is_complete(&arg_types.at[i].value))
            ty = &arg_types.at[i].value;
        PUSH(&declared, format("{}: {}", pname, ty ? types_ty_text(ty) : TEXT("<type>")));
    }
    EACH (p, appended)
        PUSH(&declared, format("{}: {}", p->first, p->second));

    struct slice declaration = payload_declare(name, callback, declared);
    if (record.some) {
        PUSH(&declared, format("event: {}", record.value));
        declaration = format("{}, or {} for its `{}`", declaration, payload_declare(name, callback, declared),
                             record.value);
        if (selection_event_hands(typed, TEXT_RANGE)) {
            (void)POP(&declared);
            PUSH(&declared, TEXT("range: TextRange"));
            declaration = format("{}, or {} for the selected range", declaration,
                                 payload_declare(name, callback, declared));
        }
    }
    if (slice_is(typed, "navigate"))
        return format(
            "`navigate={}` passes no arguments of its own, then the location (string) when the action "
            "takes one; declare {} or {}",
            name, payload_declare(name, callback, (struct slice_list){}),
            payload_declare(name, callback, TEXTS(TEXT("location: string"))));
    return format("{}; declare {}", calls, declaration);
}

// payload.rs:482-516
struct slice payload_type_message(struct slice event, struct slice_option control,
                                  const struct ast_action *action, size_t param,
                                  struct types_ty_ref_types_ty_ref_pair arg4) {
    struct slice name = calls_shown(action->name);
    struct slice ty = types_ty_text(arg4.first);
    struct slice declared = types_ty_text(arg4.second);
    if (component_is_bind_setter(action->name))
        return format(
            "`{}=` passes a `{}`, but the setter that `bind=` supplies takes a `{}`. Bind this state "
            "only to controls and components of its own type",
            event, ty, declared);
    if (!ast_action_is_authored(action))
        return format("`{}=` passes a `{}` to `{}`, which declares a `{}` there. Correct the type of `{}`",
                      event, ty, name, declared, name);
    struct slice param_name = action->params.at[param].name;
    struct slice keep;
    if (arg4.first->kind == TYPES_TY_STRING && arg4.second->kind == TYPES_TY_NUMBER)
        keep = format(", and read the number with `match parseNumber({})`", param_name);
    else if (arg4.first->kind == TYPES_TY_STRING && arg4.second->kind == TYPES_TY_BOOL
             && payload_control_is(control, "radio"))
        keep = format(
            " (it is the radio's `value`): a radio's `change` runs only when it becomes checked, so it "
            "needs no `if {}`",
            param_name);
    else if (arg4.first->kind == TYPES_TY_BOOL)
        keep =
            format(": whether the control is now on, so `if {}` keeps a guard on a deselection", param_name);
    else
        keep = TEXT("");
    return format(
        "declare `{}: {}` in `{}`{}: `{}=` passes its captured arguments, then its payload, a `{}`, "
        "which lands on `{}`, declared `{}`",
        param_name, ty, name, keep, event, ty, param_name, declared);
}
