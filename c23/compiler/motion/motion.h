// The motion evaluator.
#ifndef COMPILER_MOTION_H
#define COMPILER_MOTION_H
#include "../svg/svg.h"

// `animation-direction`.
enum animation_direction : uint8_t {
    // Every iteration plays forwards.
    ANIMATION_DIRECTION_NORMAL = 0,
    // Every iteration plays backwards.
    ANIMATION_DIRECTION_REVERSE = 1,
    // Even iterations forwards, odd backwards.
    ANIMATION_DIRECTION_ALTERNATE = 2,
    // Even iterations backwards, odd forwards.
    ANIMATION_DIRECTION_ALTERNATE_REVERSE = 3,
};

// `animation-fill-mode`.
enum fill_mode : uint8_t {
    // Nothing outside the active interval.
    FILL_MODE_NONE = 0,
    // The last value after the end.
    FILL_MODE_FORWARDS = 1,
    // The first value during the delay.
    FILL_MODE_BACKWARDS = 2,
    // Both.
    FILL_MODE_BOTH = 3,
};

// Where `steps()` places its jumps (CSS `<step-position>`).
enum step_position : uint8_t {
    // `jump-start` / `start`: the first jump happens at input 0.
    STEP_POSITION_JUMP_START,
    // `jump-end` / `end` (the default): the last jump happens at input 1.
    STEP_POSITION_JUMP_END,
    // `jump-none`: no jump at either end; `count - 1` jumps.
    STEP_POSITION_JUMP_NONE,
    // `jump-both`: a jump at both ends; `count + 1` jumps.
    STEP_POSITION_JUMP_BOTH,
};

struct linear_stop_list {
    struct linear_stop *at;
    uint32_t count, room;
};

enum easing_kind : uint8_t {
    EASING_LINEAR,
    EASING_EASE,
    EASING_EASE_IN,
    EASING_EASE_OUT,
    EASING_EASE_IN_OUT,
    EASING_CUBIC_BEZIER,
    EASING_STEPS,
    EASING_PIECEWISE_LINEAR,
};
// A CSS `<easing-function>`.
struct easing {
    enum easing_kind kind;
    union {
        // `cubic-bezier(x1, y1, x2, y2)`; `x1`, `x2` in `[0, 1]`.
        struct {
            // First control point, input axis.
            double x1;
            // First control point, output axis.
            double y1;
            // Second control point, input axis.
            double x2;
            // Second control point, output axis.
            double y2;
        } cubic_bezier;
        // `steps(count, position)`.
        struct {
            // Number of intervals; at least one (two for `jump-none`).
            uint16_t count;
            // Where the jumps fall.
            enum step_position position;
        } steps;
        // `linear(<stop>, …)`: piecewise-linear through the stops.
        struct linear_stop_list piecewise_linear;
    };
};

struct easing_option {
    bool some;
    struct easing value;
};

struct property_property_motion_property_value_pair_list {
    struct property_property_motion_property_value_pair *at;
    uint32_t count, room;
};

// One keyframe: an offset in `[0, 1]`, its own timing function if it set one, and the values it
// declares.
struct animation_keyframe {
    // The selector as a fraction (`from` is 0, `to` is 1).
    double offset;
    // This keyframe's `animation-timing-function`, applying to the interval that starts here;
    // `None` takes the animation's.
    struct easing_option easing;
    // The declared values, one per property. A scale stop carries both factors in x and y,
    // even when the author supplied one number.
    struct property_property_motion_property_value_pair_list values;
    // A `light-dark()` colour's value under a dark appearance, for each of `values` that has
    // one; `values` holds the light one (LLP 1062 D9).
    struct property_property_motion_property_value_pair_list dark;
    // CSS `transform`, a list of functions and so no `Value` (`Animation::transform` samples
    // it).
    struct transform_list_option transform;
};

struct animation_keyframe_list {
    struct animation_keyframe *at;
    uint32_t count, room;
};

// A resolved `@keyframes` rule: keyframes in offset order. Shared: every copy of an animation (a
// style's row, the engine's play) holds one list.
struct keyframes {
    struct animation_keyframe_list value;
};

// One entry of the `animation` row.
struct animation {
    // `animation-name`, as authored.
    struct slice name;
    // `animation-duration`, seconds.
    double duration;
    // `animation-delay`, seconds; negative starts partway through.
    double delay;
    // `animation-timing-function`, per keyframe interval. Never a spring.
    struct easing easing;
    // `animation-iteration-count`; `f64::INFINITY` is `infinite`.
    double iterations;
    // `animation-direction`.
    enum animation_direction direction;
    // `animation-fill-mode`.
    enum fill_mode fill;
    // `animation-play-state: paused`.
    bool paused;
    // The keyframes the name resolved to; empty when no rule has the name (CSS keeps such an
    // animation: it runs and animates nothing).
    struct keyframes keyframes;
};

struct animation_list {
    struct animation *at;
    uint32_t count, room;
};

// The `animation` row: up to `MAX_ANIMATIONS` entries. Later entries win over earlier ones for a
// property both animate, as in CSS's composite order.
struct animations {
    struct animation_list value;
};

// One animatable property.
enum property_property : uint8_t {
    // `translate: <x> <y>`, in points.
    PROPERTY_PROPERTY_TRANSLATE = 0,
    // `scale` is uniform in styles and can vary by axis in keyframes.
    PROPERTY_PROPERTY_SCALE = 1,
    // `rotate: <angle>`, in degrees.
    PROPERTY_PROPERTY_ROTATE = 2,
    // `opacity: <n>`, zero to one.
    PROPERTY_PROPERTY_OPACITY = 3,
    // Numeric CSS `height`, in logical pixels; host admission is explicit.
    PROPERTY_PROPERTY_HEIGHT = 4,
    // SVG 2 `stroke-dashoffset`, in user units (LLP 1055 D6).
    PROPERTY_PROPERTY_STROKE_DASHOFFSET = 5,
    // SVG 2 `r`, a circle's radius in user units (LLP 1055 D6).
    PROPERTY_PROPERTY_R = 6,
    // CSS `color` (LLP 1055.000 D6).
    PROPERTY_PROPERTY_COLOR = 7,
    // CSS `background-color`.
    PROPERTY_PROPERTY_BACKGROUND_COLOR = 8,
    // SVG `fill`, when it is a colour.
    PROPERTY_PROPERTY_FILL = 9,
    // SVG `stroke`, when it is a colour.
    PROPERTY_PROPERTY_STROKE = 10,
    // SVG 2 `cx`, in user units (LLP 1055.000 D15).
    PROPERTY_PROPERTY_CX = 11,
    // SVG 2 `cy`.
    PROPERTY_PROPERTY_CY = 12,
    // SVG 2 `x`.
    PROPERTY_PROPERTY_X = 13,
    // SVG 2 `y`.
    PROPERTY_PROPERTY_Y = 14,
    // SVG 2 `rx`.
    PROPERTY_PROPERTY_RX = 15,
    // SVG 2 `ry`.
    PROPERTY_PROPERTY_RY = 16,
    // `border-top-color` (LLP 1062).
    PROPERTY_PROPERTY_BORDER_TOP_COLOR = 17,
    // `border-right-color`.
    PROPERTY_PROPERTY_BORDER_RIGHT_COLOR = 18,
    // `border-bottom-color`.
    PROPERTY_PROPERTY_BORDER_BOTTOM_COLOR = 19,
    // `border-left-color`.
    PROPERTY_PROPERTY_BORDER_LEFT_COLOR = 20,
    // `-exact-tint-color`, a symbol image's colour.
    PROPERTY_PROPERTY_TINT_COLOR = 21,
    // `box-shadow`'s offset and blur radius, points (`x`, `y`, `z`).
    PROPERTY_PROPERTY_BOX_SHADOW = 22,
    // `box-shadow`'s colour, its opacity folded into the alpha. Named only by `box-shadow`,
    // never on its own.
    PROPERTY_PROPERTY_SHADOW_COLOR = 23,
    // CSS `font-weight`, a number (LLP 1019 §13 D10).
    PROPERTY_PROPERTY_FONT_WEIGHT = 24,
    // CSS `font-stretch`, a percentage of normal width.
    PROPERTY_PROPERTY_FONT_STRETCH = 25,
    // One axis of CSS `font-variation-settings` (`Value::axis`).
    PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS = 26,
    // The laid-out box in the parent, in points: origin (`x`, `y`) and size (`z` wide, `w`
    // high) (LLP 1063). Its target is layout's answer, observed by a host after layout; only
    // a node's `-exact-layout-transition` row moves it, never `transition`.
    PROPERTY_PROPERTY_LAYOUT = 27,
    // SVG 2 `d`, a path's data (LLP 1055.000 D15). Its slot's value is a running transition's
    // progress from one path to the next; the paths are `crate::path::PathValue`s the engine
    // keeps beside it.
    PROPERTY_PROPERTY_D = 28,
};

// Why an easing was refused.
enum easing_error : uint8_t {
    // A control point or stop was infinite or NaN.
    EASING_ERROR_NON_FINITE,
    // A `cubic-bezier` `x` control point lay outside `[0, 1]`.
    EASING_ERROR_CONTROL_POINT_OUT_OF_RANGE,
    // `steps(0, …)`.
    EASING_ERROR_ZERO_STEPS,
    // `steps(1, jump-none)` has no interval to jump across.
    EASING_ERROR_JUMP_NONE_NEEDS_TWO_STEPS,
    // `linear()` needs at least two stops.
    EASING_ERROR_TOO_FEW_STOPS,
    // `linear()` stops must have nondecreasing inputs.
    EASING_ERROR_STOPS_NOT_SORTED,
    // A `linear()` stop input lay outside `[0, 1]`.
    EASING_ERROR_STOP_OUT_OF_RANGE,
    // More `linear()` stops than the wire carries.
    EASING_ERROR_TOO_MANY_STOPS,
};

enum animation_error_kind : uint8_t {
    ANIMATION_ERROR_TOO_MANY,
    ANIMATION_ERROR_TOO_MANY_KEYFRAMES,
    ANIMATION_ERROR_TOO_MANY_VALUES,
    ANIMATION_ERROR_REPEATED,
    ANIMATION_ERROR_NON_FINITE,
    ANIMATION_ERROR_NEGATIVE_DURATION,
    ANIMATION_ERROR_NEGATIVE_COUNT,
    ANIMATION_ERROR_OFFSET_OUT_OF_RANGE,
    ANIMATION_ERROR_UNORDERED,
    ANIMATION_ERROR_VALUE_SHAPE,
    ANIMATION_ERROR_EASING,
    ANIMATION_ERROR_HALF_SHADOW,
    ANIMATION_ERROR_DARK_WITHOUT_LIGHT,
    ANIMATION_ERROR_AXES_DIFFER,
    ANIMATION_ERROR_TRANSFORMS_DIFFER,
    ANIMATION_ERROR_ENDLESS,
};
// Why an animation was refused: one variant per check, so its sentence names the rule that broke.
struct animation_error {
    enum animation_error_kind kind;
    union {
        // A property, a `font-variation-settings` axis or a dark value set twice in one
        // keyframe.
        enum property_property repeated;
        // A number that was not finite: which one.
        struct slice non_finite;
        // The easing was invalid.
        enum easing_error easing;
        // A dark value for a property that is no colour, or with no light value beside
        // it.
        enum property_property dark_without_light;
    };
};

// Where local time falls (Web Animations §4.5.8).
enum phase : uint8_t {
    // Before the delay ends.
    PHASE_BEFORE,
    // Playing.
    PHASE_ACTIVE,
    // After the last iteration.
    PHASE_AFTER,
};

struct parse_error;
// The two grammars a link registers.
struct grammars {
    bool (*animations)(struct slice, struct animations *out, struct parse_error *error);
    bool (*keyframes)(struct slice, struct keyframes *out, struct parse_error *error);
};

// What a word of an `animation` shorthand gives (CSS Animations 1 §4.10).
enum parse_role : uint8_t {
    // The duration, then the delay.
    PARSE_ROLE_TIME,
    // `animation-timing-function`.
    PARSE_ROLE_EASING,
    // `animation-iteration-count`.
    PARSE_ROLE_COUNT,
    // `animation-direction`.
    PARSE_ROLE_DIRECTION,
    // `animation-fill-mode`.
    PARSE_ROLE_FILL,
    // `animation-play-state`.
    PARSE_ROLE_PLAY,
    // `animation-name`: a keyframes name, kept as written.
    PARSE_ROLE_NAME,
};

// The parts one animation of a shorthand has been given so far. A word gives the first part still
// free that it can be, in `Role`'s order, so a keyword whose part is given is the name (CSS
// Animations 1 §4.10). This grammar reads a shorthand with it, and so does the module-scope pass
// that renames a keyframes name where it is written (contract-syntax's `scope.rs`, LLP 1091 D5):
// the two cannot read a word differently.
struct parse_slots {
    uint8_t times;
    bool eased;
    bool counted;
    bool directed;
    bool filled;
    bool stated;
    bool named;
};

// A property value: up to four components. A property uses the first `Property::components` and
// keeps the rest at zero, so one type serves every property and every comparison is exact.
struct motion_property_value {
    // First component (the scalar; a colour's premultiplied red).
    double x;
    // Second component (`translate`'s y; premultiplied green).
    double y;
    // Third component (`translate`'s x percentage; a shadow's blur; premultiplied blue; a
    // layout box's width).
    double z;
    // Fourth component (`translate`'s y percentage; a colour's alpha; a layout box's height).
    double w;
    // A colour stored as premultiplied OKLab rather than sRGB (LLP 1100 D2).
    bool oklab;
};

struct motion_property_value_option {
    bool some;
    struct motion_property_value value;
};

struct property_property_motion_property_value_motion_property_value_option_triple {
    enum property_property first;
    struct motion_property_value second;
    struct motion_property_value_option third;
};

struct property_property_motion_property_value_motion_property_value_option_triple_x1 {
    struct property_property_motion_property_value_motion_property_value_option_triple at[1];
};

struct property_property_motion_property_value_motion_property_value_option_triple_x2 {
    struct property_property_motion_property_value_motion_property_value_option_triple at[2];
};

struct property_property_motion_property_value_motion_property_value_option_triple_list {
    struct property_property_motion_property_value_motion_property_value_option_triple *at;
    uint32_t count, room;
};

enum parsed_values_kind : uint8_t {
    PARSED_VALUES_ONE,
    PARSED_VALUES_TWO,
    PARSED_VALUES_MANY,
};
struct parsed_values {
    enum parsed_values_kind kind;
    union {
        struct property_property_motion_property_value_motion_property_value_option_triple_x1 one;
        struct property_property_motion_property_value_motion_property_value_option_triple_x2 two;
        struct property_property_motion_property_value_motion_property_value_option_triple_list many;
    };
};

// A colour: sRGB channels 0–255 and alpha 0–1, non-premultiplied.
struct rgba {
    // Red.
    uint8_t r;
    // Green.
    uint8_t g;
    // Blue.
    uint8_t b;
    // Alpha, 0–1.
    double a;
};

enum css_parsed_kind : uint8_t {
    CSS_PARSED_COLOR,
    CSS_PARSED_WIDE,
    CSS_PARSED_CURRENT,
};
// What an assignment of a colour string parsed to.
struct css_parsed {
    enum css_parsed_kind kind;
    union {
        // A colour.
        struct rgba color;
        // A wide-gamut colour: its sRGB pixels, clipped, and its serialisation in its own
        // space (`lab(50 40 59.5)`), which is what Chrome's getter returns.
        struct {
            struct rgba srgb;
            struct slice text;
        } wide;
    };
};

// One stop of a `linear()` easing: input progress → output progress.
struct linear_stop {
    // Input progress, `[0, 1]`, nondecreasing across the list.
    double input;
    // Output progress at that input.
    double output;
};

// Why a property target changed in `Engine::observe_with_cause` (LLP 1214.001 D2).
enum layout_cause : uint8_t {
    // Authored state or declaration change; may start or retarget transitions.
    LAYOUT_CAUSE_APPLICATION,
    // Viewport resize, scale/DPI change, font/image load, scroll, or virtual realization.
    LAYOUT_CAUSE_ENVIRONMENT,
};

// One animatable row's new target, as committed by the kernel.
struct change {
    // The node, in the host's numbering.
    uint64_t node;
    // Which property.
    enum property_property property;
    // The new target (the style value after the commit).
    struct motion_property_value value;
    // Velocity the value is already moving at — a released gesture's — for a spring to
    // inherit. Ignored by easings, which CSS gives no velocity.
    struct motion_property_value_option velocity;
};

// One value for the host to paint this frame.
struct engine_presentation {
    // The node, in the host's numbering.
    uint64_t node;
    // Which property.
    enum property_property property;
    // The value to paint.
    struct motion_property_value value;
};

enum spring_error_kind : uint8_t {
    SPRING_ERROR_NON_FINITE,
    SPRING_ERROR_NON_POSITIVE_STIFFNESS,
    SPRING_ERROR_NEGATIVE_DAMPING,
    SPRING_ERROR_NON_POSITIVE_MASS,
    SPRING_ERROR_OUT_OF_RANGE,
};
// Why a spring configuration was refused.
struct spring_error {
    enum spring_error_kind kind;
    union {
        // A parameter was infinite or NaN: which one.
        struct slice non_finite;
    };
};

enum transition_error_kind : uint8_t {
    TRANSITION_ERROR_TOO_MANY,
    TRANSITION_ERROR_NON_FINITE,
    TRANSITION_ERROR_NEGATIVE_DURATION,
    TRANSITION_ERROR_SPRING_DECLARES_DURATION,
    TRANSITION_ERROR_SPRING_NEGATIVE_DELAY,
    TRANSITION_ERROR_EASING,
    TRANSITION_ERROR_SPRING,
};
// Why a transition declaration was refused.
struct transition_error {
    enum transition_error_kind kind;
    union {
        // A duration or delay was infinite or NaN: which one.
        struct slice non_finite;
        // The easing was invalid.
        enum easing_error easing;
        // The spring parameters were invalid.
        struct spring_error spring;
    };
};

enum engine_error_kind : uint8_t {
    ENGINE_ERROR_CLOCK_WENT_BACKWARDS,
    ENGINE_ERROR_NON_FINITE,
    ENGINE_ERROR_INVALID_VALUE_SHAPE,
    ENGINE_ERROR_HOLD_SERIAL_EXHAUSTED,
    ENGINE_ERROR_TRANSITION,
    ENGINE_ERROR_INVALID_ANIMATION,
};
// Why the engine refused an input.
struct engine_error {
    enum engine_error_kind kind;
    union {
        // A `transition` row was invalid.
        struct transition_error transition;
    };
};

// Every observed property of every node has a slot (four per node by receipt sync), and almost
// all are settled: presented at their target, nothing running, no hold. A settled slot is its
// target alone; the rest lives in a box made when the presentation leaves the target and dropped
// when it settles again. One settled at its property's identity is not even that, but a bit
// (`slots::Slots`). Readers see the same values either way.
struct engine_slot {
    struct motion_property_value target;
    struct live *live;
};

// A spring's physical parameters, `-exact-spring(stiffness, damping, mass)`. WebKit's own
// `spring()` takes mass first and an initial velocity, which here comes from the value's motion
// at start (LLP 1081 §1).
struct spring_config {
    // Spring constant. Larger pulls harder toward the target.
    double stiffness;
    // Damping coefficient. `2·sqrt(stiffness·mass)` is critical damping.
    double damping;
    // Mass of the animated body. Larger responds more slowly.
    double mass;
};

enum curve_kind : uint8_t {
    CURVE_EASING,
    CURVE_SPRING,
};
// The shape of a running transition's progress.
struct curve {
    enum curve_kind kind;
    union {
        // Eased over `duration` seconds (after any shortening).
        struct {
            struct easing easing;
            double duration;
        } easing;
        // A spring released at `from` with `velocity`, which ends `settle` seconds after
        // it starts: an underdamped spring passes through rest before then, so a sample
        // at rest does not end it (LLP 1003 §4, §7).
        struct {
            struct spring_config config;
            struct motion_property_value velocity;
            double settle;
        } spring;
    };
};

// A transition in flight for one property of one node.
struct running {
    // Value at the start of the transition.
    struct motion_property_value from;
    // Value at the end (the current target).
    struct motion_property_value to;
    // Clock time the transition starts moving (change time plus delay).
    double start;
    // The curve and its effective duration.
    struct curve curve;
    // CSS §3.2: the value a reversal is measured against.
    struct motion_property_value reversing_adjusted_start;
    // CSS §3.2: how much of the authored duration this transition uses.
    double reversing_shortening;
    // While it waits for the first presented frame (LLP 1003.001 D1), the engine time it
    // began: every reading is at that time, so it does not move until the frame starts it.
    struct f64_option pending;
};

struct running_option {
    bool some;
    struct running value;
};

enum engine_owner_kind : uint8_t {
    ENGINE_OWNER_HELD,
    ENGINE_OWNER_RETURNING,
};
// One process-unique identity follows a held property into its own return. Authored replacement
// curves have no owner; no historical identities remain.
struct engine_owner {
    enum engine_owner_kind kind;
    union {
        uint64_t held;
        uint64_t returning;
    };
};

struct engine_owner_option {
    bool some;
    struct engine_owner value;
};

struct live {
    struct motion_property_value presented;
    struct running_option running;
    struct engine_owner_option owner;
};

// Fixed-size identity of a running spring's complete curve. Web hosts compare this before
// lowering frames, so a seek or unrelated input does not regenerate an unchanged curve. Contains
// no sampled frames or derived settle duration.
struct spring_descriptor {
    // Clock time the spring starts moving, including its declared delay.
    double start;
    // Presentation at release.
    struct motion_property_value from;
    // Authored target for this curve.
    struct motion_property_value target;
    // Release velocity in property units per second.
    struct motion_property_value velocity;
    // Parameters captured when this curve began.
    struct spring_config config;
};

struct motion_property_value_list {
    struct motion_property_value *at;
    uint32_t count, room;
};

// A spring in flight, restated for a host that lowers it instead of sampling it per frame — the
// web, where the browser plays the frames through `Element.animate` with linear easing (LLP 1002
// D2).
struct spring_frames {
    // The node.
    uint64_t node;
    // The property.
    enum property_property property;
    // Clock time the spring starts moving (its change time plus delay).
    double start;
    // Seconds from `start` to rest.
    double duration;
    // Values on the 240 Hz grid, evenly spaced from `start` to `start + duration`; the first
    // is the release value, the last the target.
    struct motion_property_value_list values;
};

struct slot_hasher {
    uint64_t value;
};

struct u64_property_property_pair_set {
    struct u64_property_property_pair *at;
    uint32_t count, room;
};

struct u64_transitions_map {
    struct u64_transitions_map_entry *at;
    uint32_t count, room;
};

struct u64_property_property_pair_engine_slot_map {
    struct u64_property_property_pair_engine_slot_map_entry *at;
    uint32_t count, room;
};

struct slots_slots {
    // The slots a bit cannot stand for.
    struct u64_property_property_pair_engine_slot_map entries;
    // Which properties each node has a slot for, a bit a property: removing a node removes
    // those slots, not a probe for every property there is.
    struct u64_u32_map held;
    // The two identities a bit stands for, for readers that borrow a slot.
    struct engine_slot zero;
    struct engine_slot one;
};

