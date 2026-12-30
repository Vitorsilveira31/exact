// The format's positional Router, Tab, Entry and Params values at the boundary to the pure route
// operations.
#ifndef COMPILER_CORE_ROUTE_H
#define COMPILER_CORE_ROUTE_H
#include "../lower/lower.h"

struct stored_redirect {
    struct slice from_pattern;
    struct slice to_route;
    struct slice_slice_pair_list param_map;
    uint16_t status;
};

struct stored_typed_param {
    size_t route_index;
    struct slice name;
    enum route_param_kind kind;
    struct slice_list enum_values;
    bool required;
    bool identity;
    struct slice_option default_value;
};

struct stored_typed_param_list {
    struct stored_typed_param *at;
    uint32_t count, room;
};

struct stored_redirect_list {
    struct stored_redirect *at;
    uint32_t count, room;
};

// What a plan's routes declare, checked once. Nothing writes it once built, so the threads of one
// publication read one.
struct route_tables {
    struct checked_table table;
    struct slice_list names;
    struct size_list param_order;
    struct slice_list queries;
    struct stored_typed_param_list typed_params;
    struct stack_presentation_list presentations;
    struct split_spec_list splits;
    struct window_policy_list window_policies;
    struct slice_list detents;
    struct slice_list identity_queries;
    struct stored_redirect_list redirects;
    struct bool_list plain_routes;
};

// A router value's reading and, once a caller has asked, its top visit's spelling.
struct core_route_read {
    struct plan_value value;
    struct router *router;
    struct slice_option_option spelling;
};

struct core_route_read_option {
    bool some;
    struct core_route_read value;
};

struct core_route_routes {
    struct route_tables *tables;
    struct split_spec_list_option chosen;
    struct slice_option refused;
    bool rooted;
    bool location_valid;
    // The router value last read, one allocation, and what it read as. A turn reads its
    // router once for the step, once for each admission, once for each `top` or `stack` a
    // binding calls and once for the projection, and matches every visit each time.
    struct core_route_read_option last;
};

// The selected tab's stack, and how many visits the tabs before it hold.
struct core_route_selected {
    size_t before;
    struct plan_value_list stack;
};

struct core_route_routes_plan_value_pair {
    struct core_route_routes first;
    struct plan_value second;
};

struct core_route_routes_mut_plan_value_pair {
    struct core_route_routes *first;
    struct plan_value second;
};

struct core_route_selected_option {
    bool some;
    struct core_route_selected value;
};

struct core_route_routes_ref_plan_value_ref_pair {
    struct core_route_routes *first;
    const struct plan_value *second;
};

struct core_route_routes_ref_plan_value_ref_pair_option {
    bool some;
    struct core_route_routes_ref_plan_value_ref_pair value;
};

#include "support.h"

// ---- engine/core-route/src/lib.rs --------------------------------------------------------------

