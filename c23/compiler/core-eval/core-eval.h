// Selected Contract instructions. Evaluation only visits function pointers in the body.
#ifndef COMPILER_CORE_EVAL_H
#define COMPILER_CORE_EVAL_H
#include "../num/num.h"
#include "../motion/motion.h"
#include "../route/route.h"
#include "../stdlib/stdlib.h"
#include "../plan/plan.h"
#include "../core-route/core-route.h"
#include "../core/core.h"

struct bounds_size {
    uint64_t nodes;
    size_t bytes;
    size_t depth;
};

struct core_eval_frame;
struct trap;
struct callback_callback {
    size_t start;
    size_t end;
    size_t locals;
    bool (*resume)(struct core_eval_frame *, size_t, struct trap *error);
    size_t caller_stack_base;
    size_t pc;
    struct plan_value items;
    struct plan_value_list out;
    struct bounds_size size;
    size_t index;
    bool all_kept;
};

enum callback_key_kind : uint8_t {
    CALLBACK_KEY_NUMBER,
    CALLBACK_KEY_BOOL,
    CALLBACK_KEY_TEXT,
};
struct callback_key {
    enum callback_key_kind kind;
    union {
        uint64_t number;
        bool bool_;
        struct slice text;
    };
};

struct args {
    const struct plan *plan;
    struct plan_value_list values;
    struct core_eval_scope *scope;
    size_t pc;
    size_t *steps;
};

struct buf {
    struct u8_x64 first;
    size_t second;
    struct slice_option third;
};

// The record's fields, in `contract_lower::formats::FIELDS`' order.
enum locale_field : uint8_t {
    LOCALE_FIELD_DIGITS,
    LOCALE_FIELD_DECIMAL,
    LOCALE_FIELD_GROUP,
    LOCALE_FIELD_GROUPING,
    LOCALE_FIELD_DECIMAL_STYLE,
    LOCALE_FIELD_PERCENT,
    LOCALE_FIELD_CURRENCY_TEMPLATES,
    LOCALE_FIELD_CURRENCIES,
    LOCALE_FIELD_COMPACT,
    LOCALE_FIELD_PLURALS,
    LOCALE_FIELD_MEDIUM,
    LOCALE_FIELD_MEDIUM_NAMES,
    LOCALE_FIELD_MONTH_YEAR,
    LOCALE_FIELD_MONTH_YEAR_NAMES,
    LOCALE_FIELD_SHORT,
    LOCALE_FIELD_SHORT_NAMES,
    LOCALE_FIELD_WEEKDAYS,
    LOCALE_FIELD_TIME,
    LOCALE_FIELD_TIME_PERIODS,
    LOCALE_FIELD_TIME12,
    LOCALE_FIELD_TIME12_PERIODS,
    LOCALE_FIELD_TIME23,
    LOCALE_FIELD_TIME23_PERIODS,
    LOCALE_FIELD_DATE_TIME,
    LOCALE_FIELD_DAYS,
    LOCALE_FIELD_WEEKDAY_DATE,
    LOCALE_FIELD_WEEKDAY_DATE_NAMES,
    LOCALE_FIELD_WEEKDAY_YEAR,
    LOCALE_FIELD_WEEKDAY_YEAR_NAMES,
    LOCALE_FIELD_WEEKDAY_LABELS,
    LOCALE_FIELD_MONTH_DAY,
    LOCALE_FIELD_MONTH_DAY_NAMES,
    LOCALE_FIELD_TIME2_DIGIT,
    LOCALE_FIELD_TIME2_DIGIT_PERIODS,
    LOCALE_FIELD_TIME2_DIGIT12,
    LOCALE_FIELD_TIME2_DIGIT12_PERIODS,
    LOCALE_FIELD_TIME2_DIGIT23,
    LOCALE_FIELD_TIME2_DIGIT23_PERIODS,
};

struct core_eval_locale_record {
    struct slice_list rest;
    size_t parsed;
    struct slice_x38 fields;
};

// The largest field in which two dates differ.
enum apart : uint8_t {
    APART_SAME,
    APART_DAYS,
    APART_MONTHS,
    APART_YEARS,
};

// A `formatDate` style.
enum format_style : uint8_t {
    FORMAT_STYLE_MEDIUM,
    FORMAT_STYLE_MONTH_YEAR,
    FORMAT_STYLE_MONTH_DAY,
    FORMAT_STYLE_ISO,
};

// A `formatDay` mode.
enum day_mode : uint8_t {
    DAY_MODE_DAY,
    DAY_MODE_DAY_TIME,
    DAY_MODE_LIST,
    DAY_MODE_SECTION,
};

struct decimal {
    struct u8_x413 bytes;
    size_t end;
    struct size_option point;
};

// How a language writes a unit, the sign of a negative number and the digits.
struct words {
    struct slice forms;
    struct slice negative;
    void (*digits)(void *context, struct u8_list, struct u8_list, struct builder *);
    void *digits_context;
};

enum question_site_kind : uint8_t {
    QUESTION_SITE_GATE,
    QUESTION_SITE_ARGUMENT,
    QUESTION_SITE_LIST,
    QUESTION_SITE_KEY,
    QUESTION_SITE_PAGE_KEY,
    QUESTION_SITE_CONTINUATION,
};
struct question_site {
    enum question_site_kind kind;
    union {
        size_t argument;
    };
};

enum read_site_kind : uint8_t {
    READ_SITE_DERIVE,
    READ_SITE_BINDING,
    READ_SITE_RESOURCE,
    READ_SITE_REGION,
};
// The plan expression whose evaluation refused settlement.
struct read_site {
    enum read_site_kind kind;
    union {
        uint32_t derive;
        uint32_t binding;
        size_t resource;
        uint32_t region;
    };
};

enum trap_kind : uint8_t {
    TRAP_QUESTION,
    TRAP_READER,
    TRAP_NON_FINITE_SOURCE_ARGUMENT,
    TRAP_MALFORMED,
    TRAP_STACK_UNDERFLOW,
    TRAP_UNWRAP_NONE,
    TRAP_TYPE_MISMATCH,
    TRAP_WRITE_NOT_DECLARED,
    TRAP_BAD_PARAM,
    TRAP_BAD_SCOPE,
    TRAP_BAD_FIELD,
    TRAP_BAD_JUMP,
    TRAP_STRING_TOO_LONG,
    TRAP_VALUE_TOO_LARGE,
    TRAP_VALUE_TOO_DEEP,
    TRAP_RANGE_COUNT,
    TRAP_PATH_PARAMETER,
    TRAP_ITERATION_LIMIT,
    TRAP_ARITY,
    TRAP_CALL_DEPTH,
    TRAP_CALL_LIMIT,
    TRAP_NON_FINITE_KEY,
    TRAP_NO_RESULT,
    TRAP_CONSTRAINT,
    TRAP_ARM_BINDINGS,
    TRAP_SLOT_VALUE,
    TRAP_MISSING_CAPABILITY,
};
struct trap {
    enum trap_kind kind;
    union {
        struct {
            struct question_site site;
            struct trap *cause;
        } question;
        struct {
            struct read_site site;
            struct trap *cause;
        } reader;
        struct {
            // The send instruction, absent for a resource question.
            struct size_option pc;
            size_t argument;
        } non_finite_source_argument;
        struct {
            size_t pc;
        } malformed;
        struct {
            size_t pc;
        } stack_underflow;
        struct {
            size_t pc;
        } unwrap_none;
        struct {
            size_t pc;
            enum opcode op;
        } type_mismatch;
        struct {
            size_t pc;
            uint32_t slot;
        } write_not_declared;
        struct {
            size_t pc;
            uint16_t index;
        } bad_param;
        struct {
            size_t pc;
            uint16_t depth;
        } bad_scope;
        struct {
            size_t pc;
            uint16_t index;
        } bad_field;
        struct {
            size_t pc;
            uint32_t target;
        } bad_jump;
        struct {
            size_t pc;
        } string_too_long;
        struct {
            size_t pc;
        } value_too_large;
        struct {
            size_t pc;
        } value_too_deep;
        struct {
            size_t pc;
            bool non_finite;
        } range_count;
        struct {
            size_t pc;
        } path_parameter;
        struct {
            size_t pc;
        } iteration_limit;
        struct {
            size_t pc;
            size_t expected;
        } arity;
        struct {
            size_t pc;
        } call_depth;
        struct {
            size_t pc;
        } call_limit;
        // A row key evaluated to a number that is not finite.
        struct {
            size_t pc;
        } non_finite_key;
        // A selected region's refusal key, followed by a sentence with the repair.
        struct slice constraint;
        // The evaluator's reason for refusing a body on first entry to an arm.
        struct slice arm_bindings;
        // A row's initializer left its slot a value the slot does not hold: a number that
        // is not finite when the value is otherwise of the slot's type, else another
        // kind.
        struct {
            size_t slot;
            bool typed;
        } slot_value;
        // A marked action write site refused capture (e.g. draw mismatch, row/set shape,
        // bound).
        struct {
            size_t pc;
            struct slice capability;
        } missing_capability;
    };
};

