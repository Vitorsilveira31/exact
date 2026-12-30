// Format-6 Contract sessions at the engine boundary.
#ifndef COMPILER_CORE_ENGINE_H
#define COMPILER_CORE_ENGINE_H
#include "../num/num.h"
#include "../location/location.h"
#include "../route/route.h"
#include "../stdlib/stdlib.h"
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "../style/style.h"
#include "../plan-analysis/plan-analysis.h"
#include "../helpers/helpers.h"
#include "../core-route/core-route.h"
#include "../text/text.h"
#include "../scene/scene.h"
#include "../model/model.h"
#include "../core/core.h"
#include "../api/api.h"
#include "../images/images.h"
#include "../core-eval/core-eval.h"
#include "../core-data/core-data.h"
#include "../core-regions/core-regions.h"
#include "../core-plan/core-plan.h"
#include "../core-link/core-link.h"
#include "../vector/vector.h"
#include "../markdown/markdown.h"
#include "../canvas/canvas.h"
#include "../observe/observe.h"
#include "../loader/loader.h"
#include "../driver/driver.h"

struct data_capability {
    struct core_data_capability record;
    struct capability_info info;
    struct reply_stamp stamp;
};

struct api_work_data_capability {
    struct data_capability capability;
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

// An app source asked as work (LLP 1172.005 E20): a function of the app's own data module, named
// by a `plan.sources` row that no `fetches` or `modules` row answers and the runner does not own.
// A carrier runs it off the engine's thread and answers through `Engine::deliver` with
// `Reply::Called`.
struct api_call_data_capability {
    struct data_capability capability;
    // The resource or mutation it answers.
    struct slice target;
    // The source's name, as its `plan.sources` row spells it.
    struct slice source;
    // The arguments, as one list value in the plan's value encoding.
    struct u8_list args;
};

enum drawing_door_kind : uint8_t {
    DRAWING_DOOR_ORDINARY,
    DRAWING_DOOR_DRAW,
};
struct drawing_door {
    enum drawing_door_kind kind;
    union {
        struct {
            struct data_capability first;
            struct draw_stamp second;
        } ordinary;
        struct draw_identity draw;
    };
};

// Authority for HTTP, app calls, or a Canvas 2D draw on `CoreDrawing`.
struct drawing_capability {
    struct drawing_door value;
};

// An app source asked as work (LLP 1172.005 E20): a function of the app's own data module, named
// by a `plan.sources` row that no `fetches` or `modules` row answers and the runner does not own.
// A carrier runs it off the engine's thread and answers through `Engine::deliver` with
// `Reply::Called`.
struct api_call_drawing_capability {
    struct drawing_capability capability;
    // The resource or mutation it answers.
    struct slice target;
    // The source's name, as its `plan.sources` row spells it.
    struct slice source;
    // The arguments, as one list value in the plan's value encoding.
    struct u8_list args;
};

// Cancellation-safe host wake handle held per registered window session. Dropping or
// unregistering a window flips `closed = true` so any in-flight wake cloned during
// collect-unlock-wake becomes a safe no-op (zero UAF).
struct window_waker {
    bool closed;
    void (*wake)(void *context);
    void *wake_context;
};

struct auth_fence {
    uint64_t epoch;
    struct slice url;
};

struct window_registration {
    struct slice_option target_id;
    struct window_waker *waker;
};

struct u64_window_registration_map {
    struct u64_window_registration_map_entry *at;
    uint32_t count, room;
};

// The saves of one app's windows, in the order the store took them.
struct saves {
    uint64_t epoch;
    // For each persisted root slot, the epoch and session of its last save.
    struct u32_u64_u64_pair_map last;
};

// Instance-owned application handle shared across windows of one Exact app (`LLP 1172.017` E11,
// `LLP 1212.000` D1). `Send + Sync`, zero globals, never nests `fence` and `windows` locks.
struct exact_app {
    struct plan_input input;
    uint64_t auth_epoch;
    // Every `reset` in any window, also in an app without a guard.
    uint64_t resets;
    // Shared app-level color-scheme preference (`0 = system`, `1 = light`, `2 = dark`) owned
    // once across all windows of this `ExactApp` (`LLP 1258.001` D3, `P12`).
    uint8_t app_scheme;
    struct auth_fence fence;
    struct u64_window_registration_map windows;
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    struct saves saves;
#endif
};

// Fenced per-window navigation state restoration snapshot (`LLP 1212.000` D4).
struct nav_snapshot {
    uint32_t schema_version;
    uint64_t plan_route_digest;
    uint64_t auth_epoch;
    struct router router;
};

struct bar_node {
    uint32_t facts;
    struct slice_option role;
    struct slice_option bar;
    bool disabled;
    enum generated_node_type node_type;
    bool search_control;
    bool scopes_on_entry;
    uint32_t button_role;
};

struct vector_paint_data {
    uint32_t site;
    struct u32_u32_u32_triple current;
    struct u32_u32_u32_triple fill;
    struct u32_u32_u32_triple stroke;
#if EXACT_VECTORS
    struct f32_x4 metrics;
#endif
};

// What the `aria-` attributes of an app's own list, tree or grid say about one element (LLP
// 1172.015 E2). A place is 0 where the author wrote none. A total can be 0, and is -1 where the
// author does not know it.
struct widget_facts {
    int32_t position;
    struct i32_option size;
    struct i32_option rows;
    struct i32_option columns;
    int32_t row;
    int32_t column;
    struct bool_option multiselectable;
    struct bool_option read_only;
    struct slice_option role_description;
};

enum image_loading : uint8_t {
    IMAGE_LOADING_NORMAL,
    IMAGE_LOADING_LAZY,
    IMAGE_LOADING_CACHE_ONLY,
};

struct core_engine_atoms_reader {
    struct atom_link link;
    struct atom_source_atoms_shared_pair_option held;
};

// The paint rows of one text's pills.
struct pills {
    struct core_engine_atoms_reader *reader;
    const struct plan *plan;
    struct slice kinds;
    struct slice styles;
    // What assistive technology reads of the whole text, when it holds an atom.
    struct slice_option spoken;
    struct atom_piece_box_list atoms;
#if EXACT_ATOM_PRESS
    // Each piece's place in the source, for a text that hears a press.
    struct u32_x2_option_list places;
#endif
    size_t start;
    struct slice rows;
};

enum posted_order_kind : uint8_t {
    POSTED_ORDER_ARRIVAL,
    POSTED_ORDER_WORKER,
    POSTED_ORDER_UNTIMED,
    POSTED_ORDER_REPLAY,
};
struct posted_order {
    enum posted_order_kind kind;
    union {
        double worker;
    };
};

enum clock_mode : uint8_t {
    CLOCK_MODE_DEFAULT,
    CLOCK_MODE_PLAIN,
    CLOCK_MODE_CAPTURED,
    CLOCK_MODE_DISABLED,
};

struct clock_arm {
    uint64_t serial;
    bool active;
    bool selected;
    enum clock_mode mode;
    bool uncaptured_live;
    double (*before_open)(void *context);
    void *before_open_context;
    struct f64_option last_arrival;
    struct f64_option turn_sample;
};

struct covered_covered {
    // Change length and contents, then covered node numbers.
    struct u64_list held;
    // Whether the pending delta at this epoch preserves published input and coverage.
    struct u64_bool_pair_option preserved;
#if EXACT_NATIVE
    struct u64_producer_box_pair_option input;
#endif
};

// Where native bars read the published scene, found once for all rows of a change.
struct bar_reads {
    const struct core_engine_navigation_navigation *nav;
    const struct scene_sides *sides;
    const struct snapshot_snapshot *scene;
    // The visits, the back actions and every node above one.
    struct u32_set above;
    // The nodes of the entries. A tab bar reads only outside them.
    struct u32_set entries;
};

struct bar_reads_option {
    bool some;
    struct bar_reads value;
};

struct pending_input {
    struct publication_state *view;
    const struct core_plan_paint_reader *core;
    const struct helpers_projection *last;
    const struct snapshot_snapshot *scene;
    struct bool_option dup_keys;
#if EXACT_NATIVE
    struct bar_reads_option bars;
#endif
};

// Outbound `postMessage(text, target)` command emitted by a committed action (`LLP 1221.000`
// D4.3).
struct surface_message {
    struct slice target;
    struct slice text;
};

// A line or an event can end in a later read than the one that began it.
struct event_decoder_decoder {
    struct u8_list line;
    struct slice_option data;
    size_t total;
    bool after_cr;
    bool begun;
    bool ndjson;
};

enum stream_turn_kind : uint8_t {
    STREAM_TURN_SUBSCRIBE,
    STREAM_TURN_OPEN,
    STREAM_TURN_EVENT,
#if EXACT_ENGINE_DEVELOPMENT
    STREAM_TURN_SAMPLE,
    STREAM_TURN_JOIN,
#endif
    STREAM_TURN_LOST,
    STREAM_TURN_END,
};
struct stream_turn {
    enum stream_turn_kind kind;
    union {
        uint32_t open;
        struct {
            struct slice first;
            uint32_t second;
        } event;
#if EXACT_ENGINE_DEVELOPMENT
        // A test's value for every resource that reads the call.
        struct plan_value sample;
#endif
        struct {
            struct slice_slice_pair_option first;
            struct u32_option second;
        } end;
    };
};

enum stream_command_kind : uint8_t {
    STREAM_COMMAND_START,
    STREAM_COMMAND_READ,
    STREAM_COMMAND_STOP,
#if EXACT_SOCKET_STREAMS
    STREAM_COMMAND_SEND,
#endif
};
// What the host does with a connection. No two connections of an engine share an id.
struct stream_command {
    enum stream_command_kind kind;
    union {
        // Open after `wait_ms`, and report `Idle` when `idle_ms` passes without a byte.
        struct {
            uint64_t id;
            struct slice url;
            struct slice_slice_pair_list headers;
            uint32_t idle_ms;
            uint32_t wait_ms;
        } start;
        // The last bytes are read. Send the next ones.
        uint64_t read;
        uint64_t stop;
#if EXACT_SOCKET_STREAMS
        // Send a text message, and report `Sent` when it has left. They leave in this
        // order.
        struct {
            uint64_t first;
            struct slice second;
        } send;
#endif
    };
};

enum stream_input_kind : uint8_t {
    STREAM_INPUT_OPEN,
    STREAM_INPUT_BYTES,
    STREAM_INPUT_CLOSED,
    STREAM_INPUT_IDLE,
    STREAM_INPUT_FAILED,
#if EXACT_SOCKET_STREAMS
    STREAM_INPUT_MESSAGE,
    STREAM_INPUT_REFUSED,
    STREAM_INPUT_SENT,
#endif
};
struct stream_input {
    enum stream_input_kind kind;
    union {
        // The status, and the `Content-Type` as it arrived. An open WebSocket has status
        // 101.
        struct {
            uint16_t first;
            struct slice second;
        } open;
        struct u8_list bytes;
        struct slice failed;
#if EXACT_SOCKET_STREAMS
        // One text message of a WebSocket.
        struct slice message;
        // The connection brought what no other one can repair.
        struct slice refused;
        // Whether the first message still under way has left.
        bool sent;
#endif
    };
};

struct spec {
    uint32_t on_event;
    struct u32_option on_open;
    struct u32_option on_end;
    uint32_t idle_ms;
    bool reconnect;
    bool ndjson;
};

struct data_capability_size_pair_list {
    struct data_capability_size_pair *at;
    uint32_t count, room;
};

// The messages that the host has and has not reported as sent, with the length of each.
struct sends {
    struct data_capability_size_pair_list under_way;
    size_t bytes;
};

struct connection {
    struct api_work_data_capability work;
    struct spec spec;
    struct event_decoder_decoder decoder;
    struct f64_option opened;
    // Connections in a row that carried no event.
    uint32_t tries;
#if EXACT_SOCKET_STREAMS
    struct sends sends;
#endif
};

enum stop_kind : uint8_t {
    STOP_RETIRED,
    STOP_DROPPED,
    STOP_FAILED,
};
// How reading stopped.
struct stop {
    enum stop_kind kind;
    union {
        // Another connection can repair it.
        struct slice_slice_pair_option dropped;
        struct slice_slice_pair failed;
    };
};

struct connection_list {
    struct connection *at;
    uint32_t count, room;
};

struct u64_connection_map {
    struct u64_connection_map_entry *at;
    uint32_t count, room;
};

struct stream_command_list {
    struct stream_command *at;
    uint32_t count, room;
};

struct data_capability_slice_pair_list {
    struct data_capability_slice_pair *at;
    uint32_t count, room;
};

struct events_live {
#if !EXACT_EVENT_STREAMS
    struct slice declared;
#endif
    uint64_t last;
    struct connection_list issued;
    struct u64_connection_map open;
    struct stream_command_list commands;
#if EXACT_SOCKET_STREAMS
    // Messages that no connection takes, each with its reason.
    struct data_capability_slice_pair_list refused;
#endif
};

enum core_engine_stream_record_kind : uint8_t {
    CORE_ENGINE_STREAM_RECORD_OPEN,
    CORE_ENGINE_STREAM_RECORD_JSON,
};
struct core_engine_stream_record {
    enum core_engine_stream_record_kind kind;
    union {
        struct u8_list json;
    };
};

struct size_data_capability_pair_list {
    struct size_data_capability_pair *at;
    uint32_t count, room;
};

struct data_capability_list {
    struct data_capability *at;
    uint32_t count, room;
};

struct subscriptions_shared {
    struct slice source;
    struct u8_list args;
    // The call that the provider answers. It outlives the resource that opened it.
    struct data_capability call;
    uint64_t sequence;
    struct plan_value_option latest;
    // Each resource and its ticket. One that has left stays until the next take, which tells
    // a refresh from a new reader.
    struct size_data_capability_pair_list readers;
#if EXACT_ENGINE_DEVELOPMENT
    // Readers that wait for `StreamTurn::Join` to give them the latest value.
    struct data_capability_list joined;
#endif
};

struct subscriptions_shared_list {
    struct subscriptions_shared *at;
    uint32_t count, room;
};

struct streams {
    struct subscriptions_shared_list shared;
    // Provider calls that the host has yet to cancel.
    struct u64_list ended;
};

struct autofocus {
    struct u64_option epoch;
    struct slot_id_u32_pair_set mounted;
};

// One turn's detail, beside the turn of the same index.
struct development_detail {
    // The cause omits secure text and cannot be replayed.
    bool secure_input;
    // The test id of the node the input was aimed at.
    struct slice_option target;
    // The action the node's handler for the input names.
    struct slice_option handler;
    // A change action that committed after input in the same turn.
    struct slice_option change_handler;
    // A wired control ran no action: it already showed the value, or cannot take it.
    bool skipped_action;
    // Each write's value before the turn, in the turn's order; none at launch.
    struct slice_option_list old;
    // The cause of a refused turn or a dropped command in an accepted turn.
    struct slice_option refusal;
};

// A declaration's kind, as the source map lists them. One-based `file:line:col`, using the
// source's public identity.
struct development_place {
    struct slice file;
    uint32_t line;
    uint32_t col;
};

struct locations {
    struct development_table table;
    struct component_locations_option uses;
    struct u32_set_option presentations;
};

struct u64_development_detail_map {
    struct u64_development_detail_map_entry *at;
    uint32_t count, room;
};

struct unlaid_list {
    struct unlaid *at;
    uint32_t count, room;
};

struct dev_state {
    bool authored;
    struct slice_views_view_map *views;
    struct slot_id_u32_pair_option focused;
    struct autofocus *autofocus;
    bool tracks_context;
    struct slot_id_u32_pair_option open_menu;
    // Open popovers other than menus, outermost first.
    struct slot_id_u32_pair_list open_panels;
    struct slice directory;
    struct locations *locations;
    struct source_map *map;
    struct map_declaration_slice_pair_development_place_map *declarations;
    struct slice_list files;
    struct u64_development_detail_map details;
    struct api_viewport viewport;
    // Held only by an authored test engine whose plan binds a scroll offset.
    struct slot_id_u64_option_x2_map_option scroll_requests;
    struct slice_option list_error;
    struct offline_images_images *offline_images;
    struct viewport_sizes *sizes;
    // What this test ignores and a layout step cannot measure around.
    struct unlaid_list unlaid;
};

struct offline_images_images {
    struct u64_option epoch;
    struct slot_id_u32_scene_delta_text_pair_map reported;
};

// A construct that the test ignores and that can move boxes.
struct unlaid {
    // The declarations that set it. Empty when admission names none.
    struct u32_set nodes;
    struct slice text;
};

struct viewport_sizes {
    struct u64_option epoch;
    struct slot_id_u32_pair_f64_x2_map reported;
};

struct binding {
    struct slice event;
    struct json_list args;
};

struct binding_option {
    bool some;
    struct binding value;
};

struct views_view {
    struct slice_option name;
    struct binding_option tap;
    struct binding_option down;
    struct binding_option movement;
    struct binding_option up;
};

struct opener {
    struct u32_u32_pair source;
    struct u32_u32_pair_option modal;
    size_t after;
};

// Where a dialog with `bind` is between two items. The host reports a close after the opening it
// ends, so the event can arrive when the state already holds the next item.
enum turnover : uint8_t {
    // The engine closed the dialog. Its `close` event still belongs to the item.
    TURNOVER_CLOSING,
    // The engine opened the dialog again. The host still presents the last opening.
    TURNOVER_LEAVING,
    // The host has not presented the dialog since the engine opened it.
    TURNOVER_OPENING,
};

struct opener_list {
    struct opener *at;
    uint32_t count, room;
};

struct u32_turnover_pair_list {
    struct u32_turnover_pair *at;
    uint32_t count, room;
};

struct dialog_state {
    bool selected;
    // Whether the plan has a dialog with `bind`.
    bool binds;
    struct dialog_command_list pending;
#if EXACT_INVOKERS
    struct opener_list openers;
#endif
    struct acknowledgement_dialog_command_list_pair_option in_flight;
    struct u32_list presented;
    struct u32_turnover_pair_list turnovers;
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
    bool pan_interrupted;
    struct u32_bool_pair_list invoker_shows;
    struct u64_bool_pair_option live_request;
#endif
};

struct drag_owner {
    void *value;
};

struct site {
    uint32_t node;
    uint32_t generation;
    struct slot_id slot;
};

struct drag_mount {
    struct drag_owner session;
    struct site site;
};

// Arguments evaluated for one mounted canvas in the session that owns it.
struct canvas_binding {
    uint32_t node;
    uint32_t generation;
    struct slice name;
    struct slice_list names;
    struct plan_value_list values;
};

struct sets {
    struct u32_u32_pair_set due;
    struct u32_u32_pair_set retry;
    struct u32_u32_pair_set ready;
    struct u32_u32_pair_set cleared;
    struct u64_list retirements;
#if EXACT_CANVAS_IMAGES
    struct u32_u32_pair_set mounting;
#endif
#if EXACT_APP_CALLS
    struct slice_u32_u32_pair_set_map waiting;
#endif
};

struct u32_u32_pair_record_map {
    struct u32_u32_pair_record_map_entry *at;
    uint32_t count, room;
};

struct draw_records {
    struct u32_u32_pair_record_map records;
    uint64_t observe_epoch;
    struct sets sets;
    size_t room;
    bool rescaling;
    uint64_t sequence;
};

struct record {
    struct canvas_binding inputs;
    struct draw_box_option content;
    struct draw_environment environment;
    double mounted;
    enum draw_cause cause;
    uint64_t version;
    uint64_t recorder;
    uint64_t seen;
    bool reset;
    bool pending;
#if EXACT_CANVAS_IMAGES
    bool first_draw;
#endif
    struct draw_list_option list;
    struct draw_failure_option failure;
    struct u32_list gradients;
#if EXACT_APP_CALLS
    struct slice_option waiting;
    uint64_t resource_stamp;
#endif
};

struct slice_draw_resources_resource_map {
    struct slice_draw_resources_resource_map_entry *at;
    uint32_t count, room;
};

struct draw_resources_resources {
    struct slice_slice_set_map drawers;
    struct slice_draw_resources_resource_map resources;
    uint64_t issued;
    struct u64_slice_map tickets;
    struct slice_set ready;
};

struct draw_resources_resource {
    size_t pending;
    uint64_t stamp;
};

struct scene_head {
    struct scene_header header;
    struct u32_list roots;
};

struct publication_stamp {
    uint64_t outer;
    uint64_t inner;
};

struct flight {
    struct publication_stamp stamp;
    struct acknowledgement_option scene;
};

struct core_stamp {
    size_t plan;
    struct journal_revision_dedup_stamp_pair clocks;
    uint64_t epoch;
    uint64_t turn;
    uint64_t time;
    uint32_t font;
    bool dark;
    struct u32_option accent;
    struct constraints viewport;
    struct i32_x4 insets;
};

struct core_stamp_option {
    bool some;
    struct core_stamp value;
};

struct observe_cache {
    struct slot_id_u32_u32_triple_list tracked;
    struct plan_value_option_list arg_values;
    struct core_stamp_option observed;
    bool laid_out;
};

struct surface_plan_cache {
    struct u32_list canvas_decls;
    struct u32_list_option arg_dep_slots;
};

struct drag_owner_option {
    bool some;
    struct drag_owner value;
};

struct queued_input_list {
    struct queued_input *at;
    uint32_t count, room;
};

struct readings {
    uint64_t revision;
    struct u32_set resized;
    struct u32_u64_u32_f32_f32_pair_triple_map feedback;
};

struct submit_receiver {
#if EXACT_MAC_FOCUS
    struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option focus_out;
#endif
#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
    // The listeners around the element that VoiceOver reads, from the outermost.
    struct slot_id_list access_focus;
#endif
#if EXACT_GEOMETRY_OBSERVERS
    struct readings readings;
#endif
    struct reply_epoch epoch;
    bool captured;
#if EXACT_DISPATCH_RECEIPT
    enum verdict dispatched;
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS
    struct scene_target_slot_id_pair_option pan;
#endif
#if EXACT_NATIVE && EXACT_SCROLL_DRAGS
    // The node and generation of the scroller that a finger drags.
    struct u32_u32_pair_option scroll_drag;
#endif
#if EXACT_NATIVE
    struct u64_list refused;
    bool held_text;
    struct u32_u32_u32_slice_option_triple_map composing;
#endif
};

struct surface_message_list {
    struct surface_message *at;
    uint32_t count, room;
};

struct host_command_slice_reveal_target_list {
    struct host_command_slice_reveal_target *at;
    uint32_t count, room;
};

struct host_command_list {
    struct host_command *at;
    uint32_t count, room;
};

struct acknowledgement_host_command_list_pair {
    struct acknowledgement first;
    struct host_command_list second;
};

struct acknowledgement_host_command_list_pair_option {
    bool some;
    struct acknowledgement_host_command_list_pair value;
};

struct motion_results_motion_list {
    struct motion_results_motion *at;
    uint32_t count, room;
};

// Viewport constraints, split geometry, window identity, and outbound window/surface queues.
struct window_state {
    struct constraints viewport;
#if CORE_ENGINE_DISPLAY_LIST_SEEK
    bool display_list_seek;
#endif
    struct boxed_env *env;
    bool rooted;
    bool back_to_first_tab;
    struct slice_option webpage_origin;
    struct window_intent_list intents;
    struct surface_message_list surface_messages;
    struct exact_app *app;
    uint64_t seen_auth_epoch;
    uint64_t seen_resets;
#if EXACT_ANDROID_OPEN_URL
    struct slice_list android_launches;
#endif
#if EXACT_DATA_ACTOR || !EXACT_CORE_PRODUCT
    uint64_t navigation_epoch;
#endif
    bool is_primary;
    // Single-window app-level color-scheme preference (`0=system, 1=light, 2=dark`) when not
    // attached to a shared `ExactApp` (`LLP 1258.001` D3).
    uint8_t local_app_scheme;
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    struct u64_option prevented_key;
#endif
#if EXACT_MAC_TEXT_EXPORT
    // The foreground interval of the press being dispatched, consumed by its first save.
    uint32_t export_activation;
#endif
    // Host commands in action order, before field names resolve.
    struct host_command_slice_reveal_target_list pending_host_commands;
    // Ordered resolved host commands waiting to be delivered on revision acknowledgement or
    // command-only drain.
    struct host_command_list resolved_host_commands;
#if EXACT_APPLE && EXACT_CORE_DYNAMIC
    // The last id that a reveal did not find on the screen.
    struct slice_option missed_reveal;
#endif
    struct acknowledgement_host_command_list_pair_option in_flight_host_commands;
#if EXACT_MOTION_RESULTS
    // The motions that the host has yet to answer for.
    struct motion_results_motion_list motions;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    // The mutations that wait for the host's answer to a `HostCommand::CommitRange`.
    struct data_capability_list range_commits;
#endif
    struct f32_x2_option points;
    struct i32_x4 insets;
    // The host's body font, which the session's roots are styled at.
    struct body_font body;
#if EXACT_MATERIAL_TYPE
    struct body_font_option next_font;
#endif
};

enum tier2_driver_hook_kind : uint8_t {
    TIER2_DRIVER_HOOK_OVERRIDE,
    TIER2_DRIVER_HOOK_ATTACH,
};
struct tier2_driver_hook {
    enum tier2_driver_hook_kind kind;
    union {
        struct {
            struct layout_driver *(*override)(void *context);
            void *override_context;
        };
        struct {
            struct closure_8 (*attach)(void *context);
            void *attach_context;
        };
    };
};

struct tier2_driver_hook_option {
    bool some;
    struct tier2_driver_hook value;
};

// Host measurement, layout driver hooks, style column, and host-supplied facts.
struct host_config {
    struct host_facts *facts;
    struct f32_x3 (*measure)(void *context, const struct text_request *);
    void *measure_context;
#if EXACT_HOST_APPKIT
    float *text_scale;
#endif
#if EXACT_APPLE && !EXACT_HOST_APPKIT
    // The display's pixels to a point.
    float display_scale;
#endif
#if EXACT_TIER2_TEXT
    struct tier2_driver_hook_option tier2_driver;
    struct any tier2_handle;
#endif
    // The kernel text-style table column the host selected.
    size_t column;
    struct u32_u32_f32_f32_pair_pair_map image_intrinsics;
    bool platform_dark;
#if EXACT_BUTTON_METRICS
    struct button_metrics *buttons;
#endif
#if EXACT_SWITCH_CONTROL
    struct i32_x2_option switch_size;
#endif
    bool native_button_sizing;
    struct i32_option grouped_card_floor;
    struct border_grid_option border_grid;
};

struct u64_refusal_reason_pair_list {
    struct u64_refusal_reason_pair *at;
    uint32_t count, room;
};

// Recorded turn history and refusal diagnostics.
struct turn_log {
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    // A design edit replaces scene sites but leaves the recorded state in place.
    struct passwords *passwords;
#endif
    // The turns kept, oldest first, with consecutive indices.
    struct api_turn_list turns;
    struct state_frames *frames;
    // Diagnostics by recorded turn index, in commit order.
    struct u64_refusal_reason_pair_list refused;
#if CORE_ENGINE_NAMES_ISSUERS || EXACT_ANDROID_DIAGNOSTICS
    // The refusals by the step limit that a device host has logged.
    struct slice_set limits;
#endif
    // The solver's refusal of the last resize, if one refused it.
    struct layout_refusal_key_option resize_refused;
#if CORE_ENGINE_NAMES_ISSUERS
    // Why the last measurement was refused, in a development build.
    struct slice_option measure_error;
#endif
};

// Live clock source, boot timestamp, and armed timer deadline state.
struct clock_state {
#if EXACT_ENGINE_DEVELOPMENT
    struct f64_size_pair_option seek;
#endif
    double (*clock)(void *context);
    void *clock_context;
    double boot_clock;
#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
    bool (*wall_clock)(struct host_facts *, struct f64_f64_pair *out, struct slice *error);
#endif
    struct clock_arm arm;
};

// The deltas published since the shown snapshot was last read. One is applied as it is. Several
// are applied one by one, or, in a product whose plan can create, remove or move a node after
// boot or change its route (`Publisher::fold_behind`), as the one change they make to what input
// acceptance reads: for each node and each navigation entry the last record or removal that names
// it, and the last roots. A snapshot read after a press, its reply and Back then applies one
// change, where it applied three revisions and checked each. A product whose deltas only update
// rows links no fold.
struct behind {
    // Each delta's shown part, in order.
    struct scene_revision_list parts;
};

struct snapshot_snapshot_behind_pair {
    struct snapshot_snapshot first;
    struct behind second;
};

struct publisher {
    uint64_t session;
    uint32_t generation;
    uint64_t revision;
    // The revision the host acknowledged; zero when the next is whole.
    uint64_t acknowledged;
    struct u64_option flight;
    struct snapshot_snapshot_behind_pair shown;
    // How the deltas behind the shown snapshot are applied to it.
    bool (*settle)(struct behind *, struct snapshot_snapshot *, struct slice *error);
#if EXACT_ENGINE_DEVELOPMENT
    bool input_stamp;
#endif
};

// Layout policy declared by the document's first interactive-widget binding.
enum keyboard_policy : uint8_t {
    KEYBOARD_POLICY_RESIZE_CONTENT,
    KEYBOARD_POLICY_RESIZE_VISUAL,
    KEYBOARD_POLICY_OVERLAY,
};

struct keyboard_policy_option {
    bool some;
    enum keyboard_policy value;
};

struct keyboard_policy_option_option {
    bool some;
    struct keyboard_policy_option value;
};

struct publication_sites {
    struct scene_kind_sites_site_pair_list authored;
    struct clip_unit_option clips;
#if EXACT_HOST_APPKIT || EXACT_LINUX
    struct u32_scene_kind_sites_site_pair_option_map repeated;
#endif
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_LINUX)
    struct u32_scene_kind_sites_site_pair_option_map *repeated;
#endif
    const struct column_link *columns;
#if EXACT_INLINE_ATOMS
    struct core_engine_atoms_reader *atoms;
#endif
#if EXACT_NATIVE
    const struct native_tables *native;
    struct u32_presentation_presentation_pair_list presentation;
#endif
    struct slot_id_list roots;
    bool root_font;
    bool hidden_text;
    bool stacking;
    // Tracks writes and clone copies of retained stacking inputs during development.
    uint64_t *stacking_written;
    struct plan *plan;
    struct keyboard_policy_option_option keyboard_policy;
#if CORE_ENGINE_DEVELOPMENT
    struct u32_slice_slice_triple_list unsupported_colours;
#endif
    bool back_guards;
    bool drawn_bars;
    bool uikit;
#if EXACT_DYNAMIC_SLIDER_TEXT
    bool slider_text;
#endif
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    struct looks *hovers;
#endif
#if EXACT_CANVAS_IMAGES
    bool portable_symbols;
#endif
#if EXACT_NATIVE
    bool navigation;
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    bool history_policy;
#endif
#if EXACT_NATIVE
    bool dialogs;
    bool modal_back;
#endif
#if EXACT_NATIVE && EXACT_INVOKERS
    bool invokers;
#endif
#if EXACT_NATIVE
    bool submit;
    bool native_views;
    bool field_policy;
    bool selectable_paragraphs;
#endif
    bool focus_bubbles;
#if EXACT_NATIVE
    bool hover;
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
    bool key_capture;
    bool key_release;
    struct u32_set bubbling_keys;
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    bool pointer;
#endif
    // The boxes with a corner that follows the box around, and the code for them.
    struct concentric_following_ref_slot_id_list_pair *concentric;
#if EXACT_NATIVE
    // The style whose changes alone publish only a transform: `translate`, where the plan
    // computes one. Snap points read the boxes that it moves.
    struct u16_option moves;
#endif
    struct accents *accents;
#if EXACT_NATIVE
    bool snap;
    bool snap_spacing;
    bool reorder;
    bool refresh;
#endif
};

// The rows a navigation entry is read from: each node with a back action, and each node with a
// navigation key below one, with its key and outlet, by node and by key. A visit's entry names
// the first such node in preorder whose key is the visit's, and its outlet.
struct helpers_keyed {
    struct u32_set backs;
    struct u32_u64_u32_pair_map nodes;
    struct u64_u32_set_map by_key;
};

struct u32_nav_node_map {
    struct u32_nav_node_map_entry *at;
    uint32_t count, room;
};

struct u32_nav_route_map {
    struct u32_nav_route_map_entry *at;
    uint32_t count, room;
};

// The mounted elements by the name that `sharedElement` gives them.
struct shared_names {
    struct u32_slice_map by_node;
    struct slice_u32_set_map nodes;
};

struct core_engine_navigation_navigation {
    struct u32_list column_routes;
    struct u32_nav_node_map nodes;
    struct u32_nav_route_map routes;
    struct slice_u32_set_map names;
#if EXACT_ROUTE_FLIGHTS
    struct shared_names shared;
#endif
    struct u64_set last_pushed;
    struct slice_set watched_names;
    bool drawn_bars;
    bool modal_back;
    // The plan has the two or more tab routes that a native tab bar needs.
    bool tabbed;
};

struct core_engine_navigation_navigation_option {
    bool some;
    struct core_engine_navigation_navigation value;
};

struct u32_dialog_root_map {
    struct u32_dialog_root_map_entry *at;
    uint32_t count, room;
};

// The dialogs a projection holds, kept by node so a revision updates the rows it changes.
struct dialogs {
    struct u32_dialog_root_map roots;
    struct u32_slice_map ids;
    struct slice_u32_set_map targets;
    struct u32_properties_properties_bool_pair_map parts;
#if EXACT_INVOKERS
    // The elements that offer a list as their details, by the id of the list.
    struct slice_u32_set_map offers;
#endif
#if EXACT_POPOVER_ANCHOR
    struct u32_slice_option_x2_map names;
#endif
};

// The last projection: its tables, each host node's place among their items, and the rows that
// decide its navigation entries.
struct helpers_projection {
    struct published_rows rows;
    struct scene_tables tables;
    struct helpers_keyed keyed;
    struct scene_stacking_retained_slot_id *stacking_inputs;
#if EXACT_NATIVE
    struct core_engine_navigation_navigation_option nav;
    struct dialogs dialogs;
#endif
};

struct helpers_projection_option {
    bool some;
    struct helpers_projection value;
};

struct visit_placement {
    uint64_t visit;
    uint64_t source;
    struct slot_id slot;
};

struct visit_placement_option {
    bool some;
    struct visit_placement value;
};

struct routing_entries {
    struct u64_scene_entry_slice_pair_map rows;
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    struct history *history;
#endif
    struct visit_placement_option inspector;
#if EXACT_NATIVE
    struct visit_placement_option search;
#endif
    struct u64_slot_id_pair_list undimmed;
#if EXACT_HOST_APPKIT
    struct column_rect_option inspector_column;
#endif
#if EXACT_NATIVE
    struct u64_set pushed;
#endif
};

