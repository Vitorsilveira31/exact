// Persistent LLP 1186 layout driver for `exact-core`.
#ifndef COMPILER_CORE_LAYOUT_H
#define COMPILER_CORE_LAYOUT_H
#include "../schema/schema.h"
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"
#include "../text/text.h"
#include "../text-balance/text-balance.h"
#include "../layout-block/layout-block.h"
#include "../layout-flex/layout-flex.h"
#include "../layout-grid/layout-grid.h"
#include "../scene/scene.h"
#include "../core/core.h"

// A box held where the last layout placed it, whatever its style says.
struct aside {
    struct slot_id id;
    // The covered page: this box or one around it. Out of the flow, the page contains its
    // absolute boxes. One that was placed from outside is held as well, so that it stays
    // there.
    struct slot_id page;
    // Its place in the containing block of a fixed box, and its size, which is zero where its
    // content decides. `None` for a page that was never laid out: it fills the window.
    struct layout_point_layout_size_pair_option held;
    // The least size of a page that was empty, so that a list which arrives in it and would
    // have filled a box around the page finds that room.
    struct length_value_x2 room;
};

// Only a plan that can lay out a column needs to resume one.
enum drivers_flex_mode : uint8_t {
    DRIVERS_FLEX_MODE_OFF,
    DRIVERS_FLEX_MODE_ROWS,
    DRIVERS_FLEX_MODE_FULL,
};

// A button can outlive nested buttons. Only the inner solver, once finished, may lend its scratch
// to the next question in this driver.
struct button_flex {
    struct solver_frame *frame;
    struct solver_frame *spare;
};

struct button_chrome {
    bool standard;
    // The distances beside the title, or 0 where the box adds them.
    int32_t horizontal;
    // The box adds the distance on one side, and `horizontal` still counts both.
    bool one_side;
    bool vertical;
    bool column;
    int32_t gap;
    int32_t symbol_extent;
    // The host draws a title that is too wide on more lines, so the button grows with them.
    bool wraps;
};

// The layout job and its block frames use the same session shaper.
struct late_shaper {
    struct shaper *value;
};

struct core_layout_driver;
// Per-session settled inline line IDs, host shaper, multi-run synthetic inline children, and
// environment revision tracked transactionally for Tier-2 text.
struct inline_state {
    struct u16_option native_hyphens;
    struct shaper *shaper;
    struct slice_option (*glyph_lines)(const struct core_layout_driver *, struct slot_id, uint8_t);
    struct i32_option (*tight_width)(const struct core_layout_driver *, struct slot_id, int32_t, int32_t);
    uint64_t env_revision;
    struct style_box_style *inline_box;
    struct slot_id_lines_id_map lines;
    struct slot_id_node_key_list_map run_children;
};

// Per-span rich presentation override carried into `EXGL` v3 run headers.
struct run_presentation {
    struct size_range range;
    float size;
    uint32_t color_rgba;
    uint8_t decorations;
};

// The shaped marker and the resolved horizontal space for the final line.
struct clamped_ellipsis {
    uint32_t face;
    uint16_t gid;
    float advance;
    float x_offset;
    float y_offset;
    struct f32_option content_left;
    float width;
};

// What the leaves of a driver tell it beside their sizes.
struct leaf_asked {
    // The questions put to the host.
    uint64_t host;
    // The size in 1/64 px and the first line of a text that its last measurement shrank. The
    // size is 0 if it shrank none.
    struct i32_x2 shrunk;
    // The height of the settled box in 1/64 px, for the next measurement alone.
    struct i32_option height;
};

enum driver_text_kind : uint8_t {
    DRIVER_TEXT_EMPTY,
    DRIVER_TEXT_PLAIN,
    DRIVER_TEXT_SUMMARIZED,
};
struct driver_text {
    enum driver_text_kind kind;
    union {
        // Unsummarized text stored in one shared `Rc<str>` allocation.
        struct slice plain;
        struct text_data *summarized;
    };
};

struct core_leaf {
    enum layout_kind kind;
    struct driver_text text;
    struct leaf_extras *extras;
    struct font_size font;
    struct text_source *measurer;
    struct leaf_asked *asked;
    struct i32_measurement_pair_option at_width;
    bool multiple_widths;
    struct measurement_i32_option_pair_option intrinsic;
    // The first line's baseline from the content top as the host last measured it, which a
    // control's own baseline (held inside its height) does not state.
    int32_t first_line;
};

struct button_leaf {
    struct button_metrics *metrics;
    struct u32_x2 configuration;
    struct slice title;
    struct slice_option_x1 titles;
    struct i32_x2 symbol;
    int32_t first_line;
};

struct typographic_leaf {
    struct core_leaf base;
    struct typography_rows_option typography;
    struct owned_text_run_list_option runs;
};

struct typographic_leaf_option {
    bool some;
    struct typographic_leaf value;
};

// A text at one size.
struct sized_text {
    struct typographic_leaf drawn;
    // The text with the lines that a `line-clamp` can hide.
    struct typographic_leaf_option whole;
};

struct i32_x2_sized_text_shared_pair {
    struct i32_x2 first;
    struct sized_text *second;
};

struct i32_x2_sized_text_shared_pair_option {
    bool some;
    struct i32_x2_sized_text_shared_pair value;
};

struct i32_x2_sized_text_shared_pair_option_x2 {
    struct i32_x2_sized_text_shared_pair_option at[2];
};

// A text drawn at the largest size that fits its box, down to a limit. Its parent sizes the box
// by the text at its own size.
struct fitting_leaf {
    struct sized_text own;
    struct font_start start;
    // The limit, in 1/64 px.
    int32_t least;
    // The answers for the last width alone, and for the last width and height.
    struct i32_x2_sized_text_shared_pair_option_x2 shrunk;
};

struct button_chrome_option {
    bool some;
    struct button_chrome value;
};

struct subtitle {
    struct slice text;
    struct font_size font;
    // What the button's control size adds to the insets of a title alone, on both sides.
    struct i32_x2 insets;
};

struct subtitle_option {
    bool some;
    struct subtitle value;
};

// Rare leaf metadata (live-time reservations, replaced natural sizes, native button chrome) boxed
// lazily so plain text leaves pay one null pointer instead of 32 bytes inline.
struct leaf_extras {
    struct slice_option reservation;
    struct f32_f32_pair_option natural;
    struct layout_unit_option native_baseline;
    struct button_chrome_option button_chrome;
    struct f64_option authored_ratio;
#if EXACT_HOST_APPKIT
    struct i32_x2 field_padding;
#endif
    struct subtitle_option subtitle;
};

struct published_delta {
    struct layout_seam_rect rect;
    int32_t baseline;
    int32_t first_line;
    int32_t shrunk;
    struct layout_interior *interior;
    bool participates;
    // Whether the children were published moved by `NodeMeta::travel_left`.
    bool left;
};

struct published_delta_option {
    bool some;
    struct published_delta value;
};

struct node_meta {
    struct node_key_option key;
    struct slot_id_option parent;
    enum layout_kind kind;
    // Shared with every box styled alike (`CoreLayoutDriver::styled`).
    struct computed_style *style;
    struct driver_text text;
    // Held only by a root or a box told its space: most boxes are neither.
    struct root_meta *root;
    bool is_caption;
    bool markdown;
    // Children without solver boxes, in display order. Shared with the undo record.
    struct slot_id_list *captions;
    struct node_key_option placed_parent;
    struct layout_point placed_offset;
    struct layout_size size;
    struct layout_unit baseline;
    struct layout_interior *interior;
    bool participates;
    // Baseline published by the last flush, independent of later speculative measurements.
    int32_t first_baseline;
    bool leaf_stale;
    // The first baseline that a native view reported, from its top.
    struct layout_unit_option native_baseline;
    struct published_delta_option last_delta;
};

struct driver_job {
    struct live_job_simple_tree_layout_releases_option value;
};