enum resource_part : uint8_t;
struct core_eval_step_list_option;
struct shareable;
struct cache_shared;
enum demand : uint8_t;
// A body reads its caller's snapshot. Only an action has a write set.
struct core_eval_scope {
    void *self;
    // If `derive` is a value-prop placeholder of the active compiled-once component frame,
    // evaluate the caller's argument expression in the caller's lexical scope (`LLP 1243.002`
    // D2). A scope can also answer another at-read derive whose value it can look up.
    // `Ok(None)` leaves the derive's body to run.
    bool (*component_prop)(void *, const struct plan *, uint32_t, size_t, size_t, struct plan_value_option *out, struct trap *error);
    // Whether `Scope::component_prop` can answer derives in a plan without components.
    bool (*indexes_derives)(void *);
    struct core_route_routes *(*routes)(void *);
    void (*note_route_reset)(void *);
    struct f64_option (*clock)(void *);
    bool (*geometry)(void *, enum stdlib, struct plan_value_list, size_t, struct plan_value *out, struct trap *error);
    // Enter one visit before its gate and arguments run. A local edit can skip unchanged
    // members. Only the selected visit reader admits this operation.
    bool (*enter_visit)(void *, const struct plan_value *, bool *out, struct trap *error);
    bool (*slot)(void *, uint32_t, size_t, struct plan_value *out, struct trap *error);
    struct bindings_source_plan_value_list_size_plan_value_map_pair_option (*slot_changes)(void *);
    bool (*derive)(void *, uint32_t, size_t, struct plan_value *out, struct trap *error);
    bool (*resource)(void *, uint32_t, enum resource_part, size_t, struct plan_value *out, struct trap *error);
    // A derive's lowered body, which the scope that owns the plan's derives holds.
    struct core_eval_step_list_option (*executable)(void *, uint32_t);
    // Which expressions this session can share.
    struct shareable *(*shareable)(void *);
    // The values held in the frame of `region`, or at the root for derives that read no
    // frame.
    struct cache_shared *(*values)(void *, struct u32_option);
    // The frame depth a region's owner sits at; `None` region names the root.
    struct u16_option (*cut)(void *, struct u32_option);
    bool (*param)(void *, uint16_t, size_t, struct plan_value *out, struct trap *error);
    bool (*index)(void *, uint16_t, size_t, struct plan_value *out, struct trap *error);
    bool (*bound)(void *, uint16_t, size_t, struct plan_value *out, struct trap *error);
    bool (*item)(void *, uint16_t, size_t, struct plan_value *out, struct trap *error);
    bool (*store)(void *, uint32_t, struct plan_value, size_t, struct trap *error);
    bool (*demand)(void *, size_t, enum demand, size_t, struct trap *error);
    bool (*mutation)(void *, size_t, bool, size_t, struct plan_value *out, struct trap *error);
    bool (*resource_failure)(void *, size_t, size_t, struct plan_value *out, struct trap *error);
    bool (*mutation_failure)(void *, size_t, size_t, struct plan_value *out, struct trap *error);
    bool (*send)(void *, size_t, struct str_id, struct plan_value_list, size_t, struct trap *error);
    // The local key of the send that follows.
    bool (*send_key)(void *, struct plan_value, size_t, struct trap *error);
    bool (*command)(void *, struct str_id, struct plan_value_list, size_t, struct trap *error);
    // Only an action scope can call a component binding (LLP 1243.002 D1).
    bool (*call_action_prop)(void *, uint32_t, struct plan_value_list, size_t, struct trap *error);
    // Journal a refused intent; the caller keeps it only when its turn commits.
    void (*refuse)(void *, struct slice, struct slice);
    // Whole renders may isolate each static site's reads from its siblings.
    struct siblings_plan_value_mut_size_set_mut_pair_option (*siblings)(void *);
    // The cells this scope's reads are recorded in, for a scope that records them; a nested
    // scope answers with its outer scope's.
    struct size_set *(*reads)(void *);
};

// Demand is collected for one turn. The resource decides which requests are eligible after its
// query inputs have settled.
enum demand : uint8_t {
    DEMAND_OBSERVE,
    DEMAND_MORE,
    DEMAND_RETRY,
    DEMAND_MORE_OR_RETRY,
    DEMAND_REFRESH,
};

enum resource_part : uint8_t {
    RESOURCE_PART_VALUE,
    RESOURCE_PART_PENDING,
    RESOURCE_PART_FAILED,
    RESOURCE_PART_CURRENT,
    RESOURCE_PART_HAS_MORE,
    RESOURCE_PART_CAPPED,
    RESOURCE_PART_PENDING_MORE,
    RESOURCE_PART_FAILED_MORE,
    RESOURCE_PART_FAILURE_MORE,
};

struct core_eval_step;
struct core_eval_step {
    bool (*run)(struct core_eval_frame *, const struct core_eval_step *, struct trap *error);
    size_t pc;
    uint64_t operand;
};

struct core_eval_step_list {
    struct core_eval_step *at;
    uint32_t count, room;
};

struct callback_callback_list {
    struct callback_callback *at;
    uint32_t count, room;
};

struct core_eval_frame {
    struct core_eval_step_list steps;
    const struct plan *plan;
    struct core_eval_scope *scope;
    struct plan_value_list stack;
    struct plan_value_list locals;
    struct callback_callback_list callbacks;
    struct fuel *fuel;
    size_t next;
    size_t callback_end;
    size_t stack_base;
    size_t locals_base;
    size_t callback_base;
    size_t depth;
    uint16_t cut;
    bool done;
};

// Temporary storage for a group of independent bindings. Share only the space left after a
// successful return, never values or fuel.
struct core_eval_scratch {
    struct plan_value_list stack;
    struct plan_value_list locals;
};

struct core_eval_cache_input_list {
    struct core_eval_cache_input *at;
    uint32_t count, room;
};

struct core_eval_cache_input_list_option {
    bool some;
    struct core_eval_cache_input_list value;
};

struct fuel {
    size_t lists;
    size_t calls;
    // The deepest derive call since the innermost shared body began.
    size_t deepest;
    struct core_eval_cache_input_list_option inputs;
};

// Why `join` refused.
enum join_error : uint8_t {
    // Not a list and a string, or an item that is not a string, number or bool.
    JOIN_ERROR_TYPE,
    // The result would pass the limit.
    JOIN_ERROR_TOO_LONG,
};

enum core_eval_native_input_kind : uint8_t {
    CORE_EVAL_NATIVE_INPUT_SLOT,
    CORE_EVAL_NATIVE_INPUT_DERIVE,
};
// A value read once for the whole list.
struct core_eval_native_input {
    enum core_eval_native_input_kind kind;
    union {
        uint32_t slot;
        uint32_t derive;
    };
};

