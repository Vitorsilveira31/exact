// The Apple session drives only the engine interface (LLP 1172.005).
#ifndef COMPILER_APPLE_H
#define COMPILER_APPLE_H
#include "../motion/motion.h"
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "../style/style.h"
#include "../layout/layout.h"
#include "../text/text.h"
#include "../scene/scene.h"
#include "../model/model.h"
#include "../core/core.h"
#include "../api/api.h"
#include "../images/images.h"
#include "../js-value/js-value.h"
#include "../core-eval/core-eval.h"
#include "../core-data/core-data.h"
#include "../core-fetch/core-fetch.h"
#include "../core-plan/core-plan.h"
#include "../core-layout/core-layout.h"
#include "../core-link/core-link.h"
#include "../markdown/markdown.h"
#include "../canvas/canvas.h"
#include "../observe/observe.h"
#include "../loader/loader.h"
#include "../clipboard/clipboard.h"
#include "../core-engine/core-engine.h"

struct command {
    uint32_t op;
    struct f64_x6 operands;
};

struct canvas_wake {
    size_t context;
    void (*signal)(size_t);
    void (*release)(size_t);
};

struct session_drawing {
    /* external exact_engine_carrier::drawing::DrawCarrier */ void *worker;
    /* std std::sync::mpsc::Receiver */ void *replies;
    struct u64_list retirements;
    struct acknowledgement_canvas_acknowledgement_pair_option acknowledgement;
#if EXACT_CANVAS_MEASURE
    struct size_x5 work;
#endif
};

struct row_info {
    uint32_t node;
    uint32_t generation;
    float x;
    float y;
    float width;
    float height;
    double scale;
    uint32_t reset;
};

struct command_list {
    struct command *at;
    uint32_t count, room;
};

struct row {
    struct row_info meta;
    struct command_list commands;
    struct slice error;
};

struct row_list {
    struct row *at;
    uint32_t count, room;
};

struct frame {
    struct scene_revision scene;
    struct row_list rows;
    bool drawing_only;
};

struct inset_readers {
    bool routed;
    bool controller;
    bool regions;
    bool padding;
    bool scroll_credit;
    bool dynamic_padding;
    bool reserved;
    bool keyboard;
};

struct scope {
    uint64_t epoch;
    uint64_t *generation;
#if EXACT_APP_HTTP
    /* external exact_js_ibex::capsec_carriers::HttpCalls */ void *http;
#endif
};

struct lease {
    struct scope first;
    uint64_t second;
};

struct lease_option {
    bool some;
    struct lease value;
};

struct app_modules_completion {
#if APPLE_SESSION_DATA_ACTOR
    struct lease_option actor;
#endif
    void (*send)(void *context, struct u8_list_api_call_failure_result_option);
    void *send_context;
};

struct app_modules_nested_data_capability {
    struct data_capability capability;
    /* external exact_js_ibex::carrier::local::LocalRequest */ void *request;
    struct app_modules_completion complete;
};

struct app_modules_nested_drawing_capability {
    struct drawing_capability capability;
    /* external exact_js_ibex::carrier::local::LocalRequest */ void *request;
    struct app_modules_completion complete;
};

struct app_modules_completion_option {
    bool some;
    struct app_modules_completion value;
};

struct app_modules_live_data_capability {
    struct data_capability capability;
    struct js_value_shape shape;
    uint64_t sequence;
    bool stream;
    struct app_modules_completion_option complete;
};

struct app_modules_live_drawing_capability {
    struct drawing_capability capability;
    struct js_value_shape shape;
    uint64_t sequence;
    bool stream;
    struct app_modules_completion_option complete;
};

struct app_modules_nested_data_capability_list {
    struct app_modules_nested_data_capability *at;
    uint32_t count, room;
};

struct u64_app_modules_live_data_capability_map {
    struct u64_app_modules_live_data_capability_map_entry *at;
    uint32_t count, room;
};

struct app_modules_pending_data_capability {
    uint64_t next;
#if APPLE_SESSION_IBEX_CARRIER
    struct app_modules_nested_data_capability_list inbox;
#endif
    struct api_call_data_capability_list ordinary;
    struct u64_app_modules_live_data_capability_map live;
};

struct app_modules_nested_drawing_capability_list {
    struct app_modules_nested_drawing_capability *at;
    uint32_t count, room;
};

struct u64_app_modules_live_drawing_capability_map {
    struct u64_app_modules_live_drawing_capability_map_entry *at;
    uint32_t count, room;
};

struct app_modules_pending_drawing_capability {
    uint64_t next;
#if APPLE_SESSION_IBEX_CARRIER
    struct app_modules_nested_drawing_capability_list inbox;
#endif
    struct api_call_drawing_capability_list ordinary;
    struct u64_app_modules_live_drawing_capability_map live;
};

enum notice_kind : uint8_t {
    NOTICE_CANCEL,
    NOTICE_START,
};
// Owned call data for a synchronous Swift callback, or for the AppKit worker mailbox.
struct notice {
    enum notice_kind kind;
    union {
        uint64_t cancel;
        struct {
            uint64_t id;
            struct capability_info stamp;
            bool stream;
            bool gesture;
            struct content_owner_id_option origin;
            struct slice target;
            struct u8_list args;
        } start;
    };
};

enum boot_bytes_storage_kind : uint8_t {
    BOOT_BYTES_STORAGE_BUNDLED,
    BOOT_BYTES_STORAGE_HEAP,
#if EXACT_MACOS
    BOOT_BYTES_STORAGE_MAPPED,
#endif
};
struct boot_bytes_storage {
    enum boot_bytes_storage_kind kind;
    union {
        struct u8_list bundled;
        struct u8_list heap;
#if EXACT_MACOS
        struct {
            uint8_t *first;
            size_t second;
        } mapped;
#endif
    };
};

struct boot_bytes {
    struct boot_bytes_storage value;
};

struct button_metrics_snapshot {
    void (*symbol)(void *, const uint8_t *, size_t, struct scene_metrics *);
    uint64_t generation;
    void *context;
    void (*measure)(void *, uint32_t, uint32_t, const uint8_t *, size_t, int32_t, int32_t, int32_t, struct scene_metrics *);
    void (*release)(void *);
};

// An owned Core Foundation object, or null.
struct hours_owned {
    const void *value;
};

struct window_product {
    struct exact_app *app;
    struct i32_option_boot_admitted_slice_result_pair_option admission;
};

// The platform's plain measurer answering the core's styled request as the current engine's plain
// constructors have it answered: the runs' text at the first run's size.
struct plain {
    struct api_platform *value;
};

struct measurer {
    void *self;
    bool (*load)(void *, struct u8_list, bool, struct plan_input *out, struct slice *error);
    struct styled_platform *(*for_plan)(void *, const struct plan *);
};

// Session-owned Apple gesture runtime and motion engine (zero global mutable state, `P12`).
struct apple_gesture_session {
    struct engine engine;
    struct gesture_runtime runtime;
    struct u64_list height_nodes;
    struct gesture_program_event_list last_events;
    struct press_claim press;
    struct haptic_cue_list pending_haptics;
    struct gesture_commit_list pending_commits;
};

// The primary gesture arbitrates scrolling. A photo measures contacts that land on its tap and
// hold targets.
struct gesture_registration {
    uint32_t primary;
    bool photo;
    bool press_only;
    bool handoff;
    double minimum;
};

// Session-owned Apple carrier wrapping `IbexAppCarrier` with borrowed FFI reply buffers.
struct apple_ibex_carrier {
    /* external exact_js_ibex::carrier::IbexAppCarrier */ void *carrier;
    struct u8_list reply;
    struct slice error;
};

enum local_event_kind : uint8_t {
    LOCAL_EVENT_DONE,
    LOCAL_EVENT_CANCEL,
};
struct local_event {
    enum local_event_kind kind;
    union {
        struct {
            uint64_t id;
            bool ok;
            struct u8_list body;
        } done;
    };
};

struct local_event_list {
    struct local_event *at;
    uint32_t count, room;
};

struct bridge_state {
    bool cancelled;
    struct local_event_list events;
};

struct local_bridge {
    struct bridge_state state;
    /* std std::sync::poison::condvar::Condvar */ void *wake;
};

struct identifiers_cursor {
    struct u64_u64_pair_option since;
    struct u32_u32_slice_bool_triple_map names;
};

struct kept_secrets {
    /* external exact_apple_keychain::kept::KeptStore */ void *value;
};

enum turn_retention : uint8_t {
    TURN_RETENTION_FORGETTING,
    TURN_RETENTION_READING,
    TURN_RETENTION_KEEPING,
};

struct platform_measure {
    void (*value)(const uint8_t *, size_t, float, float, struct scene_metrics *);
};

struct app_modules_pending_data_capability_option {
    bool some;
    struct app_modules_pending_data_capability value;
};

// Retain a host wake callback through all in-flight notifications (LLP 1212.003 D1).
struct wake_box {
    size_t ctx;
    void (*wake)(void *);
    void (*drop_fn)(void *);
};

struct wake_box_option {
    bool some;
    struct wake_box value;
};

struct window_io {
    struct slice intent_url;
    struct slice intent_target;
    struct u8_list nav_bytes;
#if EXACT_APPLE_WORLD
    struct u8_list surface_args;
#endif
#if !EXACT_CORE_PRODUCT
    struct wake_box_option wake_guard;
#endif
};

struct session_drawing_option {
    bool some;
    struct session_drawing value;
};

struct session_state_core_engine_core_engine {
#if APPLE_SESSION_APP_MODULES
    struct app_modules_pending_data_capability_option modules;
#endif
    struct loaded_loaded_core_engine_core_engine_callback_option engine;
    struct slice error;
    struct slice_exchange_map carried;
    struct window_io window_io;
    struct i64_option clock_origin;
    struct f64_option uptime_at_zero;
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
    struct voices sounds;
#endif
    struct slice output;
    void (*settle)(struct loaded_loaded_core_engine_core_engine_callback *);
    enum turn_retention turns;
#if EXACT_APPLE_CANVAS
    struct session_drawing_option canvas;
#endif
};

struct app_modules_pending_drawing_capability_option {
    bool some;
    struct app_modules_pending_drawing_capability value;
};

struct session_state_core_drawing {
#if APPLE_SESSION_APP_MODULES
    struct app_modules_pending_drawing_capability_option modules;
#endif
    struct loaded_loaded_core_drawing_callback_option engine;
    struct slice error;
    struct slice_exchange_map carried;
    struct window_io window_io;
    struct i64_option clock_origin;
    struct f64_option uptime_at_zero;
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
    struct voices sounds;
#endif
    struct slice output;
    void (*settle)(struct loaded_loaded_core_drawing_callback *);
    enum turn_retention turns;
#if EXACT_APPLE_CANVAS
    struct session_drawing_option canvas;
#endif
};

// The session's committed wake result, which an Apple host reads after each take (LLP
// 1172.008.001 D2). `incarnation` and `revision` order deliveries, so the host can skip
// intermediate ones and drop stale or repeated ones.
struct wake_record {
    uint64_t incarnation;
    uint64_t revision;
    bool held;
};

// A scene supplies its allowed directions and actual interface orientation together. Zero is an
// unknown observation. All masks use the plan's orientation bit order.
struct orientation_sample {
    uint8_t manifest;
    uint8_t platform;
    uint8_t natural;
    uint8_t observed;
};

// Flat C-ABI projection of one `Table::Reorder` row and its mounted row layout (`LLP 1215.004`).
// Shared across `exact-apple-session` and `exact-apple-images` (`P11`) so the gesture bridge
// never casts an opaque snapshot pointer across crate boundaries.
struct exact_reorder_row {
    uint32_t node;
    uint32_t role;
    uint32_t parent_list;
    uint32_t row_node;
    uint32_t flags;
    uint32_t index;
    uint32_t id_len;
    float row_y;
    float row_height;
};

// Selection record passed across the Apple C ABI before session construction.
struct links_registry {
    bool open_at_creation;
    bool accessible;
    bool requests;
    bool account_requests;
    bool lists;
    bool list_seek;
    bool router;
    bool transport;
#if !EXACT_ANDROID
    struct border_grid_option border_grid;
#endif
#if EXACT_APPLE
    void (*settings)(struct core_engine_core_engine *);
#endif
#if !EXACT_ANDROID
    // Opt-in row-pair matcher callback populated only by list registration (`LLP 1251.000`,
    // P9).
    struct row_pair_config_option row_pairs;
#endif
};

struct mac_calls_wake {
    void *context;
    void (*notify)(void *, bool);
    void (*release)(void *);
};

struct runtime {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    /* external exact_js_ibex::capsec_carriers::HttpCalls */ void *http;
#endif
#if APPLE_SESSION_IBEX_CARRIER
    /* external exact_js_ibex::carrier::IbexAppCarrier */ void *ibex;
#endif
#if !APPLE_SESSION_IBEX_CARRIER
    char unused;
#endif
};

struct upload {
    int32_t (*open)(const uint8_t *, size_t);
    void *(*start)(const uint8_t *, size_t, int32_t, uint64_t, uint64_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t));
};

struct upload_option {
    bool some;
    struct upload value;
};

struct download {
    // Where the app keeps `app:/data/`.
    struct slice folder;
    // As the sender's own, for a transfer that may last while bytes move.
    void *(*start)(const uint8_t *, size_t, const uint8_t *, size_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t));
};