// Canonicalize a route URL against the plan's declared router table. `None` validates the plan's
// table at construction; `Some` opens a URL.
bool core_route_canonical_url(const struct plan *plan, struct slice_option raw, struct slice *out, struct model_refusal *error);
struct model_kind core_route_param_kind(enum route_param_kind kind, struct slice_list variants);
struct declared_param_list core_route_typed_params(const struct plan *plan, struct slice_list_list enums);
// Validate the open route patterns in a plan whose enumerated pages have already been checked
// against their concrete output paths (LLP 1235 D1). Returns whether any two share a URL.
bool core_route_check_open_patterns(const struct plan *plan, bool *out, struct model_refusal *error);
bool core_route_with_buf_slice_32_slice_model_refusal_result(struct slice_list iter, struct slice fill, bool (*f)(void *context, struct slice_list, struct slice *out, struct model_refusal *error), void *context, struct slice *out, struct model_refusal *error);
bool core_route_with_buf_slice_32_slice_option_model_refusal_result(struct slice_list iter, struct slice fill, bool (*f)(void *context, struct slice_list, struct slice_option *out, struct model_refusal *error), void *context, struct slice_option *out, struct model_refusal *error);
bool core_route_with_buf_window_policy_16_slice_model_refusal_result(struct window_policy_list iter, enum window_policy fill, bool (*f)(void *context, struct window_policy_list, struct slice *out, struct model_refusal *error), void *context, struct slice *out, struct model_refusal *error);
bool core_route_with_buf_window_policy_16_slice_option_model_refusal_result(struct window_policy_list iter, enum window_policy fill, bool (*f)(void *context, struct window_policy_list, struct slice_option *out, struct model_refusal *error), void *context, struct slice_option *out, struct model_refusal *error);
// One record allocation: what it holds cannot have changed.
bool core_route_same(const struct plan_value *a, const struct plan_value *b);
struct route_table core_route_route_table(const struct plan *p);
const struct route_tables *core_route_routes_deref(struct core_route_routes *self);
bool core_route_routes_new(const struct plan *p, struct core_route_routes *out, struct slice *error);
// Routes with their own reading caches over tables other routes checked.
struct core_route_routes core_route_routes_sharing(struct route_tables *tables);
// Declared route stack presentations in `table.routes` order (`LLP 1209` D2/D3).
struct stack_presentation_list core_route_routes_presentations(struct core_route_routes *self);
// Declared routes keep their preferred width across visits in this session.
struct split_spec_list core_route_routes_splits(struct core_route_routes *self);
void core_route_routes_choose_width(struct core_route_routes *self, size_t index, uint32_t width);
struct stored_typed_param_list core_route_routes_typed_for(struct core_route_routes *self, size_t r);
struct size_option core_route_routes_fast_plain(struct core_route_routes *self, struct slice raw);
bool core_route_routes_with_redirects_slice_model_refusal_result(struct core_route_routes *self, bool (*f)(void *context, struct redirect_redirect_list, struct slice *out, struct model_refusal *error), void *context, struct slice *out, struct model_refusal *error);
bool core_route_routes_with_redirects_slice_option_model_refusal_result(struct core_route_routes *self, bool (*f)(void *context, struct redirect_redirect_list, struct slice_option *out, struct model_refusal *error), void *context, struct slice_option *out, struct model_refusal *error);
bool core_route_routes_with_redirects_slice_u16_option_pair_model_refusal_result(struct core_route_routes *self, bool (*f)(void *context, struct redirect_redirect_list, struct slice_u16_option_pair *out, struct model_refusal *error), void *context, struct slice_u16_option_pair *out, struct model_refusal *error);
bool core_route_routes_with_declared(struct core_route_routes *self, struct size_list_option subset, bool with_queries, bool (*f)(void *context, struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple, struct slice *out, struct model_refusal *error), void *context, struct slice *out, struct model_refusal *error);
bool core_route_routes_with_declared_slice_option_model_refusal_result(struct core_route_routes *self, struct size_list_option subset, bool with_queries, bool (*f)(void *context, struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple, struct slice_option *out, struct model_refusal *error), void *context, struct slice_option *out, struct model_refusal *error);
bool core_route_routes_with_declared_window_policy_slice_option_pair_model_refusal_result(struct core_route_routes *self, struct size_list_option subset, bool with_queries, bool (*f)(void *context, struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple, struct window_policy_slice_option_pair *out, struct model_refusal *error), void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error);
struct slice_size_x16_size_triple_option core_route_routes_fast_chain(struct core_route_routes *self, struct slice raw);
bool core_route_routes_eval_url(struct core_route_routes *self, struct slice raw, bool (*eval)(void *context, struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple, struct slice, struct slice *out, struct model_refusal *error), void *context, struct slice *out, struct slice *error);
bool core_route_routes_eval_url_slice_option(struct core_route_routes *self, struct slice raw, bool (*eval)(void *context, struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple, struct slice, struct slice_option *out, struct model_refusal *error), void *context, struct slice_option *out, struct slice *error);
// Resolve static redirects and validate/canonicalize `raw` (`LLP 1212.000` D3 pre-commit check).
bool core_route_routes_canonical_url(struct core_route_routes *self, struct slice raw, struct slice *out, struct slice *error);
bool core_route_routes_window_target(struct core_route_routes *self, struct slice raw, struct window_policy_slice_option_pair *out, struct slice *error);
// Compute canonical `targetContentIdentifier` for `raw` using the route's declared `window=`
// policy or an explicit `reuse_override` (`LLP 1212.000` D3).
bool core_route_routes_entity_key(struct core_route_routes *self, struct slice raw, struct bool_option reuse_override, struct slice_option webpage_origin, struct slice_option *out, struct slice *error);
// Query parameter names declared as entity-identity keys for `replace_entity` (`LLP 1209` D1/D2).
struct slice_list core_route_routes_identity_queries(struct core_route_routes *self);
// Resolve single-hop static redirects through `exact_location::RedirectTable` (decoding, `.`/`..`
// refusal, escaping, and typed canonicalization; LLP 1212 D1).
struct slice core_route_routes_resolve_redirect(struct core_route_routes *self, struct slice raw);
bool core_route_routes_check_shape(struct core_route_routes *self, const struct plan *p, struct slice *error);
// A refused location boots `/` and is journaled, as the runner does.
bool core_route_routes_from_launch(const struct plan *p, struct slice location, struct core_route_routes_plan_value_pair *out, struct slice *error);
// Boot a secondary window rooted solely at `location`, without ancestor or sibling tab history
// (`LLP 1212.000` D3, `LLP 1212.003` D1).
bool core_route_routes_from_launch_rooted(const struct plan *p, struct slice location, struct core_route_routes_plan_value_pair *out, struct slice *error);
// Read visits under the same stack rules as the window that owns them.
bool core_route_routes_for_window(const struct plan *p, bool rooted, struct core_route_routes *out, struct slice *error);
bool core_route_routes_boot(const struct plan *p, struct slice location, bool rooted, struct core_route_routes_plan_value_pair *out, struct slice *error);
struct slice_option core_route_routes_launch_refusal(struct core_route_routes *self);
struct plan_value core_route_routes_value(struct core_route_routes *self, const struct router *r);
struct plan_value core_route_routes_entry_value(struct core_route_routes *self, const struct route_entry *e);
struct route_entry_option core_route_routes_entry(struct core_route_routes *self, const struct plan_value *value);
struct router *core_route_routes_router_rc(struct core_route_routes *self, const struct plan_value *value);
struct router_option core_route_routes_router(struct core_route_routes *self, const struct plan_value *value);
// A router value's selected tab, read where the value holds it: none where the tab is not a
// declared one. `read` is told each declaration read.
struct core_route_selected_option core_route_routes_selected(struct core_route_routes *self, const struct plan_value *value, void (*read)(void *context), void *context);
// Only a retained secondary root can return to the first tab without a pop.
struct u64_slice_pair_option core_route_routes_tab_return(struct core_route_routes *self, const struct plan_value *value);
struct plan_value_list_option core_route_routes_current_stack(const struct plan_value *value);
// The entry that can issue a result-bearing navigation.
const struct plan_value *core_route_routes_top_entry(struct core_route_routes *self, const struct plan_value *value);
// Adjacent visits still on the same stack, including retained tabs.
struct u64_u64_pair_set core_route_routes_visit_pairs(struct core_route_routes *self, const struct plan_value *value);
// Read the selected visit without cloning the router on every drag update.
struct u64_option core_route_routes_top_visit(struct core_route_routes *self, const struct plan_value *value);
// The visits a person has not left, the one in front first: the top of the selected stack, and
// beneath each modal, with whatever it pushed, the visit that it opened over. What a mounted page
// `requested` for its visit replaces the presentation that its route declares.
struct u64_list core_route_routes_shown_visits(struct core_route_routes *self, const struct plan_value *value, struct stack_presentation_option (*requested)(void *context, uint64_t), void *context);
// Borrowed visit id at the top of the selected stack when its depth exceeds 1, matching
// `exact_route::back()` without cloning the router value.
struct u64_option core_route_routes_back_top_visit(struct core_route_routes *self, const struct plan_value *value);
// Borrowed visit ids removed by `CoreEngine::back` on the selected stack, matching
// `exact_route::back` (top entry when depth > 1) or `exact_route::dismiss_group` when
// `dismiss_root` names a live inspector's detail root above the tab root.
struct u64_list core_route_routes_back_popped_visits(struct core_route_routes *self, const struct plan_value *value, struct u64_option dismiss_root);
// The spelling `spell` gives a router value's reading, `None` for a value that reads as no
// router. `spell` is a function of the router alone, so the value last read keeps what it gave.
struct slice_option_option core_route_routes_spelled(struct core_route_routes *self, const struct plan_value *value, struct slice_option (*spell)(void *context, const struct router *), void *context);
struct router_option core_route_routes_read(struct core_route_routes *self, const struct plan_value *value);
bool core_route_is_fast_path(struct slice path);
struct slice_plan_value_list_plan_value_ref_triple_option core_route_router_fields(const struct plan_value *value);
struct slice_plan_value_list_pair_option core_route_tab_fields(const struct plan_value *value);
// The stable visit key of a routed entry.
struct u64_option core_route_visit_id(const struct plan_value *value);
struct plan_value_list_option core_route_fields(const struct plan_value *value);
struct u64_option core_route_integer(const struct plan_value *value);
#endif