struct u64_animation_play_list_map {
    struct u64_animation_play_list_map_entry *at;
    uint32_t count, room;
};

struct u64_velocity_tracker_map {
    struct u64_velocity_tracker_map_entry *at;
    uint32_t count, room;
};

struct u64_transition_map {
    struct u64_transition_map_entry *at;
    uint32_t count, room;
};

struct u64_named_timeline_f64_x2_triple_list {
    struct u64_named_timeline_f64_x2_triple *at;
    uint32_t count, room;
};

// The timelines, in declaration order. A page has a handful; a scan is cheaper, in code and time,
// than a map.
struct timelines {
    // Each drag source node, and whether it reads the `x` axis.
    struct u64_bool_pair_list sources;
    // Each consumer node, what its name resolved to, and its range in points.
    struct u64_named_timeline_f64_x2_triple_list bound;
    // Each scroller a host has given an offset, and that offset.
    struct u64_f64_x2_pair_list scrolls;
};

struct u64_joining_map {
    struct u64_joining_map_entry *at;
    uint32_t count, room;
};

// Each node's clock timeline, each timeline's origin, and the plays that join at the end of the
// commit.
struct clocks {
    struct u64_slice_map of;
    struct slice_f64_map origins;
    struct u64_joining_map joining;
    bool held;
    struct slice_f64_map pending;
};

struct u64_path_track_map {
    struct u64_path_track_map_entry *at;
    uint32_t count, room;
};

// The motion state of every node the host has told it about.
struct engine {
    double now;
    double shown;
    bool start_on_frame;
    struct u64_property_property_pair_set pending;
    struct u64_transitions_map transitions;
    struct slots_slots slots;
    struct u64_property_property_pair_set running;
    struct u64_property_property_pair_set played;
    struct u64_property_property_pair_set dirty;
    struct u64_animation_play_list_map animations;
    struct u64_set animating;
    struct bool_x29 lowered;
    struct u64_set forced;
    struct u64_set culled;
    bool still;
    struct u64_velocity_tracker_map held;
    struct u64_transition_map layout;
    struct u64_f64_f64_pair_map translate_boxes;
    bool dark;
    struct u64_bool_map node_dark;
    struct timelines timelines;
    struct clocks clocks;
    struct u64_path_track_map paths;
    const struct engine_links *links;
};

// One animation playing on a node: the entry and when it started.
struct animation_play {
    // The row's entry, keyframes resolved.
    struct animation animation;
    // Engine time the animation started (its local time zero).
    double start;
    // While paused, the local time it holds. NaN is an unresolved time (an inactive
    // timeline's, LLP 1057.003 D4): the animation has no effect.
    struct f64_option hold;
    // The appearance its `light-dark()` keyframes took when it started, as a browser resolves
    // a rule once (LLP 1062 D9).
    bool dark;
    // While it waits for the first presented frame (LLP 1003.001 D1), the engine time it
    // began: it holds the local time it had then, and the frame moves its start by the wait.
    struct f64_option pending;
    // While pending, whether it joined a clock origin that waits for the frame too: then the
    // frame gives it the origin's phase (LLP 1003.001 D8), not a start of its own.
    bool clock_wait;
};

enum joining_kind : uint8_t {
    JOINING_PLAYS,
    JOINING_NODE,
};
// What of a node joins its clock.
struct joining {
    enum joining_kind kind;
    union {
        // These plays (row indices), started or resumed by its row. A resumed one was a
        // member all along (paused, it held the clock busy), so it keeps the origin it
        // rejoins; a new one is not one yet.
        struct {
            struct size_set started;
            struct size_set resumed;
        } plays;
    };
};

// Opaque ownership of one live node/property presentation. A new hold or removal invalidates it;
// hosts must also discard tokens on runtime teardown. After ending, it can identify only its own
// running return via `owns_return`; all hold mutations still require `has_hold` and refuse a
// returning token.
struct hold_token {
    uint64_t node;
    enum property_property property;
    uint64_t serial;
};

// A hold's identity and its presentation at takeover. Pointer displacement is relative to this
// value, not the authored target or a pointer-down sample.
struct hold_start {
    // Identity required by subsequent moves and release.
    struct hold_token token;
    // The presentation captured at takeover.
    struct motion_property_value value;
};

// One atomic Translate + Scale takeover of the same node. Only the engine constructs this pair;
// it retains two ordinary tokens and their origins, with no registry or additional lifetime. A
// rebegin of either property makes subsequent paired updates stale.
//
// Hosts must validate the ENTIRE terminal payload (both samples/velocities and time) before
// dispatching an authored action or ending the first token. Dispatch the action only while both
// tokens are live. Afterwards, use `Engine::has_hold` / `Engine::end_hold` independently on each
// original token: an action may delete or replace one property. Cancellation uses
// `HoldEnd::Cancel` (zero velocity) for each surviving token. Never abandon a survivor merely
// because the pair is stale, or end its replacement.
struct transform_hold {
    struct hold_start translate;
    struct hold_start scale;
};

enum hold_end_kind : uint8_t {
    HOLD_END_RELEASE,
    HOLD_END_CANCEL,
};
// How ownership returns to the latest committed target and transition.
struct hold_end {
    enum hold_end_kind kind;
    union {
        // A spring inherits presentation velocity; an easing ignores it.
        struct {
            // Property units per second, measured after any drag resistance.
            struct motion_property_value velocity;
        } release;
    };
};

struct transitions;
struct spring_descriptor_option;
struct spring_frames_option;
struct named_timeline_f64_x2_pair_option;
struct played_transition_option;
struct path_value_option;
struct motion_property_value_x2_option;
struct transform_hold_option;
struct motion_property_value_x2;
struct hold_start_option;
// The engine's animation entry points.
struct engine_links {
    struct slice name;
    bool (*observe)(struct engine *, struct change, enum layout_cause, struct engine_error *error);
    bool (*advance)(struct engine *, double, struct engine_error *error);
    struct f64_option (*next_change)(const struct engine *);
    void (*set_visible)(struct engine *, uint64_t, bool);
    bool (*set_transitions)(struct engine *, uint64_t, struct transitions, struct engine_error *error);
    bool (*set_layout_transition)(struct engine *, uint64_t, const struct transitions *, struct engine_error *error);
    struct spring_descriptor_option (*spring_descriptor)(const struct engine *, uint64_t, enum property_property);
    struct spring_frames_option (*spring_frames)(const struct engine *, uint64_t, enum property_property);
    bool (*set_animations)(struct engine *, uint64_t, const struct animations *, struct engine_error *error);
    struct motion_property_value_option (*animated)(const struct engine *, uint64_t, enum property_property, struct motion_property_value);
    bool (*play_exit)(struct engine *, uint64_t, const struct animations *, double *out, struct engine_error *error);
    void (*set_animation_clock)(struct engine *, uint64_t, struct slice_option);
    void (*hold_clock_joins)(struct engine *);
    void (*join_clocks)(struct engine *);
    void (*set_drag_timeline)(struct engine *, uint64_t, struct bool_option);
    void (*set_animation_timeline)(struct engine *, uint64_t, struct named_timeline_f64_x2_pair_option);
    void (*set_scroll_offset)(struct engine *, uint64_t, double, double);
    void (*seek_timelines)(struct engine *);
    struct played_transition_option (*play_transition)(struct engine *, uint64_t, enum property_property);
    void (*observe_path)(struct engine *, uint64_t, struct path_value_option);
    bool (*begin_transform_hold)(struct engine *, uint64_t, double, struct motion_property_value_x2_option, struct transform_hold_option *out, struct engine_error *error);
    bool (*update_transform_hold)(struct engine *, struct transform_hold, double, struct motion_property_value_x2, bool *out, struct engine_error *error);
    bool (*begin_hold)(struct engine *, uint64_t, enum property_property, double, struct motion_property_value_option, struct hold_start_option *out, struct engine_error *error);
    bool (*update_hold)(struct engine *, struct hold_token, double, struct motion_property_value, bool *out, struct engine_error *error);
    struct motion_property_value_option (*hold_velocity)(const struct engine *, struct hold_token, double);
    bool (*track_hold)(struct engine *, struct hold_token, double, struct motion_property_value);
    bool (*end_hold)(struct engine *, struct hold_token, double, struct hold_end, bool *out, struct engine_error *error);
};

// One path's `d` and its transition's ends.
struct path_track {
    // The path the row says now.
    struct path_value *target;
    // The path the running transition starts from.
    struct path_value *from;
    // CSS §3.2: the path a reversal is measured against.
    struct path_value *reversing_adjusted_start;
};

enum played_curve_kind : uint8_t {
    PLAYED_CURVE_EASING,
    PLAYED_CURVE_FRAMES,
};
// A played transition's shape.
struct played_curve {
    enum played_curve_kind kind;
    union {
        // An easing over `duration` seconds.
        struct {
            // The timing function.
            struct easing easing;
            // Seconds.
            double duration;
        } easing;
        // A spring as evenly spaced values over `duration` seconds (linear between them),
        // first `from` and last `to`.
        struct {
            // Seconds.
            double duration;
            // The values.
            struct motion_property_value_list values;
        } frames;
    };
};

// A transition a host plays: from `from` to `to`, starting (delay included) at `start` engine
// seconds, along `curve`.
struct played_transition {
    // Value at the start.
    struct motion_property_value from;
    // Value at the end (the target the engine now presents).
    struct motion_property_value to;
    // Clock time it starts moving, seconds.
    double start;
    // Its shape.
    struct played_curve curve;
};

enum named_timeline_kind : uint8_t {
    NAMED_TIMELINE_SOURCE,
    NAMED_TIMELINE_SCROLL,
    NAMED_TIMELINE_INACTIVE,
    NAMED_TIMELINE_MISSING,
};
// What a consumer's timeline name resolved to (LLP 1057.003 D4).
struct named_timeline {
    enum named_timeline_kind kind;
    union {
        // The drag timeline this node's presented translate drives.
        uint64_t source;
        // A scroll or view timeline: this scroller's offset on `x` or `y`.
        struct {
            // The scroller's node.
            uint64_t scroller;
            // Whether it reads the horizontal offset.
            bool x;
        } scroll;
    };
};

struct contact_key {
    uint32_t pointer_id;
    uint64_t generation;
};

struct contact_key_x2 {
    struct contact_key at[2];
};

struct contact_key_list {
    struct contact_key *at;
    uint32_t count, room;
};

enum contact_set_kind : uint8_t {
    CONTACT_SET_EMPTY,
    CONTACT_SET_ONE,
    CONTACT_SET_TWO,
    CONTACT_SET_MANY,
};
struct contact_set {
    enum contact_set_kind kind;
    union {
        struct contact_key one;
        struct contact_key_x2 two;
        struct contact_key_list many;
    };
};

struct gesture_id_list {
    struct gesture_id *at;
    uint32_t count, room;
};

struct active_contact {
    struct contact_key key;
    double x;
    double y;
    struct u64_list hit_chain;
    struct gesture_id_list candidates;
};

enum rec_state : uint8_t {
    REC_STATE_POSSIBLE,
    REC_STATE_PENDING_RECOGNITION,
    REC_STATE_BEGAN,
    REC_STATE_CHANGED,
    REC_STATE_ENDED,
    REC_STATE_CANCELLED,
    REC_STATE_FAILED,
};

enum gesture_payload_kind : uint8_t {
    GESTURE_PAYLOAD_TAP,
    GESTURE_PAYLOAD_LONG_PRESS,
    GESTURE_PAYLOAD_PAN,
    GESTURE_PAYLOAD_PINCH,
    GESTURE_PAYLOAD_ROTATE,
};
// Typed measurement payload carried by a `GestureEvent` (`LLP 1215.000` D1).
struct gesture_payload {
    enum gesture_payload_kind kind;
    union {
        // Final lift in the handling box, or in sample coordinates for raw input.
        struct {
            // Horizontal offset.
            double x;
            // Vertical offset.
            double y;
            // Recognized tap count.
            uint8_t taps;
        } tap;
        // Long-press location and elapsed dwell duration.
        struct {
            // Viewport X coordinate (px).
            double x;
            // Viewport Y coordinate (px).
            double y;
            // Elapsed hold duration (seconds).
            double duration_s;
        } long_press;
        // Continuous pan position, re-anchored translation, velocity, and pointer count.
        struct {
            // Current centroid X (px).
            double x;
            // Current centroid Y (px).
            double y;
            // Re-anchored translation `[dx, dy]` (px; `[0, 0]` at `Began`).
            struct f64_x2 translation;
            // Estimated pointer velocity `[vx, vy]` (px/s).
            struct f64_x2 velocity;
            // Number of pointers currently bound to this pan.
            uint8_t pointers;
        } pan;
        // Two-finger pinch focal point, cumulative scale factor, and scale velocity.
        struct {
            // Midpoint `[fx, fy]` of the two pinned pointers (px).
            struct f64_x2 focal;
            // Cumulative scale factor (`1.0` at anchor).
            double scale;
            // Instantaneous `d(scale)/dt` (`scale_factor/s`).
            double scale_velocity;
        } pinch;
        // Two-finger rotation focal point, unwrapped radians, and angular velocity.
        struct {
            // Midpoint `[fx, fy]` of the two pinned pointers (px).
            struct f64_x2 focal;
            // Continuous unwrapped rotation angle (radians).
            double rotation_rad;
            // Instantaneous angular velocity (`rad/s`).
            double angular_velocity_rad_s;
        } rotate;
    };
};

struct gesture_payload_option {
    bool some;
    struct gesture_payload value;
};

// Recent `(time, x, y)` samples and the slope through them.
struct velocity_tracker {
    struct f64_f64_f64_triple_list samples;
    size_t head;
};

struct contact_key_x2_option {
    bool some;
    struct contact_key_x2 value;
};

enum spec_state_kind : uint8_t {
    SPEC_STATE_TAP,
    SPEC_STATE_LONG_PRESS,
    SPEC_STATE_PAN,
    SPEC_STATE_PINCH,
    SPEC_STATE_ROTATE,
};
struct spec_state {
    enum spec_state_kind kind;
    union {
        struct {
            uint8_t taps_completed;
            struct f64_x2_option first_down_pos;
            struct f64_x2_option down_pos;
            struct f64_option down_time_s;
            struct f64_x2_option last_up_pos;
            struct f64_option last_up_time_s;
            struct gesture_payload_option pending_payload;
        } tap;
        struct {
            struct f64_x2_option down_pos;
            struct f64_option down_time_s;
            struct f64_x2 cur_pos;
        } long_press;
        struct {
            struct f64_x2_option down_centroid;
            struct f64_x2 anchor_centroid;
            struct f64_x2 accumulated;
            struct f64_x2 cur_centroid;
            struct velocity_tracker tracker;
            struct f64_x2 last_velocity;
        } pan;
        struct {
            struct contact_key_x2_option pair;
            struct f64_f64_x2_pair_option anchor;
            double scale;
            struct f64_x2 focal;
            struct velocity_tracker tracker;
            double last_velocity;
        } pinch;
        struct {
            struct contact_key_x2_option pair;
            struct f64_option prev_angle;
            double unwrapped_total;
            double began_offset;
            struct f64_x2 focal;
            struct velocity_tracker tracker;
            double last_velocity;
        } rotate;
    };
};

// Monotonic, session-scoped identifier for a registered gesture recognizer.
struct gesture_id {
    uint32_t value;
};

// Axis restriction for a `Pan` recognizer.
enum pan_axes : uint8_t {
    // Horizontal drag only.
    PAN_AXES_HORIZONTAL,
    // Vertical drag only.
    PAN_AXES_VERTICAL,
    // Free 2D drag.
    PAN_AXES_ANY,
};

enum edge_yield_kind : uint8_t {
    EDGE_YIELD_NONE,
    EDGE_YIELD_LEADING,
    EDGE_YIELD_BOTH_EDGES,
};
// System back-navigation edge-yield rule for horizontal pans (`LLP 1215.000` D3).
struct edge_yield {
    enum edge_yield_kind kind;
    union {
        // Yield when `Down` lands within `inset` of the leading screen edge (LTR left,
        // RTL right).
        struct {
            // Edge inset in logical px (default `SWIPE_EDGE = 20.0`).
            double inset;
        } leading;
        // Android predictive back: yield on both leading and trailing edges.
        struct {
            // Leading edge inset in logical px.
            double leading_inset;
            // Trailing edge inset in logical px.
            double trailing_inset;
        } both_edges;
    };
};

enum gesture_spec_kind : uint8_t {
    GESTURE_SPEC_TAP,
    GESTURE_SPEC_LONG_PRESS,
    GESTURE_SPEC_PAN,
    GESTURE_SPEC_PINCH,
    GESTURE_SPEC_ROTATE,
};
// Parameterized gesture recognizer specification (`LLP 1215.000` D2).
struct gesture_spec {
    enum gesture_spec_kind kind;
    union {
        // Single- or multi-tap recognizer.
        struct {
            // Maximum finger drift within one tap (logical px).
            double max_slop;
            // Maximum press duration for one tap (seconds).
            double max_duration_s;
            // Number of taps required (`>= 1`).
            uint8_t required_taps;
            // Maximum gap between consecutive taps (seconds).
            double max_tap_gap_s;
            // Maximum distance between consecutive tap centers (logical px).
            double max_tap_distance;
        } tap;
        // Press-and-hold recognizer (stays active through subsequent drags).
        struct {
            // Minimum dwell duration before entering `Began` (seconds).
            double min_duration_s;
            // Maximum finger drift while waiting to activate (logical px).
            double max_slop;
        } long_press;
        // Continuous single- or multi-pointer drag recognizer.
        struct {
            // Allowed drag axes.
            enum pan_axes axes;
            // Minimum travel before entering `Began` (logical px).
            double min_distance;
            // Minimum concurrent pointers required (`>= 1`).
            uint8_t min_pointers;
            // Maximum concurrent pointers tracked (`>= min_pointers`).
            uint8_t max_pointers;
            // Cone half-angle (radians) for axis-locked directional recognition
            // (default `PI/4`).
            double lock_angle_rad;
            // Replaces the cone with a band. The pan begins after `min_distance`
            // along its axis and fails if it first travels this far across it
            // (logical px).
            struct f64_option cross_slop;
            // System back-navigation edge-yield policy.
            struct edge_yield edge_yield;
        } pan;
        // Two-pointer pinch scale recognizer.
        struct {
            // Minimum relative scale delta from `1.0` before entering `Began`.
            double min_scale_delta;
        } pinch;
        // Two-pointer rotation recognizer with `±π` unwrapping.
        struct {
            // Minimum unwrapped rotation angle (radians) before entering `Began`.
            double min_angle_rad;
        } rotate;
    };
};

// Scroll-view arbitration policy declared on a recognizer (`LLP 1215.000` D3, E14).
enum scroll_policy : uint8_t {
    // Ancestor scroller wins along its scroll axes.
    SCROLL_POLICY_YIELD_TO_SCROLL,
    // Recognizer claims priority over ancestor scrollers (e.g. canvas drag).
    SCROLL_POLICY_BLOCK_SCROLL,
    // Native recognizer and ancestor scroller may track the same contact simultaneously.
    SCROLL_POLICY_SIMULTANEOUS_WITH_SCROLL,
    // Axis-locked separation: orthogonal scrollers yield cleanly; inner claims same-axis
    // motion.
    SCROLL_POLICY_DIRECTIONAL_LOCK,
    // Continuous scroll-boundary handoff (e.g. detent sheet expands to Full before scrolling,
    // and pulling down at `contentOffset == top` hands off smoothly back to the sheet).
    SCROLL_POLICY_HANDOFF_SCROLL,
};

struct recognizer {
    struct gesture_id id;
    uint64_t node;
    struct gesture_spec spec;
    enum scroll_policy scroll;
    enum rec_state state;
    struct spec_state spec_state;
    struct contact_set bound;
    struct contact_set retired;
    bool retire_replacements;
    struct gesture_payload_option last_payload;
    // For `Pinch`/`Rotate`: allows 2-finger re-entry if pointer 2 lifted while pointer 1
    // stayed live.
    bool ended_with_survivor;
    // This recognizer belongs to a clipped photo handle.
    bool photo_handle;
};

enum sequence_mode_kind : uint8_t {
    SEQUENCE_MODE_ON_FIRST_BEGAN,
    SEQUENCE_MODE_ON_FIRST_ENDED,
};
// How `Sequence(first, second)` transitions from `first` to `second` (`LLP 1215.000` D2).
struct sequence_mode {
    enum sequence_mode_kind kind;
    union {
        // `second` unlocks after `first` reaches `Ended` until `max_gap_s` elapses (e.g.
        // `Tap -> Pan`).
        struct {
            // Maximum idle gap between `first::Ended` and `second::Began` (seconds,
            // `> 0.0`).
            double max_gap_s;
        } on_first_ended;
    };
};

struct sequence_edge {
    struct gesture_id first;
    struct gesture_id second;
    struct sequence_mode mode;
    bool unlocked;
    struct f64_option awaiting_deadline;
};

struct u32_active_contact_map {
    struct u32_active_contact_map_entry *at;
    uint32_t count, room;
};

struct gesture_id_recognizer_map {
    struct gesture_id_recognizer_map_entry *at;
    uint32_t count, room;
};

struct u64_gesture_id_list_map {
    struct u64_gesture_id_list_map_entry *at;
    uint32_t count, room;
};

struct gesture_id_gesture_id_pair_set {
    struct gesture_id_gesture_id_pair *at;
    uint32_t count, room;
};

struct sequence_edge_list {
    struct sequence_edge *at;
    uint32_t count, room;
};

struct gesture_id_gesture_id_pair_list {
    struct gesture_id_gesture_id_pair *at;
    uint32_t count, room;
};

// Session-scoped gesture recognizer arena and unified contact table (`LLP 1215.000`).
struct gesture_arena {
    uint32_t next_gesture_id;
    uint64_t next_generation;
    double last_time_s;
    struct u32_active_contact_map contacts;
    struct gesture_id_recognizer_map recognizers;
    struct u64_gesture_id_list_map by_node;
    struct gesture_id_list timed;
    bool needs_reset_check;
    struct u64_set disabled_nodes;
    struct gesture_id_gesture_id_pair_set simultaneous;
    struct gesture_id_gesture_id_pair_set exclusive;
    struct sequence_edge_list sequences;
    struct gesture_id_gesture_id_pair_list require_failure;
};

// Boxed payload for `GestureCommitKind::ReorderDrop` (`8 B` inline, `LLP 1215.004`).
struct reorder_drop_commit {
    // Raw string key of the moved row (decoded, without `"s:"` prefix).
    struct slice item_key;
    // Insertion-before raw string key (`None` denotes logical end of target list).
    struct slice_option before_key;
    // Authored `id` of the source list.
    struct slice from_list_id;
    // Authored `id` of the destination list.
    struct slice to_list_id;
};