struct download_option {
    bool some;
    struct download value;
};

struct sender_data_capability {
    /* external exact_js_ibex::capsec_carriers::HttpCalls */ void *owner;
    void *(*start)(const uint8_t *, size_t, const uint8_t *, size_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t));
    void (*control)(void *, bool);
#if EXACT_APP_UPLOAD
    struct upload_option upload;
#endif
#if EXACT_APP_DOWNLOAD
    struct download_option download;
#endif
};

struct completion {
#if APPLE_SESSION_DATA_ACTOR
    /* external exact_js_ibex::actor::ActorOperation */ void *actor;
#endif
    uint64_t ticket;
    uint64_t id;
    struct u8_list_api_call_failure_result_option result;
};

enum mac_calls_request_kind : uint8_t {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    MAC_CALLS_REQUEST_CONFIGURE,
#endif
#if APPLE_SESSION_DATA_ACTOR && EXACT_APP_HTTP
    MAC_CALLS_REQUEST_FETCHED,
#endif
#if APPLE_SESSION_DATA_ACTOR
    MAC_CALLS_REQUEST_RESET,
    MAC_CALLS_REQUEST_CLOSE,
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    MAC_CALLS_REQUEST_COMPLETE,
#endif
    MAC_CALLS_REQUEST_CALLS,
};
struct mac_calls_request {
    enum mac_calls_request_kind kind;
    union {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
        struct sender_data_capability configure;
#endif
#if APPLE_SESSION_DATA_ACTOR && EXACT_APP_HTTP
        struct {
            /* external exact_js_ibex::actor::http::FetchReply */ void *first;
            struct lease second;
            struct data_capability third;
        } fetched;
#endif
#if APPLE_SESSION_DATA_ACTOR
        struct scope reset;
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
        struct completion complete;
#endif
        struct {
#if EXACT_SOUNDS
            struct api_call_data_capability_list first;
#else
            struct api_call_drawing_capability_list first;
#endif
#if APPLE_SESSION_DATA_ACTOR
            struct lease second;
#endif
        } calls;
    };
};

// The sources that share the actor, as the build recorded them: one name a line.
struct actor_sources {
    struct slice value;
};

// Retain only the epoch of outgoing actor calls. A reply can already be in the receiver when the
// host resets navigation or another reply triggers a reset.
struct actor_issued {
    struct actor_sources sources;
    struct u64_u64_slice_pair_map epochs;
};

struct worker {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    /* external exact_js_ibex::capsec_carriers::HttpCalls */ void *http;
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_UPLOAD
    struct upload_option upload;
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_DOWNLOAD
    struct download_option download;
#endif
    /* std std::sync::mpsc::Sender */ void *requests;
    /* std std::sync::mpsc::Receiver */ void *replies;
#if APPLE_SESSION_DATA_ACTOR
    struct actor_issued issued;
    struct scope scope;
#endif
    size_t waiting;
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    /* std std::sync::mpsc::Receiver */ void *nested;
#endif
};

// The declared sources of a session in one realm. No VM is allocated until the first call.
struct actor {
    struct actor_sources sources;
    struct scope scope;
    /* external exact_js_ibex::actor::IbexActorRuntime */ void *vm;
    struct u8_x32 digest;
#if EXACT_APP_HTTP
    /* std std::sync::mpsc::Sender */ void *http;
#endif
    /* external exact_js_ibex::actor::ActorTicket */ void *calls;
};

struct jobs {
#if APPLE_SESSION_DATA_ACTOR
    struct actor actor;
#endif
    /* external exact_js_ibex::carrier::local::LocalCall */ void *live;
    /* std std::sync::mpsc::Sender */ void *dispatch;
};

enum label_text_kind : uint8_t {
    LABEL_TEXT_INLINE,
    LABEL_TEXT_HEAP,
};
struct label_text {
    enum label_text_kind kind;
    union {
        struct {
            uint8_t len;
            struct u8_x22 bytes;
        } inline_;
        struct slice heap;
    };
};

struct entry {
    struct label_text text;
    struct axis_offer width;
    struct scene_metrics answer;
    uint16_t paragraph;
};

struct paragraph_slot {
    struct paragraph value;
    uint16_t refs;
};

struct way {
    uint16_t tag;
    uint16_t slot;
};

struct way_x8 {
    struct way at[8];
};

struct way_x8_x128 {
    struct way_x8 at[128];
};

struct entry_list {
    struct entry *at;
    uint32_t count, room;
};

struct paragraph_slot_list {
    struct paragraph_slot *at;
    uint32_t count, room;
};

struct cache {
    struct way_x8_x128 buckets;
    struct u8_x128 lens;
    struct entry_list slots;
    struct paragraph_slot_list paragraphs;
};

struct mac_text_labels {
    struct styled_platform *platform;
    struct cache *cache;
};

// The host's object and the call that gives it back.
struct range_host {
    void *host;
    bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *);
    void (*release)(void *);
};

struct settings_preferences {
    struct slice bundle;
};

struct probe {
    struct settings_preferences first;
    struct slice second;
};

struct snapshot_held {
    struct snapshot_snapshot scene;
    struct pixel_grid grid;
    struct u32_list stack;
    struct u32_list order;
    bool order_ready;
    struct u32_list all;
    bool all_ready;
    struct u32_set modal_nodes;
    struct scene_entry_list entries;
    struct slice name;
    struct slice error;
};

struct exact_pixel_rect {
    double x;
    double y;
    double width;
    double height;
};

// `at` is in milliseconds of device uptime. A change that leaves a value alone holds NaN. `text`
// is the file to play, or the reason a hit was dropped.
struct sound_record {
    uint64_t id;
    double at;
    double gain;
    double rate;
    double pan;
    double ramp;
    const uint8_t *text;
    size_t text_len;
    // 0 plays, 1 changes, 2 ends, 3 reports a dropped hit and 4 plays a loop.
    uint32_t kind;
};

struct platform_styled_measure {
    void (*value)(const struct measure_run *, size_t, const struct measure_paragraph *, const uint8_t *, size_t, float, struct scene_metrics *);
};

struct tier2_host_state {
    /* external exact_text_coretext::shaper::CoreTextShaper */ void *shaper;
    uint64_t env_revision;
};

struct url_session_task {
    void *first;
    void (*second)(void *, bool);
};

struct hop {
    const void *out;
    /* external exact_js_ibex::upload::Progress */ void *progress;
};

// C-ABI mirror of settled outlet-local split column geometry (`LLP 1212.003` D1, `LLP 1245.000`
// S1).
struct column_rect_c {
    uint32_t column;
    uint32_t x_px;
    uint32_t width_px;
    bool visible;
};

struct reserved_regions {
    const struct reserved_region *rows;
    size_t count;
};

struct app_handle {
    struct u8_list plan_bytes;
};

struct launch_app_handle {
    struct window_product *product;
#if EXACT_HOST_APPKIT
    struct slice_option window_name;
#endif
};

struct exact_window_candidate {
    uint64_t id;
    const char *opening;
};

struct settings_preferences_option {
    bool some;
    struct settings_preferences value;
};

struct launch_app_handle_option {
    bool some;
    struct launch_app_handle value;
};

struct notice_list {
    struct notice *at;
    uint32_t count, room;
};

struct u64_app_modules_live_data_capability_map_entry {
    uint64_t key;
    struct app_modules_live_data_capability value;
};

struct u64_app_modules_live_drawing_capability_map_entry {
    uint64_t key;
    struct app_modules_live_drawing_capability value;
};

#include "support.h"

// ---- apple/src/../canvas/session.rs ------------------------------------------------------------

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
bool exact_canvas_install_field_policy(void *raw);
bool exact_canvas_install_field_submit(void *raw);
bool exact_canvas_install_key_receiver(void *raw);
bool exact_canvas_install_hover_receiver(void *raw);
bool exact_canvas_install_gesture_receiver(void *raw);
#endif
// ---- apple/src/../inset_readers.rs -------------------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC
bool inset_readers_grouped_section_top(struct slice value);
struct inset_readers inset_readers(const struct plan *plan);
bool inset_readers_reads_local_safe_area(struct slice text);
bool inset_readers_reads_window_safe_area(struct slice text);
bool inset_readers_style_reads(const struct plan *plan, bool (*reads)(void *context, uint16_t, struct plan_code, struct slice), void *context);
#endif
// ---- apple/src/accessibility.rs ----------------------------------------------------------------