// Opt-in virtualized list row-pair matcher callback (`LLP 1251.000`, P9). Installed only by Apple
// list constructors so `CoreEngine` never statically references
// `exact_scene::row_pairs::collect_from_revision` or looks up rows in non-list builds.
struct row_pair_config {
    struct replace_list (*collect)(const struct scene_tables *, const struct published_rows *, const struct node_numbers *, struct u32_list, const struct scene_revision *);
};

struct row_pair_config_option {
    bool some;
    struct row_pair_config value;
};

// Scene publication, node numbering, projection cache, route entries, and native chrome state.
struct publication_state {
#if EXACT_NATIVE
    struct producer scene;
#else
    struct publisher scene;
#endif
    uint32_t generation;
    // Whether the plan transforms or animates a box. The display reads its nodes only then.
    bool moves;
    // Whether the plan gives any node an opacity.
    bool fades;
    struct publication_sites sites;
    struct node_numbers numbers;
    struct helpers_projection_option last;
    // Live reader epoch used with the last publication and current scroll offsets.
    struct u64_option frame_epoch;
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT || EXACT_RANGE_FRAMES
    struct state_measured *measured;
#endif
    struct routing_entries entries;
    struct covered_covered covered;
#if EXACT_NATIVE
    struct slot_id_set covered_headers;
#endif
    struct host_publication status;
#if EXACT_NATIVE
    // The entries of the scene the producer holds as acknowledged and of the one in flight,
    // for the development counters.
    struct u64_u64_pair held;
    struct native_decision native_decision;
    bool key_receiver_installed;
    // Whether the host's scroll reports come from a gesture or its deceleration.
    bool scroll_live;
    // Whether the host applies windowed lists' placement requests, and its points per
    // physical pixel.
    struct f64_option places_lists;
    struct dialog_state dialogs;
#endif
#if !EXACT_ANDROID
    // Opt-in row-pair matcher callback installed only by Apple list sessions (`LLP 1251.000`,
    // P9).
    struct row_pair_config_option row_pairs;
#endif
};

struct slot_id_wake_holder_map {
    struct slot_id_wake_holder_map_entry *at;
    uint32_t count, room;
};

struct slot_id_chain_node_map {
    struct slot_id_chain_node_map_entry *at;
    uint32_t count, room;
};

// The holders and the result committed with them. It is never copied: a revision revises it in
// place, and one read whole builds a fresh set.
struct wake_holders {
    struct slot_id_wake_holder_map holders;
    struct slot_id_chain_node_map chain;
    size_t contributing;
    struct wakelock state;
    // The plan binds `wakelock`; a plan that binds none reads nothing here.
    bool bound;
    // The next revision must read every row: the session has just opened.
    bool cold;
    // The rows the last revision read from the delta. The delta is measured from the last
    // published scene, so a row that returns to its published value leaves it; such a row is
    // read again from the tree.
    struct slot_id_list seen;
    // The dialogs open when the holders were last judged.
    struct slice_list open;
    // Holders judged since the engine was made: the work a test can count.
    uint64_t visits;
};

// Latest desired interface orientations, in plan bit order.
struct orientation {
    uint64_t incarnation;
    uint64_t revision;
    uint8_t mask;
};

struct slot_id_orientation_holder_map {
    struct slot_id_orientation_holder_map_entry *at;
    uint32_t count, room;
};

struct slot_id_orientation_ancestor_map {
    struct slot_id_orientation_ancestor_map_entry *at;
    uint32_t count, room;
};

struct orientation_holders {
    bool bound;
    bool cold;
    struct orientation state;
    uint8_t base;
    uint8_t natural;
    uint8_t observed;
    struct slot_id_orientation_holder_map holders;
    struct slot_id_orientation_ancestor_map ancestors;
    struct slot_id_list seen;
    struct slice_list open;
    struct size_x4 excluded;
    struct u32_u8_pair_size_map constraints;
    struct u32_u8_pair_list_set conflicts;
    struct slot_id_set pending;
};

// Session call provenance, refusal log and settlement counters.
struct call_metrics {
#if CORE_ENGINE_APP_MODULES
    struct u64_content_owner_id_map activated;
#endif
#if CORE_ENGINE_NAMES_ISSUERS
    // The action whose input released each call.
    struct u64_str_id_map issuers;
#endif
#if CORE_ENGINE_APP_MODULES
    struct streams streams;
#endif
#if EXACT_LIVE_STREAMS
    struct events_live live;
#endif
    struct u64_slice_map refusals;
    bool keep_finished;
    size_t settled;
    size_t ticket_visits;
};

struct development_sites {
    struct u8_u64_pair_slice_u32_x2_pair_map entries;
    struct slice_list files;
};

struct development_sites_option {
    bool some;
    struct development_sites value;
};

// Development and origin-provenance inspection state.
struct inspection_state {
    struct development_sites_option sites;
#if EXACT_ENGINE_DEVELOPMENT
    struct dev_state *dev;
#endif
};

// `DATA` is the product's source selection, fixed at compile time: a product without sources
// instantiates no source, fetch or reply code through any entry. `EDITS` is whether the plan can
// create, remove or move a node after boot or change its route (it has a region or a router,
// `edits`): a product without links no structural revision builder and no index of keyed rows,
// and publishes rows updated in place alone from the delta. `ROUTES` is whether the plan declares
// a router (`routes`): a product without links no route code, whatever regions it has.
struct core_engine_core_engine {
    // The compiler publication. After a design edit, string IDs held by the running session
    // must be resolved in that session's own plan.
    struct plan *plan;
    // The plan as construction admitted it, with the links of the product. Open boots it.
    struct boot_admitted admitted;
    struct state_session_option session;
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    // This window's handle on the store its app shares.
    struct shared_settings_shared *shared_settings;
#endif
#if CORE_ENGINE_TYPED_DRAG
    struct drag_owner_option drag_owner;
#endif
    // The release queue of a session a launch booted and the routes table refused.
    bool (*closed)(void *context);
    void *closed_context;
    // True once `retire_step` has begun closing this engine.
    bool retired;
    struct slice url;
    struct queued_input_list queue;
#if EXACT_BACK_FENCE_ACTIVE
    struct u64_u64_u64_option_pair_list_pair back_fences;
#endif
    struct submit_receiver receiver;
    struct reply_epoch_option reply_epoch;
    struct window_state window;
    struct host_config host;
    struct turn_log log;
    struct clock_state timing;
    struct publication_state view;
    struct kept_store *kept;
#if CORE_ENGINE_SSR
    // Why the last reply that was delivered gave no value.
    struct core_data_failure_option reply_failure;
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    // The mounted wake holders and the result committed with them (LLP 1172.008.001).
    struct wake_holders wake;
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    struct orientation_holders orientation;
#endif
    struct call_metrics calls;
    struct inspection_state inspect;
};

struct scene_head_option {
    bool some;
    struct scene_head value;
};

struct publication_stamp_option {
    bool some;
    struct publication_stamp value;
};

struct flight_option {
    bool some;
    struct flight value;
};

struct core_drawing {
    struct core_engine_core_engine core;
    struct slice_set drawers;
    struct draw_incarnation incarnation;
    double scale;
    struct u32_option platform_accent;
    struct draw_records draws;
    struct scene_head_option scene;
    uint64_t issued;
    struct publication_stamp_option shown;
#if EXACT_NATIVE
    struct publication_stamp_option previous;
#endif
    struct flight_option flight;
    bool whole;
#if EXACT_APP_CALLS
    struct draw_resources_resources resources;
#endif
    struct surface_plan_cache surface_cache;
    struct observe_cache observe;
};

// A live read's reply, from its arrival until the next ask is scheduled.
struct feeds_reading {
    struct core_data_target target;
    // The bytes of a 2xx answer.
    struct u8_list_option body;
    struct slice_option tag;
    bool quiet;
    // The next ask can meet a different outcome.
    bool passing;
    bool changed;
};

struct option_group_list {
    struct option_group *at;
    uint32_t count, room;
};

struct desktop_choices {
    struct field_choice_list options;
    struct size_option selected;
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS
    // The groups that hold options, in their order.
    struct option_group_list groups;
#endif
};

struct option_group {
    struct slice label;
    struct size_range options;
};

enum menu_row_kind : uint8_t {
    MENU_ROW_HEADING,
    MENU_ROW_GROUP_END,
    MENU_ROW_OPTION,
};
// A row of a menu that has no sections of its own.
struct menu_row {
    enum menu_row_kind kind;
    union {
        struct slice heading;
        struct {
            size_t first;
            const struct field_choice *second;
        } option;
    };
};

enum form_state_kind : uint8_t {
    FORM_STATE_TOGGLE,
    FORM_STATE_RANGE,
};
struct form_state {
    enum form_state_kind kind;
    union {
        struct {
            bool checked;
            bool mixed;
        } toggle;
        struct {
            double value;
            double min;
            double max;
            struct f64_option step;
        } range;
    };
};

// Ordered host command delivered after revision apply (`LLP 1258.001` D3). A field name becomes a
// node only after the turn has projected its scene.
struct share_request_slice {
    struct u32_option origin;
    struct slice title;
    struct slice text;
    struct slice_option url;
    struct slice_list pictures;
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
    struct slice html;
#endif
};

// Ordered host command delivered after revision apply (`LLP 1258.001` D3). A field name becomes a
// node only after the turn has projected its scene.
struct share_request_u32 {
    struct u32_option origin;
    struct slice title;
    struct slice text;
    struct slice_option url;
    struct u32_list pictures;
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
    struct slice html;
#endif
};

enum replacement_selection : uint8_t {
    REPLACEMENT_SELECTION_PRESERVE = 0,
    REPLACEMENT_SELECTION_SELECT = 1,
    REPLACEMENT_SELECTION_START = 2,
    REPLACEMENT_SELECTION_END = 3,
};

struct host_commands_text_replacement {
    struct slice text;
    struct u32_x2_option range;
    enum replacement_selection selection;
};

enum frame_command_kind : uint8_t {
    FRAME_COMMAND_RELOAD,
#if EXACT_ANDROID_FRAMES
    FRAME_COMMAND_NAVIGATE,
    FRAME_COMMAND_TRAVERSE,
    FRAME_COMMAND_STOP,
    FRAME_COMMAND_REPLY,
#endif
#if EXACT_DOCUMENT_COMMANDS
    FRAME_COMMAND_POST,
    FRAME_COMMAND_FIND,
#endif
};
// What an action asks of the page in an `iframe` (LLP 1020.002 D3).
struct frame_command {
    enum frame_command_kind kind;
    union {
#if EXACT_ANDROID_FRAMES
        struct slice navigate;
        int32_t traverse;
        // The answer to a message, by the number that the page host gave it.
        struct {
            int32_t first;
            struct slice second;
        } reply;
#endif
#if EXACT_DOCUMENT_COMMANDS
        // A text for a document of the app (LLP 1253.002 D4).
        struct slice post;
#endif
    };
};

enum reveal_target_kind : uint8_t {
    REVEAL_TARGET_ELEMENT,
    REVEAL_TARGET_ROW,
};
struct reveal_target {
    enum reveal_target_kind kind;
    union {
        struct slice element;
        struct slot_id row;
    };
};

enum reveal_position_kind : uint8_t {
    REVEAL_POSITION_ALIGN,
    REVEAL_POSITION_OFFSET,
};
struct reveal_position {
    enum reveal_position_kind kind;
    union {
        struct {
            uint8_t block;
            uint8_t inline_;
            bool smooth;
        } align;
        uint32_t offset;
    };
};

// What the host is told about a reveal's target before it starts.
enum ticket_target : uint8_t {
    TICKET_TARGET_SHOWN = 0,
    // No reveal follows.
    TICKET_TARGET_MISSING = 1,
};

enum host_command_slice_reveal_target_kind : uint8_t {
    HOST_COMMAND_SLICE_REVEAL_TARGET_SET_SCHEME,
    HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS,
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
    HOST_COMMAND_SLICE_REVEAL_TARGET_FRAME,
#endif
    HOST_COMMAND_SLICE_REVEAL_TARGET_SELECT_TEXT,
    HOST_COMMAND_SLICE_REVEAL_TARGET_REPLACE_TEXT,
    HOST_COMMAND_SLICE_REVEAL_TARGET_FORMAT,
    HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE,
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    HOST_COMMAND_SLICE_REVEAL_TARGET_COMMIT_RANGE,
#endif
    HOST_COMMAND_SLICE_REVEAL_TARGET_REMOVE_ALL_RANGES,
    HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR,
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_BEFORE_MODAL,
#endif
#if EXACT_FIELD_COMMANDS
    HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_FIELD,
#endif
    HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS_WINDOW,
    HOST_COMMAND_SLICE_REVEAL_TARGET_HIDE_WINDOW,
    HOST_COMMAND_SLICE_REVEAL_TARGET_CLOSE_WINDOW,
    HOST_COMMAND_SLICE_REVEAL_TARGET_SET_WINDOW_OPACITY,
    HOST_COMMAND_SLICE_REVEAL_TARGET_SET_PAGE_ZOOM,
    HOST_COMMAND_SLICE_REVEAL_TARGET_FULLSCREEN,
    HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_INSETS,
    HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL,
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_TICKET,
#endif
    HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE,
    HOST_COMMAND_SLICE_REVEAL_TARGET_SCROLL_BY,
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    HOST_COMMAND_SLICE_REVEAL_TARGET_SEEK_MEDIA,
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    HOST_COMMAND_SLICE_REVEAL_TARGET_FLOAT_VIDEO,
#endif
    HOST_COMMAND_SLICE_REVEAL_TARGET_OPEN_URL,
#if EXACT_MAC_TEXT_EXPORT
    HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_EXPORT,
#endif
#if EXACT_MOTION_TRANSACTION
    HOST_COMMAND_SLICE_REVEAL_TARGET_STILL_TRANSITIONS,
#endif
#if EXACT_MOTION_RESULTS
    HOST_COMMAND_SLICE_REVEAL_TARGET_AWAIT_MOTION,
#endif
};
struct host_command_slice_reveal_target {
    enum host_command_slice_reveal_target_kind kind;
    union {
        uint8_t set_scheme;
        struct slice focus;
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
        struct {
            struct slice first;
            struct frame_command second;
        } frame;
#endif
        struct slice select_text;
        struct {
            struct slice first;
            struct host_commands_text_replacement *second;
        } replace_text;
        // A Markdown command and its argument, for the selection of the named editor.
        struct {
            struct slice first;
            struct slice_x2 *second;
        } format;
        struct {
            struct slice first;
            struct text_range *second;
        } text_range;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
        struct range_commit *commit_range;
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
        // The next modal in the same action must see the editor resigned.
        struct slice blur_before_modal;
#endif
#if EXACT_FIELD_COMMANDS
        struct slice blur_field;
#endif
        uint32_t set_window_opacity;
        uint64_t set_page_zoom;
        // The window enters or leaves full screen.
        bool fullscreen;
        // Top, right, bottom and left in layout units for the following aligned reveal.
        struct {
            struct reveal_target first;
            struct i32_x4 second;
        } reveal_insets;
        struct {
            struct reveal_target first;
            struct reveal_position second;
        } reveal;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        struct {
            uint32_t first;
            enum ticket_target second;
        } reveal_ticket;
#endif
        // A refused request still occupies its place in the ordered drain.
        struct share_request_slice *share;
        // Named scroll view and signed x/y distances as finite float bits.
        struct {
            struct slice first;
            struct u32_x2 second;
        } scroll_by;
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
        // The `id` of an audio or a video and the bits of a finite second.
        struct {
            struct slice first;
            uint64_t second;
        } seek_media;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
        // The `id` of a video to float above other apps, or none to close the floating
        // window.
        struct slice_option float_video;
#endif
        // The authored URL. The host checks it, since only the host knows its schemes.
        struct slice open_url;
#if EXACT_MAC_TEXT_EXPORT
        // The focus interval of the press, then the file's name, a NUL and the command's
        // `id`, and the text.
        struct {
            uint32_t first;
            struct slice_slice_pair *second;
        } text_export;
#endif
#if EXACT_MOTION_RESULTS
        // Answer this ticket when the motions that the carrying revision starts on the
        // element have ended. Node 0 names no element, so nothing moves.
        struct {
            uint32_t first;
            struct slice second;
        } await_motion;
#endif
    };
};

enum host_command_kind : uint8_t {
    HOST_COMMAND_SET_SCHEME,
    HOST_COMMAND_FOCUS,
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
    HOST_COMMAND_FRAME,
#endif
    HOST_COMMAND_SELECT_TEXT,
    HOST_COMMAND_REPLACE_TEXT,
    HOST_COMMAND_FORMAT,
    HOST_COMMAND_TEXT_RANGE,
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    HOST_COMMAND_COMMIT_RANGE,
#endif
    HOST_COMMAND_REMOVE_ALL_RANGES,
    HOST_COMMAND_BLUR,
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    HOST_COMMAND_BLUR_BEFORE_MODAL,
#endif
#if EXACT_FIELD_COMMANDS
    HOST_COMMAND_BLUR_FIELD,
#endif
    HOST_COMMAND_FOCUS_WINDOW,
    HOST_COMMAND_HIDE_WINDOW,
    HOST_COMMAND_CLOSE_WINDOW,
    HOST_COMMAND_SET_WINDOW_OPACITY,
    HOST_COMMAND_SET_PAGE_ZOOM,
    HOST_COMMAND_FULLSCREEN,
    HOST_COMMAND_REVEAL_INSETS,
    HOST_COMMAND_REVEAL,
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    HOST_COMMAND_REVEAL_TICKET,
#endif
    HOST_COMMAND_SHARE,
    HOST_COMMAND_SCROLL_BY,
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    HOST_COMMAND_SEEK_MEDIA,
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    HOST_COMMAND_FLOAT_VIDEO,
#endif
    HOST_COMMAND_OPEN_URL,
#if EXACT_MAC_TEXT_EXPORT
    HOST_COMMAND_TEXT_EXPORT,
#endif
#if EXACT_MOTION_TRANSACTION
    HOST_COMMAND_STILL_TRANSITIONS,
#endif
#if EXACT_MOTION_RESULTS
    HOST_COMMAND_AWAIT_MOTION,
#endif
};
struct host_command {
    enum host_command_kind kind;
    union {
        uint8_t set_scheme;
        uint32_t focus;
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
        struct {
            uint32_t first;
            struct frame_command second;
        } frame;
#endif
        uint32_t select_text;
        struct {
            uint32_t first;
            struct host_commands_text_replacement *second;
        } replace_text;
        // A Markdown command and its argument, for the selection of the named editor.
        struct {
            uint32_t first;
            struct slice_x2 *second;
        } format;
        struct {
            uint32_t first;
            struct text_range *second;
        } text_range;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
        struct range_commit *commit_range;
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
        // The next modal in the same action must see the editor resigned.
        uint32_t blur_before_modal;
#endif
#if EXACT_FIELD_COMMANDS
        uint32_t blur_field;
#endif
        uint32_t set_window_opacity;
        uint64_t set_page_zoom;
        // The window enters or leaves full screen.
        bool fullscreen;
        // Top, right, bottom and left in layout units for the following aligned reveal.
        struct {
            uint32_t first;
            struct i32_x4 second;
        } reveal_insets;
        struct {
            uint32_t first;
            struct reveal_position second;
        } reveal;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        struct {
            uint32_t first;
            enum ticket_target second;
        } reveal_ticket;
#endif
        // A refused request still occupies its place in the ordered drain.
        struct share_request_u32 *share;
        // Named scroll view and signed x/y distances as finite float bits.
        struct {
            uint32_t first;
            struct u32_x2 second;
        } scroll_by;
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
        // The `id` of an audio or a video and the bits of a finite second.
        struct {
            uint32_t first;
            uint64_t second;
        } seek_media;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
        // The `id` of a video to float above other apps, or none to close the floating
        // window.
        struct u32_option float_video;
#endif
        // The authored URL. The host checks it, since only the host knows its schemes.
        struct slice open_url;
#if EXACT_MAC_TEXT_EXPORT
        // The focus interval of the press, then the file's name, a NUL and the command's
        // `id`, and the text.
        struct {
            uint32_t first;
            struct slice_slice_pair *second;
        } text_export;
#endif
#if EXACT_MOTION_RESULTS
        // Answer this ticket when the motions that the carrying revision starts on the
        // element have ended. Node 0 names no element, so nothing moves.
        struct {
            uint32_t first;
            uint32_t second;
        } await_motion;
#endif
    };
};

struct text_range {
    struct u32_x2 offsets;
    enum range_mode mode;
    uint32_t generation;
    uint64_t revision;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    uint32_t ticket;
#endif
};

struct command_target {
    uint32_t node;
    struct slot_id slot;
    bool unique;
};

enum secure_edit : uint8_t {
    SECURE_EDIT_TEXT,
    SECURE_EDIT_COMPOUND,
};

enum back_guard_kind : uint8_t {
    BACK_GUARD_DISABLED,
    BACK_GUARD_PRESS,
#if EXACT_NATIVE && EXACT_INVOKERS
    BACK_GUARD_MODAL,
#endif
};
struct back_guard {
    enum back_guard_kind kind;
    union {
        struct slot_id press;
#if EXACT_NATIVE && EXACT_INVOKERS
        struct {
            struct u32_u32_pair source;
            struct u32_u32_pair target;
        } modal;
#endif
    };
};

// A field that can be a password field, and the root state that it shows.
struct password {
    uint32_t declaration;
    // The app cannot turn it into a plain field.
    bool fixed;
    uint32_t slot;
    // The record fields between the slot and the text.
    struct size_list path;
};

struct secure_edit_option {
    bool some;
    enum secure_edit value;
};

struct password_list {
    struct password *at;
    uint32_t count, room;
};

struct passwords {
    struct secure_edit_option edit;
#if EXACT_ENGINE_DEVELOPMENT
    // A text edit may leave public members of a record unchanged.
    struct slice_slice_pair_list records;
    // Remember which strings in each slot were hidden, even after forget_turns.
    struct slice_u64_set_map masked;
#endif
    struct password_list fields;
    // Whole strings in the record's spelling, including values a handler replaced.
    struct slice_list texts;
    bool recording;
};

// Only Core sees every committed stack change. The last location ahead is the next Forward
// destination, including after a multi-visit pop.
struct history {
    struct u64_slice_pair_list stack;
    struct slice_list ahead;
    struct scene_target_u32_pair_option active;
};

struct windows_asked_list {
    struct windows_asked *at;
    uint32_t count, room;
};

// Clock batches project each turn immediately but issue window intents together.
struct window_commit {
    bool routed;
    bool reset;
    struct windows_asked_list asked;
};

enum windows_asked_kind : uint8_t {
    WINDOWS_ASKED_OPEN,
    WINDOWS_ASKED_CLOSE,
};
// What an action asked of its windows, in the order of its calls.
struct windows_asked {
    enum windows_asked_kind kind;
    union {
        struct {
            struct slice first;
            struct slice_option second;
            bool third;
        } open;
    };
};

struct scroll_outcome {
    struct api_scroll_position position;
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
    struct u32_bool_pair_option scrollend;
#endif
};

enum along_kind : uint8_t {
    ALONG_COLUMN,
    ALONG_ROW,
};
// The axis of a scroll action. `left` marks content that continues to the left of its start.
struct along {
    enum along_kind kind;
    union {
        struct {
            bool left;
        } row;
    };
};

enum http_owner_kind : uint8_t {
    HTTP_OWNER_RESOURCE,
    HTTP_OWNER_MUTATION,
};
// The source declared by the live owner of a one-shot HTTP capability.
struct http_owner {
    enum http_owner_kind kind;
    union {
        struct slice resource;
        struct slice mutation;
    };
};

enum native_delivery : uint8_t {
    NATIVE_DELIVERY_ORDINARY,
    // Ends a use of a control that took input when this was posted.
    NATIVE_DELIVERY_FINISH,
    // A later opening of the bound dialog reached the screen first.
    NATIVE_DELIVERY_RETIRED_CLOSE,
};

struct queued_input {
    struct f64_option arrival_ms;
    struct api_event event;
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    bool secure;
#endif
    bool captured;
#if EXACT_NATIVE
    enum native_delivery delivery;
#endif
    struct armed_deadline_f64_pair_option wake;
    struct arrival_option arrival;
    struct posted_order order;
};

// What a host supplies at construction: its viewport, the styled text measurement the platform
// engine also receives, and the kernel text-style column its platform shows.
struct host_inputs {
    struct api_viewport viewport;
    struct styled_platform *platform;
    enum metrics_column column;
};

struct motion_results_motion {
    uint32_t ticket;
    uint32_t node;
    uint32_t generation;
    // The last later revision that changed the element.
    uint64_t changed;
};

// Whether a revision writes or removes a row of `node`.
struct rewrites {
    const struct scene_revision *revision;
    uint32_t node;
    bool found;
};

struct dialog_root {
    struct scene_delta_text_option id;
    struct slice_option label;
    uint32_t kind;
    bool accepts_modal;
    uint32_t closes;
    struct slice detents;
    uint32_t grabber;
#if EXACT_POPOVER_SIDE
    uint32_t side;
#endif
    bool popover;
};

struct dialog_root_option {
    bool some;
    struct dialog_root value;
};

// The dialog facts a node contributes: whether it is a dialog's root, its id where an authored
// close command can name it, and its authored part columns.
struct dialog_entry {
    struct dialog_root_option root;
    struct slice_option id;
    struct properties_properties_bool_pair_option part;
#if EXACT_POPOVER_ANCHOR
    struct slice_option_x2_option names;
#endif
};

// The nodes of a term's `dt`s and of the `dd`s that describe it.
struct details_group {
    struct slice_list terms;
    struct slice_list descriptions;
};

struct nav_props {
    uint32_t facts;
    struct slice_option name;
    bool bottom_toolbar;
    bool search_control;
    bool scopes_on_entry;
    uint32_t button_role;
    bool scrolls;
    bool implicit_background;
    bool disabled;
    bool readout_kind;
    bool leading_title;
    struct slice_option symbol;
};

struct nav_node {
    struct nav_props props;
    struct u32_list children;
};

struct nav_route {
    uint32_t node;
    struct u64_option key;
    struct slice_option back;
    uint32_t mode;
    struct slice_option scroll_selector;
    struct slice_option source_selector;
};

struct nav_route_option {
    bool some;
    struct nav_route value;
};

struct nav_update {
    struct nav_props props;
    struct u32_list_option children;
    struct nav_route_option route;
#if EXACT_ROUTE_FLIGHTS
    struct slice_option shared;
#endif
};

struct route_tree {
    struct u32_nav_node_map first;
    struct slice_option second;
};

struct menus_menus {
    struct u32_set panels;
    struct u32_u32_map openers;
    struct u32_set actions;
    // Rows that open a dialog.
    struct u32_set dialogs;
    // Buttons that act on a tap and open their menu on a hold.
    struct u32_u32_map holds;
    // The menus of a navigation entry.
    struct u32_option_slice_u32_option_map_map entries;
};

enum orientation_request_kind : uint8_t {
    ORIENTATION_REQUEST_FIXED,
    ORIENTATION_REQUEST_NATURAL,
    ORIENTATION_REQUEST_CURRENT,
};
struct orientation_request {
    enum orientation_request_kind kind;
    union {
        uint8_t fixed;
    };
};

struct orientation_link {
    struct slot_id_option parent;
    bool hidden;
    bool modal;
};

struct orientation_ancestor {
    struct orientation_link link;
    struct slot_id_set holders;
};

enum activation_form : uint8_t {
    ACTIVATION_HIDDEN,
    ACTIVATION_MODAL,
    ACTIVATION_PENDING,
    ACTIVATION_MASK,
};
struct activation {
    enum activation_form kind;
    union {
        uint8_t mask;
    };
};

struct orientation_holder {
    uint32_t mount;
    uint32_t site;
    struct orientation_request request;
    struct activation active;
    struct slot_id_list chain;
};

// The code of a plan that keeps such roles, and the nodes that show one.
struct accents {
    struct u32_x2_accent_use_pair_option (*pairs)(const struct plan *, uint8_t);
    // The declarations that set `accent-color`, in order.
    struct u32_list scopes;
    // Each slot with a colour that follows an accent, and the node in it.
    struct u32_slot_id_map shown;
};

// A row with pairs in the place of its roles.
struct accented {
    struct text_node row;
    struct u32_x2 ink;
};

enum structure_part_kind : uint8_t {
    STRUCTURE_PART_HELD,
    STRUCTURE_PART_FRESH,
};
// Where an item of a splice's new run comes from.
struct structure_part {
    enum structure_part_kind kind;
    union {
        // Held items, a moved child's whole subtree.
        struct size_range held;
        // Adjacent created subtrees in the new preorder.
        struct size_range fresh;
    };
};

struct structure_part_list {
    struct structure_part *at;
    uint32_t count, room;
};

// One parent's run of changed children: the held items it replaces and its new parts.
struct structure_splice {
    size_t at;
    size_t end;
    // The parent's depth: of two splices at one place, the deeper parent's comes first.
    size_t depth;
    struct structure_part_list parts;
    // Each held part's range and its offset in the new run, by range.
    struct size_size_size_triple_list held;
};

struct size_size_structure_slot_list_triple_list {
    struct size_size_structure_slot_list_triple *at;
    uint32_t count, room;
};

// One changed parent: its place, its new child order, and its run of changed children.
struct structure_run {
    struct slot_id x;
    size_t ix;
    size_t depth;
    struct slot_id_list ids;
    struct u32_list_option staged_children;
    // Its splices: each gap between two children that stay, with its parts.
    struct size_size_structure_slot_list_triple_list splices;
};

enum structure_slot_kind : uint8_t {
    STRUCTURE_SLOT_HELD,
    STRUCTURE_SLOT_CREATED,
    STRUCTURE_SLOT_FRESH,
};
// A part of a run before its created children are projected.
struct structure_slot {
    enum structure_slot_kind kind;
    union {
        struct size_range held;
        struct slot_id created;
        struct size_range fresh;
    };
};

struct structure_fresh {
    struct slot_id id;
    struct scene_item item;
};

struct structure_splice_list {
    struct structure_splice *at;
    uint32_t count, room;
};

struct structure_fresh_list {
    struct structure_fresh *at;
    uint32_t count, room;
};

struct u32_nav_update_pair_list {
    struct u32_nav_update_pair *at;
    uint32_t count, room;
};

struct u32_dialog_entry_pair_list {
    struct u32_dialog_entry_pair *at;
    uint32_t count, room;
};

// A structural revision's rows, held beside the last projection until it is published.
struct structure_built {
    struct staged_numbers numbers;
    struct structure_splice_list splices;
    struct structure_fresh_list fresh;
    // Created nodes have distinct numbers. Project them into shared tables just as a whole
    // walk does.
    struct scene_sides *fresh_rows;
    // Each rebuilt held node: its place, number, record, and optional new child list.
    struct size_u32_scene_node_u32_list_option_tuple_list rebuilt;
    // Side-row removals emitted while rebuilding held nodes, applied on install.
    struct removal_list rebuilt_removals;
    // Each removed node's place, number and record key.
    struct size_u32_u64_triple_list removed;
    struct u64_scene_entry_slice_pair_map entries;
    // Each node that becomes, stays or stops being a keyed node below an outlet.
    struct u32_u64_u32_pair_option_map keyed;
    // Each created or removed node with a back action.
    struct u32_bool_pair_list backs;
    // The held records the revision carries, each with its place.
    struct size_scene_item_pair_list items;
    struct scene_sides rows;
    struct removal_list removals;
    // Every held range a splice's run keeps, by its old place: start, end, the splice and the
    // range's offset in that splice's run.
    struct size_size_size_size_tuple_list held;
#if EXACT_NATIVE
    struct u32_nav_update_pair_list nav_updates;
    bool nav_unchanged;
    struct u32_dialog_entry_pair_list dialog_updates;
    bool has_dialogs;
    // All menus of rebuilt and new nodes, including those unchanged on the wire.
    struct context_menu_list_option staged_menus;
    struct native_tables_option links;
    // Whether a reorder list reads one of the changed rows.
    bool list_changed;
#endif
};

// The rows the pending delta rebuilds, held beside the last projection until the revision they
// make is published.
struct helpers_staged {
#if EXACT_NATIVE
    struct u32_dialog_entry_pair_list dialog_updates;
#endif
    struct slot_id_stacking_inputs_pair_list stacking_updates;
    // The records that changed, in preorder, with their children.
    struct size_scene_item_pair_list items;
    struct scene_sides rows;
    struct removal_list removals;
};

// What a revision carries beyond the roots.
struct publisher_change {
    struct scene_item_ref_list items;
    struct scene_sides rows;
    struct removal_list removals;
};

// A replacement that the host carries out only while the editor still holds the range's text.
struct range_commit {
    uint64_t ticket;
    // The node, its mounted editor and the count of edits, as the host named them.
    struct u32_x3 text;
    struct u32_x2 offsets;
    // `None` only checks the range.
    struct slice_option replacement;
};

struct action_refusal {
    struct u32_option action;
    struct action_fault_u32_event_error_trap error;
    bool retry;
#if CORE_ENGINE_DEVELOPMENT
    struct slice_option detail;
#endif
};

enum refusal_reason_kind : uint8_t {
    REFUSAL_REASON_NAMED,
    REFUSAL_REASON_MESSAGE,
    REFUSAL_REASON_ACTION,
};
struct refusal_reason {
    enum refusal_reason_kind kind;
    union {
        struct slice named;
        struct slice message;
        struct action_refusal action;
    };
};

enum list_destination_kind : uint8_t {
    LIST_DESTINATION_PENDING,
    LIST_DESTINATION_CONTROL,
    LIST_DESTINATION_REVEAL,
    LIST_DESTINATION_HEADING,
};
struct list_destination {
    enum list_destination_kind kind;
    union {
        struct scene_target control;
        struct {
            struct scene_target first;
            double second;
        } reveal;
        struct scene_target heading;
    };
};

struct section_row {
    struct slot_id row;
    struct slot_id grip;
    struct slice key;
    bool disabled;
};

enum reorder_part_kind : uint8_t {
    REORDER_PART_LIST,
    REORDER_PART_ROW,
    REORDER_PART_HANDLE,
};
struct reorder_part {
    enum reorder_part_kind kind;
    union {
        struct {
            uint32_t node;
            uint32_t count;
            float first_y;
            struct slice id;
            struct slice group;
        } list;
        struct {
            uint32_t node;
            uint32_t list;
            uint32_t index;
            struct slice key;
        } row;
        struct {
            uint32_t node;
            uint32_t list;
            uint32_t row;
            bool disabled;
            struct slice id;
        } handle;
    };
};

