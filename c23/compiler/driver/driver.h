// The compiler as one call.
#ifndef COMPILER_DRIVER_H
#define COMPILER_DRIVER_H
#include "../filesystem/filesystem.h"
#include "../layout/layout.h"
#include "../layout-block/layout-block.h"
#include "../layout-flex/layout-flex.h"
#include "../layout-grid/layout-grid.h"
#include "../core-eval/core-eval.h"
#include "../core-plan/core-plan.h"
#include "../core-link/core-link.h"

// Pure hostless state-transition executor over `exact_core_eval` for compile-time `assert`
// scenarios (zero `exact-runner` or `exact-kernel` dependency).
struct pure_scenario {
    struct plan plan;
    struct plan_value_list slots;
    struct core_eval_step_list_option_list derives;
    struct plan_value_option_list cached_derives;
};

struct pure_scope {
    struct plan_value_list read_slots;
    struct plan_value_list *write_slots;
    struct core_eval_step_list_option_list derives;
    struct plan_value_option_list *cached_derives;
    struct plan_value_list params;
    struct u32_list_option allowed_writes;
};

enum bake_run_error_kind : uint8_t {
    BAKE_RUN_ERROR_KERNEL_SCHEMA_MISMATCH,
    BAKE_RUN_ERROR_APP_MISMATCH,
    BAKE_RUN_ERROR_PLAN,
    BAKE_RUN_ERROR_TRAP,
    BAKE_RUN_ERROR_KERNEL,
    BAKE_RUN_ERROR_DATA,
    BAKE_RUN_ERROR_SHAPE,
    BAKE_RUN_ERROR_ROUTE,
    BAKE_RUN_ERROR_EVAL,
};
// A runtime/boot refusal produced during build-time baking or checking.
struct bake_run_error {
    enum bake_run_error_kind kind;
    union {
        // The plan's kernel schema digest disagrees with this build's kernel schema.
        struct {
            // Digest recorded in the plan header.
            uint64_t plan;
            // Digest compiled into this build's kernel schema.
            uint64_t kernel;
        } kernel_schema_mismatch;
        // The plan belongs to a different app identity than the supplied data source.
        struct {
            // App id recorded in the plan header.
            struct slice plan;
            // App id reported by the data source.
            struct slice host;
            // Remedy describing how to align both app ids.
            struct slice fix;
        } app_mismatch;
        // Plan semantic validation or re-encoding failed.
        struct plan_error plan;
        // Bytecode evaluation trapped while settling initial state or derives.
        struct trap trap;
        // Style-tree application or font sizing failed.
        struct slice kernel;
        // A resource data source returned an error while baking.
        struct {
            // Name of the resource that failed.
            struct slice resource;
            // Underlying data-seam error.
            struct data_error error;
        } data;
        // A settled value did not conform to its declared Contract shape.
        struct {
            // Name of the resource, slot, or derive that violated its shape.
            struct slice resource;
            // First field or type mismatch discovered.
            struct slice why;
        } shape;
        // Router table construction or initial URL launch failed.
        struct slice route;
        // Miscellaneous build-time configuration or evaluation refusal.
        struct slice eval;
    };
};

// Lowering inputs supplied alongside the merged program.
struct lowered_key {
    struct strings_strings *strings;
    struct slice_option asset_root;
    struct json_option manifest;
    struct capture_sites capture;
    enum profile profile;
    enum component_tier tier;
    struct slice_option host;
    bool web_target;
    struct slice_declared_view_map declared_views;
};

// Compare the program by reference so a hit never clones the syntax tree.
struct cache_lowered {
    struct ast_file file;
    struct lowered_key key;
    struct lower_reads reads;
    struct plan plan;
    struct sites_option sites;
    struct slice_list icon_paths;
};

// Cached pure parsed file unit (normalized at `source_id = 0`).
struct cached_file_unit {
    struct ast_file *file;
    struct file_ref_summary *summary;
};

// Content-addressed LRU cache entry tagged with a monotonic access tick.
struct driver_cache_entry_slice {
    struct slice value;
    uint64_t last_used;
};

// Content-addressed LRU cache entry tagged with a monotonic access tick.
struct driver_cache_entry_cached_file_unit {
    struct cached_file_unit value;
    uint64_t last_used;
};

// Content-addressed LRU cache entry tagged with a monotonic access tick.
struct driver_cache_entry_design_shared {
    struct design *value;
    uint64_t last_used;
};

struct slice_u8_x32_pair_cached_file_unit_map {
    struct slice_u8_x32_pair_cached_file_unit_map_entry *at;
    uint32_t count, room;
};

// Entries evicted before their first lookup in this source traversal.
struct file_load {
    uint64_t before;
    struct slice_u8_x32_pair_cached_file_unit_map evicted;
};

// Session cache counters for observability and W10 checks.
struct cache_stats {
    // Number of `.contract` files served from the content-addressed parse cache.
    uint64_t file_hits;
    // Number of `.contract` files parsed from source text.
    uint64_t file_misses;
    // Number of `.forma` designs served from the content-addressed design parse cache.
    uint64_t design_hits;
    // Number of `.forma` designs parsed from source text.
    uint64_t design_misses;
    // Number of static `data` files served from the content-addressed data cache.
    uint64_t data_hits;
    // Number of static `data` files decoded fresh.
    uint64_t data_misses;
    // Number of builds that reused the last lowered plan.
    uint64_t plan_hits;
};

struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map {
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_entry *at;
    uint32_t count, room;
};

struct u8_x32_driver_cache_entry_design_shared_map {
    struct u8_x32_driver_cache_entry_design_shared_map_entry *at;
    uint32_t count, room;
};

struct slice_u8_x32_pair_driver_cache_entry_slice_map {
    struct slice_u8_x32_pair_driver_cache_entry_slice_map_entry *at;
    uint32_t count, room;
};

// Caches owned by one `crate::CompileSession` (`P12`).
struct session_cache {
    uint64_t tick;
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map files;
    struct u8_x32_driver_cache_entry_design_shared_map designs;
    struct slice_u8_x32_pair_driver_cache_entry_slice_map data;
    struct cache_lowered *lowered;
    struct cache_stats stats;
};

struct slice_event_stream_pair_list {
    struct slice_event_stream_pair *at;
    uint32_t count, room;
};

struct slice_event_stream_pair_list_slice_result {
    bool ok;
    union {
        struct slice_event_stream_pair_list value;
        struct slice error;
    };
};

// Compiler-owned locations for plan nodes and named declarations. Source files resolve through
// each span's identity, including slot fills and declarations imported separately from their
// component call sites.
struct source_map {
    struct sites *sites;
    struct plan_source_map_pair *unpruned;
    struct sources_sources *sources;
    struct slice_ast_file_pair *snapshot_input;
    struct graph_base *graph_base;
    struct slice_event_stream_pair_list_slice_result event_streams;
    bool wrote_notfound;
    struct slice_list declared_modals;
    // See `contract_lower::walks_visits`.
    bool walks_visits;
    struct collection_sites *collection;
};

// An app whose source declares an origin collection, compiled once with its development map: the
// envelope a collection engine opens, the plan and declaration it carries, and the map of the
// nodes it produces.
struct compiled_collection {
    // The encoded envelope, as `CollectionPlan::decode` opens it.
    struct u8_list envelope;
    // The envelope's plan and the collection's declaration.
    struct collection_plan plan;
    // The development map of the plan's nodes, writes and regions.
    struct source_map map;
    // The app's directory, canonical, against which the map's sources are named.
    struct slice directory;
};

enum port_compiled_kind : uint8_t {
    PORT_COMPILED_ORDINARY,
    PORT_COMPILED_COLLECTION,
};
// An app compiled for a target that carries the collection port: an app with no collection as
// `compile_path_mapped` compiles it, or one with an origin collection as the envelope its engine
// opens.
struct port_compiled {
    enum port_compiled_kind kind;
    union {
        // An app with no collection: what `compile_path_mapped` returns for it.
        struct {
            struct plan first;
            struct source_map second;
        } ordinary;
        // An app that declares an origin collection.
        struct compiled_collection collection;
    };
};

struct use_location_list {
    struct use_location *at;
    uint32_t count, room;
};

// Byte ranges for compiled uses, sharing one public path per source file.
struct component_locations {
    struct slice_list paths;
    struct use_location_list ranges;
};

struct use_location {
    struct u32_u32_x2_pair call;
    struct u32_u32_x2_pair_list_option enclosing;
};

// Per-compile active policy state owned by `crate::cx::CompileCx` (`LLP 1243.003` D1, `P12`).
struct active_policy {
    struct slice root;
    size_t max_file_bytes;
    size_t max_total_read_bytes;
    size_t total_read_bytes;
};

struct active_policy_option {
    bool some;
    struct active_policy value;
};

// What a build's types and expansion are computed from, and them: the loaded program with what
// the loader reads of the designs cleared, its strings, whether it was checked mapped.
struct retained_kept {
    struct ast_file file;
    struct strings_strings *strings;
    bool mapped;
    struct types types;
    struct expanded expanded;
    struct design_scan_option scan;
};

struct retained_kept_option {
    bool some;
    struct retained_kept value;
};

// Per-build retention state carried explicitly on `CompileCx` (`LLP 1243.003` D1, `P12`).
struct retention_state {
    struct retained_kept_option offered;
    bool keep;
    struct retained_kept_option kept;
    bool reused;
    bool stale;
    struct slice_list paths;
    enum stop_mode stop;
    struct design_scan_option offered_scan;
    struct lower_capture capture;
};

struct retention_state_option {
    bool some;
    struct retention_state value;
};

// The program for one target, from a whole program that a language check accepted.
struct checked_selection {
    struct slice_option target;
    struct u8_list manifest;
    struct ast_file whole;
    struct ast_file *file;
};

struct checked_selection_option {
    bool some;
    struct checked_selection value;
};

struct compile_error_list {
    struct compile_error *at;
    uint32_t count, room;
};

// Explicit per-compile context carrying overlays, workspace containment policy, Layer 1
// incremental cache, and optional design-server retention state.
struct compile_cx {
    struct slice_slice_map contract_overlays;
    struct slice_slice_pair_option design_overlay;
    // The app whose design an entry that is not `app.contract` takes.
    struct slice_option design_app;
    struct active_policy_option policy;
    struct session_cache *cache;
    struct retention_state_option retention;
    bool authored_test;
    // The program runs without a host. Unless `page_target` names a platform, it answers as
    // the web on every machine.
    bool hostless;
    struct slice_option page_target;
    // While the whole program is compiled: the program for `page_target` alone, which takes
    // the types that the other arms settle.
    struct ast_file *selected;
    // The selection of the language check that this admission follows.
    struct checked_selection_option checked;
    // The warnings of that admission's program for its target.
    struct compile_error_list target_warnings;
    struct slice_option verification_entry;
    struct slice_list *observed_paths;
    struct slice_slice_map_option diagnostic_sources;
};

struct preflight_diagnostic_list {
    struct preflight_diagnostic *at;
    uint32_t count, room;
};

enum declaration_refusal_kind : uint8_t {
    DECLARATION_REFUSAL_AT_USE,
    DECLARATION_REFUSAL_AT_DECLARATION,
};
struct declaration_refusal {
    enum declaration_refusal_kind kind;
    union {
        struct slice at_use;
        struct preflight_diagnostic_list at_declaration;
    };
};

struct module_operation_list {
    struct module_operation *at;
    uint32_t count, room;
};

struct slice_slice_legacy_setting_map_map {
    struct slice_slice_legacy_setting_map_map_entry *at;
    uint32_t count, room;
};

struct slice_requirements_map {
    struct slice_requirements_map_entry *at;
    uint32_t count, room;
};

struct module_requirements {
    struct u32_option push_requirement_line;
    struct module_operation_list operations;
    struct slice_slice_legacy_setting_map_map config;
    struct slice_requirements_map slices;
    struct slice_slice_map target_refusals;
    struct slice_requirements_map target_requirements;
};

struct preflight_operation_list {
    struct preflight_operation *at;
    uint32_t count, room;
};

struct interface_requirements {
    struct slice_slice_legacy_setting_map_map config;
    struct preflight_operation_list operations;
};

enum package_requirements_kind : uint8_t {
    PACKAGE_REQUIREMENTS_MODULE,
    PACKAGE_REQUIREMENTS_INTERFACE,
};
struct package_requirements {
    enum package_requirements_kind kind;
    union {
        struct module_requirements module;
        struct interface_requirements interface;
    };
};

struct package_requirements_option {
    bool some;
    struct package_requirements value;
};

struct endorsed_list {
    struct endorsed *at;
    uint32_t count, room;
};

// Read `text`, the declaration at `path`, as unit `source_id`.
struct declaration_declaration {
    struct ast_file file;
    struct package_requirements_option requirements;
    struct endorsed_list implementations;
};

// Declaration bytes already opened during this source resolution.
struct declaration_files {
    struct slice_slice_map texts;
    struct slice_option boundary;
};

// The implementations an interface's own package carries, by export subpath.
struct endorsed {
    struct slice subpath;
    struct slice file;
    struct json json;
    struct slice digest;
};

// A development location, with byte offsets and one-based printed positions.
struct development_location {
    // The source's public identity.
    struct slice path;
    // Byte offsets of the declaration's first token and past its last.
    struct u32_x2 range;
    // Line and column of each end: `[line, col, end_line, end_col]`.
    struct u32_x4 position;
};

struct u8_u64_pair_development_location_map {
    struct u8_u64_pair_development_location_map_entry *at;
    uint32_t count, room;
};

// One lookup for source-backed and delivered development sessions.
struct development_table {
    struct u8_x32 plan_digest;
    struct u8_u64_pair_development_location_map entries;
    struct slice_option contract_revision;
};

// Fix applicability aligned with `exact_diag::Applicability` (`LLP 1223.003` D2).
enum fix_applicability : uint8_t {
    // Safe to apply mechanically without user confirmation.
    FIX_APPLICABILITY_MACHINE_APPLICABLE,
    // Plausible repair that needs author review; never auto-applied.
    FIX_APPLICABILITY_POSSIBLY_WRONG,
    // Guidance only.
    FIX_APPLICABILITY_NONE,
};

// Single UTF-8 byte replacement aligned with `exact_diag::Replacement`.
struct text_replacement {
    // Inclusive start UTF-8 byte offset.
    size_t start;
    // Exclusive end UTF-8 byte offset.
    size_t end;
    // Replacement text.
    struct slice text;
};

struct text_replacement_list {
    struct text_replacement *at;
    uint32_t count, room;
};

// Per-file edit bundle carrying `"sha256:<64-hex>"` revision aligned with `exact_diag::FileEdit`.
struct file_replacement {
    // File path as authored/resolved.
    struct slice file;
    // `"sha256:<64-hex>"` digest of the file content this edit targets.
    struct slice revision;
    // Non-overlapping replacements in UTF-8 byte order.
    struct text_replacement_list replacements;
};

struct file_replacement_list {
    struct file_replacement *at;
    uint32_t count, room;
};

// Structured diagnostic fix aligned with `exact_diag::Fix`.
struct diagnostic_fix {
    // Human-readable title describing the repair.
    struct slice title;
    // Safety classification.
    enum fix_applicability applicability;
    // Per-file byte replacements.
    struct file_replacement_list files;
};

struct related_location_list {
    struct related_location *at;
    uint32_t count, room;
};

// Any rejection from any pass, with its stable id and span.
struct compile_error {
    // Which pass.
    struct slice pass;
    // Stable id.
    struct slice id;
    // What went wrong.
    struct slice message;
    // Original token range, including its compilation-local source identity.
    struct syntax_span span;
    // Resolved file path, absent for standalone source text or a failure outside a source
    // file.
    struct slice_option file;
    // Other authored declarations or bindings involved in this rejection.
    struct related_location_list related;
};

struct diagnostic_fix_list {
    struct diagnostic_fix *at;
    uint32_t count, room;
};

// One diagnostic from `check_path` / `check_path_source` together with harvested fixes and typed
// `?` hole metadata when `error.id == "type-hole"`.
struct check_diagnostic {
    // Compiler diagnostic (error or warning).
    struct compile_error error;
    // Structured typed-hole metadata directly from `contract_types` (never prose-parsed).
    struct hole_info_option hole;
    // Harvested structured edits (may be empty).
    struct diagnostic_fix_list fixes;
};

struct check_diagnostic_list {
    struct check_diagnostic *at;
    uint32_t count, room;
};

// Multi-file check report produced by `check_path` and `check_path_source`.
struct check_report {
    // Entry file display path.
    struct slice file;
    // True iff no error-severity diagnostic was emitted (warnings alone keep `ok = true`).
    bool ok;
    // All diagnostics in compiler order (uncapped for `type-hole` and
    // `analyze-read-after-assign`).
    struct check_diagnostic_list diagnostics;
    // Exact source texts observed for every file referenced in diagnostics.
    struct slice_slice_map files;
};

struct file_fix_cache {
    struct size_list breaks;
    struct slice_option revision;
    struct size_size_slice_triple_list_option retired;
};

// A file's tokens without spacing and comments. Line ends stay.
struct size_prop_code {
    struct slice text;
    struct raw_token_list tokens;
};

// Where a tuple's value comes from: the level (`app-param`, `app-token`, `package`, `base`,
// `role`, or `default`: the param's own default, a literal or an expression) and the name at that
// level (a param's full name, a token's, a base name, a role's spelling).
struct forma_levels_step {
    // `app-param`, `app-token`, `package`, `base`, `role` or `default`.
    struct slice level;
    // The name at that level.
    struct slice name;
};

// One row of the grammar's tables.
struct driver_functions_row {
    // The first cell: the call forms, as written.
    struct slice call;
    // The result and its restrictions.
    struct slice rule;
    // One line of use: `` `call` is `value` `` where it can be evaluated in a view, else a
    // phrase.
    struct slice example;
};

// A shape a placeholder builds: its name in the gallery, the name its package exports, and the
// specifier of the component that needs it.
struct gallery_shape {
    struct slice local;
    struct slice export;
    struct slice specifier;
};

// A package a shape's re-exports may name by itself (`"@acme/lib/card"`).
struct gallery_package {
    struct slice name;
    struct slice root;
    const struct json *json;
};

// A generated source: each shown cell's index and lines (first, last), and each shape's `use`
// line.
struct gallery_source {
    struct slice text;
    struct size_u32_u32_triple_list lines;
    struct u32_slice_pair_list uses;
};

struct fetch_grants {
    struct syntax_span span;
    struct slice_list lines;
};

// A device the runner gates, and the Contract that reaches it.
struct grants_device {
    // The row of `runner/src/device.rs`.
    struct slice name;
    // What reaching it without the grant does.
    struct slice without;
    // The resources (sources the runner answers) that read it.
    struct slice_list sources;
    // The commands that use it.
    struct slice_list commands;
    // What the purpose text says, for the example.
    struct slice purpose;
};

// A string literal as written (escapes kept), and whether more text is joined to its end: `+ …`
// or another literal after it (past a comment; in TypeScript a literal after a line break is the
// next statement), a template's `${…}`, or a Rust macro that builds a string of it.
struct lit {
    struct slice text;
    bool joined;
    bool grant;
};

// How a Rust macro joins the literals among its arguments.
enum join : uint8_t {
    JOIN_NO,
    // `concat!`: every literal is a piece of one string.
    JOIN_ALL,
    // `format!`: its format string, still to come, is extended by a placeholder; a plain
    // literal argument is as written.
    JOIN_FORMAT,
};

// What a `(` opened.
struct paren {
    // A control word's condition.
    bool control;
    enum join joins;
};

// What an expression supplies.
enum image_sources_part : uint8_t {
    // A list of `AtomFace` records, whose icons are sources.
    IMAGE_SOURCES_PART_FACES,
    IMAGE_SOURCES_PART_SOURCE,
    // The start of a source, to which something is appended.
    IMAGE_SOURCES_PART_START,
};

struct u32_u32_u32_option_image_sources_part_tuple_set {
    struct u32_u32_u32_option_image_sources_part_tuple *at;
    uint32_t count, room;
};

// Follows a source to the start of each text that it can be. Only the start can rule out a data
// URL: `assets/${id}.png` never is one, and `${folder}/a.png` can be.
struct image_sources_sources {
    const struct plan *plan;
    struct u32_u32_u32_option_image_sources_part_tuple_set seen;
};

enum bake_error_kind : uint8_t {
    BAKE_ERROR_RUNNER,
    BAKE_ERROR_LINT,
};
// A refusal from `bake`: the build-time evaluator's, or the layout lint's (LLP 1017 P1d).
struct bake_error {
    enum bake_error_kind kind;
    union {
        // Build-time boot or settlement refused the plan.
        struct bake_run_error runner;
        // The first frame, laid out at `LINT_VIEWPORT`, shows a layout that cannot be
        // what the author meant.
        struct {
            // Stable id: `bake-scroll-unbounded`, `bake-zero-size`, `bake-layout`,
            // `bake-binding-trap`.
            struct slice id;
            // What and where — the node by its `testId` when it has one.
            struct slice message;
            // The offending plan node, when a measured node caused the refusal. A
            // development source map resolves it to the authored declaration.
            struct u32_option site;
        } lint;
    };
};

// A related authored location, with its own independently resolved file.
struct related_location {
    // Original token range and compilation-local file identity.
    struct syntax_span span;
    // Resolved source path, absent for standalone source text.
    struct slice_option file;
    // Why this declaration or binding is relevant.
    struct slice note;
};

struct checked_diagnostics {
    struct u32_u32_u32_u32_tuple_hole_info_map holes;
    struct slice_slice_map texts;
};

enum path_mode_kind : uint8_t {
    PATH_MODE_COMPILE,
    PATH_MODE_CHECK,
};
struct path_mode {
    enum path_mode_kind kind;
    union {
        enum component_tier compile;
        struct checked_diagnostics *check;
    };
};

