// contract/syntax/src/lib.rs
#include "syntax.h"

static const struct slice HOST_COMMANDS_1[] = {
    TEXT("blur"),
    TEXT("copyText"),
    TEXT("deliveryActivate"),
    TEXT("deliveryCheck"),
    TEXT("fastSeek"),
    TEXT("focus"),
    TEXT("format"),
    TEXT("haptic"),
    TEXT("motion"),
    TEXT("openURL"),
    TEXT("openWindow"),
    TEXT("showPane"),
    TEXT("hidePane"),
    TEXT("load"),
    TEXT("requestFullscreen"),
    TEXT("exitFullscreen"),
    TEXT("requestPictureInPicture"),
    TEXT("exitPictureInPicture"),
    TEXT("reload"),
    TEXT("navigate"),
    TEXT("traverseHistory"),
    TEXT("stopLoading"),
    TEXT("replyMessage"),
    TEXT("captureScreenshot"),
    TEXT("openDevTools"),
    TEXT("openFind"),
    TEXT("relaunch"),
    TEXT("removeAllRanges"),
    TEXT("selectText"),
    TEXT("setSelectionRange"),
    TEXT("setRangeText"),
    TEXT("setScheme"),
    TEXT("setLocale"),
    TEXT("setRootFontSize"),
    TEXT("setPageZoom"),
    TEXT("setMode"),
    TEXT("showPicker"),
    TEXT("startTrace_EXPERIMENTAL"),
    TEXT("stopTrace_EXPERIMENTAL"),
    TEXT("showModal"),
    TEXT("showPopover"),
    TEXT("hidePopover"),
    TEXT("togglePopover"),
    TEXT("share"),
    TEXT("saveFile"),
    TEXT("showOpenFilePicker"),
    TEXT("showDirectoryPicker"),
    TEXT("showSaveFilePicker"),
    TEXT("requestPermission"),
    TEXT("scrollIntoView"),
    TEXT("scrollBy"),
    TEXT("postMessage"),
    TEXT("sendGameMessage"),
    TEXT("preventDefault"),
    TEXT("stopPropagation"),
    TEXT("observe"),
    TEXT("observeAttributes"),
    TEXT("observeError"),
    TEXT("close"),
    TEXT("setWindowOpacity"),
    TEXT("hideWindow"),
    TEXT("playSound"),
    TEXT("playSounds"),
    TEXT("stopSounds"),
    TEXT("setSounds"),
    TEXT("requestMIDIAccess"),
    TEXT("sendMIDI"),
};
const struct slice_list HOST_COMMANDS = {(void *)HOST_COMMANDS_1, 67, 0};

// lib.rs:114-122
struct syntax_span syntax_span_at(uint32_t line, uint32_t col, uint32_t end_col, uint32_t source_id) {
    return (struct syntax_span){.line = line, .col = col, .end_col = end_col, .source_id = source_id};
}

// lib.rs:125-127
struct syntax_span syntax_span_point(uint32_t line, uint32_t col) {
    return syntax_span_at(line, col, col, 0);
}

// lib.rs:130-135
struct syntax_span syntax_span_token(struct syntax_span self) {
    self.expression = (struct u32_option){};
    return self;
}

// lib.rs:137-139
struct u32_u32_u32_u32_tuple syntax_span_coordinates(struct syntax_span self) {
    return (struct u32_u32_u32_u32_tuple){self.line, self.col, self.end_col, self.source_id};
}

// lib.rs:153-155
bool syntax_span_equal(struct syntax_span self, struct syntax_span other) {
    return u32_u32_u32_u32_tuple_equal(syntax_span_coordinates(self), syntax_span_coordinates(other));
}

// lib.rs:164-166
int syntax_span_compare(struct syntax_span self, struct syntax_span other) {
    return u32_u32_u32_u32_tuple_compare(syntax_span_coordinates(self), syntax_span_coordinates(other));
}

// lib.rs:175-177
void syntax_span_put(struct builder *b, struct syntax_span self) {
    put_format(b, "{}:{}", self.line, self.col);
}

