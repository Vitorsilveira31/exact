// Lowering: the typed, analyzed AST → a plan.
#ifndef COMPILER_LOWER_H
#define COMPILER_LOWER_H
#include "../modules/modules.h"

enum a11y_visibility_kind : uint8_t {
    A11Y_VISIBILITY_VISIBLE,
    A11Y_VISIBILITY_HIDDEN,
    A11Y_VISIBILITY_CONDITIONAL,
};
struct a11y_visibility {
    enum a11y_visibility_kind kind;
    union {
        struct expr conditional;
    };
};

// An attribute that names elements.
struct access_actions_names {
    struct slice attr;
    // The elements that it names, and what to do with one.
    struct slice targets;
    struct slice target;
    struct slice example;
    // Whether it takes a single id.
    bool one;
};

// The conditions and loops around an element, outermost first.
struct access_actions_branch {
    struct syntax_span at;
    size_t arm;
    bool repeats;
};

struct access_actions_branch_list {
    struct access_actions_branch *at;
    uint32_t count, room;
};

struct access_actions_target {
    struct access_actions_branch_list path;
    // The attribute that can name this element.
    struct slice_option of;
};

struct access_actions_owner {
    const struct access_actions_names *names;
    struct access_actions_branch_list path;
    uint32_t instance;
    const struct ast_attr *attr;
};

// The first use of each attribute.
struct access_actions_uses {
    struct syntax_span_option actions;
    struct syntax_span_option details;
    // `list` on a range, whose host marks the suggestions along the track.
    struct syntax_span_option marks;
    // `list` on a text field.
    struct syntax_span_option suggestions;
};

// The part a row belongs in, in the order the parts show.
enum alert_parts_part : uint8_t {
    ALERT_PARTS_PART_MESSAGE,
    ALERT_PARTS_PART_INPUT,
    ALERT_PARTS_PART_ACTIONS,
};

// A `button` named as a part (LLP 1139 D6), which lowering judges where it decides whether the
// platform draws it.
struct control_part {
    // The button's node, as written (an instance's keeps it).
    struct syntax_span node;
    // Where it is named as the part.
    struct syntax_span mark;
    // The part's name and its component's.
    struct slice part;
    struct slice component;
    // Whether the part is named for the `control` group (alone).
    bool control;
};

// What the Forma IR says of a component's anatomy (LLP 1139 D5).
struct anatomy_described {
    // Each part: its name, its groups, and whether its node holds the slot's `children`.
    struct slice_slice_list_bool_triple_list parts;
    // Each variant prop (an `enum<…>` or `bool` prop a `class` condition, or a row's `?:` or
    // `match`, of the component's view reads), with its options.
    struct slice_slice_list_pair_list variants;
    // Whether it is an exported library component (LLP 1139 D0).
    bool library;
    // An exported library component's slot chain (LLP 1139 D4), root first: each node's tag
    // and the rows of the deny-list its classes (every branch and state layer) and its own
    // attributes write, each `(row, value)` as written (a `?:`'s every leaf; `?` for one no
    // literal says). What the design server asks `slot::denied` of on a candidate fold.
    struct slice_slice_slice_pair_list_pair_list chain;
};

struct lower_error_list {
    struct lower_error *at;
    uint32_t count, room;
};

// What `control` finds.
struct controls {
    // Each control drawn by hand, or missing what its platform control needs.
    struct lower_error_list refused;
    // Each default `button` with a control's role, refused (with its node's span) only where
    // lowering draws it as a bare box: whether the platform draws it is lowering's decision
    // (`button_appearance`).
    struct lower_error_list buttons;
};

// What the button rules read of a component: its name, its state names, and its derives, through
// which a look or a label may read a state.
struct buttons {
    struct slice comp;
    struct slice_list states;
    struct ast_binding_list derives;
    // Each text of the view with a literal `id`: what `aria-labelledby` names (`None` where
    // two texts take one id, in two arms).
    struct slice_expr_ref_slice_list_pair_option_map labels;
};

enum platform_source_kind : uint8_t {
    PLATFORM_SOURCE_VIEW,
    PLATFORM_SOURCE_SLOT,
    PLATFORM_SOURCE_APP,
};
struct platform_source {
    enum platform_source_kind kind;
    union {
        size_t view;
        size_t slot;
        const struct ast_component *app;
    };
};

// What a walk of a component finds: each read, each state an action assigns the viewport, each
// action parameter a call passes it.
struct platform_found {
    struct syntax_span_list reads;
    struct slice_list states;
    struct slice_size_pair_list params;
};

// A `fn`: which parameters' `displayMode` it reads, itself or through a `fn` it passes them to,
// and which it may return.
struct platform_summary {
    struct slice name;
    struct size_list reads;
    struct size_list returns;
};

struct platform_summary_list {
    struct platform_summary *at;
    uint32_t count, room;
};

struct scan {
    struct platform_summary_list fns;
};

// One walk's context.
struct platform_cx {
    const struct scan *scan;
    struct slice_list actions;
    struct platform_found *found;
};

// One row of a chain node: what `denied` reads, the value as written (each leaf of a `?:`,
// `match` or `let`; `UNFOLDED` for a computation), and where.
struct lower_slot_row {
    struct slice row;
    struct slice value;
    struct syntax_span span;
};

// One compiled pure `assert` item inside the throwaway assertion `Plan`.
struct assert_item {
    // Authored span of the `assert` declaration.
    struct syntax_span span;
    // Compiled left-hand side (or boolean condition when `rhs` is `None`).
    struct plan_code lhs;
    // Optional compiled right-hand side for `assert lhs === rhs`.
    struct plan_code_option rhs;
};

// One compiled pure route `pages=<expr>` item inside the throwaway evaluation `Plan` (`LLP 1235`
// D1).
struct route_pages_item {
    // Route name (`RouteDecl::name`).
    struct slice route_name;
    // Route pattern (`RouteDecl::pattern`).
    struct slice pattern;
    // Authored span of the `pages=` attribute.
    struct syntax_span span;
    // Compiled `pages=` expression bytecode returning `string[]`.
    struct plan_code code;
};

// A declared kind: its table row and its paint rows, its own (`""`) and each state's.
struct atoms_declared {
    struct json row;
    struct slice_json_list_pair_list paint;
};

// One atom's style as its declaration writes it.
struct atom_style {
    // Paint rows by state: `""` the pill's own, then `hover`, `checked`.
    struct slice_json_list_pair_list paint;
    struct slice_option padding;
    struct slice_option icon_size;
    struct slice_option gap;
    struct f64_syntax_span_pair_option border_width;
    struct bool_syntax_span_pair_option border_style;
};

// A direct source keeps its diagnostics even if another image selects the same file through a
// match or a list.
struct svg_images {
    struct slice_list paths;
    struct slice_bool_map direct;
};

// Only a use of the bound item as an image source selects the list's entries. Other bindings hide
// an outer name, even if their values are unknown.
struct lower_bundled_scope {
    const struct ast_component *component;
    struct slice_expr_list_pair_list items;
};

enum bare_kind : uint8_t {
    BARE_FACE,
    BARE_DROPS,
    BARE_PLACE,
    BARE_STYLE,
};
// Why a default button is bare (LLP 1116.014 D1): the edit that fixes it depends on which.
struct bare {
    enum bare_kind kind;
    union {
        // An attribute of the button, as written, that CSS UI 4 §7.2.1 says drops the
        // platform's appearance.
        struct slice drops;
    };
};

// An element whose children are being lowered, and what it says of them.
struct naming {
    uint32_t node;
    struct u32_option_u32_pair instance;
    struct ast_attr_list rows;
};

// What an element's attributes say of named children, and its own name.
struct split {
    // The rows for named children.
    struct ast_attr_list rows;
    // The `id` by which an element around this one names it.
    struct slice_option id;
    // The attributes that are left, where that is not all of them.
    struct ast_attr_list_option own;
};

enum window_margin_kind : uint8_t {
    WINDOW_MARGIN_POINTS,
    WINDOW_MARGIN_HAIRLINE,
};
// A fixed margin, in layout points or device pixels.
struct window_margin {
    enum window_margin_kind kind;
    union {
        // An absolute length in layout points.
        float points;
    };
};

// Context key distinguishing compiled-once lowering variants of one component (`LLP 1243.002`
// D4).
struct context_key {
    bool popover_child;
    bool a11y_merged;
};

struct compiled_def {
    uint32_t id;
    size_t ci;
    uint32_t arm;
    uint32_t instance;
    struct context_key context;
    struct u32_option group;
    struct u32_option_list props;
    // Action placeholders in the same order as the value inputs.
    struct u32_option_list action_props;
    // Local state slots owned by `arm`.
    struct u32_list slots;
    // Local actions declared by this component (followed by `action_props` in
    // `action_names`).
    struct u32_list local_actions;
    // Whether this def emitted a `component_def_frames` row or uses Slice-B features.
    bool framed;
    struct size_list derives;
    const struct ast_component *component;
};

// The name tables an expression of one declaration compiles against.
struct mappings {
    const struct ast_component *root;
    struct u32_list slots;
    struct u32_list derives;
    struct u32_list actions;
    struct u32_list resources;
    struct slice_size_size_result_map slot_names;
    struct slice_size_map action_names;
    struct size_size_map action_prop_types;
    struct size_u32_option_list_u32_option_triple active;
};

struct slice_context_key_pair_compiled_def_map {
    struct slice_context_key_pair_compiled_def_map_entry *at;
    uint32_t count, room;
};

struct slice_syntax_span_bool_triple_context_key_map {
    struct slice_syntax_span_bool_triple_context_key_map_entry *at;
    uint32_t count, room;
};

struct slice_parents_pair_parents_map {
    struct slice_parents_pair_parents_map_entry *at;
    uint32_t count, room;
};

struct u32_mappings_map {
    struct u32_mappings_map_entry *at;
    uint32_t count, room;
};

struct compiled {
    struct slice_context_key_pair_compiled_def_map defs;
    struct slice_syntax_span_bool_triple_context_key_map site_contexts;
    // Known answers of `Lowerer::fill_parents`.
    struct slice_parents_pair_parents_map fill_parents;
    size_t active_component;
    struct u32_option_list active_props;
    struct size_size_map active_action_prop_types;
    struct u32_option active_instance;
    // The declaration being lowered, `None` for the root: a queued choice compiles in it.
    struct u32_option active_def;
    // Each lowered declaration's name tables, for choices compiled after it.
    struct u32_mappings_map mappings;
};

enum site_step_kind : uint8_t {
    SITE_STEP_READY,
    SITE_STEP_FILTER,
    SITE_STEP_INLINE,
};
struct site_step {
    enum site_step_kind kind;
    union {
        struct {
            struct slice_set names;
            bool nested;
        } inline_;
    };
};

struct slice_context_key_pair_set {
    struct slice_context_key_pair *at;
    uint32_t count, room;
};

struct components_admit_prepared {
    struct types_option types;
    struct expanded expanded;
    struct ast_component_list called;
    struct slice_context_key_pair_set defs;
    struct slice_syntax_span_bool_triple_context_key_map site_contexts;
    struct slice_expr_option_map a11y_templates;
};

// Final admission stage of one component declaration in a lowering pass.
enum framing_stage : uint8_t {
    // Compiled once as a pure-display `ComponentDef` (no `component_def_frames` row).
    FRAMING_STAGE_DISPLAY,
    // Compiled once as a Slice-B framed `ComponentDef`.
    FRAMING_STAGE_FRAME,
    // Kept inline or fell back to inline expansion.
    FRAMING_STAGE_FALLBACK,
};

// Per-component framing admission record.
struct component_census {
    // Component name as declared.
    struct slice name;
    // Original declaration span.
    struct syntax_span span;
    // Final admission stage.
    enum framing_stage stage;
    // First blocking rejection or fallback reason when `FramingStage::Fallback`.
    struct slice_option rejection_reason;
    // Observed use-site context counts (e.g. `"default"`, `"$a11y"`, `"tainted"`,
    // `"unproved_tint"`).
    struct slice_size_map context_counts;
    // Final compiled `component_defs` names emitted for this component.
    struct slice_list final_defs;
    // Uses of this component that remained expanded inline.
    size_t remaining_inline_uses;
};

struct component_census_list {
    struct component_census *at;
    uint32_t count, room;
};

// Whole-plan opt-in framing admission census.
struct framing_census {
    // Per-component records (excluding the entry root component at index 0).
    struct component_census_list components;
    // All final `component_defs` names emitted in the plan.
    struct slice_list final_defs;
    // Total compiled `component_uses` rows in the plan.
    size_t total_compiled_uses;
    // Total component uses remaining expanded inline across the root and compiled bodies.
    size_t remaining_inline_uses;
    // Final `plan.nodes.len()`.
    size_t plan_nodes;
    // Whether `entry.rs` re-expanded frontend-unexpanded components after selective fallback.
    bool used_entry_fallback;
};

struct drawings {
    size_t arms;
    // The props that choose the arm.
    struct slice_set chosen_by;
};

struct shared_inputs {
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map styles;
    struct slice_set tint_props;
    bool hidden_prop;
    // A size reads its number through another prop, such as a field of a record.
    bool number_within;
};

enum style_leaf_kind : uint8_t {
    STYLE_LEAF_NUMBER,
    STYLE_LEAF_STRING,
    STYLE_LEAF_BOOL,
    STYLE_LEAF_IDENT,
};
// Keep literals and bare names out of the expression cache.
struct style_leaf {
    enum style_leaf_kind kind;
    union {
        uint64_t number;
        struct slice string;
        bool bool_;
        struct slice ident;
    };
};

struct style_check {
    struct slice attr;
    bool written;
    struct generated_style_id_list rows;
    bool shorthand;
    struct syntax_span_option site;
};

// A control the app draws, its first use, and where its accent comes from.
struct used {
    struct slice control;
    struct syntax_span at;
    struct syntax_span_option accent;
    struct slice_list own;
};

struct control_roles_part_list {
    struct control_roles_part *at;
    uint32_t count, room;
};

struct icons_target_ref_list {
    const struct icons_target **at;
    uint32_t count, room;
};

// One line of `unreachable`: a parameter one declaration sets, and every host and control that
// does not honour it.
struct control_roles_found {
    struct slice parameter;
    struct syntax_span span;
    uint32_t line;
    struct control_roles_part_list parts;
    struct icons_target_ref_list targets;
};

// Controls on hosts that leave the parameter alone for one reason.
struct control_roles_part {
    struct slice_list hosts;
    struct slice_list controls;
    struct slice why;
};

// A node's rows as they may hold: its own, and each set of classes it may take (a conditional
// `class` gives one set a branch), its classes' rows in order.
struct lower_control_roles_rows {
    struct ast_attr_list own;
    struct ast_attr_ref_list_list branches;
};

// Early-stop mode for the design server's retention and write-check builds.
enum stop_mode : uint8_t {
    // Stop once the design's retention and synthetic candidates are known.
    STOP_MODE_RETENTION_ONLY,
    // Stop before the view's first element, and after the first refusal.
    STOP_MODE_BEFORE_VIEW,
    // Stop after the first refusal anywhere in lowering.
    STOP_MODE_FIRST_REFUSAL,
};

struct slice_declared_view_map {
    struct slice_declared_view_map_entry *at;
    uint32_t count, room;
};

struct stop_mode_option {
    bool some;
    enum stop_mode value;
};

struct rows_said_list {
    struct rows_said *at;
    uint32_t count, room;
};

// The design's uses the row map leaves to the build: every word a literal writes outside a judged
// row (a role's other name inside one too), each role such a word names, and whether a style row
// it leaves is computed, where a string from data may name any token.
struct left {
    struct slice_set words;
    struct slice_set roles;
    bool computed;
};

// The expansion's design-independent token uses, bound to the proposed design's names by `bind`.
// A raw literal is kept once per strictness, preserving the first source location at which an
// expression must fold.
struct scan_read {
    struct slice_syntax_span_bool_triple_list literals;
    bool computed;
    bool computed_measure;
    struct slice_set folded;
    // Literal and typed rows, with their fonts, for the server's trigger (`rows::check`). SVG
    // rows are renamed and coerced as lowering does.
    struct rows_said_list rows;
    // What those rows leave to the build (`rows::Left`).
    struct left left;
};

struct lower_rows_row_list {
    struct lower_rows_row *at;
    uint32_t count, room;
};

// A validated expansion's token uses and grouped row map. Only the compiler driver may offer this
// again, after validating its loaded program, strings, types and expansion
// (`contract::retained`).
struct design_scan {
    struct rows_declared *declared;
    struct slice_declared_view_map views;
    struct ast_attr_list carried_rows;
    struct scan_read read;
    struct lower_rows_row_list rows;
};

struct design_scan_option {
    bool some;
    struct design_scan value;
};

// Optional controls passed into a lowering run (`LLP 1243.003` D1).
struct lower_options {
    // The explicit publication target, absent for portable plans.
    struct slice_option shortcut_platform;
    // The host that a check or a build names. Also set for the compile of the whole program,
    // which has no publication target.
    struct slice_option named_host;
    // The plan runs without a host, so nothing in it may depend on the machine that compiles
    // it.
    bool hostless;
    // True only for an explicit Android publication or check.
    bool android_target;
    // True only for an explicit iOS publication or check.
    bool ios_target;
    // Admit web-only handlers during a web build or language check.
    bool web_target;
    // Recheck named paths after expansion for opted-in web tables.
    bool reserve_literals;
    // Declared package views for this compilation, keyed by tag.
    struct slice_declared_view_map declared_views;
    // Optional early-stop mode for design-server builds.
    struct stop_mode_option stop;
    // Whether to compute and capture the reusable design scan, literal rows, and retention.
    bool keep_design_scan;
    // Previously validated design scan offered for reuse.
    struct design_scan_option offered_design_scan;
    // Collect SVG lookups for a live preview, including unsuccessful reads.
    bool observe_icon_paths;
    // Capture the per-component framing admission census (`LLP 1191` S4a, `LLP 1243.002` D4).
    bool capture_framing_census;
    // Record target selection and asset reads (`LowerCapture::reads`).
    bool record_reads;
    // Components to expand inside a `canvas`, which takes the platform's look from a button
    // in them. Lowering adds to it when it compiles a page again.
    struct slice_set in_canvas;
};

struct framing_census_option {
    bool some;
    struct framing_census value;
};

struct icons_target_list {
    struct icons_target *at;
    uint32_t count, room;
};

struct asset_read_list {
    struct asset_read *at;
    uint32_t count, room;
};

// Inputs read during lowering, after source and manifest loading.
struct lower_reads {
    struct icons_target_list targets;
    struct asset_read_list assets;
};

struct lower_reads_option {
    bool some;
    struct lower_reads value;
};

// Lowering outputs requested by design tools and live previews.
struct lower_capture {
    // Authored SVG paths, before following links.
    struct slice_list icon_paths;
    // The last design's view retention and native-param roots (D7).
    struct retention_option retention;
    // Synthetic token expressions before dropping those that do not fold.
    struct slice_bool_pair_list synthetic_candidates;
    // Literal and typed style rows for `theme::rows::check`.
    struct lower_rows_row_list rows;
    // Token uses left to the build by `rows`.
    struct left left;
    // Reusable design scan for subsequent checks of the same expansion.
    struct design_scan_option design_scan;
    // Opt-in framing admission census when requested via
    // `LowerOptions::capture_framing_census`.
    struct framing_census_option framing_census;
    // Files and targets consulted by this run, when requested.
    struct lower_reads_option reads;
    // The task of each `timer_delays` row of the plan, in order.
    struct task_list delays;
    // The calls that include each image and dialog that has no name.
    struct syntax_span_syntax_span_list_map unnamed_calls;
};

enum asset_read_kind : uint8_t {
    ASSET_READ_SVG,
    ASSET_READ_PACKAGE_ICON,
    ASSET_READ_LOCAL,
};
struct asset_read {
    enum asset_read_kind kind;
    union {
        // An app SVG can be missing when the host supplies it at run time.
        struct {
            struct slice first;
            struct u8_x32_option second;
        } svg;
        struct {
            struct slice path;
            struct slice root;
            struct u8_x32 digest;
        } package_icon;
        // Fonts and sounds must still resolve to the file admitted under the app root.
        struct {
            struct slice path;
            struct slice resolved;
            struct u8_x32 digest;
        } local;
    };
};

// Only the kernel's row grammar is independent of the node's fonts and scope.
struct style_validation_cache {
    struct style_props_option probe;
    struct generated_style_id_u64_pair_set numbers;
    struct generated_style_id_slice_set_map strings;
};

struct icons_resolved_list {
    struct icons_resolved *at;
    uint32_t count, room;
};

// The tokens an app declares, as a `var()` may name them.
struct var_tokens_tokens {
    struct slice_slice_syntax_span_pair_map properties;
    // Each token's name as written, with its kind when the design checks.
    struct slice_measure_kind_option_pair_list names;
    // Whether the app has a design (`app.forma`, a package's, an inline `theme`).
    bool designed;
    // Whether the design parsed. One that does not is refused where the design is read, so
    // its `var()`s are written as names and refused no further.
    bool parsed;
};

struct var_tokens_tokens_option {
    bool some;
    struct var_tokens_tokens value;
};

// An app's design as `Tokens::of` reads it: `app.forma`'s text, its packages' designs and an
// inline `theme`, plus lazily computed `Tokens` so `carried` never re-parses/re-folds the design
// per `var(` attribute.
struct var_tokens_noted {
    struct slice_option design;
    struct design_source_list packages;
    struct theme_decl_option theme;
    struct var_tokens_tokens_option tokens;
};

struct var_tokens_noted_option {
    bool some;
    struct var_tokens_noted value;
};

struct param_token_list {
    struct param_token *at;
    uint32_t count, room;
};

// Per-compilation design/theme/icon/view state threaded explicitly through lowering and checks.
struct lower_cx {
    struct slice_option shortcut_platform;
    struct slice_option named_host;
    bool hostless;
    bool android_target;
    bool ios_target;
    bool web_target;
    bool native_scene;
    bool reserve_literals;
    // The alerts whose first text is their name on this target.
    struct syntax_span_set titled_alerts;
    struct syntax_span_syntax_span_list_map unnamed_calls;
    struct style_validation_cache style_cache;
    // Resolved icons for this design, and the targets the app ships.
    struct icons_resolved_list icons;
    struct slice_list_option icon_paths;
    // The files lowering read (`LowerCapture::reads`), when recorded.
    struct lower_reads_option reads;
    // The manifest's `lang`.
    struct slice_option page_language;
    // Shipped targets for the app being lowered.
    struct icons_target_list targets;
    // Icons named by literal sources, and whether any `symbol:` source was computed.
    struct slice_list icons_used;
    bool icons_computed;
    // Whether a lowering has read the design's icons, so a name not among them is unknown.
    bool icons_read;
    // Icons declared in the design that were refused.
    struct slice_list icons_refused;
    // Package views declared for this build, by tag.
    struct slice_declared_view_map declared_views;
    // Every token name declared by the design (prevents base-scale lookup shadowing).
    struct slice_list scale_declared;
    // Source ids of merged package designs, indexed by band.
    struct u32_list package_sources;
    // White's lowest contrast over `AccentColor`, and whether it falls in dark mode.
    struct f64_bool_pair_option accent_ink;
    // `AccentColor`'s lowest contrast as a link's text, and whether it falls in dark mode.
    struct f64_bool_pair_option accent_text;
    // The first link whose text takes the link role's colour.
    struct syntax_span_option accent_link;
    // Design snapshot for lazy `var()` token checking on carried props.
    struct var_tokens_noted_option var_design;
    // Roles overridden by this design (`AccentColor`, `placeholder`, …) with their spans.
    struct slice_syntax_span_pair_list roles;
    // Axes declared by this design, each with its values.
    struct slice_slice_list_pair_list axes;
    // Synthetic token candidates collected before folding.
    struct slice_bool_pair_list candidates;
    // Synthetic color literals already refused for missing tokens.
    struct syntax_span_set refused_colors;
    // Length, number, and other non-color tokens with distinct tuple values.
    struct slice_measure_kind_slice_list_triple_list measures;
    // View retention and native-param roots.
    struct retention_option retention;
    // Duration and easing tokens (`name`, `value`).
    struct slice_slice_pair_list motion;
    // Kinded component params as tokens.
    struct param_token_list params;
    // Every component param (including bad kinds) for error display rewriting.
    struct param_token_list shown;
    // Early-stop mode for design-server builds.
    struct stop_mode_option stop;
    // Whether design-scan reuse and row capture are enabled.
    bool keep_design_scan;
    // Offered/captured design scan.
    struct design_scan_option design_scan;
    // Captured grouped style rows.
    struct lower_rows_row_list rows;
    // Token uses left to the build by `rows`.
    struct left left;
    // Whether to retain the opt-in framing admission census on `LowerCapture`.
    bool capture_framing_census;
    // Collected opt-in framing admission census, populated only when requested.
    struct framing_census_option framing_census;
    // `LowerCapture::delays`.
    struct task_list delays;
    // Components to expand, since a call changes the look of a button in them. Lowering stops
    // when it finds one.
    struct slice_set apart;
    // `LowerOptions::in_canvas`. Lowering stops when it finds another.
    struct slice_set in_canvas;
};

enum edits_fix_kind : uint8_t {
    EDITS_FIX_BARE,
    EDITS_FIX_SPELLING,
    EDITS_FIX_ACCENT,
    EDITS_FIX_WASH,
    EDITS_FIX_UNKNOWN,
};
struct edits_fix {
    enum edits_fix_kind kind;
    union {
        // A role written bare (`secondary-label`): it is `-exact-secondary-label`.
        struct slice bare;
        // A role by a near spelling: UIKit's `-exact-system-fill` is `-exact-fill`.
        struct slice spelling;
    };
};

// A word of a colour value that is not a colour, and the edit that makes it one (LLP 1081 D2:
// Exact's roles are `-exact-<role>`, CSS's system colours their own names).
struct role_edit {
    struct slice word;
    struct size_range at;
    struct edits_fix fix;
};

// Component compilation tier selected by the caller (`LLP 1243.002` §1).
enum component_tier : uint8_t {
    // Full syntactic inlining (behavioral oracle).
    COMPONENT_TIER_INLINE,
    // Format-6 `COMPONENTS_FORMAT_DIGEST` pure-display compiled-once components (Slice A1/A2;
    // supported natively by `CoreEngine`, `web/`, and `runner/`).
    COMPONENT_TIER_DEFS,
    // Format-6 `FRAMES_FORMAT_DIGEST` closed-interface framed components (Slice B; supported
    // by `CoreEngine` and `web/`, refused by `runner/`).
    COMPONENT_TIER_FRAMES,
};

struct u32_surface_type_list_map {
    struct u32_surface_type_list_map_entry *at;
    uint32_t count, room;
};

struct u32_surface_type_list_map_option {
    bool some;
    struct u32_surface_type_list_map value;
};

struct selection_list {
    struct selection *at;
    uint32_t count, room;
};

struct selection_pending_list {
    struct selection_pending *at;
    uint32_t count, room;
};

struct attribute_arms_list {
    struct attribute_arms *at;
    uint32_t count, room;
};

struct node_site_list {
    struct node_site *at;
    uint32_t count, room;
};

struct sites_declared_list {
    struct sites_declared *at;
    uint32_t count, room;
};

struct binding_spans {
    bool literal_props;
    struct u32_u16_pair_syntax_span_map props;
    struct u32_u32_pair_syntax_span_map events;
};

struct binding_spans_option {
    bool some;
    struct binding_spans value;
};

struct slice_event_field_map {
    struct slice_event_field_map_entry *at;
    uint32_t count, room;
};

struct drag_path_list {
    struct drag_path *at;
    uint32_t count, room;
};

// Where every row the map describes came from, in plan order.
struct sites {
    bool capture_omissions;
    bool capture_uses;
    // Checked argument types keyed by the plan's surface row index.
    struct u32_surface_type_list_map_option surface_signatures;
    // Whether a surface call whose argument types are unknown is refused.
    bool needs_signatures;
    // Declaration choices, compiled separately from the release plan.
    struct selection_list selections;
    // The development evaluator's plan, absent when no choice needs it.
    struct plan_option selection_program;
    // Target checks need the original plan and locations when a literal argument excludes an
    // arm from the published plan.
    struct plan_sites_pair *unpruned;
    struct selection_pending_list pending;
    // Authored attribute arms, independent from declaration choices.
    struct attribute_arms_list attribute_arms;
    // Arm evaluator code appended to the declaration evaluator or the release plan.
    struct u8_list arm_program;
    // Last authored tokens keyed by diagnostic declaration spans.
    struct syntax_span_syntax_span_map extents;
    // The expanded app followed by each shared body, whose root has no caller.
    struct instance_list instances;
    // Calls finish after their slot fills. Keep the plan ID beside each call site.
    struct syntax_span_u32_pair_list component_uses;
    // The declaring instance of each plan region.
    struct u32_list regions;
    // Each plan region's `if`, `for` or `match` declaration: its first token and its last.
    struct syntax_span_syntax_span_pair_list region_spans;
    struct u32_u32_map region_tags;
    // One per plan node, in the `nodes` table's order.
    struct node_site_list nodes;
    // Ordinary views that request scrolling on every branch, in plan order.
    struct u32_list scroll_boxes;
    // The plan's slots: the declaring `state` or `mutation`.
    struct sites_declared_list slots;
    // The plan's settled derives and executable instance expressions.
    struct sites_declared_list derives;
    // The plan's resources, including a placeholder's owner declaration.
    struct sites_declared_list resources;
    // The plan's actions, a child's lifted `name#N` included.
    struct sites_declared_list actions;
    struct syntax_span_list timers;
    struct syntax_span_list sequences;
    // Authored property and event tokens used by host diagnostics.
    struct binding_spans_option binding_spans;
    // Names of root tool declarations, in plan order, for host admission.
    struct syntax_span_list tool_names;
    // Drop handlers on fully mounted tile grids.
    struct syntax_span_set grid_reorder;
    // Reads of host-dependent fields, keyed by qualified name.
    struct slice_event_field_map event_fields;
    // For the web, which writes a repeated function once.
    struct u8_list_asm_expansion_list_map expansions;
    struct u32_option current_action;
    struct u32_set focus_stores;
    bool reads_saved_focus;
    // Suppression checkboxes, once per declaration.
    struct syntax_span_set alert_checkboxes;
    // First button receiving an ordered snapshot of row keys.
    struct syntax_span_option list_action;
    // First keyed list selection binding.
    struct syntax_span_option list_selection;
    // First use of `compact` in a `listStyle`, and of a section's prominent heading
    // (`strong`), for host admission.
    struct slice_syntax_span_map list_looks;
    // First dialog bound to an item.
    struct syntax_span_option dialog_bind;
    // First query of a split decision.
    struct syntax_span_option split_read;
    // First use of the choice to hide a split's pane, and its spelling.
    struct slice_syntax_span_pair_option pane_choice;
    // First preferred width requested by a form sheet.
    struct syntax_span_option form_width;
    // The `files=` of each share request and its literal file paths, keyed as `commands`, for
    // hosts that share less.
    struct u32_size_pair_syntax_span_syntax_span_list_pair_map share_files;
    // The `files=` of each `DataTransfer`, for a host that starts no drags.
    struct syntax_span_list drag_files;
    // What the source says about the paths in them.
    struct drag_path_list drag_paths;
    // The rows that a press gives a named child, for the hosts that leave them out.
    struct syntax_span_slice_pair_list pressed_children;
    // First node with inline atoms, for host admission.
    struct syntax_span_option atoms;
    // First node whose atoms no native host draws: those without `atomFaces`.
    struct syntax_span_option undrawn_atoms;
    // First node whose atoms no Android canvas draws: a `textarea`, or a `text` inside
    // another.
    struct syntax_span_option apple_atoms;
    // First `input` with decorations, which iOS paints on a `textarea` alone.
    struct syntax_span_option input_decorations;
    // First applied dialog backdrop declaration.
    struct syntax_span_option backdrop;
    // First drop that needs a host with section-local row positions.
    struct syntax_span_option section_reorder;
    // First keyboard dismissal request on a multiline editor.
    struct syntax_span_option textarea_dismissal;
    // First element suggested to a window's screen reader.
    struct syntax_span_option default_focus;
    // First text that says how a screen reader reads its words.
    struct syntax_span_option speak_as;
    // First element whose details a screen reader offers on demand.
    struct syntax_span_option access_details;
    // First `list` on a range, whose suggestions a host marks along the track.
    struct syntax_span_option slider_marks;
    // First `list` on a text field.
    struct syntax_span_option text_suggestions;
    // First element that says where VoiceOver's touch starts.
    struct syntax_span_option activation_point;
    // First button with other spoken names.
    struct syntax_span_option input_labels;
    // First button with a spoken value.
    struct syntax_span_option button_value;
    // First slider whose fill starts at a neutral value.
    struct syntax_span_option neutral_value;
    // First range drawn as a stepper.
    struct syntax_span_option stepper;
    // Authored uses of each inline SVG filter element, before component reuse.
    struct slice_syntax_span_set_map svg_filters;
    // First explicit default button in a header or alert.
    struct syntax_span_option return_default;
    // First header button with a system role.
    struct syntax_span_option button_role;
    // First native button that shows a spinner.
    struct syntax_span_option button_spinner;
    // First alert with a severity.
    struct syntax_span_option severity;
    // First picture in an alert.
    struct syntax_span_option alert_icon;
    // First box that moves the window.
    struct syntax_span_option app_region;
    // Native buttons outside a menu that can stack two texts, for host admission.
    struct syntax_span_set button_subtitles;
    // First keyframe with independent horizontal and vertical scale.
    struct syntax_span_option scale_pair;
    // First `transform` list on a box or in a keyframe that no row expresses, and its first
    // function that has no row, for host admission.
    struct syntax_span_slice_option_pair_option transform;
    // First request for the distances of SwiftUI, for host admission.
    struct syntax_span_option system_spacing;
    // First Markdown field with a block handle.
    struct syntax_span_option block_handles;
    // First layout pan that starts only near one side of its box.
    struct syntax_span_option pan_start;
    // First layout pan that a condition turns on and off.
    struct syntax_span_option pan_switch;
    // Explicit iframe sizing declarations, including the default `auto`.
    struct syntax_span_set frame_sizing;
    // First tooltip invoker for host admission.
    struct syntax_span_option interest;
    // First `aria-actions`, for host admission.
    struct syntax_span_option access_actions;
    // First `lang`, for host admission.
    struct syntax_span_option text_language;
    // First `-exact-scroll-clip-margin`, for host admission.
    struct syntax_span_option scroll_clip_margin;
    // First `-exact-max-zoom`, for host admission.
    struct syntax_span_option max_zoom;
    // Authored translation calls that contribute keys to the locale tables.
    struct syntax_span_set_option translations;
    // Authored commands and sends keyed by action and instruction offset.
    struct u32_size_pair_syntax_span_map_option commands;
    // Authored writes keyed by action index (high 32 bits) and instruction offset.
    struct u64_syntax_span_pair_list writes;
};

struct sites_option {
    bool some;
    struct sites value;
};

struct plan_sites_option_pair {
    struct plan first;
    struct sites_option second;
};

struct entry_lowered {
    struct plan_sites_option_pair output;
    struct pruned *pruned;
};

struct pruned {
    struct types_checked checked;
    enum component_tier tier;
    struct lower_options options;
};

enum lowered_plan_kind : uint8_t {
    LOWERED_PLAN_ORDINARY,
    LOWERED_PLAN_COLLECTION,
};
// The output of compiling for a target with the origin collection port.
struct lowered_plan {
    enum lowered_plan_kind kind;
    union {
        // Ordinary v6 plan, for a source with no collection declaration.
        struct plan ordinary;
        // Validated collection plan and its encoded selected envelope.
        struct {
            struct collection_plan first;
            struct u8_list second;
        } collection;
    };
};

// A typed rejection.
struct lower_error {
    // Stable id.
    struct slice id;
    // What went wrong.
    struct slice message;
    // Where.
    struct syntax_span span;
};

struct local_scope {
    const struct types_scope *scope;
    uint16_t *locals;
};

struct value_scope {
    const struct types_scope *first;
    uint16_t *second;
    bool third;
};

// Bounds inline `fn` expansion: its depth, and the calls expanded and expressions emitted for one
// call outside every `fn` body. A body that calls another `fn` several times expands each call,
// so without a bound a chain of such `fn`s grows exponentially in its length.
struct fn_budget {
    // The `fn`s being expanded, from the call in the view to the innermost.
    struct slice_list chain;
    uint32_t expansions;
    uint32_t steps;
    // What each `fn` expanded for that call: its own steps, and its calls.
    struct slice_u32_u32_pair_map spent;
    struct slice_u32_u32_pair_option_map shared;
    struct expr_ref_types_ty_option_map ternary_types;
};

// A declaration, checked: what `PlanBuilder::fetch` writes.
struct fetch {
    struct slice method;
    struct slice url;
    struct slice origin;
    struct slice_list params;
    struct slice_slice_pair_list headers;
    struct slice body;
    struct slice document;
    struct slice pointer;
    struct slice_option refusal;
    // Where `live` is written.
    struct syntax_span_option live;
    // The most milliseconds one request may take.
    struct u32_option timeout;
    struct paging_option paging;
    // The first kept secret a header names (`{secret:s}`), read by the template parser that
    // checked it.
    struct slice_option secret;
};

// The surface a plan is lowered for. Field appearance is the same on every surface; terminal
// admission is checked by the compiler driver.
enum profile : uint8_t {
    // The web and native GUI hosts.
    PROFILE_WEB,
    // The terminal host (LLP 1101).
    PROFILE_TERMINAL,
};

struct group {
    struct types_scope scope;
    struct size_option first;
};

// A variable face's axis ranges in CSS units: weights, and widths in percent.
struct axes {
    struct f32_x2_option wght;
    struct f32_x2_option wdth;
};

// The fields after `time2Digit23Periods` that the app's calls read.
struct used_fields {
    bool narrow;
    uint8_t styles;
    bool ranges;
    bool file_sizes;
    bool durations;
    bool relative_times;
};

// The titles that the separators of a list start at, beyond a host's own rule.
enum title_follow : uint8_t {
    TITLE_FOLLOW_NEVER,
    // The title after artwork. The host places the line after a leading symbol itself.
    TITLE_FOLLOW_ARTWORK,
    // The title after artwork or a symbol.
    TITLE_FOLLOW_LEADING,
};

// Finds the rows a node's `class` gives it (`Lowerer::class_rows`), and filters inherited dials
// before admission and cell checks.
struct grouped_class_rows {
    bool (*rows)(void *context, struct ast_attr_list, struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
    void *rows_context;
    bool inspect;
    struct ast_attr_list_option (*without_inherited)(void *context, struct ast_attr_list);
    void *without_inherited_context;
    struct lower_cx *cx;
    // Which titles the separators of these rows start at.
    enum title_follow follow;
};

// A `header` or `footer` where a row would be: in the rows, or below control flow (`if`, `for`,
// `match`, `let`, `with style`, whichever it is).
struct stray {
    struct slice tag;
    struct syntax_span span;
    struct slice_option flow;
};

enum count_at : uint8_t {
    COUNT_AT_PAGE,
    COUNT_AT_SECTIONS,
    COUNT_AT_ROWS,
};

// What a row's field beside its label is: one line of text, or a date, time or menu (a `select`)
// the platform shows as a compact picker.
enum inputs_field : uint8_t {
    INPUTS_FIELD_TEXT,
    INPUTS_FIELD_PICKER,
};

// What `listStyle` asks for: a style and the words after it.
struct look {
    struct slice style;
    // Less space between the sections, with the space beside a label as it is.
    bool compact;
    // Rows that keep to the readable width of their pane, where the platform has one.
    bool readable;
};

struct inset_sheet {
    struct look look;
    struct f64_syntax_span_pair_option inset;
    // Its host puts each section in a slot of its own, where no margin collapses.
    bool windowed;
};

// How an attribute keeps two arms from being one `text`.
enum how : uint8_t {
    HOW_ALONE,
    HOW_VALUE,
    HOW_COMPUTED,
    HOW_ORDER,
};

enum unfolded_kind : uint8_t {
    UNFOLDED_SHAPE,
    UNFOLDED_DIFFERS,
};
// Why a chain is not one `text`.
struct unfolded {
    enum unfolded_kind kind;
    union {
        struct {
            struct ast_attr first;
            enum how second;
        } differs;
    };
};

struct inputs_field_option {
    bool some;
    enum inputs_field value;
};

// A row's part at `i` of `last + 1`: a leading icon, a trailing accessory, the title and its
// value, a subtitle stack. An `if` is read through, so a checkmark shown by a condition is styled
// as one.
struct part_place {
    size_t i;
    size_t last;
    // Whether a `column` here is the row's text stack (`text_stack`).
    bool stack;
    struct ast_attr_list row_attrs;
    struct grouped_class_rows class;
    // Whether a stack of lines here takes the cell's margins (`stacks`).
    bool lines;
    // The field beside the row's label, if it is such a row.
    struct inputs_field_option field;
    // Whether this part is the button that holds the row's title (D4).
    bool titled;
    // Whether the row ends in a `Count` (`count`).
    bool counted;
    // The row's ink over a colour: its destructive or disabled one.
    struct expr (*tint)(void *context, struct expr);
    void *tint_context;
    // The title's `flex-grow`.
    struct expr (*grow)(void *context);
    void *grow_context;
};

enum count_kind : uint8_t {
    COUNT_KNOWN,
    COUNT_COND,
};
// How many texts come before a part: known, or chosen by one `if`'s condition (then, otherwise).
// Deeper choices count the fewer.
struct count {
    enum count_kind kind;
    union {
        size_t known;
        struct {
            struct expr first;
            size_t second;
            size_t third;
        } cond;
    };
};

// An SVG read as an icon.
struct svg {
    // Its viewBox, as written (`0 -960 960 960`).
    struct slice view_box;
    // Its paths' `d`, joined by `;`.
    struct slice path;
    // Its paths are filled even-odd (every one: `read` refuses a mix), else nonzero.
    bool even_odd;
    // Why it is no one-colour shape, when it is not.
    struct slice_option not_template;
    // What to change in the file so that it is one, beside `not_template`.
    struct slice fix;
};

// An icon as the build resolved it.
struct icons_resolved {
    struct slice name;
    struct slice sf;
    struct slice view_box;
    // Empty for a non-template SVG, drawn from a file or an Apple raster asset. An even-odd
    // icon's starts `evenodd:` (stage 14 C2), in the plan's row and the source form alike; a
    // nonzero one's is the `d`s alone, as before. Every reader strips it through
    // `exact_kernel_style::Icon`.
    struct slice path;
    struct slice svg;
};

// Where an icon's SVG is read: under `root`'s `assets/`, and, for a package's, the package by
// name.
struct home {
    // The directory whose `assets/` it is under; none when the source was compiled apart from
    // any file.
    struct slice_option root;
    // The package whose file writes it; none for the app's.
    struct slice_option package;
};

// A target the app ships, and each thing in the app that makes it shipped, so a refusal can say
// what to remove.
struct icons_target {
    struct slice name;
    // "the `linux/` crate", "app.json `deploy.store.linux`".
    struct slice_list from;
};

enum unread_kind : uint8_t {
    UNREAD_MISSING,
    UNREAD_LEAVES,
    UNREAD_FAILED,
};
// Why a package's file was not read.
struct unread {
    enum unread_kind kind;
    union {
        // Nothing is at the path (no file, no link): missing, said so.
        struct slice missing;
        // It is the package's, and couldn't be read.
        struct slice failed;
    };
};

enum fold_string_kind : uint8_t {
    FOLD_STRING_BORROWED,
    FOLD_STRING_BUILT,
    FOLD_STRING_LITERAL_TEMPLATE,
};
struct fold_string {
    enum fold_string_kind kind;
    union {
        struct slice borrowed;
        struct slice built;
        struct {
            struct template_part_list first;
            size_t second;
        } literal_template;
    };
};

enum keyframes_constant_kind : uint8_t {
    KEYFRAMES_CONSTANT_STR,
    KEYFRAMES_CONSTANT_NUMBER,
    KEYFRAMES_CONSTANT_BOOL,
};
// A value a keyframe knows when the app compiles.
struct keyframes_constant {
    enum keyframes_constant_kind kind;
    union {
        struct fold_string str;
        double number;
        bool bool_;
    };
};

enum keyframes_limit : uint8_t {
    KEYFRAMES_LIMIT_VISITS,
    KEYFRAMES_LIMIT_DEPTH,
    KEYFRAMES_LIMIT_BYTES,
};

struct keyframes_limit_option {
    bool some;
    enum keyframes_limit value;
};

struct keyframes_budget {
    size_t steps;
    struct keyframes_limit_option exhausted;
};

// What `bind` needs to find such calls in the expanded page.
struct labelled_by_calls {
    struct slice_set kept;
    const struct expanded *full;
    struct slice_set apart;
    // Whether a control has a reference to an ID that is not beside it.
    bool missing;
    // How many calls that the type pass left unexpanded were read.
    uint32_t unexpanded;
};

struct labelled_by_found {
    // The text of each element with an ID, or `None` if it has no single one, and its place.
    struct slice_expr_slice_u32_bool_triple_list_pair_option_map titles;
    // The attributes of each element with a reference, whether that is one to a name, whether
    // a `label` is around the element, and its place.
    struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list controls;
};

// Index own attributes before expansion substitutes component names.
struct authored {
    const struct ast_file *file;
    struct syntax_span_authored_attribute_map_option attrs;
};

struct authored_option {
    bool some;
    struct authored value;
};

struct theme_entry_list {
    struct theme_entry *at;
    uint32_t count, room;
};

struct slice_scoped_property_map_list {
    struct slice_scoped_property_map *at;
    uint32_t count, room;
};

struct properties {
    struct slice_slice_syntax_span_pair_map declarations;
    struct slice_set references;
    struct slice_set design;
    struct slice_set used;
    struct slice_scoped_property_map_list stack;
    struct u32_list settled;
};

// The SVG fold borrows declarations and the same shared bodies the runtime compiles.
struct svg_fold {
    char unused;
};

struct sharing {
    struct u32_set mutation_arms;
    struct thunk_list thunks;
    struct u32_syntax_span_pair_size_list_map by_inst_span;
    struct syntax_span_set thunk_spans;
    struct u32_types_ty_size_triple_option_list rows;
    struct size_set active;
    struct size_list body_depths;
    struct properties properties;
    struct types_scope root_scope;
    struct u32_option arm;
    uint32_t instance;
    struct instance_list instances;
    struct u32_u32_map regions;
    struct u32_option_list parents;
    struct u32_set svg_arm_owners;
    struct svg_fold svg_fold;
};

struct visible_keys_reader_list {
    struct visible_keys_reader *at;
    uint32_t count, room;
};

struct slice_atoms_declared_map {
    struct slice_atoms_declared_map_entry *at;
    uint32_t count, room;
};

struct slice_declared_font_map {
    struct slice_declared_font_map_entry *at;
    uint32_t count, room;
};

struct control_part_list {
    struct control_part *at;
    uint32_t count, room;
};

struct u32_invocation_map {
    struct u32_invocation_map_entry *at;
    uint32_t count, room;
};

struct list_actions {
    struct u32_expr_pair_option row;
    struct u32_invocation_map actions;
};

// The parents of a node: one, or for a component's `children` one at each place that draws them.
// Bit `2 * bounded column + stacks` is set for each kind of parent.
struct parents {
    uint8_t value;
};

// A popover and its immediate sections can each supply native menu rows (LLP 1021 D3).
enum menu_rows_parent : uint8_t {
    // `role="menu"`, or a popover whose role is not known here.
    MENU_ROWS_PARENT_MENU,
    // Any other popover.
    MENU_ROWS_PARENT_POPOVER,
    MENU_ROWS_PARENT_SECTION,
    MENU_ROWS_PARENT_ALERT,
};

struct menu_rows_parent_option {
    bool some;
    enum menu_rows_parent value;
};

enum nav_place_kind : uint8_t {
    NAV_PLACE_OUTSIDE,
    NAV_PLACE_ROOT_CHILD,
    NAV_PLACE_TABBED_ROOT_CHILD,
    NAV_PLACE_PANEL_CHILD,
    NAV_PLACE_IN_ROOT,
    NAV_PLACE_IN_ROUTE,
};
// Where an element sits relative to a navigation root (LLP 1038 D6, LLP 1075.003 §3.7). Every
// host finds a root's routes among its own children and among its linked tabpanels' children, and
// nowhere else: a route behind a wrapper was ignored, with only a runtime log naming its key, so
// the compiler refuses it.
struct nav_place {
    enum nav_place_kind kind;
    union {
        // A root's child: the tags from the root down and any possible tab links.
        struct {
            struct slice_list first;
            struct expr_list second;
        } root_child;
        // A child of a root that holds tabs, whose routes are its tabpanels' children
        // only (LLP 1075.003 §3.7).
        struct {
            struct slice_list first;
            struct expr_list second;
        } tabbed_root_child;
        // A linked tabpanel's child, with the root's tab links.
        struct {
            struct slice_list first;
            struct expr_list second;
        } panel_child;
        // Deeper inside a root, behind a wrapper, outside any route.
        struct {
            struct slice_list first;
            struct expr_list second;
        } in_root;
        // Inside a route, with its literal primary scroller when known.
        struct {
            struct slice_option scroll;
            bool bar_child;
            bool cover_sides;
        } in_route;
    };
};

// Metadata from a declarative `routes` block used to synthesize `NavigationKey`,
// `NavigationBack`, and `NavigationScroll` when not authored explicitly (LLP 1212 D2/D3).
struct declared_routes_meta {
    struct slice slot;
    struct slice back;
    struct slice_expr_pair_list scrolls;
};

struct declared_routes_meta_option {
    bool some;
    struct declared_routes_meta value;
};

struct naming_list {
    struct naming *at;
    uint32_t count, room;
};

struct anchors {
    struct slice_set names;
    struct slice_syntax_span_pair_list references;
};

struct hint_ids {
    struct slice_bool_map declared;
    // The names to qualify in an attribute, and whether the arm is part of the name.
    struct syntax_span_slice_bool_map_map local;
};

struct lower_lowerer {
    const struct ast_file *file;
    struct authored_option authored_choices;
    struct plan_builder b;
    struct style_style_theme_entry_list_list_option window_margin_themes;
    struct syntax_span_syntax_span_slice_pair_map margin_values;
    struct slice_slice_pair_field_default_map_option field_defaults;
    struct theme_entry_list theme;
    struct slice_measure_kind_pair_list inherited_dials;
    // Boxed, since unoptimised code copies a lowerer on the stack.
    struct sites *sites;
    struct origin_state *origin;
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map *text_styles;
    const struct types *types;
    struct sharing sharing;
    const struct ast_component *root;
    // Check keyed targets before repeated views become component calls.
    struct ast_node_list reveal_view;
    struct visible_keys_reader_list visible_readers;
    struct slice_set canvas_targets;
    struct slice_u32_map ty_ids;
    struct u32_list slots;
    struct u32_list derives;
    // Lazily materialized root constant derives `@data_<name>` (`LLP 1234` D4).
    struct slice_u32_map static_data_derives;
    // True only while lowering early root `state` initializers (`owner == None && !late`),
    // where `data` bindings emit inline bytecode instead of `LoadDerive` (`LLP 1234` D4).
    bool in_early_root_slot_init;
    struct u32_list resources;
    struct u32_list mutations;
    // Each mutation's `option<T>` slot, by mutation index.
    struct u32_list mutation_slots;
    // The root's states (`Ok`) and mutations (`Err`) by name (`root_names`).
    struct slice_size_size_result_map slot_names;
    struct slice_size_map action_names;
    struct slice_size_map mutation_names;
    struct slice_types_ty_list_map source_params;
    // Each declared source whose request names a kept secret, with the first it names: a
    // resource of one cannot say `keep` (LLP 1162.000 D2).
    struct slice_slice_map source_secrets;
    struct u32_list actions;
    // The file's `style` declarations, by name (LLP 1017 P6).
    struct slice_ast_attr_list_map styles;
    struct slice_ast_attr_list_map omitted_styles;
    // Literal decoration rows and the aliases visible to each source file.
    struct slice_json_map decorations;
    struct u32_slice_slice_pair_list_map decoration_scopes;
    // The `atom` declarations by name, and the aliases each source file sees (LLP 1045.000
    // D3).
    struct slice_atoms_declared_map atoms;
    struct u32_slice_slice_pair_list_map atom_scopes;
    // The `keyframes` declarations, by name, with what each animates (LLP 1055 D5).
    struct slice_property_property_list_map keyframes;
    // The `keyframes` that set `transform`, which is no `exact_motion::Property`.
    struct slice_set transform_keyframes;
    // The file's `fn` declarations, by name, expanded inline at each call (LLP 1017 P5), each
    // with its body's repeated calls bound once.
    struct slice_fn_decl_ref_expr_ref_pair_map fns;
    // The arm each region arm lowered to, by the inliner's tag and arm index, with the scope
    // in force inside it: what a lifted child state owned by that arm is initialized in (LLP
    // 1017 P4c).
    struct u32_u8_pair_u32_types_scope_pair_map arm_scopes;
    // The arms that own a lifted state, resource or mutation (`grouped::declaration_arms`).
    struct u32_u8_pair_set declaration_arms;
    // Rows `var_tokens::carry` rewrote by this design's token names.
    struct ast_attr_list carried_rows;
    // Every generic and declared family name to its stack id.
    struct slice_u32_map font_stacks;
    // Declared families, for the literal weight/style synthesis diagnostic.
    struct slice_declared_font_map declared_fonts;
    // Each font file whose faces' weights `declare_fonts` read from it, as it was then (the
    // design server's write check, `theme::rows`).
    struct slice_slice_u64_i64_option_tuple_list font_files;
    // Inline `fn` expansion depth and work budget (the type pass refuses a cycle).
    struct fn_budget fn_budget;
    // Tags' fixed row values already built (`Lowerer::fixed`).
    struct bool_slice_pair_plan_code_map fixed;
    // Refusals so far: an element or attribute that fails is recorded and its siblings are
    // lowered anyway.
    struct lower_error_list errors;
    // The locale slot, once a `t` call made it (LLP 1060 D4).
    struct u32_option locale;
    // A command-only catalog gets its slot after lowering the action bodies.
    bool sets_locale;
    // The format locale's slot, once the first localized formatter's call decided it:
    // `Some(None)` when no table formats otherwise than `en` (LLP 1054.000.003 D6).
    struct u32_option_option format;
    struct used_fields format_fields;
    // Only keys read by runtime `t` calls enter the locale tables.
    struct slice_set texts_used;
    // The surface the plan is for: a terminal entry's block link is not tinted.
    enum profile profile;
    // Each native button named as a part with the `control` group (LLP 1139 D6), by its
    // node's span: one lowering draws as a bare box is refused where it is lowered, in its
    // instance's context.
    struct control_part_list control_parts;
    // Each library `button` with a control's role, refused where it is drawn as a bare box
    // (LLP 1139 D6).
    struct lower_error_list library_buttons;
    // Each node named as a part, by its span, with the part's name: the source map's (LLP
    // 1139 D5).
    struct syntax_span_slice_pair_list part_names;
    // Each element of an exported library component's own view, by its span, with the
    // component's identity: the source map's (LLP 1139 D5).
    struct syntax_span_slice_pair_list library_nodes;
    // How many `svg` elements enclose the node being lowered: `text` inside one is SVG text,
    // outside a box (LLP 1055.000 D11).
    uint32_t svg_depth;
    // The node's parent is a `div` (`view`, `column`, `row`) in a `dl`: one of its groups.
    bool in_dl_group;
    // A `header` encloses the node being lowered.
    bool in_header;
    // A row that iOS shows as its bottom toolbar does.
    bool in_bottom_toolbar;
    // The element whose attributes are lowered has element children, which inherit its text
    // rows (stage 6 C: no type token that varies there).
    bool element_children;
    // How many element levels below the node being lowered a list's rows are: 1 says it is
    // one (LLP 1121 D8, `ElementStep::rows`).
    uint8_t row_depth;
    struct list_actions list_actions;
    // The state that each bound list selects into, and the slot of its range anchor.
    struct size_u32_pair_list list_anchors;
    // Whether the enclosing element contains its exclusions (LLP 1043.000).
    bool parent_positioned;
    // The element whose children are being lowered, through any region arms between (an arm's
    // root has no plan parent): the node a site is placed under, as a page's tree has it
    // (`NodeSite::parent`, stage 15 D3).
    struct u32_option site_parent;
    // Enclosing compiled-once `slot` host instances (`Sites::instances` indices, outermost
    // first) while lowering a `component_use_frames.slot_arm` fill.
    struct u32_list site_slot_hosts;
    struct parents parents;
    struct bool_option parent_horizontal_flex;
    // Where a native button may not be, from the nearest ancestor that says.
    struct slice_option button_context;
    // The other titles of the native button around the caption being lowered.
    struct ast_attr_bool_pair_option sizing_titles;
    // Which menu container, if any, supplies the element being lowered as a row.
    struct menu_rows_parent_option menu_parent;
    // Where the element being lowered sits relative to a navigation root.
    struct nav_place nav_place;
    // Declarative `routes` metadata for implicit navigation IR synthesis (LLP 1212 D2/D3).
    struct declared_routes_meta_option declared_routes;
    // The elements around this one whose states restyle a named child.
    struct naming_list naming;
    // The slot contents being lowered, each with the node and the arm that its component is
    // in.
    struct u32_u32_option_u32_option_pair_pair_list fills;
    // Active stack loop entry variable when lowering direct children of `for e in
    // stack(nav)`.
    struct slice_option route_entry_var;
    // Active route arm name when lowering `if e.name == "<route>"` inside a route stack loop.
    struct slice_option route_arm_name;
    struct anchors anchors;
    struct hint_ids hint_ids;
    struct syntax_span_u32_pair_set host_transforms;
    struct ast_attr_list_list inherited_styles;
    struct compiled components;
    struct lower_cx cx;
};

// What an element's children see of the elements around them.
struct inside {
    uint32_t svg_depth;
    bool positioned;
    struct slice_option button_context;
    struct ast_attr_bool_pair_option sizing_titles;
    struct menu_rows_parent_option menu_parent;
    struct parents parents;
    struct nav_place nav_place;
    struct bool_option horizontal_flex;
    uint8_t row_depth;
    struct u32_option site_parent;
    bool in_dl_group;
    bool in_header;
    bool in_bottom_toolbar;
    struct slice_option route_entry_var;
};

struct declared_font {
    uint32_t stack;
    // Each face's heaviest weight (a variable face's range reaches it) and whether it is
    // italic.
    struct u16_bool_pair_list faces;
};

struct font_use {
    struct declared_font font;
    // `None` when `font-style` computes and the compiler cannot inspect it.
    struct bool_option italic;
};

struct font_use_unit {
    // `None` when `font-style` computes and the compiler cannot inspect it.
    struct bool_option italic;
};

// The names expansion replaces in a child's view: its props and injects, by what its use and the
// `provide` above it pass, and its derives, by their bodies. It replaces none of the root's: the
// plan reads those at run time.
struct substituted {
    struct slice_list values;
    struct slice_expr_ref_pair_list derives;
    // Names that a `for` row or a `case some` binds here, which hide a prop, inject or derive
    // of the same name.
    struct slice_list hidden;
    // The names a `use` brings from a package: one may be a module's event, heard as an
    // attribute on the root (LLP 1133.004 D6), which only the package's declaration, read
    // when sources resolve, can say.
    struct slice_list imported;
};

struct invocation {
    uint32_t target;
    uint32_t ty;
    struct u32_option mutation;
};

enum match_subject_kind : uint8_t {
    MATCH_SUBJECT_RESOURCE,
    MATCH_SUBJECT_MUTATION,
    MATCH_SUBJECT_TAGGED_ENUM,
    MATCH_SUBJECT_STRING_ENUM,
};
// Resolved subject representation for lowering `Node::MatchArms` / `Stmt::MatchArms` /
// `Expr::EnumMatch`.
struct match_subject {
    enum match_subject_kind kind;
    union {
        // Unshadowed root/lifted resource (`is_mutation = false`).
        struct {
            size_t index;
            struct types_ty ok_ty;
            struct expr_option gate;
        } resource;
        // Unshadowed root/lifted mutation (`is_mutation = true`).
        struct {
            size_t index;
            struct types_ty ok_ty;
        } mutation;
        // Declared payload-bearing tagged enum.
        struct {
            struct slice name;
        } tagged_enum;
    };
};

enum arm_binding_source_kind : uint8_t {
    ARM_BINDING_SOURCE_SUBJECT,
    ARM_BINDING_SOURCE_MUTATION_OK,
    ARM_BINDING_SOURCE_RESOURCE_FAILURE,
    ARM_BINDING_SOURCE_MUTATION_FAILURE,
    ARM_BINDING_SOURCE_ENUM_FIELD,
};
// Descriptor of one payload value bound by a `MatchPattern::Variant` arm.
struct arm_binding_source {
    enum arm_binding_source_kind kind;
    union {
        // Guarded unwrap of a mutation slot (`Ok(v)` on mutation).
        size_t mutation_ok;
        // Guarded unwrap of `failure(resource)` (`Failed(err)` on resource).
        size_t resource_failure;
        // Guarded unwrap of `failure(mutation)` (`Failed(err)` on mutation).
        size_t mutation_failure;
        // Field index on the flattened tagged-enum record.
        uint16_t enum_field;
    };
};

enum media_literal_kind : uint8_t {
    MEDIA_LITERAL_WORDS,
    MEDIA_LITERAL_CONTROLS,
    MEDIA_LITERAL_OFFSET,
    MEDIA_LITERAL_FRACTION,
    MEDIA_LITERAL_RATE,
    MEDIA_LITERAL_NONNEGATIVE,
};
struct media_literal {
    enum media_literal_kind kind;
    union {
        struct slice_list words;
    };
};

// One `source`: its file, its format, and whether the frame holds its own mask.
struct media_file {
    const struct ast_node *node;
    const struct expr *address;
    // The `type`, or without one the ending of the file.
    struct slice format;
    struct syntax_span_option stacked;
};

// What a popover is, as far as its source says.
enum menu_rows_kind : uint8_t {
    // A literal `role="menu"`, or a confirmation (`alertdialog`, a `dialog`): the platform's
    // own.
    MENU_ROWS_KIND_MENU,
    // No role, or a literal one of another kind: the rule's.
    MENU_ROWS_KIND_OTHER,
    // A role the source doesn't settle: no note.
    MENU_ROWS_KIND_UNKNOWN,
};

// A confirmation's direct rows, as its host reads them: `for`, `if` and `match` are not elements,
// so the rows they produce are its rows. `repeats` is whether a row is inside a `for`; `arms` is
// the `if` and `match` arms it is on, outermost first, each as the choice node's address and the
// arm's index. Addresses, not spans: a component used on two arms is inlined as two nodes with
// one span.
struct lower_menus_row {
    struct slice tag;
    struct expr_list positional;
    struct ast_attr_list attrs;
    struct syntax_span span;
    bool repeats;
    struct size_size_pair_list arms;
};

// A literal that names a motion token: a row's, which the loader wrote the token into, or a
// component's argument, which an expansion carries into one. What `uses` reports
// (`forma_uses::motion_sites`).
struct motion_site {
    // The literal.
    struct syntax_span span;
    // The attribute: the row's name, or the argument's.
    struct slice attr;
    // The component an argument is given to; `None` for a row.
    struct slice_option component;
    // The tokens it names, each once.
    struct slice_list tokens;
};

// One package view's declaration, as the bake reads it.
struct declared_view {
    // The interface whose implementation serves the view.
    struct slice extension;
    // The full id of that interface.
    struct slice package;
    // Each declared prop's type as the interface writes it (`option<MapMarker[]>`).
    struct slice_slice_map props;
    // Props that each placement must supply.
    struct slice_list required;
    // Typed literal defaults for omitted props.
    struct json defaults;
    // Declared events and their argument types.
    struct slice_slice_list_map *events;
};

struct element_step {
    uint32_t id;
    struct group *group;
    struct ast_node_list children;
    struct slice tag;
    bool enters;
    bool positioned;
    struct slice_option button_context;
    struct menu_rows_parent_option menu_parent;
    struct parents parents;
    struct bool_option horizontal_flex;
    struct nav_place nav_place;
    // How many element levels below this one a list's rows are (LLP 1121 D8's
    // `lower-state-target`): 1 a cell list's, 3 a grouped list's (its sections' group's); 0
    // none.
    uint8_t rows;
};

struct origin_state {
    struct collection_decl decl;
    struct paging_option paging;
    struct syntax_span_collection_write_map writes;
    struct syntax_span_set reads;
    struct syntax_span_u32_u32_pair_map outcomes;
    struct u32_u32_u32_triple_option statuses;
    struct u32_u32_u32_option_triple_option types;
    // Per field of the row shape, the entity an `Id` field names, else empty.
    struct slice_list entities;
    struct u32_option region;
    struct f64_option pitch;
    struct u32_list_u32_map drafts;
    struct write_site_list sites;
    uint32_t action;
};

struct origin_origin {
    struct origin_state state;
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error);
    void *finalize_account_context;
};

// Every way a box's overflow rows can compute: one case per combination of the literal arms of a
// choice (`?:`, `match`, `let`), an arm's two axes kept together.
struct overflow_overflow {
    struct slice_option_slice_option_pair_list value;
};

// One param as a token: its token name, full name, kind, default (its `param.` names rewritten)
// and where it is written.
struct param_token {
    // `param.f3f9a01c2.PostButton.radius`.
    struct slice token;
    // `post.contract#PostButton.radius`.
    struct slice full;
    // The component's identity.
    struct slice identity;
    // The param as declared, its default rewritten.
    struct component_param param;
    // The package whose file declares it; none for the app's.
    struct slice_option package;
    // That package's directory, whose `assets/` a literal `icon(svg …)` default reads (LLP
    // 1121 stage 13); none for the app's.
    struct slice_option root;
};

// `shown`'s index of the params' token names, built once for many messages, such as component
// lists or reply diagnostics. Rebuilding it per message multiplies param count by message count.
struct params_shown {
    struct slice_slice_map names;
    // Each token name's length, longest first.
    struct size_list lengths;
};

// A folding's tokens by name, each the first, for `folded_in`: made once per folding (the
// checker's work in param counts: a scan of the tokens per param was params x tokens).
struct params_folded {
    struct slice_forma_check_checked_ref_map tokens;
    struct slice_set icons;
};

struct slice_param_token_ref_map {
    struct slice_param_token_ref_map_entry *at;
    uint32_t count, room;
};

// `resolve` for many names over one app's params: the folds, the names' index and the tokens by
// name made once (the checker's work in param counts: a fold of every param per name was params x
// names).
struct params_resolver {
    struct forma_params_params folds;
    struct params_index index;
    struct slice_param_token_ref_map by_token;
};

// What a part of an image's source is.
enum rewrite_part : uint8_t {
    // A symbol's (`symbol:…`), a row's value.
    REWRITE_PART_SYMBOL,
    // A URL or an asset's path: no row, left as written.
    REWRITE_PART_URL,
    // A condition, a `match` subject or a `let`'s value: a computation.
    REWRITE_PART_DATA,
};

// Where a text is: its hole sides, the quote it starts in, its literal's span, and whether it
// supplies a row's value (else it is data a computation reads).
struct rewrite_at {
    struct bool_bool_pair glued;
    struct scalar_option quote;
    struct syntax_span span;
    bool value;
    // Inside a template's hole inside quotes: part of a quoted name.
    bool quoted;
};

// A style one component alone applies in its own file, which names that component's params (LLP
// 1139 D3), as `owned` finds it before the rewrite.
struct owned {
    struct syntax_span style;
    struct slice name;
    struct syntax_span owner;
    struct slice owner_name;
};

enum plurals_test_kind : uint8_t {
    PLURALS_TEST_NUMBER,
    PLURALS_TEST_TEXT,
    PLURALS_TEST_CATEGORY,
    PLURALS_TEST_OTHER,
};
struct plurals_test {
    enum plurals_test_kind kind;
    union {
        int64_t number;
        struct slice text;
        struct slice category;
        // `other`, although the message has no arm for these categories of the language.
        struct slice_list other;
    };
};

struct plurals_test_slice_pair_list {
    struct plurals_test_slice_pair *at;
    uint32_t count, room;
};

// The texts of one catalog entry, and the tests that lead to each. The entry's own key has the
// text for a value that no test takes.
struct arms {
    struct plurals_test_slice_pair_list tests;
    struct slice_slice_pair_list texts;
};

// The value that a message chooses by: a local with the value, one with its absolute value for a
// plural, and whether it is a string already.
struct plurals_selector {
    uint16_t value;
    struct u16_option size;
    bool text;
};

struct plurals_test_slice_pair_list_slice_list_pair_list {
    struct plurals_test_slice_pair_list_slice_list_pair *at;
    uint32_t count, room;
};

// How the tables choose a text for one key, with the tables that choose alike.
struct plurals_choice {
    struct slice selector;
    bool plural;
    struct plurals_test_slice_pair_list_slice_list_pair_list groups;
};

// The allow list over what a kept request reads: anything not on it is refused by name.
struct launch_walk {
    const struct ast_component *root;
    const struct types_scope *scope;
    struct u32_option router;
    struct u32_list slots;
    struct slice_fn_decl_ref_expr_ref_pair_map fns;
    const struct types_shapes *shapes;
    struct bool_list seen;
    // Names an arrow, a `let` or a `match` arm binds, innermost last.
    struct slice_list bound;
    size_t fn_depth;
    // Whether an `exactAccount()` resource may be read (in the `when` gate of an
    // account-partitioned `keep` resource, `LLP 1172.009` step 3).
    bool allow_account_resource;
};

struct selection_input {
    struct slice_option name;
    struct expr condition;
    struct syntax_span_syntax_span_pair_option class;
};

struct selection_input_list {
    struct selection_input *at;
    uint32_t count, room;
};

struct selection_choice {
    struct syntax_span_list candidates;
    struct expr value;
    struct selection_input_list inputs;
};

struct selection_pending {
    uint64_t key;
    struct selection_choice choice;
    struct types_scope scope;
    uint16_t locals;
    // The compiled declaration it was lowered in, `None` for the root.
    struct u32_option def;
};

// Bytecode and source choices belonging only to a development build.
struct selection {
    // Node and style row packed into one identity.
    uint64_t key;
    // Every declaration, including equal-valued competitors.
    struct syntax_span_list candidates;
    // Evaluated in the mounted node's committed lexical frames.
    struct plan_code winner;
    // Per-candidate admission, checked against a claimed winner at read time.
    struct plan_code_list guards;
    // State name (none for a class condition), condition range and code.
    struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list inputs;
};

// An authored attribute and its two numeric source ranges.
struct attribute_arms {
    // Node and style row packed into one identity.
    uint64_t key;
    // The name on the node.
    struct slice attribute;
    // Selects leaf zero or one in the node's committed frame. Its offset is relative to the
    // arm code suffix.
    struct plan_code winner;
    // First and last source tokens of each number, including its sign.
    struct syntax_span_x2_x2 leaves;
    // Inclusive start and exclusive end of the condition.
    struct syntax_span_x2 condition;
};

struct number_arm {
    double value;
    bool negated;
    struct syntax_span_x2 range;
};

struct fnv_build_hasher {
    char unused;
};

struct fnv_hasher {
    uint64_t value;
};

enum sharing_placed_kind : uint8_t {
    SHARING_PLACED_AT,
    SHARING_PLACED_DONE,
    SHARING_PLACED_STOP,
};
struct sharing_placed {
    enum sharing_placed_kind kind;
    union {
        // The node lowers here, at this order.
        uint32_t at;
    };
};

enum capture_sites_kind : uint8_t {
    CAPTURE_SITES_NONE,
    CAPTURE_SITES_MAPPED,
    CAPTURE_SITES_WITH_OMISSIONS,
    CAPTURE_SITES_ADMISSION,
    CAPTURE_SITES_VERIFICATION,
    CAPTURE_SITES_SELECTION,
    CAPTURE_SITES_PUBLICATION,
};
// Source information requested by the publication.
struct capture_sites {
    enum capture_sites_kind kind;
    union {
        // Keep mapped sites and checked argument types for standalone web drawers.
        struct {
            // Include omitted style rows for development provenance.
            bool omissions;
        } publication;
    };
};

// Reads of one event field.
struct event_field {
    // First source location for the host diagnostic.
    struct syntax_span first;
    // Handlers that read the field, including through a component action.
    struct u32_set actions;
    // Actions that need the field only if one of these callback slots reads it.
    struct u32_u32_set_map forwarded;
};

// A path in `files=` that the source gives in full or, before its first `${…}`, in part.
struct drag_path {
    // The path, or its literal start.
    struct slice text;
    // Whether `text` is the full path.
    bool whole;
    // Where it is written.
    struct syntax_span span;
};

enum sites_presentation_kind : uint8_t {
    SITES_PRESENTATION_GROUPED,
    SITES_PRESENTATION_HEADER,
    SITES_PRESENTATION_LIST,
};
// Layout facts kept only in the development map. The live route selects its bar.
struct sites_presentation {
    enum sites_presentation_kind kind;
    union {
        // Two direct labels or the first departure from that layout.
        struct {
            struct slice_syntax_span_slice_pair_result first;
            struct slice second;
        } grouped;
        // A `listStyle` with a word after the style.
        struct slice list;
    };
};

struct generated_style_id_sites_origin_pair_list {
    struct generated_style_id_sites_origin_pair *at;
    uint32_t count, room;
};

struct slice_generated_style_id_sites_origin_pair_list_pair_list {
    struct slice_generated_style_id_sites_origin_pair_list_pair *at;
    uint32_t count, room;
};

// Development-only button admission and migration facts (LLP 1104 D2, D9).
struct button_site {
    // Whether lowering chose the platform's control.
    bool native;
    // The first reason a default button became bare; explicit `none` has none.
    struct slice_option bare_reason;
    // A default native button with authored rows beyond layout needs `none` to preserve its
    // previous appearance during D9's source migration.
    bool migrate;
};

struct button_site_option {
    bool some;
    struct button_site value;
};

struct sites_presentation_option {
    bool some;
    struct sites_presentation value;
};

// One plan node's declaration.
struct node_site {
    // The element in its component's view.
    struct syntax_span span;
    // The last authored token of the whole declaration.
    struct syntax_span end;
    // The instantiation it was expanded in (`Sites::instances`).
    uint32_t instance;
    // The shared definition a node belongs to, when it was compiled once.
    struct u32_option component_def;
    // The plan node it is placed under (its parent in the plan's tree), none for a root: the
    // walk a page makes up from a selection, a slot's host on it (stage 15 D3).
    struct u32_option parent;
    // Enclosing compiled-once `slot` host instances (`Sites::instances` indices, outermost
    // first) when this node was lowered inside a `component_use_frames.slot_arm` (`LLP
    // 1243.002` D4).
    struct u32_list slot_hosts;
    // Every style row the node binds, with where the binding came from — the winner when two
    // bindings named one row.
    struct generated_style_id_sites_origin_pair_list rows;
    // Compatible author bindings removed before plan construction.
    struct generated_style_id_syntax_span_slice_triple_list omitted;
    // Each host-known state's look rows (`hover`, `focus-visible`), each an `Origin::State`
    // at its part's row (LLP 1122).
    struct slice_generated_style_id_sites_origin_pair_list_pair_list looks;
    // The button's compile-time appearance decision, absent on other tags.
    struct button_site_option button;
    // Grouped row or header to explain at inspection time.
    struct sites_presentation_option presentation;
    // The part its element is named as (LLP 1139 D2, D5): what the selection report's
    // `library` joins, since `part=` reaches no host.
    struct slice_option part;
    // The declaring identity of the exported library component whose own view the element is
    // of (LLP 1139 D0, D5); a slot fill's nodes are their caller's.
    struct slice_option library;
};

// A named declaration's site.
struct sites_declared {
    // The plan's name for it.
    struct slice name;
    // Where it is declared.
    struct syntax_span span;
    // The instantiation whose component declared it.
    uint32_t instance;
    // Device facts hoisted once for a component, independent of its uses.
    struct slice_option component;
};

// The attribute an author wrote that a row came from (LLP 1122 D6): its span, and its name as
// written (a shorthand's for an expansion).
struct sites_written {
    // The attribute's span.
    struct syntax_span span;
    // Its name as written.
    struct slice name;
};

struct sites_written_option {
    bool some;
    struct sites_written value;
};

struct sites_origin_list {
    struct sites_origin *at;
    uint32_t count, room;
};

enum sites_origin_kind : uint8_t {
    SITES_ORIGIN_OWN,
    SITES_ORIGIN_CLASS,
    SITES_ORIGIN_TAG,
    SITES_ORIGIN_STATE,
    SITES_ORIGIN_FOLDED,
};
// Where a bound row came from.
struct sites_origin {
    enum sites_origin_kind kind;
    union {
        // The node's own attribute; none where the compiler derived the row.
        struct sites_written_option own;
        // A `class=Name` style's row, and the style's attribute.
        struct {
            struct slice first;
            struct sites_written_option second;
        } class;
        // A state part's row: `:active`'s lowered onto the node as its press paint (LLP
        // 1121 D8), or a `:hover` or `:focus-visible` look's row; the node's or its
        // class's, and where it is written.
        struct {
            // The node's or its class's.
            struct sites_origin *of;
            // The state, as written after its colon.
            struct slice state;
            // The state part's row.
            struct syntax_span span;
        } state;
        // A row a `:disabled` or `:checked` part folds into one value over its base (LLP
        // 1122): the base's attribute where an author wrote it, none for one the node
        // takes unwritten, and each part folded over it (each an `Origin::State`).
        struct {
            // The base's origin and attribute; none where no author wrote it.
            struct sites_origin *base;
            // Each part folded over it.
            struct sites_origin_list parts;
        } folded;
    };
};

// What the header says.
struct wav {
    uint32_t frames;
    uint32_t rate;
    uint8_t channels;
};

// The rows of each state, their origins for the map, and the rows left out of an inheriting node.
struct state_looks {
    struct u8_bindings_row_list_pair_list rows;
    struct slice_generated_style_id_sites_origin_pair_list_pair_list sites;
    struct generated_style_id_syntax_span_slice_triple_list omissions;
};

// Nodes whose platform state handling restricts authored parts.
enum state_target : uint8_t {
    STATE_TARGET_NATIVE_FOCUS_OUTLINE,
    STATE_TARGET_NATIVE_CONTROL,
    STATE_TARGET_NATIVE_BUTTON,
    STATE_TARGET_LIST_ROW,
};

struct states_fold_list {
    struct states_fold *at;
    uint32_t count, room;
};

// A node's attributes with its state parts folded.
struct states_folded {
    // The base rows, then each runner-known state's folded longhand.
    struct ast_attr_list attrs;
    // Each host-known state's rows by longhand, the class's then the node's, in the order
    // written: `(state, rows)`.
    struct slice_ast_attr_list_pair_list looks;
    // The author's own disabled look: a `:disabled` part, or what the heuristic reads in the
    // base (never a fold's own rows).
    bool disabled_look;
    // How many of `attrs` are the sheet's and class's base rows.
    size_t class_len;
    // How many of `attrs` are base rows; each after is a fold's, and `by_class` says whether
    // its class wrote it.
    size_t base_len;
    // Where `:active`'s press paint rows start in `attrs` (the last).
    size_t pressed;
    // The node's own press rows written before one of its own rows, each at its written place
    // among the base rows (an index in `attrs`, below `base_len`).
    struct size_list early;
    struct bool_list by_class;
    // Each fold's sources, parallel to `by_class`, for the map.
    struct states_fold_list folds;
};

struct selection_choice_option {
    bool some;
    struct selection_choice value;
};

// Where a folded row's value comes from (LLP 1122): the base's attribute that wrote B, where an
// author wrote it (its span and name as written; none for what the node takes unwritten, `none`,
// a metric the compiler writes), and each `:disabled` or `:checked` part folded over it, at its
// row.
struct states_fold {
    struct syntax_span_slice_pair_option base;
    struct slice_syntax_span_pair_list parts;
    struct selection_choice_option selection;
};

// One row a declaration sets where a host does not draw it.
struct style_hosts_found {
    // The row and the scope its entry has, with why: one line each.
    enum generated_style_id row;
    struct slice_option on;
    struct slice why;
    // The attribute as first written, its span and line, and how many set it.
    struct slice name;
    struct syntax_span span;
    uint32_t line;
    size_t count;
    struct icons_target_ref_list targets;
};

struct slice_surface_type_pair_list {
    struct slice_surface_type_pair *at;
    uint32_t count, room;
};

enum surface_type_kind : uint8_t {
    SURFACE_TYPE_NUMBER,
    SURFACE_TYPE_STRING,
    SURFACE_TYPE_ENUM,
    SURFACE_TYPE_BOOL,
    SURFACE_TYPE_UNIT,
    SURFACE_TYPE_OPTION,
    SURFACE_TYPE_LIST,
    SURFACE_TYPE_RECORD,
    SURFACE_TYPE_NESTED_RECORD,
    SURFACE_TYPE_NESTED_LIST,
    SURFACE_TYPE_ACTION,
    SURFACE_TYPE_UNKNOWN,
};
// A surface argument's checked type at the drawing boundary. Record fields are expanded in
// declaration order where the boundary admits them.
struct surface_type {
    enum surface_type_kind kind;
    union {
        // A finite vocabulary of strings.
        struct slice_list enum_;
        // A list's element type.
        struct surface_type *list;
        // Field names and types in declaration order.
        struct slice_surface_type_pair_list record;
    };
};

enum surface_signatures_position : uint8_t {
    SURFACE_SIGNATURES_POSITION_ARGUMENT,
    SURFACE_SIGNATURES_POSITION_ITEM,
    SURFACE_SIGNATURES_POSITION_FIELD,
};

// A row that says `delete=`, read: the row without it, the name the scroll's `swipeContent` gives
// it, its Delete button, and the `toggle` that hears the button shown and hidden.
struct parts {
    struct ast_node content;
    struct expr name;
    struct ast_node action;
    struct ast_attr_option toggle;
};

// Where an element stands, for `lower-delete-row`: a list's row, a grouped list's section, a box
// of cards, or anywhere else.
enum swipe_rows_at : uint8_t {
    SWIPE_ROWS_AT_ROW,
    SWIPE_ROWS_AT_SECTIONS,
    SWIPE_ROWS_AT_SECTION,
    SWIPE_ROWS_AT_CARD,
    SWIPE_ROWS_AT_OTHER,
};

// Where the walk stands within a row a `for` repeats.
struct swipe_rows_walk {
    enum swipe_rows_at at;
    // A `for` stands between the list or section and here, with only `if` and `match`
    // between: an element here is a repeated row.
    bool repeated;
    // Inside a repeated row that says no `delete=`, outside anything that holds its own
    // actions (a dialog, a popover, a menu, a swipe's scroll).
    bool advise;
};

struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map {
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_entry *at;
    uint32_t count, room;
};

struct tint_pass {
    struct style_decl_list styles;
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered;
    // What lowering made of each button place, read once: a component used many times has one
    // place for all its inlined buttons.
    struct syntax_span_bool_option_map *made;
    struct u32_u32_u32_triple_set *seen;
    struct u32_u32_u32_triple_set *faces;
    struct lower_error_list *out;
};

enum attr_target_kind : uint8_t {
    ATTR_TARGET_STYLES,
    ATTR_TARGET_PROP,
    ATTR_TARGET_INVERTED_BOOL_PROP,
    ATTR_TARGET_HANDLER,
    ATTR_TARGET_FLEX,
    ATTR_TARGET_SHORTHAND,
    ATTR_TARGET_SURFACE,
    ATTR_TARGET_MEDIA_METADATA,
    ATTR_TARGET_DATA_TRANSFER,
    ATTR_TARGET_REQUIRED_LAYOUT,
    ATTR_TARGET_FALLBACK_TITLE,
};
// What an attribute lowers to.
struct attr_target {
    enum attr_target_kind kind;
    union {
        // One or more style rows that all take the attribute's value.
        struct generated_style_id_list styles;
        // One prop.
        enum generated_prop_id prop;
        // A boolean prop with the inverse of the authored value.
        enum generated_prop_id inverted_bool_prop;
        // A handler for the named event.
        struct slice handler;
    };
};

// A tag's node type, its fixed rows, and how positional arguments land.
struct tag {
    // The kernel node type.
    enum generated_node_type node_type;
    // Rows every instance of this tag sets, as (style row, enum value name).
    struct generated_style_id_slice_pair_list fixed_styles;
    // Props every instance sets, as (prop, text).
    struct generated_prop_id_slice_pair_list fixed_props;
    // The prop the first positional argument fills, if any.
    struct generated_prop_id_option positional;
};

// What a prop attribute's value must be.
enum prop_ty : uint8_t {
    // Text.
    PROP_TY_STR,
    // `true`/`false`.
    PROP_TY_BOOL,
    // A whole number.
    PROP_TY_INT,
    // A finite number, including a fractional pixel.
    PROP_TY_FLOAT,
};

enum value_admission : uint8_t {
    VALUE_ADMISSION_OUTLINE,
    VALUE_ADMISSION_RESIZE,
    VALUE_ADMISSION_LIST_MARKER,
    VALUE_ADMISSION_LIST_STYLE,
};

enum termination_input_kind : uint8_t {
    TERMINATION_INPUT_REPLY,
    TERMINATION_INPUT_MUTATION,
    TERMINATION_INPUT_SLOT,
    TERMINATION_INPUT_SNAPSHOT,
    TERMINATION_INPUT_PERSISTED_STATE,
    TERMINATION_INPUT_CARRIED_STATE,
    TERMINATION_INPUT_LATE_STATE,
    TERMINATION_INPUT_LOCALE,
    TERMINATION_INPUT_PARAMETER,
    TERMINATION_INPUT_ROUTE,
    TERMINATION_INPUT_ROUTE_STACK,
    TERMINATION_INPUT_ROUTE_PARAMETER,
    TERMINATION_INPUT_QUERY,
    TERMINATION_INPUT_CLOCK,
    TERMINATION_INPUT_GEOMETRY,
    TERMINATION_INPUT_SHARED_FILES,
    TERMINATION_INPUT_ROW,
    TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT,
    TERMINATION_INPUT_ANALYSIS_CALLBACK_LIMIT,
    TERMINATION_INPUT_ANALYSIS_INCOMPLETE,
    TERMINATION_INPUT_PLAN_VALUE,
};
// A plan value whose size has no established upper bound.
struct termination_input {
    enum termination_input_kind kind;
    union {
        // A resource response.
        uint32_t reply;
        // A mutation response.
        uint32_t mutation;
        // State without an invariant the plan establishes.
        uint32_t slot;
        // Snapshot props, activity state or widget configuration provided by the host.
        uint32_t snapshot;
        // State restored from the platform store.
        uint32_t persisted_state;
        // A root slot or a tab panel slot restored from an earlier plan.
        uint32_t carried_state;
        // Root instance state that initializes after settlement or comes from a reload.
        uint32_t late_state;
        // A locale set by the host.
        uint32_t locale;
        // An input admitted by an action parameter.
        struct {
            uint32_t first;
            uint16_t second;
        } parameter;
        // The values of a path parameter along the selected stack.
        struct str_id_option route_parameter;
        // A URL query value and its key when the plan names one.
        struct str_id_option query;
        // A render-row item or position.
        struct u32_option row;
    };
};

struct values_cause_list {
    struct values_cause *at;
    uint32_t count, room;
};

// Input provenance shared by every site pointing to the same subexpression.
struct inputs {
    struct values_cause_list causes;
    size_t root;
};

enum termination_bound_kind : uint8_t {
    TERMINATION_BOUND_AT_MOST,
    TERMINATION_BOUND_FROM_INPUT,
    TERMINATION_BOUND_FROM_INPUTS,
};
// A conservative upper bound, or a witness to a missing bound.
struct termination_bound {
    enum termination_bound_kind kind;
    union {
        // Arithmetic saturates at u64::MAX, which is above the meter.
        uint64_t at_most;
        // An input that can affect work above the limit.
        struct termination_input from_input;
        // More than one named input contributes to the unknown work.
        struct inputs from_inputs;
    };
};

enum termination_site_kind : uint8_t {
    TERMINATION_SITE_ACTION,
    TERMINATION_SITE_DERIVE,
    TERMINATION_SITE_STATE,
    TERMINATION_SITE_HANDLER,
    TERMINATION_SITE_TIMER,
    TERMINATION_SITE_SEQUENCE,
    TERMINATION_SITE_RESOURCE,
    TERMINATION_SITE_RENDER_REGION,
    TERMINATION_SITE_RENDER_NODE,
};
// An evaluation or rendering site in the plan.
struct termination_site {
    enum termination_site_kind kind;
    union {
        // An action body.
        uint32_t action;
        // A derive body.
        uint32_t derive;
        // A state initializer.
        uint32_t state;
        // Authored arguments for an event handler.
        struct {
            uint32_t first;
            uint32_t second;
        } handler;
        // A timer gate or key.
        uint32_t timer;
        // A sequence configuration, gate or key.
        uint32_t sequence;
        // A resource subject, key and request arguments.
        uint32_t resource;
        // A region subject and its row keys.
        uint32_t render_region;
        // A rendered node and its bindings.
        uint32_t render_node;
    };
};

// The scope of a termination estimate.
enum assumptions : uint8_t {
    // The list-step meter for one evaluation on this plan, with all type-admitted values,
    // including snapshot, restored and carried state.
    ASSUMPTIONS_ADMITTED_VALUES,
};

struct remedies {
    uint8_t value;
};

// A site's work in one VM evaluation and its multiplicity in one render.
struct site_bound {
    // The plan row that owns the work.
    struct termination_site site;
    // List steps in a single evaluation at the site.
    struct termination_bound steps;
    // Occurrences in a render, or one for a single action invocation.
    struct termination_bound instances;
    // Which values and which runner limit these estimates cover.
    enum assumptions assumptions;
    struct remedies remedies;
    struct remedies row_remedies;
    struct u64_option rows;
    struct u32_option repeated;
};

struct site_bound_list {
    struct site_bound *at;
    uint32_t count, room;
};

struct visits {
    char unused;
};

struct body_counts {
    struct size_x16 value;
};

// Body counts from the plan tables and from the analysis visits.
struct coverage {
    struct body_counts expected;
    struct body_counts visited;
};

// The compiler's estimates and advisory warnings from one analysis of a plan.
struct termination_check {
    const struct plan *plan;
    struct site_bound_list bounds;
    struct visits visits;
    size_t iteration_sites;
    struct coverage coverage;
};

enum values_form_kind : uint8_t {
    VALUES_FORM_TYPED,
    VALUES_FORM_LIST,
    VALUES_FORM_EMPTY_ITEM,
    VALUES_FORM_ABSENT,
    VALUES_FORM_OPTION,
    VALUES_FORM_RECORD,
    VALUES_FORM_NUMBER,
    VALUES_FORM_NONNEGATIVE,
    VALUES_FORM_TEXT,
    VALUES_FORM_OTHER,
    VALUES_FORM_UNKNOWN,
};
struct values_form {
    enum values_form_kind kind;
    union {
        uint32_t typed;
        size_t list;
        size_t option;
        struct {
            size_t first;
            size_t second;
        } record;
    };
};

enum values_literal_kind : uint8_t {
    VALUES_LITERAL_NUMBER,
    VALUES_LITERAL_TEXT,
    VALUES_LITERAL_OTHER,
};
struct values_literal {
    enum values_literal_kind kind;
    union {
        double number;
        struct str_id text;
    };
};

struct lower_values_value {
    size_t size;
    struct values_form form;
    struct termination_input input;
    struct values_literal literal;
};

struct lower_values_value_option {
    bool some;
    struct lower_values_value value;
};

struct termination_input_option {
    bool some;
    struct termination_input value;
};

struct termination_slot {
    struct lower_values_value value;
    size_t writes;
    struct lower_values_value_option writer_shape;
    struct termination_input_option external;
};

struct code_frame_list {
    struct code_frame *at;
    uint32_t count, room;
};

struct render_scope {
    struct code_frame_list frames;
    size_t instances;
};

struct term_list {
    struct term *at;
    uint32_t count, room;
};

struct values_visit_list {
    struct values_visit *at;
    uint32_t count, room;
};

struct remedies_list {
    struct remedies *at;
    uint32_t count, room;
};

struct u64_option_remedy_u64_option_list_triple_list {
    struct u64_option_remedy_u64_option_list_triple *at;
    uint32_t count, room;
};

struct size_values_open_map {
    struct size_values_open_map_entry *at;
    uint32_t count, room;
};

struct termination_input_size_map {
    struct termination_input_size_map_entry *at;
    uint32_t count, room;
};

struct values_graph {
    struct term_list terms;
    struct values_visit_list visits;
    struct remedies_list remedies;
    // Every term after its inputs.
    struct size_list order;
    // Tried in this order, once a site has an unended split text.
    struct u64_option_remedy_u64_option_list_triple_list trials;
    struct size_values_open_map open;
    // Every estimate where each open list has 1, 2, 4 and so on up to 65,536 rows.
    struct u64_option_list_list lengths;
    // The derive named by `repeated_derive` for each quantity.
    struct u32_option_list repeated;
    struct values_cause_list causes;
    struct termination_input_size_map leaves;
    struct visits work;
};

struct lower_values_value_list {
    struct lower_values_value *at;
    uint32_t count, room;
};

struct u32_u32_pair_cached_map {
    struct u32_u32_pair_cached_map_entry *at;
    uint32_t count, room;
};

struct termination_slot_list {
    struct termination_slot *at;
    uint32_t count, room;
};

struct evaluation_list {
    struct evaluation *at;
    uint32_t count, room;
};

struct render_scope_option_list {
    struct render_scope_option *at;
    uint32_t count, room;
};

struct termination_site_size_size_triple_list {
    struct termination_site_size_size_triple *at;
    uint32_t count, room;
};

struct coverage_kind_u64_pair_set {
    struct coverage_kind_u64_pair *at;
    uint32_t count, room;
};

struct visited {
    struct coverage_kind_u64_pair_set bodies;
    struct body_counts counts;
};

struct visited_option {
    bool some;
    struct visited value;
};

struct termination_pass {
    const struct plan *plan;
    struct values_graph graph;
    struct str_id_size_map text_sizes;
    struct lower_values_value_list values;
    struct u32_u32_pair_cached_map code_cache;
    struct termination_slot_list slots;
    struct u32_list_list owned_slots;
    bool collecting_writer_shapes;
    struct evaluation_list derives;
    struct lower_values_value_list resources;
    struct render_scope_option_list scopes;
    struct termination_site_size_size_triple_list sites;
    struct u32_set_option iterations;
    struct visited_option visited;
    bool render_bindings;
    struct termination_input_option analysis_limit;
};

struct code_frame {
    uint32_t region;
    struct lower_values_value item;
    struct lower_values_value index;
    struct lower_values_value bound;
};

struct u32_lower_values_value_pair {
    uint32_t first;
    struct lower_values_value second;
};

struct u32_lower_values_value_pair_option {
    bool some;
    struct u32_lower_values_value_pair value;
};

struct lower_code_scope {
    struct u32_option action;
    struct code_frame_list frames;
    struct u32_lower_values_value_pair_option member;
    struct size_option previous_cursor;
    uint32_t code_offset;
};

struct evaluation {
    struct lower_values_value value;
    size_t steps;
};

enum scope_key_kind : uint8_t {
    SCOPE_KEY_ROOT,
    SCOPE_KEY_ROW,
    SCOPE_KEY_ACTION,
    SCOPE_KEY_MEMBER,
    SCOPE_KEY_CONTINUATION,
};
struct scope_key {
    enum scope_key_kind kind;
    union {
        uint32_t row;
        uint32_t action;
        uint32_t member;
        uint32_t continuation;
    };
};

struct scope_key_evaluation_termination_input_result_map {
    struct scope_key_evaluation_termination_input_result_map_entry *at;
    uint32_t count, room;
};

struct evaluation_termination_input_result {
    bool ok;
    union {
        struct evaluation value;
        struct termination_input error;
    };
};

struct evaluation_termination_input_result_option {
    bool some;
    struct evaluation_termination_input_result value;
};

// An interned body has one reading if it uses no parameter or frame. A contextual body has one
// reading per scope that uses it.
struct cached {
    struct scope_key_evaluation_termination_input_result_map scopes;
    struct evaluation_termination_input_result_option general;
};

struct code_state {
    struct lower_values_value_list stack;
    struct lower_values_value_list locals;
    size_t steps;
};

enum code_page_kind : uint8_t {
    CODE_PAGE_NONE,
    CODE_PAGE_START,
    CODE_PAGE_REPEATED,
    CODE_PAGE_WIDTH,
    CODE_PAGE_END,
};
// How much of `offset, offset + width` the last instructions pushed. They read one slot twice in
// a row with no jump between, so both offsets are equal.
struct code_page {
    enum code_page_kind kind;
    union {
        uint32_t start;
        uint32_t repeated;
        uint64_t width;
        uint64_t end;
    };
};

struct code_instruction {
    enum opcode op;
    struct u32_x3 args;
    double number;
};

enum coverage_kind : uint8_t {
    COVERAGE_KIND_ACTION,
    COVERAGE_KIND_DERIVE,
    COVERAGE_KIND_BINDING,
    COVERAGE_KIND_REGION,
    COVERAGE_KIND_KEY,
    COVERAGE_KIND_HANDLER,
    COVERAGE_KIND_ARGUMENT,
    COVERAGE_KIND_TIMER,
    COVERAGE_KIND_DELAY,
    COVERAGE_KIND_SEQUENCE,
    COVERAGE_KIND_SURFACE_ARGUMENT,
    COVERAGE_KIND_ROUTE_GUARD,
    COVERAGE_KIND_STATE,
    COVERAGE_KIND_PAGES,
    COVERAGE_KIND_RESOURCE,
    COVERAGE_KIND_FUNCTION,
};

struct inputs_node {
    bool panel;
    struct bool_option navigation;
    size_t children;
};

enum values_op : uint8_t {
    VALUES_OP_SUM,
    VALUES_OP_PRODUCT,
    VALUES_OP_NUMBER_SUM,
    VALUES_OP_NUMBER_PRODUCT,
    VALUES_OP_MAXIMUM,
    VALUES_OP_MINIMUM,
};

enum remedy : uint8_t {
    REMEDY_LIST = 1,
    REMEDY_RANGE = 2,
    REMEDY_SPLIT = 4,
    REMEDY_FLAT = 8,
    // `Split`, where the text must end at 256 or 64 characters to fit the rows.
    REMEDY_SPLIT256 = 16,
    REMEDY_SPLIT64 = 32,
};

enum values_cause_kind : uint8_t {
    VALUES_CAUSE_INPUT,
    VALUES_CAUSE_BOTH,
};
struct values_cause {
    enum values_cause_kind kind;
    union {
        struct termination_input input;
        struct {
            size_t first;
            size_t second;
        } both;
    };
};

enum estimate_kind : uint8_t {
    ESTIMATE_AT_MOST,
    ESTIMATE_MISSING,
};
struct estimate {
    enum estimate_kind kind;
    union {
        uint64_t at_most;
        size_t missing;
    };
};

enum term_kind : uint8_t {
    TERM_BOUND,
    TERM_PAIR,
    TERM_LINK,
    TERM_PROJECT,
    TERM_CHARGED,
    TERM_ROWS,
    TERM_RANGE_SIZE,
    TERM_SPLIT_TEXT,
    TERM_REPEATED,
};
struct term {
    enum term_kind kind;
    union {
        struct estimate bound;
        struct {
            enum values_op first;
            size_t second;
            size_t third;
        } pair;
        struct {
            size_t first;
            struct termination_input second;
        } link;
        struct {
            size_t first;
            struct termination_input second;
        } project;
        struct {
            size_t first;
            enum remedy second;
        } charged;
        struct {
            size_t first;
            enum remedy second;
        } rows;
        size_t range_size;
        size_t split_text;
        // The steps of a derive that a callback reads, charged at each item.
        struct {
            size_t first;
            uint32_t second;
        } repeated;
    };
};

enum values_visit_kind : uint8_t {
    VALUES_VISIT_NEW,
    VALUES_VISIT_ACTIVE,
    VALUES_VISIT_DONE,
};
struct values_visit {
    enum values_visit_kind kind;
    union {
        struct estimate done;
    };
};

// An open list outside every other open list, or a size found inside an open list.
enum values_open : uint8_t {
    VALUES_OPEN_LIST,
    VALUES_OPEN_INSIDE,
};

struct warnings_cause_list {
    struct warnings_cause *at;
    uint32_t count, room;
};

// What happens to the app when an evaluation passes the list-step limit.
struct warnings_stop {
    // The hosts and the consequence, as one sentence.
    struct slice sentence;
    // About how many rows it takes, where the plan shows it.
    struct u64_option rows;
    // The list steps of the worst case, where every size has a maximum.
    struct u64_option steps;
    // The derive whose steps are charged again for each item of a list.
    struct slice_option repeated;
};

struct warnings_stop_option {
    bool some;
    struct warnings_stop value;
};

// A warning and what `exact verify` needs to list each of its causes once.
struct warnings_finding {
    // The warning at its site.
    struct lower_error error;
    // What the app evaluates there, such as "derive `count`".
    struct slice site;
    // Each missing bound that the warning names. Empty when the message says it all.
    struct warnings_cause_list causes;
    // What passing the list-step limit does. `None` for a warning about rows alone.
    struct warnings_stop_option stop;
};

// An input that leaves a bound open.
struct warnings_cause {
    // The input as the warnings name it.
    struct slice input;
    // Whether an edit in the app can set the bound.
    bool editable;
    // The edits, each a sentence after a space.
    struct slice_list advice;
};

struct termination_input_slice_map {
    struct termination_input_slice_map_entry *at;
    uint32_t count, room;
};

struct warnings_names {
    struct termination_input_slice_map inputs;
    struct size_slice_bool_pair_map causes;
};

// One resolved entry: the names it answers to and the colour text it stands for, which names no
// entry.
struct theme_entry {
    // A direct inherited dial read; no value crosses into a host's plan.
    bool inherited;
    // The name as written; a synthetic token's is its expression.
    struct slice name;
    // The role it overrides, as a row writes it (`-exact-secondary-label`, `Canvas`).
    struct slice_option role;
    // The colour text, the default app tuple's.
    struct slice value;
    // Its text for every full app tuple (LLP 1121 D5) when it varies.
    struct slice_list slices;
    // The canonical text for every full app tuple of a colour that follows a run-time dial,
    // whose `value` and `slices` are at the dial's default.
    struct slice_list open;
    // Its kind (D3).
    enum measure_kind kind;
    // Where the token was declared, including its design file.
    struct syntax_span span;
};

enum theme_origin_kind : uint8_t {
    THEME_ORIGIN_FILE,
    THEME_ORIGIN_INLINE,
};
// Where a design's token was written, for its refusals.
struct theme_origin {
    enum theme_origin_kind kind;
    union {
        // The design file: its source id.
        uint32_t file;
        // An inline `theme`: each entry's span.
        struct syntax_span_list inline_;
    };
};

// A `color(--profile …)` entry (LLP 1100 D3), the plan's to resolve: kept out of the crate's
// fold, as are the entries naming it whole.
struct profiled {
    struct slice name;
    struct slice value;
};

// Where a design's refusals go: `profiles`', `bind`'s.
struct refusals {
    void *self;
    void (*push)(void *, struct lower_error);
    struct syntax_span (*span)(void *, const struct theme_origin *, uint32_t, uint32_t);
};

// What binding a folded design needs of its caller (`bind`): where a token's line is, where a
// refusal goes, the plan's records of the entries, and the kernel's value of each (a type token's
// stack).
struct bind_sink {
    void *self;
    void (*push)(void *, struct lower_error);
    struct syntax_span (*span)(void *, const struct theme_origin *, uint32_t, uint32_t);
    // Whether a refusal at `span` saying `text` was said already.
    bool (*said)(void *, struct syntax_span, struct slice);
    // The plan's axes and kept tokens, of `entries`.
    void (*plan)(void *, struct theme_entry_list, const struct folding *);
    // The kernel's value of each of `entries`.
    struct slice_list (*stacks)(void *, struct theme_entry_list);
    // Mutable access to the lowering's per-compile context.
    struct lower_cx *(*cx)(void *);
};

struct scan_synthetic_list {
    struct scan_synthetic *at;
    uint32_t count, room;
};

// The compiler's `Sink`: its refusals, spans and plan.
struct lowering {
    struct lower_lowerer *l;
    struct scan_synthetic_list synthetic;
    const struct retention *retention;
};

struct rows_place_list {
    struct rows_place *at;
    uint32_t count, room;
};

// What lowering judges a node's font row with: the node's `font-family` and `font-style` (its own
// or its class's, as `fonts::font_use` reads them), whether it has element children
// (`type_tokens::tokens_named` refuses a type token varying by an axis there), and the app's
// declared fonts.
struct fonts {
    struct ast_attr_list attrs;
    bool children;
    struct rows_declared *declared;
};

struct fonts_option {
    bool some;
    struct fonts value;
};

// The scope lowering judges a computed row in and the file's shapes (`values::check_style_value`
// types its computed arms in them): the root's, or that of the `for` or `match` arm around the
// node, with the names it binds pushed as lowering pushes them (`Scope::push_each_of`,
// `push_some_of`, `push_none`). One per region of a build, the shapes shared by all.
struct typing {
    struct types_scope *scope;
    struct types_shapes *shapes;
};

struct types_ty_typing_pair {
    struct types_ty first;
    struct typing second;
};

struct types_ty_typing_pair_option {
    bool some;
    struct types_ty_typing_pair value;
};

// A literal row, and every place it is written alike (one name, one literal: an expanded app
// writes most rows many times over).
struct lower_rows_row {
    // The row as first written.
    struct ast_attr attr;
    // Each place it is written.
    struct rows_place_list places;
    // A font row's node's fonts, as lowering judges the row with them.
    struct fonts_option fonts;
    // A computed row's type as lowering types it, and the scope and shapes it is judged in;
    // `None` for a literal row.
    struct types_ty_typing_pair_option computed;
    // The `font-family` of its element and of each element around it, as lowering reads them
    // before any row (`fonts::font_use`): one it can't read under a design leaves the row to
    // the build there.
    struct fonts_list *within;
};

// The app's declared fonts as a build read them, and each file whose faces' weights it read from
// the file itself (an `auto` face): its path, length and time, so a check after the file changes
// leaves font rows to the build.
struct rows_declared {
    struct slice_declared_font_map fonts;
    struct slice_slice_u64_i64_option_tuple_list files;
};

// Where a literal is written: the authored row it is a literal of (one row may write several, a
// choice's arms), where a refusal of the row is said (the attribute for a plain literal, the
// arm's own literal for an arm), and the literal.
struct rows_place {
    // The authored row's attribute.
    struct syntax_span row;
    // Where a refusal at the row is said.
    struct syntax_span at;
    // The literal.
    struct syntax_span literal;
    // For a style's row, the element that applies it, numbered in the order lowering lowers
    // elements (`scan`), where the build judges it: one row written in a style is judged, and
    // passes or fails, per element. 0 for a row of the element's own.
    size_t element;
    // The element's number in that order, its own row's or its style's: a write's refusals
    // are said as the build reaches them (0 for none).
    size_t order;
    // Its row's place among the element's own rows, or its style's: the order the build
    // judges an element's rows in (0 for none).
    size_t index;
};

// A row the retention build's walk keeps (`scan::Read::of`): the row, a font row's node's fonts,
// and a computed row's type (`Row`'s).
struct rows_said {
    struct ast_attr attr;
    struct fonts_option fonts;
    struct types_ty_typing_pair_option computed;
    struct fonts_list *within;
    // The element applying a style's row (`Place::element`), 0 for its own.
    size_t element;
    // The element's number in lowering's order (`Place::order`).
    size_t order;
    // Its row's place among the element's rows (`Place::index`).
    size_t index;
};

// An expression over tokens a literal writes.
struct scan_synthetic {
    // Its whole text, which names it in the plan.
    struct slice expr;
    // Where it is first written.
    struct syntax_span span;
    // Written in a colour row's value, so it must fold; one only a `fn`, a state or another
    // attribute writes is dropped when it does not.
    bool strict;
};

struct scan_said {
    // Each expression over a token a literal writes, first where written.
    struct scan_synthetic_list synthetic;
    // A colour row's value is computed somewhere: any token may be named.
    bool computed;
    // A length or number row's value is computed and may be a string somewhere: any length or
    // number token may be named (LLP 1121 D7).
    bool computed_measure;
    // Every word the literals write, a token's name or not: what D7's retention reads
    // (`forma::Retention`), for this design or an edit of it.
    struct slice_set words;
    // Every word a colour keyframe writes: a token one names is folded into the keyframes, so
    // its value is the plan's structure.
    struct slice_set folded;
};

struct typing_option {
    bool some;
    struct typing value;
};

// Where a node sits in a grouped list: among its sections, in a section's body, or neither.
enum grouped : uint8_t {
    GROUPED_NO,
    GROUPED_SECTIONS,
    GROUPED_ROW,
};

// What a node of the walk sits in: whether an `svg` encloses it, its parent's tag, the typing of
// the `for` or `match` arm around it (none where a subject's type isn't known by its form),
// whether its rows are left to the build, and the `font-family`s of it and the elements around it
// (`rows::Row::within`).
struct scan_around {
    bool svg;
    struct slice_option parent;
    struct typing_option typing;
    bool left;
    struct fonts_list *within;
    enum grouped grouped;
    // The nodes of the section rows around it that lowering styles as the grouped row
    // (`grouped::row`, which yields a marked node's look), by their place in the expanded
    // tree (an address: each expanded copy of a component is its own).
    struct size_list *yielding;
};

struct values_bound {
    struct slice name;
    const struct expr *value;
    struct types_scope scope;
    struct syntax_span_option_option *checked;
};

enum prop_syntax_kind : uint8_t {
    PROP_SYNTAX_VALUE,
    PROP_SYNTAX_ATOMS,
    PROP_SYNTAX_IMAGE_HINT,
    PROP_SYNTAX_WORDS,
    PROP_SYNTAX_ARIA_WORDS,
    PROP_SYNTAX_GLASS_GROUP,
    PROP_SYNTAX_INTERSECT_MARGIN,
    PROP_SYNTAX_SYMBOL,
    PROP_SYNTAX_MATERIAL,
    PROP_SYNTAX_ROLE,
    PROP_SYNTAX_TARGET,
    PROP_SYNTAX_STATUS_BAR_STYLE,
    PROP_SYNTAX_DETENT,
    PROP_SYNTAX_PARAGRAPH_DIRS,
    PROP_SYNTAX_SPLIT_WIDTH,
    PROP_SYNTAX_INTEGER,
    PROP_SYNTAX_ARIA_BOOL,
    PROP_SYNTAX_MEDIA,
};
// A prop whose authored literal can change validation or the emitted value.
struct prop_syntax {
    enum prop_syntax_kind kind;
    union {
        struct slice_list image_hint;
        struct {
            struct slice_list first;
            struct slice second;
        } words;
        struct {
            struct slice first;
            struct slice_list second;
        } aria_words;
        struct media_literal media;
    };
};

// Syntax consumed before a style value can become bytecode.
enum style_syntax : uint8_t {
    STYLE_SYNTAX_VALUE,
    STYLE_SYNTAX_SHORTHAND,
    STYLE_SYNTAX_SIDES,
    STYLE_SYNTAX_FONT_FAMILY,
    STYLE_SYNTAX_MOTION,
    STYLE_SYNTAX_GRID,
    STYLE_SYNTAX_INTRINSIC_HEIGHT,
    STYLE_SYNTAX_CONTENT_VISIBILITY,
    STYLE_SYNTAX_MODE_PINS,
    STYLE_SYNTAX_PORTABLE_KEYWORDS,
    STYLE_SYNTAX_ENUM_KEYWORDS,
};

// What `rewrite` reports: the rows it refused, and the fallbacks it dropped.
struct rewritten {
    // Each style row refused, and dropped from the file.
    struct lower_error_list refused;
    // Each `var()` whose fallback was dropped: where, and the call as written.
    struct syntax_span_slice_pair_list fallbacks;
};

// A file's `var()` tokens and carried-row tracking for one lowering pass.
struct file_tokens {
    const struct ast_file *file;
    struct var_tokens_tokens_option tokens;
    struct syntax_span_set_option own;
    struct ast_attr_list carried_rows;
};

enum var_tokens_mode : uint8_t {
    // A style row's value: every `var()` written or refused.
    VAR_TOKENS_MODE_ROW,
    // A component's argument: a literal that is one `var()` naming a token, written; the rest
    // left.
    VAR_TOKENS_MODE_WHOLE,
};

enum var_tokens_why_kind : uint8_t {
    VAR_TOKENS_WHY_UNKNOWN,
    VAR_TOKENS_WHY_UNNAMED,
    VAR_TOKENS_WHY_COMPUTED,
};
// Why a `var()` is refused.
struct var_tokens_why {
    enum var_tokens_why_kind kind;
    union {
        // It names no token; whether it has a fallback.
        struct {
            struct slice first;
            bool second;
        } unknown;
    };
};

enum var_tokens_found_kind : uint8_t {
    VAR_TOKENS_FOUND_CALL,
    VAR_TOKENS_FOUND_BAD,
};
// A `var(` in a literal's text.
struct var_tokens_found {
    enum var_tokens_found_kind kind;
    union {
        // A whole call: its bytes, its name and its fallback as written.
        struct {
            struct size_range at;
            struct slice name;
            struct slice_option fallback;
        } call;
        // One with no name, or whose name a template's hole computes.
        struct var_tokens_why bad;
    };
};

enum bindings_name_kind : uint8_t {
    BINDINGS_NAME_LOCAL,
    BINDINGS_NAME_FUNCTION,
};
struct bindings_name {
    enum bindings_name_kind kind;
    union {
        struct {
            size_t first;
            struct slice second;
        } local;
        struct slice function;
    };
};

struct bindings_name_bindings_name_set_map {
    struct bindings_name_bindings_name_set_map_entry *at;
    uint32_t count, room;
};

struct bindings_name_bindings_name_list_map {
    struct bindings_name_bindings_name_list_map_entry *at;
    uint32_t count, room;
};

struct bindings_name_set {
    struct bindings_name *at;
    uint32_t count, room;
};

struct bindings_name_ast_attr_map {
    struct bindings_name_ast_attr_map_entry *at;
    uint32_t count, room;
};

struct bindings_name_slice_map {
    struct bindings_name_slice_map_entry *at;
    uint32_t count, room;
};

// What a search for element property reads follows, besides one component's bindings.
struct scoped {
    struct slice_size_map components;
    struct slice_set declared;
    struct slice_set read;
};

struct scoped_option {
    bool some;
    struct scoped value;
};

struct bindings_reads {
    struct bindings_name_bindings_name_set_map dependencies;
    struct bindings_name_bindings_name_list_map users;
    struct bindings_name_set plain;
    struct bindings_name_ast_attr_map style;
    struct bindings_name_slice_map variables;
    struct scoped_option scoped;
};

enum scoped_property_kind : uint8_t {
    SCOPED_PROPERTY_BOUND,
    SCOPED_PROPERTY_PENDING,
    SCOPED_PROPERTY_SHARED,
};
struct scoped_property {
    enum scoped_property_kind kind;
    union {
        struct {
            struct expr first;
            struct types_ty second;
        } bound;
        struct scoped_pending *pending;
        struct {
            uint32_t first;
            struct types_ty second;
            struct syntax_span third;
        } shared;
    };
};

struct scoped_pending {
    struct expr value;
    struct types_scope scope;
    struct u32_option arm;
    uint32_t instance;
    uint16_t locals;
};

struct scoped_resolver {
    struct lower_lowerer *lower;
    struct slice_ref_types_ty_triple_list names;
    struct size_slice_pair_list active;
    size_t budget;
    bool as_text;
};

// A resource that reads the visible keys of the list `target`, as a list of `kind`.
struct visible_keys_reader {
    struct slice target;
    struct slice kind;
    struct syntax_span span;
};

// What a native host does with a style row other than draw it as written (LLP 1159.000 D2): the
// schema's `hosts` column.
struct style_host {
    // `ios`, `macos`, `linux`, `windows` or `android`.
    struct slice host;
    // `box` (an element outside an `svg`) or `svg` where the entry is limited to one.
    struct slice_option on;
    // Not drawn at all, the node as if the row were unset; else drawn differently, as `why`
    // says.
    bool none;
    // The sentence an author reads.
    struct slice why;
};

// What the one-scheme warning knows of the app's tokens (LLP 1121 D3).
struct warnings_tokens {
    // The tokens one colour in light and dark, not marked `scheme=fixed`, with that colour
    // and whether in every tuple (`theme::one_scheme_tokens`).
    struct slice_slice_bool_triple_list one;
    // The tokens are a design's (`app.forma`), which can mark one, not an inline `theme`'s.
    bool design;
};

// What a colour property paints, for the role its repair names.
enum warnings_paints : uint8_t {
    WARNINGS_PAINTS_TEXT,
    WARNINGS_PAINTS_SURFACE,
    WARNINGS_PAINTS_LINE,
    WARNINGS_PAINTS_ACCENT,
};

// What the view's names may hold, as far as colour goes.
struct leaves {
    struct fn_decl_list fns;
    struct ast_binding_list derives;
    // The theme's entries, by every spelling a row names them (LLP 1095 D4): a name is the
    // colour it stands for.
    struct slice_slice_pair_list theme;
    // The entries a row names: their colours are their declaration's to report, once, not
    // each row's.
    struct slice_list named;
};

// One attribute that sets a literal colour, or a token one colour in every scheme, at its
// declaration.
struct warnings_site {
    struct syntax_span span;
    struct slice name;
    enum warnings_paints paints;
    struct slice_list colours;
    bool token;
};

// What the expanded root's names may hold, as far as the clock goes.
struct clock {
    struct fn_decl_list fns;
    // Each state's and derive's kinds, from what is assigned to it; empty while not yet
    // resolved.
    struct slice_u8_map names;
};

struct clock_call {
    struct expr_list args;
    struct slice_ast_node_ref_pair_list scope;
};

struct counts {
    const struct types_shapes *shapes;
    // A component used twice is inlined twice: one line for its source.
    struct u32_u32_u32_u32_tuple_set seen;
    // The counts that the conditions around this place keep from being one.
    struct expr_list past;
    struct lower_error_list out;
};

struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map {
    struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map {
    struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_entry *at;
    uint32_t count, room;
};

// The findings of one walk, each with every place that has it.
struct described_described {
    struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map found;
    struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map calls;
};

// The ids and literal test ids of a view.
struct geometry_ids {
    struct slice_set ids;
    // The text before and after the computed part of an id.
    struct slice_slice_pair_list computed;
    struct slice_set test_ids;
};

// What the iOS bar makes of one node in a route's header.
enum header_bar_part : uint8_t {
    // An `if`, `for`, `match`, use or slot, or a computed role or type: the benefit of the
    // doubt.
    HEADER_BAR_PART_DOUBT,
    // The bar skips metadata, hidden labels, undisplayed nodes and layers.
    HEADER_BAR_PART_HIDDEN,
    // `text role="heading"`: the bar's title. An `aria-level` with no role is not one (LLP
    // 1115.000 D12.5), there or to the bar.
    HEADER_BAR_PART_HEADING,
    // The first plain text after the heading supplies the subtitle.
    HEADER_BAR_PART_TEXT,
    // `input type="search"`: the bar's search field.
    HEADER_BAR_PART_SEARCH,
    // `role="tablist"`: the bar's segmented control.
    HEADER_BAR_PART_TABLIST,
    // A button that presses, or opens a popover or a dialog: a bar item.
    HEADER_BAR_PART_PRESSABLE,
    // A link or a status readout occupies one item unless it wraps the heading.
    HEADER_BAR_PART_ITEM,
    // A group with a computed destination can be either a box or a link.
    HEADER_BAR_PART_MAYBE_LINK,
    // A plain box, walked into.
    HEADER_BAR_PART_BOX,
    // Anything else.
    HEADER_BAR_PART_OTHER,
};

// What the walk of one header has seen.
struct header_bar_bar {
    size_t headings;
    // The last heading counted: the bar's title when it is the one.
    const struct ast_node *title;
    // An `if`, `for`, `match`, use or slot, or a computed role: the headings counted may not
    // be all.
    bool doubt;
    // The heading has been passed, in document order.
    bool passed;
    bool subtitle;
    bool avatar;
    bool search;
    bool tablist;
    bool tap;
    // A bar item, a readout, a search field or a tablist: what a header with no heading needs
    // to be the bar.
    bool placed;
    struct syntax_span_slice_pair_list unplaced;
    // What a bar item has for a screen reader and a bar button cannot hold.
    struct ast_attr_ref_list unspoken;
};

// What the root's names hold, as far as the launch goes.
struct launch_names {
    struct fn_decl_list fns;
    // An `exactTime()` resource, or a name holding one.
    struct slice_set clocks;
    // A launch's own value, or a name holding one: a derive, a state's initial value, or a
    // state an action assigns one.
    struct slice_set launch;
    // A state or derive that is zero at launch.
    struct slice_set zero;
};

enum miswiring_piece_kind : uint8_t {
    MISWIRING_PIECE_TEXT,
    MISWIRING_PIECE_HOLE,
};
// One piece of a name: written text, or a `${…}` hole.
struct miswiring_piece {
    enum miswiring_piece_kind kind;
    union {
        struct slice text;
        struct slice hole;
    };
};

struct miswiring_piece_list {
    struct miswiring_piece *at;
    uint32_t count, room;
};

// A name as the compiler reads it: a literal or a template of holes it can spell (`row-${i}`,
// `delete-${m.id}`).
struct miswiring_name {
    struct miswiring_piece_list value;
};

enum miswiring_key_kind : uint8_t {
    MISWIRING_KEY_LITERAL,
    MISWIRING_KEY_TOP_ID,
    MISWIRING_KEY_ENTRY_ID,
    MISWIRING_KEY_OTHER,
};
// How a `navigationKey` reads.
struct miswiring_key {
    enum miswiring_key_kind kind;
    union {
        // A written key (`"rooms"`).
        struct slice literal;
        // An entry's id, `${e.id}`.
        struct slice entry_id;
    };
};

// Why a control has no name, one diagnostic id each, in the order a better name wins: a control's
// name is `None` of these.
enum names_unnamed : uint8_t {
    // It shows only an image with no name: drawn, and read as nothing.
    NAMES_UNNAMED_IMAGE,
    // Nothing names it.
    NAMES_UNNAMED_NOTHING,
};

struct names_unnamed_option {
    bool some;
    enum names_unnamed value;
};

// What a call left unexpanded decides about the names in the body of its component.
struct call {
    // The inputs and derives that are blank.
    struct slice_set blank;
    // Why the children give no name; `None` also when they are not known.
    struct names_unnamed_option fill;
    // Whether the call stands in a `label`.
    bool labelled;
    // Whether the call stands in a hidden element.
    bool hidden;
    // Whether the call stands in a control.
    bool control;
};

struct slice_call_pair_names_unnamed_option_map {
    struct slice_call_pair_names_unnamed_option_map_entry *at;
    uint32_t count, room;
};

struct ast_node_ref_call_pair_names_unnamed_option_map {
    struct ast_node_ref_call_pair_names_unnamed_option_map_entry *at;
    uint32_t count, room;
};

struct slice_call_pair_shared_set {
    struct slice_call_pair **at;
    uint32_t count, room;
};

struct names_names {
    const struct expanded *expanded;
    struct slice_ast_component_ref_map components;
    // The components that draw their children.
    struct slice_set drawing;
    // What a call gives as content.
    struct slice_call_pair_names_unnamed_option_map contents;
    // What the children of a call give as content, by the first of them.
    struct ast_node_ref_call_pair_names_unnamed_option_map fills;
    struct slice_call_pair_shared_set walked;
    struct syntax_span_set seen;
    struct lower_error_list out;
    struct described_described described;
    // The components that draw their children in a hidden element or in a control.
    struct slice_bool_bool_pair_map covering;
};

struct own_list_own {
    struct fn_decl_list fns;
    struct size_size_pair_size_list_map walked;
    const struct types_shapes *shapes;
    // The file's own shapes: a router's tabs are records too, but each of their rows is a
    // screen.
    struct slice_set declared;
    struct syntax_span_set seen;
    struct lower_error_list out;
};

// Where a node stands: at the root, in a `row`, in something that shows a box.
struct plain_field_around {
    bool root;
    bool row;
    bool boxed;
};

// What needs a header to be the bar.
enum asks : uint8_t {
    ASKS_REQUIRES,
    ASKS_ROLE,
};

// Where a node stands among the screens that `outlet` puts in for declared `routes`. Their
// `navigationKey` is not written yet, so `NavPlace` does not see them.
enum spot : uint8_t {
    // The app's view.
    SPOT_ROOT,
    // A child of the view's element, or of a tab panel in it, where iOS looks for screens.
    SPOT_CHILD,
    // The branches and roots of the screens.
    SPOT_SCREEN,
    SPOT_DEEPER,
};

struct required_header_check {
    struct style_decl_list styles;
    // Whether the app declares `routes`, in any form. Without them the plan has no router,
    // and a release build links no bar.
    bool routed;
    struct lower_error_list out;
};

// The `aria-controls` the program writes (LLP 1166.000 D5), over the expanded root, so a field in
// one file names a group in a component of another and a literal a use passes through a prop is
// read: each id it can evaluate to, with the element that writes it, and each one not a string
// literal, without its source positions.
struct controlled {
    struct syntax_span_slice_pair_set ids;
    struct syntax_span_expr_pair_list exprs;
};

// What the app's declarations say.
struct root_replace_app {
    const struct ast_component *root;
    // The root's actions by name, the first of each.
    struct slice_ast_action_ref_map actions;
    // The router's state, `nav` in `routes nav`.
    struct slice slot;
    const struct route_table *table;
    // The root route a launch at `/` opens alone.
    struct slice launched;
};

struct lower_rows_rows {
    const struct types_shapes *shapes;
    // The file's own shapes: a router's tabs and stack are records too, but each of their
    // rows is a screen.
    struct slice_set declared;
    // How often the current node is drawn at most, while every `for` around it has a maximum.
    struct u64_option drawn;
    struct u32_u32_u32_u32_tuple_set seen;
    struct lower_error_list out;
};

// What makes a row's identity matter: state the row owns, a control that keeps focus or its own
// value, motion, a scroll offset. Conservative: a tag or a component it cannot see into holds.
struct rows_held {
    // The tags of the regions owning state (`Owner::Arm`).
    struct u32_set owning;
    // The `style` declarations whose rows hold.
    struct slice_set styles;
};

// What the expanded root's names are.
struct screens_app {
    const struct ast_component *root;
    // The authored file, whose components still hold their `children`.
    const struct ast_file *file;
    // The root's actions by name, the first of each.
    struct slice_ast_action_ref_map actions;
    // States a `tab` or a `radio` reads its selection from.
    struct slice_set picked;
    struct slice_set states;
};

struct screens_reads {
    struct slice_set states;
    // A resource other than the viewport, or a mutation: loading, error or empty.
    bool data;
    bool viewport;
    bool unknown;
};

// What one arm holds.
struct screens_seen {
    bool heading;
    size_t controls;
};

// What the walk knows about the element whose children it visits.
struct scroll_bound_parent {
    // It is certainly a flex column and not a scroll container.
    bool column;
    // Its height is certainly definite: a percentage of it resolves.
    bool definite;
    // Its height is certainly bounded: definite, or capped by a maximum.
    bool bounded;
    // It is certainly the containing block of its absolutely positioned children.
    bool positioned;
    // Inside a navigation root (the outermost box with a `navigationKey`), whether that
    // root's height is definite.
    struct bool_option nav;
    // When it passes its content's height up: it and the run of wrappers above it that do
    // too, outermost first. Empty otherwise.
    struct syntax_span_slice_bool_triple_list wrappers;
    // Whether the box above that run bounds its height.
    bool run_bounded;
    // Its children in flow have no height to fill: it is the window, which is a block, or a
    // flex column that is certainly as tall as its content.
    bool unfilled;
};

// A height or maximum as written.
enum scroll_bound_size : uint8_t {
    SCROLL_BOUND_SIZE_LENGTH,
    SCROLL_BOUND_SIZE_PERCENT,
    // Unwritten, `auto`, `none`, computed, or a function.
    SCROLL_BOUND_SIZE_OTHER,
};

// A flex item's factors, each `None` when computed.
struct flex {
    struct f64_option grow;
    struct f64_option shrink;
    // Whether its basis is its content.
    struct bool_option content;
};

enum sounds_piece_kind : uint8_t {
    SOUNDS_PIECE_TEXT,
    SOUNDS_PIECE_HOLE,
};
// A piece of a built path: fixed text, or a hole any text fills.
struct sounds_piece {
    enum sounds_piece_kind kind;
    union {
        struct slice text;
    };
};

struct lower_stale_answer_value {
    struct slice_set names;
    uint8_t tests;
    struct syntax_span_slice_bool_triple_option read;
    // The action that a component's prop holds.
    struct slice_option action;
};

struct stale_answer_answer {
    const struct ast_component *root;
    const struct ast_file *file;
    struct slice_expr_ref_map derives;
    const struct resource_decl *of;
    // What the arguments read that a person changes.
    struct slice_set turns;
    struct slice_u8_pair_syntax_span_slice_bool_triple_option_map read;
};

struct references {
    struct slice_syntax_span_bool_pair_option_map targets;
    bool dynamic_id;
    struct slice_syntax_span_pair_list uses;
};

struct lower_text_styles_text_style {
    struct bool_option native;
    struct ast_attr_option font;
    struct ast_attr_list layout;
    // The lowered parent includes list cards and swipe scrollers absent from the source.
    struct bool_option parent_horizontal_flex;
};

enum says_kind : uint8_t {
    SAYS_WORDS,
    SAYS_BOUND,
};
// What a heading says: its words when they are written, else its expression with its places
// dropped, so the same name twice is equal.
struct says {
    enum says_kind kind;
    union {
        struct slice words;
        struct expr bound;
    };
};

// One walk of a route's content for headings that say its title.
struct title_walk {
    const struct says *title;
    struct syntax_span_list out;
};

struct ancestor {
    size_t target;
    struct expr_option name;
    struct u32_list loops;
};

struct transform_choice_bool_pair_list {
    struct transform_choice_bool_pair *at;
    uint32_t count, room;
};

struct transform_binding {
    size_t target;
    struct size_option_list rows;
    struct syntax_span span;
    bool repeated;
    struct transform_choice_bool_pair_list choices;
};

// A condition's `then` arm and a match's `some` arm are arm `false`.
enum transform_test : uint8_t {
    TRANSFORM_TEST_COND,
    TRANSFORM_TEST_SUBJECT,
};

enum transform_choice_kind : uint8_t {
    TRANSFORM_CHOICE_REGION,
    TRANSFORM_CHOICE_READ,
};
// What chose an arm: the region itself, or a value read without locations.
struct transform_choice {
    enum transform_choice_kind kind;
    union {
        uint32_t region;
        struct {
            enum transform_test first;
            struct expr second;
        } read;
    };
};

struct transform_local {
    struct slice name;
    struct slice symbol;
    struct u32_set dependencies;
};

struct repetition {
    uint32_t tag;
    struct expr_list_option items;
    struct size_list_option eligible;
    struct slice var;
    struct slice_option index;
};

struct ancestor_list {
    struct ancestor *at;
    uint32_t count, room;
};

struct transform_binding_list {
    struct transform_binding *at;
    uint32_t count, room;
};

struct transform_local_list {
    struct transform_local *at;
    uint32_t count, room;
};

struct repetition_list {
    struct repetition *at;
    uint32_t count, room;
};

struct transform_walk {
    struct slice_u32_pair_list scoped;
    struct style_decl_list styles;
    size_t next;
    struct ancestor_list ancestors;
    struct transform_choice_bool_pair_list choices;
    struct transform_binding_list bindings;
    struct transform_local_list locals;
    struct repetition_list loops;
    struct u32_u32_set_pair_list regions;
};

struct transform_drag_element {
    struct slice tag;
    struct ast_attr_list_option rows;
    struct syntax_span span;
};

struct static_style {
    struct style_props props;
    struct style_mask unknown;
};

enum width_style_index_kind : uint8_t {
    WIDTH_STYLE_INDEX_SLICE,
    WIDTH_STYLE_INDEX_MAP,
};
// Style lookup table built once per view walk when a file declares enough styles that linear
// scanning would dominate.
struct width_style_index {
    enum width_style_index_kind kind;
    union {
        struct style_decl_list slice;
        struct slice_ast_attr_list_map map;
    };
};

enum attr_slice_kind : uint8_t {
    ATTR_SLICE_DIRECT,
    ATTR_SLICE_REFS,
};
// Borrowed view over an element's effective attributes, avoiding per-element `Vec` allocations
// when an element writes no `class` attribute.
struct attr_slice {
    enum attr_slice_kind kind;
    union {
        struct ast_attr_list direct;
        struct ast_attr_ref_list refs;
    };
};

enum resolved_attrs_kind : uint8_t {
    RESOLVED_ATTRS_PLAIN,
    RESOLVED_ATTRS_MERGED,
};
// Resolved effective attributes without allocating when `attrs` has no `class`.
struct resolved_attrs {
    enum resolved_attrs_kind kind;
    union {
        struct ast_attr_list plain;
        struct ast_attr_ref_list merged;
    };
};

// How the containing box lays out the children the walk gives it.
enum width_parent : uint8_t {
    // The window or a block: a child's percentage width is of this box's content.
    WIDTH_PARENT_BLOCK,
    // A column, whose percentage is the same and whose items are never inline.
    WIDTH_PARENT_COLUMN,
    // Anything else, or nothing known: a row, a grid, a component's slot.
    WIDTH_PARENT_OTHER,
};

// What a side's padding or border is, as far as the walk can tell.
enum is : uint8_t {
    // Written as nothing, or not written.
    IS_NOTHING,
    // Written with a size above zero.
    IS_SOME,
    // Written, but not as a length this reads (a computed value, `env()`).
    IS_UNKNOWN,
};

struct text_context {
    bool inline_;
    bool svg;
    bool web_only;
};

struct lowered_plan_sites_option_pair {
    struct lowered_plan first;
    struct sites_option second;
};

struct surface_type_list {
    struct surface_type *at;
    uint32_t count, room;
};

struct slice_surface_type_pair {
    struct slice first;
    struct surface_type second;
};

struct plan_sites_pair {
    struct plan first;
    struct sites second;
};

struct generated_style_id_sites_origin_pair {
    enum generated_style_id first;
    struct sites_origin second;
};

struct slice_generated_style_id_sites_origin_pair_list_pair {
    struct slice first;
    struct generated_style_id_sites_origin_pair_list second;
};

struct fonts_list {
    struct fonts *at;
    uint32_t count, room;
};

struct slice_platform_source_list_map {
    struct slice_platform_source_list_map_entry *at;
    uint32_t count, room;
};

struct platform_source_list {
    struct platform_source *at;
    uint32_t count, room;
};

struct slice_lower_slot_row_list_pair_list {
    struct slice_lower_slot_row_list_pair *at;
    uint32_t count, room;
};

struct slice_lower_slot_row_list_pair_list_option {
    bool some;
    struct slice_lower_slot_row_list_pair_list value;
};

struct lower_slot_row_list {
    struct lower_slot_row *at;
    uint32_t count, room;
};

struct slice_lower_slot_row_list_pair {
    struct slice first;
    struct lower_slot_row_list second;
};

struct u32_u32_lower_error_triple_list {
    struct u32_u32_lower_error_triple *at;
    uint32_t count, room;
};

struct u32_u32_lower_error_triple {
    uint32_t first;
    uint32_t second;
    struct lower_error third;
};

struct assert_item_list {
    struct assert_item *at;
    uint32_t count, room;
};

struct plan_assert_item_list_pair {
    struct plan first;
    struct assert_item_list second;
};

struct plan_assert_item_list_pair_option {
    bool some;
    struct plan_assert_item_list_pair value;
};

struct route_pages_item_list {
    struct route_pages_item *at;
    uint32_t count, room;
};

struct plan_route_pages_item_list_pair {
    struct plan first;
    struct route_pages_item_list second;
};

struct plan_route_pages_item_list_pair_option {
    bool some;
    struct plan_route_pages_item_list_pair value;
};

struct lower_text_styles_text_style_option {
    bool some;
    struct lower_text_styles_text_style value;
};

struct slice_scoped_property_map {
    struct slice_scoped_property_map_entry *at;
    uint32_t count, room;
};

struct slice_context_key_pair {
    struct slice first;
    struct context_key second;
};

struct slice_parents_pair {
    struct slice first;
    struct parents second;
};

struct lower_error_option {
    bool some;
    struct lower_error value;
};

struct lower_error_list_lower_error_list_pair {
    struct lower_error_list first;
    struct lower_error_list second;
};

struct state_target_option {
    bool some;
    enum state_target value;
};

struct lower_lowerer_ref_slice_pair {
    struct lower_lowerer *first;
    struct slice second;
};

struct lower_lowerer_ref_slice_pair_option {
    bool some;
    struct lower_lowerer_ref_slice_pair value;
};

struct slice_selection_choice_map {
    struct slice_selection_choice_map_entry *at;
    uint32_t count, room;
};

struct sites_origin_list_option {
    bool some;
    struct sites_origin_list value;
};

struct slice_syntax_span_context_key_option_slice_option_triple_list_map {
    struct slice_syntax_span_context_key_option_slice_option_triple_list_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_context_key_option_slice_option_triple_list {
    struct syntax_span_context_key_option_slice_option_triple *at;
    uint32_t count, room;
};

struct context_key_option {
    bool some;
    struct context_key value;
};

struct syntax_span_context_key_option_slice_option_triple {
    struct syntax_span first;
    struct context_key_option second;
    struct slice_option third;
};

struct slice_syntax_span_context_key_option_slice_tuple_list {
    struct slice_syntax_span_context_key_option_slice_tuple *at;
    uint32_t count, room;
};

struct slice_syntax_span_context_key_option_slice_tuple {
    struct slice first;
    struct syntax_span second;
    struct context_key_option third;
    struct slice fourth;
};

struct slice_syntax_span_bool_triple_context_key_map_option {
    bool some;
    struct slice_syntax_span_bool_triple_context_key_map value;
};

struct components_admit_prepared_option {
    bool some;
    struct components_admit_prepared value;
};

struct drawings_option {
    bool some;
    struct drawings value;
};

struct shared_inputs_option {
    bool some;
    struct shared_inputs value;
};

struct role_edit_option {
    bool some;
    struct role_edit value;
};

struct edits_fix_option {
    bool some;
    struct edits_fix value;
};

struct capture_sites_profile_component_tier_triple {
    struct capture_sites first;
    enum profile second;
    enum component_tier third;
};

struct plan_sites_option_pair_lower_error_list_result {
    bool ok;
    union {
        struct plan_sites_option_pair value;
        struct lower_error_list error;
    };
};

struct font_use_list {
    struct font_use *at;
    uint32_t count, room;
};

struct declared_font_option {
    bool some;
    struct declared_font value;
};

struct font_use_unit_list {
    struct font_use_unit *at;
    uint32_t count, room;
};

struct stray_option {
    bool some;
    struct stray value;
};

struct inset_sheet_option {
    bool some;
    struct inset_sheet value;
};

struct ast_attr_ref_how_pair {
    const struct ast_attr *first;
    enum how second;
};

struct ast_attr_ref_how_pair_option {
    bool some;
    struct ast_attr_ref_how_pair value;
};

struct count_count_pair_list {
    struct count_count_pair *at;
    uint32_t count, room;
};

struct count_count_pair {
    struct count first;
    struct count second;
};

struct look_option {
    bool some;
    struct look value;
};

struct svg_option {
    bool some;
    struct svg value;
};

struct icons_resolved_option {
    bool some;
    struct icons_resolved value;
};

struct keyframes_constant_option {
    bool some;
    struct keyframes_constant value;
};

struct slice_keyframes_constant_pair_list {
    struct slice_keyframes_constant_pair *at;
    uint32_t count, room;
};

struct slice_keyframes_constant_pair {
    struct slice first;
    struct keyframes_constant second;
};

struct slice_declared_view_map_option {
    bool some;
    struct slice_declared_view_map value;
};

struct slice_types_ty_arm_binding_source_triple_list {
    struct slice_types_ty_arm_binding_source_triple *at;
    uint32_t count, room;
};

struct slice_types_ty_arm_binding_source_triple {
    struct slice first;
    struct types_ty second;
    struct arm_binding_source third;
};

struct media_literal_option {
    bool some;
    struct media_literal value;
};

struct slice_menu_rows_kind_map {
    struct slice_menu_rows_kind_map_entry *at;
    uint32_t count, room;
};

struct lower_menus_row_ref_list {
    const struct lower_menus_row **at;
    uint32_t count, room;
};

struct lower_menus_row_list {
    struct lower_menus_row *at;
    uint32_t count, room;
};

struct slice_slice_pair_list_var_tokens_tokens_pair {
    struct slice_slice_pair_list first;
    struct var_tokens_tokens second;
};

struct motion_site_list {
    struct motion_site *at;
    uint32_t count, room;
};

struct tag_option {
    bool some;
    struct tag value;
};

struct declared_view_option {
    bool some;
    struct declared_view value;
};

struct owned_list {
    struct owned *at;
    uint32_t count, room;
};

struct param_token_list_lower_error_list_pair {
    struct param_token_list first;
    struct lower_error_list second;
};

struct lower_error_list_size_list_pair {
    struct lower_error_list first;
    struct size_list second;
};

struct plurals_test_slice_pair {
    struct plurals_test first;
    struct slice second;
};

struct plurals_choice_option {
    bool some;
    struct plurals_choice value;
};

struct plurals_test_slice_pair_list_slice_list_pair {
    struct plurals_test_slice_pair_list first;
    struct slice_list second;
};

struct attr_target_option {
    bool some;
    struct attr_target value;
};

struct slice_slice_attr_target_triple_list {
    struct slice_slice_attr_target_triple *at;
    uint32_t count, room;
};

struct slice_slice_attr_target_triple {
    struct slice first;
    struct slice second;
    struct attr_target third;
};

struct ast_node_ref_keyframes_limit_option_pair_list {
    struct ast_node_ref_keyframes_limit_option_pair *at;
    uint32_t count, room;
};

struct ast_node_ref_keyframes_limit_option_pair {
    const struct ast_node *first;
    struct keyframes_limit_option second;
};

struct parts_option {
    bool some;
    struct parts value;
};

struct value_admission_option {
    bool some;
    enum value_admission value;
};

struct u64_option_remedy_u64_option_list_triple {
    struct u64_option first;
    enum remedy second;
    struct u64_option_list third;
};

struct inputs_node_list {
    struct inputs_node *at;
    uint32_t count, room;
};

struct u64_remedy_pair {
    uint64_t first;
    enum remedy second;
};

struct u64_remedy_pair_x3 {
    struct u64_remedy_pair at[3];
};

struct types_checked_ref_sites_ref_pair {
    const struct types_checked *first;
    const struct sites *second;
};

struct termination_input_list {
    struct termination_input *at;
    uint32_t count, room;
};

struct profiled_list {
    struct profiled *at;
    uint32_t count, room;
};

struct theme_entry_list_theme_scope_pair {
    struct theme_entry_list first;
    struct theme_scope second;
};

struct design_option_lower_error_list_pair {
    struct design_option first;
    struct lower_error_list second;
};

struct values_bound_list {
    struct values_bound *at;
    uint32_t count, room;
};

struct bindings_name_list {
    struct bindings_name *at;
    uint32_t count, room;
};

struct bindings_name_option {
    bool some;
    struct bindings_name value;
};

struct bindings_name_slice_slice_map_map {
    struct bindings_name_slice_slice_map_map_entry *at;
    uint32_t count, room;
};

struct expr_rewritten_pair {
    struct expr first;
    struct rewritten second;
};

struct expr_rewritten_pair_option {
    bool some;
    struct expr_rewritten_pair value;
};

struct var_tokens_why_slice_syntax_span_triple {
    struct var_tokens_why first;
    struct slice second;
    struct syntax_span third;
};

struct var_tokens_why_slice_syntax_span_triple_option {
    bool some;
    struct var_tokens_why_slice_syntax_span_triple value;
};

struct var_tokens_found_list {
    struct var_tokens_found *at;
    uint32_t count, room;
};

struct slice_attr_target_pair_list {
    struct slice_attr_target_pair *at;
    uint32_t count, room;
};

struct slice_attr_target_pair {
    struct slice first;
    struct attr_target second;
};

struct style_host_list {
    struct style_host *at;
    uint32_t count, room;
};

struct slice_lower_stale_answer_value_pair_list {
    struct slice_lower_stale_answer_value_pair *at;
    uint32_t count, room;
};

struct slice_lower_stale_answer_value_pair {
    struct slice first;
    struct lower_stale_answer_value second;
};

struct slice_clock_call_list_map {
    struct slice_clock_call_list_map_entry *at;
    uint32_t count, room;
};

struct clock_call_list {
    struct clock_call *at;
    uint32_t count, room;
};

struct ast_action_ref_clock_call_list_pair_list {
    struct ast_action_ref_clock_call_list_pair *at;
    uint32_t count, room;
};

struct ast_action_ref_clock_call_list_pair {
    const struct ast_action *first;
    struct clock_call_list second;
};

struct miswiring_name_ast_node_ref_pair_list {
    struct miswiring_name_ast_node_ref_pair *at;
    uint32_t count, room;
};

struct miswiring_name_ast_node_ref_pair {
    struct miswiring_name first;
    const struct ast_node *second;
};

struct lower_error_syntax_span_list_pair_list {
    struct lower_error_syntax_span_list_pair *at;
    uint32_t count, room;
};

struct lower_error_list_lower_error_syntax_span_list_pair_list_pair {
    struct lower_error_list first;
    struct lower_error_syntax_span_list_pair_list second;
};

struct lower_error_syntax_span_list_pair {
    struct lower_error first;
    struct syntax_span_list second;
};

struct asks_option {
    bool some;
    enum asks value;
};

struct sounds_piece_list {
    struct sounds_piece *at;
    uint32_t count, room;
};

struct says_option {
    bool some;
    struct says value;
};

struct transform_drag_element_list {
    struct transform_drag_element *at;
    uint32_t count, room;
};

struct resolved_attrs_option {
    bool some;
    struct resolved_attrs value;
};

struct warnings_site_list {
    struct warnings_site *at;
    uint32_t count, room;
};

struct slice_option_icons_target_list_pair {
    struct slice_option first;
    struct icons_target_list second;
};

struct state_target_option_bool_pair {
    struct state_target_option first;
    bool second;
};

struct miswiring_name_option {
    bool some;
    struct miswiring_name value;
};

struct miswiring_name_list {
    struct miswiring_name *at;
    uint32_t count, room;
};

struct miswiring_name_list_bool_pair {
    struct miswiring_name_list first;
    bool second;
};

struct number_arm_option {
    bool some;
    struct number_arm value;
};

struct lower_control_roles_rows_list {
    struct lower_control_roles_rows *at;
    uint32_t count, room;
};

struct coverage_kind_u64_pair {
    enum coverage_kind first;
    uint64_t second;
};

struct menu_rows_parent_option_slice_option_pair {
    struct menu_rows_parent_option first;
    struct slice_option second;
};

struct u32_slice_call_pair_shared_pair_set {
    struct u32_slice_call_pair_shared_pair *at;
    uint32_t count, room;
};

struct lower_error_u32_slice_call_pair_shared_pair_set_pair {
    struct lower_error first;
    struct u32_slice_call_pair_shared_pair_set second;
};

struct u32_slice_call_pair_shared_pair {
    uint32_t first;
    struct slice_call_pair *second;
};

struct slice_call_pair {
    struct slice first;
    struct call second;
};

struct syntax_span_u32_slice_call_pair_shared_pair_pair_set {
    struct syntax_span_u32_slice_call_pair_shared_pair_pair *at;
    uint32_t count, room;
};

struct syntax_span_u32_slice_call_pair_shared_pair_pair {
    struct syntax_span first;
    struct u32_slice_call_pair_shared_pair second;
};

struct alert_parts_part_option {
    bool some;
    enum alert_parts_part value;
};

struct ast_node_ref_call_pair {
    const struct ast_node *first;
    struct call second;
};

struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list {
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *at;
    uint32_t count, room;
};

struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair {
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list first;
    struct u8_syntax_span_slice_triple_list second;
};

struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple {
    struct slice first;
    struct slice_lower_stale_answer_value_pair_list second;
    const struct task *third;
};

struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option {
    bool some;
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple value;
};

struct states_folded_option {
    bool some;
    struct states_folded value;
};

struct transform_choice_bool_pair {
    struct transform_choice first;
    bool second;
};

struct transform_test_expr_ref_pair {
    enum transform_test first;
    const struct expr *second;
};

struct transform_test_expr_ref_pair_option {
    bool some;
    struct transform_test_expr_ref_pair value;
};

struct design_theme_origin_pair {
    struct design first;
    struct theme_origin second;
};

struct design_theme_origin_pair_option {
    bool some;
    struct design_theme_origin_pair value;
};

struct render_scope_option {
    bool some;
    struct render_scope value;
};

struct termination_site_size_size_triple {
    struct termination_site first;
    size_t second;
    size_t third;
};

struct site_bound_list_visits_pair {
    struct site_bound_list first;
    struct visits second;
};

struct coverage_option {
    bool some;
    struct coverage value;
};

struct site_bound_list_visits_size_coverage_option_tuple {
    struct site_bound_list first;
    struct visits second;
    size_t third;
    struct coverage_option fourth;
};

struct code_instruction_option {
    bool some;
    struct code_instruction value;
};

struct ast_attr_ref_invocation_pair {
    const struct ast_attr *first;
    struct invocation second;
};

struct ast_attr_ref_invocation_pair_option {
    bool some;
    struct ast_attr_ref_invocation_pair value;
};

struct ast_component_ref_call_ast_node_list_triple {
    const struct ast_component *first;
    struct call second;
    struct ast_node_list third;
};

struct ast_component_ref_call_ast_node_list_triple_option {
    bool some;
    struct ast_component_ref_call_ast_node_list_triple value;
};

struct unit_lower_error_result {
    bool ok;
    union {
        struct lower_error error;
    };
};

struct unit_lower_error_result_option {
    bool some;
    struct unit_lower_error_result value;
};

struct element_step_inside_pair {
    struct element_step first;
    struct inside second;
};

struct slice_fetch_map {
    struct slice_fetch_map_entry *at;
    uint32_t count, room;
};

struct warnings_paints_option {
    bool some;
    enum warnings_paints value;
};

struct origin_state_option {
    bool some;
    struct origin_state value;
};

struct code_state_option {
    bool some;
    struct code_state value;
};

struct size_code_state_pair_list {
    struct size_code_state_pair *at;
    uint32_t count, room;
};

struct size_code_state_pair {
    size_t first;
    struct code_state second;
};

struct evaluation_option {
    bool some;
    struct evaluation value;
};

struct evaluation_bool_pair {
    struct evaluation first;
    bool second;
};

struct origin_origin_option {
    bool some;
    struct origin_origin value;
};

struct ast_node_ref_keyframes_limit_option_pair_list_option {
    bool some;
    struct ast_node_ref_keyframes_limit_option_pair_list value;
};

struct attribute_arms_u8_list_pair {
    struct attribute_arms first;
    struct u8_list second;
};

struct attribute_arms_u8_list_pair_option {
    bool some;
    struct attribute_arms_u8_list_pair value;
};

struct lower_values_value_list_option {
    bool some;
    struct lower_values_value_list value;
};

struct plurals_selector_u16_bool_pair_list_pair {
    struct plurals_selector first;
    struct u16_bool_pair_list second;
};

struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple {
    struct capture_sites first;
    bool second;
    enum profile third;
    bool fourth;
    enum component_tier fifth;
    struct slice_option sixth;
};

struct capture_sites_profile_bool_component_tier_tuple {
    struct capture_sites first;
    enum profile second;
    bool third;
    enum component_tier fourth;
};

struct warnings_stop_ref_slice_pair {
    const struct warnings_stop *first;
    struct slice second;
};

struct warnings_stop_ref_slice_pair_option {
    bool some;
    struct warnings_stop_ref_slice_pair value;
};

struct u64_remedy_pair_list {
    struct u64_remedy_pair *at;
    uint32_t count, room;
};

struct u32_surface_type_list_map_entry {
    uint32_t key;
    struct surface_type_list value;
};

struct slice_event_field_map_entry {
    struct slice key;
    struct event_field value;
};

struct slice_declared_view_map_entry {
    struct slice key;
    struct declared_view value;
};

struct slice_declared_font_map_entry {
    struct slice key;
    struct declared_font value;
};

struct slice_platform_source_list_map_entry {
    struct slice key;
    struct platform_source_list value;
};

struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_entry {
    struct syntax_span_u32_slice_triple key;
    struct lower_text_styles_text_style_option value;
};

struct slice_scoped_property_map_entry {
    struct slice key;
    struct scoped_property value;
};

struct slice_atoms_declared_map_entry {
    struct slice key;
    struct atoms_declared value;
};

struct u32_invocation_map_entry {
    uint32_t key;
    struct invocation value;
};

struct slice_context_key_pair_compiled_def_map_entry {
    struct slice_context_key_pair key;
    struct compiled_def value;
};

struct slice_syntax_span_bool_triple_context_key_map_entry {
    struct slice_syntax_span_bool_triple key;
    struct context_key value;
};

struct slice_parents_pair_parents_map_entry {
    struct slice_parents_pair key;
    struct parents value;
};

struct u32_mappings_map_entry {
    uint32_t key;
    struct mappings value;
};

struct slice_selection_choice_map_entry {
    struct slice key;
    struct selection_choice value;
};

struct slice_syntax_span_context_key_option_slice_option_triple_list_map_entry {
    struct slice key;
    struct syntax_span_context_key_option_slice_option_triple_list value;
};

struct slice_menu_rows_kind_map_entry {
    struct slice key;
    enum menu_rows_kind value;
};

struct size_values_open_map_entry {
    size_t key;
    enum values_open value;
};

struct termination_input_size_map_entry {
    struct termination_input key;
    size_t value;
};

struct bindings_name_bindings_name_set_map_entry {
    struct bindings_name key;
    struct bindings_name_set value;
};

struct bindings_name_bindings_name_list_map_entry {
    struct bindings_name key;
    struct bindings_name_list value;
};

struct bindings_name_ast_attr_map_entry {
    struct bindings_name key;
    struct ast_attr value;
};

struct bindings_name_slice_map_entry {
    struct bindings_name key;
    struct slice value;
};

struct bindings_name_slice_slice_map_map_entry {
    struct bindings_name key;
    struct slice_slice_map value;
};

struct slice_clock_call_list_map_entry {
    struct slice key;
    struct clock_call_list value;
};

struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_entry {
    struct syntax_span key;
    struct lower_error_u32_slice_call_pair_shared_pair_set_pair value;
};

struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_entry {
    struct slice_call_pair *key;
    struct syntax_span_u32_slice_call_pair_shared_pair_pair_set value;
};

struct slice_call_pair_names_unnamed_option_map_entry {
    struct slice_call_pair key;
    struct names_unnamed_option value;
};

struct ast_node_ref_call_pair_names_unnamed_option_map_entry {
    struct ast_node_ref_call_pair key;
    struct names_unnamed_option value;
};

struct slice_param_token_ref_map_entry {
    struct slice key;
    const struct param_token *value;
};

struct termination_input_slice_map_entry {
    struct termination_input key;
    struct slice value;
};

struct u32_u32_pair_cached_map_entry {
    struct u32_u32_pair key;
    struct cached value;
};

struct scope_key_evaluation_termination_input_result_map_entry {
    struct scope_key key;
    struct evaluation_termination_input_result value;
};

struct slice_fetch_map_entry {
    struct slice key;
    struct fetch value;
};

#include "support.h"

// ---- plan/src/collection.rs --------------------------------------------------------------------

// The repeat key of a window over a two-field key, which no two rows share: the first field's
// text with its length and `:` before it, then `:` and the second field's text. The compiler
// emits it and admission compares a window's key with it. `load` pushes part 0 or 1's value and
// answers whether it is text; a part that is not is made text.
bool collection_composite_key_lower_error(struct asm_ *asm_, struct str_id colon, bool (*load)(void *context, struct asm_ *, size_t, bool *out, struct lower_error *error), void *context, struct lower_error *error);
// ---- contract-lower/out/vocab.rs ---

// `attr`'s matched spellings.
extern const struct slice_list ATTR_CANDIDATES;
extern const struct slice_u16_pair_list IMAGE_HINTS;
// Each style row's default, by its kernel field name.
extern const struct slice_slice_pair_list STYLE_DEFAULTS;
// A style row a native host does not draw as written: the row's field, the host, `box` or `svg`
// where the entry is limited to one (else empty), whether it is not drawn at all, and why.
extern const struct slice_slice_slice_bool_slice_tuple_list STYLE_HOSTS;
// ---- contract/lower/src/a11y_merge.rs ----------------------------------------------------------

// Fast check: does `nodes` contain any `a11y-merge` attribute at any depth?
bool a11y_merge_needs_pass(struct ast_node_list nodes);
// Transform all `a11y-merge` attributes in `nodes` in place (post-inlining).
bool a11y_merge_lower_a11y_merge(struct ast_node_list *nodes, struct lower_error_list *error);
// Transform all `a11y-merge` attributes in `nodes` in place, resolving retained `Node::Use` sites
// via precomputed derive-hygienic templates (`LLP 1243.002` D4).
bool a11y_merge_lower_a11y_merge_with_templates(struct ast_node_list *nodes, struct slice_expr_option_map_option templates, struct lower_error_list *error);
// Compute the derive-substituted accessible-text expression template for a pure-display component
// (`LLP 1243.002` D4): returns `Ok(Some(expr))` for text-bearing bodies, `Ok(None)` for silent
// bodies (e.g. decorative `<svg>`), or `Err` when extraction cannot be summarized cleanly (caller
// keeps `a11y-merge` uses of this component inline).
bool a11y_merge_component_template(const struct ast_file *file, const struct ast_component *c, struct expr_option *out, struct lower_error *error);
// Mark passive text/accessible leaves inside a compiled-once component view as
// `aria-hidden="true"` when lowering its `a11y_merged` variant (`LLP 1243.002` D4).
bool a11y_merge_mark_merged_view(struct ast_node_list *nodes, struct syntax_span span, struct lower_error *error);
// Make an element one stop for a screen reader: a group named by the text of its `children`.
// Hosts pass by a box without a role, so an element with another role stays as it is, and so does
// one that its author named or that holds a control.
void a11y_merge_one_stop(struct ast_attr_list *attrs, struct ast_node_list *children, struct syntax_span span);
// A native host offers these details with the merged element, so a screen reader does not reach
// the list as well. The mark is the last attribute, so it also wins over an authored
// `aria-hidden`. A web reader follows `aria-details` to the list. `Some(None)` drops the mark.
struct ast_attr_option_option a11y_merge_details(const struct ast_attr *attr, bool native_scene);
// Extract a merged label expression from `nodes` (returning `Ok(None)` when subtree yields no
// text), marking merged passive leaves `aria-hidden="true"`.
bool a11y_merge_extract_nodes(struct ast_node_list *nodes, struct syntax_span span, struct slice_expr_option_map_option templates, struct expr_option *out, struct lower_error *error);
// `cond ? then : otherwise`, where a missing text is empty.
struct expr a11y_merge_either(struct expr cond, struct expr_option then, struct expr_option otherwise, struct syntax_span span);
bool a11y_merge_extract_match(struct ast_node *node, struct slice_expr_option_map_option templates, struct expr_option *out, struct lower_error *error);
bool a11y_merge_extract_match_arms(struct ast_node *node, struct slice_expr_option_map_option templates, struct expr_option *out, struct lower_error *error);
bool a11y_merge_extract_let(struct ast_node *node, struct slice_expr_option_map_option templates, struct expr_option *out, struct lower_error *error);
bool a11y_merge_extract_use(struct ast_node *node, struct slice_expr_option_map_option templates, struct expr_option *out, struct lower_error *error);
bool a11y_merge_refuse_each(const struct ast_node *node, struct expr_option *out, struct lower_error *error);
// Extract text inside an interactive descendant without hiding it from assistive tech.
bool a11y_merge_extract_nodes_readonly(struct ast_node_list *nodes, struct syntax_span span, struct slice_expr_option_map_option templates, struct expr_option *out, struct lower_error *error);
// Whether an element is exposed to assistive tech statically or under a `display` / `aria-hidden`
// expression; conditional expressions are true when the element is visible.
struct a11y_visibility a11y_merge_a11y_visibility(struct ast_attr_list attrs);
// A component's argument keeps its parameter's type around the value.
const struct expr *a11y_merge_untyped(const struct expr *value);
// Hide an element whose text another element's label carries. An expression would show it again,
// and a screen reader would read the text twice. The expression stays where it also hides or
// shows something a person presses.
void a11y_merge_mark_aria_hidden(struct ast_attr_list *attrs, struct ast_node_list children, struct syntax_span span);
struct expr a11y_merge_as_string_expr(const struct expr *e, struct syntax_span span);
// Join non-empty segments with `", "`, eliding separators around dynamically empty branches
// (`P1`).
struct expr_option a11y_merge_join_parts(struct expr_list parts, struct syntax_span span);
struct expr a11y_merge_join_two(struct expr left, struct expr right, struct slice separator, struct syntax_span span);
// ---- contract/lower/src/access_actions.rs ------------------------------------------------------

extern const struct access_actions_names ACCESS_ACTIONS_ACTIONS;
// Check every `aria-actions`, `aria-details` and `list` in the expanded view. An id that several
// component instances use is qualified by its instance.
bool access_actions_check(struct ast_node_list view, struct hint_ids *ids, struct access_actions_uses *out, struct lower_error *error);
// Whether the attribute names the suggestions of an `input`. A module's `list` is its own.
bool access_actions_suggests(struct slice tag, const struct ast_attr *a);
// Two arms of one condition never show together.
bool access_actions_exclusive(struct access_actions_branch_list a, struct access_actions_branch_list b);
// ---- contract/lower/src/action_bodies.rs -------------------------------------------------------

struct u32_mut_list action_bodies_targets(struct plan *plan);
void action_bodies_event_readers(struct plan *plan, struct sites *sites);
// Keep all named root actions and all frame declarations. Only the lifted rows between them are
// private to the expanded view.
void action_bodies_prune(struct plan *plan, struct sites *sites, struct u32_list instances);
void action_bodies_renumber_syntax_span(struct u32_size_pair_syntax_span_map *calls, struct u32_option_list ids);
void action_bodies_renumber_syntax_span_syntax_span_list_pair(struct u32_size_pair_syntax_span_syntax_span_list_pair_map *calls, struct u32_option_list ids);
void action_bodies_compact(struct plan *plan, struct u32_option_list ids);
// ---- contract/lower/src/alert_parts.rs ---------------------------------------------------------

// Whether `name` lays out a box's children: written on the dialog, the grouping would change what
// it means.
bool alert_parts_lays_out_children(struct slice name);
// `alertPart` is the compiler's: an author's would claim a part the shape does not prove.
bool alert_parts_check_authored(struct ast_attr_list attrs, struct lower_error *error);
// The children of an alert-shaped `dialog` grouped into its parts, or `None` to keep them as
// written: when it is no alert, its author lays it out, or its rows are not texts, then inputs (a
// prompt field and a suppression checkbox), then buttons, each `if`, `for` or `match` holding
// rows of one part. Its title is its `aria-label`, else its first row
// (`exact_kernel_style::confirmation::alert_text`, which leaves out an empty one), so the title
// must be literal words, not blank: a label, or a `text` outside control flow.
struct ast_node_list_option lower_lowerer_alert_parts(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, bool alert, struct syntax_span span, uint32_t instance);
// The part every row `node` is or produces belongs in; `None` when they differ, it produces none,
// or one is laid out by its author.
struct alert_parts_part_option lower_lowerer_part(struct lower_lowerer *self, const struct ast_node *node);
// An attribute the compiler writes, which no author did.
struct ast_attr alert_parts_implied(struct slice name, struct slice value, struct syntax_span span);
// ---- contract/lower/src/anatomy.rs -------------------------------------------------------------

// The row groups a part may take (LLP 1139 D2's table), by name.
extern const struct slice_list GROUPS;
// Whether group `group` holds row `id`; `control`'s rows are the control's (`control_rows`).
bool anatomy_holds(struct slice group, enum generated_style_id id);
// The rows a native control's part takes (the `control` group, LLP 1139 D2, D6): its accent, and
// on a native `button` the rows a native button's box carries (`controls::NATIVE_ROWS`).
bool anatomy_control_rows(bool button, enum generated_style_id id);
// Whether a part's element is a native control (LLP 1139 D6): an `input` of any type, a
// `textarea`, a `select`, a `progress`, or a `button` that says so (`appearance="auto"`) or is
// named for the `control` group. Any other button is the authored pressable D9's exception keeps
// (the Post button), which takes the other groups.
bool anatomy_native(struct slice tag, struct ast_attr_ref_list rows, bool control);
// The attributes of `class` (its rows) that reach the node: those whose longhands the node's own
// attributes don't all set in the same state layer (`class::rows`' rule, by longhand: a node's
// `margin` overrides a class's `margin-top`).
struct ast_attr_ref_list anatomy_surviving(struct ast_attr_list class, struct ast_attr_list own);
// A button's `appearance`, the last its rows say.
struct slice_option anatomy_appearance(struct ast_attr_ref_list rows);
// Whether a part's name is a lower-case word (LLP 1139 D2).
bool anatomy_word(struct slice name);
// The element of `nodes` written at `span`, at any depth: its tag, its attributes and its
// children.
struct slice_ast_attr_list_ast_node_list_triple_option anatomy_element(struct ast_node_list nodes, struct syntax_span span);
// Every element's span in `nodes`, at any depth (a fill this view passes to a component it uses
// among them: it writes them).
void anatomy_element_spans(struct ast_node_list nodes, struct syntax_span_list *out);
// The styles a node's `class` names: one, or each arm of a choice.
struct slice_syntax_span_pair_list anatomy_classes(struct ast_attr_list attrs);
// The style rows an attribute writes, a state part's as its row's (`:disabled background-color`
// is `background-color`'s).
struct generated_style_id_list anatomy_rows_of(const struct ast_attr *a);
// Each refusal of `c`'s anatomy, its styles found in `file`.
struct lower_error_list anatomy_check(const struct ast_component *c, const struct ast_file *file);
struct slice anatomy_names(struct part_decl_list parts);
// What part `decl`'s node, marked by `m`, is refused for: a class row outside its groups, or a
// native control's part out of the `control` group's rules. A native button's part is asked again
// by lowering, which knows when the platform's button is demoted (`Lowerer::check_anatomy`).
struct lower_error_list anatomy_rows(const struct ast_component *c, const struct ast_file *file, const struct part_decl *decl, const struct mark *m);
// Each line of the design's `params` block a library's names refuse (LLP 1139 D8), with its line
// and column: one naming a param under a library package that has none (not warned of, as an
// app's own is), and a library component's param by its short name.
struct u32_u32_lower_error_triple_list anatomy_param_lines(const struct design *design, struct param_token_list params, struct slice_list identities, const struct ast_file *file);
// The design's `params` lines naming no param of the app (`forma-param-unknown`, a warning), less
// those a library's names refuse (`param_lines`), never both.
struct lower_error_list anatomy_unknown_params(const struct design *design, struct param_token_list params, const struct ast_file *file, uint32_t source_id);
// Each host read in a component of a library package (LLP 1139 D6).
struct lower_error_list anatomy_platform(const struct ast_file *file);
// Every component's anatomy, checked (`check`); and each native button's `control` part noted,
// which lowering refuses where it draws the button as a bare box (a row's value, `align-items:
// stretch` or `display: block`, a transition, the button's context), as it decides for that
// instance (`Lowerer::bare_control`).
void lower_lowerer_check_anatomy(struct lower_lowerer *self, const struct ast_file *file);
// A native button's `control` part that lowering, deciding at `node`, draws as a bare box
// (`reason`): refused (LLP 1139 D6). A `button` part as lowering decides it at `node` (`native`,
// or a bare box for `reason`): a `control` part drawn as a bare box, or any other part the
// platform draws as its own button, refused (LLP 1139 D6: the native button's part is the
// `control` group's alone, and a library control is refused where an app's button would be
// demoted).
void lower_lowerer_button_part(struct lower_lowerer *self, struct syntax_span node, bool native, struct slice_option reason);
// The names `e` reads inside a `?:` or a `match` (`inside`, once one is entered), but those bound
// there: a `match` arm's, an arrow's, a `let`'s.
void anatomy_reads(const struct expr *e, struct slice_list *bound, bool inside, struct slice_list *out);
// ---- contract/lower/src/anatomy/library.rs -----------------------------------------------------

// The keywords D1 lets a library write: no length or colour.
extern const struct slice_list LIBRARY_KEYWORDS;
// The functions a knob's value may compute with, over knobs.
extern const struct slice_list LIBRARY_FUNCTIONS;
// Whether `text` names a knob (D1): a token (a param's among them, which the rows name by its
// token), a role, a base name, the kernel's named length (`-exact-hairline`); a `color-mix`,
// `light-dark` or `calc`-family function whose every length and colour is one; or is the zero
// length or a keyword every library may write.
bool library_named(struct lower_cx *cx, struct slice text);
// The zero length, `0` or `0px` however written (`0.0`, as a split side is the number 0).
bool library_zero(struct slice t);
// For a function of `FUNCTIONS`, whether it is over knobs: each argument word a knob, a number or
// percentage (a factor or a mix's share, no length), an operator, a parenthesized group of those,
// or a word of the mix's syntax; and one knob at least (`calc(50%)` is a literal).
struct bool_option library_computed(struct lower_cx *cx, struct slice t);
// For a function of `FUNCTIONS`, `over` its arguments: a nested one needs no knob of its own
// (`calc(space.md * calc(1 + 2))`).
struct bool_bool_pair_option library_function(struct lower_cx *cx, struct slice t);
// Whether `args` are all a function over knobs takes, and whether one is a knob (`computed`). A
// percentage is a colour mix's share (`mix`); in `calc` and its kin it is a length, a literal.
struct bool_bool_pair library_over(struct lower_cx *cx, struct slice args, bool mix);
// The literal a knob row's value writes, each leaf of a `?:`, `match` or `let` (a computation is
// data, no literal).
struct slice_list library_literals(struct lower_cx *cx, const struct expr *value);
// Each literal knob of library component `c` (`lower-library-literal`): a spacing, corner or
// colour row of its view or of a style its view applies, and a param default, that names no
// token, role or base name.
struct lower_error_list library_literal(struct lower_cx *cx, const struct ast_component *c, const struct ast_file *file);
// Visit each element of `nodes`' attributes, at any depth (a slot fill's too: the component
// writes it).
void library_elements(struct ast_node_list nodes, void (*f)(void *context, struct ast_attr_list), void *context);
// Each name under `ns.` a style row of `file` writes, a style's or an element's (a text's words
// are no row), with its literal's span.
struct slice_syntax_span_pair_list library_rows_naming(const struct ast_file *file, struct slice ns);
// Each text `e` writes as a row value, with what names no token blanked (`unquoted`, its quote
// carried from the text before: `open`), and whether text beside it may glue onto its first and
// last word (a hole, or a side of a `+`, that may end or start with a word's character): a
// string; a template's texts and its holes' own; a `+`'s sides; a choice's every leaf. The quote
// open after it.
struct scalar_option library_written(const struct expr *e, bool left, bool right, struct scalar_option open, struct slice_bool_bool_triple_list *out);
// Whether `e` may start (`start`) or end with a word's character, an empty one as what is
// `beyond` it does: a computed value may.
bool library_glues(const struct expr *e, bool start, bool beyond);
bool library_part_glues(const struct template_part *p, bool start, bool beyond);
// `crate::theme::scan::words` with each word's byte offset.
struct size_slice_pair_list library_word_spans(struct slice text);
// A template's text when no value fills it.
struct slice_option library_whole(const struct expr *e);
// `text` with what names no token blanked: a quoted string (a family name, `'cards.custom'`), a
// `url(…)`, and a `#` fragment or colour; `open`, the quote or `url(` still open from the text
// before it. The one still open after it.
struct slice_scalar_option_pair library_unquoted(struct slice text, struct scalar_option open);
// The roles a control is drawn for (D6).
extern const struct slice_list LIBRARY_ROLES;
// An attribute's literal text.
struct slice_option library_text(struct ast_attr_list attrs, struct slice name);
// The texts attribute `name` may be: each string or hole-free template leaf of a `?:`, `match` or
// `let`; `None` when it has none.
struct slice_list_option library_leaf_texts(struct ast_attr_list attrs, struct slice name);
bool library_has(struct ast_attr_list attrs, struct slice name);
// The controls of library component `c` (`lower-library-control`, D6).
struct controls library_control(const struct ast_component *c, struct types_ty_list types);
// The bool props and derives a pressable's look may show as a state a person needs said: a button
// whose look reads one must say it aloud (`walk_buttons`). Others (a size, an ink) are
// presentation.
extern const struct slice_list LIBRARY_STATES;
// `names` and every name a derive among them reads, transitively.
void buttons_expand(const struct buttons *self, struct slice_list *names);
// The names `e` reads as a look: inside a `?:` or `match`, or inside one a derive it names holds
// (`opacity=fade` where `derive fade = (selected ? 1 : 0.5)`), a derive read inside one adding
// all it reads. A derive reads in its declaration's scope, which `bound` doesn't reach.
void buttons_look_names(const struct buttons *self, const struct expr *e, struct slice_list *bound, struct slice_list *out, struct slice_list *seen);
// Whether `e` reads `state`, itself or through a derive, where a binding in `bound` doesn't hide
// it.
bool buttons_mentions(const struct buttons *self, const struct expr *e, struct slice state, struct slice_list bound);
void library_check_button(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, const struct buttons *cx, struct slice_list bound, struct syntax_span span, struct lower_error_list *out);
// The names read inside a `?:` or `match` by `attrs` (but those saying things aloud, its handlers
// and its names) and everything under `children`, a used component's arguments included, but
// those `bound` (and a `for` or `match` within) hides.
void library_looks(struct ast_attr_list attrs, struct ast_node_list children, const struct buttons *cx, struct slice_list *bound, struct slice_list *out);
void library_walk_controls(struct ast_node_list nodes, struct slice comp, struct controls *out);
// ---- contract/lower/src/anatomy/platform.rs ----------------------------------------------------

// The host sources a library may not read (D6).
extern const struct slice_list PLATFORM_HOST;
// A package can supply an inject through a slot even when the app writes both uses. A named fill
// keeps the caller's providers.
struct slice_platform_source_list_map platform_callers(const struct ast_file *file, struct ast_component_ref_bool_pair_list components);
// Trace providers across packages. Only library components (marked true) can emit a
// `lower-library-platform` diagnostic.
struct lower_error_list platform_check(const struct ast_file *file, struct ast_component_ref_bool_pair_list components);
// Walk all of `c`'s expressions with `held` the names holding the viewport, each action's tainted
// parameters `params` added to its own.
void platform_visit(const struct scan *scan, const struct ast_component *c, struct slice_list held, struct slice_size_pair_list params, struct platform_found *f);
// The names in component `i` (`c`) that hold the viewport: its `exactViewport` resources, its
// injects in `injected`, and, to a fixed point, a derive or state whose value is one, a state an
// action assigns one, an action's parameter a call passes one (kept per action).
struct slice_list_slice_size_pair_list_pair platform_held(const struct scan *scan, const struct ast_component *c, struct size_slice_pair_list injected, size_t i);
// Whether inject `name` of component `i` holds the viewport: its nearest provider in a package,
// on any path a use of it takes, provides one. Only the writer's view can relay an ambient
// binding through a fill.
bool platform_provided(const struct scan *scan, struct ast_component_ref_bool_pair_list components, struct slice_list_slice_size_pair_list_pair_list helds, struct slice_platform_source_list_map callers, size_t i, struct slice name);
// Every `fn`'s `Summary`, to a fixed point.
struct platform_summary_list platform_summaries(const struct ast_file *file);
// Whether `e`'s value may be the viewport a name of `held` holds.
bool scan_viewport(const struct scan *self, const struct expr *e, struct slice_list held);
// `held` with `name` holding the viewport (`yes`) or shadowed.
struct slice_list platform_bound(struct slice_list held, struct slice name, bool yes);
struct slice_list platform_without(struct slice_list held, struct slice name);
void platform_cx_nodes(struct platform_cx *self, struct ast_node_list nodes, struct slice_list held);
// Each read in `e`, each name bound in its own scope.
void platform_cx_expr(struct platform_cx *self, const struct expr *e, struct slice_list held);
// Each read in an action's statements, a `let` held for the statements after it in its block; an
// inlined call's own body left out when it is a prop's or an inject's (its writer's).
void platform_cx_stmts(struct platform_cx *self, struct stmt_list body, struct slice_list held);
// ---- contract/lower/src/anatomy/slot.rs --------------------------------------------------------

// The rows of a chain node the deny-list reads, as authored.
extern const struct slice_list SLOT_ROWS;
// The attributes the deny-list reads.
extern const struct slice_list ATTRS;
// A value no literal says (a computation): what `denied` refuses.
#define SLOT_UNFOLDED TEXT("?")
// The keywords a length or number row may say that are no zero.
extern const struct slice_list SLOT_KEYWORDS;
// A length's or number's value, `0px` or `0.5` or `0%`: its number, the unit one CSS writes
// (letters or `%`, never an exponent's `e`); `None` for any other text.
struct f64_option slot_number(struct slice text);
// A length's number, a math function's folded by the kernel's `calc()`; `None` when the text is
// neither (a keyword, a token's name, a percentage inside a function, which only layout
// resolves).
struct f64_option slot_length(struct slice text);
// Why `value` on chain row `row` (a deny-list row, `font`, `transform`, or one of its attributes)
// hides the slot's fill, or why the check can't tell (`UNFOLDED`, a text it can't read); `None`
// when it doesn't (LLP 1139 D4). The whole rule: the compiler's and the server's.
struct slice_option slot_denied(struct slice row, struct slice value);
// Where the component places `children`, refused unless once and unconditionally
// (`lower-anatomy-slot-placement`); with the chain, each element from the view's root down to the
// one holding it.
struct ast_node_ref_list_option slot_placement(const struct ast_component *c, struct lower_error_list *out);
// Whether a tag draws SVG, where `transform` is the element's own (a box's is refused already,
// `lower-attr-tag`).
bool slot_is_svg(struct slice tag);
// Each refusal of `c`'s slot (LLP 1139 D4): its placement, then each chain node's rows, every
// value `denied` asked: a token's every value over the tuples, a base name's in every column of
// the scale (`fold`).
struct lower_error_list slot_check(const struct ast_component *c, const struct ast_file *file, struct slice_list_option (*fold)(void *context, struct slice), void *context);
// ---- contract/lower/src/asserts.rs -------------------------------------------------------------

// Compile every top-level pure `assert` in `checked.file` into a throwaway `Plan`. Returns
// `Ok(None)` immediately with zero allocations when the file declares no `assert` blocks (`P9`).
bool asserts_compile_assert_plan(const struct types_checked *checked, struct plan_assert_item_list_pair_option *out, struct lower_error_list *error);
// Compile every pure `pages=<expr>` route attribute in `checked.file` into a throwaway `Plan` for
// canonical `exact-core-eval` evaluation (`LLP 1235` D1). Returns `Ok(None)` immediately with
// zero allocations when no route uses pure `pages=`.
bool asserts_compile_route_pages_plan(const struct types_checked *checked, struct plan_route_pages_item_list_pair_option *out, struct lower_error_list *error);
// ---- contract/lower/src/atoms.rs ---------------------------------------------------------------

// Where a node declares its `atoms`. Readers require Markdown. An editor can also recognize
// tokens in plain text.
bool atoms_check_field(struct slice tag, struct ast_attr_list attrs, struct syntax_span_option *out, struct lower_error *error);
// A URL scheme with its colon, by RFC 3986 §3.1.
bool atoms_scheme(struct slice text);
bool lower_lowerer_declare_atoms(struct lower_lowerer *self, const struct ast_file *file, struct lower_error *error);
// `atoms="a b"`: the named kinds' table (`atoms`) and paint (`atomStyles`), each name resolved as
// the field's file sees it.
bool lower_lowerer_bind_atoms(struct lower_lowerer *self, const struct ast_attr *attr, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
// `atomFaces=list`: the app's `AtomFace` records.
bool lower_lowerer_bind_atom_faces(struct lower_lowerer *self, const struct ast_attr *attr, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
// ---- contract/lower/src/atoms/style.rs ---------------------------------------------------------

// A length in px: `0`, or a number and `px`.
struct f64_option style_px(struct slice text);
// A shorthand's words, a function's arguments kept with it (`2px solid light-dark(#a, #b)` is
// three).
struct slice_list style_words(struct slice text);
bool style_refuse(struct slice name, const struct ast_attr *attr, struct slice why, struct lower_error *error);
struct json_list *atom_style_rows(struct atom_style *self, struct slice state);
// The measured part, into the kind's table row: `padding`, a CSS length on each inline side,
// `iconSize` and `gap`, CSS lengths, the icon's side and the space after it, and `border`, its
// width in px on every side.
bool atom_style_finish(const struct atom_style *self, struct slice name, struct json *row, struct lower_error *error);
// One style row of `atom name`, its own or a state's.
bool lower_lowerer_atom_style_row(struct lower_lowerer *self, struct slice name, const struct ast_attr *attr, struct atom_style *style, struct lower_error *error);
// ---- contract/lower/src/attrs.rs ---------------------------------------------------------------

// Compile a positional `PropId` expression into `Code`, emitting `Stdlib::ToString` when
// `PropId::Text` receives a `Ty::Number` (`LLP 1259.001`).
bool attrs_compile_positional_prop(struct lower_lowerer *l, struct slice tag, const struct expr *expr, enum generated_prop_id prop, const struct types_scope *scope, uint16_t locals, struct plan_code *out, struct lower_error *error);
struct expr_expr_pair_option attrs_lift_geometry(const struct ast_attr *a);
bool attrs_result_arms(struct expr *value, bool (*rewrite)(void *context, struct expr *, struct lower_error *error), void *context, struct lower_error *error);
const struct expr *attrs_style_fallback(const struct expr *value);
// Whether an author writes this element as a button in every state, so that no other role gives
// it a value of its own.
bool attrs_is_button(struct slice tag, struct ast_attr_list attrs);
// The paths that `files` can hold, as far as the source says them.
void attrs_drag_paths(const struct expr *files, struct drag_path_list *found);
bool lower_lowerer_encode_drag_list(struct lower_lowerer *self, struct slice field, struct syntax_span span, const struct types_ty *ty, struct asm_ *asm_, uint16_t *depth, struct lower_error *error);
// The names travel as one text, each encoded and with a line of its own.
bool lower_lowerer_input_labels(struct lower_lowerer *self, struct slice tag, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct plan_code *out, struct lower_error *error);
bool lower_lowerer_bind_transfer(struct lower_lowerer *self, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
bool lower_lowerer_attr(struct lower_lowerer *self, struct slice tag, struct slice_option control, struct ast_attr_ref_ast_attr_list_pair arg3, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct event_kind_u32_plan_code_list_triple_list *handlers, struct u32_option *surface, struct u32_option surface_instance, struct font_use_list font, struct lower_error *error);
bool attrs_check_owner_clearance(struct ast_attr_list expanded, struct lower_error *error);
bool attrs_check_layout_pan(struct ast_attr_list attrs, struct lower_error *error);
// ---- contract/lower/src/bar_words.rs -----------------------------------------------------------

#define NEEDS_ROLE TEXT("`-exact-fallback-title` stands in for the words of a system toolbar button, so it needs an `-exact-button-role` beside it. Give any other button a title: `button \"Done\"`")
// The attributes and children of a header button as this target shows it. With a title of its own
// or a fallback title, the button is an ordinary one where the platform has no system toolbar
// buttons. Without either, the role stays and the target refuses it.
bool lower_lowerer_bar_words(struct lower_lowerer *self, struct slice_slice_option_pair arg1, struct ast_attr_list attrs, struct ast_node_list children, const struct types_scope *scope, struct syntax_span_u32_pair arg5, struct ast_attr_list_ast_node_list_pair_option *out, struct lower_error *error);
// ---- contract/lower/src/box_transform.rs -------------------------------------------------------

// The rows, in the order CSS applies them.
extern const struct slice_list BOX_TRANSFORM_ROWS;
// The most functions one list takes on a box.
enum : size_t { MAX = 8 };
// A box's `transform` attribute rewritten as its rows or as one checked list, `None` when the
// element has none or is an SVG element (which reads SVG's grammar too). `in_svg` says the
// element is inside an `svg`, and `animated` that one of its animations sets `transform`.
bool box_transform_lower(struct slice tag, bool in_svg, struct ast_attr_list attrs, bool animated, struct ast_attr_list_option *out, struct lower_error *error);
// Whether a literal `transition` names `property`.
bool box_transform_transitions(struct ast_attr_list attrs, struct transition_property property);
// Whether the element's `animation` or `-exact-exit-animation` names keyframes that set
// `transform`.
bool lower_lowerer_animates_transform(struct lower_lowerer *self, struct ast_attr_list attrs);
// Record that the keyframes `name` set `transform` to `lists`, if any.
void lower_lowerer_note_keyframes(struct lower_lowerer *self, struct slice name, struct slice_syntax_span_pair_list lists);
// Record a box's checked `transform`.
void lower_lowerer_note_transform(struct lower_lowerer *self, const struct expr *value, struct syntax_span span);
// The value with each literal in CSS's grammar, and those literals' lists in `lists`; a string
// the compiler cannot read is the refusal's clause.
bool box_transform_list(const struct expr *value, struct transform_list_list *lists, struct expr *out, struct slice *error);
// A keyframe's value for `name`, and why it is refused: a `transform` is read as a box's list,
// and any other property's value is left as it is.
struct slice_slice_option_pair box_transform_keyframe(struct slice name, struct slice value);
// A literal list in CSS's grammar, or the clause its refusal ends with.
bool box_transform_css(struct slice text, struct slice *out, struct slice *error);
bool box_transform_is_number(struct slice text);
// The value's three rows, `none` for one its literal does not set. A choice between literals is
// the same choice per row, with `none` on a side that lacks it, as a class choice's rows are
// (`class::rows`); a string the compiler cannot read, or a list that is not the rows, is an
// error.
bool box_transform_split(const struct expr *value, struct expr_x3 *out, struct slice *error);
// Rotation pairs the angle and axis in one string choice (LLP 1172.012). CSS `none` clears both
// without establishing a stacking context. Omit the pair entirely when neither arm rotates.
struct expr_x3 box_transform_choices(struct expr_x3 left, struct expr_x3 right, struct syntax_span span, struct expr (*build)(void *context, struct expr *, struct expr *), void *context);
// A literal's rows: `none` sets none; otherwise each function is its row, in the rows' order,
// once.
bool box_transform_literal(struct slice text, struct syntax_span span, struct expr_x3 *out, struct slice *error);
// Visit each function of a list as its name and the text of its arguments.
bool box_transform_each(struct slice text, bool (*visit)(void *context, struct slice, struct slice, struct slice *error), void *context, struct slice *error);
// A function's arguments. Commas separate them, and an empty one or one that holds white space
// leaves none: `translateX(10px 5px)` would move the box on both axes if it reached the row,
// which separates values with spaces.
struct slice_list box_transform_arguments(struct slice text);
// A scale factor: a number, or a percentage of one.
bool box_transform_factor(struct slice a, double *out, struct slice *error);
// The `scale` row's value: a number when one factor sets both axes.
struct expr box_transform_factors(double x, double y, struct syntax_span span);
// A function as its row's index and value. The row's own parser reads a length or an angle when
// the row lowers. Factors are read here, since a function separates them with a comma and the
// `scale` row with a space.
bool box_transform_function(struct slice name, struct slice text, struct syntax_span span, struct size_expr_pair *out, struct slice *error);
// ---- contract/lower/src/bundled.rs -------------------------------------------------------------

// Literal bundled paths, and SVG image files checked by the native parser (LLP 1011.001 D5), once
// per place written.
struct lower_error_list_lower_error_list_pair bundled_check(struct ast_node_list view, struct slice root, bool native, struct lower_reads *reads);
// Collect complete paths without enumerating the app's files.
struct svg_images svg_images_collect(const struct ast_file *file);
struct slice_option bundled_literal(const struct expr *expr);
struct expr_list lower_bundled_scope_list(const struct lower_bundled_scope *self, const struct expr *value);
struct expr_list lower_bundled_scope_at(const struct lower_bundled_scope *self, const struct expr *subject);
void lower_bundled_scope_nodes(struct lower_bundled_scope *self, struct ast_node_list nodes, void (*visit)(void *context, const struct expr *, bool), void *context);
// A condition or match subject can mention a file without displaying it.
void lower_bundled_scope_results(struct lower_bundled_scope *self, const struct expr *e, bool direct, void (*visit)(void *context, const struct expr *, bool), void *context);
void bundled_sources(struct ast_node_list view, void (*visit)(void *context, struct slice, struct slice, struct syntax_span), void *context);
#define BUNDLED_MARKER TEXT("marker image")
struct slice_option bundled_extension(struct slice source);
void bundled_media(const struct ast_node *node, void (*source)(void *context, struct slice, const struct expr *), void *context);
bool bundled_raster(struct u8_list bytes);
// The literal strings `e` can be: a string, a template of literals, either arm of a choice.
void bundled_literals(const struct expr *e, void (*visit)(void *context, struct slice, struct syntax_span), void *context);
// The refusal for one literal source, when it is a relative file path whose first folder is not
// one the build bundles.
struct lower_error_option bundled_refusal(struct slice what, struct slice source, struct syntax_span span);
// A relative file path (it has a folder or an extension) that leaves the app or starts outside
// `BUNDLED`. A scheme (`https:`, `symbol:`, `data:`, a package's), a host path (`/…`) and a bare
// word are not. Folders are `/`-separated on every host, as for fonts and sounds
// (`exact_plan::is_portable_asset_path`), so a backslash is outside.
bool bundled_is_outside(struct slice source);
// ---- contract/lower/src/bundled/points.rs ------------------------------------------------------

#define POINTS_SOURCE TEXT("map-points source")
#define COLOR TEXT("map-points color")
// What a host would refuse of a literal, which the build can already see.
struct lower_error_option points_refusal(struct slice what, struct slice root, struct slice value, struct syntax_span span);
bool points_is_color(struct slice text);
// The IDs of the points in a GeoJSON file. The web and Android read it by the same rules, which
// `modules/packages/maps/tests/points.json` lists.
bool points_read(struct slice text, struct slice_set *out, struct slice *error);
// ---- contract/lower/src/button_spinner.rs ------------------------------------------------------

// Whether a button asks for the platform's look. A button that leaves its look to the compiler
// keeps a `progress` as a box of its own in a custom button.
bool button_spinner_takes_spinner(struct ast_attr_ref_list attrs);
// A native button's children with each `progress` as the image that iOS and macOS replace with
// the system's spinner. Its words follow the source, so the button keeps its own name.
bool button_spinner_spinner_as_image(struct ast_node_list children, struct ast_node_list_option *out, struct lower_error *error);
// A native button's children for a browser, whose own indeterminate `progress` is a bar ten times
// as wide as a symbol.
struct ast_node_list_option button_spinner_narrow_progress(struct ast_node_list children);
// Whether iOS shows the buttons of this row as its bottom toolbar.
bool button_spinner_bottom_toolbar(const struct ast_node *node);
bool button_spinner_is_progress(const struct ast_node *node);
bool button_spinner_replace(struct ast_node *node, struct lower_error *error);
// ---- contract/lower/src/buttons.rs -------------------------------------------------------------

// The control's tint, which the platform applies to its own button (LLP 1104 D3's table:
// `tintColor`), so it preserves no authored appearance.
bool buttons_tint(enum generated_style_id id);
// Each button that leaves its look to the compiler.
struct ast_node_ref_list buttons_undecided(struct ast_node_list view);
// The shared components that a page can expand instead.
struct slice_set lower_lowerer_expandable(struct lower_lowerer *self, const struct components_admit_prepared *prepared, const struct expanded *full);
// Those that hold a button whose look one of their calls changes. A text or a label that is blank
// there, or an arm that it settles, can decide between the platform's button and a box, and a
// shared body draws one of them. Those that change only because a call is inside a `canvas` come
// second, whether or not they are in `kept`.
struct slice_set_slice_set_pair lower_lowerer_drawn_apart(struct lower_lowerer *self, const struct components_admit_prepared *prepared, const struct expanded *full, struct slice_set kept);
// Where a button is written, whether it is the platform's there or in a `canvas` (`None` if it is
// refused), and its instance.
struct syntax_span_bool_option_u32_triple lower_lowerer_look(struct lower_lowerer *self, const struct ast_node *button, bool canvas);
// Decide from authored class-then-own rows, before any grouped-list UA sheet. A sheet is not
// author CSS and cannot disable native appearance.
bool lower_lowerer_button_appearance(struct lower_lowerer *self, struct slice tag, struct ast_attr_list class, struct ast_attr_list own, struct ast_node_list children, struct slice_option context, struct syntax_span span, struct button_site_option *out, struct lower_error *error);
bool lower_lowerer_styled_button_face(struct lower_lowerer *self, struct ast_node_list nodes, bool *out, struct lower_error *error);
// Record a native button that can show a second `text` under the first. A menu's row and an
// alert's action have their own rules for it.
bool lower_lowerer_subtitle_site(struct lower_lowerer *self, struct ast_attr_list class, struct ast_attr_list own, struct ast_node_list children, struct lower_error *error);
// `-exact-sizing-titles`, the titles the native button around this caption can show. The caption
// carries them, one to a line, as the width candidates a live time also has, so each is measured
// as it is. A caption in a branch reads them from there. A blank first title says that the
// button's size and titles are not all written out, so captured metrics may cover only some of
// its states.
bool lower_lowerer_sizing_titles(struct lower_lowerer *self, const struct types_scope *scope, uint16_t locals, struct plan_code_option *out, struct lower_error *error);
// Whether each caption at `node` stands in the button or in an `if` there. No name is bound on
// the way, so the button's list means the same in the caption's scope.
bool buttons_plain_caption(const struct ast_node *node);
// Whether a button's size and captions are written out, each side of a choice included.
bool buttons_known_face(struct ast_attr_list attrs, struct ast_node_list children);
// The literal value of `name` among `attrs`, the last written.
struct slice_option buttons_literal(struct ast_attr_list attrs, struct slice name);
// The `appearance: none` a `role="radiogroup"` takes when one of its radios paints itself,
// decided here once, as LLP 1104 D2 decides a button: a radio whose class or own rows write a
// background, border or radius on any arm (CSS UI 4 §7.2.1's disabling rows) makes the group the
// author's drawn control on every host, never the platform's segmented one (LLP 1115: what the
// author writes wins). None when the group says its own `appearance` or no radio paints.
bool lower_lowerer_painted_radio_group(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_attr_list class, struct ast_node_list children, struct syntax_span span, struct ast_attr_option *out, struct lower_error *error);
// A `buttonStyle` on a bare button: the edit that keeps the native button, when there is one,
// then the edit that makes the custom face knowingly custom, then why it is bare. A custom face
// takes no `-exact-sizing-titles` either.
struct slice buttons_button_style_edit(const struct bare *kind, struct slice reason, bool titles);
// ---- contract/lower/src/cells.rs ---------------------------------------------------------------

struct slice_option_option cells_literal(struct ast_attr_list attrs, struct slice name);
// Whether any node a list holds directly, through the regions that only choose or repeat (`for`,
// `if`, `match`), is a `section`.
bool cells_sectioned(struct ast_node_list children);
// Whether `tag`'s rows are cells: the rule above, read from the element's attributes as its
// classes expanded them and from its children as the inliner left them. `grouped` is
// `grouped::style`'s answer.
bool cells_rows(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, bool grouped);
// Whether a child of `tag` can be a card with a `delete=` (`swipe_rows::card`): a box, or a list
// of its author's own drawing, that runs down the page.
bool cells_cards(struct slice tag, struct ast_attr_list attrs);
// ---- contract/lower/src/child_looks.rs ---------------------------------------------------------

// The attributes whose words are never the name of an element, but for the `id` itself.
extern const struct slice_list CHILD_LOOKS_WORDS;
// Whether something in the app may refer to an element as `name`: a string that is the name, has
// it among other names, or ends with it as a fragment. Text that is shown refers to nothing.
bool child_looks_said(const struct ast_file *file, struct slice name);
// Refuse a row that the element's state cannot give a child.
bool child_looks_check(struct ast_attr_list rows, struct state_target_option target, struct lower_error *error);
// The rows of `:active`, each with its place.
struct syntax_span_slice_pair_list child_looks_pressed(struct ast_attr_list rows);
bool naming_names(const struct naming *self, struct u32_option_u32_pair instance, struct slice id);
// Take the rows for named children off `attrs`. A component, and what fills its slot, can stand
// in a page many times, so an `id` that only names its element for a state goes too.
struct split lower_lowerer_split_named(struct lower_lowerer *self, struct ast_attr_list attrs, uint32_t instance);
void lower_lowerer_name_children(struct lower_lowerer *self, uint32_t node, uint32_t instance, struct ast_attr_list rows);
void lower_lowerer_leave_children(struct lower_lowerer *self, uint32_t node);
// The looks that the elements around a child give it: for each state of each of them, the state
// with the number of ancestors up to the element, and the rows as literal rows of the child
// itself.
bool lower_lowerer_child_looks(struct lower_lowerer *self, struct slice tag, const struct split *split, struct u32_option_u32_option_pair arg3, uint32_t instance, struct state_target_option_bool_pair arg5, const struct types_scope *scope, uint16_t locals, struct u8_bindings_row_list_pair_list *out, struct lower_error *error);
// The elements around a place in the plan, the nearest first.
struct u32_list lower_lowerer_ancestors(struct lower_lowerer *self, struct u32_option parent, struct u32_option arm);
// ---- contract/lower/src/chrome.rs --------------------------------------------------------------

// Fast check: does `file` declare any component `chrome` blocks?
bool chrome_needs_pass(const struct ast_file *file);
// Lower all `chrome` declarations on the post-inlining expanded root view.
bool chrome_lower_chrome(struct ast_node_list *view, const struct ast_file *file, struct lower_error_list *error);
struct ast_node *chrome_find_route_root_element_mut(struct ast_node_list *nodes);
// Walk `node` piercing `Element`, `Use`, `When`, `Match`, `MatchArms`, `Let`, `WithStyle` looking
// for the first vertical `scroll` or `list` element; return its `id` expression (synthesizing ``
// `primary-scroll-${entry_var}.id` `` if absent).
struct expr_option chrome_find_or_synth_vertical_scroller_id(struct ast_node *node, struct slice entry_var, struct syntax_span chrome_span);
// Wire `tab-bar = false` strictly onto `role="tablist"` elements authored in the root component
// (`instance == 0`) outside `outlet`/route subtrees.
size_t chrome_wire_root_tablists(struct ast_node_list *nodes, struct slice route_slot, struct slice_list hide_routes, struct syntax_span span, struct lower_error_list *errors);
// ---- contract/lower/src/class.rs ---------------------------------------------------------------

struct generated_style_id_syntax_span_slice_triple_list class_omitted_style_rows(const struct ast_attr *attr);
// Validate and index every non-parameterized `style` declaration in `file`.
void lower_lowerer_declare_styles(struct lower_lowerer *self, const struct ast_file *file);
// A node's class rows as attributes (`rows`), from this file's styles, as a node that takes no
// row unwritten has them.
bool lower_lowerer_class_rows(struct lower_lowerer *self, struct ast_attr_list attrs, struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
// `Self::class_rows` of a tag whose own styles are `unwritten`.
bool lower_lowerer_class_rows_over(struct lower_lowerer *self, struct ast_attr_list attrs, struct generated_style_id_expr_pair_list unwritten, struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
// Project each class row over the choice and keep its source label. A missing row uses the tag's
// fixed value or a link's colour, then falls back to the kernel default. Pair shorthands with
// their longhands so a missing value cannot clear a row written under another name. The node's
// own attributes win.
bool class_rows(struct ast_attr_list attrs, struct ast_attr_list_option (*style)(void *context, struct slice), void *context, struct generated_style_id_expr_pair_list unwritten, struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
bool class_default_axes(struct ast_attr_list attrs, struct ast_attr_list class);
struct ast_attr_list class_scroll_sheet(struct ast_attr_list attrs, struct ast_attr_list class, struct syntax_span span);
bool class_rows_mapped(struct ast_attr_list attrs, struct ast_node_list children, struct ast_attr_list_option (*style)(void *context, struct slice), void *context, struct generated_style_id_expr_pair_list unwritten, struct slice_list optional, struct lower_lowerer_ref_slice_pair_option covering, struct slice_selection_choice_map *choices, struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
#define CLASS_NONE TEXT("none")
struct slice class_arm(const struct expr *leaf);
// One row's value across a choice tree, each arm's from `value_in`. The same literal on both
// sides of a condition is that literal: what lets a shared `font-family` be chosen.
struct expr class_project(const struct expr *tree, struct expr (*value_in)(void *context, struct slice), void *context);
// The development map's choice of one row across a choice tree.
bool class_choice(const struct expr *tree, struct selection_choice (*leaf)(void *context, struct slice), void *context, struct syntax_span class, struct selection_choice *out, struct lower_error *error);
// What `a`'s rows are on a node whose class choice leaves them unset: the value they take
// unwritten when each takes the same one, `none` when none takes one, and `None` when they
// differ, so that `a` is paired row by row (`by_row`). A state part's row takes none here: its
// base is the fold's (`Lowerer::fold_states`).
struct expr_option class_absent(const struct ast_attr *a, struct generated_style_id_expr_pair_list unwritten, struct syntax_span span);
// Split a shorthand when another attribute in any arm writes the same row in that state layer or
// its rows differ when omitted.
struct ast_attr_list class_by_row(struct ast_attr_list style, struct ast_attr_ref_list all, struct generated_style_id_expr_pair_list unwritten);
// `a` as one attribute per row it writes, each named by the row's own longhand and valued as
// `a`'s lowering projects it onto that row. `None` where a row has no longhand, for `font` (whose
// shorthand also marks the node), and for a computed box side unless its caller can keep the
// shorthand's checks.
struct ast_attr_list_option class_longhands(const struct ast_attr *a, bool computed_side);
// Whether an absolutely positioned box can be among `nodes` or under them (LLP 1074 T1): a
// `position` that is not a literal `static` or `relative`, its own or its class's; a component, a
// slot or a native view, whose insides aren't seen here; a canvas; a row that exits or moves in
// its layout (the web host takes a leaving row out of flow). A box that clips or transforms with
// none of these under it is the containing block of nothing, so it needs no `position: relative`.
bool lower_lowerer_may_hold_absolute(struct lower_lowerer *self, struct ast_node_list nodes);
// Deduplicate per-element bindings keeping the last write per `(kind, id)` in first-seen order.
// Avoids allocating a `BTreeMap` on small elements (<= 24 rows).
struct u16_set class_dedup_bindings(struct bindings_row_list *bindings, struct sites_origin_list_option *origins, bool track_competing);
// ---- contract/lower/src/collection.rs ----------------------------------------------------------

// Resolve a length token or math-over-tokens expression in an explicit host `column`, matching
// `exact_kernel_style::style::theme::measure`.
struct slice_option collection_measure_length_in(struct slice text, struct style_style_theme_entry_list table, enum metrics_column column, uint8_t depth);
// A fixed nonnegative margin that can be measured in every windowed row's wrapper. A device pixel
// has one size across the display. The margin of a windowed row. On a `terminal` an `lh` is one
// row of cells.
bool collection_window_margin(const struct style_value *value, bool terminal, struct window_margin *out, struct slice *error);
// Refuse publication at the first declaration until a target carries the port.
bool collection_check_collection_port(const struct ast_file *file, struct lower_error *error);
bool collection_is_virtual_list(struct slice tag, struct ast_attr_list attrs);
// A vertical virtualized list's attributes with the row size its template states, when the author
// gives no estimate (@ref LLP 1277 D2).
struct ast_attr_list_option lower_lowerer_derived_estimate(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, struct ast_node_list children);
// Only the keyed overload seeks a virtualized list. The host resolves dynamic ids.
bool collection_check_reveal(struct ast_node_list view, struct expr_ref_list args, struct lower_error *error);
// Whether the view can hold a virtualized list with this id, inside a row if `in_a_row`.
bool collection_has_virtual_list(struct ast_node_list view, struct slice target, bool in_a_row);
const struct ast_attr *collection_literal(struct ast_attr_list attrs, struct slice name);
struct slice_option collection_string(const struct ast_attr *a);
bool collection_tile_grid(struct lower_lowerer *lower, struct ast_attr_list attrs, struct ast_node_list children);
// Whether a virtualized list's attributes make it a row list: `display: flex`, whose
// `flex-direction` is CSS's default `row`. Only literals count; the collection's axis is fixed
// when it is created.
bool collection_row_list(struct ast_attr_list attrs);
// `reach-margin` (@ref LLP 1145 D4): one or two literal nonnegative px or % lengths, before and
// after, as the runner and list.js read them.
bool collection_reach_margin(const struct ast_attr *a, bool virtualized, struct lower_error *error);
// Its arguments are the written label and the name to use when that is blank.
#define GRIP_NAME TEXT("@section-grip-name")
// Whether the node makes only rows without a grip. A drag leaves them in their place.
bool collection_stays(const struct ast_node *node);
bool lower_lowerer_reorder_sections(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_node_list children, const struct types_scope *scope, struct ast_node_list_option *out, struct lower_error *error);
bool lower_lowerer_window_margin_value(struct lower_lowerer *self, const struct expr *value, struct slice_option written, struct slice_option_x2 row_names, struct slice *error);
void lower_lowerer_fold_margin_templates(struct lower_lowerer *self, struct ast_attr_list *attrs);
// `keep-mounted=keys` (@ref LLP 1010 §6.11): a list of row keys, each a string, number or bool or
// an option of one, as a `for`'s `key=` is.
bool lower_lowerer_bind_keep_mounted(struct lower_lowerer *self, const struct ast_attr *attr, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
bool lower_lowerer_bind_selection(struct lower_lowerer *self, const struct ast_attr *a, uint32_t *out, struct lower_error *error);
// Whether the list's `bind` names a row, which its `delete` needs.
bool lower_lowerer_holds_selection(struct lower_lowerer *self, const struct ast_attr *delete, struct ast_attr_list attrs, const struct types_scope *scope, struct expr *out, struct lower_error *error);
bool lower_lowerer_check_collection(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, const struct types_scope *scope, bool grouped, struct lower_error *error);
// The type of the key of a list's one `for`.
struct types_ty_option lower_lowerer_row_key(struct lower_lowerer *self, struct ast_node_list children, const struct types_scope *scope);
// Whether `value` is a number of points: a literal one at least `least` (`positive`: more than
// it), or a computed one; a string could be `auto` or a percentage.
bool lower_lowerer_points(struct lower_lowerer *self, const struct expr *value, const struct types_scope *scope, bool positive);
// The rules that make a list's axis CSS's and keep its index's starts prefix sums (LLP 1070 H2,
// §8): a row list is a flex row of a definite height, left to right, that neither wraps, reverses
// nor spreads its items; its `gap` is a number of points the index counts between items. A
// vertical list is a block, where CSS lays out no gap.
bool lower_lowerer_collection_axis(struct lower_lowerer *self, struct ast_attr_list attrs, bool row, struct syntax_span span, const struct types_scope *scope, struct lower_error *error);
bool lower_lowerer_check_nested(struct lower_lowerer *self, struct ast_node_list nodes, bool inner, struct lower_error *error);
// Main-axis padding on a virtualized list (@ref LLP 1010 §6.9): CSS's room before the first row
// and after the last, inside the scroll content. It takes what padding takes elsewhere (a number,
// `env(safe-area-inset-*)`, `calc(env(…) ± px)`), computed too: each host reports the padding it
// laid out with the list's offset. A percentage is refused: Apple's hosts place rows from the
// authored padding, which has no containing block to resolve one against. `scroll-padding` along
// the axis takes the same forms: the inset a `scrollIntoView` aligns within, which the runner
// reads from the list's style when the request is made.
bool lower_lowerer_collection_inset(struct lower_lowerer *self, struct ast_attr_list attrs, bool row, const struct types_scope *scope, struct lower_error *error);
bool lower_lowerer_inset_value(struct lower_lowerer *self, const struct ast_attr *a, const struct expr *value, const struct types_scope *scope, struct lower_error *error);
bool lower_lowerer_collection_flow(struct lower_lowerer *self, struct ast_attr_list attrs, size_t inline_count, struct bool_option row, struct slice_option_x2 row_names, struct lower_error *error);
// ---- contract/lower/src/color_profile.rs -------------------------------------------------------

struct declaration_scope lower_lowerer_declare_color_profiles(struct lower_lowerer *self, const struct ast_file *file);
// ---- contract/lower/src/components.rs ----------------------------------------------------------

struct slice context_key_suffix(struct context_key self);
struct slice context_key_def_name(struct context_key self, struct slice base);
struct mappings mappings_new(const struct ast_component *root);
// The view of the shared component `name`.
struct ast_node_list_option compiled_view(const struct compiled *self, struct slice name);
void components_expr_reads(const struct expr *value, struct slice_set *names, struct slice_list *bound);
// Whether `c` gives `name`, the router's name, a meaning of its own.
bool components_declares(const struct ast_component *c, struct slice name);
// Whether the view or a derive of `c` reads `name` from outside `c`.
bool components_reads_outer(const struct ast_component *c, struct slice name);
// Whether `expr` reads a name of `c` that its caller may lack: one of its resources, or the
// router `router` of a component that a route names.
bool components_reads_own_name(const struct ast_component *c, struct slice_option router, const struct expr *expr);
// Match the prop indices assigned by `component_scope`.
struct syntax_ast_param_ref_list components_component_inputs(const struct ast_component *c);
void components_view_reads(struct ast_node_list nodes, bool web_target, struct slice_set *names, struct slice_list *bound);
struct slice_set_size_list_pair components_component_reads(const struct ast_component *component, bool web_target);
struct size_list components_derive_order(const struct ast_component *c, struct slice_set *reads);
// Pass 1: declare `component_defs` rows, synthetic arms, and value-prop derives.
bool lower_lowerer_declare_component_defs(struct lower_lowerer *self, struct ast_component_list called_comps, struct slice_context_key_pair_set defs, struct slice_syntax_span_bool_triple_context_key_map site_contexts, struct slice_instance_list_map body_instances, struct lower_error *error);
// Record where the plan's newest derive is declared. Each derive of the plan has its row here.
void lower_lowerer_derive_site(struct lower_lowerer *self, struct slice name, struct syntax_span span, uint32_t instance);
// Pass 2: lower each declared component's derives and view under its own name tables, then
// restore the root's.
bool lower_lowerer_lower_component_bodies(struct lower_lowerer *self, struct lower_error *error);
// Run `f` under the name tables of the declaration `def` (the root's when `None`).
bool lower_lowerer_in_declaration(struct lower_lowerer *self, struct u32_option def, bool (*f)(void *context, struct lower_lowerer *, struct selection *out, struct lower_error *error), void *context, struct selection *out, struct lower_error *error);
// Lower one `Node::Use` targeting a compiled `ComponentDef`.
bool lower_lowerer_lower_component_use(struct lower_lowerer *self, struct slice name, struct ast_attr_list args, struct ast_node_list children, struct syntax_span span, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct lower_error *error);
// Lower one `Node::Children` (`slot`) yield site inside a Slice-B compiled component def.
bool lower_lowerer_lower_component_slot(struct lower_lowerer *self, struct syntax_span span, struct u32_option parent, struct u32_option arm, uint32_t order, struct lower_error *error);
// ---- contract/lower/src/components_admit.rs ----------------------------------------------------

// Keep uses inline when lowering depends on an ancestor or a label needs the title text. Note:
// `button` and `list` are checked per-element below (bare `button` with `appearance="none"` and
// non-cell `list` with `listStyle="none"` do not taint pure-display bodies; `LLP 1243.002` D4). A
// `canvas` changes only the look of a button (`Lowerer::drawn_apart`).
extern const struct slice_list BAD_TAGS;
// A use can share a body under these parents. Section containers lower to a `view` whose semantic
// tag leaves child lowering unchanged.
extern const struct slice_list COMPONENTS_ADMIT_PLAIN;
// Whether an attribute's lowering reads its place, or binds an event.
bool components_admit_placed(const struct ast_attr *a);
// Whether a declaration's own view can be lowered once, away from its uses. `classes`: whether a
// `class` may appear, which holds when no style brings a `placed` row.
bool components_admit_display_only(const struct ast_component *c, bool classes);
// The deepest chain of unsettled derive reads a use of `c` starts, a prop read one more.
size_t components_admit_derive_depth(const struct ast_component *c);
// Each retained use site's context in an expanded view: `Some(ContextKey)` when its nearest
// element is a `PLAIN` container with no tainting ancestor and the caller supplies suitable SVG
// tints and action bindings.
struct slice_syntax_span_context_key_option_slice_option_triple_list_map components_admit_use_contexts(const struct ast_component *caller, struct slice_syntax_span_map task_frames, struct slice_ast_attr_list_map styles, struct slice_slice_set_map svg_tint_props, struct slice_slice_types_ty_list_map_map untyped_actions, bool (*boxed)(void *context, struct slice), void *context, bool strict);
struct site_step components_admit_site_step(struct slice_syntax_span_context_key_option_slice_option_triple_list_map contexts, struct slice_syntax_span_context_key_option_slice_tuple_list body_sites, struct slice_syntax_span_bool_triple_context_key_map_option allowed, struct slice_syntax_span_bool_triple_context_key_map sites);
bool components_admit_needs_expanded_ids(const struct ast_file *file, const struct expanded *expanded);
// The components in `apart` expand. When only that can give the page's types, admission adds
// those that draw `children` at more than one place and returns `None`.
struct components_admit_prepared_option components_admit_prepare_with_expanded_tier(const struct ast_file *file, const struct types *types, const struct expanded *expanded, bool capture_callers, bool allow_frames, struct framing_census *census, struct slice_set *apart, const struct lower_options *options);
// ---- contract/lower/src/components_census.rs ---------------------------------------------------

// Stable lowercase label used in diagnostic reports.
struct slice framing_stage_as_str(enum framing_stage self);
// Seed a census with every non-root component declaration from `file`.
struct framing_census framing_census_new(const struct ast_file *file);
// Mark every component that has no recorded reason yet with `reason`.
void framing_census_reject_all_unset(struct framing_census *self, struct slice reason);
// Record a rejection reason for `name` (leaving an earlier specific reason intact).
void framing_census_reject(struct framing_census *self, struct slice name, struct slice reason);
// Overwrite `name`'s stage to `Fallback` and record `reason` (for post-admission drops).
void framing_census_drop_candidate(struct framing_census *self, struct slice name, struct slice reason);
// Record observed context counts for `name` from the latest site-classification pass.
void framing_census_set_contexts(struct framing_census *self, struct slice name, struct syntax_span_context_key_option_slice_option_triple_list entries);
// Record that `entry.rs` performed full re-expansion fallback.
void framing_census_mark_entry_fallback(struct framing_census *self);
// Populate final emitted defs, compiled uses, remaining inline uses, and `plan.nodes.len()`.
void framing_census_finalize(struct framing_census *self, const struct plan *plan, const struct expanded *full_ex, const struct components_admit_prepared *selective, bool used_entry_fallback);
// Format a compact JSON line suitable for opt-in `EXACT_FRAMING_CENSUS` stderr output.
struct slice framing_census_to_json_string(const struct framing_census *self);
// Whether the compiler should print a census.
bool components_census_env_enabled(void);
// Emit the opt-in framing census JSON line to stderr when `EXACT_FRAMING_CENSUS` is active.
void components_census_emit_env_report(const struct framing_census *census);
// Classify why a candidate failed per-site context grouping (called only when census is active).
struct slice components_census_site_drop_reason(struct syntax_span_context_key_option_slice_option_triple_list all, bool had_valid_ctx, bool had_groups);
// Record any components removed from `before` that are no longer in `after`.
void components_census_record_pruned(struct framing_census *census, struct slice_set before, struct slice_set after, struct slice reason);
// ---- contract/lower/src/components_drawings.rs -------------------------------------------------

// The drawings of a component that is one `<svg>` with an `if` directly in it. The caller can set
// only the size of the box: the vector compiler bakes the rest into each drawing.
struct drawings_option components_drawings_drawings(const struct ast_component *c);
bool components_drawings_fixed(const struct ast_attr *a);
struct size_option components_drawings_arms(struct ast_node_list nodes, struct slice_set *read);
bool components_drawings_shape(const struct ast_node *node);
// Whether the calls at `sites` hold more bytes of drawings than one shared body. In a plan, an
// arm of a shared body costs a region beside its drawing, and a call costs its rows. A web page
// also pays for the function that builds the body, about ten drawings.
bool drawings_repay(const struct drawings *self, struct slice name, struct syntax_span_list sites, struct ast_node_ref_list nodes, bool web);
// ---- contract/lower/src/components_frames.rs ---------------------------------------------------

// Tags allowed inside a Slice-B framed component body. Note: `scroll` is excluded because
// `scroll_bounds::check` inspects the caller's enclosing layout (`parents`), so a
// `scroll`-bearing component must stay inline to match inline expansion
// (`scroll-root-under-row`).
extern const struct slice_list FRAMED_BODY_TAGS;
extern const struct slice_list SVG_INNER_TAGS;
bool components_frames_native_look(const struct ast_attr *a);
// Whether a shared body can hold a copy of `c`: each element could be in a shared body of its
// own, apart from a literal role other than `tabpanel`, whose element waits for its tab. A
// `strong` or `em` run reads only its parent's tag, which the body holds.
bool components_frames_copyable(const struct ast_component *c, struct slice_set_option classes);
// Return whether the body needs a frame, and what each retained use must bind its bare `action`
// props to.
bool components_frames_framed_candidate(const struct ast_component *c, const struct component_types *ct, const struct types *types, struct slice_set_option classes, struct bool_bool_pair arg4, struct bool_slice_types_ty_list_map_pair *out, struct slice *error);
// The calls that a shared body needs, where `nested` tells that another shared body calls it. An
// `if` at the root adds a region to the body, and an app that shares nothing else links the
// engine's component code for it, so a few small calls do not repay it.
size_t components_frames_min_uses(const struct ast_component *c, bool nested);
struct slice_option components_frames_root_element_tag(struct ast_node_list view);
// The parameters of an action prop. A bare `action` that takes any has them written into the
// types that lowering reads (`Prepared::types`).
struct types_ty_list_option components_frames_action_prop_params(const struct types_ty *ty);
// Give each bare `action` prop the parameters that its body supplies, as if the declaration had
// written them.
struct types_option components_frames_with_signatures(const struct ast_file *file, const struct types *types, struct types_option projected, struct slice_slice_types_ty_list_map_map untyped);
// The types of the values that a handler for `event` calls its action with, without the event's
// optional record.
struct types_ty_list_option components_frames_supplied(struct slice event, struct slice_option control, struct expr_list args, const struct types_scope *scope, const struct types *types);
// Whether `c` has any `Node::Children` slot yield site.
bool components_frames_has_children_slot(const struct ast_component *c);
// The components that draw their `children` at more than one place. One that draws a named slot
// is never shared (`framed_candidate`).
struct slice_set components_frames_draw_children_twice(struct ast_component_list components);
// Collect all `Node::Use` target component names referenced directly inside `c`'s view.
struct slice_list components_frames_direct_use_targets(const struct ast_component *c);
// The calls that supply the root element of a page in the expanded `view`, by name and place. A
// call with a key supplies none: it keeps its own frame.
struct slice_syntax_span_pair_list components_frames_page_calls(struct ast_node_list view, struct slice router);
// A shared body passes the enclosing condition on to its own calls.
struct slice_set components_frames_grouped_calls(const struct ast_component *root, struct slice_size_ast_component_ref_pair_map components, bool native);
// Filter `keep` to a valid acyclic DAG of depth <= 16.
//
// A kept component may reference either:
// - another component in `keep` with no injects to resolve at the caller, or
// - a stateless, pure-display, slot-free component NOT in `keep` (e.g., a conditional `<svg>`
//   icon like `Icon`), which `expand_selective_sites` selectively inlines into the kept
//   component's body before lowering.
//   `copied` names the ones whose inputs and elements lower alike there.
void components_frames_prune_nested_dag(const struct ast_file *file, struct slice_set *keep, bool (*may_copy)(void *context, struct slice, struct slice), void *context);
// Resolve an action-prop argument expression (`actionName` or `actionName(arg0, arg1, ...)`) into
// `(action_name, curried_arg_exprs)`.
struct slice_expr_list_pair_option components_frames_split_action_arg(const struct expr *expr);
// Collect identifiers read by `c`'s states, derives, actions, and view (including action-prop
// references inside handler attributes) so `component_reads` retains every needed prop and
// derive.
void components_frames_extra_framed_reads(const struct ast_component *c, bool web_target, struct slice_set *names);
void components_frames_collect_expr_idents(const struct expr *e, struct slice_set *names);
void components_frames_collect_stmt_idents(struct stmt_list stmts, struct slice_set *names);
// Count reachable calls without expanding slot fills. A keyed call and its descendants can need
// frames even when the file contains only one call.
struct slice_size_map_slice_set_pair components_frames_reachable_component_uses(const struct ast_file *file);
bool components_frames_has_lifted(const struct expanded *ex);
// A lifted declaration's numeric suffix belongs to one expansion. Its checked type belongs to the
// declaring instance and the written name.
bool components_frames_project_types(const struct expanded *full, const struct types *types, const struct expanded *selected, bool pruned, struct types_option *out);
// Whether `value` on a `PropSyntax::Symbol` prop (`image(src)` / `tipImage`) is guaranteed to
// stay non-literal even after inlining (e.g., `card.image` from a shape prop), so
// `symbols::roles` never rewrites it to a literal role alias (`"symbol:gear"` ->
// `"symbol:settings"`).
bool components_frames_is_non_literal_symbol_expr(const struct expr *value, struct slice_types_ty_ref_map props, struct slice_expr_ref_map derives);
// Whether every prop/derive referenced by a `StyleSyntax::Sides` attribute
// (`border-radius=radius`, `padding=pad`) is strictly `Ty::Number` (no string/template
// multi-value splitting possible).
bool components_frames_is_numeric_only_sides_expr(const struct expr *value, struct slice_types_ty_ref_map props, struct slice_set read_names);
struct expr_ref_list components_frames_style_results(const struct expr *value);
struct slice_set_option components_frames_style_prop_reads(const struct expr *value, struct slice_expr_ref_map derives);
bool components_frames_bundled_family(const struct ast_file *file, struct slice_slice_list_map family_tokens, struct ast_attr_list attrs);
// ---- contract/lower/src/components_inputs.rs ---------------------------------------------------

// Whether AppKit decides from the caller's action to show the menu of a text in `c`.
bool components_inputs_text_menu_needs_caller(const struct ast_component *c, const struct component_types *types, struct slice_ast_attr_list_map styles);
struct shared_inputs_option components_inputs_shared_inputs(const struct ast_component *c, const struct component_types *types, const struct types *all, const struct ast_file *file, struct slice_slice_list_map (*family_tokens)(void *context), void *context, struct bool_bool_pair arg5, struct slice_ast_attr_list_map styles);
struct slice_set components_inputs_expanded_style_refusals(const struct ast_file *file, const struct types *types, const struct expanded *expanded, struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map candidates, const struct folding *(*folding)(void *context), void *context);
// ---- contract/lower/src/components_svg_tint.rs -------------------------------------------------

// The SVG viewport may resize, but the vector compiler bakes the shapes and inherited paint
// metrics before it has access to caller arguments.
bool components_svg_tint_is_self_contained_svg_component(const struct ast_component *c);
// Only a direct read preserves the caller's validated string unchanged.
struct slice_option components_svg_tint_direct_svg_tint_prop(struct slice node_tag, const struct ast_attr *a, struct generated_style_id_list rows, struct slice_types_ty_ref_map props, struct slice_expr_ref_map derives);
// Strip transparent `Expr::Typed` wrappers inserted by `ascribe_use_args`.
const struct expr *components_svg_tint_strip_typed(const struct expr *e);
// Whether all admitted SVG tint props of `name` have proved caller argument expressions in
// `args`.
bool components_svg_tint_use_tint_proved(struct slice name, struct ast_attr_list args, struct slice_slice_set_map svg_tint_props);
// Whether inlining a non-compiled self-contained `<svg>` child into a compiled parent body would
// introduce a non-proved `color=<prop>` binding inside that parent.
bool components_svg_tint_has_inline_unproved_svg_tint(const struct ast_component *target, struct ast_attr_list args);
// ---- contract/lower/src/contain.rs -------------------------------------------------------------

// An element's attributes with `position: relative` added, when it is the containing block of its
// absolutely positioned descendants on every host and names no position: it has a
// `contains_absolute` attribute, scrolls by its tag, is a canvas (whose surface the page
// positions) or a Markdown editor (whose line markers it holds). `None` otherwise. An authored
// `position: static` there is refused.
bool contain_positioned(const struct tag *tag, struct ast_attr_list attrs, bool in_svg, struct syntax_span span, bool host_transform, bool (*holds_nothing)(void *context), void *context, struct ast_attr_list_option *out, struct lower_error *error);
// ---- contract/lower/src/containment.rs ---------------------------------------------------------

extern const struct scalar_list WS;
// `content-visibility` accepts literal keywords (`"visible"`, `"auto"`, `"unset"`) or a choice of
// literals so `"hidden"` can always be refused at compile time.
bool containment_check_content_visibility(const struct expr *value, struct slice name, struct syntax_span attr_span, struct lower_error *error);
// Validate one leaf expression of authored `contain-intrinsic-height` (`none | auto <n>px |
// unset`). Called from `values::style_value` after common style checks (metrics, `--exact-`,
// `renamed_token`, theme tokens).
bool containment_check_contain_intrinsic_height_leaf(const struct expr *value, struct slice name, struct syntax_span span, struct lower_error *error);
// Validate authored `contain-intrinsic-height` (`none | auto <n>px`) and lower to its wire
// `dimension` spelling (`none` -> `"auto"`, `auto <n>px` -> `<n>px`).
bool containment_contain_intrinsic_height_wire(const struct expr *value, struct slice name, struct syntax_span attr_span, struct expr *out, struct lower_error *error);
bool containment_rewrite(const struct expr *e, struct slice name, struct syntax_span span, struct expr *out, struct lower_error *error);
// ---- contract/lower/src/control_roles.rs -------------------------------------------------------

// Note what white reads at on the `AccentColor` of the design lowered, and the accent on the
// page.
void control_roles_note_accent(struct lower_cx *cx, struct f64_bool_pair_option ink, struct f64_bool_pair_option text);
// Every unreachable override, once a target, control and parameter, and one line for each
// declaration that sets it.
void control_roles_unreachable(struct lower_cx *cx, struct ast_node_list view, struct style_decl_list styles, struct lower_error_list *out);
struct slice control_roles_found_message(const struct control_roles_found *self);
// What ships each native target and how to stop. An app made by `exact new` ships the Mac once a
// verb names it, so the line says so. The web stays: it is the dev loop's and the agent's.
struct slice control_roles_found_stop(const struct control_roles_found *self);
// Every attribute the node may take: its own, then each class's.
struct ast_attr_ref_list lower_control_roles_rows_all(const struct lower_control_roles_rows *self);
struct lower_control_roles_rows lower_control_roles_rows_of(struct ast_attr_list attrs, struct style_decl_list styles);
// One `Rows` a branch.
struct lower_control_roles_rows_list lower_control_roles_rows_split(struct lower_control_roles_rows self);
// The row named `name` that holds in each branch: the node's own, else its classes' last; `None`
// where none is written.
struct ast_attr_ref_list lower_control_roles_rows_holds(const struct lower_control_roles_rows *self, struct slice name);
// Every value `name` may hold, in any branch, lower case.
struct slice_list lower_control_roles_rows_values(const struct lower_control_roles_rows *self, struct slice name);
// Whether `name` always holds a value: written in every branch, and no value of it `none`.
bool lower_control_roles_rows_always(const struct lower_control_roles_rows *self, struct slice name);
// Whether every value `name` may hold is `value` (and it is written).
bool lower_control_roles_rows_only(const struct lower_control_roles_rows *self, struct slice name, struct slice value);
// Each string an expression may be, a branch each (`flag ? A : B`: both).
void control_roles_alternatives(const struct expr *e, struct slice_list *out);
// Whether an expression may be the word `word`.
bool control_roles_may_be(const struct expr *e, struct slice word);
// Whether an accent value may be an authored colour: a branch that is neither `auto` (the
// platform's) nor `none` (the one around it).
bool control_roles_authored(const struct expr *e);
// Whether a value may be `none` (a branch that clears the row).
bool control_roles_clears(const struct expr *e);
// The control-role table's control a node is, if it is one. `attrs` are its rows, its classes'
// included: a style may set `buttonStyle` or `appearance`; a conditional value counts any branch.
struct slice_list control_roles_control(struct slice tag, struct expr_list positional, const struct lower_control_roles_rows *rows);
// `a`, `a and b`, `a, b and c`.
struct slice control_roles_and(struct slice_list names);
struct slice control_roles_host_name(struct slice host);
struct slice control_roles_plural(struct slice control);
// ---- contract/lower/src/controls.rs ------------------------------------------------------------

bool controls_labelable(struct slice tag);
// HTML's `input type` is ASCII-case-insensitive. Keep the prop every host reads in its canonical
// lowercase spelling as well as classifying it that way, including the literal arms of the
// admitted text-field choice.
struct ast_attr_list_option controls_canonical_type_attrs(struct slice tag, struct ast_attr_list attrs);
bool controls_material_attribute(struct slice name);
// A backdrop sits behind a box's children. A leaf paints on its own layer, beneath any backdrop
// inserted as a child (LLP 1053.000).
bool controls_check_material_placement(struct slice tag, enum generated_node_type kind, struct ast_attr_list attrs, struct lower_error *error);
bool controls_check_link_interactions(struct slice tag, enum generated_node_type kind, struct ast_attr_list attrs, struct lower_error *error);
bool controls_check_neutral_value(struct slice_option control, struct ast_attr_list attrs, struct lower_error *error);
// HTML's `list` names suggestions for a range or a text field, and does not apply to a password
// or a hidden input. A browser offers them for a date, a time or a colour too, which is not
// admitted.
bool controls_check_suggestions(struct slice tag, struct slice_option control, struct ast_attr_list attrs, struct lower_error *error);
// @ref LLP 1141.002 D1 — a search tab keeps its tab role. Links and forms use `rel` for HTML link
// types.
bool controls_check_rel_and_tab_role(struct slice tag, bool in_text, struct ast_attr_list attrs, struct lower_error *error);
// The form control an element is (LLP 1069.001 D1), refusing a bound `type` that could name a
// control: the node type is chosen when the view compiles, from the literal. A choice between
// text fields' types stays a text field and is bound. A `select` is one; it takes no `type`.
bool controls_control(struct slice tag, struct ast_attr_list attrs, bool native_button, struct slice_option *out, struct lower_error *error);
bool controls_email_input(struct ast_attr_list attrs);
// A filter for this input only (LLP 1069.002 D1).
#define PICKER_ADMISSION TEXT("Use a comma-separated list of extensions (.zip), MIME types (application/zip), image/*, audio/* or video/*. Omit `accept` for any file.")
bool controls_drop_token(struct slice token);
bool controls_file_input(struct ast_attr_list attrs, struct lower_error *error);
// A range and a determinate `progress` are full width (LLP 1115.000 D10.2). Neither platform
// control has a width of its own (`UISlider`, `UIProgressView` and `NSSlider` take the width they
// are given), so each is lowered `width: 100%`: an ordinary row the compiler implies, not the
// author's (LLP 1115.000 D2), and CSS decides the rest on every host. An authored `width`
// replaces it; `flex=1` takes what a row's other children leave; and where a percentage has
// nothing to resolve against (a shrink-to-fit box), or the author writes `width="auto"`, the
// control falls back to its intrinsic size: 129 for a range, `10em` by `1em` for a progress
// (`kernel/src/control.rs`). No host widens either itself.
extern const struct generated_style_id_slice_pair_list FULL_WIDTH;
// A stepper's attributes without its `appearance`, which the control's kind replaces.
bool controls_stepper_attrs(struct slice_option control, struct ast_attr_list attrs, struct ast_attr_list_syntax_span_pair_option *out, struct lower_error *error);
// Whether the element is a range, or a `progress` that shows how far it is.
bool controls_full_width(struct slice tag, struct ast_attr_list attrs);
// A `select` is no wider than what holds it (LLP 1115.000 D10.4).
extern const struct generated_style_id_slice_pair_list CONTAINED;
// The tag an `input` control lowers with (a `select` keeps its own).
struct tag controls_tag(struct slice kind, struct tag t);
// A range's `value`, `min`, `max` and `step` as HTML's strings, and a text or number field's
// `min`, `max` and `step`: a number literal, `-40` as `40`, is written as one, a bound number
// through `toString` (LLP 1069.001 D4: the props are strings on the wire, typed per control); so
// too a determinate `progress`'s `value` and `max`, and ARIA's range values on any element (LLP
// 1116 D8). `None` when nothing needs rewriting.
struct ast_attr_list_option controls_range_attrs(struct slice tag, struct slice_option control, struct ast_attr_list attrs);
// `progress` is HTML's (LLP 1069.001; LLP 1116 D8): with a `value`, the determinate bar, `max`
// its top (1 unsaid); without one, the indeterminate activity indicator, where a `max` means
// nothing and is refused. No `type`, which is the kind it is; no ARIA range values, which its
// `value` and `max` are (`aria-valuetext` stays: the words a reader speaks); and no children,
// since every host draws the control HTML's fallback content stands in for.
bool controls_check_progress(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct lower_error *error);
// A control's bare word — HTML's boolean `switch` on a checkbox (LLP 1069.001 D1), `multiple` on
// a file or email input — as its prop; `false` when `word` is not one.
bool lower_lowerer_control_word(struct lower_lowerer *self, struct slice tag, const struct expr *word, struct slice_option control, struct ast_attr_list attrs, struct bindings_row_list *bindings, bool *out, struct lower_error *error);
// A control's derived rows: a checkbox's checked state is its accessibility state on every host
// (LLP 1069.001 D8). Whether a row was added.
bool controls_derived_rows(struct bindings_row_list *bindings);
// The native button lowering's tag (LLP 1069.011 D3): a `Control` of type `button`, a block-level
// flex item whose box is `border-box` with the platform's chrome inside it (D6).
struct tag controls_native_tag(void);
// What makes a place one a native button may not be (LLP 1069.011.000 D9), for the children of
// the element being lowered; `None` when it adds nothing. A menu row may itself be a native
// button. Its children form the item's face.
struct slice_option controls_button_context(struct slice tag, struct slice_option control, bool menu_row);
// A native button's attributes, face and place (LLP 1069.011 D2, D5, D6, D11), after class
// merging.
bool lower_lowerer_check_native_button(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct lower_error *error);
// A `button` or `link` with nothing to press: no children, no size and no insets that size it
// (LLP 1017 P1c), refused before layout could find it.
bool controls_check_zero_size(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct lower_error *error);
// ---- contract/lower/src/controls/face.rs -------------------------------------------------------

// A tab's badge (LLP 1075.003 §9.9): a box, not a text, an image or a control, whose only child
// is one `text` with nothing inside it. It stands beside the tab's face: UIKit's tab bar item
// shows its text as the item's badge, and the web paints the box on the tab.
bool face_is_badge(const struct ast_node *node);
// The most badges any arm of `nodes` shows.
size_t face_badges(struct ast_node_list nodes);
// The edit that lets a button with these `faces` take `-exact-sizing-titles`, or `None` when it
// can: it shows one `text`, itself or in an `if`, and at most one symbol, the same for each
// title.
struct slice_option face_sizing_titles_edit(struct ast_node_list children, struct u8_u8_pair_list faces);
// Every face a native button's children can show, as (texts, images), saturated above two
// texts/one image; refusing what a face cannot hold (LLP 1069.011.001 D3, D12):
// repeated/arbitrary children and non-face rows, after each child's class merge. A tab that names
// its panel (`badge`) may also hold a badge, which is no part of its face.
bool face_counts(struct lower_lowerer *lower, struct ast_node_list nodes, bool badge, struct u8_u8_pair_list *out, struct lower_error *error);
// ---- contract/lower/src/controls/multiple.rs ---------------------------------------------------

#define MULTIPLE_OWNER TEXT("`multiple` belongs to `select`, `input type=\"file\"` or `input type=\"email\"`")
// A `select multiple` has no one value: each option says whether it is chosen, and `change`
// reports them all.
bool multiple_check_multiple(struct ast_attr_list attrs, struct lower_error *error);
// The options of a `select`, written out or inside `optgroup`, `for`, `if` and `match`. Each
// option of a `select multiple` says whether it is chosen, and has no literal value of an option
// beside it or around its condition, which `change` could not tell apart. An option of any other
// `select` has no `selected`.
bool multiple_check_options(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct lower_error *error);
bool multiple_check_option(bool multiple, struct expr_list positional, struct ast_attr_list attrs, struct syntax_span span, struct slice_set *values, struct lower_error *error);
// ---- contract/lower/src/controls/native_rows.rs ------------------------------------------------

// The style rows a native button's box may carry (LLP 1069.011 D6): where it sits and how big it
// is, whether it shows (`display` is checked to be its own `flex` or `none`), its opacity and
// transforms, its clip, how far past it a pointer reaches, its accent, and `outline: none`, which
// takes the platform's focus ring off (LLP 1104 D6). Its semantic content rows are LLP
// 1069.011.001 D2–D9, D14–D17; chrome and arbitrary inner layout remain the platform's to draw.
extern const struct generated_style_id_list NATIVE_ROWS;
// Whether a native button's box may carry row `id` (`NATIVE_ROWS`): what a library control's
// `control` group takes (LLP 1139 D6).
bool native_rows_native_row(enum generated_style_id id);
// The motion a native button may carry: its opacity and transforms.
bool native_rows_native_motion(enum property_property p);
// Whether a value can be empty: a blank literal, `none`, or an arm of a choice that is one.
bool native_rows_may_be_empty(const struct expr *e);
// Whether a value is always empty: every arm blank or `none`.
bool native_rows_always_empty(const struct expr *e);
// Every literal a value can be: itself, or each arm of a choice.
struct slice_list_option native_rows_literals(const struct expr *e);
bool native_rows_button_line_clamp_ok(const struct expr *e);
// ---- contract/lower/src/controls/text_axis.rs --------------------------------------------------

// Wrapping needs the height of the lines and an `input` whose native control is a plain editor.
bool text_axis_vertical(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
// ---- contract/lower/src/cx.rs ------------------------------------------------------------------

// The platform whose shortcut labels a plan without a host gives. No browser reports a keyboard,
// so `Mod` is Control as on one that is not Apple's.
#define HOSTLESS_KEYBOARD TEXT("linux")
struct u8_x32 cx_digest(struct u8_list bytes);
// A framing census needs a fresh lowering pass for each report.
bool lower_reads_reusable(const struct lower_reads *self, struct slice_option root, const struct json *manifest);
// Build a fresh compilation context from `options`.
struct lower_cx lower_cx_from_options(struct lower_options options);
// Whether lowering stops once design retention and synthetic candidates are known.
bool lower_cx_stops_at_retention(struct lower_cx *self);
// Whether lowering stops after its first refusal.
bool lower_cx_stops_at_refusal(struct lower_cx *self);
// Whether lowering stops before the view's first element.
bool lower_cx_stops_before_view(struct lower_cx *self);
// Drain design-server outputs into a `LowerCapture`.
struct lower_capture lower_cx_take_capture(struct lower_cx *self);
bool style_validation_cache_check(struct style_validation_cache *self, enum generated_style_id row, const struct style_value *value, struct style_value_error *error);
// ---- contract/lower/src/dataset.rs -------------------------------------------------------------

// The word of a `data-` attribute, or `None` for any other name.
struct slice_option dataset_word(struct slice name);
// A declaration on a built-in element, excluding registered style rows.
bool dataset_custom(struct slice tag, struct slice name);
bool dataset_authored(struct slice tag, struct slice name);
struct slice dataset_custom_type_error(struct slice name);
// HTML's lowercase spelling of a custom data attribute's name: `[a-z][a-z0-9]*` words joined by
// `-` (the lexer joins a `-` only to a following letter).
bool dataset_is_word(struct slice word);
// Whether a host already writes `data-<word>`: one of `HOST_WORDS`, or `exact`, `bitmap` or
// `symbol` and anything under them.
bool dataset_reserved(struct slice word);
// Check names and literal values even in an unused component.
struct lower_error_option dataset_refused(const struct ast_attr *a);
// Every `data-` word the file's views use, with where: the driver checks them against the app's
// declared words (`bake-undeclared-data`).
struct slice_syntax_span_pair_list dataset_data_words(const struct ast_file *file);
// Every `hatch` word the file's views use, with where (LLP 1075.003.000 Q1): the driver checks
// them against `app.json` `hatches` (`bake-undeclared-hatch`). Only a literal is a word; lowering
// refuses the rest.
struct slice_syntax_span_pair_list dataset_hatch_words(const struct ast_file *file);
// A `hatch` the lowering refuses (LLP 1075.003.000 §3.1): on a module tag, whose instance is
// already the module's; anything but a literal, since a node hatched at run time would need its
// view made mid-row; a value that is not a word.
struct lower_error_option dataset_hatch_refusal(struct slice tag, const struct ast_attr *a);
struct lower_error_option dataset_gesture_refusal(struct slice tag, const struct ast_attr *a);
// CSS sizing of an embedded document (LLP 1241).
#define FRAME_SIZING TEXT("frame-sizing")
// Opt into the web Markdown editor's block menu.
#define BLOCK_HANDLES TEXT("-exact-block-handles")
// The part of an element's box where its layout pan can start.
#define PAN_START TEXT("-exact-pan-start")
// The value of `PAN_KEY` for `pan=(drawing ? none : move)`.
struct ast_attr_option dataset_pan_switch(const struct ast_attr *a);
struct slice_option dataset_part_key(struct slice name);
// Check the literal before using it in both a CSS attribute selector and a declaration.
bool dataset_part_value(struct slice property, struct slice value);
// Whether a value is a literal, or a choice between literals, that `accepts` admits.
bool dataset_literals(const struct expr *value, bool (*accepts)(struct slice));
bool dataset_paint_part(struct slice name);
// An element's `data-` words (and declarative `gesture` attribute, `LLP 1215.002` D1), lowered
// beside its other bindings (a refusal joins the run's errors); `head` takes none.
void lower_lowerer_data_row(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct sites_origin_list_option *origins);
// ---- contract/lower/src/decorations.rs ---------------------------------------------------------

// The `decorations` of a plain `textarea` or a text `input`. Any other field is refused, even
// when its `markup` or `type` is computed.
bool decorations_check_field(struct slice tag, struct ast_attr_list attrs, struct syntax_span_option *out, struct lower_error *error);
bool lower_lowerer_declare_decorations(struct lower_lowerer *self, const struct ast_file *file, struct lower_error *error);
bool lower_lowerer_bind_decorations(struct lower_lowerer *self, const struct ast_attr *attr, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
// What CSS's `::highlight()` admits (CSS Pseudo-Elements 4 §3.2) and the kernel has rows for:
// nothing that moves a line break, so a decorated field measures, wraps and edits as it does
// without decorations.
extern const struct slice_list DECORATIONS_PAINT;
bool decorations_unsupported(const struct ast_attr *attr, struct lower_error *error);
// ---- contract/lower/src/disabled_look.rs -------------------------------------------------------

// The paint a disabled look is drawn in.
extern const struct slice_list DISABLED_LOOK_PAINT;
// Whether the element, as its classes expanded it, styles its own disabled state.
bool lower_lowerer_styles_disabled(struct lower_lowerer *self, struct ast_attr_list attrs, const struct types_scope *scope);
// The names `e` reads, and those with what its derives read in turn.
struct slice_set_slice_set_pair lower_lowerer_reads(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope);
// The names an expression reads from outside it: not a callback's parameters, a `match` arm's
// binding or a `let`'s name in its own scope (`bound`); a call reads its arguments, not its name.
void disabled_look_free_reads(const struct expr *e, struct slice_list *bound, struct slice_list *out);
// ---- contract/lower/src/disclosure.rs ----------------------------------------------------------

#define EXPANDED TEXT("aria-expanded")
bool disclosure_refuse(struct slice message, struct syntax_span span, struct lower_error *error);
struct ast_attr disclosure_attr(struct slice name, struct expr value, struct syntax_span span);
// The platform's indicator: a symbol that points along the line and turns down when the content
// shows. The symbol mirrors by writing direction. The symbol of Android and of Windows points
// down and turns up. As in a browser, a summary that its author lays out with `display` shows
// none.
struct ast_node disclosure_indicator(struct slice_option host, const struct expr *open, double gap, struct syntax_span span, uint32_t instance);
// What `a` is on the disclosure itself: nothing where the summary carries it, and the expanded
// state in a browser, which draws from it.
struct ast_attr_option_option disclosure_own(struct slice tag, const struct ast_attr *a, bool native);
// The disclosure's children, with the state and its action on the summary.
bool lower_lowerer_disclosure(struct lower_lowerer *self, struct slice_slice_option_pair arg1, struct ast_attr_list attrs, struct ast_node_list children, const struct types_scope *scope, struct syntax_span_u32_pair arg5, struct ast_node_list_option *out, struct lower_error *error);
// ---- contract/lower/src/editor_grammar.rs ------------------------------------------------------

// Authoritative Contract structural and expression keywords (single source from
// `contract_syntax`).
extern const struct slice_list EDITOR_GRAMMAR_KEYWORDS;
// ---- contract/lower/src/edits.rs ---------------------------------------------------------------

// The first word of `text` that is not a colour but names one, for a refused value. `colour` is
// whether the value is a colour: only then is a `-exact-` word that is no role (a typo, a UIKit
// name) read as a role meant, since `-exact-` also begins a length, a font and a corner shape.
struct role_edit_option edits_role_hint(struct slice text, bool colour);
// A role as it is written: Exact's with `-exact-`, CSS's by name.
struct slice edits_spelled(const struct color_role *role);
struct edits_fix_option edits_fix(struct slice word, bool colour);
// The same edit for a `word` that stands at `offset` in the whole value.
struct role_edit role_edit_shifted(struct role_edit self, size_t offset);
// The edit as the lead of the refusal of `attr="text"`.
struct slice role_edit_lead(const struct role_edit *self, struct slice attr, struct slice text);
// The edit as a clause after another refusal (`…; <clause>`).
struct slice role_edit_clause(const struct role_edit *self);
// The edit that fixes a refused attribute value, for the refusals whose fix is one (`None` for
// the rest): a colour that is a near role or the tint (`color="-exact-tint"` is
// `color="AccentColor"`), and a quoted number where the row wants a number (`font-weight="700"`
// is `font-weight=700`).
struct slice_option edits_value_edit(struct slice name, const struct expr *value, struct generated_style_id_list rows, const struct style_value_error *error);
// ---- contract/lower/src/entry.rs ---------------------------------------------------------------

// Whether this tier compiles eligible pure-display components into `component_defs`.
bool component_tier_compiles_defs(enum component_tier self);
// Whether this tier admits Slice-B `FRAMES_FORMAT_DIGEST` framed component tables.
bool component_tier_compiles_frames(enum component_tier self);
// Lower, reporting every independent refusal: each element and each of its attributes is lowered
// whatever its siblings' fate. `capture` selects the source sites to return; `profile` is the
// surface the plan is for. `warned` collects diagnostics using the same control appearance
// decisions as the plan.
bool entry_lower_all(const struct types_checked *checked, const struct analysis *_analysis, struct slice_option asset_root, struct capture_sites capture, enum profile profile, struct lower_error_list *warned, struct plan_sites_option_pair *out, struct lower_error_list *error);
// `lower_admitted` with explicit `ComponentTier`, `LowerOptions`, and optional design-server
// `LowerCapture` (`LLP 1243.003` D1).
bool entry_lower_admitted_with_options(const struct types_checked *checked, struct slice_option_json_ref_pair assets, struct capture_sites capture, enum profile profile, bool port, enum component_tier tier, struct lower_error_list *warned, bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context, struct lower_options options, struct lower_capture *capture_out, struct lowered_plan_sites_option_pair *out, struct lower_error_list *error);
// Lower with every component in `apart` expanded.
bool entry_lower_expanded(const struct types_checked *checked_ref, struct slice_option_json_ref_pair arg1, struct capture_sites_profile_component_tier_triple arg2, struct lower_error_list *warned, struct origin_origin *origin, struct lower_options options, struct lower_capture *capture_out, struct slice_set apart, struct entry_lowered *out, struct lower_error_list *error);
// Preserve the checked type of each remaining slot or keep the full plan.
struct types_checked_option entry_pruned(const struct types_checked *checked, struct capture_sites capture);
// A fallback expansion takes its declarations and types from the same check.
bool entry_check_inline(const struct types_checked *checked, struct capture_sites capture, struct types_checked *out, struct lower_error_list *error);
// ---- contract/lower/src/error.rs ---------------------------------------------------------------

// One refusal, as the plural result lowering returns.
struct lower_error_list error_err_one(struct slice id, struct slice message, struct syntax_span span);
bool error_err(struct slice id, struct slice message, struct syntax_span span, struct lower_error *error);
// The refusal of a count or index an author's source sizes that does not fit the instruction
// operand it becomes.
#define OPERAND_LIMIT TEXT("lower-operand-limit")
// `n`, a count or index the author's source sizes (a field index, a local, a parameter, an
// argument or member count), as the operand type `T` an instruction holds, or refused at `span`:
// never truncated. `what` is given the largest `T` and says what overflowed and what to change.
bool error_operand(size_t n, struct syntax_span span, struct slice (*what)(void *context, uint64_t), void *context, struct lower_error *error);
// One more local bound in the body being lowered, refused at `span` past the most a `LoadLocal`
// operand addresses.
bool error_next_local(uint16_t *locals, struct syntax_span span, uint16_t *out, struct lower_error *error);
struct lower_error_list error_merge_refusals(struct lower_error_list all, struct lower_error_list fatal);
// Keep each distinct diagnostic once in first-occurrence order.
struct lower_error_list error_distinct_errors(struct lower_error_list errors);
// ---- contract/lower/src/expr.rs ----------------------------------------------------------------

// The action that a command names with `then=`, and the values to pass it before the result.
struct slice_expr_list_syntax_span_triple_option expr_command_then(struct expr_list args);
// A host command's arguments in the order its hosts read them. `share`'s are named (LLP 1069.003
// D1) and lower as `(title, text, url, files)`, `None` for an absent one, so the plan's `Command`
// op stays positional.
struct expr_ref_list expr_command_args(struct slice name, struct expr_list args);
// `compile` an argument, or push `none` for an absent one.
bool expr_compile_or_none(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// Emit `e` onto `asm` in `scope` and return its type. `locals` counts inline-`match` bindings in
// force, so nested ones index the VM's locals stack correctly.
bool expr_compile(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// Motion tokens belong to returned values. Conditions, match subjects and arguments are ordinary
// expressions, even inside a motion shorthand.
bool expr_compile_value(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct types_scope *scope, uint16_t *locals, bool motion, struct types_ty *out, struct lower_error *error);
bool expr_prepare_value(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct types_scope *scope, struct types_ty_option *out, struct lower_error *error);
enum : size_t { MAX_FN_DEPTH = 32 };
enum : uint32_t { MAX_FN_EXPANSIONS = 4096 };
enum : uint32_t { MAX_FN_STEPS = 32768 };
bool expr_emit(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct types_scope *scope, uint16_t *locals, bool motion, struct types_ty *out, struct lower_error *error);
// `[a, b]` (LLP 1088 §9.1): the items, then `List n`.
bool expr_compile_list(struct lower_lowerer *l, struct asm_ *asm_, struct expr_list items, struct syntax_span span, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
bool expr_compile_member(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct expr *obj, struct slice field, struct syntax_span span, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
bool expr_compile_typed(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *value, const struct type_expr *ty, struct syntax_span span, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
bool expr_compile_name(struct lower_lowerer *l, struct asm_ *asm_, struct slice name, struct syntax_span span, const struct types_scope *scope, struct types_ty *out, struct lower_error *error);
bool expr_compile_template(struct lower_lowerer *l, struct asm_ *asm_, struct template_part_list parts, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
struct ref_types_ty_ref_pair_option expr_immutable_binding(struct lower_lowerer *l, const struct expr *arg, const struct types_scope *scope, uint16_t locals);
bool expr_argument_local(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *arg, const struct types_ty *want, const struct types_scope *scope, uint16_t *locals, struct ref *out, struct lower_error *error);
bool expr_compile_call(struct lower_lowerer *l, struct asm_ *asm_, struct slice name, struct expr_list args, struct syntax_span span, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
bool expr_compile_binary(struct lower_lowerer *l, struct asm_ *asm_, enum bin_op op, const struct expr *a, const struct expr *b, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
bool expr_compile_ternary(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct expr *c, const struct expr *a, const struct expr *b, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
bool expr_compile_opt_match(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *subject, struct slice var, const struct expr *some, const struct expr *none, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
bool expr_compile_let(struct lower_lowerer *l, struct asm_ *asm_, struct slice name, const struct expr *value, const struct expr *body, struct value_scope ValueScope, struct types_ty *out, struct lower_error *error);
// `sortBy(list, callback, direction?)` (@ref LLP 1116.016 §5): the list bound as the next local,
// then the roster's `sortBy` on that list, its keys (a `Map` of the callback over it) and whether
// it is descending:
//
// ```text
// <list> BindLocal; LoadLocal n; LoadLocal n; Map end <key> end:
// Bool desc; Call sortBy; DropLocal
// ```
//
// So each key is computed once, on the `Map`'s list step, and the call orders the items without
// running code.
bool expr_sort_by(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *list, const struct expr *callback, struct expr_list rest, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// `map(list, callback)` or `filter(list, callback)` (LLP 1017.003 D5): the list, then
// `Map`/`Filter` with the callback's body inline, the item and its index the next two locals,
// which the VM binds for each run.
bool expr_callback_call(struct lower_lowerer *l, struct asm_ *asm_, enum stdlib f, const struct expr *list, const struct expr *callback, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
struct types_ty expr_concat_type(const struct types_ty *a, const struct types_ty *b, bool track_maxima);
// A list's or a site's member count as its operand, refused at `span`.
bool expr_members(size_t count, struct syntax_span span, uint32_t *out, struct lower_error *error);
// ---- contract/lower/src/expr/records.rs --------------------------------------------------------

// `Shape(field=expr, …)` (LLP 1035.005.000 D3) and `base with { field: expr, … }` (LLP 1249 D3),
// checked already: each field's value in declaration order, then `Record`. An update binds its
// base once as a local and reads each kept field from there, compiling `base` once without
// re-inferring.
bool records_record(struct lower_lowerer *l, struct asm_ *asm_, struct slice shape, struct expr_list args, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
bool records_compile_record_update(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *base_expr, struct expr_list fields, struct syntax_span span, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// A record field's index as the `Field` operand, refused at `span` past the last index one
// instruction addresses.
bool records_field_operand(size_t index, struct slice field, struct syntax_span span, uint16_t *out, struct lower_error *error);
// ---- contract/lower/src/fetches.rs -------------------------------------------------------------

// The methods a declaration may name (LLP 1162.001 D1).
extern const struct slice_list FETCHES_METHODS;
struct lower_error fetches_fail(struct slice id, struct slice message, struct syntax_span span);
// The parameters a template may put in as text.
bool fetches_textual(const struct types_ty *ty);
// Each `{…}` of `template`, with its byte range, or why it has a stray brace.
bool fetches_expressions(struct slice template, struct slice_list *out, struct slice *error);
// `scheme://host[:port]`, lowercased, the default port left out, from the literal head of `url`;
// or why the head names no origin.
bool fetches_origin(struct slice url, struct slice *out, struct slice *error);
bool fetches_grant(struct slice url, bool serving, struct slice *out, struct slice *error);
// Whether `name` is an HTTP field name (RFC 9110 §5.6.2, a `token`).
bool fetches_token(struct slice name);
// The names referenced by a checked source declaration's headers.
struct slice_syntax_span_pair_list fetches_header_secrets(const struct source_decl *decl);
// Check one declaration against its parameters' types, `params`.
bool fetches_check(const struct source_decl *decl, struct types_ty_list params, struct fetch *out, struct lower_error_list *error);
bool fetches_paging(const struct source_decl *decl, const struct fetch *fetch, struct slice_option method, struct paging_option *out, struct lower_error *error);
// Where an action calls the named source, optionally including command sends.
struct syntax_span_option fetches_send_using(struct stmt_list body, struct slice name, bool commands);
// Check every `source` of `file`, and make each one a call uses the signature in `sources`: the
// calls' agreed one must be the declared one (`type-source-declared`). The checked requests of
// the used ones, by name.
bool lower_lowerer_declared_sources(struct lower_lowerer *self, const struct ast_file *file, struct slice_types_ty_list_types_ty_pair_map *sources, struct slice_fetch_map *out, struct lower_error_list *error);
// ---- contract/lower/src/fields.rs --------------------------------------------------------------

extern const struct slice_list FIELDS_TYPES;
bool fields_typed(const struct expr *value);
// Whether the element is a text field that defaults to the platform's.
bool fields_field(struct slice tag, struct ast_attr_list attrs);
// `::placeholder`'s `color` (LLP 1104 D3) colours a text field's placeholder, and only a text
// field has one.
struct slice_option fields_placeholder_refusal(struct slice name, struct slice tag, struct slice_option control);
// What an author may write for a placeholder's colour, and what to write (LLP 1104 D3): CSS's
// `::placeholder` block, and `color` alone in it.
struct slice_option fields_placeholder_hint(struct slice name);
// CSS UI 4 §7.2.1's appearance-disabling longhands that Contract has.
bool fields_disables(enum generated_style_id id);
// `appearance: textfield` (LLP 1116.007 D4) is CSS UI 4's compat keyword on a text field: the
// platform's field without a number field's stepper. On any other element it would be a quiet
// `none` to the hosts that read `auto` as the platform's control (a checkbox, a select, a date),
// so it is refused there with the word that does what its author meant.
const struct ast_attr *fields_textfield_elsewhere(struct ast_attr_list attrs);
// Called only for a final TextInput, after class merge and shorthand expansion. Excluded types
// and the Markdown editor always get `none`; an admitted default field gets no appearance binding
// unless devolved. Returns whether the resulting field uses the platform control font.
bool lower_lowerer_field_appearance(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, struct syntax_span span, struct bindings_row_list *bindings, bool *out, struct lower_error *error);
// ---- contract/lower/src/fieldset.rs ------------------------------------------------------------

#define GROUP TEXT("$fieldset")
bool fieldset_control(struct slice tag);
struct expr_option fieldset_condition(const struct types_scope *scope, struct syntax_span span);
bool fieldset_may_read_group(const struct ast_node *node, bool native);
struct ast_attr_list_option fieldset_inherit(bool native, struct slice tag, struct ast_attr_list attrs, const struct types_scope *scope, struct syntax_span span);
bool lower_lowerer_group_scope(struct lower_lowerer *self, struct ast_node_list children, const struct types_scope *scope, struct u32_option arm, struct syntax_span span, struct bindings_row_list *bindings, struct sites_origin_list_option *origins, struct group **out, struct lower_error *error);
bool lower_lowerer_has_form_controls(struct lower_lowerer *self, struct ast_node_list children);
bool fieldset_legend(const struct ast_node *node);
struct ast_node_ref_bool_pair_list fieldset_grouped(struct ast_node_list children, bool disabled);
// The children of an element in one or three parts, each with the scope it lowers in. The first
// legend escapes only its own fieldset: it lowers in the outer scope.
struct ast_node_list_types_scope_ref_pair_list fieldset_parts(struct ast_node_list children, const struct types_scope *outer, const struct group *group);
// ---- contract/lower/src/font_axes.rs -----------------------------------------------------------

// The `wght` and `wdth` ranges of an sfnt's `fvar`, or none for a static face; a file this cannot
// read has none either.
struct axes font_axes_read(struct u8_list bytes);
// ---- contract/lower/src/fonts.rs ---------------------------------------------------------------

bool lower_lowerer_declare_fonts(struct lower_lowerer *self, const struct ast_file *file, struct slice_option asset_root, struct lower_error *error);
// The declared families a node's `font-family` can name, for the face checks (`font_use`).
bool lower_lowerer_font_use(struct lower_lowerer *self, struct ast_attr_list attrs, struct font_use_list *out, struct lower_error *error);
// Literal choices use compiled stack ids. The host resolves runtime strings against installed and
// generic families (LLP 1019 D2).
bool lower_lowerer_family_code(struct lower_lowerer *self, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct plan_code *out, struct lower_error *error);
// An enum paired with an ordinary string widens to `string`. Check each arm in its own scope
// while its members are still known.
bool lower_lowerer_check_runtime_family(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope, struct types_ty_option ty, struct lower_error *error);
bool lower_lowerer_literal_arms(const struct expr *e);
bool lower_lowerer_literal_family_arms(const struct expr *e);
// A literal family's stack, declared as `font-family`'s are: `e`, a string, becomes the stack's
// number (stage 6 C's type and family tokens).
bool lower_lowerer_replace_family(struct lower_lowerer *self, struct expr *e, struct lower_error *error);
bool lower_lowerer_replace_arms(struct lower_lowerer *self, struct expr *e, struct lower_error *error);
// The families of `declared` a node's `font-family` (in `attrs`, its rows as lowered) can name,
// for the face checks: one for a literal, one per declared arm for a choice, each tuple's for a
// token. The design server's write check calls this too (`theme::rows`).
bool fonts_font_use(struct lower_cx *cx, struct slice_declared_font_map declared, struct ast_attr_list attrs, struct font_use_list *out, struct lower_error *error);
bool fonts_font_uses_declared_font(struct ast_attr_list attrs, struct measure_kind_slice_list_pair_option (*token_values)(void *context, struct slice), void *token_values_context, struct declared_font_option (*declared)(void *context, struct slice), void *declared_context, struct font_use_list *out, struct lower_error *error);
bool fonts_font_uses_unit(struct ast_attr_list attrs, struct measure_kind_slice_list_pair_option (*token_values)(void *context, struct slice), void *token_values_context, bool (*declared)(void *context, struct slice), void *declared_context, struct font_use_unit_list *out, struct lower_error *error);
void fonts_fold_constant_families(struct expr *value);
bool fonts_family_names(struct slice value, struct syntax_span span, struct slice_list *out, struct lower_error *error);
// Several pinned weights of one variable file become one face over their span, so the web
// declares one `@font-face` and fetches the file once. Every host draws a request inside a range
// at its own `wght` (LLP 1019 D2), so a weight between two of them is drawn as asked rather than
// at the nearer one; the declared weights draw as before. A span another face of the same style
// overlaps stays apart, since matching would then choose between them.
void fonts_join_pinned_weights(struct builder_face_list *faces, struct bool_list variable);
// ---- contract/lower/src/formats.rs -------------------------------------------------------------

// All calls on a web page read one keyboard, including calls inside components.
bool lower_lowerer_keyboard(struct lower_lowerer *self, uint32_t *out, struct lower_error *error);
void formats_time_zones(struct plan_builder *builder, const struct expr *zone);
// The arguments of a format up to and including its zone, given by name, and how many they are: 0
// for an offset in minutes, which compiles as written.
//
// Each instant takes the zone's own offset. `formatDay` has one offset for two instants, so `now`
// moves by the difference and keeps its local day.
bool formats_zoned(struct lower_lowerer *l, struct asm_ *asm_, enum stdlib f, struct expr_list args, const struct types_scope *scope, uint16_t *locals, size_t *out, struct lower_error *error);
// The record's fields, in order.
extern const struct slice_list FORMATS_FIELDS;
extern const struct used_fields USED_FIELDS_ALL;
void used_fields_select(struct used_fields *self, struct slice style);
struct slice_json_map formats_locales(void);
// The listed locale a table's tag formats as: RFC 4647 lookup without case (`de-CH-x`, `de-CH`,
// `de`), as a table is chosen for a viewer.
struct slice_option formats_lookup(struct slice tag);
// A listed locale's fields, its parents' (the tag less its last subtag) under its own; a list of
// the parent's length is patched by index.
struct json formats_fields(struct slice name);
void formats_join(const struct json *value, size_t depth, struct builder *out);
// Each table's record, in `tables` order, when some table formats otherwise than `en`, which the
// runner's own `en-US` forms print (LLP 1054.000.003 D6); `None` when none does.
struct slice_list_option formats_records(struct slice_list tables);
struct slice_list_option formats_records_for(struct slice_list tables, struct used_fields selected);
// ---- contract/lower/src/frames.rs --------------------------------------------------------------

bool frames_check(struct slice tag, struct expr_list positional, struct ast_attr_list attrs, struct lower_error *error);
// Whether `path` names a file under one of the app's own roots, which a capture writes (@ref LLP
// 1069.002 D7): `app:/data/…`, `app:/cache/…` or `app:/tmp/…`, with no `.` or `..` part.
bool frames_app_file(struct slice path);
// A literal id a frame command names must be an iframe's, and a `postMessage` must not name a
// partitioned one's.
bool frames_check_command(struct ast_node_list view, struct slice name, struct expr_list args, struct lower_error *error);
// ---- contract/lower/src/functions.rs -----------------------------------------------------------

struct fn_budget fn_budget_new(const struct ast_file *file, const struct ast_component *root, const struct components_admit_prepared *compiled, const struct types_shapes *shapes);
// Count one more call of `name`, inside the `fn`s that are being expanded.
bool fn_budget_enter(struct fn_budget *self, struct slice name, struct syntax_span span, struct lower_error *error);
bool fn_budget_charge(struct fn_budget *self, uint32_t steps, struct syntax_span span, struct lower_error *error);
bool fn_budget_too_large(const struct fn_budget *self, struct slice limit, struct syntax_span span, struct lower_error *error);
// Where a body reads a parameter that holds `ty`.
struct opcode_u16_type_kind_triple functions_read_at(struct ref at, const struct types_ty *ty);
enum type_kind functions_kind(const struct types_ty *ty);
bool functions_call(struct lower_lowerer *l, struct asm_ *asm_, const struct fn_decl *f, struct syntax_span span, struct types_ty *out, struct lower_error *error);
// Whether the app can read the HTML of a paste: some value's `html`, or an event that it sends to
// a source, whole or inside another value. A host reads the clipboard's HTML only where the
// plan's `ClipboardEvent` has the field.
bool functions_reads_paste_html(const struct ast_file *file, const struct types *types);
// ---- contract/lower/src/gesture_handlers.rs ----------------------------------------------------

// A gesture's spring moves `scale` as one factor on every host.
bool lower_lowerer_check_factors(struct lower_lowerer *self, const struct ast_attr *scale, const struct types_ty *ty, struct ast_attr_list siblings, const struct types_scope *scope, struct lower_error *error);
void lower_lowerer_check_gesture_handlers(struct lower_lowerer *self, struct ast_attr_list expanded, struct syntax_span span, struct event_kind_u32_plan_code_list_triple_list handlers);
// ---- contract/lower/src/grouped.rs -------------------------------------------------------------

// Every `(tag, arm)` that owns a lifted state, resource or mutation, each lowered in its arm's
// scope (`arm_scopes`).
struct u32_u8_pair_set grouped_declaration_arms(const struct expanded *ex);
// The colours the sheet writes that are one role on every platform (LLP 1095 D2, LLP 1115 §3, LLP
// 1115.000 D3.1): its labels. The ones a platform chooses (the ground, a card's fill, the
// separator, a header's ink, a destructive row's, a symbol's and a checkmark's tint, which in
// UIKit's list is `AccentColor`: the nearest `accent-color` or else the platform's tint) are
// metrics. No row of the sheet is written (LLP 1115.000 D2), so a host that draws the platform's
// own list reads each as unsaid (`kernel/src/grouped.rs`): the values have no second copy.
#define GROUPED_LABEL TEXT("-exact-label")
#define SECONDARY TEXT("-exact-secondary-label")
#define TERTIARY TEXT("-exact-tertiary-label")
// The sizes the sheet writes are text styles (LLP 1115 D3, LLP 1115.000 D3.3), so its text
// follows the root font size as a hand-built list's follows the platform's body size: a row and a
// header at the body style (17 on iOS at the default size, 13 on the Mac, 16 on the web), a
// second line at the subheadline (15, 11, 14). A footer's is the platform's choice of style, a
// metric.
#define GROUPED_BODY TEXT("-exact-body")
#define SUBHEADLINE TEXT("-exact-subheadline")
// The style a grouped list's attributes ask for: `None` for any other element, and for a `list`
// of its author's own rows (`listStyle="none"`). `listStyle` is a literal on `list` (it decides
// what the node is); a list's `appearance` is no projection choice and is refused, naming
// `listStyle`.
bool grouped_style(struct slice tag, struct ast_attr_list attrs, struct slice_option *out, struct lower_error *error);
// `style` with the words after it.
bool grouped_looks(struct slice tag, struct ast_attr_list attrs, struct look_option *out, struct lower_error *error);
// A sheet row's name mark: the lowering takes marked rows out before an element's classes and
// puts them under them (`split`), so a class, like an attribute, replaces the sheet. No authored
// name can carry it.
#define GROUPED_MARK TEXT("ua:")
#define LOWER_GROUPED_ROW TEXT("ua:grouped-row")
// What the sheet says of the platform's separator: `true` on the row it is under, `false` on the
// title it starts at (`title::line_start`). The lowering sets `groupedRowSeparator`, which no
// author can write.
struct bool_option grouped_row_separator(struct ast_attr_list attrs);
// Rows and their detail accessories belong to the grouped list's press face, unless the author
// explicitly requests a native button (LLP 1104 D2).
struct slice_option grouped_button_context(struct ast_attr_list attrs);
struct ast_attr grouped_attr(struct slice name, struct expr value, struct syntax_span span);
// Remove the grouped-row sheet from a native button's face (LLP 1069.011 D5).
struct ast_node_list_option grouped_unsheet(struct ast_node_list children);
// An element's sheet rows, unmarked, and its other attributes when it has any sheet rows.
struct ast_attr_list_ast_attr_list_option_pair grouped_split(struct ast_attr_list attrs);
struct ast_attr grouped_s(struct slice name, struct slice value, struct syntax_span span);
struct ast_attr grouped_n(struct slice name, double value, struct syntax_span span);
// Row `name` at the metric `metric`.
struct ast_attr grouped_m(struct slice name, struct slice metric_name, struct syntax_span span);
// The metric `metric_name` as a value.
struct expr grouped_mv(struct slice metric_name, struct syntax_span span);
bool grouped_may_cover_viewport(struct ast_node_list roots);
// The list's own sheet, before its author's rows; `listStyle` is always written, so a host finds
// a grouped list by its prop.
struct ast_attr_list grouped_list_rows(struct inset_sheet list, struct syntax_span span, bool cover, struct ast_attr_list attrs, struct ast_node_list children);
// A direct projection wins. Otherwise a class choice supplies a literal projection only when the
// two arms agree.
bool grouped_choice(struct ast_attr_list attrs, struct ast_attr_list a, struct ast_attr_list b, bool *out, struct lower_error *error);
struct ast_attr_list grouped_side_rows(struct ast_attr_list attrs, struct ast_attr_list class, struct syntax_span span);
bool lower_lowerer_class_with_sides(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_attr_list class, struct syntax_span span, struct ast_attr_list *out, struct lower_error *error);
bool grouped_class_rows_expand(const struct grouped_class_rows *self, struct ast_attr_list attrs, struct slice_ast_attr_list_pair_option *out, struct lower_error *error);
struct ast_attr_list grouped_class_rows_own(const struct grouped_class_rows *self, struct ast_attr_list attrs);
// What an element's class writes.
struct ast_attr_list grouped_class_rows_classed(const struct grouped_class_rows *self, struct ast_attr_list attrs);
// What an element's class and then its own attributes write; the last of a name counts.
struct ast_attr_list grouped_class_rows_written(const struct grouped_class_rows *self, struct ast_attr_list attrs);
// The list's children with the sheet written into them: each `section`'s header, footer and rows,
// its rows wrapped in one `column` (the rounded group the web draws; UIKit's section). `class`
// finds the rows a section's `class` gives it.
bool grouped_sections(struct inset_sheet list, struct ast_node_list children, struct grouped_class_rows class, struct u32_u8_pair_set declaration_arms, struct ast_node_list *out, struct lower_error *error);
bool grouped_is(const struct ast_node *node, struct slice name);
bool grouped_section(struct inset_sheet list, const struct ast_node *node, bool first, struct grouped_class_rows class, struct u32_u8_pair_set declaration_arms, struct ast_node *out, struct lower_error *error);
// A `symbol:` image source's Apple name, as the kernel names it; a source a template writes
// (`symbol:${name}`) is `NAMED_SYMBOL`.
struct slice_option grouped_symbol(struct lower_cx *cx, const struct ast_node *node);
// An accessory's image (D4): the chevron or the checkmark UIKit draws.
struct slice_option grouped_accessory(struct slice apple);
struct ast_node grouped_with(const struct ast_node *node, struct ast_attr_list sheet);
// A field whose authored `flex` is a number alone (`flex=1`, CSS's `1 1 0%`) with no `flex-basis`
// after it, written as its grow and shrink: the row's sheet keeps the basis. `None` for any other
// field.
struct ast_node_option grouped_grown_field(const struct ast_node *node);
// `yes` where the boolean attribute `name` is true, else `otherwise`; a bound one chooses as it
// changes.
struct expr grouped_by_flag(struct ast_attr_list attrs, struct slice name, struct slice yes, struct expr otherwise, struct syntax_span span);
// `by_flag` between two values.
struct expr grouped_flagged(struct ast_attr_list attrs, struct slice name, struct expr yes, struct expr otherwise, struct syntax_span span);
// The sheet's request for the platform's separator under a row.
struct ast_attr_option grouped_separator(bool separated, struct syntax_span span);
// A row and its direct parts: a cell's metrics (on iOS 52 high, 16 in, the text at 56 after an
// icon; on the Mac 36 high with 10 around its content), its separator, the icon, a value or
// subtitle in the secondary colour, an accessory's size and colour, and what a `destructive` row
// is: red text where the platform's list shows that, the platform's push button where its form
// shows one (the Mac's, LLP 1115.002 D6). A grouped list's row: the sheet's rows, without the
// look of an element that yields it to the row (`row_look`).
struct ast_node grouped_row(const struct ast_node *node, bool separated, struct grouped_class_rows class);
// A `details` is one row: its summary is the cell, and its content stands under it at the cell's
// inset. On iOS a line stands between the two, as between UIKit's cells. The other hosts have
// none.
struct ast_node grouped_disclosed(const struct ast_node *node, bool separated, struct grouped_class_rows class, struct ast_attr_list sheet);
// Lay a native `summary` out under its author's own rows, with the label beside the indicator if
// it is `drawn`. A cell has its layout. The result is the gap between the children.
double grouped_summary(struct ast_attr_list *attrs, bool drawn, struct slice_option host, struct syntax_span span);
struct ast_node grouped_styled(const struct ast_node *node, bool separated, struct grouped_class_rows class);
// ---- contract/lower/src/grouped/actions.rs -----------------------------------------------------

// Whether a row's shown parts are an action cell's: one text, a symbol that is no accessory
// before it at most. A symbol an `if` shows (every branch a symbol or nothing) is one before it
// at most too. The sheet's word on whether a grouped `button` row is an action cell, which the
// lowering sets as `groupedAction`, no author can write, and the kernel takes over the shape it
// sees (`GroupedRow::action`): the sheet sees every state of the source, a choice row's mark and
// an `if`'s two branches, where the kernel sees the one that shows.
#define ACTION_MARK TEXT("ua:grouped-action")
// The mark for a `button` row (`button`), saying `acting`.
struct ast_attr_option actions_mark(bool button, bool acting, struct syntax_span span);
// The sheet's word on a row's attributes, if it gave one.
struct bool_option actions_said(struct ast_attr_list attrs);
bool actions_action_cell(struct lower_cx *cx, struct ast_node_list children);
// A symbol that is no accessory, or an `if` whose every branch shows one such at most.
bool actions_leading(struct lower_cx *cx, const struct ast_node *node);
// @ref LLP 1116.019 D6 — a forward chevron anywhere in a row is the platform's disclosure ink, as
// a hand-built row draws its accessory (UIKit's is `tertiaryLabel`: measured `#c5c5c7` on a white
// cell, iOS 27), and a `link` that ends in one is a row that pushes, in the label's colour rather
// than a link's. The chevron's is its `color`, the ink a symbol is drawn in (LLP 1081 stage 2),
// so a colour its author wrote on it wins, and one on the link does not reach it, as UIKit's
// disclosure stays grey in a row of any colour. Sheet rows, so the author's win.
struct ast_node actions_disclosure(struct lower_cx *cx, const struct ast_node *node);
// Whether a node is the platform's chevron.
bool actions_chevron(struct lower_cx *cx, const struct ast_node *arg1);
// Whether a row's last shown child is the chevron: the symbol itself, or an `if` whose every
// branch shows that symbol or nothing, and one shows it.
bool actions_ends_in(const struct ast_node *node, bool (*chevron)(void *context, const struct ast_node *), void *context);
// A generated disclosure shares the destination's span. An authored one has its own span even
// when a condition hides it.
struct slice actions_disclosure_source(struct lower_cx *cx, struct ast_node_list children, struct syntax_span row);
// Only a standard destination gets an implied accessory: a title, or the title and value of a
// `dl`. Custom rows keep their authored layout, including any conditional disclosure.
struct ast_node_option actions_setting_row(struct grouped_class_rows class, const struct ast_node *node);
// ---- contract/lower/src/grouped/cell.rs --------------------------------------------------------

// A row's shown parts between a leading symbol and its trailing accessories.
struct ast_node_list cell_texts(struct lower_cx *cx, struct ast_node_list children);
// Whether `nodes` show one text or two: a cell's title and its value or subtitle.
bool cell_lines(struct ast_node_list nodes);
// Whether a row's parts are one `column` of one or two texts between its ends: the subtitle cell.
// A `column` in any other row is the author's.
bool cell_text_stack(struct lower_cx *cx, struct ast_node_list children);
// Whether to apply the sheet's standard label defaults.
bool cell_standard(struct lower_cx *cx, struct ast_node_list children);
// Where and how a row's author lays it out in another way than the sheet does.
struct syntax_span_slice_pair_option cell_own_layout(struct ast_attr_list written);
// Whether `node` shows a text, at any depth.
bool cell_worded(const struct ast_node *node);
// Explain the sheet's decision at the authored child. `value::boxed` holds a pair in a row at the
// outer row's span.
bool cell_value_row(struct lower_cx *cx, const struct ast_node *row, struct ast_attr_list expanded, struct slice *out, struct syntax_span_slice_pair *error);
// How many texts `nodes` show, fewest and most, an `if` or a `match` showing one of them
// included; `None` when anything else is among them.
struct size_size_pair_option cell_text_lines(struct ast_node_list nodes);
// Whether a row's part is a column of one shown text.
bool cell_one_line(const struct ast_node *node);
// Whether a row's part is lines stacked in the row: a shown element that lays out as a column
// around two parts or more (a column with nothing in it is a box, as a cover's placeholder is).
// `part` reads an `if` through.
bool cell_stacks(const struct ast_node *node);
// A grouped row takes the cell's vertical padding unless it, or its subtitle column, is known to
// write a box.
struct ast_attr_list cell_row_padding(struct lower_cx *cx, struct ast_attr_list row, struct ast_node_list children, struct grouped_class_rows class, struct syntax_span span);
// A subtitle-shaped column keeps its text spacing, and takes the cell's block padding unless it
// or its row is known to write a box.
struct ast_node cell_column(const struct ast_node *node, struct ast_attr_list row, struct grouped_class_rows class);
// `node` with `f` applied to each element it is or holds through `if`, `for`, `match`, `let`, and
// `with style`.
bool cell_over(const struct ast_node *node, bool (*f)(void *context, const struct ast_node *, struct ast_node *out, struct lower_error *error), void *context, struct ast_node *out, struct lower_error *error);
// Whether `node` is or holds a `header` or `footer` among the rows.
struct stray_option cell_stray_label(const struct ast_node *node);
// ---- contract/lower/src/grouped/count.rs -------------------------------------------------------

// The hosts whose rows place a count.
extern const struct slice_list COUNT_HOSTS;
// The text that `Count` draws.
bool count_text(const struct ast_node *node);
// Whether `node` is a count, or a condition or `match` between one and nothing.
bool count_is(const struct ast_node *node);
// Keeps a title on one line, cut where the count needs the room.
struct ast_attr_x3 count_cut(struct syntax_span span);
// Each `Count` that `host` does not place, or that is not the last part of a link's row, at its
// call. An arm of `exactPage().platform` counts only on the hosts that show it. Without a host
// the place must be right on each of them.
struct lower_error_list count_refusals(const struct expanded *ex, const struct ast_file *file, struct slice_option host);
// Collects each count's instance, and whether its place is right.
void count_walk(struct ast_node_list nodes, enum count_at at, struct style_decl_list styles, struct u32_bool_map *found);
// The count after the title in a link's row, where only a chevron follows it.
const struct ast_node *count_placed(struct ast_node_list children);
// ---- contract/lower/src/grouped/inputs.rs ------------------------------------------------------

// Whether a row lays out as a column: a `column`, or a row whose authored `flex-direction` is a
// literal column; a `button`'s parts stay a row.
bool inputs_column_row(struct slice tag, struct ast_attr_list attrs);
// An `input`'s literal `type`, lowercased; `text` when it has none.
struct slice_option inputs_input_type(const struct ast_node *node);
// Whether an `input` is a switch: a checkbox written with HTML's word `switch`, or
// `role="switch"` (LLP 1069.001 D1, D3).
bool inputs_switch(const struct ast_node *node);
struct inputs_field_option inputs_field_kind(const struct ast_node *node);
// A row of a label and the field after it, written as such: its first shown part a `text`, and a
// text, date or time `input` or a `select` among the rest.
struct inputs_field_option inputs_field_beside_label(struct slice tag, struct ast_node_list children);
// Whether an `input` is a field of text: one line a person types into.
bool inputs_text_field(const struct ast_node *node);
// Whether an element is written `display="none"`.
bool inputs_hidden(const struct ast_node *node);
void inputs_automatic_switch(struct ast_node_list *parts, bool labelled);
// ---- contract/lower/src/grouped/inset.rs -------------------------------------------------------

// `listStyle`'s styles (LLP 1084 D2), UIKit's three list appearances.
extern const struct slice_list STYLES;
bool inset_look(struct slice written, struct syntax_span span, struct look *out, struct lower_error *error);
// The two margins below a windowed section, which its footer's conditions choose between. Only
// the sheet can write these names.
struct expr_ref_x2_option inset_section_bottoms(const struct expr *value);
// The space that a list itself leaves around its sections. A class or a media query that sets
// none leaves it as it is.
struct generated_style_id_expr_pair_list inset_list_space(struct look look, struct ast_node_list children, struct syntax_span span);
#define CARD_INSET TEXT("cardInset")
bool inset_sheet(struct slice tag, struct ast_attr_list attrs, struct inset_sheet_option *out, struct lower_error *error);
// The style and its words, for `exact inspect`. `None` for a style alone.
struct slice_option look_variant(struct look self);
// Where the list first uses what a host can lack: a word of its `listStyle`, or the `strong` of a
// prominent heading.
struct slice_syntax_span_option_pair_x2 look_uses(struct look self, struct ast_attr_list attrs, struct ast_node_list sections);
// Give the rows, headers and footers of a list the inset that widens to the readable width. A row
// keeps its own width, so a press, a swipe and the highlight still reach across the list. Its
// line and its symbol start at its text, and follow it.
void inset_widen(struct ast_node_list *nodes);
// The metric for a section's margin on a side without a label.
struct slice inset_sheet_gap(struct inset_sheet self, struct slice side);
// Whether a label is a prominent heading. A plain list has none.
bool inset_sheet_heads(struct inset_sheet self, struct ast_node_list label);
struct ast_attr inset_sheet_margin(struct inset_sheet self, struct slice side, struct slice edge, struct syntax_span span);
struct ast_attr inset_sheet_padding(struct inset_sheet self, struct slice side, struct syntax_span span);
// ---- contract/lower/src/grouped/lines.rs -------------------------------------------------------

// A stack of lines in a row that is not the subtitle cell, with `sheet` (its margins): its texts
// are drawn as the subtitle cell draws its lines (LLP 1116.000 D3.2), the first a title in the
// row's size and colour, a later one the subheadline in the secondary colour. It is presentation
// left unsaid, which is the platform's (LLP 1115): a text's own `font`, `font-size` or `color`
// replaces the row it names, as the author's rows replace the sheet's, and so does the stack's
// own (`stack_lines`).
struct ast_node lines_stack_of_lines(const struct ast_node *node, struct ast_attr_list sheet);
// A title over a subtitle: the platform's subtitle cell (UIKit's has 15 above and below), the
// second line the subheadline in the secondary colour.
struct ast_node lines_subtitle(const struct ast_node *node, struct expr padding);
// A subtitle stack's lines: the title in the row's size and colour, the second line the
// subheadline in the secondary colour. A size or colour the stack's author wrote (`own`, its
// rows) reaches its lines, which the sheet's would otherwise replace; a class or a style may say
// either.
struct ast_node_list lines_stack_lines(struct ast_node_list children, struct ast_attr_list own);
// ---- contract/lower/src/grouped/messages.rs ----------------------------------------------------

// LLP 1116.014 D1: the edit that puts a `header` or `footer` where UIKit draws one. Its words may
// change (`text (on ? "A" : "B")`), and a `footer` may hold a text only while a condition does
// (`conditional_footer`).
struct slice messages_stray_message(const struct stray *stray);
// The edit for a chain of texts that `attr` keeps from being one.
struct slice messages_differs(struct slice tag, struct slice arm, const struct ast_attr *attr, enum how how);
// LLP 1116.018: the edit for a `header` or `footer` that holds more than one `text`. A repair
// told only the rule moved or dropped the status a chain of texts showed; this names the edit
// that keeps every arm, and where it goes.
struct slice_syntax_span_pair messages_label(struct slice tag, struct ast_node_list children, struct syntax_span span);
struct slice messages_shape(struct slice tag, struct ast_node_list children);
// A column keeps each header label independent. A conditional label still chooses one text at a
// time.
bool messages_text_label(struct slice tag, struct ast_node_list children);
// The tag that every arm of a label's chain has: `strong` for a prominent heading.
struct slice messages_arm_tag(struct slice tag, const struct ast_node *chain);
// Whether a header's label is a prominent heading, in every case of a chain.
bool messages_prominent(struct ast_node_list label);
// The two arms of an `if` or a `match`.
struct ast_node_list_ast_node_list_pair_option messages_arms(const struct ast_node *node);
// Whether a condition can leave `nodes`, a label's children or an arm of its chain, without a
// text.
bool messages_partial(struct ast_node_list nodes);
// Whether `nodes` show a text, by the chain's own conditions.
struct expr messages_shown(struct ast_node_list nodes, struct syntax_span span);
// Whether a `conditional_footer` has its text, read from the section. `None` when a condition
// stands in an arm with declarations of its own, whose names the section cannot read.
struct expr_option messages_footer_shown(const struct ast_node *footer, struct u32_u8_pair_set declaration_arms);
// LLP 1116.017 D3: a `footer` whose chain leaves some case without a text is in the section only
// while there is one. The rows stay outside the condition, so a field among them keeps its node.
// `spaces` are the boxes below the footer, and in its place while there is none.
struct ast_node_option messages_conditional_footer(const struct ast_node *label, const struct ast_node_x2 *spaces, struct u32_u8_pair_set declaration_arms);
// Whether `c` is a `header` or `footer` that lowering writes anew (`fold_label`,
// `conditional_footer`) when it labels a grouped list's section: the design server's write check
// leaves its rows to the build (`theme::scan`).
bool messages_folds(const struct ast_node *c, struct u32_u8_pair_set declaration_arms);
// LLP 1116.017 D3: a `header` or `footer` whose one child is an `if` / `else if` / `else` chain,
// every arm one `text` (in a `header`, or every arm one `strong`) with the same literal
// attributes, is that one label with its words chosen by the same conditions in order, and its
// `testId` too when the arms' differ. A `match` among them is read as an `if` is, its words
// chosen by a `match` expression. `None` leaves the label as written. A chain is not folded away
// when one of its arms owns a declaration (`declaration_arms`): what the arm owns would go with
// it.
struct ast_node_option messages_fold_label(const struct ast_node *label, struct u32_u8_pair_set declaration_arms);
// `fold_label` of any chain: a case without a text has the empty string.
struct ast_node_option messages_folded(const struct ast_node *label, struct u32_u8_pair_set declaration_arms);
// The chain's words as one expression, with the attributes of its one `label`.
bool messages_fold(const struct ast_node *node, struct slice label, struct expr_ast_attr_list_syntax_span_triple *out, struct unfolded *error);
// What `node` chooses between, as one expression. A `match`'s is a `match` expression, its arm's
// name bound in the `some` value as in the `some` arm.
struct expr messages_choose(const struct ast_node *node, struct expr yes, struct expr no);
// The one text's `testId`, and its place among the attributes. It draws nothing, so each arm
// keeps its own. An empty one names no node, as on an arm without one.
struct size_ast_attr_pair_option messages_test_id(const struct ast_node *node, struct size_ast_attr_pair_option_x2 ids);
// The first attribute that keeps `a` and `b` from being the same names with the same literal
// values, so that one text cannot carry both. A later style can override an earlier one, so their
// order counts.
struct ast_attr_ref_how_pair_option messages_difference(struct ast_attr_list a, struct ast_attr_list b);
struct slice_option messages_literal(const struct expr *e);
bool messages_same_literal(const struct expr *a, const struct expr *b);
// ---- contract/lower/src/grouped/native.rs ------------------------------------------------------

// The sheet rows a native button takes (LLP 1069.011 D6), for a row whose class made it one: its
// inset and height, and nothing it refuses. `margins` says whether its author wrote a horizontal
// margin.
void native_rows(struct ast_attr_list *sheet, bool margins);
// Whether an element's rows say a horizontal margin: then its author places it in its row, and
// the sheet's widest for a native button gives way.
bool native_margins_said(struct ast_attr_list attrs);
// A native button row's widest for its leading inset `inset`: the card less that inset
// (`grouped-button-max-width`), so a row its author makes as wide as the card stays in it.
struct expr native_widest(const struct expr *inset);
// A native button row's sheet (LLP 1069.011): the platform's control, at the row's inset, no
// wider than the card less its insets, and the height a row's button has. Where a platform's form
// shows a button at its own size (the Mac's, LLP 1115.002 D6), its margins and its place are
// metrics too, and are no row elsewhere.
struct ast_attr_list native_row(struct syntax_span span, bool margins);
// ---- contract/lower/src/grouped/pair.rs --------------------------------------------------------

// Marks the box around a laid out pair.
#define PAIR_PAIR TEXT("ua:grouped-pair")
// Whether `node` is a laid out pair.
bool pair_marked(const struct ast_node *node);
// Where a `link` or `row` holds its pair, with nothing but a leading symbol and a trailing
// accessory beside it.
struct size_option pair_place(const struct ast_node *row, struct grouped_class_rows class);
// Whether a row ends in its pair, so that it has no accessory of its author's.
bool pair_ends(const struct ast_node *row, struct grouped_class_rows class);
// `row` with its pair laid out as a value cell, if it has one.
struct ast_node_option pair_laid_out(const struct ast_node *row, struct grouped_class_rows class);
// The `dl`'s own tag and margins. A browser gives it a margin above and below.
void pair_described(struct slice *tag, struct ast_attr_list *attrs, bool native, struct syntax_span span);
// The `dt` or the `dd`. The title grows to push the value to the far edge. Beside a value that
// its author cuts to a line it does not shrink, since a fraction of a point breaks a word.
void pair_column(struct ast_node *part, bool title, bool keeps, bool native);
// ---- contract/lower/src/grouped/part.rs --------------------------------------------------------

size_t count_low(const struct count *self);
// Whether `node` has a width and no text.
bool part_artwork(const struct ast_node *node, struct grouped_class_rows class);
struct ast_node part(const struct ast_node *child, struct part_place at, struct count *texts);
// ---- contract/lower/src/grouped/required.rs ----------------------------------------------------

#define REQUIRES TEXT("requires")
// `placed` says whether a grouped list lays this row out, and `native` whether the platform draws
// it as a button instead.
bool lower_lowerer_check_required_row(struct lower_lowerer *self, const struct ast_node *row, struct ast_attr_list attrs, struct ast_attr_list expanded, bool placed, bool native, struct lower_error *error);
// ---- contract/lower/src/grouped/shadow.rs ------------------------------------------------------

#define SHADOW_SECTION TEXT("$grouped-shadow-section")
#define SHADOW_CARD TEXT("$grouped-shadow-card")
// Keep `class` on both boxes so its rows retain their source and edit scope. The marks select
// that class's rows before ordinary attribute lowering.
struct bool_option shadow_part(struct ast_attr_list attrs);
struct ast_attr shadow_mark(bool card, struct syntax_span span);
bool shadow_keeps(const struct ast_attr *a, bool card);
void shadow_class_rows(struct ast_attr_list *rows, bool card);
bool shadow_is_shadow(const struct ast_attr *a);
bool shadow_moves_to_card(const struct ast_attr *a);
// Runner-known predicates follow their shadow for the ordinary state fold. Host-known states stay
// on the section; hosts project only their shadow.
struct ast_attr_list shadow_card(struct ast_attr_list attrs, struct ast_attr_list authored);
struct ast_attr shadow_transition(const struct ast_attr *a, bool card);
struct expr shadow_select(const struct expr *value, bool card);
// A shadow track needs the card's underlying value and paint target on every host.
bool shadow_check_animations(struct ast_attr_list attrs, struct slice_property_property_list_map keyframes, struct lower_error *error);
// ---- contract/lower/src/grouped/title.rs -------------------------------------------------------

// Where among `children` the row's title button stands, if it has one: the first `button` or
// `link` with only symbols and inputs shown before it, whose shown face is texts and symbols, one
// text at least, and with a shown text after it among the row's parts. An `if` counts by its
// arms, as `leading` has it: each arm passes, and the face has a text if one arm does.
struct size_option title_button(struct lower_cx *cx, struct ast_node_list children);
// The title button's sheet: the list's press face, as a button row is, so its words are the row's
// title in the label's colour rather than a native button's tint; it grows as a title does (the
// Mac's push button does not), and its face is at the leading edge and in the middle of the row's
// height.
struct ast_node title_face(const struct ast_node *node);
// UIKit's cells and the web's rows start the line at the title. On the Mac a `List` does and a
// grouped `Form` does not: its line has the row's inset at both ends whatever leads the row, also
// under SwiftUI's `listRowSeparatorLeading` (macOS 27.3). The other hosts draw no separator.
enum title_follow title_follow_on(struct slice_option platform, struct slice style);
// Where among `children` the title stands that the row's separator starts at: the first shown
// part after the row's artwork, if that is a `text` or a column of texts. A control before the
// title leaves the line where the host puts it.
struct size_option title_line_start(struct ast_node_list children, struct grouped_class_rows class);
// Whether `node` is artwork before a title: a picture, a box of nothing but pictures, or a tile
// with a width and a height and no control in it (an avatar's initials are not the title).
bool title_leads(const struct ast_node *node, struct grouped_class_rows class);
// Whether `node` is a `text` or a column with a text of its own, in each arm of an `if`.
bool title_titles(const struct ast_node *node);
// `node`, or each arm's title in it, marked as the start of the row's separator.
struct ast_node title_starts_line(const struct ast_node *node);
// ---- contract/lower/src/grouped/value.rs -------------------------------------------------------

// `parts` with the title and the value after it boxed, where `counts` (each part's texts before
// and after it) say the title is a `column` or a text, and the value the text straight after it.
// An `if` can choose either text. `align` is the `align-items` that the author gave the row. Two
// texts that both grow or both have a `width`, and a title that does not grow, are the author's
// layout.
struct ast_node_list value_boxed(struct ast_node_list children, struct ast_node_list parts, struct count_count_pair_list counts, struct grouped_class_rows class, struct ast_attr_option align, bool lines, struct expr grow, struct syntax_span span);
bool value_uikit(struct grouped_class_rows class);
// In a UIKit value cell the symbol belongs to the label. Only the accessory stands beside both
// lines. A portable plan can run on UIKit.
void value_label(struct ast_node_list *parts, struct grouped_class_rows class, struct syntax_span span);
// The box around a title and its value.
struct ast_attr_list value_box_rows(struct expr grow, struct syntax_span span, bool pair, struct grouped_class_rows class);
// Whether an attribute says how wide its element is in its row.
bool value_width(const struct ast_attr *a);
// What the author wrote on `node`, or on the texts that an `if` chooses from.
struct ast_attr_list value_written(const struct ast_node *node, struct grouped_class_rows class);
// Whether a text with these rows is cut where it is longer than its line or lines.
bool value_cut(struct ast_attr_list rows);
// Whether the author wrote how wide `node` is in its row.
bool value_sized(const struct ast_node *node);
// Whether the author wrote that `node` grows in its row: a `flex` or `flex-grow` other than none
// or zero, or one computed.
bool value_grows(const struct ast_node *node);
// Whether an attribute lets its element grow in its row; `None` for any other attribute.
struct bool_option value_growth(const struct ast_attr *a);
// ---- contract/lower/src/handlers.rs ------------------------------------------------------------

// `toggle` written on an element that neither opens nor closes. HTML fires `toggle` at a popover
// as it opens or closes, never at the button that opens it, so on another element the handler
// would never run. On a `button` it would also cost the button its native face: a native button
// takes no `toggle` (LLP 1069.011 D5). The search of a route's header opens and closes too (LLP
// 1263.002 D1), and so do a row's swipe actions (LLP 1263.004 D14).
struct lower_error_option handlers_unheard_toggle(struct slice tag, struct ast_attr_list attrs, const struct ast_attr *a, bool in_header);
bool lower_lowerer_handler(struct lower_lowerer *self, struct slice tag, struct slice event, struct slice_option control, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct event_kind_u32_plan_code_list_triple_list *handlers, struct lower_error *error);
bool lower_lowerer_handler_target(struct lower_lowerer *self, const struct ast_attr *a, struct slice_expr_list_size_types_ty_list_tuple *out, struct lower_error *error);
bool lower_lowerer_handler_args(struct lower_lowerer *self, struct expr_list args, const struct types_scope *scope, uint16_t locals, struct plan_code_list *out, struct lower_error *error);
// ---- contract/lower/src/headings.rs ------------------------------------------------------------

// @ref LLP 1115 D3 — a heading takes its level's platform text style. iOS, macOS and Material
// keep its weight and leading. The web, neutral and terminal looks add title emphasis through
// metrics. Authored rows win. Literal level choices select their styles; other expressions use 2.
bool lower_lowerer_heading_style(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
// ---- contract/lower/src/icon_svg.rs ------------------------------------------------------------

// A property's value on an element: its `style` declaration first, else its presentation
// attribute (SVG's cascade). A declaration's `!important` is CSS's; a presentation attribute
// takes no `!important` (`fill-rule="evenodd !important"` is invalid), so its value is kept
// whole.
struct slice_option icon_svg_property(struct slice_slice_pair_list attrs, struct slice name);
// A paint's value, lowercase, without `!important`.
struct slice icon_svg_clean(struct slice v);
// Whether a declared value is `!important`, in any case and with space after the `!` as CSS reads
// it, and the value lowercase without it.
struct bool_slice_pair icon_svg_importance(struct slice v);
// Add a reason to `why`, once.
void icon_svg_note(struct slice_slice_pair_list *why, struct slice_slice_pair (*reason)(void *context), void *context);
// Read `text` as an icon's SVG, or why it is none.
bool icon_svg_read(struct slice text, struct svg *out, struct slice *error);
// ---- contract/lower/src/icons.rs ---------------------------------------------------------------

// The source form a host reads, after `symbol:`.
struct slice icons_resolved_form(const struct icons_resolved *self);
// Mark icons refused: a use of one says nothing more.
void icons_mark_refused(struct lower_cx *cx, struct slice_list names);
// Whether `name` (after `symbol:`) is an icon the design declares and the build refused.
bool icons_is_refused(struct lower_cx *cx, struct slice name);
// The SVG subset drawn as a tinted path (`crate::icon_svg`'s template).
#define TEMPLATE TEXT("filled `<path>`s in one opaque colour under the `<svg>`'s viewBox, all by one `fill-rule` (nonzero or evenodd), with no stroke, transform, opacity or other element")
// Whether a target draws SF Symbols.
bool icons_apple(struct slice target);
// The source `target` draws for `icon`, by D10's rule (the one `forma-icon-missing` checks):
// Apple draws the SF Symbol, falling back to an SVG except on watchOS. Non-template SVGs become
// raster assets in the Apple build. Other hosts draw template paths; the web and Linux also draw
// non-template SVG files.
struct slice_option icons_drawn(struct slice target, const struct icon_icon *icon, const struct svg *svg);
// The package an icon's sources are written in (LLP 1121 D11, stage 13), by name, and its
// directory: a package's icon (its line in the package's band), a package component's icon
// param's default, in its design or its Contract (its line a param's, `params` the list the
// design was laid with), or one naming either; none for the app's (its icons, an inline theme's,
// and its `params` lines). Its SVG is read under that package's `assets/`, the app's under the
// app's.
struct slice_slice_option_pair_option icons_written_in(const struct icon_icon *icon, struct design_source_list packages, struct param_token_list params);
// `icon`'s: its package's root (`written_in`), else `app`.
struct home home_of(const struct icon_icon *icon, struct slice_option app, struct design_source_list packages, struct param_token_list params);
// The SVG's file on disk.
struct slice_option home_svg(const struct home *self, struct slice file);
// Read the asset by the same ownership rule as an icon's SVG.
bool home_read(const struct home *self, struct slice file, struct u8_list *out, struct slice *error);
// `assets/<file>` as a refusal names it: a package's by its package.
struct slice home_shown(const struct home *self, struct slice file);
// "linux (the `linux/` crate, app.json `deploy.store.linux`)".
struct slice icons_target_described(const struct icons_target *self);
// The targets an app ships: its manifest's `host`, `deploy.store` and `deploy.binaries` keys, and
// its target crates (`android/`, `linux/`, `web/`, `windows/`). An app with no manifest is
// checked for none.
struct icons_target_list icons_targets(struct slice_option root, const struct json *admitted);
// Read each icon's SVG (under its `home`) and check each target the app ships (read by `clear`)
// has a source; `span` places a refusal at the icon's line. Independent declarations must have
// distinct sources. `exported`: whether an icon is kept for code outside the views (D7).
struct lower_error_list icons_declare(struct lower_cx *cx, struct icon_icon_list icons, struct home (*home)(void *context, const struct icon_icon *), void *home_context, struct syntax_span (*span)(void *context, uint32_t, uint32_t), void *span_context, bool (*exported)(void *context, struct slice), void *exported_context);
// Forget the last design's icons, and read the targets the app at `root` ships, which a bare
// `symbol:sf/…` is linted against with or without one.
void icons_clear(struct lower_cx *cx, struct icons_target_list targets);
// The icon a name after `symbol:` means: `icon.reply` by its name, or `sf/<name>` by its `sf`.
struct icons_resolved_option icons_named(struct lower_cx *cx, struct slice name);
// The role a grouped row's trailing symbol is: by any spelling, or an icon token's accessory by
// its SF Symbol as Apple draws it (a disclosure, a checkmark, an info button).
struct slice_option icons_role_or_accessory(struct lower_cx *cx, struct slice name);
// A literal named `icon`, which the plan keeps.
void icons_used(struct lower_cx *cx, struct slice icon);
// A `symbol:` source was computed: a value may name any icon.
void icons_computed(struct lower_cx *cx);
// The targets that a warning can name, as the last design's lowering read them: those the app
// ships, or the one of them that the check or the build names.
struct icons_target_list icons_shipped(struct lower_cx *cx);
// Whether to say a warning about iOS alone. An app without a manifest can ship there.
bool icons_concerns_ios(struct lower_cx *cx);
// The targets the app ships that are not Apple's, which draw no SF Symbol.
struct icons_target_list icons_non_apple_targets(struct lower_cx *cx);
// How the app stops shipping `target`, when one step does: deleting its `app.json` host/deploy
// keys (and `linux/` crate for Linux) removes it; the web host is the dev loop's, so it stays.
struct slice_option icons_without(struct slice target);
// The icons the plan keeps: those a literal named or `exports` keeps, and every one when a source
// is computed.
struct icons_resolved_list icons_kept(struct lower_cx *cx);
// ---- contract/lower/src/icons/confined.rs ------------------------------------------------------

// The bytes of `path`, a file under `root`'s `assets/`, read only when it is the package's own: -
// nothing at the path is `Unread::Missing`, with no second open; - the file is opened (links
// followed) and its descriptor's identity taken; then the path is resolved again and must be
// under the canonical `<root>/assets/` and be that same file (device and inode), else
// `Unread::Leaves`; and the bytes come from the descriptor opened. What this closes: a link
// planted, or swapped in after the check, that points out of the package (the open follows it,
// and the resolution after it names the outside file); a parent directory swapped between the
// open and the re-check (the resolved file is another inode). What it doesn't: a file inside the
// package's `assets/` replaced by another file there (still the package's own bytes); on a host
// without inodes the identity check, where only the resolution after the open is compared; and a
// three-swap interleaving: the path a link out when it is opened, a plain file when it is
// resolved (so it resolves to itself, inside), and a link out again before that resolved path's
// metadata is read, which then follows the link to the opened outside file and passes, so the
// outside bytes are read. It takes three swaps by a writer of the package's `assets/` within a
// few system calls.
bool confined_read(struct slice path, struct slice root, struct u8_list *out, struct unread *error);
bool confined_same(const struct file_information *a, const struct file_information *b);
// ---- contract/lower/src/identity.rs ------------------------------------------------------------

// The compiler identity a plan carries: the crate version folded with the configuration digest
// (there is no configuration yet).
uint64_t identity_compiler_identity(void);
// ---- contract/lower/src/images.rs --------------------------------------------------------------

struct generated_prop_id_option images_hint(struct slice name);
// An image in a paragraph's text takes lengths alone, not the sizes it would resolve against a
// containing block (LLP 1011.002 §"Not built").
bool images_check_box_in_text(struct ast_attr_list expanded, struct lower_error *error);
bool images_check_tag(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
bool images_check_value(enum generated_prop_id prop, struct slice_list allowed, const struct expr *value, struct syntax_span span, struct lower_error *error);
// ---- contract/lower/src/intersect.rs -----------------------------------------------------------

bool intersect_css_number(struct slice number);
bool intersect_margin(const struct expr *value, struct syntax_span span, struct expr *out, struct lower_error *error);
// ---- contract/lower/src/keyframes.rs -----------------------------------------------------------

// A keyframe's value as literal text (a number as CSS writes it), folded through calls to
// functions of literal arguments; `None` when anything along the way is not known when the app
// compiles. Boolean operands are folded eagerly, and only the visit and depth limits apply.
struct slice_option keyframes_constant(const struct expr *e, struct fn_decl_list fns);
// Why `value` cannot be written into a keyframe's CSS, when a `;` or `}` in it would end the
// declaration.
struct slice_option keyframes_separator(struct slice value);
// Fold a constant template expression (`${1}px`, etc.) through known functions. Returns `None` if
// `e` is not a template or depends on runtime values.
struct slice_option keyframes_constant_template(const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice), void *context);
// Fold a computed style string within the condition evaluator's work and byte limits. Leave
// numbers, literals and runtime expressions to the ordinary style checks.
struct slice_option keyframes_computed_string(const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice), void *context);
// A condition known at build, through the compiler's constant folder.
bool keyframes_condition(const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice), void *context, struct bool_option *out, enum keyframes_limit *error);
// Bound total expression visits too: a shallow function tree can fan out exponentially. Every
// branch and call spends from the same value's budget.
enum : size_t { FOLD_STEPS = 4096 };
struct slice keyframes_limit_diagnostic(enum keyframes_limit self, struct syntax_span span);
struct keyframes_budget keyframes_budget_new(void);
bool keyframes_budget_visit(struct keyframes_budget *self, size_t count);
void keyframes_budget_constructed(struct keyframes_budget *self, size_t _bytes);
struct keyframes_constant_option keyframes_budget_decline_keyframes_constant(struct keyframes_budget *self, enum keyframes_limit limit);
bool keyframes_budget_decline_unit(struct keyframes_budget *self, enum keyframes_limit limit);
struct slice_option fold_string_contiguous(const struct fold_string *self);
size_t fold_string_len(const struct fold_string *self);
struct slice_list fold_string_parts(const struct fold_string *self);
void fold_string_append_to(const struct fold_string *self, struct builder *out);
struct slice fold_string_into_string(struct fold_string self);
bool fold_string_equal(const struct fold_string *self, const struct fold_string *other);
// A keyframe's value as written, through calls to functions of literal arguments
// (`color=accent()`, `color=tone("strong", 0.4)`, where each `fn` is a palette of `light-dark()`
// strings, conditions and templates): a palette is written once, and a keyframe is still known
// when the app compiles. `None` when anything along the way is not.
struct keyframes_constant_option keyframes_fold_false(const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice), void *context, struct slice_keyframes_constant_pair_list *env, size_t depth, struct keyframes_budget *remaining);
// A keyframe's value as written, through calls to functions of literal arguments
// (`color=accent()`, `color=tone("strong", 0.4)`, where each `fn` is a palette of `light-dark()`
// strings, conditions and templates): a palette is written once, and a keyframe is still known
// when the app compiles. `None` when anything along the way is not.
struct keyframes_constant_option keyframes_fold_true(const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice), void *context, struct slice_keyframes_constant_pair_list *env, size_t depth, struct keyframes_budget *remaining);
// A constant as a template writes it: the runner's `toString`, including JavaScript's
// decimal/exponent boundaries and unsigned zero.
struct fold_string keyframes_text(struct keyframes_constant c);
// A colour keyframe with the app's design tokens (LLP 1121 D3) replaced by the colours they stand
// for, as a row reads them: each whole component of the value (a colour, or a shadow's part,
// split at the top level) that is a token's name, a role's spelling, or an expression over tokens
// the build folded (`light-dark(chip, #fff)`, a synthetic token named by its text) is that
// entry's folded colour, a `light-dark()` pair whole, so the frames follow the scheme. A word
// inside a function (`rgb(0, 0, 0)`) is no token. `Err` names one that varies by an app axis,
// which a keyframe folded once cannot follow.
bool keyframes_tokens(struct slice value, struct theme_entry_list theme, struct slice *out, struct slice *error);
// ---- contract/lower/src/labelled_by.rs ---------------------------------------------------------

// Whether an element in the view takes its name or its description from other elements.
bool labelled_by_has_reference(struct ast_node_list nodes, bool describes);
// Whether the host reads a description from `aria-description` alone.
bool labelled_by_describes(struct slice_option platform);
struct ast_node_list lower_lowerer_scene_view(struct lower_lowerer *self, struct ast_node_list nodes);
// The components with a call that stands between a title and its control. A body and the children
// of a call are lowered apart, so neither can name a control in the other.
struct slice_set lower_lowerer_labelled_apart(struct lower_lowerer *self, struct slice_set kept, const struct expanded *full);
// Whether the title of a control can be in a body that the type pass left unexpanded. Its control
// cannot: a component with an `aria-` attribute is always expanded.
bool labelled_by_is_hidden(const struct ast_file *file, const struct expanded *full, bool describes);
struct labelled_by_calls labelled_by_calls_read(struct slice_set kept, const struct expanded *full, bool describes);
// The place of an element of the instance `to` in one of the instance `from` at `place`.
struct slice_u32_bool_triple_list labelled_by_calls_place(const struct labelled_by_calls *self, struct slice_u32_bool_triple_list place, uint32_t from, uint32_t to);
// Expand each call around only one of the two elements.
void labelled_by_calls_join(struct labelled_by_calls *self, struct slice_u32_bool_triple_list title, struct slice_u32_bool_triple_list control);
const struct expr *labelled_by_attr(struct ast_attr_list attrs, struct slice name);
// The value of an attribute without the type of the prop that it came through.
const struct expr *labelled_by_untyped(const struct expr *e);
// An ID as written. A computed one is known by its expression.
struct slice labelled_by_id_of(const struct expr *e);
void labelled_by_bind(struct ast_node_list *nodes, uint32_t inside, struct slice_u32_bool_triple_list place, bool describes, struct labelled_by_calls *calls);
// Writes the texts that the attribute `from` names into the attribute `to`.
void labelled_by_refer(struct ast_attr_list *attrs, struct slice from, struct slice to, bool in_label, struct slice_expr_slice_u32_bool_triple_list_pair_option_map titles, struct slice_u32_bool_triple_list place, struct labelled_by_calls *calls);
struct expr labelled_by_fallback(struct expr value, struct expr other);
struct expr labelled_by_flat(const struct expr *e);
struct expr labelled_by_words(struct expr text, struct syntax_span span);
bool lower_lowerer_control_children(struct lower_lowerer *self, struct slice tag, struct slice_option control, struct ast_node_list children, struct syntax_span span, struct ast_node_list_option *out, struct lower_error *error);
// ---- contract/lower/src/lib.rs -----------------------------------------------------------------

// A row the compiler implies, which no author wrote (LLP 1115.000 D2): a tag's fixed row, a
// heading's style, a sheet's row, one derived from another. Whether a row is written is said
// where it is emitted, never worked out afterwards: an attribute's row takes `Attr::written`.
#define IMPLIED false
// A style row, `written` when its author wrote it on this node.
struct bindings_row lower_style_row(enum generated_style_id id, struct plan_code expr, bool written);
// A prop row, `written` as a style row is.
struct bindings_row lower_prop_row(enum generated_prop_id id, struct plan_code expr, bool written);
struct lower_error_list lower_error_list_from_lower_error(struct lower_error e);
// Whether the plan is for a scene, which has no document to look an ID up in.
bool lower_native_scene(enum profile profile, struct capture_sites capture);
bool lower_with_sites(const struct ast_file *file, const struct types *types, const struct expanded *full_ex, struct ast_attr_list carried_rows, struct slice_option_icons_target_list_pair arg4, struct capture_sites capture, enum profile profile, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map *text_styles, struct origin_origin *origin, const struct components_admit_prepared *selective, struct lower_cx *cx, struct plan_sites_option_pair *out, struct lower_error_list *error);
// `lower_with_sites`'s declarations, bodies and view into `l`, for its plan: a refusal of its own
// as `Err`, those collected left in `l.errors` (an empty `Err` when only those stop it).
bool lower_body(struct lower_lowerer *l, struct ast_file_ref_types_ref_expanded_ref_triple arg1, const struct expanded *ex, const struct components_admit_prepared *compiled, struct slice_option_icons_target_list_pair arg4, struct lower_error_list *error);
// The plan type id for a checked type.
bool lower_lowerer_ty_id(struct lower_lowerer *self, const struct types_ty *t, uint32_t *out, struct lower_error *error);
// A tag's fixed row value as a constant body, built once per compile.
struct plan_code lower_lowerer_fixed(struct lower_lowerer *self, bool style, struct slice value);
bool lower_lowerer_expr_code(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope, uint16_t locals, struct plan_code *out, struct lower_error *error);
// A code body and the type of the value it leaves.
bool lower_lowerer_typed_code(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope, uint16_t locals, struct plan_code_types_ty_pair *out, struct lower_error *error);
bool lower_lowerer_typed_value(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope, uint16_t locals, bool motion, struct plan_code_types_ty_pair *out, struct lower_error *error);
// Lower a node under (`parent`, `arm`); `parent_tag` is the nearest enclosing element's tag (a
// region does not change it).
bool lower_lowerer_node(struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct keyframes_limit_option svg_limit, struct lower_error *error);
// Prepares an element, and what its children see.
bool lower_lowerer_enter(struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct element_step_inside_pair *out, struct lower_error *error);
// ---- contract/lower/src/lint.rs ----------------------------------------------------------------

struct lower_error lint_unknown_tag(struct slice tag, struct syntax_span span);
// CSS's fragmentation properties exact3 knows and does not implement: the spanning element and
// paged media's breaks (LLP 1093 §1, §5). Multi-column layout and its `break-*`, `widows` and
// `orphans` are rows (LLP 1093); these are refused by what they would need, not as misspellings.
struct slice_option lint_fragmentation(struct slice name);
// WAI-ARIA 1.2's states and properties, and `aria-actions` of the 1.3 draft: an unknown `aria-*`
// name is told whether ARIA has it, and which of these Contract carries (`tags::attr`).
extern const struct slice_list ARIA;
// The physical longhands for a CSS logical box property (such as `padding-block`), in a
// left-to-right, top-to-bottom flow.
struct slice_option lint_logical(struct slice name);
// A physical and a logical declaration can address the same used edge (`LLP 1261.001`).
struct lower_error_option lint_inset_conflict(struct ast_attr_list attrs);
// What is written for a style name that has no one CSS name.
struct slice_option lint_react_native(struct slice name);
// The edit for HTML's `style=`: a node's own look is its attributes, and a look nodes share is a
// `style` block named by `class=`. CSS declarations (`"padding: 8px; color: red"`) are written
// back as the attributes, each one the hint can say in Contract: a name that is an attribute
// identifier (a custom property is not), a plain number unquoted unless the attribute takes a
// shorthand string, `!important` dropped. A bare word is `class=` unless it is reserved (`none`,
// `if`).
//
// The rewrite is written only for distinct properties that cannot overlap: CSS resolves a
// property written twice, or a shorthand beside its longhand, by importance and order, and
// Contract's attributes do not, so such a set gets the hint without a rewrite rather than one
// that means something else.
struct slice lint_style_hint(const struct expr *value);
// Whether two CSS properties may set the same thing: one name, one a prefix of the other at a
// hyphen (`flex` and `flex-grow`, `border` and `border-top-left-radius`), or a shorthand whose
// longhands are named otherwise. Shared rows overlap unless the properties compose independent
// parts. Name checks retain CSS relationships the rows do not represent, such as
// `font`/`line-height`.
bool lint_overlap(struct slice a, struct slice b);
// CSS declarations split at `;` outside quotes and parentheses (`font-family: "A; B"`,
// `url(data:;base64,…)`), empty ones left out.
struct slice_list lint_declarations(struct slice text);
// Whether `name` is an attribute identifier as the lexer reads one (contract-grammar.md, "Lexical
// rules"): a letter or `_` (`-exact-…` may lead with one hyphen), then alphanumerics, `_`, or a
// hyphen before a letter. A custom property (`--gap`) is not.
bool lint_attribute_name(struct slice name);
struct slice lint_active_migration_hint(struct slice name, struct slice target);
struct lower_error lint_unknown_attr(struct slice tag, const struct ast_attr *a);
// How a list writes what component libraries call by these names.
struct slice_option lint_list_hint(const struct ast_attr *a);
#define VERTICAL TEXT("; leave it out: a list's rows stand below each other")
struct lower_error lint_attr_refusal(struct slice tag, const struct ast_attr *a, struct slice_option replacement);
struct substituted substituted_hiding(const struct substituted *self, struct slice_list names);
// A shorthand's arms as lowering judges them: each value it may be, through `?:` and `match`,
// with what expansion puts in `names`' places (a derive's body; no prop's value, which lowering
// judges). `font`'s type tokens are judged across the arms, as lowering judges them
// (`type_tokens`), with what a lint does not know left out: declared fonts and the node's
// children.
bool lint_shorthand(struct lower_cx *cx, const struct ast_attr *a, const struct substituted *names, struct lower_error *error);
// `lint` with the app's declared package views so view props are not reported as unknown.
struct lower_error_list lint_with_views(const struct ast_file *file, struct slice_declared_view_map views);
// `lint_unused` with optional declared package views.
struct lower_error_list lint_unused_with_views(const struct ast_file *file, struct slice_declared_view_map_option views);
struct lower_error_list lint_components(const struct ast_file *file, struct slice_declared_view_map_option views, bool (*checked)(void *context, size_t), void *context);
// What to write for a CSS property Exact does not take, on an element or in a `style`.
struct slice_option lint_css_hint(struct slice name);
// ---- contract/lower/src/list_actions.rs --------------------------------------------------------

#define LIST_ACTIONS_PENDING TEXT("@listPending")
void invocation_start(struct invocation self, struct asm_ *asm_);
bool lower_lowerer_declare_list_action(struct lower_lowerer *self, size_t index, struct u32_list *writes, struct invocation *out, struct lower_error *error);
bool lower_lowerer_list_event(struct lower_lowerer *self, struct slice tag, size_t ai, struct syntax_span span, const struct types_scope *scope, uint16_t locals, struct plan_code_list *out, struct lower_error *error);
struct ast_attr_ref_invocation_pair_option lower_lowerer_invocation(struct lower_lowerer *self, struct ast_attr_list attrs);
bool lower_lowerer_targeted(struct lower_lowerer *self, struct asm_ *asm_, struct invocation invocation, double list, const struct expr *key, const struct types_scope *scope, uint16_t locals, struct lower_error *error);
struct ast_attr_list_option lower_lowerer_list_disabled(struct lower_lowerer *self, struct ast_attr_list attrs);
bool lower_lowerer_list_binding(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_node_list children, const struct types_scope *scope, uint16_t locals, struct bindings_row_option *out, struct lower_error *error);
// ---- contract/lower/src/live_time.rs -----------------------------------------------------------

#define INSTANT_REFUSAL TEXT("`datetime` is an instant in epoch milliseconds; bind a source's numeric field, e.g. `datetime=event.at` (parse date strings in the data module). For the current instant, use `datetime=(wall.epochAtZero + performanceNow())`, where `wall` is an `exactTime()` resource (see `contract vocab date`)")
bool live_time_check(struct slice tag, struct ast_attr_list attrs, struct syntax_span span, struct lower_error *error);
// ---- contract/lower/src/match_view.rs ----------------------------------------------------------

// Classify a multi-arm `match` subject for lowering.
bool match_view_classify_subject(struct lower_lowerer *l, const struct expr *subject, const struct outcome_subject *outcome, const struct types_scope *scope, struct syntax_span span, struct match_subject *out, struct lower_error *error);
// Push the subject of an expression or action `match` onto the stack: `local` if the `match`
// evaluated it once, or the resource itself, which has no local.
bool match_view_subject_loader(const struct expr *subject, struct u16_option local, struct lower_lowerer *arg2, struct asm_ *arg3, const struct types_scope *arg4, uint16_t *arg5, struct lower_error *error);
// Emit bytecode leaving a `bool` on top of the stack indicating whether `pattern` matches `kind`.
// For `TaggedEnum`/`StringEnum`, `load_subject` emits bytecode pushing the subject value onto the
// stack.
bool match_view_emit_pattern_cond(struct lower_lowerer *l, struct asm_ *asm_, const struct match_subject *kind, const struct match_pattern *pattern, const struct types_scope *scope, uint16_t *locals, bool (*load_subject)(void *context, struct lower_lowerer *, struct asm_ *, const struct types_scope *, uint16_t *, struct lower_error *error), void *context, struct lower_error *error);
// Emit `bool` on stack: `true` if `slot_id` holds `Some(_)`, `false` if `None`.
void match_view_emit_slot_is_some(struct asm_ *asm_, uint32_t slot_id);
// Resolve every non-`_` payload binding for `pattern` against `kind`.
bool match_view_resolve_arm_bindings(struct lower_lowerer *l, const struct match_subject *kind, const struct match_pattern *pattern, struct syntax_span span, struct slice_types_ty_arm_binding_source_triple_list *out, struct lower_error *error);
// Emit bytecode leaving one arm binding's value on the stack.
bool match_view_emit_arm_binding_value(struct lower_lowerer *l, struct asm_ *asm_, const struct arm_binding_source *source, const struct types_ty *ty, const struct types_scope *scope, uint16_t *locals, bool (*load_subject)(void *context, struct lower_lowerer *, struct asm_ *, const struct types_scope *, uint16_t *, struct lower_error *error), void *context, struct lower_error *error);
// Emit a synthetic unsettled derive owned by `owner` and register it in `self.derives`.
bool lower_lowerer_push_unsettled_derive(struct lower_lowerer *self, struct slice name, const struct types_ty *ty, struct plan_code body, struct u32_option owner, struct syntax_span span, struct u32_u32_pair *out, struct lower_error *error);
bool lower_lowerer_push_view_derive(struct lower_lowerer *self, struct slice name, const struct types_ty *ty, struct plan_code body, struct syntax_span span, struct u32_u32_pair *out, struct lower_error *error);
// Lower `Node::MatchArms` into a deterministic right-nested binary `RegionKind::When` tree
// preserving `Owner::Arm { tag, arm: i as u8 }` for stateful child components (`LLP 1223.001`
// D6).
bool lower_lowerer_lower_match_arms(struct lower_lowerer *self, uint32_t tag, const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, struct syntax_span span, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct lower_error *error);
// Lower view-local `Node::Let`, threading sibling `next_order` without introducing any wrapper
// node (`LLP 1223.001` D5). Routes reads uniformly through unsettled derives
// (`Opcode::LoadDerive`) so every text, attribute, and event handler (all 89 handlers) shares one
// evaluation (`P1`).
bool lower_lowerer_lower_let_node(struct lower_lowerer *self, struct slice name, const struct expr *value, struct ast_node_list body, struct syntax_span span, struct u32_option parent, struct u32_option arm, size_t *next_order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct lower_error *error);
// Lower `Node::WithStyle`, pushing inherited defaults onto `self.inherited_styles` and threading
// sibling `next_order` (`LLP 1223.001` D2).
bool lower_lowerer_lower_with_style_node(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_node_list body, struct u32_option parent, struct u32_option arm, size_t *next_order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct lower_error *error);
// Collect applicable defaults from active `with style(...)` frames for `tag` under `parent_tag`,
// never overriding attributes already present on the element (`LLP 1223.001` D2).
struct ast_attr_list lower_lowerer_with_style_defaults(struct lower_lowerer *self, struct slice tag, struct slice_option parent_tag, struct ast_attr_list existing);
struct asm_ *lower_lowerer_mutation_read(struct lower_lowerer *self, struct asm_ *asm_, uint32_t id, enum opcode op);
// ---- contract/lower/src/media.rs ---------------------------------------------------------------

struct media_literal_option media_literal(struct slice name);
bool media_check(struct media_literal kind, struct slice name, const struct expr *value, struct syntax_span span, struct lower_error *error);
// HTML's `<audio>` (LLP 1042 §8): the media node a `video` is, marked so the web makes an
// `<audio>`; `audio_rows` gives it HTML's box.
extern const struct tag LOWER_MEDIA_AUDIO;
// HTML's `<audio>` (LLP 1042 §8): no picture, so no `poster`, inline-play or visibility policy; a
// box only with `controls`. Chrome's controls are 300×54 (the author's `width`/`height` win), and
// the UA's `audio:not([controls]) { display: none !important }` is appended last, so no authored
// `display` shows an audio without controls; a bound `controls` binds `display` with it. `None`
// for any other tag.
bool media_audio_rows(struct slice tag, struct ast_attr_list attrs, struct syntax_span span, struct ast_attr_list_option *out, struct lower_error *error);
// HTML's `<source>`: one file of the `video` or `audio` that holds it, never a box.
extern const struct tag MEDIA_SOURCE;
// Whether a node names one file of a player.
bool media_is_source(const struct ast_node *node);
// The files of a player. A browser takes the first that it can play when the player appears, and
// reads no later `source`, so they are fixed children. An app plays one address, which this
// gives: that of the first file whose format the host knows. Only Android joins a stacked frame,
// and it takes that file first, because no other shows it a clear background.
bool media_sources(struct slice_slice_option_pair arg0, bool has_src, struct ast_attr_list attrs, struct ast_node_list children, struct slice_option host, struct syntax_span span, struct ast_attr_list_ast_node_list_pair_option *out, struct lower_error *error);
bool media_check_source(struct slice tag, const struct ast_node *node, struct media_file *out, struct lower_error *error);
// `MediaMetadata`'s fields and the kernel props they lower to (LLP 1098 D1).
extern const struct slice_generated_prop_id_pair_list MEDIA_METADATA;
#define VIDEO_POLICY TEXT("audiovisualBackgroundPlaybackPolicy")
bool media_check_video_policy(struct slice tag, const struct ast_attr *a, struct lower_error *error);
#define LOWER_MEDIA_START TEXT("startTime")
#define END TEXT("endTime")
// The part of its file that a `video` plays.
bool media_check_part(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
// @ref LLP 1098 D1, D2 — the media session belongs to HTML's media element: `metadata=` only on
// `audio` and `video`, and an action or an offset only on one that claims the session with it.
bool media_check_session(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
// @ref LLP 1098 D1 — `metadata=MediaMetadata(…)`: a binding a field, as `head`'s `title` binds
// `headTitle`. A literal record binds each field's own expression, so a field reads only what it
// names; any other `MediaMetadata` value is read a field at a time.
bool lower_lowerer_media_metadata(struct lower_lowerer *self, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct lower_error *error);
// ---- contract/lower/src/media_rows.rs ----------------------------------------------------------

// The element's rows with each optional value as the choice of its payload or `none`, and the
// names of the optional ones. Only those keep an earlier row of the same name, a style list's.
bool media_rows_declarations(struct ast_attr_list attrs, const struct types_scope *scope, const struct types_shapes *shapes, const struct expr *(*body)(void *context, struct slice), void *context, struct ast_attr_list_option_slice_list_pair *out, struct lower_error *error);
// Whether a later row has the name of row `i`.
bool media_rows_overridden(struct ast_attr_list rows, size_t i);
// Expose literal results to the usual row checks and the web's finite choices. A computed option
// is evaluated once by the ordinary match.
struct expr media_rows_payload(struct expr value);
// Fill the rows of `class` in place and return the element's `own` rows filled, or `None` when no
// row needs a value.
struct ast_attr_list_option media_rows_fill(struct ast_attr_list_option *class, struct ast_attr_list own, struct generated_style_id_expr_pair_list (*unwritten)(void *context), void *context, struct slice_list optional);
void media_rows_push(struct ast_attr_list *rows, const struct ast_attr *row, struct generated_style_id_expr_pair_list unwritten, bool optional);
// The value `row` replaces: the last of `rows` to write it, alone or in a shorthand.
struct expr_option media_rows_under(struct ast_attr_list rows, const struct ast_attr *row, struct generated_style_id_expr_pair_list unwritten);
// ---- contract/lower/src/menu_rows.rs -----------------------------------------------------------

bool menu_rows_has(struct ast_attr_list attrs, struct slice name);
// An attribute's value when it is a string literal (the last one written).
struct slice_option menu_rows_literal(struct ast_attr_list attrs, struct slice name);
bool menu_rows_parent_popover(enum menu_rows_parent self);
// Menu container state for this element's children, and the button context restriction (if any)
// inherited by its children.
struct menu_rows_parent_option_slice_option_pair menu_rows_parent_step(struct menu_rows_parent_option parent, struct slice tag, struct slice_option control, bool button, struct ast_attr_list attrs);
// Each popover's literal id, and what it is.
void menu_rows_popovers(struct ast_node_list nodes, struct slice_menu_rows_kind_map *out);
// The literal id a button opens, as HTML resolves its invocation: `commandfor` with a showing
// `command` before `popovertarget` without `hide`; none for a hide, a value the source doesn't
// settle, or neither.
struct slice_option menu_rows_opens(struct ast_attr_list attrs);
// The notes for `nodes`, the root's view.
void menu_rows_notes(struct ast_node_list nodes, struct lower_error_list *out);
void menu_rows_walk(struct ast_node_list nodes, bool in_menu, struct slice_menu_rows_kind_map ids, struct lower_error_list *out);
// The attributes whose words are ids.
bool menu_rows_names_ids(struct slice attr);
// Collect the literal ids of the expanded view, once.
void hint_ids_declare(struct hint_ids *self, struct ast_node_list view);
bool hint_ids_repeated(const struct hint_ids *self, struct slice id);
void hint_ids_qualify(struct hint_ids *self, struct syntax_span attr, struct slice id, bool by_arm);
struct ast_attr_option hint_ids_scoped(const struct hint_ids *self, const struct ast_attr *attr, uint32_t instance, struct u32_option arm);
// An interest target must exist whenever its invoker does. Each arm and keyed row has its own set
// of ids, even in a shared component body.
bool menu_rows_interest(struct ast_node_list view, struct hint_ids *ids, struct syntax_span_option *out, struct lower_error *error);
#define INDICATOR TEXT("-exact-menu-indicator")
bool lower_lowerer_menu_indicator(struct lower_lowerer *self, const struct ast_attr *a, struct ast_attr_list attrs, bool native, struct ast_node_list children, uint32_t instance, struct ast_node_list_option *out, struct lower_error *error);
// ---- contract/lower/src/menus.rs ---------------------------------------------------------------

// LLP 1253.001 D1. Spaces inside a menu title belong to that title. The answer names the menu of
// the app's icon `dock`, the word that the hosts read (LLP 1133.023 D1).
//
// AppKit alone hides a command until Option is held (`NSMenuItem.isAlternate`), and only the Mac
// draws no button for `only` in a menu of the bar. The other hosts get neither word.
bool menus_menu_placement(struct slice tag, const struct ast_attr *attr, struct slice_option host, struct ast_attr *out, struct lower_error *error);
// LLP 1021 §5.3: a root's bounded opt-out from the Mac's standard items.
bool menus_check_menu_remove(struct ast_attr_list attrs, bool root, struct lower_error *error);
// Why `host` cannot press a button for this chord of a game controller.
struct slice_option menus_gamepad(struct slice chord, struct slice_option host);
bool menus_shortcut(struct expr *value, struct slice_option command, struct slice_option host, struct lower_error *error);
bool lower_lowerer_computed_shortcuts(struct lower_lowerer *self, struct asm_ *asm_, const struct expr *value, const struct types_scope *scope, uint16_t depth, struct slice command, struct lower_error *error);
// LLP 1021 §5.3.3: a root's chord for File ▸ Close Window, the one host item that takes a
// declared chord, `close-window=chord` (one `aria-keyshortcuts` chord with `Meta`, not one of the
// host's or the system's standard chords) or `close-window=none`.
bool menus_check_menu_keys(struct ast_attr_list attrs, bool root, struct lower_error *error);
// One chord as `aria-keyshortcuts` spells it, with `Meta`, parsed as the Mac host's shortcuts
// parse it (`ShortcutsMac.swift`, `Shortcut`): one character, a named key or `F1` to `F35`, after
// any of `Meta`, `Control`, `Alt` and `Shift`, which may repeat, as the host lets them.
struct slice_list_slice_pair_option menus_menu_chord(struct slice chord);
// Whether `chord` is one the host's menu bar or macOS itself holds: the app menu's, File's,
// Edit's (with Find and Spelling), View's, Go's, Window's, Help's and Develop's
// (`DevMenuMac.swift`), AppKit's own Close All and Minimize All, and the system's (app switching,
// Spotlight, screenshots, Force Quit, Lock Screen, Log Out, the Dock, Emoji & Symbols). A chord
// with Shift is also the one that types its shifted character on a US layout, as AppKit matches a
// menu item by the typed character: ⇧⌘; is ⌘:, and ⇧⌘= is ⌘+.
bool menus_standard_chord(const struct slice_list_slice_pair *chord);
// HTML honours `popovertarget` and `commandfor` on a button only (HTML §6.12, "the popover target
// attributes"; "the commandfor attribute"): on any other node no host opens anything, so it is
// refused where it is written.
bool menus_check_invoker(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
// HTML's `hr`, as the platform draws a separator (LLP 1115 §3; LLP 1115.000 D10.3): one hairline,
// a single solid top edge one device pixel thick (`-exact-hairline`) in the separator role
// (`-exact-separator`: `separatorColor` on Apple), with no margin of its own, as `Divider()` and
// a table's separator have none and the common resets zero an `hr`'s. In place of the UA
// stylesheet's `margin: 0.5em auto` and its two-toned `inset` 1px box, which the web's sheet
// resets (`host/web/index.html`); its `overflow: hidden` stays. The edge is `currentcolor`, so an
// author's `color`, `border-*` or `margin` still wins (LLP 1021 D1).
extern const struct generated_style_id_slice_pair_list HR;
// A `dialog` whose role is `alertdialog` is presented as the platform's confirmation, and its
// `closedby`, unless written, is what that confirmation does (LLP 1115 D6; LLP 1115.000 D13.4),
// so every host and the web's `dialog` behave alike. `alert` is whether its rows are an alert's
// (`Lowerer::check_menu_shapes`). **An alert has no outside:** `closerequest`, so Escape and Back
// cancel it and a tap outside does nothing, as `UIAlertController(.alert)`, `NSAlert` and
// Material's dialog do. Any other shape is the platform's chooser (an action sheet, a menu),
// which a tap outside dismisses: `any`. The attributes with it added, or `None` when nothing is
// implied.
struct ast_attr_list_option menus_implied_closedby(struct slice tag, struct ast_attr_list attrs, struct syntax_span span, bool alert);
// With `only` the menu item takes the button's place, and the page draws none (LLP 1253.001 D1).
// A menu of the bar does so on the Mac alone.
bool menus_menu_only(struct slice tag, struct ast_attr_list attrs, struct syntax_span span, struct slice_option host, struct ast_attr_list_option *out, struct lower_error *error);
// The most of `rows` that can show at once: rows on different arms of one `if` or `match` never
// show together, so a choice counts its fullest arm. `depth` is how far along each row's path of
// arms this looks.
size_t menus_most(struct lower_menus_row_ref_list rows, size_t depth);
// Whether a confirmation's rows, as written, are an alert's: the shape rule every host presents
// by (`exact_kernel_style::confirmation::is_alert`), read off the source. It counts the most rows
// that can show at once: a text on any arm is its text, and a button under `for` can be any
// number of buttons, so it is a chooser's. Where an `if` leaves a state that is not an alert's,
// the host that meets it presents what it finds.
bool menus_alert_shaped(struct lower_menus_row_list rows);
// HTML's one-line text fields, what a prompt asks with (`UIAlertController.addTextField`,
// `NSAlert.accessoryView`): an `input` whose `type` edits a line of text. A `type` known only at
// run time is the host's to read.
bool menus_text_field(const struct lower_menus_row *row);
struct slice_option menus_literal(struct ast_attr_list attrs, struct slice name);
// The system button that a header button stands for (LLP 1172.023.000 R10).
#define BUTTON_ROLE TEXT("-exact-button-role")
bool menus_has(struct ast_attr_list attrs, struct slice name);
bool lower_menus_row_checkbox(const struct lower_menus_row *self);
// Whether `self` and `other` are on different arms of one `if` or `match`, so never both present.
bool lower_menus_row_exclusive(const struct lower_menus_row *self, const struct lower_menus_row *other);
// Where a button says which system button it stands for, if it says so in the right place.
bool menus_check_button_role(struct slice tag, struct slice_option parent, struct ast_attr_list attrs, struct syntax_span_option *out, struct lower_error *error);
// `hr` is void; a popover or `dialog` whose role is `alertdialog` is a confirmation, which an
// Apple host presents as the platform's sheet. Its rows are text, an optional picture, prompt
// field and suppression checkbox, actions (a `button` with `press` that hides it) and at most one
// cancel (a `button` without `press` that hides it), with at least one action unless it is an
// alert with no field: text and its one button, the platform's one-button alert ("Couldn't save."
// and OK). What a literal shows breaks that is refused; a value known only at run time is left to
// the host. Returns whether it is a confirmation whose rows are an alert's (`alert_shaped`),
// which decides the `closedby` a `dialog` implies and may take.
bool lower_lowerer_check_menu_shapes(struct lower_lowerer *self, struct slice tag, struct slice_option parent, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, bool *out, struct lower_error *error);
// The element rows `nodes` produce, through `for`, `if` and `match`; `arms` is the path of arms
// `nodes` are on.
void lower_lowerer_rows(struct lower_lowerer *self, struct ast_node_list nodes, bool repeats, struct size_size_pair_list *arms, struct lower_menus_row_list *out);
// ---- contract/lower/src/metrics.rs -------------------------------------------------------------

// The grouped list's metric `name` as its sheet writes it: the name of a row of the kernel's
// `metrics`, which is the only place its value is.
struct slice metrics_grouped(struct slice name);
// Whether a value's literal results name a metric, whichever branch of a choice is taken: a
// string that every host reads as its platform's value, so a row that takes only numbers takes it
// (`check_style_value`).
bool metrics_names(const struct expr *e);
// Refuse a metric's name where an author wrote it: `value` is one literal result of `a`'s value.
bool metrics_refuse_authored(const struct ast_attr *a, const struct expr *value, struct syntax_span span, struct lower_error *error);
// ---- contract/lower/src/module_sources.rs ------------------------------------------------------

// The id that the author wrote. A native target gives some calls and views of a standard package
// the id `local/@exact/…`.
struct slice module_sources_authored(struct slice package);
bool lower_lowerer_declare_module_sources(struct lower_lowerer *self, const struct ast_file *file, const struct component_types *root_types, struct ast_node_list view, struct lower_error_list *error);
// Legacy unit sends share the Command opcode with host commands. The checked source table
// identifies which module effects the app calls.
void module_sources_mark_compiled_effects(struct plan *plan, struct slice_types_ty_list_types_ty_pair_map sources);
// ---- contract/lower/src/motion.rs --------------------------------------------------------------

// Whether `name` is a motion row (a param may stand in one, D15).
bool motion_is_row(struct slice name);
// Whether `name` is a motion row: a shorthand or a timing longhand, in either spelling.
bool motion_row(struct slice name);
// Compute both motion tokens and `var()` tokens in a single Forma parse and fold when their
// effective inputs match (no params and no inline theme overriding an absent design), eliminating
// redundant per-compile Forma parsing and folding (`LLP 1243.000` D3.1).
struct slice_slice_pair_list_var_tokens_tokens_pair motion_tokens_and_var_tokens(struct slice_option design, struct design_source_list packages, struct param_token_list params, struct slice_list components, const struct theme_decl *theme);
// `text` with each motion token it names written as its value, and the tokens it named; `None`
// when it names none. `glued`: whether a template's hole touches its start and its end, so a word
// there is no whole word. `quote`: the quote a template's earlier text left open, and this text
// leaves open, so a quoted name across a hole (`'${name}'`) stays one.
struct slice_slice_list_pair_option motion_text(struct slice text, struct slice_slice_pair_list tokens, struct bool_bool_pair glued, struct scalar_option *quote);
// Rewrite a value's literals in place, through `?:`, `match`, `let` (its value too, which its
// body may name), `+`, and a template's text and holes; each literal rewritten is a site, with
// the tokens it named.
void motion_rewrite(struct expr *e, struct slice_slice_pair_list tokens, struct syntax_span_slice_list_pair_list *sites);
// Lower a literal in a helper's result using the same boundaries and quoting as a literal written
// directly into the motion row.
struct expr_option motion_helper_literal(const struct expr *e, struct slice_slice_pair_list tokens);
// An attribute with its motion tokens written in, and the literals that named them; `None` when
// it is no motion row or names none.
struct ast_attr_syntax_span_slice_list_pair_list_pair_option motion_attr(const struct ast_attr *a, struct slice_slice_pair_list tokens);
// A row's value folded to its text (a keyframe's, from a function of literal arguments), with its
// motion tokens written in; `None` when it is no motion row or names none.
struct slice_option motion_folded(struct slice name, struct slice value, struct slice_slice_pair_list tokens);
// `list` with the motion tokens of its motion rows written in; `None` when none names one.
// Lowering's, for the rows an expansion (a sheet, a component's prop) carried in, before the
// longhands are composed.
struct ast_attr_list_option motion_attrs(struct ast_attr_list list, struct slice_slice_pair_list tokens);
// Write the design's motion tokens into every motion row of `file`'s styles, keyframes and views,
// and give back the sites: those rows' literals, and the component arguments whose literals name
// a token (an expansion writes those in, `attrs`).
struct motion_site_list motion_substitute(struct ast_file *file, struct slice_slice_pair_list tokens, const struct var_tokens_tokens *vars);
// `transition`'s refusal of a CSS layout property, `None` for any other name:
// `-exact-layout-transition` animates the change instead, a resize on the box's surface with its
// children at the final layout, a move as a translation that carries them (@ref LLP 1063 D6).
// Each example compiles (contract/cli/tests/it/styles.rs) and was filmed animating on the web.
struct slice_option motion_layout_property_refusal(struct slice property, struct slice supported);
// ---- contract/lower/src/native.rs --------------------------------------------------------------

// HTML's reserved hyphenated names (SVG and MathML elements).
extern const struct slice_list NATIVE_RESERVED;
// Whether `name` is a native module tag: `[a-z][a-z0-9_]*(-[a-z][a-z0-9_]*)+` and not reserved.
// The same string is the source spelling, the DOM tag and the module table's key; the hosts check
// it again on plan bytes.
bool native_is_module_tag(struct slice name);
// The tag a module name lowers to: a leaf `NativeView` that declares `display: block`. A custom
// element has no UA rule and would be inline in the browser; the row makes the web and the native
// box agree, and an authored `display` still wins.
struct tag_option native_tag(struct slice name);
// Whether an attribute on a module tag is a leftover: a module prop, not a row of the table. A
// renamed spelling (`fontSize`) is still refused with its CSS name, `class` is the style
// mechanism, and a `data-` word is the element's dataset, as a custom element's is (LLP 1075.003
// §3.3).
bool native_leftover(struct slice tag, const struct ast_attr *a);
// Whether `a`, written on module tag `tag`, is a prop the tag's package declares for its view:
// the module's even where the table names it too (`exact-camera` declares `object-fit`, which its
// viewfinders read, LLP 1133.008 D2). Only where written on the tag: a class's rows are its box's
// style. A renamed spelling is refused whatever is declared.
bool native_declared(struct lower_cx *cx, struct slice tag, const struct ast_attr *a);
// `attrs`, written on module tag `tag`, split into the declared props (`declared`) and the rest,
// which lower as any module tag's do; `None` when there are no declared props among them.
struct ast_attr_list_ast_attr_list_pair_option native_split_declared(struct lower_lowerer *lower, struct slice tag, struct ast_attr_list attrs);
// A known attribute a module tag cannot use, refused by name. The table binds before the module
// (LLP 1024 D1), so a known word on a module tag binds to its box, and the box uses only what any
// leaf box uses: layout, box and paint rows, the handlers, `testId`, `id`, `role`, ARIA,
// `disabled` and `inert` (the module's interaction suppression reads them), and `tabindex` — an
// allow-list: treating `command` as a module argument would send a host command the module never
// sees. Every other known word is refused, naming what it is: a text row (`color`), a form
// control's row (`appearance`) or prop (`value`), or another element's attribute (`command`,
// `href`). `class` and `data-*` never reach here, and an SVG element's own props
// (`svg_only_prop`, `mode`) stay the module's.
struct lower_error_option native_refused(struct lower_cx *cx, struct slice tag, const struct ast_attr *a);
// A module tag's attribute refused for what the name means elsewhere (a renamed spelling such as
// `size`, another element's `rows` or `name`) says what to do about it, as `refused` does: a
// module prop with a name Contract knows never reaches the module.
struct lower_error native_name_the_fix(const struct ast_node *n, struct lower_error e);
// The events a native view sends its box (`ExactNativeEvents`; the Apple host's
// `NativeViews.kinds`), the only handlers a module tag can fire.
extern const struct slice_list NATIVE_MODULE_EVENTS;
// Every module tag the file's views name, with where: the driver checks them against the app's
// roster (`bake-unknown-module`).
struct slice_syntax_span_pair_list native_module_tags(const struct ast_file *file);
struct slice_syntax_span_pair_list native_module_tags_in(struct ast_node_list nodes);
// A module node's name and props object: keys sorted, the last binding of a key winning, scalar
// values carried as strings (absent when none), evaluated with the node's bindings. App modules
// accept leftover attributes; package views refuse undeclared leftovers before writing them into
// the object. `native_typed.rs` handles record and list schemas and declared events.
bool lower_lowerer_native_bindings(struct lower_lowerer *self, struct slice tag, struct ast_attr_ref_list leftovers, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct event_kind_u32_plan_code_list_triple_list *handlers, struct lower_error *error);
// @ref LLP 1121 D7, D12 — whether an app can name a design token outside its views, so its plan
// keeps every token (or its design's `exports`) for the bindings: the one test for "an app with
// generated bindings". It has a data module (an `app.ts` or a Rust data crate beside it, or a
// source of the seam it reads and the app answers) or a native module (a custom element its views
// show, or modules or hatches its `app.json` declares). The driver finds what is on disk
// (`DesignSource::bindable`).
bool native_names_tokens_outside_views(const struct ast_file *file, const struct component_types *root);
// Whether a send goes to a mounted view. A module operation has no dot in its name.
bool native_is_command(const struct plan *plan, struct slice name);
// A view command names a single placement by literal id. The host captures its current
// incarnation when the action commits. A command whose own component places the view already has
// an address for each instance.
bool native_check_command(const struct plan *plan, struct ast_node_list view, struct slice name, struct expr_list args, struct syntax_span span, struct lower_error *error);
// ---- contract/lower/src/native_typed.rs --------------------------------------------------------

struct declared_view_option native_typed_declared(struct lower_cx *cx, struct slice tag);
struct slice_declared_view_map native_typed_declarations(struct lower_cx *cx);
// The extension and the package of each placed view.
struct slice_slice_pair_set native_typed_used_views(struct lower_cx *cx, struct ast_node_list nodes);
// Whether the package view `tag` declares a prop named `name`.
bool native_typed_declares_prop(struct lower_cx *cx, struct slice tag, struct slice name);
// Whether string literal `value` is one of the cases enum declaration `decl` (or its option)
// names: a literal infers to `string`, which no `enum<…>` admits otherwise.
bool native_typed_names_case(struct slice decl, struct slice value);
// Inference can widen a choice of literals to string. Check its branches against the package's
// vocabulary with the same contextual check used by component props.
bool native_typed_accepts_prop(struct slice decl, const struct expr *value, const struct types_ty *ty, const struct types_scope *scope, const struct types_shapes *shapes);
// `ty`'s schema (module doc); `None` for a type no JSON carries.
struct json_option lower_lowerer_prop_schema(struct lower_lowerer *self, const struct types_ty *ty, uint32_t depth);
// Check only the parameters left after binding the component's arguments.
bool lower_lowerer_view_event(struct lower_lowerer *self, struct slice tag, struct slice_list args, bool local, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct event_kind_u32_plan_code_list_triple *out, struct lower_error *error);
// ---- contract/lower/src/nodes.rs ---------------------------------------------------------------

bool lower_lowerer_prepare_element(struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct element_step *out, struct lower_error *error);
// ---- contract/lower/src/options.rs -------------------------------------------------------------

// HTML's content model for a menu, which every host reads: a `select` holds `option`s and
// `optgroup`s, and an `optgroup` holds `option`s. Each holds them directly, or through `for`,
// `if` and `match`, which are not elements.
bool options_check_nesting(struct slice tag, struct slice_option parent, struct syntax_span span, struct lower_error *error);
// An `optgroup` has a `label` and no look of its own: the platform draws the heading.
bool options_check_optgroup(struct slice tag, struct ast_attr_list attrs, struct syntax_span span, struct lower_error *error);
bool options_datalist_attr(struct slice name);
// A `datalist` shows nothing itself, so it has the `id` that an `input` names and no look. An
// `option` in one is a suggestion: its field holds the value, and it has one line.
bool options_check_datalist(struct slice tag, struct slice_option parent, struct expr_list positional, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct lower_error *error);
// HTML shows these two characters as one space, and a title of an app does not hold them.
#define OPTIONS_LINE TEXT("\t\n")
// The text of an `option` that holds one `text` or two, and whether it has two. `LINE` between
// them tells a native menu where the second line begins.
bool options_held_text(struct slice tag, struct expr_list positional, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct expr_bool_pair_option *out, struct lower_error *error);
// ---- contract/lower/src/origin.rs --------------------------------------------------------------

bool origin_origin_new(const struct ast_file *file, struct origin_origin_option *out, struct lower_error *error);
bool origin_origin_encode(struct origin_origin *self, struct plan plan, struct collection_plan_u8_list_pair *out, struct lower_error *error);
bool origin_state_new(const struct ast_file *file, struct origin_state_option *out, struct lower_error *error);
bool origin_state_serves(const struct origin_state *self, struct slice source);
void origin_state_set_paging(struct origin_state *self, struct paging paging);
bool origin_state_encode(struct origin_state *self, struct plan plan, struct collection_plan_u8_list_pair *out, struct lower_error *error);
bool origin_state_is_window(const struct origin_state *self, const struct expr *list);
void origin_state_set_action(struct origin_state *self, uint32_t action);
bool origin_state_has_write(const struct origin_state *self, struct syntax_span at);
void origin_state_list_pitch(struct origin_state *self, struct ast_attr_list attrs, struct ast_node_list children);
void origin_state_set_region(struct origin_state *self, const struct expr *list, uint32_t region);
bool lower_lowerer_declare_origin(struct lower_lowerer *self, struct lower_error *error);
bool lower_lowerer_origin_subject(struct lower_lowerer *self, const struct expr *list, const struct types_scope *scope, uint16_t locals, struct plan_code_types_ty_pair *out, struct lower_error *error);
struct types_ty_option lower_lowerer_origin_status(struct lower_lowerer *self, struct asm_ *asm_, struct slice name, struct expr_list args, const struct types_scope *scope);
bool lower_lowerer_origin_write(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args, struct syntax_span at, const struct types_scope *scope, uint16_t locals, bool bind_id, struct lower_error *error);
struct types_ty origin_failure_type(void);
bool origin_write_bound(struct stmt_list body, struct syntax_span_collection_write_map writes, uint8_t count, struct syntax_span_option call, void (*named)(void *context, struct syntax_span, const struct collection_write *), void *context, uint8_t *out, struct lower_error *error);
// ---- contract/lower/src/overflow.rs ------------------------------------------------------------

// A lone hidden axis can make its neighbour compute to auto. Only declared scrolling on every
// branch requests a native scroll view.
void overflow_record_scroll_box(struct sites *sites, uint32_t id, const struct tag *tag, struct ast_attr_list attrs);
bool overflow_requests_scroll(const struct tag *tag, struct ast_attr_list attrs);
// A literal `overflow`'s x and y values: `"hidden auto"` is x hidden and y auto, one value is
// both axes'.
struct slice_slice_pair overflow_axes(struct slice text);
// The literal values `e` can take, `None` for one that declares nothing (an absent arm, `""`,
// `"unset"`: the row's default); `None` overall when some value is computed.
struct slice_option_list_option overflow_arms(const struct expr *e);
// The rows `attrs` declare, over `y`: a scroller's `scroll`, else `visible` (x is `visible`).
struct slice_option_slice_option_pair_list overflow_overflow_declared(struct ast_attr_ref_list attrs, struct slice y, const struct expr *(*input)(void *context, const struct expr *), void *context);
struct overflow_overflow overflow_overflow_of(struct ast_attr_ref_list attrs, struct slice y);
// Whether some case may scroll on either axis: a known axis that is neither `visible`, `clip` nor
// `hidden`, or a known non-`visible` axis beside a computed one (a `visible` there would compute
// to `auto`).
bool overflow_overflow_may_scroll(const struct overflow_overflow *self);
// Whether y scrolls in every case (`Some(true)`), in none (`Some(false)`), or the compiler cannot
// tell (`None`).
struct bool_option overflow_overflow_scrolls_y(const struct overflow_overflow *self);
// Whether y may scroll: a known y that scrolls, or a computed y. A computed x beside a `visible`
// y is not counted: before the two-value split no x row made a scroll ancestor.
bool overflow_overflow_may_scroll_y(const struct overflow_overflow *self);
// Whether every case keeps a vertical scroll port free of horizontal scrolling (`x` clipped and
// `y` scrolling).
bool overflow_overflow_clipped_vertical(const struct overflow_overflow *self);
// Whether every case scrolls along `x` and clips `y`.
bool overflow_overflow_clipped_horizontal(const struct overflow_overflow *self);
// `-exact-scroll-clip-margin` widens the clip beside the one axis that a `scroll` moves along.
bool overflow_check_clip_margin(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
// ---- contract/lower/src/pages.rs ---------------------------------------------------------------

bool lower_lowerer_lower_pages(struct lower_lowerer *self, uint32_t resource, struct slice name, const struct resource_pages *pages, const struct types_ty *cursor, const struct types_scope *scope, struct lower_error *error);
// ---- contract/lower/src/params.rs --------------------------------------------------------------

// The prefix every param's token name has, which no design token may.
#define PARAMS_PREFIX TEXT("param.")
// A file's part of a token name: FNV-1a of its root-relative path, as eight hex digits after an
// `f` (a name's segment starts with a letter).
struct slice params_file_hash(struct slice file);
// The token name of param `param` of the component `identity` (`post.contract#PostButton`).
struct slice params_token_name(struct slice identity, struct slice param);
// The full name of param `param` of `identity`.
struct slice params_full_name(struct slice identity, struct slice param);
// Every param of `file`'s components, as tokens, in declaration order: its Contract components',
// then its design's and its packages' designs' (`design_tokens`; a package's named
// `<package>/<file>#Name`, stage 12 B1).
struct param_token_list params_tokens(const struct ast_file *file);
// The params of the design's components that aren't Contract (D15), as tokens: each named by the
// design file and its component, its `in low..high` a `range` and its metadata a Contract param's
// attributes; with what is refused in them (an attribute no param admits, a `param.` name its
// component does not declare). Its declaration makes each a root. None when the design does not
// parse: its check says why.
struct param_token_list_lower_error_list_pair params_design_tokens(const struct design_source *design);
// Every component's identity in `file`, with params or none.
struct slice_list params_identities(const struct ast_file *file);
// Two declaring files whose paths hash alike: their params' token names would be one, so the
// build is refused, naming both.
struct lower_error_list params_collisions(struct param_token_list params);
// Where a param's token is said to be written in a design it is added to: line `LINE` + its
// index, past any design's own and below the compiler's synthetic tokens'.
enum : uint32_t { LOWER_PARAMS_LINE = 536870912 };
// `params`, and the identity of every component of the app (`components`), as the design's folds
// take them. `file` names the design being edited, whose current defaults replace the loaded
// ones.
struct forma_params_params params_folds(struct param_token_list params, struct slice_list components, struct slice_option file);
// `design` laid out with `params` (`exact_forma::params::laid`): each a token of its kind on line
// `LINE` + its index, the design's `params` lines in their places, icon aliases resolved.
// `components`: every component's identity, for what a short name names.
void params_add_to(struct design *design, struct param_token_list params, struct slice_list components);
// `message` with each param's token name written as its full name: what an author reads never
// names the hash.
struct slice params_shown(struct slice message, struct param_token_list params);
// The index of `params`' token names.
struct params_shown params_shown_new(struct param_token_list params);
// Names a repair can write back into the row that read the params.
struct params_shown params_shown_local(struct param_token_list params);
// `message` with each param's token name replaced by its indexed name.
struct slice params_shown_text(const struct params_shown *self, struct slice message);
// The kinds a param may be (D3's, and an icon).
extern const struct slice_list PARAMS_KINDS;
// The controls a param of `kind` takes (D15's table).
struct slice_list params_controls(struct slice kind);
// Each param's declaration checked as written: its kind, its control for that kind, `select` with
// its `options`, a `range` on a kind that has one, a positive `step`, a `priority` of 1, 2 or 3.
// Those whose kind is no kind are left out of the design (their index in `params`).
struct lower_error_list_size_list_pair params_declared(struct param_token_list params);
// Each param checked as it folds, for every tuple: a ranged length is px (`forma-range-unit`) and
// every value is inside its range; a `select`'s options name tokens of its kind. A param the
// design sets (`overridden`, each token with its line's span) has its range checked as each value
// is written (`written_ranges`, which passes that value's span as `written`), and the rest
// refused at its line.
struct lower_error_list params_folded(struct param_token_list params, const struct folding *folding, struct slice_syntax_span_pair_list overridden, struct syntax_span_option written);
// The tokens of `folding`.
struct params_folded params_folded_new(const struct folding *folding);
// `folded` over a folding's tokens found by name.
struct lower_error_list params_folded_in(struct param_token_list params, const struct params_folded *folding, struct slice_syntax_span_pair_list overridden, struct syntax_span_option written);
// Each value a line of the design's `params` block writes (its own and each `when` line's) that
// folds outside its param's range in some tuple, or to a length that is no px
// (`forma-range-unit`), at that value's line and column: each is folded on its own in its param's
// place, so a `when` value no tuple picks is checked too, as written, a token's or a `calc()` as
// well as a literal. A value that does not fold is the fold's to say. `file` names the design
// being edited, as in `folds`.
struct u32_u32_lower_error_triple_list params_written_ranges(const struct design *design, struct param_token_list params, struct slice_list identities, const struct vocab *vocab, struct slice_option file);
// Each line of the design's `params` block the build refuses, at its name: a short name two
// components share (`forma-param-ambiguous`), and a second line for one param
// (`forma-param-twice`). The compiler and the design server both refuse a design with one.
struct u32_u32_lower_error_triple_list params_entry_errors(const struct design *design, struct param_token_list params, struct slice_list identities);
// Each line of the design's `params` block that names no param of the app, as a warning
// (`forma-param-unknown`, D15): its declaring file moved or was renamed, or the param was
// removed, so the value no longer applies. A short name two components share is the build's
// refusal.
struct lower_error_list params_unknown(const struct design *design, struct param_token_list params, struct slice_list identities, uint32_t source_id);
// The resolver of `params` among the app's components (`identities`).
struct params_resolver params_resolver_new(struct param_token_list params, struct slice_list identities);
// Each param's first line in the design's `params` block, by its token (one pass, where a scan of
// the lines per param was params x lines).
struct slice_syntax_token_ref_map params_resolver_lines(const struct params_resolver *self, const struct design *design);
// As `resolve` answers.
bool params_resolver_resolve(const struct params_resolver *self, struct slice name, const struct param_token **out, struct lower_error *error);
// A param's `range`, as `(low, high)`.
struct f64_f64_pair_slice_result_option params_range(const struct component_param *p);
// A param attribute's number: written as one, or as a string of one.
struct f64_option params_number(const struct param_value *v);
// ---- contract/lower/src/params/rewrite.rs ------------------------------------------------------

// Whether attribute `name` of an element tagged `tag` is a row a param may stand in.
bool rewrite_row(struct slice tag, struct slice name);
// Whether an image's source `e` is a symbol's (`symbol:…`), the one source a token names; a URL
// or an asset's path is no row.
bool rewrite_symbolic(const struct expr *e);
// The first operand of a `+` chain.
const struct expr *rewrite_leftmost(const struct expr *e);
// Whether attribute `name` of `tag` is an image's source (named).
bool rewrite_source(struct slice tag, struct slice name);
// Each `param.<name>` whole word of `text` outside quotes, not after `#`, and (`glued`) not
// touching a template hole at its start or end, with its byte range and name; and the quote
// `text` leaves open, starting in `quote` (a template's earlier text's). Only dotted names
// matching the internal token form are included, so authored internal tokens are refused without
// treating ordinary dotted text as a param reference.
struct size_size_slice_triple_list_scalar_option_pair rewrite_found(struct slice text, struct bool_bool_pair glued, struct scalar_option quote);
// A text on its own: a param's default, a `select`'s options.
extern const struct rewrite_at REWRITE_PLAIN;
// `written` for a text on its own: a design component's param default.
struct slice rewrite_plain(struct slice text, struct slice_option (*named)(void *context, struct slice), void *context, struct slice_list *bad);
// `text` with each `param.<name>` `found` in it written by `named`; a name `named` does not know
// is pushed to `bad`.
struct slice rewrite_written(struct slice text, struct rewrite_at at, struct slice_option (*named)(void *context, struct slice), void *context, struct slice_list *bad);
// Visit each string literal and template text in `e`, everywhere in it; `value`: whether `e`
// supplies a row's value, which its strings and templates do through `?:` branches, `match` arms,
// a `let`'s body and `+` (as `crate::motion` writes a motion token in), and nothing else does: a
// `let` (an expansion's shared derive or call) is read by name, a comparison too, so its value is
// data.
void rewrite_texts(struct expr *e, bool value, void (*f)(void *context, struct slice *, struct rewrite_at), void *context);
// `texts`; `quoted`: inside a template's hole inside quotes.
void rewrite_walk(struct expr *e, bool value, bool quoted, void (*f)(void *context, struct slice *, struct rewrite_at), void *context);
// The places a param may be named in a component's view: each row's value, each image's `symbol:`
// source, and each argument to another component (the param passes to it: `reached` refuses one
// the child reads otherwise than as a row's value).
void rewrite_view(struct ast_node_list *list, void (*visit)(void *context, struct expr *, bool), void *context);
// Every expression of the expanded view `list`, with whether it is a row's value (`view`'s
// places) or anything else the view reads (a text's content, an attribute that is no row, a
// condition, a list).
void rewrite_everything(struct ast_node_list *list, void (*visit)(void *context, struct expr *, bool), void *context);
// Each place in the expanded `root` (every component inlined, its declarations lifted) where a
// param's token, passed through a prop, reached something other than a row's value: a text's
// content, an attribute that is no row, a computation in a row (a function's argument, a
// condition), a state, a derive or an action. Refused (`forma-param-scope`), naming the param in
// full.
struct lower_error_list rewrite_reached(struct lower_cx *cx, const struct ast_component *root, struct param_token_list params);
// A refusal of a param named where no component owns it.
struct lower_error rewrite_scoped(struct syntax_span span, struct slice name, struct slice place, struct slice fix);
// The `param.` words a string in `e` writes, each with its literal's span.
struct slice_syntax_span_pair_list rewrite_named_in(struct expr *e);
// Rewrite `param.<name>` where each component of `file` names its params (module docs) to the
// param's token name; refuse a name the component does not declare (`forma-param-unknown`), and
// one where no component owns it (`forma-param-scope`).
struct lower_error_list rewrite(struct ast_file *file);
// Each style of `file` (one source, before `rewrite`) its one applying component owns and that
// names a `param.`: ownership is a file's, and a file that imports the style and applies it too
// is only seen once the sources are one (`escaped`).
struct owned_list rewrite_owned(const struct ast_file *file);
// Each `Owned` style a component of another source applies too, in the sources made one
// (`forma-param-scope`): its `param.` names were its owner's, and a second applier would read
// them.
struct lower_error_list rewrite_escaped(const struct ast_file *file, struct owned_list owned);
// Each style a `class` names, with the components (by index) whose views name it there.
struct slice_size_list_pair_list rewrite_owners(const struct ast_file *file);
// The param token names a component's rows read.
struct slice_list rewrite_read(struct ast_component *c);
// Each param of `file` no row of its component reaches, directly or through another of its params
// (`forma-param-unused`); a state part's row is a row (D8, D15's `pressed`).
struct lower_error_list rewrite_unused(const struct ast_file *file);
// ---- contract/lower/src/part_colors.rs ---------------------------------------------------------

struct slice_option part_colors_key(struct slice name);
// An empty pair restores the platform scrollbar colors.
bool part_colors_components(struct slice property, struct slice value, struct slice_list *out, struct slice *error);
bool lower_lowerer_check_part_colors(struct lower_lowerer *self, const struct ast_attr *attr, const struct types_scope *scope, struct lower_error *error);
// ---- contract/lower/src/plurals.rs -------------------------------------------------------------

// The cardinal plural rules of CLDR 48: when a number has a category other than `other`. A
// language that is not listed has `one` for 1.
//
// `n` is the absolute value, and a range such as `n = 2..4` holds for whole numbers only. `t = 1`
// holds when the printed number ends so. It replaces CLDR's conditions on fraction digits.
extern const struct slice_slice_slice_pair_list_pair_list RULES;
struct slice_slice_pair_list plurals_rules(struct slice locale);
struct arms plurals_arms(struct slice key, struct slice locale, struct slice text);
// `None` when every table has one text for `key`.
struct plurals_choice_option plurals_choice(const struct strings_strings *strings, struct slice key);
// Leave the key of the chosen text on the stack.
void plurals_choice_emit(const struct plurals_choice *self, struct slice key, uint32_t locale, const struct plurals_selector *at, struct asm_ *asm_, struct plan_builder *b);
void plurals_arm(struct slice key, struct plurals_test_slice_pair_list tests, const struct plurals_selector *at, struct asm_ *asm_, struct plan_builder *b);
// Whether any of the tests holds, or whether all of them do.
void plurals_fold_slice(struct asm_ *asm_, struct slice_list tests, bool any, void (*emit)(void *context, struct asm_ *, struct slice), void *context);
// Whether any of the tests holds, or whether all of them do.
void plurals_fold_opcode(struct asm_ *asm_, struct opcode_list tests, bool any, void (*emit)(void *context, struct asm_ *, enum opcode), void *context);
void plurals_holds(struct asm_ *asm_, struct plan_builder *b, struct slice rule, const struct plurals_selector *at);
void plurals_relation(struct asm_ *asm_, struct plan_builder *b, struct slice test, uint16_t size);
// ---- contract/lower/src/popover_surface.rs -----------------------------------------------------

// Whether `name` is a row that draws a box's surface: its background, a border's line or a shadow
// (a border's corner draws none), or a material, in any state (`:hover background-color` and
// `:active background-color` are authored surfaces too).
bool popover_surface_surface(struct slice name);
bool popover_surface_authored(struct ast_attr_list attrs);
// The mark on a popover whose author wrote no surface on it or its active class arm (a sheet's
// implied row is no author's). Read classes before expansion: an absent row and an authored
// `none` must stay distinct. A menu (`role="menu"`) is the platform's menu, never painted.
struct ast_attr_option popover_surface_implied(struct ast_attr_list attrs, struct syntax_span span, struct ast_attr_list_option (*style)(void *context, struct slice), void *context);
// `defaultSurface` is the compiler's: an author's would claim the platform's surface where they
// wrote their own, or none on a node no popover is.
bool popover_surface_check_authored(struct ast_attr_list attrs, struct lower_error *error);
// ---- contract/lower/src/region_nodes.rs --------------------------------------------------------

bool lower_lowerer_lower_other_node(struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag, struct keyframes_limit_option svg_limit, struct lower_error *error);
// ---- contract/lower/src/resource_args.rs -------------------------------------------------------

bool lower_lowerer_resource_args(struct lower_lowerer *self, const struct ast_component *root, const struct types_scope *scope, struct owned_row_list owned, bool has_account_partition, struct lower_error *error);
bool launch_walk_within(struct launch_walk *self, struct slice_list names, const struct expr *body, struct slice *error);
bool launch_walk_expr(struct launch_walk *self, const struct expr *expr, struct slice *error);
// ---- contract/lower/src/roles.rs ---------------------------------------------------------------

// Visit each result of a role or ID reference. A value unknown here is `None`.
bool roles_literals_lower_error(const struct expr *value, bool (*visit)(void *context, struct slice_option, struct syntax_span, struct lower_error *error), void *context, struct lower_error *error);
// Visit each result of a role or ID reference. A value unknown here is `None`.
bool roles_literals_slice_option(const struct expr *value, bool (*visit)(void *context, struct slice_option, struct syntax_span, struct slice_option *error), void *context, struct slice_option *error);
// Visit each result of a role or ID reference. A value unknown here is `None`.
bool roles_literals_unit(const struct expr *value, bool (*visit)(void *context, struct slice_option, struct syntax_span), void *context);
struct expr_ref_list lower_roles_results(const struct expr *value);
// The role that applies to a written `role` (WAI-ARIA 1.3 §5.4: the first token that names a
// role, matched ASCII case-insensitively, as the web host's `role_is` reads one), in ARIA's own
// spelling.
struct slice_option roles_applied(struct slice written);
bool roles_check_widgets(struct slice tag, const struct tag *element, struct ast_attr_list attrs, struct lower_error *error);
bool roles_widget_value(enum generated_prop_id prop, const struct expr *value, const struct types_ty *ty, const struct types_ty **out, struct lower_error *error);
bool roles_check(const struct expr *value, struct lower_error *error);
// ---- contract/lower/src/root_names.rs ----------------------------------------------------------

// Each name to its first index, as `position` finds it.
struct slice_size_map root_names_first(struct slice_list names);
// The root's states (`Ok`) and mutations (`Err`) by name, to the first declaration's index; a
// state wins over a mutation of the same name.
struct slice_size_size_result_map root_names_slots(const struct ast_component *root);
// ---- contract/lower/src/routes.rs --------------------------------------------------------------

struct declared_routes_meta_option declared_routes_meta_from_file(const struct ast_file *file);
struct slice_option lower_routes_route_arm_match(const struct expr *cond);
struct slice_syntax_span_pair_option routes_detents(const struct route_decl *row, bool android);
// Synthesize navigation IR props from declarative `routes` when not authored explicitly (LLP 1212
// D2/D3).
bool lower_lowerer_bind_navigation(struct lower_lowerer *self, bool first_root, struct syntax_span span, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, struct sites_origin_list_option *origins, struct lower_error *error);
void lower_lowerer_declare_routes(struct lower_lowerer *self, const struct ast_file *file);
bool lower_lowerer_compile_route_guards(struct lower_lowerer *self, const struct ast_file *file, const struct types_scope *scope, struct lower_error *error);
bool lower_lowerer_compile_path(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args, struct syntax_span span, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// A route's policy fields (LLP 1048.003 D5): `render=client|build|cached| request`, undeclared
// `client`; `activate=idle|never|interaction`, inferred when undeclared; `paint=settled|boot`
// (LLP 1048.005), undeclared `settled`. Each value is a word, read by its spelling.
bool routes_route_policy(const struct route_decl *row, struct render_policy_activate_policy_paint_policy_triple *out, struct lower_error *error);
// A picker can return only to an action declared by this use of its screen.
struct size_option routes_receiver(const struct expanded *ex, size_t caller, const struct expr *value);
// ---- contract/lower/src/routes/place.rs --------------------------------------------------------

// @ref LLP 1116.006 D2 — the attribute marking a box as the split's own placeholder, written as a
// literal: a wide window's split shows it in the detail pane while nothing is selected, and it is
// no box anywhere else (its `display` is `none`, which the web shell overrides there).
const struct ast_attr *place_split_placeholder(struct ast_attr_list attrs);
bool nav_place_is_root(const struct nav_place *self, bool first_root, struct ast_attr_list attrs);
// @ref LLP 1116 D6, LLP 1115 D5 — the app's first element carrying a `navigationKey` is the
// navigation root with or without `navigationBack`. One that names no Back control is given the
// empty name, which no element's `id` carries: every host and the runner find the root by that
// attribute, and the platform's Back from a route is then the root's `navigate`, else the
// router's own `back`.
struct ast_attr_list_option nav_place_unnamed(const struct nav_place *self, bool first_root, struct ast_attr_list attrs, struct syntax_span span);
// @ref LLP 1116.007 D5 — a route whose scroll is a grouped list is on the grouped page's ground
// (the metric `grouped-page-ground`), bar to bottom edge: on iOS the role
// `-exact-grouped-background`, as a hand-built `UITableViewController`'s screen is, so what sits
// between the `header` and the list (a segmented switcher, a summary) is on the list's grey, not
// the page's white; on the web the page's own ground, on which the list's cards stand. The row is
// the compiler's, set and not written (LLP 1115.000 D2), and pushed before the author's, so a
// `background-color` on the route (or its class) wins; a box between the header and the list
// paints its own, over it. Each host resolves the role its own way (`systemGroupedBackground` on
// iOS). `None` where this is no route, or the route's scroll is anything else or cannot be told.
struct ast_attr_list_option nav_place_grouped_page(const struct nav_place *self, struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span);
// @ref LLP 1116.009 D3 — a sheet is never transparent: a route that
// `navigationPresentation="modal"` presents is on the page's own ground, `-exact-background`,
// unless its author said otherwise. A hand-built UIKit sheet is never see-through: it has the
// system background, or below its large detent UIKit's glass, to which the iOS host leaves this
// ground (LLP 1141.001 D3); a web or Mac host keeps the covered route in view, so a form whose
// author wrote no background would be see-through there. The row is the compiler's, set and not
// written (LLP 1115.000 D2) and pushed before the author's, as `grouped_page`'s is, so a
// `background-color` on the route (or its class) wins; and it runs after it, so a sheet that
// scrolls a grouped list is on that grey. A presentation that is computed is not told, and `None`
// is a route that is not a sheet, or already says its ground.
struct ast_attr_list_option nav_place_sheet_page(const struct nav_place *self, struct ast_attr_list attrs, struct syntax_span span);
bool nav_place_may_cover(const struct nav_place *self, struct ast_node_list roots);
bool nav_place_primary_scroll(const struct nav_place *self, struct ast_attr_list attrs);
// Whether an element here with `attrs` is a route: a child of the navigation root or of a linked
// `role="tabpanel"` in it, with a `navigationKey`.
bool nav_place_is_route(const struct nav_place *self, struct ast_attr_list attrs);
// The place of `tag`'s children, or the refusal of a route `tag` that no host would find here.
bool nav_place_enter(const struct nav_place *self, bool first_root, struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct nav_place *out, struct lower_error *error);
bool place_covers_sides(const struct ast_attr *attr);
// Possible links from the first linked tablist, as hosts discover it. Computed roles allow panel
// routes without ruling out root-child routes.
struct expr_list_bool_pair place_linked_tabs(struct ast_node_list children);
bool place_may_name(const struct expr *control, const struct expr *panel);
struct bool_option place_matches_id(const struct expr *value, struct slice name);
// A route's literal `navigationScroll` names its content scroller by HTML id (LLP 1075.003 §3.5),
// resolved inside the route as `navigationBack` is. Refused only where that provably fails: no
// element of the route can carry the id, or every one that does is a plain box that never scrolls
// on y. Anything the compiler cannot see through — an open id or overflow, a class, an unexpanded
// use — is given the benefit.
bool place_check_scroll(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct slice_option *out, struct lower_error *error);
// The tags that are plain boxes: they scroll only where an `overflow` row says so.
extern const struct slice_list PLACE_PLAIN;
// Whether a route's content scroller is a grouped list (`list appearance="auto"`, `listStyle`
// `inset-grouped` or `grouped`: the two that draw the grouped grey), resolved as the hosts
// resolve it (LLP 1115.000 D11.1): the element a literal `navigationScroll` names by `id`, else
// the shallowest one that scrolls on y, eight levels down at most, in tree order at each depth.
// False where the compiler cannot tell (a computed name or id, a class or a computed row on a box
// that may scroll): the platform's default is then not supplied, as a doubt is never the author's
// loss.
bool place_scrolls_a_grouped_list(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children);
// Whether a box scrolls on y by its literal rows, `None` where a class, a style or a computed row
// may say otherwise: a `scroll` or `list` unless an overflow row stills it, a plain box only by
// `overflow` `auto` or `scroll`.
struct bool_option place_scrolls_y(struct slice tag, struct ast_attr_list attrs);
// ---- contract/lower/src/row_look.rs ------------------------------------------------------------

#define ROW_LOOK TEXT("-exact-row-look")
// Whether `a` is a look a node marked `ROW_LOOK` yields to a grouped list's row (the design
// server's write check keeps no row of it, `theme::scan`).
bool row_look_look(const struct ast_attr *a);
// `node` without the look it yields to a grouped list's row, and without the attribute; `None`
// when it yields none.
struct ast_node_option row_look_yielded(const struct ast_node *node);
// ---- contract/lower/src/scale.rs ---------------------------------------------------------------

// The design's declared token names, for `values` (`theme::declare_theme` and the lint's scope
// set them).
void scale_declare(struct lower_cx *cx, struct slice_list names);
// The base scale's values for `text` when it is a base name the design does not define: each px
// column's length, distinct, as a token's values over the tuples are (what a row checks). A base
// varies by column, never by an app axis, so it is no `forma-inherited-axis`. `None` for any
// other text.
struct slice_list_option scale_values(struct lower_cx *cx, struct slice text);
// A length token's value over base names the design leaves unset (LLP 1121 D11, stage 12 B2): its
// px in each column, by the column's name, as that column's host folds it (`scale::evaluate`, the
// terminal's cells as px, which its spaces then round as every space there does). `None` for any
// other text.
struct slice_f32_pair_list_option scale_columns(struct slice value);
// Why an expression `unfolded` names doesn't fold.
#define SCALE_UNFOLDED TEXT("past the kernel's `calc()` limits (32 values, 32 levels) or past the lengths a host holds")
// The first column a length's expression over base names doesn't fold in (past the kernel's
// `calc()` limits, `MAX_VALUES` terms): what the build refuses, so no host meets a value it can't
// read. `None` for one that folds in every column, or any other text.
struct slice_option scale_unfolded(struct slice value);
// A shadow token's value over base names the design leaves unset (LLP 1121 stage 12 B3): its text
// in each column, by the column's name, each length over one folded to px as that column's host
// folds it (`scale::fold_lengths`), `None` in a column it doesn't fold in. `None` for any other
// text.
struct slice_slice_option_pair_list_option scale_shadow_columns(struct slice value);
// Why a token over base names the design leaves unset is refused, with its id: a length's
// expression that doesn't fold in a column (stage 12 B2), or a shadow whose lengths don't fold in
// one, or whose px there the row's codec refuses, a blur gone negative (B3). The first column it
// fails in is named, so no host meets a value it can't read. `None` for one every column reads,
// or any other value.
struct slice_slice_pair_option scale_refusal(enum measure_kind kind, struct slice name, struct slice v);
// `columns`, and a bare base name the design leaves unset's too: what a ranged param checks.
struct slice_f32_pair_list_option scale_ranged(struct slice value);
// px as a length's text: `-2px`.
struct slice scale_px(float n);
// A token's values, each over base names as its columns' (what a row checks: every column's, as
// every tuple's), distinct.
struct slice_list scale_expanded(enum measure_kind kind, struct slice_list values);
// Where among `values` (a token's of `kind`, over its tuples) one is `px_text`: the columns a
// value over base names is it in, said with the value (`on mac (`calc(space.md - 12px)`)`);
// `None` when none is.
struct slice_option scale_place(enum measure_kind kind, struct slice_list values, struct slice px_text);
// The base names' lengths outside Exact (the DTCG export, `forma gen`'s CSS), where no host's
// column applies: the neutral column's, the web's look, px at the default root, from the kernel's
// table.
struct slice_slice_pair_list scale_sizes(void);
// ---- contract/lower/src/scroll_bounds.rs -------------------------------------------------------

// A native sheet is as tall as its content, up to the height of the screen. A `dialog` that holds
// one `scroll` and nothing else becomes a flex column, so the `scroll` shrinks to fit the sheet.
// A browser scrolls the dialog itself, and the web leaves these rows out.
struct ast_attr_list_option scroll_bounds_sheet_column(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span);
// Whether an expression is the CSS keyword `word`.
bool scroll_bounds_is_keyword(const struct expr *value, struct slice word);
// Whether a `height` or `max-height` can stop a box from growing with its content. A computed
// value is taken as a limit.
bool scroll_bounds_limits_height(const struct expr *value);
// The document's root stacks and is not bounded.
extern const struct parents PARENTS_ROOT;
extern const struct parents PARENTS_NONE;
struct bool_bool_pair_list parents_each(struct parents self);
struct parents parents_and(struct parents self, struct parents other);
// The element itself as a parent, at each place where it is drawn.
struct parents parents_inside(struct parents self, struct slice tag, struct generated_style_id_slice_pair_list fixed, struct ast_attr_list attrs);
// The parents that the shared component `name`, called under `call`, gives its `children`.
bool lower_lowerer_fill_parents(struct lower_lowerer *self, struct slice name, struct parents call, struct parents *out, struct lower_error *error);
// Whether a row that `Parents::inside` reads takes its value from the call of `c`.
bool scroll_bounds_sized_by_call(const struct ast_component *c, struct ast_attr_list attrs);
// Refuses a `scroll` that nothing bounds and that a parent stacks, so it would grow with its
// content and never scroll. `named` says that it has the word `document`.
bool scroll_bounds_check(struct ast_attr_list attrs, bool named, struct parents parents, struct syntax_span span, struct lower_error *error);
// Whether a box lays its in-flow children out top to bottom, as far as its literal `display` and
// `flex-direction` say. A flex row and a grid size their items from the container (CSS Flexbox 1
// §9.4 `stretch`, CSS Grid 1 §11.3), a `canvas` positions its own, and a computed `display` or
// direction is the bake's.
bool scroll_bounds_stacks(struct slice tag, struct generated_style_id_slice_pair_list fixed, struct ast_attr_list attrs);
// Whether the flex grow and basis, from the `flex` shorthand and the `flex-grow` and `flex-basis`
// longhands in the order written, bound the box: a positive grow (it takes the container's free
// space) or a definite basis, zero included (`flex="0 0 0px"` is an empty scrollport, as
// `height=0` is). A computed value is left to the bake's lint.
bool scroll_bounds_flex_bounds(struct ast_attr_list attrs);
// Opposing insets size an absolutely positioned box on that axis (CSS 2 §10.3.7 and §10.6.4).
bool scroll_bounds_insets_bound(struct ast_attr_list attrs, bool include_inline);
// ---- contract/lower/src/scroll_zoom.rs ---------------------------------------------------------

#define SCROLL_ZOOM_NAME TEXT("-exact-max-zoom")
bool scroll_zoom_check(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct lower_error *error);
// A computed number has its floor of 1 when the page runs.
bool scroll_zoom_takes(const struct expr *value);
// The most elements that `nodes` can show at once. A loop can show several.
size_t scroll_zoom_most(struct ast_node_list nodes);
void scroll_zoom_each(struct ast_node_list nodes, void (*see)(void *context, struct ast_attr_list), void *context);
// ---- contract/lower/src/search.rs --------------------------------------------------------------

// UIKit places only the search field of a header.
bool search_check_placement(struct slice tag, bool in_header, struct ast_attr_list attrs, struct lower_error *error);
// Whether the element is a search field.
bool search_is_search(struct slice tag, struct ast_attr_list attrs);
bool search_check_results(struct slice tag, struct slice_option parent, struct ast_attr_list attrs, struct lower_error *error);
// Only the search bar of a header can keep its scopes back. UIKit reads the choice once.
bool search_check_scopes(struct slice tag, bool in_header, struct ast_attr_list attrs, struct lower_error *error);
// ---- contract/lower/src/selection.rs -----------------------------------------------------------

struct expr selection_leaves(const struct expr *e, struct expr (*f)(void *context, const struct expr *), void *context);
struct selection_choice selection_choice_unwritten(struct syntax_span span);
struct selection_choice selection_choice_row(const struct expr *value, struct syntax_span span);
bool selection_choice_choose(struct expr condition, struct selection_choice yes, struct selection_choice no, struct slice_option name, struct syntax_span_syntax_span_pair_option class, struct selection_choice *out, struct lower_error *error);
bool lower_lowerer_selection_program(struct lower_lowerer *self, const struct plan *plan, const struct ast_file *file, struct lower_error *error);
// Compile one queued choice under the name tables now active.
bool lower_lowerer_selection(struct lower_lowerer *self, struct selection_pending p, struct authored *authored, struct selection *out, struct lower_error *error);
struct authored authored_new(const struct ast_file *file);
const struct authored_attribute *authored_get(struct authored *self, struct syntax_span span);
void authored_record(struct authored *self, struct sites *sites, uint32_t node, const struct plan *plan, struct bindings_row_list bindings, struct sites_origin_list origins, struct u16_set competing, struct u8_bindings_row_list_pair_list looks, const struct ast_attr *class, struct slice_ast_attr_list_map styles);
struct number_arm_option number_arm_new(const struct expr *expr);
bool number_arm_read(const struct number_arm *self, struct bytes_reader *code);
// ---- contract/lower/src/shape_types.rs ---------------------------------------------------------

bool shape_types_is_module_call(const struct ast_file *file, struct slice name);
bool lower_lowerer_declare_shapes(struct lower_lowerer *self, const struct ast_file *file, struct lower_error *error);
// ---- contract/lower/src/sharing.rs -------------------------------------------------------------

struct fnv_hasher fnv_build_hasher_build_hasher(struct fnv_build_hasher self);
enum : size_t { MAX_SHARED_DEPTH = 48 };
struct sharing sharing_new(const struct expanded *ex);
// Where a message places the node being lowered: `` in `Name` ``.
struct slice sharing_component(const struct sharing *self);
void lower_lowerer_nodes(struct lower_lowerer *self, struct ast_node_list nodes, struct u32_option parent, struct u32_option arm, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag);
void lower_lowerer_nodes_ordered(struct lower_lowerer *self, struct ast_node_list nodes, struct u32_option parent, struct u32_option arm, size_t *next_order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag);
// Gives a node its order among its siblings. A binding or a style block takes none: its body
// lowers here, among the same siblings.
struct sharing_placed lower_lowerer_place(struct lower_lowerer *self, const struct ast_node *n, uint32_t instance, struct u32_option parent, struct u32_option arm, size_t *next_order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag);
bool lower_lowerer_prepare_when(struct lower_lowerer *self, uint32_t tag, const struct expr *cond, struct syntax_span span, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct keyframes_limit_option svg_limit, struct u32_u32_types_scope_slice_option_option_tuple *out, struct lower_error *error);
bool lower_lowerer_prepare_each(struct lower_lowerer *self, uint32_t tag, struct slice var, struct slice_option index, const struct expr *list, const struct expr *key, struct syntax_span span, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct u32_types_scope_slice_option_option_triple *out, struct lower_error *error);
bool lower_lowerer_prepare_match(struct lower_lowerer *self, uint32_t tag, const struct expr *subject, struct slice var, struct syntax_span span, struct u32_option parent, struct u32_option arm, uint32_t order, const struct types_scope *scope, uint16_t locals, struct u32_u32_types_scope_types_scope_tuple *out, struct lower_error *error);
struct plan_code lower_lowerer_when_key(struct lower_lowerer *self, struct keyframes_limit_option limit, const struct expr *cond);
bool lower_lowerer_shared_expression(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope, struct u32_types_ty_pair_option *out, struct lower_error *error);
struct ast_node_option svg_fold_hoist_svg(struct svg_fold *self, const struct ast_node *node, struct slice_fn_decl_ref_expr_ref_pair_map fns, struct u32_set owners);
struct ast_node_ref_keyframes_limit_option_pair_list svg_fold_children(struct svg_fold *self, struct ast_node_list nodes, struct slice_fn_decl_ref_expr_ref_pair_map fns, struct u32_set owners);
// ---- contract/lower/src/shorthands.rs ----------------------------------------------------------

// The shorthand's longhands, in component order.
struct generated_style_id_list shorthands_rows(struct slice name);
bool shorthands_component(const struct expr *value, struct slice name, size_t index, struct expr *out, struct lower_error *error);
// `scroll-timeline: <name> <axis>?` and `view-timeline: <name> [<axis> || <inset>]?` (one
// timeline; a list is refused), into their longhands; an omitted axis is `block` and an omitted
// inset `auto`. The name and inset are the kernel's to check.
bool shorthands_timeline(struct slice name, struct slice text, struct syntax_span span, struct slice_list *out, struct lower_error *error);
// `vertical-align`'s two rows (LLP 1011.002 D3): a keyword and no shift, or `baseline` raised by
// a length.
bool shorthands_vertical_align(struct slice text, struct syntax_span span, struct expr_x2 *out, struct lower_error *error);
struct slice_list shorthands_words(struct slice text);
bool shorthands_border(struct slice name, struct slice text, struct syntax_span span, struct expr_x3 *out, struct lower_error *error);
bool shorthands_columns(struct slice text, struct syntax_span span, struct expr_x2 *out, struct lower_error *error);
bool shorthands_columns_longhand(struct slice name, struct slice text, struct syntax_span span, struct expr *out, struct lower_error *error);
// `font`: a platform text style only (LLP 1115 D3), or a clear (`font_clear`): a `normal` style
// and the style's size, which the kernel reads from the platform's ramp at the root font size.
// Its weight and leading are the style's on each platform (LLP 1115.000 D12.2): the node is
// marked `fontShorthand`, so the kernel gives them as the shorthand resets them, beating an
// inherited value. The family stays what it was.
bool shorthands_font(struct slice text, struct syntax_span span, struct expr_x2 *out, struct lower_error *error);
// `text-box` (`normal`, or a trim and an edge in either order, each optional, Inline Layout 3 §4)
// or `text-box-edge` (`auto`, `text`, or an over edge then an under edge): the trim and the edge
// as their rows spell them, by CSS's grammar. A lone `cap` or `ex` is not an edge (CSS needs its
// under edge: `cap text`). A shorthand with no trim trims both ends; with no edge, its edge is
// `auto`.
bool shorthands_text_box(struct slice name, struct slice text, struct syntax_span span, struct slice_x2 *out, struct lower_error *error);
bool shorthands_decoration(struct slice text, struct syntax_span span, struct slice *out, struct lower_error *error);
bool lower_lowerer_bind_shorthand(struct lower_lowerer *self, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct font_use_list font, struct bindings_row_list *bindings, struct lower_error *error);
// Native interaction limits must also cover computed expressions, not only literals.
bool shorthands_portable_literal(const struct expr *value, struct slice name, struct lower_error *error);
bool shorthands_check_writing_mode(struct ast_attr_list attrs, bool block_text, const struct ast_attr **out, struct lower_error *error);
bool shorthands_check_vertical_spacing(struct ast_attr_list attrs, struct lower_error *error);
// Whether a text is cut after some lines and does not say how the last one ends.
bool shorthands_clamped(struct slice tag, struct ast_attr_list attrs);
// CSS `text-box-trim` on a block cuts its first and last formatted lines, which the native hosts
// measure on the `text` itself: the trim (and the `text-box` shorthand) is a `text`'s, and its
// edge, inherited, may sit anywhere.
struct slice_option shorthands_text_box_trim_refusal(struct slice name, struct slice tag, bool module);
// A trim Exact cannot draw yet, refused rather than drawn wrong (Inline Layout 3 §4.2): on an
// inline run, whose own box is cut to its edges rather than its paragraph's first and last lines;
// and on a paragraph that is itself a multi-column container, where CSS trims every column's
// first and last lines. A paragraph merely split across an ancestor's columns is trimmed at its
// outer ends, as `box-decoration-break: slice` has it, and stays admitted.
bool shorthands_check_text_box(struct slice tag, struct slice_option parent_tag, struct ast_attr_list attrs, bool vertical, struct lower_error *error);
// Each literal a value may take, through `?:` choices, with its span; none when a choice is not a
// literal. A choice that declares nothing (a conditional class's absent row) takes the row's
// initial value, which trims nothing, makes no columns and lays nothing out as flex or grid.
struct slice_syntax_span_pair_list_option shorthands_literals(const struct expr *e);
// CSS's two-value shorthands, each value its own row in this order, one value both rows': `gap`
// (row, column; CSS Box Alignment 3 §8.3), `overflow` (x, y; CSS Overflow 3 §3.1) and
// `overscroll-behavior` (x, y; CSS Overscroll Behavior 1 §2).
extern const struct generated_style_id_x2_x7 PAIRS;
// The longhands a shorthand's values go to, as an author writes them.
struct slice_list shorthands_longhands(struct slice name);
// Project an authored style into the same rows and expressions lowering binds. Compiler profiles
// use this to check shorthand values without a second CSS parser.
bool shorthands_style_values(struct slice name, const struct expr *value, struct generated_style_id_expr_pair_list *out, struct lower_error *error);
// A computed value that builds a list for a box shorthand (a concatenation, or a `fn` returning
// one): no host splits a list at run time, since an overriding longhand, an `env()` and the rows'
// own grammars would each split it differently (LLP 1001 §1). Refused, naming the longhands. A
// literal (or a literal arm) and a template (`` `${pad}px 0` ``) are split in `sides`; a computed
// single value (`padding=pad`) is every side's, and a computed list that reaches a row is refused
// there.
bool shorthands_computed_list(struct slice name, const struct expr *value, const struct expr *(*body)(void *context, struct slice), void *context, struct lower_error *error);
// A box shorthand (`padding: <length>{1,4}`, `border-color: <color>{1,4}`, …) as four longhand
// expressions (top, right, bottom, left), or a pair (`gap`, `overflow`, `overscroll-behavior`) as
// two: every literal the value can produce — a string, or an arm of a conditional — is split into
// its rows, as is a template (`template_words`), and another computed leaf is one value for all
// of them. `None` when no literal or template names more than one value, so the shorthand stays
// one binding for its rows.
bool shorthands_sides(struct slice name, const struct expr *value, struct expr_list_option *out, struct lower_error *error);
// ---- contract/lower/src/sites.rs ---------------------------------------------------------------

// Whether checking must prepare sites for lowering.
bool capture_sites_is_mapped(struct capture_sites self);
// The attribute the author wrote for it, where there is one: an own row's or its class's (LLP
// 1122 D6). A state part's row says its own place (`State::span`).
const struct sites_written *sites_origin_written(const struct sites_origin *self);
// A state write, a comparison or a source can carry the event inside another value.
bool sites_carries(struct slice event, const struct types_ty *ty, const struct types_shapes *shapes);
void sites_compare_events(struct sites *self, const struct types_ty *a, const struct types_ty *b, const struct types_shapes *shapes, struct syntax_span span);
void sites_read_event_field(struct sites *self, struct slice shape, struct slice field, struct syntax_span span, struct expr_ref_types_scope_ref_pair_option source);
void sites_connect_saved_focus(struct sites *self, const struct plan *plan);
void sites_record_filter(struct sites *self, const struct tag *tag, struct syntax_span span);
void sites_record_bindings(struct sites *self, uint32_t node, const struct plan *plan, struct ast_attr_list attrs, struct bindings_row_list bindings, struct sites_origin_list origins);
// Append the body's local instance tree once. A shared declaration has no single outer call.
uint32_t sites_shared_body(struct sites *self, const struct ast_component *body, struct instance_list_option instances);
void sites_region(struct sites *self, uint32_t tag, struct syntax_span span, struct u32_option active);
// Every plan region has its declaring instance and span, in plan order. A region lowered without
// its site shifts every later region's owner onto the wrong declaration, so the map is refused
// instead.
bool sites_check_regions(const struct sites *self, size_t regions, struct syntax_span at, struct lower_error *error);
// The declarations' sites from the expansion; nodes are pushed as the lowering emits them.
struct sites sites_declared(const struct ast_file *file, const struct expanded *ex, struct capture_sites capture);
// A node's site: its element, every style row it binds, by origin, and its looks' rows.
struct node_site sites_node_site(struct syntax_span span, uint32_t instance, struct u32_option parent, struct button_site_option button, struct bindings_row_list bindings, struct sites_origin_list origins, struct slice_generated_style_id_sites_origin_pair_list_pair_list looks);
// The style rows of `bindings`, each with its origin.
struct generated_style_id_sites_origin_pair_list sites_style_rows(struct bindings_row_list bindings, struct sites_origin_list origins);
// ---- contract/lower/src/sounds.rs --------------------------------------------------------------

bool lower_lowerer_declare_sounds(struct lower_lowerer *self, const struct ast_file *file, struct slice_option asset_root, struct lower_error *error);
// The file's bytes, after `font`'s path rules (`fonts.rs`): a portable relative path under the
// app's `assets/`, inside the app directory.
bool sounds_read(struct slice root, struct slice source, struct syntax_span span, struct slice_u8_list_pair *out, struct lower_error *error);
// Walk a RIFF/WAVE file's chunks to `data`, skipping any it does not need (`fact`, `LIST`,
// `bext`, …). The reason is a phrase after the path.
bool sounds_parse(struct u8_list bytes, struct wav *out, struct slice *error);
// ---- contract/lower/src/spelling.rs ------------------------------------------------------------

// Suggest one unambiguous single-edit spelling from the existing attribute lookup. No second
// vocabulary is maintained, and this never admits an alias.
struct slice_option spelling_similar_attr(struct slice name, bool style_only);
// The same for a tag, from the tag lookup.
struct slice_option spelling_similar_tag(struct slice name);
// One unambiguous single-edit spelling across every token in a fallback list.
struct slice_option spelling_similar_in(struct slice_list names, bool (*admitted)(void *context, struct slice), void *context);
// ---- contract/lower/src/state_looks.rs ---------------------------------------------------------

// Lowers each row as the node's own literal rows are. `class` is the label of the node's class
// and the places of its rows.
bool lower_lowerer_state_looks(struct lower_lowerer *self, struct slice tag, struct slice_ast_attr_list_pair_list looks, struct slice_syntax_span_set_pair_option class, const struct types_scope *scope, uint16_t locals, struct font_use_list font, struct state_looks *out, struct lower_error *error);
// ---- contract/lower/src/states.rs --------------------------------------------------------------

// Why the platform keeps `state` of such a node to itself; `None` where the state takes `row`.
struct slice_option states_refused_target(enum state_target target, struct slice state, struct slice row);
// The rows a written active part supplies, including before button admission.
struct attr_target_option states_active_target(struct slice row);
// The press's absolute opacity, lowering's row for `:active`'s `opacity` (never an author's:
// `lower-unknown-attr`).
#define PRESS_OPACITY_TO TEXT("-exact-press-opacity-to")
// The four sides' colour rows, top, right, bottom, left.
extern const struct slice_list STATES_SIDES;
// Whether a row `name` (as written) is one `state` takes, a side's colour as `border-color`.
bool states_admitted(struct slice name, struct slice state);
// The host applies these state rows without evaluating a binding.
bool states_literal_rows(struct slice state);
// Why `state` refuses `row` (its row as written, its span the part's): a row it takes none of,
// or, with `values`, a host-known state's computed value; what the fold refuses and the element
// lint says alike (the lint, before a component's params are put in, without `values`).
struct lower_error_option states_refusal(struct slice state, const struct ast_attr *row, bool values);
// Why a host cannot apply `row` on its own.
struct lower_error_option states_look_refusal(struct slice state, const struct ast_attr *row, bool values);
// The row a state part's `row` is checked as: `:active`'s press paint row for its colours and
// scale (not inherited, as the fold lowers them), its `opacity` as `opacity` (the press's
// absolute target, checked alike), any other state's row itself.
struct slice states_checked_as(struct slice state, struct slice row);
// `row`'s value split into its longhands: a `border-color` its four sides' (a computed list
// refused, as on the node), anything else itself.
bool states_longhands(const struct ast_attr *row, struct slice_expr_pair_list *out, struct lower_error *error);
// The base's value for longhand `l`: the last of `base` that writes it, a shorthand's part for it
// (`border-color`, `border`, `border-top` …), with that attribute's index; `None` where none
// does.
bool states_base_of(struct ast_attr_list base, struct slice l, struct expr_size_pair_option *out, struct lower_error *error);
// `value` with each arm that is no value (`none`, a conditional class's side without the row)
// taken by `under`: a state that does not write a row in some arm leaves the base's. Where
// `under` reads the name a `match`'s `some` arm binds, it is bound once beside the `match` under
// a name no source spells, so the arm's own binding hides it not.
struct expr states_over(struct expr value, const struct expr *under);
// The name a state's base is bound to where a `match` arm would hide it.
#define STATES_BASE TEXT("$state-base")
// Whether `e` names a metric the compiler writes anywhere in it (a grouped list's ground), which
// no author's row may.
bool states_metric_in(const struct expr *e);
// `value` as the cases it chooses between, each with the condition beside `condition` that picks
// it, in order; false where a `match` holds an arm with no value, which no chain can say.
bool states_cases(const struct expr *value, struct expr_option condition, struct syntax_span span, struct expr_option_expr_pair_list *out);
// `condition ? value : under`, a state's row over its base, written as a node's row may be: an
// arm of `value` that is no value is `under`'s, and where `under` is none too the choice is a
// chain whose last arm alone is none (`busy && on ? 0.5 : none`), the one place a row takes no
// value.
bool states_choose(struct expr condition, struct expr value, struct expr under, struct syntax_span span, struct expr *out, struct lower_error *error);
// The CSS name of a row a state takes, for a tag's fixed row.
struct slice_option states_row_name(enum generated_style_id id);
// Fold `expanded`'s state parts; `None` when it has none. `target` is which state parts the node
// admits; `implied` the rows the node takes when its author writes none (a link's text colour), a
// base a state's row falls back to; `class_len` how many of `expanded` are its sheet's and
// class's.
bool lower_lowerer_fold_states(struct lower_lowerer *self, struct ast_attr_list expanded, struct state_target_option target, struct slice_expr_pair_list implied, size_t class_len, const struct types_scope *scope, uint16_t locals, struct slice_selection_choice_map choices, struct states_folded_option *out, struct lower_error *error);
// ---- contract/lower/src/static_data.rs ---------------------------------------------------------

// Emit bytecode loading static `data` binding `name` onto `asm`. Returns its resolved `Ty`.
bool lower_lowerer_emit_static_data_ref(struct lower_lowerer *self, struct asm_ *asm_, struct slice name, struct syntax_span span, struct types_ty *out, struct lower_error *error);
// ---- contract/lower/src/stmts.rs ---------------------------------------------------------------

// The mutation that receives each operation of a local module called as a statement. No source
// can name it.
#define EFFECTS TEXT("@local/effects")
// The mutation that receives `name`, a local module's operation called as a statement.
struct u32_option stmts_local_effect(const struct plan *plan, struct slice name);
// Combine self-updates after analysis has proved their fields disjoint (LLP 1249 D3). Both the
// Plan and Lean consume this block.
struct stmt_list stmts_merge_updates(struct stmt_list body, const struct types_shapes *shapes, bool (*is_slot)(void *context, struct slice), void *context);
bool lower_lowerer_action_body(struct lower_lowerer *self, uint32_t action, struct stmt_list body, const struct types_scope *scope, struct lower_error *error);
// The slot a state's or a mutation's name writes.
uint32_t lower_lowerer_slot_named(struct lower_lowerer *self, struct slice name);
// Lower a block of statements in `scope`. Each `let` is evaluated once where it stands and read
// from the locals stack by the statements after it; the block drops its locals before control
// leaves it.
bool lower_lowerer_block(struct lower_lowerer *self, uint32_t action, struct asm_ *asm_, struct stmt_list stmts, const struct types_scope *scope, uint16_t *locals, struct size_option call_params, struct lower_error *error);
void lower_lowerer_record_host_call(struct lower_lowerer *self, uint32_t action, const struct asm_ *asm_, struct syntax_span span);
bool lower_lowerer_has_local_effect(struct lower_lowerer *self, struct stmt_list body);
// The slot that holds the person's choice to hide this split's pane.
bool lower_lowerer_pane_slot(struct lower_lowerer *self, struct slice call, const struct expr *split, struct syntax_span span, uint32_t *out, struct lower_error *error);
// The panes that an action shows or hides are among its writes.
bool lower_lowerer_pane_writes(struct lower_lowerer *self, struct stmt_list body, struct u32_list *writes, struct lower_error *error);
// Unit effects share a private receiver. Parallel mode preserves multiple sends in one turn, even
// to the same operation.
void lower_lowerer_local_write(struct lower_lowerer *self, const struct ast_action *action, uint32_t instance, struct u32_list *writes);
// The command that names the action which the result of `command` runs, with the held values.
bool lower_lowerer_command_then(struct lower_lowerer *self, struct slice command, uint32_t action, struct asm_ *asm_, struct slice_expr_list_syntax_span_triple arg4, const struct types_scope *scope, uint16_t *locals, struct lower_error *error);
bool lower_lowerer_stmt(struct lower_lowerer *self, uint32_t action, struct asm_ *asm_, const struct stmt *stmt, const struct types_scope *scope, uint16_t *locals, struct lower_error *error);
// The literal file paths in `files`.
struct syntax_span_list stmts_share_paths(const struct expr *files);
// Check literal picture ids only when the expanded view has a closed set of ids. Even then, only
// the host can tell which pictures are mounted.
bool stmts_share_pictures(struct ast_node_list view, struct expr_list files, struct lower_error *error);
struct slice_set stmts_canvas_targets(struct ast_node_list nodes);
// Whether `stmts` reads the id of this write, including inside nested branches and inlined action
// calls.
bool stmts_uses_write_id(struct stmt_list stmts, struct syntax_span site, const struct types_shapes *shapes);
// A send's or command's argument count as its operand, refused at `span`.
bool stmts_arguments(size_t count, struct syntax_span span, uint16_t *out, struct lower_error *error);
// ---- contract/lower/src/strings.rs -------------------------------------------------------------

// A runtime `t` takes the locale slot, key and placeholder name/value pairs.
bool lower_lowerer_text_call(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args, struct syntax_span span, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// Bind the arguments up to the one that chooses the text, in source order, and the absolute value
// of that one for a plural. The list has each local and whether it is a string.
bool lower_lowerer_selector(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args, const struct plurals_choice *choice, struct syntax_span span, const struct types_scope *scope, uint16_t *locals, struct plurals_selector_u16_bool_pair_list_pair *out, struct lower_error *error);
bool lower_lowerer_locale_slot(struct lower_lowerer *self, uint32_t *out, struct lower_error *error);
// Pass the page's language: the strings table on show, with the manifest's `lang` in the base
// table's place, as the web writes it on the document.
bool lower_lowerer_push_page_language(struct lower_lowerer *self, struct asm_ *asm_, struct lower_error *error);
// Pass a format slot when a table differs from en-US, or the empty string for default formatting
// (LLP 1054.000.003 D6).
bool lower_lowerer_push_format_locale(struct lower_lowerer *self, struct asm_ *asm_, struct lower_error *error);
// Keep data-only tables for locale selection, direction and exactTime.
bool lower_lowerer_bake_texts(struct lower_lowerer *self, struct lower_error *error);
// ---- contract/lower/src/style_hosts.rs ---------------------------------------------------------

// The host whose column judges a target: tvOS runs iOS's presenter. A target with no column (the
// web, which is the oracle; the terminal, which has its own; watchOS, whose presenter the column
// was not read for) is not judged.
struct slice_option style_hosts_column(struct slice target);
// Whether a value may set the row: anything but a literal `none`, `normal` or the row's default.
bool style_hosts_sets(enum generated_style_id row, const struct expr *value);
// The rows an attribute writes, a state part's (`:hover filter`) being the row it names.
struct generated_style_id_list style_hosts_rows(const struct ast_attr *a);
// Every undrawn row, once a row, scope and reason, naming each target.
void style_hosts_undrawn(struct lower_cx *cx, struct ast_node_list view, struct style_decl_list styles, struct lower_error_list *out);
// The value of the last row with this name, if the compiler can read it.
struct expr_ref_option style_hosts_word(struct ast_attr_ref_list rows, struct slice name);
// The first text that wraps in a bounded box and has a `text-fit` that shrinks. Browsers shrink
// only a line that does not wrap (CSS Text 5 §8.2), so the web cuts such a text off.
void style_hosts_wrapped_text_fit(struct lower_cx *cx, struct ast_node_list view, struct style_decl_list styles, struct lower_error_list *out);
// ---- contract/lower/src/style_names.rs ---------------------------------------------------------

bool style_names_before(struct u8_list a, struct u8_list b);
// The target of a style attribute, if `name` is one.
struct attr_target_option style_names_lookup(struct slice name);
// `(name, provenance, what it lowers to)`.
extern const struct slice_slice_attr_target_triple_list STYLE_NAMES;
// Why a literal `n` written as `name` is no value of the press family's numeric rows, if it is
// not.
struct slice_option style_names_press_refusal(struct generated_style_id_list rows, double n, struct slice name);
// Whether `rows` is where `RENAMED_TOKENS[i]` would be an old spelling: the property names and
// the spring in a transition list, the corner keyword in `corner-shape`, the decoration in
// `text-decoration-line`, and the colour names in any row but those that hold an author's own
// names (grid lines, font families, keyframes and timeline names: D5).
bool style_names_applies(size_t i, struct generated_style_id_list rows);
// The first old spelling in `value` where `rows` would read one, as a whole token (ignoring
// case), and what it became (LLP 1081 D2).
struct slice_slice_pair_option style_names_renamed_token(struct slice value, struct generated_style_id_list rows);
// ---- contract/lower/src/surface_signatures.rs --------------------------------------------------

struct surface_type surface_type_checked(const struct types_ty *ty, const struct types_shapes *shapes, enum surface_signatures_position position);
bool lower_lowerer_surface(struct lower_lowerer *self, const struct expr *value, const struct types_scope *scope, uint16_t locals, struct syntax_span span, struct u32_option instance, uint32_t *out, struct lower_error *error);
// ---- contract/lower/src/svg.rs -----------------------------------------------------------------

// The filter primitives and their children (LLP 1055.000 D14), each a `SvgFe` node whose `fe`
// prop is its tag.
extern const struct slice_list FE;
// The SVG element tags inside an `svg`.
bool svg_is_element(struct slice tag);
// Whether a node under `parent_tag` is inside an `svg`: `inside` says an `svg` encloses it, for a
// `text` parent is a box outside one.
bool svg_in_svg(bool inside, struct slice_option parent_tag);
// What an SVG container may hold (LLP 1055.000 D7): a gradient holds `stop`s only, and a `stop`
// only sits in a gradient.
bool svg_holds(struct slice parent, struct slice child);
// SVG length attributes CSS cannot set: props holding the authored text (LLP 1055.000 D4), so a
// number and `"50%"` are both accepted.
bool svg_is_length_prop(struct slice attr);
// Whether an attribute is an SVG element's own prop (`viewBox`, a gradient's units, a primitive's
// `in`, `mode`, `seed`, …), derived from this module's tables: meaningful only on SVG elements,
// so on a native module's tag it stays the module's prop (LLP 1024 D8, LLP 1055.000).
bool svg_only_prop(struct slice attr);
// The elements an SVG-specific attribute belongs to.
struct slice_list_option svg_owners(struct slice attr);
// What an SVG element takes besides its own geometry: paint, opacity, motion, identity.
bool svg_shared(struct slice attr);
// A named refusal for an SVG tag outside the subset (LLP 1055 D12).
struct slice_option svg_refused_tag(struct slice tag);
// Every `keyframes` declaration to a plan row of CSS text, validated by the evaluator that will
// sample it.
struct lower_error_list lower_lowerer_declare_keyframes(struct lower_lowerer *self, const struct ast_file *file);
// SVG attribute placement and animation names, after the content check.
bool lower_lowerer_check_svg(struct lower_lowerer *self, struct slice tag, struct slice_option parent_tag, struct ast_attr_list attrs, struct lower_error *error);
// `animation` and its longhands as one `animation` attribute (LLP 1055 D5), or `None` when no
// longhand is set. A longhand overrides the shorthand's part whatever the order (a Contract rule;
// CSS goes by declaration order). Literal lists follow CSS: the names set the count and other
// lists repeat to it. A computed part makes one animation.
bool lower_lowerer_compose_animation(struct lower_lowerer *self, struct ast_attr_list attrs, struct ast_attr_list_option *out, struct lower_error *error);
// `value` with each `none` among its choice's arms, at any depth, read as `initial`: a class
// choice unsets on one side the rows the other sets.
struct expr svg_unset_as(const struct expr *value, struct slice initial);
// `Lowerer::check_svg`'s content model and attribute placement, for a node `in_svg` or not under
// `parent_tag`, each attribute's motion checks by `animation` (the keyframes' own): the design
// server's write check calls it too (`theme::scan`), so it keeps no row of an element lowering
// refuses here.
bool svg_check_svg_with(struct slice tag, bool in_svg, struct slice_option parent_tag, struct ast_attr_list attrs, struct syntax_span span, bool (*animation)(void *context, const struct ast_attr *, struct lower_error *error), void *context, struct lower_error *error);
// Refuse an invalid SVG structure before checking its attributes.
bool svg_check_svg_content(struct slice tag, bool in_svg, struct slice_option parent_tag, struct syntax_span span, struct lower_error *error);
bool svg_check_svg_attrs_with(struct slice tag, bool in_svg, struct ast_attr_list attrs, bool (*animation)(void *context, const struct ast_attr *, struct lower_error *error), void *context, struct lower_error *error);
// Whether a node's animations follow a named timeline: any `animation-timeline` but a literal
// `auto` or a clock timeline, which keeps them on the clock (LLP 1055.002).
bool svg_timeline_bound(struct ast_attr_list attrs);
// An `-exact-exit-animation` must end (LLP 1063 D2): its node is removed when it does, so an
// `infinite` or `paused` literal is refused here.
bool svg_exit_ends(const struct expr *value, struct lower_error *error);
// One longhand's text from an animation (for a composed template).
struct slice svg_default_part(const struct animation *a, size_t index);
// The motion grammar's own sentence for a literal `animation` it refuses.
struct slice_option svg_animation_reason(const struct style_value_error *e, const struct expr *value);
// SVG children after conditions on literal instance arguments are decided.
struct ast_node_ref_keyframes_limit_option_pair_list svg_constant_children(struct ast_node_list nodes, bool (*decide)(void *context, const struct expr *, struct bool_option *out, enum keyframes_limit *error), void *context, struct u32_set arm_owners);
bool svg_plain_svg(struct ast_node_list nodes, struct u32_set arm_owners);
// ---- contract/lower/src/svg/hoist.rs -----------------------------------------------------------

// Distribute an `<svg>` element over a direct non-constant `Node::When` child (`LLP 1254.001` D2)
// when all arms contain only plain SVG geometry and no arm-owned component state, up to
// `MAX_HOISTED_SVG_ARMS` arms.
struct ast_node_option hoist_conditional_svg(const struct ast_node *node, bool (*decide)(void *context, const struct expr *, struct bool_option *out, enum keyframes_limit *error), void *context, struct u32_set arm_owners);
struct ast_node_option hoist_distribute(struct ast_node_ref_keyframes_limit_option_pair_list folded, bool (*decide)(void *context, const struct expr *, struct bool_option *out, enum keyframes_limit *error), void *decide_context, struct u32_set arm_owners, struct ast_node (*wrap_svg)(void *context, struct ast_node_list), void *wrap_svg_context, size_t *remaining_splits);
// ---- contract/lower/src/svg/lengths.rs ---------------------------------------------------------

// Each string literal `value` can be: through a ternary's or a `match`'s arms, a type ascription,
// and a `let`'s body, where a read of the bound name is its value. Like the length checks, the
// visits are bounded, as shared derives can expand exponentially; past the bound the rest is the
// runtime's.
bool lengths_each_literal(const struct expr *value, bool (*check)(void *context, struct slice, struct syntax_span, struct lower_error *error), void *context, struct lower_error *error);
bool lengths_check_length(struct slice name, const struct expr *value, struct lower_error *error);
// SVG length props take text (LLP 1055.000 D4): a number literal becomes its text and any other
// expression is interpolated, so `x1=10`, `x1="50%"` and `x1=gridX` all lower. `None` when
// nothing changes.
struct ast_attr_list_option lengths_coerce_lengths(struct slice tag, bool in_svg, struct ast_attr_list attrs);
// Spellings that select the same prop on this element. A light's `x` and a filter primitive's `x`
// outside a light select different rows.
struct slice_slice_pair_list lengths_authored_names(struct slice tag, bool in_svg);
bool lengths_check_authored_names(struct slice tag, bool in_svg, struct ast_attr_list attrs, struct lower_error *error);
// ---- contract/lower/src/swipe_rows.rs ----------------------------------------------------------

struct slice_list_bool_pair_option swipe_rows_group(const struct expr *value);
bool swipe_rows_edge(const struct ast_attr *a);
// Whether `actions` put a group on this scroll. Its row closes on each press.
bool swipe_rows_closes_on_press(struct ast_attr_list attrs);
// Whether the build made this scroll the swipe of a row, whose actions open and close.
bool swipe_rows_opens(struct ast_attr_list attrs);
// Put the first action at the outside of each group. Both hosts can then use the same child
// indices even when the layout direction changes.
bool swipe_rows_actions(struct slice tag, struct ast_attr_list *attrs, struct ast_node_list children, struct ast_node_list_option *out, struct lower_error *error);
// A card's `swipeTrailing`: a group of one that a full swipe presses. Its own policy word tells
// Android, which reveals Delete and has no groups, that it is no `SwipeActions`.
#define SWIPE_ROWS_CARD TEXT("delete exact-swipe-delete")
// The names the expansion gives the content and the action, where the row has no `id` of its own.
// Every row repeats them: a swipe row's names resolve inside it, on every host.
#define CONTENT TEXT("exact-swipe-row")
#define ACTION TEXT("exact-swipe-delete")
// The sheet rows of a grouped row that are its box in the card, which the scroll takes: its
// separator.
extern const struct slice_list SWIPE_ROWS_BOX;
struct ast_attr_option swipe_rows_last(struct ast_attr_list attrs, struct slice name);
struct expr swipe_rows_untyped(const struct expr *expr, bool keep_enums);
struct ast_attr swipe_rows_implied(struct slice name, struct expr value, struct syntax_span span);
struct ast_attr swipe_rows_s(struct slice name, struct slice value, struct syntax_span span);
struct ast_attr swipe_rows_n(struct slice name, double value, struct syntax_span span);
// `node`'s parts when it says `delete=`. `sheet` makes a structural row of the content's a sheet
// row, under the author's (`grouped::split`), or leaves it as it is.
struct parts_option swipe_rows_parts(const struct ast_node *node, struct ast_attr (*sheet)(void *context, struct ast_attr), void *context);
// The scroll holding `content` and `action`, with `rows` under its own.
struct ast_node swipe_rows_scroll(struct parts parts, struct ast_attr_list rows, struct slice trailing, struct syntax_span span, uint32_t instance);
// A grouped list's row: `row` styles it, and a row that says `delete=` is styled so and put in
// its swipe. A swipe written by hand (a `scroll` naming its row as `swipeContent`) is styled the
// same way: its row is the grouped row and the scroll takes the row's box in the card. `row`
// styles a row.
struct ast_node swipe_rows_grouped(const struct ast_node *node, struct ast_node (*row)(void *context, const struct ast_node *), void *context);
bool swipe_rows_content_matcher(const struct expr *name, struct ast_attr_list arg1);
// A hand-written swipe in a grouped list: the `scroll` whose `swipeContent` names one of its
// children. That child is styled as the row and the scroll takes the row's box in the card, the
// sheet's rows under the author's; `None` for any other node.
struct ast_node_option swipe_rows_written(const struct ast_node *node, struct ast_node (*row)(void *context, const struct ast_node *), void *context);
// Whether the border `value` draws nothing in each case it can take: a zero width, the style
// `"none"`, or unset.
bool swipe_rows_borderless(const struct expr *value);
// `content` styled as the grouped row it stands for, and the sheet rows its swipe's scroll takes:
// the row's box in the card, and the swipe's leading margin. The row's own leading inset gives
// way to the swipe's: on the scroll where the Mac's rows stand in, in the content elsewhere.
struct ast_node_ast_attr_list_pair swipe_rows_swiped(const struct ast_node *content, struct ast_node (*row)(void *context, const struct ast_node *), void *context, struct syntax_span span);
// The rows of a list whose rows are cells, or the children of a box of cards (`cells.rs`), each
// that says `delete=` put in its swipe by `swipe`.
struct ast_node_list swipe_rows_in_swipes(struct ast_node_list children, struct ast_node (*swipe)(void *context, const struct ast_node *), void *context);
// The `delete=` that a swipe runs. On a `list` with `bind` it runs for the selected rows.
const struct ast_attr *swipe_rows_row_delete(struct slice tag, struct ast_attr_list attrs);
// Whether a child of a box, through the regions that choose or repeat it, says `delete=`.
bool swipe_rows_says(const struct ast_node *child);
struct ast_node swipe_rows_cell(const struct ast_node *node);
// A card that says `delete=`, in its swipe: the scroll takes the card's place in its container, a
// copy of its corners, so that Delete stands inside them, and its shadow, which the scroll would
// clip. `class` gives the rows of the card's class over its tag's own styles. @ref LLP 1263.004
// D13
struct ast_node swipe_rows_card(const struct ast_node *node, struct ast_attr_list_option (*class)(void *context, struct ast_attr_list, struct generated_style_id_expr_pair_list), void *context);
// The layers of a card's `box-shadow` that fall inside it, or those that fall outside. A value
// that is no text falls outside.
struct expr swipe_rows_shadows(const struct expr *value, bool inset);
// The `position` of a card's scroll. A box that scrolls is never `static`.
struct expr swipe_rows_contains(const struct expr *value);
// The `display` of a card's scroll: it leaves the page with the card.
struct expr swipe_rows_shown(const struct expr *value);
// `value` with `f` over each value that its conditions choose from.
struct expr swipe_rows_each_value(const struct expr *value, struct expr (*f)(void *context, const struct expr *), void *context);
// Whether a style says how a box stands in its container.
bool swipe_rows_placed(enum generated_style_id style);
bool swipe_rows_rounds(enum generated_style_id style);
bool swipe_rows_at_row(enum swipe_rows_at self, struct slice tag);
struct ast_node swipe_rows_at_expand(enum swipe_rows_at self, const struct ast_node *node, struct style_decl_list styles);
enum swipe_rows_at swipe_rows_at_inside(enum swipe_rows_at self, struct slice tag, struct ast_attr_list attrs, struct ast_node_list children);
// Who draws a row's `delete=` as a swipe, for a compilation for `target` or for no one host. The
// other hosts refuse it.
struct slice_option swipe_rows_swipes(struct slice_option target);
// `lower-delete-row`: a `delete=` on an element that is no row and no card, which lowering drops.
// Read as the expansion reads rows: a grouped list's section rows, a cell list's children, a
// box's cards, through `if`, `for` and `match`, each list's and box's attributes after its
// class's rows, as lowering reads them (`class::rows`, over `styles`). @ref LLP 1116.021 D5 —
// `lower-row-delete-button`: a `button destructive=true` inside the row a `for` repeats, which
// says no `delete=`, on a host that draws the swipe. Advice, keyed on structure alone:
// `destructive` can mean revoke, cancel or reset, so it asks rather than tells. A detail screen's
// section is no repeated row, and an action in a row's dialog, popover, menu or swipe is that
// surface's. A button that also invokes an element, such as a confirmation, is quiet: `delete=`
// takes its press alone. `lower-list-section`: a `list` that would be a list of cells but for its
// `section`s (no `appearance` and not `virtualized`) is neither form, grouped or cells, and draws
// its rows as written: no separators, and a hand-written swipe that is no row stacks its actions
// under the content. A windowed list's section rows, sticky headers and all, are the author's
// (LLP 1083 D5).
struct lower_error_list swipe_rows_unplaced(struct ast_node_list view, struct style_decl_list styles, struct slice_option target);
// The attributes that decide what an element's children are (`At::inside`).
struct ast_attr_list swipe_rows_placing(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, struct style_decl_list styles);
// An element's attributes as lowering reads them: its grouped sheet, class rows, then its own. A
// class the build refuses adds none.
struct ast_attr_list swipe_rows_drawn(struct ast_attr_list attrs, struct style_decl_list styles);
// An element's attributes without a `delete=` that is no row's, card's or list's, which
// `lower-delete-row` names; `None` when it has none.
struct ast_attr_list_option swipe_rows_stray(struct slice tag, struct ast_attr_list attrs);
// ---- contract/lower/src/symbols.rs -------------------------------------------------------------

// The role whose Apple name an SF Symbol is, exactly (LLP 1121 D10: `symbol:sf/chevron.backward`
// draws `back` where no SF Symbol is).
struct slice_option symbols_role_by_apple_name(struct slice sf);
// The role a literal source names by another spelling (`symbol:gear` is `settings`), or by its
// Apple name as an SF Symbol (`symbol:sf/gearshape`).
struct slice_slice_pair_option symbols_role_of(struct slice source);
// A literal source written as the plan holds it: a role by another spelling as the role, an icon
// token (by name, or `sf/<name>` by its `sf`) as its source form (LLP 1121 D10). An icon whose
// `sf` a source's SF Symbol is comes before the role whose Apple name it is, as a host resolves a
// computed one.
struct slice_option symbols_literal(struct lower_cx *cx, struct slice source);
// `e` with each literal source (at the top and in every arm of a choice) written as the plan
// holds it, or `None` when none changes. A source computed otherwise may name any icon, so the
// plan keeps every one.
struct expr_option symbols_roles(struct lower_cx *cx, const struct expr *e);
// A template's text when every part of it is a literal.
struct slice_option symbols_constant(struct template_part_list parts);
// `lower-symbol-alias`: a literal source that names a role by another spelling builds as the
// role, and says which. The role is what the recipe, `contract vocab` and the refusal's list
// name, so the next edit finds it by search. `lower-symbol-platform`: an SF Symbol no shipped
// host but Apple's draws, pushed onto `platform`. The first use of a build says the whole advice
// and each later one is a line pointing at it; the caller keeps the group whole and out of
// `crate::MAX_WARNINGS`, so repeated symbol advice cannot exhaust the cap and hide later
// warnings. A literal in `seen` says nothing more. An SVG file draws as a picture on every host
// (LLP 1011.001), so none is named here.
struct lower_error_list symbols_aliases(struct lower_cx *cx, const struct expr *e, struct lower_error_list *platform, struct syntax_span_slice_pair_set *seen);
// Every literal source of `e`, at the top and in each arm of a choice.
struct slice_list symbols_literals(const struct expr *e);
// A source that is not a role (or `sf/` and a name) is refused, naming the role one spelling edit
// away and where the roles are listed (LLP 1116.021 D3), so a refusal does not repeat the full
// list. `e` is already written with roles (see `roles`).
bool symbols_check(struct lower_cx *cx, const struct expr *e, struct syntax_span span, struct lower_error *error);
// What to write in place of `name` (after `symbol:`) when it is no role, SF Symbol or icon.
struct slice_option symbols_unknown(struct lower_cx *cx, struct slice name);
// ---- contract/lower/src/symbols/data.rs --------------------------------------------------------

// The warnings of a literal source, and `lower-symbol-unknown`, for each complete `symbol:`
// literal in the components the app uses and in the `fn`s they call.
void data_in_data(struct lower_cx *cx, const struct ast_file *file, struct lower_error_list *platform, struct syntax_span_slice_pair_set *seen, struct lower_error_list *out);
// The names `e` calls.
struct slice_list data_calls(const struct expr *e);
// The expressions of `component` whose values can reach an image.
void data_exprs(const struct ast_component *component, void (*visit)(void *context, const struct expr *), void *context);
// `e` without the words it shows, such as `text "symbol:mic"`, which name no symbol.
void data_unshown(const struct expr *e, void (*visit)(void *context, const struct expr *), void *context);
// Every string of literal text in `e`, except one that is compared with or joined to other text,
// which may not be a source.
void data_literals(const struct expr *e, void (*visit)(void *context, struct slice, struct syntax_span), void *context);
// Whether `name` reads as a whole name. Text such as `heart-` is the start of one that an
// expression completes.
bool data_complete(struct slice name);
// ---- contract/lower/src/symbols/ink.rs ---------------------------------------------------------

// @ref LLP 1116.019 D6 — a `color` the author wrote on a symbol `image` (or its class) is the
// symbol's colour, as an inline SVG icon drawn in `currentcolor` follows `color` on the web: the
// row this returns, `-exact-tint-color: currentcolor`, said as the `color` was. A symbol is drawn
// in its `color` on every host (LLP 1081 stage 2), so an authored `-exact-tint-color` on one that
// is no native button's `face` (which keeps its tint, LLP 1115 D4) is answered the same, after
// it, each state's row too: Apple already ignores it, and the web now does. A source that may be
// either at run time is answered by what it is then (`startsWith(source, "symbol:")`). None for a
// raster (a tint paints it as a silhouette), or a symbol that writes neither. `rows` are the
// author's, its classes' included, without the sheet's.
struct ast_attr_list ink_symbol_ink(struct slice tag, struct expr_list positional, struct ast_attr_list rows, bool face, bool guard);
// ---- contract/lower/src/symbols/tint.rs --------------------------------------------------------

// Every tinted symbol under `nodes`, once per source place (a component used twice is inlined
// twice): `file` holds the classes and params, `lowered` what lowering made of each element
// (whether a button is the platform's own).
void tint_tints(struct ast_node_list nodes, const struct ast_file *file, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered, struct lower_error_list *out);
struct u32_u32_u32_triple tint_place(struct syntax_span span);
void tint_walk(struct ast_node_list nodes, bool face, struct tint_pass *pass);
// Whether a button may be the platform's own, whose face keeps its tint: as lowering made it
// (`TextStyle::native`) when it made it so anywhere, or drew it everywhere it is known. Where
// that is not known (no node reached, or a shared slot's style merged away by its other rows),
// whether its `appearance` is anything but a literal `"none"`.
bool tint_native(const struct ast_node *node, struct ast_attr_list attrs, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered, struct syntax_span_bool_option_map *memo);
// The authored `-exact-tint-color` an element is drawn with: its own row, else its literal
// `class`'s (the last of each wins); none through a computed class.
const struct ast_attr *tint(struct ast_attr_list attrs, struct style_decl_list styles);
// Whether a row names the tint: `-exact-tint-color`, or a state's (`:disabled
// -exact-tint-color`).
bool tint_tinted(struct slice name);
// Whether an element has an authored `color` in `state` (`""`, or a state row's prefix such as
// `":disabled "`), its own or its literal class's.
bool tint_coloured(struct ast_attr_list attrs, struct style_decl_list styles, struct slice state);
// The warning for an `image` whose source is `source` and whose attributes are `attrs`, if it is
// a symbol drawn with an authored `-exact-tint-color`.
struct lower_error_option tint_symbol_tint(const struct expr *source, struct ast_attr_list attrs, struct style_decl_list styles);
// Whether a source is a symbol: a literal `symbol:…`, a template that starts so, or a choice
// between two such.
bool tint_symbol(const struct expr *e);
// The tint's value as the repair writes it: a literal quoted, anything else as `…`, which the
// author knows.
struct slice tint_shown(const struct ast_attr *tint);
// ---- contract/lower/src/system_spacing.rs ------------------------------------------------------

// Every literal that `value` can be is one of `words`.
bool system_spacing_only(const struct expr *value, struct slice_list words);
// The system's padding is the same on every Apple host and at every text size, so the plan holds
// the number. Its gap depends on the boxes, so layout reads the word.
bool system_spacing_lower(struct slice tag, struct ast_attr_list attrs, struct syntax_span_option *site, struct ast_attr_list_option *out, struct lower_error *error);
// Write each result that `value` can have as the plan holds it: a padding as the number, and a
// gap as the bare word. The answer is whether one of them asks for the system's distance.
bool system_spacing_settle(struct expr *value, bool padding, bool *out, struct lower_error *error);
// ---- contract/lower/src/tables.rs --------------------------------------------------------------

// The tag for one of the elements: a `View` with its `semanticTag`. A `th` is bold and centred
// and a `caption` centred, as HTML's UA sheet sets them; the rest of what the browser's sheet
// gives these elements is layout, which the kernel supplies on native hosts.
struct tag tables_tag(struct slice name);
// The element a table's part stands in, and what HTML's content model says may stand there.
struct slice_list_slice_pair_option tables_belongs(struct slice tag);
// What an element of these holds: the tags, and how to say them.
struct slice_list_slice_pair_option tables_holds(struct slice parent);
// The tags HTML writes as a `div`, which can wrap a group in a `dl`.
bool tables_is_div(struct slice tag);
// HTML's content model for a table's and a description list's elements, and their cells'
// attributes, for `tag` under `parent` (the nearest enclosing element; a `for` or `if` between
// them does not count).
bool lower_tables_check(struct slice tag, struct slice_option parent, bool in_dl_group, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct lower_error *error);
// `colspan` on a cell, a whole number from 1 to HTML's limit, and `rowspan` one from 0, which is
// the rest of the cell's row group (HTML §4.9.11); `scope` on a `th`, `col` or `row`.
bool tables_attribute(struct slice tag, const struct ast_attr *a, struct lower_error *error);
// A table's children with each run of rows it holds directly in a `tbody` of its own, as HTML's
// parser puts them (HTML §13.2.6.4.9, "in table"): the DOM a page rendered ahead is parsed into
// is then the one the runtime builds, and every host has the row group HTML's table model has. A
// run takes in a `for`, `if` or `match` that makes only rows; one that makes rows and other parts
// keeps its place, and its arms' own runs are wrapped inside it, so a row is never the table's
// child in any branch. `None` where there is no row. The `tbody` has the table's place in the
// source.
struct ast_node_list_option tables_implied_bodies(struct slice tag, struct ast_node_list children, struct syntax_span span, uint32_t instance);
struct ast_node_list tables_bodies(struct ast_node_list children, struct syntax_span span, uint32_t instance);
// Whether `n` is a `tr`, or a `for`, `if` or `match` that makes nothing else.
bool tables_rows(const struct ast_node *n);
// A `dl` holds its groups bare or each in a `div`, not both (HTML §4.4.9).
bool tables_divided(struct ast_node_list children, struct lower_error *error);
// HTML's groups in a `dl` (HTML §4.4.9): one or more `dt`, then one or more `dd`. Any run of them
// that starts with a `dt` and ends with a `dd` is such groups, so what is written must start the
// list with a `dt` and end it with a `dd`; between, a `for` or an `if` makes groups of the
// data's, which the written ones before and after it join.
bool tables_grouped(struct ast_node_list children, struct lower_error *error);
// ---- contract/lower/src/tagged_enums.rs --------------------------------------------------------

// Insert canonical number-to-string printing only where a number-carried `Id<T, number>` meets a
// string-carried `Id<T, string>` site.
void tagged_enums_coerce_id(struct asm_ *asm_, const struct types_ty *have, const struct types_ty *want);
// Emit `formatId(id)` -> `string` (canonical `ToString` for number carrier, zero instructions for
// string carrier).
bool tagged_enums_compile_format_id(struct lower_lowerer *l, struct asm_ *asm_, struct expr_list args, struct syntax_span span, const struct types_scope *scope, uint16_t *locals, struct types_ty *out, struct lower_error *error);
// Register or fetch the plan `TypesId` for a declared payload `enum`.
bool tagged_enums_enum_ty_id(struct lower_lowerer *l, struct slice name, uint32_t *out, struct lower_error *error);
// Push the deterministic typed zero value for an inactive variant payload field.
bool tagged_enums_emit_zero(struct lower_lowerer *l, struct asm_ *asm_, const struct types_ty *ty, struct lower_error *error);
// Lower `Enum.Variant` or `Enum.Variant(args…)` into a tagged `Record`.
bool tagged_enums_compile_variant(struct lower_lowerer *l, struct asm_ *asm_, struct slice enum_name, struct slice variant, struct expr_list args, struct syntax_span span, struct local_scope arg6, struct types_ty *out, struct lower_error *error);
// Lower exhaustive `match subject { case ... => body, … }` over tagged `enum`, string-vocab
// `enum`, or `Outcome` (`LLP 1196` D2b, `LLP 1223.001` D6).
bool tagged_enums_compile_match(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e, const struct expr *subject, const struct outcome_subject *outcome, struct enum_match_arm_list arms, struct syntax_span span, struct local_scope arg7, struct types_ty *out, struct lower_error *error);
// ---- contract/lower/src/tags.rs ----------------------------------------------------------------

// Look up a tag.
struct tag_option tags_tag(struct slice name);
bool tags_paragraph(struct slice tag);
// Whether an attribute sets style rows.
bool tags_style(struct slice name);
// Look up an attribute.
struct attr_target_option tags_attr(struct slice name);
// The name an old nickname or DOM camelCase spelling became (LLP 1017 §8.1), so the refusal of
// `size=13` says `font-size`. Nothing here is accepted; it is only named.
struct slice_option tags_renamed(struct slice old);
bool tags_validate_list(struct slice tag, struct ast_attr_list expanded, struct syntax_span span, struct lower_error *error);
// The attributes `head` takes, and only `head` (LLP 1048.003 D1).
extern const struct slice_list TAGS_HEAD_FIELDS;
// What Contract calls an HTML element it spells differently.
struct slice_option tags_html_tag(struct slice name);
// Exclusions wrap their parent's text and must be positioned by that parent.
bool tags_check_exclusion(const struct tag *tag, struct ast_attr_list attrs, bool parent_positioned, struct lower_error *error);
// How an element is a flex or grid container, if it is: its tag, or a literal `display` (LLP 1093
// §1).
struct slice_option tags_flex_container(struct slice tag, struct ast_attr_list attrs);
// @ref LLP 1093 §1 — a flex or grid container is never a multi-column one: CSS ignores the rows
// there, so they are refused rather than dropped.
bool tags_multicol_on_flex(struct slice tag, const struct ast_attr *a, struct lower_error *error);
bool tags_multicol(struct slice name);
// @ref LLP 1115 §3, LLP 1115.000 D3.5 — a link's unsaid colour is the platform's link role (the
// tint on iOS, `linkColor` on macOS, the accent on the web), as the UA's `a:link` is: a run with
// an `href` in its paragraph, and a block `link` of text (a `tel:` or `mailto:` value, a "Learn
// more"), which a hand-built screen draws in the tint. A `link` holding a row or a column, or
// given a `role`, is its author's row or button and keeps inheriting. Pushed before the author's
// rows, so a `color` on the link, the run or a class wins. A terminal entry's block link is left
// as it is: what a terminal shows for a link is the terminal's to decide.
//
// An `href` that turns out empty is no link (`Props::link` is how a host reads the value), so the
// row follows the value: a computed `href` chooses between the role and `inherit` as it changes,
// and a written `href=""` gets no row. A package that writes `href=r.href` on every run of a
// paragraph, empty for plain prose, then colours only its links.
void lower_lowerer_link_color(struct lower_lowerer *self, struct slice tag, struct slice_option parent_tag, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span at, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings);
// The colour a link's text takes when its author writes none: `LinkText`, or `inherit` where its
// computed target is empty; `None` for a node that is no link's text (a state part's base, LLP
// 1121 D8, reads it too).
struct expr_option lower_lowerer_link_colour(struct lower_lowerer *self, struct slice tag, struct slice_option parent_tag, struct ast_attr_list attrs, struct ast_node_list children);
// The layout of a `column`.
extern const struct generated_style_id_slice_pair_list TAGS_COLUMN;
// ---- contract/lower/src/tags/host_transforms.rs ------------------------------------------------

// Host transforms can address a box by its place in the expanded view, not just its attributes
// (LLP 1074 D1). Regions have no box. Geometry decides which siblings move at runtime, so every
// possible recipient contains at rest.
struct syntax_span_u32_pair_set host_transforms_host_transform_recipients(struct lower_lowerer *lower, struct ast_node_list nodes);
// ---- contract/lower/src/tags/valued.rs ---------------------------------------------------------

// The type a prop attribute takes, by the kernel prop's name.
enum prop_ty valued_prop_ty(enum generated_prop_id prop);
struct generated_prop_id_option valued_insets(struct slice name);
bool valued_requires_authored_value(struct slice name);
// Look up an attribute as written, routing names whose admission depends on the value.
struct attr_target_option valued_attr_valued(struct slice name, const struct expr *value);
// The style rows an attribute writes: its own, a shorthand's longhands, none for a prop or a
// handler.
struct generated_style_id_list valued_rows(const struct ast_attr *a);
// ---- contract/lower/src/termination.rs ---------------------------------------------------------

// The runner's per-evaluation list-step limit, held to its VM in the compiler tests.
enum : uint64_t { LIST_STEP_LIMIT = 65536 };
// Whether the list-step estimate holds for every admitted value.
bool site_bound_holds_for_all_admitted_values(const struct site_bound *self);
// Analyze the admitted plan and count its distinct metered instructions.
struct termination_check termination_check_new(const struct plan *plan);
// Verification's omission seed skips analysis of every render binding.
struct termination_check termination_check_with_render_bindings(const struct plan *plan, bool render_bindings);
// Emit the existing diagnostics at their mapped source sites.
void termination_check_warnings(struct termination_check self, const struct sites *mapped, void (*emit)(void *context, struct termination_site, struct warnings_finding), void *context);
struct termination_pass termination_pass_new(const struct plan *plan);
struct site_bound_list_visits_pair termination_pass_run(struct termination_pass self);
struct site_bound_list_visits_size_coverage_option_tuple termination_pass_analyze(struct termination_pass self);
void termination_pass_visit_body(struct termination_pass *self, enum coverage_kind kind, uint32_t id);
void termination_pass_visit_expression(struct termination_pass *self, enum coverage_kind kind, uint64_t id);
void termination_pass_prepare_owned_slots(struct termination_pass *self, uint32_t region, struct code_frame_list frames);
struct render_scope termination_pass_owner(struct termination_pass *self, struct u32_option arm);
// The scope in which a use of a compiled component is written.
struct render_scope termination_pass_use_scope(struct termination_pass *self, const struct component_uses_row *u);
// The values bound to an action passed to a component, as in `fill=tell("cover")`.
void termination_pass_passed_actions(struct termination_pass *self);
void termination_pass_render(struct termination_pass *self);
void termination_pass_clocks(struct termination_pass *self);
size_t termination_pass_argument_steps(struct termination_pass *self, struct u32_list args, struct lower_code_scope scope);
void termination_pass_requests(struct termination_pass *self);
size_t termination_pass_bindings(struct termination_pass *self, struct bindings_range range, struct code_frame_list frames);
size_t termination_pass_callback_steps(struct termination_pass *self, size_t length, size_t per_item);
void termination_pass_record_write(struct termination_pass *self, uint32_t slot, struct lower_values_value value);
struct lower_values_value termination_pass_slot(const struct termination_pass *self, uint32_t slot);
struct lower_values_value termination_pass_resource(struct termination_pass *self, uint32_t resource);
struct lower_values_value termination_pass_parameter(struct termination_pass *self, struct u32_option action, uint16_t index);
struct lower_values_value termination_pass_unknown(struct termination_pass *self, struct values_form form, struct termination_input input);
struct lower_values_value termination_pass_opaque(struct termination_pass *self, struct termination_input input);
struct lower_values_value termination_pass_other(const struct termination_pass *self);
struct lower_values_value termination_pass_number(struct termination_pass *self, double value);
struct lower_values_value termination_pass_text(struct termination_pass *self, struct str_id id);
size_t termination_pass_save(struct termination_pass *self, struct lower_values_value value);
struct lower_values_value termination_pass_list(struct termination_pass *self, size_t size, struct lower_values_value value, struct termination_input input);
struct lower_values_value termination_pass_option(struct termination_pass *self, struct lower_values_value value);
struct lower_values_value termination_pass_record(struct termination_pass *self, struct lower_values_value_list fields);
struct lower_values_value termination_pass_project(struct termination_pass *self, struct lower_values_value value, struct values_form form);
void termination_pass_note_length(struct termination_pass *self, struct lower_values_value value);
struct lower_values_value termination_pass_field(struct termination_pass *self, struct lower_values_value value, size_t index);
// A list of the viewport: at most two kinds of pointer, and the four segments a host samples. Of
// the rows of a list, those on the screen: each takes a line of its pixels.
struct lower_values_value_option termination_pass_sampled(struct termination_pass *self, struct termination_input of, const struct fields_row *field);
// The router's `tabs`, each named by a route, or the visits in one of them.
struct lower_values_value_option termination_pass_routed(struct termination_pass *self, uint32_t of, const struct fields_row *field);
// The visits of a stack.
struct lower_values_value termination_pass_visits(struct termination_pass *self);
struct lower_values_value termination_pass_element(struct termination_pass *self, struct lower_values_value value);
struct lower_values_value termination_pass_join(struct termination_pass *self, struct lower_values_value a, struct lower_values_value b);
// `value` in the form of `beside`, which is written out, as in `rows.find(…) ?? Row(…)`. A value
// of a declared type then keeps the maximum of each list in it.
struct lower_values_value termination_pass_opened(struct termination_pass *self, struct lower_values_value value, struct values_form beside, size_t remaining);
struct type_kind_option termination_pass_kind(const struct termination_pass *self, struct lower_values_value value);
// ---- contract/lower/src/termination/code.rs ----------------------------------------------------

struct scope_key lower_code_scope_key(struct lower_code_scope self);
struct lower_values_value_list_option code_state_take(struct code_state *self, size_t n);
bool code_state_discard(struct code_state *self, size_t n);
size_t code_state_size(const struct code_state *self);
struct code_page code_page_advance(struct code_page self, const struct code_instruction *ins);
struct code_instruction_option code_instruction_read(struct bytes_reader *r);
// One direct true arm can bound a loop over the very slot the guard read.
struct u64_option code_guarded_length(const struct plan *plan, struct u32_option arm, struct plan_code list);
struct evaluation termination_pass_evaluate(struct termination_pass *self, struct plan_code code, struct lower_code_scope scope);
struct code_state_option termination_pass_merge(struct termination_pass *self, struct code_state a, struct code_state b);
bool termination_pass_arrival(struct termination_pass *self, struct size_code_state_pair_list *targets, size_t target, struct code_state state);
bool termination_pass_join_at(struct termination_pass *self, struct size_code_state_pair_list *targets, size_t pc, struct code_state_option *state);
struct evaluation_option termination_pass_block(struct termination_pass *self, struct bytes_reader *reader, size_t end, struct lower_code_scope scope, struct code_state state, size_t depth, bool *reads_scope);
struct lower_values_value termination_pass_binary(struct termination_pass *self, enum opcode op, struct lower_values_value a, struct lower_values_value b);
struct lower_values_value termination_pass_unknown_call(struct termination_pass *self, struct values_form form, struct lower_values_value_list args, struct termination_input fallback);
struct evaluation_bool_pair termination_pass_call(struct termination_pass *self, enum stdlib f, struct lower_values_value_list args, struct code_page page);
// ---- contract/lower/src/termination/coverage.rs ------------------------------------------------

extern const struct slice_list COVERAGE_NAMES;
struct body_counts coverage_expected(const struct plan *plan);
void visited_record(struct visited *self, enum coverage_kind kind, uint64_t id);
struct coverage visited_finish(struct visited self, const struct plan *plan);
// ---- contract/lower/src/termination/inputs.rs --------------------------------------------------

// A reload carries root slots and the slots of a directly owned tab panel arm. Other instance
// slots are initialized when their arm is created.
struct bool_list inputs_carried_panels(const struct plan *plan, struct values_graph *graph);
// ---- contract/lower/src/termination/values.rs --------------------------------------------------

struct remedies remedies_including(struct remedies self, enum remedy remedy);
struct remedies remedies_union(struct remedies self, struct remedies other);
bool remedies_contains(struct remedies self, enum remedy remedy);
// The cause root's index within one analysis.
size_t inputs_root(const struct inputs *self);
// Inputs in dependency order, each listed once.
struct termination_input_list inputs_values(const struct inputs *self);
struct termination_input_list inputs_values_counted(const struct inputs *self, struct visits *visits);
bool inputs_equal(const struct inputs *self, const struct inputs *other);
struct size_option_x2 term_inputs(struct term self);
struct termination_input term_missing(struct term self);
enum : size_t { ZERO = 0 };
enum : size_t { ONE = 1 };
void visits_count(struct visits *self, size_t _n);
struct values_graph values_graph_new(void);
void values_graph_count(struct values_graph *self, size_t n);
size_t values_graph_add(struct values_graph *self, struct term term);
size_t values_graph_number(struct values_graph *self, uint64_t n);
size_t values_graph_input(struct values_graph *self, struct termination_input input);
size_t values_graph_leaf(struct values_graph *self, struct termination_input input);
size_t values_graph_both(struct values_graph *self, size_t a, size_t b);
size_t values_graph_project(struct values_graph *self, size_t of, struct termination_input input);
// Note that `q` is the length of a list.
void values_graph_list_length(struct values_graph *self, size_t q);
size_t values_graph_repeat(struct values_graph *self, size_t steps, uint32_t derive);
size_t values_graph_charge(struct values_graph *self, size_t q, enum remedy remedy);
size_t values_graph_range_size(struct values_graph *self, size_t q);
size_t values_graph_split_text(struct values_graph *self, size_t q);
size_t values_graph_rows(struct values_graph *self, size_t q);
void values_graph_link(struct values_graph *self, size_t from, size_t to, struct termination_input fallback);
size_t values_graph_pair(struct values_graph *self, enum values_op op, size_t a, size_t b);
struct values_cause_list values_graph_solve(struct values_graph *self);
struct remedies values_graph_remedies(const struct values_graph *self, size_t q);
// The remedies for the steps `q` of a site that may pass the limit. Where ending each split text
// is enough, that is the only remedy.
struct remedies values_graph_step_remedies(struct values_graph *self, size_t q);
// About how many rows an open list can have before the steps `q` pass the limit. `None` where the
// steps also depend on a size that is not the length of such a list.
struct u64_option values_graph_rows_at_limit(struct values_graph *self, size_t q);
// The derive that callbacks work out again for each item, where that is at least half of the
// steps `q`.
struct u32_option values_graph_repeated_derive(struct values_graph *self, size_t q);
// Every estimate where each split text ends at `end` and `open` gives each open size.
struct u64_option_list values_graph_estimates(struct values_graph *self, struct u64_option end, struct u64_option (*open)(void *context, const struct values_graph *, size_t), void *context);
struct termination_bound values_graph_bound(const struct values_graph *self, size_t q, struct values_cause_list causes);
struct estimate values_graph_estimate(struct values_graph *self, size_t q);
struct estimate values_graph_combine(struct values_graph *self, enum values_op op, struct estimate a, struct estimate b);
struct termination_input values_prefer(struct termination_input a, struct termination_input b);
bool values_literal_equal(struct values_literal self, struct values_literal other);
struct lower_values_value lower_values_value_measured(size_t size, struct values_form form, struct termination_input input);
bool lower_values_value_uses_list(struct lower_values_value self, const struct plan *plan);
struct f64_option lower_values_value_number(struct lower_values_value self);
bool lower_values_value_nonnegative(struct lower_values_value self);
// ---- contract/lower/src/termination/warnings.rs ------------------------------------------------

// Why an edit of the app cannot limit the visits that an `outlet` draws.
#define OUTLET_VISITS TEXT(" An `outlet` keeps every visit and takes no limit.")
struct warnings_cause warnings_cause(const struct plan *plan, struct termination_input input, struct remedies remedies, struct u64_option rows);
void warnings_append(const struct plan_sites_option_pair_lower_error_list_result *result, const struct types_checked *checked, struct lower_error_list *warnings);
void warnings_format_for(const struct plan *plan, struct types_checked_ref_sites_ref_pair arg1, struct site_bound_list estimates, bool report_rows, void (*warn)(void *context, struct termination_site, struct warnings_finding), void *context, struct visits *visits);
struct termination_input_list warnings_inputs(const struct termination_bound *bound, struct visits *visits);
// What the hosts do once `estimate` passes the limit, and when that is.
struct warnings_stop warnings_stop(const struct plan *plan, const struct site_bound *estimate, struct visits *visits);
// Two leading digits of `n`, since the count is an estimate.
uint64_t warnings_about(uint64_t n);
// `n` with a comma between each three digits.
struct slice warnings_grouped(uint64_t n);
// The derives that one evaluation of `site` always reads more than once, where the readings after
// the first take at least half of its `steps` or put it over the limit. An evaluation keeps a
// component's derive after the first reading, and still charges every reading in full.
struct slice warnings_reread_note(const struct plan *plan, struct termination_site site, uint64_t steps, struct u32_u64_map derives);
struct slice_list warnings_suggestions(struct remedies remedies, struct u64_option rows);
void warnings_remedies(struct builder *message, struct remedies remedies, struct u64_option rows);
bool warnings_is_state(struct termination_input input);
bool warnings_bound_has_state_input(const struct termination_bound *bound);
bool warnings_unbounded_rows(const struct plan *plan, const struct site_bound *estimate);
struct slice_bool_pair warnings_names_read(struct warnings_names *self, const struct plan *plan, const struct termination_bound *bound, struct visits *visits);
struct slice warnings_names_input(struct termination_input_slice_map *inputs, const struct plan *plan, struct termination_input input, struct visits *visits);
#define ROUTED TEXT("@route_res:")
// The name without what the compiler adds to tell a component's copies apart.
struct slice warnings_authored(const struct plan *plan, struct str_id name);
// A derive as the author knows it. The compiler makes derives to hold a routed screen's resource
// and a component's argument.
struct slice warnings_called(const struct plan *plan, uint32_t derive);
// Where the app first uses the component that takes the argument `derive`.
struct syntax_span_option warnings_first_use(const struct plan *plan, const struct sites *mapped, uint32_t derive);
struct slice_syntax_span_pair warnings_name(const struct plan *plan, const struct types_checked *checked, const struct sites *mapped, struct termination_site site);
struct slice warnings_format_input(const struct plan *plan, struct termination_input input);
struct slice_option warnings_analysis_note(struct termination_input input);
// ---- contract/lower/src/text_children.rs -------------------------------------------------------

// Refuses a child that is no run of `tag`, and an image in a text with columns.
bool text_children_check(struct slice tag, struct expr_list positional, struct ast_attr_list expanded, const struct ast_attr *vertical, struct ast_node_list children, struct lower_error *error);
// ---- contract/lower/src/theme.rs ---------------------------------------------------------------

// The plan's `theme.kind` for a kind (LLP 1121 D3); `None` for a motion token, which the build
// writes into its rows and the plan does not keep.
struct u8_option theme_kind_code(enum measure_kind kind);
// The kernel's kind for a kind, as `kind_code`.
struct theme_kind_option theme_kernel_kind(enum measure_kind kind);
// A role's id without allocating its canonical row name.
struct u8_option theme_role_id(struct slice name);
// A role's id, as a row writes it (`-exact-label`, `CanvasText`) or as a theme key may (LLP 1095
// D4's bare `secondary-label`).
struct u8_slice_pair_option theme_role_named(struct slice name);
bool theme_profile_color(struct slice value);
// A colour the kernel reads with no theme bound.
bool theme_parses(struct slice text);
// The schema's roles, as the crate checks a design against them.
struct vocab theme_vocab(void);
const struct vocab *theme_vocab_ref(void);
// The words a colour-bearing value writes beside its colours (a gradient's, a shadow's, a colour
// space's), which a token's name would shadow where the kernel reads a whole component.
extern const struct slice_list THEME_RESERVED;
// One token's name, whatever role spelling it is written in.
bool theme_same_name(struct slice a, struct slice b);
// A synthetic token's line in the design the crate checks: past any file's.
enum : uint32_t { THEME_SYNTHETIC = 1073741824 };
// Check and fold the app's design, inline or `app.forma`, and bind it for the styles that follow;
// the plan's table is what D7 keeps. `bindable`: the app can name a token outside its views
// (`crate::names_tokens_outside_views`).
struct theme_scope lower_lowerer_declare_theme(struct lower_lowerer *self, const struct ast_file *file, const struct ast_component *root, bool bindable, struct slice_option asset_root, struct icons_target_list targets);
// The app's own design: `app.forma` parsed, or the inline `theme` (its packages' join it in
// `packages`).
struct design_theme_origin_pair_option lower_lowerer_app_design(struct lower_lowerer *self, const struct ast_file *file);
// Where a design's token line is: its entry's span, or its place in the design file.
struct syntax_span lower_lowerer_token_span(struct lower_lowerer *self, const struct theme_origin *origin, uint32_t line, uint32_t col);
void lower_lowerer_own_push(struct lower_lowerer *self, struct lower_error e);
struct syntax_span theme_token_span_in(struct u32_list package_sources, struct param_token_list params, const struct theme_origin *origin, uint32_t line, uint32_t col);
// The roles the design overrides, each with its token's span.
struct slice_syntax_span_pair_list theme_overridden_roles(struct lower_cx *cx);
// `errors` with each param's token name written as its full name (D15): an author never reads the
// hash.
struct lower_error_list theme_shown_errors(struct lower_cx *cx, struct lower_error_list errors);
// Bind `file`'s design's axes for the pins a pass checks before lowering (the lint): none for an
// inline `theme` or no design.
void theme_bind_axes(struct lower_cx *cx, const struct ast_file *file);
// `-exact-mode`'s pins (LLP 1121 D5): `axis=value`, space- or comma-separated, each axis once,
// every one the design's. A computed pin is the runner's to read; one it cannot is unset, as an
// invalid row is.
bool theme_mode_pins(struct lower_cx *cx, const struct ast_attr *a, struct lower_error *error);
// `setMode(axis, value)`'s literal arguments name an axis of the design and one of its values
// (LLP 1121 D5): an axis literal by itself, a value with its axis; a computed one is the
// runner's.
bool theme_set_mode_args(struct lower_cx *cx, struct expr_list args, struct syntax_span span, struct lower_error *error);
// The design and its packages folded for admission and linting before lowering.
struct folding_option theme_lint_folding(const struct ast_file *file);
// Bind default token values and the kinds and tuple values style checks read.
struct theme_scope_slice_measure_kind_pair_list_pair theme_lint_scope(struct lower_cx *cx, const struct ast_file *file);
// `lint_scope` of a design already folded by `lint_folding`.
struct theme_scope_slice_measure_kind_pair_list_pair theme_lint_scope_folded(struct lower_cx *cx, const struct ast_file *file, const struct folding *folding);
struct theme_decl_option theme_decl(const struct ast_file *file);
// The inline `theme` as the crate reads it: one token an entry, a bare role name (LLP 1095 D4's
// `"secondary-grouped-background"`) in the crate's spelling unless an entry is called that.
struct design theme_inline_design(const struct theme_decl *theme);
// Stand `transparent` in for each token whose value is a profile's colour (`color(--…)`), which
// the crate does not fold alone: what a caller that folds the design outside the build reads.
void theme_stand_in_profiles(struct design *design);
// The design's length or number token `text` names, while its styles are lowered: its kind and
// its distinct values over the app's tuples. A base name the design leaves unset (LLP 1121 stage
// 11 B) is the scale's length, its values every column's that draws in px. An expression over
// base names it leaves unset (stage 12 B2) is each column's px.
struct measure_kind_slice_list_pair_option theme_measure_values(struct lower_cx *cx, struct slice text);
// The design's length or number token `text` names: its kind and its distinct values over the
// app's tuples, as the plan carries them.
struct measure_kind_slice_list_pair_option theme_measure_written(struct lower_cx *cx, struct slice text);
// The design's length or number token `text` names, while its styles are lowered: its kind.
struct measure_kind_option theme_measure_named(struct lower_cx *cx, struct slice text);
// Whether the design has a number token (a computed string may name one in a number row, LLP 1121
// D7).
bool theme_number_tokens(struct lower_cx *cx);
// The design's motion tokens while its styles are lowered, by name and value (`crate::motion`
// writes them in).
struct slice_slice_pair_list theme_motion_tokens(struct lower_cx *cx);
// What a value may be, through `?:`, `match` and `let` (a `let`'s name read where its body names
// it): its leaves.
void theme_leaves(const struct expr *v, struct slice_expr_ref_pair_list *bound, struct expr_ref_list *out);
// Whether every string a value may be, through `?:`, `match` and `let`, names a length or number
// token, and one does (LLP 1121 D3).
bool theme_names_measures(struct lower_cx *cx, const struct expr *v);
// `forma-kind` and `forma-inherited-axis` (LLP 1121 D3, D7) for a row's literals that name a
// length or number token: a number only in the rows D3 lists; a length in no colour row and no
// row that takes only a number; neither, when it varies by an app axis, in an inherited row,
// since only colours re-select at a mode boundary. The kernel then reads the token's value as the
// row's (a text style only as a font size, …).
bool theme_measure_row(struct lower_cx *cx, const struct ast_attr *a, struct generated_style_id_list rows, bool string, bool (*check)(void *context, const struct ast_attr *, struct lower_error *error), void *context, struct lower_error *error);
// A shorthand is checked a side at a time. Quote the source value when the failing side names a
// missing token.
struct lower_error theme_shorthand_error(const struct ast_attr *a, const struct ast_attr *part, struct lower_error error);
// `forma-unknown-token` and `forma-kind` (LLP 1121 D3) for a row's literal the kernel refused,
// while a theme is bound: a name no token has, in a colour row; a token's name in a row that
// takes no colour.
struct lower_error theme_token_error(struct lower_cx *cx, const struct ast_attr *a, struct generated_style_id_list rows, struct lower_error e, bool (*accepts)(void *context, struct expr), void *context);
// Native products read one sRGB literal per scheme. Convert only the final token value so
// expressions and web colours retain their space.
void theme_native_palette(struct plan *plan);
// ---- contract/lower/src/theme/bind.rs ----------------------------------------------------------

// `design` folded with its synthetic tokens (`~i`, each of `synthetic`): one refused that isn't
// strict is dropped quietly, one that is said (`refuse`, with the list then) and dropped too, so
// the design and the expressions that folded stay bound; a refusal in the design itself is said
// and binds none (`None`). The compiler's fold and the design server's write check's
// (`rows::check`).
struct folding_option bind_fold(const struct design *design, struct scan_synthetic_list *synthetic, void (*refuse)(void *context, const struct forma_diagnostic *, struct scan_synthetic_list), void *context);
// Takes the profile colours (LLP 1100 D3) out of the crate's fold: an entry that is one, and an
// entry naming such an entry whole, are declared to it as `transparent` (so their names are still
// checked) and carried as written. Another use of one's name is refused, as the crate cannot fold
// it.
struct profiled_list bind_profiles(struct refusals *sink, struct design *design, const struct theme_origin *origin);
void lower_lowerer_refusals_push(struct lower_lowerer *self, struct lower_error e);
struct syntax_span lower_lowerer_span(struct lower_lowerer *self, const struct theme_origin *origin, uint32_t line, uint32_t col);
// Bind `folding` (its synthetic tokens `~i` named by `exprs`, its profile colours `profiled`
// carried as written) for the styles that follow: the theme table, each entry's refusals, the
// motion, measure, scale and axis tables. The entries, and the scope the table holds for. The
// compiler's (`declare_theme`) and the design server's write check's (`rows::check`) one binding.
struct theme_entry_list_theme_scope_pair lower_theme_bind(struct bind_sink *sink, const struct folding *folding, struct slice_list exprs, struct profiled_list profiled, const struct theme_origin *origin);
// The refusals a design's token earns beyond the crate's: a name that shadows a value's words,
// and the tint rule (LLP 1095 D1).
bool bind_admitted(struct bind_sink *sink, struct slice name, struct u8_slice_pair_option role, const struct fold_folded *value, struct u32_u32_pair arg4, const struct theme_origin *origin);
void lowering_push(struct lowering *self, struct lower_error e);
struct syntax_span lowering_span(const struct lowering *self, const struct theme_origin *origin, uint32_t line, uint32_t col);
bool lowering_said(const struct lowering *self, struct syntax_span span, struct slice text);
void lowering_plan(struct lowering *self, struct theme_entry_list entries, const struct folding *folding);
struct slice_list lowering_stacks(struct lowering *self, struct theme_entry_list entries);
struct lower_cx *lowering_cx(struct lowering *self);
// ---- contract/lower/src/theme/dials.rs ---------------------------------------------------------

// The `dials` row of `derive`, when it is a dial's.
void dials_declare(struct plan_builder *b, const struct ast_component *root, const struct ast_binding *derive, uint32_t id);
// ---- contract/lower/src/theme/inherit.rs -------------------------------------------------------

struct slice_measure_kind_pair_list inherit_dials(struct theme_entry_list entries);
bool inherit_unsaid(struct slice_measure_kind_pair_list dials, const struct ast_attr *attr);
bool inherit_unsaid_kind(enum measure_kind kind, const struct ast_attr *attr);
bool lower_lowerer_inherited_attr(struct lower_lowerer *self, const struct ast_attr *attr);
struct ast_attr_list_option lower_lowerer_without_inherited(struct lower_lowerer *self, struct ast_attr_list attrs);
struct ast_attr_list_ast_attr_list_pair lower_lowerer_partition_inherited(struct lower_lowerer *self, struct ast_attr_list attrs, bool keep_omitted);
// ---- contract/lower/src/theme/packages.rs ------------------------------------------------------

// Where package lines start: below a param's (`params::LINE`).
enum : uint32_t { PACKAGES_LINE = 268435456 };
// Each package's band of lines.
enum : uint32_t { BAND = 1048576 };
// The base scale's names, which a package token may name as it names a role.
extern const struct slice_list PACKAGES_BASE;
// A merged design's line in a package's band: the package's index and the line in its file.
struct size_u32_pair_option packages_band(uint32_t line);
// A merged design's line, where it was written: a package token's line in its file; none for the
// app's own lines.
struct syntax_span_option packages_span(struct u32_list sources, uint32_t line, uint32_t col);
// The namespace a package's tokens are named under: the last part of its name (`@exact/reading` →
// `reading`).
struct slice packages_namespace(struct slice package);
// Whether `word` names something every package may name: a role (by its spelling or `-exact-`
// one) or a base scale name.
bool packages_shared(struct slice word);
struct syntax_span packages_at(const struct design_source *source, uint32_t line, uint32_t col);
// `design` (the app's, or none) with each package design's tokens added, and what is refused in
// them before the fold. A token the app's design defines is the app's, whole: the package's
// definition is not joined. The fold then checks the package's `when` lines against the app's
// axes, and `references` what its values name.
struct design_option_lower_error_list_pair packages_merge(struct design_option design, struct design_source_list packages);
// `message` with each `line N` in a package's band as its line in its file: a fold's message that
// names another line (a duplicate's first).
struct slice packages_unband(struct slice message);
// What the folded package tokens name that is not theirs to: each names, as the fold resolved it
// (its values' names and its `pair=`), only its own package's tokens (as its design declares
// them: one the app sets is still its own to name, one the app adds under its namespace is not),
// roles (an app's override of one included) and the base scale's names (the app may set those for
// every package), and no dial its own values read (`reads`, not a dial's reach through what it
// names). A whole alias of a profile's colour, which the build carries as written out of the
// fold, is read from the package's own text. Each refusal at the token's line in its package's
// design. `all` and `identities` are the app's params and components, which say whether the app's
// design sets a package's param (a unique match).
struct lower_error_list packages_references(const struct folding *folding, struct design_source_list packages, struct param_token_list all, struct slice_list identities);
// Whether the folded design's package tokens name what isn't theirs (`references`), each refusal
// said.
bool lower_lowerer_package_references(struct lower_lowerer *self, const struct folding *folding, const struct ast_file *file);
// The app's design as the crate reads it (`app.forma` parsed, or the inline `theme` built, one
// token an entry; both is refused), with its packages' designs joined: a package's token refused
// here is said and left out of the fold.
struct design_theme_origin_pair_option lower_lowerer_design(struct lower_lowerer *self, const struct ast_file *file);
// ---- contract/lower/src/theme/retained.rs ------------------------------------------------------

struct scan_said retained_scan(struct lower_cx *cx, const struct ast_file *file, const struct ast_component *root, const struct design *design, struct rows_declared *declared, struct typing (*typing)(void *context), void *context, struct u32_u8_pair_set declaration_arms, struct ast_attr_list carried_rows);
// ---- contract/lower/src/theme/rows.rs ----------------------------------------------------------

struct typing typing_new(struct types_scope scope, struct types_shapes shapes);
// This typing with its scope as `push` leaves it.
struct typing typing_pushed(const struct typing *self, void (*push)(void *context, struct types_scope *), void *context);
bool typing_equal(const struct typing *self, const struct typing *other);
struct rows_declared rows_declared_new(struct slice_declared_font_map fonts, struct slice_slice_u64_i64_option_tuple_list files);
// The fonts of an element whose rows are `attrs` (`file`'s classes applied as lowering applies
// them, `crate::class::rows`) and whose children are `children`; `None` when a class is unknown,
// which the build refuses.
struct fonts_option fonts_of(const struct ast_file *file, struct ast_attr_list attrs, bool children, struct rows_declared *declared);
// Whether `name` is a row lowering judges with its node's fonts.
bool rows_font_row(struct slice name);
// `attrs` as `Row`s: each literal a row may write (every arm of a `?:` or `match`, which the
// build checks each of, whatever the condition), as a row of its own; those alike, with alike
// fonts, as one.
struct lower_rows_row_list rows_grouped(struct rows_said_list attrs);
// Whether the retention walk keeps `a`, an element's style row `check` judges as the build does,
// and how. `Some(false)`: a literal value (strings or numbers, or a `?:` or `match` whose arms
// all are; for a shorthand or `flex`, `none` arms too, `cleared`). `Some(true)`: a computed one
// (a name, a template with holes, or a choice with such an arm beside literal ones), judged whole
// where its type and scope are known (`typed`): its literal arms, and, in a number row, every
// number token a string may name, or its string arms where the design has none (stage 13 D2);
// through a `let` too, typed with its binding (stage 14 E). A shorthand or `flex` only literal
// (its longhands judged as the build expands them, `expanded`), and `font`, whose type tokens are
// judged whole (`font_row`); not a transition's or an animation's, whose motion tokens the loader
// writes in before this map is read.
struct bool_option rows_kept(const struct ast_attr *a);
// Whether `v` is literals and `none`, through `?:` and `match`.
bool rows_cleared(const struct expr *v);
// A shorthand or `flex` row's longhands, as lowering expands it before judging each
// (`bind_shorthand`, `values::flex_component`): `None` for any other row, and for a transition's
// or an animation's.
struct generated_style_id_list_option rows_expanded(const struct ast_attr *a);
// `v`'s type as lowering's `expr::compile` gives it, for the values it types by their form alone
// in `typing`'s scope (a string, a template, a name, a field of a record, a `?:` of those, a
// number, and a `let` whose value is one, its body typed with the name pushed as lowering pushes
// it, `Scope::push_let`); `None` for any other (a call, a `match`, a `let` inside another form).
struct types_ty_option rows_typed(const struct expr *v, const struct typing *typing);
// `typed`'s type of `v` by its form, its names loaded.
struct types_ty_option rows_shape(const struct expr *v, const struct types_scope *scope, const struct types_shapes *shapes);
// `kept`'s rows, whatever the value.
bool rows_style_row(const struct ast_attr *a);
// Each literal `v` writes as written, into `out`: a string or number, or each arm of a `?:` or
// `match`, when every arm is one; never a `let` (the build judges its bound literal through the
// binding, as the row), nor a name a derive binds (checked where it is bound). Whether `v` is so
// written: a choice with a computed arm is not, and is judged whole as a computed row (`kept`); a
// shorthand's or `flex`'s literal choice is judged whole by its expansion instead
// (`judge_expanded`).
bool rows_written(const struct expr *v, struct expr_ref_list *out);
// ---- contract/lower/src/theme/scan.rs ----------------------------------------------------------

// A row whose value is or holds a colour.
bool scan_colour_codec(enum generated_style_id row);
// An attribute that may hold a colour: a colour row, or a shorthand (`border`, `outline`,
// `background`) that sets one.
bool scan_colour_attr(struct slice name);
// The words of a value, as a name is written in one.
struct slice_list scan_words(struct slice text);
// Whether `list` with `attrs` (its class's rows with its own) is a grouped list
// (`grouped::style`); an unknown class or a refusal is no.
bool scan_grouped_list(const struct ast_file *file, struct slice tag, struct ast_attr_list attrs);
// Each element of `nodes` by its address, numbered in the order lowering lowers them (depth
// first, in order): a style's row is keyed by the element applying it, and refused once for its
// first, as the build refuses it.
void scan_order(struct ast_node_list nodes, struct size_size_map *out);
// The styles an element's `class=` names (one or any nested ternary choice).
struct slice_list scan_class_names(struct ast_attr_list attrs);
// Whether `grouped::style` refuses `tag`, its class's rows with its own.
bool scan_grouped_refused(const struct ast_file *file, struct slice tag, struct ast_attr_list attrs);
// The address of `node` and of every node inside it, into `out`.
void scan_addresses(const struct ast_node *node, struct size_set *out);
// Whether `attrs`' class gives the element a `font-family`.
bool scan_has_class_family(const struct ast_file *file, struct ast_attr_list attrs);
// Whether lowering's `check_svg` passes the element `tag` with `attrs` under `parent` (as
// `nodes.rs` gives it: its class's rows, then its own, lengths coerced; `coerced`, its own so);
// an unknown class, or any animation, is no.
bool scan_prepared(const struct ast_file *file, struct slice tag, bool in_svg, struct slice_option parent, struct ast_attr_list attrs, struct ast_attr_list coerced, struct syntax_span span);
// Ordinary builds and the design server must keep the same first strict use of a colour
// expression, even when an earlier use was optional.
void scan_literal_binder(const struct design *design, struct slice_set *names, struct scan_synthetic_list *synthetic, struct slice arg3, struct syntax_span arg4, bool arg5);
struct style_decl_ref_list scan_declarations(const struct ast_file *file, const struct ast_component *root);
// Ordinary builds can bind borrowed literals as they visit them.
struct scan_said scan_read_bind_lite(const struct ast_file *file, const struct ast_component *root, const struct design *design);
// What `file`'s styles, `root`'s view and the `fn`s, states, derives and actions they read say
// about token uses. `declared`: the app's fonts, which a font row is judged with; `typing`: the
// root's scope and the file's shapes, which type and judge a computed row as lowering does; a
// `for` or `match` arm's typing pushes its names on it as lowering does.
struct scan_read scan_read_of(struct lower_cx *cx, const struct ast_file *file, const struct ast_component *root, struct rows_declared *declared, const struct typing *typing, struct u32_u8_pair_set declaration_arms);
struct scan_said scan_read_bind(const struct scan_read *self, const struct design *design);
// `a` as the row map leaves it to the build: every word its literals write, and, for a style row
// whose value is computed, any token (`rows::Left`).
void scan_leave(struct left *left, const struct ast_attr *a);
// Every word `e`'s literals write, as left to the build.
void scan_leave_expr(struct left *left, const struct expr *e);
// An attribute that sets a row a length or number token may name.
bool scan_measure_attr(struct slice name);
// Whether a value is a number however it is chosen: its leaves through `?:`, `match` and `let`
// are number literals.
bool scan_number(const struct expr *e);
// Whether a value is literal: its leaves through `?:`, `match` and `let` are string literals.
bool scan_literal(const struct expr *e);
// The literals a value is, through `?:`, `match` and `let`: strict.
void scan_values(const struct expr *e, struct slice_syntax_span_bool_triple_list *out);
// The string literals a value is, through `?:`, `match` and `let`.
void scan_literal_leaves(const struct expr *e, struct slice_syntax_span_pair_list *out);
// A string literal's text, or a template's, with its place.
void scan_strings(const struct expr *e, bool strict, struct slice_syntax_span_bool_triple_list *out);
void scan_visit_values(const struct expr *e, void (*visit)(void *context, struct slice, struct syntax_span, bool), void *context);
// Visit template text and interpolations in source order.
void scan_visit_strings(const struct expr *e, void (*visit)(void *context, struct slice, struct syntax_span, bool), void *context);
// Every expression an action's statements hold.
void scan_stmts(struct stmt_list body, void (*f)(void *context, const struct expr *), void *context);
// Each outermost colour function in `text` that names a token.
struct slice_list scan_expressions(struct slice text, bool (*is_token)(void *context, struct slice), void *context);
// Whether `word` is a dotted identifier, a name a design's token may have (`eu.glow`,
// `_eu.glow`): Forma's own name grammar (`is_name`), with a `.`. A number, a dimension (`-1.5px`)
// or a function (`rgb(0.5 0 0)`) is none.
bool scan_dotted_name(struct slice word);
// `forma-unknown-token` or `forma-kind` for a word inside a literal the kernel refused in a row
// that holds a colour among other words (a shadow, a border, a gradient; LLP 1121 stage 12 B3): a
// dotted word naming no token of the design and no role, in a colour row's words; in a shadow, a
// length token or a base name, which a literal's px lengths don't read, pointing to a shadow
// token. `None` otherwise: the kernel's refusal stands.
struct lower_error_option scan_literal_word(struct lower_cx *cx, struct slice attr, struct slice text, struct generated_style_id_list rows, struct syntax_span span);
// ---- contract/lower/src/theme/scheme.rs --------------------------------------------------------

// The app's tokens that are one opaque colour in light and dark in some app tuple and not marked
// `scheme=fixed` (LLP 1121 D3), each by its name as declared with that colour's text and whether
// it is one colour in every tuple (only then may it be marked): what `lower-colour-one-scheme`
// reports at a token's declaration. Folded by the crate, so a `light-dark()` over a one-colour
// token is two colours and an expression is its result. A profile's colour (`color(--…)`) is the
// plan's, not judged here.
struct slice_slice_bool_triple_list scheme_one_scheme_tokens(const struct ast_file *file);
// ---- contract/lower/src/timers.rs --------------------------------------------------------------

// Apply the same interval rule to literals and to delays resolved at build time.
bool timers_timer_interval(const struct task *t, double ms, uint32_t *out, struct lower_error_list *error);
// Root tasks in declaration order, followed by one row per child use.
bool lower_lowerer_timers(struct lower_lowerer *self, const struct types_scope *scope, struct lower_error_list *error);
// A framed def's own tasks, under its name tables: one row each, run once per mounted instance in
// its frame (`component_def_timers`).
bool lower_lowerer_def_timers(struct lower_lowerer *self, uint32_t def, struct task_list tasks, const struct types_scope *scope, struct lower_error_list *error);
// One task's timer row, its action named in the current name tables.
bool lower_lowerer_task(struct lower_lowerer *self, const struct task *t, const struct types_scope *scope, struct lower_error_list *error);
// Every sequence of the root (LLP 1125 D2), in declaration order: its gate and key as a task's,
// and each `play` argument as plan code, an omitted one a constant: `bpm=` 120, the prior that
// clock in (`clock=`, D9) plays at until it has heard enough ticks.
bool lower_lowerer_sequences(struct lower_lowerer *self, struct sequence_list sequences, const struct types_scope *scope, struct lower_error_list *error);
// ---- contract/lower/src/tips.rs ----------------------------------------------------------------

extern const struct slice_list PARTS;
// D1: the platform remembers a tip by its element's `id`, so a tip needs one; the other parts
// belong beside a `tip`; and its image is a symbol.
bool tips_check(struct lower_cx *cx, struct ast_attr_list attrs, struct syntax_span span, struct lower_error *error);
// ---- contract/lower/src/tools.rs ---------------------------------------------------------------

// The commands a call's commit does not run: each moves the person's view (LLP 1111 D4a; the
// runner's `modules/calls.rs` skips them).
extern const struct slice_list SKIPPED;
// Each root `tool` line as a row of the plan's `tools` (module doc).
bool lower_lowerer_tools(struct lower_lowerer *self, const struct ast_file *file, struct lower_error_list *error);
// The commands action `a`'s reach names (module doc), each with its span.
void tools_reach(const struct ast_component *root, size_t a, struct bool_list *seen, struct slice_syntax_span_pair_list *out);
void tools_walk(const struct ast_component *root, struct stmt_list body, struct size_list *next, struct slice_syntax_span_pair_list *out);
// ---- contract/lower/src/type_tokens.rs ---------------------------------------------------------

// The rows a type value writes, in `font`'s order.
struct generated_style_id_list_option type_tokens_longhands(struct slice value);
// Each theme entry's value as the compiler's bound table holds it: a type or family token's
// family as the stack it declares here (`#12`), every tuple's declared so the runner finds each
// in the plan.
struct slice_list lower_lowerer_theme_stacks(struct lower_lowerer *self);
// `font=` naming type tokens: one row a longhand they write, each naming the token, and
// `fontShorthand` so a text style's weight and leading apply where they write none. `false` when
// the value names no type token (the shorthand's own path).
bool lower_lowerer_type_font(struct lower_lowerer *self, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct font_use_list font, struct bindings_row_list *bindings, bool *out, struct lower_error *error);
// `font-family=` naming family tokens: the row names the token, which the kernel reads as its
// stack. `false` when the value names none.
bool lower_lowerer_family_token(struct lower_lowerer *self, const struct ast_attr *a, const struct types_scope *scope, uint16_t locals, struct bindings_row_list *bindings, bool *out, struct lower_error *error);
// The tokens of `kind` `a`'s value names, through `?:`, `match` and `let`, judged with its node's
// fonts (`font`, the app's `declared`, and whether the node has element children): `None` when it
// names none; else the longhands a type token writes, the same for every token and tuple (none
// for a family). The design server's write check calls this too (`theme::rows`), so its words are
// the build's. A choice of a token and anything else is refused, and so is a token that varies by
// an app axis on a node with element children, which would inherit its rows (a pin re-selects a
// colour, not inherited type).
bool type_tokens_tokens_named(struct lower_cx *cx, const struct ast_attr *a, enum measure_kind kind, struct font_use_list font, struct slice_declared_font_map declared, bool element_children, struct generated_style_id_list_option *out, struct lower_error *error);
// ---- contract/lower/src/values.rs --------------------------------------------------------------

// A literal, as an author wrote it, for a message.
struct slice values_literal_text(const struct expr *e);
// A string literal's text, or a template's whose every part is literal, as a component's prop can
// leave one: what the attribute says, whatever the app does.
struct slice_option values_constant_text(const struct expr *e);
// `navigationSplit`'s column width written as a number: its text, as the prop carries it (LLP
// 1116.004 D1.2).
struct expr_option values_split_width(const struct expr *e);
// `glassGroup`'s value to compile (LLP 1053.000.000 D1, 1053.000.000.000 D1): each literal
// spacing, at the top and in every arm of a choice, is 0 to 10,000 points; `"auto"` is rewritten
// to the reserved `-1`; any other string literal is refused.
bool values_glass_group(const struct expr *e, struct expr *out, struct lower_error *error);
// Whether a value is a spacing as written: `"auto"`, a number, or a choice of them.
bool lower_values_spacing_tree(const struct expr *e);
struct f64_option values_numeric_literal(const struct expr *e);
bool values_whole_i64(double n);
// A CSS-text row's refusal with the kernel's own reason (LLP 1077).
struct slice_option values_named(const struct style_value_error *e, const struct style_value *v);
// The kernel's refusal of a style value, in an author's words.
struct slice values_describe(const struct style_value_error *e);
// Whether these rows are one of CSS's `<value>{1,4}` box shorthands or its `<value>{1,2}` pairs,
// which are split into their rows the same way.
bool values_four_sided(struct generated_style_id_list rows);
// A literal style value is checked now by the kernel's own parser (`StyleProps::set_dynamic`), so
// `width=true` and `align-items="middle"` are refused at compile time, not at the first frame; a
// computed value is checked by type — a number or a string (LLP 1017 P1a). Whether a row can
// refuse a value chosen by the system's scheme.
bool values_scheme_colours(struct generated_style_id_list rows);
// A colour chosen by branching on the system's scheme (LLP 1069.000 D1, amending LLP 1034 D3):
// refused, naming the `light-dark()` pair that does the same as a host repaint instead of a
// recommit on every appearance change — and that follows the app's own `setScheme`, which
// `prefersColorScheme` does not.
bool values_scheme_colour(const struct ast_attr *a, struct generated_style_id_list rows, struct lower_error *error);
// Whether `e` puts a `-exact-platform-color(` literal into a value it computes.
bool values_builds_platform_color(const struct expr *e);
bool anchors_record(struct anchors *self, struct ast_attr_list attrs, struct slice_option platform, bool has_box, struct lower_error *error);
bool anchors_check(const struct anchors *self, struct lower_error *error);
// A keyword CSS defines that no presenter builds: the row's reason, then the keywords an author
// may write instead.
bool values_refused_keyword(enum generated_style_id row, struct slice name, struct slice v, struct syntax_span span, struct lower_error *error);
// Refuse `paragraphDirs` except on a `textarea` with a literal `markup="markdown"`, whose editor
// draws each line of the source as a paragraph (LLP 1045 D11).
bool values_check_paragraph_dirs(struct slice tag, struct ast_attr_list attrs, struct lower_error *error);
// `check_style_value` with this lowering's shapes.
bool lower_lowerer_check_style(struct lower_lowerer *self, const struct ast_attr *a, struct generated_style_id_list rows, const struct types_ty *ty, struct font_use_list fonts, const struct types_scope *scope, struct lower_error *error);
// Rewrite only the literal results. Plan `none` waives every container edge, so the authored
// `none` that respects all edges becomes `auto`.
bool values_safe_area_ignore(const struct expr *value, struct expr_bool_pair *out, struct lower_error *error);
bool values_check_style_value(struct lower_cx *cx, const struct ast_attr *a, struct generated_style_id_list rows, const struct types_ty *ty, struct font_use_list fonts, const struct types_scope *scope, const struct types_shapes *shapes, struct lower_error *error);
struct lower_error values_shadow_text(const struct ast_attr *a, struct syntax_span span);
bool lower_values_style_value(struct lower_cx *cx, const struct ast_attr *a, struct generated_style_id_list rows, const struct types_ty *ty, struct font_use_list fonts, const struct types_scope *scope, const struct types_shapes *shapes, enum style_syntax syntax, struct lower_error *error);
bool values_css_wide_branches(const struct expr *e, struct generated_style_id_list rows);
struct syntax_span_option values_computed_string_arm(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes, struct generated_style_id_list rows, struct values_bound_list bound);
// The string literals `e` can be: itself, or the arms of a `?:`, `match` or `let`.
void values_string_leaves(const struct expr *e, struct slice_syntax_span_pair_list *out);
// CSS flex shorthand, projected into the three longhands before bytecode.
bool values_flex_component(const struct expr *value, size_t index, struct expr *out, struct lower_error *error);
// A literal `flex` (a number or the CSS shorthand's text) as its three longhands; `None` for a
// computed one, which the bake's measured-layout lint judges.
struct f64_f64_slice_triple_option values_flex_longhands(const struct expr *value);
// Whether a literal flex basis is a definite length: not `auto`, a content keyword or a zero
// percentage.
bool values_flex_basis_bounds(struct slice basis);
// Why a multi-column or break value is refused (LLP 1093 §1), if it is.
struct slice_option values_multicol_value(struct generated_style_id_list rows, struct slice v);
// ---- contract/lower/src/values/prop_syntax.rs --------------------------------------------------

struct prop_syntax prop_syntax(struct slice name, enum generated_prop_id prop);
// ---- contract/lower/src/values/prop_value.rs ---------------------------------------------------

// An ARIA state whose value is a word: the words it takes. When the first two are `true` and
// `false` it also takes a bool, written as one of them.
struct slice_slice_list_pair_option prop_value_aria_words(enum generated_prop_id prop);
bool prop_value_aria_takes_bool(struct slice_list words);
// An ARIA state that is a bool, written as the WAI-ARIA token: `aria-hidden="true"` is
// `aria-hidden=true` (WAI-ARIA 1.2 §8.2, "true/false"). Not an HTML boolean attribute, whose
// `disabled="false"` would mean present.
struct expr_option prop_value_aria_bool_literal(const struct expr *value);
// HTML's enumerated attributes with a Boolean IDL attribute.
struct slice_slice_pair_option prop_value_bool_words(enum generated_prop_id prop);
// A prop attribute's value by the prop's type: text for most, a bool for `disabled`, a whole
// number for `aria-level`, either for `bool_words`.
bool prop_value_check_prop_value(struct lower_cx *cx, struct slice name, const struct expr *value, struct syntax_span span, enum generated_prop_id prop, const struct types_ty *ty, struct lower_error *error);
// ---- contract/lower/src/values/style_syntax.rs -------------------------------------------------

// Compose the outgoing adjustment and the incoming waiver in one policy row. Both are literal
// choices, so no string parsing is needed during layout.
bool style_syntax_additional(const struct expr *value, const struct expr *waiver, bool controller, struct expr *out, struct lower_error *error);
bool style_syntax_safe_area_padding(const struct expr *value, struct expr *out, struct lower_error *error);
// Forwarding a prop through another component can add several enum annotations.
const struct expr *style_syntax_enum_argument(const struct expr *value);
// The enum constrains the argument at the call site. Each longhand uses its own type when the
// compiler splits a shorthand.
const struct expr *style_syntax_style_input(const struct expr *value);
// Emit a literal directly. Computed arguments keep their shared binding.
const struct expr *style_syntax_style_binding(const struct expr *value);
bool lower_lowerer_check_gap_results(struct lower_lowerer *self, const struct ast_attr *a, bool (*check)(void *context, const struct ast_attr *, struct lower_error *error), void *context, struct lower_error *error);
enum style_syntax style_syntax(const struct attr_target *target);
enum style_syntax style_syntax_row_syntax(struct generated_style_id_list rows);
// A grid track list with each length token it names written as the token's value
// (`minmax(card-min-width, 1fr)`, the loader having written `var(--card-min-width)` as the name),
// as a browser substitutes `var()` before it parses the tracks (CSS Variables 1 §3). Only a token
// with one value in every app mode is written in; the kernel's track parser refuses any other.
struct ast_attr_option style_syntax_grid_tokens(struct lower_cx *cx, const struct ast_attr *a);
// ---- contract/lower/src/var_tokens.rs ----------------------------------------------------------

// Build `Tokens` from an already-parsed app design and optional pre-folded result, avoiding
// redundant Forma parses and folds during `sources::Loader::finish`.
struct var_tokens_tokens var_tokens_tokens_from_parsed(bool design_present, const struct design *parsed_design, bool design_parsed, struct design_source_list packages, const struct theme_decl *theme, const struct folding *pre_folded);
// The tokens of the app's design (`app.forma`'s text), its packages' designs and an inline
// `theme`.
struct var_tokens_tokens var_tokens_tokens_of(struct slice_option design, struct design_source_list packages, const struct theme_decl *theme);
struct slice_list var_tokens_tokens_matching(const struct var_tokens_tokens *self, struct measure_kind_list kinds);
bool var_tokens_tokens_declares(const struct var_tokens_tokens *self, struct slice name);
// Resolve style rows before the loader scopes keyframe and motion names.
struct rewritten var_tokens_rewrite_rows(struct ast_file *file, const struct var_tokens_tokens *tokens);
// Resolve whole token references after imports have their program names. A value forwarded to a
// custom property must reach the browser as CSS.
struct rewritten var_tokens_rewrite_inputs(struct ast_file *file, const struct var_tokens_tokens *tokens);
// Note `file`'s design for the rows `carried` checks, as lowering starts.
void var_tokens_note(struct lower_cx *cx, const struct ast_file *file);
struct file_tokens file_tokens_new(const struct ast_file *file);
struct ast_attr_list file_tokens_carried_rows(struct file_tokens *self);
const struct var_tokens_tokens *file_tokens_get(struct file_tokens *self);
bool var_tokens_mentions(const struct expr *e, bool (*at)(void *context, struct syntax_span), void *context);
// Rewrite carried `var(--token)` calls on an already-expanded view in place (used for selective
// expansion after `components::prepare_with_expanded_tier`).
void var_tokens_carry_view(struct ast_node_list *view, struct file_tokens *file);
// Rewrite `var(--token)` calls that component expansion carried into style rows (including
// composite values like `"1px solid var(--ink)"`). Rows that fail token resolution or bind a
// carried `var()` in `let` stay as written so `carried` refuses unknown tokens with their
// authored words and `let`-bound derives keep text semantics.
struct types_checked_option_syntax_span_slice_pair_list_pair var_tokens_carry(const struct types_checked *checked, struct file_tokens *file);
// Rewrite each declared `var(--token)` inside `e` as its token name, leaving literals that fail
// validation unchanged (used for `forma uses` motion sites).
void var_tokens_write_names(struct expr *e, const struct var_tokens_tokens *tokens);
// A style row's `var()` that reached it through a component's argument, which the loader writes
// only when the argument is one `var()` naming a token: one naming no token is refused as the
// loader refuses it in a row, naming the tokens the row takes.
bool var_tokens_carried(struct lower_cx *cx, const struct ast_attr *a, struct lower_error *error);
// The one warning for every fallback `rewrite` dropped, at the first.
struct lower_error_option var_tokens_fallback_warning(struct syntax_span_slice_pair_list fallbacks);
struct slice var_tokens_call_name(struct slice call);
void var_tokens_arguments(struct ast_node_list *list, void (*rewrite)(void *context, struct expr *), void *context);
// A list's style rows rewritten; one with a `var()` no token answers is refused and dropped.
void var_tokens_rows(struct ast_attr_list *list, const struct var_tokens_tokens *tokens, struct rewritten *out);
// Rewrite a value's literals in place, through `?:`, `match`, `let`, `+` and a template's text.
void var_tokens_value(struct expr *e, const struct var_tokens_tokens *tokens, enum var_tokens_mode mode, struct rewritten *out, struct var_tokens_why_slice_syntax_span_triple_option *refused);
// Write a template that is one `var()` whose name its holes complete (`` `var(--type-${t})` ``)
// as that name (`` `type-${t}` ``), which the runtime reads against the design as it reads a name
// from data, when a token of the design has the name's written start and end. Whether it was
// written.
bool var_tokens_completed(struct template_part_list *parts, const struct var_tokens_tokens *tokens);
// `text` as one `var()` call and nothing else, its parentheses balanced: the name it gives and
// whether it writes a fallback; `None` for any other text.
struct slice_bool_pair_option var_tokens_whole_var(struct slice text);
bool var_tokens_adjacent(uint32_t c);
// `text` with each `var()` naming a token written as the name, and each call whose fallback it
// dropped; `None` when it has no `var()`. `hole`: a template's hole follows the text. `quote`:
// the quote a template's earlier text left open, and this text leaves open.
bool var_tokens_text(struct slice text, const struct var_tokens_tokens *tokens, bool hole, struct scalar_option *quote, struct slice_slice_list_pair_option *out, struct var_tokens_why *error);
// Whether `e` reads a custom property that an element declares. Its value is known where the row
// is placed.
bool var_tokens_reads_property(const struct expr *e);
// Whether `name` (after its `--`) is a custom property the host sets.
bool var_tokens_host_property(struct slice name);
// Each `var(` in `text` outside a quoted string, in order.
struct var_tokens_found_list var_tokens_calls(struct slice text, bool hole, struct scalar_option *quote);
// The index of the `)` that closes a function whose argument starts at `from`, past nested
// parentheses and quoted strings.
struct size_option var_tokens_close(struct slice text, size_t from);
// A row's refusal: what its `var()` names, or why it names nothing.
struct lower_error var_tokens_refusal(const struct ast_attr *a, struct var_tokens_why why, struct slice literal, struct syntax_span span, const struct var_tokens_tokens *tokens);
// The token kinds a row takes, by its rows (LLP 1121 D3).
struct measure_kind_list var_tokens_kinds(const struct ast_attr *a);
// ---- contract/lower/src/var_tokens/bindings.rs -------------------------------------------------

// The property that text in `e` reads, where the text can be part of its result.
struct slice_option scoped_literal(const struct scoped *self, const struct expr *e);
void bindings_reads_record(struct bindings_reads *self, struct bindings_name source, const struct bindings_name *binding, const struct ast_attr *style);
void bindings_reads_propagate(struct bindings_reads *self);
bool bindings_reads_passes(const struct bindings_reads *self, const struct expr *arg1, size_t arg2);
// Record what `value` gives `target` in a search for element property reads.
void bindings_reads_pass(struct bindings_reads *self, struct bindings_name target, const struct expr *value, size_t component, struct slice_list *bound);
bool bindings_result_operand(const struct expr *parent, size_t index);
// Whether an operand's text can be part of the result, also through a call or a list.
bool bindings_carries(const struct expr *parent, size_t index);
void bindings_references(const struct expr *expr, size_t component, struct slice_list *bound, bool (*result)(const struct expr *, size_t), void (*f)(void *context, struct bindings_name, bool), void *context);
// Follow each published expression back to its producers. A shared input can have several
// callers, each in its own component scope.
struct syntax_span_set bindings_published_inputs(const struct ast_file *file);
void bindings_view(struct ast_node_list nodes, size_t component, struct slice_list *bound, struct bindings_reads *reads);
void var_tokens_bindings_statements(struct stmt_list *items, void (*f)(void *context, struct slice_option, struct expr *), void *context);
void bindings(struct ast_file *file, void (*visit)(void *context, size_t, struct bindings_name_option, struct expr *), void *context);
// The components whose props can hold a reference to one of `properties`.
struct size_set bindings_holders(const struct ast_file *file, struct slice_set properties);
// A component's argument or default resolves where a row reads it. Refuse text that a row can
// only receive as a run-time value.
void bindings_check_scoped_inputs(struct ast_file *file, const struct var_tokens_tokens *tokens, struct rewritten *out);
void bindings_rewrite(struct ast_file *file, const struct var_tokens_tokens *tokens, struct rewritten *out);
// ---- contract/lower/src/var_tokens/scoped.rs ---------------------------------------------------

// Index all source units before rewriting any row. An imported component can supply the property
// that shadows a design token in its caller.
void var_tokens_tokens_declare_elements(struct var_tokens_tokens *self, const struct ast_file *file);
void scoped_references(const struct expr *e, void (*visit)(void *context, struct slice), void *context);
// The first property that `e` names and `matches` accepts.
struct slice_option scoped_reference(const struct expr *e, bool (*matches)(void *context, struct slice), void *context);
struct properties properties_new(const struct ast_file *file);
struct slice_set scoped_placed(const struct ast_file *file);
bool lower_lowerer_property_scope(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs, const struct types_scope *scope, struct u32_option arm, uint16_t locals, struct types_scope **out, struct lower_error *error);
// A child's state starts after the root derives. Compute a value that reads one where a row reads
// it.
void lower_lowerer_unsettle_late_properties(struct lower_lowerer *self);
void lower_lowerer_pop_properties(struct lower_lowerer *self);
bool lower_lowerer_resolve_properties(struct lower_lowerer *self, struct slice tag, struct ast_attr_list *attrs, const struct types_scope *scope, struct types_scope **out, struct lower_error *error);
bool scoped_resolver_property(struct scoped_resolver *self, size_t i, struct slice name, struct expr_types_ty_pair_option *out, struct lower_error *error);
bool scoped_resolver_expr(struct scoped_resolver *self, struct expr *e, size_t end, struct lower_error *error);
bool scoped_resolver_text(struct scoped_resolver *self, struct slice s, struct syntax_span span, size_t end, struct scalar_option *quote, struct expr *out, struct lower_error *error);
bool scoped_resolver_read(struct scoped_resolver *self, struct slice name, struct slice_option fallback, struct syntax_span span, size_t end, struct expr *out, struct lower_error *error);
// ---- contract/lower/src/visible_keys.rs --------------------------------------------------------

#define FIELD TEXT("visibleKeys")
struct slice_option visible_keys_kind(const struct types_ty *key);
struct slice_types_ty_pair_list lower_lowerer_fields(struct lower_lowerer *self, const struct types_ty *ty);
bool lower_lowerer_read_visible_keys(struct lower_lowerer *self, const struct resource_decl *r, const struct types_ty *ty, struct lower_error *error);
// Compare the key of a virtualized list's `for` with what the resources that read it say.
bool lower_lowerer_check_visible_keys(struct lower_lowerer *self, const struct expr *id, struct ast_node_list children, const struct types_scope *scope, struct lower_error *error);
// ---- contract/lower/src/vocab.rs ---------------------------------------------------------------

// A prop's literal value grammar, shared by its refusal and `contract vocab`.
struct slice_option vocab_accepts(enum generated_prop_id prop);
// The compiler and target emitters share the collection-edge refusal.
struct slice vocab_collection_edge_refusal(struct slice event);
// What `transform` is on a box (LLP 1055.000 D5), printed by `contract vocab` and, with a clause
// naming the value's own fault, as the refusal.
#define BOX_TRANSFORM_REFUSAL TEXT("`transform` on a box is `none` or CSS's list of at most 8 2D functions, applied after the box's `translate`, `rotate` and `scale`: `translate`, `translateX`, `translateY`, `scale`, `scaleX`, `scaleY`, `rotate`, `skew`, `skewX`, `skewY` and `matrix`, in any order, as a literal or a choice between literals. Lengths take `px`, angles `deg`, `rad`, `grad` or `turn`, and commas separate arguments. A list of `translate`, `rotate` and `scale`, each at most once and in that order, is those properties (`transform=\"translate(0px, 25px)\"` is `translate=\"0px 25px\"`) and draws on every host. The web alone draws any other list, and a list that `transition` or `keyframes` animate as `transform`")
// A link offer binds these public field names to private kernel columns.
extern const struct slice_generated_prop_id_pair_list TRANSFER_FIELDS;
struct slice_list vocab_sorted(struct slice_list names);
// The CSS longhand attribute name for a single style row id, cached from the immutable vocabulary
// table.
struct slice_option vocab_style_longhand(enum generated_style_id id);
// An enum row's keywords an author may write: the schema's, less its `refused` (LLP 1043.000 §3
// D1).
struct slice_list vocab_authored_names(enum generated_style_id row);
// A style row's entries in the `hosts` column, in the schema's order. None means no gap is
// recorded, which is not a measurement.
struct style_host_list vocab_style_hosts(enum generated_style_id row);
// A style row's default as the schema writes it, if it declares one; a colour's zero is
// `transparent`.
struct slice_option vocab_default(enum generated_style_id row);
// ---- contract/lower/src/warning_rank.rs --------------------------------------------------------

// The warning `id`, saying `message`, by its rank: 0 first.
uint8_t warning_rank_rank(struct slice id, struct slice message);
// A warning only the web's picture shows: an SF Symbol drawn blank where the web is the one
// target besides Apple's (with Linux too, it is blank on a native host). A build's text says
// these in one line.
bool warning_rank_web_only(struct slice id, struct slice message);
// The line that counts the warnings past `crate::MAX_WARNINGS`.
#define WARNING_RANK_MORE TEXT("lower-more-warnings")
// The first `crate::MAX_WARNINGS` of `out` by rank, source order kept within one, then one that
// counts the rest by id, at the first of them.
void warning_rank_keep_first(struct lower_error_list *out);
// How many of `what` a report leaves out: `left` has the id and the number of each.
struct slice warning_rank_not_listed(struct slice what, struct slice_size_pair_list left);
// ---- contract/lower/src/warnings.rs ------------------------------------------------------------

// At most this many warnings from one compile, and then a line that counts the rest. A blank SF
// Symbol's uses, `forma-unreachable` and colours that stay one scheme follow, each site briefly:
// a repair of the first twenty would only show the next.
enum : size_t { WARNINGS_MAX_WARNINGS = 20 };
// What V11 refuses over the expanded root: a control with no name, and `press` on an element that
// is no control (LLP 1172.024 V11). And a header that is not the navigation bar that it requires.
// Lowering runs it whether or not it collects warnings.
struct lower_error_list_lower_error_syntax_span_list_pair_list_pair warnings_refusals_view(const struct ast_file *file, const struct expanded *expanded, struct slice_option platform);
// Every warning the checked file earns on `platform`, in source order of its checks.
struct lower_error_list warnings(const struct types_checked *checked, struct slice_option platform);
// An element's attributes over the rows of its class.
struct ast_attr_list warnings_class_rows(struct ast_attr_list attrs, struct style_decl_list styles);
struct lower_error_list warnings_with_text_styles(struct lower_cx *cx, const struct types_checked *checked, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered, struct lower_error_list out);
bool warnings_has(struct ast_attr_list attrs, struct slice name);
struct ast_attr_list_option warnings_styled_attrs(struct slice tag, struct ast_attr_list attrs, struct style_decl_list styles);
// An attribute's value when it is a string literal (the last one written).
struct slice_option warnings_literal(struct ast_attr_list attrs, struct slice name);
// Whether an attribute is written with a value the compiler cannot read.
bool warnings_computed(struct ast_attr_list attrs, struct slice name);
// The plain boxes a bar's walk looks inside (LLP 1075.003 §9.10).
extern const struct slice_list WARNINGS_BOXES;
struct ast_node_list warnings_kids(const struct ast_node *node);
bool warnings_metadata(const struct ast_node *node);
struct ast_node_list warnings_after_metadata(struct ast_node_list nodes);
// `lower-back-twice`: a route draws its own Back control (the element whose `id` the root's
// `navigationBack` names) where iOS shows the system Back too (LLP 1115.000 D5.2). Every pushed
// route has the navigation bar unless it says `navigationBar="none"`, and the bar's Back presses
// the authored control (LLP 1115 D5), so a control drawn in the page is a second Back on the same
// screen.
//
// A control in the route's first `header` is not drawn there on iOS: when the header is the bar
// it is the bar's Back button, and a header that is no bar is `lower-header-no-bar`'s to name. A
// sheet (`modal`, `fullscreen`) is the first route of its own stack, with no system Back. A
// computed `navigationBar`, `navigationPresentation`, `id` or `display` is given the benefit of
// the doubt.
void warnings_drawn_back(struct ast_attr_list route, struct ast_node_list children, struct slice name, struct lower_error_list *out);
// The rows whose colour is the page's own: text, surfaces, lines and the accent. `fill`, `stroke`
// and a symbol's palette are artwork's, and a shadow darkens in either scheme, as UIKit's does.
struct warnings_paints_option warnings_paints_of(struct slice name);
struct slice warnings_paints_repair(enum warnings_paints self);
// The literal colours `e` may be: its string leaves, through `?:`, `match`, a template's text, a
// `fn`'s body and a derive. A name the view binds, a state, a field or a call of the stdlib is
// given the benefit of the doubt. `depth` bounds the expansion.
void leaves_colours(struct leaves *self, const struct expr *e, struct slice_list locals, uint32_t depth, struct slice_list *out);
// Every attribute of `attrs` that sets a literal colour on the page's own rows, once a name.
void warnings_colour_sites(struct ast_attr_list attrs, struct leaves *leaves, struct slice_list locals, struct warnings_site_list *out);
// The sites from `first` on stand on an accent fill: their white text is kept (@ref LLP 1116.020
// D7). White on the accent is a filled button's label (Messages' bubble): the accent stays a fill
// in both schemes, and `check` holds the pair to 3:1.
void warnings_on_accent_fill(struct warnings_site_list *sites, size_t first);
// Whether a literal colour (or degenerate `light-dark(white, #fff)`) is white.
bool warnings_white(struct slice c);
// `lower-colour-one-scheme`: a literal colour (a hex, `rgb()`, `hsl()`, a named colour) on a
// colour property of the page, outside `light-dark()` (LLP 1116.002 D1). It stays the same in
// dark mode while the platform's text and controls change: light cards can end up under white
// text. The one authored colour is the accent, a role or one `light-dark()` pair; the rest are
// roles or unsaid. It still fires when the app forces a `color-scheme`, which is the app with no
// dark mode. Artwork (`fill`, `stroke`, anything in an `svg`, a game's picture) is exempt. One
// line a node and property, each short, so every site is named in one run; with more than one, a
// last line says why and what the accent may be.
void warnings_one_scheme(const struct ast_component *root, struct style_decl_list styles, struct fn_decl_list fns, const struct theme_decl *theme, const struct warnings_tokens *tokens, struct lower_error_list *out);
// ---- contract/lower/src/warnings/borders.rs ----------------------------------------------------

void borders_check(struct ast_node_list nodes, struct style_decl_list styles, struct lower_error_list *out);
bool borders_thick(const struct expr *width);
// ---- contract/lower/src/warnings/byte_bound.rs -------------------------------------------------

void byte_bound_check(const struct types_checked *checked, struct lower_error_list *out);
// What `Carried` counts for one UTF-16 unit once `name` changed it: 6 bytes in upper case
// (U+0390), 9 in a canonical form (U+0CCB) and 33 in a compatibility form (U+FDFA). A unit that
// several of these calls change takes at most what the largest of them allows.
struct f64_option byte_bound_growth(struct slice name, const struct expr *form);
// Each state that a text field shows, with the field's literal `maxlength`.
struct slice_f64_map byte_bound_typed(const struct ast_component *root);
// `draft.title` as written.
struct slice_option byte_bound_path(const struct expr *e);
// The states whose text `e` carries, through derives and `let`s.
struct slice_f64_f64_pair_map byte_bound_texts(const struct types_checked *checked, const struct expr *e, struct slice_slice_f64_f64_pair_map_pair_list locals);
// Whether an expression that the app uses escapes text to count its bytes, or names the server's
// answer to an argument out of bounds.
bool byte_bound_counts(const struct types_checked *checked);
// ---- contract/lower/src/warnings/clock.rs ------------------------------------------------------

// One reading less another: a span of time, the same on every launch.
enum : uint8_t { CLOCK_SPAN = 2 };
extern const struct u8_list CLOCK_ALL;
// One kind with another, under `op`: a time with the origin added is the wall-clock time, with a
// span added a later time; a time less a time or an unseen anchor is a span, less a constant, a
// span or the origin still a time; otherwise what either is, a constant only when both are.
uint8_t clock_pair(enum bin_op op, uint8_t x, uint8_t y);
// `op` over every kind `a` may be and every kind `b` may be: monotone, so the names' kinds only
// grow. Either side unresolved, nothing yet.
uint8_t clock_arith(enum bin_op op, uint8_t a, uint8_t b);
// Whether `e` may be a launch-relative time.
bool clock_mark(const struct clock *self, const struct expr *e, struct slice_u8_pair_list locals, uint32_t depth);
// What `e` may be (`pair`). `depth` bounds a `fn`'s expansion.
uint8_t clock_kinds(const struct clock *self, const struct expr *e, struct slice_u8_pair_list locals, uint32_t depth);
void clock_visit_clock_statements(const struct clock *clock, struct stmt_list body, struct slice_u8_pair_list *locals, void (*visit)(void *context, const struct stmt *, struct slice_u8_pair_list), void *context);
// Each statement of `body` with the locals in scope and what `of` says of the value each is bound
// to. Over a branch, a local without a name holds what `of` says of its condition.
void clock_visit_statements_u8(struct stmt_list body, struct slice_u8_pair_list *locals, uint8_t (*of)(void *context, const struct stmt *, struct slice_u8_pair_list), void *of_context, void (*visit)(void *context, const struct stmt *, struct slice_u8_pair_list), void *visit_context);
// Each statement of `body` with the locals in scope and what `of` says of the value each is bound
// to. Over a branch, a local without a name holds what `of` says of its condition.
void clock_visit_statements_slice_f64_f64_pair_map(struct stmt_list body, struct slice_slice_f64_f64_pair_map_pair_list *locals, struct slice_f64_f64_pair_map (*of)(void *context, const struct stmt *, struct slice_slice_f64_f64_pair_map_pair_list), void *of_context, void (*visit)(void *context, const struct stmt *, struct slice_slice_f64_f64_pair_map_pair_list), void *visit_context);
// Each statement of `body` with the locals in scope and what `of` says of the value each is bound
// to. Over a branch, a local without a name holds what `of` says of its condition.
void clock_visit_statements_lower_stale_answer_value(struct stmt_list body, struct slice_lower_stale_answer_value_pair_list *locals, struct lower_stale_answer_value (*of)(void *context, const struct stmt *, struct slice_lower_stale_answer_value_pair_list), void *of_context, void (*visit)(void *context, const struct stmt *, struct slice_lower_stale_answer_value_pair_list), void *visit_context);
// Each statement of `body` with the locals in scope and what `of` says of the value each is bound
// to. Over a branch, a local without a name holds what `of` says of its condition.
void clock_visit_statements_unit(struct stmt_list body, struct slice_list *locals, void (*of)(void *context, const struct stmt *, struct slice_list), void *of_context, void (*visit)(void *context, const struct stmt *, struct slice_list), void *visit_context);
struct u8_list clock_call_argument_kinds(const struct clock_call *self, const struct clock *clock, size_t arity);
// `type-performance-now-persisted`: a value made from `performanceNow()` without `epochAtZero`
// added, given to a source by a `send` or kept in a persisted state (LLP 1116 D6, D5).
// `performanceNow()` counts from 0 at each launch, so a start mark a source keeps reads as a time
// before the next launch began (stopwatch: laps of `0-5:0-41`). A span, one reading less another
// (or less an anchor the compiler cannot see, sample's `transport.anchorAt`), is kept as it is.
void clock_performance_now(const struct ast_component *root, const struct ast_file *file, struct lower_error_list *out);
// ---- contract/lower/src/warnings/container.rs --------------------------------------------------

extern const struct slice_list BOTH;
// A button that is bare: either explicit `appearance="none"`, or styled with any CSS UI 4
// appearance-disabling property (`fields::disables`, matching `buttons.rs`) when not explicitly
// overridden with `appearance="auto"` (`LLP 1261.000`, `P11`).
bool container_bare(struct ast_attr_ref_list rows);
bool container_multicol(struct ast_attr_ref_list rows);
void container_flex_on_block(struct ast_node_list view, struct style_decl_list styles, struct lower_error_list *out);
// `block` is the tag of the block box around `nodes`.
void container_walk(struct ast_node_list nodes, struct style_decl_list styles, struct slice_option block, struct u32_u32_u32_u32_tuple_set *seen, struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map *aligned, struct lower_error_list *out);
bool container_in_flow(struct ast_attr_ref_list rows);
struct lower_error_option container_align_self(const struct ast_attr *row, struct slice parent);
void container_check(struct slice tag, struct ast_attr_ref_list rows, struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
// Whether a block button holds just an icon and a label. Only literal children are read, and an
// icon the author has placed is left alone.
bool container_stacks(struct ast_attr_ref_list button, struct ast_node_list children, struct style_decl_list styles);
void container_stacked(struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
struct slice container_message(struct slice tag, struct slice_option display, struct slice_list named);
// ---- contract/lower/src/warnings/contrast.rs ---------------------------------------------------

// Split `light-dark(L, D)` into its two top-level arguments `(L, D)`.
struct slice_slice_pair_option contrast_split_light_dark(struct slice raw);
// WCAG 2.1 relative luminance for sRGB channels in `0.0..=1.0`.
float contrast_relative_luminance(float r, float g, float b);
// True when `raw` is a degenerate `light-dark(L, D)` whose two sides parse to the exact same
// non-transparent RGBA colour (e.g. `light-dark(#fff, #fff)` or `light-dark(white, #ffffff)`).
bool contrast_same_light_dark(struct slice raw);
// True when `e` is `"AccentColor"` or an opaque `light-dark(L, D)` fill where both `L` and `D`
// achieve >= 3:1 contrast against white (requiring ALL arms of a ternary to qualify, `P13`).
bool contrast_dark_accent_fill(const struct expr *e);
// A conditional label can be white only on the accent side of its own conditional fill. A shared
// identifier proves which arms can pair.
bool contrast_paired_label(const struct expr *foreground, const struct expr *background);
// ---- contract/lower/src/warnings/counts.rs -----------------------------------------------------

// `index + 1` after a capitalised word, `Frame ${index + 1} digits`, is a position.
bool counts_next(const struct expr *e);
// Whether a condition chooses on a count being one: a comparison with 1 (`n == 1`, `n > 1`), or
// `n < 2`, `n >= 2`, through `and`, `or`, `not`.
bool counts_on_one(const struct expr *cond);
// `-n` and `0 - n`, as `same` compares them.
struct expr_list counts_negated(const struct expr *n);
// Visit the branch in which `cond` is `holds`.
void counts_under(struct counts *self, const struct expr *cond, bool holds, void (*visit)(void *context, struct counts *), void *context);
bool counts_number(const struct counts *self, const struct expr *e, const struct types_scope *scope);
void counts_template(struct counts *self, struct template_part_list parts, struct syntax_span span, const struct types_scope *scope);
// Every template in `e`, with what its choices and bindings say.
void counts_expr(struct counts *self, const struct expr *e, const struct types_scope *scope, bool chosen);
void counts_nodes(struct counts *self, struct ast_node_list nodes, const struct types_scope *scope, bool chosen);
void counts_stmts(struct counts *self, struct stmt_list body, const struct types_scope *scope, bool chosen);
// `lower-count-plural`'s sites in the expanded root: its view, derives, states and actions, and
// the file's `fn`s.
struct lower_error_list counts_count_plural(const struct types_checked *checked);
// ---- contract/lower/src/warnings/described.rs --------------------------------------------------

#define DIALOG TEXT("lower-dialog-unnamed")
// What a finding with this id is about: an `image` or a `dialog` that nothing describes. The last
// sentence of its message says what to write.
struct slice_option described_undescribed(struct slice id);
// Whether these findings refuse a program for `target`, or only warn. This is the one place that
// decides. A program compiled for no target is not refused.
bool described_refuses(struct slice_option target);
void described_described_call(struct described_described *self, struct slice_call_pair *body, struct syntax_span span, struct u32_slice_call_pair_shared_pair place);
void described_described_element(struct described_described *self, struct slice_ast_attr_list_syntax_span_triple arg1, const struct call *at, struct u32_slice_call_pair_shared_pair place);
struct lower_error_syntax_span_list_pair_list described_described_findings(struct described_described self, struct instance_list instances);
// The value of an attribute that lowering reads as a constant.
struct expr_option described_constant(struct ast_attr_list attrs, struct slice_list names);
struct bool_option described_hidden(struct ast_attr_list attrs);
struct slice_option described_image(struct slice tag, struct ast_attr_list attrs, const struct call *at);
bool described_dialog(struct slice tag, struct ast_attr_list attrs);
// What the contents of an element inherit from it, with `at` the call inside it.
void names_names_cover(struct names_names *self, const struct ast_node *node, struct call *at);
// ---- contract/lower/src/warnings/first_page.rs -------------------------------------------------

// The fewest rows of a page that stands for a long list.
enum : uint32_t { FIRST_PAGE_LONG = 50 };
void first_page_check(const struct types_checked *checked, struct lower_error_list *out);
// The long list beside an optional `next` in the answer of a declared source.
struct slice_option first_page_paged(const struct ast_file *file, const struct resource_decl *of);
// The fields of `name` that `e` reads, and `None` where it hands the whole answer on.
void first_page_read(const struct expr *e, struct slice name, void (*found)(void *context, struct slice_option), void *context);
// Every expression of a component.
void first_page_exprs(const struct ast_component *root, void (*visit)(void *context, const struct expr *), void *context);
// ---- contract/lower/src/warnings/fixed_beside.rs -----------------------------------------------

// The plain boxes the walk looks inside, down to the scroller.
extern const struct slice_list FIXED_BESIDE_BOXES;
// The tags taken whole as controls (LLP 1131 D1).
extern const struct slice_list FIXED_BESIDE_CONTROLS;
// The route's scroller and the boxes above and below it on the way down, warned. A `header` is
// left to the route's bar and its own warnings.
void fixed_beside(struct slice_ast_attr_list_pair route, struct ast_node_list children, struct style_decl_list styles, struct lower_error_list *out);
// One level on the way down to the scroller: its neighbours there warned, then the box or each
// branch holding it.
void fixed_beside_walk(struct ast_node_list level, struct style_decl_list styles, struct lower_error_list *out);
// Whether a box lays its children side by side: its neighbours then are beside the scroller, not
// over its ends.
bool fixed_beside_across(struct slice tag, struct ast_attr_list attrs);
// Resolve named styles before inline overrides for both rows and columns.
bool fixed_beside_in_flow(struct slice tag, struct ast_attr_list attrs, struct style_decl_list styles);
// Whether a node in the row stands beside the list: an element in flow, or a use. One shown only
// sometimes counts when it is a strip (an index, at most 48 wide): a wide one is often a pane a
// wide window adds.
bool fixed_beside_beside(const struct ast_node *node, bool sometimes, struct style_decl_list styles);
bool fixed_beside_scrolls(struct slice tag, struct ast_attr_list attrs);
// Where a neighbour in flow holds more than controls: its own span, or a repeated one's. None for
// a bar of controls, a box out of flow or hidden, a conditional one (often another route's, or a
// banner that comes and goes) and what the compiler cannot see into.
struct syntax_span_option fixed_beside_fixed(const struct ast_node *node, struct style_decl_list styles);
struct bool_option fixed_beside_all(const struct ast_node *node);
// ---- contract/lower/src/warnings/geometry.rs ---------------------------------------------------

// The geometry reads that take an element's `id` as their first argument.
extern const struct slice_list GEOMETRY_READS;
// Each geometry read or command whose literal id no element of the view has.
void geometry_unnamed(const struct types_checked *checked, struct lower_error_list *out);
struct geometry_ids geometry_ids_of(struct ast_node_list view);
// Whether an element has this id, or may have it.
bool geometry_ids_has(const struct geometry_ids *self, struct slice id);
// ---- contract/lower/src/warnings/header_bar.rs -------------------------------------------------

enum header_bar_part header_bar_part(const struct ast_node *node, struct style_decl_list styles);
bool header_bar_spacer(const struct ast_node *node, struct style_decl_list styles, bool after_heading);
bool header_bar_holds_heading(const struct ast_node *node, struct style_decl_list styles);
bool header_bar_has_style(const struct ast_node *node, struct style_decl_list styles, bool (*test)(const struct ast_attr *));
// An image whose source is a symbol; a computed source may be one: the benefit.
bool header_bar_symbol(const struct ast_node *node);
// No heading, and nothing the bar has no place for: the bar with no title.
bool header_bar_bar_untitled(const struct header_bar_bar *self);
// Whether `header`, which has no heading, is a bar with no title.
bool header_bar_untitled(const struct ast_node *header, struct style_decl_list styles);
// A route's `header` that is not the bar, in `lower-header-no-bar`'s words (LLP 1115.000 D5.2).
#define NOT_THE_BAR TEXT("the header is drawn in the page as written, and the bar has no title: a pushed route's holds the system Back button alone, above the header, and a stack's first route has no bar.")
// The other repairs `lower-header-no-bar` names: a site's header, and the route's own chrome.
#define OR_NO_BAR TEXT("; or, for a site's header, say `appearance=\"none\"` on it; or, if this screen draws its own chrome, say `navigationBar=\"none\"` on the route's element (the one with `navigationKey`, not its line under `routes`)")
// `lower-header-unplaced`: a node in a route's first `header` that the iOS navigation bar does
// not place (LLP 1075.003 §9.10, LLP 1116 D6). The bar takes one heading as its title (with the
// symbol images beside it in its row, `title_row`), the first plain text after it as the subtitle
// (a filled box before it as the avatar), one search field, one tablist, the buttons that press,
// open a popover or a dialog or are disabled, and the readouts (`role="status"`, LLP 1075.003
// §9.15); the rest of the header is hidden with it. With two headings the bar takes nothing and
// the header is shown as written: `lower-header-no-bar`'s (LLP 1116.003 D2.2). With none, the bar
// has no title and takes the header only when it places all of it (`exact_kernel_style::bars`,.
// An `if` or a `match` first among the route's children is read branch by branch: a branch's
// first node is the route's first child while it is taken, and `after` the route's nodes past
// that choice.
void header_bar_route_header(struct ast_node_list children, struct ast_node_ref_list after, struct style_decl_list styles, struct lower_error_list *out);
// The children of `parent`, a header or a box in it, into `bar`.
void header_bar_walk(const struct ast_node *parent, struct header_bar_bar *bar, struct style_decl_list styles);
bool header_bar_has_press(const struct ast_node *node);
// ---- contract/lower/src/warnings/launch.rs -----------------------------------------------------

struct launch_names launch_names_of(const struct ast_component *root, struct fn_decl_list fns);
// Every state a statement list assigns a launch's own value to.
void launch_names_assigns(const struct launch_names *self, struct stmt_list body, struct slice_set *out);
bool launch_names_clock(const struct launch_names *self, const struct expr *e, struct slice_bool_bool_triple_list locals);
// Whether `e` is zero at launch: a literal 0, a state whose initial value is, or a derive that
// is; a product with one; a sum or difference of two.
bool launch_names_zero(const struct launch_names *self, const struct expr *e, struct slice_bool_bool_triple_list locals);
void launch_identity(const struct ast_component *root, const struct ast_file *file, struct lower_error_list *out);
// `lower-keep-gated-by-pending` (LLP 1240.002 D4): a `keep` resource seeds commit 0 on relaunch
// while its background refresh is still `pending(r)` (`current(r) == false`). Checking
// `!pending(r)` (or `r is Ok`, which lowers to `!pending(r) && !failed(r)`) hides the kept answer
// until the network reply arrives.
void launch_keep_gated_by_pending(const struct ast_component *root, struct lower_error_list *out);
// The warning for `r`'s identifying argument `k`, with the declaration it would be. The source
// receives the call's arguments and then the ones after `with`, in order: an argument moved from
// the end of the call keeps its place, one moved from before another changes the source's
// parameters too.
struct slice launch_message(const struct resource_decl *r, struct expr_list identity, size_t k);
// A lifted or hoisted identifier without its inliner suffix (`#hash`, `@Component`).
struct slice launch_authored(struct slice name);
// An argument as written, for the declaration the warning suggests: names, members, literals and
// calls of them; anything else `…`.
struct slice launch_written(const struct expr *e);
// ---- contract/lower/src/warnings/line_height.rs ------------------------------------------------

// The smallest multiplier taken to mean points.
#define IMPLAUSIBLE 4.0
// The warning for each literal `line-height` among `attrs` (an arm of a choice included) that is
// a bare number of `IMPLAUSIBLE` or more.
void line_height_multiplier(struct ast_attr_list attrs, struct lower_error_list *out);
// ---- contract/lower/src/warnings/miswiring.rs --------------------------------------------------

bool miswiring_names_may_match(const struct expr *a, const struct expr *b);
// The name, when it is a literal or a template of holes it can spell.
struct miswiring_name_option miswiring_name_of(const struct expr *e);
// The names a whitespace-separated list attribute holds, split at the whitespace in its written
// text, and whether every one was read: a choice (`c ? "a b" : ""`) holds the names of each arm
// it can read.
struct miswiring_name_list_bool_pair miswiring_name_list(const struct expr *e);
struct slice_option miswiring_name_literal(const struct miswiring_name *self);
// The written text before the first hole (all of a literal).
struct slice miswiring_name_head(const struct miswiring_name *self);
// The written text after the last hole (all of a literal).
struct slice miswiring_name_tail(const struct miswiring_name *self);
// Holes may be empty, but cannot remove or overlap the written text.
bool miswiring_name_can_be(const struct miswiring_name *self, struct slice literal);
// As written: the literal's text, a template's with its holes.
struct slice miswiring_name_shown(const struct miswiring_name *self);
// An expression's spelling, when it is a name, a field of one, a call or a number.
struct slice_option miswiring_spell(const struct expr *e);
const struct ast_attr *miswiring_attr(struct ast_attr_list attrs, struct slice name);
// Every `id` among the elements under `nodes`, with the element it names; `None` when one cannot
// be read (a computed `id`, an unexpanded use): the benefit of the doubt.
bool miswiring_ids(struct ast_node_list nodes, struct miswiring_name_ast_node_ref_pair_list *out);
// Whether the elements under `node` (its own `id` included) hold one called `name`.
struct bool_option miswiring_holds(const struct ast_node *node, const struct miswiring_name *name);
// A name as an author writes it in a message.
struct slice miswiring_written(const struct miswiring_name *name);
// `lower-swipe-wiring` (LLP 1116.010 D5): a row's `scroll swipeContent=… swipeLeading=…
// swipeTrailing=…` whose names do not meet the elements inside it. iOS builds UIKit's swipe
// action from a content element and action buttons that are all descendants of the scroll, the
// actions beside the content and not inside it, and refuses the row at run time otherwise
// (`logs`: `swipeContent on #243 is refused: "delete-1" names no one descendant of it`); the web
// then leaves the button where it sits, in the page. A swipe action named without a
// `swipeContent`, and a `swipeContent` with no action, are refused or ignored the same way.
void miswiring_swipe(struct ast_attr_list attrs, struct ast_node_list children, bool fresh, struct lower_error_list *out);
struct miswiring_key miswiring_key_of(const struct expr *e);
// `lower-navigation-key` (LLP 1116.010 D5): the navigation root's `navigationKey` names the route
// to show, so it has to be a key some route carries while that route is on top. A literal root
// key over routes keyed by their entry's id never names a pushed route: `main
// navigationKey="rooms"` over `navigationKey=`${e.id}`` shows nothing when a row is tapped. A
// root keyed `${top(nav).id}`, a visit's id (`"0"` at the stack's root), never names a route with
// a written key: that route is not the selected one, the stack's root screen has no native bar on
// iOS and `logs` says `navigationKey "0" matches no route`. A root that is a choice (the `rest`
// pattern's, which names "items" while the list is on top) is the benefit.
void miswiring_navigation_keys(struct ast_attr_list root, struct ast_node_list children, struct syntax_span_option declared, bool fresh, struct lower_error_list *out);
// `lower-navigation-split` (LLP 1116.010 D5): `navigationSplit` (a width, or `"none"`) is read
// from the stack's root route, the first route under the navigation root; on the root itself or
// on a box no host reads it, leaving the default 320-point list over a blank detail pane. The
// `"placeholder"` box inside the root route is the word's other form and is left alone.
void miswiring_navigation_split(struct slice tag, struct ast_attr_list attrs, bool keyed, bool is_root, bool fresh, struct lower_error_list *out);
// `lower-image-source` (LLP 1116.010 D5): an `image` whose literal source is one bare word is
// neither a symbol (`symbol:<role>`) nor a file (it has no extension and no path), so nothing is
// drawn: `EmptyState(symbol="sparkles")` leaves a blank where the icon goes.
void miswiring_image_source(const struct expr *positional, bool fresh, struct lower_error_list *out);
// ---- contract/lower/src/warnings/names.rs ------------------------------------------------------

// WAI-ARIA 1.2's widget roles a person acts on (§5.3.2, without `progressbar` and `tabpanel`,
// which take no input): a written one makes any element a control.
extern const struct slice_list WIDGETS;
// The kind of control a `tag` element is, and whether its content names it; `None` for one that
// is no control. A written widget role makes any element one.
struct slice_bool_pair_option names_kind(struct slice tag, struct ast_attr_list attrs);
bool names_classify(struct slice tag, struct ast_attr_list attrs, struct slice_bool_pair *out, struct slice_option *error);
bool names_widget(struct ast_attr_list attrs, struct slice_bool_pair *out, struct slice_option *error);
// The same call in a list below `node`, where `binds` can hold the name of an input.
struct call call_below(const struct call *self, const struct ast_node *node, struct binds binds);
// Whether a value is the empty string, or only white space, as written.
bool call_blank(const struct call *self, const struct expr *value);
// Whether the last written `name` is there and not blank.
bool call_given(const struct call *self, struct ast_attr_list attrs, struct slice name);
// Whether an element names itself.
bool call_own(const struct call *self, struct ast_attr_list attrs);
bool names_hidden(struct ast_attr_list attrs);
// The refusals of V11 over the expanded root and the calls left in it, once for each place an
// element is written, whichever use of it draws it so: a control with no name
// (`lower-control-unnamed`), one that shows only an image with no name
// (`lower-control-image-unnamed`), and `press` on an element that is no control
// (`lower-press-not-control`). Each names the edit. With them, the images and dialogs that
// nothing describes (`super::described`).
struct lower_error_list_lower_error_syntax_span_list_pair_list_pair names_refusals(const struct ast_file *file, const struct expanded *expanded);
struct names_names names_names_read(const struct ast_file *file, const struct expanded *expanded);
void names_names_walk(struct names_names *self, struct ast_node_list nodes, const struct call *at, struct u32_slice_call_pair_shared_pair place);
// The component that `node` calls, what the call decides there and the children it passes. The
// type pass keeps only calls of components without a computed attribute, a role or a default, so
// their bodies read here as they do expanded.
struct ast_component_ref_call_ast_node_list_triple_option names_names_call(struct names_names *self, const struct ast_node *node, const struct call *at);
// What the children of a call give as content, read once however deep the calls nest.
struct names_unnamed_option names_names_fill(struct names_names *self, struct ast_node_list nodes, const struct call *at);
// Why `nodes` give no name as content, or `None` when one of them does. An `if`, `for` or `match`
// gives what its best arm does; a slot and an element this walk does not know are given the
// benefit of the doubt.
struct names_unnamed_option names_names_content(struct names_names *self, struct ast_node_list nodes, bool in_svg, const struct call *at);
struct names_unnamed_option names_names_gives(struct names_names *self, const struct ast_node *node, bool in_svg, const struct call *at);
// The refusal for a `tag` element that is a control with no name.
struct slice_slice_pair_option names_names_unnamed(struct names_names *self, struct slice_bool_pair kind, struct expr_list positional, struct ast_attr_list attrs, struct ast_node_list children, const struct call *at);
// ---- contract/lower/src/warnings/navigation_back.rs --------------------------------------------

void navigation_back_unnamed(const struct types_checked *checked, struct lower_error_list *out);
// ---- contract/lower/src/warnings/nested_header.rs ----------------------------------------------

// The boxes a route's first child may be on the way down to its header: plain layout boxes. A
// `section` is left out (a grouped list's section opens with its own `header`), and so is a
// scroller, a list and anything else that gives its first child a meaning of its own.
extern const struct slice_list WRAPPERS;
// The `header` at the end of the route's chain of first children, past at least one box, with the
// tag of the box that is the route's first child. An `if`, `match`, `for`, use or slot on the way
// is given the benefit.
void nested_header(struct ast_node_list children, struct lower_error_list *out);
bool nested_header_hidden(struct ast_attr_list attrs);
// A header hidden, or drawing itself (`appearance="none"`, LLP 1075.003 §9.10, as a site's does;
// a computed one has the benefit): iOS makes no bar of it, not even a pushed route's system Back
// alone, so it hides nothing.
bool nested_header_no_bar(struct ast_attr_list attrs);
// ---- contract/lower/src/warnings/own_list.rs ---------------------------------------------------

// The longest list whose rows can each walk it within 65,536 steps in all.
enum : uint32_t { SHORT = 256 };
// How deep a `fn` calling a `fn` is followed to a walk of its parameter.
enum : size_t { OWN_LIST_DEPTH = 4 };
// Argument positions walked by this call. A short call chain can reach a walk past a longer
// chain's limit, so key by function and remaining depth.
struct size_list own_list_own_receivers(struct own_list_own *self, struct slice name, size_t depth);
bool own_list_own_walks(struct own_list_own *self, const struct expr *e, struct slice param, size_t depth);
void own_list_own_expr(struct own_list_own *self, const struct expr *e, struct slice_slice_pair_list rows);
void own_list_own_nodes(struct own_list_own *self, struct ast_node_list nodes, const struct types_scope *scope, struct slice_slice_pair_list rows);
// `rows` less the lists a name in `binds` now shadows.
struct slice_slice_pair_list own_list_without(struct slice_slice_pair_list rows, struct slice_list binds);
// `lower-row-own-list`'s sites in the expanded root's view.
struct lower_error_list own_list(const struct types_checked *checked);
// ---- contract/lower/src/warnings/parts.rs ------------------------------------------------------

// The most characters the circle holds across its 68 points.
enum : size_t { PARTS_HOLDS = 7 };
// The part's props, in the order it declares them: a component of this name that takes others is
// the author's own, and is not judged.
extern const struct slice_list PROPS;
// Every `RoundButton` call whose literal label has more characters than the circle holds.
struct lower_error_list parts_round_button_label(const struct types_checked *checked);
// Every `EmptyState` call written inside a `list` of the same component.
struct lower_error_list parts_empty_state_in_list(const struct types_checked *checked);
// @ref LLP 1116.021 D7 — `lower-summary-card-in-list`: a `SummaryCard` written in a grouped
// list's section that has its card, which draws it as a grey card inside a white cell, its edge
// on the cell's. A card-less first section (`background-color="transparent"`) is the place the
// one-screen pattern gives it. Read as `empty_state_in_list` reads its part.
struct lower_error_list parts_summary_card_in_list(const struct types_checked *checked);
// ---- contract/lower/src/warnings/plain_field.rs ------------------------------------------------

void plain_field_check(const struct ast_component *root, struct style_decl_list styles, struct lower_error_list *out);
void plain_field_walk(struct ast_node_list nodes, struct plain_field_around around, struct ast_component_ref_style_decl_list_pair app, struct lower_error_list *out);
// A line drawn next to a field, or next to an element that holds one.
bool plain_field_line(const struct ast_node *node, struct style_decl_list styles);
bool plain_field_blank(struct ast_attr_list attrs, const struct lower_control_roles_rows *rows, const struct ast_component *root);
bool plain_field_is(struct ast_attr_list attrs, struct slice name, struct slice value);
// Whether a statement can give `state` a text other than `""`.
bool plain_field_fills(struct stmt_list body, struct slice state);
// Whether an attribute can draw a background, border or shadow. A width, colour or radius alone
// draws none, as in CSS.
bool plain_field_paints(const struct ast_attr *a);
struct lower_error plain_field_warning(struct slice tag, struct ast_attr_list attrs, struct syntax_span span);
// ---- contract/lower/src/warnings/required_header.rs --------------------------------------------

struct lower_error_list required_header_refusals(struct ast_node_list view, const struct ast_file *file);
struct asks_option required_header_asks(const struct ast_node *node, struct style_decl_list styles);
bool required_header_has_role(struct ast_node_list nodes, struct style_decl_list styles);
// Whether `outlet` made the loop of this name. Expansion can number the name.
bool required_header_outlet(struct slice var);
bool required_header_any(struct ast_node_list nodes, bool (*test)(void *context, const struct ast_node *), void *context);
// `route` is the route around `nodes`, or why there is none.
void required_header_check_walk(struct required_header_check *self, struct ast_node_list nodes, const struct nav_place *place, enum spot spot, struct ast_attr_list_ast_node_list_pair_slice_result route);
bool required_header_bar(const struct ast_node *header, struct ast_attr_list attrs, struct ast_node_list children, struct ast_attr_list_ast_node_list_pair_slice_result route, struct style_decl_list styles, struct syntax_span_slice_pair *error);
// The first node that a screen draws, inside blocks such as `let` that only name something.
const struct ast_node *required_header_first(struct ast_node_list nodes);
// Whether the route starts with `header`, or with a choice that can start with it.
bool required_header_opens(struct ast_node_list nodes, const struct ast_node *header);
// ---- contract/lower/src/warnings/roles.rs ------------------------------------------------------

void roles_elements(struct ast_node_list nodes, void (*visit)(void *context, struct ast_attr_list, struct ast_node_list, struct syntax_span), void *context);
struct controlled roles_controlled(struct ast_node_list view);
// The ids a written `aria-controls` can name: the string literals it can evaluate to, through
// `?:`, `match` and `let` (as `crate::roles` reads a computed role), each an ARIA id list.
void warnings_roles_results(const struct expr *value, struct slice_list *out);
// An expression without its source positions, to compare with another.
struct expr roles_unplaced(const struct expr *value);
// Whether `nodes` hold a `key` or `keycapture` handler, through `if`, `for` and `match`. The
// check runs on the expanded root, where a use and a slot's fill are already inlined; one met
// unexpanded is given the benefit of the doubt, as what it holds may handle the keys.
bool roles_keyed(struct ast_node_list nodes);
// Whether the app leaves the keys of a composite widget to Exact (LLP 1166.000 D5). A group
// another element names is a field's popup, whose keys the field handles: its literal `id` is
// among the ids an `aria-controls` can evaluate to, or its computed `id` is written as some
// `aria-controls` is.
bool roles_unkeyed(struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, const struct controlled *controlled);
// Composite widget roles whose keyboard behavior an author must supply. The generated table
// removes roles with built-in keys: the kernel matches its rows to the written role exactly, as
// the web host's `[role="tablist"]` selectors do, so `role="Tablist"` or a fallback list gets no
// keys and is warned of.
struct lower_error_option roles_keys(struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, const struct controlled *controlled);
// A toolbar or a grid without keys of its own, for a target that supplies none. UIKit refuses
// both roles itself.
struct lower_error_list roles_unsupplied(struct ast_node_list view, struct slice_option target);
// What a `tag` element says of itself as a button: holding another.
struct lower_error_option roles_button(struct slice tag, struct ast_node_list children);
// `lower-dialog-role`: `role="dialog"` or `role="alertdialog"` on an element that is not a
// `dialog` (LLP 1116.004 D4). The role is a label: the box is drawn as written, with no Escape,
// no focus kept inside and no iOS sheet (`column role="dialog" aria-modal=true`). A popover
// (light dismiss and Escape; with `alertdialog`, the native confirmation) and a route the router
// presents (`navigationPresentation`) are dialogs already; a computed role is the benefit of the
// doubt.
struct lower_error_option roles_dialog_role(struct slice tag, struct ast_attr_list attrs, struct syntax_span span);
// `lower-level-without-heading`: an `aria-level` on an element that writes no `role` (LLP
// 1115.000 D12.5). A level alone is not a heading: no host tells assistive technology it is one
// (`Props::heading`), lowering gives it no heading style (`heading_style` reads the role), and
// the iOS navigation bar does not take it for the route's title, so a header written `text
// "Inbox" aria-level=1` is body text under an untitled bar. `treeitem`, `row` and `listitem` take
// a level of their own, so any written role is left alone; a computed one is the benefit of the
// doubt.
struct lower_error_option roles_level_without_heading(struct slice tag, struct ast_attr_list attrs);
// ---- contract/lower/src/warnings/root_replace.rs -----------------------------------------------

struct lower_error_list root_replace_router(const struct types_checked *checked);
// Recognize a test of the top route or the current entry of a stack loop.
struct slice_option root_replace_route_named(const struct expr *cond, struct slice slot, struct slice_option entry);
struct lower_error_list root_replace(const struct types_checked *checked);
// The verb, `go` or `push`, that surely made a router value: a choice's only when every arm's is.
struct slice_option root_replace_pushes(const struct expr *e, struct slice_slice_option_pair_list scope);
// Each `select` in `e` of a router a `go` or `push` made.
void root_replace_selects(const struct expr *e, struct slice nav, struct slice_slice_option_pair_list *scope, struct lower_error_list *out);
// The navigation root, a top-level element keyed `${top(nav).id}` that nothing hides, with its
// children.
struct ast_attr_list_ast_node_list_pair_option root_replace_app_navigation_root(const struct root_replace_app *self);
// Whether nothing moves the router by itself before the first press: every action a task, a
// mutation's `then`, a sequence's `ended` or an element's handler other than a `press` runs (the
// navigation root's `navigate` hears links and the world outside) writes the router only with a
// `replace` refused while the launched route is alone, or a `back`.
bool root_replace_app_still_at_launch(const struct root_replace_app *self, struct ast_attr_list navigation);
bool root_replace_app_is_slot(const struct root_replace_app *self, const struct expr *e);
// Whether an expression names one of the root's actions.
bool root_replace_app_names_action(const struct root_replace_app *self, const struct expr *e);
// The `press` handlers of the launched route's buttons, among the navigation root's children.
void root_replace_app_routes(const struct root_replace_app *self, struct ast_node_list nodes, struct expr_ref_list *out);
// The launched route among a stack visit's choices of route by name, keyed by the visit's id.
void root_replace_app_choices(const struct root_replace_app *self, struct ast_node_list nodes, struct slice entry, struct expr_ref_list *out);
// The `press` of each `button` reached through elements only, none of which may hide it or name
// another action.
void root_replace_app_buttons(const struct root_replace_app *self, struct ast_node_list nodes, struct expr_ref_list *out);
// Whether anything under the nodes names an action, or is not an element.
bool root_replace_app_acts(const struct root_replace_app *self, struct ast_node_list nodes);
// The route a location names when it is not the launched one, for a literal or a `path()` of
// literals.
struct slice_option root_replace_app_elsewhere(const struct root_replace_app *self, const struct expr *location);
// The route a pressed action's `replace` names, and where, when the router refuses it while the
// launched route is alone.
struct slice_syntax_span_pair_option root_replace_app_refused(const struct root_replace_app *self, const struct expr *handler);
struct slice root_replace_app_message(const struct root_replace_app *self, struct slice to);
// Whether an element may be hidden or not pressable.
bool root_replace_hidden(struct slice tag, struct ast_attr_list attrs);
// Whether an element is a link, which a click follows.
bool root_replace_link(struct slice tag, struct ast_attr_list attrs);
// Every attribute value in the view that may run an action by itself: every one but a `press`,
// which a native view may send by itself too.
void root_replace_handlers(struct ast_node_list nodes, struct expr_ref_list *out);
// An action's statements, through branches and inlined calls.
void root_replace_every(struct stmt_list body, struct stmt_ref_list *out);
// Whether an expression names, or calls, a name `is` accepts.
bool root_replace_mentions(const struct expr *e, bool (*is)(void *context, struct slice), void *context);
// Every name an expression names or calls, at any depth: the names `mentions` can accept.
void root_replace_names(const struct expr *e, struct slice_set *out);
// A value written out, which evaluates without reading or refusing.
bool root_replace_literal(const struct expr *e);
// ---- contract/lower/src/warnings/routeless_header.rs -------------------------------------------

void routeless_header_check(const struct types_checked *checked, struct lower_error_list *out);
bool routeless_header_none_or_computed(struct ast_attr_ref_list rows, struct slice name);
struct size_option routeless_header_headings(struct ast_node_list nodes, struct style_decl_list styles);
// ---- contract/lower/src/warnings/rows.rs -------------------------------------------------------

// The roster's list work that walks its receiver.
extern const struct slice_list WALKS;
// The steps of an update that take about 7 ms, half a frame, on the Mac of the measurement.
enum : uint64_t { FEW = 65536 };
// `data.users`, `favorites`: the receiver as written, when it is a name or a field of one, with
// the name it starts from.
struct slice_slice_pair_option rows_path(const struct expr *e);
// Whether `root` names the app's data: a state, derive, resource or prop, not a row, a binding or
// a parameter.
bool rows_data(struct slice root, const struct types_scope *scope);
// The item type of the list `e`, and its maximum length.
struct types_ty_u64_option_pair_option rows_list(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes);
// `most` is the maximum length of `inner`.
void lower_rows_rows_warn(struct lower_rows_rows *self, struct slice outer, struct slice inner, struct slice how, struct u64_option most, struct syntax_span span);
// The other data lists `e` walks in a row of `outer`.
void lower_rows_rows_expr(struct lower_rows_rows *self, const struct expr *e, const struct types_scope *scope, struct slice outer);
// `outer` is the data list the innermost enclosing row iterates, if any.
void lower_rows_rows_nodes(struct lower_rows_rows *self, struct ast_node_list nodes, const struct types_scope *scope, struct slice_option outer);
// `lower-row-lookup`'s sites in the expanded root's view, then `lower-row-own-list`'s and
// `lower-key-position`'s (`key_position`).
struct lower_error_list rows_row_lookup(const struct types_checked *checked);
// Whether `e` reads `name` where it is not rebound (an arrow's parameter, a `let`, a `match` arm
// shadow it).
bool rows_reads(const struct expr *e, struct slice name);
// `lower-key-position` (LLP 1142 D6, as LLP 1156.005 D2 narrows it): a `for` whose `key=` reads
// its position variable, over rows that hold something (`holds`). After an insertion or a removal
// before them, rows keep a key that now names another record: what an instance holds goes with
// the position, not the record. A row that holds nothing (a waveform's bars, text over plain
// values) has nothing to follow, and its position may be all the identity its items have.
struct lower_error_list rows_key_position(const struct types_checked *checked);
// Elements that keep nothing of their own: layout, text, images, vector drawing. Every other tag
// holds.
extern const struct slice_list ROWS_PLAIN;
struct rows_held rows_held_new(const struct types_checked *checked);
// Whether any of `nodes` holds something.
bool rows_held_holds(const struct rows_held *self, struct ast_node_list nodes);
// `class=Name`, `class=none`, or a nested ternary naming a style that holds.
bool rows_held_class_holds(const struct rows_held *self, const struct expr *value);
void rows_held_walk(const struct rows_held *self, struct ast_node_list nodes, struct lower_error_list *out);
// ---- contract/lower/src/warnings/saved_size.rs -------------------------------------------------

// The most JSON that a device saves of one state (`exact_plan_observe::PERSIST_LIMIT`).
extern const double SAVED_SIZE_LIMIT;
// The characters of a text of unknown length, a little less than a UUID has.
#define SAVED_SIZE_TEXT 32.0
void saved_size_check(const struct types_checked *checked, struct lower_error_list *out);
// About the JSON of the longest value of `ty`, or `None` where a list of records has no maximum.
struct f64_option saved_size_size(const struct types_ty *ty, const struct types_shapes *shapes);
// ---- contract/lower/src/warnings/screens.rs ----------------------------------------------------

// The tags that are controls a person operates.
extern const struct slice_list SCREENS_CONTROLS;
// Every warning: at most one a swap, and none inside one that warned.
struct lower_error_list screens_screen_by_state(const struct types_checked *checked);
struct screens_app screens_app_new(const struct ast_component *root, const struct ast_file *file);
// The root's names an expression reads, through derives.
struct screens_reads screens_app_reads(const struct screens_app *self, const struct expr *e);
// Whether `e` reads the declared router slot exclusively through `.name` (never `.id`, which is
// visit identity and can differ at the same URL).
bool screens_app_router_name_only(const struct screens_app *self, const struct expr *e, struct slice router);
// The states the action a `press` names assigns.
struct slice_set screens_app_assigns(const struct screens_app *self, const struct expr *handler);
// Looks for swaps in `nodes`, outside every row, control, tab panel, dialog and popover, and
// inside a route's screens: `routed` is inside a loop over the router's stacks, whose tab panels
// are routes'.
void screens_app_walk(const struct screens_app *self, struct ast_node_list nodes, bool routed, struct lower_error_list *out);
// The page a condition names, `page == "detail"` on a state of the root, alone or among
// `and`/`or` terms: the state, the page and the comparison.
struct slice_slice_expr_ref_triple_option screens_app_page_test(const struct screens_app *self, const struct expr *e);
struct expr_ref_expr_ref_pair_option screens_app_complementary(const struct screens_app *self, const struct expr *a, const struct expr *b);
// Whether a choice between `arms` swaps the page's screens: two arms or more are screens, keyed
// on states a press inside one moves.
bool screens_app_swaps(const struct screens_app *self, struct expr_ref_ast_node_list_pair_list arms);
// A screen's heading (a `text role="heading"` or with `aria-level`) and its controls, outside
// dialogs, popovers and what never shows. A heading inside a control is the control's.
void screens_look(struct ast_node_list nodes, struct screens_seen *seen);
// The authored `if` or `match` at `span`.
const struct ast_node *screens_authored(struct ast_node_list nodes, struct syntax_span span);
// Whether `nodes` place their component's slot.
bool screens_places_children(struct ast_node_list nodes);
// The `press` and `submit` handlers in `nodes`, outside dialogs and popovers.
void screens_pressed(struct ast_node_list nodes, struct expr_ref_list *out);
// Whether a `for` walks the router's screens: `stack(nav)`, a tab's `t.stack` or the tabs,
// `nav.tabs`.
bool screens_route_stack(const struct expr *list);
struct expr_ref_ast_node_list_pair_option screens_single_when(const struct ast_node *node);
// Compare simple predicates without their source spans. Unrecognised forms stay quiet; this does
// not try to prove arbitrary expressions equivalent.
bool screens_same(const struct expr *a, const struct expr *b);
// The arms of an `if`, each with its condition (an `else if` chain flattened; with no last `else`
// it chooses among its arms only), or of a `match`, keyed on its subject.
struct expr_ref_ast_node_list_pair_list screens_choice(const struct ast_node *node);
// Every state a statement list assigns, through branches and calls.
void screens_assigned(struct stmt_list body, struct slice_set *out);
// Every name an expression reads (a `fn`'s body reads only its parameters, so a call reads its
// arguments).
void screens_idents(const struct expr *e, struct slice_list *out);
// ---- contract/lower/src/warnings/scroll_bound.rs -----------------------------------------------

// What the walk knows of nothing: a use, a slot, a class it cannot read.
struct scroll_bound_parent scroll_bound_parent_unknown(void);
// `lower-scroll-grows` and `lower-view-no-height` over the whole view.
void scroll_bound_scroll_grows(struct ast_node_list view, struct style_decl_list styles, struct lower_error_list *out);
void scroll_bound_walk(struct ast_node_list nodes, const struct scroll_bound_parent *parent, struct style_decl_list styles, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
// A length as written: a number is pixels; the viewport's units are definite as pixels are.
enum scroll_bound_size scroll_bound_size_of(const struct expr *value);
enum scroll_bound_size scroll_bound_size(struct ast_attr_ref_list rows, struct slice name);
// Whether the element's height is certainly definite. `zero_min` says its minimum height is not
// its content's (written, or it scrolls). `route` says the element is a route whose containing
// block the host gives (`Some`), and whether that block is definite.
bool scroll_bound_definite(struct ast_attr_ref_list rows, const struct scroll_bound_parent *parent, const struct flex *flex, bool zero_min, struct bool_option route);
// Whether a maximum caps the element's height.
bool scroll_bound_capped(struct ast_attr_ref_list rows, const struct scroll_bound_parent *parent);
// Whether the element is the containing block of its absolutely positioned children by its own
// `position`.
bool scroll_bound_positions(struct ast_attr_ref_list rows);
// The literal text of the last row named `name`: `Some(None)` when it is not written, `None` when
// it is computed.
struct slice_option_option scroll_bound_word(struct ast_attr_ref_list rows, struct slice name);
// Whether the element scrolls on y: `Some(true)` certainly, `Some(false)` certainly not (no
// `overflow` row of any kind), `None` unknown.
struct bool_option scroll_bound_scroll_container(struct slice tag, struct ast_attr_ref_list rows);
// Whether the element is certainly a plain box laid out as a flex column.
bool scroll_bound_flex_column(struct slice tag, struct ast_attr_ref_list rows);
// Whether a wrapper's content height is certainly its own min-content height: a box in flow that
// writes nothing that bounds it.
bool scroll_bound_passes_content(struct ast_attr_ref_list rows);
// Automatic and intrinsic minima follow the wrapper's content. A computed minimum leaves that
// dependency unknown.
struct bool_option scroll_bound_min_height(struct ast_attr_ref_list rows);
// Whether a scroller grows into its parent's free space from a basis that is its content (`auto`,
// `content`, or a percentage of a height its parent does not have), shrinks from it (a scroller
// that cannot is content-tall whatever its wrapper's minimum), and has nothing else bounding its
// height.
bool scroll_bound_grows_unbounded(struct ast_attr_ref_list rows);
// A flex item's factors from its `flex`, `flex-grow`, `flex-shrink` and `flex-basis`, in the
// order written.
struct flex scroll_bound_flex_of(struct ast_attr_ref_list rows);
// Whether its last `flex` grows from a percentage, as `flex=1` does.
bool scroll_bound_fills(struct ast_attr_ref_list rows);
void scroll_bound_no_height(struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
void scroll_bound_flag(struct syntax_span_slice_pair arg0, struct syntax_span_slice_pair arg1, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
// ---- contract/lower/src/warnings/shared_then.rs ------------------------------------------------

void shared_then_check(const struct types_checked *checked, struct lower_error_list *out);
// Each `if` that every run of `body` reaches with the ones in its `elif`s, and what follows when
// the condition is false.
struct expr_ref_stmt_list_stmt_list_triple_list shared_then_branches(struct stmt_list body);
// The one mutation whose answer decides `cond`, also through derives. `pending(m)` and
// `failed(m)` change with each send.
struct slice_option shared_then_answer(const struct ast_component *root, const struct expr *cond);
// What expansion adds to the names of one use of a component.
struct slice shared_then_instance(struct slice name);
bool shared_then_any(struct stmt_list body, bool (*is)(void *context, const struct stmt *), void *context);
// ---- contract/lower/src/warnings/signed_out_answer.rs ------------------------------------------

void signed_out_answer_check(const struct types_checked *checked, struct lower_error_list *out);
// The parts of `state` that `value` sets to nothing, each with how nothing is written.
void signed_out_answer_cleared(struct slice state, const struct expr *value, struct slice_slice_pair_list *sets);
// Whether `e` reads `state` or a record around it, also through derives, each of which is `seen`
// once.
bool signed_out_answer_reads(const struct expr *e, struct slice state, struct slice_expr_ref_map derives, struct slice_set *seen);
// ---- contract/lower/src/warnings/sounds.rs -----------------------------------------------------

// Every WAV path the file writes or builds that no declared sound can be.
void warnings_sounds_undeclared(const struct types_checked *checked, struct lower_error_list *out);
// Each value `body` assigns to one of `names`, through `if`, `match` and a call's `then`.
void sounds_assigned(struct stmt_list body, struct slice_set names, struct expr_ref_set *out);
// The warning for `e` when it is a WAV path no declared sound can be.
struct lower_error_option sounds_path(const struct expr *e, struct slice_list declared, struct expr_ref_set *joined);
// The pieces of a template or a concatenation, left to right, adjacent texts and holes merged: a
// literal or a template's text is fixed, any other operand or interpolation a hole. Each operand
// of a `+` is marked `joined`, so it is not read again alone.
void sounds_built(const struct expr *e, struct sounds_piece_list *out, struct expr_ref_set *joined);
// `piece` after `out`'s last, merged with it when both are text or both holes.
void sounds_push(struct sounds_piece_list *out, struct sounds_piece piece);
bool sounds_wav(struct slice text);
// Whether some filling of the holes makes `path`: each fixed piece in order, the first at its
// start when no hole leads, the last at its end. The pieces alternate, as `push` keeps them.
bool sounds_fits(struct sounds_piece_list pieces, struct slice path);
// ---- contract/lower/src/warnings/stale_answer.rs -----------------------------------------------

enum : uint8_t { STALE_ANSWER_PENDING = 1 };
enum : uint8_t { CURRENT = 3 };
void stale_answer_check(const struct types_checked *checked, struct lower_error_list *out);
// What a person changes from one value to the next: the route, and each state that a handler
// assigns more than a constant.
struct slice_set stale_answer_picked(const struct ast_component *root, const struct ast_file *file);
// The action a handler names.
struct slice_option stale_answer_called(const struct expr *handler);
const struct expr *stale_answer_attr(struct ast_attr_list attrs, struct slice name);
const struct lower_stale_answer_value *stale_answer_local(struct slice_lower_stale_answer_value_pair_list scope, struct slice name);
// The scope under a condition with these tests.
struct slice_lower_stale_answer_value_pair_list stale_answer_under(struct slice_lower_stale_answer_value_pair_list scope, uint8_t tests);
uint8_t stale_answer_around(struct slice_lower_stale_answer_value_pair_list scope);
struct slice_set stale_answer_idents(const struct expr *e);
// `e` and each derive it reads, once.
struct expr_ref_list stale_answer_answer_reach(struct stale_answer_answer *self, const struct expr *e);
// What `e` reads through derives and locals: states, resources and names bound inside. A drawn
// row says nothing about its list.
struct slice_set stale_answer_answer_names(struct stale_answer_answer *self, const struct expr *e, struct slice_lower_stale_answer_value_pair_list scope);
bool stale_answer_answer_is(struct stale_answer_answer *self, const struct expr *e);
// Every test of the answer in `e`, through derives and locals.
uint8_t stale_answer_answer_tests(struct stale_answer_answer *self, const struct expr *e, struct slice_lower_stale_answer_value_pair_list scope);
// An untested read whose data `e` passes on. One that only decides, as in a comparison, passes
// nothing on.
struct syntax_span_slice_bool_triple_option stale_answer_answer_read(struct stale_answer_answer *self, const struct expr *e, struct slice_lower_stale_answer_value_pair_list scope);
struct lower_stale_answer_value stale_answer_answer_value(struct stale_answer_answer *self, const struct expr *e, struct slice_lower_stale_answer_value_pair_list scope);
// The subject of a `match` with arms, which tests the answer when it is the answer's.
struct lower_stale_answer_value stale_answer_answer_matched(struct stale_answer_answer *self, const struct expr *e, struct outcome_subject *of, struct slice_lower_stale_answer_value_pair_list scope);
// The action that a handler's `name` starts, also through a prop.
struct slice stale_answer_answer_started(struct stale_answer_answer *self, struct slice name, struct slice_lower_stale_answer_value_pair_list scope);
// Whether what `values` read changes with the question, and not only with its answer.
bool stale_answer_answer_turned(struct stale_answer_answer *self, struct expr_list values, struct slice_lower_stale_answer_value_pair_list scope);
void stale_answer_answer_body(struct stale_answer_answer *self, struct slice action, struct slice_lower_stale_answer_value_pair_list scope, void (*visit)(void *context, const struct stmt *, struct slice_lower_stale_answer_value_pair_list), void *context);
struct slice stale_answer_answer_current(struct stale_answer_answer *self);
// Another request that is asked with the answer.
void stale_answer_answer_request(struct stale_answer_answer *self, const struct resource_decl *r, struct u8_syntax_span_slice_triple_list *found);
// The editable fields that show the answer, and what starts each action.
void stale_answer_answer_view(struct stale_answer_answer *self, struct ast_node_list nodes, struct slice_lower_stale_answer_value_pair_list *scope, struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair *out);
void stale_answer_answer_field(struct stale_answer_answer *self, struct slice tag, struct ast_attr_list attrs, struct slice_lower_stale_answer_value_pair_list scope, struct u8_syntax_span_slice_triple_list *found);
// What `task` starts. A key that reads the answer runs it again for the new one.
struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option stale_answer_answer_task(struct stale_answer_answer *self, const struct task *task);
// What an action writes or sends. A press sends what is on the screen, so only what goes out
// beside the new question is wrong. A task acts on whatever is there.
void stale_answer_answer_action(struct stale_answer_answer *self, const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *arg1, struct u8_syntax_span_slice_triple_list *found);
// ---- contract/lower/src/warnings/states.rs -----------------------------------------------------

// What each state reads.
extern const struct slice_slice_list_pair_list STATES_READS;
// Whether the attribute `name` is written as the text `value`.
bool states_says(struct ast_attr_list attrs, struct slice name, struct slice value);
// What the children of an element have around them. A native button's press restyles no child,
// and nothing inside a paragraph or an `svg` can be named.
struct slice_u32_u32_triple_option states_around(struct slice_u32_u32_triple_option outer, struct slice tag, struct ast_attr_list attrs, struct u32_u32_pair arg3);
// Where the rows of a dead `:active` part show, if the press is on an element around the node
// that can name it: one written in the same component. A `#name:` block takes only literal rows,
// and no other name.
struct slice_option states_remedy(struct slice_u32_u32_triple_option pressed, struct slice tag, struct ast_attr_list attrs, uint32_t instance);
// Every node's own state part that its node never meets.
void states_dead(const struct types_checked *checked, struct lower_error_list *out);
bool states_pending(const struct types_checked *checked, struct ast_attr_list attrs);
// ---- contract/lower/src/warnings/svg.rs --------------------------------------------------------

void svg_use_foreign_object(struct ast_node_list view, struct lower_error_list *out);
// Record whether each target contains a foreignObject in one tree walk. References inside a
// target are not followed.
bool references_collect(struct references *self, struct ast_node_list nodes, bool svg, bool conditional);
// ---- contract/lower/src/warnings/tabs.rs -------------------------------------------------------

// `lower-single-tab`: a root tab bar (a `role="tablist"` whose tabs name their panels with
// `aria-controls`) with fewer than two tabs (LLP 1116 D6): a bar of one tab under a single screen
// offers no navigation.
void tabs_single_tab(const struct ast_node *tablist, struct lower_error_list *out);
// @ref LLP 1141.002 D1 — a root tablist's search tab: the first tab whose `rel` holds `search`.
// `lower-search-tab-second`: another one is an ordinary tab on every host.
// `lower-search-tab-last`: iOS 26 draws the search tab at the trailing end, so the hosts that
// keep the author's order agree with it only when it is written last.
void tabs_search_tab(const struct ast_node *tablist, struct lower_error_list *out);
// `lower-row-above-tabs`: a box between the pages and a tab bar that iOS draws. UIKit's tab bar
// controller fills the screen, so it covers the box, whose space stays empty.
void tabs_above_tabs(struct ast_node_list level, struct style_decl_list styles, struct lower_error_list *out);
struct ast_attr_list_option tabs_attrs(const struct ast_node *node);
bool tabs_any(const struct ast_node *node, bool (*test)(void *context, const struct ast_node *), void *context);
// ---- contract/lower/src/warnings/text_styles.rs ------------------------------------------------

void lower_lowerer_record_text_style(struct lower_lowerer *self, struct slice tag, struct bool_option native, struct ast_attr_list expanded, struct syntax_span span, uint32_t instance);
// ---- contract/lower/src/warnings/title.rs ------------------------------------------------------

// A `text` heading's words, from its first positional argument.
struct says_option title_says(const struct ast_node *node);
// A heading is a `text` whose role says so; an `aria-level` alone is not one (LLP 1115.000 D12.5,
// `lower-level-without-heading`).
bool title_heading(struct slice tag, struct ast_attr_list attrs);
// A heading of `nodes` that says the title and is the first heading the page shows under the bar.
// Past one that is always shown before it, or inside a `section`, it is a section's own name, not
// the screen's. An `if`, `for` or `match` may show nothing, so a heading under one is passed only
// within it. What the page never shows with the bar is skipped: a hidden node, a popover or
// dialog (over the page when opened) and another route. Under a `for` or `match`, a bound
// expression may name another value: the benefit of the doubt.
void title_walk_walk(struct title_walk *self, struct ast_node_list nodes, bool bound, bool section, bool *passed);
// `lower-title-twice`: `title` is the heading of a route's `header` that is its iOS bar (one
// heading, by `route_header`'s rule), `content` the route's nodes after that header.
void title_twice(const struct ast_node *title, struct ast_node_ref_list content, struct lower_error_list *out);
// ---- contract/lower/src/warnings/transform.rs --------------------------------------------------

bool repetition_multiple(const struct repetition *self);
void transform_owners(const struct types_checked *checked, struct lower_error_list *out);
void transform_walk_nodes(struct transform_walk *self, struct ast_node_list nodes);
void transform_walk_arm(struct transform_walk *self, uint32_t tag, bool arm, struct ast_node_list nodes, bool exclusive, struct transform_test_expr_ref_pair_option guard);
bool transform_walk_multiple(const struct transform_walk *self, uint32_t tag);
struct slice transform_walk_bind(struct transform_walk *self, struct slice name, uint32_t tag, struct u32_set dependencies);
struct expr_option transform_walk_read(const struct transform_walk *self, const struct expr *value);
struct expr_option transform_walk_name(const struct transform_walk *self, const struct expr *value);
// Shared state and derives choose the same arm in every row. Lifted child state belongs to its
// region instance, even with a shared initializer. Expansion substitutes child derives with their
// bodies; root derives are shared.
bool transform_walk_varies(const struct transform_walk *self, const struct expr *value);
struct u32_set transform_walk_dependencies(const struct transform_walk *self, const struct expr *value);
const struct ancestor *transform_walk_target(const struct transform_walk *self, const struct expr *value);
const struct ast_attr *transform_attr(struct ast_attr_list attrs, struct slice name);
struct bool_option transform_match_arm(const struct expr *subject);
// The arm a value read from a guard takes, when it is known.
struct bool_option transform_taken(enum transform_test test, struct expr_option value);
// `not c` and `a != b` choose the arms of `c` and `a == b` the other way round.
struct expr_bool_pair transform_polarity(const struct expr *guard, bool arm);
// An unknown list still has at most one row at a written index.
struct size_option transform_unique_index(const struct expr *guard, struct slice_option index, bool arm);
// Calls and other computed IDs stay with the runtime's ancestor lookup.
bool transform_simple(const struct expr *value);
// Read names and literal guards without locations. The resolver supplies lexical identities, or
// one candidate row's values while checking a guard.
struct expr_option transform_read(const struct expr *value, struct expr_option (*resolve)(void *context, struct slice), void *context);
// ---- contract/lower/src/warnings/transform_drag.rs ---------------------------------------------

void transform_drag_check(struct ast_node_list view, struct style_decl_list styles, struct lower_error_list *out);
const struct ast_attr *transform_drag_element_attr(const struct transform_drag_element *self, struct slice name);
void transform_drag_walk(struct ast_node_list view, struct style_decl_list styles, struct transform_drag_element_list *path, bool rooted, struct syntax_span_slice_slice_triple_set *seen, struct lower_error_list *out);
struct slice_option transform_drag_literal(const struct transform_drag_element *element, struct slice name);
void transform_drag_binding(struct transform_drag_element_list path, bool rooted, struct syntax_span_slice_slice_triple_set *seen, struct lower_error_list *out);
struct static_style static_style_new(struct slice tag, struct ast_attr_list_option rows, bool defaults_known);
void static_style_set(struct static_style *self, enum generated_style_id id, const struct expr *expr);
bool static_style_known(const struct static_style *self, enum generated_style_id id);
// The row's stored value, which the kernel compares as it is: a `calc()`, `env()` or viewport
// length is never 100% or zero, whatever it resolves to.
struct dimension_option static_style_dimension(const struct static_style *self, enum generated_style_id id);
struct slice_list static_style_path(const struct static_style *self, bool target);
// ---- contract/lower/src/warnings/unheard_failure.rs --------------------------------------------

void unheard_failure_check(const struct types_checked *checked, struct lower_error_list *out);
// The mutations whose request to a declared source a press or a submit starts.
struct slice_set unheard_failure_by_hand(const struct types_checked *checked);
// Whether anything reads that `name` failed. A view does so too with `!pending(name) && held`:
// the wait is over and the answer did not clear `held`.
bool unheard_failure_heard(const struct ast_component *root, struct slice name);
// ---- contract/lower/src/warnings/visits.rs -----------------------------------------------------

// Whether the app's own code takes every retained visit. It does when it reads `stack(nav)` or a
// tab's `stack` for more than its length, one visit or a slice with a limit. An `outlet` is not
// the app's own code.
bool visits_walks_visits(const struct ast_file *file);
bool visits_takes_all(const struct expr *e);
// ---- contract/lower/src/warnings/width.rs ------------------------------------------------------

struct width_style_index width_style_index_new(struct style_decl_list styles);
struct ast_attr_list_option width_style_index_get(const struct width_style_index *self, struct slice name);
const struct ast_attr *attr_slice_find_last(struct attr_slice self, bool (*matches)(void *context, const struct ast_attr *), void *context);
const struct ast_attr *attr_slice_last(struct attr_slice self, struct slice name);
void attr_slice_for_each(struct attr_slice self, void (*f)(void *context, const struct ast_attr *), void *context);
struct attr_slice resolved_attrs_as_slice(const struct resolved_attrs *self);
struct resolved_attrs_option width_resolve_attrs(struct ast_attr_list attrs, const struct width_style_index *styles);
// The tags whose children a percentage width is of; `scroll` is a block with overflow, `form` a
// block.
bool width_container(struct slice tag);
// The rows a node is drawn with: its `class`'s style rows, then its own, which win by coming
// last. `None` when the class is a choice or names no style the file declares, which the walk
// cannot see through.
struct ast_attr_ref_list_option width_rows(struct ast_attr_list attrs, struct style_decl_list styles);
// The last row named `name` among `rows`.
const struct ast_attr *width_last(struct ast_attr_ref_list rows, struct slice name);
// How a parent lays out its children: from its tag, and a `display` or `flex-direction` it
// writes. A `list`'s sections are the grouped list's, whose rows lowering places itself.
enum width_parent width_parent_of(struct slice tag, struct attr_slice rows, bool in_list);
// A CSS length written plainly: a number, or a number with `px`, `rem`, `em` or `%`.
enum is width_length(struct slice token);
// A border's width: a length, drawn only with a line style beside it (`1px solid …`); `none` or
// no style draws nothing.
enum is width_border(struct slice value);
// `lower-width-padding` over the whole view.
void width_padding(struct ast_node_list view, const struct width_style_index *styles, struct lower_error_list *out);
void width_walk(struct ast_node_list nodes, enum width_parent parent, bool in_list, const struct width_style_index *styles, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
// Whether a button is certainly the author's own box, by `appearance` or by a row that no native
// button keeps (`Lowerer::button_appearance`).
bool width_drawn(struct attr_slice rows);
// Whether the rows make a content-box container exactly as wide as its parent's content, with
// padding or a border on top. What the compiler added to an element is not the author's: only the
// written rows say the width and the insets.
bool width_wide(struct attr_slice rows);
// `display="none"` shows nothing to overflow.
bool width_shown(struct attr_slice rows);
void width_flag(struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
// @ref LLP 1116.011 D2.4 — role text grows with accessibility sizes; px widths do not.
void width_text_px_width(struct ast_node_list view, const struct width_style_index *styles, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered, struct lower_error_list *out);
// Use the kernel's simplification: absolute CSS units and absolute math become points;
// percentages, viewport lengths and environment reads do not.
struct f64_option width_absolute_length(const struct expr *value);
bool width_literal_word(const struct ast_attr *attr, struct slice_list words);
// Unknown positioning may hoist text to a different containing block.
bool width_in_flow(struct attr_slice rows);
// Whether flex sizes the children's widths. Tag defaults precede the effective rows; an unknown
// display or flex direction proves neither axis.
struct bool_option width_horizontal_flex(struct generated_style_id_slice_pair_list defaults, struct ast_attr_list rows);
// Returns whether this subtree contains text whose known font scales.
bool width_text_widths(struct ast_node_list nodes, struct bool_option inherited, struct text_context context, const struct width_style_index *styles, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered, struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);
#endif
