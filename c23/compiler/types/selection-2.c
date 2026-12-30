// contract/types/src/selection.rs
#include "types.h"

#define CHARACTER_RANGE TEXT("CharacterRange")
#define CHARACTER_FIELD TEXT("characterRange")
#define PRIMARY_FIELD TEXT("isPrimary")
static const struct slice_types_ty_pair CLOCK_EXTRAS_1[] = {
    {TEXT("firstDayOfWeek"), {.kind = TYPES_TY_NUMBER}},
    {TEXT("direction"), {.kind = TYPES_TY_STRING}},
};
static const struct slice_types_ty_pair_list CLOCK_EXTRAS = {(void *)CLOCK_EXTRAS_1, 2, 0};

static struct types_ty selection_ty(enum types_ty_kind kind) {
    return (struct types_ty){.kind = kind};
}

static struct types_ty selection_option(struct types_ty item) {
    return (struct types_ty){.kind = TYPES_TY_OPTION, .option = BOX(item)};
}

static struct types_ty selection_list(struct types_ty item) {
    return (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(item)};
}

static struct types_ty selection_record(struct slice name) {
    return (struct types_ty){.kind = TYPES_TY_RECORD, .record = name};
}

// The fields `names`, each of type `ty`.
static struct slice_types_ty_pair_list selection_fields(struct slice_list names, struct types_ty ty) {
    struct slice_types_ty_pair_list fields = {};
    EACH (name, names)
        PUSH(&fields, {*name, ty});
    return fields;
}

// The modifier keys that mouse, pointer, wheel and drag events carry.
static struct slice_types_ty_pair_list selection_modifiers(void) {
    return selection_fields(TEXTS(TEXT("shiftKey"), TEXT("ctrlKey"), TEXT("altKey"), TEXT("metaKey")),
                            selection_ty(TYPES_TY_BOOL));
}

// Whether `name` is declared as a shape or an enum of the file.
static bool selection_declares(const struct ast_file *file, struct slice name) {
    EACH (shape, file->shapes)
        if (slice_equal(shape->name, name))
            return true;
    EACH (enum_, file->enums)
        if (slice_equal(enum_->name, name))
            return true;
    return false;
}

// Whether the action or prop `name` takes `bound + scalars + 1` parameters.
static bool selection_handler_takes(const struct ast_component *c, struct slice name, size_t bound,
                                    size_t scalars) {
    size_t wanted = bound + scalars + 1;
    EACH (action, c->actions)
        if (slice_equal(action->name, name))
            return action->params.count == wanted;
    EACH (prop, c->props)
        if (slice_equal(prop->name, name) && prop->ty.some && prop->ty.value.kind == TYPE_EXPR_ACTION
            && prop->ty.value.action.params.some && prop->ty.value.action.params.value.count == wanted)
            return true;
    return false;
}

static bool selection_attr_takes(const struct ast_component *c, const struct ast_attr *attr,
                                 struct slice event, size_t scalars) {
    if (!slice_equal(attr->name, event))
        return false;
    switch (attr->value.kind) {
    case EXPR_IDENT:
        return selection_handler_takes(c, attr->value.ident.name, 0, scalars);
    case EXPR_CALL:
        return selection_handler_takes(c, attr->value.call.name, attr->value.call.args.count, scalars);
    default:
        return false;
    }
}

static bool selection_keeps_pointer_field(const struct bool_x2 *reads, struct slice name) {
    struct size_option i = selection_pointer_field(TEXT("PointerEvent"), name);
    return !i.some || reads->at[i.value];
}