// lib.rs:348-355
struct slice syntax_free_names(struct slice name, size_t index, bool (*taken)(void *context, struct slice),
                               void *context) {
    struct slice candidate = name;
    for (uint32_t n = 2;; n++) {
        if (!taken(context, candidate)) {
            if (!index)
                return candidate;
            index--;
        }
        candidate = format("{}{}", name, n);
    }
}

// lib.rs:359-390
void type_expr_put(struct builder *b, const struct type_expr *self) {
    switch (self->kind) {
    case TYPE_EXPR_ENUM:
        put(b, TEXT("enum<"));
        for (uint32_t i = 0; i < self->enum_.values.count; i++) {
            if (i)
                put(b, TEXT(", "));
            put_text_debug(b, self->enum_.values.at[i]);
        }
        put(b, TEXT(">"));
        return;
    case TYPE_EXPR_ID:
        put_format(b, "Id<{}", self->id.entity);
        if (self->id.carrier != ID_CARRIER_STRING) {
            put(b, TEXT(", "));
            id_carrier_put(b, self->id.carrier);
        }
        put(b, TEXT(">"));
        return;
    case TYPE_EXPR_NAMED:
        put(b, self->named.name);
        return;
    case TYPE_EXPR_OPTION:
        put(b, TEXT("option<"));
        type_expr_put(b, self->option.item);
        put(b, TEXT(">"));
        return;
    case TYPE_EXPR_LIST:
        type_expr_put(b, self->list.item);
        put(b, TEXT("[]"));
        return;
    case TYPE_EXPR_BOUNDED_LIST:
        type_expr_put(b, self->bounded_list.item);
        put_format(b, "[{}]", self->bounded_list.maximum);
        return;
    case TYPE_EXPR_ACTION: {
        if (!self->action.params.some) {
            put(b, TEXT("action"));
            return;
        }
        put(b, TEXT("action("));
        struct type_expr_list params = self->action.params.value;
        for (uint32_t i = 0; i < params.count; i++) {
            if (i)
                put(b, TEXT(", "));
            type_expr_put(b, &params.at[i]);
        }
        put(b, TEXT(")"));
        return;
    }
    case TYPE_EXPR_INFER:
        put(b, TEXT("_"));
        return;
    }
    UNREACHABLE("every type expression kind is handled above");
}

// lib.rs:400-409
struct slice syntax_typed_event(struct slice event, struct slice_option control) {
    if (slice_is(event, "selectionchange") && controls_edits_text(control))
        return TEXT("fieldselection");
    if (slice_is(event, "press") && control.some && slice_is(control.value, "selection"))
        return TEXT("selectionpress");
    if (slice_is(event, "navigate") && control.some && slice_in(control.value, "iframe", "iframe origins"))
        return TEXT("framenavigate");
    if (slice_is(event, "message") && control.some && slice_is(control.value, "iframe origins"))
        return TEXT("framemessage");
    if (slice_is(event, "load") && control.some && slice_is(control.value, "image"))
        return TEXT("imageload");
    return event;
}

// lib.rs:415-426
struct expr_ref_handler_switch_option_pair syntax_switched_handler(struct slice name,
                                                                   const struct expr *value) {
    struct expr_ref_handler_switch_option_pair unswitched = {value, {}};
    if (!slice_is(name, "pan") || value->kind != EXPR_TERNARY)
        return unswitched;
    const struct expr *yes = value->ternary.yes;
    const struct expr *no = value->ternary.no;
    if (yes->kind == EXPR_NONE && no->kind == EXPR_NONE)
        return unswitched;
    if (yes->kind == EXPR_NONE)
        return (struct expr_ref_handler_switch_option_pair){no, {true, {value->ternary.condition, true}}};
    if (no->kind == EXPR_NONE)
        return (struct expr_ref_handler_switch_option_pair){yes, {true, {value->ternary.condition, false}}};
    return unswitched;
}
