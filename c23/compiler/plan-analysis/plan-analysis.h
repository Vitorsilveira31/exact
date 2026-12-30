// Zero-kernel static plan scanners and capability tables (LLP 1230 D2).
#ifndef COMPILER_PLAN_ANALYSIS_H
#define COMPILER_PLAN_ANALYSIS_H
#include "../seam/seam.h"

enum authority_kind : uint8_t {
    AUTHORITY_KIND_PRODUCTION,
};

// Unforgeable proof of whether the host binary links a development link unit (LLP 1193 D3).
// Production builds omit the `dev-authority` feature and cannot construct a development
// authority.
struct build_authority {
    enum authority_kind value;
};

// One device a grant can name, and what each host calls it.
struct device_device {
    // The web Permissions Registry name where one exists; a name the web lacks is a declared
    // deviation (`web` is then `None`).
    struct slice name;
    // iOS `Info.plist` usage keys, each given the purpose text.
    struct slice_list ios;
    // Usage keys written only if the app gives a text. The system asks for some of the APIs
    // that the row admits, or apps with the grant already build without the text.
    struct slice_list ios_optional;
    // The same for macOS. The text brings `hardened` with it.
    struct slice_list macos_optional;
    // iOS `Info.plist` keys set to true.
    struct slice_list ios_flags;
    // Android's permissions (`<uses-permission>`): the runtime ones a module asks for in one
    // request (LLP 1133.002 D6), and the normal ones granted at install (a foreground
    // service's, LLP 1133.033 D16). One the platform retired at an API level is written
    // `<name> maxSdkVersion=<level>`, which the manifest declares as `android:maxSdkVersion`
    // (LLP 1133.019 D4).
    struct slice_list android;
    // Android permissions derived beside `android` only where the app uses a module name that
    // writes under the line (`"writes": true` in its declaration; LLP 1133.018 D11:
    // `WRITE_CALENDAR` for `saveEvent`).
    struct slice_list android_writes;
    // macOS `Info.plist` usage keys.
    struct slice_list macos;
    // The macOS hardened-runtime entitlement: without it a notarised build is silently
    // refused, whatever `Info.plist` says.
    struct slice_option hardened;
    // macOS signing entitlements only a provisioning profile authorizes (Apple TN3125), apart
    // from `hardened`, which any signature carries: the Mac build signs them under a profile
    // that allows them, and without one signs none (`host/apple/presence.mjs`,
    // `macProvisioning`).
    struct slice_list macos_profile;
    // The web `Permissions-Policy` feature, where the feature is policy-controlled.
    struct slice_option web;
    // Further `Permissions-Policy` features the row turns on beside `web`: motion's three
    // sensors are three features (LLP 1133.013 D11).
    struct slice_list policy;
    // iOS signing entitlements the device needs beside its usage strings (LLP 1069.008.000
    // D2): HealthKit authorizes nothing without its own.
    struct slice_list ios_entitlements;
    // The value of each of `ios_entitlements` that is no boolean, by name: NFC's
    // reader-session formats are an array (LLP 1133.035 D16 item 2).
    struct slice_slice_list_pair_list ios_entitlement_values;
    // A usage key written with this row's text when no granted row writes it (LLP
    // 1069.008.000 D1): App Store Connect wants both HealthKit keys beside the entitlement,
    // and iOS shows only the prompt an app asks for.
    struct slice_option companion;
    // Whether the row applies on tvOS, which bakes the iOS plan (D5).
    bool tvos;
    // An app granting it keeps no answers across launches (D7): its data must not sit in
    // `exact.kept.*` outside the platform's protection.
    bool keeps_no_answers;
    // The row this one asks for less of (a declared deviation, as `geolocation-approximate`
    // is of `geolocation`, LLP 1133.002 D7): an app grants one or the other, never both
    // (`grant-twice`).
    struct slice_option narrows;
    // A row the platforms will not give beside this one (D13: no region is watched under
    // approximate location): refused together (`grant-conflict`).
    struct slice_option conflicts;
    // Whether the line names a purpose: false for a row no platform asks the person about,
    // written `device.<name>` alone (LLP 1133.017 D14).
    bool purpose;
    // iOS `UIBackgroundModes` entries the row needs (LLP 1069.008 D4).
    struct slice_list ios_modes;
    // The `BGTaskScheduler` identifiers the row permits, each after the bundle id and a dot
    // in `BGTaskSchedulerPermittedIdentifiers`.
    struct slice_list ios_tasks;
    // The row another must stand beside (`grant-needs`, LLP 1133.033 D3): a capture in the
    // background is a capture first, and background location is asked of an app with
    // foreground location (LLP 1133.021 D13).
    struct slice_option needs;
    // The Android reader's foreground services the row declares in the manifest, each
    // `<kind>:<type>` (`capture:microphone`; LLP 1133.033 D2): a kind's `<service>` is
    // declared with every type its rows give it, so a later row adds a type to a kind (LLP
    // 1133.032 D11 item 3).
    struct slice_list android_services;
    // Android hardware features the row declares, each written `<uses-feature
    // android:name="android.hardware.<name>" android:required="false"/>` so a store still
    // offers the app to a device without it (LLP 1133.037 D17: `usb.host`).
    struct slice_list android_features;
};

