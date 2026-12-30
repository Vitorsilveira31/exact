// The host and engine boundary (LLP 1172.005 E4, E11, E12).
#ifndef COMPILER_API_H
#define COMPILER_API_H
#include "../location/location.h"
#include "../scene/scene.h"
#include "../model/model.h"
#include "../core/core.h"

// The identity of one open engine, carried back by replies and acknowledgements.
struct draw_stamp {
    void *value;
};

// A single construction's authority, consumed by the engine factory.
struct draw_incarnation {
    uint64_t session;
    struct draw_stamp stamp;
};

// The live node and version of the committed inputs that authorized one draw.
struct draw_identity {
    uint64_t session;
    struct draw_stamp incarnation;
    uint32_t node;
    uint32_t generation;
    uint64_t version;
};

// The laid-out content box in logical pixels, relative to the canvas node.
struct draw_box {
    float x;
    float y;
    float width;
    float height;
};

// What made this request due after the turn.
enum draw_cause : uint8_t {
    DRAW_CAUSE_MOUNT,
    DRAW_CAUSE_ARGUMENTS,
    DRAW_CAUSE_GEOMETRY,
    DRAW_CAUSE_STYLE,
};

// The resolved drawing environment, using the canvas node's inherited style.
struct draw_environment {
    // Red, green, blue and alpha, each from 0 to 255.
    struct u8_x4_option current_color;
    // The node's inherited direction is right to left.
    bool rtl;
    // The backing colour space is Display P3. Otherwise it is sRGB.
    bool p3;
};

// Ordered command lists and the drawer's frame request. This interface has no frame delivery yet.
// A drawer that asks for a frame waits until another input changes. Image and font readiness are
// also absent as inputs: new assets do not wake a canvas, image handles are unavailable, and text
// uses the ABI's default metrics.
struct draw_list {
    struct u8_list_list lists;
    bool wants_frame;
};

enum draw_failure_kind : uint8_t {
    DRAW_FAILURE_UNKNOWN_SURFACE,
    DRAW_FAILURE_DRAWER,
    DRAW_FAILURE_UNAVAILABLE,
    DRAW_FAILURE_FULL,
};
// A current drawer's failure. A retired completion is instead refused by the door.
struct draw_failure {
    enum draw_failure_kind kind;
    union {
        struct slice unknown_surface;
        struct slice drawer;
        struct slice unavailable;
    };
};

// A presentation answer for one incarnation, even when two scenes have equal headers.
struct canvas_acknowledgement {
    struct draw_stamp incarnation;
    struct acknowledgement shown;
};

// Viewport and body font size, in points.
struct api_viewport {
    float width;
    float height;
    float font;
};

// What only the platform can answer, asked synchronously during layout and only within a call the
// host made.
struct api_platform {
    void *self;
    // The size of `text` in the platform's body font at `size` points. `width` is the widest
    // a line may be: infinite means unwrapped, and `0.0` wraps at every opportunity.
    struct scene_metrics (*measure)(void *, struct slice, float, float);
};

enum window_intent_kind : uint8_t {
    WINDOW_INTENT_OPEN,
    WINDOW_INTENT_CLOSE,
};
// Commit-drained outbound window intent emitted by a session (`LLP 1212.000` D3/D4). Never stored
// in `scene/tables/scene.json` so whole-snapshot replay cannot double-fire it.
struct window_intent {
    enum window_intent_kind kind;
    union {
        // Request opening or focusing a window at canonical `url`.
        struct {
            struct slice url;
            struct slice_option target_id;
            bool reuse;
            uint64_t issued_epoch;
        } open;
        // Closes this window. An action asks with `close()`. A sign-out in another window
        // asks the secondary windows of a guarded app with `force`.
        struct {
            bool force;
            uint64_t issued_epoch;
        } close;
    };
};

enum scroll_motion_kind : uint8_t {
    SCROLL_MOTION_START,
    SCROLL_MOTION_END,
    SCROLL_MOTION_BY,
    SCROLL_MOTION_OFFSET,
};
// The main-axis movement of a scroll container, in logical pixels.
struct scroll_motion {
    enum scroll_motion_kind kind;
    union {
        double by;
        double offset;
    };
};

struct api_scroll_position {
    double offset;
    double maximum;
};

struct api_scroll_position_option {
    bool some;
    struct api_scroll_position value;
};

enum control_edit_kind : uint8_t {
    CONTROL_EDIT_TOGGLE,
    CONTROL_EDIT_ADJUST,
    CONTROL_EDIT_COMMIT,
};
struct control_edit {
    enum control_edit_kind kind;
    union {
        struct {
            double value;
            bool commit;
        } adjust;
        // The end of a drag. Its adjustments already sent `input`, so only `change`
        // follows.
        double commit;
    };
};

