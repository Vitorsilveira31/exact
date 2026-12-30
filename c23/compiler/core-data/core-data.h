// Plan-selected questions and the transactional outbox carried by the core door.
#ifndef COMPILER_CORE_DATA_H
#define COMPILER_CORE_DATA_H
#include "../num/num.h"
#include "../plan/plan.h"
#include "../core-route/core-route.h"
#include "../core/core.h"
#include "../core-eval/core-eval.h"

struct observers {
    struct size_slice_pair_list_x1 first;
    struct size_u32_option_pair_list_x1 second;
};

struct size_bool_core_data_failure_option_triple_list {
    struct size_bool_core_data_failure_option_triple *at;
    uint32_t count, room;
};

struct mutation_effects {
    struct size_bool_core_data_failure_option_triple_list flags;
    struct u32_plan_value_pair_option value;
    struct size_list refresh;
    // The keys of the sends of a keyed mutation that have not ended.
    struct size_plan_value_pair_list keys;
    struct any prepared;
};

struct book;
struct owner_links {
    size_t (*declaration)(struct book *, size_t);
    size_t (*rows)(struct book *);
    void (*truncate)(struct book *, size_t);
    struct size_slice_pair_list (*entries)(struct book *);
    void (*update)(struct book *, size_t, struct slice_option, double);
};

struct resource_list {
    struct resource *at;
    uint32_t count, room;
};

struct size_core_data_question_map_option;
// The borrowed view keeps optional operations out of the book's vtable.
struct resource_rows {
    struct resource_list rows;
    const struct owner_links *owners;
    struct plan_value_option (*project)(struct resource_list, size_t, size_t, size_t, struct size_core_data_question_map_option);
    uint64_t since;
};

struct core_data_viewport_sample;
struct core_data_terminal_surface_sample_option;
struct core_data_terminal_surface_sample;
struct host_facts;
struct core_data_capability;
struct host_facts_option;
struct f64_due_pair_option;
struct core_data_work_option;
struct hearing_option;
struct heard;
struct core_data_capability_option;
struct core_data_question;
struct core_data_failure;
struct core_data_question_option;
enum ticket_state : uint8_t;
struct core_data_target_option;
struct core_data_target;
struct plan_value_core_data_failure_result;
struct size_core_data_question_map;
struct issued_list;
struct issued_http_list;
struct events;
struct core_data_target_u64_core_data_failure_triple_list;
struct core_data_failure_option;
struct send_list;
struct core_data_capability_plan_value_core_data_failure_result_pair_option;
struct mutation_effects_option;
struct root_reads_option;
// The implementation is named only by a selected source link. Prepared work crosses back into the
// same book after the core seals the turn.
struct book {
    void *self;
    enum any_kind kind;
    struct resource_rows (*resources)(void *);
    struct size_list (*sampled_rows)(void *);
    struct core_data_viewport_sample *(*viewport_sample_mut)(void *);
    struct size_list (*surface_rows)(void *);
    struct core_data_terminal_surface_sample_option (*replace_terminal_surface)(void *, struct core_data_terminal_surface_sample);
    struct size_list (*host_fact_rows)(void *);
    struct page_page_option (*replace_window_page)(void *, struct page_page_option);
    const struct host_facts *(*host_facts)(void *);
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    // Keep a stream's last event `current` through a refresh or a failure of the same
    // arguments.
    void (*confirm_event)(void *, size_t, struct core_data_capability);
    // A stream has no last byte, so any change to its arguments asks again, even when the
    // request reads the same.
    void (*subscribed)(void *, size_t);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
    // Send the messages of later actions to connection `id` of this resource.
    void (*connected)(void *, size_t, uint64_t);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    // Whether the value on screen is an answer, perhaps to earlier arguments.
    bool (*has_answer)(void *, size_t);
#endif
    // The value went back to its placeholder, so the arguments it answered are not `current`.
    void (*forget_answer)(void *, size_t);
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    struct slice_option (*replace_resolved_locale)(void *, struct slice);
#endif
    struct host_facts_option (*replace_host_facts)(void *, struct host_facts);
    struct slice (*enable_accounts)(void *);
    struct slice_option (*account_seal)(void *);
    void (*note_account_answer)(void *, size_t, const struct plan_value *);
    // The ticket of the next request.
    uint64_t (*next_ticket)(void *);
    // The login can have changed. No other resource takes an answer to an earlier request.
    void (*keep_answers_apart)(void *);
    bool (*heard)(void *);
    struct f64_due_pair_option (*due)(void *);
    struct size_option (*step_poll)(void *, size_t, const struct plan *, double, double, bool, double);
    void (*reschedule_poll)(void *, size_t, double, double, double);
    // The request that asks feed `index` again, with the arguments its answer has.
    struct core_data_work_option (*feed_work)(void *, const struct plan *, size_t);
    // Send `work` for feed `index` without touching what the screen shows. `turn` cancels the
    // ask this one replaces, if any, and issues the new one. No work only cancels.
    bool (*ask_feed)(void *, size_t, struct core_data_work_option, double, bool (*)(void *context, struct capability_record_option, struct capability_record_option *out, struct core_verdict *error), void *, struct core_verdict *error);
    struct hearing_option (*feed_hearing)(void *, size_t, struct u8_list_slice_option_pair_option, bool);
    struct size_option (*feed_held)(void *);
    bool (*feed_hides)(void *, size_t, bool);
    void (*feed_heard)(void *, size_t, struct heard, double);
    bool (*show_feeds)(void *, bool, bool, double);
    // The request `ticket` has reached its limit. It is the host's to stop when it ends here.
    struct core_data_capability_option (*time_out)(void *, uint64_t, double, bool);
    void (*set_follow)(void *, size_t, bool, double);
    const struct plan_value *(*next_outcome)(void *, size_t);
    const struct plan_value *(*next_outcome_key)(void *, size_t);
    void (*finish_follow)(void *, size_t, double);
    bool (*defer)(void *, size_t, bool);
    // Whether a mutation runs or waits.
    bool (*sending)(void *);
    size_t (*waiting)(void *, size_t);
    size_t (*binding)(void *, size_t);
    void (*bind)(void *, size_t, size_t);
    size_t (*cell)(void *, size_t, enum resource_part);
    bool (*is_current)(void *, size_t);
    bool (*question_current)(void *, size_t, const struct core_data_question *);
    struct size_list (*failure_readers)(void *);
    struct slice_option (*failure_message)(void *, size_t);
    const struct core_data_failure *(*cause)(void *, size_t, const struct core_data_question *);
    bool (*ask)(void *, size_t, const struct plan *, bool (*)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *, enum demand, const struct core_data_question *, struct plan_value_option, struct core_data_question_option *out, struct trap *error);
    enum ticket_state (*state)(void *, struct core_data_capability);
    // The target of a live capability, from its issuing record.
    struct core_data_target_option (*target)(void *, struct core_data_capability);
    bool (*is_http)(void *, struct core_data_target);
    // The canonical asked arguments currently held for root resource `index`, if any.
    struct plan_value_list_option (*resource_asked)(void *, size_t);
    // The type a reply to this target settles: the resource's or the mutation's.
    uint32_t (*reply_type)(void *, const struct plan *, struct core_data_target);
    // The reply to `target`, decoded against `held`, the value a resource holds.
    struct plan_value_core_data_failure_result (*decode)(void *, const struct plan *, struct core_data_target, struct u8_list, const struct plan_value *);
    struct core_data_question (*member_answer)(void *, size_t, size_t, struct plan_value_core_data_failure_result, struct core_data_question_option);
    struct size_plan_value_map_option (*indexed_changes)(void *, const struct plan *, uint32_t, struct size_core_data_question_map);
    const struct plan_value *(*aggregate)(void *, size_t, const struct core_data_question *);
    bool (*member_call_write)(void *, size_t, struct builder *);
    const struct plan_value *(*member_value)(void *, size_t, size_t);
    struct core_data_failure (*body_failure)(void *, const struct plan *, struct core_data_target, struct u8_list);
    struct issued_list (*take_calls)(void *);
    struct issued_list (*take_calls_to)(void *, struct slice);
    struct issued_http_list (*take_http)(void *);
    struct u64_list (*take_cancelled)(void *);
    struct events (*take_events)(void *);
    bool (*reserve_failure)(void *, struct core_fault *error);
    struct core_data_target_u64_core_data_failure_triple_list (*pending_failures)(void *);
    void (*settled_failures)(void *);
    void (*spent)(void *, struct core_data_capability, struct core_data_failure_option, struct unit_slice_option_result);
    bool (*mutations)(void *, const struct plan *, const struct instances_context_plan_value *, struct size_slice_pair_list *, struct send_list, struct u32_plan_value_pair_list *, struct size_option, struct core_data_capability_plan_value_core_data_failure_result_pair_option, struct mutation_effects_option *out, struct core_fault *error);
    bool (*prepare)(void *, const struct plan *, struct core_turn *, struct size_core_data_question_map, struct mutation_effects_option, struct root_reads_option (*)(void *context, size_t), void *, struct any *out, struct core_fault *error);
    void (*install)(void *, struct any, double);
    struct u64_u64_map (*canonical_encode)(void *, bool, struct u8_list *);
};

enum heard_kind : uint8_t {
    HEARD_ANSWER,
    HEARD_RETRY,
    HEARD_STOP,
};
// What an ask came back with.
struct heard {
    enum heard_kind kind;
    union {
        // An answer and whether it changed the resource. A 304 or 412 brings no bytes.
        struct {
            bool first;
            struct u8_list_slice_option_pair_option second;
        } answer;
    };
};

// What a reply is before it is decoded.
enum hearing : uint8_t {
    // The answer to an ask the screen waits for.
    HEARING_OPEN,
    // The answer to an ask nobody sees.
    HEARING_QUIET,
    // The bytes already on screen.
    HEARING_UNCHANGED,
    // The answer to an ask that a return to the screen replaced.
    HEARING_SUPERSEDED,
    // The reply to an ask that a write settled during, or that a server refused to hold.
    HEARING_STALE,
};