// The list owns the item key. Each descendant's collection key includes its declaration path and
// any nested occurrences (LLP 1172.002 E4).
struct list_anchor {
    struct slot_id list;
    struct keyed_scalar_list path;
    struct slice_option item;
};

// What hides a node's subtree beside its own display: the route entries hidden now, read once a
// revision, and the dialogs open.
struct screen_shown {
    struct u64_set_option routes;
    struct slice_list open;
};

// One window's handle on the store its app shares.
struct shared_settings_shared {
    struct root_settings *store;
    struct exact_app *app;
    uint64_t session;
    // The epoch this window has read the other windows' saves up to.
    uint64_t seen;
    // Slots this window is taking from the store. Their turn saves nothing.
    struct u32_list adopting;
    // This window took a value, and its host has not heard of it yet.
    bool adopted;
};

enum core_engine_sounds_op_kind : uint8_t {
    CORE_ENGINE_SOUNDS_OP_PLAY,
    CORE_ENGINE_SOUNDS_OP_SET,
    CORE_ENGINE_SOUNDS_OP_END,
    CORE_ENGINE_SOUNDS_OP_DROPPED,
};
struct core_engine_sounds_op {
    enum core_engine_sounds_op_kind kind;
    union {
        struct {
            uint64_t id;
            struct slice src;
            double at;
            double gain;
            double rate;
            double pan;
            // Repeat the clip without a gap until `Op::End`.
            bool looped;
        } play;
        struct {
            uint64_t id;
            struct f64_option gain;
            struct f64_option rate;
            struct f64_option pan;
            double ramp;
        } set;
        struct {
            uint64_t id;
            double at;
        } end;
        struct slice dropped;
    };
};

struct voice_list {
    struct voice *at;
    uint32_t count, room;
};

struct voices {
    uint64_t next;
    struct voice_list voices;
};

struct voice {
    uint64_t id;
    struct slice group;
    double start;
    double cut;
    double anchor;
    double left;
    double from;
    double rate;
    double ramp;
    // The visit whose end is also the end of this loop.
    struct u64_option page;
};

// Boxed layout environment and fold state owned by `WindowState` (`LLP 1245.000` S1). Allocated
// lazily on non-default regions/fold/keyboard so `apps/hello` pays `+0 B`.
struct boxed_env {
    struct native_snapshot_option chain;
    bool keyboard_reported;
    float announced_keyboard;
    uint32_t preferences;
    struct env_layout_env env;
    float font;
};

// Opt-in kept-answers state for plans declaring `keep` resources (`LLP 1240.002` D4, `LLP
// 1240.004` D2). Boxed lazily inside `CoreEngine` so non-`keep` plans allocate zero bytes (`P9`).
struct kept_store {
    struct kept_image image;
    bool dirty;
    struct size_kept_measured_map sizes;
    // Outbound non-forced launch refresh tickets carrying `If-None-Match` /
    // `If-Modified-Since` derived from `image`, mapped to `(res_idx, expected_request_key)`.
    struct u64_size_u8_x32_pair_map conditional;
};

// What an app that runs with the display's frames keeps. No other app allocates it.
struct state_frames {
    // The display's frame interval, or zero while no display paces the frame timers.
    double interval_ms;
    // The values that each kept clock turn wrote, by turn index. They become text only for a
    // reader: an app that moves a long list each frame records it each frame.
    struct u64_u32_plan_value_pair_list_pair_list held;
};

// What a host reports for actions to measure, made by its first report.
struct state_measured {
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    // How far the host's own bars reach over each scroller: top, right, bottom, left.
    struct slot_id_u32_f32_x4_pair_map insets;
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    struct f64_x4_option (*ranges)(void *context, struct u32_x2, struct u32_x2);
    void *ranges_context;
#endif
#if !(EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT || EXACT_RANGE_FRAMES)
    char unused;
#endif
};

// The pending core delta, classified for the revision builders.
struct pending_projection {
    struct pending_change_option change;
    bool structural;
    // Whether the stacking inputs of every node that a structural change keeps stand.
    bool stand;
    // The stacking inputs of the created nodes, where the change also keeps the paint order.
    struct slot_id_stacking_inputs_pair_list_option stacking;
#if EXACT_NATIVE
    // The transforms of the nodes that only moved.
    struct scene_sides moves;
#endif
};

enum external_href_outcome_kind : uint8_t {
    EXTERNAL_HREF_OUTCOME_EXTERNAL,
    EXTERNAL_HREF_OUTCOME_BLOCKED,
    EXTERNAL_HREF_OUTCOME_NOT_EXTERNAL,
};
// Classification of a shown press target against live session state for external `href` dispatch.
struct external_href_outcome {
    enum external_href_outcome_kind kind;
    union {
        // Target is live, interactive, and carries an external `href` destination.
        struct slice external;
    };
};

struct tab_spec {
    uint32_t node;
    struct slice title;
    struct slice symbol;
    struct slice badge;
    bool selected;
    bool disabled;
    bool is_search;
    bool untitled;
    bool inert;
#if EXACT_TAB_IMAGES
    struct u32_option image;
#endif
};

struct terminal_menus_occurrence {
    uint32_t node;
    uint32_t generation;
    // The first visit is zero. A node of the window has none.
    struct u64_option visit;
    struct u32_option surface;
};

struct terminal_height_binding {
    struct terminal_menus_occurrence handle;
    struct terminal_menus_occurrence owner;
    struct slice_option transition;
    struct slot_id slot;
    struct slot_id handle_slot;
    uint32_t site;
};

struct popover {
    uint32_t site;
    struct slice_option target;
    bool hide;
    enum position_area area;
    // The box that `position-anchor` names.
    struct u32_option anchor;
};

struct terminal_menus_binding {
    struct terminal_menus_occurrence opener;
    struct terminal_menus_occurrence root;
    enum position_area area;
    bool rtl;
    bool hide;
    // Where a context menu was asked for, in the window: x, y, width and height.
    struct i32_x4_option anchor;
    struct slice name;
    uint32_t site;
    struct u32_option parent;
    struct slice label;
};

struct terminal_menus_binding_list {
    struct terminal_menus_binding *at;
    uint32_t count, room;
};

struct terminal_menus_menus {
    struct terminal_menus_binding_list stack;
    uint64_t serial;
    // The open `interestfor` hint. It takes no input and is not part of the stack. Boxed, so
    // a host without one stores a pointer.
    struct terminal_menus_binding *hint;
};

// HTML's `dropEffect`.
enum drop_effect : uint8_t {
    DROP_EFFECT_NONE,
    DROP_EFFECT_COPY,
#if CORE_ENGINE_TYPED_DRAG
    DROP_EFFECT_MOVE,
#endif
};

struct lift_style {
    struct f32_f32_pair_option shape;
    enum lift_background background;
};

struct offer {
    struct slice payload;
    uint32_t plain_end;
    uint32_t html_end;
    uint32_t type_end;
    uint32_t data_end;
    uint32_t assets_end;
    bool pictures;
    bool files;
};

// What judging a mounted holder found.
struct wake_judged {
    uint32_t mount;
    bool eligible;
    struct slot_id_bool_slot_id_option_triple_list chain;
};

struct wake_holder {
    uint32_t mount;
    bool eligible;
    struct slot_id_list chain;
};

// A chain node: what its holders were judged with, and the holders whose chain passes it.
struct chain_node {
    bool hidden;
    struct slot_id_option parent;
    struct slot_id_list holders;
};

enum wake_change_kind : uint8_t {
    WAKE_CHANGE_UNBOUND,
    WAKE_CHANGE_ENDED,
    WAKE_CHANGE_WHOLE,
    WAKE_CHANGE_ROWS,
};
// What the turns since the last revision changed, read before the revision takes it.
struct wake_change {
    enum wake_change_kind kind;
    union {
        struct {
            struct pending_change change;
            bool routed;
        } rows;
    };
};

struct waiter_data_capability {
    struct exchange exchange;
    struct data_capability capability;
};

struct waiter_drawing_capability {
    struct exchange exchange;
    struct drawing_capability capability;
};

struct waiter_data_capability_list {
    struct waiter_data_capability *at;
    uint32_t count, room;
};

struct wire_group_data_capability {
    uint64_t wire_id;
    struct exchange wire_exchange;
    struct canonical_key key;
    struct api_work_unit request;
    struct stored_option revalidating;
    struct waiter_data_capability_list waiters;
    bool background_swr;
    bool shareable;
    bool caller_conditional;
    struct group_phase phase;
    bool invalidates;
    struct slice_slice_pair_list invalidation_headers;
    bool from_cache;
};

struct waiter_drawing_capability_list {
    struct waiter_drawing_capability *at;
    uint32_t count, room;
};

struct wire_group_drawing_capability {
    uint64_t wire_id;
    struct exchange wire_exchange;
    struct canonical_key key;
    struct api_work_unit request;
    struct stored_option revalidating;
    struct waiter_drawing_capability_list waiters;
    bool background_swr;
    bool shareable;
    bool caller_conditional;
    struct group_phase phase;
    bool invalidates;
    struct slice_slice_pair_list invalidation_headers;
    bool from_cache;
};

struct u64_wire_group_data_capability_map {
    struct u64_wire_group_data_capability_map_entry *at;
    uint32_t count, room;
};

struct core_state_data_capability {
    void *origin;
    uint64_t next;
    uint64_t next_swr;
    size_t bound;
    size_t cache_cap;
    bool closed;
    struct u64_wire_group_data_capability_map groups;
    struct canonical_key_u64_map *wire_index;
    struct cache_cache *cache;
    struct u64_list ready;
};

struct u64_wire_group_drawing_capability_map {
    struct u64_wire_group_drawing_capability_map_entry *at;
    uint32_t count, room;
};

struct core_state_drawing_capability {
    void *origin;
    uint64_t next;
    uint64_t next_swr;
    size_t bound;
    size_t cache_cap;
    bool closed;
    struct u64_wire_group_drawing_capability_map groups;
    struct canonical_key_u64_map *wire_index;
    struct cache_cache *cache;
    struct u64_list ready;
};

// One session's store and capability book; it owns no clock or executor.
struct loader_loader_data_capability {
    struct core_state_data_capability state;
};

// One session's store and capability book; it owns no clock or executor.
struct loader_loader_drawing_capability {
    struct core_state_drawing_capability state;
};

// The slice drives the same loader and fault transport as a host.
struct loaded_loaded_core_engine_core_engine_callback {
    struct core_engine_core_engine engine;
    struct loader_loader_data_capability loader;
    struct faults faults;
    uint64_t now;
    struct u64_api_turn_pair_list refused;
    uint64_t pruned_before;
    uint64_t pruned_before_at;
    struct u64_u64_pair_option pruned_tail;
    uint64_t forgotten_merged;
    size_t (*turn_count)(struct core_engine_core_engine *);
};

// The slice drives the same loader and fault transport as a host.
struct loaded_loaded_core_drawing_callback {
    struct core_drawing engine;
    struct loader_loader_drawing_capability loader;
    struct faults faults;
    uint64_t now;
    struct u64_api_turn_pair_list refused;
    uint64_t pruned_before;
    uint64_t pruned_before_at;
    struct u64_u64_pair_option pruned_tail;
    uint64_t forgotten_merged;
    size_t (*turn_count)(struct core_drawing *);
};

struct u32_dialog_entry_pair {
    uint32_t first;
    struct dialog_entry second;
};

struct u32_nav_update_pair {
    uint32_t first;
    struct nav_update second;
};

struct orientation_request_option {
    bool some;
    struct orientation_request value;
};

struct u64_refusal_reason_pair {
    uint64_t first;
    struct refusal_reason second;
};

struct u32_turnover_pair {
    uint32_t first;
    enum turnover second;
};

struct size_data_capability_pair {
    size_t first;
    struct data_capability second;
};

struct data_capability_size_pair {
    struct data_capability first;
    size_t second;
};

struct data_capability_slice_pair {
    struct data_capability first;
    struct slice second;
};

struct slice_views_view_map {
    struct slice_views_view_map_entry *at;
    uint32_t count, room;
};

struct map_declaration_slice_pair_development_place_map {
    struct map_declaration_slice_pair_development_place_map_entry *at;
    uint32_t count, room;
};

struct host_command_slice_reveal_target_option {
    bool some;
    struct host_command_slice_reveal_target value;
};

struct section_row_list {
    struct section_row *at;
    uint32_t count, room;
};

struct section_row_list_option {
    bool some;
    struct section_row_list value;
};

struct lift_style_option {
    bool some;
    struct lift_style value;
};

struct offer_option {
    bool some;
    struct offer value;
};

struct back_guard_option {
    bool some;
    struct back_guard value;
};

struct tab_spec_list {
    struct tab_spec *at;
    uint32_t count, room;
};

struct tab_spec_list_option {
    bool some;
    struct tab_spec_list value;
};

struct slice_routing_entries_pair {
    struct slice first;
    struct routing_entries second;
};

struct slice_routing_entries_pair_option {
    bool some;
    struct slice_routing_entries_pair value;
};

struct scroll_outcome_option {
    bool some;
    struct scroll_outcome value;
};

struct api_work_data_capability_list {
    struct api_work_data_capability *at;
    uint32_t count, room;
};

struct orientation_holder_option {
    bool some;
    struct orientation_holder value;
};

struct core_engine_sounds_op_list {
    struct core_engine_sounds_op *at;
    uint32_t count, room;
};

struct api_call_data_capability_list {
    struct api_call_data_capability *at;
    uint32_t count, room;
};

struct api_call_data_capability_bool_content_owner_id_option_triple_list {
    struct api_call_data_capability_bool_content_owner_id_option_triple *at;
    uint32_t count, room;
};

struct api_call_data_capability_bool_content_owner_id_option_triple {
    struct api_call_data_capability first;
    bool second;
    struct content_owner_id_option third;
};

struct http_owner_option {
    bool some;
    struct http_owner value;
};

struct structure_slot_list {
    struct structure_slot *at;
    uint32_t count, room;
};

struct helpers_projection_ref_text_node_list_mut_pair {
    const struct helpers_projection *first;
    struct text_node_list *second;
};

struct helpers_projection_ref_text_node_list_mut_pair_option {
    bool some;
    struct helpers_projection_ref_text_node_list_mut_pair value;
};

struct range_commit_option {
    bool some;
    struct range_commit value;
};

struct feeds_reading_option {
    bool some;
    struct feeds_reading value;
};

struct wake_judged_option {
    bool some;
    struct wake_judged value;
};

struct refusal_reason_verdict_pair {
    struct refusal_reason first;
    enum verdict second;
};

struct helpers_staged_option {
    bool some;
    struct helpers_staged value;
};

struct widget_facts_option {
    bool some;
    struct widget_facts value;
};

struct data_capability_ref_action_fault_u32_event_error_trap_pair_list {
    struct data_capability_ref_action_fault_u32_event_error_trap_pair *at;
    uint32_t count, room;
};

struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair {
    enum verdict first;
    struct data_capability_ref_action_fault_u32_event_error_trap_pair_list second;
};

struct data_capability_ref_action_fault_u32_event_error_trap_pair {
    const struct data_capability *first;
    struct action_fault_u32_event_error_trap second;
};

struct accented_option {
    bool some;
    struct accented value;
};

struct list_anchor_option {
    bool some;
    struct list_anchor value;
};

struct list_destination_option {
    bool some;
    struct list_destination value;
};

struct surface_message_option {
    bool some;
    struct surface_message value;
};

struct opener_option {
    bool some;
    struct opener value;
};

struct markdown_pieces_piece_list_pills_pair {
    struct markdown_pieces_piece_list first;
    struct pills second;
};

struct helpers_projection_node_numbers_pair {
    struct helpers_projection first;
    struct node_numbers second;
};

struct orientation_option {
    bool some;
    struct orientation value;
};

struct slice_command_target_map {
    struct slice_command_target_map_entry *at;
    uint32_t count, room;
};

struct accents_option {
    bool some;
    struct accents value;
};

struct form_state_option {
    bool some;
    struct form_state value;
};

struct structure_built_option {
    bool some;
    struct structure_built value;
};

struct spec_option {
    bool some;
    struct spec value;
};

struct menu_row_list {
    struct menu_row *at;
    uint32_t count, room;
};

struct desktop_choices_option {
    bool some;
    struct desktop_choices value;
};

struct loaded_loaded_core_engine_core_engine_callback_option {
    bool some;
    struct loaded_loaded_core_engine_core_engine_callback value;
};

struct core_engine_core_engine_slice_option_pair {
    struct core_engine_core_engine first;
    struct slice_option second;
};

struct data_capability_api_reply_pair_list {
    struct data_capability_api_reply_pair *at;
    uint32_t count, room;
};

struct data_capability_api_reply_pair {
    struct data_capability first;
    struct api_reply second;
};

struct drawing_capability_api_reply_pair_list {
    struct drawing_capability_api_reply_pair *at;
    uint32_t count, room;
};

struct drawing_capability_api_reply_pair {
    struct drawing_capability first;
    struct api_reply second;
};

struct api_call_drawing_capability_list {
    struct api_call_drawing_capability *at;
    uint32_t count, room;
};

struct loaded_loaded_core_drawing_callback_option {
    bool some;
    struct loaded_loaded_core_drawing_callback value;
};

struct size_size_structure_slot_list_triple {
    size_t first;
    size_t second;
    struct structure_slot_list third;
};

struct u32_nav_node_map_entry {
    uint32_t key;
    struct nav_node value;
};

struct u64_window_registration_map_entry {
    uint64_t key;
    struct window_registration value;
};

struct u32_nav_route_map_entry {
    uint32_t key;
    struct nav_route value;
};

struct u32_dialog_root_map_entry {
    uint32_t key;
    struct dialog_root value;
};

struct slot_id_wake_holder_map_entry {
    struct slot_id key;
    struct wake_holder value;
};

struct slot_id_chain_node_map_entry {
    struct slot_id key;
    struct chain_node value;
};

struct slot_id_orientation_holder_map_entry {
    struct slot_id key;
    struct orientation_holder value;
};

struct slot_id_orientation_ancestor_map_entry {
    struct slot_id key;
    struct orientation_ancestor value;
};

struct u64_connection_map_entry {
    uint64_t key;
    struct connection value;
};

struct slice_views_view_map_entry {
    struct slice key;
    struct views_view value;
};

struct map_declaration_slice_pair_development_place_map_entry {
    struct map_declaration_slice_pair key;
    struct development_place value;
};

struct u64_development_detail_map_entry {
    uint64_t key;
    struct development_detail value;
};

struct u64_wire_group_data_capability_map_entry {
    uint64_t key;
    struct wire_group_data_capability value;
};

struct slice_command_target_map_entry {
    struct slice key;
    struct command_target value;
};

struct u32_u32_pair_record_map_entry {
    struct u32_u32_pair key;
    struct record value;
};

struct slice_draw_resources_resource_map_entry {
    struct slice key;
    struct draw_resources_resource value;
};

struct u64_wire_group_drawing_capability_map_entry {
    uint64_t key;
    struct wire_group_drawing_capability value;
};

#include "support.h"

// ---- kernel/schema/src/bars.rs -----------------------------------------------------------------

// Whether any shown node under `node` is a heading.
bool bars_holds_heading(const struct route_tree *tree, uint32_t node);
void bars_walk_u32_walk(struct bars_walk_u32 *self, const struct route_tree *tree, uint32_t node, bool back_is_platforms);
bool bars_project(const struct route_tree *tree, uint32_t route, bool back_is_platforms, bool live, struct u32_option expected, struct header_shape_u32 *out, struct u32_bars_missing_pair *error);
// The header a route's bar is projected from in the app: its shape (`header_shape`) unless
// `navigationBar="none"`, hidden, `appearance: none`, or top-layer.
struct header_shape_u32_option bars_header_bar(const struct route_tree *tree, uint32_t route, bool back_is_platforms);
// ---- scene/src/producer.rs ---------------------------------------------------------------------

#if EXACT_NATIVE
// Borrow the staged items only for encoding. Validate the resulting revision before moving the
// same items and rows into the projection, which owns the sole base for subsequent comparisons.
bool producer_publish_projected_delta_helpers_staged(struct producer *self, struct scene_tables *projection, struct helpers_staged staged, struct scene_item_ref_list_scene_sides_removal_list_triple (*parts)(void *context, struct helpers_staged *), void *parts_context, void (*attach_replaces)(void *context, const struct scene_tables *, struct scene_revision *), void *attach_replaces_context, bool (*install)(void *context, struct scene_tables *, struct helpers_staged, struct scene_sides, struct removal_list, struct slice *error), void *install_context, struct scene_revision_option *out, struct slice *error);
// Borrow the staged items only for encoding. Validate the resulting revision before moving the
// same items and rows into the projection, which owns the sole base for subsequent comparisons.
bool producer_publish_projected_delta_structure_built(struct producer *self, struct scene_tables *projection, struct structure_built staged, struct scene_item_ref_list_scene_sides_removal_list_triple (*parts)(void *context, struct structure_built *), void *parts_context, void (*attach_replaces)(void *context, const struct scene_tables *, struct scene_revision *), void *attach_replaces_context, bool (*install)(void *context, struct scene_tables *, struct structure_built, struct scene_sides, struct removal_list, struct slice *error), void *install_context, struct scene_revision_option *out, struct slice *error);
#endif
// ---- engine/core/src/scene_delta.rs ------------------------------------------------------------

struct orientation_request_option scene_delta_text_with_str_orientation_request_option(const struct scene_delta_text *self, struct orientation_request_option (*read)(void *context, struct slice), void *context);
enum image_loading scene_delta_text_with_str_image_loading(const struct scene_delta_text *self, enum image_loading (*read)(void *context, struct slice), void *context);
// ---- engine/core-plan/src/state/data.rs --------------------------------------------------------

// A host can shorten the cutoff to finish the current deadline, then resume with the fires
// already charged to the same advance. Lend the caller its entire engine between firings so it
// can present each turn and deliver the layout observations the next action reads.
bool state_session_visit_clock_batch_on_core_engine_core_engine_true_true_true_4294967295(struct core_engine_core_engine *owner, struct state_session *(*session)(void *context, struct core_engine_core_engine *), void *session_context, double through, bool limit_total, bool live, size_t fires, bool (*visit)(void *context, struct core_engine_core_engine *, double, struct due, double *), void *visit_context);
// ---- loader/src/core.rs ------------------------------------------------------------------------

struct core_state_data_capability core_state_data_capability_new(size_t bound);
struct core_state_data_capability core_state_data_capability_with_cache_ceiling(size_t bound, size_t cache_cap);
struct u64_exchange_pair core_state_data_capability_new_exchange(struct core_state_data_capability *self, struct capability_info info);
enum verdict core_state_data_capability_complete(struct core_state_data_capability *self, const struct exchange *x, struct api_reply reply, uint64_t now);
void core_state_data_capability_close(struct core_state_data_capability *self);
void core_state_data_capability_remember(struct core_state_data_capability *self, const struct wire_group_data_capability *group);
struct exchange_verdict_pair_list core_state_data_capability_pump_ready(struct core_state_data_capability *self, struct core_engine_core_engine *engine, struct faults *transport, uint64_t now, size_t *already_reported);
// ---- loader/src/lib.rs -------------------------------------------------------------------------

struct loader_loader_data_capability loader_loader_data_capability_new(size_t body_ceiling);
// Queue an answer, or refuse an unknown, cancelled or consumed exchange. Oversized bodies become
// `body-ceiling` failures; successful mutations still invalidate.
enum verdict loader_loader_data_capability_complete(struct loader_loader_data_capability *self, const struct exchange *exchange, struct api_reply reply, uint64_t now);
// The first engine request that waits on `exchange`. A background refresh has none.
const struct data_capability *loader_loader_data_capability_asker(const struct loader_loader_data_capability *self, const struct exchange *exchange);
// Stop carrying pending exchanges. Drop has the same failure semantics.
void loader_loader_data_capability_close(struct loader_loader_data_capability *self);
void loader_loader_data_capability_drop(struct loader_loader_data_capability *self);
// ---- loader/src/loaded.rs ----------------------------------------------------------------------

// Read the absolute count, including turns made by callers that drive the engine directly.
struct loaded_loaded_core_engine_core_engine_callback loaded_loaded_core_engine_core_engine_with_turn_count(struct core_engine_core_engine engine, struct faults faults, size_t body_ceiling, size_t (*turn_count)(void *context, struct core_engine_core_engine *), void *context);
struct loaded_loaded_core_engine_core_engine_callback loaded_loaded_core_engine_core_engine_callback_with_counter(struct core_engine_core_engine engine, struct faults faults, size_t body_ceiling, size_t (*turn_count)(struct core_engine_core_engine *));
struct exchange_verdict_pair_list loaded_loaded_core_engine_core_engine_callback_pump(struct loaded_loaded_core_engine_core_engine_callback *self, size_t *already_reported);
// Advance the live monotonic clock used by `deliver`, `take_work`, and `take_cancelled` without
// ever moving backwards past an explicit `settle(now)` timestamp (`LLP 1240.001` D3).
void loaded_loaded_core_engine_core_engine_callback_set_now(struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t now);
// Current monotonic clock timestamp held by this loaded session.
uint64_t loaded_loaded_core_engine_core_engine_callback_now(struct loaded_loaded_core_engine_core_engine_callback *self);
struct faults_settled loaded_loaded_core_engine_core_engine_callback_settle(struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t now);
enum verdict loaded_loaded_core_engine_core_engine_callback_post(struct loaded_loaded_core_engine_core_engine_callback *self, struct api_event event);
enum verdict loaded_loaded_core_engine_core_engine_callback_run(struct loaded_loaded_core_engine_core_engine_callback *self);
bool loaded_loaded_core_engine_core_engine_callback_sync(struct loaded_loaded_core_engine_core_engine_callback *self, struct api_question question, struct answered *out, enum verdict *error);
enum verdict loaded_loaded_core_engine_core_engine_callback_resize(struct loaded_loaded_core_engine_core_engine_callback *self, struct api_viewport viewport);
enum verdict loaded_loaded_core_engine_core_engine_callback_refuse(struct loaded_loaded_core_engine_core_engine_callback *self, struct acknowledgement shown);
enum verdict loaded_loaded_core_engine_core_engine_callback_acknowledge(struct loaded_loaded_core_engine_core_engine_callback *self, struct acknowledgement shown);
enum verdict loaded_loaded_core_engine_core_engine_callback_deliver(struct loaded_loaded_core_engine_core_engine_callback *self, const struct exchange *exchange, struct api_reply reply);
struct api_work_exchange_list loaded_loaded_core_engine_core_engine_callback_take_work(struct loaded_loaded_core_engine_core_engine_callback *self);
struct u64_list loaded_loaded_core_engine_core_engine_callback_take_cancelled(struct loaded_loaded_core_engine_core_engine_callback *self);
bool loaded_loaded_core_engine_core_engine_callback_take_revision(struct loaded_loaded_core_engine_core_engine_callback *self, struct scene_revision_option *out, struct slice *error);
bool loaded_loaded_core_engine_core_engine_callback_open(struct loaded_loaded_core_engine_core_engine_callback *self, struct slice url, struct slice *out, struct model_refusal *error);
struct slice loaded_loaded_core_engine_core_engine_callback_url(struct loaded_loaded_core_engine_core_engine_callback *self);
struct api_turn_list loaded_loaded_core_engine_core_engine_callback_turns(struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t from);
uint64_t loaded_loaded_core_engine_core_engine_callback_next_turn_index(struct loaded_loaded_core_engine_core_engine_callback *self);
void loaded_loaded_core_engine_core_engine_callback_forget_turns(struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t before);
// ---- engine/core-engine/src/anchors.rs ---------------------------------------------------------

struct slice_option_x2_option anchors_names(struct set *columns);
// Each popover with the box it stands beside, from the named nodes in tree order and the repeated
// rows around each. `above` gives the closest popover or dialog around a node.
struct u32_u32_pair_list anchors_resolve(struct u32_slice_option_x2_ref_slice_list_triple_list nodes, struct u32_option (*above)(void *context, uint32_t), void *context);
#if EXACT_ANDROID_CANVAS && EXACT_POPOVER_ANCHOR
// `position-area` as a number for a host that places its own window: the physical side of the
// box, 1 to 4 for top, bottom, left and right, or 0 to lie over it. The next three bits hold the
// side toward which the popover extends from the opposite edge, or that side plus 4 in a corner.
uint32_t anchors_area(struct slice words, bool rtl);
#endif
// ---- engine/core-engine/src/app.rs -------------------------------------------------------------

// Wire schema version for serialized per-window navigation snapshots (`LLP 1212.000` D4).
enum : uint32_t { NAV_SNAPSHOT_SCHEMA = 1 };
struct window_waker *window_waker_new(void (*wake)(void *context), void *context);
void window_waker_close(const struct window_waker *self);
bool window_waker_is_closed(const struct window_waker *self);
void window_waker_wake(const struct window_waker *self);
// Read the shared app-level scheme preference (`0 = system`, `1 = light`, `2 = dark`).
uint8_t exact_app_app_scheme(struct exact_app *self);
// Update the shared app-level scheme preference (`0 = system`, `1 = light`, `2 = dark`) and wake
// all sibling windows using collect-unlock-wake (`LLP 1258.001` D3, `P12`).
void exact_app_set_app_scheme(struct exact_app *self, uint64_t origin_session, uint8_t scheme);
void exact_app_wake_siblings(struct exact_app *self, uint64_t origin_session);
// The read-only shared plan owned by this app handle (`LLP 1172.017` E4).
struct plan *exact_app_plan(struct exact_app *self);
// The plan a window submits for admission under its own links.
struct plan_input exact_app_plan_input(struct exact_app *self);
// Fast-path acquire load of the monotonic auth-fence generation.
uint64_t exact_app_own_auth_epoch(struct exact_app *self);
// Consistent `(epoch, fence_url)` snapshot read under the single `fence` lock.
struct u64_slice_pair exact_app_fence_snapshot(struct exact_app *self);
// Update a live window's canonical `targetContentIdentifier` (e.g. after navigation).
void exact_app_update_window_target(struct exact_app *self, uint64_t session_id, struct slice_option target_id);
// Unregister a window session and mark its waker closed before teardown.
void exact_app_unregister_window(struct exact_app *self, uint64_t session_id);
// Find an active window session currently bound to canonical `target_id`.
struct u64_option exact_app_own_find_window_by_target(struct exact_app *self, struct slice target_id);
// Choose from live windows in presentation order. Before the first scene the host reserves the
// launch URL, even if the worker has yet to register. A valid destination without a recipient
// needs a new rooted window.
bool exact_app_inbound_window(struct exact_app *self, struct slice url, struct u64_slice_option_pair_list candidates, struct u64_option *out, struct slice *error);
// Atomically advance `auth_epoch`, store `fence_url`, and wake all sibling windows using strict
// collect-unlock-wake (zero lock nesting, zero callback under lock).
uint64_t exact_app_broadcast_fence(struct exact_app *self, uint64_t origin_session, struct slice url);
// Stable FNV-1a digest of the plan's route table, presentations, splits, windows, and guards.
uint64_t nav_snapshot_route_table_digest(const struct plan *plan);
bool nav_snapshot_encode(const struct nav_snapshot *self, struct u8_list *out, struct slice *error);
bool nav_snapshot_decode(struct u8_list bytes, struct nav_snapshot *out, struct slice *error);
void core_engine_core_engine_drop(struct core_engine_core_engine *self);
// Set or clear host-reported container bounds (in points) for a presented modal group
// (`modal_group != 0`), laying out that modal route subtree inside its sheet container without
// resizing the underlying document viewport (`P1`). Passing `(0.0, 0.0)` clears the override and
// restores authored pane sizing.
enum verdict core_engine_core_engine_set_modal_container_bounds(struct core_engine_core_engine *self, uint32_t modal_group, float width, float height);
enum verdict core_engine_core_engine_layout_report(struct core_engine_core_engine *self, bool (*report)(void *context, struct state_session *, bool *out, struct core_verdict *error), void *context);
// Set dual-screen foldable posture and optional vertical hinge bounds in logical px/pt (`LLP
// 1212.003` D1, `LLP 1245.000` S1). Thin delegate over `Self::resize_with_sample` resending the
// last viewport sample with only `fold` updated. Degenerate bounds (`hinge_w == 0`, `hinge_x ==
// 0`, or out-of-range) leave `separating = false` and derive symmetric fallback segments so no
// host ever produces a zero-width column.
void core_engine_core_engine_set_fold_geometry(struct core_engine_core_engine *self, bool dual_screen, uint32_t hinge_x, uint32_t hinge_w);
// A drag names the one-based route, even when the top visit changes. A width of 0 hides the pane
// and the largest one shows it.
enum verdict core_engine_core_engine_set_split_width(struct core_engine_core_engine *self, uint32_t route, uint32_t width);
// Compute the settled outlet-local split column rectangles for the current committed router and
// viewport/fold geometry (`LLP 1212.003` D1, D3).
struct column_rect_list core_engine_core_engine_column_rects(struct core_engine_core_engine *self);
// Configure the optional origin prefix used when deriving `targetContentIdentifier`
// (`ExactWebpageOrigin`, `LLP 1212.000` D3).
void core_engine_core_engine_set_webpage_origin(struct core_engine_core_engine *self, struct slice_option origin);
#if EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
// Bind the launch name before the root can read its page or start tasks.
void core_engine_core_engine_set_window_name(struct core_engine_core_engine *self, struct slice name);
#endif
// Attach this session window to an instance-owned `ExactApp` handle (`LLP 1212.000` D1).
void core_engine_core_engine_attach_app(struct core_engine_core_engine *self, struct exact_app *app, bool is_primary, void (*wake)(void *context), void *context);
// Drain commit-scoped outbound `exact_engine_api::WindowIntent`s (`LLP 1212.000` D3).
struct window_intent_list core_engine_core_engine_take_window_intents(struct core_engine_core_engine *self);
// Pop the next commit-scoped outbound `exact_engine_api::WindowIntent` in FIFO order.
struct window_intent_option core_engine_core_engine_pop_window_intent(struct core_engine_core_engine *self);
// Compute canonical `targetContentIdentifier` for the currently committed URL (`LLP 1212.000`
// D3).
struct slice_option core_engine_core_engine_target_content_identifier(struct core_engine_core_engine *self);
void core_engine_core_engine_sync_window_target(struct core_engine_core_engine *self);
#if EXACT_ANDROID_OPEN_URL
// Keep the acknowledged batch here until JNI takes it. A dialog handler can sign out after
// acknowledgement even in a window without an app.
struct slice_list *core_engine_core_engine_android_launches(struct core_engine_core_engine *self);
#endif
void core_engine_core_engine_discard_window_launches(struct core_engine_core_engine *self);
void core_engine_core_engine_broadcast_auth_fence_if_attached(struct core_engine_core_engine *self);
// Synchronize this window with `ExactApp.auth_epoch` before dequeuing any pre-fence input or
// landing any async reply (`LLP 1212.000` D4, P14). Returns `true` if a sibling auth-fence was
// applied.
bool core_engine_core_engine_sync_auth_fence(struct core_engine_core_engine *self);
// Whether this window took a setting that another one saved since the last call (`LLP 1172.009`
// E7). An input can take it before the wake arrives, so a host that draws only what changed asks
// on each wake, after `Self::sync_auth_fence`.
bool core_engine_core_engine_take_adopted_settings(struct core_engine_core_engine *self);
// Last `ExactApp.auth_epoch` observed by this window (`0` when single-window or before any
// fence).
uint64_t core_engine_core_engine_seen_auth_epoch(struct core_engine_core_engine *self);
#if EXACT_DATA_ACTOR || !EXACT_CORE_PRODUCT
// A reset is local unless the app broadcasts an authentication fence.
uint64_t core_engine_core_engine_navigation_epoch(struct core_engine_core_engine *self);
#endif
// Export a fenced per-window `NavSnapshot` for OS window state restoration (`LLP 1212.000` D4).
struct u8_list_option core_engine_core_engine_export_nav_snapshot(struct core_engine_core_engine *self);
// Restore a fenced `NavSnapshot`, validating `(schema_version, plan_route_digest, auth_epoch)`,
// full `exact_route::validate_restored` invariants, and synchronous `route_guards` across ALL
// retained tabs (`LLP 1212.000` D4). Refuses corrupt or stale snapshots without mutating live
// session state.
bool core_engine_core_engine_restore_nav_snapshot(struct core_engine_core_engine *self, struct u8_list bytes, struct slice *error);
// ---- engine/core-engine/src/bar.rs -------------------------------------------------------------

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
bool bar_search_control(struct set *columns);
// Whether the scopes of a search field wait for its first character (LLP 1263.002 D1).
bool bar_scopes_on_entry(struct set *columns);
// The value of `-exact-button-role` as the item's flags carry it (LLP 1172.023.000 R10).
uint32_t bar_button_role(struct set *columns);
bool bar_read(const struct text_node *row, struct sites_site site, const struct plan *plan, struct bar_node *out, struct slice *error);
#endif
// ---- engine/core-engine/src/border.rs ----------------------------------------------------------

