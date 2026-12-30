// UIKit sources for a standalone plan or a plan with embedded SDK providers.
#include "ios-sdk-host.h"
#include "ios-features.h"
#include "ios-header.h"
#include "plist.h"
#include <stdlib.h>

static bool image_in_control(const struct plan *plan) {
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        EACH (id, mounts_mounts_ancestors(&mounts, node)) {
            uint8_t type = plan_node(plan, *id).node_type;
            if (type == GENERATED_NODE_TYPE_CONTROL || type == GENERATED_NODE_TYPE_PRESSABLE)
                return true;
        }
    }
    return false;
}

static bool field_events(const struct plan *plan) {
    bool group = ios_listens(plan, EVENT_KIND_FOCUSIN) || ios_listens(plan, EVENT_KIND_FOCUSOUT);
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
            continue;
        struct scene_kind_option kind = ios_native_kind(plan, node);
        if (kind.some && kind.value == SCENE_KIND_COLOR)
            continue;
        if (group || sites_handles(plan, node, EVENT_KIND_FOCUS) || sites_handles(plan, node, EVENT_KIND_BLUR))
            return true;
    }
    return false;
}

struct role_flags {
    bool landmarks, status;
};

static void name_role(void *context, struct slice text) {
    struct role_flags *roles = context;
    EACH (word, slice_split_ascii_whitespace(text)) {
        roles->landmarks |= slice_is_ignore_case(*word, "region");
        roles->status |= slice_is_ignore_case(*word, "alert") || slice_is_ignore_case(*word, "status");
    }
}

static struct role_flags role_flags(const struct plan *plan) {
    struct role_flags flags = {};
    EACH (b, plan->bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            && !code_closed_string_words(plan, *b, name_role, &flags))
            return (struct role_flags){true, true};
    return flags;
}

struct host_group {
    bool active;
    const char *flag, *sources;
};

struct host_files {
    struct builder ui, swift;
};

// Keep all makefile words in the catalogue. The plan only selects groups.
static void include_groups(struct host_files *files, const struct host_group *groups, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (!groups[i].active)
            continue;
        if (groups[i].flag)
            put_format(&files->ui, " {}", groups[i].flag);
        if (groups[i].sources)
            put_format(&files->swift, " {}", groups[i].sources);
    }
}

