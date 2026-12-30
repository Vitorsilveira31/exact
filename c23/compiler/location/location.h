// Pure URL canonicalization, typed location values, static redirects, and cold projection. No
// navigation history or mutable singleton is part of this crate (LLP 1177.006, LLP 1212 D1).
#ifndef COMPILER_LOCATION_H
#define COMPILER_LOCATION_H
#include "../base/common.h"

struct wire {
    struct slice path;
    struct slice_slice_map query;
    struct slice_option context;
    struct slice_slice_map outlets;
};

// The chosen spelling: ordinary path plus typed query parameters.
struct query {
    char unused;
};

// The decoded segments admitted by a statically enumerated route (LLP 1235 D2).
struct static_pages {
    struct slice_list value;
};

struct static_pages_option {
    bool some;
    struct static_pages value;
};

// One declared route row.
struct declared_declared {
    struct slice name;
    struct slice pattern;
    // The index of the parent row.
    struct size_option parent;
    bool tab;
    bool notfound;
    struct static_pages_option pages;
};

enum model_kind_kind : uint8_t {
    MODEL_KIND_TEXT,
    MODEL_KIND_UINT,
    MODEL_KIND_SAFE_UINT,
    MODEL_KIND_SAFE_INT,
    MODEL_KIND_BOOL,
    MODEL_KIND_ENUM,
};
struct model_kind {
    enum model_kind_kind kind;
    union {
        struct slice_list enum_;
    };
};

// One typed parameter declaration attached to a declared route row (`LLP 1209` D1, `LLP 1212.000`
// D3).
struct declared_param {
    size_t route_index;
    struct slice name;
    struct model_kind kind;
    bool required;
    bool identity;
    struct slice_option default_value;
};

// Inbound deep-link / Handoff / `openWindow` window targeting policy (`LLP 1212.000` D3).
enum window_policy : uint8_t {
    // Navigate the active window; explicit `openWindow(...)` spawns a new window.
    WINDOW_POLICY_CURRENT = 0,
    // Deduplicate by canonical entity identity (path params + `identity` query params).
    WINDOW_POLICY_REUSE = 1,
    // Deduplicate singleton utility windows by route name (`exact:route:<name>`).
    WINDOW_POLICY_SINGLE = 2,
    // Always spawn a fresh rooted window.
    WINDOW_POLICY_NEW = 3,
};

enum reason : uint8_t {
    REASON_TABLE,
    REASON_SYNTAX,
    REASON_ESCAPE,
    REASON_UTF8,
    REASON_UNKNOWN_ROUTE,
    REASON_UNKNOWN_PARAMETER,
    REASON_DUPLICATE,
    REASON_MISSING,
    REASON_TYPE,
    REASON_PLACEMENT,
    REASON_LIMIT,
};

struct model_refusal {
    enum reason reason;
    struct slice detail;
    struct slice fix;
};

enum model_parameter_kind : uint8_t {
    MODEL_PARAMETER_TEXT,
    MODEL_PARAMETER_UINT,
    MODEL_PARAMETER_SAFE_UINT,
    MODEL_PARAMETER_SAFE_INT,
    MODEL_PARAMETER_BOOL,
    MODEL_PARAMETER_ENUM,
};
struct model_parameter {
    enum model_parameter_kind kind;
    union {
        struct slice text;
        uint64_t uint;
        uint64_t safe_uint;
        int64_t safe_int;
        bool bool_;
        struct slice enum_;
    };
};

struct location_model_param {
    struct slice name;
    struct model_kind kind;
    bool required;
};

enum model_place_kind : uint8_t {
    MODEL_PLACE_MAIN,
    MODEL_PLACE_CONTEXT,
    MODEL_PLACE_OUTLET,
};
struct model_place {
    enum model_place_kind kind;
    union {
        struct slice outlet;
    };
};

