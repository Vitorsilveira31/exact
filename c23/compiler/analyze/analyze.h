// Analysis: what the types do not say.
#ifndef COMPILER_ANALYZE_H
#define COMPILER_ANALYZE_H
#include "../types/types.h"

struct arity_origin {
    struct syntax_span invocation;
    struct syntax_span declaration;
};

struct need {
    size_t min;
    size_t max;
    struct arity_origin low;
    struct arity_origin high;
    // The event's optional record, the slot past `min` (`handler_accepts`).
    struct slice_option record;
    bool list_action;
    // The event can hand a `TextRange` in place of its record.
    bool range;
};

struct need_option {
    bool some;
    struct need value;
};

struct arity_interface {
    struct slice name;
    struct syntax_span_option declaration;
    struct need_option need;
};

enum arity_target_kind : uint8_t {
    ARITY_TARGET_INTERFACE,
    ARITY_TARGET_ACTION,
};
struct arity_target {
    enum arity_target_kind kind;
    union {
        size_t interface;
        struct {
            struct slice name;
            struct types_ty_list params;
        } action;
    };
};

struct arity_binding {
    struct arity_target target;
    size_t bound;
    struct syntax_span span;
};

struct arity_edge {
    size_t to;
    size_t bound;
    struct syntax_span span;
};

struct arity_interface_list {
    struct arity_interface *at;
    uint32_t count, room;
};

struct arity_edge_list_list {
    struct arity_edge_list *at;
    uint32_t count, room;
};

struct size_arity_binding_pair_list {
    struct size_arity_binding_pair *at;
    uint32_t count, room;
};

struct arity_graph {
    const struct ast_file *file;
    const struct types *types;
    struct slice_size_map component_ids;
    struct size_option_list_list params;
    struct slice_size_map_list contexts;
    struct arity_interface_list interfaces;
    struct arity_edge_list_list edges;
    struct size_arity_binding_pair_list concrete;
    struct size_list queue;
};

enum through_kind : uint8_t {
    THROUGH_DIRECT,
    THROUGH_DERIVE,
    THROUGH_FN,
};
struct through {
    enum through_kind kind;
    union {
        struct slice derive;
        struct slice fn;
    };
};

// Another authored location needed to understand a rejection.
struct analyze_related {
    // Original source identity and token range.
    struct syntax_span span;
    // Why this location is relevant.
    struct slice note;
};

struct analyze_related_list {
    struct analyze_related *at;
    uint32_t count, room;
};

// A typed rejection.
struct analyze_error {
    // Stable id.
    struct slice id;
    // What went wrong.
    struct slice message;
    // Where.
    struct syntax_span span;
    // Other declarations or bindings involved in this rejection.
    struct analyze_related_list related;
};

// What analysis established beyond the types. Every rule analysis checks is a rejection or
// nothing, so this carries no data yet.
struct analysis {
    char unused;
};

// What the view check reads besides the scope: the file's components, the component whose actions
// the scope's `Ref::Action`s index, and the shapes.
struct view {
    const struct ast_file *file;
    const struct ast_component *actions;
    const struct types_shapes *shapes;
};

struct tested_slice_set_pair_list {
    struct tested_slice_set_pair *at;
    uint32_t count, room;
};

struct rereads_write {
    struct syntax_span span;
    struct tested_slice_set_pair_list guard;
    struct slice_syntax_span_pair_list calls;
    struct slice_set_option fields;
    struct stmt_list block;
};

struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list {
    struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple *at;
    uint32_t count, room;
};

struct rereads_walk {
    struct slice_ast_binding_ref_map derives;
    struct slice_slice_set_map dependencies;
    struct slice_set slots;
    struct slice action;
    struct slice_syntax_span_pair_list calls;
    // The blocks around the statement. A `let` in one of them is in scope.
    struct stmt_list_list blocks;
    struct slice_syntax_span_pair_list binders;
    struct syntax_span statement;
    struct slice_option updating;
    // Substituted child derives retain their declaration spans.
    struct syntax_span_slice_map origins;
    struct syntax_span_syntax_span_pair_syntax_span_map uses;
    struct analyze_error_list *out;
    struct syntax_span_syntax_span_pair_syntax_span_list_set_map *paths;
    struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list derived;
};