// CSS `border-style: inset` shading for an RGBA colour (`P11` single source of truth).
uint32_t border_inset_rgba(uint32_t rgba, bool shadowed);
// The light of an sRGB channel.
float border_linear(float v);
// Black or white, whichever has the higher contrast with an accent over the canvas.
uint32_t border_contrast_ink(uint32_t accent, bool dark);
uint32_t border_inset_color(struct u32_option color, bool shadowed);
#if EXACT_IOS || EXACT_NO_SCENE_COLOURS
// `currentcolor` where no text colour is set and the scene carries no colour roles.
extern const struct u32_list BORDER_CANVAS_TEXT;
#endif
bool border_paint(struct scene_sides *sides, uint32_t node, struct border_paint border, const struct computed_style *style, const struct paint_inputs *paint, bool text, bool symbol, bool native_button, struct scene_paint_option *out, struct slice *error);
bool border_paint_false(struct scene_sides *sides, uint32_t node, struct border_paint border, const struct computed_style *style, const struct paint_inputs *paint, bool text, bool symbol, bool native_button, struct scene_paint_option *out, struct slice *error);
bool border_resolve_vector_paint(enum scene_kind kind, struct sites_site site, const struct text_node *row, const struct paint_inputs *paint, const struct core_plan_paint_reader *core, struct sites_site_option (*parent_site)(void *context, struct slot_id), void *parent_site_context, struct vector_color (*inherit)(void *context, struct vector_color), void *inherit_context, struct vector_paint_data *out, struct slice *error);
#if EXACT_VECTORS
bool border_project_vector_paint(const struct plan *_plan, struct scene_sides *sides, uint32_t node, enum scene_kind kind, struct sites_site site, const struct text_node *row, const struct paint_inputs *paint, const struct core_plan_paint_reader *core, struct sites_site_option (*parent_site)(void *context, struct slot_id), void *parent_site_context, struct vector_color (*inherit)(void *context, struct vector_color), void *inherit_context, struct slice *error);
#endif
struct tint border_resolved_tint(const struct text_node *row, struct tint tint);
#if EXACT_CANVAS_IMAGES
bool border_image_tint(struct scene_sides *sides, uint32_t node, const struct text_node *row, struct tint tint, struct u32_x2 *out, struct slice *error);
#endif
// ---- engine/core-engine/src/carried.rs ---------------------------------------------------------

struct properties_properties_option core_engine_core_engine_properties(struct core_engine_core_engine *self, uint32_t node);
// The name that ties a mounted node to its place in another layout (LLP 1013.000).
struct slice_option core_engine_core_engine_shared_element(struct core_engine_core_engine *self, uint32_t node);
const struct scene_delta_text *carried_column_text(struct set *set, enum generated_prop_id key);
// The finite number that a property holds.
struct f64_option carried_number(struct set *set, enum generated_prop_id key);
// None when the element has none of the attributes.
struct widget_facts_option widget_facts_read(struct set *set);
struct slice_option carried_owned_text(const struct properties_properties *props, enum generated_prop_id key);
// The native button's stacking policy is read only in a product with carried columns.
bool carried_button_policy(const struct properties_properties *properties);
bool carried_button_policy_in(struct set *set);
#if EXACT_NATIVE
// An HTML rule separates native menu sections (LLP 1245.000 S4, LLP 1253.001 D1).
struct u32_option carried_separator_role(enum scene_kind kind, const struct text_node *row, const struct core_session *core);
// Audio shares the source and transport flags of its VideoMedia row.
bool carried_publish_media(struct scene_sides *sides, uint32_t node, const struct properties_properties *properties, uint32_t fit, struct core_fault *error);
#endif
#if EXACT_NOW_PLAYING
bool carried_append_metadata(struct builder *src, struct set *set, uint32_t *out, struct core_fault *error);
#endif
#if EXACT_VIDEO_PART
// The part of its file that a video plays: `startTime` and `endTime`, each as the hexadecimal
// bits of a double, or empty.
uint32_t carried_append_part(struct builder *src, struct set *set);
#endif
#if EXACT_NATIVE
// The volume and the speed.
struct f32_x2 carried_levels(struct set *set);
// The levels and the second to seek to, or -1 without a usable `currentTime`. An audio's player
// reads its levels in AudioPlayback, so a new one leaves the VideoMedia row unchanged.
struct f32_x3 carried_video_playback(struct set *set, bool audio);
uint32_t carried_video_flags(struct set *set, struct slice src);
uint32_t carried_style_index(struct set *set, enum generated_prop_id key, struct slice_list names);
#endif
struct f32_option carried_spacing(struct value_style_value value);
// The authored padding of box `id` in points, from its top edge clockwise. A calculation has the
// points that layout gave it.
struct f32_option_x4 carried_padding(const struct computed_style *style, struct layout_driver *layout, struct slot_id id);
#if EXACT_NATIVE
// Carried material / Liquid Glass backdrop state (`LLP 1053.000`).
struct scene_material_option carried_material_row_in(uint32_t node, struct set *set, const struct computed_style *computed_style, struct u32_x2_option glass_tint);
// Platform-native button face overrides (`Table::ButtonFace`, `LLP 1069.011.001`). Emits a row
// only when at least one non-default authored override is active.
struct button_face_option carried_button_face_row(uint32_t node, struct set *set, const struct computed_style *computed_style, struct f32_option_x4 padding, const struct computed_style *caption_style, const struct paint_inputs *paint, bool symbol_after_text);
// Box layers and the view’s alpha shadow share one record (LLP 1258.003 D2).
struct scene_box_shadow_slice_pair_option carried_box_shadow_row(uint32_t node, const struct text_node *row, const struct paint_inputs *paint);
#endif
#if EXACT_SHORTCUTS || (EXACT_NATIVE && EXACT_HOST_APPKIT)
// Carried `PropId::AccessibilityKeyShortcuts` string (`Table::Shortcut`, `LLP 1258.001` D2).
struct slice_option carried_shortcut_prop(const struct properties_properties *properties);
#endif
#if EXACT_NATIVE
bool carried_uses_reorder(struct slice_size_map uses);
// Refresh rows exist only for scrollers with an authored pull handler or spinner state.
void publication_sites_publish_refresh(struct publication_sites *self, struct scene_sides *sides, uint32_t node, enum scene_kind kind, uint32_t declaration, const struct properties_properties *properties);
// An identity transform still needs a row when it carries a presentation policy.
struct transform_option carried_transform_row(uint32_t node, const struct paint_inputs *paint, struct presentation_presentation policy);
// Only non-default styles or hidden edges need a presenter (LLP 1172.002 E7).
struct scroll_edge_option carried_scroll_edge_row(uint32_t node, const struct paint_inputs *paint);
// Tactile press feedback (`press_opacity`, `press_opacity_to`, `press_scale`,
// `press_background_color`) projected onto `Table::PressFeedback`. Returns `None` when every
// press property is absent or at its resting default.
struct press_feedback_option carried_press_feedback_row(uint32_t node, const struct paint_inputs *paint);
// Resolved CSS keyframe animations (`animation` and `-exact-exit-animation`) projected onto
// `Table::KeyframeAnim` via the `EXKA` wire format.
bool carried_keyframe_anim_row(uint32_t node, const struct paint_inputs *paint, struct keyframe_anim_slice_pair_option *out, struct slice *error);
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
bool carried_uses_pointer(struct slice_size_map uses);
bool carried_keyboard_hints(struct set *carried, uint32_t node, uint32_t role, struct scene_sides *sides, struct core_fault *error);
void carried_pointer_target(const struct plan *plan, struct sites_site site, uint32_t node, enum cursor cursor, bool pressable, struct scene_sides *sides);
#endif
struct slice carried_markdown_text(struct slice text);
#if EXACT_NATIVE
void carried_publish_markdown_links(struct scene_sides *sides, uint32_t node, const struct properties_properties *properties, struct markdown_pieces_piece_list pieces);
#endif
bool carried_markdown_in(struct set *set);
// Carried `PropId::Target` string on a link node (`LLP 1212.002` D3).
struct slice_option carried_target_prop(const struct properties_properties *properties);
bool carried_control_is(const struct properties_properties *properties, struct slice_option fallback, struct slice kind);
struct slice_slice_pair_option carried_dialog_command_of(struct state_session *session, struct slot_id id);
enum verdict carried_run_dialog_command_button(struct state_session *session, struct slice command, struct slice target_id);
bool carried_image_edges(const struct text_node *row, uint32_t *out, struct core_fault *error);
enum image_loading image_loading_read(struct set *set);
uint32_t image_loading_kind(enum image_loading self, uint32_t kind);
// Computes the scaled `fraction * 1e6` state word for `Kind::Progress` nodes.
bool carried_progress_valued_state(const struct properties_properties *props, struct u32_option *out, struct core_fault *error);
// The title of an element. AppKit also takes the description, which follows it after a NUL.
#if EXACT_ADVISORY && !EXACT_HOST_APPKIT
bool carried_advisory(enum scene_kind kind, uint32_t role, struct set *set, struct slice_option *out, struct core_fault *error);
#endif
#if (EXACT_NATIVE && !EXACT_ADVISORY) || (EXACT_ADVISORY && EXACT_HOST_APPKIT)
bool carried_advisory(enum scene_kind arg0, uint32_t arg1, struct set *set, struct slice_option *out, struct core_fault *error);
#endif
#if EXACT_ACCESS_OPTIONS && !EXACT_HOST_APPKIT
bool carried_places_touch(struct set *set);
#endif
#if EXACT_ACCESS_OPTIONS
// What a screen reader takes beside the advice, which it follows: the names for Voice Control,
// where a touch of VoiceOver starts, then the value of a button. The point is a share of the
// width and an offset, then the same of the height. U+0001 stands before each part. A written
// value has its part even if it is empty, so that a host clears the last one.
bool carried_access_options(struct slice_option advice, struct set *set, struct slice_option *out, struct core_fault *error);
#endif
bool carried_display_fields(const struct text_node *row, enum scene_kind kind, struct display_fields *out, struct core_fault *error);
// ---- engine/core-engine/src/carried/atoms.rs ---------------------------------------------------

#if EXACT_INLINE_ATOMS
struct core_engine_atoms_reader *core_engine_atoms_reader_new(const struct column_link *columns);
// A text draws its atoms once it is given faces, even an empty list. A face matches the source as
// written, so `text-transform` changes the pieces.
struct markdown_pieces_piece_list core_engine_atoms_reader_pieces(struct core_engine_atoms_reader *self, struct slice text, uint8_t transform, const struct atom_source *source);
// The runs layout measures. A pill's run is the object replacement character, the room beside its
// label and the label, which the host measures as one box.
struct owned_text_run_list core_engine_atoms_reader_runs(struct core_engine_atoms_reader *self, struct slice arg1, const struct computed_style *arg2, const struct atom_source *arg3);
// The width beside a pill's label, in points: the inset of each side, then the icon's side and
// the gap after it. An icon of -1 is as tall as the font's capitals.
struct slice core_engine_atoms_reader_room(struct core_engine_atoms_reader *self, struct slice kinds, const struct atom_piece *atom, float size);
// A text's pieces, and what paints the atoms among them.
struct markdown_pieces_piece_list_pills_pair core_engine_atoms_reader_read(struct core_engine_atoms_reader *self, const struct plan *plan, const struct properties_properties *props, struct slice text, uint8_t transform, bool press);
// What a Markdown field draws its atoms with as its text changes, in JSON: the kinds, the faces,
// and a paint row for each kind and then for each face, in the styler's order. A pill takes the
// font size of the words around it, so a row holds its room in text of size 0 and, last, of size
// 1. A length in between and beyond lies on the line through both.
void core_engine_atoms_reader_publish_field(struct core_engine_atoms_reader *self, const struct plan *plan, const struct text_node *row, uint32_t node, struct scene_sides *sides, bool press);
struct slice_option core_engine_atoms_reader_field(struct core_engine_atoms_reader *self, const struct plan *plan, const struct properties_properties *props, bool press);
// What an atom's row holds after its range: its room, its icon, its source and its paint.
void core_engine_atoms_reader_paint(struct core_engine_atoms_reader *self, const struct plan *plan, struct slice_x2 arg2, const struct atom_piece *atom, float size, struct builder *out);
// The atom of a source that stands alone. A token stands between spaces, and at the start of a
// line it could open a block. In a plain field it can hold what Markdown reads as code or a link.
struct atom_piece atoms_alone(const struct atoms *atoms, struct slice source);
#endif
#if EXACT_INLINE_ATOMS && EXACT_ATOM_PRESS
// What a press on a pill needs: 1 for a button or 2 for a link, and the source's range.
void atoms_target(const struct atom_piece *atom, struct u32_x2 arg1, struct builder *out);
// The `AtomEvent` of a press, from "start end modifiers", a newline and the pill's source.
struct plan_value_option atoms_press(const struct properties_properties *props, struct slice value);
#endif
#if EXACT_INLINE_ATOMS
// Take each piece's atom. A pill without a label still needs a place in the text.
struct atom_piece_box_list atoms_take(struct markdown_pieces_piece_list *pieces);
// Advance past one run's text, and write its row if it is an atom's label.
void pills_run(struct pills *self, float size, struct slice shown);
// The text's encoded runs, with the rows in JSON after them.
struct slice pills_finish(struct pills self, struct slice runs);
// An icon's kind (0 a URL, 1 a bundled file, 2 a platform symbol, 3 none) and its source.
struct u32_slice_pair atoms_icon(const struct plan *plan, struct slice source);
#endif
// ---- engine/core-engine/src/carried/markdown.rs ------------------------------------------------

#if EXACT_MARKDOWN_RUNS && EXACT_INLINE_ATOMS
struct owned_text_run_list markdown_runs(struct markdown_pieces_piece_list pieces, const struct computed_style *style);
#endif
#if EXACT_MARKDOWN_RUNS && !EXACT_INLINE_ATOMS
struct owned_text_run_list markdown_runs(struct slice text, const struct computed_style *style);
#endif
#if EXACT_MARKDOWN_RUNS
struct owned_text_run_list markdown_styled(struct markdown_pieces_piece_list pieces, const struct computed_style *style);
#endif
#if EXACT_MARKDOWN_RUNS && EXACT_MARKDOWN_LABELS && EXACT_INLINE_ATOMS
bool markdown_publish(struct markdown_pieces_piece_list pieces, const struct core_session *core, struct slot_id id, uint32_t node, struct scene_sides *sides, struct pills pills, struct slice *out, struct slice *error);
#endif
#if EXACT_MARKDOWN_RUNS && EXACT_MARKDOWN_LABELS && !EXACT_INLINE_ATOMS
bool markdown_publish(struct markdown_pieces_piece_list pieces, const struct core_session *core, struct slot_id id, uint32_t node, struct scene_sides *sides, struct slice *out, struct slice *error);
#endif
// ---- engine/core-engine/src/carried/payloads.rs ------------------------------------------------

#if EXACT_NATIVE
bool payloads_controller_child(const struct snapshot_snapshot *scene, uint32_t node);
// Read `<native-view>` module tag and serialized props JSON packed as `"{tag}\0{props_json}"`
// (`LLP 1024`).
struct slice_option payloads_native_view_payload(enum scene_kind kind, const struct properties_properties *properties);
#endif
#if EXACT_NATIVE && EXACT_HATCHES
// Read a declared UIKit element hatch and its serialized dataset JSON packed as
// `"{hatch}\0{dataset_json}"` (`LLP 1075.003.000`).
struct slice_option payloads_hatch_payload(enum scene_kind kind, const struct properties_properties *properties, const struct plan *plan, bool uikit);
#endif
// The terminal supplies a decoded chord. Only the native wire format uses line feeds to separate
// the chord from the other fields.
struct slice_plan_value_pair payloads_keyboard_event(struct slice chord, struct slice_bool_bool_triple_option native);
struct plan_value payloads_keyboard_record(struct slice key, struct bool_x4 arg1, struct slice_bool_bool_triple arg2);
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
// The keyboard record of a release, which a host marks with a last line `up`.
struct slice_option payloads_released_key(struct slice payload);
#endif
#if EXACT_NATIVE
// Parse the wire keyboard record (`chord[\ncode\nrepeat[\nisComposing]]`).
struct slice_plan_value_pair_option payloads_parse_keyboard_event(struct slice payload);
#endif
#if EXACT_NATIVE && EXACT_CANVAS_IMAGES && EXACT_VIDEO_POSTER
// A poster is an image of its video's node, so the host loads and keeps it as any other.
bool payloads_publish_poster(struct scene_sides *sides, uint32_t node, const struct properties_properties *properties, uint32_t fit, struct core_fault *error);
#endif
// ---- engine/core-engine/src/carried/ranges.rs --------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS
// An invalid authored value places the thumb at the nearest step to the midpoint.
double ranges_shown_range_value(double min, double max, struct f64_option step, struct slice text);
struct f64_f64_f64_option_triple ranges_range_bounds_from_props(const struct properties_properties *properties);
// Sanitize a range value using the HTML `input type="range"` algorithm
// (`kernel/style/src/control.rs`).
double ranges_sanitize_range_value(double min, double max, struct f64_option step, double value);
#endif
#if EXACT_NATIVE
// Shared form-control row and authored state for native controls (`LLP 1258.001` D1, `P11`).
// Emits nothing for unpresented `Radio`.
struct form_control_option ranges_form_control_row(uint32_t node, enum scene_kind kind, const struct properties_properties *properties, struct u32_u32_pair *authored_state);
#endif
#if (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS) && (EXACT_NATIVE || CORE_ENGINE_PAINTED_RANGE)
void ranges_range_position(double value, double min, double max, struct u32_u32_pair *state);
#endif
// ---- engine/core-engine/src/clock_arm.rs -------------------------------------------------------