// The Device Posture API's postures: `folded` while the device forms an angle short of flat (a
// hinge partially open), `continuous` otherwise — flat, closed on one panel, or a device with no
// fold (LLP 1078 D1).
enum posture : uint8_t {
    // `continuous`.
    POSTURE_CONTINUOUS,
    // `folded`.
    POSTURE_FOLDED,
};

// `device-posture` and the viewport segment counts (Media Queries 5's
// `horizontal-viewport-segments` and `vertical-viewport-segments`), as `exactViewport()` answers
// them (LLP 1078 D1, D2). The kernel also supplies their rectangles to `segments` and CSS `env()`
// lengths.
struct viewport_fold {
    // `devicePosture`.
    enum posture posture;
    // `horizontalViewportSegments`: columns of segments, at least 1.
    uint32_t cols;
    // `verticalViewportSegments`: rows of segments, at least 1.
    uint32_t rows;
};

// CSS's `prefers-contrast` values (Media Queries 5 §11.3).
enum contrast : uint8_t {
    // `no-preference`.
    CONTRAST_NO_PREFERENCE,
    // `more`.
    CONTRAST_MORE,
    // `less`.
    CONTRAST_LESS,
    // `custom`: a specific set of colours the user chose.
    CONTRAST_CUSTOM,
};

// CSS's `pointer` values (Media Queries 4 §7.1): a mouse is `fine`, a finger `coarse`, a TV
// remote's D-pad `none`.
enum pointer : uint8_t {
    // `fine`.
    POINTER_FINE,
    // `coarse`.
    POINTER_COARSE,
    // `none`.
    POINTER_NONE,
};

// CSS's `hover` values (Media Queries 4 §7.2).
enum hover : uint8_t {
    // `hover`.
    HOVER_HOVER,
    // `none`.
    HOVER_NONE,
};

// Media Queries 5's `color-gamut` values.
enum gamut : uint8_t {
    // `srgb`, and what a host that reads nothing says.
    GAMUT_SRGB,
    // `p3`.
    GAMUT_P3,
    // `rec2020`.
    GAMUT_REC2020,
};

// CSS's `display-mode`, including the Window Controls Overlay extension. Native windows default
// to `standalone`; the web reports its media query.
enum display_mode : uint8_t {
    // `standalone`.
    DISPLAY_MODE_STANDALONE = 0,
    // `browser`.
    DISPLAY_MODE_BROWSER = 1,
    // `fullscreen`.
    DISPLAY_MODE_FULLSCREEN = 2,
    // `minimal-ui`.
    DISPLAY_MODE_MINIMAL_UI = 3,
    // `window-controls-overlay`.
    DISPLAY_MODE_WINDOW_CONTROLS_OVERLAY = 4,
    // `picture-in-picture`.
    DISPLAY_MODE_PICTURE_IN_PICTURE = 5,
    // `tabbed`.
    DISPLAY_MODE_TABBED = 6,
};