struct tested {
    struct slice path;
    struct syntax_span_option binder;
};

struct analyze_error_list {
    struct analyze_error *at;
    uint32_t count, room;
};

struct sends_walk {
    const struct ast_component *c;
    struct slice action;
    // The call being walked, innermost.
    struct slice_syntax_span_pair_option frame;
    // The `if` and `match` arms around the statement being walked.
    size_t arms;
    struct slice_syntax_span_pair_list binders;
    // The slots the action assigns anywhere, its calls included.
    struct slice_set assigns;
    struct analyze_error_list errors;
};

struct both {
    const struct ast_component *c;
    struct slice action;
    struct slice_syntax_span_pair_option frame;
    struct slice_syntax_span_pair_list binders;
    // One warning per mutation an action.
    struct slice_set said;
    struct analyze_error_list out;
};

// A button's `aria-keyshortcuts`: the button's attributes, the attribute, and each literal value
// it can take with the span that wrote it.
struct button_shortcut {
    struct ast_attr_list attrs;
    const struct ast_attr *shortcut;
    struct slice_syntax_span_pair_list values;
};

enum analyze_values_value_kind : uint8_t {
    ANALYZE_VALUES_VALUE_BOTTOM,
    ANALYZE_VALUES_VALUE_LITERALS,
    ANALYZE_VALUES_VALUE_WHOLE,
    ANALYZE_VALUES_VALUE_FINITE,
    ANALYZE_VALUES_VALUE_TEXT,
    ANALYZE_VALUES_VALUE_LIST,
    ANALYZE_VALUES_VALUE_UNKNOWN,
};
struct analyze_values_value {
    enum analyze_values_value_kind kind;
    union {
        struct property_value_list literals;
        struct analyze_values_value *list;
    };
};

struct values_write {
    struct slice target;
    struct analyze_values_value value;
    struct slice site;
    bool unchanged;
};

struct through_option {
    bool some;
    struct through value;
};

struct slice_rereads_write_list_map {
    struct slice_rereads_write_list_map_entry *at;
    uint32_t count, room;
};

struct rereads_write_list {
    struct rereads_write *at;
    uint32_t count, room;
};

struct tested_slice_set_pair {
    struct tested first;
    struct slice_set second;
};

struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair {
    struct analyze_error_list *first;
    struct syntax_span_syntax_span_pair_syntax_span_list_set_map *second;
};

struct tested_slice_set_pair_list_mut_list {
    struct tested_slice_set_pair_list **at;
    uint32_t count, room;
};

struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map {
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *at;
    uint32_t count, room;
};

struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple {
    struct syntax_span first;
    struct tested_slice_set_pair_list second;
    struct slice_syntax_span_pair_option third;
    bool fourth;
};

struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map {
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *at;
    uint32_t count, room;
};

struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple {
    struct syntax_span first;
    struct tested_slice_set_pair_list second;
    struct slice_syntax_span_pair_option third;
};

struct button_shortcut_list {
    struct button_shortcut *at;
    uint32_t count, room;
};

struct analyze_error_option {
    bool some;
    struct analyze_error value;
};

struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple {
    struct slice first;
    struct slice_option second;
    struct syntax_span_option third;
    struct tested_slice_set_pair_list fourth;
};

struct arity_edge_list {
    struct arity_edge *at;
    uint32_t count, room;
};

struct size_arity_binding_pair {
    size_t first;
    struct arity_binding second;
};

struct arity_binding_option {
    bool some;
    struct arity_binding value;
};

struct slice_arity_binding_option_map {
    struct slice_arity_binding_option_map_entry *at;
    uint32_t count, room;
};

struct slice_rereads_write_list_map_entry {
    struct slice key;
    struct rereads_write_list value;
};

struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_entry {
    struct slice key;
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list value;
};

struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_entry {
    struct slice key;
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list value;
};

struct slice_arity_binding_option_map_entry {
    struct slice key;
    struct arity_binding_option value;
};

#include "support.h"

// ---- contract/analyze/src/arity.rs -------------------------------------------------------------

struct need need_shifted(const struct need *self, size_t bound);
// The record a count of parameters ends with, when that count is only this invocation's because
// of its event's optional record.
struct slice_option need_record_only(const struct need *self, size_t n);
struct slice need_description(const struct need *self);
bool arity_check(const struct ast_file *file, const struct types *types, const struct ast_component *expanded, struct analyze_error *error);
// Only channels reachable from an action inject cross a component.
struct slice_set_list arity_carried(const struct ast_file *file, const struct types *types, struct slice_size_map component_ids);
struct analyze_error arity_refusal(struct slice message, struct syntax_span span, struct syntax_span declaration, struct syntax_span other, struct slice note);
size_t arity_graph_interface(struct arity_graph *self, struct slice name, struct syntax_span_option declaration);
bool arity_graph_require(struct arity_graph *self, size_t id, struct need need, struct syntax_span_option binding, struct analyze_error *error);
struct arity_binding_option arity_graph_binding(const struct arity_graph *self, size_t ci, const struct expr *expr, const struct types_scope *scope, struct syntax_span span);
void arity_graph_connect(struct arity_graph *self, size_t id, struct arity_binding binding);
bool arity_graph_nodes(struct arity_graph *self, size_t ci, struct ast_node_list nodes, struct types_scope *scope, struct slice_arity_binding_option_map providers, struct analyze_error *error);
// ---- contract/analyze/src/footprint.rs ---------------------------------------------------------

extern const struct slice_list FOOTPRINT_NAV_VERBS;
// ---- contract/analyze/src/gates.rs -------------------------------------------------------------

// Task and sequence expressions that cannot observe a moving clock.
struct analyze_error_list gates_check(const struct expanded *expanded, struct fn_decl_list fns);
// Where `e` reads the clock, if it does: `performanceNow()` itself, or the first derive or `fn`
// whose value does.
struct through_option gates_clock(const struct expr *e, const struct ast_component *c, struct fn_decl_list fns, struct slice_slice_pair_set *seen, struct slice_set bound);
// A name as written: a lifted child's `name#N` without its suffix.
struct slice gates_shown(struct slice name);
// Both change tasks and page requests depend on the free inputs of every derive and resource they
// read. A write back into that set retriggers them.
struct analyze_error_list gates_reactive_cycles(const struct ast_component *c, struct task_list framed, struct fn_decl_list fns);
// The names whose request status, not value, a task's trigger reads, also through the derives and
// requests in `read`.
struct slice_set gates_statuses(const struct task *t, struct slice_set read, const struct ast_component *c);
// Whether `gate` can be `open` only while `mutation` has no pending send. `known` holds the
// answers for derives, and `false` for one that is being read, as a derive can name itself.
bool gates_settled(const struct expr *gate, bool open, struct slice mutation, const struct ast_component *c, struct slice_bool_pair_bool_map *known);
// The statements of a body and of every block and call in it, without the blocks themselves.
struct stmt_ref_list gates_statements(struct stmt_list body);
// ---- contract/analyze/src/lib.rs ---------------------------------------------------------------

