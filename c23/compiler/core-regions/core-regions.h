// Contract text rows at a keyed scene parent.
#ifndef COMPILER_CORE_REGIONS_H
#define COMPILER_CORE_REGIONS_H
#include "../num/num.h"
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "../core-route/core-route.h"
#include "../core/core.h"
#include "../js-value/js-value.h"
#include "../core-eval/core-eval.h"

// How a node stands at a gate.
enum stand : uint8_t {
    // No node of the gate's.
    STAND_FREE,
    // The gate's node, its children rendered.
    STAND_OPEN,
    // The gate's node, its children held back.
    STAND_HELD,
};

struct ungated {
    char unused;
};

// The prefix includes the position of the site and its length-delimited key.
struct arm {
    uint32_t region;
    size_t branch;
    struct slice prefix;
    size_t subject_pc;
};

struct gated_list {
    // The list as the part's last render left it.
    struct siblings_leaves_plan_value *prior;
    struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option next;
};

struct gated_list_option {
    bool some;
    struct gated_list value;
};

struct gated_walk_ungated {
    struct forest *forest;
    const struct plan *p;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
    struct instances_instances_plan_value *live;
    struct ungated *gate;
    bool inside_panel;
    uint16_t depth;
    struct size_option first_branch;
    struct u32_option row_region;
    // The key length of the node whose children the walk appends, while a keyed region among
    // them, or in the conditions among them, can be kept. A node keeps one region, so the
    // children before its rows change only when the node renders again. The root holds a
    // region where the hook keeps the root's lists.
    struct size_option holder;
    // How many rows a list of the root has at least when the hook keeps it. The root keeps
    // each such list (`Sole::roots`).
    struct size_option least;
    // The list that fills the part being rendered, while only conditions enclose it.
    struct gated_list_option list;
};

enum direct_op_kind : uint8_t {
    DIRECT_OP_ITEM,
    DIRECT_OP_INDEX,
    DIRECT_OP_BOUND,
    DIRECT_OP_SLOT,
    DIRECT_OP_DERIVE,
    DIRECT_OP_PROP,
    DIRECT_OP_RESOURCE,
};
// A single-load expression evaluated directly without allocating an evaluator stack.
struct direct_op {
    enum direct_op_kind kind;
    union {
        uint16_t item;
        uint16_t index;
        uint16_t bound;
        uint32_t slot;
        uint32_t derive;
        uint32_t prop;
        struct {
            uint32_t first;
            enum resource_part second;
        } resource;
    };
};

enum exec_body_kind : uint8_t {
    EXEC_BODY_LITERAL,
    EXEC_BODY_DIRECT,
    EXEC_BODY_STEPS,
};
// An executable bytecode unit: a direct literal, a single-load fast path, or shared steps.
struct exec_body {
    enum exec_body_kind kind;
    union {
        struct plan_code literal;
        struct {
            struct direct_op first;
            struct u16_option second;
        } direct;
        struct core_eval_step_list steps;
    };
};

// A field of a row that code computes.
struct lists_bound {
    // Its place among the row's stored fields.
    size_t at;
    struct properties_field field;
    uint32_t binding;
    struct exec_body body;
    // The field before it reads the same expression, which is evaluated once.
    bool again;
    // The expression writes two pixel lengths of a `translate`, which can stay numbers.
    struct pixels_option pixels;
};

struct core_regions_region_u32 {
    uint32_t subject;
    struct u32_option key;
    // The subject is computed in place, where no slot or derive has refused a number that is
    // not finite: its NaNs are made the one NaN before its items are retained.
    bool computed;
};

struct exec_body_option {
    bool some;
    struct exec_body value;
};

struct core_regions_region {
    struct exec_body subject;
    struct exec_body_option key;
    // The subject is computed in place, where no slot or derive has refused a number that is
    // not finite: its NaNs are made the one NaN before its items are retained.
    bool computed;
};

struct window_read;
struct core_regions_item {
    struct u32_option region;
    const struct plan_value *value;
    struct size_option index;
    struct core_eval_scope *outer;
    struct instances_context_plan_value context;
    struct u32_plan_value_map initializing;
    bool track_owned;
    bool forward_siblings;
    void (*track)(void *context, struct window_read);
    void *track_context;
    struct cache_shared shared;
};

struct exec_body_list {
    struct exec_body *at;
    uint32_t count, room;
};

enum props_kind : uint8_t {
    PROPS_CAPTURED,
    PROPS_LAZY,
};
struct props {
    enum props_kind kind;
    union {
        struct plan_value_list captured;
        struct {
            struct exec_body_list args;
            struct plan_value_size_set_pair_option_list cache;
        } lazy;
    };
};

// Lexical frame of one mounted `component_uses` occurrence (`LLP 1243.002` D2): anchors
// `cut(Some(carrier_region))` to depth 0, resolves `def.props` placeholders from the captured
// prop values (or by lazily evaluating caller argument expressions in `outer`), and resolves
// def-local slots from `context` (or `initializing` during first-render slot init).
struct component_frame {
    uint32_t carrier_region;
    uint32_t props_start;
    struct props props;
    struct instances_context_plan_value context;
    struct u32_plan_value_map initializing;
    struct core_eval_scope *outer;
    bool track_owned;
    bool forward_siblings;
    struct cache_shared shared;
};

// The bytes every row of one candidate materializes, together.
struct core_regions_budget {
    size_t value;
};

struct core_regions_run {
    struct core_eval_scratch scratch;
    struct plan_value_size_set_pair_option_list props;
    struct plan_value_list args;
    struct core_regions_budget budget;
    struct sole *hook;
};

// A key's evaluation in its item's frame, noting whether it read anything but its own item and
// index: a key that did not is a function of them alone.
struct own {
    struct core_regions_item frame;
    bool beyond;
};

// Keep the changed keys together so duplicate counts can borrow their text. A kept prefix already
// contains the occurrence numbers for its repeated keys.
struct core_regions_keys {
    struct slice text;
    struct size_list ends;
};

struct body_cache {
    struct u32_u32_pair_core_eval_step_list_map by_span;
    struct u64_u32_u32_pair_map by_hash;
    struct u32_u32_pair_u64_pair_list order;
    size_t steps;
};

struct mounted_bodies {
    bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error);
    struct body_cache cache;
};

struct mounted_sites {
    struct scene_names_names names;
    struct paged_column_u32_str_id_option_pair nodes;
    struct mounted_bodies arguments;
};

enum event_error_kind : uint8_t {
    EVENT_ERROR_UNKNOWN_TARGET,
    EVENT_ERROR_MISSING_HANDLER,
    EVENT_ERROR_CONTROL_PAYLOAD,
    EVENT_ERROR_VIEW_PAYLOAD,
    EVENT_ERROR_ARGUMENT,
};
struct event_error {
    enum event_error_kind kind;
    union {
        struct slot_id unknown_target;
        enum event_kind missing_handler;
        struct slice control_payload;
        struct slice view_payload;
        struct trap argument;
    };
};

struct component_scope_list {
    struct component_scope *at;
    uint32_t count, room;
};