enum gesture_commit_kind_kind : uint8_t {
    GESTURE_COMMIT_KIND_SWIPE_RIGHT,
    GESTURE_COMMIT_KIND_SWIPE_LEFT,
    GESTURE_COMMIT_KIND_DETENT_RELEASE,
    GESTURE_COMMIT_KIND_HEIGHT_RELEASE,
    GESTURE_COMMIT_KIND_TRANSFORM_RELEASE,
    GESTURE_COMMIT_KIND_DOUBLE_TAP,
    GESTURE_COMMIT_KIND_LONG_PRESS,
    GESTURE_COMMIT_KIND_PAN_RELEASE,
    GESTURE_COMMIT_KIND_REORDER_DROP,
};
// Committed gesture action kind emitted on pointer release (`LLP 1215.003` D2).
struct gesture_commit_kind {
    enum gesture_commit_kind_kind kind;
    union {
        // Committed translate detent release (`detentrelease(target, velocity)`).
        struct {
            // Settled detent anchor in logical px.
            double target;
            // Signed release velocity in logical px/s.
            double velocity;
        } detent_release;
        // Committed height drag or height detent release (`heightrelease(height,
        // velocity)`).
        struct {
            // Settled non-negative height in logical px.
            double height;
            // Signed release velocity in logical px/s.
            double velocity;
        } height_release;
        // Coalesced `photo-transform` release (`transformrelease(x, y, scale, vx, vy,
        // vscale)`).
        struct {
            // Target X translation in logical px.
            double x;
            // Target Y translation in logical px.
            double y;
            // Positive clamped target scale (`> 0.0`).
            double scale;
            // Release X velocity in logical px/s.
            double vx;
            // Release Y velocity in logical px/s.
            double vy;
            // Release scale velocity in scale units/s.
            double vscale;
        } transform_release;
        // Multi-tap recognizer commit (`dblclick` from `tap(taps=2)`).
        struct {
            // Logical distance from the left edge of the handling box.
            double x;
            // Logical distance from its top edge.
            double y;
        } double_tap;
        // Standalone or sequenced pan recognizer release (`panrelease(vx, vy,
        // PanEvent)`).
        struct {
            // Release X velocity in logical px/s.
            double vx;
            // Release Y velocity in logical px/s.
            double vy;
            // X travel since the pan began, in logical px.
            double dx;
            // Y travel since the pan began, in logical px.
            double dy;
            // Index of the pan's clause in the `gesture` declaration, as combinators
            // count.
            uint32_t clause;
        } pan_release;
        // Drag-to-reorder drop commit (`reorderdrop(item, before, ReorderEvent)`, `LLP
        // 1215.004`).
        struct reorder_drop_commit *reorder_drop;
    };
};

// One committed gesture outcome bound to `node` (`LLP 1215.003` D2).
struct gesture_commit {
    // Node that owns the gesture program.
    uint64_t node;
    // Typed commit kind and validated finite payload.
    struct gesture_commit_kind kind;
};

// Recognizer measurement channel feeding a `SingleProgram`.
enum input_channel : uint8_t {
    // Horizontal pan translation (px).
    INPUT_CHANNEL_PAN_X,
    // Vertical pan translation (px).
    INPUT_CHANNEL_PAN_Y,
    // 2D pan translation (`[dx, dy]`, valid only on `Property::Translate`).
    INPUT_CHANNEL_PAN_XY,
    // Two-finger pinch scale delta.
    INPUT_CHANNEL_PINCH_SCALE,
    // Two-finger rotation in radians (converted to degrees when bound to `Property::Rotate`).
    INPUT_CHANNEL_ROTATE_RADIANS,
};

enum transfer_bounds_kind : uint8_t {
    TRANSFER_BOUNDS_UNBOUNDED,
    TRANSFER_BOUNDS_CLAMP,
    TRANSFER_BOUNDS_RUBBER_BAND,
};
// Canonical transfer bounds in property space (`LLP 1215.001` D1).
struct transfer_bounds {
    enum transfer_bounds_kind kind;
    union {
        // Hard clamp with dynamic overshoot widening on mid-flight spring catch.
        struct {
            // Minimum allowed value.
            double min;
            // Maximum allowed value.
            double max;
        } clamp;
        // Invertible rubber-band resistance outside `[min, max]` with optional hard
        // domain floors.
        struct {
            // Lower 1:1 knee.
            double min;
            // Upper 1:1 knee.
            double max;
            // Attenuation factor in `[MIN_RESISTANCE, 1.0]`.
            double resistance;
            // Optional hard output floor (e.g. `Some(0.0)` for `Height`).
            struct f64_option hard_min;
            // Optional hard output ceiling.
            struct f64_option hard_max;
        } rubber_band;
    };
};

// Signed direction for `ReleaseRule::CommitThreshold`.
enum commit_direction : uint8_t {
    // Commit when projected value `>= threshold`.
    COMMIT_DIRECTION_POSITIVE,
    // Commit when projected value `<= -threshold`.
    COMMIT_DIRECTION_NEGATIVE,
    // Commit on either side when `|projected| >= threshold`.
    COMMIT_DIRECTION_EITHER,
};

enum release_rule_kind : uint8_t {
    RELEASE_RULE_RETURN_TO_REST,
    RELEASE_RULE_SNAP_DETENTS,
    RELEASE_RULE_COMMIT_THRESHOLD,
};
// Release settling rule executed on main at finger lift (`LLP 1215.001` D2).
struct release_rule {
    enum release_rule_kind kind;
    union {
        // Project `current + velocity * projection_tau_s` onto strictly sorted detents.
        struct {
            // Strictly increasing detent anchors (`1..=MAX_DETENTS`).
            struct f64_list detents;
            // Velocity projection horizon in seconds (default `0.15`).
            double projection_tau_s;
        } snap_detents;
        // Commit when projected value crosses `threshold` in `direction`.
        struct {
            // Positive commit distance threshold.
            double threshold;
            // Allowed commit side(s).
            enum commit_direction direction;
            // Velocity projection horizon in seconds (`0.0` for pure position knee).
            double projection_tau_s;
            // Optional target written to `Engine` when committed (if `None`, authored
            // target stays).
            struct f64_option committed_target;
            // Optional rest target written to `Engine` when not committed.
            struct f64_option rest_target;
        } commit_threshold;
    };
};

struct spring_config_option {
    bool some;
    struct spring_config value;
};

struct haptic_threshold_list {
    struct haptic_threshold *at;
    uint32_t count, room;
};

struct companion_binding_list {
    struct companion_binding *at;
    uint32_t count, room;
};

// Single-property bounded Gesture Program (`LLP 1215.001` D1).
struct single_program {
    // Bound node ID.
    uint64_t node;
    // Bound compositor or height property.
    enum property_property property;
    // Input channel from the driving recognizer.
    enum input_channel channel;
    // Multiplier mapping input delta into property space (e.g. `-1.0` for
    // upward-grows-height).
    double input_scale;
    // Bounds / rubber-band transfer in property space.
    struct transfer_bounds bounds;
    // Release projection and target settle rule.
    struct release_rule release;
    // Optional fallback spring when the node has no matching transition in `Engine`.
    struct spring_config_option spring;
    // Threshold haptic cues.
    struct haptic_threshold_list haptics;
    // Secondary `RangeMap` companions (`<= MAX_COMPANIONS`).
    struct companion_binding_list companions;
    // Optional seed value if `(node, property)` is not yet observed in `Engine`.
    struct motion_property_value_option initial_value;
    // Scroll arbitration policy for the underlying recognizer.
    enum scroll_policy scroll;
    // Percentage of the element's layout width that a swipe takes as its knee, over 0 and at
    // most 100.
    struct f64_option knee_percent;
    // Whether a swipe takes the press under it when it reaches its knee, and not only when it
    // commits.
    bool press_ends_at_knee;
};

// Paired `(Translate, Scale)` Gesture Program for photo pan+pinch (`LLP 1215.001` D1, D3).
struct transform_program {
    // Bound node ID.
    uint64_t node;
    // Node transform-origin center `[cx, cy]` in viewport logical px.
    struct f64_x2 center;
    // Minimum scale (`> 0.0`).
    double min_scale;
    // Maximum scale (`>= min_scale`).
    double max_scale;
    // Log-space rubber-band resistance outside `[min_scale, max_scale]`.
    double scale_resistance;
    // Optional pan X/Y clamp `[min_x, max_x, min_y, max_y]` on release.
    struct f64_x4_option pan_bounds;
    // Optional fallback spring on release.
    struct spring_config_option spring;
    // Scroll arbitration policy.
    enum scroll_policy scroll;
};

enum gesture_program_kind : uint8_t {
    GESTURE_PROGRAM_SINGLE,
    GESTURE_PROGRAM_TRANSFORM_PAIR,
};
// Validated main-thread Gesture Program (`LLP 1215.001`).
struct gesture_program {
    enum gesture_program_kind kind;
    union {
        // Single-property program (plus optional `RangeMap` companions).
        struct single_program single;
        // Paired `(Translate, Scale)` pan+pinch program with focal-point coupling.
        struct transform_program transform_pair;
    };
};

enum gesture_clause_kind : uint8_t {
    GESTURE_CLAUSE_PROGRAM,
    GESTURE_CLAUSE_RECOGNIZER,
};
// A validated gesture clause parsed from a `gesture="..."` attribute.
struct gesture_clause {
    enum gesture_clause_kind kind;
    union {
        // A full main-thread `GestureProgram` (with its scroll policy).
        struct gesture_program program;
        // A standalone recognizer spec + scroll policy.
        struct {
            // Recognizer specification.
            struct gesture_spec spec;
            // Scroll-view arbitration policy.
            enum scroll_policy scroll;
        } recognizer;
    };
};

enum dsl_relation_kind : uint8_t {
    DSL_RELATION_SIMULTANEOUS,
    DSL_RELATION_EXCLUSIVE,
    DSL_RELATION_SEQUENCE,
    DSL_RELATION_REQUIRE_FAILURE,
};
// A combinator edge between clause indices (`0`-based) inside a parsed `GestureDsl`.
struct dsl_relation {
    enum dsl_relation_kind kind;
    union {
        // Both clauses may recognize concurrently.
        struct {
            size_t first;
            size_t second;
        } simultaneous;
        // `winner` preempts `loser`.
        struct {
            // Winning clause index.
            size_t winner;
            // Losing clause index.
            size_t loser;
        } exclusive;
        // `second` unlocks after `first`.
        struct {
            // First clause index.
            size_t first;
            // Second clause index.
            size_t second;
            // Handoff mode.
            struct sequence_mode mode;
        } sequence;
        // `waiter` waits until `dependency` fails.
        struct {
            // Waiting clause index.
            size_t waiter;
            // Dependency clause index.
            size_t dependency;
        } require_failure;
    };
};

struct gesture_clause_list {
    struct gesture_clause *at;
    uint32_t count, room;
};

struct dsl_relation_list {
    struct dsl_relation *at;
    uint32_t count, room;
};

// Validated output of `parse_gesture_dsl`.
struct gesture_dsl {
    // Ordered gesture clauses (programs and/or standalone recognizers).
    struct gesture_clause_list clauses;
    // Validated combinator relations referencing `clauses` by 0-based index.
    struct dsl_relation_list relations;
};

struct program_id_property_property_motion_property_value_triple_list {
    struct program_id_property_property_motion_property_value_triple *at;
    uint32_t count, room;
};

// Follows the contacts of one session for a host that must cancel presses itself.
struct press_claim {
    struct u32_f64_x2_pair_list contacts;
    // Where each running drag caught its element.
    struct program_id_property_property_motion_property_value_triple_list caught;
};

// Linear range mapping for secondary companion properties (`LLP 1215.001` D1).
struct range_map {
    // Input domain start (`!= in_max`).
    double in_min;
    // Input domain end.
    double in_max;
    // Output range start.
    double out_min;
    // Output range end.
    double out_max;
    // Whether to clamp `t` to `[0.0, 1.0]`.
    bool clamp;
};

// Secondary scalar property driven alongside a primary `SingleProgram`.
struct companion_binding {
    // Target node ID.
    uint64_t node;
    // Scalar compositor property (`Scale`, `Rotate`, `Opacity`, `Height`).
    enum property_property property;
    // Mapping from primary presented value to companion property value.
    struct range_map map;
};

// Crossing direction filter for a `HapticThreshold`.
enum crossing_direction : uint8_t {
    // Fire only when crossing upward (`Below -> >= value`).
    CROSSING_DIRECTION_RISING,
    // Fire only when crossing downward (`Above -> <= value`).
    CROSSING_DIRECTION_FALLING,
    // Fire on crossings in either direction.
    CROSSING_DIRECTION_BOTH,
    // Fire on crossings in either direction, and answer each of them. A drag that turned back
    // within the hysteresis fires when it leaves the hysteresis on the side it came from.
    CROSSING_DIRECTION_PAIRED,
    // Fire on no crossing. The side of the drag still counts for a later choice.
    CROSSING_DIRECTION_NEVER,
};

// Platform haptic semantic cue (`LLP 1172.012 E16`).
enum haptic_kind : uint8_t {
    // Light detent/selection tick.
    HAPTIC_KIND_SELECTION,
    // Light impact.
    HAPTIC_KIND_IMPACT_LIGHT,
    // Medium impact.
    HAPTIC_KIND_IMPACT_MEDIUM,
    // Commit/confirm threshold pulse.
    HAPTIC_KIND_COMMIT,
};

// One hysteresis-guarded haptic threshold (`LLP 1215.001` D2).
struct haptic_threshold {
    // Threshold position in property space.
    double value;
    // Haptic kind emitted on crossing.
    enum haptic_kind kind;
    // Hysteresis band half-width (`>= 0.0`, default `4.0`).
    double hysteresis;
    // Allowed crossing direction(s).
    enum crossing_direction direction;
};

// Which crossings of its knee a swipe plays a cue for, as `haptic=` says.
enum swipe_haptic : uint8_t {
    // Going out, when a release begins to commit.
    SWIPE_HAPTIC_OUTWARD,
    // Going out, and coming back to where a release does not commit.
    SWIPE_HAPTIC_BOTH,
    // Neither.
    SWIPE_HAPTIC_NONE,
};

// Emitted platform haptic cue.
struct haptic_cue {
    // Node that triggered the haptic.
    uint64_t node;
    // Semantic haptic kind.
    enum haptic_kind kind;
};

// Monotonic, session-scoped identifier for a registered `GestureProgram`.
struct program_id {
    uint32_t value;
};

// Lifecycle phase of a `GestureEvent`.
enum gesture_event_kind : uint8_t {
    // Recognizer activated and claimed its contact(s).
    GESTURE_EVENT_KIND_BEGAN,
    // Continuous recognizer updated its state.
    GESTURE_EVENT_KIND_CHANGED,
    // Recognizer completed cleanly (always preceded by strictly one `Began`).
    GESTURE_EVENT_KIND_ENDED,
    // Recognizer was interrupted or preempted (always preceded by strictly one `Began`).
    GESTURE_EVENT_KIND_CANCELLED,
};

enum gesture_program_event_kind : uint8_t {
    GESTURE_PROGRAM_EVENT_LIFECYCLE,
    GESTURE_PROGRAM_EVENT_PRESENT,
    GESTURE_PROGRAM_EVENT_HAPTIC,
    GESTURE_PROGRAM_EVENT_COMMIT,
};
// Output events produced by `GestureRuntime` for hosts and WASM bridges (`LLP 1215.001` D4).
struct gesture_program_event {
    enum gesture_program_event_kind kind;
    union {
        // Recognizer/program lifecycle transition.
        struct {
            // Program ID.
            struct program_id program_id;
            // Target node ID.
            uint64_t node;
            // Primary property.
            enum property_property property;
            // Transition kind (`Began`, `Changed`, `Ended`, `Cancelled`).
            enum gesture_event_kind kind;
            // Committed target on `Ended` when a detent or commit threshold updated
            // the target.
            struct motion_property_value_option committed_target;
            // Whether a `CommitThreshold` triggered on `Ended`.
            bool committed;
            // Post-transfer release velocity `[vx, vy]`.
            struct f64_x2 velocity;
        } lifecycle;
        // Live presentation value to apply immediately to DOM/native layer while held
        // (`Began`/`Changed`).
        struct {
            // Program ID.
            struct program_id program_id;
            // Target node ID (primary or companion).
            uint64_t node;
            // Target property.
            enum property_property property;
            // Presented value (4-component for `Translate`, scalar in `x` otherwise).
            struct motion_property_value value;
        } present;
        // Threshold haptic cue (`E16`).
        struct haptic_cue haptic;
        // Committed gesture action emitted on clean `Up` release (`LLP 1215.003` D2).
        struct gesture_commit commit;
    };
};

enum hold_outcome_kind : uint8_t {
    HOLD_OUTCOME_LANDED,
    HOLD_OUTCOME_GONE,
};
struct hold_outcome {
    enum hold_outcome_kind kind;
    union {
        struct f64_x4_option landed;
    };
};

// Live geometry of a mounted list, in the coordinate space used by pointer samples.
struct reorder_viewport {
    // Root-space horizontal origin of the scrolled document.
    double document_x;
    // Distance from the adjusted list top to the visible top after clipping.
    double top_clip;
    // Top left of the usable viewport after platform insets.
    struct f64_x2 origin;
    // Usable width and height.
    struct f64_x2 size;
    // Distance from the adjusted top, including any elastic displacement.
    double offset;
    // Greatest resting offset.
    double maximum;
    // Document height.
    double extent;
};

struct reorder_slot_list {
    struct reorder_slot *at;
    uint32_t count, room;
};

// Mounted layout and scroll snapshot for one reorderable list.
struct reorder_list_desc {
    // Scene node ID of the list container.
    uint64_t list_node;
    // Authored `id` attribute (carried in `ReorderEvent.{from, to}`).
    struct slice list_id;
    // Authored `reorderGroup` name (`None` for single-list reorder).
    struct slice_option group;
    // Root-space horizontal origin of the scrolled document.
    double document_x;
    // Distance from the adjusted list top to the visible top after clipping.
    double top_clip;
    // Root/window-space top-left origin `[x, y]` of the scroll viewport.
    struct f64_x2 viewport_origin;
    // Scroll viewport `[width, height]` in logical px/pt.
    struct f64_x2 viewport_size;
    // Current vertical scroll offset including any elastic displacement.
    double scroll_y;
    // Maximum vertical scroll offset (`>= 0`).
    double max_scroll_y;
    // Total unpreviewed list content height.
    double content_extent;
    // Total logical row count in the list (including off-screen virtual rows).
    size_t total_count;
    // Top of the first insertion slot in document coordinates when the list is empty.
    double first_y;
    // Whether a drop into this list takes the keys of several rows.
    bool several;
    // Mounted unique string-keyed rows in ascending logical order.
    struct reorder_slot_list slots;
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    // The left edge and width of each slot in a grid of tiles, all of them mounted. Empty for
    // a list of rows.
    struct f64_x2_list tiles;
#endif
};

enum neighbor_kind : uint8_t {
    NEIGHBOR_UNMOUNTED,
    NEIGHBOR_EDGE,
    NEIGHBOR_KEY,
};
struct neighbor {
    enum neighbor_kind kind;
    union {
        struct slice key;
    };
};

// One mounted row inside a `ReorderListDesc`.
struct reorder_slot {
    // Scene node ID of the row wrapper.
    uint64_t row_node;
    // 0-based logical index in the full list (`0..total_count`).
    size_t logical_index;
    // Decoded raw string key (stripped of `"s:"` prefix).
    struct slice key;
    // Unpreviewed content-space top offset (`>= 0`).
    double y;
    // Measured positive row height (`> 0`).
    double height;
    // Whether this row and the others that are selected move together.
    bool selected;
};

// One mounted `reorderFor` drag grip handle.
struct reorder_handle_desc {
    // Scene node ID of the handle element.
    uint64_t handle_node;
    // Scene node ID of the owning row wrapper.
    uint64_t row_node;
    // Scene node ID of the owning reorderable list.
    uint64_t list_node;
    // Whether the handle (or an ancestor) is currently disabled.
    bool disabled;
};

// High-level lifecycle phase of `ReorderSession`.
enum reorder_phase : uint8_t {
    // No active reorder interaction.
    REORDER_PHASE_IDLE,
    // Pointer down on a handle, waiting for slop activation.
    REORDER_PHASE_ARMED,
    // Actively dragging a lifted overlay across slots/lists.
    REORDER_PHASE_DRAGGING,
    // Drop commit emitted; siblings frozen awaiting committed revision or timeout.
    REORDER_PHASE_HOLDING,
    // Data committed or cancelled; overlay finishing critically-damped settle spring.
    REORDER_PHASE_SETTLING,
    // Interactive keyboard lift session (`Space` / `Arrows` / `Enter` / `Escape`).
    REORDER_PHASE_KEY_ACTIVE,
};

// Visual state for the host's elevated drag overlay.
struct lifted_visual {
    // Source row node ID at drag start.
    uint64_t origin_row_node;
    // Source list node ID at drag start.
    uint64_t origin_list_node;
    // Raw string key of the dragged item.
    struct slice item_key;
    // Initial root/window-space `[x, y, width, height]` of the source row.
    struct f64_x4 origin_rect;
    // Current root/window-space X translation from `origin_rect[0]`.
    double dx;
    // Current root/window-space Y translation from `origin_rect[1]`.
    double dy;
    // Current visual scale (`1.03` while lifted, `1.0` when still or settled).
    double scale;
    // Normalized elevation (`1.0` while lifted, `0.0` when settled).
    double elevation;
    // Current opacity (`1.0` normally, fading to `0.0` if landing row vanished).
    double opacity;
    // Currently mounted row node ID to visually hide (`opacity = 0`) beneath the overlay.
    struct u64_option hidden_row_node;
    // Active target list node ID.
    uint64_t target_list_node;
    // Active insertion-before raw string key (`None` = logical end).
    struct slice_option target_before_key;
    // True during `Holding` or `Settling` while overlay springs to destination.
    bool settling;
};

// Pure-Rust edge auto-scroll command emitted while dragging near a viewport edge.
struct auto_scroll_hint {
    // List node to scroll.
    uint64_t list_node;
    // Axis (`0` = horizontal, `1` = vertical).
    uint8_t axis;
    // Signed scroll velocity in logical px/pt per second.
    double velocity_dp_s;
};

enum reorder_step_action_kind : uint8_t {
    REORDER_STEP_ACTION_MOVE_UP,
    REORDER_STEP_ACTION_MOVE_DOWN,
    REORDER_STEP_ACTION_MOVE_TO_LIST,
};
// Atomic screen-reader action (VoiceOver / TalkBack custom actions).
struct reorder_step_action {
    enum reorder_step_action_kind kind;
    union {
        // Transfer within a group to the mounted end or before the first mounted row.
        uint64_t move_to_list;
    };
};

// Available atomic screen-reader actions for a handle (omitting impossible boundary moves).
struct reorder_available_actions {
    // True when the preceding logical row is mounted.
    bool can_move_up;
    // True when the next row and the insertion point after it are known.
    bool can_move_down;
    // Eligible destination `(list_node, list_id)` pairs in the same `reorderGroup`.
    struct u64_slice_pair_list target_lists;
};

