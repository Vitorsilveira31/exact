// Resumable grid placement, sizing and alignment (LLP 1186 E3, E4).
#ifndef COMPILER_LAYOUT_GRID_H
#define COMPILER_LAYOUT_GRID_H
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"

enum content_align : uint8_t {
    CONTENT_ALIGN_START,
    CONTENT_ALIGN_END,
    CONTENT_ALIGN_CENTER,
    CONTENT_ALIGN_BETWEEN,
    CONTENT_ALIGN_AROUND,
    CONTENT_ALIGN_EVENLY,
    CONTENT_ALIGN_STRETCH,
};

struct content_align_x2 {
    enum content_align at[2];
};

struct box_geometry {
    struct writing writing;
    enum text_orientation text_orientation;
    struct layout_sides padding;
    struct layout_sides border;
    struct layout_unit_x2 start;
    struct layout_unit_x2 edges;
    struct layout_unit_x2 box_edges;
    struct layout_unit_option_x2 basis;
    bool definite_block;
    struct bool_x2 ratio_minimum;
    struct ratio_aspect_ratio_option ratio;
    struct layout_unit_x2 ratio_edges;
    struct layout_unit_x2_x2 limits;
    struct layout_unit_x2_x2 repeat_limits;
    struct available_x2 available;
    struct env_revision env;
    struct content_align_x2 align;
};

struct item_geometry {
    struct style_align_self_x2 align;
    struct bool_x2 safe;
    struct layout_unit_option_x2_x2 margin;
    struct constraint_space space;
    struct i64_x2 origin;
    struct layout_unit_x2 size;
    bool fit_inline;
};

// An orthogonal or ratio-dependent column makes the measured row area available to every
// contribution during the column review.
enum column_review : uint8_t {
    COLUMN_REVIEW_REPLACED_ONLY,
    COLUMN_REVIEW_ROW_AREA,
};

// How far each lane is filled, and where the search for the next one starts.
struct lane_state {
    // Each lane's end past the gap that follows its last item.
    struct i64_list ends;
    size_t cursor;
    // The first and last lines of the items in column lanes, from the container's top.
    struct baselines baselines;
};

// The lanes an item takes and its start in the stacking axis.
struct lane_place {
    size_t lane;
    size_t span;
    bool explicit;
    int64_t stack_pos;
};

// The state of a `GridFrame` whose container is grid lanes.
struct lanes {
    size_t grid_axis;
    struct lane_state state;
    struct layout_unit gap;
    int64_t tolerance;
    struct lane_item_list items;
    struct lane_checkpoint_shared_list checkpoints;
    bool contained;
    // Whether an item's alignment is neither `normal` nor `stretch`. Chromium ignores
    // automatic margins in the stacking axis otherwise.
    bool aligned;
    // Whether an item's alignment or margins can move or stretch it past its place in the
    // stack.
    bool movable;
    // The items to lay out again, larger.
    struct size_list_option stretched;
    // The first and last lines of the items where they end up.
    struct baselines baselines;
    // The arena holds a record of this layout for the next to start from.
    bool recorded;
};

struct tracks_track_list {
    struct tracks_track *at;
    uint32_t count, room;
};

// The initial layout and a patch must agree on which items can be solved without measuring
// intrinsic keywords or reviewing columns.
struct item_solvers {
    bool block;
    bool flex;
    bool leaf;
    // Whether a column can take its size from an item. An item with a ratio then reads its
    // row.
    bool sizes_columns;
    struct style_align_self_bool_pair_x2 default_align;
};

struct lanes_params {
    struct node_key node;
    const struct node_info *info;
    const struct constraint_space *space;
    struct box_geometry geom;
    size_t grid_axis;
    // How many tracks the container's own style lists.
    size_t explicit;
    struct tracks_track_list tracks;
    bool equal_tracks;
    // Whether an item too wide for its lanes would widen them.
    bool automatic_minimum;
    // Whether an `auto-fit` track without an item would collapse.
    bool fit;
    struct layout_unit grid_inner;
    struct lanes_shape shape;
    struct item_solvers solvers;
};

struct solved_child {
    struct fragment_id id;
    struct child_summary child;
    int64_t outer_stack;
    struct layout_point offset;
    // The item's block start, before a relative offset.
    int64_t top;
    uint64_t child_run;
    // Its width is fitted to its content, which its layout does not show.
    bool fitted;
    bool contained;
};

// The items laid out so far, in a layout that starts empty or from a record.
struct lanes_run {
    struct child_list list;
    struct lane_state state;
    struct lane_item_list items;
    struct lane_checkpoint_shared_list checkpoints;
    bool contained;
    struct layout_rect overflow;
    bool proved;
    uint64_t serial;
};

enum layout_grid_phase_kind : uint8_t {
    LAYOUT_GRID_PHASE_INITIALIZE,
    LAYOUT_GRID_PHASE_PREPARE_REPEAT,
    LAYOUT_GRID_PHASE_PLACE,
    LAYOUT_GRID_PHASE_SIZE,
    LAYOUT_GRID_PHASE_PREPARE_ROWS,
    LAYOUT_GRID_PHASE_RECORD_INTRINSIC_ROWS,
    LAYOUT_GRID_PHASE_REVIEW_INLINE,
    LAYOUT_GRID_PHASE_LAYOUT,
    LAYOUT_GRID_PHASE_POSITION,
    LAYOUT_GRID_PHASE_FORWARD,
    LAYOUT_GRID_PHASE_OUT_OF_FLOW,
    LAYOUT_GRID_PHASE_PUBLISH,
    LAYOUT_GRID_PHASE_RELEASE,
};
struct layout_grid_phase {
    enum layout_grid_phase_kind kind;
    union {
        size_t prepare_repeat;
        size_t size;
        size_t prepare_rows;
        size_t record_intrinsic_rows;
        struct {
            size_t first;
            bool second;
        } forward;
    };
};

struct row_measure_spec {
    struct constraint_space space;
    bool exact_only;
    bool fitted_inline;
};

struct row_measured {
    struct fragment_id id;
    struct row_measure_spec spec;
};

struct row_measure_spec_option {
    bool some;
    struct row_measure_spec value;
};

enum contribution_probe_kind : uint8_t {
    CONTRIBUTION_PROBE_COLUMN,
    CONTRIBUTION_PROBE_RATIO_COLUMN,
    CONTRIBUTION_PROBE_ROW,
};
struct contribution_probe {
    enum contribution_probe_kind kind;
    union {
        struct {
            struct ratio_aspect_ratio first;
            struct constraint_space second;
        } ratio_column;
        struct row_measure_spec_option row;
    };
};

struct position_axis {
    struct layout_unit bounds;
    struct layout_unit origin;
    // The space between the positioned grid area and the grid's padding edges.
    struct layout_unit_x2 beyond;
    struct layout_unit_option_x2 inset;
    struct layout_unit_option_x2 margin;
    struct layout_unit static_start;
    struct layout_unit static_size;
    enum style_align_self align;
    bool safe;
    // The alignment as the style gives it.
    struct grid_alignment authored;
    bool start_is_child_end;
    // Whether a scroll container's content is scrolled to past its start edge.
    struct bool_option scrolls;
};

struct position_axis_x2 {
    struct position_axis at[2];
};

struct positioned {
    struct node_key node;
    struct positioned_fit fit;
    struct position_axis_x2 axes;
    struct writing writing;
    struct layout_unit_x2 parent_size;
    struct layout_point parent_offset;
    struct layout_sides physical_margins;
    struct out_of_flow_option inherited;
    // The containing block a static position is resolved in: a forwarded entry's, or the
    // padding box or positioned grid area of this grid.
    struct positioning_container containing;
};

enum layout_grid_pending_kind : uint8_t {
    LAYOUT_GRID_PENDING_CONTAINER_INLINE,
    LAYOUT_GRID_PENDING_CONTRIBUTION,
    LAYOUT_GRID_PENDING_FIT_INLINE,
    LAYOUT_GRID_PENDING_LAYOUT,
    LAYOUT_GRID_PENDING_STRETCH,
    LAYOUT_GRID_PENDING_POSITIONED,
};
struct layout_grid_pending {
    enum layout_grid_pending_kind kind;
    union {
        struct {
            size_t first;
            struct contribution_probe second;
        } contribution;
        struct {
            size_t first;
            struct item_geometry second;
            bool third;
        } fit_inline;
        struct {
            size_t first;
            struct item_geometry second;
        } layout;
        size_t stretch;
        struct positioned positioned;
    };
};

struct grid_baselines {
    struct size_size_pair_layout_unit_pair_option first;
    struct size_size_pair_layout_unit_pair_option last;
    // Distance from a grid line, by axis and alignment edge.
    struct size_i64_map_x2_x2 shared;
};

struct laid_out_item {
    struct fragment_id id;
    struct item_geometry geometry;
};

enum column_input_kind : uint8_t {
    COLUMN_INPUT_CONTENT,
    COLUMN_INPUT_REMEASURE,
    COLUMN_INPUT_ORTHOGONAL,
    COLUMN_INPUT_ROW_FIT,
};
struct column_input {
    enum column_input_kind kind;
    union {
        struct min_max_sizes content;
        // Inline size with a zero column basis for edges, and the row extent recorded
        // while fitting an intrinsic column or row.
        struct {
            struct layout_unit first;
            struct layout_unit_option second;
        } orthogonal;
        // Row extent and fitted inline size from column review.
        struct {
            struct layout_unit row;
            struct layout_unit inline_;
        } row_fit;
    };
};

struct contribution {
    // Sharing edge (true for end) and baseline distances at min-content and max-content.
    struct bool_layout_unit_x2_pair_option baseline;
    bool specified_size;
    bool cap_automatic_minimum;
    struct layout_unit minimum;
    struct layout_unit authored_minimum;
    struct layout_unit explicit_minimum;
    struct layout_unit min_content;
    struct layout_unit max_content;
};

struct bool_contribution_pair {
    bool first;
    struct contribution second;
};

struct bool_contribution_pair_option {
    bool some;
    struct bool_contribution_pair value;
};

struct inline_contribution {
    struct column_input input;
    struct contribution initial;
    struct bool_contribution_pair_option revised;
};

struct layout_grid_pending_option {
    bool some;
    struct layout_grid_pending value;
};

struct box_geometry_option {
    bool some;
    struct box_geometry value;
};

struct placement_item_list {
    struct placement_item *at;
    uint32_t count, room;
};

struct placement_candidate {
    struct i64_x2 start;
    struct i64_x2 cell;
};

enum placement_phase_kind : uint8_t {
    PLACEMENT_PHASE_GATHER,
    PLACEMENT_PHASE_SORT,
    PLACEMENT_PHASE_START,
    PLACEMENT_PHASE_PROBE,
    PLACEMENT_PHASE_MARK,
    PLACEMENT_PHASE_PLACED,
    PLACEMENT_PHASE_CLEAR_OCCUPANCY,
    PLACEMENT_PHASE_DONE,
};
struct placement_phase {
    enum placement_phase_kind kind;
    union {
        size_t gather;
        struct placement_candidate probe;
        struct placement_candidate mark;
    };
};