enum field_action_kind : uint8_t {
    FIELD_ACTION_FOCUS,
    FIELD_ACTION_CHANGE,
    FIELD_ACTION_BLUR,
    FIELD_ACTION_SUBMIT,
    FIELD_ACTION_CONTROL,
#if ENGINE_API_CONTACT_INPUT
    FIELD_ACTION_CONTACT,
#endif
    FIELD_ACTION_CHOOSE,
    FIELD_ACTION_FILES,
    FIELD_ACTION_DIALOG,
    FIELD_ACTION_HOVER,
#if ENGINE_API_CONTEXT_INPUT
    FIELD_ACTION_CONTEXT_MENU,
#endif
};
struct field_action {
    enum field_action_kind kind;
    union {
        // The node and generation of the element that had the focus, if it is known.
        struct u32_u32_pair_option focus;
        struct slice change;
        // The node and generation of the element that takes the focus, if there is one.
        struct u32_u32_pair_option blur;
        struct control_edit control;
#if ENGINE_API_CONTACT_INPUT
        // The start or the end of a press on a shown range.
        struct contact *contact;
#endif
        struct field_choice *choose;
        // The session's Picked metadata, or an empty string when the copy failed. Only
        // the presenting window can resolve its handles.
        struct slice files;
        struct dialog_input *dialog;
        // A pointer crossing on a shown control, including a non-pressable group.
        bool hover;
    };
};

// A completed pointer press in layout pixels. Keyboard and assistive activation use Press.
struct mouse_release {
    struct f32_x2 client;
    // Present when the host places the control itself, relative to its border box.
    struct f32_x2_option border;
    // Bits 0 through 3 are Shift, Control, Alt and Meta.
    uint8_t modifiers;
    uint32_t detail;
};

enum touch_phase : uint8_t {
    TOUCH_PHASE_DOWN,
    TOUCH_PHASE_MOVE,
    TOUCH_PHASE_UP,
};

// A single pointer edge addressed to the mount where the test started the drag.
struct touch {
    uint32_t node;
    uint32_t mount;
    enum touch_phase phase;
    struct f64_x2 offset;
    struct f64_x2 client;
};

// A declared event from the mount that sends it, which may be gone when it arrives.
struct view_event {
    uint32_t node;
    uint32_t generation;
    struct slice event;
    // The payload as JSON text.
    struct slice_option payload;
};

enum api_event_kind : uint8_t {
#if EXACT_NATIVE
    API_EVENT_NATIVE,
#endif
    API_EVENT_PRESS,
    API_EVENT_TEXT,
    API_EVENT_BACK,
    API_EVENT_DISMISS_MODAL,
    API_EVENT_SCROLL,
    API_EVENT_CLOCK,
    API_EVENT_OBSERVED,
    API_EVENT_SHOWN,
#if EXACT_NATIVE
    API_EVENT_SUBMIT,
#endif
    API_EVENT_ENTER,
    API_EVENT_CONTEXT_MENU,
    API_EVENT_KEYBOARD_HEIGHT,
    API_EVENT_PICK,
    API_EVENT_FIELD,
    API_EVENT_PASTE,
    API_EVENT_MOUSE_PRESS,
#if !EXACT_CORE_PRODUCT
    API_EVENT_KEY,
    API_EVENT_REVEAL,
    API_EVENT_TOUCH,
    API_EVENT_VIEW,
#endif
#if EXACT_NATIVE || EXACT_IOS
    API_EVENT_TRAVERSE,
#endif
};
struct api_event {
    enum api_event_kind kind;
    union {
#if EXACT_NATIVE
        struct {
            struct scene_target target;
            enum native_event kind;
            uint64_t request;
            struct slice value;
        } native;
#endif
        struct {
            uint32_t node;
        } press;
        struct {
            uint32_t node;
            struct slice text;
        } text;
        // Atomically dismiss the modal group rooted at `modal_root_visit` (`LLP 1212.000`
        // D3).
        struct {
            uint64_t modal_root_visit;
        } dismiss_modal;
        // Scroll the addressed container; `position` is filled in the turn record.
        struct {
            uint32_t node;
            struct scroll_motion motion;
            struct api_scroll_position_option position;
        } scroll;
        // Trusted development input: move the seek clock by this interval or to its next
        // deadline. A host that selects captured arms with `Deadlines::armed_deadline`
        // cannot post this command on a live clock. Legacy live carriers can post
        // intervals only.
        struct {
            struct f64_option by_ms;
        } clock;
        // What the platform did (LLP 1172.023.000 §5), posted like any input. The
        // record's value range indexes `value`. One whose node or generation its revision
        // no longer holds is recorded and writes nothing.
        struct {
            struct scene_observation record;
            struct u8_list value;
        } observed;
        // Compatibility input from a caller already bound to the current construction. A
        // `Press`, `MousePress` or `Text` aimed at a node as `revision` showed it (R14).
        // It runs only if that identity was shown and the node still exists at that
        // generation, is uncovered and takes input when dispatched; otherwise `Dropped`,
        // with no handler and no write.
        struct {
            uint64_t revision;
            uint32_t generation;
            struct api_event *input;
        } shown;
#if EXACT_NATIVE
        // A native field's Return, posted through `ShownInputs::post_shown` with the
        // displayed target. Earlier text events in that queue apply before the handler.
        struct {
            struct scene_target target;
        } submit;
#endif
        // An authored Enter on a single-line field with a submit handler.
        struct {
            uint32_t node;
        } enter;
        // An authored context gesture on the current test surface.
        struct {
            uint32_t node;
        } context_menu;
        // A resting keyboard measurement in an authored test, or release the override.
        struct {
            struct f32_option points;
        } keyboard_height;
        // An authored file selection in the native metadata format. None cancels the
        // picker.
        struct {
            uint32_t node;
            struct slice_option wire;
        } pick;
        // A field action from a terminal presenter, addressed through post_shown.
        struct {
            uint32_t node;
            struct field_action action;
        } field;
        // Plain text supplied by an authored test for insertion at the end of a field.
        struct {
            uint32_t node;
            struct slice text;
        } paste;
        struct {
            uint32_t node;
            struct mouse_release release;
        } mouse_press;
#if !EXACT_CORE_PRODUCT
        // A complete key press addressed to the focused control in an authored test.
        struct {
            uint32_t node;
            struct slice key;
        } key;
        // Reveal a mounted target in an authored test without activating it.
        struct {
            uint32_t node;
        } reveal;
        struct touch touch;
        // An event that an authored test sends as a native view.
        struct view_event view;
#endif
#if EXACT_NATIVE || EXACT_IOS
        // A platform Back selection on the stack shown at this revision.
        struct {
            struct acknowledgement shown;
            uint32_t outlet;
            uint64_t source;
            uint64_t destination;
        } traverse;
#endif
    };
};

