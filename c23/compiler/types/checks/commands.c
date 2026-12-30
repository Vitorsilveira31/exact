// contract/types/src/checks/commands.rs
#include "../types.h"

static bool commands_into_view_options(struct expr_list args, const struct types_scope *scope,
                                       const struct types_shapes *shapes, struct slice usage,
                                       struct type_error *error);

// The arguments that are not named.
static uint32_t commands_positional_count(struct expr_list args) {
    uint32_t count = 0;
    EACH (arg, args)
        count += arg->kind != EXPR_NAMED_ARG;
    return count;
}

// The named arguments called `name`.
static uint32_t commands_named_count(struct expr_list args, struct slice name) {
    uint32_t count = 0;
    EACH (arg, args)
        count += arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, name);
    return count;
}

// `medium`, or a percentage that follows the host's size (LLP 1121 D6).
static bool commands_font_size(struct slice s) {
    return slice_is(s, "medium") || num_css_percent(s).some;
}

// commands.rs:10-58
bool commands_picker_args(struct slice name, struct expr_list args, const struct types_scope *scope,
                          const struct types_shapes *shapes, struct syntax_span span,
                          struct type_error *error) {
    struct slice usage = TEXT("showDirectoryPicker(id)");
    bool second = false, second_is_name = false;
    struct types_ty second_ty = {.kind = TYPES_TY_BOOL};
    if (slice_is(name, "showOpenFilePicker")) {
        usage = TEXT("showOpenFilePicker(id) or showOpenFilePicker(id, multiple)");
        second = true;
    } else if (slice_is(name, "showSaveFilePicker")) {
        usage = TEXT("showSaveFilePicker(id, suggestedName)");
        second = true;
        second_is_name = true;
        second_ty = (struct types_ty){.kind = TYPES_TY_STRING};
    }
    struct slice message = format("`{}` takes `{}`", name, usage);
    uint32_t most = second ? 2 : 1;
    uint32_t least = second_is_name ? 2 : 1;
    if (args.count < least || args.count > most || commands_positional_count(args) != args.count)
        return sink_err(TEXT("type-file-picker-argument"), message, span, error);
    for (uint32_t i = 0; i < args.count; i++) {
        struct types_ty want = {.kind = TYPES_TY_STRING};
        if (i > 0 && second)
            want = second_ty;
        struct types_ty t;
        TRY(inference_infer(&args.at[i], scope, shapes, &t, error));
        if (!types_ty_unify(&want, &t).some)
            return sink_err(TEXT("type-file-picker-argument"), message, expr_span(&args.at[i]), error);
    }
    return true;
}

// commands.rs:65-108
bool commands_save_file_args(struct expr_list args, const struct types_scope *scope,
                             const struct types_shapes *shapes, struct syntax_span span,
                             struct type_error *error) {
    uint32_t positional = commands_positional_count(args);
    bool file = args.count == 3 && positional == 3;
    bool text = args.count == 3 && positional == 1 && commands_named_count(args, TEXT("text")) == 1
                && commands_named_count(args, TEXT("suggestedName")) == 1
                && args.at[0].kind != EXPR_NAMED_ARG;
    if (!file && !text)
        return sink_err(
            TEXT("type-save-file-argument"),
            TEXT("`saveFile` takes three strings, `saveFile(\"export-file\", \"app:/data/export.json\", "
                 "\"export.json\")`, or the text to save, "
                 "`saveFile(\"export-file\", text=body, suggestedName=\"note.md\")`"),
            span, error);
    const struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    EACH (arg, args) {
        const struct expr *value = arg->kind == EXPR_NAMED_ARG ? arg->named_arg.value : arg;
        struct types_ty t;
        TRY(inference_infer(value, scope, shapes, &t, error));
        if (!types_ty_unify(&string_ty, &t).some)
            return sink_err(TEXT("type-save-file-argument"),
                            format("`saveFile`'s arguments are strings, not `{}`", types_ty_text(&t)),
                            expr_span(value), error);
    }
    return true;
}

