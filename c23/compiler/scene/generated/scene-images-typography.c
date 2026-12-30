// exact-scene/out/scene-images-typography.rs
#include "../scene.h"

const uint32_t SCENE_ENTRY_PRESENTER_LIVE = (1 << 30);


// scene-images-typography.rs:123-123
struct slice scene_role_name(enum scene_role self) {
    return scene_spelling(SCENE_ROLE_SPELLINGS, (uint32_t)self);
}

// scene-images-typography.rs:125-216
struct scene_role_option scene_role_of(uint32_t value) {
    if (value > SCENE_ROLE_TREEITEM)
        return (struct scene_role_option){};
    return (struct scene_role_option){true, (enum scene_role)value};
}

// scene-images-typography.rs:256-256
struct slice host_name(enum host self) {
    return scene_spelling(HOST_SPELLINGS, (uint32_t)self);
}

// scene-images-typography.rs:300-300
struct slice scene_kind_name(enum scene_kind self) {
    return scene_spelling(SCENE_KIND_SPELLINGS, (uint32_t)self);
}

// scene-images-typography.rs:302-329
struct scene_kind_option scene_kind_of(uint32_t value) {
    if (value > SCENE_KIND_HEAD)
        return (struct scene_kind_option){};
    return (struct scene_kind_option){true, (enum scene_kind)value};
}

// The names of the tables, in the order of their numbers.
static const char *const TABLE_NAMES[] = {
    "Node",
    "Text",
    "Label",
    "Authored",
    "Font",
    "Slop",
    "Entry",
    "Site",
    "Paint",
    "PaintOrder",
    "TextColour",
    "ClipRect",
    "Heading",
    "TextStyle",
#if EXACT_CANVAS_IMAGES
    "ImageSource",
    "ImageStyle",
#endif
#if EXACT_NATIVE
    "FieldHints",
    "Dialog",
    "DialogPart",
    "Invocation",
    "Effect",
    "SnapPort",
    "SnapArea",
    "Href",
    "Gesture",
    "Reorder",
    "Chrome",
    "ChromeItem",
    "ViewportFit",
    "Covered",
    "VideoMedia",
    "NativeViewData",
    "Material",
    "TabBar",
    "TabBarAccessory",
    "TabBarItem",
    "BoxShadow",
    "Transform",
    "MenuCommand",
    "FormControl",
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    "Shortcut",
#endif
#if EXACT_NATIVE
    "ContextMenu",
#endif
#if EXACT_SCENE_ADMISSION
    "DocumentTitle",
    "ColourScope",
#endif
#if EXACT_VECTORS
    "VectorPaint",
#endif
    "ScrollExtent",
#if EXACT_TIER2_TEXT
    "GlyphLines",
#endif
#if EXACT_NATIVE
    "FieldInsets",
    "WebViewSource",
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    "AdvisoryTitle",
#endif
#if EXACT_NATIVE
    "PointerTarget",
    "DragOffer",
    "DropTarget",
    "PressCue",
    "ForegroundBlur",
    "ScrollEdge",
    "Refresh",
    "PressFeedback",
    "KeyframeAnim",
    "LinearGradient",
    "TextSelection",
    "KeyboardHints",
    "ScrollPlacement",
#endif
    "BorderPattern",
#if EXACT_NATIVE
    "SystemBars",
    "ScrollPolicy",
    "ViewMargins",
    "ControllerMargins",
    "ScrollPosition",
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    "MarkdownRuns",
#endif
#if EXACT_AUDIO
    "AudioPlayback",
#endif
#if EXACT_HATCHES
    "Hatch",
#endif
#if EXACT_NATIVE
    "ParagraphLinks",
    "ButtonFace",
#endif
#if EXACT_FIELD_DECORATIONS
    "FieldDecorations",
#endif
#if EXACT_NATIVE
    "RouteSource",
    "AccessActions",
    "AccessDetails",
#endif
#if EXACT_ACCESS_SETS
    "AccessSet",
#endif
#if EXACT_SCENE_COLOURS
    "ColourRoles",
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    "RowTemplate",
    "RuntimeVector",
    "VectorHitTarget",
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    "TextLanguage",
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    "ScrollClip",
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    "HoverFeedback",
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    "ScrollZoom",
#endif
};

// scene-images-typography.rs:424-424
struct slice scene_table_name(enum scene_table self) {
    return slice_of(TABLE_NAMES[self]);
}

// scene-images-typography.rs:426-510
struct scene_table_option scene_table_of(uint32_t value) {
    if (value >= sizeof TABLE_NAMES / sizeof *TABLE_NAMES)
        return (struct scene_table_option){};
    return (struct scene_table_option){true, (enum scene_table)value};
}

// scene-images-typography.rs:528-533
struct scene_phase_option scene_phase_of(uint32_t value) {
    if (value > SCENE_PHASE_COMPLETED)
        return (struct scene_phase_option){};
    return (struct scene_phase_option){true, (enum scene_phase)value};
}

// scene-images-typography.rs:554-562
struct scene_observed_option scene_observed_of(uint32_t value) {
    if (value > SCENE_OBSERVED_PLACEMENT)
        return (struct scene_observed_option){};
    return (struct scene_observed_option){true, (enum scene_observed)value};
}

