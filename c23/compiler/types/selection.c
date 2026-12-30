// contract/types/src/selection.rs
#include "types.h"

static const struct slice POINTER_FIELDS_1[] = {TEXT("isPrimary"), TEXT("characterRange")};
const struct slice_list POINTER_FIELDS = {(void *)POINTER_FIELDS_1, 2, 0};

static bool selection_range_usage(struct slice id, struct syntax_span span, struct type_error *error) {
    return sink_err(
        id,
        TEXT("`setSelectionRange(\"id\", start, end)` or `setSelectionRange(\"id\", start, end, "
             "\"backward\")`: "
             "the node's `id`, the UTF-16 offsets, and optionally `forward`, `backward` or `none`. "
             "`then=action` comes last"),
        span, error);
}

// HTML's range replacement, with the field's id first (LLP 1069.001).
// selection.rs:14-39
bool selection_range_text_args(struct expr_list args, const struct types_scope *scope,
                               const struct types_shapes *shapes, struct syntax_span span,
                               struct type_error *error) {
    struct types_ty_list types = {};
    EACH (a, args) {
        struct types_ty ty;
        if (!inference_infer(a, scope, shapes, &ty, error))
            return false;
        PUSH(&types, ty);
    }
    const struct types_ty *t = types.at;
    bool fits = false;
    if (types.count == 2)
        fits = types_ty_is_string(&t[0]) && types_ty_is_string(&t[1]);
    else if (types.count == 4)
        fits = types_ty_is_string(&t[0]) && types_ty_is_string(&t[1]) && t[2].kind == TYPES_TY_NUMBER
               && t[3].kind == TYPES_TY_NUMBER;
    else if (types.count == 5)
        fits = types_ty_is_string(&t[0]) && types_ty_is_string(&t[1]) && t[2].kind == TYPES_TY_NUMBER
               && t[3].kind == TYPES_TY_NUMBER && types_ty_is_string(&t[4]);
    if (fits)
        return true;
    return sink_err(
        TEXT("type-set-range-text"),
        TEXT("`setRangeText(id, text[, start, end[, selectionMode]])`: the field's id and replacement "
             "strings, "
             "optional UTF-16 offsets, and optionally `select`, `start`, `end` or `preserve` (default)"),
        span, error);
}

// `setSelectionRange("id", start, end[, direction][, then=action(values)])`: HTML's method, its
// field named first by `id`. `then=` runs once with what the field has selected.
// selection.rs:43-77
bool selection_range_args(struct expr_list args, const struct types_scope *scope,
                          const struct types_shapes *shapes, struct syntax_span span,
                          struct type_error *error) {
    struct slice id = TEXT("type-set-selection-range");
    if (args.count && args.at[args.count - 1].kind == EXPR_NAMED_ARG
        && slice_is(args.at[args.count - 1].named_arg.name, "then")) {
        const struct expr *last = &args.at[args.count - 1];
        if (!commands_then_option(id, last->named_arg.value, last->named_arg.span, scope, shapes, error))
            return false;
        args.count--;
    }
    EACH (a, args)
        if (a->kind == EXPR_NAMED_ARG)
            return selection_range_usage(id, span, error);
    struct types_ty_list types = {};
    EACH (a, args) {
        struct types_ty ty;
        if (!inference_infer(a, scope, shapes, &ty, error))
            return false;
        PUSH(&types, ty);
    }
    const struct types_ty *t = types.at;
    if (types.count == 3 && types_ty_is_string(&t[0]) && t[1].kind == TYPES_TY_NUMBER
        && t[2].kind == TYPES_TY_NUMBER)
        return true;
    if (types.count == 4 && types_ty_is_string(&t[0]) && t[1].kind == TYPES_TY_NUMBER
        && t[2].kind == TYPES_TY_NUMBER && types_ty_is_string(&t[3]))
        return true;
    return selection_range_usage(id, span, error);
}