enum contact_edge : uint8_t {
    CONTACT_EDGE_DOWN,
    CONTACT_EDGE_UP,
    // The system or the app ended the press.
    CONTACT_EDGE_CANCEL,
};

enum pointer_type : uint8_t {
    POINTER_TYPE_MOUSE,
    POINTER_TYPE_TOUCH,
    POINTER_TYPE_PEN,
};

// The start or the end of a press that a host tells an app.
struct contact {
    enum contact_edge edge;
    struct mouse_release at;
    enum pointer_type pointer;
    // From 0 to 1.
    float pressure;
};

struct mouse_release_option {
    bool some;
    struct mouse_release value;
};

// A displayed command button, or a dismissal request addressed to the dialog itself when there is
// no button. The worker retains the visit.
struct dialog_input {
    struct mouse_release_option release;
    struct slice_option command;
    struct slice name;
    uint32_t dialog;
    uint32_t generation;
    struct slice_option top;
};

// The displayed option. Equal titles or values need not identify the same child.
struct field_choice {
    uint32_t node;
    uint32_t generation;
    struct slice title;
    struct slice value;
    bool enabled;
};

// Milliseconds on the session clock at input admission.
struct arrival {
    uint64_t ingress_bits;
    double observed_ms;
};

enum arrival_record_kind : uint8_t {
    ARRIVAL_RECORD_INGRESS,
    ARRIVAL_RECORD_OBSERVED,
};
struct arrival_record {
    enum arrival_record_kind kind;
    union {
        double ingress;
        struct {
            double ingress_ms;
            double observed_ms;
        } observed;
    };
};

enum api_question_kind : uint8_t {
    API_QUESTION_FIND,
    API_QUESTION_TEXT,
    API_QUESTION_SITE,
    API_QUESTION_SOURCES,
    API_QUESTION_SET_TOKEN,
    API_QUESTION_WAKELOCK,
    API_QUESTION_DISABLED,
};
// Each synchronous question drains earlier posted input in order (LLP 1172.005 E4).
struct api_question {
    enum api_question_kind kind;
    union {
        struct {
            struct slice test_id;
        } find;
        struct {
            uint32_t node;
        } text;
        struct {
            uint32_t node;
        } site;
        // Set a design token, swap the plan in place, and return the changed lines.
        struct {
            struct slice name;
            struct slice value;
        } set_token;
        struct {
            struct slice test_id;
        } disabled;
    };
};

// The authored call site of a mounted shared body.
struct component_use_source {
    uint32_t use_id;
    struct protocol_source source;
    // The caller's public path in the mounted development table.
    struct slice_option file;
};

