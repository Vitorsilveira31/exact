// Resumable flex layout (LLP 1186 §§2–4, 6a).
#ifndef COMPILER_LAYOUT_FLEX_H
#define COMPILER_LAYOUT_FLEX_H
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"
#include "../layout-block/layout-block.h"

struct baseline_groups {
    struct layout_unit_x2_option_x2 value;
};

enum packing_kind : uint8_t {
    PACKING_START,
    PACKING_END,
    PACKING_CENTER,
    PACKING_BETWEEN,
    PACKING_AROUND,
    PACKING_EVENLY,
};
struct packing {
    enum packing_kind kind;
    union {
        // Centered; on a reversed axis the floored half is measured from the end, where a
        // non-reversed line starts (the pinned browser's flex-alignment controls,
        // positive and negative free space).
        bool center;
        bool between;
        bool around;
        bool evenly;
    };
};

struct distribution_target {
    struct flex_item css;
    struct layout_unit size;
    bool frozen;
    double weight;
    // The binary64 sum, in CSS order, of the weights of the unfrozen items up to and
    // including this one.
    double through;
    int64_t violation;
};

// Shares run from the last CSS item to the first. Rounding each share also reduces the space left
// for the next item (CSS Flexbox 1 §9.7).
struct phase_shares {
    int64_t remaining;
};

enum distribution_pass_kind : uint8_t {
    DISTRIBUTION_PASS_INITIAL,
    DISTRIBUTION_PASS_FREEZE,
    DISTRIBUTION_PASS_SHARES,
};
struct distribution_pass {
    enum distribution_pass_kind kind;
    union {
        int freeze;
    };
};

struct distribution_resolution {
    size_t index;
    struct distribution_pass pass;
    bool growing;
    int64_t capacity;
    int64_t initial;
    int64_t free;
    // The unfrozen factors and weights, each added in CSS order in binary64.
    double factors;
    double weights;
    int64_t violations;
    struct phase_shares shares;
};

// The node owning the computed declaration and its physical CSS property.
struct fast_path_exit_reason {
    struct node_key node;
    struct slice property;
};

struct fast_path_exit_reason_option {
    bool some;
    struct fast_path_exit_reason value;
};

struct fast_path_admission {
    struct fast_path_exit_reason_option exit;
    double grows;
    struct node_key parent;
    struct node_key_option grow_node;
};

// Post-base admission uses the same totals as the line's distribution.
struct bases {
    int64_t growing_total;
    // The grow factors so far, added in CSS order in binary64.
    double grows;
    struct node_key_option shrink;
};

struct fast_path_stack {
    size_t index;
    struct phase_shares shares;
};

struct box_metrics {
    struct layout_sides padding;
    struct layout_sides border;
    struct layout_unit_x2 edges;
    struct layout_unit_option_x2 size;
    struct layout_unit_x2 min;
    struct layout_unit_option_x2 max;
    struct ratio_aspect_ratio_option ratio;
    struct layout_unit_x2 ratio_edges;
};

struct container {
    struct box_metrics metrics;
    struct content_block_limits content_limits;
    struct layout_unit_option_x2 inner;
    struct layout_unit_option block_basis;
    struct bool_x2 definite;
    // The border-box height at which a column breaks its lines: its own height, the one that
    // its ratio gives its width, or else its maximum. It holds even while the column is
    // measured for its content height, without them.
    struct layout_unit_option break_height;
    // The inner maximum height, also while the box is measured without its bounds.
    struct layout_unit_option height_limit;
    struct size_option ratio_axis;
    size_t main;
    struct bool_x2 reverse;
    struct bool_x2 flex_reverse;
    struct layout_unit_x2 gap;
    struct writing writing;
    enum text_orientation text_orientation;
};

enum source_order_kind : uint8_t {
    SOURCE_ORDER_INLINE,
    SOURCE_ORDER_HEAP,
};
struct source_order {
    enum source_order_kind kind;
    union {
        struct {
            struct node_key_x4 items;
            uint8_t len;
            uint8_t head;
        } inline_;
        struct {
            struct node_key_list items;
            size_t head;
        } heap;
    };
};

enum cross_limit_kind : uint8_t {
    CROSS_LIMIT_NONE,
    CROSS_LIMIT_RATIO_MAXIMUM,
    CROSS_LIMIT_COLUMN_MINIMUM,
};
struct cross_limit {
    enum cross_limit_kind kind;
    union {
        struct layout_unit ratio_maximum;
        struct layout_unit column_minimum;
    };
};

struct item_item {
    struct node_key node;
    enum types_writing_mode mode;
    struct box_metrics metrics;
    struct flex_item_keywords keywords;
    size_t axis;
    struct layout_unit_x4 margin;
    struct bool_x4 auto_;
    enum style_align_items align;
    bool stretch;
    bool stretch_bound;
    bool quirks_bound;
    bool single_line;
    bool ratio_inline_bounds;
    bool unresolved_height;
    bool needs_inline_fit;
    struct layout_unit_option base;
    bool basis_from_length;
    bool basis_definite;
    struct layout_unit_option minimum;
    bool deferred;
    // The content question asked for the max-content contribution only, so its answer
    // supplies the base size and leaves the minimum to a shrinking line.
    bool max_content_only;
    struct layout_unit_option cross;
    struct layout_unit_option cross_size_suggestion;
    struct cross_limit cross_limit;
    struct layout_unit natural;
    bool natural_cross;
    bool relative;
    bool clips_overflow;
    struct fragment_id_option final_id;
};

struct item_item_option {
    bool some;
    struct item_item value;
};

struct intrinsic {
    struct intrinsic_input input;
    struct container c;
    struct box_children children;
    struct item_item_option pending;
    struct layout_sum_x2 sums;
    size_t count;
    bool measuring_columns;
    bool has_baseline_item;
    bool has_column_child;
};

struct layout_line {
    size_t start;
    size_t end;
    struct layout_sum hypothetical;
    int64_t extras;
    struct bases bases;
    struct layout_unit cross;
    struct baseline_groups groups;
    int64_t main_used;
    size_t auto_margins;
    bool has_baseline;
};

enum layout_phase_kind : uint8_t {
    LAYOUT_PHASE_CHECK_TEXT,
    LAYOUT_PHASE_RESUME_CHECK,
    LAYOUT_PHASE_INLINE_SIZE,
    LAYOUT_PHASE_INLINE_SIZE_ANSWER,
    LAYOUT_PHASE_COLLECT,
    LAYOUT_PHASE_BASE,
    LAYOUT_PHASE_BASE_FIT_ANSWER,
    LAYOUT_PHASE_BASE_ANSWER,
    LAYOUT_PHASE_REBREAK,
    LAYOUT_PHASE_LINE,
    LAYOUT_PHASE_MINIMUM,
    LAYOUT_PHASE_MINIMUM_FIT_ANSWER,
    LAYOUT_PHASE_MINIMUM_ANSWER,
    LAYOUT_PHASE_RESOLVE,
    LAYOUT_PHASE_CROSS,
    LAYOUT_PHASE_CROSS_FIT_ANSWER,
    LAYOUT_PHASE_CROSS_ANSWER,
    LAYOUT_PHASE_PACK,
    LAYOUT_PHASE_PLACE,
    LAYOUT_PHASE_PLACE_ANSWER,
    LAYOUT_PHASE_DESCENDANTS,
    LAYOUT_PHASE_POSITIONED,
    LAYOUT_PHASE_RESOLVE_POSITIONED,
    LAYOUT_PHASE_POSITIONED_DESCENDANTS,
    LAYOUT_PHASE_FINISH,
};
struct layout_phase {
    enum layout_phase_kind kind;
    union {
        struct {
            bool inline_size;
        } check_text;
        // The offer, whether the fit sizes only the minimum, and whether the question
        // asked for max-content alone.
        struct {
            struct layout_unit first;
            bool second;
            bool third;
        } base_fit_answer;
        bool base_answer;
        struct layout_unit minimum_fit_answer;
        struct available cross_fit_answer;
        bool cross_answer;
    };
};

enum layout_lengths_kind : uint8_t {
    LAYOUT_LENGTHS_STACK,
    LAYOUT_LENGTHS_GENERAL,
};
struct layout_lengths {
    enum layout_lengths_kind kind;
    union {
        struct fast_path_stack stack;
        struct distribution_resolution general;
    };
};

struct baseline_groups_option {
    bool some;
    struct baseline_groups value;
};

