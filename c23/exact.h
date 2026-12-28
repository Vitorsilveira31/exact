#ifndef EXACT_H
#define EXACT_H
#include <stdbool.h>

#ifdef __wasm__
#define EX_API(name) __attribute__((export_name(#name)))
EX_API(ex_buffer) char *ex_buffer(void);
EX_API(ex_response_buffer) char *ex_response_buffer(void);
#else
#define EX_API(name)
#endif

// The generated app.h is included by exact.c. One document per process.
// Node indices are stable and in preorder. All strings are UTF-8 and
// valid until the next event. No query returns a null string.
enum { EX_ROWS = 16, EX_KEYED_ROWS = 64, EX_ECHO_ROWS = 20, EX_COINS = 40 };
enum { EX_COLUMN, EX_ROW, EX_TEXT, EX_BUTTON, EX_INPUT, EX_TOGGLE };
// Localized apps select the first matching language before initialization.
int ex_language(const char *tag);
// Apps with worker operations register a synchronous callback before ex_init.
// Arguments are a UTF-8 JSON array. Return the JSON reply length or -1 on failure.
typedef int (*ExWorker)(const char *operation, const char *arguments, int mutation,
                        char *reply, int capacity);
void ex_set_worker(ExWorker invoke);
const char *ex_language_tag(void);
EX_API(ex_init) void ex_init(void);
EX_API(ex_ready) int ex_ready(void);
// EX_BOX_COUNT apps read a snapshot of the last layout before dispatch.
int ex_read_boxes(int source);
void ex_box(int i, double x, double y, double width, double height, double natural_w, double natural_h);
// An EX_PERSIST app stages validated JSON slots together. A refused apply
// leaves the current model intact. Read each result before reusing the buffer.
enum { EX_PERSIST_BYTES = 65536 };
EX_API(ex_persist_count) int ex_persist_count(void);
EX_API(ex_persist_key) const char *ex_persist_key(int i);
EX_API(ex_persist_json) const char *ex_persist_json(int i);
EX_API(ex_persist_buffer) char *ex_persist_buffer(void);
EX_API(ex_persist_begin) void ex_persist_begin(void);
EX_API(ex_persist_load) int ex_persist_load(int i, const char *json, int size);
EX_API(ex_persist_apply) int ex_persist_apply(void);
// A pending request has a positive token and a nonempty URL. An empty
// response denotes failure. Supply at most 65,535 bytes on the UI thread.
EX_API(ex_request_count) int ex_request_count(void);
EX_API(ex_request_token) int ex_request_token(int i);
EX_API(ex_request_body) const char *ex_request_body(int i);
EX_API(ex_request_method) const char *ex_request_method(int i);
// Literal extension headers. Enumerate pairs until the name is empty.
// Standard JSON headers remain the responsibility of the transport.
const char *ex_request_header(int i, int pair, int value);
// Supply arbitrary chunks of a streaming local chat response, 65535 bytes at a time.
EX_API(ex_chat_feed) int ex_chat_feed(int i,int token,const char *data,int length,int final);
EX_API(ex_respond_status) int ex_respond_status(int i,int token,int status,const char *bytes,int length);
EX_API(ex_request_url) const char *ex_request_url(int i);
EX_API(ex_respond) int ex_respond(int i, int token, const char *json, int length);
// Styles retain their original token references. A node resolves a token
// against the host scheme (dark = 0 or 1), app modes and inherited pins.
EX_API(ex_style_count) int ex_style_count(int i);
EX_API(ex_style_key) const char *ex_style_key(int i, int j);
EX_API(ex_style_value) const char *ex_style_value(int i, int j);
// Logical spacing only. Edges 0..3 are left/right/top/bottom padding,
// 4..7 are the corresponding margins. Unspecified edges keep the fallback.
int ex_has_logical_edges(int i);
float ex_box_edge(int i, int edge, float rem, float fallback);
int ex_has_inline_offset(int i);
float ex_inline_offset(int i, int right, float width, float rem, float fallback);
EX_API(ex_token_count) int ex_token_count(void);
EX_API(ex_token_name) const char *ex_token_name(int j);
EX_API(ex_token_value) const char *ex_token_value(int i, int j, int dark);
int ex_inherited_dial(int i, const char *name, int dark);
EX_API(ex_dark) int ex_dark(int i, int dark);
EX_API(ex_meter_fraction) double ex_meter_fraction(int i);
EX_API(ex_meter_pinch) int ex_meter_pinch(int i, double scale);
EX_API(ex_message) int ex_message(int i, const char *utf8);
// Arguments are ordered. Positional arguments have an empty name.
const char *ex_surface_name(int i);
int ex_surface_count(int i);
const char *ex_surface_arg_name(int i, int j);
const char *ex_surface_arg_type(int i, int j);
const char *ex_surface_arg_json(int i, int j);
// A null record restores the initial projection for every reader of this name.
int ex_surface_update(const char *name, const char *json);
// A negative geolocation token means no provider is linked. Only a
// positive token requests a position. The permission state is independent.
enum { EX_GEO_UNKNOWN, EX_GEO_PROMPT, EX_GEO_GRANTED, EX_GEO_DENIED };
enum { EX_ACCURACY_UNKNOWN, EX_PRECISE, EX_APPROXIMATE };
EX_API(ex_geo_token) int ex_geo_token(void);
EX_API(ex_geo_status) int ex_geo_status(int available, int state, int accuracy);
EX_API(ex_geo_reply) int ex_geo_reply(int token, double lat, double lon, const char *error);
EX_API(ex_take_focus) int ex_take_focus(void);
// Hosts with a supported Unix socket transport opt in explicitly.
void ex_listen_enable(void);
const char *ex_listen_path(void);
int ex_listen_takeover(void);
void ex_listen_status(const char *status);
const char *ex_listen_line(int id, const char *line);
void ex_listen_end(int id, const char *reason);
int ex_take_answer(void);
// Each frame entry describes one property at one keyframe stop.
EX_API(ex_frame_count) int ex_frame_count(void);
EX_API(ex_frame_percent) int ex_frame_percent(int j);
EX_API(ex_frame_name) const char *ex_frame_name(int j);
EX_API(ex_frame_key) const char *ex_frame_key(int j);
EX_API(ex_frame_value) const char *ex_frame_value(int j);
// App-owned media embedded at compile time. Image bytes are immutable.
// Resolve after drawing at the committed size. Zero dimensions report an
// encoding failure. Each new capture invalidates the previous token.
EX_API(ex_capture_token) int ex_capture_token(void);
EX_API(ex_capture_node) int ex_capture_node(void);
EX_API(ex_capture_path) const char *ex_capture_path(void);
EX_API(ex_capture_done) int ex_capture_done(int token,int width,int height,double scale);
EX_API(ex_asset_data) const unsigned char *ex_asset_data(int i);
EX_API(ex_asset_size) int ex_asset_size(int i);
EX_API(ex_timer_count) int ex_timer_count(void);
EX_API(ex_timer_token) int ex_timer_token(int j);
EX_API(ex_timer_delay) int ex_timer_delay(int j);
EX_API(ex_timer_fire) int ex_timer_fire(int j);
// SVG viewports and their descendants are EX_COLUMN nodes.
EX_API(ex_svg) int ex_svg(int i);
EX_API(ex_pressable) int ex_pressable(int i);
enum { EX_DOWN=1, EX_MOVE=2, EX_UP=4, EX_CANCEL=8, EX_KEY=16, EX_PAN=32, EX_CHANGE=64, EX_MOVEEND=128, EX_CONTEXTMENU=256, EX_REACHSTART=512, EX_REACHEND=1024, EX_SWIPE=2048, EX_IMAGE_LOAD=16384, EX_IMAGE_ERROR=32768, EX_HOVER=4096 };
// Native text fields share the existing component event slots. A
// scroll container reports its offsets through ex_scroll, without a
// wheel payload (the Web host uses the same bit for wheel events).
enum {
    EX_KEY_DOWN=EX_CHANGE<<10, EX_FOCUS_EVENT=EX_CHANGE<<13, EX_BLUR_EVENT=EX_CHANGE<<14,
    EX_FOCUS_IN=EX_CHANGE<<15, EX_FOCUS_OUT=EX_CHANGE<<16,
    EX_KEY_UP=EX_CHANGE<<17, EX_KEY_CAPTURE=EX_CHANGE<<18, EX_SCROLL_EVENT=1<<27
};
enum { EX_RESIZE=1<<28, EX_SNAP=1<<29, EX_CONTROL=1<<30 };
enum { EX_FINE, EX_COARSE, EX_NO_POINTER };
EX_API(ex_map_config) const char *ex_map_config(void);
// Whether the most recent component event prevented its default action.
// A selected UTF-8 document (up to 1 MiB), or NULL on cancellation.
EX_API(ex_open_document) int ex_open_document(const char *data,int length);
// Modifier bits are Shift (1), Control (2), Alt (4) and Meta (8) and key repeat (16).
// Read-only, host-mediated directory and preview requests. Replies carry
// the token returned by the active request. Stale callbacks are ignored.
// A frame is relative to the viewport in logical pixels. Set the four
// Geometry probes before dispatching Measure. A blur commits search text.
// Segment counts describe one continuous viewport or a single division.
EX_API(ex_duo_frame) void ex_duo_frame(int node,double x,double y,double w,double h);
EX_API(ex_duo_focus) int ex_duo_focus(int node,int on);
EX_API(ex_duo_segments) int ex_duo_segments(int columns,int rows);
EX_API(ex_duo_take_blur) int ex_duo_take_blur(void);
EX_API(ex_train_focus) int ex_train_focus(int node,int on);
EX_API(ex_train_load) int ex_train_load(void);
EX_API(ex_shop_more) int ex_shop_more(int list);
EX_API(ex_shop_scroll) int ex_shop_scroll(int node,double x,double width);
EX_API(ex_sheet_token) int ex_sheet_token(int slot);
EX_API(ex_sheet_args) const char *ex_sheet_args(int slot);
EX_API(ex_sheet_reply) int ex_sheet_reply(int slot,int token,const char *data,int length);
EX_API(ex_files_token) int ex_files_token(int slot);
EX_API(ex_files_args) const char *ex_files_args(int slot);
EX_API(ex_files_reply) int ex_files_reply(int slot,int token,const char *data,int length);
EX_API(ex_mouse_press) int ex_mouse_press(int node,int modifiers);
EX_API(ex_shortcut) int ex_shortcut(int node,const char *key,int modifiers);
EX_API(ex_prevented) int ex_prevented(void);
EX_API(ex_event) int ex_event(int i,int kind,const char *data);
// Each effect carries a name and JSON arguments. Consume once, in order.
EX_API(ex_effect_kind) const char *ex_effect_kind(void);
EX_API(ex_effect_args) const char *ex_effect_args(void);
EX_API(ex_effect_pop) void ex_effect_pop(void);
EX_API(ex_event_mask) int ex_event_mask(int i);
// Native responder transition. A missing related node is -1.
int ex_field_focus(int node, int related, int entering);
// Commit a changed edit on activation. A later blur skips the same value.
int ex_field_commit(int node);
// A multiline editor with input and change needs an explicit submit
// listener for Return to end editing instead of inserting a newline.
int ex_accepts_submit(int node);
// EX_PAN passes displacement since the previous sample in logical pixels.
enum {
    EX_SWIPE_LEFT=1, EX_SWIPE_RIGHT, EX_TRANSFORM_RELEASE, EX_DOUBLE_CLICK, EX_LONG_PRESS,
    EX_PAN_RELEASE, EX_HEIGHT_RELEASE, EX_DETENT_RELEASE, EX_TRANSFORM_GEOMETRY, EX_PAN_CANCEL
};
EX_API(ex_gesture_mask) int ex_gesture_mask(int i);
EX_API(ex_gesture) int ex_gesture(int i,int kind,double x,double y,double scale,double vx,double vy,double vs);
EX_API(ex_row_key) const char *ex_row_key(int i);
// Only apps with EX_SCROLL_KEYS expose the scalar type of the same key.
enum { EX_KEY_NONE, EX_KEY_STRING, EX_KEY_NUMBER, EX_KEY_BOOL };
int ex_row_key_type(int i);
EX_API(ex_reorder) int ex_reorder(int target,const char *item,const char *before,const char *from);
EX_API(ex_pointer) int ex_pointer(int i,int kind,double x,double y);
EX_API(ex_key) int ex_key(int i,const char *key,int shift);
EX_API(ex_wants_viewport) int ex_wants_viewport(void);
int ex_page_online(int online);
EX_API(ex_viewport) int ex_viewport(int width,int height,int reduced,int pointer);
// Apps reading segment counts, posture or density accept one atomic sample.
EX_API(ex_segments) int ex_segments(int width,int height,int reduced,int pointer,int transparency,
                                    int folded,double horizontal,double vertical,double density);
