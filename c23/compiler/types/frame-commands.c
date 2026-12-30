// contract/types/src/frame_commands.rs
#include "types.h"

static struct slice frame_commands_usage(struct slice name) {
    if (slice_is(name, "navigate"))
        return TEXT("`navigate(\"frame-id\", url)`: the iframe's `id` and the URL to load");
    if (slice_is(name, "traverseHistory"))
        return TEXT(
            "`traverseHistory(\"frame-id\", delta)`: the iframe's `id` and how far to move through its "
            "history, -1 back, 1 forward");
    if (slice_is(name, "reload"))
        return TEXT(
            "`reload()` reloads the app; `reload(\"frame-id\")` or `reload(\"frame-id\", ignoreCache=true)` "
            "reloads that iframe's page");
    if (slice_is(name, "captureScreenshot"))
        return TEXT(
            "`captureScreenshot(\"frame-id\", \"app:/tmp/shot.png\")` or `captureScreenshot(\"frame-id\", "
            "path, clip=DOMRect(x=…, y=…, width=…, height=…))`: the iframe's `id`, the `app:/` file to "
            "write, and a part of the guest's viewport in CSS pixels");
    if (slice_is(name, "openDevTools"))
        return TEXT("`openDevTools(\"frame-id\")`: the iframe's `id`");
    if (slice_is(name, "openFind"))
        return TEXT("`openFind(\"frame-id\")`: the iframe's `id`");
    if (slice_is(name, "replyMessage"))
        return TEXT("`replyMessage(e.id, text)`: the `id` of the `FrameMessage` and the text of the answer");
    return TEXT("`stopLoading(\"frame-id\")`: the iframe's `id`");
}

// frame_commands.rs:12-24
bool frame_commands_is(struct slice name) {
    return slice_in(name, "navigate", "traverseHistory", "reload", "stopLoading", "replyMessage",
                    "captureScreenshot", "openDevTools", "openFind");
}

// frame_commands.rs:26-79
bool frame_commands_command_args(struct slice name, struct expr_list args, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct syntax_span span,
                                 struct type_error *error) {
    if (slice_is(name, "reload") && !args.count)
        return true;
    struct slice usage = frame_commands_usage(name);
    uint32_t positional = 0;
    EACH (arg, args)
        positional += arg->kind != EXPR_NAMED_ARG;
    struct types_ty wants[2] = {{.kind = TYPES_TY_STRING}, {.kind = TYPES_TY_STRING}};
    uint32_t wanted = 1;
    if (slice_in(name, "navigate", "captureScreenshot", "replyMessage")) {
        wanted = 2;
    } else if (slice_is(name, "traverseHistory")) {
        wants[1].kind = TYPES_TY_NUMBER;
        wanted = 2;
    }
    if (positional != wanted)
        return sink_err(TEXT("type-frame-command"), usage, span, error);
    uint32_t k = 0;
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG)
            continue;
        struct types_ty found = {};
        if (!inference_infer(arg, scope, shapes, &found, error))
            return false;
        if (!types_ty_unify(&wants[k], &found).some)
            return sink_err(TEXT("type-frame-command"), usage, expr_span(arg), error);
        k++;
    }
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        struct slice n = arg->named_arg.name;
        const struct expr *value = arg->named_arg.value;
        bool ok = false;
        if (slice_is(name, "reload") && slice_is(n, "ignoreCache")) {
            struct types_ty found = {};
            if (!inference_infer(value, scope, shapes, &found, error))
                return false;
            struct types_ty boolean = {.kind = TYPES_TY_BOOL};
            ok = types_ty_unify(&boolean, &found).some;
        } else if (slice_is(name, "captureScreenshot") && slice_is(n, "clip")) {
            struct types_ty found = {};
            if (!inference_infer(value, scope, shapes, &found, error))
                return false;
            ok = found.kind == TYPES_TY_RECORD
                 && (slice_is(found.record, "DOMRect") || slice_is(found.record, "DOMRectReadOnly"));
        }
        if (!ok)
            return sink_err(TEXT("type-frame-command"), usage, arg->named_arg.span, error);
    }
    return true;
}
