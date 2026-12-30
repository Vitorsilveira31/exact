// contract/types/src/payload.rs
#include "types.h"

static bool payload_is_handler_name(struct slice name);

// payload.rs:24-170
static const struct slice PAYLOAD_HANDLER_NAMES[] = {
    TEXT("press"),
    TEXT("change"),
    TEXT("input"),
    TEXT("cancel"),
    TEXT("close"),
    TEXT("toggle"),
    TEXT("select"),
    TEXT("hover"),
    TEXT("focus"),
    TEXT("blur"),
    TEXT("focusin"),
    TEXT("focusout"),
    TEXT("accessibilityfocuschange"),
    TEXT("keydown"),
    TEXT("key"),
    TEXT("keycapture"),
    TEXT("keyup"),
    TEXT("submit"),
    TEXT("load"),
    TEXT("message"),
    TEXT("contextmenu"),
    TEXT("delete"),
    TEXT("dblclick"),
    TEXT("pointerdown"),
    TEXT("pointerup"),
    TEXT("pointercancel"),
    TEXT("pointermove"),
    TEXT("copy"),
    TEXT("cut"),
    TEXT("paste"),
    TEXT("selectionchange"),
    TEXT("beforeunload"),
    TEXT("beforeinput"),
    TEXT("compositionstart"),
    TEXT("compositionend"),
    TEXT("midimessage"),
    TEXT("wheel"),
    TEXT("drop"),
    TEXT("dragenter"),
    TEXT("dragover"),
    TEXT("dragleave"),
    TEXT("dragstart"),
    TEXT("dragend"),
    TEXT("atompress"),
    TEXT("swiperight"),
    TEXT("swipeleft"),
    TEXT("refresh"),
    TEXT("scroll"),
    TEXT("scrollend"),
    TEXT("scrollsnapchange"),
    TEXT("scrolldragstart"),
    TEXT("scrolldragend"),
    TEXT("pan"),
    TEXT("panrelease"),
    TEXT("pancancel"),
    TEXT("loadedmetadata"),
    TEXT("durationchange"),
    TEXT("fullscreenchange"),
    TEXT("enterpictureinpicture"),
    TEXT("leavepictureinpicture"),
    TEXT("pictureinpictureerror"),
    TEXT("timeupdate"),
    TEXT("play"),
    TEXT("playing"),
    TEXT("pause"),
    TEXT("ended"),
    TEXT("waiting"),
    TEXT("seeking"),
    TEXT("seeked"),
    TEXT("ratechange"),
    TEXT("volumechange"),
    TEXT("error"),
    TEXT("canplay"),
    TEXT("seekbackward"),
    TEXT("seekforward"),
    TEXT("seekto"),
    TEXT("previoustrack"),
    TEXT("nexttrack"),
    TEXT("stop"),
    TEXT("navigate"),
    TEXT("historyswipe"),
    TEXT("currententrychange"),
    TEXT("navigatesuccess"),
    TEXT("navigateerror"),
    TEXT("newwindow"),
    TEXT("download"),
    TEXT("capture"),
    TEXT("userpromptopened"),
    TEXT("detentrelease"),
    TEXT("longpress"),
    TEXT("keyboardgeometrychange"),
    TEXT("heightrelease"),
    TEXT("transformgeometry"),
    TEXT("transformrelease"),
    TEXT("reorderdrop"),
    TEXT("reachstart"),
    TEXT("reachend"),
    TEXT("resize"),
    TEXT("intersect"),
};
const struct slice_list PAYLOAD_HANDLERS = {(void *)PAYLOAD_HANDLER_NAMES, 99, 0};

// payload.rs:24-170
static bool payload_is_handler_name(struct slice name) {
    return slice_list_has(PAYLOAD_HANDLERS, name);
}

// payload.rs:177-181
bool payload_is_handler(struct slice name, const struct expr *value) {
    return payload_is_handler_name(name)
           && (!slice_in(name, "resize", "capture") || value->kind == EXPR_IDENT || value->kind == EXPR_CALL);
}

// payload.rs:184-186
struct slice_list_option types_shapes_view_event(const struct types_shapes *self, struct slice tag,
                                                 struct slice name) {
    struct slice_slice_list_map **events = slice_slice_slice_list_map_shared_map_get(self->view_events, tag);
    if (!events)
        return (struct slice_list_option){};
    struct slice_list *list = slice_slice_list_map_get(**events, name);
    if (!list)
        return (struct slice_list_option){};
    return (struct slice_list_option){true, *list};
}

// payload.rs:190-192
bool types_shapes_is_host_handler(const struct types_shapes *self, struct slice tag,
                                  const struct ast_attr *attr) {
    return payload_is_handler(attr->name, &attr->value)
           && !types_shapes_view_event(self, tag, attr->name).some;
}

// payload.rs:200-219
struct slice_option payload_handler_payload(struct slice attr) {
    if (slice_in(attr, "change", "input", "compositionstart", "compositionend", "keydown", "key",
                 "keycapture", "keyup", "message", "navigate", "error", "pictureinpictureerror"))
        return (struct slice_option){true, TEXT("string")};
    if (slice_in(attr, "timeupdate", "durationchange"))
        return (struct slice_option){true, TEXT("number")};
    if (slice_in(attr, "hover", "fullscreenchange", "accessibilityfocuschange"))
        return (struct slice_option){true, TEXT("bool")};
    if (slice_is(attr, "select"))
        return (struct slice_option){true, TEXT("MarkdownSelection")};
    return (struct slice_option){};
}

// payload.rs:226-240
struct size_range_option payload_handler_arity(struct slice attr, size_t given) {
    if (slice_is(attr, "navigate"))
        return given == 0 ? (struct size_range_option){true, {0, 1}} : (struct size_range_option){};
    size_t payload = 0;
    if (slice_is(attr, "transformgeometry"))
        payload = 4;
    else if (slice_is(attr, "transformrelease"))
        payload = 6;
    else if (slice_in(attr, "scroll", "pan", "panrelease", "detentrelease", "heightrelease", "reorderdrop",
                      "resize"))
        payload = 2;
    else
        payload = payload_handler_payload(attr).some ? 1 : 0;
    // Then the event's record, the action's to take or leave.
    size_t record = selection_event_record(attr).some ? 1 : 0;
    return (struct size_range_option){true, {given + payload, given + payload + record}};
}

// payload.rs:244-246
bool types_ty_list_action(struct types_ty_list params) {
    return params.count == 1 && params.at[0].kind == TYPES_TY_RECORD
           && slice_is(params.at[0].record, "ListActionEvent");
}

// payload.rs:250-254
bool types_ty_reorder_drop(struct types_ty_list params) {
    if (params.count != 2 || params.at[1].kind != TYPES_TY_OPTION || !types_ty_is_string(params.at[1].option))
        return false;
    const struct types_ty *item = &params.at[0];
    return types_ty_is_string(item) || (item->kind == TYPES_TY_LIST && types_ty_is_string(item->list));
}

// payload.rs:263-280
bool payload_handler_accepts(struct slice attr, size_t given, struct types_ty_list params) {
    if (types_ty_list_action(params))
        return slice_in(attr, "press", "delete") && given == 0;
    struct size_range_option range = payload_handler_arity(attr, given);
    if (!range.some || params.count < range.value.start || params.count > range.value.end)
        return false;
    if (!selection_event_record(attr).some
        || !(params.count == range.value.end && range.value.start < range.value.end))
        return true;
    const struct types_ty *last = LAST(params);
    return (last->kind == TYPES_TY_RECORD && selection_event_hands(attr, last->record))
           || last->kind == TYPES_TY_UNKNOWN;
}