EX_API(ex_face_weight) int ex_face_weight(int j);
EX_API(ex_face_italic) int ex_face_italic(int j);
EX_API(ex_face_count) int ex_face_count(void);
EX_API(ex_face_name) const char *ex_face_name(int j);
EX_API(ex_face_size) int ex_face_size(int j);
EX_API(ex_face_data) const unsigned char *ex_face_data(int j);
EX_API(ex_inset) int ex_inset(int i);
// Set the monotonic document time (milliseconds) before timed actions.
EX_API(ex_set_time) void ex_set_time(double ms);
EX_API(ex_submit) int ex_submit(int i);
EX_API(ex_take_fullscreen) int ex_take_fullscreen(void);
EX_API(ex_take_focus_id) const char *ex_take_focus_id(void);
EX_API(ex_take_focus_target) int ex_take_focus_target(void);
enum { EX_PLAY=1, EX_PAUSE, EX_MEDIA_ERROR, EX_TIMEUPDATE, EX_DURATIONCHANGE, EX_FULLSCREENCHANGE, EX_LOADEDMETADATA, EX_ENDED, EX_RATECHANGE };
EX_API(ex_video_event) int ex_video_event(int i,int kind,double value,const char *text);
// For lazy record lists the subtree [i+1,ex_list_end(i)) is a reusable
// read-only row template. A host copies its attributes before binding
// another row. Bind an outer row before a nested list, -1 to unbind.
// The exclusive end is zero for ordinary nodes and non-templated lists.
EX_API(ex_list_end) int ex_list_end(int i);
// Native columns can have multiple variable-height text nodes per bound row.
int ex_text_fragments(int i);
// A local collection publishes the staged rows only after the host
// acknowledges the atomic replacement of its private snapshot.
enum { EX_ORIGIN_BYTES=262144 };
void ex_origin_generator(bool (*fresh)(char id[33]));
int ex_origin_open(const char *json,int length,double epoch_ms);
int ex_origin_pending(void);
const char *ex_origin_stage(const char *fresh_id);
int ex_origin_finish(int success);
// Linux account hosts keep credentials opaque to the model. Complete
// only the request that belongs to the current host session.
enum { EX_SIGN_IN=1, EX_SIGN_OUT };
enum { EX_SIGNED_OUT, EX_LOCKED, EX_UNAVAILABLE };
enum { EX_AUTH_REFUSED, EX_AUTH_CANCELLED, EX_AUTH_TRANSPORT, EX_AUTH_RETRY,
       EX_AUTH_HTTP, EX_AUTH_TOKEN, EX_AUTH_LOCKED, EX_AUTH_STORAGE };
