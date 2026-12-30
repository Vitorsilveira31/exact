// Hostless engine. One session owns its issuing authority, writer and scene.
#ifndef COMPILER_CORE_H
#define COMPILER_CORE_H
#include "../route/route.h"
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"
#include "../scene/scene.h"

struct bindings_row_properties_field_option_slice_result_pair_option_list {
    struct bindings_row_properties_field_option_slice_result_pair_option *at;
    uint32_t count, room;
};

// Scratch facts for one pass over an immutable plan. Flat binding tables can repeat hot rows even
// when their full dictionary would be too large.
struct binding_cache_properties_field_option_slice_result {
    struct bindings_row_properties_field_option_slice_result_pair_option_list value;
};

enum key_bytes_kind : uint8_t {
    KEY_BYTES_INLINE,
    KEY_BYTES_HEAP,
};
struct key_bytes {
    enum key_bytes_kind kind;
    union {
        struct {
            uint8_t bytes;
            struct u8_x22 length;
        } inline_;
        struct u8_list heap;
    };
};

struct codec_entry {
    struct key_bytes key;
    size_t value;
};

struct codec_entry_list {
    struct codec_entry *at;
    uint32_t count, room;
};

enum bucket_kind : uint8_t {
    BUCKET_ONE,
    BUCKET_MANY,
};
struct bucket {
    enum bucket_kind kind;
    union {
        struct codec_entry one;
        struct codec_entry_list many;
    };
};

struct codec_work {
    char unused;
};

struct directory_directory_bucket {
    struct directory_node *value;
};

// A bounded-depth hash directory grows one collision bucket at a time.
struct keyed_index {
    uint64_t seed;
    struct codec_work work;
    struct directory_directory_bucket buckets;
};

enum wire_kind : uint8_t {
    WIRE_KIND_BOOL = 1,
    WIRE_KIND_U32,
    WIRE_KIND_I64,
    WIRE_KIND_BYTES,
    WIRE_KIND_UTF8,
    WIRE_KIND_NULL,
};

struct field_desc {
    uint16_t id;
    enum wire_kind wire_kind;
    uint16_t offset;
    uint32_t max_len;
};

struct field_desc_list {
    struct field_desc *at;
    uint32_t count, room;
};

struct type_desc {
    uint16_t tag;
    uint16_t version;
    struct field_desc_list fields;
};

struct demand_cell_id {
    size_t value;
};

enum demand_value_kind : uint8_t {
    DEMAND_VALUE_INT,
    DEMAND_VALUE_BOOL,
};
struct demand_value {
    enum demand_value_kind kind;
    union {
        int64_t int_;
        bool bool_;
    };
};

enum demand_expr_kind : uint8_t {
    DEMAND_EXPR_READ,
    DEMAND_EXPR_ADD,
    DEMAND_EXPR_DIVIDE,
    DEMAND_EXPR_EQUAL,
    DEMAND_EXPR_IF,
    DEMAND_EXPR_AND,
    DEMAND_EXPR_OR,
    DEMAND_EXPR_INDEX,
};
struct demand_expr {
    enum demand_expr_kind kind;
    union {
        struct demand_cell_id read;
        struct {
            struct demand_cell_id first;
            struct demand_cell_id second;
        } add;
        struct {
            struct demand_cell_id first;
            struct demand_cell_id second;
        } divide;
        struct {
            struct demand_cell_id first;
            struct demand_cell_id second;
        } equal;
        struct {
            struct demand_cell_id guard;
            struct demand_cell_id yes;
            struct demand_cell_id no;
        } if_;
        struct {
            struct demand_cell_id first;
            struct demand_cell_id second;
        } and;
        struct {
            struct demand_cell_id first;
            struct demand_cell_id second;
        } or;
        // The index selects a cell from a contiguous plan-declared range.
        struct {
            struct demand_cell_id index;
            struct demand_cell_id first;
            size_t len;
        } index;
    };
};

enum root_kind : uint8_t {
    ROOT_KIND_ACTION,
    ROOT_KIND_SETTLEMENT,
    ROOT_KIND_MOUNTED_BINDING,
    ROOT_KIND_INTO_VIEW,
    ROOT_KIND_LAYOUT_CONSTRAINT,
};

enum turn_phase : uint8_t {
    TURN_PHASE_ACTION_SNAPSHOT,
    TURN_PHASE_INTO_VIEW,
    TURN_PHASE_FINAL_SETTLE,
};

struct journal_revision {
    uint64_t value;
};

struct core_demand_sample {
    struct demand_value value;
    struct journal_revision changed_at;
};

struct demand_read {
    struct demand_cell_id id;
    struct core_demand_sample sample;
};

struct demand_read_option {
    bool some;
    struct demand_read value;
};

struct demand_read_option_x2 {
    struct demand_read_option at[2];
};

struct memo {
    struct core_demand_sample sample;
    struct demand_read_option_x2 reads;
};

struct demand_value_option {
    bool some;
    struct demand_value value;
};

struct memo_option {
    bool some;
    struct memo value;
};

struct port {
    size_t value;
};

struct port_option {
    bool some;
    struct port value;
};

struct edges_edge {
    struct demand_cell_id input;
    struct port_option prev;
    struct port_option next;
};

struct edges_edge_option {
    bool some;
    struct edges_edge value;
};

struct edges_edge_option_x2 {
    struct edges_edge_option at[2];
};

struct edges_links {
    struct port_option head;
    struct edges_edge_option_x2 inputs;
    size_t proven;
};

struct cell_state {
    struct demand_value_option source;
    struct memo_option committed;
    struct u32_x5 roots;
    struct edges_links links;
};

struct demand_change {
    struct demand_cell_id cell;
    enum root_kind kind;
    uint32_t count;
    struct core_demand_sample sample;
};

struct demand_expr_option {
    bool some;
    struct demand_expr value;
};

struct slot_id {
    uint32_t slot;
    uint32_t generation;
};

struct slot_id_option {
    bool some;
    struct slot_id value;
};

struct dedup_stamp {
    uint64_t value;
};

struct dedup_stamp_u64_pair {
    struct dedup_stamp first;
    uint64_t second;
};

struct touch_stamp {
    struct dedup_stamp turn;
    size_t watermark;
};

struct dedup_stamp_size_pair {
    struct dedup_stamp first;
    size_t second;
};

struct dedup_stamp_size_pair_option {
    bool some;
    struct dedup_stamp_size_pair value;
};

struct journal_revision_bool_pair {
    struct journal_revision first;
    bool second;
};

struct journal_revision_bool_pair_option {
    bool some;
    struct journal_revision_bool_pair value;
};

struct demand_cell {
    struct demand_expr_option expr;
    struct slot_id_option output;
    struct cell_state state;
    struct dedup_stamp_u64_pair visiting;
    struct touch_stamp journal_mark;
    struct dedup_stamp source_mark;
    struct dedup_stamp mount_mark;
    struct dedup_stamp_size_pair_option candidate;
    struct journal_revision frontier;
    struct journal_revision_bool_pair_option live;
};

struct demand_cell_list {
    struct demand_cell *at;
    uint32_t count, room;
};

struct demand_change_list {
    struct demand_change *at;
    uint32_t count, room;
};

struct demand_graph {
    struct demand_cell_list cells;
    struct demand_change_list changes;
};

struct demand_cell_id_option {
    bool some;
    struct demand_cell_id value;
};

struct demand_cell_id_option_x2 {
    struct demand_cell_id_option at[2];
};

struct demand_candidate {
    struct demand_cell_id id;
    struct journal_revision verified;
    struct memo_option memo;
    struct demand_cell_id_option_x2 trace;
    bool active;
    struct u32_x2 scoped;
};

struct demand_cell_id_demand_value_pair_list {
    struct demand_cell_id_demand_value_pair *at;
    uint32_t count, room;
};

struct write_overlay {
    struct demand_cell_id_demand_value_pair_list value;
};

struct demand_candidate_list {
    struct demand_candidate *at;
    uint32_t count, room;
};

struct demand_cell_id_root_kind_pair_list {
    struct demand_cell_id_root_kind_pair *at;
    uint32_t count, room;
};

struct demand_cell_id_list {
    struct demand_cell_id *at;
    uint32_t count, room;
};

struct demand_turn {
    enum turn_phase phase;
    struct journal_revision revision;
    uint64_t traversal;
    struct dedup_stamp stamp;
    struct write_overlay overlay;
    struct demand_candidate_list candidates;
    struct demand_cell_id_root_kind_pair_list scoped;
    struct demand_cell_id_list new_roots;
    struct demand_cell_id_list released;
    struct demand_cell_id_list sources;
    struct demand_cell_id_list frontier;
    struct demand_change_list changes;
};

struct bindings_source_plan_value {
    struct demand_cell_id_option cell;
    struct plan_value value;
};

struct directory_directory_unit {
    struct directory_node *value;
};

// The bindings that read one source. A copy shares every path it does not write, so a turn stages
// a changed set before commit and installation only moves it.
struct bindings_readers {
    struct directory_directory_unit value;
};

struct size_bindings_readers_map {
    struct size_bindings_readers_map_entry *at;
    uint32_t count, room;
};

// A turn's changed sources and its subscription edits. Each edit writes one path of a shared copy
// of the source's readers, so a binding that starts or stops reading a source costs one path
// however many other bindings read it.
struct bindings_candidate_plan_value {
    struct size_plan_value_map changes;
    struct size_size_set_map dependencies;
    // For each source whose readers change, the set to install.
    struct size_bindings_readers_map readers;
};

// Static dependencies of a set of compiled bodies, in declaration order.
struct dependency_order {
    struct size_list_list successors;
    struct size_list needed;
};

struct directory_directory_forest_window_shared {
    struct directory_node *value;
};

struct directory_directory_size_set_shared {
    struct directory_node *value;
};

struct directory_directory_size {
    struct directory_node *value;
};

struct directory_directory_properties_field_plan_value_option_pair_list {
    struct directory_node *value;
};

struct directory_directory_slot_id {
    struct directory_node *value;
};

struct directory_directory_window_window {
    struct directory_node *value;
};

struct directory_directory_counted_order_tree {
    struct directory_node *value;
};

struct directory_directory_collection_group {
    struct directory_node *value;
};

struct directory_directory_child_order {
    struct directory_node *value;
};

struct directory_directory_extended {
    struct directory_node *value;
};

struct directory_directory_demand_cell_id_list {
    struct directory_node *value;
};

struct directory_directory_keyed_row {
    struct directory_node *value;
};

struct directory_directory_u32 {
    struct directory_node *value;
};

struct directory_directory_u64 {
    struct directory_node *value;
};

struct directory_directory_name_bucket {
    struct directory_node *value;
};

struct directory_directory_slot_id_slice_option_bool_triple {
    struct directory_node *value;
};

struct directory_directory_u32_range {
    struct directory_node *value;
};

enum scope_id_kind : uint8_t {
    SCOPE_ID_UI_GENERATION,
    SCOPE_ID_DURABLE,
};
struct scope_id {
    enum scope_id_kind kind;
    union {
        uint64_t ui_generation;
        struct {
            uint64_t session_lineage;
            uint64_t op_id;
        } durable;
    };
};

enum door_owner_kind : uint8_t {
    DOOR_OWNER_KIND_UI,
    DOOR_OWNER_KIND_DURABLE,
};

enum capability_class : uint8_t {
    CAPABILITY_CLASS_TIMER,
    CAPABILITY_CLASS_RESOURCE,
    CAPABILITY_CLASS_SUBSCRIPTION,
};

struct capability_record {
    uint64_t session_id;
    uint32_t ticket_slot;
    uint32_t ticket_gen;
    enum door_owner_kind owner_kind;
    struct scope_id scope_id;
    enum capability_class class;
    struct u64_option expected_seq;
};

struct door_completion {
    enum capability_class class;
    struct u64_option seq;
};

enum door_session_lifecycle : uint8_t {
    DOOR_SESSION_LIFECYCLE_ACTIVE,
    DOOR_SESSION_LIFECYCLE_SUSPENDED,
};

enum door_verdict : uint8_t {
    DOOR_VERDICT_BUSY,
    DOOR_VERDICT_SUSPENDED,
    DOOR_VERDICT_INVALID_IDENTITY,
    DOOR_VERDICT_WRONG_CLASS,
    DOOR_VERDICT_WRONG_SEQUENCE,
};

// A binding retains its issuing status cell across ticket recycling.
struct completion_status {
    struct refusal_cause_option *value;
};

struct capability_record_option {
    bool some;
    struct capability_record value;
};

struct completion_status_option {
    bool some;
    struct completion_status value;
};

struct door_ticket {
    uint32_t generation;
    struct capability_record_option live;
    struct u32_option free_next;
    struct completion_status_option status;
};

struct door_ticket_option {
    bool some;
    struct door_ticket value;
};

struct ticket_preimage {
    uint32_t slot;
    struct door_ticket_option old;
    struct u32_option free;
    uint32_t next;
    uint32_t timers;
};

struct door_ticket_x64_box_list {
    struct door_ticket_x64 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_door_ticket {
    struct door_ticket_x64_box_list pages;
};

struct completion_door {
    uint64_t session_id;
    uint64_t ui_generation;
    enum door_session_lifecycle lifecycle;
    struct u64_list retired_ops;
    struct core_slot_pages_door_ticket tickets;
    uint32_t next;
    struct u32_option free;
    uint32_t live_timers;
    bool writer;
};

// A session shares the pool, while each promoted order owns its arena. Reserving the first arena
// during an edit can fail like any later page.
struct order_pool {
    char unused;
};

struct style_site {
    struct style_ir *value;
};

struct style_site_option {
    bool some;
    struct style_site value;
};

struct keyed_collections {
    uint64_t session;
    struct directory_directory_slot_id window_owners;
    struct directory_directory_window_window windows;
    struct order_pool orders;
    struct directory_directory_counted_order_tree parents;
    struct directory_directory_collection_group items;
    // The style program every row of a declared tree starts from, compiled once.
    struct style_site_option row_site;
};

struct scene_delta_text {
    struct slice value;
};

// A font size inside the range.
struct ranged {
    // The size in sixty-fourths of a point, to the nearest.
    int32_t units;
    // The size's binary32 bits where the sixty-fourths are not the size, and zero where they
    // are.
    uint32_t precise;
};

// The session's body font in binary32 points (LLP 1069.000 D3): a root's size, the base of its
// relative sizes and lengths, and what its descendants inherit. The host reports it.
struct body_font {
    struct ranged size;
#if EXACT_MATERIAL_TYPE
    struct u32_x11_option material;
#endif
};

// A computed style as its rows hold it: an entry of the seam's pool, which a refused allocation
// leaves as it was.
struct layout_seam_shared {
    struct stored_style *value;
};

struct layout_seam_shared_option {
    bool some;
    struct layout_seam_shared value;
};

struct heads {
    uint32_t next;
    uint32_t issued;
    uint32_t released_mounts;
    struct u32_option free;
    // Acknowledged batches, most recent first and low slot first in each.
    struct u32_option ready;
    // Last removal epoch in the unpublished suffix.
    struct u64_option pending;
};

struct meta {
    uint32_t generation;
    uint32_t mount;
    uint32_t number;
    uint32_t released_mount;
    uint32_t membership;
};

struct properties_properties {
    struct core_styles_retained *value;
};

struct scene_delta_text_properties_properties_pair {
    struct scene_delta_text first;
    struct properties_properties second;
};

struct u32_scene_delta_text_properties_properties_pair_pair {
    uint32_t first;
    struct scene_delta_text_properties_properties_pair second;
};

struct u32_scene_delta_text_properties_properties_pair_pair_option {
    bool some;
    struct u32_scene_delta_text_properties_properties_pair_pair value;
};

enum journal_undo_kind : uint8_t {
    JOURNAL_UNDO_TICKET,
    JOURNAL_UNDO_KEYED,
    JOURNAL_UNDO_BINDING,
    JOURNAL_UNDO_DEMAND,
    JOURNAL_UNDO_LAYOUT,
    JOURNAL_UNDO_LAYOUT_TEXT,
    JOURNAL_UNDO_LAYOUT_PAGE,
    JOURNAL_UNDO_BODY,
    JOURNAL_UNDO_NAMED,
    JOURNAL_UNDO_DIAL,
    JOURNAL_UNDO_INSETS,
    JOURNAL_UNDO_LAYOUT_ENV,
    JOURNAL_UNDO_FONT_VIEWPORT,
    JOURNAL_UNDO_MODES,
    JOURNAL_UNDO_INSET_READER,
    JOURNAL_UNDO_STYLE,
    JOURNAL_UNDO_HEADS,
    JOURNAL_UNDO_META_PAGE,
    JOURNAL_UNDO_META,
    JOURNAL_UNDO_NODE_PAGE,
    JOURNAL_UNDO_NODE,
};
struct journal_undo {
    enum journal_undo_kind kind;
    union {
        struct ticket_preimage ticket;
        struct {
            struct keyed_collections first;
            struct touch_stamp second;
        } keyed;
        // A node's entry in the index of text bindings, which a removal took out.
        struct {
            uint64_t first;
            struct demand_cell_id_list second;
        } binding;
        struct {
            struct demand_cell_id first;
            struct touch_stamp second;
        } demand;
        struct {
            uint32_t first;
            struct touch_stamp second;
        } layout;
        struct {
            struct slot_id first;
            struct touch_stamp second;
            struct scene_delta_text third;
        } layout_text;
        uint32_t layout_page;
        struct body_font body;
        uint32_t named;
        struct {
            uint32_t first;
            bool second;
            uint8_t third;
        } dial;
        struct i32_x4 insets;
        struct env_layout_env *layout_env;
        struct f32_x2 font_viewport;
        struct modes *modes;
        struct {
            struct slot_id first;
            uint8_t second;
            uint8_t third;
        } inset_reader;
        // The place among the layout seam's kept styles a new style took, and the style
        // it replaced there.
        struct {
            uint8_t id;
            struct layout_seam_shared_option value;
        } style;
        struct {
            struct heads first;
            struct touch_stamp second;
        } heads;
        uint32_t meta_page;
        struct {
            uint32_t first;
            struct meta second;
            struct touch_stamp third;
        } meta;
        uint32_t node_page;
        struct {
            uint32_t first;
            struct u32_scene_delta_text_properties_properties_pair_pair_option second;
            struct touch_stamp third;
        } node;
    };
};

struct journal_undo_list {
    struct journal_undo *at;
    uint32_t count, room;
};

struct cell_state_list {
    struct cell_state *at;
    uint32_t count, room;
};

struct slot_id_bool_pair_list {
    struct slot_id_bool_pair *at;
    uint32_t count, room;
};

// Growing the journal moves only page handles. Keep four preimages for a recurring small edit and
// allocate sixteen at a time for a larger turn.
//
// A one-element array lets the journal allocate the directory fallibly and store only its
// pointer. Every page but the last is full, so the length needs no word of its own.
struct journal_paged_u32_layout_row_pair {
    struct u32_layout_row_pair_list_list_x1 *pages;
};

struct touch_stamp_x64_box_list {
    struct touch_stamp_x64 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_touch_stamp {
    struct touch_stamp_x64_box_list pages;
};

struct txn_journal {
    struct journal_undo_list records;
    struct cell_state_list cells;
    // Each layout row a turn first touches, and whether it stood before the turn. The rows
    // that stood are kept apart, in the same order: a row the turn mounts has no preimage and
    // takes none's room.
    struct slot_id_bool_pair_list layout_rows;
    struct journal_paged_u32_layout_row_pair layout_preimages;
    struct core_slot_pages_touch_stamp layout_marks;
    struct touch_stamp stamp;
    struct touch_stamp head_mark;
    struct touch_stamp keyed_mark;
    struct core_slot_pages_touch_stamp meta_marks;
    struct core_slot_pages_touch_stamp node_marks;
};

enum string_property : uint8_t {
    STRING_PROPERTY_TEST_ID,
    STRING_PROPERTY_SEMANTIC_TAG,
    STRING_PROPERTY_NAVIGATION_KEY,
    STRING_PROPERTY_NAVIGATION_BACK,
    STRING_PROPERTY_LABEL,
    STRING_PROPERTY_VALUE,
    STRING_PROPERTY_ROLE_TOKENS,
    STRING_PROPERTY_NAVIGATION_BAR,
    STRING_PROPERTY_NAVIGATION_SCROLL,
    STRING_PROPERTY_ID,
    STRING_PROPERTY_IMAGE_SOURCE,
    STRING_PROPERTY_HREF,
    STRING_PROPERTY_PLACEHOLDER,
};

struct scene_delta_text_option {
    bool some;
    struct scene_delta_text value;
};

enum property_write_kind : uint8_t {
    PROPERTY_WRITE_ROLE,
    PROPERTY_WRITE_HEADING,
    PROPERTY_WRITE_STRING,
    PROPERTY_WRITE_CHOICE,
    PROPERTY_WRITE_CLEAR_CHOICE,
    PROPERTY_WRITE_CHOICE_PAIR,
    PROPERTY_WRITE_CLEAR_CHOICE_PAIR,
    PROPERTY_WRITE_SECTION,
};
struct property_write {
    enum property_write_kind kind;
    union {
        struct u32_option role;
        struct u32_option heading;
        struct {
            enum string_property first;
            struct scene_delta_text_option second;
        } string;
        struct {
            uint16_t first;
            uint32_t second;
        } choice;
        uint16_t clear_choice;
        struct {
            uint16_t first;
            struct u32_x2 second;
        } choice_pair;
        uint16_t clear_choice_pair;
        struct properties_change *section;
    };
};

enum journal_write_kind : uint8_t {
    JOURNAL_WRITE_CREATE,
    JOURNAL_WRITE_SET,
    JOURNAL_WRITE_PROPERTY,
    JOURNAL_WRITE_REMOVE,
};
struct journal_write {
    enum journal_write_kind kind;
    union {
        struct {
            struct slot_id first;
            struct scene_delta_text second;
        } create;
        struct {
            struct slot_id first;
            struct scene_delta_text second;
        } set;
        struct {
            struct slot_id first;
            struct property_write second;
        } property;
        struct slot_id remove;
    };
};

struct positions {
    uint32_t first;
    struct f32_x2_list *values;
};

struct positions_positions_pair {
    struct positions first;
    struct positions second;
};

struct positions_positions_pair_option {
    bool some;
    struct positions_positions_pair value;
};

struct capability_record_list {
    struct capability_record *at;
    uint32_t count, room;
};

struct splice_batch_list {
    struct splice_batch *at;
    uint32_t count, room;
};

struct journal_write_list {
    struct journal_write *at;
    uint32_t count, room;
};

struct slot_id_list {
    struct slot_id *at;
    uint32_t count, room;
};

struct turn_scratch {
#if EXACT_POSITIONS
    struct positions_positions_pair_option positions;
#endif
    struct slot_id_option document;
    struct capability_record_list timers;
    struct splice_batch_list splices;
    struct journal_write_list writes;
    struct slice_list text_memos;
    struct u64_list effects;
    struct slot_id_list touched;
    struct txn_journal journal;
};

struct watermark {
    size_t previous_scope;
    struct slot_id_option document;
    size_t timers;
    size_t splices;
    size_t splice_edits;
    size_t writes;
    size_t text_memos;
    size_t effects;
    size_t touched;
    size_t records;
    size_t cells;
    size_t layout_rows;
    size_t layout_preimages;
};

// Why a solver refused a layout the driver handed it. A refusal keeps its name across the seam;
// admission refuses by the same key where the plan states it.
enum layout_refusal_key : uint8_t {
    LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT,
    LAYOUT_REFUSAL_KEY_WRITING_MODE,
    LAYOUT_REFUSAL_KEY_UNLINKED_FLEX,
    LAYOUT_REFUSAL_KEY_UNLINKED_GRID,
    LAYOUT_REFUSAL_KEY_UNLINKED_INLINE,
    LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS,
    LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER,
    LAYOUT_REFUSAL_KEY_SPACE,
    LAYOUT_REFUSAL_KEY_FRAGMENTATION,
    LAYOUT_REFUSAL_KEY_LENGTH,
    LAYOUT_REFUSAL_KEY_LEAF,
    LAYOUT_REFUSAL_KEY_NODE,
    // A font size outside its range, or an `em` length past the coordinates.
    LAYOUT_REFUSAL_KEY_FONT_RANGE,
    LAYOUT_REFUSAL_KEY_REVERSE_SCROLL,
#if EXACT_LAYOUT_DIAGNOSTICS
    LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS,
#endif
};

enum core_fault_kind : uint8_t {
    CORE_FAULT_DIV_BY_ZERO,
    CORE_FAULT_CYCLE_DETECTED,
    CORE_FAULT_INVALID_PHASE,
    CORE_FAULT_STEP_BUDGET_EXCEEDED,
    CORE_FAULT_DEPTH_BUDGET_EXCEEDED,
    CORE_FAULT_TYPE_MISMATCH,
    CORE_FAULT_OUT_OF_BOUNDS,
    CORE_FAULT_ALLOCATION_REFUSED,
    CORE_FAULT_RESOURCE_EXHAUSTED,
    CORE_FAULT_INVALID_PLAN,
    CORE_FAULT_MALFORMED_RECORD,
    CORE_FAULT_MALFORMED_STYLE,
    CORE_FAULT_INTEGER_OVERFLOW,
    CORE_FAULT_STALE_SLOT,
    CORE_FAULT_STALE_BASE,
    CORE_FAULT_BUDGET_EXCEEDED,
    CORE_FAULT_STALE_SCOPE,
    CORE_FAULT_SENDS_WAITING,
    CORE_FAULT_LAYOUT_REFUSED,
};
struct core_fault {
    enum core_fault_kind kind;
    union {
        // A solver refused the layout, by the key the author reads.
        enum layout_refusal_key layout_refused;
    };
};

enum refusal_cause_kind : uint8_t {
    REFUSAL_CAUSE_FAULT,
};
struct refusal_cause {
    enum refusal_cause_kind kind;
    union {
        struct core_fault fault;
    };
};

struct refusal_cause_option {
    bool some;
    struct refusal_cause value;
};

struct turn_record {
    struct journal_revision revision;
    struct capability_record_option completion;
    struct refusal_cause_option refusal;
};

struct journal_limits {
    uint64_t clock_ceiling;
    // Additional revisions reserved before admission for writes between view queries.
    uint32_t query_writes;
    size_t outcome_records;
    size_t committed_effects;
};

struct turn_record_list {
    struct turn_record *at;
    uint32_t count, room;
};

struct pre_admission_reserve {
    struct journal_revision reserved_end;
    struct journal_revision revision;
    struct dedup_stamp stamp;
    struct turn_record_list records;
    size_t completed;
};

enum keyed_scalar_kind : uint8_t {
    KEYED_SCALAR_BOOL,
    KEYED_SCALAR_U32,
    KEYED_SCALAR_I64,
    KEYED_SCALAR_BYTES,
    KEYED_SCALAR_UTF8,
    KEYED_SCALAR_NULL,
};
struct keyed_scalar {
    enum keyed_scalar_kind kind;
    union {
        bool bool_;
        uint32_t u32;
        int64_t i64;
        struct u8_list bytes;
        struct slice utf8;
    };
};

struct receipt_base {
    uint64_t session;
    struct slot_id parent;
    uint64_t version;
    uint16_t tag;
    uint16_t schema_version;
};

struct keyed_scalar_list {
    struct keyed_scalar *at;
    uint32_t count, room;
};

enum keyed_edit_kind : uint8_t {
    KEYED_EDIT_INSERT,
    KEYED_EDIT_UPDATE,
    KEYED_EDIT_DELETE,
    KEYED_EDIT_MOVE,
    KEYED_EDIT_MOVE_BEFORE,
};
struct keyed_edit {
    enum keyed_edit_kind kind;
    union {
        struct {
            uint32_t at;
            struct keyed_scalar_list fields;
        } insert;
        struct {
            struct slot_id id;
            struct keyed_scalar_list fields;
        } update;
        struct slot_id delete;
        struct {
            struct slot_id id;
            uint32_t dest_after_removal;
        } move;
        struct {
            struct slot_id id;
            struct slot_id_option anchor;
        } move_before;
    };
};

struct keyed_edit_list {
    struct keyed_edit *at;
    uint32_t count, room;
};

struct keyed_receipt {
    struct receipt_base base;
    struct keyed_edit_list edits;
};

struct row_schema {
    struct type_desc desc;
    size_t key_field;
};

struct row_binding {
    uint32_t text_field;
    bool named_text;
    struct u8_option declared_kind;
    bool (*render_with_position)(struct slice, int64_t, uint32_t, struct slice *out, struct core_fault *error);
};

struct keyed_scalar_x7_box_option {
    bool some;
    struct keyed_scalar_x7 *value;
};

struct declared_row {
    struct keyed_scalar key;
    struct scene_delta_text_option text;
    struct slice_option test_id;
    uint32_t declaration;
    uint32_t kind;
    uint8_t flags;
    struct keyed_scalar_x7_box_option expanded;
};

enum row_fields_kind : uint8_t {
    ROW_FIELDS_DECLARED,
    ROW_FIELDS_GENERIC,
};
struct row_fields {
    enum row_fields_kind kind;
    union {
        struct declared_row *declared;
        struct keyed_scalar_list generic;
    };
};

struct keyed_row {
    struct row_fields fields;
    int64_t local_count;
    uint32_t position;
};

enum keyed_rows_kind : uint8_t {
    KEYED_ROWS_EMPTY,
    KEYED_ROWS_SMALL,
    KEYED_ROWS_LARGE,
};
struct keyed_rows {
    enum keyed_rows_kind kind;
    union {
        struct u64_keyed_row_pair_list *small;
        struct directory_directory_keyed_row large;
    };
};

struct slot_id_u32_pair {
    struct slot_id first;
    uint32_t second;
};

struct slot_id_u32_pair_list {
    struct slot_id_u32_pair *at;
    uint32_t count, room;
};

enum small_kind : uint8_t {
    SMALL_ONE,
    SMALL_SLICE,
};
struct small {
    enum small_kind kind;
    union {
        struct slot_id_u32_pair one;
        struct {
            struct slot_id_u32_pair_list first;
            uint32_t second;
        } slice;
    };
};

enum order_tree_repr_kind : uint8_t {
    ORDER_TREE_REPR_SMALL,
    ORDER_TREE_REPR_TREE,
};
struct order_tree_repr {
    enum order_tree_repr_kind kind;
    union {
        struct {
            struct small first;
            struct order_pool second;
        } small;
        struct b_tree_x1 *tree;
    };
};

struct counted_order_tree {
    struct order_tree_repr repr;
};

struct keyed_collection {
    struct receipt_base base;
    struct row_schema schema;
    struct row_binding binding;
    struct counted_order_tree order;
    struct keyed_index *keys;
    struct keyed_rows rows;
};

enum insert_point_kind : uint8_t {
    INSERT_POINT_BEFORE,
    INSERT_POINT_NEXT,
};
// A consecutive insertion advances the mixed rank while keeping the same following box, even
// across a zero-width site marker.
struct insert_point {
    enum insert_point_kind kind;
    union {
        struct slot_id before;
        struct {
            uint32_t at;
            struct slot_id_option following;
        } next;
    };
};

struct keyed_collection_shared_x16 {
    struct keyed_collection *at[16];
};

enum collection_group_kind : uint8_t {
    COLLECTION_GROUP_ONE,
    COLLECTION_GROUP_MANY,
};
struct collection_group {
    enum collection_group_kind kind;
    union {
        struct keyed_collection one;
        struct keyed_collection_shared_x16 many;
    };
};

struct instances_context_plan_value {
    struct instances_frame_plan_value *value;
};

// Retained handlers and window sites can outlive an enclosing render. Share unchanged slots with
// them. A render that writes a slot gets a fresh cell, so dropping the candidate leaves the
// committed value intact.
struct local_plan_value {
    struct plan_value value;
    bool rendered;
};

struct u32_local_plan_value_shared_pair_list {
    struct u32_local_plan_value_shared_pair *at;
    uint32_t count, room;
};

struct u32_local_plan_value_shared_pair_list_option {
    bool some;
    struct u32_local_plan_value_shared_pair_list value;
};

struct instances_frame_plan_value {
    struct u32_option region;
    struct instances_context_plan_value outer;
    struct slice_option address;
    struct plan_value_option value;
    struct size_option index;
    struct u32_local_plan_value_shared_pair_list_option locals;
    // Optional mounted `component_uses` id and captured value-prop arguments for framed
    // component action/handler dispatch (`LLP 1243.002` D1/D2).
    struct u32_u32_plan_value_list_triple_option component_use;
    // Exclusive upper bound for captured properties in this frame and its callers.
    uint64_t prop_end;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_slice_instances_frame_plan_value_shared {
    struct ordered_node *root;
    size_t len;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_slice_u32_instances_context_plan_value_pair {
    struct ordered_node *root;
    size_t len;
};

// Only frames with locals and sites with a handler or a surface need an index. Each index is
// persistent: a clone shares it, and installing a render into a clone copies only the paths that
// render writes. A turn stages the next instances beside those that stand and commits them by a
// move, which allocates nothing.
struct instances_instances_plan_value {
    struct directory_directory_properties_field_plan_value_option_pair_list fields;
    struct ordered_ordered_slice_instances_frame_plan_value_shared frames;
    struct ordered_ordered_slice_u32_instances_context_plan_value_pair sites;
};

struct old_entry {
    struct slice key;
    size_t index;
    struct slot_id id;
    const struct keyed_row *row;
    size_t claimed;
};

struct schedule_interval_u32 {
    uint32_t parent;
    uint32_t first;
    uint32_t last;
};

enum schedule_group_kind : uint8_t {
    SCHEDULE_GROUP_NODE,
    SCHEDULE_GROUP_ARM,
};
// A declaration contributes to its parent node or, for an arm root, its arm.
struct schedule_group {
    enum schedule_group_kind kind;
    union {
        uint32_t node;
        uint32_t arm;
    };
};

enum schedule_site_kind : uint8_t {
    SCHEDULE_SITE_BRANCH,
    SCHEDULE_SITE_USE,
    SCHEDULE_SITE_SLOT,
    SCHEDULE_SITE_NODE,
};
// Equal orders keep the declaration tables' traversal order, then row id.
struct schedule_site {
    enum schedule_site_kind kind;
    union {
        uint32_t branch;
        uint32_t use;
        uint32_t slot;
        uint32_t node;
    };
};

struct core_schedule_place {
    struct u32_option arm;
    struct u32_option parent;
    uint32_t order;
};

// A `Site` packed into 4 bytes: 2 tag bits (`Branch`, `Use`, `Slot`, `Node`) + 30-bit id.
struct packed_site {
    uint32_t value;
};

struct packed_site_list {
    struct packed_site *at;
    uint32_t count, room;
};

struct topology {
    struct u32_list offsets;
    size_t node_count;
    struct packed_site_list sites;
    struct schedule_group root;
};

struct siblings_part_plan_value_list {
    struct siblings_part_plan_value *at;
    uint32_t count, room;
};

struct siblings_subscriptions_plan_value {
    struct size_set *cells;
    struct siblings_part_plan_value_list parts;
};

// A list of plain leaves that is the only content of its part, as it last stood.
struct siblings_leaves_plan_value {
    struct slice path;
    struct plan_value items;
    // The bytes the list charged beyond the values bound to its rows.
    size_t fixed;
};

struct size_properties_field_pair_list {
    struct size_properties_field_pair *at;
    uint32_t count, room;
};

struct slot_id_list_option {
    bool some;
    struct slot_id_list value;
};

// The values bound to the rows of such a list while its keys stand. The rows keep their nodes and
// places.
struct refreshed_plan_value {
    // Each bound field and its place among a row's stored fields.
    struct size_properties_field_pair_list fields;
    // A value for each of `fields`, row by row.
    struct plan_value_list values;
    struct slot_id_list_option slots;
};

struct slice_refreshed_plan_value_pair_list {
    struct slice_refreshed_plan_value_pair *at;
    uint32_t count, room;
};

struct siblings_frame_plan_value_list {
    struct siblings_frame_plan_value *at;
    uint32_t count, room;
};

struct siblings_plan_value {
    struct siblings_part_plan_value_list parts;
    // The lists whose rows this pass refreshed, by their part's path.
    struct slice_refreshed_plan_value_pair_list refreshed;
    struct siblings_frame_plan_value_list stack;
    struct size_set changed;
    struct slice_list writes;
    bool disabled;
    size_t reused;
};

struct siblings_frame_plan_value {
    struct siblings_part_plan_value_list parents;
    struct size_set earlier;
    size_t prior_reuse;
    struct size_size_size_triple start;
    bool volatile_;
};

struct siblings_part_plan_value_list_option {
    bool some;
    struct siblings_part_plan_value_list value;
};

struct siblings_part_plan_value {
    struct plan_value_option item;
    bool first_else;
    struct slice path;
    struct size_set *reads;
    struct siblings_part_plan_value_list_option children;
    struct siblings_leaves_plan_value *leaves;
    size_t bytes;
    size_t outer;
    size_t rows;
    size_t old_rows;
    bool reuse;
    bool partial;
    bool volatile_;
};

struct siblings_replaced {
    struct slice_list paths;
    struct slot_id_list fields;
};

struct text_row_plan_value {
    struct slice key;
    struct plan_value_option text;
    struct plan_value_option test_id;
};

struct text_row_slice {
    struct slice key;
    struct slice_option text;
    struct slice_option test_id;
};

// Two-level sparse page table mapping `u32` IDs to `T` in O(1).
struct tree_paged_u32 {
    struct u32_x256_box_list pages;
    uint32_t empty;
};

struct properties_field_option_option_x256_box_list {
    struct properties_field_option_option_x256 **at;
    uint32_t count, room;
};

struct style_prop_id {
    uint16_t value;
};

// The kernel schema's property kinds, in its order.
enum columns_kind : uint8_t {
    COLUMNS_KIND_STR,
    COLUMNS_KIND_BOOL,
    COLUMNS_KIND_INT,
    COLUMNS_KIND_FLOAT,
};

enum properties_field_kind : uint8_t {
    PROPERTIES_FIELD_HOST_STYLE,
    PROPERTIES_FIELD_BORDER,
    PROPERTIES_FIELD_TEXT,
    PROPERTIES_FIELD_ROLE,
    PROPERTIES_FIELD_HEADING,
    PROPERTIES_FIELD_STYLE,
    PROPERTIES_FIELD_STRING,
    PROPERTIES_FIELD_COLUMN,
};
// A property binding lowered by the plan, with its committed scene representation.
struct properties_field {
    enum properties_field_kind kind;
    union {
        uint16_t host_style;
        // One bound edge on a repeated node. The high bit carries its written bit.
        struct {
            uint16_t ordinal;
            uint8_t property;
        } border;
        struct {
            struct style_prop_id id;
            bool value;
        } style;
        enum string_property string;
        // A carried column: its property ordinal in the kernel schema and its kind.
        struct {
            uint16_t first;
            enum columns_kind second;
        } column;
    };
};

struct properties_field_option {
    bool some;
    struct properties_field value;
};

struct properties_field_option_option {
    bool some;
    struct properties_field_option value;
};

// Two-level sparse page table mapping `u32` IDs to `T` in O(1).
struct tree_paged_properties_field_option_option {
    struct properties_field_option_option_x256_box_list pages;
    struct properties_field_option_option empty;
};

struct field_run_list {
    struct field_run *at;
    uint32_t count, room;
};

// Sparse `u32`-keyed store backed by `Paged` indices and a dense vector.
struct tree_sparse_field_run {
    struct tree_paged_u32 index;
    struct field_run_list entries;
};

enum layout_kind : uint8_t {
    LAYOUT_KIND_CONTAINER,
    LAYOUT_KIND_TEXT,
    LAYOUT_KIND_FIELD,
    LAYOUT_KIND_BUTTON,
    LAYOUT_KIND_ABSENT_TEXT,
    LAYOUT_KIND_TEXT_AREA,
    LAYOUT_KIND_SCROLL,
    // CSS button container (Pressable without href), laid out via `ButtonFrame`.
    LAYOUT_KIND_BUTTON_BOX,
    // Indeterminate progress control (`type="progress"` without value/start): 20×20 points.
    LAYOUT_KIND_PROGRESS,
    // Determinate progress bar (`type="progress"` with value/start): 10em×1em, border-box.
    LAYOUT_KIND_PROGRESS_BAR,
    // A native metadata record that has no box in the layout.
    LAYOUT_KIND_METADATA,
    // A pressable carrying an `href` destination: lays out as a container, distinct from
    // `Container` so clearing `href` restores `ButtonBox` only on pressables.
    LAYOUT_KIND_LINK,
    // A replaced image box whose natural size and ratio enter layout when known.
    LAYOUT_KIND_IMAGE,
    // A native modal dialog laid out out-of-flow in its own viewport containing block.
    LAYOUT_KIND_DIALOG,
    // A replaced SVG viewport whose child vector shapes do not enter box layout.
    LAYOUT_KIND_SVG,
    // HTML table parts (`table`, `caption`, `thead`, `tbody`, `tfoot`, `tr`, `th`/`td`).
    LAYOUT_KIND_TABLE,
    LAYOUT_KIND_TABLE_CAPTION,
    LAYOUT_KIND_TABLE_HEAD,
    LAYOUT_KIND_TABLE_BODY,
    LAYOUT_KIND_TABLE_FOOT,
    LAYOUT_KIND_TABLE_ROW,
    LAYOUT_KIND_TABLE_CELL,
    // A top-layer popover laid out out-of-flow in its own viewport containing block
    // (`fit-content`).
    LAYOUT_KIND_POPOVER,
    LAYOUT_KIND_WEB_VIEW,
    LAYOUT_KIND_CANVAS,
    // A replaced video box (`<video>`) with HTML default object size 300×150.
    LAYOUT_KIND_VIDEO,
    // An app-owned or package-owned native view leaf (`LLP 1024`).
    LAYOUT_KIND_NATIVE_VIEW,
    // Native form control leaves sized from schema control metrics (`LLP 1069.001`).
    LAYOUT_KIND_CHECKBOX,
    LAYOUT_KIND_SWITCH,
    LAYOUT_KIND_SELECT,
    LAYOUT_KIND_RANGE,
    LAYOUT_KIND_FILE,
    LAYOUT_KIND_DATE,
    LAYOUT_KIND_TIME,
    LAYOUT_KIND_DATE_TIME_LOCAL,
    LAYOUT_KIND_STEPPER,
    LAYOUT_KIND_COLOR,
};

struct field_run {
    uint32_t chunk;
    uint32_t start;
    uint32_t len;
    uint32_t stored;
    enum layout_kind kind;
};

struct field_entry_u32 {
    struct properties_field field;
    uint32_t binding;
    uint32_t body;
};

struct field_entry_u32_list_list {
    struct field_entry_u32_list *at;
    uint32_t count, room;
};

struct properties_field_u32_pair_list {
    struct properties_field_u32_pair *at;
    uint32_t count, room;
};

// The fields of each visited declaration stay together across remounts.
struct tree_declarations_u32 {
    struct tree_sparse_field_run entries;
    struct field_entry_u32_list_list chunks;
    struct properties_field_u32_pair_list scratch;
};

struct properties_field_plan_value_option_pair_list {
    struct properties_field_plan_value_option_pair *at;
    uint32_t count, room;
};

struct core_tree_node_plan_value_list {
    struct core_tree_node_plan_value *at;
    uint32_t count, room;
};

struct core_tree_node_plan_value {
    struct text_row_plan_value row;
    uint32_t declaration;
    enum layout_kind kind;
    struct properties_field_plan_value_option_pair_list fields;
    struct core_tree_node_plan_value_list children;
};

enum tree_placed_plan_value_kind : uint8_t {
    TREE_PLACED_PLAN_VALUE_DELETE,
    TREE_PLACED_PLAN_VALUE_MOVE,
    TREE_PLACED_PLAN_VALUE_INSERT,
    TREE_PLACED_PLAN_VALUE_UPDATE,
};
// One row's change at a keyed parent, for `place`: positions are those of the collection as the
// edits before it leave it.
struct tree_placed_plan_value {
    enum tree_placed_plan_value_kind kind;
    union {
        struct slot_id delete;
        struct {
            struct slot_id id;
            uint32_t to;
        } move;
        struct {
            uint32_t at;
            struct core_tree_node_plan_value node;
        } insert;
        struct {
            struct slot_id id;
            struct core_tree_node_plan_value node;
        } update;
    };
};

struct u16_style_operand_pair_list {
    struct u16_style_operand_pair *at;
    uint32_t count, room;
};

enum inline_style_kind : uint8_t {
    INLINE_STYLE_EMPTY,
    INLINE_STYLE_OWNED,
    INLINE_STYLE_SHARED,
};
// Typed inline declarations supplied by live scalar bindings. Identical repeated sibling styles
// share one `Rc` slice.
struct inline_style {
    enum inline_style_kind kind;
    union {
        struct u16_style_operand_pair_list owned;
        struct u16_style_operand_pair_list shared;
    };
};

struct tree_prepared {
    struct slot_id id;
    size_t count;
    struct inline_style inline_;
};

struct launch_box {
    enum layout_kind kind;
    // The index of a box pushed earlier.
    struct u32_option parent;
    struct slice text;
    struct style_site site;
};

struct constraints {
    int32_t width;
    int32_t height;
};

struct launch_box_list {
    struct launch_box *at;
    uint32_t count, room;
};

struct launch_scene {
    struct constraints space;
    struct launch_box_list boxes;
};

// The `atoms` and `atomFaces` of one text, as their tables' text (LLP 1045.000 D2, D3).
struct atom_source {
    struct slice kinds;
    struct slice faces;
};

struct layout_seam_rect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
};

struct measurement {
    int32_t width;
    int32_t height;
    int32_t baseline;
};

enum value_direction : uint8_t {
    VALUE_DIRECTION_LTR,
    VALUE_DIRECTION_RTL,
};

struct text_face {
    uint16_t family;
    uint8_t slant;
    uint8_t numeric;
};

// The fixed layout input, and the resolved text style a point-space host measures with: its exact
// size, effective weight and line height.
struct font_size {
    int32_t units;
    uint32_t point_bits;
    uint16_t weight;
    enum value_direction direction;
    uint8_t alignment;
    // Bit 0: field, bits 1..=3: white_space (0..=4), bit 4: text_overflow, bit 5: single-line
    // editor, bit 6: Markdown, bit 7: AppKit field without the system's border.
    uint8_t flags;
    // A named style's leading times the size; `None` is normal.
    uint32_t leading_bits;
    struct text_face face;
};

// A BCP 47 tag of up to 11 bytes, followed by zeros. All zeros leave the language unspecified,
// which differs from an absent declaration: a text without one inherits its parent's. A product
// whose plan declares no language keeps nothing here.
struct language {
#if CORE_TEXT_LANGUAGE
    struct u8_x11 value;
#endif
#if !CORE_TEXT_LANGUAGE
    char unused;
#endif
};

// Resolved rows for native text measurement and presentation.
struct typography_rows {
    uint32_t spacing;
    uint32_t clamp;
    uint8_t whitespace;
    uint8_t overflow;
    uint8_t decoration;
    uint8_t overflow_wrap;
    // `0` = unset (`manual`), otherwise `1 + Hyphens` wire ordinal (`1=none, 2=manual,
    // 3=auto`).
    uint8_t hyphens;
    // `0` = `auto`, `1` = `balance` (CSS Text 4 `text-wrap-style`).
    uint8_t text_wrap_style;
    // Two trim bits, three edge bits and the vertical writing bit.
    uint8_t text_box;
    // `0` = `none`, `1` = `uppercase`, `2` = `lowercase`, `3` = `capitalize`.
    uint8_t text_transform;
    struct language language;
};

struct typography_rows_option {
    bool some;
    struct typography_rows value;
};

struct owned_text_run_list {
    struct owned_text_run *at;
    uint32_t count, room;
};

struct owned_text_run_list_option {
    bool some;
    struct owned_text_run_list value;
};

// The compact font and any extra rows borrowed for one measurement.
struct measure_font {
    struct font_size size;
    struct typography_rows_option typography;
    struct owned_text_run_list_option runs;
};

struct measurement_f32_x3_option_pair;
// The host boundary of text measurement. Every method is the host's to answer; a hostless grid
// measurer answers through `Grid`.
struct text_measurer {
    void *self;
    // A text node's measurement, with its exact point receipt when the host has one.
    bool (*receipt)(void *, struct slice, struct measure_font, int32_t, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
    // A field's measurement from its one- or two-line sample.
    bool (*field_receipt)(void *, bool, struct measure_font, int32_t, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
    // A measurement without wrapping.
    bool (*unwrapped)(void *, struct slice, struct measure_font, int32_t, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
    bool (*min_content)(void *, struct slice, struct measure_font, struct measurement *out, struct core_fault *error);
    // The host answers in points, and positions follow its receipts.
    bool (*point_geometry)(void *);
};

struct layout_seam_monospace {
    char unused;
};

// A grid measurer at the host boundary.
struct grid_layout_seam_monospace {
    struct layout_seam_monospace value;
};

struct layout_counters {
    uint64_t solver_work;
    uint64_t nodes_measured;
    uint64_t containers_laid_out;
    uint64_t boundary_short_circuits;
    uint64_t rollback_records_replayed;
    uint64_t child_visits;
    uint64_t line_item_reads;
    uint64_t restyle_visits;
    // The words of the set of named boxes that a body change read to find them.
    uint64_t named_reads;
    // Root-mask checks performed when skipping roots already restyled on a body change.
    uint64_t named_root_checks;
    uint64_t custom_property_steps;
    // Host text questions: receipts, unwrapped and minimum-content measurements.
    uint64_t host_measurements;
    // Questions the delegated solver asked its children's solvers.
    uint64_t solver_questions;
};

struct layout_seam_mount_key {
    size_t site;
    size_t parent_style;
    enum layout_kind kind;
    bool is_last;
};

struct layout_seam_mount_key_option {
    bool some;
    struct layout_seam_mount_key value;
};

struct kept_style {
    struct layout_seam_shared style;
    uint64_t hash;
    struct layout_seam_mount_key_option memo;
};

struct selector_state {
    uint8_t flags;
    struct u16_u16_pair_list_x1 *attrs;
};

// Packed `Option<SlotId>` using `u32::MAX` as the empty sentinel (`slot < SLOT_LIMIT`).
struct compact_slot {
    uint32_t slot;
    uint32_t generation;
};

struct u16_slot_id_pair {
    uint16_t first;
    struct slot_id second;
};

enum subscribers_kind : uint8_t {
    SUBSCRIBERS_EMPTY,
    SUBSCRIBERS_ONE,
    SUBSCRIBERS_MANY,
};
struct subscribers {
    enum subscribers_kind kind;
    union {
        struct u16_slot_id_pair one;
        struct u16_slot_id_pair_list_x1 *many;
    };
};

struct layout_row {
#if EXACT_MARKDOWN_RUNS
    bool markdown;
#endif
#if EXACT_INLINE_ATOMS
    struct atom_source *atoms;
#endif
    bool formatted_time;
    bool reads_body;
    // Zero until a step changes the box's paint, then 1 and 2 by turns.
    uint8_t dial;
    enum layout_kind kind;
    struct scene_delta_text text;
    struct style_site site;
    struct selector_state state;
    // One allocation for the boxes styled alike (`LayoutSeam::shared`).
    struct layout_seam_shared style;
    struct inline_style inline_;
    struct slot_id_option parent;
    struct compact_slot first;
    struct compact_slot last;
    struct slot_id_option prev;
    struct slot_id_option next;
    struct subscribers subscribers;
    struct compact_slot inherit_prev;
    struct compact_slot inherit_next;
    struct constraints space;
#if EXACT_TYPOGRAPHY
    uint32_t content_baseline;
#endif
    // The size of a line that shrank to its box (`text-fit`), in 1/64 px, or zero.
    int32_t shrunk;
    struct layout_seam_rect rect;
    int32_t baseline;
    struct layout_interior_x1 *interior;
    // The room before and after a run inside a paragraph, in 1/64 px.
    struct i32_x2 room;
    bool participates;
};

// A box before its first style: what a mount is given.
struct unstyled {
    enum layout_kind kind;
    struct scene_delta_text text;
    struct style_site site;
    struct inline_style inline_;
    struct slot_id_option parent;
    struct constraints space;
};

struct value_style_value_list {
    struct value_style_value *at;
    uint32_t count, room;
};

// One mode packs a value of each axis into its own bits of a byte. The defaults are zero.
struct modes {
    // The mode of a box with no parent.
    uint8_t window;
    // How many bits the axes take.
    uint32_t bits;
    // Each colour token's value in each mode.
    struct value_style_value_list inks;
    // The bits of each dial's value, in the plan's order.
    struct u64_list dials;
    // The dials that each colour token follows in some mode.
    struct u8_list dialled;
};

// The slots that read each dial, a bit a slot: for a page of slots, a word a `DialSet` bit.
struct dials_marks {
    struct u64_x8_list value;
};

struct dials_readers {
    struct u32_u8_pair_option (*link)(void *context, uint32_t, struct u32_option);
    void *link_context;
    // The boxes whose paint can read a dial, and those whose text colour follows one.
    struct dials_marks paints;
    struct dials_marks inks;
};

// The modes in force and the boxes that a step of a dial visits, behind one pointer.
struct shown_modes {
    struct modes modes;
    struct dials_readers readers;
};

struct token_work {
    char unused;
};

struct value_style_value;
// A session's border widths use the same device grid for layout and paint. Only a host that
// selects the grid links the width calculation.
struct border_grid {
    float scale;
    struct value_style_value (*resolve)(float, struct value_style_value);
};

struct border_grid_option {
    bool some;
    struct border_grid value;
};

struct kept_style_list {
    struct kept_style *at;
    uint32_t count, room;
};

struct u32_layout_row_pair_option_x64_box_list {
    struct u32_layout_row_pair_option_x64 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_u32_layout_row_pair_option {
    struct u32_layout_row_pair_option_x64_box_list pages;
};

struct paged_column_layout_row {
    struct core_slot_pages_u32_layout_row_pair_option rows;
};

struct computed_style;
struct layout_seam {
#if EXACT_MARKDOWN_RUNS
    struct owned_text_run_list (*markdown_runs)(void *context, struct slice, const struct computed_style *, const struct atom_source *);
    void *markdown_runs_context;
#endif
    struct token_work token_work;
    // The session's column of the kernel's text-style table, by its index.
    uint8_t column;
    struct body_font body;
    struct border_grid_option border_grid;
    // The named styles' link and the mounted boxes whose size starts from a named style,
    // behind one pointer that a session whose links select no named style leaves empty. The
    // marked boxes are the body's dependents wherever they are mounted, since a named style
    // is read at the body: a body change visits these and no other box. Each mark is
    // journaled, so a refused turn leaves the set as the turn before left it; a session that
    // mounts no such box holds no word.
    struct named_held *named;
    struct insets *insets;
    struct shown_modes *modes;
    bool needs_flush;
    bool has_mount_memo;
    // `CoreSession::set_native_button_sizing`, for a layout driver that is installed later.
    bool native_button_sizing;
    struct kept_style_list styles;
    uint8_t oldest;
    uint8_t last;
    struct paged_column_layout_row rows;
};

struct button_request {
    struct u32_x2 configuration;
    struct slice title;
    struct i32_x2 symbol;
    // In layout units. None asks for max-content, zero for min-content.
    struct i32_option width;
};

struct button_key {
    struct u32_x2 configuration;
    struct i32_x2 symbol;
    struct i32_option width;
    struct slice title;
};

struct button_key_measurement_map {
    struct button_key_measurement_map_entry *at;
    uint32_t count, room;
};

struct button_metrics {
    struct f32_f32_pair_option (*symbol)(void *context, struct slice);
    void *symbol_context;
    uint64_t generation;
    struct f32_x3 (*measure)(void *context, struct button_request);
    void *measure_context;
    struct button_key_measurement_map cache;
};

// Margins, corner-adapted margins, readable content and its corner variant in target coordinates.
// Each group of four bits selects physical edges.
struct view_regions {
    uint16_t edges;
    // Edges read continuously since the last mounted measurement.
    uint16_t measured_edges;
    uint32_t generation;
    struct i32_x4_x4 *measured;
    // Whether rows keep to the readable content guide of this view, and the insets of the
    // guide.
    bool reads_guide;
    struct i32_x4_option guide;
};

// A mounted measurement can wait for publication while the style changes.
struct view_report {
    uint32_t generation;
    uint16_t edges;
    struct i32_x4_x4_option bands;
    struct i32_x4_option guide;
};

struct owner_block {
    struct constraints size;
    struct i32_x4 band;
    bool cover;
    // Owner-local docked overlap, or None to inherit the document measurement.
    struct i32_option keyboard;
    // Physical navigation widths beside this controller, independent of clearance.
    struct i32_x2 bar;
    // Container edges and keyboard actually reserved during route placement.
    uint8_t reserved;
    // Physical left and right system minimums, independent of the safe band.
    struct i32_x2_option minimum_margins;
    // Opening gap before the first headerless grouped card, in layout units.
    int32_t first_section_top;
    // The route's named title scroller. Without one, follow the first child at each level.
    struct slot_id_option title_scroll;
    // A local list margin lets the list consume the distance to the controller edge.
    struct i32_option grouped_card_floor;
    // Physical regions for this allocation, in the document region order.
    struct i32_x4_x5_option regions;
};

struct i64_x2_constraints_i32_x4_triple_list {
    struct i64_x2_constraints_i32_x4_triple *at;
    uint32_t count, room;
};

// Distances from one reader to the reserving boxes between it and its controller or scroll view.
// An ordinary path allocates nothing.
struct padding_path {
    struct i64_x2_constraints_i32_x4_triple_list value;
};

// Scrollport and scrollable extent in 1/64 px units from the solver's `ScrollGeometry`.
struct scroll_bounds {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
    int32_t overflow_width;
    int32_t overflow_height;
    // Physical bottom for readers that position content relative to the origin.
    int32_t overflow_bottom;
    struct i32_x4 padding;
};

enum layout_interior_kind : uint8_t {
    LAYOUT_INTERIOR_SCROLL,
    LAYOUT_INTERIOR_FIELD_INSETS,
};
// Additional geometry for a scroll container, text label or editor.
struct layout_interior {
    enum layout_interior_kind kind;
    union {
        struct scroll_bounds scroll;
        // Top, right, bottom and left distances from the border box to the content, in
        // 1/64 px.
        struct i32_x4 field_insets;
    };
};

struct layout_interior_option {
    bool some;
    struct layout_interior value;
};

// One node's settled geometry emitted by `LayoutDriver::flush` when it changed.
struct layout_delta {
    struct slot_id id;
    struct layout_seam_rect rect;
    int32_t baseline;
    // A measured leaf's first baseline from its content top, as the host measured it; zero
    // for any other box. The box's `baseline` is held inside its height.
    int32_t first_line;
    // The size a text shrank to in its box (`text-fit`), in 1/64 px; zero at its own size.
    int32_t shrunk;
    bool participates;
    struct layout_interior_option interior;
};

// Counted solver work from one `LayoutDriver::flush` call.
struct driver_stats {
    uint64_t solver_work;
    uint64_t nodes_revalidated;
    uint64_t full_roots;
    uint64_t short_circuits;
    uint64_t child_questions;
    uint64_t host_measurements;
};

struct slot_id_size_i32_i32_tuple_list {
    struct slot_id_size_i32_i32_tuple *at;
    uint32_t count, room;
};

struct inset_changes {
    uint8_t reads;
    struct slot_id_size_i32_i32_tuple_list changes;
};

struct slot_id_core_fault_slice_triple_option;
struct text_source;
struct constraints_option;
struct slot_id_view_regions_map_option;
struct env_layout_env;
struct owner_block_option;
// Per-session persistent layout driver. All mutations and flushes between `begin` and
// `commit`/`rollback` are transactional (LLP 1190 C5).
struct layout_driver {
    void *self;
    enum any_kind kind;
#if EXACT_LAYOUT_DIAGNOSTICS
    struct slot_id_size_i32_i32_tuple_list (*inset_changes)(void *);
#endif
    struct slot_id_core_fault_slice_triple_option (*refused)(void *);
    struct pending_step (*retire)(void *);
    // Install the session's text measurer before its first turn.
    void (*set_text_source)(void *, const struct text_source *);
    // Record what a first layout left out, between turns (LLP 1186.006 D3). The session calls
    // it when the host acknowledges a revision.
    void (*settle)(void *);
    void (*begin)(void *);
    bool (*commit)(void *);
    // Undo every mutation and flush since `begin`, in work proportional to what the turn
    // touched, and return the number of records replayed.
    struct u64_option (*rollback)(void *);
    // One part of the mount. While it answers `false`, repeat with the same arguments.
    bool (*mount)(void *, struct slot_id, struct slot_id_option, enum layout_kind, const struct computed_style *, struct slice, struct constraints_option, bool *out, struct core_fault *error);
    // One bounded part of the unmount; whether it is complete. Until it is, the caller makes
    // this call again and no other.
    bool (*unmount)(void *, struct slot_id, bool *out, struct core_fault *error);
    // Move `id` among `parent`'s children to sit immediately before `before` (or at the end).
    bool (*place_before)(void *, struct slot_id, struct slot_id, struct slot_id_option, struct core_fault *error);
    bool (*set_style)(void *, struct slot_id, const struct computed_style *, struct core_fault *error);
    // Apply the same update as `set_style` and optionally lend the retained value to the
    // session. Never allocate a copy just to return it here.
    bool (*set_and_retain_style)(void *, struct slot_id, const struct computed_style *, struct computed_style **out, struct core_fault *error);
    // One part of the text edit. While it answers `false`, repeat with the same arguments.
    bool (*set_text)(void *, struct slot_id, struct slice, bool *out, struct core_fault *error);
    // Whether the host measures a text leaf as rendered Markdown.
    bool (*set_markdown)(void *, struct slot_id, bool, bool *out, struct core_fault *error);
    // Attach or clear multi-run styled spans on a Tier-1 text leaf (LLP 1186.005 D1).
    bool (*set_text_runs)(void *, struct slot_id, struct owned_text_run_list_option, struct core_fault *error);
    bool (*set_kind)(void *, struct slot_id, enum layout_kind, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
    // Only caption images need their source before the first layout pass.
    bool (*set_button_symbol)(void *, struct slot_id, struct slice, bool *out, struct core_fault *error);
#endif
    // Update or clear a replaced box's host-reported natural size in points.
    bool (*set_intrinsic_size)(void *, struct slot_id, struct f32_f32_pair_option, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
    // Update or clear the first baseline that a native view reported with its size, in points
    // from its top.
    bool (*set_native_baseline)(void *, struct slot_id, struct f32_option, struct core_fault *error);
#endif
    // Update or clear width/height reservation candidates (`\n`-separated) for a live text
    // node.
    bool (*set_text_reservation)(void *, struct slot_id, struct slice_option, struct core_fault *error);
    // Update or clear a table cell's `colspan` (`row == false`) or `rowspan` (`row == true`).
    bool (*set_table_span)(void *, struct slot_id, bool, struct u32_option, struct core_fault *error);
    // Only mounted boxes whose current style reads view-local regions.
    struct slot_id_view_regions_map_option (*view_regions)(void *);
    void (*set_view_regions)(void *, struct slot_id, struct view_report);
    // Settled padding and matching math inset limits, in 1/64 px. A matching source remains
    // present while its inset is zero.
    struct i32_x4_i32_option_x4_pair (*scroll_padding)(void *, struct slot_id);
    // The root used by box lengths in rem, independent of inherited text size.
    bool (*set_root_font)(void *, struct body_font, bool *out, struct core_fault *error);
    // Update the viewport safe-area insets in 1/64 px (`[top, right, bottom, left]`).
    bool (*set_insets)(void *, struct i32_x4, struct core_fault *error);
    // Update the complete document layout environment (`LLP 1245.000` S1). Defaults to
    // forwarding quantized safe-area insets to `Self::set_insets`.
    bool (*set_env)(void *, const struct env_layout_env *, struct core_fault *error);
    // The physical allocation supplies insets. The pane's fixed content axes after clearance
    // supply container lengths, including before a host report.
    void (*set_owner)(void *, struct slot_id, struct owner_block_option, struct i32_i32_option_pair_option);
    // Cover (`covered == true`, solver `display: none`) or uncover a box in layout without
    // changing its authored `ComputedStyle`.
    bool (*set_covered)(void *, struct slot_id, bool, struct core_fault *error);
    // Take a page that another covers out of the flow, in the box the last layout gave it, or
    // put it back. Its authored `ComputedStyle` stays.
    bool (*set_aside)(void *, struct slot_id, bool, struct core_fault *error);
    // Opt-in native button caption sizing policy (`LLP 1258.003` D1). Off by default so
    // hostless comparison tests and kernel previews keep exact `64×34 pt` geometry.
    void (*set_native_button_sizing)(void *, bool);
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
    void (*remeasure_text)(void *);
#endif
    bool (*constrain_root)(void *, struct slot_id, struct constraints, struct core_fault *error);
    // Revalidate dirty subtrees and invoke `emit` only for nodes whose settled geometry
    // changed since the previous flush or commit.
    bool (*flush)(void *, const struct text_source *, bool (*)(void *context, struct layout_delta, struct core_fault *error), void *, struct driver_stats *out, struct core_fault *error);
    // Synchronous flush for non-resumable turns (`CoreSession::turn`). Drivers that support
    // full-budget revalidation may override this to avoid per-unit async yields; the default
    // polls `Self::flush` to completion.
    bool (*flush_sync)(void *, const struct text_source *, bool (*)(void *context, struct layout_delta, struct core_fault *error), void *, struct driver_stats *out, struct core_fault *error);
    // Encoded Tier-2 glyph lines (UTF-8 wire payload) for a text box laid out by the inline
    // engine, or `None` for Tier-1 measured leaves and non-text boxes.
    struct slice_option (*glyph_lines)(void *, struct slot_id);
    // Encoded Tier-2 glyph lines with the slot's settled `text-decoration-line` bitmask (`1`
    // = underline, `2` = line-through), which does not trigger layout invalidation and may
    // therefore live only on `CoreSession`.
    struct slice_option (*glyph_lines_styled)(void *, struct slot_id, uint8_t);
    // Update the host font/typography environment revision so cached Tier-2 `PreparedCore`
    // and layout fragments re-measure on Dynamic Type / Bold Text / locale / font changes
    // (`LLP 1186.004` D3).
    void (*set_env_revision)(void *, uint64_t);
    // Exact shrink-wrap width (in 1/64 px) preserving the line count at `max_width` without
    // overflow (`LLP 1186.004` D4), or `None` on Tier-1 drivers / non-text slots.
    struct i32_option (*tight_text_width)(void *, struct slot_id, int32_t, int32_t);
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
    // Whether the last cell measurement confirmed that the caption has no glyph.
    bool (*button_symbol_missing)(void *, struct slot_id);
#endif
};

// Named typography supplies a multiplier, unless a nearer declaration supplies its own
// multiplier, absolute points, or the normal metrics of the face.
enum leading_kind : uint8_t {
    LEADING_KIND_FALLBACK,
    LEADING_KIND_SHORTHAND,
    LEADING_KIND_NUMBER,
    LEADING_KIND_POINTS,
    LEADING_KIND_NORMAL,
    // Room between lines that are `Fallback` without it, or any other kind.
    // `FontStart::leading` holds the multiplier in its high half, zero for the metrics of the
    // face, and the room in 1/64 px in its low half.
    LEADING_KIND_FALLBACK_GAP,
    LEADING_KIND_GAP,
};

// The nearest named style and whether a shorthand supplies its leading or weight.
struct font_start {
    uint16_t weight;
    uint32_t leading;
    bool weight_said;
    enum leading_kind leading_kind;
};

// Inherited presence and values used by the scene’s font and paragraph rows.
struct text_presentation {
    struct text_face face;
    uint8_t presence;
    struct font_start start;
    uint32_t precise_size;
    // The alignment a box computes, authored or not.
    uint8_t alignment;
    uint16_t weight;
};

enum value_display : uint8_t {
    VALUE_DISPLAY_BLOCK,
    VALUE_DISPLAY_FLEX,
    VALUE_DISPLAY_NONE,
    VALUE_DISPLAY_GRID,
};

enum value_flex_direction : uint8_t {
    VALUE_FLEX_DIRECTION_ROW,
    VALUE_FLEX_DIRECTION_COLUMN,
    VALUE_FLEX_DIRECTION_ROW_REVERSE,
    VALUE_FLEX_DIRECTION_COLUMN_REVERSE,
};

enum value_align : uint8_t {
    VALUE_ALIGN_START,
    VALUE_ALIGN_CENTER,
    VALUE_ALIGN_END,
    VALUE_ALIGN_STRETCH,
    VALUE_ALIGN_FLEX_START,
    VALUE_ALIGN_FLEX_END,
    VALUE_ALIGN_BASELINE,
};

struct calc_expr {
    int32_t length;
    int32_t basis_points;
};

struct inset_length {
    int32_t adjustment;
    uint8_t edge;
};

enum value_style_value_kind : uint8_t {
    VALUE_STYLE_VALUE_LENGTH,
    VALUE_STYLE_VALUE_CONTROLLER_MARGIN,
    VALUE_STYLE_VALUE_CONTROLLER_PADDING,
    VALUE_STYLE_VALUE_READABLE_INSET,
    VALUE_STYLE_VALUE_PERCENT,
    VALUE_STYLE_VALUE_AUTO,
    VALUE_STYLE_VALUE_COLOR,
    VALUE_STYLE_VALUE_COLOR_ROLE,
    VALUE_STYLE_VALUE_COLOR_PAIR,
    VALUE_STYLE_VALUE_DISPLAY,
    VALUE_STYLE_VALUE_FLEX_DIRECTION,
    VALUE_STYLE_VALUE_ALIGN,
    VALUE_STYLE_VALUE_DIRECTION,
    VALUE_STYLE_VALUE_CALC,
    VALUE_STYLE_VALUE_KEYWORD,
    VALUE_STYLE_VALUE_SAFE_PADDING,
    VALUE_STYLE_VALUE_SAFE_ADJUSTMENT,
    VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT,
    VALUE_STYLE_VALUE_FACTOR,
    VALUE_STYLE_VALUE_NAMED_FONT,
    VALUE_STYLE_VALUE_CAPPED_FONT,
    VALUE_STYLE_VALUE_HEADING_WEIGHT,
    VALUE_STYLE_VALUE_HAIRLINE,
    VALUE_STYLE_VALUE_OVERLAY_WIDTH,
    VALUE_STYLE_VALUE_GRID_TRACKS,
    VALUE_STYLE_VALUE_INTEGER,
    VALUE_STYLE_VALUE_INSET,
    VALUE_STYLE_VALUE_EM,
    VALUE_STYLE_VALUE_POINTS,
    VALUE_STYLE_VALUE_RATIO,
    VALUE_STYLE_VALUE_AUTO_RATIO,
    VALUE_STYLE_VALUE_MATH,
    VALUE_STYLE_VALUE_MATH_PX,
    VALUE_STYLE_VALUE_REM,
    VALUE_STYLE_VALUE_LENGTH_RAMP,
    VALUE_STYLE_VALUE_GRID_PLACEMENT,
    VALUE_STYLE_VALUE_LANGUAGE,
    VALUE_STYLE_VALUE_MODE_COLOR,
};
struct value_style_value {
    enum value_style_value_kind kind;
    union {
        int32_t length;
        // A grouped list’s first-section or card margin with the column’s unmounted
        // fallback.
        int32_t controller_margin;
        // Outer margin fallback and inner text inset in layout units.
        struct {
            int32_t first;
            int32_t second;
        } controller_padding;
        // The least inset of a row, which the readable margin of its list can widen.
        int32_t readable_inset;
        int32_t percent;
        uint32_t color;
        // One plus the generated host colour-role ordinal.
        uint8_t color_role;
        struct u32_x2 color_pair;
        enum value_display display;
        enum value_flex_direction flex_direction;
        enum value_align align;
        enum value_direction direction;
        struct calc_expr calc;
        uint16_t keyword;
        struct u16_x4 safe_padding;
        // Incoming edge waivers and a signed adjustment passed to children.
        struct {
            uint16_t first;
            struct i16_x4 second;
        } safe_adjustment;
        struct {
            uint16_t first;
            struct i16_x4 second;
        } controller_adjustment;
        uint32_t factor;
        uint16_t named_font;
        // A named size capped in points (positive, finite f32 bits).
        struct {
            uint16_t first;
            uint32_t second;
        } capped_font;
        // A separator painted inside the box without taking space from its children.
        uint32_t overlay_width;
        // A template in the session layout driver’s selected table.
        uint32_t grid_tracks;
        uint32_t integer;
        struct inset_length inset;
        uint32_t em;
        uint32_t points;
        struct u32_x2 ratio;
        struct u32_x2 auto_ratio;
        // A host-interned CSS math or environment expression (`min()`, `max()`,
        // `clamp()`, `env()`).
        uint32_t math;
        // A linked calculation with one finite px input (little-endian f64).
        struct {
            uint16_t first;
            struct u8_x8 second;
        } math_px;
        // Root-font-relative length (`rem`), stored as `f32` bits.
        uint32_t rem;
        // Index into the schema's lengths at each body size.
        uint8_t length_ramp;
        // Packed numeric CSS grid placement `[start, end]`: top 2 bits tag (`0=Auto,
        // 1=Line(i16), 2=Span(u16)`).
        struct u32_x2 grid_placement;
        struct language language;
        // A colour token that a mode changes, as its one-based row in the theme. The flag
        // marks a token that is a platform role in some mode.
        struct {
            uint16_t first;
            bool second;
        } mode_color;
    };
};

struct value_style_value_x2 {
    struct value_style_value at[2];
};

struct value_style_value_x2_x2 {
    struct value_style_value_x2 at[2];
};

struct value_style_value_x4 {
    struct value_style_value at[4];
};

// The line height in points that the system gives the text style that sets the size, as bits.
// Zero without a text style. A column can leave the line to the font, so `FontStart` has no line
// height then. Only `-exact-system` reads it.
struct system_line {
#if EXACT_APPLE
    uint32_t value;
#endif
#if !EXACT_APPLE
    char unused;
#endif
};

struct style_ir_tokens {
    struct u16_value_style_value_option_pair_list *value;
};

struct computed_style {
    struct text_presentation text;
    uint8_t appearance;
    struct value_style_value_x2_x2 limits;
    struct value_style_value width;
    struct value_style_value height;
    struct value_style_value_x4 padding;
    struct value_style_value_x4 margin;
    struct value_style_value_x2 gap;
    uint16_t justify;
    uint16_t align_content;
    uint16_t align_self;
    struct u16_x2 overflow;
    struct value_style_value border;
    struct u8_x4 border_style;
    uint8_t overlay_edges;
    struct u32_x4 border_width;
    // Literal RGBA or a one-based schema ordinal when the text has role ink.
    uint32_t color;
    uint32_t dark;
    // The modes in force on the box, packed as `modes::Modes` says.
    uint8_t mode;
    // The token `color` was read from, one-based, or zero for a colour no mode changes.
    uint16_t ink;
    int32_t font_size;
    enum value_direction direction;
    enum value_display display;
    enum value_flex_direction flex_direction;
    enum value_align align;
    uint16_t wrap;
    bool border_box;
    bool relative;
    uint8_t position;
    // Quantized opacity (`255` = `1.0`).
    uint8_t opacity_u8;
    struct value_style_value_x4 insets;
    uint32_t shrink_bits;
    uint32_t grow_bits;
    struct value_style_value flex_basis;
    uint64_t written;
    uint16_t inherits;
    // Named styles and root-relative lengths read the body even under a fixed font.
    bool named;
    bool inset_hidden;
    struct system_line system_line;
    struct style_ir_tokens tokens;
};

struct eligibility_box_style {
    struct computed_style style;
    bool text;
    bool plain_text;
    bool leaf;
    bool computed_block_offset;
    bool computed_limit;
    // A size, margin, padding or border that can change after mount: a root carrying one
    // cannot be proven to keep the viewport's geometry.
    bool computed_root_edge;
};

struct value_style_value_option {
    bool some;
    struct value_style_value value;
};

struct style_prop_id_value_style_value_option_pair {
    struct style_prop_id first;
    struct value_style_value_option second;
};

struct style_prop_id_value_style_value_option_pair_option {
    bool some;
    struct style_prop_id_value_style_value_option_pair value;
};

struct binding_use {
    struct slice name;
    struct style_prop_id_value_style_value_option_pair_option style;
    // Whether this box, text or paint declaration can change after mount.
    struct bool_option computed;
    bool computed_block_offset;
    bool text;
};

struct box_kind {
    bool text;
    bool button;
    bool control;
    bool field;
    bool image;
    bool metadata;
};

// The facts that later passes can read across nodes. Keep the computed style local to inspection,
// even when a parent follows its children.
struct box_summary {
    enum value_display display;
    uint8_t position;
    uint16_t flags;
};

enum positioned_gap_kind : uint8_t {
    POSITIONED_GAP_PAINT_ORDER,
    POSITIONED_GAP_VIEWPORT_GEOMETRY,
};
// The positioned boxes the scene cannot order. A positioned box paints above the unpositioned
// boxes of its stacking context, and the scene orders a box among its siblings only: under a
// parent that is neither a root nor positioned, a later box outside that parent would paint over
// it.
struct positioned_gap {
    enum positioned_gap_kind kind;
    union {
        struct {
            bool constrained;
        } viewport_geometry;
    };
};

// One viewport segment in CSS points (preserving fractional widths such as `455.5`).
struct segment_rect {
    float x;
    float y;
    float width;
    float height;
};

struct segment_rect_x4 {
    struct segment_rect at[4];
};

// Canonical foldable posture, hinge/crease geometry, and row-major viewport segments (`LLP
// 1245.000` S1, CSS-ENV-1 §2.3).
struct env_viewport_fold {
    // Device posture: `0` = `"continuous"`, `1` = `"folded"`.
    uint8_t posture;
    // `horizontal-viewport-segments`: columns of segments, at least `1`.
    uint8_t cols;
    // `vertical-viewport-segments`: rows of segments, at least `1`.
    uint8_t rows;
    // True when the fold separates content into distinct logical panes (including a
    // zero-width separating crease with `hinge_w == 0.0` or `hinge_h == 0.0`).
    bool separating;
    // Physical vertical hinge leading X coordinate in CSS points (`0.0` when absent).
    float hinge_x;
    // Physical vertical hinge width in CSS points (`0.0` for a zero-width crease or absent).
    float hinge_w;
    // Physical horizontal hinge top Y coordinate in CSS points (`0.0` when absent).
    float hinge_y;
    // Physical horizontal hinge height in CSS points (`0.0` for a zero-width crease or
    // absent).
    float hinge_h;
    // Number of active entries in `segments` (`0` for `1x1`, otherwise `cols * rows <= 4`).
    uint8_t segment_count;
    // Row-major viewport segment rects (`y * cols + x`), valid for `0..segment_count`.
    struct segment_rect_x4 segments;
};

// Host-reported layout region insets matching `kernel_style::Env::regions`: `0 =
// SafeAreaCorners`, `1 = LayoutMargins`, `2 = LayoutMarginsCorners`, `3 = ReadableContent`, `4 =
// ReadableContentCorners`.
//
// When `present == false`, every region resolves against `safe_area`.
struct layout_regions {
    bool present;
    struct f32_x4_x5 edges;
};

// Session-owned document layout environment in CSS points (`LLP 1245.000` S1).
//
// Stored strictly behind opt-in `Option<Box<...>>` pointers on `LayoutSeam` so
// `size_of::<LayoutSeam>() <= 96` and `apps/hello` pays `+0 B`.
struct env_layout_env {
    // `[top, right, bottom, left]` safe-area insets in CSS points.
    struct f32_x4 safe_area;
    // `[width, height]` layout viewport in CSS points.
    struct f32_x2 viewport;
    // Optional platform layout regions (falling back to `safe_area` when `!present`).
    struct layout_regions regions;
    // Canonical foldable posture, hinge/crease geometry, and segment grid.
    struct env_viewport_fold fold;
    // Software keyboard occlusion height in CSS points (`0.0` when hidden).
    float keyboard_height;
    // Distance from the placed document bottom to the host bottom, in points.
    float keyboard_gap;
    // Independent document edges in top, right, bottom, left order.
    struct f32_x4_option window_content;
    struct f32_x4_option screen;
    // `[x, y, width, height]` of the title-bar area beside the window controls, `None` where
    // the host reports none and every `env(titlebar-area-*)` is undefined.
    struct f32_x4_option titlebar_area;
};

struct font_calculation {
    float points;
    bool reads_root;
    bool reads_parent;
    bool reads_viewport;
};

struct font_calculation_option;
struct font_calculator {
    struct font_calculation_option (*call)(uint32_t, double, struct f32_x2, float, float);
};

struct font_calculator_f32_x2_pair {
    struct font_calculator first;
    struct f32_x2 second;
};

struct font_calculator_f32_x2_pair_option {
    bool some;
    struct font_calculator_f32_x2_pair value;
};

// A session’s environment samples and the boxes whose computed styles read them.
struct insets {
    struct font_calculator_f32_x2_pair_option font;
    struct i32_x4 values;
    struct env_layout_env env;
    struct insets_readers *readers;
};

// Hidden boxes skip physical edges until shown. Their fonts can still be inherited.
struct insets_readers {
    void *self;
    // Subscribe a box to the edges its new style reads and unsubscribe it from those it no
    // longer reads, entered in the turn's journal first.
    bool (*mark)(void *, struct slot_id, const struct computed_style *, const struct computed_style *, struct txn_journal *, struct core_fault *error);
    // Move a box's subscriptions from the edges in `before` to those in `after`: a mark, or
    // the undo of one.
    void (*restore)(void *, struct slot_id, uint8_t, uint8_t);
    // The boxes that read any edge in `edges`, each once, in slot order.
    bool (*reading)(void *, uint8_t, struct slot_id_list *out, struct core_fault *error);
};

struct slot_id_set {
    struct slot_id *at;
    uint32_t count, room;
};

struct slot_id_set_x6 {
    struct slot_id_set at[6];
};

struct subscribed {
    struct slot_id_set_x6 value;
};

// A committed scroll container's inner clip and furthest offsets in pixels.
struct scroll_port {
    float left;
    float top;
    float width;
    float height;
    double horizontal_maximum;
    double maximum;
    // Resolved physical padding in top, right, bottom, left order.
    struct f32_x4 padding;
};

// Point-space frame and first baseline. Retained for scene wire compatibility; the delegated 1/64
// px solvers always emit exact grid frames (`None`).
struct point_frame {
    struct u32_x4 first;
    uint32_t second;
};

struct point_frame_option {
    bool some;
    struct point_frame value;
};

struct layout_output {
    struct point_frame_option precise;
#if EXACT_TYPOGRAPHY
    uint32_t content_baseline;
#endif
    // Its `order` in paint, outside the layout wire format. A changed `order` can move
    // nothing and still change which of two overlapping items is on top.
    int32_t order;
    // The box's mode, outside the layout wire format: its paint can read it.
    uint8_t mode;
    // Zero until a dial of the design changes the box's paint, and another value after each
    // change, outside the layout wire format.
    uint8_t dial;
    struct text_presentation text;
    uint8_t appearance;
    bool relative;
    struct slot_id_option parent;
    struct layout_seam_rect rect;
    int32_t baseline;
    uint32_t color;
    uint32_t dark;
    int32_t font_size;
    enum value_direction direction;
    enum value_display display;
};

// A border as a host paints it, a side at a time from the top.
struct border_paint {
    // Each side's painted width as bits, zero where it is not painted.
    struct u32_x4 widths;
    // Each painted side's light and dark colour.
    struct u32_u32_pair_x4 colours;
    // The painted sides whose colour is a role, which a scene row cannot carry.
    uint8_t roles;
};

// What a host is given beside a node's layout where the node has it, held apart from the record
// so that a node with neither pays nothing (`1190/quiet-head`).
struct extended {
    // Body size in binary32 bits for a root-relative paint, or zero without one.
    uint32_t paint_body;
    // The border a host paints, resolved to the widths and colours a paint is built from,
    // which can differ where the layout units do not.
    struct border_paint border;
    struct scroll_bounds bounds;
    struct typography_rows typography;
    struct bool_option interactive;
#if EXACT_TYPOGRAPHY
    // Native decoration propagated through ancestors, kept beside the authored wire row.
    uint8_t decoration;
#endif
    // Snap type in bits 0–2, stop in bit 3 and alignment in bits 4–7.
    uint8_t snap;
    // Keep scroll presence and indicator policy in their wire bits. This leaves room for a
    // frozen root size without growing the stored extension.
    uint8_t edge_flags;
};

// One styled run inside a multi-run Tier-1 `TextRequest` (LLP 1186.005 D1).
struct text_run_span {
    struct slice text;
    float size;
    uint16_t weight;
    struct text_face face;
    struct f32_option leading;
    float letter_spacing;
    // Optional packed `0xRRGGBBAA` ink color (`0` = inherit paragraph ink).
    uint32_t color_rgba;
    // Optional decoration bitmask (`1` = underline, `2` = line-through).
    uint8_t decorations;
    struct language language;
};

struct i32_font_start_pair {
    int32_t first;
    struct font_start second;
};

// Owned styled run stored on a multi-run Tier-1 measured leaf (LLP 1186.005 D1).
struct owned_text_run {
    // Resolved wire code, before the paragraph chooses where to wrap.
    uint8_t whitespace;
    struct slice text;
    float size;
    uint16_t weight;
    struct text_face face;
    struct f32_option leading;
    float letter_spacing;
    uint8_t overflow_wrap;
    // Optional packed `0xRRGGBBAA` ink color (`0` = inherit paragraph ink).
    uint32_t color_rgba;
    // Optional decoration bitmask (`1` = underline, `2` = line-through).
    uint8_t decorations;
    struct language language;
    // Points before and after the text, which the padding of the elements around it adds.
    struct f32_x2 room;
    // The size in 1/64 px and the line height it was authored with, for a paragraph that
    // shrinks.
    struct i32_font_start_pair own;
};

struct text_run_span_list {
    struct text_run_span *at;
    uint32_t count, room;
};

// What a point-space host measures: the text, its resolved style and the offered width, infinite
// for an unwrapped measurement. When `runs` is non-empty, each entry carries an inline run's text
// and style override over the paragraph defaults.
struct text_request {
    struct slice text;
    struct text_run_span_list runs;
    float size;
    uint16_t weight;
    enum value_direction direction;
    // One plus the format-6 text alignment, or zero for the initial value.
    uint8_t alignment;
    bool field;
    bool single_line_field;
    // A field or text area on AppKit that does not have the system's border.
    bool bare_field;
    bool markdown;
    uint8_t white_space;
    uint8_t text_overflow;
    struct text_face face;
    struct typography_rows typography;
    struct f32_option leading;
    float width;
    bool min_content;
};

struct platform_text {
    struct f32_x3 (*value)(void *context, const struct text_request *);
    void *value_context;
};

// A text's length as `white-space: nowrap` joins it into one line: each run of spaces, tabs and
// line breaks is one space, and white space at the line's ends is dropped. Text can be pushed in
// parts split at character boundaries.
struct collapsed {
    size_t chars;
    size_t words;
    bool in_word;
};

// The grid's lines at one offered width: each line is `advance` per character, wrapped at `wrap`
// characters, and clamped to the typography's line count.
struct grid_lines {
    int32_t font_size;
    int32_t advance;
    int32_t width;
    struct size_option wrap;
    bool nowrap;
    uint32_t clamp;
    size_t widest;
    size_t lines;
};

struct slot_id_i32_x2_pair_list {
    struct slot_id_i32_x2_pair *at;
    uint32_t count, room;
};

// The runs of a paragraph, and the text and the room beside it that each belongs to.
struct runs_runs {
    struct owned_text_run_list list;
    struct slot_id_i32_x2_pair_list rooms;
};

struct computed_style_list {
    struct computed_style *at;
    uint32_t count, room;
};

enum stored_style_kind : uint8_t {
    STORED_STYLE_LOCAL,
    STORED_STYLE_DRIVER,
};
// Each pool entry owns a fallibly allocated value or shares the driver's immutable copy. The
// driver can omit paint fields, so compare the entire style first.
struct stored_style {
    enum stored_style_kind kind;
    union {
        struct computed_style_list local;
        struct computed_style *driver;
    };
};

enum inline_changes_kind : uint8_t {
    INLINE_CHANGES_CLEAN,
    INLINE_CHANGES_OFFSETS,
    INLINE_CHANGES_CASCADE,
};
// Only replacing a winning inline pixel length by another preserves the cascade, including its
// authored bits and inheritance subscriptions.
struct inline_changes {
    enum inline_changes_kind kind;
    union {
        uint8_t offsets;
    };
};

enum host_text_kind : uint8_t {
    HOST_TEXT_PLATFORM,
    HOST_TEXT_CUSTOM,
};
struct host_text {
    enum host_text_kind kind;
    union {
        struct {
            struct platform_text name;
#if EXACT_APPLE
            // The display's pixels to a point.
            float *values;
#endif
        } platform;
        struct text_measurer *custom;
    };
};

// Host measurements shared by the session's layout leaves.
struct text_source {
    struct host_text *host;
#if EXACT_BUTTON_METRICS
    struct button_metrics *buttons;
#endif
#if EXACT_SWITCH_CONTROL
    // The size of the host's switch, or 0 for the size of the control table.
    struct i32_x2 switch_size;
#endif
#if EXACT_HOST_APPKIT && EXACT_SELECT_CONTROL
    struct body_font popup_font;
#endif
};

// The text source and per-session layout driver owned by `CoreSession`.
struct layout_links {
    struct text_source text;
    struct border_paint (*borders)(const struct computed_style *);
    struct layout_driver *driver;
    struct pending_step_list *retiring;
};

struct env_layout_env_option {
    bool some;
    struct env_layout_env value;
};

// A session's column of the kernel text-style table, in the table's declared order, and the
// reader of the named styles' rows where the session's links hold one.
struct font_column {
    uint8_t first;
    const struct named_named *second;
};

// Inputs consumed when booting a fresh layout session.
struct session_inputs {
#if EXACT_MARKDOWN_RUNS
    struct owned_text_run_list (*markdown_runs)(void *context, struct slice, const struct computed_style *, const struct atom_source *);
    void *markdown_runs_context;
#endif
    // Host dimensions before rounding the layout constraints.
    struct f32_x2_option viewport_points;
    struct i32_x4 insets;
    // Optional full document layout environment for boot (`LLP 1245.000` S1).
    struct env_layout_env_option layout_env;
    // Preferences for the first exactViewport record, independent of geometry.
    uint32_t viewport_preferences;
    uint64_t id;
    struct f32_x3 (*measure)(void *context, const struct text_request *);
    void *measure_context;
#if EXACT_BUTTON_METRICS
    struct button_metrics *buttons;
#endif
#if EXACT_SWITCH_CONTROL
    struct i32_x2_option switch_size;
#endif
    struct font_column column;
    struct body_font body;
    struct border_grid_option border_grid;
#if EXACT_APPLE
    // The display's pixels to a point. A window can move to another display.
    float *pixels;
#endif
    struct layout_driver *(*driver)(void);
    // Opt-in native button caption sizing policy (`LLP 1258.003` D1).
    bool native_button_sizing;
#if EXACT_TIER2_TEXT
    struct layout_driver *driver_instance;
    bool (*shaper_attach)(void *context, struct layout_driver *, struct layout_driver **out, struct slice *error);
    void *shaper_attach_context;
#endif
};

// The role a live element must have when a dialog command settles.
enum dialog_target : uint8_t {
    DIALOG_TARGET_MODAL,
    DIALOG_TARGET_POPOVER,
    DIALOG_TARGET_ANCHOR,
};

struct slot_id_u64_pair_list {
    struct slot_id_u64_pair *at;
    uint32_t count, room;
};

struct slot_id_scene_delta_text_map {
    struct slot_id_scene_delta_text_map_entry *at;
    uint32_t count, room;
};

struct slot_id_u32_map {
    struct slot_id_u32_map_entry *at;
    uint32_t count, room;
};

// Mounted and staged navigation-split sites inspected pre-flush (`LLP 1212.003` D1).
struct split_sites {
    // `(slot, visit_id)` for every mounted or staged node with a numeric `NavigationKey`.
    struct slot_id_u64_pair_list keyed;
    // The presentation of each of these nodes that has one.
    struct slot_id_scene_delta_text_map presentations;
    // Every mounted or staged node carrying `navigationSplit="placeholder"`.
    struct slot_id_list placeholders;
    // The width that each of these nodes asks for in `navigationSplit`, or 0 for "collapsed".
    struct slot_id_u32_map widths;
    // Every mounted or staged node carrying `NavigationBack`.
    struct slot_id_list outlets;
};

enum core_verdict_kind : uint8_t {
    CORE_VERDICT_DOOR,
    CORE_VERDICT_RESOURCE_EXHAUSTED,
    CORE_VERDICT_REFUSED,
};
struct core_verdict {
    enum core_verdict_kind kind;
    union {
        enum door_verdict door;
        struct refusal_cause refused;
    };
};

struct meta_x64_box_list {
    struct meta_x64 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_meta {
    struct meta_x64_box_list pages;
};

struct frozen {
    uint64_t epoch;
    uint32_t first_plus_one;
    uint32_t last;
};

struct frozen_option {
    bool some;
    struct frozen value;
};

struct slot_allocator {
    struct heads heads;
    struct core_slot_pages_meta rows;
    struct frozen_option frozen;
    struct removed_pages_x1 *removed;
};

struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list {
    struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option {
    struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list pages;
};

struct paged_column_scene_delta_text_properties_properties_pair {
    struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option rows;
};

struct property_storage {
    bool pool;
};

struct positions_option {
    bool some;
    struct positions value;
};

struct scene_delta_link_text_node {
    struct scene_delta_page_text_node *page;
    uint32_t len;
    uint32_t shift;
};

struct scene_delta_link_text_node_option {
    bool some;
    struct scene_delta_link_text_node value;
};

struct scene_delta_tree_text_node {
    struct scene_delta_link_text_node_option root;
};

// Persistent paged bitmaps of slots, one for each kind of `Members`, backed by fallible `Pool`s.
// A set has a directory from its first member on. Cloning retains only the root handle (zero heap
// allocations).
struct node_sets {
    struct dir *root;
};

struct node_sets_option {
    bool some;
    struct node_sets value;
};

struct reader_projection {
#if EXACT_POSITIONS
    struct positions_option positions;
#endif
    uint64_t epoch;
    struct scene_delta_tree_text_node nodes;
    struct node_sets_option sets;
    struct directory_directory_child_order orders;
    // The border paint and scroll bounds of each node whose record has either.
    struct directory_directory_extended extended;
    // Reverse lookup from mount-time host number (> SLOT_LIMIT) to live SlotId.
    struct directory_directory_slot_id numbers;
};

struct scene_delta_link_edit_record {
    struct scene_delta_page_edit_record *page;
    uint32_t len;
    uint32_t shift;
};

struct scene_delta_link_edit_record_option {
    bool some;
    struct scene_delta_link_edit_record value;
};

struct scene_delta_tree_edit_record {
    struct scene_delta_link_edit_record_option root;
};

struct scene_delta_link_pending_splices {
    struct scene_delta_page_pending_splices *page;
    uint32_t len;
    uint32_t shift;
};

struct scene_delta_link_pending_splices_option {
    bool some;
    struct scene_delta_link_pending_splices value;
};

struct scene_delta_tree_pending_splices {
    struct scene_delta_link_pending_splices_option root;
};

struct scene_delta_tree_pending_splices_option {
    bool some;
    struct scene_delta_tree_pending_splices value;
};

struct scene_delta_pending {
#if EXACT_POSITIONS
    struct positions_option positions;
#endif
    uint32_t updates;
    // XOR of the updated slots, naming the remaining original when only one stands.
    uint32_t updated_slots;
    struct scene_delta_tree_edit_record edits;
    struct scene_delta_tree_pending_splices_option children;
    size_t bytes;
};

struct scene_delta_scene {
    struct reader_projection reader;
    uint64_t acked;
    struct u64_option flight;
    struct scene_delta_pending pending;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_u32_size_pair_option {
    struct u32_size_pair_option_x64_box_list pages;
};

struct paged_column_size {
    struct core_slot_pages_u32_size_pair_option rows;
};

// The counters a session keeps, written through a shared reference so that a publisher reading
// the session can count its own loops.
struct table_work_table_work {
    char unused;
};

struct core_session {
    struct keyed_collections keyed;
    struct layout_seam layout;
    struct layout_links layout_links;
    // The box refused in the last refused turn, if memory allows. Its row outlives the
    // rollback.
    struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 *refused_box;
    struct demand_graph demand;
    struct demand_turn evaluation;
    struct completion_door door;
    struct slot_allocator arena;
    struct paged_column_scene_delta_text_properties_properties_pair nodes;
    struct property_storage properties;
    struct scene_delta_scene scene;
    struct turn_scratch scratch;
    // An offset in scratch.writes, or REMOVED_TEXT for an unmounted slot.
    struct paged_column_size staged_text;
    struct pre_admission_reserve protocol;
    // Number of outcomes through the last refusal, or zero.
    size_t refusal_end;
    size_t settled_records;
    struct u64_list effects;
    struct capability_record_list timers;
    struct journal_limits limits;
    struct table_work_table_work table;
    // The text bindings defined on each node, by the node's bits (`1190/binding-lifetime`).
    struct directory_directory_demand_cell_id_list text_bindings;
};

enum time_write_kind : uint8_t {
    TIME_WRITE_TAG,
    TIME_WRITE_DATETIME,
    TIME_WRITE_START,
    TIME_WRITE_END,
    TIME_WRITE_FORMAT,
    TIME_WRITE_REMOVED,
};
// Staged write of a live-time property or node removal within an open turn.
struct time_write {
    enum time_write_kind kind;
    union {
        struct slice_option tag;
        struct f64_option datetime;
        struct f64_option start;
        struct f64_option end;
        struct slice_option format;
    };
};

struct core_fault_option {
    bool some;
    struct core_fault value;
};

struct slot_id_inline_changes_u8_triple {
    struct slot_id first;
    struct inline_changes second;
    uint8_t third;
};

struct slot_id_inline_changes_u8_triple_option {
    bool some;
    struct slot_id_inline_changes_u8_triple value;
};

// Action reads observe the committed reader for the entire callback.
struct core_turn {
    struct core_session *session;
    struct literal_baked *baked;
    struct core_fault_option fault;
    struct slot_id_inline_changes_u8_triple_option style_run;
};

struct order_tree_counts {
    uint32_t logical_count;
    uint32_t rendered_count;
};

// A descent from the root to a row: each block with the entry taken in it, the last the row's
// leaf, and the widths of every entry before the row. An order of 2^32 rows whose blocks hold at
// least `MIN` entries is at most eight blocks deep.
struct order_tree_path {
    struct u64_size_pair_x9 blocks;
    size_t depth;
    struct order_tree_counts before;
};

enum order_tree_target_kind : uint8_t {
    ORDER_TREE_TARGET_CHILD,
    ORDER_TREE_TARGET_ROW,
};
struct order_tree_target {
    enum order_tree_target_kind kind;
    union {
        uint64_t child;
        struct slot_id row;
    };
};

struct order_tree_entry {
    struct order_tree_target target;
    struct order_tree_counts counts;
};

struct order_tree_entry_list {
    struct order_tree_entry *at;
    uint32_t count, room;
};

struct order_tree_block {
    struct u64_option parent;
    struct order_tree_entry_list entries;
};

struct storage_storage {
    struct storage_arena *arena;
    size_t root;
};

struct b_tree {
    struct storage_storage storage;
    uint64_t root;
    uint64_t next;
    struct order_tree_counts counts;
};

struct order_tree_tree_cursor {
    const struct b_tree *tree;
    struct size_x9 blocks;
    struct u8_x9 positions;
    size_t depth;
    size_t remaining;
};

enum cursor_kind_kind : uint8_t {
    CURSOR_KIND_SLICE,
    CURSOR_KIND_TREE,
};
struct cursor_kind {
    enum cursor_kind_kind kind;
    union {
        struct slot_id_u32_pair_list slice;
        struct order_tree_tree_cursor tree;
    };
};

struct order_cursor {
    struct cursor_kind kind;
};

enum core_storage_node_kind : uint8_t {
    CORE_STORAGE_NODE_FREE,
    CORE_STORAGE_NODE_FORK,
    CORE_STORAGE_NODE_BLOCK,
    CORE_STORAGE_NODE_LOCATION,
};
struct core_storage_node {
    enum core_storage_node_kind kind;
    union {
        struct {
            uint64_t bit;
            struct size_x2 children;
        } fork;
        struct {
            uint64_t first;
            struct order_tree_block second;
        } block;
        struct {
            uint32_t first;
            uint64_t second;
        } location;
    };
};

struct storage_slot {
    size_t owners;
    struct core_storage_node node;
};

struct storage_slot_list {
    struct storage_slot *at;
    uint32_t count, room;
};

struct core_storage_pages_list {
    struct core_storage_pages *at;
    uint32_t count, room;
};

enum core_storage_pages_kind : uint8_t {
    CORE_STORAGE_PAGES_EMPTY,
    CORE_STORAGE_PAGES_LEAF,
    CORE_STORAGE_PAGES_BRANCH,
};
struct core_storage_pages {
    enum core_storage_pages_kind kind;
    union {
        struct {
            uint64_t used;
            struct storage_slot_list slots;
        } leaf;
        struct {
            uint16_t full;
            struct core_storage_pages_list children;
        } branch;
    };
};

struct storage_arena {
    struct storage_slot first;
    struct core_storage_pages pages;
    uint32_t levels;
};

enum storage_link_kind : uint8_t {
    STORAGE_LINK_ROOT,
    STORAGE_LINK_CHILD,
};
struct storage_link {
    enum storage_link_kind kind;
    union {
        struct {
            size_t first;
            size_t second;
        } child;
    };
};

// A fork passed on the way to a key: its place, its bit, the side taken and whether this writer
// alone holds it.
struct passed {
    uint32_t fork;
    uint8_t bit;
    bool side;
    bool owned;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_slice_slot_id {
    struct ordered_node *root;
    size_t len;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_slot_id_live_node {
    struct ordered_node *root;
    size_t len;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_slice_size {
    struct ordered_node *root;
    size_t len;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_size_ordered_ordered_slice_unit {
    struct ordered_node *root;
    size_t len;
};

// Keys in order, each with one value. Keys and values are cloned when a write copies the node
// that holds them, so both should be cheap to clone (`Rc<str>`, a count, an `Rc`).
struct ordered_ordered_slice_unit {
    struct ordered_node *root;
    size_t len;
};

struct layout_output_option {
    bool some;
    struct layout_output value;
};

struct text_node {
    // Presentation generation of this mount, independent of slot quarantine.
    uint32_t mount_generation;
    // Host node number assigned at mount time, deterministic across replay.
    uint32_t number;
    struct slot_id id;
    struct scene_delta_text text;
    struct properties_properties properties;
    struct layout_output_option layout;
};

struct scene_delta_link_text_node_option_x16 {
    struct scene_delta_link_text_node_option at[16];
};

struct text_node_shared_x16 {
    struct text_node *at[16];
};

enum scene_delta_page_text_node_kind : uint8_t {
    SCENE_DELTA_PAGE_TEXT_NODE_BRANCH,
    SCENE_DELTA_PAGE_TEXT_NODE_LEAF,
};
struct scene_delta_page_text_node {
    enum scene_delta_page_text_node_kind kind;
    union {
        struct scene_delta_link_text_node_option_x16 branch;
        struct {
            uint16_t occupied;
            struct text_node_shared_x16 rows;
        } leaf;
    };
};

struct scene_delta_link_edit_record_option_x16 {
    struct scene_delta_link_edit_record_option at[16];
};

struct edit_record_shared_x16 {
    struct edit_record *at[16];
};

enum scene_delta_page_edit_record_kind : uint8_t {
    SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH,
    SCENE_DELTA_PAGE_EDIT_RECORD_LEAF,
};
struct scene_delta_page_edit_record {
    enum scene_delta_page_edit_record_kind kind;
    union {
        struct scene_delta_link_edit_record_option_x16 branch;
        struct {
            uint16_t occupied;
            struct edit_record_shared_x16 rows;
        } leaf;
    };
};

struct scene_delta_link_pending_splices_option_x16 {
    struct scene_delta_link_pending_splices_option at[16];
};

struct pending_splices_shared_x16 {
    struct pending_splices *at[16];
};

enum scene_delta_page_pending_splices_kind : uint8_t {
    SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH,
    SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF,
};
struct scene_delta_page_pending_splices {
    enum scene_delta_page_pending_splices_kind kind;
    union {
        struct scene_delta_link_pending_splices_option_x16 branch;
        struct {
            uint16_t occupied;
            struct pending_splices_shared_x16 rows;
        } leaf;
    };
};

enum text_query_kind : uint8_t {
    TEXT_QUERY_TEXT,
    TEXT_QUERY_FIELD,
};
struct text_query {
    enum text_query_kind kind;
    union {
        struct {
            struct slice_option mask;
        } field;
    };
};

enum stored_edit_kind : uint8_t {
    STORED_EDIT_CREATED,
    STORED_EDIT_UPDATED,
    STORED_EDIT_REMOVED,
};
struct stored_edit {
    enum stored_edit_kind kind;
    union {
        struct text_node *created;
        struct text_node *updated;
        struct slot_id removed;
    };
};

struct scene_base {
    uint64_t acknowledged;
    struct u64_option frozen;
    uint64_t head;
};

enum splice_edit_kind : uint8_t {
    SPLICE_EDIT_REQUIRE,
    SPLICE_EDIT_REPLACE,
    SPLICE_EDIT_MOVE,
};
struct splice_edit {
    enum splice_edit_kind kind;
    union {
        struct {
            uint32_t index;
            struct slot_id handle;
        } require;
        struct {
            uint32_t index;
            uint32_t remove;
            struct slot_id_list insert;
        } replace;
        struct {
            uint32_t index;
            uint32_t count;
            uint32_t dest_after_removal;
        } move;
    };
};

struct splice_edit_list {
    struct splice_edit *at;
    uint32_t count, room;
};

enum staged_edits_kind : uint8_t {
    STAGED_EDITS_ONE,
    STAGED_EDITS_MANY,
};
struct staged_edits {
    enum staged_edits_kind kind;
    union {
        struct splice_edit one;
        struct splice_edit_list many;
    };
};

struct splice_batch {
    struct scene_base base;
    struct slot_id parent;
    struct staged_edits edits;
};

struct edit_record {
    // Retained only while this update can still compose with a later turn. Freezing releases
    // it before the revision leaves the session.
    struct text_node *original;
    struct stored_edit edit;
    bool directed;
    bool promoted;
    // Which of a border, scroll bounds and typography follow the record's layout, and in
    // `EditRecord::ORIGINAL` whether the row the pending delta began from had any.
    uint8_t extended;
};

struct text_node_list {
    struct text_node *at;
    uint32_t count, room;
};

struct scene_delta_moved_list {
    struct scene_delta_moved *at;
    uint32_t count, room;
};

// What `crate::CoreSession::pending_change` reads of the pending delta.
struct pending_change {
    struct text_node_list updated;
    struct slot_id_list created;
    struct slot_id_list removed;
    struct slot_id_list parents;
    // The rows that `crate::CoreSession::pending_change_moving` keeps out of `updated`.
    struct scene_delta_moved_list moved;
};

// A row whose only change is one style's pair of numbers.
struct scene_delta_moved {
    struct slot_id id;
    // The node number of the row.
    uint32_t number;
    struct u32_x2 from;
    struct u32_x2 to;
};

enum pending_item_kind : uint8_t {
    PENDING_ITEM_UPDATED,
    PENDING_ITEM_CREATED,
    PENDING_ITEM_REMOVED,
    PENDING_ITEM_PARENT,
};
// Borrowed view of one directed pending edit or changed parent for read-only inspection.
struct pending_item {
    enum pending_item_kind kind;
    union {
        const struct text_node *updated;
        const struct text_node *created;
        struct slot_id removed;
        struct slot_id parent;
    };
};

struct directed_page {
    struct u64_x64 words;
    uint16_t count;
};

// The nodes that a set names.
enum directed_members : uint8_t {
    // A node with a parent.
    DIRECTED_MEMBERS_DIRECTED,
    // A node that `Properties::navigates` accepts.
    DIRECTED_MEMBERS_PANE,
    // A node with an `id`, which a command can name.
    DIRECTED_MEMBERS_NAMED,
};

struct directed_page_shared_x16 {
    struct directed_page *at[16];
};

struct dir_shared_x2 {
    struct dir *at[2];
};

struct dir {
    struct directed_page_shared_x16 pages;
    // In the root, which is the directory of the directed slots, those of the other sets.
    struct dir_shared_x2 others;
};

struct scene_delta_page_edit_record_shared_size_pair {
    struct scene_delta_page_edit_record *first;
    size_t second;
};

struct scene_delta_page_edit_record_shared_size_pair_option {
    bool some;
    struct scene_delta_page_edit_record_shared_size_pair value;
};

struct scene_delta_page_edit_record_shared_size_pair_option_x4 {
    struct scene_delta_page_edit_record_shared_size_pair_option at[4];
};

struct encode_tree_cursor_edit_record {
    const struct scene_delta_tree_edit_record *tree;
    struct scene_delta_page_edit_record_shared_size_pair_option_x4 stack;
    size_t depth;
};

struct scene_delta_page_pending_splices_shared_size_pair {
    struct scene_delta_page_pending_splices *first;
    size_t second;
};

struct scene_delta_page_pending_splices_shared_size_pair_option {
    bool some;
    struct scene_delta_page_pending_splices_shared_size_pair value;
};

struct scene_delta_page_pending_splices_shared_size_pair_option_x4 {
    struct scene_delta_page_pending_splices_shared_size_pair_option at[4];
};

struct encode_tree_cursor_pending_splices {
    const struct scene_delta_tree_pending_splices *tree;
    struct scene_delta_page_pending_splices_shared_size_pair_option_x4 stack;
    size_t depth;
};

enum columns_value_kind : uint8_t {
    COLUMNS_VALUE_STR,
    COLUMNS_VALUE_BOOL,
    COLUMNS_VALUE_INT,
    COLUMNS_VALUE_FLOAT,
};
// One column's value. A float is its bits, so that a set compares exactly.
struct columns_value {
    enum columns_value_kind kind;
    union {
        struct scene_delta_text str;
        bool bool_;
        int64_t int_;
        uint64_t float_;
    };
};

struct u16_columns_value_pair_list;
struct set;
// One node's columns behind an erased pointer: what a product without the link holds of a set is
// a pointer it never follows.
struct set {
    void *self;
    // Each column's ordinal and value, in ordinal order.
    struct u16_columns_value_pair_list (*rows)(void *);
    const struct columns_value *(*get)(void *, uint16_t);
    bool (*same)(void *, struct set *);
    // The bytes `Set::encode` appends.
    size_t (*bytes)(void *);
    // The count, then each column's ordinal, kind and value, little-endian.
    void (*encode)(void *, struct u8_list *);
};

struct u16_columns_value_pair_list {
    struct u16_columns_value_pair *at;
    uint32_t count, room;
};

struct core_columns_rows {
    struct u16_columns_value_pair_list value;
};

struct columns_value_option {
    bool some;
    struct columns_value value;
};

// One staged write of a column, erased in the write that holds it: the link that wrote it, the
// column, its value or none, and its journal line where it is cleared because its value was of
// another kind. A write is no larger than it is without the columns, and a product without them
// holds none of a staged write's code.
struct columns_staged {
    const struct columns_link *link;
    uint16_t column;
    struct columns_value_option value;
    bool refused;
};

struct columns_carried {
    struct set *value;
};

struct columns_link;
struct operand;
// The entries a product with a carried column runs. A session holds no link: each write of a
// column names it. A committed section retains only its immutable set.
struct columns_link {
    // The value a column of `kind` holds for an evaluated operand, by the current engine's
    // rule for a property of that kind; any other operand is a type mismatch, which unsets
    // the column as the current engine unsets the property.
    bool (*value)(const struct columns_link *, enum columns_kind, struct operand, bool (*)(void *context, struct slice, struct scene_delta_text *out, struct core_fault *error), void *, struct columns_value *out, struct core_fault *error);
    // The node's next set, in place: `column` set to the value, or cleared.
    bool (*write)(struct set **, uint16_t, const struct columns_value *, struct core_fault *error);
    // A number as a string property shows it.
    void (*number)(double, struct builder *);
    // The journal line for a column given a value of another kind, which the plan's link
    // words with the property's name.
    struct slice (*line)(uint16_t);
    // That line for each column an open turn's writes cleared for such a value.
    void (*lines)(const struct core_turn *, struct slice_list *);
};

struct host_publication {
    bool dirty;
    bool offset_only;
    bool route;
#if EXACT_TIER2_TEXT
    bool force_whole;
#endif
    struct u64_u64_pair_option flight;
    struct u64_option recovery;
    uint64_t acknowledged;
};

struct string_property_scene_delta_text_pair {
    enum string_property first;
    struct scene_delta_text second;
};

struct string_property_scene_delta_text_pair_list {
    struct string_property_scene_delta_text_pair *at;
    uint32_t count, room;
};

enum strings_kind : uint8_t {
    STRINGS_EMPTY,
    STRINGS_ONE,
    STRINGS_MANY,
};
struct strings {
    enum strings_kind kind;
    union {
        struct string_property_scene_delta_text_pair one;
        struct string_property_scene_delta_text_pair_list many;
    };
};

// A node's own fields: the record a node holds when its plan sets a property with a field of its
// own. It has no member for carried columns.
struct properties_fields {
    struct u32_option role;
    struct u32_option level;
    struct strings strings;
};

struct core_styles_retained;
struct u16_columns_value_ref_pair_option;
// A change to an optional wire section. Only its writer links its representation.
struct properties_change {
    void *self;
    bool (*apply)(void *, struct core_styles_retained *, struct core_fault *error);
    struct slice_option (*refused)(void *);
    struct u16_columns_value_ref_pair_option (*column)(void *);
};

struct u64_properties_properties_pair {
    uint64_t first;
    struct properties_properties second;
};

struct u64_properties_properties_pair_option {
    bool some;
    struct u64_properties_properties_pair value;
};

struct u64_properties_properties_pair_option_x2 {
    struct u64_properties_properties_pair_option at[2];
};

struct u64_properties_properties_pair_option_x2_x32 {
    struct u64_properties_properties_pair_option_x2 at[32];
};

struct recent_properties_properties {
    struct u64_properties_properties_pair_option_x2_x32 value;
};

struct u64_styles_part_mut_pair {
    uint64_t first;
    struct styles_part *second;
};

struct u64_styles_part_mut_pair_option {
    bool some;
    struct u64_styles_part_mut_pair value;
};

struct u64_styles_part_mut_pair_option_x2 {
    struct u64_styles_part_mut_pair_option at[2];
};

struct u64_styles_part_mut_pair_option_x2_x32 {
    struct u64_styles_part_mut_pair_option_x2 at[32];
};

struct recent_styles_part_mut {
    struct u64_styles_part_mut_pair_option_x2_x32 value;
};

struct recent_properties {
    struct recent_properties_properties slots;
    struct recent_styles_part_mut parts;
};

enum operand_kind : uint8_t {
    OPERAND_TEXT,
    OPERAND_BOOL,
    OPERAND_LEVEL,
    OPERAND_NUMBER,
    OPERAND_OTHER,
};
// The evaluated operand of a published field. An absent operand clears it.
struct operand {
    enum operand_kind kind;
    union {
        struct slice text;
        bool bool_;
        uint32_t level;
        double number;
    };
};

// The resolved typography of one text row in point units.
struct properties_typography {
    struct f32_option font;
    struct u32_x2_option color;
    uint32_t weight;
    uint32_t own_weight;
    uint32_t alignment;
    uint32_t direction;
    float baseline;
    float line_height;
    bool has_line_height;
#if EXACT_TYPOGRAPHY
    struct text_face face;
#endif
};

struct properties_typography_option {
    bool some;
    struct properties_typography value;
};

// Authored fields interpreted on a displayed text or input node.
struct display_fields {
    struct properties_typography_option typography;
    struct u32_option role;
    struct u32_f32_u32_triple_option heading;
    struct slice_option label;
    struct slice_option text;
};

struct image_fields {
    uint32_t kind;
    struct slice source;
    struct u32_x2_option tint;
};

struct styles_part;
struct styles_part {
    void *self;
    enum any_kind kind;
    uint8_t (*bit)(void *);
    bool (*same)(void *, struct styles_part *);
    uint64_t (*digest)(void *);
    size_t (*bytes)(void *);
    void (*encode)(void *, struct u8_list *);
};

struct styles_part_mut_list {
    struct styles_part **at;
    uint32_t count, room;
};

enum core_styles_retained_kind : uint8_t {
    CORE_STYLES_RETAINED_PLAIN,
    CORE_STYLES_RETAINED_EXTENDED,
};
struct core_styles_retained {
    enum core_styles_retained_kind kind;
    union {
        struct properties_fields plain;
        struct {
            struct properties_fields *own;
            struct styles_part_mut_list parts;
        } extended;
    };
};

struct map_part_u32_x2 {
    struct u16_u32_x2_pair_list value;
};

struct map_part_u32 {
    struct u16_u32_pair_list value;
};

enum slot_set_kind : uint8_t {
    SLOT_SET_ONE,
    SLOT_SET_MANY,
};
struct slot_set {
    enum slot_set_kind kind;
    union {
        struct slot_id one;
        struct directory_directory_slot_id many;
    };
};

struct slice_slot_set_pair_list {
    struct slice_slot_set_pair *at;
    uint32_t count, room;
};

enum name_bucket_kind : uint8_t {
    NAME_BUCKET_ONE,
    NAME_BUCKET_MANY,
};
struct name_bucket {
    enum name_bucket_kind kind;
    union {
        struct {
            struct slice first;
            struct slot_set second;
        } one;
        struct slice_slot_set_pair_list many;
    };
};

// A turn can prepare a rename by retaining the two roots and replacing just the paths to the old
// name, new name and site.
struct scene_names_names {
    struct directory_directory_slot_id_slice_option_bool_triple order;
    struct directory_directory_name_bucket buckets;
};

// The position a keyed collection occupies among the static sites.
struct region_position {
    struct slot_id parent;
    size_t cut;
};

struct u32_slot_id_pair_list_shared_list {
    struct u32_slot_id_pair_list **at;
    uint32_t count, room;
};

struct number_index_slot_id {
    struct u32_slot_id_pair_list_shared_list value;
};

struct u32_slot_id_u32_pair_pair_list_shared_list {
    struct u32_slot_id_u32_pair_pair_list **at;
    uint32_t count, room;
};

struct number_index_slot_id_u32_pair {
    struct u32_slot_id_u32_pair_pair_list_shared_list value;
};

struct reused_numbers {
    struct number_index_slot_id_u32_pair rebound;
    struct number_index_slot_id by_number;
};

// Host numbers outlive an individual callback. Each mount takes its number from the slot
// allocator at mount time so lookups and publication order never alter replay identity. A
// publication records numbers on a staged copy and installs them only once the host revision is
// made.
struct node_numbers {
    struct reused_numbers *reused;
    // The document offset and the offset last reported to a listener.
    struct slot_id_f64_f64_pair_map *scroll_offsets;
};

// Host numbers staged for a publication and not yet recorded.
struct staged_numbers {
    struct slot_id_u32_map by_id;
    struct slot_id_u32_pair_list order;
};

// A row in host numbering, including the closest enclosing navigation outlet.
struct host_row {
    uint32_t node;
    uint32_t generation;
    struct u32_list children;
    struct text_node row;
    struct u32_option outlet;
    struct u64_option key;
};

// Where each published row is among the published items. A host frame is in its parent's space,
// so a row is published again only when its own record changes.
struct published_rows {
    // Dense paged item indices for `generation == 0` slots (`PUBLISHED_EMPTY` = absent).
    struct u32_x64_shared_list initial;
    // Sparse fallback for reused slots (`generation > 0`).
    struct directory_directory_u32 reused;
};

struct core_navigation_node {
    uint32_t facts;
    struct u32_list children;
    struct slice_option name;
    size_t start;
    size_t end;
};

enum shared_entry_slice_kind : uint8_t {
    SHARED_ENTRY_SLICE_FREE,
    SHARED_ENTRY_SLICE_LIVE,
};
struct shared_entry_slice {
    enum shared_entry_slice_kind kind;
    union {
        struct {
            uint32_t first;
            struct slice second;
        } live;
    };
};

enum shared_entry_refusal_cause_option_kind : uint8_t {
    SHARED_ENTRY_REFUSAL_CAUSE_OPTION_FREE,
    SHARED_ENTRY_REFUSAL_CAUSE_OPTION_LIVE,
};
struct shared_entry_refusal_cause_option {
    enum shared_entry_refusal_cause_option_kind kind;
    union {
        struct {
            uint32_t first;
            struct refusal_cause_option second;
        } live;
    };
};

enum shared_entry_stored_style_kind : uint8_t {
    SHARED_ENTRY_STORED_STYLE_FREE,
    SHARED_ENTRY_STORED_STYLE_LIVE,
};
struct shared_entry_stored_style {
    enum shared_entry_stored_style_kind kind;
    union {
        struct {
            uint32_t first;
            struct stored_style second;
        } live;
    };
};

enum shared_entry_storage_arena_kind : uint8_t {
    SHARED_ENTRY_STORAGE_ARENA_FREE,
    SHARED_ENTRY_STORAGE_ARENA_LIVE,
};
struct shared_entry_storage_arena {
    enum shared_entry_storage_arena_kind kind;
    union {
        struct {
            uint32_t first;
            struct storage_arena second;
        } live;
    };
};

enum shared_entry_edit_record_kind : uint8_t {
    SHARED_ENTRY_EDIT_RECORD_FREE,
    SHARED_ENTRY_EDIT_RECORD_LIVE,
};
struct shared_entry_edit_record {
    enum shared_entry_edit_record_kind kind;
    union {
        struct {
            uint32_t first;
            struct edit_record second;
        } live;
    };
};

enum shared_entry_scene_delta_page_edit_record_kind : uint8_t {
    SHARED_ENTRY_SCENE_DELTA_PAGE_EDIT_RECORD_FREE,
    SHARED_ENTRY_SCENE_DELTA_PAGE_EDIT_RECORD_LIVE,
};
struct shared_entry_scene_delta_page_edit_record {
    enum shared_entry_scene_delta_page_edit_record_kind kind;
    union {
        struct {
            uint32_t first;
            struct scene_delta_page_edit_record second;
        } live;
    };
};

enum shared_entry_scene_delta_page_text_node_kind : uint8_t {
    SHARED_ENTRY_SCENE_DELTA_PAGE_TEXT_NODE_FREE,
    SHARED_ENTRY_SCENE_DELTA_PAGE_TEXT_NODE_LIVE,
};
struct shared_entry_scene_delta_page_text_node {
    enum shared_entry_scene_delta_page_text_node_kind kind;
    union {
        struct {
            uint32_t first;
            struct scene_delta_page_text_node second;
        } live;
    };
};

enum shared_entry_scene_delta_page_pending_splices_kind : uint8_t {
    SHARED_ENTRY_SCENE_DELTA_PAGE_PENDING_SPLICES_FREE,
    SHARED_ENTRY_SCENE_DELTA_PAGE_PENDING_SPLICES_LIVE,
};
struct shared_entry_scene_delta_page_pending_splices {
    enum shared_entry_scene_delta_page_pending_splices_kind kind;
    union {
        struct {
            uint32_t first;
            struct scene_delta_page_pending_splices second;
        } live;
    };
};

enum shared_entry_text_node_kind : uint8_t {
    SHARED_ENTRY_TEXT_NODE_FREE,
    SHARED_ENTRY_TEXT_NODE_LIVE,
};
struct shared_entry_text_node {
    enum shared_entry_text_node_kind kind;
    union {
        struct {
            uint32_t first;
            struct text_node second;
        } live;
    };
};

enum shared_entry_dir_kind : uint8_t {
    SHARED_ENTRY_DIR_FREE,
    SHARED_ENTRY_DIR_LIVE,
};
struct shared_entry_dir {
    enum shared_entry_dir_kind kind;
    union {
        struct {
            uint32_t first;
            struct dir second;
        } live;
    };
};

enum shared_entry_directed_page_kind : uint8_t {
    SHARED_ENTRY_DIRECTED_PAGE_FREE,
    SHARED_ENTRY_DIRECTED_PAGE_LIVE,
};
struct shared_entry_directed_page {
    enum shared_entry_directed_page_kind kind;
    union {
        struct {
            uint32_t first;
            struct directed_page second;
        } live;
    };
};

enum shared_entry_core_styles_retained_kind : uint8_t {
    SHARED_ENTRY_CORE_STYLES_RETAINED_FREE,
    SHARED_ENTRY_CORE_STYLES_RETAINED_LIVE,
};
struct shared_entry_core_styles_retained {
    enum shared_entry_core_styles_retained_kind kind;
    union {
        struct {
            uint32_t first;
            struct core_styles_retained second;
        } live;
    };
};

struct slot_id_x2 {
    struct slot_id at[2];
};

struct rope {
    struct core_splices_node *value;
};

enum order_repr_kind : uint8_t {
    ORDER_REPR_EMPTY,
    ORDER_REPR_ONE,
    ORDER_REPR_TWO,
    ORDER_REPR_ROPE,
};
struct order_repr {
    enum order_repr_kind kind;
    union {
        struct slot_id one;
        struct slot_id_x2 two;
        struct rope rope;
    };
};

struct child_order {
    struct order_repr value;
};

enum origins_kind : uint8_t {
    ORIGINS_BASE,
    ORIGINS_INSERTED,
    ORIGINS_EDITED,
    ORIGINS_MOVED,
};
struct origins {
    enum origins_kind kind;
    union {
        struct rope edited;
        struct {
            struct rope spans;
            struct rope originals;
        } moved;
    };
};

struct pending_splices {
    struct scene_base base;
    struct slot_id parent;
    uint32_t base_len;
    struct child_order order;
    struct origins origins;
};

enum shared_entry_pending_splices_kind : uint8_t {
    SHARED_ENTRY_PENDING_SPLICES_FREE,
    SHARED_ENTRY_PENDING_SPLICES_LIVE,
};
struct shared_entry_pending_splices {
    enum shared_entry_pending_splices_kind kind;
    union {
        struct {
            uint32_t first;
            struct pending_splices second;
        } live;
    };
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_u32_u32_str_id_option_pair_pair_option {
    struct u32_u32_str_id_option_pair_pair_option_x64_box_list pages;
};

struct shared_entry_slice_x16_box_list {
    struct shared_entry_slice_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_slice {
    struct shared_entry_slice_x16_box_list pages;
};

struct shared_entry_refusal_cause_option_x16_box_list {
    struct shared_entry_refusal_cause_option_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_refusal_cause_option {
    struct shared_entry_refusal_cause_option_x16_box_list pages;
};

struct shared_entry_stored_style_x16_box_list {
    struct shared_entry_stored_style_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_stored_style {
    struct shared_entry_stored_style_x16_box_list pages;
};

struct shared_entry_storage_arena_x16_box_list {
    struct shared_entry_storage_arena_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_storage_arena {
    struct shared_entry_storage_arena_x16_box_list pages;
};

struct shared_entry_edit_record_x16_box_list {
    struct shared_entry_edit_record_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_edit_record {
    struct shared_entry_edit_record_x16_box_list pages;
};

struct shared_entry_scene_delta_page_edit_record_x16_box_list {
    struct shared_entry_scene_delta_page_edit_record_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_scene_delta_page_edit_record {
    struct shared_entry_scene_delta_page_edit_record_x16_box_list pages;
};

struct shared_entry_scene_delta_page_text_node_x16_box_list {
    struct shared_entry_scene_delta_page_text_node_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_scene_delta_page_text_node {
    struct shared_entry_scene_delta_page_text_node_x16_box_list pages;
};

struct shared_entry_scene_delta_page_pending_splices_x16_box_list {
    struct shared_entry_scene_delta_page_pending_splices_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_scene_delta_page_pending_splices {
    struct shared_entry_scene_delta_page_pending_splices_x16_box_list pages;
};

struct shared_entry_text_node_x16_box_list {
    struct shared_entry_text_node_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_text_node {
    struct shared_entry_text_node_x16_box_list pages;
};

struct shared_entry_dir_x16_box_list {
    struct shared_entry_dir_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_dir {
    struct shared_entry_dir_x16_box_list pages;
};

struct shared_entry_directed_page_x16_box_list {
    struct shared_entry_directed_page_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_directed_page {
    struct shared_entry_directed_page_x16_box_list pages;
};

struct shared_entry_core_styles_retained_x16_box_list {
    struct shared_entry_core_styles_retained_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_core_styles_retained {
    struct shared_entry_core_styles_retained_x16_box_list pages;
};

struct shared_entry_pending_splices_x16_box_list {
    struct shared_entry_pending_splices_x16 **at;
    uint32_t count, room;
};

// Fixed pages keep rows in place. The directory grows by doubling up to the last page used, with
// one pointer per page for any row width.
struct core_slot_pages_shared_entry_pending_splices {
    struct shared_entry_pending_splices_x16_box_list pages;
};

struct paged_column_u32_str_id_option_pair {
    struct core_slot_pages_u32_u32_str_id_option_pair_pair_option rows;
};

struct removed_pages {
    struct u64_x16 value;
};

enum splices_source_kind : uint8_t {
    SPLICES_SOURCE_BASE,
    SPLICES_SOURCE_INSERT,
    SPLICES_SOURCE_CHILDREN,
};
struct splices_source {
    enum splices_source_kind kind;
    union {
        struct slot_id_list children;
    };
};

struct splices_span {
    struct splices_source source;
    uint32_t start;
    uint32_t len;
};

enum splices_kind_kind : uint8_t {
    SPLICES_KIND_LEAF,
    SPLICES_KIND_FORK,
};
struct splices_kind {
    enum splices_kind_kind kind;
    union {
        struct splices_span leaf;
        struct {
            struct rope first;
            struct rope second;
        } fork;
    };
};

struct core_splices_node {
    uint32_t len;
    uint8_t height;
    uint32_t retains;
    uint32_t inserted;
    struct u32_option first_base;
    struct u32_option end_base;
    bool monotone;
    struct splices_kind kind;
};

struct u32_slot_id_pair_list {
    struct u32_slot_id_pair *at;
    uint32_t count, room;
};

struct turn_splices {
    struct scene_base base;
    struct slot_id parent;
    struct u32_slot_id_pair_list anchors;
    struct splice_edit_list edits;
    uint64_t head;
};

enum style_operand_kind : uint8_t {
    STYLE_OPERAND_VALUE,
    STYLE_OPERAND_IMPLIED,
    STYLE_OPERAND_VAR,
};
struct style_operand {
    enum style_operand_kind kind;
    union {
        struct value_style_value value;
        struct value_style_value implied;
        struct {
            uint16_t token;
            struct value_style_value_option fallback;
        } var;
    };
};

struct selector {
    bool hover;
    bool focus;
    bool last_child;
    struct u16_u16_pair_option attribute;
};

struct style_rule {
    struct selector selector;
    uint16_t specificity;
    uint32_t order;
    struct style_prop_id property;
    struct style_operand operand;
};

enum core_style_ir_input_kind : uint8_t {
    CORE_STYLE_IR_INPUT_HOVER,
    CORE_STYLE_IR_INPUT_FOCUS,
    CORE_STYLE_IR_INPUT_LAST,
    CORE_STYLE_IR_INPUT_ATTRIBUTE,
};
struct core_style_ir_input {
    enum core_style_ir_input_kind kind;
    union {
        uint16_t attribute;
    };
};

struct style_rule_list {
    struct style_rule *at;
    uint32_t count, room;
};

struct core_style_ir_input_size_pair_list {
    struct core_style_ir_input_size_pair *at;
    uint32_t count, room;
};

struct style_ir {
    struct style_rule_list rules;
    struct core_style_ir_input_size_pair_list subscriptions;
};

enum literal_literal_kind : uint8_t {
    LITERAL_LITERAL_BOOL,
    LITERAL_LITERAL_NUMBER,
    LITERAL_LITERAL_STR,
};
struct literal_literal {
    enum literal_literal_kind kind;
    union {
        bool bool_;
        double number;
        struct slice str;
    };
};

// The selected product's additional typed constants, shared by its mounted rows.
struct literal_baked {
    void *self;
    bool (*contains_fixed)(void *, uint32_t);
    struct value_style_value_option (*get)(void *, struct u32_option, struct style_prop_id, bool, struct literal_literal);
    bool (*clears)(void *, struct u32_option, struct style_prop_id, bool, struct literal_literal);
    struct u32_option (*paint)(void *, uint32_t, uint16_t, struct literal_literal);
};

// A named style's row: its size in points at each of `BODIES`, and its weight and leading in each
// column.
struct named_row {
    struct f32_x13 sizes;
    struct f32_x13 ios_pitches;
    struct u16_x4 weights;
    struct u32_x4 leading;
};

struct named_start;
struct named_held;
struct named_named;
// What a session links where its plan can name a text style, and only there. Every piece of
// named-style work is one of these functions, which nothing else names: the reader of the styles'
// rows, which starts a computed style from one; the style a name is, which the literal parser
// asks; and the set that marks the boxes so started: its making, a mark with its growth and its
// entry in the turn's journal, the undo of a mark and a body change's visit of the marked boxes.
// A session without the link runs none of them.
struct named_named {
    struct f32_option (*length)(uint8_t, float);
    bool (*start)(struct computed_style *, struct named_start, struct core_fault *error);
    struct u16_option (*id)(struct slice);
    struct value_style_value_option (*rem_line_height)(struct slice);
    struct named_held *(*hold)(const struct named_named *);
    bool (*mark)(struct named_held *, uint32_t, bool, struct txn_journal *, struct core_fault *error);
    void (*toggle)(struct named_held *, uint32_t);
    bool (*restyle)(struct layout_seam *, struct slot_id_list, struct txn_journal *, struct layout_driver *, struct core_fault *error);
};

// What a session holds of the named styles where its links select them, behind one pointer: the
// link, and the boxes whose size starts from a named style.
struct named_held {
    const struct named_named *link;
    bool (*paint)(void *context, uint32_t, struct u32_option);
    void *paint_context;
    // A bit a slot and a word a page of slots.
    struct u64_list marks;
    // The pages that hold a mark, in order: what a body change reads, so its work is of the
    // boxes marked and not of the slots the session has had. It has room for every page of
    // `marks` before a mark is made, so a mark and its undo ask for none.
    struct u32_list pages;
};

// The named style a box's size starts from, and what of it the box takes.
struct named_start {
    uint8_t column;
    struct u16_f32_pair font;
    // The box's font shorthand names the style: its weight and leading start there too.
    bool shorthand;
    // The box declares a line height of its own.
    bool own_leading;
    struct body_font body;
};

enum tokens_resolution_kind : uint8_t {
    TOKENS_RESOLUTION_FRESH,
    TOKENS_RESOLUTION_ACTIVE,
    TOKENS_RESOLUTION_DONE,
};
struct tokens_resolution {
    enum tokens_resolution_kind kind;
    union {
        struct style_operand fresh;
        size_t active;
        struct value_style_value_option done;
    };
};

struct tokens_declaration {
    uint16_t token;
    size_t order;
    struct tokens_resolution resolution;
};

// Each field counts one unit of work in the loop it names.
struct table_counters {
    // Nodes a keyed region's render produced at the region's parent.
    uint64_t rows_rendered;
    // Rows at a keyed region's parent that reconciliation compared or edited.
    uint64_t rows_reconciled;
    // Binding bodies evaluated: the demand graph's and every rendered node's fields.
    uint64_t bindings_run;
    // Keys read or compared to match a collection's rows with a render's, and the keyed nodes
    // a structural revision's navigation entries inspect.
    uint64_t keys_compared;
    // Kept occurrences a reply's matching reads after its body is decoded: each its key loop
    // reaches, whether the key runs or stands, each read again to number a repeated key, and,
    // where the order changes, each copied into the new one and each survivor whose item is
    // compared with the reply's. With them, each element of a list the reply's door reads.
    uint64_t rows_visited;
    // Mounted survivors whose items window realization compared.
    uint64_t window_item_comparisons;
    // Mounted windows reached by a turn through their port, owner or cell subscription.
    uint64_t ports_visited;
    // Entries put in or consumed from the affected windows' document order.
    uint64_t port_schedule_entries;
    // Window subscriber entries staged for insertion or removal.
    uint64_t port_subscriber_entries;
    // Cells a window's subscription staging compared between its old and new reads.
    uint64_t port_subscriber_cells;
    // Window slot and path registry entries staged for insertion or removal.
    uint64_t port_registry_entries;
    // Scene nodes a publication built from the session's rows.
    uint64_t sites_projected;
    // Scene nodes projected, outside a publication, to judge a scroll by a change not yet
    // presented. Each is one of `sites_projected` too.
    uint64_t pending_projected;
    // Node items, side rows and updated rows the revision builder compared.
    uint64_t entries_compared;
    // Projection rows and directory pages released when a turn installs its reader and delta.
    uint64_t commit_reclaims;
    // Node items and side rows an acknowledgement released or visited.
    uint64_t acknowledgement_visits;
    // Bytes of retained scene copied to build or keep a revision.
    uint64_t bytes_copied;
    // Retained nodes whose place in the kept projection an edit before them moved.
    uint64_t positions_shifted;
    // Places in the kept projection a structural revision's installation visits: each row of
    // a changed parent's run, and each row after a run that changes the length.
    uint64_t positions_visited;
    // Revisions against an acknowledged one built from the whole projection: a change only a
    // walk can publish.
    uint64_t whole_projections;
    // Splice edits a turn composed again, and inserted children compared, to learn whether it
    // left the child order of a parent whose length it kept as it was.
    uint64_t orders_recomposed;
};

struct vm_admission {
    struct slice_size_map used;
    struct slice_size_map missing;
};

struct key_index {
    struct u32_list slots;
    struct u128_list keys;
};

// Deterministic `no_std` open-addressed map keyed by packed integer identity, preserving
// insertion order and dense `u32` handles.
struct key_table_u32_option_plan_code_bool_triple_list {
    struct key_index index;
    struct u32_option_plan_code_bool_triple_list_list values;
};

// Deterministic `no_std` open-addressed map keyed by packed integer identity, preserving
// insertion order and dense `u32` handles.
struct key_table_u32_option_list {
    struct key_index index;
    struct u32_option_list_list values;
};

// Deterministic `no_std` open-addressed map keyed by packed integer identity, preserving
// insertion order and dense `u32` handles.
struct key_table_bool {
    struct key_index index;
    struct bool_list values;
};

// Deterministic `no_std` open-addressed map keyed by packed integer identity, preserving
// insertion order and dense `u32` handles.
struct key_table_size {
    struct key_index index;
    struct size_list values;
};

// Deterministic `no_std` open-addressed map keyed by packed integer identity, preserving
// insertion order and dense `u32` handles.
struct key_table_type_kind_detail_pair_option {
    struct key_index index;
    struct type_kind_detail_pair_option_list values;
};

enum value_error : uint8_t {
    VALUE_ERROR_TYPE,
    VALUE_ERROR_NON_FINITE,
    VALUE_ERROR_STRING_TOO_LONG,
};

struct bodies_index {
    struct u32_x2_list directory;
    struct u8_list data;
    bool hashed;
};

struct request_queue {
    uint64_t head;
    uint64_t tail;
    struct directory_directory_u32_range rows;
};

struct request_queue_x3 {
    struct request_queue at[3];
};

struct window_window {
    uint32_t len;
    struct u32_range visible;
    uint64_t version;
    struct request_queue_x3 pending;
    struct directory_directory_slot_id members;
};

// Stable realization identity assigned to a mounted 2D viewport cell.
struct window2d_cell_id {
    uint64_t value;
};

struct slot_id_option_list {
    struct slot_id_option *at;
    uint32_t count, room;
};

struct pages_page_slot_id {
    unsigned __int128 number;
    struct slot_id_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct pages_page_slot_id_box_list {
    struct pages_page_slot_id **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_slot_id {
    struct page_index index;
    struct pages_page_slot_id_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct slot_id_stacking_inputs_map {
    struct slot_id_stacking_inputs_map_entry *at;
    uint32_t count, room;
};

// The stacking inputs a projection retains for rows whose declarations can change them. Each
// entry inserted, and each entry a clone of the map copies, is counted as written.
struct scene_stacking_retained_slot_id {
    struct slot_id_stacking_inputs_map inputs;
    uint64_t *written;
};

struct directory_directory_unit_list {
    struct directory_directory_unit *at;
    uint32_t count, room;
};

struct bindings_source_plan_value_list {
    struct bindings_source_plan_value *at;
    uint32_t count, room;
};

struct bindings_source_plan_value_list_size_plan_value_map_pair {
    struct bindings_source_plan_value_list first;
    struct size_plan_value_map second;
};

struct bindings_source_plan_value_list_size_plan_value_map_pair_option {
    bool some;
    struct bindings_source_plan_value_list_size_plan_value_map_pair value;
};

struct siblings_plan_value_mut_size_set_mut_pair {
    struct siblings_plan_value *first;
    struct size_set *second;
};

struct siblings_plan_value_mut_size_set_mut_pair_option {
    bool some;
    struct siblings_plan_value_mut_size_set_mut_pair value;
};

struct slice_refreshed_plan_value_pair {
    struct slice first;
    struct refreshed_plan_value second;
};

struct size_properties_field_pair {
    size_t first;
    struct properties_field second;
};

struct u16_value_style_value_option_pair_list {
    struct u16_value_style_value_option_pair *at;
    uint32_t count, room;
};

struct u16_value_style_value_option_pair {
    uint16_t first;
    struct value_style_value_option second;
};

struct slot_id_size_i32_i32_tuple {
    struct slot_id first;
    size_t second;
    int32_t third;
    int32_t fourth;
};

struct slot_id_core_fault_slice_triple {
    struct slot_id first;
    struct core_fault second;
    struct slice third;
};

struct slot_id_core_fault_slice_triple_option {
    bool some;
    struct slot_id_core_fault_slice_triple value;
};

struct measurement_f32_x3_option_pair {
    struct measurement first;
    struct f32_x3_option second;
};

struct constraints_option {
    bool some;
    struct constraints value;
};

struct slot_id_view_regions_map {
    struct slot_id_view_regions_map_entry *at;
    uint32_t count, room;
};

struct slot_id_view_regions_map_option {
    bool some;
    struct slot_id_view_regions_map value;
};

struct owner_block_option {
    bool some;
    struct owner_block value;
};

struct u32_local_plan_value_shared_pair {
    uint32_t first;
    struct local_plan_value *second;
};

struct f64_f64_body_font_triple {
    double first;
    double second;
    struct body_font third;
};

struct f64_f64_body_font_triple_option {
    bool some;
    struct f64_f64_body_font_triple value;
};

struct core_style_ir_input_size_pair {
    struct core_style_ir_input first;
    size_t second;
};

struct slot_id_bool_pair {
    struct slot_id first;
    bool second;
};

struct u32_layout_row_pair_list_list {
    struct u32_layout_row_pair_list *at;
    uint32_t count, room;
};

struct u32_layout_row_pair_list_list_x1 {
    struct u32_layout_row_pair_list_list at[1];
};

struct u32_layout_row_pair_list {
    struct u32_layout_row_pair *at;
    uint32_t count, room;
};

struct u32_layout_row_pair {
    uint32_t first;
    struct layout_row second;
};

struct u16_style_operand_pair {
    uint16_t first;
    struct style_operand second;
};

struct u16_slot_id_pair_list {
    struct u16_slot_id_pair *at;
    uint32_t count, room;
};

struct u16_slot_id_pair_list_x1 {
    struct u16_slot_id_pair_list at[1];
};

struct layout_interior_x1 {
    struct layout_interior at[1];
};

struct touch_stamp_x64 {
    struct touch_stamp at[64];
};

struct font_calculation_option {
    bool some;
    struct font_calculation value;
};

struct u32_layout_row_pair_option {
    bool some;
    struct u32_layout_row_pair value;
};

struct u32_layout_row_pair_option_x64 {
    struct u32_layout_row_pair_option at[64];
};

struct keyed_row_option {
    bool some;
    struct keyed_row value;
};

struct slot_id_core_fault_slice_triple_keyed_row_option_pair {
    struct slot_id_core_fault_slice_triple first;
    struct keyed_row_option second;
};

struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 {
    struct slot_id_core_fault_slice_triple_keyed_row_option_pair at[1];
};

struct keyed_scalar_x7 {
    struct keyed_scalar at[7];
};

struct demand_cell_id_demand_value_pair {
    struct demand_cell_id first;
    struct demand_value second;
};

struct demand_cell_id_root_kind_pair {
    struct demand_cell_id first;
    enum root_kind second;
};

struct door_ticket_x64 {
    struct door_ticket at[64];
};

struct meta_x64 {
    struct meta at[64];
};

struct removed_pages_x1 {
    struct removed_pages at[1];
};

struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 {
    struct u32_scene_delta_text_properties_properties_pair_pair_option at[64];
};

struct u16_columns_value_ref_pair {
    uint16_t first;
    const struct columns_value *second;
};

struct u16_columns_value_ref_pair_option {
    bool some;
    struct u16_columns_value_ref_pair value;
};

struct slot_id_u32_f32_x4_x3_triple {
    struct slot_id first;
    uint32_t second;
    struct f32_x4_x3 third;
};

struct slot_id_u32_f32_x4_x3_triple_option {
    bool some;
    struct slot_id_u32_f32_x4_x3_triple value;
};

struct slot_id_size_map {
    struct slot_id_size_map_entry *at;
    uint32_t count, room;
};

struct instances_context_plan_value_list {
    struct instances_context_plan_value *at;
    uint32_t count, room;
};

struct properties_field_u32_pair {
    struct properties_field first;
    uint32_t second;
};

struct field_entry_u32_list {
    struct field_entry_u32 *at;
    uint32_t count, room;
};

struct core_tree_node_plan_value_list_size_pair {
    struct core_tree_node_plan_value_list first;
    size_t second;
};

struct properties_field_plan_value_option_pair {
    struct properties_field first;
    struct plan_value_option second;
};

struct core_tree_node_plan_value_list_instances_instances_plan_value_pair {
    struct core_tree_node_plan_value_list first;
    struct instances_instances_plan_value second;
};

struct core_tree_node_plan_value_list_any_pair {
    struct core_tree_node_plan_value_list first;
    struct any second;
};

struct u32_slice_instances_context_plan_value_ref_triple {
    uint32_t first;
    struct slice second;
    const struct instances_context_plan_value *third;
};

struct u16_columns_value_pair {
    uint16_t first;
    struct columns_value second;
};

struct columns_kind_option {
    bool some;
    enum columns_kind value;
};

struct bindings_readers_list {
    struct bindings_readers *at;
    uint32_t count, room;
};

struct slot_id_slice_pair {
    struct slot_id first;
    struct slice second;
};

struct slot_id_slice_pair_option {
    bool some;
    struct slot_id_slice_pair value;
};

struct style_operand_option {
    bool some;
    struct style_operand value;
};

struct style_operand_option_x9 {
    struct style_operand_option at[9];
};

struct style_site_lookup {
    struct style_site_option (*call)(void *context, uint32_t);
    void *context;
};

struct style_value_reader {
    struct value_style_value_option (*call)(struct style_prop_id, const struct plan_value *, const struct named_named *);
};

struct schedule_interval_u32_option {
    bool some;
    struct schedule_interval_u32 value;
};

struct instances_instances_plan_value_option {
    bool some;
    struct instances_instances_plan_value value;
};

struct refreshed_plan_value_list {
    struct refreshed_plan_value *at;
    uint32_t count, room;
};

struct size_directory_directory_unit_map {
    struct size_directory_directory_unit_map_entry *at;
    uint32_t count, room;
};

struct slot_id_slice_map {
    struct slot_id_slice_map_entry *at;
    uint32_t count, room;
};

struct layout_kind_computed_style_shared_style_box_style_shared_triple_list {
    struct layout_kind_computed_style_shared_style_box_style_shared_triple *at;
    uint32_t count, room;
};

struct layout_kind_computed_style_shared_style_box_style_shared_triple {
    enum layout_kind first;
    struct computed_style *second;
    struct style_box_style *third;
};

struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option {
    bool some;
    struct layout_kind_computed_style_shared_style_box_style_shared_triple_list value;
};

struct slot_id_f32_f32_pair_map {
    struct slot_id_f32_f32_pair_map_entry *at;
    uint32_t count, room;
};

struct slot_id_f32_i32_pair_map {
    struct slot_id_f32_i32_pair_map_entry *at;
    uint32_t count, room;
};

struct slot_id_f32_i32_pair_map_x1 {
    struct slot_id_f32_i32_pair_map at[1];
};

struct slot_id_f32_i32_pair_map_x0 {
    struct slot_id_f32_i32_pair_map at[0];
};

struct slot_id_owned_text_run_list_map {
    struct slot_id_owned_text_run_list_map_entry *at;
    uint32_t count, room;
};

struct env_layout_env_box_option {
    bool some;
    struct env_layout_env *value;
};

struct slot_id_f32_x2_map {
    struct slot_id_f32_x2_map_entry *at;
    uint32_t count, room;
};

struct f32_font_calculation_mut_pair {
    float first;
    struct font_calculation *second;
};

struct f32_font_calculation_mut_pair_option {
    bool some;
    struct f32_font_calculation_mut_pair value;
};

struct font_size_option {
    bool some;
    struct font_size value;
};

struct body_font_option {
    bool some;
    struct body_font value;
};

struct slot_id_bool_pair_option {
    bool some;
    struct slot_id_bool_pair value;
};

struct slot_id_core_fault_pair {
    struct slot_id first;
    struct core_fault second;
};

struct slot_id_core_fault_pair_option {
    bool some;
    struct slot_id_core_fault_pair value;
};

struct slot_id_i32_x2_map {
    struct slot_id_i32_x2_map_entry *at;
    uint32_t count, room;
};

struct slot_id_i32_option_x4_map {
    struct slot_id_i32_option_x4_map_entry *at;
    uint32_t count, room;
};

struct slot_id_i32_i32_option_pair_map {
    struct slot_id_i32_i32_option_pair_map_entry *at;
    uint32_t count, room;
};

struct slot_id_owner_block_map {
    struct slot_id_owner_block_map_entry *at;
    uint32_t count, room;
};

struct slot_id_slot_id_list_map {
    struct slot_id_slot_id_list_map_entry *at;
    uint32_t count, room;
};

struct slot_id_u32_option_u32_option_pair_map {
    struct slot_id_u32_option_u32_option_pair_map_entry *at;
    uint32_t count, room;
};

struct i32_measurement_pair {
    int32_t first;
    struct measurement second;
};

struct i32_measurement_pair_option {
    bool some;
    struct i32_measurement_pair value;
};

struct measurement_i32_option_pair {
    struct measurement first;
    struct i32_option second;
};

struct measurement_i32_option_pair_option {
    bool some;
    struct measurement_i32_option_pair value;
};

struct slot_id_lines_id_map {
    struct slot_id_lines_id_map_entry *at;
    uint32_t count, room;
};

struct slot_id_node_key_list_map {
    struct slot_id_node_key_list_map_entry *at;
    uint32_t count, room;
};

struct properties_field_option_slice_result {
    bool ok;
    union {
        struct properties_field_option value;
        struct slice error;
    };
};

struct bindings_row_properties_field_option_slice_result_pair {
    struct bindings_row first;
    struct properties_field_option_slice_result second;
};

struct bindings_row_properties_field_option_slice_result_pair_option {
    bool some;
    struct bindings_row_properties_field_option_slice_result_pair value;
};

struct slot_id_f32_x2_pair_list {
    struct slot_id_f32_x2_pair *at;
    uint32_t count, room;
};

struct slot_id_f32_x2_pair {
    struct slot_id first;
    struct f32_x2 second;
};

struct slot_id_node_key_list_pair_list {
    struct slot_id_node_key_list_pair *at;
    uint32_t count, room;
};

struct slot_id_node_key_list_pair {
    struct slot_id first;
    struct node_key_list second;
};

struct slot_id_lines_id_pair_list {
    struct slot_id_lines_id_pair *at;
    uint32_t count, room;
};

struct slot_id_lines_id_pair {
    struct slot_id first;
    struct lines_id second;
};

struct properties_properties_bool_pair {
    struct properties_properties first;
    bool second;
};

struct properties_properties_bool_pair_option {
    bool some;
    struct properties_properties_bool_pair value;
};

struct slot_id_stacking_inputs_pair_list {
    struct slot_id_stacking_inputs_pair *at;
    uint32_t count, room;
};

struct slot_id_stacking_inputs_pair {
    struct slot_id first;
    struct stacking_inputs second;
};

struct slot_id_slot_id_option_slice_option_f64_x2_tuple {
    struct slot_id first;
    struct slot_id_option second;
    struct slice_option third;
    struct f64_x2 fourth;
};

struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option {
    bool some;
    struct slot_id_slot_id_option_slice_option_f64_x2_tuple value;
};

struct demand_cell_id_port_option_pair_list {
    struct demand_cell_id_port_option_pair *at;
    uint32_t count, room;
};

struct demand_cell_id_port_option_pair {
    struct demand_cell_id first;
    struct port_option second;
};

struct slot_id_slice_bool_triple_list {
    struct slot_id_slice_bool_triple *at;
    uint32_t count, room;
};

struct slot_id_slice_bool_triple {
    struct slot_id first;
    struct slice second;
    bool third;
};

struct siblings_part_plan_value_ref_list {
    const struct siblings_part_plan_value **at;
    uint32_t count, room;
};

struct tree_placed_plan_value_list {
    struct tree_placed_plan_value *at;
    uint32_t count, room;
};

struct slot_id_slice_plan_value_option_triple_list {
    struct slot_id_slice_plan_value_option_triple *at;
    uint32_t count, room;
};

struct slot_id_slice_plan_value_option_triple {
    struct slot_id first;
    struct slice second;
    struct plan_value_option third;
};

struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple {
    struct slot_id first;
    struct slice *second;
    const struct plan_value *third;
    uint32_t fourth;
    enum layout_kind fifth;
};

struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option {
    bool some;
    struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple value;
};

struct inline_style_size_pair {
    struct inline_style first;
    size_t second;
};

struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list {
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *at;
    uint32_t count, room;
};

struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple {
    struct slot_id first;
    struct core_tree_node_plan_value_list second;
    struct siblings_part_plan_value_list third;
};

struct size_box_summary_pair_list {
    struct size_box_summary_pair *at;
    uint32_t count, room;
};

struct size_box_summary_pair {
    size_t first;
    struct box_summary second;
};

struct box_summary_list {
    struct box_summary *at;
    uint32_t count, room;
};

struct positioned_gap_option {
    bool some;
    struct positioned_gap value;
};

struct typography_rows_slice_list_pair {
    struct typography_rows first;
    struct slice_list second;
};

struct storage_link_option {
    bool some;
    struct storage_link value;
};

struct passed_list {
    struct passed *at;
    uint32_t count, room;
};

struct slice_slot_id_map {
    struct slice_slot_id_map_entry *at;
    uint32_t count, room;
};

struct slice_slot_id_pair_list {
    struct slice_slot_id_pair *at;
    uint32_t count, room;
};

struct slice_slot_id_pair {
    struct slice first;
    struct slot_id second;
};

struct u16_columns_value_pair_option {
    bool some;
    struct u16_columns_value_pair value;
};

struct string_property_scene_delta_text_pair_option {
    bool some;
    struct string_property_scene_delta_text_pair value;
};

struct u32_slot_id_pair {
    uint32_t first;
    struct slot_id second;
};

struct u32_slot_id_u32_pair_pair_list {
    struct u32_slot_id_u32_pair_pair *at;
    uint32_t count, room;
};

struct u32_slot_id_u32_pair_pair {
    uint32_t first;
    struct slot_id_u32_pair second;
};

struct b_tree_x1 {
    struct b_tree at[1];
};

struct splice_edit_list_list {
    struct splice_edit_list *at;
    uint32_t count, room;
};

struct tokens_declaration_list {
    struct tokens_declaration *at;
    uint32_t count, room;
};

struct named_row_x12 {
    struct named_row at[12];
};

struct u64_keyed_row_pair_list {
    struct u64_keyed_row_pair *at;
    uint32_t count, room;
};

struct u64_keyed_row_pair {
    uint64_t first;
    struct keyed_row second;
};

struct session_inputs_option {
    bool some;
    struct session_inputs value;
};

struct extended_option {
    bool some;
    struct extended value;
};

struct slice_slot_set_pair {
    struct slice first;
    struct slot_set second;
};

struct slot_id_slice_option_bool_triple {
    struct slot_id first;
    struct slice_option second;
    bool third;
};

struct size_text_node_pair_list {
    struct size_text_node_pair *at;
    uint32_t count, room;
};

struct size_text_node_pair {
    size_t first;
    struct text_node second;
};

struct slot_id_layout_row_ref_pair_list {
    struct slot_id_layout_row_ref_pair *at;
    uint32_t count, room;
};

struct slot_id_layout_row_ref_pair {
    struct slot_id first;
    const struct layout_row *second;
};

struct layout_row_option {
    bool some;
    struct layout_row value;
};

struct scene_delta_text_properties_properties_pair_option {
    bool some;
    struct scene_delta_text_properties_properties_pair value;
};

struct property_write_ref_list {
    const struct property_write **at;
    uint32_t count, room;
};

struct properties_field_option_option_x256 {
    struct properties_field_option_option at[256];
};

struct text_node_option {
    bool some;
    struct text_node value;
};

struct text_query_option {
    bool some;
    struct text_query value;
};

struct text_node_slot_id_list_pair_core_fault_result_list {
    struct text_node_slot_id_list_pair_core_fault_result *at;
    uint32_t count, room;
};

struct text_node_slot_id_list_pair {
    struct text_node first;
    struct slot_id_list second;
};

struct text_node_slot_id_list_pair_core_fault_result {
    bool ok;
    union {
        struct text_node_slot_id_list_pair value;
        struct core_fault error;
    };
};

struct host_row_core_fault_result_list {
    struct host_row_core_fault_result *at;
    uint32_t count, room;
};

struct host_row_core_fault_result {
    bool ok;
    union {
        struct host_row value;
        struct core_fault error;
    };
};

struct slot_id_option_option {
    bool some;
    struct slot_id_option value;
};

struct value_flex_direction_option {
    bool some;
    enum value_flex_direction value;
};

struct scroll_bounds_option {
    bool some;
    struct scroll_bounds value;
};

struct shared_entry_slice_x16 {
    struct shared_entry_slice at[16];
};

struct shared_entry_refusal_cause_option_x16 {
    struct shared_entry_refusal_cause_option at[16];
};

struct shared_entry_stored_style_x16 {
    struct shared_entry_stored_style at[16];
};

struct shared_entry_storage_arena_x16 {
    struct shared_entry_storage_arena at[16];
};

struct shared_entry_edit_record_x16 {
    struct shared_entry_edit_record at[16];
};

struct shared_entry_scene_delta_page_edit_record_x16 {
    struct shared_entry_scene_delta_page_edit_record at[16];
};

struct shared_entry_scene_delta_page_text_node_x16 {
    struct shared_entry_scene_delta_page_text_node at[16];
};

struct shared_entry_scene_delta_page_pending_splices_x16 {
    struct shared_entry_scene_delta_page_pending_splices at[16];
};

struct shared_entry_text_node_x16 {
    struct shared_entry_text_node at[16];
};

struct shared_entry_dir_x16 {
    struct shared_entry_dir at[16];
};

struct shared_entry_directed_page_x16 {
    struct shared_entry_directed_page at[16];
};

struct shared_entry_core_styles_retained_x16 {
    struct shared_entry_core_styles_retained at[16];
};

struct shared_entry_pending_splices_x16 {
    struct shared_entry_pending_splices at[16];
};

struct journal_revision_dedup_stamp_pair {
    struct journal_revision first;
    struct dedup_stamp second;
};

struct operand_option {
    bool some;
    struct operand value;
};

struct passed_x32 {
    struct passed at[32];
};

struct slot_id_plan_value_list_pair_list {
    struct slot_id_plan_value_list_pair *at;
    uint32_t count, room;
};

struct slot_id_plan_value_list_pair {
    struct slot_id first;
    struct plan_value_list second;
};

struct layout_kind_x37 {
    enum layout_kind at[37];
};

struct layout_kind_option {
    bool some;
    enum layout_kind value;
};

struct core_style_ir_input_u16_option_pair {
    struct core_style_ir_input first;
    struct u16_option second;
};

struct core_style_ir_input_u16_option_pair_option {
    bool some;
    struct core_style_ir_input_u16_option_pair value;
};

struct core_demand_sample_option {
    bool some;
    struct core_demand_sample value;
};

struct keyed_scalar_list_list {
    struct keyed_scalar_list *at;
    uint32_t count, room;
};

struct slot_id_list_u32_list_pair {
    struct slot_id_list first;
    struct u32_list second;
};

struct slot_id_list_u32_list_pair_option {
    bool some;
    struct slot_id_list_u32_list_pair value;
};

struct slot_id_u64_pair {
    struct slot_id first;
    uint64_t second;
};

struct region_position_option {
    bool some;
    struct region_position value;
};

struct slot_id_i32_x2_pair {
    struct slot_id first;
    struct i32_x2 second;
};

struct refreshed_plan_value_option {
    bool some;
    struct refreshed_plan_value value;
};

struct slice_core_fault_result {
    bool ok;
    union {
        struct slice value;
        struct core_fault error;
    };
};

struct slice_core_fault_result_option {
    bool some;
    struct slice_core_fault_result value;
};

struct segment_rect_list {
    struct segment_rect *at;
    uint32_t count, room;
};

struct segment_rect_option {
    bool some;
    struct segment_rect value;
};

struct inline_style_option {
    bool some;
    struct inline_style value;
};

struct layout_output_extended_option_pair {
    struct layout_output first;
    struct extended_option second;
};

struct layout_output_extended_option_pair_option {
    bool some;
    struct layout_output_extended_option_pair value;
};

struct slot_freezer {
    void (*call)(void *context, struct slot_id);
    void *context;
};

struct bool_value_style_value_pair {
    bool first;
    struct value_style_value second;
};

struct core_schedule_place_list {
    struct core_schedule_place *at;
    uint32_t count, room;
};

struct u32_layout_row_pair_option_option {
    bool some;
    struct u32_layout_row_pair_option value;
};

struct u32_scene_delta_text_properties_properties_pair_pair_option_option {
    bool some;
    struct u32_scene_delta_text_properties_properties_pair_pair_option value;
};

struct touch_stamp_option {
    bool some;
    struct touch_stamp value;
};

struct meta_option {
    bool some;
    struct meta value;
};

struct u32_u32_layout_row_pair_option_pair_list {
    struct u32_u32_layout_row_pair_option_pair *at;
    uint32_t count, room;
};

struct u32_u32_layout_row_pair_option_pair {
    uint32_t first;
    struct u32_layout_row_pair_option second;
};

struct font_column_option {
    bool some;
    struct font_column value;
};

struct slot_id_u32_pair_option {
    bool some;
    struct slot_id_u32_pair value;
};

struct layout_refusal_key_option {
    bool some;
    enum layout_refusal_key value;
};

struct layout_refusal_key_slice_pair_list {
    struct layout_refusal_key_slice_pair *at;
    uint32_t count, room;
};

struct layout_refusal_key_slice_pair {
    enum layout_refusal_key first;
    struct slice second;
};

struct order_tree_path_option {
    bool some;
    struct order_tree_path value;
};

struct u32_order_tree_counts_pair {
    uint32_t first;
    struct order_tree_counts second;
};

struct stored_edit_bool_bool_text_node_shared_tuple {
    struct stored_edit first;
    bool second;
    bool third;
    struct text_node *fourth;
};

struct stored_edit_bool_bool_text_node_shared_tuple_option {
    bool some;
    struct stored_edit_bool_bool_text_node_shared_tuple value;
};

struct binding_use_list {
    struct binding_use *at;
    uint32_t count, room;
};

struct image_fields_option {
    bool some;
    struct image_fields value;
};

struct style_prop_id_x4 {
    struct style_prop_id at[4];
};

struct scene_delta_moved_option {
    bool some;
    struct scene_delta_moved value;
};

struct scene_delta_text_ref_option {
    bool some;
    const struct scene_delta_text *value;
};

struct slice_option_u32_local_plan_value_shared_pair_list_option_pair {
    struct slice_option first;
    struct u32_local_plan_value_shared_pair_list_option second;
};

struct slice_u32_instances_context_plan_value_triple_list {
    struct slice_u32_instances_context_plan_value_triple *at;
    uint32_t count, room;
};

struct slice_u32_instances_context_plan_value_triple {
    struct slice first;
    uint32_t second;
    struct instances_context_plan_value third;
};

struct plan_value_ref_instances_context_plan_value_pair_list {
    struct plan_value_ref_instances_context_plan_value_pair *at;
    uint32_t count, room;
};

struct plan_value_ref_instances_context_plan_value_pair {
    const struct plan_value *first;
    struct instances_context_plan_value second;
};

struct instances_context_plan_value_option {
    bool some;
    struct instances_context_plan_value value;
};

struct u32_instances_context_plan_value_pair {
    uint32_t first;
    struct instances_context_plan_value second;
};

struct slot_id_f64_f64_pair_map {
    struct slot_id_f64_f64_pair_map_entry *at;
    uint32_t count, room;
};

struct slot_id_option_slot_id_option_pair {
    struct slot_id_option first;
    struct slot_id_option second;
};

struct slot_id_option_slot_id_option_pair_option {
    bool some;
    struct slot_id_option_slot_id_option_pair value;
};

struct properties_properties_option {
    bool some;
    struct properties_properties value;
};

struct field_run_option {
    bool some;
    struct field_run value;
};

struct scroll_port_option {
    bool some;
    struct scroll_port value;
};

struct layout_seam_rect_slot_id_option_pair {
    struct layout_seam_rect first;
    struct slot_id_option second;
};

struct layout_seam_rect_slot_id_option_pair_option {
    bool some;
    struct layout_seam_rect_slot_id_option_pair value;
};

struct splice_edit_x1 {
    struct splice_edit at[1];
};

struct splice_edit_x2 {
    struct splice_edit at[2];
};

struct schedule_group_option {
    bool some;
    struct schedule_group value;
};

struct size_ordered_ordered_slice_unit_ref_pair {
    size_t first;
    const struct ordered_ordered_slice_unit *second;
};

struct size_ordered_ordered_slice_unit_ref_pair_option {
    bool some;
    struct size_ordered_ordered_slice_unit_ref_pair value;
};

struct slice_instances_frame_plan_value_shared_pair {
    struct slice first;
    struct instances_frame_plan_value *second;
};

struct slice_instances_frame_plan_value_shared_pair_option {
    bool some;
    struct slice_instances_frame_plan_value_shared_pair value;
};

struct slice_slot_id_pair_option {
    bool some;
    struct slice_slot_id_pair value;
};

struct slice_u32_instances_context_plan_value_pair_ref_pair {
    struct slice first;
    const struct u32_instances_context_plan_value_pair *second;
};

struct slice_u32_instances_context_plan_value_pair_ref_pair_option {
    bool some;
    struct slice_u32_instances_context_plan_value_pair_ref_pair value;
};

struct size_ordered_ordered_slice_unit_ref_pair_list {
    struct size_ordered_ordered_slice_unit_ref_pair *at;
    uint32_t count, room;
};

struct slice_instances_frame_plan_value_shared_pair_list {
    struct slice_instances_frame_plan_value_shared_pair *at;
    uint32_t count, room;
};

struct i64_x2_constraints_i32_x4_triple {
    struct i64_x2 first;
    struct constraints second;
    struct i32_x4 third;
};

struct owner_block_i64_i64_triple {
    struct owner_block first;
    int64_t second;
    int64_t third;
};

struct owner_block_i64_i64_triple_option {
    bool some;
    struct owner_block_i64_i64_triple value;
};

struct pending_change_option {
    bool some;
    struct pending_change value;
};

struct rope_ref_rope_ref_pair {
    const struct rope *first;
    const struct rope *second;
};

struct rope_rope_pair {
    struct rope first;
    struct rope second;
};

struct pending_splices_option {
    bool some;
    struct pending_splices value;
};

struct slot_id_option_option_option {
    bool some;
    struct slot_id_option_option value;
};

struct edit_record_option {
    bool some;
    struct edit_record value;
};

struct instances_frame_plan_value_ref_list {
    const struct instances_frame_plan_value **at;
    uint32_t count, room;
};

struct slice_local_plan_value_ref_pair {
    struct slice first;
    struct local_plan_value *second;
};

struct slice_local_plan_value_ref_pair_option {
    bool some;
    struct slice_local_plan_value_ref_pair value;
};

struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list {
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *at;
    uint32_t count, room;
};

struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple {
    uint32_t first;
    uint32_t second;
    struct plan_value_list third;
    const struct instances_context_plan_value *fourth;
};

struct schedule_site_size_pair_list {
    struct schedule_site_size_pair *at;
    uint32_t count, room;
};

struct schedule_site_size_pair {
    struct schedule_site first;
    size_t second;
};

struct u32_instances_context_plan_value_pair_option {
    bool some;
    struct u32_instances_context_plan_value_pair value;
};

struct core_style_ir_input_list {
    struct core_style_ir_input *at;
    uint32_t count, room;
};

struct keyed_scalar_x2 {
    struct keyed_scalar at[2];
};

struct u64_slot_id_pair_list {
    struct u64_slot_id_pair *at;
    uint32_t count, room;
};

struct u64_slot_id_pair {
    uint64_t first;
    struct slot_id second;
};

struct u64_slot_id_slice_option_bool_triple_ref_pair_list {
    struct u64_slot_id_slice_option_bool_triple_ref_pair *at;
    uint32_t count, room;
};

struct u64_slot_id_slice_option_bool_triple_ref_pair {
    uint64_t first;
    const struct slot_id_slice_option_bool_triple *second;
};

struct demand_cell_id_list_option {
    bool some;
    struct demand_cell_id_list value;
};

struct properties_field_plan_value_option_pair_list_option {
    bool some;
    struct properties_field_plan_value_option_pair_list value;
};

struct positions_ref_positions_ref_pair {
    const struct positions *first;
    const struct positions *second;
};

struct positions_ref_positions_ref_pair_option {
    bool some;
    struct positions_ref_positions_ref_pair value;
};

struct schedule_site_option {
    bool some;
    struct schedule_site value;
};

struct siblings_leaves_plan_value_refreshed_plan_value_option_pair {
    struct siblings_leaves_plan_value first;
    struct refreshed_plan_value_option second;
};

struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option {
    bool some;
    struct siblings_leaves_plan_value_refreshed_plan_value_option_pair value;
};

struct schedule_group_slice_pair {
    struct schedule_group first;
    struct slice second;
};

struct properties_field_list {
    struct properties_field *at;
    uint32_t count, room;
};

struct unit_core_fault_result {
    bool ok;
    union {
        struct core_fault error;
    };
};

struct u32_list_slot_id_pair_list {
    struct u32_list_slot_id_pair *at;
    uint32_t count, room;
};

struct u32_list_slot_id_pair_list_option {
    bool some;
    struct u32_list_slot_id_pair_list value;
};

struct u32_list_slot_id_pair {
    struct u32_list first;
    struct slot_id second;
};

struct slot_id_view_report_map {
    struct slot_id_view_report_map_entry *at;
    uint32_t count, room;
};

struct slice_slot_id_option_map {
    struct slice_slot_id_option_map_entry *at;
    uint32_t count, room;
};

struct slice_slot_id_option_map_option {
    bool some;
    struct slice_slot_id_option_map value;
};

struct slot_id_u64_slot_id_triple_list {
    struct slot_id_u64_slot_id_triple *at;
    uint32_t count, room;
};

struct slot_id_u64_slot_id_triple {
    struct slot_id first;
    uint64_t second;
    struct slot_id third;
};

struct style_prop_id_x9 {
    struct style_prop_id at[9];
};

struct instances_instances_plan_value_ref_list {
    const struct instances_instances_plan_value **at;
    uint32_t count, room;
};

struct slot_id_properties_field_u16_triple {
    struct slot_id first;
    struct properties_field second;
    uint16_t third;
};

struct slot_id_properties_field_pair {
    struct slot_id first;
    struct properties_field second;
};

struct u8_generated_style_id_style_prop_id_triple_list {
    struct u8_generated_style_id_style_prop_id_triple *at;
    uint32_t count, room;
};

struct u8_generated_style_id_style_prop_id_triple {
    uint8_t first;
    enum generated_style_id second;
    struct style_prop_id third;
};

struct style_prop_id_list {
    struct style_prop_id *at;
    uint32_t count, room;
};

struct style_prop_id_option {
    bool some;
    struct style_prop_id value;
};

struct core_tree_node_plan_value_list_any_box_pair {
    struct core_tree_node_plan_value_list first;
    struct any *second;
};

struct u32_plan_value_list_instances_context_plan_value_triple {
    uint32_t first;
    struct plan_value_list second;
    struct instances_context_plan_value third;
};

struct u32_slice_instances_context_plan_value_u16_size_tuple {
    uint32_t first;
    struct slice second;
    struct instances_context_plan_value third;
    uint16_t fourth;
    size_t fifth;
};

struct u8_u32_list_box_summary_slice_list_tuple_list {
    struct u8_u32_list_box_summary_slice_list_tuple *at;
    uint32_t count, room;
};

struct u8_u32_list_box_summary_slice_list_tuple {
    uint8_t first;
    struct u32_list second;
    struct box_summary third;
    struct slice_list fourth;
};

struct value_style_value_option_x9 {
    struct value_style_value_option at[9];
};

struct slot_id_u8_pair {
    struct slot_id first;
    uint8_t second;
};

struct slot_id_u8_pair_option {
    bool some;
    struct slot_id_u8_pair value;
};

struct slot_id_u8_u32_f32_x4_x3_pair_option_triple {
    struct slot_id first;
    uint8_t second;
    struct u32_f32_x4_x3_pair_option third;
};

struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option {
    bool some;
    struct slot_id_u8_u32_f32_x4_x3_pair_option_triple value;
};

struct u64_instances_context_plan_value_map {
    struct u64_instances_context_plan_value_map_entry *at;
    uint32_t count, room;
};

struct u32_instances_context_plan_value_ref_pair {
    uint32_t first;
    const struct instances_context_plan_value *second;
};

struct u32_instances_context_plan_value_ref_pair_option {
    bool some;
    struct u32_instances_context_plan_value_ref_pair value;
};

struct slot_id_slice_slice_list_plan_value_list_tuple_list {
    struct slot_id_slice_slice_list_plan_value_list_tuple *at;
    uint32_t count, room;
};

struct slot_id_slice_slice_list_plan_value_list_tuple {
    struct slot_id first;
    struct slice second;
    struct slice_list third;
    struct plan_value_list fourth;
};

struct owner_block_option_bool_pair {
    struct owner_block_option first;
    bool second;
};

struct style_prop_id_bool_u64_triple_value_style_value_map {
    struct style_prop_id_bool_u64_triple_value_style_value_map_entry *at;
    uint32_t count, room;
};

struct style_prop_id_bool_u64_triple {
    struct style_prop_id first;
    bool second;
    uint64_t third;
};

struct style_prop_id_bool_pair_slice_value_style_value_map_map {
    struct style_prop_id_bool_pair_slice_value_style_value_map_map_entry *at;
    uint32_t count, room;
};

struct style_prop_id_bool_pair {
    struct style_prop_id first;
    bool second;
};

struct slice_value_style_value_map {
    struct slice_value_style_value_map_entry *at;
    uint32_t count, room;
};

struct style_prop_id_bool_pair_slice_set_map {
    struct style_prop_id_bool_pair_slice_set_map_entry *at;
    uint32_t count, room;
};

struct slot_id_f64_option_pair {
    struct slot_id first;
    struct f64_option second;
};

struct slot_id_f64_option_pair_option {
    bool some;
    struct slot_id_f64_option_pair value;
};

struct slot_id_slot_id_f64_triple {
    struct slot_id first;
    struct slot_id second;
    double third;
};

struct slot_id_slot_id_f64_triple_option {
    bool some;
    struct slot_id_slot_id_f64_triple value;
};

struct properties_field_plan_value_option_pair_mut_list {
    struct properties_field_plan_value_option_pair **at;
    uint32_t count, room;
};

struct slot_id_bool_option_slot_id_option_triple_list {
    struct slot_id_bool_option_slot_id_option_triple *at;
    uint32_t count, room;
};

struct slot_id_bool_option_slot_id_option_triple {
    struct slot_id first;
    struct bool_option second;
    struct slot_id_option third;
};

struct bool_option_slot_id_option_pair {
    struct bool_option first;
    struct slot_id_option second;
};

struct slot_id_f32_f32_pair_option_pair_list {
    struct slot_id_f32_f32_pair_option_pair *at;
    uint32_t count, room;
};

struct slot_id_f32_f32_pair_option_pair {
    struct slot_id first;
    struct f32_f32_pair_option second;
};

struct size_tree_placed_plan_value_pair_list {
    struct size_tree_placed_plan_value_pair *at;
    uint32_t count, room;
};

struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair {
    struct tree_placed_plan_value_list first;
    struct size_tree_placed_plan_value_pair_list second;
};

struct size_tree_placed_plan_value_pair {
    size_t first;
    struct tree_placed_plan_value second;
};

struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple {
    struct tree_placed_plan_value_list first;
    struct size_tree_placed_plan_value_pair_list second;
    struct size_option_list third;
};

struct u32_u8_value_style_value_option_triple_list {
    struct u32_u8_value_style_value_option_triple *at;
    uint32_t count, room;
};

struct u32_u8_value_style_value_option_triple {
    uint32_t first;
    uint8_t second;
    struct value_style_value_option third;
};

struct slot_id_event_kind_plan_value_option_triple_list {
    struct slot_id_event_kind_plan_value_option_triple *at;
    uint32_t count, room;
};

struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair {
    struct slot_id first;
    struct slot_id_event_kind_plan_value_option_triple_list second;
};

struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option {
    bool some;
    struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair value;
};

struct slot_id_event_kind_plan_value_option_triple {
    struct slot_id first;
    enum event_kind second;
    struct plan_value_option third;
};

struct scene_target_slot_id_pair {
    struct scene_target first;
    struct slot_id second;
};

struct scene_target_slot_id_pair_option {
    bool some;
    struct scene_target_slot_id_pair value;
};

struct closure_8 {
    bool (*call)(void *context, struct layout_driver *, struct layout_driver **out, struct slice *error);
    void *context;
};

struct u32_slot_id_map {
    struct u32_slot_id_map_entry *at;
    uint32_t count, room;
};

struct u32_properties_properties_bool_pair_map {
    struct u32_properties_properties_bool_pair_map_entry *at;
    uint32_t count, room;
};

struct slot_id_u32_f32_x4_pair_map {
    struct slot_id_u32_f32_x4_pair_map_entry *at;
    uint32_t count, room;
};

struct slot_id_u32_pair_set {
    struct slot_id_u32_pair *at;
    uint32_t count, room;
};

struct slot_id_u64_option_x2_map {
    struct slot_id_u64_option_x2_map_entry *at;
    uint32_t count, room;
};

struct slot_id_u64_option_x2_map_option {
    bool some;
    struct slot_id_u64_option_x2_map value;
};

struct slot_id_u32_scene_delta_text_pair_map {
    struct slot_id_u32_scene_delta_text_pair_map_entry *at;
    uint32_t count, room;
};

struct u32_scene_delta_text_pair {
    uint32_t first;
    struct scene_delta_text second;
};

struct slot_id_u32_pair_f64_x2_map {
    struct slot_id_u32_pair_f64_x2_map_entry *at;
    uint32_t count, room;
};

struct slot_id_slot_id_slot_id_list_triple {
    struct slot_id first;
    struct slot_id second;
    struct slot_id_list third;
};

struct slot_id_slot_id_slot_id_list_triple_option {
    bool some;
    struct slot_id_slot_id_slot_id_list_triple value;
};

struct u32_x2_button_metrics_shared_pair {
    struct u32_x2 first;
    struct button_metrics *second;
};

struct u32_x2_button_metrics_shared_pair_option {
    bool some;
    struct u32_x2_button_metrics_shared_pair value;
};

struct owned_text_run_list_owned_text_run_list_mut_pair {
    struct owned_text_run_list first;
    struct owned_text_run_list *second;
};

struct computed_style_shared_style_box_style_shared_pair {
    struct computed_style *first;
    struct style_box_style *second;
};

struct computed_style_shared_style_box_style_shared_pair_option {
    bool some;
    struct computed_style_shared_style_box_style_shared_pair value;
};

struct slot_id_constraints_pair {
    struct slot_id first;
    struct constraints second;
};

struct slot_id_constraints_pair_option {
    bool some;
    struct slot_id_constraints_pair value;
};

struct slot_id_option_bool_pair {
    struct slot_id_option first;
    bool second;
};

struct measurement_core_fault_result {
    bool ok;
    union {
        struct measurement value;
        struct core_fault error;
    };
};

struct measurement_core_fault_result_option {
    bool some;
    struct measurement_core_fault_result value;
};

struct owner_block_i64_i64_triple_option_padding_path_pair {
    struct owner_block_i64_i64_triple_option first;
    struct padding_path second;
};

struct slot_id_owner_block_ref_i64_i64_triple_option_map {
    struct slot_id_owner_block_ref_i64_i64_triple_option_map_entry *at;
    uint32_t count, room;
};

struct owner_block_ref_i64_i64_triple {
    const struct owner_block *first;
    int64_t second;
    int64_t third;
};

struct owner_block_ref_i64_i64_triple_option {
    bool some;
    struct owner_block_ref_i64_i64_triple value;
};

struct slot_id_layout_point_pair_list {
    struct slot_id_layout_point_pair *at;
    uint32_t count, room;
};

struct slot_id_layout_point_pair {
    struct slot_id first;
    struct layout_point second;
};

struct slot_id_u8_map {
    struct slot_id_u8_map_entry *at;
    uint32_t count, room;
};

struct node_key_node_key_option_computed_style_shared_triple {
    struct node_key first;
    struct node_key_option second;
    struct computed_style *third;
};

struct measurement_option {
    bool some;
    struct measurement value;
};

struct slot_id_slot_id_pair {
    struct slot_id first;
    struct slot_id second;
};

struct slot_id_slot_id_pair_option {
    bool some;
    struct slot_id_slot_id_pair value;
};

struct slot_id_bool_map {
    struct slot_id_bool_map_entry *at;
    uint32_t count, room;
};

struct slot_id_list_size_list_pair {
    struct slot_id_list first;
    struct size_list second;
};

struct slot_id_slice_pair_list {
    struct slot_id_slice_pair *at;
    uint32_t count, room;
};

struct slot_id_slice_pair_list_option {
    bool some;
    struct slot_id_slice_pair_list value;
};

struct scene_delta_text_ref_scene_delta_text_ref_pair {
    const struct scene_delta_text *first;
    const struct scene_delta_text *second;
};

struct scene_delta_text_ref_scene_delta_text_ref_pair_option {
    bool some;
    struct scene_delta_text_ref_scene_delta_text_ref_pair value;
};

struct constraints_body_font_pair {
    struct constraints first;
    struct body_font second;
};

struct constraints_body_font_pair_option {
    bool some;
    struct constraints_body_font_pair value;
};

struct computed_style_option {
    bool some;
    struct computed_style value;
};

struct slot_id_set_option {
    bool some;
    struct slot_id_set value;
};

struct slot_id_stacking_inputs_pair_list_option {
    bool some;
    struct slot_id_stacking_inputs_pair_list value;
};

struct slot_id_u32_pair_core_fault_result_list {
    struct slot_id_u32_pair_core_fault_result *at;
    uint32_t count, room;
};

struct slot_id_u32_pair_core_fault_result {
    bool ok;
    union {
        struct slot_id_u32_pair value;
        struct core_fault error;
    };
};

struct slot_id_bool_slot_id_option_triple_list {
    struct slot_id_bool_slot_id_option_triple *at;
    uint32_t count, room;
};

struct slot_id_bool_slot_id_option_triple {
    struct slot_id first;
    bool second;
    struct slot_id_option third;
};

struct slot_id_bool_slot_id_option_pair_option_pair_list {
    struct slot_id_bool_slot_id_option_pair_option_pair *at;
    uint32_t count, room;
};

struct bool_slot_id_option_pair {
    bool first;
    struct slot_id_option second;
};

struct bool_slot_id_option_pair_option {
    bool some;
    struct bool_slot_id_option_pair value;
};

struct slot_id_bool_slot_id_option_pair_option_pair {
    struct slot_id first;
    struct bool_slot_id_option_pair_option second;
};

struct slot_id_plan_value_x3_pair {
    struct slot_id first;
    struct plan_value_x3 second;
};

struct slot_id_plan_value_x3_pair_option {
    bool some;
    struct slot_id_plan_value_x3_pair value;
};

struct slot_id_u32_u32_triple_list {
    struct slot_id_u32_u32_triple *at;
    uint32_t count, room;
};

struct slot_id_u32_u32_triple {
    struct slot_id first;
    uint32_t second;
    uint32_t third;
};

struct named_row_list {
    struct named_row *at;
    uint32_t count, room;
};

struct layout_kind_list {
    enum layout_kind *at;
    uint32_t count, room;
};

struct button_key_measurement_map_entry {
    struct button_key key;
    struct measurement value;
};

struct slot_id_view_regions_map_entry {
    struct slot_id key;
    struct view_regions value;
};

struct slot_id_u32_map_entry {
    struct slot_id key;
    uint32_t value;
};

struct slot_id_size_map_entry {
    struct slot_id key;
    size_t value;
};

struct size_directory_directory_unit_map_entry {
    size_t key;
    struct directory_directory_unit value;
};

struct slot_id_slice_map_entry {
    struct slot_id key;
    struct slice value;
};

struct slot_id_f32_f32_pair_map_entry {
    struct slot_id key;
    struct f32_f32_pair value;
};

struct slot_id_f32_i32_pair_map_entry {
    struct slot_id key;
    struct f32_i32_pair value;
};

struct slot_id_owned_text_run_list_map_entry {
    struct slot_id key;
    struct owned_text_run_list value;
};

struct slot_id_f32_x2_map_entry {
    struct slot_id key;
    struct f32_x2 value;
};

struct slot_id_i32_x2_map_entry {
    struct slot_id key;
    struct i32_x2 value;
};

struct slot_id_i32_option_x4_map_entry {
    struct slot_id key;
    struct i32_option_x4 value;
};

struct slot_id_i32_i32_option_pair_map_entry {
    struct slot_id key;
    struct i32_i32_option_pair value;
};

struct slot_id_owner_block_map_entry {
    struct slot_id key;
    struct owner_block value;
};

struct slot_id_slot_id_list_map_entry {
    struct slot_id key;
    struct slot_id_list value;
};

struct slot_id_u32_option_u32_option_pair_map_entry {
    struct slot_id key;
    struct u32_option_u32_option_pair value;
};

struct slot_id_lines_id_map_entry {
    struct slot_id key;
    struct lines_id value;
};

struct slot_id_node_key_list_map_entry {
    struct slot_id key;
    struct node_key_list value;
};

struct slot_id_stacking_inputs_map_entry {
    struct slot_id key;
    struct stacking_inputs value;
};

struct slice_slot_id_map_entry {
    struct slice key;
    struct slot_id value;
};

struct size_bindings_readers_map_entry {
    size_t key;
    struct bindings_readers value;
};

struct slot_id_scene_delta_text_map_entry {
    struct slot_id key;
    struct scene_delta_text value;
};

struct slot_id_f64_f64_pair_map_entry {
    struct slot_id key;
    struct f64_f64_pair value;
};

struct slot_id_view_report_map_entry {
    struct slot_id key;
    struct view_report value;
};

struct slice_slot_id_option_map_entry {
    struct slice key;
    struct slot_id_option value;
};

struct u64_instances_context_plan_value_map_entry {
    uint64_t key;
    struct instances_context_plan_value value;
};

struct style_prop_id_bool_u64_triple_value_style_value_map_entry {
    struct style_prop_id_bool_u64_triple key;
    struct value_style_value value;
};

struct style_prop_id_bool_pair_slice_value_style_value_map_map_entry {
    struct style_prop_id_bool_pair key;
    struct slice_value_style_value_map value;
};

struct slice_value_style_value_map_entry {
    struct slice key;
    struct value_style_value value;
};

struct style_prop_id_bool_pair_slice_set_map_entry {
    struct style_prop_id_bool_pair key;
    struct slice_set value;
};

struct u32_slot_id_map_entry {
    uint32_t key;
    struct slot_id value;
};

struct u32_properties_properties_bool_pair_map_entry {
    uint32_t key;
    struct properties_properties_bool_pair value;
};

struct slot_id_u32_f32_x4_pair_map_entry {
    struct slot_id key;
    struct u32_f32_x4_pair value;
};

struct slot_id_u64_option_x2_map_entry {
    struct slot_id key;
    struct u64_option_x2 value;
};

struct slot_id_u32_scene_delta_text_pair_map_entry {
    struct slot_id key;
    struct u32_scene_delta_text_pair value;
};

struct slot_id_u32_pair_f64_x2_map_entry {
    struct slot_id_u32_pair key;
    struct f64_x2 value;
};

struct slot_id_owner_block_ref_i64_i64_triple_option_map_entry {
    struct slot_id key;
    struct owner_block_ref_i64_i64_triple_option value;
};

struct slot_id_u8_map_entry {
    struct slot_id key;
    uint8_t value;
};

struct slot_id_bool_map_entry {
    struct slot_id key;
    bool value;
};

#include "support.h"
#include "debug.h"

// ---- exact-plan/out/format.rs ---

// A collision only costs a miss. Zero slots bypass the cache.
struct binding_cache_properties_field_option_slice_result binding_cache_properties_field_option_slice_result_new(size_t count);
// Reuse a fact only for the same property, written bit and expression range.
bool binding_cache_properties_field_option_slice_result_get_or_insert_with(struct binding_cache_properties_field_option_slice_result *self, struct bindings_row row, bool (*make)(void *context, struct properties_field_option *out, struct slice *error), void *context, struct properties_field_option *out, struct slice *error);
// ---- layout/api/src/fragment.rs ----------------------------------------------------------------

// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_slot_id_box(const struct fragment_arena *self, struct pages_page_slot_id_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_slot_id(const struct fragment_arena *self, struct slot_id_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_slot_id_f32_x2_pair(const struct fragment_arena *self, struct slot_id_f32_x2_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_slot_id_node_key_list_pair(const struct fragment_arena *self, struct slot_id_node_key_list_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_slot_id_lines_id_pair(const struct fragment_arena *self, struct slot_id_lines_id_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_slot_id_box(struct pages_page_slot_id_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_slot_id(struct slot_id_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_slot_id_f32_x2_pair(struct slot_id_f32_x2_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_slot_id_node_key_list_pair(struct slot_id_node_key_list_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_slot_id_lines_id_pair(struct slot_id_lines_id_pair_list values);
// ---- layout/api/src/pages.rs -------------------------------------------------------------------

struct layout_pages_pages_slot_id layout_pages_pages_slot_id_default(void);
struct slot_id_option layout_pages_pages_slot_id_get(struct layout_pages_pages_slot_id *self, unsigned __int128 key);
struct slot_id *layout_pages_pages_slot_id_get_mut(struct layout_pages_pages_slot_id *self, unsigned __int128 key);
// `get` as one body for each table and key: for a caller off a solver's path, which then holds a
// call and not the lookup.
struct slot_id_option layout_pages_pages_slot_id_find(struct layout_pages_pages_slot_id *self, unsigned __int128 key);
struct slot_id_option layout_pages_pages_slot_id_insert(struct layout_pages_pages_slot_id *self, unsigned __int128 key, struct slot_id value);
struct slot_id_option layout_pages_pages_slot_id_remove(struct layout_pages_pages_slot_id *self, unsigned __int128 key);
struct slot_id_option layout_pages_pages_slot_id_remove_if(struct layout_pages_pages_slot_id *self, unsigned __int128 key, bool (*predicate)(void *context, struct slot_id), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct slot_id_option layout_pages_pages_slot_id_vacate_slot_id(struct layout_pages_pages_slot_id *self, unsigned __int128 key, struct slot_id_option (*take)(void *context, struct slot_id_option *), void *context);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_slot_id_retire(struct layout_pages_pages_slot_id self, const struct fragment_arena *arena);
// ---- scene/src/placement.rs --------------------------------------------------------------------

// Project layout and transformed frames in scene order. The engine supplies the live slot,
// parent, authored name and scroll travel for each mounted node.
struct slice_f64_x4_map_slice_f64_x4_map_pair scene_tables_action_frames(const struct scene_tables *self, struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option (*read)(void *context, const struct scene_node *), void *context);
// ---- scene/src/stacking.rs ---------------------------------------------------------------------

struct scene_stacking_retained_slot_id scene_stacking_retained_slot_id_new(uint64_t *written);
void scene_stacking_retained_slot_id_insert(struct scene_stacking_retained_slot_id *self, struct slot_id id, struct stacking_inputs inputs);
void scene_stacking_retained_slot_id_remove(struct scene_stacking_retained_slot_id *self, struct slot_id id);
struct stacking_inputs_option scene_stacking_retained_slot_id_get(const struct scene_stacking_retained_slot_id *self, struct slot_id id);
bool scene_stacking_retained_slot_id_is_empty(const struct scene_stacking_retained_slot_id *self);
void scene_stacking_retained_slot_id_count(const struct scene_stacking_retained_slot_id *self, uint64_t entries);
struct scene_stacking_retained_slot_id scene_stacking_retained_slot_id_clone(const struct scene_stacking_retained_slot_id *self);
// ---- exact-core/out/fonts.rs ---

#if EXACT_MATERIAL_TYPE
extern const struct size_size_pair_list MATERIAL;
enum : size_t { BODY_SP = 3 };
#endif
// ---- exact-core/out/fonts.rs ---

extern const struct slice_slice_pair_list NAMED_NAMES;
enum : size_t { BODY_COUNT = 13 };
extern const struct f32_list BODIES;
extern const struct named_row_list NAMED_ROWS;
extern const struct u16_list NAMED_HEADING;
enum : size_t { IOS_COLUMN = 1 };
#if EXACT_APPLE
enum : size_t { MAC_COLUMN = 2 };
#endif
extern const struct i32_list BUTTON_SIZE;
extern const struct u32_u32_pair_list INSET_SHADES;
extern const struct f32_x13_list LENGTHS;
extern const struct u8_list MATERIAL_SP;
// ---- engine/core/src/codec.rs ------------------------------------------------------------------

extern const struct key_bytes KEY_BYTES_EMPTY;
bool key_bytes_from_slice(struct u8_list key, struct key_bytes *out, struct core_fault *error);
struct u8_list key_bytes_as_slice(const struct key_bytes *self);
struct codec_entry_list bucket_entries(const struct bucket *self);
bool bucket_push(struct bucket *self, struct codec_entry entry, struct core_fault *error);
void codec_work_add(const struct codec_work *self, uint64_t _n);
struct size_option codec_work_find(const struct codec_work *self, struct codec_entry_list entries, struct u8_list key);
struct keyed_index keyed_index_new(uint64_t session_seed);
uint64_t keyed_index_hash(const struct keyed_index *self, struct u8_list key);
bool keyed_index_increment(struct keyed_index *self, struct u8_list key, struct core_fault *error);
bool keyed_index_upsert(struct keyed_index *self, struct u8_list key, size_t value, bool add, struct core_fault *error);
void keyed_index_decrement(struct keyed_index *self, struct u8_list key);
// ---- engine/core/src/demand.rs -----------------------------------------------------------------

bool demand_value_integer(struct demand_value self, int64_t *out, struct core_fault *error);
bool demand_value_boolean(struct demand_value self, bool *out, struct core_fault *error);
bool demand_expr_guarded(struct demand_expr self);
struct demand_cell_id demand_expr_first(struct demand_expr self);
bool demand_expr_second(struct demand_expr self, struct demand_value first, struct demand_cell_id_option *out, struct core_fault *error);
bool demand_expr_eval(struct demand_expr self, bool (*read)(void *context, struct demand_cell_id, struct demand_value *out, struct core_fault *error), void *context, struct demand_value *out, struct core_fault *error);
bool demand_push_demand_candidate(struct demand_candidate_list *v, struct demand_candidate item, struct core_fault *error);
bool demand_push_demand_cell(struct demand_cell_list *v, struct demand_cell item, struct core_fault *error);
bool demand_push_demand_cell_id(struct demand_cell_id_list *v, struct demand_cell_id item, struct core_fault *error);
bool demand_push_demand_change(struct demand_change_list *v, struct demand_change item, struct core_fault *error);
bool demand_push_demand_cell_id_port_option_pair(struct demand_cell_id_port_option_pair_list *v, struct demand_cell_id_port_option_pair item, struct core_fault *error);
bool demand_push_demand_cell_id_demand_value_pair(struct demand_cell_id_demand_value_pair_list *v, struct demand_cell_id_demand_value_pair item, struct core_fault *error);
bool demand_push_demand_cell_id_root_kind_pair(struct demand_cell_id_root_kind_pair_list *v, struct demand_cell_id_root_kind_pair item, struct core_fault *error);
bool demand_graph_define(struct demand_graph *self, struct demand_expr_option expr, struct core_demand_sample_option source, struct slot_id_option output, struct demand_cell_id *out, struct core_fault *error);
bool demand_graph_get(const struct demand_graph *self, struct demand_cell_id id, const struct demand_cell **out, struct core_fault *error);
bool demand_graph_edit(struct demand_graph *self, struct demand_cell_id id, struct txn_journal *journal, struct cell_state **out, struct core_fault *error);
bool demand_graph_restore(struct demand_graph *self, struct demand_cell_id id, struct cell_state state, struct touch_stamp previous, struct core_fault *error);
void demand_turn_begin(struct demand_turn *self, struct journal_revision revision, struct dedup_stamp stamp);
void demand_turn_clear(struct demand_turn *self);
bool demand_turn_index(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id, size_t *out, struct core_fault *error);
struct core_demand_sample demand_turn_sample(const struct demand_turn *self, struct demand_value value, struct memo_option committed);
bool demand_turn_pull(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id, size_t depth, struct core_demand_sample *out, struct core_fault *error);
// ---- engine/core/src/demand/bindings.rs --------------------------------------------------------

void bindings_readers_insert(struct bindings_readers *self, size_t binding);
void bindings_readers_remove(struct bindings_readers *self, size_t binding);
// The readers in ascending order.
struct size_list bindings_readers_iter(const struct bindings_readers *self);
struct bindings_candidate_plan_value bindings_candidate_plan_value_default(void);
// Authored slots precede the graph's private derive cells.
struct u32_list bindings_candidate_plan_value_written(const struct bindings_candidate_plan_value *self, size_t slots);
struct dependency_order dependency_order_new(size_t n);
void dependency_order_reads(struct dependency_order *self, size_t body, size_t source);
struct size_list_option dependency_order_finish(struct dependency_order self);
// Bodies in dependency order, excluding cycles and their dependents.
struct size_list dependency_order_resolvable(struct dependency_order self);
// ---- engine/core/src/demand/edges.rs -----------------------------------------------------------

struct port port_new(struct demand_cell_id reader, size_t index);
struct demand_cell_id port_reader(struct port self);
size_t port_index(struct port self);
bool cell_state_rooted(const struct cell_state *self);
bool cell_state_unused(const struct cell_state *self);
bool demand_graph_edge(const struct demand_graph *self, struct port port, struct edges_edge *out, struct core_fault *error);
bool demand_graph_proof(struct demand_graph *self, struct demand_cell_id id, bool add, struct txn_journal *journal, struct core_fault *error);
bool demand_graph_root(struct demand_graph *self, struct demand_cell_id id, enum root_kind kind, bool add, struct txn_journal *journal, struct core_fault *error);
bool demand_graph_neighbour(struct demand_graph *self, struct port port, struct txn_journal *journal, struct edges_edge **out, struct core_fault *error);
bool demand_graph_link(struct demand_graph *self, struct port port, struct demand_cell_id input, struct txn_journal *journal, struct core_fault *error);
bool demand_graph_unlink(struct demand_graph *self, struct port port, struct txn_journal *journal, struct demand_cell_id *out, struct core_fault *error);
bool demand_graph_retire(struct demand_graph *self, struct demand_cell_id_list *work, struct txn_journal *journal, struct core_fault *error);
// One live reader suffices. Prove a guarded path from its root inward before testing equality
// here, even when this cell has many readers.
bool demand_turn_live(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id, bool *out, struct core_fault *error);
bool demand_turn_mark(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id, struct core_fault *error);
bool demand_turn_readers(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id, struct core_fault *error);
// Remove obsolete links before installing the final DAG. An old operand can become a reader of
// its old caller when a guard changes direction.
bool demand_turn_reconcile(struct demand_turn *self, struct demand_graph *graph, struct txn_journal *journal, struct core_fault *error);
// ---- engine/core/src/demand/phases.rs ----------------------------------------------------------

// Reserve the scalar cells a stateful plan will define before its first turn.
bool core_session_reserve_cells(struct core_session *self, size_t count, struct core_fault *error);
bool core_session_source(struct core_session *self, struct demand_value value, struct demand_cell_id *out, struct core_fault *error);
bool core_session_derive(struct core_session *self, struct demand_expr expr, struct demand_cell_id *out, struct core_fault *error);
// A removed node ends the mounted bindings that write it and leaves the index, in the removing
// turn and journaled with it, so no subscription outlives its node and the index holds live nodes
// only (`1190/binding-lifetime`).
bool core_session_end_bindings(struct core_session *self, struct slot_id node, struct core_fault *error);
// Whether `id` is a binding of a live node whose removal no turn has staged.
bool core_session_bound(const struct core_session *self, struct demand_cell_id id, struct slot_id node);
bool core_session_attach(struct core_session *self, struct demand_cell_id id, enum root_kind kind, struct core_fault *error);
size_t core_session_scope_mark(const struct core_session *self);
bool core_session_end_scope(struct core_session *self, size_t start, struct core_fault *error);
bool core_session_root_read(struct core_session *self, struct demand_cell_id id, enum root_kind kind, struct demand_value *out, struct core_fault *error);
bool core_session_check_write(const struct core_session *self, struct demand_cell_id id, struct demand_value value, struct demand_value *out, struct core_fault *error);
bool core_session_merge_overlay(struct core_session *self, struct core_fault *error);
bool core_session_settle_demand(struct core_session *self, struct core_fault *error);
bool core_session_notify(struct core_session *self, struct demand_cell_id id, struct core_demand_sample sample, struct core_fault *error);
void core_session_commit_demand(struct core_session *self);
bool core_turn_read_cell(struct core_turn *self, struct demand_cell_id id, struct demand_value *out, struct core_fault *error);
bool core_turn_write_cell(struct core_turn *self, struct demand_cell_id id, struct demand_value value, struct core_fault *error);
bool core_turn_retain(struct core_turn *self, struct demand_cell_id id, enum root_kind kind, struct core_fault *error);
// ---- engine/core/src/directory.rs --------------------------------------------------------------

struct directory_directory_u32 directory_directory_u32_clone(const struct directory_directory_u32 *self);
struct directory_directory_size directory_directory_size_clone(const struct directory_directory_size *self);
struct directory_directory_size_set_shared directory_directory_size_set_shared_clone(const struct directory_directory_size_set_shared *self);
struct directory_directory_forest_window_shared directory_directory_forest_window_shared_clone(const struct directory_directory_forest_window_shared *self);
struct directory_directory_properties_field_plan_value_option_pair_list directory_directory_properties_field_plan_value_option_pair_list_clone(const struct directory_directory_properties_field_plan_value_option_pair_list *self);
struct directory_directory_u32_range directory_directory_u32_range_clone(const struct directory_directory_u32_range *self);
struct directory_directory_bucket directory_directory_bucket_clone(const struct directory_directory_bucket *self);
struct directory_directory_collection_group directory_directory_collection_group_clone(const struct directory_directory_collection_group *self);
struct directory_directory_keyed_row directory_directory_keyed_row_clone(const struct directory_directory_keyed_row *self);
struct directory_directory_extended directory_directory_extended_clone(const struct directory_directory_extended *self);
struct directory_directory_counted_order_tree directory_directory_counted_order_tree_clone(const struct directory_directory_counted_order_tree *self);
struct directory_directory_name_bucket directory_directory_name_bucket_clone(const struct directory_directory_name_bucket *self);
struct directory_directory_slot_id directory_directory_slot_id_clone(const struct directory_directory_slot_id *self);
struct directory_directory_child_order directory_directory_child_order_clone(const struct directory_directory_child_order *self);
struct directory_directory_window_window directory_directory_window_window_clone(const struct directory_directory_window_window *self);
struct directory_directory_unit directory_directory_unit_clone(const struct directory_directory_unit *self);
struct directory_directory_slot_id_slice_option_bool_triple directory_directory_slot_id_slice_option_bool_triple_clone(const struct directory_directory_slot_id_slice_option_bool_triple *self);
struct directory_directory_u32 directory_directory_u32_default(void);
struct directory_directory_u64 directory_directory_u64_default(void);
struct directory_directory_size directory_directory_size_default(void);
struct directory_directory_size_set_shared directory_directory_size_set_shared_default(void);
struct directory_directory_forest_window_shared directory_directory_forest_window_shared_default(void);
struct directory_directory_demand_cell_id_list directory_directory_demand_cell_id_list_default(void);
struct directory_directory_properties_field_plan_value_option_pair_list directory_directory_properties_field_plan_value_option_pair_list_default(void);
struct directory_directory_bucket directory_directory_bucket_default(void);
struct directory_directory_collection_group directory_directory_collection_group_default(void);
struct directory_directory_keyed_row directory_directory_keyed_row_default(void);
struct directory_directory_extended directory_directory_extended_default(void);
struct directory_directory_counted_order_tree directory_directory_counted_order_tree_default(void);
struct directory_directory_name_bucket directory_directory_name_bucket_default(void);
struct directory_directory_slot_id directory_directory_slot_id_default(void);
struct directory_directory_child_order directory_directory_child_order_default(void);
struct directory_directory_window_window directory_directory_window_window_default(void);
struct directory_directory_unit directory_directory_unit_default(void);
struct directory_directory_slot_id_slice_option_bool_triple directory_directory_slot_id_slice_option_bool_triple_default(void);
bool directory_directory_size_set_shared_is_empty(const struct directory_directory_size_set_shared *self);
bool directory_directory_forest_window_shared_is_empty(const struct directory_directory_forest_window_shared *self);
bool directory_directory_properties_field_plan_value_option_pair_list_is_empty(const struct directory_directory_properties_field_plan_value_option_pair_list *self);
bool directory_directory_keyed_row_is_empty(const struct directory_directory_keyed_row *self);
bool directory_directory_slot_id_is_empty(const struct directory_directory_slot_id *self);
bool directory_directory_unit_is_empty(const struct directory_directory_unit *self);
struct u64_size_pair_list directory_directory_size_iter(const struct directory_directory_size *self);
struct u64_slot_id_pair_list directory_directory_slot_id_iter(const struct directory_directory_slot_id *self);
struct u64_list directory_directory_unit_iter(const struct directory_directory_unit *self);
struct u64_slot_id_slice_option_bool_triple_ref_pair_list directory_directory_slot_id_slice_option_bool_triple_iter(const struct directory_directory_slot_id_slice_option_bool_triple *self);
struct u32_option directory_directory_u32_get(const struct directory_directory_u32 *self, uint64_t key);
struct u64_option directory_directory_u64_get(const struct directory_directory_u64 *self, uint64_t key);
struct size_option directory_directory_size_get(const struct directory_directory_size *self, uint64_t key);
struct size_set *directory_directory_size_set_shared_get(const struct directory_directory_size_set_shared *self, uint64_t key);
struct demand_cell_id_list_option directory_directory_demand_cell_id_list_get(const struct directory_directory_demand_cell_id_list *self, uint64_t key);
struct properties_field_plan_value_option_pair_list_option directory_directory_properties_field_plan_value_option_pair_list_get(const struct directory_directory_properties_field_plan_value_option_pair_list *self, uint64_t key);
const struct collection_group *directory_directory_collection_group_get(const struct directory_directory_collection_group *self, uint64_t key);
const struct keyed_row *directory_directory_keyed_row_get(const struct directory_directory_keyed_row *self, uint64_t key);
const struct extended *directory_directory_extended_get(const struct directory_directory_extended *self, uint64_t key);
const struct counted_order_tree *directory_directory_counted_order_tree_get(const struct directory_directory_counted_order_tree *self, uint64_t key);
const struct name_bucket *directory_directory_name_bucket_get(const struct directory_directory_name_bucket *self, uint64_t key);
struct slot_id_option directory_directory_slot_id_get(const struct directory_directory_slot_id *self, uint64_t key);
const struct child_order *directory_directory_child_order_get(const struct directory_directory_child_order *self, uint64_t key);
const struct window_window *directory_directory_window_window_get(const struct directory_directory_window_window *self, uint64_t key);
const struct slot_id_slice_option_bool_triple *directory_directory_slot_id_slice_option_bool_triple_get(const struct directory_directory_slot_id_slice_option_bool_triple *self, uint64_t key);
uint32_t *directory_directory_u32_get_mut(struct directory_directory_u32 *self, uint64_t key);
uint64_t *directory_directory_u64_get_mut(struct directory_directory_u64 *self, uint64_t key);
size_t *directory_directory_size_get_mut(struct directory_directory_size *self, uint64_t key);
struct properties_field_plan_value_option_pair_list *directory_directory_properties_field_plan_value_option_pair_list_get_mut(struct directory_directory_properties_field_plan_value_option_pair_list *self, uint64_t key);
struct bucket *directory_directory_bucket_get_mut(struct directory_directory_bucket *self, uint64_t key);
struct collection_group *directory_directory_collection_group_get_mut(struct directory_directory_collection_group *self, uint64_t key);
struct keyed_row *directory_directory_keyed_row_get_mut(struct directory_directory_keyed_row *self, uint64_t key);
struct name_bucket *directory_directory_name_bucket_get_mut(struct directory_directory_name_bucket *self, uint64_t key);
struct slot_id_slice_option_bool_triple *directory_directory_slot_id_slice_option_bool_triple_get_mut(struct directory_directory_slot_id_slice_option_bool_triple *self, uint64_t key);
bool directory_directory_counted_order_tree_get_or_insert_with(struct directory_directory_counted_order_tree *self, uint64_t key, bool (*make)(void *context, struct counted_order_tree *out, struct core_fault *error), void *context, struct counted_order_tree **out, struct core_fault *error);
void directory_directory_u32_put(struct directory_directory_u32 *self, uint64_t key, uint32_t value);
void directory_directory_u64_put(struct directory_directory_u64 *self, uint64_t key, uint64_t value);
void directory_directory_size_put(struct directory_directory_size *self, uint64_t key, size_t value);
void directory_directory_size_set_shared_put(struct directory_directory_size_set_shared *self, uint64_t key, struct size_set *value);
void directory_directory_demand_cell_id_list_put(struct directory_directory_demand_cell_id_list *self, uint64_t key, struct demand_cell_id_list value);
void directory_directory_properties_field_plan_value_option_pair_list_put(struct directory_directory_properties_field_plan_value_option_pair_list *self, uint64_t key, struct properties_field_plan_value_option_pair_list value);
void directory_directory_bucket_put(struct directory_directory_bucket *self, uint64_t key, struct bucket value);
void directory_directory_collection_group_put(struct directory_directory_collection_group *self, uint64_t key, struct collection_group value);
void directory_directory_keyed_row_put(struct directory_directory_keyed_row *self, uint64_t key, struct keyed_row value);
void directory_directory_extended_put(struct directory_directory_extended *self, uint64_t key, struct extended value);
void directory_directory_name_bucket_put(struct directory_directory_name_bucket *self, uint64_t key, struct name_bucket value);
void directory_directory_slot_id_put(struct directory_directory_slot_id *self, uint64_t key, struct slot_id value);
void directory_directory_child_order_put(struct directory_directory_child_order *self, uint64_t key, struct child_order value);
void directory_directory_unit_put(struct directory_directory_unit *self, uint64_t key);
void directory_directory_slot_id_slice_option_bool_triple_put(struct directory_directory_slot_id_slice_option_bool_triple *self, uint64_t key, struct slot_id_slice_option_bool_triple value);
// Keep the prepared entries and splice in disjoint subtrees as a unit.
void directory_directory_properties_field_plan_value_option_pair_list_overlay(struct directory_directory_properties_field_plan_value_option_pair_list *self, struct directory_directory_properties_field_plan_value_option_pair_list incoming);
void directory_directory_u32_remove(struct directory_directory_u32 *self, uint64_t key);
void directory_directory_size_remove(struct directory_directory_size *self, uint64_t key);
void directory_directory_size_set_shared_remove(struct directory_directory_size_set_shared *self, uint64_t key);
void directory_directory_forest_window_shared_remove(struct directory_directory_forest_window_shared *self, uint64_t key);
void directory_directory_demand_cell_id_list_remove(struct directory_directory_demand_cell_id_list *self, uint64_t key);
void directory_directory_properties_field_plan_value_option_pair_list_remove(struct directory_directory_properties_field_plan_value_option_pair_list *self, uint64_t key);
void directory_directory_bucket_remove(struct directory_directory_bucket *self, uint64_t key);
void directory_directory_collection_group_remove(struct directory_directory_collection_group *self, uint64_t key);
void directory_directory_keyed_row_remove(struct directory_directory_keyed_row *self, uint64_t key);
void directory_directory_extended_remove(struct directory_directory_extended *self, uint64_t key);
void directory_directory_counted_order_tree_remove(struct directory_directory_counted_order_tree *self, uint64_t key);
void directory_directory_name_bucket_remove(struct directory_directory_name_bucket *self, uint64_t key);
void directory_directory_slot_id_remove(struct directory_directory_slot_id *self, uint64_t key);
void directory_directory_child_order_remove(struct directory_directory_child_order *self, uint64_t key);
void directory_directory_window_window_remove(struct directory_directory_window_window *self, uint64_t key);
void directory_directory_unit_remove(struct directory_directory_unit *self, uint64_t key);
// ---- engine/core/src/door.rs -------------------------------------------------------------------

void door_ticket_close(struct door_ticket *self, struct capability_record cap, struct u32_option *free, uint32_t *timers);
struct completion_door completion_door_new(uint64_t session_id);
bool completion_door_owner(const struct completion_door *self, struct scope_id scope, enum door_owner_kind *out, enum door_verdict *error);
bool completion_door_issue(struct completion_door *self, struct scope_id scope_id, enum capability_class class, struct capability_record *out, struct core_fault *error);
struct ticket_preimage completion_door_preimage(const struct completion_door *self, uint32_t slot);
bool completion_door_issue_ui(struct completion_door *self, enum capability_class class, struct txn_journal *journal, struct capability_record *out, struct core_fault *error);
bool completion_door_cancel_in_turn(struct completion_door *self, struct capability_record cap, struct txn_journal *journal, struct core_fault *error);
bool completion_door_restore(struct completion_door *self, struct ticket_preimage image, struct core_fault *error);
void completion_door_close(struct completion_door *self, struct capability_record cap);
bool completion_door_current(const struct completion_door *self, struct capability_record cap, struct capability_record *out, enum door_verdict *error);
bool completion_door_validate(struct completion_door *self, struct capability_record cap, struct door_completion reply, enum door_verdict *error);
bool completion_door_finish(struct completion_door *self, struct capability_record cap, struct refusal_cause_option cause, enum door_verdict *error);
// ---- engine/core/src/journal.rs ----------------------------------------------------------------

bool core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_restore(struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self, uint32_t slot, struct u32_scene_delta_text_properties_properties_pair_pair_option old, struct core_fault *error);
bool core_slot_pages_touch_stamp_restore(struct core_slot_pages_touch_stamp *self, uint32_t slot, struct touch_stamp old, struct core_fault *error);
bool core_slot_pages_meta_restore(struct core_slot_pages_meta *self, uint32_t slot, struct meta old, struct core_fault *error);
struct journal_paged_u32_layout_row_pair journal_paged_u32_layout_row_pair_default(void);
enum : size_t { JOURNAL_PAGED_FIRST = 4 };
enum : size_t { JOURNAL_PAGED_PAGE = 16 };
struct u32_layout_row_pair_list_list journal_paged_u32_layout_row_pair_pages(const struct journal_paged_u32_layout_row_pair *self);
size_t journal_paged_u32_layout_row_pair_len(const struct journal_paged_u32_layout_row_pair *self);
bool journal_paged_u32_layout_row_pair_reserve_one(struct journal_paged_u32_layout_row_pair *self, struct core_fault *error);
// Write an entry into the room `Self::reserve_one` made.
void journal_paged_u32_layout_row_pair_push(struct journal_paged_u32_layout_row_pair *self, struct u32_layout_row_pair entry);
struct u32_layout_row_pair_option journal_paged_u32_layout_row_pair_pop(struct journal_paged_u32_layout_row_pair *self);
// Drops the entries past `len` and the pages past them. The first page stays when it empties, so
// a recurring turn writes into the page the last one used.
void journal_paged_u32_layout_row_pair_truncate(struct journal_paged_u32_layout_row_pair *self, size_t len);
void journal_paged_u32_layout_row_pair_shrink_idle(struct journal_paged_u32_layout_row_pair *self);
void txn_journal_begin(struct txn_journal *self, struct dedup_stamp turn);
struct touch_stamp txn_journal_stamp(const struct txn_journal *self);
bool txn_journal_before_cell(struct txn_journal *self, struct demand_cell_id id, struct cell_state old, struct touch_stamp previous, struct core_fault *error);
bool txn_journal_reserve_one(struct txn_journal *self, struct core_fault *error);
void txn_journal_record(struct txn_journal *self, struct journal_undo undo);
bool txn_journal_before_heads(struct txn_journal *self, struct heads old, struct core_fault *error);
const struct keyed_collections *txn_journal_original_keyed(const struct txn_journal *self);
bool txn_journal_before_keyed(struct txn_journal *self, const struct keyed_collections *old, struct core_fault *error);
// The entry a removal takes out of the index of text bindings.
bool txn_journal_binding_removed(struct txn_journal *self, uint64_t key, struct demand_cell_id_list entry, struct core_fault *error);
bool txn_journal_first(struct core_slot_pages_touch_stamp *marks, uint32_t slot, struct touch_stamp stamp, struct touch_stamp **out, struct core_fault *error);
bool txn_journal_before_meta(struct txn_journal *self, uint32_t slot, struct meta old, struct core_fault *error);
bool txn_journal_push(struct txn_journal *self, struct journal_undo undo, struct core_fault *error);
bool txn_journal_before_body(struct txn_journal *self, struct body_font old, struct core_fault *error);
bool txn_journal_before_insets(struct txn_journal *self, struct i32_x4 values, struct core_fault *error);
bool txn_journal_before_layout_env(struct txn_journal *self, struct env_layout_env env, struct core_fault *error);
bool txn_journal_before_font_viewport(struct txn_journal *self, struct f32_x2 old, struct core_fault *error);
bool txn_journal_before_modes(struct txn_journal *self, struct modes old, struct core_fault *error);
// Before the box in `slot` is marked as a reader of these dials or unmarked.
bool txn_journal_before_dial(struct txn_journal *self, uint32_t slot, bool paint, uint8_t dials, struct core_fault *error);
bool txn_journal_before_inset_reader(struct txn_journal *self, struct slot_id id, uint8_t before, uint8_t after, struct core_fault *error);
// Before the box in `slot` is marked as named or unmarked.
bool txn_journal_before_named(struct txn_journal *self, uint32_t slot, struct core_fault *error);
bool txn_journal_node_touched(const struct txn_journal *self, uint32_t slot);
bool txn_journal_before_layout_text(struct txn_journal *self, struct slot_id id, const struct scene_delta_text *text, struct core_fault *error);
bool txn_journal_before_layout(struct txn_journal *self, struct slot_id id, struct paged_column_layout_row *rows, struct core_fault *error);
size_t txn_journal_layout_rows_len(const struct txn_journal *self);
struct slot_id txn_journal_layout_row_id(const struct txn_journal *self, size_t index);
size_t txn_journal_records_len(const struct txn_journal *self);
bool txn_journal_before_node(struct txn_journal *self, uint32_t slot, struct paged_column_scene_delta_text_properties_properties_pair *nodes, bool *out, struct core_fault *error);
bool txn_journal_replay(struct txn_journal *self, size_t start, struct core_session *session, uint64_t *out, struct core_fault *error);
bool txn_journal_replay_step(struct txn_journal *self, size_t start, struct core_session *session, size_t limit, struct bool_u64_pair *out, struct core_fault *error);
// Adjacent properties share one preimage. A checkpoint or a write to another generation ends the
// run before it can touch the next node.
bool core_session_prepare_writes(struct core_session *self, struct size_range range, uint64_t epoch, struct recent_properties *recent, struct core_fault *error);
struct watermark turn_scratch_mark(struct turn_scratch *self);
void turn_scratch_reset(struct turn_scratch *self, struct watermark w);
// Return bulk-turn mark pages and excess scratch capacity once a turn is idle.
void turn_scratch_release_idle(struct turn_scratch *self);
void turn_scratch_trim(struct turn_scratch *self, size_t limit);
// The bytes of capacity an emptied scratch list keeps: 80 layout preimages.
enum : size_t { JOURNAL_RETAINED = 65536 };
// The bytes of capacity kept per scratch list after a published bulk revision settles.
enum : size_t { IDLE_RETAINED = 2048 };
void journal_clear_idle_demand_candidate(struct demand_candidate_list *v);
void journal_clear_idle_demand_cell_id(struct demand_cell_id_list *v);
void journal_clear_idle_demand_change(struct demand_change_list *v);
void journal_clear_idle_demand_cell_id_demand_value_pair(struct demand_cell_id_demand_value_pair_list *v);
void journal_clear_idle_demand_cell_id_root_kind_pair(struct demand_cell_id_root_kind_pair_list *v);
void journal_trim_to_u64(struct u64_list *v, size_t limit);
void journal_trim_to_demand_candidate(struct demand_candidate_list *v, size_t limit);
void journal_trim_to_demand_cell_id(struct demand_cell_id_list *v, size_t limit);
void journal_trim_to_cell_state(struct cell_state_list *v, size_t limit);
void journal_trim_to_demand_change(struct demand_change_list *v, size_t limit);
void journal_trim_to_capability_record(struct capability_record_list *v, size_t limit);
void journal_trim_to_journal_undo(struct journal_undo_list *v, size_t limit);
void journal_trim_to_journal_write(struct journal_write_list *v, size_t limit);
void journal_trim_to_splice_batch(struct splice_batch_list *v, size_t limit);
void journal_trim_to_slice(struct slice_list *v, size_t limit);
void journal_trim_to_slot_id(struct slot_id_list *v, size_t limit);
void journal_trim_to_demand_cell_id_demand_value_pair(struct demand_cell_id_demand_value_pair_list *v, size_t limit);
void journal_trim_to_demand_cell_id_root_kind_pair(struct demand_cell_id_root_kind_pair_list *v, size_t limit);
void journal_trim_to_slot_id_bool_pair(struct slot_id_bool_pair_list *v, size_t limit);
struct journal_limits journal_limits_default(void);
struct journal_revision_dedup_stamp_pair pre_admission_reserve_clocks(const struct pre_admission_reserve *self);
struct turn_record_list pre_admission_reserve_records(const struct pre_admission_reserve *self);
// Forget the first `n` completed records but the one at `keep`, which takes the front, and give
// back the room they held; returns how many were forgotten.
size_t pre_admission_reserve_forget(struct pre_admission_reserve *self, size_t n, struct size_option keep);
bool pre_admission_reserve_reserve(struct pre_admission_reserve *self, struct journal_limits limits, struct dedup_stamp *out, struct core_verdict *error);
bool pre_admission_reserve_next_revision(const struct pre_admission_reserve *self, struct journal_revision previous, struct journal_revision *out, struct core_fault *error);
bool pre_admission_reserve_finish(struct pre_admission_reserve *self, struct capability_record_option completion, struct refusal_cause_option refusal, bool (*finalize_ticket)(void *context, struct core_verdict *error), void *context, struct core_verdict *error);
// ---- engine/core/src/keyed.rs ------------------------------------------------------------------

bool keyed_scalar_with_bytes_bool(const struct keyed_scalar *self, bool (*f)(void *context, struct u8_list), void *context);
bool keyed_scalar_with_bytes_unit_core_fault_result(const struct keyed_scalar *self, bool (*f)(void *context, struct u8_list, struct core_fault *error), void *context, struct core_fault *error);
void keyed_scalar_with_bytes_unit(const struct keyed_scalar *self, void (*f)(void *context, struct u8_list), void *context);
enum wire_kind keyed_scalar_kind(const struct keyed_scalar *self);
uint32_t row_binding_field_index(size_t index);
struct row_binding row_binding_text(size_t text_field);
struct row_binding row_binding_positioned(size_t text_field, bool (*render)(struct slice, int64_t, uint32_t, struct slice *out, struct core_fault *error));
enum : uint8_t { ROW_HAS_TEST_ID = 1 };
enum : uint8_t { ROW_HAS_TEXT = 2 };
bool declared_row_has_test_id(struct declared_row *self);
bool declared_row_has_text(struct declared_row *self);
struct slice declared_row_test_id_str(struct declared_row *self);
bool declared_row_text_eq(struct declared_row *self, struct slice value);
bool declared_row_equals_fields(struct declared_row *self, struct keyed_scalar_list fields);
bool declared_row_renamed(struct declared_row *self, struct keyed_scalar_list fields);
struct row_fields row_fields_new(struct keyed_scalar_list fields, bool declared, const struct core_session *session, struct slot_id id);
// Read the schema key without expanding a declared row into scalars.
const struct keyed_scalar *keyed_row_key(const struct keyed_row *self, size_t key_field);
struct u32_option keyed_row_declaration(const struct keyed_row *self);
bool keyed_row_equals_fields(const struct keyed_row *self, struct keyed_scalar_list fields);
struct bool_option keyed_row_matches_declared(const struct keyed_row *self, struct slice key, struct slice value, bool has_id, struct slice id, bool has_text, uint32_t declaration, uint32_t kind);
bool keyed_row_text_field_eq(const struct keyed_row *self, size_t index, const struct keyed_scalar *value);
bool keyed_row_renamed_after_text(const struct keyed_row *self, struct keyed_scalar_list fields);
bool keyed_row_with_text_field_bool(const struct keyed_row *self, size_t index, bool (*f)(void *context, struct slice), void *context, bool *out, struct core_fault *error);
bool keyed_row_with_text_field_size(const struct keyed_row *self, size_t index, size_t (*f)(void *context, struct slice), void *context, size_t *out, struct core_fault *error);
bool keyed_row_with_text_field_slice_core_fault_result(const struct keyed_row *self, size_t index, bool (*f)(void *context, struct slice, struct slice *out, struct core_fault *error), void *context, struct slice_core_fault_result *out, struct core_fault *error);
const struct keyed_row *keyed_rows_get(const struct keyed_rows *self, uint64_t key);
struct keyed_row *keyed_rows_get_mut(struct keyed_rows *self, uint64_t key);
void keyed_rows_put(struct keyed_rows *self, uint64_t key, struct keyed_row value);
void keyed_rows_remove(struct keyed_rows *self, uint64_t key);
bool keyed_collection_new(uint64_t session, struct slot_id parent, struct row_schema schema, struct row_binding binding, struct order_pool pool, struct keyed_collection *out, struct core_fault *error);
struct receipt_base keyed_collection_base(const struct keyed_collection *self);
const struct counted_order_tree *keyed_collection_order(const struct keyed_collection *self);
struct slot_id_list keyed_collection_iter(const struct keyed_collection *self);
const struct keyed_row *keyed_collection_row(const struct keyed_collection *self, struct slot_id id);
// A declared tree's parent keeps no index of its keys: its rows are reconciled whole, each wanted
// key against the keys held, and only a receipt's matcher asks whether a key is held, of a
// source's rows. A question of this parent reads its rows.
bool keyed_collection_unindexed(const struct keyed_collection *self);
void keyed_collection_count_visit(struct keyed_collection *self);
bool keyed_collection_check(const struct keyed_collection *self, struct keyed_scalar_list fields, struct core_fault *error);
bool keyed_collection_validate(const struct keyed_collection *self, struct receipt_base base, struct keyed_edit_list edits, struct core_fault *error);
bool keyed_collection_label(const struct keyed_collection *self, struct keyed_scalar_list fields, uint32_t position, int64_t count, struct slice *out, struct core_fault *error);
struct keyed_collections keyed_collections_new(uint64_t session);
struct u64_size_pair keyed_collections_address(struct slot_id parent);
const struct keyed_collection *keyed_collections_get(const struct keyed_collections *self, struct slot_id parent);
const struct keyed_collection *keyed_collections_lookup(const struct directory_directory_collection_group *items, struct slot_id parent);
struct keyed_collection *keyed_collections_edit(struct keyed_collections *self, struct slot_id parent);
bool keyed_collections_attach(struct keyed_collections *self, struct keyed_collection collection, struct core_fault *error);
void keyed_collections_detach(struct keyed_collections *self, struct slot_id parent);
bool core_session_begin_keyed(struct core_session *self, struct receipt_base base, struct core_fault *error);
const struct keyed_collection *core_session_collection(const struct core_session *self, struct slot_id parent);
struct scene_base core_session_scene_base(const struct core_session *self);
const struct keyed_collection *core_turn_collection(const struct core_turn *self, struct slot_id parent);
bool core_turn_mount_collection(struct core_turn *self, struct slot_id parent, struct row_schema schema, struct row_binding binding, struct core_fault *error);
bool core_turn_apply_keyed(struct core_turn *self, struct keyed_receipt receipt, struct core_fault *error);
bool core_turn_apply_batch(struct core_turn *self, struct receipt_base base, struct keyed_edit_list *edits, struct slot_id_list *inserted, struct inline_style_option initial, struct core_fault *error);
bool core_turn_mount_row(struct core_turn *self, struct slot_id p, struct insert_point *before, struct slice text, enum layout_kind kind, struct style_site_option site, struct inline_style inline_, struct slot_id_option peer, struct slot_id *out, struct core_fault *error);
bool core_turn_install_row(struct core_turn *self, struct slot_id p, struct slot_id id, uint32_t at, struct row_fields row_fields, struct slot_id_list *inserted, struct core_fault *error);
// ---- engine/core/src/keyed/children.rs ---------------------------------------------------------

// Positions from the root to this node in the turn's candidate child orders.
bool core_turn_document_order(const struct core_turn *self, struct slot_id id, struct u32_list *out, struct core_fault *error);
const struct counted_order_tree *keyed_collections_child_order(const struct keyed_collections *self, struct slot_id p);
bool keyed_collections_children(struct keyed_collections *self, struct slot_id p, struct counted_order_tree **out, struct core_fault *error);
struct splice_edit children_cut(uint32_t index, uint32_t remove);
bool core_session_stage_children_1(struct core_session *self, struct slot_id p, struct splice_edit_x1 edits, struct core_fault *error);
bool core_session_stage_children_2(struct core_session *self, struct slot_id p, struct splice_edit_x2 edits, struct core_fault *error);
bool core_session_apply_splices(struct core_session *self, uint64_t epoch, struct reader_projection *reader, struct scene_delta_pending *pending, struct core_fault *error);
// Whether the turn's splices leave some parent's child order other than the reader's, each
// parent's batches composed from the order the turn began with (`1190/quiet-head`). A parent
// whose children grow or shrink has changed.
bool core_session_orders_changed(const struct core_session *self, uint64_t epoch, bool *out, struct core_fault *error);
bool core_session_insert_child(struct core_session *self, struct slot_id p, struct slot_id id, struct insert_point *before, struct core_fault *error);
bool core_session_place_child(struct core_session *self, struct slot_id p, struct slot_id id, struct slot_id anchor, struct bool_option forward, struct core_fault *error);
bool core_session_detach_leading_rows(struct core_session *self, struct slot_id parent, struct keyed_edit_list edits, bool positioned, size_t *out, struct core_fault *error);
bool core_session_detach_order(struct core_session *self, struct slot_id id, struct slot_id_option handled_parent, struct core_fault *error);
// ---- engine/core/src/keyed/instances.rs --------------------------------------------------------

struct instances_context_plan_value instances_context_plan_value_clone(const struct instances_context_plan_value *self);
struct local_plan_value *local_plan_value_new(struct plan_value value);
struct local_plan_value *instances_local_slot(struct u32_local_plan_value_shared_pair_list_option locals, uint32_t id);
struct instances_frame_plan_value instances_frame_plan_value_default(void);
struct instances_context_plan_value instances_context_plan_value_default(void);
struct instances_frame_plan_value_ref_list instances_context_plan_value_frames(const struct instances_context_plan_value *self);
// Number of frames between this occurrence and the requested lexical owner.
struct u16_option instances_context_plan_value_cut(const struct instances_context_plan_value *self, struct u32_option region);
struct slice_plan_value_ref_pair_option instances_context_plan_value_owner_slot(const struct instances_context_plan_value *self, uint32_t id);
struct slice_option instances_context_plan_value_owner_address(const struct instances_context_plan_value *self, uint32_t id);
// The enclosing frames that own slots, from the inside out, for `Instances::mounted_context`.
struct slice_list instances_context_plan_value_addresses(const struct instances_context_plan_value *self);
// Render reads include conditional arms, component arguments and list rows. A speculative read
// can conservatively require another render.
const struct plan_value *instances_context_plan_value_render_slot(const struct instances_context_plan_value *self, uint32_t id);
bool instances_context_plan_value_stage(const struct instances_context_plan_value *self, struct slice_u32_plan_value_map_map *changes, uint32_t slot, struct plan_value value, bool (*equal)(void *context, const struct plan_value *, const struct plan_value *), void *context, struct core_fault *error);
const struct instances_frame_plan_value *instances_context_plan_value_frame(const struct instances_context_plan_value *self, uint16_t depth);
struct plan_value_ref_size_pair_option instances_context_plan_value_item(const struct instances_context_plan_value *self, uint16_t depth);
const struct plan_value *instances_context_plan_value_bound(const struct instances_context_plan_value *self, uint16_t depth);
struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list instances_context_plan_value_component_frames(const struct instances_context_plan_value *self);
// A window can replay a fill that reads an argument from any enclosing call.
bool instances_context_plan_value_same_component_props(const struct instances_context_plan_value *self, const struct instances_context_plan_value *other, bool (*same)(void *context, const struct plan_value *, const struct plan_value *), void *context);
// Enclosing calls and branches from this occurrence out to the root.
struct schedule_site_size_pair_list instances_context_plan_value_mount_sites(const struct instances_context_plan_value *self);
// Look up the nearest captured value prop (LLP 1243.002 D2).
const struct plan_value *instances_context_plan_value_component_prop(const struct instances_context_plan_value *self, uint32_t derive);
// The enclosing use and its caller resolve action props (LLP 1243.002 D1).
struct u32_instances_context_plan_value_pair_option instances_context_plan_value_enclosing_component_use(const struct instances_context_plan_value *self);
struct instances_instances_plan_value instances_instances_plan_value_default(void);
struct instances_instances_plan_value instances_instances_plan_value_clone(const struct instances_instances_plan_value *self);
// The fields cached for a row, as its last render evaluated them.
struct properties_field_plan_value_option_pair_list instances_instances_plan_value_fields(const struct instances_instances_plan_value *self, struct slot_id id);
bool instances_instances_plan_value_has_fields(const struct instances_instances_plan_value *self);
void instances_instances_plan_value_set_fields(struct instances_instances_plan_value *self, struct slot_id id, struct properties_field_plan_value_option_pair_list fields);
bool instances_instances_plan_value_is_empty(const struct instances_instances_plan_value *self);
// Whether a site that takes input is bound: its handler runs in the context its render captured.
bool instances_instances_plan_value_binds(const struct instances_instances_plan_value *self);
// The frames and sites held.
size_t instances_instances_plan_value_len(const struct instances_instances_plan_value *self);
bool instances_instances_plan_value_locals_unit(const struct instances_instances_plan_value *self, struct slice address, struct slice_u32_plan_value_map_map writes, bool (*init)(void *context, struct u32_plan_value_map *out), void *context, struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *out);
// A missing owner (including a window's own frame) needs normal settlement.
bool instances_instances_plan_value_unread(const struct instances_instances_plan_value *self, struct slice_u32_plan_value_map_map writes);
// Store the values of refreshed rows only after the turn has committed. The entries that a
// dropped render shared are then these alone, so storing copies nothing.
void instances_instances_plan_value_install_refreshed(struct instances_instances_plan_value *self, struct refreshed_plan_value_list lists);
// Apply a checked set of unread writes only after the turn has committed.
void instances_instances_plan_value_install_unread(struct instances_instances_plan_value *self, struct slice_u32_plan_value_map_map writes);
struct instances_context_plan_value instances_instances_plan_value_push_frame(struct instances_instances_plan_value *self, struct instances_frame_plan_value frame);
// Each mounted component use with a frame of its own, by address: its use id and the context its
// def's code runs in, reading its own locals as `writes` leave them (`LLP 1243.002` D1).
struct slice_u32_instances_context_plan_value_triple_list instances_instances_plan_value_component_uses(const struct instances_instances_plan_value *self, struct slice_u32_plan_value_map_map writes);
// Enumerate the mounted frames that own a slot, with their enclosing row.
struct plan_value_ref_instances_context_plan_value_pair_list instances_instances_plan_value_row_owners(const struct instances_instances_plan_value *self, uint32_t slot);
void instances_instances_plan_value_bind(struct instances_instances_plan_value *self, struct slice key, uint32_t site, const struct instances_context_plan_value *context);
// A surviving frame keeps its address allocation across renders. A new mount at the same path
// gets a fresh allocation.
struct instances_context_plan_value_option instances_instances_plan_value_mounted_context(const struct instances_instances_plan_value *self, struct slice address);
const struct u32_instances_context_plan_value_pair *instances_instances_plan_value_site(const struct instances_instances_plan_value *self, struct slice key);
// Install a render of some occurrences: every frame and site at or under each of `replaced`'s
// prefixes and every field of `dropped` go, but for those the render holds, then `render`'s come
// in. Its work is O(k log n) for the k entries it removes or writes among n.
void instances_instances_plan_value_patch(struct instances_instances_plan_value *self, struct slice_list replaced, struct slot_id_list dropped, struct instances_instances_plan_value render);
// A static site owns both its direct node path and every keyed arm at that position. A colon can
// also occur *inside* a key, so this broader match is valid only along a path of decimal
// positions.
struct instances_instances_plan_value instances_instances_plan_value_staged_sites(const struct instances_instances_plan_value *self, struct slice_list replaced, struct slot_id_list dropped, struct instances_instances_plan_value render);
// These instances with `render` installed over them as `Instances::patch` installs it, built
// beside these, which stand: installing the result is a move.
struct instances_instances_plan_value instances_instances_plan_value_staged(const struct instances_instances_plan_value *self, struct slice_list replaced, struct slot_id_list dropped, struct instances_instances_plan_value render);
// A tab panel whose contents were made at `address`, its node's site. It is held as a frame
// without locals, so it lasts while a render keeps the panel and goes with it.
void instances_instances_plan_value_make(struct instances_instances_plan_value *self, struct slice address);
// Whether the contents of the tab panel at `address` were made.
bool instances_instances_plan_value_made(const struct instances_instances_plan_value *self, struct slice address);
// ---- engine/core/src/keyed/replace.rs ----------------------------------------------------------

// Reconcile a complete snapshot of string-keyed rows at one mounted parent.
bool core_turn_replace_keyed(struct core_turn *self, struct slot_id parent, struct keyed_scalar_list_list rows, struct core_fault *error);
// Compare each pair once. A different key (None) needs order reconciliation. Delay taking fields
// until every key agrees so the fallback sees all rows.
bool core_turn_update_matching_keyed_scalar_list(struct core_turn *self, struct slot_id parent, struct keyed_scalar_list_list *rows, struct bool_option (*compare)(void *context, const struct keyed_row *, struct keyed_scalar_list, size_t), void *compare_context, struct keyed_scalar_list (*take)(void *context, struct keyed_scalar_list *), void *take_context, bool *out, struct core_fault *error);
// Compare each pair once. A different key (None) needs order reconciliation. Delay taking fields
// until every key agrees so the fallback sees all rows.
bool core_turn_update_matching_core_tree_node_plan_value(struct core_turn *self, struct slot_id parent, struct core_tree_node_plan_value_list *rows, struct bool_option (*compare)(void *context, const struct keyed_row *, const struct core_tree_node_plan_value *, size_t), void *compare_context, struct keyed_scalar_list (*take)(void *context, struct core_tree_node_plan_value *), void *take_context, bool *out, struct core_fault *error);
bool core_turn_replace_order(struct core_turn *self, struct slot_id parent, struct keyed_scalar_list_list rows, struct core_fault *error);
// Insert every row into an empty collection, keeping the edit buffer for the next parent in this
// walk.
bool core_turn_populate(struct core_turn *self, struct receipt_base base, struct keyed_scalar_list_list rows, struct keyed_edit_list *edits, struct slot_id_list *inserted, struct core_fault *error);
// Each root site has its own key prefix, so matches and moves never cross sites. A partial render
// supplies the old slots in order and the absolute new positions for just the sites being
// replaced.
bool core_turn_replace_sites(struct core_turn *self, struct slot_id parent, struct keyed_scalar_list_list rows, struct slot_id_list_u32_list_pair_option selected, struct core_fault *error);
// ---- engine/core/src/keyed/schedule.rs ---------------------------------------------------------

// The renderer recurses once per group below the interval parent.
enum : uint16_t { MAX_KEYED_DEPTH = 128 };
// Returns true on the first visit. A known count lets the first visit reserve the whole set. Pass
// zero when the walk discovers ids as it goes.
bool schedule_mark_visited(struct u64_list *bits, size_t count, size_t id);
// The narrowest child interval containing every declaration. Ascending from a child keeps its
// order at each candidate ancestor.
struct schedule_interval_u32_option schedule_interval_u32_common(struct u32_option_u32_pair_list sites, struct u32_option_u32_pair (*parent)(void *context, uint32_t), void *context);
struct schedule_interval_u32 schedule_interval_u32_map(struct schedule_interval_u32 self, uint32_t (*id)(void *context, uint32_t), void *context);
bool core_schedule_interval_u32_contains(struct schedule_interval_u32 self, struct u32_option parent, uint32_t order);
struct u32_list_u32_size_pair_option_pair schedule(struct u32_u32_option_u32_triple_list nodes, struct schedule_interval_u32_option span);
struct schedule_group_option core_schedule_place_group(struct core_schedule_place self);
bool packed_site_pack(uint32_t tag, size_t id, struct packed_site *out, struct slice *error);
struct schedule_site packed_site_unpack(struct packed_site self);
bool topology_from_places(struct schedule_interval_u32 span, size_t arm_count, struct core_schedule_place_list nodes, struct u32_option (*node_arm)(void *context, uint32_t), void *node_arm_context, struct core_schedule_place_list regions, struct core_schedule_place_list uses, struct core_schedule_place_list slots, struct bool_list skip_regions, uint32_t (*order_of)(void *context, struct schedule_site), void *order_of_context, struct topology *out, struct slice *error);
struct packed_site_list topology_children(const struct topology *self, struct schedule_group group);
bool topology_visit_nodes_with_uses(const struct topology *self, struct u32_range (*arms)(void *context, uint32_t), void *arms_context, struct u32_option_u32_option_pair (*use_arms)(void *context, uint32_t), void *use_arms_context, struct slice (*depth_err)(void *context), void *depth_err_context, bool (*visit)(void *context, uint32_t, struct slice *error), void *visit_context, struct slice *error);
// ---- engine/core/src/keyed/siblings.rs ---------------------------------------------------------

struct siblings_subscriptions_plan_value siblings_subscriptions_plan_value_new(struct size_set cells, struct siblings_plan_value *siblings);
bool siblings_subscriptions_plan_value_reads_any(const struct siblings_subscriptions_plan_value *self, struct size_set changed);
// Even an unread local must reach its owner for the next event.
struct siblings_plan_value *siblings_subscriptions_plan_value_candidate(const struct siblings_subscriptions_plan_value *self, struct size_set changed, struct slice_u32_plan_value_map_map writes);
// Whether this build refreshes a list of plain leaves in place.
#define REFRESHES EXACT_LIST_REFRESH
struct refreshed_plan_value refreshed_plan_value_new(struct size_properties_field_pair_list fields, struct plan_value_list values);
struct slot_id_plan_value_list_pair_list refreshed_plan_value_rows(struct refreshed_plan_value *self);
// Publish each value that differs from the one its row stores.
bool refreshed_plan_value_publish(struct refreshed_plan_value *self, struct core_turn *turn, const struct instances_instances_plan_value *previous, bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context, struct core_fault *error);
// Store the published values once the turn has committed.
void refreshed_plan_value_install(struct refreshed_plan_value self, struct directory_directory_properties_field_plan_value_option_pair_list *stored);
void siblings_part_plan_value_merge_reads(const struct siblings_part_plan_value *self, struct size_set *reads);
struct siblings_part_plan_value_list siblings_part_plan_value_child_slice(const struct siblings_part_plan_value *self);
// Whether the site at `path` is the one at `part` or stands under it.
bool siblings_holds(struct slice part, struct slice path);
// Edit the part of each level that holds `path`, from the outermost.
void siblings_along(struct siblings_part_plan_value_list *parts, struct slice path, void (*edit)(void *context, struct siblings_part_plan_value *), void *context);
// Checks whether sorted `writes` contains `path` or any descendant (`path/...` or `path:...`).
bool siblings_has_write_under(struct slice_list writes, struct slice path);
// Before the first row, the site has read just its subject and keys.
bool siblings_plan_value_can_select(const struct siblings_plan_value *self, struct size_set reads);
struct siblings_part_plan_value siblings_plan_value_part(struct slice path);
// A non-cell input or journal entry must be replayed on the next render.
void siblings_plan_value_invalidate(struct siblings_plan_value *self);
// Whether no site can stand: none was rendered, or a new design left none.
bool siblings_plan_value_is_empty(const struct siblings_plan_value *self);
// Leave the site that renders now no parts of its own: another owner keeps its rows.
void siblings_plan_value_clear(struct siblings_plan_value *self);
// Whether every site stands: none reads a changed cell or holds a write.
bool siblings_plan_value_stand(const struct siblings_plan_value *self);
// Leave each write that `kept` refuses to the owner of the rows it is under.
void siblings_plan_value_retain_writes(struct siblings_plan_value *self, bool (*kept)(void *context, struct slice), void *context);
// The bytes that every site charges.
size_t siblings_plan_value_bytes(const struct siblings_plan_value *self);
// Render the site at `path` again, and each that holds it, whatever they read.
void siblings_plan_value_renew(struct siblings_plan_value *self, struct slice path);
// Count `rows` more rows and `bytes` more bytes at the site `path`, whose rows are children of
// the node at `node`, since their owner changed them.
void siblings_plan_value_count(struct siblings_plan_value *self, struct slice node, struct slice path, ptrdiff_t rows, ptrdiff_t bytes);
// How far this render moved the site at `path` among the children of the node at `node`, or
// `None` where it rendered the site again or no longer reaches it.
struct offset_option siblings_plan_value_moved(const struct siblings_plan_value *self, struct slice node, struct slice path);
// How many rows of the node at `node` stand before the site at `path` and were not rendered with
// it, since their sites stand.
size_t siblings_plan_value_standing_before(const struct siblings_plan_value *self, struct slice node, struct slice path);
// Panel selection needs every node. Retry a partial pass and prevent a pass with waiting panels
// from seeding reuse.
bool siblings_plan_value_require_complete(struct siblings_plan_value *self);
// Prepare a complete pass after one that failed part way. `reads` get back what the open frames
// set aside. `false` when the failed pass had already rendered every part.
bool siblings_plan_value_restart(struct siblings_plan_value *self, struct size_set *reads);
// Reuse a row at its current index only when the complete key order stands. A structural change
// replaces the entire site, including its old frame addresses and any zero-width occurrences.
void siblings_plan_value_occurrences(struct siblings_plan_value *self, struct slice_list paths, struct plan_value_list items, bool (*same)(const struct plan_value *, const struct plan_value *));
// A handler can capture an arm's locals without reading them for display. A write in a deeper
// frame invalidates only the child that owns it.
void siblings_plan_value_enter_arm(struct siblings_plan_value *self, struct slice prefix);
struct size_set *siblings_plan_value_guard_reads(const struct siblings_plan_value *self, size_t index);
struct size_option siblings_plan_value_begin(struct siblings_plan_value *self, size_t index, struct slice path, struct size_set *reads, struct size_size_size_triple start, size_t remaining, bool guard_unchanged, bool (*retain)(void *context, size_t), void *context);
void siblings_plan_value_finish(struct siblings_plan_value *self, size_t index, struct size_set *reads, struct size_size_size_triple end, bool first_else);
// The list that filled the part now rendering, as its last render left it.
struct siblings_leaves_plan_value *siblings_plan_value_leaves(const struct siblings_plan_value *self, size_t index);
// Keep the list that fills a finished part. If its rows were refreshed, the part has no nodes to
// place.
void siblings_plan_value_hold(struct siblings_plan_value *self, size_t index, struct siblings_leaves_plan_value leaves, struct refreshed_plan_value_option refreshed);
struct slice_refreshed_plan_value_pair_list siblings_plan_value_refreshed(const struct siblings_plan_value *self);
struct refreshed_plan_value_list siblings_plan_value_take_refreshed(struct siblings_plan_value *self);
struct siblings_part_plan_value_list siblings_plan_value_retained(const struct siblings_plan_value *self);
struct siblings_part_plan_value_list siblings_part_plan_value_below(const struct siblings_part_plan_value *self);
// Keyed occurrences place rows in the same collection as the site. A static wrapper places its
// children one level below.
struct siblings_part_plan_value_ref_list siblings_spans(struct siblings_part_plan_value_list parts);
// A call can own local state even when it emits no mounted rows.
void siblings_replaced_record(struct siblings_replaced *self, struct siblings_part_plan_value_list parts);
// Only rendered spans need new fields. A split static wrapper stays mounted, so leave its
// descendants to their own collection.
bool siblings_replaced_place(struct siblings_replaced *self, struct siblings_part_plan_value_list parts, struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list *nodes, struct slice_refreshed_plan_value_pair_list refreshed, const struct instances_instances_plan_value *previous, struct slice (*text)(const struct plan_value *), struct slot_id_list *out, struct core_fault *error);
// ---- engine/core/src/keyed/text.rs -------------------------------------------------------------

struct field_desc text_field(uint16_t id, enum wire_kind wire_kind);
extern const struct row_schema TEXT_ROW;
struct keyed_scalar_list text_row_slice_fields_2(struct text_row_slice self, struct slice (*text)(struct slice), struct keyed_scalar_x2 extra);
struct keyed_scalar_list text_row_plan_value_fields_2(struct text_row_plan_value self, struct slice (*text)(const struct plan_value *), struct keyed_scalar_x2 extra);
// The source text charged to this receipt, even if the scene has a separate edit.
bool keyed_row_label_bytes(const struct keyed_row *self, size_t *out, struct core_fault *error);
struct bool_slice_option_pair_option keyed_row_text_role(const struct keyed_row *self);
struct slot_id_slice_bool_triple_list text_named(const struct core_session *core, struct slot_id parent);
// Skip a collection whose descendants have no identifiers. Its parent may still have one, as may
// the next sibling in the same collection.
struct slot_id_slice_bool_triple_list text_named_except(const struct core_session *core, struct slot_id parent, bool (*skip)(void *context, struct slot_id), void *context);
struct slot_id_option text_find(const struct core_session *core, struct slot_id parent, struct slice test_id);
bool core_turn_stage_row_name(bool fresh, struct core_turn *self, struct slot_id id, struct keyed_scalar_list fields, struct core_fault *error);
// ---- engine/core/src/keyed/tree.rs -------------------------------------------------------------

struct tree_paged_u32 tree_paged_u32_new(uint32_t empty);
struct tree_paged_properties_field_option_option tree_paged_properties_field_option_option_new(struct properties_field_option_option empty);
uint32_t tree_paged_u32_get(const struct tree_paged_u32 *self, uint32_t id);
struct properties_field_option_option tree_paged_properties_field_option_option_get(const struct tree_paged_properties_field_option_option *self, uint32_t id);
void tree_paged_u32_insert(struct tree_paged_u32 *self, uint32_t id, uint32_t val);
void tree_paged_properties_field_option_option_insert(struct tree_paged_properties_field_option_option *self, uint32_t id, struct properties_field_option_option val);
bool tree_paged_properties_field_option_option_get_or_try_insert(struct tree_paged_properties_field_option_option *self, uint32_t id, bool (*read)(void *context, struct properties_field_option *out, struct slice *error), void *context, struct properties_field_option *out, struct slice *error);
struct tree_sparse_field_run tree_sparse_field_run_default(void);
struct field_run_option tree_sparse_field_run_get(const struct tree_sparse_field_run *self, uint32_t id);
void tree_sparse_field_run_insert(struct tree_sparse_field_run *self, uint32_t id, struct field_run val);
struct tree_declarations_u32 tree_declarations_u32_default(void);
struct field_entry_u32_list tree_declarations_u32_fields(const struct tree_declarations_u32 *self, struct field_run entry);
bool tree_attach(struct core_turn *turn, struct slot_id parent, struct core_fault *error);
struct keyed_scalar_list tree_take_fields(struct core_tree_node_plan_value *node, struct slice (*text)(const struct plan_value *));
bool tree_apply_labels(struct core_turn *turn, struct slot_id parent, struct tree_placed_plan_value_list *edits, struct slice (*text)(const struct plan_value *), bool *out, struct core_fault *error);
// A retained text leaf needs no children or declarations to publish. A refused text or stale
// identity leaves all keys available for full placement.
bool tree_update_labels(struct core_turn *turn, struct slot_id parent, uint32_t declaration, struct slot_id_slice_plan_value_option_triple_list *labels, struct slice (*text)(const struct plan_value *), bool *out, struct core_fault *error);
// A role writes scene metadata without observing or changing layout. A border needs the publisher
// to set its edge as well as its scalar value.
bool tree_prepare(const struct core_turn *turn, const struct core_tree_node_plan_value *node, struct value_style_value_option (*read)(struct style_prop_id, const struct plan_value *, const struct named_named *), bool through_roles, struct inline_style_size_pair *out, struct core_fault *error);
bool tree_prepared_matches(const struct tree_prepared *self, const struct core_tree_node_plan_value *node, const struct instances_instances_plan_value *next, bool (*same)(const struct plan_value *, const struct plan_value *));
// A publisher can opt in when it sets literal inline styles directly and writes roles
// independently of the computed style. Sharing their leading block keeps the field history and
// permits later writes or clears to change the inline declarations on one row.
bool tree_place_prepared(struct core_turn *turn, struct slot_id parent, struct tree_placed_plan_value_list edits, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *), bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *publish_context, bool (*owned)(void *context, struct slice, struct slot_id), void *owned_context, struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *, const struct named_named *), struct slot_id_list *out, struct core_fault *error);
// Publish the fields of a retained row whose children and place stay fixed.
bool tree_publish_fields(struct core_turn *turn, struct slot_id id, struct properties_field_plan_value_option_pair_list fields, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context, struct core_fault *error);
bool tree_publish_from(struct core_turn *turn, struct slot_id id, struct slot_id_option peer, size_t start, struct properties_field_plan_value_option_pair_list fields, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context, struct core_fault *error);
bool tree_reconcile(struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list nodes, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *), bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context, struct core_fault *error);
bool tree_reconcile_siblings(const struct siblings_plan_value *siblings, struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list nodes, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *), bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context, struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *, const struct named_named *), struct core_fault *error);
// Reconcile the enclosing forest, leaving the children of independently managed occurrences to
// their owner. The owner sees the placed slot.
bool tree_reconcile_with(const struct siblings_plan_value *siblings, struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list nodes, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *), bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *publish_context, bool (*owned)(void *context, struct slice, struct slot_id), void *owned_context, struct core_fault *error);
struct bool_option tree_matches_row(const struct keyed_row *held, const struct core_tree_node_plan_value *node, struct slice (*text)(const struct plan_value *));
struct bool_option tree_matches_values(const struct keyed_row *held, const struct core_tree_node_plan_value *node, struct slice_option value, struct slice_option name);
// Reconcile each parent's complete children, then theirs. Rows at `region` are counted as the
// region's rows.
bool tree_descend(struct core_turn *turn, struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list pending, struct slot_id_option region, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *), bool (*same)(const struct plan_value *, const struct plan_value *), bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *publish_context, bool (*owned)(void *context, struct slice, struct slot_id), void *owned_context, struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *, const struct named_named *), struct slice_refreshed_plan_value_pair_list refreshed, struct core_fault *error);
bool tree_owns(const struct core_turn *turn, struct slot_id parent, struct slot_id id, bool (*owned)(void *context, struct slice, struct slot_id), void *context, bool *out, struct core_fault *error);
struct u32_option core_turn_declaration(const struct core_turn *self, struct slot_id id);
const struct keyed_row *core_session_repeated_row(const struct core_session *self, struct slot_id id);
struct u32_option core_session_declaration(const struct core_session *self, struct slot_id id);
// ---- engine/core/src/launch.rs -----------------------------------------------------------------

// The static boxes one launch can mount.
enum : size_t { MOUNT_LIMIT = 50000 };
struct launch_scene launch_scene_new(struct constraints space);
bool launch_scene_push(struct launch_scene *self, enum layout_kind kind, struct u32_option parent, struct slice text, struct style_rule_list rules, struct core_fault *error);
// Refuse a negative root size, and a parent that is not mounted first or cannot hold its child.
bool launch_scene_check(struct launch_scene self, struct launch_scene *out, struct core_fault *error);
// Mount a stateless launch, naming the boxes that `shows` selects.
bool core_session_boot_named(struct core_session *self, const struct launch_scene *scene, bool (*shows)(void *context, size_t), void *context, struct scene_names_names *out, struct core_verdict *error);
// Mount the boxes in order. `mount` applies each box's authored fields in this turn.
bool core_turn_mount_launch(struct core_turn *self, const struct launch_scene *scene, bool (*mount)(void *context, struct core_turn *, size_t, struct slot_id, struct core_fault *error), void *context, struct core_fault *error);
// ---- engine/core/src/layout_seam.rs ------------------------------------------------------------

// Maximum depth of one flat layout chain, matching the format's site depth.
enum : uint16_t { MAX_LAYOUT_DEPTH = 256 };
// Whether a native button's text reservation, the titles named by `-exact-sizing-titles`, takes
// part in its size.
#define SIZING_TITLES (!EXACT_CORE_PRODUCT || EXACT_SIZING_TITLES)
// Whether the second of two texts in a native button's column takes a line of its own.
#define BUTTON_SUBTITLES (!EXACT_CORE_PRODUCT || EXACT_BUTTON_SUBTITLES)
// The grid solver's limit on the tracks of one axis (LLP 1186): a bare grid takes a row for each
// in-flow child.
enum : size_t { GRID_TRACK_LIMIT = 4096 };
struct constraints constraints_new(int32_t width, int32_t height);
// Convert a positive host viewport to the solver's nearest 1/64 point.
struct constraints_option constraints_from_points(float width, float height);
bool constraints_validate(struct constraints self, struct constraints *out, struct core_fault *error);
float font_size_points(struct font_size self);
struct f32_option font_size_leading(struct font_size self);
// The same font at another size in 1/64 px. The line height follows the size where the style
// states it as a number.
struct font_size font_size_resized(struct font_size self, int32_t units, struct font_start start);
bool font_size_field(struct font_size self);
struct font_size font_size_with_markdown(struct font_size self, bool enabled);
bool font_size_is_markdown(struct font_size self);
#if EXACT_HOST_APPKIT
// The same field measured without AppKit's border.
struct font_size font_size_without_border(struct font_size self);
#endif
bool font_size_is_bare_field(struct font_size self);
uint8_t font_size_white_space(struct font_size self);
uint8_t font_size_text_overflow(struct font_size self);
// Field samples a measurer answers for a one- and two-line field.
extern const struct slice_list FIELD_SAMPLES;
bool grid_layout_seam_monospace_receipt(const struct grid_layout_seam_monospace *self, struct slice text, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
bool grid_layout_seam_monospace_field_receipt(const struct grid_layout_seam_monospace *self, bool multiline, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
bool grid_layout_seam_monospace_unwrapped(const struct grid_layout_seam_monospace *self, struct slice text, struct measure_font size, int32_t available, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
bool grid_layout_seam_monospace_min_content(const struct grid_layout_seam_monospace *self, struct slice text, struct measure_font size, struct measurement *out, struct core_fault *error);
bool grid_layout_seam_monospace_point_geometry(const struct grid_layout_seam_monospace *self);
// `white-space` values that suppress soft wrapping, in the kernel's wire order.
enum : uint8_t { LAYOUT_SEAM_WHITE_SPACE_PRE_WRAP = 1 };
enum : uint8_t { LAYOUT_SEAM_WHITE_SPACE_NOWRAP = 2 };
enum : uint8_t { LAYOUT_SEAM_WHITE_SPACE_PRE = 4 };
// The grid measurer hostless fixtures link as their text measurer.
extern const struct grid_layout_seam_monospace MONOSPACE;
bool layout_seam_monospace_measure(const struct layout_seam_monospace *self, struct slice text, struct measure_font font, int32_t width, struct measurement *out, struct core_fault *error);
// The grid's measurement from a summary of the text: each distinct length of a line between line
// feeds with how many lines have it, and the text's `Collapsed` length. It equals
// `GridMeasure::measure` over the text, in work bounded by the summary.
bool layout_seam_monospace_summarized(struct size_size_pair_list lengths, size_t collapsed, struct measure_font font, int32_t width, struct measurement *out, struct core_fault *error);
bool layout_seam_mul(int32_t a, int32_t b, int32_t *out, struct core_fault *error);
struct border_paint layout_seam_read_border(const struct computed_style *style);
const struct computed_style *layout_seam_shared_get(const struct layout_seam_shared *self);
size_t layout_seam_shared_ptr_key(const struct layout_seam_shared *self);
bool layout_seam_shared_equal(const struct layout_seam_shared *self, const struct layout_seam_shared *other);
// The styles the seam keeps for the next box styled alike.
enum : size_t { LAYOUT_SEAM_KEPT = 32 };
const struct modes *shown_modes_deref(const struct shown_modes *self);
void layout_seam_reclaim_pool(const struct layout_seam *self);
void layout_seam_clear_mount_memo(struct layout_seam *self);
void layout_seam_begin(struct layout_seam *self, struct layout_driver *driver);
void layout_seam_commit(struct layout_seam *self, struct layout_driver *driver);
void layout_seam_rollback(struct layout_seam *self, struct layout_driver *driver);
bool layout_seam_rollback_row(struct layout_seam *self, uint32_t slot, struct u32_layout_row_pair_option old, struct core_fault *error);
bool layout_seam_rollback_page(struct layout_seam *self, uint32_t slot, struct core_fault *error);
bool layout_seam_parent(const struct layout_seam *self, struct slot_id id, struct slot_id_option *out, struct core_fault *error);
struct layout_output_extended_option_pair_option layout_seam_output_and_extended(const struct layout_seam *self, struct slot_id id, struct border_paint (*borders)(const struct computed_style *));
struct layout_output_option layout_seam_output(const struct layout_seam *self, struct slot_id id);
struct extended_option layout_seam_extended_with(const struct layout_seam *self, struct slot_id id, struct border_paint (*borders)(const struct computed_style *));
const struct computed_style *layout_seam_style(const struct layout_seam *self, struct slot_id id);
struct layout_seam_shared_option layout_seam_scan_style(struct layout_seam *self, bool (*pred)(void *context, struct kept_style *), void *context);
// A computed style as a row holds it: the allocation of the last box styled alike, among the last
// few styled, or a new one in the place of the oldest. The rows of a list hold one between them,
// and a row's record and its preimage are that much smaller. A new entry keeps the driver's exact
// copy when available. The journal holds the displaced entry until the turn commits.
bool layout_seam_shared(struct layout_seam *self, struct computed_style style, struct layout_seam_mount_key_option memo, struct computed_style *retained, struct txn_journal *j, struct layout_seam_shared *out, struct core_fault *error);
// Put back what a refused turn's new style replaced among those kept.
void layout_seam_rollback_style(struct layout_seam *self, uint8_t at, struct layout_seam_shared_option replaced);
bool layout_seam_require_container(const struct layout_seam *self, struct slot_id id, struct core_fault *error);
bool layout_seam_is_progress(const struct layout_seam *self, struct slot_id id);
bool layout_seam_is_text_paragraph(const struct layout_seam *self, struct slot_id id);
bool layout_seam_row(const struct layout_seam *self, struct slot_id id, const struct layout_row **out, struct core_fault *error);
bool layout_seam_log(struct layout_seam *self, struct slot_id id, struct txn_journal *j, struct core_fault *error);
bool layout_seam_edit(struct layout_seam *self, struct slot_id id, struct txn_journal *j, struct layout_row **out, struct core_fault *error);
bool layout_seam_mount(struct layout_seam *self, struct slot_id id, struct unstyled new, struct slice text_str, struct slot_id_option peer, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
const struct scene_delta_text *layout_seam_current_text(const struct layout_seam *self, struct slot_id id);
bool layout_seam_set_text(struct layout_seam *self, struct slot_id id, const struct scene_delta_text *text, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
bool layout_seam_last(struct layout_seam *self, struct slot_id id, bool on, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
// A body change visits roots, registered readers and their inheriting descendants.
bool layout_seam_set_body(struct layout_seam *self, struct slot_id_list roots, struct body_font body, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
// A turn sets the window's mode, which its roots pass down. New values for the tokens reach every
// box, since a box can name a token that its parent does not.
bool layout_seam_set_modes(struct layout_seam *self, struct modes modes, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
// The session's column with the named styles' link it holds.
struct font_column layout_seam_column(const struct layout_seam *self);
// Take the session's column and hold the named styles' link its links select: a session is linked
// once, as it is made.
void layout_seam_link(struct layout_seam *self, struct font_column column, const struct named_named *styles);
// The named styles' link the session holds, which the literal parser asks.
const struct named_named *layout_seam_names(const struct layout_seam *self);
// Count a word of the set of named boxes read to find them.
void layout_seam_count_named_read(struct layout_seam *self);
// Count a root-mask check while skipping roots already restyled on a body change.
void layout_seam_count_named_root_check(struct layout_seam *self);
// Mark a box whose style starts from a named style, or no longer does, as a dependent of the
// body. The set is made and grows through the named styles' link, which a session that can mount
// such a box holds.
bool layout_seam_depends(struct layout_seam *self, struct slot_id id, bool was, bool is, struct txn_journal *j, struct core_fault *error);
// Mark a slot's box as named where it is not, and unmark it where it is: a mark and its undo are
// the one step.
void layout_seam_mark_named(struct layout_seam *self, uint32_t slot);
bool layout_seam_restyle(struct layout_seam *self, struct slot_id id, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
bool layout_seam_restyle_from(struct layout_seam *self, struct slot_id id, struct layout_seam_shared_option ready, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
bool layout_seam_flush(struct layout_seam *self, struct txn_journal *j, struct layout_links *links, struct core_fault *error);
// ---- engine/core/src/layout_seam/button.rs -----------------------------------------------------

#if EXACT_BUTTON_METRICS
struct button_metrics *button_metrics_with_symbols(uint64_t generation, struct f32_x3 (*measure)(void *context, struct button_request), void *measure_context, struct f32_f32_pair_option (*symbol)(void *context, struct slice), void *symbol_context);
struct f32_f32_pair_option button_metrics_symbol_size(struct button_metrics *self, struct slice source);
bool button_metrics_button_receipt(struct button_metrics *self, struct button_request request, struct measurement *out, struct core_fault *error);
#endif
// ---- engine/core/src/layout_seam/dials.rs ------------------------------------------------------

uint8_t dials_dial_set(uint8_t dial);
uint8_t dials_marks_of(const struct dials_marks *self, uint32_t slot);
void dials_marks_toggle(struct dials_marks *self, uint32_t slot, uint8_t dials);
// Mark the box for the dial that its text colour follows.
bool layout_seam_sync_dial(struct layout_seam *self, struct slot_id id, struct txn_journal *j, struct core_fault *error);
// A mark and its undo are the one step.
void layout_seam_toggle_dial(struct layout_seam *self, uint32_t slot, bool paint, uint8_t dials);
bool layout_seam_forget_dial(struct layout_seam *self, struct slot_id id, struct txn_journal *j, struct core_fault *error);
// Link the declarations whose paint can read a dial, including repeated mounts.
void core_session_link_dial_paint(struct core_session *self, struct u32_u8_pair_option (*paint)(void *context, uint32_t, struct u32_option), void *context);
bool core_turn_dial_paint(struct core_turn *self, struct slot_id id, struct u32_option declaration, struct core_fault *error);
// Update a live mount's subscription in the same turn as a design change.
bool core_turn_set_dial_paint(struct core_turn *self, struct slot_id id, uint8_t reads, struct core_fault *error);
// Show the design where its dials have the values of `modes`, of which `changed` are new. `inks`
// tells the tokens whose text colour that changes. `paints` tells whether the paint of a
// declaration changes on a box with these properties, in this mode.
bool core_turn_set_dials(struct core_turn *self, struct modes modes, uint8_t changed, bool (*inks)(void *context, uint16_t), void *inks_context, bool (*paints)(void *context, uint32_t, const struct properties_properties *, uint8_t), void *paints_context, struct core_fault *error);
// ---- engine/core/src/layout_seam/driver.rs -----------------------------------------------------

bool view_regions_changed(const struct view_regions *self, const struct i32_x4_x4 *old, const struct i32_x4_x4 *next);
void padding_path_push(struct padding_path *self, struct i64_x2 offset, int32_t width, int32_t height, struct i32_x4 edges);
bool padding_path_is_empty(const struct padding_path *self);
// A scroll surface consumes the outer band. A reservation below that surface still contributes to
// its own descendants.
struct i32_x4_option padding_path_observed(struct padding_path self, struct owner_block_option owner, bool consumed, struct i64_x4 arg3);
// Project incoming bands into each box before adding its own reservation. The reader keeps its
// controller coordinates for geometry and native guides.
struct owner_block_i64_i64_triple_option padding_path_resolve(struct padding_path self, struct owner_block_i64_i64_triple_option outer);
struct owner_block owner_block_with_title_scroll(struct owner_block self, struct slot_id_option scroll);
extern const int32_t OWNER_BLOCK_GROUPED_GAP;
// Only the title scroller omits the ordinary grouped section gap (LLP 1263 R115).
int32_t owner_block_section_top(const struct owner_block *self, struct slot_id port, bool automatic);
// The same bottom band can be reserved by the safe area and the keyboard.
int32_t owner_block_reserved_depth(const struct owner_block *self, size_t edge, uint16_t ignored);
int32_t owner_block_depth(const struct owner_block *self, size_t edge, uint16_t ignored, int32_t keyboard);
struct i32_x4 owner_block_clearance(const struct owner_block *self);
// The port reaches back through clearance paid to the controller. Padding internal to a
// descendant leaves the keyboard gap unchanged.
struct i32_x4_i32_x4_i64_i32_option_tuple owner_block_port_terms(const struct owner_block *self, struct i64_x4 arg1, struct i32_x4 overlap, uint8_t ignored, bool consumed);
struct i64_x4 owner_block_gaps(const struct owner_block *self, int64_t x, int64_t y, int64_t width, int64_t height);
// A box reaching beyond the allocation observes at most the full band.
struct i32_x4 owner_block_overlap(const struct owner_block *self, int64_t x, int64_t y, int64_t width, int64_t height);
struct i32_x4 owner_block_overlap_with(const struct owner_block *self, struct i32_x4 band, int64_t x, int64_t y, int64_t width, int64_t height);
// Require a positive content rectangle after rounding each edge to layout units.
struct owner_block_option owner_block_from_points(float width, float height, struct f32_x4 edges, bool cover);
extern const struct core_fault DRIVER_LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS;
// What the author does about the refusal.
struct slice layout_refusal_key_fix(enum layout_refusal_key self);
struct slice layout_refusal_key_key(enum layout_refusal_key self);
// The refusal a key names.
struct layout_refusal_key_option layout_refusal_key_named(struct slice key);
extern const struct layout_refusal_key_slice_pair_list LAYOUT_REFUSAL_KEY_KEYS;
uint8_t layout_row_edge_flags(const struct layout_row *self, const struct computed_style *style);
// A box without its own scroll geometry is its own port.
struct scroll_bounds_option extended_scroll(const struct extended *self);
struct i32_x2 extended_field_margin_units(const struct extended *self);
struct f32_x2 extended_field_margins(const struct extended *self);
struct f32_x4_option extended_content_insets(const struct extended *self);
uint8_t extended_overscroll_y(const struct extended *self);
uint8_t extended_scrollbar_width(const struct extended *self);
bool extended_horizontal_scroll(const struct extended *self);
// The main-axis offset is a magnitude, even when overflow starts before the port.
struct f64_f64_pair scroll_bounds_travel(struct scroll_bounds self);
// ---- engine/core/src/layout_seam/eligibility.rs ------------------------------------------------

// Check declarations in wire order, before constructing the retained layout.
struct eligibility_box_style eligibility_box_style_inspect(struct box_kind kind, bool direct_child, struct binding_use_list bindings, void (*gap)(void *context, struct slice), void *context);
void eligibility_box_style_apply(struct eligibility_box_style *self, struct style_prop_id property, struct value_style_value value);
// A zero minimum cannot enlarge a block that already fills the viewport.
bool eligibility_box_style_viewport_with_zero_minima(const struct eligibility_box_style *self);
enum : uint16_t { ELIGIBILITY_TEXT = 1 };
struct box_summary eligibility_box_style_summary(const struct eligibility_box_style *self, bool zero_minima);
void box_summary_set_position(struct box_summary *self, uint8_t keyword);
bool box_summary_has(struct box_summary self, uint16_t flag);
bool box_summary_is_leaf(struct box_summary self);
bool box_summary_viewport_with_zero_minima(struct box_summary self);
void eligibility_paint_gaps(struct size_box_summary_pair_list nodes, struct box_summary_list boxes, struct size_option (*layout_parent)(void *context, size_t), void *layout_parent_context, void (*gap)(void *context, size_t, struct positioned_gap), void *gap_context);
// The declarations the viewport geometry test reads of a root.
bool eligibility_viewport_edge(struct style_prop_id p);
// The boxes a solver refuses, where the plan states them, under the key the solver's refusal
// carries across the seam: a grid whose auto-placement exceeds an axis's track limit. Children a
// region repeats are counted when they are made, by the solver.
void eligibility_solver_gaps(struct box_summary_list boxes, struct size_option (*layout_parent)(void *context, size_t), void *layout_parent_context, struct size_option (*grid_columns)(void *context, size_t), void *grid_columns_context, struct u8_option (*positions)(void *context, size_t), void *positions_context, void (*gap)(void *context, struct slice), void *gap_context);
// Check the direct children of a validated acyclic tree.
void eligibility_tree_gaps(struct box_summary_list boxes, struct size_option (*parent)(void *context, size_t), void *parent_context, void (*gap)(void *context, struct slice), void *gap_context);
// ---- engine/core/src/layout_seam/env.rs --------------------------------------------------------

struct segment_rect segment_rect_new(float x, float y, float width, float height);
// True iff all four coordinates are finite and width/height are non-negative.
bool segment_rect_is_valid(struct segment_rect self);
struct env_viewport_fold env_viewport_fold_default(void);
// Continuous flat display (`1×1`, non-separating, zero hinges, no segment rects).
struct env_viewport_fold env_viewport_fold_continuous(void);
// Validate canonical invariants matching `kernel_style::Env::segments_consistent` and finite
// non-negative coordinates (`P13`).
bool env_viewport_fold_validate(const struct env_viewport_fold *self, struct slice *error);
// Active row-major segment slice.
struct segment_rect_list env_viewport_fold_active_segments(const struct env_viewport_fold *self);
// Lookup segment `(x, y)` in row-major order (`None` for `1x1` or out-of-range).
struct segment_rect_option env_viewport_fold_segment(const struct env_viewport_fold *self, uint8_t x, uint8_t y);
// Canonical side-by-side vertical split bounds `(left_w, right_x, right_w)` in points when this
// fold separates two horizontal columns (`cols >= 2 && separating`), preserving zero-width
// separating creases and fractional segment widths. Returns `None` on continuous displays,
// non-separating fallback folds (so authored split widths apply), or horizontal-only/tabletop
// folds (`rows == 2, cols == 1`).
struct f32_f32_f32_triple_option env_viewport_fold_vertical_split_bounds(const struct env_viewport_fold *self, float viewport_width);
struct layout_regions layout_regions_none(void);
struct layout_regions layout_regions_some(struct f32_x4_x5 edges);
// Validate that all region insets are finite (and non-negative when present).
bool layout_regions_validate(const struct layout_regions *self, struct slice *error);
// Convert a region report to layout units without losing fractional points.
struct i32_x4_x5_option layout_regions_units(const struct layout_regions *self);
// Resolve a single `(region, edge)` inset against `self` or `safe_area`.
struct f32_option layout_regions_inset_or(const struct layout_regions *self, uint8_t region, uint8_t edge, struct f32_x4 safe_area);
// Quantize four non-negative point edges to 1/64 pt layout units.
struct i32_x4_option env_layout_env_edges_units(struct f32_x4 edges);
// Safe-area insets quantized to 1/64 pt for `ComputedStyle` (`StyleValue::Inset`).
struct i32_x4_option env_layout_env_safe_area_units(const struct env_layout_env *self);
// Validate all fields of `LayoutEnv` fail-closed (`P13`).
bool env_layout_env_validate(const struct env_layout_env *self, struct slice *error);
// ---- engine/core/src/layout_seam/inheritance.rs ------------------------------------------------

bool subscribers_try_copy(const struct subscribers *self, struct subscribers *out, struct core_fault *error);
struct u16_slot_id_pair_list subscribers_entries(const struct subscribers *self);
struct slot_id_option subscribers_head(const struct subscribers *self, uint16_t mask);
bool subscribers_set(struct subscribers *self, uint16_t mask, struct slot_id_option head, struct core_fault *error);
bool layout_seam_subscribe(struct layout_seam *self, struct slot_id id, uint16_t old, uint16_t new, struct txn_journal *j, struct core_fault *error);
bool layout_seam_enqueue_readers(const struct layout_seam *self, const struct subscribers *heads, uint16_t changes, struct slot_id_list *todo, struct core_fault *error);
// ---- engine/core/src/layout_seam/insets.rs -----------------------------------------------------

enum : uint8_t { FONT_VIEWPORT = 16 };
enum : uint8_t { FONT_ROOT = 32 };
bool subscribed_mark(struct subscribed *self, struct slot_id id, const struct computed_style *before, const struct computed_style *after, struct txn_journal *j, struct core_fault *error);
void subscribed_restore(struct subscribed *self, struct slot_id id, uint8_t before, uint8_t after);
bool subscribed_reading(const struct subscribed *self, uint8_t edges, struct slot_id_list *out, struct core_fault *error);
struct font_calculation_option insets_font(const struct insets *self, struct u32_f64_pair arg1, float root, float parent);
bool insets_root_font_readers(const struct insets *self, struct slot_id_list *out, struct core_fault *error);
// The box's subscriptions for its style before and after a change, through the link.
bool insets_mark(struct insets *self, struct slot_id id, const struct computed_style *before, const struct computed_style *after, struct txn_journal *j, struct core_fault *error);
bool layout_seam_set_insets(struct layout_seam *self, struct i32_x4 values, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
bool layout_seam_set_layout_env(struct layout_seam *self, struct env_layout_env env, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
void layout_seam_restore_font_viewport(struct layout_seam *self, struct f32_x2 previous);
void layout_seam_restore_insets(struct layout_seam *self, struct i32_x4 values);
void layout_seam_restore_layout_env(struct layout_seam *self, struct env_layout_env env);
void layout_seam_restore_inset_reader(struct layout_seam *self, struct slot_id id, uint8_t before, uint8_t after);
void insets_enable(struct core_session *session, struct i32_x4 values);
// Enable session-owned `LayoutEnv` storage with an initial full environment sample.
void insets_enable_with_env(struct core_session *session, struct env_layout_env env);
void insets_install(struct core_session *session, struct env_layout_env env, struct i32_x4 values);
// Install the font evaluator selected by this product before mounting its first root.
void core_session_link_font_calculations(struct core_session *self, struct font_calculation_option (*resolve)(uint32_t, double, struct f32_x2, float, float), struct f32_x2 viewport);
bool core_turn_set_font_viewport(struct core_turn *self, struct f32_x2 viewport, struct core_fault *error);
bool core_turn_set_safe_area(struct core_turn *self, struct i32_x4 values, struct core_fault *error);
bool core_turn_set_layout_env(struct core_turn *self, struct env_layout_env env, struct core_fault *error);
// ---- engine/core/src/layout_seam/kind.rs -------------------------------------------------------

// Fixed intrinsic size of a native control button in 1/64 px units.
struct i32_x2 kind_native_button_size(void);
// Qualified `buttonStyles` ordinals for LLP 1258.004. An omitted style uses plain.
struct u32_option kind_measured_button_ordinal(uint32_t style);
// Fixed default intrinsic size of a form control leaf in 1/64 px units.
struct i32_x2_option kind_form_control_size(enum layout_kind kind);
// Every kind a plan or a wire can mount, in wire order.
extern const struct layout_kind_list LAYOUT_KIND_ALL;
bool layout_kind_is_form_control(enum layout_kind self);
bool layout_kind_is_top_layer(enum layout_kind self);
bool layout_kind_is_text(enum layout_kind self);
// Whether this box participates in HTML table formation.
bool layout_kind_is_table_part(enum layout_kind self);
// Whether boxes of this kind cannot hold general layout children.
bool layout_kind_is_leaf(enum layout_kind self);
// Whether this box holds children that layout ignores like captions: the options of a `Select`,
// or the files of a `Video`.
bool layout_kind_holds_unlaid(enum layout_kind self);
// Whether `self` can hold `child` in the layout tree: any non-leaf container, one that holds
// children without a box, or a `Text`/`AbsentText` paragraph holding nested inline
// `Text`/`AbsentText` runs, and an image where the paragraph keeps room for one.
bool layout_kind_accepts_child(enum layout_kind self, enum layout_kind child);
struct layout_kind_option layout_kind_wire(uint32_t n);
// ---- engine/core/src/layout_seam/output.rs -----------------------------------------------------

enum : uint8_t { HORIZONTAL_SCROLL = 128 };
enum : uint8_t { OVERSCROLL_Y = 12 };
#if EXACT_NATIVE
bool extended_ignores_bottom(const struct extended *self);
#endif
// Extra fields kept beside the wire row for change detection and native projection.
bool extended_has_extra(const struct extended *self);
// The nonempty sections, in wire order: border, scroll bounds, typography, pointer events and
// root paint. Indicator width occupies bits 4–5 with no payload.
uint8_t extended_bits(const struct extended *self);
// The bytes that follow a record's layout for these bits.
size_t extended_wire_size(uint8_t bits);
// Whether a dial has changed the box's paint, which no other field shows.
bool layout_output_dialled(const struct layout_output *self);
// Keep demand changes visible even when the image frame stays the same.
extern const uint8_t LAYOUT_OUTPUT_IMAGE_SIZE;
#if EXACT_NATIVE
// A height change moves the top edge of an absolute box with only a bottom inset.
bool layout_output_pinned_bottom(const struct layout_output *self);
#endif
size_t layout_output_wire_size(struct layout_output self);
// Its `order` as a flex or grid item. An absolutely positioned child is none, and paints as if
// its `order` were 0 (CSS Flexible Box Layout 1, §4.1).
int32_t layout_output_order(struct layout_output self);
// The clip a host draws a scroll container's children in and its furthest offsets, from this
// record and the scroll bounds beside it.
struct scroll_port layout_output_scroll_port(struct layout_output self, struct extended_option extended);
bool layout_output_has_presentation(struct layout_output self);
bool layout_output_sticky_top_edge(struct layout_output self);
#if EXACT_NATIVE
bool layout_output_sticky_field_top(struct layout_output self);
#endif
bool layout_output_sticky(struct layout_output self);
uint8_t layout_row_sticky_flags(const struct layout_row *self, const struct computed_style *style);
struct layout_output layout_row_output_with_style(const struct layout_row *self, const struct computed_style *style);
struct extended_option layout_row_extended(const struct layout_row *self, struct border_paint (*borders)(const struct computed_style *), struct body_font body);
struct extended_option layout_row_extended_with_style(const struct layout_row *self, const struct computed_style *style, struct border_paint (*borders)(const struct computed_style *), struct body_font body);
// ---- engine/core/src/layout_seam/points.rs -----------------------------------------------------

// Round a nonnegative point length to the signed layout grid, checking its range.
bool points_point_units(float v, int32_t *out, struct core_fault *error);
// Resolve a node's host text measurement inputs from its kind and computed style.
struct font_size points_font_size(enum layout_kind kind, const struct computed_style *style);
// The run in a paragraph whose own size `from` shrank to `to`, both in 1/64 px.
struct owned_text_run owned_text_run_shrunk(const struct owned_text_run *self, int32_t to, int32_t from);
// The size of a run where its paragraph shrank from one size to another, in 1/64 px.
int32_t points_shrunk_size(int32_t units, int32_t to, int32_t from);
bool platform_text_min_content(const struct platform_text *self, struct slice text, struct measure_font font, struct measurement *out, struct core_fault *error);
bool platform_text_point_geometry(const struct platform_text *self);
bool platform_text_receipt(const struct platform_text *self, struct slice text, struct measure_font font, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
bool platform_text_unwrapped(const struct platform_text *self, struct slice text, struct measure_font font, int32_t arg3, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
bool platform_text_field_receipt(const struct platform_text *self, bool multiline, struct measure_font font, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
bool platform_text_read(const struct platform_text *self, struct slice text, struct measure_font font, float offer, bool min_content, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
float points(int32_t n);
struct u32_x5 point_frame_bits(struct point_frame self);
struct f32_x5 point_frame_fixed(struct layout_seam_rect rect, int32_t baseline);
struct f32_x5 point_frame_unpack(struct point_frame_option precise, struct layout_seam_rect rect, int32_t baseline);
struct f32_x5 layout_output_points(const struct layout_output *self);
struct f32_x4 core_session_host_frame(const struct core_session *self, const struct text_node *row);
void collapsed_push(struct collapsed *self, struct slice part);
size_t collapsed_length(struct collapsed self);
struct grid_lines grid_lines_new(struct measure_font font, int32_t width);
// `count` lines of `length` characters each.
bool grid_lines_line(struct grid_lines *self, size_t length, size_t count, struct core_fault *error);
bool grid_lines_finish(struct grid_lines self, struct measurement *out, struct core_fault *error);
// ---- engine/core/src/layout_seam/runs.rs -------------------------------------------------------

uint8_t runs_run_decorations(const struct computed_style *style);
#if EXACT_MARKDOWN_RUNS
bool core_turn_set_markdown_runs(struct core_turn *self, struct slot_id id, bool enabled, struct core_fault *error);
#endif
#if EXACT_MARKDOWN_RUNS && EXACT_INLINE_ATOMS
// Set a text's declared atoms, or the faces its app supplies. A label or an icon can change what
// the paragraph measures, so its runs are read again.
bool core_turn_set_atoms(struct core_turn *self, struct slot_id id, bool faces, struct slice_option text, struct core_fault *error);
#endif
// Puts the horizontal border and padding of `element` before the first and after the last of its
// texts, which are the runs from `start` (CSS 2.2 §8.6). An image is one text with its own width
// before it.
void runs_runs_pad(struct runs_runs *self, struct slot_id element, size_t start, const struct computed_style *style, enum layout_kind kind);
// The text that a host measures for a run with room beside it, in points. Unicode reserves this
// character for a program's own use.
struct slice runs_with_room(struct f32_x2 arg0, struct slice text);
// The output of a row. A run shrinks by as much as its paragraph.
struct layout_output layout_seam_row_output(const struct layout_seam *self, const struct layout_row *row, const struct computed_style *style);
// Mark the runs of a paragraph that shrinks to another size.
bool layout_seam_touch_runs(struct paged_column_layout_row *rows, struct txn_journal *j, struct slot_id paragraph, struct core_fault *error);
bool layout_seam_collect_descendant_runs(const struct layout_seam *self, struct slot_id slot, uint32_t para_color, struct runs_runs *out, struct core_fault *error);
// Rebuilds the outermost enclosing text paragraph's `OwnedTextRun` list when `slot` participates
// in a nested multi-run paragraph. O(1) no-op on ordinary single-run text nodes and non-text
// containers.
bool layout_seam_sync_paragraph_runs(struct layout_seam *self, struct slot_id slot, struct slot_id_option was_child_of, struct txn_journal *_j, struct layout_driver *driver, struct core_fault *error);
#if EXACT_HOST_APPKIT
struct typography_rows_slice_list_pair runs_mac_measure_text(struct owned_text_run_list runs, struct typography_rows paragraph);
#endif
// ---- engine/core/src/layout_seam/session.rs ----------------------------------------------------

uint64_t session_style_hash(const struct computed_style *s);
bool stored_style_new(struct computed_style style, struct computed_style *retained, struct stored_style *out, struct core_fault *error);
const struct computed_style *stored_style_get(const struct stored_style *self);
bool layout_row_try_copy(const struct layout_row *self, struct layout_row *out, struct core_fault *error);
struct inline_changes inline_changes_merge(struct inline_changes self, struct inline_changes next);
bool layout_seam_shifted(struct layout_seam *self, struct slot_id id, uint8_t mask, struct txn_journal *journal, struct layout_driver *driver, struct core_fault *error);
// Share identical non-empty inline declarations between a repeated row and its peer.
void layout_seam_share_inline_style(struct layout_seam *self, struct slot_id id, struct slot_id peer);
// Only a completed peer with the same cascade inputs can supply a result. Both rows are live in
// this session and use its current fonts and environment.
struct layout_seam_shared_option layout_seam_matching_style(const struct layout_seam *self, struct slot_id id, struct slot_id peer);
struct layout_seam_shared_option layout_seam_peer_style(const struct layout_seam *self, struct slot_id peer, struct slot_id_option parent, enum layout_kind kind, const struct style_site *site, const struct selector_state *state, const struct inline_style *inline_);
#if EXACT_BUTTON_METRICS
struct button_metrics *text_source_buttons(const struct text_source *self);
#endif
#if EXACT_APPLE
// The display's pixels to a point.
float text_source_pixels(const struct text_source *self);
#endif
// The session uses the built-in hostless grid.
bool text_source_uses_default_grid(const struct text_source *self);
// The session uses a custom host `TextMeasurer` rather than the built-in grid or platform host.
bool text_source_uses_custom_measurer(const struct text_source *self);
struct text_measurer *text_source_deref(const struct text_source *self);
void layout_links_poll_retired(struct layout_links *self);
bool layout_links_poll_queue(struct pending_step_list *owners);
struct session_inputs session_inputs_from_u64(uint64_t id);
struct session_inputs_option session_inputs_with_column(uint64_t id, size_t index);
// Link only the readers for the plan's borders and named text styles.
struct core_session session_inputs_with_links(struct session_inputs self, struct border_paint (*borders)(const struct computed_style *), const struct named_named *styles);
// Give a session its design's modes before anything is mounted.
void core_session_link_modes(struct core_session *self, struct modes modes);
const struct modes *core_session_modes(const struct core_session *self);
// Link the declarations whose paint reads the body, including repeated mounts.
void core_session_link_body_paint(struct core_session *self, bool (*reads)(void *context, uint32_t, struct u32_option), void *context);
// Drop the previous design's lookup after its live mounts have been rebound.
void core_session_clear_body_paint(struct core_session *self);
// Set native button caption sizing for current and future layout drivers (`LLP 1258.003` D1).
void core_session_set_native_button_sizing(struct core_session *self, bool enabled);
// Detach the current and displaced layout drivers so a closing host can poll their storage.
struct pending_step core_session_take_layout_retirement(struct core_session *self);
// The installed solver, for comparing a retained layout with a fresh job.
struct layout_driver *core_session_layout_driver(const struct core_session *self);
void core_session_set_layout_driver(struct core_session *self, struct layout_driver *driver);
// A keyed region's parent is a container: a live slot laid out as a text, or not laid out at all,
// is the wrong type (`1190/mount-container`).
bool core_session_require_region_parent(const struct core_session *self, struct slot_id id, struct core_fault *error);
void core_session_set_layout_factory(struct core_session *self, struct layout_driver *(*factory)(void));
// The layout driver reported scrollport bounds on flush. A scroll reads only the settled row.
struct scroll_port_option core_session_scroll_port(const struct core_session *self, struct slot_id id);
// A node's settled layout record, as the next revision would publish it.
struct layout_output_option core_session_layout_output(const struct core_session *self, struct slot_id id);
// A top-layer box uses document coordinates while retaining its logical parent.
struct layout_seam_rect_slot_id_option_pair_option core_session_geometry_box(const struct core_session *self, struct slot_id id);
// Whether a host scrolls this node. A clipped box has scroll bounds too, but nothing moves it.
bool core_session_is_scroller(const struct core_session *self, struct slot_id id);
// The border paint and scroll bounds settled beside a node's layout record, where it has either.
struct extended_option core_session_layout_extended(const struct core_session *self, struct slot_id id);
// The body font the session's styles are computed at.
struct body_font core_session_body_font(const struct core_session *self);
const struct computed_style *core_session_computed_style(const struct core_session *self, struct slot_id id);
// Encoded Tier-2 glyph lines from the installed layout driver, when present.
struct slice_option core_session_glyph_lines(const struct core_session *self, struct slot_id id);
// Advance the layout driver's host environment revision (Dynamic Type / Bold Text / locale /
// registered fonts) and immediately re-shape & flush settled layout so subsequent scene
// publication sees the updated glyph lines even at an unchanged viewport (`LLP 1236.000` D4).
void core_session_set_layout_env_revision(struct core_session *self, uint64_t rev);
#if EXACT_BUTTON_METRICS
bool core_session_replace_button_metrics(struct core_session *self, struct button_metrics *next, struct core_verdict *error);
#endif
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
// A backing scale change can alter intrinsic widths at a fixed viewport.
bool core_session_remeasure_text(struct core_session *self, struct core_verdict *error);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
bool core_session_project_control_content(struct core_session *self, struct slot_id id, enum string_property field, const struct scene_delta_text *value, struct core_fault *error);
#endif
#if EXACT_SELECT_CONTROL && !EXACT_HOST_APPKIT
// UIKit shows an option’s value when it has no label.
bool core_session_reserve_select_value(struct core_session *self, struct slot_id id, const struct scene_delta_text *value, struct core_fault *error);
#endif
bool core_session_flush_layout(struct core_session *self, struct core_fault *error);
// A missing text binding contributes no run. An authored empty run still has metrics.
bool core_turn_text_present(struct core_turn *self, struct slot_id id, bool present, struct core_fault *error);
// An invalid interval has no value and measures as an activity indicator.
bool core_turn_progress_present(struct core_turn *self, struct slot_id id, bool present, struct core_fault *error);
bool core_turn_field_multiline(struct core_turn *self, struct slot_id id, bool multiline, struct core_fault *error);
bool core_turn_pressable_link(struct core_turn *self, struct slot_id id, bool linked, struct core_fault *error);
// Switch a container between ordinary flow and an out-of-flow modal dialog block.
bool core_turn_dialog_block(struct core_turn *self, struct slot_id id, bool modal, struct core_fault *error);
bool core_turn_set_intrinsic_size(struct core_turn *self, struct slot_id id, struct f32_f32_pair_option size, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
// Replace what a native view reported: its natural size and its first baseline in points.
bool core_turn_set_native_measurement(struct core_turn *self, struct slot_id id, struct f32_f32_pair_option size, struct f32_option baseline, struct core_fault *error);
#endif
// Set or clear the other titles of a native button, `\n`-separated, on its caption.
bool core_turn_set_sizing_titles(struct core_turn *self, struct slot_id id, struct slice_option titles, struct core_fault *error);
// Update or clear `\n`-separated measurement reservation candidates on a text node.
bool core_turn_set_text_reservation(struct core_turn *self, struct slot_id id, struct slice_option reservation, struct core_fault *error);
// The source stays available for bindings when a label switches markup.
bool core_turn_set_markdown(struct core_turn *self, struct slot_id id, bool enabled, struct core_fault *error);
// Set an SVG node's viewBox natural ratio when `id` is an `Svg` box; no-op on other kinds.
bool core_turn_set_svg_view_box(struct core_turn *self, struct slot_id id, struct f32_f32_pair_option size, struct core_fault *error);
// Set a textarea's preferred row count (stored as `(rows as f32, 0.0)` in intrinsic storage).
bool core_turn_set_textarea_rows(struct core_turn *self, struct slot_id id, struct u32_option rows, struct core_fault *error);
// Set a table cell's `colspan` (`row == false`) or `rowspan` (`row == true`); no-op on other
// kinds.
bool core_turn_set_table_span(struct core_turn *self, struct slot_id id, bool row_span, struct u32_option span, struct core_fault *error);
bool core_turn_set_view_regions(struct core_turn *self, struct slot_id id, struct view_report report, struct core_fault *error);
bool core_turn_set_owner(struct core_turn *self, struct slot_id id, struct owner_block_option owner, struct i32_i32_option_pair_option container, struct core_fault *error);
// Cover (`covered == true`, solver `display: none`) or uncover a box in layout.
bool core_turn_set_covered(struct core_turn *self, struct slot_id id, bool covered, struct core_fault *error);
// Take a covered page out of the flow in the box it has, or put it back.
bool core_turn_set_aside(struct core_turn *self, struct slot_id page, bool aside, struct core_fault *error);
bool core_turn_change_kind(struct core_turn *self, struct slot_id id, enum layout_kind off, enum layout_kind on, bool enable, struct core_fault *error);
bool core_turn_layout_node(struct core_turn *self, struct slice text, struct slot_id_option parent, enum layout_kind kind, struct constraints space, struct style_site site, struct slot_id *out, struct core_fault *error);
bool core_turn_layout_node_before(struct core_turn *self, struct slice text, struct slot_id_option parent, enum layout_kind kind, struct constraints space, struct style_site site, struct inline_style inline_, struct slot_id_option peer, struct insert_point *before, struct slot_id *out, struct core_fault *error);
bool core_turn_body_paint(struct core_turn *self, struct slot_id id, struct u32_option declaration, struct core_fault *error);
// Update a live mount's subscription in the same turn as a design change.
bool core_turn_set_body_paint(struct core_turn *self, struct slot_id id, bool active, struct core_fault *error);
struct style_operand_option core_turn_inline_style_value(const struct core_turn *self, struct slot_id id, struct style_prop_id property);
bool core_turn_set_style_value(struct core_turn *self, struct slot_id id, struct style_prop_id property, struct style_operand_option value, struct core_fault *error);
void core_turn_share_inline_style(struct core_turn *self, struct slot_id id, struct slot_id_option peer);
// Bound declarations are validated and journaled in order. Only the resulting cascade can be
// observed by the following field or child.
bool core_turn_with_style_run(struct core_turn *self, struct slot_id id, struct slot_id_option peer, size_t declarations, bool (*publish)(void *context, struct core_turn *, struct core_fault *error), void *context, struct core_fault *error);
bool core_turn_set_layout_style(struct core_turn *self, struct slot_id id, struct style_site site, struct core_fault *error);
bool core_turn_set_body_font(struct core_turn *self, struct slot_id_list roots, struct body_font body, struct core_fault *error);
// Show the design in `modes`, whose tokens are those of the modes in force unless the design
// itself changed.
bool core_turn_set_modes(struct core_turn *self, struct modes modes, struct core_fault *error);
const struct modes *core_turn_modes(const struct core_turn *self);
bool core_turn_is_text(const struct core_turn *self, struct slot_id id);
struct slot_id_option core_turn_layout_parent(const struct core_turn *self, struct slot_id id);
bool core_turn_is_rtl(const struct core_turn *self, struct slot_id id);
bool core_turn_layout_fills_root(const struct core_turn *self, struct slot_id id);
// Flush layout in the current turn and read `id`'s settled bounding box (`LLP 1212.003` D1).
bool core_turn_layout_rect(struct core_turn *self, struct slot_id id, struct layout_seam_rect *out, struct core_fault *error);
bool core_turn_constrain_root(struct core_turn *self, struct slot_id id, struct constraints space, struct core_fault *error);
// ---- engine/core/src/layout_seam/tree.rs -------------------------------------------------------

bool layout_seam_place_before(struct layout_seam *self, struct slot_id id, struct slot_id parent, struct slot_id_option before, struct bool_option _forward, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
// `next`, or the first sibling after it that the solver has among the parent's children.
struct slot_id_option layout_seam_in_flow(const struct layout_seam *self, struct slot_id_option next);
bool layout_seam_unmount(struct layout_seam *self, struct slot_id id, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
// ---- engine/core/src/lib.rs --------------------------------------------------------------------

struct core_fault core_fault_from_unit(void);
struct core_session core_session_unlinked(uint64_t session_id);
// The session's table-work counters (development builds count; release keeps none).
const struct table_work_table_work *core_session_table_work(const struct core_session *self);
struct journal_revision_dedup_stamp_pair core_session_clocks(const struct core_session *self);
struct turn_record_list core_session_outcomes(const struct core_session *self);
// Forget the outcome of every settled transaction but the last refusal's, which `status` reports;
// the unsettled ones stay pending.
void core_session_forget_settled_outcomes(struct core_session *self);
struct reader_projection core_session_reader(const struct core_session *self);
// The border paint and scroll bounds the reader's record of a node carries, where it has either.
struct extended_option core_session_reader_extended(const struct core_session *self, struct slot_id id);
bool core_session_acknowledge(struct core_session *self, uint64_t epoch, struct core_fault *error);
bool core_session_deliver_unit(struct core_session *self, struct capability_record cap, struct door_completion reply, bool (*action)(void *context, struct core_turn *, struct core_fault *error), void *context, struct core_verdict *error);
bool core_session_turn_capability_record_option(struct core_session *self, bool (*action)(void *context, struct core_turn *, struct capability_record_option *out, struct core_fault *error), void *context, struct capability_record_option *out, struct core_verdict *error);
bool core_session_turn_unit(struct core_session *self, bool (*action)(void *context, struct core_turn *, struct core_fault *error), void *context, struct core_verdict *error);
bool core_session_run_capability_record_option(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct capability_record_option *out, struct core_fault *error), void *context, struct capability_record_option *out, struct core_verdict *error);
bool core_session_run_unit(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct core_fault *error), void *context, struct core_verdict *error);
bool core_session_run_open_capability_record_option(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct capability_record_option *out, struct core_fault *error), void *context, struct dedup_stamp stamp, uint64_t epoch, struct capability_record_option *out, struct core_verdict *error);
bool core_session_run_open_unit(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct core_fault *error), void *context, struct dedup_stamp stamp, uint64_t epoch, struct core_verdict *error);
// Step 2 writes the already reserved log entry and fixed-size cells.
bool core_session_finish(struct core_session *self, struct capability_record_option cap, struct refusal_cause_option cause, struct core_verdict *error);
// Stage the turn's writes and splices into the next reader and delta, and say whether they change
// it.
bool core_session_prepare(struct core_session *self, struct watermark mark, uint64_t epoch, struct reader_projection *reader, struct scene_delta_pending *pending, bool *out, struct core_fault *error);
// The plan's typed declaration, including the current host's metric column.
struct value_style_value_option core_turn_baked_style(const struct core_turn *self, struct u32_option declaration, struct style_prop_id property, bool written, struct literal_literal value);
const struct table_work_table_work *core_turn_table_work(const struct core_turn *self);
struct text_node_option core_turn_read(const struct core_turn *self, struct slot_id id);
bool core_turn_stage_bool(struct core_turn *self, bool (*f)(void *context, struct core_session *, bool *out, struct core_fault *error), void *context, bool *out, struct core_fault *error);
bool core_turn_stage_demand_value(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct demand_value *out, struct core_fault *error), void *context, struct demand_value *out, struct core_fault *error);
bool core_turn_stage_capability_record(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct capability_record *out, struct core_fault *error), void *context, struct capability_record *out, struct core_fault *error);
bool core_turn_stage_inline_changes(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct inline_changes *out, struct core_fault *error), void *context, struct inline_changes *out, struct core_fault *error);
bool core_turn_stage_slot_id(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct slot_id *out, struct core_fault *error), void *context, struct slot_id *out, struct core_fault *error);
bool core_turn_stage_unit(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct core_fault *error), void *context, struct core_fault *error);
bool core_turn_guarded_bool(struct core_turn *self, bool (*f)(void *context, struct core_session *, bool *out, struct core_fault *error), void *context, bool *out, struct core_fault *error);
bool core_turn_guarded_demand_value(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct demand_value *out, struct core_fault *error), void *context, struct demand_value *out, struct core_fault *error);
bool core_turn_guarded_capability_record(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct capability_record *out, struct core_fault *error), void *context, struct capability_record *out, struct core_fault *error);
bool core_turn_guarded_layout_seam_rect(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct layout_seam_rect *out, struct core_fault *error), void *context, struct layout_seam_rect *out, struct core_fault *error);
bool core_turn_guarded_inline_changes(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct inline_changes *out, struct core_fault *error), void *context, struct inline_changes *out, struct core_fault *error);
bool core_turn_guarded_slot_id(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct slot_id *out, struct core_fault *error), void *context, struct slot_id *out, struct core_fault *error);
bool core_turn_guarded_unit(struct core_turn *self, bool (*f)(void *context, struct core_session *, struct core_fault *error), void *context, struct core_fault *error);
bool core_turn_create_text(struct core_turn *self, struct slice text, struct slot_id *out, struct core_fault *error);
bool core_turn_set_text(struct core_turn *self, struct slot_id id, struct slice text, struct core_fault *error);
bool core_turn_set_string_property(struct core_turn *self, struct slot_id id, enum string_property kind, struct slice value, struct core_fault *error);
bool core_turn_clear_string_property(struct core_turn *self, struct slot_id id, enum string_property kind, struct core_fault *error);
bool core_turn_set_style_choice(struct core_turn *self, struct slot_id id, uint16_t field, uint32_t choice, struct core_fault *error);
bool core_turn_clear_style_choice(struct core_turn *self, struct slot_id id, uint16_t field, struct core_fault *error);
bool core_turn_set_style_choice_pair(struct core_turn *self, struct slot_id id, uint16_t field, struct u32_x2 pair, struct core_fault *error);
bool core_turn_clear_style_choice_pair(struct core_turn *self, struct slot_id id, uint16_t field, struct core_fault *error);
// The journal line of each carried column this turn's writes cleared because its value was of
// another kind, in the order written and in the words of the link that wrote it: a column of the
// plan's own nodes, of a repeated row or of a region's arm alike. Reached through the columns'
// link.
void core_turn_unset_lines(const struct core_turn *self, struct slice_list *lines);
// The last bar write wins, including a reset to the default appearance.
struct bool_option core_turn_staged_transparent_bar(const struct core_turn *self, struct slot_id slot);
bool core_turn_pane_requests_changed(const struct core_turn *self, uint16_t presentation);
// Whether this open turn gives a node a navigation key, as a page that mounts does.
bool core_turn_pane_mounted(const struct core_turn *self);
// Whether `id` is live and has not been removed in this open turn.
bool core_turn_is_live(const struct core_turn *self, struct slot_id id);
// Inspect staged time and interval bindings before publishing the turn.
void core_turn_for_each_time_write(const struct core_turn *self, uint16_t datetime_col, uint16_t format_col, struct u16_x2 arg3, void (*f)(void *context, struct slot_id, struct time_write), void *context);
// Set or clear a carried column of the node, by the rule the link gives its kind. A value of
// another kind refuses its own write and nothing else: the column is unset and the answer is
// `false`. The link is the caller's: a session holds none, so only a product whose plan sets a
// carried property names this entry.
bool core_turn_set_column(struct core_turn *self, const struct columns_link *link, struct slot_id id, uint16_t column, enum columns_kind kind, struct operand_option value, bool *out, struct core_fault *error);
bool core_turn_set_role(struct core_turn *self, struct slot_id id, struct u32_option role, struct core_fault *error);
bool core_turn_clear_heading_level(struct core_turn *self, struct slot_id id, struct core_fault *error);
bool core_turn_set_heading_level(struct core_turn *self, struct slot_id id, uint32_t level, struct core_fault *error);
// The carrier receives the issuing record with the turn's committed outbox.
bool core_turn_issue_work(struct core_turn *self, struct capability_record *out, struct core_fault *error);
bool core_turn_cancel_work(struct core_turn *self, struct capability_record cap, struct core_fault *error);
const struct scene_delta_text *core_session_current_text(const struct core_session *self, struct slot_id id);
void core_session_reset_writes(struct core_session *self, struct watermark mark);
bool core_session_text(struct core_session *self, struct slice s, struct scene_delta_text *out, struct core_fault *error);
bool core_session_unmount_node(struct core_session *self, struct slot_id id, struct slot_id_option handled_parent, struct core_fault *error);
bool core_session_stage(struct core_session *self, struct journal_write write, struct core_fault *error);
// ---- engine/core/src/order_tree.rs -------------------------------------------------------------

enum : size_t { FANOUT = 32 };
enum : size_t { ORDER_TREE_MIN = 16 };
enum : size_t { ORDER_TREE_LEVELS = 9 };
void order_tree_counts_add(struct order_tree_counts *self, struct order_tree_counts b);
void order_tree_counts_subtract(struct order_tree_counts *self, struct order_tree_counts b);
// A block that no entry of its parent names: the order's own links are broken.
[[noreturn]] void order_tree_orphan(void);
bool order_tree_copy_entries(struct order_tree_entry_list entries, bool for_insert, struct order_tree_entry_list *out, struct core_fault *error);
bool order_tree_split_entries(struct order_tree_entry_list *entries, size_t at, struct order_tree_entry_list *out, struct core_fault *error);
struct order_tree_counts order_tree_block_counts(const struct order_tree_block *self);
struct slot_id_u32_pair_list small_entries(const struct small *self);
uint32_t small_rendered(const struct small *self);
bool small_try_clone(const struct small *self, struct small *out, struct core_fault *error);
bool b_tree_new(const struct order_pool *pool, struct b_tree *out, struct core_fault *error);
struct counted_order_tree counted_order_tree_new(struct order_pool pool);
uint32_t counted_order_tree_len(const struct counted_order_tree *self);
bool counted_order_tree_is_empty(const struct counted_order_tree *self);
uint32_t counted_order_tree_rendered_len(const struct counted_order_tree *self);
bool counted_order_tree_rank_rendered(const struct counted_order_tree *self, struct slot_id id, uint32_t *out, struct core_fault *error);
bool counted_order_tree_rank_logical(const struct counted_order_tree *self, struct slot_id id, uint32_t *out, struct core_fault *error);
bool counted_order_tree_select_rendered(const struct counted_order_tree *self, uint32_t n, struct slot_id_u32_pair *out, struct core_fault *error);
bool counted_order_tree_select_logical(const struct counted_order_tree *self, uint32_t n, struct slot_id *out, struct core_fault *error);
bool counted_order_tree_insert_in_turn(struct counted_order_tree *self, uint32_t index, struct slot_id handle, uint32_t rendered_width, uint32_t *out, struct core_fault *error);
bool counted_order_tree_remove_in_turn(struct counted_order_tree *self, struct slot_id h, struct u32_u32_pair *out, struct core_fault *error);
// Remove the adjacent prefix of these unit-width rows in one leaf.
bool counted_order_tree_remove_rows(struct counted_order_tree *self, struct slot_id_list rows, struct u32_size_pair *out, struct core_fault *error);
bool counted_order_tree_move_in_turn(struct counted_order_tree *self, struct slot_id h, uint32_t dest, struct u32_u32_u32_triple *out, struct core_fault *error);
bool counted_order_tree_try_clone(const struct counted_order_tree *self, struct counted_order_tree *out, struct core_fault *error);
struct slot_id_list counted_order_tree_iter(const struct counted_order_tree *self);
uint32_t b_tree_len(const struct b_tree *self);
uint32_t b_tree_rendered_len(const struct b_tree *self);
size_t b_tree_block_index(const struct b_tree *self, uint64_t id);
const struct order_tree_block *b_tree_block(const struct b_tree *self, uint64_t id);
bool b_tree_edit(struct b_tree *self, uint64_t id, struct order_tree_block **out, struct core_fault *error);
bool b_tree_locate(const struct b_tree *self, struct slot_id handle, void (*visit)(void *context, uint64_t, size_t), void *context, struct order_tree_counts *out, struct core_fault *error);
size_t b_tree_child_index(const struct b_tree *self, uint64_t parent, uint64_t id);
bool b_tree_rank_rendered(const struct b_tree *self, struct slot_id id, uint32_t *out, struct core_fault *error);
bool b_tree_rank_logical(const struct b_tree *self, struct slot_id id, uint32_t *out, struct core_fault *error);
bool b_tree_select(const struct b_tree *self, uint32_t n, bool rendered, struct slot_id_u32_pair *out, struct core_fault *error);
bool b_tree_select_rendered(const struct b_tree *self, uint32_t n, struct slot_id_u32_pair *out, struct core_fault *error);
bool b_tree_select_logical(const struct b_tree *self, uint32_t n, struct slot_id *out, struct core_fault *error);
bool b_tree_allocate(struct b_tree *self, struct order_tree_block b, uint64_t *out, struct core_fault *error);
bool b_tree_adopt(struct b_tree *self, uint64_t id, struct order_tree_entry_list entries, struct core_fault *error);
struct order_tree_entry b_tree_child(const struct b_tree *self, uint64_t id);
bool b_tree_insert_in_turn(struct b_tree *self, uint32_t index, struct slot_id handle, uint32_t rendered_width, uint32_t *out, struct core_fault *error);
bool b_tree_remove_run(struct b_tree *self, struct slot_id_list rows, struct u32_order_tree_counts_pair *out, struct core_fault *error);
struct slot_id_option order_tree_tree_cursor_next(struct order_tree_tree_cursor *self);
// ---- engine/core/src/order_tree/storage.rs -----------------------------------------------------

uint64_t core_storage_node_key(const struct core_storage_node *self);
enum : size_t { STORAGE_WIDTH = 64 };
bool core_storage_pages_branch(struct core_storage_pages *out, struct core_fault *error);
bool core_storage_pages_full(const struct core_storage_pages *self);
bool core_storage_pages_insert(struct core_storage_pages *self, uint32_t level, size_t prefix, struct storage_slot slot, size_t *out, struct core_fault *error);
bool core_storage_pages_grow(struct core_storage_pages *self, uint32_t *levels, struct storage_slot slot, size_t *out, struct core_fault *error);
size_t core_storage_pages_child(size_t index, uint32_t level);
struct storage_slot *core_storage_pages_slot(const struct core_storage_pages *self, size_t index, uint32_t level);
struct storage_slot *core_storage_pages_slot_mut(struct core_storage_pages *self, size_t index, uint32_t level);
void core_storage_pages_trim(struct core_storage_pages *self, uint32_t *levels);
struct storage_slot *storage_arena_index(struct storage_arena *self, size_t index);
struct storage_slot *storage_arena_index_mut(struct storage_arena *self, size_t index);
void storage_arena_retain(struct storage_arena *self, size_t index);
void storage_arena_release(struct storage_arena *self, size_t index);
bool storage_arena_allocate(struct storage_arena *self, struct core_storage_node node, size_t *out, struct core_fault *error);
bool storage_arena_unique(struct storage_arena *self, size_t index, bool for_insert, size_t *out, struct core_fault *error);
size_t storage_arena_leaf(struct storage_arena *self, size_t index, uint64_t key);
// The leaf `key` leads to, as `Arena::leaf` finds it, and how many forks the way passed, each
// recorded in `passed`; no count where the way is longer than a walk records.
struct size_size_option_pair storage_arena_walk(struct storage_arena *self, size_t index, uint64_t key, struct passed_x32 *passed);
bool storage_arena_path(struct storage_arena *self, size_t *root, uint64_t key, uint64_t stop, struct storage_link *out, struct core_fault *error);
size_t storage_link_get(struct storage_link self, size_t root, struct storage_arena *arena);
void storage_link_set(struct storage_link self, size_t *root, struct storage_arena *arena, size_t index);
void order_pool_give_back(const struct order_pool *self);
bool order_pool_allocate(const struct order_pool *self, struct storage_storage *out, struct core_fault *error);
struct storage_storage storage_storage_clone(const struct storage_storage *self);
void storage_storage_drop(struct storage_storage *self);
struct order_pool storage_storage_shared_pool(const struct storage_storage *self);
size_t storage_storage_index(const struct storage_storage *self, uint64_t key);
const struct order_tree_block *storage_storage_block(const struct storage_storage *self, size_t index);
bool storage_storage_edit(struct storage_storage *self, uint64_t key, bool for_insert, struct order_tree_block **out, struct core_fault *error);
struct u64_option storage_storage_location(const struct storage_storage *self, uint32_t slot);
bool storage_storage_put_block(struct storage_storage *self, uint64_t id, struct order_tree_block b, struct core_fault *error);
bool storage_storage_locate(struct storage_storage *self, uint32_t slot, uint64_t leaf, struct core_fault *error);
// Locate a slot that has no locator; `false`, with nothing changed, for one that has.
bool storage_storage_locate_new(struct storage_storage *self, uint32_t slot, uint64_t leaf, bool *out, struct core_fault *error);
// Whether the whole order is one block, whose rows need no locators.
bool storage_storage_single(const struct storage_storage *self);
bool storage_storage_put(struct storage_storage *self, struct core_storage_node node, struct core_fault *error);
// Put `node` under its key. Where `replace` is unset and the key is held, nothing changes and
// `false` is returned.
bool storage_storage_place(struct storage_storage *self, struct core_storage_node node, bool replace, bool *out, struct core_fault *error);
void storage_storage_keep_block(struct storage_storage *self, uint64_t id);
bool storage_storage_forget_slot(struct storage_storage *self, uint32_t slot, struct core_fault *error);
bool storage_storage_remove(struct storage_storage *self, uint64_t key, struct core_fault *error);
// ---- engine/core/src/ordered.rs ----------------------------------------------------------------

// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct slice_bool_map ordered_small_map_slice_bool(struct slice_bool_pair_list entries);
// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct slice_slot_id_map ordered_small_map_slice_slot_id(struct slice_slot_id_pair_list entries);
// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct size_size_size_pair_map ordered_small_map_size_size_size_pair(struct size_size_size_pair_pair_list entries);
struct ordered_ordered_size_ordered_ordered_slice_unit ordered_ordered_size_ordered_ordered_slice_unit_clone(const struct ordered_ordered_size_ordered_ordered_slice_unit *self);
struct ordered_ordered_slice_size ordered_ordered_slice_size_clone(const struct ordered_ordered_slice_size *self);
struct ordered_ordered_slice_instances_frame_plan_value_shared ordered_ordered_slice_instances_frame_plan_value_shared_clone(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self);
struct ordered_ordered_slice_slot_id ordered_ordered_slice_slot_id_clone(const struct ordered_ordered_slice_slot_id *self);
struct ordered_ordered_slice_unit ordered_ordered_slice_unit_clone(const struct ordered_ordered_slice_unit *self);
struct ordered_ordered_slice_u32_instances_context_plan_value_pair ordered_ordered_slice_u32_instances_context_plan_value_pair_clone(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self);
struct ordered_ordered_slot_id_live_node ordered_ordered_slot_id_live_node_clone(const struct ordered_ordered_slot_id_live_node *self);
struct ordered_ordered_size_ordered_ordered_slice_unit ordered_ordered_size_ordered_ordered_slice_unit_default(void);
struct ordered_ordered_slice_size ordered_ordered_slice_size_default(void);
struct ordered_ordered_slice_instances_frame_plan_value_shared ordered_ordered_slice_instances_frame_plan_value_shared_default(void);
struct ordered_ordered_slice_slot_id ordered_ordered_slice_slot_id_default(void);
struct ordered_ordered_slice_unit ordered_ordered_slice_unit_default(void);
struct ordered_ordered_slice_u32_instances_context_plan_value_pair ordered_ordered_slice_u32_instances_context_plan_value_pair_default(void);
struct ordered_ordered_slot_id_live_node ordered_ordered_slot_id_live_node_default(void);
size_t ordered_ordered_slice_instances_frame_plan_value_shared_len(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self);
size_t ordered_ordered_slice_unit_len(const struct ordered_ordered_slice_unit *self);
size_t ordered_ordered_slice_u32_instances_context_plan_value_pair_len(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self);
bool ordered_ordered_slice_instances_frame_plan_value_shared_is_empty(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self);
bool ordered_ordered_slice_unit_is_empty(const struct ordered_ordered_slice_unit *self);
bool ordered_ordered_slice_u32_instances_context_plan_value_pair_is_empty(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self);
const struct ordered_ordered_slice_unit *ordered_ordered_size_ordered_ordered_slice_unit_get_size(const struct ordered_ordered_size_ordered_ordered_slice_unit *self, size_t key);
struct size_option core_ordered_ordered_slice_size_get_slice(const struct ordered_ordered_slice_size *self, struct slice key);
struct instances_frame_plan_value *ordered_ordered_slice_instances_frame_plan_value_shared_get_slice(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self, struct slice key);
struct slot_id_option ordered_ordered_slice_slot_id_get_slice(const struct ordered_ordered_slice_slot_id *self, struct slice key);
const struct u32_instances_context_plan_value_pair *ordered_ordered_slice_u32_instances_context_plan_value_pair_get_slice(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, struct slice key);
// The key as the map holds it, with its value.
struct size_ordered_ordered_slice_unit_ref_pair_option ordered_ordered_size_ordered_ordered_slice_unit_get_key_value_size(const struct ordered_ordered_size_ordered_ordered_slice_unit *self, size_t key);
// The key as the map holds it, with its value.
struct slice_size_pair_option core_ordered_ordered_slice_size_get_key_value_slice(const struct ordered_ordered_slice_size *self, struct slice key);
// The key as the map holds it, with its value.
struct slice_instances_frame_plan_value_shared_pair_option ordered_ordered_slice_instances_frame_plan_value_shared_get_key_value_slice(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self, struct slice key);
// The key as the map holds it, with its value.
struct slice_slot_id_pair_option ordered_ordered_slice_slot_id_get_key_value_slice(const struct ordered_ordered_slice_slot_id *self, struct slice key);
// The key as the map holds it, with its value.
struct slice_u32_instances_context_plan_value_pair_ref_pair_option ordered_ordered_slice_u32_instances_context_plan_value_pair_get_key_value_slice(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, struct slice key);
bool ordered_ordered_size_ordered_ordered_slice_unit_contains_key_size(const struct ordered_ordered_size_ordered_ordered_slice_unit *self, size_t key);
bool ordered_ordered_slice_instances_frame_plan_value_shared_contains_key_slice(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self, struct slice key);
bool ordered_ordered_slice_u32_instances_context_plan_value_pair_contains_key_slice(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, struct slice key);
bool ordered_ordered_slot_id_live_node_contains_key_slot_id(const struct ordered_ordered_slot_id_live_node *self, struct slot_id key);
// Every entry, in key order.
struct size_ordered_ordered_slice_unit_ref_pair_list ordered_ordered_size_ordered_ordered_slice_unit_iter(const struct ordered_ordered_size_ordered_ordered_slice_unit *self);
// Every entry, in key order.
struct slice_instances_frame_plan_value_shared_pair_list ordered_ordered_slice_instances_frame_plan_value_shared_iter(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self);
// Every entry, in key order.
struct slice_list ordered_ordered_slice_unit_iter(const struct ordered_ordered_slice_unit *self);
// The entries whose keys are at or after `from`, in key order.
struct slice_slot_id_pair_list ordered_ordered_slice_slot_id_range_from(const struct ordered_ordered_slice_slot_id *self, struct slice from);
// Visit every entry in key order without allocating an iterator stack.
void ordered_ordered_slice_instances_frame_plan_value_shared_for_each(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self, void (*f)(void *context, struct slice, struct instances_frame_plan_value *), void *context);
// Visit every entry in key order without allocating an iterator stack.
void ordered_ordered_slice_u32_instances_context_plan_value_pair_for_each(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, void (*f)(void *context, struct slice, const struct u32_instances_context_plan_value_pair *), void *context);
// Visit entries with keys at or after `from` in key order without allocating an iterator stack.
void ordered_ordered_slice_instances_frame_plan_value_shared_for_each_from_slice(const struct ordered_ordered_slice_instances_frame_plan_value_shared *self, struct slice from, bool (*f)(void *context, struct slice, struct instances_frame_plan_value *), void *context);
// Visit entries with keys at or after `from` in key order without allocating an iterator stack.
void ordered_ordered_slice_u32_instances_context_plan_value_pair_for_each_from_slice(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, struct slice from, bool (*f)(void *context, struct slice, const struct u32_instances_context_plan_value_pair *), void *context);
struct size_list ordered_ordered_size_ordered_ordered_slice_unit_keys(const struct ordered_ordered_size_ordered_ordered_slice_unit *self);
struct slice_list ordered_ordered_slice_unit_keys(const struct ordered_ordered_slice_unit *self);
// Whether two maps share their root: a copy no write has changed.
bool ordered_ordered_slot_id_live_node_ptr_eq(const struct ordered_ordered_slot_id_live_node *self, const struct ordered_ordered_slot_id_live_node *other);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_size_ordered_ordered_slice_unit_insert(struct ordered_ordered_size_ordered_ordered_slice_unit *self, size_t key, struct ordered_ordered_slice_unit value);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_slice_size_insert(struct ordered_ordered_slice_size *self, struct slice key, size_t value);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_slice_instances_frame_plan_value_shared_insert(struct ordered_ordered_slice_instances_frame_plan_value_shared *self, struct slice key, struct instances_frame_plan_value *value);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_slice_slot_id_insert(struct ordered_ordered_slice_slot_id *self, struct slice key, struct slot_id value);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_slice_unit_insert(struct ordered_ordered_slice_unit *self, struct slice key);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_slice_u32_instances_context_plan_value_pair_insert(struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, struct slice key, struct u32_instances_context_plan_value_pair value);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_size_ordered_ordered_slice_unit_remove_size(struct ordered_ordered_size_ordered_ordered_slice_unit *self, size_t key);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_slice_size_remove_slice(struct ordered_ordered_slice_size *self, struct slice key);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_slice_instances_frame_plan_value_shared_remove_slice(struct ordered_ordered_slice_instances_frame_plan_value_shared *self, struct slice key);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_slice_slot_id_remove_slice(struct ordered_ordered_slice_slot_id *self, struct slice key);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_slice_unit_remove_slice(struct ordered_ordered_slice_unit *self, struct slice key);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_slice_u32_instances_context_plan_value_pair_remove_slice(struct ordered_ordered_slice_u32_instances_context_plan_value_pair *self, struct slice key);
// Remove `key`; returns whether it was present. An absent key copies nothing.
bool ordered_ordered_slot_id_live_node_remove_slot_id(struct ordered_ordered_slot_id_live_node *self, struct slot_id key);
// ---- engine/core/src/scene_delta.rs ------------------------------------------------------------

bool scene_delta_text_try_string(const struct scene_delta_text *self, struct slice *out, struct core_fault *error);
struct slice core_scene_delta_text_with_str_slice(const struct scene_delta_text *self, struct slice (*read)(void *context, struct slice), void *context);
bool scene_delta_text_with_str_bool(const struct scene_delta_text *self, bool (*read)(void *context, struct slice), void *context);
float scene_delta_text_with_str_f32(const struct scene_delta_text *self, float (*read)(void *context, struct slice), void *context);
double scene_delta_text_with_str_f64(const struct scene_delta_text *self, double (*read)(void *context, struct slice), void *context);
uint32_t scene_delta_text_with_str_u32(const struct scene_delta_text *self, uint32_t (*read)(void *context, struct slice), void *context);
uint64_t scene_delta_text_with_str_u64(const struct scene_delta_text *self, uint64_t (*read)(void *context, struct slice), void *context);
size_t scene_delta_text_with_str_size(const struct scene_delta_text *self, size_t (*read)(void *context, struct slice), void *context);
struct slice_list scene_delta_text_with_str_slice_list(const struct scene_delta_text *self, struct slice_list (*read)(void *context, struct slice), void *context);
struct owned_text_run_list scene_delta_text_with_str_owned_text_run_list(const struct scene_delta_text *self, struct owned_text_run_list (*read)(void *context, struct slice), void *context);
struct bool_option scene_delta_text_with_str_bool_option(const struct scene_delta_text *self, struct bool_option (*read)(void *context, struct slice), void *context);
struct f64_option scene_delta_text_with_str_f64_option(const struct scene_delta_text *self, struct f64_option (*read)(void *context, struct slice), void *context);
struct i64_option scene_delta_text_with_str_i64_option(const struct scene_delta_text *self, struct i64_option (*read)(void *context, struct slice), void *context);
struct u32_option scene_delta_text_with_str_u32_option(const struct scene_delta_text *self, struct u32_option (*read)(void *context, struct slice), void *context);
struct u64_option scene_delta_text_with_str_u64_option(const struct scene_delta_text *self, struct u64_option (*read)(void *context, struct slice), void *context);
struct size_option scene_delta_text_with_str_size_option(const struct scene_delta_text *self, struct size_option (*read)(void *context, struct slice), void *context);
struct slice_option scene_delta_text_with_str_slice_option(const struct scene_delta_text *self, struct slice_option (*read)(void *context, struct slice), void *context);
struct u8_list_option scene_delta_text_with_str_u8_list_option(const struct scene_delta_text *self, struct u8_list_option (*read)(void *context, struct slice), void *context);
struct u32_option_option scene_delta_text_with_str_u32_option_option(const struct scene_delta_text *self, struct u32_option_option (*read)(void *context, struct slice), void *context);
struct stack_presentation_option scene_delta_text_with_str_stack_presentation_option(const struct scene_delta_text *self, struct stack_presentation_option (*read)(void *context, struct slice), void *context);
struct inset_value_option scene_delta_text_with_str_inset_value_option(const struct scene_delta_text *self, struct inset_value_option (*read)(void *context, struct slice), void *context);
bool scene_delta_text_with_str_bool_core_fault_result(const struct scene_delta_text *self, bool (*read)(void *context, struct slice, bool *out, struct core_fault *error), void *context, bool *out, struct core_fault *error);
bool scene_delta_text_with_str_u32_slice_result(const struct scene_delta_text *self, bool (*read)(void *context, struct slice, uint32_t *out, struct slice *error), void *context, uint32_t *out, struct slice *error);
bool scene_delta_text_with_str_u32_core_fault_result(const struct scene_delta_text *self, bool (*read)(void *context, struct slice, uint32_t *out, struct core_fault *error), void *context, uint32_t *out, struct core_fault *error);
bool scene_delta_text_with_str_u64_unit_result(const struct scene_delta_text *self, bool (*read)(void *context, struct slice, uint64_t *out), void *context, uint64_t *out);
bool scene_delta_text_with_str_slice_core_fault_result(const struct scene_delta_text *self, bool (*read)(void *context, struct slice, struct slice *out, struct core_fault *error), void *context, struct slice *out, struct core_fault *error);
bool scene_delta_text_with_str_unit_core_fault_result(const struct scene_delta_text *self, bool (*read)(void *context, struct slice, struct core_fault *error), void *context, struct core_fault *error);
struct plan_value scene_delta_text_with_str_plan_value(const struct scene_delta_text *self, struct plan_value (*read)(void *context, struct slice), void *context);
struct decorations_resolved scene_delta_text_with_str_decorations_resolved(const struct scene_delta_text *self, struct decorations_resolved (*read)(void *context, struct slice), void *context);
void scene_delta_text_with_str_unit(const struct scene_delta_text *self, void (*read)(void *context, struct slice), void *context);
bool scene_delta_text_starts_with(const struct scene_delta_text *self, struct slice prefix);
size_t scene_delta_text_len(const struct scene_delta_text *self);
bool scene_delta_owned_text(struct slice s, struct slice *out, struct core_fault *error);
bool scene_delta_text_equal(const struct scene_delta_text *self, const struct scene_delta_text *other);
bool scene_delta_text_equal_slice(const struct scene_delta_text *self, struct slice other);
void scene_delta_text_debug(struct builder *b, const struct scene_delta_text *self);
#if EXACT_MOVED_ROWS
// The change of a row that differs from `was` only in the pair at `field`, and that no navigation
// reads.
struct scene_delta_moved_option text_node_moved(const struct text_node *self, const struct text_node *was, uint16_t field);
#endif
enum : size_t { SCENE_DELTA_WIDTH = 16 };
enum : uint32_t { ROOT_SHIFT = 12 };
struct scene_delta_tree_edit_record scene_delta_tree_edit_record_default(void);
struct scene_delta_tree_text_node scene_delta_tree_text_node_default(void);
struct scene_delta_tree_pending_splices scene_delta_tree_pending_splices_default(void);
bool scene_delta_tree_edit_record_give_back(const struct scene_delta_tree_edit_record *self);
bool scene_delta_tree_text_node_give_back(const struct scene_delta_tree_text_node *self);
bool scene_delta_tree_pending_splices_give_back(const struct scene_delta_tree_pending_splices *self);
struct scene_delta_tree_edit_record scene_delta_tree_edit_record_empty_like(const struct scene_delta_tree_edit_record *self);
struct scene_delta_tree_pending_splices scene_delta_tree_pending_splices_empty_like(const struct scene_delta_tree_pending_splices *self);
const struct edit_record *scene_delta_tree_edit_record_read_row(const struct scene_delta_tree_edit_record *self, struct edit_record *value);
const struct text_node *scene_delta_tree_text_node_read_row(const struct scene_delta_tree_text_node *self, struct text_node *value);
const struct pending_splices *scene_delta_tree_pending_splices_read_row(const struct scene_delta_tree_pending_splices *self, struct pending_splices *value);
uint32_t scene_delta_tree_edit_record_shift(const struct scene_delta_tree_edit_record *self);
uint32_t scene_delta_tree_text_node_shift(const struct scene_delta_tree_text_node *self);
uint32_t scene_delta_tree_pending_splices_shift(const struct scene_delta_tree_pending_splices *self);
uint32_t scene_delta_tree_edit_record_len(const struct scene_delta_tree_edit_record *self);
uint32_t scene_delta_tree_text_node_len(const struct scene_delta_tree_text_node *self);
uint32_t scene_delta_tree_pending_splices_len(const struct scene_delta_tree_pending_splices *self);
struct text_node_option scene_delta_tree_text_node_get(const struct scene_delta_tree_text_node *self, uint32_t slot);
struct pending_splices_option scene_delta_tree_pending_splices_get(const struct scene_delta_tree_pending_splices *self, uint32_t slot);
struct bool_option scene_delta_tree_edit_record_at_bool(const struct scene_delta_tree_edit_record *self, uint32_t slot, bool (*read)(void *context, struct edit_record *), void *context);
struct edit_record *scene_delta_tree_edit_record_at_edit_record_shared(const struct scene_delta_tree_edit_record *self, uint32_t slot, struct edit_record *(*read)(void *context, struct edit_record *), void *context);
struct u32_option scene_delta_tree_text_node_at_u32(const struct scene_delta_tree_text_node *self, uint32_t slot, uint32_t (*read)(void *context, struct text_node *), void *context);
struct f32_x4_option_option scene_delta_tree_text_node_at_f32_x4_option(const struct scene_delta_tree_text_node *self, uint32_t slot, struct f32_x4_option (*read)(void *context, struct text_node *), void *context);
struct bool_option_option scene_delta_tree_text_node_at_bool_option(const struct scene_delta_tree_text_node *self, uint32_t slot, struct bool_option (*read)(void *context, struct text_node *), void *context);
struct u32_option_option scene_delta_tree_text_node_at_u32_option(const struct scene_delta_tree_text_node *self, uint32_t slot, struct u32_option (*read)(void *context, struct text_node *), void *context);
struct slot_id_option_option_option scene_delta_tree_text_node_at_slot_id_option_option(const struct scene_delta_tree_text_node *self, uint32_t slot, struct slot_id_option_option (*read)(void *context, struct text_node *), void *context);
struct slot_id_option_option scene_delta_tree_text_node_at_slot_id_option(const struct scene_delta_tree_text_node *self, uint32_t slot, struct slot_id_option (*read)(void *context, struct text_node *), void *context);
struct bool_option scene_delta_tree_text_node_at_bool(const struct scene_delta_tree_text_node *self, uint32_t slot, bool (*read)(void *context, struct text_node *), void *context);
struct text_node_option scene_delta_tree_text_node_at_text_node(const struct scene_delta_tree_text_node *self, uint32_t slot, struct text_node (*read)(void *context, struct text_node *), void *context);
struct text_node *scene_delta_tree_text_node_at_text_node_shared(const struct scene_delta_tree_text_node *self, uint32_t slot, struct text_node *(*read)(void *context, struct text_node *), void *context);
struct slot_id_option scene_delta_tree_text_node_at_slot_id(const struct scene_delta_tree_text_node *self, uint32_t slot, struct slot_id (*read)(void *context, struct text_node *), void *context);
bool scene_delta_tree_text_node_at_unit(const struct scene_delta_tree_text_node *self, uint32_t slot, void (*read)(void *context, struct text_node *), void *context);
struct pending_splices_option scene_delta_tree_pending_splices_at_pending_splices(const struct scene_delta_tree_pending_splices *self, uint32_t slot, struct pending_splices (*read)(void *context, struct pending_splices *), void *context);
bool scene_delta_tree_edit_record_for_each_while(const struct scene_delta_tree_edit_record *self, bool (*f)(void *context, const struct edit_record *), void *context);
struct encode_tree_cursor_edit_record scene_delta_tree_edit_record_iter(const struct scene_delta_tree_edit_record *self);
struct encode_tree_cursor_pending_splices scene_delta_tree_pending_splices_iter(const struct scene_delta_tree_pending_splices *self);
bool scene_delta_tree_edit_record_set(struct scene_delta_tree_edit_record *self, uint32_t slot, struct edit_record_option value, struct core_fault *error);
bool scene_delta_tree_pending_splices_set(struct scene_delta_tree_pending_splices *self, uint32_t slot, struct pending_splices_option value, struct core_fault *error);
bool scene_delta_tree_edit_record_set_handle(struct scene_delta_tree_edit_record *self, uint32_t slot, struct edit_record *value, struct core_fault *error);
bool scene_delta_tree_text_node_set_handle(struct scene_delta_tree_text_node *self, uint32_t slot, struct text_node *value, struct core_fault *error);
bool scene_delta_tree_pending_splices_set_handle(struct scene_delta_tree_pending_splices *self, uint32_t slot, struct pending_splices *value, struct core_fault *error);
// Whether `slot` holds a row under `link`.
bool scene_delta_tree_edit_record_holds(const struct scene_delta_tree_edit_record *self, const struct scene_delta_link_edit_record *link, uint32_t shift, uint32_t slot);
// Whether `slot` holds a row under `link`.
bool scene_delta_tree_text_node_holds(const struct scene_delta_tree_text_node *self, const struct scene_delta_link_text_node *link, uint32_t shift, uint32_t slot);
// Whether `slot` holds a row under `link`.
bool scene_delta_tree_pending_splices_holds(const struct scene_delta_tree_pending_splices *self, const struct scene_delta_link_pending_splices *link, uint32_t shift, uint32_t slot);
// Set `slot` under `link`. The page written is this tree's own: one it alone holds, under pages
// it alone holds, is written where it is; one another tree shares is copied first, and so is each
// page below it, which that tree reaches too; a place with no page takes an empty one. A removal
// is decided before a page is asked for: under no page it removes nothing, and the only row under
// `link` takes its pages with it, so emptying a tree allocates nothing. A refusal leaves what
// `link` holds as it was.
bool scene_delta_tree_edit_record_write(const struct scene_delta_tree_edit_record *self, struct scene_delta_link_edit_record_option *link, uint32_t shift, uint32_t slot, struct edit_record *value, struct core_fault *error);
// Set `slot` under `link`. The page written is this tree's own: one it alone holds, under pages
// it alone holds, is written where it is; one another tree shares is copied first, and so is each
// page below it, which that tree reaches too; a place with no page takes an empty one. A removal
// is decided before a page is asked for: under no page it removes nothing, and the only row under
// `link` takes its pages with it, so emptying a tree allocates nothing. A refusal leaves what
// `link` holds as it was.
bool scene_delta_tree_text_node_write(const struct scene_delta_tree_text_node *self, struct scene_delta_link_text_node_option *link, uint32_t shift, uint32_t slot, struct text_node *value, struct core_fault *error);
// Set `slot` under `link`. The page written is this tree's own: one it alone holds, under pages
// it alone holds, is written where it is; one another tree shares is copied first, and so is each
// page below it, which that tree reaches too; a place with no page takes an empty one. A removal
// is decided before a page is asked for: under no page it removes nothing, and the only row under
// `link` takes its pages with it, so emptying a tree allocates nothing. A refusal leaves what
// `link` holds as it was.
bool scene_delta_tree_pending_splices_write(const struct scene_delta_tree_pending_splices *self, struct scene_delta_link_pending_splices_option *link, uint32_t shift, uint32_t slot, struct pending_splices *value, struct core_fault *error);
struct text_node_option scene_delta_tree_text_node_select(const struct scene_delta_tree_text_node *self, uint32_t index);
struct child_order reader_projection_child_order(const struct reader_projection *self, struct slot_id parent);
bool reader_projection_is_member(const struct reader_projection *self, enum directed_members set, uint32_t slot);
// Visit the nodes that `Properties::navigates` accepts.
void reader_projection_for_each_pane(const struct reader_projection *self, void (*f)(void *context, const struct text_node *), void *context);
// Visit the nodes with an `id`.
void reader_projection_for_each_named(const struct reader_projection *self, void (*f)(void *context, const struct text_node *), void *context);
struct bool_option reader_projection_prior_row_bool(const struct reader_projection *self, struct slot_id id, bool (*read)(void *context, const struct text_node *), void *context);
bool reader_projection_prior_row_unit(const struct reader_projection *self, struct slot_id id, void (*read)(void *context, const struct text_node *), void *context);
bool reader_projection_set_directed(struct reader_projection *self, struct slot_id id, bool directed, struct core_fault *error);
bool reader_projection_set_member(struct reader_projection *self, enum directed_members set, uint32_t slot, bool present, struct core_fault *error);
uint64_t reader_projection_epoch(const struct reader_projection *self);
uint32_t reader_projection_len(const struct reader_projection *self);
struct text_node_option reader_projection_get(const struct reader_projection *self, struct slot_id id);
// The border paint and scroll bounds a node's record carries, where it has either.
struct extended_option reader_projection_extended(const struct reader_projection *self, struct slot_id id);
void reader_projection_set_extended(struct reader_projection *self, struct slot_id id, struct extended_option value);
// Read visible text and field values in display order. Secure fields supply their replacement
// string so their contents never leave the reader. Field controls are leaves of the walk so
// internal children (such as a `select`'s `option` rows) do not leak into text queries.
bool reader_projection_shown_texts(const struct reader_projection *self, struct slot_id_option root, struct text_query_option (*role)(void *context, struct slot_id), void *context, struct slice_list *out, struct core_fault *error);
struct slot_id_option reader_projection_ancestor(const struct reader_projection *self, struct slot_id id, bool (*accepts)(void *context, struct slot_id), void *context);
// Read each mounted node once, in displayed preorder.
struct text_node_slot_id_list_pair_core_fault_result_list reader_projection_preorder(const struct reader_projection *self, struct slot_id_list roots);
struct host_row_core_fault_result_list reader_projection_map_preorder_host_row(const struct reader_projection *self, struct slot_id_list roots, bool (*visit)(void *context, struct text_node, struct slot_id_list *, struct host_row *out, struct core_fault *error), void *context);
struct text_node_slot_id_list_pair_core_fault_result_list reader_projection_map_preorder_text_node_slot_id_list_pair(const struct reader_projection *self, struct slot_id_list roots, bool (*visit)(void *context, struct text_node, struct slot_id_list *, struct text_node_slot_id_list_pair *out, struct core_fault *error), void *context);
struct slot_id_option reader_projection_current(const struct reader_projection *self, uint32_t slot);
// The host node number assigned to `id` at mount time.
struct u32_option reader_projection_number(const struct reader_projection *self, struct slot_id id);
// Resolve a host node number to its live mounted slot, before or after publication.
struct slot_id_option reader_projection_resolve(const struct reader_projection *self, uint32_t number);
// Borrow the live row for a host number. While reading, keep snapshots alive and do not write to
// the session that owns the borrowed pages.
struct slot_id_option_option reader_projection_with_resolved_slot_id_option(const struct reader_projection *self, uint32_t number, struct slot_id_option (*read)(void *context, const struct text_node *), void *context);
// Borrow the live row for a host number. While reading, keep snapshots alive and do not write to
// the session that owns the borrowed pages.
struct slot_id_option reader_projection_with_resolved_slot_id(const struct reader_projection *self, uint32_t number, struct slot_id (*read)(void *context, const struct text_node *), void *context);
struct text_node_option reader_projection_node_at(const struct reader_projection *self, uint32_t index);
bool reader_projection_set(struct reader_projection *self, uint32_t slot, struct text_node_option node, struct text_node **out, struct core_fault *error);
struct slot_id stored_edit_id(const struct stored_edit *self);
size_t stored_edit_encoded_len(const struct stored_edit *self);
extern const uint8_t EDIT_RECORD_ORIGINAL;
size_t edit_record_bytes(const struct edit_record *self);
void scene_delta_pending_freeze_slots(const struct scene_delta_pending *self, struct slot_allocator *arena);
bool scene_delta_pending_any(const struct scene_delta_pending *self);
bool scene_delta_pending_has_rows(const struct scene_delta_pending *self);
struct scene_delta_pending scene_delta_pending_empty_like(const struct scene_delta_pending *self);
bool scene_delta_pending_splice(struct scene_delta_pending *self, const struct splice_batch *batch, struct reader_projection *reader, uint64_t epoch, struct core_fault *error);
bool scene_delta_pending_splice_batches(struct scene_delta_pending *self, struct scene_base base, struct slot_id parent, struct splice_edit_list_list batches, struct reader_projection *reader, uint64_t epoch, struct core_fault *error);
bool scene_delta_pending_compose(struct scene_delta_pending *self, const struct reader_projection *base, struct slot_id id, struct text_node *new, struct extended_option extended, bool directed, struct core_fault *error);
// Whether this build tells a row that only moved from one that changed otherwise.
#define MOVES EXACT_MOVED_ROWS
struct scene_base scene_delta_scene_splice_base(const struct scene_delta_scene *self);
bool scene_delta_scene_visible(const struct scene_delta_scene *self, struct slot_id id);
bool scene_delta_scene_ack(struct scene_delta_scene *self, uint64_t epoch, struct core_fault *error);
// Release idle pool pages and scratch storage after publication. Only products that can mount
// rows after boot link this call.
void core_session_release_records(struct core_session *self);
// Read one frame from the committed scene without retaining the row or its fields.
struct f32_x4_option core_session_reader_frame(const struct core_session *self, struct slot_id id);
// Compare frames across all edits since the last publication. A new wrapper can have a
// measurement retained under its application key.
bool core_session_pending_height_change(const struct core_session *self, struct slot_id id, struct f64_option (*retained)(void *context), void *context);
// Whether the edits since the last publication change a node's properties. Its text and its
// layout, `display` included, are not among them.
bool core_session_pending_property_change(const struct core_session *self, struct slot_id id);
// Whether the next delta can be taken without waiting for a receipt.
bool core_session_has_revision(const struct core_session *self);
// A live timer can join either the next delta or a publication awaiting its receipt.
bool core_session_awaiting_presentation(const struct core_session *self);
// Number of edited rows, including removals, without opening the delta.
uint32_t core_session_pending_edit_count(const struct core_session *self);
// Edits to existing rows, excluding creations and removals.
uint32_t core_session_pending_update_count(const struct core_session *self);
// Row edits in slot order, including removals. Sibling reordering alone changes no row. Readers
// that only need identities can skip the row copies.
struct slot_id_list core_session_pending_edit_ids(const struct core_session *self);
// The pending delta's records, each read once: the nodes it updates, creates and removes, and the
// parents whose child order it changes, each alive in the head. `None` when a node joins or
// leaves the root list, or loses its parent and stays, which only a walk of the head can publish.
struct pending_change_option core_session_pending_change(const struct core_session *self);
// As `Self::pending_change`, with each row that changed only its pair at `field` in `moved`
// instead of `updated`.
struct pending_change_option core_session_pending_change_moving(const struct core_session *self, struct u16_option field);
// Visit every directed pending edit and changed parent without cloning rows. A root change or
// promotion returns `None`. The first `false` stops the visit. A callback can drop earlier
// revisions. Rows that lose their last owner are reclaimed when the outermost visit ends.
struct bool_option core_session_visit_pending(const struct core_session *self, bool (*visit)(void *context, struct pending_item), void *context);
// Abandon an external publisher's frozen epoch and reserve the current head for a whole
// publication. The acknowledged epoch and slot quarantine still apply. Use this only when the
// host will receive the whole head, bypassing the delta.
bool core_session_republish_whole(struct core_session *self, uint64_t refused, uint64_t *out, struct core_fault *error);
// Freeze the reader for an external scene, including a visit-only publication.
bool core_session_freeze_reader(struct core_session *self, struct u64_option previous, uint64_t *out, struct core_fault *error);
// ---- engine/core/src/scene_delta/directed.rs ---------------------------------------------------

enum : size_t { WORDS = 64 };
struct directed_page directed_page_default(void);
struct size_size_pair directed_place(uint32_t slot);
void node_sets_give_back(const struct node_sets *self);
struct bool_option_option node_sets_read_bool_option(const struct node_sets *self, enum directed_members set, struct bool_option (*read)(void *context, const struct dir *), void *context);
bool node_sets_read_unit(const struct node_sets *self, enum directed_members set, void (*read)(void *context, const struct dir *), void *context);
bool node_sets_contains(const struct node_sets *self, enum directed_members set, uint32_t slot);
// The caller checked that membership changes.
bool node_sets_set(struct node_sets *self, enum directed_members set, uint32_t slot, bool present, struct core_fault *error);
// Change one slot of a directory, in place if it is private. A refusal leaves it as it was.
bool node_sets_change(const struct node_sets *self, struct dir **dir, uint32_t slot, bool present, struct core_fault *error);
// Visit each slot of one set in order.
void node_sets_for_each(const struct node_sets *self, enum directed_members set, void (*visit)(void *context, uint32_t), void *context);
// ---- engine/core/src/scene_delta/encode.rs -----------------------------------------------------

enum : size_t { ENCODE_LEVELS = 4 };
struct encode_tree_cursor_edit_record encode_tree_cursor_edit_record_new(const struct scene_delta_tree_edit_record *tree);
struct encode_tree_cursor_pending_splices encode_tree_cursor_pending_splices_new(const struct scene_delta_tree_pending_splices *tree);
struct slot_id_option encode_tree_cursor_edit_record_next_mapped_slot_id(struct encode_tree_cursor_edit_record *self, struct slot_id (*map)(void *context, const struct edit_record *), void *context);
struct stored_edit_bool_bool_text_node_shared_tuple_option encode_tree_cursor_edit_record_next_mapped_stored_edit_bool_bool_text_node_shared_tuple(struct encode_tree_cursor_edit_record *self, struct stored_edit_bool_bool_text_node_shared_tuple (*map)(void *context, const struct edit_record *), void *context);
struct slot_id_option encode_tree_cursor_pending_splices_next_mapped_slot_id(struct encode_tree_cursor_pending_splices *self, struct slot_id (*map)(void *context, const struct pending_splices *), void *context);
// ---- engine/core/src/scene_delta/positions.rs --------------------------------------------------

#if EXACT_POSITIONS
// Only a contiguous run of initial slots can use this representation.
void core_turn_stage_positions(struct core_turn *self, const struct positions *base, struct f32_x2_list values);
void core_turn_retire_positions(struct core_turn *self);
bool core_session_prepare_positions(struct core_session *self, struct reader_projection *reader, struct scene_delta_pending *pending);
struct f32_x2_option core_session_position(const struct core_session *self, struct slot_id id);
// A walk found the head equal to the published scene. Without this, a column retired at its
// published offsets would ask for another walk at every take.
void core_session_settle_positions(struct core_session *self);
// A missing second column requires an ordinary walk of the head.
struct positions_ref_positions_ref_pair_option core_session_pending_positions(const struct core_session *self);
#endif
// ---- engine/core/src/scene_delta_columns.rs ----------------------------------------------------

struct u16_columns_value_pair_list core_columns_rows_rows(const struct core_columns_rows *self);
const struct columns_value *core_columns_rows_get(const struct core_columns_rows *self, uint16_t column);
bool core_columns_rows_same(const struct core_columns_rows *self, struct set *other);
size_t core_columns_rows_bytes(const struct core_columns_rows *self);
void core_columns_rows_encode(const struct core_columns_rows *self, struct u8_list *bytes);
void columns_carried_debug(struct builder *b, const struct columns_carried *self);
uint8_t columns_carried_bit(const struct columns_carried *self);
size_t columns_carried_bytes(const struct columns_carried *self);
void columns_carried_encode(const struct columns_carried *self, struct u8_list *bytes);
bool columns_carried_same(const struct columns_carried *self, struct styles_part *other);
uint64_t columns_carried_digest(const struct columns_carried *self);
struct set *columns_held(const struct core_styles_retained *record);
bool columns_staged_apply(const struct columns_staged *self, struct core_styles_retained *record, struct core_fault *error);
struct slice_option columns_staged_refused(const struct columns_staged *self);
struct u16_columns_value_ref_pair_option columns_staged_column(const struct columns_staged *self);
// The link, with the formatter of a number bound to a string property.
struct columns_link columns_link(void (*number)(double, struct builder *));
bool columns_value(const struct columns_link *link, enum columns_kind kind, struct operand operand, bool (*intern)(void *context, struct slice, struct scene_delta_text *out, struct core_fault *error), void *context, struct columns_value *out, struct core_fault *error);
bool columns_write(struct set **held, uint16_t column, const struct columns_value *value, struct core_fault *error);
// ---- engine/core/src/scene_delta_host.rs -------------------------------------------------------

void host_publication_changed(struct host_publication *self, bool route);
#if EXACT_TIER2_TEXT
void host_publication_force_whole_projection(struct host_publication *self);
#endif
// Scroll offsets live outside the reader. Keep geometry preparation scheduled, but leave input on
// the published rows until a window changes a row or an order, or any other writer dirties the
// host.
void host_publication_scrolled(struct host_publication *self, const struct core_session *core);
bool host_publication_offset_only(const struct host_publication *self, const struct core_session *core);
bool host_publication_dirty(const struct host_publication *self);
// A route change waits for this publication.
bool host_publication_routed(const struct host_publication *self);
bool host_publication_recovering(const struct host_publication *self);
// The last publication the host confirmed, even while the next is in flight.
uint64_t host_publication_acknowledged_revision(const struct host_publication *self);
bool host_publication_in_flight(const struct host_publication *self);
// Preparation may inspect the scene before geometry readers have settled. Only the publication
// step can discard a change with no visible delta.
bool host_publication_has_scene(const struct host_publication *self, const struct core_session *core);
bool host_publication_ready(struct host_publication *self, const struct core_session *core);
bool host_publication_taken(struct host_publication *self, struct core_session *core, struct u64_option revision, struct core_fault *error);
bool host_publication_settle(struct host_publication *self, struct core_session *core, uint64_t revision, bool present, struct core_fault *error);
// ---- engine/core/src/scene_delta_properties.rs -------------------------------------------------

// Copy the two unchanged runs into their final positions. A removal reserves the smaller size so
// boxing the result needs no reallocation.
bool properties_edited_styles_part_mut(struct styles_part_mut_list rows, struct size_size_result at, struct styles_part *value, struct styles_part_mut_list *out, struct core_fault *error);
// Copy the two unchanged runs into their final positions. A removal reserves the smaller size so
// boxing the result needs no reallocation.
bool properties_edited_u16_u32_x2_pair(struct u16_u32_x2_pair_list rows, struct size_size_result at, struct u16_u32_x2_pair_option value, struct u16_u32_x2_pair_list *out, struct core_fault *error);
// Copy the two unchanged runs into their final positions. A removal reserves the smaller size so
// boxing the result needs no reallocation.
bool properties_edited_u16_u32_pair(struct u16_u32_pair_list rows, struct size_size_result at, struct u16_u32_pair_option value, struct u16_u32_pair_list *out, struct core_fault *error);
// Copy the two unchanged runs into their final positions. A removal reserves the smaller size so
// boxing the result needs no reallocation.
bool properties_edited_u16_columns_value_pair(struct u16_columns_value_pair_list rows, struct size_size_result at, struct u16_columns_value_pair_option value, struct u16_columns_value_pair_list *out, struct core_fault *error);
// Copy the two unchanged runs into their final positions. A removal reserves the smaller size so
// boxing the result needs no reallocation.
bool properties_edited_string_property_scene_delta_text_pair(struct string_property_scene_delta_text_pair_list rows, struct size_size_result at, struct string_property_scene_delta_text_pair_option value, struct string_property_scene_delta_text_pair_list *out, struct core_fault *error);
struct string_property_scene_delta_text_pair_list strings_as_slice(const struct strings *self);
bool strings_set(struct strings *self, enum string_property key, struct scene_delta_text_option text, struct core_fault *error);
bool properties_fields_is_empty(const struct properties_fields *self);
const struct scene_delta_text *properties_fields_string(const struct properties_fields *self, enum string_property field);
uint64_t properties_fields_digest(const struct properties_fields *self);
size_t properties_fields_bytes(const struct properties_fields *self);
struct u32_option properties_properties_role(const struct properties_properties *self);
struct u32_option properties_properties_heading_level(const struct properties_properties *self);
bool properties_properties_navigation_mode(struct slice text, uint32_t *out, struct core_fault *error);
bool properties_properties_owned(const struct properties_properties *self, enum string_property field, struct slice_option *out, struct core_fault *error);
struct scene_delta_text_option properties_properties_string(const struct properties_properties *self, enum string_property field);
struct bool_option properties_properties_with_string_bool(const struct properties_properties *self, enum string_property field, bool (*read)(void *context, struct slice), void *context);
struct u64_option_option properties_properties_with_string_u64_option(const struct properties_properties *self, enum string_property field, struct u64_option (*read)(void *context, struct slice), void *context);
struct u64_unit_result_option properties_properties_with_string_u64_unit_result(const struct properties_properties *self, enum string_property field, bool (*read)(void *context, struct slice, uint64_t *out), void *context);
struct slice_core_fault_result_option properties_properties_with_string_slice_core_fault_result(const struct properties_properties *self, enum string_property field, bool (*read)(void *context, struct slice, struct slice *out, struct core_fault *error), void *context);
bool properties_properties_has_string(const struct properties_properties *self, enum string_property field);
// Whether the node can be a page, an outlet or a split placeholder. The column that names a
// placeholder is the caller's to know, so any column with that text counts.
bool properties_properties_navigates(const struct properties_properties *self);
bool properties_properties_string_eq(const struct properties_properties *self, enum string_property field, struct slice expected);
// Optional wire sections are reached through the pooled field record. An ordinary property reader
// always takes the same path to its field.
struct u32_option properties_properties_style_choice(const struct properties_properties *self, uint16_t field);
struct u32_x2_option properties_properties_style_choice_pair(const struct properties_properties *self, uint16_t field);
#if EXACT_MOVED_ROWS
struct u32_x2_x2_option properties_properties_moved(const struct properties_properties *self, const struct properties_properties *was, uint16_t field);
#endif
struct set *properties_properties_carried(const struct properties_properties *self);
struct bool_option properties_properties_flag(const struct properties_properties *self, uint16_t column);
size_t properties_properties_bytes(const struct properties_properties *self);
bool properties_properties_equal(const struct properties_properties *self, const struct properties_properties *other);
struct recent_styles_part_mut recent_styles_part_mut_default(void);
struct recent_properties_properties recent_properties_properties_default(void);
struct u64_styles_part_mut_pair_option_x2 *recent_styles_part_mut_bucket(struct recent_styles_part_mut *self, uint64_t hash);
struct u64_properties_properties_pair_option_x2 *recent_properties_properties_bucket(struct recent_properties_properties *self, uint64_t hash);
struct styles_part *recent_styles_part_mut_get(struct recent_styles_part_mut *self, uint64_t hash, bool (*same)(void *context, struct styles_part *), void *context);
struct properties_properties_option recent_properties_properties_get(struct recent_properties_properties *self, uint64_t hash, bool (*same)(void *context, const struct properties_properties *), void *context);
void recent_styles_part_mut_put(struct recent_styles_part_mut *self, uint64_t hash, struct styles_part *value);
void recent_properties_properties_put(struct recent_properties_properties *self, uint64_t hash, struct properties_properties value);
void recent_properties_dedup(struct recent_properties *self, struct properties_properties *props);
bool property_storage_update_run_in_place(struct property_storage *self, struct properties_properties *current, struct property_write_ref_list writes, struct recent_properties *recent, struct core_fault *error);
// A controlled editor projects its value and placeholder into layout only after its literal
// sizing mode is known, in both static and keyed mounts.
void properties_field_push_binding_properties_field_u32_pair(struct properties_field self, struct properties_field_u32_pair_list *fields, struct properties_field_u32_pair binding);
struct properties_field_option properties_field_border(uint16_t ordinal, struct style_prop_id p, bool written);
// Adjacent style bindings of a row settle its cascade once.
bool properties_field_styles(struct properties_field self);
// A refused text or lookup-name binding clears the value. Any other binding refusal must abort
// the transaction.
bool properties_field_unsets_on_refusal(struct properties_field self);
bool properties_field_set_string(struct properties_field self, struct core_turn *turn, struct slot_id id, struct slice text, struct slice_u32_pair_list roles, struct core_fault *error);
bool properties_field_publish(struct properties_field self, struct core_turn *turn, struct scene_names_names *names, struct slot_id id, struct operand_option value, struct slice_u32_pair_list roles, struct core_fault *error);
bool properties_field_publish_selected(struct properties_field self, struct core_turn *turn, struct scene_names_names *names, struct slot_id id, struct operand_option value, struct slice_u32_pair_list roles, struct core_fault *error);
bool text_node_display_fields(const struct text_node *self, bool text, bool input, struct display_fields *out, struct core_fault *error);
struct f32_x4 text_node_frame(const struct text_node *self);
struct u32_option display_fields_authored_role(const struct display_fields *self, uint32_t default_, bool decorative, uint32_t none);
bool text_node_image(const struct text_node *self, struct slice (*resolve)(struct slice), struct image_fields_option *out, struct core_fault *error);
struct properties_typography_option text_node_typography(const struct text_node *self, bool heading);
struct bool_bool_pair_option text_node_paint_position_for(const struct text_node *self, bool host_policy, bool authored_tag);
// Collect mounted and in-turn staged split-pane sites (`NavigationKey` panes,
// `navigationSplit="placeholder"` boxes, and `NavigationBack` outlets) before `flush_layout()` so
// per-column width constraints apply in one layout turn (`LLP 1212.003` D1, `P1`).
struct split_sites core_turn_split_sites(const struct core_turn *self, uint16_t split_prop, uint16_t presentation);
// Whether this turn removes a mounted element with this ID.
bool core_turn_unmounts(const struct core_turn *self, struct slice id);
// Resolve the first matching ID in document order before checking its role.
bool core_turn_has_dialog_target(const struct core_turn *self, struct slice target_id, uint16_t popover_prop, enum dialog_target kind);
bool dialog_target_accepts(enum dialog_target self, bool dialog, bool alert, bool popover);
// ---- engine/core/src/scene_delta_styles.rs -----------------------------------------------------

enum : uint64_t { FNV_OFFSET = 14695981039346656037ull };
uint64_t styles_mix_u64(uint64_t hash, uint64_t value);
uint64_t styles_mix_bytes(uint64_t hash, struct u8_list bytes);
struct core_styles_retained core_styles_retained_default(void);
const struct properties_fields *core_styles_retained_own(const struct core_styles_retained *self);
struct properties_fields *core_styles_retained_own_mut(struct core_styles_retained *self);
bool core_styles_retained_is_empty(const struct core_styles_retained *self);
void core_styles_retained_compact(struct core_styles_retained *self);
uint64_t core_styles_retained_digest(const struct core_styles_retained *self);
struct styles_part_mut_list core_styles_retained_parts(const struct core_styles_retained *self);
struct styles_part_mut_list *core_styles_retained_parts_mut(struct core_styles_retained *self);
const struct columns_carried *core_styles_retained_part_columns_carried(const struct core_styles_retained *self);
const struct map_part_u32_x2 *core_styles_retained_part_map_part_u32_x2_3(const struct core_styles_retained *self);
const struct map_part_u32 *core_styles_retained_part_map_part_u32_1(const struct core_styles_retained *self);
bool core_styles_retained_replace(struct core_styles_retained *self, uint8_t bit, struct styles_part *value, struct core_fault *error);
#if EXACT_MOVED_ROWS
// The pair of `field` before and after a change to nothing else.
struct u32_x2_x2_option core_styles_retained_moved(const struct core_styles_retained *self, const struct core_styles_retained *was, uint16_t field);
#endif
struct u32_x2_option core_styles_retained_entry_u32_x2_3(const struct core_styles_retained *self, uint16_t field);
struct u32_option core_styles_retained_entry_u32_1(const struct core_styles_retained *self, uint16_t field);
bool core_styles_retained_set_entry_u32_x2_3(struct core_styles_retained *self, uint16_t field, struct u32_x2_option value, struct core_fault *error);
bool core_styles_retained_set_entry_u32_1(struct core_styles_retained *self, uint16_t field, struct u32_option value, struct core_fault *error);
uint64_t u32_digest(uint32_t self, uint16_t key, uint64_t hash);
void u32_encode(uint32_t self, struct u8_list *bytes);
uint8_t map_part_u32_x2_bit(const struct map_part_u32_x2 *self);
uint8_t map_part_u32_bit(const struct map_part_u32 *self);
bool map_part_u32_x2_same(const struct map_part_u32_x2 *self, struct styles_part *other);
bool map_part_u32_same(const struct map_part_u32 *self, struct styles_part *other);
uint64_t map_part_u32_x2_digest(const struct map_part_u32_x2 *self);
uint64_t map_part_u32_digest(const struct map_part_u32 *self);
size_t map_part_u32_x2_bytes(const struct map_part_u32_x2 *self);
size_t map_part_u32_bytes(const struct map_part_u32 *self);
void map_part_u32_x2_encode(const struct map_part_u32_x2 *self, struct u8_list *bytes);
void map_part_u32_encode(const struct map_part_u32 *self, struct u8_list *bytes);
// ---- engine/core/src/scene_names.rs ------------------------------------------------------------

struct slot_id_option slot_set_first(const struct slot_set *self);
void slot_set_insert(struct slot_set *self, struct slot_id id);
struct slice name_bucket_insert(struct name_bucket *self, struct slice name, struct slot_id id);
uint64_t scene_names_fingerprint(struct slice name);
// Mount a site, or record whether a mounted site shows text. A site mounted under another
// generation of the slot is refused.
bool scene_names_names_show(struct scene_names_names *self, struct slot_id id, bool text, struct core_fault *error);
// Name a mounted site, or clear its name. The whole identity must match the site.
bool scene_names_names_rename(struct scene_names_names *self, struct slot_id id, struct slice_option name, struct core_fault *error);
struct bool_slice_option_pair_option scene_names_names_role(const struct scene_names_names *self, struct slot_id id);
struct slot_id_option scene_names_names_find(const struct scene_names_names *self, struct slice name);
struct slot_id_slice_bool_triple_list scene_names_names_iter(const struct scene_names_names *self);
struct slot_id_option scene_names_names_target(const struct scene_names_names *self, const struct core_session *core, struct region_position_option region, struct slice name);
struct number_index_slot_id number_index_slot_id_default(void);
struct number_index_slot_id_u32_pair number_index_slot_id_u32_pair_default(void);
bool number_index_slot_id_equal(const struct number_index_slot_id *self, const struct number_index_slot_id *other);
bool number_index_slot_id_u32_pair_equal(const struct number_index_slot_id_u32_pair *self, const struct number_index_slot_id_u32_pair *other);
void scene_names_shrink_vec_u32_slot_id_pair_list_shared(struct u32_slot_id_pair_list_shared_list *v);
void scene_names_shrink_vec_u32_slot_id_u32_pair_pair_list_shared(struct u32_slot_id_u32_pair_pair_list_shared_list *v);
void scene_names_shrink_vec_u32_x64_shared(struct u32_x64_shared_list *v);
size_t number_index_slot_id_page(const struct number_index_slot_id *self, uint32_t key);
size_t number_index_slot_id_u32_pair_page(const struct number_index_slot_id_u32_pair *self, uint32_t key);
bool number_index_slot_id_position(struct u32_slot_id_pair_list entries, uint32_t key, size_t *out, size_t *error);
bool number_index_slot_id_u32_pair_position(struct u32_slot_id_u32_pair_pair_list entries, uint32_t key, size_t *out, size_t *error);
struct slot_id_option number_index_slot_id_get(const struct number_index_slot_id *self, uint32_t key);
struct slot_id_u32_pair_option number_index_slot_id_u32_pair_get(const struct number_index_slot_id_u32_pair *self, uint32_t key);
struct slot_id_option number_index_slot_id_insert(struct number_index_slot_id *self, uint32_t key, struct slot_id value);
struct slot_id_u32_pair_option number_index_slot_id_u32_pair_insert(struct number_index_slot_id_u32_pair *self, uint32_t key, struct slot_id_u32_pair value);
struct number_index_slot_id number_index_slot_id_from_sorted(struct u32_slot_id_pair_list items);
struct number_index_slot_id_u32_pair number_index_slot_id_u32_pair_from_sorted(struct u32_slot_id_u32_pair_pair_list items);
void number_index_slot_id_remove(struct number_index_slot_id *self, uint32_t key);
void number_index_slot_id_u32_pair_remove(struct number_index_slot_id_u32_pair *self, uint32_t key);
struct slot_id_u32_pair_option node_numbers_rebound(const struct node_numbers *self, uint32_t slot);
// The last offset accepted through the host input boundary.
double node_numbers_scroll_offset(const struct node_numbers *self, struct slot_id id);
// The document offset, and the listener's last offset, which alone includes elastic travel before
// the start or past the end.
struct f64_f64_pair node_numbers_scroll_offsets(const struct node_numbers *self, struct slot_id id);
void node_numbers_remember_offset(struct node_numbers *self, struct slot_id id, double offset);
// Geometry commits before an edge action and survives its refusal.
void node_numbers_remember_offsets(struct node_numbers *self, struct slot_id id, double offset, double reported);
bool node_numbers_existing(const struct node_numbers *self, struct slot_id id, struct u32_option *out, struct core_fault *error);
bool node_numbers_record(struct node_numbers *self, struct slot_id id, uint32_t number, uint32_t *out, struct core_fault *error);
bool node_numbers_number(struct node_numbers *self, const struct reader_projection *reader, struct slot_id id, uint32_t *out, struct core_fault *error);
// The number already issued to `id`, without issuing one.
struct u32_option node_numbers_held(const struct node_numbers *self, struct slot_id id);
// The original slot for an initial number, or the recorded slot for a reused number.
struct slot_id_option node_numbers_id(const struct node_numbers *self, uint32_t number);
// The number `Self::number` records for `id` after the numbers already `staged`, without mutating
// `self`: `Self::install` records the staged numbers once their revision is published, and a
// refused publication leaves the numbers as they were.
bool node_numbers_stage(const struct node_numbers *self, const struct reader_projection *reader, struct staged_numbers *staged, struct slot_id id, uint32_t *out, struct core_fault *error);
// Record the numbers `Self::stage` staged, in order.
bool node_numbers_install(struct node_numbers *self, struct staged_numbers staged, struct core_fault *error);
// Retire both number mappings and the scroll offset when a removal is installed.
bool node_numbers_retire(struct node_numbers *self, uint32_t number, struct slot_id *out, struct core_fault *error);
struct slot_id_option node_numbers_resolve(const struct node_numbers *self, const struct reader_projection *reader, uint32_t number);
bool host_row_update(uint32_t node, struct text_node row, struct u32_list children, struct host_row *out, struct core_fault *error);
// Resolve a host input captured for a particular mounted generation.
struct slot_id_option node_numbers_target(const struct node_numbers *self, const struct reader_projection *reader, uint32_t node, uint32_t generation);
bool node_numbers_numbers(struct node_numbers *self, const struct reader_projection *reader, struct slot_id_list ids, struct u32_list *out, struct core_fault *error);
struct host_row_core_fault_result_list node_numbers_walk(struct node_numbers *self, const struct reader_projection *reader, struct slot_id_list roots, bool navigation);
struct size_size_pair published_rows_address(uint32_t slot);
void published_rows_insert(struct published_rows *self, struct slot_id id, size_t index);
// Where the row is among the published items.
struct size_option published_rows_index(const struct published_rows *self, struct slot_id id);
// Move a published row to `index`; returns whether it was elsewhere.
bool published_rows_place(struct published_rows *self, struct slot_id id, size_t index);
// Forget a row no longer published.
void published_rows_remove(struct published_rows *self, struct slot_id id);
// Each updated row with its place.
bool published_rows_changes(const struct published_rows *self, struct text_node_list updates, struct size_text_node_pair_list *out, struct core_fault *error);
// ---- engine/core/src/sha256.rs -----------------------------------------------------------------

// SHA-256 (FIPS 180-4).
struct u8_x32 core_sha256_sha256(struct u8_list data);
// ---- engine/core/src/shared.rs -----------------------------------------------------------------

enum : size_t { SHARED_WIDTH = 16 };
enum : uint32_t { SHARED_END = 65536 };
// Leave small pools intact for the next turn.
enum : size_t { SHARED_RETAINED = 16384 };
// ---- engine/core/src/slot.rs -------------------------------------------------------------------

enum : size_t { SLOT_PAGE_SIZE = 64 };
enum : size_t { PAGE_COUNT = 1024 };
enum : uint32_t { SLOT_LIMIT = 65536 };
// A statically mounted site's first incarnation.
struct slot_id slot_id_initial(uint32_t slot);
uint64_t slot_id_bits(struct slot_id self);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_u32_layout_row_pair_list_list(struct u32_layout_row_pair_list_list value, struct u32_layout_row_pair_list_list_x1 **out, struct core_fault *error);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_u16_u16_pair_list(struct u16_u16_pair_list value, struct u16_u16_pair_list_x1 **out, struct core_fault *error);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_u16_slot_id_pair_list(struct u16_slot_id_pair_list value, struct u16_slot_id_pair_list_x1 **out, struct core_fault *error);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_layout_interior(struct layout_interior value, struct layout_interior_x1 **out, struct core_fault *error);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_b_tree(struct b_tree value, struct b_tree_x1 **out, struct core_fault *error);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_removed_pages(struct removed_pages value, struct removed_pages_x1 **out, struct core_fault *error);
// Reserve one value fallibly before boxing the exact allocation.
bool slot_try_box_slot_id_core_fault_slice_triple_keyed_row_option_pair(struct slot_id_core_fault_slice_triple_keyed_row_option_pair value, struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 **out, struct core_fault *error);
extern const struct compact_slot COMPACT_SLOT_NONE;
struct compact_slot compact_slot_some(struct slot_id id);
struct compact_slot compact_slot_from_option(struct slot_id_option id);
struct slot_id_option compact_slot_get(struct compact_slot self);
bool compact_slot_is_some(struct compact_slot self);
bool compact_slot_is_none(struct compact_slot self);
struct core_slot_pages_u32_size_pair_option core_slot_pages_u32_size_pair_option_default(void);
struct core_slot_pages_u32_layout_row_pair_option core_slot_pages_u32_layout_row_pair_option_default(void);
struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_default(void);
struct core_slot_pages_u32_u32_str_id_option_pair_pair_option core_slot_pages_u32_u32_str_id_option_pair_pair_option_default(void);
struct core_slot_pages_door_ticket core_slot_pages_door_ticket_default(void);
struct core_slot_pages_touch_stamp core_slot_pages_touch_stamp_default(void);
struct core_slot_pages_shared_entry_slice core_slot_pages_shared_entry_slice_default(void);
struct core_slot_pages_shared_entry_refusal_cause_option core_slot_pages_shared_entry_refusal_cause_option_default(void);
struct core_slot_pages_shared_entry_stored_style core_slot_pages_shared_entry_stored_style_default(void);
struct core_slot_pages_shared_entry_storage_arena core_slot_pages_shared_entry_storage_arena_default(void);
struct core_slot_pages_shared_entry_edit_record core_slot_pages_shared_entry_edit_record_default(void);
struct core_slot_pages_shared_entry_scene_delta_page_edit_record core_slot_pages_shared_entry_scene_delta_page_edit_record_default(void);
struct core_slot_pages_shared_entry_scene_delta_page_text_node core_slot_pages_shared_entry_scene_delta_page_text_node_default(void);
struct core_slot_pages_shared_entry_scene_delta_page_pending_splices core_slot_pages_shared_entry_scene_delta_page_pending_splices_default(void);
struct core_slot_pages_shared_entry_text_node core_slot_pages_shared_entry_text_node_default(void);
struct core_slot_pages_shared_entry_dir core_slot_pages_shared_entry_dir_default(void);
struct core_slot_pages_shared_entry_directed_page core_slot_pages_shared_entry_directed_page_default(void);
struct core_slot_pages_shared_entry_core_styles_retained core_slot_pages_shared_entry_core_styles_retained_default(void);
struct core_slot_pages_shared_entry_pending_splices core_slot_pages_shared_entry_pending_splices_default(void);
struct core_slot_pages_meta core_slot_pages_meta_default(void);
struct u32_size_pair_option_option core_slot_pages_u32_size_pair_option_get(const struct core_slot_pages_u32_size_pair_option *self, uint32_t slot);
struct u32_layout_row_pair_option_option core_slot_pages_u32_layout_row_pair_option_get(const struct core_slot_pages_u32_layout_row_pair_option *self, uint32_t slot);
struct u32_scene_delta_text_properties_properties_pair_pair_option_option core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_get(const struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self, uint32_t slot);
struct u32_u32_str_id_option_pair_pair_option_option core_slot_pages_u32_u32_str_id_option_pair_pair_option_get(const struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *self, uint32_t slot);
const struct door_ticket *core_slot_pages_door_ticket_get(const struct core_slot_pages_door_ticket *self, uint32_t slot);
struct touch_stamp_option core_slot_pages_touch_stamp_get(const struct core_slot_pages_touch_stamp *self, uint32_t slot);
struct shared_entry_slice *core_slot_pages_shared_entry_slice_get(const struct core_slot_pages_shared_entry_slice *self, uint32_t slot);
struct shared_entry_refusal_cause_option *core_slot_pages_shared_entry_refusal_cause_option_get(const struct core_slot_pages_shared_entry_refusal_cause_option *self, uint32_t slot);
struct shared_entry_stored_style *core_slot_pages_shared_entry_stored_style_get(const struct core_slot_pages_shared_entry_stored_style *self, uint32_t slot);
struct shared_entry_storage_arena *core_slot_pages_shared_entry_storage_arena_get(const struct core_slot_pages_shared_entry_storage_arena *self, uint32_t slot);
struct shared_entry_edit_record *core_slot_pages_shared_entry_edit_record_get(const struct core_slot_pages_shared_entry_edit_record *self, uint32_t slot);
struct shared_entry_scene_delta_page_edit_record *core_slot_pages_shared_entry_scene_delta_page_edit_record_get(const struct core_slot_pages_shared_entry_scene_delta_page_edit_record *self, uint32_t slot);
struct shared_entry_scene_delta_page_text_node *core_slot_pages_shared_entry_scene_delta_page_text_node_get(const struct core_slot_pages_shared_entry_scene_delta_page_text_node *self, uint32_t slot);
struct shared_entry_scene_delta_page_pending_splices *core_slot_pages_shared_entry_scene_delta_page_pending_splices_get(const struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *self, uint32_t slot);
struct shared_entry_text_node *core_slot_pages_shared_entry_text_node_get(const struct core_slot_pages_shared_entry_text_node *self, uint32_t slot);
struct shared_entry_dir *core_slot_pages_shared_entry_dir_get(const struct core_slot_pages_shared_entry_dir *self, uint32_t slot);
struct shared_entry_directed_page *core_slot_pages_shared_entry_directed_page_get(const struct core_slot_pages_shared_entry_directed_page *self, uint32_t slot);
struct shared_entry_core_styles_retained *core_slot_pages_shared_entry_core_styles_retained_get(const struct core_slot_pages_shared_entry_core_styles_retained *self, uint32_t slot);
struct shared_entry_pending_splices *core_slot_pages_shared_entry_pending_splices_get(const struct core_slot_pages_shared_entry_pending_splices *self, uint32_t slot);
struct meta_option core_slot_pages_meta_get(const struct core_slot_pages_meta *self, uint32_t slot);
struct u32_size_pair_option *core_slot_pages_u32_size_pair_option_get_mut(struct core_slot_pages_u32_size_pair_option *self, uint32_t slot);
struct u32_layout_row_pair_option *core_slot_pages_u32_layout_row_pair_option_get_mut(struct core_slot_pages_u32_layout_row_pair_option *self, uint32_t slot);
struct u32_scene_delta_text_properties_properties_pair_pair_option *core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_get_mut(struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self, uint32_t slot);
struct u32_u32_str_id_option_pair_pair_option *core_slot_pages_u32_u32_str_id_option_pair_pair_option_get_mut(struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *self, uint32_t slot);
struct door_ticket *core_slot_pages_door_ticket_get_mut(struct core_slot_pages_door_ticket *self, uint32_t slot);
struct touch_stamp *core_slot_pages_touch_stamp_get_mut(struct core_slot_pages_touch_stamp *self, uint32_t slot);
struct shared_entry_slice *core_slot_pages_shared_entry_slice_get_mut(struct core_slot_pages_shared_entry_slice *self, uint32_t slot);
struct shared_entry_refusal_cause_option *core_slot_pages_shared_entry_refusal_cause_option_get_mut(struct core_slot_pages_shared_entry_refusal_cause_option *self, uint32_t slot);
struct shared_entry_stored_style *core_slot_pages_shared_entry_stored_style_get_mut(struct core_slot_pages_shared_entry_stored_style *self, uint32_t slot);
struct shared_entry_storage_arena *core_slot_pages_shared_entry_storage_arena_get_mut(struct core_slot_pages_shared_entry_storage_arena *self, uint32_t slot);
struct shared_entry_edit_record *core_slot_pages_shared_entry_edit_record_get_mut(struct core_slot_pages_shared_entry_edit_record *self, uint32_t slot);
struct shared_entry_scene_delta_page_edit_record *core_slot_pages_shared_entry_scene_delta_page_edit_record_get_mut(struct core_slot_pages_shared_entry_scene_delta_page_edit_record *self, uint32_t slot);
struct shared_entry_scene_delta_page_text_node *core_slot_pages_shared_entry_scene_delta_page_text_node_get_mut(struct core_slot_pages_shared_entry_scene_delta_page_text_node *self, uint32_t slot);
struct shared_entry_scene_delta_page_pending_splices *core_slot_pages_shared_entry_scene_delta_page_pending_splices_get_mut(struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *self, uint32_t slot);
struct shared_entry_text_node *core_slot_pages_shared_entry_text_node_get_mut(struct core_slot_pages_shared_entry_text_node *self, uint32_t slot);
struct shared_entry_dir *core_slot_pages_shared_entry_dir_get_mut(struct core_slot_pages_shared_entry_dir *self, uint32_t slot);
struct shared_entry_directed_page *core_slot_pages_shared_entry_directed_page_get_mut(struct core_slot_pages_shared_entry_directed_page *self, uint32_t slot);
struct shared_entry_core_styles_retained *core_slot_pages_shared_entry_core_styles_retained_get_mut(struct core_slot_pages_shared_entry_core_styles_retained *self, uint32_t slot);
struct shared_entry_pending_splices *core_slot_pages_shared_entry_pending_splices_get_mut(struct core_slot_pages_shared_entry_pending_splices *self, uint32_t slot);
struct meta *core_slot_pages_meta_get_mut(struct core_slot_pages_meta *self, uint32_t slot);
// Each row of a present page, with its slot.
struct u32_u32_layout_row_pair_option_pair_list core_slot_pages_u32_layout_row_pair_option_rows(const struct core_slot_pages_u32_layout_row_pair_option *self);
bool core_slot_pages_u32_layout_row_pair_option_discard_page(struct core_slot_pages_u32_layout_row_pair_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_discard_page(struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_door_ticket_discard_page(struct core_slot_pages_door_ticket *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_meta_discard_page(struct core_slot_pages_meta *self, uint32_t slot, struct core_fault *error);
// Release page storage grown by a bulk turn once no entry needs to survive.
void core_slot_pages_u32_size_pair_option_release_if_bulk(struct core_slot_pages_u32_size_pair_option *self);
// Release page storage grown by a bulk turn once no entry needs to survive.
void core_slot_pages_touch_stamp_release_if_bulk(struct core_slot_pages_touch_stamp *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_u32_layout_row_pair_option_trim(struct core_slot_pages_u32_layout_row_pair_option *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_trim(struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_slice_trim(struct core_slot_pages_shared_entry_slice *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_stored_style_trim(struct core_slot_pages_shared_entry_stored_style *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_storage_arena_trim(struct core_slot_pages_shared_entry_storage_arena *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_edit_record_trim(struct core_slot_pages_shared_entry_edit_record *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_scene_delta_page_edit_record_trim(struct core_slot_pages_shared_entry_scene_delta_page_edit_record *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_scene_delta_page_text_node_trim(struct core_slot_pages_shared_entry_scene_delta_page_text_node *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_scene_delta_page_pending_splices_trim(struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_text_node_trim(struct core_slot_pages_shared_entry_text_node *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_dir_trim(struct core_slot_pages_shared_entry_dir *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_directed_page_trim(struct core_slot_pages_shared_entry_directed_page *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_core_styles_retained_trim(struct core_slot_pages_shared_entry_core_styles_retained *self);
// Trim trailing holes and report whether parallel page indexes can shrink.
bool core_slot_pages_shared_entry_pending_splices_trim(struct core_slot_pages_shared_entry_pending_splices *self);
bool core_slot_pages_u32_size_pair_option_ensure(struct core_slot_pages_u32_size_pair_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_u32_layout_row_pair_option_ensure(struct core_slot_pages_u32_layout_row_pair_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_ensure(struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_u32_u32_str_id_option_pair_pair_option_ensure(struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_door_ticket_ensure(struct core_slot_pages_door_ticket *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_touch_stamp_ensure(struct core_slot_pages_touch_stamp *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_slice_ensure(struct core_slot_pages_shared_entry_slice *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_refusal_cause_option_ensure(struct core_slot_pages_shared_entry_refusal_cause_option *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_stored_style_ensure(struct core_slot_pages_shared_entry_stored_style *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_storage_arena_ensure(struct core_slot_pages_shared_entry_storage_arena *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_edit_record_ensure(struct core_slot_pages_shared_entry_edit_record *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_scene_delta_page_edit_record_ensure(struct core_slot_pages_shared_entry_scene_delta_page_edit_record *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_scene_delta_page_text_node_ensure(struct core_slot_pages_shared_entry_scene_delta_page_text_node *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_scene_delta_page_pending_splices_ensure(struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_text_node_ensure(struct core_slot_pages_shared_entry_text_node *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_dir_ensure(struct core_slot_pages_shared_entry_dir *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_directed_page_ensure(struct core_slot_pages_shared_entry_directed_page *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_core_styles_retained_ensure(struct core_slot_pages_shared_entry_core_styles_retained *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_shared_entry_pending_splices_ensure(struct core_slot_pages_shared_entry_pending_splices *self, uint32_t slot, struct core_fault *error);
bool core_slot_pages_meta_ensure(struct core_slot_pages_meta *self, uint32_t slot, struct core_fault *error);
struct paged_column_size paged_column_size_default(void);
struct paged_column_layout_row paged_column_layout_row_default(void);
struct paged_column_scene_delta_text_properties_properties_pair paged_column_scene_delta_text_properties_properties_pair_default(void);
struct paged_column_u32_str_id_option_pair paged_column_u32_str_id_option_pair_default(void);
struct slot_id_layout_row_ref_pair_list paged_column_layout_row_iter(const struct paged_column_layout_row *self);
void paged_column_layout_row_drop_empty_page(struct paged_column_layout_row *self, size_t page);
void paged_column_scene_delta_text_properties_properties_pair_drop_empty_page(struct paged_column_scene_delta_text_properties_properties_pair *self, size_t page);
struct size_option paged_column_size_get(const struct paged_column_size *self, struct slot_id id);
const struct layout_row *paged_column_layout_row_get(const struct paged_column_layout_row *self, struct slot_id id);
const struct scene_delta_text_properties_properties_pair *paged_column_scene_delta_text_properties_properties_pair_get(const struct paged_column_scene_delta_text_properties_properties_pair *self, struct slot_id id);
struct u32_str_id_option_pair_option paged_column_u32_str_id_option_pair_get(const struct paged_column_u32_str_id_option_pair *self, struct slot_id id);
struct layout_row *paged_column_layout_row_get_mut(struct paged_column_layout_row *self, struct slot_id id);
struct scene_delta_text_properties_properties_pair *paged_column_scene_delta_text_properties_properties_pair_get_mut(struct paged_column_scene_delta_text_properties_properties_pair *self, struct slot_id id);
bool paged_column_size_insert(struct paged_column_size *self, struct slot_id id, size_t value, struct core_fault *error);
bool paged_column_layout_row_insert(struct paged_column_layout_row *self, struct slot_id id, struct layout_row value, struct core_fault *error);
bool paged_column_scene_delta_text_properties_properties_pair_insert(struct paged_column_scene_delta_text_properties_properties_pair *self, struct slot_id id, struct scene_delta_text_properties_properties_pair value, struct core_fault *error);
bool paged_column_u32_str_id_option_pair_insert(struct paged_column_u32_str_id_option_pair *self, struct slot_id id, struct u32_str_id_option_pair value, struct core_fault *error);
struct size_option paged_column_size_remove(struct paged_column_size *self, struct slot_id id);
struct layout_row_option paged_column_layout_row_remove(struct paged_column_layout_row *self, struct slot_id id);
struct scene_delta_text_properties_properties_pair_option paged_column_scene_delta_text_properties_properties_pair_remove(struct paged_column_scene_delta_text_properties_properties_pair *self, struct slot_id id);
enum : uint32_t { WAITING = 2 };
enum : uint32_t { SLOT_LINK = 4 };
void removed_pages_mark(struct removed_pages *self, struct slot_id id);
void removed_pages_drain(struct removed_pages *self, void (*visit)(void *context, size_t), void *context);
uint32_t slot_allocator_mount(const struct slot_allocator *self, struct slot_id id);
uint32_t slot_allocator_number(const struct slot_allocator *self, struct slot_id id);
bool slot_allocator_contains(const struct slot_allocator *self, struct slot_id id);
// The delta visits removals in slot order. A replacement for a refused revision also covers the
// slots already frozen for that revision.
struct slot_freezer slot_allocator_freeze_removals(struct slot_allocator *self);
void slot_allocator_drain_removed_pages(struct slot_allocator *self, void (*visit)(void *context, size_t), void *context);
void slot_allocator_advance_ack(struct slot_allocator *self, uint64_t epoch);
bool slot_allocator_write(struct slot_allocator *self, uint32_t slot, struct meta value, struct txn_journal *journal, struct core_fault *error);
bool slot_allocator_allocate(struct slot_allocator *self, struct txn_journal *journal, struct slot_id *out, struct core_fault *error);
bool slot_allocator_recycle(struct slot_allocator *self, struct slot_id id, struct txn_journal *journal, struct core_fault *error);
bool slot_allocator_quarantine_slot(struct slot_allocator *self, struct slot_id id, uint64_t removal_epoch, struct txn_journal *journal, struct core_fault *error);
bool slot_allocator_release(struct slot_allocator *self, struct slot_id id, struct u64_option epoch, struct txn_journal *journal, struct core_fault *error);
// ---- engine/core/src/splices.rs ----------------------------------------------------------------

struct splices_span splices_span_part(const struct splices_span *self, uint32_t offset, uint32_t len);
bool splices_span_joins(const struct splices_span *self, const struct splices_span *r);
struct rope rope_children_span(struct slot_id_list ids, uint32_t len);
struct rope rope_leaf(struct splices_span span);
uint32_t rope_len(const struct rope *self);
uint8_t rope_height(const struct rope *self);
struct rope rope_fork(struct rope a, struct rope b);
struct rope_ref_rope_ref_pair rope_children(const struct rope *self);
struct rope rope_balance(struct rope a, struct rope b);
struct rope rope_join(struct rope a, struct rope b);
const struct splices_span *rope_end(const struct rope *self, bool last);
struct rope rope_concat(struct rope a, struct rope b);
struct rope_rope_pair rope_split(const struct rope *self, uint32_t index);
struct rope rope_replace(struct rope *self, uint32_t index, uint32_t count, struct rope new);
void rope_visit(const struct rope *self, uint32_t start, uint32_t len, void (*f)(void *context, const struct splices_span *, uint32_t, uint32_t), void *context);
struct child_order child_order_from_rope(struct rope rope);
struct rope child_order_to_rope(const struct child_order *self);
uint32_t child_order_len(const struct child_order *self);
bool child_order_is_empty(const struct child_order *self);
void child_order_children(const struct child_order *self, uint32_t start, uint32_t len, struct slot_id_list *out);
struct slot_id_option child_order_get(const struct child_order *self, uint32_t index);
bool staged_edits_append_1(struct staged_edits *self, struct splice_edit_x1 edits, struct core_fault *error);
bool staged_edits_append_2(struct staged_edits *self, struct splice_edit_x2 edits, struct core_fault *error);
struct splice_edit *staged_edits_last_mut(struct staged_edits *self);
void staged_edits_truncate(struct staged_edits *self, size_t len);
struct splice_edit_list staged_edits_deref(const struct staged_edits *self);
struct splices_span origins_span(const struct origins *self, uint32_t len);
struct pending_splices pending_splices_new(struct scene_base base, struct slot_id parent, struct child_order order);
const struct child_order *pending_splices_order(const struct pending_splices *self);
size_t pending_splices_encoded_len(const struct pending_splices *self);
// Whether these splices leave `base`, the order they were taken from, as it was: each retained
// span where it was and each inserted child the one already there. `compared` counts the inserted
// children it compares.
bool pending_splices_keeps(const struct pending_splices *self, const struct child_order *base, uint64_t *compared);
// The parent whose child order these splices change.
struct slot_id pending_splices_parent(const struct pending_splices *self);
// A list's output head is past its input head, so the output never names the base the list was
// taken against and no list is taken twice (`1190/splice-replay`).
bool splices_advances(const struct pending_splices *pending, uint64_t head);
bool splices_coalesce_splices(const struct pending_splices *pending, struct turn_splices turn, struct pending_splices *out, struct core_fault *error);
bool splices_coalesce_splices_batches(const struct pending_splices *pending, struct scene_base base, struct slot_id parent, uint64_t head, struct u32_slot_id_pair_list anchors, struct splice_edit_list_list batches, struct pending_splices *out, struct core_fault *error);
// ---- engine/core/src/stepped.rs ----------------------------------------------------------------

bool core_session_settle_prepared_node(struct core_session *self, struct slot_id id, struct reader_projection *reader, struct scene_delta_pending *pending, bool *out, struct core_fault *error);
// ---- engine/core/src/style_ir.rs ---------------------------------------------------------------

enum : uint16_t { INHERITS_COLOR = 1 };
enum : uint16_t { INHERITS_MODE = (1 << 15) };
enum : uint16_t { INHERITS_INSET_VISIBILITY = 4096 };
enum : uint16_t { INHERITS_IMAGE_HEIGHT = 8192 };
enum : uint16_t { DEFINITE_IMAGE_HEIGHT = 16384 };
extern const struct style_prop_id STYLE_PROP_ID_WIDTH;
extern const struct style_prop_id STYLE_PROP_ID_HEIGHT;
extern const struct style_prop_id STYLE_PROP_ID_COLOR;
extern const struct style_prop_id STYLE_PROP_ID_FONT_SIZE;
extern const struct style_prop_id STYLE_PROP_ID_DIRECTION;
extern const struct style_prop_id STYLE_PROP_ID_DISPLAY;
extern const struct style_prop_id STYLE_PROP_ID_FLEX_DIRECTION;
extern const struct style_prop_id STYLE_PROP_ID_ALIGN;
extern const struct style_prop_id STYLE_PROP_ID_PADDING;
extern const struct style_prop_id STYLE_PROP_ID_GAP;
extern const struct style_prop_id STYLE_PROP_ID_BORDER;
extern const struct style_prop_id STYLE_PROP_ID_BOX_SIZING;
extern const struct style_prop_id STYLE_PROP_ID_SHRINK;
extern const struct style_prop_id STYLE_PROP_ID_POSITION;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_ALIGN;
extern const struct style_prop_id STYLE_PROP_ID_WEIGHT;
extern const struct style_prop_id STYLE_PROP_ID_APPEARANCE;
extern const struct style_prop_id STYLE_PROP_ID_SHORTHAND;
extern const struct style_prop_id STYLE_PROP_ID_TOP;
extern const struct style_prop_id STYLE_PROP_ID_RIGHT;
extern const struct style_prop_id STYLE_PROP_ID_BOTTOM;
extern const struct style_prop_id STYLE_PROP_ID_LEFT;
extern const struct style_prop_id STYLE_PROP_ID_WRAP;
extern const struct style_prop_id STYLE_PROP_ID_ROW_GAP;
extern const struct style_prop_id STYLE_PROP_ID_COLUMN_GAP;
extern const struct style_prop_id STYLE_PROP_ID_JUSTIFY;
extern const struct style_prop_id STYLE_PROP_ID_ALIGN_CONTENT;
extern const struct style_prop_id STYLE_PROP_ID_PAD_TOP;
extern const struct style_prop_id STYLE_PROP_ID_PAD_RIGHT;
extern const struct style_prop_id STYLE_PROP_ID_PAD_BOTTOM;
extern const struct style_prop_id STYLE_PROP_ID_PAD_LEFT;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_TOP;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_RIGHT;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_BOTTOM;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_LEFT;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_TOP;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_RIGHT;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_BOTTOM;
extern const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_LEFT;
extern const struct style_prop_id STYLE_PROP_ID_MIN_WIDTH;
extern const struct style_prop_id STYLE_PROP_ID_MIN_HEIGHT;
extern const struct style_prop_id STYLE_PROP_ID_MAX_WIDTH;
extern const struct style_prop_id STYLE_PROP_ID_MAX_HEIGHT;
extern const struct style_prop_id STYLE_PROP_ID_ALIGN_SELF;
extern const struct style_prop_id STYLE_PROP_ID_OVERFLOW_X;
extern const struct style_prop_id STYLE_PROP_ID_OVERFLOW_Y;
extern const struct style_prop_id STYLE_PROP_ID_FLEX_GROW;
extern const struct style_prop_id STYLE_PROP_ID_FLEX_BASIS;
extern const struct style_prop_id STYLE_PROP_ID_MARGIN_TOP;
extern const struct style_prop_id STYLE_PROP_ID_MARGIN_RIGHT;
extern const struct style_prop_id STYLE_PROP_ID_MARGIN_BOTTOM;
extern const struct style_prop_id STYLE_PROP_ID_MARGIN_LEFT;
extern const struct style_prop_id STYLE_PROP_ID_LINE_HEIGHT;
extern const struct style_prop_id STYLE_PROP_ID_FONT_STYLE;
extern const struct style_prop_id STYLE_PROP_ID_FONT_VARIANT_NUMERIC;
extern const struct style_prop_id STYLE_PROP_ID_FONT_FAMILY;
extern const struct style_prop_id STYLE_PROP_ID_GRID_COLUMNS;
extern const struct style_prop_id STYLE_PROP_ID_LETTER_SPACING;
extern const struct style_prop_id STYLE_PROP_ID_LINE_CLAMP;
extern const struct style_prop_id STYLE_PROP_ID_WHITE_SPACE;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_OVERFLOW;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_DECORATION;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_DECORATION_LINE;
extern const struct style_prop_id STYLE_PROP_ID_POINTER_EVENTS;
extern const struct style_prop_id STYLE_PROP_ID_OPACITY;
extern const struct style_prop_id STYLE_PROP_ID_SCROLL_SNAP_TYPE;
extern const struct style_prop_id STYLE_PROP_ID_SCROLL_SNAP_ALIGN;
extern const struct style_prop_id STYLE_PROP_ID_ASPECT_RATIO;
extern const struct style_prop_id STYLE_PROP_ID_OVERFLOW_WRAP;
extern const struct style_prop_id STYLE_PROP_ID_HYPHENS;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_WRAP_STYLE;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_TRANSFORM;
extern const struct style_prop_id STYLE_PROP_ID_GRID_COLUMN;
extern const struct style_prop_id STYLE_PROP_ID_GRID_ROW;
extern const struct style_prop_id STYLE_PROP_ID_SAFE_AREA;
extern const struct style_prop_id STYLE_PROP_ID_SCROLLBAR_WIDTH;
extern const struct style_prop_id_list STYLE_PROP_ID_SCROLL_PADDING;
extern const struct style_prop_id_list STYLE_PROP_ID_SCROLL_MARGIN;
extern const struct style_prop_id STYLE_PROP_ID_JUSTIFY_ITEMS;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_BOX_TRIM;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_BOX_EDGE;
extern const struct style_prop_id STYLE_PROP_ID_FIELD_SIZING;
extern const struct style_prop_id STYLE_PROP_ID_SCROLL_SNAP_STOP;
extern const struct style_prop_id STYLE_PROP_ID_FIXED_CONTAINER;
extern const struct style_prop_id STYLE_PROP_ID_WRITING_MODE;
extern const struct style_prop_id STYLE_PROP_ID_PAD_INLINE_START;
extern const struct style_prop_id STYLE_PROP_ID_PAD_INLINE_END;
extern const struct style_prop_id STYLE_PROP_ID_MARGIN_INLINE_START;
extern const struct style_prop_id STYLE_PROP_ID_MARGIN_INLINE_END;
extern const struct style_prop_id STYLE_PROP_ID_INSET_INLINE_START;
extern const struct style_prop_id STYLE_PROP_ID_INSET_INLINE_END;
extern const struct style_prop_id STYLE_PROP_ID_GRID_ROWS;
// The box's place among its flex or grid siblings, a signed integer's bits.
extern const struct style_prop_id STYLE_PROP_ID_ORDER;
extern const struct style_prop_id STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y;
extern const struct style_prop_id STYLE_PROP_ID_TEXT_FIT;
// The inherited `lang` attribute, which a text is measured and drawn with.
extern const struct style_prop_id STYLE_PROP_ID_LANGUAGE;
// The modes that a box pins, as `modes::Modes::pin` packs them.
extern const struct style_prop_id STYLE_PROP_ID_MODE;
extern const unsigned __int128 STYLE_PROP_ID_INLINE_MASK;
extern const struct style_prop_id STYLE_PROP_ID_LAST;
bool style_prop_id_available(struct style_prop_id self);
// The two sides share a value grammar. Only the cascade needs the actual direction.
struct style_prop_id style_prop_id_physical(struct style_prop_id self, enum value_direction direction);
bool style_prop_id_grid_template(struct style_prop_id self);
bool style_prop_id_font_math(struct style_prop_id self);
bool style_prop_id_scroll_spacing(struct style_prop_id self);
bool style_prop_id_scroll_margin(struct style_prop_id self);
struct size_option style_prop_id_margin_side(struct style_prop_id self);
struct size_option style_prop_id_side(struct style_prop_id self, struct style_prop_id first);
struct size_size_pair_option style_prop_id_limit(struct style_prop_id self);
struct size_option style_prop_id_border_width_side(struct style_prop_id self);
struct size_option style_prop_id_border_style_side(struct style_prop_id self);
struct size_option style_prop_id_padding_side(struct style_prop_id self);
struct slice_option style_prop_id_admission_gap(struct style_prop_id self, struct value_style_value value, bool control);
bool style_prop_id_custom(uint16_t token, struct style_prop_id *out, struct core_fault *error);
bool style_prop_id_offset(struct style_prop_id self);
bool style_prop_id_signed_inset(struct style_prop_id self);
bool style_prop_id_sizing(struct style_prop_id self);
// Properties whose computed length can depend on the box's resolved font.
bool style_prop_id_font_relative_length(struct style_prop_id self);
// Whether a font-relative or point length on this property admits `n`.
bool style_prop_id_accepts_font_relative(struct style_prop_id self, float n);
// Whether a calculation on this property can hold the live number of a binding. A gap takes no
// calculation.
bool style_prop_id_accepts_math_input(struct style_prop_id self);
bool style_prop_id_accepts(struct style_prop_id self, struct value_style_value v);
// Whether the distances of SwiftUI's stacks are linked. A product without them says so.
#define SYSTEM_SPACING EXACT_APPLE
// Whether CSS `order` is linked.
#define STYLE_IR_ITEM_ORDER true
struct style_operand style_operand_binding(struct value_style_value value, bool written);
struct style_rule style_rule_initial_content_box(void);
bool style_rule_validate(struct style_rule self, struct core_fault *error);
bool style_prop_id_validate_operand(struct style_prop_id self, struct style_operand operand, struct core_fault *error);
struct core_style_ir_input_list selector_inputs(struct selector self);
bool style_ir_compile(struct style_rule_list rules, struct style_ir *out, struct core_fault *error);
struct core_style_ir_input_size_pair_list style_ir_subscribers(const struct style_ir *self, struct core_style_ir_input input);
struct style_site style_site_new(struct style_ir program);
bool style_site_update(const struct style_site *self, struct selector_state *state, struct core_style_ir_input input, struct u16_option value, bool *out, struct core_fault *error);
bool style_site_reads_state(const struct style_site *self);
size_t style_site_ptr_key(const struct style_site *self);
bool style_site_last(const struct style_site *self, struct selector_state *state, bool last, bool *out, struct core_fault *error);
void token_work_visit(const struct token_work *self);
bool border_paint_painted(const struct border_paint *self);
struct u16_value_style_value_option_pair_list style_ir_tokens_deref(const struct style_ir_tokens *self);
struct computed_style computed_style_default(void);
extern const struct style_prop_id INSETS_READ;
extern const struct style_prop_id GRID_REM;
#define ANDROID_IMAGE_SIZES (EXACT_ANDROID_IMAGE_SIZES || (EXACT_ANDROID_CANVAS && !EXACT_ANDROID))
uint8_t computed_style_inset_readers(const struct computed_style *self);
// Only these edges can depend on the nearest controller at layout time.
bool computed_style_reads_controller_margins(const struct computed_style *self);
// Whether a side widens to the readable margin of the list around this box.
bool computed_style_reads_list_margins(const struct computed_style *self);
// Padding that uses its own edge's window inset, in layout units.
struct i32_option_x4 computed_style_window_inset_padding(const struct computed_style *self);
struct f32_x4 computed_style_layout_border(const struct computed_style *self);
struct f32_x4 computed_style_painted_border(const struct computed_style *self);
// The border a host paints, resolved as a paint is built from it: each painted side's width and
// its light and dark colour. A side in the current colour takes the box's colour, or its pair,
// where a concrete colour was resolved (authored or implied, e.g. `<hr>`'s implied
// `-exact-separator` resolved to a literal light/dark pair), and is a role otherwise; an inset
// side takes its shade, which is the same whatever the box's colour.
struct border_paint computed_style_border_paint(const struct computed_style *self);
// Take a size the box computed, whatever computed it: the range answers each
// (`range::font_size`), and a size outside it refuses the turn where it is made.
bool computed_style_set_font(struct computed_style *self, double points, struct core_fault *error);
// Take a size computed in binary32: a named style's at the body, or an `em`'s.
bool computed_style_set_font_points(struct computed_style *self, float size, struct core_fault *error);
float computed_style_shrink(const struct computed_style *self);
float computed_style_grow(const struct computed_style *self);
bool computed_style_written(const struct computed_style *self, struct style_prop_id property);
bool computed_style_layout_equal(const struct computed_style *self, const struct computed_style *other);
bool computed_style_has_custom_tokens(const struct computed_style *self);
struct u16_value_style_value_option_pair_list computed_style_custom_tokens(const struct computed_style *self);
// Scroll margins take signed lengths without a percentage basis.
struct i32_x4 computed_style_scroll_margins(const struct computed_style *self);
// Track stop changes even when the alignment and frame stay fixed.
uint8_t computed_style_snap(const struct computed_style *self);
bool computed_style_has_intrinsic_bounds(const struct computed_style *self);
bool computed_style_needs_image_size(const struct computed_style *self);
// Authored CSS `aspect-ratio` (`(auto, ratio)`). Initial value is `(true, None)`.
struct bool_f32_x2_option_pair computed_style_aspect_ratio(const struct computed_style *self);
struct value_style_value_option computed_style_extension(const struct computed_style *self, struct style_prop_id property);
bool computed_style_set_extension(struct computed_style *self, struct style_prop_id property, struct value_style_value value, struct core_fault *error);
struct value_style_value_option computed_style_token(const struct computed_style *self, uint16_t k);
uint16_t computed_style_inherited_changes(const struct computed_style *self, const struct computed_style *other);
// Geometry declarations used by both the admission proof and the retained style.
bool computed_style_apply_box(struct computed_style *self, struct style_prop_id p, struct value_style_value v);
bool computed_style_apply(struct computed_style *self, struct style_prop_id p, struct value_style_value v, float parent_font, struct core_fault *error);
// Two specified values among width, height and ratio determine an image's box.
bool style_ir_image_needs_measurement(struct bool_x3 arg0);
bool style_ir_specifies_image_size(struct value_style_value value);
// A degenerate ratio behaves as `auto` (CSS Sizing 4 §4.1).
bool style_ir_valid_aspect_ratio(struct f32_x2 arg0);
// ---- engine/core/src/style_ir/compute.rs -------------------------------------------------------

struct border_grid_option border_grid_new(float scale);
bool style_site_compute(const struct style_site *self, const struct selector_state *state, const struct inline_style *inline_, const struct computed_style *parent, struct font_column column, enum layout_kind kind, struct body_font body, const struct token_work *work, const struct insets *environment, struct border_grid_option borders, struct computed_style *out, struct core_fault *error);
// `None` means an in-flow percentage depends on its parent's height.
struct bool_option value_style_value_definite_image_height(struct value_style_value self, bool in_flow);
bool computed_style_has_image_height(const struct computed_style *self);
// Whether each two boxes of this column have the distance that SwiftUI gives them.
bool computed_style_system_gap(const struct computed_style *self);
// A single scrolling axis takes precedence over the layout of the children.
bool computed_style_horizontal_scroll(const struct computed_style *self);
// Whether a scroll container starts at the right edge of its content and continues to the left
// (CSS Overflow 3 §2.2). Of the reversed containers, only the ones that can scroll count. Content
// that is hidden at the left stays there.
bool computed_style_scrolls_left(const struct computed_style *self);
struct u16_option computed_style_justify_items(const struct computed_style *self);
int32_t computed_style_order(const struct computed_style *self);
struct u32_option computed_style_grid_columns(const struct computed_style *self);
struct u32_option computed_style_grid_rows(const struct computed_style *self);
struct u32_x2_option computed_style_grid_column(const struct computed_style *self);
struct u32_x2_option computed_style_grid_row(const struct computed_style *self);
float computed_style_grid_rem(const struct computed_style *self);
// ---- engine/core/src/style_ir/controls.rs ------------------------------------------------------

extern const struct style_prop_id STYLE_PROP_ID_CONTROL_SIZE;
extern const struct style_prop_id STYLE_PROP_ID_BUTTON_STYLE;
extern const struct style_prop_id STYLE_PROP_ID_CONTROL_CORNER_STYLE;
// A bound edge can change the painted shape without moving the box.
bool style_prop_id_paints_edge(struct style_prop_id self);
// Edge waivers, layout padding and the signed request for the native controller.
struct u16_u16_x4_option_i16_x4_triple computed_style_safe_area_policy(const struct computed_style *self);
struct i32_x4_option computed_style_safe_area_reservation(const struct computed_style *self);
// Platform style ordinal and control size. Zero leaves the configuration default alone.
struct u32_x2 computed_style_button_configuration(const struct computed_style *self);
// Whether a native button stacks its symbol and title, and its gap along that axis.
struct bool_value_style_value_pair computed_style_caption_axis(const struct computed_style *self);
// How a native button breaks its title: 1 keeps one line and ends it with an ellipsis, 2 wraps,
// and 0 leaves it to the platform. For each property, the style of the title's `text` goes before
// the button's.
uint32_t computed_style_title_line_break(const struct computed_style *caption, const struct computed_style *button);
uint32_t computed_style_control_corner_style(const struct computed_style *self);
struct bool_option computed_style_interactive(const struct computed_style *self);
bool computed_style_content_sized_field(const struct computed_style *self);
// ---- engine/core/src/style_ir/face.rs ----------------------------------------------------------

uint8_t text_face_mask(struct text_face self, uint8_t ink);
size_t text_face_wire_size(struct text_face self, uint8_t ink);
// ---- engine/core/src/style_ir/inline.rs --------------------------------------------------------

bool inline_copy_slice_u16_u16_pair(struct u16_u16_pair_list slice, struct u16_u16_pair_list *out, struct core_fault *error);
bool inline_copy_slice_u16_value_style_value_option_pair(struct u16_value_style_value_option_pair_list slice, struct u16_value_style_value_option_pair_list *out, struct core_fault *error);
bool inline_copy_slice_u16_style_operand_pair(struct u16_style_operand_pair_list slice, struct u16_style_operand_pair_list *out, struct core_fault *error);
bool selector_state_try_copy(const struct selector_state *self, struct selector_state *out, struct core_fault *error);
struct u16_option selector_state_get(const struct selector_state *self, struct core_style_ir_input input);
bool selector_state_matches(const struct selector_state *self, struct selector s);
bool selector_state_matches_with(const struct selector_state *self, struct selector s, struct core_style_ir_input_u16_option_pair_option prior);
bool selector_state_set(struct selector_state *self, struct core_style_ir_input input, struct u16_option value, bool *out, struct core_fault *error);
bool inline_style_equal(const struct inline_style *self, const struct inline_style *other);
struct u16_style_operand_pair_list inline_style_as_slice(const struct inline_style *self);
bool inline_style_is_empty(const struct inline_style *self);
bool inline_style_try_copy(const struct inline_style *self, struct inline_style *out, struct core_fault *error);
struct style_operand_option inline_style_get(const struct inline_style *self, struct style_prop_id p);
bool inline_style_set(struct inline_style *self, struct style_prop_id p, struct style_operand_option value, uint8_t initial, bool *out, struct core_fault *error);
// Share equal non-empty inline declarations with a peer row, dropping duplicate storage.
void inline_style_share_with(struct inline_style *self, struct inline_style *peer);
// ---- engine/core/src/style_ir/language.rs ------------------------------------------------------

// Whether a text's language is linked.
#define LANGUAGE_TEXT_LANGUAGE CORE_TEXT_LANGUAGE
struct language language_new(struct u8_x11 _tag);
struct u8_x11 language_bytes(struct language self);
// ---- engine/core/src/style_ir/literal.rs -------------------------------------------------------

struct value_flex_direction_option value_flex_direction_from_word(struct slice word);
bool value_flex_direction_reversed(enum value_flex_direction self);
// Clear spellings a mounted row recognizes without the product's declaration table.
bool literal_clears(struct slice text);
// Preserve the point value for a property whose layout operand supports it.
struct value_style_value_option literal_fractional_points(struct style_prop_id property, float points);
struct value_style_value_option literal_length(struct style_prop_id property, double n, bool signed_);
// Literal and bound pixel line heights use the same grid as measured text.
struct value_style_value_option literal_pixel_line_height(float px);
// `px` of room between lines that keep their height. It is a length less than zero, the
// complement of its 1/64 px, so that no room also leaves the lines alone.
struct value_style_value_option literal_line_gap(float px);
// A line height in rem, before the host supplies its body size.
struct value_style_value_option literal_rem_line_height(struct slice number);
struct value_style_value_option literal_letter_spacing(struct slice text);
struct u32_option literal_colour(struct slice s);
struct i32_option literal_basis_points(struct slice s);
struct value_style_value_option literal_keyword(struct slice s, struct slice_list words);
// A literal's value where every link is held: what reads a plan to generate a product's links,
// and no product, asks this.
struct value_style_value_option literal_value(struct style_prop_id property, struct literal_literal value);
// A literal's value in a session: `names` is the named styles' link the session's product holds,
// and a literal that names a text style has no value without it.
struct value_style_value_option literal_value_in(struct style_prop_id property, struct literal_literal value, const struct named_named *names);
// CSS Scrollbars 1 width in schema order.
struct u16_option literal_scrollbar_width(struct slice word);
// CSS Scroll Snap 1 §5.1 `scroll-snap-type` as schema discriminant `0..=6`.
struct u16_option literal_scroll_snap_type(struct slice s);
// CSS Scroll Snap 1 §6.1 `scroll-snap-align` as schema discriminant `0..=15`.
struct u16_option literal_scroll_snap_align(struct slice s);
struct u32_x2 literal_ratio_bits(double w, double h);
// `text-fit`: `none`, or `shrink` and the smallest size to draw at, in percent.
struct value_style_value_option literal_text_fit(struct slice css);
// CSS Box Sizing 4 `aspect-ratio`: `auto || <ratio>`.
struct value_style_value_option literal_aspect_ratio(struct slice css);
enum : uint8_t { SNAP_STOP_ALWAYS = 8 };
// `(snap_x, snap_y, mandatory)` from the type bits of the packed snap state.
struct bool_bool_bool_triple literal_scroll_snap_type_axes(uint8_t code);
// Alignment along `vertical` (block) or horizontal (inline): `0=none, 1=start, 2=end, 3=center`.
uint8_t literal_scroll_snap_align_along(uint8_t code, bool vertical);
// ---- engine/core/src/style_ir/modes.rs ---------------------------------------------------------

// `inks` holds `1 << bits` values for each token.
struct modes modes_new(uint8_t window, uint32_t bits, struct value_style_value_list inks);
// The value of a text colour that names its token, in `mode`.
struct value_style_value_option modes_ink(const struct modes *self, uint16_t token, uint8_t mode);
// The dials that a text of the one-based `token` follows. No token is zero.
uint8_t modes_own_dialled(const struct modes *self, uint16_t token);
// What a box declares to show its subtree in `mode` on the axes of `mask`.
struct value_style_value modes_own_pin(uint8_t mask, uint8_t mode);
// Give a box computed under `parent` its mode, and its text the colour of that mode.
bool modes_resolve(const struct modes *self, struct computed_style *style, const struct computed_style *parent, struct core_fault *error);
uint16_t computed_style_mode_changes(const struct computed_style *self, const struct computed_style *other);
// ---- engine/core/src/style_ir/named.rs ---------------------------------------------------------

// A row of sizes, one at each of `BODIES`, read where the body is `body` points, as the kernel
// reads its ramp (`exact_kernel::style::relative::text_style_size`): at a body the row gives,
// that size; between two, the line between them; below the first or above the last, the nearest
// size scaled with the body. The operations and their order are the kernel's, so the two agree to
// the bit.
float named_ramp(const struct f32_x13 *sizes, float body);
struct u16_option named_id(struct slice text);
struct u16_f32_pair_option value_style_value_named_font(struct value_style_value self);
bool named_valid(uint16_t id);
// The link every session whose links are not selected holds.
extern const struct named_named *const NAMED_STYLES;
// Track root-relative lengths without linking the names or size ramps.
extern const struct named_named *const BODY_READERS;
// Products that use a body-dependent box metric share the body invalidation set.
extern const struct named_named *const WITH_LENGTHS;
bool named_valid_length(uint8_t id);
bool named_named_has_length(const struct named_named *self, uint8_t id);
// A session's holding of the link, with no box marked.
struct named_held *named_named_hold(const struct named_named *self);
// The style a literal names, by its `-exact-` name or its alias.
struct u16_option named_named_id(const struct named_named *self, struct slice text);
// The link the session holds.
const struct named_named *named_held_link(const struct named_held *self);
// Mark the box in `slot`, growing the set to hold it, where `is`, and unmark it where not,
// entered in the turn's journal first.
bool named_held_mark(struct named_held *self, uint32_t slot, bool is, struct txn_journal *j, struct core_fault *error);
// Mark a slot's box where it is not marked and unmark it where it is: the undo of either, which
// asks for no room.
void named_held_toggle(struct named_held *self, uint32_t slot);
// The visit a body change makes of the marked boxes.
bool named_held_restyle(const struct named_held *self, struct layout_seam *arg1, struct slot_id_list arg2, struct txn_journal *arg3, struct layout_driver *arg4, struct core_fault *error);
struct named_held *named_hold(const struct named_named *link);
bool named_cover(struct named_held *held, uint32_t slot, struct core_fault *error);
bool named_mark(struct named_held *held, uint32_t slot, bool is, struct txn_journal *j, struct core_fault *error);
void named_toggle(struct named_held *held, uint32_t slot);
// Restyle each marked box at the body the seam now holds, but for the roots, which the caller has
// restyled: a named root is visited once. The pages read are the pages that hold a mark, each
// counted, and roots already restyled are masked out per page via a page bitmask (O(1) per page,
// counted in `named_root_checks`). A restyle at another body leaves a box's start as it was, so
// the pages listed and the word read stand while their boxes are restyled.
bool named_restyle(struct layout_seam *seam, struct slot_id_list roots, struct txn_journal *j, struct layout_driver *driver, struct core_fault *error);
bool font_column_length(struct font_column self, uint8_t id, struct body_font body, float *out, struct core_fault *error);
bool font_column_tracks_body(struct font_column self);
size_t font_column_index(struct font_column self);
// The column alone: a session of it reads no named style until its links give it their reader.
struct font_column_option font_column_from_index(size_t column);
uint16_t font_column_heading(struct font_column self);
// Start `style` from a named size and its cap. A session whose links hold no reader is one whose
// plan names no text style: a named size there is another plan's.
bool font_column_start(struct font_column self, struct computed_style *style, struct u16_f32_pair font, bool shorthand, bool own_leading, struct body_font body, struct core_fault *error);
// The column of this index with the link a session holds, or with none.
struct font_column font_column_held(uint8_t index, const struct named_held *held);
// The most room between two lines, in 1/64 px.
enum : int32_t { MAX_ROOM = 32767 };
// The height of each line, unless their face gives it, and the room between two of them.
struct f32_option_f32_pair named_line_and_room(float height);
// The height of each line. `line_and_room` reads one that is less than zero.
struct f32_option font_start_line_height(struct font_start self, float font);
bool font_start_set_leading(struct font_start *self, struct value_style_value v, struct core_fault *error);
#if EXACT_APPLE
// The line height that the system gives the text style of the text, and the one that a text style
// gives its line box. An inherited one stays with a size that is no text style's. A `line-height`
// of its own leaves neither.
struct f32_option_x2 computed_style_system_lines(const struct computed_style *self);
#endif
#if EXACT_MATERIAL_TYPE
// Android reports each distinct Material size and line height in dp with the window.
struct body_font_option body_font_material(struct f32_x11 dp);
#endif
// Start a style from a named style: its size is the style's row read at the body, kept in
// binary32; its weight and leading are the column's, where the box declares none.
bool named_start(struct computed_style *style, struct named_start named, struct core_fault *error);
// ---- engine/core/src/style_ir/presentation.rs --------------------------------------------------

bool text_presentation_font(struct text_presentation self);
bool text_presentation_colour(struct text_presentation self);
struct u32_x2 text_presentation_ink(struct text_presentation self, uint32_t light, uint32_t dark);
bool text_presentation_role_ink(struct text_presentation self);
bool text_presentation_paired_ink(struct text_presentation self);
// The same text in a light and dark colour that a host found for its role.
struct text_presentation text_presentation_with_pair(struct text_presentation self);
uint8_t text_presentation_ink_flags(struct text_presentation self);
bool text_presentation_directed(struct text_presentation self);
bool text_presentation_own_weight(struct text_presentation self);
bool text_presentation_own_alignment(struct text_presentation self);
bool text_presentation_aligned(struct text_presentation self);
// The nearest declaration decides each text property, even when implied. At a native control,
// inheritance stops for colour, size, weight, alignment, leading and face so the platform
// supplies omitted values.
void text_presentation_author(struct text_presentation *self, uint64_t implied, uint64_t written, enum layout_kind kind, uint8_t appearance, bool at_body, uint16_t *inherits);
float text_presentation_size(struct text_presentation self, int32_t fixed);
// This text drawn at another size, which the row then states in layout units.
struct text_presentation text_presentation_resized(struct text_presentation self);
uint16_t text_presentation_scene_weight(struct text_presentation self, bool heading);
// Resolve the scene's alignment against the text direction.
uint32_t text_presentation_alignment(struct text_presentation self, enum value_direction direction);
uint8_t text_presentation_flags(struct text_presentation self);
// ---- engine/core/src/style_ir/range.rs ---------------------------------------------------------

// The largest font size, in points.
extern const float FONT_SIZE_END;
extern const struct core_fault RANGE_REFUSED;
// The one answer to a font size, whatever computed it: the size, where it is a number from zero
// to `FONT_SIZE_END`, and otherwise the range's refusal. A size that is not finite, as a product
// that overflowed binary32 is, and one that is not a number are outside the range like any other.
// The argument holds every binary32 size and every count of sixty-fourths without rounding.
bool range_font_size(double points, struct ranged *out, struct core_fault *error);
float range_points(int32_t units, uint32_t precise);
// A length an `em` multiple makes of a font size, or the range's refusal where its magnitude is
// past the greatest coordinate or the product overflowed binary32.
bool range_em_length(float size, float multiple, float *out, struct core_fault *error);
// ---- engine/core/src/style_ir/tokens.rs --------------------------------------------------------

struct tokens_declaration tokens_declaration(uint16_t token, size_t order, struct style_operand operand);
bool tokens_resolve_tokens(struct tokens_declaration_list local, const struct computed_style *parent, const struct token_work *work, struct style_ir_tokens *out, struct core_fault *error);
// ---- engine/core/src/style_ir/typography.rs ----------------------------------------------------

struct body_font body_font_default(void);
struct body_font body_font_plain(struct ranged size);
// A positive size in points: `None` at zero and the range's refusal outside it.
bool body_font_at(float points, struct body_font_option *out, struct core_fault *error);
// A positive size inside the range.
struct body_font_option body_font_from_points(float points);
float body_font_points(struct body_font self);
// Apply CSS `text-transform` (`0=none, 1=uppercase, 2=lowercase, 3=capitalize`) to `text` (LLP
// 1064 D5). Zero allocation when `transform == 0`.
struct slice typography_apply_text_transform(struct slice text, uint8_t transform);
uint8_t typography_rows_text_box_trim(struct typography_rows self);
uint8_t typography_rows_text_box_edge(struct typography_rows self);
uint8_t typography_rows_writing_mode(struct typography_rows self);
struct typography_rows computed_style_typography(const struct computed_style *self);
// Terminal-order white-space code (`0=normal, 1=nowrap, 2=pre, 3=pre-wrap, 4=pre-line`).
uint8_t computed_style_white_space(const struct computed_style *self);
uint8_t computed_style_text_overflow(const struct computed_style *self);
uint8_t computed_style_text_decoration_line(const struct computed_style *self);
uint8_t computed_style_text_transform(const struct computed_style *self);
struct typography_rows_option computed_style_measurement_typography(const struct computed_style *self);
// The smallest percentage of its font size that this text shrinks to (`text-fit`), where it
// shrinks at all.
struct f32_option computed_style_text_fit(const struct computed_style *self);
// Whether both styles measure a text of the same font alike.
bool computed_style_measures_text_as(const struct computed_style *self, const struct computed_style *other);
uint8_t computed_style_decoration(const struct computed_style *self);
#if EXACT_TYPOGRAPHY
uint8_t computed_style_effective_decoration(const struct computed_style *self);
#endif
bool computed_style_typography_changes(const struct computed_style *self, const struct computed_style *other);
bool computed_style_finish_typography(struct computed_style *self, const struct computed_style *parent, enum layout_kind kind, struct core_fault *error);
// ---- engine/core/src/style_ir/value.rs ---------------------------------------------------------

// Lengths use 1/64 px and 10,000 basis points equal 100%.
bool calc_expr_evaluate(struct calc_expr self, int32_t basis, int32_t *out, struct core_fault *error);
// The value before it is held to 32 bits: no length and share overflow 64.
int64_t calc_expr_wide(struct calc_expr self, int32_t basis);
double value_font_share(float points, int32_t basis_points);
// An implied declaration that wins the cascade without supplying an alignment.
extern const struct value_style_value VALUE_STYLE_VALUE_UNSET_ALIGNMENT;
// `-exact-system` on a gap.
extern const struct value_style_value VALUE_STYLE_VALUE_SYSTEM_GAP;
// A pixel length, on the layout grid or between its lines.
bool value_style_value_is_pixels(struct value_style_value self);
struct u32_f64_pair_option value_style_value_math_input(struct value_style_value self);
bool value_style_value_length(struct value_style_value self, int32_t basis, struct i32_option *out, struct core_fault *error);
// ---- engine/core/src/style_ir/wire.rs ----------------------------------------------------------

// The scene identity of a closed border width or style, preserved at equal geometry.
struct u32_option value_style_value_edge_scalar(struct value_style_value self);
// ---- engine/core/src/table_work.rs -------------------------------------------------------------

void table_work_table_work_count(const struct table_work_table_work *self, void (*_add)(void *context, struct table_counters *), void *context);
// ---- engine/core/src/vm.rs ---------------------------------------------------------------------

bool vm_checked_divide(int64_t lhs, int64_t rhs, int64_t *out, struct core_fault *error);
bool vm_admission_require_supported(const struct vm_admission *self, struct slice *error);
void vm_admission_count(struct vm_admission *self, struct slice key, size_t count, bool supported);
// Record `count` uses of `key`, allocating only on the first sighting.
void vm_admission_count_str(struct vm_admission *self, struct slice key, size_t count, bool supported);
// Share the map insertion code across all specialized plan readers.
void vm_admission_set_count(struct slice_size_map *counts, struct slice key, size_t count);
size_t key_index_mix(unsigned __int128 k);
void key_index_grow(struct key_index *self);
struct u32_option key_index_lookup(const struct key_index *self, unsigned __int128 key);
// Return the dense index on a hit or the first vacant slot on a miss.
bool key_index_probe(const struct key_index *self, unsigned __int128 key, size_t mask, uint32_t *out, size_t *error);
struct u32_bool_pair key_index_insert(struct key_index *self, unsigned __int128 key);
struct key_table_u32_option_list key_table_u32_option_list_default(void);
struct key_table_u32_option_plan_code_bool_triple_list key_table_u32_option_plan_code_bool_triple_list_default(void);
struct key_table_type_kind_detail_pair_option key_table_type_kind_detail_pair_option_default(void);
struct key_table_bool key_table_bool_new(void);
struct key_table_size key_table_size_new(void);
struct key_table_u32_option_list key_table_u32_option_list_new(void);
struct key_table_u32_option_plan_code_bool_triple_list key_table_u32_option_plan_code_bool_triple_list_new(void);
struct key_table_type_kind_detail_pair_option key_table_type_kind_detail_pair_option_new(void);
struct u32_option_list_option key_table_u32_option_list_get(const struct key_table_u32_option_list *self, unsigned __int128 key);
struct u32_option_plan_code_bool_triple_list_option key_table_u32_option_plan_code_bool_triple_list_get(const struct key_table_u32_option_plan_code_bool_triple_list *self, unsigned __int128 key);
bool key_table_bool_by_index(const struct key_table_bool *self, uint32_t idx);
struct type_kind_detail_pair_option key_table_type_kind_detail_pair_option_by_index(const struct key_table_type_kind_detail_pair_option *self, uint32_t idx);
struct u32_option_list *key_table_u32_option_list_by_index_mut(struct key_table_u32_option_list *self, uint32_t idx);
struct u32_option_plan_code_bool_triple_list *key_table_u32_option_plan_code_bool_triple_list_by_index_mut(struct key_table_u32_option_plan_code_bool_triple_list *self, uint32_t idx);
struct type_kind_detail_pair_option *key_table_type_kind_detail_pair_option_by_index_mut(struct key_table_type_kind_detail_pair_option *self, uint32_t idx);
struct u32_bool_pair key_table_bool_get_or_insert_with(struct key_table_bool *self, unsigned __int128 key, bool (*value)(void *context), void *context);
struct u32_bool_pair key_table_u32_option_list_get_or_insert_with(struct key_table_u32_option_list *self, unsigned __int128 key, struct u32_option_list (*value)(void *context), void *context);
struct u32_bool_pair key_table_u32_option_plan_code_bool_triple_list_get_or_insert_with(struct key_table_u32_option_plan_code_bool_triple_list *self, unsigned __int128 key, struct u32_option_plan_code_bool_triple_list (*value)(void *context), void *context);
struct u32_bool_pair key_table_type_kind_detail_pair_option_get_or_insert_with(struct key_table_type_kind_detail_pair_option *self, unsigned __int128 key, struct type_kind_detail_pair_option (*value)(void *context), void *context);
struct u32_option_list_list key_table_u32_option_list_values(const struct key_table_u32_option_list *self);
void key_table_size_bump_pair(struct key_table_size *self, uint32_t hi, uint32_t lo);
struct u32_u32_size_triple_list key_table_size_iter_pairs(const struct key_table_size *self);
// ---- engine/core/src/vm/action.rs --------------------------------------------------------------

// The core's one NaN: quiet, with a clear sign and no payload, as the reference has one (LLP 1190
// C10). The processor and the compiler choose the bits of a NaN a step computes; a number is made
// this where it is retained or encoded, not by the step.
enum : uint64_t { ONE_NAN = 9221120237041090560ull };
// A number's bits as the core retains and encodes them.
uint64_t action_held_bits(double n);
// ---- engine/core/src/window.rs -----------------------------------------------------------------

const struct window_window *core_session_window(const struct core_session *self, struct slot_id root);
#endif