// The app manifest (`app.json`, LLP 1030 D2; 1030.000 D7) as the bake reads it — the JSON, and
// the identity every platform derives from it. An app without one gets the defaults
// `scripts/app.mjs` gives it.
struct manifest {
    // The manifest's JSON (an object; empty when the app declares none).
    struct json json;
    // The app identity, reverse-DNS (`app.id`).
    struct slice id;
    // The name people see (`app.name`).
    struct slice name;
    // Whether the app has an `app.json` at all.
    bool declared;
};

// Callbacks and the idle deadline for a declared web event stream (LLP 1016.000 D1).
struct event_stream {
    // Root action to run for each decoded event.
    struct slice on_event;
    // Root action to run when the connection opens.
    struct slice_option on_open;
    // Root action to run when the current connection ends.
    struct slice_option on_end;
    // Maximum interval between incoming bytes.
    struct u64_option idle_ms;
    // Open another connection when one drops, after a growing delay.
    bool reconnect;
};

// The selected manifest bytes previously captured by a publication driver.
struct captured_manifest {
    // The selected file's exact bytes, or absence for an app without a manifest.
    struct u8_list_option bytes;
    // Whether the selected file is the generated app manifest.
    bool generated;
};

// A Live Activity's declaration. Placements belong to its component's view.
struct activity {
    // Stable entry identifier, unique across widgets and activities.
    struct slice kind;
    // Literal platform label; absence is left to the platform host.
    struct slice_option title;
    // Literal platform description; absence is left to the platform host.
    struct slice_option description;
    // Root component, whose props match the state shape.
    struct slice component;
    // Contract shape for the JSON state.
    struct slice state;
    // Placeholder state, validated at bake.
    struct json preview;
    // The app's backend advances this activity through APNs.
    bool push;
    // Request ActivityKit's frequent-update budget.
    bool frequent;
};

// OAuth configuration selected by the app manifest. Values here identify endpoints and grants,
// never credentials.
struct auth_manifest {
    // `kind: "password"` (RFC 6749 §4.3). The authorization endpoint and the callback are
    // empty.
    bool password;
    struct slice issuer;
    struct slice authorization_endpoint;
    struct slice token_endpoint;
    struct slice_option user_info_endpoint;
    struct slice_slice_pair_option apple_client;
    struct slice client_id;
    struct slice_list scopes;
    struct slice callback;
    struct slice secret;
};

// An additional resource at the same issuer, bound to its own API origin.
struct web_client {
    struct slice client_id;
    struct slice resource;
    struct slice origin;
};

struct auth_manifest_option {
    bool some;
    struct auth_manifest value;
};

struct web_client_list {
    struct web_client *at;
    uint32_t count, room;
};

// A backend cookie session or a browser public client (LLP 1172.009 E5). A public client's
// account calls are local to its dedicated worker.
struct web_auth {
    struct auth_manifest_option pkce;
    struct web_client_list additional_clients;
    struct slice origin;
    struct slice issuer;
    struct slice session;
    struct slice sign_in;
    struct slice sign_out;
};

struct slice_schema_rule_map {
    struct slice_schema_rule_map_entry *at;
    uint32_t count, room;
};

// Keep every name for spelling suggestions, but parse each rule only on first use.
struct schema {
    struct slice_schema_rule_map properties;
    struct slice_schema_rule_map definitions;
    struct json root;
};

struct schema_rule {
    struct slice raw;
    struct json_option parsed;
};

struct schema_pattern {
    const struct regex *positive;
    struct regex_ref_list forbidden;
};

// A watch entry's declaration.
struct watch_entry {
    // The entry's Contract file, beside `app.contract`.
    struct slice source;
    // Root component of the watch plan: the first component of `source`.
    struct slice component;
    // The root `persist` states that the phone sends to the watch.
    struct slice_list sync;
};

struct widgets_parameter_list {
    struct widgets_parameter *at;
    uint32_t count, room;
};

// A widget's configuration: WidgetKit's `AppIntentConfiguration`, whose intent has one parameter
// per row. A render reads the chosen values through the reserved `snapshot_configuration` inject.
struct configuration {
    // The intent's title.
    struct slice title;
    // The intent's description; the generated intent falls back to the title.
    struct slice_option description;
    // In the sheet's order.
    struct widgets_parameter_list parameters;
};

struct configuration_option {
    bool some;
    struct configuration value;
};

// A WidgetKit entry, independent of any one Apple host.
struct widget {
    // Stable identifier, also the key of the envelope's `plans` map.
    struct slice kind;
    // Gallery display name; defaults to the humanised kind.
    struct slice_option title;
    // Gallery description; defaults to the humanised kind.
    struct slice_option description;
    // iOS and macOS WidgetKit family names.
    struct slice_list families;
    // watchOS families, defaulting to the accessory families above.
    struct slice_list watch_families;
    // Component declared or imported by `app.contract`.
    struct slice component;
    // Contract shape whose fields are the component's props.
    struct slice props;
    // A `derive`, `state` or `resource` of the root component, `{date: number, props:
    // Props}[]`, or a data-source function `(epoch_ms: number)` with that answer.
    struct slice refresh;
    // Refresh reads account data; an unprovisioned Mac shows the placeholder.
    bool requires_secrets;
    // Placeholder props, checked against the shape at bake.
    struct json preview;
    // The person's choices in the Edit Widget sheet, when the entry has any.
    struct configuration_option configuration;
};

// One choice in the Edit Widget sheet: an enum of fixed values.
struct widgets_parameter {
    // The field of the configuration shape that carries the chosen value.
    struct slice name;
    // The row's label in the sheet.
    struct slice title;
    // `(value, title)` pairs: the value the render reads and the label the sheet shows.
    struct slice_slice_pair_list values;
    // The value before the person chooses, and in the gallery's default preview.
    struct slice default_;
};

// The table of the plan that a declaration belongs to.
enum map_declaration : uint8_t {
    // A state, or the outcome of a mutation.
    MAP_DECLARATION_SLOT,
    // A `derive`.
    MAP_DECLARATION_DERIVE,
    // A `resource`.
    MAP_DECLARATION_RESOURCE,
    // An `action`.
    MAP_DECLARATION_ACTION,
};

struct collection_sites {
    struct syntax_span declaration;
    struct syntax_span_list calls;
};

struct package_step {
    struct slice specifier;
    bool view;
    bool from_app;
    // A data import's directory below the source root, where it resolves.
    struct slice within;
};

struct package_step_list {
    struct package_step *at;
    uint32_t count, room;
};

struct provider_identity {
    struct slice name;
    struct slice digest;
};

struct provider_identity_option {
    bool some;
    struct provider_identity value;
};

struct web_provider {
    struct provider_identity identity;
    struct slice file;
    struct json declaration;
};

struct web_provider_slice_result {
    bool ok;
    union {
        struct web_provider value;
        struct slice error;
    };
};

struct web_provider_slice_result_option {
    bool some;
    struct web_provider_slice_result value;
};

struct saved_package {
    struct slice name;
    struct slice digest;
    struct slice_set operations;
    struct slice_slice_pair_set events;
    struct package_step_list path;
    struct slice_slice_map implementations;
    struct provider_identity_option web_provider;
    struct web_provider_slice_result_option selected_provider;
    struct slice_option owner;
};

struct selected_declaration {
    struct slice name;
    struct slice file;
    struct slice root;
    struct slice version;
    struct json json;
    struct slice digest;
    struct slice_option owner;
    struct endorsed_list endorsed;
};

// What the UIKit and AppKit hosts do, some of it also in a browser or on Android.
struct apple_only {
    struct slice_list_slice_pair hosts;
    bool (*used)(const struct plan *);
    struct syntax_span_option (*site)(const struct sites *);
    // What another target does, and the remedy.
    struct slice message;
};

// What a call's literals are checked against: the canvases' surface names the file places, and
// its shapes, by name.
struct known {
    struct syntax_scope_scope_list scopes;
    struct slice_list surfaces;
    struct slice_ast_shape_decl_map shapes;
    struct slice_slice_pair_field_default_map field_defaults;
    // Calls that type-check all options but send only text to the host.
    struct slice_set text_only;
};

// A list of words an app declares in `app.json`, and how the bake names one it lacks.
struct native_words {
    struct slice key;
    struct slice noun;
    // How a use is written in Contract, around the word.
    struct slice_slice_pair written;
    struct slice refusal;
    // Whether a host already writes the word itself (`data-*` only).
    bool (*reserved)(struct slice);
};

// One package view, as the plan's `views` table carries it.
struct package_view {
    struct slice tag;
    // The extension whose implementation makes it in each session: the interface's name after
    // its scope.
    struct slice extension;
    // The full interface identity.
    struct slice package;
    bool displayed;
    struct slice_list binds;
    // The interface's agent vocabulary, including interfaces with no names.
    struct slice agent;
    // The prop and event types checked at each use (LLP 1133.021 §9).
    struct declared_view declared;
    // First reachable position, for the host refusal.
    struct syntax_span_option map_user;
};

struct declaration_error {
    struct slice id;
    struct slice message;
};

struct percentages_property {
    struct diag_range_option range;
    struct slice_set edits;
};

struct slice_size_pair_option_percentages_property_map {
    struct slice_size_pair_option_percentages_property_map_entry *at;
    uint32_t count, room;
};

// A shorthand can produce several refused bindings at the same authored location.
struct repair {
    // Only bindings whose refused alternatives all have a repair.
    struct admission_site_set covered;
    struct slice_size_pair_option_percentages_property_map properties;
};

// A refusal from the offline package preflight.
struct preflight_diagnostic {
    // Stable diagnostic code.
    struct slice code;
    // Source file or manifest holding the refusal.
    struct slice file;
    // JSON Pointer into the named manifest or declaration, empty for source diagnostics.
    struct slice pointer;
    // The change that can resolve the refusal.
    struct slice remedy;
    // The missing or refused member when the pointer does not identify it.
    struct slice_option name;
    struct slice_syntax_span_pair *call;
};

struct preflight_operation {
    struct slice name;
    struct grant_spec_list grants;
    struct slice_list alternatives;
};

struct module_operation {
    struct preflight_operation operation;
    struct slice slice;
};

struct requirements {
    struct grant_spec_list grants;
    struct slice_list required_config_keys;
    struct slice_list usage_descriptions;
    struct slice_list android_permissions;
    struct slice_slice_map target_refusals;
};

struct legacy_setting {
    struct json required;
    struct slice_option missing;
    struct slice kind;
};

// A roster entry keeps its authored position even though both spellings mean a package name with
// per-target settings.
struct package_entry {
    struct slice pointer;
    const struct json *settings;
};

struct package_use {
    struct slice name;
    const struct package_requirements *metadata;
    struct slice_slice_syntax_span_pair_option_map operations;
};

struct issues {
    struct slice path;
    struct preflight_diagnostic_list *diagnostics;
};

struct publication_slot {
    struct slice path;
    struct directory parent;
    struct directory directory;
};

enum resolve_origin_kind : uint8_t {
    RESOLVE_ORIGIN_APP,
    RESOLVE_ORIGIN_PACKAGE,
    RESOLVE_ORIGIN_BUILTIN,
    RESOLVE_ORIGIN_PINNED,
};
// Where a loaded source came from: what bounds its own relative uses, and what a capture or a
// watch must take with it.
struct resolve_origin {
    enum resolve_origin_kind kind;
    union {
        // A file of an installed package, bounded by the package's directory.
        struct {
            // The package's name, as `use` writes it.
            struct slice name;
            // The package's version, as its `package.json` says.
            struct slice version;
            // The package's directory, canonical.
            struct slice root;
            // The `package.json` the resolution read.
            struct slice manifest;
        } package;
        // A schema selected by exact package identity, from the SDK or the app.
        struct slice pinned;
    };
};

// A resolved specifier: the file's identity (its canonical path, or the `exact:` name), its text
// when compiled in, and its origin.
struct resolve_resolved {
    struct slice key;
    struct slice_option builtin;
    struct resolve_origin origin;
};

// Inputs available only while compiling a session's source graph.
struct resolve_inputs {
    struct active_policy *policy;
    struct slice_slice_map_option contract_overlays;
};

enum unreadable_kind : uint8_t {
    UNREADABLE_PATH,
    UNREADABLE_EXPORT,
};
// A file a `use` leads to that cannot be read: a file of the importer's tree by its path, or a
// package's export by its public `name/relative`.
struct unreadable {
    enum unreadable_kind kind;
    union {
        struct slice path;
        struct slice export;
    };
};

// Where a package's design is (LLP 1121 D11): the file its `package.json`'s `"forma"` names
// (`named`), else `<name>.forma` beside its entry (what `exports` maps `.` to, or
// `index.contract`), where `<name>` is its namespace; and the package's own name (its
// `package.json`'s, whatever name a `use` installed it under). The file may not be there: a
// package without a design has none.
struct package_design {
    struct slice path;
    bool named;
    struct slice name;
};

// How far `check_path_reusing` lowers a proposed design.
enum retained_stop : uint8_t {
    // Before the view's first element: the refusals that precede every element's, the
    // surfaces' arguments not checked.
    RETAINED_STOP_VIEW,
    // The whole build, to its first refusal.
    RETAINED_STOP_REFUSAL,
};

struct compile_error_option {
    bool some;
    struct compile_error value;
};

// What `check_path_reusing` found.
struct retained_check {
    // The build's first refusal, as far as it lowered.
    struct compile_error_option first;
    // Whether the sources loaded to the program `kept` held (a design's motion tokens are
    // written into it), whose work was reused.
    bool reused;
};

// Bounded read containment policy scoped to one canonical workspace root (`LLP 1238.001` D3).
struct workspace_policy {
    struct slice root;
    size_t max_file_bytes;
    size_t max_total_read_bytes;
};

struct workspace_policy_option {
    bool some;
    struct workspace_policy value;
};

// Explicit session-owned compiler state (`LLP 1243.003` D1–D4, `P12`).
struct compile_session {
    struct slice_list_option observed_paths;
    struct slice_slice_map contract_overlays;
    struct slice_slice_pair_option design_overlay;
    struct workspace_policy_option workspace_policy;
    struct retained_kept_option retained;
    struct session_cache cache;
    // The target whose files a call reads when it names none.
    struct slice_option target;
    // What the last call selected, if it was a language check for a target.
    struct checked_selection_option checked;
    struct compile_error_list target_warnings;
    // The program runs without a host.
    bool hostless;
    bool authored_test;
};

enum entry_declaration_kind : uint8_t {
    ENTRY_DECLARATION_WIDGET,
    ENTRY_DECLARATION_ACTIVITY,
    ENTRY_DECLARATION_WATCH,
};
// The entry kind determines whether a timeline refresh exists.
struct entry_declaration {
    enum entry_declaration_kind kind;
    union {
        // A timeline-driven widget.
        struct widget widget;
        // An activity updated by its app or backend.
        struct activity activity;
        // The app's watch entry: a live plan, not a snapshot (LLP 1126.002 D4).
        struct watch_entry watch;
    };
};

// A compiled entry and the manifest that supplies its placeholder and refresh.
struct driver_snapshot_entry_entry {
    // The author declaration.
    struct entry_declaration declaration;
    // Pure render plan, with a typed `snapshot_props` or `snapshot_state` slot.
    struct plan plan;
    // The private build record for these exact plan bytes.
    struct slice_option admission;
};

// The value of the root component that `refresh` names.
struct timeline {
    // The widget's kind.
    struct slice kind;
    // The name of the `derive`, `state` or `resource`.
    struct slice value;
    // The resources that the value reads. It is complete once each has an answer.
    struct slice_list resources;
};

struct resolve_origin_list {
    struct resolve_origin *at;
    uint32_t count, room;
};

struct sources_import_list {
    struct sources_import *at;
    uint32_t count, room;
};

struct sources_package_list {
    struct sources_package *at;
    uint32_t count, room;
};

struct manifest_option {
    bool some;
    struct manifest value;
};

struct saved_package_list {
    struct saved_package *at;
    uint32_t count, room;
};

struct size_endorsed_list_map {
    struct size_endorsed_list_map_entry *at;
    uint32_t count, room;
};

struct slice_package_view_map {
    struct slice_package_view_map_entry *at;
    uint32_t count, room;
};

struct sources_sources {
    bool allow_web_options;
    // Compiled for a session that has neither a host nor a target.
    bool hostless;
    // Watch plans share GUI lowering but have their own root and tools.
    bool watch_entry;
    struct slice_list paths;
    // Where each source came from, by source id (LLP 1091 D10).
    struct resolve_origin_list origins;
    // Every name a `use` brought, resolved, for navigation.
    struct sources_import_list imports;
    // The name in each `members` header and its component's resolved name.
    struct syntax_span_slice_pair_list member_owners;
    // Every package a `use` reached, by each name it was reached by (one directory installed
    // under two names is two), in order.
    struct sources_package_list packages;
    // Every `package.json` a resolution read, refused or not.
    struct slice_list consulted;
    // Each source's text as compiled, its SHA-256 (hex), by source id: the source map says
    // them, so a reader knows a file has not moved since (LLP 1122 D5, D6's fail-closed
    // rule).
    struct slice_list digests;
    // Each source's home, by source id, as its components' identities name it (`home`; LLP
    // 1121 D15): the source map says it, so a reader names a param by its full name from the
    // file it reads it in.
    struct slice_option_list homes;
    // Each source's text as compiled, by source id: the source map checks a row's written
    // place against it (LLP 1122 D6), never the disk.
    struct slice_list texts;
    struct manifest_option manifest;
    struct fetch_grants *fetch_grants;
    struct u8_list manifest_bytes;
    struct slice_slice_map api_bases;
    struct saved_package_list package_admission;
    struct slice_set linked_locals;
    // The listed packages that only the files of other targets use.
    struct slice_set used_elsewhere;
    // The target that a `use … by platform` line chose a file for.
    struct slice_option platform;
    struct slice_set absent_package_designs;
    struct size_endorsed_list_map endorsed;
    struct slice admission_importer;
    struct slice admission_root;
    struct ast_file_sources_sources_pair_compile_error_list_result *admitted_watch;
    // The program without the arms that the page's target never shows, if it has such arms.
    struct ast_file *selected;
    struct scope_kind_slice_pair_slice_map entry_names;
    struct slice_package_view_map views;
    // The app's selected design, by source id.
    struct size_option app_design_source;
    // The literals a motion token was written into, or that a component's argument names one
    // in (LLP 1121 D3): what `uses` reports for one.
    struct motion_site_list motion;
    // Each `var()` whose fallback the loader dropped (LLP 1153 D6): one warning says them.
    struct syntax_span_slice_pair_list var_fallbacks;
};

// One name a `use` brought: where it is written, and the declaration it means, by namespace and
// program-unique name.
struct sources_import {
    struct syntax_span span;
    enum scope_kind kind;
    struct slice name;
};

// One source a compilation reads (LLP 1091 D10).
struct sources_source {
    // Its canonical path, or its `exact:` name.
    struct slice path;
    // Where it came from.
    struct resolve_origin origin;
};

// A package a `use` reached: the name it was reached by, and where it is.
struct sources_package {
    // The name `use` wrote.
    struct slice name;
    // Its version, as its `package.json` says.
    struct slice version;
    // Its directory, canonical.
    struct slice root;
    // Its `package.json`, canonical.
    struct slice manifest;
};

struct members_part_list {
    struct members_part *at;
    uint32_t count, room;
};

// One loaded file and, for each of its `use` lines, the file it names.
struct sources_unit {
    struct ast_file file;
    struct file_ref_summary *summary;
    struct size_list targets;
    // What its components' `members` lines loaded (LLP 1091.002).
    struct members_part_list parts;
};

struct sources_unit_list {
    struct sources_unit *at;
    uint32_t count, room;
};

struct use_fix_list {
    struct use_fix *at;
    uint32_t count, room;
};

// The syntax refusals of every source the loader read, and the names the refused declarations and
// members declared.
struct refused_refused {
    struct compile_error_list errors;
    // Refusals from the independent check for undeclared data words.
    struct compile_error_list data_words;
    // With the source each was refused in.
    struct u32_hidden_pair_list hidden;
    // A source whose declarations could not all be told apart: nothing after the syntax is
    // checked.
    bool whole;
};

struct size_package_requirements_option_map {
    struct size_package_requirements_option_map_entry *at;
    uint32_t count, room;
};

struct size_size_package_step_pair_map {
    struct size_size_package_step_pair_map_entry *at;
    uint32_t count, room;
};

struct loader {
    struct compile_cx *cx;
    struct file_load file_load;
    struct slice app_root;
    struct slice manifest_root;
    // The root file as it was named: one linked into the app's tree is named where the link
    // sits (`linked_home`).
    struct slice root_given;
    struct sources_sources sources;
    struct slice_list active;
    struct sources_unit_list units;
    struct slice_size_map cache;
    // What `scope` found each file lacks, when it refused for that.
    struct use_fix_list fixes;
    // Every `use` edge §21's fixes would add, `(from, to)`: a cycle may be two new edges,
    // neither on disk yet.
    struct size_size_pair_list proposed;
    // Each unit's declarations as written, before renaming, for §21's fixes to judge what a
    // `use` would bring.
    struct scope_kind_slice_pair_list_list declared;
    // The app's duration and easing tokens (LLP 1121 D3), written into the motion rows before
    // scoping.
    struct slice_slice_pair_list motion;
    // The app's tokens as a `var()` names them (LLP 1153 D6), once its design is read: each
    // file's style rows are written with them before scoping.
    struct var_tokens_tokens_option vars;
    // The syntax refusals of the files read so far, resolved.
    struct refused_refused refused;
    // Whether a file's `use` or `members` line that refuses is passed over, to read every
    // file the others name (`read_all`).
    bool keep_going;
    struct compile_error_list edge_errors;
    struct preflight_diagnostic_list declaration_diagnostics;
    struct declaration_files declaration_files;
    // Whether another target can make other package calls: a condition on the platform left
    // out one of them, or a file is chosen for the platform.
    bool leaves_out_calls;
    struct size_package_requirements_option_map package_metadata;
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option imports;
    struct size_size_package_step_pair_map package_paths;
};