// The outstanding ask is the resource's `held.active`. With `due` also set, a newer ask replaces
// it, and its answer is dropped.
struct feeds_feed {
    size_t resource;
    struct f64_option due;
    // The outstanding ask is one the screen shows as pending.
    bool open;
    // A write settled while the outstanding ask was out.
    bool stale;
    // The bytes of the answer on screen; none after a failure showed.
    struct u8_list_option body;
    // The `ETag` of the answer on screen without its `W/`, until an ask fails.
    struct slice_option tag;
    // When the feed's own ask went out.
    double asked;
    // The server may hold the outstanding ask.
    bool held;
    // The last ask was a held one that failed.
    bool lost;
    // Whether the server has answered a held ask. False once only a plain ask got an answer.
    struct bool_option holds;
    uint32_t failures;
};

struct feeds_feed_list {
    struct feeds_feed *at;
    uint32_t count, room;
};

struct feeds {
    struct feeds_feed_list rows;
    bool hidden;
    bool focused;
};

// Host-supplied delivery metadata observed by `exactDelivery()`.
struct delivery_facts {
    struct slice stream;
    uint64_t seq;
    uint64_t embedded_seq;
    bool staged;
    // Only a host with a known binary flavor can supply this fact (LLP 1172.014 E8).
    struct bool_option production;
    uint8_t check_status;
    struct slice sunset;
    struct slice_list interpreted;
    struct slice compatibility_id;
    struct slice version;
    struct slice build_number;
};

// Host-supplied wall time, locale/place, delivery, activities, and surface records.
struct host_facts {
    double epoch_at_zero;
    double utc_offset;
    struct slice locale;
    struct slice format_locale;
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    // Device preferences in order. Hosts with one language supply only `locale`.
    struct slice_list preferred_languages;
#endif
    struct slice resolved_locale;
    struct slice time_zone;
    double seed;
    struct delivery_facts delivery;
    bool activities_linked;
    // Only a subscribed host supplies this field. A baked page has focus.
    struct page_page_option window_page;
#if EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
    // Fixed before opening the route, including the root's initial tasks.
    struct slice_option window_name;
#endif
    struct slice_option activities_json;
#if EXACT_VIDEO_PICTURE
    // Whether this device can show a video above other apps.
    bool floats_video;
#endif
    struct slice_slice_map surfaces;
};

struct json_reader {
    const struct plan *plan;
    struct slice text;
    struct u8_list bytes;
    size_t at;
    // Activity records require every field. Only the host supplies root linkage.
    struct bool_option linked;
    bool build;
    struct slice scratch;
    struct plan_value_list items;
};

// Linked only when the plan reads failure records.
struct fetch_failures {
    struct core_data_failure (*decode)(const struct plan *, const struct fetches_row *, uint32_t, struct u8_list);
    struct slice (*http_reason)(const struct plan *, const struct fetches_row *, struct u8_list);
};

struct http_request;
struct fetch_link {
    bool (*request)(const struct plan *, const struct fetches_row *, struct plan_value_list, struct slice_option, struct http_request *out, struct core_data_failure *error);
    struct plan_value_core_data_failure_result (*page)(const struct plan *, const struct fetches_row *, uint32_t, struct u8_list, struct u64_size_pair);
    struct plan_value_option (*reply)(const struct plan *, const struct fetches_row *, uint32_t, struct u8_list, const struct plan_value *);
    const struct fetch_failures *failure;
};

struct http_request {
    struct slice method;
    struct slice url;
    struct slice_slice_pair_list headers;
    struct u8_list body;
};

struct http_work {
    struct slice target;
    struct http_request request;
    bool forced;
    bool cacheable;
    // The most milliseconds the whole request may take.
    struct u32_option timeout;
};

// Issued work's authority. Only the book issues one; its target is read from the live issuing
// record, never from the bearer.
struct core_data_capability {
    uint64_t ticket;
    struct capability_record record;
};

struct issued_http {
    struct core_data_capability capability;
    struct http_work work;
};

// The most recent answer and its encoded size, even when it exceeded the entry limit.
struct kept_measured {
    struct plan_value value;
    size_t bytes;
};

// One kept resource entry: canonical request identity, typed value, and optional HTTP validators
// (`ETag` / `Last-Modified`) for conditional `304` relaunch refresh (`LLP 1240.004` D2).
struct kept_entry {
    struct u8_x32 key;
    struct plan_value value;
    struct slice_option etag;
    struct slice_option last_modified;
};

struct slice_kept_entry_map {
    struct slice_kept_entry_map_entry *at;
    uint32_t count, room;
};

// Decoded kept entries keyed by resource name. `account_key` is `None` for public (`EXKP` v1/v3)
// images and `Some(key)` for account-partitioned (`EXKP` v2/v4) images (`LLP 1172.009` step 3,
// `LLP 1240.004` D2).
struct kept_image {
    struct slice_option account_key;
    struct slice_kept_entry_map entries;
};

struct retired {
    struct u64_list value;
};

enum core_data_cause_kind : uint8_t {
    CORE_DATA_CAUSE_REPORT,
    CORE_DATA_CAUSE_PAGE_LIMIT,
    CORE_DATA_CAUSE_RETIRED,
};
struct core_data_cause {
    enum core_data_cause_kind kind;
    union {
        struct plan_value report;
    };
};

// The failure value visible to Contract, with fields in declaration order. A `true` says that the
// server refuses the answer to this person, so the resource shows its placeholder again.
struct core_data_failure {
    struct core_data_cause first;
    bool second;
};

// A root binding's candidate reads and, for a computed derive, its cell and declaration.
struct root_reads {
    struct size_set cells;
    struct size_size_pair_option derive;
    bool after_alias;
};

enum core_data_target_kind : uint8_t {
    CORE_DATA_TARGET_RESOURCE,
    CORE_DATA_TARGET_MEMBER,
    CORE_DATA_TARGET_MUTATION,
};
struct core_data_target {
    enum core_data_target_kind kind;
    union {
        size_t resource;
        struct {
            size_t family;
            size_t id;
        } member;
        struct {
            size_t index;
            struct str_id source;
            struct size_option fetch;
        } mutation;
    };
};

struct core_data_call {
    bool forced;
    struct slice target;
    struct slice source;
    struct u8_list args;
};

struct issued {
    struct core_data_capability capability;
    struct core_data_call call;
};

enum sample_kind_kind : uint8_t {
    SAMPLE_KIND_NONE,
    SAMPLE_KIND_VIEWPORT,
    SAMPLE_KIND_TERMINAL_SURFACE,
    SAMPLE_KIND_HOST_FACT,
    SAMPLE_KIND_POLL,
    SAMPLE_KIND_ACCOUNT,
    SAMPLE_KIND_STREAM,
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
    SAMPLE_KIND_SOCKET,
#endif
};
struct sample_kind {
    enum sample_kind_kind kind;
    union {
        size_t poll;
        uint64_t stream;
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
        // The number of the WebSocket connection that opened last.
        uint64_t socket;
#endif
    };
};

struct core_data_baked {
    struct plan_value_list args;
    struct bytes bytes;
    bool ready;
};

struct core_data_baked_option {
    bool some;
    struct core_data_baked value;
};

struct core_data_capability_option {
    bool some;
    struct core_data_capability value;
};

struct http_request_option {
    bool some;
    struct http_request value;
};

struct core_data_asked {
    struct plan_value_list_option asked;
    struct plan_value_list_option answered;
    struct slice_option failure;
    struct core_data_capability_option active;
    bool closed;
    bool unmounted;
    struct http_request_option in_flight_http;
    bool reread;
    uint64_t by;
};

struct fetches_row_fetch_link_pair {
    struct fetches_row first;
    struct fetch_link second;
};

struct fetches_row_fetch_link_pair_option {
    bool some;
    struct fetches_row_fetch_link_pair value;
};

struct resource {
    struct slice name;
    struct slice source;
    uint32_t ty;
    size_t context;
    struct plan_value placeholder;
    struct core_data_baked_option baked;
    struct core_eval_step_list_list args;
    struct core_eval_step_list_option gate;
    // A component-owned resource's second gate entry: whether its instance is mounted (LLP
    // 1191 S4b). Read only while the gate is closed.
    struct core_eval_step_list_option mount;
    struct core_data_asked held;
    struct any family;
    size_t binding;
    struct sample_kind sample;
    struct fetches_row_fetch_link_pair_option fetch;
};

// A scalar product reads only the status bits. Each selected list implementation carries its own
// update across the settlement boundary.
struct list_change {
    bool pending;
    bool failed;
    bool current;
    bool changed;
    struct any payload;
};

enum core_data_work_kind : uint8_t {
    CORE_DATA_WORK_CALL,
    CORE_DATA_WORK_HTTP,
};
struct core_data_work {
    enum core_data_work_kind kind;
    union {
        struct core_data_call call;
        struct http_work http;
    };
};

// The answer of another resource, and the ticket of the request that brought it.
struct shared_taken {
    struct plan_value value;
    uint64_t by;
};

struct shared_taken_option {
    bool some;
    struct shared_taken value;
};

enum core_data_question_kind : uint8_t {
    CORE_DATA_QUESTION_SAMPLE,
    CORE_DATA_QUESTION_BAKED,
    CORE_DATA_QUESTION_FAMILY,
    CORE_DATA_QUESTION_PAGES,
    CORE_DATA_QUESTION_CLOSE,
    CORE_DATA_QUESTION_UNMOUNT,
    CORE_DATA_QUESTION_REUSE,
    CORE_DATA_QUESTION_REREAD,
    CORE_DATA_QUESTION_REJECTED,
    CORE_DATA_QUESTION_ASK,
};
// What settlement does with a resource. `Unmount` closes it because the instance that owns it is
// unmounted: its request is retired and its value is the stand-in carried here.
struct core_data_question {
    enum core_data_question_kind kind;
    union {
        struct plan_value sample;
        struct {
            struct plan_value_list args;
            struct plan_value value;
        } baked;
        struct list_change family;
        struct list_change pages;
        struct plan_value unmount;
        struct {
            struct plan_value_list args;
        } reuse;
        struct plan_value_list reread;
        struct {
            struct plan_value_list args;
            struct core_data_failure cause;
        } rejected;
        struct {
            struct plan_value_list args;
            struct core_data_work work;
            // What the view shows until the reply: the answer of another resource.
            struct shared_taken_option taken;
        } ask;
    };
};

struct events {
    struct u64_list released;
    struct u64_list cancelled;
};

// Complete host viewport sample observed synchronously by `exactViewport()`.
struct core_data_viewport_sample {
    struct f32_x2 points;
    struct f32_x4 safe_area;
    float keyboard_height;
    uint32_t preferences;
    struct env_viewport_fold fold;
    // Only iOS maps the host body font to a Dynamic Type category.
    struct bool_option ios_accessibility_text_size;
};