enum model_presentation : uint8_t {
    MODEL_PRESENTATION_COLUMN,
    MODEL_PRESENTATION_MODAL,
    MODEL_PRESENTATION_MODAL_ON_PHONE,
};

struct location_model_param_list {
    struct location_model_param *at;
    uint32_t count, room;
};

struct model_place_list {
    struct model_place *at;
    uint32_t count, room;
};

struct model_route {
    struct slice name;
    struct slice pattern;
    // Path parameters are named by `:name` in the pattern; the remainder are query
    // parameters.
    struct location_model_param_list params;
    struct model_place_list places;
    struct slice_list contexts;
    struct slice_option default_context;
    struct slice_list outlets;
    struct slice_option parent;
    enum model_presentation presentation;
};

struct slice_model_parameter_map {
    struct slice_model_parameter_map_entry *at;
    uint32_t count, room;
};

struct model_destination {
    struct slice route;
    struct slice_model_parameter_map params;
};

struct model_destination_option {
    bool some;
    struct model_destination value;
};

struct slice_model_location_map {
    struct slice_model_location_map_entry *at;
    uint32_t count, room;
};

struct model_location {
    struct model_destination destination;
    struct model_destination_option context;
    struct slice_model_location_map outlets;
    struct slice_option fragment;
};

struct model_route_list {
    struct model_route *at;
    uint32_t count, room;
};

struct model_routes {
    struct model_route_list rows;
    struct route_index *index;
};

struct slice_static_pages_map {
    struct slice_static_pages_map_entry *at;
    uint32_t count, room;
};

struct model_pattern_node_list {
    struct model_pattern_node *at;
    uint32_t count, room;
};

struct route_index {
    // An earlier row owns a URL that a later row also matches.
    bool shares_urls;
    struct slice_size_map names;
    struct slice_static_pages_map pages;
    struct model_pattern_node_list patterns;
};

enum model_shape_kind : uint8_t {
    MODEL_SHAPE_INLINE,
    MODEL_SHAPE_HEAP,
};
// Where a pattern holds a literal segment rather than a capture.
struct model_shape {
    enum model_shape_kind kind;
    union {
        uint64_t inline_;
        struct bool_list heap;
    };
};

struct model_shape_slice_list_set_map {
    struct model_shape_slice_list_set_map_entry *at;
    uint32_t count, room;
};

// Patterns of one length and shape, with their literals projected onto each set of positions a
// later pattern shares with them.
struct shape_group {
    struct slice_list_list rows;
    struct model_shape_slice_list_set_map projections;
};

struct size_model_shape_pair_shape_group_map {
    struct size_model_shape_pair_shape_group_map_entry *at;
    uint32_t count, room;
};

struct size_size_pair_model_shape_list_map {
    struct size_size_pair_model_shape_list_map_entry *at;
    uint32_t count, room;
};

struct size_size_slice_triple_model_shape_set_map {
    struct size_size_slice_triple_model_shape_set_map_entry *at;
    uint32_t count, room;
};

// Shape groups, indexed by each position: the shapes of a length that hold a capture there, and
// the shapes with a row that holds a given literal there.
struct model_shapes {
    struct size_model_shape_pair_shape_group_map groups;
    struct size_size_pair_model_shape_list_map captures;
    struct size_size_slice_triple_model_shape_set_map literals;
};

struct model_pattern_node {
    struct size_option capture;
    // Edges by decoded literal, as the segments of an address are decoded before lookup.
    struct slice_size_map literals;
    struct size_list rows;
};

// A route's path and parameter types, independent of its tab and parent.
struct path_pattern {
    struct slice name;
    struct slice pattern;
    struct location_model_param_list params;
};

// One unconditional redirect rule from a retired or aliased pattern to a declared target route.
struct redirect_redirect {
    struct slice from_pattern;
    // Target route name declared in the owning `Routes` table.
    struct slice to_route;
    // Pairs of `(target_param, source_capture)` mapping path captures into the destination.
    struct slice_slice_pair_list param_map;
    // HTTP status code for web/server emission (301, 302, 307, or 308).
    uint16_t status;
};

