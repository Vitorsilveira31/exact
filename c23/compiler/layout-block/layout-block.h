// Resumable block and inline formatting (LLP 1186).
#ifndef COMPILER_LAYOUT_BLOCK_H
#define COMPILER_LAYOUT_BLOCK_H
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"
#include "../text/text.h"

struct bands_edges {
    struct layout_unit left;
    struct layout_unit right;
};

struct bands_band {
    struct bands_edges cover;
    struct bands_edges subtree;
    struct u32_x2 children;
};

struct bands_band_list {
    struct bands_band *at;
    uint32_t count, room;
};

struct band_tree {
    struct bands_band_list nodes;
};

struct bands {
    // Small inline buffer avoiding segment-tree allocation for <= SMALL_LIMIT exclusions.
    struct exclusion_rect_list small;
    struct band_tree tree;
    struct layout_unit_set bottoms;
    bool using_tree;
};

struct bands_edges_list_list {
    struct bands_edges_list *at;
    uint32_t count, room;
};

// The interval index combines floats at the same height. For a block the first float to narrow a
// gap matters, even among equal tops. Each level summarizes twice as many consecutive floats as
// the one below it.
struct float_starts {
    struct bands_edges_list_list levels;
    struct bands_edges all;
};

// Where one box stands among the gaps at its top.
struct gap_search {
    // The narrowest gap left to try.
    struct layout_unit min;
    // The widest gap tried, while a wider one is left.
    struct layout_unit_option tried;
    // The height known before the width, once a gap has given another.
    struct layout_unit_option own_height;
    // The gap that no later float ends is left, and comes last.
    bool open_left;
};

// The floats as independent boxes and lines read them, built when one asks.
struct float_index {
    // How many floats are indexed.
    size_t len;
    struct bands bands;
    struct float_starts starts;
    struct gap_search search;
};

// A frame whose solver refused to be built: it refuses at its first step.
struct button_refused {
    struct layout_refusal value;
};