struct core_data_samples_core_data_viewport_sample_callback {
    struct size_list rows;
    struct core_data_viewport_sample sample;
    struct plan_value_option (*project)(const struct plan *, uint32_t, const struct core_data_viewport_sample *);
};

// Host-supplied terminal surface snapshot observed synchronously by `resource terminal =
// exactSurface("terminal") as shape Terminal`.
struct core_data_terminal_surface_sample {
    struct slice mode;
    struct slice images;
    uint8_t colors;
    uint64_t log;
    struct slice printed;
    uint64_t seq;
};

struct core_data_samples_core_data_terminal_surface_sample_callback {
    struct size_list rows;
    struct core_data_terminal_surface_sample sample;
    struct plan_value_option (*project)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *);
};

struct core_data_samples_host_facts_callback {
    struct size_list rows;
    struct host_facts sample;
    struct plan_value_option (*project)(const struct plan *, const struct resources_row *, const struct host_facts *);
};

// Only books with keyed app calls keep encodings, indexed by resource.
struct members_writes {
    struct size_slice_list_map_x1 value;
};

struct timeouts_limit_list {
    struct timeouts_limit *at;
    uint32_t count, room;
};

// A row outlives its request until the next limited request leaves.
struct timeouts_limits {
    struct timeouts_limit_list value;
};

struct issued_list {
    struct issued *at;
    uint32_t count, room;
};

struct issued_http_list {
    struct issued_http *at;
    uint32_t count, room;
};

struct u64_core_data_capability_core_data_target_pair_map {
    struct u64_core_data_capability_core_data_target_pair_map_entry *at;
    uint32_t count, room;
};

struct core_data_target_u64_core_data_failure_triple_list {
    struct core_data_target_u64_core_data_failure_triple *at;
    uint32_t count, room;
};

struct mutation_list {
    struct mutation *at;
    uint32_t count, room;
};

struct u64_due_pair_option_list {
    struct u64_due_pair_option *at;
    uint32_t count, room;
};

struct due_deadlines {
    struct u64_due_pair_option_list tree;
};

struct fetch_link_option {
    bool some;
    struct fetch_link value;
};

struct data {
    struct members_writes writes;
    struct observers observers;
    struct resource_list resources;
    struct core_data_samples_core_data_viewport_sample_callback *viewport;
    struct core_data_samples_core_data_terminal_surface_sample_callback *terminal_surface;
    struct core_data_samples_host_facts_callback *host_facts;
    struct polls_samples *polls;
    struct feeds feeds;
    struct timeouts_limits limits;
    size_t local_slots;
    struct size_list failure_readers;
    struct u32_size_map mutation_by_slot;
    uint64_t next;
    size_t member_rows;
    struct size_size_size_pair_map_option derive_cells;
    struct issued_list issued;
    struct issued_http_list http;
    struct u64_list cancelled;
    struct retired retired;
    struct u64_core_data_capability_core_data_target_pair_map live;
    struct core_data_target_u64_core_data_failure_triple_list pending_failures;
    struct events events;
    struct mutation_list mutations;
    struct due_deadlines due;
    uint64_t sent;
    struct size_list refresh_writers;
    struct u32_size_map fetch_by_source;
    struct fetch_link_option fetch_link;
    struct account_state *account;
    uint64_t since;
    bool heard;
};

struct account_state {
    struct slice seal;
    struct plan_value_option cached;
};

enum ticket_state : uint8_t {
    TICKET_STATE_LIVE,
    TICKET_STATE_CONSUMED,
    TICKET_STATE_CANCELLED,
    TICKET_STATE_UNKNOWN,
};

struct core_data_capability_core_data_work_pair_list {
    struct core_data_capability_core_data_work_pair *at;
    uint32_t count, room;
};

struct prepared_question {
    size_t index;
    struct core_data_question question;
    struct core_data_capability_option cap;
    struct http_request_option http;
    struct core_data_capability_core_data_work_pair_list early;
};

struct prepared_question_list {
    struct prepared_question *at;
    uint32_t count, room;
};

struct core_data_capability_core_data_target_core_data_work_triple_list {
    struct core_data_capability_core_data_target_core_data_work_triple *at;
    uint32_t count, room;
};

struct size_mutation_map {
    struct size_mutation_map_entry *at;
    uint32_t count, room;
};

struct core_data_prepared {
    struct size_any_pair_list lists;
    struct prepared_question_list changes;
    struct plan_value_list_option sample_args;
    struct u64_list cancelled;
    uint64_t next;
    size_t member_rows;
    uint64_t sent;
    struct core_data_capability_core_data_target_core_data_work_triple_list sends;
    struct size_mutation_map mutations;
    struct size_size_map refresh_writers;
    struct bool_option write_settled;
};

enum link_members : uint8_t {
    LINK_MEMBERS_NONE,
    LINK_MEMBERS_HTTP,
    LINK_MEMBERS_CALLS,
};

enum member_key_kind : uint8_t {
    MEMBER_KEY_NUMBER,
    MEMBER_KEY_BOOL,
    MEMBER_KEY_SHORT,
    MEMBER_KEY_LONG,
};
struct member_key {
    enum member_key_kind kind;
    union {
        uint64_t number;
        bool bool_;
        struct {
            uint8_t first;
            struct u8_x14 second;
        } short_;
        struct slice long_;
    };
};

enum members_positions_kind : uint8_t {
    MEMBERS_POSITIONS_EMPTY,
    MEMBERS_POSITIONS_ONE,
    MEMBERS_POSITIONS_MANY,
};
struct members_positions {
    enum members_positions_kind kind;
    union {
        size_t one;
        struct size_list *many;
    };
};

struct member_shared_list {
    struct member **at;
    uint32_t count, room;
};

struct size_core_data_failure_map {
    struct size_core_data_failure_map_entry *at;
    uint32_t count, room;
};

struct members_live {
    struct size_set *join_reads;
    struct size_list *order;
    struct member_key_size_map *keys;
    struct member_shared_list by_id;
    struct members_positions_list *positions;
    struct size_list *ordinals;
    size_t pending;
    size_t stale;
    struct size_core_data_failure_map failed;
    struct plan_value_option aggregate;
    struct plan_value_option previous;
};

struct family {
    bool dependent_join;
    bool visit_inputs;
    struct core_eval_step_list list;
    struct core_eval_step_list key;
    struct plan_value initial;
    struct members_live live;
};

struct core_data_failure_option {
    bool some;
    struct core_data_failure value;
};

struct member {
    struct core_data_asked asked;
    struct plan_value value;
    struct core_data_failure_option failure;
};

struct size_core_data_work_pair_list {
    struct size_core_data_work_pair *at;
    uint32_t count, room;
};

struct core_data_capability_list {
    struct core_data_capability *at;
    uint32_t count, room;
};

// A list or an argument changed. Capabilities are issued and retired at commit.
struct members_edit {
    struct members_live live;
    struct size_core_data_work_pair_list issue;
    struct core_data_capability_list cancel;
};

struct size_members_update_map {
    struct size_members_update_map_entry *at;
    uint32_t count, room;
};

// Only the answering member changes on a delivery. Repeated occurrences share it.
struct land {
    struct size_members_update_map updates;
    size_t pending;
    size_t stale;
    size_t failed;
    bool changed;
    struct plan_value_option projection;
};

struct members_update {
    struct plan_value_option value;
    struct core_data_failure_option failure;
    bool answered;
    struct core_data_capability_option next;
};

struct parameters {
    struct core_eval_scope *first;
    struct plan_value_list second;
};

enum sweeps_row_kind : uint8_t {
    SWEEPS_ROW_DERIVE,
    SWEEPS_ROW_RESOURCE,
    SWEEPS_ROW_MEMBER,
};
struct sweeps_row {
    enum sweeps_row_kind kind;
    union {
        size_t derive;
        size_t resource;
    };
};

struct send {
    size_t pc;
    size_t index;
    struct str_id source;
    struct plan_value_list args;
    // Names this send to the app. No request carries it.
    struct plan_value_option key;
};

struct core_data_work_core_data_failure_result {
    bool ok;
    union {
        struct core_data_work value;
        struct core_data_failure error;
    };
};

// A send waiting or starting: its fetch row, its request (none when it cannot be assembled) and
// its number among all sends.
struct mutations_pending {
    struct str_id source;
    struct size_option fetch;
    struct core_data_work_core_data_failure_result work;
    uint64_t seq;
};

enum due_kind : uint8_t {
    DUE_THEN,
    DUE_COMPLETION,
    DUE_QUEUE,
    DUE_TIMER,
    DUE_POLL,
    DUE_FEED,
    DUE_TIMEOUT,
    DUE_LIVE_TIME,
};
// Committed work due at the same clock runs by kind, then by index.
struct due {
    enum due_kind kind;
    union {
        size_t then;
        struct {
            size_t first;
            uint32_t second;
        } completion;
        size_t queue;
        size_t timer;
        size_t poll;
        // The next ask of a resource over a `live` source.
        size_t feed;
        // The end of the request with this ticket.
        uint64_t timeout;
    };
};

struct mutations_completion {
    uint64_t seq;
    uint32_t action;
    bool failed;
    // The failure, or the reply that the action takes.
    struct plan_value_option outcome;
    struct plan_value_option key;
};

struct mutations_completion_list {
    struct mutations_completion *at;
    uint32_t count, room;
};

struct mutations_completion_list_x1 {
    struct mutations_completion_list at[1];
};

struct completions {
    struct mutations_completion_list_x1 value;
};

struct core_data_capability_u64_pair_list {
    struct core_data_capability_u64_pair *at;
    uint32_t count, room;
};

struct mutations_pending_shared_list {
    struct mutations_pending **at;
    uint32_t count, room;
};

struct u64_due_pair {
    uint64_t first;
    struct due second;
};

struct u64_due_pair_option {
    bool some;
    struct u64_due_pair value;
};

struct mutation {
    struct core_data_capability_u64_pair_list active;
    struct mutations_pending_shared_list waiting;
    bool follow;
    struct completions completions;
    struct u64_due_pair_option armed;
    bool deferred;
    // The local key of each observed send that has not ended, in the order of acceptance.
    struct u64_plan_value_pair_list keys;
    uint64_t concluded;
    struct core_data_failure_option failure;
};

struct size_mutations_pending_pair_list {
    struct size_mutations_pending_pair *at;
    uint32_t count, room;
};