// The validated outcome of resolving a URL through a `RedirectTable`.
struct resolved_redirect {
    struct slice url;
    struct model_location location;
    bool redirected;
    struct u16_option status;
};

struct redirect_redirect_list {
    struct redirect_redirect *at;
    uint32_t count, room;
};

// Validated, statically acyclic redirect table bound to a `Routes` table.
struct redirect_table {
    const struct model_routes *routes;
    struct redirect_redirect_list rules;
};

struct window_policy_list {
    enum window_policy *at;
    uint32_t count, room;
};

struct model_parameter_option {
    bool some;
    struct model_parameter value;
};

struct declared_declared_list {
    struct declared_declared *at;
    uint32_t count, room;
};

struct declared_param_list {
    struct declared_param *at;
    uint32_t count, room;
};

struct location_model_param_list_list {
    struct location_model_param_list *at;
    uint32_t count, room;
};

struct window_policy_slice_option_pair {
    enum window_policy first;
    struct slice_option second;
};

struct window_policy_option {
    bool some;
    enum window_policy value;
};

struct size_model_shape_pair {
    size_t first;
    struct model_shape second;
};

struct model_shape_list {
    struct model_shape *at;
    uint32_t count, room;
};

struct model_shape_set {
    struct model_shape *at;
    uint32_t count, room;
};

struct model_shape_ref_list {
    const struct model_shape **at;
    uint32_t count, room;
};

struct path_pattern_list {
    struct path_pattern *at;
    uint32_t count, room;
};

struct model_route_ref_slice_pair_list {
    struct model_route_ref_slice_pair *at;
    uint32_t count, room;
};

struct model_route_ref_slice_pair {
    const struct model_route *first;
    struct slice second;
};

struct path_pattern_slice_pair_list {
    struct path_pattern_slice_pair *at;
    uint32_t count, room;
};

struct path_pattern_slice_pair {
    struct path_pattern first;
    struct slice second;
};

struct slice_static_pages_pair_list {
    struct slice_static_pages_pair *at;
    uint32_t count, room;
};

struct slice_static_pages_pair {
    struct slice first;
    struct static_pages second;
};

struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple {
    struct declared_declared_list first;
    struct slice_list second;
    struct slice_list third;
    struct declared_param_list fourth;
    struct redirect_redirect_list fifth;
    struct window_policy_list sixth;
};

struct model_refusal_option {
    bool some;
    struct model_refusal value;
};

struct slice_model_parameter_map_entry {
    struct slice key;
    struct model_parameter value;
};

struct slice_static_pages_map_entry {
    struct slice key;
    struct static_pages value;
};

struct slice_model_location_map_entry {
    struct slice key;
    struct model_location value;
};

struct size_model_shape_pair_shape_group_map_entry {
    struct size_model_shape_pair key;
    struct shape_group value;
};

struct model_shape_slice_list_set_map_entry {
    struct model_shape key;
    struct slice_list_set value;
};

struct size_size_pair_model_shape_list_map_entry {
    struct size_size_pair key;
    struct model_shape_list value;
};

struct size_size_slice_triple_model_shape_set_map_entry {
    struct size_size_slice_triple key;
    struct model_shape_set value;
};

#include "support.h"

// ---- location/src/codec.rs ---------------------------------------------------------------------

