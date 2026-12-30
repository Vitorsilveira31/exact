// A location, a retained stack per tab, and six pure verbs.
#ifndef COMPILER_ROUTE_H
#define COMPILER_ROUTE_H
#include "../location/location.h"

// Every table parameter, including unbound names as `""`. JSON keys are sorted;
// `Table::param_names` supplies the first-declaration order for plan records.
//
// A map from name to value in name order, as one sorted vector: a table has a handful of names,
// and a tree map compiles its code per type (LLP 1047 §6). Equality, iteration, `Debug`,
// `FromIterator` (the last of equal names wins) and the JSON object are a `BTreeMap<String,
// String>`'s.
struct route_params {
    struct slice_slice_pair_list value;
};

// One declaration. A notfound row uses an empty pattern.
struct route_route {
    // The route's distinct name.
    struct slice name;
    // An absolute path of literal segments and `:identifier` segments.
    struct slice pattern;
    // Index of the declared parent, if any.
    struct size_option parent;
    // This row is a tab root.
    bool tab;
    // Absorb a location that no pattern matches.
    bool notfound;
    // Optional closed parameter domain (`LLP 1235` D2): `Some(values)` restricts a
    // parameterized route's `:param` segment to decoded values in `values` (matching nothing
    // when `values` is empty); `None` admits any non-empty segment.
    struct slice_list_option allowed_values;
};

struct route_route_list {
    struct route_route *at;
    uint32_t count, room;
};

// The declaration, in match order. Validate once with `Table::check`.
struct route_table {
    // Earlier patterns win; this is also parameter declaration order.
    struct route_route_list routes;
};

// A location's screen and decoded parameter record.
struct match {
    // The first matching route's name, or the first notfound row's name.
    struct slice name;
    // All the table's parameter names, unbound names empty.
    struct route_params params;
};

// An entry before it has a visit id. `Table::chain` does not spend ids.
struct route_destination {
    // The screen's name.
    struct slice name;
    // Its canonical path and query.
    struct slice url;
    // The tab whose stack holds this entry.
    struct slice tab;
    // Parameters bound by this screen's own pattern.
    struct route_params params;
};

// One visit to a screen. @ref LLP 1038 §3 — Entry; LLP 1153 D5.
struct route_entry {
    // A monotone visit id, never reused.
    uint64_t id;
    // The screen's name.
    struct slice name;
    // Its canonical path and query.
    struct slice url;
    // The tab whose stack holds this entry, including a cross-tab push.
    struct slice tab;
    // All the table's parameter names, unbound names empty.
    struct route_params params;
    // What the location that last named this visit had after its `#`, fragment-encoded
    // (`fragment_of`); `""` when none. It is no part of the screen's identity: `url` is.
    struct slice fragment;
};

struct route_entry_list {
    struct route_entry *at;
    uint32_t count, room;
};

// A retained stack. @ref LLP 1038 §3 — Router.
struct tab {
    // The tab root's route name.
    struct slice name;
    // Root first; never empty after a successful launch.
    struct route_entry_list stack;
};

struct tab_list {
    struct tab *at;
    uint32_t count, room;
};

// Navigation is one serializable value. @ref LLP 1038 §3 — Router.
struct router {
    // The selected tab's name.
    struct slice tab;
    // All retained tabs, in declaration order: every declared tab, except after a rooted
    // launch (`root`), which retains the tabs selected since.
    struct tab_list tabs;
    // The next visit id. A fresh value begins at zero.
    uint64_t next;
};

// A static table reject, using D2's reject ids.
struct check_error {
    // `route-duplicate`, `route-shadowed`, `route-parent-param`, or `route-pattern`.
    struct slice code;
    // The offending row's index.
    size_t route;
    // What the declaration must fix.
    struct slice message;
};

// A path formatting error; its code is `route-unknown` (D3).
struct path_error {
    // The compiler's reject id.
    struct slice code;
    // The unknown route or wrong arity.
    struct slice message;
};