struct mutation_changes {
    struct size_mutation_map rows;
    struct size_mutations_pending_pair_list opens;
    struct size_size_map opening;
    struct core_data_capability_list drops;
    struct size_size_map refresh_writers;
    uint64_t sent;
    // A write was answered or could not leave.
    bool ended;
    struct u32_plan_value_pair_option value;
    struct size_list refresh;
};

struct continuation {
    uint64_t generation;
    struct plan_value next;
};

struct continuation_option {
    bool some;
    struct continuation value;
};

struct pages_request {
    uint64_t generation;
    size_t index;
    struct plan_value cursor;
};

struct pages_request_option {
    bool some;
    struct pages_request value;
};

struct pages_state {
    struct plan_value_option query;
    uint64_t generation;
    struct continuation_option committed;
    struct pages_request_option pending;
    // A later page was asked for before or during the refresh in flight. Its request waits
    // for the new first page.
    bool more;
    struct core_data_failure_option head_failure;
    struct core_data_failure_option tail_failure;
};

struct size_projection_view_map {
    struct size_projection_view_map_entry *at;
    uint32_t count, room;
};

// Only a page chain remembers prefix charges. An item-local key has the same cost in every
// occurrence of its region in this generation.
struct key_charges {
    struct u32_size_map value;
};

// A draft carries the new cumulative extent. Neither a refused turn nor an unanswered request
// changes the extent used to validate the next page.
struct costs {
    struct bounds_size size;
    struct plan_value_list lengths;
    struct key_charges keys;
};

struct costs_option {
    bool some;
    struct costs value;
};

struct projection_cache {
    struct size_projection_view_map views;
    struct costs_option costs;
};

struct core_data_pages_pages {
    size_t ordinal;
    size_t max;
    uint32_t cursor_ty;
    struct core_eval_step_list query;
    struct core_eval_step_list next;
    struct pages_state state;
    struct plan_value_list chunks;
    struct plan_value_option aggregate;
    struct plan_value_option previous;
    struct projection_cache projection;
};

enum delta_kind : uint8_t {
    DELTA_KEEP,
    DELTA_CLEAR,
    DELTA_PUT,
};
// Only the new page travels with a settlement. No committed page is copied unless a reader
// actually requests the aggregate.
struct delta {
    enum delta_kind kind;
    union {
        struct {
            size_t index;
            struct plan_value page;
            struct costs costs;
        } put;
    };
};

struct core_data_question_option {
    bool some;
    struct core_data_question value;
};

struct pages_change {
    struct pages_state state;
    struct delta delta;
    bool has_more;
    bool capped;
    bool answered;
    struct size_plan_value_map projections;
    struct plan_value_option aggregate;
    struct core_data_question_option request;
    struct plan_value_list_option replacement;
};

struct projection_view {
    struct page_projection flat;
    struct size_option maximum;
    struct plan_value_option value;
    struct plan_value_option previous;
};

struct projection_landing {
    size_t cell;
    struct key_charges *keys;
    struct plan_value_list_size_pair_option append;
};

struct polls_entry {
    size_t resource;
    uint32_t ty;
    double period;
    double next_ms;
    uint64_t seq;
    struct f64_option marker;
    struct plan_value value;
};

struct polls_entry_list {
    struct polls_entry *at;
    uint32_t count, room;
};

struct polls_samples {
    struct polls_entry_list entries;
};

struct timeouts_limit {
    uint64_t ticket;
    double at;
    bool extended;
};

struct plan_value_core_data_failure_result {
    bool ok;
    union {
        struct plan_value value;
        struct core_data_failure error;
    };
};

struct size_core_data_question_map {
    struct size_core_data_question_map_entry *at;
    uint32_t count, room;
};

struct size_core_data_question_map_option {
    bool some;
    struct size_core_data_question_map value;
};

struct core_data_terminal_surface_sample_option {
    bool some;
    struct core_data_terminal_surface_sample value;
};

struct host_facts_option {
    bool some;
    struct host_facts value;
};

struct f64_due_pair {
    double first;
    struct due second;
};

struct f64_due_pair_option {
    bool some;
    struct f64_due_pair value;
};

struct core_data_work_option {
    bool some;
    struct core_data_work value;
};

struct hearing_option {
    bool some;
    enum hearing value;
};

struct core_data_target_option {
    bool some;
    struct core_data_target value;
};

struct core_data_target_u64_core_data_failure_triple {
    struct core_data_target first;
    uint64_t second;
    struct core_data_failure third;
};

struct send_list {
    struct send *at;
    uint32_t count, room;
};

struct core_data_capability_plan_value_core_data_failure_result_pair {
    struct core_data_capability first;
    struct plan_value_core_data_failure_result second;
};

struct core_data_capability_plan_value_core_data_failure_result_pair_option {
    bool some;
    struct core_data_capability_plan_value_core_data_failure_result_pair value;
};

struct mutation_effects_option {
    bool some;
    struct mutation_effects value;
};

struct size_bool_core_data_failure_option_triple {
    size_t first;
    bool second;
    struct core_data_failure_option third;
};

struct root_reads_option {
    bool some;
    struct root_reads value;
};

struct book_mut_size_core_data_question_map_pair {
    struct book *first;
    struct size_core_data_question_map second;
};

struct book_mut_size_core_data_question_map_pair_option {
    bool some;
    struct book_mut_size_core_data_question_map_pair value;
};

struct viewport_reader {
    struct plan_value_option (*call)(const struct plan *, uint32_t, const struct core_data_viewport_sample *);
};

struct viewport_reader_core_data_viewport_sample_pair {
    struct viewport_reader first;
    struct core_data_viewport_sample second;
};

struct viewport_reader_core_data_viewport_sample_pair_option {
    bool some;
    struct viewport_reader_core_data_viewport_sample_pair value;
};

struct member_key_size_map {
    struct member_key_size_map_entry *at;
    uint32_t count, room;
};

struct members_positions_list {
    struct members_positions *at;
    uint32_t count, room;
};

struct size_core_data_work_pair {
    size_t first;
    struct core_data_work second;
};

struct core_data_capability_core_data_work_pair {
    struct core_data_capability first;
    struct core_data_work second;
};

struct core_data_capability_core_data_target_core_data_work_triple {
    struct core_data_capability first;
    struct core_data_target second;
    struct core_data_work third;
};

struct core_data_capability_u64_pair {
    struct core_data_capability first;
    uint64_t second;
};

struct size_mutations_pending_pair {
    size_t first;
    struct mutations_pending second;
};

struct size_members_live_ref_map {
    struct size_members_live_ref_map_entry *at;
    uint32_t count, room;
};

struct size_members_live_ref_pair_list {
    struct size_members_live_ref_pair *at;
    uint32_t count, room;
};

struct size_members_live_ref_pair {
    size_t first;
    struct members_live *second;
};

struct size_kept_measured_map {
    struct size_kept_measured_map_entry *at;
    uint32_t count, room;
};

struct core_data_capability_core_data_target_pair {
    struct core_data_capability first;
    struct core_data_target second;
};

struct size_members_edit_box_pair_list {
    struct size_members_edit_box_pair *at;
    uint32_t count, room;
};

struct size_members_edit_box_pair {
    size_t first;
    struct members_edit *second;
};

struct size_core_data_work_map {
    struct size_core_data_work_map_entry *at;
    uint32_t count, room;
};

struct size_size_projection_view_map_map {
    struct size_size_projection_view_map_map_entry *at;
    uint32_t count, room;
};

struct projection_landing_option {
    bool some;
    struct projection_landing value;
};

struct core_data_question_bool_pair {
    struct core_data_question first;
    bool second;
};

struct core_data_question_bool_pair_option {
    bool some;
    struct core_data_question_bool_pair value;
};

struct polls_entry_option {
    bool some;
    struct polls_entry value;
};

struct core_data_viewport_sample_option {
    bool some;
    struct core_data_viewport_sample value;
};

struct size_sweeps_row_pair {
    size_t first;
    struct sweeps_row second;
};

struct size_sweeps_row_pair_option {
    bool some;
    struct size_sweeps_row_pair value;
};

struct kept_image_option {
    bool some;
    struct kept_image value;
};

struct plan_value_ref_core_data_failure_result {
    bool ok;
    union {
        const struct plan_value *value;
        struct core_data_failure error;
    };
};

struct plan_value_list_core_data_work_pair {
    struct plan_value_list first;
    struct core_data_work second;
};

struct plan_value_list_core_data_work_pair_option {
    bool some;
    struct plan_value_list_core_data_work_pair value;
};

struct book_mut_size_pair {
    struct book *first;
    size_t second;
};

struct book_mut_size_pair_option {
    bool some;
    struct book_mut_size_pair value;
};

struct size_core_data_capability_u64_triple {
    size_t first;
    struct core_data_capability second;
    uint64_t third;
};

struct size_core_data_capability_u64_triple_list {
    struct size_core_data_capability_u64_triple *at;
    uint32_t count, room;
};

struct u32_slice_pair_option_host_facts_option_pair {
    struct u32_slice_pair_option first;
    struct host_facts_option second;
};

struct ticket_state_option {
    bool some;
    enum ticket_state value;
};

struct size_core_data_question_map_entry {
    size_t key;
    struct core_data_question value;
};

struct slice_kept_entry_map_entry {
    struct slice key;
    struct kept_entry value;
};

struct member_key_size_map_entry {
    struct member_key key;
    size_t value;
};

struct size_core_data_failure_map_entry {
    size_t key;
    struct core_data_failure value;
};

struct size_members_update_map_entry {
    size_t key;
    struct members_update value;
};

struct size_projection_view_map_entry {
    size_t key;
    struct projection_view value;
};

struct size_mutation_map_entry {
    size_t key;
    struct mutation value;
};

struct size_members_live_ref_map_entry {
    size_t key;
    struct members_live *value;
};

struct size_kept_measured_map_entry {
    size_t key;
    struct kept_measured value;
};

struct u64_core_data_capability_core_data_target_pair_map_entry {
    uint64_t key;
    struct core_data_capability_core_data_target_pair value;
};

struct size_core_data_work_map_entry {
    size_t key;
    struct core_data_work value;
};

struct size_size_projection_view_map_map_entry {
    size_t key;
    struct size_projection_view_map value;
};

#include "support.h"

// ---- engine/core/src/ordered.rs ----------------------------------------------------------------

// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct size_members_live_ref_map ordered_small_map_size_members_live_ref(struct size_members_live_ref_pair_list entries);
// ---- engine/core-data/src/book.rs --------------------------------------------------------------

void observers_remove(struct observers *self, size_t index);
struct observers observers_default(void);
struct mutation_effects mutation_effects_from_changes(struct mutation_changes changes);
bool core_data_asked_is_current(const struct core_data_asked *self, struct plan_value_list now, size_t context);
bool core_data_asked_is_current_asked(const struct core_data_asked *self, size_t context);
void core_data_asked_reuse(struct core_data_asked *self, struct plan_value_list args, size_t _context);
bool core_data_asked_owes_read(const struct core_data_asked *self);
struct core_data_question_option resource_rows_follow_up(const struct resource_rows *self, size_t index);
struct plan_value_ref_list resource_rows_stand_ins(const struct resource_rows *self);
struct resource_rows data_resources(struct data *self);
struct size_list data_sampled_rows(struct data *self);
struct core_data_viewport_sample *data_viewport_sample_mut(struct data *self);
struct size_list data_surface_rows(struct data *self);
struct core_data_terminal_surface_sample_option data_replace_terminal_surface(struct data *self, struct core_data_terminal_surface_sample sample);
struct size_list data_host_fact_rows(struct data *self);
struct page_page_option data_replace_window_page(struct data *self, struct page_page_option page);
const struct host_facts *data_host_facts(struct data *self);
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
// Keep a stream's last event `current` through a refresh or a failure of the same arguments.
void data_confirm_event(struct data *self, size_t index, struct core_data_capability cap);
// A stream has no last byte, so any change to its arguments asks again, even when the request
// reads the same.
void data_subscribed(struct data *self, size_t index);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
// Send the messages of later actions to connection `id` of this resource.
void data_connected(struct data *self, size_t index, uint64_t id);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
// Whether the value on screen is an answer, perhaps to earlier arguments.
bool data_has_answer(struct data *self, size_t index);
#endif
// The value went back to its placeholder, so the arguments it answered are not `current`.
void data_forget_answer(struct data *self, size_t index);
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
struct slice_option data_replace_resolved_locale(struct data *self, struct slice tag);
#endif
struct host_facts_option data_replace_host_facts(struct data *self, struct host_facts facts);
struct slice data_enable_accounts(struct data *self);
struct slice_option data_account_seal(struct data *self);
void data_note_account_answer(struct data *self, size_t resource, const struct plan_value *value);
// The ticket of the next request.
uint64_t data_next_ticket(struct data *self);
// The login can have changed. No other resource takes an answer to an earlier request.
void data_keep_answers_apart(struct data *self);
bool data_heard(struct data *self);
struct f64_due_pair_option data_due(struct data *self);
struct size_option data_step_poll(struct data *self, size_t index, const struct plan *plan, double now_ms, double nominal, bool live, double cutoff);
void data_reschedule_poll(struct data *self, size_t index, double nominal, double done, double cutoff);
// The request that asks feed `index` again, with the arguments its answer has.
struct core_data_work_option data_feed_work(struct data *self, const struct plan *plan, size_t index);
// Send `work` for feed `index` without touching what the screen shows. `turn` cancels the ask
// this one replaces, if any, and issues the new one. No work only cancels.
bool data_ask_feed(struct data *self, size_t index, struct core_data_work_option work, double now, bool (*turn)(void *context, struct capability_record_option, struct capability_record_option *out, struct core_verdict *error), void *context, struct core_verdict *error);
struct hearing_option data_feed_hearing(struct data *self, size_t index, struct u8_list_slice_option_pair_option answer, bool same);
struct size_option data_feed_held(struct data *self);
bool data_feed_hides(struct data *self, size_t index, bool same);
void data_feed_heard(struct data *self, size_t index, struct heard heard, double now);
bool data_show_feeds(struct data *self, bool hidden, bool focused, double now);
// The request `ticket` has reached its limit. It is the host's to stop when it ends here.
struct core_data_capability_option data_time_out(struct data *self, uint64_t ticket, double now, bool running);
void data_set_follow(struct data *self, size_t index, bool armed, double now);
const struct plan_value *data_next_outcome(struct data *self, size_t index);
const struct plan_value *data_next_outcome_key(struct data *self, size_t index);
void data_book_finish_follow(struct data *self, size_t index, double now);
bool data_defer(struct data *self, size_t index, bool deferred);
// Whether a mutation runs or waits.
bool data_sending(struct data *self);
size_t data_waiting(struct data *self, size_t index);
size_t data_binding(struct data *self, size_t index);
void data_bind(struct data *self, size_t index, size_t binding);
size_t data_cell(struct data *self, size_t index, enum resource_part part);
bool data_is_current(struct data *self, size_t index);
bool data_question_current(struct data *self, size_t index, const struct core_data_question *question);
struct size_list data_book_failure_readers(struct data *self);
struct slice_option data_failure_message(struct data *self, size_t index);
const struct core_data_failure *data_cause(struct data *self, size_t resource, const struct core_data_question *question);
bool data_book_ask(struct data *self, size_t index, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior, struct plan_value_option layout, struct core_data_question_option *out, struct trap *error);
enum ticket_state data_state(struct data *self, struct core_data_capability cap);
// The target of a live capability, from its issuing record.
struct core_data_target_option data_book_target(struct data *self, struct core_data_capability cap);
bool data_is_http(struct data *self, struct core_data_target target);
// The canonical asked arguments currently held for root resource `index`, if any.
struct plan_value_list_option data_resource_asked(struct data *self, size_t index);
// The type a reply to this target settles: the resource's or the mutation's.
uint32_t data_reply_type(struct data *self, const struct plan *plan, struct core_data_target target);
// The reply to `target`, decoded against `held`, the value a resource holds.
struct plan_value_core_data_failure_result data_decode(struct data *self, const struct plan *plan, struct core_data_target target, struct u8_list body, const struct plan_value *held);
struct core_data_question data_member_answer(struct data *self, size_t family, size_t id, struct plan_value_core_data_failure_result answer, struct core_data_question_option prior);
struct size_plan_value_map_option data_indexed_changes(struct data *self, const struct plan *plan, uint32_t region, struct size_core_data_question_map questions);
const struct plan_value *data_aggregate(struct data *self, size_t family, const struct core_data_question *question);
bool data_member_call_write(struct data *self, size_t index, struct builder *out);
const struct plan_value *data_member_value(struct data *self, size_t family, size_t id);
struct core_data_failure data_body_failure(struct data *self, const struct plan *plan, struct core_data_target target, struct u8_list body);
struct issued_list data_take_calls(struct data *self);
struct issued_list data_take_calls_to(struct data *self, struct slice source);
struct issued_http_list data_take_http(struct data *self);
struct u64_list data_take_cancelled(struct data *self);
struct events data_take_events(struct data *self);
bool data_reserve_failure(struct data *self, struct core_fault *error);
struct core_data_target_u64_core_data_failure_triple_list data_pending_failures(struct data *self);
void data_settled_failures(struct data *self);
void data_spent(struct data *self, struct core_data_capability cap, struct core_data_failure_option refused, struct unit_slice_option_result outcome);
bool data_book_mutations(struct data *self, const struct plan *plan, const struct instances_context_plan_value *context, struct size_slice_pair_list *observing, struct send_list sends, struct u32_plan_value_pair_list *writes, struct size_option head, struct core_data_capability_plan_value_core_data_failure_result_pair_option landed, struct mutation_effects_option *out, struct core_fault *error);
bool data_book_prepare(struct data *self, const struct plan *plan, struct core_turn *turn, struct size_core_data_question_map questions, struct mutation_effects_option mutations, struct root_reads_option (*reads)(void *context, size_t), void *context, struct any *out, struct core_fault *error);
void data_book_install(struct data *self, struct any prepared, double now);
struct u64_u64_map data_canonical_encode(struct data *self, bool omit_cached, struct u8_list *out);
// ---- engine/core-data/src/feeds.rs -------------------------------------------------------------

// What `Prefer: wait=7` asks for (RFC 7240 4.3). The shortest limit of a host is 10 s.
#define WAIT TEXT("wait=7")
// The least that a source's own `timeout` allows a held ask.
enum : uint32_t { LIMIT_MS = 10000 };
// The reads that one server holds at a time. iOS gives an HTTP/1.1 host four connections, and the
// other two are for writes and the reads that are not held.
enum : size_t { HOLDS = 2 };
void feeds_register(struct feeds *self, size_t resource);
struct feeds_feed *feeds_row(struct feeds *self, size_t resource);
struct f64_due_pair_option feeds_due(const struct feeds *self);
// Settlement asked, answered or closed the resource. That replaces what the feed held.
void feeds_settled(struct feeds *self, size_t resource, const struct core_data_question *question, double now);
// The tag to send with the next ask of `resource`, if its `server` may hold that ask.
struct slice_option feeds_tag(const struct feeds *self, size_t resource, bool (*server)(void *context, size_t), void *context);
// The feed's own ask went out.
void feeds_asked(struct feeds *self, size_t resource, bool held, double now);
// A read that the server may be holding.
struct size_option feeds_held(const struct feeds *self);
// The held ask of `resource` was cancelled.
void feeds_let_go(struct feeds *self, size_t resource, double now);
// What a reply to the outstanding ask of `resource` is; none when it is not live. `same` is a
// status that says the condition of a held ask met the answer on screen.
struct hearing_option feeds_hearing(const struct feeds *self, size_t resource, struct u8_list_slice_option_pair_option answer, bool same);
// Whether the reply to a quiet ask stays unseen: the answer already on screen, or the first
// failure in a row.
bool feeds_hides(const struct feeds *self, size_t resource, bool same);
void feeds_heard(struct feeds *self, size_t resource, struct heard heard, double now);
// A write started or settled. Every answer still out may predate one that settled. A read that
// waits after a failure keeps waiting.
void feeds_wrote(struct feeds *self, bool settled, bool (*active)(void *context, size_t), void *context, double now);
// Stop asking while nothing is on screen, and ask at once on return. Answers whether the next
// deadline moved.
bool feeds_set_hidden(struct feeds *self, bool hidden, bool (*active)(void *context, size_t), void *context, double now);
// Ask at once for what waits longer than after a first failure when the window gets the focus.
// Answers whether the next deadline moved.
bool feeds_set_focused(struct feeds *self, bool focused, double now);
// A resource, live or not, was answered. What waits as in `set_focused` for the same `server`
// asks at once. A quiet ask that follows an answer comes every second, so it says nothing new
// about a neighbour that fails.
void feeds_answered(struct feeds *self, size_t resource, bool (*server)(void *context, size_t), void *context, double now);
// Ask at once for the rows `which` picks, and start their waits again.
bool feeds_wake(struct feeds *self, bool (*which)(void *context, const struct feeds_feed *), void *context, double now);
// ---- engine/core-data/src/host_facts.rs --------------------------------------------------------