// The DOM event record a handler's event offers its action as an optional
// last parameter, after whatever the event always carries (`key`'s name):
// the action takes it by declaring one more parameter, or leaves it. One
// rule for every such event:
// analysis counts it (`contract_analyze::handler_arity`), the view's
// handlers type it here, the runner appends it (`Event::record`), and the
// JS target passes it as a trailing argument a shorter action ignores.
// selection.rs:86-148
struct slice_option selection_event_record(struct slice attr) {
    static const struct {
        struct slice attr, record;
    } RECORDS[] = {
        {TEXT("pointerdown"), TEXT("PointerEvent")},
        {TEXT("pointerup"), TEXT("PointerEvent")},
        {TEXT("pointercancel"), TEXT("PointerEvent")},
        {TEXT("pointermove"), TEXT("PointerEvent")},
        // A `contextmenu` is DOM's `PointerEvent` too (UI Events): where the secondary click was.
        {TEXT("contextmenu"), TEXT("PointerEvent")},
        {TEXT("dblclick"), TEXT("TapEvent")},
        {TEXT("panrelease"), TEXT("PanEvent")},
        {TEXT("hover"), TEXT("HoverEvent")},
        {TEXT("wheel"), TEXT("WheelEvent")},
        {TEXT("drop"), TEXT("DragEvent")},
        {TEXT("dragenter"), TEXT("DragEvent")},
        {TEXT("dragover"), TEXT("DragEvent")},
        {TEXT("dragleave"), TEXT("DragEvent")},
        {TEXT("dragend"), TEXT("DragEvent")},
        {TEXT("atompress"), TEXT("AtomEvent")},
        {TEXT("keydown"), TEXT("KeyboardEvent")},
        {TEXT("key"), TEXT("KeyboardEvent")},
        {TEXT("keycapture"), TEXT("KeyboardEvent")},
        {TEXT("keyup"), TEXT("KeyboardEvent")},
        {TEXT("scroll"), TEXT("ScrollEvent")},
        {TEXT("keyboardgeometrychange"), TEXT("KeyboardGeometryEvent")},
        // A scroll drag's release, as UIKit's `scrollViewWillEndDragging` gives it (:value`).
        {TEXT("scrolldragend"), TEXT("ScrollDragEvent")},
        {TEXT("scrollsnapchange"), TEXT("SnapEvent")},
        {TEXT("toggle"), TEXT("ToggleEvent")},
        // @ref LLP 1115.000 D5.5 — the history swipe the host tracks.
        {TEXT("historyswipe"), TEXT("HistorySwipeEvent")},
        {TEXT("press"), TEXT("MouseEvent")},
        {TEXT("selectionpress"), TEXT("MouseEvent")},
        // An image's `load` (`contract_syntax::typed_event`).
        {TEXT("imageload"), TEXT("ImageLoadEvent")},
        {TEXT("copy"), TEXT("ClipboardEvent")},
        {TEXT("cut"), TEXT("ClipboardEvent")},
        {TEXT("paste"), TEXT("ClipboardEvent")},
        {TEXT("selectionchange"), TEXT("Selection")},
        // The target as HTML's `input` and `change` leave it: its value, checked state and selection.
        {TEXT("input"), TEXT("InputEvent")},
        {TEXT("change"), TEXT("InputEvent")},
        {TEXT("beforeinput"), TEXT("InputEvent")},
        {TEXT("fieldselection"), TEXT("InputEvent")},
        {TEXT("compositionstart"), TEXT("CompositionEvent")},
        {TEXT("compositionend"), TEXT("CompositionEvent")},
        {TEXT("focus"), TEXT("FocusEvent")},
        {TEXT("blur"), TEXT("FocusEvent")},
        {TEXT("focusin"), TEXT("FocusEvent")},
        {TEXT("focusout"), TEXT("FocusEvent")},
        {TEXT("resize"), TEXT("DOMRectReadOnly")},
        {TEXT("intersect"), TEXT("IntersectionObserverEntry")},
        {TEXT("reorderdrop"), TEXT("ReorderEvent")},
        // @ref LLP 1125 D8 — Web MIDI's `MIDIMessageEvent`, with the input,
        // runner time and the transport's beat.
        {TEXT("midimessage"), TEXT("MIDIMessageEvent")},
        // @ref LLP 1098 D2 — the Media Session's actions, as
        // `setActionHandler` hands them.
        {TEXT("seekbackward"), TEXT("MediaSessionActionDetails")},
        {TEXT("seekforward"), TEXT("MediaSessionActionDetails")},
        {TEXT("seekto"), TEXT("MediaSessionActionDetails")},
        {TEXT("previoustrack"), TEXT("MediaSessionActionDetails")},
        {TEXT("nexttrack"), TEXT("MediaSessionActionDetails")},
        {TEXT("stop"), TEXT("MediaSessionActionDetails")},
        // @ref LLP 1020.002 D2 — what an iframe's guest shows, seen from
        // outside; `framenavigate` is an iframe's `navigate`
        // (`contract_syntax::typed_event`).
        {TEXT("framenavigate"), TEXT("FrameNavigation")},
        {TEXT("currententrychange"), TEXT("FrameNavigation")},
        {TEXT("navigatesuccess"), TEXT("FrameNavigation")},
        {TEXT("navigateerror"), TEXT("FrameNavigation")},
        // An iframe's `message` with `messageOrigins`.
        {TEXT("framemessage"), TEXT("FrameMessage")},
        // @ref LLP 1020.002 D5 — a guest's request for a window, by Chrome's `<webview>`
        // event and disposition names; and a download it started, by `DownloadItem` states.
        {TEXT("newwindow"), TEXT("FrameNewWindow")},
        {TEXT("download"), TEXT("FrameDownload")},
        // @ref LLP 1020.002 D7 — the answer to `captureScreenshot`: the file
        // and its size, or why there is none.
        {TEXT("capture"), TEXT("FrameCapture")},
        // @ref LLP 1020.002 D9 — an agent-controlled frame's dialog, by WebDriver
        // BiDi's `browsingContext.userPromptOpened`.
        {TEXT("userpromptopened"), TEXT("FrameUserPrompt")},
    };
    for (size_t i = 0; i < sizeof RECORDS / sizeof *RECORDS; i++)
        if (slice_equal(attr, RECORDS[i].attr))
            return (struct slice_option){true, RECORDS[i].record};
    return (struct slice_option){};
}

// Whether `attr` can hand its action a `record` ([`event_record`]). A field's selection can
// come as a `TextRange`, which `commitTextRange` takes back (LLP 1258.001 D3.2).
// selection.rs:152-155
bool selection_event_hands(struct slice attr, struct slice record) {
    struct slice_option event = selection_event_record(attr);
    return (event.some && slice_equal(event.value, record))
           || (slice_equal(record, TEXT_RANGE) && slice_in(attr, "fieldselection", "selectionpress"));
}