void clock_arm_retire(struct clock_arm *self);
void clock_arm_commit_arrival(struct clock_arm *self, struct arrival_option arrival);
struct u64_option clock_arm_owner(const struct clock_arm *self);
uint64_t clock_arm_lease(struct clock_arm *self);
double clock_arm_clamp_clock(double sample, double floor);
// A sampled or replayed instant can be behind a turn that already ran.
void clock_arm_advance_to(struct state_session *session, double now);
uint64_t core_engine_core_engine_session_id(struct core_engine_core_engine *self);
void core_engine_core_engine_retire_clock_arm(struct core_engine_core_engine *self);
void core_engine_core_engine_install_before_open_clock(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_lend_clock(struct core_engine_core_engine *self, double (*clock)(void *context), void *context);
// Read the live clock, clamped only against the committed session clock.
struct f64_option core_engine_core_engine_read_live_now(struct core_engine_core_engine *self);
struct armed_deadline_option core_engine_core_engine_capture_arm(struct core_engine_core_engine *self);
struct armed_deadline_option core_engine_core_engine_internal_arm(struct core_engine_core_engine *self);
// An arm with a tolerance wakes on a frame of the display.
void core_engine_core_engine_meet_frame(struct core_engine_core_engine *self, const struct armed_deadline *arm, double at, double frame_ms);
bool core_engine_core_engine_check_wake(struct core_engine_core_engine *self, const struct armed_deadline *arm, double end, enum verdict *error);
enum verdict core_engine_core_engine_queue_deadline(struct core_engine_core_engine *self, struct armed_deadline arm, double now_ms);
enum verdict core_engine_core_engine_fire_deadline(struct core_engine_core_engine *self, struct armed_deadline arm, double end);
enum verdict core_engine_core_engine_push_input(struct core_engine_core_engine *self, struct api_event event, bool _secure, bool captured, struct arrival_option arrival, struct posted_order order);
struct verdict_option core_engine_core_engine_refuse_posted(struct core_engine_core_engine *self, const struct api_event *event);
// Settle live due work prior to a queued timed input, caching its sampled live time and setting
// the session's change key for the duration of the turn.
enum verdict core_engine_core_engine_settle_timed_arrival(struct core_engine_core_engine *self, struct arrival_option *arrival, struct posted_order order);
void core_engine_core_engine_finish_timed_arrival(struct core_engine_core_engine *self, bool committed);
// ---- engine/core-engine/src/covered.rs ---------------------------------------------------------

enum : uint64_t { KEYED = 1 };
enum : uint64_t { COVERED_BACK = 2 };
uint64_t covered_number(struct slot_id id);
// The router has moved.
void covered_covered_clear(struct covered_covered *self);
// A revision has been taken: the next change is measured from it.
void covered_covered_forget(struct covered_covered *self);
void covered_covered_hold(struct covered_covered *self, struct u64_list moved, struct slot_id_set nodes);
// What `read` finds in the covered nodes held under `moved`, or nothing.
struct bool_option covered_covered_read(struct covered_covered *self, struct u64_list moved, bool (*read)(void *context, struct u64_list), void *context);
// Whether a covered entry holds a scroller, given its slot and its host node.
bool core_engine_core_engine_covers(struct core_engine_core_engine *self, struct slot_id id, uint32_t node);
// Whether the pending core delta since the published scene leaves every input-eligibility and
// coverage fact of the published snapshot intact.
bool core_engine_core_engine_pending_preserves_published_input(struct core_engine_core_engine *self, struct state_session *session, uint64_t head);
#if EXACT_NATIVE
// Scroll and target checks share one projection per reader epoch and router state.
struct bool_option core_engine_core_engine_with_input_scene_bool(struct core_engine_core_engine *self, bool (*read)(void *context, const struct snapshot_snapshot *), void *context);
// Scroll and target checks share one projection per reader epoch and router state.
struct slot_id_option_option core_engine_core_engine_with_input_scene_slot_id_option(struct core_engine_core_engine *self, struct slot_id_option (*read)(void *context, const struct snapshot_snapshot *), void *context);
// Scroll and target checks share one projection per reader epoch and router state.
struct u32_u32_pair_u32_u32_pair_pair_option_option core_engine_core_engine_with_input_scene_u32_u32_pair_u32_u32_pair_pair_option(struct core_engine_core_engine *self, struct u32_u32_pair_u32_u32_pair_pair_option (*read)(void *context, const struct snapshot_snapshot *), void *context);
#endif
bool core_engine_core_engine_slot_inert(struct core_engine_core_engine *self, const struct reader_projection *reader, struct slot_id slot);
// Whether a cover or authored inertness keeps `node` from input. A scene without native dialogs
// does not say which one is open, so the session does. Linux and Windows present dialogs
// themselves, so theirs is such a scene even in a build with native views.
bool core_engine_core_engine_scene_inert(struct core_engine_core_engine *self, const struct snapshot_snapshot *scene, uint32_t node);
bool core_engine_core_engine_judged(struct core_engine_core_engine *self, struct slot_id id, uint32_t node);
// Whether a change may cover an entry or uncover it: the plan has a router, or in a native
// catalogue a bar. A product whose links select neither holds none of what answers.
bool core_engine_core_engine_navigates(struct core_engine_core_engine *self);
// A node newly mounted while a revision is held is not yet in the published scene, so its nearest
// published ancestor stands for it.
struct slot_id_option core_engine_core_engine_published_target(struct core_engine_core_engine *self, uint64_t revision, uint32_t node, uint32_t flags);
uint32_t core_engine_core_engine_published_node(struct core_engine_core_engine *self, const struct snapshot_snapshot *scene, struct slot_id id, uint32_t node);
// The change the pending delta makes to the rows coverage is read from.
struct u64_list core_engine_core_engine_moved(struct core_engine_core_engine *self);
// What the live scene covers, read from a projection of every node.
struct slot_id_set_option core_engine_core_engine_live_coverage(struct core_engine_core_engine *self);
bool pending_input_preserves(struct pending_input *self, struct pending_item item);
struct u32_option pending_input_independent(struct pending_input *self, struct slot_id id);
bool pending_input_row(struct pending_input *self, const struct text_node *row, bool created);
// ---- engine/core-engine/src/data.rs ------------------------------------------------------------

uint64_t data_capability_ticket(const struct data_capability *self);
struct capability_info data_capability_info(const struct data_capability *self);
// The text of a committed clipboard command.
struct slice_option data_clipboard_text(const struct plan *plan, struct slice name, struct plan_value_list args);
// The milliseconds the source of `cap`'s live request allows, for a host that would otherwise
// stop the transfer sooner. The engine ends the request itself.
struct u32_option core_engine_core_engine_request_limit(struct core_engine_core_engine *self, const struct data_capability *cap);
enum verdict core_engine_core_engine_deliver_reply(struct core_engine_core_engine *self, const struct data_capability *cap, struct api_reply reply);
bool core_engine_core_engine_check_reply_admitted(struct core_engine_core_engine *self, const struct data_capability *cap, enum verdict *error);
// Check the owner before handing queued HTTP work to a transport in the same turn.
struct http_owner_option core_engine_core_engine_http_owner(struct core_engine_core_engine *self, const struct data_capability *cap);
struct api_work_data_capability_list core_engine_core_engine_released_http(struct core_engine_core_engine *self);
struct u64_list core_engine_core_engine_cancelled_work(struct core_engine_core_engine *self);
// Settle request `ticket` as a failed reply, unless `running` moved its deadline.
struct verdict_api_write_list_pair core_engine_core_engine_time_out(struct core_engine_core_engine *self, uint64_t ticket, bool running);
#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
// Pair the wall sample with the session's elapsed reading without advancing the session clock or
// spending its armed deadline.
bool core_engine_core_engine_refresh_wall_clock(struct core_engine_core_engine *self, struct slice *error);
bool core_engine_core_engine_sample_wall_clock(struct core_engine_core_engine *self, double elapsed, struct slice *error);
#endif
// Publish a change to the place, host resources or live time elements in one turn.
enum verdict core_engine_core_engine_update_host_facts(struct core_engine_core_engine *self, void (*update)(void *context, struct host_facts *), void *context);
// Retain accepted samples even when the session needs no refresh. The result tells the host
// whether to wake the session.
bool core_engine_core_engine_try_update_host_facts(struct core_engine_core_engine *self, bool (*update)(void *context, struct host_facts *, struct slice *error), void *context, bool *out, struct slice *error);
struct page_page core_engine_core_engine_window_page(struct core_engine_core_engine *self);
// Focus alone cannot make a hidden window visible.
enum verdict core_engine_core_engine_set_window_focus(struct core_engine_core_engine *self, bool focused);
// A kept window can report several restores in one sample after a retry.
enum verdict core_engine_core_engine_set_window_page(struct core_engine_core_engine *self, bool focused, bool hidden, bool kept, uint16_t restores);
// Backgrounding leaves the window's restoration history intact. Only a changed subscription needs
// a host drain.
bool core_engine_core_engine_set_window_visibility(struct core_engine_core_engine *self, bool focused, bool hidden, bool *out, struct action_fault_u32_event_error_trap *error);
bool core_engine_core_engine_publish_window_page(struct core_engine_core_engine *self, struct page_page page, bool *out, struct action_fault_u32_event_error_trap *error);
// A check has no arguments. All requests in a turn join the same transfer.
bool core_engine_core_engine_take_delivery_check(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_delivery_checked(struct core_engine_core_engine *self, uint8_t status, uint64_t seq, bool staged);
// Deliver each committed clipboard argument in action order.
void core_engine_core_engine_take_clipboard_writes(struct core_engine_core_engine *self, void (*write)(void *context, struct slice), void *context);
// Deliver committed cues in action order as indices into `exact_plan::HAPTIC_KINDS`.
void core_engine_core_engine_take_haptics(struct core_engine_core_engine *self, void (*emit)(void *context, uint8_t), void *context);
// The arguments that a mounted canvas passes its surface now: for each its name, its type and its
// value, each a little-endian `u32` length and that many bytes.
struct u8_list_option core_engine_core_engine_surface_args(struct core_engine_core_engine *self, uint32_t node, uint32_t generation);
// The directions of a scroll that `touch-action` leaves to the page when it starts on a mounted
// canvas: 1 for left and right, plus 2 for up and down.
struct u32_option core_engine_core_engine_surface_pans(struct core_engine_core_engine *self, uint32_t node, uint32_t generation);
// Pops the oldest queued `postMessage(text, target)` command in FIFO order.
struct surface_message_option core_engine_core_engine_pop_surface_message(struct core_engine_core_engine *self);
struct events core_engine_core_engine_work_events(struct core_engine_core_engine *self);
struct deadline_option core_engine_core_engine_issued_deadline(struct core_engine_core_engine *self);
struct verdict_option core_engine_core_engine_clock_due(struct core_engine_core_engine *self, struct f64_option by_ms);
struct verdict_bool_pair core_engine_core_engine_clock_due_armed(struct core_engine_core_engine *self, const struct armed_deadline *arm, double end, struct arrival_option arrival);
void core_engine_core_engine_live_due(struct core_engine_core_engine *self, double arrival_ms);
struct verdict_api_write_list_pair core_engine_core_engine_run_firing(struct core_engine_core_engine *self, struct due due, bool live, double cutoff, struct window_commit *windows);
struct verdict_bool_pair core_engine_core_engine_drive_due_with_live(struct core_engine_core_engine *self, double end, struct armed_deadline_ref_arrival_option_pair_option armed, struct f64_option pre_sampled_live);
struct data_capability core_engine_core_engine_capability(struct core_engine_core_engine *self, struct core_data_capability record);
// `stream` is the state of a shared provider call, which no resource's ticket tells.
bool core_engine_core_engine_admit(struct core_engine_core_engine *self, const struct data_capability *cap, struct ticket_state_option stream, enum verdict *error);
// A read-only check for hosts cancelling work as its owning screen retires. Delivery checks the
// capability again before applying a reply.
bool core_engine_core_engine_accepts_reply(struct core_engine_core_engine *self, const struct data_capability *cap);
// Timers already due have their own turns, even if the arriving data is refused.
struct arrival_option core_engine_core_engine_begin_arrival(struct core_engine_core_engine *self);
void core_engine_core_engine_fire_around_reply(struct core_engine_core_engine *self, struct arrival arrival);
enum verdict core_engine_core_engine_record_reply(struct core_engine_core_engine *self, const struct data_capability *cap, struct api_reply_option reply, struct arrival_option arrival, bool _replay);
void core_engine_core_engine_attach_validators(struct core_engine_core_engine *self, const struct data_capability *cap, struct slice_slice_pair_list *headers);
struct verdict_api_write_list_pair core_engine_core_engine_land_reply(struct core_engine_core_engine *self, const struct data_capability *cap, struct api_reply_option reply, struct f64_option sampled_now, bool auto_land);
// Update or clear one `exactSurface(name)` JSON record.
//
// Security invariants (LLP 1183.011 / LLP 1230 D8):
// - Refuses payloads over `MAX_SURFACE_BYTES` (16 MiB) before copying `json`.
// - When the active plan does not declare `exactSurface(name)`, ignores the update
//   with zero allocation / copy (unread records are not stored).
// - Validates JSON syntax, duplicate-key refusal, and schema conformance before storing,
//   preserving the previously committed record on refusal.
enum verdict core_engine_core_engine_set_surface_record(struct core_engine_core_engine *self, struct slice name, struct slice_option json);
// Update the wall-clock origin (`exactTime`).
enum verdict core_engine_core_engine_set_time(struct core_engine_core_engine *self, double epoch_at_zero, double utc_offset);
// Update delivery metadata (`exactDelivery`).
enum verdict core_engine_core_engine_set_delivery(struct core_engine_core_engine *self, struct delivery_facts delivery);
// ---- engine/core-engine/src/data/event_decoder.rs ----------------------------------------------

#if EXACT_LIVE_STREAMS
struct event_decoder_decoder event_decoder_decoder_new(bool ndjson);
// Whether the bytes stop inside a line that may hold a value. An event without its blank line is
// no event, so the other format has none.
bool event_decoder_decoder_unfinished(const struct event_decoder_decoder *self);
// Read up to the end of the next event. Return its data and the bytes after it.
bool event_decoder_decoder_next(struct event_decoder_decoder *self, struct u8_list bytes, struct slice_u8_list_pair_option *out, struct slice *error);
#endif
// ---- engine/core-engine/src/data/events.rs -----------------------------------------------------

#if EXACT_LIVE_STREAMS
struct slice spec_media(const struct spec *self);
struct stop events_failed(struct slice message);
// One row for each stream: its resource, `on_event`, `on_open`, `on_end`, `idle_ms`, `reconnect`
// and format (SSE, NDJSON or WebSocket), with `-` for an action it does not name.
struct slice events_live_declared(const struct events_live *self);
struct spec_option events_live_spec(const struct events_live *self, const struct plan *plan, struct slice resource);
void events_live_start(struct events_live *self, struct connection connection, uint32_t wait_ms);
void events_live_cancel(struct events_live *self, uint64_t ticket);
void events_live_stop(struct events_live *self, uint64_t id);
// The host keeps its connections across an open, so ids go on from the last one.
void events_live_reset(struct events_live *self);
// Keep the last request of `released` from the carrier, which reads one answer, when it opens a
// declared stream.
void core_engine_core_engine_divert_stream(struct core_engine_core_engine *self, struct api_work_data_capability_list *released);
void core_engine_core_engine_cancel_streams(struct core_engine_core_engine *self, struct u64_list tickets);
// Call after the carrier takes the requests and cancellations of the same turn. A stream whose
// arguments changed loses its value here, in a turn.
struct stream_command_list core_engine_core_engine_take_stream_commands(struct core_engine_core_engine *self);
// Run what one input of connection `id` causes. Input of a retired connection does nothing. `now`
// is any steady clock of the host, in milliseconds. It tells how long one lasted.
enum verdict core_engine_core_engine_stream_input(struct core_engine_core_engine *self, uint64_t id, struct stream_input input, double now);
// A callback can retire its own stream, so each turn checks the request again.
bool core_engine_core_engine_publish(struct core_engine_core_engine *self, const struct connection *connection, struct stream_turn turn, struct stop *error);
#endif
// ---- engine/core-engine/src/data/events/sockets.rs ---------------------------------------------

#if EXACT_LIVE_STREAMS && EXACT_SOCKET_STREAMS
// How many bytes can wait to leave when another message arrives.
enum : size_t { WAITING_BYTES = 1048576 };
// The session addresses each message to the connection that was open when an action sent it. The
// host has no such connection when it never opened or has ended since.
void events_live_message(struct events_live *self, struct api_work_data_capability work);
// Nobody will report the messages of a connection that ends.
void events_live_refuse_sends(struct events_live *self, struct connection *connection);
bool core_engine_core_engine_open_socket(struct core_engine_core_engine *self, uint64_t id, struct connection *connection, double now, struct stop *error);
// Answer the oldest message under way.
enum verdict core_engine_core_engine_message_sent(struct core_engine_core_engine *self, uint64_t id, bool sent);
void core_engine_core_engine_answer_refused(struct core_engine_core_engine *self);
#endif
// ---- engine/core-engine/src/data/subscriptions.rs ----------------------------------------------

// A product whose plan has no such stream carries none of the sharing (P9).
#define SHARED true
#if CORE_ENGINE_APP_MODULES
bool subscriptions_reads(struct state_session *session, const struct data_capability *reader);
bool subscriptions_shared_open(const struct subscriptions_shared *self, struct state_session *session);
struct size_option streams_answered_by(const struct streams *self, const struct data_capability *cap);
// UIKit can take the calls of several turns together, including due timers. AppKit and hosts
// without captured input supply their own activation.
struct api_call_data_capability_bool_content_owner_id_option_triple_list core_engine_core_engine_take_module_calls(struct core_engine_core_engine *self, bool activated);
struct api_call_data_capability_bool_content_owner_id_option_triple_list core_engine_core_engine_issued_calls(struct core_engine_core_engine *self, bool activated);
// The action whose input issued this call. Only a development build records it.
struct slice_option core_engine_core_engine_issuer(struct core_engine_core_engine *self, const struct data_capability *_cap);
// What a host may do with the ticket of a shared stream. Only the provider's call answers.
struct ticket_state_option core_engine_core_engine_stream_state(struct core_engine_core_engine *self, const struct data_capability *cap);
// Report a provider's call when its last reader leaves, whoever opened it.
struct u64_list core_engine_core_engine_cancelled_streams(struct core_engine_core_engine *self, struct u64_list cancelled);
// Settle every reader with the provider's last answer. `None` is any other call.
struct verdict_option core_engine_core_engine_end_stream(struct core_engine_core_engine *self, const struct data_capability *cap, const struct api_reply *reply);
// A provider lost its presenting owner while the mutation itself was still live.
enum verdict core_engine_core_engine_retire_module_call(struct core_engine_core_engine *self, const struct data_capability *cap);
// The first sample is numbered 1. A rejected proposal consumes no sequence. A new resource
// generation gets a fresh ticket, even for an identical source. A due timer advances the turn
// index and can cancel the stream before the sample lands.
enum verdict core_engine_core_engine_publish_module_value(struct core_engine_core_engine *self, const struct data_capability *cap, uint64_t sequence, struct plan_value value);
// Commit one value for every reader in one turn, so that nothing sees it at one of them and not
// yet at another. If that turn is refused, each reader takes it alone. When some accept it, one
// that cannot fails alone. `changed` gets the writes.
struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair core_engine_core_engine_take_sample(struct core_engine_core_engine *self, struct data_capability_list readers, const struct plan_value *value, struct f64_option now, struct u32_list *changed);
#endif
// ---- engine/core-engine/src/development/menus.rs -----------------------------------------------

#if ((EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT) && !(EXACT_CORE_PRODUCT || EXACT_ENGINE_DEVELOPMENT)) || EXACT_ENGINE_DEVELOPMENT
// A visible control can still be disabled. Dispatch checks that separately.
struct u32_option core_engine_core_engine_visible_mount(struct core_engine_core_engine *self, struct slot_id id);
#endif
// ---- engine/core-engine/src/dialogs.rs ---------------------------------------------------------

#if EXACT_NATIVE && EXACT_INVOKERS
void dialog_state_queue_back(struct dialog_state *self, struct u32_u32_pair source, struct u32_u32_pair target);
#endif
#if EXACT_NATIVE
void dialog_state_clear_open(struct dialog_state *self);
// Select native dialog presentation when the plan uses it, and enable `navigationBack` guard
// dispatch whenever the plan declares back guards.
bool core_engine_core_engine_select_dialog_commands(struct core_engine_core_engine *self, bool *out, struct slice *error);
void core_engine_core_engine_select_declared_back_guards(struct core_engine_core_engine *self);
void core_engine_core_engine_sync_dialog_open(struct core_engine_core_engine *self);
#endif
#if EXACT_NATIVE && EXACT_INVOKERS
struct opener_option core_engine_core_engine_idle_invoker(struct core_engine_core_engine *self, struct slot_id id);
#endif
#if EXACT_NATIVE
void core_engine_core_engine_collect_dialog_commands(struct core_engine_core_engine *self);
void core_engine_core_engine_resolve_dialog_commands(struct core_engine_core_engine *self);
size_t core_engine_core_engine_pending_dialog_command_count(struct core_engine_core_engine *self);
bool core_engine_core_engine_has_pending_dialog_commands(struct core_engine_core_engine *self);
void core_engine_core_engine_bind_dialog_revision(struct core_engine_core_engine *self, const struct scene_revision *revision);
// Does this revision carry commands even if a companion projects no table changes?
bool core_engine_core_engine_has_in_flight_commands(struct core_engine_core_engine *self);
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// Whether the dialog of a live request can still be asked to close.
bool core_engine_core_engine_takes_live_request(struct core_engine_core_engine *self, uint32_t node, bool _popover);
bool core_engine_core_engine_dialog_interrupts_pan(struct core_engine_core_engine *self, struct scene_target target);
// A redundant show before a deferred close must not replay after the close. Remove redundant
// shows from the checked batches before cancel or close handlers can append a new show.
bool core_engine_core_engine_begin_pan_request(struct core_engine_core_engine *self, bool projected_only);
#endif
#if EXACT_NATIVE
// Whether a `close` event ends an opening whose item the state no longer holds.
bool core_engine_core_engine_retires_close(struct core_engine_core_engine *self, uint32_t node);
// A queued Back invocation also fences dismissal before its revision is taken.
bool core_engine_core_engine_has_pending_dialog_show(struct core_engine_core_engine *self);
bool core_engine_core_engine_acknowledge_dialogs(struct core_engine_core_engine *self, struct acknowledgement shown, struct dialog_command_list *out, enum verdict *error);
void core_engine_core_engine_set_presented_dialogs(struct core_engine_core_engine *self, struct u32_list open);
#endif
// ---- engine/core-engine/src/drag.rs ------------------------------------------------------------

bool drag_owner_equal(const struct drag_owner *self, const struct drag_owner *other);
// ---- engine/core-engine/src/feeds.rs -----------------------------------------------------------

// Read `reply` before it is decoded. `Err` is the verdict of a reply that changes nothing.
bool feeds_reading_open(struct state_session *session, struct core_data_capability cap, struct core_data_target target, const struct api_reply *reply, struct f64_option (*now)(void *context), void *context, struct feeds_reading_option *out, enum verdict *error);
// Compare the decoded answer with what is on screen. `Err` is the verdict of a reply that stays
// unseen.
bool feeds_reading_decoded(struct feeds_reading *self, struct state_session *session, struct core_data_capability cap, const struct plan_value *answer, struct f64_option (*now)(void *context), void *context, enum verdict *error);
// Schedule the next ask once the reply has settled.
void feeds_reading_settled(const struct feeds_reading *self, struct state_session *session, bool answered);
// ---- engine/core-engine/src/forms.rs -----------------------------------------------------------

#if EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS
struct plan_value_plan_value_pair_option core_engine_core_engine_control_value(struct core_engine_core_engine *self, struct slot_id id, struct slice value);
#endif
#if CORE_ENGINE_FORM_CONTROLS
struct slice desktop_text(const struct snapshot_snapshot *scene, uint32_t node);
// The option at `node`, with the flags of the group that holds it.
struct field_choice_option desktop_option(const struct snapshot_snapshot *scene, uint32_t node, uint32_t group_flags);
#endif
#if CORE_ENGINE_FORM_CONTROLS && (!EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS)
struct menu_row_list desktop_choices_rows(const struct desktop_choices *self);
#endif
#if CORE_ENGINE_FORM_CONTROLS
struct desktop_choices_option desktop_choices_read(const struct snapshot_snapshot *scene, uint32_t node);
bool core_engine_core_engine_choice_target(struct core_engine_core_engine *self, uint32_t node, const struct field_choice *choice, struct scene_target_option *out, struct slice *error);
bool core_engine_core_engine_choose(struct core_engine_core_engine *self, uint32_t node, const struct field_choice *choice, bool *out, struct slice *error);
// What an edit that ends at once sends.
extern const struct event_kind_list COMMITTED;
struct scene_target_option core_engine_core_engine_form_target(struct core_engine_core_engine *self, uint32_t node);
// The value of an edit and the events that it sends.
struct slice_event_kind_list_pair_option core_engine_core_engine_control_edit(struct core_engine_core_engine *self, uint32_t node, struct control_edit edit);
#endif
#if EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS
struct form_state_option form_state_read(enum scene_kind kind, const struct properties_properties *properties);
#endif
// ---- engine/core-engine/src/gesture_commit.rs --------------------------------------------------

#if EXACT_NATIVE && !EXACT_CORE_PRODUCT
// Whether a condition has the layout pan of this element off (LLP 1215.003 D1). `exact check`
// refuses the condition on every native host, so a product does not link this.
bool gesture_commit_pan_off(const struct properties_properties *properties);
#endif
#if EXACT_NATIVE
struct f64_list_option gesture_commit_parse_n(struct slice s, size_t expected);
struct plan_value_option gesture_commit_mouse(struct slice value, struct f64_x2 edge);
// Whether the pointer is over an element, and the `HoverEvent`: the box under the pointer, or
// zeros once it has left, and whether the pointer is a pen.
struct plan_value_x2_option gesture_commit_hover_args(bool entered, struct slice value);
struct plan_value_list_option gesture_commit_parse_core_gesture_commit(enum native_event kind, struct slice value, struct f64_x2 edge, struct bool_x2 arg3);
#endif
#if EXACT_NATIVE && EXACT_SCROLL_DRAGS
// Ends the drag that this scroller's start began, even when the page has since covered or
// disabled the scroller. `value` holds the velocity on each axis, the offsets where it will stop
// and whether it still moves.
enum verdict core_engine_core_engine_dispatch_scroll_drag_end(struct core_engine_core_engine *self, struct scene_target target, uint64_t request, struct slice value, struct api_write_list *writes);
#endif
#if EXACT_NATIVE && EXACT_SNAP_CHANGES
// A scroller came to rest on other elements. `value` holds the node and the generation of the one
// on the block axis and then of the one on the inline axis, or `0,0` for none.
enum verdict core_engine_core_engine_dispatch_snap_change(struct core_engine_core_engine *self, struct scene_target target, uint64_t request, struct slice value, struct api_write_list *writes);
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS
// A release can follow a movement which covered or disabled its own target before the canvas
// received the resulting scene.
struct slot_id_option core_engine_core_engine_finishing_pan(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind);
#endif
#if EXACT_NATIVE
// Whether the plan's pointer events have `isPrimary` and `characterRange`.
struct bool_x2 core_engine_core_engine_pointer_names(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_dispatch_gesture(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind, enum event_kind event_kind, struct slice value, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/host_commands.rs ---------------------------------------------------

struct text_range text_range_new(struct u32_x2 offsets, enum range_mode mode);
// The host answers this ticket with what the field has selected. Zero asks for no answer.
uint32_t text_range_ticket(const struct text_range *self);
struct host_command_slice_reveal_target_option host_commands_element_command(struct slice name, struct plan_value_list args);
struct host_commands_text_replacement *host_commands_replacement(struct plan_value_list args);
uint64_t host_commands_page_zoom(double value);
#if EXACT_MAC_TEXT_EXPORT
struct slice_slice_pair *host_commands_text_export(struct plan_value_list args);
#endif
struct share_request_slice *host_commands_share(struct plan_value_list args, struct u32_option origin);
struct u8_x2 host_commands_alignment(const struct plan_value *block, const struct plan_value *inline_);
struct host_command_slice_reveal_target_option host_commands_reveal(struct state_session *session, struct plan_value_list args);
#if EXACT_NATIVE
// A sign-out in a `cancel` handler retires the launches before it.
void core_engine_core_engine_collect_before_cancel(struct core_engine_core_engine *self, enum event_kind event);
#endif
// Drain host commands in order (LLP 1258.001 D3).
void core_engine_core_engine_collect_host_commands(struct core_engine_core_engine *self, struct slot_id_option origin);
// UIKit can apply the current snapshot at rest before taking another. AppKit instead needs the
// pending end to answer it at the clip's offset.
void core_engine_core_engine_prepare_host_commands(bool data, bool edits, bool routes, uint32_t select, struct core_engine_core_engine *self);
struct slice_command_target_map core_engine_core_engine_command_targets(struct core_engine_core_engine *self);
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_LEVEL
// Gives every mounted element with this id, in the order of the page.
void core_engine_core_engine_named_elements(struct core_engine_core_engine *self, struct slice id, void (*each)(void *context, uint32_t), void *context);
#endif
#if CORE_ENGINE_APP_MODULES && EXACT_HOST_APPKIT
// The one element in the open with this id, as the origin of a call that presents beside it.
// Without exactly one, an origin that no element has.
struct content_owner_id core_engine_core_engine_named_origin(struct core_engine_core_engine *self, struct slice id);
#endif
// Resolve pending host commands (`focus("id")` against post-projection `id -> node` map) in exact
// authored order (`LLP 1258.001` D3).
void core_engine_core_engine_resolve_host_commands(struct core_engine_core_engine *self);
// ---- engine/core-engine/src/image_sizes.rs -----------------------------------------------------

struct slot_id_u32_pair_option core_engine_core_engine_webview_target(struct core_engine_core_engine *self, uint64_t session, struct scene_target target);
// Only the initial local load can request a document. Zero denotes cancellation on the wire.
struct u32_option core_engine_core_engine_webview_policy(struct core_engine_core_engine *self, uint64_t session, struct scene_target target);
#if EXACT_NATIVE || CORE_ENGINE_DOCUMENT_READER
struct slice_option core_engine_core_engine_document_source(struct core_engine_core_engine *self, struct slot_id slot);
// A shown document can still be delivering events while its replacement is pending.
bool core_engine_core_engine_webview_source_matches(struct core_engine_core_engine *self, uint64_t session, struct scene_target target, struct slice source);
#endif
#if EXACT_ANDROID_FRAMES
// Whether a load reports a document other than the one the frame asks for now.
bool core_engine_core_engine_stale_document(struct core_engine_core_engine *self, enum native_event kind, struct scene_target target, struct slice source);
#endif
// Accept an isolated height observation at the width of this frame (LLP 1253.002 D3). The natural
// width stays that of an `iframe`, 300 px.
bool core_engine_core_engine_webview_size(struct core_engine_core_engine *self, uint64_t session, struct scene_target target, uint32_t resource, float width, float height);
bool core_engine_core_engine_image_source(struct core_engine_core_engine *self, const struct text_node *row, struct u32_slice_u32_x2_option_bool_tuple_option *out, struct slice *error);
// A recycled row must report its dimensions even if it got the same picture.
void core_engine_core_engine_retire_image_sizes(struct core_engine_core_engine *self, const struct scene_revision *revision);
// Validate and apply a batch of host-reported natural image sizes against the shown scene.
enum verdict core_engine_core_engine_image_sizes(struct core_engine_core_engine *self, struct image_size_list sizes);
#if EXACT_CANVAS_IMAGES
// Validate and apply raw `exact_scene::NaturalImageSize` rows against `snapshot`.
enum verdict core_engine_core_engine_image_sizes_raw(struct core_engine_core_engine *self, const struct snapshot_snapshot *snapshot, struct natural_image_size_list sizes, struct u8_list arena);
#endif
enum verdict core_engine_core_engine_apply_image_sizes(struct core_engine_core_engine *self, uint64_t scene_session, uint64_t scene_revision, uint32_t scene_generation, struct image_size_list sizes, bool check_primary_snapshot);
// Live generation of host node `node` in the current mounted session, if mounted.
struct u32_option core_engine_core_engine_node_generation(struct core_engine_core_engine *self, uint32_t node);
// ---- engine/core-engine/src/input.rs -----------------------------------------------------------

// What a secure field's typed value is recorded as.
#define MASKED TEXT("•••")
#if EXACT_NATIVE
// Bound the key before decoding it, even in a session without a key receiver.
bool input_check_key_bytes(enum native_event kind, size_t len, struct slice *error);
#endif
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// Compound key and composition payloads can supply several values.
enum secure_edit input_mask(struct api_event *event);
#endif
struct verdict_option core_engine_core_engine_refused_at_posting(struct core_engine_core_engine *self, const struct api_event *event);
struct state_session_ref_slot_id_pair_option core_engine_core_engine_mounted_node(struct core_engine_core_engine *self, uint32_t node);
struct state_session_ref_slot_id_pair_option core_engine_core_engine_shown_node(struct core_engine_core_engine *self, uint32_t node, uint32_t generation);
bool core_engine_core_engine_is_secure_slot(struct core_engine_core_engine *self, struct state_session *session, struct slot_id id, struct sites_site site);
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// The event types into a password field.
bool core_engine_core_engine_secure(struct core_engine_core_engine *self, const struct api_event *event);
bool core_engine_core_engine_secure_node(struct core_engine_core_engine *self, uint32_t node);
#endif
struct slot_id_option core_engine_core_engine_test_target(struct core_engine_core_engine *self, struct slice name);
// Each text and input value in the node's subtree, in displayed order. A text node without a text
// binding contributes nothing; a password field's value is masked.
bool core_engine_core_engine_texts(struct core_engine_core_engine *self, uint32_t node, struct slice_list *out, enum verdict *error);
void core_engine_core_engine_drain(struct core_engine_core_engine *self);
#if EXACT_NATIVE
const struct scene_item *core_engine_core_engine_mounted_item(const struct snapshot_snapshot *scene, struct scene_target t);
// An app that hears a composition start hears its end, even if it disabled the field.
bool core_engine_core_engine_ends_composition(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind);
// The owner of a held key hears its release also when a sheet covers it or it is disabled.
struct slot_id_option core_engine_core_engine_key_slot(struct core_engine_core_engine *self, struct scene_target target, bool up);
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
bool core_engine_core_engine_admits_release(struct core_engine_core_engine *self, struct scene_target target, struct slice value);
#endif
#if EXACT_NATIVE
// A navigation's target: as a shown input's, but a link need not take input.
struct slot_id_option core_engine_core_engine_navigable(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind);
// As `navigable`. `reached` says that the control took input when the event was posted, so only
// the mount and the revision are judged.
struct slot_id_option core_engine_core_engine_admitted(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind, bool reached);
// Whether the control takes the event: nothing disables it, covers it or makes it inert.
bool core_engine_core_engine_reachable(struct core_engine_core_engine *self, const struct snapshot_snapshot *scene, struct scene_target t, enum native_event kind);
#endif
bool core_engine_core_engine_accepts_shown(struct core_engine_core_engine *self, struct scene_target target, const struct api_event *input);
struct slot_id_option core_engine_core_engine_displayed(struct core_engine_core_engine *self, struct scene_target target, bool (*accepts)(void *context, const struct snapshot_snapshot *, struct scene_target), void *context);
struct slot_id_option core_engine_core_engine_displayed_by(struct core_engine_core_engine *self, struct scene_target target, bool (*published)(void *context, struct core_engine_core_engine *, struct scene_target), void *published_context, bool (*accepts)(void *context, const struct snapshot_snapshot *, struct scene_target), void *accepts_context);
struct u32_option core_engine_core_engine_slot_generation(struct core_engine_core_engine *self, struct slot_id id);
struct event_kind_option core_engine_core_engine_edit_kind(struct core_engine_core_engine *self, struct slot_id id);
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
bool core_engine_core_engine_hostless_input(struct core_engine_core_engine *self);
#endif
bool core_engine_core_engine_authored_test(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_dispatch(struct core_engine_core_engine *self, struct api_event *event, struct api_write_list *writes);
#if !EXACT_ENGINE_DEVELOPMENT
enum verdict core_engine_core_engine_dispatch_event(struct core_engine_core_engine *self, struct api_event *event, struct api_write_list *writes);
#else
enum verdict core_engine_core_engine_dispatch_event(struct core_engine_core_engine *self, struct api_event *event, struct api_write_list *writes, struct development_detail *detail);
#endif
#if EXACT_NATIVE
enum verdict core_engine_core_engine_dispatch_native(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind, uint64_t request, struct builder *value, struct api_write_list *writes);
#endif
struct f64_option core_engine_core_engine_sample_turn_clock(struct core_engine_core_engine *self);
#if EXACT_NATIVE
enum verdict core_engine_core_engine_dispatch_native_dialog(struct core_engine_core_engine *self, struct scene_target target, enum event_kind event, uint64_t request, struct slice value, struct api_write_list *writes);
#endif
#if EXACT_ENGINE_DEVELOPMENT || CORE_ENGINE_POINTER_EVENTS || CORE_ENGINE_CONTACT_INPUT || (EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS))
struct plan_value input_pointer_record(struct slice pointer, struct f64_x2 arg1, struct f64_x2 arg2, double button, double buttons, double pressure, uint8_t flags, struct plan_value_option_x2 arg7);
#endif
// ---- engine/core-engine/src/input/access_focus.rs ----------------------------------------------

#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
// The cursor is on `target`, or outside this session when `value` is `none`. Each listener that
// it left hears `false` before each one that it entered hears `true`. A listener around both
// elements hears nothing.
enum verdict core_engine_core_engine_move_access_focus(struct core_engine_core_engine *self, struct scene_target target, struct slice value, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/input/back_guard.rs ------------------------------------------------

#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
bool back_guard_enabled(bool back_guards, const struct plan *plan);
enum verdict core_engine_core_engine_dispatch_back_guard(struct core_engine_core_engine *self, struct api_write_list *writes);
struct back_guard_option core_engine_core_engine_find_active_back_guard(struct core_engine_core_engine *self);
struct back_guard_option core_engine_core_engine_resolve_back_guard(struct core_engine_core_engine *self, bool _dispatch);
#endif
// ---- engine/core-engine/src/input/controls.rs --------------------------------------------------

#if EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS
struct plan_value controls_control_event(const struct plan_value *value, bool checked);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS)
struct plan_value controls_own_value(const struct properties_properties *props);
struct plan_value controls_toggle_event(const struct properties_properties *props, bool checked);
#endif
#if !EXACT_CORE_PRODUCT
// Whether the control already shows this value, so choosing it again reports nothing. A control
// without an authored value keeps none here and always reports.
bool controls_shows(enum scene_kind kind, const struct properties_properties *props, const struct plan_value *payload);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS)
struct plan_value_plan_value_pair_option controls_control_args(struct scene_kind_option node_kind, struct slice value, struct properties_properties_option (*properties)(void *context), void *context);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (!EXACT_CORE_PRODUCT || EXACT_FILE_INPUT || CORE_ENGINE_FORM_CONTROLS || (EXACT_NATIVE && EXACT_MAC_FILE_DROPS))
struct plan_value_option controls_picked_files(struct slice wire, bool multiple);
#endif
#if EXACT_NATIVE && EXACT_PASTE
// A host sends the copied files, one path a line, then a NUL and the pasted text.
struct plan_value_option controls_clipboard_event(struct slice wire);
#endif
#if EXACT_NATIVE && EXACT_PASTE_HTML
// The host sends `bytes` of HTML before the text. A plan whose handlers do not read it has no
// field for it.
struct plan_value_option controls_clipboard_html_event(struct slice wire, uint64_t bytes, bool field);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
// Whether a whole typed value is one choice of this control, as if a person had made it.
bool controls_settles_text(enum scene_kind kind);
bool controls_valid_settled_text(enum scene_kind kind, struct slice text, const struct properties_properties *properties);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
// A `min` or `max` in its kind's unit, or the minutes between the times a native picker offers.
// Linux offers every minute.
struct i64_option controls_limit(enum scene_kind kind, struct set *set, enum generated_prop_id id);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)
// A date as days since 1970-01-01, a time as minutes since midnight, and a local date and time as
// minutes since 1970-01-01T00:00.
struct i64_option controls_time_units(enum scene_kind kind, struct slice value);
bool controls_accepts_time(enum scene_kind kind, struct slice text, struct i64_option (*bound)(void *context, enum generated_prop_id), void *context);
#endif
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
// The bounds of a date or time control and its step in minutes as its scene row, whose floats
// count days exactly but not the minutes since 1970. A local date and time puts its minute of the
// day into the flags.
struct form_control_option controls_bounds_row(uint32_t node, enum scene_kind kind, struct i64_option (*bound)(void *context, enum generated_prop_id), void *context);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && EXACT_DYNAMIC_HOST
// Whether `showModal(id)` can open the element.
bool controls_is_dialog(const struct properties_properties *props);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT) && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
struct bool_bool_pair core_engine_core_engine_control_events(struct core_engine_core_engine *self, struct slot_id id, bool commit);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT) && (EXACT_ENGINE_DEVELOPMENT || (EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_FILE_CANCEL)))
enum verdict core_engine_core_engine_cancel_file_pick(struct core_engine_core_engine *self, struct slot_id id, struct api_write_list *writes);
#endif
// Deliver `Event::Text` to a date, time or colour control, matching UIKit's `input` then `change`
// order while enforcing canonical syntax, `min`/`max` bounds, and `readonly`.
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT) && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT) && !EXACT_ENGINE_DEVELOPMENT
enum verdict core_engine_core_engine_dispatch_settled_text(struct core_engine_core_engine *self, struct slot_id id, enum scene_kind kind, struct slice text, struct api_write_list *writes);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS) && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT) && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT) && EXACT_ENGINE_DEVELOPMENT
enum verdict core_engine_core_engine_dispatch_settled_text(struct core_engine_core_engine *self, struct slot_id id, enum scene_kind kind, struct slice text, struct api_write_list *writes, struct development_detail *detail);
#endif
// A press without a press handler toggles a checkbox or selects a radio. A typed edit specifies
// the new value directly.
#if !EXACT_CORE_PRODUCT && !EXACT_ENGINE_DEVELOPMENT
struct verdict_option core_engine_core_engine_dispatch_hostless_control(struct core_engine_core_engine *self, struct slot_id id, struct scene_kind_slice_pair_option edit, struct api_write_list *writes);
#endif
#if !EXACT_CORE_PRODUCT && EXACT_ENGINE_DEVELOPMENT
struct verdict_option core_engine_core_engine_dispatch_hostless_control(struct core_engine_core_engine *self, struct slot_id id, struct scene_kind_slice_pair_option edit, struct api_write_list *writes, struct development_detail *detail);
#endif
// ---- engine/core-engine/src/input/delivery.rs --------------------------------------------------

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
enum verdict core_engine_core_engine_deliver_key(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind, struct slice_plan_value_pair arg3, struct api_write_list *writes);
#endif
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES)
// Whether the action of a handler ends with a `TextRange` that the event supplies.
bool core_engine_core_engine_takes_text_range(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind);
#endif
enum verdict core_engine_core_engine_deliver_action_args(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind, struct plan_value_list extra_args, struct api_write_list *writes);
#if !(EXACT_ANDROID || EXACT_IOS)
enum verdict core_engine_core_engine_deliver_mouse(struct core_engine_core_engine *self, struct slot_id id, struct mouse_release release, struct api_write_list *writes);
#endif
enum verdict core_engine_core_engine_deliver_action(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind, struct plan_value_option payload, struct api_write_list *writes);
struct f64_option core_engine_core_engine_prepare_input(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_finish_input(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind, struct u32_option action, struct u32_list_action_fault_u32_event_error_trap_result result, struct api_write_list *writes);
#if EXACT_NATIVE
void core_engine_core_engine_install_field_policy(struct core_engine_core_engine *self);
void core_engine_core_engine_install_field_submit(struct core_engine_core_engine *self);
void core_engine_core_engine_install_key_receiver(struct core_engine_core_engine *self);
void core_engine_core_engine_install_hover_receiver(struct core_engine_core_engine *self);
struct key_length_check core_engine_core_engine_key_payload_bound(struct core_engine_core_engine *self);
struct native_decision core_engine_core_engine_native_decision(struct core_engine_core_engine *self);
#endif
// ---- engine/core-engine/src/input/fields.rs ----------------------------------------------------

// The app has made the field read-only, perhaps after the edit was sent.
bool core_engine_core_engine_locked_field(struct core_engine_core_engine *self, struct slot_id id);
#if EXACT_NATIVE
// A picker or a settled text can arrive before the host learns that its input is read-only.
bool core_engine_core_engine_locked_control(struct core_engine_core_engine *self, struct slot_id id);
#endif
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// A product without either bit gives no field a type.
bool passwords_typed(uint32_t select);
struct passwords *passwords_declared(const struct plan *plan);
// An unrecorded callback can change a field's type between turns.
void core_engine_core_engine_start_password_turn(struct core_engine_core_engine *self);
void core_engine_core_engine_sample_passwords(struct core_engine_core_engine *self);
void core_engine_core_engine_mask_passwords(struct core_engine_core_engine *self, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/input/frames.rs ----------------------------------------------------

#if (EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER
// A `FrameNavigation`. `state` says whether the page can go back, can go forward and is loading.
struct plan_value frames_navigation(struct bool_x3 state, struct slice_x5 texts);
#endif
#if ((EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER) && EXACT_NATIVE && EXACT_ANDROID_FRAMES
// Deliver a page's report. `None` leaves every other native event to its own receiver.
struct verdict_option core_engine_core_engine_frame_event(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind, struct slice value, struct api_write_list *writes);
// Three lines: the width of the frame, the height of its document at that width, and the declared
// source, which can hold line breaks.
struct f32_f32_slice_triple_option frames_fit(struct slice value);
// The id of the message, the origin that the platform gives, the declared source and the text.
struct event_kind_slice_plan_value_triple_option frames_message(struct slice value);
// Eight lines: the row of `FRAME_EVENTS`, the state bits, the address, the destination, the
// title, the error, its message and the declared source, which can hold line breaks.
struct event_kind_slice_plan_value_triple_option frames_report(struct slice value);
#endif
// ---- engine/core-engine/src/input/host_commands.rs ---------------------------------------------

// Emit the link's window intent before committing a local route (LLP 1212.002 D3).
struct verdict_option core_engine_core_engine_open_link_target(struct core_engine_core_engine *self, struct slice url, struct slice link_target);
struct slice_option_bool_pair_option core_engine_core_engine_window_target(struct state_session *session, const struct window_state *window, struct slice url, struct bool_option reuse);
void core_engine_core_engine_push_window_intent(struct core_engine_core_engine *self, struct windows_asked asked);
// Current shared app-level scheme preference (`0 = system`, `1 = light`, `2 = dark`).
uint8_t core_engine_core_engine_app_scheme(struct core_engine_core_engine *self);
#if EXACT_APPLE && EXACT_CORE_DYNAMIC
// The id of a reveal that no element on the screen answered, for a development host to report
// once.
struct slice_option core_engine_core_engine_take_missed_reveal(struct core_engine_core_engine *self);
#endif
// Drain resolved host commands on command-only turns (when `take_revision` returned `None`) or
// after revision acknowledgement (`LLP 1258.001` D3).
struct host_command_list core_engine_core_engine_take_host_commands(struct core_engine_core_engine *self);
// Drain host commands bound to an acknowledged revision (in exact post-apply order).
struct host_command_list core_engine_core_engine_take_acknowledged_host_commands(struct core_engine_core_engine *self, struct acknowledgement shown);
// ---- engine/core-engine/src/input/kinds.rs -----------------------------------------------------

#if EXACT_NATIVE && EXACT_READER_LINKS
// FrameNavigation for a blocked link in a document loaded with no base URL (LLP 1253.002).
struct plan_value kinds_reader_link(uint64_t request, struct slice destination);
#endif
#if EXACT_NATIVE
// Intrinsic measurements update layout without invoking a handler.
struct event_kind_option kinds_native_kind(enum native_event kind);
#endif
// ---- engine/core-engine/src/input/media.rs -----------------------------------------------------

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_VIDEO_PICTURE)
// `source` is what the player had loaded. An earlier event in the queue can replace it. A
// floating window outlives a change of the source, so its events carry an error's name. `seconds`
// holds the bits of a time or a length.
enum verdict core_engine_core_engine_dispatch_media(struct core_engine_core_engine *self, struct scene_target target, enum event_kind event, uint64_t seconds, struct slice source, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/input/observations.rs ----------------------------------------------

#if EXACT_GEOMETRY_OBSERVERS
void observations_measure(const struct core_session *core, const struct text_node *row, struct scene_site *site);
void observations_project(const struct plan *plan, uint32_t declaration, const struct core_session *core, const struct text_node *row, uint32_t node, struct scene_sides *sides);
struct plan_value_list_option observations_arguments(enum event_kind kind, struct scene_site site, struct slice value);
enum verdict core_engine_core_engine_observe(struct core_engine_core_engine *self, struct scene_target target, enum event_kind event, uint64_t request, struct slice value, struct api_write_list *writes);
bool readings_accept(struct readings *self, struct scene_target target, struct scene_site site);
#endif
// ---- engine/core-engine/src/input/selection.rs -------------------------------------------------

#if CORE_ENGINE_SELECTION_EVENTS
enum verdict core_engine_core_engine_dispatch_selection(struct core_engine_core_engine *self, struct scene_target target, enum event_kind kind, uint64_t revision, struct slice raw, struct api_write_list *writes);
#endif
#if CORE_ENGINE_SELECTION_EVENTS && EXACT_HOST_APPKIT
enum verdict core_engine_core_engine_dispatch_text_edit(struct core_engine_core_engine *self, struct scene_target target, struct slice raw, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/input/wheel.rs -----------------------------------------------------

#if EXACT_NATIVE && EXACT_HOST_APPKIT
enum : uint32_t { BACK = 1 };
enum : uint32_t { FORWARD = 2 };
struct plan_value_option wheel_record(struct slice value);
struct plan_value wheel_swipe_record(const struct history_swipe_payload *s);
struct history history_new(const struct router *router);
void history_follow(struct history *self, struct history before);
struct u64_option history_visit(const struct history *self);
uint32_t history_offered(const struct history *self, uint32_t allowed);
bool core_engine_core_engine_back_withheld(struct core_engine_core_engine *self);
void core_engine_core_engine_publish_history(struct core_engine_core_engine *self, struct scene_tables *tables, const struct node_numbers *numbers);
void core_engine_core_engine_retire_swipe(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_history_swipe(struct core_engine_core_engine *self, struct scene_target target, uint64_t visit, struct slice value, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/input/windows.rs ---------------------------------------------------

void window_commit_append(struct window_commit *self, struct window_commit next);
struct window_commit core_engine_core_engine_project_changes(struct core_engine_core_engine *self, struct u32_list slots, bool offset_only);
bool core_engine_core_engine_router_changed(struct core_engine_core_engine *self, struct u32_list slots);
// Publish a turn's scene, and its columns and entries where a mounted page asks for others.
void core_engine_core_engine_publish_turn(struct core_engine_core_engine *self, bool routed);
struct window_commit core_engine_core_engine_project_window(struct core_engine_core_engine *self, bool routed, bool offset_only);
void core_engine_core_engine_apply_changes(struct core_engine_core_engine *self, struct window_commit windows);
// ---- engine/core-engine/src/input_scroll.rs ----------------------------------------------------

struct f64_option input_scroll_finite(struct slice field);
// Settle an initial or resized virtualized viewport on its engine owner, before freezing the
// revision. No additional host input or action fires.
bool core_engine_core_engine_prepare_list_viewports(struct core_engine_core_engine *self, enum verdict *error);
bool core_engine_core_engine_prepare_list_viewport(struct core_engine_core_engine *self, struct slot_id id, bool placing, enum verdict *error);
#if EXACT_NATIVE
// Measure each viewport at its intended position before running the planner (LLP 1172.002.001). A
// changed request needs a full projection.
bool core_engine_core_engine_place_lists(struct core_engine_core_engine *self, bool offer_end, bool *out, enum verdict *error);
// A host's answer to a list's placement request, as `sequence epoch run applied offset cancelled`
// (LLP 1172.002.001 D2).
enum verdict core_engine_core_engine_placed(struct core_engine_core_engine *self, struct scene_observation record, struct slice text);
#endif
// The action that hears a row's swipe actions open and close.
struct u32_option core_engine_core_engine_swipe_toggle(struct state_session *session, struct slot_id id);
struct slot_id_option core_engine_core_engine_rested_target(struct core_engine_core_engine *self, uint32_t node, uint32_t generation, bool hostless);
struct slot_id_option core_engine_core_engine_scrollend_target(struct core_engine_core_engine *self, uint32_t node, uint32_t generation, bool hostless);
bool core_engine_core_engine_scroll_event(struct core_engine_core_engine *self, uint32_t node, struct scroll_motion motion, struct api_write_list *writes, struct api_scroll_position_option *out, enum verdict *error);
bool core_engine_core_engine_scroll(struct core_engine_core_engine *self, uint32_t node, struct scroll_motion motion, struct f64_bool_pair_option native_range, struct api_write_list *writes, struct scroll_outcome_option *out, enum verdict *error);
// Where the children of a scroller end, from the start of its port.
double core_engine_core_engine_children_end(struct state_session *session, struct slot_id id, const struct scroll_port *port, bool horizontal);
bool core_engine_core_engine_scroll_action(struct core_engine_core_engine *self, struct slot_id id, double previous, struct api_scroll_position position, double drawn, struct along axis, struct api_write_list *writes, bool *out, enum verdict *error);
bool core_engine_core_engine_scroll_window(struct core_engine_core_engine *self, struct slot_id id, struct window_target target, double offset, struct api_write_list *writes, struct api_scroll_position_option *out, enum verdict *error);
enum verdict core_engine_core_engine_report_scroll(struct core_engine_core_engine *self, struct scene_observation record, struct slice text, struct api_write_list *writes);
enum verdict core_engine_core_engine_observed(struct core_engine_core_engine *self, struct scene_observation record, struct u8_list value, struct api_write_list *writes);
#if EXACT_NATIVE
// A list's outstanding placement request as its scene row (LLP 1172.002.001).
void input_scroll_placement_row(struct scene_sides *sides, uint32_t node, enum scene_kind kind, const struct core_plan_paint_reader *core, struct slot_id id);
#endif
// ---- engine/core-engine/src/journal.rs ---------------------------------------------------------

struct api_write_list journal_initial_writes(const struct plan *plan, struct state_session *session);
struct api_write journal_write(const struct plan *plan, uint32_t slot, const struct plan_value *value);
// Capture each write's source before the next handler replaces the write PCs.
void core_engine_core_engine_append_writes(struct core_engine_core_engine *self, struct u32_list slots, struct api_write_list *writes);
// Keep the values that the next recorded turn wrote, if nothing needs their text now: hiding a
// password searches it, and a development build shows it.
bool core_engine_core_engine_hold_writes(struct core_engine_core_engine *self, struct u32_list slots);
enum verdict core_engine_core_engine_record_with_arrival(struct core_engine_core_engine *self, struct api_cause cause, enum verdict verdict, struct api_write_list writes, struct arrival_option arrival);
enum verdict core_engine_core_engine_record_turn(struct core_engine_core_engine *self, struct api_cause cause, enum verdict verdict, struct api_write_list writes, struct arrival_option arrival);
// ---- engine/core-engine/src/later.rs -----------------------------------------------------------

#if EXACT_LATER_ROWS
// A revision without the rows that can wait. A command of the same turn can name any row, so then
// none waits.
struct scene_revision core_engine_core_engine_without_later_rows(struct core_engine_core_engine *self, struct scene_revision revision);
bool core_engine_core_engine_later_rows(struct core_engine_core_engine *self, struct scene_revision_option *out, struct slice *error);
#endif
// ---- engine/core-engine/src/lib.rs -------------------------------------------------------------

enum : size_t { QUEUE_BOUND = 16 };
// Whether a product's plan, by its links, can create, remove or move nodes after boot or change
// its route: the engine's `EDITS` selection.
bool core_engine_edits(const struct core_plan_links *links);
// Whether a product's plan, by its links, declares a router: the engine's `ROUTES` selection. A
// plan with a region and no router can move nodes but never changes its route.
bool core_engine_routes(const struct core_plan_links *links);
#if !EXACT_ANDROID
extern const struct row_pair_config ROW_PAIR_CONFIG_DEFAULT;
#endif
// Ends the turn of an input that is not dispatched. A failure of the work that was due before it
// is the turn's verdict.
enum verdict core_engine_core_engine_refuse_input(struct core_engine_core_engine *self, enum verdict refused, enum verdict due);
#define CORE_ENGINE_CORE_ENGINE_HOST_REVEALS (EXACT_HOST_APPKIT || EXACT_LIST_REVEALS || EXACT_IOS)
// The app may reuse admission for this immutable input and these resolved links.
bool core_engine_core_engine_product_with(struct plan_input shared, uint64_t id, struct host_inputs host, struct core_plan_links links, bool (*admit)(void *context, struct plan_input, struct core_plan_links, struct boot_admitted *out, struct slice *error), void *context, struct core_engine_core_engine *out, struct slice *error);
// Open an engine for a plan and links that were admitted before.
bool core_engine_core_engine_with_admission(bool (*admit)(void *context, struct boot_admitted *out, struct slice *error), void *context, uint64_t id, struct host_inputs host, struct core_engine_core_engine *out, struct slice *error);
bool core_engine_core_engine_build_shell(struct boot_admitted admitted, uint64_t id, struct window_state (*make_window)(void *context, struct slice_size_map), void *context, struct host_config host, struct core_engine_core_engine *out, struct slice *error);
enum verdict core_engine_core_engine_enqueue(struct core_engine_core_engine *self, struct api_event event, bool _secure, bool _captured);
// Set the display grid before opening this session. Sibling scenes inherit it.
void core_engine_core_engine_set_border_grid(struct core_engine_core_engine *self, struct border_grid grid);
// Install a host preference store before the first open. A store is scoped to this engine, never
// shared implicitly between applications.
void core_engine_core_engine_set_root_settings(struct core_engine_core_engine *self, struct root_settings *store);
#if EXACT_SWITCH_CONTROL
// Install the platform's fitted switch frame before the first open.
bool core_engine_core_engine_set_switch_size(struct core_engine_core_engine *self, float width, float height, struct slice *error);
#endif
// Opt-in native button caption sizing policy (`LLP 1258.003` D1).
void core_engine_core_engine_set_native_button_sizing(struct core_engine_core_engine *self, bool enabled);
// Configure whether initial `open()` boots via `Router::launch_rooted` (secondary windows without
// parent or sibling tab history, `LLP 1212.003` D1).
void core_engine_core_engine_set_rooted(struct core_engine_core_engine *self, bool rooted);
// Enable dynamic `Entry.backGuarded` computation on route entries (LLP 1212 D3).
bool core_engine_core_engine_select_back_guards(struct core_engine_core_engine *self, struct slice *error);
// Preserve portable symbol roles and `app.forma` `icon|...` tokens in `ImageSource.kind = 2` for
// path-drawing hosts instead of collapsing to Apple SF Symbol names (`LLP 1224.000` D2).
void core_engine_core_engine_set_portable_symbols(struct core_engine_core_engine *self, bool enabled);
bool core_engine_core_engine_open_kept_scoped(struct core_engine_core_engine *self, struct slice url, struct u8_list bytes, struct slice_option account, struct slice *out, struct model_refusal *error);
// The index the next recorded turn takes.
uint64_t core_engine_core_engine_recorded(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_record(struct core_engine_core_engine *self, struct api_cause cause, enum verdict verdict, struct api_write_list writes);
#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
// Sample Unix milliseconds, UTC offset and place at open and on host refresh.
void core_engine_core_engine_set_wall_clock(struct core_engine_core_engine *self, bool (*sample)(struct host_facts *, struct f64_f64_pair *out, struct slice *error));
#endif
bool core_engine_core_engine_open_with_seed(struct core_engine_core_engine *self, struct slice url, const struct kept_image *kept_seed, struct slice *out, struct model_refusal *error);
struct capability_info core_engine_core_engine_info(const struct data_capability *capability);
enum verdict core_engine_core_engine_post(struct core_engine_core_engine *self, struct api_event event);
enum verdict core_engine_core_engine_run(struct core_engine_core_engine *self);
bool core_engine_core_engine_sync(struct core_engine_core_engine *self, struct api_question question, struct answered *out, enum verdict *error);
enum verdict core_engine_core_engine_deliver(struct core_engine_core_engine *self, const struct data_capability *capability, struct api_reply reply);
struct api_work_data_capability_list core_engine_core_engine_take_work(struct core_engine_core_engine *self);
struct u64_list core_engine_core_engine_take_cancelled(struct core_engine_core_engine *self);
// Queued input runs first; a refused sample then leaves the viewport and publication.
enum verdict core_engine_core_engine_resize(struct core_engine_core_engine *self, struct api_viewport viewport);
#if CORE_ENGINE_NAMES_ISSUERS
struct slice_option core_engine_core_engine_take_measure_error(struct core_engine_core_engine *self);
#endif
enum verdict core_engine_core_engine_acknowledge(struct core_engine_core_engine *self, struct acknowledgement shown);
enum verdict core_engine_core_engine_refuse(struct core_engine_core_engine *self, struct acknowledgement shown);
bool core_engine_core_engine_open(struct core_engine_core_engine *self, struct slice url, struct slice *out, struct model_refusal *error);
struct slice core_engine_core_engine_url(struct core_engine_core_engine *self);
struct api_turn_list core_engine_core_engine_turns(struct core_engine_core_engine *self, uint64_t from);
uint64_t core_engine_core_engine_next_turn_index(struct core_engine_core_engine *self);
void core_engine_core_engine_forget_turns(struct core_engine_core_engine *self, uint64_t before);
#if CORE_ENGINE_NAMES_ISSUERS || EXACT_ANDROID_DIAGNOSTICS
struct slice_option core_engine_core_engine_next_limit(struct core_engine_core_engine *self);
#endif
bool core_engine_core_engine_take_revision(struct core_engine_core_engine *self, struct scene_revision_option *out, struct slice *error);
// ---- engine/core-engine/src/motion_results.rs --------------------------------------------------

#if EXACT_MOTION_RESULTS
void rewrites_side(const struct side *side, struct rewrites *self);
bool motion_results_changes(const struct scene_revision *revision, uint32_t node);
// Remember the tickets that this revision, or a turn without one, hands to the host.
void core_engine_core_engine_await_motions(struct core_engine_core_engine *self, struct u32_u32_pair_list tickets);
// Note which awaited elements a new revision changes or removes.
void core_engine_core_engine_note_motions(struct core_engine_core_engine *self, const struct scene_revision *revision);
// Forget the tickets of a revision that the host refused. It never saw them.
void core_engine_core_engine_drop_motions(struct core_engine_core_engine *self, struct acknowledgement shown);
// The host's `finished`, or `cancelled` for a motion that a later change took over. `seen` is the
// revision that the host showed. If a later one changed the element, the answer comes from before
// that change and nothing runs.
struct verdict_option core_engine_core_engine_finish_motion(struct core_engine_core_engine *self, uint64_t seen, uint64_t ticket, struct slice outcome, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/native.rs ----------------------------------------------------------

#if EXACT_NATIVE
struct u32_option native_modal_target(struct u64_scene_invocation_slice_pair_map rows, uint32_t node);
bool native_is_return_default(const struct properties_properties *props);
struct bool_option native_content_scroll_bar(const struct chrome *bar);
void native_remove_named_node(struct slice_u32_set_map *names, struct slice_option name, uint32_t node);
// Native dialog rows depend on the whole subtree, including text changed by an edit.
bool native_needs_dialogs(const struct plan *plan);
#endif
#define HOST_POPOVERS (EXACT_HOST_APPKIT || EXACT_ANDROID_CANVAS)
#define UIKIT_BAR_MENUS (!HOST_POPOVERS && (!EXACT_CORE_PRODUCT || EXACT_BAR_MENUS))
#if EXACT_NATIVE
// The mode of a popover: `manual` (0), `hint` (1) or `auto` (2).
uint32_t native_popover_mode(const struct columns_value *popover);
uint32_t native_popover_default_closedby(const struct columns_value *popover);
#endif
#if EXACT_NATIVE && (EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT))
void core_engine_core_engine_inherit_modal_panels(struct core_engine_core_engine *self, const struct snapshot_snapshot *shown);
// On the Android canvas, the scene carries the modal policy. Only a popover opening uses HTML
// mode defaults.
uint32_t core_engine_core_engine_popover_closedby(struct core_engine_core_engine *self, const struct scene_dialog *row);
#endif
#if EXACT_NATIVE
bool publication_sites_dialog_entry(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct host_row *host, struct dialog_entry *out, struct slice *error);
// The node's held facts replaced by its entry.
void dialogs_apply(struct dialogs *self, uint32_t node, struct dialog_entry entry);
#endif
#if EXACT_NATIVE && EXACT_INVOKERS
bool dialogs_invoker(const struct dialogs *self, uint32_t node);
#endif
#if EXACT_NATIVE
bool dialogs_has_dialog_binding(const struct dialogs *self, uint32_t node);
bool dialogs_in_dialog(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node);
void dialogs_remove(struct dialogs *self, uint32_t node);
// The direction of the root decides the inline side of every popover.
bool dialogs_turns(const struct dialogs *self, const struct snapshot_snapshot *_scene, uint32_t _node);
// A dialog's title and actions can depend on any other descendant. A changed id can retarget a
// command or menu outside the delta.
bool dialogs_independent(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node, const struct dialog_entry *next);
// A layout update may keep a dialog's derived rows when the node still contributes the same
// facts. Nested presentations take the full walk.
bool dialogs_keeps_dialog(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node, const struct dialog_entry *next);
struct context_menu_option dialogs_menu_for(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node, const struct dialog_entry *entry);
// The dialog, part, context-menu, and command invocation rows, replacing those the tables held.
bool dialogs_publish(const struct dialogs *self, struct scene_tables *tables, struct native_tables_option links, const struct node_numbers *numbers, const struct published_rows *rows, const struct reader_projection *reader, const struct core_session *_core, struct slice *error);
bool native_has_dialog_prop(const struct properties_properties *props);
void native_record_gesture(struct scene_sides *sides, uint32_t node, const struct text_node *row, const struct computed_style *style, const struct paint_inputs *paint, struct presentation_presentation presentation);
#endif
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
void native_record_colour_scope(struct scene_sides *sides, uint32_t node, const struct paint_inputs *paint);
#endif
// ---- engine/core-engine/src/native/decorations.rs ----------------------------------------------

#if EXACT_NATIVE && EXACT_FIELD_DECORATIONS
bool decorations_publish(const struct plan *plan, struct scene_sides *sides, uint32_t node, const struct properties_properties *props, const struct column_link *columns, struct slice *error);
#endif
// ---- engine/core-engine/src/native/details.rs --------------------------------------------------

#if EXACT_NATIVE && EXACT_INVOKERS
// Each term with its descriptions in a `dl`, as in `4,5:6 7:8`.
struct slice details_groups(const struct reader_projection *reader, struct slot_id list);
#endif
// ---- engine/core-engine/src/native/navigation.rs -----------------------------------------------

uint32_t route_tree_facts(const struct route_tree *self, uint32_t id);
struct u32_list route_tree_children(const struct route_tree *self, uint32_t id);
#if EXACT_NATIVE
bool navigation_node_in_subtree(const struct reader_projection *reader, const struct node_numbers *numbers, uint32_t node, struct slot_id root);
// What a product with a native bar holds. Without one in its links a product holds no tree, and
// the code that reads or draws one is not compiled into it.
const struct core_engine_navigation_navigation *navigation_with_bar_4294967295_core_engine_navigation_navigation_ref(const struct core_engine_navigation_navigation *tree);
// What a product with a native bar holds. Without one in its links a product holds no tree, and
// the code that reads or draws one is not compiled into it.
struct core_engine_navigation_navigation *navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(struct core_engine_navigation_navigation *tree);
// What a product with a native bar holds. Without one in its links a product holds no tree, and
// the code that reads or draws one is not compiled into it.
struct core_engine_navigation_navigation_option navigation_with_bar_4294967295_core_engine_navigation_navigation(struct core_engine_navigation_navigation_option tree);
bool helpers_projection_publish_bars_and_dialogs(struct helpers_projection *self, const struct core_session *core, const struct node_numbers *numbers, struct u64_set pushed, const struct plan *plan, bool dialogs, struct native_tables_option links, struct slice *error);
struct core_engine_navigation_navigation core_engine_navigation_navigation_new(const struct plan *plan, bool drawn_bars, bool modal_back);
bool core_engine_navigation_navigation_extract(uint32_t node, const struct text_node *row, struct sites_site site, const struct plan *plan, struct u32_list_option children, struct nav_update *out, struct slice *error);
bool core_engine_navigation_navigation_node(struct core_engine_navigation_navigation *self, const struct host_row *host, struct scene_kind_sites_site_pair site, const struct plan *plan, struct slice *error);
void core_engine_navigation_navigation_apply(struct core_engine_navigation_navigation *self, uint32_t node, struct nav_update update);
void core_engine_navigation_navigation_remove(struct core_engine_navigation_navigation *self, uint32_t node);
// The page beneath the page `key` in the same stack.
const struct scene_entry *core_engine_navigation_navigation_beneath(uint64_t key, const struct scene_sides *sides);
// The element that a route's page grows out of, on the page beneath in the same stack.
struct u32_option core_engine_navigation_navigation_source_beneath(const struct core_engine_navigation_navigation *self, const struct reader_projection *reader, const struct node_numbers *numbers, const struct nav_route *route, struct slice name, const struct scene_sides *sides);
bool core_engine_navigation_navigation_publish(struct core_engine_navigation_navigation *self, const struct reader_projection *reader, const struct node_numbers *numbers, struct scene_sides *sides, struct u64_set pushed, const struct plan *plan, struct u32_slice_pair_list *out, struct slice *error);
struct u32_u32_slice_option_triple core_engine_navigation_navigation_search_item(const struct core_engine_navigation_navigation *self, const struct reader_projection *reader, const struct node_numbers *numbers, uint32_t field, uint32_t route, uint32_t header);
struct slice_slice_slice_triple core_engine_navigation_navigation_chrome_item_spec(const struct core_engine_navigation_navigation *self, uint32_t node, const struct scene_sides *sides);
// Length-prefixed UTF-8 encoding (`<tlen>:<title><slen>:<symbol><llen>:<label>`) so arbitrary
// authored text (including `U+0000`) round-trips unambiguously across the scene wire.
struct slice navigation_encode_chrome_spec(struct slice title, struct slice symbol, struct slice label);
#endif
// ---- engine/core-engine/src/native/navigation/items.rs -----------------------------------------

#if EXACT_NATIVE
enum : uint32_t { ITEMS_SELECTED = 512 };
enum : uint32_t { SEGMENT = 131072 };
uint32_t core_engine_navigation_navigation_find_back_control(const struct core_engine_navigation_navigation *self, uint32_t route, struct slice back_name, const struct scene_sides *sides);
// `search` says that the page's navigation item has room for a search controller.
void core_engine_navigation_navigation_publish_toolbar(const struct core_engine_navigation_navigation *self, const struct reader_projection *reader, const struct node_numbers *numbers, struct scene_sides *sides, uint32_t route, bool search);
// The tabs of the header's tab list, each with the list it belongs to.
void core_engine_navigation_navigation_publish_segments(const struct core_engine_navigation_navigation *self, struct scene_sides *sides, uint32_t list, uint32_t route, uint32_t header);
struct chrome_item_slice_pair_option core_engine_navigation_navigation_bar_item(const struct core_engine_navigation_navigation *self, const struct scene_sides *sides, uint32_t id, uint32_t route, uint32_t bar, size_t ordinal, uint32_t flags);
#endif
// ---- engine/core-engine/src/native/navigation/shared.rs ----------------------------------------

#if EXACT_NATIVE && EXACT_ROUTE_FLIGHTS
struct slice_option shared_name(const struct text_node *row);
void shared_names_set(struct shared_names *self, uint32_t node, struct slice_option name);
// Give each element the one of the same name on the page beneath. A name that a page has twice
// pairs nothing (D1).
void shared_names_publish(const struct shared_names *self, const struct reader_projection *reader, const struct node_numbers *numbers, struct scene_sides *sides);
struct slice_option core_engine_navigation_navigation_shared_name(const struct core_engine_navigation_navigation *self, uint32_t node);
#endif
// ---- engine/core-engine/src/native/present.rs --------------------------------------------------

#if EXACT_NATIVE
bool present_field(struct scene_sides *sides, uint32_t node, struct f32_x2 margins, struct sites_site site, struct slice_option control, const struct text_node *source, struct native_tables_option linked, struct slice *error);
void present_press_feedback(struct scene_sides *sides, uint32_t node, uint32_t flags, const struct paint_inputs *paint);
bool present(const struct core_plan_paint_reader *core, struct scene_sides *sides, struct f32_x2 arg2, uint32_t node, enum scene_kind kind, const struct text_node *row, const struct computed_style *style, const struct paint_inputs *paint, struct presentation_presentation presentation, struct slice *error);
#endif
// ---- engine/core-engine/src/native/transfer.rs -------------------------------------------------

#if EXACT_NATIVE
void transfer_publish_drop(uint32_t node, const struct properties_properties *props, struct scene_sides *sides, struct u32_x3 preview);
bool transfer_publish_drag_offer(uint32_t node, const struct properties_properties *props, struct scene_sides *sides, struct plan *plan, struct sites_site site, struct slice *error);
#endif
// ---- engine/core-engine/src/native_menus.rs ----------------------------------------------------

#define POPOVER_ERR TEXT("UIKit requires a named popover, alert dialog, button menu or link menu")
#if EXACT_NATIVE
struct u32_option_option menus_find(struct u32_option_slice_u32_option_map_map menus, struct u32_option at, const struct scene_delta_text *name);
struct u32_option menus_route(const struct reader_projection *reader, uint32_t node);
struct u32_option menus_parent(const struct reader_projection *reader, uint32_t node);
struct scene_delta_text_option menus_context_id(const struct properties_properties *props);
// UIKit's order for the rows of the menu this trigger opens.
uint32_t menus_menu_order(const struct properties_properties *props);
bool dialogs_menus(const struct dialogs *self, const struct reader_projection *reader, const struct scene_sides *sides, bool (*item_at)(void *context, uint32_t, const struct scene_item **out, struct slice *error), void *context, struct menus_menus *out, struct slice *error);
// The menu of that name in the navigation entry of `node`, else in the closest entry around it.
// The menus of other entries are out of reach.
bool menus_menus_nearest(const struct menus_menus *self, const struct reader_projection *reader, uint32_t node, const struct scene_delta_text *name, struct u32_option *out, struct slice *error);
bool menus_menus_resolve(const struct menus_menus *self, const struct reader_projection *reader, uint32_t node, const struct properties_properties *props, struct context_menu_option *out, struct slice *error);
#endif
// ---- engine/core-engine/src/orientation.rs -----------------------------------------------------

#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
struct orientation_request_option orientation_request(const struct text_node *row);
struct orientation_holders orientation_holders_of(const struct plan *plan);
void orientation_holders_open(struct orientation_holders *self);
void orientation_holders_count(struct orientation_holders *self, uint32_t site, uint8_t mask, bool add);
struct orientation_holder_option orientation_holders_remove(struct orientation_holders *self, struct slot_id id);
void orientation_holders_activate(struct orientation_holders *self, struct slot_id id, struct orientation_holder holder, struct orientation_holder_option old, struct slice_list *lines);
void orientation_holders_commit(struct orientation_holders *self, struct slice_list *lines);
void orientation_holders_feedback(struct orientation_holders *self, uint8_t base, uint8_t natural, uint8_t observed, struct slice_list *lines);
// The host supplies the effective manifest and platform masks and the natural direction. Zero
// denotes missing platform feedback, never a desired direction.
struct orientation_option core_engine_core_engine_observe_orientation(struct core_engine_core_engine *self, uint8_t manifest, uint8_t platform, uint8_t natural, uint8_t observed);
void core_engine_core_engine_refresh_orientation(struct core_engine_core_engine *self);
#endif
// ---- engine/core-engine/src/origin_hooks.rs ----------------------------------------------------

// The `lang` of an element, or of the nearest element around it that has one.
struct slice_option origin_hooks_lang(const struct reader_projection *reader, struct slot_id element);
// Whether the engine has an open session.
bool core_engine_core_engine_is_open(struct core_engine_core_engine *self);
// The decoded plan this engine runs.
const struct plan *core_engine_core_engine_plan(struct core_engine_core_engine *self);
// Current committed elapsed session clock in milliseconds.
double core_engine_core_engine_now_ms(struct core_engine_core_engine *self);
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
// Let actions ask the host where a field draws a range of its text.
void core_engine_core_engine_read_ranges(struct core_engine_core_engine *self, struct f64_x4_option (*reader)(void *context, struct u32_x2, struct u32_x2), void *context);
#endif
// Only actions that read geometry need the current root-relative frames.
void core_engine_core_engine_sync_geometry_frames(struct core_engine_core_engine *self);
void core_engine_core_engine_refresh_frames(struct state_session *session, struct publication_state *view, const struct inspection_state *_inspect);
#if !(EXACT_ANDROID || EXACT_IOS)
struct plan_value core_engine_core_engine_mouse_record(struct publication_state *view, struct state_session *session, uint32_t node, struct mouse_release release);
// The place of a pointer in the padding box of an element.
struct f64_x2 core_engine_core_engine_release_offset(struct publication_state *view, struct state_session *session, uint32_t node, struct mouse_release release);
#endif
// How far a scroller's content has travelled across and down.
struct f64_x2 core_engine_core_engine_travel(struct state_session *session, const struct node_numbers *numbers, struct slot_id id);
// Read a root slot's committed value by its declared Contract name.
const struct plan_value *core_engine_core_engine_slot_by_name(struct core_engine_core_engine *self, struct slice name);
// Read a root derive's committed value by its declared Contract name.
const struct plan_value *core_engine_core_engine_derive_by_name(struct core_engine_core_engine *self, struct slice name);
// Read a scalar resource's settled value by its declared Contract name.
const struct plan_value *core_engine_core_engine_resource_by_name(struct core_engine_core_engine *self, struct slice name);
// Whether the resource `name` shows an answer for its present arguments.
bool core_engine_core_engine_resource_is_current(struct core_engine_core_engine *self, struct slice name);
struct slot_id_list core_engine_core_engine_mounted_slots(struct core_engine_core_engine *self, const struct reader_projection *reader);
// Install the delivered plan's development site table; release products omit this call.
bool core_engine_core_engine_development_sites(struct core_engine_core_engine *self, struct u8_list bytes, struct slice *error);
// Visit each live node's `(slot, host_id, test_id)` when the session or epoch moved past `since`,
// returning the new `(session_id, epoch)`.
struct u64_u64_pair_option core_engine_core_engine_test_identifiers(struct core_engine_core_engine *self, struct u64_u64_pair_option since, void (*f)(void *context, uint32_t, uint32_t, struct slice), void *context);
// The instant of a published `time` node, in Unix milliseconds, and its format.
struct f64_slice_pair_option core_engine_core_engine_live_time(struct core_engine_core_engine *self, uint32_t node);
// Give a host metadata change the same acknowledgement as a visible edit.
bool core_engine_core_engine_metadata_revision(struct core_engine_core_engine *self, struct scene_revision *out, struct slice *error);
// Whether a text edit for this displayed field target is waiting in the input queue.
bool core_engine_core_engine_field_edit_queued(struct core_engine_core_engine *self, struct scene_target target);
#if EXACT_NATIVE
// Post a field value or composition observation with capture-time privacy policy.
enum verdict core_engine_core_engine_post_observation(struct core_engine_core_engine *self, struct shown_input input);
#endif
// ---- engine/core-engine/src/publication.rs -----------------------------------------------------

// An authored placeholder belongs to its enclosing visit. An outlet's generated `empty=` box is a
// sibling of the visits and already selected.
bool publication_pane_matches(const struct reader_projection *reader, struct slot_id slot, const struct scene_entry *pane, struct u64_scene_entry_slice_pair_map entries);
void publication_side(const struct side *side, struct scene_sides *sides, const void *row);
void publication_insert(const struct side *side, struct scene_sides *sides, const void *row, struct slice text);
// The kind of a control whose plan sets no property word, as the kernel answers it.
extern const enum control_kind UNNAMED_CONTROL;
// The whole projection; with `KEYED`, the index of keyed rows a structural revision reads is kept
// beside it.
bool publication_sites_project(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct routing_entries *entries, struct node_numbers *numbers, struct helpers_projection *out, struct slice *error);
struct stacking_inputs publication_sites_stacking_inputs(const struct core_plan_paint_reader *core, const struct text_node *row, enum scene_kind kind, struct sites_site site);
void publication_sites_keep_paint_order(struct publication_sites *self, uint32_t node, const struct scene_sides *held, struct scene_sides *new);
// One node's item and side rows.
bool publication_sites_row(struct publication_sites *self, const struct core_plan_paint_reader *core, struct host_row host, struct scene_sides *sides, struct scene_item *out, struct slice *error);
bool publication_sites_row_with_site(struct publication_sites *self, const struct core_plan_paint_reader *core, struct host_row host, struct scene_kind_sites_site_pair arg3, struct scene_sides *sides, struct scene_item *out, struct slice *error);
// ---- engine/core-engine/src/publication/accents.rs ---------------------------------------------

struct accents_option accents_new(const struct plan *plan, struct core_plan_links links);
const struct text_node *accented_row(const struct accented *self);
struct computed_style_option accented_style(const struct accented *self, const struct computed_style *style);
// Give the sides that the box's colour paints the pair.
struct border_paint accented_border(const struct accented *self, struct border_paint border);
// Replace the roles of a row that follow `accent-color`. The answer is the row, if the colour of
// its text is one of them.
struct accented_option publication_sites_accent(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct text_node *row, struct paint_inputs *paint);
// The colour that a part of a drawing inherits. It resolves where it is drawn, as text does.
struct vector_color publication_sites_drawn_accent(struct publication_sites *self, const struct core_plan_paint_reader *core, struct slot_id part, struct vector_color colour);
// Add the rows whose colours change with an `accent-color` around them, which the delta does not
// name. The nodes stay known in case that is refused.
void publication_sites_add_accented(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list *changed);
void accents_show(struct accents *self, struct slot_id id);
// The accent in the last scene, where the scene has that table.
struct scope_color_option accents_published(const struct helpers_projection *last, uint64_t node);
struct layout_output accents_paired(struct layout_output layout, struct u32_x2 arg1);
// The pair of a role in an accent, or its own where no element sets one.
struct u32_x2 accents_follow(struct u32_x2 own, struct accent_use how, struct u32_x2_option accent);
// ---- engine/core-engine/src/publication/hover.rs -----------------------------------------------

#if (EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)) && !EXACT_NO_SCENE_COLOURS
extern const struct u32_x2_u32_pair CANVAS_TEXT;
#endif
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
// A light and dark pair, or a role, with `own` as the element's text colour.
struct u32_x2_u32_pair hover_resolve(struct hover_colour colour, struct u32_x2_u32_pair own);
struct hover_feedback_option publication_sites_hover_row(struct publication_sites *self, const struct looks *looks, const struct core_session *core, const struct text_node *row, struct sites_site site, uint32_t node, const struct paint_inputs *paint);
#endif
// ---- engine/core-engine/src/publication/sites.rs -----------------------------------------------

// Whether the product can compute a style that a transform publishes.
#define PUBLICATION_SITES_MOVES MOVES
bool publication_sites_new(struct plan *shared, struct slice_size_map _uses, struct core_plan_links links, struct publication_sites *out, struct slice *error);
#if EXACT_ATOM_PRESS
bool publication_sites_hears_atoms(struct publication_sites *self, struct sites_site site);
#endif
bool publication_sites_kind(const struct plan *plan, struct sites_site s, const struct text_node *row, bool hidden_text, struct scene_kind_sites_site_pair *out, struct core_fault *error);
// A site's literal control type, read from the plan these sites were made from.
struct slice_option publication_sites_control(struct publication_sites *self, struct sites_site site);
bool publication_sites_button_caption(struct publication_sites *self, const struct core_session *core, const struct text_node *row);
struct tint_option publication_sites_image_paint(struct publication_sites *self, const struct core_session *core, const struct text_node *row, uint32_t kind, struct u32_x2_option ink, struct tint_option tint);
struct scene_kind_sites_site_pair_option publication_sites_authored(struct publication_sites *self, struct slot_id id);
struct scene_kind_sites_site_pair_option publication_sites_site(struct publication_sites *self, const struct core_session *core, struct slot_id id);
// ---- engine/core-engine/src/publication/structure.rs -------------------------------------------

struct structure_splice structure_splice_new(size_t at, size_t end, size_t depth, struct structure_slot_list slots);
// How many held items the new run keeps.
size_t structure_splice_held(const struct structure_splice *self);
// The new run's length.
size_t structure_splice_len(const struct structure_splice *self);
// The free entries of an item table of `len` items, so that the next insertion copies none.
size_t structure_spare(size_t len);
// A region ends when the changes in length cancel. Only the final region can resize the
// projection, and then it visits through the shifted tail.
struct slot_id_list_size_list_pair structure_install_splices(struct scene_item_list *items, struct structure_fresh_list *fresh, struct structure_splice_list splices);
// Index every held range by its old place, once the splices are in order.
void structure_built_index_held(struct structure_built *self);
// The splice whose run keeps the held item at `i`, and its offset in that run.
struct size_size_pair_option structure_built_holder(const struct structure_built *self, size_t i);
// Whether the held item at `i` is replaced and kept by no run.
bool structure_built_drops(const struct structure_built *self, size_t i);
// A held item's place in the new preorder: a kept item sits in the run that keeps it, which sits
// before the held item at its start, after any splice at the same place that comes before it; any
// other keeps its own.
struct size_size_size_triple structure_built_place(const struct structure_built *self, size_t i);
// A run of created items is contiguous in the new preorder. A moved subtree between two such runs
// contributes its entire width.
void structure_built_fresh_runs(const struct structure_built *self, void (*visit)(void *context, struct size_size_size_triple, struct size_range), void *context);
// Only the rebuilt items can be out of order. Merge them at run boundaries because a fresh run
// contains no held item.
struct scene_item_ref_list structure_built_ordered_items(const struct structure_built *self);
#if EXACT_NATIVE
bool structure_built_stage_nav(struct structure_built *self, const struct helpers_projection *last, struct u64_set pushed, const struct snapshot_snapshot *scene);
// Every changed parent is rebuilt, so checking the held paths covers inserts inside a dialog as
// well as edits and removals.
bool structure_built_stage_menus(struct structure_built *self, const struct helpers_projection *last, const struct snapshot_snapshot *scene);
// Direct delta parts for `walk_native` when no native chrome/composition overlays apply (`LLP
// 1250.003` D1: eliminates double `Tables::clone` and `placed()` full-scene maps).
struct scene_item_ref_list_scene_sides_removal_list_triple structure_built_native_change(struct structure_built *self);
// Add the rows of nodes that this change leaves in place.
void structure_built_add_rows(struct structure_built *self, struct scene_sides rows);
// The native producer returns the upserts after validation. They contain every created row and
// rebuilt side upsert.
void structure_built_retain_native_rows(struct structure_built *self, struct scene_sides rows);
#endif
// Install the revision's rows in the last projection once it is published: the host numbers, the
// rebuilt and removed rows, each splice, and the place of every row a splice moved.
#if EXACT_NATIVE
bool structure_built_install(struct structure_built self, const struct core_session *core, struct node_numbers *numbers, struct helpers_projection *last, struct u64_set pushed, const struct plan *plan, struct slice *error);
#else
bool structure_built_install(struct structure_built self, const struct core_session *core, struct node_numbers *numbers, struct helpers_projection *last, struct slice *error);
#endif
#if EXACT_NATIVE
// Whether the snap and reorder rows of the nodes that `built` keeps stand. A splice keeps each
// surviving node under the same parent.
bool publication_sites_keeps_scene_wide(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, const struct structure_built *built);
// A run can change its paragraph's glyphs and a caption can change its button's face. Search only
// the original updates because appended ancestors can have earlier slots.
void publication_sites_add_parents(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list *updates);
#endif
// The revision `change` makes against `last`, or `None` for a change only a walk can publish,
// which the take then builds from the whole projection and counts: a node moved to another
// parent; a changed parent inside another parent's run (moved or removed with it); two runs that
// overlap, or at one place unless the first is an insertion at the end of a deeper parent's
// children; a created subtree holding a node the delta did not create; a back action added to or
// removed from a node that stays. New host numbers are staged in the order the walk issues them.
bool publication_sites_structure(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct pending_change change, struct u64_scene_entry_slice_pair_map entries, struct structure_built_option *out, struct slice *error);
// The created subtree under `id`, numbered `n`, in preorder: the indices of its items in
// `built.fresh`, or `None` where it holds a node the delta did not create.
bool publication_sites_created(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, struct staged_numbers *staged, struct slot_id_list created, struct slot_id id, uint32_t n, struct slot_id_u32_pair_list *pending, struct slot_id_list *ids, struct structure_built *built, struct size_range_option *out, struct slice *error);
// One held node's record rebuilt, with its new child list where its children changed: published
// when it differs, with its children, and each side row that differs.
#if EXACT_NATIVE
bool publication_sites_rebuild(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, size_t i, uint32_t node, struct text_node row, struct u32_list_option children, struct scene_sides *fresh, struct structure_built *built, struct slice *error);
#else
bool publication_sites_rebuild(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct helpers_projection *last, size_t i, uint32_t node, struct text_node row, struct u32_list_option children, struct scene_sides *fresh, struct structure_built *built, struct slice *error);
#endif
// The navigation entries, each visit's naming the first keyed node in the new preorder whose key
// is the visit's, against the held ones.
bool publication_sites_entries(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct helpers_projection *last, const struct node_numbers *numbers, struct structure_built *built, struct u64_scene_entry_slice_pair_map declared, struct slice *error);
bool structure_stage_children(const struct node_numbers *numbers, const struct reader_projection *reader, struct staged_numbers *staged, struct slot_id_list ids, struct u32_list *out, struct slice *error);
// An app can remove the empty pane of a split without a route change. The pane is then no visit
// that waits for its outlet, and on the selected stack it would hold back the root.
void structure_unstack_if_absent(struct scene_entry *pane);
// A row's navigation key, as the walk reads it (including `navigationSplit="placeholder"`
// sentinels per `LLP 1212.003` D1).
struct u64_option structure_key_of(const struct text_node *row);
// The number of the nearest strict ancestor of `row` with a back action.
bool structure_outlet(const struct reader_projection *reader, const struct node_numbers *numbers, struct staged_numbers *staged, const struct text_node *row, struct u32_option *out, struct slice *error);
// For each entry, whether it lies on the heaviest strictly increasing run of the present values
// below `n`, by a prefix-maximum tree over the values.
struct bool_list structure_heaviest_increasing(struct size_option_list values, uint64_t (*weight)(void *context, size_t), void *context, size_t n);
// ---- engine/core-engine/src/publication/structure/back_guards.rs -------------------------------

#if EXACT_NATIVE
void publication_sites_apply_back_guards(struct publication_sites *self, const struct core_session *core, struct slot_id_option (*slot_of)(void *context, uint32_t), void *context, struct u64_scene_invocation_slice_pair_map _invocations, struct u64_scene_entry_slice_pair_map *entries);
#else
void publication_sites_apply_back_guards(struct publication_sites *self, const struct core_session *core, struct slot_id_option (*slot_of)(void *context, uint32_t), void *context, struct u64_scene_entry_slice_pair_map *entries);
#endif
// ---- engine/core-engine/src/publication/update.rs ----------------------------------------------

#if EXACT_NATIVE
// The transforms of the nodes that only moved, each with its new offset. A node joins the updated
// rows if its transform is more than an offset or another row reads the offset.
struct scene_sides publication_sites_moves(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct helpers_projection *last, struct pending_change *change);
// The last projection with only the rows the pending delta updates in place rebuilt.
bool publication_sites_update(struct publication_sites *self, const struct core_plan_paint_reader *core, struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list updates, const struct routing_entries *entries, struct helpers_projection *out, struct slice *error);
#endif
// The rows the pending delta updates, rebuilt beside the last projection without changing it:
// each node's record and side rows that differ, ordered as the comparison of whole projections
// orders them. `None` for a row that decides or decided a visit's node or outlet: an entry's node
// or outlet, and where the product can edit nodes or change its route (`navigation`), a row with
// or held as having a key or back action. A product that can do neither has no visit a row can
// decide.
#if EXACT_NATIVE
bool publication_sites_update_in_place(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list *updates, bool navigation, struct snapshot_snapshot_ref_u64_set_pair arg6, struct helpers_staged_option *out, struct slice *error);
#else
bool publication_sites_update_in_place(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list *updates, bool navigation, struct helpers_staged_option *out, struct slice *error);
#endif
// ---- engine/core-engine/src/publication_helpers.rs ---------------------------------------------

#if EXACT_NATIVE
const struct scene_tables *helpers_projection_as_ref(const struct helpers_projection *self);
void helpers_route_insets(uint32_t node, struct scene_sides *sides, struct f32_x4 edges, bool ignores_bottom);
void helpers_mount_view_reader(const struct core_session *core, struct slot_id slot, uint32_t node, struct scene_sides *sides);
// Say how far above the box `id` the control is whose press its row shows.
void publication_sites_place_press(struct publication_sites *self, struct scene_sides *sides, uint32_t node, const struct core_session *core, struct slot_id id, uint32_t owner);
bool publication_sites_publish_controls(struct publication_sites *self, struct helpers_projection *projection, const struct core_session *core, const struct node_numbers *numbers, const struct routing_entries *entries, struct slice *error);
#endif
struct scene_kind_sites_site_pair_option publication_sites_repeated_site(struct publication_sites *self, uint32_t declaration);
uint32_t helpers_header_flags(const struct plan *plan, struct sites_site site, const struct text_node *row);
bool helpers_custom_segments(uint32_t role, const struct text_node *row);
#define PICKERS (EXACT_NATIVE && (EXACT_DATE_INPUT || !(EXACT_CORE_PRODUCT || EXACT_ANDROID_CANVAS || EXACT_CANVAS_DRAW)))
// Whether a date or time input is `readonly`. Android's picker button reads this from its own
// flag. UIKit and AppKit pickers have no read-only mode, so Core publishes theirs disabled.
bool helpers_read_only_picker(enum scene_kind kind, const struct properties_properties *properties);
uint32_t helpers_editor_flags(enum scene_kind kind, const struct text_node *row);
// Whether the node is held as keyed below an outlet or as having a back action.
bool helpers_keyed_holds(const struct helpers_keyed *self, uint32_t node);
void helpers_keyed_walked_with_key(struct helpers_keyed *self, const struct host_row *host, struct u64_option key);
// Make `node` a keyed node below an outlet, or no longer one.
void helpers_keyed_put(struct helpers_keyed *self, uint32_t node, struct u64_u32_pair_option keyed);
// Whether a row carries `navigationSplit="placeholder"` (`LLP 1212.003` D1).
bool helpers_is_split_placeholder(const struct text_node *row);
bool helpers_has_back_action(const struct text_node *row);
// Whether a row carries a navigation key, a back action, or a split placeholder.
bool helpers_navigates(const struct text_node *row);
struct slice helpers_fault(struct core_fault e);
void helpers_sort_removals(struct removal_list *removals);
#if EXACT_NATIVE || EXACT_TIER2_TEXT
// Whether `id` is one of `rows`, the updated rows in ascending slot order.
bool helpers_is_updated(const struct core_session *core, struct text_node_list rows, struct slot_id id);
#endif
struct slot_id_stacking_inputs_pair_list_option publication_sites_check_stacking_updates(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list updates);
// Once the updated inputs agree, keep ranks when no edited parent held a stacking descendant and
// all new inputs are neutral. Retain new dynamic inputs.
struct slot_id_stacking_inputs_pair_list_option publication_sites_structure_keeps_stacking(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct helpers_projection *last, const struct pending_change *change, const struct node_numbers *numbers);
// Install only the changed records, upserts, and removals into `last`.
void helpers_staged_install(struct helpers_staged self, struct helpers_projection *last, struct scene_sides rows, struct removal_list removals);
// Resolve the corners that follow the box around, and remember the box that has them.
void publication_sites_round(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct text_node *row, struct paint_inputs *paint);
// Add the boxes whose corners change with a box around them, which the delta does not name.
// Without a delta every row is published. The boxes stay known in case that is refused.
void publication_sites_add_concentric(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, struct helpers_projection_ref_text_node_list_mut_pair_option change);
#if EXACT_NATIVE
// Whether the snap rows of the nodes that did not change stand beside the changed `items`, `rows`
// and `removals`. A changed port decides the rows of the areas inside it. A moved wrapper places
// its areas, and scroll spacing can change outside the node delta: either compares each held row
// with the current one. No other area can gain a row, because a node's declaration decides
// whether it scrolls.
bool publication_sites_keeps_snap(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct size_scene_item_pair_list items, const struct scene_sides *rows, struct removal_list removals);
void publication_sites_snap_row(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct reader_projection *reader, const struct text_node *row, struct scene_sides *sides);
void publication_sites_publish_scene_wide(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, struct scene_item_list_option items, struct scene_sides *sides);
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_IOS)
// The policy of a mounted row. An edge with a computed border is the author's only while the
// border has a value: with `none` the separator is back.
uint32_t helpers_grouped_edges(uint32_t policy, const struct computed_style *style);
#endif
// ---- engine/core-engine/src/publish.rs ---------------------------------------------------------

#if EXACT_NATIVE
struct bool_option_slot_id_option_pair publish_scroll_binding(const struct reader_projection *reader, const struct chrome *bar);
#endif
#if !EXACT_ANDROID
// Enable or disable opt-in virtualized list row replacement pairs (`LLP 1251.000`).
void core_engine_core_engine_set_row_pairs(struct core_engine_core_engine *self, struct row_pair_config_option config);
struct u32_list core_engine_core_engine_virtualized_list_node_ids_with(struct core_engine_core_engine *self, const struct node_numbers *numbers);
void core_engine_core_engine_attach_row_pairs(struct core_engine_core_engine *self, struct scene_revision *next, const struct node_numbers *numbers);
#endif
enum verdict core_engine_core_engine_settle(struct core_engine_core_engine *self, struct acknowledgement shown, bool present);
#if EXACT_NATIVE
bool core_engine_core_engine_finish_native_delta(struct core_engine_core_engine *self, struct scene_revision_option next, struct scene_revision_option *out, struct slice *error);
struct scene_revision_option core_engine_core_engine_with_dialog_commands(struct core_engine_core_engine *self, struct scene_revision_option next);
// A revision built from the pending delta's rows (in place or structurally, updating the kept
// native chrome and dialogs beside the projection), or from a whole projection where only a walk
// can publish it, then compared against the producer's tables.
bool core_engine_core_engine_walk_native(struct core_engine_core_engine *self, bool allowed, struct scene_revision_option *out, struct slice *error);
bool core_engine_core_engine_walk_navigation(struct core_engine_core_engine *self, bool allowed, bool retry, struct scene_revision_option *out, struct slice *error);
#endif
bool core_engine_core_engine_freeze_revision(struct core_engine_core_engine *self, const struct scene_revision *next, struct slice *error);
void publication_sites_update_stacking_inputs(struct publication_sites *self, struct helpers_projection *projection, struct slot_id_list removed, struct slot_id_stacking_inputs_pair_list created);
#if EXACT_NATIVE
// A new stacking context can change ranks outside the edited subtree. Recompute ranks from the
// staged projection in tree order. Its host records and side tables already reflect the pending
// delta. With `removed`, the retained inputs of every other node stand.
bool publication_sites_restack(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, struct helpers_projection *next, struct slot_id_list_option removed, struct slice *error);
#endif
// ---- engine/core-engine/src/range_commits.rs ---------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
// An app cannot build a `TextRange`, so the host wrote every word of this one.
struct range_commit_option range_commit_new(uint64_t ticket, struct u8_list args);
#endif
#if (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES) && EXACT_NATIVE
// The `TextRange` an action receives.
struct plan_value range_commits_range(struct u32_x2 offsets, struct slice text);
// The host's `start end #text`.
struct plan_value_option range_commits_parse(struct slice words);
// The host's `status` or `status start end #text` as a `RangeResult`.
struct plan_value_option range_commits_result(struct slice answer);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
// Turn the commits into host commands before a carrier takes the other sends. A test of the app
// answers them itself.
void core_engine_core_engine_collect_range_commits(struct core_engine_core_engine *self);
#endif
#if (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES) && EXACT_NATIVE
// Settle the mutation whose commit the host has answered.
enum verdict core_engine_core_engine_finish_range_commit(struct core_engine_core_engine *self, uint64_t ticket, struct slice answer, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/refusal.rs ---------------------------------------------------------

// The refusal of the last resize, by the solver's name and with its fix, if it was refused so: as
// `open` refuses the same layout at boot.
struct model_refusal_option core_engine_core_engine_resize_refusal(struct core_engine_core_engine *self);
// Keep why a measurement was refused, for a development host to display.
void core_engine_core_engine_explain_measure(struct core_engine_core_engine *self, struct action_fault_u32_event_error_trap _error);
// The diagnostic key for a recorded action or layout refusal.
struct slice_option core_engine_core_engine_refusal(struct core_engine_core_engine *self, uint64_t turn);
// The mounted handler and its original refusal, for a host to display.
const struct action_refusal *core_engine_core_engine_action_refusal(struct core_engine_core_engine *self, uint64_t turn);
// Why layout refused the last recorded turn, with the action of that turn if it had one.
struct slice_option core_engine_core_engine_layout_error(struct core_engine_core_engine *self);
// Display a refused input after rollback, even when the host has no turn inspector.
struct slice core_engine_core_engine_turn_error(struct core_engine_core_engine *self, enum verdict verdict);
struct action_refusal action_refusal_new(struct u32_option action, struct action_fault_u32_event_error_trap error, bool retry);
// Format the recorded failure only when the host asks to display it.
struct slice action_refusal_message(const struct action_refusal *self, const struct plan *plan);
struct refusal_reason_verdict_pair refusal_reason_delivery(struct u32_option action, struct action_fault_u32_event_error_trap error);
struct slice refusal_reason_key(const struct refusal_reason *self);
// ---- engine/core-engine/src/reorder.rs ---------------------------------------------------------

#if EXACT_NATIVE
enum verdict core_engine_core_engine_dispatch_native_reorder_drop(struct core_engine_core_engine *self, struct scene_target target, struct slice value, struct api_write_list *writes);
#endif
struct slot_id_plan_value_x3_pair_option core_engine_core_engine_prepare_drop(struct core_engine_core_engine *self, uint32_t node, uint32_t generation, struct reorder_drop_payload p);
bool core_engine_core_engine_is_list(struct core_engine_core_engine *self, struct state_session *session, struct slot_id slot);
struct list_anchor_option core_engine_core_engine_list_anchor(struct core_engine_core_engine *self, struct scene_target target);
struct list_destination_option core_engine_core_engine_resolve_list_anchor(struct core_engine_core_engine *self, const struct list_anchor *anchor);
bool reorder_named(const struct text_node *row, struct slice id);
bool reorder_slot_live(const struct reader_projection *reader, struct slot_id id);
struct f64_option reorder_carried_num(const struct properties_properties *props, enum generated_prop_id prop);
struct slot_id_list reorder_children(const struct reader_projection *reader, struct slot_id parent);
struct section_row_list_option reorder_section_rows(const struct core_plan_paint_reader *core, const struct reader_projection *reader, struct slot_id list, struct slice id);
// Each tile of a mounted grid with its key, in order. A grid with a repeated key has no answer.
struct slot_id_slice_pair_list_option reorder_tiles(const struct core_plan_paint_reader *core, const struct reader_projection *reader, struct slot_id list);
// A list's length, and where a first item goes while it is empty. An empty destination has no
// mounted wrapper to supply the release target.
struct u32_f32_pair reorder_extent(const struct core_plan_paint_reader *core, struct slot_id list);
#if EXACT_NATIVE
// Whether `row` alone can give a list its first reorder rows: a handle, or a list that shares its
// items with others.
bool publication_sites_starts_reorder(struct publication_sites *self, const struct text_node *row);
// Whether a list reads the change of the held `row`. A list with reorder rows reads the
// properties and the child order of itself and of every node inside it, but no place, size or
// text. A grouped list without such rows can gain them from the same changes. It also reads
// `display`, which the compiler takes above the list but not inside it.
bool publication_sites_reads_reorder(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, const struct text_node *row, bool reordered);
// A rebuilt node keeps the reorder row that a list gave it.
void publication_sites_keep_reorder(struct publication_sites *self, uint32_t node, const struct scene_sides *held, struct scene_sides *fresh);
// Whether each list with reorder rows keeps what is no property of its nodes: its length and
// first place, or in a grouped list whether a node above it disables its handles.
bool publication_sites_keeps_lists(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last);
void reorder_publish_reorder(const struct core_plan_paint_reader *core, const struct reader_projection *reader, const struct node_numbers *numbers, struct scene_kind_sites_site_pair_option (*site_of)(void *context, struct slot_id), void *context, struct scene_sides *sides);
#endif
// Hand each part to `publish` with its flags. Bit 0 says that the list is one grouped section.
// Bit 1 says that a list lifts its selected rows together, and that a row is one of them. Bit 2
// says that the list is a grid of mounted tiles.
void reorder_collect_reorder(const struct core_plan_paint_reader *core, const struct reader_projection *reader, const struct node_numbers *numbers, struct sites_site_option (*site_of)(void *context, struct slot_id), void *site_of_context, void (*publish)(void *context, struct reorder_part, uint32_t), void *publish_context);
// ---- engine/core-engine/src/reveal_results.rs --------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// The ticket that a command after a reveal carries.
struct u32_option reveal_results_ticket(struct slice command, struct plan_value_list args);
// The ticket that a command after a `setSelectionRange` carries.
struct u32_option reveal_results_selection_ticket(struct slice command, struct plan_value_list args);
// Run the action of one command, unless it has run or can no longer run.
enum verdict core_engine_core_engine_finish_reveal(struct core_engine_core_engine *self, uint64_t ticket, struct slice outcome, struct api_write_list *writes);
enum verdict core_engine_core_engine_run_result(struct core_engine_core_engine *self, uint64_t ticket, struct slice outcome, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/routing.rs ---------------------------------------------------------

#if EXACT_NATIVE
void routing_entries_project_search(struct routing_entries *self, struct visit_placement search, const struct router *router);
#endif
void routing_entries_interaction(struct routing_entries *self, uint64_t visit, struct slot_id slot, bool live);
void routing_entries_attach(struct routing_entries *self, struct visit_placement inspector);
void routing_entries_detach(struct routing_entries *self, uint64_t visit);
struct u64_u64_pair_option routing_inspected_pair(const struct router *router, const struct routing_entries *entries, const struct plan *plan);
// The location table's spelling of a router's top visit, which an action may have written in
// another spelling: `None` when the table refuses it. A router write is admitted by this rule and
// a committed router's URL is spelled by it.
struct slice_option routing_spelled(const struct plan *plan, const struct router *router);
struct viewport_geometry routing_viewport_geometry_from_fold(struct constraints viewport, const struct env_viewport_fold *fold, uint32_t preferences);
enum width_class routing_width_class(struct constraints viewport);
// Inspect the committed scene reader for outlet `(x_px, width_px, rtl)` and whether any
// `navigationSplit="placeholder"` box is mounted (`LLP 1212.003` D1).
struct u32_u32_bool_bool_tuple routing_outlet_geometry(struct state_session *session, uint32_t fallback_width);
// True iff resizing between `old` and `next` crosses any `plan.route_splits` `min_width`
// threshold (`LLP 1212.000` D2; O(S), zero work when `route_splits` is empty per P1/P9).
bool routing_split_thresholds_crossed(const struct plan *plan, struct constraints old, struct constraints next);
enum scene_presentation routing_scene_presentation(enum stack_presentation p);
// A committed router has a top visit and a representable order for each entry. The URL is the
// location table's spelling of the top visit and never the raw visit: `None` when the table
// refuses it, as it can a launch's. A product that links no router (`ROUTES` false) has none, and
// links none of this.
struct slice_routing_entries_pair_option routing_projection(const struct plan *plan, struct state_session *session, struct viewport_geometry geom);
// Check a router link, or drop it at compile time: a run-time drop keeps its tables linked.
void routing_link(struct core_plan_links *links);
// The router link an engine's session runs: the product's, and beside its check the location
// table's check of the visit a written router selects. A turn that writes a URL the table refuses
// (a repeated query parameter, a path parameter that encodes a separator, a fragment) is a
// refused turn, as it is on the current engine, whose router makes the same check in each commit
// (`engine/interim/src/checked.rs`).
struct route_links routing_checked(struct route_links routes);
// Whether a mounted page has changed the presentation or the column width it requests since the
// entries were projected. The panes' layout already follows the new request.
bool core_engine_core_engine_requests_changed(struct core_engine_core_engine *self);
// Route writes require a URL for the top entry. If the table cannot spell it here, keep the last
// URL and entries together so the host only sees URLs supplied by the table.
void core_engine_core_engine_reproject(struct core_engine_core_engine *self, struct viewport_geometry geom);
#if EXACT_NATIVE
// A link runs its own `press` before it is followed, as on the web. Returns the verdict of a
// press that keeps the link from being followed.
struct verdict_option core_engine_core_engine_press_before_link(struct core_engine_core_engine *self, struct slot_id id, struct api_write_list *writes);
#endif
enum verdict core_engine_core_engine_navigate_link(struct core_engine_core_engine *self, struct slot_id id, struct slice value, struct slice_option link_target, struct api_write_list *writes);
enum verdict core_engine_core_engine_go(struct core_engine_core_engine *self, struct slice location, struct api_write_list *writes);
enum verdict core_engine_core_engine_reset_to(struct core_engine_core_engine *self, struct slice location, bool broadcast);
void core_engine_core_engine_expire_placements(struct core_engine_core_engine *self);
#if EXACT_HOST_APPKIT
// Use the same projection as the inspector request, including the outlet origin.
struct column_rect_option core_engine_core_engine_inspector_column(struct core_engine_core_engine *self);
#endif
// Accept the native sheet's current interaction policy only for its mounted root.
enum verdict core_engine_core_engine_set_sheet_interaction(struct core_engine_core_engine *self, uint64_t visit, struct content_owner_id owner, bool live);
// Project the native search source above the selection it covers on collapse. The router keeps
// its original order and URL.
enum verdict core_engine_core_engine_set_search_selection(struct core_engine_core_engine *self, uint64_t visit, struct content_owner_id field, bool active);
// Only the controller hosting the presented visit can settle its placement.
enum verdict core_engine_core_engine_attach_inspector(struct core_engine_core_engine *self, uint64_t visit, struct content_owner_id owner, bool attached);
struct u64_option core_engine_core_engine_inspected_detail(struct core_engine_core_engine *self, uint64_t top);
#if EXACT_NATIVE || EXACT_IOS
enum verdict core_engine_core_engine_traverse(struct core_engine_core_engine *self, struct acknowledgement shown, uint32_t outlet, uint64_t source, uint64_t destination, struct api_write_list *writes);
#endif
// Pop the selected stack, leaving a root unchanged.
enum verdict core_engine_core_engine_back(struct core_engine_core_engine *self, struct api_write_list *writes);
struct router core_engine_core_engine_back_step(struct core_engine_core_engine *self, const struct route_table *arg1, struct router arg2);
// Atomically dismiss a modal presentation group rooted at `modal_root_visit`, removing the modal
// root and every pushed descendant above it in one turn (LLP 1212 D3).
enum verdict core_engine_core_engine_dismiss_modal(struct core_engine_core_engine *self, uint64_t modal_root_visit);
enum verdict core_engine_core_engine_dismiss_modal_writes(struct core_engine_core_engine *self, uint64_t modal_root_visit, struct api_write_list *writes);
// Apply the router's next value through the transactional route setter.
enum verdict core_engine_core_engine_navigate(struct core_engine_core_engine *self, struct router (*step)(void *context, struct core_route_routes *, struct router), void *context, struct api_write_list *writes);
// Replace the router with a validated restored snapshot (`LLP 1212.000` D4, `LLP 1212.001` D2).
// When `force_hold` is true, forces a `set_route` turn even if the restored router equals the
// current one so Phase 2 guard evaluation seats `@route_hold = true` atomically.
enum verdict core_engine_core_engine_apply_restored_router(struct core_engine_core_engine *self, struct router router, bool force_hold);
// Apply a sibling auth-fence reset locally without re-broadcasting (`LLP 1212.000` D4).
enum verdict core_engine_core_engine_apply_local_fence_reset(struct core_engine_core_engine *self, struct slice location);
// Keep each route's header and tablist drawn where they are authored, for a host that puts no
// native bar over them. Set it before the first revision: a change that leaves the bars alone
// keeps them as published.
void core_engine_core_engine_set_drawn_bars(struct core_engine_core_engine *self, bool enabled);
struct u64_slice_pair_option core_engine_core_engine_tab_return(struct core_engine_core_engine *self);
// The outgoing visit for a pop or an opted-in tab switch.
struct u64_option core_engine_core_engine_back_top_visit(struct core_engine_core_engine *self);
// Queue an Android-fenced `Event::Back`: checked inside `run()` immediately before dispatch
// (after auth-fence sync and due timer work) against pending `showModal` commands and, when
// `expected_visit` is `Some`, against the live top visit. Plain `post(Event::Back)` (used by
// hosts whose native stack pops before notifying the engine) is unaffected.
enum verdict core_engine_core_engine_post_back_fenced(struct core_engine_core_engine *self, struct u64_option expected_visit);
#if EXACT_BACK_FENCE_ACTIVE
struct u64_option_option core_engine_core_engine_advance_back_fence_on_pop(struct core_engine_core_engine *self);
#endif
bool core_engine_core_engine_record_reset(struct core_engine_core_engine *self);
// A `reset` ends a person's use of the app, so the next launch starts without kept answers. The
// stored image can hold some that this window never had.
void core_engine_core_engine_drop_kept(struct core_engine_core_engine *self);
// ---- engine/core-engine/src/screen.rs ----------------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_ORIENTATIONLOCK || EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
struct screen_shown screen_shown_new(struct slice_list open);
#endif
#if !EXACT_CORE_PRODUCT
// A dialog and whether it owns input. An alert popover acts as a dialog only while on top.
struct slot_id_bool_pair_option screen_dialog(const struct text_node *row, struct slice_option top);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_ORIENTATIONLOCK || EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
// Whether a node hides itself and its subtree: `display: none`, a `dialog` that is not open, or
// the content of a hidden route entry.
bool core_engine_core_engine_hidden(struct core_engine_core_engine *self, const struct text_node *row, struct screen_shown *shown);
// The visits whose content is hidden: each off the selected tab, where a tab is declared; each
// under a later full-screen entry; and each under a later entry pushed onto its own stack (its
// modal group) in its outlet and column. A sheet, and a page pushed inside it, leave the entries
// under the sheet shown. The order is the router's, tab by tab: an entry's own order is local to
// its stack on a native host.
struct u64_set core_engine_core_engine_hidden_entries(struct core_engine_core_engine *self);
#endif
// ---- engine/core-engine/src/shared_settings.rs -------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
struct plan_value_option shared_settings_shared_load(struct shared_settings_shared *self, const struct plan *plan, uint32_t id);
void shared_settings_shared_save(struct shared_settings_shared *self, const struct plan *plan, uint32_t id, const struct plan_value *value);
// Route this window's saves through `app`. The store is installed first, and the session opens
// afterwards.
void core_engine_core_engine_share_root_settings(struct core_engine_core_engine *self, struct exact_app *app);
// Read again each slot another window saved, and settle the values that differ in one turn. An
// absent or invalid stored value and a refused turn leave this window's value alone. No window
// removes a setting, so an absent value is a save the store did not keep.
void core_engine_core_engine_adopt_saved_settings(struct core_engine_core_engine *self);
// Settle the `writes` that differ in one turn. A refused turn leaves every slot alone.
enum verdict core_engine_core_engine_settle_root_state(struct core_engine_core_engine *self, struct u32_plan_value_pair_list writes);
#endif
// ---- engine/core-engine/src/sites.rs -----------------------------------------------------------

bool development_sites_read(struct u8_list bytes, struct u8_list plan, struct development_sites *out, struct slice *error);
struct slice_list development_sites_sources(const struct development_sites *self);
struct api_site_option development_sites_node_site(struct development_sites *self, uint32_t declaration);
struct u8_list_option sites_take(struct u8_list *input, size_t n);
// ---- engine/core-engine/src/sounds.rs ----------------------------------------------------------

struct f64_f64_pair voice_position(const struct voice *self, double t);
bool voice_active(const struct voice *self, double t);
// Drain after commit. Keep the table through reload and call [Voices::end] at teardown.
struct core_engine_sounds_op_list core_engine_core_engine_take_sounds(struct core_engine_core_engine *self, struct voices *voices);
struct core_engine_sounds_op_list voices_end(struct voices *self, double now);
// Ends the loops of the pages that a person has left.
void voices_leave(struct voices *self, double now, struct u64_list shown, struct core_engine_sounds_op_list *ops);
// `page` is the visit in front.
void voices_apply(struct voices *self, const struct plan *plan, double now, struct u64_option page, struct slice name, struct plan_value_list args, struct core_engine_sounds_op_list *ops);
// ---- engine/core-engine/src/stacking.rs --------------------------------------------------------

// A value-only edit preserves stacking if its declaration cannot change a paint fact or the
// display that makes its children flex or grid items.
bool stacking_can_change(const struct plan *plan, struct sites_site site);
// True if a direct child's stacking depends on whether its parent is a flex/grid container.
bool stacking_child_reads_item(const struct core_plan_paint_reader *core, const struct text_node *row, struct sites_site site);
int32_t stacking_order(const struct text_node *row);
struct stacking_inputs stacking_read(const struct core_plan_paint_reader *core, const struct text_node *row, struct sites_site site, bool button);
// ---- engine/core-engine/src/state.rs -----------------------------------------------------------

// A stale receipt leaves the in-flight batch for its own presenter.
struct host_command_list state_take_commands_host_command(struct acknowledgement_host_command_list_pair_option *flight, struct acknowledgement shown);
// A stale receipt leaves the in-flight batch for its own presenter.
struct dialog_command_list state_take_commands_dialog_command(struct acknowledgement_dialog_command_list_pair_option *flight, struct acknowledgement shown);
#if EXACT_NATIVE && EXACT_HOST_APPKIT
bool window_state_reveals_element(const struct window_state *self);
#endif
struct window_state window_state_new(struct constraints viewport, struct body_font body, struct f32_x2_option points);
struct env_layout_env window_state_layout_env(const struct window_state *self);
uint32_t window_state_preferences(const struct window_state *self);
float window_state_font_points(const struct window_state *self);
const struct env_viewport_fold *window_state_fold(const struct window_state *self);
struct viewport_geometry window_state_split_geometry(const struct window_state *self);
struct viewport_geometry window_state_split_geometry_at(const struct window_state *self, struct constraints viewport);
struct host_config host_config_new(struct f32_x3 (*measure)(void *context, const struct text_request *), void *context, size_t column);
struct session_inputs host_config_session_inputs(struct host_config *self, uint64_t scene_session, const struct window_state *window);
double turn_log_frame_ms(const struct turn_log *self);
// The turns dropped, which come before the first one kept.
uint64_t turn_log_forgotten(const struct turn_log *self);
uint64_t turn_log_next_index(const struct turn_log *self);
struct api_turn_list turn_log_since(const struct turn_log *self, const struct plan *_plan, uint64_t from);
uint64_t turn_log_forget(struct turn_log *self, uint64_t before);
const struct refusal_reason *turn_log_reason(const struct turn_log *self, uint64_t turn);
struct slice_option turn_log_refusal(const struct turn_log *self, uint64_t turn);
const struct action_refusal *turn_log_action_refusal(const struct turn_log *self, uint64_t turn);
struct model_refusal_option turn_log_resize_refusal(const struct turn_log *self);
struct f64_option clock_state_cutoff(const struct clock_state *self, struct deadline first, struct f64_option by_ms);
struct f64_size_pair_option clock_state_authored_seek(const struct clock_state *self);
// A full walk assigns fresh node numbers on a copy. Only a successful publication installs the
// numbers, and readers must resolve against the copy they walked.
bool publication_state_project(struct publication_state *self, const struct core_plan_paint_reader *core, struct helpers_projection_node_numbers_pair *out, struct slice *error);
#if EXACT_NATIVE
struct publication_state publication_state_new(struct producer scene, uint32_t generation, struct publication_sites sites, struct slice_size_map _used);
#else
struct publication_state publication_state_new(struct publisher scene, uint32_t generation, struct publication_sites sites, struct slice_size_map _used);
#endif
void publication_state_forget_frames(struct publication_state *self);
// Whether the pending delta alone can build the revision.
bool publication_state_delta_allowed(struct publication_state *self, bool allowed);
struct u32_option publication_state_owner_modal_route(struct publication_state *self, const struct snapshot_snapshot *scene, uint32_t node);
bool publication_state_is_active_modal_slot(struct publication_state *self, const struct reader_projection *reader, struct slot_id slot);
bool publication_state_slot_disabled(struct publication_state *self, const struct reader_projection *reader, struct slot_id slot);
// Classify the pending core delta for both native and non-native revision builders.
struct pending_projection publication_state_pending_projection(struct publication_state *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, bool based);
void call_metrics_reset(struct call_metrics *self);
bool core_engine_core_engine_open_kept(struct core_engine_core_engine *self, struct slice url, struct u8_list kept, struct slice *out, struct model_refusal *error);
struct u8_list_option core_engine_core_engine_take_kept(struct core_engine_core_engine *self);
// Publication and Back dispatch search one visit or the shared controls of its outlet. A nested
// key starts a separate scope, even if it names the same control.
struct back_guard_option state_back_control_back_guard(const struct reader_projection *reader, struct slot_id root, const struct scene_delta_text *name, struct back_guard_option (*resolve)(void *context, struct slot_id, bool), void *context);
// Publication and Back dispatch search one visit or the shared controls of its outlet. A nested
// key starts a separate scope, even if it names the same control.
bool state_back_control_unit(const struct reader_projection *reader, struct slot_id root, const struct scene_delta_text *name, bool (*resolve)(void *context, struct slot_id, bool), void *context);
// ---- engine/core-engine/src/submit.rs ----------------------------------------------------------

struct event_kind_event_kind_pair submit_focus_events(bool entering);
#if EXACT_NATIVE
// The other element of a native focus event, as `node generation`.
struct u32_u32_pair_option submit_focus_wire(struct slice value);
#endif
struct submit_receiver submit_receiver_new(struct reply_epoch epoch);
#if EXACT_NATIVE
// Compare tables while text is held and once more to release the last overlay.
bool submit_receiver_needs_text_comparison(const struct submit_receiver *self);
// Prepare the displayed strings and identify retired mounts. Retire them only after the publisher
// accepts these tables.
struct u32_list submit_receiver_hold_text(struct submit_receiver *self, struct scene_tables *tables, const struct node_numbers *numbers, struct state_session *session);
void submit_receiver_retire(struct submit_receiver *self, struct u32_list retired);
uint32_t submit_selectable(struct publication_sites *sites, struct sites_site site);
struct scene_text submit_text_record(struct publication_sites *sites, struct sites_site site, struct scene_text text);
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_ANDROID_CANVAS)
// Whether AppKit or Android reads the runs of this paragraph as one selectable text. Its record
// then tells the host so, although the paragraph has no text of its own.
bool submit_selects_runs(struct publication_sites *sites, struct sites_site site);
#endif
#if EXACT_NATIVE
uint32_t submit_focus_flags(struct publication_sites *sites, const struct core_session *core, struct slot_id id, uint32_t flags);
struct u32_u32_x3_pair submit_native_flags(struct publication_sites *sites, struct sites_site site, const struct text_node *row, uint32_t flags);
#endif
struct shown_identity core_engine_core_engine_shown_identity(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_post_shown(struct core_engine_core_engine *self, struct shown_identity identity, uint64_t revision, uint32_t generation, struct shown_input input);
#if EXACT_NATIVE
enum verdict core_engine_core_engine_dispatch_native_size(struct core_engine_core_engine *self, struct scene_target target, uint64_t request, struct slice value);
enum verdict core_engine_core_engine_apply_native_size(struct core_engine_core_engine *self, struct scene_target target, struct f32_f32_pair_option size, struct f32_option baseline);
#endif
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_FORM_CONTROLS
// Live node slot for native callback dispatch after target validation (or in legacy mode).
struct slot_id_option core_engine_core_engine_live_native_slot(struct core_engine_core_engine *self, struct scene_target target, bool check_disabled);
#endif
#if CORE_ENGINE_APP_MODULES
// The node of an input that follows a person's press, key or choice, as the web counts user
// activation (https://html.spec.whatwg.org/multipage/interaction.html#tracking-user-activation).
struct content_owner_id_option core_engine_core_engine_person_behind(struct core_engine_core_engine *self, const struct api_event *input);
#endif
#if EXACT_NATIVE && CORE_ENGINE_APP_MODULES && CORE_ENGINE_NAMES_ISSUERS
// The name of the action that a native event runs.
struct str_id_option core_engine_core_engine_issuing_action(struct core_engine_core_engine *self, const struct api_event *input);
#endif
enum verdict core_engine_core_engine_dispatch_focus(struct core_engine_core_engine *self, struct slot_id id, bool entering, struct slot_id_option related, struct api_write_list *writes, enum verdict verdict);
enum verdict core_engine_core_engine_deliver_focus_route(struct core_engine_core_engine *self, struct slot_id_event_kind_plan_value_option_triple_list route, struct api_write_list *writes, enum verdict verdict);
#if EXACT_MAC_FOCUS
struct slot_id_option core_engine_core_engine_recorded_blur(struct core_engine_core_engine *self, struct scene_target target, enum native_event kind);
bool core_engine_core_engine_observe_focus(struct core_engine_core_engine *self, struct slot_id id, bool entering, enum verdict *error);
enum verdict core_engine_core_engine_flush_removed_focus(struct core_engine_core_engine *self, enum verdict verdict, struct api_write_list *writes);
#endif
// The other element of a focus move, or none if it is gone. A loss names no element that is now
// disabled or inert, because its gain would be dropped.
struct slot_id_option core_engine_core_engine_focus_other(struct core_engine_core_engine *self, struct u32_u32_pair_option other, bool entering);
bool core_engine_core_engine_focus_listener_live(struct core_engine_core_engine *self, struct slot_id slot);
bool core_engine_core_engine_focus_route(struct core_engine_core_engine *self, struct slot_id id, bool entering, struct slot_id_option related, struct slot_id_event_kind_plan_value_option_triple_list *out, enum verdict *error);
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
enum verdict core_engine_core_engine_dispatch_routed_key(struct core_engine_core_engine *self, struct scene_target target, struct slot_id id, bool up, struct slice_plan_value_pair event, struct api_write_list *writes);
#endif
#if EXACT_NATIVE
bool core_engine_core_engine_native_receiver(struct core_engine_core_engine *self, enum native_event kind);
struct verdict_option core_engine_core_engine_native_payload(struct core_engine_core_engine *self, enum native_event kind, uint64_t request, struct slice value, struct scene_target_option target);
enum verdict core_engine_core_engine_dispatch_scroll_action(struct core_engine_core_engine *self, struct scene_target target, enum event_kind event, uint64_t request, struct slice value, struct api_write_list *writes);
#endif
enum verdict core_engine_core_engine_queue_shown(struct core_engine_core_engine *self, struct shown_identity identity, uint64_t revision, uint32_t generation, struct shown_input input, struct arrival_option arrival);
#if EXACT_NATIVE
// Whether the event reports that a person left or closed a control that takes input now. The app
// hears it even if earlier work then disables or covers the control.
bool core_engine_core_engine_finishes_live_control(struct core_engine_core_engine *self, const struct api_event *event);
// Whether an event that `finishes_live_control` accepted still names a shown control.
bool core_engine_core_engine_finishes_use(struct core_engine_core_engine *self, const struct api_event *input);
#endif
bool core_engine_core_engine_admit_shown_input(struct core_engine_core_engine *self, struct api_event event, bool captured, struct api_event *out, enum verdict *error);
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_COMPOSITION)
enum verdict core_engine_core_engine_composition(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind, uint64_t request, struct slice value, struct api_write_list *writes);
#endif
#if EXACT_NATIVE
enum verdict core_engine_core_engine_field_observation(struct core_engine_core_engine *self, struct scene_observation record, enum scene_phase phase, struct slice text, struct u8_list value, struct api_write_list *writes);
enum verdict core_engine_core_engine_submit_field(struct core_engine_core_engine *self, struct scene_target target, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/swipe_toggles.rs ---------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
struct plan_value swipe_toggles_states(bool open);
// Tell a swipe row that came to rest at `offset` whether its actions opened or closed.
enum verdict core_engine_core_engine_swipe_rested(struct core_engine_core_engine *self, uint32_t node, uint32_t generation, double offset, bool hostless, struct api_write_list *writes);
// Say that the actions closed for each open row that this turn took away.
enum verdict core_engine_core_engine_close_gone_swipes(struct core_engine_core_engine *self, enum verdict verdict, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/tab_bar.rs ---------------------------------------------------------

#if EXACT_NATIVE
void publication_sites_publish_tab_bars(struct publication_sites *self, const struct reader_projection *reader, const struct node_numbers *numbers, struct scene_tables *tables, bool tabbed);
// Whether rows edited in place leave every native bar as `last` published it.
bool publication_sites_keeps_bars(struct publication_sites *self, const struct core_plan_paint_reader *core, const struct node_numbers *numbers, const struct helpers_projection *last, struct text_node_list updates, struct u64_set pushed, const struct snapshot_snapshot *scene);
// True when a delta cannot alter `chrome`, `chrome_items`, `covered`, `tab_bars`, or navigation
// coverage, allowing direct delta publication without cloning the whole projection.
bool core_engine_navigation_navigation_unchanged(const struct core_engine_navigation_navigation *self, struct size_u32_u64_triple_list removed, struct u32_list rebuilt, struct u32_nav_update_pair_list nav_updates, struct u64_set pushed, const struct scene_sides *sides, const struct snapshot_snapshot *scene);
struct bar_reads bar_reads_new(const struct core_engine_navigation_navigation *nav, const struct scene_sides *sides, const struct snapshot_snapshot *scene);
// Whether a bar reads `node`, a node inside it or a node around it.
bool bar_reads_touch(const struct bar_reads *self, uint32_t node);
// Publish `Table::TabBar`, `Table::TabBarItem`, `Table::TabBarAccessory`, and `Table::Covered`
// for a qualifying horizontal root `role="tablist"` in a tabbed router plan.
void tab_bar_publish(bool tabbed, const struct reader_projection *reader, const struct node_numbers *numbers, struct scene_tables *tables, bool emit_covered);
#endif
#if EXACT_NATIVE && EXACT_TAB_IMAGES
// A tab takes the result of its photo even while it is hidden or disabled. The resident companion
// assigns the Image kind only in the outer scene.
bool tab_bar_owns_image(const struct snapshot_snapshot *scene, uint32_t node, enum native_event kind);
#endif
#if EXACT_NATIVE
// Length-prefixed UTF-8 encoding (`<tlen>:<title><slen>:<symbol><blen>:<badge>`) matching
// `encode_chrome_spec` so arbitrary authored text (including `U+0000`) round-trips intact.
struct slice tab_bar_encode_tab_spec(struct slice title, struct slice symbol, struct slice badge);
#endif
// Collect visible `role="tab"` children. Returns `None` if any visible child is not a
// `role="tab"`, refusing partial projection that would drop authored non-tab controls (`LLP
// 1059`).
#if EXACT_NATIVE && !EXACT_TAB_IMAGES
struct tab_spec_list_option tab_bar_collect_tabs(struct u32_list children, bool inert, const struct reader_projection *reader, const struct node_numbers *numbers, struct u32_size_map item_index, const struct scene_tables *tables);
#endif
#if EXACT_NATIVE && EXACT_TAB_IMAGES
struct tab_spec_list_option tab_bar_collect_tabs(struct u32_list children, bool inert, const struct reader_projection *reader, const struct node_numbers *numbers, struct u32_size_map item_index, const struct scene_tables *tables, bool photos);
#endif
#if EXACT_NATIVE
uint32_t tab_bar_find_accessory(struct u32_option tablist_parent, bool tablist_ancestor_hidden, struct u32_set route_nodes, const struct reader_projection *reader, const struct node_numbers *numbers, struct u32_size_map item_index, const struct scene_tables *tables);
#endif
// ---- engine/core-engine/src/taken.rs -----------------------------------------------------------

bool core_engine_core_engine_take_revision_observing_edits(struct core_engine_core_engine *self, void (*observe)(void *context, struct core_engine_core_engine *), void *context, struct scene_revision_option *out, struct slice *error);
bool core_engine_core_engine_settle_geometry(struct state_session *session, struct publication_state *view, const struct window_state *window, struct slice *error);
struct api_call_data_capability_list core_engine_core_engine_map_calls_api_call_data_capability(struct core_engine_core_engine *self, struct api_call_data_capability (*project)(void *context, struct core_engine_core_engine *, struct api_call_data_capability, bool), void *context);
struct api_call_data_capability_bool_content_owner_id_option_triple_list core_engine_core_engine_map_calls(struct core_engine_core_engine *self, struct api_call_data_capability_bool_content_owner_id_option_triple (*project)(void *context, struct core_engine_core_engine *, struct api_call_data_capability, bool), void *context);
struct api_call_data_capability_list core_engine_core_engine_take_calls(struct core_engine_core_engine *self);
enum verdict core_engine_core_engine_live_clock(struct core_engine_core_engine *self, double (*clock)(void *context), void *context);
enum verdict core_engine_core_engine_present_frames(struct core_engine_core_engine *self, double interval_ms);
struct deadline_option core_engine_core_engine_deadline(struct core_engine_core_engine *self);
struct armed_deadline_option core_engine_core_engine_armed_deadline(struct core_engine_core_engine *self);
// Mutation deadlines resume through a posted clock interval or armed deadline wake.
enum verdict core_engine_core_engine_post_deadline(struct core_engine_core_engine *self, struct armed_deadline arm, double now_ms);
// ---- engine/core-engine/src/terminal_companion.rs ----------------------------------------------

#if EXACT_DYNAMIC_HOST
// Run the `close` action of each dialog that an action closed with `close(id)`, on a host that
// takes no dialog commands: no platform reports the close there.
void core_engine_core_engine_settle_closed_dialogs(struct core_engine_core_engine *self, struct api_write_list *writes);
// Returns whether an action had closed a dialog.
bool core_engine_core_engine_run_close_actions(struct core_engine_core_engine *self, struct api_write_list *writes);
#endif
// ---- engine/core-engine/src/terminal_menus.rs --------------------------------------------------

bool terminal_menus_occurrence_equal(const struct terminal_menus_occurrence *self, const struct terminal_menus_occurrence *other);
// ---- engine/core-engine/src/terminal_motion.rs -------------------------------------------------

// Whether an app declares any of them. Its nodes are read only then.
bool terminal_motion_declared(struct slice_size_map uses);
// ---- engine/core-engine/src/terminal_reload.rs -------------------------------------------------

// Force-refresh all mounted resources backed by `sources` (or all non-runner-owned resources when
// `sources` is empty) without requiring a dummy `terminal.seq` argument.
bool core_engine_core_engine_refresh_terminal_sources(struct core_engine_core_engine *self, struct slice_list sources, bool *out, struct slice *error);
// ---- engine/core-engine/src/transfer.rs --------------------------------------------------------

#if (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT) && (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG)
struct slice drop_effect_name(enum drop_effect self);
struct scene_delta_text_ref_scene_delta_text_ref_pair_option transfer_policy(struct set *columns);
struct slice_slice_pair_option transfer_drop_policy(const struct properties_properties *props);
struct bool_option transfer_with_drop_policy(const struct properties_properties *props, bool (*read)(void *context, struct slice, struct slice), void *context);
#endif
#if EXACT_NATIVE
struct plan_value_option transfer_local_drop(const struct properties_properties *props, struct slice wire, enum event_kind event);
#endif
#if (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT) && (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG)
bool transfer_accepts(struct slice accepted, struct slice rejected, struct slice kind, struct slice (*encode)(void *context), void *context);
struct plan_value_option transfer_payload(const struct properties_properties *props, struct slice kind, struct slice data, struct f64_x4 point, enum event_kind event, enum drop_effect effect);
// The fields of `DragEvent` in the order of its type. A `dragend` has only a type and an effect.
struct plan_value transfer_record(struct slice kind, struct f64_x4 point, struct plan_value files, struct plan_value_list items, enum drop_effect effect);
struct lift_style_option transfer_lift(const struct properties_properties *props);
#endif
#if EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT
bool transfer_offer(const struct properties_properties *props, struct offer_option *out, struct slice *error);
#endif
// ---- engine/core-engine/src/viewport.rs --------------------------------------------------------

enum : uint32_t { SCROLL_OWNERS = 524296 };
struct safe_area_insets viewport_inset_points(struct i32_x4 edges);
struct f32_x4 viewport_inset_edges(struct safe_area_insets s);
struct safe_area_insets viewport_insets(struct f32_x4 arg0);
struct env_layout_env viewport_to_core_env(const struct viewport_sample *sample);
struct viewport_sample viewport_from_core_env(const struct env_layout_env *env, float font);
#if EXACT_BUTTON_METRICS
// Replace the snapshot only between turns. Every mounted leaf keeps the previous generation until
// the transaction that installs its replacement commits.
enum verdict core_engine_core_engine_set_button_metrics(struct core_engine_core_engine *self, struct button_metrics *next);
#endif
#if EXACT_APPLE && !EXACT_HOST_APPKIT
// The display's pixels to a point, for the distances of `-exact-system`. Set it before the first
// open. An iPhone's display does not change.
void core_engine_core_engine_set_display_scale(bool data, bool edits, bool routes, uint32_t select, struct core_engine_core_engine *self, float scale);
#endif
#if EXACT_HOST_APPKIT
// Install the display scale before opening or reflow the mounted window.
enum verdict core_engine_core_engine_set_text_scale(struct core_engine_core_engine *self, float scale);
#endif
// The plan fixes the keyboard policy. Each owner supplies its own geometry.
struct keyboard_policy_option core_engine_core_engine_keyboard_policy(struct core_engine_core_engine *self);
// A padding length can pay only for the edge it reads.
struct safe_area_insets_option core_engine_core_engine_scroll_padding(struct core_engine_core_engine *self, uint64_t revision, uint32_t node);
// Read both quantities from the same publication. Equal lengths can have different sources
// without moving a single row.
struct scroll_clearance_option core_engine_core_engine_scroll_clearance(struct core_engine_core_engine *self, uint64_t revision, uint32_t node);
struct navigation_clearance_option core_engine_core_engine_navigation_clearance(struct core_engine_core_engine *self, uint64_t revision, uint32_t node);
// Query only a scroll port in the published scene, including a revision being applied.
struct scroll_terms_option core_engine_core_engine_scroll_terms(struct core_engine_core_engine *self, uint64_t revision, uint32_t node);
enum verdict core_engine_core_engine_resize_viewport(bool with_insets, struct core_engine_core_engine *self, struct api_viewport viewport, struct i32_x4_option insets);
struct constraints_body_font_pair_option core_engine_core_engine_resize_inputs(struct core_engine_core_engine *self, struct api_viewport viewport);
enum verdict core_engine_core_engine_resize_error(struct core_engine_core_engine *self, struct action_fault_u32_event_error_trap error);
void core_engine_core_engine_finish_resize(struct core_engine_core_engine *self, struct api_viewport viewport, struct constraints next, struct body_font body, bool changed, bool split);
// Atomically apply a complete `ViewportSample` (size, font, safe area, regions, keyboard height,
// and canonical `exact_engine_api::ViewportFold`) in one staged turn, rolling back all copies
// (`LayoutEnv`, `exactViewport()`, and split geometry) on refusal (`LLP 1245.000` S1).
enum verdict core_engine_core_engine_resize_with_sample(struct core_engine_core_engine *self, struct viewport_sample sample_in);
// Commit the host measurement and the clearance already supplied by placement together.
enum verdict core_engine_core_engine_resize_placed(struct core_engine_core_engine *self, struct viewport_sample sample_in, float gap);
enum verdict core_engine_core_engine_resize_native(struct core_engine_core_engine *self, struct viewport_sample sample, float gap, struct native_report bands);
enum verdict core_engine_core_engine_resize_placed_at(struct core_engine_core_engine *self, struct viewport_sample sample_in, float gap, struct window_insets_option window, struct native_report_option document, bool reports_keyboard);
// Return the current committed `ViewportSample` held by this engine (`LLP 1245.000` S1).
struct viewport_sample core_engine_core_engine_viewport_sample(struct core_engine_core_engine *self);
// The first viewport sample can precede open. Once mounted, use the session's cached request so
// layout callbacks do not scan the plan.
bool core_engine_core_engine_reads_native_hierarchy(struct core_engine_core_engine *self, bool routed);
#if EXACT_NATIVE
// The document root owns the window fit, even when a nested route declares its own.
bool core_engine_core_engine_viewport_cover(struct core_engine_core_engine *self);
#endif
// Monotonic layout pass stamp for host diagnostics.
uint64_t core_engine_core_engine_viewport_layout_pass(struct core_engine_core_engine *self);
// The run style of a measured text before its own rows: the kernel's initial run style, written
// out because building it from the style rows links the whole row table.
struct schema_text_text_style viewport_measure_style(void);
// The paragraph of a measured text before its own rows: the kernel's initial paragraph, with
// `strut` as its strut.
struct paragraph viewport_measure_paragraph(struct schema_text_text_style strut);
enum hyphens viewport_paragraph_hyphens(uint8_t value);
enum white_space viewport_compact_white_space(uint8_t value);
enum white_space viewport_text_white_space(bool field, bool markdown, enum white_space authored);
// The kernel's request for one run of resolved text: the size, effective weight and line height
// the core resolved, on the default style.
struct f32_x3 viewport_measure_points(struct styled_platform *platform, const struct text_request *arg1);
// The room a turn list keeps after a host forgets turns: what it holds, and at least as many as a
// list that has held one turn has room for, so a list a backlog grew gives the backlog's room
// back and one a host empties turn by turn reallocates nothing.
void viewport_release_room_api_turn(struct api_turn_list *list);
// The room a turn list keeps after a host forgets turns: what it holds, and at least as many as a
// list that has held one turn has room for, so a list a backlog grew gives the backlog's room
// back and one a host empties turn by turn reallocates nothing.
void viewport_release_room_u64_refusal_reason_pair(struct u64_refusal_reason_pair_list *list);
// A layout refused by a solver, as a host reads it: the refusal's public name and what the author
// does about it.
struct model_refusal viewport_layout_refusal(enum layout_refusal_key key);
// One release queue polled after another is empty.
struct pending_step viewport_after(bool (*first)(void *context), void *first_context, bool (*then)(void *context), void *then_context);
// A host's sample as the session takes it: its viewport and its body font. `None` is a viewport
// that is not representable or a body of zero; a body outside the range of a font size is the
// range's refusal.
bool viewport_sample(struct api_viewport v, struct constraints_body_font_pair_option *out, enum layout_refusal_key *error);
#if EXACT_TIER2_TEXT
void tier2_driver_hook_apply(struct tier2_driver_hook *self, struct session_inputs *inputs);
// Install a per-session Tier-2 layout driver factory and opaque host handle (for example the
// session's font catalogue) used when opening this engine under dynamic links.
void core_engine_core_engine_set_tier2_layout_factory(struct core_engine_core_engine *self, struct layout_driver *(*factory)(void *context), void *context, struct any host_handle);
// Install a per-session Tier-2 late-bound shaper attachment hook and opaque host handle for
// generated Tier-2 products whose `links.layout` is `driver_*_tier2` (`LLP 1236.000` D1, `P9`).
void core_engine_core_engine_set_tier2_shaper_attach(struct core_engine_core_engine *self, struct closure_8 (*attach)(void *context), void *context, struct any host_handle);
// Borrow the session-local Tier-2 host handle installed by the platform adapter.
struct any core_engine_core_engine_tier2_host_handle(struct core_engine_core_engine *self);
#endif
void core_engine_core_engine_set_layout_env_revision(struct core_engine_core_engine *self, uint64_t rev);
// On each overflowing axis the document fills the owner. Only travel beyond the inner clip adds
// travel. The host adjusts its own safe area separately.
bool viewport_publish_overflow(const struct core_plan_paint_reader *core, struct scene_sides *sides, const struct host_row *host, bool clips, bool drags, struct extended_option extended, const struct scene_node *item, const struct computed_style *style, struct slice *error);
// ---- engine/core-engine/src/viewport/keyboard.rs -----------------------------------------------

enum verdict core_engine_core_engine_posted_keyboard(struct core_engine_core_engine *self, struct f32_option _points, struct api_write_list *_writes);
// LLP 1263.002 D2. Movement changes layout. Only a matching host completion may report the
// committed overlap, including the part cleared by placement.
enum verdict core_engine_core_engine_keyboard_settled(struct core_engine_core_engine *self, float height);
// ---- engine/core-engine/src/viewport/owner.rs --------------------------------------------------

struct scroll_measurement owner_measurement(struct f32_x4_x3 arg0);
// Requested UIKit view measurements. Bit zero selects layout regions, bit one selects the
// readable content guide. Bits two through five restrict regions to the requested families when
// nonzero.
struct content_owner_id_u8_pair_option core_engine_core_engine_next_view_geometry(struct core_engine_core_engine *self, size_t *cursor);
enum verdict core_engine_core_engine_update_view_geometry(struct core_engine_core_engine *self, uint64_t revision, struct content_owner_id owner, struct layout_regions regions, struct safe_area_insets_option guide);
struct content_owner_id_u8_scroll_measurement_option_triple_option core_engine_core_engine_next_acknowledged_scroll_geometry(struct core_engine_core_engine *self, size_t *cursor);
// The worker pins these identities to its outgoing frame. Reports still require the matching
// revision to have been acknowledged.
struct content_owner_id_u8_scroll_measurement_option_triple_option core_engine_core_engine_next_projected_scroll_geometry(struct core_engine_core_engine *self, size_t *cursor);
bool core_engine_core_engine_reads_scroll_metrics(struct core_engine_core_engine *self);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
// `scrollMetrics` can name any scroller when an action runs, so the host reports the insets of
// each, with the fields that a resource reads of the same one.
struct content_owner_id_u8_scroll_measurement_option_triple_option core_engine_core_engine_next_measured_scroller(struct core_engine_core_engine *self, size_t *cursor);
#endif
// Observe one native layout without changing the port's policy or position.
enum verdict core_engine_core_engine_update_scroll_geometry(struct core_engine_core_engine *self, uint64_t revision, struct content_owner_id owner, struct scroll_measurement_option sample);
// Supply a mounted route's allocation, or withdraw it to resume projected sizing.
enum verdict core_engine_core_engine_update_owner(struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample_option report);
// Accept a sheet's allocation and its presentation hierarchy together.
enum verdict core_engine_core_engine_update_sheet(struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample report, struct sheet_geometry g);
#if EXACT_HOST_APPKIT
// An embedded column has a split parent and shares the document window.
enum verdict core_engine_core_engine_update_column(struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample report, struct sheet_geometry g, struct window_frames frames);
#endif
// Report physical occupancy in the mounted controller's own coordinates.
enum verdict core_engine_core_engine_update_owner_with_keyboard(struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample_option report, float keyboard);
// Install the local margin of an inset list before opening the session.
bool core_engine_core_engine_set_grouped_card_floor(bool data, bool edits, bool routes, uint32_t select, struct core_engine_core_engine *self, float points, struct slice *error);
enum verdict core_engine_core_engine_update_controller_native(struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample report, struct f32_option keyboard, struct viewport_controller_margins minimum, struct layout_regions regions, struct native_report chain);
enum verdict core_engine_core_engine_report_owner(struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample_option report, struct f32_option keyboard, struct viewport_controller_margins_option minimum, struct i32_x4_x5_option regions, struct native_report chain);
// ---- engine/core-engine/src/viewport/window.rs -------------------------------------------------

struct safe_area_insets window_clearance(struct safe_area_insets raw);
enum verdict core_engine_core_engine_resize_with_window_insets(struct core_engine_core_engine *self, struct api_viewport viewport, struct safe_area_insets insets, struct window_insets window);
enum verdict core_engine_core_engine_resize_with_insets(struct core_engine_core_engine *self, struct api_viewport viewport, struct safe_area_insets insets);
struct env_layout_env_native_snapshot_option_bool_triple window_state_geometry(const struct window_state *self);
struct native_band window_band(uint32_t relation, struct segment_rect rect, struct safe_area_insets_option insets);
// ---- engine/core-engine/src/wake.rs ------------------------------------------------------------

#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
// The holders of a session of `plan`.
struct wake_holders wake_holders_of(const struct plan *plan);
struct wakelock wake_holders_state(const struct wake_holders *self);
bool wake_holders_is_cold(const struct wake_holders *self);
// A session has opened: it starts with no holders, under a later incarnation, so a delivery
// stamped by the one before is stale.
void wake_holders_open(struct wake_holders *self);
// The session has ended: nothing holds.
void wake_holders_close(struct wake_holders *self);
// Every mounted row that says `screen`, read whole, as a fresh set with this one's result and
// count; a fault reading the rows leaves this one as it is.
bool wake_holders_rebuilt(const struct wake_holders *self, struct slot_id_u32_pair_core_fault_result_list rows, struct wake_judged_option (*judge)(void *context, struct slot_id), void *context, struct wake_holders *out, struct core_fault *error);
// A mounted row that may have changed its column: `requests` is whether it says `screen` now. An
// unchanged holder is not judged again.
void wake_holders_observe(struct wake_holders *self, struct slot_id id, uint32_t mount, bool requests, struct wake_judged_option (*judge)(void *context, struct slot_id), void *context);
// Rows that changed or left, each with whether it is hidden and its parent now, or none where it
// left. A holder that left withdraws. Every holder whose chain passes a row that left or changed
// either is collected before any is judged again, so judging one cannot hide another's change.
void wake_holders_changed(struct wake_holders *self, struct slot_id_bool_slot_id_option_pair_option_pair_list rows, struct wake_judged_option (*judge)(void *context, struct slot_id), void *context);
// Whether the open dialogs differ from those the holders were judged with; they are kept only
// when they do.
bool wake_holders_reopened(struct wake_holders *self, struct slice_list open);
// Publish the result with the holders: a new revision only where it changed.
bool wake_holders_commit(struct wake_holders *self);
void wake_holders_withdraw(struct wake_holders *self, struct slot_id id);
void wake_holders_admit(struct wake_holders *self, struct slot_id id, struct wake_judged_option (*judge)(void *context, struct slot_id), void *context);
// Whether a row's wake column says `screen`. Its grammar is checked where the column is written,
// so any other word is `none` or unset.
bool wake_requests(const struct text_node *row);
// The committed wake result, stamped with the session's incarnation and revision.
struct wakelock core_engine_core_engine_wakelock(struct core_engine_core_engine *self);
struct wake_change core_engine_core_engine_wake_change(struct core_engine_core_engine *self);
// Revise the holders and commit them with the result. A fault reading the tree keeps both as they
// were.
void core_engine_core_engine_refresh_wake(struct core_engine_core_engine *self, struct wake_change change);
// Whether a holder is displayed on a visible route, and the chain that decides it.
struct wake_judged_option core_engine_core_engine_judge_wake(struct core_engine_core_engine *self, const struct reader_projection *reader, struct screen_shown *shown, struct slot_id id);
#endif
#endif