bool query_write(const struct query *self, const struct model_routes *_table, struct wire w, struct slice *out, struct model_refusal *error);
bool query_read(const struct query *self, const struct model_routes *_table, struct slice url, struct wire *out, struct model_refusal *error);
bool query_encode(const struct query *self, const struct model_routes *table, const struct model_location *value, struct slice *out, struct model_refusal *error);
bool query_parse(const struct query *self, const struct model_routes *table, struct slice url, struct model_location *out, struct model_refusal *error);
void codec_push_query(struct slice pattern, struct slice_model_parameter_map params, struct builder *out, struct u8_x24 *buf);
bool codec_split_query_pairs(struct slice url, bool (*keep)(void *context, struct slice_option), void *context, struct slice_slice_slice_map_pair *out, struct model_refusal *error);
struct model_refusal codec_bad_path(void);
bool codec_encode_destination(const struct model_routes *table, const struct model_destination *d, struct slice_slice_slice_map_pair *out, struct model_refusal *error);
bool codec_parse_at(const struct query *codec, const struct model_routes *table, struct slice url, size_t depth, size_t *count, struct model_location *out, struct model_refusal *error);
bool codec_parse_kind_borrowed(struct model_kind kind, struct slice text, struct model_parameter_option *out, struct slice *error);
bool codec_decode_destination_cow(const struct model_routes *table, struct slice path, struct slice_slice_map query, struct model_destination *out, struct model_refusal *error);
bool codec_decode_destination(const struct model_routes *table, struct slice path, struct slice_slice_map query, struct model_destination *out, struct model_refusal *error);
struct slice codec_join_query(struct slice path, struct slice_slice_map query);
// Decode every pair, including external parameters that a redirect forwards.
bool codec_split_query(struct slice url, struct slice_slice_slice_map_pair *out, struct model_refusal *error);
void codec_push_escaped(struct slice value, struct builder *out);
bool codec_unescape_cow(struct slice value, struct slice *out, struct model_refusal *error);
// Canonicalize an unmatched path using a root row's query declarations.
bool model_routes_unmatched_url(const struct model_routes *self, struct slice url, struct slice *out, struct model_refusal *error);
// Open with the chosen spelling, using only the table and URL.
bool model_routes_open(const struct model_routes *self, struct slice url, struct model_location *out, struct model_refusal *error);
// Open a URL that may carry an optional `#fragment`, keeping fragment off route identity.
bool model_routes_open_with_fragment(const struct model_routes *self, struct slice url, struct model_location *out, struct model_refusal *error);
// Share the complete location, retaining any visible context and outlets.
bool model_routes_url(const struct model_routes *self, const struct model_location *value, struct slice *out, struct model_refusal *error);
// Share the complete location including its normalized `#fragment` when present.
bool model_routes_url_with_fragment(const struct model_routes *self, const struct model_location *value, struct slice *out, struct model_refusal *error);
// ---- location/src/declared.rs ------------------------------------------------------------------

bool declared_with_table_typed(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct declared_param_list typed_params, bool (*f)(void *context, const struct model_routes *, struct location_model_param_list_list, struct slice *out, struct model_refusal *error), void *context, struct slice *out, struct model_refusal *error);
bool declared_with_table_typed_window_policy_slice_option_pair(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct declared_param_list typed_params, bool (*f)(void *context, const struct model_routes *, struct location_model_param_list_list, struct window_policy_slice_option_pair *out, struct model_refusal *error), void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error);
// Resolve static redirects and canonicalize `raw` against a declared route table with typed
// parameter schemas, E5 tab contexts, and optional `#fragment` preservation (`LLP 1212` D1).
bool declared_canonical_resolved(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct declared_param_list typed_params, struct redirect_redirect_list redirects, bool allow_fragment, struct slice_option raw, struct slice *out, struct model_refusal *error);
bool declared_spell_url(const struct model_routes *table, struct declared_declared_list rows, struct location_model_param_list_list param_defs, bool allow_fragment, struct slice url, struct slice *out, struct model_refusal *error);
// The canonical URL of `raw` under the table, or its refusal; `None` checks the table alone and
// answers the empty string. `params` are the router's declared parameter names and `queries` the
// table's query names. An unmatched URL is spelled by the notfound row when there is one and the
// whole table reopens that spelling.
bool declared_canonical(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct slice_option raw, struct slice *out, struct model_refusal *error);
// The refusal of a router whose parameter record is not the declared one.
struct model_refusal declared_undeclared(void);
// ---- location/src/entity.rs --------------------------------------------------------------------