// selection.rs:157-595
void selection_declare(const struct ast_file *file, struct types_shapes *shapes) {
    // @ref LLP 1020.002 D2 — the Navigation API's names for what an iframe's
    // guest shows; the runner's `FrameNavigation::value` is in this order.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("FrameNavigation"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("url"), selection_ty(TYPES_TY_STRING)},
                {TEXT("destination"), selection_ty(TYPES_TY_STRING)},
                {TEXT("navigationId"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("navigationType"), selection_ty(TYPES_TY_STRING)},
                {TEXT("title"), selection_ty(TYPES_TY_STRING)},
                {TEXT("icons"), selection_list(selection_ty(TYPES_TY_STRING))},
                {TEXT("canGoBack"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("canGoForward"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("loading"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("partitioned"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("controller"), selection_ty(TYPES_TY_STRING)},
                {TEXT("error"), selection_ty(TYPES_TY_STRING)},
                {TEXT("message"), selection_ty(TYPES_TY_STRING)},
                {TEXT("recovering"), selection_ty(TYPES_TY_BOOL)}));
    // The engine's `input::frames::message` builds it in this order.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("FrameMessage"),
        selection_fields(TEXTS(TEXT("data"), TEXT("origin"), TEXT("id")), selection_ty(TYPES_TY_STRING)));
    // @ref LLP 1020.002 D7 — the runner's `frame_navigation::other` builds it
    // in this order: the `app:/` path the command named, the PNG's size in
    // pixels, and on failure a DOMException name and the platform's words.
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("FrameCapture"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("path"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("width"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("height"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("error"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("message"), selection_ty(TYPES_TY_STRING)}));
    // @ref LLP 1020.002 D9 — the runner's `frame_navigation::other` builds it
    // in this order: BiDi's `userPromptOpened` fields.
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("FrameUserPrompt"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("type"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("message"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("defaultValue"), selection_ty(TYPES_TY_STRING)}));
    // @ref LLP 1020.002 D7 — Geometry's `DOMRect`, by its constructor's fields:
    // what `getBoundingClientRect()` gives, and a capture's `clip=`.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("DOMRect"),
        selection_fields(TEXTS(TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height")),
                         selection_ty(TYPES_TY_NUMBER)));
    // @ref LLP 1020.002 D5 — the runner's `frame_navigation::new_window` and
    // `download` build these in this order.
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("FrameNewWindow"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("url"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("disposition"), selection_ty(TYPES_TY_STRING)}));
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("FrameDownload"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("url"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("suggestedFilename"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("state"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("path"), selection_ty(TYPES_TY_STRING)}));
    // `exact_runner::midi`'s order (LLP 1125 D8): the input's `id`, the
    // message's bytes, when it arrived in runner time, and the transport's
    // beat then (−1 while stopped).
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("MIDIMessageEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("input"), selection_ty(TYPES_TY_STRING)},
                {TEXT("data"), selection_list(selection_ty(TYPES_TY_NUMBER))},
                {TEXT("timeStamp"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("beat"), selection_ty(TYPES_TY_NUMBER)}));
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("IntersectionObserverEntry"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("isIntersecting"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("intersectionRatio"), selection_ty(TYPES_TY_NUMBER)}));
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("FocusEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("target"), selection_ty(TYPES_TY_STRING)},
                {TEXT("relatedTarget"), selection_option(selection_ty(TYPES_TY_STRING))},
                {TEXT("within"), selection_ty(TYPES_TY_BOOL)}));
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("ToggleEvent"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("oldState"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("newState"), selection_ty(TYPES_TY_STRING)}));
    // @ref LLP 1115.000 D5.5 — the runner's `HistorySwipe::value` builds it
    // in this order: AppKit's phase of the swipe it tracks, the way it would
    // step, its `gestureAmount` along that way, and where the pointer was
    // as it began, in the viewport.
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("HistorySwipeEvent"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("phase"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("direction"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("amount"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("clientX"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("clientY"), selection_ty(TYPES_TY_NUMBER)}));
    // The engine builds it in this order: the release velocity, in CSS pixels per millisecond
    // and signed as `scrollLeft` and `scrollTop` grow, then the offsets where the scroller stops,
    // where the host knows them, then whether it still moves after the release.
    struct types_ty maybe_number = selection_option(selection_ty(TYPES_TY_NUMBER));
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("ScrollDragEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("velocityX"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("velocityY"), selection_ty(TYPES_TY_NUMBER)}, {TEXT("targetLeft"), maybe_number},
                {TEXT("targetTop"), maybe_number}, {TEXT("settling"), selection_ty(TYPES_TY_BOOL)}));
    // The snapped element's authored `id`, empty without one as the DOM's is, and the key of the
    // innermost loop row around it.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("SnapTarget"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("id"), selection_ty(TYPES_TY_STRING)},
                {TEXT("key"), selection_option(selection_ty(TYPES_TY_STRING))}));
    struct types_ty snapped = selection_option(selection_record(TEXT("SnapTarget")));
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("SnapEvent"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("snapTargetBlock"), snapped},
                                                   {TEXT("snapTargetInline"), snapped}));
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("MarkdownSelection"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("formats"), selection_ty(TYPES_TY_STRING)},
                {TEXT("mixed"), selection_ty(TYPES_TY_BOOL)}, {TEXT("link"), selection_ty(TYPES_TY_STRING)},
                {TEXT("unavailable"), selection_ty(TYPES_TY_STRING)},
                // The selected atom's source when the selection is exactly one
                // atom, else "" (LLP 1045.000 D3).
                {TEXT("atom"), selection_ty(TYPES_TY_STRING)}));
    // What a `key` or `keyup` handler's action hears after the key when it
    // takes one more parameter, in the order `exact_runner::KeyboardEvent`
    // writes it: the DOM's `KeyboardEvent` fields by their names, then the physical key (`code`: `KeyB`, `Digit1`,
    // `MetaLeft`, whatever the layout types there; "" where the host cannot
    // tell) and whether a keydown is the platform's auto-repeat (`repeat`), then whether it came while an input method composed text
    // (`isComposing`, false where the host hands handlers no composing key).
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("KeyboardEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("key"), selection_ty(TYPES_TY_STRING)},
                {TEXT("shiftKey"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("ctrlKey"), selection_ty(TYPES_TY_BOOL)}, {TEXT("altKey"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("metaKey"), selection_ty(TYPES_TY_BOOL)}, {TEXT("code"), selection_ty(TYPES_TY_STRING)},
                {TEXT("repeat"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("isComposing"), selection_ty(TYPES_TY_BOOL)}));
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("CompositionEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("data"), selection_ty(TYPES_TY_STRING)}));
    // What `input` and `change` hand an action that takes one more
    // parameter, and a text field's `select` its payload: the target's own fields as the event fires, by the
    // DOM's names, as `ScrollEvent` carries the scroller's — its `value`
    // (a checkbox's or a radio's `value`, `on` when it has none), whether it
    // is `checked`, and a text field's selection in UTF-16 units with its
    // direction (`forward`, `backward` or `none`); a control that has no
    // text selection reports 0, 0 and `none`. In the order
    // `exact_runner::Event::record` writes it.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("InputEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("value"), selection_ty(TYPES_TY_STRING)},
                {TEXT("checked"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("selectionStart"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("selectionEnd"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("selectionDirection"), selection_ty(TYPES_TY_STRING)},
                {TEXT("inputType"), selection_ty(TYPES_TY_STRING)},
                {TEXT("data"), selection_option(selection_ty(TYPES_TY_STRING))},
                {TEXT("cancelable"), selection_ty(TYPES_TY_BOOL)},
                {TEXT("isComposing"), selection_ty(TYPES_TY_BOOL)}));
    // DOM's `ClipboardEvent`, its data as plain text (`getData("text/plain")`)
    // and its `clipboardData.files` as `app:/tmp/picked/` paths of copies the
    // host made, image data with no file or text among them as a picture file:
    // what a paste carries; empty on copy and cut, as the DOM's is until a
    // listener sets it — the action writes the clipboard with `copyText`.
    // `html` is `getData("text/html")`. It stays last: lowering leaves it out
    // of an app that does not read it.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("ClipboardEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("text"), selection_ty(TYPES_TY_STRING)},
                {TEXT("files"), selection_list(selection_ty(TYPES_TY_STRING))},
                {TEXT("html"), selection_option(selection_ty(TYPES_TY_STRING))}));
    // The part of the reader's selection inside one `text`, what `selectionchange` hands its
    // action, in the order `exact_runner::Event::SelectionChange` writes it: the selected
    // text (DOM `Range.toString()`) and its UTF-16 start and end in the node's own text, as
    // written, followed by viewport rectangle snapshots. Nothing selected there is "" with
    // equal offsets and no rectangles.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("Selection"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("text"), selection_ty(TYPES_TY_STRING)},
                {TEXT("start"), selection_ty(TYPES_TY_NUMBER)}, {TEXT("end"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("rects"), selection_list(selection_record(TEXT("Geometry")))}));
    // DOM's `PointerEvent`, the subset every host measures, in the order
    // `exact_runner::PointerEvent` writes it: the point from the node's
    // content box, the button that changed and the buttons' bits (3 and 8
    // back, 4 and 16 forward), the pressure, the device, its id, the point
    // from the viewport (`frame()`'s space, LLP 1094 D11), and the modifiers
    // held (a `MouseEvent`'s). `POINTER_FIELDS` come last: lowering leaves out the ones that the
    // app does not read.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("PointerEvent"),
        LIST_OF(
            struct slice_types_ty_pair_list, {TEXT("offsetX"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("offsetY"), selection_ty(TYPES_TY_NUMBER)}, {TEXT("button"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("buttons"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("pressure"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("pointerType"), selection_ty(TYPES_TY_STRING)},
            {TEXT("pointerId"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("clientX"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("clientY"), selection_ty(TYPES_TY_NUMBER)}, {TEXT("shiftKey"), selection_ty(TYPES_TY_BOOL)},
            {TEXT("ctrlKey"), selection_ty(TYPES_TY_BOOL)}, {TEXT("altKey"), selection_ty(TYPES_TY_BOOL)},
            {TEXT("metaKey"), selection_ty(TYPES_TY_BOOL)}, {PRIMARY_FIELD, selection_ty(TYPES_TY_BOOL)}));
    if (!selection_declares(file, CHARACTER_RANGE)) {
        // The character under the pointer in a `text`: UTF-16 offsets of the grapheme cluster in
        // the written string, end exclusive, as `Selection` counts them.
        slice_slice_types_ty_pair_list_map_put(&shapes->map, CHARACTER_RANGE,
                                               LIST_OF(struct slice_types_ty_pair_list,
                                                       {TEXT("start"), selection_ty(TYPES_TY_NUMBER)},
                                                       {TEXT("end"), selection_ty(TYPES_TY_NUMBER)}));
        struct types_ty range = selection_option(selection_record(CHARACTER_RANGE));
        struct slice_types_ty_pair_list *pointer =
            slice_slice_types_ty_pair_list_map_get(shapes->map, TEXT("PointerEvent"));
        PUSH(pointer, {CHARACTER_FIELD, range});
    }
    // What a `reorderdrop` action hears after the row's key and the key it
    // lands before, when it takes one more parameter (LLP 1094 D2): the
    // source list's `id` and the target's, SortableJS's `from` and `to`.
    // Within one list they are equal.
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("ReorderEvent"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("from"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("to"), selection_ty(TYPES_TY_STRING)}));
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("ListActionEvent"),
        LIST_OF(struct slice_types_ty_pair_list,
                {TEXT("keys"), selection_list(selection_ty(TYPES_TY_STRING))}));
    // Press carries the viewport point and click count in Core's field order (LLP 1190 C10).
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("MouseEvent"),
        LIST_OF(
            struct slice_types_ty_pair_list, {TEXT("shiftKey"), selection_ty(TYPES_TY_BOOL)},
            {TEXT("ctrlKey"), selection_ty(TYPES_TY_BOOL)}, {TEXT("altKey"), selection_ty(TYPES_TY_BOOL)},
            {TEXT("metaKey"), selection_ty(TYPES_TY_BOOL)}, {TEXT("clientX"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("clientY"), selection_ty(TYPES_TY_NUMBER)}, {TEXT("detail"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("offsetX"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("offsetY"), selection_ty(TYPES_TY_NUMBER)}));
    // DOM's `WheelEvent`, in the order `exact_runner::WheelEvent` writes it: the point from
    // the node's content box, the deltas, `deltaMode` (0 pixels, 1 lines, 2 pages) and the
    // modifiers; a trackpad's pinch is a wheel with `ctrlKey`, as browsers deliver one.
    struct slice_types_ty_pair_list wheel = selection_fields(
        TEXTS(TEXT("offsetX"), TEXT("offsetY"), TEXT("deltaX"), TEXT("deltaY"), TEXT("deltaMode")),
        selection_ty(TYPES_TY_NUMBER));
    EXTEND(&wheel, selection_modifiers());
    PUSH(&wheel, {TEXT("phase"), selection_ty(TYPES_TY_STRING)});
    PUSH(&wheel, {TEXT("momentum"), selection_ty(TYPES_TY_BOOL)});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("WheelEvent"), wheel);
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("DragDataItem"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("index"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("type"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("data"), selection_ty(TYPES_TY_STRING)}));
    // DOM's `DragEvent`. A `drop` of files has the record a file input hands for each file.
    // A `dragenter` or `dragleave` has none: the DOM protects a drag's files until it drops.
    struct slice_types_ty_pair_list drag =
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("offsetX"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("offsetY"), selection_ty(TYPES_TY_NUMBER)},
                {TEXT("files"), selection_list(selection_record(TEXT("Picked")))});
    EXTEND(&drag, selection_modifiers());
    PUSH(&drag, {TEXT("clientX"), selection_ty(TYPES_TY_NUMBER)});
    PUSH(&drag, {TEXT("clientY"), selection_ty(TYPES_TY_NUMBER)});
    PUSH(&drag, {TEXT("types"), selection_list(selection_ty(TYPES_TY_STRING))});
    PUSH(&drag, {TEXT("items"), selection_list(selection_record(TEXT("DragDataItem")))});
    // DOM's `dataTransfer.dropEffect`: what the drag does here, or did at its end.
    PUSH(&drag, {TEXT("dropEffect"), selection_ty(TYPES_TY_STRING)});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("DragEvent"), drag);
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("KeyboardGeometryEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("height"), selection_ty(TYPES_TY_NUMBER)}));
    // What a `scroll` handler's action hears after the offsets when it takes
    // one more parameter, in the order `exact_runner::ScrollEvent` writes it:
    // the scroller's own `Element` fields as the event fires, so "at the
    // end" is the web's `scrollHeight - scrollTop - clientHeight`.
    struct slice_types_ty_pair_list scroll =
        selection_fields(TEXTS(TEXT("scrollLeft"), TEXT("scrollTop"), TEXT("scrollWidth"),
                               TEXT("scrollHeight"), TEXT("clientWidth"), TEXT("clientHeight")),
                         selection_ty(TYPES_TY_NUMBER));
    PUSH(&scroll, {TEXT("firstVisibleKey"), selection_option(selection_ty(TYPES_TY_STRING))});
    PUSH(&scroll, {TEXT("firstVisibleOffset"), selection_ty(TYPES_TY_NUMBER)});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("ScrollEvent"), scroll);
    // What a `resize` handler's action hears after the content box's width
    // and height when it takes one more parameter, in the order
    // `exact_runner::ResizeRect` writes it: ResizeObserverEntry's
    // `contentRect`, DOM's `DOMRectReadOnly` (x and y are the padding's left
    // and top, the content box's place in the padding box).
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("DOMRectReadOnly"),
        selection_fields(TEXTS(TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height"), TEXT("top"),
                               TEXT("right"), TEXT("bottom"), TEXT("left")),
                         selection_ty(TYPES_TY_NUMBER)));
    // @ref LLP 1098 D1 — the Media Session's `MediaMetadata`, by its
    // constructor's name and fields: the one compiler shape an app builds
    // (`records::COMPILER_RECORDS`), on `audio` or `video`'s `metadata=`.
    // `artwork` is one image's source, not a list of `MediaImage`s.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("MediaMetadata"),
        selection_fields(TEXTS(TEXT("title"), TEXT("artist"), TEXT("album"), TEXT("artwork")),
                         selection_ty(TYPES_TY_STRING)));
    // @ref LLP 1098 D2 — `MediaSessionActionDetails`, what a media session
    // action hears, in the order `exact_runner`'s `media_session` writes it:
    // the action's name, the seek's offset (the platform's, else the
    // element's own), `seekto`'s time and whether it is a fast seek.
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("MediaSessionActionDetails"),
                                           LIST_OF(struct slice_types_ty_pair_list,
                                                   {TEXT("action"), selection_ty(TYPES_TY_STRING)},
                                                   {TEXT("seekOffset"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("seekTime"), selection_ty(TYPES_TY_NUMBER)},
                                                   {TEXT("fastSeek"), selection_ty(TYPES_TY_BOOL)}));
    // One picked file, in the order `exact_runner::Picked` writes it: the
    // `app:/tmp/picked/…` path, the original name, the MIME type and size
    // of what is at the path, and for media the pixel size (orientation
    // applied) and a video's duration in seconds, `none` when unread.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("Picked"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("path"), selection_ty(TYPES_TY_STRING)},
                {TEXT("name"), selection_ty(TYPES_TY_STRING)}, {TEXT("type"), selection_ty(TYPES_TY_STRING)},
                {TEXT("size"), selection_ty(TYPES_TY_NUMBER)}, {TEXT("width"), maybe_number},
                {TEXT("height"), maybe_number}, {TEXT("duration"), maybe_number}));
}