struct armed_state {
    double row_x;
    uint64_t handle_node;
    uint32_t pointer_id;
    struct f64_x2 grab;
    uint64_t origin_list_node;
    struct slice origin_list_id;
    uint64_t origin_row_node;
    struct slice origin_key;
    size_t origin_index;
    double origin_height;
    struct f64_x4 origin_rect;
    struct slice_option group;
    struct slice_option next_key;
};

struct neighbor_x2 {
    struct neighbor at[2];
};

struct companion_list {
    struct companion *at;
    uint32_t count, room;
};

struct active_drag {
    struct u32_option pointer_id;
    struct f64_x2 grab;
    struct f64_x2 pointer;
    uint64_t origin_list_node;
    struct slice origin_list_id;
    uint64_t origin_row_node;
    struct slice origin_key;
    size_t origin_index;
    double origin_height;
    struct f64_x4 origin_rect;
    struct slice_option group;
    struct neighbor_x2 before_drop;
    double row_x;
    uint64_t target_list_node;
    bool gap_resolved;
    struct slice_option target_before_key;
    double dx;
    double dy;
    struct f64_f64_f64_triple_x7 samples;
    uint8_t samples_len;
    struct f64_option hold_deadline_s;
    bool settling;
    bool key_mode;
    bool fading_out;
    // Whether the held row is selected, so that the other selected rows move with it.
    bool whole;
    struct companion_list companions;
    // How many rows have joined the held one.
    uint64_t joined;
};

// A selected row that has joined the held one. It keeps its height after it leaves the window.
struct companion {
    uint64_t id;
    struct slice key;
    size_t index;
    double height;
    // Where the overlay shows it, from the top of the held row.
    double place;
};

struct u64_reorder_list_desc_map {
    struct u64_reorder_list_desc_map_entry *at;
    uint32_t count, room;
};

struct u64_reorder_handle_desc_map {
    struct u64_reorder_handle_desc_map_entry *at;
    uint32_t count, room;
};

struct armed_state_option {
    bool some;
    struct armed_state value;
};

struct active_drag_option {
    bool some;
    struct active_drag value;
};

struct u64_shift_map {
    struct u64_shift_map_entry *at;
    uint32_t count, room;
};

// Session-scoped pure-Rust drag-to-reorder state machine (`LLP 1215.004`, P12).
struct reorder_session {
    struct u64_reorder_list_desc_map lists;
    struct u64_list list_order;
    struct u64_reorder_handle_desc_map handles;
    struct armed_state_option armed;
    struct active_drag_option active;
    // Mounted sibling row nodes currently holding non-zero displacement in `Engine`.
    struct u64_shift_map displaced_targets;
    // Synthetic `Engine` sibling keys created during the current session (cleaned on
    // idle/unmount).
    struct u64_set seeded_siblings;
};

// How far an item moves to make room. Only a build with tiles has a sideways part.
struct shift {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    double x;
#endif
    double y;
};

enum haptic_side : uint8_t {
    HAPTIC_SIDE_BELOW,
    // Within the hysteresis since the drag began.
    HAPTIC_SIDE_NEUTRAL,
    // Within the hysteresis after an upward crossing.
    HAPTIC_SIDE_ROSE,
    // Within the hysteresis after a downward crossing.
    HAPTIC_SIDE_FELL,
    HAPTIC_SIDE_ABOVE,
};

struct haptic_side_x16 {
    enum haptic_side at[16];
};

struct schmitt_tracker {
    struct haptic_side_x16 sides;
};

struct active_single {
    struct hold_token token;
    struct motion_property_value caught_value;
    double caught_scalar;
    double origin_scalar;
    struct f64_x2 began_input;
    double last_presented_scalar;
    double dyn_clamp_min;
    double dyn_clamp_max;
    struct schmitt_tracker haptics;
};

struct hold_token_option {
    bool some;
    struct hold_token value;
};

struct active_transform {
    struct transform_hold pair;
    struct hold_token_option rotate_token;
    struct motion_property_value caught_translate;
    struct f64_x2 anchor_focal;
    struct f64_x2 last_pan_tr;
    double last_pinch_scale;
    double last_rotate_rad;
    bool pan_active;
    bool pinch_active;
    bool rotate_active;
    struct f64_x2 cur_translate;
    double cur_scale;
    double cur_rotate_deg;
};

struct active_single_option {
    bool some;
    struct active_single value;
};

struct gesture_id_option {
    bool some;
    struct gesture_id value;
};

struct active_transform_option {
    bool some;
    struct active_transform value;
};

struct hold_start_option {
    bool some;
    struct hold_start value;
};

enum registered_program_kind : uint8_t {
    REGISTERED_PROGRAM_SINGLE,
    REGISTERED_PROGRAM_TRANSFORM_PAIR,
    REGISTERED_PROGRAM_RECOGNIZER,
};
struct registered_program {
    enum registered_program_kind kind;
    union {
        struct {
            struct program_id id;
            struct gesture_id gesture_id;
            struct single_program program;
            struct active_single_option active;
        } single;
        struct {
            struct program_id id;
            struct gesture_id pan_id;
            struct gesture_id pinch_id;
            struct gesture_id_option rotate_id;
            struct transform_program program;
            struct active_transform_option active;
        } transform_pair;
        struct {
            struct program_id id;
            struct gesture_id gesture_id;
            uint64_t node;
            uint32_t clause;
            struct hold_start_option active;
            bool release_only;
        } recognizer;
    };
};

struct program_id_registered_program_map {
    struct program_id_registered_program_map_entry *at;
    uint32_t count, room;
};

struct gesture_id_program_id_map {
    struct gesture_id_program_id_map_entry *at;
    uint32_t count, room;
};

// Per-platform default touch feel constants (`LLP 1215.002` D2).
//
// Hosts opt into their native platform feel via `GestureRuntime::set_platform_feel`; leaving it
// unset preserves deterministic cross-platform reference defaults.
struct platform_feel {
    // Pan activation slop in logical points / dp.
    double slop;
    // Velocity projection horizon (seconds) for detent snapping.
    double deceleration_tau_s;
    // Default settle spring config.
    struct spring_config spring;
};

struct platform_feel_option {
    bool some;
    struct platform_feel value;
};

// Session-scoped runtime combining `GestureArena` and `GestureProgram` sessions over an `Engine`
// (`LLP 1215.001`).
struct gesture_runtime {
    struct gesture_arena arena;
    uint32_t next_program_id;
    struct program_id_registered_program_map programs;
    struct gesture_id_program_id_map by_gesture;
    struct platform_feel_option feel;
    struct reorder_session reorder;
};

enum gesture_error_kind : uint8_t {
    GESTURE_ERROR_INVALID_SAMPLE,
    GESTURE_ERROR_INVALID_SPEC,
    GESTURE_ERROR_CONTACT_LIMIT_EXCEEDED,
    GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED,
    GESTURE_ERROR_UNKNOWN_GESTURE,
    GESTURE_ERROR_CONFLICTING_RELATION,
    GESTURE_ERROR_CYCLIC_RELATION,
    GESTURE_ERROR_DEPTH_EXCEEDED,
    GESTURE_ERROR_UNOBSERVED_SLOT,
    GESTURE_ERROR_ENGINE_REFUSED,
};
// Actionable refusal returned by gesture registration, arbitration, or stepping (`P13`).
struct gesture_error {
    enum gesture_error_kind kind;
    union {
        // Non-finite coordinate, negative/NaN timestamp, or backwards clock sample.
        struct slice invalid_sample;
        // Invalid recognizer or program specification parameter.
        struct slice invalid_spec;
        // Contradictory or self-referential combinator relation.
        struct slice conflicting_relation;
        // Target `(node, property)` is not observed in `Engine` and has no
        // `initial_value`.
        struct {
            // Target node ID.
            uint64_t node;
            // Target property.
            enum property_property property;
        } unobserved_slot;
        // Underlying `Engine` refused a value or clock operation.
        struct engine_error engine_refused;
    };
};

// Phase of a pointer contact sample.
enum pointer_phase : uint8_t {
    // Contact touched down.
    POINTER_PHASE_DOWN,
    // Active contact moved.
    POINTER_PHASE_MOVE,
    // Contact lifted cleanly.
    POINTER_PHASE_UP,
    // Contact cancelled by OS, browser, or interruption.
    POINTER_PHASE_CANCEL,
    // Browser lost pointer capture on the owning element.
    POINTER_PHASE_LOST_CAPTURE,
};

// Logical distances from the system's leading and trailing screen edges.
struct edge_distances {
    // Distance from the leading screen edge (left in LTR, right in RTL), in logical px.
    double leading;
    // Distance from the trailing screen edge (right in LTR, left in RTL), in logical px.
    double trailing;
};

// One typed pointer contact sample in viewport logical coordinates (`LLP 1215.000` D1).
struct pointer_sample {
    // Host pointer identifier.
    uint32_t pointer_id;
    // Contact phase.
    enum pointer_phase phase;
    // Viewport X coordinate in logical px / points.
    double x;
    // Viewport Y coordinate in logical px / points.
    double y;
    // Monotonic timestamp in seconds (`>= 0.0`).
    double time_s;
    // Host-resolved distances from leading/trailing system gesture edges.
    struct edge_distances edge;
};

// Scroll axes of an ancestor native scroller.
enum scroll_axes : uint8_t {
    // Not scrollable.
    SCROLL_AXES_NONE,
    // Horizontally scrollable.
    SCROLL_AXES_HORIZONTAL,
    // Vertically scrollable.
    SCROLL_AXES_VERTICAL,
    // Scrollable on both axes.
    SCROLL_AXES_BOTH,
};

// Native delegate arbitration answer for one `(gesture, ancestor_scroller)` pair (`P11`).
struct scroll_decision {
    // Maps to UIKit `shouldRecognizeSimultaneouslyWith`.
    bool allow_simultaneous;
    // Maps to UIKit `shouldRequireFailureOf` (gesture waits for scroller to fail).
    bool require_scroll_failure;
    // Maps to Android `requestDisallowInterceptTouchEvent(true)` / UIKit inner claim.
    bool block_scroll_intercept;
};

// 6-bit CSS `touch-action` permission bitmask (`LLP 1215.000` D3).
//
// Intersection is bitwise AND (`none = 0` strictly absorbs), making invalid CSS keyword
// combinations mathematically unrepresentable.
struct types_touch_action {
    uint8_t value;
};

enum relation_kind : uint8_t {
    RELATION_SIMULTANEOUS,
    RELATION_EXCLUSIVE,
    RELATION_SEQUENCE,
    RELATION_REQUIRE_FAILURE,
};
// Bounded cross-recognizer combinator edge (`LLP 1215.000` D2).
struct relation {
    enum relation_kind kind;
    union {
        // Both recognizers may be active simultaneously on overlapping contacts.
        struct {
            struct gesture_id first;
            struct gesture_id second;
        } simultaneous;
        // When `winner` enters `Began`, `loser` fails or cancels (`Cancelled` emitted
        // before `Began`).
        struct {
            // Higher-priority recognizer.
            struct gesture_id winner;
            // Lower-priority recognizer.
            struct gesture_id loser;
        } exclusive;
        // `second` cannot recognize until `first` satisfies `mode`.
        struct {
            // Leading recognizer.
            struct gesture_id first;
            // Following recognizer.
            struct gesture_id second;
            // Continuous handoff vs discrete gap window.
            struct sequence_mode mode;
        } sequence;
        // `waiter` buffers recognition until `dependency` reaches `Failed`.
        struct {
            // Deferred recognizer.
            struct gesture_id waiter;
            // Recognizer that must fail first.
            struct gesture_id dependency;
        } require_failure;
    };
};

// One deterministic event emitted by `GestureArena`.
struct gesture_event {
    // Recognizer that emitted the event.
    struct gesture_id gesture_id;
    // Node owning the recognizer.
    uint64_t node;
    // Lifecycle transition kind.
    enum gesture_event_kind kind;
    // Event timestamp in seconds.
    double time_s;
    // Typed gesture measurement payload.
    struct gesture_payload payload;
};

// One declaration for a native animation, in seconds.
struct native_timing {
    // `linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`, a spring, then
    // `cubic-bezier()`.
    uint32_t curve;
    // How long the change runs. A spring's is its settle time.
    float duration;
    // How long the change waits. A negative delay starts it partway.
    float delay;
    // The spring constant of curve 5.
    float stiffness;
    // The damping of curve 5.
    float damping;
    // The mass of curve 5.
    float mass;
    // The control points of curve 6: `x1`, `y1`, `x2`, `y2`.
    struct f32_x4 points;
};

enum parse_error_kind : uint8_t {
    PARSE_ERROR_EMPTY,
    PARSE_ERROR_UNKNOWN_PROPERTY,
    PARSE_ERROR_BAD_TIME,
    PARSE_ERROR_BAD_EASING,
    PARSE_ERROR_BAD_SHAPE,
    PARSE_ERROR_BAD_ARGUMENTS,
    PARSE_ERROR_INVALID,
    PARSE_ERROR_BAD_VALUE,
    PARSE_ERROR_INVALID_ANIMATION,
    PARSE_ERROR_SPRING_IN_ANIMATION,
};
// Why a shorthand was refused.
struct parse_error {
    enum parse_error_kind kind;
    union {
        // A property name outside `all` and the supported `Property` names.
        struct slice unknown_property;
        // A time without `s`/`ms`, or not a number; in a transition, a bare number.
        struct slice bad_time;
        // A transition's part that is neither a time nor an easing this parser knows (an
        // animation's easing refuses with `ParseError::BadValue`).
        struct slice bad_easing;
        // A declaration that breaks the shorthand's shape (a third time, a part given
        // twice, too many parts, a keyframes body out of form): the sentence that says
        // which.
        struct slice bad_shape;
        // A known easing function given arguments it does not take.
        struct {
            // The function as written.
            struct slice text;
            // Its name, from `EASING_FUNCTIONS`.
            struct slice function;
        } bad_arguments;
        // Parsed, but the evaluator refuses it.
        struct transition_error invalid;
        // A value outside its property's grammar (LLP 1055 D6): the sentence that says
        // which value and what the property takes.
        struct slice bad_value;
        // Parsed, but the animation sampler refuses it (LLP 1055 D5).
        struct animation_error invalid_animation;
        // `-exact-spring()` where an animation's easing goes.
        struct slice spring_in_animation;
    };
};

// One absolute path command.
struct path_command {
    // The command's letter, upper case (absolute).
    uint8_t verb;
    // Its numbers, the first `arity` of them; an arc's flags are 0 or 1.
    struct f64_x7 args;
};

struct path_command_list {
    struct path_command *at;
    uint32_t count, room;
};

// A path's data, every command absolute.
struct path_value {
    struct path_command_list value;
};

// One sample: the spring's state relative to its target.
struct spring_sample {
    // Distance from the target.
    double displacement;
    // Rate of change of displacement.
    double velocity;
};

enum regime_kind : uint8_t {
    REGIME_UNDER,
    REGIME_CRIT,
    REGIME_OVER,
};
struct regime {
    enum regime_kind kind;
    union {
        struct {
            double alpha;
            double omega_d;
        } under;
        double crit;
        struct {
            double r1;
            double r2;
        } over;
    };
};

enum time_eval_kind : uint8_t {
    TIME_EVAL_UNDER,
    TIME_EVAL_CRIT,
    TIME_EVAL_OVER,
};
struct time_eval {
    enum time_eval_kind kind;
    union {
        struct {
            double first;
            double second;
            double third;
        } under;
        struct {
            double first;
            double second;
        } crit;
        struct {
            double first;
            double second;
        } over;
    };
};

// Time-invariant per-lane coefficients for repeated evaluation of one spring release.
struct lane {
    double a;
    double b;
    double vc;
    double vs;
};

// One keyframe of a lowered spring: an offset in `[0, 1]` and the absolute value there.
// Consecutive keyframes interpolate linearly.
struct spring_keyframe {
    // Position within the animation, `0` at start and `1` at the end.
    double offset;
    // The property value at that offset.
    double value;
};

enum transition_property_kind : uint8_t {
    TRANSITION_PROPERTY_ALL,
    TRANSITION_PROPERTY_PROPERTY,
    TRANSITION_PROPERTY_BORDER_COLOR,
    TRANSITION_PROPERTY_FILTER,
    TRANSITION_PROPERTY_TRANSFORM,
};
// What a transition applies to (`transition-property`).
struct transition_property {
    enum transition_property_kind kind;
    union {
        // One named property; `box-shadow` names its colour half too.
        enum property_property property;
    };
};

enum timing_function_kind : uint8_t {
    TIMING_FUNCTION_EASING,
    TIMING_FUNCTION_SPRING,
};
// How a transition progresses (`transition-timing-function`).
struct timing_function {
    enum timing_function_kind kind;
    union {
        // A CSS easing over the authored duration.
        struct easing easing;
        // A spring; the duration is derived from the spring, not authored.
        struct spring_config spring;
    };
};

// One `transition` declaration: property, duration, delay, timing function.
struct transition {
    // What it applies to.
    struct transition_property property;
    // `transition-duration`, seconds. Must be `0` for a spring.
    double duration;
    // `transition-delay`, seconds. Negative starts partway through (easing only).
    double delay;
    // The curve.
    struct timing_function timing;
};

struct transition_list {
    struct transition *at;
    uint32_t count, room;
};

// A node's `transition` row: zero to `MAX_TRANSITIONS` declarations.
struct transitions {
    struct transition_list value;
};

// What a running transition looks like at one instant.
struct running_sample {
    struct motion_property_value value;
    struct motion_property_value velocity;
    bool done;
};

struct property_property_motion_property_value_pair {
    enum property_property first;
    struct motion_property_value second;
};

struct animations_parser {
    bool (*call)(struct slice, struct animations *out, struct parse_error *error);
};

struct keyframes_parser {
    bool (*call)(struct slice, struct keyframes *out, struct parse_error *error);
};

struct animation_direction_option {
    bool some;
    enum animation_direction value;
};

struct fill_mode_option {
    bool some;
    enum fill_mode value;
};

struct grammars_ref_option {
    bool some;
    const struct grammars *value;
};

struct property_property_list {
    enum property_property *at;
    uint32_t count, room;
};

struct f64_easing_ref_motion_property_value_triple_list {
    struct f64_easing_ref_motion_property_value_triple *at;
    uint32_t count, room;
};

struct f64_easing_ref_motion_property_value_triple {
    double first;
    const struct easing *second;
    struct motion_property_value third;
};

struct motion_property_value_motion_property_value_f64_triple {
    struct motion_property_value first;
    struct motion_property_value second;
    double third;
};

struct animation_play_list {
    struct animation_play *at;
    uint32_t count, room;
};

struct played_curve_option {
    bool some;
    struct played_curve value;
};

struct gesture_event_list {
    struct gesture_event *at;
    uint32_t count, room;
};

struct active_contact_ref_active_contact_ref_pair {
    const struct active_contact *first;
    const struct active_contact *second;
};

struct active_contact_ref_active_contact_ref_pair_option {
    bool some;
    struct active_contact_ref_active_contact_ref_pair value;
};

struct gesture_id_gesture_id_pair {
    struct gesture_id first;
    struct gesture_id second;
};

struct u64_property_property_pair {
    uint64_t first;
    enum property_property second;
};

struct u64_named_timeline_f64_x2_triple {
    uint64_t first;
    struct named_timeline second;
    struct f64_x2 third;
};

struct spring_descriptor_option {
    bool some;
    struct spring_descriptor value;
};

struct spring_frames_option {
    bool some;
    struct spring_frames value;
};

struct named_timeline_f64_x2_pair {
    struct named_timeline first;
    struct f64_x2 second;
};

struct named_timeline_f64_x2_pair_option {
    bool some;
    struct named_timeline_f64_x2_pair value;
};

struct played_transition_option {
    bool some;
    struct played_transition value;
};

struct path_value_option {
    bool some;
    struct path_value value;
};

struct motion_property_value_x2 {
    struct motion_property_value at[2];
};

struct motion_property_value_x2_option {
    bool some;
    struct motion_property_value_x2 value;
};

struct transform_hold_option {
    bool some;
    struct transform_hold value;
};

struct gesture_program_event_list {
    struct gesture_program_event *at;
    uint32_t count, room;
};

struct gesture_commit_kind_option {
    bool some;
    struct gesture_commit_kind value;
};

struct haptic_threshold_list_option {
    bool some;
    struct haptic_threshold_list value;
};

struct transition_property_option {
    bool some;
    struct transition_property value;
};

struct linear_stop_list_option {
    bool some;
    struct linear_stop_list value;
};

struct motion_property_value_motion_property_value_pair {
    struct motion_property_value first;
    struct motion_property_value second;
};

struct gesture_id_gesture_id_gesture_id_option_triple {
    struct gesture_id first;
    struct gesture_id second;
    struct gesture_id_option third;
};

struct scroll_decision_option {
    bool some;
    struct scroll_decision value;
};

struct program_id_property_property_motion_property_value_triple {
    struct program_id first;
    enum property_property second;
    struct motion_property_value third;
};

struct property_property_x27 {
    enum property_property at[27];
};

struct property_property_x11 {
    enum property_property at[11];
};

struct property_property_option {
    bool some;
    enum property_property value;
};

struct hold_outcome_option {
    bool some;
    struct hold_outcome value;
};

struct engine_presentation_list {
    struct engine_presentation *at;
    uint32_t count, room;
};

struct reorder_list_desc_list {
    struct reorder_list_desc *at;
    uint32_t count, room;
};

struct reorder_handle_desc_list {
    struct reorder_handle_desc *at;
    uint32_t count, room;
};

struct bool_gesture_program_event_list_pair {
    bool first;
    struct gesture_program_event_list second;
};

struct auto_scroll_hint_option {
    bool some;
    struct auto_scroll_hint value;
};

struct gesture_program_event_list_option {
    bool some;
    struct gesture_program_event_list value;
};

struct reorder_viewport_option {
    bool some;
    struct reorder_viewport value;
};

struct lifted_visual_option {
    bool some;
    struct lifted_visual value;
};

struct step_position_x4 {
    enum step_position at[4];
};

struct parse_role_option {
    bool some;
    enum parse_role value;
};

struct program_id_list {
    struct program_id *at;
    uint32_t count, room;
};

struct program_id_list_gesture_dsl_pair {
    struct program_id_list first;
    struct gesture_dsl second;
};

struct native_timing_option {
    bool some;
    struct native_timing value;
};

struct engine_slot_option {
    bool some;
    struct engine_slot value;
};

struct engine_slot_ref_list {
    const struct engine_slot **at;
    uint32_t count, room;
};

struct f64_easing_pair {
    double first;
    struct easing second;
};

struct phase_f64_pair {
    enum phase first;
    double second;
};

struct reorder_list_desc_ref_size_pair {
    const struct reorder_list_desc *first;
    size_t second;
};

struct reorder_list_desc_ref_size_pair_option {
    bool some;
    struct reorder_list_desc_ref_size_pair value;
};

struct reorder_list_desc_ref_slice_option_pair {
    const struct reorder_list_desc *first;
    struct slice_option second;
};

struct reorder_list_desc_ref_slice_option_pair_option {
    bool some;
    struct reorder_list_desc_ref_slice_option_pair value;
};

struct gesture_program_event_option {
    bool some;
    struct gesture_program_event value;
};

struct motion_property_value_bool_pair {
    struct motion_property_value first;
    bool second;
};