struct template_template {
    struct topology tree;
    struct component_scope_list scopes;
    bool (*unread)(struct bindings_row);
    bool (*resolver)(void *context, const struct plan *, uint32_t, struct properties_field_u32_pair_list *, enum layout_kind *out, struct slice *error);
    void *resolver_context;
};

struct plan_code_exec_body_pair_list {
    struct plan_code_exec_body_pair *at;
    uint32_t count, room;
};

struct step_arena {
    bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error);
    struct plan_code_exec_body_pair_list bodies;
    struct u32_u32_pair_u32_map by_span;
    struct u64_u32_map by_hash;
};

struct core_regions_region_u32_list {
    struct core_regions_region_u32 *at;
    uint32_t count, room;
};

// Sparse `u32`-keyed store backed by `Paged` indices and a dense vector.
struct tree_sparse_core_regions_region_u32 {
    struct tree_paged_u32 index;
    struct core_regions_region_u32_list entries;
};

struct components_call_shared_list {
    struct components_call **at;
    uint32_t count, room;
};

// Sparse `u32`-keyed store backed by `Paged` indices and a dense vector.
struct tree_sparse_components_call_shared {
    struct tree_paged_u32 index;
    struct components_call_shared_list entries;
};

struct arm_flags {
    uint64_t first;
    struct u64_list rest;
};

struct forest {
    struct topology tree;
    struct u32_option root_rows_region;
    bool (*resolver)(void *context, const struct plan *, uint32_t, struct properties_field_u32_pair_list *, enum layout_kind *out, struct slice *error);
    void *resolver_context;
    struct step_arena bodies;
    struct tree_declarations_u32 nodes;
    struct tree_sparse_core_regions_region_u32 regions;
    struct u32_size_pair_bool_map_box_option selectors;
    struct u32_list scopes;
    struct tree_sparse_components_call_shared calls;
    struct u32_u32_pair_list initializers;
    struct arm_flags arms;
    bool (*unread)(struct bindings_row);
};

// An occurrence of a keyed region: its identity among the region's keys, its item, the bytes its
// key charges to the render's budget, and whether its key read nothing but its item and index.
struct template_keyed {
    struct slice identity;
    struct plan_value key;
    struct plan_value item;
    size_t bytes;
    bool own;
};

// The inputs shared by each link that renders one keyed row.
struct template_occurrence {
    const struct plan *plan;
    struct u32_slice_instances_context_plan_value_ref_triple at;
    uint16_t depth;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
    const struct template_keyed *keyed;
    size_t index;
    // The bytes that a whole render charged before the occurrence. They share its limit.
    size_t charged;
};

// What an earlier render kept of a keyed region's occurrences, by index.
struct template_kept {
    void *self;
    // The identity kept at `index`, when it was given the same `key`.
    struct slice_option (*identity)(void *, size_t, const struct plan_value *);
    // The bytes of the key kept at `index`, when `item` is the item kept there, one
    // allocation, under a key that read nothing but its item and index: that key and its
    // identity stand without running it.
    struct size_option (*stands)(void *, size_t, const struct plan_value *);
    // The identity kept at `index`, which an earlier answer named.
    struct slice (*at)(void *, size_t);
    // Distinct kept rows suitable for structural matching. An append preserves every
    // position, including for bodies that read the index.
    struct size_option (*unique_len)(void *, bool);
    // The old index of `identity` among the kept occurrences, if present.
    struct size_option (*identity_index)(void *, struct slice);
    // The bytes that the render charged before the keys. They share its limit.
    size_t (*charged)(void *);
};

// No earlier render: every key runs, after the bytes that the render charged before them.
struct template_fresh {
    size_t value;
};

struct size_template_keyed_pair_list {
    struct size_template_keyed_pair *at;
    uint32_t count, room;
};

// A keyed region's occurrences: `len` items, and each whose key ran, by index; every other index
// holds the occurrence kept there, whose key and identity stand. When `runs` is `Some`, each
// `(old_start, new_start, count)` names a contiguous run of surviving occurrences whose keys
// depend only on their items.
struct occurrences {
    size_t len;
    struct size_template_keyed_pair_list keyed;
    struct size_size_size_triple_list_option runs;
};

struct scope_path {
    const struct template_link *chain;
    const struct slot_link *call;
};

// A fill restores the caller's bindings and the enclosing items a list window will replay when it
// scrolls (LLP 1243.002 D2).
struct slot_link {
    uint32_t def;
    uint32_t use_id;
    struct u32_option slot_arm;
    const struct instances_context_plan_value *context;
    struct scope_path caller;
};

// The frame of an enclosing arm: its region, item, index and lexical context.
struct enclosing {
    uint32_t region;
    struct plan_value_option value;
    struct size_option index;
    struct instances_context_plan_value context;
    // A lazy argument runs only when a re-entered row reads the prop.
    struct components_call *lazy;
};

// The enclosing frames as a render descends, innermost first.
struct template_link {
    struct enclosing frame;
    const struct template_link *up;
};

struct slot_link_option {
    bool some;
    struct slot_link value;
};

struct component_link {
    struct template_link frame;
    struct slot_link_option call;
};

struct component_call {
    struct schedule_group body;
    struct slice path;
    struct component_frame frame;
    struct component_link link;
    bool can_split;
};

// Restores a caller's `Context` while delegating global/root reads to `base` when rendering a
// `slot` fill inside a framed component body (`LLP 1243.002` D1/D2).
struct caller_scope {
    const struct instances_context_plan_value *context;
    struct core_eval_scope *base;
    bool track_owned;
};

struct enclosing_list {
    struct enclosing *at;
    uint32_t count, room;
};

// A keyed region whose rows stand among a node's children, met inside an occurrence: its region,
// the path of its site, its enclosing frames from the outermost, and its context.
struct sole_site {
    uint32_t region;
    // Levels below the interval parent, including the node holding these rows.
    uint16_t depth;
    struct slice node;
    // How many of the node's children stand before the rows.
    uint32_t before;
    // The bytes that the enclosing render charged before the rows.
    size_t charged;
    struct slice path;
    struct enclosing_list frames;
    struct instances_context_plan_value context;
    struct u32_option call;
};