struct flex_extras {
    struct baseline_groups_option column_baselines;
    int64_t column_adjustment;
    struct i32_size_pair_node_key_map ordered;
    struct node_key_list positioned;
    struct out_of_flow_list pending_oof;
    struct out_of_flow_list oof;
    struct positioned_box *position;
};

struct item_item_list {
    struct item_item *at;
    uint32_t count, room;
};

struct distribution_target_list {
    struct distribution_target *at;
    uint32_t count, room;
};

struct layout_line_list {
    struct layout_line *at;
    uint32_t count, room;
};

enum breaks_kind : uint8_t {
    BREAKS_SINGLE,
    BREAKS_GREEDY,
    BREAKS_BALANCED,
};
struct breaks {
    enum breaks_kind kind;
    union {
        struct layout_unit greedy;
        struct layout_unit balanced;
    };
};

struct layout_lengths_option {
    bool some;
    struct layout_lengths value;
};

struct layout {
    struct container c;
    struct constraint_space space;
    struct layout_phase phase;
    struct box_children children;
    struct source_order in_source_order;
    struct fast_path_admission admission;
    bool fast;
    const struct layout_flex_links *links;
    struct item_item_list items;
    struct distribution_target_list targets;
    struct layout_line_list lines;
    struct breaks breaks;
    struct balancing *balance;
    size_t line;
    size_t i;
    struct layout_unit natural_main;
    struct layout_unit main;
    struct layout_unit cross;
    bool ratio_block_floor;
    int64_t cross_sum;
    struct layout_lengths_option resolution;
    int64_t main_cursor;
    int64_t cross_cursor;
    int64_t line_offset;
    size_t auto_index;
    size_t descendants;
    struct child_list placed;
    struct flex_extras *extras;
    size_t held_count;
    struct fragment_arena arena;
    struct scroll_content bounds;
    struct baselines baselines;
    bool proved;
    bool independent;
    struct node_key_option sole_flex;
    uint8_t flex_count;
    struct layout_flex_resume_resuming *resume;
};

struct flex_scratch {
    struct item_item_list items;
    struct distribution_target_list targets;
    struct node_key_list source_order;
    struct layout_line_list lines;
    struct balancing *balance;
};

// Chooses the breaks of balanced lines, behind a trait so that only a factory that names a search
// links one.
struct balancing {
    void *self;
    void (*reset)(void *, size_t, struct layout_unit, struct layout_unit);
    // Takes one step, reading the outer size of an item from `outer`. Returns whether every
    // break is chosen.
    bool (*step)(void *, int64_t (*)(void *context, size_t), void *);
    // The end of the line that starts at an item.
    size_t (*end)(void *, size_t);
    bool (*fits_scratch)(void *);
};

enum layout_flex_state_kind : uint8_t {
    LAYOUT_FLEX_STATE_POOLED,
    LAYOUT_FLEX_STATE_INITIAL,
    LAYOUT_FLEX_STATE_LAYOUT,
    LAYOUT_FLEX_STATE_INTRINSIC,
};
struct layout_flex_state {
    enum layout_flex_state_kind kind;
    union {
        struct flex_scratch pooled;
        struct {
            struct question_kind first;
            struct flex_scratch second;
            struct layout_flex_resume_resuming *third;
        } initial;
        struct layout layout;
        // The scratch is kept for the frame's next question.
        struct {
            struct intrinsic *first;
            struct flex_scratch second;
        } intrinsic;
    };
};

enum layout_flex_flex_mode : uint8_t {
    LAYOUT_FLEX_FLEX_MODE_FAST,
    LAYOUT_FLEX_FLEX_MODE_GENERAL,
    LAYOUT_FLEX_FLEX_MODE_QUIRKS,
};

// What a factory gives its frames.
struct layout_flex_links {
    enum layout_flex_flex_mode mode;
    struct box_children (*children)(struct node_key);
    // The search for `flex-wrap: balance`. A frame without it refuses two or more items that
    // have a size to break at; no other question needs the search.
    struct balancing *(*balance)(void);
};

struct flex_frame {
    struct layout_flex_state state;
    const struct layout_flex_links *links;
};

// A frame that neither keeps a layout nor resumes one, and links nothing that does.
struct layout_flex_whole {
    struct flex_frame value;
};

// A column laid out from its kept layout, as its frame steps it. Only a frame that resumes makes
// one, so a product whose frames resume nothing links none of it.
struct layout_flex_resume_resuming {
    void *self;
    struct bool_option (*check)(void *, const struct step_context *, const struct container *, struct source_order *);
    struct bool_option (*place)(void *, const struct step_context *, const struct container *, const struct child_list *);
    struct child_list_layout_unit_baselines_triple_option (*finish)(void *, const struct step_context *, const struct container *);
};

struct layout_flex_resume_resume {
    // The column's list, written from its first changed row: the kept rows before that row,
    // or every kept row where the column has as many as it had.
    struct child_list list;
    size_t first;
    size_t end;
    // Within the edited range, an existing fragment or a newly solved item.
    struct placed_child_option_list rows;
    // The row to place next.
    size_t next;
    size_t solved_index;
    int64_t cursor;
};

// An item laid out again, whose layout it holds until it is dropped.
struct patched {
    const struct fragment_arena *arena;
    struct fragment_id id;
    // Its run, 0 when its layout was found in the cache.
    uint64_t run;
    struct layout_unit_x2 size;
    struct layout_rect overflow;
    struct baselines baselines;
};

// What the lines of a column of a definite height read of an item.
struct item_box {
    // Its height with its margins.
    int64_t outer;
    struct layout_rect overflow;
    bool shrinks;
};

// The items of a column of a definite height up to one of them, and the line that one ends.
struct patch_lines {
    struct scroll_content bounds;
    // What the items of the line take, each with the gap after it.
    int64_t used;
    bool shrinks;
    // Where the last item stands.
    struct layout_unit_option above;
};

struct container_metrics {
    struct node_key node;
    size_t a;
    size_t b;
    struct layout_unit_x4 c_pad;
    struct layout_sides c_border;
    struct layout_unit_x2 c_edges;
    struct layout_unit_x2 c_min;
    struct layout_unit_option_x2 c_max;
    struct layout_unit_option_x2 c_inner;
    struct bool_x2 c_definite;
    struct layout_unit_option fit_offer;
    bool col_max_content;
    struct layout_unit_x2 c_gap;
    struct layout_unit_option_x2 item_basis;
    struct node_key_option sole_flex;
    size_t abs_count;
    // Whether the width of a box in it can depend on a height.
    bool reads_height;
    bool has_image;
};

// A patch of the layout that `cold.prev` holds of a container whose own width, `width`, did not
// change.
struct flex_patch {
    const struct step_context *ctx;
    const struct style_box_style *s;
    const struct constraint_space *space;
    struct space_id_epoch_pair_option key;
    const struct node_info *info;
    uint8_t depth;
    struct container_metrics m;
    struct layout_unit width;
    struct layout_unit old_h;
    struct baselines old_bl;
    // The run that made it, when runs are recorded.
    struct u64_option serial;
};

// Compact optional non-negative `LayoutUnit` (4 bytes instead of 8).
struct opt_u {
    int32_t value;
};

struct opt_u_x2 {
    struct opt_u at[2];
};

struct simple_item {
    uint64_t obs_serial;
    double through;
    struct node_key node;
    struct layout_sides padding;
    struct layout_sides border;
    struct layout_unit_x2 edges;
    struct layout_unit_x4 margin;
    struct layout_unit_x2 min;
    struct opt_u_x2 max;
    struct opt_u_x2 size;
    float grow;
    float shrink;
    struct layout_unit base;
    struct layout_unit min_content_main;
    // While its automatic minimum is unmeasured, and `min_content_main` zero, the smallest
    // size its line has tried for it.
    struct opt_u tried;
    struct layout_unit hypothetical;
    struct layout_unit target;
    struct opt_u cross_known;
    struct layout_unit cross_used;
    struct layout_unit_x2 prebuilt_size;
    struct layout_rect prebuilt_overflow;
    struct baselines baselines;
    struct layout_unit nat_min_w;
    struct layout_unit nat_w;
    struct layout_unit nat_h;
    struct opt_u nat_block_cap;
    enum style_align_items align;
    enum style_display child_display;
    enum height_proof prebuilt_proof;
    uint8_t flags;
    // The sides with an automatic margin and, in bits 4 and 5 where that is recorded, whether
    // its layout was given its width and its height. Bits 6 and 7 are flags.
    uint8_t sides;
    int8_t viol_sign;
    bool frozen;
    uint8_t obs_flags;
};