#if !EXACT_CORE_PRODUCT
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_accessibility_walk(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_accessibility_receipts(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_accessibility_row_pairs(void *raw);
#endif
// ---- apple/src/activities.rs -------------------------------------------------------------------

#if EXACT_ACTIVITIES
// `json` holds the fields of `exactActivities()`. Answers 1 when the session has something to
// take, 0 when nothing it reads changed or it is not open yet, and -1 with the session's error
// when it refuses.
//
// # Safety
// The caller exclusively owns this live session for the turn. `json` is readable for `len`.
int32_t exact_session_activities(void *raw, const uint8_t *json, size_t len);
#endif
// ---- apple/src/app_modules.rs ------------------------------------------------------------------

#if APPLE_SESSION_APP_MODULES
void app_modules_live_data_capability_drop(struct app_modules_live_data_capability *self);
#endif
struct app_modules_pending_data_capability app_modules_pending_data_capability_default(void);
#if APPLE_SESSION_APP_MODULES
bool app_modules_wire(const struct plan *plan, const struct modules_row *row, struct u8_list args, struct u8_list_js_value_shape_pair *out, struct slice *error);
bool app_modules_decode_value(const struct js_value_shape *shape, struct u8_list body, struct u8_list *out, struct api_call_failure_kind_slice_pair *error);
// Only the integer check carries a public message. Provider errors carry at most a category.
bool app_modules_provider_reply(bool success, struct u8_list body, struct u8_list *out, struct api_call_failure *error);
bool app_modules_live(struct core_engine_core_engine *engine, const struct data_capability *cap, const struct app_modules_completion *_finish);
// # Safety
// The callbacks copy borrowed bytes synchronously and must not reenter the session.
void notice_send(struct notice self, void *owner, void (*receive)(void *, uint64_t, uint64_t, uint64_t, uint64_t, bool, uint32_t, uint32_t, const uint8_t *, size_t, const uint8_t *, size_t), void (*cancel)(void *, uint64_t));
struct notice_list app_modules_pending_data_capability_collect(struct app_modules_pending_data_capability *self, struct core_engine_core_engine *engine, bool activated);
enum verdict app_modules_pending_data_capability_publish(struct app_modules_pending_data_capability *self, struct core_engine_core_engine *engine, uint64_t ticket, struct u8_list body);
enum verdict app_modules_pending_data_capability_complete(struct app_modules_pending_data_capability *self, struct core_engine_core_engine *engine, uint64_t ticket, struct u8_list_api_call_failure_result result);
// # Safety
// The pointer is a live, exclusive Core session. The callbacks copy borrowed
// bytes synchronously and must not reenter the session.
void exact_app_modules_take(void *raw, void *owner, bool activated, void (*receive)(void *, uint64_t, uint64_t, uint64_t, uint64_t, bool, uint32_t, uint32_t, const uint8_t *, size_t, const uint8_t *, size_t), void (*cancel)(void *, uint64_t));
// # Safety
// The pointer is an exclusively borrowed Core session.
bool exact_app_modules_live(void *raw, uint64_t ticket);
// Whether every Swift call has its answer. A subscription stays open, so it does not count.
//
// # Safety
// The pointer is an exclusively borrowed Core session.
bool exact_app_modules_settled(void *raw);
// The action whose input issued a live call, or null for a timer, a task or a reply. Only a
// development archive knows it.
//
// # Safety
// The caller exclusively owns this live session. The name stays readable until the next call.
const uint8_t *exact_app_modules_issuer(void *raw, uint64_t ticket, size_t *length);
#endif
#if APPLE_SESSION_APP_MODULES && !EXACT_HOST_APPKIT
// # Safety
// The caller exclusively owns this live session.
bool exact_app_modules_retire(void *raw, uint64_t ticket);
#endif
#if APPLE_SESSION_APP_MODULES
// # Safety
// The caller exclusively owns this live session. The sample bytes remain
// readable until return. The provider supplies a writable flag and does not reenter.
bool exact_app_modules_publish(void *raw, uint64_t ticket, const uint8_t *bytes, size_t length, bool *needs_take);
#endif
#if APPLE_SESSION_APP_MODULES && EXACT_AUDIO_LEVEL
// Gives every mounted element with this id.
//
// # Safety
// The pointer is an exclusively borrowed Core session, and `each` does not reenter it. The id
// remains readable until return.
void exact_app_modules_elements(void *raw, const uint8_t *id, size_t length, void *context, void (*each)(void *, uint32_t));
#endif
#if APPLE_SESSION_APP_MODULES
// # Safety
// The caller exclusively owns this live Core session. The byte range remains
// readable until return. Each ticket may be redeemed at most once.
bool exact_app_modules_reply(void *raw, uint64_t ticket, bool success, const uint8_t *bytes, size_t length);
#endif
// ---- apple/src/boot_bytes.rs -------------------------------------------------------------------

#if EXACT_MACOS
void boot_bytes_storage_drop(struct boot_bytes_storage *self);
#endif
struct boot_bytes boot_bytes_from_u8_list(struct u8_list bytes);
struct u8_list boot_bytes_deref(const struct boot_bytes *self);
// ---- apple/src/button_metrics.rs ---------------------------------------------------------------

#if EXACT_BUTTON_METRICS
void button_metrics_snapshot_drop(struct button_metrics_snapshot *self);
// # Safety
// context transfers once. Both callbacks must be safe on the receiving thread.
struct button_metrics_snapshot button_metrics_snapshot_take(uint64_t generation, void *context, void (*measure)(void *, uint32_t, uint32_t, const uint8_t *, size_t, int32_t, int32_t, int32_t, struct scene_metrics *), void (*symbol)(void *, const uint8_t *, size_t, struct scene_metrics *), void (*release)(void *));
enum verdict button_metrics_snapshot_install(struct button_metrics_snapshot self, struct core_engine_core_engine *engine);
// # Safety
// raw is an exclusive direct Core session. The context transfers as in Snapshot::take.
bool exact_session_button_metrics(void *raw, uint64_t generation, void *context, void (*measure)(void *, uint32_t, uint32_t, const uint8_t *, size_t, int32_t, int32_t, int32_t, struct scene_metrics *), void (*symbol)(void *, const uint8_t *, size_t, struct scene_metrics *), void (*release)(void *));
#endif
// ---- apple/src/captured_session.rs -------------------------------------------------------------

#if EXACT_NATIVE
bool captured_session_deliver_dialog_commands(struct dialog_command_list commands, void *context, void (*receive)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), struct slice *error);
#endif
bool captured_session_read(const uint8_t *bytes, size_t len, struct slice *out, struct slice *error);
// ---- apple/src/clock_place.rs ------------------------------------------------------------------

#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_WALL_CLOCK
void clock_place_apply(struct host_facts *facts, struct slice_slice_offset_triple arg1);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && (EXACT_WALL_CLOCK || EXACT_LOCALIZED)
// The display tag and the regional format, which names the hours and the week that a person chose
// where the region has others.
struct slice_slice_pair_option clock_place_locales(struct slice identifier, ptrdiff_t weekday);
// The first day of the week, 1 for Monday to 7 for Sunday, where a person chose another than the
// region of the device has. Otherwise 0. `weekday` is 1 for Sunday, as Core Foundation counts.
uint8_t clock_place_chosen_day(ptrdiff_t weekday, struct slice device);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE
struct slice_option cf_read(const void *owner, const void *(*get)(const void *));
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE && (EXACT_WALL_CLOCK || EXACT_LOCALIZED)
// The day that starts the person's week, 1 for Sunday to 7 for Saturday, or 0 without a calendar
// or in an app that does not read it.
ptrdiff_t cf_first_weekday(void);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE
enum : uint32_t { UTF8 = 134217984 };
struct slice_option cf_string(const void *text);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE && EXACT_LOCALIZED
struct slice_list cf_languages(void);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE
struct slice_slice_pair cf_device(void);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_LOCALIZED && EXACT_IOS
void hours_owned_drop(struct hours_owned *self);
struct hours_owned hours_current(void);
struct hours_owned hours_text(struct slice s);
struct hours_owned hours_locale(struct slice tag);
// The format tag of `region` with the hours of `device`, unless they are the region's own.
struct slice_option hours_forced(struct hours_owned device, struct slice region);
#endif
#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_HOST_APPKIT && EXACT_LOCALIZED
struct slice_slice_pair_option clock_place_locale_pair(struct slice language, struct slice format);
#endif
// ---- apple/src/core_product.rs -----------------------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_APPLE_WORLD || EXACT_CORE_DYNAMIC
extern const struct core_plan_links CORE_PRODUCT_LINKS;
#endif
// Keep per-app and stamped products on the same style metrics.
extern const enum metrics_column COLUMN;
#if EXACT_CORE_PRODUCT
struct window_product window_product_new(struct plan_input input);
#endif
#if (EXACT_CORE_PRODUCT && EXACT_EVENT_STREAMS) || (EXACT_CORE_PRODUCT && !EXACT_EVENT_STREAMS)
bool window_product_admitted(struct window_product *self, struct i32_option inset, bool (*inspect)(void *context, struct boot_admitted *out, struct slice *error), void *context, struct boot_admitted *out, struct slice *error);
#endif
#if EXACT_CORE_PRODUCT
bool window_product_window(struct window_product *self, uint64_t id, struct measurer *measure, struct api_viewport viewport, struct core_engine_core_engine *out, struct slice *error);
#endif
bool core_product_product(struct plan_input plan, uint64_t id, struct measurer *measure, struct api_viewport viewport, bool (*admit)(void *context, struct plan_input, struct core_plan_links, struct boot_admitted *out, struct slice *error), void *context, struct core_engine_core_engine *out, struct slice *error);
struct scene_metrics plain_measure(const struct plain *self, const struct text_measure_request *request);
bool core_product_decode(unsigned __int128 tables, struct u8_list bytes, bool check_seek, struct plan_input *out, struct slice *error);
#if EXACT_MAC_TABLE
// Check the reader installed with this binary before accepting a staged plan. The workspace test
// ID and column IDs cannot contain NUL.
//
// # Safety
// Both buffers must remain readable for the duration of the call.
bool exact_mac_table_matches(const uint8_t *bytes, size_t len, const uint8_t *identifiers, size_t count, bool activation, bool type_select);
#endif
extern const unsigned __int128 INSPECTION_TABLES;
bool core_product_engine_api_platform_mut(struct u8_list bytes, uint64_t id, struct api_platform *measure, struct api_viewport viewport, bool check_seek, struct core_engine_core_engine *out, struct slice *error);
bool core_product_engine_styled_platform_mut(struct u8_list bytes, uint64_t id, struct styled_platform *measure, struct api_viewport viewport, bool check_seek, struct core_engine_core_engine *out, struct slice *error);
#define PAGE_LINKED true
#if EXACT_WALL_CLOCK
bool core_product_wall_clock(struct host_facts *facts, struct f64_f64_pair *out, struct slice *error);
#endif
#if EXACT_APPLE && (EXACT_CORE_DYNAMIC || EXACT_BUNDLE_VERSION)
struct delivery_facts core_product_bundle_delivery(void);
void core_product_set_bundle_version(struct delivery_facts *delivery, const void *info);
#endif
#if EXACT_WALL_CLOCK && !EXACT_APPLE_CANVAS
// # Safety
// The caller exclusively owns this live standalone session for the turn.
bool exact_session_refresh_wall_clock(void *raw);
#endif
// ---- apple/src/display.rs ----------------------------------------------------------------------

#if EXACT_IOS
// `UITraitCollection.current.displayScale`. UIKit answers on any thread, and before the app has a
// window. The call is made from here because each kind of product passes its session different
// links, and some pass none.
float display_scale(void);
#endif
// ---- apple/src/drive.rs ------------------------------------------------------------------------

bool session_state_core_engine_core_engine_drive(struct session_state_core_engine_core_engine *self, const struct json *step, struct json *out, struct slice *error);
// ---- apple/src/gestures.rs ---------------------------------------------------------------------

#if APPLE_SESSION_GESTURES
// Scroll arbitration bitmask returned to UIKit's `UIGestureRecognizerDelegate`.
enum : uint32_t { SCROLL_ALLOW_SIMULTANEOUS = 1 };
// Bit indicating the recognizer should require the ancestor `UIScrollView`'s pan to fail.
enum : uint32_t { SCROLL_REQUIRE_FAILURE = 2 };
// Bit indicating the recognizer should block ancestor scroll interception.
enum : uint32_t { SCROLL_BLOCK_INTERCEPT = 4 };
// State code returned to `ExactGestureBridge` (`UIGestureRecognizer.state`).
enum : uint32_t { BRIDGE_STATE_POSSIBLE = 0 };
// Recognizer entered `Began`.
enum : uint32_t { BRIDGE_STATE_BEGAN = 1 };
// Recognizer emitted `Changed`.
enum : uint32_t { BRIDGE_STATE_CHANGED = 2 };
// Recognizer terminated cleanly (`Ended`).
enum : uint32_t { BRIDGE_STATE_ENDED = 3 };
// Set beside a state code when the drag takes the press under it.
enum : uint32_t { BRIDGE_TAKES_PRESS = 8 };
// Creates an empty session-scoped gesture bridge configured with iOS feel defaults.
struct apple_gesture_session apple_gesture_session_new(void);
// Seeds or updates a node's observed property value in this session's `Engine`.
bool apple_gesture_session_observe(struct apple_gesture_session *self, uint64_t node, enum property_property property, struct motion_property_value value, double time_s);
// Advances the session's `Engine` to `now_s` and samples `[tx, ty, scale, rotate_deg, opacity,
// height]` (`height` is `NaN` unless `node` runs a `Property::Height` program), returning `true`
// while active.
struct f64_x6_bool_pair apple_gesture_session_sample_transform(struct apple_gesture_session *self, uint64_t node, double now_s);
// Queries native `UIGestureRecognizerDelegate` scroll arbitration bitmask for `(gesture_id,
// scroller_axes)`.
uint32_t apple_gesture_session_scroll_arbitration(const struct apple_gesture_session *self, struct gesture_id gesture_id, enum scroll_axes scroller_axes);
// Steps one UIKit touch sample through `GestureRuntime` and returns the highest lifecycle state
// code.
bool apple_gesture_session_step_pointer(struct apple_gesture_session *self, struct pointer_sample sample, struct u64_list hit_chain, uint32_t *out, struct slice *error);
// Advances active recognizer deadlines to `now_s`.
bool apple_gesture_session_advance(struct apple_gesture_session *self, double now_s, uint32_t *out, struct slice *error);
// Detaches all gesture programs on `node`.
void apple_gesture_session_detach_node(struct apple_gesture_session *self, uint64_t node);
// Observes an authored style update (`LLP 1215.003` D4). Returns `true` when a display-link
// animation to it should wake. A held property goes there when the gesture lets go.
bool apple_gesture_session_observe_authored(struct apple_gesture_session *self, uint64_t node, enum property_property property, struct motion_property_value value, double now_s);
// Drains queued committed gesture actions once (`LLP 1215.003` D3).
struct gesture_commit_list apple_gesture_session_take_commits(struct apple_gesture_session *self);
uint32_t apple_gesture_session_record_events(struct apple_gesture_session *self, struct gesture_program_event_list evs);
// Allocates a new session-owned `AppleGestureSession`.
void *exact_gesture_session_create(void);
// Frees a handle returned by `exact_gesture_session_create`.
//
// # Safety
// `raw` must be null or an unfreed handle returned by `exact_gesture_session_create`.
void exact_gesture_session_free(void *raw);
// Apply the system motion preference to this gesture session.
//
// # Safety
// `raw` must be a live handle.
void exact_gesture_set_still(void *raw, bool still);
// Registers a gesture declaration, returning a zero primary id on failure.
//
// # Safety
// `raw` must be a live handle and `dsl_ptr` valid for `dsl_len` bytes.
struct gesture_registration exact_gesture_register_dsl(void *raw, uint64_t node, const uint8_t *dsl_ptr, size_t dsl_len);
// Queries the `ScrollDecision` bitmask for `(gesture_id, scroller_axes)`
// (`0=None,1=H,2=V,3=Both`).
//
// # Safety
// `raw` must be a live handle.
uint32_t exact_gesture_scroll_arbitration(void *raw, uint32_t gesture_id, uint32_t scroller_axes);
// Whether every press on `node` has failed, so that a scroll view need not wait for it.
//
// # Safety
// `raw` must be a live handle.
bool exact_gesture_node_failed(void *raw, uint64_t node);
struct pointer_phase_u64_list_pair_option gestures_pointer_input(uint32_t phase, const uint64_t *hit, size_t len);
// Steps one pointer sample; returns `BRIDGE_STATE_*` (`0..=4`), with `BRIDGE_TAKES_PRESS` when
// the drag takes the press.
//
// # Safety
// `raw` must be a live handle; if `hit_len > 0`, `hit_ptr` must be valid for `hit_len` `u64`s.
uint32_t exact_gesture_step_pointer(void *raw, uint32_t pointer_id, uint32_t phase, double x, double y, double time_s, double edge_leading, double edge_trailing, const uint64_t *hit_ptr, size_t hit_len);
// Advances deadlines to `now_s`; returns `BRIDGE_STATE_*`.
//
// # Safety
// `raw` must be a live handle.
uint32_t exact_gesture_advance(void *raw, double now_s);
// Returns the next deadline in seconds, or `-1.0` when idle.
//
// # Safety
// `raw` must be a live handle.
double exact_gesture_next_deadline(void *raw);
// Gives the layout width of `node` before a contact begins on it.
//
// # Safety
// `raw` must be a live handle.
void exact_gesture_measure(void *raw, uint64_t node, double width);
// Detaches all gestures on `node`.
//
// # Safety
// `raw` must be a live handle.
void exact_gesture_detach_node(void *raw, uint64_t node);
// Advances the session's motion engine to `now_s` and writes `[tx, ty, scale, rotate_deg,
// opacity, height]` into `out6`; returns `true` while a hold or spring is still active
// (`CADisplayLink` needed).
//
// # Safety
// `raw` must be a live handle and `out6` valid for 6 `f64`s.
bool exact_gesture_sample_transform(void *raw, uint64_t node, double now_s, double *out6);
// Writes up to `cap` kinds (`0=Selection,1=Light,2=Medium,3=Commit`) and leaves the rest queued.
//
// # Safety
// `raw` must be a live handle and `out_kinds` valid for `cap` `u32`s when `cap > 0`.
size_t exact_gesture_take_haptics(void *raw, uint32_t *out_kinds, size_t cap);
bool gestures_with_commit_payload(const struct gesture_commit_kind *kind, void (*emit)(void *context, struct u8_list), void *context);
// Drains all queued gesture commits via UTF-8 callback (`LLP 1215.003` D3, `LLP 1215.004` D6).
//
// # Safety
// `raw` must be a live handle; `ctx` is passed through untouched to `emit`.
size_t exact_gesture_take_commits(void *raw, void *ctx, void (*emit)(void *, uint64_t, uint32_t, const uint8_t *, size_t));
// Read rows through the snapshot's visitor and query the host once per list for live geometry.
// Returns whether the session still owns a touch.
//
// # Safety
// `raw` must be a live `AppleGestureSession` handle, `snapshot_raw` must match the snapshot
// implementation behind `visit`, and callbacks must remain valid for the duration of this call.
bool exact_gesture_reorder_sync_snapshot(void *raw, const void *snapshot_raw, void (*visit)(const void *, void *, void (*)(void *, const struct exact_reorder_row *, const uint8_t *, size_t)), double now_s, void *ctx, bool (*query_list)(void *, uint32_t, double *), void (*emit_handle)(void *, uint32_t, bool));
// Steps one root/window-space pointer sample through `ReorderSession`. Returns zero on a rejected
// down. Otherwise bit 0 = `claimed`, bit 1 = `is_active`, bit 2 = `is_dragging`.
//
// # Safety
// The handle and hit slice must be valid. The synchronous row query must not reenter.
uint32_t exact_gesture_reorder_step_pointer(void *raw, uint32_t pointer_id, uint32_t phase, double root_x, double root_y, double time_s, const uint64_t *hit_ptr, size_t hit_len, void *ctx, bool (*row)(void *, uint32_t, double *));
// Refresh geometry without revisiting the snapshot or installing handles. Input carries the grip
// node. A display tick uses u64::MAX outside the u32 node space.
//
// # Safety
// The session must be live. The synchronous query must not reenter it.
bool exact_gesture_reorder_refresh(void *raw, double now_s, uint64_t input_handle, void *ctx, bool (*query)(void *, uint32_t, double *));
// Rejects an active post-drop hold immediately (e.g., when native drop input was refused).
//
// # Safety
// `raw` must be a live handle.
void exact_gesture_reorder_reject_hold(void *raw, double now_s);
// Cancels any active reorder interaction cleanly.
//
// # Safety
// `raw` must be a live handle.
void exact_gesture_reorder_cancel(void *raw, double now_s);
// Queries the active edge auto-scroll velocity hint (`false` when no edge scroll is needed).
//
// # Safety
// `raw` must be a live handle; output pointers valid when non-null.
bool exact_gesture_reorder_autoscroll(void *raw, uint64_t *out_list_node, uint32_t *out_axis, double *out_vel);
// Samples the elevated lifted overlay visual state (`out_nodes[4] = [origin_row, origin_list,
// hidden_row_or_0, target_list]`, `out_vals[9] = [ox, oy, ow, oh, dx, dy, scale, elevation,
// opacity]`).
//
// # Safety
// `raw` must be a live handle; `out_nodes` valid for 4 `u64`s and `out_vals` valid for 9 `f64`s.
bool exact_gesture_reorder_lifted(void *raw, double now_s, uint64_t *out_nodes, double *out_vals);
// Emits additive vertical displacement `dy` for every active reorder sibling row via `emit`;
// returns `true` while any reorder animation or drag remains active.
//
// # Safety
// `raw` must be a live handle; `ctx` is passed through untouched to `emit`.
bool exact_gesture_reorder_sibling_offsets(void *raw, double now_s, void *ctx, void (*emit)(void *, uint64_t, double));
// Emits each selected row that moves with the held one: its number in the high half, which it
// keeps for the whole lift, and its mounted row or zero in the low half, with its distance from
// the top of the held row.
//
// # Safety
// `raw` must be a live handle; `ctx` is passed through untouched to `emit`.
void exact_gesture_reorder_companions(void *raw, void *ctx, void (*emit)(void *, uint64_t, double));
// Queries available atomic screen-reader actions for `handle_node`. Returns bitmask (`bit 0 =
// can_move_up`, `bit 1 = can_move_down`) and invokes `emit_target` for each eligible cross-list
// destination.
//
// # Safety
// `raw` must be a live handle; `ctx` is passed through untouched to `emit_target`.
uint32_t exact_gesture_reorder_available_actions(void *raw, uint64_t handle_node, void *ctx, void (*emit_target)(void *, uint64_t, const uint8_t *, size_t));
// Executes an atomic screen-reader reorder action (`0=MoveUp, 1=MoveDown, 2=MoveToList`).
//
// # Safety
// `raw` must be a live handle.
bool exact_gesture_reorder_step_action(void *raw, uint64_t handle_node, uint32_t kind, uint64_t target_list_node, double now_s);
// Feeds an authored style change into the gesture engine
// (`0=Translate,1=Scale,2=Rotate,3=Opacity,4=Height`).
//
// # Safety
// `raw` must be a live handle.
bool exact_gesture_observe_style(void *raw, uint64_t node, uint32_t prop_code, double x, double y, double now_s);
#endif
// ---- apple/src/ibex_carrier.rs -----------------------------------------------------------------

#if APPLE_SESSION_IBEX_CARRIER
// Execute one app call and return its `Reply`.
struct api_reply apple_ibex_carrier_call(struct apple_ibex_carrier *self, struct slice source, struct u8_list args_bytes);
// Execute one app call the engine issued for `target` (`IbexAppCarrier::reply`).
struct api_reply apple_ibex_carrier_reply(struct apple_ibex_carrier *self, struct slice_protocol_kind_pair_option target, struct slice source, struct u8_list args_bytes);
// # Safety
// `plan` is readable for `plan_len` and `ibc` is readable for `ibc_len`. Release once via
// `exact_ibex_carrier_free`.
void *exact_ibex_carrier_create(const uint8_t *plan, size_t plan_len, const uint8_t *ibc, size_t ibc_len);
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
struct local_event local_bridge_recv(struct local_bridge *self);
// Execute one bundled JS background handler with parked `local/*` async module calls (`LLP
// 1266.003`, `LLP 1172.008.003`).
//
// # Safety
// `raw` is a live exclusive `AppleIbexCarrier`; `bridge_raw` is a live
// `exact_ibex_local_bridge_create` handle; `source`, `args`, `out_ptr`, and
// `out_len` are valid for the call; `start_cb` copies borrowed bytes synchronously.
bool exact_ibex_carrier_call_local(void *raw, void *bridge_raw, const uint8_t *source, size_t source_len, const uint8_t *args, size_t args_len, void *swift_ctx, void (*start_cb)(void *, uint64_t, const uint8_t *, size_t, const uint8_t *, size_t), const uint8_t **out_ptr, size_t *out_len);
#endif
// ---- apple/src/identifiers.rs ------------------------------------------------------------------

void identifiers_publish(struct identifiers_cursor *state, struct u64_u64_pair_option (*query)(void *context, struct u64_u64_pair_option, void (*)(void *context, uint32_t, uint32_t, struct slice), void *), void *query_context, void (*emit)(void *context, uint32_t, uint32_t, struct slice_option), void *emit_context);
// # Safety
// The cursor is null or belongs to this exclusive UIKit session turn.
struct identifiers_cursor *identifiers_read(struct core_engine_core_engine *engine, struct identifiers_cursor *cursor, void *context, void (*receive)(void *, uint32_t, uint32_t, const uint8_t *, size_t));
// # Safety
// The cursor is null or was returned by the identifier reader and has not been freed.
void exact_identifier_cursor_free(struct identifiers_cursor *cursor);
// # Safety
// All pointers belong to the current exclusive UIKit session turn.
struct identifiers_cursor *exact_session_identifiers(void *raw, struct identifiers_cursor *cursor, void *context, void (*receive)(void *, uint32_t, uint32_t, const uint8_t *, size_t));
// ---- apple/src/image_sizes.rs ------------------------------------------------------------------

#if EXACT_CANVAS_IMAGES
// Decode host-reported natural image sizes from a C record array and UTF-8 arena (`P11`).
//
// # Safety
// `records` is readable for `n` items and `arena` is readable for `len` bytes when non-empty.
bool image_sizes_decode_image_sizes(const struct natural_image_size *records, size_t n, const uint8_t *arena, size_t len, struct image_size_list *out, struct slice *error);
#endif
// ---- apple/src/kept_secrets.rs -----------------------------------------------------------------

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_SECRETS
bool kept_secrets_read(const struct kept_secrets *self, struct slice name, struct slice_option *out, struct slice *error);
bool kept_secrets_write(const struct kept_secrets *self, struct slice name, struct slice_option_option seen, struct slice_option value, bool *out, struct slice *error);
#endif
// ---- apple/src/language.rs ---------------------------------------------------------------------

#if EXACT_TEXT_LANGUAGE || (EXACT_MACOS && !(EXACT_CORE_PRODUCT || EXACT_NO_SCENE_COLOURS))
// # Safety
// Snapshot and count are live. The tag is borrowed until the next apply. Null leaves the
// language to the system.
const uint8_t *exact_snapshot_text_language(const void *snapshot, uint32_t node, size_t *count);
// # Safety
// Revision and count are live. The rows of the texts whose language changed are borrowed until
// release.
const struct scene_text_language *exact_revision_text_languages(const void *revision, size_t *count);
#endif
// ---- apple/src/lib.rs --------------------------------------------------------------------------

// Runs the session's hook; a forgetting session then leaves the engine its newest record.
void turn_retention_settle(enum turn_retention self, struct loaded_loaded_core_engine_core_engine_callback *loaded, void (*hook)(struct loaded_loaded_core_engine_core_engine_callback *));
struct scene_metrics platform_measure_measure(const struct platform_measure *self, struct slice text, float size, float width);
// The location of a URL the system hands the app (LLP 1038 D8). The system hands an app only URLs
// in schemes it registers (`exact3`, its own `exact3-<slug>`, and those it declares), so every
// scheme but http and https names this app, and `location_of` reads what follows it with an
// authority as the first segment: `lab://links?from=sim` opens `/links?from=sim`. A web URL and a
// location without a scheme stay as they are.
struct slice apple_strip_app_scheme(struct slice original);
// Validate a host monotonic clock reading before mutating session state (P13).
bool apple_validate_live_clock_sample(double sample, double *out, struct slice *error);
bool session_state_core_engine_core_engine_prepare(struct core_engine_core_engine engine, bool open, struct session_state_core_engine_core_engine *out, struct slice *error);
struct session_state_core_engine_core_engine session_state_core_engine_core_engine_new(struct loaded_loaded_core_engine_core_engine_callback_option engine, struct slice error, struct i64_option clock_origin);
bool session_state_core_engine_core_engine_prepare_with_url(struct core_engine_core_engine engine, struct slice_option open_url, struct session_state_core_engine_core_engine *out, struct slice *error);
struct session_state_core_engine_core_engine session_state_core_engine_core_engine_failed(struct slice error);
#if APPLE_SESSION_TIER2_TEXT && EXACT_CORE_PRODUCT && EXACT_TIER2_TEXT
// Borrow the loaded engine without mutating it.
struct loaded_loaded_core_engine_core_engine_callback *session_state_core_engine_core_engine_engine_ref(struct session_state_core_engine_core_engine *self);
#endif
// A platform adapter lends its reply bytes until the next session output.
struct u8_list session_state_core_engine_core_engine_output(struct session_state_core_engine_core_engine *self, struct slice value);
struct window_io *session_state_core_engine_core_engine_window_io(struct session_state_core_engine_core_engine *self);
// Apple schedules timers against uptime, which counts from the device's start. The session's
// clock counts from the launch, as `performanceNow()` does on every host: from the session's
// creation where that was recorded, or else from the first clock lent.
bool session_state_core_engine_core_engine_resolve_uptime_anchor(struct session_state_core_engine_core_engine *self, double (*sample)(void *context), void *context, double engine_now, double *out, struct slice *error);
void session_state_core_engine_core_engine_commit_uptime_anchor(struct session_state_core_engine_core_engine *self, double base);
double session_state_core_engine_core_engine_uptime_at_zero(struct session_state_core_engine_core_engine *self);
// Borrow the session engine exclusively for one platform turn.
bool session_state_core_engine_core_engine_engine(struct session_state_core_engine_core_engine *self, struct loaded_loaded_core_engine_core_engine_callback **out, struct slice *error);
#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
bool session_state_core_engine_core_engine_ordinary_calls(struct session_state_core_engine_core_engine *self, struct api_call_data_capability_list *out, struct slice *error);
#endif
bool session_state_core_engine_core_engine_resize(struct session_state_core_engine_core_engine *self, float width, float height, float font, struct slice *error);
bool session_state_core_engine_core_engine_open(struct session_state_core_engine_core_engine *self, struct slice original);
bool session_state_core_engine_core_engine_run_recorded(struct session_state_core_engine_core_engine *self, enum verdict (*run)(void *context, struct loaded_loaded_core_engine_core_engine_callback *), void *context, struct verdict_bool_pair *out, struct slice *error);
void session_state_core_engine_core_engine_settler(struct session_state_core_engine_core_engine *self, struct loaded_loaded_core_engine_core_engine_callback *arg1);
bool session_state_core_engine_core_engine_record(struct session_state_core_engine_core_engine *self, struct unit_slice_result result);
bool session_state_core_engine_core_engine_acknowledge_revision(struct session_state_core_engine_core_engine *self, struct acknowledgement ack);
struct scene_revision_option session_state_core_engine_core_engine_take(struct session_state_core_engine_core_engine *self);
bool session_state_core_engine_core_engine_post(struct session_state_core_engine_core_engine *self, struct api_event event);
// # Safety
// The plan is readable for len bytes. The callback borrows its inputs and stays live until free.
// Transfer the selection from exact_links_create exactly once.
void *apple_create(struct u8_ref_size_pair arg0, uint64_t id, float width, float height, float font, void (*measure)(const uint8_t *, size_t, float, float, struct scene_metrics *), void *links);
bool apple_core_engine(struct u8_list bytes, uint64_t id, struct api_platform *measure, struct api_viewport viewport, struct core_engine_core_engine *out, struct slice *error);
#if EXACT_SOUNDS && !EXACT_CORE_PRODUCT
bool session_state_core_engine_core_engine_boot_selected(bool inputs, struct u8_list bytes, uint64_t id, struct api_viewport viewport, struct api_platform *measure, struct links_registry links, struct session_state_core_engine_core_engine *out, struct slice *error);
#endif
#if !EXACT_SOUNDS
bool session_state_core_drawing_boot_selected(bool inputs, struct u8_list bytes, uint64_t id, struct api_viewport viewport, struct api_platform *measure, struct links_registry links, struct session_state_core_drawing *out, struct slice *error);
#endif
// # Safety
// The plan is readable for len bytes. The callback borrows its inputs and stays live until free.
// Transfer the selection from exact_links_create exactly once.
void *apple_create_styled(struct u8_ref_size_pair arg0, uint64_t id, float width, float height, float font, void (*measure)(const struct measure_run *, size_t, const struct measure_paragraph *, const uint8_t *, size_t, float, struct scene_metrics *), void *links);
#if EXACT_SOUNDS && !EXACT_CORE_PRODUCT
bool session_state_core_engine_core_engine_boot_styled_selected(bool inputs, struct u8_list bytes, uint64_t id, struct api_viewport viewport, struct styled_platform *measure, struct links_registry links, struct session_state_core_engine_core_engine *out, struct slice *error);
#endif
#if !EXACT_SOUNDS
bool session_state_core_drawing_boot_styled_selected(bool inputs, struct u8_list bytes, uint64_t id, struct api_viewport viewport, struct styled_platform *measure, struct links_registry links, struct session_state_core_drawing *out, struct slice *error);
#endif
bool apple_read(const uint8_t *bytes, size_t len, struct slice *out, struct slice *error);
// # Safety
// Session and target are live. This queues only, without running a handler.
bool exact_session_press(void *raw, const struct scene_target *target);
// # Safety
// Session and target are live; text is readable for len. This posts without running a handler.
bool exact_session_text(void *raw, const struct scene_target *target, const uint8_t *bytes, size_t len);
// # Safety
// The session is live and exclusive for this call.
bool exact_session_take_delivery_check(struct session_state_core_engine_core_engine *raw);
// # Safety
// The session is live and exclusive for this call.
bool exact_session_delivery_checked(struct session_state_core_engine_core_engine *raw, uint8_t status, uint64_t seq, bool staged);
#if APPLE_SESSION_CLIPBOARD_WRITER && !EXACT_APPLE_CANVAS
// # Safety
// The session is live and exclusive. Text belongs to the call; the receiver
// must copy it before returning and must not reenter the session.
void exact_session_take_clipboard(struct session_state_core_engine_core_engine *raw, void *context, void (*emit)(void *, const uint8_t *, size_t));
#endif
#if EXACT_WAKELOCK && !EXACT_APPLE_CANVAS
struct wake_record wake_record_read(struct core_engine_core_engine *engine);
// # Safety
// The session is live and `out` is writable. Returns false, leaving `out` as it was,
// where the session has no engine.
bool exact_session_wakelock(struct session_state_core_engine_core_engine *raw, struct wake_record *out);
#endif
#if EXACT_ORIENTATIONLOCK && !EXACT_APPLE_CANVAS
// # Safety
// The session is live and exclusive and `out` is writable. An invalid sample
// or an unopened session leaves the caller's record unchanged.
bool exact_session_orientationlock(struct session_state_core_engine_core_engine *raw, struct orientation_sample sample, struct orientation *out);
#endif
// # Safety
// The session is live and exclusive. The callback may write to its supplied
// context and must not reenter the session.
void exact_session_take_haptics(struct session_state_core_engine_core_engine *raw, void *context, void (*emit)(void *, uint8_t));
// # Safety
// The session is live and exclusive.
//  The URL is readable for `len` bytes.
bool exact_session_open(void *raw, const uint8_t *url, size_t len);
// # Safety
// The session is live and exclusive.
//  Call only after a completed platform pop.
bool exact_session_back(void *raw);
#if EXACT_NATIVE || EXACT_IOS
// # Safety
// The session is live and exclusive.
bool exact_session_traverse(void *raw, struct acknowledgement shown, uint32_t outlet, uint64_t source, uint64_t destination);
#endif
// # Safety
// The session is live and exclusive.
//  Call once for the entire dismissed stack starting at `modal_root_visit` (LLP 1212.000 D3).
bool exact_session_dismiss_modal(void *raw, uint64_t modal_root_visit, uint32_t count);
// # Safety
// The session is live and exclusive.
//  The posted turn is separate from the control's action.
bool exact_session_run(void *raw);
// # Safety
// The session is live and exclusive.
//  Call before the first development drive.
void exact_session_keep_turns(void *raw);
// # Safety
// The session is live and exclusive.
//  The acknowledgement is readable.
bool exact_session_acknowledge(void *raw, const struct acknowledgement *ack);
// # Safety
// The session is live and exclusive.
//  The acknowledgement is readable.
bool exact_session_refuse(void *raw, const struct acknowledgement *ack);
// # Safety
// The session is live and exclusive. The output length is writable.
//  The refusal is borrowed until the next output.
const uint8_t *exact_session_error(void *raw, size_t *count);
// # Safety
// Session is live and exclusive.
bool exact_session_resize(void *raw, float width, float height, float font);
// # Safety
// Session is live and exclusive. Release each nonnull revision once.
void *apple_exact_session_take(void *raw);
// # Safety
// Session is null or an unfreed pointer from create.
void exact_session_free(void *raw);
// # Safety
// A nonempty plan is readable for `len` bytes. The callback stays callable on the
// session thread until free. Transfer the archive's registry exactly once.
// Core products pass null to open the root immediately.
void *exact_session_create(const uint8_t *bytes, size_t len, uint64_t id, float width, float height, float font, void (*measure)(const uint8_t *, size_t, float, float, struct scene_metrics *), void *links);
// Only the immutable bundle can lend bytes past the constructor call. A delivered plan or a
// temporary copy still needs its own storage.
struct u8_list_option apple_bundled_plan(struct u8_list bytes);
#if EXACT_HOST_APPKIT
// # Safety
// The caller owns the live AppKit session exclusively for this turn.
int32_t exact_mac_text_scale(void *raw, float scale);
// # Safety
// The caller owns the live AppKit session exclusively for this turn.
int32_t exact_mac_window_page(void *raw, bool focused, bool hidden, bool kept, uint16_t restores);
#endif
#if !EXACT_ANDROID
// Default Apple list row-pair matcher callback (`LLP 1251.000`).
struct row_pair_config apple_default_row_pairs(void);
#endif
// Whether `plan` declares any `List` node (`LLP 1251.000`).
bool apple_plan_has_list(const struct plan *plan);
#if EXACT_CANVAS_IMAGES
// Report host-decoded natural image sizes to a CoreEngine session (used by Core products with
// `exact_canvas_images` and `CORE_IMAGE_SHIMS`).
//
// # Safety
// Session, records, and arena follow the `exact_images_sizes` contract.
bool exact_session_image_sizes(void *raw, const struct natural_image_size *records, size_t n, const uint8_t *arena, size_t len);
#endif
bool session_state_core_engine_core_engine_run(struct session_state_core_engine_core_engine *self);
#if EXACT_APPLE_CANVAS
bool session_state_core_drawing_run(struct session_state_core_drawing *self);
#endif
// ---- apple/src/links.rs ------------------------------------------------------------------------

#if !EXACT_CORE_PRODUCT
struct links_registry links_registry_core(void);
void *links_registry_into_raw(struct links_registry self);
// # Safety
// The pointer owns a live registry and transfers once (or is null for defaults).
struct links_registry links_registry_take(void *raw);
#endif
#if !EXACT_CORE_PRODUCT && !EXACT_ANDROID
// Apply selected links before the first open. Image companions handle row pairing themselves and
// still need the display grid and settings.
void links_registry_configure(const struct links_registry *self, struct core_engine_core_engine *engine);
#endif
#if !EXACT_CORE_PRODUCT
void links_registry_select_lists(struct links_registry *self);
#endif
#if !EXACT_CORE_PRODUCT && !(EXACT_CORE_PRODUCT || EXACT_ANDROID)
// # Safety
// The caller owns the ordinary registry exclusively until session creation.
void exact_links_border_grid(void *raw, float scale);
#endif
#if !EXACT_CORE_PRODUCT
// # Safety
// Transfer the returned link selection once to exact_session_create.
void *exact_links_create(void);
// # Safety
// Transfer the returned registry once to the session constructor and open its URL.
void *exact_links_create_deferred(void);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_router(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_settings(void *raw);
// # Safety
// Selection belongs to the fixed archive and is live and exclusive.
void exact_links_lists(void *raw);
// # Safety
// Selection belongs to the fixed archive and is live and exclusive.
void exact_links_list_seek(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_canvas(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_format(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_geometry(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_surface(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_keyframes(void *raw);
// # Safety
// Selection is live and exclusive, before transfer to create.
void exact_links_components(void *raw);
#endif
// ---- apple/src/mac_calls.rs --------------------------------------------------------------------

#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
void mac_calls_wake_post(const struct mac_calls_wake *self, bool refused);
void mac_calls_wake_drop(struct mac_calls_wake *self);
struct runtime runtime_open(struct u8_list plan, struct u8_list bytecode, struct slice library);
struct api_reply runtime_unavailable(struct slice message);
#endif
#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && APPLE_SESSION_DATA_ACTOR
bool worker_start(struct boot_bytes plan, struct u8_list bytecode, struct slice library, struct mac_calls_wake wake, struct actor_sources sources, struct worker *out, struct slice *error);
#endif
#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && !APPLE_SESSION_DATA_ACTOR
bool worker_start(struct boot_bytes plan, struct u8_list bytecode, struct slice library, struct mac_calls_wake wake, struct worker *out, struct slice *error);
#endif
#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && EXACT_SOUNDS
bool worker_exchange(struct worker *self, bool (*next)(void *context, struct worker *, struct data_capability_api_reply_pair_list, struct api_call_data_capability_list *out, struct slice *error), void *context, struct slice *error);
#endif
#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && !EXACT_SOUNDS
bool worker_exchange(struct worker *self, bool (*next)(void *context, struct worker *, struct drawing_capability_api_reply_pair_list, struct api_call_drawing_capability_list *out, struct slice *error), void *context, struct slice *error);
#endif
#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
bool worker_pump(struct worker *self, struct session_state_core_engine_core_engine *session, struct slice *error);
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
// Report nested imports ready for Swift without redeeming any engine replies.
//
// # Safety
// Non-null pointers belong to the same live window, exclusively borrowed on main.
bool exact_mac_calls_transfer(void *raw, void *session);
#endif
#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
// # Safety
// The plan and optional bytecode buffers are readable for their lengths. library is null
// or a UTF-8 C string, copied before returning. The callback box is transferred
// even on failure. Both callbacks must be callable on the worker until release.
void *exact_mac_calls_start(const uint8_t *plan, size_t plan_len, const uint8_t *input, size_t input_len, const char *library, void *context, void (*notify)(void *, bool), void (*release)(void *));
// # Safety
// Only the owning window may inspect the live worker on the main thread.
bool exact_mac_calls_idle(void *raw);
// # Safety
// Transfer a worker returned by start exactly once. A running call owns no session reference.
void exact_mac_calls_close(void *raw);
#endif
#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && APPLE_SESSION_DATA_ACTOR
void worker_drop(struct worker *self);
#endif
// ---- apple/src/mac_calls/actor.rs --------------------------------------------------------------

#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && APPLE_SESSION_DATA_ACTOR
struct slice_option actor_sources_find(struct actor_sources self, struct slice source);
struct actor_issued actor_issued_new(struct actor_sources sources);
void actor_issued_record(struct actor_issued *self, struct api_call_data_capability_list calls, uint64_t epoch);
struct api_reply actor_issued_settle(struct actor_issued *self, uint64_t ticket, uint64_t epoch, struct api_reply reply);
void scope_advance(struct scope *self, uint64_t epoch);
void scope_invalidate(const struct scope *self);
struct lease scope_capture(const struct scope *self);
bool lease_live(const struct lease *self, uint64_t epoch);
bool lease_current(const struct lease *self);
bool actor_new(struct actor_sources sources, struct scope scope, struct u8_list bytes, struct actor *out, struct slice *error);
struct data_capability_api_reply_pair_list actor_reset(struct actor *self, struct scope scope);
struct data_capability_api_reply_pair_list actor_answers(struct actor *self);
#endif
// ---- apple/src/mac_calls/modules.rs ------------------------------------------------------------

#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_DATA_ACTOR
struct data_capability_api_reply_pair_list jobs_start(struct jobs *self, struct runtime *runtime, struct api_call_data_capability_list batch, struct lease lease);
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER && !APPLE_SESSION_DATA_ACTOR
struct data_capability_api_reply_pair_list jobs_start(struct jobs *self, struct runtime *runtime, struct api_call_data_capability_list batch);
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
struct data_capability_api_reply_pair_list jobs_complete(struct jobs *self, struct completion done);
#endif
// ---- apple/src/mac_markdown.rs -----------------------------------------------------------------

#if EXACT_HOST_APPKIT || EXACT_IOS
// `ranges` holds a start and an end for each of `count` selections. An empty command requests
// styles for at most one. Without a selection, all syntax is hidden. `atoms`, or `tokens` in a
// plain field, takes the field's kinds, a newline and its faces as the argument.
//
// # Safety
// The source points to `len` readable bytes, and `ranges` to `2 * count` offsets. Command and argument are terminated C strings.
// Release a non-null result exactly once with `exact_mac_markdown_free`.
char *exact_mac_markdown(const char *source, size_t len, const uint32_t *ranges, size_t count, const char *command, const char *argument);
#endif
// ---- apple/src/mac_text.rs ---------------------------------------------------------------------

#if EXACT_HOST_APPKIT
enum : size_t { MAC_TEXT_MAX_BYTES = 256 };
struct styled_platform *mac_text_for_plan(struct styled_platform *platform, const struct plan *plan);
struct mac_text_labels *mac_text_cached(struct styled_platform *platform);
struct label_text label_text_from_str(struct slice text);
struct u8_list label_text_as_bytes(const struct label_text *self);
struct cache cache_new(void);
struct scene_metrics_option cache_get(struct cache *self, size_t index, uint16_t tag, struct u8_list text, struct axis_offer width, const struct paragraph *paragraph);
void cache_insert(struct cache *self, size_t index, uint16_t tag, struct slice text, struct axis_offer width, struct paragraph paragraph, struct scene_metrics answer);
struct scene_metrics mac_text_labels_measure_single_line_field(const struct mac_text_labels *self, const struct text_measure_request *request);
struct scene_metrics mac_text_labels_measure_field(const struct mac_text_labels *self, const struct text_measure_request *request);
struct scene_metrics mac_text_labels_measure_bare_field(const struct mac_text_labels *self, const struct text_measure_request *request);
struct scene_metrics mac_text_labels_measure(const struct mac_text_labels *self, const struct text_measure_request *request);
#endif
// ---- apple/src/native.rs -----------------------------------------------------------------------

#if EXACT_NATIVE
// # Safety
// Value contains len readable UTF-8 bytes.
bool native_input(struct scene_target target, uint32_t kind, uint64_t request, const uint8_t *value, size_t len, bool (*key_bound)(enum native_event, size_t, struct slice *error), struct api_event *out, struct slice *error);
#endif
#if EXACT_NATIVE && !EXACT_CANVAS_FIELD_EVENTS
// # Safety
// Session and target are live; value contains len readable UTF-8 bytes.
bool exact_session_native(void *raw, const struct scene_target *target, uint32_t kind, uint64_t request, const uint8_t *value, size_t len);
#endif
#if EXACT_NATIVE
// # Safety
// The session is live and the output is writable for one typed decision.
bool exact_session_native_decision(void *raw, struct native_decision *out);
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
// A one-based document id authorizes the shown frame's initial local load. Zero cancels.
// # Safety
// Session is exclusive and target points to a readable scene target.
uint32_t exact_session_webview_policy(void *raw, uint64_t session, const struct scene_target *target);
// # Safety
// Session is exclusive and target points to a readable scene target.
bool exact_session_webview_sizes(void *raw, uint64_t session, const struct scene_target *target, uint32_t document, float width, float height);
#endif
// ---- apple/src/observation.rs ------------------------------------------------------------------

// # Safety
// Consumer and offsets are readable; output is writable for capacity. Returns the required byte count.
size_t exact_snapshot_observe(const void *raw, const uint8_t *bytes, size_t len, uint8_t *out, size_t capacity);
// ---- apple/src/page.rs -------------------------------------------------------------------------

#if EXACT_PAGE
// Answers 1 when the session has something to take, 0 when nothing it reads changed or it is not
// open yet, and -1 with the session's error when it refuses.
//
// # Safety
// The caller exclusively owns this live session for the turn.
int32_t exact_session_window_visibility(void *raw, bool focused, bool hidden);
#endif
// ---- apple/src/ranges.rs -----------------------------------------------------------------------

#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
void range_host_drop(struct range_host *self);
// # Safety
// `read` accepts `host` until `release` has run, which happens once.
struct f64_x4_option ranges(void *host, bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *), void (*release)(void *), struct u32_x2 arg3, struct u32_x2 arg4);
#endif
// ---- apple/src/revision.rs ---------------------------------------------------------------------

// # Safety
// Revision must be live. The returned header is borrowed until release.
const struct scene_header *exact_revision_header(const void *revision);
// # Safety
// Revision must be live and count writable. Read only `*count` elements of the array's
// generated type, until release; an unknown array has none.
const void *exact_revision_rows(const void *revision, uint32_t array, size_t *count);
// # Safety
// Revision must be null or an unreleased pointer returned by take.
void exact_revision_release(void *revision);
// ---- apple/src/settings.rs ---------------------------------------------------------------------

#if EXACT_APPLE && (!EXACT_CORE_PRODUCT || EXACT_ROOT_SETTINGS || EXACT_CORE_DYNAMIC)
void settings_install(struct core_engine_core_engine *engine);
// The app's preferences, or the directory that a macOS probe names. None without a bundle.
struct root_settings *settings_store(void);
struct settings_preferences_option settings_preferences(void);
const void *settings_preferences_key(const struct settings_preferences *self, const struct plan *plan, uint32_t id);
const void *settings_preferences_named_key(const struct settings_preferences *self, struct slice app, struct slice name);
struct slice_option settings_preferences_read(const void *key);
struct plan_value_option settings_preferences_load(const struct settings_preferences *self, const struct plan *plan, uint32_t id);
void settings_preferences_save(const struct settings_preferences *self, const struct plan *plan, uint32_t id, const struct plan_value *value);
void settings_log(struct slice message);
#endif
// ---- apple/src/settings/probe.rs ---------------------------------------------------------------

#if EXACT_APPLE && EXACT_HOST_APPKIT && EXACT_ROOT_SETTINGS
void probe_refuse(struct slice reason);
struct slice_option probe_directory(void);
struct slice_option probe_argument(struct slice flag);
struct slice probe_path(const struct probe *self, const void *key);
struct u8_list_option probe_read(const struct probe *self, const void *key);
struct plan_value_option probe_load(const struct probe *self, const struct plan *plan, uint32_t id);
void probe_save(const struct probe *self, const struct plan *plan, uint32_t id, const struct plan_value *value);
bool probe_replace(struct slice path, struct u8_list bytes, struct file_error *error);
#endif
// ---- apple/src/share_handler.rs ----------------------------------------------------------------

#if APPLE_SESSION_SHARE_HANDLER
// The characters of a header name (RFC 9110, section 5.6.2).
bool share_handler_token(uint8_t byte);
// Writes the URL and each header name and value on its own line, then an empty line and the body.
struct slice_option share_handler_request(const struct plan_value *value);
struct u8_slice_pair_option share_handler_handle(struct u8_list bytes, struct slice name, struct slice field, struct slice text, uint64_t timeout, struct u16_slice_pair_option answer);
// Return the length of the line or the request, or zero to open the action route. A status of
// zero is the first call.
//
// # Safety
// The input spans are readable, the names are C strings, and the output
// span and outcome are writable and disjoint from the inputs.
size_t exact_share_handle(const uint8_t *ibc, size_t len, const char *name, const char *field, const uint8_t *text, size_t count, uint64_t timeout_ms, uint16_t status, const uint8_t *body, size_t size, uint8_t *reply, size_t capacity, uint8_t *outcome);
#endif
// ---- apple/src/snapshot.rs ---------------------------------------------------------------------

// # Safety
// The consumer is live and exclusive, and just accepted this revision. The
// input contains len nodes, count is writable, and the output is borrowed
// until the next grid update or release of the consumer.
const uint32_t *exact_snapshot_grid_update(void *raw, const void *revision, double scale, const uint32_t *dirty, size_t len, size_t *count);
// # Safety
// The consumer is live. A negative parent denotes the display origin.
struct exact_pixel_rect exact_snapshot_pixel_rect(const void *raw, int64_t parent, struct exact_pixel_rect r);
struct u32_list snapshot_held_ensure_all(struct snapshot_held *self);
void snapshot_held_collect_all(struct snapshot_held *self, void (*visit)(void *context), void *context);
// # Safety
// Release the returned consumer once.
void *exact_snapshot_create(void);
// # Safety
// Consumer and revision are live and exclusive for this call. Refusal changes nothing.
bool exact_snapshot_apply(void *raw, const void *revision);
// # Safety
// Consumer is live. The header is borrowed until its next apply.
const struct scene_header *exact_snapshot_header(const void *raw);
// # Safety
// Consumer is live. Null means absent. The record is borrowed until next apply.
const struct scene_node *exact_snapshot_node(const void *raw, uint32_t node);
// # Safety
// Consumer is live. -1 means no parent, outside every u32 node id.
int64_t exact_snapshot_parent(const void *raw, uint32_t node);
// # Safety
// Consumer is live. The font row is borrowed until next apply; null means platform body.
const struct scene_font *exact_snapshot_font(const void *raw, uint32_t node);
// # Safety
// Consumer and len are live; bytes are borrowed until next apply.
const uint8_t *exact_snapshot_text(const void *raw, uint32_t node, size_t *len);
// # Safety
// Consumer is exclusive and len is writable; bytes are borrowed until next name/apply.
const uint8_t *exact_snapshot_name(void *raw, uint32_t node, size_t *len);
// # Safety
// Consumer is live. Returns the generated role discriminant.
uint32_t exact_snapshot_role(const void *raw, uint32_t node);
// # Safety
// Consumer is live.
bool exact_snapshot_inert(const void *raw, uint32_t node);
// # Safety
// Consumer is live. Whether a later entry or a platform cover hides `node`.
// Unlike `exact_snapshot_inert`, this ignores authored `inert`.
bool exact_snapshot_navigation_covered(const void *raw, uint32_t node);
// # Safety
// Consumer is live. Reports coverage only. Input still requires an accepted target.
bool exact_snapshot_native_chrome_control_exposed(const void *raw, uint32_t node);
// # Safety
// Consumer is live. Whether `node` at `generation` is currently an eligible interactive
// target under `Snapshot::accepts_target` (skipping a projected native bar's own cover while
// enforcing authored `inert`, open modals, disabled flags, and other covers).
bool exact_snapshot_accepts_target(const void *raw, uint32_t node, uint32_t generation);
// # Safety
// Consumer and count are live; elements are borrowed until next apply.
const uint32_t *exact_snapshot_order(const void *raw, size_t *count);
// # Safety
// Consumer is live. Whether any node carries a modal role.
bool exact_snapshot_has_modal(const void *raw);
// # Safety
// Consumer, width, and height are live. Computes the scroll container's content extent.
void exact_snapshot_scroll_extent(const void *raw, uint32_t scroll, float *width, float *height);
// # Safety
// Consumer and outputs are live. The port starts `inset` points inside the scene box.
void exact_snapshot_scroll_extent_inset(const void *raw, uint32_t scroll, float inset, float *width, float *height);
// # Safety
// Consumer and count are live; elements are borrowed until next apply.
const struct scene_entry *exact_snapshot_entries(const void *raw, size_t *count);
// # Safety
// Consumer and len are live; bytes are borrowed until next apply.
const uint8_t *exact_snapshot_error(const void *raw, size_t *len);
// # Safety
// Consumer is null or unfreed from create.
void exact_snapshot_free(void *raw);
// # Safety
// Consumer and revision are live. Development mutation: accept a mismatched base.
bool exact_snapshot_seed_base(void *raw, const void *revision);
// # Safety
// Revision is live; release the returned independent revision once.
void *exact_revision_wrong_base(const void *raw);
// # Safety
// The held consumer is live. Release the returned whole revision once.
void *exact_snapshot_whole(const void *raw);
// # Safety
// Development fixture bytes are readable for len. Null means invalid fixture JSON.
void *exact_revision_fixture(const uint8_t *bytes, size_t len);
// # Safety
// Consumer and count are live; preorder is borrowed until the next apply, including covered nodes.
const uint32_t *exact_snapshot_all(const void *raw, size_t *count);
// # Safety
// Consumer is live. A node's place in the applied scene's preorder, read where it is
// held; -1 for a node the scene does not show.
int64_t exact_snapshot_place(const void *raw, uint32_t node);
// # Safety
// Consumer and count are live; child ids are borrowed until the next apply.
const uint32_t *exact_snapshot_children(const void *raw, uint32_t node, size_t *count);
// # Safety
// Consumer is live; the generated side record is borrowed until apply. Null means absent.
const void *exact_snapshot_row(const void *raw, uint32_t table, uint64_t key);
// # Safety
// Consumer is live. Summarizes node rows using the scene header’s table bits (LLP 1250.002 D3).
// A consumer limited to low-numbered tables refuses a node carrying an extended table.
uint64_t exact_snapshot_node_table_mask(const void *raw, uint32_t node);
#if EXACT_NATIVE || EXACT_SHORTCUTS || EXACT_ADVISORY || EXACT_CANVAS_IMAGES || EXACT_TIER2_TEXT || EXACT_VECTORS
// # Safety
// Consumer and count are live. The string is borrowed until the next apply.
const uint8_t *exact_snapshot_side_text(const void *raw, uint32_t table, uint64_t node, size_t *count);
#endif
#if EXACT_NATIVE
// Visits every `Table::Reorder` row in the held snapshot, supplying mounted row geometry for
// slots. On an empty list, `row_y` is the published first insertion position.
//
// # Safety
// Consumer is live; `ctx` is passed through untouched to `emit`.
void exact_snapshot_visit_reorders(const void *raw, void *ctx, void (*emit)(void *, const struct exact_reorder_row *, const uint8_t *, size_t));
#endif
#if EXACT_SCENE_ADMISSION
// # Safety
// The consumer and context stay live throughout delivery. The callback borrows
// each title for the call. A null pointer clears the visit's previous title.
void exact_snapshot_visit_titles(const void *raw, void *ctx, void (*emit)(void *, uint64_t, const uint8_t *, size_t));
// # Safety
// Consumer and count are live. The title is borrowed until apply. Null means absent.
const uint8_t *exact_snapshot_title(const void *raw, size_t *count);
// # Safety
// Consumer and revision are live and exclusive. Work points to two zeroed counters.
bool exact_snapshot_apply_measured(void *raw, const void *revision, size_t *work);
#endif
bool snapshot_uikit_presentation(const struct scene_revision *r, struct slice *error);
// ---- apple/src/sounds.rs -----------------------------------------------------------------------

#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
// `origin` is the uptime at which the session's clock read zero.
struct sound_record sound_record_new(const struct core_engine_sounds_op *op, double origin);
#endif
#if (EXACT_SOUNDS || !EXACT_CORE_PRODUCT) && !EXACT_APPLE_CANVAS
// # Safety
// The session is live and exclusive. The callback may write to its supplied
// context and must not reenter the session.
void exact_session_take_sounds(struct session_state_core_engine_core_engine *raw, void *context, void (*emit)(void *, const struct sound_record *));
#endif
// ---- apple/src/streams.rs ----------------------------------------------------------------------

#if EXACT_EVENT_STREAMS
// Poll the carrier first. Return whether a turn ran.
//
// # Safety
// The session is live and exclusive. Bytes belong to the call; the receiver must copy them
// before returning and must not reenter the session.
bool streams_exact_session_take_streams(struct session_state_core_engine_core_engine *raw, void *context, void (*emit)(void *, uint32_t, uint64_t, uint32_t, uint32_t, const uint8_t *, size_t));
// Kinds 0 to 4 are `StreamInput` in order. Kind 5 is a message, 6 a sent message, with status 0
// if it was lost, and 7 a refusal. The bytes are a content type, a read, a text or a reason, and
// `now` counts the host's uptime in milliseconds. Return whether a turn ran.
//
// # Safety
// The session is live and exclusive. `bytes` is readable for `len` bytes when non-null.
bool streams_exact_session_stream_input(struct session_state_core_engine_core_engine *raw, uint64_t id, uint32_t kind, uint16_t status, const uint8_t *bytes, size_t len, double now);
#endif
// ---- apple/src/text.rs -------------------------------------------------------------------------

struct resolved_style text_style(struct schema_text_text_style s, struct u32_u32_pair (*push)(void *context, struct slice), void *context);
// The tag of a run in a build whose Swift code takes it off the words. A run without words needs
// none, and its count stays zero.
struct slice_option text_language(const struct text_run *run);
struct scene_metrics platform_styled_measure_measure(const struct platform_styled_measure *self, const struct text_measure_request *r);
struct scene_metrics platform_styled_measure_measure_single_line_field(const struct platform_styled_measure *self, const struct text_measure_request *r);
struct scene_metrics platform_styled_measure_measure_field(const struct platform_styled_measure *self, const struct text_measure_request *r);
struct scene_metrics platform_styled_measure_measure_bare_field(const struct platform_styled_measure *self, const struct text_measure_request *r);
struct scene_metrics platform_styled_measure_request(const struct platform_styled_measure *self, const struct text_measure_request *r, uint32_t field);
// # Safety
// A nonempty plan is readable for `len` bytes. The callback stays callable on the
// session thread until free. Transfer the archive's registry exactly once.
// Core products pass null to open the root immediately.
void *exact_session_create_styled(const uint8_t *bytes, size_t len, uint64_t id, float width, float height, float font, void (*measure)(const struct measure_run *, size_t, const struct measure_paragraph *, const uint8_t *, size_t, float, struct scene_metrics *), void *links);
// ---- apple/src/tier2_text.rs -------------------------------------------------------------------

#if APPLE_SESSION_TIER2_TEXT && EXACT_CORE_PRODUCT && EXACT_TIER2_TEXT
// Attach a fresh session-local `CoreTextShaper` to `engine` via late-bound shaper attachment on
// product builds (`driver_*_tier2`, preserving per-plan `P9` solver selection) or via
// `driver_all_with_inline` on dynamic hosts (`LLP 1236.000` D1, `P12`).
void tier2_text_install(struct core_engine_core_engine *engine, const struct plan *plan);
struct tier2_host_state *tier2_text_session_state(void *raw);
#endif
// ---- apple/src/url_session.rs ------------------------------------------------------------------

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
bool url_session_event(const void *out, uint8_t kind, uint16_t status, const uint8_t *data, size_t len);
void url_session_task_drop(struct url_session_task *self);
#endif
// ---- apple/src/url_session/upload.rs -----------------------------------------------------------

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP && EXACT_APP_UPLOAD
bool upload_open(struct upload self, struct slice path, int32_t *out, struct file_error *error);
bool upload_event(const void *out, uint8_t kind, uint16_t status, const uint8_t *data, size_t len);
#endif
// ---- apple/src/utc_offset.rs -------------------------------------------------------------------

#if EXACT_WALL_CLOCK && EXACT_UNIX
bool local_utc_offset(uint64_t epoch, double *out, struct slice *error);
#endif
// ---- apple/src/viewport.rs ---------------------------------------------------------------------

struct api_viewport viewport_host_viewport(float width, float height, float font);
// A measurement can drain a queued input before its callback, even when it changes nothing or its
// controller has left the scene.
int32_t session_state_core_engine_core_engine_report_layout(struct session_state_core_engine_core_engine *self, enum verdict (*report)(void *context, struct core_engine_core_engine *), void *context);
#if EXACT_NATIVE
// # Safety
// The session is live and exclusive.
bool exact_session_viewport_cover(void *raw);
#endif
#if EXACT_HOST_APPKIT && !APPLE_SESSION_CAPTURED_ARCHIVE && !EXACT_APPLE_CANVAS
// # Safety
// The caller owns the live session.
struct column_rect_c exact_session_inspector_column(void *raw);
#endif
#if EXACT_HOST_APPKIT && !APPLE_SESSION_CAPTURED_ARCHIVE
// # Safety
// The session is live and exclusive. All reports are readable for this call.
int32_t exact_session_update_sheet(void *raw, struct content_owner_id owner, const struct owner_sample *report, const struct sheet_geometry *geometry);
// # Safety
// The session is live and exclusive. All reports are readable for this call.
int32_t exact_session_update_column(void *raw, struct content_owner_id owner, const struct owner_sample *report, const struct sheet_geometry *geometry, const struct window_frames *frames);
// # Safety
// The session is live and exclusive. Non-null frames are readable.
int32_t exact_session_resize_with_window_insets(void *raw, float width, float height, float font, struct safe_area_insets insets, bool has_content, struct safe_area_insets content, bool has_screen, struct safe_area_insets screen, const struct window_frames *frames);
// # Safety
// The session is live and exclusive. Non-null frames are readable.
int32_t exact_session_resize_with_window_insets_and_preferences(void *raw, float width, float height, float font, struct safe_area_insets insets, bool has_content, struct safe_area_insets content, bool has_screen, struct safe_area_insets screen, const struct window_frames *frames, bool has_scheme, bool dark, bool has_reader, bool reader, bool fullscreen, uint32_t display);
#endif
#if !EXACT_APPLE_CANVAS
// # Safety
// The session is exclusive, the cursor initialized and both outputs writable.
uint8_t exact_session_next_view_geometry(void *raw, size_t *cursor, struct content_owner_id *out);
// # Safety
// The session is live and exclusive. Non-null inputs are readable for this call.
int32_t exact_session_update_view_geometry(void *raw, uint64_t revision, struct content_owner_id id, const struct layout_regions *regions, const struct safe_area_insets *guide);
// # Safety
// The session is exclusive, cursor is initialized and all outputs are writable.
int32_t exact_session_next_scroll_sample(void *raw, size_t *cursor, struct content_owner_id *out, uint8_t *fields, struct scroll_measurement *prior);
// # Safety
// The session is live and exclusive. Non-null inputs are readable for this call.
int32_t exact_session_update_scroll_geometry(void *raw, uint64_t revision, struct content_owner_id id, const struct scroll_measurement *sample);
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
// # Safety
// The session is live and exclusive. `read` accepts `host` until `release` has run.
void exact_session_read_ranges(void *raw, void *host, bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *), void (*release)(void *));
#endif
// # Safety
// Non-null inputs are readable for the duration of the returned report.
struct native_report_option viewport_native_report(const struct native_band *chain, size_t count, const struct reserved_regions *regions);
#if !EXACT_APPLE_CANVAS
// # Safety
// The caller owns the live session.
bool viewport_exact_session_reads_native_hierarchy(void *raw, bool routed);
#endif
#if (!EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC) && !EXACT_APPLE_CANVAS
// # Safety
// The caller owns the live session. Read once while loading its routes.
struct inset_readers viewport_exact_session_inset_readers(void *raw);
#endif
#if !EXACT_APPLE_CANVAS
// # Safety
// The session is exclusive. The callback accepts its context synchronously
// and does not call back into the session.
void exact_session_route_stops(void *raw, void *context, void (*emit)(void *, uint32_t, size_t, const char *, double));
// # Safety
// The session is exclusive. The callbacks borrow the context and preferences
// for the duration of each call and cannot reenter the session.
void exact_session_sheet_preferences(void *raw, void *context, void (*size)(void *, uint32_t, bool, double), void (*options)(void *, uint32_t, bool, const bool *, const bool *, size_t));
#endif
// # Safety
// The session is exclusive. The sample and all count entries are readable during the call.
int32_t exact_session_resize_placed_chain(void *raw, const struct viewport_sample *sample, float gap, const struct native_band *chain, size_t count);
// # Safety
// The session is exclusive. The sample and all count entries are readable during the call.
int32_t viewport_exact_session_resize_native(void *raw, const struct viewport_sample *sample, float gap, const struct native_band *chain, size_t count, const struct reserved_regions *reserved);
// # Safety
// The session is live and exclusive. Non-null inputs are readable for this call.
int32_t viewport_exact_session_resize_with_insets(void *raw, float width, float height, float font, struct safe_area_insets insets);
// # Safety
// The session is live and exclusive. A non-null sample is readable.
int32_t exact_session_resize_with_sample(void *raw, const struct viewport_sample *sample);
// # Safety
// The session is live and exclusive. The sample is readable for this call.
int32_t viewport_exact_session_resize_placed(void *raw, const struct viewport_sample *sample, float gap);
// # Safety
// The session is live and exclusive. Non-null inputs are readable for this call.
int32_t viewport_exact_session_keyboard_settled(void *raw, float height);
// # Safety
// The session is live and exclusive. A non-null output is writable.
bool exact_session_scroll_terms(void *raw, uint64_t revision, uint32_t node, struct scroll_terms *out);
// # Safety
// The session is live and exclusive. A non-null output is writable.
bool exact_session_scroll_padding(void *raw, uint64_t revision, uint32_t node, struct safe_area_insets *out);
// # Safety
// The session is live and exclusive. A non-null output is writable.
bool exact_session_scroll_clearance(void *raw, uint64_t revision, uint32_t node, struct scroll_clearance *out);
// # Safety
// The session is live and exclusive. A non-null output is writable.
bool exact_session_navigation_clearance(void *raw, uint64_t revision, uint32_t node, struct navigation_clearance *out);
// # Safety
// Copies up to `cap` settled split columns. Returns zero for null pointers.
// A non-null session is live and exclusive. A non-null `out` is
// writable for `cap` elements (LLP 1245.000 S1).
size_t exact_session_column_rects(void *raw, struct column_rect_c *out, size_t cap);
// # Safety
// The session is live and exclusive.
uint64_t viewport_exact_session_viewport_layout_pass(void *raw);
// ---- apple/src/watch_clock.rs ------------------------------------------------------------------

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
double watch_clock_now(struct core_engine_core_engine *engine);
double watch_clock_wait(struct session_state_core_engine_core_engine *session);
// Read `clock` for the first open and every later turn. A timer that missed ticks fires once.
bool watch_clock_follow(struct session_state_core_engine_core_engine *session, double (*clock)(void *context), void *context);
// # Safety
// The session is live and exclusive.
bool exact_watch_clock(void *raw, double (*clock)(void));
// Answer `exactTime()` with the current Unix time and its offset from UTC in minutes.
//
// # Safety
// The session is live and exclusive.
bool exact_watch_time(void *raw, double unix_ms, double offset);
// Run the timers that are due.
//
// # Safety
// The session is live and exclusive.
bool exact_watch_wake(void *raw);
// The milliseconds until the next timer is due. Infinite when none is set.
//
// # Safety
// The session is live and exclusive.
double exact_watch_wait(void *raw);
#endif
// ---- apple/src/watch_state.rs ------------------------------------------------------------------

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// Read each name and its saved text. The phone app can be of another version, so skip a state
// that this plan does not keep, that its own actions write or that has another type.
struct u32_plan_value_pair_list watch_state_decode(const struct plan *plan, struct slice message);
// Settle the phone's states in one turn.
//
// # Safety
// The session is live and exclusive. `bytes` is readable for `len` and holds each name
// and its saved text, separated by NUL.
bool exact_session_receive_state(void *raw, const uint8_t *bytes, size_t len);
// Write the root states that `read` finds in one turn.
bool watch_state_settle(struct session_state_core_engine_core_engine *session, bool (*read)(void *context, const struct plan *, struct u32_plan_value_pair_list *out, struct slice *error), void *context);
#endif
// ---- apple/src/widget.rs -----------------------------------------------------------------------

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// A `time` that ticks: 1 for `relative`, 2 for `timer` and 3 for `countdown`, with its instant in
// `unix_ms`. Zero for any other node, whose text the scene holds.
//
// # Safety
// The session is live and exclusive, and `unix_ms` is writable.
uint32_t exact_widget_time(void *raw, uint32_t node, double *unix_ms);
// Show the props in `bytes`, one entry that the app saved. False when they have another shape, as
// those of another version of the app.
//
// # Safety
// The session is live, open and exclusive. `bytes` is readable for `len`.
bool exact_widget_settle(void *raw, const uint8_t *bytes, size_t len);
#endif
// ---- apple/src/widget_values.rs ----------------------------------------------------------------

#if EXACT_APPLE && EXACT_WIDGET_VALUES
enum : size_t { WIDGET_VALUES_ENTRIES = 100 };
enum : size_t { WIDGET_VALUES_BYTES = 262144 };
// The type and the value of a `derive`, `state` or `resource` of the root component.
struct u32_plan_value_ref_pair_option widget_values_named(struct core_engine_core_engine *engine, struct slice name);
// A line for each entry, in the order of their dates: the date and the props as saved text.
struct slice_option widget_values_lines(const struct plan *plan, uint32_t ty, const struct plan_value *value);
// Put the saved text of a value in `text`, which lives until the session's next output. `names`
// holds the value and the resources that it reads, separated by NUL. Answers 0 while a resource
// has no answer, and -1 for a value that is too large.
//
// # Safety
// The session is live and exclusive. `names` is readable for `len`; `text` and `size` are writable.
int32_t exact_session_widget_values(void *raw, const uint8_t *names, size_t len, const uint8_t **text, size_t *size);
#endif
// ---- apple/src/window.rs -----------------------------------------------------------------------

// # Safety
// The callbacks must accept `ctx` on any thread until the last owner releases it.
struct wake_box wake_box_new(void *ctx, void (*wake)(void *), void (*drop_fn)(void *));
void wake_box_call(const struct wake_box *self);
void wake_box_drop(struct wake_box *self);
const uint8_t *window_write_target_id_out(struct session_state_core_engine_core_engine *s, struct slice_option target, size_t *len);
const uint8_t *window_borrowed_bytes(struct u8_list_option bytes, size_t *len);
void window_set_out_bool(bool *out, bool value);
void window_set_out_u64(uint64_t *out, uint64_t value);
void window_set_out_size(size_t *out, size_t value);
void window_set_out_u8_ref(const uint8_t **out, const uint8_t *value);
uint32_t window_write_window_intent_out(struct window_io *io, struct window_intent_option intent, const uint8_t **url_out, size_t *url_len_out, const uint8_t **target_out, size_t *target_len_out, bool *flag_out, uint64_t *epoch_out);
const uint8_t *window_write_export_nav_out(struct session_state_core_engine_core_engine *s, struct u8_list_option exported, size_t *len);
bool window_initial_location(const uint8_t *bytes, size_t len, struct slice_option *out, struct slice *error);
// # Safety
// `bytes` is readable for `len`. Release with `exact_app_destroy`.
void *exact_app_create(const uint8_t *bytes, size_t len);
// # Safety
// `raw` is an owned app handle and is destroyed at most once.
void exact_app_destroy(void *raw);
// # Safety
// `raw` was returned by `exact_app_create`; `target_ptr` is readable for `target_len`.
// Returns the matching live session ID, or `0` when no live window matches `target`.
uint64_t exact_app_find_window_by_target(void *raw, const uint8_t *target_ptr, size_t target_len);
// # Safety
// `raw` was returned by `exact_app_create`. Returns the monotonic auth-fence epoch, or `0` if null.
uint64_t exact_app_auth_epoch(void *_raw);
// # Safety
// `raw` was returned by `exact_app_create`. Returns the shared app-level scheme preference
// (`0 = system`, `1 = light`, `2 = dark`).
uint8_t exact_app_scheme(void *_raw);
// Shared by the direct, captured and worker presenters (LLP 1258.001 D3). Both hosts tell words
// apart by their kind, so each arm names all of its kinds and `command_tests` reads them here.
struct u32_u32_pair_list window_host_command_wire(struct host_command command);
// # Safety
// The app handle is live and ownership of links transfers once.
// A non-null initial URL is readable for its length. The wake callbacks
// accept the context until the last wake owner calls the drop callback.
void *window_exact_session_create_in_app(void *app_raw, uint64_t id, bool primary, bool rooted, float width, float height, float font, void (*measure)(const uint8_t *, size_t, float, float, struct scene_metrics *), void *links, const uint8_t *initial_url, size_t initial_url_len, void *wake_ctx, void (*wake_fn)(void *), void (*wake_drop)(void *));
// # Safety
// The app handle is live and ownership of links transfers once.
// A non-null initial URL is readable for its length. The wake callbacks
// accept the context until the last wake owner calls the drop callback.
void *window_exact_session_create_styled_in_app(void *app_raw, uint64_t id, bool primary, bool rooted, float width, float height, float font, void (*measure)(const struct measure_run *, size_t, const struct measure_paragraph *, const uint8_t *, size_t, float, struct scene_metrics *), void *links, const uint8_t *initial_url, size_t initial_url_len, void *wake_ctx, void (*wake_fn)(void *), void (*wake_drop)(void *));
// # Safety
// The session is live and exclusive. A zero-width hinge clears the fold.
void exact_session_set_dual_screen(void *raw, bool dual_screen);
// # Safety
// The session is live and exclusive. Pass the hinge in outlet coordinates.
void exact_session_set_fold_geometry(void *raw, bool dual_screen, uint32_t hinge_x, uint32_t hinge_w);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_update_owner(void *raw, struct content_owner_id owner, const struct owner_sample *sample);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_update_owner_with_keyboard(void *raw, struct content_owner_id owner, const struct owner_sample *sample, float keyboard);
// # Safety
// The session is live and exclusive. Non-null inputs are readable during this call.
int32_t exact_session_update_controller(void *raw, struct content_owner_id owner, const struct owner_sample *sample, struct viewport_controller_margins margins, const float *keyboard);
// # Safety
// The session is live and exclusive. Non-null inputs are readable during this call.
int32_t exact_session_update_controller_regions(void *raw, struct content_owner_id owner, const struct owner_sample *sample, struct viewport_controller_margins margins, const float *keyboard, const struct layout_regions *regions);
// # Safety
// The session is live and exclusive. Non-null inputs are readable during this call.
int32_t exact_session_update_controller_chain(void *raw, struct content_owner_id owner, const struct owner_sample *sample, struct viewport_controller_margins margins, const float *keyboard, const struct layout_regions *regions, const struct native_band *chain, size_t count);
// # Safety
// The session is exclusive. Non-null samples and all count rows are readable for this call.
int32_t window_exact_session_update_controller_native(void *raw, struct content_owner_id owner, const struct owner_sample *sample, struct viewport_controller_margins margins, const float *keyboard, const struct layout_regions *regions, const struct native_band *chain, size_t count, const struct reserved_regions *reserved);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_set_split_width(void *raw, uint32_t route, uint32_t width);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_set_modal_bounds(void *raw, uint32_t modal_group, float width, float height);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_set_search_selection(void *raw, uint64_t visit, struct content_owner_id field, bool active);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_attach_inspector(void *raw, uint64_t visit, struct content_owner_id owner, bool attached);
// Record the layout or interaction change for the next publication.
// # Safety
// The session is live and exclusive. Non-null samples are readable for this call.
int32_t window_exact_session_set_sheet_interaction(void *raw, uint64_t visit, struct content_owner_id owner, bool live);
// # Safety
// The session is live and exclusive. Returns true after a cross-window reset, and
// after this window took a setting that another one saved.
bool exact_session_sync_auth_fence(void *raw);
// # Safety
// `raw` is a live exclusive `Session` pointer; `bytes` is readable for `len`.
void exact_session_set_webpage_origin(void *raw, const uint8_t *bytes, size_t len);
// # Safety
// `raw` is a live exclusive `Session` pointer; `len` is writable.
// Returns the canonical `targetContentIdentifier` borrowed until the next session output,
// or null with `*len = 0` when the active route has no entity key.
const uint8_t *window_exact_session_target_id(void *raw, size_t *len);
// # Safety
// `raw` is a live exclusive `Session` pointer; out pointers are writable when non-null.
// Drains one pending `WindowIntent`: returns `0` if empty, `1` for `Open`, `2` for `Close`.
uint32_t window_exact_session_take_window_intent(void *raw, const uint8_t **url_out, size_t *url_len_out, const uint8_t **target_out, size_t *target_len_out, bool *flag_out, uint64_t *epoch_out);
// # Safety
// `raw` is a live exclusive `Session` pointer; `len` is writable.
const uint8_t *window_exact_session_export_nav(void *raw, size_t *len);
// # Safety
// `raw` is a live exclusive `Session` pointer; `bytes` is readable for `len`.
bool window_exact_session_restore_nav(void *raw, const uint8_t *bytes, size_t len);
// Drain command-only turns in wire order (LLP 1258.001 D3).
// # Safety
// The session is exclusive. A non-null acknowledgement is readable.
// The receiver must not reenter the session.
uint32_t exact_session_take_host_commands(void *raw, void *context, void (*receive)(void *, uint32_t, uint32_t));
// Drain command-only turns in wire order (LLP 1258.001 D3).
// # Safety
// The session is exclusive. A non-null acknowledgement is readable.
// The receiver must not reenter the session.
uint32_t exact_session_acknowledge_host_commands(void *raw, const struct acknowledgement *shown, void *context, void (*receive)(void *, uint32_t, uint32_t));
// # Safety
// The session is live and exclusive.
uint8_t exact_session_app_scheme(void *raw);
// ---- apple/src/window/launch.rs ----------------------------------------------------------------

#if EXACT_CORE_PRODUCT
bool launch_window(const struct launch_app_handle *handle, uint64_t id, bool primary, bool rooted, struct api_viewport viewport, struct measurer *platform, void (*wake)(void *context), void *context, struct core_engine_core_engine *out, struct slice *error);
// Construct and register one styled window on its engine's owning thread.
bool launch_styled_window(struct launch_app_handle handle, uint64_t id, bool primary, bool rooted, struct api_viewport viewport, struct styled_platform *platform, void (*wake)(void *context), void *context, struct core_engine_core_engine *out, struct slice *error);
#endif
#if EXACT_CORE_PRODUCT && EXACT_HOST_APPKIT
// # Safety
// Supply a live app, readable URL bytes and front-to-back candidates. Each
// non-null opening URL is a C string valid for this call. On success write
// the chosen session or zero for a new window to `recipient`.
bool exact_app_protocol_window(void *raw, const uint8_t *bytes, size_t len, const struct exact_window_candidate *candidates, size_t count, uint64_t *recipient);
#endif
// ---- apple/src/window/share.rs -----------------------------------------------------------------

// Keep a node's full width, including node zero. The finish word is the only one that can present
// a picker (LLP 1258.001 D3).
struct u32_u32_pair share_encode(struct share_request_u32 request, struct u32_u32_pair_list *parts);
#endif