struct component_use_source_option {
    bool some;
    struct component_use_source value;
};

enum presenter_kind : uint8_t {
    PRESENTER_LABELS,
    PRESENTER_NAVIGATION_BAR,
    PRESENTER_CONTENT,
    PRESENTER_UNMOUNTED,
};
struct presenter {
    enum presenter_kind kind;
    union {
        struct {
            uint32_t count;
            bool accessibility;
        } labels;
        struct {
            bool accessibility;
        } navigation_bar;
    };
};

struct presenter_option {
    bool some;
    struct presenter value;
};

struct api_site {
    // Mounted plan node ordinal. Expanded copies can share one source extent.
    struct u32_option declaration;
    struct protocol_source source;
    struct slice_slice_pair_list tokens;
    // The Contract files captured by the mounted development table.
    struct slice_option contract_revision;
    // The use site when this node comes from a shared component body.
    struct component_use_source_option instance;
#if !EXACT_CORE_PRODUCT
    // The mounted header's projection or the declaration that prevented it.
    struct unit_u32_slice_pair_result_option header;
    // UIKit objects observed in the presenting window.
    struct presenter_option presenter;
#endif
};

// Whether a session wants the display kept awake: true while at least one element displayed on a
// visible route says `wakelock="screen"` (LLP 1172.008.001 D2). `incarnation` names the session's
// mount since it opened and `revision` counts the changes of `held` within it, so a host can drop
// a stale or repeated delivery and skip the ones between.
struct wakelock {
    uint64_t incarnation;
    uint64_t revision;
    bool held;
};

enum answered_kind : uint8_t {
    ANSWERED_NODE,
    ANSWERED_TEXTS,
    ANSWERED_SITE,
    ANSWERED_WAKELOCK,
    ANSWERED_DISABLED,
};
struct answered {
    enum answered_kind kind;
    union {
        struct u32_option node;
        struct slice_list texts;
        struct api_site site;
        struct wakelock wakelock;
        struct bool_option disabled;
    };
};

struct api_work_unit {
    struct slice target;
    struct slice method;
    struct slice url;
    struct slice_slice_pair_list headers;
    struct u8_list body;
    bool forced;
    // Explicitly true when the engine proved this request is safe to coalesce and cache
    // (e.g., `GET` with empty body or a verified query-only GraphQL `POST`, `LLP 1240.004`
    // D1). Always `false` for mutations and arbitrary `POST`/`PUT`/`PATCH`/`DELETE`.
    bool cacheable;
};

// How a request failed before a usable reply. `Status` and `Decode` give the app `error`; the
// others give `offline`, `timeout` and `refused`.
enum api_failure_kind : uint8_t {
    API_FAILURE_KIND_NETWORK,
    API_FAILURE_KIND_TIMEOUT,
    API_FAILURE_KIND_REFUSED,
    API_FAILURE_KIND_STATUS,
    API_FAILURE_KIND_DECODE,
};

// Why an app source's function gave no value; what the app's resource or send then shows.
enum api_call_failure_kind : uint8_t {
    API_CALL_FAILURE_KIND_UNKNOWN_SOURCE,
    API_CALL_FAILURE_KIND_BAD_ARGUMENTS,
    API_CALL_FAILURE_KIND_UNAVAILABLE,
};

struct api_call_failure {
    enum api_call_failure_kind kind;
    struct slice message;
    struct slice_option source_code;
};

struct u8_list_api_call_failure_result {
    bool ok;
    union {
        struct u8_list value;
        struct api_call_failure error;
    };
};

// Why durable work failed to complete.
enum durable_failure_kind : uint8_t {
    DURABLE_FAILURE_KIND_UNAVAILABLE,
    DURABLE_FAILURE_KIND_REFUSED,
    DURABLE_FAILURE_KIND_ABORTED,
    DURABLE_FAILURE_KIND_RECOVERY_REQUIRED,
};

struct durable_failure {
    enum durable_failure_kind kind;
    struct slice message;
};

struct u8_list_durable_failure_result {
    bool ok;
    union {
        struct u8_list value;
        struct durable_failure error;
    };
};

// The terminal completion of a `DurableWork` item, delivered through `Engine::deliver`.
struct durable_completion {
    uint64_t operation;
    uint64_t attempt;
    enum recovery recovery;
    struct u8_list_durable_failure_result outcome;
};

struct draw_list_draw_failure_result {
    bool ok;
    union {
        struct draw_list value;
        struct draw_failure error;
    };
};