struct f64_motion_property_value_list_pair {
    double first;
    struct motion_property_value_list second;
};

struct f64_motion_property_value_list_pair_option {
    bool some;
    struct f64_motion_property_value_list_pair value;
};

struct parse_role_x7 {
    enum parse_role at[7];
};

struct slice_property_property_list_map {
    struct slice_property_property_list_map_entry *at;
    uint32_t count, room;
};

struct gesture_error_option {
    bool some;
    struct gesture_error value;
};

struct animations_option {
    bool some;
    struct animations value;
};

struct rgba_slice_option_pair {
    struct rgba first;
    struct slice_option second;
};

struct rgba_option {
    bool some;
    struct rgba value;
};

struct slice_rgba_slice_option_triple_list {
    struct slice_rgba_slice_option_triple *at;
    uint32_t count, room;
};

struct slice_rgba_slice_option_triple {
    struct slice first;
    struct rgba second;
    struct slice_option third;
};

struct property_property_x5 {
    enum property_property at[5];
};

struct pointer_phase_u64_list_pair {
    enum pointer_phase first;
    struct u64_list second;
};

struct pointer_phase_u64_list_pair_option {
    bool some;
    struct pointer_phase_u64_list_pair value;
};

struct haptic_cue_list {
    struct haptic_cue *at;
    uint32_t count, room;
};

struct gesture_commit_list {
    struct gesture_commit *at;
    uint32_t count, room;
};

struct step_position_list {
    enum step_position *at;
    uint32_t count, room;
};

struct parse_role_list {
    enum parse_role *at;
    uint32_t count, room;
};

struct u32_active_contact_map_entry {
    uint32_t key;
    struct active_contact value;
};

struct u64_transitions_map_entry {
    uint64_t key;
    struct transitions value;
};

struct u64_property_property_pair_engine_slot_map_entry {
    struct u64_property_property_pair key;
    struct engine_slot value;
};

struct u64_animation_play_list_map_entry {
    uint64_t key;
    struct animation_play_list value;
};

struct u64_velocity_tracker_map_entry {
    uint64_t key;
    struct velocity_tracker value;
};

struct u64_transition_map_entry {
    uint64_t key;
    struct transition value;
};

struct u64_joining_map_entry {
    uint64_t key;
    struct joining value;
};

struct u64_path_track_map_entry {
    uint64_t key;
    struct path_track value;
};

struct gesture_id_recognizer_map_entry {
    struct gesture_id key;
    struct recognizer value;
};

struct u64_gesture_id_list_map_entry {
    uint64_t key;
    struct gesture_id_list value;
};

struct u64_reorder_list_desc_map_entry {
    uint64_t key;
    struct reorder_list_desc value;
};

struct u64_shift_map_entry {
    uint64_t key;
    struct shift value;
};

struct program_id_registered_program_map_entry {
    struct program_id key;
    struct registered_program value;
};

struct gesture_id_program_id_map_entry {
    struct gesture_id key;
    struct program_id value;
};

struct u64_reorder_handle_desc_map_entry {
    uint64_t key;
    struct reorder_handle_desc value;
};

struct slice_property_property_list_map_entry {
    struct slice key;
    struct property_property_list value;
};

#include "support.h"
#include "debug.h"

// ---- motion/src/animation.rs -------------------------------------------------------------------

// Most animations one node may declare.
enum : size_t { MAX_ANIMATIONS = 8 };
// Most keyframes one `@keyframes` rule may hold.
enum : size_t { MAX_KEYFRAMES = 32 };
// Most values one keyframe declares: one per property, and one per axis of a
// `font-variation-settings`.
enum : size_t { ANIMATION_MAX_VALUES = 34 };
// The CSS keyword.
struct slice animation_direction_name(enum animation_direction self);
// From the wire discriminant.
struct animation_direction_option animation_direction_from_wire(uint8_t v);
// The CSS keyword.
struct slice fill_mode_name(enum fill_mode self);
// From the wire discriminant.
struct fill_mode_option fill_mode_from_wire(uint8_t v);
bool fill_mode_backwards(enum fill_mode self);
bool fill_mode_forwards(enum fill_mode self);
// A property's value under an appearance.
struct motion_property_value_option animation_keyframe_get(const struct animation_keyframe *self, enum property_property property, bool dark);
void animation_error_put(struct builder *b, struct animation_error self);
static inline struct slice animation_error_text(struct animation_error self) {
    struct builder b = {};
    animation_error_put(&b, self);
    return built(&b);
}
struct animation animation_default(void);
struct property_property_list animation_properties_in_mask(uint32_t mask);
// Bitmask of every property some keyframe declares (`1 << (p as u32)`).
uint32_t keyframes_property_mask(const struct keyframes *self);
// Every property some keyframe declares, in wire order.
struct property_property_list keyframes_properties(const struct keyframes *self);
// Whether a presenter needs two independent scale tracks.
bool keyframes_has_scale_pair(const struct keyframes *self);
// Every `transform` that some keyframe declares, in offset order.
struct transform_list_ref_list keyframes_transforms(const struct keyframes *self);
// Check the rule's shape.
bool keyframes_validate(const struct keyframes *self, struct animation_error *error);
// Run `f` on the resolved track for `property` without heap allocation up to `MAX_KEYFRAMES`.
// Passes whether any keyframe declared `property`.
struct f64_option keyframes_with_track_f64_option(const struct keyframes *self, enum property_property property, struct motion_property_value underlying, bool dark, const struct easing *easing, struct f64_option (*f)(void *context, struct f64_easing_ref_motion_property_value_triple_list, bool), void *context);
// Run `f` on the resolved track for `property` without heap allocation up to `MAX_KEYFRAMES`.
// Passes whether any keyframe declared `property`.
struct motion_property_value_option keyframes_with_track_motion_property_value_option(const struct keyframes *self, enum property_property property, struct motion_property_value underlying, bool dark, const struct easing *easing, struct motion_property_value_option (*f)(void *context, struct f64_easing_ref_motion_property_value_triple_list, bool), void *context);
// Check every rule the sampler relies on.
bool animation_validate(const struct animation *self, struct animation_error *error);
// Local time (seconds since the animation started, delay included) at which it ends; infinite for
// an infinite iteration count.
double animation_end_time(const struct animation *self);
// The phase at local time `t` (Web Animations §4.5.8, positive rate).
enum phase animation_phase(const struct animation *self, double t);
// The directed progress at local time `t`, or `None` when the animation has no effect then
// (outside its active interval without a fill).
struct f64_option animation_directed_progress(const struct animation *self, double t);
// Fill and step easing depend on the phase even when the active time is unchanged.
struct phase_f64_pair animation_sample_time(const struct animation *self, double t);
// `Animation::directed_progress`, and CSS Easing 1 §3.2's before flag: set in the before phase
// going forwards and in the after phase going backwards (Web Animations 1, "calculating the
// transformed progress").
struct f64_bool_pair_option animation_directed(const struct animation *self, double t);
// `Animation::sample` under an appearance: a keyframe's `light-dark()` colour takes its dark
// value when `dark` (LLP 1062 D9).
struct motion_property_value_option animation_sample_in(const struct animation *self, double t, enum property_property property, struct motion_property_value underlying, bool dark);
// The two values that `p` falls between, and the eased progress from the first to the second.
struct motion_property_value_motion_property_value_f64_triple animation_segment(struct f64_easing_ref_motion_property_value_triple_list track, double p, bool before);
// No animation (`animation: none`).
extern const struct animations ANIMATIONS_NONE;
// Check every entry.
bool animations_validate(const struct animations *self, struct animation_error *error);
// Local time at which the last entry ends; zero for none, infinite when one is endless.
double animations_end_time(const struct animations *self);
// `Animations::validate`, and every entry runs to an end: the rule for an
// `-exact-exit-animation`, whose node is removed when it ends (LLP 1063).
bool animations_validate_ending(const struct animations *self, struct animation_error *error);
// ---- motion/src/animation/parse.rs -------------------------------------------------------------

extern const struct grammars GRAMMARS;
#if EXACT_WASM
// The grammars, once linked (`link`). Only a wasm artifact reads it.
extern thread_local struct grammars_ref_option PARSE_LINKED;
#endif
// Parse the shorthand. Names stay unresolved (no keyframes) until `Animations::resolve`. On the
// web, once linked (`link`).
bool animations_parse(struct slice text, struct animations *out, struct parse_error *error);
// Keep each shorthand position until the compiler has applied the longhands. Even an unnamed
// entry can supply a duration to a new name.
bool animations_parse_for_longhands(struct slice text, struct animations *out, struct parse_error *error);
bool animations_grammar_false(struct slice text, struct animations *out, struct parse_error *error);
bool animations_grammar_true(struct slice text, struct animations *out, struct parse_error *error);
// The shorthand, every longhand spelled out, as CSS reads it.
struct slice animations_css(const struct animations *self);
// The eight longhands `animation` sets, in CSS's order.
extern const struct slice_list LONGHANDS;
// Set one longhand from one item of its list (CSS Animations 1 §4).
bool animation_set_longhand(struct animation *self, struct slice name, struct slice value, struct parse_error *error);
// Does this scale declaration need separate tracks after resolving percentages?
bool keyframes_is_scale_pair(struct slice value);
// Parse a keyframes body: `<selectors>{<property>:<value>;…}…`. Keyframes sharing an offset and
// timing function merge (a later value wins); the result is in offset order, stable for equal
// offsets. On the web, once linked (`link`).
bool keyframes_parse(struct slice text, struct keyframes *out, struct parse_error *error);
bool keyframes_grammar(struct slice text, struct keyframes *out, struct parse_error *error);
// The body as CSS (percentages, CSS units), for a web host's `@keyframes name { … }`.
struct slice keyframes_css(const struct keyframes *self);
// An easing in CSS.
struct slice parse_easing_css(const struct easing *e);
void parse_write_easing_css(struct builder *out, const struct easing *e);
void parse_write_css_ident(struct builder *out, struct slice name);
// The part `word` gives, now taken; `None` where the shorthand is refused: a third time, a word
// written as a time that is none (`1.2.3s`), or a word no free part takes.
struct parse_role_option parse_slots_take(struct parse_slots *self, struct slice word);
// Give `role`'s part, as a word of that kind would: false when it is given already, or a time is
// given a third time.
bool parse_slots_fill(struct parse_slots *self, enum parse_role role);
// Whether `part` is an easing where an animation's goes: an easing keyword or function in any
// case (`word::is_easing`), or `spring()`, which is refused there by name.
bool parse_is_easing(struct slice part);
// A name as an animation holds it: without its quotes, and `none` in any case as `none`.
struct slice parse_held_name(struct slice part);
// Why `part` fits no part of the animation `decl` still has free; `name` is the name it has, if
// any.
struct slice parse_left_over(struct slice part, struct slice decl, struct slice name);
bool parse_easing_only(struct slice part, struct easing *out, struct parse_error *error);
struct f64_option parse_count(struct slice part);
struct animation_direction_option parse_direction(struct slice part);
struct fill_mode_option parse_fill(struct slice part);
// `running` or `paused`, in any case: whether it is paused.
struct bool_option parse_play_state(struct slice part);
// A CSS `<custom-ident>` (or a quoted string): not a CSS-wide keyword nor `default`, which CSS
// also reserves (CSS Values 4 §4.2).
bool parse_is_name(struct slice part);
struct f64_option parse_length(struct slice value);
struct property_property_motion_property_value_motion_property_value_option_triple_list parsed_values_as_slice(const struct parsed_values *self);
// One declaration's values: usually one property's, a `light-dark()` colour's dark value beside
// it (LLP 1062 D9), and `box-shadow`'s two halves, its geometry and its colour.
bool parse_keyframe_values(enum property_property property, struct slice value, struct parsed_values *out, struct parse_error *error);
bool parse_keyframe_value(enum property_property property, struct slice value, struct motion_property_value *out, struct parse_error *error);
// The most axes one `font-variation-settings` names, as the kernel's row holds them.
enum : size_t { PARSE_MAX_AXES = 8 };
// ---- motion/src/animation/schedule.rs ----------------------------------------------------------

// Next local time at which this property needs sampling. `Some(t)` means continuous motion now; a
// later time is a step, keyframe or phase edge. A paused or finished animation needs no wake. The
// executor compares the sample with its last presentation before painting an edge.
struct f64_option animation_next_change(const struct animation *self, double t, enum property_property property, struct motion_property_value underlying, bool dark);
// ---- motion/src/color.rs -----------------------------------------------------------------------

// Parse a legacy colour in premultiplied sRGB or, after `css::link_wide`, a modern colour in
// unclipped premultiplied Oklab (CSS Color 4 §12.1). Return `None` for invalid input and for
// `currentColor`, which the caller resolves.
struct motion_property_value_option motion_color_parse(struct slice text);
// A colour value as CSS reads it, straight alpha: `rgba(r, g, b, a)`, or `oklab(l a b / a)` for
// an Oklab one, which keeps its space and gamut.
struct slice color_css(struct motion_property_value v);
void color_write_css(struct builder *out, struct motion_property_value v);
// ---- motion/src/color/css.rs -------------------------------------------------------------------

// Opaque black, the spec's default style.
extern const struct rgba RGBA_BLACK;
// Enable `lab()`, `lch()`, `oklab()`, `oklch()` and `color()` in the compiler's motion values.
// Canvas `parse` and `parse_exact` accept these forms without this call.
void css_link_wide(void);
// A wide colour as a motion value, once the wide forms are linked.
struct motion_property_value_option css_motion_value(struct wide w);
// ---- motion/src/easing.rs ----------------------------------------------------------------------

// Every position, in wire order.
extern const struct step_position_list STEP_POSITION_ALL;
// The CSS keyword.
struct slice step_position_name(enum step_position self);
// Most stops a `linear()` easing may carry on the wire.
enum : size_t { MAX_LINEAR_STOPS = 64 };
void easing_error_put(struct builder *b, enum easing_error self);
static inline struct slice easing_error_text(enum easing_error self) {
    struct builder b = {};
    easing_error_put(&b, self);
    return built(&b);
}
// Check every rule the evaluator relies on. Validated once, at the boundary; after that
// `progress` may assume the shape.
bool easing_validate(const struct easing *self, enum easing_error *error);
// Output progress at `input` (clamped to `[0, 1]`).
double easing_progress(const struct easing *self, double input);
// `Easing::progress` with CSS Easing 1 §3.2's before flag: when set, a step easing at one of its
// jumps takes the step below it.
double easing_progress_from(const struct easing *self, double input, bool before);
// A cubic Bézier from (0,0) through the two control points to (1,1), evaluated as a function of
// the input axis (CSS Easing §2.3.1).
double easing_bezier(double x1, double y1, double x2, double y2, double x);
// CSS Easing §2.3.2, the step-easing output procedure.
double easing_steps(uint16_t count, enum step_position position, double x, bool before);
// CSS Easing 2 §2.1.2's `linear()` output (Editor's Draft, 2026-02-23): at a stop's input, the
// last stop there; before the first stop or past the last, the line through the two outermost
// stops, extrapolated; between, the last stop below `x` to the first above it.
//
// One case follows Chrome (155) instead of the draft, because the web host plays the browser's:
// before the first stop, when the first two share an input, Chrome holds the second's output
// where the draft says the first's.
double easing_piecewise(struct linear_stop_list stops, double x);
// ---- motion/src/engine.rs ----------------------------------------------------------------------

// Bitwise, so a settled slot hands back exactly the value it was given (`-0` is not `0` here).
bool engine_same(struct motion_property_value a, struct motion_property_value b);
struct engine_slot engine_slot_settled(struct motion_property_value target);
struct motion_property_value engine_slot_presented(const struct engine_slot *self);
const struct running *engine_slot_running(const struct engine_slot *self);
struct engine_owner_option engine_slot_owner(const struct engine_slot *self);
// The box, made (presenting the target) if the slot was settled.
struct live *engine_slot_live(struct engine_slot *self);
// A settled slot gives its box back.
void engine_slot_settle(struct engine_slot *self);
void engine_slot_set_target(struct engine_slot *self, struct motion_property_value target);
void engine_slot_set_presented(struct engine_slot *self, struct motion_property_value presented);
void engine_slot_set_running(struct engine_slot *self, struct running_option running);
struct running_option engine_slot_take_running(struct engine_slot *self);
void engine_slot_set_owner(struct engine_slot *self, struct engine_owner_option owner);
void slot_hasher_write_u8(struct slot_hasher *self, uint8_t value);
void slot_hasher_write_u64(struct slot_hasher *self, uint64_t value);
// An engine at time zero with no nodes.
struct engine engine_new(void);
// The clock.
double engine_now(const struct engine *self);
// Set a node's `transition` row. An existing transition keeps its timing while the row still
// covers its property; observation cancels it otherwise.
bool engine_set_transitions(struct engine *self, uint64_t node, struct transitions transitions, struct engine_error *error);
bool engine_set_transitions_full(struct engine *self, uint64_t node, struct transitions transitions, struct engine_error *error);
// Set a node's `-exact-layout-transition` row (LLP 1063): the last declaration that covers every
// property governs `Property::Layout` changes observed from now on. One that names a property
// governs nothing, as `transition: opacity 1s` does not move a box.
bool engine_set_layout_transition(struct engine *self, uint64_t node, const struct transitions *transitions, struct engine_error *error);
bool engine_set_layout_transition_full(struct engine *self, uint64_t node, const struct transitions *transitions, struct engine_error *error);
// Keep `slot` for `key`, noting that the node holds the property.
void engine_keep(struct engine *self, struct u64_property_property_pair key, struct engine_slot slot);
// Forget a node entirely.
void engine_remove(struct engine *self, uint64_t node);
// Forget only this property's target, curve, hold and pending frame. Returns whether it existed.
// Other properties and the node's transition declaration survive; readoption takes a new value
// without transitioning. No clock change occurs, and old hold tokens immediately become stale.
bool engine_remove_property(struct engine *self, uint64_t node, enum property_property property);
// Whether this property is held or has a running curve, including delay. Equality with its target
// does not imply rest: a spring may carry velocity at zero displacement. Holds are active here
// but remain clock-quiescent.
bool engine_is_active(const struct engine *self, uint64_t node, enum property_property property);
// Toggle session-scoped stillness for scrub frames (LLP 1121, LLP 1214.001 D1). While `still` is
// `true`, observed changes jump directly to their target and stop any running curve on that
// property. Gesture returns finish immediately. Held input and keyframe animations continue.
void engine_set_still(struct engine *self, bool still);
// Whether session-scoped scrub stillness is enabled on this engine.
bool engine_is_still(const struct engine *self);
// A committed change to one animatable row. This is CSS Transitions §3: a property the engine has
// never seen takes its value with no transition (there is no before-change style); otherwise a
// matching `transition` declaration starts one from the current value, or interrupts and possibly
// reverses the one running.
bool engine_observe(struct engine *self, struct change change, struct engine_error *error);
bool engine_observe_full(struct engine *self, struct change change, enum layout_cause cause, struct engine_error *error);
struct f64_f64_pair_option engine_translate_box(const struct engine *self, uint64_t node, enum property_property property);
bool engine_observe_slot(struct engine *self, struct change change, enum layout_cause cause, struct engine_error *error);
// Snap an unheld property immediately to `value`, cancelling any active running curve, a release
// too (even if `target` already equals `value`), without mutating global stillness (`LLP
// 1215.004`).
bool engine_snap(struct engine *self, uint64_t node, enum property_property property, struct motion_property_value value, struct engine_error *error);
// Move the clock to `now` and sample every running transition there. Seeking is the only
// operation: the result depends on `now`, never on how many calls it took to get there.
bool engine_advance(struct engine *self, double now, struct engine_error *error);
bool engine_advance_full(struct engine *self, double now, struct engine_error *error);
bool engine_validate_time(const struct engine *self, double now, struct engine_error *error);
// The values that changed since the last frame, in node order. Taking them clears the set; a host
// paints exactly these.
struct engine_presentation_list engine_frame(struct engine *self);
struct spring_descriptor_option engine_spring_descriptor_full(const struct engine *self, uint64_t node, enum property_property property);
struct spring_frames_option engine_spring_frames_full(const struct engine *self, uint64_t node, enum property_property property);
// The current presentation value of one property.
struct motion_property_value_option engine_value(const struct engine *self, uint64_t node, enum property_property property);
// The current target of one property.
struct motion_property_value_option engine_target(const struct engine *self, uint64_t node, enum property_property property);
// Whether nothing is running.
bool engine_quiescent(const struct engine *self);
// The clock time at which the last running or played transition or finite animation ends, or
// `None` when none is. An agent advances here instead of waiting; an infinite animation never
// settles (LLP 1055 D10).
struct f64_option engine_settle_time(const struct engine *self);
// What an animation samples over when the property has no value of its own: its numeric initial
// value, or for a colour with none (paint `none`) transparent, so keyframes that give both ends
// still play. Keyframes read both factors of a scale, of which the identity has one.
struct motion_property_value_option engine_base(enum property_property property);
bool engine_validate_value(enum property_property property, struct motion_property_value value, struct engine_error *error);
// ---- motion/src/engine/animate.rs --------------------------------------------------------------

// Local time at engine time `now`: seconds since start, delay included.
double animation_play_local(const struct animation_play *self, double now);
// When it ends if the frame at `now` starts it (LLP 1003.001 D1).
double animation_play_end_at(const struct animation_play *self, double now);
bool animation_play_live(const struct animation_play *self, double now);
// Whether it animates a property the engine samples.
bool animation_play_sampled(const struct animation_play *self, const struct bool_x29 *lowered, bool forced);
// Set a node's `animation` row (CSS Animations 1 §3). Validates first; on error nothing changes.
bool engine_set_animations(struct engine *self, uint64_t node, const struct animations *animations, struct engine_error *error);
bool engine_set_animations_full(struct engine *self, uint64_t node, const struct animations *animations, struct engine_error *error);
// Keep the clock running for `node` while a play of it is live and sampled, after its plays or
// their starts change.
void engine_schedule_animations(struct engine *self, uint64_t node);
void engine_set_visible_full(struct engine *self, uint64_t node, bool visible);
// Whether this node's animations of `property` are lowered: the property is, and the host has not
// asked to sample the node.
bool engine_lowered_for(const struct engine *self, uint64_t node, enum property_property property);
// One property's animated value over `underlying` now: the last entry that applies wins (CSS's
// composite order, replace); one outside its interval with no fill contributes nothing. `None`
// when none applies.
struct motion_property_value_option engine_animated(const struct engine *self, uint64_t node, enum property_property property, struct motion_property_value underlying);
struct motion_property_value_option engine_animated_full(const struct engine *self, uint64_t node, enum property_property property, struct motion_property_value underlying);
// Play a node's `-exact-exit-animation` as it leaves (LLP 1063), from the current clock, after
// the animations it already plays: as a browser appends the exit to the element's `animation`
// list, those keep running and the exit composites over them. An exit naming keyframes the node
// already plays starts again, as a second entry of that name does. Returns the clock time the
// last exit animation ends.
bool engine_play_exit(struct engine *self, uint64_t node, const struct animations *exit, double *out, struct engine_error *error);
bool engine_play_exit_full(struct engine *self, uint64_t node, const struct animations *exit, double *out, struct engine_error *error);
// Mark every property of every live sampled animation dirty, and retire nodes whose animations
// have all ended or paused (after this frame).
void engine_advance_animations(struct engine *self);
// When the last finite, running animation ends; infinite and paused ones never settle and are
// left out (LLP 1055 D10).
struct f64_option engine_animations_settle_time(const struct engine *self);
uint32_t animate_plays_mask(struct animation_play_list plays, bool culled);
// ---- motion/src/engine/clock.rs ----------------------------------------------------------------