struct simple_line {
    size_t start;
    size_t end;
    int64_t extras;
    int64_t hyp_sum;
    double grow_total;
    // How many growing items a limit can hold, an item that its content widened counted
    // again.
    uint32_t grow_clamped;
    bool any_shrink;
    // Whether an item has `tried`.
    bool unmeasured;
    // Whether a height that the line gets later can give an image another width.
    bool reads_height;
    size_t auto_main_margins;
    struct layout_unit cross;
    // Where the items that share a baseline have it.
    struct layout_unit_option baseline;
    int64_t main_used;
    int64_t offset;
};

// Releases any speculatively built child fragments if the fast-path bails out.
struct layout_flex_support_prebuilt_guard {
    const struct fragment_arena *arena;
    struct fragment_id_option_list *ids;
    size_t held;
};

struct simple_box {
    struct layout_unit_x4 padding;
    struct layout_unit_x2 edges;
    struct layout_unit_x2 min;
    struct layout_unit_option_x2 max;
    struct layout_unit_option_x2 size;
};

struct simple_item_x16 {
    struct simple_item at[16];
};

struct simple_item_x2 {
    struct simple_item at[2];
};

struct simple_item_x32 {
    struct simple_item at[32];
};

struct simple_item_x4 {
    struct simple_item at[4];
};

struct simple_item_x8 {
    struct simple_item at[8];
};

struct simple_item_list {
    struct simple_item *at;
    uint32_t count, room;
};

struct simple_line_list {
    struct simple_line *at;
    uint32_t count, room;
};

struct simple_line_ref_bool_pair {
    const struct simple_line *first;
    bool second;
};

struct patched_option {
    bool some;
    struct patched value;
};

struct item_box_list {
    struct item_box *at;
    uint32_t count, room;
};

struct child_list_ref_item_box_list_pair {
    const struct child_list *first;
    struct item_box_list second;
};

struct layout_flex_resume_resume_option {
    bool some;
    struct layout_flex_resume_resume value;
};

#include "support.h"

// ---- layout/flex/src/alignment.rs --------------------------------------------------------------

struct layout_unit_bool_pair item_item_cross_baseline(const struct item_item *self, const struct container *c, struct baselines lines, struct layout_unit size);
void baseline_groups_include(struct baseline_groups *self, const struct container *c, const struct item_item *item, struct baselines lines);
struct layout_unit baseline_groups_extent(const struct baseline_groups *self, struct layout_unit outer);
struct layout_unit_option baseline_groups_baseline(const struct baseline_groups *self, bool end, struct layout_unit size);
struct packing packing_justify(enum style_justify_content j, bool reverse);
struct packing packing_lines(enum style_align_content a, bool reverse);
int64_t packing_before(struct packing self, size_t index, size_t count, int64_t free);
// The sole item in the static-position rectangle (CSS Flexbox 1 §4.1). The centre and the side
// the container's writing ends on are resolved by the containing block, in the space it leaves
// around the position.
enum static_alignment packing_static_alignment(struct packing self, bool flex_reverse, bool reverse);
// The nearest raw prefix of equal shares, with ties toward the next unit. The boundary counts
// refer to logical order, including on a reversed axis.
int64_t alignment_share_prefix(int64_t free, size_t index, size_t count, bool reverse);
struct packing alignment_cross_packing(enum style_align_items a, bool reverse);
int64_t alignment_cross_offset(enum style_align_items a, bool reverse, int64_t free);
// ---- layout/flex/src/distribution.rs -----------------------------------------------------------

// A flex factor as the pinned browser holds it: single precision, widened exactly. One that is
// not positive, or not a number, is zero, and an infinite one is the largest finite value.
double distribution_factor(float v);
struct distribution_target distribution_target_new(struct flex_item css);
struct layout_unit distribution_target_hypothetical(const struct distribution_target *self);
struct phase_shares phase_shares_new(int64_t remaining);
// The share of an item of this `weight`, where `through` is the sum of the weights from the first
// unfrozen item to this one, added in CSS order in binary64. That sum is the weights left; the
// pinned browser does not form it by subtracting the weights already served.
int64_t phase_shares_next(struct phase_shares *self, double weight, double through);
struct distribution_resolution distribution_resolution_new(int64_t capacity, bool growing);
void distribution_resolution_round(struct distribution_resolution *self);
// One item, or one round boundary. No input-sized atomic distribution.
bool distribution_resolution_step(struct distribution_resolution *self, struct distribution_target_list *items);
// ---- layout/flex/src/fast_path.rs --------------------------------------------------------------

extern const struct slice_list FAST_PATH_SIZE;
extern const struct slice_list FAST_PATH_MIN;
extern const struct slice_list FAST_PATH_MAX;
extern const struct slice_list FAST_PATH_GAP;
extern const struct slice_list MARGIN;
extern const struct slice_list PADDING;
bool fast_path_indefinite(struct length_value v, struct layout_unit_option basis, const struct calc_table *calc);
struct slice_option fast_path_percentages(const struct style_box_style *s, struct layout_unit_option_x2 basis, struct layout_unit_option inline_, const struct calc_table *calc);
struct fast_path_admission fast_path_admission_new(struct node_key node, const struct style_box_style *s, const struct container *c, const struct constraint_space *space, const struct calc_table *calc);
bool fast_path_admission_item(struct fast_path_admission *self, struct node_key node, const struct style_box_style *parent, const struct style_box_style *s, const struct container *c, const struct calc_table *calc, enum unit_diagnostic *error);
struct fast_path_exit_reason_option fast_path_admission_finish(struct fast_path_admission self, struct node_key node);
// An inner base is never negative: the content box is floored at zero.
void bases_add(struct bases *self, struct node_key node, struct layout_unit base, const struct style_box_style *s);
struct fast_path_exit_reason_option bases_exit(const struct bases *self, int64_t capacity, int64_t hypothetical);
struct fast_path_stack fast_path_stack_new(int64_t capacity, const struct bases *bases, struct distribution_target_list items);
bool fast_path_stack_step(struct fast_path_stack *self, struct distribution_target_list *items);
// ---- layout/flex/src/geometry.rs ---------------------------------------------------------------