// selection.rs:598-619
bool selection_takes_record(const struct ast_file *file, struct slice event, size_t scalars) {
    EACH (c, file->components)
        EACH (node, ast_node_walk(c->view)) {
            if ((*node)->kind != AST_NODE_ELEMENT)
                continue;
            EACH (attr, (*node)->element.attrs)
                if (selection_attr_takes(c, attr, event, scalars))
                    return true;
        }
    return false;
}

// selection.rs:628-630
bool selection_is_character(struct slice shape, struct slice field) {
    return slice_is(shape, "PointerEvent") && slice_equal(field, CHARACTER_FIELD);
}

// selection.rs:633-636
struct size_option selection_pointer_field(struct slice shape, struct slice field) {
    if (!slice_is(shape, "PointerEvent"))
        return (struct size_option){};
    for (size_t i = 0; i < POINTER_FIELDS.count; i++)
        if (slice_equal(POINTER_FIELDS.at[i], field))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// selection.rs:639-646
void selection_drop_unread_pointer(struct types_shapes *shapes) {
    const struct bool_x2 *reads = shapes->reads_pointer;
    struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(shapes->map, TEXT("PointerEvent"));
    if (fields)
        RETAIN(field, fields, selection_keeps_pointer_field(reads, field->first));
}

// selection.rs:654-661
void selection_read_clock(const struct types_shapes *shapes, struct slice shape, struct slice field) {
    if (!shapes->reads_clock || !slice_is(shape, "ExactTime"))
        return;
    for (size_t i = 0; i < CLOCK_EXTRAS.count; i++)
        if (slice_equal(CLOCK_EXTRAS.at[i].first, field)) {
            shapes->reads_clock->at[i] = true;
            return;
        }
}

// selection.rs:664-675
void selection_drop_unread_clock(struct types_shapes *shapes) {
    if (!shapes->reads_clock)
        return;
    struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(shapes->map, TEXT("ExactTime"));
    if (!fields)
        return;
    for (size_t i = 0; i < CLOCK_EXTRAS.count; i++)
        if (!shapes->reads_clock->at[i]) {
            struct slice extra = CLOCK_EXTRAS.at[i].first;
            RETAIN(field, fields, !slice_equal(field->first, extra));
        }
}

// selection.rs:679-731
void selection_declare_host_shapes(const struct ast_file *file, struct types_shapes *shapes) {
    struct host_event {
        struct slice event;
        size_t scalars;
        struct slice record;
        struct slice_list fields;
    } events[] = {
        {TEXT("dblclick"), 0, TEXT("TapEvent"), TEXTS(TEXT("offsetX"), TEXT("offsetY"))},
        // The order of `GestureCommitKind::PanRelease`'s wire payload.
        {TEXT("panrelease"), 2, TEXT("PanEvent"), TEXTS(TEXT("dx"), TEXT("dy"), TEXT("clause"))},
        // The box under the pointer, from the viewport as `clientX` is, and DOM's `pointerType`.
        {TEXT("hover"), 1, TEXT("HoverEvent"),
         TEXTS(TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height"), TEXT("pointerType"))},
        // The image's own `naturalWidth` and `naturalHeight`, in CSS pixels.
        {TEXT("load"), 0, TEXT("ImageLoadEvent"), TEXTS(TEXT("naturalWidth"), TEXT("naturalHeight"))},
    };
    for (size_t i = 0; i < sizeof events / sizeof *events; i++) {
        const struct host_event *host = &events[i];
        if (slice_slice_types_ty_pair_list_map_has(shapes->map, host->record)
            || slice_slice_slice_types_ty_pair_list_pair_list_map_has(shapes->tagged_enums, host->record)
            || !selection_takes_record(file, host->event, host->scalars))
            continue;
        struct slice_types_ty_pair_list fields = {};
        EACH (field, host->fields)
            PUSH(&fields,
                 {*field, selection_ty(slice_is(*field, "pointerType") ? TYPES_TY_STRING : TYPES_TY_NUMBER)});
        slice_slice_types_ty_pair_list_map_put(&shapes->map, host->record, fields);
    }
    if (!slice_slice_types_ty_pair_list_map_has(shapes->map, TEXT("ExactTime"))) {
        shapes->reads_clock = NEW(struct bool_x2);
        struct slice_types_ty_pair_list fields = LIST_OF(
            struct slice_types_ty_pair_list, {TEXT("epochAtZero"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("utcOffset"), selection_ty(TYPES_TY_NUMBER)},
            {TEXT("locale"), selection_ty(TYPES_TY_STRING)},
            {TEXT("formatLocale"), selection_ty(TYPES_TY_STRING)},
            {TEXT("resolvedLocale"), selection_ty(TYPES_TY_STRING)},
            {TEXT("timeZone"), selection_ty(TYPES_TY_STRING)}, {TEXT("seed"), selection_ty(TYPES_TY_NUMBER)});
        EXTEND(&fields, CLOCK_EXTRAS);
        slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("ExactTime"), fields);
    }
    if (!slice_slice_types_ty_pair_list_map_has(shapes->map, TEXT("ExactAccount")))
        slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("ExactAccount"),
                                               LIST_OF(struct slice_types_ty_pair_list,
                                                       {TEXT("state"), selection_ty(TYPES_TY_STRING)},
                                                       {TEXT("subject"), selection_ty(TYPES_TY_STRING)},
                                                       {TEXT("error"), selection_ty(TYPES_TY_STRING)}));
}

// selection.rs:734-752
bool selection_popover_args(struct slice name, struct expr_list args, const struct types_scope *scope,
                            const struct types_shapes *shapes, struct syntax_span span,
                            struct type_error *error) {
    struct types_ty ty = {};
    bool valid = false;
    if (args.count == 1) {
        if (!inference_infer(&args.at[0], scope, shapes, &ty, error))
            return false;
        valid = types_ty_is_string(&ty);
    } else if (args.count == 2 && args.at[1].kind == EXPR_NAMED_ARG && !slice_is(name, "hidePopover")
               && slice_is(args.at[1].named_arg.name, "source")) {
        if (!inference_infer(&args.at[0], scope, shapes, &ty, error))
            return false;
        valid = types_ty_is_string(&ty);
        if (valid) {
            if (!inference_infer(args.at[1].named_arg.value, scope, shapes, &ty, error))
                return false;
            valid = types_ty_is_string(&ty);
        }
    }
    if (valid)
        return true;
    return sink_err(
        TEXT("type-popover-command"),
        TEXT("popover commands take an element id string; showPopover and togglePopover also take source= "
             "followed by an element id string"),
        span, error);
}