// Maximum surface record payload accepted on the host boundary (16 MiB, matching
// `MAX_HOST_WORK_BYTES`).
enum : size_t { MAX_SURFACE_BYTES = 16777216 };
// Whether `plan` declares at least one `exactSurface(name)` resource reading `name`.
bool host_facts_plan_reads_surface(const struct plan *plan, struct slice name);
// Validate a surface JSON payload against every `exactSurface(name)` resource in `plan`. Refuses
// oversize payloads, malformed JSON, duplicate JSON object keys, and schema mismatches.
bool host_facts_validate_surface_record(const struct plan *plan, struct slice name, struct slice text);
// Only the installed binary can supply these fields across bundle updates.
bool host_facts_reads_bundle_version(const struct plan *plan);
struct delivery_facts delivery_facts_default(void);
struct host_facts host_facts_default(void);
// Whether `source` is a host-owned resource projected by `project`.
bool host_facts_is_host_resource(struct slice source);
// The first argument of a host reader, if it is a string literal.
struct slice_option host_facts_first_string(const struct plan *plan, const struct resources_row *row);
// Project one host-owned resource row against `facts`.
struct plan_value_option host_facts_project(const struct plan *plan, const struct resources_row *row, const struct host_facts *facts);
// At link time select any window field. At delivery refresh only the rows whose declared fields
// changed, without allocating the strings they project.
bool host_facts_reads_window(const struct plan *plan, const struct resources_row *row, struct page_page_page_page_pair_option change);
struct plan_value_option host_facts_project_with_page(const struct plan *plan, const struct resources_row *row, const struct host_facts *facts);
// Use the same host selection for the page fact and the share command.
#define NATIVE_SHARE (EXACT_HOST_APPKIT || EXACT_ANDROID_SHARE || EXACT_IOS)
struct plan_value_option host_facts_project_page(const struct plan *plan, const struct resources_row *row, const struct host_facts *facts);
struct plan_value_option host_facts_project_activities(const struct plan *plan, uint32_t ty, const struct host_facts *facts);
struct plan_value_option host_facts_project_surface(const struct plan *plan, uint32_t ty, struct slice_option text);
struct plan_value_option json_reader_run(const struct plan *plan, struct u32_option ty, struct slice text, struct bool_option linked, bool build);
void json_reader_ws(struct json_reader *self);
struct u8_option json_reader_peek(const struct json_reader *self);
bool json_reader_lit(struct json_reader *self, struct u8_list s);
struct bool_option json_reader_more(struct json_reader *self, uint8_t close);
struct plan_value json_reader_keep(const struct json_reader *self, struct plan_value (*f)(void *context), void *context);
struct plan_value_option json_reader_value(struct json_reader *self, struct u32_option ty, size_t json_depth, size_t type_depth);
struct plan_value_option json_reader_array(struct json_reader *self, struct u32_option ty, size_t json_depth, size_t type_depth);
struct plan_value_option json_reader_object(struct json_reader *self, struct u32_option ty, size_t json_depth, size_t type_depth);
bool json_reader_digits(struct json_reader *self);
struct f64_option json_reader_number(struct json_reader *self);
// ---- engine/core-data/src/kept.rs --------------------------------------------------------------

// Magic header for `CoreEngine` kept-answer images (`LLP 1240.002` D4).
extern const struct u8_x4 *const MAGIC;
bool kept_eligible(const struct resources_row *row);
// Whether resource `i` is a root declared-source resource eligible for `keep`.
bool kept_declared(const struct plan *plan, size_t i);
// Whether `plan` declares any `keep` declared-source resource.
bool kept_has_kept_declared(const struct plan *plan);
// Whether `fetch` interpolates a `{secret:...}` token in any header.
bool kept_fetch_row_uses_secret(const struct plan *plan, const struct fetches_row *fetch);
void kept_write_str(struct bytes_writer *w, struct slice s);
// Canonical SHA-256 identity key for a kept declared resource's request, optionally scoped to
// `account_key` (`LLP 1172.009` step 3). Secret-bearing resources strictly require a non-empty
// `account_key`; otherwise this fails closed with `None`.
struct u8_x32_option kept_request_key_scoped(const struct plan *plan, size_t i, struct plan_value_list args, struct slice_option account_key);
// The bytes `Value::encode` writes.
size_t kept_encoded_len(const struct plan_value *value);
// The kept answer can be older than the last reply if that reply exceeded the limit. Only skip
// rows when the decoder compared these two lists.
bool kept_unchanged(const struct plan_value *a, const struct plan_value *b, const struct plan_value *landing);
size_t kept_measure(struct size_kept_measured_map *sizes, size_t resource, const struct plan_value *value, const struct plan_value *landing);
// A four-field landing names exactly the positions that changed. A fifth field describes moved
// rows, whose positions cannot be compared pairwise.
struct size_list_option kept_places(const struct plan_value *landing, struct plan_value_list old, struct plan_value_list new);
// Validate a single HTTP validator header value (`ETag` / `Last-Modified`) fail-closed (`P13`):
// non-empty, `<= KEPT_VALIDATOR_BYTES`, and free of ASCII control characters
// (`CR`/`LF`/`NUL`/CTL).
struct slice_option kept_valid_validator(struct slice raw);
// Extract validated `(etag, last_modified)` headers from an HTTP response.
struct slice_option_slice_option_pair kept_extract_validators(struct slice_slice_pair_list headers);
// Construct an empty kept image scoped to `account_key`.
struct kept_image kept_image_for_account(struct slice account_key);
// Look up a kept value for resource `i` whose evaluated launch arguments match `args` under this
// image's `account_key` scope.
struct plan_value_option kept_image_match_resource(const struct kept_image *self, const struct plan *plan, size_t i, struct plan_value_list args);
// Look up the full `KeptEntry` for resource `i` whose evaluated arguments match `args`.
const struct kept_entry *kept_image_match_entry(const struct kept_image *self, const struct plan *plan, size_t i, struct plan_value_list args);
// Remove any stored entry for resource `i`. Returns `true` iff an entry was removed.
bool kept_image_remove_resource(struct kept_image *self, const struct plan *plan, size_t i);
// Update validators on an existing kept entry after a `304 Not Modified`. Returns `true` iff the
// stored validators changed (`P1`: zero dirty write on identical `304`).
bool kept_image_update_validators(struct kept_image *self, const struct plan *plan, size_t i, struct u8_x32 expected_key, struct slice_slice_pair_list headers);
// Record `next` as `KeptImage::record_with_validators` does. `sizes` has the answers of earlier
// calls, and `landing` is what the decoder left for the session.
bool kept_image_record_entry(struct kept_image *self, const struct plan *plan, size_t i, struct kept_entry next, struct size_kept_measured_map *sizes, const struct plan_value *landing);
// Encode this image in `EXKP` v3 (unscoped) or `EXKP` v4 (account-scoped) format, bounded by
// `KEPT_IMAGE_BYTES`. Entries whose encoded value exceeds `KEPT_ENTRY_BYTES` or would overflow
// `KEPT_IMAGE_BYTES` are skipped cleanly.
struct u8_list kept_image_encode(const struct kept_image *self);
// Fail-closed decode of an `EXKP` image against `plan` and `expected_account`.
// - `expected_account == None`: accepts only v1/v3 images containing zero secret-bearing entries.
// - `expected_account == Some(key)`: requires non-empty `key`, accepts only v2/v4 images whose
//   embedded `account_key` exactly equals `key`.
struct kept_image_option kept_image_decode_for_account(const struct plan *plan, struct u8_list bytes, struct slice_option expected_account);
// Returns `true` if HTTP response headers forbid keeping the representation (`no-store` or `Vary:
// *`).
bool kept_forbids_keep(struct slice_slice_pair_list headers);
// ---- engine/core-data/src/lib.rs ---------------------------------------------------------------

