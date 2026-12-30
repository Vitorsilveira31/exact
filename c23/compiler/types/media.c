// contract/types/src/media.rs
#include "types.h"

#define PIP_USAGE                                                                                            \
    TEXT("`requestPictureInPicture(\"element-id\", presentation=\"window\", title=\"…\", width=480, "        \
         "height=320)`")

static bool media_window_options(struct expr_list args, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct type_error *error);

// The refusal of a media command's arguments. `takes_none` says the command takes no arguments.
static bool media_wrong(struct slice usage, bool takes_none, struct syntax_span at,
                        struct type_error *error) {
    if (takes_none)
        return sink_err(TEXT("type-media-command"),
                        format("{} takes no arguments: one image floats at a time", usage), at, error);
    return sink_err(TEXT("type-media-command"), format("{}: the element's `id`, as `focus` takes one", usage),
                    at, error);
}

// media.rs:12-60
bool media_command_args(struct slice name, struct expr_list args, const struct types_scope *scope,
                        const struct types_shapes *shapes, struct syntax_span span,
                        struct type_error *error) {
    struct slice usage = TEXT("`load(\"element-id\")`");
    struct types_ty wants[2] = {{.kind = TYPES_TY_STRING}, {.kind = TYPES_TY_NUMBER}};
    uint32_t count = 1;
    if (slice_is(name, "fastSeek")) {
        usage = TEXT("`fastSeek(\"element-id\", seconds)`");
        count = 2;
    } else if (slice_is(name, "requestFullscreen")) {
        usage = TEXT("`requestFullscreen()` for the window, or `requestFullscreen(\"element-id\")` "
                     "for one element");
        count = args.count ? 1 : 0;
    } else if (slice_is(name, "requestPictureInPicture")) {
        usage = TEXT("`requestPictureInPicture(\"element-id\")`");
    } else if (slice_is(name, "exitPictureInPicture")) {
        usage = TEXT("`exitPictureInPicture()`");
        count = 0;
    }
    uint32_t positional = 0;
    EACH (arg, args)
        positional += arg->kind != EXPR_NAMED_ARG;
    uint32_t named = args.count - positional;
    if (positional != count || (named > 0 && !slice_is(name, "requestPictureInPicture")))
        return media_wrong(usage, count == 0, span, error);
    if (named > 0 && !media_window_options(args, scope, shapes, error))
        return false;
    uint32_t k = 0;
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG)
            continue;
        struct types_ty found = {};
        if (!inference_infer(arg, scope, shapes, &found, error))
            return false;
        if (!types_ty_unify(&wants[k], &found).some)
            return media_wrong(usage, count == 0, expr_span(arg), error);
        k++;
    }
    return true;
}

// media.rs:65-115
// `requestPictureInPicture`'s options by name, each once: `presentation` is the literal
// `"window"` or `"panel"`, and `title`, `width` and `height` go with it.
static bool media_window_options(struct expr_list args, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct type_error *error) {
    bool window = false;
    for (uint32_t i = 0; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        struct slice name = arg->named_arg.name;
        struct syntax_span at = arg->named_arg.span;
        for (uint32_t j = 0; j < i; j++) {
            if (args.at[j].kind == EXPR_NAMED_ARG && slice_equal(args.at[j].named_arg.name, name))
                return sink_err(TEXT("type-media-command"), format("`{}` is given twice", name), at, error);
        }
        const struct expr *value = arg->named_arg.value;
        bool ok = false;
        if (slice_is(name, "presentation")) {
            window = value->kind == EXPR_STR
                     && (slice_is(value->str.text, "window") || slice_is(value->str.text, "panel"));
            ok = window;
        } else if (slice_is(name, "title")) {
            struct types_ty found = {};
            if (!inference_infer(value, scope, shapes, &found, error))
                return false;
            ok = types_ty_is_string(&found);
        } else if (slice_is(name, "width") || slice_is(name, "height")) {
            struct types_ty found = {};
            if (!inference_infer(value, scope, shapes, &found, error))
                return false;
            ok = found.kind == TYPES_TY_NUMBER;
        } else {
            return sink_err(TEXT("type-media-command"),
                            format("`requestPictureInPicture` has no option `{}`: {}", name, PIP_USAGE), at,
                            error);
        }
        if (!ok)
            return sink_err(TEXT("type-media-command"),
                            format("`presentation` is the literal \"window\" or \"panel\", `title` a string, "
                                   "`width` and `height` numbers of points: {}",
                                   PIP_USAGE),
                            at, error);
    }
    if (!window) {
        struct syntax_span at = {};
        for (uint32_t i = 0; i < args.count; i++) {
            if (args.at[i].kind == EXPR_NAMED_ARG) {
                at = args.at[i].named_arg.span;
                break;
            }
        }
        return sink_err(TEXT("type-media-command"),
                        format("`title`, `width` and `height` describe Exact's window: they go with "
                               "`presentation=\"window\"` or `\"panel\"`: {}",
                               PIP_USAGE),
                        at, error);
    }
    return true;
}