struct pages_page_node_meta_box_box_list {
    struct pages_page_node_meta_box **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_node_meta_box {
    struct page_index index;
    struct pages_page_node_meta_box_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct driver_undo_list_list {
    struct driver_undo_list *at;
    uint32_t count, room;
};

struct driver_undo_list {
    struct driver_undo *at;
    uint32_t count, room;
};

// The undo log grows a chunk at a time, keeping each record in its original allocation.
struct undo_log {
    struct driver_undo_list_list full;
    struct driver_undo_list last;
};

struct text_edit {
    size_t compared;
    struct text_copy *copy;
};

struct text_edit_option {
    bool some;
    struct text_edit value;
};

struct aside_list {
    struct aside *at;
    uint32_t count, room;
};

struct table_tables_box_option {
    bool some;
    struct table_tables *value;
};

// A box out of the driver's tables whose removal is not complete.
struct unmount_removing {
    struct slot_id slot;
    struct node_meta *old;
    struct size_option root_at;
    bool was_abs;
    struct bool_solver_pair_option old_button;
    // The job has taken the box and orphaned every child.
    bool removed;
    // Its children that are not yet roots, in order.
    struct node_key_list orphans;
};

enum unmounting_kind : uint8_t {
    UNMOUNTING_RESTORING,
    UNMOUNTING_REMOVING,
};
struct unmounting {
    enum unmounting_kind kind;
    union {
        struct {
            struct slot_id first;
            struct slot_id_list second;
        } restoring;
        struct unmount_removing removing;
    };
};

struct unmounting_option {
    bool some;
    struct unmounting value;
};

struct core_layout_driver {
    struct driver_job job;
    struct layout_pages_pages_slot_id key_to_slot;
    // A record is held apart from the table, whose spare room is then a pointer wide.
    struct layout_pages_pages_node_meta_box nodes;
    struct slot_id_list roots;
    // The boxes of the top layer, which are roots with a parent. One that has left it stays
    // here until the next commit.
    struct slot_id_list top_layer;
    // The boxes whose containing block is not their parent: the frame of each is re-read when
    // a box moves, because a box between the two may have.
    struct slot_id_set abs_nodes;
    struct node_key_bool_solver_pair_map *buttons;
    struct text_source *measurer;
    struct leaf_asked *asked;
    bool txn_active;
    struct size_option rollback_count;
    // Recheck these boxes even without a solver receipt. A new leaf can move its first line
    // and a change of controller can move the local origin.
    struct slot_id_list releafed;
    // The list of roots a flush lays out, empty between flushes.
    struct node_key_constraint_space_solver_triple_list root_specs;
    struct undo_log undo;
    struct text_edit_option text_edit;
    struct node_marks meta_saved;
    struct node_marks text_saved;
    struct node_marks dirty_seen;
    // The last eight entries survive commit. Hits in that group keep their order.
    struct layout_kind_computed_style_shared_style_box_style_shared_triple_list styled;
    // Those styles as the turn found them, once it first changed them: a style the turn
    // converted may name a calculation its rollback takes back.
    struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option styled_before;
    // Cached `viewport_style(Constraints::default())` shared by orphaned roots.
    struct style_box_style *default_viewport;
    // Host-reported natural sizes of replaced image boxes, in points.
    struct slot_id_f32_f32_pair_map intrinsic;
    // Measurement candidates for live times and fallback titles for native pop-ups.
    struct slot_id_slice_map reservations;
#if !EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES
    // For the symbol of each button that names other titles, the width its host last reported
    // for the whole face, and how much of a face is not its title.
    struct slot_id_f32_i32_pair_map_x1 face_rooms;
#endif
#if EXACT_CORE_PRODUCT && !EXACT_CANVAS_IMAGES
    // For the symbol of each button that names other titles, the width its host last reported
    // for the whole face, and how much of a face is not its title.
    struct slot_id_f32_i32_pair_map_x0 face_rooms;
#endif
    // Whether a caption has had a reservation. Until then no button looks for one.
    bool names_titles;
    // Optional multi-run styled spans attached to Tier-1 text leaves (LLP 1186.005 D1).
    struct slot_id_owned_text_run_list_map text_runs;
    // The document root viewport, mirrored into out-of-flow modal dialog blocks.
    struct constraints viewport_space;
    struct constraints_option viewport_space_before;
    struct i32_x4 safe_area;
    struct i32_x4_option safe_area_before;
    struct env_layout_env *env;
    struct env_layout_env_box_option env_before;
    struct slot_id_set covered;
#if EXACT_APPLE
    struct spacing_spacing *spacing;
#endif
    struct aside_list asides;
    struct box_math *math;
    struct slot_id_bool_pair_option math_slot;
    struct inset_changes inset_changes;
    // The box whose style this turn refused, before any solver ran.
    struct slot_id_core_fault_pair_option refused_style;
    struct observations *observations;
    struct observations *observations_before;
    // HTML table grids, allocated lazily only when a session mounts table parts.
    struct table_tables *tables;
    struct table_tables_box_option tables_before;
    bool terminal_tables;
    // Opt-in native button caption sizing policy (`LLP 1258.003` D1).
    bool native_button_sizing;
    // Button owners whose caption subtree or style changed and need one coalesced leaf
    // rebuild inside `flush_at` after `TextSource` is installed.
    struct slot_id_set dirty_buttons;
    // The distances on both sides of a button's title, in 1/64 px.
    int32_t title_insets;
    // An unmount some of whose box's children are still to be made roots.
    struct unmounting_option unmounting;
    struct grid_track_size_list_grid_auto_repeat_option_pair_option (*tracks)(void *context, uint32_t, float);
    void *tracks_context;
    struct measure_leaf *(*typography)(struct core_leaf, const struct computed_style *);
    struct shaper_mut_option late_shaper;
    struct inline_state *inline_;
};

// A box observes the overlap at its own position. The document remains immutable even when one
// expression combines both kinds of inset.
struct math_env {
    const struct env_layout_env *document;
    double input_px;
    float root_font;
    // The element's used line height in px, asked only by a length that reads it.
    struct f64_option (*line)(void *context);
    void *line_context;
    struct f32_font_calculation_mut_pair_option font;
    struct i32_x5 local;
    const struct i32_x4_x5 *regional;
    struct i32_x4 extension;
    const struct pane_query *pane;
    bool rtl;
    struct inset_reads *read;
};

struct inset_reads {
    uint8_t window;
    uint8_t local_edges;
    struct i32_x4 region_credit;
    uint8_t region_edges;
    uint16_t view_edges;
    bool container;
};

// Viewport axis for `#![no_std]` static CSS math tables (`O5`).
enum viewport_axis : uint8_t {
    VIEWPORT_AXIS_WIDTH,
    VIEWPORT_AXIS_HEIGHT,
    VIEWPORT_AXIS_MIN,
    VIEWPORT_AXIS_MAX,
};

enum math_op_kind : uint8_t {
    MATH_OP_AUTO,
    MATH_OP_INPUT_PX,
    MATH_OP_INPUT,
    MATH_OP_POINTS,
    MATH_OP_PERCENT,
    MATH_OP_NUMBER,
    MATH_OP_CALC,
    MATH_OP_ENV,
    MATH_OP_VIEWPORT,
    MATH_OP_REM,
    MATH_OP_LH,
    MATH_OP_PX,
    MATH_OP_PERCENT_F64,
    MATH_OP_VIEWPORT_F64,
    MATH_OP_CONTAINER,
    MATH_OP_ENV_INSET,
    MATH_OP_LOCAL_INSET,
    MATH_OP_LOCAL_REGION,
    MATH_OP_WINDOW_INSET,
    MATH_OP_KEYBOARD_BOTTOM,
    MATH_OP_BAR,
    MATH_OP_REGION,
    MATH_OP_REGION_PLUS,
    MATH_OP_SEGMENT,
    MATH_OP_SEGMENT_PLUS,
    MATH_OP_TITLE_BAR,
    MATH_OP_SUM,
    MATH_OP_PRODUCT,
    MATH_OP_NEGATE,
    MATH_OP_INVERT,
    MATH_OP_MIN,
    MATH_OP_MAX,
    MATH_OP_CLAMP,
};
// Compact `#![no_std]`-compatible immutable expression IR emitted into generated products that
// author CSS math/viewport/environment lengths (`P9`, `O5`).
//
// Composite nodes store `(start, len)` subslice ranges into the same static `&[MathOp]` slice;
// the root expression for `StyleValue::Math(id)` (`1..=k`) lives at `roots[id - 1]`.
struct math_op {
    enum math_op_kind kind;
    union {
        // The same value as the amount of the number or length at this index.
        uint16_t input;
        float points;
        float percent;
        double number;
        struct {
            float percent;
            float pixels;
        } calc;
        struct {
            uint8_t edge;
            float fallback;
        } env;
        struct {
            enum viewport_axis unit;
            float value;
        } viewport;
        double rem;
        // Line heights of the element itself.
        double lh;
        double px;
        double percent_f64;
        struct {
            enum viewport_axis first;
            double second;
        } viewport_f64;
        struct {
            enum viewport_axis first;
            double second;
        } container;
        uint8_t env_inset;
        // Physical top, right, bottom, left (0..=3), inline start or end (4, 5).
        uint8_t local_inset;
        // A region clipped to this box by the nearest content owner.
        struct {
            uint8_t region;
            uint8_t edge;
        } local_region;
        // Display (true) or content layout rect (false), physical edge and optional
        // fallback.
        struct {
            bool maximum;
            uint8_t edge;
            struct f32_option floor;
        } window_inset;
        // Navigation width at inline start (false) or end (true).
        bool bar;
        // `env(-exact-<region>-inset-<edge>)`: `(region 0..5, edge 0..4)`.
        struct {
            uint8_t region;
            uint8_t edge;
        } region;
        // `env(-exact-<region>-inset-<edge>) + plus`: compact form `(region, edge,
        // plus)`.
        struct {
            uint8_t first;
            uint8_t second;
            float third;
        } region_plus;
        // `env(viewport-segment-<var> <x> <y>)`: `(var 0..6, x, y)`. `var`: `0=width,
        // 1=height, 2=top, 3=left, 4=bottom, 5=right`.
        struct {
            uint8_t first;
            uint8_t second;
            uint8_t third;
        } segment;
        // `env(viewport-segment-<var> <x> <y>) + plus`: compact form `(var, x, y, plus)`.
        struct {
            uint8_t first;
            uint8_t second;
            uint8_t third;
            float fourth;
        } segment_plus;
        // Index into `[x, y, width, height]` and optional `(percent, px)` fallback.
        struct {
            uint8_t first;
            struct f32_f32_pair_option second;
        } title_bar;
        struct {
            uint16_t first;
            uint16_t second;
        } sum;
        struct {
            uint16_t first;
            uint16_t second;
        } product;
        uint16_t negate;
        uint16_t invert;
        struct {
            uint16_t first;
            uint16_t second;
        } min;
        struct {
            uint16_t first;
            uint16_t second;
        } max;
        // `(min_idx, val_idx, max_idx)` where `u16::MAX` represents CSS `none`.
        struct {
            uint16_t first;
            uint16_t second;
            uint16_t third;
        } clamp;
    };
};

struct box_math {
    struct length_value_option (*resolve)(uint32_t, struct math_env, bool, struct calc_id (*)(void *context, struct calc_value), void *);
    struct f64_option (*lines)(const struct text_source *, struct font_size);
    // The font of the box being solved, when `lines` reads it.
    struct font_size_option font;
    struct body_font root;
    struct body_font_option before;
    struct slot_id_set nodes;
};

struct pane_query {
    struct i32_option_x2 size;
    struct i32_x3_option minimum_margins;
    struct i32_x2 bar;
    // What the readable guide of the list takes from the left and right of its rows.
    struct i32_x2 readable;
};

struct depths {
    struct i32_x5 insets;
    struct i32_x4_x5 *regions;
};

struct slot_id_expansion_map {
    struct slot_id_expansion_map_entry *at;
    uint32_t count, room;
};

struct slot_id_pane_query_map {
    struct slot_id_pane_query_map_entry *at;
    uint32_t count, room;
};

struct slot_id_depths_map {
    struct slot_id_depths_map_entry *at;
    uint32_t count, room;
};

struct observations {
    struct slot_id_expansion_map expansions;
    struct slot_id_i32_x2_map card_ports;
    struct slot_id_i32_x2_map readable_lists;
    struct slot_id_i32_option_x4_map padding;
    struct slot_id_i32_i32_option_pair_map containers;
    struct slot_id_pane_query_map queries;
    struct slot_id_owner_block_map owners;
    struct slot_id_depths_map readers;
    struct slot_id_view_regions_map views;
};

struct allocation_cache {
    struct slot_id_owner_block_ref_i64_i64_triple_option_map ancestors;
    struct slot_id_layout_point_pair_list chain;
    bool cache_ancestors;
};

struct expansion {
    uint16_t policy;
    struct i32_x4 by;
    uint8_t whole;
    struct layout_unit_option basis;
    struct size_option main;
    bool stretch;
};

// Allocated with the first such column of a session.
struct spacing_spacing {
    // The columns whose children or styles changed since the last flush.
    struct slot_id_set stale;
    // What each box takes above and below its own margins, in points.
    struct slot_id_f32_x2_map taken;
};

struct flush_marks {
    struct node_marks first;
    struct fragment_arena second;
};

struct root_meta {
    struct constraints_option space;
    // A root's viewport: the box the solvers place it in, which no slot names.
    struct node_key_option viewport;
};

enum table_part : uint8_t {
    TABLE_PART_TABLE,
    TABLE_PART_CAPTION,
    TABLE_PART_GROUP,
    TABLE_PART_ROW,
    TABLE_PART_CELL,
};

enum table_context : uint8_t {
    TABLE_CONTEXT_TABLE,
    TABLE_CONTEXT_BLOCK,
    TABLE_CONTEXT_ITEMS,
};

struct table_placed {
    struct slot_id table;
    struct table_area area;
    struct u32_u32_pair spans;
    // How many the grid it is in has.
    uint32_t columns;
    // Its anonymous table, if the table has them.
    size_t grid;
    // The anonymous cell around it, if any.
    struct size_option cell;
};

struct table_anonymous {
    uint32_t columns;
    // Whether it is a cell and not a table.
    bool cell;
    struct slot_id_list parts;
    struct node_key_option node;
};

struct table_context_option {
    bool some;
    enum table_context value;
};

struct table_anonymous_list {
    struct table_anonymous *at;
    uint32_t count, room;
};

struct formed {
    uint32_t columns;
    struct table_context_option context;
    struct slot_id_list parts;
    struct table_anonymous_list anon;
    bool nested;
};

struct slot_id_formed_map {
    struct slot_id_formed_map_entry *at;
    uint32_t count, room;
};

struct slot_id_table_placed_map {
    struct slot_id_table_placed_map_entry *at;
    uint32_t count, room;
};

struct table_tables {
    struct slot_id_set stale;
    struct slot_id_set dirty_parts;
    struct slot_id_slot_id_list_map dom_children;
    struct slot_id_formed_map formed;
    struct slot_id_table_placed_map placed;
    struct slot_id_u32_option_u32_option_pair_map spans;
    // The boxes without a slot, and where each is placed.
    struct node_key_layout_point_map anon;
};

enum templates_length_kind : uint8_t {
    TEMPLATES_LENGTH_LENGTH_PX,
    TEMPLATES_LENGTH_LENGTH_REM,
    TEMPLATES_LENGTH_LENGTH_PERCENT,
};
// A length inside a track function. Generated links name the variants beside `Breadth`'s, so they
// carry their own names.
struct templates_length {
    enum templates_length_kind kind;
    union {
        float length_px;
        float length_rem;
        int32_t length_percent;
    };
};

enum templates_breadth_kind : uint8_t {
    TEMPLATES_BREADTH_AUTO,
    TEMPLATES_BREADTH_MIN_CONTENT,
    TEMPLATES_BREADTH_MAX_CONTENT,
    TEMPLATES_BREADTH_PX,
    TEMPLATES_BREADTH_REM,
    TEMPLATES_BREADTH_PERCENT,
    TEMPLATES_BREADTH_FR,
    TEMPLATES_BREADTH_FIT_PX,
    TEMPLATES_BREADTH_FIT_REM,
    TEMPLATES_BREADTH_FIT_PERCENT,
    TEMPLATES_BREADTH_MIN,
};
struct templates_breadth {
    enum templates_breadth_kind kind;
    union {
        float px;
        float rem;
        int32_t percent;
        float fr;
        float fit_px;
        float fit_rem;
        int32_t fit_percent;
        // `min(a, b)` of two lengths, such as `min(100%, 180px)` in a responsive repeat.
        struct {
            struct templates_length first;
            struct templates_length second;
        } min;
    };
};

struct templates_breadth_option {
    bool some;
    struct templates_breadth value;
};

enum templates_track_kind : uint8_t {
    TEMPLATES_TRACK_SIZE,
    TEMPLATES_TRACK_MIN_MAX,
    TEMPLATES_TRACK_AUTO_FILL,
    TEMPLATES_TRACK_AUTO_FIT,
};
struct templates_track {
    enum templates_track_kind kind;
    union {
        struct templates_breadth size;
        struct {
            struct templates_breadth minimum;
            struct templates_breadth maximum;
        } min_max;
        struct {
            struct templates_breadth first;
            struct templates_breadth_option second;
        } auto_fill;
        struct {
            struct templates_breadth first;
            struct templates_breadth_option second;
        } auto_fit;
    };
};

struct terminal_layout_driver {
    struct core_layout_driver value;
};

struct text_data {
    struct slice value;
    // One entry for each distinct line length. At P scalars there are at most sqrt(2P)
    // nonzero distinct lengths, plus the empty line.
    struct size_size_pair_list lengths;
    // The text's length as `white-space: nowrap` joins it.
    size_t collapsed;
};

struct mount_identity {
    char unused;
};

struct histogram {
    struct size_size_map pending;
    size_t line_length;
    struct size_size_pair_list lengths;
    struct collapsed collapsed;
};

struct histogram_option {
    bool some;
    struct histogram value;
};

struct text_copy {
    struct slice value;
    struct histogram_option histogram;
};

enum driver_undo_kind : uint8_t {
    DRIVER_UNDO_INSERT,
    DRIVER_UNDO_TEXT,
    DRIVER_UNDO_META,
    DRIVER_UNDO_REMOVE,
    DRIVER_UNDO_ROOT_ADDED,
    DRIVER_UNDO_ROOT_REMOVED,
    DRIVER_UNDO_ABSOLUTE,
    DRIVER_UNDO_MATH_READER,
    DRIVER_UNDO_INLINE_LINES,
    DRIVER_UNDO_RUN_CHILDREN,
    DRIVER_UNDO_INTRINSIC,
    DRIVER_UNDO_RESERVATION,
    DRIVER_UNDO_FACE_ROOM,
    DRIVER_UNDO_TEXT_RUNS,
    DRIVER_UNDO_COVERED,
#if EXACT_APPLE
    DRIVER_UNDO_SPACED,
#endif
    DRIVER_UNDO_ASIDES,
    DRIVER_UNDO_DIRTY_BUTTON,
#if EXACT_IOS
    DRIVER_UNDO_TITLE_INSETS,
#endif
    DRIVER_UNDO_BUTTON_CHANGED,
    DRIVER_UNDO_KEYED,
};
struct driver_undo {
    enum driver_undo_kind kind;
    union {
        struct {
            struct slot_id slot;
            struct node_key_option key;
            bool was_root;
            bool was_abs;
        } insert;
        struct {
            struct slot_id slot;
            struct driver_text text;
            bool stale;
        } text;
        struct {
            struct slot_id slot;
            struct node_meta *old;
        } meta;
        struct {
            struct slot_id slot;
            struct node_meta *old;
            // Its place among the roots, which the undo puts it back at.
            struct size_option root_at;
            bool was_abs;
            struct bool_solver_pair_option old_button;
        } remove;
        struct slot_id root_added;
        struct {
            struct slot_id slot;
            size_t at;
        } root_removed;
        struct {
            struct slot_id first;
            bool second;
        } absolute;
        struct {
            struct slot_id first;
            bool second;
        } math_reader;
        struct {
            struct slot_id first;
            struct lines_id_option second;
        } inline_lines;
        struct {
            struct slot_id first;
            struct node_key_list_option second;
        } run_children;
        struct {
            struct slot_id first;
            struct f32_f32_pair_option second;
        } intrinsic;
        struct {
            struct slot_id first;
            struct slice_option second;
        } reservation;
        struct {
            struct slot_id first;
            struct f32_i32_pair_option second;
        } face_room;
        struct {
            struct slot_id first;
            struct owned_text_run_list_option second;
        } text_runs;
        struct {
            struct slot_id first;
            bool second;
        } covered;
#if EXACT_APPLE
        // What a box of a column had taken as distance.
        struct {
            struct slot_id first;
            struct f32_x2_option second;
        } spaced;
#endif
        struct aside_list asides;
        struct {
            struct slot_id first;
            bool second;
        } dirty_button;
#if EXACT_IOS
        int32_t title_insets;
#endif
        struct {
            struct node_key key;
            struct bool_solver_pair_option old;
        } button_changed;
        // A caption made a box of its own was given this key.
        struct node_key keyed;
    };
};

struct node_meta_box_list {
    struct node_meta **at;
    uint32_t count, room;
};

struct pages_page_node_meta_box {
    unsigned __int128 number;
    struct node_meta_box_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct u128_node_meta_box_pair_list {
    struct u128_node_meta_box_pair *at;
    uint32_t count, room;
};

struct u128_node_meta_box_pair {
    unsigned __int128 first;
    struct node_meta *second;
};

struct run_presentation_list {
    struct run_presentation *at;
    uint32_t count, room;
};

struct math_op_option {
    bool some;
    struct math_op value;
};

struct math_op_list {
    struct math_op *at;
    uint32_t count, room;
};

struct templates_track_list {
    struct templates_track *at;
    uint32_t count, room;
};

struct u32_templates_track_list_map {
    struct u32_templates_track_list_map_entry *at;
    uint32_t count, room;
};

struct expansion_option {
    bool some;
    struct expansion value;
};

struct driver_undo_option {
    bool some;
    struct driver_undo value;
};

struct driver_text_option {
    bool some;
    struct driver_text value;
};

struct table_part_option {
    bool some;
    enum table_part value;
};

struct slot_id_node_meta_ref_pair_list {
    struct slot_id_node_meta_ref_pair *at;
    uint32_t count, room;
};

struct slot_id_node_meta_ref_pair {
    struct slot_id first;
    const struct node_meta *second;
};

struct depths_option {
    bool some;
    struct depths value;
};

struct node_meta_ref_list {
    const struct node_meta **at;
    uint32_t count, room;
};

struct slot_id_table_placed_pair_list {
    struct slot_id_table_placed_pair *at;
    uint32_t count, room;
};

struct formed_slot_id_table_placed_pair_list_pair {
    struct formed first;
    struct slot_id_table_placed_pair_list second;
};

struct slot_id_table_placed_pair {
    struct slot_id first;
    struct table_placed second;
};

struct driver_text_option_option {
    bool some;
    struct driver_text_option value;
};

struct templates_track_list_option {
    bool some;
    struct templates_track_list value;
};

struct templates_track_option {
    bool some;
    struct templates_track value;
};

struct u16_math_op_list_pair {
    uint16_t first;
    struct math_op_list second;
};

struct u16_math_op_list_pair_option {
    bool some;
    struct u16_math_op_list_pair value;
};

struct u16_math_op_list_pair_option_option {
    bool some;
    struct u16_math_op_list_pair_option value;
};

struct slot_id_expansion_map_entry {
    struct slot_id key;
    struct expansion value;
};

struct slot_id_pane_query_map_entry {
    struct slot_id key;
    struct pane_query value;
};

struct slot_id_depths_map_entry {
    struct slot_id key;
    struct depths value;
};

struct slot_id_formed_map_entry {
    struct slot_id key;
    struct formed value;
};

struct slot_id_table_placed_map_entry {
    struct slot_id key;
    struct table_placed value;
};

struct u32_templates_track_list_map_entry {
    uint32_t key;
    struct templates_track_list value;
};

#include "support.h"

// ---- layout/api/src/fragment.rs ----------------------------------------------------------------

// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_node_meta_box_box(const struct fragment_arena *self, struct pages_page_node_meta_box_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_driver_undo(const struct fragment_arena *self, struct driver_undo_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_node_meta_box_box(struct pages_page_node_meta_box_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_driver_undo(struct driver_undo_list values);
// ---- layout/api/src/pages.rs -------------------------------------------------------------------

struct layout_pages_pages_node_meta_box layout_pages_pages_node_meta_box_default(void);
struct node_meta *layout_pages_pages_node_meta_box_get(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key);
struct node_meta *layout_pages_pages_node_meta_box_get_mut(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key);
// `get` as one body for each table and key: for a caller off a solver's path, which then holds a
// call and not the lookup.
struct node_meta *layout_pages_pages_node_meta_box_find(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key);
// `get_mut` as one body for each table and key.
struct node_meta *layout_pages_pages_node_meta_box_find_mut(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key);
struct node_meta *layout_pages_pages_node_meta_box_insert(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key, struct node_meta *value);
struct node_meta *layout_pages_pages_node_meta_box_remove(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key);
struct node_meta *layout_pages_pages_node_meta_box_remove_if(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key, bool (*predicate)(void *context, struct node_meta *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct node_meta *layout_pages_pages_node_meta_box_vacate_node_meta_box(struct layout_pages_pages_node_meta_box *self, unsigned __int128 key, struct node_meta *(*take)(void *context, struct node_meta **), void *context);
struct u128_node_meta_box_pair_list layout_pages_pages_node_meta_box_iter(struct layout_pages_pages_node_meta_box *self);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_node_meta_box_retire(struct layout_pages_pages_node_meta_box self, const struct fragment_arena *arena);
// ---- engine/core-layout/src/aside.rs -----------------------------------------------------------

bool core_layout_driver_apply_aside(struct core_layout_driver *self, struct slot_id page, bool aside, struct core_fault *error);
void core_layout_driver_forget_aside(struct core_layout_driver *self, struct slot_id id);
// The space from a place in a page to the end of the containing block that the page has for its
// absolute boxes, if that is an element.
struct length_value_x2 core_layout_driver_room(struct core_layout_driver *self, struct slot_id page, struct layout_point at);
// The page becomes a fixed box: an absolute one would still extend a scroller around it.
void core_layout_driver_stand_aside(struct core_layout_driver *self, struct slot_id id, struct style_box_style *out);
struct length_value aside_px(struct layout_unit units);
// ---- engine/core-layout/src/captions.rs --------------------------------------------------------

// Record a native button owner whose caption text or style changed (`LLP 1258.003` D1).
void core_layout_driver_mark_button_dirty(struct core_layout_driver *self, struct slot_id slot);
void core_layout_driver_collect_button_caption(struct core_layout_driver *self, const struct node_meta *owner, struct builder *label, struct font_size_option *first_caption_font, struct slot_id_option *symbol, bool *custom_caption);
bool core_layout_driver_captions_mut(struct core_layout_driver *self, struct slot_id holder, struct slot_id_list **out, struct core_fault *error);
// A caption that leaves its button becomes a box of the solvers: a root in a viewport of its own,
// or a child of `parent`. Its own captions follow it unless it is itself a native button.
// Metadata has no box under any parent: it stays a caption, and so does what it holds.
bool core_layout_driver_uncaption(struct core_layout_driver *self, struct slot_id slot, struct node_key_option parent, struct core_fault *error);
void core_layout_driver_set_button_entry(struct core_layout_driver *self, struct node_key key, struct bool_solver_pair_option entry);
// A button box's rule, read from the box its solver places it in: its parent, or a root's
// viewport, a block.
void core_layout_driver_update_button_registration(struct core_layout_driver *self, struct node_key key, enum layout_kind kind, const struct style_box_style *box_style);
// Give a box its solver's style. A button box in it is sized by a rule that the box's display
// selects.
void core_layout_driver_set_solver_style(struct core_layout_driver *self, struct node_key key, struct style_box_style *style);
// ---- engine/core-layout/src/convert.rs ---------------------------------------------------------

bool core_layout_driver_auto_lengths_2(struct core_layout_driver *self, struct value_style_value_x2 values, bool signed_, struct length_value_x2 *out, struct core_fault *error);
bool core_layout_driver_auto_lengths_4(struct core_layout_driver *self, struct value_style_value_x4 values, bool signed_, struct length_value_x4 *out, struct core_fault *error);
bool core_layout_driver_box_length(struct core_layout_driver *self, struct value_style_value value, bool signed_, struct length_value initial, struct length_value *out, struct core_fault *error);
// An absolute container can keep its own solver inputs instead of replacing a shared cache entry
// at each position. Tables and observations can adjust solver inputs after conversion.
bool core_layout_driver_repositioned(struct core_layout_driver *self, struct slot_id id, const struct computed_style *style, struct computed_style_shared_style_box_style_shared_pair_option *out, struct core_fault *error);
bool core_layout_driver_grouped_length(struct core_layout_driver *self, struct value_style_value value, int32_t (*mounted)(void *context, struct i32_x3), void *context, struct length_value *out, struct core_fault *error);
bool core_layout_driver_padding_lengths(struct core_layout_driver *self, struct value_style_value_x4 values, struct i32_option_x4 *limits, struct length_value_x4 *out, struct core_fault *error);
bool core_layout_driver_box_style(struct core_layout_driver *self, enum layout_kind kind, const struct computed_style *style, struct style_box_style *out, struct core_fault *error);
bool convert_pick_style_align_self(struct style_align_self_list table, uint16_t index, enum style_align_self *out, struct core_fault *error);
bool convert_pick_style_flex_wrap(struct style_flex_wrap_list table, uint16_t index, enum style_flex_wrap *out, struct core_fault *error);
bool convert_pick_overflow(struct overflow_list table, uint16_t index, enum overflow *out, struct core_fault *error);
bool convert_pick_style_position(struct style_position_list table, uint16_t index, enum style_position *out, struct core_fault *error);
bool convert_pick_style_justify_content_style_align_content_pair(struct style_justify_content_style_align_content_pair_list table, uint16_t index, struct style_justify_content_style_align_content_pair *out, struct core_fault *error);
bool convert_pick_size_keyword_intrinsic_size_keyword_pair(struct size_keyword_intrinsic_size_keyword_pair_list table, uint16_t index, struct size_keyword_intrinsic_size_keyword_pair *out, struct core_fault *error);
extern const struct overflow_list CONVERT_OVERFLOW;
bool convert_contains_fixed(enum layout_kind kind, const struct computed_style *style);
extern const struct style_position_list CONVERT_POSITION;
extern const struct style_justify_content_style_align_content_pair_list CONVERT_CONTENT;
// ---- engine/core-layout/src/drivers.rs ---------------------------------------------------------

struct solver_factory drivers_flex_mode_factory(enum drivers_flex_mode self, bool tier2);
struct solver_registry drivers_registry(bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error));
struct solver_registry core_layout_drivers_registry(bool tier2, bool grid, bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error));
struct frame_step button_flex_step(struct button_flex *self, struct step_context *ctx, struct job_budget *budget);
struct core_layout_driver drivers_measured(bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error));
struct core_layout_driver drivers_measured_false_true(bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error));
struct layout_driver *drivers_driver_all_without_inline(void);
struct layout_driver *drivers_driver_all_tier2(void);
// ---- engine/core-layout/src/flush.rs -----------------------------------------------------------

// UIKit draws the buttons. A test without a host has its rules.
#define UIKIT EXACT_IOS
// The distances on both sides of a button's title, in 1/64 px. AppKit's push cell and UIKit add
// 24 points to the title's width. From the first accessibility text size on, UIKit adds more,
// also around a title with a size of its own. `body` is the reader's text size.
int32_t flush_title_insets(float body);
struct button_chrome button_chrome_for_title(const struct computed_style *style, int32_t symbol_extent, int32_t insets);
struct i32_x3 button_chrome_dimensions(struct button_chrome self, int32_t height);
#if EXACT_IOS
// Take new distances beside the title of each button. Returns whether a button has them.
bool core_layout_driver_set_title_insets(struct core_layout_driver *self, int32_t insets);
#endif
bool core_layout_driver_flush_at(struct core_layout_driver *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *context, struct layout_checkpoints *slices, struct driver_stats *out, struct core_fault *error);
// ---- engine/core-layout/src/inline.rs ----------------------------------------------------------

struct shaped_run late_shaper_shape(struct late_shaper *self, const struct shape_request *req);
struct font_metrics late_shaper_metrics(struct late_shaper *self, struct font_instance font);
struct size_range_font_instance_pair_list late_shaper_fallback(struct late_shaper *self, struct slice text, const struct style_font_style *style, struct lang lang);
struct segmentation_option late_shaper_word_boundaries(struct late_shaper *self, struct slice text, struct lang lang);
struct shaper_capabilities late_shaper_capabilities(const struct late_shaper *self);
struct inline_state inline_state_new(struct shaper *shaper);
struct layout_driver *inline_finish_tier2(struct solver_registry reg);
// Attach a session-local host `Shaper` to a Tier-2 `CoreLayoutDriver` constructed by
// `driver_*_tier2` (`LLP 1236.000` D1, `P9`, `P12`).
bool inline_attach_shaper(struct layout_driver *driver, struct shaper *shaper, struct layout_driver **out, struct slice *error);
// Keep paragraphs requesting the host's hyphenation keyword on its measured label path. Other
// paragraphs continue to use the attached inline shaper.
bool inline_attach_shaper_with_label_breaks(struct layout_driver *driver, struct shaper *shaper, struct u16_option native_hyphens, struct layout_driver **out, struct slice *error);
// Full Tier-2 solver set (block + inline + flex + grid + `ButtonFrame` + measured leaves for
// controls/images) wired to a session-local host `Shaper` (`LLP 1186.003` D4, `P12`).
struct layout_driver *inline_driver_all_with_inline(struct shaper *shaper);
enum style_white_space inline_white_space(uint8_t code);
struct layout_unit inline_letter_spacing(float px);
enum style_overflow_wrap inline_overflow_wrap(uint8_t code);
// Convert a core `ComputedStyle` into a Tier-2 `exact_layout::TextStyle`.
struct style_text_style inline_text_style(enum layout_kind kind, const struct computed_style *style, struct lang lang);
struct lang core_layout_driver_language(struct core_layout_driver *self, struct language language);
bool core_layout_driver_is_tier2_text(struct core_layout_driver *self, enum layout_kind kind, const struct computed_style *style);
bool core_layout_driver_switch_paragraph(struct core_layout_driver *self, struct slot_id id, struct node_key key, enum layout_kind kind, const struct computed_style *style, struct core_fault *error);
bool core_layout_driver_uses_measured_leaf(struct core_layout_driver *self, enum layout_kind kind, const struct computed_style *style);
void core_layout_driver_sync_inline_text(struct core_layout_driver *self, struct node_key key, enum layout_kind kind, const struct computed_style *style, const struct driver_text *text);
bool core_layout_driver_sync_slot_inline_text(struct core_layout_driver *self, struct slot_id id, struct core_fault *error);
void core_layout_driver_sync_inline_style(struct core_layout_driver *self, struct slot_id id, struct node_key key, enum layout_kind kind, const struct computed_style *style);
// Synchronizes synthetic `Display::Inline` child nodes for multi-run Tier-2 styled spans
// (`set_text_runs`), reusing `layout/block`'s full CSS inline formatting context with
// transactional rollback (`P11`).
void core_layout_driver_sync_inline_text_runs(struct core_layout_driver *self, struct slot_id id, struct node_key key, enum layout_kind kind, const struct computed_style *style, const struct driver_text *fallback_text);
void core_layout_driver_record_inline_lines(struct core_layout_driver *self, struct slot_id slot, struct lines_id_option lines);
void core_layout_driver_clear_inline_lines(struct core_layout_driver *self, struct slot_id slot);
void core_layout_driver_clear_inline_run_children(struct core_layout_driver *self, struct slot_id slot);
void core_layout_driver_clear_inline_on_kind(struct core_layout_driver *self, struct slot_id id, struct node_key key, enum layout_kind kind, const struct computed_style *style);
struct env_revision core_layout_driver_inline_env_revision(struct core_layout_driver *self);
void core_layout_driver_set_inline_env_revision(struct core_layout_driver *self, uint64_t rev);
// ---- engine/core-layout/src/leaf.rs ------------------------------------------------------------

void leaf_round_unwrapped_width(int32_t *width, struct f32_x3_option points);
struct core_leaf core_leaf_with_natural(enum layout_kind kind, struct driver_text text, struct slice_option reservation, struct font_size font, struct f32_f32_pair_option natural, struct button_chrome_option button_chrome, struct text_source *measurer, struct leaf_asked *asked);
bool core_leaf_unwrapped(struct core_leaf *self, const struct text_source *measurer, struct measure_font font, struct measurement *out, enum leaf_failure *error);
// The displayed words on one line, without a reservation for other words.
bool core_leaf_words(struct core_leaf *self, const struct text_source *measurer, struct measure_font font, struct measurement *out, enum leaf_failure *error);
// The unwrapped width, height and baseline of text, where they need no further question.
bool core_leaf_unwrapped_text_with(struct core_leaf *self, struct typography_rows_option typography, struct owned_text_run_list_option runs, struct layout_unit_x3_option *out, enum leaf_failure *error);
bool core_leaf_measure_with(struct core_leaf *self, struct layout_unit_option_x2 known, struct typography_rows_option typography, struct owned_text_run_list_option runs, struct leaf_metrics *out, enum leaf_failure *error);
// Ask the host for the lines that fit while keeping the offered width for the box.
bool leaf_text_at_width(const struct driver_text *text, const struct text_source *measurer, struct measure_font font, int32_t width, bool (*reservation)(void *context, struct i32_i32_pair_option *out, enum leaf_failure *error), void *context, struct measurement *out, enum leaf_failure *error);
// Refuse a host's reply with a negative side or a baseline outside the text.
bool leaf_checked(struct measurement m, struct measurement *out, enum leaf_failure *error);
bool core_leaf_unwrapped_text(struct core_leaf *self, struct layout_unit_x3_option *out, enum leaf_failure *error);
bool core_leaf_text_offer(struct core_leaf *self, struct layout_unit_option width, struct layout_unit_x3_option *out, enum leaf_failure *error);
bool core_leaf_text_can_overflow(struct core_leaf *self);
int32_t core_leaf_first_line(struct core_leaf *self);
bool core_leaf_natural_block_is_final(struct core_leaf *self);
bool core_leaf_baseline_stays_in_box(struct core_leaf *self);
struct layout_unit_option core_leaf_width_invariant_from(struct core_leaf *self);
void core_leaf_reused_at(struct core_leaf *self, struct layout_unit w);
bool core_leaf_measure(struct core_leaf *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);
bool node_meta_owns_caption(const struct node_meta *self);
bool node_meta_leaf_key(const struct node_meta *self, struct node_key_option *out, struct core_fault *error);
bool core_layout_driver_keeps_line_lengths(struct core_layout_driver *self, enum layout_kind kind, const struct computed_style *style);
bool core_layout_driver_is_measured_leaf(enum layout_kind kind);
struct measure_leaf *core_layout_driver_make_leaf(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, const struct computed_style *style, const struct driver_text *text, bool markdown);
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
void core_layout_driver_refresh_text_leaves(struct core_layout_driver *self);
#endif
void core_layout_driver_refresh_leaf(struct core_layout_driver *self, struct slot_id id, struct node_key key);
void core_layout_driver_clear_text_runs(struct core_layout_driver *self, struct slot_id id);
bool core_layout_driver_set_slot_text_runs(struct core_layout_driver *self, struct slot_id id, struct owned_text_run_list_option runs, struct core_fault *error);
bool core_layout_driver_set_image_intrinsic(struct core_layout_driver *self, struct slot_id id, struct f32_f32_pair_option size, struct core_fault *error);
struct measure_leaf *leaf_typographic(struct core_leaf base, const struct computed_style *style);
bool core_layout_driver_apply_text_leaf(struct core_layout_driver *self, struct slot_id id, struct driver_text changed, bool had_runs, struct core_fault *error);
void core_layout_driver_releaf_stale_children(struct core_layout_driver *self, struct node_key parent_key);
// Select the extended measurement payload for a product with typography declarations.
bool leaf_with_typography(struct layout_driver *driver, struct layout_driver **out, struct slice *error);
bool leaf_with(struct layout_driver *driver, struct measure_leaf *(*attach)(struct core_leaf, const struct computed_style *), struct layout_driver **out, struct slice *error);
// ---- engine/core-layout/src/leaf/button.rs -----------------------------------------------------

#if EXACT_BUTTON_METRICS
bool button_has_custom_caption_style(const struct computed_style *style);
struct u32_x2_button_metrics_shared_pair_option button_configured(const struct computed_style *style, const struct text_source *source);
struct button_leaf button_leaf_new(struct u32_x2 configuration, struct button_metrics *metrics, struct slice title, struct slice_option titles, struct f32_f32_pair_option symbol);
bool button_leaf_try_new(struct u32_x2 configuration, struct button_metrics *metrics, struct slice title, struct slice_option titles, struct f32_f32_pair_option symbol, struct button_leaf *out, struct slice *error);
// The face of the title, grown to the largest one that a listed title needs. The title stays
// centred in it.
bool button_leaf_face(struct button_leaf *self, struct i32_option width, struct measurement *out, enum leaf_failure *error);
bool button_leaf_receipt(struct button_leaf *self, struct slice title, struct i32_option width, struct measurement *out, enum leaf_failure *error);
int32_t button_leaf_first_line(struct button_leaf *self);
bool button_leaf_natural_block_is_final(struct button_leaf *self);
bool button_leaf_measure(struct button_leaf *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);
#endif
// ---- engine/core-layout/src/leaf/field.rs ------------------------------------------------------

#if EXACT_HOST_APPKIT
void core_leaf_set_field_padding(struct core_leaf *self, const struct computed_style *style);
// The host's sample `m` with the `rows` and the padding of the author. The host counts the
// system's border into each answer. `ask` measures one or two lines.
bool core_leaf_field_in_border(struct core_leaf *self, struct measurement m, struct measure_font font, bool (*ask)(void *context, bool, struct measure_font, struct measurement *out, enum leaf_failure *error), void *context, struct measurement *out, enum leaf_failure *error);
#endif
// ---- engine/core-layout/src/leaf/fit.rs --------------------------------------------------------

int32_t typographic_leaf_units(struct typographic_leaf *self);
struct sized_text sized_text_new(struct core_leaf base, struct typography_rows_option typography, struct owned_text_run_list_option runs);
// The same text in another font, not yet measured.
struct core_leaf core_leaf_at(struct core_leaf *self, struct font_size font);
struct sized_text *fitting_leaf_resized(struct fitting_leaf *self, int32_t units);
bool fitting_leaf_shrunk(struct fitting_leaf *self, struct i32_x2 room, struct sized_text **out, enum leaf_failure *error);
bool fitting_leaf_text_can_overflow(struct fitting_leaf *self);
int32_t fitting_leaf_first_line(struct fitting_leaf *self);
bool fitting_leaf_natural_block_is_final(struct fitting_leaf *self);
bool fitting_leaf_baseline_stays_in_box(struct fitting_leaf *self);
bool fitting_leaf_measure(struct fitting_leaf *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);
// The size of a text in its settled box, or 0 for its own size, and its first baseline there.
struct i32_x2_option fit_settled(struct core_layout_driver *driver, const struct node_meta *meta);
struct measure_leaf *fit_attach(struct core_leaf base, const struct computed_style *style);
// The text as one that shrinks to its box, or its leaf again if its style does not ask for that.
bool fit_shrinking(struct core_leaf base, struct typography_rows_option typography, struct owned_text_run_list_option runs, const struct computed_style *style, struct measure_leaf **out, struct core_leaf *error);
// Select the text measurement of a product that declares `text-fit`, with its typography.
bool fit_with_text_fit(struct layout_driver *driver, struct layout_driver **out, struct slice *error);
// ---- engine/core-layout/src/leaf/reservation.rs ------------------------------------------------

// The ratio a replaced box falls back to while it has no natural one.
struct f32_x2_option reservation_auto_ratio(enum layout_kind kind, const struct computed_style *style);
// The author's padding above and below an AppKit field, in 1/64 px. A length that is only known
// later counts as none: the field is then taller than it has to be, and never cuts its text.
struct i32_x2 reservation_field_padding(enum layout_kind kind, const struct computed_style *style);
struct slice_option core_leaf_reservation(struct core_leaf *self);
struct f32_f32_pair_option core_leaf_natural(struct core_leaf *self);
// The `rows` of a text area, unless they are the two of its sample.
struct f32_option core_leaf_rows(struct core_leaf *self);
struct button_chrome_option core_leaf_button_chrome(struct core_leaf *self);
// The natural ratio, else the one `aspect-ratio: auto <ratio>` names (CSS Sizing 4 §5.1): it
// holds an image's place until the image loads. The height of a document gives its frame no
// ratio.
struct f64_option core_leaf_ratio(struct core_leaf *self);
void core_leaf_set_authored_ratio(struct core_leaf *self, const struct computed_style *style);
// The other titles a native button can show.
struct slice_list core_leaf_sizing_titles(struct core_leaf *self);
// A text of a native button on one line, or in lines that fit in `room`.
bool core_leaf_title_text(const struct text_source *measurer, struct slice text, struct measure_font font, struct i32_option room, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
// Grow a native button's title to the largest one it can show.
void core_leaf_fit_sizing_titles(struct core_leaf *self, const struct text_source *measurer, struct measure_font font, struct i32_option room, struct i32_mut_x2 arg4);
bool core_leaf_reservation_bounds(struct core_leaf *self, const struct text_source *measurer, struct measure_font font, struct i32_i32_pair_option *out, enum leaf_failure *error);
#if EXACT_BUTTON_METRICS
// Whether captured metrics may miss a state of the button. The compiler then puts a blank title
// first.
bool reservation_uncaptured(struct slice reservation);
#endif
// The titles in a native button's reservation, without the empty ones.
struct slice_list reservation_titles(struct slice reservation);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
bool core_layout_driver_set_leaf_baseline(struct core_layout_driver *self, struct slot_id id, struct f32_option baseline, struct core_fault *error);
#endif
// Other reservations, such as a placeholder's, are no reason to search for a button's.
bool core_layout_driver_looks_for_titles(struct core_layout_driver *self);
// Keep the last face that a button's host reported and how much of it is not the title.
void core_layout_driver_set_face_room(struct core_layout_driver *self, struct slot_id symbol, struct f32_i32_pair_option room);
// The width that a button needs for the largest title it can show beside its symbol, and how much
// of that is not the title.
//
// The host measures the shown title and the symbol as one face and rounds that to pixels. What
// the last face had besides its title stays as it was while a new one agrees within a point, so a
// change of the title moves nothing beside the button.
struct f32_i32_pair_option core_layout_driver_fit_face(struct core_layout_driver *self, float face, struct f32_i32_pair_option old, struct slice_x2 arg3, struct font_size size, const struct computed_style *style);
bool core_layout_driver_set_leaf_reservation(struct core_layout_driver *self, struct slot_id id, struct slice_option reservation, struct core_fault *error);
// ---- engine/core-layout/src/leaf/select.rs -----------------------------------------------------

#if EXACT_SELECT_CONTROL
void core_layout_driver_refresh_select(struct core_layout_driver *self, struct slot_id id, struct node_key key);
// Each option can become the title without changing the pop-up's size. The line under a title
// shows in the menu only.
struct slice_option core_layout_driver_option_labels(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind);
bool core_leaf_select_size(struct core_leaf *self, struct i32_x2 default_, struct measure_font font, struct i32_x2 *out, enum leaf_failure *error);
#endif
// ---- engine/core-layout/src/leaf/subtitle.rs ---------------------------------------------------

// The size of a subtitle without one of its own, and its `insets`, in points. `body` is the
// reader's text size.
struct f32_i32_x2_pair subtitle_metrics(bool appkit, uint32_t control, float body);
// UIKit's size for a subtitle without a size of its own, where the reader's text size is `body`.
float subtitle_points(float body);
// The subtitle of `button`. `title` holds both texts and keeps the first, whose font `title_font`
// is.
struct subtitle_option core_layout_driver_split_subtitle(struct core_layout_driver *self, const struct node_meta *button, struct builder *title, struct font_size_option *title_font);
void core_leaf_set_subtitle(struct core_leaf *self, struct subtitle subtitle);
// Grow a title and the insets around it to hold the subtitle one point below. The insets that the
// box adds are 0 here and stay so.
void core_leaf_add_subtitle(struct core_leaf *self, const struct text_source *measurer, struct i32_option room, struct i32_mut_x2 arg3, struct i32_x3 *chrome);
// ---- engine/core-layout/src/leaf/width_cache.rs ------------------------------------------------

struct layout_unit_option core_leaf_width_invariant_floor(struct core_leaf *self, struct typography_rows_option typo);
struct measurement_option core_leaf_cached_at_width(struct core_leaf *self, struct layout_unit w, struct typography_rows_option typo, bool runs_empty);
bool typographic_leaf_text_can_overflow(struct typographic_leaf *self);
int32_t typographic_leaf_first_line(struct typographic_leaf *self);
bool typographic_leaf_natural_block_is_final(struct typographic_leaf *self);
bool typographic_leaf_baseline_stays_in_box(struct typographic_leaf *self);
struct layout_unit_option typographic_leaf_width_invariant_from(struct typographic_leaf *self);
bool typographic_leaf_unwrapped_text(struct typographic_leaf *self, struct layout_unit_x3_option *out, enum leaf_failure *error);
void typographic_leaf_reused_at(struct typographic_leaf *self, struct layout_unit w);
bool typographic_leaf_measure(struct typographic_leaf *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);
// ---- engine/core-layout/src/lib.rs -------------------------------------------------------------

bool core_layout_set_member(struct slot_id_set *set, struct slot_id slot, bool present);
bool core_layout_captions_children(enum layout_kind kind);
struct node_key core_layout_slot_key(struct slot_id slot);
struct live_job_simple_tree_layout_releases *driver_job_deref(struct driver_job *self);
struct live_job_simple_tree_layout_releases *driver_job_deref_mut(struct driver_job *self);
bool core_layout_style_candidate(const struct computed_style *old, const struct computed_style *new);
// Return the job and its driver records to a queue the closing host can poll.
struct layout_releases core_layout_driver_own_retire(struct core_layout_driver self);
struct layout_releases_option core_layout_driver_detach(struct core_layout_driver *self);
// Complete one part of a turn's commit without issuing another turn. The records that undo the
// turn are discarded once the job has kept it, 32 a charge.
bool core_layout_driver_commit_step(struct core_layout_driver *self, struct job_budget *budget);
struct u64_option core_layout_driver_rollback_step(struct core_layout_driver *self, struct job_budget *budget);
// Each checkpoint can reclaim one batch. Any remainder stays with the session.
void core_layout_driver_poll_releases(struct core_layout_driver *self);
struct core_layout_driver core_layout_driver_new(struct solver_registry registry, struct node_key_bool_solver_pair_map *buttons);
// A box of the solvers for a slot: under `parent`, or a root in a viewport of its own, with its
// measured leaf and its button rule.
bool core_layout_driver_new_box(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, const struct computed_style *style, const struct driver_text *text, bool markdown, struct node_key_option parent, struct constraints space, struct node_key_node_key_option_computed_style_shared_triple *out, struct core_fault *error);
// Keep a box's record as it stood before the turn first changed it. A box the turn inserted keeps
// none: undoing the insertion drops it.
void core_layout_driver_save_meta(struct core_layout_driver *self, struct slot_id slot);
// The solvers' key of a slot's box; a caption has none.
struct node_key_option core_layout_driver_key_of(struct core_layout_driver *self, struct slot_id slot);
void core_layout_driver_set_abs(struct core_layout_driver *self, struct slot_id slot, bool is_abs);
void core_layout_driver_finish_turn(struct core_layout_driver *self);
struct style_box_style *core_layout_driver_viewport_box_style(struct core_layout_driver *self, struct constraints space);
bool core_layout_driver_restyle_slot(struct core_layout_driver *self, struct slot_id id, bool *out, struct core_fault *error);
bool core_layout_driver_styled_cached(struct core_layout_driver *self, enum layout_kind kind, const struct computed_style *style, struct computed_style *existing, struct computed_style_shared_style_box_style_shared_pair *out, struct core_fault *error);
// A box's computed style and the solvers' style of it, each shared with the boxes of its kind
// styled alike among the last few styled: the rows of a list hold one of each between them, and a
// style is converted once.
bool core_layout_driver_styled(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, const struct computed_style *style, struct constraints space, struct computed_style_shared_style_box_style_shared_pair *out, struct core_fault *error);
#if EXACT_LAYOUT_DIAGNOSTICS
struct slot_id_size_i32_i32_tuple_list core_layout_driver_inset_changes(struct core_layout_driver *self);
#endif
struct slot_id_core_fault_slice_triple_option core_layout_driver_refused(struct core_layout_driver *self);
struct pending_step core_layout_driver_layout_driver_retire(struct core_layout_driver *self);
void core_layout_driver_set_text_source(struct core_layout_driver *self, const struct text_source *source);
void core_layout_driver_begin(struct core_layout_driver *self);
void core_layout_driver_settle(struct core_layout_driver *self);
bool core_layout_driver_commit(struct core_layout_driver *self);
struct u64_option core_layout_driver_rollback(struct core_layout_driver *self);
bool core_layout_driver_mount(struct core_layout_driver *self, struct slot_id id, struct slot_id_option parent, enum layout_kind kind, const struct computed_style *style, struct slice text, struct constraints_option root_space, bool *out, struct core_fault *error);
bool core_layout_driver_unmount(struct core_layout_driver *self, struct slot_id id, bool *out, struct core_fault *error);
bool core_layout_driver_place_before(struct core_layout_driver *self, struct slot_id id, struct slot_id parent, struct slot_id_option before, struct core_fault *error);
bool core_layout_driver_set_style(struct core_layout_driver *self, struct slot_id id, const struct computed_style *style, struct core_fault *error);
bool core_layout_driver_set_and_retain_style(struct core_layout_driver *self, struct slot_id id, const struct computed_style *style, struct computed_style **out, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
bool core_layout_driver_set_button_symbol(struct core_layout_driver *self, struct slot_id id, struct slice source, bool *out, struct core_fault *error);
#endif
bool core_layout_driver_set_text(struct core_layout_driver *self, struct slot_id id, struct slice text, bool *out, struct core_fault *error);
bool core_layout_driver_set_kind(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, struct core_fault *error);
bool core_layout_driver_set_markdown(struct core_layout_driver *self, struct slot_id id, bool enabled, bool *out, struct core_fault *error);
bool core_layout_driver_set_text_runs(struct core_layout_driver *self, struct slot_id id, struct owned_text_run_list_option runs, struct core_fault *error);
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
bool core_layout_driver_button_symbol_missing(struct core_layout_driver *self, struct slot_id id);
#endif
bool core_layout_driver_set_intrinsic_size(struct core_layout_driver *self, struct slot_id id, struct f32_f32_pair_option size, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
bool core_layout_driver_set_native_baseline(struct core_layout_driver *self, struct slot_id id, struct f32_option baseline, struct core_fault *error);
#endif
bool core_layout_driver_set_text_reservation(struct core_layout_driver *self, struct slot_id id, struct slice_option reservation, struct core_fault *error);
bool core_layout_driver_set_table_span(struct core_layout_driver *self, struct slot_id id, bool row, struct u32_option span, struct core_fault *error);
bool core_layout_driver_set_insets(struct core_layout_driver *self, struct i32_x4 values, struct core_fault *error);
bool core_layout_driver_set_root_font(struct core_layout_driver *self, struct body_font body, bool *out, struct core_fault *error);
bool core_layout_driver_set_env(struct core_layout_driver *self, const struct env_layout_env *env, struct core_fault *error);
struct i32_x4_i32_option_x4_pair core_layout_driver_scroll_padding(struct core_layout_driver *self, struct slot_id id);
void core_layout_driver_set_owner(struct core_layout_driver *self, struct slot_id id, struct owner_block_option owner, struct i32_i32_option_pair_option container);
struct slot_id_view_regions_map_option core_layout_driver_view_regions(struct core_layout_driver *self);
void core_layout_driver_set_view_regions(struct core_layout_driver *self, struct slot_id id, struct view_report report);
bool core_layout_driver_set_covered(struct core_layout_driver *self, struct slot_id id, bool covered, struct core_fault *error);
bool core_layout_driver_set_aside(struct core_layout_driver *self, struct slot_id page, bool aside, struct core_fault *error);
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
void core_layout_driver_remeasure_text(struct core_layout_driver *self);
#endif
void core_layout_driver_set_native_button_sizing(struct core_layout_driver *self, bool enabled);
bool core_layout_driver_constrain_root(struct core_layout_driver *self, struct slot_id id, struct constraints space, struct core_fault *error);
bool core_layout_driver_flush(struct core_layout_driver *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *context, struct driver_stats *out, struct core_fault *error);
bool core_layout_driver_flush_sync(struct core_layout_driver *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *context, struct driver_stats *out, struct core_fault *error);
struct slice_option core_layout_driver_glyph_lines(struct core_layout_driver *self, struct slot_id id);
struct slice_option core_layout_driver_glyph_lines_styled(struct core_layout_driver *self, struct slot_id id, uint8_t default_decorations);
void core_layout_driver_set_env_revision(struct core_layout_driver *self, uint64_t rev);
struct i32_option core_layout_driver_tight_text_width(struct core_layout_driver *self, struct slot_id id, int32_t max_width, int32_t precision);
void core_layout_driver_drop(struct core_layout_driver *self);
// ---- engine/core-layout/src/math.rs ------------------------------------------------------------

struct math_env math_env_from_env_layout_env_ref(const struct env_layout_env *document);
const struct env_layout_env *math_env_deref(const struct math_env *self);
double math_env_rem(const struct math_env *self, double amount);
struct u8_option math_env_physical(const struct math_env *self, uint8_t edge);
struct f64_option math_env_depth(const struct math_env *self, uint8_t edge);
float math_narrow_px(double v);
struct length_value_option math_clamp_px(float v, bool signed_);
float math_vp_basis(enum viewport_axis axis, struct f32_x2 vp);
struct f64_option_option math_px_leaf(struct math_op op, const struct math_env *env);
// The operation at `idx`, with the binding's number as its amount where it takes one.
struct math_op_option math_operation(struct math_op_list ops, uint16_t idx, const struct math_env *env);
struct f64_option math_eval_scalar(struct math_op_list ops, uint16_t idx, const struct math_env *env);
struct font_calculation_option math_eval_font_ops(struct math_op_list ops, uint16_t root, double input_px, struct f32_x2 viewport, float root_font, float parent);
struct calc_expression math_linear(double percent, double px);
struct calc_value_option math_eval_calc(struct math_op_list ops, uint16_t idx, const struct math_env *env);
// Evaluate a slice of `MathOp`s rooted at `root` under `env` (`#![no_std]`, single evaluator
// shared by dynamic `exact-core-link` and static `MathTable`, `P11`).
struct length_value_option math_eval_ops(struct math_op_list ops, uint16_t root, struct math_env env, bool signed_, struct calc_id (*intern_calc)(void *context, struct calc_value), void *context);
struct i8_size_pair_option math_scalar_check(struct math_op_list ops, uint16_t idx, bool *percent);
struct length_value_option math_expression(struct math_op_list ops, uint16_t root, const struct math_env *env, bool signed_, struct calc_id (*intern_calc)(void *context, struct calc_value), void *context);
// The height a font declares for its lines, or that of a line in its first available face with
// the room before the next one.
struct f64_option math_line_height(const struct text_source *source, struct font_size font);
// Resolve `lh` in a driver that `with_math` prepared. Without a length in `lh`, nothing measures
// a line.
bool math_with_lines(struct layout_driver *driver, struct layout_driver **out, struct slice *error);
// Attach a CSS math/environment length resolver to a `CoreLayoutDriver` or terminal driver.
// Non-core custom drivers (e.g. test doubles) are returned unchanged.
bool math_with_math(struct layout_driver *driver, struct length_value_option (*resolver)(uint32_t, struct math_env, bool, struct calc_id (*)(void *context, struct calc_value), void *), struct layout_driver **out, struct slice *error);
bool math_has_math(const struct computed_style *style);
bool core_layout_driver_resolve_before_extension(struct core_layout_driver *self, struct u32_f64_pair arg1, bool signed_, struct length_value initial, struct size_option padding, struct i32_x4 by, struct length_value_i32_option_pair *out, struct core_fault *error);
struct f32_x2 core_layout_driver_viewport_px(struct core_layout_driver *self);
bool core_layout_driver_update_safe_area(struct core_layout_driver *self, struct i32_x4 values, struct core_fault *error);
void core_layout_driver_set_math_tracked(struct core_layout_driver *self, struct slot_id slot, bool present);
// Whether `style` has a calculation, which is noted for `slot` with the font that its `lh` reads.
// A line of a field is a line of its text, without the height of the editor.
bool core_layout_driver_track_math(struct core_layout_driver *self, struct slot_id slot, const struct computed_style *style);
// Solve lengths again after the host's faces have changed.
void core_layout_driver_restyle_lines(struct core_layout_driver *self);
void core_layout_driver_commit_math(struct core_layout_driver *self);
void core_layout_driver_rollback_math(struct core_layout_driver *self);
bool core_layout_driver_update_root_font(struct core_layout_driver *self, struct body_font root, bool *out, struct core_fault *error);
bool core_layout_driver_update_env(struct core_layout_driver *self, const struct env_layout_env *next, struct core_fault *error);
bool core_layout_driver_restyle_math_nodes(struct core_layout_driver *self, struct core_fault *error);
// ---- engine/core-layout/src/modal.rs -----------------------------------------------------------

// The box a root is laid out in: its viewport, positioned so that it is the containing block of a
// box with no positioned box above it.
struct style_box_style modal_viewport_style(struct constraints space);
struct slot_id_constraints_pair_option core_layout_driver_document(struct core_layout_driver *self, struct slot_id id);
// Dialogs fit the block axis. Popovers fit both axes.
bool core_layout_driver_fit_top_layer(struct core_layout_driver *self, struct style_box_style *out, enum layout_kind kind, struct constraints space, struct core_fault *error);
bool core_layout_driver_styled_for(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, const struct computed_style *style, struct computed_style_shared_style_box_style_shared_pair *out, struct core_fault *error);
bool core_layout_driver_apply_covered(struct core_layout_driver *self, struct slot_id id, bool covered, struct core_fault *error);
void core_layout_driver_set_viewport_space(struct core_layout_driver *self, struct constraints space);
struct style_box_style *core_layout_driver_dialog_viewport(struct core_layout_driver *self, struct slot_id id, struct constraints space);
// The document and its top-layer boxes each have a solver viewport.
bool core_layout_driver_resize_root(struct core_layout_driver *self, struct slot_id id, struct constraints space, struct core_fault *error);
// Reparent a mounted non-root box when its kind enters or leaves a top-layer kind.
bool core_layout_driver_reparent_modal(struct core_layout_driver *self, struct slot_id id, struct node_key key, enum layout_kind old_kind, enum layout_kind new_kind, struct core_fault *error);
struct layout_point core_layout_driver_dom_offset(struct core_layout_driver *self, struct slot_id slot, const struct node_meta *meta);
struct slot_id_option core_layout_driver_scene_slot(struct core_layout_driver *self, struct node_key_u32_pair key);
struct slot_id_option_bool_pair core_layout_driver_apply_geometry_op(struct core_layout_driver *self, const struct receipt_op *op, struct node_key root, bool layout_root);
// A solver's refusal under the name the author reads.
struct core_fault modal_refused(struct layout_refusal refusal);
// ---- engine/core-layout/src/observations.rs ----------------------------------------------------

bool observations_affects(const struct observations *self, struct slot_id id);
void core_layout_driver_record_padding(struct core_layout_driver *self, struct slot_id slot, struct i32_option_x4 limits);
struct i32_x4_i32_option_x4_pair_option core_layout_driver_settled_padding(struct core_layout_driver *self, struct slot_id slot);
void core_layout_driver_observe_query(struct core_layout_driver *self, struct slot_id slot);
bool core_layout_driver_refresh_queries(struct core_layout_driver *self, struct layout_checkpoints *slices, struct core_fault *error);
void core_layout_driver_record_owner(struct core_layout_driver *self, struct slot_id id, struct owner_block_option owner, struct i32_i32_option_pair_option container);
bool core_layout_driver_restyle_reader(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, const struct computed_style *style, struct computed_style_shared_style_box_style_shared_pair *out, struct core_fault *error);
void core_layout_driver_record_view_regions(struct core_layout_driver *self, struct slot_id id, struct view_report report);
void core_layout_driver_observe_reader(struct core_layout_driver *self, struct slot_id slot, bool regional, uint16_t view_edges);
void core_layout_driver_forget_observations(struct core_layout_driver *self, struct slot_id slot);
struct depths_option core_layout_driver_changed_depth(struct core_layout_driver *self, const struct observations *state, struct slot_id slot, struct owner_block_i64_i64_triple_option alloc, struct owner_block_i64_i64_triple_option local_box);
struct layout_point core_layout_driver_placed_box_offset(struct core_layout_driver *self, struct slot_id slot, const struct node_meta *meta);
struct owner_block_i64_i64_triple_option_padding_path_pair core_layout_driver_allocation(struct core_layout_driver *self, const struct observations *observations, struct slot_id slot, struct allocation_cache *cache, struct layout_checkpoints *slices);
bool core_layout_driver_refresh_observations(struct core_layout_driver *self, struct layout_checkpoints *slices, struct slot_id_list *dirty_emit, struct slot_id_u8_map *released, bool _last_pass, bool *out, struct core_fault *error);
int32_t expansion_shift(struct expansion self);
struct expansion_option core_layout_driver_observe_expansion(struct core_layout_driver *self, struct slot_id id, uint16_t policy);
bool core_layout_driver_expand_box(struct core_layout_driver *self, struct style_box_style *style, const struct computed_style *authored, struct expansion expansion, struct core_fault *error);
// ---- engine/core-layout/src/spacing.rs ---------------------------------------------------------

#if EXACT_APPLE
// The gaps that the solver adds itself. Every pair in a row has this one.
struct value_style_value_x2 spacing_gaps(struct value_style_value_x2 gap);
// `margin` and `points` more, unless it is `auto` or a calculation of the host's.
struct value_style_value_option spacing_longer(struct value_style_value margin, float points);
bool spacing_zero(struct value_style_value length);
// Whether what `meta` contains can meet the box above it and the box below it. To SwiftUI, a
// frame with a height is a box, and padding makes one on the side that has it.
struct bool_x2 spacing_open(const struct node_meta *meta);
// Whether a row or a column shows its neighbors what it contains, as SwiftUI's stacks do. They do
// not wrap.
bool spacing_stack(const struct node_meta *meta);
// The children of a stack that take room in it, from the top of a column to its bottom.
struct slot_id_node_meta_ref_pair_list core_layout_driver_stacked(struct core_layout_driver *self, const struct node_meta *meta);
// What `meta` shows the box above it and the box below it, `down` a column or in a row. A column
// shows what its first and last box show, and a row what its boxes show together.
struct spacing_edge_x2 core_layout_driver_edges(struct core_layout_driver *self, const struct node_meta *meta, bool down);
// Space `id`'s children, and those of each column that can see it, again at the next flush.
// Called on each side of an edit, so that a column that stops being one gives its space back.
void core_layout_driver_mark_spacing(struct core_layout_driver *self, struct slot_id id);
#endif
#if EXACT_APPLE && EXACT_HOST_APPKIT
// Space every such column again, at another number of pixels to a point.
void core_layout_driver_mark_all_spacing(struct core_layout_driver *self);
#endif
#if EXACT_APPLE
// The style that the solver gets for a box in such a column.
struct computed_style *core_layout_driver_spaced(struct core_layout_driver *self, struct slot_id id, struct computed_style *style);
void core_layout_driver_unmount_spacing(struct core_layout_driver *self, struct slot_id id);
// Give the boxes of each changed column their distances.
bool core_layout_driver_space_columns(struct core_layout_driver *self, const struct text_source *text, struct layout_checkpoints *slices, struct core_fault *error);
#endif
// ---- engine/core-layout/src/state.rs -----------------------------------------------------------

enum : size_t { FLUSH_MARKS_LIMIT = 16 };
void flush_marks_push(struct flush_marks *self, struct slot_id_list *slots, struct slot_id slot);
void flush_marks_drop(struct flush_marks *self);
struct layout_delta published_delta_to_delta(const struct published_delta *self, struct slot_id id);
// How far a scroll view's content continues to the left of its start, in 1/64 px. A box that no
// host scrolls keeps its start in view.
struct i32_option node_meta_travel_left(const struct node_meta *self);
struct root_meta *node_meta_root(struct constraints_option space, struct node_key_option viewport);
struct constraints_option node_meta_root_space(const struct node_meta *self);
struct node_key_option node_meta_viewport(const struct node_meta *self);
// Whether this box is in the top layer: a root that still has a parent.
bool node_meta_in_top_layer(const struct node_meta *self);
struct root_meta *node_meta_root_mut(struct node_meta *self);
// ---- engine/core-layout/src/table.rs -----------------------------------------------------------

// HTML UA default `border-spacing: 2px`.
#define TABLE_SPACING 2.0f
struct table_part_option table_part_of(enum layout_kind kind);
bool table_tables_affects(const struct table_tables *self, struct slot_id id);
void table_register_grid_and_table(struct solver_registry *reg);
void table_register_inline_grid_and_table(struct solver_registry *reg);
// Apply HTML UA `1px` cell padding on any side the author left unsaid (0 in terminal mode).
void table_apply_cell_padding(const struct computed_style *style, bool terminal, struct style_box_style *out);
struct table_tables *core_layout_driver_tables_mut(struct core_layout_driver *self);
struct f32_x2 core_layout_driver_spacing(struct core_layout_driver *self);
struct table_part_option core_layout_driver_part_of(struct core_layout_driver *self, struct slot_id slot);
// Whether an authored `display` makes a row group, row or cell a box like any other.
bool core_layout_driver_is_plain(struct core_layout_driver *self, struct slot_id part);
struct table_context_option core_layout_driver_table_context(struct core_layout_driver *self, struct slot_id slot);
struct slot_id_option core_layout_driver_table_of(struct core_layout_driver *self, struct slot_id slot);
// Whether a containing block of `table`, or one further up, is a flex container, a grid or a
// cell.
bool core_layout_driver_is_nested(struct core_layout_driver *self, struct slot_id table);
// A box's display or what it contains has changed, and with it what is nested in it.
void core_layout_driver_mark_nested_tables(struct core_layout_driver *self);
void core_layout_driver_table_on_mount(struct core_layout_driver *self, struct slot_id id, struct slot_id_option parent, enum layout_kind kind);
// Handle `place_before` when `parent` is a table container whose solver children are managed by
// table formation; returns `true` if handled here.
bool core_layout_driver_table_place_before(struct core_layout_driver *self, struct slot_id id, struct slot_id parent, struct slot_id_option before);
void core_layout_driver_table_on_style(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind);
void core_layout_driver_table_on_kind(struct core_layout_driver *self, struct slot_id id, enum layout_kind old_kind, enum layout_kind new_kind);
void core_layout_driver_table_set_span(struct core_layout_driver *self, struct slot_id id, bool row, struct u32_option span);
struct slot_id_list core_layout_driver_table_before_unmount(struct core_layout_driver *self, struct slot_id id, struct slot_id_option parent);
// Unflatten rows and groups before their parent's solver children become roots.
bool core_layout_driver_restore_table_parts(struct core_layout_driver *self, struct slot_id_list parts, struct core_fault *error);
struct node_key_list core_layout_driver_slot_keys(struct core_layout_driver *self, struct slot_id_list slots);
// The box of `slot`, unless it lies in the top layer and not in its parent.
struct node_key_option core_layout_driver_flow_key(struct core_layout_driver *self, struct slot_id slot);
void core_layout_driver_remove_anon_grid(struct core_layout_driver *self, struct node_key anon);
bool core_layout_driver_table_record_anon_placement(struct core_layout_driver *self, struct node_key key, struct layout_point_option offset);
// The table that places this cell, row or row group, past the boxes between them.
struct slot_id_option core_layout_driver_table_placing(struct core_layout_driver *self, struct slot_id slot);
// The nearest box with a slot that `meta` is placed in, and its offset there.
struct node_key_option_layout_point_pair core_layout_driver_placement_past_tables(struct core_layout_driver *self, const struct node_meta *meta);
struct u32_u32_pair core_layout_driver_cell_spans(struct core_layout_driver *self, struct slot_id slot);
struct slot_id_list core_layout_driver_dom_children_of(struct core_layout_driver *self, struct slot_id slot);
bool core_layout_driver_is_shown(struct core_layout_driver *self, struct slot_id slot);
struct formed_slot_id_table_placed_pair_list_pair core_layout_driver_form(struct core_layout_driver *self, struct slot_id table);
// Rebuild all stale table grids before the next layout pass.
bool core_layout_driver_refresh_tables(struct core_layout_driver *self, struct core_fault *error);
void core_layout_driver_set_solver_children(struct core_layout_driver *self, struct node_key parent_key, struct node_key_list desired);
// A change of environment or visibility can restyle a box without reforming its grid.
void core_layout_driver_apply_table_style(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind, const struct computed_style *style, struct style_box_style *out);
bool table_tracks_dom_children(enum layout_kind kind);
// ---- engine/core-layout/src/templates.rs -------------------------------------------------------

struct grid_track_size templates_breadth(struct templates_breadth value, float rem);
// This driver with a plan's track recipes, by template ID.
struct core_layout_driver core_layout_driver_with_tracks(struct core_layout_driver self, struct u32_templates_track_list_map templates);
bool templates_install(struct layout_driver *driver, struct u32_templates_track_list_map templates, struct layout_driver **out, struct slice *error);
// ---- engine/core-layout/src/terminal.rs --------------------------------------------------------

#define ROW_PX 16.0f
// Full solver set (block + flex + grid) with terminal cell-quantized borders, spaces, and button
// sizing (LLP 1211 D2).
struct layout_driver *terminal_driver_terminal(void);
// Select extended measurement typography on a terminal layout driver (LLP 1211 D2).
bool terminal_with_typography(struct layout_driver *driver, struct layout_driver **out, struct slice *error);
// Install grid track templates on a terminal layout driver while preserving cell quantization.
bool terminal_install_grid_templates(struct layout_driver *driver, struct u32_templates_track_list_map templates, struct layout_driver **out, struct slice *error);
// ---- engine/core-layout/src/text_edit.rs -------------------------------------------------------

enum : size_t { BYTES_PER_EDIT = 4096 };
struct slice driver_text_deref(const struct driver_text *self);
struct driver_text driver_text_from_owned(struct slice value);
bool driver_text_summarize(const struct driver_text *self, struct layout_checkpoints *slices, struct driver_text_option *out, struct core_fault *error);
// The hostless grid's measurement from the retained summary, in work bounded by its distinct line
// lengths: `None` where the text keeps no summary.
struct measurement_core_fault_result_option driver_text_measure(const struct driver_text *self, const struct text_source *source, struct measure_font font, int32_t width);
void histogram_push(struct histogram *self, struct slice part);
void histogram_finish_input(struct histogram *self);
bool histogram_compact(struct histogram *self);
bool text_copy_new(size_t len, bool grid, struct text_copy *out, struct core_fault *error);
bool text_copy_advance(struct text_copy *self, struct slice value);
struct driver_text text_copy_finish(struct text_copy self);
bool text_edit_poll(struct text_edit_option *pending, struct slice _call, struct slot_id _slot, struct slice value, const struct driver_text *previous, bool grid, struct driver_text_option_option *out, struct core_fault *error);
void text_edit_retire(struct text_edit self, const struct fragment_arena *arena);
// Captions and other unmeasured text only acquire a grid summary once promoted to measured text.
// The flush can yield while preparing it.
bool core_layout_driver_summarize_measured_text(struct core_layout_driver *self, struct layout_checkpoints *slices, struct core_fault *error);
// ---- engine/core-layout/src/undo.rs ------------------------------------------------------------

size_t undo_log_len(const struct undo_log *self);
bool undo_log_is_empty(const struct undo_log *self);
void undo_log_push(struct undo_log *self, struct driver_undo undo);
struct driver_undo_option undo_log_pop(struct undo_log *self);
void undo_log_settle(struct undo_log *self);
void undo_log_retire(struct undo_log self, const struct fragment_arena *arena);
// ---- engine/core-layout/src/unmount.rs ---------------------------------------------------------

// Restore eight table parts a call before removing the box, then orphan 64 children in the job,
// then eight made roots. Whether the unmount is complete; until it is, the driver takes no other
// call.
bool core_layout_driver_unmount_step(struct core_layout_driver *self, struct slot_id id, bool *out, struct core_fault *error);
#endif