// One TypeScript file the data module reaches, kept for the `exact:secrets` checks.
struct walked {
    struct slice file;
    struct slice text;
    // The first import of `exact:secrets` itself, also a dynamic one.
    /* external oxc_span::span::Span */ void *direct;
    // Each local import specifier and the file it resolves to.
    struct slice_slice_pair_list local;
};

// What a TypeScript file exports by name and through `export *`.
struct exports {
    struct slice_set names;
    struct slice_list files;
    struct slice_slice_pair_list packages;
};

// Runtime imports are expression and module nodes. TypeScript import types use separate AST
// nodes, including when nested in a type query.
struct imported_names {
    bool all;
    struct slice_set names;
    struct slice_set types;
    // Names read from a namespace import or requested through `export *`, or `WHOLE`.
    struct slice_set members;
#if CONTRACT_TS_IMPORTS
    bool star;
#endif
};

struct entry_source {
    struct slice key;
    struct slice text;
};

struct validated_entry {
    struct directory directory;
    struct slice root;
    struct slice path;
    struct slice key;
};

// What `read` finds.
struct library_library {
    // The identities (`<package>/<file>#<Name>`) of the exported library components.
    struct slice_list components;
    // Each file read to find them: a build input.
    struct slice_list read;
    // The library packages' names.
    struct slice_list packages;
};

// A library package, as its re-exports are followed.
struct library_package {
    struct slice name;
    struct slice root;
    struct slice_list roots;
    const struct json *manifest;
};

// A `members` line and the file it loaded.
struct members_part {
    // The listing component, by its index in its file.
    size_t component;
    // The line, by its index among the component's.
    size_t line;
    // The members file's unit.
    size_t unit;
};

struct resolve_resolved_option {
    bool some;
    struct resolve_resolved value;
};

// The file a `use` line loads.
struct platform_selected {
    struct resolve_resolved resolved;
    // The specifier that names it from the importing file.
    struct slice specifier;
    // The file the line names, when the target's sibling replaces it.
    struct resolve_resolved_option interface;
};

// One entry of the app, as admission loads it.
struct driver_sources_platform_entry {
    struct slice root;
    struct slice path;
    struct slice key;
    struct slice src;
    struct bool_slice_list_pair roots;
    struct slice_option data_module;
};

// The package calls that the components of an entry reach.
struct entry_calls {
    // Every arm's.
    struct slice_syntax_span_map written;
    // Those that the target runs, if conditions on its platform leave out an arm (LLP
    // 1258.003 D4).
    struct slice_syntax_span_map_option run;
};

struct sources_source_list {
    struct sources_source *at;
    uint32_t count, room;
};

// `graph_base`'s result: the Contract sources loaded and scoped, and what the rest of the graph
// is folded from.
struct graph_base {
    struct slice root_key;
    struct sources_sources sources;
    // The loaded sources, the root first.
    struct sources_source_list base;
    struct svg_images images;
    // The Contract components' params, before scoping.
    struct param_token_list params;
    // The components' identities before scoping (the compile load's), and after.
    struct slice_list loaded_identities;
    struct slice_list identities;
    struct compile_error_list errors;
    // The app's directory, which the library's files are read by (LLP 1139 D0: a private
    // package's, only where its design is, so read with the designs).
    struct slice app_root;
};

// One line a file needs: an existing `use` line rewritten with the names it lacks (`line`,
// one-based), or a new one.
struct use_line {
    // The existing line it replaces; `None` for a line to add.
    struct u32_option line;
    // The line in full, `use A, B from "./f.contract"`.
    struct slice text;
};

struct use_line_list {
    struct use_line *at;
    uint32_t count, room;
};

// What one file lacks, and the refusal that says so.
struct use_fix {
    // The file's unit.
    size_t unit;
    struct slice path;
    struct use_line_list lines;
    // Names no line can bring by rule, each with why.
    struct slice_list unresolved;
    // The units the lines name: the edges writing them adds.
    struct size_list brings;
    struct compile_error error;
};

struct element_attr_list {
    struct element_attr *at;
    uint32_t count, room;
};

// An authored view element: its tag and each attribute it was written with.
struct elements_element {
    struct slice tag;
    struct syntax_span span;
    struct slice_option component;
    struct element_attr_list attrs;
};

struct element_attr {
    struct slice name;
    struct syntax_span span;
    // A string literal value and where it is, quotes included.
    struct slice_syntax_span_pair_option string;
};

// The checker's types, as the printer reads a plan's, each shape by the name TypeScript knows it
// by.
struct driver_types_checked {
    const struct types_shapes *shapes;
    struct slice_slice_map aliases;
};

// How a terminal entry admits a style row.
enum terminal_admission : uint8_t {
    // Lengths in cells only.
    TERMINAL_ADMISSION_CELL,
    // As everywhere.
    TERMINAL_ADMISSION_ADMIT,
    // Approximated by the host (colour depth, weight, border widths).
    TERMINAL_ADMISSION_QUANTIZE,
};

struct driver_terminal_scope {
    struct slice_ast_attr_list_map styles;
    struct slice_forma_measure_value_list_map tokens;
};

struct warnings_finding_compile_error_list {
    struct warnings_finding_compile_error *at;
    uint32_t count, room;
};

// The compiler's termination evidence for an admitted app plan.
struct termination {
    // Visits by kind compared to the plan's own body tables.
    struct coverage coverage;
    // Sites with list-step work.
    size_t list_sites;
    // Distinct bytecode sites where a list may be iterated.
    size_t list_loops;
    // Keyed render loops checked.
    size_t render_loops;
    // Largest per-evaluation step bound among the checked sites.
    uint64_t max_list_steps;
    // Largest per-render row bound across the checked loops.
    uint64_t max_render_rows;
    // Distinct list types declaring a maximum in the plan.
    size_t declared_maxima;
    // Only an `outlet` takes every retained visit, so no edit of the app bounds their number.
    bool outlet_visits;
    // Advisory warnings that keep the fact open.
    struct warnings_finding_compile_error_list warnings;
};

struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map {
    struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_entry *at;
    uint32_t count, room;
};

// The places one cause leaves open, and what an edit can do about it.
struct termination_open {
    bool editable;
    // The warning at each site, file, line and column.
    struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map places;
    struct slice_list advice;
    // Where it takes the fewest rows to pass the limit.
    struct warnings_stop_ref_slice_pair_option stop;
    // Other inputs without a limit, each at some of these places and at no other.
    struct slice_list also;
};

// Compile-time evaluation traps on reads of mutable state, resources and host data. Assertions
// and static pages may read constant locale slots and `@data_*` derives (LLP 1223.002 D1, LLP
// 1234 D4, LLP 1235 D1). Delays may follow root derives up to the evaluator's call depth limit
// (LLP 1172.013 E11).
struct pure_assert_scope {
    const struct plan *plan;
    struct u32_plan_value_map derive_cache;
    struct size_option delay_depth;
};

enum static_data_read_error_kind : uint8_t {
    STATIC_DATA_READ_ERROR_OUTSIDE_POLICY_ROOT,
    STATIC_DATA_READ_ERROR_TOO_LARGE,
    STATIC_DATA_READ_ERROR_IO,
};
// Failure modes for bounded static-data reads under optional `WorkspacePolicy`.
struct static_data_read_error {
    enum static_data_read_error_kind kind;
    union {
        struct {
            size_t limit;
        } too_large;
        struct slice io;
    };
};

// A warning and what `exact verify` needs to list each of its causes once.
struct warnings_finding_compile_error {
    // The warning at its site.
    struct compile_error error;
    // What the app evaluates there, such as "derive `count`".
    struct slice site;
    // Each missing bound that the warning names. Empty when the message says it all.
    struct warnings_cause_list causes;
    // What passing the list-step limit does. `None` for a warning about rows alone.
    struct warnings_stop_option stop;
};

struct lowered_plan_sites_option_pair_compile_error_list_result {
    bool ok;
    union {
        struct lowered_plan_sites_option_pair value;
        struct compile_error_list error;
    };
};

struct component_locations_option {
    bool some;
    struct component_locations value;
};

struct plan_source_map_pair {
    struct plan first;
    struct source_map second;
};

struct ast_file_sources_sources_pair {
    struct ast_file first;
    struct sources_sources second;
};

struct ast_file_sources_sources_pair_compile_error_list_result {
    bool ok;
    union {
        struct ast_file_sources_sources_pair value;
        struct compile_error_list error;
    };
};

struct slice_event_stream_pair {
    struct slice first;
    struct event_stream second;
};

struct map_declaration_slice_pair {
    enum map_declaration first;
    struct slice second;
};

struct slice_u8_x32_pair_driver_cache_entry_slice_pair {
    struct slice_u8_x32_pair first;
    struct driver_cache_entry_slice second;
};

struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option {
    bool some;
    struct slice_u8_x32_pair_driver_cache_entry_slice_pair value;
};

struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair {
    struct slice_u8_x32_pair first;
    struct driver_cache_entry_cached_file_unit second;
};

struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option {
    bool some;
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair value;
};

struct diagnostic_fix_option {
    bool some;
    struct diagnostic_fix value;
};

struct text_replacement_option {
    bool some;
    struct text_replacement value;
};

struct slice_legacy_setting_map {
    struct slice_legacy_setting_map_entry *at;
    uint32_t count, room;
};

struct paren_list {
    struct paren *at;
    uint32_t count, room;
};

struct lit_list {
    struct lit *at;
    uint32_t count, room;
};

struct lit_list_option {
    bool some;
    struct lit_list value;
};

struct grants_device_list {
    struct grants_device *at;
    uint32_t count, room;
};

struct source_map_option {
    bool some;
    struct source_map value;
};

struct lowered_plan_source_map_option_pair {
    struct lowered_plan first;
    struct source_map_option second;
};

struct unit_compile_error_list_result {
    bool ok;
    union {
        struct compile_error_list error;
    };
};

struct unit_compile_error_list_result_checked_diagnostics_pair {
    struct unit_compile_error_list_result first;
    struct checked_diagnostics second;
};

struct captured_manifest_option {
    bool some;
    struct captured_manifest value;
};

struct web_auth_option {
    bool some;
    struct web_auth value;
};

struct schema_option {
    bool some;
    struct schema value;
};

struct slice_package_entry_map {
    struct slice_package_entry_map_entry *at;
    uint32_t count, room;
};

struct package_use_list {
    struct package_use *at;
    uint32_t count, room;
};

struct package_view_list {
    struct package_view *at;
    uint32_t count, room;
};

struct slice_package_view_pair_list {
    struct slice_package_view_pair *at;
    uint32_t count, room;
};

struct slice_package_view_pair {
    struct slice first;
    struct package_view second;
};

struct package_view_ref_slice_slice_pair_field_default_map_pair {
    const struct package_view *first;
    struct slice_slice_pair_field_default_map second;
};

struct unreadable_option {
    bool some;
    struct unreadable value;
};

struct package_design_option {
    bool some;
    struct package_design value;
};

struct slice_slice_pair_imported_names_map {
    struct slice_slice_pair_imported_names_map_entry *at;
    uint32_t count, room;
};

struct size_package_step_pair {
    size_t first;
    struct package_step second;
};

struct ast_file_compile_error_list_result {
    bool ok;
    union {
        struct ast_file value;
        struct compile_error_list error;
    };
};

struct ast_file_compile_error_list_result_sources_sources_pair {
    struct ast_file_compile_error_list_result first;
    struct sources_sources second;
};

struct sources_package_list_slice_list_pair {
    struct sources_package_list first;
    struct slice_list second;
};

struct design_source_sources_package_pair_list {
    struct design_source_sources_package_pair *at;
    uint32_t count, room;
};

struct design_source_sources_package_pair {
    struct design_source first;
    struct sources_package second;
};

struct slice_termination_open_pair_list {
    struct slice_termination_open_pair *at;
    uint32_t count, room;
};

struct slice_termination_open_pair {
    struct slice first;
    struct termination_open second;
};

struct sites_ref_sources_sources_ref_pair {
    const struct sites *first;
    const struct sources_sources *second;
};

struct apple_only_x13 {
    struct apple_only at[13];
};

struct size_web_provider_slice_result_map {
    struct size_web_provider_slice_result_map_entry *at;
    uint32_t count, room;
};

struct web_provider_option {
    bool some;
    struct web_provider value;
};

struct slice_selected_declaration_pair {
    struct slice first;
    struct selected_declaration second;
};

struct slice_selected_declaration_pair_option {
    bool some;
    struct slice_selected_declaration_pair value;
};

struct watch_entry_option {
    bool some;
    struct watch_entry value;
};

struct size_size_pair_members_part_list_map {
    struct size_size_pair_members_part_list_map_entry *at;
    uint32_t count, room;
};

struct bool_compile_error_pair_list {
    struct bool_compile_error_pair *at;
    uint32_t count, room;
};

struct compile_error_list_bool_compile_error_pair_list_pair {
    struct compile_error_list first;
    struct bool_compile_error_pair_list second;
};

struct bool_compile_error_pair {
    bool first;
    struct compile_error second;
};

struct lowered_plan_source_map_option_pair_compile_error_list_result {
    bool ok;
    union {
        struct lowered_plan_source_map_option_pair value;
        struct compile_error_list error;
    };
};

struct sources_unit_ref_list {
    const struct sources_unit **at;
    uint32_t count, room;
};

struct preflight_operation_ref_list {
    const struct preflight_operation **at;
    uint32_t count, room;
};

struct widget_list {
    struct widget *at;
    uint32_t count, room;
};

struct manifest_slice_preflight_diagnostic_list_u8_list_tuple {
    struct manifest first;
    struct slice second;
    struct preflight_diagnostic_list third;
    struct u8_list fourth;
};

struct size_package_use_pair_list {
    struct size_package_use_pair *at;
    uint32_t count, room;
};

struct size_package_use_pair {
    size_t first;
    struct package_use second;
};

struct activity_list {
    struct activity *at;
    uint32_t count, room;
};

struct requirements_ref_list {
    const struct requirements **at;
    uint32_t count, room;
};

struct manifest_ref_slice_u8_list_triple {
    const struct manifest *first;
    struct slice second;
    struct u8_list third;
};

struct manifest_u8_list_pair {
    struct manifest first;
    struct u8_list second;
};

struct u32_u32_u32_option_image_sources_part_tuple {
    uint32_t first;
    uint32_t second;
    struct u32_option third;
    enum image_sources_part fourth;
};

struct apple_only_list {
    struct apple_only *at;
    uint32_t count, room;
};

struct u8_u64_pair_development_location_map_entry {
    struct u8_u64_pair key;
    struct development_location value;
};

struct size_endorsed_list_map_entry {
    size_t key;
    struct endorsed_list value;
};

struct slice_package_view_map_entry {
    struct slice key;
    struct package_view value;
};

struct slice_u8_x32_pair_driver_cache_entry_slice_map_entry {
    struct slice_u8_x32_pair key;
    struct driver_cache_entry_slice value;
};

struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_entry {
    struct slice_u8_x32_pair key;
    struct driver_cache_entry_cached_file_unit value;
};

struct u8_x32_driver_cache_entry_design_shared_map_entry {
    struct u8_x32 key;
    struct driver_cache_entry_design_shared value;
};

struct slice_slice_legacy_setting_map_map_entry {
    struct slice key;
    struct slice_legacy_setting_map value;
};

struct slice_legacy_setting_map_entry {
    struct slice key;
    struct legacy_setting value;
};

struct slice_requirements_map_entry {
    struct slice key;
    struct requirements value;
};

struct slice_schema_rule_map_entry {
    struct slice key;
    struct schema_rule value;
};

struct slice_package_entry_map_entry {
    struct slice key;
    struct package_entry value;
};

struct slice_slice_pair_imported_names_map_entry {
    struct slice_slice_pair key;
    struct imported_names value;
};

struct slice_u8_x32_pair_cached_file_unit_map_entry {
    struct slice_u8_x32_pair key;
    struct cached_file_unit value;
};

struct size_package_requirements_option_map_entry {
    size_t key;
    struct package_requirements_option value;
};

struct size_size_package_step_pair_map_entry {
    size_t key;
    struct size_package_step_pair value;
};

struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_entry {
    struct bool_bool_pair_slice_u32_u32_slice_tuple key;
    const struct compile_error *value;
};

struct size_web_provider_slice_result_map_entry {
    size_t key;
    struct web_provider_slice_result value;
};

struct size_size_pair_members_part_list_map_entry {
    struct size_size_pair key;
    struct members_part_list value;
};

struct slice_size_pair_option_percentages_property_map_entry {
    struct slice_size_pair_option key;
    struct percentages_property value;
};

#include "support.h"

// ---- contract/syntax/src/inline/owned.rs -------------------------------------------------------

// Run `compile` on `file`. If that is refused, share every retained call and return what
// `compile` says then. So a file is never refused because `expand_prepared` inlined some of its
// calls.
bool owned_or_shared_lowered_plan_sites_option_pair_compile_error_list_result_compile_error_list(const struct ast_file *file, bool (*compile)(void *context, const struct ast_file *, struct lowered_plan_sites_option_pair_compile_error_list_result *out, struct compile_error_list *error), void *context, struct lowered_plan_sites_option_pair_compile_error_list_result *out, struct compile_error_list *error);
// Run `compile` on `file`. If that is refused, share every retained call and return what
// `compile` says then. So a file is never refused because `expand_prepared` inlined some of its
// calls.
bool owned_or_shared_plan_compile_error_list(const struct ast_file *file, bool (*compile)(void *context, const struct ast_file *, struct plan *out, struct compile_error_list *error), void *context, struct plan *out, struct compile_error_list *error);
// ---- contract/cli/src/admission_sites.rs -------------------------------------------------------

struct size_list admission_sites_cache_only_images(const struct plan *plan);
// A cut in the middle needs one plain line, and a host that draws it.
struct compile_error_list admission_sites_middle_ellipsis_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
// The values that a target has no way to draw. The engine gives a corner that follows the box
// around its radius, but a browser has no such value, and a terminal draws no arc. The room
// between the lines of a font is the paragraph's own setting on Apple's platforms.
struct compile_error_list admission_sites_value_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
// A button in the menu bar or the tray has no place in a window that these rows could change.
struct compile_error_list admission_sites_status_place_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
// The iOS and web tools name these with their own keys.
struct compile_error_list admission_sites_drag_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
struct compile_error admission_sites_alert_checkbox_refusal(struct slice target, struct syntax_span span);
struct compile_error_list admission_sites_writing_mode_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
// The core lays out no columns, so it has no use for the rules that break boxes across them.
struct compile_error_list admission_sites_column_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
// What a press gives a named child. macOS shows the resting style, as it does for the press of an
// element itself.
struct compile_error_option admission_sites_pressed_child_refusal(const struct plan *plan, struct slice target, const struct source_map *map);
// iOS and Android show one press on an element, and give a child one factor for both axes.
struct compile_error_option admission_sites_second_press_refusal(const struct plan *plan, struct slice target, const struct source_map *map);
void admission_sites_check_layout_and_press(const struct plan *plan, struct slice target, const struct source_map *map, struct compile_error_list *errors);
void admission_sites_check_node_features(const struct plan *plan, struct slice target, const struct source_map *map, struct compile_error_list *errors);
struct compile_error_option admission_sites_route_result_refusal(const struct plan *plan, struct slice target, const struct sites *sites);
struct compile_error_option admission_sites_system_spacing_error(struct slice target, struct syntax_span span);
// A look of a grouped list that the platform has and Exact does not draw there.
struct compile_error_option admission_sites_list_look_error(struct slice target, struct slice word, struct syntax_span span);
struct compile_error_option admission_sites_section_reorder_error(struct slice target, struct syntax_span span);
struct compile_error_list admission_sites_image_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
struct compile_error source_map_return_default_error(struct slice target, struct syntax_span span);
// Name each authored construct that `target` cannot run.
bool source_map_check_host_support(const struct source_map *self, struct slice target, const struct plan *plan, struct compile_error_list *error);
// Resolve a host style key that already names the node that rejected it.
struct slice_syntax_span_pair_option source_map_named_binding_source(const struct source_map *self, size_t index, struct slice name);
// Each authored call once, including uses of an imported alias.
struct slice_syntax_span_pair_set source_map_call_sites(const struct source_map *self, const struct plan *plan, struct u32_list actions, bool (*matches)(void *context, struct bytecode_instruction, struct str_id), void *context);
// ---- contract/cli/src/assert_scenarios.rs ------------------------------------------------------