extern const struct layout_unit GEOMETRY_ZERO;
struct layout_unit geometry_unit(int64_t raw);
bool geometry_vertical(struct writing w);
size_t geometry_physical(size_t axis, struct writing w);
// A percentage of an indefinite size counts as zero in a gap, also inside `calc()` (CSS Align 3
// §8.3).
bool layout_flex_geometry_used_gap(struct length_value gap, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error);
struct layout_unit_x4 geometry_side_array(struct layout_sides s);
// A keyword needs the general solver. An unresolved percentage has no definite size. Most values
// are automatic: only the others take a call.
struct layout_unit_option_option geometry_resolve_border_axis(struct length_value value, struct layout_unit_option basis, enum style_box_sizing box_sizing, struct layout_unit edge, const struct calc_table *calc);
bool box_metrics_new(const struct style_box_style *s, struct layout_unit_option_x2 basis, struct layout_unit_option inline_basis, const struct calc_table *calc, const struct constraint_space *container, struct box_metrics *out, enum unit_diagnostic *error);
struct layout_unit box_metrics_clamp(const struct box_metrics *self, size_t axis, struct layout_unit v);
struct layout_unit_option box_metrics_fit_inner_block(const struct box_metrics *self, const struct style_box_style *style, const struct constraint_space *space, struct layout_unit_option_x2 size);
bool box_metrics_has_ratio(const struct box_metrics *self);
struct layout_unit_option box_metrics_ratio(const struct box_metrics *self, const struct style_box_style *s, size_t to, struct layout_unit from);
struct layout_unit_x2 box_metrics_ratio_inline_limits(const struct box_metrics *self, const struct style_box_style *style);
struct layout_unit box_metrics_constrain_ratio_inline(const struct box_metrics *self, const struct style_box_style *style, struct layout_unit size);
bool geometry_gaps(const struct style_box_style *style, struct layout_unit_option_x2 basis, const struct calc_table *calc, struct layout_unit_x2 *out, enum unit_diagnostic *error);
// The room that a definite height, else a maximum, gives the lines of an orthogonal item (CSS
// Writing Modes 4 §7.3.1).
struct layout_unit_option container_orthogonal_room(const struct container *self);
bool container_new(const struct style_box_style *s, const struct constraint_space *space, const struct calc_table *calc, struct container *out, enum unit_diagnostic *error);
// Whether an item stretched along `axis` has a definite size there. A line's height is definite
// for its items even where the container's is not (CSS Flexbox 1 §9.4, step 11).
bool container_stretches_definitely(const struct container *self, size_t axis);
// Whether this is a column as wide as its widest item, whose width its items' heights can depend
// on. A wrapping column finds its intrinsic width by a layout, which cannot ask for it.
bool container_fits_widest_item(const struct container *self, const struct style_box_style *s, const struct constraint_space *space);
struct layout_unit container_used_inner(const struct container *self, size_t axis, struct layout_unit content);
struct inline_transfer_option container_inline_transfer(const struct container *self, const struct style_box_style *style);
bool container_set_intrinsic_inline(struct container *self, const struct style_box_style *style, struct layout_unit border, const struct constraint_space *space, const struct calc_table *calc, enum unit_diagnostic *error);
struct layout_unit_option_x2 container_basis(const struct container *self);
// The percentage basis of an item, in the container's axes.
struct layout_unit_option_x2 container_item_basis(const struct container *self, bool orthogonal);
struct size_x2 container_sides(const struct container *self, size_t axis);
struct layout_point container_point(const struct container *self, struct i64_x2 pos, struct layout_unit_x2 child, struct layout_unit_x2 inner);
struct bool_x2 container_physical_reverse(const struct container *self);
enum solver layout_flex_geometry_solver(const struct style_box_style *s);
struct source_order source_order_default(void);
struct source_order source_order_from_scratch(struct node_key_list items);
struct node_key_list source_order_take_scratch(struct source_order *self, size_t max_cap);
size_t source_order_len(const struct source_order *self);
bool source_order_is_empty(const struct source_order *self);
void source_order_push_back(struct source_order *self, struct node_key node, size_t hint);
struct node_key_option source_order_pop_front(struct source_order *self);
// ---- layout/flex/src/intrinsic.rs --------------------------------------------------------------