struct i32_size_pair_placement_item_map {
    struct i32_size_pair_placement_item_map_entry *at;
    uint32_t count, room;
};

struct placement_group {
    struct size_range first;
    struct size_list rest;
};

struct placement_group_x3 {
    struct placement_group at[3];
};

struct placement_occupancy {
    struct i64_x2 origin;
    // Bitset for columns `0..64` relative to `origin[0]`, indexed by `row - origin[1]`.
    struct u64_list narrow;
    // Overflow for columns `>= 64` relative to `origin[0]`.
    struct size_x2_u64_map wide;
};

// CSS Grid placement before track sizing. Keep the tree unchanged until the last step.
struct placement_grid_placement {
    struct placement_item_list items;
    bool has_table_cells;
    bool table;
    // Whether a child is a cell or another part of a table, as in every table of a document.
    bool has_table_parts;
    bool measure_intrinsic_rows;
    struct types_writing_mode_option intrinsic_grid_mode;
    struct node_key_list out_of_flow;
    struct i64_x2 explicit;
    // The last line an item reaches in each axis.
    struct i64_option_x2 last;
    size_t max_tracks;
    struct i64_x2 first;
    struct i64_x2 end;
    struct i64_i64_map_option_x2 coverage;
    struct box_children children;
    struct placement_phase phase;
    struct i32_size_pair_placement_item_map ordered;
    struct placement_item_list order_zero;
    size_t order_zero_cursor;
    struct placement_group_x3 queue;
    size_t group;
    size_t index;
    struct placement_occupancy occupied;
    struct i64_i64_map locked_cursor;
    struct i64_option_i64_x2_pair_i64_x2_map dense_cursor;
    int64_t max_auto_span;
    size_t minor;
    bool dense;
    struct i64_x2 cursor;
    bool lanes;
    // Whether an item's `order` can move it from its place among the children.
    bool reordered;
};

struct placement_grid_placement_option {
    bool some;
    struct placement_grid_placement value;
};

struct repeat_plan {
    size_t index;
    int64_t explicit_size;
    int64_t repeat_size;
    size_t expanded;
};

struct repeat_plan_x2 {
    struct repeat_plan at[2];
};

enum sizing_phase : uint8_t {
    SIZING_PHASE_INITIALIZE,
    SIZING_PHASE_COLLECT,
    SIZING_PHASE_BASELINE_CONTRIBUTIONS,
    SIZING_PHASE_BEGIN_GROUP,
    SIZING_PHASE_INTRINSIC,
    SIZING_PHASE_COMMIT,
    SIZING_PHASE_FIT,
};

struct track_prefix_list {
    struct track_prefix *at;
    uint32_t count, room;
};

struct size_range_contribution_pair_list {
    struct size_range_contribution_pair *at;
    uint32_t count, room;
};

struct bool_size_pair_size_range_contribution_pair_list_pair_list {
    struct bool_size_pair_size_range_contribution_pair_list_pair *at;
    uint32_t count, room;
};

enum intrinsic_stage : uint8_t {
    INTRINSIC_STAGE_MINIMUM,
    INTRINSIC_STAGE_MIN_CONTENT,
    INTRINSIC_STAGE_MAX_CONTENT,
    INTRINSIC_STAGE_MIN_LIMIT,
    INTRINSIC_STAGE_MAX_LIMIT,
};

enum targets : uint8_t {
    TARGETS_AFFECTED,
    TARGETS_PREFERRED,
    TARGETS_BEYOND,
};

enum spread_phase : uint8_t {
    SPREAD_PHASE_SCAN,
    SPREAD_PHASE_PREPARE,
    SPREAD_PHASE_DISTRIBUTE,
};

struct spread {
    size_t first;
    size_t end;
    size_t cursor;
    enum intrinsic_stage stage;
    bool flexible;
    size_t group;
    int64_t space;
    size_t affected;
    __int128 factor_sum;
    __int128 weight;
    __int128 next_weight;
    __int128 prefix;
    int64_t distributed;
    int64_t applied;
    enum targets targets;
    enum spread_phase phase;
};

struct spread_option {
    bool some;
    struct spread value;
};

struct spread_entry_list {
    struct spread_entry *at;
    uint32_t count, room;
};

struct planned_tracks {
    struct i64_list vals;
    struct u32_list stamp;
    struct size_list dirty;
    struct spread_entry_list entries;
    uint32_t gen;
};

enum fit_phase : uint8_t {
    FIT_PHASE_SUMMARIZE,
    FIT_PHASE_MAXIMIZE,
    FIT_PHASE_FLEX,
    FIT_PHASE_INTRINSIC_FLEX,
    FIT_PHASE_EXPAND,
    FIT_PHASE_ALIGN,
};

struct fraction {
    int64_t numerator;
    __int128 denominator;
};

struct fraction_option {
    bool some;
    struct fraction value;
};

struct find_fr {
    struct size_range range;
    size_t index;
    int64_t remaining;
    __int128 weights;
    struct fraction_option fraction;
    bool changed;
};

struct find_fr_option {
    bool some;
    struct find_fr value;
};

struct fr_remainder {
    float value;
};

struct track_fit {
    enum fit_phase phase;
    bool flexible;
    struct size_range_layout_unit_pair_list flex_items;
    struct find_fr_option find_fr;
    struct u32_list nonzero_flex;
    struct fraction fraction;
    struct fr_remainder fr_remainder;
    size_t index;
    struct layout_sum base_sum;
    size_t growth_count;
    size_t next_growth_count;
    size_t auto_count;
    int64_t free;
    int64_t distributed;
    __int128 prefix;
    int64_t grown;
    int64_t offset;
    struct layout_unit gap;
    struct layout_unit_option basis;
    struct layout_unit min;
    struct layout_unit max;
    bool min_content;
    enum content_align align;
    bool ratio_minimum;
    struct bool_x2 intrinsic_bounds;
    size_t active_count;
    size_t leading_collapsed;
    struct layout_unit inner;
};

struct axis_sizing {
    enum sizing_phase phase;
    int64_t first;
    size_t count;
    struct tracks_track_list tracks;
    uint8_t track_flags;
    struct track_prefix_list counts;
    struct size_range_contribution_pair_list single_nonflex;
    struct size_range_contribution_pair_list single_flex;
    struct bool_size_pair_size_range_contribution_pair_list_pair_list span_groups;
    bool groups_sorted;
    struct u32_list single_nonflex_slot;
    struct u32_list single_flex_slot;
    struct u32_list single_flex_item_slot;
    bool has_spanning_flex;
    struct size_range_contribution_pair_list baselines;
    struct layout_unit_x2_list baseline_groups;
    // By track and edge, whether an item that sizes tracks shares a baseline there.
    struct bool_x2_list_option sized_baselines;
    struct bool_size_pair group_key;
    size_t group_serial;
    struct size_range_contribution_pair_list group;
    size_t group_index;
    enum intrinsic_stage intrinsic_stage;
    struct spread_option spread;
    struct planned_tracks planned;
    size_t index;
    struct i64_range_option fit_range;
    int64_t covered;
    bool cyclic_percentages;
    bool used_by_columns;
    struct table_tracks *table;
    struct track_fit fit;
};

struct axis_sizing_option {
    bool some;
    struct axis_sizing value;
};

struct axis_sizing_option_x2 {
    struct axis_sizing_option at[2];
};

struct size_inline_contribution_pair_list {
    struct size_inline_contribution_pair *at;
    uint32_t count, room;
};

struct column_review_option {
    bool some;
    enum column_review value;
};

struct child_fragments {
    struct fragment_arena_option arena;
    struct fragment_id_list retained;
    struct fragment_id_option root;
};

struct laid_out_item_list {
    struct laid_out_item *at;
    uint32_t count, room;
};

struct row_measured_option_list {
    struct row_measured_option *at;
    uint32_t count, room;
};

struct grid_frame {
    struct box_children (*children_of)(struct node_key);
    struct question_kind kind;
    struct layout_grid_phase phase;
    struct layout_grid_pending_option pending;
    struct box_geometry_option geometry;
    struct placement_grid_placement_option placement;
    struct repeat_plan_x2 repeats;
    struct axis_sizing_option_x2 axes;
    struct layout_unit_option intrinsic_min;
    struct size_inline_contribution_pair_list inline_contributions;
    size_t inline_cursor;
    struct column_review_option column_review;
    bool reviewed_columns;
    bool repeat_columns;
    bool repeated_for_intrinsic;
    size_t index;
    struct child_fragments refs;
    struct laid_out_item_list laid_out;
    size_t laid_out_held_from;
    struct row_measured_option_list row_measured;
    struct child_list children;
    struct out_of_flow_list out_of_flow;
    struct out_of_flow_list positioned;
    struct grid_baselines baselines;
    struct layout_rect overflow;
    struct scroll_content_option scroll_content;
    bool measured_block;
    struct lanes *lanes;
};

struct placement_item {
    struct node_key node;
    struct i64_option_x2 definite;
    struct i64_x2 start;
    struct i64_x2 span;
};

struct prebuilts_guard {
    const struct fragment_arena *arena;
    /* length N */ void *slots;
};

struct item_cell {
    uint16_t row_start;
    uint16_t row_end;
    uint8_t col_start;
    uint8_t col_end;
};

// A changed item with its final size and place. `in_slot` tells that the previous grid already
// had its fragment.
struct patched_item {
    struct fragment_id id;
    struct child_summary child;
    struct layout_point offset;
    uint64_t run;
    bool in_slot;
    bool fitted;
};

struct item_cell_list {
    struct item_cell *at;
    uint32_t count, room;
};

struct patch_env {
    const struct step_context *ctx;
    const struct constraint_space *sp;
    const struct node_info *info;
    const struct style_box_style *s;
    const struct box_geometry *geom;
    struct tracks_track_list cols;
    const struct calc_table *calc;
    struct fragment_id pf;
    struct item_solvers solvers;
    struct u64_option prev_serial;
    struct node_key_list kids;
    struct item_cell_list cells;
    struct size_list dirty;
    struct bool_bool_pair_list dirty_flags;
    size_t max_row;
    size_t last_item;
    struct layout_unit row_gap;
    struct layout_size old_size;
    struct baselines old_bl;
    enum height_proof old_proof;
    bool relaxed_block_fixed;
    struct layout_unit_option required_fixed_h;
};

enum item_nat_kind : uint8_t {
    ITEM_NAT_UNMEASURED,
    ITEM_NAT_CHILDLESS,
    ITEM_NAT_CONTAINER,
};
struct item_nat {
    enum item_nat_kind kind;
    union {
        struct {
            struct layout_sides padding;
            struct layout_unit_option baseline;
            struct layout_unit_definite_pair_option fixed_x;
            bool fitted;
        } childless;
        struct {
            struct layout_rect overflow;
            struct baselines baselines;
            struct layout_unit_definite_pair_option probe_fixed_x;
        } container;
    };
};