// A verb did not commit. The caller journals this message once.
struct route_refusal {
    // The reason the input value was returned unchanged.
    struct slice message;
};

// Presentation of a route row inside a live session stack.
enum stack_presentation : uint8_t {
    // Ordinary push onto the enclosing stack (or active modal stack).
    STACK_PRESENTATION_PUSH,
    // Sheet presentation starting a new modal stack over what sits beneath.
    STACK_PRESENTATION_SHEET,
    // Full-screen modal presentation starting a new modal stack.
    STACK_PRESENTATION_FULL_SCREEN,
    // Sheet on compact width classes, ordinary push on regular width classes (`LLP 1209`
    // D1/D3).
    STACK_PRESENTATION_MODAL_ON_COMPACT,
};

// Host width class governing responsive presentations (`ModalOnCompact`).
enum width_class : uint8_t {
    // Phone / compact container: `ModalOnCompact` resolves to `Sheet`.
    WIDTH_CLASS_COMPACT,
    // Tablet / desktop regular container: `ModalOnCompact` resolves to `Push`.
    WIDTH_CLASS_REGULAR,
};

// Physical vertical hinge bounding rectangle on a dual-screen foldable in logical px/pt (`LLP
// 1212.003` D1).
struct hinge_rect {
    // Leading (physical left) X coordinate of the hinge in window coordinates.
    uint32_t x_px;
    // Horizontal thickness of the hinge/fold seam in logical px/pt.
    uint32_t width_px;
};

// Settled outlet-local column layout rectangle emitted by `compute_column_rects` (`LLP 1212.003`
// D1).
struct column_rect {
    // Zero-based column ordinal (`0..=2`).
    uint8_t column;
    // Outlet-local X offset of this column's frame.
    uint32_t x_px;
    // Logical width of this column's containing block.
    uint32_t width_px;
    // False when hidden on a 2-segment foldable showing columns 1 and 2 of a 3-pane split,
    // and when the person has hidden the column, which then keeps its width.
    bool visible;
};

struct hinge_rect_option {
    bool some;
    struct hinge_rect value;
};

// Continuous viewport geometry governing responsive modal and adaptive split projection (`LLP
// 1212.000` D2, `LLP 1212.003` D1, `LLP 1245.000` S1).
struct viewport_geometry {
    // Logical viewport width in px/pt.
    uint32_t width_px;
    // True on dual-screen vertical-split foldables (`horizontal-viewport-segments: 2`).
    bool dual_screen;
    // A compact host collapses automatic splits without changing the viewport.
    bool compact_split;
    // Optional physical vertical hinge rectangle in window coordinates (`None` when
    // single-screen or normalized away from degenerate bounds). Note: `width_px == 0` with
    // `x_px > 0` represents a zero-width separating crease (`LLP 1245.000` S1).
    struct hinge_rect_option hinge;
#if EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT
    // One bit for each split row whose pane the person has hidden.
    uint32_t hidden_panes;
#endif
};

struct column_rect_list {
    struct column_rect *at;
    uint32_t count, room;
};

// Active split column rectangles and optional `empty=` placeholder placement for the selected tab
// (`LLP 1212.003` D1).
struct active_split_layout {
    // Active column rectangles in outlet-local coordinates (`1..=3` entries).
    struct column_rect_list columns;
    // Space for each leading pane and the detail after reserving sibling widths.
    struct u32_x2 pane_room;
    // Active `empty=` placeholder `(route_one_based, column_ordinal)` when the selected tab's
    // topmost non-modal visit is an open split route at `column < 2` and no modal is
    // presented.
    struct u32_u8_pair_option placeholder;
    // Zero-based index into `projected` where the selected tab's visits start.
    size_t active_start;
    // Exclusive index into `projected` where the selected tab's visits end.
    size_t active_end;
};

// Static adaptive split configuration attached to a declared parent route (`LLP 1212.000` D2).
struct split_spec {
    // Zero-based index into `table.routes`.
    size_t route;
    // Preferred logical width of this route's column.
    uint32_t width;
    // Authored width threshold in logical pixels, or zero for automatic placement.
    uint32_t min_width;
    // Minimum chosen width, or zero for a fixed pane.
    uint32_t min_pane;
    // Maximum chosen width, or zero for a fixed pane.
    uint32_t max_pane;
};