// commands.rs:117-177
bool commands_share_args(struct expr_list args, const struct types_scope *scope,
                         const struct types_shapes *shapes, struct syntax_span span,
                         struct type_error *error) {
    const struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    struct slice_set seen = {};
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-share-argument"),
                            TEXT("`share` takes named arguments: `share(title=…, text=…, url=…)`"),
                            expr_span(arg), error);
        struct slice name = arg->named_arg.name;
        struct expr *value = arg->named_arg.value;
        struct syntax_span at = arg->named_arg.span;
        if (!slice_in(name, "title", "text", "html", "url", "files"))
            return sink_err(
                TEXT("type-share-argument"),
                format("`share` has no argument `{}`; it takes title=, text=, html=, url= and files=", name),
                at, error);
        if (!slice_set_add(&seen, name))
            return sink_err(TEXT("type-share-argument"), format("`{}=` is given twice", name), at, error);
        struct types_ty t;
        TRY(inference_infer(value, scope, shapes, &t, error));
        if (slice_is(name, "files")) {
            TRY(commands_share_files(value, &t, error));
            continue;
        }
        if (!types_ty_unify(&string_ty, &t).some)
            return sink_err(TEXT("type-share-argument"),
                            format("`{}=` is a string, not `{}`", name, types_ty_text(&t)), expr_span(value),
                            error);
    }
    if (slice_set_has(seen, TEXT("html")) && !slice_set_has(seen, TEXT("text")))
        return sink_err(TEXT("type-share-argument"),
                        TEXT("`html=` needs `text=` beside it, for a receiver of plain text"), span, error);
    if (!slice_set_has(seen, TEXT("text")) && !slice_set_has(seen, TEXT("url"))
        && !slice_set_has(seen, TEXT("files")))
        return sink_err(TEXT("type-share-argument"), TEXT("`share` needs `text=`, `url=` or `files=`"), span,
                        error);
    return true;
}

// commands.rs:181-199
bool commands_share_send(struct expr_list args, const struct types_scope *scope,
                         const struct types_shapes *shapes, const struct types_ty *result,
                         struct syntax_span span, struct types_ty_list *out, struct type_error *error) {
    TRY(commands_share_args(args, scope, shapes, span, error));
    const struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    if (!types_ty_equal(result, &string_ty))
        return sink_err(TEXT("type-share-outcome"),
                        TEXT("`share` answers `\"completed\"`, `\"cancelled\"` or `\"handoff\"`: "
                             "declare `mutation outcome as shape string`"),
                        span, error);
    const struct types_ty list_ty = {.kind = TYPES_TY_LIST, .list = BOX(string_ty)};
    const struct types_ty text = {.kind = TYPES_TY_OPTION, .option = BOX(string_ty)};
    const struct types_ty files = {.kind = TYPES_TY_OPTION, .option = BOX(list_ty)};
    *out = (struct types_ty_list){};
    PUSH(out, text);
    PUSH(out, text);
    PUSH(out, text);
    PUSH(out, files);
    PUSH(out, text);
    return true;
}

// commands.rs:203-232
bool commands_share_files(const struct expr *value, const struct types_ty *t, struct type_error *error) {
    const struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    const struct types_ty list_ty = {.kind = TYPES_TY_LIST, .list = BOX(string_ty)};
    if (!types_ty_unify(&list_ty, t).some)
        return sink_err(
            TEXT("type-share-argument"),
            format("`files=` is a list of strings, `app:/` paths and `\"#id\"` entries, not `{}`{}",
                   types_ty_text(t), ids_mismatch_hint(&list_ty, t)),
            expr_span(value), error);
    if (value->kind != EXPR_LIST)
        return true;
    if (!value->list.items.count)
        return sink_err(TEXT("type-share-argument"), TEXT("`files=[]` shares nothing"), value->list.span,
                        error);
    EACH (item, value->list.items) {
        if (item->kind != EXPR_STR)
            continue;
        struct slice rest = {};
        bool is_id = slice_strip_prefix(item->str.text, TEXT("#"), &rest);
        if ((is_id && !rest.length) || (!is_id && !slice_starts(item->str.text, TEXT("app:/"))))
            return sink_err(
                TEXT("type-share-argument"),
                format("`files=` takes `app:/` paths and an element's `\"#id\"`, not \"{}\"", item->str.text),
                item->str.span, error);
    }
    return true;
}

// commands.rs:244-296
bool commands_into_view_args(struct expr_list args, const struct types_scope *scope,
                             const struct types_shapes *shapes, struct syntax_span span,
                             struct type_error *error) {
    const struct slice usage = TEXT("`scrollIntoView(\"element-id\", block=\"start\", inline=\"nearest\", "
                                    "behavior=\"auto\", then=action)`, or a virtualized list's row by key: "
                                    "`scrollIntoView(\"list-id\", key, …, row=outerKey)`");
    uint32_t positional = commands_positional_count(args);
    if (positional != 1 && positional != 2)
        return sink_err(
            TEXT("type-scroll-into-view"),
            format("{}: an element's `id`, or a list's `id` and a row's key, then options by name", usage),
            span, error);
    const struct expr *list = nullptr, *key = nullptr;
    uint32_t seen_positional = 0;
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG)
            continue;
        if (seen_positional == 0)
            list = arg;
        else
            key = arg;
        seen_positional++;
    }
    struct types_ty t;
    if (!key) {
        TRY(inference_infer(list, scope, shapes, &t, error));
        // Any string names the element, as `focus` takes one.
        if (!types_ty_is_string(&t))
            return sink_err(TEXT("type-scroll-into-view"),
                            format("the element is named by its `id`, a string: {}", usage), expr_span(list),
                            error);
        EACH (arg, args) {
            if (arg->kind == EXPR_NAMED_ARG
                && (slice_is(arg->named_arg.name, "row") || slice_is(arg->named_arg.name, "offset")))
                return sink_err(TEXT("type-scroll-into-view"),
                                TEXT("`row=` and `offset=` go with a list's `id` and a row's key"),
                                arg->named_arg.span, error);
        }
        return commands_into_view_options(args, scope, shapes, usage, error);
    }
    TRY(inference_infer(list, scope, shapes, &t, error));
    if (!types_ty_is_string(&t))
        return sink_err(TEXT("type-scroll-into-view"),
                        format("the list is named by its `id`, a string: {}", usage), expr_span(list), error);
    TRY(inference_infer(key, scope, shapes, &t, error));
    return commands_into_view_options(args, scope, shapes, usage, error);
}