enum api_reply_kind : uint8_t {
    API_REPLY_RESPONSE,
    API_REPLY_FAILED,
    API_REPLY_CALLED,
    API_REPLY_DURABLE,
#if EXACT_CANVAS_DRAW
    API_REPLY_DRAWN,
#endif
};
struct api_reply {
    enum api_reply_kind kind;
    union {
        struct {
            uint16_t status;
            struct slice_slice_pair_list headers;
            struct u8_list body;
        } response;
        struct {
            enum api_failure_kind kind;
            struct slice message;
        } failed;
        // The answer to a `Call`: the function's value in the plan's value encoding, or
        // why it gave none. The data layer checks the value against the source row's
        // type. When the interim engine's data layer rejects a value of another type or a
        // call answer for HTTP work, delivery spends the capability and reports
        // `ReplyRefused`.
        struct u8_list_api_call_failure_result called;
        // The terminal answer to a `DurableWork` item, delivered to a
        // `Kind::Durable(Recovery)` capability. Delivered to one-shot HTTP or app-call
        // work, it is refused as `Called` is for HTTP work: `ReplyRefused` where the
        // interim engine's data layer rejects it on a one-shot capability.
        struct durable_completion durable;
#if EXACT_CANVAS_DRAW
        // A Canvas 2D result, delivered to the capability released with its draw request.
        struct draw_list_draw_failure_result drawn;
#endif
    };
};

enum api_cause_kind : uint8_t {
    API_CAUSE_OPEN,
    API_CAUSE_EVENT,
    API_CAUSE_DELIVER,
    API_CAUSE_EDIT,
    API_CAUSE_CLOCK_FIRED,
};
struct api_cause {
    enum api_cause_kind kind;
    union {
        struct slice open;
        struct api_event event;
        uint64_t deliver;
        struct slice edit;
        // One step of a native wake, with the arm captured when scheduling it.
        struct clock_firing *clock_fired;
    };
};

struct api_write {
    struct slice slot;
    struct slice value;
    struct protocol_source_option source;
};

enum read_kind : uint8_t {
    READ_KIND_STATE,
    READ_KIND_DERIVE,
    READ_KIND_RESOURCE,
    // A mutation status loaded by the turn.
    READ_KIND_MUTATION,
    READ_KIND_PARAM,
};

// A value read during a turn. A turn lists its reads in first-read order, each once.
struct api_read {
    enum read_kind kind;
    struct slice name;
    // Owning instance keys joined by `/`, empty at the root.
    struct slice scope;
};

struct api_read_list {
    struct api_read *at;
    uint32_t count, room;
};

struct api_write_list {
    struct api_write *at;
    uint32_t count, room;
};

struct arrival_option {
    bool some;
    struct arrival value;
};

struct api_turn {
    uint64_t index;
    struct api_cause cause;
    struct api_read_list reads;
    struct api_write_list writes;
    enum verdict verdict;
    struct u64_list released;
    struct u64_list cancelled;
    struct slice url;
    // The ingress reading carried by the posted input that ran.
    struct arrival_option arrival;
};

// The time and tolerance of the session clock's earliest deadline (LLP 1172.005 E1, E13).
struct deadline {
    // When it is due, on the session clock, in milliseconds.
    double at_ms;
    // The session clock as the last turn left it.
    double now_ms;
    // How late a wake may come: the timers' declared tolerance. An armed frame timer's is one
    // frame, once `Deadlines::present_frames` has been told how long that is, and the host
    // wakes it at the display's first frame from `at_ms` on.
    double tolerance_ms;
};

// The construction's process-local identity. The issuer never recycles an identity, even after
// the engine and all its carriers have been dropped.
struct reply_stamp {
    uint64_t value;
};

// The issuing engine checked by the reply, clock and shown-input doors.
struct construction {
    uint64_t session;
    uint64_t generation;
    struct reply_stamp stamp;
};

// A native arm: retain it from scheduling through firing.
struct armed_deadline {
    struct deadline time;
    struct construction construction;
    uint64_t owner;
};

// The portion of a wake that ran as one turn.
struct clock_step {
    struct f64_option scheduled_ms;
    double by_ms;
};

struct clock_step_option {
    bool some;
    struct clock_step value;
};

// The cutoff and every observation a live callback made, in order.
struct live_clock_step {
    double cutoff_ms;
    struct f64_list samples;
    // The display's frame that paced the frame timers, or zero for their 60 Hz beat.
    double frame_ms;
};

struct live_clock_step_option {
    bool some;
    struct live_clock_step value;
};

// The wake and its reading. A turn record also names the scheduled work it reached.
struct clock_firing {
    struct armed_deadline arm;
    // The time settled by the firing.
    double now_ms;
    struct clock_step_option step;
    struct live_clock_step_option live;
    // The host's session-clock reading when it posted this wake.
    struct arrival_option arrival;
};

// Hold this beside a target from the issuing presentation.
struct shown_identity {
    struct construction construction;
};

// Input posted by the trusted host against a displayed target.
struct shown_input {
    struct api_event event;
    bool secure_at_capture;
};

