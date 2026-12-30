// Constants of files that have no other C of their own.
#include "plan-analysis.h"

// plan/analysis/src/activity.rs
static const struct slice ACTIVITY_FIELDS_1[] = {
    TEXT("activities"), TEXT("frequentPushesEnabled"), TEXT("linked"), TEXT("pushToStartActivities"),
    TEXT("pushToStartToken"),
};
const struct slice_list ACTIVITY_FIELDS = {(void *)ACTIVITY_FIELDS_1, 5, 0};

// plan/analysis/src/delivery.rs
static const struct slice DELIVERY_FIELDS_1[] = {
    TEXT("stream"), TEXT("seq"), TEXT("embeddedSeq"), TEXT("staged"), TEXT("production"), TEXT("sunset"),
    TEXT("interpreted"), TEXT("compatibilityId"), TEXT("version"), TEXT("buildNumber"),
};
const struct slice_list DELIVERY_FIELDS = {(void *)DELIVERY_FIELDS_1, 10, 0};

// plan/analysis/src/lib.rs
static const struct slice MIDI_FIELDS_1[] = {TEXT("state"), TEXT("inputs"), TEXT("outputs"), TEXT("sent")};
const struct slice_list MIDI_FIELDS = {(void *)MIDI_FIELDS_1, 4, 0};

// plan/analysis/src/lib.rs
static const struct slice TRANSPORT_FIELDS_1[] = {
    TEXT("state"), TEXT("reason"), TEXT("bpm"), TEXT("anchorAt"), TEXT("anchorBeat"), TEXT("clock"),
};
const struct slice_list TRANSPORT_FIELDS = {(void *)TRANSPORT_FIELDS_1, 6, 0};

// plan/analysis/src/viewport.rs
static const struct slice VIEWPORT_FIELDS_1[] = {
    TEXT("width"), TEXT("height"), TEXT("devicePixelRatio"), TEXT("safeAreaTop"), TEXT("safeAreaRight"),
    TEXT("safeAreaBottom"), TEXT("safeAreaLeft"), TEXT("segments"), TEXT("keyboardHeight"),
    TEXT("screenReader"), TEXT("prefersReducedMotion"), TEXT("prefersReducedTransparency"),
    TEXT("prefersContrast"), TEXT("differentiateWithoutColor"), TEXT("showBorders"),
    TEXT("prefersColorScheme"), TEXT("colorGamut"), TEXT("dynamicRange"), TEXT("displayMode"),
    TEXT("fullscreen"), TEXT("arrangementAvailable"), TEXT("devicePosture"),
    TEXT("horizontalViewportSegments"), TEXT("verticalViewportSegments"), TEXT("pointer"), TEXT("hover"),
    TEXT("anyPointer"), TEXT("anyHover"), TEXT("visualViewport"), TEXT("gpuTier"),
    TEXT("accessibilityTextSize"), TEXT("update"),
};
const struct slice_list VIEWPORT_FIELDS = {(void *)VIEWPORT_FIELDS_1, 32, 0};

// plan/analysis/src/viewport.rs
const struct viewport_fold VIEWPORT_FOLD_FLAT = {.posture = POSTURE_CONTINUOUS, .cols = 1, .rows = 1};

// plan/analysis/src/viewport.rs
const struct preferences PREFERENCES_NONE = {.screen_reader = {}, .reduced_motion = false, .reduced_transparency = false, .contrast = CONTRAST_NO_PREFERENCE, .differentiate_without_color = false, .show_borders = false, .dark = false, .pointer = POINTER_FINE, .hover = HOVER_HOVER, .gamut = GAMUT_SRGB, .high_dynamic_range = false, .display_mode = DISPLAY_MODE_STANDALONE, .bold_text = false, .update = UPDATE_FAST};