struct core_eval_native_props_json_list {
    struct core_eval_native_props_json *at;
    uint32_t count, room;
};

struct slice_core_eval_native_props_json_pair_list {
    struct slice_core_eval_native_props_json_pair *at;
    uint32_t count, room;
};

enum core_eval_native_props_json_kind : uint8_t {
    CORE_EVAL_NATIVE_PROPS_JSON_NULL,
    CORE_EVAL_NATIVE_PROPS_JSON_BOOL,
    CORE_EVAL_NATIVE_PROPS_JSON_NUM,
    CORE_EVAL_NATIVE_PROPS_JSON_STR,
    CORE_EVAL_NATIVE_PROPS_JSON_ARRAY,
    CORE_EVAL_NATIVE_PROPS_JSON_OBJECT,
};
struct core_eval_native_props_json {
    enum core_eval_native_props_json_kind kind;
    union {
        struct slice str;
        struct core_eval_native_props_json_list array;
        struct slice_core_eval_native_props_json_pair_list object;
    };
};

struct native_props_parser {
    struct slice s;
    size_t pos;
};

// The steps of such a text, where each conversion to text keeps its number.
struct pixels {
    struct core_eval_step_list value;
};

// Eligibility is fixed for the session, even when a guard changes its reads.
struct shareable {
    struct bool_option_list value;
};

enum core_eval_cache_input_kind : uint8_t {
    CORE_EVAL_CACHE_INPUT_SLOT,
    CORE_EVAL_CACHE_INPUT_PROP,
    CORE_EVAL_CACHE_INPUT_ITEM,
    CORE_EVAL_CACHE_INPUT_INDEX,
    CORE_EVAL_CACHE_INPUT_BOUND,
};
// A window observes the frame inputs actually read, including through another derive. Payload
// depths are relative to the reader during evaluation.
struct core_eval_cache_input {
    enum core_eval_cache_input_kind kind;
    union {
        uint32_t slot;
        uint32_t prop;
        uint16_t item;
        uint16_t index;
        uint16_t bound;
    };
};

// A derive's value with what its evaluation read and spent.
struct cache_kept {
    struct plan_value value;
    struct size_set cells;
    struct core_eval_cache_input_list inputs;
    uint16_t cut;
    size_t lists;
    size_t calls;
    size_t levels;
};

struct u32_cache_kept_shared_pair_list {
    struct u32_cache_kept_shared_pair *at;
    uint32_t count, room;
};

// The values one frame holds, in the order of their derives.
struct cache_shared {
    struct u32_cache_kept_shared_pair_list value;
};

// The result would pass the byte bound.
struct too_long {
    char unused;
};

// One result built from UTF-16 code units and well-formed pieces, counted as its concatenated,
// normalized UTF-8 (LLP 1088 D2): a high surrogate is held until the next unit — a low one
// completing it adds the pair's 4 bytes, anything else first settles it as U+FFFD's 3 — and the
// end settles a held half the same way, so the count is exactly the UTF-8 length of the
// well-formed result, checked before every byte is kept.
struct strings_built {
    struct slice out;
    struct u16_option pending;
    size_t limit;
};

enum strings_part_kind : uint8_t {
    STRINGS_PART_TEXT,
    STRINGS_PART_BEFORE,
    STRINGS_PART_MATCH,
    STRINGS_PART_AFTER,
};
// A `replaceAll` replacement, read once: ECMA-262's `GetSubstitution` for a string pattern, which
// has no captures — `$$` is `$`, `$&` the match, `` $` `` what precedes it, `$'` what follows;
// `$1`, `$<` and a lone `$` are themselves.
struct strings_part {
    enum strings_part_kind kind;
    union {
        struct slice text;
    };
};

struct core_eval_step_list_option {
    bool some;
    struct core_eval_step_list value;
};

struct u32_cache_kept_shared_pair {
    uint32_t first;
    struct cache_kept *second;
};

struct size_core_eval_step_list_pair_list {
    struct size_core_eval_step_list_pair *at;
    uint32_t count, room;
};

struct size_core_eval_step_list_pair {
    size_t first;
    struct core_eval_step_list second;
};

struct core_eval_step_list_list {
    struct core_eval_step_list *at;
    uint32_t count, room;
};

struct u32_u32_pair_core_eval_step_list_map {
    struct u32_u32_pair_core_eval_step_list_map_entry *at;
    uint32_t count, room;
};

struct size_core_eval_step_list_map {
    struct size_core_eval_step_list_map_entry *at;
    uint32_t count, room;
};

struct u32_number_evaluator_pair_list {
    struct u32_number_evaluator_pair *at;
    uint32_t count, room;
};

struct number_evaluator {
    bool (*call)(void *context, const struct plan *, struct core_eval_scope *, const struct plan_value *, struct plan_value *out, struct trap *error);
    void *context;
};

struct u32_number_evaluator_pair {
    uint32_t first;
    struct number_evaluator second;
};

struct size_demand_map {
    struct size_demand_map_entry *at;
    uint32_t count, room;
};

struct size_demand_pair_list {
    struct size_demand_pair *at;
    uint32_t count, room;
};

struct size_demand_pair {
    size_t first;
    enum demand second;
};

struct callback_key_option {
    bool some;
    struct callback_key value;
};

struct core_eval_operation {
    bool (*call)(struct core_eval_frame *, const struct core_eval_step *, struct trap *error);
};

struct core_eval_operation_slice_pair {
    struct core_eval_operation first;
    struct slice second;
};

struct core_eval_operation_slice_pair_option {
    bool some;
    struct core_eval_operation_slice_pair value;
};

struct slice_core_eval_native_props_json_pair {
    struct slice first;
    struct core_eval_native_props_json second;
};

struct core_eval_native_props_json_option {
    bool some;
    struct core_eval_native_props_json value;
};

struct locale_field_locale_field_pair {
    enum locale_field first;
    enum locale_field second;
};

struct f64_f64_apart_triple {
    double first;
    double second;
    enum apart third;
};

struct f64_f64_apart_triple_option {
    bool some;
    struct f64_f64_apart_triple value;
};

struct strings_part_list {
    struct strings_part *at;
    uint32_t count, room;
};

struct pixels_option {
    bool some;
    struct pixels value;
};

struct resource_part_option {
    bool some;
    enum resource_part value;
};

struct plan_value_trap_result {
    bool ok;
    union {
        struct plan_value value;
        struct trap error;
    };
};

struct core_tree_node_plan_value_list_any_box_pair_trap_result {
    bool ok;
    union {
        struct core_tree_node_plan_value_list_any_box_pair value;
        struct trap error;
    };
};

struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result {
    bool ok;
    union {
        struct core_tree_node_plan_value_list_instances_instances_plan_value_pair value;
        struct trap error;
    };
};

struct core_eval_step_list_option_list {
    struct core_eval_step_list_option *at;
    uint32_t count, room;
};

struct u32_u32_pair_core_eval_step_list_map_entry {
    struct u32_u32_pair key;
    struct core_eval_step_list value;
};

struct size_core_eval_step_list_map_entry {
    size_t key;
    struct core_eval_step_list value;
};

struct size_demand_map_entry {
    size_t key;
    enum demand value;
};

#include "support.h"
#include "debug.h"

// ---- engine/core/src/keyed/instances.rs --------------------------------------------------------