bool analyze_err(struct slice id, struct slice message, struct syntax_span span, struct analyze_error *error);
// Check surface calls against an emitted module interface, before imports merge so each refusal
// still belongs to its source file. No module is constructed. Every call is checked: one finding
// never hides another, or another pass's.
bool analyze_check_surface_arguments(const struct ast_file *file, struct slice_slice_list_map declared, struct analyze_error_list *error);
// Check before merging `use` files so imported declarations cannot claim the app's root slot.
// @ref LLP 1038 D2/D3.
bool analyze_check_routes_root(const struct ast_file *file, bool root_file, struct analyze_error *error);
// `analyze-read-after-assign` (@ref LLP 1116.003 D6, LLP 1089 D3, LLP 1035.005.002 C2): each read
// of a state or mutation slot that its action assigned before it on a path to it, in the action's
// own body or behind a call, including transitive derive dependencies. These are compile errors.
struct analyze_error_list analyze_read_after_assign(const struct types_checked *checked);
// `analyze-send-assigned` (@ref LLP 1035.005.002 C1): each action that both sends a newest-wins
// mutation and assigns it on one path, in either order. Lowering reports them as warnings.
struct analyze_error_list analyze_send_assigned(const struct types_checked *checked);
// The analyzer's remaining warnings: a send and an assignment of one mutation on the same path.
// Read-after-write findings are refusals.
struct analyze_error_list analyze_warnings(const struct types_checked *checked);
// Every independent refusal: each component's actions, tasks and view are checked whatever the
// others found.
bool analyze_check_all(const struct types_checked *checked, struct analysis *out, struct analyze_error_list *error);
struct analyze_error_list analyze_check_tasks(const struct ast_component *c);
struct analyze_error_list analyze_check_view(struct ast_node_list nodes, const struct types_scope *scope, const struct view *view);
bool analyze_check_handler(struct slice attr, const struct expr *value, const struct types_scope *scope, struct syntax_span span, struct slice_option control, const struct view *view, struct analyze_error *error);
bool analyze_check_controls(struct ast_node_list nodes, bool in_canvas, struct analyze_error *error);
// ---- contract/analyze/src/rereads.rs -----------------------------------------------------------

void rereads_walk_block(struct rereads_walk *self, struct stmt_list stmts, struct tested_slice_set_pair_list *guard, struct slice_rereads_write_list_map *written, struct slice_list *bound);
void rereads_walk_sequence(struct rereads_walk *self, struct stmt_list block, struct stmt_list stmts, struct tested_slice_set_pair_list *guard, struct slice_rereads_write_list_map *written, struct slice_list *bound);
void rereads_walk_reads(struct rereads_walk *self, const struct expr *e, struct tested_slice_set_pair_list guard, struct slice_rereads_write_list_map written, struct slice_list *bound, struct syntax_span_option site, struct slice_list path, struct slice_option field);
void rereads_walk_report(struct rereads_walk *self, struct slice slot, struct syntax_span at, const struct rereads_write *w, struct slice_list path);
void rereads_merge(struct slice_rereads_write_list_map *into, struct slice_rereads_write_list_map from);
// Original child-derive reads: expanded expressions retain declaration ranges. This records
// provenance only; the statement walk decides whether a read is stale.
struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair rereads_provenance(const struct ast_file *file);
// Conservative slot closures only prune impossible reads. The precise walk still owns scope,
// guards, fields and the diagnostic's dependency path.
struct slice_slice_set_map rereads_dependencies(struct slice_ast_binding_ref_map derives, struct slice_set slots);
struct analyze_error_list rereads_check(const struct ast_file *file, const struct expanded *expanded);
struct analyze_error_list rereads_check_with(const struct ast_file *file, const struct expanded *expanded);
// ---- contract/analyze/src/sends.rs -------------------------------------------------------------