enum window_policy window_policy_from_u32(uint32_t value);
// Resolve static redirects and compute the canonical `targetContentIdentifier` for `raw` using
// the matched route's declared `WindowPolicy` (or `policy_override` when supplied).
bool entity_canonical_entity_key(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct declared_param_list typed_params, struct redirect_redirect_list redirects, struct window_policy_list policies, struct slice_option webpage_origin, struct slice raw, struct slice_option *out, struct model_refusal *error);
// Same as `canonical_entity_key`, overriding the target route's default policy (e.g.
// `openWindow(path(...), reuse=true)` or `reuse=false`).
bool entity_canonical_entity_key_for_policy(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct declared_param_list typed_params, struct redirect_redirect_list redirects, enum window_policy policy_override, struct slice_option webpage_origin, struct slice raw, struct slice_option *out, struct model_refusal *error);
// Return the matched policy with its key so an inbound open can distinguish the two unkeyed
// destinations, the current window and a new one.
bool entity_canonical_window_target(struct declared_declared_list rows, struct slice_list params, struct slice_list queries, struct declared_param_list typed_params, struct redirect_redirect_list redirects, struct window_policy_list policies, struct window_policy_option policy_override, struct slice_option webpage_origin, struct slice raw, struct window_policy_slice_option_pair *out, struct model_refusal *error);
// ---- location/src/model.rs ---------------------------------------------------------------------