void engine_set_animation_clock_full(struct engine *self, uint64_t node, struct slice_option clock);
// The clock timeline `node`'s animations are on.
struct slice_option engine_animation_clock(const struct engine *self, uint64_t node);
void engine_hold_clock_joins_full(struct engine *self);
// Join the plays that started, resumed or moved onto a clock since the joins were held (D3, D4),
// and stop holding them.
void engine_join_clocks(struct engine *self);
void engine_join_clocks_full(struct engine *self);
// Plays of `node` that join its clock, `started` or `resumed` (row indices): now, or at the end
// of the commit while joins are held.
void engine_join_clock(struct engine *self, uint64_t node, struct size_list started, struct size_list resumed);
// `node` moved onto its clock, or off a drag timeline while on one: every play it has joins (D4),
// now or at the end of the commit.
void engine_join_clock_node(struct engine *self, uint64_t node);
// Whether a clock's origin waits for the first presented frame.
bool engine_clock_pending(const struct engine *self);
void engine_forget_clock(struct engine *self, uint64_t node);
double clock_boundary(const struct animation *animation, double now, double origin);
// ---- motion/src/engine/first_frame.rs ----------------------------------------------------------

// The time every sample is taken at: the input clock, or the latest presented frame if that is
// later (LLP 1003.001 D5).
double engine_sample_time(const struct engine *self);
// ---- motion/src/engine/hold.rs -----------------------------------------------------------------

// The original Translate token and captured origin, not the current value.
struct hold_start transform_hold_translate(struct transform_hold self);
// The original Scale token and captured origin, not the current value.
struct hold_start transform_hold_scale(struct transform_hold self);
// Atomically take presentation ownership of this node's Translate and Scale. Arrays are always
// `[translate, scale]`. `None` captures both engine presentations at `now_s`; browser hosts
// supply both computed samples from one recognition read phase, before cancelling playback.
//
// Either missing adopted slot returns `None` before input validation. Time and BOTH resulting
// values are validated, then TWO process-unique serials reserved together, before any clock,
// curve or hold changes. Failure leaves the entire engine unchanged. Authored targets survive.
// Scale retains its generic scalar semantics; positive-scale eligibility is host policy. This
// pair alone creates no idle animation work.
bool engine_begin_transform_hold(struct engine *self, uint64_t node, double now_s, struct motion_property_value_x2_option presented, struct transform_hold_option *out, struct engine_error *error);
bool engine_begin_transform_hold_full(struct engine *self, uint64_t node, double now_s, struct motion_property_value_x2_option presented, struct transform_hold_option *out, struct engine_error *error);
// Change BOTH held presentations after validating the complete pair. Values are `[translate,
// scale]`; authored targets are untouched. If either original token is stale, return `false`
// BEFORE checking values or time, without affecting a successor or the surviving old token.
// Invalid live input leaves both presentations, curves and clock intact. See `TransformHold` for
// independent terminal cleanup obligations.
bool engine_update_transform_hold(struct engine *self, struct transform_hold held, double now_s, struct motion_property_value_x2 values, bool *out, struct engine_error *error);
bool engine_update_transform_hold_full(struct engine *self, struct transform_hold held, double now_s, struct motion_property_value_x2 values, bool *out, struct engine_error *error);
// Seek to `now_s` and take presentation ownership of an adopted property. `None` samples this
// engine's curve; browser hosts supply their computed presentation at recognition. The authored
// target is preserved.
//
// Unknown properties return `None` without changing time. All live input validation and serial
// allocation precede mutation; failure leaves any previous hold valid. A successful rebegin
// invalidates the previous token.
bool engine_begin_hold(struct engine *self, uint64_t node, enum property_property property, double now_s, struct motion_property_value_option presented, struct hold_start_option *out, struct engine_error *error);
bool engine_begin_hold_full(struct engine *self, uint64_t node, enum property_property property, double now_s, struct motion_property_value_option presented, struct hold_start_option *out, struct engine_error *error);
// Whether this exact token still owns presentation. Hosts can reject stale callbacks before
// advancing their own clock or opening a batch.
bool engine_has_hold(const struct engine *self, struct hold_token token);
// Whether a property has a live hold. Browser lowering must preserve its held presentation across
// authored style commits until release.
bool engine_is_held(const struct engine *self, uint64_t node, enum property_property property);
// Seek and change only the held presentation. Stale tokens return `false` before checking time or
// value; invalid live input changes nothing.
bool engine_update_hold(struct engine *self, struct hold_token token, double now_s, struct motion_property_value value, bool *out, struct engine_error *error);
bool engine_update_hold_full(struct engine *self, struct hold_token token, double now_s, struct motion_property_value value, bool *out, struct engine_error *error);
// The held presentation's velocity at `now_s`, in property units per second: `VelocityTracker`
// over every value this hold was given. For a host whose platform measures none (LLP 1057.001
// §3). `None` for a stale token or a non-finite time.
struct motion_property_value_option engine_hold_velocity(const struct engine *self, struct hold_token token, double now_s);
struct motion_property_value_option engine_hold_velocity_full(const struct engine *self, struct hold_token token, double now_s);
bool engine_track_hold_full(struct engine *self, struct hold_token token, double now_s, struct motion_property_value shown);
void engine_track(struct engine *self, struct hold_token token, double now_s, struct motion_property_value value);
void engine_finish_returns(struct engine *self);
// Release to the newest authored target using the newest transition. Cancel uses zero velocity.
// Without a matching transition this snaps. A zero-distance spring still inherits nonzero release
// velocity.
//
// Stale tokens return `false` before checking time or velocity; invalid live input leaves the
// hold and clock unchanged. Holds alone are quiescent.
bool engine_end_hold(struct engine *self, struct hold_token token, double now_s, struct hold_end end, bool *out, struct engine_error *error);
// Like `Engine::end_hold`, using `fallback_spring` when no transition of the node covers
// `token.property` (LLP 1215.001 D2). One that covers it without a duration releases at once.
// `none` and a sole `all 0s` cover nothing here. Honors session-scoped stillness (`is_still()`).
bool engine_end_hold_with_fallback(struct engine *self, struct hold_token token, double now_s, struct hold_end end, struct spring_config_option fallback_spring, bool *out, struct engine_error *error);
bool engine_end_hold_full(struct engine *self, struct hold_token token, double now_s, struct hold_end end, bool *out, struct engine_error *error);
// ---- motion/src/engine/links.rs ----------------------------------------------------------------

// Every animation: transitions and springs, keyframes, holds, clocks, timelines and paths.
extern const struct engine_links ENGINE_LINKS_ALL;
// An engine that plays what `links` names: `EngineLinks::ALL` is `Engine::new`;
// `EngineLinks::SETTLE` presents settled values only.
struct engine engine_linked(const struct engine_links *links);
struct engine engine_default(void);
// ---- motion/src/engine/path.rs -----------------------------------------------------------------

struct path_track path_track_settled(struct path_value *path);
void engine_observe_path_full(struct engine *self, uint64_t node, struct path_value_option path);
// ---- motion/src/engine/played.rs ---------------------------------------------------------------

struct played_transition_option engine_play_transition_full(struct engine *self, uint64_t node, enum property_property property);
// Played transitions that would have ended by `now` are dropped: their slots settle at the target
// they already present, and are presented again, so that an animation the transition covered
// shows.
void engine_retire_played(struct engine *self, double now);
// ---- motion/src/engine/schedule.rs -------------------------------------------------------------

struct f64_option engine_next_change_full(const struct engine *self);
// ---- motion/src/engine/slots.rs ----------------------------------------------------------------

struct slots_slots slots_slots_default(void);
// The settled slot a bit stands for, for `property`.
const struct engine_slot *slots_slots_identity(const struct slots_slots *self, enum property_property property);
// The properties `node` has slots for, a bit a property.
uint32_t slots_slots_held(const struct slots_slots *self, uint64_t node);
bool slots_slots_contains_key(const struct slots_slots *self, struct u64_property_property_pair key);
const struct engine_slot *slots_slots_get(const struct slots_slots *self, struct u64_property_property_pair key);
// The slot, made an entry if a bit stood for it.
struct engine_slot *slots_slots_get_mut(struct slots_slots *self, struct u64_property_property_pair key);
void slots_slots_insert(struct slots_slots *self, struct u64_property_property_pair key, struct engine_slot slot);
struct engine_slot_option slots_slots_remove(struct slots_slots *self, struct u64_property_property_pair key);
// Make `key`'s entry a bit again if a bit can stand for it.
void slots_slots_compact(struct slots_slots *self, struct u64_property_property_pair key);
// Forget every slot of `node`.
void slots_slots_remove_node(struct slots_slots *self, uint64_t node);
// The slots that are entries: every slot that has a presentation, a curve or an owner is one.
struct engine_slot_ref_list slots_slots_entries(const struct slots_slots *self);
// Whether a bit stands for `slot`: settled at `property`'s identity.
bool slots_implied(enum property_property property, const struct engine_slot *slot);
const struct engine_slot *slots_slots_index(const struct slots_slots *self, struct u64_property_property_pair key);
// ---- motion/src/engine/timeline.rs -------------------------------------------------------------

bool timelines_is_empty(const struct timelines *self);
bool timelines_is_bound(const struct timelines *self, uint64_t node);
// Declare (or with `None`, retract) the timeline `node`'s presented translate drives, and whether
// it reads the `x` axis.
void engine_set_drag_timeline(struct engine *self, uint64_t node, struct bool_option x);
void engine_set_drag_timeline_full(struct engine *self, uint64_t node, struct bool_option x);
void engine_set_scroll_offset_full(struct engine *self, uint64_t scroller, double x, double y);
// Bind (or with `None`, unbind) `node`'s animations to the timeline its name resolved to, over
// `range`: at `range[0]` they are at their start, at `range[1]` at their end.
void engine_set_animation_timeline(struct engine *self, uint64_t node, struct named_timeline_f64_x2_pair_option binding);
void engine_set_animation_timeline_full(struct engine *self, uint64_t node, struct named_timeline_f64_x2_pair_option binding);
// Whether `node`'s animations follow a timeline instead of the clock.
bool engine_timeline_bound(const struct engine *self, uint64_t node);
void engine_forget_timelines(struct engine *self, uint64_t node);
// Hold every bound consumer's plays at the time its timeline gives.
void engine_seek_timelines(struct engine *self);
void engine_seek_timelines_full(struct engine *self);
// Re-seek a bound node whose plays were just set.
void engine_seek_bound(struct engine *self, uint64_t node);
// ---- motion/src/gesture/arena/mod.rs -----------------------------------------------------------

bool contact_set_is_empty(const struct contact_set *self);
size_t contact_set_len(const struct contact_set *self);
struct contact_key_list contact_set_as_slice(const struct contact_set *self);
struct contact_key_list contact_set_iter(const struct contact_set *self);
bool contact_set_contains(const struct contact_set *self, struct contact_key key);
struct contact_key_x2_option contact_set_pair(const struct contact_set *self);
void contact_set_clear(struct contact_set *self);
bool contact_set_insert(struct contact_set *self, struct contact_key key);
bool contact_set_remove(struct contact_set *self, struct contact_key key);
bool rec_state_is_active(enum rec_state self);
bool rec_state_is_terminal(enum rec_state self);
void recognizer_reset_cycle(struct recognizer *self);
struct f64_option recognizer_deadline(const struct recognizer *self);
struct gesture_payload recognizer_current_payload(const struct recognizer *self, double now_s);
void gesture_arena_track_timed(struct gesture_arena *self, struct gesture_id id);
void gesture_arena_untrack_timed(struct gesture_arena *self, struct gesture_id id);
// Registers a recognizer on `node` with `spec` and `scroll` policy.
bool gesture_arena_register(struct gesture_arena *self, uint64_t node, struct gesture_spec spec, enum scroll_policy scroll, struct gesture_id *out, struct gesture_error *error);
struct f64_x2_option gesture_arena_pinch_anchor(const struct gesture_arena *self, struct gesture_id id);
bool gesture_arena_register_photo_pair(struct gesture_arena *self, uint64_t node, struct gesture_spec pan, enum scroll_policy scroll, bool clipped, struct gesture_id_gesture_id_gesture_id_option_triple *out, struct gesture_error *error);
// Removes one registered recognizer, cancelling it if active and failing any waiters.
struct gesture_event_list gesture_arena_unregister(struct gesture_arena *self, struct gesture_id id, double now_s);
// Adds a bounded combinator relation, validating acyclicity, depth, and consistency (`P13`).
bool gesture_arena_add_relation(struct gesture_arena *self, struct relation relation, struct gesture_error *error);
// Whether a contact that is down belongs to recognizer `id`, which may still wait to begin.
bool gesture_arena_holds_contact(const struct gesture_arena *self, struct gesture_id id);
// Whether no recognizer on `node` can still begin for the present contacts.
bool gesture_arena_node_failed(const struct gesture_arena *self, uint64_t node);
// Current timestamp of the arena in seconds.
double gesture_arena_now(const struct gesture_arena *self);
// Minimum pending deadline across `LongPress`, `Tap`, and `Sequence::OnFirstEnded` (`P1`).
struct f64_option gesture_arena_next_deadline(const struct gesture_arena *self);
// Computes the native delegate arbitration decision for `(gesture_id, scroller_axes)` (`E14`).
struct scroll_decision_option gesture_arena_scroll_arbitration(const struct gesture_arena *self, struct gesture_id gesture_id, enum scroll_axes scroller_axes);
// Detaches `node`, cancelling active recognizers exact-once, failing waiters, and removing all
// recognizers on `node`.
struct gesture_event_list gesture_arena_detach_node(struct gesture_arena *self, uint64_t node);
// Advances the arena clock to `now_s`, firing `LongPress` activations and `Tap`/`Sequence`
// deadlines (`P1`).
bool gesture_arena_advance(struct gesture_arena *self, double now_s, struct gesture_event_list *out, struct gesture_error *error);
struct gesture_id_gesture_id_pair arena_ordered_pair(struct gesture_id a, struct gesture_id b);
bool arena_validate_time(double time_s, double last_time_s, struct gesture_error *error);
bool arena_validate_sample(const struct pointer_sample *sample, double last_time_s, struct gesture_error *error);
double arena_hypot(double dx, double dy);
// Principal-value angle wrapping into `(-π, π]`.
double arena_wrap_pi(double delta);
// ---- motion/src/gesture/arena/step.rs ----------------------------------------------------------

// Processes a `PointerPhase::Down` sample with `hit_chain` ordered innermost-to-outermost (`D1`).
bool gesture_arena_step_down(struct gesture_arena *self, struct pointer_sample sample, struct u64_list hit_chain, struct gesture_event_list *out, struct gesture_error *error);
bool gesture_arena_step_at(struct gesture_arena *self, struct pointer_sample sample, struct f64_x2_option (*local)(void *context, uint64_t), void *context, struct gesture_event_list *out, struct gesture_error *error);
bool gesture_arena_step_existing(struct gesture_arena *self, struct pointer_sample sample, struct f64_x2_option (*local)(void *context, uint64_t), void *context, struct gesture_event_list *out, struct gesture_error *error);
void gesture_arena_handle_end(struct gesture_arena *self, struct contact_key key, struct pointer_sample sample, struct gesture_id_list candidates, struct f64_x2_option (*local)(void *context, uint64_t), void *context, struct gesture_event_list *out);
void gesture_arena_activate_qualified(struct gesture_arena *self, struct gesture_id_list qualified, double now_s, struct gesture_event_list *out);
void gesture_arena_begin_recognizer(struct gesture_arena *self, struct gesture_id id, double now_s, struct gesture_event_list *out);
void gesture_arena_end_recognizer(struct gesture_arena *self, struct gesture_id id, double now_s, struct gesture_event_list *out);
void gesture_arena_cancel_or_fail_recognizer(struct gesture_arena *self, struct gesture_id id, double now_s, struct gesture_event_list *out);
void gesture_arena_fail_recognizer(struct gesture_arena *self, struct gesture_id id, struct gesture_id_list *newly_failed);
void gesture_arena_flush_waiters_for_failed(struct gesture_arena *self, struct gesture_id_list failed, double now_s, struct gesture_event_list *out);
void gesture_arena_try_flush_pending(struct gesture_arena *self, struct gesture_id waiter, double now_s, struct gesture_event_list *out);
// Measures a pan that has not begun from where its contacts are now.
void gesture_arena_reanchor_pan(struct gesture_arena *self, struct gesture_id id, double now_s);
bool gesture_arena_sequence_allows(const struct gesture_arena *self, struct gesture_id id);
bool gesture_arena_first_latched_by_sequence(const struct gesture_arena *self, struct gesture_id id);
bool gesture_arena_has_unfailed_dependency(const struct gesture_arena *self, struct gesture_id waiter);
void gesture_arena_prune_retired_contact(struct gesture_arena *self, struct contact_key key, struct gesture_id_list candidates);
void gesture_arena_reset_ready_recognizers(struct gesture_arena *self);
bool step_sequence_allows_in(struct sequence_edge_list sequences, struct gesture_id id);
struct f64_x2_option step_centroid_of(struct u32_active_contact_map contacts, const struct contact_set *keys);
void step_emit_changed(struct recognizer *rec, double time_s, struct gesture_event_list *out);
struct f64_x2_f64_pair_option step_pair_focal_span(struct u32_active_contact_map contacts, struct contact_key_x2 pair);
struct f64_x2_f64_f64_triple_option step_pair_geometry(struct u32_active_contact_map contacts, struct contact_key_x2 pair);
// Whether a pan travels `slop` along its axis before `cross` across it, or `None` while it has
// reached neither. `from` and `to` are the previous and current travel from touch-down. One
// sample can pass both limits, so the line between the two decides which came first at any
// sampling rate.
struct bool_option step_stays_in_band(enum pan_axes axes, struct f64_x2 from, struct f64_x2 to, double slop, double cross);
// ---- motion/src/gesture/commit.rs --------------------------------------------------------------