struct stack_presentation_option {
    bool some;
    enum stack_presentation value;
};

// What the pane of one visit asks for in place of its route's declaration.
struct pane_request {
    // How the page is presented.
    struct stack_presentation_option presentation;
    // The logical width of its column in an open split. A width of 0 hides the column.
    struct u32_option width;
};

struct split_spec_list {
    struct split_spec *at;
    uint32_t count, room;
};

struct u64_pane_request_map {
    struct u64_pane_request_map_entry *at;
    uint32_t count, room;
};

struct u64_pane_request_map_option {
    bool some;
    struct u64_pane_request_map value;
};

// Declared splits, and the widths that visits ask for instead.
struct split_panes {
    // The splits that the route table declares.
    struct split_spec_list specs;
    // The requests of the mounted panes, by visit identity.
    struct u64_pane_request_map_option requests;
};

// One projected live visit emitted by `project_stacks`.
struct projected_visit {
    // Visit identity.
    uint64_t visit_id;
    // One-based declared route index (0 when unmatched).
    uint32_t route;
    // One-based selected tab index for visits on the selected tab's stack; 0 for inactive
    // tabs.
    uint32_t presented_stack;
    // Zero-based position within its presented group (column stack or modal stack).
    uint32_t order;
    // Zero-based split column ordinal (`0..=2`); `0` for non-split and modal entries (`LLP
    // 1212.000` D2).
    uint8_t column;
    // `None` for the base stack; `Some(modal_root_visit_id)` for a modal root and its pushed
    // descendants.
    struct u64_option modal_group;
    // Presentation of this visit row (`Push` for ordinary descendants even inside a modal
    // group).
    enum stack_presentation presentation;
    // True only for the single topmost visit of the selected tab.
    bool is_top;
    // True for any visit covered by a later visit in its column, beneath a modal, or on an
    // inactive tab.
    bool inert;
};

// Development observations of one publication's checked routing work.
struct table_work {
    char unused;
};

struct table_pattern_node_list {
    struct table_pattern_node *at;
    uint32_t count, room;
};

struct patterns {
    struct table_pattern_node_list nodes;
    bool has_constrained;
};

// A table's route patterns indexed in declaration order, with its fallback row.
struct pattern_index {
    struct patterns patterns;
    struct size_option fallback;
};

struct launch_index {
    struct pattern_index patterns;
    struct slice_u32_pair_list names;
    struct size_list roots;
    struct slice_list root_urls;
    struct route_params params;
    // Flattened CSR `(segment_index, param_slot)` bindings derived once from each canonical
    // pattern.
    struct u32_list binding_offsets;
    struct u32_u32_pair_list bindings;
};

struct launch_index_option {
    bool some;
    struct launch_index value;
};

// A validated table that can launch independent sessions without rechecking.
struct checked_table {
    struct route_table table;
    struct launch_index_option index;
};

// Most routes have few parameters and ancestors. Only longer lists allocate.
struct table_seen_slice {
    struct slice_x16 inline_;
    size_t len;
    struct slice_list rest;
};

// Most routes have few parameters and ancestors. Only longer lists allocate.
struct table_seen_size {
    struct size_x16 inline_;
    size_t len;
    struct size_list rest;
};

struct table_pattern_node {
    struct slice_u32_pair_list literals;
    struct u32_option parameter;
    // Rows with unconstrained `:param` segments (or literal segments) at this node.
    struct u32_option row;
    // Rows with closed `allowed_values` domains reaching this node: `(row, sorted_allowed)`.
    struct u32_slice_list_pair_list *constrained;
};

struct captured {
    uint64_t mask;
    struct size_list_option extra;
};

struct stack_presentation_list {
    enum stack_presentation *at;
    uint32_t count, room;
};