void core_data_push_bytes(struct u8_list *out, struct u8_list bytes);
void core_data_push_opt_bytes(struct u8_list *out, struct u8_list_option bytes);
void core_data_push_ticket(struct u64_u64_map *ticket_map, uint64_t ticket, struct u8_list *out);
struct u8_list core_data_encode_list(struct plan_value_list args);
bool retired_reserve_for(struct retired *self, uint64_t max_ticket, struct core_fault *error);
void retired_insert(struct retired *self, uint64_t ticket);
bool retired_contains(const struct retired *self, size_t ticket);
// A withdrawn mutation releases its pending slot without running either handler.
struct core_data_failure core_data_failure_retired(void);
struct core_data_failure core_data_failure_page_limit(void);
struct core_data_failure core_data_failure_new(struct slice code, struct slice message, struct slice reason);
const struct plan_value *core_data_failure_report(const struct core_data_failure *self);
struct core_data_failure core_data_failure_unspecified(void);
struct plan_value core_data_failure_option(const struct core_data_failure *cause);
struct slice_option core_data_failure_message(const struct core_data_failure *self);
uint64_t core_data_capability_ticket(const struct core_data_capability *self);
struct capability_record core_data_capability_record(const struct core_data_capability *self);
uint64_t *resource_stream(struct resource *self);
struct family *resource_family(struct resource *self);
struct family *resource_family_mut(struct resource *self);
// Asking a question equal to the last one preserves its settled state.
bool resource_ask(struct resource *self, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior, struct plan_value_option sample, struct slice_option seal, struct core_data_question_option *out, struct trap *error);
bool resource_ask_one(struct resource *self, const struct core_data_asked *held, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, bool force, struct plan_value_option sample, struct slice_option seal, struct core_data_question_option *out, struct trap *error);
bool resource_arguments(struct resource *self, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, struct plan_value_list *out, struct trap *error);
struct core_data_question resource_request(struct resource *self, const struct plan *plan, struct plan_value_list args, const struct http_request *in_flight, bool forced, struct slice_option seal);
bool resource_decode(struct resource *self, const struct plan *plan, struct u8_list body, const struct plan_value *held, struct plan_value_option *out, struct core_data_failure *error);
bool core_data_arguments(struct plan_value_list args, struct size_option pc, struct trap *error);
// Every executor must be able to carry an argument.
bool core_data_finite(const struct plan_value *value);
// Sparse tail cells follow all four-cell resource rows.
enum : size_t { PAGE_CELLS = 5 };
size_t core_data_cell(const struct plan *plan, size_t resource, enum resource_part part);
struct members_edit *list_change_get_members_edit(const struct list_change *self);
struct land *list_change_get_land(const struct list_change *self);
struct pages_change *list_change_get_pages_change(const struct list_change *self);
bool core_data_question_pending(const struct core_data_question *self);
bool core_data_question_failed(const struct core_data_question *self);
bool core_data_question_list_changed(const struct core_data_question *self);
void core_data_samples_host_facts_callback_register(struct core_data_samples_host_facts_callback **slot, size_t index, struct host_facts sample, struct plan_value_option (*project)(const struct plan *, const struct resources_row *, const struct host_facts *));
void core_data_samples_core_data_terminal_surface_sample_callback_register(struct core_data_samples_core_data_terminal_surface_sample_callback **slot, size_t index, struct core_data_terminal_surface_sample sample, struct plan_value_option (*project)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *));
void core_data_samples_core_data_viewport_sample_callback_register(struct core_data_samples_core_data_viewport_sample_callback **slot, size_t index, struct core_data_viewport_sample sample, struct plan_value_option (*project)(const struct plan *, uint32_t, const struct core_data_viewport_sample *));
struct account_state account_state_fresh(void);
bool core_data_prepared_issue(struct core_data_prepared *self, struct core_turn *turn, struct core_data_capability *out, struct core_fault *error);
bool core_data_prepared_retire(struct core_data_prepared *self, struct core_turn *turn, struct core_data_capability cap, struct core_fault *error);
struct plan_value_list_core_data_work_pair_option data_reread(struct data *self, const struct plan *plan, size_t index, struct plan_value_list args);
// The target of a live capability, from its issuing record.
struct core_data_target_option data_own_target(struct data *self, struct core_data_capability cap);
bool data_own_prepare(struct data *self, const struct plan *plan, struct core_turn *turn, struct size_core_data_question_map questions, struct mutation_changes mutations, struct root_reads_option (*reads)(void *context, size_t), void *context, struct core_data_prepared *out, struct core_fault *error);
void data_push_work(struct data *self, struct core_data_capability capability, struct core_data_work work, double _now);
void data_own_install(struct data *self, struct core_data_prepared prepared, double now);
// Deepest nesting a settled type may have: its stand-in, projection and conformance each recurse
// once per level.
enum : uint32_t { TYPE_DEPTH = 64 };
// Whether a type's nesting and its stand-in's expanded size are within the bounds, computed
// without recursion and once per type.
bool core_data_stand_in_fits(const struct plan *plan, uint32_t ty);
bool core_data_stand_in_fits_cached(const struct plan *plan, uint32_t ty, struct u32_u64_pair_option_list *measured, struct u32_bool_pair_list *stack);
// Whether a source of `source` answers a resource of `ty`. The compiler lets only a declared
// stream read `T` as `T?` (LLP 1016.000 D7).
bool core_data_answers(const struct plan *plan, uint32_t source, uint32_t ty);
bool core_data_same_type(const struct plan *plan, uint32_t a, uint32_t b);
struct plan_value_option core_data_zero(const struct plan *plan, uint32_t ty);
// ---- engine/core-data/src/link.rs --------------------------------------------------------------

extern bool (*const LINK_SOURCES)(const struct plan *, bool (*)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct fetch_link_option, struct size_list, struct size_list, struct viewport_reader_core_data_viewport_sample_pair_option, struct plan_value_option (*)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *), struct plan_value_option (*)(const struct plan *, const struct resources_row *, const struct host_facts *), struct book **out, struct slice *error);
extern bool (*const LINK_READS)(const struct plan *, bool (*)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct fetch_link_option, struct size_list, struct size_list, struct viewport_reader_core_data_viewport_sample_pair_option, struct plan_value_option (*)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *), struct plan_value_option (*)(const struct plan *, const struct resources_row *, const struct host_facts *), struct book **out, struct slice *error);
// The book of a host that opens any plan. A second one for plans without failure handlers would
// save 32 bytes a mutation and link the whole book again.
extern bool (*const LINK_DYNAMIC)(const struct plan *, bool (*)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct fetch_link_option, struct size_list, struct size_list, struct viewport_reader_core_data_viewport_sample_pair_option, struct plan_value_option (*)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *), struct plan_value_option (*)(const struct plan *, const struct resources_row *, const struct host_facts *), struct book **out, struct slice *error);
bool link_selected_link(bool p, size_t f, size_t owners, bool sends, bool calls, enum link_members members, const struct plan *arg6, bool (*arg7)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct fetch_link_option arg8, struct size_list arg9, struct size_list arg10, struct viewport_reader_core_data_viewport_sample_pair_option arg11, struct plan_value_option (*arg12)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *), struct plan_value_option (*arg13)(const struct plan *, const struct resources_row *, const struct host_facts *), struct book **out, struct slice *error);
bool link_lower(const struct plan *plan, bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct fetch_link_option fetch, struct size_list failure_readers, struct size_list dependent_joins, struct viewport_reader_core_data_viewport_sample_pair_option viewport, struct plan_value_option (*terminal_surface)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *), struct plan_value_option (*host_facts)(const struct plan *, const struct resources_row *, const struct host_facts *), struct book **out, struct slice *error);
// ---- engine/core-data/src/members.rs -----------------------------------------------------------