// The host's safe area, in points. The default is zero on all four edges.
struct safe_area_insets {
    float top;
    float right;
    float bottom;
    float left;
};

// AppKit's mounted session, content view and display in window points, with the physical safe
// area of the content view before any layout clearance.
struct window_frames {
    struct segment_rect session;
    struct segment_rect content;
    struct segment_rect display;
    struct safe_area_insets content_safe;
    // Window points per page point for the document allocation.
    double page_zoom;
    // Left and right screen areas in top-down allocation points.
    struct f32_x4_x2 auxiliary;
    bool reads_auxiliary;
};

// Raw AppKit sheet measurements. All frames are in the sheet window's coordinates. A zoomed
// column's layout can use different insets from its native view.
struct sheet_geometry {
    struct segment_rect pane;
    struct segment_rect presenter;
    struct segment_rect session;
    struct segment_rect display;
    struct safe_area_insets pane_safe;
    struct safe_area_insets presenter_safe;
    struct safe_area_insets session_safe;
    struct safe_area_insets content;
    struct safe_area_insets screen;
    uint32_t has_screen;
    // As for WindowFrames, relative to the pane.
    struct f32_x4_x2 auxiliary;
    bool reads_auxiliary;
};

struct safe_area_insets_option {
    bool some;
    struct safe_area_insets value;
};

struct window_frames_option {
    bool some;
    struct window_frames value;
};

// Extra document measurements in their own coordinate spaces. A missing source uses the authored
// fallback. A measured zero is authoritative.
struct window_insets {
    struct safe_area_insets_option content;
    struct safe_area_insets_option screen;
    // With a hierarchy, report session, content and screen in window points. Without one, the
    // host supplies the logical layout values directly.
    struct window_frames_option frames;
    // Geometry-only reports retain the last system scheme.
    struct bool_option system_dark;
    // Whether a screen reader runs. `None` retains the last report.
    struct bool_option screen_reader;
    // Whether the window has the full screen. `None` retains the last report.
    struct bool_option fullscreen;
    // The person's display settings, as the preference bits in `DISPLAY`. `None` retains the
    // last report.
    struct u32_option display;
};

enum comparison : uint8_t {
    COMPARISON_SESSION,
    COMPARISON_GENERATION,
    COMPARISON_STAMP,
    COMPARISON_OWNER,
};

struct reply_stamp_option {
    bool some;
    struct reply_stamp value;
};

struct reply_epoch {
    struct reply_stamp_option stamp;
    uint64_t generation;
};

// A mounted route root. A reused node number alone cannot identify an owner.
struct content_owner_id {
    uint32_t node;
    uint32_t generation;
};

// The route controller's allocation and remaining safe area, in points. Exclude clearance already
// applied by the host from both measurements. Cover (1) leaves the band available for
// observations without insetting the root. Contain (0) lays the root inside all four edges.
struct owner_sample {
    float width;
    float height;
    struct safe_area_insets safe_area;
    uint32_t cover;
};

// Physical controller minimums and the opening gap of a headerless grouped list, in points.
struct viewport_controller_margins {
    float left;
    float right;
    float first_section_top;
};

// One observation of a mounted scroll port, in native points.
struct scroll_measurement {
    struct safe_area_insets adjusted;
    struct segment_rect frame;
    struct segment_rect content;
};

// A scroll port's reach to the controller edges, remaining unsafe overlap, and keyboard occlusion
// measured from the extended port.
struct scroll_terms {
    struct safe_area_insets reach;
    struct safe_area_insets overlap;
    struct safe_area_insets keyboard;
};

// Padding moves the rows. Only its matching inset share reduces host clearance.
struct scroll_clearance {
    struct safe_area_insets padding;
    struct safe_area_insets credit;
};

// Matching inset reads in physical top, right, bottom, left bit order. A zero measurement still
// identifies the source of the padding.
struct navigation_clearance {
    struct safe_area_insets padding;
    struct safe_area_insets credit;
    uint8_t edges;
};

// Session-owned document layout environment in CSS points (`LLP 1245.000` S1).
struct viewport_layout_env {
    struct f32_x4 safe_area;
    struct f32_x2 viewport;
    struct layout_regions regions;
    struct env_viewport_fold fold;
    float keyboard_height;
};

// Complete atomic host viewport sample (`LLP 1245.000` S1).
struct viewport_sample {
    float width;
    float height;
    float font;
    struct safe_area_insets safe_area;
    struct layout_regions regions;
    float keyboard_height;
    struct env_viewport_fold fold;
    // System preferences in plan order. Bit 30 requests compact automatic splits. Bit 31
    // marks a linked, available pane controller.
    uint32_t preferences;
};

struct api_event_bool_pair {
    struct api_event first;
    bool second;
};