static void app_groups(struct host_files *files, struct ios_links h, bool observe) {
    const struct plan *plan = h.plan;
    struct role_flags roles = role_flags(plan);
    struct json apple = json_member(&h.manifest->json, TEXT("apple"));
    struct json cues = json_member(&apple, TEXT("haptics"));
    bool haptic_commands = ios_haptic_commands(&h);
    bool chrome = h.navigation && h.nav_chrome;
    bool reorder = h.gestures && (ios_listens(plan, EVENT_KIND_REORDERDROP)
        || ios_prop(plan, GENERATED_PROP_ID_REORDER_FOR) || ios_prop(plan, GENERATED_PROP_ID_REORDER_GROUP));
    bool dates = h.date_picker.day || h.date_picker.time || h.date_picker.date_time;
    bool policy = h.gestures || h.layout_pan.some || h.snap || (h.back_guards && !h.dialog_commands);
    bool owners = (h.navigation && h.owner.enabled) || h.dialog_owner;
    bool bands = h.owner.chain || h.owner.insets.reserved || h.owner.vertical_bar || h.owner.bar_width
        || h.owner.sidebar || h.owner.keyboard_guide;
    bool scopes = h.owner.search_controls && h.select_control;
    bool hide_panes = h.window_host && h.route_split && h.pane_choice;
    bool resize = false;
    EACH (split, plan->route_splits)
        resize |= h.window_host && split->max_pane > split->min_pane;
    const struct host_group groups[] = {
        {h.transport, "TRANSPORT", "transport/TransportHost"},
        {h.image_control_hit, "IMAGE_CONTROL_HIT", nullptr},
        {h.document_head, "DOCUMENT_HEAD", "swift/Head"},
        {roles.landmarks, "LANDMARKS", nullptr},
        {roles.status, "STATUS_ANNOUNCEMENTS", nullptr},
        {h.access_options, nullptr, "accessibility/AccessOptions"},
        {h.dialog_commands, "DIALOG_COMMANDS", nullptr},
        {h.back_guards && !h.dialog_commands, "BACK_GUARDS", nullptr},
        {h.dialog_owner, nullptr, "swift/DialogOwner"},
        {h.popover_side && h.alerts, nullptr, "swift/PopoverSide"},
        {h.popover_anchor && h.alerts, nullptr, "controls/PopoverAnchor"},
        {h.row_recycle, "REPORTS", "swift/Reports swift/RowRecycle"},
        {h.placement, nullptr, "list-placement/ListPlacement list-placement/AppliedPlacement"},
        {h.pinned_headers, nullptr, "swift/SectionHeaders list-placement/SectionPinning"},
        {h.grouped_rows, nullptr, "swift/GroupedLines list-placement/GroupedTitle"},
        {h.swipe_actions, nullptr, "list-placement/SwipeRow swift/SwipeActions"},
        {h.delete_rows, nullptr, "swift/DeleteDismissal"},
        {h.refresh, nullptr, "refresh/RefreshHost"},
        {h.snap, "SNAP", "swift/Snap swift/SnapRests"},
        {policy, nullptr, "swift/GestureScroll"},
        {h.layout_pan.some && h.layout_pan.axis, nullptr, "transform/AxisLayoutPan"},
        {h.layout_pan.some && h.layout_pan.selection, nullptr, "transform/PanSelection"},
        {h.hover, "HOVER", "hover/Hover hover/HoverBox"},
        {h.context_events, nullptr, "swift/ContextClick"},
        {h.context_events && h.gestures, nullptr, "motion/OwnHold"},
        {h.gestures, nullptr, "motion/GestureEvents swift/GestureBridge"},
        {h.gestures && !reorder, nullptr, "motion/NoReorder"},
        {reorder, nullptr, "motion/AppleReorder motion/ReorderGesture"},
        {h.gestures && !h.accessibility, nullptr, "accessibility/ElementActions"},
        {h.gestures || h.press_haptics || haptic_commands, nullptr, "haptics/HapticFeedback"},
        {h.press_haptics, nullptr, "haptics/PressFeedback"},
        {haptic_commands, nullptr, "haptics/HapticCommands"},
        {cues.kind == JSON_OBJECT && cues.object.count, nullptr, "haptics/PatternPlayback"},
        {h.visual_effects, "VISUAL_STYLE", "swift/NativeAppearance"},
        {h.material, nullptr, "glass/GlassHost"},
        {!h.button && (h.material || (h.radio_segments && h.window_tint)), nullptr, "glass/ButtonConfiguration"},
        {h.progressive_blur, nullptr, "glass/ProgressiveBlur"},
        {h.group_opacity, nullptr, "shadow/GroupOpacity"},
        {h.box_shadow, nullptr, "shadow/BoxShadowHost"},
        {h.alpha_shadow, nullptr, "shadow/AlphaShadows"},
        {h.transform, nullptr, "transform/TransformHost"},
        {h.transform || h.vector_motion, nullptr, "transform/TransitionTiming"},
        {h.motion, nullptr, "motion/KeyframeTracks motion/MotionHost motion/MotionKeyframes"},
        {h.motion && h.group_opacity, nullptr, "motion/GroupedMotion"},
        {h.motion && h.box_shadow, nullptr, "motion/ShadowExit"},
        {h.keyframe_shadows, nullptr, "motion/ShadowKeyframes"},
        {h.scroll_timelines, nullptr, "motion/ScrollTimelines"},
        {h.drag_timelines, nullptr, "motion/DragTimeline"},
        {h.scroll_edge, nullptr, "scroll-edge/ScrollEdgeHost"},
        {h.colour_scopes, "COLOUR_SCOPES", "swift/ColourScopes"},
        {h.background_layers, nullptr, "gradient/BackgroundLayers"},
        {h.vectors, "VECTORS", "vectors/Host"},
        {h.vector_motion, "VECTOR_MOTION", "vectors/Timing"},
        {h.vector_loops, "VECTOR_LOOPS", nullptr},
        {h.tier2_text, nullptr, "selection/GlyphLayout selection/GlyphInks swift/GlyphTextView"},
        {h.typography && select_markdown(plan), nullptr, "scene/MarkdownWire fonts/MarkdownText"},
        {h.typography && select_text_language(plan), nullptr, "fonts/TextLanguage swift/LabelLanguage"},
        {h.font_lines, nullptr, "fonts/NormalBox fonts/NormalLine"},
        {h.line_room, nullptr, "fonts/LineRoom"},
        {chrome, "NAV_CHROME", "swift/Chrome"},
        {chrome && h.chrome_badges, nullptr, "swift/ChromeBadge"},
        {chrome && h.chrome_readouts, nullptr, "swift/ChromeReadout"},
        {bands, nullptr, "swift/SessionChain"},
        {h.owner.insets.reserved, nullptr, "panes/ReservedRegions"},
        {h.navigation && h.owner.enabled, nullptr, "swift/ContentOwners"},
        {h.navigation && h.owner.enabled && h.owner.bar_width, nullptr, "panes/AdjacentBar"},
        {h.navigation && h.owner.enabled && h.owner.sidebar, nullptr, "panes/TabSidebar"},
        {owners, nullptr, "swift/ControllerSample"},
        {owners && h.first_section_top, nullptr, "swift/ControllerBar"},
        {owners && bands, nullptr, "swift/NativeChain"},
        {h.owner.owner_keyboard && !h.field, nullptr, "keyboard/KeyboardHost"},
        {h.fold_env, nullptr, "fold/FoldHost fold/$(IOS_FOLD)"},
        {h.native_tab_bar, nullptr, "tabs/TabBarHost"},
        {h.remote_tab_icons, nullptr, "tabs/TabPhotos"},
        {h.route_split, nullptr, "panes/SplitHost"},
        {h.window_host && (h.owner.inspector || resize || hide_panes), nullptr, "panes/Inspector"},
        {resize, nullptr, "panes/SplitResize"},
        {hide_panes, nullptr, "panes/PaneChoice"},
        {h.header_search, nullptr, "search/HeaderSearch search/SearchFont"},
        {h.header_search && h.owner.search_controls, nullptr, "controls/SearchControls"},
        {h.header_search && h.owner.search_detail, nullptr, "search/SearchResults"},
        {h.header_search && scopes, nullptr, "controls/HeaderScopes"},
        {scopes, nullptr, "scene/SearchOptions controls/SearchSegments"},
        {h.search_field, nullptr, "search/SearchField"},
        {h.search_field && h.padded_fields, nullptr, "search/InsetSearchTextField"},
        {h.padded_fields, nullptr, "swift/InsetTextField"},
        {h.field_length, nullptr, "controls/FieldLength"},
        {h.textarea, nullptr, "swift/TextArea"},
        {h.spaced_fields, nullptr, "swift/FieldSpacing"},
        {h.growing_textarea, nullptr, "swift/GrowingTextArea"},
        {h.field_selection, nullptr, "swift/TextAreaSelection"},
        {h.field_decorations, nullptr, "controls/DecoratedTextArea"},
        {observe, nullptr, "swift/FieldEvents"},
        {h.field_keys, "FIELD_KEYS", "keyboard/FieldKeys"},
        {h.field_keys && h.key_releases, nullptr, "keyboard/KeyRelease"},
        {h.key_surface, nullptr, "keyboard/KeySurface swift/TakeFocus"},
        {h.field_atoms, nullptr, "fonts/FieldAtoms selection/AtomTextArea"},
        {h.field_presses, nullptr, "fonts/FieldPress selection/PressTextArea"},
        {h.selection_actions, nullptr, "scene/ActionButtons selection/SelectionActions"},
        {h.paste, nullptr, "scene/PasteOrder paste/PasteReport"},
        {h.paste_html, nullptr, "scene/PasteHTML"},
        {h.paste && !h.paste_html, nullptr, "scene/PastePlain"},
        {h.paste && h.textarea, nullptr, "paste/AreaPaste"},
        {h.select_control, "SELECT_CONTROL", "swift/Select"},
        {h.switch_control, nullptr, "swift/Switch controls/SwitchSurround"},
        {h.control_label, nullptr, "controls/ControlLabel"},
        {h.radio_segments, nullptr, "controls/RepeatTap controls/RadioSegments"},
        {h.slider || h.stepper, nullptr, "swift/RangeSteps"},
        {h.slider, nullptr, "swift/Slider"},
        {h.stepper, nullptr, "swift/Stepper"},
        {dates || h.color_well || h.file_picker, nullptr, "swift/PickerButton"},
        {dates, nullptr, "scene/PickerValue"},
        {h.date_picker.day, nullptr, "swift/DatePicker"},
        {h.date_picker.time || h.date_picker.date_time, nullptr, "swift/TimePicker"},
        {h.date_picker.date_time, nullptr, "swift/DateTimePicker"},
        {h.color_well, nullptr, "scene/ColorChoice swift/ColorWell"},
        {h.file_picker, nullptr, "scene/PickedFiles swift/FilePicker"},
    };
    include_groups(files, groups, sizeof groups / sizeof *groups);
}