#if EXACT_SCENE_COLOURS
// scene-images-typography.rs:622-668
struct colour_role_option colour_role_of(uint32_t value) {
    if (value > COLOUR_ROLE_SYMBOL)
        return (struct colour_role_option){};
    return (struct colour_role_option){true, (enum colour_role)value};
}
#endif

// scene-images-typography.rs:774-781
struct kernel_border_style_option kernel_border_style_of(uint32_t value) {
    if (value > KERNEL_BORDER_STYLE_DASHED)
        return (struct kernel_border_style_option){};
    return (struct kernel_border_style_option){true, (enum kernel_border_style)value};
}

#if EXACT_NATIVE
// scene-images-typography.rs:922-922
bool scene_is_zero(uint32_t n) {
    return n == 0;
}

// scene-images-typography.rs:1002-1070
struct native_event_option native_event_of(uint32_t value) {
    // Values 42 and 43 are no event.
    if (value == 42 || value == 43 || value > NATIVE_EVENT_ACCESSIBILITY_FOCUS)
        return (struct native_event_option){};
    return (struct native_event_option){true, (enum native_event)value};
}

// scene-images-typography.rs:1072-1072
uint32_t scene_dialog_command(enum dialog_action action) {
    switch (action) {
    case DIALOG_ACTION_SHOW_MODAL:
        return 1;
    case DIALOG_ACTION_CLOSE:
        return 2;
    case DIALOG_ACTION_SHOW:
        return 4;
    case DIALOG_ACTION_HIDE:
        return 5;
    case DIALOG_ACTION_TOGGLE:
        return 6;
    }
    UNREACHABLE("dialog action without a command");
}

// scene-images-typography.rs:1073-1073
bool scene_native_command(struct slice value, uint32_t *out, struct slice *error) {
    struct slice lower = slice_ascii_lower(value);
    if (slice_is(lower, "close")) {
        *out = 2;
    } else if (slice_is(lower, "hide-popover")) {
        *out = 5;
    } else if (slice_is(lower, "request-close")) {
        *out = 3;
    } else if (slice_is(lower, "show-modal")) {
        *out = 1;
    } else if (slice_is(lower, "show-popover")) {
        *out = 4;
    } else if (slice_is(lower, "toggle-popover")) {
        *out = 6;
    } else {
        *error = format("command `{}` has no native presentation; use show-modal, close, request-close or a "
                        "popover command",
                        value);
        return false;
    }
    return true;
}

// scene-images-typography.rs:1074-1078
bool scene_field_capitalization(struct slice value, uint32_t *out, struct slice *error) {
    if (slice_in(value, "none", "off")) {
        *out = 0;
    } else if (slice_in(value, "sentences", "on")) {
        *out = 1;
    } else if (slice_is(value, "words")) {
        *out = 2;
    } else if (slice_is(value, "characters")) {
        *out = 3;
    } else {
        *error =
            format("capitalization `{}` has no UIKit meaning; use a token in scene/tables/scene.json", value);
        return false;
    }
    return true;
}
#endif

// The autofill tokens with the values 1 to 38, in order; `on` and `off` are 0.
static const struct slice CONTENT_NAMES[] = {TEXT("name"),
                                             TEXT("honorific-prefix"),
                                             TEXT("given-name"),
                                             TEXT("additional-name"),
                                             TEXT("family-name"),
                                             TEXT("honorific-suffix"),
                                             TEXT("nickname"),
                                             TEXT("organization-title"),
                                             TEXT("organization"),
                                             TEXT("username"),
                                             TEXT("current-password"),
                                             TEXT("new-password"),
                                             TEXT("one-time-code"),
                                             TEXT("street-address"),
                                             TEXT("address-line1"),
                                             TEXT("address-line2"),
                                             TEXT("address-level3"),
                                             TEXT("address-level2"),
                                             TEXT("address-level1"),
                                             TEXT("country-name"),
                                             TEXT("postal-code"),
                                             TEXT("cc-name"),
                                             TEXT("cc-given-name"),
                                             TEXT("cc-additional-name"),
                                             TEXT("cc-family-name"),
                                             TEXT("cc-number"),
                                             TEXT("cc-exp"),
                                             TEXT("cc-exp-month"),
                                             TEXT("cc-exp-year"),
                                             TEXT("cc-csc"),
                                             TEXT("cc-type"),
                                             TEXT("bday"),
                                             TEXT("bday-day"),
                                             TEXT("bday-month"),
                                             TEXT("bday-year"),
                                             TEXT("tel"),
                                             TEXT("email"),
                                             TEXT("url")};

#if EXACT_NATIVE
// scene-images-typography.rs:1079-1118
bool scene_field_content(struct slice value, uint32_t *out, struct slice *error) {
    if (slice_in(value, "on", "off")) {
        *out = 0;
        return true;
    }
    for (size_t i = 0; i < sizeof CONTENT_NAMES / sizeof *CONTENT_NAMES; i++) {
        if (slice_equal(value, CONTENT_NAMES[i])) {
            *out = (uint32_t)i + 1;
            return true;
        }
    }
    *error = format("content `{}` has no UIKit meaning; use a token in scene/tables/scene.json", value);
    return false;
}
#endif