bool intrinsic_new(struct node_key node, struct intrinsic_input input, const struct step_context *ctx, struct box_children children, struct intrinsic *out, enum unit_diagnostic *error);
struct frame_step intrinsic_step(struct intrinsic *self, const struct step_context *ctx, struct job_budget *budget);
bool intrinsic_empty_grid_ok(const struct style_box_style *s);
// Synchronous stack-local fast path for `QuestionKind::Intrinsic` on unrecorded flex subtrees,
// avoiding `FlexFrame` + `Box<Intrinsic>` heap allocations and `ask` round-trips.
struct min_max_sizes_option intrinsic_try_answer_simple_intrinsic(struct node_key node, const struct intrinsic_input *input, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
// The padding and borders of a box across, and the limits of its border-box width.
struct layout_unit_x3_option intrinsic_inline_box(const struct style_box_style *s, struct layout_unit_option basis, const struct calc_table *calc);
// The min-content border-box width of a simple subtree where that is over `enough`, else a width
// between it and `enough`: text that fits `enough` unwrapped is not asked for its minimum. With
// `U::MAX`, the max-content width. It writes nothing to the arena. The min-content width of a box
// with children is that of its content, whatever its own width (CSS Flexbox 1 §4.5). `basis` is
// the width that its percentages refer to: a maximum counts a grid's repeats.
struct layout_unit_option intrinsic_content_width_over(struct node_key node, struct env_revision_layout_unit_option_pair arg1, struct layout_unit enough, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// Whether a box in the flow of `node` can be taller once `node` has a definite height: one that
// takes a height, a minimum or a row gap from a percentage. A maximum only lowers it, and a box
// of fixed height keeps it whatever is inside.
bool intrinsic_grows_by_percentage(struct layout_tree *tree, struct node_key node);
// Whether a wrapping column holds a single line: its height is automatic and unbounded. A flex
// basis is its height in a column.
bool intrinsic_wraps_to_one_column(const struct style_box_style *s);
// Whether the content width of an image among the items of the container follows from its own
// width, or else from a height in pixels or its natural size. The height of a row that stretches
// it, which can also come from the boxes around the row, would set its width.
bool intrinsic_image_width_is_simple(const struct style_box_style *s, const struct style_box_style *container);
// The intrinsic widths of a simple flex subtree. The minimum is exact where it is over `enough`.
// Where it is not, it is between the exact one and `enough`.
struct min_max_sizes_option intrinsic_simple_flex_intrinsic(struct node_key node, struct env_revision env, struct layout_unit_option percent_basis_x, bool ignore_inline_bounds, struct layout_unit enough, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint32_t *cost, uint8_t depth);
// ---- layout/flex/src/item.rs -------------------------------------------------------------------

// The height of a table's captions, which its own height and flex basis leave out. A caption
// covers the spacing before the next row, so it adds its own height and margins.
struct layout_unit item_captions_height(const struct step_context *ctx, struct fragment_id table, const struct style_box_style *style);
struct intrinsic_input item_intrinsic_input(struct layout_tree *tree, struct node_key node, const struct constraint_space *space);
struct layout_unit_option item_stretch_line(const struct container *c, bool stretch, bool single_line);
bool item_item_shares_baseline(const struct item_item *self, const struct container *c);
bool item_item_new(struct node_key node, const struct style_box_style *parent, const struct style_box_style *s, const struct container *c, const struct calc_table *calc, bool empty_box, struct item_item *out, enum unit_diagnostic *error);
// Whether a row's item has a height of its own, or one that stretching gives it before the row is
// laid out.
bool item_item_has_definite_height(const struct item_item *self);
struct layout_unit_option item_item_preferred_ratio_width(const struct item_item *self, const struct style_box_style *s);
// The height and ratio of a row's item give it one width, which its content can raise to its
// narrowest (CSS Sizing 4 §5.1).
struct min_max_sizes item_item_ratio_sizes(const struct item_item *self, const struct style_box_style *s, struct min_max_sizes sizes);
struct layout_unit_option item_item_fit_orthogonal_preference(struct item_item *self, const struct style_box_style *s, const struct container *c, struct layout_unit floor);
struct layout_unit_option item_item_fit_block_limits(struct item_item *self, const struct style_box_style *s, struct layout_unit inline_);
bool item_item_measures_main_limits(const struct item_item *self, const struct style_box_style *style);
bool item_item_needs_base_measurement(const struct item_item *self, const struct style_box_style *style);
void item_item_supply_content(struct item_item *self, const struct style_box_style *s, struct layout_unit min, struct layout_unit max);
struct flex_item item_item_target(const struct item_item *self, const struct style_box_style *s);
int64_t item_item_main_extras(const struct item_item *self, const struct container *c);
int64_t item_item_outer(const struct item_item *self, const struct container *c, const struct distribution_target *target);
int64_t item_item_margin_sum(const struct item_item *self, const struct container *c, size_t a);
struct layout_unit item_item_stretched(const struct item_item *self, const struct container *c, struct layout_unit line);
// The line can be larger than the container used to measure the item. Reapply its limits to the
// preferred size before placing it on that line.
struct layout_unit item_item_fit_line_limits(struct item_item *self, const struct style_box_style *style, const struct container *c, struct layout_unit line);
// The fit-content offer in the cross axis, whatever an earlier probe fixed. A row whose height
// comes from its content offers none.
struct layout_unit_option item_item_cross_offer(const struct item_item *self, const struct container *c);
struct constraint_space item_item_base_space(const struct item_item *self, const struct style_box_style *s, const struct container *c, struct env_revision env);
bool item_item_fits_inline_bounds(const struct item_item *self);
struct job_question item_item_question(const struct item_item *self, const struct style_box_style *style, struct question_kind kind);
struct layout_unit_job_question_bool_triple_option item_item_fit_inline_question(const struct item_item *self, const struct style_box_style *s, const struct container *c, const struct step_context *ctx, struct env_revision env, bool minimum_only);
// The widths a column's item fits for its content minimum, if the width it has was fitted with
// its own height, which that minimum does not read (CSS Flexbox 1 §4.5).
struct layout_unit_job_question_bool_triple_option item_item_refit_question(const struct item_item *self, const struct style_box_style *s, const struct container *c, const struct step_context *ctx, struct env_revision env);
struct layout_unit item_item_inline_preference(const struct item_item *self, struct layout_unit available, struct min_max_sizes sizes);
void item_item_fit_width_limits(struct item_item *self, const struct style_box_style *s, struct layout_unit offer, struct min_max_sizes sizes);
struct layout_unit item_item_cross_preference(struct item_item *self, const struct style_box_style *s, struct layout_unit offer, struct min_max_sizes sizes);
bool item_item_orthogonal_main_keyword(const struct item_item *self, const struct style_box_style *s, const struct container *c);
bool item_item_uses_inline_content_minimum(const struct item_item *self, const struct style_box_style *s);
bool item_item_fits_column_width(const struct item_item *self, const struct style_box_style *s, const struct container *c);
void item_item_use_preferred_height(const struct item_item *self, const struct style_box_style *s, struct constraint_space *space);
struct min_max_sizes item_item_column_sizes(const struct item_item *self, const struct style_box_style *s, const struct container *c, struct min_max_sizes sizes);
struct min_max_sizes item_item_fit_to_ratio_limits(const struct item_item *self, const struct style_box_style *s, struct min_max_sizes sizes, const struct box_metrics *m);
bool item_item_resolve_inline_fit(struct item_item *self, const struct style_box_style *s, struct layout_unit available, struct min_max_sizes sizes, const struct container *c, const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error);
// Return the fitted range for the flex basis. The automatic minimum still needs the original
// content measurement.
struct min_max_sizes item_item_resolve_inline_keywords(struct item_item *self, const struct style_box_style *s, struct layout_unit offer, struct min_max_sizes sizes);
struct job_question item_item_content_question(const struct item_item *self, const struct style_box_style *s, const struct container *c, const struct step_context *ctx, struct env_revision env, struct layout_unit_option fitted_inline);
// Whether this item's max-content contribution reads nothing of its content but its max-content
// size: no keyword, ratio, table or definite flex basis can raise its minimum above it. A
// max-content-only question then supplies it.
bool item_item_max_content_suffices(const struct item_item *self, const struct style_box_style *s, const struct container *c);
// Whether the fit can defer min-content until max-content overflows the offer.
bool item_item_fit_reads_max_content_first(const struct item_item *self, const struct style_box_style *s, const struct container *c, const struct calc_table *calc);
bool item_item_has_keywords(const struct item_item *self, const struct style_box_style *s, size_t axis);
void item_item_read_content(struct item_item *self, const struct step_context *ctx, struct available offer, const struct container *c);
bool item_item_definite_main(const struct item_item *self, const struct container *c);
struct job_question item_item_layout_question(const struct item_item *self, const struct style_box_style *s, const struct container *c, struct env_revision env, struct layout_unit main, struct layout_unit_bool_pair_option stretch, bool measure, bool ratio_content_floor);
bool item_item_uses_ratio_content_floor(const struct item_item *self, const struct style_box_style *s);
bool item_item_transfers_inline_minimum(const struct item_item *self, const struct style_box_style *style);
struct frame_answer item_child_answer(const struct step_context *ctx);
bool item_leaf_fits_bounds(const struct style_box_style *s, size_t axis);
struct layout_unit item_keyword_size(enum intrinsic_size_keyword keyword, struct layout_unit offer, struct min_max_sizes sizes);
bool item_natural_fragment_matches(const struct fragment_arena *arena, struct fragment_id id, size_t axis, struct layout_unit target, const struct style_box_style *style);
// Whether laying out `node` with `available[0] = MaxContent, fixed[0] = None` produces the same
// fragment as laying it out with `fixed[0] = Some(natural_width)` (no inline percentages/calcs,
// no aspect ratio, horizontal flex/leaf/empty tree).
bool item_natural_width_item(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node, const struct style_box_style *s);
// ---- layout/flex/src/item/cross_fit.rs ---------------------------------------------------------

bool item_item_keeps_column_minimum(const struct item_item *self, const struct style_box_style *s, const struct container *c, const struct calc_table *calc);
bool item_item_fits_column_at_height(const struct item_item *self);
bool item_item_refits_inline_size(const struct item_item *self, const struct style_box_style *s, const struct container *c, struct layout_tree *tree);
// Whether the item's own height, once definite, can break a wrapping column in it that resolves a
// percentage, which changes the width found before.
bool item_item_refits_to_percentages(const struct item_item *self, const struct container *c, struct layout_tree *tree);
// The hypothetical cross size of a flex item (Flexbox §9.4).
struct available_option item_item_cross_fit(const struct item_item *self, const struct style_box_style *style, const struct container *c, struct layout_tree *tree, const struct constraint_space *parent, struct question_kind *kind);
struct layout_unit item_item_read_cross_fit(struct item_item *self, const struct style_box_style *style, const struct container *c, const struct step_context *ctx, struct available offer, struct layout_unit height);
// ---- layout/flex/src/layout.rs -----------------------------------------------------------------

struct layout_unit_option layout_line_baseline(const struct layout_line *self, bool end);
enum : size_t { MAX_SCRATCH_CAP = 64 };
void layout_drop(struct layout *self);
struct flex_scratch layout_take_scratch(struct layout *self);
bool layout_new_with_scratch(struct node_key node, const struct style_box_style *s, struct constraint_space space, const struct step_context *ctx, const struct layout_flex_links *links, struct layout_flex_resume_resuming *resume, struct box_children children, struct flex_scratch scratch, struct layout *out, enum unit_diagnostic *error);
struct flex_extras *layout_extras(struct layout *self);
void layout_hold_final(struct layout *self, const struct fragment_arena *arena, size_t idx, struct fragment_id id);
struct fragment_id_option layout_take_final(struct layout *self, size_t idx);
// Whether a row's items are laid out at the height of its line from the start.
bool layout_knows_row_height(const struct layout *self, const struct style_box_style *parent);
struct layout_phase layout_first_phase(bool inline_size, bool empty, bool resume);
struct job_question_option layout_measure_base(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent, const struct style_box_style *style, struct layout_unit_option fitted_inline, uint16_t walk_budget);
void layout_begin_cross(struct layout *self);
struct layout_unit_x2 layout_inner(const struct layout *self);
// Whether the content of a row can still change the height the row was given.
bool layout_cross_grows(const struct layout *self);
struct layout_unit layout_used_inner(const struct layout *self, size_t axis, struct layout_unit content);
void layout_collect_cross(struct layout *self, const struct step_context *ctx, struct fragment_id id, bool keep_new, struct job_budget *budget);
void layout_next_line(struct layout *self);
void layout_pack(struct layout *self, const struct style_box_style *s);
bool layout_place(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent, struct fragment_id id, bool owned, enum unit_diagnostic *error);
struct layout_size layout_border_size(const struct layout *self);
// A flex scroll container's reversed physical axes.
struct bool_x2 layout_scroll_axes(const struct layout *self);
struct frame_step layout_finish_fragment(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent);
struct frame_step layout_step(struct layout *self, struct step_context *ctx, const struct style_box_style *parent, struct job_budget *budget, uint32_t limit);
// ---- layout/flex/src/layout/cold.rs ------------------------------------------------------------

struct node_key_option layout_pop_next_ordered_item(struct layout *self);
struct frame_step layout_ask_place(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent, struct layout_unit line_cross);
void layout_position(struct layout *self, struct node_key node, const struct step_context *ctx, const struct style_box_style *parent);
bool layout_forward_descendant(struct layout *self, const struct step_context *ctx);
struct frame_step_option layout_resolve_positioned(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent);
// Runs cold phases until transitioning to a hot phase, returning an ask/error, or running out of
// budget. Returns `None` once `self.phase` is a hot phase and stepping may continue.
struct frame_step_option layout_step_cold_loop(struct layout *self, struct step_context *ctx, const struct style_box_style *parent, struct job_budget *budget, uint32_t *steps, uint32_t limit, uint32_t *before_scroll);
// Finishes a resumed column layout; returns `None` only when `restart` reset the frame to a fresh
// layout so the caller can continue with the remaining budget.
struct frame_step_option layout_finish_resume(struct layout *self, struct step_context *ctx, const struct style_box_style *parent, struct job_budget *budget, uint32_t *steps, uint32_t limit, uint32_t *before_scroll);
bool layout_restart(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent, enum unit_diagnostic *error);
// ---- layout/flex/src/layout/lines.rs -----------------------------------------------------------

struct breaks breaks_new(enum style_flex_wrap wrap, struct layout_unit_option limit);
struct layout_unit_option layout_wrap_limit(const struct layout *self);
void layout_collect_target(struct layout *self, const struct style_box_style *parent, const struct style_box_style *s);
void layout_finish_base(struct layout *self, const struct style_box_style *parent);
bool layout_rebreak(struct layout *self, struct layout_tree *tree, const struct style_box_style *parent, struct layout_refusal *error);
// ---- layout/flex/src/lib.rs --------------------------------------------------------------------

struct flex_frame flex_frame_new(const struct question_kind *kind, const struct layout_flex_links *links);
bool flex_frame_prepare_for_pool(struct flex_frame *self);
bool flex_frame_recycle(struct flex_frame *self, struct node_key _node, const struct question_kind *kind);
void flex_frame_finished_children(const struct flex_frame *self, struct completed_children run);
bool flex_frame_resume(struct flex_frame *self, const struct saved_children *saved);
bool flex_frame_allows_cold_inline_dispatch(const struct flex_frame *self);
struct frame_answer_layout_refusal_result_option flex_frame_try_answer_cold_inline(const struct flex_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct frame_step flex_frame_step(struct flex_frame *self, struct step_context *ctx, struct job_budget *budget);
bool layout_flex_flex_factory(struct node_key arg0, const struct question_kind *kind, struct solver_frame **out, struct layout_refusal *error);
// Flex layout for a store that supplies text as measured leaves.
bool layout_flex_measured_flex_factory(struct node_key arg0, const struct question_kind *kind, struct solver_frame **out, struct layout_refusal *error);
// `flex_factory` for trees no flex container of which is a column, so that none is laid out again
// from a layout it kept. In any tree it lays out what `flex_factory` does.
bool layout_flex_row_factory(struct node_key arg0, const struct question_kind *kind, struct solver_frame **out, struct layout_refusal *error);
// Row layout for a store that supplies text as measured leaves.
bool layout_flex_measured_row_factory(struct node_key arg0, const struct question_kind *kind, struct solver_frame **out, struct layout_refusal *error);
// ---- layout/flex/src/resume.rs -----------------------------------------------------------------

bool resume_column(const struct container *c, const struct style_box_style *s);
bool resume_item(const struct style_box_style *s, const struct style_box_style *parent);
// With each child's visual overflow inside its own vertical band and the column's inline extent,
// the border box is also the column's overflow.
bool resume_contained(const struct fragment *f, const struct style_box_style *s, struct layout_unit x, const struct container *c);
struct layout_flex_resume_resume_option layout_flex_resume_resume_new(struct child_resume ctx, const struct constraint_space *space);
// Check one edited slot. Only a row whose observed inputs changed enters the ordinary flex sizing
// pass.
struct bool_option layout_flex_resume_resume_check(struct layout_flex_resume_resume *self, const struct step_context *ctx, const struct container *c, struct source_order *solve);
// Place one row, stopping at the first untouched tail whose offset stands.
struct bool_option layout_flex_resume_resume_place(struct layout_flex_resume_resume *self, const struct step_context *ctx, const struct container *c, const struct child_list *solved);
struct child_list_layout_unit_baselines_triple_option layout_flex_resume_resume_finish(struct layout_flex_resume_resume *self, const struct step_context *ctx, const struct container *c);
// ---- layout/flex/src/simple_inline.rs ----------------------------------------------------------

struct fragment_id_option simple_inline_solve_simple_flex_items(struct node_key node, const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth, const struct container_metrics *m, struct simple_item_list *items, struct layout_flex_support_prebuilt_guard *guard);
// ---- layout/flex/src/simple_inline/abs.rs ------------------------------------------------------

bool abs_child_is_simple(struct layout_tree *tree, struct node_key ch, const struct node_info *cinfo, uint8_t allowed);
// Lays out and places the absolute children `abs_child_is_simple` admitted.
bool layout_flex_simple_inline_abs_place_simple_abs_children(struct node_key parent_node, uint64_t parent_run, const struct style_box_style *parent, struct env_revision env, struct layout_size parent_size, struct layout_sides parent_padding, struct node_key_list kids, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth, struct placed_children *placed, struct scroll_content *bounds);
// Fast path for a simple `position != static` flex container with zero in-flow items and only
// simple `position: absolute` empty/leaf/container children.
struct fragment_id_option abs_solve_abs_only_flex(struct node_key_node_info_ref_pair arg0, const struct constraint_space *space, struct space_id_epoch_pair_option key, size_t abs_count, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// ---- layout/flex/src/simple_inline/entry.rs ----------------------------------------------------

struct frame_answer_layout_refusal_result_option entry_try_answer_simple_flex(const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct fragment_id_option entry_solve_simple_flex(struct node_key_node_info_ref_pair arg0, const struct constraint_space *space, struct space_id_epoch_pair_option key, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// ---- layout/flex/src/simple_inline/grower.rs ---------------------------------------------------

// Whether `node`, an item of a column, is laid out at the height left to it first.
bool grower_lays_out_once(struct layout_tree *tree, struct node_key_list kids, struct node_key node);
// The border-box height that the content of a column gives it, from its layout `id` at a given
// height, below its minimum too. `None` where items may have shrunk. The column `adds_up`.
struct layout_unit_option grower_content_height(struct layout_tree *tree, const struct fragment_arena *arena, struct fragment_id id);
// Lays out the item, for which `lays_out_once` holds, and sets its flex base size. Returns
// whether it is laid out at its final height.
struct bool_option grower_lay_out_grower(size_t idx, struct simple_item *it, struct simple_line *line, struct layout_flex_support_prebuilt_guard *guard, const struct container_metrics *m, struct env_revision env, const struct step_context *ctx, const struct calc_table *calc, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// ---- layout/flex/src/simple_inline/images.rs ---------------------------------------------------

// Whether the child is an image whose sizes are given or follow from its natural size and ratio.
// Limits to its height do not reach an automatic width here.
bool images_image_child_is_simple(struct layout_tree *tree, const struct style_box_style *parent, size_t a, struct node_key node, const struct node_info *info, uint8_t allowed);
// Gives the images among the items of a resolved line what a text's box does not need: a width
// from their height, in a column. Returns whether a height that the row gets later leaves their
// widths, or `None` for an image that the general solver has to size.
struct bool_option images_settle_images(const struct container_metrics *m, struct simple_item_list *items, struct layout_tree *tree, struct env_revision env, struct layout_pages_pages_leaf_memo *leaf_memos);
// ---- layout/flex/src/simple_inline/leaf_cross.rs -----------------------------------------------

// Measure or reuse a `natural_block_is_final()` leaf item's cross size and baseline after
// main-axis flex distribution.
bool leaf_cross_measure_leaf_cross(size_t a, bool col_max_content, struct simple_item *it, struct layout_tree *tree, struct env_revision env, struct layout_pages_pages_leaf_memo *leaf_memos);
// The baseline of a leaf whose border height `height` is too short for its content. `None` where
// its lines show below the box, which only the general solver reports.
struct layout_unit_option_option leaf_cross_cut_leaf_baseline(struct layout_tree *tree, const struct simple_item *it, struct layout_unit height);
// Finds the baseline that items of each line share, and widens the lines to what reaches above
// and below it. Returns by how much in all.
int64_t leaf_cross_share_baselines(struct simple_item_list *items, struct simple_line_list *lines);
// ---- layout/flex/src/simple_inline/line.rs -----------------------------------------------------

// The automatic minimum of a row item whose flex base size is given, or `None` where the general
// solver has to answer. In a line that `grows` it, `resolve_line` measures what the line needs of
// it later, and this returns zero.
struct layout_unit_option line_auto_min_for_opt_base(struct layout_unit base, struct simple_item *it, bool grows, const struct container_metrics *m, struct env_revision env, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// Resolves the targets of the items of a line, with the minimums it needs.
bool line_resolve_line(struct simple_line *line, struct simple_item_list *items, int64_t capacity, const struct container_metrics *m, struct env_revision env, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// ---- layout/flex/src/simple_inline/patch.rs ----------------------------------------------------

// Resolve a nested container flex item: try `prev` verbatim reuse, then `TX` cache lookup, then
// synchronous cold-inline solve. Updates `it.obs_serial` and `it.obs_reused_prev`. `again` is the
// item's fragment from earlier in this run.
struct fragment_id_option patch_resolve_flex_child_container(struct simple_item *it, size_t idx, const struct constraint_space *child_space, struct fragment_id_option prev, struct fragment_id_option again, const struct step_context *ctx, const struct calc_table *calc, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
bool patch_can_bookmark_flex_column(const struct style_box_style *s, const struct container_metrics *m, struct layout_unit inner_main);
bool patch_flex_item_bookmark_ok(const struct style_box_style *s, const struct style_box_style *cs, struct layout_rect child_overflow, struct layout_point offset, struct layout_unit h, struct layout_unit left, struct layout_unit inner_w, enum height_proof child_proof);
// Chunk-shared incremental patch for a column, or for a wrapping row of automatic height, when a
// small set of children changed height without changing widths or line breaks. The caller drops
// the observations of a patch that returns `None`.
struct fragment_id_option patch_try_patch_prev_flex(struct node_key node, const struct style_box_style *s, const struct constraint_space *space, struct space_id_epoch_pair_option key, const struct node_info *info, struct fragment_id pf, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// The padding and border on both sides of each axis.
struct layout_unit_x2 patch_padding_box_edges(struct layout_unit_x4 pad, struct layout_sides border);
// Whether an edited item is a container in the flow of its line that a patch lays out again.
bool patch_patchable(const struct style_box_style *cs, const struct node_info *info);
bool patch_holds_boxes(const struct style_box_style *cs, const struct node_info *info);
void patched_drop(struct patched *self);
// Lays out the item `ch`, whose layout was `old`. `None` as well when its width is not `width` or
// its height is not proved.
struct patched_option flex_patch_lay_out(const struct flex_patch *self, struct node_key_node_info_ref_pair arg1, const struct constraint_space *space, struct fragment_id old, struct layout_unit width, struct cold_context *cold, struct job_budget *budget);
// Lists an item laid out again at `offset`, and records its question.
void flex_patch_place(const struct flex_patch *self, struct child_list *list, size_t i, struct patched item, struct layout_point offset, struct cold_context *cold);
bool flex_patch_fits(const struct flex_patch *self, const struct patched *item, struct layout_point offset, struct layout_unit height);
struct fragment_id_option flex_patch_finish(struct flex_patch self, struct child_list list, struct layout_unit height, struct baselines baselines, struct layout_rect_option overflow, uint32_t touched, struct cold_context *cold, struct job_budget *budget);
struct fragment_id_option flex_patch_column(struct flex_patch self, struct child_list list, struct size_list dirty, struct cold_context *cold, struct job_budget *budget);
struct fragment_id_option flex_patch_wrapped_row(struct flex_patch self, struct child_list list, size_t di, struct cold_context *cold, struct job_budget *budget);
// Solves a nested container, or has the general solver answer it where the cold path declines, so
// the boxes above it stay on the cold path (LLP 1186.007 E7). A box whose width is not given yet
// is asked a question the general solver would not ask, so a decline there goes up to the first
// box whose width is.
struct fragment_id_option patch_solve_child_container(struct node_key_node_info_ref_pair arg0, enum style_display display, const struct constraint_space *child_space, const struct step_context *ctx, struct cold_context *cold, struct fragment_id_option child_prev, struct job_budget *budget, uint8_t depth);
// ---- layout/flex/src/simple_inline/record.rs ---------------------------------------------------

// Out of line: a first layout records nothing.
void record_flex_child_obs(struct node_key node, uint64_t my_serial, bool keeps_run, size_t a, size_t b, struct simple_line_ref_bool_pair arg5, int64_t room, struct layout_unit_option_x2 c_inner, struct bool_x2 c_definite, const struct simple_item *it, struct fragment_id child_id, const struct step_context *ctx, struct cold_context *cold);
// ---- layout/flex/src/simple_inline/support.rs --------------------------------------------------

enum : size_t { MAX_INLINE_ITEMS = 16 };
enum : size_t { MAX_VEC_INLINE_ITEMS = 16384 };
enum : uint8_t { ALLOW_BLOCK = 1 };
enum : uint8_t { ALLOW_GRID = 2 };
enum : uint8_t { ALLOW_LEAF = 4 };
// The items stand in their `order`.
enum : uint8_t { ALLOW_ORDER = 8 };
extern const struct opt_u OPT_U_NONE;
struct opt_u opt_u_from_opt(struct layout_unit_option v);
struct opt_u opt_u_some(struct layout_unit u);
struct layout_unit_option opt_u_get(struct opt_u self);
bool opt_u_is_some(struct opt_u self);
struct layout_unit opt_u_unwrap_or(struct opt_u self, struct layout_unit default_);
extern const struct simple_item SIMPLE_ITEM_EMPTY;
bool simple_item_stretch(const struct simple_item *self);
void simple_item_set_stretch(struct simple_item *self, bool on);
bool simple_item_basis_definite(const struct simple_item *self);
void simple_item_set_basis_definite(struct simple_item *self, bool on);
bool simple_item_is_leaf(const struct simple_item *self);
void simple_item_set_is_leaf(struct simple_item *self, bool on);
bool simple_item_is_container(const struct simple_item *self);
void simple_item_set_is_container(struct simple_item *self, bool on);
bool simple_item_measured_unconstrained(const struct simple_item *self);
void simple_item_set_measured_unconstrained(struct simple_item *self, bool on);
bool simple_item_measured_constrained(const struct simple_item *self);
void simple_item_set_measured_constrained(struct simple_item *self, bool on);
bool simple_item_has_ratio(const struct simple_item *self);
void simple_item_set_has_ratio(struct simple_item *self, bool on);
bool simple_item_needs_auto_min(const struct simple_item *self);
void simple_item_set_needs_auto_min(struct simple_item *self, bool on);
bool simple_item_obs_content_main(const struct simple_item *self);
void simple_item_set_obs_content_main(struct simple_item *self, bool on);
bool simple_item_obs_reused_prev(const struct simple_item *self);
void simple_item_set_obs_reused_prev(struct simple_item *self, bool on);
bool simple_item_has_rel_inset(const struct simple_item *self);
void simple_item_set_has_rel_inset(struct simple_item *self, bool on);
bool simple_item_min_deferred(const struct simple_item *self);
void simple_item_set_min_deferred(struct simple_item *self, bool on);
bool simple_item_base_clamped(const struct simple_item *self);
void simple_item_set_base_clamped(struct simple_item *self, bool on);
bool simple_item_reads_definite_main(const struct simple_item *self);
void simple_item_set_reads_definite_main(struct simple_item *self, bool on);
bool simple_item_holds_taken_answer(const struct simple_item *self);
void simple_item_set_holds_taken_answer(struct simple_item *self, bool on);
bool simple_item_shrinks(const struct simple_item *self);
void simple_item_set_shrinks(struct simple_item *self, bool on);
bool simple_item_takes_widest(const struct simple_item *self);
void simple_item_set_takes_widest(struct simple_item *self, bool on);
bool simple_item_takes_offer(const struct simple_item *self);
void simple_item_set_takes_offer(struct simple_item *self, bool on);
// Notes that the item's width follows from its max-content border-box `width` alone.
struct layout_unit simple_item_reads_widest(struct simple_item *self, struct layout_unit width);
struct layout_unit simple_item_clamp(const struct simple_item *self, size_t axis, struct layout_unit border);
struct layout_unit simple_item_content_minimum(const struct simple_item *self, size_t axis, struct layout_unit border);
// Whether `fits` holds for one of the two sizes that the automatic minimum is at most: the item's
// own and its maximum.
bool simple_item_minimum_within(const struct simple_item *self, size_t axis, bool (*fits)(void *context, struct layout_unit), void *context);
// Whether a content-sized container was measured held at its minimum: its flex base size is then
// unknown.
bool simple_item_base_held_at_minimum(const struct simple_item *self, size_t a);
int64_t simple_item_margin_sum(const struct simple_item *self, size_t axis);
void simple_item_set_given(struct simple_item *self, const struct constraint_space *space);
bool simple_item_given(const struct simple_item *self, size_t axis);
bool simple_item_auto_side(const struct simple_item *self, size_t side);
// A leaf's min-content and max-content widths, natural block size and baseline. With `defer`, a
// leaf that can answer its natural size alone is not asked for min-content: the item is marked
// `min_deferred` and the width reads as zero.
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option support_leaf_widths(struct simple_item *it, struct layout_tree *tree, struct measure_leaf *src, struct env_revision env, struct layout_unit_option known_b, bool defer, struct layout_pages_pages_leaf_memo *memos);
// `measure_leaf_cached` for an item, which can be an image with an automatic size.
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option support_measure_item_leaf(struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env, struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *memos);
// The content-based minimum of an item whose min-content border box is `border`, without its
// edges (CSS Flexbox 1 §4.5).
struct layout_unit support_content_minimum(struct layout_unit border, struct layout_unit_option size, struct layout_unit_option max, struct layout_unit edges);
// Measures the min-content width `leaf_widths` deferred.
struct layout_unit_option support_fill_minimum(struct simple_item *it, struct layout_tree *tree, struct env_revision env, struct layout_pages_pages_leaf_memo *memos);
// Measures the minimum width each deferred leaf of a shrinking row left unread and, where its
// minimum is automatic, its content-based minimum (CSS Flexbox 1 §4.5).
bool support_fill_deferred_minimums(struct simple_item_list *line, struct layout_tree *tree, struct env_revision env, struct layout_pages_pages_leaf_memo *memos);
// Reads the flex base sizes that limits hide, where a shrinking line depends on them. An item
// over its maximum shrinks from its base size. One whose base size is under its minimum takes no
// part in the shrinking (CSS Flexbox 1 §9.7 step 2). With the minimum for a base size it does,
// which changes the other items only where factors sum to less than 1. Otherwise one ratio of
// shrinking fills the line, and the item ends at its minimum at any ratio, and frozen unless its
// share rounds to nothing (`resolve_line_flex`).
bool support_reveal_held_bases(struct simple_item_list *line, const struct container_metrics *m, struct env_revision env, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
// Full CSS Flexbox §9.7 freeze loop matching `distribution::Resolution` bit-for-bit.
bool support_resolve_line_flex(struct simple_item_list *line, int64_t capacity, bool growing, size_t a);
struct layout_unit support_ratio_transfer(struct ratio_aspect_ratio r, const struct style_box_style *cs, struct layout_unit_x2 edges, size_t to, struct layout_unit from);
// The automatic minimum content size on `a` of a box with a preferred ratio: its size transferred
// through the ratio, held to its own bounds.
struct layout_unit support_ratio_minimum(struct ratio_aspect_ratio r, const struct style_box_style *cs, struct layout_unit_x2 edges, size_t a, struct layout_unit_option cross_known, struct layout_unit min_cross, struct layout_unit_option_x2 max, struct layout_unit_option size);
struct layout_flex_support_prebuilt_guard layout_flex_support_prebuilt_guard_new(const struct fragment_arena *arena, struct fragment_id_option_list *ids);
void layout_flex_support_prebuilt_guard_set(struct layout_flex_support_prebuilt_guard *self, size_t idx, struct fragment_id id);
struct fragment_id_option layout_flex_support_prebuilt_guard_take(struct layout_flex_support_prebuilt_guard *self, size_t idx);
void layout_flex_support_prebuilt_guard_drop(struct layout_flex_support_prebuilt_guard *self);
bool simple_box_resolve_container(struct simple_box *self, const struct style_box_style *s, const struct constraint_space *space, const struct calc_table *calc);
bool simple_box_resolve(struct simple_box *self, const struct style_box_style *s, struct layout_unit_option_x2 basis, struct layout_unit_option inline_, struct bool_x2 ignore_bounds, const struct calc_table *calc);
struct layout_unit simple_box_clamp(const struct simple_box *self, size_t axis, struct layout_unit v);
struct layout_unit container_metrics_clamp(const struct container_metrics *self, size_t axis, struct layout_unit v);
struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple support_prebuilt_info(const struct fragment_arena *arena, struct fragment_id id, const struct style_box_style *cs);
// Whether the item has an automatic margin or shares the baseline of its line, which counts as an
// automatic margin above it. The loops over items ask only this and leave the rest to functions
// out of line: more values kept across them slow every flex container.
bool simple_item_placed_apart(const struct simple_item *self);
// How far from the start of its line an item is that is `placed_apart`. `baseline` is the line's,
// `free` the room beside the item, `before` its first side.
struct i64_option simple_item_cross_shift(const struct simple_item *self, struct layout_unit_option baseline, size_t before, int64_t free);
// How far a measured row item reaches above and below its baseline.
struct layout_unit_x2 simple_item_around_baseline(const struct simple_item *self);
// Reads the item's layout into it. Returns whether nothing out of flow waits there for a box
// above.
bool simple_item_read_layout(struct simple_item *self, const struct fragment_arena *arena, struct fragment_id id, const struct style_box_style *s);
// Whether a container laid out at its content size on `axis` is laid out the same once that size
// is given. The cold solvers' own layouts are, unless one holds a grid at its maximum height,
// whose rows then share that height, or it `stretches_a_ratio`. One that holds an answer of the
// general solver needs that solver's natural-size proof, or to be a wrapping column in a column
// of indefinite height: its own is then indefinite too, and it keeps its single line.
bool support_stands_at_its_size(const struct simple_item *it, size_t axis, const struct container_metrics *m, const struct step_context *ctx, struct cold_context *cold);
// The indices of a box's sides along `axis`, from its low edge.
struct size_x2 support_sides_along(size_t axis);
// The physical axes a scroll container scrolls from their end.
struct bool_x2 support_scroll_axes(const struct style_box_style *s);
bool support_root_container_is_simple(const struct node_info *info, const struct constraint_space *space);
// Whether the height of an item's container `m` can break the lines of a wrapping column in the
// item and so set its width, which its intrinsic widths, read as one line, would miss.
bool support_height_sets_width(const struct container_metrics *m, const struct step_context *ctx, struct cold_context *cold, struct node_key item);
bool support_block_has_only_abs_children(struct layout_tree *tree, struct node_key_list kids);
// Whether the fast path can lay out a child, which can be out of flow.
bool support_item_is_simple(struct layout_tree *tree, const struct style_box_style *parent, size_t a, struct node_key ch, const struct node_info *info, uint8_t allowed);
bool support_simple_childless_box(struct layout_tree *tree, struct node_key node, const struct node_info *info, uint8_t allowed);
// An item's max-content border-box width, read without a layout and held to its bounds.
struct layout_unit_option support_held_max_content_width(struct simple_item *it, const struct container_metrics *m, struct env_revision env, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// Whether the height of an item in a wrapping column can change with its width though its
// container's does not: a wrapping column in it breaks its lines again, and a grid held at its
// maximum height sizes its rows again.
bool support_breaks_at_new_width(const struct simple_item *it, const struct step_context *ctx, struct cold_context *cold);
// Whether a width is `fit-content`.
bool support_is_fit_content(struct length_value width);
// The width that a row item of automatic basis takes from its content: its max-content width,
// which `fit-content` holds to the row's if that is known.
struct layout_unit_option support_row_item_content_width(struct simple_item *it, const struct container_metrics *m, struct env_revision env, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// Whether the fast path can lay out each child of `node`, and what the solve reads of them.
// `again`: later runs of this tree are likely, so the answer is kept. In a first layout that
// costs more than most checks.
struct node_key_option_size_size_bool_bool_bool_tuple_option support_validate_flex_children(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node, const struct style_box_style *s, size_t a, struct node_key_list kids, uint8_t allowed, bool again);
struct constraint_space support_leaf_layout_space(const struct step_context *ctx, const struct constraint_space *space, const struct container_metrics *m, bool single_line, const struct simple_item *it, const struct style_box_style *style, struct layout_unit cross);
struct constraint_space support_child_layout_space(struct env_revision env, const struct container_metrics *m, const struct simple_item *it, bool fix_main, struct layout_unit_option stretched_cross);
// Whether making `node`'s cross axis `axis` definite can be observed by its own gap or by any
// unshielded descendant percentage/calc length on `axis`. With `same_height`, `node` was laid out
// at its automatic height, no maximum held it below its content, and it keeps that height.
// Resizes ask the same of a height one after another, so they keep the answer. Elsewhere keeping
// it costs more than most searches.
bool support_reads_incoming_percent(const struct step_context *ctx, struct cold_context *cold, struct node_key node, size_t axis, bool same_height);
// Whether an item laid out at its content's main size, which it keeps, lays out differently once
// that size is definite.
bool support_reads_main(const struct simple_item *it, size_t a, const struct step_context *ctx, struct cold_context *cold);
bool support_grows(struct layout_tree *tree, struct node_key item);
#endif