struct placed_grid_item {
    struct node_key node;
    uint16_t row;
    uint8_t col_start;
    uint8_t col_end;
    // Per axis, with whether it is `safe`.
    struct style_align_self_bool_pair_x2 align;
    bool has_kids;
    bool is_leaf;
    bool obs_reused_prev;
    enum height_proof nat_proof;
    struct layout_unit_x2 nat_size;
    struct item_nat nat;
    uint64_t obs_serial;
    // What an automatic column read of the item, and the `enough` it asked with.
    struct min_max_sizes_layout_unit_pair_option widths;
};

// Releases any speculatively built child container fragments if the fast path bails out.
struct layout_grid_support_prebuilt_guard {
    const struct fragment_arena *arena;
    struct fragment_id_option_list *ids;
};

// Gives the items of a grid in row flow their cells, while that takes no search for free ones
// (CSS Grid 2 §8.5): either no item names its row, or each names its row and its columns.
struct placer {
    struct i64_x2 explicit;
    int64_t columns;
    size_t items;
    bool dense;
    struct bool_option names_rows;
    int64_t row;
    int64_t column;
};

enum sizing_progress_kind : uint8_t {
    SIZING_PROGRESS_REFUSED,
    SIZING_PROGRESS_CONTINUE,
    SIZING_PROGRESS_INITIALIZED,
    SIZING_PROGRESS_COLLECT,
    SIZING_PROGRESS_DONE,
};
struct sizing_progress {
    enum sizing_progress_kind kind;
    union {
        struct layout_refusal refused;
        size_t collect;
    };
};

enum contribution_need : uint8_t {
    CONTRIBUTION_NEED_NONE,
    CONTRIBUTION_NEED_MIN_ONLY,
    CONTRIBUTION_NEED_FULL,
};

struct track_prefix {
    uint32_t intrinsic;
    uint32_t full_content;
    uint32_t flexible;
    uint32_t auto_min;
    uint32_t unfixed_max;
    int64_t fixed_max;
};

// The grid slots a table part covers. No columns means every column.
struct table_area {
    uint32_t row;
    uint32_t rows;
    uint32_t column;
    uint32_t columns;
};

// A cell that reaches rows below its own.
struct downward {
    uint32_t start;
    uint32_t end;
    uint32_t end_row;
};

struct downward_list {
    struct downward *at;
    uint32_t count, room;
};

// Assigns slots to the cells of one row group, in document order (HTML §4.9.12.1). A cell skips
// the slots that cells of earlier rows reach into.
struct table_group {
    uint32_t first_row;
    uint32_t rows;
    // The rows started so far.
    uint32_t started;
    uint32_t column;
    size_t cursor;
    // Sorted by start, without cells that another one covers.
    struct downward_list downward;
    // The current row's own, which only later rows skip.
    struct downward_list next;
    uint32_t first_end;
};

struct table_columns_column_list {
    struct table_columns_column *at;
    uint32_t count, room;
};

struct size_range_cell_widths_pair_list {
    struct size_range_cell_widths_pair *at;
    uint32_t count, room;
};

struct table_columns {
    struct table_columns_column_list columns;
    // Cells over several columns.
    struct size_range_cell_widths_pair_list wide;
    // The first of `wide` still to apply. None have been before they are sorted.
    struct size_option next;
    // The least width of all columns, from the captions.
    struct layout_unit floor;
    // Whether the percentages can widen the table.
    bool shares;
};

struct table_rows_row_list {
    struct table_rows_row *at;
    uint32_t count, room;
};

struct table_rows_group_list {
    struct table_rows_group *at;
    uint32_t count, room;
};

struct table_rows {
    struct table_rows_row_list rows;
    struct i64_list heights;
    struct table_rows_group_list groups;
    // Cells over several rows and their heights.
    struct size_range_i64_pair_list wide;
    // The first of `wide` still to apply. None have been before they are sorted.
    struct size_option next;
    // The heights of the cells before they fill their rows, in a table with a height.
    struct node_key_layout_unit_map contents;
    // Whether the captions are part of the height to share out.
    bool captions_inside;
};

enum table_tracks_kind : uint8_t {
    TABLE_TRACKS_COLUMNS,
    TABLE_TRACKS_ROWS,
};
// The rules for a table's tracks, in place of the grid's (CSS Tables 3 §3.8–3.10).
struct table_tracks {
    enum table_tracks_kind kind;
    union {
        struct table_columns columns;
        struct table_rows rows;
    };
};

struct cell_widths {
    int64_t min;
    int64_t max;
    struct i64_option share;
    // Whether the cell has a width that is not a percentage.
    bool sized;
};

enum table_columns_class : uint8_t {
    TABLE_COLUMNS_CLASS_PERCENTAGE,
    TABLE_COLUMNS_CLASS_SIZED,
    TABLE_COLUMNS_CLASS_AUTOMATIC,
};

struct table_columns_column {
    int64_t min;
    int64_t max;
    struct i64_option share;
    bool sized;
    // A column that no cell starts in merges into the one before it.
    bool starts;
};

struct table_rows_row {
    struct i64_option share;
    // Whether the row or a cell in it has a height that is not a percentage.
    bool sized;
    // Whether a cell over several rows starts here.
    bool starts_wide;
    bool caption;
};

struct table_rows_group {
    struct size_range rows;
    enum box_part part;
    struct i64_option share;
    bool sized;
    int64_t height;
};

enum tracks_breadth_kind : uint8_t {
    TRACKS_BREADTH_FIXED,
    TRACKS_BREADTH_AUTO,
    TRACKS_BREADTH_MIN_CONTENT,
    TRACKS_BREADTH_MAX_CONTENT,
    TRACKS_BREADTH_FIT,
    TRACKS_BREADTH_FLEX,
};
struct tracks_breadth {
    enum tracks_breadth_kind kind;
    union {
        struct layout_unit fixed;
        struct layout_unit fit;
        uint64_t flex;
    };
};

struct tracks_track {
    struct tracks_breadth min;
    struct tracks_breadth max;
    struct layout_unit base;
    struct layout_unit_option limit;
    int64_t start;
    bool collapsed;
    bool fr_frozen;
    uint32_t growing_limit_group;
};

struct spread_entry {
    struct layout_unit size;
    struct layout_unit cap;
    struct layout_unit beyond;
    __int128 weight;
    int64_t room;
    int64_t increase;
    bool affected;
    bool preferred;
};

struct i32_size_pair_placement_item_pair_list {
    struct i32_size_pair_placement_item_pair *at;
    uint32_t count, room;
};

struct i32_size_pair_placement_item_pair {
    struct i32_size_pair first;
    struct placement_item second;
};

struct tracks_track_list_layout_unit_layout_unit_triple {
    struct tracks_track_list first;
    struct layout_unit second;
    struct layout_unit third;
};

struct tracks_track_list_layout_unit_layout_unit_triple_option {
    bool some;
    struct tracks_track_list_layout_unit_layout_unit_triple value;
};

struct solved_child_option {
    bool some;
    struct solved_child value;
};

struct box_geometry_ref_style_box_style_ref_pair {
    const struct box_geometry *first;
    const struct style_box_style *second;
};

struct tracks_track_option {
    bool some;
    struct tracks_track value;
};

struct size_range_contribution_pair {
    struct size_range first;
    struct contribution second;
};

struct bool_size_pair_size_range_contribution_pair_list_pair {
    struct bool_size_pair first;
    struct size_range_contribution_pair_list second;
};

struct size_range_cell_widths_pair {
    struct size_range first;
    struct cell_widths second;
};

struct size_inline_contribution_pair {
    size_t first;
    struct inline_contribution second;
};

struct row_measured_option {
    bool some;
    struct row_measured value;
};

struct item_geometry_option {
    bool some;
    struct item_geometry value;
};

struct lane_place_option {
    bool some;
    struct lane_place value;
};

struct intrinsic_stage_option {
    bool some;
    enum intrinsic_stage value;
};

struct patched_item_option {
    bool some;
    struct patched_item value;
};

struct targets_option {
    bool some;
    enum targets value;
};

struct tracks_track_bool_pair {
    struct tracks_track first;
    bool second;
};

struct contribution_probe_question_kind_pair {
    struct contribution_probe first;
    struct question_kind second;
};

struct lanes_run_option {
    bool some;
    struct lanes_run value;
};

struct node_key_lane_place_pair {
    struct node_key first;
    struct lane_place second;
};

struct i32_size_pair_placement_item_map_entry {
    struct i32_size_pair key;
    struct placement_item value;
};

#include "support.h"

// ---- layout/api/src/fragment.rs ----------------------------------------------------------------

// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_i32_size_pair_placement_item_pair(const struct fragment_arena *self, struct i32_size_pair_placement_item_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_i32_size_pair_placement_item_pair(struct i32_size_pair_placement_item_pair_list values);
// ---- layout/grid/src/contribution.rs -----------------------------------------------------------

const struct inline_contribution *grid_frame_next_column(struct grid_frame *self, size_t index);
bool grid_frame_collect(struct grid_frame *self, const struct step_context *ctx, size_t axis, size_t index, struct frame_step_option *out, enum unit_diagnostic *error);
// Items stacked in lanes read percentages from the container and do not stretch.
bool grid_frame_stacks_items(const struct grid_frame *self);
// The height of an item's grid area, where it is known before the rows are sized.
struct layout_unit_option grid_frame_known_area_height(const struct grid_frame *self, struct placement_item item);
// Whether an item's rows have one size whatever is in them.
bool grid_frame_has_fixed_rows(const struct grid_frame *self, struct placement_item item);
bool grid_frame_measure_column(struct grid_frame *self, const struct step_context *ctx, size_t index, struct frame_step *out, enum unit_diagnostic *error);
// Whether the item's column reads only the item's max-content width, and neither a baseline nor
// its min-content width decides that.
bool grid_frame_reads_max_content_alone(const struct grid_frame *self, const struct step_context *ctx, struct placement_item item);
bool grid_frame_advance_contribution(struct grid_frame *self, const struct step_context *ctx, size_t index, struct contribution_probe probe, struct frame_answer answer, struct frame_step_option *out, enum unit_diagnostic *error);
// Add an item's contribution to the tracks by the rules of a grid or a table.
bool grid_frame_contribute_to(struct grid_frame *self, const struct step_context *ctx, size_t axis, struct placement_item item, struct contribution contribution, enum unit_diagnostic *error);
void grid_frame_revise_column(struct grid_frame *self, struct placement_item item, struct contribution contribution, bool reads_row, bool stretches);
// ---- layout/grid/src/geometry.rs ---------------------------------------------------------------