struct split_spec_list_option {
    bool some;
    struct split_spec_list value;
};

struct viewport_geometry_option {
    bool some;
    struct viewport_geometry value;
};

struct projected_visit_list {
    struct projected_visit *at;
    uint32_t count, room;
};

struct route_refusal_option {
    bool some;
    struct route_refusal value;
};

struct router_route_refusal_option_pair {
    struct router first;
    struct route_refusal_option second;
};

struct route_destination_list {
    struct route_destination *at;
    uint32_t count, room;
};

struct tab_option {
    bool some;
    struct tab value;
};

struct size_tab_option_pair {
    size_t first;
    struct tab_option second;
};

struct router_route_refusal_result {
    bool ok;
    union {
        struct router value;
        struct route_refusal error;
    };
};

struct size_route_params_pair {
    size_t first;
    struct route_params second;
};

struct size_route_params_pair_option {
    bool some;
    struct size_route_params_pair value;
};

struct split_spec_option {
    bool some;
    struct split_spec value;
};

struct match_option {
    bool some;
    struct match value;
};

struct route_table_option {
    bool some;
    struct route_table value;
};

struct route_entry_option {
    bool some;
    struct route_entry value;
};

struct router_option {
    bool some;
    struct router value;
};

struct route_entry_ref_list {
    const struct route_entry **at;
    uint32_t count, room;
};

struct column_rect_option {
    bool some;
    struct column_rect value;
};

struct route_entry_option_slice_list_size_option_triple {
    struct route_entry_option first;
    struct slice_list second;
    struct size_option third;
};

struct route_entry_option_slice_list_size_option_triple_option {
    bool some;
    struct route_entry_option_slice_list_size_option_triple value;
};

struct active_split_layout_projected_visit_list_pair {
    struct active_split_layout first;
    struct projected_visit_list second;
};

struct active_split_layout_projected_visit_list_pair_option {
    bool some;
    struct active_split_layout_projected_visit_list_pair value;
};

struct u64_pane_request_map_entry {
    uint64_t key;
    struct pane_request value;
};

#include "support.h"

// ---- route/src/lib.rs --------------------------------------------------------------------------

// No names.
struct route_params route_params_new(void);
// Empty parameter map with pre-reserved storage for `capacity` names.
struct route_params route_params_with_capacity(size_t capacity);
bool route_params_find(const struct route_params *self, struct slice name, size_t *out, size_t *error);
struct size_option route_params_index_of(const struct route_params *self, struct slice name);
void route_params_set_at(struct route_params *self, size_t index, struct slice value);
void route_params_set_existing(struct route_params *self, struct slice name, struct slice value);
// The value of `name`.
struct slice_option route_params_get(const struct route_params *self, struct slice name);
// Set `name` to `value`; the value it replaced, if any.
struct slice_option route_params_insert(struct route_params *self, struct slice name, struct slice value);
// How many names.
size_t route_params_len(const struct route_params *self);
// Names and values in name order.
struct slice_slice_pair_list route_params_iter(const struct route_params *self);
struct route_params route_params_from_iter(struct slice_slice_pair_list iter);
// The visit's location as written back to a host: its `url`, then `#` and its fragment when it
// has one.
struct slice route_entry_location(const struct route_entry *self);
void route_refusal_put(struct builder *b, const struct route_refusal *self);
static inline struct slice route_refusal_text(const struct route_refusal *self) {
    struct builder b = {};
    route_refusal_put(&b, self);
    return built(&b);
}
// ---- route/src/location.rs ---------------------------------------------------------------------

struct slice location_canonical_cow(struct slice location);
// URLSearchParams.get: first occurrence, form decoding (`+` is a space), replacement characters
// for invalid UTF-8, and `""` when absent.
struct slice location_search_param(const struct route_entry *entry, struct slice name);
// ---- route/src/project.rs ----------------------------------------------------------------------