enum : size_t { MODEL_MAX_DEPTH = 8 };
enum : size_t { MODEL_MAX_NODES = 64 };
// Largest unsigned integer represented losslessly by Contract/Plan binary64 numbers (2^53 - 1).
enum : uint64_t { SAFE_INT_MAX = 9007199254740991ull };
struct model_refusal model_refuse(enum reason reason, struct slice detail, struct slice fix);
void model_refusal_put(struct builder *b, const struct model_refusal *self);
static inline struct slice model_refusal_text(const struct model_refusal *self) {
    struct builder b = {};
    model_refusal_put(&b, self);
    return built(&b);
}
bool model_parameter_matches_kind(const struct model_parameter *self, struct model_kind kind);
struct slice model_parameter_as_str(const struct model_parameter *self, struct u8_x24 *buf);
struct slice model_destination_route(const struct model_destination *self);
// Encoded fragment body without leading `#`, or `None` when absent.
struct slice_option model_location_fragment(const struct model_location *self);
// Attach or clear a fragment; empty strings normalize to `None`.
struct model_location model_location_with_fragment(struct model_location self, struct slice_option fragment);
struct static_pages static_pages_new(struct slice_list values);
bool static_pages_contains(const struct static_pages *self, struct slice segment);
bool static_pages_accepts(const struct static_pages *self, struct slice pattern, struct slice_list segments);
bool static_pages_is_empty(const struct static_pages *self);
struct model_shape model_shape_from_parts(struct slice_list parts);
bool model_shape_get(const struct model_shape *self, size_t at);
struct model_shape model_shape_intersect(const struct model_shape *self, const struct model_shape *other);
struct slice_list model_project(struct slice_list parts, const struct model_shape *shared);
// Two patterns of one length overlap exactly when they agree on every position where both hold
// literals. Only a shape with a capture or the same literal at the pattern's most selective
// literal position can overlap it; a pattern meets each such shape once, and each stored pattern
// enters a projection once, whatever the declaration order. Choosing that position reads two
// stored lengths at each literal position, one visit per position; every candidate shape walked
// is a visit, counted where it is yielded.
bool model_overlaps(struct model_shapes *shapes, struct slice_list parts, void (*visit)(void *context), void *context);
// The shapes of patterns of `length` segments with a capture or `part` at position `at`, one
// visit for each shape yielded.
struct model_shape_ref_list model_candidates(const struct model_shapes *shapes, size_t length, size_t at, struct slice part, void (*visit)(void *context), void *context);
bool model_insert(struct model_shapes *shapes, struct slice_list parts, struct model_shape shape, void (*visit)(void *context), void *context);
void route_index_insert(struct route_index *self, struct slice pattern, size_t row);
struct size_option route_index_find(const struct route_index *self, struct model_route_list rows, struct slice_list parts, void (*visit)(void *context), void *context);
bool model_valid_path_text(struct slice value);
bool model_identifier(struct slice s);
bool model_contract_identifier(struct slice s);
// Check declared open URL patterns in source order. Of two rows that match one URL, the earlier
// owns it, and must hold the literal at the first position where one row has a literal and the
// other a capture (LLP 1172.011 §1). Returns whether any rows share a URL.
bool model_check_path_patterns(struct path_pattern_list rows, bool *out, struct model_refusal *error);
// The decoded text of a pattern's literal. Test for a capture first: an escaped colon is part of
// a literal.
struct slice model_literal(struct slice part);
// A plain literal needs no escaping in a route pattern (RFC 3986 §2.3).
bool model_plain_literal(struct slice part);
// All literals must be plain when capture rows overlap (LLP 1172.011 §1).
bool model_plain_pattern(struct slice path);
// Only a table with intersecting capture rows needs the wider named-path check.
bool model_overlapping_captures(struct slice_list patterns);
bool model_segment_overlaps(struct path_pattern a, struct slice sx, struct path_pattern b, struct slice sy);
struct model_refusal model_invalid_table(struct slice name);
// A pattern under the comparison key of the web publisher.
bool model_pattern_key(struct slice pattern, struct slice name, struct slice *out, struct model_refusal *error);
bool model_index_patterns_path_pattern(struct path_pattern_list rows, struct path_pattern (*pattern_of)(void *context, const struct path_pattern *), void *pattern_of_context, bool (*open)(void *context, const struct path_pattern *), void *open_context, void (*accepted)(void *context, size_t, size_t), void *accepted_context, bool *out, struct model_refusal *error);
bool model_index_patterns_model_route_ref_slice_pair(struct model_route_ref_slice_pair_list rows, struct path_pattern (*pattern_of)(void *context, struct model_route_ref_slice_pair), void *pattern_of_context, bool (*open)(void *context, struct model_route_ref_slice_pair), void *open_context, void (*accepted)(void *context, size_t, size_t), void *accepted_context, bool *out, struct model_refusal *error);
bool model_index_patterns_path_pattern_slice_pair(struct path_pattern_slice_pair_list rows, struct path_pattern (*pattern_of)(void *context, const struct path_pattern_slice_pair *), void *pattern_of_context, bool (*open)(void *context, const struct path_pattern_slice_pair *), void *open_context, void (*accepted)(void *context, size_t, size_t), void *accepted_context, bool *out, struct model_refusal *error);
// An absolute route pattern has one part per segment and none at the root.
struct slice_list model_parts(struct slice pattern);
bool model_routes_new(struct model_route_list rows, struct model_routes *out, struct model_refusal *error);
// Build a table with finite domains for the named single-capture routes.
bool model_routes_with_static_pages(struct model_route_list rows, struct slice_static_pages_pair_list pages, struct model_routes *out, struct model_refusal *error);
const struct static_pages *model_routes_static_pages(const struct model_routes *self, struct slice name);
bool model_routes_checked(struct model_route_list rows, struct route_index index, struct model_routes *out, struct model_refusal *error);
const struct model_route *model_routes_path_row_slices(const struct model_routes *self, struct slice_list parts);
struct model_route_list model_routes_rows(const struct model_routes *self);
bool model_routes_row(const struct model_routes *self, struct slice name, const struct model_route **out, struct model_refusal *error);
bool model_routes_destination(const struct model_routes *self, struct slice route, struct slice_model_parameter_map params, struct model_destination *out, struct model_refusal *error);
bool model_routes_validate(const struct model_routes *self, const struct model_location *value, struct model_refusal *error);
// ---- location/src/redirect.rs ------------------------------------------------------------------