// Two guards no one evaluation can satisfy both of.
bool sends_exclusive(struct tested_slice_set_pair_list a, struct tested_slice_set_pair_list b);
// What `cond` being true says of the names it tests.
struct tested_slice_set_pair_list sends_facts(const struct expr *cond);
struct tested_slice_set_pair_list sends_scoped_facts(const struct expr *cond, struct slice_syntax_span_pair_list binders);
// Assignments and sends target slots, even inside a same-named match binding.
void sends_forget(struct slice name, struct tested_slice_set_pair_list *guard, struct tested_slice_set_pair_list_mut_list earlier);
// Forget facts whose unbound discriminator may change.
void sends_forget_where(struct tested_slice_set_pair_list *guard, bool (*changes)(void *context, struct slice), void *context);
void sends_changed(struct slice name, struct tested_slice_set_pair_list *guard, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map *sent);
// Where a send or an assignment is made, for a refusal: in the action's own body, or in the call
// it is made through.
struct slice sends_made_in(struct slice action, struct slice_syntax_span_pair_option frame, struct syntax_span at);
// Every name `stmts` assigns, on any path, through calls too.
void sends_assigned(struct stmt_list stmts, struct slice_set *into);
// The block's statements on every path, from `guard` and what was sent before it; `guard` leaves
// holding what still holds after the block.
void sends_walk_block(struct sends_walk *self, struct stmt_list stmts, struct tested_slice_set_pair_list *guard, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map *sent);
// The union of two arms' sends. One source and innermost call can be reached under different
// outer guards; keep those alternatives, including any that lost facts when an arm changed a
// name.
void sends_merge(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map *into, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map from);
// Every action's second send to one mutation on one path.
struct analyze_error_list sends_check(const struct ast_component *c);
void both_block(struct both *self, struct stmt_list stmts, struct tested_slice_set_pair_list *guard, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *sent, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *assigned);
// `target` is sent (or assigned) here, after being assigned (or sent) on a path here: say what
// the runner does with both, once an action.
void both_meet(struct both *self, struct slice target, struct syntax_span at, struct tested_slice_set_pair_list guard, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map earlier, struct slice this, struct slice that);
void sends_moved(struct slice name, struct tested_slice_set_pair_list *guard, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *made);
// The union of two arms' sends or assignments.
void sends_union(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *into, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map from);
// @ref LLP 1035.005.002 C1 — every action that both sends a newest-wins mutation and assigns it
// on one path, through calls too, in either order: a warning, once a mutation an action. A logout
// can deliberately send before clearing its sign-in mutation.
struct analyze_error_list sends_send_assigned(const struct ast_component *c);
// ---- contract/analyze/src/shortcuts.rs ---------------------------------------------------------

// Whether any button or link in `file` declares `aria-keyshortcuts`: only then does a stale or
// missing key declaration matter.
bool shortcuts_declares_shortcuts(const struct ast_file *file);
// Where a value passed through a component prop was written.
struct analyze_related_list button_shortcut_related(const struct button_shortcut *self, struct slice text, struct syntax_span written);
// Every button whose `aria-keyshortcuts` names a key a surface's `Actions` bind: `bound` maps
// each surface to its keys, each key to the actions it drives. Values are found as
// `button_shortcuts` finds them. Warnings, never refusals.
struct analyze_error_list shortcuts_check_shortcut_keys(const struct ast_file *file, struct slice_slice_slice_list_map_map bound, struct slice_option host);
// Every button `aria-keyshortcuts` chord that never presses its button on Windows (LLP 1115.004
// D9.6), for an app with a Windows host. Each host matches a chord as written, and on Windows
// `Meta` is the Windows key, whose chords the shell takes first; so a `Meta` chord whose list
// holds no `Control` sibling is `analyze-shortcut-meta-only`, naming the sibling to add, and a
// chord Windows keeps for itself without the Windows key (Alt+Tab, Alt+F4, Control+Escape…) is
// `analyze-shortcut-windows-reserved`. Values are found as `button_shortcuts` finds them.
// Warnings, never refusals.
struct analyze_error_list shortcuts_check_windows_shortcuts(const struct ast_file *file);
// The first button or link whose shortcut a browser never hears, in an app that did not turn
// `web_shortcuts` on. A `Meta` chord is a Mac's own and does not count, and neither does an app
// that reads keys itself.
struct analyze_error_option shortcuts_check_web_shortcuts(const struct ast_file *file);
// ---- contract/analyze/src/vnext.rs -------------------------------------------------------------

// Verify that when `file` declares an explicit `app Root uses [...]` header, every HTTP `source`
// origin, `routes` table, timer `task`/`sequence`, `persist`/ `keep`/`collection` storage use,
// and capability-bearing host command or module across BOTH `file.components` and `expanded_root`
// is covered by the declared set.
void vnext_check_capabilities(const struct ast_file *file, const struct ast_component *expanded_root, struct analyze_error_list *errors);
#endif