struct capability_info_reply_stamp_pair {
    struct capability_info first;
    struct reply_stamp second;
};

struct armed_deadline_f64_pair {
    struct armed_deadline first;
    double second;
};

struct armed_deadline_f64_pair_option {
    bool some;
    struct armed_deadline_f64_pair value;
};

struct reply_epoch_option {
    bool some;
    struct reply_epoch value;
};

struct window_intent_list {
    struct window_intent *at;
    uint32_t count, room;
};

struct api_turn_list {
    struct api_turn *at;
    uint32_t count, room;
};

struct u64_content_owner_id_map {
    struct u64_content_owner_id_map_entry *at;
    uint32_t count, room;
};

struct api_work_unit_u32_pair_list {
    struct api_work_unit_u32_pair *at;
    uint32_t count, room;
};

struct api_work_unit_u32_pair {
    struct api_work_unit first;
    uint32_t second;
};

struct api_work_unit_option {
    bool some;
    struct api_work_unit value;
};

struct api_reply_option {
    bool some;
    struct api_reply value;
};

struct u64_api_turn_pair_list {
    struct u64_api_turn_pair *at;
    uint32_t count, room;
};

struct u64_api_turn_pair {
    uint64_t first;
    struct api_turn second;
};

struct slice_durable_completion_map {
    struct slice_durable_completion_map_entry *at;
    uint32_t count, room;
};

struct field_choice_option {
    bool some;
    struct field_choice value;
};

struct content_owner_id_option {
    bool some;
    struct content_owner_id value;
};

struct verdict_api_write_list_pair {
    enum verdict first;
    struct api_write_list second;
};

struct content_owner_id_u8_pair {
    struct content_owner_id first;
    uint8_t second;
};

struct content_owner_id_u8_pair_option {
    bool some;
    struct content_owner_id_u8_pair value;
};

struct scroll_measurement_option {
    bool some;
    struct scroll_measurement value;
};

struct content_owner_id_u8_scroll_measurement_option_triple {
    struct content_owner_id first;
    uint8_t second;
    struct scroll_measurement_option third;
};

struct content_owner_id_u8_scroll_measurement_option_triple_option {
    bool some;
    struct content_owner_id_u8_scroll_measurement_option_triple value;
};

struct owner_sample_option {
    bool some;
    struct owner_sample value;
};

struct viewport_controller_margins_option {
    bool some;
    struct viewport_controller_margins value;
};

struct armed_deadline_option {
    bool some;
    struct armed_deadline value;
};

struct api_site_option {
    bool some;
    struct api_site value;
};

struct api_turn_ref_list {
    const struct api_turn **at;
    uint32_t count, room;
};

struct deadline_option {
    bool some;
    struct deadline value;
};

struct scroll_clearance_option {
    bool some;
    struct scroll_clearance value;
};

struct navigation_clearance_option {
    bool some;
    struct navigation_clearance value;
};

struct scroll_terms_option {
    bool some;
    struct scroll_terms value;
};

struct verdict_arrival_option_pair {
    enum verdict first;
    struct arrival_option second;
};

struct window_insets_option {
    bool some;
    struct window_insets value;
};

struct armed_deadline_ref_arrival_option_pair {
    const struct armed_deadline *first;
    struct arrival_option second;
};

struct armed_deadline_ref_arrival_option_pair_option {
    bool some;
    struct armed_deadline_ref_arrival_option_pair value;
};

struct window_intent_option {
    bool some;
    struct window_intent value;
};

struct field_choice_list {
    struct field_choice *at;
    uint32_t count, room;
};

struct u8_list_api_call_failure_result_option {
    bool some;
    struct u8_list_api_call_failure_result value;
};

struct acknowledgement_canvas_acknowledgement_pair {
    struct acknowledgement first;
    struct canvas_acknowledgement second;
};

struct acknowledgement_canvas_acknowledgement_pair_option {
    bool some;
    struct acknowledgement_canvas_acknowledgement_pair value;
};

struct api_call_failure_kind_slice_pair {
    enum api_call_failure_kind first;
    struct slice second;
};

struct draw_box_option {
    bool some;
    struct draw_box value;
};

struct draw_list_option {
    bool some;
    struct draw_list value;
};

struct draw_failure_option {
    bool some;
    struct draw_failure value;
};

struct u64_content_owner_id_map_entry {
    uint64_t key;
    struct content_owner_id value;
};

struct slice_durable_completion_map_entry {
    struct slice key;
    struct durable_completion value;
};

#include "support.h"

// ---- engine/api/src/drawing.rs -----------------------------------------------------------------

bool draw_stamp_equal(const struct draw_stamp *self, const struct draw_stamp *other);
// ---- engine/api/src/lib.rs ---------------------------------------------------------------------