// Reserved high bit marking an active native `empty=` split placeholder `Entry` (`LLP 1212.003`
// D1). Guaranteed strictly above `Router`'s `2^53 - 1` `VisitId` space so real visits and
// placeholder sentinels never collide.
enum : uint64_t { PLACEHOLDER_VISIT_BIT = 9223372036854775808ull };
// Whether this build can hide a pane: a tool, and an app whose plan names one.
#define PANES (EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT)
struct viewport_geometry viewport_geometry_default(void);
// Construct viewport geometry from logical width and foldable posture (`hinge: None`).
struct viewport_geometry viewport_geometry_new(uint32_t width_px, bool dual_screen);
// Hide the pane of each split row that has its bit here.
void viewport_geometry_hide_panes(struct viewport_geometry *self, uint32_t rows);
// One bit for each split row whose pane the person has hidden.
uint32_t viewport_geometry_hidden_panes(struct viewport_geometry self);
// Whether an open split shows its detail alone. Only the first column can hide.
bool viewport_geometry_hides(struct viewport_geometry self, struct split_spec_list splits, size_t route);
// The window traits that decide whether a split opens, before positioning columns.
struct viewport_geometry viewport_geometry_for_split(uint32_t width_px, uint8_t columns, uint32_t preferences);
// Construct viewport geometry from canonical vertical segment/crease bounds (`LLP 1245.000` S1).
// Supports both finite-width hinges (`hinge_w > 0`) and zero-width separating creases
// (`separating == true && hinge_w == 0 && 0 < hinge_x < width_px`).
struct viewport_geometry viewport_geometry_with_separating_hinge(uint32_t width_px, bool dual_screen, bool separating, uint32_t hinge_x, uint32_t hinge_w);
// Derive `WidthClass` deterministically (`Compact` iff `width_px < 600`).
enum width_class viewport_geometry_width_class(struct viewport_geometry self);
// Compute outlet-local `(x_px, width_px, visible)` rectangles for `1..=3` active split columns
// (`LLP 1212.003` D1).
//
// - `col_specs` contains one entry per active column (`Some(preferred_width)` for a split list
//   column, `None` for the trailing detail/placeholder column).
// - On a 2-segment foldable with a valid vertical `hinge` intersecting `[outlet_x, outlet_x + outlet_width)`:
//   - 2 columns occupy the two physical segments (`col 0` leading, `col 1` trailing; RTL swaps
//     column-to-segment assignment without mirroring `hinge.x_px`).
//   - 3 columns hide column 0 (`visible: false`, matching Web `routeSplitFoldHide`) and assign
//     columns 1 and 2 to the two segments (swapped in RTL).
// - On non-foldables (or degenerate hinge), each split list column takes its preferred width
//   (clamped so trailing columns keep positive width), and the trailing column takes the remainder
//   (mirrored in RTL).
struct column_rect_list project_compute_column_rects(uint32_t outlet_x, uint32_t outlet_width, struct u32_option_list col_specs, struct viewport_geometry geom, bool rtl);
// Whether the person hid the first column. A foldable's hidden column has no width.
bool active_split_layout_pane_hidden(const struct active_split_layout *self);
// Derive active split column rectangles and placeholder placement from projected visits (`LLP
// 1212.003` D1). Shared by pre-flush layout constraints, native `empty=` `Entry` projection, and
// host multi-pane frame publication so all three agree identically.
struct active_split_layout project_active_split_layout(const struct router *router, struct projected_visit_list projected, struct split_panes splits, struct viewport_geometry geom, uint32_t outlet_x, uint32_t outlet_width, bool rtl, bool has_placeholder);
// Preserve the detail's reading width where the declared minimum permits it.
uint32_t split_spec_fitted(struct split_spec self, uint32_t proposal, uint32_t room);
// Whether this split opens side-by-side at `geom`.
bool split_spec_is_open(struct split_spec self, struct viewport_geometry geom);
// The width that this visit asks for.
struct u32_option split_panes_asked(struct split_panes self, uint64_t visit);
// The split that `visit` to `route` opens at `geom`, with the width it asks for.
struct split_spec_option split_panes_open(struct split_panes self, size_t route, uint64_t visit, struct viewport_geometry geom);
// As `project_stacks_for_viewport`, where a mounted page's own request replaces the presentation
// that its route declares. Requests are read before visits are grouped, so a full-screen page
// keeps its presenter when the width changes.
struct projected_visit_list project_stacks_with_presentation_requests(const struct route_table *table, const struct router *router, struct stack_presentation_list presentations, struct split_panes splits, struct viewport_geometry geom, struct stack_presentation_option (*requested)(void *context, uint64_t), void *context);
// ---- route/src/router.rs -----------------------------------------------------------------------