struct layout_unit_x2_x2 geometry_logical_sides(struct writing writing, struct layout_sides s);
struct layout_unit_option_x2_x2 geometry_logical_edges_layout_unit_option(struct writing writing, struct layout_unit_option_x4 edges);
struct length_value_x2_x2 geometry_logical_edges_length_value(struct writing writing, struct length_value_x4 edges);
struct layout_unit_x2_x2 geometry_logical_edges_layout_unit(struct writing writing, struct layout_unit_x4 edges);
struct layout_point geometry_physical_offset(struct writing writing, struct layout_unit_x2 parent, struct layout_unit_x2 child, struct i64_x2 arg3);
struct layout_rect geometry_union(struct layout_rect a, struct layout_rect b, struct layout_point offset);
// A percentage of an indefinite size counts as zero in a gap, also inside `calc()` (CSS Align 3
// §8.3).
bool layout_grid_geometry_used_gap(struct length_value gap, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error);
struct bool_x2 geometry_intrinsic_row_bounds(const struct style_box_style *style, const struct question_kind *kind);
// Whether a flex column of automatic height gives the grid an `inner` height below the `rows`.
// They are then sized in that height, but keep their sizes at the grid's own maximum height, as
// in the pinned browser, unless they are `refitted` to a new width.
bool box_geometry_shrinks_rows(const struct box_geometry *self, struct layout_unit inner, int64_t rows, bool refitted);
// Whether nothing keeps the block size below the content's.
bool box_geometry_block_holds_content(const struct box_geometry *self);
// The content size of an axis, where a percentage of an item can resolve against it.
struct layout_unit_option box_geometry_definite(const struct box_geometry *self, size_t axis);
struct inline_transfer_option box_geometry_inline_transfer(const struct box_geometry *self, const struct style_box_style *style);
bool box_geometry_intrinsic_widths(const struct box_geometry *self, const struct style_box_style *style, const struct intrinsic_input *input, struct min_max_sizes raw, const struct calc_table *calc, struct min_max_sizes *out, enum unit_diagnostic *error);
bool box_geometry_new(const struct style_box_style *style, const struct question_kind *kind, const struct calc_table *calc, struct box_geometry *out, enum unit_diagnostic *error);
// Whether the grid is laid out the same once its content height `inner` is given. At its maximum
// the rows would share that height, and lanes align in it at their minimum too.
enum height_proof box_geometry_height_proof(const struct box_geometry *self, struct layout_unit inner, bool measured, bool lanes);
struct layout_unit box_geometry_clamp(const struct box_geometry *self, size_t axis, struct layout_unit value);
struct layout_unit_option box_geometry_transfer(const struct box_geometry *self, size_t to, struct layout_unit from);
// A known inline size constrains the row count before placement. An automatic inline size can
// first become known after sizing columns.
void box_geometry_fit_ratio_block(struct box_geometry *self, const struct style_box_style *style, const struct constraint_space *space, struct layout_unit inline_, bool definite);
bool geometry_depends_on_area(struct length_value value, const struct calc_table *calc);
struct style_align_self_bool_pair_x2 geometry_default_item_alignment(const struct style_box_style *parent);
struct style_align_self_bool_pair geometry_item_alignment(const struct style_box_style *parent, const struct style_box_style *child, size_t axis);
bool geometry_prefers_intrinsic_endpoint(struct length_value size);
// Use a definite row maximum for the first transfer and the allocated row for review. Both passes
// defer the column percentage basis.
bool geometry_ratio_column_sizes(const struct style_box_style *style, struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges, struct min_max_sizes content, const struct item_geometry *area, const struct calc_table *calc, struct min_max_sizes *out, enum unit_diagnostic *error);
bool geometry_fitted_inline_size(const struct constraint_space *space, const struct style_box_style *style, struct layout_unit edges, struct min_max_sizes sizes, struct layout_unit_option offer, struct layout_unit fallback, const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error);
bool geometry_orthogonal_fit_reads_edges(const struct style_box_style *style, const struct calc_table *calc);
bool geometry_has_inline_sizes(const struct style_box_style *style);
bool geometry_orthogonal_stretch(const struct style_box_style *child, enum style_align_self align, struct layout_unit_option_x2 margin);
bool item_geometry_new(struct box_geometry_ref_style_box_style_ref_pair parent, struct style_box_style_ref_bool_pair item, struct i64_layout_unit_pair_x2 area, bool measure, const struct calc_table *calc, struct item_geometry *out, enum unit_diagnostic *error);
// `block_basis` is what percentages in the block axis resolve against.
bool item_geometry_with_block_basis(struct box_geometry_ref_style_box_style_ref_pair parent, struct style_box_style_ref_bool_pair item, struct i64_layout_unit_pair_x2 area, bool measure, struct layout_unit_option block_basis, const struct calc_table *calc, struct item_geometry *out, enum unit_diagnostic *error);
bool item_geometry_keep_review_fit(struct item_geometry *self, const struct style_box_style *child, struct layout_unit inline_, const struct calc_table *calc, enum unit_diagnostic *error);
bool item_geometry_inline_transfer(const struct item_geometry *self, const struct style_box_style *style, struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges, size_t block_axis, const struct calc_table *calc, struct inline_transfer *out, enum unit_diagnostic *error);
// The ratio supplies both intrinsic sizes at a definite block size. An automatic minimum can
// still require the child's min-content size.
bool item_geometry_resolve_inline_fit(struct item_geometry *self, const struct style_box_style *style, struct writing parent, struct min_max_sizes_option sizes, const struct calc_table *calc, enum unit_diagnostic *error);
// A ratio transfers the fitted inline size. Other boxes resolve content limits while laying out
// their own children.
bool item_geometry_fit_block(struct item_geometry *self, const struct style_box_style *style, const struct calc_table *calc, enum unit_diagnostic *error);
struct bool_option item_geometry_baseline_preference(const struct item_geometry *self, size_t axis);
// Distance from the item's start edge and whether it shares a baseline at the end line of its
// span (CSS Align 3 §9).
struct layout_unit_bool_pair_option item_geometry_baseline(const struct item_geometry *self, const struct box_geometry *parent, size_t axis, struct layout_unit size, struct baselines lines);
int64_t item_geometry_offset(const struct item_geometry *self, size_t axis, struct layout_unit child_size);
int64_t geometry_axis_offset(enum style_align_self align, bool safe, struct layout_unit_option_x2 margin, int64_t origin, struct layout_unit area_size, struct layout_unit child_size);
bool geometry_ratio_column_inline(const struct style_box_style *style, const struct constraint_space *space, struct min_max_sizes sizes, struct layout_unit_x2 edges, const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error);
// The parent fits the inline preference and bounds. Intrinsic content still needs the containing
// inline size for padding on either writing axis.
struct intrinsic_input geometry_inline_content(const struct constraint_space *space, struct epoch epoch);
// The content sizes that give an item its fit-content inline size.
struct intrinsic_input geometry_fit_content_input(const struct constraint_space *space, const struct style_box_style *style, struct epoch epoch);
struct intrinsic_input_option grid_frame_container_probe(const struct grid_frame *self, const struct step_context *ctx);
// Fit the grid itself before expanding auto-repeat or sizing tracks. An intrinsic minimum can
// exceed a numeric or stretched maximum.
bool grid_frame_fit_container(struct grid_frame *self, const struct step_context *ctx, struct min_max_sizes sizes, enum unit_diagnostic *error);
bool grid_frame_item_geometry(const struct grid_frame *self, const struct step_context *ctx, struct placement_item item, struct size_option sizing_axis, struct item_geometry *out, enum unit_diagnostic *error);
// CSS Grid 2 §11.5 excludes a synthesized baseline if the border box depends on a track it would
// grow.
bool grid_frame_excludes_baseline(const struct grid_frame *self, const struct style_box_style *style, struct size_x2 arg2, struct size_range tracks, struct baselines lines, bool last, const struct calc_table *calc);
// Whether an item that sizes no track shares a baseline with one that does, which moves with it
// (CSS Grid 2 §12.5).
bool grid_frame_moves_baseline(struct grid_frame *self, const struct step_context *ctx, struct placement_item item, size_t axis);
bool grid_frame_layout_geometry(struct grid_frame *self, const struct step_context *ctx, struct placement_item item, size_t index, struct item_geometry *out, enum unit_diagnostic *error);
bool grid_frame_orthogonal_column(const struct grid_frame *self, const struct step_context *ctx, struct placement_item item, struct contribution_probe_question_kind_pair *out, enum unit_diagnostic *error);
bool grid_frame_column_uses_content(const struct grid_frame *self, struct placement_item item);
struct column_input grid_frame_review_row_fit(const struct grid_frame *self, struct placement_item item, struct layout_unit initial, struct layout_unit_option intrinsic_row, struct layout_unit inline_);
bool grid_frame_review_ratio_column(struct grid_frame *self, const struct step_context *ctx, struct placement_item item, struct min_max_sizes content, enum unit_diagnostic *error);
bool grid_frame_orthogonal_row_content(const struct grid_frame *self, const struct step_context *ctx, struct placement_item item, struct layout_unit_x2 edges, struct min_max_sizes content, struct min_max_sizes *out, enum unit_diagnostic *error);
bool geometry_block_reads_percentage(const struct style_box_style *style, const struct calc_table *calc);
// Whether a descendant can make the item's width depend on its height, as one with a ratio or a
// column that wraps does. In a block, only a child that asks for that height reads it.
bool geometry_holds_row_dependent(const struct step_context *ctx, struct placement_item item);
// Whether an item's height, and with it a width its ratio gives, depends on its rows.
bool geometry_block_reads_row(const struct style_box_style *grid, const struct style_box_style *style, const struct calc_table *calc);
bool geometry_row_dependent_ratio(const struct style_box_style *style, const struct calc_table *calc, struct ratio_aspect_ratio_option *out, enum unit_diagnostic *error);
// ---- layout/grid/src/lanes.rs ------------------------------------------------------------------