// Slice and validate the UTF-8 text payload addressed by a scene `Observation`.
bool api_observation_text(struct scene_observation record, struct u8_list value, struct slice *out, enum verdict *error);
#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
// Maximum UTF-8 bytes in a posted native keyboard record.
enum : size_t { MAX_NATIVE_KEY_BYTES = 256 };
#endif
bool mouse_release_valid(struct mouse_release self);
// The title and the line under it. The compiler joins the two with a tab and a line break.
struct slice_slice_option_pair field_choice_lines(const struct field_choice *self);
double arrival_ms(struct arrival self);
struct f64_option arrival_observed_ms(struct arrival self);
bool arrival_with_observation(struct arrival self, double observed_ms, struct arrival *out, struct slice *error);
bool arrival_equal(struct arrival self, struct arrival other);
bool arrival_try_from_f64(double ms, struct arrival *out, struct slice *error);
bool arrival_try_from_arrival_record(struct arrival_record record, struct arrival *out, struct slice *error);
struct arrival_record arrival_record_from_arrival(struct arrival arrival);
double f64_from_arrival(struct arrival arrival);
// Maximum byte length of an explicit application error code on `CallFailure`.
enum : size_t { MAX_CALL_FAILURE_CODE_BYTES = 64 };
// Returns `Some(code)` when `code` is a bounded, non-empty, printable non-whitespace ASCII
// application error code, or `None` otherwise.
struct slice_option api_valid_call_failure_code(struct slice code);
// Construct a failure carrying no explicit application error code.
struct api_call_failure api_call_failure_new(enum api_call_failure_kind kind, struct slice message);
// Construct a failure carrying an optional explicit application error code, dropping any code
// that fails `valid_call_failure_code`.
struct api_call_failure api_call_failure_with_source_code(enum api_call_failure_kind kind, struct slice message, struct slice_option source_code);
// Returns the Contract `Failure.code` exposed for this call failure: the validated explicit
// application error code when present, otherwise `"error"`.
struct slice api_call_failure_failure_code(const struct api_call_failure *self);
bool api_no_frame(double frame_ms);
// An editor value waiting for the engine, including a provisional IME edit.
struct u32_option api_event_text_edit_node(const struct api_event *self);
#if EXACT_NATIVE
// Keep the editor's capture-time privacy policy with delayed native text. The engine also checks
// the field at posting and at delivery.
struct shown_input shown_input_text(uint32_t node, struct slice text, bool secure_at_capture);
// Keep the capture-time privacy policy with a value or composition observation.
struct shown_input shown_input_observation(struct scene_observation record, struct u8_list value, bool secure_at_capture);
#endif
struct api_event_bool_pair shown_input_into_parts(struct shown_input self);
struct shown_input shown_input_from_api_event(struct api_event event);
// Reduce Motion, Reduce Transparency, Increase Contrast, Differentiate Without Color and Show
// Borders.
extern const uint32_t WINDOW_INSETS_DISPLAY;
// ---- engine/api/src/reply_authority.rs ---------------------------------------------------------

// Rotate the construction stamp and generation so every capability minted before this fence is
// rejected with `Verdict::StaleGeneration` (`LLP 1212.000` D4).
void reply_epoch_rotate(struct reply_epoch *self);
// Mint a reply for an owner supplied by an allocator that never reuses its leases.
struct capability_info_reply_stamp_pair reply_epoch_issue_for_owner(struct reply_epoch *self, uint64_t session, uint64_t ticket, uint64_t owner);
struct construction reply_epoch_construction(struct reply_epoch *self, uint64_t session);
enum verdict reply_epoch_admit(const struct reply_epoch *self, uint64_t session, const struct capability_info *info, struct reply_stamp stamp, struct u64_verdict_pair_option (*issued)(void *context, uint64_t), void *context);
bool reply_epoch_check_construction(const struct reply_epoch *self, uint64_t session, struct construction construction, bool (*compares)(void *context, enum comparison), void *context, enum verdict *error);
// A construction identity in the scene wire's generation range. One is reserved for scene
// producers that have no construction-scoped effects.
bool reply_stamp_scene_generation(struct reply_stamp self, uint32_t *out, struct slice *error);
// ---- engine/api/src/viewport.rs ----------------------------------------------------------------

struct viewport_controller_margins viewport_controller_margins_from_f32_x2(struct f32_x2 arg0);
struct api_viewport viewport_sample_viewport(const struct viewport_sample *self);
// Derive the canonical document `LayoutEnv` carried by this sample.
struct viewport_layout_env viewport_sample_layout_env(const struct viewport_sample *self);
// Validate all fields before mutating any engine state (`P13`).
bool viewport_sample_validate(const struct viewport_sample *self, struct slice *error);
#endif