// commands.rs:299-320
bool commands_then_option(struct slice id, const struct expr *value, struct syntax_span at,
                          const struct types_scope *scope, const struct types_shapes *shapes,
                          struct type_error *error) {
    switch (value->kind) {
    case EXPR_IDENT:
        return true;
    case EXPR_CALL:
        EACH (arg, value->call.args) {
            struct types_ty ignored;
            TRY(inference_infer(arg, scope, shapes, &ignored, error));
        }
        return true;
    default:
        return sink_err(id,
                        TEXT("`then=` names an action, with the values to pass it: `then=finished(ticket)`"),
                        at, error);
    }
}

// commands.rs:323-382
// The web's `ScrollIntoViewOptions` by name, literal values, each once.
static bool commands_into_view_options(struct expr_list args, const struct types_scope *scope,
                                       const struct types_shapes *shapes, struct slice usage,
                                       struct type_error *error) {
    struct slice_set seen = {};
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        struct slice name = arg->named_arg.name;
        struct expr *value = arg->named_arg.value;
        struct syntax_span at = arg->named_arg.span;
        if (!slice_set_add(&seen, name))
            return sink_err(TEXT("type-scroll-into-view"), format("`{}` is given twice", name), at, error);
        if (slice_is(name, "offset")) {
            struct types_ty t;
            TRY(inference_infer(value, scope, shapes, &t, error));
            if (t.kind != TYPES_TY_NUMBER)
                return sink_err(TEXT("type-scroll-into-view"),
                                TEXT("`offset` is a number of CSS pixels into the row"), at, error);
            continue;
        }
        if (slice_is(name, "row")) {
            struct types_ty ignored;
            TRY(inference_infer(value, scope, shapes, &ignored, error));
            continue;
        }
        if (slice_is(name, "then")) {
            TRY(commands_then_option(TEXT("type-scroll-into-view"), value, at, scope, shapes, error));
            continue;
        }
        bool placement = slice_in(name, "block", "inline");
        if (!placement && !slice_is(name, "behavior"))
            return sink_err(TEXT("type-scroll-into-view"),
                            format("`scrollIntoView` has no option `{}`: {}", name, usage), at, error);
        bool allowed = value->kind == EXPR_STR
                       && (placement ? slice_in(value->str.text, "start", "center", "end", "nearest")
                                     : slice_in(value->str.text, "auto", "instant", "smooth"));
        if (!allowed)
            return sink_err(
                TEXT("type-scroll-into-view"),
                format("`{}` is one of {}", name,
                       placement ? TEXT("start, center, end, nearest") : TEXT("auto, instant, smooth")),
                at, error);
    }
    return true;
}

// commands.rs:387-411
bool commands_root_font_size_args(struct expr_list args, const struct types_scope *scope,
                                  const struct types_shapes *shapes, struct syntax_span span,
                                  struct type_error *error) {
    bool fits = false;
    if (args.count == 1 && args.at[0].kind == EXPR_STR) {
        fits = commands_font_size(args.at[0].str.text);
    } else if (args.count == 1 && args.at[0].kind == EXPR_NUMBER) {
        fits = args.at[0].number.value > 0.0;
    } else if (args.count == 1) {
        struct types_ty ty;
        TRY(inference_infer(&args.at[0], scope, shapes, &ty, error));
        if (ty.kind == TYPES_TY_ENUM) {
            fits = true;
            EACH (member, ty.enum_) {
                if (!commands_font_size(*member)) {
                    fits = false;
                    break;
                }
            }
        } else {
            fits = ty.kind == TYPES_TY_NUMBER || ty.kind == TYPES_TY_STRING;
        }
    }
    if (fits)
        return true;
    return sink_err(
        TEXT("type-root-font-size"),
        TEXT("`setRootFontSize(px)` takes the root font size in px, above 0 (`rem` follows it, as "
             "`:root { font-size }`), `setRootFontSize(\"125%\")` a percentage of the host's size above 0, "
             "which keeps following it, or `setRootFontSize(\"medium\")` for the host's own size"),
        span, error);
}