int ex_account_request(void);
int ex_account_open(const char *subject,const char *json,int length,double epoch_ms);
int ex_account_profile(const char *subject);
int ex_account_loading(void);
void ex_account_refuse(int reason);
void ex_account_close(int state);
// Optional local storage. Persist the current snapshot atomically whenever
// the version changes, keeping fixture and loopback installations separate.
EX_API(ex_store_version) int ex_store_version(void);
EX_API(ex_store_size) int ex_store_size(void);
EX_API(ex_store_data) const unsigned char *ex_store_data(void);
EX_API(ex_store_buffer) unsigned char *ex_store_buffer(void);
EX_API(ex_store_load) int ex_store_load(const unsigned char *bytes,int size);
EX_API(ex_store_client) void ex_store_client(const char *id);
EX_API(ex_socket_url) const char *ex_socket_url(void);
EX_API(ex_socket_token) int ex_socket_token(void);
EX_API(ex_socket_event) int ex_socket_event(int token,const char *type,const char *json);
EX_API(ex_socket_frame) const char *ex_socket_frame(void);
EX_API(ex_socket_pop) void ex_socket_pop(void);
EX_API(ex_list_version) int ex_list_version(int i);
EX_API(ex_list_key) const char *ex_list_key(int i,int row);
EX_API(ex_scroll) int ex_scroll(int i,double x,double y);
EX_API(ex_list_count) int ex_list_count(int i);
EX_API(ex_list_bind) int ex_list_bind(int i, int row);
// Logical pixels before row, including margins. count gives total extent.
EX_API(ex_list_offset) int ex_list_offset(int i, int row);
// Local Stream Fixture transport. Use the current token for each
// delivery. Set final=1 at a WebSocket message boundary, any value for
// HTTP. Return 0 for a stale event, 1 if parsed, 2 for a UI change.
EX_API(ex_stream_count) int ex_stream_count(void);
EX_API(ex_stream_token) int ex_stream_token(int i);
EX_API(ex_stream_url) const char *ex_stream_url(int i);
EX_API(ex_stream_data) int ex_stream_data(int i,int token,const unsigned char *data,int size,int final);
EX_API(ex_stream_error) int ex_stream_error(int i,int token,const char *reason);
EX_API(ex_stream_frames) int ex_stream_frames(int i);
EX_API(ex_stream_timestamp) double ex_stream_timestamp(int i);
#ifdef __wasm__
EX_API(ex_stream_buffer) unsigned char *ex_stream_buffer(void); // 65536 bytes
#endif
// One line band in parent coordinates. Return -1 for ordinary text or
// the number of free spans, relative to x, before font-specific fitting.
EX_API(ex_flow_line) int ex_flow_line(int text,double x,double y,double width,double height);
// Reflow's proportional type. Byte count includes trailing spaces and a
// hard break. Zero means no line, no room or an invalid UTF-8 offset.
EX_API(ex_reflow_line) int ex_reflow_line(int i,int offset,double width);
EX_API(ex_flow_left) double ex_flow_left(int j);
EX_API(ex_flow_right) double ex_flow_right(int j);
// Geofence commands are published to the native host only after an
// action commits. A negative token denotes a build without this provider.
int ex_fence_status(int available,int state);
int ex_fence_token(void);
const char *ex_fence_name(void);
int ex_fence_remove(void);
double ex_fence_latitude(void);
double ex_fence_longitude(void);
double ex_fence_radius(void);
int ex_fence_ack(int token,int ok);
int ex_fence_restore(const char *name,double lat,double lon,double radius);
int ex_fence_event(const char *name,int inside,double timestamp);
const char *ex_notification_title(void);
const char *ex_notification_body(void);
void ex_notification_done(void);
// Native Live Activity notifications. Linked hosts supply an epoch in
// milliseconds, and acknowledge the requested operation with an id.
int ex_activity_token(void);
int ex_activity_enable(double epoch);
int ex_activity_op(void); // 1 start, 2 update, 3 end immediate, 4 end kept
const char *ex_activity_kind(void);
const char *ex_activity_id(void);
const char *ex_activity_title(void);
const char *ex_activity_detail(void);
const char *ex_activity_chip(void);
const char *ex_activity_alert(void);
double ex_activity_time(void);
double ex_activity_progress(void);
int ex_activity_ack(int token,const char *id,int promoted);
int ex_activity_reset(void);
int ex_activity_restore(const char *id,int ended,int promoted);
int ex_run_tool(const char *name);
// Module calls are either reads at startup or one-shot user actions.
// Names and argument objects are stable until a newer token is issued.
enum { EX_SCANNED=65536, EX_CAMERA_UNAVAILABLE=131072, EX_PRESENTATION_FAILED=262144 };
EX_API(ex_stock_update) const char *ex_stock_update(int i,int token,const char *bytes,int length);
EX_API(ex_stock_commit) int ex_stock_commit(int i,int token,int saved);
EX_API(ex_service_count) int ex_service_count(void);
EX_API(ex_service_token) int ex_service_token(int i);
EX_API(ex_service_name) const char *ex_service_name(int i);
EX_API(ex_service_args) const char *ex_service_args(int i);
// Local checkout reporter. Copy the envelope before scheduling any I/O.
// The token prevents a stale completion from being assigned to a new event.
EX_API(ex_terminal_tick) int ex_terminal_tick(int i, double now_ms);
EX_API(ex_terminal_frame) int ex_terminal_frame(int i);
EX_API(ex_terminal_size) double ex_terminal_size(int i);
EX_API(ex_terminal_zoom) void ex_terminal_zoom(int i, double factor);
EX_API(ex_terminal_scroll) void ex_terminal_scroll(int i, double lines);
// Fraction of the first row above the visible grid for a native renderer.
double ex_terminal_offset(int i, int shown);
EX_API(ex_terminal_row) const char *ex_terminal_row(int i, int row, int shown);
EX_API(ex_page_html) const char *ex_page_html(const char *path);
EX_API(ex_report_start) int ex_report_start(int i, int token, double epoch_ms);
EX_API(ex_report_envelope) const char *ex_report_envelope(int i, int token, const char *id, double now_ms);
EX_API(ex_report_finish) int ex_report_finish(int i, int token, int ok);
EX_API(ex_service_reply) int ex_service_reply(int i,int token,const char *bytes,int length);
EX_API(ex_service_refresh) int ex_service_refresh(int i);
EX_API(ex_modern) int ex_modern(void);
// Serialized showcase frames and local widget controls.
EX_API(ex_demo_data) const unsigned char *ex_demo_data(int i);
EX_API(ex_demo_size) int ex_demo_size(int i);
EX_API(ex_demo_action) int ex_demo_action(int kind);
EX_API(ex_demo_slider) int ex_demo_slider(int i,double value);
EX_API(ex_demo_text) const char *ex_demo_text(int i);
EX_API(ex_demo_value) double ex_demo_value(int i);
// A private Fieldbook library is serialized as JSON, up to 1 MiB.
EX_API(ex_book_data) const char *ex_book_data(void);
EX_API(ex_book_restore) int ex_book_restore(const char *s,int length);
EX_API(ex_book_dirty) int ex_book_dirty(void);
EX_API(ex_book_focus) int ex_book_focus(int focused);
EX_API(ex_book_version) int ex_book_version(void);
EX_API(ex_count) int ex_count(void);
EX_API(ex_parent) int ex_parent(int i); // -1 at the root
EX_API(ex_kind) int ex_kind(int i);
EX_API(ex_commit_only) int ex_commit_only(int i);
EX_API(ex_start) int ex_start(int i);
EX_API(ex_width) int ex_width(int i);
EX_API(ex_height) int ex_height(int i);
EX_API(ex_full_height) int ex_full_height(int i);
EX_API(ex_font_size) int ex_font_size(int i);
EX_API(ex_font) const char *ex_font(int i);
EX_API(ex_color) const char *ex_color(int i);
EX_API(ex_tabular) int ex_tabular(int i);
EX_API(ex_rich_button) int ex_rich_button(int i);
EX_API(ex_list_rows) int ex_list_rows(int i);
EX_API(ex_padding_x) int ex_padding_x(int i);
EX_API(ex_margin_top) int ex_margin_top(int i);
EX_API(ex_min_zero) int ex_min_zero(int i); // bit 0 width, bit 1 height
EX_API(ex_tag) const char *ex_tag(int i);
EX_API(ex_absolute) int ex_absolute(int i);
EX_API(ex_relative) int ex_relative(int i);
EX_API(ex_selected) int ex_selected(int i);
EX_API(ex_controls) const char *ex_controls(int i);
EX_API(ex_detents) const char *ex_detents(void);
EX_API(ex_nav_key) const char *ex_nav_key(int i);
EX_API(ex_nav_back) const char *ex_nav_back(int i);
EX_API(ex_can_back) int ex_can_back(void);
EX_API(ex_back) int ex_back(void);
EX_API(ex_location) const char *ex_location(void);
EX_API(ex_go) int ex_go(const char *path);
// The top sheet/dialog is a node index or -1. A lock returns a mask of
// portrait and landscape primary/secondary bits, with current (16) and
// natural (32) flags. Zero means no lock and -1 means a conflict.
EX_API(ex_dialog) int ex_dialog(void);
EX_API(ex_dismiss) int ex_dismiss(void);
EX_API(ex_modal) int ex_modal(void);
EX_API(ex_orientation) int ex_orientation(void);
EX_API(ex_wake) int ex_wake(void);
EX_API(ex_dom_id) const char *ex_dom_id(int i);
EX_API(ex_option) const char *ex_option(int i);
EX_API(ex_switch) int ex_switch(int i);
EX_API(ex_radio) int ex_radio(int i);
EX_API(ex_role) const char *ex_role(int i);
EX_API(ex_name) const char *ex_name(int i);
EX_API(ex_pressed) int ex_pressed(int i); // -1 if aria-pressed was omitted
EX_API(ex_icon) const char *ex_icon(int i);
EX_API(ex_explicit_style) int ex_explicit_style(int i);
EX_API(ex_button_style) const char *ex_button_style(int i);
EX_API(ex_label_id) const char *ex_label_id(int i);
EX_API(ex_gap) int ex_gap(int i); // logical pixels
EX_API(ex_full_width) int ex_full_width(int i);
EX_API(ex_padding_top) int ex_padding_top(int i);
EX_API(ex_padding) int ex_padding(int i);
EX_API(ex_flex) int ex_flex(int i);       // grow weight
EX_API(ex_heading) int ex_heading(int i); // 0 for ordinary text
EX_API(ex_visible) int ex_visible(int i); // includes ancestor visibility
EX_API(ex_disabled) int ex_disabled(int i);
EX_API(ex_checked) int ex_checked(int i);
// Count bytes rather than looking for a terminator. A decoded route value
// can contain U+0000 followed by more text.
EX_API(ex_text_length) int ex_text_length(int i);
EX_API(ex_text) const char *ex_text(int i);   // text, button title, or current input value
EX_API(ex_has_text) int ex_has_text(int i);   // distinguishes an empty binding from no binding
EX_API(ex_label) const char *ex_label(int i); // accessibility name
EX_API(ex_has_label) int ex_has_label(int i); // includes an explicitly empty name
EX_API(ex_placeholder) const char *ex_placeholder(int i);
EX_API(ex_id) const char *ex_id(int i);                 // testId or ""
EX_API(ex_press) int ex_press(int i);                   // button or toggle. Returns 1 if handled.
EX_API(ex_input) int ex_input(int i, const char *utf8); // 1 on success. Max 1023 bytes.
#endif