extern const struct layout_unit LANES_ZERO;
// The axis with the tracks: rows if only `grid-template-rows` gives any, and columns otherwise.
size_t lanes_grid_axis_for(const struct style_box_style *s);
// The gap between stacked items and the distance by which a lane may be further along than the
// shortest and still take the next item (`flow-tolerance`).
bool lanes_stacking(const struct style_box_style *s, const struct style_text_style *text, size_t stack, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_i64_pair *out, enum unit_diagnostic *error);
struct lanes_shape lanes_shape(const struct box_geometry *geometry, const struct style_box_style *style, size_t grid_axis, struct layout_unit_x2 arg3, int64_t tolerance);
struct i64_layout_unit_bool_triple_list lanes_track_records(struct tracks_track_list tracks);
struct lane_item_record lane_place_record(struct lane_place self, int64_t outer_stack);
struct lane_state lane_state_empty(size_t lanes);
// The first lane from the cursor on that is within the tolerance of the shortest (CSS Grid 3
// §4.1).
struct lane_place lane_state_pick(const struct lane_state *self, struct size_option explicit, size_t span, int64_t tolerance);
// Negative margins can take the gap after the item, but not move its lanes back.
void lane_state_place(struct lane_state *self, struct lane_place at, int64_t outer_stack, struct layout_unit gap);
void lane_state_include_lines(struct lane_state *self, struct baselines lines, int64_t top);
// The end of the longest lane, past the gap after its last item.
int64_t lane_state_end(const struct lane_state *self);
// The automatic extent of the stacked items, which is negative when the last one's margins take
// more than the gap after it.
struct layout_unit lane_state_content(const struct lane_state *self, struct layout_unit gap);
struct lane_checkpoint *lane_state_checkpoint(const struct lane_state *self, size_t item_idx);
struct lane_state lane_state_resume(const struct lane_checkpoint *checkpoint);
bool lane_state_is_at(const struct lane_state *self, const struct lane_checkpoint *checkpoint);
// Column lanes align by their highest first line and lowest last one, in any lane. An item
// without a line adds none.
void lanes_include_lines(struct baselines *own, struct baselines lines, int64_t top);
// The geometry of an item at `stack_pos` in lanes with this start and size. Percentages in the
// stacking axis resolve against the container (CSS Grid 3 §4.4).
bool lanes_item_geometry(struct box_geometry_ref_style_box_style_ref_pair arg0, struct style_box_style_ref_bool_pair item, size_t grid_axis, struct i64_layout_unit_pair arg3, int64_t stack_pos, const struct calc_table *calc, struct item_geometry *out, enum unit_diagnostic *error);
// Whether an item adds nothing to the overflow of column lanes this wide, wherever in them its
// lane puts it.
bool lanes_stays_inside(struct layout_size size, struct layout_rect overflow, struct layout_point offset, struct layout_point relative, struct layout_unit_option_x2 margin, struct layout_unit width);
struct lanes lanes_new(size_t grid_axis);
// The first and last lines of column lanes. Row lanes align by their items' rows.
struct baselines_option lanes_baselines(const struct lanes *self);
// The axis grid lanes stack in.
struct size_option grid_frame_stack_axis(const struct grid_frame *self);
// Empties the lanes to stack the items. Row lanes without a width size their rows, stack the
// widths that the items have in them, and then size the rows again for the sum.
bool grid_frame_start_stack(struct grid_frame *self, const struct step_context *ctx, enum unit_diagnostic *error);
// The tracks that size with the item: its own, or all of them if the lanes choose.
struct size_range grid_frame_sizing_range(const struct grid_frame *self, struct placement_item item, size_t axis);
// An item contributes to the tracks everywhere the lanes could put it (CSS Grid 3 §3.4). Along
// the stacking axis it takes its place among the others' max-content sizes.
void grid_frame_contribute(struct grid_frame *self, size_t axis, struct placement_item item, struct size_range span, struct contribution contribution);
// Fits the stacking axis to what the lanes hold.
void grid_frame_fit_stack(struct grid_frame *self);
// Once the items are all in their lanes, fits the container to them and gives each the space
// before the next in its lanes to align in. Asks for the items that stretch in theirs, and
// returns `None` when none is left.
bool grid_frame_align_stack(struct grid_frame *self, const struct step_context *ctx, struct frame_step_option *out, enum unit_diagnostic *error);
// Moves the next item to the lanes that take it.
struct lane_place grid_frame_choose_lanes(struct grid_frame *self, size_t index);
// The geometry of the next item in its lanes.
bool grid_frame_lanes_geometry(struct grid_frame *self, const struct step_context *ctx, size_t index, struct item_geometry *out, enum unit_diagnostic *error);
// Fills the item's lanes up to its end, and makes its margin box its area in the stacking axis.
void grid_frame_stack_item(struct grid_frame *self, const struct step_context *ctx, size_t index, struct item_geometry *geometry, struct fragment_id id);
void grid_frame_note_placed(struct grid_frame *self, size_t index, struct layout_size size, struct layout_rect overflow, struct layout_point offset, struct layout_point relative);
// Counts the lines of an item where the lanes placed it, before it aligns in the space it has
// there.
void grid_frame_note_lines(struct grid_frame *self, const struct step_context *ctx, size_t index, struct baselines lines);
// Keeps what an edit needs to start from this layout (LLP 1186).
void grid_frame_record_lanes(struct grid_frame *self, const struct step_context *ctx, struct fragment_id fragment);
// ---- layout/grid/src/lanes/incremental.rs ------------------------------------------------------

