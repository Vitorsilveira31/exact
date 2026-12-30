// Closed-type inference for Contract.
#ifndef COMPILER_TYPES_H
#define COMPILER_TYPES_H
#include "../plan/plan.h"

// The `let`s a block sees: those in force (declared above, in it or a block around it) and those
// declared below, which it may not read yet.
struct lets {
    struct slice_syntax_span_pair_list bound;
    struct slice_syntax_span_pair_list later;
    struct slice_syntax_span_pair_list patterns;
};

// A component's states, mutations and actions by name, each to its first declaration's index (as
// a scan finds it). Built once for all of a pass's bodies and handlers: a scan for each of them
// is quadratic in a large root.
struct actions_names {
    // The component the names are of.
    const struct ast_component *c;
    struct slice_size_map states;
    struct slice_size_map mutations;
    struct slice_size_map actions;
};

struct actions_cx {
    const struct ast_component *c;
    const struct actions_names *names;
    struct component_types *ct;
    const struct types_shapes *shapes;
    struct sink_sink *sink;
    bool lifted;
    const struct calls_bindings *bindings;
    struct size_list written;
};

enum bounds_wrapper_kind : uint8_t {
    BOUNDS_WRAPPER_OPTION,
    BOUNDS_WRAPPER_LIST,
    BOUNDS_WRAPPER_BOUNDED,
};
// An option or list around a type, as `Shapes::resolve_unbounded` peels it.
struct bounds_wrapper {
    enum bounds_wrapper_kind kind;
    union {
        uint32_t bounded;
    };
};

struct slice_expr_ref_types_scope_ref_pair_map {
    struct slice_expr_ref_types_scope_ref_pair_map_entry *at;
    uint32_t count, room;
};

struct types_ty_list_option_list {
    struct types_ty_list_option *at;
    uint32_t count, room;
};

// What the expanded root's check of a call needs from the expansion.
struct calls_bindings {
    // The expression and scope behind each hidden curried parameter.
    struct slice_expr_ref_types_scope_ref_pair_map curried;
    // The types a lifted callee's own component gave its authored parameters.
    struct types_ty_list_option_list component_params;
};

// A handler also gives the type checker a scope for the curried arguments of unbound siblings.
// These inputs never become arguments of the handler.
struct handlers {
    struct slice_size_map actions;
    struct u32_list instances;
    struct u32_size_size_expr_ref_triple_list_map siblings;
    // A `select` was passed whose value, or whose place in the view, had no type yet.
    bool late_select;
};

struct collections {
    struct collection_decl_list declarations;
    struct syntax_span_collection_write_map writes;
    struct u32_u32_pair_syntax_span_map owners;
    struct syntax_span_slice_syntax_span_map_map results;
    struct syntax_span_set reads;
    struct syntax_span_syntax_span_map names;
    struct slice_syntax_span_map component_spans;
};

// What expansion adds to the root's declarations and view for typechecking.
struct component_expansion {
    struct inline_owner_list_option owners;
    const struct ast_file *file;
    const struct expanded *expanded;
    struct types_ty_list_option_list component_params;
};

struct dependencies {
    struct size_list_list reads;
    struct size_list order;
    struct bool_list cyclic;
};

enum status_ref_kind : uint8_t {
    STATUS_REF_RESOURCE,
    STATUS_REF_MUTATION,
    STATUS_REF_COLLECTION,
    STATUS_REF_WRITE,
};
// The authored identity a status read observes.
struct status_ref {
    enum status_ref_kind kind;
    union {
        // A resource's component index.
        uint32_t resource;
        // A mutation's component index.
        uint32_t mutation;
        // The declaration of an origin collection.
        struct syntax_span collection;
        // The statement that binds a write result.
        struct syntax_span write;
    };
};

// Open-addressed index into `Frame::names`, storing only `u32` positions so building or cloning
// the index never duplicates any name `String`.
struct name_index {
    struct u32_list slots;
};

struct slice_ref_types_ty_triple_list {
    struct slice_ref_types_ty_triple *at;
    uint32_t count, room;
};

struct name_index_option {
    bool some;
    struct name_index value;
};

struct frame_frame {
    struct slice_ref_types_ty_triple_list names;
    // Whether this frame is a region scope (counts toward `Item`/`Bound` depth).
    bool region;
    // Each name's first position, built by the first lookup in a frame of at least
    // `Frame::INDEXED` names (a component's declarations), so a lookup costs the same in a
    // component of ten thousand as of ten.
    struct name_index_option index;
};

// Structured metadata reported for a single dev-only `?` typed hole (`LLP 1223.003` D1).
struct hole_info {
    // Human-readable syntactic context (e.g. `"view node"`, `"press handler"`, `"state
    // count"`).
    struct slice context;
    // Expected type or slot kind (`"number"`, `"string"`, `"view node"`, `"action(string)"`,
    // etc.).
    struct slice expected;
    // Visible in-scope bindings `(name, type)` from innermost to outermost (no `#`/`@`
    // internals).
    struct slice_slice_pair_list in_scope;
    // Type-compatible in-scope candidate identifiers ranked for immediate substitution.
    struct slice_list candidates;
};

struct types_ty_list {
    struct types_ty *at;
    uint32_t count, room;
};

struct types_ty_list_option {
    bool some;
    struct types_ty_list value;
};

enum types_ty_kind : uint8_t {
    TYPES_TY_ENUM,
    TYPES_TY_ID,
    TYPES_TY_TAGGED_ENUM,
    TYPES_TY_NUMBER,
    TYPES_TY_STRING,
    TYPES_TY_BOOL,
    TYPES_TY_UNIT,
    TYPES_TY_OPTION,
    TYPES_TY_LIST,
    TYPES_TY_BOUNDED_LIST,
    TYPES_TY_RECORD,
    TYPES_TY_ACTION,
    TYPES_TY_UNKNOWN,
};
// A closed type.
struct types_ty {
    enum types_ty_kind kind;
    union {
        // A finite vocabulary of strings.
        struct slice_list enum_;
        // An opaque nominal identifier with an explicit wire carrier (`Id<T[,
        // string|number]>`).
        struct {
            struct slice entity;
            enum id_carrier carrier;
        } id;
        // A declared payload-bearing tagged enum (`enum Name`).
        struct slice tagged_enum;
        // `option<T>`
        struct types_ty *option;
        // `list<T>`
        struct types_ty *list;
        // A list with a statically known maximum.
        struct {
            struct types_ty *item;
            uint32_t maximum;
        } bounded_list;
        // A shape, by name.
        struct slice record;
        // An action reference with optional explicit parameter types (`None` = bare
        // `action` wildcard; `Some([])` = explicit `action()`).
        struct types_ty_list_option action;
    };
};

enum expected_kind : uint8_t {
    EXPECTED_ANY,
    EXPECTED_TY,
    EXPECTED_VIEW_NODE,
    EXPECTED_STYLE_VALUE,
    EXPECTED_NUMERIC_OR_STRING,
    EXPECTED_LIST_OF,
    EXPECTED_OPTION_OF,
    EXPECTED_VIEW_EVENT,
    EXPECTED_ACTION_FOR,
};
// Top-down bidirectional expectation pushed into an expression or view hole.
struct expected {
    enum expected_kind kind;
    union {
        // Specific closed type `Ty`.
        struct types_ty ty;
        // The payload declared by a local view.
        struct slice_list view_event;
        // Event handler action for `event` (and optional element `control` tag).
        struct {
            struct slice event;
            struct slice_option control;
        } action_for;
    };
};

struct hole_walker {
    const struct ast_file *file;
    const struct types *types;
    struct syntax_span_hole_info_map *holes;
};

struct size_types_scope_map {
    struct size_types_scope_map_entry *at;
    uint32_t count, room;
};

struct inject_cache {
    struct slice_size_map component_index;
    struct size_types_scope_map scopes;
    // For non-`slot` components, the minimum `(depth, site_depth)` that has already succeeded
    // under a given `(component_index, providers_signature)`. A subsequent visit with the
    // same signature and `depth <= min_depth && site_depth <= min_site_depth` is guaranteed
    // to stay within both depth bounds and check identical injects.
    struct size_u64_pair_u32_size_pair_map checked;
    // Closed-interface components kept unexpanded during frontend checking (`LLP 1243.002`
    // Wave 4): their bodies have zero `provide`/`inject` and are bounded DAGs (<= 16), so
    // their `slot` fills are checked directly in the caller's scope without exponential
    // re-traversal of multi-yield `slot` wrappers.
    struct slice_set unexpanded;
    // With an unexpanded component, those that draw their children. Children passed to
    // another are drawn nowhere and need no provider.
    struct slice_set drawing;
};

struct injects_provider_list {
    struct injects_provider *at;
    uint32_t count, room;
};

// Incremental provider scope: O(1) lookup by name and O(1) signature hash, avoiding O(P) linear
// scans and O(P log P) hashing at every `Node::Use`.
struct provide_env {
    struct injects_provider_list stack;
    struct slice_size_list_map by_name;
    // Incremental generation counter per distinct provider-frame stack shape. Two sibling
    // uses at the same provider frame share the exact same `sig` in O(1).
    uint64_t sig;
    struct u64_list sig_stack;
};

struct injects_provider {
    const struct ast_binding *binding;
    struct types_ty ty;
    uint64_t ty_hash;
    bool computed_action;
};

struct frame_frame_shared_list {
    struct frame_frame **at;
    uint32_t count, room;
};

// A stack of scopes: component declarations at the bottom, then action parameters or region
// frames.
struct types_scope {
    struct frame_frame_shared_list frames;
    bool probing;
    bool action;
    struct slice component;
    struct syntax_span_u32_pair_list write_ids;
    struct size_list_option action_captures;
    struct u32_list paginated;
    struct size_types_ty_map *send_keys;
};

// Only explicit slot bindings augment the caller's providers (LLP 1243.002 D4).
struct injects_fill {
    struct ast_node_list nodes;
    struct types_scope scope;
    struct injects_provider_list provides;
    struct injects_provider_list exposes;
    struct injects_fill *outer;
};