bool member_key_from_value(struct plan_value keyed, size_t pc, struct member_key *out, struct trap *error);
size_t members_positions_first(const struct members_positions *self);
void members_positions_push(struct members_positions *self, size_t pos);
struct size_list members_positions_as_slice(const struct members_positions *self);
struct core_data_question list_change_reply(struct land *land);
const struct core_data_failure *list_change_cause(const struct list_change *self, struct members_live *live);
const struct plan_value *list_change_aggregate(const struct list_change *self, struct members_live *live);
void members_install(struct members_live *live, struct any payload);
void members_apply_question(struct member *member, size_t id, struct core_data_question question, size_t context, struct size_core_data_work_map *calls, struct core_data_capability_list *cancel);
struct members_live members_live_clone_draft(struct members_live *self);
const struct member *members_live_member(struct members_live *self, size_t id);
struct member *members_live_member_mut(struct members_live *self, size_t id);
const struct plan_value *members_live_value(struct members_live *self, size_t id);
const struct plan_value *members_live_aggregate(struct members_live *self);
bool members_live_failed(struct members_live *self);
bool members_live_current(struct members_live *self);
void members_live_canonical_encode(struct members_live *self, bool omit_cached, struct u64_u64_map *ticket_map, struct u8_list *out);
void members_live_install_reply(struct members_live *self, struct land land);
struct members_writes members_writes_default(void);
void members_writes_install(struct members_writes *self, size_t index, struct members_live *live, struct any payload);
// A small list or a lone answer uses the VM aggregate. Between answers the blocks let the log
// reuse unchanged positions without building it.
bool members_writes_call_write(struct members_writes *self, size_t index, struct members_live *live, struct builder *out);
struct size_set *family_join_reads(struct family *self, struct core_eval_scope *scope);
bool family_ask(struct family *self, struct resource *resource, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, bool force, struct land *prior, struct slice_option seal, struct core_data_question_option *out, struct trap *error);
bool members_edit_prepare(struct data *data, const struct plan *plan, struct size_any_pair_list changes, struct core_turn *turn, struct core_data_prepared *prepared, struct size_size_map repeats, struct root_reads_option (*reads)(void *context, size_t), void *context, struct core_fault *error);
// A direct family subject keyed by its index preserves every key on delivery.
struct size_option members_indexed_family(const struct plan *plan, uint32_t region);
void land_invalidate(struct land *self, struct members_live *live, struct slice_list *blocks);
struct size_plan_value_map land_positions(struct land *self, struct members_live *live);
const struct core_data_failure *land_cause(struct land *self, struct members_live *live);
struct land land_new(struct members_live *live);
void land_add(struct land *self, struct members_live *live, size_t id, struct plan_value_core_data_failure_result answer, size_t context);
const struct plan_value *land_aggregate(struct land *self, struct members_live *live);
bool parameters_param(const struct parameters *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
bool parameters_slot(struct parameters *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool parameters_derive(struct parameters *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool parameters_resource(struct parameters *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
bool parameters_mutation(struct parameters *self, size_t id, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool parameters_resource_failure(struct parameters *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
bool parameters_mutation_failure(struct parameters *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
struct core_eval_step_list_option parameters_executable(const struct parameters *self, uint32_t id);
struct u16_option parameters_cut(const struct parameters *self, struct u32_option region);
struct f64_option parameters_clock(struct parameters *self);
struct core_route_routes *parameters_routes(const struct parameters *self);
// ---- engine/core-data/src/members/shared.rs ----------------------------------------------------

// The value answers `args`. A `with` value can name an account, so all of them count.
bool core_data_asked_answers(const struct core_data_asked *self, struct plan_value_list args, uint64_t since);
void core_data_asked_take(struct core_data_asked *self, uint64_t by);
// Give a changed question the answer that another resource held before this turn. `value` reads a
// resource of one request, unless its last request failed.
void resource_rows_take_answers(const struct resource_rows *self, const struct plan *plan, size_t index, struct core_data_question *question, struct plan_value_option (*value)(void *context, size_t), void *context);
// ---- engine/core-data/src/members/sweeps.rs ----------------------------------------------------

struct size_sweeps_row_pair_option data_producer(struct data *self, const struct plan *plan, size_t cell, struct root_reads_option (*roots)(void *context, size_t), void *context);
void sweeps_order(struct data *data, const struct plan *plan, struct size_members_edit_box_pair_list *edits, struct root_reads_option (*roots)(void *context, size_t), void *context);
// ---- engine/core-data/src/mutations.rs ---------------------------------------------------------

// Validation follows execution of the whole body, before any request or write lands.
bool send_check_arguments(const struct send *self, struct trap *error);
bool due_is_mutation(struct due self);
struct u32_option due_action(struct due self, const struct plan *plan);
// Whether a send can change what a server answers. A call to a module or the device cannot.
bool mutations_reaches_server(struct core_data_target_option target);
// Only the host-send root includes the call encoder in a product.
struct core_data_work mutations_host_call(struct slice target, struct slice source, struct plan_value_list args);
struct completions completions_default(void);
void mutation_detach(struct mutation *self);
bool mutation_observed(const struct mutation *self);
bool mutation_pending(const struct mutation *self);
bool mutation_needs_observer(const struct mutation *self);
struct core_data_capability_option mutation_withdraw(struct mutation *self);
void mutation_compact_idle(struct mutation *self);
const struct mutations_completion *mutation_front(const struct mutation *self);
const struct plan_value *mutation_next_outcome(const struct mutation *self);
const struct plan_value *mutation_next_outcome_key(const struct mutation *self);
struct u64_option mutation_take_sequence(struct mutation *self, struct core_data_capability cap);
bool mutation_conclude(struct mutation *self, const struct plan *plan, size_t index, uint64_t seq, struct plan_value_ref_core_data_failure_result answer);
void mutation_canonical_encode(const struct mutation *self, struct u64_u64_map *ticket_map, struct u8_list *out);
struct size_bool_core_data_failure_option_triple_list mutation_changes_flags(const struct mutation_changes *self);
// The outstanding keys of each staged mutation that `plan` gives keys.
struct size_plan_value_pair_list mutation_changes_keys(const struct mutation_changes *self, const struct plan *plan, size_t (*declaration)(void *context, size_t), void *context);
// Each unsettled send is a writer of its declared refresh targets. A failure or a cancellation
// reconciles only targets whose last writer has gone.
bool mutation_changes_adjust_refreshes(struct mutation_changes *self, struct data *data, const struct plan *plan, size_t index, ptrdiff_t delta, struct bool_option ended, struct core_fault *error);
size_t data_declaration(struct data *self, size_t index);
struct size_u32_option_pair_option data_extra(struct data *self, size_t index);
bool data_instance(struct data *self, const struct plan *plan, size_t id, struct slice address, size_t *out, struct core_fault *error);
struct mutation *data_staged(struct data *self, struct size_mutation_map *rows, size_t index);
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
// A message names the connection that is open when the action sends it. If that one ends while
// the message waits in a queue, the message must not reach the next one.
struct http_request data_address(struct data *self, struct http_request request);
#endif
size_t data_refresh_count(struct data *self, size_t resource);
void data_own_finish_follow(struct data *self, size_t index, double now);
void data_install_row(struct data *self, size_t index, struct mutation row, double now);
bool data_own_mutations(struct data *self, const struct plan *plan, struct send_list sends, struct size_list assigned, struct u32_plan_value_pair_list *writes, struct size_option head, struct core_data_capability_plan_value_core_data_failure_result_pair_option landed, struct mutation_changes *out, struct core_fault *error);
bool data_prepare_mutations(struct data *self, const struct plan *plan, struct core_turn *turn, struct mutation_changes changes, struct core_data_prepared *prepared, struct core_fault *error);
// A send starts: it is released, or, when its request cannot be assembled, it is a writer that
// ends failed in this turn, as a failed reply would end it.
bool mutation_changes_start(struct mutation_changes *self, struct data *data, const struct plan *plan, size_t index, struct mutation *candidate, struct mutations_pending pending, struct core_fault *error);
// ---- engine/core-data/src/mutations/due.rs -----------------------------------------------------

struct due_deadlines due_deadlines_new(size_t rows);
bool due_deadlines_grow(struct due_deadlines *self, size_t index);
struct u64_due_pair_option due_deadlines_first(const struct due_deadlines *self);
void due_deadlines_set(struct due_deadlines *self, size_t index, struct u64_due_pair_option key);
// ---- engine/core-data/src/pages.rs -------------------------------------------------------------

size_t pages_cell(size_t slots, size_t resources, size_t ordinal, enum resource_part part);
struct core_data_pages_pages *resource_pages(struct resource *self);
bool pages_state_pending(const struct pages_state *self, bool head);
const struct plan_value *pages_state_continuation(const struct pages_state *self);
void pages_state_fail(struct pages_state *self, size_t index, struct core_data_failure cause);
const struct core_data_failure *pages_change_cause(struct pages_change *self);
struct core_data_question pages_change_question(struct pages_change self);
struct pages_change *core_data_question_page_change(const struct core_data_question *self);
// Tail graph cells follow ResourcePart order.
struct plan_value_x5_option core_data_question_page_flags(const struct core_data_question *self);
bool core_data_pages_pages_new(const struct plan *plan, const struct resource_pages_row *row, bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error), size_t ordinal, struct size_projection_view_map views, struct core_data_pages_pages *out, struct slice *error);
struct u64_size_pair core_data_pages_pages_remaining(struct core_data_pages_pages *self);
bool core_data_pages_pages_current(struct core_data_pages_pages *self);
size_t core_data_pages_pages_count(struct core_data_pages_pages *self, struct delta *delta);
struct pages_change core_data_pages_pages_stage(struct core_data_pages_pages *self, struct pages_state state, struct delta delta, bool answered);
bool core_data_pages_pages_ask(struct core_data_pages_pages *self, struct resource *resource, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior, struct slice_option seal, struct core_data_question_option *out, struct trap *error);
bool core_data_pages_pages_answer(struct core_data_pages_pages *self, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, struct plan_value_core_data_failure_result answer, struct core_data_question *out, struct trap *error);
const struct plan_value *core_data_pages_pages_aggregate(struct core_data_pages_pages *self, const struct core_data_question *question);
void core_data_pages_pages_canonical_encode(struct core_data_pages_pages *self, bool omit_cached, struct u8_list *out);
bool pages_prepare(size_t index, struct resource *resource, struct any update, struct core_data_prepared *prepared, struct core_data_question_bool_pair_option *out, struct core_fault *error);
void pages_install(struct resource *resource, struct any update);
// ---- engine/core-data/src/pages/projection.rs --------------------------------------------------

struct plan_value_list_option projection_chunk(const struct plan_value *page, size_t field);
const struct plan_value *projection_view_committed(struct projection_view *self, struct plan_value_list chunks);
// Page count comes first, then cumulative list lengths in record field order.
size_t projection_length_index(struct size_option field);
size_t costs_length(struct costs *self, size_t field);
// The private page cell shares its counts with the draft. Only a full resource read needs the
// page records themselves.
struct plan_value_option core_data_question_page_lengths(const struct core_data_question *self);
struct size_size_projection_view_map_map projection_group_views(const struct plan *p);
struct projection_cache projection_cache_new(struct size_projection_view_map views);
struct bounds_size projection_cache_prefix_size(struct projection_cache *self, size_t previous);
bool projection_cache_project(struct projection_cache *self, const struct plan_value *page, size_t previous, struct bounds_size size, struct costs *out, struct trap *error);
void projection_cache_invalidate(struct projection_cache *self, bool reset);
void projection_cache_commit_reads(struct projection_cache *self, struct size_plan_value_map reads);
void projection_cache_install(struct projection_cache *self, struct costs costs);
struct size_option projection_resource_at(size_t local_slots, size_t cell);
// Read the settled flattened derive without building a second list of whole pages.
const struct plan_value *projection_committed(struct book *book, size_t resource, size_t derive);
struct plan_value_option projection_read(struct resource_list rows, size_t local_slots, size_t cell, size_t derive, struct size_core_data_question_map_option questions);
struct size_option key_charges_get(struct key_charges *self, uint32_t region);
void key_charges_record(struct key_charges *self, uint32_t region, size_t bytes);
struct projection_landing_option projection_landing(struct book *book, const struct plan *p, uint32_t region, struct size_core_data_question_map questions, struct size_option kept);
// ---- engine/core-data/src/polls.rs -------------------------------------------------------------

struct slice_option polls_section(struct slice json, struct slice key);
double polls_beat_after(double nominal, double period, double cutoff);
struct polls_entry_option polls_from_module(const struct plan *plan, size_t resource, uint32_t ty, struct slice sub);
struct f64_due_pair_option polls_samples_due(const struct polls_samples *self);
struct size_option polls_samples_step(struct polls_samples *self, size_t index, const struct plan *plan, double now_ms, double nominal, bool live, double cutoff);
void polls_samples_reschedule_live(struct polls_samples *self, size_t index, double nominal, double done, double cutoff);
// ---- engine/core-data/src/terminal_surface.rs --------------------------------------------------

struct core_data_terminal_surface_sample core_data_terminal_surface_sample_default(void);
struct plan_value_option terminal_surface_project(const struct plan *plan, uint32_t ty, const struct core_data_terminal_surface_sample *sample);
// ---- engine/core-data/src/timeouts.rs ----------------------------------------------------------

// Count the limit of `work` from `now`, if its source has one.
void timeouts_limits_start(struct timeouts_limits *self, uint64_t ticket, const struct core_data_work *work, double now, struct u64_core_data_capability_core_data_target_pair_map live);
struct f64_due_pair_option timeouts_limits_due(const struct timeouts_limits *self, bool (*live)(void *context, uint64_t), void *context);
// Whether the request ends now. A deadline a running clock met late moves instead.
bool timeouts_limits_ends(struct timeouts_limits *self, uint64_t ticket, double now, bool running);
// ---- engine/core-data/src/viewport.rs ----------------------------------------------------------

struct core_data_viewport_sample core_data_viewport_sample_default(void);
struct core_data_viewport_sample core_data_viewport_sample_with_host_body(struct core_data_viewport_sample self, bool ios, float points);
struct core_data_viewport_sample_option core_data_viewport_sample_resize(struct core_data_viewport_sample *self, struct core_data_viewport_sample next, float host);
struct core_data_viewport_sample core_data_viewport_sample_from_points(struct f32_x2 points);
struct core_data_viewport_sample core_data_viewport_sample_from_env(const struct env_layout_env *env);
struct plan_value_option viewport_collect_record(size_t n, struct fields_range fields, struct plan_value_option (*build)(void *context, uint32_t), void *context);
// Read and validate a record in declaration order. `N` bounds stack scratch.
struct plan_value_option viewport_project_record(size_t n, const struct plan *plan, uint32_t ty, struct plan_value_option (*read)(void *context, struct slice, uint32_t), void *context);
struct plan_value_option viewport_project(const struct plan *plan, uint32_t ty, const struct core_data_viewport_sample *sample);
// Split queries share the viewport transaction, including its first evaluation and rollback.
struct plan_value_option viewport_project_splits(const struct plan *plan, uint32_t ty, const struct core_data_viewport_sample *sample);
#endif