enum : size_t { MAX_FAST_LANES = 64 };
// The lane an item names, if any, and how many it spans. `None` if it reaches past the tracks,
// which adds some.
struct size_option_size_pair_option lanes_params_lanes(const struct lanes_params *self, const struct style_box_style *cs);
struct i64_layout_unit_pair lanes_params_area(const struct lanes_params *self, size_t lane, size_t span);
// Whether the item leaves the tracks as they are, wherever the lanes could put it.
bool lanes_params_fits(const struct lanes_params *self, struct node_key node, struct lane_place at, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct lane_place_option lanes_params_pick(const struct lanes_params *self, const struct lane_state *lanes, const struct style_box_style *cs);
// The tracks of `grid_axis` where the container's size alone gives them theirs, unless an item's
// automatic minimum is larger.
struct tracks_track_list_layout_unit_layout_unit_triple_option incremental_definite_tracks(const struct style_box_style *s, const struct box_geometry *geom, size_t grid_axis, const struct repeat_plan *repeat, const struct calc_table *calc);
bool incremental_record_matches(const struct lanes_record *rec, struct fragment_id pf, const struct lanes_params *p, const struct fragment_arena *arena);
struct solved_child_option incremental_solve_lanes_child(const struct lanes_params *p, struct node_key ch, struct lane_place at, struct fragment_id_option child_prev, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
// The items of the previous fragment `pf`, with the lanes as they end.
struct lanes_run_option lanes_run_resume(const struct lanes_params *p, struct fragment_id pf, const struct lanes_record *rec, const struct step_context *ctx, struct cold_context *cold);
// Counts an item just laid out, whose fragment the caller lists.
struct placed_child lanes_run_include(struct lanes_run *self, const struct lanes_params *p, struct node_key_lane_place_pair arg2, const struct solved_child *solved, const struct step_context *ctx, struct cold_context *cold);
// Lays out the items from `first` on after those it has.
bool lanes_run_extend(struct lanes_run *self, const struct lanes_params *p, size_t first, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct fragment_id lanes_run_finish(struct lanes_run self, const struct lanes_params *p, const struct step_context *ctx, struct cold_context *cold);
// The cold path of a grid-lanes container. The caller has admitted its question.
struct frame_answer_layout_refusal_result_option incremental_try_answer_cold_grid_lanes(const struct question_kind *kind, const struct constraint_space *sp, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
// ---- layout/grid/src/lib.rs --------------------------------------------------------------------

void layout_grid_register_grid(struct solver_registry *registry);
void layout_grid_register_measured_grid(struct solver_registry *registry);
void row_measured_retire(struct row_measured_option_list *rows, const struct fragment_arena *arena);
struct size_size_pair layout_grid_sharing_edge(struct size_range span, bool end);
void grid_frame_drop(struct grid_frame *self);
struct grid_frame grid_frame_new(const struct question_kind *kind);
struct grid_frame grid_frame_with_children(const struct question_kind *kind, struct box_children (*children_of)(struct node_key));
void grid_frame_start_layout(struct grid_frame *self);
bool grid_frame_initialize(struct grid_frame *self, const struct step_context *ctx, struct layout_refusal *error);
bool grid_frame_prepare_repeat(struct grid_frame *self, const struct step_context *ctx, size_t axis, struct layout_refusal *error);
bool grid_frame_start_axis(struct grid_frame *self, const struct step_context *ctx, size_t axis, struct layout_unit_option retry, enum unit_diagnostic *error);
struct placement_item grid_frame_item(const struct grid_frame *self, size_t index);
struct size_range grid_frame_range(const struct grid_frame *self, struct placement_item item, size_t axis);
bool grid_frame_allows_baseline_sharing(const struct grid_frame *self, size_t axis, enum style_display display);
struct frame_step grid_frame_child_question(const struct step_context *ctx, struct node_key node, struct question_kind kind);
bool grid_frame_ask_in_flow(struct grid_frame *self, const struct step_context *ctx, size_t index, struct item_geometry geometry, bool measure, bool fitted_inline, struct frame_step *out, enum unit_diagnostic *error);
bool grid_frame_intrinsic_answer(struct grid_frame *self, const struct step_context *ctx, struct frame_answer_option *out, enum unit_diagnostic *error);
bool grid_frame_finish_axis(struct grid_frame *self, const struct step_context *ctx, size_t axis, struct frame_answer_option *out, enum unit_diagnostic *error);
bool grid_frame_try_reuse_row_measured(const struct grid_frame *self, const struct step_context *ctx, const struct row_measured *saved, const struct item_geometry *layout_geo);
struct layout_unit_x2 grid_frame_logical_size(const struct grid_frame *self);
bool grid_frame_advance(struct grid_frame *self, struct step_context *ctx, struct job_budget *budget, struct frame_step *out, struct layout_refusal *error);
bool grid_frame_prepare_for_pool(struct grid_frame *self);
bool grid_frame_recycle(struct grid_frame *self, struct node_key _node, const struct question_kind *kind);
bool grid_frame_allows_cold_inline_dispatch(const struct grid_frame *self);
struct frame_answer_layout_refusal_result_option grid_frame_try_answer_inline(const struct grid_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
struct frame_answer_layout_refusal_result_option grid_frame_try_answer_cold_inline(const struct grid_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
void grid_frame_finished_children(const struct grid_frame *self, struct completed_children kept);
struct frame_step grid_frame_step(struct grid_frame *self, struct step_context *ctx, struct job_budget *budget);
// ---- layout/grid/src/oof.rs --------------------------------------------------------------------

// The shared baselines of the first and last rows, or an item's where none is shared and in
// lanes.
struct baselines grid_baselines_export(const struct grid_baselines *self, const struct axis_sizing *rows, struct layout_unit start, bool lanes);
bool grid_frame_position_next(struct grid_frame *self, const struct step_context *ctx, struct frame_step_option *out, enum unit_diagnostic *error);
struct frame_step grid_frame_ask_positioned(struct grid_frame *self, const struct step_context *ctx, struct positioned position);
bool grid_frame_place_child(struct grid_frame *self, const struct step_context *ctx, size_t index, enum unit_diagnostic *error);
void grid_frame_place_fragment(struct grid_frame *self, const struct step_context *ctx, struct placed_child placed, struct layout_rect overflow, bool has_oof, bool in_flow);
struct frame_step grid_frame_finish_layout(struct grid_frame *self);
void grid_frame_publish(struct grid_frame *self, const struct step_context *ctx);
// ---- layout/grid/src/placement.rs --------------------------------------------------------------

enum : size_t { PLACEMENT_MAX_GRID_TRACKS = 4096 };
struct layout_refusal placement_track_limit_for(size_t max);
struct layout_refusal placement_track_limit(void);
bool placement_extent_after(int64_t first, int64_t end, int64_t start, int64_t span, size_t max, int64_t *out, struct layout_refusal *error);
struct i64_option_i64_pair placement(struct style_grid_line_x2 arg0, int64_t explicit);
struct size_range placement_item_range(struct placement_item self, size_t axis, int64_t first);
// Whether grid lanes choose the item's tracks as they stack it.
bool placement_item_floats(struct placement_item self, size_t axis);
// Puts an item grid lanes have placed at `start`.
void placement_item_place(struct placement_item *self, size_t axis, size_t start, int64_t first);
struct placement_candidate placement_candidate_new(struct i64_x2 start);
bool placement_candidate_advance(struct placement_candidate *self, struct i64_x2 span);
bool placement_occupancy_is_set(const struct placement_occupancy *self, struct i64_x2 arg1);
void placement_occupancy_set(struct placement_occupancy *self, struct i64_x2 arg1);
bool placement_occupancy_clear_step(struct placement_occupancy *self);
void placement_group_push(struct placement_group *self, size_t index);
struct size_option placement_group_get(const struct placement_group *self, size_t at);
void placement_grid_placement_retire(struct placement_grid_placement *self, const struct fragment_arena *arena);
// Supply the explicit column and row counts after resolving repeats or inherited tracks.
bool placement_grid_placement_new(struct layout_tree *tree, struct node_key grid, struct size_x2 explicit, struct box_children (*children_of)(struct node_key), struct placement_grid_placement *out, struct layout_refusal *error);
// Places items in the tracks of one axis only, for grid lanes.
struct placement_grid_placement placement_grid_placement_for_lanes(struct placement_grid_placement self, size_t grid_axis);
// The tracks reach every line an item names and fit the widest item, as in a grid. Layout gives
// the other items their tracks (CSS Grid 3 §4).
bool placement_grid_placement_finish_lanes(struct placement_grid_placement *self, struct layout_refusal *error);
// An axis without explicit tracks ends at its last item, even before the first explicit line.
void placement_grid_placement_end_at_last_item(struct placement_grid_placement *self);
void placement_grid_placement_enqueue_item(struct placement_grid_placement *self, struct placement_item item, size_t major, size_t minor);
// Absolute placement uses existing grid lines and the padding edges.
struct i64_option_x2 placement_grid_placement_positioned_lines(const struct placement_grid_placement *self, size_t axis, struct style_grid_line_x2 arg2);
// Advance one bounded step. Areas are available once this returns true.
bool placement_grid_placement_step(struct placement_grid_placement *self, struct layout_tree *tree, bool *out, struct layout_refusal *error);
bool placement_grid_placement_probe(const struct placement_grid_placement *self, struct placement_candidate candidate, struct placement_item item, struct placement_phase *out, struct layout_refusal *error);
// ---- layout/grid/src/position.rs ---------------------------------------------------------------

extern const struct layout_unit POSITION_ZERO;
struct layout_unit position_axis_available(struct position_axis self);
struct layout_unit position_axis_offset(struct position_axis self, size_t axis, struct layout_unit extent);
bool positioned_new(const struct step_context *ctx, const struct box_geometry *parent, struct layout_unit_x2 size, struct node_key node, struct out_of_flow_option inherited, bool establishes, struct layout_unit_option_x2_x2 track_edges, struct positioned *out, enum unit_diagnostic *error);
// The static position another box resolves: the static rectangle and the child's alignment in
// each axis. A centred or end position is left to that box, which knows the space it leaves
// around the rectangle, and so is a safe start, which that box holds at the start of the space
// when the child overflows it; any other start position is the rectangle's start edge.
struct out_of_flow positioned_static_entry(const struct positioned *self);
struct layout_point positioned_offset(const struct positioned *self, struct layout_size physical);
// ---- layout/grid/src/repeat.rs -----------------------------------------------------------------

bool repeat_plan_step(struct repeat_plan *self, const struct style_box_style *style, size_t axis, const struct box_geometry *geometry, const struct calc_table *calc, bool *out, struct layout_refusal *error);
size_t repeat_plan_count(const struct repeat_plan *self, size_t fixed);
struct i64_range_option repeat_plan_fit_range(const struct repeat_plan *self, const struct grid_auto_repeat *repeat);
const struct grid_track_size *repeat_plan_track(const struct repeat_plan *self, int64_t index, struct grid_track_size_list fixed, const struct grid_auto_repeat *repeat);
// ---- layout/grid/src/simple_inline.rs ----------------------------------------------------------

enum : size_t { MAX_SIMPLE_COLS = 32 };
enum : size_t { MAX_SIMPLE_ITEMS = 4096 };
void simple_inline_record_baselines(struct baselines *lines, size_t index, struct size_x2 arg2, int64_t origin, struct layout_unit height, struct baselines child);
struct layout_unit_x2_option box_geometry_simple_gaps(const struct box_geometry *self, const struct style_box_style *style, const struct calc_table *calc);
struct tracks_track_option box_geometry_simple_row(const struct box_geometry *self, const struct style_box_style *style, size_t row, const struct calc_table *calc);
bool box_geometry_natural_height_suffices(const struct box_geometry *self, const struct style_box_style *item, const struct calc_table *calc);
// Whether an item in flow has none of the features that need the general solver.
bool simple_inline_plain_item(const struct node_info *info);
struct item_solvers item_solvers_new(struct cold_context *cold, const struct style_box_style *parent, bool sizes_columns);
// Whether the item has a cold solver: `(has_kids, is_leaf)` when it does.
struct bool_bool_pair_option item_solvers_supports(const struct item_solvers *self, struct layout_tree *tree, struct node_key node, const struct node_info *info);
// What `Self::supports` says of an item, and its alignment in each axis.
struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option item_solvers_eligible(const struct item_solvers *self, struct layout_tree_mut_fragment_arena_ref_pair arg1, const struct style_box_style *parent, const struct calc_table *calc, struct node_key node, const struct node_info *info);
struct frame_answer_layout_refusal_result_option simple_inline_try_answer_cold_grid_intrinsic(const struct intrinsic_input *input, const struct step_context *ctx, const struct style_box_style *s, struct node_key_list kids, const struct box_geometry *geom, const struct calc_table *calc, struct layout_unit enough, struct cold_context *cold, struct job_budget *budget);
struct frame_answer_layout_refusal_result_option simple_inline_try_answer_cold_grid(const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
// ---- layout/grid/src/simple_inline/patch.rs ----------------------------------------------------

struct size_size_option_x32_pair_option patch_place_items_into(struct layout_tree *tree, const struct style_box_style *s, struct node_key_list kids, size_t ncols, bool is_dense, struct size_list dirty, struct item_cell_list *cells);
bool patch_verify_columns(const struct step_context *ctx, const struct style_box_style *s, const struct box_geometry *geom, struct node_key_list kids, const struct child_list *list, struct item_cell_list cells, struct size_list dirty, struct tracks_track_list *cols, const struct size_option_x32 *clean_col_sample, struct layout_unit_layout_unit_pair arg9, struct bool_bool_pair arg10, struct env_revision env, struct cold_context *cold, struct job_budget *budget);
// Lays out only what changed since `cold.prev`. The caller drops the observations of a patch that
// returns `None`.
struct fragment_id_option patch_try_patch_prev_grid(const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
// Whether the rows keep their heights when changed content is exactly as tall as its row was.
// They do not if they shared free space, as the row now takes that height before it is shared.
struct bool_option patch_rows_keep_heights(const struct patch_env *env, const struct child_list *list, struct cold_context *cold, struct job_budget *budget);
// Whether the content of an unchanged item is as tall as its row.
struct bool_option patch_fills_row(const struct patch_env *env, const struct child_list *list, size_t j, struct cold_context *cold, struct job_budget *budget);
void prebuilts_guard_drop(size_t n, struct prebuilts_guard *self);
struct fragment_id_option patch_single_sparse_row(const struct patch_env *env, size_t target_row, struct tracks_track tr, struct child_list list, struct cold_context *cold, struct job_budget *budget);
struct fragment_id_option patch_in_place_multi(const struct patch_env *env, struct tracks_track_option (*row_track_for)(void *context, size_t), void *context, struct child_list list, struct cold_context *cold, struct job_budget *budget);
// ---- layout/grid/src/simple_inline/patch_env.rs ------------------------------------------------

// When normalization drops the area basis, undo the margin subtraction only if the offer or a
// stretched border box still determines the area. Row recovery already knows the column width for
// percentage edges.
struct layout_unit_option patch_env_recover_extent(struct layout_tree *tree, const struct style_box_style *parent, const struct calc_table *calc, struct node_key node, const struct constraint_space *space, size_t axis, struct layout_unit_option column);
struct i64_layout_unit_pair patch_env_col_area_x(const struct patch_env *self, struct item_cell cell);
struct bool_bool_pair_option patch_env_item_eligible(const struct patch_env *self, struct node_key ch, const struct node_info *cinfo);
struct layout_point_option patch_env_expected_offset(const struct patch_env *self, const struct style_box_style *cs, bool is_leaf, struct i64_layout_unit_pair_x2 area, struct layout_size sz);
struct layout_unit_option patch_env_recover_row_h(const struct patch_env *self, struct node_key ch, const struct constraint_space *sp, struct layout_unit col_w);
struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option patch_env_measure_natural_height(const struct patch_env *self, size_t idx, const struct node_info *cinfo, struct bool_bool_pair arg3, struct fragment_id old_frag, struct cold_context *cold, struct job_budget *budget);
struct patched_item_option patch_env_finalize_item(const struct patch_env *self, size_t idx, const struct node_info *cinfo, struct bool_bool_pair arg3, struct i64_layout_unit_pair row_area, struct fragment_id old_frag, struct fragment_id_layout_unit_definite_pair_option_u64_triple_option *prebuilt, struct baselines *baselines, struct cold_context *cold, struct job_budget *budget);
// Whether the first row starts at the content edge and only the gap separates the rows:
// `align-content` has moved none.
bool patch_env_rows_are_packed(const struct patch_env *self);
struct layout_unit_i64_option_pair_option patch_env_recover_cell_row(const struct patch_env *self, struct placed_child jp, struct node_key ch, struct item_cell cell);
void patch_env_commit_child(const struct patch_env *self, struct child_list *list, size_t idx, bool row_auto, struct patched_item item, struct cold_context *cold);
struct fragment_id patch_env_finish_fragment(const struct patch_env *self, struct layout_size size, struct child_list children, struct baselines baselines, bool height_changed, uint32_t touched, struct cold_context *cold, struct job_budget *budget);
// ---- layout/grid/src/simple_inline/support.rs --------------------------------------------------

void layout_grid_support_prebuilt_guard_set(struct layout_grid_support_prebuilt_guard *self, size_t idx, struct fragment_id id);
struct fragment_id_option layout_grid_support_prebuilt_guard_take(struct layout_grid_support_prebuilt_guard *self, size_t idx);
void layout_grid_support_prebuilt_guard_drop(struct layout_grid_support_prebuilt_guard *self);
// Leaves the references to `ids` to the arena, which releases one a step.
void support_retire_fragments(const struct fragment_arena *arena, struct fragment_id_list ids);
void child_fragments_drop(struct child_fragments *self);
bool support_prepare_grid_frame_for_pool(struct grid_frame *f);
struct placer placer_new(const struct style_box_style *grid, size_t columns, size_t items);
bool placer_names_rows(const struct placer *self);
// The next item's row, its first column and the one after its last.
struct size_size_size_triple_option placer_next(struct placer *self, const struct grid_item_style *item);
// The columns of a grid in row flow. Without a template its items share one implicit column,
// which `grid-auto-columns` sizes (CSS Grid 2 §7.6).
struct grid_track_size_list support_grid_columns(const struct style_box_style *s);
struct bool_bool_pair_option support_init_simple_cols(struct grid_track_size_list columns, struct layout_unit_option basis_x, const struct calc_table *calc, struct tracks_track_list *out);
// For `enough`, see `item_widths`.
struct min_max_sizes_option_option support_accumulate_simple_col(const struct step_context *ctx, struct node_key ch, const struct style_box_style *cs, struct env_revision env, struct layout_unit enough, struct cold_context *cold, struct job_budget *budget, struct tracks_track_list *cols);
struct min_max_sizes_option_bool_pair_option support_widths_read(struct min_max_sizes_layout_unit_pair_option read, const struct style_box_style *style, struct layout_unit column, const struct calc_table *calc);
struct layout_unit_option support_signed_h_margin(const struct style_box_style *cs, const struct calc_table *calc);
// Whether every column fits at its limit when its content minimums were taken unwrapped, and the
// widest minimum of a flexible one. If each flexible column gets more than that, the exact
// minimums lay out the same columns.
struct bool_layout_unit_pair support_fits_unwrapped(struct tracks_track_list cols, struct layout_unit gap, struct layout_unit basis);
// The room for the only column that is not fixed, in a grid of a given width. The column gets
// that room, or its content's width if that is less, whatever its minimums are within the room
// (CSS Grid 2 §12.5, §12.6).
struct layout_unit_option support_room_for_only_column(struct tracks_track_list cols, struct layout_unit gap, struct layout_unit width);
bool support_check_auto_min_col(const struct step_context *ctx, struct node_key ch, size_t c0, size_t c1, struct tracks_track_list cols, struct layout_unit col_gap, struct env_revision env, struct cold_context *cold, struct job_budget *budget, int64_t slack);
struct i64_layout_unit_pair support_col_span_area_x(struct tracks_track_list cols, struct layout_unit start_x, size_t c0, size_t c1);
// An item's offset, and its place in the flow before relative positioning moves it.
struct layout_point_i64_x2_pair_option support_positioned_item_offset(const struct item_geometry *item, const struct style_box_style *cs, struct layout_size size, const struct calc_table *calc);
// `fitted`: the item's width is fitted to its content. `kept`: the run's observation from an
// earlier turn stands if it covers this one.
void support_record_grid_child_obs(const struct step_context *ctx, struct cold_context *cold, struct node_key_u64_pair arg2, struct node_key ch, struct tracks_track_list cols, struct size_size_bool_triple arg5, struct fragment_id_u64_pair arg6, struct bool_bool_pair arg7, struct min_max_sizes_option_bool_pair_option widths);
// Publishes a leaf or an empty item, and returns its run.
struct fragment_id_u64_child_summary_triple support_publish_childless(const struct fragment_arena *arena, struct cold_context *cold, struct node_key_node_info_ref_pair arg2, const struct constraint_space *space, struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple solved);
// Publishes a leaf or an empty item unless `slot` of the previous grid has it. Returns its run, 0
// when reused, and whether it was.
struct fragment_id_u64_bool_child_summary_tuple support_insert_or_reuse_childless(const struct fragment_arena *arena, struct cold_context *cold, struct fragment_id_size_pair_option slot, struct node_key_node_info_ref_pair arg3, const struct constraint_space *space, struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple solved);
bool support_is_simple_space(const struct constraint_space *sp);
// Fast `ItemGeometry` constructor for horizontal, non-orthogonal cold grid items whose alignment
// was already resolved during placement.
struct item_geometry_option support_simple_item_geometry(struct box_geometry_ref_style_box_style_ref_pair parent, struct style_box_style_ref_bool_pair arg1, struct style_align_self_bool_pair_x2 alignments, struct i64_layout_unit_pair_x2 area, bool measure, struct layout_unit_definite_pair_option_option measured_x, const struct calc_table *calc);
// Whether an item laid out to measure its row, in the column it is placed in, already has its
// final size.
bool support_can_reuse_prebuilt(struct layout_tree_mut_fragment_arena_ref_pair arg0, struct node_key node, const struct node_info *info, struct layout_unit_definite_pair_option probe_fixed_x, const struct constraint_space *final_sp, struct layout_unit nat_h);
struct frame_answer_layout_refusal_result_option support_try_answer_empty_grid(const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
// The minimum contribution an item's own sizes give: its preferred width, or else its minimum
// (CSS Grid 2 §6.6). `None` in it: the automatic minimum, from the content.
struct layout_unit_option_option support_own_minimum(const struct style_box_style *style, const struct calc_table *calc);
// An item's intrinsic border-box widths, read without a layout. A percentage in them has no basis
// (CSS Sizing 3 §5.2.1). A min-content width not over `enough` may be any from the exact one to
// `enough`.
struct min_max_sizes_option support_item_widths(const struct step_context *ctx, struct node_key node, struct env_revision env, struct layout_unit enough, struct cold_context *cold, struct job_budget *budget);
// A grid item's minimum contribution to its columns, with its margins. For `enough`, see
// `item_widths`.
struct i64_option support_minimum_contribution(const struct step_context *ctx, struct node_key node, struct env_revision env, int64_t enough, struct cold_context *cold, struct job_budget *budget);
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option support_solve_childless_item(struct layout_tree *tree, struct node_key node, const struct style_box_style *style, struct item_geometry *geometry, bool is_leaf, struct layout_pages_pages_leaf_memo *memos);
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option support_solve_empty_grid_item(const struct style_box_style *cs, const struct constraint_space *space, const struct calc_table *calc);
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option support_solve_leaf_grid_item(struct layout_tree *tree, struct node_key ch, const struct style_box_style *cs, struct constraint_space *space, bool fit_inline, struct layout_pages_pages_leaf_memo *leaf_memos, const struct calc_table *calc);
// ---- layout/grid/src/sizing.rs -----------------------------------------------------------------

struct fraction fraction_new(int64_t numerator, __int128 denominator);
void fraction_include(struct fraction *self, struct fraction other);
struct find_fr find_fr_new(struct size_range range, int64_t target, int64_t gaps);
struct fraction_option find_fr_step(struct find_fr *self, struct tracks_track_list *tracks, bool definite, struct u32_list *nonzero_flex);
// The track whose baseline group an item shares: its first, or its last for last baselines.
size_t sizing_sharing_track(struct size_range span, bool end);
struct axis_sizing axis_sizing_new(struct i64_range bounds, struct layout_unit gap, struct layout_unit_option basis, struct layout_unit_x2 limits, bool min_content, enum content_align align);
size_t axis_sizing_count(const struct axis_sizing *self);
// The axis grid lanes stack items in, which has no tracks. One area as wide as the content box
// stands in for them until `fit_stack`.
struct axis_sizing axis_sizing_stack(struct layout_unit_option basis, struct layout_unit_x2 limits, enum content_align align);
// Fits the container to the extent of the stacked items and aligns it as one track. Chromium
// aligns nothing in a container whose block size is automatic, and centers the stack for
// `space-around` and `space-evenly` even if it overflows.
void axis_sizing_fit_stack(struct axis_sizing *self, struct layout_unit content);
bool axis_sizing_intrinsic_or_flexible(const struct axis_sizing *self, struct size_range span);
// Whether an item has no automatic minimum because it spans several tracks of an axis of known
// size, one of them flexible (CSS Grid 2 §6.6), and none of the flexible ones, which alone it
// adds to, asks for its content.
bool axis_sizing_shares_flexible(const struct axis_sizing *self, struct size_range span);
bool axis_sizing_prepared_for(const struct axis_sizing *self, struct layout_unit_option basis);
struct layout_unit_option axis_sizing_fixed_maximum(const struct axis_sizing *self, struct size_range span);
bool axis_sizing_depends_on_resolved_size(const struct axis_sizing *self);
// Whether the only track of `span` grows to its items' max-content widths from a length. It never
// reads a min-content width (CSS Grid 2 §12.5).
bool axis_sizing_grows_from_length(const struct axis_sizing *self, struct size_range span);
enum contribution_need axis_sizing_contribution_need(const struct axis_sizing *self, struct size_range span);
void axis_sizing_contribution(struct axis_sizing *self, struct size_range span, struct contribution contribution);
struct layout_unit axis_sizing_gap(const struct axis_sizing *self);
struct layout_unit_option axis_sizing_reviewed_basis(const struct axis_sizing *self);
// Whether the tracks change once the container's size is known. A flex factor below one takes
// only its share of that size (CSS Grid 2 §12.7.1).
bool axis_sizing_needs_definite_pass(const struct axis_sizing *self);
struct i64_layout_unit_pair axis_sizing_area(const struct axis_sizing *self, struct size_range range);
// The extent of tracks for sizing the other axis again. In a container that takes its size from
// its content, browsers leave out the space `align-content` puts between.
struct layout_unit axis_sizing_review_extent(const struct axis_sizing *self, struct size_range range);
// The aligned start of the first track and end of the last, in raw units. An empty axis has one
// line (CSS Grid 2 §7.1).
struct i64_x2 axis_sizing_track_span(const struct axis_sizing *self);
struct layout_unit_option axis_sizing_positioned_edge(const struct axis_sizing *self, int64_t line, bool start);
struct sizing_progress axis_sizing_step(struct axis_sizing *self, const struct step_context *ctx, size_t axis, size_t item_count, const struct repeat_plan *repeat, struct i64_i64_map_option coverage, struct job_budget *budget);
void axis_sizing_advance_to_active_stage(struct axis_sizing *self);
void axis_sizing_next_intrinsic_stage(struct axis_sizing *self);
struct track_fit track_fit_new(struct layout_unit gap, struct layout_unit_option basis, struct layout_unit_x2 arg2, enum content_align align);
int64_t track_fit_total(const struct track_fit *self);
bool track_fit_step(struct track_fit *self, struct tracks_track_list *tracks);
void track_fit_summarize(struct track_fit *self, struct tracks_track_list *tracks);
void track_fit_flex(struct track_fit *self, struct tracks_track_list *tracks);
void track_fit_expand(struct track_fit *self, struct tracks_track_list *tracks);
struct i64_i64_pair track_fit_alignment(const struct track_fit *self);
void track_fit_position(struct track_fit *self, struct tracks_track_list *tracks);
struct layout_unit sizing_finalize_simple_tracks(struct tracks_track_list *tracks, struct layout_unit gap, const struct box_geometry *geometry, size_t axis);
// ---- layout/grid/src/style.rs ------------------------------------------------------------------

enum style_align_self style_as_self(enum style_align_items value);
struct style_align_self_bool_pair style_resolve_alignment(struct grid_alignment value, enum style_align_self fallback, size_t axis, struct writing parent, struct writing child);
enum content_align content_align_from_style_justify_content(enum style_justify_content v);
enum content_align content_align_from_style_align_content(enum style_align_content v);
// ---- layout/grid/src/table.rs ------------------------------------------------------------------

// The most columns a table's grid has. Cells past them share the last one.
enum : uint32_t { MAX_TABLE_COLUMNS = 4096 };
struct table_area table_area_whole_rows(uint32_t row, uint32_t rows);
// Place a part in its table's grid of `columns`. One that covers no row is not laid out.
void table_area_place(struct table_area self, uint32_t columns, struct style_box_style *out);
struct table_group table_group_new(uint32_t first_row, uint32_t rows);
void table_group_start_row(struct table_group *self);
// Place the row's next cell. A row span of zero reaches the end of the group.
struct table_area table_group_cell(struct table_group *self, uint32_t columns, uint32_t rows);
// Give `out` the tracks and the spacing of a table with `columns`. Its cells fill their slots, so
// the alignment it has for its items does not apply (CSS Align 3 §5.2, §6.2).
void table_set_table_tracks(uint32_t columns, struct f32_x2 spacing, struct style_box_style *out);
// Set what the sizes of a row, row group or cell mean. The part always fills its slots and its
// height is a minimum (CSS 2.2 §17.5.3). A cell's inline sizes go to the columns, and those of a
// row or group have no effect (§17.5.2). A sum of a length and a percentage counts as `auto`, as
// browsers have it (CSS Values 3 §8.1.3).
void table_set_part_sizes(enum box_part part, const struct calc_table *calc, struct style_box_style *out);
struct table_tracks *table_tracks_new(size_t axis, size_t count, const struct style_box_style *style, const struct question_kind *kind);
bool table_tracks_step(struct table_tracks *self, const struct track_fit *fit, struct tracks_track_list *tracks);
// A top caption covers the table's inline edges and the spacing before the next row. Deduct that
// much during track sizing and restore it when laying out the caption.
struct layout_unit grid_frame_caption_extra(const struct grid_frame *self, struct placement_item item, size_t axis);
// Returns whether the item's height still counts towards a table's rows.
bool grid_frame_read_table_item(struct grid_frame *self, const struct step_context *ctx, size_t axis, struct placement_item item, struct contribution contribution, bool *out, enum unit_diagnostic *error);
// Whether the table's own height makes a cell higher than its contents. Percentages in the cell
// then have a basis, as in the pinned browser.
bool grid_frame_table_grows_cell(const struct grid_frame *self, struct node_key cell, struct layout_unit height);
// ---- layout/grid/src/table_columns.rs ----------------------------------------------------------

enum : int64_t { TABLE_COLUMNS_WHOLE = 100000000 };
// Border-box widths from `content`, that of the cell's contents.
bool cell_widths_new(const struct style_box_style *style, struct min_max_sizes content, struct layout_unit edges, const struct calc_table *calc, struct cell_widths *out, enum unit_diagnostic *error);
// The share a percentage stands for.
struct i64_option table_columns_share(struct length_value size, const struct calc_table *calc);
enum table_columns_class table_columns_column_class(const struct table_columns_column *self);
struct table_columns table_columns_new(size_t count, bool shares);
void table_columns_caption(struct table_columns *self, struct layout_unit min);
void table_columns_cell(struct table_columns *self, struct size_range range, struct cell_widths cell);
// Apply the next wide cell, narrow spans first. After the last, size the tracks for `basis`, or
// for the columns' own least or preferred width, and return true.
bool table_columns_step(struct table_columns *self, struct layout_unit gap, struct layout_unit_option basis, bool min_content, struct tracks_track_list *tracks);
int64_t table_columns_gaps(struct table_columns_column_list columns, int64_t gap);
// Widen `columns` for a cell over all of them.
void table_columns_spread(struct table_columns_column_list *columns, const struct cell_widths *cell, int64_t gap);
int64_t table_columns_part(int64_t amount, int64_t weight, int64_t total);
// The table's max-content width. Each percentage column needs a table in which its share holds
// its content, and the other columns one in which the rest holds theirs.
int64_t table_columns_preferred(struct table_columns_column_list columns);
// Fit `columns` to `width`. From their minimums, first the percentage columns grow to their
// share, then the sized and then the automatic ones to their maximum. What is left goes to the
// automatic columns or, without any, to the sized ones if `widen_sized`, or else to the
// percentage ones.
struct i64_list table_columns_fit(struct table_columns_column_list columns, int64_t width, bool widen_sized);
// Let the sizes that have room grow by up to that much, in proportion to it. Returns what is left
// of `amount`, negative if there was not enough.
int64_t table_columns_fill(struct i64_list *sizes, int64_t amount, struct i64_option (*room)(void *context, size_t), void *context);
// Share `amount` among the sizes that have a weight, in proportion to it, or equally if all
// weights are zero. The last one takes the rounding remainder.
void table_columns_grow(struct i64_list *sizes, int64_t amount, struct i64_option (*weight)(void *context, size_t), void *context);
// ---- layout/grid/src/table_rows.rs -------------------------------------------------------------

struct table_rows table_rows_new(size_t count, bool captions_inside);
// Read what the item over `range` says about its rows. A row group has no contents of its own to
// `add`, and returns false.
bool table_rows_read(struct table_rows *self, struct size_range range, const struct style_box_style *style, const struct calc_table *calc, bool *out, enum unit_diagnostic *error);
void table_rows_add(struct table_rows *self, struct size_range range, struct layout_unit height);
// Apply the next cell over several rows, short spans first. After the last, share out `basis`,
// size the tracks and return true.
bool table_rows_step(struct table_rows *self, struct layout_unit gap, struct layout_unit basis, struct tracks_track_list *tracks);
// Make room for a cell over `range`. Rows in which another such cell starts take what is missing,
// or else those with contents and no height, or else all with contents.
void table_rows_widen(struct table_rows *self, struct size_range range, int64_t needed, int64_t gap);
int64_t table_rows_height(struct i64_list parts, int64_t gap);
// Share `amount` by `weights` among the first of `sets` that has a member.
void table_rows_choose(struct i64_list *sizes, int64_t amount, struct i64_list weights, struct index_test_list sets);
// ---- layout/grid/src/tracks.rs -----------------------------------------------------------------

extern const __int128 ONE_FR;
// A definite grid accumulates its flex factors in track order. The fixed weight scale is a power
// of two, so it can be kept across this conversion.
__int128 tracks_add_fr_weight(__int128 sum, __int128 weight);
// Whether a flexible track's `base` size is more than its share of `space`, as Chromium finds it:
// at an exact tie the binary32 products decide.
bool tracks_exceeds_fr_share(int64_t base, __int128 weight, int64_t space, __int128 sum);
// The fraction and the carried sub-unit share have binary32 precision. A frozen minimum spends
// the carry only if the share reaches its base.
struct layout_unit fr_remainder_expand(struct fr_remainder *self, int64_t space, __int128 sum, __int128 weight, struct layout_unit base);
int64_t tracks_share(int64_t total, __int128 weight, __int128 denominator);
struct layout_unit tracks_unit(int64_t raw);
bool tracks_breadth(const struct grid_track_size *track, struct layout_unit_option basis, const struct calc_table *calc, struct tracks_breadth *out, enum unit_diagnostic *error);
bool tracks_track_reads_basis(const struct grid_track_size *track, const struct calc_table *calc);
bool tracks_counting_breadth(const struct grid_track_size *track, struct layout_unit_option basis, const struct calc_table *calc, int64_t *out, enum unit_diagnostic *error);
struct tracks_track tracks_track_simple(struct tracks_breadth min, struct tracks_breadth max);
bool tracks_track_new(int64_t index, struct size_grid_track_size_ref_pair explicit, struct grid_track_size_list implicit, struct layout_unit_option basis, const struct calc_table *calc, struct tracks_track_bool_pair *out, enum unit_diagnostic *error);
struct tracks_track tracks_track_collapsed(void);
// Fix the used size of a table's column or row.
void tracks_track_set_size(struct tracks_track *self, struct layout_unit size);
__int128 tracks_track_weight(const struct tracks_track *self);
struct layout_unit tracks_track_limit(const struct tracks_track *self);
struct i64_option intrinsic_stage_single_track_limit(enum intrinsic_stage self, const struct tracks_track *track, struct layout_unit target, bool flexible);
// Direct single-track update for `grows_base()` stages, avoiding `Spread` allocation.
void intrinsic_stage_apply_single_track_base(enum intrinsic_stage self, struct tracks_track *track, struct layout_unit target, bool flexible);
struct intrinsic_stage_option intrinsic_stage_next(enum intrinsic_stage self);
bool intrinsic_stage_grows_base(enum intrinsic_stage self);
bool intrinsic_stage_affected(enum intrinsic_stage self, const struct tracks_track *t, bool flexible, bool spanning);
struct layout_unit intrinsic_stage_value(enum intrinsic_stage self, struct contribution c, bool spanning, bool flexible);
void intrinsic_stage_apply(enum intrinsic_stage self, struct tracks_track *track, int64_t proposed, size_t group);
struct layout_unit intrinsic_stage_size(enum intrinsic_stage self, const struct tracks_track *track);
bool intrinsic_stage_preferred(enum intrinsic_stage self, struct tracks_breadth max);
struct targets_option targets_next(enum targets self);
void planned_tracks_clear_entries(struct planned_tracks *self);
bool planned_tracks_is_empty(const struct planned_tracks *self);
void planned_tracks_ensure_len(struct planned_tracks *self, size_t len);
void planned_tracks_or_insert(struct planned_tracks *self, size_t index, int64_t value);
struct size_i64_pair_option planned_tracks_pop(struct planned_tracks *self);
struct spread spread_new(struct size_range range, enum intrinsic_stage stage, struct layout_unit target, struct layout_unit gap, bool flexible, size_t group);
bool spread_step(struct spread *self, struct tracks_track_list tracks, struct planned_tracks *planned, struct job_budget *budget);
void spread_scan(struct spread *self, const struct tracks_track *track, struct spread_entry_list *entries);
void spread_prepare(struct spread *self, struct spread_entry_list *entries);
void spread_distribute(struct spread *self, struct planned_tracks *planned);
#endif