struct syntax_span_types_ty_map {
    struct syntax_span_types_ty_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_types_ty_pair_list_map {
    struct slice_slice_types_ty_pair_list_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_slice_types_ty_pair_list_pair_list_map {
    struct slice_slice_slice_types_ty_pair_list_pair_list_map_entry *at;
    uint32_t count, room;
};

struct slice_types_ty_list_types_ty_pair_map {
    struct slice_types_ty_list_types_ty_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_types_ty_option_list_map {
    struct slice_types_ty_option_list_map_entry *at;
    uint32_t count, room;
};

struct slice_types_ty_u8_list_pair_map {
    struct slice_types_ty_u8_list_pair_map_entry *at;
    uint32_t count, room;
};

struct type_error_list {
    struct type_error *at;
    uint32_t count, room;
};

// The shapes a file declares.
struct types_shapes {
    // Checked app route table, when declared. @ref LLP 1038 D2/D3.
    struct route_table_option routes;
    // Declared router slot name (`routes <slot>`), when declared.
    struct slice_option route_slot;
    struct syntax_span_types_ty_map route_returns;
    // Split rows in plan order, independent of the position of their parent route.
    struct slice_size_map route_splits;
    // Components bound directly to declarative routes (`LLP 1212` D2).
    struct slice_set route_components;
    // Components that `empty=` names. They read the router and do not assign it.
    struct slice_set route_empties;
    // All route occurrences of a screen, when the table includes fragments.
    struct slice_size_list_map route_mounts;
    // Declared typed path parameters `(route_name, param_name) -> kind` (`LLP 1209` D2).
    struct slice_slice_pair_route_param_kind_ast_map route_param_kinds;
    // Declared typed query parameters `(route_name, query_name) -> kind` (`LLP 1212` D2).
    struct slice_slice_pair_route_param_kind_ast_map route_query_kinds;
    // Declared tab root route names (`LLP 1212` E5).
    struct slice_set route_tabs;
    // Root resource slot and record type behind the reserved media name.
    struct u32_slice_pair *media_viewport;
    // The names besides `map`'s and `tagged_enums`' that a new type could not take.
    struct slice_set taken;
    // Each loaded file's own names for others' types (`File::call_scopes`).
    struct u32_slice_slice_pair_list_map call_scopes;
    // Shape name → fields in order.
    struct slice_slice_types_ty_pair_list_map map;
    // Lazily populated field-name → position index per wide shape
    // (`records::ShapeFieldIndexes`).
    struct shape_field_indexes *field_indexes;
    // Declared payload-bearing `enum`s: name → variants `(variant, [(field, ty)])`.
    struct slice_slice_slice_types_ty_pair_list_pair_list_map tagged_enums;
    // The shapes the app declares, which `Shape(field=…)` builds (LLP 1035.005.000 D3); the
    // compiler's own are left out.
    struct slice_set declared;
    // `fn` name → (parameter types, result type) (LLP 1017 P5).
    struct slice_types_ty_list_types_ty_pair_map fns;
    // A declared `source`'s name → its parameters' types (`declared.rs`).
    struct slice_types_ty_option_list_map declared_sources;
    // Validated build-time `data` bindings: name → (resolved type, canonical
    // `Value::to_bytes()`) (`LLP 1234`). Stored as `Arc<[u8]>` so `Shapes` / `Checked` remain
    // `Send + Sync` across thread boundaries.
    struct slice_types_ty_u8_list_pair_map static_data;
    // Calls that name no component's action wherever expansion copies them: those in prop
    // defaults, and those another component writes to a standard function the root shadows.
    struct syntax_span_set unbound_calls;
    // Input reads by the span of the type annotation or substituted string.
    struct syntax_span_types_ty_map defaulted_inputs;
    // Which attribute names set style rows (lowering's table): their branches may mix a
    // number and a string, one CSS value space.
    bool (*style_attr)(struct slice);
    // The app's strings tables, when it has them (LLP 1060 D1).
    struct strings_strings *strings;
    // Action name → the first component that declares it: a statement naming one out of its
    // scope is told where it is (LLP 1089 D10).
    struct slice_slice_map actions;
    // An action or `fn` named like a standard function → what it is and where it is declared
    // (`shadows`).
    struct slice_slice_pair_slice_syntax_span_pair_map shadows;
    // Shape name → how deep its values can nest (LLP 1090 D2), once every shape's fields are
    // known.
    struct slice_u32_map depths;
    // Call statements refused as ambiguous (LLP 1089 D1): never checked as host commands too,
    // so their refusal is the only one.
    struct syntax_span_set ambiguous;
    // The sounds the app declares, by path (LLP 1096 D1): a literal `playSound` source names
    // one.
    struct slice_set sounds;
    // The native modules' sends that answer nothing, by program-unique name: a statement
    // naming one sends it (LLP 1133.004 D5).
    struct slice_set effects;
    struct slice_slice_slice_list_map_shared_map view_events;
    // Where `x.length` reads a record's field (`lists::LengthReads`).
    struct length_reads *lengths;
    // Nominal shape resolved for each `base with { ... }` span
    // (`records::RecordUpdateShapes`).
    struct record_update_shapes *record_updates;
    // Which `?.` reads an option (`optional_chain::OptionalReads`).
    struct syntax_span_bool_map *optional_reads;
    // Set while the expanded root is checked: a comparison a substituted child body makes is
    // flagged here, and judged as written (`enums::check_authored_root`).
    bool *expanded_comparison;
    // Expression spans where a number-carried `Id<T, number>` widens to string.
    struct syntax_span_set *id_prints;
    // Set by a read of each of `selection::POINTER_FIELDS`
    // (`selection::drop_unread_pointer`).
    struct bool_x2 *reads_pointer;
    // Set by reads of the built-in `ExactTime`'s optional fields; `None` when the app
    // declares the record itself.
    struct bool_x2 *reads_clock;
    bool track_list_maxima;
    bool shadows_array;
    struct collections *collections;
    // Declarations refused without stopping the check: each field of an origin collection's
    // row the origin cannot hold. A full check reports them with its own; a reader of the
    // declarations alone reports them as its refusals.
    struct type_error_list refused;
};

enum ref_kind : uint8_t {
    REF_SLOT,
    REF_DERIVE,
    REF_RESOURCE,
    REF_MUTATION,
    REF_ACTION,
    REF_PROP,
    REF_PARAM,
    REF_ITEM,
    REF_INDEX,
    REF_BOUND,
    REF_LOCAL,
};
// What a name refers to.
struct ref {
    enum ref_kind kind;
    union {
        // A state slot, by index in the component.
        uint32_t slot;
        // A derive, by index.
        uint32_t derive;
        // A resource, by index.
        uint32_t resource;
        // A mutation, by index (its value is `option<T>`).
        uint32_t mutation;
        // An action, by index.
        uint32_t action;
        // A prop, by index.
        uint32_t prop;
        // An action parameter, by index.
        uint32_t param;
        // A `for` item, `depth` region frames out (0 = innermost).
        uint32_t item;
        // A `for` item's position, `depth` region frames out (LLP 1062 D8).
        uint32_t index;
        // A `match` binding, `depth` region frames out.
        uint32_t bound;
        // A name an inline `match` expression binds; the index is lowering's.
        uint32_t local;
    };
};

struct types_ty_list_list {
    struct types_ty_list *at;
    uint32_t count, room;
};

struct u32_syntax_span_pair_types_ty_list_option_map {
    struct u32_syntax_span_pair_types_ty_list_option_map_entry *at;
    uint32_t count, room;
};

// The inferred types of one component's declarations.
struct component_types {
    // The component's name.
    struct slice name;
    // Prop types, in declaration order.
    struct types_ty_list props;
    // Slot types.
    struct types_ty_list slots;
    // Derive types.
    struct types_ty_list derives;
    // Resource types (their declared shapes).
    struct types_ty_list resources;
    // Mutation reply types, `T` (the name reads as `option<T>`).
    struct types_ty_list mutations;
    // Scalar send keys by mutation index.
    struct size_types_ty_map *send_keys;
    // Action parameter types, per action.
    struct types_ty_list_list actions;
    // The data seam's signatures (LLP 1027 D2): for each source name a `resource` or a `send`
    // uses, its parameter types and result type, unified across every use — a disagreement is
    // `type-source-signature`.
    struct slice_types_ty_list_types_ty_pair_map sources;
    struct u32_syntax_span_pair_types_ty_list_option_map surfaces;
};

struct component_types_list {
    struct component_types *at;
    uint32_t count, room;
};

// Everything the checker learned.
struct types {
    // Shapes.
    struct types_shapes shapes;
    // Per component, in file order.
    struct component_types_list components;
};

// A checked component file and the exact expansion its types describe. Later passes borrow this
// result instead of repeating component expansion.
struct types_checked {
    // Authored declarations, retained for scopes and source locations.
    const struct ast_file *file;
    // Inferred types, including the expanded root's lifted declarations.
    struct types types;
    // The root and row ownership used during inference.
    struct expanded expanded;
};

struct list_maximum_length {
    uint32_t min;
    struct u32_option max;
};

// How each `x.length` resolved, by its span (@ref LLP 1116.015 D2): the parser writes `length(x)`
// for it, and the checker reads a record's `length` field instead when the receiver is a record
// whose shape has one. What writes the expression out again without types (the Lean embedding,
// `contract lean`) asks `Shapes::reads_length_field`; lowering decides by the type it compiles.
struct length_reads {
    struct syntax_span_set fields;
    struct syntax_span_set counts;
};

enum match_kind_kind : uint8_t {
    MATCH_KIND_OUTCOME,
    MATCH_KIND_TAGGED_ENUM,
    MATCH_KIND_STRING_ENUM,
    MATCH_KIND_STRING,
    MATCH_KIND_UNKNOWN,
};
// Resolved kind of a multi-arm `match` subject.
struct match_kind {
    enum match_kind_kind kind;
    union {
        // Unshadowed `resource` or `mutation` outcome.
        struct {
            struct slice name;
            bool is_mutation;
            bool has_gate;
            struct types_ty ok_ty;
        } outcome;
        // Declared payload-bearing `enum`.
        struct slice tagged_enum;
        // String-vocabulary `enum<...>`.
        struct slice_list string_enum;
    };
};

enum mismatch_kind : uint8_t {
    MISMATCH_ARITY,
    MISMATCH_ARGUMENT,
};
// Why a handler cannot receive a declared view event.
struct mismatch {
    enum mismatch_kind kind;
    union {
        // The parameter type and the incompatible event argument.
        struct {
            const struct types_ty *type;
            struct slice name;
        } argument;
    };
};

// Which way a value crosses between Contract and a package's declaration.
enum flow : uint8_t {
    // A Contract value of the type, given where the declaration is.
    FLOW_GIVEN,
    // A value of the declaration, received where the type is.
    FLOW_RECEIVED,
};

struct posts_targets {
    struct slice_set canvases;
    struct slice_set frames;
    bool dynamic_frames;
    bool has_frames;
};

// Lazily built `field_name -> position` cache per shape, keyed by shape name and validated
// against the shape's current field count so test-only mutations to `Shapes::map` never observe a
// stale index.
struct shape_field_indexes {
    struct slice_size_slice_size_map_shared_pair_map by_shape;
};

// How each `base with { ... }` resolved its nominal shape, by its span (`LLP 1249` D2): consumers
// without a full expression type environment (`contract lean` and `RefinementChecker`) query
// `Shapes::record_update_shape`; lowering compiles `base` directly and reads its returned
// `Ty::Record`.
struct record_update_shapes {
    struct syntax_span_slice_map by_span;
};

enum fields_kind : uint8_t {
    FIELDS_RECORD,
    FIELDS_UPDATE,
    FIELDS_ADD,
    FIELDS_PUT,
    FIELDS_SET,
};
struct fields {
    enum fields_kind kind;
    union {
        struct slice add;
        // `set`'s named fields: any subset of the fields other than this key.
        struct slice set;
    };
};

// IEEE-754 binary64 interval with explicit `NaN` tracking (`LLP 1223.002` D3).
//
// `not_nan == false` means `NaN` is possible (even if `lo`/`hi` are finite). Infinities are
// tracked directly by `lo == -inf` / `hi == +inf`. A value is proved finite iff `not_nan &&
// lo.is_finite() && hi.is_finite()`.
struct interval {
    double lo;
    double hi;
    bool not_nan;
};

// Abstract emptiness domain for both `string` and `T[]` / `T[N]` (`LLP 1223.002` D3).
enum seq_fact : uint8_t {
    SEQ_FACT_UNKNOWN,
    SEQ_FACT_EMPTY,
    SEQ_FACT_NON_EMPTY,
};

struct var_fact {
    struct interval num;
    enum seq_fact seq;
};

struct slice_var_fact_map {
    struct slice_var_fact_map_entry *at;
    uint32_t count, room;
};

struct refinements_checker {
    const struct ast_file *file;
    const struct types *types;
    struct refinement_target_scalar_refinement_ref_map by_target;
    struct slice_var_fact_map fn_summaries;
    // Declared state invariants. Branches copy only overrides and locals.
    struct slice_var_fact_map states;
    struct sink_sink *sink;
};

enum path_part_kind : uint8_t {
    PATH_PART_TEXT,
    PATH_PART_SEGMENT,
    PATH_PART_QUERY,
};
// Keep the encoder separate from authored calls, which can resolve to app functions.
struct path_part {
    enum path_part_kind kind;
    union {
        // Literal path or query punctuation and names.
        struct slice text;
        // A value subject to route segment validation and encoding.
        const struct expr *segment;
        // A value encoded as a URI component.
        const struct expr *query;
    };
};

struct reserved_pattern {
    struct slice path;
    struct route_path_param_decl_list types;
    struct slice_list_option pages;
};

enum reserved_constant_kind : uint8_t {
    RESERVED_CONSTANT_NUMBER,
    RESERVED_CONSTANT_TEXT,
};
struct reserved_constant {
    enum reserved_constant_kind kind;
    union {
        double number;
        struct slice text;
    };
};

// A typed rejection.
struct type_error {
    // Stable id.
    struct slice id;
    // What went wrong.
    struct slice message;
    // Where.
    struct syntax_span span;
    bool dependent;
};

struct syntax_span_hole_info_map {
    struct syntax_span_hole_info_map_entry *at;
    uint32_t count, room;
};

struct u32_syntax_span_pair_types_ty_list_option_map_option {
    bool some;
    struct u32_syntax_span_pair_types_ty_list_option_map value;
};

// Collect independent errors in discovery order. Keep a dependent diagnostic only when there is
// no earlier error to explain it.
struct sink_sink {
    struct type_error_list errors;
    struct syntax_span_hole_info_map holes;
    struct u32_syntax_span_pair_types_ty_list_option_map_option surfaces;
};

struct json_val_list {
    struct json_val *at;
    uint32_t count, room;
};

struct slice_json_val_pair_list {
    struct slice_json_val_pair *at;
    uint32_t count, room;
};

enum json_val_kind : uint8_t {
    JSON_VAL_NULL,
    JSON_VAL_BOOL,
    JSON_VAL_NUM,
    JSON_VAL_STR,
    JSON_VAL_ARR,
    JSON_VAL_OBJ,
};
// Parsed strict RFC 8259 JSON AST with preserved key order and duplicate-key rejection.
struct json_val {
    enum json_val_kind kind;
    union {
        bool bool_;
        double num;
        struct slice str;
        struct json_val_list arr;
        struct slice_json_val_pair_list obj;
    };
};

struct slice_slice_pair_json_val_map {
    struct slice_slice_pair_json_val_map_entry *at;
    uint32_t count, room;
};

struct static_data_validator {
    struct slice_slice_pair_json_val_map defaults;
    const struct types_shapes *shapes;
    struct slice_slice_pair_scalar_refinement_ref_map field_refinements;
    struct slice display;
    struct syntax_span span;
    size_t nodes;
};

struct json_parser {
    struct slice src;
    struct u8_list bytes;
    size_t pos;
    struct slice display;
    struct syntax_span span;
};

// Compile-time pure constant evaluator for inline `data NAME: T = expr` (`LLP 1254.001` D1).
struct inline_eval {
    const struct types_shapes *shapes;
    struct slice_slice_pair_scalar_refinement_ref_map field_refinements;
    struct slice display;
    size_t nodes;
};

// The app's strings tables (LLP 1060 D1), as the driver read them.
struct strings_strings {
    // The locale every `t` is checked against and every table falls back to.
    struct slice base;
    // Locale → key → text, the base's table included.
    struct slice_slice_slice_map_map tables;
};

// The HTML/SVG attribute or host sink receiving a URL string.
enum url_sink : uint8_t {
    // HTML anchor/link `href` or navigation target.
    URL_SINK_HREF,
    // Raster image `src` sink.
    URL_SINK_IMAGE_SRC,
    // HTML `<video>` / `<audio>` `src` sink.
    URL_SINK_MEDIA_SRC,
    // SVG `<use href>` or `<image href>` sink.
    URL_SINK_SVG_HREF,
};

enum url_refusal_kind : uint8_t {
    URL_REFUSAL_FORBIDDEN_SCHEME,
    URL_REFUSAL_DISALLOWED_DATA_URL,
    URL_REFUSAL_SCHEME_RELATIVE,
    URL_REFUSAL_UNDECLARED_SCHEME,
    URL_REFUSAL_CONTROL_CHARACTER,
};
// Named reason why a URL value was refused by `admit_url_scheme`.
struct url_refusal {
    enum url_refusal_kind kind;
    union {
        // Scheme is unconditionally forbidden (`javascript`, `vbscript`) even if listed
        // as a declared custom scheme.
        struct slice forbidden_scheme;
        // The URL uses a scheme outside the sink's built-in and declared custom
        // allow-list.
        struct slice undeclared_scheme;
    };
};

struct slice_ref_types_ty_triple {
    struct slice first;
    struct ref second;
    struct types_ty third;
};

struct size_types_ty_map {
    struct size_types_ty_map_entry *at;
    uint32_t count, room;
};

struct slice_types_ty_pair_list {
    struct slice_types_ty_pair *at;
    uint32_t count, room;
};

struct slice_types_ty_pair {
    struct slice first;
    struct types_ty second;
};

struct slice_slice_types_ty_pair_list_pair_list {
    struct slice_slice_types_ty_pair_list_pair *at;
    uint32_t count, room;
};

struct slice_slice_types_ty_pair_list_pair {
    struct slice first;
    struct slice_types_ty_pair_list second;
};

struct types_ty_list_types_ty_pair {
    struct types_ty_list first;
    struct types_ty second;
};

struct types_ty_option_list {
    struct types_ty_option *at;
    uint32_t count, room;
};

struct types_ty_option {
    bool some;
    struct types_ty value;
};

struct types_ty_u8_list_pair {
    struct types_ty first;
    struct u8_list second;
};

struct expr_ref_types_scope_ref_pair {
    const struct expr *first;
    const struct types_scope *second;
};

struct type_error_option {
    bool some;
    struct type_error value;
};

struct ref_types_ty_list_option_pair {
    struct ref first;
    struct types_ty_list_option second;
};

struct ref_types_ty_list_option_pair_option {
    bool some;
    struct ref_types_ty_list_option_pair value;
};

struct stmt_ref_types_scope_pair_list {
    struct stmt_ref_types_scope_pair *at;
    uint32_t count, room;
};

struct stmt_ref_types_scope_pair {
    const struct stmt *first;
    struct types_scope second;
};

struct u32_u8_pair_types_scope_map {
    struct u32_u8_pair_types_scope_map_entry *at;
    uint32_t count, room;
};

struct u32_u8_pair_types_scope_map_bool_pair {
    struct u32_u8_pair_types_scope_map first;
    bool second;
};

struct unit_type_error_result {
    bool ok;
    union {
        struct type_error error;
    };
};

struct unit_type_error_result_option {
    bool some;
    struct unit_type_error_result value;
};

struct type_error_syntax_span_pair {
    struct type_error first;
    struct syntax_span second;
};

struct type_error_syntax_span_pair_option {
    bool some;
    struct type_error_syntax_span_pair value;
};

struct size_type_error_pair_list {
    struct size_type_error_pair *at;
    uint32_t count, room;
};

struct size_type_error_pair {
    size_t first;
    struct type_error second;
};

struct types_scope_option {
    bool some;
    struct types_scope value;
};

struct types_scope_option_type_error_list_pair {
    struct types_scope_option first;
    struct type_error_list second;
};

struct types_ty_type_error_result {
    bool ok;
    union {
        struct types_ty value;
        struct type_error error;
    };
};

struct types_ty_type_error_result_option {
    bool some;
    struct types_ty_type_error_result value;
};

struct expr_ref_types_ty_option_map {
    struct expr_ref_types_ty_option_map_entry *at;
    uint32_t count, room;
};

struct types_ty_types_ty_pair {
    struct types_ty first;
    struct types_ty second;
};

struct expr_ref_types_scope_pair {
    const struct expr *first;
    struct types_scope second;
};

struct types_scope_types_scope_pair {
    struct types_scope first;
    struct types_scope second;
};

struct types_scope_types_scope_pair_option {
    bool some;
    struct types_scope_types_scope_pair value;
};

struct types_scope_option_types_scope_pair {
    struct types_scope_option first;
    struct types_scope second;
};

struct types_ty_ref_types_ty_ref_pair {
    const struct types_ty *first;
    const struct types_ty *second;
};

struct types_ty_ref_slice_option_pair {
    const struct types_ty *first;
    struct slice_option second;
};

struct types_ty_ref_slice_option_pair_option {
    bool some;
    struct types_ty_ref_slice_option_pair value;
};

struct size_types_ty_ref_pair {
    size_t first;
    const struct types_ty *second;
};

struct size_types_ty_ref_pair_option {
    bool some;
    struct size_types_ty_ref_pair value;
};

struct reserved_constant_option {
    bool some;
    struct reserved_constant value;
};

struct path_part_list {
    struct path_part *at;
    uint32_t count, room;
};

struct slice_types_ty_pair_x2 {
    struct slice_types_ty_pair at[2];
};

struct slice_json_val_pair {
    struct slice first;
    struct json_val second;
};

struct slice_types_ty_list_map {
    struct slice_types_ty_list_map_entry *at;
    uint32_t count, room;
};

struct types_checked_type_error_list_result {
    bool ok;
    union {
        struct types_checked value;
        struct type_error_list error;
    };
};

struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair {
    struct types_checked_type_error_list_result first;
    struct syntax_span_hole_info_map second;
};

struct slice_ref_types_ty_triple_option {
    bool some;
    struct slice_ref_types_ty_triple value;
};

struct ref_types_ty_ref_pair {
    struct ref first;
    const struct types_ty *second;
};

struct ref_types_ty_ref_pair_option {
    bool some;
    struct ref_types_ty_ref_pair value;
};

struct slice_types_ty_pair_list_option {
    bool some;
    struct slice_types_ty_pair_list value;
};

struct hole_info_option {
    bool some;
    struct hole_info value;
};

struct slice_var_fact_map_types_scope_pair {
    struct slice_var_fact_map first;
    struct types_scope second;
};

struct var_fact_option {
    bool some;
    struct var_fact value;
};

struct slice_var_fact_map_list {
    struct slice_var_fact_map *at;
    uint32_t count, room;
};

struct status_ref_option {
    bool some;
    struct status_ref value;
};

struct u32_types_ty_size_triple_option_list {
    struct u32_types_ty_size_triple_option *at;
    uint32_t count, room;
};

struct u32_types_ty_size_triple {
    uint32_t first;
    struct types_ty second;
    size_t third;
};

struct u32_types_ty_size_triple_option {
    bool some;
    struct u32_types_ty_size_triple value;
};

struct u32_u8_pair_u32_types_scope_pair_map {
    struct u32_u8_pair_u32_types_scope_pair_map_entry *at;
    uint32_t count, room;
};

struct u32_types_scope_pair {
    uint32_t first;
    struct types_scope second;
};

struct slice_slice_types_ty_list_map_map {
    struct slice_slice_types_ty_list_map_map_entry *at;
    uint32_t count, room;
};

struct types_option {
    bool some;
    struct types value;
};

struct bool_slice_types_ty_list_map_pair {
    bool first;
    struct slice_types_ty_list_map second;
};

struct slice_types_ty_list_map_option {
    bool some;
    struct slice_types_ty_list_map value;
};

struct slice_types_ty_ref_map {
    struct slice_types_ty_ref_map_entry *at;
    uint32_t count, room;
};

struct types_checked_option {
    bool some;
    struct types_checked value;
};

struct ast_node_list_types_scope_ref_pair_list {
    struct ast_node_list_types_scope_ref_pair *at;
    uint32_t count, room;
};

struct ast_node_list_types_scope_ref_pair {
    struct ast_node_list first;
    const struct types_scope *second;
};

struct types_checked_option_syntax_span_slice_pair_list_pair {
    struct types_checked_option first;
    struct syntax_span_slice_pair_list second;
};

struct types_ty_u64_option_pair {
    struct types_ty first;
    struct u64_option second;
};

struct types_ty_u64_option_pair_option {
    bool some;
    struct types_ty_u64_option_pair value;
};

struct ast_file_ref_types_ref_expanded_ref_triple {
    const struct ast_file *first;
    const struct types *second;
    const struct expanded *third;
};

struct plan_code_types_ty_pair {
    struct plan_code first;
    struct types_ty second;
};

struct slice_expr_list_size_types_ty_list_tuple {
    struct slice first;
    struct expr_list second;
    size_t third;
    struct types_ty_list fourth;
};

struct expr_types_ty_pair {
    struct expr first;
    struct types_ty second;
};

struct expr_types_ty_pair_option {
    bool some;
    struct expr_types_ty_pair value;
};

struct u32_u32_types_scope_slice_option_option_tuple {
    uint32_t first;
    uint32_t second;
    struct types_scope third;
    struct slice_option_option fourth;
};

struct u32_types_scope_slice_option_option_triple {
    uint32_t first;
    struct types_scope second;
    struct slice_option_option third;
};

struct u32_u32_types_scope_types_scope_tuple {
    uint32_t first;
    uint32_t second;
    struct types_scope third;
    struct types_scope fourth;
};

struct u32_types_ty_pair {
    uint32_t first;
    struct types_ty second;
};

struct u32_types_ty_pair_option {
    bool some;
    struct u32_types_ty_pair value;
};

struct expr_ref_types_scope_ref_pair_option {
    bool some;
    struct expr_ref_types_scope_ref_pair value;
};

struct u32_u32_u32_u32_tuple_hole_info_map {
    struct u32_u32_u32_u32_tuple_hole_info_map_entry *at;
    uint32_t count, room;
};

struct types_expanded_pair {
    struct types first;
    struct expanded second;
};

struct types_expanded_pair_option {
    bool some;
    struct types_expanded_pair value;
};

struct types_ref_expanded_ref_pair {
    const struct types *first;
    const struct expanded *second;
};

struct size_types_ty_map_entry {
    size_t key;
    struct types_ty value;
};

struct syntax_span_types_ty_map_entry {
    struct syntax_span key;
    struct types_ty value;
};

struct slice_slice_types_ty_pair_list_map_entry {
    struct slice key;
    struct slice_types_ty_pair_list value;
};

struct slice_slice_slice_types_ty_pair_list_pair_list_map_entry {
    struct slice key;
    struct slice_slice_types_ty_pair_list_pair_list value;
};

struct slice_types_ty_list_types_ty_pair_map_entry {
    struct slice key;
    struct types_ty_list_types_ty_pair value;
};

struct slice_types_ty_option_list_map_entry {
    struct slice key;
    struct types_ty_option_list value;
};

struct slice_types_ty_u8_list_pair_map_entry {
    struct slice key;
    struct types_ty_u8_list_pair value;
};

struct u32_syntax_span_pair_types_ty_list_option_map_entry {
    struct u32_syntax_span_pair key;
    struct types_ty_list_option value;
};

struct slice_expr_ref_types_scope_ref_pair_map_entry {
    struct slice key;
    struct expr_ref_types_scope_ref_pair value;
};

struct syntax_span_hole_info_map_entry {
    struct syntax_span key;
    struct hole_info value;
};

struct u32_u8_pair_types_scope_map_entry {
    struct u32_u8_pair key;
    struct types_scope value;
};

struct expr_ref_types_ty_option_map_entry {
    const struct expr *key;
    struct types_ty_option value;
};

struct size_types_scope_map_entry {
    size_t key;
    struct types_scope value;
};

struct slice_slice_pair_json_val_map_entry {
    struct slice_slice_pair key;
    struct json_val value;
};

struct slice_types_ty_list_map_entry {
    struct slice key;
    struct types_ty_list value;
};

struct slice_var_fact_map_entry {
    struct slice key;
    struct var_fact value;
};

struct u32_u8_pair_u32_types_scope_pair_map_entry {
    struct u32_u8_pair key;
    struct u32_types_scope_pair value;
};

struct slice_slice_types_ty_list_map_map_entry {
    struct slice key;
    struct slice_types_ty_list_map value;
};

struct slice_types_ty_ref_map_entry {
    struct slice key;
    const struct types_ty *value;
};

struct u32_u32_u32_u32_tuple_hole_info_map_entry {
    struct u32_u32_u32_u32_tuple key;
    struct hole_info value;
};

#include "support.h"

// ---- contract/types/src/account.rs -------------------------------------------------------------

bool account_partition(const struct ast_file *file, struct type_error *error);
bool account_other(struct slice name, struct syntax_span span, struct type_error *error);
bool account_resource(const struct resource_decl *r, const struct types_ty *ty, const struct types_shapes *shapes, struct type_error *error);
bool account_fields(struct slice name, const struct types_ty *result, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/actions.rs -------------------------------------------------------------

// A match arm may be unreachable to the type probe until a handler types its subject.
void actions_names_discover_keys(const struct actions_names *self, struct component_types *ct);
struct actions_names actions_names_new(const struct ast_component *c);
// Check an action's body, recording each statement's refusal and moving on. A lifted action's
// `let` may spell a root name its child never saw.
struct size_list actions_check_body(const struct ast_action *action, const struct types_scope *scope, const struct actions_names *names, struct component_types *ct, const struct types_shapes *shapes, const struct calls_bindings *bindings, struct sink_sink *sink);
void actions_cx_block(struct actions_cx *self, struct stmt_list stmts, const struct types_scope *scope, const struct lets *outer);
// A `let`'s name: new in its block, and naming nothing already in scope.
bool actions_cx_declare(const struct actions_cx *self, struct slice name, struct syntax_span span, struct slice_syntax_span_pair_list here, const struct types_scope *scope, struct type_error *error);
struct slice_syntax_span_pair actions_cx_write_shadow(const struct actions_cx *self, struct slice name, struct syntax_span action, struct ref binding, const struct lets *lets);
bool actions_cx_stmt(struct actions_cx *self, const struct stmt *stmt, const struct types_scope *scope, const struct lets *lets, struct type_error *error);
// A read of a `let` declared below it, in this block or one around it: statements run in order,
// and a local is read only after its line.
struct type_error_option actions_read_too_early(const struct stmt *stmt, const struct types_scope *scope, const struct lets *lets);
// The names `e` reads, outside the binders written inside it.
void actions_names(const struct expr *e, struct slice_list *bound, struct slice_syntax_span_pair_list *out);
// ---- contract/types/src/activities.rs ----------------------------------------------------------

bool activities_send(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, const struct types_ty *result, struct syntax_span span, struct type_error *error);
// The optional update arguments have fixed types, including a bare `none`. Lowering uses the same
// types for the send's baked argument descriptors.
struct types_ty_option activities_option_type(struct slice name, size_t index);
// ---- contract/types/src/bounds.rs --------------------------------------------------------------

// The deepest a value may nest: the runner's `MAX_VALUE_DEPTH`.
enum : uint32_t { MAX_TYPE_DEPTH = 64 };
// Resolve `t` before `Shapes::bounded` measures it. The options and lists around a type are
// peeled in a loop, so a deep chain of them takes no native frame for each.
bool types_shapes_resolve_unbounded(const struct types_shapes *self, const struct type_expr *t, struct types_ty *out, struct type_error *error);
// How deep a value of `t` can nest: 0 for a scalar, one more than what it holds for an option,
// list or record. `?` and an action are 0. A shape not yet measured counts 1, the least it can
// be.
uint32_t types_shapes_depth(const struct types_shapes *self, const struct types_ty *t);
// Measure every shape once its fields are known; shapes are acyclic (`type-shape-recursive`), so
// each is measured from the ones it holds. The walk keeps its own stack: a chain of thousands of
// shapes is measured, and then refused as too deep, without exhausting the native one.
void types_shapes_measure_shapes(struct types_shapes *self);
// Refuse `t` if no target could hold a value of it as the runner does.
bool types_shapes_bounded(const struct types_shapes *self, const struct types_ty *t, struct syntax_span span, struct type_error *error);
// Whether a new type can have the name.
bool types_shapes_is_free(const struct types_shapes *self, struct slice name);
// `name`, or the first of `name2`, `name3`, … that a new type can have.
struct slice types_shapes_free_name(const struct types_shapes *self, struct slice name);
// The type `name` as the file at `at` calls it.
struct slice types_shapes_local_name(const struct types_shapes *self, struct slice name, struct syntax_span at);
// The names of `file` that share a type's namespace and are no shape or tagged enum: string
// enums, `data`, `fn`s, modules, and what each loaded file calls a `use`d name.
struct slice_set bounds_taken(const struct ast_file *file);
// ---- contract/types/src/calls.rs ---------------------------------------------------------------

// An internal call cannot be captured by an authored function or action.
#define BUILTIN_FLAT TEXT("builtin flat")
// `map`, as `BUILTIN_FLAT` is `flat`.
#define BUILTIN_MAP TEXT("builtin map")
// A value for an optional field: an option stays as it is, and any other value is wrapped.
#define BUILTIN_SOME TEXT("builtin some")
// Resolve a call after authored names have been checked.
struct stdlib_option calls_resolve_stdlib(struct slice name);
// Check the literal name of a declared split.
bool calls_split_name(const struct expr *name, struct slice call, const struct types_shapes *shapes, struct type_error *error);
// Root slots and guards run before the split resource settles. A file function can call other
// functions but cannot read the root's derives.
struct slice_syntax_span_pair_option calls_split_read(const struct ast_file *file, const struct types_shapes *shapes, const struct expr *expr);
bool calls_infer_call(struct slice name, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// The prefix of a lifted action's capture parameters.
#define TYPES_CALLS_CAPTURE TEXT("@capture:")
struct size_list_option calls_captures(const struct ast_component *c);
size_t types_scope_action_captures(const struct types_scope *self, struct ref target);
// A new roster entry must leave scoped actions callable (LLP 1038 D3). Resolve the same binding
// when checking arguments and inferring a call.
struct ref_types_ty_list_option_pair_option calls_action_binding(struct slice name, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes);
// The first call of an action inside `e`, at any depth.
struct slice_syntax_span_pair_option calls_inside(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes);
// An action called for its value in one of `stmt`'s expressions: `let x = save()`, or a call
// inside an expression (`type-call-value`). A call's own arguments are `action_arg`'s.
struct type_error_option calls_called_for_value(const struct stmt *stmt, const struct types_scope *scope, const struct types_shapes *shapes);
bool calls_contains_action(const struct types_ty *ty);
// Each argument against its parameter's type.
bool calls_arg_types(struct slice callee, struct expr_list args, struct types_ty_list params, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
bool calls_argument_type(struct slice callee, const struct expr *arg, const struct types_ty *pt, const struct types_scope *scope, const struct types_shapes *shapes, bool binding, struct type_error *error);
// A call of an action prop or injected action in its component's scope, before lifting resolves
// it (D7): its arguments are values of the types its declaration gives, all of them when it gives
// any.
bool calls_prop_args(struct slice name, struct types_ty_list_option params, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// A call's own arguments, then the arguments curried where the action was passed, against the
// callee's parameters after its captures (D8). The callee's body is checked as its own action.
//
// A lifted action's call of its own component was checked in its component. The expanded root
// rechecks an argument written in the call when the root types the parameter with another scalar
// kind than the component did. A curried argument is compared in its binding's scope, where
// expansion recorded it (`Expanded::curried_args`).
bool calls_check(const struct stmt *stmt, bool lifted, const struct actions_names *names, const struct component_types *ct, const struct types_scope *scope, const struct types_shapes *shapes, const struct calls_bindings *bindings, struct type_error *error);
// Note a body that cannot be refined until its subject has a type.
void handlers_skip(struct handlers *self, struct ast_node_list body);
struct handlers handlers_new(const struct ast_component *c, const struct expanded *expanded);
void handlers_refine_siblings(struct handlers *self, size_t ai, struct stmt_list body, const struct types_scope *scope, const struct types_shapes *shapes, struct component_types *ct);
// Visit calls in the expanded body until one matches.
bool types_calls_any_call(struct stmt_list body, bool (*visit)(void *context, struct slice), void *context);
// Each call in `body` (not in a call's body: that is its callee's own), with the scope where it
// stands: what `refine` types parameters from.
void calls_each_call(struct stmt_list body, const struct types_scope *scope, const struct types_shapes *shapes, struct stmt_ref_types_scope_pair_list *out);
// The calls in `c`'s action bodies give an untyped parameter of the callee its type, as a
// handler's arguments do (D8): `action move(dr, dc)` called only as `move(1, 0)`. A child can
// supply a capture to an action lifted before it. Revisit that action when the capture becomes
// known so it can forward the type to its own callee.
void calls_refine(const struct ast_component *c, struct component_types *ct, const struct types *types, struct handlers *names);
// `-exact-label` unquoted, which reads as a minus and an unknown name: a platform token is a
// string. Not when a name in scope ends at a later hyphen (`-exact-a-exact-b`): that reads as a
// subtraction missing its spaces, which the unknown name's own refusal says. The span runs from
// the minus through the name.
struct type_error_option calls_unquoted_token(enum un_op op, const struct expr *inner, const struct types_scope *scope, struct syntax_span minus);
struct type_error calls_unknown_function(struct slice name, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span);
// ---- contract/types/src/checks.rs --------------------------------------------------------------

// Whether a roster parameter admits `t`. The roster table spells three parameters `any`; each is
// held to the values its runner entry reads, so a call that would fail at runtime (`isEmpty(5)`)
// is refused here instead. (`length` is `lists::infer_length`'s.)
bool checks_roster_accepts(enum stdlib f, struct slice spec, const struct types_ty *t);
// The parameter of `f` that takes minutes east of UTC, or the name of an IANA zone.
struct size_option checks_offset_param(enum stdlib f);
// Whether text is a language tag such as `en-US`, `ja` or `zh-Hans`, the web's first argument for
// a format. Zone names match in any case, and no zone but `gb`, `nz` and their longer forms
// starts as a tag does. Three letters alone may be a zone, such as `utc`.
bool checks_names_a_language(const struct expr *arg);
// Parameter `i` of `f`, which the roster spells `spec`, as a refusal spells it.
struct slice checks_roster_spelling(enum stdlib f, size_t i, struct slice spec);
// Reject recursive functions without revisiting completed subgraphs.
bool checks_check_function_cycles(const struct ast_file *file, struct type_error *error);
// Check compatibility without constructing a discarded merged type.
bool checks_can_unify(const struct types_ty *a, const struct types_ty *b);
// Format the already-resolved signature only after an arity refusal.
struct slice checks_call_arity(struct slice name, size_t given, struct slice_list params);
struct type_error types_shapes_unknown_type(const struct types_shapes *self, struct slice name, struct syntax_span span);
struct type_error types_shapes_unknown_field(const struct types_shapes *self, struct slice shape, struct slice field, struct syntax_span span, const struct types_scope *scope);
// Reject shape cycles before lowering recursively materializes plan types. The walk keeps its own
// stack, so a long acyclic chain of shapes reaches the depth refusal instead of exhausting the
// native one.
bool checks_check_shape_cycles(const struct ast_file *file, const struct types_shapes *shapes, struct type_error *error);
// The lexical scope at each expanded region arm, by tag and arm, whose subject types now, and
// whether every region's subject typed. A region over a list a later write completes (`state
// items = []`) is skipped, with all it holds: the view check refuses a list that never types
// (@ref LLP 1088 D6's two repros, without its fixed point).
struct u32_u8_pair_types_scope_map_bool_pair checks_owner_scopes(const struct ast_component *c, const struct component_types *ct, const struct types *types);
// The scopes of the arms owning lifted bindings that evaluate inside regions.
struct u32_u8_pair_types_scope_map checks_owned_scopes(const struct ast_component *c, const struct component_types *ct, const struct types *types, struct inline_owner_list owners);
// Infer each lifted child state's initializer where its instance is created: in its use site's
// scope, after derives and resources have types, so it may read them, a row's item, a `match`
// binding, and every earlier state (LLP 1017 P4c).
bool checks_infer_owned_state_initializers(const struct ast_component *c, struct component_types *ct, const struct types *types, struct inline_owner_list_option owners, struct type_error *error);
bool checks_collect_owner_scopes(struct ast_node_list nodes, const struct types_scope *scope, const struct types_shapes *shapes, struct u32_u8_pair_types_scope_map *scopes);
// A host command's name and arguments (`name(args)` in an action body).
bool checks_check_command(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct slice component, struct syntax_span span, struct type_error *error);
// Check a view, recording each attribute's refusal and moving on. A region whose subject does not
// type has no scope for its body, which is then left to the next run.
void checks_check_view(struct ast_node_list nodes, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// One element attribute's value.
bool checks_check_attr(const struct ast_attr *a, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
bool checks_condition(const struct expr *cond, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
struct type_error checks_option_field_error(const struct types_ty *opt_ty, const struct types_ty *inner, struct slice field, const struct types_shapes *shapes, struct syntax_span span);
struct type_error checks_option_compare_error(const struct types_ty *ta, const struct types_ty *tb, struct syntax_span span);
// ---- contract/types/src/checks/commands.rs -----------------------------------------------------

// The three pickers' positional arguments (LLP 1069.010 D2): an element id, then `multiple` (a
// bool) for `showOpenFilePicker` or `suggestedName` (a string) for `showSaveFilePicker`.
bool commands_picker_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// `saveFile(id, from, suggestedName)` (LLP 1069.010 D3): three strings, positional. Whether
// `from` is granted is the host's to refuse. Or the file's text itself, `saveFile(id, text=…,
// suggestedName=…)`, so exporting what is on screen is one press: the names are `share`'s `text`
// and `showSaveFilePicker`'s `suggestedName`.
bool commands_save_file_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// `share(title=, text=, html=, url=, files=)` (LLP 1069.003 D1; LLP 1125 D12): the Web Share
// API's member names, named only, at least one of `text`, `url` and `files`; each a string but
// `files`, a list of strings. `html` is a second version of `text`, which a receiver of plain
// text gets. A literal file is an `app:/` path or an element's `"#id"`. Whether `url` is absolute
// and whether the grants cover a path are the host's to refuse: a value is not known here.
bool commands_share_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// The parameter types of a `share` that a mutation sends, in the order of the plan (LLP
// 1069.003).
bool commands_share_send(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, const struct types_ty *result, struct syntax_span span, struct types_ty_list *out, struct type_error *error);
// `files=`: a list of strings; a literal list shares something, and each literal entry is an
// `app:/` path or an `"#id"` (LLP 1125 D12).
bool commands_share_files(const struct expr *value, const struct types_ty *t, struct type_error *error);
// `scrollIntoView("list-id", key, block=, inline=, behavior=, row=)` (LLP 1070.000 §1): a
// virtualized list's `id`, any string, a row key, and the web's `ScrollIntoViewOptions` by name
// with literal values; `row=` names an inner list's outer row. Lowering checks literal targets in
// the expanded view, and the host finds a computed one. With one positional argument,
// `scrollIntoView("element-id", block=, inline=, behavior=)` is `Element.scrollIntoView()` on any
// element by its HTML `id`, as `focus("id")` names one: its scroll containers, innermost first,
// then the page; the host finds it. `then=action(values)` runs once with how that call ended.
bool commands_into_view_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// `then=action` or `then=action(values)`. Lowering holds the action to its parameters.
bool commands_then_option(struct slice id, const struct expr *value, struct syntax_span at, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// A positive pixel size is fixed. A percentage follows the host's size (LLP 1121 D6) and `medium`
// restores it (LLP 1069.000 D3). Check literals and every enum member here. The runtime checks
// computed sizes.
bool commands_root_font_size_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/checks/midi.rs ---------------------------------------------------------

#define SEND TEXT("`sendMIDI(output, [144, 60, 100], at=performanceNow() + 100)` (144 is 0x90, a note-on on channel 1): an output's `id` from `exactMIDI().outputs`, the bytes of one or more whole MIDI 1.0 messages (no running status, no SysEx), then `at=` (runner milliseconds, now if left out) by name")
// The two commands' arguments.
bool midi_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// A number written in the source, negated or not.
struct f64_option midi_literal(const struct expr *e);
// Why `bytes` are not whole MIDI 1.0 messages, the runner's rule (`exact_runner::midi::message`):
// each a whole number 0–255; a status byte, then its data bytes (below 0x80); no running status;
// SysEx and the undefined status bytes refused.
struct slice_option midi_malformed(struct f64_list bytes);
// ---- contract/types/src/checks/observe.rs ------------------------------------------------------

// Checks `observe(name[, Shape(key=value)[, severity]])`, `observeAttributes(Shape(key=value))`
// and `observeError(message[, "TypeName"])`.
bool observe_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/checks/open_url.rs -----------------------------------------------------

// One or two strings, positional.
bool open_url_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/checks/permission.rs ---------------------------------------------------

// Three strings, positional; `mode` is `"read"` or `"readwrite"`, as the File System Access API's
// `FileSystemHandle.requestPermission({mode})` takes it.
bool permission_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/checks/sounds.rs -------------------------------------------------------

#define SOUNDS_PLAY TEXT("`playSound(\"assets/kit/hat.wav\", at=performanceNow() + 100, gain=0.8, group=\"hat\", playbackRate=1.5, pan=-0.5)`: a declared sound, then `at=` (runner milliseconds, now if left out), `gain=` (0–1, 1 if left out), `group=`, `playbackRate=` (0.25–4, 1 if left out), `pan=` (−1 left to 1 right, 0 if left out) and `loop=` (`true` repeats it until `stopSounds` or its page is left) by name")
#define SOUNDS_STOP TEXT("`stopSounds()` ends every voice still sounding or waiting; `stopSounds(group=\"hat\")` ends that group's")
// The four commands' arguments.
bool sounds_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// `haptic(kind)`: one string, each literal it can be, through `?:`, `match` and `let`, a kind.
bool sounds_haptic(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// The string literals a value can be, through `?:`, `match` and `let`.
void sounds_literals(const struct expr *e, struct slice_syntax_span_pair_list *out);
bool sounds_play(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// A literal gain, playback rate, pan or ramp is refused outside its range, as a literal `volume`
// is; a computed one is clamped by the runner (D2; LLP 1125 D10; D14).
bool sounds_in_range(struct slice option, const struct expr *value, struct type_error *error);
bool sounds_set(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
bool sounds_hits(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
bool sounds_stop(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// A number written in the source, negated or not.
struct f64_option sounds_literal(const struct expr *e);
// The refusal for an undeclared literal, naming the declared sounds nearest it, by edit distance.
struct slice checks_sounds_undeclared(struct slice path, struct slice_set declared);
// ---- contract/types/src/checks/values.rs -------------------------------------------------------

// `glassGroup`'s value: a number, the literal `"auto"` (typed as the number it lowers to), or a
// choice between them, through a `let` a shared derive makes. A number beside a string a
// component's prop forwards is unknown here; lowering sees the value expanded, the forwarded
// `"auto"` a literal.
bool values_glass_group_value(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Whether a value is a spacing as written: `"auto"`, a number, or a choice of them — so a `let`
// binding one is rewritten and one binding a condition is not.
bool checks_values_spacing_tree(const struct expr *e);
// A style row is one CSS value space — a length or a keyword — so a style attribute's ternary or
// `match` may put a number in one arm and a string in the other; lowering checks each literal
// against the row and the runner converts each value; `none` clears a row, as a one-sided class
// does. Arms that disagree otherwise are refused as any expression's are. A `let` around the
// choice (a shared derive's or prop's) leaves its arms the value's.
bool checks_values_style_value(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// ---- contract/types/src/closed.rs --------------------------------------------------------------

struct slice_option closed_root_element_tag(struct ast_node_list view);
struct slice_list closed_direct_use_targets(const struct ast_component *c);
// Check whether `c` is a strictly closed-interface component that can be checked once without
// syntactic expansion during `contract_types::check_with_sites`.
bool closed_is_closed_candidate(const struct ast_file *file, const struct ast_component *c, const struct component_types *ct);
// Count how many static use sites target each component across the root, declared route screens,
// and all reachable components, plus detect whether the call graph contains a high-fanout or deep
// `slot` chain that would blow up full expansion.
struct slice_size_map_bool_pair closed_reachable_stats(const struct ast_file *file, const struct types *types);
// Check whether every `Node::Use` of `closed` across `file` sits in a plain container context
// (never under `button`, `dialog`, `svg`, `table`, `a11y-merge`, `popover`, etc.) and supplies
// every required prop with a concrete action/value shape, so unexpanded checking is 100%
// equivalent to full expansion for both `contract_types` and `contract_lower`.
struct slice_set closed_all_sites_plain_and_complete(const struct ast_file *file, struct slice_set closed);
// Select the set of closed-interface components in `file` that should stay unexpanded during
// frontend typechecking (`expand_checked_selective`) to prevent $O(2^D)$ `slot` blowup and $O(U
// \cdot |C|)$ frontend expansion on large apps (`LLP 1243.002` D4 / Wave 4).
//
// Conservative by design:
// - Only activates when the program has no `contextTarget` anchors, no collections, no
//   refinements/asserts/previews/holes/chrome that rely on full expansion, and when at least
//   one closed component either participates in a multi-yield `slot` DAG (defeating $O(2^D)$)
//   or has high static reuse ($\ge 8$ uses, defeating $O(U \cdot |C|)$).
// - Routed apps are admitted too: route components themselves stay expanded while repeated
//   closed-interface children used across screens stay unexpanded.
struct slice_set closed_select_unexpanded(const struct ast_file *file, const struct types *types);
// The components that supply the root element of a page: those that a route names, and those at
// the root of such a component's view. This element carries its visit's `navigationKey`, which a
// body shared by several pages cannot read.
struct slice_set closed_page_roots(const struct ast_file *file, const struct types *types);
// Notes the component and those that supply its root, and returns the slots there.
struct slice_option_list closed_supply(struct slice name, const struct ast_file *file, struct slice_slice_option_list_map *found);
void closed_root_slots(const struct ast_node *node, const struct ast_file *file, struct slice_slice_option_list_map *found, struct slice_option_list *slots);
// ---- contract/types/src/collections.rs ---------------------------------------------------------

const struct collection_decl *collections_collection(const struct collections *self, struct slice name, struct syntax_span span);
struct status_ref_option collections_status(const struct collections *self, struct slice name, struct syntax_span span);
struct syntax_span_option collections_result(const struct collections *self, struct slice name, struct syntax_span span);
bool collections_foreign_result(const struct collections *self, struct slice component, struct slice name, struct syntax_span span);
// Whether a write can bind its generated id in its action block.
bool types_shapes_named_origin_add(const struct types_shapes *self, struct syntax_span site);
// Resolve `<write>.id` in the component that authored the reference. The caller checks whether
// that write is in scope at this point.
struct syntax_span_option types_shapes_write_id_site(const struct types_shapes *self, const struct expr *expr);
// Refuse the second collection and return the first declaration's location.
struct type_error_syntax_span_pair_option collections_collection_count_error(struct collection_decl_ref_list declarations);
// Each field of an origin collection's row shape that the origin cannot hold, refused at its
// declaration. A row holds strings, numbers and bools in this slice; a string enum and an `Id`
// are carried as one of them.
struct type_error_list collections_unheld_fields(const struct ast_file *file, const struct types_shapes *shapes);
bool collections_declare(const struct ast_file *file, const struct types_shapes *shapes, struct collections **out, struct type_error *error);
bool collections_result_name_error(struct slice name, struct syntax_span span, struct type_error *error);
struct type_error collections_window_error(struct slice name, struct syntax_span span);
bool collections_check_placements(const struct collections *collections, const struct expanded *expanded, const struct ast_file *file, struct type_error *error);
bool collections_check_write(const struct collection_write *write, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span site, struct slice_syntax_span_pair (*shadow)(void *context, struct ref), void *context, struct type_error *error);
// ---- contract/types/src/collections/bindings.rs ------------------------------------------------

bool collections_check_bindings(const struct collections *self, const struct ast_component *component, struct type_error *error);
bool collections_bindings_statements(struct stmt_list stmts, bool (*binding)(void *context, struct slice, struct syntax_span, struct type_error *error), void *binding_context, bool (*expression)(void *context, const struct expr *, struct type_error *error), void *expression_context, struct syntax_span (*named)(void *context, struct syntax_span), void *named_context, struct type_error *error);
// ---- contract/types/src/component.rs -----------------------------------------------------------

struct component_expansion component_expansion_checked(const struct expanded *expanded, const struct ast_file *file, const struct types *types);
// Check one component, recording each refusal in `sink` and carrying on with `?` wherever a type
// could not be found, so one run reports every independent mistake (a consequence of an earlier
// one mentions `?`, and the sink drops it).
struct component_types component_check_component(const struct ast_component *c, const struct types *types, struct inline_owner_list_option owners, struct sink_sink *sink);
// `check_component`, an untyped action parameter taking the type `inferred` gives it (by action,
// then parameter) where it has one: what the expanded root's uses inferred, when the root is
// checked again as written.
struct component_types component_check_component_with(const struct ast_component *c, const struct types *types, struct inline_owner_list_option owners, struct types_ty_list_list inferred, struct sink_sink *sink);
size_t component_declaration_count(const struct ast_component *c);
struct component_types component_check_component_expanded(const struct ast_component *c, const struct types *types, const struct component_expansion *expansion, struct types_ty_list_list inferred, struct sink_sink *sink);
void types_scope_enter_body(struct types_scope *self, const struct ast_action *action, struct types_ty_list params);
void types_scope_push_name(struct types_scope *self, struct slice_ref_types_ty_triple name);
// Change the type of the bottom frame's `index`th name in place.
void types_scope_retype(struct types_scope *self, size_t index, struct types_ty ty);
void types_scope_retype_written(struct types_scope *self, const struct ast_component *c, const struct component_types *ct, struct size_list written);
// An action prop or inject named like an app `fn`, where the component calls that name in an
// expression: `subst_expr` can replace the call's head with the supplied name, although the
// checker resolved the app fn. A handler's own call (`press=name(…)`) is the action's both ways,
// and a name only handlers use, or nothing does, clashes with nothing.
struct type_error_option component_hides_fn(const struct ast_component *c, const struct syntax_ast_param *p, const struct types_ty *ty, struct slice kind, const struct types_shapes *shapes);
// The attributes whose value is a handler: an action named, or called with its leading arguments
// (lowering's `AttrTarget::Handler`).
bool component_handler_attr(struct slice name);
// Whether `name` is the action that `bind=` writes.
bool component_is_bind_setter(struct slice name);
// Keep only inferred slot and key types. Report errors once both have settled.
struct bool_bool_pair component_probe_writes(const struct actions_names *names, struct component_types *ct, const struct types *types);
bool component_refine_params_from_view(struct ast_node_list nodes, const struct types_scope *scope, const struct ast_component *c, struct handlers *names, struct component_types *ct, const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted, struct type_error *error);
bool component_refine_each(struct slice var, struct slice_option index, const struct expr *list, struct ast_node_list body, const struct types_scope *scope, const struct ast_component *c, struct handlers *names, struct component_types *ct, const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted, struct type_error *error);
bool component_refine_match(const struct expr *subject, const struct slice_ast_node_list_pair *some, struct ast_node_list none, const struct types_scope *scope, const struct ast_component *c, struct handlers *names, struct component_types *ct, const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted, struct type_error *error);
bool component_refine_match_arms(const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, const struct types_scope *scope, const struct ast_component *c, struct handlers *names, struct component_types *ct, const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted, struct type_error *error);
bool component_refine_let(struct slice name, const struct expr *value, struct ast_node_list body, const struct types_scope *scope, const struct ast_component *c, struct handlers *names, struct component_types *ct, const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted, struct type_error *error);
// A state's initializer's type. A declared type (`state n: number = …`, LLP 1116.015 D2) is
// checked here, where a refusal can name the state.
bool component_state_type(const struct ast_binding *s, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Normalization puts dependencies before their readers. A state still following its reader
// belongs to the same cycle (LLP 1172.013 E2). Leave unknown names to inference for its near-name
// suggestion.
struct type_error_option component_initializer_scope(const struct ast_component *c, size_t i, const struct types_scope *scope, const struct types_shapes *shapes);
// A curried action reference, `action(args)`: the leading parameters bound, the rest left to the
// event; its type is what remains.
bool component_action_call(struct slice name, struct ref target, struct types_ty_list_option params, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// ---- contract/types/src/component/captures.rs --------------------------------------------------

// Siblings that read the same capture share its type (LLP 1089 D7).
void captures_share_captures(const struct ast_component *c, struct component_types *ct);
// The refusal of a hidden capture nothing typed: no action of its use is bound or called. It
// names the prop's binding (`tell=note`) and the action that calls the prop, never the capture,
// which no author wrote.
struct type_error captures_untyped_capture(const struct ast_component *c, struct slice capture, struct syntax_span declared);
// The first name in `e` the component declares: state a placeholder's arguments may not read (LLP
// 1048.003 D6).
struct slice_syntax_span_pair_option captures_reads_state(const struct expr *e, const struct types_scope *scope);
struct types_scope captures_state_scope(const struct ast_component *c, const struct component_types *ct);
// An empty list or option can get its type from a write. Replay later initializers in dependency
// order so copies and calls see the new type.
void captures_revisit_initializers(const struct ast_component *c, struct component_types *ct, const struct types *types, struct inline_owner_list_option owners, struct sink_sink *sink);
// ---- contract/types/src/component/derives.rs ---------------------------------------------------

struct dependencies dependencies_new(const struct ast_component *c);
// Derives to a fixpoint, so order does not matter and `?` fills. Each is inferred after the
// derives it reads, and its type enters the scope at once, so a set without a cycle settles in
// one round (and one to confirm) rather than one round per link of a chain.
void dependencies_settle(const struct dependencies *self, const struct ast_component *c, struct component_types *ct, const struct types *types);
void dependencies_check(const struct dependencies *self, const struct ast_component *c, struct component_types *ct, struct types_scope *scope, const struct types *types, struct sink_sink *sink);
// ---- contract/types/src/declared.rs ------------------------------------------------------------

// Record each declared `source`'s parameter types, `None` for one that does not resolve, which
// lowering refuses.
void declared_record(const struct ast_file *file, struct types_shapes *shapes);
// The type of `source`'s declared parameter `index` when it accepts `arg`, inferred as `t`.
// Another argument keeps its own type, which lowering refuses as `type-source-declared`.
struct types_ty_option declared_argument(const struct expr *arg, size_t index, struct slice source, const struct types_ty *t, const struct types_scope *scope, const struct types_shapes *shapes);
// ---- contract/types/src/decorations.rs ---------------------------------------------------------

void decorations_declare(struct types_shapes *shapes);
// ---- contract/types/src/each.rs ----------------------------------------------------------------

// Add the cursor or list element only to the request scope. A refused parameter still binds as
// `?` so the arguments can be checked.
struct types_scope_option_type_error_list_pair each_args_scope(const struct resource_decl *r, const struct types_scope *scope, const struct types_shapes *shapes);
// Both `for` and `pages` expose a list of source replies.
struct types_ty each_visible(const struct resource_decl *r, struct types_ty reply);
// The source returns one reply even when the resource accumulates them.
struct types_ty each_answer(const struct resource_decl *r, const struct types_ty *read);
// A resource's `when` (LLP 1161.002 D1) sees no private cursor.
bool each_gate(const struct resource_decl *r, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// ---- contract/types/src/enums.rs ---------------------------------------------------------------

bool enums_contains(const struct types_ty *ty);
// Check an already inferred expression against its declared constraints.
bool enums_accepts_expr(const struct types_ty *want, const struct expr *expr, const struct types_ty *have, const struct types_scope *scope, const struct types_shapes *shapes);
bool enums_accepts_write(const struct types_ty *want, const struct expr *expr, const struct types_ty *have, const struct types_scope *scope, const struct types_shapes *shapes);
bool enums_accepts(const struct types_ty *want, const struct expr *expr, const struct types_ty *have, const struct types_scope *scope, const struct types_shapes *shapes, bool writer);
// An operand of `==` or `!=`, inferred so that a string literal on the other side is judged
// against it: a list literal's items, and a `some`'s value, item by item, before the list or
// option could widen them.
bool enums_operand(const struct expr *e, const struct expr *opposite, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// A string literal compared with a value of `ty` is one of its enum's members. A comparison with
// a value that is not a literal is not judged: a dynamic string may be wider than the enum.
bool enums_compare_literal(const struct types_ty *ty, const struct expr *expr, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// The expanded root reads each child's body with its uses' arguments in place of its props, which
// can turn a string read into a literal or narrow it to an enum. When it flagged such a
// comparison, the root is checked again as written (its actions' parameters as its uses inferred
// them), and only a comparison the root itself wrote is refused; each child's own were judged
// when it was checked alone.
void enums_check_authored_root(const struct ast_file *file, const struct expanded *expanded, struct types *types, struct sink_sink *sink);
// Run `check` over expressions written as they read, with no child body substituted in (route
// guards, asserts, previews), with every enum comparison judged on the spot instead of deferred
// to the authored root.
void enums_as_written(struct types *types, void (*check)(void *context, const struct types *), void *context);
// `; did you mean "m"?` when `value` most plausibly misspells one member `m` (the same letters in
// another case, or one spelling edit away), and nothing when no member or two do: a refusal never
// guesses.
struct slice enums_meant(struct slice value, struct slice_list members);
// The literal in `expr` that `want`'s enum refuses, and the member it misspells, as a clause to
// append to a refusal; empty when there is none.
struct slice enums_rejection(const struct types_ty *want, const struct expr *expr);
// An assignment diagnostic keeps the rejected literal visible through wrappers.
struct slice enums_assignment_error(struct slice target, const struct types_ty *want, const struct expr *expr, const struct types_ty *have);
// A state's initializer that does not fit its declared type, worded as an assignment's refusal
// is.
struct slice enums_initializer_error(struct slice state, const struct types_ty *want, const struct expr *expr, const struct types_ty *have);
struct slice_option enums_rejected(const struct types_ty *want, const struct expr *expr);
// ---- contract/types/src/failure.rs -------------------------------------------------------------

// Resolve a status operand in the scope of its authored occurrence.
struct status_ref_option types_scope_status_ref(const struct types_scope *self, struct slice name, struct syntax_span span, const struct types_shapes *shapes);
// The record `failure(x)` answers, in the order the runner builds it: a code from the closed
// vocabulary the grammar lists, the message the agent's `state.failed` shows, then the reason the
// source's error named.
void failure_declare(struct types_shapes *shapes);
// The type of `failed(x)` (`bool`), `failure(x)` (`option<Failure>`), `pending(x)` or
// `current(x)` (`bool`), or `None` when `name` is none of them. The operand names the resource,
// mutation, collection or write being observed (LLP 1161.001 and LLP 1172.026.006).
struct types_ty_type_error_result_option failure_check(struct slice name, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes);
// ---- contract/types/src/frame.rs ---------------------------------------------------------------

struct name_index name_index_build(struct slice_ref_types_ty_triple_list names);
// Return the first binding or the empty slot where it belongs.
size_t name_index_slot(const struct name_index *self, struct slice_ref_types_ty_triple_list names, struct slice name);
struct frame_frame frame_frame_new(struct slice_ref_types_ty_triple_list names, bool region);
// The position of `name`'s first entry, as a scan from the front finds it.
struct size_option frame_frame_find(struct frame_frame *self, struct slice name);
// Add a name at the end. Every later entry goes through here, so a built index takes it too
// (where the name is new: the first still wins).
void frame_frame_push_name(struct frame_frame *self, struct slice_ref_types_ty_triple entry);
// ---- contract/types/src/frame_commands.rs ------------------------------------------------------

bool frame_commands_is(struct slice name);
bool frame_commands_command_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/frames.rs --------------------------------------------------------------

// A `for`'s frame over a list typed `list`: its item the `t` of `[t]`, not known for any other
// type, and its position when named. Lowering and the design server's write check push it alike.
void types_scope_push_each_of(struct types_scope *self, struct slice item, struct slice_option index, struct types_ty list);
// A `match`'s `some` arm's frame over a subject typed `subject`: its binding the `t` of `t?`, not
// known for any other type.
void types_scope_push_some_of(struct types_scope *self, struct slice name, struct types_ty subject);
// A region's frame that binds nothing: an `if`'s arms, a `match`'s `none` arm.
void types_scope_push_none(struct types_scope *self);
// A `let`'s frame: its name, the local `index`, typed `ty`.
void types_scope_push_let(struct types_scope *self, struct slice name, uint32_t index, struct types_ty ty);
// `obj.name`'s position and type, `obj` a value typed `obj`: a field of its record, as
// `expr::compile` reads `Expr::Member` and the design server's write check types it; `None` for a
// non-record or a missing field.
struct size_types_ty_ref_pair_option types_shapes_member(const struct types_shapes *self, const struct types_ty *obj, struct slice name);
// ---- contract/types/src/geometry.rs ------------------------------------------------------------

// What `scrollMetrics` answers: the numbers of a `scroll` event, in its order.
#define GEOMETRY_METRICS TEXT("ScrollMetrics")
// What `graphemes` lists.
#define GRAPHEME TEXT("Grapheme")
// Whether the app declares a type of this name. That type stays, and the call that answers the
// compiler's is refused.
bool geometry_declares(const struct ast_file *file, struct slice name);
// Declare `Grapheme`, what `graphemes(text)` lists: a segment of `Intl.Segmenter`.
void geometry_declare_grapheme(const struct ast_file *file, struct types_shapes *shapes);
// The record both reads answer, in the order the runner builds it: the border box, then whether
// it is provisional or unavailable.
void geometry_declare(const struct ast_file *file, struct types_shapes *shapes);
// Refuse a geometry read outside an action, and a computed id for `measure`.
bool geometry_check_call(enum stdlib f, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/held.rs ----------------------------------------------------------------

// Resolve a written type that holds a value (a shape's field, a state, a resource's or mutation's
// shape, a parameter), refusing `action` anywhere in it. `holder` names the declaration for the
// refusal.
bool types_shapes_resolve_value(const struct types_shapes *self, const struct type_expr *t, struct slice holder, struct types_ty *out, struct type_error *error);
bool types_shapes_resolve_value_with(const struct types_shapes *self, const struct type_expr *t, struct slice (*holder)(void *context), void *context, struct types_ty *out, struct type_error *error);
// `[…]`'s item or `some(…)`'s value `x`, of type `t`, refused when it is an action.
bool held_value(const struct types_ty *t, const struct expr *x, struct slice holder, struct type_error *error);
// The expanded root's derives, of types `types`, each refused where it holds an action. Lowering
// keeps a derive of the root as a value, which the plan has no type for; a used child's derive
// that holds one is substituted where it binds it and is not checked here.
void held_root_derives(const struct ast_component *root, const struct component_types *types, struct sink_sink *sink);
// One known action rules out equality, even while the other operand is unresolved.
bool held_compared(const struct types_ty *ta, const struct types_ty *tb, struct syntax_span span, struct type_error *error);
struct type_error held_refusal(struct slice lead, struct syntax_span span);
// ---- contract/types/src/holes.rs ---------------------------------------------------------------

// Reconstruct structured `HoleInfo` from a canonical `type-hole` diagnostic message.
struct hole_info_option hole_info_from_message(struct slice msg);
struct slice expected_describe(const struct expected *self);
const struct types_ty *expected_concrete_ty(const struct expected *self);
// Run bidirectional hole inference over every authored declaration in `file` (and `expanded.root`
// as fallback), deduplicating into `sink.holes` and emitting uncapped `type-hole` diagnostics
// without `type-cannot-infer` cascades.
void holes_collect_and_report(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct syntax_span_list holes, struct sink_sink *sink);
void hole_walker_record(struct hole_walker *self, struct syntax_span span, const struct expected *expected, struct slice context, const struct types_scope *scope);
void hole_walker_check_component(struct hole_walker *self, const struct ast_component *c, const struct component_types *ct, const struct types_scope *scope);
void hole_walker_check_stmts(struct hole_walker *self, struct stmt_list stmts, const struct types_scope *scope, const struct ast_component *c);
void hole_walker_check_nodes(struct hole_walker *self, struct ast_node_list nodes, const struct types_scope *scope, const struct ast_component *comp);
struct types_scope hole_walker_bind_match_arm_scope(const struct hole_walker *self, const struct types_scope *scope, const struct types_ty *subj_ty, const struct outcome_subject *outcome, const struct match_pattern *pattern);
void hole_walker_check_action_or_cmd_args(struct hole_walker *self, struct slice name, struct expr_list args, const struct types_scope *scope, const struct ast_component *comp);
struct expected holes_lookup_prop_expected(const struct ast_file *file, const struct types *types, struct slice comp_name, struct slice prop_name);
struct types_scope holes_scope_with(const struct types_scope *scope, struct slice name, struct ref r, struct types_ty ty);
struct slice_slice_pair_list_slice_list_pair holes_collect_scope_and_candidates(const struct types_scope *scope, const struct expected *expected);
struct slice_list holes_split_top_level_commas(struct slice s);
// ---- contract/types/src/holes/expressions.rs ---------------------------------------------------

void hole_walker_check_pair(struct hole_walker *self, const struct expr *a, const struct expr *b, struct slice context, const struct types_scope *scope, const struct ast_component *comp);
void hole_walker_check_expr(struct hole_walker *self, const struct expr *expr, const struct expected *expected, struct slice context, const struct types_scope *scope, const struct ast_component *comp);
void hole_walker_check_call_expr(struct hole_walker *self, struct slice name, struct expr_list args, const struct expected *expected, const struct types_scope *scope, const struct ast_component *comp);
// ---- contract/types/src/ids.rs -----------------------------------------------------------------

// Display a `Ty` in diagnostics.
void ids_fmt_ty(const struct types_ty *ty, struct builder *f);
// Whether `unify_ty` would succeed, without allocating a merged `Ty`.
bool ids_can_unify_symmetric(const struct types_ty *a, const struct types_ty *b);
// Unify two closed types (symmetric, with `Id<T, number>` + `Id<T, string>` -> `Id<T, string>`).
struct types_ty_option ids_unify_ty(const struct types_ty *a, const struct types_ty *b);
// Whether `ty` fits a stdlib roster parameter spelling.
bool ids_matches_roster_ty(const struct types_ty *ty, struct slice spec);
// A stdlib roster return spelling as a `Ty`.
struct types_ty ids_from_roster_ty(struct slice spec);
// Whether `t` contains any `Id<T>` (including under wrappers).
bool ids_contains(const struct types_ty *t);
// Check `parseId<Entity[, carrier]>(expr)`.
bool ids_infer_parse_id(struct slice entity, enum id_carrier carrier, const struct expr *expr, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Check `formatId(id) -> string`.
bool ids_infer_format_id(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Check `==` / `!=` when at least one operand is an `Id<T>`.
bool ids_check_eq(const struct types_ty *ta, const struct types_ty *tb, struct syntax_span a_span, struct syntax_span b_span, struct syntax_span span, const struct types_shapes *shapes, struct type_error *error);
// Diagnostic suffix explaining an `Id<T>` mismatch (wrong entity or string->number carrier), or a
// file where its path belongs.
struct slice ids_mismatch_hint(const struct types_ty *want, const struct types_ty *have);
// The name an enclosing `select`'s choice type has in scope. No source can spell it.
#define IDS_CHOICE TEXT("@select")
const struct expr *ids_value(struct ast_attr_list attrs);
// What a `select` carries to its handler and expects of its options: `Id<T>` when its value is
// one, else a string. A host's choice is a string, so a number-carried ID is printed there. A
// value refused where it stands gives `?`, which refuses no option.
struct types_ty ids_choice_ty(struct ast_attr_list attrs, const struct types_scope *scope, const struct types_shapes *shapes);
// Check a `select`'s children with its choice type in scope, so an `option` inside `for`, `if` or
// `match` finds it.
void ids_check_select(struct ast_attr_list attrs, struct ast_node_list children, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Hold an `option` to the choice type of its `select`.
bool ids_check_option(struct ast_attr_list attrs, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// Refuse ordering or arithmetic on `Id<T>` with an explicit fix.
struct type_error_option ids_refuse_op(struct slice what, const struct types_ty *ta, const struct types_ty *tb, struct syntax_span span);
// ---- contract/types/src/inference.rs -----------------------------------------------------------

// Infer an expression's type in `scope`, refusing one no value of could cross every target
// (`Shapes::bounded`): `some`, `map` and the roster's options and lists are where an inferred
// type grows.
bool inference_infer(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Infer `e`, recording every nested `Expr::Ternary`'s own inferred type into `memo` in a single
// O(|e|) pass (`LLP 1243.000` D2.7). Lowering calls this once on the outermost ternary so nested
// ternaries read their exact own type without O(k^2) re-inference or altering mixed-carrier
// `Id<T>` `ToString` placement.
bool inference_infer_recording_ternaries(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes, struct expr_ref_types_ty_option_map *memo, struct types_ty *out, struct type_error *error);
// The two arms of a ternary or a `match`, each typed by `leaf` once the condition is a bool or
// the subject an option.
bool inference_arms(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes, bool (*leaf)(const struct expr *, const struct types_scope *, const struct types_shapes *, struct types_ty *out, struct type_error *error), struct types_ty_types_ty_pair *out, struct type_error *error);
// Two arm types where one was needed.
struct type_error inference_disagree(const struct expr *e, const struct types_ty *ta, const struct types_ty *tb);
// ---- contract/types/src/injects.rs -------------------------------------------------------------

struct provide_env provide_env_from_vec(struct injects_provider_list items);
struct injects_provider_list provide_env_snapshot(const struct provide_env *self);
size_t provide_env_len(const struct provide_env *self);
void provide_env_push(struct provide_env *self, struct injects_provider p);
void provide_env_truncate(struct provide_env *self, size_t len);
const struct injects_provider *provide_env_get(const struct provide_env *self, struct slice name);
struct inject_cache inject_cache_new(const struct ast_file *file, struct slice_set unexpanded);
struct types_scope inject_cache_scope(struct inject_cache *self, size_t target, const struct types *types, const struct ast_file *file);
bool injects_provider_new(const struct ast_binding *binding, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct injects_provider *out, struct type_error *error);
// Check the concrete provider path to every inject after component typing: `provides` is the
// root's `provide` section, `scope` its scope.
bool injects_check_injects(struct ast_node_list nodes, struct ast_binding_list provides, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_set unexpanded, struct type_error *error);
bool injects_check_inject_nodes(struct ast_node_list nodes, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct provide_env *provides, const struct injects_fill *fill, uint32_t depth, size_t site_depth, struct inject_cache *cache, struct type_error *error);
bool injects_check_inject_use(struct slice name, struct ast_node_list children, struct syntax_span span, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct provide_env *provides, const struct injects_fill *fill, uint32_t depth, size_t next_site_depth, struct inject_cache *cache, struct type_error *error);
bool injects_check_inject_fill(const struct injects_fill *fill, struct slice_option name, const struct types *types, const struct ast_file *file, uint32_t depth, size_t next_site_depth, struct inject_cache *cache, struct type_error *error);
bool injects_check_inject_each(struct slice var, struct slice_option index, const struct expr *list, struct ast_node_list body, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct provide_env *provides, const struct injects_fill *fill, uint32_t depth, size_t next_site_depth, struct inject_cache *cache, struct type_error *error);
bool injects_check_inject_match(const struct expr *subject, const struct slice_ast_node_list_pair *some, struct ast_node_list none, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct provide_env *provides, const struct injects_fill *fill, uint32_t depth, size_t next_site_depth, struct inject_cache *cache, struct type_error *error);
bool injects_check_inject_match_arms(const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct provide_env *provides, const struct injects_fill *fill, uint32_t depth, size_t next_site_depth, struct inject_cache *cache, struct type_error *error);
bool injects_check_inject_let(struct slice name, const struct expr *value, struct ast_node_list body, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct provide_env *provides, const struct injects_fill *fill, uint32_t depth, size_t next_site_depth, struct inject_cache *cache, struct type_error *error);
// ---- contract/types/src/lib.rs -----------------------------------------------------------------

void types_ty_put(struct builder *b, const struct types_ty *self);
static inline struct slice types_ty_text(const struct types_ty *self) {
    struct builder b = {};
    types_ty_put(&b, self);
    return built(&b);
}
// Whether a finite vocabulary is present, including under option/list/action.
bool types_ty_contains_enum(const struct types_ty *self);
// An ordinary string, including a finite string vocabulary.
bool types_ty_is_string(const struct types_ty *self);
// Whether any `?` remains.
bool types_ty_is_complete(const struct types_ty *self);
// The most specific type both agree on, or `None` when they conflict.
struct types_ty_option types_ty_unify(const struct types_ty *self, const struct types_ty *other);
// Whether a value of this type may be passed where the roster spells `spec`.
bool types_ty_matches_roster(const struct types_ty *self, struct slice spec);
// The roster's return spelling as a type.
struct types_ty types_ty_from_roster(struct slice spec);
// Whether a view of this component reads the router by its declared name.
bool types_shapes_reads_router(const struct types_shapes *self, struct slice component);
// Whether a style operand can share an inference result across source locations. Calls, field
// reads and conversions can also record facts at that location.
bool types_shapes_site_independent(const struct types_shapes *self, const struct expr *expr);
// Whether an authored declaration enables tracking list maxima.
bool types_shapes_tracks_list_maxima(const struct types_shapes *self);
// Resolve a written type, refusing one no value of could cross every target (`Shapes::bounded`).
bool types_shapes_resolve(const struct types_shapes *self, const struct type_expr *t, struct types_ty *out, struct type_error *error);
// A field's position and borrowed type in a shape.
struct size_types_ty_ref_pair_option types_shapes_field(const struct types_shapes *self, struct slice shape, struct slice name);
// A caller that discards error messages can skip spelling searches throughout inference.
struct types_scope types_scope_for_probe(struct types_scope self);
// Infer for a decision that can use the refusal's kind and location alone.
bool types_scope_probe(const struct types_scope *self, const struct expr *expr, const struct types_shapes *shapes, struct types_ty *out, struct slice_syntax_span_pair *error);
// The component this scope belongs to, for a refusal that names it.
struct slice types_scope_component(const struct types_scope *self);
// Bind an origin `add` write's made key for expressions after the write in this action block (LLP
// 1203.001 §9).
void types_scope_push_write_id(struct types_scope *self, struct syntax_span site, uint32_t local);
// The local index holding the id drawn by an earlier write in scope.
struct u32_option types_scope_write_id(const struct types_scope *self, struct syntax_span site);
// Mark this scope as an action's body: geometry reads are allowed here and nowhere else (LLP
// 1051.000 D2).
void types_scope_enter_action(struct types_scope *self);
// Leave an action's body (a walker reusing one scope across bodies).
void types_scope_leave_action(struct types_scope *self);
// Whether this scope is an action's body.
bool types_scope_in_action(const struct types_scope *self);
// Push a non-region frame (component declarations, action parameters).
void types_scope_push(struct types_scope *self, struct slice_ref_types_ty_triple_list names);
// Push a region frame binding at most one name (`for` item or `match` binding).
void types_scope_push_region(struct types_scope *self, struct slice_ref_types_ty_triple_option name);
// Push a `for` row's frame: its item, and its position when named.
void types_scope_push_each(struct types_scope *self, struct slice item, struct slice_option index, struct types_ty ty);
// The one value name in scope `name` most plausibly misspells. Actions are the driver's to
// suggest (it knows the handler's position), and a generated name (`count#2`, `x@1`) is never
// offered.
struct slice_option types_scope_suggest(const struct types_scope *self, struct slice name);
// Add a name at the end of frame `at`, copying the frame only when another scope shares it.
void types_scope_push_name_at(struct types_scope *self, size_t at, struct slice_ref_types_ty_triple entry);
// Pop the innermost frame.
void types_scope_pop(struct types_scope *self);
// How many region frames are on the stack.
uint32_t types_scope_region_depth(const struct types_scope *self);
// Resolve a name. `Item`/`Bound` come back with their depth from the innermost region frame. The
// type borrows its immutable scope frame.
struct ref_types_ty_ref_pair_option types_scope_lookup(const struct types_scope *self, struct slice name);
// Record one use of data source `source` in the component's signature table, unifying with the
// uses before it: one source, one signature.
bool types_record_source(struct component_types *ct, struct slice source, struct types_ty_list params, struct types_ty result, struct syntax_span span, struct type_error *error);
// The component's declaration scope: props, slots, derives, resources, actions.
struct types_scope types_component_scope(const struct types *self, const struct ast_component *c, const struct component_types *ct);
// A source's argument. The seam's signature (LLP 1027 D2) is built from the call sites, so a
// literal `[]` or `none` (or `some(…)` of one) passed to a source with no declared parameter to
// type it has nothing to complete its `?` and is refused here, at the argument. Any other
// argument is inferred as it stands: a state a later action writes is `?` now and complete once
// every body has been checked, which the seam's final pass confirms.
bool types_source_argument(const struct expr *arg, size_t index, struct slice source, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// `t`, a use's argument, as the declared type of the prop it fills (`Expr::Typed`): `none`'s
// `option<?>` becomes the declared option. A state's declared type, which is an `Expr::Typed`
// too, is refused in its own words by `component::state_type` before this runs.
bool types_ascribe(const struct types_ty *t, const struct expr *expr, const struct type_expr *declared, const struct types_shapes *shapes, struct syntax_span span, const struct types_scope *scope, struct types_ty *out, struct type_error *error);
// `t`, `expr`'s inferred type, as `declared` when it fits.
struct types_ty_option types_fits(const struct types_ty *declared, const struct types_ty *t, const struct expr *expr, const struct types_scope *scope, const struct types_shapes *shapes);
// Check shared shapes and functions, including a module without a root component. Navigation uses
// the same declaration rules as executable compilation. `strings` are the app's tables, which a
// `t(...)` in a `fn` body is checked against.
bool types_check_declarations(const struct ast_file *file, struct strings_strings *strings, struct types_shapes *out, struct type_error *error);
// Check a file and report every independent refusal, call sites first; `mapped` retains source
// provenance. `style_attr` says which attribute names set style rows; `strings` are the app's
// tables, which `t(...)` is checked against.
bool types_check_all(const struct ast_file *file, bool mapped, bool (*style_attr)(struct slice), struct strings_strings *strings, struct types_checked *out, struct type_error_list *error);
// Like `check_all`, forcing full syntactic expansion of all components (used by explicit
// inline-oracle lowering and differential checks).
bool types_check_all_expanded(const struct ast_file *file, bool mapped, bool (*style_attr)(struct slice), struct strings_strings *strings, struct types_checked *out, struct type_error_list *error);
// Like `check_all`, also returning the typed `HoleInfo` map collected directly by the hole pass
// so callers (`contract check`, `exact check`) never re-parse diagnostic prose.
struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair types_check_all_with_holes(const struct ast_file *file, bool mapped, bool (*style_attr)(struct slice), struct strings_strings *strings);
// Check with declaration provenance and ownership identities, omitting caller spans.
bool types_check_all_for_verification(const struct ast_file *file, bool (*style_attr)(struct slice), struct strings_strings *strings, struct types_checked *out, struct type_error_list *error);
struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair types_check_with_sites(const struct ast_file *file, struct bool_bool_bool_triple arg1, bool (*style_attr)(struct slice), struct strings_strings *strings);
// ---- contract/types/src/list_maximum.rs --------------------------------------------------------

bool list_maximum_declared_in(const struct ast_file *file);
struct u32_option list_maximum_range_maximum(const struct expr *count, const struct types_scope *scope, const struct types_shapes *shapes);
struct list_maximum_length list_maximum_length_exact(uint32_t n);
struct list_maximum_length list_maximum_length_sum(struct list_maximum_length self, struct list_maximum_length other);
struct u32_option list_maximum_literal(const struct expr *e);
// The most items that a slice with literal bounds keeps. A negative bound counts from the end.
struct u32_option list_maximum_slice_maximum(struct expr_list args);
struct list_maximum_length list_maximum_length(const struct expr *expr, const struct types_ty *have, const struct types_scope *scope, const struct types_shapes *shapes);
bool list_maximum_fits(uint32_t maximum, const struct expr *expr, const struct types_ty *have, const struct types_scope *scope, const struct types_shapes *shapes, bool writer);
// The maximum of a bounded list, in elements.
struct u32_option types_ty_list_maximum(const struct types_ty *self);
// Whether this type fixes a list maximum, including inside a wrapper.
bool types_ty_contains_list_maximum(const struct types_ty *self);
// ---- contract/types/src/lists.rs ---------------------------------------------------------------

// A list literal's item type: its items inferred in source order and unified, as the arms of `?:`
// are.
bool lists_literal(struct expr_list items, bool (*infer_item)(void *context, size_t, const struct expr *, struct types_ty *out, struct type_error *error), void *context, struct types_ty *out, struct type_error *error);
bool lists_scalar_count(const struct expr *text, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// `x.length`: a list's or text's count, or the `length` field of a record whose shape declares
// one. A site read both ways (no program whose names all have declared types writes one) is
// refused rather than written out one way for both.
bool lists_infer_length(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Whether `f` is one of them.
bool lists_is_list_op(enum stdlib f);
// `xs.flat()`: JavaScript's at its default depth, 1, the only one taken; a list of lists' items,
// `T[][]` to `T[]`.
bool lists_infer_flat(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// `range(n)`: one number, the count; a literal one is a whole number at least 0, as the runner
// traps any other.
bool lists_infer_range(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// `concat(T[], T[])`, `slice(string | T[], number, number?)` and `includes(string, string)` or
// `includes(T[], T)` with `T` a string, number or bool, `indexOf` likewise: the web compares an
// object by identity, so they take what `==` and `join` take of a list's items.
bool lists_infer_built(enum stdlib f, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// The type of `f(args)`.
bool lists_infer_call(enum stdlib f, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// A callback's body and the scope it reads: the item (of type `item`) and its index bound to its
// parameters, which are at most two and distinct.
bool lists_callback(struct slice name, const struct expr *arrow, struct types_ty item, const struct types_scope *scope, struct expr_ref_types_scope_pair *out, struct type_error *error);
struct types_ty lists_list_with_bound(struct types_ty *item, struct u32_option maximum);
// The result of joining two lists, bounded by the sum when it fits.
struct types_ty_option types_ty_concatenated(const struct types_ty *self, const struct types_ty *other);
// The result of flattening one list level, bounded by the product when it fits.
struct types_ty_option types_ty_flattened(const struct types_ty *self);
// ---- contract/types/src/literals.rs ------------------------------------------------------------

// A roster parameter spelled as string literals (`"medium" | "month-year"`) takes one of them,
// written as a literal: a style is chosen where the call is written, never computed or forwarded
// (@ref LLP 1054.000.003 D9; the precedent is `path()`'s route name).
bool literals_literal_argument(struct slice name, size_t i, struct slice spec, const struct expr *arg, struct type_error *error);
// A roster parameter spelled as a range (`0..=100`) takes a whole number in it, written as a
// number literal, as a style is (@ref LLP 1102 §3.2: `toFixed`'s and `formatDecimal`'s digits;
// JavaScript's `toFixed` throws a RangeError past 100).
bool literals_digits_argument(struct slice name, size_t i, struct slice_slice_pair arg2, const struct expr *arg, struct type_error *error);
// The value of a number written as a literal, with its sign.
struct f64_option literals_number_literal(const struct expr *e);
// A count written as a literal is a whole number. The runner truncates a computed one.
bool literals_whole_count(struct slice name, size_t i, const struct expr *arg, struct type_error *error);
// `formatNumber`'s third argument, a currency's ISO 4217 code, is written with `"currency"` and
// only with it (@ref LLP 1116 D8): the code picks the symbol and the fraction digits, and no
// other style has one. A fraction digit count is written with `"decimal"` or `"percent"`.
bool literals_currency_code(struct expr_list args, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/match_arms.rs ----------------------------------------------------------

// Classify a multi-arm `match` subject.
bool match_arms_classify(const struct expr *subject, const struct outcome_subject *outcome, const struct types_scope *scope, const struct types_shapes *shapes, struct match_kind *out, struct type_error *error);
// Check one arm's pattern against `kind`, updating coverage and returning bound locals (excluding
// `_`).
bool match_arms_check_arm_pattern(const struct match_kind *kind, const struct match_pattern *pattern, struct syntax_span span, const struct types_shapes *shapes, struct slice_set *covered, bool *has_wildcard, struct slice_types_ty_pair_list *out, struct type_error *error);
// Verify all variants/values of `kind` are covered unless `_` is present.
bool match_arms_check_exhaustive(const struct match_kind *kind, struct slice_set covered, bool has_wildcard, struct syntax_span span, const struct types_shapes *shapes, struct type_error *error);
// Best-effort binding types for one arm pattern (used in owner-scope collection and secondary
// walkers).
struct slice_types_ty_pair_list match_arms_arm_bindings_lenient(const struct match_kind *kind, const struct match_pattern *pattern, const struct types_shapes *shapes);
// Type-check an expression `Expr::EnumMatch` across `Outcome`, tagged `enum`, and string `enum`.
bool match_arms_infer_expr_match(const struct expr *e, const struct expr *subject, const struct outcome_subject *outcome, struct enum_match_arm_list arms, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Type-check a view `Node::MatchArms`.
void match_arms_check_view_match(const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Type-check view-level `Node::Let`, enforcing `type-let-shadow` (`LLP 1223.001` D5).
void match_arms_check_view_let(struct slice name, const struct expr *value, struct ast_node_list body, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Type-check `Node::WithStyle` attributes and body.
void match_arms_check_view_with_style(struct ast_attr_list attrs, struct ast_node_list body, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Type-check `Node::Section` attributes, optional `when`, and body.
void match_arms_check_view_section(struct ast_attr_list attrs, const struct expr *when, struct ast_node_list body, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Collect `Owner::Arm` scopes for every arm of `Node::MatchArms` (`LLP 1223.001` D6).
bool match_arms_collect_owner_match_arms(uint32_t tag, const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, const struct types_scope *scope, const struct types_shapes *shapes, struct u32_u8_pair_types_scope_map *scopes, bool (*recurse)(void *context, struct ast_node_list, const struct types_scope *, const struct types_shapes *, struct u32_u8_pair_types_scope_map *), void *context);
// Collect `Owner::Arm` scope for a `Node::Each` (kept out-of-line for small debug stack frames).
bool match_arms_collect_owner_each(uint32_t tag, struct slice var, struct slice_option index, const struct expr *list, struct ast_node_list body, const struct types_scope *scope, const struct types_shapes *shapes, struct u32_u8_pair_types_scope_map *scopes, bool (*recurse)(void *context, struct ast_node_list, const struct types_scope *, const struct types_shapes *, struct u32_u8_pair_types_scope_map *), void *context);
// Prepare `Owner::Arm` scopes for an Option `Node::Match` (returns before recursing so the
// recursive frame stays small).
struct types_scope_types_scope_pair_option match_arms_prepare_owner_match(uint32_t tag, const struct expr *subject, struct slice var, const struct types_scope *scope, const struct types_shapes *shapes, struct u32_u8_pair_types_scope_map *scopes);
// Type-check `Node::Each` (kept out-of-line for small debug stack frames).
void match_arms_check_view_each(struct slice var, struct slice_option index, const struct expr *list, const struct expr *key, struct ast_node_list body, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
void match_arms_check_each_key(const struct expr *key, const struct types_scope *inner, const struct types_shapes *shapes, struct sink_sink *sink);
// Prepare scopes for Option `Node::Match` (returns before recursing so the recursive frame stays
// small).
struct types_scope_option_types_scope_pair match_arms_prepare_view_option_match(const struct expr *subject, struct slice var, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// ---- contract/types/src/media.rs ---------------------------------------------------------------

bool media_command_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/mutations.rs -----------------------------------------------------------

// Check mutation `m` of `c`.
void mutations_check(const struct ast_component *c, const struct mutation_decl *m, struct sink_sink *sink);
bool mutations_check_key(struct slice name, const struct expr *key, const struct types_ty *expected, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
bool mutations_send_key(const struct mutation_decl *m, size_t index, const struct stmt *stmt, struct component_types *ct, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// Give the `then` action that takes a reply the type of that reply.
void mutations_bind_replies(const struct ast_component *c, struct component_types *ct, struct handlers *names);
// Each mutation whose `then` action has a parameter, with that action.
struct size_size_pair_list mutations_receivers(const struct ast_component *c, struct handlers *names);
void mutations_bind_keys(const struct ast_component *c, struct component_types *ct, struct handlers *names);
void mutations_check_handlers(const struct ast_component *c, const struct component_types *ct, struct handlers *names, struct sink_sink *sink);
// ---- contract/types/src/native_view.rs ---------------------------------------------------------

// Whether a view prop declared as `decl` accepts a value of type `ty`.
bool native_view_fits(struct slice decl, const struct types_ty *ty);
// Whether the action parameter can hold every value the event carries.
bool native_view_receives(const struct types_ty *ty, struct slice decl);
// Local providers send the whole payload. Other packages allow a handler to ignore trailing event
// arguments.
bool native_view_check_handler(struct types_ty_list params, struct slice_list args, bool local, struct mismatch *error);
// The cases `enum<a|b>` names.
struct slice_list_option native_view_cases(struct slice decl);
// The entity in a string-backed ID declaration.
struct slice_option native_view_id_entity(struct slice decl);
bool native_view_agrees(struct slice decl, const struct types_ty *ty, enum flow flow);
// ---- contract/types/src/optional_chain.rs ------------------------------------------------------

// Replace the parser's `some(v.a.b…)` when a field is optional. Each optional receiver opens a
// match whose arm reads all subsequent required fields. A final optional field is already the
// result.
struct expr *types_shapes_expand_optional_chain(const struct types_shapes *self, const struct expr *value);
// Only a generated `some` can pass an option through unchanged.
bool optional_chain_some(const struct expr *value, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Whether `value` is an option that `?.` read, which `some(value)` keeps.
bool optional_chain_is_option(const struct expr *value, const struct types_scope *scope, const struct types_shapes *shapes);
// The type of `field`, which `?.` reads at `span` from a value of type `of`.
bool optional_chain_field(const struct types_ty *of, struct slice field, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// ---- contract/types/src/owned.rs ---------------------------------------------------------------

// A route's screen in an outlet asks its host's source once for each visit; a use of that
// component anywhere else would own a row of the host's one answer per use (`check_children`
// refuses that for any other child). Refused at each such use.
void owned_host_rows_by_placement(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct sink_sink *sink);
// ---- contract/types/src/pages.rs ---------------------------------------------------------------

// Resolve the token before the private request parameter wraps it in an option.
bool types_shapes_page_cursor(const struct types_shapes *self, const struct resource_pages *pages, struct types_ty *out, struct type_error *error);
struct u32_list pages_indices(const struct ast_component *c);
// The source arguments see an absent token on the first request.
struct types_scope types_scope_page_args(const struct types_scope *self, const struct resource_pages *pages, const struct types_ty *cursor);
// The continuation sees the reply and, if named, the request's token.
struct types_scope types_scope_page_next(const struct types_scope *self, const struct resource_pages *pages, const struct types_ty *page, const struct types_ty *cursor);
bool types_scope_paginated_resource(const struct types_scope *self, struct slice name);
bool pages_check_next(const struct resource_pages *pages, const struct types_ty *page, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// The tail status read emitted for an authored call (LLP 1262).
struct opcode_option pages_page_status(struct slice name);
bool pages_check_status(enum opcode op, struct slice name, struct expr_list args, struct syntax_span span, const struct types_scope *scope, struct types_ty *out, struct type_error *error);
// ---- contract/types/src/payload.rs -------------------------------------------------------------

// The events shared by type checking, analysis and lowering (LLP 1223.002 D4).
extern const struct slice_list PAYLOAD_HANDLERS;
// Whether `name=value` is a handler: one of `HANDLERS`, except `resize` with anything but an
// action (an `Ident` or a `Call`, never valid CSS there), which is CSS's `resize` property, and
// `capture` with anything but an action, which is a file input's attribute (refused by lowering).
bool payload_is_handler(struct slice name, const struct expr *value);
struct slice_list_option types_shapes_view_event(const struct types_shapes *self, struct slice tag, struct slice name);
// Lowering checks a local view's declared events against its own schema. Only the remaining
// handlers take their signature from the host table.
bool types_shapes_is_host_handler(const struct types_shapes *self, struct slice tag, const struct ast_attr *attr);
// What a handler's event carries as its action's last argument: `input` and `change` the new
// value (a text field's text, a checkbox's checked state: LLP 1069.001 D4), `hover` whether the
// pointer is over, `key` the key's name, `message` the posted string; the others nothing. An
// event may then offer its record (`crate::event_record`).
struct slice_option payload_handler_payload(struct slice attr);
// The permitted action parameter counts after an event appends its payload. `None` means that
// this event forbids the supplied explicit arguments. Analysis and lowering share this rule,
// including navigate's optional payload. A list's edges and a pull to refresh carry no payload,
// so their action takes exactly the arguments bound at the site (LLP 1054.000.006).
struct size_range_option payload_handler_arity(struct slice attr, size_t given);
// A press that takes the enclosing list's keys.
bool types_ty_list_action(struct types_ty_list params);
// What `reorderdrop` supplies: the key of one row, or those of all the rows that move, and the
// key of the row in front of which they land.
bool types_ty_reorder_drop(struct types_ty_list params);
// Whether an action whose parameters are `params` (its bound arguments first) can be `attr=`'s
// with `given` bound (`handler_arity`). The event's optional record is taken by a last parameter
// of the record's type, or one left to inference; any other type there is an argument left
// unbound, an arity mistake, as it was before the event offered a record (`press` and its
// `MouseEvent`).
bool payload_handler_accepts(struct slice attr, size_t given, struct types_ty_list params);
// What `event` appends on this element, as `(name, type, said)`: `said` is how the message
// describes a single payload.
struct slice_slice_slice_triple_list payload(struct slice event, struct slice_option control);
// What `event` appends on an element whose payload control is `control`
// (`contract_syntax::payload_control`), as `(name, type)`, before the event's record: the
// parameters an action given to it declares (the variant gallery's inert one, LLP 1139 §9 Q2).
struct slice_slice_pair_list payload_handler_parameters(struct slice event, struct slice_option control);
// An argument as written, when it is short enough to quote.
struct slice_option payload_written(const struct expr *e);
// The refusal's text. `control` is `contract_syntax::input_control` of the element; `params` the
// action's declared parameters with their types as far as they are known; `arg_types` the call
// site's arguments' types. The formatter omits captures injected by expansion.
struct slice payload_handler_arity_message(struct slice event, struct slice_option control, struct slice name, struct expr_list args, struct slice_types_ty_pair_list params, struct types_ty_option_list arg_types);
// The refusal of a payload `ty` that the parameter it lands on, declared `declared`, cannot hold.
struct slice payload_type_message(struct slice event, struct slice_option control, const struct ast_action *action, size_t param, struct types_ty_ref_types_ty_ref_pair arg4);
// ---- contract/types/src/persist.rs -------------------------------------------------------------

// Why a state of type `t` cannot be persisted, or `None` when it can.
struct slice_option persist_refusal(struct slice state, const struct types_ty *t, const struct types_shapes *shapes);
// Refuse every `persist` that is not a root state of a type a launch can keep.
void persist_check(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct sink_sink *sink);
// ---- contract/types/src/placeholder.rs ---------------------------------------------------------

// The source name that means "the zero, with these fields", in `else`.
#define PLACEHOLDER_EMPTY TEXT("empty")
// `ty`'s zero: `0`, `""`, `false`, `()`, `none`, `[]`, and a record's fields' zeros in
// declaration order. `None` for a type with no value (an action, or one not known).
struct plan_value_option placeholder_zero(const struct types_ty *ty, const struct types_shapes *shapes);
// `empty(args…)` as a value of `ty`, or every refusal it earns. `path` names the resource (and
// the fields above), for the messages.
bool placeholder_materialize(const struct types_ty *ty, struct expr_list args, const struct types_shapes *shapes, struct slice path, struct syntax_span span, struct plan_value *out, struct type_error_list *error);
void placeholder_error(struct type_error_list *errors, struct slice id, struct slice message, struct syntax_span span);
struct plan_value_option placeholder_build(const struct types_ty *ty, struct expr_list args, const struct types_shapes *shapes, struct slice path, struct syntax_span span, struct type_error_list *errors);
// A constant of type `ty`: a literal, `-` a number, `none`, `some(v)`, a list of them (`[]`, `[a,
// b]`), or a nested `empty(…)` for a record.
struct plan_value_option placeholder_constant(const struct types_ty *ty, const struct expr *e, const struct types_shapes *shapes, struct slice path, struct type_error_list *errors);
// ---- contract/types/src/posts.rs ---------------------------------------------------------------

// A call refused as ambiguous (`ambiguous`, LLP 1089 D1) is not checked.
void posts_check_targets(const struct ast_file *file, struct syntax_span_set ambiguous, struct sink_sink *sink);
void posts_view(struct ast_node_list nodes, struct posts_targets *out);
void posts_stmts(struct stmt_list body, const struct posts_targets *targets, struct syntax_span_set ambiguous, struct sink_sink *sink);
// ---- contract/types/src/prop_defaults.rs -------------------------------------------------------

// Check every default where it is written, whether or not a use reads it. A refused one becomes
// `?`, so the uses it fills do not repeat the refusal.
void prop_defaults_check(struct ast_file *file, struct types *types, struct sink_sink *sink);
// Check the default of each shape field at its literal, whether or not a value omits the field.
// The parser has matched the literal with the kind of type, but not with an enum.
bool prop_defaults_check_fields(const struct ast_file *file, const struct types_shapes *shapes, struct type_error *error);
// A call copied from a default cannot name a component action or prop.
struct ref_types_ty_ref_pair_option types_scope_call_binding(const struct types_scope *self, struct slice name, struct syntax_span span, const struct types_shapes *shapes);
// The file `data` that `name` reads outside every binding.
const struct types_ty_u8_list_pair *types_shapes_data(const struct types_shapes *self, struct slice name);
// ---- contract/types/src/properties.rs ----------------------------------------------------------

// Check `Action.requires` clauses in the action's scope (component + parameters).
void properties_check_requires_list(struct requires_clause_list requires, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Check `Component.requires` and `Component.properties` in the component's scope.
void properties_check_component_properties(const struct ast_component *c, const struct component_types *ct, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
struct syntax_span properties_span_of(const struct expr *expr);
// ---- contract/types/src/records.rs -------------------------------------------------------------

struct slice_size_map *records_field_index(const struct types_shapes *shapes, struct slice shape, struct slice_types_ty_pair_list fields);
// Resolve a field's position and borrowed type in `shape`.
struct size_types_ty_ref_pair_option records_field(const struct types_shapes *shapes, struct slice shape, struct slice name);
// Compiler records that follow the same construction and update rules as app records (LLP 1249
// D2). A `Picked` value carries metadata only.
extern const struct slice_list COMPILER_RECORDS;
// Whether this shape has a constructor and supports record updates.
bool records_is_record_call(struct slice name, const struct types_shapes *shapes);
// Whether this call resolves to the constructor in its lexical scope. A binding of the name takes
// a call without arguments, and a positional call beside a compiler record.
bool records_builds_record(struct slice name, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes);
// Declared shapes own their names. Compiler records require named fields, so a positional call
// can still bind an action with the same name.
bool records_constructs(struct slice name, struct expr_list args, const struct types_shapes *shapes);
// The nominal shape resolved for a `base with { ... }` expression at `span`.
struct slice_option types_shapes_record_update_shape(const struct types_shapes *self, struct syntax_span span);
// The base a copy starts from (the one positional argument), if any.
const struct expr *records_base(struct expr_list args);
// Type `base with { field: expr, ... }` (`LLP 1249` D2): `base` must have a buildable record
// shape, and every named field must exist on that shape once with a value of its declared type.
bool records_infer_record_update(const struct expr *base_expr, struct expr_list fields, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Type `shape(args)`: the shape, once every field is named exactly once with a value of its type.
bool records_infer_record(struct slice shape, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
bool records_infer_fields(struct slice shape, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct fields mode, struct types_ty *out, struct type_error *error);
// A mismatch between differently named shapes with identical fields must explain that shape
// identity is its name. The edit keeps the shape a `use` brings, which is the one already shared.
void records_nominal(struct type_error *e, const struct types_shapes *shapes, const struct ast_file *file);
// ---- contract/types/src/refinements/domain.rs --------------------------------------------------

double domain_round_down(double x);
double domain_round_up(double x);
bool interval_equal(struct interval self, struct interval other);
struct interval interval_top(void);
struct interval interval_point(double x);
struct interval interval_from_range(double lo, double hi);
bool interval_is_finite(struct interval self);
struct interval interval_join(struct interval self, struct interval other);
struct interval interval_neg(struct interval self);
struct interval interval_add(struct interval self, struct interval other);
struct interval interval_sub(struct interval self, struct interval other);
struct interval interval_mul(struct interval self, struct interval other);
struct interval interval_div(struct interval self, struct interval other);
struct interval interval_rem(struct interval self, struct interval other);
// ECMA-262 `Math.min`: propagates `NaN`, so `not_nan = self.not_nan && other.not_nan`.
struct interval interval_js_min(struct interval self, struct interval other);
// ECMA-262 `Math.max`: propagates `NaN`, so `not_nan = self.not_nan && other.not_nan`.
struct interval interval_js_max(struct interval self, struct interval other);
// `max(x, -x)` for a single expression `x`: `>= 0` iff `x.not_nan`.
struct interval interval_abs_of(struct interval self);
struct interval interval_floor(struct interval self);
struct interval interval_ceil(struct interval self);
struct interval interval_round(struct interval self);
struct slice interval_describe(struct interval self);
enum seq_fact seq_fact_join(enum seq_fact self, enum seq_fact other);
struct var_fact var_fact_default(void);
struct var_fact var_fact_from_kind(const struct refinement_kind *kind);
struct var_fact var_fact_from_ty(const struct types_ty *ty);
struct var_fact var_fact_join(struct var_fact self, struct var_fact other);
struct slice domain_describe_kind(const struct refinement_kind *kind);
// ---- contract/types/src/refinements/eval.rs ----------------------------------------------------

struct var_fact refinements_checker_eval_fact(const struct refinements_checker *self, const struct expr *expr, struct slice_var_fact_map env, const struct types_scope *scope);
struct slice_var_fact_map refinements_checker_narrow_true(const struct refinements_checker *self, const struct expr *cond, struct slice_var_fact_map env, const struct types_scope *scope);
struct slice_var_fact_map refinements_checker_narrow_false(const struct refinements_checker *self, const struct expr *cond, struct slice_var_fact_map env, const struct types_scope *scope);
struct types_scope eval_scope_with(const struct types_scope *scope, struct slice name, struct types_ty ty);
const struct expr *eval_strip_typed(const struct expr *e);
bool eval_is_negation_pair(const struct expr *a, const struct expr *b);
// ---- contract/types/src/refinements/mod.rs -----------------------------------------------------

// Entrypoint called from `vnext::check_file` when `vn.refinements` is non-empty.
void refinements_check(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct scalar_refinement_list refinements, struct sink_sink *sink);
struct slice_var_fact_map_types_scope_pair refinements_checker_fn_param_env(const struct refinements_checker *self, const struct fn_decl *f);
void refinements_checker_check_component(struct refinements_checker *self, size_t ci, const struct ast_component *c, const struct types_scope *scope);
struct var_fact_option refinements_checker_fact(const struct refinements_checker *self, struct slice_var_fact_map env, struct slice name);
void refinements_checker_check_stmts(struct refinements_checker *self, struct stmt_list stmts, struct slice_var_fact_map *env, const struct types_scope *scope, const struct ast_component *c, struct slice_set outer_locals);
void refinements_checker_check_nodes(struct refinements_checker *self, struct ast_node_list nodes, struct slice_var_fact_map env, const struct types_scope *scope, const struct ast_component *c);
void refinements_checker_check_expr(struct refinements_checker *self, const struct expr *expr, struct slice_var_fact_map env, const struct types_scope *scope, const struct ast_component *comp);
void refinements_checker_check_action_call_args(struct refinements_checker *self, struct slice name, struct expr_list args, struct slice_var_fact_map env, const struct types_scope *scope, const struct ast_component *c);
// Three-valued refinement check (`Proved` / `Refuted` / `Unproved`).
void refinements_checker_verify_expr(struct refinements_checker *self, const struct expr *expr, const struct scalar_refinement *r, struct slice_var_fact_map env, const struct types_scope *scope);
// ---- contract/types/src/routes.rs --------------------------------------------------------------

// Optional Android override of a sheet's static route detents (LLP 1212 D2).
#define ANDROID_DETENTS TEXT("android.detents")
// The router's table of the routes the author declared, unchecked: what a location is matched
// against at run time (`Table::matches`), so what a location written elsewhere (the manifest's
// `share_target.action`) is checked against too.
struct route_table routes_table(const struct routes_decl *routes);
// Why a pattern's escapes are not the one spelling of its URL, or None. The URL Standard keeps an
// escape as written and the router compares paths as serialized, while a host decodes every
// escape to find a file: an escape of a character a path carries as itself (`%41`) or in lower
// case (`%c3`) would be another route than the URL a browser sends for the same page. Escapes of
// what a literal cannot hold raw (`%2F`, `%25`, `%3A`, …) stay.
struct slice_option routes_escape_spelling(struct slice pattern);
// Check route order and shape against the supplied domains and locate the failing declaration.
bool routes_check_table(const struct ast_file *file, const struct route_table *table, struct type_error *error);
bool routes_declare(const struct ast_file *file, struct types_shapes *shapes, struct type_error *error);
// A router value selects the roster overload even when an action has the same name. Ordinary
// curried action references retain their precedence.
bool routes_value_call(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes);
// Router roster entries require the runtime context declared by `routes`. The router's `push` and
// `replace` are also the web's list and text spellings (`xs.push(x)`, `s.replace(a, b)`): a call
// that cannot be the router's says what to write instead (@ref LLP 1088 D7.4).
bool routes_not_the_router(enum stdlib f, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// Whether a standard function exists only in an app with a `routes` declaration: the router
// functions, and `encodeRouteSegment`.
bool routes_needs_routes(enum stdlib f);
bool routes_require_table(enum stdlib f, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
bool routes_check_route_location(const struct expr *arg, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
bool routes_location(enum stdlib f, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// Type-check `openWindow(location[, reuse=bool])` (`LLP 1212.000` D3).
bool routes_check_open_window(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
const struct route_param_kind_ast *routes_path_kind(const struct types_shapes *shapes, struct slice route, struct slice param);
bool routes_accepts_route_value(const struct route_param_kind_ast *kind, const struct types_ty *ty);
// The `path()` a template location spells, when each interpolation is a whole segment of one
// route's pattern and simple enough to write back: `` `/day/${d.key}` `` is `path("day", d.key)`.
// A query after it is concatenated, `path("open") + `?u=${u}``.
struct slice_option routes_path_call(struct template_part_list parts, const struct route_table *table, const struct types_scope *scope, const struct types_shapes *shapes);
bool routes_path_parts(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, const struct route_table *table, struct slice name, size_t inherited, struct path_part_list *out, struct type_error *error);
// Every query read in the app's executable expressions, before route selection.
struct expr_ref_list routes_query_calls(const struct ast_file *file);
struct expr_ref_list routes_calls(const struct ast_file *file, struct slice function);
// Expressions in the given components, including operands of nested calls.
struct expr_ref_list routes_component_expressions(struct ast_component_ref_list components);
// ---- contract/types/src/routes_guards.rs -------------------------------------------------------

// Type-check every route guard expression in the root-only environment and enforce
// `route-guard-resource-shape` (`LLP 1212.001` D1/D2).
void guards_check_route_guards(const struct ast_file *file, const struct types_scope *scope, const struct types *types, struct sink_sink *sink);
// Validate `link window=` and internal `link href=` expressions (`LLP 1212.002` D3).
void guards_check_link_attrs(const struct ast_file *file, const struct types_scope *scope, const struct types *types, struct sink_sink *sink);
// Match on a whole segment boundary.
bool guards_under_prefix(struct slice path, struct slice prefix);
// The segments of a path as the static web host splits them: none for `/`.
struct slice_list guards_segments(struct slice path);
// Whether the static web host answers a path that an external entry claims, for one row of the
// route table (`web/serve/static-publication.mjs`). A redirect without a capture answers its
// canonical location as spelled. Any other row answers each path whose decoded segments fit the
// segments of its canonical location, except a path that ends in an empty segment. `values` is
// the closed domain of a `pages=` capture. A prefix claims every path at or under the entry.
bool guards_host_serves(struct slice pattern, bool redirect, struct slice_list_option values, struct slice entry, bool prefix);
// The refusal for the first entry that claims a path the static web host answers for a row.
// `document` marks a row published as an `index.html` file, which no prefix may cover.
struct slice_option guards_external_conflict(const struct external_paths *paths, struct slice pattern, bool redirect, struct slice_list_option values, bool document);
// Test the authored spelling before any local URL formatting (LLP 1172.011 E6).
bool guards_external_link(const struct external_paths *paths, struct slice href);
// ---- contract/types/src/routes_pages.rs --------------------------------------------------------

// Whether a route's `pages=` expression names an external data source (`pages=source(lit...)`)
// rather than a pure compile-time Contract expression (`LLP 1235` D1).
bool pages_is_external_pages_call(const struct expr *expr, const struct types_shapes *shapes);
// A route's `pages=` (LLP 1048.000 D2, LLP 1048.003 D5, LLP 1235 D1): either a pure compile-time
// expression of type `string[]` (evaluated once at compile time) or an external data-source call
// over literal arguments (`pages=source(...)`).
bool pages_source(const struct route_decl *row, const struct ast_attr *field, struct component_types *ct, const struct types_scope *root_scope, const struct types_shapes *shapes, struct type_error *error);
// Check a concrete page or example URL against its declared capture type.
bool pages_validate_typed_param(struct slice raw, const struct route_param_kind_ast *kind, const struct ast_file *file, struct slice *error);
// ---- contract/types/src/routes_params.rs -------------------------------------------------------

#define MISTYPED TEXT("route-param-type")
void params_check_params(const struct ast_file *file, const struct types *types, struct slice_size_map index, struct sink_sink *sink);
// The outlet decodes even a query parameter at the row's span. A type error there can follow from
// a mismatch reported at the query's span.
struct syntax_span_list params_mistyped_rows(const struct ast_file *file, struct type_error_list errors);
bool params_receives(const struct route_param_kind_ast *kind, const struct types_ty *ty);
bool params_is_number(const struct types_ty *ty);
// The outlet supplies these props when no parameter claims their name.
struct slice_option params_supplied(const struct route_decl *row, struct slice prop, const struct types_ty *ty);
bool params_numeric(const struct route_param_kind_ast *kind);
struct slice params_mismatch(const struct route_decl *row, struct route_param param, struct slice prop, const struct types_ty *ty);
bool params_check_path(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// Lowering takes an absolute name and all captures after visit substitution.
bool params_expand_absolute_path(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct path_part_list *out, struct type_error *error);
// ---- contract/types/src/routes_reserved.rs -----------------------------------------------------

struct reserved_pattern reserved_pattern_route(const struct route_decl *row, struct slice_list_option pages);
struct reserved_pattern reserved_pattern_redirect(const struct route_redirect_decl *row);
bool reserved_pattern_admits(const struct reserved_pattern *self, struct slice segment, struct slice value, const struct ast_file *file);
struct slice_list reserved_pattern_parts(const struct reserved_pattern *self);
bool reserved_pattern_overlaps(const struct reserved_pattern *self, const struct reserved_pattern *other);
struct slice_option reserved_pattern_redirect_overlap(const struct reserved_pattern *self, const struct reserved_pattern *other, const struct ast_file *file);
struct slice_option reserved_pattern_example(const struct reserved_pattern *self, const struct reserved_pattern *other, const struct ast_file *file);
// Diagnose the first offending pair without changing the row name in the lookup error, which
// locates the later declaration in the source file.
struct slice_option reserved_conflict(const struct ast_file *file, const struct route_table *table, struct slice later);
struct slice reserved_constant_text(struct reserved_constant self);
struct reserved_constant_option reserved_constant(const struct expr *value);
// Earlier rows that could own this path given the arguments known at build time.
bool reserved_reservations(const struct route_table *table, struct expr_list args, struct syntax_span span, struct size_slice_pair_list_list *out, struct type_error *error);
// The first two open rows that match one URL, with that URL and where the later one is. With
// `captures`, only two rows with parameters count.
struct syntax_span_slice_pair_option reserved_shared_urls(const struct ast_file *file, bool captures);
// A named path becomes a string during lowering. Reject a call that could produce a different
// destination before that name is lost.
bool reserved_check_reserved_paths(const struct ast_file *file, const struct ast_component *root, struct type_error *error);
// ---- contract/types/src/routes_results.rs ------------------------------------------------------

bool results_declare(const struct ast_file *file, const struct routes_decl *routes, struct types_shapes *shapes, struct type_error *error);
// The components a destination can open. `./child` names one child for each route of `caller`.
struct slice_list_option results_screens(const struct routes_decl *routes, struct slice caller, struct slice name);
// ---- contract/types/src/routes_sheets.rs -------------------------------------------------------

bool sheets_check(const struct route_decl *row, struct type_error *error);
struct slice_list sheets_stops(struct slice raw);
// ---- contract/types/src/selection.rs -----------------------------------------------------------

// HTML's range replacement, with the field's id first (LLP 1069.001).
bool selection_range_text_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// `setSelectionRange("id", start, end[, direction][, then=action(values)])`: HTML's method, its
// field named first by `id`. `then=` runs once with what the field has selected.
bool selection_range_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// The DOM event record a handler's event offers its action as an optional last parameter, after
// whatever the event always carries (`key`'s name): the action takes it by declaring one more
// parameter, or leaves it. One rule for every such event: analysis counts it
// (`contract_analyze::handler_arity`), the view's handlers type it here, the runner appends it
// (`Event::record`), and the JS target passes it as a trailing argument a shorter action ignores.
struct slice_option selection_event_record(struct slice attr);
// Whether `attr` can hand its action a `record` (`event_record`). A field's selection can come as
// a `TextRange`, which `commitTextRange` takes back (LLP 1258.001 D3.2).
bool selection_event_hands(struct slice attr, struct slice record);
void selection_declare(const struct ast_file *file, struct types_shapes *shapes);
// Whether a handler of `event` takes its record after `scalars` other values.
bool selection_takes_record(const struct ast_file *file, struct slice event, size_t scalars);
// The fields of a pointer event that only an app that reads them has.
extern const struct slice_list POINTER_FIELDS;
// The field of a pointer event that takes a measurement of the text.
bool selection_is_character(struct slice shape, struct slice field);
// The place in `POINTER_FIELDS` of a field of a pointer event.
struct size_option selection_pointer_field(struct slice shape, struct slice field);
// Without a read the event has no such field, so the plan needs nothing new of a host.
void selection_drop_unread_pointer(struct types_shapes *shapes);
void selection_read_clock(const struct types_shapes *shapes, struct slice shape, struct slice field);
// Without a read the clock has no such field, as with `drop_unread_pointer`.
void selection_drop_unread_clock(struct types_shapes *shapes);
// Built-in host resource shapes (`LLP 1259.004`), registered after authored `file.shapes` so user
// declarations shadow cleanly without hitting `type-duplicate-shape`.
void selection_declare_host_shapes(const struct ast_file *file, struct types_shapes *shapes);
// HTML's popover methods, with an explicit source element for opening.
bool selection_popover_args(struct slice name, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// ---- contract/types/src/shadows.rs -------------------------------------------------------------

// These calls leave existing page source and write result names available.
bool shadows_stdlib_reserves_name(struct slice name);
// Each action and `fn` named like a standard function, by (its component, empty for a `fn`; its
// name). An action prop (`action`, its arity inferred) refuses no call's arguments, so none is
// listed.
void shadows_declare(const struct ast_file *file, struct types_shapes *shapes);
// What a refused call of `name` adds when it is the app's `fn` (`component` `None`) or an action
// of `component` that shadows a standard function: the author most likely meant the standard one.
// An action the root was expanded with (a child's, `sortBy#1` where the name was taken) is named
// when one component alone declares it, and otherwise not at all.
struct slice shadows_note(struct slice name, struct slice_option component, const struct types_shapes *shapes);
// ---- contract/types/src/sink.rs ----------------------------------------------------------------

// A diagnostic that can be reported on its own.
struct type_error type_error_new(struct slice id, struct slice message, struct syntax_span span);
struct type_error type_error_dependent_if(struct type_error self, bool dependent);
bool sink_err(struct slice id, struct slice message, struct syntax_span span, struct type_error *error);
bool sink_err_for_type(const struct types_ty *ty, struct slice id, struct slice message, struct syntax_span span, struct type_error *error);
bool sink_err_dependent(bool dependent, struct slice id, struct slice message, struct syntax_span span, struct type_error *error);
void sink_sink_push(struct sink_sink *self, struct type_error e);
// The type, or `?` once the refusal is recorded.
struct types_ty sink_sink_keep(struct sink_sink *self, struct types_ty_type_error_result result);
void sink_sink_keep_unit(struct sink_sink *self, struct unit_type_error_result result);
// ---- contract/types/src/slots.rs ---------------------------------------------------------------

// Check every view, including components and previews that expansion skips.
void slots_check(const struct ast_file *file, struct slice_size_map index, struct sink_sink *sink);
void slots_check_nodes(struct ast_node_list nodes, const struct ast_component *owner, const struct ast_file *file, struct slice_size_map index, struct slice_set renderers, struct sink_sink *sink);
// The first node under a use that belongs to no named slot. A condition is not content. A section
// or placeholder in it is refused on its own, with a better place for it.
const struct ast_node *slots_unnamed(struct ast_node_list children);
// Suggest an open slot only once. The spelling error explains why it is missing.
struct slice slots_choices(struct slice component, struct slice name, struct named_slot_list slots, struct slice_list *filled);
// ---- contract/types/src/static_data.rs ---------------------------------------------------------

// Maximum value nodes materialized from one static JSON file (`LLP 1234` D2).
enum : size_t { STATIC_DATA_MAX_VALUE_NODES = 16777216 };
// Maximum string byte length (`exact-plan` / VM `MAX_STRING`, 16 MiB).
enum : size_t { STATIC_DATA_MAX_STRING_BYTES = 16777216 };
// Parse, validate, and register all `data` declarations on `shapes`.
bool static_data_declare(const struct ast_file *file, struct types_shapes *shapes, struct type_error *error);
bool static_data_validator_bump(struct static_data_validator *self, struct slice ptr, struct type_error *error);
bool static_data_validator_validate(struct static_data_validator *self, const struct json_val *json, const struct types_ty *ty, struct slice ptr, struct plan_value *out, struct type_error *error);
bool static_data_validator_validate_list(struct static_data_validator *self, const struct json_val *json, const struct types_ty *elem, struct u32_option max, struct slice ptr, struct plan_value *out, struct type_error *error);
bool static_data_validator_validate_record(struct static_data_validator *self, const struct json_val *json, struct slice shape_name, struct slice ptr, struct plan_value *out, struct type_error *error);
bool static_data_validator_validate_tagged_enum(struct static_data_validator *self, const struct json_val *json, struct slice enum_name, struct slice ptr, struct plan_value *out, struct type_error *error);
bool static_data_validator_mismatch(const struct static_data_validator *self, struct slice ptr, struct slice expected, const struct json_val *got, struct plan_value *out, struct type_error *error);
bool static_data_check_refinement_value(const struct plan_value *val, const struct refinement_kind *kind, struct slice ptr, struct slice display, struct syntax_span span, struct type_error *error);
// Format an RFC 6901 JSON Pointer segment (`~` -> `~0`, `/` -> `~1`).
struct slice static_data_append_ptr(struct slice base, struct slice segment);
struct slice static_data_shown_ptr(struct slice ptr);
struct json_parser json_parser_new(struct slice src, struct slice display, struct syntax_span span);
bool json_parser_err(const struct json_parser *self, struct slice id, struct slice msg, struct type_error *error);
void json_parser_skip_ws(struct json_parser *self);
struct u8_option json_parser_peek(const struct json_parser *self);
bool json_parser_parse_root(struct json_parser *self, struct json_val *out, struct type_error *error);
bool json_parser_parse_number(struct json_parser *self, struct slice ptr, struct json_val *out, struct type_error *error);
bool inline_eval_bump(struct inline_eval *self, struct syntax_span span, struct slice ptr, struct type_error *error);
bool inline_eval_eval(struct inline_eval *self, const struct expr *expr, const struct types_ty *ty, struct slice ptr, struct plan_value *out, struct type_error *error);
bool static_data_types_compatible(const struct types_ty *actual, const struct types_ty *expected);
// ---- contract/types/src/strings.rs -------------------------------------------------------------

// The base locale's table.
struct slice_slice_map strings_strings_base_table(const struct strings_strings *self);
// A `fn` or a component binding in the call's scope can shadow the strings call.
bool strings_is_text_call(struct slice name, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes);
// `setLocale(tag)`: one string, the BCP 47 tag of the language the strings read (`"de"`,
// `"pt-BR"`), or `""` for the host's; a literal is checked here, any other at run time. Only an
// app with strings tables has a language to choose.
bool strings_set_locale_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// A literal key the base table has, and a named argument for exactly the placeholders its base
// text has, each a number, string, or bool.
bool strings_check_call(struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// ---- contract/types/src/surface_arguments.rs ---------------------------------------------------

void sink_sink_surface_arguments(struct sink_sink *self, uint32_t instance, struct syntax_span span, struct types_ty_list args);
// A checked surface's argument types at its expanded component instance.
struct types_ty_list_option component_types_surface_arguments(const struct component_types *self, uint32_t instance, struct syntax_span span);
// ---- contract/types/src/tagged_enums.rs --------------------------------------------------------

// Pre-register top-level `enum` names into `shapes` before shape cycle checks so `type`/`shape`
// fields can resolve declared enum references. A type, a string enum and a tagged enum share one
// set of names.
bool tagged_enums_register_names(const struct ast_file *file, struct types_shapes *shapes, struct type_error *error);
// Check enum/shape cycles and populate variant field types into `shapes`.
bool tagged_enums_declare(const struct ast_file *file, struct types_shapes *shapes, struct type_error *error);
// Type-check `Enum.Variant` or `Enum.Variant(args…)`.
bool tagged_enums_infer_variant(struct slice enum_name, struct slice variant, struct expr_list args, struct syntax_span span, const struct types_scope *scope, const struct types_shapes *shapes, struct types_ty *out, struct type_error *error);
// Flattened tagged-record layout for a declared payload `enum`: field 0 is the variant tag `"$":
// enum<...>`, followed by each variant's payload fields in declaration order (`Variant__field`).
struct slice_types_ty_pair_list_option types_shapes_enum_record_fields(const struct types_shapes *self, struct slice enum_name);
// Starting record field index for `variant`'s payload fields inside the flattened tagged record
// (after field 0 `"$"`).
struct size_option types_shapes_enum_variant_offset(const struct types_shapes *self, struct slice enum_name, struct slice variant);
// ---- contract/types/src/tasks.rs ---------------------------------------------------------------

// A child's state initializer that reads, through a prop, a resource or a mutation of a component
// around it whose instance starts with it: the two uses have no `if`, `match` or `for` between
// them, so their states start together, before that instance's requests are asked (LLP
// 1035.005.004 D2). A use in a region of its own is another instance, which starts once the
// region shows it, and may read them.
struct type_error_list tasks_starts_from_request(const struct expanded *ex);
// Check every task of `c` in the component's scope.
void tasks_check_tasks(const struct ast_component *c, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// A gate takes a bool, and a key is a string, number or bool, as a `for` key is: a task's, and a
// sequence's (LLP 1125 D2).
void tasks_check_gate(const struct expr *gate, const struct expr *key, struct slice what, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// ---- contract/types/src/tasks/sequences.rs -----------------------------------------------------

#define STEP TEXT("a step is a shape whose fields are, in order, `beat: number`, `src: string`, `gain: number`, `group: string`, `note: number`, `velocity: number`, `channel: number`, `duration: number` (beats until the note-off) and `haptic: string`, then optionally `playbackRate: number` and then `pan: number`")
#define SEQUENCES_PLAY TEXT("`play(tracks, bpm=120, from=-4, countIn=clicks, ended=finished)`: a list of tracks, then `bpm=` (beats a minute), `from=` (the beat at the start; below 0 a count-in), `countIn=` (steps played once over `[from, 0)`), `clock=` (a MIDI input to follow instead: `bpm=` is then its tempo until enough ticks came), `clockOut=` and `ended=` by name")
// Every sequence of `c`; `root` is whether `c` is the root component.
void sequences_check(const struct ast_component *c, bool root, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
bool sequences_err(struct slice message, struct syntax_span span, struct type_error *error);
bool sequences_play(const struct sequence *q, const struct types_scope *scope, const struct types_shapes *shapes, struct type_error *error);
// Whether shape `name`'s fields are `want`'s, by name and type, in order: all of them, or only
// the first `required`.
bool sequences_fits(const struct types_shapes *shapes, struct slice name, struct slice_types_ty_pair_list want, size_t required, struct slice *error);
bool sequences_track(struct slice name, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
bool sequences_step(struct slice name, const struct types_shapes *shapes, struct syntax_span span, struct type_error *error);
// A number written in the source, negated or not.
struct f64_option sequences_literal(const struct expr *e);
// ---- contract/types/src/text_ranges.rs ---------------------------------------------------------

// How a commit can end, in the words the host answers.
extern const struct slice_list STATUSES;
// An app's own type keeps its name. Such an app cannot use the built-in ranges.
void text_ranges_declare(const struct ast_file *file, struct types_shapes *shapes);
bool text_ranges_built_in(const struct types_shapes *shapes);
// The parameter types of `commitTextRange(range, replacement)`, or `None` for another source.
bool text_ranges_send(struct slice source, struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes, const struct types_ty *result, struct syntax_span span, struct types_ty_list_option *out, struct type_error *error);
// ---- contract/types/src/url.rs -----------------------------------------------------------------

// Strict base64 raster `data:` URL prefixes admitted on `UrlSink::ImageSrc`.
extern const struct slice_list RASTER_DATA_IMAGE_PREFIXES;
// Checks URL-scheme admission after rejecting control characters, trimming leading/trailing ASCII
// whitespace, and ASCII-case-folding the scheme.
//
// - Unconditionally refuses scheme-relative URLs (`//`, `/\`, `\/`, `\\`) after
//   mapping `\` to `/` per WHATWG special-URL parsing.
// - Allows relative paths (`/foo`, `./`, `../`, `?`, `#`).
// - Allows `http`, `https`, `mailto`, `tel` on `Href`/`SvgHref` or `http`, `https`
//   on `ImageSrc`, plus explicitly declared custom schemes.
// - Unconditionally refuses `javascript:` and `vbscript:` even if declared as
//   custom schemes.
// - Rejects `data:` on `Href` and `SvgHref`; on `ImageSrc`, allows only non-SVG
//   raster image data URLs (`png`, `jpeg`, `webp`, `gif`).
bool url_admit_url_scheme(struct slice raw, enum url_sink sink, struct slice_list declared_custom_schemes, struct url_refusal *error);
// Extract and normalize `scheme://host[:port]` (lowercased, default `:80`/`:443` stripped) from
// the literal head of `url` before any `{...}` interpolation, or explain why the head names no
// valid HTTP(S) origin (`LLP 1223.002` D4).
bool url_normalize_http_origin(struct slice url, struct slice *out, struct slice *error);
// ---- contract/types/src/uses.rs ----------------------------------------------------------------

// The declaration applies even if every caller supplies both props explicitly.
void uses_check_binding_pair(const struct ast_component *c, const struct component_types *ct, struct sink_sink *sink);
struct slice_size_map uses_component_index(const struct ast_file *file);
// Check prop names at each use. Return the sites where a misspelling explains a missing prop
// reported by expansion.
struct syntax_span_list uses_check_prop_names(const struct ast_file *file, struct slice_size_map index, struct sink_sink *sink);
// Describe unknown props and declared choices after the first unknown is found.
struct type_error uses_unknown_props(const struct ast_file *file, const struct ast_component *component, struct ast_attr_list args, struct syntax_span span);
// The root's scope as far as its declarations alone type it, for checking its call sites before
// the expanded view: anything not yet known is `?`, which unifies with every type, so this scope
// can hide an error from `prefer_call_sites` but never invent one.
struct types_scope uses_provisional_scope(const struct ast_component *c, const struct types *types, bool routes);
// `actions: false` checks only data arguments. Action bindings are checked by the full walk;
// their errors do not suppress independent child errors.
void uses_walk_uses(struct ast_node_list nodes, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_size_map index, bool actions, struct sink_sink *sink);
bool uses_walk_use_node(struct slice name, struct ast_attr_list args, struct ast_node_list children, struct syntax_span span, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_size_map index, bool actions, struct sink_sink *sink, struct type_error *error);
bool uses_walk_uses_each(struct slice var, struct slice_option each_idx, const struct expr *list, struct ast_node_list body, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_size_map index, bool actions, struct sink_sink *sink, struct type_error *error);
bool uses_walk_uses_match(const struct expr *subject, const struct slice_ast_node_list_pair *some, struct ast_node_list none, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_size_map index, bool actions, struct sink_sink *sink, struct type_error *error);
bool uses_walk_uses_match_arms(const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_size_map index, bool actions, struct sink_sink *sink, struct type_error *error);
void uses_walk_uses_let(struct slice name, const struct expr *value, struct ast_node_list body, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct slice_size_map index, bool actions, struct sink_sink *sink);
// Props and injects substitute the supplied expression into a handler.
bool uses_check_action_binding(struct slice name, const struct expr *value, struct syntax_span span, bool computed, bool provided, struct type_error *error);
// Child derives substitute their resolved expressions; root derives remain values that lowering
// cannot bind as action targets.
bool uses_computed_action(const struct expr *value, const struct types_scope *scope, const struct types *types, const struct ast_file *file);
// Prefer refusals at bindings over consequences in the expanded view. Misspelled props precede
// missing-prop errors; invalid action and data bindings precede errors inside callees.
// Action-binding errors affect ordering only; the data-argument and prop-name checks may suppress
// expanded child errors. Standalone child checks, their uses and expansion errors stay. Only
// refused builds pay for this walk.
struct type_error_list uses_prefer_call_sites(struct type_error_list errors, size_t independent, const struct ast_file *file, const struct types *types, const struct expanded *expanded);
// ---- contract/types/src/vnext.rs ---------------------------------------------------------------

struct u32_slice_pair *vnext_media_viewport(const struct ast_file *file);
// Resolve `action(T1, T2, ...)` or `action()` into `Ty::Action(Some(Vec<Ty>))`.
bool types_shapes_resolve_action_ty(const struct types_shapes *self, struct type_expr_list params, struct types_ty *out, struct type_error *error);
// Children are views over their props, checked standalone before the root inlines them, so an
// error in a child is reported in its own terms.
void vnext_check_children(const struct ast_file *file, struct types *types, struct sink_sink *sink);
// Check child uses before the expanded root; return the boundary between independent errors and
// errors substitution may have caused.
size_t vnext_check_root(const struct ast_file *file, struct types *types, const struct expanded *expanded, struct sink_sink *sink);
// Run all Contract vNext type checks on `file`. Returns immediately with zero allocations when no
// vNext constructs are present.
void vnext_check_file(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct sink_sink *sink);
// Visit each node with the scope that its own expressions see: a call after its `children`, and
// any other node before the nodes in it.
void vnext_visit_scoped(struct ast_node_list nodes, const struct types_scope *scope, const struct types_shapes *shapes, void (*visit)(void *context, const struct ast_node *, const struct types_scope *), void *context);
// Check every action that a call passes to a typed `action(T...)` prop.
void vnext_check_typed_action_args(const struct ast_node *node, const struct types_scope *scope, const struct types *types, const struct ast_file *file, struct sink_sink *sink);
void vnext_check_handler_expr(struct slice attr, struct slice_option control, const struct expr *expr, struct slice_types_ty_list_map typed_props, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
void vnext_check_child_action_calls_in_stmts(struct stmt_list stmts, struct slice_types_ty_list_map typed_props, const struct types_scope *scope, const struct types_shapes *shapes, struct sink_sink *sink);
// Typecheck top-level pure `assert` declarations.
void vnext_check_asserts(const struct ast_file *file, const struct types *types, struct sink_sink *sink);
// Typecheck build-time pure component state-transition `assert` scenarios (`LLP 1223.002` D2).
void vnext_check_assert_scenarios(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct sink_sink *sink);
// Typecheck top-level `preview "..." (...)` blocks against declared components and props.
void vnext_check_previews(const struct ast_file *file, const struct types *types, struct sink_sink *sink);
#endif