// Media Queries 4's `update` values (§6.4): how often the output device can change what it shows.
// A screen is `fast`; output that cannot change once written, the terminal's print mode, is
// `none` (LLP 1101.003 D6).
enum update : uint8_t {
    // `fast`, and what a host that reports nothing says.
    UPDATE_FAST,
    // `slow`.
    UPDATE_SLOW,
    // `none`.
    UPDATE_NONE,
};

// CSS's user-preference media features (Media Queries 5 §11) a host reads from the platform:
// `prefers-reduced-motion: reduce`, `prefers-reduced-transparency: reduce`, `prefers-contrast`
// and `prefers-color-scheme`. The runner has no policy of its own (`rules/DEFERRED.md` §Motion):
// the app reads these and chooses. @ref LLP 1061 D5; LLP 1069.000 D1
struct preferences {
    // Absent when the host cannot report screen reader status.
    struct bool_option screen_reader;
    // The user asked for less motion.
    bool reduced_motion;
    // The user asked for less transparency (materials, blur).
    bool reduced_transparency;
    // `prefers-contrast`: `more` and `less` as read; both at once is `custom`.
    enum contrast contrast;
    // The user needs more than a colour to tell things apart.
    bool differentiate_without_color;
    // The user wants controls and groups to have a visible edge.
    bool show_borders;
    // `prefers-color-scheme: dark` — the system's scheme, beneath any `setScheme` the app
    // chose (LLP 1034 D3).
    bool dark;
    // `pointer`: the primary input's pointing accuracy.
    enum pointer pointer;
    // `hover`: whether the primary input can hover.
    enum hover hover;
    // `color-gamut`: the widest of `srgb`, `p3`, `rec2020` the display covers (Media Queries
    // 5 §6.4; LLP 1100 D9).
    enum gamut gamut;
    // `dynamic-range: high` (Media Queries 5 §6.5; LLP 1100 D9). `video-dynamic-range` is the
    // same on every host Exact has.
    bool high_dynamic_range;
    // The window's presentation, CSS's `display-mode` media feature.
    enum display_mode display_mode;
    // Bold Text is on (LLP 1115.000 D12.3): no media feature, the kernel's, which weights the
    // system font (`Kernel::set_bold_text`).
    bool bold_text;
    // `update`: how often the output can change once shown.
    enum update update;
};

struct opcode_viewport_reads_constant_pair_list {
    struct opcode_viewport_reads_constant_pair *at;
    uint32_t count, room;
};

enum viewport_reads_read_kind : uint8_t {
    VIEWPORT_READS_READ_COMPARED,
    VIEWPORT_READS_READ_WHOLE,
};
// How the plan reads one fact.
struct viewport_reads_read {
    enum viewport_reads_read_kind kind;
    union {
        // Only compared with constants: these comparisons, `fact <op> value`.
        struct opcode_viewport_reads_constant_pair_list compared;
    };
};

enum viewport_reads_constant_kind : uint8_t {
    VIEWPORT_READS_CONSTANT_NUMBER,
    VIEWPORT_READS_CONSTANT_STR,
    VIEWPORT_READS_CONSTANT_BOOL,
};
// A constant a fact is compared with.
struct viewport_reads_constant {
    enum viewport_reads_constant_kind kind;
    union {
        // A number (a size).
        double number;
        // A keyword (`"dark"`, `"coarse"`).
        struct slice str;
        // A boolean preference.
        bool bool_;
    };
};

struct device_device_list {
    struct device_device *at;
    uint32_t count, room;
};

struct opcode_viewport_reads_constant_pair {
    enum opcode first;
    struct viewport_reads_constant second;
};

#include "support.h"

// ---- plan/analysis/src/activity.rs -------------------------------------------------------------

// The fields of `exactActivities()`.
extern const struct slice_list ACTIVITY_FIELDS;
// ---- plan/analysis/src/canvas_performance.rs ---------------------------------------------------

// Runner-owned source, taking one literal surface name.
#define CANVAS_PERFORMANCE_SOURCE TEXT("exactCanvasPerformance")
// Maximum UTF-8 snapshot size; the GPU module applies the same bound.
enum : size_t { CANVAS_PERFORMANCE_MAX_BYTES = 16384 };
// ---- plan/analysis/src/delivery.rs -------------------------------------------------------------