// Validate redirect patterns, target routes, disjointness from declared routes, and mappings.
bool redirect_table_new(const struct model_routes *routes, struct redirect_redirect_list rules, struct redirect_table *out, struct model_refusal *error);
// Resolve a URL through static redirects and validate/canonicalize the resulting destination
// (including query parameters and `#fragment`) through the typed location codec.
bool redirect_table_resolve(const struct redirect_table *self, struct slice raw, struct resolved_redirect *out, struct model_refusal *error);
// Project path captures into the target before its typed route codec runs.
bool redirect_table_rewrite(struct redirect_redirect_list rules, struct slice raw, bool (*pattern)(void *context, struct slice, struct slice *out, struct model_refusal *error), void *context, struct slice_u16_option_pair *out, struct model_refusal *error);
bool redirect_intersects(struct slice_list a, struct slice_list b);
// ---- location/src/url.rs -----------------------------------------------------------------------

// The browser's `pathname + search` for `https://x` plus an absolute path. A missing leading
// slash is prefixed before parsing; fragments disappear, and an empty query contributes no `?`.
struct slice url_canonical(struct slice location);
// The browser's `hash` without its `#`: what follows the first `#`, with the fragment
// percent-encode set applied (WHATWG URL: C0 controls, space, `"`, `<`, `>`, `` ` `` and every
// non-ASCII byte); `""` when there is none.
struct slice url_fragment_of(struct slice location);
// Encode a raw fragment body (without leading `#`) using the WHATWG fragment percent-encode set,
// matching `fragment_of` (keeps leading spaces after `#`, trims trailing C0/space, and strips
// ASCII tabs/newlines).
struct slice url_encode_fragment(struct slice fragment);
// Derive a location from a host's incoming URL, its fragment kept. For non-HTTP schemes the
// authority is the first path segment, so `interview://post/42` is `/post/42`. A scheme without
// `//` uses everything after `:` as that path without doubling a leading `/`.
struct slice url_location_of(struct slice href);
// JavaScript's `encodeURIComponent` for a Rust string.
struct slice url_encode_uri_component(struct slice value);
// A web path's comparison key uses the same spelling as the route index's finite domains. Only a
// raw colon in a pattern introduces a capture.
struct slice_option url_web_path_key(struct slice path, bool pattern);
// Print a pattern's literal as [canonical] spells it, with its own escapes kept.
void url_push_literal(struct slice part, struct builder *out);
// Encode a route parameter that survives standard URL canonicalization.
bool url_encode_route_segment(struct slice value, struct slice *out, struct model_refusal *error);
// The `id` a fragment names when percent-decoded as UTF-8; `None` for invalid UTF-8.
struct slice_option url_fragment_id(struct slice fragment);
// Lossy percent-decoder (`plus = true` decodes `+` as space).
struct slice url_decode_url(struct slice input, bool plus);
// `URLSearchParams.get` on a URL string: first occurrence, form-decoded, `""` when absent.
struct slice url_search_param_url(struct slice url, struct slice name);
struct slice url_clean(struct slice input, bool trim_start);
struct slice_slice_pair_option url_scheme(struct slice input);
// Whether the path and query already have the spelling produced by [canonical].
bool url_is_canonical(struct slice url);
void url_encode_into(struct builder *out, struct slice input, bool (*escape)(void *context, uint8_t), void *context);
struct slice url_encode(struct slice input, bool (*escape)(void *context, uint8_t), void *context);
struct u8_list url_decode_bytes(struct slice input, bool plus);
#endif