bool instances_instances_plan_value_locals_trap(const struct instances_instances_plan_value *self, struct slice address, struct slice_u32_plan_value_map_map writes, bool (*init)(void *context, struct u32_plan_value_map *out, struct trap *error), void *context, struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *out, struct trap *error);
bool instances_instances_plan_value_enter_in(struct instances_instances_plan_value *self, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, const struct instances_context_plan_value *outer, struct slice address, struct plan_value_option value, struct size_option index, struct u32_option region, bool (*init)(void *context, struct u32_plan_value_map *out, struct trap *error), void *context, struct instances_context_plan_value *out, struct trap *error);
// Enter a mounted `component_uses` frame: persists local slots (if any) under `address`, records
// `(use_id, props_start, prop_values)` for event/action dispatch, and chains `outer` as the
// caller's context (`LLP 1243.002` D2).
bool instances_instances_plan_value_enter_component(struct instances_instances_plan_value *self, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, const struct instances_context_plan_value *outer, struct slice address, uint32_t region, uint32_t use_id, uint32_t props_start, struct plan_value_list prop_values, bool (*init)(void *context, struct u32_plan_value_map *out, struct trap *error), void *context, struct instances_context_plan_value *out, struct trap *error);
// ---- engine/core/src/keyed/tree.rs -------------------------------------------------------------

bool tree_declarations_u32_resolve(struct tree_declarations_u32 *self, uint32_t id, bool (*read)(void *context, struct properties_field_u32_pair_list *, enum layout_kind *out, struct trap *error), void *read_context, bool (*lower)(void *context, uint32_t, uint32_t *out, struct trap *error), void *lower_context, struct field_run *out, struct trap *error);
bool tree_declarations_u32_evaluate(const struct tree_declarations_u32 *self, struct field_run entry, uint32_t id, struct slice key, bool (*evaluate)(void *context, struct field_entry_u32, struct plan_value_option *out, struct trap *error), void *context, struct core_tree_node_plan_value *out, struct trap *error);
// ---- engine/core/src/ordered.rs ----------------------------------------------------------------

// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct size_demand_map ordered_small_map_size_demand(struct size_demand_pair_list entries);
// ---- engine/core-eval/src/bounds.rs ------------------------------------------------------------

struct bounds_size bounds_size_container(void);
struct u64_size_pair bounds_size_remaining(struct bounds_size self);
bool bounds_size_add_value(struct bounds_size *self, const struct plan_value *child, size_t pc, struct trap *error);
bool bounds_size_add(struct bounds_size *self, struct bounds_size child, size_t pc, struct trap *error);
struct bounds_size bounds_scalar(const struct plan_value *v);
bool bounds_size(const struct plan_value *value, size_t pc, struct bounds_size *out, struct trap *error);
bool bounds_check(const struct plan_value *value, size_t pc, struct trap *error);
// ---- engine/core-eval/src/callback.rs ----------------------------------------------------------