struct row_style_option;
// Renders a keyed region among a node's children, so that its caller can keep it: its rows and
// the bytes they charge. A window is its node's only content.
struct sole {
    void *self;
    // A window has its own renderer. Ordinary rows stay with a parent that supplies a panel
    // gate or a component scope.
    bool (*keeps)(void *, const struct plan *, uint32_t, bool);
    // Whether the rows of a region it keeps can stand beside other children of their node.
    bool (*beside)(void *, uint32_t);
    // How many rows the least of the root's own lists has whose rows it keeps, where it keeps
    // those. Each is a site among the root's siblings.
    struct size_option (*roots)(void *);
    bool (*tracks_owned)(void *);
    // A window can check bindings that read cells in the row frame before rendering its
    // children.
    struct row_style_option *(*row_style)(void *, uint32_t);
    // A window row can read an enclosing item directly through the fill's caller.
    void (*entered_fill)(void *);
    bool (*keeps_window)(void *, uint32_t);
    void (*begin)(void *);
    // Charge the enclosing traversal before it evaluates the next site.
    bool (*charge_outer)(void *, const struct plan *, size_t, struct trap *error);
    void (*release_outer)(void *, size_t);
    size_t (*outer_bytes)(void *);
    bool (*retain)(void *, struct slice, size_t);
    void (*panel_facts)(void *, struct any);
    bool (*collects_panel_facts)(void *);
    // The panel facts of the rows of the window at the node `node`, as this render leaves
    // them; none where the hook keeps no windows.
    struct any_list_option (*window_facts)(void *, struct slice);
    bool (*selects_panels)(void *);
    bool (*render)(void *, struct forest *, struct sole_site, const struct plan *, struct core_eval_scope *, struct slice_u32_plan_value_map_map, struct instances_instances_plan_value *, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
};

enum window_read_kind : uint8_t {
    WINDOW_READ_PROP,
    WINDOW_READ_ENCLOSING,
};
// Inputs supplied by a window's caller outside the ordinary cell subscriptions.
struct window_read {
    enum window_read_kind kind;
    union {
        uint32_t prop;
    };
};

struct exec_body_plan_value_pair_list {
    struct exec_body_plan_value_pair *at;
    uint32_t count, room;
};

// Reactive bindings and conditions of a window row, before theme resolution.
struct row_style {
    struct exec_body_plan_value_pair_list checks;
    struct size_set reads;
};

// One occurrence rendered on its own.
struct rendered {
    // Only meaningful for a wrapper with a single conditional child.
    bool first_else;
    struct core_tree_node_plan_value_list nodes;
    struct size_set reads;
    size_t bytes;
};

// The frame holds the component's values. Only the outlet needs its caller's children.
struct component_scope {
    bool captured;
    struct u32_option slot_arm;
};

// Lowered once per visited call site and shared by the frames a window keeps.
struct components_call {
    struct component_scope scope;
    uint32_t start;
    struct exec_body_list args;
};

struct properties_field_u32_exec_body_option_triple_list {
    struct properties_field_u32_exec_body_option_triple *at;
    uint32_t count, room;
};

struct leaves_styles {
    uint32_t region;
    struct properties_field_u32_exec_body_option_triple_list fields;
    struct size_list dynamic;
    struct core_eval_scratch scratch;
};

struct u32_exec_body_pair {
    uint32_t first;
    struct exec_body second;
};

// A text expression whose sibling fields depend only on the item and its index.
struct retained_label {
    uint32_t region;
    uint32_t declaration;
    struct properties_field_list fields;
    struct u32_exec_body_pair text;
    struct core_eval_scratch scratch;
};

struct empty_guard {
    uint32_t region;
    struct exec_body subject;
    struct core_eval_scratch scratch;
    struct size_set reads;
};

// One dynamic host-style binding inside a `LeafBindingPlan`.
struct leaf_binding {
    // Position of this binding in the row's stored `Instances::fields` slice.
    size_t field_index;
    struct properties_field field;
    // True when `Forest::append` reuses the immediately preceding binding's value without
    // re-evaluating or charging `budget` again.
    bool reuses_previous;
};

struct leaf_binding_list {
    struct leaf_binding *at;
    uint32_t count, room;
};

struct u32_exec_body_pair_list {
    struct u32_exec_body_pair *at;
    uint32_t count, room;
};

// Pre-validated dynamic host-style bindings for a leaf declaration inside a keyed region.
struct leaf_binding_plan {
    struct u32_list branch_regions;
    size_t stored_len;
    size_t primary_count;
    struct leaf_binding_list bindings;
    struct u32_exec_body_pair_list primary_bodies;
};

struct selectors_deferred {
    struct u32_set defs;
    struct u32_list entered;
    struct u32_list cold;
    struct plan_code_u32_option_pair_list args;
};

enum action_fault_u32_event_error_trap_kind : uint8_t {
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARITY,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_STRING_TOO_LONG,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_CLOCK,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_CLOCK_OUT_OF_RANGE,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_TASK_INTERVAL,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER,
    ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED,
};
struct action_fault_u32_event_error_trap {
    enum action_fault_u32_event_error_trap_kind kind;
    union {
        uint32_t unknown_action;
        struct event_error event;
        struct trap trap;
        struct core_verdict core;
        struct {
            uint32_t binding;
        } malformed_style;
        struct {
            struct slice action;
            size_t expected;
            size_t actual;
        } arity;
        struct {
            struct slice action;
            struct slice param;
        } argument_type;
        struct {
            struct slice name;
        } non_finite_value;
        // A derive evaluated to a number that is not finite; the state boundary refuses
        // it.
        struct {
            struct slice name;
        } non_finite_derive;
        struct {
            struct slice slot;
        } slot_type;
        struct {
            struct slice name;
        } string_too_long;
    };
};

struct template_keyed_list {
    struct template_keyed *at;
    uint32_t count, room;
};

struct size_template_keyed_pair {
    size_t first;
    struct template_keyed second;
};

struct size_row_style_shared_pair {
    size_t first;
    struct row_style *second;
};

struct size_row_style_shared_pair_option {
    bool some;
    struct size_row_style_shared_pair value;
};

struct exec_body_plan_value_pair {
    struct exec_body first;
    struct plan_value second;
};

struct row_style_option {
    bool some;
    struct row_style value;
};

struct plan_code_exec_body_pair {
    struct plan_code first;
    struct exec_body second;
};

struct occurrences_option {
    bool some;
    struct occurrences value;
};

struct slot_id_sole_site_pair_list {
    struct slot_id_sole_site_pair *at;
    uint32_t count, room;
};

struct slot_id_sole_site_pair {
    struct slot_id first;
    struct sole_site second;
};

struct sole_site_option {
    bool some;
    struct sole_site value;
};

struct lists_bound_list {
    struct lists_bound *at;
    uint32_t count, room;
};

struct lists_bound_list_option {
    bool some;
    struct lists_bound_list value;
};

struct u32_slice_scope_path_triple {
    uint32_t first;
    struct slice second;
    struct scope_path third;
};

struct properties_field_u32_exec_body_option_triple {
    struct properties_field first;
    uint32_t second;
    struct exec_body_option third;
};

struct size_template_keyed_pair_list_option {
    bool some;
    struct size_template_keyed_pair_list value;
};

struct empty_guard_option {
    bool some;
    struct empty_guard value;
};

struct leaves_styles_option {
    bool some;
    struct leaves_styles value;
};

struct leaf_binding_plan_option {
    bool some;
    struct leaf_binding_plan value;
};

struct retained_label_option {
    bool some;
    struct retained_label value;
};

struct instances_context_plan_value_ref_u32_scope_path_triple {
    const struct instances_context_plan_value *first;
    uint32_t second;
    struct scope_path third;
};

struct instances_context_plan_value_ref_u32_scope_path_triple_option {
    bool some;
    struct instances_context_plan_value_ref_u32_scope_path_triple value;
};

struct action_fault_u32_event_error_trap_option {
    bool some;
    struct action_fault_u32_event_error_trap value;
};

struct sole_site_list {
    struct sole_site *at;
    uint32_t count, room;
};

struct sole_site_list_option {
    bool some;
    struct sole_site_list value;
};

struct occurrences_size_set_pair {
    struct occurrences first;
    struct size_set second;
};

struct u32_option_action_fault_u32_event_error_trap_pair {
    struct u32_option first;
    struct action_fault_u32_event_error_trap second;
};

struct u32_option_action_fault_u32_event_error_trap_pair_option {
    bool some;
    struct u32_option_action_fault_u32_event_error_trap_pair value;
};

struct u32_leaf_binding_plan_pair_list {
    struct u32_leaf_binding_plan_pair *at;
    uint32_t count, room;
};

struct u32_leaf_binding_plan_pair {
    uint32_t first;
    struct leaf_binding_plan second;
};

struct u32_list_action_fault_u32_event_error_trap_option_pair {
    struct u32_list first;
    struct action_fault_u32_event_error_trap_option second;
};

struct unit_action_fault_u32_event_error_trap_result {
    bool ok;
    union {
        struct action_fault_u32_event_error_trap error;
    };
};

struct u32_list_action_fault_u32_event_error_trap_result {
    bool ok;
    union {
        struct u32_list value;
        struct action_fault_u32_event_error_trap error;
    };
};

struct u32_u32_list_action_fault_u32_event_error_trap_result_pair {
    uint32_t first;
    struct u32_list_action_fault_u32_event_error_trap_result second;
};

struct u32_action_fault_u32_event_error_trap_result {
    bool ok;
    union {
        uint32_t value;
        struct action_fault_u32_event_error_trap error;
    };
};

struct u32_action_fault_u32_event_error_trap_result_option {
    bool some;
    struct u32_action_fault_u32_event_error_trap_result value;
};

struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option {
    bool some;
    struct u32_u32_list_action_fault_u32_event_error_trap_result_pair value;
};

#include "support.h"
#include "debug.h"

// ---- engine/core/src/keyed/tree.rs -------------------------------------------------------------

struct tree_sparse_components_call_shared tree_sparse_components_call_shared_default(void);
struct tree_sparse_core_regions_region_u32 tree_sparse_core_regions_region_u32_default(void);
bool tree_sparse_components_call_shared_get_or_try_insert_trap(struct tree_sparse_components_call_shared *self, uint32_t id, bool (*read)(void *context, struct components_call **out, struct trap *error), void *context, struct components_call **out, struct trap *error);
bool tree_sparse_core_regions_region_u32_get_or_try_insert_trap(struct tree_sparse_core_regions_region_u32 *self, uint32_t id, bool (*read)(void *context, struct core_regions_region_u32 *out, struct trap *error), void *context, const struct core_regions_region_u32 **out, struct trap *error);
void tree_sparse_components_call_shared_insert(struct tree_sparse_components_call_shared *self, uint32_t id, struct components_call *val);
void tree_sparse_core_regions_region_u32_insert(struct tree_sparse_core_regions_region_u32 *self, uint32_t id, struct core_regions_region_u32 val);
// ---- engine/core/src/vm/action.rs --------------------------------------------------------------

struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_argument(enum value_error err, struct slice action, struct slice name);
struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_write(enum value_error err, struct slice name);
struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_boundary(enum value_error err, struct slice name, struct action_fault_u32_event_error_trap (*wrong_type)(void *context), void *context);
// ---- engine/core-regions/src/gated.rs ----------------------------------------------------------

bool ungated_reuse_fields(const struct ungated *self);
bool ungated_beside(const struct ungated *self);
enum stand ungated_holds(struct ungated *self, uint32_t arg1, struct slice arg2, const struct instances_instances_plan_value *arg3, struct slice_u32_plan_value_map_map arg4, struct instances_instances_plan_value *arg5);
// A whole render, as `Forest::render`, through `gate`.
bool gated_render_ungated(struct forest *forest, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct ungated *gate, struct sole *hook, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error);
// One occurrence of the keyed region `region`, as `Forest::occurrence` renders it, through
// `gate`. A nested row renders with the panel or component it belongs to.
bool gated_occurrence_ungated(struct forest *forest, const struct template_occurrence *row, struct core_eval_scope *scope, struct instances_instances_plan_value *live, struct ungated *gate, struct sole *hook, struct rendered *out, struct trap *error);
bool gated_binding_value(struct plan_value_trap_result result, bool text, size_t pc, struct plan_value_option *out, struct trap *error);
bool gated_walk_ungated_descend(struct gated_walk_ungated *self, bool clear_row, bool (*f)(void *context, struct gated_walk_ungated *, struct trap *error), void *context, struct trap *error);
// One branch of a region at `path`, keyed `key`, in its frame: the arm's state and its nodes,
// appended to `rows`.
bool gated_walk_ungated_arm(struct gated_walk_ungated *self, struct arm at, struct core_regions_item *frame, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct trap *error);
bool gated_walk_ungated_node(struct gated_walk_ungated *self, uint32_t declaration, struct slice path, struct core_eval_scope *scope, struct core_regions_run *run, struct core_tree_node_plan_value *out, struct trap *error);
bool gated_walk_ungated_emit_node(struct gated_walk_ungated *self, uint32_t id, struct slice path, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct trap *error);
// Render the keyed region at `path` through the hook that keeps its rows, or return the path
// where they render with their node, and the subject where it is known.
bool gated_walk_ungated_keep(struct gated_walk_ungated *self, struct u32_slice_bool_triple arg1, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct slice_plan_value_option_pair_option *out, struct trap *error);
bool gated_walk_ungated_append(struct gated_walk_ungated *self, struct schedule_group_slice_pair arg1, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct trap *error);
// ---- engine/core-regions/src/gated_lists.rs ----------------------------------------------------

// `None` when a row binds anything but styles.
bool lists_bound(struct forest *forest, const struct plan *p, uint32_t region, struct lists_bound_list_option *out, struct trap *error);
// Whether the field holds the pixels of a `translate`, or another part of one.
struct bool_option lists_translate(struct properties_field field);
// Start the part at `position`, which a list can fill.
void gated_walk_ungated_enter(struct gated_walk_ungated *self, struct core_eval_scope *scope, size_t position);
// Whether a refresh can update the rows of one of the root's lists in place. The hook that keeps
// rows would render each again.
bool gated_walk_ungated_refreshes(struct gated_walk_ungated *self, uint32_t region, const struct core_regions_run *run);
// Whether a list of plain leaves fills the part being rendered.
bool gated_walk_ungated_leaves(struct gated_walk_ungated *self, uint32_t region, const struct core_regions_run *run);
// Evaluate the rows' bound fields if `items` keep the keys of the last render. A `false` leaves
// the ordinary render to report a refusal or an exceeded budget. A `translate` of two pixel
// lengths stays a record of them, and charges the most bytes its text could take.
bool gated_walk_ungated_refresh(struct gated_walk_ungated *self, uint32_t region, const struct core_regions_region *exec, struct slice path, const struct plan_value *list, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_regions_run *run, bool *out, struct trap *error);
// Keep a list that was rendered whole, so that the next turn can refresh it.
void gated_walk_ungated_hold(struct gated_walk_ungated *self, uint32_t region, struct slice path, struct plan_value list, size_t spent, struct core_tree_node_plan_value_list rows);
// ---- engine/core-regions/src/lib.rs ------------------------------------------------------------

bool core_regions_read_slot(const struct instances_context_plan_value *context, struct core_eval_scope *outer, bool track_owned, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
struct core_regions_item core_regions_item_inputs(const struct instances_context_plan_value *context, struct core_eval_scope *outer, void (*track)(void *context, struct window_read), void *track_context);
struct core_regions_item core_regions_item_row(struct core_eval_scope *outer, struct u32_option region, const struct plan_value *value, size_t index);
struct core_regions_item core_regions_item_branch(struct core_eval_scope *outer, struct u32_option region, const struct plan_value *value);
// The region whose at-read derives this frame holds.
struct u32_option core_regions_item_owner(const struct core_regions_item *self);
bool core_regions_item_component_prop(struct core_regions_item *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
struct shareable *core_regions_item_shareable(const struct core_regions_item *self);
struct cache_shared *core_regions_item_values(struct core_regions_item *self, struct u32_option region);
bool core_regions_item_slot(struct core_regions_item *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_derive(struct core_regions_item *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_resource(struct core_regions_item *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_mutation(struct core_regions_item *self, size_t id, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_resource_failure(struct core_regions_item *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_mutation_failure(struct core_regions_item *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
struct f64_option core_regions_item_clock(struct core_regions_item *self);
struct core_route_routes *core_regions_item_routes(const struct core_regions_item *self);
void core_regions_item_refuse(struct core_regions_item *self, struct slice intent, struct slice message);
struct size_set *core_regions_item_reads(struct core_regions_item *self);
struct core_eval_step_list_option core_regions_item_executable(const struct core_regions_item *self, uint32_t id);
struct bindings_source_plan_value_list_size_plan_value_map_pair_option core_regions_item_slot_changes(const struct core_regions_item *self);
struct siblings_plan_value_mut_size_set_mut_pair_option core_regions_item_siblings(struct core_regions_item *self);
struct u16_option core_regions_item_cut(const struct core_regions_item *self, struct u32_option region);
bool core_regions_item_bound(const struct core_regions_item *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_item(const struct core_regions_item *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_item_index(const struct core_regions_item *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
// A cached argument or a kept row records its own reads and contributes them to its caller.
struct size_set core_regions_finish_reads(struct core_eval_scope *scope, struct size_set_option prior);
// Every use of the def has this region. The nearest frame is the reader's own, because a
// component cannot contain itself.
struct u32_option component_frame_owner(const struct component_frame *self);
bool core_regions_caller_depth(uint16_t depth, size_t pc, uint16_t *out, struct trap *error);
bool component_frame_component_prop(struct component_frame *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
struct shareable *component_frame_shareable(const struct component_frame *self);
struct cache_shared *component_frame_values(struct component_frame *self, struct u32_option region);
bool component_frame_slot(struct component_frame *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_derive(struct component_frame *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_resource(struct component_frame *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_mutation(struct component_frame *self, size_t id, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_resource_failure(struct component_frame *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_mutation_failure(struct component_frame *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
struct f64_option component_frame_clock(struct component_frame *self);
struct core_route_routes *component_frame_routes(const struct component_frame *self);
void component_frame_refuse(struct component_frame *self, struct slice intent, struct slice message);
struct size_set *component_frame_reads(struct component_frame *self);
struct core_eval_step_list_option component_frame_executable(const struct component_frame *self, uint32_t id);
struct bindings_source_plan_value_list_size_plan_value_map_pair_option component_frame_slot_changes(const struct component_frame *self);
struct siblings_plan_value_mut_size_set_mut_pair_option component_frame_siblings(struct component_frame *self);
struct u16_option component_frame_cut(const struct component_frame *self, struct u32_option region);
bool component_frame_bound(const struct component_frame *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_item(const struct component_frame *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool component_frame_index(const struct component_frame *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool core_regions_budget_charge_pc(struct core_regions_budget *self, size_t bytes, size_t pc, struct trap *error);
struct core_regions_run core_regions_run_new(struct sole *hook);
struct size_size_size_triple core_regions_run_usage(const struct core_regions_run *self, size_t rows);
bool core_regions_run_charge(struct core_regions_run *self, const struct plan *p, size_t bytes, size_t pc, struct trap *error);
struct caller_scope core_regions_run_caller(const struct core_regions_run *self, const struct instances_context_plan_value *context, struct core_eval_scope *base);
bool core_regions_run_evaluate(struct core_regions_run *self, const struct exec_body *body, const struct plan *p, struct core_eval_scope *scope, struct u32_option row, struct plan_value *out, struct trap *error);
bool core_regions_run_reuse(struct core_regions_run *self, struct core_eval_scope *scope, size_t position, struct slice path, size_t rows, bool guard_unchanged);
void core_regions_run_finish(const struct core_regions_run *self, struct core_eval_scope *scope, size_t position, size_t rows, bool first_else);
// The subject as its items and payload are retained (LLP 1190 C10).
bool core_regions_region_subject(const struct core_regions_region *self, const struct plan *p, struct core_eval_scope *scope, struct core_eval_scratch *scratch, struct plan_value *out, struct trap *error);
bool core_regions_region_visit(const struct core_regions_region *self, const struct plan *p, struct core_eval_scope *scope, struct u32_slice_u32_option_plan_value_option_tuple arg3, struct core_regions_run *run, bool (*emit)(void *context, size_t, struct slice, struct core_regions_item *, struct core_regions_run *, struct trap *error), void *context, struct trap *error);
// An item's key, with the bytes it charges.
bool core_regions_region_raw(const struct core_regions_region *self, const struct exec_body *key, const struct plan *p, struct core_eval_scope *frame, struct core_eval_scratch *scratch, struct core_regions_budget *budget, struct plan_value_size_pair *out, struct trap *error);
// Evaluate `occurrences` for a keyed region, emitting `runs: Some(...)` for pure end-only
// appends, prepends, or end-trims when every kept key is unique and depends only on its item.
// Falls back to the full `keys` walk on any duplicate or general edit.
bool core_regions_region_occurrences_with_runs(const struct core_regions_region *self, const struct plan *p, struct core_eval_scope *scope, uint32_t region, struct template_kept *kept, struct occurrences *out, struct trap *error);
bool core_regions_region_end_keys(const struct core_regions_region *self, struct plan_value_list slice, const struct exec_body *key, const struct plan *p, struct core_eval_scope *scope, uint32_t region, struct template_kept *kept, size_t start_index, struct core_regions_budget *budget, struct size_template_keyed_pair_list_option *out, struct trap *error);
void own_outside(struct own *self);
bool own_derive(struct own *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool own_resource(struct own *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
bool own_mutation(struct own *self, size_t id, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool own_resource_failure(struct own *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
bool own_mutation_failure(struct own *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
struct f64_option own_clock(struct own *self);
struct core_route_routes *own_routes(struct own *self);
void own_refuse(struct own *self, struct slice intent, struct slice message);
struct size_set *own_reads(struct own *self);
struct core_eval_step_list_option own_executable(struct own *self, uint32_t id);
struct bindings_source_plan_value_list_size_plan_value_map_pair_option own_slot_changes(struct own *self);
bool own_component_prop(struct own *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
bool own_slot(struct own *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool own_store(struct own *self, uint32_t slot, struct plan_value value, size_t pc, struct trap *error);
bool own_demand(struct own *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
bool own_send(struct own *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
bool own_param(struct own *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
bool own_bound(struct own *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
struct u16_option own_cut(struct own *self, struct u32_option region);
struct shareable *own_shareable(struct own *self);
struct cache_shared *own_values(struct own *self, struct u32_option region);
bool own_index(struct own *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool own_item(struct own *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
// The same typed identity indexes a row at render time and locates it on reveal.
struct slice_option core_regions_key_identity(const struct plan_value *raw);
bool core_regions_typed(size_t pc, const struct plan_value *raw, struct slice *out, struct trap *error);
bool core_regions_keys_push(struct core_regions_keys *self, size_t pc, const struct plan_value *value, struct trap *error);
struct slice_list core_regions_keys_numbered(const struct core_regions_keys *self, struct template_kept *kept, size_t prefix);
// ---- engine/core-regions/src/mounted.rs --------------------------------------------------------

enum : size_t { BODY_CACHE_LIMIT = 256 };
enum : size_t { BODY_CACHE_STEP_LIMIT = 4096 };
uint64_t mounted_body_hash(struct u8_list bytes);
struct mounted_bodies mounted_bodies_new(bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error));
bool mounted_bodies_resolve(struct mounted_bodies *self, const struct plan *plan, struct plan_code code, struct core_eval_step_list *out, struct slice *error);
bool mounted_sites_new(const struct plan *_p, bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct mounted_sites *out, struct slice *error);
bool mounted_sites_mount(struct mounted_sites *self, const struct plan *plan, struct slot_id id, uint32_t row, struct str_id_option control, struct core_fault *error);
struct u32_option mounted_sites_node(struct mounted_sites *self, struct slot_id id);
bool mounted_sites_handler(struct mounted_sites *self, const struct plan *p, struct slot_id target, struct u32_option occurrence, enum event_kind kind, struct handlers_row *out, struct event_error *error);
bool mounted_sites_invocation(struct mounted_sites *self, const struct plan *p, struct slot_id target, struct u32_option occurrence, enum event_kind kind, struct plan_value_option payload, struct core_eval_scope *scope, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct u32_plan_value_list_pair *out, struct event_error *error);
// ---- engine/core-regions/src/template.rs -------------------------------------------------------

enum : uint64_t { ARM_FLAGS_CHECKED = 2 };
enum : size_t { ARM_FLAGS_BITS = 4 };
uint64_t *arm_flags_word(struct arm_flags *self, size_t arm);
bool arm_flags_has(struct arm_flags *self, size_t arm, uint64_t flag);
bool arm_flags_mark(struct arm_flags *self, size_t arm, uint64_t flag);
struct slice_option template_fresh_identity(const struct template_fresh *self, size_t arg1, const struct plan_value *arg2);
struct size_option template_fresh_stands(const struct template_fresh *self, size_t arg1, const struct plan_value *arg2);
struct slice template_fresh_at(const struct template_fresh *self, size_t arg1);
size_t template_fresh_charged(const struct template_fresh *self);
struct scope_path scope_path_enter(const struct component_link *link);
struct instances_context_plan_value_ref_u32_scope_path_triple_option scope_path_fill(struct scope_path self, uint32_t def, struct sole *hook);
struct sole_site scope_path_site(struct scope_path self, uint32_t region, struct slice_slice_u32_size_tuple arg2, const struct instances_context_plan_value *context, uint16_t depth);
bool caller_scope_component_prop(struct caller_scope *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
bool caller_scope_slot(struct caller_scope *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_derive(struct caller_scope *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_resource(struct caller_scope *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_mutation(struct caller_scope *self, size_t id, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_resource_failure(struct caller_scope *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_mutation_failure(struct caller_scope *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
struct f64_option caller_scope_clock(struct caller_scope *self);
struct core_route_routes *caller_scope_routes(const struct caller_scope *self);
void caller_scope_refuse(struct caller_scope *self, struct slice intent, struct slice message);
struct size_set *caller_scope_reads(struct caller_scope *self);
struct core_eval_step_list_option caller_scope_executable(const struct caller_scope *self, uint32_t id);
struct bindings_source_plan_value_list_size_plan_value_map_pair_option caller_scope_slot_changes(const struct caller_scope *self);
struct shareable *caller_scope_shareable(const struct caller_scope *self);
struct cache_shared *caller_scope_values(struct caller_scope *self, struct u32_option region);
struct u16_option caller_scope_cut(const struct caller_scope *self, struct u32_option region);
bool caller_scope_bound(const struct caller_scope *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_item(const struct caller_scope *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool caller_scope_index(const struct caller_scope *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
struct sole_site sole_site_root(uint32_t region);
bool sole_site_literal_argument(const struct sole_site *self, const struct plan *p, uint32_t derive);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_occurrences_trap_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out, struct trap *error), void *context, struct occurrences *out, struct trap *error);
// Observe reads that cross the window boundary without adding a lexical frame.
bool template_window_inputs_bool(const struct instances_context_plan_value *context, struct core_eval_scope *scope, void (*record)(void *context, struct window_read), void *record_context, bool (*f)(void *context, struct core_eval_scope *), void *f_context);
// Observe reads that cross the window boundary without adding a lexical frame.
bool template_window_inputs_occurrences_trap_result(const struct instances_context_plan_value *context, struct core_eval_scope *scope, void (*record)(void *context, struct window_read), void *record_context, bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out, struct trap *error), void *f_context, struct occurrences *out, struct trap *error);
// Observe reads that cross the window boundary without adding a lexical frame.
bool template_window_inputs_rendered_trap_result(const struct instances_context_plan_value *context, struct core_eval_scope *scope, void (*record)(void *context, struct window_read), void *record_context, bool (*f)(void *context, struct core_eval_scope *, struct rendered *out, struct trap *error), void *f_context, struct rendered *out, struct trap *error);
// Observe reads that cross the window boundary without adding a lexical frame.
bool template_window_inputs_plan_value_trap_result(const struct instances_context_plan_value *context, struct core_eval_scope *scope, void (*record)(void *context, struct window_read), void *record_context, bool (*f)(void *context, struct core_eval_scope *, struct plan_value *out, struct trap *error), void *f_context, struct plan_value *out, struct trap *error);
// The frame address of the occurrence keyed `key` of the region at `path`: the path, the key's
// length and the key, with a colon after each of the first two.
struct slice template_address(struct slice path, struct slice key);
// Frame address for a single ASCII tag followed by a decimal index (e.g. `u12` or `s0`).
struct slice template_address_tag(struct slice path, uint8_t tag, uint32_t id);
// Enclosing identities in order. An identity may contain path delimiters.
struct slice_list template_occurrences(struct slice address);
// `n` in decimal, appended to `out`.
void template_push_decimal(struct builder *out, size_t n);
void template_push_u64(struct builder *out, uint64_t n);
// A different branch may return the same value but read different cells.
bool row_style_unchanged(const struct row_style *self, const struct plan *p, struct core_eval_scope *scope, struct core_eval_scratch *scratch, const struct sole_site *site, const struct plan_value *item, size_t index);
// The single keyed collection occupies this interval among its parent's children. Synthetic
// `component_defs` carrier regions are excluded, while static `component_uses`
// (`u.arm.is_none()`) enter the common interval so component-only and mixed plans mount through
// the same keyed forest (`LLP 1243.002` D2).
struct schedule_interval_u32_option template_interval(const struct plan *p);
// The layout parent of a declaration. An arm root contributes children directly to the enclosing
// region's parent. For a node inside a compiled-once component def carrier arm, returns the
// parent of the first use site (or `None`).
struct u32_option template_layout_parent(const struct plan *p, const struct nodes_row *n);
bool template_build_topology(const struct plan *p, struct component_scope_list scopes, struct layout_kind_option (*root_kind)(void *context, const struct nodes_row *), void *context, struct topology *out, struct slice *error);
// Validate every reachable arm node and binding during plan admission without allocating retained
// declarations.
bool template_template_check(const struct plan *p, struct component_scope_list scopes, struct layout_kind_option (*kind)(void *context, const struct nodes_row *), void *kind_context, bool (*field)(void *context, struct bindings_row, struct properties_field_option *out, struct slice *error), void *field_context, struct slice *error);
// Resolve node declarations and expressions on first mount.
bool template_template_declared(const struct plan *p, struct component_scope_list scopes, bool (*unread)(struct bindings_row), struct layout_kind_option (*kind)(void *context, const struct plan *, const struct nodes_row *), void *kind_context, bool (*field)(void *context, const struct plan *, struct bindings_row, struct properties_field_option *out, struct slice *error), void *field_context, struct template_template *out, struct slice *error);
bool template_template_lower_forest(struct template_template self, const struct plan *p, bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct forest *out, struct slice *error);
// Whether an expression of `node` runs after its row rendered: the arguments of a handler or of a
// surface.
bool template_reads_later(const struct nodes_row *node);
// A list whose rows are each one childless node without handlers, keyed by the item or one of its
// fields. Only conditions stand between the list and its container.
bool template_plain_leaves(const struct topology *tree, const struct plan *p, uint32_t id);
struct schedule_site_option template_only_site(const struct topology *tree, struct schedule_group group);
struct u32_option template_single_node(struct forest *forest, struct schedule_group group);
// The keyed region that is a group's only child.
struct u32_option template_sole(const struct topology *tree, const struct plan *p, struct schedule_group group);
// Retain the enclosing row positions for component timer callbacks.
void forest_scope_timed_arms(struct forest *self, const struct plan *p);
bool forest_scoped(struct forest *self, size_t arm);
bool forest_forwards(struct forest *self, uint32_t arm);
bool forest_plain_leaves(struct forest *self, const struct regions_row *region);
bool forest_checked(struct forest *self, uint32_t id);
bool forest_render(struct forest *self, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct sole *hook, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error);
bool forest_initialize_arm(struct forest *self, uint32_t arm, const struct plan *p, struct core_regions_item *frame, struct u32_plan_value_map *out, struct trap *error);
// The root's keyed region when the root holds exactly that region: its rows can then be rendered
// and kept one occurrence at a time.
struct u32_option forest_rows_region(struct forest *self);
// The occurrences of the root's keyed region `region` in the current state: each item with its
// identity and the bytes its key charges, in order. The cells the subject reads are the scope's
// reads. `kept` names the identity an earlier render gave a key at an index, which spares typing
// and counting the keys while they recur, and the items whose keys stand.
bool forest_occurrences(struct forest *self, uint32_t region, const struct plan *p, struct core_eval_scope *scope, struct template_kept *kept, struct occurrences *out, struct trap *error);
// The region's subject where it has fewer than `least` items, with its reads in the scope. The
// render of any other evaluates the subject again, and reports its trap.
struct plan_value_option forest_short(struct forest *self, uint32_t region, size_t least, const struct plan *p, struct core_eval_scope *scope);
// Key the suffix of a page turn that preserves every earlier item. A collision still needs the
// ordinary occurrence numbering pass.
bool forest_appended(struct forest *self, uint32_t region, const struct plan *p, struct core_eval_scope *scope, struct template_kept *kept, size_t len, size_t bytes, struct plan_value_list suffix, struct occurrences_option *out, struct trap *error);
// Render a row at its enclosing site and record its frames and handlers in `live`. A nested
// region can render through `hook` when it can replay its enclosing scope.
bool forest_occurrence(struct forest *self, const struct template_occurrence *row, struct core_eval_scope *scope, struct instances_instances_plan_value *live, struct sole *hook, struct rendered *out, struct trap *error);
// ---- engine/core-regions/src/template/components.rs --------------------------------------------

bool component_scope_lazy(struct component_scope self, const struct component_uses_row *call);
// Slot lookup can cross a call only while its arguments or fill retain the caller.
bool component_scope_links_caller(struct component_scope self, const struct component_uses_row *call);
uint32_t component_scope_pack(struct component_scope self);
struct component_scope component_scope_unpack(uint32_t bits);
// Classify all calls in plan order without searching both frame tables per call.
struct component_scope_list components_component_scopes(const struct plan *p);
// Only the first frame of a call can supply its children.
struct component_uses_row_ref_u32_pair_list components_component_fills(const struct plan *p);
struct component_frame components_call_frame(const struct components_call *self, uint32_t region, const struct instances_context_plan_value *context, struct core_eval_scope *outer, bool track_owned, struct plan_value_list_option captured, struct plan_value_size_set_pair_option_list *cache);
// Check each reachable arm once, following the same definitions and fills as rendering.
bool forest_any_binding_under(struct forest *self, const struct plan *p, struct u32_list nodes, bool (*test)(void *context, uint32_t), void *context);
bool forest_enter_component(struct forest *self, const struct plan *p, struct u32_slice_scope_path_triple arg2, struct caller_scope caller, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_regions_run *run, struct component_call *out, struct trap *error);
// ---- engine/core-regions/src/template/delivered.rs ---------------------------------------------

// The resource a body reads whole, when it does nothing else.
struct u32_option delivered_resource(struct u8_list body);
// Whether a key's body reads nothing but its item and that item's index, whatever the item: each
// instruction, run in order, computes from those and from the body's constants, and no
// instruction left out here is one. A route's entry reads the plan's routes and may journal a
// refusal, and the clock is the session's. Asked when a product's links are made, and by the
// links that load any plan.
bool delivered_own(struct u8_list body);
// Whether a key's body reads nothing but its item (not even its index), so shifting an identical
// item to another position keeps its key and identity unchanged.
bool delivered_own_item_only(struct u8_list body);
bool delivered_pure(enum opcode op, uint32_t arg);
// `Self::occurrences` of a region in a product whose links name, by `from`, the resource whose
// delivered list each of some regions matches at its places: from the places alone where
// `Self::at_places` answers.
bool forest_delivered(struct forest *self, uint32_t region, const struct plan *p, struct core_eval_scope *scope, struct template_kept *kept, struct u32_option (*from)(const struct plan *, uint32_t), struct occurrences *out, struct trap *error);
// ---- engine/core-regions/src/template/leaves.rs ------------------------------------------------

// True if only the item and its ordinal can affect a field.
bool forest_invariant(struct u8_list body);
// A stationary wrapper can stay empty when its only conditional still selects the empty else arm.
// The wrapper's fields must be independent of the changing cells.
struct empty_guard_option forest_empty_guard(struct forest *self, uint32_t region, const struct plan *p);
struct leaves_styles_option forest_retained_styles(struct forest *self, uint32_t region, const struct plan *p);
struct retained_label_option forest_retained_label(struct forest *self, uint32_t region, const struct plan *p);
bool retained_label_refresh(struct retained_label *self, const struct plan *p, const struct instances_context_plan_value *context, struct core_eval_scope *scope, const struct plan_value *item, size_t index, struct plan_value_option *out, struct trap *error);
bool empty_guard_still_empty(struct empty_guard *self, const struct plan *p, struct core_regions_item *frame, size_t index);
// A short circuit can change the subscriptions even when the guard stays false. Leave the
// caller's reads intact for a normal replay.
bool empty_guard_unchanged(struct empty_guard *self, const struct plan *p, struct core_eval_scope *scope, const struct plan_value *item, size_t index, struct size_set prior);
// Projection setup preserves field order and skips unsupported bindings.
bool leaves_styles_prepared(const struct leaves_styles *self, struct u32_number_evaluator_pair_list numbers);
// A complete projection has one prepared expression per binding, in order. On early exit, report
// how many bindings ran on the unfinished row.
bool leaves_styles_refresh_numbers(const struct leaves_styles *self, const struct plan *p, struct core_eval_scope *scope, struct plan_value_ref_list items, struct u32_number_evaluator_pair_list numbers, bool (*visit)(void *context, size_t, struct f64_list), void *context, struct size_option *out, struct trap *error);
// Numeric changes preserve the receipt for the row's rendered bytes. A different representation
// needs the ordinary render and budget check. Only a projection with every binding prepared can
// omit the prior fields.
bool leaves_styles_refresh(struct leaves_styles *self, const struct plan *p, struct core_eval_scope *scope, const struct plan_value *item, size_t index, struct properties_field_plan_value_option_pair_list_option fields, struct f64_list *values, struct u32_number_evaluator_pair_list numbers, bool *out, struct trap *error);
// The order of the numbers appended by each successful refresh.
struct size_properties_field_pair_list leaves_styles_bindings(const struct leaves_styles *self);
// Pre-validated leaf binding plan for a single declaration inside a keyed region.
struct leaf_binding_plan_option forest_prepare_leaf_plan(struct forest *self, uint32_t region, uint32_t declaration, const struct plan *p);
// Evaluate a pre-validated `LeafBindingPlan` for one occurrence, appending one value per distinct
// dynamic expression to `out` and charging each evaluated expression against `base_budget`.
// Returns `Ok(None)` when the precharged budget exceeds `MAX_STRING` so the caller can fall back
// to ordinary declaration-order rendering for exact failing-binding attribution.
bool forest_run_leaf_plan(struct forest *self, uint32_t region, const struct leaf_binding_plan *plan, const struct instances_context_plan_value *context, const struct plan *p, struct core_eval_scope *scope, struct core_eval_scratch *scratch, const struct plan_value *item, size_t index, size_t base_budget, struct plan_value_list *out, struct size_option *result, struct trap *error);
// ---- engine/core-regions/src/template/selectors.rs ---------------------------------------------

bool forest_selects(struct forest *self, const struct plan *p, uint32_t region, size_t slot);
struct slice_list_option forest_selected_keys(struct forest *self, const struct plan *p, uint32_t region, struct core_eval_scope *scope);
bool selectors_jump(enum opcode op);
bool selectors_compared(struct bytecode_instruction_list ops, size_t slot, struct bytecode_instruction_list key, uint32_t depth);
// ---- engine/core-regions/src/template/store.rs -------------------------------------------------

extern const struct trap DEPTH_TRAP;
enum : uint32_t { LITERAL_BODY = 4294967295u };
// Admission and lowering must reach the same nodes, including unmounted fills.
bool store_check_bindings(const struct plan *p, const struct topology *tree, struct component_scope_list scopes, bool (*check_node)(void *context, const struct nodes_row *, struct slice *error), void *check_node_context, bool (*check_field)(void *context, struct bindings_row, struct slice *error), void *check_field_context, struct slice *error);
bool forest_check_arm(struct forest *self, const struct plan *p, uint32_t arm, struct trap *error);
// The selector and key belong to the enclosing group. Stop at each choice and slot outlet until
// the renderer knows which arm or fill to enter.
bool forest_validate_bodies(struct forest *self, const struct plan *p, struct schedule_group group, struct slice *error);
bool forest_check_group(struct forest *self, const struct plan *p, struct schedule_group group, size_t depth, struct selectors_deferred *all, bool (*check)(void *context, struct plan_code, struct u32_option, struct slice *error), void *context, struct slice *error);
// Inspect the literal without allocating a value or a step vector.
struct opcode_u64_pair_option store_literal(struct u8_list bytes);
bool store_eval_literal(const struct plan *p, struct plan_code code, struct plan_value *out, struct trap *error);
size_t direct_op_len(struct direct_op self);
bool direct_op_run(struct direct_op self, const struct plan *p, struct core_eval_scope *scope, size_t depth, struct plan_value *out, struct trap *error);
struct u16_option_option exec_body_direct_item0(const struct exec_body *self);
size_t exec_body_return_pc(const struct exec_body *self);
bool exec_body_run(const struct exec_body *self, const struct plan *p, struct core_eval_scope *scope, struct plan_value *out, struct trap *error);
bool exec_body_run_at_depth(const struct exec_body *self, const struct plan *p, struct core_eval_scope *scope, size_t depth, struct plan_value *out, struct trap *error);
bool exec_body_run_with(const struct exec_body *self, struct core_eval_scratch *scratch, const struct plan *p, struct core_eval_scope *scope, struct plan_value *out, struct trap *error);
struct step_arena step_arena_new(bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error));
bool step_arena_intern(struct step_arena *self, const struct plan *p, struct plan_code code, uint32_t *out, struct trap *error);
const struct exec_body *step_arena_entry(const struct step_arena *self, uint32_t id);
struct exec_body step_arena_exec(const struct step_arena *self, uint32_t id, struct plan_code code);
bool step_arena_program(struct step_arena *self, const struct plan *p, struct plan_code code, struct exec_body *out, struct trap *error);
struct u32_u32_pair_list forest_arm_slots(struct forest *self, uint32_t arm);
bool forest_initial_slot(struct forest *self, uint32_t slot, const struct plan *p, struct core_eval_scope *scope, struct plan_value *out, struct trap *error);
bool forest_ensure_node(struct forest *self, const struct plan *p, uint32_t id, struct field_run *out, struct trap *error);
bool forest_evaluate_node(struct forest *self, const struct plan *p, uint32_t id, struct slice key, bool (*evaluate)(void *context, struct field_entry_u32, const struct exec_body *, struct plan_value_option *out, struct trap *error), void *context, struct core_tree_node_plan_value *out, struct trap *error);
bool forest_region_exec(struct forest *self, const struct plan *p, uint32_t region, struct core_regions_region *out, struct trap *error);
#endif