// Validate the table before sharing it with sessions.
bool checked_table_new(struct route_table table, bool indexed, struct checked_table *out, struct check_error *error);
// Launch at the requested location, optionally retaining only its screen.
struct router_route_refusal_option_pair checked_table_launch(const struct checked_table *self, struct slice location, bool rooted);
// Resolve a location that is already canonical, including the fallback when declared.
struct match_option checked_table_matches_canonical(const struct checked_table *self, struct slice canonical_url);
// Resolve an ordinary pattern's route index without cloning route names or parameters.
struct size_option checked_table_matches_pattern_index(const struct checked_table *self, struct slice location);
// A declaration's row index by name.
struct size_option checked_table_index_named(const struct checked_table *self, struct slice name);
const struct route_table *checked_table_deref(const struct checked_table *self);
// Keep the chosen visit and its ancestors. Check the whole departing suffix before removing any
// visit, including others with the same URL.
bool router_traverse_back(struct router *self, uint64_t source, uint64_t destination, bool (*can_leave)(void *context, uint64_t), void *context);
// A rooted launch: the location's screen alone, as `root` makes it.
struct router_route_refusal_option_pair router_launch_rooted(const struct route_table *table, struct slice location);
// Locate a retained tab or prepare a missing tab in declaration order. The caller publishes it
// only after all visit IDs have been assigned.
bool router_seat(const struct route_table *table, struct tab_list tabs, struct slice name, uint64_t *next, struct size_tab_option_pair *out, struct route_refusal *error);
// The selected stack, root first. An empty/uninitialized value reads empty.
struct route_entry_list router_stack(const struct router *r);
// The selected visit, absent before launch.
const struct route_entry *router_top(const struct router *r);
// The number of visits on the selected stack.
size_t router_depth(const struct router *r);
// A parameter's non-empty values over the selected stack, duplicates kept.
struct slice_list router_params(const struct router *r, struct slice name);
struct route_refusal router_refusal(struct slice message);
struct route_refusal router_no_match(struct slice location);
bool router_selected(const struct router *r, size_t *out, struct route_refusal *error);
bool router_mint(uint64_t *next, struct route_destination d, struct route_entry *out, struct route_refusal *error);
// Select the declared tab (or `_context` tab) and replace its chain. Same URL at the same
// position keeps its id (and, above the leaf, its fragment); every other visit is fresh. The leaf
// takes the location's fragment. Other tabs are retained.
struct router_route_refusal_option_pair router_open(const struct route_table *table, struct router r, struct slice location);
struct router_route_refusal_option_pair router_open_chain(const struct route_table *table, struct router r, struct slice location, struct route_destination_list chain, bool check, const struct launch_index *launch);
// Append one fresh visit to the selected stack, regardless of its declared tab, unless the
// location is already on top: then only its fragment changes.
struct router_route_refusal_option_pair router_push(const struct route_table *table, struct router r, struct slice location);
// Rewrite the top visit at the same stack depth, minting a fresh visit id when the destination
// entity changes (route name, any path parameter, or any declared identity query parameter) and
// keeping `old.id` on ordinary query-only or fragment-only updates (LLP 1209 D1).
struct router_route_refusal_option_pair router_replace_entity(const struct route_table *table, struct router r, struct slice location, struct slice_list identity_queries);
// Atomically discard every retained tab stack and open `location` with fresh visit ids continuing
// strictly above `r.next` (LLP 1172.007 step 3, LLP 1209 D1). If `location` is refused, `r` is
// returned unchanged.
struct router_route_refusal_option_pair router_reset(const struct route_table *table, struct router r, struct slice location);
// Pop the selected stack. A root (or uninitialized value) is unchanged.
struct router_route_refusal_option_pair router_back(const struct route_table *_table, struct router r);
// Atomically dismiss a modal group starting at `modal_root_visit` on the selected stack, popping
// `modal_root_visit` and every pushed descendant above it in one step (LLP 1212 D3). If
// `modal_root_visit` is the tab root (`position == 0`) or absent from the selected stack, returns
// `r` unchanged with a refusal.
struct router_route_refusal_option_pair router_dismiss_group(const struct route_table *_table, struct router r, uint64_t modal_root_visit);
// Show a retained tab; reselecting the current tab pops it to its root position. A declared tab a
// rooted launch left out is seeded at its root. An unknown tab leaves the entire value unchanged
// and reports one refusal.
struct router_route_refusal_option_pair router_select(const struct route_table *table, struct router r, struct slice name);
// Stay at the top, pop to the nearest selected occurrence, select another tab's top, or push — in
// that order, comparing canonical locations. The top takes the location's fragment; a visit
// popped to or selected takes it only when the location has one.
struct router_route_refusal_option_pair router_go(const struct route_table *table, struct router r, struct slice location);
bool router_destination(const struct route_table *table, const struct router *r, struct slice location, struct route_destination *out, struct route_refusal *error);
// Validate a deserialized/restored `Router` against all `routerOf` well-formedness invariants
// (`LLP 1212.000` D4): non-empty unique tabs, valid selected tab, globally unique `VisitId`s
// strictly below `router.next < 2^53 - 1`, and canonical matched URLs matching each entry's route
// name and parameters.
bool router_validate_restored(const struct route_table *table, const struct router *router, struct route_refusal *error);
struct router_route_refusal_option_pair router_commit(struct router input, struct router_route_refusal_result result);
// ---- route/src/table.rs ------------------------------------------------------------------------