extern const struct slice_list ASSERT_SCENARIOS_NAV_VERBS;
bool pure_scope_slot(struct pure_scope *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
bool pure_scope_derive(struct pure_scope *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
struct core_eval_step_list_option pure_scope_executable(const struct pure_scope *self, uint32_t id);
struct u16_option pure_scope_cut(const struct pure_scope *self, struct u32_option region);
bool pure_scope_param(const struct pure_scope *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
bool pure_scope_store(struct pure_scope *self, uint32_t slot, struct plan_value val, size_t pc, struct trap *error);
bool pure_scenario_boot(struct plan plan, struct pure_scenario *out, struct slice *error);
const struct plan_value *pure_scenario_slot(const struct pure_scenario *self, struct slice name);
const struct plan_value *pure_scenario_derive(const struct pure_scenario *self, struct slice name);
bool pure_scenario_act(struct pure_scenario *self, struct slice name, struct plan_value_list params, struct slice *error);
// Evaluate every top-level `assert Component(...) { do ...; expect ... }` scenario in
// `checked.file`. Fast-paths with zero allocations when none are declared (`P9`).
bool assert_scenarios_eval_scenarios(const struct types_checked *checked, struct compile_error_list *error);
bool assert_scenarios_eval_one(const struct types_checked *checked, const struct assert_scenario_decl *sc, struct compile_error *error);
bool assert_scenarios_check_action_body_purity(const struct ast_component *target, struct slice action_name, struct slice_set action_props, struct syntax_span span, struct slice_set *visited, struct compile_error *error);
bool assert_scenarios_check_stmts_purity(const struct ast_component *target, struct stmt_list stmts, struct slice action_name, struct slice_set action_props, struct syntax_span span, struct slice_set *visited, struct compile_error *error);
bool assert_scenarios_expr_uses_route(const struct expr *expr, struct slice rslot);
bool assert_scenarios_stmts_use_route(struct stmt_list stmts, struct slice rslot);
struct slice_option assert_scenarios_find_lifted_derive(const struct plan *plan, struct slice orig);
struct slice_option assert_scenarios_find_lifted_action(const struct plan *plan, struct slice orig);
struct slice_plan_value_pair_list assert_scenarios_snapshot_slots(const struct pure_scenario *runner, struct slice_slice_pair_list slot_pairs);
struct slice assert_scenarios_format_snapshot(struct slice_plan_value_pair_list slots);
struct slice assert_scenarios_format_slot_diff(struct slice_plan_value_pair_list before, struct slice_plan_value_pair_list after);
bool assert_scenarios_value_is_finite(const struct plan_value *val);
bool assert_scenarios_check_state_invariants(const struct ast_file *file, struct slice comp_name, struct slice_plan_value_pair_list slots, size_t turn, struct slice action, struct syntax_span span, struct compile_error *error);
// ---- contract/cli/src/assert_scenarios/wrapper.rs ----------------------------------------------

struct ast_file_size_size_map_pair wrapper_build_wrapper_file(const struct types_checked *checked, size_t target_idx, const struct assert_scenario_decl *sc);
struct type_expr wrapper_ty_to_type_expr(const struct types_ty *ty, struct syntax_span span);
struct expr wrapper_subst_expr(const struct expr *expr, struct slice_expr_ref_map map);
// ---- contract/cli/src/bake/facts.rs ------------------------------------------------------------

bool facts_page_answer(const struct plan *plan, uint32_t shape, struct slice_option target, struct plan_value *out, struct slice *error);
// ---- contract/cli/src/cache.rs -----------------------------------------------------------------

const struct cache_lowered *session_cache_reuse_lowered(struct session_cache *self, const struct ast_file *file, const struct lowered_key *key);
struct file_load session_cache_file_load(const struct session_cache *self);
// Parse `src` cleanly using the Layer 1 content-addressed `FileUnitCache`, remapping spans to
// `source_id`. Files with syntax errors bypass the cache so partial recovery diagnostics remain
// identical to a cold parse.
bool session_cache_parse_unit(struct session_cache *self, struct file_load *load, struct slice path, struct slice src, uint32_t source_id, struct ast_file_file_ref_summary_shared_pair *out, struct partial *error);
// Intern UTF-8 static data text by `(canonical_path, sha256(bytes))`, guaranteeing
// unchanged-mtime edits with changed content always invalidate the cache (`LLP 1243.003` D2).
bool session_cache_intern_data_bytes(struct session_cache *self, struct slice canonical_path, struct u8_list bytes, struct slice *out, struct slice *error);
struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option cache_evict_lru_slice_u8_x32_pair_cached_file_unit(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map *map);
// ---- contract/cli/src/collection.rs ------------------------------------------------------------

// The hosts that move a tile in both directions.
bool collection_drags_tiles(struct slice target);
struct lower_error collection_grid_refusal(struct slice target, struct syntax_span span);
bool collection_ported_in(struct compile_cx *cx, struct slice path, struct capture_sites capture, struct slice_option target, struct port_compiled *out, struct compile_error_list *error);
bool collection_compile_in(struct compile_cx *cx, struct slice path, struct capture_sites capture, bool collection_port, struct slice_option target, struct port_compiled *out, struct compile_error_list *error);
// ---- contract/cli/src/cx.rs --------------------------------------------------------------------

// Look up an overlaid Contract source text by canonical or raw key.
struct slice_option compile_cx_held_contract_text(const struct compile_cx *self, struct slice key);
// Whether `path` has an active design overlay.
bool compile_cx_has_design_overlay(const struct compile_cx *self, struct slice path);
// Look up the overlaid `.forma` design text for `path`.
struct slice_option compile_cx_design_text(const struct compile_cx *self, struct slice path);
// Try to parse `src` through the session's content-addressed Layer 1 cache.
struct ast_file_file_ref_summary_shared_pair_partial_result_option compile_cx_try_parse_cached(struct compile_cx *self, struct file_load *load, struct slice path, struct slice src, uint32_t source_id);
// Intern static data file bytes through the session's Layer 1 cache if present.
bool compile_cx_intern_cached_data_bytes(struct compile_cx *self, struct slice canonical_path, struct u8_list bytes, struct slice *out, struct slice *error);
// Returns the active `WorkspacePolicy` root, if any.
struct slice_option compile_cx_policy_root(const struct compile_cx *self);
// An unsaved file can have a canonical identity when its parent exists. A dangling symlink is
// still a named filesystem entry.
struct slice_option cx_missing_file_key(struct slice path);
struct slice cx_design_key(struct slice path);
// ---- contract/cli/src/declaration.rs -----------------------------------------------------------

bool declaration_read(struct slice path, struct slice text, uint32_t source_id, const struct resolve_origin *origin, struct slice_list *consulted, struct declaration_files *declarations, struct declaration_declaration *out, struct declaration_refusal *error);
// Each shape, its fields in name order: `serde_json` here keeps no key order, and none is meant,
// since a record crosses the seam by name.
bool declaration_shapes(const struct json *json, struct syntax_span span, struct ast_shape_decl_list *out, struct slice *error);
// A shape declared as a record keyed by string (LLP 1133.006 D8 item 1), `{"record": {key:
// type}}`: its keys and their types, as the Clipboard API's `ClipboardItem` maps a MIME type to
// its data. `None` for a shape of fields.
const struct json *declaration_keyed(const struct json *shape);
bool declaration_fields(const struct json *map, struct syntax_span span, struct ast_field_list *out, struct slice *error);
// One entry of `names`: a source, a send, or an event (LLP 1133.004 D6).
bool declaration_module(const struct json *entry, struct slice package, const struct json *interface, struct syntax_span span, struct module_decl *out, struct slice *error);
// A member an interface declares on another interface's name (LLP 1133.014 D10 item 1), as
// FedCM's WebIDL adds `identity` to `CredentialRequestOptions`: `"members":
// {"@exact/passkeys#get": {"identity": {"type", "answers", "origin", "foreground", "handles",
// "substitute"}}}`. It is a row of the plan for data code alone, which the runner reads when the
// owner's call carries the member's option (`memberOf`, `member`); data code calls the owner,
// never the row.
bool declaration_member_decl(struct slice owner, struct slice member, const struct json *spec, struct slice package, const struct json *interface, struct syntax_span span, struct module_decl *out, struct slice *error);
// An interface's `images`: `{"scheme", "grants", "permission"?, "owned"?}`, its scheme a
// lowercase word no host owns.
bool declaration_images_checked(const struct json *images, struct slice *error);
// Module names and package views share the interface's agent type grammar.
bool declaration_agent_words(const struct json *words, struct slice *out, struct slice *error);
// A declaration's type (LLP 1133.002 D13): `number`, `string`, `bool`, `option<T>`, `T[]`,
// `Id<T>`, `enum<a|b>`, a shape's name, `strings-key`, a key of the app's strings table,
// `handle<kind>`, the id of a native object the session holds (LLP 1133.009 D10 item 10),
// `surface`, a canvas's surface name (LLP 1133.013 D12 item 3), `color`, a CSS colour (LLP
// 1133.022 D10 item 2), `json<T>`, a value passed whole as JSON, such as a WebAuthn dictionary
// (LLP 1133.011 D10), or `handler`, a function of the data module's `tools` (LLP 1133.034 D5);
// each is a string here. `unit` answers nothing.
bool declaration_type_expr(struct slice ty, struct syntax_span span, struct type_expr *out, struct slice *error);
// Whether a value of `ty` carries bytes in every form: `bytes` itself, or a record of the
// interface's shapes with such a field, at any depth.
bool declaration_carries_bytes(const struct json *ty, const struct json *interface, struct slice_list *seen);
// `ty` without `option<…>` and a list's `[]`, and whether a list was there.
struct slice_bool_pair declaration_bare(struct slice ty);
// The paths in a call of `entry` at which a shape's name is written: an option of type
// `shape-name`, or such a field of the interface's shape an option takes, `tools[].inputSchema`.
struct json_list declaration_shape_names(const struct json *entry, const struct json *interface);
// Whether `option` is one of `entry`'s `shape-name` options.
bool declaration_names_option(const struct json *entry, struct slice option);
const struct json *declaration_object(const struct json *value);
// ---- contract/cli/src/declaration/files.rs -----------------------------------------------------

bool declaration_files_read(struct declaration_files *self, const struct resolve_resolved *resolved, struct slice app, struct slice *out, struct file_error *error);
bool declaration_files_read_at(struct declaration_files *self, struct slice root, struct slice path, struct slice *out, struct file_error *error);
bool declaration_files_capture(struct declaration_files *self, struct slice key, bool (*read)(void *context, struct slice *out, struct file_error *error), void *context, struct slice *out, struct file_error *error);
// ---- contract/cli/src/declaration/implementation.rs --------------------------------------------

bool implementation_read(struct slice path, const struct json *json, const struct resolve_origin *origin, struct slice_list *consulted, struct syntax_span span, struct ast_file *file, struct declaration_files *declarations, struct slice *error);
bool implementation_exported_owner(struct slice name, struct slice root, struct slice path, const struct json *manifest, struct slice *out, struct slice *error);
bool implementation_endorsed(struct slice root, struct declaration_files *declarations, struct endorsed_list *out, struct slice *error);
// The declared names a group's members call: each member's name, or the source a field function
// reads.
struct slice_list implementation_group_members(const struct json *json, struct slice group);
// The binding's groups (LLP 1133.011 D10 item 3): each object the binding exports, its members by
// the name the binding gives them, each a declared name, or a function over a source's field
// (`{"over": source, "field": f}`, which answers whether it is `true`). A list names its members
// as they are declared. The binding reads them; Contract names no group.
bool implementation_groups(const struct json *json, const struct ast_file *file, struct slice *error);
// ---- contract/cli/src/declaration/json.rs ------------------------------------------------------

// What `json<T>` may hold, as a refusal names it.
#define JSON_HOLDS TEXT("`json<T>` holds a shape or DOM dictionary by name, `any`, `number`, `string`, `bool` or `enum<a|b>`, or `option<T>` or `T[]` of one")
// Whether a declaration's type is `json<T>`, or an option or list of one.
bool json_is_json(const struct json *ty);
// Whether `json<held>` holds a JSON value's type, as `HOLDS` says.
bool json_holds(struct slice held);
// ---- contract/cli/src/declaration/permissions.rs -----------------------------------------------

// Refuses the first cycle among `permissions` through `grantedBy` and one target's `requires`,
// naming each step. A permission another interface declares is not followed: the runner stops at
// a name already read.
bool permissions_acyclic(struct json_list permissions, struct slice *error);
// The steps of a cycle reached from `name`, or none. `names` are the permissions being read,
// `steps` the step from each to the next.
struct slice_list_option permissions_cycle(struct slice name, struct slice_slice_pair_list (*reads)(void *context, struct slice), void *context, struct slice_list *names, struct slice_list *steps);
// ---- contract/cli/src/declaration/schema.rs ----------------------------------------------------

bool schema_read(const struct json *json, struct slice digest, struct syntax_span span, struct ast_file *file, struct slice *error);
// ---- contract/cli/src/declaration/substitute.rs ------------------------------------------------

// A name's declared substitute, and what the runner's admission reads beside it, as the plan
// carries it (LLP 1133.002 §6, D14; LLP 1133.009 D10): what the agent's runner answers with no
// implementation bound; the interface's `permission` and `grants`, the lines the app writes one
// of (D6); `implementation` where the interface is its own substitute (`"substitute":
// "implementation"`, LLP 1133.006 D8); and the name's own `origin`, `foreground` and the `when`
// that conditions them, its grant lines (`nameGrants`: a list, or a line per argument, `"*"` for
// every call), the answer's `handles`, the option a polled source's period is (`poll`), and its
// path options (`paths`), each option's `bounds`, a polled source's batch (`samples`), the canvas
// input a send `feeds`, and a send made inside the press (`gesture`). An `origin` of `"person"`
// refuses a tool or a wake `PERMISSION_DENIED`, `person-required`, in every state (LLP 1133.010
// D12).
bool declaration_substitute_substitute(const struct json *entry, const struct json *interface, struct slice *out, struct slice *error);
// One argument's grant: a line (or any of a list) the app writes when the argument is given, or a
// line whose target must be the argument's value (`{"line": "auth.passkey", "matches":
// "target"}`, LLP 1133.011 D6), with the code a refusal answers (`refuse`) and what an omitted
// argument stands for (`"omitted": "page"`: the page's host on the web; none elsewhere). A path
// through a list (`methodData[].data.merchantIdentifier`) matches each element whose fields are
// `when`'s (LLP 1133.034 D13).
bool substitute_argument_grant(const struct json *spec);
// The permission a name asks, where an interface declares several, each with the grant lines it
// covers (`"grants"`; LLP 1133.008 D6, LLP 1133.009 D3: `camera` and `microphone`). A status
// source asks its own; a name whose grants are a line per argument asks, per argument, the
// permission of that argument's line (`permissionBy`; the runtime asks the ones the call's
// arguments need), and the first as its default; a name with a list of lines asks the permission
// that covers them; a name with no lines asks none. A name may say which it asks
// (`"permission"`): one by its name, none (`false`), or `"narrowest"`, the first of its grant
// lines' that the app declares (`permissionAny`, in the order of its `grants`; LLP 1133.019 D4:
// an add asks add-only access where the app has that line).
bool substitute_permission_of(const struct json *entry, struct slice name, struct json_list permissions, struct json_option_json_json_list_triple *out, struct slice *error);
// A name whose permission is chosen by an argument's value (LLP 1133.026 D19 item 1):
// `"permissionBy": {"type": "health.{}"}` asks `health.steps` of `type="steps"`, a platform's
// word (`apple.quantityType`) before the shared option it beats; `"permissionEach": {"read":
// "health.{}"}` asks the permission of every listed value, and of every flag the call sets, in
// one ticket. Each becomes a list of `[option, template]` pairs, `permissionValue` and
// `permissionEach`, in the order the runtime tries them. A template names a declared permission
// once `{}` is filled, or one a `<prefix>.*` permission stands for.
bool substitute_permission_templates(const struct json *entry, struct slice name, struct json_list permissions, struct json *out, struct slice *error);
// ---- contract/cli/src/dials.rs -----------------------------------------------------------------

// Whether a source can use one of the words.
bool dials_named(struct slice_list texts);
// Whether `design` has a run-time dial, which `dial(…)` reads in a file that declares no `dial`.
bool dials_runtime(struct slice_option design);
// Rewrite `dial` and `setDial` in the merged `file`, and give its root the state of each run-time
// dial of the design. `words` is `named`'s answer.
bool dials_expand(struct ast_file *file, struct syntax_scope_scope_list scopes, bool words, struct compile_error_list *error);
// The plan records which dials need the host. Only the source map can locate them.
struct compile_error_list dials_refusals(const struct plan *plan, struct slice host, const struct source_map *map);
// ---- contract/cli/src/edits.rs -----------------------------------------------------------------

// Convert a 1-based `(line, col, end_col)` `Span` into clamped UTF-8 byte offsets `[start, end)`.
struct size_size_pair_option edits_span_byte_range(struct slice text, struct syntax_span span);
struct size_size_pair_option edits_indexed_range(struct slice text, struct size_list *breaks, struct syntax_span span);
struct size_size_pair edits_on_line(struct slice line, size_t start, struct syntax_span span);
struct diagnostic_fix edits_single_edit_fix(struct slice title, enum fix_applicability applicability, struct slice file, struct slice revision, struct size_size_pair span, struct slice replacement);
struct slice file_fix_cache_revision(struct file_fix_cache *self, struct slice text);
struct size_size_slice_triple_list file_fix_cache_retired(struct file_fix_cache *self, struct slice text);
// Harvest structured edits for a single `CompileError`, preferring typed `HoleInfo` over prose
// fallback when available.
struct diagnostic_fix_list edits_fixes_for_error_with_hole(const struct compile_error *error, const struct hole_info *hole, struct slice file_display, struct slice text, struct size_size_pair_option range, struct file_fix_cache *cache);
// Compute a `MachineApplicable` fix for a single file's `UseFix` lines via
// `sources::uses::apply`.
struct diagnostic_fix_option edits_use_fix_to_diagnostic_fix(struct slice file_display, struct slice orig_text, struct use_line_list lines, struct file_fix_cache *cache);
struct check_report edits_check_path_source_in(struct compile_cx *cx, struct slice path, struct slice src);
// Apply disjoint UTF-8 edits against the same source snapshot.
size_t edits_apply_replacements(struct slice *current, struct text_replacement_list edits);
struct slice edits_display_for_target(struct slice entry_display, struct slice entry_canon, struct slice candidate);
// ---- contract/cli/src/edits/picked_path.rs -----------------------------------------------------

// Add what the message names after a name or a field. A longer expression is left to the author.
struct diagnostic_fix_option picked_path_fix(const struct compile_error *error, struct slice file_display, struct slice text, struct size_size_pair arg3, struct slice revision);
// ---- contract/cli/src/edits/rewrite.rs ---------------------------------------------------------

struct size_size_slice_triple rewrite_ident_at(struct slice text, size_t start, size_t end);
struct size_option rewrite_find_matching_paren(struct slice text, size_t open);
struct size_slice_pair_option rewrite_method_form_call(struct slice text, size_t start);
struct size_size_slice_triple_option rewrite_brace_call_parens(struct slice text, size_t start);
struct size_size_slice_slice_tuple_option rewrite_exact_idiom(struct slice text, size_t start, size_t end);
bool rewrite_needs_argument_comma(struct slice prefix);
struct size_slice_pair_option rewrite_insert_virtualized_attr(struct slice text, size_t start, size_t end);
struct slice_slice_pair_option rewrite_parse_refinement_bounds(struct slice msg);
struct slice_option rewrite_extract_backticked_after(struct slice msg, struct slice prefix);
// Extract all backticked missing arm names after `"): "` from `type-match-nonexhaustive` messages
// (`missing outcome arm(s): \`Failed\`, \`Pending\``, `missing variant(s): \`Done\``, `missing
// value(s): \`"b"\``).
struct slice_list rewrite_extract_missing_match_arms(struct slice msg);
struct size_option rewrite_find_app_uses_close_bracket(struct slice text);
// Locate the insertion byte offset for a missing `match` arm, supporting both braced inline
// `match x { ... }` expressions and Slate indented `match x:` blocks (`LLP 1248`).
struct size_bool_pair_option rewrite_find_match_insert_point(struct slice text, size_t start);
// When a symbol is unresolved (`type-unknown-component`, `type-unknown-type`, etc.) and uniquely
// declared in a sibling `*.contract` file in the same directory, harvest a `MachineApplicable`
// `use <Name> from "./<sibling.contract>"` edit.
struct diagnostic_fix_option rewrite_sibling_use_fix(struct active_policy *policy, const struct compile_error *error, struct slice file_path, struct slice file_display, struct slice text, struct file_fix_cache *cache);
// ---- contract/cli/src/edits/size_prop.rs -------------------------------------------------------

// For a call that passes `style` to a component of this file without the prop: declare the prop,
// and place the style on the component's outer element. Whether calls may size a component is for
// the component to say, so these edits are never applied unasked.
struct diagnostic_fix_option size_prop_fix(const struct compile_error *error, struct slice file_display, struct slice text, struct file_fix_cache *cache);
const struct ast_component *size_prop_named(const struct ast_file *file, struct slice name);
// Where a view's one outer element is, and its attributes.
struct syntax_span_ast_attr_list_pair_option size_prop_outer(struct ast_node_list view);
struct size_prop_code size_prop_code_new(struct slice text);
bool size_prop_code_is(const struct size_prop_code *self, size_t at, struct slice word);
struct size_option size_prop_code_at(const struct size_prop_code *self, struct syntax_span span);
// The first of `ends` after `start` that no bracket encloses.
struct size_option size_prop_code_end(const struct size_prop_code *self, size_t start, bool (*ends)(void *context, struct raw_token), void *context);
// Write `added` last in the list that opens at `open` and ends at `close`.
struct text_replacement_option size_prop_code_append(const struct size_prop_code *self, size_t open, struct slice close, struct slice added);
struct text_replacement size_prop_code_insert(const struct size_prop_code *self, size_t after, struct slice text);
struct text_replacement_option size_prop_code_declare(const struct size_prop_code *self, const struct ast_component *component);
struct text_replacement_option size_prop_code_place(const struct size_prop_code *self, struct syntax_span_ast_attr_list_pair arg1);
// ---- contract/cli/src/edits/slate_legacy.rs ----------------------------------------------------

struct diagnostic_fix_option slate_legacy_fix(const struct compile_error *error, struct slice file_display, struct slice text, struct size_size_pair_option range, struct file_fix_cache *cache);
// The type checker identifies the constructor. Keep its argument spelling, including comments,
// and group a compound base before applying a postfix update or field read.
struct text_replacement_option slate_legacy_record_copy_replacement(struct slice text, struct syntax_span span);
// ---- contract/cli/src/excerpt.rs ---------------------------------------------------------------

// The line that counts the errors a report leaves out.
#define EXCERPT_MORE TEXT("contract-more-errors")
// Keep each distinct diagnostic once in first-occurrence order. Past `crate::MAX_DIAGNOSTICS`,
// one last line counts the others by id, at the first of them. Read-after-write and typed-hole
// sites are always listed. Retired spellings, which `exact fix` repairs together, are listed with
// everything beside them.
struct compile_error_list excerpt_cap_diagnostics(struct compile_error_list all);
// The ids `e` stands for, each with its number: several for the line of an earlier limit.
struct slice_size_pair_list excerpt_counted(const struct compile_error *e);
// ---- contract/cli/src/faces.rs -----------------------------------------------------------------

// Tool `i`'s signature: its name, description, consequence, modifiers, parameters by name and
// type, and the type of what it returns.
struct json faces_tool_signature(const struct plan *plan, size_t i);
// The digest of tool `i`'s signature with `face`, the manifest's face for it: hex SHA-256 of the
// two as canonical JSON.
struct slice faces_face_digest(const struct plan *plan, size_t i, const struct json *face);
// Type `ty` as text: `number`, `option<string>`, `Book{id:string}[]`.
struct slice faces_type_text(const struct plan *plan, uint32_t ty);
// `v` as JSON with every object's keys sorted.
struct slice faces_canonical(const struct json *v);
// ---- contract/cli/src/gallery.rs ---------------------------------------------------------------

// The generated source's first line: a file without it is never overwritten.
#define GALLERY_HEADER TEXT("// Generated by `contract gallery`")
// ---- contract/cli/src/grants.rs ----------------------------------------------------------------

struct compile_error_option fetch_grants_warning(const struct fetch_grants *self, const struct ast_file *file, const struct plan *plan, struct slice root);
extern const struct grants_device_list GRANTS_DEVICES;
// The app's data-module source files, TypeScript and Rust, outside build output and dependencies,
// by path (so no answer depends on `read_dir`'s order).
void grants_sources(struct slice dir, size_t depth, struct slice_list *out);
// The commands of `file`'s actions, in order, through `if`, `match` and calls.
struct slice_expr_list_syntax_span_triple_list grants_commands(const struct ast_file *file);
// The first place `file` reaches `device`: a resource reading one of its sources, else a command,
// in any action.
struct syntax_span_slice_pair_option grants_first_use(const struct ast_file *file, const struct grants_device *device);
// Kept secret names declared as literal data-module grants.
struct slice_list grants_kept_names(struct slice root);
// The warnings for `file` in the app at `root`.
struct compile_error_list grants_check(const struct ast_file *file, struct slice root, const struct strings_strings *strings);
// Each set of grant lines a native module's names the app reads or sends answer under, once, by
// its first use: the lines, where, and the call. A name's own list of lines is its set (an empty
// one, as a picker's, needs none: LLP 1133.018 D4); else its interface's.
struct slice_list_syntax_span_slice_triple_list grants_module_uses(const struct ast_file *file);
struct syntax_span_option grants_source_use(const struct ast_file *file, struct slice name, bool commands);
// ---- contract/cli/src/grants/literals.rs -------------------------------------------------------

// Words whose parenthesised condition a statement follows: a `/` after its `)` begins a regex
// (`if (x) /re/.test(s)`), where one after any other `)` divides.
extern const struct slice_list CONTROL;
// Past the regex literal opening at `i` and its flags (ECMA-262 §12.9.5: an escape takes the next
// character, and a `/` inside a class `[…]` does not close it), or `None` when it does not close
// on its line.
struct size_option literals_regex_end(struct scalar_list s, size_t i);
// ECMAScript's line terminators (ECMA-262 §12.3), each a statement boundary for automatic
// semicolon insertion and the end of a line comment.
bool literals_line_terminator(uint32_t c);
// Past the block comment opening at `i` (Rust's nest, TypeScript's do not), or `None` when it
// never closes.
struct size_option literals_block_comment_end(struct scalar_list s, size_t i, bool typescript);
// Past the Rust white space and comments from `i`: the index of the next token, or `None` when a
// block comment never closes.
struct size_option literals_rust_token(struct scalar_list s, size_t i);
// The Rust attribute whose body begins at `i` (past its `#[` or `#![`), as its tokens with white
// space and comments removed: `#![cfg /* note */ (test)]` reads `cfg(test)`. None when the
// attribute does not end.
struct slice_option literals_rust_attribute(struct scalar_list s, size_t i);
// Whether the literal `text` that ends at index `j` is joined to more text: by the macro around
// it, or by what follows past white space and comments: `+`, or another literal on the same
// statement (TypeScript ends a statement at a line terminator before one, a comment's included).
bool literals_joined(struct scalar_list s, size_t j, bool typescript, struct paren_list *parens, struct slice text);
struct size_bool_pair_option literals_tail(struct scalar_list s, size_t j, bool typescript);
bool literals_ends_grant(struct scalar_list s, size_t at, bool typescript);
struct size_option literals_ts_grant_value(struct scalar_list s, size_t at);
// The string literals of `text`, TypeScript when `typescript` and Rust otherwise, with comments
// left out; `None` when it holds a form this does not model.
struct lit_list_option literals(struct slice text, bool typescript);
// Decode the selected static grant literal before handing it to the grant grammar.
struct slice_option literals_decode_grant(struct slice text, bool typescript);
// The key (or target) each `<line> <key>` in `lits` names, for a line such as `device.camera` or
// `auth.passkey`. A line built otherwise (joined to more text, its key missing or cut short) is
// left out; `None` when no certain key remains and such a line was seen, since the grant may be
// in it.
struct slice_list_option literals_keys(struct lit_list lits, struct slice line);
// ---- contract/cli/src/lib.rs -------------------------------------------------------------------

// A warning (LLP 1116 D6): lowering's non-fatal diagnostic, which fails no build and no test and
// is reported after the refusals.
struct compile_error compile_error_warning(struct lower_error e);
struct compile_error compile_error_from_syntax_error(struct syntax_error e);
struct compile_error compile_error_from_type_error(struct type_error e);
struct compile_error compile_error_from_analyze_error(struct analyze_error error);
struct compile_error compile_error_from_lower_error(struct lower_error e);
// At most this many diagnostics from one compile, except retired spellings.
enum : size_t { MAX_DIAGNOSTICS = 20 };
// Where a warning stands among a build's: lowering's order
// (`contract_lower::warning_rank::rank`), which also chose which warnings its cap kept.
uint8_t driver_warning_rank(const struct compile_error *warning);
// The entry path's own canonical parent directory (never widened to an enclosing app).
bool driver_entry_parent(struct slice path, struct slice *out, struct compile_error_list *error);
bool driver_app_root(struct slice path, struct slice *out, struct compile_error_list *error);
struct compile_error_list compile_error_list_from_compile_error(struct compile_error e);
// ---- contract/cli/src/lowered.rs ---------------------------------------------------------------

struct unit_compile_error_list_result_checked_diagnostics_pair lowered_check_path_with_holes(struct compile_cx *cx, struct slice path, struct slice src, struct compile_error_list *warnings);
// Whether an authored test can answer this operation of an Exact package. Contract compiles
// `writeText` to a command, which a session runs itself.
bool lowered_answers_in_tests(struct slice package, struct slice operation, struct slice request);
bool lowered_compile_publication_in(struct compile_cx *cx, struct slice path, struct slice_option app, struct capture_sites capture, bool port, struct slice_option target, struct compile_error_list *warned, struct captured_manifest_option captured, struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error);
bool lowered_compile_loaded_lowered(struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file, struct sources_sources sources, struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple target, struct compile_error_list *warned, struct refused_refused *refused, struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error);
bool lowered_compile_loaded_once(struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file, struct sources_sources sources, struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple arg5, struct compile_error_list *warned, struct u32_u32_u32_u32_tuple_hole_info_map *holes_out, struct refused_refused *refused, struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error);
// The collection envelope of `plan`, which the checks after lowering changed.
bool lowered_enveloped(struct slice path, struct plan plan, const struct collection_plan *collection, struct u8_list original, struct lowered_plan *out, struct compile_error_list *error);
// The plan of a compile whose target has no collection port: such a compile refuses a collection
// before lowering.
struct plan_sites_option_pair lowered_ordinary(struct lowered_plan_sites_option_pair arg0);
bool lowered_compile_file_lowered_with_holes(struct compile_cx *cx, const struct ast_file *file, struct slice_option_json_ref_pair assets, struct strings_strings *strings, struct capture_sites_profile_bool_component_tier_tuple target, struct compile_error_list *warned, bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context, struct u32_u32_u32_u32_tuple_hole_info_map *holes_out, struct slice_option_bool_pair targets, struct slice_declared_view_map declared_views, struct lowered_plan_sites_option_pair *out, struct compile_error_list *error);
// Run `compile` on `file` through `contract_syntax::inline::or_shared`. A call with a key cannot
// expand. If the file is refused because such a call lost its frame, compile it again without the
// checks that keep other components inline for a value of their caller. If a call still loses its
// frame, compile it as at first, for the errors and warnings of that compile.
bool lowered_or_keyed_lowered_plan_sites_option_pair_compile_error_list_result(const struct ast_file *file, bool (*compile)(void *context, const struct ast_file *, struct lowered_plan_sites_option_pair_compile_error_list_result *out, struct compile_error_list *error), void *context, struct lowered_plan_sites_option_pair_compile_error_list_result *out, struct compile_error_list *error);
// Run `compile` on `file` through `contract_syntax::inline::or_shared`. A call with a key cannot
// expand. If the file is refused because such a call lost its frame, compile it again without the
// checks that keep other components inline for a value of their caller. If a call still loses its
// frame, compile it as at first, for the errors and warnings of that compile.
bool lowered_or_keyed_plan(const struct ast_file *file, bool (*compile)(void *context, const struct ast_file *, struct plan *out, struct compile_error_list *error), void *context, struct plan *out, struct compile_error_list *error);
// ---- contract/cli/src/lowered/host_checks.rs ---------------------------------------------------

// The attribute's value if it is a literal string.
struct slice_option host_checks_word(struct ast_attr_list attrs, struct slice name);
// A host pairs a selection action with the editor before it, because the scene carries no
// authored ids (LLP 1253.001 D1).
bool host_checks_selection_actions(const struct ast_file *file, struct slice_option host, struct lower_error *error);
// An iOS app with collections opens only at its first page, so its icon has no menu. `dock` keeps
// the row for the Mac (LLP 1133.023 D1).
bool host_checks_icon_rows(const struct ast_file *file, struct slice_option host, struct lower_error *error);
// AppKit shows a command with `alternate` in the place of the one above it while Option is held.
// It folds two neighbours that have one key and differ in Option alone (LLP 1253.001 D1).
bool host_checks_alternates(const struct ast_file *file, struct lower_error *error);
// A host without a native sidebar refuses the literal placement. A value that follows
// `page.platform` can name it for another host.
bool host_checks_sidebar_tabs(const struct ast_file *file, struct slice_option host, struct lower_error *error);
// Only the web has a control for a `select` of several values.
bool host_checks_multiple_selects(const struct ast_file *file, struct slice_option host, struct lower_error *error);
// ---- contract/cli/src/lowered/selected.rs ------------------------------------------------------

// Compile a loaded program. When its target leaves out some arms, the whole program is compiled
// first, for no host: that checks every arm as a check without a host does (LLP 1258.003 D4).
// `exact check` checks and then admits in one session: its check is the compile for no host, and
// its admission takes the selected program from it. A target that refuses only the selected
// program compiles the whole one: a route can name a scroller of an arm that is left out. What
// only the target warns about comes from the admission then.
bool selected_compile_loaded_lowered_with_holes(struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file, struct sources_sources sources, struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple target, struct compile_error_list *warned, struct u32_u32_u32_u32_tuple_hole_info_map *holes_out, struct refused_refused *refused, struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error);
// Write the types that `checked` inferred into the declarations of `selected` that name none. An
// arm that is left out can hold the only call or write that settles one.
void selected_declare_inferred_types(struct ast_file *selected, const struct types_checked *checked);
// ---- contract/cli/src/manifest.rs --------------------------------------------------------------

bool manifest_read_manifest(struct active_policy *policy, struct slice root, struct slice path, struct u8_list_option *out, struct slice *error);
// The standalone iOS host links the passive update observer only on request.
bool manifest_frame_health_core(const struct manifest *self);
// Sources that share one retained realm. The manifest schema fixes its lifetime.
struct slice_list manifest_data_actor(const struct manifest *self);
// Nonempty app.json tables that select a Rust renderer.
struct slice_list manifest_rust_drawing_keys(const struct manifest *self);
// Restrict retained realms to standalone development hosts (LLP 1192 D1).
bool manifest_admit_data_actor(const struct manifest *self, bool standalone_apple, bool development, struct slice *error);
// App-owned packages linked ahead of use in the primary executable.
struct slice_list manifest_linked_locals(const struct manifest *self);
bool manifest_check_sockets(const struct manifest *self, const struct ast_file *file, struct slice_option host, bool web, struct lower_error *error);
// The actions of the root component that app.json starts.
struct slice_list manifest_started_actions(const struct manifest *self);
bool manifest_event_streams(const struct manifest *self, const struct ast_component *root, struct slice_event_stream_pair_list *out, struct slice *error);
// `app.json` in `app_dir`, or the derived defaults: `com.exact.<name>` and the directory's name
// capitalized.
bool manifest_read(struct slice app_dir, struct manifest *out, struct slice *error);
bool manifest_read_with_source(struct slice app_dir, struct manifest_u8_list_pair *out, struct slice *error);
bool manifest_read_with_source_in(struct slice app_dir, struct active_policy *policy, struct manifest_u8_list_pair *out, struct slice *error);
struct slice manifest_error_message(struct preflight_diagnostic_list errors);
struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect(struct slice app_dir);
struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect_captured(struct slice app_dir, struct captured_manifest_option captured);
// Whether a placeholder or a served collection reads one answer from the source `name`.
bool manifest_previews(const struct ast_file *file, struct slice name);
// ---- contract/cli/src/manifest/activities.rs ---------------------------------------------------

// Read activities with the same identifier and literal-label rules as widgets.
bool manifest_live_activities(const struct manifest *self, struct activity_list *out, struct slice *error);
// ---- contract/cli/src/manifest/auth.rs ---------------------------------------------------------

// Read and validate the sign-in configuration when the manifest selects an auth kind.
bool manifest_auth(const struct manifest *self, struct auth_manifest_option *out, struct slice *error);
bool manifest_provider(const struct json *json, struct auth_manifest_option *out, struct slice *error);
bool auth_api_origin(struct slice value);
// `auth.web` read from the manifest `json`: none when absent, or why it is refused. All three
// operations share an account origin.
bool auth_web_auth(const struct json *json, struct web_auth_option *out, struct slice *error);
bool auth_valid_secret(struct slice name);
bool auth_whitespace(uint32_t c);
bool auth_endpoint_ok(struct slice url);
// A private-use callback (RFC 8252 §7.1): a reverse-DNS scheme, then `:/` and a nonempty path, or
// `://` and a DNS host, which some providers require of a redirect URI. The host is DNS labels
// alone, so it carries no userinfo, port or percent escape. An empty host is refused:
// `scheme:///path` names no host, and the account link reads it as `scheme:/path`.
bool auth_callback_ok(struct slice url);
// What the account link refuses of a callback's own query: a name the provider's answer carries,
// or a name twice. A name is read as the link's URL parser reads it, form-decoded, so an escaped
// spelling is the same name.
bool auth_callback_query(struct slice url, struct slice *error);
// `text` decoded as `application/x-www-form-urlencoded`: `+` is a space and `%` with two
// hexadecimal digits is a byte, read as UTF-8 with U+FFFD for each sequence that is not.
struct slice auth_form_decoded(struct slice text);
struct compile_error_option auth_missing_imported_account(struct slice root, const struct ast_file *file);
bool auth_check_unsealed_headers(struct slice host, const struct ast_file *file, const struct sources_sources *sources, struct compile_error_list *error);
bool auth_check_build(struct slice input, struct slice root, const struct ast_file *file, const struct plan *plan, const struct manifest *manifest, const struct sources_sources *sources, struct compile_error_list *error);
// ---- contract/cli/src/manifest/channels.rs -----------------------------------------------------

struct slice_list manifest_channel_ids(const struct manifest *self);
// ---- contract/cli/src/manifest/schema.rs -------------------------------------------------------

extern const struct slice SCHEMA_SOURCE;
extern thread_local struct schema_option SCHEMA;
const struct json *schema_rule_get(struct schema_rule *self);
const struct json *schema_resolve(struct slice pointer);
// JSON pointer to the Android minimum in an authored manifest.
#define MANIFEST_ANDROID_MINIMUM TEXT("/host/android/minSdkVersion")
// Locate the authored JSON token even if the same text occurs elsewhere in the manifest.
struct syntax_span_option manifest_android_minimum_span(struct u8_list bytes);
void schema_check(const struct json *value, struct issues *issues);
void schema_validate(const struct json *value, const struct json *node, struct slice at, struct issues *issues);
// ---- contract/cli/src/manifest/watch.rs --------------------------------------------------------

// Its key in the envelope's `plans` map and its file, `plans/watch.plan`.
#define WATCH_KIND TEXT("watch")
// Read `watch`, whose kind is unique with every widget and activity.
bool manifest_watch(const struct manifest *self, struct watch_entry_option *out, struct slice *error);
// ---- contract/cli/src/manifest/web_routes.rs ---------------------------------------------------

// Why a table in which routes share a URL is refused, the same for checking and publication.
struct slice_option web_routes_shared_urls_refusal(const struct plan *plan);
// The routes `web_routes.separate` names, which the web build must load separately (LLP
// 1177.022.000 D3).
bool web_routes_separate_routes(const struct json *manifest, const struct plan *plan, struct slice_list *out, struct slice *error);
// Top-level directories reserved for files written by the web publisher.
extern const struct slice_list WEB_OUTPUT_DIRECTORIES;
// Read the same declarations for Contract checking and publication.
bool web_routes_external_paths(const struct json *manifest, struct external_paths *out, struct slice *error);
// Refuse an entry that claims a path the static web host answers for a redirect or a route, and
// record the entries for link checking.
bool web_routes_admit_external_paths(struct ast_file *file, const struct json *manifest, struct slice *error);
// ---- contract/cli/src/manifest/widgets.rs ------------------------------------------------------

// Read widget entries, refusing malformed declarations.
bool manifest_widgets(const struct manifest *self, struct widget_list *out, struct slice *error);
// A label is a Swift string literal in the generated widget bundle.
struct slice_option widgets_swift_label(const struct json *value);
bool widgets_configuration(const struct json *value, struct slice at, struct configuration *out, struct slice *error);
// ---- contract/cli/src/map.rs -------------------------------------------------------------------

// SHA-256 of the final encoded plan, matching the development envelope.
struct slice map_plan_digest(struct u8_list bytes);
struct sites_ref_sources_sources_ref_pair source_map_parts(const struct source_map *self);
// The full plan and its locations for target checks, when a literal argument let the compiler
// omit an arm from the published plan.
const struct plan_source_map_pair *source_map_unpruned(const struct source_map *self);
struct source_map source_map_new(struct sites sites, struct sources_sources sources, struct slice root, struct ast_file file);
// The authored command or send source at an offset in this action's bytecode.
struct slice_syntax_span_pair_option source_map_command(const struct source_map *self, uint32_t action, size_t pc);
// Where plan node `node` was declared: its file, its first token and its last. The declaration
// runs through its last authored token, its children's included, so the range is the text an edit
// of the declaration replaces.
struct slice_syntax_span_syntax_span_pair_pair_option source_map_node(const struct source_map *self, size_t node);
// The authored attribute responsible for a binding, including a pressed-state style.
struct slice_syntax_span_pair_option source_map_binding_source(const struct source_map *self, size_t node, enum binding_kind kind, uint16_t id);
// The authored handler attribute on this node.
struct slice_syntax_span_pair_option source_map_handler_source(const struct source_map *self, size_t node, enum event_kind event);
// Resolve one admission site, falling back to the declaring node when the attribute span is
// absent. Callers expand shared bindings and calls.
struct slice_syntax_span_pair_option source_map_admission_source(const struct source_map *self, const struct plan *plan, struct admission_site site);
const struct sites_origin *source_map_style_origin(const struct source_map *self, size_t node, enum generated_style_id row);
const struct sites_written *source_map_authored_style(const struct source_map *self, const struct sites_origin *origin);
// The authored declaration of a resource, including lifted component instances.
struct slice_syntax_span_pair_option source_map_resource_source(const struct source_map *self, uint32_t id);
bool map_public_path(struct slice path);
// ---- contract/cli/src/module_events.rs ---------------------------------------------------------

// Authored attribute names eligible to bind a module event.
struct slice_list module_events_outer_event_names(const struct ast_component *component);
// Resolve event attributes through their file's scope (LLP 1091 D1/D2), bind each to its root
// action, and refuse the attribute on any other element.
void module_events_bind(struct ast_file *file, struct syntax_scope_scope_list scopes, struct compile_error_list *errors);
// Take the event attributes off `node` and the nodes under it: kept from the root's outermost
// node, refused from every other.
void module_events_take(struct ast_node *node, struct slice_size_map events, struct syntax_scope_scope_list scopes, bool outermost, struct size_ast_attr_pair_list *found, struct compile_error_list *errors);
// ---- contract/cli/src/module_scripts.rs --------------------------------------------------------

#if CONTRACT_TS_IMPORTS
// A larger file is a library, not source that the app's author wrote.
enum : uint64_t { MODULE_SCRIPTS_MAX_BYTES = 524288 };
#endif
// ---- contract/cli/src/module_targets.rs --------------------------------------------------------

// Targets accepted by the Contract build command.
extern const struct slice_list MODULE_TARGETS;
// Where the app imports the source of this name.
struct syntax_span_option module_targets_import(const struct sources_sources *sources, struct slice name);
struct package_step package_step_source(struct slice specifier);
struct package_step package_step_view(struct slice specifier);
struct package_step package_step_data(struct slice specifier, struct slice within);
struct slice_option module_targets_operation_owner(struct slice substitute);
struct slice_option module_targets_owner_of(const struct json *substitute);
struct slice module_targets_portable_path(struct slice path);
struct slice_option module_targets_relative_source_root(struct slice app, struct slice source);
struct slice_selected_declaration_pair_option module_targets_source_interface(const struct sources_sources *sources, size_t index);
// ---- contract/cli/src/module_targets/refusals.rs -----------------------------------------------

extern const struct slice_list_slice_pair REFUSALS_IOS;
extern const struct apple_only_list APPLE_ONLY;
struct compile_error_option apple_only_refusal(const struct apple_only *self, struct slice target, struct syntax_span span);
struct compile_error_option refusals_access_actions_refusal(struct slice target, struct syntax_span span);
struct compile_error_option refusals_text_language_refusal(struct slice target, struct syntax_span span);
// What a target does with the `list` of a range, or of a text field.
struct compile_error_option refusals_suggestions_refusal(struct slice target, bool range, struct syntax_span span);
struct compile_error_option refusals_reminder_refusal(const struct plan *plan, struct slice target);
// The remedy for a call on a host that answers other calls of its package or slice.
struct slice_option refusals_call_refusal(struct slice package, struct slice operation, struct slice target);
// The options that `target` cannot honor, with the name of the source whose call passes each.
struct slice_slice_pair_list refusals_option_refusals(const struct plan *plan, struct slice target);
struct compile_error_option refusals_scroll_clip_margin_refusal(struct slice target, struct syntax_span span);
// The `files=` that `target` cannot drag. The web and Windows refuse the link itself.
struct compile_error_list refusals_drag_file_refusals(struct slice target, const struct sites *sites);
struct compile_error_option refusals_map_user_refusal(const struct plan *plan, struct slice target, const struct sources_sources *sources);
struct compile_error_option refusals_max_zoom_refusal(struct slice target, struct syntax_span span);
struct compile_error_option refusals_form_width_refusal(struct slice target, struct syntax_span span);
struct compile_error_option refusals_list_action_refusal(struct slice target, struct syntax_span span);
bool refusals_can_select_rows(struct slice target);
struct compile_error refusals_list_selection_refusal(struct slice target, struct syntax_span span);
// Only the Apple hosts hide a split's pane and hear the system hide it.
struct compile_error_option refusals_pane_choice_refusal(struct slice target, struct slice name, struct syntax_span span);
bool refusals_can_bind_dialog(struct slice target);
struct compile_error refusals_dialog_bind_refusal(struct slice target, struct syntax_span span);
bool refusals_can_read_split(struct slice target);
struct slice refusals_package_usage(struct slice package, struct slice_list names);
struct slice refusals_browser_refusal(struct slice target);
// ---- contract/cli/src/module_targets/web_provider.rs -------------------------------------------

// The web provider of each loaded interface, selected once during admission: its requirements are
// checked and the same record is published and bundled.
struct size_web_provider_slice_result_map web_provider_source_web_providers(struct slice app, const struct manifest *manifest, const struct sources_sources *sources, struct size_list indices, struct slice_list *observed);
struct provider_identity web_provider_identity(const struct web_provider *self);
bool web_provider_requirements(const struct web_provider *self, struct package_requirements *out, struct slice *error);
struct web_provider_slice_result_option web_provider_select_web_provider(struct slice app, const struct manifest *manifest, const struct selected_declaration *interface, struct slice_list *observed);
// An `implements` value's interface and range: `@scope/name@range`.
struct slice_slice_pair web_provider_implemented(struct slice specifier);
// Whether `version` is in an npm range: `||` alternatives of space-separated comparators (an
// operator may stand apart from its version), a hyphen range, or a partial version as an x-range.
bool web_provider_satisfies(struct slice version, struct slice range, bool *out, struct slice *error);
// An npm bare version is exact, and a partial one an x-range. A `v` after an operator is dropped.
struct slice web_provider_partial(struct slice word);
// ---- contract/cli/src/modules.rs ---------------------------------------------------------------

// Rewrite every call of a module name in `file`, and declare the records the calls build. Every
// refusal in one run. `provider` says that the target links a provider for a clipboard write that
// passes an option.
bool modules_desugar(struct ast_file *file, struct syntax_scope_scope_list scopes, bool provider, struct compile_error_list *error);
void modules_stmts(struct stmt_list *body, struct slice_module_decl_map modules, struct slice_type_expr_map shapes, const struct known *surfaces, struct compile_error_list *errors);
// The records a call of `m` builds: its options, with a field per platform that has words for it,
// and each platform's words.
struct ast_shape_decl_list modules_records(const struct module_decl *m);
bool modules_takes_nothing(const struct module_decl *m);
struct slice modules_clipboard_input(const struct module_decl *m);
struct slice modules_options_record(const struct module_decl *m);
struct slice modules_words_record(const struct module_decl *m, struct slice platform);
// `args`, a call's keyword arguments, as the one record the source takes. `surfaces` are the
// canvases' surface names the file places.
bool modules_call(const struct module_decl *m, struct expr_list args, struct syntax_span span, const struct known *known, struct expr_list *out, struct compile_error_list *error);
// A literal outside what the declaration admits for `option` (LLP 1133.013 D12 items 2 and 3): a
// number past its `min` or `max` (a poll faster than its floor, a batch past its bound), or a
// surface no canvas of the file places. A computed one is the runtime's to clamp or refuse.
struct compile_error_option modules_bounded(const struct module_decl *m, struct slice option, const struct expr *value, struct slice_list surfaces);
// A computed value where the declaration requires a literal (LLP 1133.026 D19 item 4): the
// Android manifest and the Play Console name each permission a `read` list can ask, so the list
// is written out. An option that `declares` is a list of records written out (LLP 1133.004 stage
// 2): the platform registers them at launch, before any post.
struct compile_error_option modules_literal(const struct module_decl *m, struct slice option, const struct expr *value);
// iOS finds only the service types that the installed app lists (LLP 1133.036). So a search
// writes its type as text, and the app grants it. The calls of `file` hold their options as one
// record.
bool modules_service_types(const struct ast_file *file, const struct json *manifest, struct compile_error_list *error);
// The app grants each program that a call names as text. The host refuses any other one when the
// call runs. The calls of `file` hold their options as one record.
bool modules_programs(const struct ast_file *file, const struct json *manifest, struct slice_option target, struct compile_error_list *error);
// A value written out as JSON: a literal, `some` of one or `none`, a record of them
// (`Shape(field=…)`), or a list of these; `None` for one that computes anything.
struct json_option modules_written_out(const struct expr *value);
// Visit the name and the arguments of each call in the actions of `file`.
void modules_calls(const struct ast_file *file, void (*visit)(void *context, struct slice, struct expr_list), void *context);
// The app's declarations (LLP 1133.004 stage 2): every value written for an option that
// `declares`, kept on the name's row as `"declared": {option: [value, …]}`, each value once, in
// the order first written. A record is named by its `declares` field, and one name means one
// record across the app: two records of one name that differ are refused, since the platform
// keeps one definition of each.
void modules_declare(struct ast_file *file, struct slice_module_decl_map modules, struct compile_error_list *errors);
// A handler named by anything but a string literal (LLP 1133.034 D5): the runner admits the
// module's call back by the name the call wrote.
struct compile_error_option modules_handler(const struct module_decl *m, struct slice option, const struct expr *value);
// The surface names the canvases of `file` place, `canvas surface=world(…)`.
struct slice_list modules_surfaces(const struct ast_file *file);
// A string literal outside its argument's vocabulary, refused by the name the call writes rather
// than the record it becomes.
struct compile_error_option modules_member(struct slice name, const struct type_expr *ty, const struct expr *value);
// A resource's or a mutation's `as shape` against what the module answers.
void modules_check_answers(const struct module_decl *m, struct expr_list args, const struct type_expr *shape, struct slice name, struct syntax_span span, struct compile_error_list *errors);
// Each declared list's and value's state name is one module's, and none of the agent's own keys:
// two modules' `count`s would read as one.
void modules_agent_states(const struct ast_file *file, struct compile_error_list *errors);
// An event named where a call stands.
struct compile_error modules_event_kind(const struct module_decl *m, struct syntax_span span);
// Two written types alike, wherever each was written.
bool modules_same(const struct type_expr *a, const struct type_expr *b);
struct slice modules_written(const struct type_expr *t);
struct slice modules_list(struct slice_list names);
struct compile_error modules_twice(struct slice name, struct syntax_span at);
struct compile_error modules_error(struct slice id, struct slice message, struct syntax_span span);
// ---- contract/cli/src/native.rs ----------------------------------------------------------------

// The roster in `manifest`, each name checked against the tag grammar.
bool native_roster(const struct manifest *manifest, struct slice_list *out, struct slice *error);
// The `hatch` words in `manifest` (LLP 1075.003.000 Q1): the nodes the app's native code
// receives, each a word as `data-*`'s are. Either form of the declaration, every platform's
// words.
bool native_hatch_words(const struct manifest *manifest, struct slice_list *out, struct slice *error);
// The plan's `hatches` rows (LLP 1075.003.000.001 §4.3): each declared word with the mask of the
// platforms that handle it.
bool native_hatch_rows(const struct manifest *manifest, struct slice_u16_pair_list *out, struct slice *error);
extern const struct native_words NATIVE_WORDS_DATA;
extern const struct native_words NATIVE_WORDS_HATCHES;
struct slice native_words_written(const struct native_words *self, struct slice word);
bool native_words(const struct manifest *manifest, const struct native_words *kind, struct slice_list *out, struct slice *error);
// Every module tag, `data-` word and `hatch` word in `file` against what the app at `app_root`
// declares; the package views the file places, for the plan's `views` table. Lowering uses the
// authored data names directly, so undeclared words do not block access to the package view
// declarations.
bool native_check(const struct ast_file *file, const struct manifest *manifest, struct slice_package_view_map packages, const struct sources_sources *sources, struct compile_error_list *undeclared, struct package_view_list *out, struct compile_error_list *error);
// ---- contract/cli/src/native/packages.rs -------------------------------------------------------

// LLP 1133.001 D2: an implicit swap refuses the bake; an explicit swap makes the imported name
// answer its own substitute on that target.
bool packages_implementation_imports(struct slice path, struct slice app_root, struct plan *plan, const struct json *manifest, struct compile_error_list *error);
// ---- contract/cli/src/orientationlock.rs -------------------------------------------------------

// Every `orientationlock` in `file`: its value as written and whether it lies inside a `dialog`
// or popover of its own component.
struct expr_ref_syntax_span_bool_triple_list orientationlock_locks(const struct ast_file *file);
// The orientations the manifest's `orientation` allows on every device, or `None` where it does
// not bound a type the same way on each (`natural` is portrait on a phone and landscape on most
// tablets) or says nothing.
struct u8_slice_pair_option orientationlock_bound(const struct manifest *manifest);
// Each `orientationlock` in `file` against the app at `app_root` (only the top-layer check when
// there is no manifest).
bool orientationlock_check_manifest(const struct ast_file *file, const struct manifest *manifest, struct compile_error_list *error);
// ---- contract/cli/src/package_views.rs ---------------------------------------------------------

const struct package_view *sources_sources_map_view(const struct sources_sources *self);
// Link the layers of the map that `file` draws, once `map_children` made its lists.
void sources_sources_select_map_layers(struct sources_sources *self, const struct ast_file *file);
// Tags in the lowered program, including deferred branches but excluding components never
// instantiated. Declarations alone do not link a view.
struct slice_set package_views_placed(const struct plan *plan);
// Refuse the second of two linked packages that share a short name, the name after the scope. A
// host finds a package by this name, so one would replace the other.
bool package_views_check_names(const struct plan *plan, const struct ast_file *file, const struct sources_sources *sources, struct lower_error *error);
// Every view the listed direct dependencies declare, by tag. Layout prop names and two packages
// declaring one tag are refused.
bool package_views_declared_with(struct slice_list names, struct slice_json_pair_option (*selected)(void *context, struct slice), void *context, struct slice_package_view_map *out, struct declaration_error *error);
// The tag a standard module serves, for the line `exact add` writes, and that module's short
// name.
struct slice_option package_views_standard_with(struct slice tag);
// The views `json` declares: an object of declarations, or a list of the tags it serves, which
// declare nothing of their own.
bool package_views_views(const struct json *json, struct slice extension, struct slice package, const struct json *agent, struct package_view_list *out, struct declaration_error *error);
// Direct `dependencies` declared by `app_root`'s own `package.json`, never walking into an
// enclosing directory's manifest.
struct slice_list package_views_own_dependencies(struct slice app_root, struct active_policy *policy, bool bounded);
// The nearest `package.json` above `app_root`: its `dependencies`' names.
struct slice_list package_views_dependencies(struct slice app_root);
// Package `name` installed above `app_root`: its directory and the `exact.json` its `exports`
// `"."` names; `None` for a package that is not a module (a Contract library, a JavaScript one).
struct slice_json_pair_option package_views_located(struct slice app_root, struct slice name);
// The implementations an interface's own package carries (its `exports` subpaths that name an
// implementation's `exact.json`).
struct json_list package_views_carried(struct slice root);
struct json_option package_views_read(struct slice path);
// Local views share the component namespace. Resolve their record names through the same scope as
// the package's calls and their arguments.
bool package_views_local(struct slice package, const struct json *declaration, struct scope_kind_slice_pair_slice_map own, struct slice_package_view_pair_list *out, struct slice *error);
// Locate a reachable item without removing untaken branches before type checking.
struct syntax_span_option package_views_drawn(const struct expr *list);
// Check every component, but link layers only for placements reachable from the entry or a route.
// Both arms of a live condition can appear.
struct level_syntax_span_option_pair package_views_map_layers(const struct ast_file *file, struct slice tag);
// A map is one native leaf. Bind its children to the provider's scoped record names before type
// checking, so no child owns a layout box or a native view.
bool package_views_map_children(const struct package_view *view, struct ast_file *file, struct compile_error *error);
// ---- contract/cli/src/picker.rs ----------------------------------------------------------------

bool picker_check_manifest(const struct ast_file *file, const struct manifest *manifest, struct compile_error_list *error);
// ---- contract/cli/src/preflight.rs -------------------------------------------------------------

// A refusal in authored source has a span in place of a manifest pointer.
struct syntax_span_option preflight_diagnostic_source_span(const struct preflight_diagnostic *self);
struct compile_error preflight_diagnostic_compile_error(struct preflight_diagnostic self);
struct preflight_diagnostic preflight_source_diagnostic(struct compile_error error, struct slice path);
bool legacy_setting_accepts(const struct legacy_setting *self, const struct json *value);
bool package_requirements_interface(const struct json *declaration, struct package_requirements *out, struct slice *error);
// A selected provider's requirements for the operations its interface reaches. Its settings are
// the interface's, which the packager passes.
bool package_requirements_provider(const struct json *declaration, struct package_requirements *out, struct slice *error);
struct preflight_operation_ref_list package_requirements_operations(const struct package_requirements *self);
// Whether the package's declaration refuses the slice on the target.
bool package_requirements_refuses(const struct package_requirements *self, struct slice slice, struct slice target);
struct slice_slice_legacy_setting_map_map package_requirements_config(const struct package_requirements *self);
bool preflight_admits_source(struct slice package, struct slice group, struct slice name);
bool module_requirements_read(const struct json *value, struct module_requirements *out, struct slice *error);
struct preflight_diagnostic_list preflight_declaration_issues(struct slice path, const struct json *declaration, struct slice_option shape_error);
struct slice_package_entry_map preflight_roster(const struct json *packages);
bool preflight_lists_package(const struct manifest *manifest, struct slice name);
// The targets whose requirements apply: the selected one, else the declared hosts. None means
// every platform that carries one.
struct slice_list preflight_selected_targets(const struct json *manifest, struct slice_option target);
// The listed packages outside `used`. A `local/` package can be listed without a use.
struct slice_set preflight_unused_packages(const struct manifest *manifest, struct slice_set used);
void preflight_check_packages(struct slice app, struct issues *issues, const struct manifest *manifest, struct slice_option target, struct package_use_list used, struct package_use_list saved, struct slice_set unused);
struct slice_list module_requirements_web_config_keys(const struct module_requirements *self, struct slice_set slices);
struct requirements_ref_list module_requirements_rows(const struct module_requirements *self, struct slice_list slices, struct slice_list targets);
// How an app keeps a call for the platforms that `refused` does not name. One that the app builds
// for is the example.
struct slice module_requirements_on_other_platforms(const struct json *manifest, bool (*refused)(void *context, struct slice), void *context);
void module_requirements_check(const struct module_requirements *self, struct slice app, struct issues *issues, const struct package_use *package, struct slice pointer, const struct json *manifest, struct slice_list targets);
bool preflight_has_grant(const struct json *manifest, struct slice name);
void preflight_check_grant(struct issues *issues, struct slice package, struct slice_slice_syntax_span_pair_option_pair arg2, const struct json *manifest, const struct grant_spec *grant);
struct issues issues_new(struct slice path, struct preflight_diagnostic_list *diagnostics);
void issues_add(struct issues *self, struct slice code, struct slice pointer, struct slice remedy);
void issues_named(struct issues *self, struct slice code, struct slice pointer, struct slice name, struct slice remedy);
// A grant that app.json lacks, at the first call that needs it.
void issues_grant(struct issues *self, struct slice code, struct slice_syntax_span_pair_option call, struct slice name, struct slice remedy);
void issues_push(struct issues *self, struct slice code, struct slice pointer, struct slice remedy, struct slice_option name);
void issues_unknown(struct issues *self, struct slice name, struct slice_list known, struct slice pointer);
struct slice_option preflight_nonempty(const struct json *value);
struct slice preflight_segment(struct slice key);
// ---- contract/cli/src/press_detail.rs ----------------------------------------------------------

struct size_slice_pair_option press_detail_unsupported(const struct plan *plan, struct u32_set readers, struct slice target);
// ---- contract/cli/src/previews.rs --------------------------------------------------------------

struct type_expr_option previews_ty_to_type_expr(const struct types_ty *ty, struct syntax_span span);
// ---- contract/cli/src/properties.rs ------------------------------------------------------------

// The app a file in directory `dir` (canonical) belongs to: the nearest of `dir` and its
// ancestors that holds an `app.contract`. A component file compiled alone inside an app (`exact
// test components/Card.contract`) is bounded by, and reads its `use … from "../shared/…"` within,
// that app, as it is when the app compiles it; with no app around it, its own directory bounds
// it.
struct slice_option properties_enclosing_app(struct slice dir);
// ---- contract/cli/src/reach.rs -----------------------------------------------------------------

// Read `app.json` beside the app, where there is one, into `plan`.
bool reach_from_manifest(struct slice path, struct slice app_root, const struct ast_file *file, struct plan *plan, const struct manifest *manifest, const struct sources_sources *sources, struct compile_error_list *error);
// `purchases.catalog`'s file, beside `app.json`: a list of `ItemDetails`, each with its `itemId`,
// `title`, `type` and `price`, ids unique.
bool reach_catalog(struct slice app_root, const struct json *at, struct json *out, struct slice *error);
// Check each of `intents.tools`' faces against its tool and store it on the tool's row, with the
// doors it reaches spelled out and its digest.
bool reach_faces(const struct json *intents, struct plan *plan, struct slice_slice_pair *error);
// Whether the root component's outermost node hears `navigate`.
bool reach_navigation_root(const struct ast_file *file);
// ---- contract/cli/src/reminders.rs -------------------------------------------------------------

// The channel that a reminder without `channelId` posts on.
#define DEFAULT TEXT("default")
bool reminders_check_manifest(const struct ast_file *file, const struct manifest *manifest, struct compile_error_list *error);
// The value that the call passes for an option.
const struct expr *reminders_written(struct expr_list options, struct slice option);
struct slice_syntax_span_pair_option reminders_literal(const struct expr *value);
// ---- contract/cli/src/resolve.rs ---------------------------------------------------------------

// The directory this source's relative uses must stay inside.
struct slice_option resolve_origin_root(const struct resolve_origin *self, struct slice app_root);
bool resolve_resolved_read(const struct resolve_resolved *self, struct slice app, struct slice *out, struct file_error *error);
bool resolve_resolved_read_in(const struct resolve_resolved *self, struct active_policy *policy, struct slice app, struct slice *out, struct file_error *error);
// The key was resolved within this root. Open each canonical component through an owned parent so
// later pathname changes cannot redirect the read.
bool resolve_read_under(struct slice root, struct slice key, struct slice *out, struct file_error *error);
bool resolve_read_under_in(struct active_policy *policy, struct slice root, struct slice key, struct slice *out, struct file_error *error);
bool resolve_within(struct slice spec, struct slice dir, const struct resolve_origin *from, struct slice app_root, struct slice_list *consulted, bool bounded, struct resolve_resolved *out, struct slice_slice_pair *error);
bool resolve_within_in(struct active_policy *policy, struct slice spec, struct slice dir, const struct resolve_origin *from, struct slice app_root, struct slice_list *consulted, bool bounded, struct resolve_resolved *out, struct slice_slice_pair *error);
// `resolve_within`, setting `unreadable` to the file `spec` leads to when that file cannot be
// read, so a refusal can name it.
bool resolve_reading_in(struct resolve_inputs inputs, struct slice spec, struct slice dir, const struct resolve_origin *from, struct slice app_root, struct slice_list *consulted, bool bounded, struct unreadable_option *unreadable, struct resolve_resolved *out, struct slice_slice_pair *error);
// Implicit tags are served by a declared package view interface.
bool resolve_view(struct slice spec, struct slice app, struct slice_list *consulted, bool bounded, struct resolve_resolved *out, struct slice_slice_pair *error);
bool resolve_view_in(struct active_policy *policy, struct slice spec, struct slice app, struct slice_list *consulted, bool bounded, struct resolve_resolved *out, struct slice_slice_pair *error);
bool resolve_relative(struct slice spec, struct slice dir, const struct resolve_origin *from, struct slice app_root, struct slice_list *consulted, struct unreadable_option *unreadable, struct slice_option (*held)(void *context, struct slice), void *context, struct resolve_resolved *out, struct slice_slice_pair *error);
// `path` with its `.` and `..` segments folded as written, the way a watcher names the file
// (Node's `resolve`): the path to watch, not the file to read, which resolution canonicalizes.
struct slice resolve_lexical(struct slice path);
// A `.contract` file, or a package's module declaration, its `exact.json` (LLP 1133.001 D1): an
// app's own files are Contract only.
bool resolve_contract_file(struct slice spec, struct slice key, bool in_package, struct slice_slice_pair *error);
struct slice resolve_package_boundary(struct active_policy *policy, struct slice spec, struct slice dir, struct slice boundary, struct slice importer, struct slice_option workspace);
// Whether the package at `member`, a canonical directory, declares `name` in its own
// `package.json`, in any of its dependency lists.
bool resolve_member_declares(struct slice member, struct slice name);
// The nearest directory above `dir` whose `package.json` names `name` as a dependency (exact3's
// own packages are `workspace:*` ones). The install itself is watched (`package`).
struct slice_json_pair_option resolve_declared(struct active_policy *policy, struct slice dir, struct slice name, struct slice_option boundary);
// `@scope/name[/sub]` or `name[/sub]`, found in the nearest `node_modules` above `dir` that has
// it, then mapped through its `package.json`.
bool resolve_package(struct active_policy *policy, struct slice spec, struct slice dir, struct slice_list *consulted, struct slice_option boundary, bool pins, struct unreadable_option *unreadable, struct resolve_resolved *out, struct slice_slice_pair *error);
struct slice resolve_pinned_declarations(void);
struct slice_slice_pair resolve_outside(struct slice spec);
struct package_design_option resolve_package_design(struct active_policy *policy, struct slice root, struct slice manifest);
// A package's entry file, relative to its root: what its `package.json` `exports` maps `.` to,
// else `index.contract` (LLP 1121 D11, LLP 1139 D0).
struct slice resolve_package_entry(const struct json *manifest);
// What a package's `package.json` `exports` maps subpath `sub` to (`card` →
// `./src/card.contract`), as the loader resolves it; `None` when it maps nothing there.
struct slice_option resolve_package_subpath(const struct json *manifest, struct slice sub);
// The namespace a package's design tokens are named under (LLP 1121 D11): the last part of its
// name (`@exact/reading` → `reading`).
struct slice resolve_namespace(struct slice name);
// What `exports` maps a subpath to: a string, or the `contract` or `default` condition of an
// object, for `.` or `./sub`.
struct slice_option resolve_entry(const struct json *exports, struct slice sub);
struct slice_option resolve_export(const struct json *exports, struct slice key);
struct slice_option resolve_condition(const struct json *target);
// ---- contract/cli/src/retained.rs --------------------------------------------------------------

struct types_expanded_pair_option retention_state_reuse(struct retention_state *self, const struct ast_file *file, struct strings_strings *strings, bool mapped);
void retention_state_keep(struct retention_state *self, const struct ast_file *file, struct strings_strings *strings, bool mapped, struct types_checked checked);
bool retention_state_verify(struct retention_state *self, struct types_ref_expanded_ref_pair fresh, struct types_ref_expanded_ref_pair reused);
void retention_state_refused_fresh(struct retention_state *self);
void retention_state_keep_paths(struct retention_state *self, struct slice_list paths);
// `file` as types and expansion read it: the designs and the rule for calls with a key, which
// only lowering reads, cleared (what the loader derives from the designs into the views, a motion
// token's value, stays and is compared).
struct ast_file retained_cleared(const struct ast_file *file);
// Whether reused types and expansion are to be checked against fresh ones
// (`EXACT_FORMA_RETENTION_VERIFY`, enabled by tests), so that a pass that comes to read the
// design fails a test instead of going stale.
bool retained_verifying(void);
// ---- contract/cli/src/root.rs ------------------------------------------------------------------

extern thread_local struct slice_option ROOT;
// The checkout this process reads exact3's files from: the one an executable found as it started
// (`find_for_executable`), else an installed core, else the one it was built in (`checkout`).
struct slice root_sdk_root(void);
// The checkout this code was built in. A program names it with `built_in`, so this still returns
// its path once it is gone. A library built outside the checkout, as for most apps' build
// scripts, holds the path (`build.rs`). Otherwise the program is in this workspace: a test here,
// or a program without `built_in`. The checkout is then above the package Cargo runs, or above
// the program.
struct slice root_checkout(void);
bool root_is_checkout(struct slice dir);
// ---- contract/cli/src/route_pages.rs -----------------------------------------------------------

// Evaluate and validate every pure `pages=<expr>` route in `checked`, returning `Ok(None)` when
// no route declares a pure `pages=` expression or `Ok(Some(map))` mapping `route_name ->
// validated slugs`.
bool route_pages_eval_route_pages(const struct types_checked *checked, struct slice_slice_list_map_option *out, struct compile_error_list *error);
// Canonical caseless key matching `web/src/output.rs::folded`: `NFD(casefold(NFD(s)))`.
struct slice route_pages_folded(struct slice name);
// ---- contract/cli/src/scrolling.rs -------------------------------------------------------------

// The engine and presenter selected by a named target check.
struct core_plan_links_admission_host_pair scrolling_target_links(struct slice host, const struct plan *plan);
// ---- contract/cli/src/search_controls.rs -------------------------------------------------------

// `close("q")` ends a search that UIKit presents, not the editing of a field.
bool search_controls_closes(const struct ast_file *file, struct slice host, struct lower_error *error);
bool search_controls_check(const struct ast_file *file, struct slice_option host, struct lower_error *error);
// ---- contract/cli/src/session.rs ---------------------------------------------------------------

// Creates a session that reads the sources of a page for `target` (LLP 1091). Without a target,
// the program runs without a host: each `by platform` import reads the file it names, and
// `exactPage().platform` answers `"web"` on every machine.
struct compile_session compile_session_for_target(struct slice_option target);
// Run `f` with a fresh `CompileCx` referencing this session's overlays, policy, and cache.
struct check_report compile_session_with_cx_check_report(struct compile_session *self, struct check_report (*f)(void *context, struct compile_cx *), void *context);
// Run `f` with a fresh `CompileCx` referencing this session's overlays, policy, and cache.
bool compile_session_with_cx_port_compiled_compile_error_list_result(struct compile_session *self, bool (*f)(void *context, struct compile_cx *, struct port_compiled *out, struct compile_error_list *error), void *context, struct port_compiled *out, struct compile_error_list *error);
// Compile a ported target with the authored locations used by native preflight.
bool compile_session_compile_path_ported_for_target(struct compile_session *self, struct slice path, struct slice target, struct port_compiled *out, struct compile_error_list *error);
// Check the same page answers as the target's subsequent admission.
struct check_report compile_session_check_path_source_for_target(struct compile_session *self, struct slice path, struct slice src, struct slice_option host);
bool compile_session_check_target(struct compile_session *self, struct slice path,
                                  struct port_compiled *out, struct compile_error_list *errors);
// ---- contract/cli/src/shader.rs ----------------------------------------------------------------

#define SHADER_ID TEXT("analyze-surface-shader")
// Check each shader canvas's own arguments, and give it and its readers one surface name.
void shader_name_surfaces(struct ast_file *file, struct compile_error_list *errors);
// The rule for one of the surface's own arguments. The web build holds a computed number to its
// range when it knows the value, and the canvas when it is bound.
bool shader_check(const struct expr *arg, struct slice *error);
// ---- contract/cli/src/shape_schema.rs ----------------------------------------------------------

// Keep literal tool inputs on their module row for the data module's type check (LLP 1133.016
// D9).
void shape_schema_tool_inputs(struct ast_file *file, struct slice_ast_shape_decl_map shapes, struct slice_slice_pair_field_default_map field_defaults);
// The JSON Schema of shape `name`, or why there is none.
bool shape_schema_schema(struct slice name, struct slice_ast_shape_decl_map shapes, struct slice_slice_pair_field_default_map field_defaults, struct json *out, struct slice *error);
bool shape_schema_record(struct slice name, struct slice_ast_shape_decl_map shapes, struct slice_slice_pair_field_default_map field_defaults, struct slice_list *path, struct json *out, struct slice *error);
bool shape_schema_of(const struct type_expr *ty, struct slice_ast_shape_decl_map shapes, struct slice_slice_pair_field_default_map field_defaults, struct slice_list *path, struct json *out, struct slice *error);
// Each literal shape name `options` write at `paths` (`responseConstraint`,
// `tools[].inputSchema`) replaced by its schema's JSON text; a computed one, or a name that is no
// shape, refused.
void shape_schema_rewrite(struct slice declared, struct slice_list paths, struct slice_expr_pair_list *options, struct slice_ast_shape_decl_map shapes, struct slice_slice_pair_field_default_map field_defaults, struct compile_error_list *errors);
struct compile_error shape_schema_refusal(struct slice message, struct syntax_span span);
// ---- contract/cli/src/share.rs -----------------------------------------------------------------

// Tell the built-in `send outcome = share(url=link)` from an app's own `share`, which takes its
// arguments in order or is declared. `shown` is the file of a declaration, as a refusal names it.
bool share_name_sends(struct ast_file *file, struct slice (*shown)(void *context, struct syntax_span), void *context, struct compile_error_list *error);
// One refusal for each such `send` on a host that cannot say how a share ended.
struct compile_error_list share_refusals(const struct plan *plan, struct slice target, const struct source_map *map);
// ---- contract/cli/src/shortcuts.rs -------------------------------------------------------------

struct compile_error_list shortcuts_shortcut_warnings_with_manifest(const struct ast_file *file, struct slice app_root, const struct manifest *manifest, struct slice_option host);
// ---- contract/cli/src/sources.rs ---------------------------------------------------------------

// Map each source from where it was captured to where it lives: the first `(captured, original)`
// pair whose captured directory holds it (a bake's stage, and each package mirrored into the
// stage's `node_modules`, listed first; LLP 1091 D10). Each source's path, by source id.
struct slice_list sources_sources_paths(const struct sources_sources *self);
struct slice sources_sources_path(const struct sources_sources *self, struct syntax_span span);
struct compile_error sources_sources_resolve(const struct sources_sources *self, struct compile_error error);
bool sources_load(struct slice path, struct slice src, struct slice app_root, struct ast_file_sources_sources_pair *out, struct compile_error_list *error);
void loader_observe_paths(struct loader *self);
// The program rooted at `path` (canonically `root_key`), loaded and scoped.
bool loader_finish(struct loader *self, struct slice path, struct unit_compile_error_list_result authored, struct ast_file *out, struct compile_error_list *error);
// The refusal of a component file outside the app in no named package.
#define SOURCES_UNNAMED TEXT("contract-package-unnamed")
// `UNNAMED`'s words: the package as its `use` named it, never its path.
struct slice sources_unnamed(struct slice package);
struct slice_option sources_design_path_in(const struct compile_cx *cx, struct slice root);
bool sources_read_design(const struct compile_cx *cx, struct slice path, struct slice *out, struct file_error *error);
// The app's design, read (LLP 1121 D2), and a source of its own, so a refusal in it names it.
bool sources_design(const struct compile_cx *cx, struct slice root, struct sources_sources *sources, bool bindable, struct design_source_option *out, struct compile_error *error);
// @ref LLP 1121 D7 — whether the app at `root` (its `app.contract`) has code beside it that can
// name a design token outside its views: a TypeScript data module (`app.ts`), a Rust data crate
// (`data/Cargo.toml`), or native modules or hatches its `app.json` declares. The driver's half of
// `contract_lower::names_tokens_outside_views`.
bool sources_code_beside(struct slice root);
// A loader of the root `src`, the file `first` names, canonically `root_key`.
struct loader loader_new(struct compile_cx *cx, struct slice app_root, struct slice path, struct slice first, struct slice src, struct slice root_key);
// `link`'s result for one line: refused, unless the loader keeps going, when the active stack is
// put back as it was before the line, and a source read with no unit gets an empty one, so a
// unit's index stays its source id.
bool loader_kept(struct loader *self, size_t depth, struct unit_compile_error_list_result linked, struct compile_error_list *error);
// Parse `src` as unit `source_id`, then every file its uses name, depth first: the order today's
// merge put declarations in.
bool loader_load_source(struct loader *self, struct slice path, struct slice src, uint32_t source_id, struct compile_error_list *error);
// Load each file unit `index`'s `use` lines name, depth first.
bool loader_link(struct loader *self, struct slice path, size_t index, struct compile_error_list *error);
// @ref LLP 1153 D6 — `file`'s style rows with each `var()` that names a token written as the
// name, before a motion token is written in or a keyframes name is scoped; a row naming none is
// refused beside the syntax's refusals, and dropped.
void loader_vars(struct loader *self, struct ast_file *file);
// Give every declaration its program-unique name (D4), rewrite each file through its own scope
// (D1, D5), and merge the files into the one `File` every later pass reads. Keep the scopes for
// module event attributes. `dial` says that `dial(…)` in a file that declares none reads the
// design.
bool loader_scope(struct loader *self, bool dial, struct ast_file_syntax_scope_scope_list_pair *out, struct compile_error_list *error);
struct ast_file loader_merge(struct loader *self);
// ---- contract/cli/src/sources/data.rs ----------------------------------------------------------

// Reserve data calls before implicit module declarations take their names.
struct slice_set loader_data_sources_from(const struct loader *self, struct file_ref_summary_list summaries);
bool loader_names_module(const struct loader *self, size_t index, struct slice name);
// Load the declaration of each package `app.ts` reaches an import of, and mark the names imported
// by the primary data module.
bool loader_load_data_packages(struct loader *self, struct slice module, struct slice_option target, const struct manifest *manifest, struct compile_error_list *error);
// LLP 1172.014 E7. Resolve these roots before name allocation so multiple packages can expose the
// same operation in an update.
bool loader_link_locals(struct loader *self, const struct manifest *manifest, struct compile_error_list *error);
bool loader_load_implicit_packages(struct loader *self, struct compile_error_list *error);
bool loader_load_view_packages(struct loader *self, struct slice_set tags, struct compile_error_list *error);
bool loader_load_package(struct loader *self, struct resolve_resolved resolved, struct slice name, const struct imported_names *imported, struct package_step step, struct compile_error_list *error);
struct compile_error_option data_refused_on(struct slice host, struct slice_slice_pair_imported_names_map names);
#if CONTRACT_TS_IMPORTS
// The package names TypeScript reached from `app.ts` through relative imports, by importing
// directory and name. App-owned type imports load the schema so their declarations can be checked
// without a provider.
bool data_imported(struct slice module, struct slice app, struct fetch_grants *grants, struct slice_option target, const struct loader *loader, const struct manifest *manifest, struct slice_slice_pair_imported_names_map *out, struct compile_error_list *error);
#endif
// The file an import of `base` names, as the bake finds it: as written, with a TypeScript or
// JavaScript extension, as a directory's index, or a `.js` or `.mjs` name for the `.ts`, `.tsx`
// or `.mts` file it is emitted from.
struct slice_option data_ts_file(struct slice base);
// Whether TypeScript imports this value or reads it from a namespace.
bool imported_names_reads(const struct imported_names *self, struct slice name);
// ---- contract/cli/src/sources/entry_file.rs ----------------------------------------------------

bool entry_file_read_entry_source(struct compile_cx *cx, struct slice root, struct slice path, struct entry_source *out, struct compile_error *error);
bool validated_entry_read(struct validated_entry self, struct compile_cx *cx, struct entry_source *out, struct compile_error *error);
bool entry_file_utf8(struct slice path, struct slice *out, struct file_error *error);
bool entry_file_read_relative(struct directory directory, struct slice relative, struct slice *out, struct file_error *error);
// ---- contract/cli/src/sources/helpers.rs -------------------------------------------------------

// The types the compiler declares for every program, read from the type checker's own
// declarations of an empty file.
struct slice_set helpers_builtin_types(void);
// Calls the compiler can answer without a declaration in the calling file.
bool helpers_compiler_call(struct slice name);
// A file's own top-level names, by namespace, in source order.
struct scope_kind_slice_pair_list helpers_declarations(const struct ast_file *file);
// `use A, B from "path"` as a refusal names it.
struct slice helpers_described(const struct use_decl *u);
struct compile_error helpers_unknown(const struct use_decl *u, const struct use_name *n, struct syntax_scope_scope *from);
// Keep the unreadable file's public name alongside the declaration that refers to it.
struct compile_error helpers_unreadable_target(struct compile_error error, struct slice_option target);
struct compile_error helpers_name_error(struct slice id, struct slice message, struct syntax_span span);
struct compile_error helpers_use_error(struct slice id, struct slice message, const struct use_decl *u);
// ---- contract/cli/src/sources/home.rs ----------------------------------------------------------

// A source's file as a component's identity names it (LLP 1121 D15), from where the file is
// alone, never the route a `use` reached it by: a file in a package (the nearest directory above
// it, below the app's own and no higher than a linked package's root, whose `package.json` has a
// name: under `node_modules`, linked from elsewhere, or vendored) under the package's name, else
// the file relative to the app's directory (the root linked into the app's tree, where the link
// sits). None for a file outside the app in no named package: its place from the app would spell
// this machine's directories, so it is refused (`UNNAMED`).
struct slice_option home(struct slice path, const struct resolve_origin *origin, struct slice app_root);
// `home`, and the named package it is under, by its name and directory: the package that owns the
// file's assets, a vendored package's own whichever route reached it; none for the app's own
// file.
struct slice_slice_slice_pair_option_pair_option home_named_home(struct slice path, const struct resolve_origin *origin, struct slice app_root, bool bounded);
// `home` for the root file linked into the app's tree from elsewhere (conform's corpus fixtures:
// `conformance/tabs.contract`, a link to the corpus's), by `given`, the path it was named by: the
// app's own, named where the link sits. None for a package's file, or a link outside. A file a
// `use` reaches is its canonical path's, refused outside the app by its `use`
// (`contract-use-path`).
struct slice_option home_linked_home(struct slice given, const struct resolve_origin *origin, struct slice app_root);
// The error of a `use` that did not resolve, with the public name of what it could not read.
struct compile_error_list loader_reference_error(const struct loader *self, struct compile_error error, const struct resolve_origin *from, struct unreadable_option unreadable);
// ---- contract/cli/src/sources/library.rs -------------------------------------------------------

// The library of the packages `sources` links.
struct library_library library_read(const struct sources_sources *sources, struct slice app_root);
// The file `used` names from `from`, as written and as it really is: relative, or the package's
// own name with a subpath, through its `exports` as the loader maps it (`@acme/lib/card` →
// `./src/card.contract`), else the subpath itself; with `.contract` added where the path has
// none.
struct slice_slice_pair_option library_package_target(const struct library_package *self, struct slice from, struct slice used);
// The file and name of the component `name`, used from `used` (relative to `from`), declares,
// following that file's own `use` lines (renames included); `None` outside this package (or in
// one nested in it), in a cycle, or for a name no component has. Each file read is added to
// `seen`.
struct slice_slice_pair_option library_package_declared(const struct library_package *self, struct slice from, struct slice used, struct slice name, struct slice_list *seen, struct slice_list *read, struct slice_ast_file_shared_map *cache);
// ---- contract/cli/src/sources/load.rs ----------------------------------------------------------

// Keep the source revisions behind diagnostics even if loading refused a file.
struct ast_file_compile_error_list_result_sources_sources_pair load_partial_with_sources(struct compile_cx *cx, struct slice path, struct slice src, struct slice app_root, struct refused_refused *refused);
// The unit of the file `resolved` names, loaded and linked unless an earlier line loaded it.
// `described` is the line as a refusal names it, and `span` where it is written.
bool loader_load_resolved(struct loader *self, struct resolve_resolved resolved, struct package_step step, struct slice described, struct syntax_span span, size_t *out, struct compile_error_list *error);
struct package_step_list loader_package_path(const struct loader *self, size_t unit);
struct ast_component_list load_take_components(struct ast_file_list *files);
struct slice load_digest(struct slice text);
// ---- contract/cli/src/sources/members.rs -------------------------------------------------------

// The units this one loads: its `use` lines' and its `members` lines'.
struct size_list sources_unit_loads(const struct sources_unit *self);
// Load the file each `members` line of unit `index` names (D1).
bool loader_link_members(struct loader *self, struct slice path, size_t index, struct compile_error_list *error);
// Every component's members files, by the listing unit and component.
struct size_size_pair_members_part_list_map loader_hosts(const struct loader *self);
// Refuse a members file its line's component does not own (D2), and a member declared in two of a
// component's files (D5); then give each file of a component the members its other files declare,
// so scoping binds them.
bool loader_prepare_members(struct loader *self, struct compile_error_list *error);
// For each unit that is a members file, the unit of the file that lists it. A declaration in that
// listing file and a binding in its members file are in one file once the members are pasted in
// (D4).
struct size_option_list loader_listed_by(const struct loader *self);
// Each file's local bindings outside its members block, and those in its block, which join the
// listing file's once pasted in. Neither counts the names `prepare_members` copied across from
// the component's other files: each is bound where it is declared.
struct slice_set_list_slice_set_list_pair loader_bindings_by_file_from(const struct loader *self, struct file_ref_summary_list summaries);
// Splice every members block, scoped, into its component at its line (D4): last line first, so
// each line's place among the component's own members holds. Then decide the refusals the parser
// left to the whole component, kept with the syntax refusals so the rest is still checked.
void loader_splice_members(struct loader *self);
// ---- contract/cli/src/sources/packages.rs ------------------------------------------------------

// Every package the app's sources are in, in link order: each a `use` reached by its name, and a
// package inside one (its own named `package.json`, vendored) that a relative `use` reached, as a
// component's identity names it (`home`). With each vendored package's `package.json` read, a
// build's input.
struct sources_package_list_slice_list_pair packages(struct active_policy *policy, const struct sources_sources *sources);
struct compile_error packages_refusal(struct slice id, struct slice path, struct slice message);
// The designs of the packages the app's sources are in (LLP 1121 D11), in link order, each a
// source of its own so a refusal in it names it. A file outside its package (a `"forma"` path, or
// a link out) is refused, and so are two that would take one namespace (the last part of their
// names: `@exact/reading` and `@else/reading`), naming both: no app line can tell their tokens
// apart. `bindable`: the app has code that can name a token outside its views (D7), as its own
// design's `bindable`.
bool packages_designs(struct active_policy *policy, struct sources_sources *sources, bool bindable, struct slice_list *observed, struct design_source_list *out, struct compile_error *error);
// `designs`, read and checked but no source of the app's yet (each source id 0): what the source
// graph folds for an icon's file.
bool packages_read(struct active_policy *policy, const struct sources_sources *sources, bool bindable, void (*probe)(void *context, struct slice, bool), void *context, struct design_source_sources_package_pair_list *out, struct compile_error *error);
// ---- contract/cli/src/sources/platform.rs ------------------------------------------------------

// Whether the target never runs a call that is written.
bool entry_calls_leaves_out(const struct entry_calls *self);
bool loader_chooses_by_platform(const struct loader *self);
// Remove from `unused` each package that `entry` uses on another target. Only sources are loaded.
// If the files of a target do not load, what they use is unknown, so no package stays: the check
// of that target reports the error.
void loader_keep_unused_everywhere(struct loader *self, const struct driver_sources_platform_entry *entry, const struct manifest *manifest, struct slice_set *unused);
// Without a target, the packages are judged for each host that app.json lists, with every arm of
// a condition on the platform. If one of these hosts never runs a call, give the refusals as the
// hosts have them (LLP 1258.003 D4). A host that refuses a call for another reason first can be
// silent about what the call needs, so the others stay as they are.
void loader_keep_refusals_of_hosts(struct loader *self, const struct driver_sources_platform_entry *entry, struct slice app, struct manifest_ref_slice_u8_list_triple arg3, bool check_watch, struct preflight_diagnostic_list *diagnostics);
// The components and the members blocks of each file with only what `target` shows and runs, if a
// condition on its platform leaves out something (LLP 1258.003 D4). Those in `whole` stay as they
// are, and app.json runs the `started` actions.
struct ast_component_list_ast_component_option_pair_list_option loader_selected_components(const struct loader *self, struct slice target, struct size_size_pair_set whole, struct slice_list started);
void loader_exchange(struct loader *self, struct ast_component_list_ast_component_option_pair_list *declared);
// The packages of the target's program, without those that only arms of other platforms call.
struct size_package_use_pair_list loader_packages(const struct loader *self, const struct entry_calls *calls);
// The packages that only arms of other platforms use.
struct slice_set loader_packages_elsewhere(const struct loader *self, const struct entry_calls *calls);
// Resolve the file `u` names, then its sibling for this target. Only a sibling that does not
// exist leaves the named file selected.
bool loader_select(struct loader *self, const struct use_decl *u, struct slice dir, const struct resolve_origin *from, struct platform_selected *out, struct compile_error_list *error);
// Refuse a `by platform` line of unit `index` whose selected unit `used` a caller of the named
// file could not use alike. The named file's own `use` lines are not loaded.
bool loader_check_selected(struct loader *self, const struct use_decl *u, size_t index, size_t used, struct resolve_resolved_option interface, struct compile_error_list *error);
// What callers of the style, `fn`, type or `data` that `file` declares as `name` rely on, as
// written, and where it is declared.
struct slice_syntax_span_pair_option platform_signature(const struct ast_file *file, enum scope_kind kind, struct slice name);
// How `have` refuses a use that `want` admits: what differs, the prop it concerns and where
// `have` declares it.
struct slice_slice_option_syntax_span_triple_list platform_differences(struct ast_file_ref_ast_component_ref_pair arg0, struct ast_file_ref_ast_component_ref_pair arg1);
// ---- contract/cli/src/sources/preflight.rs -----------------------------------------------------

bool preflight_load_admitted(struct compile_cx *cx, struct slice path, const struct entry_source *source, struct slice source_root, struct slice app, struct slice data_module, struct refused_refused *refused, struct slice_option target, struct captured_manifest_option captured, struct ast_file_sources_sources_pair_compile_error_list_result *out, struct preflight_diagnostic_list *error);
void preflight_check_android_image(const struct expr *src, struct compile_error_list *errors);
bool preflight_refused_image_data_url(size_t unit, const struct expr *src, const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, struct size_expr_ref_pair_option (*body)(void *context, struct slice), void *context);
void preflight_needs_standalone(struct issues *issues, struct slice call, struct slice package, struct slice host, struct slice feature);
struct preflight_diagnostic_list loader_admit_document(struct loader *self, struct slice app_root, struct slice key, struct slice_option src, struct slice_option data_module, struct slice_option target, struct manifest_slice_preflight_diagnostic_list_u8_list_tuple document, struct package_use_list saved, bool capture_watch, bool check_watch);
bool loader_complete(const struct loader *self);
struct entry_calls loader_load_for_admission(struct loader *self, struct slice key, struct slice src, struct bool_slice_list_pair arg3, struct slice_option data_module, const struct manifest *manifest, struct slice_option target);
// The package calls that the entry's components reach, with the declarations of the views and of
// the clipboard writer that they use loaded. A `target` judges the images too.
struct slice_syntax_span_map loader_calls(struct loader *self, struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option *imports, bool primary, struct slice_list names, bool clipboard, struct slice_option target);
bool loader_load_implicit_clipboard(struct loader *self, struct compile_error_list *error);
// The built-in command uses the SDK writer even without a named Contract import.
bool loader_load_clipboard_writer(struct loader *self, size_t *out, struct compile_error_list *error);
struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option loader_admission_scopes(struct loader *self);
struct size_option loader_primary_component_unit(const struct loader *self);
struct size_size_pair_set_size_size_pair_set_pair loader_reached(const struct loader *self, const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, bool primary, struct slice_list names);
struct slice_syntax_span_map_bool_pair loader_operations(struct loader *self, const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, struct size_size_pair_set roots, struct size_size_pair_set reached, bool clipboard);
struct saved_package_list loader_package_records(const struct loader *self, struct size_package_use_pair_list packages, struct size_web_provider_slice_result_map providers);
void loader_check_local_tags(struct loader *self, const struct manifest *manifest);
// A collection selects its own engine before the native call providers bind, so only Linux
// answers the calls that it links.
void loader_refuse_calls_beside_collection(const struct loader *self, struct size_package_use_pair_list own, struct slice host, struct issues *issues);
struct size_package_use_pair_list loader_called_packages(const struct loader *self, struct slice_syntax_span_map calls);
// Keep the first place of each call.
void preflight_first(struct slice_syntax_span_map *calls, struct slice_syntax_span_pair_list sites);
struct slice preflight_scoped(const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, size_t unit, enum scope_kind kind, struct slice name);
// ---- contract/cli/src/sources/refused.rs -------------------------------------------------------

// Undeclared data words (collected once loading yields a merged `File`) lead the report in
// discovery order. Whole-file parser refusals and loader errors before `compile_loaded` have no
// checked `File`, so no word check runs there. Syntax refusals follow, then later passes in their
// usual order; during syntax recovery, omit consequences of missing declarations and
// `type-cannot-infer`, since a refused statement may determine the type. The limit of
// `crate::cap_diagnostics` is for what follows the data words.
bool refused_refused_join_ast_file(const struct refused_refused *self, struct ast_file_compile_error_list_result result, struct ast_file *out, struct compile_error_list *error);
// Undeclared data words (collected once loading yields a merged `File`) lead the report in
// discovery order. Whole-file parser refusals and loader errors before `compile_loaded` have no
// checked `File`, so no word check runs there. Syntax refusals follow, then later passes in their
// usual order; during syntax recovery, omit consequences of missing declarations and
// `type-cannot-infer`, since a refused statement may determine the type. The limit of
// `crate::cap_diagnostics` is for what follows the data words.
bool refused_refused_join_lowered_plan_source_map_option_pair(const struct refused_refused *self, struct lowered_plan_source_map_option_pair_compile_error_list_result result, struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error);
// Whether `e` reports what a refused declaration would have answered.
bool refused_refused_hides(const struct refused_refused *self, const struct compile_error *e);
// Whether `e` is a consequence of `h`'s declaration being refused: a diagnostic only that
// declaration's kind answers, about its name, within the component a member belongs to. An action
// passed down as an `action` prop is checked where the child calls it, so what says the name is
// no action is not held to the component.
bool refused_caused(const struct compile_error *e, uint32_t source, const struct hidden *h);
// Refuse more collections than one program may declare, at the first one too many.
bool loader_check_collection_count(const struct loader *self, struct sources_unit_ref_list units, struct compile_error_list *error);
// ---- contract/cli/src/sources/settings.rs ------------------------------------------------------

bool settings_declared(const struct json *manifest, struct slice_bool_map *out, struct slice *error);
bool settings_resolve(struct slice app, struct slice_list keys, struct active_policy *policy, struct slice_slice_option_map *out, struct slice *error);
struct compile_error settings_refused(struct syntax_span span, struct slice arg1);
bool loader_load_api_bases(struct loader *self, struct compile_error_list *error);
// ---- contract/cli/src/sources/static_data.rs ---------------------------------------------------

// Resolve, read, and attach all `data <name>: <Type> from "<path>"` files across every loaded
// unit, appending each distinct data file to `self.sources` after unit loading so `units[i]`
// indices stay aligned with `.contract` source IDs.
bool loader_load_static_data(struct loader *self, struct compile_error_list *error);
// ---- contract/cli/src/sources/tail.rs ----------------------------------------------------------

// Construct a `GraphBase` directly from an already-compiled `Sources` and merged `File` without
// re-lexing or re-parsing any Contract files (`LLP 1243.001` D3).
struct graph_base tail_graph_base_from_compiled(const struct sources_sources *sources, struct slice app_root, const struct ast_file *file);
// ---- contract/cli/src/sources/unique_names.rs --------------------------------------------------

// Each unit's own declarations, by namespace and name, to their program-unique names: the
// declared name when no earlier file (the root first, then depth-first `use` order) has it in
// that namespace, else `{name}__{file stem}`, numbered until unique. One file's two declarations
// of a name keep it, so the passes that refuse that refuse it.
struct scope_kind_slice_pair_slice_map_list loader_unique_names(const struct loader *self);
// Every declared name, by namespace, to the first unit that declares it and that unit's path, for
// refusing a name a file does not see — the generated ones too, so `Helper__ui` is no way around
// a `use`.
struct scope_kind_slice_pair_elsewhere_map loader_declared_elsewhere(const struct loader *self, struct scope_kind_slice_pair_slice_map_list unique);
// ---- contract/cli/src/sources/uses.rs ----------------------------------------------------------

// Offer the formatter only for files it will edit.
bool uses_editable(const struct sources_sources *sources, size_t unit, struct slice root);
// The module name for data code alone (`"contract": false`, LLP 1133.011 D12) that a `use` would
// bring, if one of `found` is.
const struct module_decl *loader_data_only(const struct loader *self, struct scope_kind_slice_pair_slice_map_list unique, struct scope_kind_slice_pair_list found);
// The fix for unit `index`, whose references `misses` name declarations of other files, in the
// order written.
struct use_fix loader_use_fix(const struct loader *self, size_t index, struct scope_missing_elsewhere_pair_list misses);
// A unit's path as a refusal shows it: from the app's root.
struct slice loader_shown(const struct loader *self, size_t unit);
// The specifier that brings unit `to` into unit `from`. Why naming `name` from unit `to` in unit
// `index` is not mechanical: a `use` brings every declaration of the name (a component and a
// style alike), and one of those may be a name this file declares or already brings from
// elsewhere.
struct slice_option loader_clash(const struct loader *self, size_t index, size_t to, struct slice name);
// Whether unit `from` loads unit `to`, through any chain of `use` and `members` lines.
bool loader_reaches(const struct loader *self, size_t from, size_t to);
// The specifier a `use` in unit `from` names unit `to` by — checked by resolving it from `from`,
// since a package's name need not lead to the same install from every directory.
struct slice_option loader_specifier(const struct loader *self, size_t from, size_t to);
struct slice_option loader_candidate_specifier(const struct loader *self, size_t from, size_t to);
// `to` as a `use` writes it from a file in `dir`: `./x.contract`, `./lib/x.contract`,
// `../x.contract`.
struct slice_option uses_relative(struct slice dir, struct slice to);
// `src` with `lines` written: each existing `use` line replaced (its indentation kept, and
// whatever follows its closing quote, a comment), and the new ones after the last `use` line,
// else after the comments that open the file.
struct slice uses_apply(struct slice src, struct use_line_list lines);
// The `use` lines each file of the program rooted at `path` lacks (LLP 1091 D1), for `contract
// fmt --uses`; the loader's other refusals as they are.
//
// The root's neighbours no `use` reaches yet are read too, as candidates that declare what the
// root lacks. A fix is kept only for a file the root reaches, through its `use` lines or the ones
// the fixes add, so an unrelated neighbour (another entry, a broken fixture) is never written;
// one whose own refusal stops the program is left out and the rest tried again.
bool uses_use_fixes(struct compile_cx *cx, struct slice path, struct slice src, struct slice app_root, struct use_fix_list *out, struct compile_error_list *error);
// The `.contract` files beside `root` (not its tests, nor `root`) that `reached` says no `use`
// reaches, sorted; a link to a file outside `root`'s directory is not one of them.
struct slice_list uses_unreached(struct slice root, struct slice_option policy_root, bool (*reached)(void *context, struct slice), void *context);
// The program-unique names of the components that take `style: sizing?`.
struct slice_set uses_sized_components(struct sources_unit_list units, struct scope_kind_slice_pair_slice_map_list unique);
bool loader_import_scopes(struct loader *self, struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *out, struct compile_error_list *error);
bool loader_declaration_shapes(const struct loader *self, size_t from, size_t to, const struct use_decl *u);
// ---- contract/cli/src/strings.rs ---------------------------------------------------------------

bool strings_load_with_manifest(struct slice app_root, const struct manifest *manifest, struct strings_strings **out, struct compile_error_list *error);
// ---- contract/cli/src/surface.rs ---------------------------------------------------------------

// The optional argument declarations emitted by the app's surface build.
#define SURFACE_ARGUMENTS_FILE TEXT(".shells/surfaces.json")
bool surface_arguments(struct slice app_root, struct slice_slice_list_map_option *out, struct compile_error *error);
// The keys each surface's `Actions` bind (`.shells/keys.json`, written by the game's last GPU
// build beside `surfaces.json`), each with the actions it drives; empty without one. It feeds a
// warning only, so an unreadable file is none.
struct slice_slice_slice_list_map_map surface_keys(struct slice app_root);
// The game Rust newer than the declaration at `declaration` (relative to the app's root), when
// some is.
struct slice_option surface_newer_rust_than(struct slice app_root, struct slice declaration);
// ---- contract/cli/src/symbols/hints.rs ---------------------------------------------------------

struct compile_error_list hints_authored_action_hints(const struct ast_file *file, struct compile_error_list all);
void hints_suggest(struct compile_error *error, struct slice_option candidate);
struct compile_error hints_action_hint(const struct ast_file *file, struct compile_error error, struct syntax_span_slice_option_map *supplied_hints);
// ---- contract/cli/src/terminal.rs --------------------------------------------------------------

// What to write for a target that cuts a line only at its end.
struct slice terminal_no_middle_ellipsis(struct slice target);
// What to write for a target that does not know the box around a corner.
struct slice terminal_no_concentric_corner(struct slice target);
// What to write for a target that cannot put room between lines.
struct slice terminal_no_line_gap(struct slice target);
// ---- contract/cli/src/termination.rs -----------------------------------------------------------

// Why some hundreds of rows pass the limit, and the lookup that takes one step for each row.
#define NESTED TEXT("It goes through a list again for each item, as `rows.filter(r => !ids.includes(r.id))` does. To look up ids, pass them as one text to a `fn`: `without(rows, `|${ids.join(\"|\")}|`)` with `fn without(rows: Row[], ids: string) -> Row[] = rows.filter(r => !ids.includes(`|${r.id}|`))`.")
// How many places, or other inputs, a warning names. An edit is most often at the first.
enum : size_t { PLACES = 6 };
// Put each input under one that has no limit at the same places and more, if there is one: until
// that one is capped, each of those places keeps a warning.
struct slice_termination_open_pair_list termination_join(struct slice_termination_open_pair_list open);
// One warning for the findings over the limit that repeat the same derive and need the same edit,
// in full at the worst place. The other places follow with the list steps each takes.
struct compile_error_list termination_worst(struct warnings_finding_compile_error_list findings, struct slice source, struct slice app);
struct slice termination_place(struct slice file, uint32_t line, uint32_t col);
struct slice termination_file(const struct compile_error *error, struct slice source, struct slice app);
// Replace the list-step warnings of a check with one for each input.
void termination_group(const struct plan *plan, struct sites_ref_sources_sources_ref_pair map, struct slice path, struct slice app, struct compile_error_list *out);
// The warnings that name no input, then one for each input at the first of its places, with
// whether it is a limit of the analysis.
struct compile_error_list_bool_compile_error_pair_list_pair termination_grouped(const struct termination *self, struct slice source, struct slice app);
struct warnings_finding_compile_error_list termination_warnings(struct termination_check check, struct sites_ref_sources_sources_ref_pair arg1);
// ---- contract/cli/src/text_ranges.rs -----------------------------------------------------------

// An action receives every range, so its parameter shows the use of one.
struct syntax_span_option text_ranges_parameter(const struct ast_action *action);
bool text_ranges_refuse(const struct ast_file *file, struct slice_option host, struct lower_error *error);
// ---- contract/cli/src/vnext.rs -----------------------------------------------------------------

struct pure_assert_scope pure_assert_scope_new(const struct plan *plan);
bool pure_assert_scope_slot(struct pure_assert_scope *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
bool pure_assert_scope_derive(struct pure_assert_scope *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
struct core_eval_step_list_option pure_assert_scope_executable(const struct pure_assert_scope *self, uint32_t _id);
struct u16_option pure_assert_scope_cut(const struct pure_assert_scope *self, struct u32_option _region);
// Leave a delay that depends on session input to the turn that arms the task. `tasks` is
// `contract_lower::LowerCapture::delays`.
bool vnext_check_delays(const struct plan *plan, struct task_list tasks, struct lower_error_list *error);
// Format an `exact_plan::Value` using canonical `exact_num::js` formatting for numbers.
struct slice vnext_format_value(const struct plan_value *value);
struct compile_error vnext_assert_err(struct slice id, struct slice message, struct syntax_span span);
// Evaluate all top-level pure `assert` declarations in `checked` at compile time using canonical
// `contract_lower` bytecode and `exact-core-eval` (`LLP 1223.002` D1). Emits 0 bytes into the
// shipped `Plan`; fails loudly with `assert-failed` on mismatch.
bool vnext_eval_asserts(const struct types_checked *checked, struct compile_error_list *error);
// ---- contract/cli/src/watch.rs -----------------------------------------------------------------

// The events the driver delivers: a tap, a field's text, and the platform's Back to a navigation
// root. A scroller's offset reaches the runner, but its `scroll` and `scrollend` are not
// dispatched yet.
extern const struct slice_list WATCH_HANDLERS;
struct compile_error watch_refusal(struct slice id, struct slice message, struct syntax_span span);
// The watch session has no carrier for the phone's TypeScript calls (LLP 1172.016 E2).
bool watch_check_app_sources(const struct ast_file *file, const struct plan *plan, const struct sources_sources *sources, struct compile_error_list *error);
// ---- contract/cli/src/workspace_policy.rs ------------------------------------------------------

struct active_policy active_policy_from_policy(const struct workspace_policy *policy);
// Reads raw bytes for `key` under `root` via handle-relative `Directory`, enforcing both
// `max_bytes` (e.g. `16 MiB` static data limit) and any active `WorkspacePolicy` root containment
// and per-file / aggregate byte budgets (`LLP 1234` D2, `LLP 1238.001` D3).
bool workspace_policy_read_static_data_bytes(struct active_policy *policy, struct slice root, struct slice key, size_t max_bytes, struct u8_list *out, struct static_data_read_error *error);
// Read manifest or localization bytes under the caller's workspace policy.
bool workspace_policy_read_app_bytes(struct active_policy *policy, struct slice root, struct slice path, struct u8_list *out, struct file_error *error);
// Reads `key` under `root` via handle-relative `Directory`, enforcing the active
// `WorkspacePolicy` containment and per-file / aggregate byte budgets when active.
bool workspace_policy_read_bounded_under(struct active_policy *policy, struct slice root, struct slice key, bool allow_pinned, struct slice *out, struct file_error *error);
// Reads a single file for diagnostic/fix harvesting: when a `WorkspacePolicy` is active, enforces
// containment and read budgets through `Directory`; otherwise falls back to
// `std::fs::read_to_string`.
struct slice_option workspace_policy_read_for_diagnostics(struct active_policy *policy, struct slice path);
// Attaching a checked source to a diagnostic observes the same root and byte bounds as reading it
// for a fix. The captured bytes may exist only in an editor.
struct slice_option workspace_policy_diagnostic_source(struct active_policy *policy, struct slice path, struct slice_option captured);
bool workspace_policy_read_relative_bounded(struct directory directory, struct slice relative, size_t max_bytes, struct u8_list *out, struct file_error *error);
bool workspace_policy_utf8(struct slice path, struct slice *out, struct file_error *error);
#endif