// Native scene wire ID for `NativeEvent::SwipeRight`.
enum : uint32_t { COMMIT_WIRE_SWIPE_RIGHT = 9 };
// Native scene wire ID for `NativeEvent::SwipeLeft`.
enum : uint32_t { COMMIT_WIRE_SWIPE_LEFT = 10 };
// Native scene wire ID for `NativeEvent::DetentRelease`.
enum : uint32_t { COMMIT_WIRE_DETENT_RELEASE = 11 };
// Native scene wire ID for `NativeEvent::HeightRelease`.
enum : uint32_t { COMMIT_WIRE_HEIGHT_RELEASE = 12 };
// Native scene wire ID for `NativeEvent::TransformRelease`.
enum : uint32_t { COMMIT_WIRE_TRANSFORM_RELEASE = 13 };
// Native scene wire ID for `NativeEvent::DoubleTap`.
enum : uint32_t { COMMIT_WIRE_DOUBLE_TAP = 14 };
// Native scene wire ID for `NativeEvent::LongPress`.
enum : uint32_t { COMMIT_WIRE_LONG_PRESS = 15 };
// Native scene wire ID for `NativeEvent::PanRelease`.
enum : uint32_t { COMMIT_WIRE_PAN_RELEASE = 16 };
// Native scene wire ID for `NativeEvent::ReorderDrop`.
enum : uint32_t { COMMIT_WIRE_REORDER_DROP = 17 };
// Maximum UTF-8 byte length of a serialized `ReorderDrop` payload (`LLP 1215.004` D2).
enum : size_t { COMMIT_REORDER_DROP_MAX_PAYLOAD_BYTES = 1024 };
// Returns the `NativeEvent` wire ID (`9..=13`) matching `scene/tables/scene.json`.
uint32_t gesture_commit_wire_id(const struct gesture_commit *self);
// Formats the canonical UTF-8 payload for native event intake.
struct slice gesture_commit_format_payload(const struct gesture_commit *self);
// Returns `true` when every numeric payload component is finite and in domain.
bool gesture_commit_is_valid(const struct gesture_commit *self);
// Returns the `NativeEvent` wire ID (`9..=13`) matching `scene/tables/scene.json`.
uint32_t gesture_commit_kind_wire_id(const struct gesture_commit_kind *self);
// Formats the canonical UTF-8 payload consumed by `runner::Event` / `exact_scene` parsers.
struct slice gesture_commit_kind_format_payload(const struct gesture_commit_kind *self);
// Lends the same wire representation to hosts with a bounded output buffer.
struct slice gesture_commit_kind_payload(const struct gesture_commit_kind *self);
// Returns `true` when all numeric values are finite and within domain (`height >= 0`, `scale >
// 0`).
bool gesture_commit_kind_is_valid(const struct gesture_commit_kind *self);
// Formats a `ReorderDrop` wire payload as a strict RFC 8259 JSON 4-tuple `[item_key,
// before_key_or_null, from_list_id, to_list_id]` without extra crates (`P9`).
struct slice commit_format_reorder_drop_payload(struct slice item_key, struct slice_option before_key, struct slice from_list_id, struct slice to_list_id);
void commit_write_reorder_drop_payload(struct builder *out, struct slice item_key, struct slice_option before_key, struct slice from_list_id, struct slice to_list_id);
// Drives a standalone or compound recognizer clause (`tap(taps=2)`, `long-press`, `pan`,
// `sequence(long-press, pan)`) against `engine` and emits typed `GestureCommit` events.
bool commit_apply_recognizer_event(struct program_id pid, uint32_t clause, struct hold_start_option *active, struct gesture_event ev, double now_s, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
// ---- motion/src/gesture/dsl.rs -----------------------------------------------------------------

// A photo transform measures all its contacts in the same coordinate system.
bool gesture_dsl_has_photo_transform(const struct gesture_dsl *self);
// Only taps and holds can leave motion entirely to a containing photo.
bool gesture_dsl_press_only(const struct gesture_dsl *self);
bool gesture_dsl_shares_transform(const struct gesture_dsl *self, size_t i);
// Parses and validates a declarative `gesture="..."` string (`LLP 1215.002` D1).
//
// Clauses are separated by `;` (or top-level commas outside parentheses).
// Supported clause forms:
// - `swipe(right|left|both [, knee=64] [, resistance=0.2] [, commit=200] [, cancel-press=knee]
//   [, haptic=outward|both|none] [, scroll=...])`
// - `detents(translate|height, d0, d1, ... [, resistance=0.2] [, scroll=...])`
// - `height-drag(min=100, max=500, detents=120 300 480 [, scroll=...])`
// - `photo-transform([min-scale=1] [, max-scale=4] [, cx=0] [, cy=0] [, scroll=...])`
// - `tap([taps=1] [, slop=4] [, max-duration=0.35] [, scroll=...])`
// - `long-press([duration=0.4] [, slop=10] [, scroll=...])`
// - `pan([x|y|any] [, slop=4] [, cross-slop=12] [, pointers=1..2] [, scroll=...])`
// - `pinch([min-delta=0.05] [, scroll=...])`
// - `rotate([min-deg=5] [, scroll=...])`
// - Combinators: `simultaneous(i, j)`, `exclusive(i, j)`, `sequence(i, j [, gap=0.25])`,
//   `require-failure(i, j)`.
bool dsl_parse_gesture_dsl(struct slice input, struct gesture_dsl *out, struct gesture_error *error);
bool dsl_parse_clauses(struct slice input, struct gesture_dsl *out, struct gesture_error *error);
bool dsl_add_relations(struct gesture_arena *arena, struct dsl_relation_list relations, struct u32_range_list groups, struct gesture_error *error);
bool dsl_parse_f64(struct slice raw, double *out, struct gesture_error *error);
bool dsl_parse_usize(struct slice raw, size_t *out, struct gesture_error *error);
bool dsl_parse_scroll(struct slice raw, enum scroll_policy *out, struct gesture_error *error);
bool dsl_for_each_kv(struct slice_list args, struct slice expect, bool (*f)(void *context, struct slice, struct slice, struct gesture_error *error), void *context, struct gesture_error *error);
struct gesture_program dsl_with_scroll(struct gesture_program prog, enum scroll_policy scroll);
// A distance, or the default one and the percentage of the element's width that replaces it.
bool dsl_parse_knee(struct slice text, struct f64_f64_option_pair *out, struct gesture_error *error);
bool dsl_parse_detents(struct slice_list args, struct gesture_program *out, struct gesture_error *error);
bool dsl_parse_height_drag(struct slice_list args, struct gesture_program *out, struct gesture_error *error);
bool dsl_parse_photo_transform(struct slice_list args, struct gesture_program *out, struct gesture_error *error);
bool dsl_parse_tap(struct slice_list args, struct gesture_clause *out, struct gesture_error *error);
bool dsl_parse_long_press(struct slice_list args, struct gesture_clause *out, struct gesture_error *error);
bool dsl_parse_pan(struct slice_list args, struct gesture_clause *out, struct gesture_error *error);
bool dsl_parse_pinch(struct slice_list args, struct gesture_clause *out, struct gesture_error *error);
bool dsl_parse_rotate(struct slice_list args, struct gesture_clause *out, struct gesture_error *error);
bool dsl_parse_rel_pair(struct slice_list args, struct dsl_relation (*build)(void *context, size_t, size_t), void *context, struct dsl_relation *out, struct gesture_error *error);
bool dsl_parse_sequence(struct slice_list args, struct dsl_relation *out, struct gesture_error *error);
// ---- motion/src/gesture/host.rs ----------------------------------------------------------------

// Apply a host style sample without moving the motion clock backwards.
bool host_observe_style(struct engine *engine, uint64_t node, enum property_property property, struct motion_property_value value, double time_s);
// Seed the pose and install the platform spring. The host can inspect the declaration that
// produced these programs without parsing the gesture a second time.
bool gesture_runtime_register_host(struct gesture_runtime *self, struct engine *engine, uint64_t node, struct slice dsl, struct program_id_list_gesture_dsl_pair *out, struct gesture_error *error);
// ---- motion/src/gesture/mod.rs -----------------------------------------------------------------

// A swipe's knee: displacement follows the finger up to here, and commits `swiperight` at release
// when presented at or past it.
#define SWIPE_KNEE 64.0
// Past the knee, presentation moves this fraction of the finger.
#define SWIPE_RESISTANCE 0.2
// An authored swipe yields this much of the leading edge to the system's back gesture. Android
// supplies its own edge insets and overrides this.
#define SWIPE_EDGE 20.0
// A contact moves more than this, in points or CSS px on either axis, before a drag it could
// start is recognized (UIKit's pans keep their own).
#define SLOP 4.0
// ---- motion/src/gesture/press.rs ---------------------------------------------------------------

// Whether `sample`, which produced `events`, takes the press under its drag. A swipe with
// `cancel-press=knee` takes it at the knee. Any other swipe takes it only when it commits, which
// its host sees as a commit.
bool press_claim_step(struct press_claim *self, const struct pointer_sample *sample, struct gesture_program_event_list events, const struct gesture_runtime *runtime);
// ---- motion/src/gesture/program.rs -------------------------------------------------------------

// Pure asymmetric rubber-band forward transfer (`1:1` inside `[min, max]`, attenuated by
// `resistance` outside).
double program_rubber_band(double raw, double min, double max, double resistance);
// Exact analytical inverse of `rubber_band`.
double program_rubber_band_inv(double presented, double min, double max, double resistance);
// Multiplicative log-space rubber-band forward transfer for positive scales (`> 0`).
double program_scale_rubber_band(double raw, double min, double max, double resistance);
// Exact analytical inverse of `scale_rubber_band`.
double program_scale_rubber_band_inv(double presented, double min, double max, double resistance);
// Evaluates the linear mapping at `x`.
double range_map_eval(struct range_map self, double x);
bool range_map_validate(const struct range_map *self, struct gesture_error *error);
// Whether a release at `x` commits.
bool commit_direction_commits(enum commit_direction self, double x, double threshold);
// Returns a clone bound to a different `node` ID (used by `host/web` to map `ViewId` ->
// `motion_node`).
struct gesture_program gesture_program_with_node(const struct gesture_program *self, uint64_t node);
// Recipe: horizontal swipe with knee resistance and commit haptic (`LLP 1215.001` D3).
struct gesture_program gesture_program_swipe(uint64_t node, enum commit_direction direction, double knee, double resistance, struct f64_option committed_target);
// Recipe: multi-detent sheet / drawer with rubber-band overscroll and detent selection haptics.
struct gesture_program gesture_program_sheet_detents(uint64_t node, enum property_property property, struct f64_list detents, double resistance);
// Recipe: multi-owner height drag (upward drag grows height; no single-owner cap).
struct gesture_program gesture_program_height_drag(uint64_t node, double min_height, double max_height, struct f64_list detents);
// Recipe: paired `(Translate, Scale)` photo pan+pinch program with focal-point coupling.
struct gesture_program gesture_program_photo_transform(uint64_t node, struct f64_x2 center, double min_scale, double max_scale);
// Validates all bounds, channels, properties, springs, detents, and companions fail-closed
// (`P13`).
bool gesture_program_validate(const struct gesture_program *self, struct gesture_error *error);
// Choose the cues of a `GestureProgram::swipe`.
void single_program_set_swipe_haptic(struct single_program *self, enum swipe_haptic choice);
bool single_program_validate(const struct single_program *self, struct gesture_error *error);
bool transform_program_validate(const struct transform_program *self, struct gesture_error *error);
struct f64_option_f64_option_pair program_domain_floors(enum property_property property);
double program_eval_scalar_bounds(double caught, double origin, double delta, struct transfer_bounds bounds, enum property_property property, double *dyn_clamp_min, double *dyn_clamp_max);
struct motion_property_value program_clamp_velocity(struct motion_property_value v);
struct motion_property_value program_mask_and_clamp_velocity(enum property_property property, enum input_channel channel, struct motion_property_value v);
double program_select_detent(double current, double velocity, double tau_s, struct f64_list detents);
// ---- motion/src/gesture/reorder/a11y.rs --------------------------------------------------------

// Computes available atomic screen-reader actions for `handle_node`.
struct reorder_available_actions reorder_session_available_actions(const struct reorder_session *self, uint64_t handle_node);
// Executes one atomic screen-reader reorder action and returns the resulting commit event.
struct gesture_program_event_option reorder_session_step_action(struct reorder_session *self, uint64_t handle_node, struct reorder_step_action action, double _now_s, struct engine *_engine);
struct slice_option_option reorder_step_action_adjacent(struct reorder_step_action self, struct reorder_slot_list slots, size_t pos, size_t count);
// ---- motion/src/gesture/reorder/helpers.rs -----------------------------------------------------

bool reorder_session_update_target_and_siblings(struct reorder_session *self, struct engine *engine, double now_s, struct gesture_program_event_list *out);
// Bring the lift in line with the selection. A selected row joins the held one when it comes into
// view: until then no row in view makes room for it. Returns whether the lift changed.
bool reorder_session_gather(struct reorder_session *self, struct engine *engine);
// Show the lifted rows one below the other while they are held, and in their own places when the
// overlay goes back or lands.
void reorder_session_place_companions(struct reorder_session *self, struct engine *engine, double now_s);
struct bool_option reorder_session_resolve_target(struct reorder_session *self, struct gesture_program_event_list *out);
void reorder_session_apply_preview_displacements(struct reorder_session *self, struct engine *engine, double now_s, struct u64_set_option newly_mounted);
struct gesture_program_event_list reorder_session_commit_or_settle_drop(struct reorder_session *self, double now_s, struct engine *engine);
struct hold_outcome_option reorder_session_check_hold_outcome(const struct reorder_session *self);
void reorder_session_snap_all_siblings_zero(struct reorder_session *self, struct engine *engine);
void reorder_session_spring_all_siblings_zero(struct reorder_session *self, struct engine *engine, double now_s);
void reorder_session_finish_to_idle(struct reorder_session *self, struct engine *engine);
bool helpers_has_duplicate_keys(struct reorder_slot_list slots);
bool helpers_point_in_rect(double x, double y, struct f64_x2 origin, struct f64_x2 size);
bool helpers_index_in_mounted_span(size_t idx, struct reorder_slot_list slots);
struct u64_option helpers_find_mounted_row_node(struct u64_reorder_list_desc_map lists, uint64_t list_node, struct slice key);
struct f64_x4_option helpers_find_row_root_rect(struct u64_reorder_list_desc_map lists, const struct active_drag *drag);
// Resolves insertion `before_key` in `target` at unpreviewed `content_y` using multi-slot
// monotonic scanning, boundary hysteresis, and the partial-window `None` guard.
struct slice_option_option helpers_resolve_gap(const struct reorder_list_desc *target, double content_y, const struct active_drag *source, struct slice_option current_before);
// Computes exact displacement offsets for all mounted sibling rows in origin and target lists.
struct u64_shift_map helpers_compute_sibling_offsets(struct u64_reorder_list_desc_map lists, const struct active_drag *drag);
struct f64_x2 helpers_compute_destination_delta(struct u64_reorder_list_desc_map lists, const struct active_drag *drag);
void helpers_set_sibling_spring(struct engine *engine, uint64_t node);
void helpers_start_overlay_settle(struct engine *engine, const struct active_drag *drag, struct f64_x2 target_delta, double target_opacity, double now_s, struct f64_x2 release_vel);
void helpers_retarget_overlay_settle(struct engine *engine, const struct active_drag *_drag, struct f64_x2 target_delta, double now_s);
void helpers_start_overlay_fade(struct engine *engine, const struct active_drag *drag, double now_s);
void helpers_push_velocity_sample(struct f64_f64_f64_triple_x7 *samples, uint8_t *len, double t, double x, double y);
struct f64_x2 helpers_measure_velocity(struct f64_f64_f64_triple_list samples);
// ---- motion/src/gesture/reorder/mod.rs ---------------------------------------------------------

// Bit OR'd with `row_node` to store sibling reorder Y displacement in `Engine` without colliding
// with authored/gesture `Translate` on `row_node`.
enum : uint64_t { REORDER_OFFSET_NODE_BIT = 9223372036854775808ull };
// Dedicated synthetic `Engine` node for the lifted overlay's drop-settle spring.
enum : uint64_t { REORDER_OVERLAY_NODE = 13835058055282163712ull };
// Minimum grip activation slop in logical px/pt (`group-glue.js` `SLOP = 8`).
#define REORDER_SLOP_MIN 8.0
// Visual lift scale while dragging (1.0 when `engine.is_still()`).
#define REORDER_LIFT_SCALE 1.03
// Edge auto-scroll hot-zone band in logical px/pt (`group-glue.js` `BAND = 32`).
#define REORDER_AUTOSCROLL_BAND 32.0
// Maximum edge auto-scroll speed in logical px/pt per second (`group-glue.js` `SPEED = 720`).
#define REORDER_AUTOSCROLL_SPEED 720.0
// Maximum duration a committed drop stays in `Holding` awaiting data reconciliation.
#define REORDER_HOLD_TIMEOUT_S 1.0
// Float32 remeasure tolerance before treating a source row height change as genuine.
#define REORDER_HEIGHT_NOISE 0.01
// Signed edge velocity along either axis of a scroll viewport.
double reorder_edge_velocity(double probe, double start, double size);
extern const struct spring_config SIBLING_SPRING;
extern const struct spring_config OVERLAY_SETTLE_SPRING;
// Clipping moves the hit edge without scrolling the document.
double reorder_list_desc_document_y(const struct reorder_list_desc *self);
// The root-space box of the slot at `pos`. A row is as wide as its list.
struct f64_x4 reorder_list_desc_slot_rect(const struct reorder_list_desc *self, size_t pos);
// The nearest rows before and after `key`, past the ones that `drag` lifts.
struct neighbor_x2 reorder_list_desc_neighbors(const struct reorder_list_desc *self, struct slice key, const struct active_drag *drag);
// The first mounted row after `pos` that stays when that one is lifted.
struct slice_option reorder_list_desc_next_key(const struct reorder_list_desc *self, size_t pos);
bool reorder_list_desc_end_mounted(const struct reorder_list_desc *self);
// Whether a drag of this row lifts `other` too.
bool reorder_slot_moves_with(const struct reorder_slot *self, const struct reorder_slot *other);
// A drop on the web, Android, Linux and Windows moves one row.
#define LIFTS_SELECTION (!(EXACT_WASM || EXACT_ANDROID))
// Whether a row of the source list is the held one or moves with it.
bool active_drag_lifts(const struct active_drag *self, const struct reorder_slot *slot);
struct companion_list active_drag_companions(const struct active_drag *self);
bool active_drag_joined(const struct active_drag *self, struct slice key);
// The height of the lifted rows whose place was in front of row `index`.
double active_drag_lifted_above(const struct active_drag *self, size_t index);
double active_drag_lift_height(const struct active_drag *self);
// How far the held row is below the first of the lifted rows.
double active_drag_held_offset(const struct active_drag *self);
double active_drag_landing_x(const struct active_drag *self, const struct reorder_list_desc *list);
bool active_drag_accepts(const struct active_drag *self, const struct reorder_list_desc *list);
// Current lifecycle phase.
enum reorder_phase reorder_session_phase(const struct reorder_session *self);
bool reorder_session_ready_to_lift(struct reorder_session *self, struct engine *engine);
// Returns `true` when any reorder interaction is armed, dragging, holding, settling, or
// keyboard-active.
bool reorder_session_is_active(const struct reorder_session *self);
// Returns `true` when any reorderable list is registered.
bool reorder_session_has_lists(const struct reorder_session *self);
// Returns the earliest active reorder deadline (`Holding` timeout) in seconds.
struct f64_option reorder_session_next_deadline(const struct reorder_session *self);
// Synchronizes mounted list geometry and handles after a scene/layout revision.
struct gesture_program_event_list reorder_session_sync_lists(struct reorder_session *self, struct reorder_list_desc_list lists, struct reorder_handle_desc_list handles, struct engine *engine, double now_s);
// Steps one pointer sample in root/window coordinates. Returns `(claimed, events)`.
struct bool_gesture_program_event_list_pair reorder_session_step_pointer_root(struct reorder_session *self, uint32_t pointer_id, enum pointer_phase phase, double root_x, double root_y, double time_s, struct u64_list hit_chain, double platform_slop, struct engine *engine);
// Advances active deadlines (`Holding` timeout) and retires finished `Settling` overlays.
struct gesture_program_event_list reorder_session_advance(struct reorder_session *self, double now_s, struct engine *engine);
// Computes clamped edge auto-scroll velocity while actively dragging.
struct auto_scroll_hint_option reorder_session_autoscroll_hint(const struct reorder_session *self);
// Sample the source and its group before resolving the gap. A parent may have moved several of
// them together without a new list or pointer event. If a pointer sample follows, resolve once at
// its new location so that the old contact cannot move the gap or trigger intermediate feedback.
struct gesture_program_event_list_option reorder_session_refresh_viewports(struct reorder_session *self, struct reorder_viewport_option (*measure)(void *context, uint64_t), void *context, struct u64_option input_handle, double now_s, struct engine *engine);
// Use the native row bounds for the lift, independently of the list hit interval.
bool reorder_session_measure_armed_row(struct reorder_session *self, struct reorder_viewport_option (*measure)(void *context, uint64_t), void *context);
// Updates `scroll_y` on `list_node` during edge auto-scroll and re-evaluates target gap
// continuously even while the pointer stays stationary.
struct gesture_program_event_list reorder_session_step_scroll(struct reorder_session *self, uint64_t list_node, double new_scroll_y, double now_s, struct engine *engine);
// Immediately ends `Holding` when the host's `native_event` call refused/dropped the commit.
struct gesture_program_event_list reorder_session_reject_hold(struct reorder_session *self, double now_s, struct engine *engine);
// Cancels any active drag, resetting all sibling offsets with zero `ReorderDrop` commit.
struct gesture_program_event_list reorder_session_cancel(struct reorder_session *self, double now_s, struct engine *engine);
struct gesture_program_event_list reorder_session_return_to_source(struct reorder_session *self, double now_s, struct engine *engine, struct f64_x2 velocity);
// Returns the lifted overlay visual state for host rendering (`None` when `Idle`, `Armed`, or
// `KeyActive`).
struct lifted_visual_option reorder_session_lifted_visual(const struct reorder_session *self, const struct engine *engine);
// Samples the additive Y displacement offset for `row_node` (`0.0` when idle).
double reorder_session_sibling_offset(const struct reorder_session *self, uint64_t row_node, const struct engine *engine);
struct motion_property_value_option reorder_session_sibling_translation(const struct reorder_session *self, uint64_t row_node, const struct engine *engine);
// Returns all row node IDs currently tracked for sibling reorder displacement.
struct u64_list reorder_session_active_sibling_nodes(const struct reorder_session *self);
// The rows that move with the held one: a number that a row keeps for the whole lift, the mounted
// row to hide beneath the overlay, and its distance from the top of the held row.
struct u64_u64_option_f64_triple_list reorder_session_companions(const struct reorder_session *self, const struct engine *engine);
// ---- motion/src/gesture/reorder/tiles.rs -------------------------------------------------------

struct shift shift_new(double x, double y);
double shift_x(struct shift self);
// The list `node` when it is a grid. A build without tiles does not look.
const struct reorder_list_desc *tiles_grid(struct u64_reorder_list_desc_map lists, uint64_t node);
struct f64_x2_list reorder_list_desc_tiles(const struct reorder_list_desc *self);
bool reorder_list_desc_is_grid(const struct reorder_list_desc *self);
// The left edge and width of the tile at `pos`.
struct f64_x2_option reorder_list_desc_tile(const struct reorder_list_desc *self, size_t pos);
// The place of the tile `held`, and the one it takes in front of `before`.
struct size_size_pair_option reorder_list_desc_place(const struct reorder_list_desc *self, struct slice held, struct slice_option before);
// The gap at the box nearest to a tile with its top left at `point`, in document coordinates. A
// grid with a tile that is not mounted has no answer.
struct slice_option_option reorder_list_desc_nearest_gap(const struct reorder_list_desc *self, struct slice held, struct slice_option before, struct f64_x2 point);
// How far each other tile moves when `held` goes in front of `before`.
struct u64_shift_map reorder_list_desc_make_room(const struct reorder_list_desc *self, struct slice held, struct slice_option before);
// ---- motion/src/gesture/runtime.rs -------------------------------------------------------------

// Creates an empty session-scoped gesture runtime.
struct gesture_runtime gesture_runtime_new(void);
// Configures per-platform default touch feel (slop, spring, deceleration horizon).
void gesture_runtime_set_platform_feel(struct gesture_runtime *self, struct platform_feel feel);
// Returns the active platform feel profile, if configured.
struct platform_feel_option gesture_runtime_platform_feel(const struct gesture_runtime *self);
// Returns the primary `GestureId` backing `pid`, if registered.
struct gesture_id_option gesture_runtime_primary_gesture_id(const struct gesture_runtime *self, struct program_id pid);
// Whether a drag by `pid` takes the press under it as soon as it moves. A swipe takes the press
// later: at its knee with `cancel-press=knee`, or else when it commits.
bool gesture_runtime_drag_takes_press(const struct gesture_runtime *self, struct program_id pid);
// Whether `pid` is a swipe with `cancel-press=knee` that commits if it is released at `x`.
bool gesture_runtime_knee_takes_press(const struct gesture_runtime *self, struct program_id pid, double x);
// Returns `(min_detent, max_detent)` when `node` declares a vertical detent sheet with
// `ScrollPolicy::HandoffScroll` (`LLP 1215.002` D2).
struct f64_f64_pair_option gesture_runtime_handoff_detent_bounds(const struct gesture_runtime *self, uint64_t node);
// Borrows the underlying `GestureArena`.
const struct gesture_arena *gesture_runtime_arena(const struct gesture_runtime *self);
// Parses a declarative `gesture="..."` DSL string (`LLP 1215.002` D1) and registers all contained
// programs, standalone recognizers, and combinators on `node`.
//
// Returns the registered `ProgramId`s in declaration order. Fails closed without mutating the
// runtime if parsing or validation fails.
bool gesture_runtime_register_dsl(struct gesture_runtime *self, uint64_t node, struct slice dsl, struct program_id_list *out, struct gesture_error *error);
// Hosts that need the kinds of the installed gestures can reuse the parsed declaration.
bool gesture_runtime_register_dsl_with_clauses(struct gesture_runtime *self, uint64_t node, struct slice dsl, struct program_id_list_gesture_dsl_pair *out, struct gesture_error *error);
bool gesture_runtime_register_clauses(struct gesture_runtime *self, uint64_t node, const struct gesture_dsl *parsed, struct program_id_list *out, struct gesture_error *error);
// Registers a validated `GestureProgram` and creates its backing recognizer(s) in `GestureArena`.
bool gesture_runtime_register(struct gesture_runtime *self, struct gesture_program program, struct program_id *out, struct gesture_error *error);
// Cancels and removes every program registered on `node` (`E6`).
struct gesture_program_event_list gesture_runtime_detach_node(struct gesture_runtime *self, uint64_t node, struct engine *engine);
// Borrows the session-scoped drag-to-reorder engine (`LLP 1215.004`).
const struct reorder_session *gesture_runtime_reorder(const struct gesture_runtime *self);
// Mutably borrows the session-scoped drag-to-reorder engine (`LLP 1215.004`).
struct reorder_session *gesture_runtime_reorder_mut(struct gesture_runtime *self);
// Returns the minimum pending arena or reorder deadline, or `None` at rest (`P1`).
struct f64_option gesture_runtime_next_deadline(const struct gesture_runtime *self);
// Steps a `Down` sample with `hit_chain` and drives matching Gesture Programs against `engine`.
bool gesture_runtime_step_down(struct gesture_runtime *self, struct pointer_sample sample, struct u64_list hit_chain, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
// Steps a `Move`/`Up`/`Cancel`/`LostCapture` sample against `engine`.
bool gesture_runtime_step(struct gesture_runtime *self, struct pointer_sample sample, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
// Mobile bridges pass node IDs on down and rows of `[node, x.to_bits(), y.to_bits()]` on lift
// through the same buffer.
bool gesture_runtime_step_host(struct gesture_runtime *self, struct pointer_sample sample, struct u64_list input, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
// Resolve the lift in the handling node's box only when a tap qualifies.
bool gesture_runtime_step_at(struct gesture_runtime *self, struct pointer_sample sample, struct f64_x2_option (*local)(void *context, uint64_t), void *context, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
// Advances the arena clock and processes any triggered timer gestures against `engine`.
bool gesture_runtime_advance(struct gesture_runtime *self, double now_s, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
// Returns all nodes currently registered with a `Property::Height` `GestureProgram`.
struct u64_list gesture_runtime_height_program_nodes(const struct gesture_runtime *self);
bool runtime_apply_single_event(struct program_id pid, const struct single_program *program, struct active_single_option *active, struct gesture_event ev, double now_s, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
bool runtime_apply_transform_event(struct program_id pid, struct gesture_id pan_id, struct gesture_id pinch_id, struct gesture_id_option rotate_id, const struct transform_program *program, struct active_transform_option *active, struct gesture_event ev, double now_s, const struct gesture_arena *arena, struct engine *engine, struct gesture_program_event_list *out, struct gesture_error *error);
struct gesture_program_event runtime_cancelled_event(struct program_id program_id, uint64_t node, enum property_property property);
void runtime_cancel_transform_pair(struct engine *engine, struct transform_hold pair, struct hold_token_option rotate_token, double now_s);
void runtime_emit_companions(struct program_id pid, const struct single_program *program, double primary_scalar, double now_s, struct engine *engine, struct gesture_program_event_list *out);
struct f64_x2 runtime_extract_channel_input(enum input_channel channel, enum property_property property, struct gesture_payload payload);
double runtime_read_bound_scalar(enum property_property property, enum input_channel channel, struct motion_property_value value);
struct motion_property_value runtime_patch_bound_scalar(enum property_property property, enum input_channel channel, struct motion_property_value base, double scalar);
// ---- motion/src/gesture/runtime/haptics.rs -----------------------------------------------------

struct schmitt_tracker schmitt_tracker_new(struct haptic_threshold_list thresholds, double start);
void schmitt_tracker_update(struct schmitt_tracker *self, struct haptic_threshold_list thresholds, double prev, double x, uint64_t node, struct gesture_program_event_list *out);
// ---- motion/src/gesture/runtime/measure.rs -----------------------------------------------------

// Give the layout width of `node`, before a contact begins on it. A knee in percent keeps the
// distance of that width while a contact belongs to its recognizer.
void gesture_runtime_measure(struct gesture_runtime *self, uint64_t node, double width);
// Take the knee of a swipe from the layout width that the element has now.
void single_program_measure(struct single_program *self, double width);
// ---- motion/src/gesture/types.rs ---------------------------------------------------------------

// Maximum concurrent active pointer contacts tracked in one `GestureArena`.
enum : size_t { MAX_CONTACTS = 16 };
// Maximum registered recognizers in one `GestureArena`.
enum : size_t { MAX_RECOGNIZERS = 256 };
// Maximum directed combinator chain depth (`Sequence ∪ RequireFailure`).
enum : size_t { MAX_COMBINATOR_DEPTH = 8 };
// Minimum span between two pointers (logical px) before locking pinch/rotate anchors.
#define MIN_PINCH_SPAN 1.0
// Minimum rubber-band resistance factor to prevent inverse overflow.
#define MIN_RESISTANCE 1e-3
// Maximum detents in a single `SnapDetents` rule.
enum : size_t { MAX_DETENTS = 16 };
// Maximum haptic thresholds on a single `GestureProgram`.
enum : size_t { MAX_HAPTIC_THRESHOLDS = 16 };
// Maximum secondary `RangeMap` companions on a single `GestureProgram`.
enum : size_t { MAX_COMPANIONS = 4 };
// Upper bound on sanitized post-transfer release velocity magnitude (units/s).
#define MAX_RELEASE_VELOCITY 10000.0
void gesture_error_put(struct builder *b, const struct gesture_error *self);
static inline struct slice gesture_error_text(const struct gesture_error *self) {
    struct builder b = {};
    gesture_error_put(&b, self);
    return built(&b);
}
struct gesture_error gesture_error_from_engine_error(struct engine_error value);
struct edge_distances edge_distances_default(void);
// Convenience constructor for a non-edge pointer sample.
struct pointer_sample pointer_sample_new(uint32_t pointer_id, enum pointer_phase phase, double x, double y, double time_s);
struct edge_yield edge_yield_default(void);
// iOS / UIKit tactile defaults (4pt slop, snappy critically-damped spring, 0.25s projection).
struct platform_feel platform_feel_ios(void);
// Android / Material defaults (8dp `ViewConfiguration` touch slop, 0.20s projection).
struct platform_feel platform_feel_android(void);
// Web pointer defaults (4px slop, 0.20s projection).
struct platform_feel platform_feel_web(void);
// Unconstrained browser behavior (`touch-action: auto`).
extern const struct types_touch_action TYPES_TOUCH_ACTION_AUTO;
// No browser touch defaults (`touch-action: none`).
extern const struct types_touch_action TYPES_TOUCH_ACTION_NONE;
// Constructs a bitmask from raw 6-bit permission flags.
struct types_touch_action types_touch_action_from_bits(uint8_t bits);
// Returns the raw 6-bit permission mask.
uint8_t types_touch_action_bits(struct types_touch_action self);
// Bitwise-AND intersection of two `TouchAction` masks.
struct types_touch_action types_touch_action_intersect(struct types_touch_action self, struct types_touch_action other);
// Standard single-finger pan recognizer for `axes`.
struct gesture_spec gesture_spec_pan(enum pan_axes axes);
// Raises each distance of a pan or a tap to at least the platform's touch slop.
void gesture_spec_raise_to_slop(struct gesture_spec *self, double slop);
// Standard two-finger pinch recognizer.
struct gesture_spec gesture_spec_pinch(void);
// Standard two-finger rotate recognizer.
struct gesture_spec gesture_spec_rotate(void);
// Validates all numeric parameters fail-closed (`P13`).
bool gesture_spec_validate(const struct gesture_spec *self, struct gesture_error *error);
// ---- motion/src/math.rs ------------------------------------------------------------------------

// Deterministic software exponential.
double math_exp(double x);
// Deterministic `exp(x) - 1`, retaining small differences.
double math_expm1(double x);
// Deterministic software sine.
double math_sin(double x);
// Deterministic software cosine.
double math_cos(double x);
// IEEE 754 binary64 square root — correctly rounded by the standard, so the platform intrinsic is
// already architecture-independent for finite inputs.
double math_sqrt(double x);
// ---- motion/src/native.rs ----------------------------------------------------------------------

// `None` for `steps()`, `linear()` and any number an `f32` cannot hold.
struct native_timing_option transition_native(const struct transition *self);
// ---- motion/src/parse.rs -----------------------------------------------------------------------

void parse_error_put(struct builder *b, const struct parse_error *self);
static inline struct slice parse_error_text(const struct parse_error *self) {
    struct builder b = {};
    parse_error_put(&b, self);
    return built(&b);
}
// Parse the CSS shorthand.
bool transitions_parse(struct slice text, struct transitions *out, struct parse_error *error);
bool parse_time(struct slice s, double *out, struct parse_error *error);
// The functions an easing may be, each with its kind (LLP 1081 D8): CSS's, and the spring Exact
// adds, spelled `-exact-` because WebKit's own `-exact-spring()` takes other arguments in another
// order.
extern const struct slice_slice_pair_list EASING_FUNCTIONS;
bool parse_easing(struct slice s, struct timing_function *out, struct parse_error *error);
// An easing function's call: the function, by its name in any case (`word::easing_call`), and its
// borrowed argument text.
struct slice_slice_pair_option parse_call(struct slice s);
// ---- motion/src/path.rs ------------------------------------------------------------------------

// Whether the two paths interpolate: the same commands, one for one.
bool path_value_interpolable(const struct path_value *self, const struct path_value *other);
// The path at `progress` from `self` to `to`, which must be `PathValue::interpolable` with it:
// each number linearly (an easing that overshoots extrapolates), an arc's flags discretely at one
// half.
struct path_value path_value_lerp(const struct path_value *self, const struct path_value *to, double progress);
// Whether every number is finite.
bool path_value_is_finite(const struct path_value *self);
// ---- motion/src/property.rs --------------------------------------------------------------------

// The property numbered `slot` (its discriminant): every property, `Property::Layout` and
// `Property::D` included.
enum property_property property_property_from_slot(uint32_t slot);
// Whether only the elements of an SVG drawing have this property.
bool property_property_is_svg(enum property_property self);
// Every authorable property, in wire order (`Property::Layout` is the host's, not an author's,
// and never on the wire).
extern const struct property_property_list PROPERTY_PROPERTY_ALL;
// How many properties there are on the wire.
enum : size_t { PROPERTY_PROPERTY_COUNT = 27 };
// How many properties the engine has slots for: the wire's, then `Property::Layout` and
// `Property::D`.
extern const size_t PROPERTY_PROPERTY_SLOTS;
// The paint properties: repainted, never laid out. A native host's paint pass owns them (LLP 1062
// D2): CSS's box colours and `box-shadow`, and an SVG element's `fill` and `stroke` (LLP 1055.000
// D6).
extern const struct property_property_list PROPERTY_PROPERTY_PAINT;
// CSS name, or the internal name of a host or engine property.
struct slice property_property_name(enum property_property self);
// Names shared by transitions and keyframes. Only transitions also accept SVG `d`.
struct property_property_option property_property_from_author_name(struct slice name);
// The name a browser knows the property by: `Property::name`, but `-exact-tint-color`, which the
// web host carries as the registered custom property `--exact-tint` (LLP 1062 D6).
struct slice property_property_css_name(enum property_property self);
// From a name in stored plan text: an author name, or the `Property::css_name` a serialized
// keyframes rule carries `-exact-tint-color` by (LLP 1081 D5). Author text goes through
// `Property::from_author_name`.
struct property_property_option property_property_from_name(struct slice name);
// Whether the value is a colour: premultiplied, four channels.
bool property_property_is_color(enum property_property self);
// Whether a `-exact-spring()` drives the property as physics, carrying velocity across an
// interruption. The web lowers these springs to frames; every other property (paint, SVG geometry
// and paint) plays a spring as its curve from rest, a CSS `linear()` easing, on every host (LLP
// 1062 D3).
bool property_property_springs(enum property_property self);
// How many components the value carries: four for `translate` (its x and y lengths, then its x
// and y percentages of the box, which CSS interpolates componentwise as a `calc()`), two for
// `scale`, of which a gesture uses the first, three for `box-shadow`'s geometry and for a
// variation axis, four for a colour and for `layout`'s box, else one.
size_t property_property_components(enum property_property self);
// The CSS initial value when numeric. Height initially is `auto`, not zero: a host must adopt an
// eligible authored target explicitly. A colour row's initial value is its own, and a position
// has none.
struct motion_property_value_option property_property_identity(enum property_property self);
// Every component zero (also transparent black).
extern const struct motion_property_value MOTION_PROPERTY_VALUE_ZERO;
// A scalar value.
struct motion_property_value motion_property_value_scalar(double x);
// A two-component value.
struct motion_property_value motion_property_value_new(double x, double y);
// A four-component value.
struct motion_property_value motion_property_value_four(double x, double y, double z, double w);
// One `font-variation-settings` axis: `value` in `x`, the tag's high and low 16 bits in `y` and
// `z`.
struct motion_property_value motion_property_value_axis(uint32_t tag, double value);
// The tag of a `Value::axis`.
uint32_t motion_property_value_axis_tag(struct motion_property_value self);
// A colour from OKLab components and alpha, stored premultiplied.
struct motion_property_value motion_property_value_oklab(double l, double a, double b, double alpha);
// The same colour as premultiplied OKLab (itself when it already is).
struct motion_property_value motion_property_value_to_oklab(struct motion_property_value self);
// Whether `other` is the same value: a colour in the other encoding is compared in OKLab, where a
// transition between the two keeps it.
bool motion_property_value_same(struct motion_property_value self, struct motion_property_value other);
// A colour's straight extended linear sRGB and alpha, unclipped.
struct f64_x3_f64_pair motion_property_value_linear_srgb(struct motion_property_value self);
// A colour from straight sRGB components in 0–1, stored premultiplied: the form CSS interpolates
// a colour with alpha in (CSS Color 4 §12.3).
struct motion_property_value motion_property_value_rgba(double r, double g, double b, double a);
// A colour value as straight 8-bit RGBA (alpha 0 is transparent black).
struct u8_x4 motion_property_value_to_rgba8(struct motion_property_value self);
// A colour value back to straight channels, each clamped to 0–1 as CSS clamps an out-of-gamut
// interpolation; transparent is transparent black.
struct f64_x4 motion_property_value_straight(struct motion_property_value self);
// Whether every component is finite.
bool motion_property_value_is_finite(struct motion_property_value self);
// Componentwise linear interpolation at `progress`.
struct motion_property_value motion_property_value_lerp(struct motion_property_value self, struct motion_property_value to, double progress);
// Whether the value uses only the components `property` has.
bool motion_property_value_fits(struct motion_property_value self, enum property_property property);
// Each component through `f`.
struct motion_property_value motion_property_value_map(struct motion_property_value self, double (*f)(void *context, double), void *context);
// Two values componentwise through `f`; mixed encodings meet in OKLab.
struct motion_property_value motion_property_value_zip(struct motion_property_value self, struct motion_property_value other, double (*f)(void *context, double, double), void *context);
// The components, in order.
struct f64_x4 motion_property_value_components(struct motion_property_value self);
// Componentwise difference.
struct motion_property_value motion_property_value_sub(struct motion_property_value self, struct motion_property_value other);
// Componentwise sum.
struct motion_property_value motion_property_value_add(struct motion_property_value self, struct motion_property_value other);
// ---- motion/src/spring.rs ----------------------------------------------------------------------

struct spring_config spring_config_default(void);
void spring_error_put(struct builder *b, struct spring_error self);
static inline struct slice spring_error_text(struct spring_error self) {
    struct builder b = {};
    spring_error_put(&b, self);
    return built(&b);
}
// Samples per second when lowering to keyframes or scanning for rest.
#define SAMPLE_RATE 240.0
// Whether both displacement and speed are under `REST_THRESHOLD`.
bool spring_sample_at_rest(struct spring_sample self);
// Check the parameters. Validated once, at the boundary.
bool spring_config_validate(struct spring_config self, struct spring_error *error);
// The state at `elapsed` seconds after being released at `displacement` from the target with
// `velocity`. Closed form in all three regimes.
struct spring_sample spring_config_sample(struct spring_config self, double displacement, double velocity, double elapsed);
// Evaluate active components of a 4-lane value sharing this config at `elapsed` seconds,
// computing time-dependent transcendentals once.
struct f64_x4_f64_x4_pair spring_config_sample_components(struct spring_config self, struct f64_x4 d, struct f64_x4 v, double elapsed);
// Lower a 4-lane spring displacement onto the `SAMPLE_RATE` grid for `0..count`, computing regime
// and per-lane coefficients once.
void spring_config_push_component_frames(struct spring_config self, struct f64_x4 d, struct f64_x4 v, size_t count, void (*push)(void *context, struct f64_x4), void *context);
// Seconds until the spring released at `displacement` with `velocity` first samples at rest on
// the `SAMPLE_RATE` grid, capped at `MAX_DURATION`. Zero when it is already at rest.
double spring_config_settle_time(struct spring_config self, double displacement, double velocity);
struct regime regime_new(struct spring_config config);
struct time_eval regime_at(struct regime self, double t);
struct lane lane_new(struct regime regime, double d, double v);
struct spring_sample lane_sample_at(struct lane self, struct time_eval time, struct spring_config config, double d, double v, double t);
double lane_settle_time(struct lane self, struct regime regime, struct spring_config config, double d, double v);
// The spring's curve from a unit displacement at rest, as a CSS `linear()` easing over its settle
// time (seconds): sixty stops a second, each at the f32 its CSS text carries, so a browser
// playing the text and an engine playing the value agree to the bit. How a property no spring
// drives as physics plays one (LLP 1062 D3), and how the web writes a `-exact-layout-transition`
// spring (LLP 1063).
struct f64_easing_pair spring_config_easing(struct spring_config self);
// ---- motion/src/transition.rs ------------------------------------------------------------------

// Most transitions one node may declare.
enum : size_t { MAX_TRANSITIONS = 8 };
// Whether this declaration covers `property`.
bool transition_property_covers(struct transition_property self, enum property_property property);
// From a `transition-property` name.
struct transition_property_option transition_property_from_name(struct slice name);
void transition_error_put(struct builder *b, struct transition_error self);
static inline struct slice transition_error_text(struct transition_error self) {
    struct builder b = {};
    transition_error_put(&b, self);
    return built(&b);
}
// CSS's initial transition: covers every property but starts nothing.
extern const struct transition TRANSITION_INITIAL;
// A transition with no delay.
struct transition transition_new(struct transition_property property, double duration, struct timing_function timing);
// Check every rule the evaluator relies on.
bool transition_validate(const struct transition *self, struct transition_error *error);
// The declaration as it governs `property`. A spring on a property no spring drives as physics
// (`Property::springs`: paint, a path's stroke) is its curve from rest, a `linear()` easing over
// its settle time: the web's CSS plays those properties itself, and CSS interrupts an easing from
// where it is (LLP 1062 D3).
struct transition transition_governing(const struct transition *self, enum property_property property);
// Whether a change under this declaration starts a transition at all. CSS: the combined duration
// (`max(duration, 0) + delay`) must be positive. A spring's combined duration is its settle time,
// never zero.
bool transition_starts(const struct transition *self);
// Explicit `transition: none`: covers no property.
extern const struct transitions TRANSITIONS_NONE;
// The declaration governing `property`, if any. When several cover it, the last wins (CSS
// Transitions §2.1: "the last one is used"). A spring on paint plays as `Transition::governing`
// says.
const struct transition *transitions_matching(const struct transitions *self, enum property_property property);
// Validate every declaration and the count.
bool transitions_validate(const struct transitions *self, struct transition_error *error);
// Start a transition under `declaration` at `now`.
struct running running_start(const struct transition *declaration, struct motion_property_value_motion_property_value_pair arg1, struct motion_property_value to, double now, struct motion_property_value reversing_adjusted_start, double reversing_shortening, struct f64_f64_pair_option translate_box);
// The easing's output progress at `now` (CSS §3.2 "timing function output"). A spring has no such
// number; it reports `1`.
double running_easing_progress(const struct running *self, double now);
// Sample value and completion without computing easing slope velocity.
struct motion_property_value_bool_pair running_sample_value(const struct running *self, double now);
// Sample at `now`. Before `start` (in the delay) the value is `from`; while pending, at the time
// it began.
struct running_sample running_sample(const struct running *self, double now);
// A running spring, lowered: its values on the `SAMPLE_RATE` grid from release to rest, evenly
// spaced, the last exactly `to`. `None` for an easing (CSS plays those itself). Each value is the
// same bits `Running::sample` would return at that grid time, so a host that plays these with
// linear interpolation shows the native curve.
//
// `SAMPLE_RATE`: crate::spring::SAMPLE_RATE
struct f64_motion_property_value_list_pair_option running_spring_frames(const struct running *self);
// When the transition ends if the frame at `now` starts it: its own end, or a pending one's moved
// by the wait (LLP 1003.001 D1).
double running_end_at(const struct running *self, double now);
// When it starts moving if the frame at `now` starts it.
double running_start_at(const struct running *self, double now);
double running_wait(const struct running *self, double now);
// When the transition ends, on the clock. A spring's end is its settle time on the sample grid.
double running_end_time(const struct running *self);
// Seconds until a spring released at `displacement` with `velocity` settles: the latest of its
// components' settle times on the sample grid.
double transition_settle_time(struct spring_config config, struct motion_property_value displacement, struct motion_property_value velocity, struct f64_f64_pair_option translate_box);
// A spring's displacement and velocity per component at `t`. A component neither displaced nor
// moving stays exactly zero, and costs nothing.
struct motion_property_value_motion_property_value_pair transition_spring(struct spring_config config, struct motion_property_value displacement, struct motion_property_value velocity, double t);
// ---- motion/src/uikit.rs -----------------------------------------------------------------------

// UIKit's settle threshold, as a fraction of the move.
#define EPSILON 1e-3
// Where Newton starts, in W = ω·duration (D2).
#define UIKIT_START 5.0
// ---- motion/src/velocity.rs --------------------------------------------------------------------

// How far back samples count, in seconds.
#define WINDOW 0.1
// Empty.
struct velocity_tracker velocity_tracker_new(void);
// Forget every sample.
void velocity_tracker_reset(struct velocity_tracker *self);
// Record a sample. Non-finite or out-of-order samples are ignored; a second sample at the same
// time replaces the first (the value shown then).
void velocity_tracker_push(struct velocity_tracker *self, double time, struct motion_property_value value);
// Move every sample by `offset` when the origin they are measured from changes, so the next one
// continues them.
void velocity_tracker_shift(struct velocity_tracker *self, struct motion_property_value offset);
// Velocity at `now` in value units per second; zero with fewer than two samples inside the
// window.
struct motion_property_value velocity_tracker_estimate(const struct velocity_tracker *self, double now);
// ---- motion/src/word.rs ------------------------------------------------------------------------

// Split outside parentheses. A space matches all CSS whitespace (CSS Syntax 3 §4.2). Keep empty
// fields so each grammar can diagnose missing arguments.
struct slice_list word_split_top_level(struct slice text, uint32_t sep);
// The number `word` is, in CSS's syntax (`is_number`); one too large for a double is infinite,
// which the grammars' validation refuses by name.
struct f64_option word_number(struct slice word);
// `word` without its unit `unit` (lower case), in any ASCII case.
struct slice_option word_strip_unit(struct slice word, struct slice unit);
// The seconds a time is: a CSS number, then `s` or `ms` in any case.
struct f64_option word_time(struct slice word);
// Whether `word` is written as a time, a number then `s` or `ms` in any case, even one `time`
// refuses (`1.2.3s`): an identifier that ends in `s` is not.
bool word_time_like(struct slice word);
// The keyword of `keywords` (each in lower case) that `word` is, in any ASCII case.
struct slice_option word_keyword(struct slice word, struct slice_list keywords);
// The easing keywords (CSS Easing 1 §2–§4).
extern const struct slice_list EASING_KEYWORDS;
// The easing function `word` calls, by its name in any case (`EASING_FUNCTIONS`): a word that
// starts `name(`, whatever follows, so a call with a computed argument (`steps(${n}, end)`) is
// one too.
struct slice_option word_easing_call(struct slice word);
// Whether `word` is an easing: one of `EASING_KEYWORDS` or a call of an easing function, in any
// case. Whether its arguments are right is the grammar's to say.
bool word_is_easing(struct slice word);
#endif