// Path captures in argument order, before checking for duplicate names.
struct slice_list route_route_captures(const struct route_route *self);
// Parameter names in first-declaration order, each exactly once. This is the field order for the
// plan's positional Params record.
struct slice_list route_table_param_names(const struct route_table *self);
// D2's static checks. Parameter identifiers use the ASCII subset `[A-Za-z_$][A-Za-z0-9_$]*`;
// literals may contain Unicode and spaces. Malformed parent links use route-parent-param; an
// empty table uses route-pattern; an unmatched boot location uses route-root.
bool route_table_check(const struct route_table *self, struct check_error *error);
// Match only declared patterns: a fallback never makes a literal valid.
struct match_option route_table_matches_pattern(const struct route_table *self, struct slice location);
// Canonicalize, match segment for segment, and bind decoded strings. A trailing slash (except
// `/`) matches no pattern. Notfound is a fallback after all ordinary patterns, wherever its row
// was declared.
struct match_option route_table_matches(const struct route_table *self, struct slice location);
struct size_route_params_pair_option route_table_match_index(const struct route_table *self, struct slice url);
bool route_table_matches_any_canonical(const struct route_table *self, struct slice url);
struct size_route_params_pair_option route_table_match_index_with(const struct route_table *self, struct slice url, void (*visit)(void *context), void *context);
struct size_route_params_pair_option route_table_match_pattern_index(const struct route_table *self, struct slice url, void (*visit)(void *context), void *context);
struct size_option route_table_match_pattern_index_only(const struct route_table *self, struct slice url, void (*visit)(void *context), void *context);
struct pattern_index route_table_build_index(const struct route_table *self, void (*visit)(void *context), void *visit_context, void (*record)(void *context, size_t, struct slice_list), void *record_context);
// Format a named route with encodeURIComponent on each supplied segment. Unknown names, notfound,
// wrong arity, and empty/dot-only parameters report `route-unknown`; every parameter must survive
// canonicalization.
bool route_table_path(const struct route_table *self, struct slice name, struct slice_list params, struct slice *out, struct path_error *error);
bool route_table_route_path(const struct route_route *route, struct slice_list params, struct slice *out, struct path_error *error);
// The declared root-to-leaf chain without ids, or empty on no match. Only the leaf carries the
// incoming query. Notfound belongs to the first tab and carries the unmatched location verbatim
// in canonical form.
struct route_destination_list route_table_chain(const struct route_table *self, struct slice location);
struct route_destination_list route_table_chain_with(const struct route_table *self, struct slice location, const struct launch_index *launch, void (*visit)(void *context), void *context);
struct route_params route_table_empty_params(const struct route_table *self);
// Tab names in declaration order, including the implicit first-route tab.
struct slice_list route_table_tab_names(const struct route_table *self);
struct size_list route_table_roots(const struct route_table *self);
struct route_params table_bind(struct route_params params, struct slice_list pattern, struct slice_list parts);
struct launch_index launch_index_new(const struct route_table *table, void (*visit)(void *context), void *context);
struct size_route_params_pair_option launch_index_match_index(const struct launch_index *self, struct slice url, bool fallback, void (*visit)(void *context), void *context);
struct size_option launch_index_match_pattern_index_only(const struct launch_index *self, struct slice url, void (*visit)(void *context), void *context);
struct size_option launch_index_named(const struct launch_index *self, struct slice name);
bool table_with_segments_bool(struct slice path, bool (*f)(void *context, struct slice_list), void *context);
struct size_option table_with_segments_size_option(struct slice path, struct size_option (*f)(void *context, struct slice_list), void *context);
struct size_route_params_pair_option table_with_segments_size_route_params_pair_option(struct slice path, struct size_route_params_pair_option (*f)(void *context, struct slice_list), void *context);
struct route_params table_with_segments_route_params(struct slice path, struct route_params (*f)(void *context, struct slice_list), void *context);
void table_with_segments_unit(struct slice path, void (*f)(void *context, struct slice_list), void *context);
struct slice_list table_pattern_params(struct slice pattern);
bool table_pattern_has_param(struct slice pattern, struct slice wanted);
struct slice_list table_names_in(struct slice pattern);
bool table_seen_slice_insert(struct table_seen_slice *self, struct slice item);
bool table_seen_size_insert(struct table_seen_size *self, size_t item);
bool table_valid_pattern(struct slice pattern);
struct patterns patterns_default(void);
void table_insert_route_pattern(struct patterns *patterns, struct slice_list parts, struct slice_list_option allowed, size_t row, void (*visit)(void *context), void *context);
// Whether earlier routes in `patterns` cover every concrete path matched by `(parts, allowed)`.
//
// For a candidate with unconstrained `:param` segments, an earlier route covers it only if
// `patterns` has an unconstrained matching pattern (finite `allowed_values` cannot cover an
// infinite parameter domain). For a candidate with finite `allowed_values`, check whether an
// unconstrained earlier pattern covers it or every valid combination of allowed values is covered
// by earlier routes (bounded Cartesian product).
bool table_is_shadowed(const struct patterns *patterns, struct slice_list parts, struct slice_list_option allowed);
struct size_option pattern_index_lookup_path(const struct pattern_index *self, struct slice path, void (*visit)(void *context), void *context);
// The row used when no declared pattern matches.
struct size_option pattern_index_fallback(const struct pattern_index *self);
void captured_push(struct captured *self, size_t depth);
void patterns_compact(struct patterns *self);
void patterns_insert(struct patterns *self, struct slice_list parts, size_t row, void (*visit)(void *context), void *context);
struct size_option patterns_first(const struct patterns *self, struct slice_list parts, void (*visit)(void *context), void *context);
// Encode a route parameter that survives standard URL canonicalization. Empty and dot-only
// segments have no representable parameter location: even percent-encoded dots are removed by
// WHATWG URL parsing.
bool table_encode_route_segment(struct slice value, struct slice *out, struct path_error *error);
#endif