bool callback_bind(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_local(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_drop_local(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_map(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_filter(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_step(size_t *steps, size_t pc, struct trap *error);
struct callback_key_option callback_key(const struct plan_value *value);
bool callback_membership_count(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_enter(bool filter, struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool callback_resume(bool filter, struct core_eval_frame *f, size_t pc, struct trap *error);
// ---- engine/core-eval/src/calls.rs -------------------------------------------------------------

struct trap args_mismatch(const struct args *self);
bool args_text(const struct args *self, size_t i, struct slice *out, struct trap *error);
bool args_number(const struct args *self, size_t i, double *out, struct trap *error);
bool args_items(const struct args *self, size_t i, struct plan_value_list *out, struct trap *error);
bool args_step(struct args *self, size_t n, struct trap *error);
bool args_bounded(const struct args *self, struct slice s, struct plan_value *out, struct trap *error);
// The plan's scalar ToString conversion, also used for fixed templates.
struct plan_value_option calls_text_of(const struct plan_value *v);
bool calls_keep_list(struct plan_value_list items, size_t pc, struct plan_value *out, struct trap *error);
// Whether a library entry's answer is its arguments' alone.
bool calls_pure(enum stdlib call);
struct core_eval_operation_slice_pair_option calls_resolve_call(enum stdlib f);
bool calls_supports(enum stdlib f);
bool calls_to_fixed(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_time(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_to_string(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_length(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_range(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_encode_route_segment(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_join(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_slice(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_includes(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_parse_number(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_concat(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_at(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_first(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_max(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_trim(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_min(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_floor(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_is_empty(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_index_of(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_round(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_ceil(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_starts_with(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_replace_all(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_escape_html(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_sort_by(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_split(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_encode_uri_component(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_ends_with(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_flat(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_sum(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_to_lower_case(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_to_upper_case(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_first_graphemes(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_canonical_locale(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_normalize(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_fold_accents(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_graphemes(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_is_ideographic(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_sin(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_cos(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_sqrt(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_cbrt(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_atan2(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_exp(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_log(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_pow(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_calendar_diff(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_decimal(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_date(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_date_range(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_number(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_day(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_format_duration(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_relative_time(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_top(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_push(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_go(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_select(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_stack(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_open(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_back(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_replace(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_reset(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_depth(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_params(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_fragment(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_frame(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_scroll_metrics(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_measure(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool calls_t(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
bool args_routing(const struct args *self, struct core_route_routes **out, struct trap *error);
bool args_router(const struct args *self, struct router *out, struct trap *error);
bool args_top(const struct args *self, struct plan_value *out, struct trap *error);
bool args_stack(const struct args *self, struct plan_value *out, struct trap *error);
bool args_entry(const struct args *self, struct route_entry *out, struct trap *error);
bool args_verb(struct args *self, struct slice intent, struct router_route_refusal_option_pair (*change)(void *context, const struct route_table *, struct router), void *context, struct plan_value *out, struct trap *error);
bool args_back(struct args *self, struct plan_value *out, struct trap *error);
bool args_push(struct args *self, struct plan_value *out, struct trap *error);
bool args_go(struct args *self, struct plan_value *out, struct trap *error);
bool args_select(struct args *self, struct plan_value *out, struct trap *error);
bool args_open(struct args *self, struct plan_value *out, struct trap *error);
bool args_replace(struct args *self, struct plan_value *out, struct trap *error);
bool args_reset(struct args *self, struct plan_value *out, struct trap *error);
bool args_frame(struct args *self, struct plan_value *out, struct trap *error);
bool args_measure(struct args *self, struct plan_value *out, struct trap *error);
bool args_scroll_metrics(struct args *self, struct plan_value *out, struct trap *error);
bool args_formatted(const struct args *self, struct plan_value_option value, struct plan_value *out, struct trap *error);
bool args_to_fixed(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_decimal(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_date(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_date_range(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_number(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_day(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_duration(const struct args *self, struct plan_value *out, struct trap *error);
bool args_relative_time(const struct args *self, struct plan_value *out, struct trap *error);
bool args_format_time(const struct args *self, struct plan_value *out, struct trap *error);
bool args_calendar_unit(const struct args *self, enum calendar_unit *out, struct trap *error);
bool args_calendar_diff(const struct args *self, struct plan_value *out, struct trap *error);
bool args_to_lower_case(const struct args *self, struct plan_value *out, struct trap *error);
bool args_to_upper_case(const struct args *self, struct plan_value *out, struct trap *error);
bool args_sin(const struct args *self, struct plan_value *out, struct trap *error);
bool args_cos(const struct args *self, struct plan_value *out, struct trap *error);
bool args_sqrt(const struct args *self, struct plan_value *out, struct trap *error);
bool args_cbrt(const struct args *self, struct plan_value *out, struct trap *error);
bool args_atan2(const struct args *self, struct plan_value *out, struct trap *error);
bool args_exp(const struct args *self, struct plan_value *out, struct trap *error);
bool args_log(const struct args *self, struct plan_value *out, struct trap *error);
bool args_pow(const struct args *self, struct plan_value *out, struct trap *error);
bool args_depth(const struct args *self, struct plan_value *out, struct trap *error);
bool args_params(const struct args *self, struct plan_value *out, struct trap *error);
bool args_fragment(const struct args *self, struct plan_value *out, struct trap *error);
bool args_to_string(struct args *self, struct plan_value *out, struct trap *error);
bool args_length(struct args *self, struct plan_value *out, struct trap *error);
bool args_range(struct args *self, struct plan_value *out, struct trap *error);
bool args_encode_route_segment(struct args *self, struct plan_value *out, struct trap *error);
bool args_join(struct args *self, struct plan_value *out, struct trap *error);
bool args_slice(struct args *self, struct plan_value *out, struct trap *error);
bool args_includes(struct args *self, struct plan_value *out, struct trap *error);
bool args_parse_number(struct args *self, struct plan_value *out, struct trap *error);
bool args_concat(struct args *self, struct plan_value *out, struct trap *error);
bool args_at(struct args *self, struct plan_value *out, struct trap *error);
bool args_first(struct args *self, struct plan_value *out, struct trap *error);
bool args_max(struct args *self, struct plan_value *out, struct trap *error);
bool args_trim(struct args *self, struct plan_value *out, struct trap *error);
bool args_first_graphemes(struct args *self, struct plan_value *out, struct trap *error);
bool args_canonical_locale(struct args *self, struct plan_value *out, struct trap *error);
bool args_normalize(struct args *self, struct plan_value *out, struct trap *error);
bool args_fold_accents(struct args *self, struct plan_value *out, struct trap *error);
bool args_graphemes(struct args *self, struct plan_value *out, struct trap *error);
bool args_is_ideographic(struct args *self, struct plan_value *out, struct trap *error);
// Part of the first argument. The whole of it keeps its storage.
bool args_part(const struct args *self, struct slice part, struct plan_value *out, struct trap *error);
bool args_min(struct args *self, struct plan_value *out, struct trap *error);
bool args_floor(struct args *self, struct plan_value *out, struct trap *error);
bool args_is_empty(struct args *self, struct plan_value *out, struct trap *error);
bool args_index_of(struct args *self, struct plan_value *out, struct trap *error);
bool args_round(struct args *self, struct plan_value *out, struct trap *error);
bool args_ceil(struct args *self, struct plan_value *out, struct trap *error);
bool args_starts_with(struct args *self, struct plan_value *out, struct trap *error);
bool args_escape_html(struct args *self, struct plan_value *out, struct trap *error);
bool args_replace_all(struct args *self, struct plan_value *out, struct trap *error);
bool args_sort_by(struct args *self, struct plan_value *out, struct trap *error);
bool args_split(struct args *self, struct plan_value *out, struct trap *error);
bool args_encode_uri_component(struct args *self, struct plan_value *out, struct trap *error);
bool args_ends_with(struct args *self, struct plan_value *out, struct trap *error);
bool args_flat(struct args *self, struct plan_value *out, struct trap *error);
bool args_sum(struct args *self, struct plan_value *out, struct trap *error);
// The compiler converts placeholder values to strings before calling `t` (LLP 1060 §3).
bool args_t(struct args *self, struct plan_value *out, struct trap *error);
// ---- engine/core-eval/src/expressions.rs -------------------------------------------------------

bool expressions_unit(struct core_eval_frame *f, const struct core_eval_step *arg1, struct trap *error);
bool expressions_boolean(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_param(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_index(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_item(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_bound(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_field(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_record_field(const struct plan_value *value, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
bool expressions_concat(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// Apply the plan's concatenation to a pair of template operands.
bool expressions_join_text(struct plan_value *top, struct plan_value b, size_t pc, struct trap *error);
bool expressions_arithmetic(struct core_eval_frame *f, const struct core_eval_step *s, enum opcode op, double (*binary)(double, double), struct trap *error);
bool expressions_add(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_mul(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// IEEE division, as the current engine divides: a zero divisor gives an infinity or NaN, which
// the state and argument boundaries refuse as non-finite.
bool expressions_div(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_neg(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_equal(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
struct bool_option expressions_compare(const struct plan_value *a, const struct plan_value *b, bool bits);
bool expressions_jump(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_conditional(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_none(struct core_eval_frame *f, const struct core_eval_step *arg1, struct trap *error);
bool expressions_some(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_collect(struct core_eval_frame *f, size_t pc, size_t count, struct plan_value (*build)(struct plan_value_list), struct trap *error);
bool expressions_record(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_list(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_greater(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_not(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_if_none(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_pop(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_unwrap(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// IEEE subtraction, as the current engine and the reference subtract.
bool expressions_sub(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// The remainder of C's `fmod`, exact and with the dividend's sign: a zero divisor or an infinite
// dividend gives NaN, which the state and argument boundaries refuse as non-finite.
bool expressions_rem(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
double expressions_rem_f64(double a, double b);
// Two numbers by IEEE order, where every test of a NaN is false, or two strings by UTF-16 code
// units, as `greater` orders them; any other pair is a type mismatch.
bool expressions_ordered(struct core_eval_frame *f, const struct core_eval_step *s, enum opcode op, bool (*numbers)(double, double), bool (*texts)(int), struct trap *error);
bool expressions_less(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_at_most(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool expressions_at_least(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// ---- engine/core-eval/src/format/locale.rs -----------------------------------------------------

struct slice buf_as_str(const struct buf *self);
void buf_push_str(struct buf *self, struct slice s);
enum : size_t { FULL = 43 };
enum : size_t { LOCALE_FILE_SIZES = 44 };
enum : size_t { DURATIONS = 45 };
enum : size_t { RELATIVE_TIMES = 46 };
void locale_push_u32(const struct slice_x10 *table, uint32_t v, size_t width, struct buf *out);
struct slice core_eval_locale_record_get(struct core_eval_locale_record *self, enum locale_field f);
struct slice core_eval_locale_record_item(struct core_eval_locale_record *self, enum locale_field f, size_t i);
struct slice_slice_slice_triple core_eval_locale_record_symbols(struct core_eval_locale_record *self);
struct slice_x10 core_eval_locale_record_digits(struct core_eval_locale_record *self);
// Group from the right with the primary size once, then the secondary size. Compact notation
// needs at least two digits beyond the first group.
void core_eval_locale_record_write_body_in(const struct slice_x10 *digits, struct u8_list int_, struct u8_list frac, size_t least, struct slice_slice_slice_triple arg4, struct buf *out);
struct slice core_eval_locale_record_signed(struct slice pair, bool negative);
void locale_write_pair(struct slice tpl, struct slice a, struct slice b, struct buf *out, void (*f)(void *context, bool, struct buf *), void *context);
// Standalone names in the compiler's locale record, shared with the web publisher.
struct slice_option locale_date_names(struct slice data, struct slice style);
struct core_eval_locale_record locale_record(struct slice data);
// `formatDateRange` from the record `data`. Only a product that calls it links this.
struct plan_value_option locale_format_date_range(struct plan_value_list args, struct slice data);
// A localized entry's value from the record `data`, in the hour cycle `cycle` forces; `None`
// where `super::formatting` would refuse.
struct plan_value_option locale_formatting(enum stdlib f, struct plan_value_list args, struct slice data, struct slice_option cycle);
// `formatDuration` from the record `data`. Only a product that calls it links this.
struct plan_value_option locale_format_duration(struct plan_value_list args, struct slice data);
// `relativeTime` from the record `data`. Only a product that calls it links this.
struct plan_value_option locale_relative_time(struct plan_value_list args, struct slice data);
// Call `write` with the unit forms in one field of the record and the record's digits and sign.
struct slice_option locale_with_words_slice(struct slice data, size_t field, struct slice (*write)(void *context, const struct words *), void *context);
// Call `write` with the unit forms in one field of the record and the record's digits and sign.
struct plan_value_option_option locale_with_words_plan_value_option(struct slice data, size_t field, struct plan_value_option (*write)(void *context, const struct words *), void *context);
bool locale_styled(struct core_eval_locale_record *r, double n, struct slice style, struct slice code, struct size_option exact_digits, struct buf *out);
void locale_compact(struct core_eval_locale_record *r, double n, struct buf *out);
uint32_t locale_category(struct core_eval_locale_record *r, struct u8_list int_, struct u8_list kept);
// The plural category letter of a whole number, from those of 0–199. A missing one is `other`'s.
uint32_t locale_whole_category(struct slice letters, struct u8_list int_);
void locale_fill_into(const struct slice_x10 *digits, struct slice rest, double wall, struct slice names, struct slice periods, struct buf *out);
void locale_write_date(struct core_eval_locale_record *r, double wall, struct locale_field_locale_field_pair arg2, struct buf *out);
void locale_write_time(struct core_eval_locale_record *r, double wall, struct slice_option cycle, bool two, struct buf *out);
struct plan_value locale_day(struct core_eval_locale_record *r, double then, double now, double offset, struct slice mode, struct slice_option cycle);
// ---- engine/core-eval/src/format/mod.rs --------------------------------------------------------

// A `format` entry's value; `None` when `f` is not one, or its arguments don't fit it (a style
// the compiler would have refused). A localized entry's last argument is the format locale: `""`
// (or none) is `en-US`, else a table of `plan` whose format data it reads.
struct plan_value_option format_formatting(enum stdlib f, struct plan_value_list args, const struct plan *plan);
struct f64_option format_num(struct plan_value_list args, size_t i);
struct slice_option format_style(struct plan_value_list args, size_t i);
// `formatDate(input, utcOffset, style)` in `en-US`. Each `en-US` entry is its own function, so a
// product that calls one links that one.
struct plan_value_option core_eval_format_format_date(struct plan_value_list args);
size_t format_name_index(double wall, bool month);
// `formatDateRange(start, end, style)` in `en-US`.
struct plan_value_option format_date_range(struct plan_value_list args);
// `formatDay(then, now, utcOffset, mode)` in `en-US`.
struct plan_value_option format_day(struct plan_value_list args);
// `formatNumber(n, style, code or digits)` in `en-US`.
struct plan_value_option format_number(struct plan_value_list args);
// `formatDuration(ms, style, units)` in the language of `words`.
struct plan_value_option format_duration(struct plan_value_list args, const struct words *words);
// `relativeTime(ms, unit)` in the language of `words`.
struct plan_value_option format_relative_time(struct plan_value_list args, const struct words *words);
// `toFixed(x, digits)`.
struct plan_value_option format_fixed(struct plan_value_list args);
// `formatDecimal(units, digits)`.
struct plan_value_option core_eval_format_decimal(struct plan_value_list args);
// A timestamp's shifted wall time, or a day key's midnight without a zone shift. Both keep the
// formatters' offset and year bounds.
struct f64_option format_date_wall(const struct plan_value *input, double offset);
// The midnights of `formatDateRange`'s two day keys, unless one is invalid.
struct f64_f64_apart_triple_option format_range(struct plan_value_list args);
// `Sep 26, 2026` (`{ dateStyle: "medium" }`), `September 2026` (`{ month: "long", year: "numeric"
// }`), `Sep 26` (`{ month: "short", day: "numeric" }`) or `2026-09-26` (LLP 1102 §3.4: the date
// part of `toISOString`) of a wall time in range. `en-US`'s short months are the first three
// letters of the long ones.
struct slice core_eval_format_date(double wall, enum format_style style);
int64_t format_day_index(double wall);
void decimal_write_str(struct decimal *self, struct slice s);
extern const struct decimal DECIMAL_EMPTY;
// Compact notation truncates the shortest decimal. A value below one has no integer digits when
// choosing the magnitude and precision.
struct size_u8_list_pair decimal_shortest(struct decimal *self, double n);
// Keep the even shortest spelling on a tie, then round half away from zero at the requested
// precision. Slot zero absorbs any carry.
struct u8_list_u8_list_pair decimal_rounded(struct decimal *self, double n, size_t shift, size_t min, size_t max);
struct u8_list_u8_list_pair format_compact_parts(struct u8_list digits, size_t cut);
// `Intl.NumberFormat("en-US", { notation: "compact", roundingMode: "trunc", signDisplay:
// "negative" })`, from the value's shortest decimal digits as ICU reads them: `1.2K`, `999K`,
// `0.29`, `-1.2K`, `0` for `-0`, `10,000T`.
//
// - The suffix is chosen from the unrounded magnitude: K from 10³, M from
//   10⁶, B from 10⁹, T from 10¹² and for everything above.
// - Compact's default precision keeps every integer digit and, below 10,
//   two significant digits; truncation never carries, so the suffix stands.
// - Grouping is `min2`: only an integer part of five digits or more.
// - A non-finite value is `""` (Intl prints `NaN` and `∞`; D7).
struct plan_value format_compact(double n);
// The ISO 4217 codes `formatNumber(n, "currency", code)` takes (LLP 1116 D8), each with its
// `en-US` symbol and fraction digits, as Bun 1.4.2's `Intl.NumberFormat("en-US", { style:
// "currency", currency })` (ICU 78.1) prints them. A symbol that ends in a letter is set apart
// from the number by a no-break space (`CHF 5.00`), as ICU's currency spacing does.
extern const struct slice_slice_u32_triple_list CURRENCIES;
void format_grouped_number(struct builder *out, struct u8_list int_, struct u8_list frac, size_t minimum);
// `formatNumber(n, "decimal" | "currency" | "percent")` (LLP 1116 D8):
// `Intl.NumberFormat("en-US")` with `{}`, `{ style: "currency", currency }` or `{ style:
// "percent" }`, from the value's shortest decimal digits as ICU reads them (`Decimal::rounded`:
// `1.005` is `$1.01`, where `toFixed` says `1.00`):
//
// - `decimal` keeps at most three fraction digits, `currency` exactly the
//   code's, `percent` none after moving the point two places right.
//   Explicit digits override the decimal and percent defaults.
// - the cut rounds half away from zero (`halfExpand`), and may carry into
//   a new integer digit (`999.9995` is `1,000`);
// - the integer part is grouped by threes from four digits;
// - a negative value, `-0` and one that rounds to zero included, is signed
//   before the symbol: `-0`, `-$5.00`, `-0%`;
// - a non-finite value is `""`, as every format's is (D7).
//
// `None` for a style or code the compiler would have refused.
struct plan_value_option format_styled(double n, struct slice style, struct slice code, struct size_option digits);
// A digits argument the compiler admitted (a whole-number literal up to `max`); `None` for any
// other, as for a style it would have refused.
struct u32_option format_digits(double d, uint32_t max);
// JavaScript's `Number.prototype.toFixed(digits)` (ECMA-262 §21.1.3.3), on the exact binary
// value: the integer `n` nearest `|x| × 10^digits`, the larger of two (a tie away from zero), so
// `1.005` at 2 is `1.00`; the sign of any `x < 0` (`-0.001` is `-0.00`, `-0` is `0.00`); `|x| ≥
// 10^21` as `toString` prints it. A non-finite `x` is `""` (D7), where JavaScript prints `NaN` or
// `Infinity`.
struct plan_value format_to_fixed(double x, uint32_t digits);
// `formatDecimal(units, digits)` (LLP 1102 §3.2): the integer `units` of a smallest unit as a
// decimal with `digits` places, exactly; `-0` is `0`; `""` for a count that is not an integer or
// not finite.
struct plan_value core_eval_format_format_decimal(double units, uint32_t digits);
// ---- engine/core-eval/src/format/units.rs ------------------------------------------------------

extern const struct words WORDS_FILE_SIZES;
// Hours, minutes and seconds, then what stands between two parts, the first two of three and the
// last two of three. The long forms follow the short ones.
extern const struct words WORDS_DURATIONS;
// Now, then seconds to years ahead, and the same in the past.
extern const struct words WORDS_RELATIVE_TIMES;
struct words words_english(struct slice forms);
// The form of the unit at `at` for this number. A fraction takes the first form.
struct slice words_form(const struct words *self, size_t at, struct u8_list int_, struct u8_list frac);
// The two sides of a template's number.
struct slice_slice_pair units_around(struct slice template);
// A count of bytes in decimal units, as file managers show it. The unit is that of the rounded
// number, so 999,999 bytes are `1 MB`.
struct slice units_file_size(double bytes, const struct words *words);
// Milliseconds as whole hours, minutes and seconds, without the parts that are zero. A length
// shorter than the smallest unit asked for is shown in seconds.
struct slice_option units_duration(double ms, struct slice style, struct slice units, const struct words *words);
// Milliseconds from now as a rounded count of one unit: the one asked for, or the largest that
// fits. A time that rounds to zero in the unit asked for takes a smaller one. A month and a year
// are the Gregorian calendar's mean ones.
struct slice_option units_relative(double ms, struct slice unit, const struct words *words);
// ---- engine/core-eval/src/keys.rs --------------------------------------------------------------

// The key on the stack, when it has the type its mutation declares.
bool keys_key(struct core_eval_frame *f, const struct core_eval_step *s, struct size_plan_value_pair *out, struct trap *error);
bool keys_send_key(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// The scope answers with the keys of the sends that have not ended.
bool keys_pending_key(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// ---- engine/core-eval/src/lib.rs ---------------------------------------------------------------

// An enclosing region preserves the inner binding or region that raised the trap.
struct trap trap_at(struct trap self, struct read_site site);
struct trap trap_asking(struct trap self, struct question_site site);
struct slice trap_bound(const struct trap *self);
// The evaluation recorded in a failed request's public message.
struct slice trap_request_message(const struct trap *self, const struct plan *plan);
struct slice_option trap_constraint(const struct trap *self);
// Format a trap against the plan that supplied its expression and instruction offset.
struct slice trap_message(const struct trap *self, const struct plan *plan);
// A refusal under the reference's rules, which a text or test-id binding turns into an unset
// value instead of failing its turn.
bool trap_refused(const struct trap *self);
// Values crossing a state or authored argument boundary must be finite. A compiler capture keeps
// the expression's ordinary type.
bool core_eval_check_value(const struct plan *p, uint32_t ty, const struct plan_value *v, bool capture, enum value_error *error);
enum demand demand_merge(enum demand self, enum demand other);
struct resource_part_option resource_part_from_opcode(enum opcode op);
// FailureResource reads through Scope::resource_failure, separately from the part cells.
bool core_eval_reads_resource(enum opcode op);
struct trap core_eval_step_mismatch(const struct core_eval_step *self, enum opcode op);
// Replace the load in a direct page or projected-list length read. Leave the call in place for
// branches that reach it with another list.
void core_eval_step_projected_length(struct core_eval_step *self, uint32_t slot, uint32_t index);
struct core_eval_frame core_eval_frame_new(struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope, struct fuel *fuel);
uint32_t core_eval_frame_wire(const struct core_eval_frame *self, size_t index);
// A table operand of a plan that may not be the one the body came from.
bool core_eval_frame_index(const struct core_eval_frame *self, const struct core_eval_step *s, size_t len, uint32_t *out, struct trap *error);
struct size_option core_eval_frame_arguments(const struct core_eval_frame *self, size_t count);
// Send, command and action prop instructions store the arity in the low 16 bits.
bool core_eval_frame_intent_args(struct core_eval_frame *self, const struct core_eval_step *s, struct plan_value_list *out, struct trap *error);
bool core_eval_frame_pop(struct core_eval_frame *self, size_t pc, struct plan_value *out, struct trap *error);
bool core_eval_frame_top_mut(struct core_eval_frame *self, size_t pc, struct plan_value **out, struct trap *error);
const struct callback_callback *core_eval_frame_active_callback(const struct core_eval_frame *self);
bool core_eval_scratch_run(struct core_eval_scratch *self, struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope, struct plan_value *out, struct trap *error);
bool core_eval_run(struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope, struct plan_value *out, struct trap *error);
// Maximum number of nested derive and component argument evaluations.
enum : size_t { MAX_CALL_DEPTH = 64 };
// List steps and derive calls one evaluation may take.
enum : size_t { MAX_LISTS = 65536 };
enum : size_t { MAX_CALLS = 65536 };
// Evaluate an argument at its caller's depth plus one.
bool core_eval_run_at_depth(struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope, size_t depth, struct plan_value *out, struct trap *error);
bool core_eval_execute(struct core_eval_frame *f, struct plan_value *out, struct trap *error);
bool op_number(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_string(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_load_slot(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_load_shared_derive(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_load(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// A standalone load shares the bytecode evaluator's lexical cut and call limits.
bool op_direct_derive(const struct plan *plan, struct core_eval_scope *scope, uint32_t id, size_t depth, struct plan_value *out, struct trap *error);
bool op_load_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_pending_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_failed_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_current_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_refresh(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_more(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_retry(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_resource(struct core_eval_frame *f, const struct core_eval_step *s, enum resource_part part, struct trap *error);
bool op_demand(struct core_eval_frame *f, const struct core_eval_step *s, enum demand demand, struct trap *error);
bool op_mutation(struct core_eval_frame *f, const struct core_eval_step *s, bool failed, struct trap *error);
bool op_send(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_command(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_call_action_prop(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_native_props(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
bool op_finish(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// Straight-line operations on constants, locals and stack values shared by conditional guards and
// region keys. Keys also admit Unit and Return.
bool core_eval_local_expression(enum opcode op);
// Fixed stack inputs for a step that leaves one value. The caller handles variable arity, control
// flow, local bindings and writes.
struct size_option core_eval_fixed_inputs(enum opcode op);
struct core_eval_operation_slice_pair_option core_eval_select(enum opcode op);
bool core_eval_supported_opcode(enum opcode op);
bool core_eval_supports(struct slice name);
// Canonical `Opcode::Eq` value equality (`LLP 1223.002` D1): IEEE-754 numbers (`NaN === NaN` is
// `false`, `-0.0 === 0.0` is `true`), structural lists/records/options, and exact UTF-16/UTF-8
// strings. Returns `None` on mismatched value kinds.
struct bool_option core_eval_equal(const struct plan_value *a, const struct plan_value *b);
// Whether `a` and `b` are the same object: equal scalars (numbers by bits), or one shared
// allocation (O(1)).
bool core_eval_same(const struct plan_value *a, const struct plan_value *b);
// Substitution preserves the sign of zero, including within records and lists.
bool core_eval_equivalent(const struct plan_value *a, const struct plan_value *b);
// A value as the core retains it: every NaN in it is the one NaN (LLP 1190 C10). A value that
// holds no other NaN is returned as it is, without a copy, after one scan. One that does is made
// again along the way to each such NaN alone: the number, and each list, record and option that
// holds it. Every value beside that way is the allocation it was, so an item of a list is the
// kept item still when another item of the list holds a NaN.
struct plan_value core_eval_one_nan(struct plan_value value);
// ---- engine/core-eval/src/lists.rs -------------------------------------------------------------

// `join(items, separator)` (LLP 1017.003 D4), appended to `out`: the web's `Array.prototype.join`
// over strings, numbers and bools, each printed as `toString` prints it, in at most `limit`
// bytes.
bool lists_join_into(struct plan_value_list items, struct slice separator, size_t limit, struct builder *out, enum join_error *error);
// `xs.concat(ys)`: the items of both, in order.
struct plan_value_list lists_concat(struct plan_value_list xs, struct plan_value_list ys);
// `xs.slice(start, end)`: the items from `start` up to `end`, each index clamped as
// `String.prototype.slice` clamps (`strings::clamp`); an omitted `end` is `Number.MAX_VALUE`, the
// list's end.
struct plan_value_list lists_slice(struct plan_value_list xs, double start, double end);
// Where `xs.includes(x)` finds `x`: the first item SameValueZero equal to it — strings and bools
// by value, numbers by `==` with NaN equal to NaN (`-0` is `0`). The checker gives `includes`
// only strings, numbers and bools.
struct size_option lists_position(struct plan_value_list xs, const struct plan_value *x);
// Where `xs.indexOf(x)` finds `x`: the first item IsStrictlyEqual to it — as `position`, but NaN
// is never found (`-0` is still `0`).
struct size_option lists_index_of(struct plan_value_list xs, const struct plan_value *x);
// How many items `xs.flat()` keeps; `None` when an item is not a list.
struct size_option lists_flat_len(struct plan_value_list xs);
struct plan_value_list lists_flat_with_cap(struct plan_value_list xs, size_t cap);
// `sum(xs)`: `xs.reduce((a, x) => a + x, 0)`, IEEE addition left to right from +0; `None` when an
// item is not a number.
struct f64_option lists_sum(struct plan_value_list xs);
// @ref LLP 1116.016 §5 — `sortBy(xs, x => key, direction)` once its keys are computed (`keys[i]`
// is item `i`'s): the items ordered by key, descending when `descending`, equal keys in input
// order either way. `None` when the lengths differ, a key is neither a number nor text, or the
// keys mix the two.
struct plan_value_list_option lists_sort_by(struct plan_value_list xs, struct plan_value_list keys, bool descending);
// ---- engine/core-eval/src/native_props.rs ------------------------------------------------------

// Read a serialized property by its decoded key. The last value of a repeated key wins.
struct slice_option native_props_string_property(struct slice input, struct slice key);
struct slice_option native_props_serialize(struct plan_value_list pairs);
const struct core_eval_native_props_json *core_eval_native_props_json_get(const struct core_eval_native_props_json *self, struct slice key);
void native_props_parser_ws(struct native_props_parser *self);
struct u8_option native_props_parser_peek(const struct native_props_parser *self);
struct slice_option native_props_parser_field(bool collect, struct native_props_parser *self);
struct core_eval_native_props_json_option native_props_parser_value(bool collect, struct native_props_parser *self, size_t depth);
bool native_props_parser_delimited(struct native_props_parser *self, uint8_t open, uint8_t close, bool (*item)(void *context, struct native_props_parser *), void *context);
bool native_props_parser_lit(struct native_props_parser *self, struct u8_list word);
bool native_props_parser_digits(struct native_props_parser *self);
bool native_props_parser_number(struct native_props_parser *self);
// Read one quoted JSON string or return `None` for malformed input. The inner option borrows
// plain text. For escaped text it is empty, and only callers that set `COLLECT` get the decoded
// value in scratch.
struct slice_option_option native_props_json_string(bool collect, struct slice text, size_t *at, struct builder *scratch);
// ---- engine/core-eval/src/pixels.rs ------------------------------------------------------------

// `steps` are those of `code`, one for each instruction.
struct pixels_option pixels_new(const struct plan *plan, struct u8_list code, struct core_eval_step_list steps);
// `None` when the text is not two finite lengths that a style can hold, or when its evaluation
// traps. The ordinary steps then give the text or the trap.
struct f64_x2_option pixels_run(const struct pixels *self, struct core_eval_scratch *scratch, const struct plan *plan, struct core_eval_scope *scope);
// Leave the length on the stack and pass over the steps that write `skip` texts.
bool pixels_keep(struct core_eval_frame *f, const struct core_eval_step *s, size_t held, size_t skip, struct trap *error);
// ---- engine/core-eval/src/shared.rs ------------------------------------------------------------

// Only a body with its own call or callback warrants a lookup. Follow its inputs through lazy
// component arguments, which can refuse navigation.
bool shared_candidate(const struct plan *plan, uint32_t derive);
// A lone load in an ordinary binding cannot reuse its result. A load in a callback, an arm or
// another derive can run again at the same site.
struct bool_option_list shared_readers(const struct plan *plan);
bool shareable_get(struct shareable *self, const struct plan *plan, uint32_t derive);
void fuel_record(struct fuel *self, struct core_eval_cache_input input);
bool cache_shared_find(const struct cache_shared *self, uint32_t derive, size_t *out, size_t *error);
// Run `body`, or answer with the value an earlier reader of the same frame left. The reader
// subscribes to the same cells and spends the same steps either way.
bool cache_read(struct core_eval_frame *f, uint32_t derive, struct u32_option region, uint16_t cut, bool (*body)(void *context, struct core_eval_frame *, struct plan_value *out, struct trap *error), void *context, struct plan_value *out, struct trap *error);
struct plan_value_option cache_kept(struct core_eval_frame *f, uint32_t derive, struct u32_option region, uint16_t cut);
// ---- engine/core-eval/src/steps.rs -------------------------------------------------------------

// Decode one validated wire instruction using the format's operand table.
bool steps_instruction(struct bytes_reader *r, struct opcode_u64_x3_pair *out, struct trap *error);
bool steps_resolve(struct u8_list bytes, bool counts, bool (*handler)(void *context, enum opcode, struct stdlib_option, struct core_eval_operation *out, struct slice *error), void *context, struct core_eval_step_list *out, struct slice *error);
// Resolve with the compiler's full tables, reporting the symbol for each step.
bool steps_resolve_symbols(struct u8_list bytes, const struct plan *plan, void (*symbol)(void *context, enum opcode, struct stdlib_option, struct slice), void *context, struct core_eval_step_list *out, struct slice *error);
// Dynamic loading for the hostless plan adapter.
bool steps_lower(struct u8_list bytes, struct core_eval_step_list *out, struct slice *error);
// ---- engine/core-eval/src/strings.rs -----------------------------------------------------------

bool strings_count_scalars(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
// JavaScript's `IsLessThan` for two Strings: UTF-16 code units in order, a proper prefix first,
// no locale and no normalization (LLP 1088 D1). Rust's `str` order is code-point order, which
// differs between U+E000… U+FFFF and the astral planes.
int strings_order(struct slice a, struct slice b);
struct strings_built strings_built_new(size_t limit);
bool strings_built_keep(struct strings_built *self, uint32_t c, struct too_long *error);
// A held high half that nothing completed.
bool strings_built_settle(struct strings_built *self, struct too_long *error);
// A well-formed piece: it begins with no low half, so a held high half before it stays lone.
bool strings_built_text(struct strings_built *self, struct slice s, struct too_long *error);
bool strings_built_unit(struct strings_built *self, uint16_t u, struct too_long *error);
bool strings_built_units(struct strings_built *self, struct u16_list units, struct too_long *error);
bool strings_built_finish(struct strings_built self, struct slice *out, struct too_long *error);
// ECMA-262's ToIntegerOrInfinity, then a relative index clamped to `0..=len` as `slice` clamps
// it: NaN is 0, a fraction truncates toward zero, a negative index counts from the end.
size_t strings_clamp(double index, size_t len);
// `String.prototype.slice(start, end)`, well formed (LLP 1088 D2). An omitted `end` is
// `Number.MAX_VALUE`, which clamps as `undefined` does. A slice never grows its input — a cut
// half's U+FFFD is 3 bytes of its pair's 4 — so it needs no bound of its own.
struct slice strings_slice(struct slice s, double start, double end);
struct strings_part_list strings_template(struct slice with);
// Escape only the original input. An unchanged value can keep its storage.
bool strings_escape_html(struct slice text, size_t limit, struct slice_option *out, struct too_long *error);
bool strings_replace_all_opt(struct slice s, struct slice find, struct slice with, size_t limit, struct slice_option *out, struct too_long *error);
// `String.prototype.indexOf(needle)` (LLP 1088 §9.1): the first match's position in UTF-16 code
// units, `-1` for none, 0 for the empty needle. A non-empty needle is well formed, so its matches
// begin on character boundaries: the same first match as in UTF-16, found in UTF-8.
double strings_index_of(struct slice s, struct slice needle);
// How many pieces `split(s, sep)` makes, counted before any is built, so the VM charges their
// list steps first (LLP 1090 D3).
size_t core_eval_strings_pieces(struct slice s, struct slice sep);
// `String.prototype.split(sep)` with a string separator (LLP 1088 §9.1): the pieces between its
// matches, left to right, none overlapping. An empty `sep` splits into code units, each made well
// formed on its own (an astral character's halves are two U+FFFD), and `""` into none.
struct slice_list strings_split(struct slice s, struct slice sep);
#endif