// A question whose inline size is the button's fit-content size, not yet measured.
struct fitting {
    struct constraint_space space;
    bool measure;
    bool (*make)(void *context, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    void *make_context;
};

// A frame for a button around its own block, flex or grid frame.
struct button_frame {
    struct solver_frame *inner;
    struct fitting *fitting;
    bool checked;
    bool inline_labels;
};

// CSS Align 3 §5.1.1. The flow and its exclusions settle before a translation of the whole
// alignment subject. A block container's content alignment is safe whatever its overflow: content
// that overflows stays at the start edge, in a scroll container as in a visible box (the WPT
// reference `css-align/blocks/align-content-block-overflow-000`), and the distributed values fall
// back to `safe center` (CSS Align 3 §4.3).
struct content_alignment_alignment {
    struct i32_option divisor;
    struct layout_unit shift;
    size_t child;
    size_t positioned;
    size_t line;
    size_t coordinate;
};

enum stage : uint8_t {
    STAGE_CLEAR,
    STAGE_INTRINSIC,
    STAGE_BAND,
    STAGE_MARGIN_WIDTH,
    STAGE_LAYOUT,
    STAGE_RECEIVE,
    STAGE_EXPORT,
};

enum flow_inline_fit_kind : uint8_t {
    FLOW_INLINE_FIT_CHILD,
    FLOW_INLINE_FIT_MEASURE,
    FLOW_INLINE_FIT_MEASURE_ALIGNMENT,
    FLOW_INLINE_FIT_ALIGN_TO,
    FLOW_INLINE_FIT_FIT_CONTENT,
    FLOW_INLINE_FIT_STRETCH,
};
struct flow_inline_fit {
    enum flow_inline_fit_kind kind;
    union {
        // A definite block size asks for the automatic content minimum only.
        struct layout_unit_option measure;
        struct layout_unit align_to;
        struct layout_unit fit_content;
    };
};

enum self_position : uint8_t {
    SELF_POSITION_START,
    SELF_POSITION_CENTER,
    SELF_POSITION_END,
};

enum justify_kind : uint8_t {
    JUSTIFY_NORMAL,
    JUSTIFY_LEGACY,
    JUSTIFY_FIT,
};
struct justify {
    enum justify_kind kind;
    union {
        // Keep the block's used width and place overflow at inline-start.
        enum self_position legacy;
        // A positional alignment fits the content and can request safe overflow.
        struct {
            enum self_position first;
            bool second;
        } fit;
    };
};

struct layout_block_flow_child {
    struct node_key node;
    enum stage stage;
    struct constraint_space space;
    struct layout_sides m;
    struct margin_strut strut;
    bool bfc;
    bool float_;
    struct layout_unit_option clearance;
    // Clearance separates an empty block's margins or a float from the adjoining margin that
    // would otherwise move it.
    bool separates;
    size_t margin_probes;
    struct layout_unit_option previous_origin;
    struct layout_unit_option inherited_bottom;
    struct layout_unit base;
    struct layout_unit y;
    struct layout_unit x;
    size_t scan;
    struct layout_unit l;
    struct layout_unit r;
    bool band_closed;
    struct layout_unit_option next;
    struct layout_unit required;
    struct flow_inline_fit inline_fit;
    struct layout_unit_x2 inline_limits;
    struct layout_unit probe_height;
    struct layout_point export_origin;
    struct exclusion_rect_list exports;
    struct justify justify;
};

// Block and static alignment rules, linked only by a frame built with them
// (`BlockFrame::with_block_alignment`).
struct flow_alignment {
    struct justify (*block)(const struct step_context *, const struct style_box_style *, const struct style_box_style *);
    // The static rectangle in physical axes, given the parent's inline size.
    struct static_position_rect_option (*positioned)(const struct style_box_style *, const struct style_box_style *, struct layout_unit);
};

struct geometry_metrics {
    struct layout_sides padding;
    struct layout_point start;
    struct layout_unit_x2 edges;
    struct layout_unit_option_x2 size;
    struct bool_x2 definite;
    struct layout_unit_x2 min;
    struct layout_unit_x2 max;
    // An axis whose size the ratio derived and whose automatic minimum is the content
    // (css-sizing-4 §5.2): it grows to taller or wider content.
    struct bool_x2 grows;
    struct content_block_limits content_limits;
    struct layout_unit_option contained_block;
};

struct inline_span {
    struct node_key node;
    size_t next;
    struct size_option style;
};

struct inline_span_list {
    struct inline_span *at;
    uint32_t count, room;
};

struct layout_block_flow_child_option {
    bool some;
    struct layout_block_flow_child value;
};

struct batch_shaper {
    // The text the shaper's runs are of, and the bytes of a text shown after it that are
    // found equal to it so far.
    struct shape_paragraph_option text;
    size_t compared;
    struct copying *copying;
    struct failed_run *failed;
    struct shape_input_list pending;
    struct preparation_reply *preparation;
    struct shape_input_shaped_run_shared_shape_failure_result_option_map ready;
    struct shaper *services;
    struct text_orientation_option vertical_orientation;
    bool undefined_metrics;
    struct fragment_arena_option releases;
    struct font_instance_f32_pair_option em0;
    struct font_instance_f32_map em;
    struct font_instance_font_metrics_pair_option metrics0;
    struct font_instance_font_metrics_map metrics;
    uint64_t revision;
};

struct line_output {
    struct lines_line line;
    struct placed_text_range_list ranges;
    struct layout_point offset;
    size_t glyph;
    size_t atomic;
    size_t piece;
    // The line's inline content area, top and bottom from the line box's top, measured from
    // the engine's baselines.
    struct layout_unit_x2 block_extent;
    struct layout_unit_x2 inline_extent;
    struct size_layout_unit_x2_pair_option font_edges;
    // The next flow cell to visit, and the end of the line's cells.
    struct size_x2 cells;
    // The last glyphless or padded cell's font area.
    struct size_layout_unit_x2_pair_option cell_extent_cache;
    // Each positioned box on the line and its place's resolved bidi level, with `BOXED` when
    // an empty inline box stands before it on the line.
    struct node_key_u32_map out_of_flow;
    // An empty inline box has been met on the line.
    bool boxed;
    // The line holds only positioned boxes' places.
    bool placeholders;
    // The paragraph's direction on this line.
    enum types_direction direction;
    // Whether the places below have been read.
    bool places_read;
    // The inline positions of the line's positioned boxes, in visual order, read with it.
    struct i32_list places;
};

struct line_output_option {
    bool some;
    struct line_output value;
};

// The accumulated relative offset of each inline box of a paragraph, by box index and by node;
// empty when no inline box is relatively positioned (CSS 2 §9.4.3: the box and its contents move
// after the line is laid out, and its advance stays where it was).
struct shifts {
    size_t scanned;
    bool relative;
    struct layout_point_list by_box;
    struct node_key_layout_point_map by_node;
};

struct shifts_option {
    bool some;
    struct shifts value;
};

struct layout_block_flow_child_bool_pair {
    struct layout_block_flow_child first;
    bool second;
};

struct layout_block_flow_child_bool_pair_option {
    bool some;
    struct layout_block_flow_child_bool_pair value;
};

struct inline_paragraph {
    struct items_items items;
    struct items_items *minimum_items;
    struct style_text_style root_style;
    struct style_text_style_list *styles;
    // The styles on their way to the larger place `styles` has taken for them.
    struct style_text_style_list *moving;
    struct inline_span_list stack;
    struct node_key_size_pair_option atomic;
    struct node_key_size_pair_option shrink;
    struct layout_block_flow_child_option float_;
    // Float encountered inside an inline run during an intrinsic query: its source offset and
    // node key, accumulated into `inline_floats` rather than emitted as an atomic inline box.
    struct size_node_key_pair_option intrinsic_float;
    // Intrinsic floats encountered during this paragraph, in source order: `(source_offset,
    // node, contribution)` so `max-content` sums floats on the same line with their line text
    // and applies side-aware clearance.
    struct size_node_key_layout_unit_triple_list inline_floats;
    // Pre-paragraph active float run carried in from preceding block-level floats, consumed
    // by the first line in `max-content`.
    struct layout_unit_x2 leading_float_run;
    struct layout_unit leading_float_peak;
    struct node_key_size_size_triple_option text_cursor;
    struct node_key_fragment_id_map fragments;
    struct fragment_arena arena;
    struct node_key_u32_map piece_indices;
    struct prepared_prepared_option prepared;
    struct preparation_batch_shaper_preparation_reply_shared_pair *preparing;
    struct line_job job;
    bool min_pass;
    bool has_varying_atomic;
    struct size_size_pair_option min_filter;
    struct layout_unit intrinsic_width;
    struct batch_shaper shaper;
    bool waiting;
    size_t configured;
    size_t source;
    size_t committed;
    // Where the line in hand begins, and the gaps kept from what stands before it.
    struct line_start line_start;
    struct layout_unit_option bands_before;
    struct layout_point start;
    bool initialized;
    // The line in hand moved below a float.
    bool moved;
    struct line_output_option emit;
    struct balanced_lines *balanced;
    // By text style index: the inline boxes with block-axis padding or border that enclose
    // its text, each as the text style that gives its content area and the padding plus
    // border above and below it.
    struct size_size_layout_unit_x2_pair_list_map box_edges;
    struct shifts_option shifts;
    // The `calc()` vertical alignments, renumbered for the paragraph.
    struct calc_expression_list vertical_calc;
    // Floats with content before them in the paragraph, by source offset: each enters the
    // exclusion space when the line holding it is broken.
    struct size_node_key_pair_list deferred;
    // A deferred float being laid out, and whether the line job restarts after it.
    struct layout_block_flow_child_bool_pair_option placing;
    // The run was opened by its first box, which it takes whatever follows.
    bool opener;
    // In-flow inline content has been met in the run.
    bool inline_met;
    // Index of this inline run within its owning block frame.
    uint32_t run_index;
    // Default-deny gate (`LLP 1186.004` D3): remains `true` strictly for plain single-style
    // text runs with zero inline boxes, floats, positioned boxes, atomics, or `display:
    // contents` nodes.
    bool plain_cacheable;
    // Incremental O(1)-per-node digest of visited text node versions/epochs.
    uint64_t text_digest;
    // Deferred single leaf text node awaiting a `PreparedCoreCache` probe before copying.
    struct node_key_option deferred_text;
};

enum inline_step_kind : uint8_t {
    INLINE_STEP_WORK,
    INLINE_STEP_DONE,
};
struct inline_step {
    enum inline_step_kind kind;
    union {
        struct frame_step work;
    };
};

// The inline phase a frame built with inline formatting starts. What a frame with an inline phase
// keeps between its runs.
struct inline_held {
    struct balance_policy_option balance;
    // The look-ahead of the positioned boxes before a run, made and read only by a frame
    // registered with it.
    struct any lookahead;
};

struct clamped_paragraph {
    struct inline_paragraph first;
    uint32_t second;
};

// Sound O(1) cache key for strictly plain single-style text runs (`LLP 1186.004` D3,
// `1186/bounded-runs`).
struct prepared_cache_key {
    struct node_key block_node;
    uint32_t run_index;
    struct epoch block_epoch;
    uint64_t text_digest;
    size_t source_len;
    uint64_t env_revision;
    enum types_direction direction;
    uint64_t tab_size_bits;
};

struct lru_slot {
    struct prepared_cache_key key;
    struct prepared_core *core;
    size_t bytes;
    uint32_t prev;
    uint32_t next;
};

struct lru_slot_list {
    struct lru_slot *at;
    uint32_t count, room;
};

struct prepared_core_cache {
    struct node_key_u32_pair_size_map index;
    struct lru_slot_list slots;
    uint32_t head;
    uint32_t tail;
    size_t bytes;
    size_t max_bytes;
    struct node_key_u32_pair_set extra_runs;
};

enum block_rule_kind : uint8_t {
    BLOCK_RULE_RIGHT_TO_LEFT_PLACEMENT,
    BLOCK_RULE_RIGHT_TO_LEFT_OVERFLOW,
    BLOCK_RULE_ALIGNED_BLOCK_MARGINS,
    BLOCK_RULE_INLINE_STATIC_POSITION,
    BLOCK_RULE_PLACEHOLDER_PHANTOM_LINE,
    BLOCK_RULE_BLOCK_STATIC_POSITION_ON_LINE,
    BLOCK_RULE_BOX_BEFORE_BLOCK_PLACE,
    BLOCK_RULE_SPACE_BEFORE_PLACE_TRAILS,
    BLOCK_RULE_INLINE_FOLLOWS_CONTENTS,
    BLOCK_RULE_INLINE_BEFORE_PLACE_KEEPS_IT,
    BLOCK_RULE_PLACE_OPENS_ITS_RUN,
    BLOCK_RULE_INLINE_INSIDE_CONTENTS,
    BLOCK_RULE_CONTENTS_MAKES_NO_PLACE,
    BLOCK_RULE_LAST_PLACE_OPENS_ITS_RUN,
    BLOCK_RULE_PLACE_ALIGNED_ABOUT_ITS_POINT,
    BLOCK_RULE_PLACE,
    BLOCK_RULE_SAFE_START_HELD,
    BLOCK_RULE_CENTRED_SPACE_IN_CONTAINING_BLOCK,
    BLOCK_RULE_STATIC_RECTANGLE_FROM_ITS_START,
    BLOCK_RULE_STATIC_POSITION_IN_CONTAINING_BLOCK,
};
// A block rule a development build can leave out, so that a control family captured from the
// pinned browser shows which of its matched controls depend on it (LLP 1177.010 W1). A release
// build cannot leave one out.
struct block_rule {
    enum block_rule_kind kind;
    union {
        // A part of the text engine's place rule, in this frame's paragraphs.
        enum place_rule place;
    };
};

struct measured_block_frame;
// The inline formatting phase of one run of inline content, linked only by a frame built with it.
struct inline_phase {
    void *self;
    struct inline_step (*step)(void *, struct measured_block_frame *, const struct step_context *, struct job_budget *, struct bool_option (*)(void *context, struct layout_tree *, struct node_key), void *);
};

enum question_tag : uint8_t {
    QUESTION_TAG_LAYOUT,
    QUESTION_TAG_MEASURE,
    QUESTION_TAG_INTRINSIC,
};

enum layout_block_phase_kind : uint8_t {
    LAYOUT_BLOCK_PHASE_INIT,
    LAYOUT_BLOCK_PHASE_RESUME,
    LAYOUT_BLOCK_PHASE_RESUME_ANSWER,
    LAYOUT_BLOCK_PHASE_CHILDREN,
    LAYOUT_BLOCK_PHASE_MAX_MEASURE,
    LAYOUT_BLOCK_PHASE_NATURAL_WIDTH,
    LAYOUT_BLOCK_PHASE_INLINE,
    LAYOUT_BLOCK_PHASE_FLOW,
    LAYOUT_BLOCK_PHASE_INTRINSIC,
    LAYOUT_BLOCK_PHASE_ALIGN_CONTENT,
    LAYOUT_BLOCK_PHASE_POSITION,
    LAYOUT_BLOCK_PHASE_PUBLISH,
    LAYOUT_BLOCK_PHASE_RELEASE,
};
struct layout_block_phase {
    enum layout_block_phase_kind kind;
    union {
        struct node_key intrinsic;
    };
};

enum flow_child_kind : uint8_t {
    FLOW_CHILD_BOX,
    FLOW_CHILD_TEXT,
    FLOW_CHILD_ADVANCED,
    FLOW_CHILD_END,
};
struct flow_child {
    enum flow_child_kind kind;
    union {
        struct node_key box;
        struct node_key text;
    };
};

struct bubble {
    struct fragment_id fragment;
    struct layout_point offset;
    size_t index;
};

struct measured_block_frame {
    struct layout_unit_layout_unit_pair_list (*shape_bands)(struct exclusion_rect_list, struct layout_point, struct layout_unit, struct layout_unit, struct layout_unit);
    // What the inline phase keeps for the frame between its runs, held opaquely: the frame's
    // type names nothing of the text crates.
    struct any held;
    // The inline phase; none in a frame built without inline formatting.
    void (*inline_)(struct measured_block_frame *, const struct step_context *, struct node_key_option);
    // The look-ahead that places a positioned box beside inline content; none in a frame
    // whose plan positions no box.
    struct bool_option (*follows)(struct measured_block_frame *, const struct step_context *);
    struct shaper *font_services;
    enum question_tag kind;
    struct constraint_space space;
    struct geometry_metrics metrics;
    struct layout_block_phase phase;
    size_t index;
    uint32_t inline_run_index;
    // A block-level box in flow stands before the walk's position.
    bool after_block;
    struct layout_block_flow_child *child;
    struct inline_phase *paragraph;
    // Inline alignment of block-level and positioned children, when built in.
    const struct flow_alignment *justify;
    bool quirks_percentage_heights;
    struct fragment_arena_option arena;
    struct child_list children;
    // Rarely used float, out-of-flow, scroll, content-alignment, and contents state.
    struct block_extras *extras;
    struct layout_sum cursor;
    struct margin_strut leading;
    struct layout_unit resolved_leading;
    struct margin_strut pending;
    bool cleared_end_margin;
    bool adjoins;
    bool separate;
    bool has_content;
    bool preceding_block;
    bool own_text;
    struct layout_unit width;
    struct layout_unit height;
    struct baselines baselines;
    struct min_max_sizes intrinsics;
    struct layout_unit_x2 float_run;
    // Peak `float_run[0] + float_run[1]` reached across preceding floats that were cleared
    // before entering the next line/inline run.
    struct layout_unit float_run_peak;
    struct pending_lines *lines;
    struct layout_rect overflow;
    bool measured;
    bool independent;
};

struct block_frame {
    struct measured_block_frame flow;
    struct text_scan *text_checkpoint;
};

struct bubble_list {
    struct bubble *at;
    uint32_t count, room;
};

struct block_extras {
    // display: contents children being walked, with the next index in each.
    struct node_key_size_pair_list walk;
    struct fragment_id_list refs;
    struct fragment_id_option root;
    struct exclusion_space_id_option owned_exclusions;
    bool dirty_exclusions;
    struct exclusion_rect_list rects;
    struct float_index *float_index;
    // The top of the float that starts the earliest band a box or line has read.
    struct layout_unit_option bands_from;
    struct out_of_flow_list pending_oof;
    struct out_of_flow_list exported;
    struct positioned_box *position;
    struct bubble_list bubbles;
    struct layout_unit float_bottom;
    struct layout_unit_option float_top;
    uint8_t adjoining_floats;
    struct layout_unit_option_x2 clear_bottom;
    struct content_alignment_alignment alignment;
    struct scroll_content_option scroll_content;
    uint32_t shared_chunks;
    struct layout_block_resume_resuming *resume;
};

// Installed by the first inline line. Block flow without inline content has no line allocator,
// interner or coordinate translation to link.
struct pending_lines {
    void *self;
    void (*push)(void *, struct line_record);
    // The line being written.
    struct line_record *(*last_mut)(void *);
    struct lines_id_option (*publish)(void *, const struct fragment_arena *, struct job_budget *);
    bool (*shift_one)(void *, size_t *, size_t *, struct layout_unit);
    // Hands every line still held to the arena, which frees one a step.
    void (*retire)(void *, const struct fragment_arena *);
};

// A block's lines and the hash of what is written of them. A line is written only while it is the
// last, and a glyph once written does not change: what was written is hashed when the lines are
// next asked for, 256 parts of it at most, so no call hashes a line whole and publishing hashes
// what is left, 256 parts a charge. Shifted lines are hashed again there.
struct line_output_pending {
    struct line_record_list_list full;
    struct line_record_list last;
    struct lines_hash hash;
    // Publication of more than one chunk: the list being filled, and the lines still to move
    // into it, 256 a charge.
    /* std core::iter::adapters::flatten::Flatten */ void *gather;
    struct line_intern_option lookup;
};

// Logical-coordinate representation of an in-flow child's physical `Fragment` size and margins
// expressed in the parent block container's logical `[inline, block]` coordinate system.
struct logical_margins {
    struct layout_unit inline_low;
    struct layout_unit inline_high;
    struct layout_unit block_start;
    struct layout_unit block_end;
};

// A look-ahead: where its scan stands in flattened flow order and, once it has ended, what it
// found there. The answer stands for every positioned child the scan passed, so a run of
// positioned children is scanned once, whatever their parents.
struct look_ahead {
    // The `display: contents` elements the scan is inside below the walk's own, each with the
    // index of its next child.
    struct node_key_size_pair_list entered;
    // How many of the walk's `display: contents` elements the scan is still inside, and the
    // index it reads next there.
    size_t level;
    size_t at;
    // A positioned box ends the scan: a block-level box in flow stands before the child it
    // began at.
    bool next_only;
    // The parent of the child the scan began at.
    struct node_key parent;
    // Where the positioned boxes the scan read past stand, each a parent and an index among
    // its children, in flow order, and how many of them the walk has met: it meets them in
    // that order, and the scan answers for them alone.
    struct node_key_size_pair_list passed;
    size_t met;
    // Whether inline content stands where the scan ended.
    struct bool_option found;
    struct text_scan text_scan;
};

struct positioned_box {
    struct out_of_flow entry;
    enum solver solver;
    struct positioned_fit fit;
    struct layout_unit_option_x4 insets;
    struct layout_sides margin;
    struct positioning_container containing;
    bool started;
};

enum positioned_step_kind : uint8_t {
    POSITIONED_STEP_ASK,
    POSITIONED_STEP_PLACE,
};
struct positioned_step {
    enum positioned_step_kind kind;
    union {
        struct job_question ask;
        struct {
            struct fragment_id first;
            struct layout_point second;
        } place;
    };
};

enum resume_step_kind : uint8_t {
    RESUME_STEP_CONTINUE,
    RESUME_STEP_ASK,
    RESUME_STEP_DONE,
    RESUME_STEP_ABORT,
    RESUME_STEP_ERROR,
};
struct resume_step {
    enum resume_step_kind kind;
    union {
        struct job_question ask;
        struct {
            struct child_list first;
            struct layout_unit second;
            struct baselines third;
        } done;
        enum unit_diagnostic error;
    };
};

// Resumed block layout, held opaquely behind a trait object so binaries that never call `resume`
// link none of it (P9).
struct layout_block_resume_resuming {
    void *self;
    struct resume_step (*step)(void *, const struct step_context *, const struct geometry_metrics *, const struct constraint_space *);
    struct resume_step (*receive)(void *, const struct step_context *, const struct geometry_metrics *, struct fragment_id);
};

struct asking_child {
    struct node_key node;
    struct layout_sides m;
    struct margin_strut strut;
    bool bfc;
    struct layout_unit base;
};

struct asking_child_option {
    bool some;
    struct asking_child value;
};

struct layout_block_resume_resume {
    struct child_list list;
    size_t end;
    bool same_len;
    size_t index;
    struct layout_sum cursor;
    struct margin_strut pending;
    // State saved for the child currently being asked.
    struct asking_child_option asking;
};

struct preparation_reply {
    struct node_key node;
    struct fragment_arena releases;
    struct node_key_shape_input_pair_list outgoing;
    bool posted;
    struct shaped_run_shared_shape_failure_result_list answers;
};

// A reply as long as its run, on its way out of the store a part a poll: the paragraph takes its
// run by value, and the store keeps the one the host delivered.
struct copying {
    struct shape_input input;
    struct shaped_run *from;
    struct glyph_list glyphs;
    struct bool_list_option_x2 flags;
};

struct shaped_run_builder {
    struct glyph_list glyphs;
    struct bool_list_x2 flags;
};

struct shaped_run_builder_option {
    bool some;
    struct shaped_run_builder value;
};

// The deterministic answer after a failed reply. Count the glyphs before reserving their buffer
// so the final conversion to a boxed slice cannot resize it.
struct failed_run {
    struct shape_input input;
    struct deterministic_shaper shaper;
    size_t at;
    size_t count;
    struct shaped_run_builder_option result;
};

struct prepared_prepared_batch_shaper_pair {
    struct prepared_prepared first;
    struct batch_shaper second;
};

struct prepared_prepared_batch_shaper_pair_layout_refusal_result {
    bool ok;
    union {
        struct prepared_prepared_batch_shaper_pair value;
        struct layout_refusal error;
    };
};

// Paragraph analysis, shaping and width accumulation, retained between charges.
struct preparation_batch_shaper {
    struct prepared_prepared_batch_shaper_pair_layout_refusal_result task;
};

struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option {
    bool some;
    struct prepared_prepared_batch_shaper_pair_layout_refusal_result value;
};

struct i64_i64_bands_edges_triple {
    int64_t first;
    int64_t second;
    struct bands_edges third;
};

struct i64_i64_bands_edges_triple_option {
    bool some;
    struct i64_i64_bands_edges_triple value;
};

struct self_position_bool_pair {
    enum self_position first;
    bool second;
};

struct self_position_bool_pair_option {
    bool some;
    struct self_position_bool_pair value;
};

struct preparation_batch_shaper_preparation_reply_shared_pair {
    struct preparation_batch_shaper first;
    struct preparation_reply *second;
};

struct bands_edges_list {
    struct bands_edges *at;
    uint32_t count, room;
};

struct layout_block_resume_resume_option {
    bool some;
    struct layout_block_resume_resume value;
};

struct stage_option {
    bool some;
    enum stage value;
};

struct prepared_cache_key_option {
    bool some;
    struct prepared_cache_key value;
};

struct bands_edges_option {
    bool some;
    struct bands_edges value;
};

struct size_bands_edges_pair {
    size_t first;
    struct bands_edges second;
};

#include "support.h"

// ---- layout/api/src/fragment.rs ----------------------------------------------------------------

// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_lru_slot(const struct fragment_arena *self, struct lru_slot_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_lru_slot(struct lru_slot_list values);
// ---- layout/api/src/lines.rs -------------------------------------------------------------------

struct prepared_core_shared_option inline_cache_slot_with_if_present(const struct inline_cache_slot *self, struct prepared_core *(*f)(void *context, struct prepared_core_cache *), void *context);
struct prepared_core_shared_list inline_cache_slot_with_or_init(const struct inline_cache_slot *self, struct prepared_core_cache (*init)(void *context), void *init_context, struct prepared_core_shared_list (*f)(void *context, struct prepared_core_cache *), void *f_context);
// ---- text/engine/src/lines/prepare.rs ----------------------------------------------------------

bool preparation_batch_shaper_new(struct items_items items, struct style_text_style_list *styles, struct lines_settings settings, struct batch_shaper shaper, struct layout_unit_option basis, const struct calc_table *calc, struct available_option intrinsic, struct fragment_arena releases, struct preparation_batch_shaper *out, struct layout_refusal *error);
// One group of preparation steps or the next request to the host.
struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option preparation_batch_shaper_step(struct preparation_batch_shaper *self, struct job_budget *budget);
// ---- layout/block/src/bands.rs -----------------------------------------------------------------

enum : size_t { BANDS_SMALL_LIMIT = 16 };
// The gaps a line tries at one height before it takes the full width there. The search for them
// is one part of a poll, so a page of narrowing floats must not set its length.
enum : size_t { LINE_GAPS = 32 };
enum : uint32_t { BANDS_NONE = 4294967295u };
extern const struct bands_edges BANDS_EDGES_FREE;
struct bands_edges bands_edges_intersect(struct bands_edges self, struct bands_edges b);
struct layout_unit_layout_unit_pair bands_edges_clipped(struct bands_edges self, struct layout_unit origin, struct layout_unit low, struct layout_unit high);
bool bands_edges_crossed(struct bands_edges self);
bool bands_edges_misses(struct bands_edges self, struct layout_rect rect);
bool bands_edges_narrows(struct bands_edges self, struct bands_edges band);
struct bands_edges bands_edges_default(void);
struct bands_band bands_band_default(void);
void band_tree_insert(struct band_tree *self, int64_t top, int64_t bottom, struct bands_edges edges);
void band_tree_insert_at(struct band_tree *self, size_t idx, int64_t start, int64_t end, int64_t top, int64_t bottom, struct bands_edges edges);
struct layout_unit_option band_tree_last_obstruction(const struct band_tree *self, uint32_t idx, int64_t start, int64_t end, int64_t limit, struct bands_edges gap);
struct bands_edges band_tree_query(const struct band_tree *self, int64_t top, int64_t bottom);
enum : int64_t { START = -4294967296 };
enum : int64_t { BANDS_END = 4294967296ull };
void float_starts_append(struct float_starts *self, struct exclusion_rect_list rects);
// Find the longest prefix satisfying a monotone test on its inner edges. Skip aligned groups in
// descending size at each boundary.
struct size_bands_edges_pair float_starts_prefix(const struct float_starts *self, struct exclusion_rect_list rects, size_t i, struct bands_edges band, bool (*accept)(void *context, struct bands_edges), void *context);
bool float_starts_can_narrow(const struct float_starts *self, struct bands_edges band);
// Adds the last of `rects`, whose others are indexed.
void float_index_append(struct float_index *self, struct exclusion_rect_list rects);
// Whether no later float ends the gap between `top` and `bottom`.
bool float_index_is_open(const struct float_index *self, struct layout_unit top, struct layout_unit bottom);
// Whether a line from `top` to `bottom` had only one gap to take at its height, so that it passed
// over none.
bool float_index_is_only_gap(const struct float_index *self, struct exclusion_rect_list rects, struct layout_unit top, struct layout_unit bottom);
// The first `most` gaps a line can take from `top` to `bottom`, in the order it tries them, and
// then the widest. Each is wider than the one before.
struct layout_unit_layout_unit_pair_list float_index_line_gaps(const struct float_index *self, struct exclusion_rect_list rects, struct layout_point origin, struct layout_unit_x2 arg3, const struct lines_settings *settings, struct layout_unit_option from_top, size_t most);
struct bands_edges_option float_index_opening(const struct float_index *self, struct exclusion_rect_list rects, struct layout_rect area, struct layout_unit required, struct bands_edges band, struct layout_unit_option from_top);
void bands_add(struct bands *self, struct exclusion_rect e);
struct layout_unit_option bands_next_bottom(const struct bands *self, struct layout_unit y);
// Last bottom of a float above the probe that intrudes on `gap`. The gap already includes every
// float crossing `bottom`, so an obstruction ends at or above that boundary.
struct layout_unit bands_last_obstruction(const struct bands *self, struct layout_unit bottom, struct bands_edges gap);
// Innermost float edges over the half-open interval, in the coordinates the rectangles were added
// in.
struct bands_edges bands_edges(const struct bands *self, struct layout_unit top, struct layout_unit bottom);
// ---- layout/block/src/button.rs ----------------------------------------------------------------

// Prepare a button's computed style: a block or inline-block button centres its content; a flex
// or grid button keeps its formatting context.
bool button_configure_button_content(struct style_box_style *style, struct slice *error);
// Whether a button's automatic inline size fits its content (HTML §15.5.3): a block-level button,
// block, flex or grid, with an automatic inline size in block flow, neither floated nor
// positioned. Both adapters choose the frame by this one rule.
bool button_fits(const struct style_box_style *style, struct style_display_option parent);
struct frame_step button_refused_step(struct button_refused *self, struct step_context *arg1, struct job_budget *arg2);
struct solver_frame *button_build(bool (*make)(void *context, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error), void *context, const struct question_kind *kind);
// `fits` is `button_fits`; `make` builds the button's own solver frame (block, flex or grid) for
// a question.
struct button_frame button_frame_new(const struct question_kind *kind, bool fits, bool (*make)(void *context, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error), void *context);
// The block solver lays out this button's text, so a label may have any width, place or line
// limit that a text outside a button may have.
struct button_frame button_frame_with_inline_labels(struct button_frame self);
struct frame_step button_frame_step(struct button_frame *self, struct step_context *ctx, struct job_budget *budget);
// ---- layout/block/src/button_scope.rs ----------------------------------------------------------

// Refuse label contexts whose intrinsic or fragmentation offer cannot be resolved.
bool button_scope_check_button_contents(struct layout_tree *tree, struct node_key owner, struct layout_refusal *error);
// `check_button_contents` for a driver whose text the block solver lays out. A label is then an
// ordinary box, so only a fragmented one is refused.
bool button_scope_check_button_contents_with_inline_labels(struct layout_tree *tree, struct node_key owner, struct layout_refusal *error);
bool button_scope_check(struct layout_tree *tree, struct node_key owner, bool inline_labels, const struct style_box_style *(*read)(void *context, struct node_key), void *context, struct layout_refusal *error);
// ---- layout/block/src/content_alignment.rs -----------------------------------------------------

struct content_alignment_alignment content_alignment_alignment_new(const struct style_box_style *style);
bool content_alignment_alignment_is_active(const struct content_alignment_alignment *self);
bool content_alignment_alignment_begin(struct content_alignment_alignment *self, struct layout_unit free);
bool content_alignment_alignment_step(struct content_alignment_alignment *self, struct measured_block_frame *f, const struct step_context *ctx);
// ---- layout/block/src/flow.rs ------------------------------------------------------------------

struct self_position_bool_pair_option justify_position(struct justify self);
bool justify_fits_content(struct justify self);
// Plain left-to-right placement starts at the margin edge at any width.
bool justify_uses_width(struct justify self, const struct measured_block_frame *f, const struct style_box_style *child, struct writing parent);
extern const struct flow_alignment ALIGNMENT;
struct layout_unit flow_alignment_offset(struct self_position_bool_pair arg0, struct layout_unit spare);
// A frame without alignment rules refuses a box that requests an inline position or a positioned
// box that requests a block-axis position. At `display: contents`, link the parent's rule when
// scanning DOM edges. The wrapper's `float` and `position` have no effect on its children.
bool flow_requests_alignment(const struct style_box_style *child, const struct style_box_style *parent);
bool flow_in_flow(const struct style_box_style *child);
struct self_position_bool_pair_option flow_self_position(struct grid_alignment alignment, size_t physical, struct writing parent, struct writing child);
struct grid_alignment flow_resolved_alignment(const struct style_box_style *child, const struct style_box_style *parent);
// Whether a block carries an alignment: its own or its parent's inline alignment, a block-axis
// `align-self` or a `text-align` other than start. Read only by a development frame that leaves
// out the rule that such a block's margins adjoin as any block's do.
bool flow_aligned(const struct style_box_style *s, const struct style_text_style *text, struct justify justify);
bool flow_has_children(const struct step_context *ctx, struct node_key node);
bool measured_block_frame_rtl_placement(const struct measured_block_frame *self, struct writing writing);
bool measured_block_frame_margin_probe(const struct measured_block_frame *self);
bool measured_block_frame_hypothetical(const struct measured_block_frame *self);
bool layout_block_flow_child_new(struct measured_block_frame *f, const struct step_context *ctx, struct node_key node, struct layout_block_flow_child *out, enum unit_diagnostic *error);
bool layout_block_flow_child_align_ratio(struct layout_block_flow_child *self, const struct step_context *ctx, struct min_max_sizes_option content, enum unit_diagnostic *error);
void layout_block_flow_child_reset_band(struct layout_block_flow_child *self, const struct measured_block_frame *f);
void layout_block_flow_child_reject_band(struct layout_block_flow_child *self, struct measured_block_frame *f, struct layout_unit next, struct layout_unit width);
void layout_block_flow_child_fit_band(struct layout_block_flow_child *self, struct measured_block_frame *f, struct logical_margins lm, struct writing parent);
struct layout_unit layout_block_flow_child_band_capacity(const struct layout_block_flow_child *self, struct logical_margins lm);
// CSS 2 §10.3.3: auto inline margins share the space the band leaves, never below zero, and the
// offset runs from the container's inline-start edge, the right one when its direction is rtl.
struct layout_unit layout_block_flow_child_inline_offset(const struct layout_block_flow_child *self, const struct measured_block_frame *f, const struct step_context *ctx, struct layout_unit width);
void layout_block_flow_child_separate_margin(struct layout_block_flow_child *self, struct layout_unit start);
struct stage_option layout_block_flow_child_resolve_clearance(struct layout_block_flow_child *self, struct measured_block_frame *f, struct layout_unit lead, struct layout_unit start_margin, struct margin_strut_option through);
struct frame_step layout_block_flow_child_answer(struct layout_block_flow_child *self, struct measured_block_frame *f, const struct step_context *ctx);
struct frame_step layout_block_flow_child_step(struct layout_block_flow_child *self, struct measured_block_frame *f, const struct step_context *ctx);
// ---- layout/block/src/geometry.rs --------------------------------------------------------------

extern const struct layout_unit GEOMETRY_Z;
bool geometry_sides(struct length_value_x4 values, struct layout_unit_option basis, const struct calc_table *calc, struct layout_sides *out, enum unit_diagnostic *error);
// A calculated padding below zero is zero (CSS Values 4 §10.12).
bool geometry_paddings(const struct style_box_style *style, struct layout_unit_option basis, const struct calc_table *calc, struct layout_sides *out, enum unit_diagnostic *error);
bool geometry_block_margins(const struct style_box_style *style, struct layout_unit_option basis, const struct calc_table *calc, struct layout_sides *out, enum unit_diagnostic *error);
// The distance from the container's start edge to a horizontal ltr box: its start margin, or its
// automatic margins' share of the room it leaves (CSS 2 §10.3.3).
struct layout_unit geometry_margin_start(const struct style_box_style *s, struct layout_sides m, struct layout_unit inner, struct layout_unit width);
bool geometry_plain_align(struct grid_alignment a);
bool geometry_plain_justify_items(const struct style_box_style *s);
// Placement inputs shared by cold block layout and incremental row reuse.
bool geometry_plain_placement(const struct style_box_style *s);
struct margin_strut geometry_join(struct margin_strut a, struct margin_strut b);
struct margin_strut geometry_margin(struct margin_strut a, struct layout_unit b);
struct layout_unit geometry_sum(struct margin_strut s);
bool geometry_positioned(const struct style_box_style *s);
// Whether a block-level box's own style isolates its contents from outer floats. The parent can
// also isolate it, for example as a flex item.
bool geometry_separate(const struct style_box_style *s);
enum solver layout_block_geometry_solver(const struct style_box_style *s);
bool geometry_is_inline(const struct style_box_style *s);
struct layout_point geometry_point(struct layout_unit x, struct layout_unit y);
struct layout_point geometry_translate(struct layout_point p, struct layout_point d);
void geometry_extend_overflow(struct layout_rect *acc, struct layout_rect r, struct layout_point offset);
bool geometry_left(enum float_side side, enum types_direction dir);
bool geometry_clears(enum clear_side clear, bool on_left, enum types_direction dir);
// Whether a box of this height whose content is measured has the height its style or its parent
// gave it.
enum height_proof geometry_metrics_block_proof(const struct geometry_metrics *self, struct layout_unit height);
// The height that percentages of a table cell's `child` resolve against, as in the pinned
// browser: that of the cell's contents, `inner`, but the cell's own height for an image. A box
// that scrolls has no height yet while the row is sized.
struct layout_unit_option geometry_metrics_cell_basis(const struct geometry_metrics *self, const struct style_box_style *cell, const struct style_box_style *child, struct layout_unit_option inner, const struct calc_table *calc);
// The height a table cell sets for its contents. While its columns are measured, the percentages
// of every child resolve against it.
struct layout_unit_option geometry_metrics_cell_height(const struct geometry_metrics *self, const struct style_box_style *cell, const struct calc_table *calc);
// The border-box block bounds resolved in this layout offer.
struct layout_unit_x2 geometry_metrics_block_bounds(const struct geometry_metrics *self);
// HTML §15.3.12. The legend extends the block-start edge. Even a stretched fieldset must fit that
// edge, and only the remaining room supplies a percentage basis for the content.
struct layout_unit_layout_unit_pair geometry_metrics_reserve_legend(struct geometry_metrics *self, struct layout_unit border, struct layout_unit legend);
struct geometry_metrics geometry_metrics_column_content(struct layout_unit width);
bool geometry_metrics_new(const struct style_box_style *s, const struct constraint_space *sp, const struct calc_table *calc, struct geometry_metrics *out, enum unit_diagnostic *error);
struct layout_unit geometry_metrics_clamp(const struct geometry_metrics *self, size_t axis, struct layout_unit border);
struct layout_unit geometry_metrics_used(const struct geometry_metrics *self, size_t axis, struct layout_unit content);
bool geometry_metrics_inline_transfer(const struct geometry_metrics *self, const struct style_box_style *style, struct inline_transfer_option *out, enum unit_diagnostic *error);
bool geometry_metrics_inline_contribution_for(const struct geometry_metrics *self, const struct style_box_style *style, const struct constraint_space *space, const struct calc_table *calc, struct min_max_sizes content, struct min_max_sizes *out, enum unit_diagnostic *error);
struct layout_unit_option geometry_metrics_width_without_content(const struct geometry_metrics *self);
bool geometry_metrics_resolve_natural_width(const struct geometry_metrics *self, const struct style_box_style *style, const struct constraint_space *space, const struct calc_table *calc, struct min_max_sizes intrinsic, struct layout_unit_bool_pair *out, enum unit_diagnostic *error);
// Fit a box to its inline offer, which a ratio must not transfer to its height first.
bool geometry_metrics_fit_offer(const struct style_box_style *style, struct constraint_space space, const struct calc_table *calc, struct min_max_sizes_option content, struct layout_unit_bool_pair *out, enum unit_diagnostic *error);
struct min_max_sizes geometry_metrics_inline_contribution(const struct geometry_metrics *self, struct min_max_sizes content);
struct layout_unit_option geometry_metrics_inner(const struct geometry_metrics *self, size_t axis);
// The height that percentages of the children read, if it is known: that of a flex item measured
// at a given height is what it is given.
struct layout_unit_option geometry_metrics_child_block_basis(const struct geometry_metrics *self, const struct constraint_space *space);
// A block stretch fit excludes margins only at edges where the parent prevents collapse. The
// child's offset still uses its strut.
struct layout_unit_option geometry_metrics_flow_block_fit(const struct geometry_metrics *self, struct layout_unit_option basis, struct layout_unit start, struct layout_unit end);
bool geometry_metrics_can_collapse_end(const struct geometry_metrics *self);
// Whether a box of this height ends where its content does, not at a limit.
bool geometry_metrics_ends_at(const struct geometry_metrics *self, struct layout_unit height, struct layout_sum cursor);
// An intrinsic height limit measures content as for an automatic height. The actual height still
// governs which margins pass out.
bool geometry_metrics_measures_end_margin(const struct geometry_metrics *self);
bool geometry_metrics_empty(const struct geometry_metrics *self);
bool measured_block_frame_intrinsic_child_contribution(const struct measured_block_frame *self, const struct step_context *ctx, struct node_key n, struct min_max_sizes v, struct min_max_sizes *out, enum unit_diagnostic *error);
bool measured_block_frame_record_intrinsic_child(struct measured_block_frame *self, const struct step_context *ctx, struct node_key n, struct min_max_sizes v, enum unit_diagnostic *error);
struct frame_answer_layout_refusal_result_option geometry_try_answer_empty_block(const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
// ---- layout/block/src/inline.rs ----------------------------------------------------------------

// The paragraph of a run that starts at the frame's cursor.
struct inline_paragraph inline_start(struct measured_block_frame *f, const struct step_context *ctx, struct node_key_option text);
void inline_paragraph(struct measured_block_frame *f, const struct step_context *ctx, struct node_key_option text);
void inline_clamped_paragraph(struct measured_block_frame *f, const struct step_context *ctx, struct node_key_option text);
struct inline_step clamped_paragraph_step(struct clamped_paragraph *self, struct measured_block_frame *frame, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
struct inline_step inline_paragraph_inline_phase_step(struct inline_paragraph *self, struct measured_block_frame *f, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
struct inline_paragraph inline_paragraph_new(const struct step_context *ctx, struct layout_point start, struct node_key_option text, bool intrinsic, uint32_t run_index, bool walk_empty);
void inline_paragraph_text(struct inline_paragraph *self, struct slice s, size_t style);
void inline_paragraph_push(struct inline_paragraph *self, struct items_item_kind k, size_t style);
void inline_paragraph_bidi(struct inline_paragraph *self, const struct step_context *ctx, struct node_key n, size_t style, bool opening);
bool inline_paragraph_collect(struct inline_paragraph *self, struct measured_block_frame *f, const struct step_context *ctx, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context, struct frame_step_option *out, enum unit_diagnostic *error);
struct inline_step inline_paragraph_request(struct inline_paragraph *self, const struct step_context *ctx);
struct inline_step inline_paragraph_own_step(struct inline_paragraph *self, struct measured_block_frame *f, const struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
struct prepared_cache_key_option inline_paragraph_cache_key(struct inline_paragraph *self, const struct measured_block_frame *f, const struct step_context *ctx);
// A box with no padding, border or margin on any side, not positioned, none of whose inline
// children has an inline margin, another font or a shifted baseline, generates no box of its own:
// its rectangles are its contents' (the pinned browser's culled-inline controls).
bool inline_culled(const struct step_context *ctx, struct node_key n, struct layout_sides padding, struct layout_sides margin, bool *out, enum unit_diagnostic *error);
struct style_text_style inline_baseline(const struct style_text_style *style);
void inline_paragraph_drop(struct inline_paragraph *self);
// ---- layout/block/src/inline_cache.rs ----------------------------------------------------------

enum : uint32_t { NONE_SLOT = 4294967295u };
struct prepared_core_cache prepared_core_cache_default(void);
struct prepared_core_cache prepared_core_cache_with_max_bytes(size_t max_bytes);
void prepared_core_cache_link(struct prepared_core_cache *self, uint32_t prev, uint32_t next);
void prepared_core_cache_push_back(struct prepared_core_cache *self, uint32_t slot);
struct prepared_core *prepared_core_cache_get(struct prepared_core_cache *self, struct prepared_cache_key key);
// Inserts `core` under `key`, returning any replaced or LRU-evicted cores so the caller can
// retire them via `FragmentArena::retire_values` outside the arena borrow.
struct prepared_core_shared_list prepared_core_cache_insert(struct prepared_core_cache *self, struct prepared_cache_key key, struct prepared_core *core);
struct any prepared_core_cache_as_any_mut(struct prepared_core_cache *self);
void prepared_core_cache_evict_node(struct prepared_core_cache *self, struct node_key node, const struct fragment_arena *arena);
void prepared_core_cache_close(struct prepared_core_cache *self, const struct fragment_arena *arena);
// Mixes one text node's identity, epoch, and optional `TextVersion` into the run's O(1)
// incremental digest (`1186/bounded-runs`).
uint64_t inline_cache_mix_text_node(uint64_t digest, struct node_key node, struct epoch epoch, struct text_version_option version);
// ---- layout/block/src/lib.rs -------------------------------------------------------------------

struct layout_unit_option layout_block_alignment_baseline(enum style_display display, struct baselines baselines);
bool layout_block_block_factory(struct node_key arg0, const struct question_kind *kind, struct solver_frame **out, struct layout_refusal *error);
// Block flow for a tree that supplies all its text through measured leaves, with block and
// static-position alignment.
bool layout_block_block_factory_with_measured_leaves(struct node_key arg0, const struct question_kind *kind, struct solver_frame **out, struct layout_refusal *error);
// Indexes a few more floats. Returns whether any are left.
bool block_extras_index_floats(struct block_extras *self);
void block_extras_query_bands(struct block_extras *self, struct layout_unit y);
void block_extras_record_edges(struct block_extras *self, struct exclusion_rect e, struct layout_unit origin);
void block_extras_add_float(struct block_extras *self, struct exclusion_rect e, struct layout_unit origin);
struct block_frame block_frame_new(const struct question_kind *kind);
// The recording's integer line limit for a block containing only its own paragraph.
struct block_frame block_frame_with_paragraph_clamping(struct block_frame self);
// Metrics, fallback, segmentation and capabilities for this frame's host. Glyph requests still
// cross the job's ticketed batch boundary.
struct block_frame block_frame_with_font_services(struct block_frame self, struct shaper *host);
// Links inline alignment for block-level boxes and both axes of a positioned child's static
// rectangle (CSS Box Alignment 3 §6).
struct block_frame block_frame_with_block_alignment(struct block_frame self);
struct block_frame block_frame_with_inline_policies(struct block_frame self, struct layout_unit_layout_unit_pair_list (*bands)(struct exclusion_rect_list, struct layout_point, struct layout_unit, struct layout_unit, struct layout_unit), struct balance_policy_option balance);
struct measured_block_frame measured_block_frame_new(const struct question_kind *kind);
// Whether the frame applies a rule: always, but in a development frame that leaves it out.
bool measured_block_frame_applies(const struct measured_block_frame *self, struct block_rule rule);
bool measured_block_frame_intrinsic(const struct measured_block_frame *self);
struct layout_point measured_block_frame_origin(const struct measured_block_frame *self);
struct layout_unit measured_block_frame_cursor(const struct measured_block_frame *self);
struct block_extras *measured_block_frame_extras(struct measured_block_frame *self);
struct exclusion_rect_list measured_block_frame_rects(const struct measured_block_frame *self);
struct node_key_size_pair_list measured_block_frame_walk(const struct measured_block_frame *self);
struct scroll_content_option measured_block_frame_scroll_content(const struct measured_block_frame *self);
struct scroll_content *measured_block_frame_scroll_content_mut(struct measured_block_frame *self);
void measured_block_frame_hold(struct measured_block_frame *self, const struct step_context *ctx, struct fragment_id id);
struct layout_size measured_block_frame_border_box_size(const struct measured_block_frame *self, struct writing writing);
// The width that percentages inside resolve against. While the content is measured for the
// minimum of a width from the ratio, that width is not known.
struct layout_unit_option measured_block_frame_inline_basis(const struct measured_block_frame *self);
struct layout_unit_option_x2 measured_block_frame_child_percent_basis(const struct measured_block_frame *self);
bool measured_block_frame_column_content(const struct measured_block_frame *self);
struct constraint_space measured_block_frame_child_space(const struct measured_block_frame *self, const struct step_context *ctx, struct node_key n);
struct frame_step measured_block_frame_ask_box(const struct measured_block_frame *self, const struct step_context *ctx, struct node_key node, struct constraint_space space);
struct frame_step measured_block_frame_ask_intrinsic(const struct measured_block_frame *self, const struct step_context *ctx, struct node_key node);
struct frame_step measured_block_frame_intrinsic_question(const struct step_context *ctx, struct node_key node, const struct constraint_space *space);
struct exclusion_space_id_option measured_block_frame_exclusion_id(struct measured_block_frame *self, const struct step_context *ctx);
void measured_block_frame_place(struct measured_block_frame *self, const struct step_context *ctx, struct fragment_id id, struct layout_point offset);
void measured_block_frame_include_overflow(struct measured_block_frame *self, struct layout_rect r, struct layout_point offset);
void measured_block_frame_baseline(struct measured_block_frame *self, struct layout_unit_option first, struct layout_unit_option last, struct layout_unit y);
struct frame_step measured_block_frame_init(struct measured_block_frame *self, const struct step_context *ctx, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
struct frame_step measured_block_frame_natural_width_question(const struct step_context *ctx, struct node_key node, const struct constraint_space *space, const struct geometry_metrics *metrics);
bool measured_block_frame_set_natural_width(struct measured_block_frame *self, const struct step_context *ctx, struct min_max_sizes sizes, enum unit_diagnostic *error);
void measured_block_frame_complete_flow(struct measured_block_frame *self, const struct step_context *ctx);
void measured_block_frame_after_flow(struct measured_block_frame *self, const struct step_context *ctx);
// Visit at most one contents edge per frame step. Its anonymous text precedes its element
// children in the parent's flow (CSS Display 3 §2.5).
struct flow_child measured_block_frame_peek(struct measured_block_frame *self, const struct step_context *ctx, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
// Whether a positioned box's hypothetical static box is inline-level (CSS 2.2 §10.3.7): it opens
// an inline run where none is open, its place decided with the run's lines. A line that holds
// only such boxes is a phantom line (CSS 2 §9.4.2).
bool measured_block_frame_inline_place(const struct measured_block_frame *self, const struct style_box_style *s);
// The static-position rectangle of a block-level positioned box in an inline run carries
// alignment about the point where it stands. A frame built without the alignment rules refuses a
// box that asks for one, as it does outside a run.
bool measured_block_frame_place_alignment(const struct measured_block_frame *self, const struct step_context *ctx, struct node_key n, struct static_position_rect_option *out, struct layout_refusal *error);
// Whether a positioned child met outside an inline run opens one: an inline-level one does, and a
// block-level one that inline content follows, which is then in that content's run. The
// look-ahead is selected at registration: without it a frame with an inline phase opens a run
// whose phase refuses the box by name, and a frame without one refuses the content that follows
// where it meets it. Nothing while the look-ahead has siblings to read.
struct bool_option measured_block_frame_opens_line(struct measured_block_frame *self, const struct step_context *ctx, struct node_key n);
void measured_block_frame_bump(struct measured_block_frame *self);
struct frame_step measured_block_frame_next(struct measured_block_frame *self, const struct step_context *ctx, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
struct frame_step measured_block_frame_advance(struct measured_block_frame *self, struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
bool block_frame_prepare_for_pool(struct block_frame *self);
bool block_frame_recycle(struct block_frame *self, struct node_key node, const struct question_kind *kind);
bool block_frame_allows_cold_inline_dispatch(const struct block_frame *self);
void block_frame_finished_children(const struct block_frame *self, struct completed_children run);
bool block_frame_resume(struct block_frame *self, const struct saved_children *saved);
struct frame_answer_layout_refusal_result_option block_frame_try_answer_inline(const struct block_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
struct frame_answer_layout_refusal_result_option block_frame_try_answer_cold_inline(const struct block_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct frame_step block_frame_step(struct block_frame *self, struct step_context *ctx, struct job_budget *budget);
bool measured_block_frame_prepare_for_pool(struct measured_block_frame *self);
bool measured_block_frame_recycle(struct measured_block_frame *self, struct node_key _node, const struct question_kind *kind);
struct frame_answer_layout_refusal_result_option measured_block_frame_try_answer_inline(const struct measured_block_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
bool measured_block_frame_allows_cold_inline_dispatch(const struct measured_block_frame *self);
void measured_block_frame_finished_children(const struct measured_block_frame *self, struct completed_children run);
bool measured_block_frame_resume(struct measured_block_frame *self, const struct saved_children *saved);
struct frame_answer_layout_refusal_result_option measured_block_frame_try_answer_cold_inline(const struct measured_block_frame *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct frame_step measured_block_frame_step(struct measured_block_frame *self, struct step_context *ctx, struct job_budget *budget);
struct frame_step measured_block_frame_step_with_text(struct measured_block_frame *self, struct step_context *ctx, struct job_budget *budget, struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);
void measured_block_frame_drop(struct measured_block_frame *self);
// ---- layout/block/src/line_output.rs -----------------------------------------------------------

// The parts of its lines a call hashes without a charge: what one step of a line writes, and the
// rest of a line of ordinary length.
enum : size_t { LINE_OUTPUT_PARTS = 256 };
size_t line_output_pending_len(const struct line_output_pending *self);
// Hashes the first `lines` lines where they are not yet, `left` parts at most; whether all of
// them are.
bool line_output_pending_hashed(struct line_output_pending *self, size_t lines, size_t *left);
// Hashes what was written since the lines were last asked for, `PARTS` parts of it at most: the
// lines before the last, and then the last line's glyphs. A line that holds more than that beside
// its glyphs is caught up with by the calls that follow, and by its publication.
void line_output_pending_written(struct line_output_pending *self);
void line_output_pending_push(struct line_output_pending *self, struct line_record record);
struct line_record *line_output_pending_last_mut(struct line_output_pending *self);
struct lines_id_option line_output_pending_publish(struct line_output_pending *self, const struct fragment_arena *arena, struct job_budget *budget);
void line_output_pending_retire(struct line_output_pending *self, const struct fragment_arena *arena);
bool line_output_pending_shift_one(struct line_output_pending *self, size_t *index, size_t *coordinate, struct layout_unit dy);
bool shifts_advance(struct shifts *self, const struct measured_block_frame *f, const struct step_context *ctx, const struct prepared_prepared *prepared, bool *out, enum unit_diagnostic *error);
struct layout_point shifts_cell(const struct shifts *self, const struct prepared_prepared *prepared, size_t cell);
struct layout_point shifts_node(const struct shifts *self, struct node_key node);
// `placeholders` says the line holds nothing but positioned boxes' places: like a line of only
// empty inline boxes, it is a phantom line (CSS 2 §9.4.2), zero-height and not in the flow.
struct line_output line_output_new(struct measured_block_frame *f, struct lines_line line, struct layout_point offset, struct layout_unit inline_shift, bool placeholders, enum types_direction direction);
void line_output_publish_overflow(const struct line_output *self, struct measured_block_frame *f, const struct step_context *ctx);
bool line_output_step(struct line_output *self, struct measured_block_frame *f, const struct step_context *ctx, struct node_key_fragment_id_map fragments, struct node_key_u32_map *piece_indices, const struct prepared_prepared *prepared, struct size_size_layout_unit_x2_pair_list_map box_edges, const struct shifts *shifts, struct shaper *shaper, struct job_budget *_budget, bool *out, enum unit_diagnostic *error);
// CSS 2.2 §10.3.7: the static position of a positioned box on this line is the corner of its
// hypothetical box. An inline-level one sits at its place in the line, at the line box's top, its
// inline start on the side its resolved bidi level reads from. A block-level one starts at the
// container's inline-start content edge, below the line when in-flow content precedes it there,
// as the pinned browser places it.
struct layout_point_writing_pair line_output_static_position(const struct line_output *self, const struct measured_block_frame *f, const struct step_context *ctx, struct node_key node, struct layout_point at);
// ---- layout/block/src/logical.rs ---------------------------------------------------------------

// Convert between distances from line-over and block-start. In both vertical modes line-over is
// on the right (CSS Writing Modes 4 §6.3).
struct layout_unit logical_line_offset(enum types_writing_mode mode, struct layout_unit span, struct layout_unit offset);
struct layout_unit_x2_x2 logical_physical_axis_sides(struct writing writing, struct layout_sides s);
// Block flow uses inline-low as x and block-start as y, including for RTL.
struct layout_sides logical_flow_sides(struct writing writing, struct layout_sides s);
struct bool_x2 logical_flow_reverse(struct writing writing);
// Whether `child` has a perpendicular block axis relative to `parent`.
bool logical_is_orthogonal(struct writing parent, struct writing child);
struct logical_margins logical_margins_from_physical(struct writing writing, struct layout_sides m);
// A physical shift in block flow's coordinates, before vertical placement.
struct layout_point logical_physical_shift_to_logical(struct writing writing, struct layout_point delta);
// Convert offsets once the final block size and content alignment are known.
void logical_finalize_vertical_flow(struct writing writing, struct layout_size parent_physical, struct child_list *children, struct out_of_flow_list *pending_oof, const struct fragment_arena *arena, struct layout_tree *tree);
// Flow bounds include margins and end padding at the unshifted position. Visual and positioned
// contributions use the final child placements.
struct layout_rect_scroll_geometry_shared_pair logical_rebuild_vertical_overflow_and_scroll(struct scroll_content_option flow, const struct style_box_style *style, struct layout_size parent_physical, const struct child_list *children, const struct fragment_arena *arena, struct layout_tree *tree);
// ---- layout/block/src/lookahead.rs -------------------------------------------------------------

// The look-ahead a frame keeps, in the place it keeps what its inline phase holds between runs.
struct any *lookahead_kept(struct any *held);
// Whether inline content follows the positioned child at the walk's position before a block-level
// box, a float or the end, or nothing while the scan has siblings to read: it reads one a frame
// step, each charged by the job, and each once a run of positioned children. Inline content is an
// in-flow inline-level box or a `display: contents` element's text, and no positioned box of
// either level; such an element's children are read as its parent's whatever its own `position`
// (CSS Display 3 §2.5), those of one that follows and, past its last child, what follows the one
// the walk is in. Positioned boxes between the child and the content are read past only while no
// block-level box in flow stands before them in the container: after one, the pinned browser
// keeps in the content's run only the positioned box next to it.
struct bool_option measured_block_frame_inline_follows(struct measured_block_frame *self, const struct step_context *ctx);
// ---- layout/block/src/position.rs --------------------------------------------------------------

struct frame_step measured_block_frame_position_step(struct measured_block_frame *self, const struct step_context *ctx);
struct frame_step measured_block_frame_publish(struct measured_block_frame *self, const struct step_context *ctx, struct job_budget *budget);
// ---- layout/block/src/positioned.rs ------------------------------------------------------------

// The answer belongs to this position until its final layout is placed.
bool positioned_box_waiting(struct positioned_box *slot);
void positioned_box_install(struct positioned_box self, struct positioned_box **slot);
struct positioning_container_layout_sides_pair positioned_box_containing_block(struct out_of_flow entry, const struct style_box_style *parent, struct layout_sides b, struct layout_size size);
bool positioned_box_new_with_clearance(struct out_of_flow entry, enum solver solver, struct positioning_container containing, struct layout_sides clearance, struct env_revision env, struct layout_tree *tree, struct positioned_box *out, enum unit_diagnostic *error);
struct layout_unit positioned_box_offset(const struct positioned_box *self, size_t axis, struct layout_unit extent, const struct style_box_style *style);
struct positioned_step positioned_box_step(struct positioned_box *self, const struct step_context *ctx);
// ---- layout/block/src/resume.rs ----------------------------------------------------------------

bool resume_container(const struct geometry_metrics *metrics, const struct style_box_style *s, const struct constraint_space *space, bool separate);
bool resume_scroll_container(struct layout_tree *tree, struct node_key node, const struct geometry_metrics *metrics, const struct style_box_style *s, const struct constraint_space *space);
bool resume_independent_height(struct layout_tree *tree, struct node_key node, const struct style_box_style *s, bool quirks);
bool resume_child_style_ok(const struct style_box_style *s);
bool resume_reusable_row(const struct style_box_style *s, bool scroll);
bool resume_child_placed_ok(const struct fragment *f, const struct style_box_style *cs, struct layout_sides m, struct layout_unit x, struct layout_unit inner_w, struct layout_unit left);
// `child_placed_ok` for a child that the fast path has answered.
bool resume_child_fits(const struct child_summary *f, struct layout_sides m, struct layout_unit x, struct layout_unit inner_w, struct layout_unit left);
struct baselines_option resume_compute_baselines(const struct fragment_arena *arena, struct layout_tree *tree, struct node_key_list children, const struct child_list *list);
// The margins of a child that `resume` can place: static, with none below zero.
struct layout_sides_option resume_flow_margins(const struct style_box_style *style, struct layout_unit inner_w, const struct calc_table *calc);
// The end of a placed child, and the margins after it that the next can collapse with.
struct layout_sum_margin_strut_pair_option resume_flow_after(const struct fragment_arena *arena, struct placed_child placed, const struct style_box_style *style, struct layout_unit inner_w, const struct calc_table *calc);
struct layout_block_resume_resume_option layout_block_resume_resume_new(struct child_resume ctx, const struct constraint_space *space);
struct resume_step layout_block_resume_resume_step(struct layout_block_resume_resume *self, const struct step_context *ctx, const struct geometry_metrics *metrics, const struct constraint_space *space);
struct resume_step layout_block_resume_resume_receive(struct layout_block_resume_resume *self, const struct step_context *ctx, const struct geometry_metrics *metrics, struct fragment_id id);
bool measured_block_frame_try_resume(struct measured_block_frame *self, const struct saved_children *saved);
struct frame_step measured_block_frame_step_resume(struct measured_block_frame *self, const struct step_context *ctx, bool answering);
// ---- layout/block/src/shaper.rs ----------------------------------------------------------------

struct preparation_reply preparation_reply_new(struct node_key node, struct fragment_arena releases);
struct frame_step_option preparation_reply_take_post(struct preparation_reply *self);
bool preparation_reply_receive(struct preparation_reply *self, struct shaped_run_shared_shape_failure_result_list results);
void preparation_reply_drop(struct preparation_reply *self);
struct copying copying_new(struct shape_input input, struct shaped_run *from);
// Copies one part; the run once it is whole.
struct shaped_run_option copying_step(struct copying *self);
struct failed_run failed_run_new(struct shape_input input, struct deterministic_shaper shaper);
struct shaped_run_option failed_run_step(struct failed_run *self);
struct f32_option batch_shaper_em_get(const struct batch_shaper *self, struct font_instance font);
size_t batch_shaper_configure(struct batch_shaper *self, struct style_text_style_list styles, size_t at, struct env_revision env, struct epoch epoch);
struct deterministic_shaper batch_shaper_deterministic(const struct batch_shaper *self, struct font_instance font);
void batch_shaper_answer(struct batch_shaper *self, struct shape_input input, struct shaped_run_shared_shape_failure_result result);
void batch_shaper_deliver(struct batch_shaper *self, struct shaped_run_shared_shape_failure_result_list runs);
struct frame_step batch_shaper_batch(const struct batch_shaper *self, struct node_key node);
struct shape_input batch_shaper_input(const struct batch_shaper *self, const struct shape_request *r);
void batch_shaper_queue(struct batch_shaper *self, struct shape_input input);
void batch_shaper_drop(struct batch_shaper *self);
void batch_shaper_reserve(struct batch_shaper *self, size_t runs);
void batch_shaper_collect(struct batch_shaper *self, const struct shape_request *r);
bool batch_shaper_poll_batch(struct batch_shaper *self);
struct collect_shapes *batch_shaper_collector(struct batch_shaper *self);
struct shape_paragraph_option_option batch_shaper_poll_text(struct batch_shaper *self, const struct shape_paragraph *shown);
struct shaped_run_option batch_shaper_poll_shape(struct batch_shaper *self, const struct shape_request *r);
struct shaped_run batch_shaper_shape(struct batch_shaper *self, const struct shape_request *r);
struct font_metrics batch_shaper_metrics(struct batch_shaper *self, struct font_instance font);
struct size_range_font_instance_pair_list batch_shaper_fallback(struct batch_shaper *self, struct slice text, const struct style_font_style *style, struct lang lang);
bool batch_shaper_fallback_is_edit_local(const struct batch_shaper *self);
size_t batch_shaper_fallback_window_limit(const struct batch_shaper *self);
struct size_range_font_instance_pair_list batch_shaper_fallback_window(struct batch_shaper *self, struct slice text, struct size_range target, const struct style_font_style *style, struct lang lang);
struct segmentation_option batch_shaper_word_boundaries(struct batch_shaper *self, struct slice text, struct lang lang);
struct shaper_capabilities batch_shaper_capabilities(const struct batch_shaper *self);
// ---- layout/block/src/simple_inline.rs ---------------------------------------------------------

bool simple_inline_zero_gutter_overflow(const struct style_box_style *s);
// What measures the child, a leaf or not, if this path lays it out; `None` if not.
struct measure_leaf_mut_option simple_inline_simple_child(struct layout_tree *tree, struct node_key ch, const struct node_info *info, struct cold_context *cold);
struct frame_answer_layout_refusal_result_option simple_inline_try_answer_cold_block(const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
struct fragment_id_option simple_inline_try_answer_cold_block_inner(struct node_key_node_info_ref_pair arg0, const struct constraint_space *sp, struct space_id_epoch_pair_option key, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// The space a block container offers an in-flow child with margins `m`, whose own top margin has
// joined `strut`.
struct constraint_space simple_inline_in_flow_space(const struct style_box_style *cs, const struct node_info *cinfo, struct layout_sides m, struct layout_unit inner_w, struct layout_unit_option inner_h, struct margin_strut strut, struct env_revision env, const struct calc_table *calc);
// Refuses a box after its first `done` boxes in flow, whose layouts it hands over.
struct fragment_id_option simple_inline_refuse(const struct child_list *placed, size_t done, struct layout_tree *tree, struct cold_context *cold);
// Puts `item` at `slot`: over the previous list's entry when patching it, or else last.
void simple_inline_place_child(const struct fragment_arena *arena, struct child_list *list, bool patching, size_t slot, struct placed_child item);
// Lays out an in-flow child, and returns its run.
struct fragment_id_u64_child_summary_triple_option simple_inline_solve_simple_child(struct node_key_node_info_ref_measure_leaf_mut_triple arg0, const struct constraint_space *child_space, struct fragment_id_option child_prev, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// ---- layout/block/src/simple_inline/abs.rs -----------------------------------------------------

// Places the absolute children of `node`, whose border box is `size`, in the slots of `placed`
// from `abs_start`. Where both insets of an axis are automatic, the child stands where the flow
// would have put it (CSS Positioned Layout 3 §3.5.1). `run` is the block's serial and whether it
// keeps the observations of its previous run.
bool layout_block_simple_inline_abs_place_simple_abs_children(struct node_key_constraint_space_ref_style_box_style_ref_triple arg0, struct layout_size size, struct node_key_list kids, size_t abs_start, struct layout_unit_layout_unit_list_pair arg4, struct u64_bool_pair run, bool patching_list, struct child_list *placed, struct scroll_content *content, struct layout_rect_option scroll_port, const struct step_context *ctx, uint8_t depth, struct cold_context *cold, struct job_budget *budget);
// ---- layout/block/src/simple_inline/intrinsic.rs -----------------------------------------------

// Like the other solvers' answers, one not over `enough` may hold more than the exact min-content
// width.
struct min_max_sizes_option intrinsic_try_answer_cold_block_intrinsic(struct node_key node, const struct intrinsic_input *inp, struct layout_unit enough, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
// ---- layout/block/src/simple_inline/patch.rs ---------------------------------------------------

// Lays out only the children of `node` that changed since `pf`, and moves the ones after them.
// The caller drops the observations of a patch that returns `None`.
struct fragment_id_option patch_try_patch_prev_block(struct node_key node, const struct constraint_space *sp, struct space_id_epoch_pair_option key, const struct node_info *info, struct fragment_id pf, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
#endif