// The source name a Contract app declares to read these facts: `resource delivery =
// exactDelivery()`. LLP 1030 D7 spells the resource `delivery` and its commands
// `delivery.check`/`delivery.activate`; a Contract identifier holds no dot, so the source is
// `exactDelivery` and the commands are `deliveryCheck` and `deliveryActivate`.
#define DELIVERY_SOURCE TEXT("exactDelivery")
// Every field the runner can fill, by the name a declared shape gives it. A shape that names
// anything else is refused at bake (`bake-delivery-field`).
extern const struct slice_list DELIVERY_FIELDS;
// ---- plan/analysis/src/device.rs ---------------------------------------------------------------

// What a row has unless it says otherwise.
extern const struct device_device DEVICE_ROW;
// Every device grant. Adding a row is one entry here and no host code.
extern const struct device_device_list DEVICE_DEVICES;
#define ICLOUD_CONTAINERS TEXT("com.apple.developer.icloud-container-identifiers")
#define ICLOUD_ENVIRONMENT TEXT("com.apple.developer.icloud-container-environment")
#define UBIQUITY_CONTAINERS TEXT("com.apple.developer.ubiquity-container-identifiers")
// The grants whose line can name an iCloud container.
extern const struct slice_list ICLOUD_GRANTS;
#define CLOUDKIT TEXT("device.cloudkit")
#define ICLOUD_DOCUMENTS TEXT("device.icloud-documents")
// ---- plan/analysis/src/lib.rs ------------------------------------------------------------------

// Maximum timer fires allowed in one advance step before refusing as a runaway loop.
enum : size_t { PLAN_ANALYSIS_TIMER_FIRE_LIMIT = 4096 };
// Reserved resource source name.
#define MIDI_SOURCE TEXT("exactMIDI")
// Top-level fields on `exactMIDI`.
extern const struct slice_list MIDI_FIELDS;
// Reserved resource source name.
#define TRANSPORT_SOURCE TEXT("exactTransport")
// Top-level fields on `exactTransport`.
extern const struct slice_list TRANSPORT_FIELDS;
// ---- plan/analysis/src/page.rs -----------------------------------------------------------------

// Whether `ops[at]` is a `share`, for a mutation or not, or a sound command that never runs on
// `host`: an `if` around it tests an `exactPage()` field that has one value there.
bool page_skips_command(const struct plan *plan, struct bytecode_instruction_list ops, size_t at, struct slice host);
// ---- plan/analysis/src/surface_record.rs -------------------------------------------------------

// Reserved runner-owned resource source.
#define SURFACE_RECORD_SOURCE TEXT("exactSurface")
// The surface name of each `@exact/shader` canvas (LLP 1181), which its `id` follows: no game's
// surface can have it, so a host knows a shader's canvas by its name.
#define SHADER TEXT("@exact/shader:")
// Hold one of a shader canvas's own numbers to its range. `None` is a value that is no number.
// The canvas holds a value known only at run time to the same ranges.
bool surface_record_shader_number(struct slice name, struct f64_option value, struct slice *error);
// Maximum UTF-8 record size, including ignored fields: the bound every host channel already
// carries for one surface's work (a carry, a restore, a storage write),
// `exact_data_seam::request::MAX_HOST_WORK_BYTES`. The record also returns in the agent's
// `state`, well inside its 256 MiB capture bound.
enum : size_t { SURFACE_RECORD_MAX_BYTES = 16777216 };
enum : size_t { SURFACE_RECORD_MAX_DEPTH = 32 };
// ---- plan/analysis/src/viewport.rs -------------------------------------------------------------

// Reserved resource source, answered before the app data seam.
#define VIEWPORT_SOURCE TEXT("exactViewport")
// Fields an app may declare, filled by name. `gpuTier` is the page facts'
// (`crate::Page::gpu_tier`), which the runner answers beside these.
extern const struct slice_list VIEWPORT_FIELDS;
// `continuous`, 1 × 1.
extern const struct viewport_fold VIEWPORT_FOLD_FLAT;
// No preference stated, a light system: what a host that reads nothing reports.
extern const struct preferences PREFERENCES_NONE;
#endif