static bool host_sources(struct slice app, const struct plan *plan, struct builder *sdk,
                         struct slice *error, bool automatic) {
    struct manifest manifest;
    TRY(manifest_read(app, &manifest, error));
    const char *root = getenv("EXACT_ROOT");
    struct slice profile = automatic ? TEXT("auto") : TEXT("sdk");
    struct ios_links h = {
        .plan = plan, .app = app, .manifest = &manifest, .error = error,
        .root = root ? slice_of(root) : TEXT("."), .name = profile,
        .flags = TEXTS(profile, TEXT("core"), TEXT("ios"), TEXT("OBSERVATION")),
    };
    h.tier2_text = automatic && tier2_needs_tier2_text(plan);
    TRY(ios_features(&h));
    if (automatic) {
        h.custom_fonts |= apple_font_paths(plan, app).count != 0;
        h.transport = plan->fetches.count || plan->mutations.count;
        h.image_control_hit = h.images && image_in_control(plan);
    }
    bool observe = automatic && h.field && field_events(plan);
    bool native_input = (h.native_input && (!automatic || h.captured_shown))
        || (automatic && (observe || h.owner.scroll_drag_start || h.access_focus));
    const struct host_group groups[] = {
        {h.heading, "HEADING", "swift/Heading"},
        {h.appearance, "APPEARANCE", "swift/Style"},
        {h.button, "BUTTON", "glass/ButtonConfiguration swift/BoxlessControl swift/ButtonCaption swift/Button"},
        {h.button || h.field || h.hrefs || h.window_tint || (automatic && h.gestures), nullptr, "swift/Control"},
        {h.text_styles, "TEXT_STYLES", "swift/TextStyle swift/TextMeasurement swift/FittingWidth"},
        {h.text_styles && !h.typography, nullptr, "swift/TextMeasureLabel"},
        {h.typography, "TYPOGRAPHY", "swift/TextMeasureTypography swift/Typography"},
        {h.custom_fonts, nullptr, "fonts/FontsHost"},
        {h.test_identifiers, "TEST_IDENTIFIERS", "accessibility/TestIdentifiers"},
        {h.clock, "CLOCK", "swift/Wake"},
        {h.captured, "CAPTURED_SESSION", nullptr},
        {h.captured_clock, "CAPTURED_CLOCK", nullptr},
        {h.captured_shown, "CAPTURED_SHOWN", nullptr},
        {h.native_hints, "NATIVE_HINTS", nullptr},
        {native_input, nullptr, "swift/NativeInput"},
        {h.viewport, "VIEWPORT", "swift/Viewport"},
        {h.audio, nullptr, "video/Audio video/AudioPlayer"},
        {h.audio && !h.images, nullptr, "image-pipeline/ExactAppFiles"},
        {h.playback.audio_reports, nullptr, "video/AudioReports"},
        {h.playback.audio_level, nullptr, "video/AudioLevel"},
        {h.scroll, "SCROLL", nullptr},
        {h.scroll_touch, nullptr, "swift/ScrollTouch"},
        {h.scroll_touch && h.button, nullptr, "swift/ScrollButton"},
        {h.navigation, "NAVIGATION", nullptr},
        {h.back_history, nullptr, "swift/HistoryPop"},
        {h.hrefs, "HREFS", "controls/LinkFeedbackControl swift/Href"},
        {h.accessibility, "ACCESSIBILITY", "accessibility/Accessibility"},
        {h.image_accessibility_acceptance, "ACCEPTANCE", "tool/tests/images/MixedChecks"},
        {h.images, "IMAGES", nullptr},
        {h.image_events.load || h.image_events.error, nullptr, "swift/ImageLoad"},
        {h.field, "FIELD", "swift/Field keyboard/LeavingField keyboard/KeyboardHost"},
        {h.field_input, "FIELD_INPUT", nullptr},
        {h.field_policy, "FIELD_POLICY", nullptr},
        {h.field_submit, nullptr, "swift/FieldSubmit"},
        {h.alerts, "ALERTS", "swift/Dialogs swift/AlertUpdate"},
        {h.app_modules, "APP_MODULES", nullptr},
    };
    struct host_files files = {};
    include_groups(&files, groups, sizeof groups / sizeof *groups);
    if (automatic)
        app_groups(&files, h, observe);
    put_format(sdk, "IOS_SDK_UI :={}\nIOS_SDK_SWIFT :={}\n", built(&files.ui), built(&files.swift));
    if (automatic) {
        put_text(sdk, "IOS_AUTO_CPP :=");
        if (h.gestures)
            put_text(sdk, " -DAPPLE_SESSION_GESTURES=1");
        if (h.wall_clock)
            put_text(sdk, " -DEXACT_WALL_CLOCK=1");
        put_text(sdk, "\n");
        if (h.tier2_text)
            put_text(sdk, "IOS_AUTO_TIER2 := 1\n");
    }
    return true;
}

bool ios_sdk_host(struct slice app, const struct plan *plan, struct builder *sdk, struct slice *error) {
    return host_sources(app, plan, sdk, error, false);
}

bool ios_app_host(struct slice app, const struct plan *plan, struct builder *sdk, struct slice *error) {
    return host_sources(app, plan, sdk, error, true);
}
