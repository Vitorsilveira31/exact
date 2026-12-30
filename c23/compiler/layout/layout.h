// Session-owned layout interfaces (LLP 1186).
#ifndef COMPILER_LAYOUT_H
#define COMPILER_LAYOUT_H
#include "../layout-unit/layout-unit.h"

// An authored CSS percentage, expressed in decimal. The default is zero. Stored as three 32-bit
// words (align 4) so `LengthValue` stays 16 bytes instead of 24.
struct authored_percentage {
    uint32_t coeff_lo;
    uint32_t coeff_hi;
    int32_t exponent;
};

// A `calc()` length: pixels, a programmatic binary fraction of the basis and an authored decimal
// percentage of it, summed against the typed basis and rounded once.
struct calc_expression {
    double px;
    double fraction;
    struct authored_percentage percent;
};

enum calc_function : uint8_t {
    CALC_FUNCTION_MIN,
    CALC_FUNCTION_MAX,
    CALC_FUNCTION_CLAMP,
};

enum calc_operator : uint8_t {
    CALC_OPERATOR_ADD,
    CALC_OPERATOR_SUBTRACT,
    CALC_OPERATOR_MULTIPLY,
    CALC_OPERATOR_DIVIDE,
};

enum operation_kind : uint8_t {
    OPERATION_FUNCTION,
    OPERATION_BINARY,
};
struct operation {
    enum operation_kind kind;
    union {
        enum calc_function function;
        enum calc_operator binary;
    };
};

struct calc_value_list {
    struct calc_value *at;
    uint32_t count, room;
};

struct calculation_calc_comparison {
    struct operation operation;
    int8_t length_power;
    struct calc_value_list arguments;
    size_t nodes;
};

enum calc_value_kind : uint8_t {
    CALC_VALUE_LINEAR,
    CALC_VALUE_NUMBER,
    CALC_VALUE_COMPARE,
};
// A length expression is linear or a bounded calculation tree (CSS Values 4 §10.2). It is built
// by a style adapter and stored with `CalcTable::insert_value`.
struct calc_value {
    enum calc_value_kind kind;
    union {
        struct calc_expression linear;
        double number;
        struct calculation_calc_comparison compare;
    };
};

struct fragment_id {
    uint32_t value;
};

struct placed_child {
    struct layout_point offset;
    struct fragment_id fragment;
};

struct placed_child_list {
    struct placed_child *at;
    uint32_t count, room;
};

// A shared group retains its edges once per arena. A list installed in a second arena receives
// its own group for that arena's fragment ids.
struct child_list_chunk {
    struct placed_child_list values;
    struct fragment_storage *arena;
    size_t owners;
};

struct placed_child_x4 {
    struct placed_child at[4];
};

enum child_list_chunks_kind : uint8_t {
    CHILD_LIST_CHUNKS_EMPTY,
    CHILD_LIST_CHUNKS_INLINE,
    CHILD_LIST_CHUNKS_ONE,
    CHILD_LIST_CHUNKS_MANY,
};
// A list's storage. Lists of 1..=4 children live inline with zero heap allocation; lists of
// 5..=32 hold a single `Rc<Chunk>`; longer lists hold a shared chunk directory.
struct child_list_chunks {
    enum child_list_chunks_kind kind;
    union {
        struct {
            uint16_t hint;
        } empty;
        struct {
            uint8_t len;
            uint8_t state;
            uint16_t hint;
            struct fragment_storage *arena;
            struct placed_child_x4 buf;
        } inline_;
        struct {
            bool held;
            uint16_t hint;
            struct child_list_chunk *chunk;
        } one;
        struct {
            bool held;
            uint16_t hint;
            uint32_t len;
            struct child_list_chunk_shared_list *chunks;
        } many;
    };
};

// A box's children: up to four inline with zero heap allocation, and chunks of 32 that lists
// share once a container grows past four.
//
// A list is written as a frame places its children, one `extend` or `replace` a child (LLP 1186
// §3.3). A list that is written holds its references itself: a child placed takes one, and a
// chunk first written over takes its 32. The fragment it is given to takes them over as they are,
// so no step takes a list's references whole. One dropped before it has a fragment goes to its
// arena, which releases a chunk a step.
struct child_list {
    struct child_list_chunks value;
};

struct child_list_chunk_shared_list {
    struct child_list_chunk **at;
    uint32_t count, room;
};

enum child_iter_inner_kind : uint8_t {
    CHILD_ITER_INNER_SLICE,
    CHILD_ITER_INNER_MANY,
};
struct child_iter_inner {
    enum child_iter_inner_kind kind;
    union {
        struct placed_child_list slice;
        struct {
            struct child_list_chunk_shared_list chunks;
            struct placed_child_list current;
        } many;
    };
};

struct child_iter {
    struct child_iter_inner value;
};

enum released_chunks_kind : uint8_t {
    RELEASED_CHUNKS_EMPTY,
    RELEASED_CHUNKS_ONE,
    RELEASED_CHUNKS_MANY,
};
// Chunked storage being released, one chunk per step. Inline lists never enter `Released`; their
// <= 4 child references are released directly.
struct released_chunks {
    enum released_chunks_kind kind;
    union {
        struct child_list_chunk *one;
        struct child_list_chunk_shared_list *many;
    };
};

struct released {
    struct released_chunks chunks;
    size_t len;
};

// Stack-local builder for `ChildList` borrowing `&FragmentArena` so inline lists (1..=4 children)
// avoid downgrading and dropping a `Weak` arena handle.
struct placed_children {
    const struct fragment_arena *arena;
    struct child_list list;
};

struct node_key {
    uint32_t index;
    uint32_t generation;
};

enum solver : uint8_t {
    SOLVER_BLOCK,
    SOLVER_FLEX,
    SOLVER_GRID,
    SOLVER_TABLE,
    SOLVER_STICKY,
    SOLVER_COLUMNS,
    SOLVER_SHAPES,
    SOLVER_BALANCE,
};

struct env_revision {
    uint64_t value;
};

// A box laying out its absolute children, which it contains.
struct absolute_parent {
    struct node_key node;
    enum solver solver;
    // Its run, and whether that run already holds the children reused in their slots.
    struct u64_bool_pair run;
    struct env_revision env;
    struct layout_rect containing_block;
};

struct definite {
    bool value;
};

struct layout_unit_definite_pair {
    struct layout_unit first;
    struct definite second;
};

struct layout_unit_definite_pair_option {
    bool some;
    struct layout_unit_definite_pair value;
};

struct layout_unit_definite_pair_option_x2 {
    struct layout_unit_definite_pair_option at[2];
};

// How the parent fits an automatic inline size. A grid can still need this choice after receiving
// a fixed width to refit orthogonal items. Explicit stretch takes precedence over a ratio.
enum auto_inline : uint8_t {
    AUTO_INLINE_NORMAL,
    AUTO_INLINE_FIT_CONTENT,
    AUTO_INLINE_STRETCH,
};

struct margin_strut {
    struct layout_unit positive;
    struct layout_unit negative;
};

// An `Option` of one is as small as it is.
struct exclusion_space_id {
    uint32_t value;
};

struct exclusion_space_id_option {
    bool some;
    struct exclusion_space_id value;
};

struct break_rules {
    uint32_t value;
};

struct fragmentainer {
    struct layout_unit available_block;
    struct break_rules break_rules;
};

struct fragmentainer_option {
    bool some;
    struct fragmentainer value;
};

// An `Option` of one is as small as it is.
struct break_token_id {
    uint32_t value;
};

struct break_token_id_option {
    bool some;
    struct break_token_id value;
};

enum types_writing_mode : uint8_t {
    TYPES_WRITING_MODE_HORIZONTAL_TB,
    TYPES_WRITING_MODE_VERTICAL_RL,
    TYPES_WRITING_MODE_VERTICAL_LR,
    TYPES_WRITING_MODE_SIDEWAYS_RL,
    TYPES_WRITING_MODE_SIDEWAYS_LR,
};

enum types_direction : uint8_t {
    TYPES_DIRECTION_LTR,
    TYPES_DIRECTION_RTL,
};

struct writing {
    enum types_writing_mode mode;
    enum types_direction direction;
};

struct constraint_space {
    struct available_x2 available;
    struct layout_unit_definite_pair_option_x2 fixed;
    struct layout_unit_option_x2 percent_basis;
    // Border-box room for `stretch` when the parent has already removed margins. Percentages
    // still resolve against the containing block. Before a float band is chosen, a content
    // probe uses zero for a neutral stretch minimum or the largest unit for a neutral
    // maximum.
    struct layout_unit_option_x2 stretch_fit;
    // When the child's axes are swapped, percentage edges use the second basis and its
    // automatic inline size fits the content range.
    bool orthogonal_flow;
    enum auto_inline auto_inline;
    struct bool_x2 ignore_own_size;
    struct bool_x2 ignore_own_bounds;
    // Assigned by the job before interning the root layout question.
    bool layout_root;
    bool new_formatting_context;
    // A block measurement can stop when later children cannot change the leading margin. Its
    // fragment cannot answer a full size query.
    bool leading_margin_only;
    // Block coordinate before the adjoining margins, in the float's formatting context.
    struct layout_unit margin_origin;
    // Bits 0 and 1 mark left and right floats that move with the start margin. Bit 2 marks an
    // edge fixed by clearing such a float.
    uint8_t adjoining_floats;
    struct margin_strut margin_strut;
    struct layout_point_option bfc_offset;
    // The cleared block edge in the shared formatting context.
    struct layout_unit_option clearance_floor;
    struct exclusion_space_id_option exclusions;
    struct fragmentainer_option fragmentainer;
    struct break_token_id_option incoming_break;
    struct writing writing;
    struct env_revision env;
};

enum static_alignment : uint8_t {
    STATIC_ALIGNMENT_NEAR,
    STATIC_ALIGNMENT_FAR,
    STATIC_ALIGNMENT_CENTER,
    STATIC_ALIGNMENT_SAFE_CENTER_NEAR,
    STATIC_ALIGNMENT_SAFE_CENTER_FAR,
    // Far, or near when the box overflows the rectangle.
    STATIC_ALIGNMENT_SAFE_FAR,
    // Near, or far when the box overflows the rectangle.
    STATIC_ALIGNMENT_SAFE_NEAR,
    // The four below are resolved by the containing block, in the space its padding box
    // leaves around the static position (CSS Position 3 §4): the exporter cannot know that
    // box. The position is the rectangle's centre, or its end on the side `static_writing`
    // ends.
    STATIC_ALIGNMENT_SPACE_CENTER,
    STATIC_ALIGNMENT_SPACE_END,
    // The same, held at the start of the space when the box overflows it.
    STATIC_ALIGNMENT_SAFE_SPACE_CENTER,
    STATIC_ALIGNMENT_SAFE_SPACE_END,
    // The rectangle's start on the side `static_writing` starts, held at the start of the
    // space, in the containing block's direction, when the box overflows it.
    STATIC_ALIGNMENT_SAFE_SPACE_START,
};

struct static_alignment_x2 {
    enum static_alignment at[2];
};

struct static_position_rect {
    struct layout_size size;
    struct static_alignment_x2 align;
};

struct static_position_rect_option {
    bool some;
    struct static_position_rect value;
};

struct positioning_container {
    // Padding rectangle in the same coordinates as the static corner.
    struct layout_rect padding_box;
    struct writing writing;
    // `BoxStyle::scrolls_to_low_edge` of the containing block.
    struct bool_x2_option scrolls;
};

struct positioning_container_option {
    bool some;
    struct positioning_container value;
};

struct out_of_flow {
    struct node_key node;
    // Physical coordinates of the margin-box start corner, relative to the exporting
    // fragment's border box and before applying start margins.
    struct layout_point static_position;
    // The producing formatting context determines which sides are starts.
    struct writing static_writing;
    // A rectangle uses its physical top-left corner as `static_position`.
    struct static_position_rect_option static_rect;
    struct positioning_container_option containing_block;
};

// An absolute child, resolved against its containing block.
struct absolute_box {
    // The question that lays it out.
    struct constraint_space space;
    // Its room inside the insets and margins.
    struct layout_unit_x2 room;
    // Whether its width is its content's, so its parent depends on more than its layout.
    bool shrinks;
    struct layout_unit_option_x4 insets;
    struct layout_unit_x4 margin;
    struct bool_x4 auto_margin;
    struct layout_sides padding;
    // Padding and border together, in each axis.
    struct layout_unit_x2 edges;
    struct out_of_flow static_entry;
};

struct baselines {
    struct layout_unit_option first;
    struct layout_unit_option last;
};

enum height_proof : uint8_t {
    HEIGHT_PROOF_DEFINITE,
    HEIGHT_PROOF_MEASURED,
    HEIGHT_PROOF_UNPROVED,
};

// What a parent reads of a child's fragment.
struct child_summary {
    struct layout_size size;
    // The overflow that reaches the parent.
    struct layout_rect overflow;
    struct baselines baselines;
    bool self_collapsing;
    struct margin_strut end_margin_strut;
    struct layout_unit_option bfc_block_offset;
    enum height_proof proof;
};

// A normalized space: its fields packed, or its name in the arena where a rare one is set. Two
// are equal where the spaces are.
struct space_id {
    struct u64_x4 value;
};

struct epoch {
    uint64_t value;
};

struct space_id_epoch_pair {
    struct space_id first;
    struct epoch second;
};

struct lines_id {
    uint32_t value;
};

struct lines_id_option {
    bool some;
    struct lines_id value;
};

// The out-of-flow boxes that a layout leaves to a container around it. Most leave none.
struct out_of_flows {
    struct out_of_flow_list *value;
};

struct estimate_revision {
    uint64_t value;
};

struct estimate_revision_option {
    bool some;
    struct estimate_revision value;
};

struct fragment {
    struct node_key node;
    // Zero-based fragment order for this node. Inline pieces use line order.
    uint32_t index;
    struct space_id_epoch_pair key;
    struct layout_size size;
    struct child_list children;
    struct lines_id_option lines;
    struct layout_rect overflow;
    struct scroll_geometry *scroll;
    struct baselines baselines;
    struct layout_sides padding;
    struct layout_sides border;
    struct layout_unit_option bfc_block_offset;
    bool self_collapsing;
    // A leading-margin measurement ends at the first break in collapse. Its strut carries
    // both signs up to that break.
    struct margin_strut end_margin_strut;
    struct exclusion_space_id_option exclusions_out;
    struct break_token_id_option break_token;
    struct out_of_flows out_of_flow;
    enum height_proof proof;
    struct estimate_revision_option provisional;
};

struct intrinsic_input {
    struct writing writing;
    struct epoch epoch;
    struct env_revision env;
    struct layout_unit_option_x2 percent_basis;
    bool orthogonal_flow;
    // Insets and margins can change the count of automatic repeats without changing the
    // containing block for percentage padding.
    struct layout_unit_option_x2 stretch_fit;
    struct layout_unit_option definite_block;
    // Ask for inline content with the box's preferred inline size ignored. A positioned
    // caller transfers the preferred ratio after this measurement.
    bool ignore_preferred_inline_size;
    // A flex content basis can depend on this width before the item's block size is definite
    // for descendants.
    bool ignore_preferred_block_size;
    // Measure the inline content before applying the box's inline min/max.
    bool ignore_inline_bounds;
    // The caller reads only `max_content`. A solver may answer with a lower bound for
    // `min_content` instead of measuring it, and a text leaf asks its host for no minimum.
    // Two answers can differ in it, so the caller also compares no minimum.
    bool max_content_only;
    // The caller fits a nested table to these sizes, and does not add them to its own: the
    // percentages of the table's columns count.
    bool fits_nested_table;
};

struct min_max_sizes {
    struct layout_unit min_content;
    struct layout_unit max_content;
};

// Cached host-leaf measurements for a node whose `natural_block_is_final()` holds. Non-owning
// epoch-keyed hint cleared on edit, rollback, or node removal.
struct leaf_memo {
    struct epoch epoch;
    struct env_revision env;
    int32_t min_w;
    int32_t max_w;
    int32_t invariant_from;
    int32_t nat_h;
    int32_t nat_baseline;
    int32_t nat_block_cap;
    int32_t last_w;
    int32_t last_h;
    int32_t last_baseline;
    int32_t last_block_cap;
};

// Queued work that frees one value a step. A list is boxed behind this one method, so a queue of
// them holds no other code for a list's type.
struct fragment_steps {
    void *self;
    // Frees one value; whether there was one.
    bool (*step)(void *);
};

enum fragment_release_kind : uint8_t {
    FRAGMENT_RELEASE_ITEMS,
    FRAGMENT_RELEASE_FRAGMENT,
    FRAGMENT_RELEASE_CHILDREN,
    FRAGMENT_RELEASE_DIRECTORY,
    FRAGMENT_RELEASE_EXCLUSIONS,
    FRAGMENT_RELEASE_BREAK,
    FRAGMENT_RELEASE_LINES,
    FRAGMENT_RELEASE_CHUNK,
};
struct fragment_release {
    enum fragment_release_kind kind;
    union {
        struct fragment_steps *items;
        struct fragment_id fragment;
        struct released children;
        struct child_list_chunk_shared_list directory;
        struct exclusion_space_id exclusions;
        struct break_token_id break_;
        struct lines_id lines;
        struct {
            struct child_list_chunk *first;
            size_t second;
        } chunk;
    };
};

struct fragment_release_list {
    struct fragment_release *at;
    uint32_t count, room;
};

struct fragment_release_list_list {
    struct fragment_release_list *at;
    uint32_t count, room;
};

// Release work in the order it was queued. The first `QUEUED` are one list, which a drain reads;
// what is queued while that list is full goes after it in chunks of `QUEUED`, each of which
// becomes the list in its turn. Queueing a release so moves at most a list of `QUEUED`, and a
// turn that queues one for each of its boxes grows the queue a chunk at a time (LLP 1186 §3.3).
struct fragment_pending {
    struct fragment_release_list first;
    struct fragment_release_list_list spilled;
    // The releases in `spilled`.
    size_t after;
    // The length `first` may reach: `QUEUED`, or nothing while a chunk comes after it.
    size_t room;
};

struct dense_chunk_list {
    struct dense_chunk *at;
    uint32_t count, room;
};

// Non-generic directory from page number to page slot, shared by every table. Its dense chunks,
// at most `DENSE_CHUNKS`, run from chunk `dense_base` to page `dense_len`; a full chunk left
// without a page keeps no slots (`remove`).
struct page_index {
    struct dense_chunk_list dense;
    size_t dense_base;
    size_t dense_len;
    struct sparse_index *sparse;
};

struct pages_page_fragment_u32_pair_box_list {
    struct pages_page_fragment_u32_pair **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_fragment_u32_pair {
    struct page_index index;
    struct pages_page_fragment_u32_pair_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct pages_page_u64_constraint_space_size_triple_box_list {
    struct pages_page_u64_constraint_space_size_triple **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u64_constraint_space_size_triple {
    struct page_index index;
    struct pages_page_u64_constraint_space_size_triple_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

// The index holds only ids. Growing it reads the cached hashes from the pages that own the
// values.
struct interner_constraint_space {
    uint32_t next;
    struct hash_index by_value;
    struct layout_pages_pages_u64_constraint_space_size_triple values;
};

struct pages_page_u64_exclusion_space_size_triple_box_list {
    struct pages_page_u64_exclusion_space_size_triple **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u64_exclusion_space_size_triple {
    struct page_index index;
    struct pages_page_u64_exclusion_space_size_triple_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

// The index holds only ids. Growing it reads the cached hashes from the pages that own the
// values.
struct interner_exclusion_space {
    uint32_t next;
    struct hash_index by_value;
    struct layout_pages_pages_u64_exclusion_space_size_triple values;
};

struct exclusion_space_interner {
    struct interner_exclusion_space value;
};

struct pages_page_u64_u8_list_size_triple_box_list {
    struct pages_page_u64_u8_list_size_triple **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u64_u8_list_size_triple {
    struct page_index index;
    struct pages_page_u64_u8_list_size_triple_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

// The index holds only ids. Growing it reads the cached hashes from the pages that own the
// values.
struct interner_u8_list {
    uint32_t next;
    struct hash_index by_value;
    struct layout_pages_pages_u64_u8_list_size_triple values;
};

struct pages_page_u64_u32_pair_box_list {
    struct pages_page_u64_u32_pair **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u64_u32_pair {
    struct page_index index;
    struct pages_page_u64_u32_pair_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct receipt_children_list {
    struct receipt_children *at;
    uint32_t count, room;
};

struct fragment_storage {
    uint32_t next;
    struct layout_pages_pages_fragment_u32_pair fragments;
    struct fragment_pending pending;
    // The spaces that a `SpaceId` cannot pack, and those that a record names.
    struct interner_constraint_space spaces;
    struct exclusion_space_interner exclusions;
    struct line_table *lines;
    struct interner_u8_list breaks;
    // Column records by container; none in an arena that never held one. Behind a trait
    // object made only where a record is set, so an arena that never holds one links none of
    // the table's code.
    struct column_table *columns;
    // Saved incremental records for Grid Lanes containers; none unless used.
    struct lanes_table *lanes;
    // Cached subtree natural-size predicates, keyed by tree `natural_gen`.
    struct layout_pages_pages_u64_u32_pair natural_flags;
    // How many operations the receipt of the last new width had.
    size_t receipt_len;
    // The room of the last receipt's walk.
    struct receipt_children_list receipt_walk;
};

struct column_record;
struct column_record_option;
struct node_key_list;
// The column records of an arena.
struct column_table {
    void *self;
    struct column_record *(*get)(void *, struct node_key);
    struct column_record *(*put)(void *, struct node_key, struct column_record_option);
    struct node_key_list (*containers)(void *);
    // Takes a record out: the steps that free it, a reference or a column a step.
    struct fragment_steps *(*retire)(void *, struct fragment_storage *);
};

struct recorded_column_list {
    struct recorded_column *at;
    uint32_t count, room;
};

// What a multi-column container's last layout cut, kept so the next layout of the same container
// can take back the columns an edit left alone. A cache, never a source of truth: a solver takes
// a column back only where every box with a piece in it is unchanged. The record holds a
// reference to its content and to every piece, is bound to its container and arena, and goes when
// the container is removed or stops establishing columns.
struct column_record {
    struct node_key node;
    // The unbroken column content the columns were cut from.
    struct fragment_id content;
    struct layout_unit column_width;
    struct layout_unit block_size;
    struct recorded_column_list columns;
};

// One recorded column: its pieces, offset from the column's top, the solver's encoding of where
// the next column resumes, and the band of the unbroken content its cut read, from `start` to
// `reach` inclusive.
struct recorded_column {
    struct placed_child_list pieces;
    struct u8_list_option next;
    struct layout_unit start;
    struct layout_unit reach;
};

struct fragment_arena {
    struct fragment_storage *store;
};

struct release_queue {
    struct fragment_arena value;
};

enum cache_kind : uint8_t {
    CACHE_KIND_LAYOUT,
    CACHE_KIND_MEASURE,
    // A measure answered by a cached layout. No measuring frame recorded what it asked, so
    // the boxes inside answer for it only while that layout is the accepted one.
    CACHE_KIND_MEASURED_BY_LAYOUT,
};

struct cache_entry {
    struct epoch epoch;
    // The solver occupies the high nibble so the tag is never zero.
    uint32_t solver_and_digest;
    struct fragment_id fragment;
};

struct cache_entry_option {
    bool some;
    struct cache_entry value;
};

struct cache_entry_option_x2 {
    struct cache_entry_option at[2];
};

struct cache_entry_option_x3 {
    struct cache_entry_option at[3];
};

struct cache_overflow_full {
    struct cache_entry_option_x2 layouts;
    struct cache_entry_option_x3 measures;
};

struct cache_overflow {
    // First measure slot kept compact for single-measure items; extra layout (2..4) and
    // measure (1..4) slots spill lazily into `full`.
    struct cache_entry_option measure0;
    struct cache_overflow_full *full;
};

enum compact_intrinsic_key_kind : uint8_t {
    COMPACT_INTRINSIC_KEY_INLINE,
    COMPACT_INTRINSIC_KEY_STRETCH,
};
// Keep ordinary questions inline. A stretch offer adds two independent lengths, so only stored
// questions with that offer need an allocation.
struct compact_intrinsic_key {
    enum compact_intrinsic_key_kind kind;
    union {
        struct {
            struct epoch epoch;
            struct env_revision env;
            struct i32_x2 percent_basis;
            int32_t definite_block;
            struct writing writing;
            uint16_t flags;
        } inline_;
        struct {
            enum solver first;
            struct intrinsic_input *second;
        } stretch;
    };
};

struct compact_intrinsic_entry {
    struct compact_intrinsic_key key;
    struct min_max_sizes sizes;
};

struct node_cache {
    struct observed_node *observed;
    struct fragment_arena arena;
    struct node_key node;
    struct cache_entry_option_x2 layouts;
    // Extra layout slots (2..4) and four measure slots, allocated lazily.
    struct cache_overflow *overflow;
    // Intrinsic slots (1 inline indefinite + lazy overflow), allocated lazily.
    struct intrinsic_cache *intrinsics;
};

struct compact_intrinsic_entry_option {
    bool some;
    struct compact_intrinsic_entry value;
};

struct compact_intrinsic_entry_option_x3 {
    struct compact_intrinsic_entry_option at[3];
};

struct compact_intrinsic_entry_option_x8 {
    struct compact_intrinsic_entry_option at[8];
};

struct intrinsic_overflow {
    struct compact_intrinsic_entry_option_x3 indefinite;
    struct compact_intrinsic_entry_option_x8 definite;
};

struct intrinsic_cache {
    struct compact_intrinsic_entry_option indefinite0;
    struct intrinsic_overflow *overflow;
};

struct node_key_bool_layout_receipt_triple_list {
    struct node_key_bool_layout_receipt_triple *at;
    uint32_t count, room;
};

struct fragment_arena_option {
    bool some;
    struct fragment_arena value;
};

// The receipts of one revalidation. A layout can make a receipt for each box or a receipt with an
// operation for each box, so a long list goes to the arena, which frees it in parts: when its
// holder has applied it, and when a revalidation is abandoned.
struct receipts {
    struct node_key_bool_layout_receipt_triple_list list;
    // The arena of the fragments the receipts name, given with the first of them.
    struct fragment_arena_option arena;
};

struct node_key_u32_pair_list {
    struct node_key_u32_pair *at;
    uint32_t count, room;
};

// Summary of one incremental revalidation pass.
struct revalidation_result {
    // Diff receipts for every re-laid-out root or short-circuited subtree. Each `(root,
    // is_layout_root, receipt)` names the root node of that diff; when `is_layout_root` is
    // `false`, `root`'s own placement in its parent did not change.
    struct receipts receipts;
    // The boxes of a layout whose root the turn removed or gave a parent. No receipt names
    // them: a scene retires each before it applies the receipts.
    struct node_key_u32_pair_list retired;
    uint32_t full_roots;
    uint32_t short_circuits;
    uint32_t nodes_revalidated;
    uint32_t spent;
    uint32_t child_questions;
};

struct node_key_option {
    bool some;
    struct node_key value;
};

struct epoch_option {
    bool some;
    struct epoch value;
};

struct reparent_undo {
    struct node_key key;
    struct node_key_option old_parent;
    struct size_option old_index;
    struct epoch_option old_parent_epoch;
    struct node_key new_parent;
    struct epoch new_parent_epoch;
};

struct node_key_epoch_ordinal_triple_list {
    struct node_key_epoch_ordinal_triple *at;
    uint32_t count, room;
};

struct removed_node {
    struct node_key key;
    struct node_key_option parent;
    struct epoch_option parent_epoch;
    struct size_option index;
    struct tree_node *node;
    struct node_key_epoch_ordinal_triple_list child_epochs;
    bool has_leaf;
};

struct space_id_solver_fragment_id_triple {
    struct space_id first;
    enum solver second;
    struct fragment_id third;
};

struct space_id_solver_fragment_id_triple_option {
    bool some;
    struct space_id_solver_fragment_id_triple value;
};

struct remove_undo {
    struct removed_node removed;
    struct observed_node *observed;
    struct space_id_solver_fragment_id_triple_option accepted_root;
};

enum text_field_undo_kind : uint8_t {
    TEXT_FIELD_UNDO_TEXT,
    TEXT_FIELD_UNDO_TEXT_STYLE,
    TEXT_FIELD_UNDO_PARAGRAPH_LIMIT,
};
struct text_field_undo {
    enum text_field_undo_kind kind;
    union {
        struct stored_text *text;
        struct style_text_style *text_style;
        struct u32_option paragraph_limit;
    };
};

struct fragment_id_option {
    bool some;
    struct fragment_id value;
};

struct calc_id {
    uint32_t value;
};

enum use_kind : uint8_t {
    USE_STORED,
    USE_ATTACHED,
    USE_DETACHED,
};
// What a turn did to a calculation's users.
struct use {
    enum use_kind kind;
    union {
        struct {
            bool appended;
        } stored;
    };
};

enum txn_undo_kind : uint8_t {
    TXN_UNDO_INSERT,
    TXN_UNDO_FIELDS,
    TXN_UNDO_TEXT_FIELD,
    TXN_UNDO_LEAF,
    TXN_UNDO_EPOCH,
    TXN_UNDO_REPARENT,
    TXN_UNDO_REMOVE,
    TXN_UNDO_OBSERVED,
    TXN_UNDO_OBSERVED_HEADER,
    TXN_UNDO_ACCEPTED_ROOT,
    TXN_UNDO_PATCHED_LIVE,
    TXN_UNDO_PATCHED_FRAGMENT,
    TXN_UNDO_PATCHED_CHAIN,
    TXN_UNDO_ACCEPTED_LEGACY,
    TXN_UNDO_CALCULATION,
    TXN_UNDO_RECORDED,
};
struct txn_undo {
    enum txn_undo_kind kind;
    union {
        struct {
            struct node_key key;
            bool grew_slots;
            struct node_key_node_cache_option_leaf_memo_option_triple *displaced;
            struct node_key parent;
            struct epoch parent_epoch;
        } insert;
        struct {
            struct node_key key;
            struct node_fields_snapshot *snapshot;
        } fields;
        struct {
            struct node_key key;
            struct text_field_undo field;
            struct epoch old_epoch;
        } text_field;
        struct {
            struct node_key key;
            struct epoch epoch;
        } leaf;
        struct {
            struct node_key key;
            struct epoch old_epoch;
        } epoch;
        struct reparent_undo *reparent;
        struct remove_undo *remove;
        struct {
            struct node_key key;
            struct observed_node *old;
        } observed;
        struct {
            struct node_key key;
            struct epoch parent_epoch;
            uint64_t parent_run;
        } observed_header;
        struct {
            struct node_key key;
            struct space_id_solver_fragment_id_triple *old;
        } accepted_root;
        struct {
            struct node_key key;
            struct fragment_id_node_key_list_pair *old;
        } patched_live;
        // The held boundary answers with another fragment than this one, on the same
        // chain.
        struct {
            struct node_key first;
            struct fragment_id second;
        } patched_fragment;
        // A `PatchedLive` record part of the way through its rollback: the boundary has
        // its fragment back, and is counted again on as many of these boxes, from the
        // first, as its entry's chain holds.
        struct node_key_node_key_list_pair *patched_chain;
        struct fragment_id_option accepted_legacy;
        struct {
            struct calc_id first;
            struct use second;
        } calculation;
        // A resize of an earlier turn, recorded in this one: it waits again.
        struct deferred_resize *recorded;
    };
};

struct node_key_list_list {
    struct node_key_list *at;
    uint32_t count, room;
};

struct node_key_list {
    struct node_key *at;
    uint32_t count, room;
};

// A list a turn grows with the boxes it touches, written in chunks of `CHUNK`: a record pushed
// moves none before it, and the list takes and gives back its room a chunk at a time whatever the
// turn's size (LLP 1186 §3.3).
struct incremental_chunked_node_key {
    struct node_key_list_list full;
    struct node_key_list top;
};

struct txn_undo_list_list {
    struct txn_undo_list *at;
    uint32_t count, room;
};

struct txn_undo_list {
    struct txn_undo *at;
    uint32_t count, room;
};

// A list a turn grows with the boxes it touches, written in chunks of `CHUNK`: a record pushed
// moves none before it, and the list takes and gives back its room a chunk at a time whatever the
// turn's size (LLP 1186 §3.3).
struct incremental_chunked_txn_undo {
    struct txn_undo_list_list full;
    struct txn_undo_list top;
};

enum txn_end_kind : uint8_t {
    TXN_END_COMMIT,
    TXN_END_ROLLBACK,
};
struct txn_end {
    enum txn_end_kind kind;
    union {
        size_t rollback;
    };
};

struct txn_end_option {
    bool some;
    struct txn_end value;
};

struct node_key_x8 {
    struct node_key at[8];
};

struct mark_page_box_list {
    struct mark_page **at;
    uint32_t count, room;
};

struct pages_mark_list_list {
    struct pages_mark_list *at;
    uint32_t count, room;
};

// Membership marks for a turn. Up to `INLINE_MARKS` keys live inline with no heap allocation;
// larger sets spill to chunked generation-tagged pages so recycled generations stay O(1), with a
// 64-bit radix tree for colliding generations and high indices.
struct node_marks {
    struct node_key_x8 inline_;
    uint8_t inline_len;
    struct mark_page_box_list dense;
    struct u8_list touched;
    struct pages_mark_list_list chunks;
    size_t entries;
    size_t count;
};

struct retiring_list {
    struct retiring *at;
    uint32_t count, room;
};

struct incremental_removing {
    struct remove_undo *undo;
    struct node_key_list crossed;
};

struct incremental_removing_option {
    bool some;
    struct incremental_removing value;
};

struct pages_page_u64_box_list {
    struct pages_page_u64 **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u64 {
    struct page_index index;
    struct pages_page_u64_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct size_node_key_pair_list {
    struct size_node_key_pair *at;
    uint32_t count, room;
};

struct observed_entry_list {
    struct observed_entry *at;
    uint32_t count, room;
};

struct node_key_bool_pair {
    struct node_key first;
    bool second;
};

struct node_key_bool_pair_option {
    bool some;
    struct node_key_bool_pair value;
};

// Whether the boxes whose widths were read without records are as wide as before the edit.
enum as_wide : uint8_t {
    // They are not, or the turn does not ask.
    AS_WIDE_NO,
    AS_WIDE_ASK,
    AS_WIDE_YES,
};

struct node_key_epoch_u64_u8_triple_map {
    struct node_key_epoch_u64_u8_triple_map_entry *at;
    uint32_t count, room;
};

// One entry for each such box, for one turn. A container that asks all its children one question
// before the next has an entry for every child. A map holds the first `FEW`, and pages the
// others, which grow without moving an entry.
struct pending_questions {
    struct node_key_epoch_u64_u8_triple_map few;
    struct layout_pages_pages_epoch_u64_u8_triple *rest;
};

struct txn_state {
    struct txn_end_option ending;
    struct ancestor_undo *ancestor_undo;
    bool validating;
    bool active;
    bool turn_begun;
    bool flushed_since_turn;
    struct incremental_chunked_node_key dirty;
    bool other_dirty;
    struct node_marks dirty_set;
    struct incremental_chunked_txn_undo undo;
    struct node_marks observed_saved;
    struct node_marks roots_saved;
    struct node_marks patched_saved;
    bool legacy_saved;
    struct node_key_list removed_on_commit;
    // The calculation table's length when the turn began: what a rollback cuts it to.
    size_t calculations;
    // An insertion undoes the new box's fields and observations. A reused slot lies below the
    // original length, so remember its new generation.
    size_t initial_slots;
    struct node_marks recycled;
    // Boxes of layouts that lost their root, until a revalidation reports them.
    struct node_key_u32_pair_list retired;
    // The walk that finds them: a stack of the fragments and child lists still to read, above
    // the root each walk holds a reference to.
    struct retiring_list retiring;
    // A removal whose box is out of the tree and whose children are being orphaned.
    struct incremental_removing_option removing;
    // A boundary's newly solved layout that changed its parent summary. The parent can take
    // it from cache in this flush with the very same child observations. A change that goes
    // up a chain adds a box a level: the table grows a page at a time, and no poll moves what
    // it holds.
    struct layout_pages_pages_u64 isolated;
    struct size_node_key_pair_list scratch_heap;
    struct node_marks scratch_queued;
    // Empty between replays.
    struct observed_entry_list scratch_answers;
    // A box known to be isolated, if it is the next one read. Its walk to the root is the
    // rest of the walk made for the box below it. That box's run wrote no record above
    // itself, and the epoch the edit gave this box is read only in the step from below. With
    // `true` its height follows the box below, which changed its own: it is not laid out
    // alone, and the box above it is next.
    struct node_key_bool_pair_option walked;
    enum as_wide as_wide;
    // The charges of the widths asked for `as_wide`.
    uint32_t spent_alone;
    // A box got another parent in this turn, or lost its own.
    bool moved;
    // Frames of this turn recorded what they asked while the fast run around them waits.
    bool framed;
    // Transient partial multi-question prefix matches during one revalidation pass.
    struct pending_questions pending_obs;
    // The last run before the turn.
    uint64_t run_before;
};

enum retiring_kind : uint8_t {
    RETIRING_HELD,
    RETIRING_FRAGMENT,
    RETIRING_CHILDREN,
    RETIRING_BOUNDARY,
};
struct retiring {
    enum retiring_kind kind;
    union {
        struct fragment_id held;
        struct fragment_id fragment;
        struct released children;
        // A held boundary, forgotten once the fragment it answered with has been read.
        struct node_key boundary;
    };
};

struct calc_table;
struct calculations_lengths;
struct style_box_style;
// The bookkeeping of a job that shares calculations. Turns reach it only through
// `CalcTable::owners`, so a product that never turns sharing on links none of it (P9).
struct calculations_sharing {
    void *self;
    // The id to use for `added`, the calculation last put into the table. One made outside a
    // turn is kept as long as the job.
    struct calc_id (*intern)(void *, struct calc_table *, struct txn_state *, struct calc_id);
    // Records that these lengths begin or stop using their calculations. The turn's end
    // releases those left without a user.
    void (*change)(void *, struct incremental_chunked_txn_undo *, struct use, struct calculations_lengths);
    // Ends one use, as the commit or the rollback of its turn reads it.
    void (*end)(void *, struct calc_table *, struct calc_id, struct use, bool);
    // Forgets every use: the `kept` entries stored so far stay as long as the table.
    void (*restart)(void *, size_t);
    bool (*is_named_by)(void *, const struct style_box_style *);
    void (*state_text)(void *, struct builder *);
};

enum calculations_lengths_kind : uint8_t {
    CALCULATIONS_LENGTHS_BOX,
    CALCULATIONS_LENGTHS_TEXT,
};
struct calculations_lengths {
    enum calculations_lengths_kind kind;
    union {
        const struct style_box_style *box;
        const struct style_text_style *text;
    };
};

struct calc_id_layout_calculations_record_map {
    struct calc_id_layout_calculations_record_map_entry *at;
    uint32_t count, room;
};

struct size_calc_id_list_map {
    struct size_calc_id_list_map_entry *at;
    uint32_t count, room;
};

struct calculations_owners {
    struct hash_index ids;
    struct calc_id_layout_calculations_record_map records;
    // The places of released calculations, by the entries each has room for.
    struct size_calc_id_list_map spare;
    // The entries stored before sharing began, which stay as long as the table.
    size_t kept;
};

struct layout_calculations_record {
    uint64_t hash;
    size_t len;
    size_t users;
};

struct bookmark {
    struct fragment_id fragment;
    uint64_t serial;
    size_t first;
    size_t end;
    struct size_set overlays;
    struct children_scroll_rows *scroll;
};

// Accumulates visual and flow bounds before the scrollport size is known.
struct scroll_content {
    struct i64_x4 bounds;
};

struct children_scroll_rows {
    struct scroll_content content;
    struct baselines baselines;
    struct epoch epoch;
};

// A job's bookmarks by box: none until a solver keeps a finished layout. The table is behind a
// trait object made only where one is kept, so a job whose solvers keep none links none of the
// table's code. It is the page table every job already holds for its boxes, a bookmark held apart
// from its slot: a job that keeps bookmarks links one more instance of it and no second kind of
// table, and the table is freed a bookmark and an overlay a step.
struct bookmarks {
    struct children_marks *value;
};

// The placements a kept layout saved, as they are read: its fragment's list, with the current
// layout of each retained overlay before `next` in its place.
struct saved {
    struct child_list children;
    size_t first;
    size_t end;
    size_t next;
};

struct bookmark_option;
struct children_marks {
    void *self;
    const struct bookmark *(*get)(void *, struct node_key);
    struct bookmark *(*get_mut)(void *, struct node_key);
    struct bookmark_option (*insert)(void *, struct node_key, struct bookmark);
    void (*overlay)(void *, struct node_key, size_t);
    struct bookmark_option (*remove)(void *, struct node_key);
    void (*retire)(void *, const struct fragment_arena *);
    bool (*is_empty)(void *);
};

struct child_resume {
    struct layout_tree *tree;
    const struct fragment_arena *arena;
    struct node_key node;
    struct child_list children;
    // The unchanged prefix, and the end of the edited range in the new list.
    size_t first;
    size_t end;
};

// A completed child layout can be kept when its solver proved independence.
struct completed_children {
    const struct fragment_arena *arena;
    struct bookmarks *bookmarks;
    struct node_key node;
    struct fragment_id fragment;
    uint64_t serial;
};

struct child_answers {
    uint64_t serial;
    struct layout_pages_pages_node_cache *caches;
};

// The last independent run. Only a solver that resumes reads its placements, so a job whose
// solvers resume nothing links none of what reads them.
struct saved_children {
    struct layout_tree *tree;
    struct job_state *state;
    const struct bookmark *mark;
    struct node_key node;
    struct space_id space;
    // What earlier calls read, and what this one leaves to be read.
    struct any *read;
};

// The turns with an edit since the last resize, and those between that resize and one before.
// They choose between two ways to the same boxes, so a rollback leaves them.
struct deferred_edits {
    struct u8_x2 value;
};

struct deferred_resize_list {
    struct deferred_resize *at;
    uint32_t count, room;
};

struct deferred_deferred {
    // Roots whose accepted layout recorded nothing below them.
    struct node_key_list roots;
    // The root being laid out, where nothing below it changed: its cold pass waits.
    struct node_key_option collecting;
    // A root is being laid out where nothing below it changed, also once its pass records.
    bool resizes;
    struct deferred_edits edits;
    // The root that settles: its pass takes nothing from the layout it replaces.
    struct node_key_option settling;
    // Resizes not recorded yet: one a root, and one more that the open turn made.
    struct deferred_resize_list waiting;
};

struct cold_obs_list {
    struct cold_obs *at;
    uint32_t count, room;
};

// What the last layout of a root at a new size asked of each box.
struct deferred_resize {
    struct node_key root;
    // The layout the last pass gave the root. It holds the fragments of the records that do
    // not hold their own.
    struct fragment_id layout;
    // Of earlier passes, those below a layout that the last pass reused.
    struct cold_obs_list below;
    // Of the last pass.
    struct cold_obs_list records;
    // A rollback drops it.
    bool of_turn;
};

// A set of runs, most of them of one pass, which numbered its own from after `base` on.
struct deferred_runs {
    uint64_t base;
    struct bool_list new;
    // A box laid out again in the space of its last layout keeps that run's number.
    struct u64_set old;
};

// The run of a box's solver that asks a question.
struct observe_caller {
    struct node_key node;
    enum solver solver;
    struct epoch epoch;
    // 0 in a measuring frame that joins no run.
    uint64_t run;
    // The run shares its serial with an earlier one whose answer the box above still holds:
    // the children keep what that one asked.
    bool joined;
    // The run is of an earlier turn. It vouches only for the children whose records are of
    // it: what became of another's is not known.
    bool earlier;
    bool measuring;
};

struct observe_kept {
    // How many of the recorded questions stay, from the first.
    size_t questions;
    // Those questions are of the caller's run, or of one that shares its serial.
    bool same_run;
    // Another run or parent replaced what an earlier run of the caller's serial asked.
    bool replaced;
};

// Whether a boundary held below a box since the box was laid out.
enum observe_held : uint8_t {
    OBSERVE_HELD_NOTHING,
    // The box's answers hold the layout that the boundary replaced.
    OBSERVE_HELD_BELOW,
    // As `Below`, but the cache has been emptied since: all it has is new.
    OBSERVE_HELD_FORGOTTEN,
    // Its accepted layout and its cache have what the boundary answered. A layout of its
    // parent can still hold an earlier one.
    OBSERVE_HELD_RENEWED,
};

// Whether the recorded questions are all that the parent asked.
enum missed : uint8_t {
    MISSED_NOTHING,
    // A run asked more than is recorded.
    MISSED_ASKED,
    // So did a measuring frame: a later run's list is not complete either.
    MISSED_STANDING,
};

struct space_name {
    uint32_t value;
};

// The space of a recorded question: that of the layout which answered it, or else a name.
struct observe_asked {
    struct space_name value;
};

enum observed_entry_kind : uint8_t {
    OBSERVED_ENTRY_BOX,
    OBSERVED_ENTRY_INTRINSIC,
    OBSERVED_ENTRY_ALLOWS,
};
// One question a parent solver asked a child during the parent's most recent run, together with
// the answer the parent observed. Packs `Solver` into the variant so each entry stays 16 bytes on
// 64-bit targets.
struct observed_entry {
    enum observed_entry_kind kind;
    union {
        struct {
            enum cache_kind first;
            enum solver second;
            struct observe_asked third;
            struct fragment_id fourth;
        } box;
        struct {
            enum solver first;
            struct intrinsic_answer *second;
        } intrinsic;
        // The parent read only that the widths allow one it gave: the sizes are the most
        // the minimum and the least the maximum can be.
        struct {
            enum solver first;
            struct intrinsic_answer *second;
        } allows;
    };
};

// How a record holds the answer that the parent read.
enum observe_reads : uint8_t {
    OBSERVE_READS_ANSWER,
    // As `ObservedEntry::Allows` does.
    OBSERVE_READS_LIMITS,
    // The parent read more than the record holds.
    OBSERVE_READS_MORE,
};

struct intrinsic_answer {
    struct compact_intrinsic_key input;
    struct min_max_sizes sizes;
};

struct observed_entry_x2 {
    struct observed_entry at[2];
};

enum observed_questions_kind : uint8_t {
    OBSERVED_QUESTIONS_EMPTY,
    OBSERVED_QUESTIONS_ONE,
    OBSERVED_QUESTIONS_TWO,
    OBSERVED_QUESTIONS_MANY,
};
// Inline-2 question list: single- and two-question nodes pay zero heap allocations before
// spilling to `Vec`.
struct observed_questions {
    enum observed_questions_kind kind;
    union {
        struct observed_entry one;
        struct observed_entry_x2 two;
        struct observed_entry_list many;
    };
};

struct observed_node {
    struct node_key parent_raw;
    struct epoch parent_epoch;
    uint64_t parent_run;
    uint64_t run_serial;
    // What the parent asked at its epoch: first the `standing` questions of its measuring
    // frames, whose answers it holds across layout runs, then those of every layout run of
    // the serial `parent_run`.
    struct observed_questions questions;
    struct fragment_id accepted_raw;
    uint8_t standing;
    enum missed missed;
    enum observe_held held;
    uint8_t flags;
};

struct held_fragment {
    struct fragment_arena first;
    struct fragment_id second;
};

// Replay overwrites each question with its new answer. Only the completed prefix owns arena
// references if a poll is abandoned or the boundary fails.
struct held_answers {
    struct fragment_arena arena;
    struct observed_entry_list *answers;
    size_t held;
};

struct job_budget {
    uint32_t remaining;
    uint32_t spent;
};

// The current allowance of a suspended layout operation. Only its caller refills it.
struct layout_checkpoints {
    struct job_budget value;
};

// Actual solver visits in a development layout budget.
struct layout_work {
    char unused;
};

struct receipt_op_list {
    struct receipt_op *at;
    uint32_t count, room;
};

struct layout_receipt {
    struct fragment_id_option base_root;
    struct fragment_id new_root;
    struct receipt_op_list ops;
};

struct accepted_layout {
    struct fragment_id root;
    struct layout_receipt receipt;
};

struct shape_ticket_shape_input_pair_list {
    struct shape_ticket_shape_input_pair *at;
    uint32_t count, room;
};

struct shape_batch {
    struct shape_ticket_shape_input_pair_list requests;
};

enum leaf_failure : uint8_t {
    LEAF_FAILURE_UNAVAILABLE,
    LEAF_FAILURE_INVALID_REPLY,
    LEAF_FAILURE_HAS_CHILDREN,
};

enum layout_refusal_kind : uint8_t {
    LAYOUT_REFUSAL_UNLINKED_SOLVER,
    LAYOUT_REFUSAL_UNSUPPORTED_SPACE,
    LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION,
    LAYOUT_REFUSAL_BUSY,
    LAYOUT_REFUSAL_UNKNOWN_NODE,
    LAYOUT_REFUSAL_UNSUPPORTED_WRITING_MODE,
    LAYOUT_REFUSAL_MISPLACED_FLEX_ITEM_KEYWORDS,
    LAYOUT_REFUSAL_GRID_TRACK_LIMIT,
    LAYOUT_REFUSAL_INVALID_LENGTH,
    LAYOUT_REFUSAL_LEAF,
};
struct layout_refusal {
    enum layout_refusal_kind kind;
    union {
        struct slice unlinked_solver;
        struct slice unsupported_fragmentation;
        struct {
            size_t maximum;
        } grid_track_limit;
        enum unit_diagnostic invalid_length;
        enum leaf_failure leaf;
    };
};

enum poll_kind : uint8_t {
    POLL_YIELDED,
    POLL_NEEDS_SHAPING,
    POLL_DONE,
    POLL_REFUSED,
};
struct poll {
    enum poll_kind kind;
    union {
        struct shape_batch needs_shaping;
        struct accepted_layout done;
        struct layout_refusal refused;
    };
};

enum question_kind_kind : uint8_t {
    QUESTION_KIND_LAYOUT,
    QUESTION_KIND_MEASURE,
    QUESTION_KIND_INTRINSIC,
};
struct question_kind {
    enum question_kind_kind kind;
    union {
        struct constraint_space layout;
        struct constraint_space measure;
        struct intrinsic_input intrinsic;
    };
};

enum frame_answer_kind : uint8_t {
    FRAME_ANSWER_LAYOUT,
    FRAME_ANSWER_INTRINSIC,
};
struct frame_answer {
    enum frame_answer_kind kind;
    union {
        struct fragment_id layout;
        struct min_max_sizes intrinsic;
    };
};

struct job_question {
    enum solver solver;
    struct node_key node;
    struct question_kind kind;
};

struct solver_frame;
struct measure_leaf;
struct step_context;
struct layout_pages_pages_leaf_memo;
struct layout_tree;
struct leaf_factory {
    struct solver_frame *(*frame)(const struct question_kind *, struct measure_leaf *);
    bool (*answer)(const struct question_kind *, struct measure_leaf *, const struct step_context *, struct epoch, struct layout_pages_pages_leaf_memo *, struct job_budget *, struct frame_answer *out, struct layout_refusal *error);
    bool (*apply_offer)(struct layout_tree *, struct node_key, struct constraint_space *, struct layout_refusal *error);
};

struct solver_frame_mut_layout_refusal_result_option;
struct solver_registry {
    bool (*block)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*grid)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*table)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*sticky)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*columns)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*shapes)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    bool (*balance)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
    struct solver_frame_mut_layout_refusal_result_option (*configured)(void *context, const struct job_question *);
    void *configured_context;
    bool (*configured_active)(void *context);
    void *configured_active_context;
    const struct leaf_factory *leaf;
};

struct frame_answer_layout_refusal_result_option;
struct cold_context;
struct frame_step;
struct solver_frame {
    void *self;
    // Keep a finished layout only when each direct child's offer is independent.
    void (*finished_children)(void *, struct completed_children);
    // Prepare a run from that layout under the same constraint space.
    bool (*resume)(void *, const struct saved_children *);
    // Release arena references and trim oversized scratch buffers before entering the current
    // layout's reusable frame pool.
    bool (*prepare_for_pool)(void *);
    // Reinitialize a pooled frame for a new node and question, reusing its heap allocation
    // and scratch vectors.
    bool (*recycle)(void *, struct node_key, const struct question_kind *);
    // Answers a simple empty box inline without popping or resetting the pooled frame.
    struct frame_answer_layout_refusal_result_option (*try_answer_inline)(void *, const struct question_kind *, const struct step_context *, struct job_budget *);
    // True only for built-in solvers whose box semantics match synchronous inline child
    // evaluation; custom and reference frames return `false`.
    bool (*allows_cold_inline_dispatch)(void *);
    // Synchronous fast-path for simple containers when per-child incremental observations are
    // not being recorded.
    struct frame_answer_layout_refusal_result_option (*try_answer_cold_inline)(void *, const struct question_kind *, const struct step_context *, struct cold_context *, struct job_budget *);
    struct frame_step (*step)(void *, struct step_context *, struct job_budget *);
};

enum shape_failure : uint8_t {
    SHAPE_FAILURE_UNAVAILABLE,
    SHAPE_FAILURE_SESSION_CLOSED,
    SHAPE_FAILURE_INVALID_REPLY,
};

struct child_answers_option {
    bool some;
    struct child_answers value;
};

struct space_id_epoch_pair_option {
    bool some;
    struct space_id_epoch_pair value;
};

struct frame_answer_layout_refusal_result {
    bool ok;
    union {
        struct frame_answer value;
        struct layout_refusal error;
    };
};

struct frame_answer_layout_refusal_result_option {
    bool some;
    struct frame_answer_layout_refusal_result value;
};

struct height_proof_option {
    bool some;
    enum height_proof value;
};

struct shaped_run_shared_shape_failure_result_list {
    struct shaped_run_shared_shape_failure_result *at;
    uint32_t count, room;
};

struct step_context {
    struct child_answers_option prior;
    struct layout_tree *tree;
    const struct fragment_arena *arena;
    struct node_key node;
    struct space_id_epoch_pair_option key;
    // Borrowed until the frame asks its next question or returns.
    struct frame_answer_layout_refusal_result_option child;
    struct height_proof_option child_proof;
    struct estimate_revision_option provisional;
    // Batch order, including any previously cached runs.
    struct shaped_run_shared_shape_failure_result_list shaping;
    const struct inline_cache_slot *inline_cache;
};

struct node_key_shape_input_pair_list {
    struct node_key_shape_input_pair *at;
    uint32_t count, room;
};

enum frame_step_kind : uint8_t {
    FRAME_STEP_CONTINUE,
    FRAME_STEP_ASK,
    FRAME_STEP_SHAPE,
    FRAME_STEP_FINISH,
    FRAME_STEP_REFUSE,
};
struct frame_step {
    enum frame_step_kind kind;
    union {
        struct job_question ask;
        struct node_key_shape_input_pair_list shape;
        // A layout answer transfers one arena reference to the runner.
        struct frame_answer finish;
        struct layout_refusal refuse;
    };
};

enum cache_input_kind : uint8_t {
    CACHE_INPUT_BOX,
    CACHE_INPUT_INTRINSIC,
};
struct cache_input {
    enum cache_input_kind kind;
    union {
        struct {
            enum cache_kind first;
            struct space_id second;
            struct epoch third;
        } box;
        struct intrinsic_input intrinsic;
    };
};

struct observe_caller_option {
    bool some;
    struct observe_caller value;
};

struct active_frame {
    bool poolable;
    enum solver solver_id;
    struct node_key node;
    struct observe_caller_option caller;
    uint64_t run_serial;
    // The serial it shares with an earlier run (`Caller::joined`).
    struct u64_option joins;
    struct cache_input input;
    struct solver_frame *solver;
    struct shaped_run_shared_shape_failure_result_list shaping;
    struct estimate_revision_option provisional;
};

struct shape_ticket_size_shape_input_pair_map {
    struct shape_ticket_size_shape_input_pair_map_entry *at;
    uint32_t count, room;
};

// Shared UTF-8 text and its lookup hash, accumulated as the paragraph is written.
struct shape_paragraph {
    struct paragraph_bytes *value;
};

struct shape_paragraph_shape_paragraph_pair {
    struct shape_paragraph first;
    struct shape_paragraph second;
};

struct shape_paragraph_shape_paragraph_pair_option {
    bool some;
    struct shape_paragraph_shape_paragraph_pair value;
};

// A face in the catalogue and its CSS pixel size. The face index alone is serialized in glyph
// records; size participates in every measurement key.
struct font_instance {
    uint32_t first;
    uint32_t second;
};

struct feature_set_id {
    uint32_t value;
};

struct bidi_level {
    uint8_t value;
};

struct shaper_script {
    uint32_t value;
};

struct lang {
    uint32_t value;
};

struct shape_input {
    struct shape_paragraph paragraph;
    struct size_range target;
    struct size_range context;
    struct font_instance font;
    struct feature_set_id features;
    struct bidi_level level;
    struct shaper_script script;
    struct lang lang;
    // Covers the font catalogue and metric-affecting style values.
    uint64_t metric_revision;
};

struct node_key_shape_input_shape_paragraph_size_tuple {
    struct node_key first;
    struct shape_input second;
    struct shape_paragraph third;
    size_t fourth;
};

struct node_key_shape_input_shape_paragraph_size_tuple_option {
    bool some;
    struct node_key_shape_input_shape_paragraph_size_tuple value;
};

struct shape_paragraph_option {
    bool some;
    struct shape_paragraph value;
};

struct posting {
    struct node_key_shape_input_pair_list inputs;
    struct shape_batch batch;
    struct shape_ticket_size_shape_input_pair_map tickets;
    struct shape_paragraph_shape_paragraph_pair_option shared_text;
    // One comparison, kept whole from its first poll to its last: the input whose paragraph
    // is being compared, the cached text of its hash it is compared with, and the bytes found
    // equal so far, a part of the text a poll. The cached text is held here and not looked up
    // again, since a reply to a cancelled batch may evict it from the cache between two
    // polls.
    struct node_key_shape_input_shape_paragraph_size_tuple_option held;
    // A paragraph found to differ from the cached text of its hash.
    struct shape_paragraph_option distinct;
};

struct active_frame_list {
    struct active_frame *at;
    uint32_t count, room;
};

struct solver_frame_mut_list {
    struct solver_frame **at;
    uint32_t count, room;
};

struct solver_frame_mut_list_x3 {
    struct solver_frame_mut_list at[3];
};

struct job_question_option {
    bool some;
    struct job_question value;
};

struct question_kind_option {
    bool some;
    struct question_kind value;
};

struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list {
    struct pages_page_u32_bool_min_max_sizes_pair_option_pair **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair {
    struct page_index index;
    struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

// The content widths found by a run, and whether only the max-content width counts, or `None`
// where the fast path has no max-content width. Those of earlier runs no longer count, and leave
// their room to the next.
struct width_memos {
    struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair pages;
    uint32_t run;
};

struct epoch_env_revision_pair {
    struct epoch first;
    struct env_revision second;
};

struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list {
    struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple *at;
    uint32_t count, room;
};

struct node_key_fragment_id_pair_list {
    struct node_key_fragment_id_pair *at;
    uint32_t count, room;
};

struct fragment_id_u64_pair_list {
    struct fragment_id_u64_pair *at;
    uint32_t count, room;
};

struct cold_obs_sink {
    struct cold_obs_list records;
    struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list bookmarks;
    // The layouts this pass put into the caches. What they rest on is in `records`.
    struct node_key_fragment_id_pair_list kept;
    // The layouts that measured a box which the same pass then laid out again, with their
    // runs.
    struct fragment_id_u64_pair_list measured;
    // Whether the pass records the content height of a box that it laid out.
    bool any_measured;
    uint64_t pass_serial;
    uint64_t last_serial;
    uint32_t drained_questions;
};

struct job_work {
    struct job_work_box_list *release;
    struct active_frame_list stack;
    struct solver_frame_mut_list_x3 frame_pool;
    struct frame_answer_layout_refusal_result_option answer;
    struct height_proof_option answer_proof;
    struct job_question_option pending_ask;
    struct question_kind_option root_cold;
    struct receipt_diff_job *diff;
    struct fragment_id_option root;
    bool preserve_layout_root;
    bool record_observations;
    // Nodes whose cold-inline path declined dynamically during this layout run.
    struct node_marks cold_declined;
    struct width_memos intrinsic_memos;
    // The turn and the environment `intrinsic_memos` were read in.
    struct epoch_env_revision_pair memos_of;
    // Whether the next widths become a memo though they are asked in no layout.
    bool keeps_widths;
    struct cold_obs_sink cold_obs;
    // What the box of the frame on top saved, while it is read: that frame waits. Only a
    // solver that resumes knows its type.
    struct any resuming;
    // The serial the root's runs share.
    struct u64_option joins;
    // A question asked inside a cold run is being answered: an empty stack is not the root's.
    bool nested;
    // The levels a cold run may descend, less those of the cold runs it is asked inside.
    uint8_t cold_depth;
    uint32_t next_run;
    struct shape_post *posting;
    size_t requested;
    size_t received;
    // The batch of queued writes this layout is applying, where one call did not apply it
    // whole.
    struct job_batch *batch;
};

// A batch of queued writes a layout in flight applies over its polls: the oldest `left` of the
// queue, counted when the batch begins. A write that arrives meanwhile is behind the batch and no
// part of it, so a host that keeps writing does not keep the layout from what follows its batch
// (LLP 1186 §3.3).
struct job_batch {
    size_t left;
    // The root's question, for a layout started behind the batch, which asks it when the
    // batch is applied. A layout that finished ahead of its batch has none: it is accepted
    // then.
    struct job_question_option root;
};

// Counts rather than sticky flags: replacing one contribution preserves its siblings'.
struct subtree_deps {
    struct u32_x2 percentage;
    struct u32_x2 calc;
    uint32_t available_block;
    uint32_t viewport;
    // Boxes that float or clear floats.
    uint32_t clearance;
    uint32_t nan_lengths;
};

struct u32_tree_node_box_pair_list {
    struct u32_tree_node_box_pair *at;
    uint32_t count, room;
};

struct node_key_list_option {
    bool some;
    struct node_key_list value;
};

struct text_source_id {
    uint64_t *value;
};

struct text_source_id_option {
    bool some;
    struct text_source_id value;
};

struct calc_expression_list {
    struct calc_expression *at;
    uint32_t count, room;
};

struct calc_table {
    struct calc_expression_list expressions;
    // Set only when a comparison is inserted, so a table without one links no comparison
    // evaluator.
    double (*compare)(const struct calc_table *, struct calc_id, struct layout_unit);
    struct calculations_sharing *owners;
};

struct shared_style_meta_list {
    struct shared_style_meta *at;
    uint32_t count, room;
};

struct simple_tree {
    // The dependencies of every anonymous text box: none.
    struct subtree_deps anonymous_deps;
    struct leaf_table *leaves;
    // A node is held apart from the table, whose spare room is then a pointer wide.
    struct u32_tree_node_box_pair_list slots;
    struct u32_list free;
    // A regrown slot starts beyond every key removed from the trimmed tail.
    uint32_t min_generation;
    uint32_t trim_cursor;
    struct node_key_list_option removed;
    struct epoch turn;
    uint64_t natural_gen;
    struct text_source_id_option text_identity;
    struct calc_table calc;
    // Box-local summaries only. A weak key cannot alias a later style at the same address.
    struct shared_style_meta_list shared_deps;
    // The text style of a node that sets none.
    struct style_text_style *plain_text;
};

struct simple_tree_write_list {
    struct simple_tree_write *at;
    uint32_t count, room;
};

struct pages_page_node_cache_box_list {
    struct pages_page_node_cache **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_node_cache {
    struct page_index index;
    struct pages_page_node_cache_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct pages_page_leaf_memo_box_list {
    struct pages_page_leaf_memo **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_leaf_memo {
    struct page_index index;
    struct pages_page_leaf_memo_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct pages_page_space_id_solver_fragment_id_triple_box_list {
    struct pages_page_space_id_solver_fragment_id_triple **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_space_id_solver_fragment_id_triple {
    struct page_index index;
    struct pages_page_space_id_solver_fragment_id_triple_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct pages_page_fragment_id_node_key_list_pair_box_list {
    struct pages_page_fragment_id_node_key_list_pair **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_fragment_id_node_key_list_pair {
    struct page_index index;
    struct pages_page_fragment_id_node_key_list_pair_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct node_key_fragment_id_option_map {
    struct node_key_fragment_id_option_map_entry *at;
    uint32_t count, room;
};

struct pages_page_u32_box_list {
    struct pages_page_u32 **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_u32 {
    struct page_index index;
    struct pages_page_u32_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct node_key_layout_refusal_pair {
    struct node_key first;
    struct layout_refusal second;
};

struct node_key_layout_refusal_pair_option {
    bool some;
    struct node_key_layout_refusal_pair value;
};

struct pages_page_declined_box_list {
    struct pages_page_declined **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_declined {
    struct page_index index;
    struct pages_page_declined_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct node_key_u64_pair {
    struct node_key first;
    uint64_t second;
};

struct node_key_u64_pair_option {
    bool some;
    struct node_key_u64_pair value;
};

struct solver_frame_mut_x3 {
    struct solver_frame *at[3];
};

struct inline_cache_slot {
    struct inline_cache_table *value;
};

struct job_state {
    uint64_t session;
    uint64_t generation;
    uint64_t serial;
    struct fragment_arena arena;
    struct layout_pages_pages_node_cache caches;
    struct layout_pages_pages_leaf_memo leaf_memos;
    // The first turn since memos were last dropped other than for an edit of their leaves, or
    // the largest one until it begins. An older leaf's memo may not hold all that was read.
    struct epoch memos_from;
    struct layout_pages_pages_space_id_solver_fragment_id_triple accepted_roots;
    struct layout_pages_pages_fragment_id_node_key_list_pair patched_live;
    // What `LayoutJob::accepted_fragment` found, which each operation that can change the
    // accepted layout or free a fragment of it empties.
    struct node_key_fragment_id_option_map placed;
    // For each node above a patched boundary, how many lie below it.
    struct layout_pages_pages_u32 patched_above;
    bool any_patched_descendant;
    struct node_key_layout_refusal_pair_option refused;
    // Whether a record may hold what a measuring frame asked.
    bool any_standing;
    // Whether the general solver has answered a question.
    bool any_general;
    // Whether it did for a fast run that records.
    bool any_handed_over;
    struct layout_pages_pages_declined declined;
    // The generation of the styles that a box was last noted under in `declined`.
    struct u64_option declined_under;
    // The root, and the tree's generation (`LayoutTree::natural_gen`), of the last resize
    // that found no box that may change at its content height.
    struct node_key_u64_pair_option unchanging;
    struct txn_state txn;
    struct bookmarks bookmarks;
    uint64_t pass_serial;
    uint64_t last_root_run_serial;
    struct job_work *current;
    struct job_work *spare_work;
    struct solver_frame_mut_x3 cold_dispatch;
    struct u8_x3 builtin_solvers;
    struct job_work_box_list *retired;
    bool reclaim_next;
    struct fragment_id_option accepted;
    uint32_t cancellations;
    struct shape_store *shaping;
    struct shaper *shaper;
    struct inline_cache_slot inline_cache;
    size_t caches_peak;
    struct deferred_deferred deferred;
};

struct layout_job {
    struct simple_tree tree;
    struct solver_registry registry;
    struct simple_tree_write_list writes;
    // A batch of queued writes is part applied: its turn of the tree is begun and some of it,
    // or of the boxes it removed, is left.
    bool applying;
    struct job_state state;
};

// The parts of a job a question reads and writes. The tree is only read, so a cold run that
// borrows it can ask a question of its own.
struct asking_simple_tree {
    struct simple_tree *tree;
    const struct solver_registry *registry;
    struct job_state *state;
};

struct min_max_sizes_option {
    bool some;
    struct min_max_sizes value;
};

// One child answer observed by a parent during a synchronous cold-inline run under `TX`. Holds no
// arena refcounts during the run.
struct cold_obs {
    struct node_key parent;
    enum solver parent_solver;
    uint64_t parent_run;
    struct node_key child;
    enum solver child_solver;
    // `Some(serial)` when `child` was solved fresh inside this cold-inline pass (store in
    // `NodeCache` and assign `obs.run_serial`); `None` when reused verbatim from
    // `prev`/cache.
    struct u64_option child_run;
    // Its space is the question.
    struct fragment_id fragment;
    // True if the parent depended on child content beyond that question.
    bool ineligible;
    // Whether the parent also measured the child with an unconstrained block axis, for a leaf
    // of a flex container without its own size. `fragment` also answers that for a leaf. For
    // a box with children the pass notes the layout that does (`ColdContext::note_measured`).
    bool measure_unconstrained_block;
    // Whether the pass kept another layout of a box without children for that answer
    // (`ColdContext::keep_layout`).
    bool content_kept;
    // Intrinsic widths used to size the child along the main axis of a row or the cross axis
    // of a column.
    struct min_max_sizes_option intrinsic_sizes;
    // The parent read only the max-content width, and `intrinsic_sizes` holds the lower bound
    // for min-content that a max-content-only question answers.
    bool max_content_only;
    // The parent read only that the widths allow the one it gave the child: `intrinsic_sizes`
    // has the most the minimum and the least the maximum can be for that.
    bool allows;
    // Set for a record that holds its fragment while a resize waits to be recorded.
    bool held;
};

struct frame_answer_option;
// Mutable session context for synchronous cold inline fast paths. Uses the job's existing
// `SolverRegistry` and shared stateless dispatch frames, so unused solvers link no code (P9) and
// deep recursion allocates no frames.
struct cold_context {
    // The job's memos, out of `state` while the context lives.
    struct layout_pages_pages_leaf_memo *leaf_memos;
    // The run's memos, out of `work` while the context lives.
    struct width_memos *intrinsic_memos;
    struct fragment_id_option prev;
    bool transient_decline;
    // A box that this resize had to lay out and whose styles the fast path does not take.
    struct node_key_option misfit;
    bool recording;
    // Whether boundaries patched in place since `prev` was accepted are looked for.
    bool patches;
    bool bookmarks;
    const struct solver_registry *registry;
    struct job_state *state;
    struct job_work *work;
    struct frame_answer_option (*general)(void *context, struct job_state *, struct job_work *, struct job_question, struct job_budget *);
    void *general_context;
    // In a resize that can hand boxes over, the generation of the styles: a box that the fast
    // path declined under them is handed over untried.
    struct u64_option known;
    // Whether an earlier run noted a box under `known`.
    bool any_known;
    // The box that this run answers.
    struct node_key root;
    // Whether this run may find a layout of the general solver, of a box that may change at
    // its content height. A resize looks for such a box when it is first asked. An edit does
    // not: it expects one once a resize has handed a box over.
    struct bool_option may_change;
    // The box being solved has no given width, so no child of it is answered generally.
    bool general_held;
    // Answers so far that this run's cold solvers did not work out themselves.
    uint32_t answers_taken;
    // Whether `prev` may hold such an answer. An edit starts from an accepted layout, whose
    // boxes were proved to stand at their sizes.
    bool prev_holds_taken;
    // Whether `prev` was made in this run, whose observations are not yet applied.
    bool prev_of_this_run;
    // The width that is enough for the question being asked. An answer's min-content width
    // over it is exact. One at or under it may be any from the exact one to `enough`, but
    // never raises that answer's max-content width: a solver whose minimum would raise the
    // maximum asks again for the exact one.
    struct layout_unit enough;
};

// A box that the fast path declined in runs that record. The general solver answers it at once
// for `left` more layouts: that costs time at most, never an answer.
struct declined {
    // The declines in a row, counted to 7.
    uint8_t streak;
    uint8_t left;
    // The generation of the styles that make the fast path decline the box in every resize.
    struct u64_option misfit;
    // Whether it declines the box only at a height that it is given.
    bool at_given_height;
};

struct fragment_id_fragment_id_pair_set {
    struct fragment_id_fragment_id_pair *at;
    uint32_t count, room;
};

// For each run of a cold pass, which counted on from this serial, the serial it shares with
// another run of its box, or 0.
struct runs_shared {
    uint64_t first;
    struct u64_list second;
    struct fragment_id_fragment_id_pair_set third;
};

struct shape_ticket {
    uint64_t session;
    uint64_t generation;
    uint64_t job_id;
    struct node_key node;
    struct epoch epoch;
    uint32_t run_index;
};

struct glyph_list {
    struct glyph *at;
    uint32_t count, room;
};

struct shaped_run {
    struct glyph_list glyphs;
    struct font_instance font;
    struct bool_list_option unsafe_to_break;
    struct bool_list_option unsafe_to_concat;
};

// A single-use ticket already delivered by the host. Only a fully checked run can enter the
// metric cache or reach its frame.
struct checking_shape {
    struct shape_ticket ticket;
    size_t index;
    struct shape_input input;
    struct shaped_run run;
    size_t checked;
};

struct shape_tables;
struct shape_store {
    void *self;
    const struct shape_tables *(*tables)(void *);
    struct shape_tables *(*tables_mut)(void *);
    void (*close)(void *, const struct fragment_arena *);
};

struct u64_shape_ticket_size_shape_input_pair_map_map {
    struct u64_shape_ticket_size_shape_input_pair_map_map_entry *at;
    uint32_t count, room;
};

struct checking_shape_list {
    struct checking_shape *at;
    uint32_t count, room;
};

struct shape_input_shared_shaped_run_shared_map {
    struct shape_input_shared_shaped_run_shared_map_entry *at;
    uint32_t count, room;
};

struct shape_input_shared_list {
    struct shape_input **at;
    uint32_t count, room;
};

struct u64_shape_paragraph_u32_pair_map {
    struct u64_shape_paragraph_u32_pair_map_entry *at;
    uint32_t count, room;
};

struct shape_tables {
    struct u64_shape_ticket_size_shape_input_pair_map_map pending;
    struct checking_shape_list checking;
    struct shape_input_shared_shaped_run_shared_map shapes;
    struct shape_input_shared_list shape_order;
    // The paragraph that stands for a text in the cache, by the text's hash, and how many
    // cached inputs hold it. Every cached input of a hash holds this allocation and no other.
    // A paragraph posted again is another allocation of an equal text, which `post` compares
    // with this one a part a poll and then replaces by it, and a reply whose text is another
    // allocation is cached only where it is short enough to compare in its call
    // (`finish_shape`), so that the cache is searched by identity and never compares a whole
    // text.
    struct u64_shape_paragraph_u32_pair_map texts;
};

// The core's measured-leaf jobs never post a shaping batch.
struct shape_post {
    void *self;
    struct posting *(*posting)(void *);
    struct shape_batch (*finish)(void *, uint64_t, struct shape_tables *);
    void (*close)(void *, const struct fragment_arena *);
};

// The writes of one session advance epochs and journal removed nodes.
struct tree_mutations {
    void *self;
    // Removal journal drained by the job after writes.
    struct node_key_list *(*removed_nodes)(void *);
    struct epoch (*begin_turn)(void *);
    struct epoch (*turn)(void *);
    void (*touch_local)(void *, struct node_key);
};

// Compact per-item placement metadata recorded for incremental Grid Lanes updates (12 B).
struct lane_item_record {
    uint16_t start_lane;
    uint16_t span;
    // Outer stacking-axis start relative to content-box start (in 1/64 px).
    int32_t stack_start;
    // Outer stacking-axis extent (margin_before + border_box + margin_after, in 1/64 px).
    int32_t outer_stack;
};

struct lane_item_record_list_shared_list {
    struct lane_item_record_list **at;
    uint32_t count, room;
};

// Persistent chunked list of `LaneItemRecord`s (64 items/chunk). Cloning copies only the `Rc`
// chunk directory (`N / 64` pointers), so appending 1 item or updating 1 item copies at most one
// 64-item chunk (`768 B`).
struct lane_item_list {
    struct lane_item_record_list_shared_list chunks;
    size_t len;
};

// Sparse checkpoint of Grid Lanes running state right before `item_idx`.
struct lane_checkpoint {
    size_t item_idx;
    uint32_t cursor;
    // Each lane's end, past the gap that follows its last item.
    struct i64_list ends;
    // The first and last lines of the items so far.
    struct baselines baselines;
};

enum style_align_self : uint8_t {
    STYLE_ALIGN_SELF_AUTO,
    STYLE_ALIGN_SELF_NORMAL,
    STYLE_ALIGN_SELF_STRETCH,
    STYLE_ALIGN_SELF_START,
    STYLE_ALIGN_SELF_END,
    STYLE_ALIGN_SELF_FLEX_START,
    STYLE_ALIGN_SELF_FLEX_END,
    STYLE_ALIGN_SELF_CENTER,
    STYLE_ALIGN_SELF_BASELINE,
    STYLE_ALIGN_SELF_LAST_BASELINE,
};

enum grid_alignment_kind : uint8_t {
    GRID_ALIGNMENT_STANDARD,
    GRID_ALIGNMENT_SAFE,
    GRID_ALIGNMENT_UNSAFE,
    GRID_ALIGNMENT_SELF_START,
    GRID_ALIGNMENT_SELF_END,
    GRID_ALIGNMENT_LEFT,
    GRID_ALIGNMENT_RIGHT,
};
struct grid_alignment {
    enum grid_alignment_kind kind;
    union {
        enum style_align_self standard;
        enum style_align_self safe;
        // `unsafe`. It differs from `Self::Standard` only for an absolute box that
        // overflows the space between its insets (CSS Align 3 §4.4).
        enum style_align_self unsafe;
        struct {
            bool safe;
        } self_start;
        struct {
            bool safe;
        } self_end;
        struct {
            bool safe;
        } left;
        struct {
            bool safe;
        } right;
    };
};

enum style_align_items : uint8_t {
    STYLE_ALIGN_ITEMS_NORMAL,
    STYLE_ALIGN_ITEMS_STRETCH,
    STYLE_ALIGN_ITEMS_START,
    STYLE_ALIGN_ITEMS_END,
    STYLE_ALIGN_ITEMS_FLEX_START,
    STYLE_ALIGN_ITEMS_FLEX_END,
    STYLE_ALIGN_ITEMS_CENTER,
    STYLE_ALIGN_ITEMS_BASELINE,
    STYLE_ALIGN_ITEMS_LAST_BASELINE,
};

// What places the items of column lanes besides the tracks and the items themselves.
struct lanes_shape {
    struct layout_unit grid_gap;
    struct layout_unit stack_gap;
    // The content size the items' percentages resolve against in the stacking axis.
    struct layout_unit_option stack_basis;
    int64_t tolerance;
    struct layout_point content_start;
    struct layout_sides padding;
    struct layout_sides border;
    struct grid_alignment justify_items;
    enum style_align_items align_items;
};

struct lane_checkpoint_shared_list {
    struct lane_checkpoint **at;
    uint32_t count, room;
};

// Saved incremental state for the last completed layout of a container of column lanes. Holds no
// retained `FragmentId` references (matched against `prev_frag` by ID).
struct lanes_record {
    struct fragment_id fragment;
    struct space_id space;
    struct lanes_shape shape;
    // The start and size of each track, and whether its items' automatic minimums can widen
    // it.
    struct i64_layout_unit_bool_triple_list tracks;
    // Sparse checkpoints every `LANE_CHECKPOINT_STRIDE` items (shared via `Rc` for O(1)
    // clone).
    struct lane_checkpoint_shared_list checkpoints;
    // True when every placed item's overflow lies strictly inside the container border-box
    // and the container has auto stacking-axis size (so `overflow == border_box(size)` in
    // O(1)).
    bool overflow_contained;
    // Running state right after `items.len()` items, for O(1) tail append.
    struct lane_checkpoint *tail;
    // Per-in-flow-item placement records (1:1 with `fragment.children`).
    struct lane_item_list items;
};

struct lanes_table {
    void *self;
    struct lanes_record *(*get)(void *, struct node_key);
    void (*put)(void *, struct node_key, struct lanes_record *);
    struct node_key_list (*containers)(void *);
    bool (*pop_one)(void *);
};

struct measure_leaf_mut_option;
// Each measured node's posted source, or `None` while the node awaits a post for its current
// font. The first post creates it, so a tree that measures no leaf carries no table and links
// none of this.
struct leaf_table {
    void *self;
    struct measure_leaf_mut_option (*get)(void *, struct node_key);
    void (*set)(void *, struct node_key, struct measure_leaf_mut_option);
    bool (*save)(void *, struct node_key);
    struct measure_leaf *(*saved)(void *, size_t);
    void (*restore)(void *, struct node_key, bool);
    void (*clear_saved)(void *, size_t);
    bool (*retire_saved)(void *);
};

struct pages_page_measure_leaf_mut_box_list {
    struct pages_page_measure_leaf_mut **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_measure_leaf_mut {
    struct page_index index;
    struct pages_page_measure_leaf_mut_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct measure_leaf_mut_list {
    struct measure_leaf **at;
    uint32_t count, room;
};

struct measured_leaves {
    struct layout_pages_pages_measure_leaf_mut entries;
    struct measure_leaf_mut_list saved;
};

enum leaf_query_kind : uint8_t {
    LEAF_QUERY_INTRINSIC,
    LEAF_QUERY_BOX,
};
// What a leaf is asked: an intrinsic contribution, or a box in a space.
struct leaf_query {
    enum leaf_query_kind kind;
    union {
        struct {
            bool max_content_only;
        } intrinsic;
    };
};

struct leaf_frame {
    struct measure_leaf *source;
    struct constraint_space space;
    struct leaf_query query;
};

struct leaf_constraints {
    struct layout_unit_x2 min;
    struct layout_unit_x2 max;
    struct layout_unit_option_x2 known;
};

enum leaf_sizing_kind : uint8_t {
    LEAF_SIZING_INTRINSIC,
    LEAF_SIZING_BLOCK,
    LEAF_SIZING_BLOCK_TEXT,
    LEAF_SIZING_REPLACED,
    LEAF_SIZING_BUTTON,
};
struct leaf_sizing {
    enum leaf_sizing_kind kind;
    union {
        // A block whose content size is `em` multiples of its own font size, whatever its
        // host reports, and whose automatic inline size in a block container fills the
        // offer (a determinate progress: 10 by 1).
        struct {
            struct u8_x2 em;
        } block;
        struct {
            bool ratio_from_host;
        } replaced;
    };
};

struct min_max_sizes_x2 {
    struct min_max_sizes at[2];
};

struct leaf_metrics {
    struct layout_unit_x2 size;
    bool has_natural_size;
    // Whether a percentage width resolves against zero in the least contribution (CSS Sizing
    // 3 §5.2.2), as a text field's does.
    bool compresses;
    struct min_max_sizes_x2 contributions;
    struct f64_option ratio;
    struct layout_unit_option baseline;
    // The widest line of text, which can exceed the inline size it was given. An answer read
    // from a memo has zero: its lines fit, or its style shows none past the box.
    struct layout_unit widest_line;
};

// A read of immutable, already acquired host data. A changed source is installed through a tree
// write. A constrained answer must echo each known content size.
struct measure_leaf {
    void *self;
    // The sole inline offer, natural block size and unclamped baseline if these determine
    // every retained answer. Recheck at the given width.
    bool (*text_offer)(void *, struct layout_unit_option, struct layout_unit_x3_option *out, enum leaf_failure *error);
    // Whether the source is text that shows past its box, not a control that scrolls it.
    bool (*text_can_overflow)(void *);
    // Unwrapped text width, height and baseline when no minimum is requested.
    bool (*unwrapped_text)(void *, struct layout_unit_x3_option *out, enum leaf_failure *error);
    // The last measured first line from the content top, wherever the box puts its baseline.
    int32_t (*first_line)(void *);
    // At a fixed inline size the source has no ratio and both block contributions equal its
    // natural height. Supplying the returned block size again preserves the size and
    // baseline.
    bool (*natural_block_is_final)(void *);
    // Whether the baseline moves up to the bottom edge of a box too short for it, as a
    // control's does. A line of text overflows such a box and keeps its baseline.
    bool (*baseline_stays_in_box)(void *);
    // Minimum inline width from which the most recent constrained measurement is guaranteed
    // width-invariant (e.g. `Some(ZERO)` for `white-space: nowrap|pre`, or an unwrapped
    // line's intrinsic width), allowing `LeafMemo` to reuse it across wider or equal offers.
    struct layout_unit_option (*width_invariant_from)(void *);
    // A kept answer was used at this width without asking the source, so the width that
    // `text_offer` knows is not the only one.
    void (*reused_at)(void *, struct layout_unit);
    bool (*measure)(void *, struct layout_unit_option_x2, struct leaf_metrics *out, enum leaf_failure *error);
};

struct default_hasher {
    uint64_t value;
};

struct line_glyph_list {
    struct line_glyph *at;
    uint32_t count, room;
};

struct line_text_range_list {
    struct line_text_range *at;
    uint32_t count, room;
};

// The end of a complete text fragment can extend past its last character's caret. The signed
// advance extends the fragment toward its visual edge.
struct line_selection_extension {
    struct size_range source;
    struct layout_unit advance;
};

struct line_selection_extension_option {
    bool some;
    struct line_selection_extension value;
};

struct line_atomic_list {
    struct line_atomic *at;
    uint32_t count, room;
};

struct line_record {
    struct size_range bytes;
    struct size_range source;
    struct layout_point origin;
    struct layout_unit height;
    // The baseline relative to this line's top.
    struct layout_unit baseline;
    struct layout_unit used;
    bool forced;
    struct line_glyph_list glyphs;
    struct line_text_range_list text_ranges;
    struct line_selection_extension_option selection_extension;
    // Scrollable inline start and end in fragment coordinates.
    struct layout_unit_x2 inline_extent;
    struct line_atomic_list atomics;
};

// The selection interval of a source character with no painted glyph.
struct line_text_range {
    uint32_t character;
    struct size_range source;
    // Inline start and placed baseline.
    struct layout_point position;
    struct layout_unit width;
};

struct glyph {
    uint32_t id;
    float advance;
    float x_offset;
    float y_offset;
    uint32_t cluster;
};

struct line_glyph {
    struct glyph glyph;
    uint32_t face;
    struct size_range source;
    struct layout_point position;
};

struct line_atomic {
    struct node_key node;
    struct size_range source;
    struct layout_rect bounds;
};

// The hash a block's lines are interned under: each record's glyphs, then its other fields,
// record by record, then their number. A producer adds a line's glyphs as it writes them and the
// rest once the line is complete, a bounded number of parts a call (`add_part`): no call hashes a
// record whole, and publishing a block hashes only what its last calls left.
struct lines_hash {
    struct default_hasher hasher;
    size_t lines;
    // The glyphs of the next record already added.
    size_t glyphs;
    // The parts after its glyphs already added (`add_part`).
    size_t rest;
};

struct line_record_list {
    struct line_record *at;
    uint32_t count, room;
};

struct line_record_list_option {
    bool some;
    struct line_record_list value;
};

// A lookup owns the offered lines while it compares the contents of matching hash buckets. IDs
// increase, so a removed candidate can be skipped on resume.
struct line_intern {
    struct line_record_list_option records;
    uint64_t hash;
    // The hash of lines offered without one, until the lookup has taken it.
    struct lines_hash *hashing;
    // The arena the lookup began in: an id, and a place in the list of that id, are that
    // arena's alone, and lines it gives up are that arena's to free.
    struct fragment_storage *within;
    struct lines_id_option after;
    struct lines_id_option candidate;
    size_t line;
    size_t field;
};

// An arena without an inline producer never constructs this table.
struct line_table {
    void *self;
    struct lines_id_option (*poll)(void *, struct line_intern *, struct job_budget *);
    struct line_record_list *(*records)(void *, uint32_t);
    void (*retain)(void *, uint32_t);
    // The steps that free the list a line at a time, when this was its last reference and no
    // reader holds the list still.
    struct fragment_steps *(*release)(void *, uint32_t);
};

struct lines_entry {
    struct line_record_list *records;
    uint64_t hash;
    size_t references;
};

struct u64_lines_id_pair_set {
    struct u64_lines_id_pair *at;
    uint32_t count, room;
};

struct pages_page_lines_entry_box_list {
    struct pages_page_lines_entry **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_lines_entry {
    struct page_index index;
    struct pages_page_lines_entry_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct interned_lines {
    uint32_t next;
    struct u64_lines_id_pair_set by_hash;
    struct layout_pages_pages_lines_entry values;
};

// Opaque session-owned inline preparation cache stored on `JobState` behind a `P9` trait object:
// sessions without inline formatting link none of its code and pay zero heap bytes, and its
// lifetime is strictly acyclic with `FragmentArena` (`LLP 1186.004` D3).
struct inline_cache_table {
    void *self;
    enum any_kind kind;
    struct any (*as_any_mut)(void *);
    void (*evict_node)(void *, struct node_key, const struct fragment_arena *);
    void (*close)(void *, const struct fragment_arena *);
};

enum parent_kind : uint8_t {
    PARENT_FLEX,
    PARENT_GRID,
};
struct parent {
    enum parent_kind kind;
    union {
        // With the tree's generation, under which answers are kept.
        struct {
            const struct fragment_arena *first;
            struct u64_option second;
        } flex;
        const struct fragment_arena *grid;
    };
};

struct fragment_u32_pair_option_list {
    struct fragment_u32_pair_option *at;
    uint32_t count, room;
};

struct pages_page_fragment_u32_pair {
    unsigned __int128 number;
    struct fragment_u32_pair_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct u64_constraint_space_size_triple_option_list {
    struct u64_constraint_space_size_triple_option *at;
    uint32_t count, room;
};

struct pages_page_u64_constraint_space_size_triple {
    unsigned __int128 number;
    struct u64_constraint_space_size_triple_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct u64_exclusion_space_size_triple_option_list {
    struct u64_exclusion_space_size_triple_option *at;
    uint32_t count, room;
};

struct pages_page_u64_exclusion_space_size_triple {
    unsigned __int128 number;
    struct u64_exclusion_space_size_triple_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct pages_page_u64_u8_list_size_triple {
    unsigned __int128 number;
    struct u64_u8_list_size_triple_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct pages_page_u64_u32_pair {
    unsigned __int128 number;
    struct u64_u32_pair_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct pages_page_u64 {
    unsigned __int128 number;
    struct u64_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct epoch_u64_u8_triple_option_list {
    struct epoch_u64_u8_triple_option *at;
    uint32_t count, room;
};

struct pages_page_epoch_u64_u8_triple {
    unsigned __int128 number;
    struct epoch_u64_u8_triple_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct node_cache_option_list {
    struct node_cache_option *at;
    uint32_t count, room;
};

struct pages_page_node_cache {
    unsigned __int128 number;
    struct node_cache_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct leaf_memo_option_list {
    struct leaf_memo_option *at;
    uint32_t count, room;
};

struct pages_page_leaf_memo {
    unsigned __int128 number;
    struct leaf_memo_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct space_id_solver_fragment_id_triple_option_list {
    struct space_id_solver_fragment_id_triple_option *at;
    uint32_t count, room;
};

struct pages_page_space_id_solver_fragment_id_triple {
    unsigned __int128 number;
    struct space_id_solver_fragment_id_triple_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct fragment_id_node_key_list_pair_option_list {
    struct fragment_id_node_key_list_pair_option *at;
    uint32_t count, room;
};

struct pages_page_fragment_id_node_key_list_pair {
    unsigned __int128 number;
    struct fragment_id_node_key_list_pair_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct pages_page_u32 {
    unsigned __int128 number;
    struct u32_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct declined_option_list {
    struct declined_option *at;
    uint32_t count, room;
};

struct pages_page_declined {
    unsigned __int128 number;
    struct declined_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct receipt_edge_option_list {
    struct receipt_edge_option *at;
    uint32_t count, room;
};

struct pages_page_receipt_edge {
    unsigned __int128 number;
    struct receipt_edge_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct u32_bool_min_max_sizes_pair_option_pair_option_list {
    struct u32_bool_min_max_sizes_pair_option_pair_option *at;
    uint32_t count, room;
};

struct pages_page_u32_bool_min_max_sizes_pair_option_pair {
    unsigned __int128 number;
    struct u32_bool_min_max_sizes_pair_option_pair_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct bookmark_box_list {
    struct bookmark **at;
    uint32_t count, room;
};

struct pages_page_bookmark_box {
    unsigned __int128 number;
    struct bookmark_box_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct lines_entry_option_list {
    struct lines_entry_option *at;
    uint32_t count, room;
};

struct pages_page_lines_entry {
    unsigned __int128 number;
    struct lines_entry_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct measure_leaf_mut_option_list {
    struct measure_leaf_mut_option *at;
    uint32_t count, room;
};

struct pages_page_measure_leaf_mut {
    unsigned __int128 number;
    struct measure_leaf_mut_option_list slots;
    // Upper 64-bit tag (`slot >> 32`) per slot on primary pages that hold any nonzero tag.
    // Empty (zero allocation) when all keys on the page have `tag == 0`.
    struct u64_list tags;
    size_t live;
};

struct pages_page_epoch_u64_u8_triple_box_list {
    struct pages_page_epoch_u64_u8_triple **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_epoch_u64_u8_triple {
    struct page_index index;
    struct pages_page_epoch_u64_u8_triple_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct pages_page_receipt_edge_box_list {
    struct pages_page_receipt_edge **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_receipt_edge {
    struct page_index index;
    struct pages_page_receipt_edge_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

struct pages_page_bookmark_box_box_list {
    struct pages_page_bookmark_box **at;
    uint32_t count, room;
};

// A table of the pages that have a live slot. A page keeps its place in memory as the list of
// them grows. Increasing page numbers address a chunked directory directly from its first chunk
// with a live page; other page numbers share a chunked 128-bit radix index and never shift or
// rehash.
struct layout_pages_pages_bookmark_box {
    struct page_index index;
    struct pages_page_bookmark_box_box_list pages;
    size_t live;
    // Live entries on overflow pages (`number >= PRIMARY_LIMIT`).
    size_t overflow;
    // The primary page number and page index a lookup last resolved: a box's tables are read
    // many times in a row on one page. `remove_page` forgets it.
    struct u32_u32_pair recent;
    bool dense;
};

// The slots of up to `PAGES_PER_CHUNK` consecutive pages, `ABSENT` where a page is gone and none
// once a full chunk has lost every page, and how many are not.
struct dense_chunk {
    struct u32_list slots;
    size_t live;
};

struct mark_page {
    struct u64_x4 bits;
    struct u32_x256 gens;
};

enum pages_mark_kind : uint8_t {
    PAGES_MARK_LEAF,
    PAGES_MARK_BRANCH,
};
struct pages_mark {
    enum pages_mark_kind kind;
    union {
        struct {
            uint64_t word;
            uint64_t bits;
        } leaf;
        struct {
            uint64_t bit;
            struct size_x2 children;
        } branch;
    };
};

enum dir_node_kind : uint8_t {
    DIR_NODE_LEAF,
    DIR_NODE_BRANCH,
};
struct dir_node {
    enum dir_node_kind kind;
    union {
        struct {
            unsigned __int128 number;
            uint32_t slot;
            uint32_t parent;
        } leaf;
        struct {
            unsigned __int128 mask;
            uint32_t parent;
            struct u32_x2 children;
        } branch;
    };
};

struct dir_node_list_list {
    struct dir_node_list *at;
    uint32_t count, room;
};

struct sparse_index {
    struct dir_node_list_list chunks;
    uint32_t entries;
    uint32_t root;
};

enum paint_entry_kind : uint8_t {
    PAINT_ENTRY_BOX,
    PAINT_ENTRY_GROUP,
};
struct paint_entry {
    enum paint_entry_kind kind;
    union {
        uint32_t box;
        uint32_t group;
    };
};

struct positioned_margins {
    struct layout_unit_option_x4 placement;
    struct layout_unit_x4 sizing;
};

enum auto_size : uint8_t {
    AUTO_SIZE_FIT_CONTENT,
    AUTO_SIZE_NORMAL,
    AUTO_SIZE_STRETCH,
};

// The inset-modified space in one child axis, before and after margins. Only opposing definite
// insets can stretch an automatic size.
struct positioned_axis {
    struct layout_unit available;
    struct layout_unit room;
    enum auto_size auto_;
};

// A preferred width-to-height ratio, preserving the authored components.
struct ratio_aspect_ratio {
    float width;
    float height;
    // Written with `auto`, it relates content-box dimensions.
    bool content_box;
};

// Block limits that depend on the fitted inline size. With an automatic target the preferred
// ratio supplies the block size as well.
struct block_fit {
    struct layout_unit_option target;
    struct layout_unit_x2 limits;
};

struct ratio_block {
    struct ratio_aspect_ratio ratio;
    struct layout_unit_x2 edges;
    struct block_fit fit;
};

struct ratio_block_option {
    bool some;
    struct ratio_block value;
};

struct inline_bounds {
    struct layout_unit_option preferred;
    struct layout_unit_x2 intrinsic;
    struct layout_unit_x2 transferred;
    struct layout_unit_x2 limits;
    bool content_min;
    struct ratio_block_option block;
};

struct inline_bounds_option {
    bool some;
    struct inline_bounds value;
};

struct positioned_inline_fit {
    struct layout_unit_option block;
    struct inline_bounds_option bounds;
};

struct positioned_inline_fit_option {
    bool some;
    struct positioned_inline_fit value;
};

// Fit the inline size before layout. A preferred ratio transfers that size to intrinsic block
// limits. Otherwise the child resolves those limits while laying out its contents.
struct positioned_fit {
    struct constraint_space space;
    struct positioned_inline_fit_option inline_;
};

struct receipt_geometry {
    struct layout_size size;
    struct layout_rect overflow;
    struct scroll_geometry *scroll;
    struct layout_sides padding;
    struct layout_sides border;
    struct lines_id_option lines;
    struct baselines baselines;
};

struct node_key_u32_pair {
    struct node_key first;
    uint32_t second;
};

struct node_key_u32_pair_option {
    bool some;
    struct node_key_u32_pair value;
};

struct layout_receipt_placement {
    struct node_key_u32_pair_option parent;
    struct layout_point offset;
    size_t ordinal;
};

struct scene_record {
    struct receipt_geometry geometry;
    struct layout_receipt_placement placement;
};

enum receipt_op_kind : uint8_t {
    RECEIPT_OP_INSERT,
    RECEIPT_OP_UPDATE,
    RECEIPT_OP_REPLACE,
    RECEIPT_OP_REMOVE,
    RECEIPT_OP_REORDER,
};
struct receipt_op {
    enum receipt_op_kind kind;
    union {
        struct {
            struct node_key_u32_pair key;
            struct scene_record record;
        } insert;
        struct {
            struct node_key_u32_pair key;
            struct receipt_geometry geometry;
        } update;
        // Re-place a box relative to its parent's border box.
        struct {
            struct node_key_u32_pair key;
            struct node_key_u32_pair_option parent;
            struct layout_point offset;
        } replace;
        struct {
            struct node_key_u32_pair key;
        } remove;
        struct {
            struct node_key_u32_pair key;
            size_t ordinal;
        } reorder;
    };
};

struct receipt_visit {
    struct fragment_id id;
    struct layout_receipt_placement place;
};

struct receipt_edge {
    struct receipt_visit visit;
    size_t side;
};

struct node_key_u32_pair_receipt_edge_pair_list {
    struct node_key_u32_pair_receipt_edge_pair *at;
    uint32_t count, room;
};

enum edge_table_kind : uint8_t {
    EDGE_TABLE_SMALL,
    EDGE_TABLE_PAGED,
};
struct edge_table {
    enum edge_table_kind kind;
    union {
        struct node_key_u32_pair_receipt_edge_pair_list small;
        struct {
            struct layout_pages_pages_receipt_edge pages;
            size_t changes;
        } paged;
    };
};

struct fragment_id_node_key_u32_pair_pair_list {
    struct fragment_id_node_key_u32_pair_pair *at;
    uint32_t count, room;
};

struct unmatched {
    struct edge_table table;
    struct fragment_id_node_key_u32_pair_pair_list by_id;
    struct size_x2 counts;
};

struct fragment_id_option_x2 {
    struct fragment_id_option at[2];
};

struct receipt_children {
    struct fragment_id_option_x2 ids;
    size_t index;
};

// The boundaries patched since the fragments being compared were made: the live fragment of each,
// and for each node above one how many lie below it. Lent by the job for one comparison, so a
// comparison costs what it visits, not what is patched.
struct diff_overrides {
    struct layout_pages_pages_fragment_id_node_key_list_pair *live;
    struct layout_pages_pages_u32 *above;
    struct node_key_list *consumed;
};

struct receipt_op_list_list {
    struct receipt_op_list *at;
    uint32_t count, room;
};

// Growing the receipt moves at most a chunk. Once its length is known, each remaining charge
// copies one chunk into the flat public receipt.
struct operations {
    struct receipt_op_list_list chunks;
    struct receipt_op_list tail;
    struct receipt_op_list collected;
    size_t next;
    // The charge pays for the whole comparison, and `tail` takes every operation.
    bool direct;
};

// One charge of a comparison: `room` is how many children it still visits.
struct receipt_walk {
    struct fragment_storage *store;
    struct diff_overrides_option *patches;
    struct operations *ops;
    struct receipt_children_list *lists;
    size_t room;
};

struct receipt_diff_job {
    struct fragment_arena arena;
    struct fragment_id_option base;
    struct fragment_id root;
    struct operations ops;
    bool started;
    struct receipt_children_list lists;
    struct unmatched unmatched;
    bool finished;
};

struct layout_job_box_list {
    struct layout_job **at;
    uint32_t count, room;
};

struct layout_releases {
    struct layout_job_box_list waiting;
    struct layout_job *active;
};

struct live_job_simple_tree_layout_releases {
    struct layout_job *job;
    struct layout_releases owner;
};

struct scroll_geometry {
    // Scrollport relative to the fragment's border box.
    struct layout_rect port;
    // Reachable overflow relative to the scrollport's physical padding edge.
    struct layout_rect overflow;
};

struct font_metrics {
    float ascent;
    float descent;
    float line_gap;
    float x_height;
    float alphabetic_baseline;
    float ideographic_baseline;
    float hanging_baseline;
};

struct paragraph_bytes {
    struct slice text;
    uint64_t hash;
};

struct shape_request {
    struct slice paragraph;
    const struct shape_paragraph *shared;
    struct size_range target;
    struct size_range context;
    struct font_instance font;
    struct feature_set_id features;
    struct bidi_level level;
    struct shaper_script script;
    struct lang lang;
};

struct shaper_capabilities {
    bool range_in_context;
    bool unsafe_to_break;
    bool unsafe_to_concat;
};

struct segmentation {
    struct size_list boundaries;
    struct slice provider;
    struct slice version;
};

// One host post for a paragraph's independently itemized runs.
struct collect_shapes {
    void *self;
    void (*reserve)(void *, size_t);
    void (*collect)(void *, const struct shape_request *);
    bool (*poll_batch)(void *);
};

struct shaped_run_option;
struct shape_paragraph_option_option;
struct size_range_font_instance_pair_list;
struct style_font_style;
struct segmentation_option;
struct shaper {
    void *self;
    struct collect_shapes *(*collector)(void *);
    struct shaped_run (*shape)(void *, const struct shape_request *);
    // A paragraph retaining its preparation can wait for the requested run.
    struct shaped_run_option (*poll_shape)(void *, const struct shape_request *);
    // A paragraph shows its text before it asks for a run of it. A shaper that holds runs of
    // an equal text under another allocation answers with that one, which the paragraph then
    // asks by; it may compare the two a part a poll.
    struct shape_paragraph_option_option (*poll_text)(void *, const struct shape_paragraph *);
    struct font_metrics (*metrics)(void *, struct font_instance);
    struct size_range_font_instance_pair_list (*fallback)(void *, struct slice, const struct style_font_style *, struct lang);
    // Host limit on target bytes in one request. The itemizer also caps the request.
    size_t (*fallback_window_limit)(void *);
    // Certify that unchanged text keeps its fallback faces when an edit changes the paragraph
    // or repartitions the targets.
    bool (*fallback_is_edit_local)(void *);
    // Resolve an absolute target in its paragraph. Returned ranges are target-relative. Hosts
    // that depend on paragraph offsets or surrounding text implement this method. The default
    // is for fallback determined by the target slice alone.
    struct size_range_font_instance_pair_list (*fallback_window)(void *, struct slice, struct size_range, const struct style_font_style *, struct lang);
    struct segmentation_option (*word_boundaries)(void *, struct slice, struct lang);
    // The shaper's own number for a BCP 47 tag. A shaper that keeps none shapes as
    // unspecified.
    struct lang (*language)(void *, struct slice);
    struct shaper_capabilities (*capabilities)(void *);
};

struct deterministic_shaper {
    float em;
};

// Fast deterministic 64-bit mixer for interned layout values (zero crypto overhead).
struct fast_hasher {
    uint64_t value;
};

enum float_side : uint8_t {
    FLOAT_SIDE_NONE,
    FLOAT_SIDE_LEFT,
    FLOAT_SIDE_RIGHT,
    FLOAT_SIDE_INLINE_START,
    FLOAT_SIDE_INLINE_END,
};

struct exclusion_rect {
    struct layout_rect rect;
    enum float_side side;
};

struct exclusion_rect_list {
    struct exclusion_rect *at;
    uint32_t count, room;
};

struct exclusion_space {
    struct exclusion_rect_list rects;
    // Block offset in the shared formatting context from which lines and boxes reuse float
    // bands. `None` means no query has needed a band. `LayoutUnit::MIN` retains every float.
    // This offset is part of the intern key because identical rectangles can yield different
    // gaps.
    struct layout_unit_option bands_from;
};

struct sticky_context {
    struct writing writing;
    struct node_key_option scroller;
    struct layout_unit_x4 port;
    struct layout_unit_x4 limits;
    bool nested_sticky;
    struct slice_option excluded;
};

enum style_white_space : uint8_t {
    STYLE_WHITE_SPACE_NORMAL,
    STYLE_WHITE_SPACE_NOWRAP,
    STYLE_WHITE_SPACE_PRE,
    STYLE_WHITE_SPACE_PRE_WRAP,
    STYLE_WHITE_SPACE_PRE_LINE,
    STYLE_WHITE_SPACE_BREAK_SPACES,
};

enum line_break : uint8_t {
    LINE_BREAK_AUTO,
    LINE_BREAK_LOOSE,
    LINE_BREAK_NORMAL,
    LINE_BREAK_STRICT,
    LINE_BREAK_ANYWHERE,
};

enum word_break : uint8_t {
    WORD_BREAK_NORMAL,
    WORD_BREAK_BREAK_ALL,
    WORD_BREAK_KEEP_ALL,
    WORD_BREAK_BREAK_WORD,
};

enum style_overflow_wrap : uint8_t {
    STYLE_OVERFLOW_WRAP_NORMAL,
    STYLE_OVERFLOW_WRAP_BREAK_WORD,
    STYLE_OVERFLOW_WRAP_ANYWHERE,
};

enum text_wrap : uint8_t {
    TEXT_WRAP_WRAP,
    TEXT_WRAP_NOWRAP,
    TEXT_WRAP_BALANCE,
};

enum style_text_align : uint8_t {
    STYLE_TEXT_ALIGN_START,
    STYLE_TEXT_ALIGN_END,
    STYLE_TEXT_ALIGN_LEFT,
    STYLE_TEXT_ALIGN_RIGHT,
    STYLE_TEXT_ALIGN_CENTER,
    STYLE_TEXT_ALIGN_JUSTIFY,
};

enum unicode_bidi : uint8_t {
    UNICODE_BIDI_NORMAL,
    UNICODE_BIDI_EMBED,
    UNICODE_BIDI_ISOLATE,
    UNICODE_BIDI_BIDI_OVERRIDE,
    UNICODE_BIDI_ISOLATE_OVERRIDE,
    UNICODE_BIDI_PLAINTEXT,
};

enum style_display : uint8_t {
    STYLE_DISPLAY_INLINE,
    STYLE_DISPLAY_NONE,
    STYLE_DISPLAY_BLOCK,
    STYLE_DISPLAY_FLOW_ROOT,
    STYLE_DISPLAY_INLINE_BLOCK,
    STYLE_DISPLAY_FLEX,
    STYLE_DISPLAY_INLINE_FLEX,
    STYLE_DISPLAY_GRID,
    STYLE_DISPLAY_INLINE_GRID,
    STYLE_DISPLAY_GRID_LANES,
    STYLE_DISPLAY_INLINE_GRID_LANES,
    STYLE_DISPLAY_TABLE,
    STYLE_DISPLAY_TABLE_ROW,
    STYLE_DISPLAY_TABLE_CELL,
    STYLE_DISPLAY_CONTENTS,
};

enum text_orientation : uint8_t {
    TEXT_ORIENTATION_MIXED,
    TEXT_ORIENTATION_SIDEWAYS,
};

enum style_box_sizing : uint8_t {
    STYLE_BOX_SIZING_CONTENT_BOX,
    STYLE_BOX_SIZING_BORDER_BOX,
};

enum style_position : uint8_t {
    STYLE_POSITION_STATIC,
    STYLE_POSITION_RELATIVE,
    STYLE_POSITION_ABSOLUTE,
    STYLE_POSITION_FIXED,
    STYLE_POSITION_STICKY,
};

enum clear_side : uint8_t {
    CLEAR_SIDE_NONE,
    CLEAR_SIDE_LEFT,
    CLEAR_SIDE_RIGHT,
    CLEAR_SIDE_BOTH,
    CLEAR_SIDE_INLINE_START,
    CLEAR_SIDE_INLINE_END,
};

enum overflow : uint8_t {
    OVERFLOW_VISIBLE,
    OVERFLOW_HIDDEN,
    OVERFLOW_CLIP,
    OVERFLOW_SCROLL,
    OVERFLOW_AUTO,
};

enum style_flex_direction : uint8_t {
    STYLE_FLEX_DIRECTION_ROW,
    STYLE_FLEX_DIRECTION_ROW_REVERSE,
    STYLE_FLEX_DIRECTION_COLUMN,
    STYLE_FLEX_DIRECTION_COLUMN_REVERSE,
};

enum style_flex_wrap : uint8_t {
    STYLE_FLEX_WRAP_NOWRAP,
    STYLE_FLEX_WRAP_WRAP,
    STYLE_FLEX_WRAP_WRAP_REVERSE,
    STYLE_FLEX_WRAP_BALANCE,
    STYLE_FLEX_WRAP_BALANCE_REVERSE,
};

enum style_justify_content : uint8_t {
    STYLE_JUSTIFY_CONTENT_NORMAL,
    STYLE_JUSTIFY_CONTENT_FLEX_START,
    STYLE_JUSTIFY_CONTENT_FLEX_END,
    STYLE_JUSTIFY_CONTENT_START,
    STYLE_JUSTIFY_CONTENT_END,
    STYLE_JUSTIFY_CONTENT_CENTER,
    STYLE_JUSTIFY_CONTENT_SPACE_BETWEEN,
    STYLE_JUSTIFY_CONTENT_SPACE_AROUND,
    STYLE_JUSTIFY_CONTENT_SPACE_EVENLY,
    STYLE_JUSTIFY_CONTENT_STRETCH,
};

enum style_align_content : uint8_t {
    STYLE_ALIGN_CONTENT_NORMAL,
    STYLE_ALIGN_CONTENT_STRETCH,
    STYLE_ALIGN_CONTENT_START,
    STYLE_ALIGN_CONTENT_END,
    STYLE_ALIGN_CONTENT_FLEX_START,
    STYLE_ALIGN_CONTENT_FLEX_END,
    STYLE_ALIGN_CONTENT_CENTER,
    STYLE_ALIGN_CONTENT_SPACE_BETWEEN,
    STYLE_ALIGN_CONTENT_SPACE_AROUND,
    STYLE_ALIGN_CONTENT_SPACE_EVENLY,
    STYLE_ALIGN_CONTENT_BASELINE,
    STYLE_ALIGN_CONTENT_LAST_BASELINE,
};

enum size_keyword : uint8_t {
    SIZE_KEYWORD_MIN_CONTENT,
    SIZE_KEYWORD_MAX_CONTENT,
    SIZE_KEYWORD_FIT_CONTENT,
    SIZE_KEYWORD_STRETCH,
    // Use the content contribution for the flex basis, independent of the main size.
    SIZE_KEYWORD_CONTENT,
};

enum length_value_kind : uint8_t {
    LENGTH_VALUE_AUTO,
    LENGTH_VALUE_PX,
    LENGTH_VALUE_PERCENT,
    LENGTH_VALUE_AUTHORED_PERCENT,
    LENGTH_VALUE_CALC,
    LENGTH_VALUE_KEYWORD,
};
struct length_value {
    enum length_value_kind kind;
    union {
        float px;
        float percent;
        struct authored_percentage authored_percent;
        struct calc_id calc;
        enum size_keyword keyword;
    };
};

enum style_vertical_align_kind : uint8_t {
    STYLE_VERTICAL_ALIGN_BASELINE,
    STYLE_VERTICAL_ALIGN_SUB,
    STYLE_VERTICAL_ALIGN_SUPER,
    STYLE_VERTICAL_ALIGN_TOP,
    STYLE_VERTICAL_ALIGN_TEXT_TOP,
    STYLE_VERTICAL_ALIGN_MIDDLE,
    STYLE_VERTICAL_ALIGN_BOTTOM,
    STYLE_VERTICAL_ALIGN_TEXT_BOTTOM,
    STYLE_VERTICAL_ALIGN_LENGTH,
};
struct style_vertical_align {
    enum style_vertical_align_kind kind;
    union {
        struct length_value length;
    };
};

struct length_value_x2 {
    struct length_value at[2];
};

enum grid_track_size_kind : uint8_t {
    GRID_TRACK_SIZE_AUTO,
    GRID_TRACK_SIZE_MIN_CONTENT,
    GRID_TRACK_SIZE_MAX_CONTENT,
    GRID_TRACK_SIZE_LENGTH,
    GRID_TRACK_SIZE_FR,
    GRID_TRACK_SIZE_MIN_MAX,
    GRID_TRACK_SIZE_FIT_CONTENT,
    GRID_TRACK_SIZE_MIN_LENGTH,
};
struct grid_track_size {
    enum grid_track_size_kind kind;
    union {
        struct length_value length;
        float fr;
        struct grid_track_size_grid_track_size_pair *min_max;
        struct length_value fit_content;
        struct length_value_x2 min_length;
    };
};

struct grid_track_size_list {
    struct grid_track_size *at;
    uint32_t count, room;
};

struct grid_style {
    struct grid_track_size_list columns;
    struct grid_track_size_list rows;
};

enum grid_flow_axis : uint8_t {
    GRID_FLOW_AXIS_ROW,
    GRID_FLOW_AXIS_COLUMN,
};

enum grid_packing : uint8_t {
    GRID_PACKING_SPARSE,
    GRID_PACKING_DENSE,
};

struct style_grid_auto_flow {
    enum grid_flow_axis axis;
    enum grid_packing packing;
};

enum style_grid_line_kind : uint8_t {
    STYLE_GRID_LINE_AUTO,
    STYLE_GRID_LINE_LINE,
    STYLE_GRID_LINE_SPAN,
};
struct style_grid_line {
    enum style_grid_line_kind kind;
    union {
        // CSS grid lines are one-based. Negative lines count from the explicit end.
        int32_t line;
        uint32_t span;
    };
};

enum grid_flow_tolerance_kind : uint8_t {
    GRID_FLOW_TOLERANCE_NORMAL,
    GRID_FLOW_TOLERANCE_LENGTH,
    GRID_FLOW_TOLERANCE_INFINITE,
};
// CSS Grid Level 3 `flow-tolerance` / `item-tolerance` tie threshold for Grid Lanes.
struct grid_flow_tolerance {
    enum grid_flow_tolerance_kind kind;
    union {
        // Explicit `<length-percentage>` tie threshold (`Px(0.)` = strict shortest lane).
        struct length_value length;
    };
};

struct grid_track_size_list_x2 {
    struct grid_track_size_list at[2];
};

struct grid_auto_repeat {
    // Index in the fixed template where the repeat is inserted.
    size_t at;
    struct grid_track_size_list tracks;
    bool fit;
};

struct grid_auto_repeat_option {
    bool some;
    struct grid_auto_repeat value;
};

struct grid_auto_repeat_option_x2 {
    struct grid_auto_repeat_option at[2];
};

struct grid_container_style {
    struct style_grid_auto_flow auto_flow;
    // Implicit track patterns for the inline and block axes.
    struct grid_track_size_list_x2 auto_tracks;
    struct grid_auto_repeat_option_x2 auto_repeat;
    struct grid_alignment justify_items;
    // A `-webkit-` text alignment also places normally aligned blocks. Store its `Left`,
    // `Center` or `Right` edge in `TextStyle::text_align`. Other values place blocks at
    // inline-start.
    bool legacy_text_align;
    struct grid_alignment align_items;
    struct grid_flow_tolerance flow_tolerance;
    // Both axes share parent tracks. The parent places the projected children directly and
    // takes its baselines from them.
    bool projected_subgrid;
    // Optional per-container track limit override (e.g. HTML tables laid out as grids, which
    // allow up to `i16::MAX` rows). `None` uses `MAX_GRID_TRACKS`.
    struct u32_option track_limit;
};

struct style_grid_line_x2 {
    struct style_grid_line at[2];
};

struct style_grid_line_x2_x2 {
    struct style_grid_line_x2 at[2];
};

struct grid_item_style {
    // Start and end lines for the inline and block axes.
    struct style_grid_line_x2_x2 placement;
    struct grid_alignment justify_self;
    struct grid_alignment align_self;
};

enum intrinsic_size_keyword : uint8_t {
    INTRINSIC_SIZE_KEYWORD_MIN_CONTENT = 1,
    INTRINSIC_SIZE_KEYWORD_MAX_CONTENT,
    INTRINSIC_SIZE_KEYWORD_FIT_CONTENT,
};

struct flex_item_keywords {
    uint8_t value;
};

// Clearance outside an item's place in the flex line (LLP 1263.001 D2).
struct flex_outset {
    // Physical edges by which the border box reaches beyond that place.
    struct layout_unit_x4 by;
    // Added main-axis length outside the original flexible content.
    struct layout_unit fixed;
};

// Intrinsic inner sizes of a size-contained box in logical axes. An absent override sizes the
// axis as if empty, which can still leave room for the block's own columns (CSS Sizing 4 §5.2).
struct size_containment {
    struct layout_unit_option inline_;
    struct layout_unit_option block;
};

enum style_column_fill : uint8_t {
    STYLE_COLUMN_FILL_AUTO,
    STYLE_COLUMN_FILL_BALANCE,
};

// The column behavior of a break before or after an in-flow box.
enum column_break : uint8_t {
    COLUMN_BREAK_AUTO,
    COLUMN_BREAK_AVOID,
    COLUMN_BREAK_FORCE,
};

struct column_break_x2 {
    enum column_break at[2];
};

struct column_style {
    struct u16_option count;
    struct layout_unit_option width;
    struct length_value gap;
    enum style_column_fill fill;
    bool spans_all;
    bool avoid_inside;
    // In-flow column boundaries in block-start, block-end order.
    struct column_break_x2 breaks;
    // `box-decoration-break: clone`: each piece of the box draws its own decorations. The
    // cutter implements `slice` only and refuses a cloned box it cuts.
    bool clone_decorations;
};

struct size_containment_option {
    bool some;
    struct size_containment value;
};

// Columns, breaks and size containment share one optional allocation. Any of them disqualifies a
// box from the simple layout paths.
struct block_style {
    struct column_style columns;
    struct size_containment_option size_containment;
};

// What a box is to the parent that lays it out by rules of its own.
enum box_part : uint8_t {
    // The first in-flow block of a fieldset, placed over its block-start border. The caller
    // supplies a blockified legend with zero block margins.
    BOX_PART_RENDERED_LEGEND,
    BOX_PART_TABLE_CAPTION,
    BOX_PART_TABLE_ROW,
    BOX_PART_TABLE_HEAD,
    BOX_PART_TABLE_BODY,
    BOX_PART_TABLE_FOOT,
    // A cell of a table. It fills its slot, and its inline sizes count only towards the
    // widths of the columns (CSS Tables 3 §3.8).
    BOX_PART_TABLE_CELL,
    // A table in a flex container, a grid or a cell. Its content sizes leave out the
    // percentages of its columns.
    BOX_PART_NESTED_TABLE,
};

struct box_part_option {
    bool some;
    enum box_part value;
};

struct length_value_x4 {
    struct length_value at[4];
};

struct overflow_x2 {
    enum overflow at[2];
};

struct ratio_aspect_ratio_option {
    bool some;
    struct ratio_aspect_ratio value;
};

struct style_box_style {
    enum style_display display;
    struct writing writing;
    enum text_orientation text_orientation;
    enum style_box_sizing box_sizing;
    struct leaf_sizing leaf_sizing;
    enum style_position position;
    // Transforms, filters and presented surfaces contain even fixed descendants.
    bool contains_fixed;
    // An absolutely positioned box whose display before blockification (CSS Display 3 §2.7)
    // was inline-level: its hypothetical static box is inline content, placed in a line (CSS
    // 2.2 §10.3.7). False for every other box.
    bool hypothetical_inline;
    struct box_part_option part;
    struct length_value_x2 size;
    struct length_value_x2 min_size;
    struct length_value_x2 max_size;
    struct length_value_x4 margin;
    // Physical sides trimmed by a block container (CSS Box 4 §3.3.1). The computed margins
    // remain available for CSSOM.
    struct bool_x4 trimmed_margins;
    struct length_value_x4 padding;
    struct layout_sides border;
    struct length_value_x4 inset;
    enum float_side float_;
    enum clear_side clear;
    struct overflow_x2 overflow;
    // Physical gutter thickness posted by the host. Overlay bars reserve zero.
    struct layout_sides scrollbar_gutter;
    enum style_flex_direction flex_direction;
    enum style_flex_wrap flex_wrap;
    float flex_grow;
    float flex_shrink;
    struct length_value flex_basis;
    struct flex_outset *flex_outset;
    struct flex_item_keywords flex_item_keywords;
    enum style_justify_content justify_content;
    enum style_align_items align_items;
    enum style_align_self align_self;
    enum style_align_content align_content;
    struct length_value_x2 gap;
    struct block_style *block;
    int32_t order;
    struct ratio_aspect_ratio_option aspect_ratio;
    struct grid_style grid;
    struct grid_container_style grid_container;
    struct grid_item_style grid_item;
    // Physical native-chrome clearance inside the padding box for out-of-flow positioned
    // children (LLP 1123 D3). Zero unless set by a host cover.
    struct layout_sides absolute_clearance;
    // Bitmask (top=1, right=2, bottom=4, left=8) of positioned insets that already reference
    // the cleared safe area and should credit clearance once.
    uint8_t inset_credit;
    // Reads discovered when resolving keywords, transferred sizes and viewport units.
    struct subtree_deps resolved_deps;
};

struct style_font_style {
    struct font_instance font;
    float size;
    uint16_t weight;
    struct feature_set_id features;
};

// Shared computed inputs. Only installing these inputs selects their validator.
struct shared_text_properties {
    struct stored_text_properties *value;
};

struct shared_text_properties_option {
    bool some;
    struct shared_text_properties value;
};

// A count of line boxes, at least one; the initial value is two.
struct line_count {
    uint8_t value;
};

struct style_text_style {
    struct style_font_style font;
    struct lang lang;
    enum style_white_space white_space;
    enum line_break line_break;
    enum word_break word_break;
    enum style_overflow_wrap overflow_wrap;
    enum text_wrap text_wrap;
    enum style_text_align text_align;
    struct style_vertical_align vertical_align;
    enum unicode_bidi unicode_bidi;
    struct layout_unit letter_spacing;
    struct layout_unit word_spacing;
    struct layout_unit_option line_height;
    struct shared_text_properties_option properties;
    // The fewest lines a paragraph's fragment keeps before and after a break (CSS
    // Fragmentation 3 §3.3); inherited, initially two.
    struct line_count orphans;
    struct line_count widows;
};

// Subtree-wide optimization invariants and node-local firewall flags. Default-deny (`UNPROVEN`)
// when a tree does not track them.
struct subtree_hints {
    // Default-deny count of nodes in this subtree not positively proven natural-height
    // invariant.
    uint32_t unproven_natural_height;
    // Count of nodes in this subtree whose inline intrinsic size can depend on block
    // constraints.
    uint32_t intrinsic_depends_on_block;
    // Purely node-local firewall flags (never summed across children in `replace`).
    uint8_t node_flags;
};

// Per-node metadata fetched in a single tree lookup on hot layout paths.
struct node_info {
    const struct style_box_style *style;
    struct node_key_list children;
    struct subtree_deps deps;
    struct subtree_hints hints;
    struct epoch epoch;
    struct epoch style_epoch;
    bool has_text;
    bool has_leaf;
};

struct slice_text_version_option_text_source_id_ref_triple;
struct layout_tree {
    void *self;
    // Release one owned tree slot after the last question. Borrowed stores have none.
    bool (*retire_slot)(void *);
    bool (*has_unread_keywords)(void *, struct node_key);
    bool (*contains)(void *, struct node_key);
    // The scheduler checks this before answering a question, including a cache hit. A store
    // with a maintained subtree summary can answer in constant time.
    bool (*check_subtree)(void *, struct node_key, struct layout_refusal *error);
    bool (*has_leaf_storage)(void *);
    // Missing, awaiting a host post, or ready with a measurement.
    struct measure_leaf_mut_option (*leaf_source)(void *, struct node_key);
    struct tree_mutations *(*mutations)(void *);
    struct node_key_list (*children)(void *, struct node_key);
    struct node_key_option (*parent)(void *, struct node_key);
    const struct style_box_style *(*style)(void *, struct node_key);
    bool (*has_measured_leaf)(void *, struct node_key);
    const struct style_text_style *(*text_style)(void *, struct node_key);
    struct slice (*text)(void *, struct node_key);
    // The same slice as `text`, with its source identity and revision. A store supplies a
    // distinct identity and returns no revision only for immutable text.
    struct slice_text_version_option_text_source_id_ref_triple (*text_source)(void *, struct node_key);
    struct u32_option (*paragraph_limit)(void *, struct node_key);
    struct epoch (*epoch)(void *, struct node_key);
    // Epoch of `node`'s own style (advances only when `node`'s own `BoxStyle` changes, not
    // when a child triggers a parent layout re-run).
    struct epoch (*style_epoch)(void *, struct node_key);
    // Generation bumped on any style, structure, text, or leaf-contract change, but for one
    // of a size from some pixels to others: an answer cached for it must not read how many.
    // Returns `None` when the tree does not track a subtree-validity generation.
    struct u64_option (*natural_gen)(void *);
    struct subtree_deps (*deps)(void *, struct node_key);
    struct subtree_hints (*hints)(void *, struct node_key);
    const struct calc_table *(*calc_table)(void *);
    // Combined hot-path node lookup; defaults to individual trait methods.
    struct node_info (*node_info)(void *, struct node_key);
};

struct text_version {
    uint64_t value;
};

struct text_version_option {
    bool some;
    struct text_version value;
};

struct node_key_size_size_text_version_option_style_white_space_tuple {
    struct node_key first;
    size_t second;
    size_t third;
    struct text_version_option fourth;
    enum style_white_space fifth;
};

struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair {
    struct text_source_id first;
    struct node_key_size_size_text_version_option_style_white_space_tuple second;
};

struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option {
    bool some;
    struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair value;
};

// One charged part of deciding whether an anonymous text box participates. The caller keeps this
// cursor with the frame and leaves the child in place until it answers. A completed scan resets
// the cursor for the next child.
struct text_scan {
    size_t offset;
    struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option checkpoint;
};

struct ordinal {
    // The absolute position for an anchor, or its tree slot for a follower.
    uint32_t at;
    uint8_t length;
    uint8_t offset;
};

// The direct children whose visible subtrees refuse, in source order. A child edit shifts words
// of 64 flags instead of inspecting the siblings.
struct refusing_children {
    struct refusal_bits *bits;
};

// Uses exported through display:contents, and uses already inside a box that cannot consume them.
// A flex formatting context consumes its in-flow items.
struct keyword_uses {
    uint32_t items;
    uint32_t unread;
};

struct style_box_style_box_option {
    bool some;
    struct style_box_style *value;
};

struct tree_node {
    struct node_key_option parent;
    struct node_key_list children;
    struct ordinal ordinal;
    // Shared by every node handed the same style: the rows of a list hold one.
    struct style_box_style *style;
    // Shared with every node that never set one: the tree's default.
    struct style_text_style *text_style;
    struct stored_text *text;
    struct u32_option paragraph_limit;
    struct epoch epoch;
    struct epoch style_epoch;
    struct subtree_deps deps;
    struct subtree_hints hints;
    bool has_leaf;
    uint32_t unsupported_boxes;
    struct layout_refusal *refusal;
    struct refusing_children refusing_children;
    struct keyword_uses keyword_children;
    // The style of the node's anonymous text box, made when first read: a tree whose texts
    // are all measured leaves never reads one.
    struct style_box_style_box_option anonymous;
};

enum text_class : uint8_t {
    TEXT_CLASS_SPACE,
    TEXT_CLASS_NEWLINE,
    TEXT_CLASS_VISIBLE,
};

struct stored_text {
    struct slice bytes;
    struct text_version version;
    enum text_class class;
};

struct refusal_walk {
    struct node_key_option next;
    struct node_key_bool_pair_option flag;
    uint32_t old;
    uint32_t new;
};

struct refusal_bits {
    struct u64_list words;
    size_t count;
};

enum flag_edit_kind : uint8_t {
    FLAG_EDIT_KEEP,
    FLAG_EDIT_SET,
    FLAG_EDIT_REMOVE,
    FLAG_EDIT_TRUNCATE,
};
struct flag_edit {
    enum flag_edit_kind kind;
    union {
        size_t set;
        struct {
            size_t first;
            size_t second;
        } remove;
        size_t truncate;
    };
};

struct word_shift {
    size_t start;
    size_t end;
    bool up;
    uint64_t carry;
    size_t written;
};

struct word_shift_option {
    bool some;
    struct word_shift value;
};

struct bitmap_edit {
    struct flag_edit flag;
    size_t extend_to;
    struct word_shift_option shift;
};

struct box_children;
struct raw_ops {
    struct bool_option (*scan)(struct text_scan *, struct layout_tree *, struct node_key);
    struct box_children (*restart)(struct node_key);
};

struct node_key_size_pair_list {
    struct node_key_size_pair *at;
    uint32_t count, room;
};

struct raw_cursor {
    struct node_key_size_pair_list walk;
    const struct raw_ops *ops;
    struct text_scan text;
};

enum children_cursor_kind : uint8_t {
    CHILDREN_CURSOR_MEASURED,
    CHILDREN_CURSOR_MEASURED_NESTED,
    CHILDREN_CURSOR_RAW_INLINE,
    CHILDREN_CURSOR_RAW,
};
struct children_cursor {
    enum children_cursor_kind kind;
    union {
        struct {
            struct node_key parent;
            uint32_t index;
        } measured;
        struct node_key_size_pair_list *measured_nested;
        struct {
            struct node_key parent;
            uint32_t index;
        } raw_inline;
        struct raw_cursor *raw;
    };
};

// Source-order principal box children for flex and grid item discovery. A node's own text comes
// before its children: the container's own text and a `display: contents` wrapper's text each
// yield the owner's anonymous text key (`NodeKey::anonymous_text`), unless the text is
// collapsible white space only.
struct box_children {
    struct children_cursor value;
};

enum bitmap_operation_kind : uint8_t {
    BITMAP_OPERATION_INSERT,
    BITMAP_OPERATION_REMOVE,
    BITMAP_OPERATION_MOVE,
};
struct bitmap_operation {
    enum bitmap_operation_kind kind;
    union {
        struct {
            size_t first;
            bool second;
        } insert;
        struct {
            size_t first;
            size_t second;
        } remove;
        struct {
            size_t x;
            size_t y;
        } move;
    };
};

// A definite block size supplies both intrinsic inline sizes. Otherwise the transferred block
// limits constrain each content contribution.
struct inline_transfer {
    struct layout_unit_option size;
    struct layout_unit_x2 limits;
    bool content_minimum;
};

// Clamp the assigned block size after laying out the contents. The original offer remains the
// percentage basis for the children.
struct content_block_limits {
    bool minimum;
    bool maximum;
};

struct dependency_walk {
    struct node_key_option next;
    struct subtree_deps old;
    struct subtree_deps new;
    struct subtree_hints old_h;
    struct subtree_hints new_h;
};

struct keyword_walk {
    struct node_key_option next;
    struct keyword_uses old;
    struct keyword_uses new;
};

// Why a column as tall as its content was laid out without an item's reading of its height.
enum excuse : uint8_t {
    EXCUSE_NONE,
    // The item takes the space its siblings leave (`fills_column`).
    EXCUSE_FILLS,
    // The only item, it is as tall as the column (`is_full_height`). A sibling that joins it
    // and has a height gives the column another, so that the boxes above are asked again.
    EXCUSE_FULL,
};

// What the boxes above a box know of the lengths in its flow that read a height.
struct height_readers {
    // A length of the box reads the height of the box around it.
    bool own;
    // Why that does not count, where it has no other such length.
    enum excuse excuse;
    // The box, or one inside it, may read the height of a box above it. Hidden and absolute
    // boxes inside it count too.
    bool inside;
    // The same, but not where the box has a height in pixels that its flex basis replaces:
    // that box may have been taken for one that ends the reading.
    bool counted;
    // It is a growing item of a column: beside it, no other is excused.
    bool grows;
    // A relative box whose offset is a percentage of that height. Another box's insets are
    // among its lengths too, though nothing is moved by them.
    bool offset;
};

enum style_change_kind : uint8_t {
    STYLE_CHANGE_KIND_PLACEMENT_ONLY,
    STYLE_CHANGE_KIND_SELF_ONLY,
    STYLE_CHANGE_KIND_AFFECTS_PARENT,
};

struct layout_refusal_option {
    bool some;
    struct layout_refusal value;
};

struct shared_style_meta {
    struct style_box_style *style;
    struct subtree_deps deps;
    struct subtree_hints hints;
    struct layout_refusal_option refusal;
};

struct node_key_bitmap_edit_pair {
    struct node_key first;
    struct bitmap_edit second;
};

struct node_key_bitmap_edit_pair_option {
    bool some;
    struct node_key_bitmap_edit_pair value;
};

struct ancestor_undo {
    struct node_key_bitmap_edit_pair_option bitmap;
    struct refusal_walk refusal;
    struct dependency_walk deps;
    struct keyword_walk keywords;
};

struct node_key_epoch_pair {
    struct node_key first;
    struct epoch second;
};

struct node_key_epoch_pair_option {
    bool some;
    struct node_key_epoch_pair value;
};

struct node_fields_snapshot {
    struct style_box_style *style;
    struct style_text_style *text_style;
    struct stored_text *text;
    struct layout_refusal_option refusal;
    struct u32_option paragraph_limit;
    struct epoch epoch;
    struct epoch style_epoch;
    bool has_leaf;
    struct node_key_epoch_pair_option parent_epoch;
};

struct text_indent {
    struct length_value amount;
    bool hanging;
    bool each_line;
};

enum tab_size_kind : uint8_t {
    TAB_SIZE_SPACES,
    TAB_SIZE_LENGTH,
};
struct tab_size {
    enum tab_size_kind kind;
    union {
        float spaces;
        struct layout_unit length;
    };
};

enum text_case : uint8_t {
    TEXT_CASE_NONE,
    TEXT_CASE_UPPERCASE,
    TEXT_CASE_LOWERCASE,
    TEXT_CASE_CAPITALIZE,
    TEXT_CASE_MATH_AUTO,
};

struct style_forms_text_transform {
    enum text_case case_;
    bool full_width;
    bool full_size_kana;
};

struct tab_size_option {
    bool some;
    struct tab_size value;
};

struct text_properties {
    struct text_indent indent;
    // An explicit interval overrides the paragraph input's tab stops.
    struct tab_size_option tab_size;
    struct style_forms_text_transform transform;
    // A computed unitless line height remains a number on inheritance.
    struct f32_option line_height_number;
};

struct writing_option;
struct stored_text_properties {
    struct text_properties values;
    struct slice_option (*check)(const struct text_properties *, const struct style_text_style *, struct writing_option, bool);
};

struct node_key_size_pair {
    struct node_key first;
    size_t second;
};

struct node_key_u32_pair_size_map {
    struct node_key_u32_pair_size_map_entry *at;
    uint32_t count, room;
};

struct style_text_style_list {
    struct style_text_style *at;
    uint32_t count, room;
};

struct writing_option {
    bool some;
    struct writing value;
};

struct dir_node_list {
    struct dir_node *at;
    uint32_t count, room;
};

struct fragment_u32_pair {
    struct fragment first;
    uint32_t second;
};

struct fragment_u32_pair_option {
    bool some;
    struct fragment_u32_pair value;
};

struct out_of_flow_list {
    struct out_of_flow *at;
    uint32_t count, room;
};

struct u64_constraint_space_size_triple {
    uint64_t first;
    struct constraint_space second;
    size_t third;
};

struct u64_constraint_space_size_triple_option {
    bool some;
    struct u64_constraint_space_size_triple value;
};

struct u64_exclusion_space_size_triple {
    uint64_t first;
    struct exclusion_space second;
    size_t third;
};

struct u64_exclusion_space_size_triple_option {
    bool some;
    struct u64_exclusion_space_size_triple value;
};

struct column_record_option {
    bool some;
    struct column_record value;
};

struct lane_item_record_list {
    struct lane_item_record *at;
    uint32_t count, room;
};

struct shape_failure_option {
    bool some;
    enum shape_failure value;
};

struct font_metrics_list {
    struct font_metrics *at;
    uint32_t count, room;
};

struct segmentation_list {
    struct segmentation *at;
    uint32_t count, room;
};

struct node_key_u32_pair_set {
    struct node_key_u32_pair *at;
    uint32_t count, room;
};

struct live_job_simple_tree_layout_releases_option {
    bool some;
    struct live_job_simple_tree_layout_releases value;
};

struct measure_leaf_mut_option {
    bool some;
    struct measure_leaf *value;
};

struct u32_tree_node_box_pair {
    uint32_t first;
    struct tree_node *second;
};

struct grid_track_size_grid_track_size_pair {
    struct grid_track_size first;
    struct grid_track_size second;
};

struct pages_mark_list {
    struct pages_mark *at;
    uint32_t count, room;
};

struct node_cache_option {
    bool some;
    struct node_cache value;
};

struct leaf_memo_option {
    bool some;
    struct leaf_memo value;
};

struct node_key_node_cache_option_leaf_memo_option_triple {
    struct node_key first;
    struct node_cache_option second;
    struct leaf_memo_option third;
};

struct node_key_epoch_ordinal_triple {
    struct node_key first;
    struct epoch second;
    struct ordinal third;
};

struct fragment_id_node_key_list_pair {
    struct fragment_id first;
    struct node_key_list second;
};

struct node_key_node_key_list_pair {
    struct node_key first;
    struct node_key_list second;
};

struct size_node_key_pair {
    size_t first;
    struct node_key second;
};

struct epoch_u64_u8_triple {
    struct epoch first;
    uint64_t second;
    uint8_t third;
};

struct epoch_u64_u8_triple_option {
    bool some;
    struct epoch_u64_u8_triple value;
};

struct bookmark_option {
    bool some;
    struct bookmark value;
};

struct slice_text_version_option_text_source_id_ref_triple {
    struct slice first;
    struct text_version_option second;
    const struct text_source_id *third;
};

struct fragment_id_node_key_list_pair_option {
    bool some;
    struct fragment_id_node_key_list_pair value;
};

struct declined_option {
    bool some;
    struct declined value;
};

struct job_work_box_list {
    struct job_work **at;
    uint32_t count, room;
};

struct shaped_run_shared_shape_failure_result {
    bool ok;
    union {
        struct shaped_run *value;
        enum shape_failure error;
    };
};

struct node_key_u32_pair_receipt_edge_pair {
    struct node_key_u32_pair first;
    struct receipt_edge second;
};

struct receipt_edge_option {
    bool some;
    struct receipt_edge value;
};

struct fragment_id_node_key_u32_pair_pair {
    struct fragment_id first;
    struct node_key_u32_pair second;
};

struct bool_min_max_sizes_pair {
    bool first;
    struct min_max_sizes second;
};

struct bool_min_max_sizes_pair_option {
    bool some;
    struct bool_min_max_sizes_pair value;
};

struct u32_bool_min_max_sizes_pair_option_pair {
    uint32_t first;
    struct bool_min_max_sizes_pair_option second;
};

struct u32_bool_min_max_sizes_pair_option_pair_option {
    bool some;
    struct u32_bool_min_max_sizes_pair_option_pair value;
};

struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple {
    struct node_key first;
    struct fragment_id second;
    uint64_t third;
    struct scroll_content_baselines_pair *fourth;
};

struct scroll_content_baselines_pair {
    struct scroll_content first;
    struct baselines second;
};

struct node_key_fragment_id_pair {
    struct node_key first;
    struct fragment_id second;
};

struct fragment_id_u64_pair {
    struct fragment_id first;
    uint64_t second;
};

struct node_key_shape_input_pair {
    struct node_key first;
    struct shape_input second;
};

struct shape_ticket_shape_input_pair {
    struct shape_ticket first;
    struct shape_input second;
};

struct size_shape_input_pair {
    size_t first;
    struct shape_input second;
};

struct shape_paragraph_u32_pair {
    struct shape_paragraph first;
    uint32_t second;
};

struct shaped_run_option {
    bool some;
    struct shaped_run value;
};

struct shape_paragraph_option_option {
    bool some;
    struct shape_paragraph_option value;
};

struct size_range_font_instance_pair_list {
    struct size_range_font_instance_pair *at;
    uint32_t count, room;
};

struct size_range_font_instance_pair {
    struct size_range first;
    struct font_instance second;
};

struct segmentation_option {
    bool some;
    struct segmentation value;
};

struct frame_answer_option {
    bool some;
    struct frame_answer value;
};

struct solver_frame_mut_layout_refusal_result {
    bool ok;
    union {
        struct solver_frame *value;
        struct layout_refusal error;
    };
};

struct solver_frame_mut_layout_refusal_result_option {
    bool some;
    struct solver_frame_mut_layout_refusal_result value;
};

struct simple_tree_write {
    void (*call)(void *context, struct simple_tree *);
    void *context;
};

struct node_key_bool_solver_pair_map {
    struct node_key_bool_solver_pair_map_entry *at;
    uint32_t count, room;
};

struct bool_solver_pair {
    bool first;
    enum solver second;
};

struct node_key_constraint_space_solver_triple_list {
    struct node_key_constraint_space_solver_triple *at;
    uint32_t count, room;
};

struct node_key_constraint_space_solver_triple {
    struct node_key first;
    struct constraint_space second;
    enum solver third;
};

struct bool_solver_pair_option {
    bool some;
    struct bool_solver_pair value;
};

struct length_value_option {
    bool some;
    struct length_value value;
};

struct node_key_layout_point_map {
    struct node_key_layout_point_map_entry *at;
    uint32_t count, room;
};

struct grid_track_size_list_grid_auto_repeat_option_pair {
    struct grid_track_size_list first;
    struct grid_auto_repeat_option second;
};

struct grid_track_size_list_grid_auto_repeat_option_pair_option {
    bool some;
    struct grid_track_size_list_grid_auto_repeat_option_pair value;
};

struct shaper_mut_option {
    bool some;
    struct shaper *value;
};

struct cache_entry_option_list {
    struct cache_entry_option *at;
    uint32_t count, room;
};

struct compact_intrinsic_entry_option_list {
    struct compact_intrinsic_entry_option *at;
    uint32_t count, room;
};

struct shape_input_list {
    struct shape_input *at;
    uint32_t count, room;
};

struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list {
    struct shape_input_shaped_run_shared_shape_failure_result_option_pair *at;
    uint32_t count, room;
};

struct shaped_run_shared_shape_failure_result_option {
    bool some;
    struct shaped_run_shared_shape_failure_result value;
};

struct shape_input_shaped_run_shared_shape_failure_result_option_pair {
    struct shape_input first;
    struct shaped_run_shared_shape_failure_result_option second;
};

struct node_key_u32_pair_size_pair_list {
    struct node_key_u32_pair_size_pair *at;
    uint32_t count, room;
};

struct node_key_u32_pair_size_pair {
    struct node_key_u32_pair first;
    size_t second;
};

struct u64_u64_authored_percentage_triple {
    uint64_t first;
    uint64_t second;
    struct authored_percentage third;
};

struct leaf_metrics_option {
    bool some;
    struct leaf_metrics value;
};

struct layout_unit_x2_layout_unit_option_height_proof_triple {
    struct layout_unit_x2 first;
    struct layout_unit_option second;
    enum height_proof third;
};

struct layout_unit_x2_layout_unit_option_height_proof_triple_option {
    bool some;
    struct layout_unit_x2_layout_unit_option_height_proof_triple value;
};

struct fragment_id_fragment_ref_pair {
    struct fragment_id first;
    const struct fragment *second;
};

struct diff_overrides_option {
    bool some;
    struct diff_overrides value;
};

struct layout_receipt_option {
    bool some;
    struct layout_receipt value;
};

struct node_key_u32_pair_receipt_visit_pair {
    struct node_key_u32_pair first;
    struct receipt_visit second;
};

struct fragment_arena_ref_placed_child_pair_list {
    struct fragment_arena_ref_placed_child_pair *at;
    uint32_t count, room;
};

struct fragment_arena_ref_placed_child_pair {
    const struct fragment_arena *first;
    struct placed_child second;
};

struct receipt_visit_option {
    bool some;
    struct receipt_visit value;
};

struct receipt_visit_option_x2 {
    struct receipt_visit_option at[2];
};

struct receipt_visit_option_x2_option {
    bool some;
    struct receipt_visit_option_x2 value;
};

struct calc_id_list {
    struct calc_id *at;
    uint32_t count, room;
};

struct use_option {
    bool some;
    struct use value;
};

struct calc_id_use_option_pair {
    struct calc_id first;
    struct use_option second;
};

struct layout_calculations_record_option {
    bool some;
    struct layout_calculations_record value;
};

struct lane_item_record_option {
    bool some;
    struct lane_item_record value;
};

struct positioned_axis_x2 {
    struct positioned_axis at[2];
};

struct block_fit_option {
    bool some;
    struct block_fit value;
};

struct fragment_id_cache_kind_pair {
    struct fragment_id first;
    enum cache_kind second;
};

struct fragment_id_fragment_id_pair {
    struct fragment_id first;
    struct fragment_id second;
};

struct node_key_bool_layout_receipt_triple {
    struct node_key first;
    bool second;
    struct layout_receipt third;
};

struct u64_lines_id_pair {
    uint64_t first;
    struct lines_id second;
};

struct lines_entry_option {
    bool some;
    struct lines_entry value;
};

struct space_name_option {
    bool some;
    struct space_name value;
};

struct space_id_option {
    bool some;
    struct space_id value;
};

struct txn_undo_option {
    bool some;
    struct txn_undo value;
};

struct node_key_u32_pair_receipt_visit_pair_option {
    bool some;
    struct node_key_u32_pair_receipt_visit_pair value;
};

struct node_key_u32_pair_receipt_visit_pair_option_x2 {
    struct node_key_u32_pair_receipt_visit_pair_option at[2];
};

struct placed_child_list_x2 {
    struct placed_child_list at[2];
};

struct node_key_u32_pair_bool_pair {
    struct node_key_u32_pair first;
    bool second;
};

struct node_key_solver_u64_triple {
    struct node_key first;
    enum solver second;
    uint64_t third;
};

struct receipt_op_list_option {
    bool some;
    struct receipt_op_list value;
};

struct node_key_option_x2 {
    struct node_key_option at[2];
};

struct text_class_option {
    bool some;
    enum text_class value;
};

struct fragment_id_u64_pair_option {
    bool some;
    struct fragment_id_u64_pair value;
};

struct node_key_node_info_ref_pair {
    struct node_key first;
    const struct node_info *second;
};

struct fragment_id_list {
    struct fragment_id *at;
    uint32_t count, room;
};

struct node_key_style_box_style_ref_pair {
    struct node_key first;
    const struct style_box_style *second;
};

struct solver_u64_bool_pair_pair {
    enum solver first;
    struct u64_bool_pair second;
};

struct absolute_box_option {
    bool some;
    struct absolute_box value;
};

struct constraint_space_option {
    bool some;
    struct constraint_space value;
};

struct fragment_id_epoch_pair {
    struct fragment_id first;
    struct epoch second;
};

struct fragment_id_epoch_pair_option {
    bool some;
    struct fragment_id_epoch_pair value;
};

struct glyph_list_list {
    struct glyph_list *at;
    uint32_t count, room;
};

struct height_proof_estimate_revision_option_pair {
    enum height_proof first;
    struct estimate_revision_option second;
};

struct fragment_id_height_proof_pair {
    struct fragment_id first;
    enum height_proof second;
};

struct fragment_id_height_proof_pair_option {
    bool some;
    struct fragment_id_height_proof_pair value;
};

struct min_max_sizes_bool_pair {
    struct min_max_sizes first;
    bool second;
};

struct min_max_sizes_bool_pair_option {
    bool some;
    struct min_max_sizes_bool_pair value;
};

struct fragment_id_size_pair {
    struct fragment_id first;
    size_t second;
};

struct fragment_id_size_pair_option {
    bool some;
    struct fragment_id_size_pair value;
};

struct fragment_id_bool_pair {
    struct fragment_id first;
    bool second;
};

struct fragment_id_u64_bool_triple {
    struct fragment_id first;
    uint64_t second;
    bool third;
};

struct fragment_id_u64_bool_triple_option {
    bool some;
    struct fragment_id_u64_bool_triple value;
};

struct scroll_geometry_shared_layout_rect_pair {
    struct scroll_geometry *first;
    struct layout_rect second;
};

struct calc_expression_option {
    bool some;
    struct calc_expression value;
};

struct size_keyword_option {
    bool some;
    enum size_keyword value;
};

struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple {
    struct exclusion_space_id_option first;
    struct break_token_id_option second;
    struct lines_id_option third;
};

struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option {
    bool some;
    struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple value;
};

struct released_size_result {
    bool ok;
    union {
        struct released value;
        size_t error;
    };
};

struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple {
    struct space_id first;
    struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option second;
    struct released_size_result third;
};

struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option {
    bool some;
    struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple value;
};

struct u128_node_cache_ref_pair_list {
    struct u128_node_cache_ref_pair *at;
    uint32_t count, room;
};

struct u128_node_cache_ref_pair {
    unsigned __int128 first;
    const struct node_cache *second;
};

struct node_key_node_cache_ref_pair_list {
    struct node_key_node_cache_ref_pair *at;
    uint32_t count, room;
};

struct node_key_node_cache_ref_pair {
    struct node_key first;
    const struct node_cache *second;
};

struct node_key_observed_node_ref_bool_triple {
    struct node_key first;
    const struct observed_node *second;
    bool third;
};

struct placed_child_list_option {
    bool some;
    struct placed_child_list value;
};

struct placed_child_option {
    bool some;
    struct placed_child value;
};

struct layout_receipt_receipt_diff_job_box_result {
    bool ok;
    union {
        struct layout_receipt value;
        struct receipt_diff_job *error;
    };
};

struct layout_receipt_receipt_diff_job_box_result_option {
    bool some;
    struct layout_receipt_receipt_diff_job_box_result value;
};

struct cold_obs_ref_list {
    const struct cold_obs **at;
    uint32_t count, room;
};

struct min_max_sizes_layout_unit_pair {
    struct min_max_sizes first;
    struct layout_unit second;
};

struct inline_transfer_option {
    bool some;
    struct inline_transfer value;
};

struct node_key_lanes_record_shared_map {
    struct node_key_lanes_record_shared_map_entry *at;
    uint32_t count, room;
};

struct style_align_items_bool_pair {
    enum style_align_items first;
    bool second;
};

struct child_summary_option {
    bool some;
    struct child_summary value;
};

struct subtree_deps_subtree_hints_layout_refusal_option_triple {
    struct subtree_deps first;
    struct subtree_hints second;
    struct layout_refusal_option third;
};

struct node_key_size_pair_option {
    bool some;
    struct node_key_size_pair value;
};

struct subtree_deps_option {
    bool some;
    struct subtree_deps value;
};

struct child_list_chunk_shared_list_option {
    bool some;
    struct child_list_chunk_shared_list value;
};

struct u64_list_fragment_id_fragment_id_pair_set_pair {
    struct u64_list first;
    struct fragment_id_fragment_id_pair_set second;
};

struct layout_receipt_node_key_list_pair {
    struct layout_receipt first;
    struct node_key_list second;
};

struct size_receipt_children_pair {
    size_t first;
    struct receipt_children second;
};

struct child_list_baselines_scroll_content_triple {
    struct child_list first;
    struct baselines second;
    struct scroll_content third;
};

struct child_list_baselines_scroll_content_triple_option {
    bool some;
    struct child_list_baselines_scroll_content_triple value;
};

struct child_resume_option {
    bool some;
    struct child_resume value;
};

struct height_proof_estimate_revision_option_frame_answer_triple {
    enum height_proof first;
    struct estimate_revision_option second;
    struct frame_answer third;
};

struct node_key_option_option {
    bool some;
    struct node_key_option value;
};

struct calc_id_f64_f64_triple {
    struct calc_id first;
    double second;
    double third;
};

struct intrinsic_size_keyword_option {
    bool some;
    enum intrinsic_size_keyword value;
};

struct fragment_release_option {
    bool some;
    struct fragment_release value;
};

struct fragment_id_u64_child_summary_triple {
    struct fragment_id first;
    uint64_t second;
    struct child_summary third;
};

struct fragment_id_u64_child_summary_triple_option {
    bool some;
    struct fragment_id_u64_child_summary_triple value;
};

struct node_key_solver_pair {
    struct node_key first;
    enum solver second;
};

struct line_selection_extension_layout_unit_pair {
    struct line_selection_extension first;
    struct layout_unit second;
};

struct line_selection_extension_layout_unit_pair_option {
    bool some;
    struct line_selection_extension_layout_unit_pair value;
};

struct font_instance_option {
    bool some;
    struct font_instance value;
};

struct font_instance_option_option {
    bool some;
    struct font_instance_option value;
};

struct node_key_bool_pair_list {
    struct node_key_bool_pair *at;
    uint32_t count, room;
};

struct shape_input_shaped_run_shared_shape_failure_result_option_map {
    struct shape_input_shaped_run_shared_shape_failure_result_option_map_entry *at;
    uint32_t count, room;
};

struct text_orientation_option {
    bool some;
    enum text_orientation value;
};

struct font_instance_f32_pair {
    struct font_instance first;
    float second;
};

struct font_instance_f32_pair_option {
    bool some;
    struct font_instance_f32_pair value;
};

struct font_instance_f32_map {
    struct font_instance_f32_map_entry *at;
    uint32_t count, room;
};

struct font_instance_font_metrics_pair {
    struct font_instance first;
    struct font_metrics second;
};

struct font_instance_font_metrics_pair_option {
    bool some;
    struct font_instance_font_metrics_pair value;
};

struct font_instance_font_metrics_map {
    struct font_instance_font_metrics_map_entry *at;
    uint32_t count, room;
};

struct font_instance_glyph_list_pair {
    struct font_instance first;
    struct glyph_list second;
};

struct shaped_run_shape_failure_result {
    bool ok;
    union {
        struct shaped_run value;
        enum shape_failure error;
    };
};

struct shaped_run_shape_failure_result_option {
    bool some;
    struct shaped_run_shape_failure_result value;
};

struct shaped_run_shape_failure_result_option_bool_pair {
    struct shaped_run_shape_failure_result_option first;
    bool second;
};

struct style_display_option {
    bool some;
    enum style_display value;
};

struct size_node_key_pair_option {
    bool some;
    struct size_node_key_pair value;
};

struct size_node_key_layout_unit_triple_list {
    struct size_node_key_layout_unit_triple *at;
    uint32_t count, room;
};

struct size_node_key_layout_unit_triple {
    size_t first;
    struct node_key second;
    struct layout_unit third;
};

struct node_key_size_size_triple {
    struct node_key first;
    size_t second;
    size_t third;
};

struct node_key_size_size_triple_option {
    bool some;
    struct node_key_size_size_triple value;
};

struct node_key_fragment_id_map {
    struct node_key_fragment_id_map_entry *at;
    uint32_t count, room;
};

struct node_key_u32_map {
    struct node_key_u32_map_entry *at;
    uint32_t count, room;
};

struct scroll_content_option {
    bool some;
    struct scroll_content value;
};

struct layout_rect_scroll_geometry_shared_pair {
    struct layout_rect first;
    struct scroll_geometry *second;
};

struct baselines_option {
    bool some;
    struct baselines value;
};

struct layout_sum_margin_strut_pair {
    struct layout_sum first;
    struct margin_strut second;
};

struct layout_sum_margin_strut_pair_option {
    bool some;
    struct layout_sum_margin_strut_pair value;
};

struct node_key_constraint_space_ref_style_box_style_ref_triple {
    struct node_key first;
    const struct constraint_space *second;
    const struct style_box_style *third;
};

struct node_key_node_info_ref_measure_leaf_mut_triple {
    struct node_key first;
    const struct node_info *second;
    struct measure_leaf *third;
};

struct positioning_container_layout_sides_pair {
    struct positioning_container first;
    struct layout_sides second;
};

struct layout_point_writing_pair {
    struct layout_point first;
    struct writing second;
};

struct line_record_list_list {
    struct line_record_list *at;
    uint32_t count, room;
};

struct line_intern_option {
    bool some;
    struct line_intern value;
};

struct frame_step_option {
    bool some;
    struct frame_step value;
};

struct margin_strut_option {
    bool some;
    struct margin_strut value;
};

struct env_revision_layout_unit_option_pair {
    struct env_revision first;
    struct layout_unit_option second;
};

struct fragment_id_option_x16 {
    struct fragment_id_option at[16];
};

struct fragment_id_option_x32 {
    struct fragment_id_option at[32];
};

struct fragment_id_option_x4 {
    struct fragment_id_option at[4];
};

struct fragment_id_option_x8 {
    struct fragment_id_option at[8];
};

struct fragment_id_option_list {
    struct fragment_id_option *at;
    uint32_t count, room;
};

struct definite_option {
    bool some;
    struct definite value;
};

struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple {
    struct layout_unit_x2 first;
    struct layout_rect second;
    struct baselines third;
    enum height_proof fourth;
    bool fifth;
};

struct node_key_option_size_size_bool_bool_bool_tuple {
    struct node_key_option first;
    size_t second;
    size_t third;
    bool fourth;
    bool fifth;
    bool sixth;
};

struct node_key_option_size_size_bool_bool_bool_tuple_option {
    bool some;
    struct node_key_option_size_size_bool_bool_bool_tuple value;
};

struct node_key_x4 {
    struct node_key at[4];
};

struct placed_child_option_list {
    struct placed_child_option *at;
    uint32_t count, room;
};

struct child_list_layout_unit_baselines_triple {
    struct child_list first;
    struct layout_unit second;
    struct baselines third;
};

struct child_list_layout_unit_baselines_triple_option {
    bool some;
    struct child_list_layout_unit_baselines_triple value;
};

struct i32_size_pair_node_key_map {
    struct i32_size_pair_node_key_map_entry *at;
    uint32_t count, room;
};

struct layout_unit_job_question_bool_triple {
    struct layout_unit first;
    struct job_question second;
    bool third;
};

struct layout_unit_job_question_bool_triple_option {
    bool some;
    struct layout_unit_job_question_bool_triple value;
};

struct length_value_x2_x2 {
    struct length_value_x2 at[2];
};

struct style_align_self_bool_pair {
    enum style_align_self first;
    bool second;
};

struct style_align_self_bool_pair_x2 {
    struct style_align_self_bool_pair at[2];
};

struct style_align_self_x2 {
    enum style_align_self at[2];
};

struct style_box_style_ref_bool_pair {
    const struct style_box_style *first;
    bool second;
};

struct out_of_flow_option {
    bool some;
    struct out_of_flow value;
};

struct types_writing_mode_option {
    bool some;
    enum types_writing_mode value;
};

struct node_key_layout_unit_map {
    struct node_key_layout_unit_map_entry *at;
    uint32_t count, room;
};

struct min_max_sizes_option_option {
    bool some;
    struct min_max_sizes_option value;
};

struct min_max_sizes_option_bool_pair {
    struct min_max_sizes_option first;
    bool second;
};

struct min_max_sizes_option_bool_pair_option {
    bool some;
    struct min_max_sizes_option_bool_pair value;
};

struct min_max_sizes_layout_unit_pair_option {
    bool some;
    struct min_max_sizes_layout_unit_pair value;
};

struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple {
    struct layout_unit first;
    struct layout_unit second;
    struct layout_sides third;
    struct layout_unit_option fourth;
    enum height_proof fifth;
};

struct child_summary_layout_sides_pair {
    struct child_summary first;
    struct layout_sides second;
};

struct fragment_id_u64_bool_child_summary_tuple {
    struct fragment_id first;
    uint64_t second;
    bool third;
    struct child_summary fourth;
};

struct layout_unit_definite_pair_option_option {
    bool some;
    struct layout_unit_definite_pair_option value;
};

struct layout_tree_mut_fragment_arena_ref_pair {
    struct layout_tree *first;
    const struct fragment_arena *second;
};

struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option {
    bool some;
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple value;
};

struct fragment_id_layout_unit_definite_pair_option_u64_triple {
    struct fragment_id first;
    struct layout_unit_definite_pair_option second;
    uint64_t third;
};

struct fragment_id_layout_unit_definite_pair_option_u64_triple_option {
    bool some;
    struct fragment_id_layout_unit_definite_pair_option_u64_triple value;
};

struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair {
    struct layout_unit first;
    struct fragment_id_layout_unit_definite_pair_option_u64_triple_option second;
};

struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option {
    bool some;
    struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair value;
};

struct bool_bool_pair_style_align_self_bool_pair_x2_pair {
    struct bool_bool_pair first;
    struct style_align_self_bool_pair_x2 second;
};

struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option {
    bool some;
    struct bool_bool_pair_style_align_self_bool_pair_x2_pair value;
};

struct size_grid_track_size_ref_pair {
    size_t first;
    const struct grid_track_size *second;
};

struct intrinsic_input_option {
    bool some;
    struct intrinsic_input value;
};

struct style_align_self_list {
    enum style_align_self *at;
    uint32_t count, room;
};

struct style_flex_wrap_list {
    enum style_flex_wrap *at;
    uint32_t count, room;
};

struct overflow_list {
    enum overflow *at;
    uint32_t count, room;
};

struct style_position_list {
    enum style_position *at;
    uint32_t count, room;
};

struct style_justify_content_style_align_content_pair_list {
    struct style_justify_content_style_align_content_pair *at;
    uint32_t count, room;
};

struct style_justify_content_style_align_content_pair {
    enum style_justify_content first;
    enum style_align_content second;
};

struct size_keyword_intrinsic_size_keyword_pair_list {
    struct size_keyword_intrinsic_size_keyword_pair *at;
    uint32_t count, room;
};

struct size_keyword_intrinsic_size_keyword_pair {
    enum size_keyword first;
    enum intrinsic_size_keyword second;
};

struct overflow_x5 {
    enum overflow at[5];
};

struct style_position_x5 {
    enum style_position at[5];
};

struct style_flex_wrap_x3 {
    enum style_flex_wrap at[3];
};

struct size_keyword_intrinsic_size_keyword_pair_x3 {
    struct size_keyword_intrinsic_size_keyword_pair at[3];
};

struct style_align_self_x9 {
    enum style_align_self at[9];
};

struct style_justify_content_style_align_content_pair_x10 {
    struct style_justify_content_style_align_content_pair at[10];
};

struct calc_value_option {
    bool some;
    struct calc_value value;
};

struct scroll_geometry_option {
    bool some;
    struct scroll_geometry value;
};

struct solver_factory {
    bool (*call)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error);
};

struct layout_releases_option {
    bool some;
    struct layout_releases value;
};

struct style_box_style_option {
    bool some;
    struct style_box_style value;
};

struct node_key_option_layout_point_pair {
    struct node_key_option first;
    struct layout_point second;
};

struct length_value_i32_option_pair {
    struct length_value first;
    struct i32_option second;
};

struct node_key_u32_pair_size_map_entry {
    struct node_key_u32_pair key;
    size_t value;
};

struct node_key_epoch_u64_u8_triple_map_entry {
    struct node_key key;
    struct epoch_u64_u8_triple value;
};

struct node_key_fragment_id_option_map_entry {
    struct node_key key;
    struct fragment_id_option value;
};

struct shape_ticket_size_shape_input_pair_map_entry {
    struct shape_ticket key;
    struct size_shape_input_pair value;
};

struct u64_shape_ticket_size_shape_input_pair_map_map_entry {
    uint64_t key;
    struct shape_ticket_size_shape_input_pair_map value;
};

struct shape_input_shared_shaped_run_shared_map_entry {
    struct shape_input *key;
    struct shaped_run *value;
};

struct u64_shape_paragraph_u32_pair_map_entry {
    uint64_t key;
    struct shape_paragraph_u32_pair value;
};

struct node_key_bool_solver_pair_map_entry {
    struct node_key key;
    struct bool_solver_pair value;
};

struct node_key_layout_point_map_entry {
    struct node_key key;
    struct layout_point value;
};

struct calc_id_layout_calculations_record_map_entry {
    struct calc_id key;
    struct layout_calculations_record value;
};

struct size_calc_id_list_map_entry {
    size_t key;
    struct calc_id_list value;
};

struct node_key_lanes_record_shared_map_entry {
    struct node_key key;
    struct lanes_record *value;
};

struct shape_input_shaped_run_shared_shape_failure_result_option_map_entry {
    struct shape_input key;
    struct shaped_run_shared_shape_failure_result_option value;
};

struct font_instance_f32_map_entry {
    struct font_instance key;
    float value;
};

struct font_instance_font_metrics_map_entry {
    struct font_instance key;
    struct font_metrics value;
};

struct node_key_fragment_id_map_entry {
    struct node_key key;
    struct fragment_id value;
};

struct node_key_u32_map_entry {
    struct node_key key;
    uint32_t value;
};

struct i32_size_pair_node_key_map_entry {
    struct i32_size_pair key;
    struct node_key value;
};

struct node_key_layout_unit_map_entry {
    struct node_key key;
    struct layout_unit value;
};

#include "support.h"

// ---- layout/api/src/calculation.rs -------------------------------------------------------------

struct calc_value calc_value_from_calc_expression(struct calc_expression expression);
bool calc_value_own_compare(enum calc_function function, struct calc_value_list arguments, struct calc_value *out, struct slice *error);
// Percentages are lengths in a length context. Products and quotients can cancel units before the
// result is installed as a length.
bool calc_value_binary(enum calc_operator op, struct calc_value left, struct calc_value right, struct calc_value *out, struct slice *error);
bool calc_value_operation(struct operation operation, int8_t length_power, struct calc_value_list arguments, struct calc_value *out, struct slice *error);
size_t calc_value_nodes(const struct calc_value *self);
bool calc_value_reads_basis(const struct calc_value *self);
bool calc_value_invalid(const struct calc_value *self);
// Append the tree in prefix order: a node is a header entry, its arguments follow it.
void calc_value_flatten(const struct calc_value *self, void (*push)(void *context, struct calc_expression), void *context);
// A comparison node's entry: its fraction is infinite, which no linear expression the table
// resolves has, and its pixels name the function and argument count (never zero, so the entry is
// not read as a percentage).
struct calc_expression calculation_header(struct operation operation, size_t arguments);
// Walk prefix entries once. Comparisons use the captured precision of their terms. Arithmetic
// outside a comparison keeps the authored fraction.
struct f64_size_pair calculation_walk(struct calc_expression_list entries, size_t at, bool comparison, double (*leaf)(void *context, struct calc_expression, bool), void *leaf_context, double (*apply)(void *context, uint8_t, double, double), void *apply_context);
double calculation_scalar(uint8_t tag, double a, double b);
struct f64_size_pair calculation_evaluate(struct calc_expression_list entries, size_t at, double (*linear)(void *context, struct calc_expression), void *context);
// Store a length expression. A comparison that reads no basis is folded to its pixels; an invalid
// one is stored as a not-a-number expression, refused as any is. Only this function selects the
// comparison evaluator.
struct calc_id calc_table_insert_value(struct calc_table *self, struct calc_value value);
// The first entry equal bit for bit to `added`, the calculation last stored, which is dropped if
// an earlier one is.
struct calc_id calc_table_find(struct calc_table *self, struct calc_id added);
struct calc_id calc_table_add_to_comparison(struct calc_table *self, struct calc_id id, struct layout_unit extra, struct layout_unit least);
// The comparison `id` adjusts, or itself, with the pixels added to it and its floor.
struct calc_id_f64_f64_triple calc_table_adjustment(const struct calc_table *self, struct calc_id id);
// The pixels of the comparison `id` against `basis`. The pinned browser evaluates each term of a
// comparison in single precision, as `pixels + percent / 100 * basis`, and compares those values.
double calc_table_at(const struct calc_table *self, struct calc_id id, struct layout_unit basis);
// ---- layout/api/src/child_list.rs --------------------------------------------------------------

enum : size_t { CHUNK_SIZE = 32 };
enum : size_t { INLINE_LIST_CAP = 4 };
extern const struct placed_child ZERO_PLACED;
struct child_list_chunk child_list_chunk_clone(struct child_list_chunk *self);
bool child_list_chunk_equal(struct child_list_chunk *self, struct child_list_chunk *other);
struct placed_child_list child_list_chunk_deref(struct child_list_chunk *self);
struct child_list_chunk child_list_chunk_new(struct placed_child_list values);
struct child_list_chunk child_list_chunk_with_capacity(size_t cap);
bool child_list_chunk_foreign(struct child_list_chunk *self, struct fragment_storage *arena);
bool child_list_chunk_retain(struct child_list_chunk *self, struct fragment_storage *arena);
bool child_list_chunk_release(struct child_list_chunk *self);
struct child_list child_list_default(void);
bool child_list_equal(const struct child_list *self, const struct child_list *other);
struct child_list child_list_clone(const struct child_list *self);
void child_list_drop(struct child_list *self);
struct child_list_chunk_shared_list child_list_chunks_chunk_slice_all(const struct child_list_chunks *self);
struct child_list_chunks child_list_chunks_inline_from(struct placed_child_list slice);
struct child_list_chunks child_list_chunks_one(struct child_list_chunk *chunk);
struct child_list_chunks child_list_chunks_many(size_t len, struct child_list_chunk_shared_list *chunks);
bool child_list_is_held(const struct child_list *self);
bool child_list_is_retained(const struct child_list *self);
// An empty list that sizes each new chunk for up to `expected` total children.
struct child_list child_list_with_hint(size_t expected);
size_t child_list_len(const struct child_list *self);
bool child_list_is_empty(const struct child_list *self);
struct placed_child_option child_list_get(const struct child_list *self, size_t idx);
struct placed_child_list_option child_list_inline_slice(const struct child_list *self);
// Slice of placed children for chunk `chunk_idx` (or inline storage when `chunk_idx == 0`).
struct placed_child_list child_list_chunk_slice(const struct child_list *self, size_t chunk_idx);
struct placed_child_list child_list_iter(const struct child_list *self);
bool child_list_chunk_ptr_eq(const struct child_list *self, const struct child_list *other, size_t chunk);
// Writes `item` over the child at `idx`, in this list alone: a chunk another list holds too is
// copied by the first write to it, and one whose child is `item` already is left shared.
void child_list_replace(struct child_list *self, const struct fragment_arena *arena, size_t idx, struct placed_child item);
// Shift `offset.y += dy` for every child in `start..self.len()`, copying only shared chunks that
// overlap `start..self.len()` and leaving prefix chunks shared.
void child_list_shift_y_from(struct child_list *self, const struct fragment_arena *arena, size_t start, struct layout_unit dy);
void child_list_shift_from(struct child_list *self, const struct fragment_arena *arena, size_t start, struct layout_point delta);
// Places `child` at the list's end.
void child_list_push(struct child_list *self, const struct fragment_arena *arena, struct placed_child child);
// Places `child` at the list's end, taking ownership of one retained reference the caller already
// holds for `child.fragment`.
void child_list_push_retained(struct child_list *self, const struct fragment_arena *arena, struct placed_child child);
void child_list_push_chunked(struct child_list *self, const struct fragment_arena *arena, struct placed_child child);
// A list is written in the arena that holds it.
void child_list_written_in(const struct child_list *self, const struct fragment_arena *arena);
void child_list_extend(struct child_list *self, struct fragment_arena_ref_placed_child_pair_list placed);
struct layout_point *child_list_index_mut(struct child_list *self, size_t idx);
// A chunk of the list's own directory.
struct child_list_chunk **child_list_chunk_mut(struct child_list *self, size_t at);
// The list owns its chunks (or inline edges): those that held no references take them. A list
// that owns them already has nothing to take.
void child_list_hold(struct child_list *self, const struct fragment_arena *arena);
// The list gives what it owns to the fragment that holds it.
void child_list_give(struct child_list *self);
// Transfers ownership of `self` to a fragment inserted into `arena`, retaining edges only if the
// list did not already hold them.
void child_list_take_into(struct child_list *self, const struct fragment_arena *arena);
void child_list_abandon(struct child_list *self);
// Its first `len` children: inline for <= 4, otherwise whole shared chunks plus tail.
struct child_list child_list_prefix(const struct child_list *self, const struct fragment_arena *arena, size_t len);
void child_list_bind(struct child_list *self, struct fragment_storage *arena);
struct child_list_chunk_shared_list child_list_chunks(const struct child_list *self);
// The list's shared chunks, to be released.
struct released child_list_released(const struct child_list *self);
bool released_is_empty(const struct released *self);
struct child_list_chunk *released_take_last_chunk(struct released *self);
struct child_list_chunk_shared_list_option released_take_directory(struct released self);
struct placed_children placed_children_with_hint(const struct fragment_arena *arena, size_t expected);
size_t placed_children_len(const struct placed_children *self);
void placed_children_push_retained(struct placed_children *self, struct placed_child child);
struct placed_child_list placed_children_iter(const struct placed_children *self);
struct child_list placed_children_finish(struct placed_children self);
void placed_children_drop(struct placed_children *self);
// ---- layout/api/src/cold_absolute.rs -----------------------------------------------------------

struct absolute_parent absolute_parent_new(struct node_key_style_box_style_ref_pair arg0, struct solver_u64_bool_pair_pair arg1, struct env_revision env, struct layout_size size);
// Resolves a child whose sizing is simple (`BoxStyle::has_simple_absolute_sizing`).
// `static_entry` places it where both insets of an axis are automatic.
struct absolute_box_option absolute_parent_resolve(const struct absolute_parent *self, const struct style_box_style *style, struct out_of_flow static_entry, const struct calc_table *calc);
// The offset of a child `size` large.
struct layout_point absolute_parent_offset(const struct absolute_parent *self, const struct absolute_box *child, struct layout_size size);
// Lays out an absolute child without children: an empty box, or a leaf whose natural block size
// is final. Returns its run.
struct fragment_id_u64_child_summary_triple_option cold_context_solve_childless_absolute(struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair arg2, struct absolute_box *child);
// Places a child of border-box `size`, and records what its parent read of it. The answer is its
// fragment, its run, 0 when it was reused, and whether it was reused in its slot.
struct placed_child cold_context_place_absolute(struct cold_context *self, const struct absolute_parent *parent, struct node_key_solver_pair arg2, const struct absolute_box *child, struct fragment_id_u64_bool_triple arg4, struct layout_size size);
// ---- layout/api/src/cold_child.rs --------------------------------------------------------------

struct child_summary child_summary_new(const struct fragment *f, const struct style_box_style *style);
// The border box of a box `size` large, in its own coordinates.
struct layout_rect cold_child_border_box(struct layout_size size);
// Whether a child whose own overflow is `ov` stays inside its parent, `size` large, at `off`.
bool cold_child_rect_fits_in_box(struct layout_rect ov, struct layout_point off, struct layout_size size);
// Tells `changed` the index of each child that no longer stands as `parent`, an earlier layout,
// placed it. `None` if `changed` gives up, or a place there is another box's.
bool cold_context_each_changed_child(struct cold_context *self, const struct step_context *ctx, struct fragment_id parent, struct node_key_list kids, bool (*changed)(void *context, size_t), void *context);
// Whether a box without children still has content size in each axis: the explicit tracks of a
// grid, which exist without items (CSS Grid 2 §7.1). The rows of empty grid lanes give it no
// height, as in Chromium.
struct bool_x2 cold_child_sized_by_tracks(const struct style_box_style *s);
// Whether only the grid solver can lay out a box without children: its rows give it a height, or
// it scrolls to its tracks.
bool cold_child_childless_needs_tracks(const struct style_box_style *s);
// Reads the answer `id` for a parent that forwards no out-of-flow box and no float. Releases it
// and returns `None` when it has one.
struct child_summary_option fragment_arena_read_child(const struct fragment_arena *self, struct fragment_id id, const struct style_box_style *style);
// Whether the children of `list` overflow neither edge of a patched box that got shorter, to
// `height`. What they overflowed was inside it, and the later ones have moved up.
bool fragment_arena_holds_overflow(const struct fragment_arena *self, struct layout_tree *tree, const struct child_list *list, struct layout_unit height);
// Inserts `fragment` under the runner's `key`, or under `space` when the parent asked without
// one.
struct fragment_id fragment_arena_insert_box(const struct fragment_arena *self, struct space_id_epoch_pair_option key, const struct constraint_space *space, const struct node_info *info, struct fragment fragment);
// Inserts the fragment of a box without child fragments: a leaf, an empty box, or a scroll
// container whose scrollport is its whole content.
struct fragment_id fragment_arena_insert_childless(const struct fragment_arena *self, struct node_key_node_info_ref_pair arg1, const struct constraint_space *space, struct layout_size size, struct layout_sides padding, struct baselines baselines, struct layout_unit_option bfc_block_offset, enum height_proof proof);
// A parent's one `Layout` question to a child, answered by `fragment`. Each side is its node,
// solver and run; the child's run is 0 when its answer was reused.
struct cold_obs cold_obs_layout(struct node_key_solver_u64_triple arg0, struct node_key_solver_u64_triple arg1, struct fragment_id fragment);
// The serial of `node`'s run, 0 when nothing is recorded, and whether it is the run that made
// `prev`. That run's observations stand for each child reused in its slot. `children` counts the
// boxes the run lays out. As many can be others only where a positioned box left: `prev_serial`
// knows. Any other box shown again has its parent run.
struct u64_bool_pair cold_context_start_run(struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair node, const struct constraint_space *space, size_t (*children)(void *context), void *context);
// An earlier answer to the same question, retained: from `slot` of a previous parent, which
// returns `true`, or from the cache. Without one, the child's layout in `slot`.
bool cold_context_reuse_child(struct cold_context *self, const struct step_context *ctx, struct fragment_id_size_pair_option slot, struct node_key_node_info_ref_pair child, const struct constraint_space *space, struct fragment_id_bool_pair *out, struct fragment_id_option *error);
// The layout in `slot`, an earlier layout and a child's place in it, where the child still
// answers so. The caller releases it.
struct fragment_id_option cold_context_reuse_slot(struct cold_context *self, const struct fragment_arena *arena, struct fragment_id_size_pair_option slot, struct node_key_node_info_ref_pair child, const struct constraint_space *space);
// Lays out a child through its solver's cold path, and returns its run. `used` is as in
// `Self::try_answer`.
struct fragment_id_u64_pair_option cold_context_ask_child(struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair arg2, struct constraint_space space, struct fragment_id_option prev, uint8_t used, struct job_budget *budget);
// Reuses a child's earlier answer or asks for one. Returns its run, 0 when reused, and whether it
// came from `slot`. `prev` is the child's previous fragment when `slot` does not lead to it.
struct fragment_id_u64_bool_triple_option cold_context_layout_child(struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair child, struct constraint_space space, struct fragment_id_size_pair_option slot, struct fragment_id_option prev, struct job_budget *budget);
// Lays out in another space a child that this run laid out as `first`. The child reuses what it
// can of `first`. A box above that is laid out again asks for `first` again: it is kept, or each
// level of boxes would double the work. `taken`: `first` may hold an answer that this run's
// solvers did not work out.
struct fragment_id_u64_bool_triple_option cold_context_layout_child_again(struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair child, struct constraint_space space, struct fragment_id_size_pair_option slot, struct fragment_id_bool_pair arg5, struct job_budget *budget);
// The context of a cold question to the child `node`, whose answer is keyed by the space it was
// asked in.
struct step_context step_context_cold_child(const struct step_context *self, struct node_key node);
// The baseline of a leaf's box, whose content starts `top` below its border edge. A scroll
// container's stays in its border box (CSS Align 3 §9.1).
struct layout_unit cold_child_leaf_baseline(struct layout_tree *tree, struct node_key node, struct layout_unit height, struct layout_unit top, struct layout_unit line);
// ---- layout/api/src/fragment.rs ----------------------------------------------------------------

struct out_of_flow_list out_of_flows_deref(const struct out_of_flows *self);
struct out_of_flows out_of_flows_from_out_of_flow_list(struct out_of_flow_list list);
// The child's contribution to its parent's overflow (CSS Overflow 3 §2.2).
struct layout_rect fragment_overflow_for_parent(const struct fragment *self, const struct style_box_style *style);
// Strip fields that `node` and its subtree cannot read when computing intrinsic sizes.
struct intrinsic_input intrinsic_input_normalize_for(const struct intrinsic_input *self, enum solver solver, struct subtree_deps deps, struct subtree_hints hints, const struct style_box_style *style, bool has_leaf);
enum : int32_t { NO_LEAF_UNIT = -2147483648 };
struct leaf_memo leaf_memo_empty(struct epoch epoch, struct env_revision env);
// The releases the queue's first list holds, and each chunk after it: more than the queue of an
// ordinary turn, so that only a bulk turn's queue spills.
enum : size_t { QUEUED = 4096 };
struct fragment_pending fragment_pending_default(void);
void fragment_pending_push_back(struct fragment_pending *self, struct fragment_release work);
void fragment_pending_spill(struct fragment_pending *self, struct fragment_release work);
struct fragment_release_option fragment_pending_pop_front(struct fragment_pending *self);
struct fragment_release_option fragment_pending_refill(struct fragment_pending *self);
bool fragment_pending_is_empty(const struct fragment_pending *self);
const struct constraint_space *fragment_storage_named(struct fragment_storage *self, struct space_name name);
struct constraint_space fragment_storage_space(struct fragment_storage *self, struct space_id id);
// `ConstraintSpace::answers` for the space of the layout `id`.
bool fragment_storage_space_answers(struct fragment_storage *self, struct fragment_id id, const struct constraint_space *asked, const struct node_info *info);
void fragment_storage_retain(struct fragment_storage *self, struct fragment_id id);
void fragment_storage_release(struct fragment_storage *self, struct fragment_id id);
void fragment_storage_release_space(struct fragment_storage *self, struct space_id id);
void fragment_storage_release_name(struct fragment_storage *self, struct space_name name);
void fragment_storage_retain_space(struct fragment_storage *self, struct space_id id);
void fragment_storage_retain_name(struct fragment_storage *self, struct space_name name);
struct space_name fragment_storage_name_space(struct fragment_storage *self, struct constraint_space space);
struct space_id fragment_storage_pack_space(struct fragment_storage *self, const struct constraint_space *space, struct subtree_deps deps, struct subtree_hints hints);
struct space_id fragment_storage_pack_normalized(struct fragment_storage *self, const struct constraint_space *space);
// The last reference frees the list a line a step: the table, which only an arena that held lines
// has, hands back the steps.
void fragment_storage_release_lines(struct fragment_storage *self, struct lines_id id);
// A step frees one value; a list of at most eight is freed here.
void fragment_storage_retire_values(struct fragment_storage *self, struct line_record_list values);
// Releases a fragment and, with the last reference, what it holds. The last child of a short list
// is returned for the caller to release.
struct fragment_id_option fragment_storage_release_fragment(struct fragment_storage *self, struct fragment_id id);
void fragment_storage_release_one(struct fragment_storage *self, struct fragment_release work);
struct fragment_arena fragment_arena_default(void);
struct fragment_id fragment_arena_insert(const struct fragment_arena *self, struct fragment f);
// Interns `space` (normalized against `deps` and `hints`), stamps `f.key = (space_id, epoch)`,
// and inserts `f` in a single arena borrow without a separate retain/release pair.
struct fragment_id fragment_arena_insert_in_space(const struct fragment_arena *self, const struct constraint_space *space, struct subtree_deps deps, struct subtree_hints hints, struct epoch epoch, struct fragment f);
// Interns `space` (normalized against `deps` and `hints`) and constructs a simple leaf fragment
// directly inside the arena page without copying a full `Fragment` across the stack.
struct fragment_id fragment_arena_insert_leaf_in_space(const struct fragment_arena *self, const struct constraint_space *space, struct subtree_deps deps, struct subtree_hints hints, struct epoch epoch, struct node_key node, struct layout_size size, struct scroll_geometry *scroll, struct layout_sides padding, struct layout_sides border, struct baselines baselines, struct layout_unit_option bfc_block_offset, enum height_proof proof);
// Inserts a copy of `id` with `children` in place of its own.
struct fragment_id fragment_arena_insert_with_children(const struct fragment_arena *self, struct fragment_id id, struct child_list children);
struct fragment *fragment_arena_get(const struct fragment_arena *self, struct fragment_id id);
// Borrows a fragment by reference without cloning. Drop the returned guard before mutating the
// arena.
const struct fragment *fragment_arena_borrow(const struct fragment_arena *self, struct fragment_id id);
// Reads the fragment placed for each of `kids` in `parent`, with the epoch of `parent`.
bool fragment_arena_with_children(const struct fragment_arena *self, struct fragment_id parent, struct node_key_list kids, bool (*read)(void *context, size_t, struct fragment_id, const struct fragment *, struct epoch), void *context);
// If `parent` has a non-provisional child fragment at `index` for `node`, returns `(child_id,
// epoch)`. A patch of `parent` gives up without one: a place that another box had tells the wrong
// size and margins, and a positioned box that an item contained can have had it.
struct fragment_id_epoch_pair_option fragment_arena_prev_child_at(const struct fragment_arena *self, struct fragment_id parent, size_t index, struct node_key node);
// The child fragment at `index` of `parent`, retained, if it answers for `node` in `space`; if
// not, what `prev_child_at` returns.
bool fragment_arena_reuse_child_at(const struct fragment_arena *self, struct fragment_id parent, size_t index, struct node_key_node_info_ref_pair arg3, const struct constraint_space *space, struct fragment_id *out, struct fragment_id_option *error);
// Reads two fragments under a single arena borrow.
bool fragment_arena_with_pair(const struct fragment_arena *self, struct fragment_id a, struct fragment_id b, bool (*f)(void *context, const struct fragment *, const struct fragment *), void *context);
bool fragment_arena_contains(const struct fragment_arena *self, struct fragment_id id);
void fragment_arena_retain(const struct fragment_arena *self, struct fragment_id id);
void fragment_arena_release(const struct fragment_arena *self, struct fragment_id id);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_size(const struct fragment_arena *self, struct size_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_u64_box(const struct fragment_arena *self, struct pages_page_u64_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_leaf_memo_box(const struct fragment_arena *self, struct pages_page_leaf_memo_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_receipt_edge_box(const struct fragment_arena *self, struct pages_page_receipt_edge_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_u32_bool_min_max_sizes_pair_option_pair_box(const struct fragment_arena *self, struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_pages_page_epoch_u64_u8_triple_box(const struct fragment_arena *self, struct pages_page_epoch_u64_u8_triple_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_receipt_op_list(const struct fragment_arena *self, struct receipt_op_list_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_mark_page_box(const struct fragment_arena *self, struct mark_page_box_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_shaped_run_shared_shape_failure_result(const struct fragment_arena *self, struct shaped_run_shared_shape_failure_result_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_line_record(const struct fragment_arena *self, struct line_record_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_dense_chunk(const struct fragment_arena *self, struct dense_chunk_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_receipt_children(const struct fragment_arena *self, struct receipt_children_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_shape_input(const struct fragment_arena *self, struct shape_input_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_style_text_style(const struct fragment_arena *self, struct style_text_style_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_unit(const struct fragment_arena *self);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_size_x2_u64_pair(const struct fragment_arena *self, struct size_x2_u64_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_i64_i64_pair(const struct fragment_arena *self, struct i64_i64_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_size_size_pair(const struct fragment_arena *self, struct size_size_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_shape_input_shaped_run_shared_shape_failure_result_option_pair(const struct fragment_arena *self, struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_node_key_u32_pair(const struct fragment_arena *self, struct node_key_u32_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_node_key_shape_input_pair(const struct fragment_arena *self, struct node_key_shape_input_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_node_key_fragment_id_pair(const struct fragment_arena *self, struct node_key_fragment_id_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_i64_option_i64_x2_pair_i64_x2_pair(const struct fragment_arena *self, struct i64_option_i64_x2_pair_i64_x2_pair_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_node_key_u32_pair_size_pair(const struct fragment_arena *self, struct node_key_u32_pair_size_pair_list values);
// `retire_values` for a list its holder owns: one of more than eight is queued to be freed a
// value a step, and a shorter one is dropped as any list is, by the code its holder already has
// for it.
void fragment_arena_retire_list_dir_node_list(const struct fragment_arena *self, struct dir_node_list_list list);
// `retire_values` for a list its holder owns: one of more than eight is queued to be freed a
// value a step, and a shorter one is dropped as any list is, by the code its holder already has
// for it.
void fragment_arena_retire_list_pages_mark_list(const struct fragment_arena *self, struct pages_mark_list_list list);
// `retire_values` for a list its holder owns: one of more than eight is queued to be freed a
// value a step, and a shorter one is dropped as any list is, by the code its holder already has
// for it.
void fragment_arena_retire_list_glyph_list(const struct fragment_arena *self, struct glyph_list_list list);
// Owns `chunk`: one that held no references takes one for each of its children.
void fragment_arena_own(const struct fragment_arena *self, struct child_list_chunk *chunk);
// Owns `chunk` no longer.
void fragment_arena_disown(const struct fragment_arena *self, struct child_list_chunk *chunk);
// Releases a list that owns its chunks, a chunk a step.
void fragment_arena_retire_children(const struct fragment_arena *self, struct released list);
void fragment_arena_retire_steps(const struct fragment_arena *self, struct fragment_steps *steps);
void fragment_arena_queue(const struct fragment_arena *self, struct fragment_steps *steps);
// One body for every list: a caller holds only the call.
void fragment_arena_later(const struct fragment_arena *self, struct fragment_release work);
// Public for tests.
struct release_queue fragment_arena_release_queue(const struct fragment_arena *self);
struct space_id fragment_arena_intern_space_for(const struct fragment_arena *self, const struct constraint_space *v, struct subtree_deps deps, struct subtree_hints hints);
struct space_id fragment_arena_intern_normalized_space(const struct fragment_arena *self, const struct constraint_space *norm);
struct constraint_space fragment_arena_space(const struct fragment_arena *self, struct space_id id);
// Public for tests.
void fragment_arena_release_space(const struct fragment_arena *self, struct space_id id);
void fragment_arena_retain_space(const struct fragment_arena *self, struct space_id id);
// A name for the space `id`, which its holder releases.
struct space_name fragment_arena_name_space(const struct fragment_arena *self, struct space_id id);
void fragment_arena_retain_name(const struct fragment_arena *self, struct space_name name);
void fragment_arena_release_name(const struct fragment_arena *self, struct space_name name);
struct space_id fragment_arena_named_space(const struct fragment_arena *self, struct space_name name);
struct space_id fragment_arena_retain_fragment_space(const struct fragment_arena *self, struct fragment_id frag);
size_t fragment_arena_drain_releases_direct(const struct fragment_arena *self, size_t limit);
struct exclusion_space_id_option fragment_arena_intern_exclusions(const struct fragment_arena *self, struct exclusion_space v);
struct exclusion_space fragment_arena_exclusions(const struct fragment_arena *self, struct exclusion_space_id id);
void fragment_arena_release_exclusions(const struct fragment_arena *self, struct exclusion_space_id id);
// One poll of a lookup of lines: the lookup takes its hash where it was offered without one, then
// compares, and answers with the list's id once it is interned. A poll takes one charge whatever
// budget it is offered, 256 parts hashed or compared, so the arena has no call that interns a
// list whole. The polls of one lookup are all this arena's (LLP 1186 §3.1).
struct lines_id_option fragment_arena_poll_lines(const struct fragment_arena *self, struct line_intern *lookup, struct job_budget *budget);
struct line_record_list *fragment_arena_lines(const struct fragment_arena *self, struct lines_id id);
struct slice fragment_arena_with_lines(const struct fragment_arena *self, struct lines_id id, struct slice (*read)(void *context, struct line_record_list), void *context);
void fragment_arena_release_lines(const struct fragment_arena *self, struct lines_id id);
// Takes out one container's record and queues the release of what it holds; whether there was
// one.
bool fragment_arena_retire_column_record(const struct fragment_arena *self);
// Reads a cached natural-size predicate bit for `node` at tree generation `gen`.
struct bool_option fragment_arena_natural_flag(const struct fragment_arena *self, struct node_key node, uint64_t gen, uint8_t slot);
// Stores a cached natural-size predicate bit for `node` at tree generation `gen`.
void fragment_arena_set_natural_flag(const struct fragment_arena *self, struct node_key node, uint64_t gen, uint8_t slot, bool value);
// What `find` answers of `node`, kept until the tree's generation changes. It must read only what
// that generation covers (`LayoutTree::natural_gen`): a development build looks again and
// compares.
bool fragment_arena_known(const struct fragment_arena *self, struct layout_tree *tree, struct node_key node, uint8_t slot, bool (*find)(void *context), void *context);
void fragment_arena_clear_natural(const struct fragment_arena *self, struct node_key node);
bool fragment_arena_retire_natural_flag(const struct fragment_arena *self);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_size(struct size_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_u64_box(struct pages_page_u64_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_leaf_memo_box(struct pages_page_leaf_memo_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_receipt_edge_box(struct pages_page_receipt_edge_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_u32_bool_min_max_sizes_pair_option_pair_box(struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_pages_page_epoch_u64_u8_triple_box(struct pages_page_epoch_u64_u8_triple_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_receipt_op_list(struct receipt_op_list_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_mark_page_box(struct mark_page_box_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_shaped_run_shared_shape_failure_result(struct shaped_run_shared_shape_failure_result_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_line_record(struct line_record_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_dense_chunk(struct dense_chunk_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_receipt_children(struct receipt_children_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_shape_input(struct shape_input_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_style_text_style(struct style_text_style_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_unit(void);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_size_x2_u64_pair(struct size_x2_u64_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_i64_i64_pair(struct i64_i64_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_size_size_pair(struct size_size_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_shape_input_shaped_run_shared_shape_failure_result_option_pair(struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_node_key_u32_pair(struct node_key_u32_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_node_key_shape_input_pair(struct node_key_shape_input_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_node_key_fragment_id_pair(struct node_key_fragment_id_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_i64_option_i64_x2_pair_i64_x2_pair(struct i64_option_i64_x2_pair_i64_x2_pair_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_node_key_u32_pair_size_pair(struct node_key_u32_pair_size_pair_list values);
enum : size_t { RELEASE_PER_CHARGE = 256 };
bool release_queue_is_empty(const struct release_queue *self);
// ---- layout/api/src/fragment_cache.rs ----------------------------------------------------------

uint32_t cache_entry_tag(enum solver solver, struct space_id space);
struct cache_entry cache_entry_new(enum solver solver, const struct space_id_epoch_pair *key, struct fragment_id fragment);
// Two spaces can have one digest, so the layout tells.
bool cache_entry_matches(struct cache_entry self, uint32_t tag, const struct space_id_epoch_pair *key, const struct fragment_arena *arena);
struct compact_intrinsic_key compact_intrinsic_key_pack(enum solver solver, struct intrinsic_input key);
bool compact_intrinsic_key_matches(const struct compact_intrinsic_key *self, enum solver solver, struct intrinsic_input key);
bool compact_intrinsic_key_max_content_only(const struct compact_intrinsic_key *self);
void compact_intrinsic_key_set_max_content_only(struct compact_intrinsic_key *self, bool only);
bool compact_intrinsic_key_unrecorded(const struct compact_intrinsic_key *self);
void compact_intrinsic_key_set_unrecorded(struct compact_intrinsic_key *self, bool unrecorded);
struct epoch compact_intrinsic_key_epoch(const struct compact_intrinsic_key *self);
struct intrinsic_input compact_intrinsic_key_unpack_input(const struct compact_intrinsic_key *self);
struct cache_entry_option cache_put_lru_tail_cache_entry(struct cache_entry_option *head, struct cache_entry_option_list *tail, struct cache_entry entry, bool (*eq)(void *context, struct cache_entry, struct cache_entry), void *context);
struct compact_intrinsic_entry_option cache_put_lru_tail_compact_intrinsic_entry(struct compact_intrinsic_entry_option *head, struct compact_intrinsic_entry_option_list *tail, struct compact_intrinsic_entry entry, bool (*eq)(void *context, const struct compact_intrinsic_entry *, const struct compact_intrinsic_entry *), void *context);
void cache_put_intrinsic(struct compact_intrinsic_entry_option_list *slots, struct compact_intrinsic_entry entry);
struct node_cache node_cache_new(const struct fragment_arena *arena, struct node_key node);
void node_cache_evict_older_epochs(struct node_cache *self, struct epoch epoch);
void node_cache_forget(struct node_cache *self, struct fragment_id id);
// A commit makes older epochs unreachable. A rollback makes epochs newer than the restored one
// unreachable, even if more undo records follow.
void node_cache_evict_epochs(struct node_cache *self, struct epoch epoch, int order);
struct fragment_id_option node_cache_insert_slot_slow(struct node_cache *self, enum cache_kind kind, const struct space_id_epoch_pair *key, struct cache_entry entry);
void node_cache_store(struct node_cache *self, enum solver solver, enum cache_kind kind, struct fragment_id id);
// Verify `(space, epoch)`, read `(proof, provisional)`, retain for the cache when
// non-provisional, and release the frame's `space` reference under one arena borrow.
struct height_proof_estimate_revision_option_pair node_cache_store_finished(struct node_cache *self, enum solver solver, enum cache_kind kind, struct fragment_id id, struct space_id space, struct epoch epoch, bool evict_older);
// The fragments the cache holds a reference to.
struct fragment_id_list node_cache_held(const struct node_cache *self);
// The layout that answers for a box in `space`. The few spaces here are compared, not looked up:
// an edit or a resize asks each box above it in a space it has not had.
struct fragment_id_option node_cache_layout_in(const struct node_cache *self, enum solver solver, const struct node_info *info, const struct constraint_space *space);
// The same, or if it was only measured in this epoch, the fragment of that. A search for a
// leading margin stops at the box that ends it, so its fragment does not count.
struct fragment_id_option node_cache_latest_answer(const struct node_cache *self, struct epoch epoch);
// Whether a layout or measure of this epoch can be here, without reading them all.
bool node_cache_may_answer(const struct node_cache *self, struct epoch epoch);
struct fragment_id_height_proof_pair_option node_cache_lookup(const struct node_cache *self, enum solver solver, enum cache_kind kind, struct space_id_epoch_pair key);
void node_cache_store_intrinsic(struct node_cache *self, enum solver solver, struct intrinsic_input key, struct min_max_sizes sizes);
// `unrecorded`: the answer left no records of the boxes inside.
void node_cache_store_widths(struct node_cache *self, enum solver solver, struct intrinsic_input key, struct min_max_sizes sizes, bool unrecorded);
// The answer to `key`, and whether it left no records of the boxes inside. One with both widths
// answers a question for the wider one, and `key` then names it.
struct min_max_sizes_bool_pair_option node_cache_widths(const struct node_cache *self, enum solver solver, struct intrinsic_input *key);
struct node_cache *layout_pages_pages_node_cache_cache_for(struct layout_pages_pages_node_cache *self, const struct fragment_arena *arena, struct node_key node);
const struct observed_node *layout_pages_pages_node_cache_observation(struct layout_pages_pages_node_cache *self, struct node_key node);
struct observed_node *layout_pages_pages_node_cache_observation_mut(struct layout_pages_pages_node_cache *self, struct node_key node);
struct observed_node *layout_pages_pages_node_cache_take_observation(struct layout_pages_pages_node_cache *self, struct node_key node);
void node_cache_drop(struct node_cache *self);
// ---- layout/api/src/incremental.rs -------------------------------------------------------------

extern const struct node_key NO_NODE;
void txn_undo_release(struct txn_undo self, const struct fragment_arena *arena);
// The records one chunk of a turn's list holds.
enum : size_t { INCREMENTAL_CHUNK = 64 };
// The levels a revalidation walks above a box for one charge, and the boxes of a held boundary's
// chain a commit or a rollback takes back or puts back for one record. Each of the five charged
// walks keeps its place across the checkpoint, so none grows a poll with the depth of the tree; a
// refusal of the chain is one walk with no charge, in the poll that asks the root (LLP 1186
// §3.4). A tree less deep takes no charge for a walk.
enum : size_t { INCREMENTAL_LEVELS = 64 };
struct incremental_chunked_txn_undo incremental_chunked_txn_undo_default(void);
struct incremental_chunked_node_key incremental_chunked_node_key_default(void);
void incremental_chunked_txn_undo_push(struct incremental_chunked_txn_undo *self, struct txn_undo value);
void incremental_chunked_node_key_push(struct incremental_chunked_node_key *self, struct node_key value);
struct txn_undo_option incremental_chunked_txn_undo_pop(struct incremental_chunked_txn_undo *self);
struct node_key_option incremental_chunked_node_key_pop(struct incremental_chunked_node_key *self);
struct txn_undo *incremental_chunked_txn_undo_last_mut(struct incremental_chunked_txn_undo *self);
struct node_key *incremental_chunked_node_key_last_mut(struct incremental_chunked_node_key *self);
size_t incremental_chunked_txn_undo_len(const struct incremental_chunked_txn_undo *self);
size_t incremental_chunked_node_key_len(const struct incremental_chunked_node_key *self);
bool incremental_chunked_node_key_is_empty(const struct incremental_chunked_node_key *self);
// An emptied list gives back the directory a bulk turn grew.
void incremental_chunked_txn_undo_settle(struct incremental_chunked_txn_undo *self);
// An emptied list gives back the directory a bulk turn grew.
void incremental_chunked_node_key_settle(struct incremental_chunked_node_key *self);
// Drops one part of a walk unread.
void retiring_release(struct retiring self, const struct fragment_arena *arena);
enum : size_t { INCREMENTAL_KEPT = 64 };
// Leaves an unfinished removal as a record of the turn, for its job's retirement.
void txn_state_abandon_removal(struct txn_state *self);
// Whether the turn still has to save the record of `key`, once.
bool txn_state_saves_observed(struct txn_state *self, struct node_key key);
bool txn_state_inserted(struct txn_state *self, struct node_key key);
// Whether a rollback needs the earlier fields of `key`. Not for a box of this turn, unless its
// parent went: that parent comes back with the counts the box gave it then.
bool txn_state_saves_fields(struct txn_state *self, struct node_key key);
void txn_state_mark_dirty(struct txn_state *self, struct node_key node);
void txn_state_queue(struct txn_state *self, struct node_key node);
void txn_state_reclaim_marks(struct txn_state *self, const struct fragment_arena *arena);
void txn_state_clear(struct txn_state *self);
void job_state_discard_node_caches(struct job_state *self, struct node_key key);
void layout_job_clear_txn(struct layout_job *self);
// Hands the answers a revalidation kept for the boxes above them to the arena, which frees them a
// page a step: boxes whose keys share no page hold a page each, and no call frees them all (LLP
// 1186 §3.3).
void layout_job_retire_isolated(struct layout_job *self);
struct calc_id layout_job_intern_calc(struct layout_job *self, struct calc_expression expr);
// Adds `added` to a length, whose own pixels count as no less than `least`. `auto` counts as
// none, and a sizing keyword stays as it is.
struct length_value layout_job_add_length(struct layout_job *self, struct length_value value, struct layout_unit added, struct layout_unit least);
// Intern a general CSS calculation or comparison tree (`min()`, `max()`, `clamp()`).
struct calc_id layout_job_intern_calc_value(struct layout_job *self, struct calc_value value);
// Whether this is the first time in the turn.
bool job_state_save_observed_for_txn(struct job_state *self, struct node_key key);
void layout_job_save_accepted_root_for_txn(struct layout_job *self, struct node_key key);
void layout_job_save_patched_for_txn(struct layout_job *self, struct node_key key);
// Records the fragment a held boundary answers with, and counts the boundary on every box above
// it. The entry is made before the walk and a box joins its chain as it is counted, so a walk
// abandoned at a checkpoint leaves an entry whose chain is the boxes counted: the rollback that
// follows takes back those and no others.
void layout_job_record_patched_live(struct layout_job *self, struct node_key node, struct fragment_id frag, struct node_key_option parent, struct layout_checkpoints *slices);
// Takes the held boundary `key` off `LEVELS` more of the boxes it is counted on, from the top of
// its chain, and forgets it once it is counted on none; whether it is forgotten. A box leaves the
// chain as its count is taken back, so the entry holds the boxes still counted at every return.
bool layout_job_forget_patched(struct layout_job *self, struct node_key key);
void layout_job_consume_patched_live(struct layout_job *self, struct node_key_list consumed, struct layout_checkpoints *slices);
void layout_job_save_legacy_accepted_for_txn(struct layout_job *self);
void layout_job_ensure_txn_turn(struct layout_job *self);
// Before the turn's edit of a box below a root.
void layout_job_begin_edit(struct layout_job *self);
// Begin a transactional turn. All `txn_*` mutations and `txn_revalidate_roots` calls until
// `commit_txn` or `rollback_txn` can be undone in O(touched).
void layout_job_begin_txn(struct layout_job *self);
// Report every box of an accepted layout whose root is one no longer, reading each held
// boundary's live fragment. No root's receipt would name them. The walk is queued here, holding
// the root, and made by `retire_one`.
void layout_job_retire_layout(struct layout_job *self, struct fragment_id root);
// Reads one fragment, or one chunk of 32 children, of the queued walks; whether there was one. A
// revalidation makes the walks before it reports the boxes and a commit before it ends; a
// rollback drops them, with `report` unset.
bool layout_job_retire_one(struct layout_job *self, bool report);
// As `Self::txn_insert`, the box sharing a style other boxes may hold: the rows of a list are
// handed one.
struct node_key layout_job_txn_insert_shared(struct layout_job *self, struct node_key_option parent, struct style_box_style *style);
// As `Self::txn_set_style`, the box sharing a style other boxes may hold.
void layout_job_txn_set_shared_style(struct layout_job *self, struct node_key key, struct style_box_style *style);
void layout_job_txn_set_leaf(struct layout_job *self, struct node_key key, struct measure_leaf *source);
// Update a node's inline `TextStyle` inside a turn, recording undo state.
void layout_job_txn_set_text_style(struct layout_job *self, struct node_key key, struct style_text_style style);
// Update a node's paragraph line-clamp limit inside a turn, recording undo state.
void layout_job_txn_set_paragraph_limit(struct layout_job *self, struct node_key key, struct u32_option limit);
// Public for tests.
void layout_job_txn_set_text(struct layout_job *self, struct node_key key, struct slice text);
void layout_job_txn_reparent(struct layout_job *self, struct node_key key, struct node_key parent, size_t index);
// Takes `key` out of the tree; its children stay as boxes without a parent once `txn_remove_step`
// has orphaned them. Until that reports the removal complete, the job takes no other call. A box
// is removed by these calls alone: the interface has no call that removes one and runs to
// completion (LLP 1186 §3.3).
void layout_job_txn_remove_begin(struct layout_job *self, struct node_key key);
// Orphans up to 64 of the removed box's children; whether the removal is complete.
bool layout_job_txn_remove_step(struct layout_job *self);
void layout_job_mark_dirty(struct layout_job *self, struct node_key key);
void layout_job_touch_local_with_undo(struct layout_job *self, struct node_key key);
// A turn that only gives `leaf` another source changes the content widths of no boxes but those
// around it: the others keep those of the turn before.
void layout_job_keep_widths_beside(struct layout_job *self, struct node_key leaf);
// Records the layout a root's last run accepted.
void layout_job_record_root(struct layout_job *self, struct node_key node, enum solver solver, struct space_id space, struct fragment_id id);
// Run a single isolated question on `node` (preserving `space.layout_root`) without updating
// `self.state.accepted` or running `ReceiptDiffJob`. `joins` is the serial its run shares with
// those of the parent's other questions.
bool layout_job_run_isolated(struct layout_job *self, struct node_key node, enum solver solver, struct question_kind kind, struct u64_option joins, struct layout_checkpoints *slices, struct revalidation_result *counts, struct frame_answer *out, struct layout_refusal *error);
// The box whose solver refused last in this transaction, and why.
struct node_key_layout_refusal_pair_option layout_job_refused(struct layout_job *self);
size_t layout_job_depth_of(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices);
// Mark every box above a boundary that held. The walk does not stop at a marked box: a box asked
// since its mark is unmarked while boxes above it still are.
void layout_job_mark_patched_ancestors(struct layout_job *self, struct node_key child, struct node_key_option node, struct layout_checkpoints *slices);
// Read the currently accepted fragment for `node` (works for both layout roots and
// short-circuited subtrees). Public for tests.
//
// What is recorded of the box can be of another layout: one that its parent tried, or one from
// before the parent answered from an earlier layout. So it is found in the layout of the box
// above it, and kept with those above until the next operation: reading many boxes takes a step
// for each, whatever their depth. A box moved or given another `position` in the open turn can
// have none until its layout.
struct fragment_id_option layout_job_accepted_fragment(struct layout_job *self, struct node_key node);
// ---- layout/api/src/incremental/calculations.rs ------------------------------------------------

// Bits, since the sign of a zero divisor decides a quotient.
struct u64_u64_authored_percentage_triple calculations_bits(struct calc_expression e);
struct calculations_owners calculations_owners_new(size_t kept);
// The id of the entries from `added` on, and how they were stored if no equal calculation was.
struct calc_id_use_option_pair calculations_owners_share(struct calculations_owners *self, struct calc_expression_list *entries, struct calc_id added);
// The record of a calculation whose last user this was.
struct layout_calculations_record_option calculations_owners_detach(struct calculations_owners *self, struct calc_id id);
struct calc_id calculations_owners_intern(struct calculations_owners *self, struct calc_table *calc, struct txn_state *txn, struct calc_id added);
void calculations_owners_change(struct calculations_owners *self, struct incremental_chunked_txn_undo *undo, struct use change, struct calculations_lengths lengths);
void calculations_owners_end(struct calculations_owners *self, struct calc_table *calc, struct calc_id id, struct use change, bool commit);
void calculations_owners_restart(struct calculations_owners *self, size_t kept);
bool calculations_owners_is_named_by(const struct calculations_owners *self, const struct style_box_style *style);
void calculations_owners_state_text(const struct calculations_owners *self, struct builder *out);
// Shares equal calculations from here on, and releases those no box uses. Only the installation
// of a math resolver calls this: every product with boxes links the calls that intern.
void layout_job_share_calculations(struct layout_job *self);
struct calc_id layout_job_interned(struct layout_job *self, struct calc_id added);
// Counts the lengths a turn's edit gives a box and those it takes from one. `edit` names them
// before the tree changes.
void layout_job_use_calculations(struct layout_job *self, void (*edit)(void *context, struct simple_tree *, void (*)(void *context, struct use, struct calculations_lengths), void *), void *context);
void layout_job_end_use(struct layout_job *self, struct calc_id id, struct use change, bool commit);
// ---- layout/api/src/incremental/children.rs ----------------------------------------------------

const struct bookmark *layout_pages_pages_bookmark_box_marks_get(struct layout_pages_pages_bookmark_box *self, struct node_key node);
struct bookmark *layout_pages_pages_bookmark_box_marks_get_mut(struct layout_pages_pages_bookmark_box *self, struct node_key node);
struct bookmark_option layout_pages_pages_bookmark_box_marks_insert(struct layout_pages_pages_bookmark_box *self, struct node_key node, struct bookmark mark);
void layout_pages_pages_bookmark_box_overlay(struct layout_pages_pages_bookmark_box *self, struct node_key node, size_t child);
struct bookmark_option layout_pages_pages_bookmark_box_marks_remove(struct layout_pages_pages_bookmark_box *self, struct node_key node);
void layout_pages_pages_bookmark_box_retire(struct layout_pages_pages_bookmark_box *self, const struct fragment_arena *arena);
bool layout_pages_pages_bookmark_box_marks_is_empty(struct layout_pages_pages_bookmark_box *self);
const struct bookmark *bookmarks_get(const struct bookmarks *self, struct node_key node);
struct bookmark *bookmarks_get_mut(struct bookmarks *self, struct node_key node);
// Only a solver that keeps a layout reaches this: it makes the table.
void bookmarks_keep(struct bookmarks *self, const struct fragment_arena *arena, struct node_key node, struct fragment_id fragment, uint64_t serial, struct scroll_content_baselines_pair *rows);
void bookmarks_insert(struct bookmarks *self, const struct fragment_arena *arena, struct node_key node, struct bookmark mark);
// The child at `child` of `node` holds a patched layout.
void bookmarks_overlay(struct bookmarks *self, struct node_key node, size_t child);
void bookmarks_restyle(struct bookmarks *self, const struct fragment_arena *arena, struct simple_tree *tree, struct node_key key, const struct style_box_style *next);
void bookmarks_remove(struct bookmarks *self, const struct fragment_arena *arena, struct node_key node);
void bookmarks_clear(struct bookmarks *self, const struct fragment_arena *arena);
bool bookmarks_is_empty(const struct bookmarks *self);
struct bookmark bookmark_new(struct fragment_id fragment, uint64_t serial);
void bookmark_changed(struct bookmark *self, size_t first, size_t end);
// Raw `(first, end)` dirty child range recorded on this bookmark (excluding overlays).
struct size_size_pair bookmark_dirty_range(const struct bookmark *self);
void completed_children_keep(struct completed_children self);
// Publication expands the range to fit the port and clamps baselines to its height. Keep the
// original values for both shrink and growth.
void completed_children_keep_scroll(struct completed_children self, struct scroll_content content, struct baselines baselines);
void active_frame_finished_children(const struct active_frame *self, struct bookmarks *bookmarks, const struct fragment_arena *arena, struct fragment_id fragment);
// The layout the same run accepted from this child, if its inputs still stand. The solver proves
// its own offer independent of the other rows.
struct fragment_id_option step_context_previous_child(const struct step_context *self, struct node_key child);
// Whether the general solver answers `space` for a scroll container with the rows it saved, at a
// cost that does not follow their number.
bool job_state_keeps_rows(struct job_state *self, struct layout_tree *tree, struct node_key_node_info_ref_pair arg2, const struct constraint_space *space);
// Whether `node` is asked again at the width that it saved its rows at.
bool job_state_asks_for_rows(struct job_state *self, struct node_key node, const struct question_kind *kind);
// Only the fixed height, its percentage basis and padding can change. The solver proved that no
// child depends on that basis when it saved the rows.
struct child_list_baselines_scroll_content_triple_option saved_children_resized_scroll(const struct saved_children *self);
// The placements the run saved, if they answer the box's question now. A call reads a bounded
// part of the bookmark's overlays and answers none where more are left: the frame then waits, and
// its solver asks again in the polls that follow.
struct child_resume_option saved_children_placements(const struct saved_children *self);
struct saved *saved_children_begin(const struct saved_children *self);
// Whether what `node` saved may answer `input`. Saved rows stand only in the space they were laid
// out in, but those of a scroller at other heights too.
bool job_state_may_resume(struct job_state *self, struct node_key node, struct cache_input input);
// Enters the frame on top of the stack. The frame of a layout question in a recording layout can
// use saved placements. Only a resume under the same constraints keeps the child questions. A
// frame with more to read is entered by the poll that reads the last of it (LLP 1186 §3.3).
void job_state_enter(struct job_state *self, struct layout_tree *tree, struct job_work *work);
// How many places of a parent's layout are searched for a child, back from its index in the tree.
enum : size_t { SLOTS = 16 };
// Whether the box answered with another layout than the accepted one too.
bool observed_node_several_layouts(const struct observed_node *self);
// That walk for a box a revalidation would isolate, a charge for each `LEVELS` levels of it.
bool layout_job_isolates(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices);
// Whether the boxes around `node` can ask only one question of its content widths, so that a memo
// of them answers for all.
bool layout_job_has_one_question_of_widths(struct layout_job *self, struct node_key node);
struct bool_option layout_job_asks_as_wide(struct layout_job *self, struct node_key above);
// Whether `node`, or a box between it and `above`, is as wide for the boxes around it whatever it
// holds. A box whose style changes in the turn can have had another width. A grid of fixed
// columns can have others too, but it asks each item in those for its widths, so that `above` is
// in that item or the item's record holds the answer.
bool layout_job_hides_widths(struct layout_job *self, struct node_key node, struct node_key above, struct layout_checkpoints *slices);
// Whether the edits of this turn left a leaf the intrinsic widths that the boxes around it read.
// A minimum that is not in its memo was read by none, where no memo of its was dropped. The box
// above it can then be isolated too: one beside it whose widths changed has queued that box, and
// the leaf is not isolated below a queued box.
bool layout_job_keeps_widths(struct layout_job *self, struct node_key node);
// Whether each positioned box of that walk still has the containing block that asked for it.
// Where it moved, itself or with a box around it, another one can ask it, and compares it with
// none of its layouts.
bool layout_job_contained(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices);
// The box to lay out again for a change of `node`: the one that asked it or, since a turn that
// moves boxes may have taken `node` from it, the one that will ask it now.
struct node_key_option layout_job_asker(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices);
// One level of the walk: the box above `node`, its record and whether it gave several layouts,
// where `node` last ran when the accepted run of that box asked it. `Err` is the walk's answer
// where it ends.
bool layout_job_asked_above(struct layout_job *self, struct node_key_observed_node_ref_bool_triple arg1, bool isolating, struct node_key_observed_node_ref_bool_triple *out, bool *error);
// Whether the accepted layout of `node` answers a recorded question, and is the one its parent's
// accepted layout holds. Its last answer may be another where either box gave several.
bool layout_job_placed(struct layout_job *self, struct node_key node, const struct observed_node *obs, struct node_key parent, const struct observed_node *above);
// Before an edit hides `node` or moves it to another parent: each containing block that may have
// laid out `node`, or a positioned box inside it, can lose that box. A box that is still shown
// needs no mark when its containing block changes: the new one asks it.
void layout_job_leaves_containing_blocks(struct layout_job *self, struct node_key node);
void layout_job_forget_parent_run(struct layout_job *self, struct node_key node, struct node_key_option old_parent);
// The first measured leaf adds the available block size to each ancestor's canonical space.
// Recover the full offer from the nearest unchanged parent.
void layout_job_changed_leaf_membership(struct layout_job *self, struct node_key child, bool added);
void layout_job_child_changed(struct layout_job *self, struct node_key child);
// The work in progress, taken to be given up. A frame of it that waits was asked, and what its
// box saved is used once: its bookmark is consumed as its entry would.
struct job_work *job_state_abandoned(struct job_state *self);
// ---- layout/api/src/incremental/deferred.rs ----------------------------------------------------

void deferred_edits_count(struct deferred_edits *self, bool resize);
// Whether edits and resizes take turns. The next resize then replaces what this edit records,
// before another edit can use it.
bool deferred_edits_alternate(const struct deferred_edits *self);
// Every record. A box's answer comes after what it asked.
struct cold_obs_ref_list deferred_resize_records(const struct deferred_resize *self);
void deferred_resize_release(const struct deferred_resize *self, const struct fragment_arena *arena);
void deferred_runs_insert(struct deferred_runs *self, uint64_t run);
bool deferred_runs_contains(const struct deferred_runs *self, uint64_t run);
// Whether this pass follows one not recorded yet. It then asks as if nothing were recorded, so
// what it records is complete.
bool deferred_deferred_over_waiting(const struct deferred_deferred *self);
// Whether this pass follows one of its root with no edit between. It starts from the last pass's
// layout, which holds nothing that a boundary replaced.
bool deferred_deferred_follows(const struct deferred_deferred *self);
// Drops the resizes of a turn that rolls back.
void deferred_deferred_drop_turn(struct deferred_deferred *self, const struct fragment_arena *arena);
// Drops one waiting record, or a resize that has none left. Returns whether one waited.
bool deferred_deferred_retire_waiting(struct deferred_deferred *self, const struct fragment_arena *arena);
// Keeps the records of a resize the turn made as the turn commits; whether there was one.
bool job_state_keep_resize_of_turn(struct job_state *self);
// Keeps the records of the root's cold pass, its run `serial`, until the next edit below it. The
// pass numbered its runs from after `base` on. The root's layout holds the fragments of each run
// it consists of.
void asking_simple_tree_keep_records(struct asking_simple_tree *self, struct node_key root, struct fragment_id_u64_pair arg2, uint64_t base, struct cold_obs_list records);
// Records the resizes that wait. Those of earlier turns are not the open turn's to undo, unless
// its frames have recorded already: a rollback then takes both back.
void asking_simple_tree_apply_waiting(struct asking_simple_tree *self);
// Drops the answers cached at `node` and below. One cached without its questions below would
// stand in a recorded layout for one whose questions were recorded.
void layout_job_drop_answers_below(struct layout_job *self, struct node_key node);
// Lays out again, recording, each root whose accepted layout recorded nothing below it, and
// accepts the result without a receipt: the geometry is the same. A host calls it between turns,
// as when idle after a first frame; a turn that begins first calls it (LLP 1186.006 D3).
void layout_job_settle(struct layout_job *self);
// ---- layout/api/src/incremental/observe.rs -----------------------------------------------------

// The children that a question brings up to date before the box is laid out again instead.
enum : size_t { RENEWED_CHILDREN = 2048 };
// Whether the box's accepted layout holds one that a boundary replaced.
bool observe_held_below(enum observe_held self);
// Holds a reference to the name, if it needs one.
struct observe_asked observe_asked_new(const struct fragment_arena *arena, struct space_id space, struct fragment_id answer);
struct space_name_option observe_asked_name(struct observe_asked self);
struct space_id observe_asked_space(struct observe_asked self, const struct fragment_arena *arena, struct fragment_id answer);
// Whether the widths `now`, or other limits, are within `limits`.
bool observe_within(struct min_max_sizes now, struct min_max_sizes limits);
struct intrinsic_answer intrinsic_answer_new(enum solver solver, struct intrinsic_input input, struct min_max_sizes sizes);
struct intrinsic_input intrinsic_answer_input(const struct intrinsic_answer *self);
// Whether `now` is the same answer. Of a question for the maximum alone, the minimum is none.
bool intrinsic_answer_agrees(const struct intrinsic_answer *self, struct min_max_sizes now);
// Whether `now` is within the sizes, which are limits.
bool intrinsic_answer_allows(const struct intrinsic_answer *self, struct min_max_sizes now);
enum solver observed_entry_solver(const struct observed_entry *self);
void observed_entry_retain(const struct observed_entry *self, const struct fragment_arena *arena);
void observed_entry_release(const struct observed_entry *self, const struct fragment_arena *arena);
// The space of a question that a layout answered.
struct constraint_space_option observed_entry_space(const struct observed_entry *self, const struct fragment_arena *arena);
// The layout whose run asked the children, if the answer was one.
struct fragment_id_option observed_entry_layout(const struct observed_entry *self);
struct observed_entry_list observed_questions_as_slice(const struct observed_questions *self);
size_t observed_questions_len(const struct observed_questions *self);
bool observed_questions_is_empty(const struct observed_questions *self);
struct observed_entry_list observed_questions_iter(const struct observed_questions *self);
// Whether the content widths were asked, but at no height.
bool observed_questions_widths_without_height(const struct observed_questions *self);
struct observed_entry observed_questions_replace_at(struct observed_questions *self, size_t index, struct observed_entry entry);
void observed_questions_push(struct observed_questions *self, struct observed_entry entry);
void observed_questions_move_to(struct observed_questions *self, size_t from, size_t to);
void observed_questions_drain_from(struct observed_questions *self, size_t start, const struct fragment_arena *arena);
struct observed_node observed_node_default(void);
// A positioned box may have left since the last run.
enum : uint8_t { OBSERVE_LEFT = 32 };
// Whether the layouts among the answers are not all of the run `run_serial`, so that the records
// of the children do not cover them.
bool observed_node_mixed(const struct observed_node *self);
// Sets the serial of the run that made the accepted layout. Where that run is not known the
// serial is a new one, which no child's record has until another run answers.
void observed_node_set_run(struct observed_node *self, uint64_t serial, bool known);
// Whether an edit since the box's last run may have taken a positioned box from it. The next run
// then has a serial of its own even if it lays out as many boxes, so that the record of the one
// that left is not taken for a question of the accepted layout.
bool observed_node_left(const struct observed_node *self);
void observed_node_set_left(struct observed_node *self);
void observed_node_set_mixed(struct observed_node *self, bool mixed);
// Whether a fast run of the box recorded less of a child than it read. It stays set.
bool observed_node_gaps(const struct observed_node *self);
void observed_node_set_gaps(struct observed_node *self);
// Whether a fast run answered one of the questions with widths and recorded nothing of the boxes
// inside. An edit of one of those asks this box again. It stays set when the general solver
// answers later, which costs such edits a question.
bool observed_node_unrecorded_widths(const struct observed_node *self);
// Whether the last layout read the box's own widths and recorded nothing for them.
bool observed_node_own_widths(const struct observed_node *self);
void observed_node_set_own_widths(struct observed_node *self, bool own);
void observed_node_set_unrecorded_widths(struct observed_node *self);
// The recorded answer to `key`, if nothing in the box has changed since. One with both widths
// answers a question for the wider one, and `key` then names it.
struct min_max_sizes_option observed_node_held_widths(const struct observed_node *self, enum solver solver, struct intrinsic_input *key);
struct node_key_option observed_node_parent(const struct observed_node *self);
void observed_node_set_parent(struct observed_node *self, struct node_key_option parent);
struct fragment_id_option observed_node_accepted(const struct observed_node *self);
struct fragment_id_option observed_node_replace_accepted(struct observed_node *self, struct fragment_id_option next);
void observed_node_set_accepted(struct observed_node *self, const struct fragment_arena *arena, struct fragment_id frag);
struct observed_node observed_node_clone_retaining(const struct observed_node *self, const struct fragment_arena *arena);
void observed_node_miss(struct observed_node *self, bool stands);
// Whether `run_serial` made `layout`.
bool observed_node_made(const struct observed_node *self, struct fragment_id layout);
// Whether the records of the children cover `layout`, which answered the parent or measured a
// height for it.
bool observed_node_covers(const struct observed_node *self, struct fragment_id layout);
struct fragment_id_list observed_node_layouts(const struct observed_node *self);
void observed_node_release_all(struct observed_node *self, const struct fragment_arena *arena);
// Every fragment field a parent solver can observe from a child's layout or measure answer.
bool observe_parent_summary_eq(const struct style_box_style *style, const struct fragment *a, const struct fragment *b);
// The serial of the run that made `layout`, if the box saved it or a revalidation of the box
// itself asked for it.
struct u64_option job_state_saved_by(struct job_state *self, struct layout_tree *tree, struct node_key node, struct fragment_id layout);
// The serial a layout run of `node` for `caller` shares with the runs whose layouts `caller`
// still holds: the records of the children then cover them all.
struct u64_option job_state_joins(struct job_state *self, struct node_key node, struct observe_caller caller);
// Before a question to `node`: where a boundary held below it, puts what its children now answer
// in the layouts its parent asked for, and forgets its other answers. `false` where that takes
// too long: all are forgotten, and the box is laid out again.
bool job_state_renew(struct job_state *self, struct layout_tree *tree, struct node_key node);
// Whether a boundary held below `node` since its accepted layout was made.
bool job_state_holds_patched(struct job_state *self, struct node_key node);
// `layout` with what each child now answers to the same question, for the caller to release.
// `None` where a child has no such answer.
struct fragment_id_option job_state_renewed(struct job_state *self, struct layout_tree *tree, struct fragment_id layout, size_t *left);
// Record an answer observed by `caller` (or layout root when `None`) for `node`.
void asking_simple_tree_record_observation(struct asking_simple_tree *self, struct observe_caller_option caller, struct node_key node, enum solver solver, struct cache_input kind, struct frame_answer answer, struct u64_option node_run);
void asking_simple_tree_record_observation_inner(struct asking_simple_tree *self, struct observe_caller_option caller, struct node_key node, enum solver solver, struct cache_input kind, struct frame_answer answer, struct u64_option node_run, enum observe_reads reads);
// ---- layout/api/src/incremental/pending.rs -----------------------------------------------------

// The entries a map of 512 places holds: it moves half of them at most as it grows.
enum : size_t { PENDING_FEW = 448 };
struct epoch_u64_u8_triple_option pending_questions_get(const struct pending_questions *self, struct node_key node);
void pending_questions_insert(struct pending_questions *self, struct node_key node, struct epoch_u64_u8_triple matched);
struct epoch_u64_u8_triple_option pending_questions_remove(struct pending_questions *self, struct node_key node);
// Leaves the pages to the arena, which frees one a step.
void pending_questions_retire(struct pending_questions *self, const struct fragment_arena *arena);
// Ends the turn. A map past `kept` places goes back to the allocator.
void pending_questions_clear(struct pending_questions *self, size_t kept);
// ---- layout/api/src/incremental/revalidate.rs --------------------------------------------------

// Incrementally revalidate all dirty nodes against `roots`. Stops at the lowest relayout boundary
// whose parent-observable outputs did not change, and only walks the changed subtrees to build
// diff receipts.
bool layout_job_txn_revalidate_roots(struct layout_job *self, struct node_key_constraint_space_solver_triple_list roots, struct layout_checkpoints *slices, struct revalidation_result *out, struct layout_refusal *error);
// Queues the box `above` that asked `node`, whose answer may be another now.
void layout_job_queue_above(struct layout_job *self, struct size_node_key_pair __arg1, struct node_key above, struct size_node_key_pair_list *heap, struct layout_checkpoints *slices);
// Whether `node`, or a box around it, no longer stands at its content height, where the parent
// kept that layout at the same height, once definite, and now asks again; or no longer keeps its
// content width at the height that the parent gave it.
bool layout_job_was_kept_at_its_height(struct layout_job *self, struct node_key node);
// Whether `above` changes its height whenever `node` in it does: it adds up its children, and
// nothing limits the sum. An edit may miss such a box, or take another for one: both only cost it
// a layout. A longer column of texts is not one: alone it keeps the texts that did not change,
// and from above it asks all of them.
bool layout_job_height_follows(struct layout_job *self, struct node_key node, struct node_key above);
bool layout_job_validate(struct layout_job *self, struct node_key_constraint_space_solver_triple_list roots, struct layout_checkpoints *slices, struct revalidation_result *out, struct layout_refusal *error);
void held_fragment_drop(struct held_fragment *self);
struct held_answers held_answers_new(const struct fragment_arena *arena, const struct observed_questions *questions, struct observed_entry_list *answers);
void held_answers_drop(struct held_answers *self);
// ---- layout/api/src/incremental/rollback.rs ----------------------------------------------------

// Each unit discards up to 32 records. Poll until the committed turn is closed.
bool layout_job_commit_txn(struct layout_job *self, struct job_budget *budget);
// A suspended rollback resumes at its next undo record. Epochs remain monotone.
struct size_option layout_job_rollback_txn(struct layout_job *self, struct job_budget *budget);
// ---- layout/api/src/incremental/unfinished.rs --------------------------------------------------

// The operation the caller has begun and not finished, the innermost of them.
struct slice_option layout_job_unfinished(struct layout_job *self);
// ---- layout/api/src/job.rs ---------------------------------------------------------------------

void layout_checkpoints_charge(struct layout_checkpoints *self);
bool layout_checkpoints_advance_frame_answer_layout_refusal_result(struct layout_checkpoints *self, struct frame_answer_layout_refusal_result_option (*step)(void *context, struct job_budget *), void *context, struct frame_answer *out, struct layout_refusal *error);
bool layout_checkpoints_advance_layout_receipt_receipt_diff_job_box_result(struct layout_checkpoints *self, struct layout_receipt_receipt_diff_job_box_result_option (*step)(void *context, struct job_budget *), void *context, struct layout_receipt *out, struct receipt_diff_job **error);
struct layout_receipt layout_checkpoints_advance_layout_receipt(struct layout_checkpoints *self, struct layout_receipt_option (*step)(void *context, struct job_budget *), void *context);
void layout_checkpoints_advance_unit(struct layout_checkpoints *self, bool (*step)(void *context, struct job_budget *), void *context);
struct job_budget job_budget_new(uint32_t units);
bool job_budget_charge(struct job_budget *self, uint32_t units);
// The solver's own account of an arrangement it cannot lay out, or nothing.
struct slice layout_refusal_words(struct layout_refusal self);
struct layout_refusal layout_refusal_from_unit_diagnostic(enum unit_diagnostic error);
struct frame_step frame_step_from_unit_diagnostic(enum unit_diagnostic error);
void cache_input_release(struct cache_input self, const struct fragment_arena *arena);
void job_work_drop(struct job_work *self);
// Starts a run whose content widths hold for `of`, with those of the last run if `kept`.
void job_work_keep_memos(struct job_work *self, const struct fragment_arena *arena, bool kept, struct epoch_env_revision_pair of);
struct size_option job_work_pool_slot(enum solver solver);
struct solver_frame *job_work_pop_pooled_frame(struct job_work *self, enum solver solver, struct node_key node, const struct question_kind *kind);
void job_work_recycle_frame(struct job_work *self, enum solver solver, struct solver_frame *frame);
void job_work_clear_answer(struct job_work *self, const struct fragment_arena *arena);
bool job_work_retire_one(struct job_work *self, const struct fragment_arena *arena);
struct layout_job layout_job_new(uint64_t session, uint64_t generation, struct simple_tree tree, struct solver_registry registry);
const struct fragment_arena *layout_job_arena(struct layout_job *self);
// The tree as the writes applied so far leave it. Between two calls that apply one batch it holds
// the batch's oldest writes and not the rest: a prefix of the batch, a whole number of writes in
// the order queued, `WRITES_A_CALL` more a call. That is by design, since the job owns the tree
// its host reads and a write is its host's code. `queued_writes` is nonzero until the last of
// them is applied, no root is asked over a part-applied batch and no poll answers `Done` over
// one.
struct simple_tree *layout_job_tree(struct layout_job *self);
// Before `node` is laid out again: advances its own epoch, so that what it asks its children is
// recorded afresh and joins no earlier run.
void layout_job_retire(struct layout_job *self, struct node_key node);
bool layout_job_ask(struct layout_job *self, struct job_work *work, struct job_question q, struct job_budget *budget, struct layout_refusal *error);
// The job as a question holds it: its tree is only read.
struct asking_simple_tree layout_job_asking(struct layout_job *self);
// Public for tests and the corpus: no product lays out outside a turn.
void layout_job_cancel(struct layout_job *self);
struct height_proof_estimate_revision_option_frame_answer_triple layout_job_finish_provisional(const struct fragment_arena *arena, struct node_cache *cache, enum solver solver_id, enum cache_kind kind, struct fragment_id id, struct space_id space, struct epoch epoch, struct estimate_revision_option provisional, bool evict_older);
size_t layout_job_drain_releases(struct layout_job *self, size_t limit);
struct job_work *job_state_work(struct job_state *self);
void job_state_recycle_work(struct job_state *self, struct job_work *work);
void job_state_retire(struct job_state *self, struct job_work *work);
// The job owns the cursor throughout the call. Inlining leaves no extra unwind frame.
struct frame_step job_state_step_frame(struct job_state *self, struct layout_tree *tree, struct job_budget *budget);
// Steps the frame on top of `w`.
struct frame_step job_state_step_top(struct job_state *self, struct job_work *w, struct layout_tree *tree, struct job_budget *budget);
struct job_state job_state_new(uint64_t session, uint64_t generation);
size_t job_state_drain_releases(struct job_state *self, size_t limit);
// ---- layout/api/src/job/ask.rs -----------------------------------------------------------------

bool asking_simple_tree_ask(struct asking_simple_tree *self, struct job_work *work, struct job_question q, struct job_budget *budget, struct layout_refusal *error);
// Answers a question that no cache answers within `budget`, or puts its frame on the stack. The
// caller releases the input of a refused one.
bool asking_simple_tree_start(struct asking_simple_tree *self, struct job_work *work, const struct job_question *q, struct cache_input input, struct observe_caller_option caller, struct job_budget *budget, struct layout_refusal *error);
// Keeps the answer of the frame on top of the stack and hands it to the frame below.
void asking_simple_tree_finish_frame(struct asking_simple_tree *self, struct job_work *w, struct frame_answer answer);
// `answer_whole` for a fast run that records, whose own records wait in the sink meanwhile. The
// box is the root of its frames: they record what they ask of its children, and the fast run
// records what it asked of the box. Leaves the run of the answer in the sink, or 0 where a cache
// had it.
struct frame_answer_option asking_simple_tree_answer_recorded(struct asking_simple_tree *self, struct job_work *work, struct job_question q, struct job_budget *budget);
void asking_simple_tree_finish_inline_answer(struct asking_simple_tree *self, struct job_work *work, struct observe_caller_option caller, struct node_key node, enum solver solver, struct cache_input input, struct frame_answer answer);
// Answers `q` whole, with the frames above those already on the stack, for a run whose budget has
// no end. `None` when the answer is refused or provisional: the box that asked is then answered
// by a frame itself.
struct frame_answer_option asking_simple_tree_answer_whole(struct asking_simple_tree *self, struct job_work *work, struct job_question q, struct job_budget *budget);
// The numbers after `pass_serial` are given next. A box handed over has recorded runs, which
// stand even where the run that waited for it declines.
void job_state_assert_new_runs(struct job_state *self, struct node_key _node);
// ---- layout/api/src/job/cold.rs ----------------------------------------------------------------

bool layout_checkpoints_unbounded(struct layout_checkpoints *self);
// Supply a configured factory that is inactive whenever `active()` returns `false`, preserving
// built-in pooling and cold-inline fast paths while no overrides exist.
struct solver_registry solver_registry_with_guarded_configured_factory(struct solver_registry self, bool (*active)(void *context), void *active_context, struct solver_frame_mut_layout_refusal_result_option (*factory)(void *context, const struct job_question *), void *factory_context);
void cold_obs_sink_reset(struct cold_obs_sink *self, uint64_t pass_serial);
void cold_obs_sink_recycle(struct cold_obs_sink *self);
// Gives back the room of a sink that holds nothing.
void cold_obs_sink_release(struct cold_obs_sink *self);
void cold_obs_sink_clear(struct cold_obs_sink *self);
struct u32_u32_pair cold_obs_sink_take_counts(struct cold_obs_sink *self);
// How deep cold solvers recurse on the native stack before frames take over.
enum : uint8_t { COLD_DEPTH = 48 };
// The least budget that means the whole layout is wanted in one call.
enum : uint32_t { COLD_UNBOUNDED = 2147483647 };
// The max-content width that an earlier turn found for `node`, if nothing in the box has changed
// since. `basis` is the width that its percentages refer to. Widths are also asked before a
// height is known, so where a height can set a width, the record does not tell it.
struct layout_unit_option cold_context_recorded_width(struct cold_context *self, struct layout_tree *tree, struct node_key node, struct env_revision env, struct layout_unit_option basis);
// The intrinsic widths of `node`, which `ctx` is for, from the general solver where the node's
// own declines. The question is not recorded: the container that sizes an item by them records
// that it reads more of the item than its layout. With the least unit for `enough`, both widths
// are exact. For `used`, see `try_answer`.
struct min_max_sizes_option cold_context_try_widths(struct cold_context *self, enum style_display display, struct intrinsic_input input, struct layout_unit enough, const struct step_context *ctx, uint8_t used, struct job_budget *budget);
// Whether an earlier question found that the fast path has no max-content width for `node`. Where
// the general solver can answer for a box in it, it is asked again. A resize that finds the
// refusal of an earlier turn notes the container as if it had asked itself.
bool cold_context_width_refused(struct cold_context *self, struct layout_tree *tree, struct node_key node);
// Keeps that the fast path has none, unless a budget that ends may have been the reason. The
// container of `node` needs it. `asked` is whether `node` was asked for both its widths, of which
// a container can need one.
void cold_context_refuse_width(struct cold_context *self, struct layout_tree *tree, struct node_key node, bool asked, struct job_budget budget);
// Takes the width that is `enough` for the question that a solver begins to answer.
struct layout_unit cold_context_take_enough(struct cold_context *self, const struct intrinsic_input *input);
// Whether every answer that this run takes from the general solver is told apart, in
// `answers_taken`. A run that records also finds such answers in the caches, unmarked, so its
// solvers prove of each layout they take what they need.
bool cold_context_answers_generally(struct cold_context *self);
// Whether the general solver answers a child this run's solvers decline: its width must be given.
bool cold_context_asks_generally(struct cold_context *self);
// `solved`, or the general solver's layout of a child that this run's solvers decline, `used`
// levels below the start of the run.
struct fragment_id_u64_pair_option cold_context_or_general(struct cold_context *self, struct node_key_node_info_ref_pair arg1, const struct constraint_space *space, struct fragment_id_u64_pair_option solved, uint8_t used, struct job_budget *budget);
// Holds general answers back while `hold` or an outer hold lasts; returns the outer one, for
// `general_held` afterwards.
bool cold_context_hold_general(struct cold_context *self, bool hold);
// The fast path declines `node` for its styles or those of its children, or as it finds no
// content width for one. A resize does not change the styles. If a size is why the width is
// missing, the note keeps the box from the fast path longer than needed.
void cold_context_note_misfit(struct cold_context *self, struct node_key node);
// Whether the box around `child` is noted (`Self::note_misfit`), and tried only to place again
// what stands in it: another height leaves its width.
bool cold_context_only_places(struct cold_context *self, struct layout_tree *tree, struct node_key child);
// Whether a layout of `node` that is found again may be the general solver's or hold one, and
// `node` `may_change_at_content_height`.
bool cold_context_may_change(struct cold_context *self, struct layout_tree *tree, struct node_key node);
// Whether the turn only resizes a root.
bool cold_context_resizes(struct cold_context *self);
// Whether the turn only resizes a root and its records do not wait for an edit: a general solver
// runs above this box.
bool cold_context_resizes_at_once(struct cold_context *self);
// The levels this run's solvers may descend.
uint8_t cold_context_depth(struct cold_context *self);
// The general solver's answer for `node`, a child of a box solved `depth` levels above the
// deepest a cold run goes, or `None` where the asking box must decline.
struct frame_answer_option cold_context_answer_generally(struct cold_context *self, struct node_key node, enum solver solver, struct question_kind kind, uint8_t depth, struct job_budget *budget);
// Keeps the layouts of the children that a box has solved as it declines, for the solver that
// answers it.
void cold_context_keep_children(struct cold_context *self, struct layout_tree *tree, struct fragment_id_list solved);
// Notes the layout that measured a child, which `run` of this pass made, before the child is laid
// out again. The records of a resize join no runs.
void cold_context_note_measured(struct cold_context *self, struct fragment_id id, uint64_t run);
// Notes that this pass records the content height of a box with children.
void cold_context_note_content_height(struct cold_context *self);
// Caches a child's layout for a later question of this run.
void cold_context_keep_layout(struct cold_context *self, struct node_key node, enum solver solver, struct fragment_id id);
const struct cold_obs_sink *cold_context_obs(struct cold_context *self);
// Exact `(first, end)` dirty child index range recorded by `TX` bookmarks for `node` against
// `prev`, or `None` when no matching bookmark exists.
struct size_size_pair_option cold_context_bookmark_dirty(struct cold_context *self, struct node_key node, struct fragment_id prev);
// Child indices in `node` whose fragments were patched in place (short-circuited with unchanged
// outer geometry) since `prev` was accepted.
struct size_set_option cold_context_bookmark_overlays(struct cold_context *self, struct node_key node, struct fragment_id prev);
// Latest accepted/patched fragment for an overlay child `node` (not retained).
struct fragment_id_option cold_context_patched_fragment(struct cold_context *self, struct node_key node);
// Whether `node` is a boundary that held, or has one below that its answers do not hold.
bool cold_context_has_patched(struct cold_context *self, struct node_key node);
// Whether the general solver places the rows of a long scrolled list as they are.
bool cold_context_keeps_rows(struct cold_context *self, struct layout_tree *tree, struct node_key_node_info_ref_pair arg2, const struct constraint_space *space);
// Whether `fragment`, which `prev` placed for `node`, holds a layout that a boundary has
// replaced. A `prev` of this run holds none, though the run has yet to record it: a run is one
// call, in which nothing is edited or rolled back. A fragment from anywhere else is looked at
// before `prev_of_this_run` is set.
bool cold_context_outdated(struct cold_context *self, struct node_key node, struct fragment_id fragment);
// Whether `node` stands as a layout of its container at `placed` put it, in `fragment`. A new
// inset moves a relative box, whose own layout keeps its epoch.
bool cold_context_stands(struct cold_context *self, const struct step_context *ctx, struct node_key node, struct fragment_id fragment, struct epoch placed);
// True iff this cold-inline pass must record `TX` observations for incremental revalidation.
bool cold_context_recording_obs(struct cold_context *self);
// Whether an edit records what its boxes ask, and not a resize.
bool cold_context_edits(struct cold_context *self);
// Asks a question whose answer no observation of this run rests on.
struct frame_answer_layout_refusal_result_option cold_context_unrecorded(struct cold_context *self, struct frame_answer_layout_refusal_result_option (*ask)(void *context, struct cold_context *), void *context);
// Snapshot current `(records, bookmarks, kept and measured layouts)` lengths for rollback on cold
// decline.
struct size_size_size_size_tuple cold_context_obs_mark(struct cold_context *self);
// Roll back recorded cold observations to `mark` after a solver declines.
void cold_context_truncate_obs(struct cold_context *self, struct size_size_size_size_tuple mark);
// Allocate a fresh nonzero `run_serial` for a container or leaf solved during `TX`.
uint64_t cold_context_alloc_serial(struct cold_context *self);
// Publish the `run_serial` assigned to the container that just completed.
void cold_context_set_last_serial(struct cold_context *self, uint64_t serial);
// Read the `run_serial` published by the child container that just completed.
uint64_t cold_context_last_serial(struct cold_context *self);
// Record one child answer observed during a `TX` cold-inline pass.
void cold_context_record_obs(struct cold_context *self, struct cold_obs obs);
// Keep a block bookmark for `node` when this `TX` cold-inline pass completes.
void cold_context_record_bookmark(struct cold_context *self, struct node_key node, struct fragment_id fragment, uint64_t serial);
// As `record_bookmark`, for a scroll container: its rows with their extent and baselines.
void cold_context_record_scroll_bookmark(struct cold_context *self, struct node_key node, struct fragment_id fragment, uint64_t serial, struct scroll_content content, struct baselines baselines);
// Whether this pass records each run anew, so that no serial of an earlier one stands.
bool cold_context_records_anew(struct cold_context *self);
// The serial of the run that made `node`'s `prev`, or `None` when no observation of that run is
// applied, or a later run has replaced them: `prev` can be an older answer that a parent found
// again.
struct u64_option cold_context_prev_serial(struct cold_context *self, struct node_key node);
// Whether the child's observation from the container's last run records all that `obs` does. Both
// name the same layout, which the container may now read more of.
bool cold_context_observed(struct cold_context *self, const struct cold_obs *obs);
// True iff this cold-inline pass has any cached node entries to probe.
bool cold_context_has_caches(struct cold_context *self);
// Whether an answer for `node` may be cached.
bool cold_context_has_cache(struct cold_context *self, struct node_key node);
// Look up an already-cached `Layout` fragment for `node` in `space`, returning a retained
// `FragmentId` on hit (e.g. a boundary already revalidated in `TX`).
struct fragment_id_option cold_context_lookup_cached(struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair arg2, const struct constraint_space *space);
// True if `node` already dynamically declined cold-inline during this layout run, or in an
// earlier resize where its height was given as it is now.
bool cold_context_is_declined(struct cold_context *self, struct node_key node, bool (*height_given)(void *context), void *context);
// Keeps for the next resizes that the fast path declines `node`, but not of the boxes around it:
// they are still answered here, and only `node` is handed over.
void cold_context_note_known(struct cold_context *self, struct node_key node, const struct constraint_space *space);
// Record that `node` dynamically declined cold-inline during this layout run.
void cold_context_mark_declined(struct cold_context *self, struct node_key node);
// Signal that the current cold decline was transient (budget or recursion depth), so the caller
// should not mark this node declined for the rest of the run.
void cold_context_mark_transient_decline(struct cold_context *self);
bool cold_context_take_transient_decline(struct cold_context *self);
// True iff `solver` is registered with a built-in frame that permits synchronous inline child
// evaluation (never true for custom, reference, configured, or unlinked solvers).
bool cold_context_has_builtin(struct cold_context *self, enum solver solver);
// True iff default measured leaves are registered with no configured per-job override.
bool cold_context_has_builtin_leaf(struct cold_context *self);
// Ask `solver` to answer `kind` synchronously via its cold inline fast path, optionally reusing
// clean children from `prev`. The solver that asks is `used` levels below where this solver's
// levels began, and the answer has one fewer than are left. Returns `None` when the solver
// declines or is not registered.
struct frame_answer_layout_refusal_result_option cold_context_try_answer(struct cold_context *self, enum solver solver, const struct question_kind *kind, const struct step_context *ctx, struct fragment_id_option prev, uint8_t used, struct job_budget *budget);
// Whether `kind` asks for a layout at a height.
bool cold_gives_height(const struct question_kind *kind);
bool asking_simple_tree_has_builtin_solver(struct asking_simple_tree *self, enum solver solver);
struct frame_answer_layout_refusal_result_option asking_simple_tree_try_ask_inline(struct asking_simple_tree *self, struct job_work *work, const struct job_question *q, struct cache_input input, struct job_budget *budget);
// ---- layout/api/src/job/cold/observations.rs ---------------------------------------------------

uint64_t asking_simple_tree_drain_cold_observations(struct asking_simple_tree *self, struct job_work *work, struct fragment_id_cache_kind_pair arg2, struct u64_option joins);
// Whether a fast run of `node` recorded less of a child than it read of it. An edit below such a
// child goes on to `node`.
bool asking_simple_tree_leaves_gaps(const struct asking_simple_tree *self, struct node_key node);
// Records what the boxes of a cold pass asked.
void asking_simple_tree_apply_records(struct asking_simple_tree *self, struct cold_obs_list records, struct runs_shared shared);
// ---- layout/api/src/job/declined.rs ------------------------------------------------------------

// Whether `node`, or a box in it, was noted and no style or child has changed since.
bool job_state_is_misfit(struct job_state *self, struct layout_tree *tree, struct node_key node);
// Whether the fast path leaves out the box that `q` asks. A long list may still be patched, and
// what is in a box that keeps its width, as in `prev`, often needs no layout.
bool job_state_leaves_out(struct job_state *self, struct layout_tree *tree, const struct job_question *q, struct fragment_id_option prev);
// From the fourth decline in a row on, 1, 3, 7 and then 15 layouts are left out. The box, or what
// it holds, may have changed since.
void job_state_note_decline(struct job_state *self, struct node_key node);
// Whether an answer may hold a layout that a boundary has replaced.
bool job_state_any_patched(struct job_state *self);
// `asked` was declined for `misfit` in it. The boxes between them would be tried in turn, in this
// resize and the next, each time as far as `misfit`.
void job_state_note_misfit(struct job_state *self, struct layout_tree *tree, struct node_key misfit, struct node_key asked);
// ---- layout/api/src/job/registry.rs ------------------------------------------------------------

bool solver_registry_is_default(const struct solver_registry *self);
bool solver_registry_has_leaf_factory(const struct solver_registry *self);
struct solver_registry solver_registry_new(bool (*block)(struct node_key, const struct question_kind *, struct solver_frame **out, struct layout_refusal *error));
// Supply per-job options and services for the questions that need them.
struct solver_registry solver_registry_with_configured_factory(struct solver_registry self, struct solver_frame_mut_layout_refusal_result_option (*factory)(void *context, const struct job_question *), void *context);
void solver_registry_register_measured_leaves(struct solver_registry *self);
struct solver_frame_mut_layout_refusal_result_option solver_registry_configured_frame(const struct solver_registry *self, const struct job_question *q);
// Public for tests.
bool solver_registry_factory(const struct solver_registry *self, enum solver solver, struct node_key arg2, const struct question_kind *arg3, struct solver_frame **out, struct layout_refusal *error);
// Notes whether `solver`'s frames are the built-in ones, whose fast path answers for them.
bool registry_probe_builtin(const struct solver_registry *registry, struct job_state *state, enum solver solver, size_t slot);
// ---- layout/api/src/job/runs.rs ----------------------------------------------------------------

struct u64_option runs_shared_with(struct runs_shared self, uint64_t run);
// The space in which the parent measured the height of the child's content.
struct constraint_space cold_obs_content_space(const struct cold_obs *self, const struct fragment_arena *arena);
// The layout that measured the height of a box's content. The box has no height of its own, so a
// layout without one answers for that.
struct fragment_id_option asking_simple_tree_content_layout(const struct asking_simple_tree *self, const struct cold_obs *rec);
// What `Shared` holds for a pass that counted on from `base`. `own` is the pass's own run and the
// serial it shares. A run also shares one with the run that measured the box, where that is
// known, and so do the runs of a child in both.
struct u64_list_fragment_id_fragment_id_pair_set_pair asking_simple_tree_shared_runs(const struct asking_simple_tree *self, struct cold_obs_list records, uint64_t base, struct u64_u64_pair_option own, struct fragment_id_u64_pair_list measured);
// ---- layout/api/src/job/shaping.rs -------------------------------------------------------------

// The bytes of a paragraph one poll compares with the cached text of its hash.
enum : size_t { SHAPING_TEXT_A_POLL = 65536 };
// Attach a session-local synchronous shaper used by transactional revalidation when a Tier-2
// inline frame requests glyph shaping (`LLP 1186.003` D4). Leaving this `None` preserves the
// Tier-1 `UnlinkedSolver("shaping")` refusal.
void layout_job_set_shaper(struct layout_job *self, struct shaper *shaper);
// Borrow interned line records from the job's fragment arena.
struct slice layout_job_with_lines(struct layout_job *self, struct lines_id id, struct slice (*read)(void *context, struct line_record_list), void *context);
// Resolve a `FrameStep::Shape` synchronously through the session-local shaper. Returns `false`
// when no shaper is linked so callers emit `UnlinkedSolver("shaping")`.
bool layout_job_shape_sync(struct layout_job *self, struct job_work *w, struct node_key_shape_input_pair_list inputs);
bool job_state_trim_post_burst(struct job_state *self);
// ---- layout/api/src/job/widths.rs --------------------------------------------------------------

// The most memos that keep their room.
enum : size_t { WIDTH_MEMOS_KEPT = 1024 };
struct bool_min_max_sizes_pair_option width_memos_get(struct width_memos *self, struct node_key node);
// Whether this run, or the edit it lays out, found no widths for `node`.
bool width_memos_refused(struct width_memos *self, struct node_key node);
void width_memos_insert(struct width_memos *self, struct node_key node, bool max_only, struct min_max_sizes sizes);
void width_memos_remove(struct width_memos *self, struct node_key node);
// Keeps what is known of a box around an edited leaf only for `before_edit`.
void width_memos_set_aside(struct width_memos *self, struct node_key node);
void width_memos_hold_again(struct width_memos *self, struct node_key node);
struct bool_min_max_sizes_pair_option width_memos_before_edit(struct width_memos *self, struct node_key node);
// Starts another run.
void width_memos_forget(struct width_memos *self, const struct fragment_arena *arena);
void width_memos_retire(struct width_memos *self, const struct fragment_arena *arena);
// The content widths of `child` that `find` gives, which an edit keeps for the next. They must
// depend on nothing but the box and what it holds. As from `try_widths`, a minimum not over
// `enough` may be too large, and `widest` leaves it out.
struct min_max_sizes_option cold_context_kept_widths(struct cold_context *self, struct node_key child, struct layout_unit enough, bool widest, struct min_max_sizes_option (*find)(void *context, struct cold_context *), void *context);
// Whether the fast path gives the widths of `node` without records of the boxes inside, so that
// an edit of one of those asks `node` again. Asked alone, for such an edit, it does so until an
// edit leaves the widths as they were.
bool asking_simple_tree_answers_unrecorded(const struct asking_simple_tree *self, struct job_work *work, struct node_key node);
// Notes whether `node` read its own widths `unrecorded`, for a layout whose record does not hold
// that question. Returns whether there is a record to note it in.
bool asking_simple_tree_note_own_widths(struct asking_simple_tree *self, struct node_key node, bool unrecorded);
// The widths of `node` came without records of the boxes inside.
void asking_simple_tree_note_unrecorded_widths(struct asking_simple_tree *self, struct node_key node);
// The widths of `node` from the fast path alone, which records nothing. With `keep`, they are its
// memo.
struct min_max_sizes_option layout_job_widths_alone(struct layout_job *self, struct node_key node, enum solver solver, struct intrinsic_input input, bool keep);
// ---- layout/api/src/job_tree.rs ----------------------------------------------------------------

struct node_key_list *simple_tree_removed_nodes(struct simple_tree *self);
struct epoch simple_tree_tree_mutations_begin_turn(struct simple_tree *self);
struct epoch simple_tree_tree_mutations_turn(struct simple_tree *self);
void simple_tree_tree_mutations_touch_local(struct simple_tree *self, struct node_key node);
// ---- layout/api/src/lanes.rs -------------------------------------------------------------------

// Stride (in in-flow items) between saved Grid Lanes checkpoints.
enum : size_t { LANE_CHECKPOINT_STRIDE = 32 };
// Chunk size for persistent `LaneItemList` storage (O(1) tail append & point update).
enum : size_t { LANE_CHUNK_SIZE = 64 };
struct lane_item_list lane_item_list_with_capacity(size_t cap);
size_t lane_item_list_len(const struct lane_item_list *self);
struct lane_item_record_option lane_item_list_get(const struct lane_item_list *self, size_t index);
void lane_item_list_push(struct lane_item_list *self, struct lane_item_record item);
void lane_item_list_set(struct lane_item_list *self, size_t index, struct lane_item_record item);
struct lanes_record *node_key_lanes_record_shared_map_lanes_table_get(struct node_key_lanes_record_shared_map self, struct node_key node);
void node_key_lanes_record_shared_map_lanes_table_put(struct node_key_lanes_record_shared_map *self, struct node_key node, struct lanes_record *record);
struct node_key_list node_key_lanes_record_shared_map_containers(struct node_key_lanes_record_shared_map self);
bool node_key_lanes_record_shared_map_pop_one(struct node_key_lanes_record_shared_map *self);
// Saved incremental Grid Lanes placement record for `node`, if any.
struct lanes_record *fragment_arena_lanes_record(const struct fragment_arena *self, struct node_key node);
// Replaces or removes `node`'s incremental Grid Lanes record.
void fragment_arena_set_lanes_record(const struct fragment_arena *self, struct node_key node, struct lanes_record *record);
// ---- layout/api/src/leaf.rs --------------------------------------------------------------------

extern const struct layout_unit LEAF_ZERO;
struct measure_leaf_mut_option measured_leaves_get(struct measured_leaves *self, struct node_key node);
void measured_leaves_set(struct measured_leaves *self, struct node_key node, struct measure_leaf_mut_option entry);
struct measure_leaf *measured_leaves_saved(struct measured_leaves *self, size_t i);
bool measured_leaves_save(struct measured_leaves *self, struct node_key node);
void measured_leaves_restore(struct measured_leaves *self, struct node_key node, bool was_present);
bool measured_leaves_retire_saved(struct measured_leaves *self);
void measured_leaves_clear_saved(struct measured_leaves *self, size_t keep);
// Replace an existing measured leaf's source without walking ancestor epochs. Returns `true` when
// table membership (and therefore `SubtreeDeps`) did not change, so only `node`'s local epoch was
// bumped.
bool simple_tree_replace_measured_leaf_local(struct simple_tree *self, struct node_key node, struct measure_leaf *source);
// The source posted for `node`'s current inputs, if any.
struct measure_leaf *simple_tree_measured_leaf(struct simple_tree *self, struct node_key node);
// Project the formatting parent's offer into the question before cache lookup.
bool leaf_apply_block_offer(struct layout_tree *tree, struct node_key node, struct constraint_space *space, struct layout_refusal *error);
struct solver_frame *leaf_frame(const struct question_kind *kind, struct measure_leaf *source);
bool leaf_answer_inline(const struct question_kind *kind, struct measure_leaf *source, const struct step_context *ctx, struct epoch epoch, struct layout_pages_pages_leaf_memo *memos, struct job_budget *budget, struct frame_answer *out, struct layout_refusal *error);
bool leaf_read_memoized_miss(struct measure_leaf *source, const struct step_context *ctx, struct env_revision env, struct epoch epoch, struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *memos, struct leaf_metrics *out, struct layout_refusal *error);
// Whether lines that reach past the box show there.
bool leaf_shows_overflow(struct measure_leaf *source, struct layout_tree *tree, struct node_key node);
// The inline size from which a memoized answer holds. Below its longest line, text that shows
// reaches past the box by another amount at each size.
struct layout_unit_option leaf_invariant_from(struct measure_leaf *source, struct layout_tree *tree, struct node_key node, struct layout_unit line);
// Measures a leaf that `is_simple_leaf` accepts, using the session `LeafMemo` cache. Returns
// `(min_w, max_w, nat_h, baseline)` (with `min_w == max_w == w` when `known[0]` is `Some(w)`), or
// `None` for text that shows outside its box: only the general solver reports its overflow.
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option leaf_measure_leaf_cached(struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env, struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *leaf_memos);
// The content size of an image whose host gives its natural size and ratio. A size that is `None`
// follows from the other, or both are natural.
struct layout_unit_x2_option leaf_measure_image(struct measure_leaf *src, struct layout_unit_option_x2 known);
// The answer for an image with an automatic size. The general solver has to find what the natural
// size of an image with two sizes decides.
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option leaf_measure_open_image(const struct style_box_style *s, struct measure_leaf *src, struct layout_unit_option_x2 known);
// A `natural_block_is_final()` leaf's unconstrained `(min_w, max_w, nat_h, baseline)`, with
// `min_w` only when it is known without a host question: a source that answers `unwrapped_text()`
// is asked for no minimum, and an invalid answer refuses. Any other source is measured in full.
bool leaf_measure_leaf_natural(struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env, struct layout_pages_pages_leaf_memo *leaf_memos, struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option *out, enum leaf_failure *error);
bool leaf_constraints_new(const struct style_box_style *style, const struct constraint_space *space, struct layout_unit_x2 edges, const struct calc_table *calc, bool intrinsic_query, struct layout_unit_option content_block, struct leaf_constraints *out, enum unit_diagnostic *error);
bool leaf_read_memoized(struct measure_leaf *source, const struct step_context *ctx, struct env_revision env, struct epoch epoch, struct layout_unit_option_x2 known, bool allow_definite_reuse, struct layout_pages_pages_leaf_memo *memos, struct leaf_metrics *out, struct layout_refusal *error);
bool leaf_read(struct measure_leaf *source, const struct step_context *ctx, struct layout_unit_option_x2 known, struct leaf_metrics *out, struct layout_refusal *error);
bool leaf_check_unsupported_measurement(const struct style_text_style *text, struct writing writing, struct layout_refusal *error);
bool leaf_answer(struct measure_leaf *source, const struct constraint_space *space, struct leaf_query query, const struct step_context *ctx, struct epoch epoch, struct layout_pages_pages_leaf_memo *memos, struct job_budget *budget, struct frame_answer *out, struct layout_refusal *error);
// The border-box height of the leaf at its used width, which its `min-content` and other keyword
// limits in the block axis refer to (CSS Sizing 3 §5.2).
bool leaf_content_block(struct measure_leaf *source, const struct constraint_space *space, const struct step_context *ctx, struct epoch epoch, struct layout_pages_pages_leaf_memo *memos, struct job_budget *budget, struct layout_unit *out, struct layout_refusal *error);
bool leaf_answer_complex(struct measure_leaf *source, const struct constraint_space *space, bool intrinsic_query, const struct step_context *ctx, const struct style_box_style *style, struct layout_unit_x4 padding, struct layout_unit_x2 edges, struct layout_unit_x2 min, struct layout_unit_x2 max, struct layout_unit_option_x2 known, struct ratio_aspect_ratio_option authored, struct leaf_metrics answer, struct job_budget *_budget, struct frame_answer *out, struct layout_refusal *error);
// The box with the lines that reach past it. A line wider than the box starts at the box's start
// edge (CSS Text 3 §6.1).
struct layout_rect leaf_text_overflow(const struct style_box_style *style, struct layout_size size, struct layout_unit_x3 arg2, const struct leaf_metrics *measured);
struct frame_answer leaf_fragment(const struct step_context *ctx, const struct constraint_space *space, const struct style_box_style *style, struct layout_unit_x4 arg3, struct layout_unit_x2 size, const struct leaf_metrics *measured, struct layout_unit_option known_block);
struct frame_step leaf_frame_step(struct leaf_frame *self, struct step_context *ctx, struct job_budget *budget);
// ---- layout/api/src/leaf/memo.rs ---------------------------------------------------------------

bool memo_baseline_safe(int32_t baseline, int32_t cap, struct layout_unit_option req_h);
struct layout_unit_option memo_baseline(int32_t baseline);
struct leaf_metrics_option memo_lookup_memo(const struct leaf_memo *memo, struct measure_leaf *source, struct layout_unit_option_x2 known, bool allow_definite_reuse);
void memo_record_memo(struct leaf_memo *memo, struct layout_unit_option_x2 known, const struct leaf_metrics *m, struct layout_unit_option inv);
struct leaf_memo *layout_pages_pages_leaf_memo_current(struct layout_pages_pages_leaf_memo *self, struct node_key node, struct epoch epoch, struct env_revision env);
// The `(min_w, max_w)` of a `natural_block_is_final()` leaf. A text no wider than `enough`
// unwrapped is not asked for its minimum, and `min_w` is then its unwrapped width.
struct layout_unit_layout_unit_pair_option memo_measure_leaf_over(struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env, struct layout_unit enough, struct layout_pages_pages_leaf_memo *leaf_memos);
// `unwrapped_text()`, checked.
bool memo_unwrapped(struct measure_leaf *src, struct layout_unit_x3_option *out, enum leaf_failure *error);
void memo_record_unwrapped(struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct epoch epoch, struct env_revision env, struct layout_unit_x3 arg5, struct layout_pages_pages_leaf_memo *leaf_memos);
// ---- layout/api/src/leaf/metrics.rs ------------------------------------------------------------

bool leaf_sizing_is_replaced(struct leaf_sizing self);
bool leaf_sizing_ratio_from_host(struct leaf_sizing self);
struct leaf_metrics leaf_metrics_fixed(struct layout_unit_x2 size);
void leaf_metrics_compress(struct leaf_metrics *self, struct layout_tree *tree, struct node_key node);
// How far the lines reach across. One within a unit of its offer fits.
struct layout_unit leaf_metrics_reach(const struct leaf_metrics *self);
// Whether lines reach past the box.
bool leaf_metrics_overflows(const struct leaf_metrics *self);
bool leaf_metrics_cacheable(const struct leaf_metrics *self, struct layout_unit_option width);
bool leaf_metrics_valid(const struct leaf_metrics *self, struct layout_unit_option_x2 known);
struct layout_unit_x2_option metrics_ratio_components(double ratio, struct layout_unit_x2 size);
bool metrics_transfer_natural(double ratio, struct layout_unit_x2_option components, size_t axis, struct layout_unit from, struct layout_unit *out, enum unit_diagnostic *error);
bool leaf_metrics_measure(const struct leaf_metrics *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);
// ---- layout/api/src/leaf/simple.rs -------------------------------------------------------------

// Whether `measure_simple_leaf` can measure the leaf. An image is one only with both of its sizes
// given: its natural size and ratio then decide nothing.
bool simple_is_simple_leaf(const struct style_box_style *style, struct measure_leaf *source);
// Whether the natural size and the ratio of an absolute image decide nothing, whatever its limits
// are. Percentages resolve against its containing block, whose size is known, and
// `BoxStyle::is_simple_absolute_but_for_alignment` leaves out keywords and ratios.
bool simple_is_absolute_image_of_given_size(const struct style_box_style *style, struct measure_leaf *source);
// Measure a horizontal leaf that `is_simple_leaf` accepts, or an image of given width. A leaf
// with a ratio in its style needs a width of its own, and no limits to an automatic height. The
// returned size includes the edges. The baseline is relative to the content.
struct layout_unit_x2_layout_unit_option_height_proof_triple_option simple_measure_simple_leaf(struct layout_tree *tree, struct node_key node, struct measure_leaf *src, const struct constraint_space *space, struct layout_unit_x2 edges, struct layout_pages_pages_leaf_memo *memos);
// ---- layout/api/src/lib.rs ---------------------------------------------------------------------

struct default_hasher default_hasher_new(void);
void default_hasher_mix(struct default_hasher *self, uint64_t v);
struct default_hasher default_hasher_default(void);
void default_hasher_write_u8(struct default_hasher *self, uint8_t i);
void default_hasher_write_i32(struct default_hasher *self, int32_t i);
void default_hasher_write_u32(struct default_hasher *self, uint32_t i);
void default_hasher_write_u64(struct default_hasher *self, uint64_t i);
void default_hasher_write_usize(struct default_hasher *self, size_t i);
// ---- layout/api/src/lines.rs -------------------------------------------------------------------

struct u32_x6 line_glyph_words(const struct line_glyph *self);
bool line_glyph_equal(const struct line_glyph *self, const struct line_glyph *other);
// The glyphs of `record`, the next to be added, that are not yet, `left` of them at most: written
// glyphs do not change.
void lines_hash_add_glyphs(struct lines_hash *self, const struct line_record *record, size_t *left);
// What is left of `record`, the next to be added, `left` parts of it at most, and whether that
// completes it. A part is a glyph, a glyphless interval or an atomic, and the record's other
// fields are two: a record of any length is added a bounded part at a time, and no call adds one
// whole.
bool lines_hash_add_part(struct lines_hash *self, const struct line_record *record, size_t *left);
// The complete records added so far.
size_t lines_hash_lines(const struct lines_hash *self);
// Whether no part of any record has been added.
bool lines_hash_is_empty(const struct lines_hash *self);
uint64_t lines_hash_finish(const struct lines_hash *self);
struct line_intern line_intern_new(struct line_record_list records, const struct lines_hash *hash);
struct line_intern line_intern_with(struct line_record_list records, uint64_t hash, struct lines_hash *hashing);
// Whether `arena` is the one the lookup began in. The arena is held weakly: its place is not
// given to another while the lookup names it.
bool line_intern_began_in(struct line_intern *self, struct fragment_storage *arena);
// Takes the hash of lines offered without one, `left` parts at most; whether it is taken.
bool line_intern_hash(struct line_intern *self, size_t *left);
// The offered lines of a lookup that has not stored them: before it ends, or when it found an
// equal list. Their owner releases them a line at a time.
struct line_record_list_option line_intern_into_records(struct line_intern self);
struct line_record_list_option line_intern_take_records(struct line_intern *self);
struct bool_option line_intern_own_compare(struct line_intern *self, struct line_record_list other, size_t *left);
void line_intern_drop(struct line_intern *self);
#define LINES_ID_U32_KEY true
unsigned __int128 lines_id_slot(struct lines_id self);
// One charge a call, whatever budget the call is offered: 256 parts hashed or compared (LLP 1186
// §3.1).
struct lines_id_option interned_lines_poll(struct interned_lines *self, struct line_intern *lookup, struct job_budget *budget);
struct line_record_list *interned_lines_records(struct interned_lines *self, uint32_t id);
void interned_lines_retain(struct interned_lines *self, uint32_t id);
struct fragment_steps *interned_lines_release(struct interned_lines *self, uint32_t id);
void inline_cache_slot_evict_node(struct inline_cache_slot *self, struct node_key node, const struct fragment_arena *arena);
void inline_cache_slot_close(struct inline_cache_slot *self, const struct fragment_arena *arena);
// ---- layout/api/src/natural.rs -----------------------------------------------------------------

// The natural-height probe has no row basis. Stretch sizes and limits depend on that basis in the
// same way as percentages.
bool natural_row_basis_independent(struct subtree_deps deps);
// Whether a box in `node`'s subtree can resolve a percentage or calc length along `axis`. The
// summary counts a `flex-basis` along the item's own direction and not its parent's, so an item
// of a column can read a height that the summary counts as a width.
bool natural_may_read_basis(struct layout_tree *tree, struct node_key node, size_t axis);
bool natural_info_may_read_basis(const struct node_info *info, size_t axis);
// Whether a percentage that the summary counts as a width can be the `flex-basis` of a column's
// item.
bool natural_may_hold_column_basis(const struct node_info *info);
// Whether an item of a column asks for the space its siblings leave, from a basis of `0%`. The
// only growing one takes it whether that basis is its content height or zero.
bool natural_fills_column(const struct style_box_style *s, const struct calc_table *calc);
// Whether the only item of a column that is as tall as its content (`keeps_item_full`) has the
// same height from its `height: 100%` as without it, and nothing else of it reads the column's.
bool natural_is_full_height(const struct style_box_style *s);
// Whether nothing makes the column `s` taller than its content: one that grows in its own column
// can be.
bool natural_keeps_item_full(const struct style_box_style *s);
// Whether `s`'s own block-axis properties read its parent's block percentage/calc basis,
// attributing `flex_basis` to the parent's main axis rather than `s.flex_direction`.
bool natural_own_reads_block_basis(const struct style_box_style *s, bool parent_col_flex, const struct calc_table *calc);
struct bool_option parent_cached(struct parent self, struct node_key node);
void parent_record(struct parent self, struct node_key node, bool value);
bool natural_height_item(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node, const struct style_box_style *s);
// Natural-height invariance for a column flex item. When `s` is inflexible (`flex-grow: 0;
// flex-shrink: 0`), its own non-intrinsic `min-height`/`max-height` bounds resolve identically in
// a single `Layout` pass with `ignore_own_bounds[1] = false`.
bool natural_height_column_item(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node, const struct style_box_style *s, bool wide, uint16_t walk_budget);
bool natural_grid_item(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node, const struct style_box_style *s);
bool natural_style_natural_ok(const struct style_box_style *s, const struct calc_table *calc, struct subtree_deps deps);
bool natural_reusable(struct layout_tree *tree, struct parent parent, struct node_key node, const struct style_box_style *s, bool allow_own_bounds, bool wide, uint16_t walk_budget);
bool natural_box(struct layout_tree *tree, struct parent parent, struct node_key node, const struct style_box_style *s, uint8_t depth, uint16_t *budget, bool allow_min, bool wide, bool is_root, bool parent_col_flex);
// Whether an item's margin can be negative. It can take a wrapping row's max-content sum below
// the min-content width of its widest item, which bounds it, so the row's max-content width then
// reads both.
bool natural_has_negative_margin(struct layout_tree *tree, struct node_key_list items);
bool natural_in_flow(const struct style_box_style *s);
bool natural_wraps_as_column(const struct style_box_style *s);
// Whether the lines of a wrapping column, measured while its percentages do not resolve, can
// break elsewhere at the height it is given: by a percentage maximum or, as a percentage minimum
// has it fit its content height again, at that height.
bool natural_breaks_by_percentage(struct layout_tree *tree, const struct node_info *info, const struct calc_table *calc);
// Whether a wrapping column is in the flow of `node`, itself included. A search that finds none
// keeps that for every box it looked into, so that all searches together look into each once.
bool natural_holds_wrapping_column(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node);
// Whether `breaks_at_own_height` holds for a wrapping column in the flow of `node`.
bool natural_breaks_at_content_height(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node);
// Whether the height of `node`, once definite, can widen a box with a ratio in it, or give a grid
// more rows and so fewer columns. Rows, grids and columns pass their height on, a column only to
// its rows and grids and to an item whose own height reads it. A block passes on none. With
// `laid_out`, in the layout of `node`, where a grid's width can be given. `arena` keeps the
// answers.
bool natural_stretches_a_ratio(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node, bool laid_out);
// Whether the general solver may lay out `node`, or a box in it, in another way once its content
// height is definite, for a reason that `stands_at_content_height` does not look for: `node` is
// or holds a box that can change (`stays_at_its_height`), or a text with properties of its own.
// `style_natural_ok` allows none of these.
bool natural_may_change_at_content_height(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node);
// Whether the content of `node`, laid out at its content height, is the same once that height is
// definite. A box that keeps an item's layout at a height it then gives the item goes by this, or
// by a rule such as `natural_height_item`, which can keep more: this one also counts a wrapping
// column in a box of fixed height. An edit inside the item asks this again.
bool natural_stands_at_content_height(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node);
// Whether the content width of `node` is the same whatever height it is given.
bool natural_keeps_content_width(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node);
// Whether an item can be shorter in its layout than while its content width is found, which
// counts percentages as nothing. A minimum of its own can widen it. As in Chromium, an item whose
// own width or maximum width is a percentage also counts where a box inside that gets less than
// its content width, by a percentage or a flex basis, or grows from a width of its own, can make
// another taller, or itself by a percentage padding. So does every item that is lower by a ratio
// where it gets less than its content width. A margin of a negative percentage takes from the
// height too.
bool natural_percentages_shorten_items(struct layout_tree *tree, struct node_key_list items);
// ---- layout/api/src/pages.rs -------------------------------------------------------------------

#define U32_U32_KEY true
unsigned __int128 u32_slot(uint32_t self);
#define FRAGMENT_ID_U32_KEY true
unsigned __int128 fragment_id_slot(struct fragment_id self);
#define NODE_KEY_U32_KEY false
unsigned __int128 node_key_slot(struct node_key self);
#define SCENE_KEY_U32_KEY false
unsigned __int128 node_key_u32_pair_slot(struct node_key_u32_pair self);
enum : size_t { PAGES_PER_CHUNK = 256 };
struct layout_pages_pages_u32 layout_pages_pages_u32_default(void);
struct layout_pages_pages_u64 layout_pages_pages_u64_default(void);
struct layout_pages_pages_bookmark_box layout_pages_pages_bookmark_box_default(void);
struct layout_pages_pages_measure_leaf_mut layout_pages_pages_measure_leaf_mut_default(void);
struct layout_pages_pages_leaf_memo layout_pages_pages_leaf_memo_default(void);
struct layout_pages_pages_node_cache layout_pages_pages_node_cache_default(void);
struct layout_pages_pages_declined layout_pages_pages_declined_default(void);
struct layout_pages_pages_lines_entry layout_pages_pages_lines_entry_default(void);
struct layout_pages_pages_receipt_edge layout_pages_pages_receipt_edge_default(void);
struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_default(void);
struct layout_pages_pages_u64_u32_pair layout_pages_pages_u64_u32_pair_default(void);
struct layout_pages_pages_u64_u8_list_size_triple layout_pages_pages_u64_u8_list_size_triple_default(void);
struct layout_pages_pages_u64_constraint_space_size_triple layout_pages_pages_u64_constraint_space_size_triple_default(void);
struct layout_pages_pages_u64_exclusion_space_size_triple layout_pages_pages_u64_exclusion_space_size_triple_default(void);
struct layout_pages_pages_fragment_u32_pair layout_pages_pages_fragment_u32_pair_default(void);
struct layout_pages_pages_space_id_solver_fragment_id_triple layout_pages_pages_space_id_solver_fragment_id_triple_default(void);
struct layout_pages_pages_epoch_u64_u8_triple layout_pages_pages_epoch_u64_u8_triple_default(void);
struct layout_pages_pages_fragment_id_node_key_list_pair layout_pages_pages_fragment_id_node_key_list_pair_default(void);
struct size_size_pair_option page_index_place(const struct page_index *self, unsigned __int128 slot);
struct u32_option layout_pages_pages_u32_get(struct layout_pages_pages_u32 *self, unsigned __int128 key);
struct u64_option layout_pages_pages_u64_get(struct layout_pages_pages_u64 *self, unsigned __int128 key);
struct bookmark *layout_pages_pages_bookmark_box_own_get(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key);
struct measure_leaf_mut_option layout_pages_pages_measure_leaf_mut_get(struct layout_pages_pages_measure_leaf_mut *self, unsigned __int128 key);
const struct leaf_memo *layout_pages_pages_leaf_memo_get(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key);
const struct node_cache *layout_pages_pages_node_cache_get(struct layout_pages_pages_node_cache *self, unsigned __int128 key);
struct declined_option layout_pages_pages_declined_get(struct layout_pages_pages_declined *self, unsigned __int128 key);
const struct lines_entry *layout_pages_pages_lines_entry_get(struct layout_pages_pages_lines_entry *self, unsigned __int128 key);
const struct receipt_edge *layout_pages_pages_receipt_edge_get(struct layout_pages_pages_receipt_edge *self, unsigned __int128 key);
struct u32_bool_min_max_sizes_pair_option_pair_option layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self, unsigned __int128 key);
struct u64_u32_pair_option layout_pages_pages_u64_u32_pair_get(struct layout_pages_pages_u64_u32_pair *self, unsigned __int128 key);
const struct u64_u8_list_size_triple *layout_pages_pages_u64_u8_list_size_triple_get(struct layout_pages_pages_u64_u8_list_size_triple *self, unsigned __int128 key);
const struct u64_constraint_space_size_triple *layout_pages_pages_u64_constraint_space_size_triple_get(struct layout_pages_pages_u64_constraint_space_size_triple *self, unsigned __int128 key);
const struct u64_exclusion_space_size_triple *layout_pages_pages_u64_exclusion_space_size_triple_get(struct layout_pages_pages_u64_exclusion_space_size_triple *self, unsigned __int128 key);
const struct fragment_u32_pair *layout_pages_pages_fragment_u32_pair_get(struct layout_pages_pages_fragment_u32_pair *self, unsigned __int128 key);
const struct space_id_solver_fragment_id_triple *layout_pages_pages_space_id_solver_fragment_id_triple_get(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key);
struct epoch_u64_u8_triple_option layout_pages_pages_epoch_u64_u8_triple_get(struct layout_pages_pages_epoch_u64_u8_triple *self, unsigned __int128 key);
const struct fragment_id_node_key_list_pair *layout_pages_pages_fragment_id_node_key_list_pair_get(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key);
uint32_t *layout_pages_pages_u32_get_mut(struct layout_pages_pages_u32 *self, unsigned __int128 key);
uint64_t *layout_pages_pages_u64_get_mut(struct layout_pages_pages_u64 *self, unsigned __int128 key);
struct bookmark *layout_pages_pages_bookmark_box_own_get_mut(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key);
struct measure_leaf **layout_pages_pages_measure_leaf_mut_get_mut(struct layout_pages_pages_measure_leaf_mut *self, unsigned __int128 key);
struct leaf_memo *layout_pages_pages_leaf_memo_get_mut(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key);
struct node_cache *layout_pages_pages_node_cache_get_mut(struct layout_pages_pages_node_cache *self, unsigned __int128 key);
struct declined *layout_pages_pages_declined_get_mut(struct layout_pages_pages_declined *self, unsigned __int128 key);
struct lines_entry *layout_pages_pages_lines_entry_get_mut(struct layout_pages_pages_lines_entry *self, unsigned __int128 key);
struct receipt_edge *layout_pages_pages_receipt_edge_get_mut(struct layout_pages_pages_receipt_edge *self, unsigned __int128 key);
struct u32_bool_min_max_sizes_pair_option_pair *layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get_mut(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self, unsigned __int128 key);
struct u64_u32_pair *layout_pages_pages_u64_u32_pair_get_mut(struct layout_pages_pages_u64_u32_pair *self, unsigned __int128 key);
struct u64_u8_list_size_triple *layout_pages_pages_u64_u8_list_size_triple_get_mut(struct layout_pages_pages_u64_u8_list_size_triple *self, unsigned __int128 key);
struct u64_constraint_space_size_triple *layout_pages_pages_u64_constraint_space_size_triple_get_mut(struct layout_pages_pages_u64_constraint_space_size_triple *self, unsigned __int128 key);
struct u64_exclusion_space_size_triple *layout_pages_pages_u64_exclusion_space_size_triple_get_mut(struct layout_pages_pages_u64_exclusion_space_size_triple *self, unsigned __int128 key);
struct fragment_u32_pair *layout_pages_pages_fragment_u32_pair_get_mut(struct layout_pages_pages_fragment_u32_pair *self, unsigned __int128 key);
struct space_id_solver_fragment_id_triple *layout_pages_pages_space_id_solver_fragment_id_triple_get_mut(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key);
struct epoch_u64_u8_triple *layout_pages_pages_epoch_u64_u8_triple_get_mut(struct layout_pages_pages_epoch_u64_u8_triple *self, unsigned __int128 key);
struct fragment_id_node_key_list_pair *layout_pages_pages_fragment_id_node_key_list_pair_get_mut(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key);
// `get` as one body for each table and key: for a caller off a solver's path, which then holds a
// call and not the lookup.
struct bookmark *layout_pages_pages_bookmark_box_find(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key);
// `get_mut` as one body for each table and key.
struct bookmark *layout_pages_pages_bookmark_box_find_mut(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key);
uint32_t *layout_pages_pages_u32_get_or_insert_with(struct layout_pages_pages_u32 *self, unsigned __int128 key, uint32_t (*make)(void *context), void *context);
struct leaf_memo *layout_pages_pages_leaf_memo_get_or_insert_with(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key, struct leaf_memo (*make)(void *context), void *context);
struct node_cache *layout_pages_pages_node_cache_get_or_insert_with(struct layout_pages_pages_node_cache *self, unsigned __int128 key, struct node_cache (*make)(void *context), void *context);
struct declined *layout_pages_pages_declined_get_or_insert_with(struct layout_pages_pages_declined *self, unsigned __int128 key, struct declined (*make)(void *context), void *context);
struct lines_entry *layout_pages_pages_lines_entry_get_or_insert_with(struct layout_pages_pages_lines_entry *self, unsigned __int128 key, struct lines_entry (*make)(void *context), void *context);
struct u64_u32_pair *layout_pages_pages_u64_u32_pair_get_or_insert_with(struct layout_pages_pages_u64_u32_pair *self, unsigned __int128 key, struct u64_u32_pair (*make)(void *context), void *context);
bool layout_pages_pages_u32_contains_key(struct layout_pages_pages_u32 *self, unsigned __int128 key);
bool layout_pages_pages_u64_contains_key(struct layout_pages_pages_u64 *self, unsigned __int128 key);
bool layout_pages_pages_node_cache_contains_key(struct layout_pages_pages_node_cache *self, unsigned __int128 key);
bool layout_pages_pages_space_id_solver_fragment_id_triple_contains_key(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key);
bool layout_pages_pages_fragment_id_node_key_list_pair_contains_key(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key);
struct u64_option layout_pages_pages_u64_insert(struct layout_pages_pages_u64 *self, unsigned __int128 key, uint64_t value);
struct bookmark *layout_pages_pages_bookmark_box_own_insert(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key, struct bookmark *value);
struct measure_leaf_mut_option layout_pages_pages_measure_leaf_mut_insert(struct layout_pages_pages_measure_leaf_mut *self, unsigned __int128 key, struct measure_leaf *value);
struct leaf_memo_option layout_pages_pages_leaf_memo_insert(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key, struct leaf_memo value);
struct node_cache_option layout_pages_pages_node_cache_insert(struct layout_pages_pages_node_cache *self, unsigned __int128 key, struct node_cache value);
struct u32_bool_min_max_sizes_pair_option_pair_option layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_insert(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self, unsigned __int128 key, struct u32_bool_min_max_sizes_pair_option_pair value);
struct u64_constraint_space_size_triple_option layout_pages_pages_u64_constraint_space_size_triple_insert(struct layout_pages_pages_u64_constraint_space_size_triple *self, unsigned __int128 key, struct u64_constraint_space_size_triple value);
struct u64_exclusion_space_size_triple_option layout_pages_pages_u64_exclusion_space_size_triple_insert(struct layout_pages_pages_u64_exclusion_space_size_triple *self, unsigned __int128 key, struct u64_exclusion_space_size_triple value);
struct space_id_solver_fragment_id_triple_option layout_pages_pages_space_id_solver_fragment_id_triple_insert(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key, struct space_id_solver_fragment_id_triple value);
struct epoch_u64_u8_triple_option layout_pages_pages_epoch_u64_u8_triple_insert(struct layout_pages_pages_epoch_u64_u8_triple *self, unsigned __int128 key, struct epoch_u64_u8_triple value);
struct fragment_id_node_key_list_pair_option layout_pages_pages_fragment_id_node_key_list_pair_insert(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key, struct fragment_id_node_key_list_pair value);
// Insert into a slot known to be empty (e.g., monotonic fragment ids) without zero-initializing
// and replacing a whole `Option<V>` on the stack.
void layout_pages_pages_receipt_edge_insert_fresh(struct layout_pages_pages_receipt_edge *self, unsigned __int128 key, struct receipt_edge value);
// Insert into a slot known to be empty, constructing the value directly inside the destination
// slot to avoid intermediate stack copies of large fragments.
void layout_pages_pages_receipt_edge_insert_fresh_with(struct layout_pages_pages_receipt_edge *self, unsigned __int128 key, struct receipt_edge (*make)(void *context), void *context);
// Insert into a slot known to be empty, constructing the value directly inside the destination
// slot to avoid intermediate stack copies of large fragments.
void layout_pages_pages_fragment_u32_pair_insert_fresh_with(struct layout_pages_pages_fragment_u32_pair *self, unsigned __int128 key, struct fragment_u32_pair (*make)(void *context), void *context);
struct u32_option layout_pages_pages_u32_remove(struct layout_pages_pages_u32 *self, unsigned __int128 key);
struct u64_option layout_pages_pages_u64_remove(struct layout_pages_pages_u64 *self, unsigned __int128 key);
struct bookmark *layout_pages_pages_bookmark_box_own_remove(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key);
struct measure_leaf_mut_option layout_pages_pages_measure_leaf_mut_remove(struct layout_pages_pages_measure_leaf_mut *self, unsigned __int128 key);
struct leaf_memo_option layout_pages_pages_leaf_memo_remove(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key);
struct node_cache_option layout_pages_pages_node_cache_remove(struct layout_pages_pages_node_cache *self, unsigned __int128 key);
struct declined_option layout_pages_pages_declined_remove(struct layout_pages_pages_declined *self, unsigned __int128 key);
struct lines_entry_option layout_pages_pages_lines_entry_remove(struct layout_pages_pages_lines_entry *self, unsigned __int128 key);
struct u32_bool_min_max_sizes_pair_option_pair_option layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_remove(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self, unsigned __int128 key);
struct u64_u32_pair_option layout_pages_pages_u64_u32_pair_remove(struct layout_pages_pages_u64_u32_pair *self, unsigned __int128 key);
struct u64_u8_list_size_triple_option layout_pages_pages_u64_u8_list_size_triple_remove(struct layout_pages_pages_u64_u8_list_size_triple *self, unsigned __int128 key);
struct u64_constraint_space_size_triple_option layout_pages_pages_u64_constraint_space_size_triple_remove(struct layout_pages_pages_u64_constraint_space_size_triple *self, unsigned __int128 key);
struct u64_exclusion_space_size_triple_option layout_pages_pages_u64_exclusion_space_size_triple_remove(struct layout_pages_pages_u64_exclusion_space_size_triple *self, unsigned __int128 key);
struct space_id_solver_fragment_id_triple_option layout_pages_pages_space_id_solver_fragment_id_triple_remove(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key);
struct epoch_u64_u8_triple_option layout_pages_pages_epoch_u64_u8_triple_remove(struct layout_pages_pages_epoch_u64_u8_triple *self, unsigned __int128 key);
struct fragment_id_node_key_list_pair_option layout_pages_pages_fragment_id_node_key_list_pair_remove(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key);
struct u32_option layout_pages_pages_u32_remove_if(struct layout_pages_pages_u32 *self, unsigned __int128 key, bool (*predicate)(void *context, uint32_t), void *context);
struct u64_option layout_pages_pages_u64_remove_if(struct layout_pages_pages_u64 *self, unsigned __int128 key, bool (*predicate)(void *context, uint64_t), void *context);
struct bookmark *layout_pages_pages_bookmark_box_remove_if(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key, bool (*predicate)(void *context, struct bookmark *), void *context);
struct measure_leaf_mut_option layout_pages_pages_measure_leaf_mut_remove_if(struct layout_pages_pages_measure_leaf_mut *self, unsigned __int128 key, bool (*predicate)(void *context, struct measure_leaf *), void *context);
struct leaf_memo_option layout_pages_pages_leaf_memo_remove_if(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key, bool (*predicate)(void *context, const struct leaf_memo *), void *context);
struct node_cache_option layout_pages_pages_node_cache_remove_if(struct layout_pages_pages_node_cache *self, unsigned __int128 key, bool (*predicate)(void *context, const struct node_cache *), void *context);
struct declined_option layout_pages_pages_declined_remove_if(struct layout_pages_pages_declined *self, unsigned __int128 key, bool (*predicate)(void *context, struct declined), void *context);
struct lines_entry_option layout_pages_pages_lines_entry_remove_if(struct layout_pages_pages_lines_entry *self, unsigned __int128 key, bool (*predicate)(void *context, const struct lines_entry *), void *context);
struct receipt_edge_option layout_pages_pages_receipt_edge_remove_if(struct layout_pages_pages_receipt_edge *self, unsigned __int128 key, bool (*predicate)(void *context, const struct receipt_edge *), void *context);
struct u32_bool_min_max_sizes_pair_option_pair_option layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_remove_if(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self, unsigned __int128 key, bool (*predicate)(void *context, struct u32_bool_min_max_sizes_pair_option_pair), void *context);
struct u64_u32_pair_option layout_pages_pages_u64_u32_pair_remove_if(struct layout_pages_pages_u64_u32_pair *self, unsigned __int128 key, bool (*predicate)(void *context, struct u64_u32_pair), void *context);
struct u64_u8_list_size_triple_option layout_pages_pages_u64_u8_list_size_triple_remove_if(struct layout_pages_pages_u64_u8_list_size_triple *self, unsigned __int128 key, bool (*predicate)(void *context, const struct u64_u8_list_size_triple *), void *context);
struct u64_constraint_space_size_triple_option layout_pages_pages_u64_constraint_space_size_triple_remove_if(struct layout_pages_pages_u64_constraint_space_size_triple *self, unsigned __int128 key, bool (*predicate)(void *context, const struct u64_constraint_space_size_triple *), void *context);
struct u64_exclusion_space_size_triple_option layout_pages_pages_u64_exclusion_space_size_triple_remove_if(struct layout_pages_pages_u64_exclusion_space_size_triple *self, unsigned __int128 key, bool (*predicate)(void *context, const struct u64_exclusion_space_size_triple *), void *context);
struct space_id_solver_fragment_id_triple_option layout_pages_pages_space_id_solver_fragment_id_triple_remove_if(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key, bool (*predicate)(void *context, const struct space_id_solver_fragment_id_triple *), void *context);
struct epoch_u64_u8_triple_option layout_pages_pages_epoch_u64_u8_triple_remove_if(struct layout_pages_pages_epoch_u64_u8_triple *self, unsigned __int128 key, bool (*predicate)(void *context, struct epoch_u64_u8_triple), void *context);
struct fragment_id_node_key_list_pair_option layout_pages_pages_fragment_id_node_key_list_pair_remove_if(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key, bool (*predicate)(void *context, const struct fragment_id_node_key_list_pair *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u32_option layout_pages_pages_u32_vacate_u32(struct layout_pages_pages_u32 *self, unsigned __int128 key, struct u32_option (*take)(void *context, struct u32_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u64_option layout_pages_pages_u64_vacate_u64(struct layout_pages_pages_u64 *self, unsigned __int128 key, struct u64_option (*take)(void *context, struct u64_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct bookmark *layout_pages_pages_bookmark_box_vacate_bookmark_box(struct layout_pages_pages_bookmark_box *self, unsigned __int128 key, struct bookmark *(*take)(void *context, struct bookmark **), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct measure_leaf_mut_option layout_pages_pages_measure_leaf_mut_vacate_measure_leaf_mut(struct layout_pages_pages_measure_leaf_mut *self, unsigned __int128 key, struct measure_leaf_mut_option (*take)(void *context, struct measure_leaf_mut_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct leaf_memo_option layout_pages_pages_leaf_memo_vacate_leaf_memo(struct layout_pages_pages_leaf_memo *self, unsigned __int128 key, struct leaf_memo_option (*take)(void *context, struct leaf_memo_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct node_cache_option layout_pages_pages_node_cache_vacate_node_cache(struct layout_pages_pages_node_cache *self, unsigned __int128 key, struct node_cache_option (*take)(void *context, struct node_cache_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct declined_option layout_pages_pages_declined_vacate_declined(struct layout_pages_pages_declined *self, unsigned __int128 key, struct declined_option (*take)(void *context, struct declined_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct lines_entry_option layout_pages_pages_lines_entry_vacate_lines_entry(struct layout_pages_pages_lines_entry *self, unsigned __int128 key, struct lines_entry_option (*take)(void *context, struct lines_entry_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct receipt_edge_option layout_pages_pages_receipt_edge_vacate_receipt_edge(struct layout_pages_pages_receipt_edge *self, unsigned __int128 key, struct receipt_edge_option (*take)(void *context, struct receipt_edge_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u32_bool_min_max_sizes_pair_option_pair_option layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_vacate_u32_bool_min_max_sizes_pair_option_pair(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self, unsigned __int128 key, struct u32_bool_min_max_sizes_pair_option_pair_option (*take)(void *context, struct u32_bool_min_max_sizes_pair_option_pair_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u64_u32_pair_option layout_pages_pages_u64_u32_pair_vacate_u64_u32_pair(struct layout_pages_pages_u64_u32_pair *self, unsigned __int128 key, struct u64_u32_pair_option (*take)(void *context, struct u64_u32_pair_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u64_u8_list_size_triple_option layout_pages_pages_u64_u8_list_size_triple_vacate_u64_u8_list_size_triple(struct layout_pages_pages_u64_u8_list_size_triple *self, unsigned __int128 key, struct u64_u8_list_size_triple_option (*take)(void *context, struct u64_u8_list_size_triple_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u64_constraint_space_size_triple_option layout_pages_pages_u64_constraint_space_size_triple_vacate_u64_constraint_space_size_triple(struct layout_pages_pages_u64_constraint_space_size_triple *self, unsigned __int128 key, struct u64_constraint_space_size_triple_option (*take)(void *context, struct u64_constraint_space_size_triple_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct u64_exclusion_space_size_triple_option layout_pages_pages_u64_exclusion_space_size_triple_vacate_u64_exclusion_space_size_triple(struct layout_pages_pages_u64_exclusion_space_size_triple *self, unsigned __int128 key, struct u64_exclusion_space_size_triple_option (*take)(void *context, struct u64_exclusion_space_size_triple_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option layout_pages_pages_fragment_u32_pair_vacate_space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple(struct layout_pages_pages_fragment_u32_pair *self, unsigned __int128 key, struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option (*take)(void *context, struct fragment_u32_pair_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct space_id_solver_fragment_id_triple_option layout_pages_pages_space_id_solver_fragment_id_triple_vacate_space_id_solver_fragment_id_triple(struct layout_pages_pages_space_id_solver_fragment_id_triple *self, unsigned __int128 key, struct space_id_solver_fragment_id_triple_option (*take)(void *context, struct space_id_solver_fragment_id_triple_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct epoch_u64_u8_triple_option layout_pages_pages_epoch_u64_u8_triple_vacate_epoch_u64_u8_triple(struct layout_pages_pages_epoch_u64_u8_triple *self, unsigned __int128 key, struct epoch_u64_u8_triple_option (*take)(void *context, struct epoch_u64_u8_triple_option *), void *context);
// Empties the slot of `key` unless `take` returns nothing. `take` leaves the slot empty when it
// returns what it read there.
struct fragment_id_node_key_list_pair_option layout_pages_pages_fragment_id_node_key_list_pair_vacate_fragment_id_node_key_list_pair(struct layout_pages_pages_fragment_id_node_key_list_pair *self, unsigned __int128 key, struct fragment_id_node_key_list_pair_option (*take)(void *context, struct fragment_id_node_key_list_pair_option *), void *context);
struct u32_option layout_pages_pages_u32_pop(struct layout_pages_pages_u32 *self);
struct bookmark *layout_pages_pages_bookmark_box_pop(struct layout_pages_pages_bookmark_box *self);
struct node_cache_option layout_pages_pages_node_cache_pop(struct layout_pages_pages_node_cache *self);
struct u64_u32_pair_option layout_pages_pages_u64_u32_pair_pop(struct layout_pages_pages_u64_u32_pair *self);
struct space_id_solver_fragment_id_triple_option layout_pages_pages_space_id_solver_fragment_id_triple_pop(struct layout_pages_pages_space_id_solver_fragment_id_triple *self);
struct fragment_id_node_key_list_pair_option layout_pages_pages_fragment_id_node_key_list_pair_pop(struct layout_pages_pages_fragment_id_node_key_list_pair *self);
struct u128_node_cache_ref_pair_list layout_pages_pages_node_cache_iter(struct layout_pages_pages_node_cache *self);
struct node_key_node_cache_ref_pair_list layout_pages_pages_node_cache_nodes(struct layout_pages_pages_node_cache *self);
size_t layout_pages_pages_node_cache_len(struct layout_pages_pages_node_cache *self);
size_t layout_pages_pages_receipt_edge_len(struct layout_pages_pages_receipt_edge *self);
size_t layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_len(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *self);
size_t layout_pages_pages_fragment_u32_pair_len(struct layout_pages_pages_fragment_u32_pair *self);
bool layout_pages_pages_u64_is_empty(struct layout_pages_pages_u64 *self);
bool layout_pages_pages_bookmark_box_own_is_empty(struct layout_pages_pages_bookmark_box *self);
bool layout_pages_pages_node_cache_is_empty(struct layout_pages_pages_node_cache *self);
bool layout_pages_pages_declined_is_empty(struct layout_pages_pages_declined *self);
bool layout_pages_pages_fragment_id_node_key_list_pair_is_empty(struct layout_pages_pages_fragment_id_node_key_list_pair *self);
size_t layout_pages_pages_receipt_edge_page_count(struct layout_pages_pages_receipt_edge *self);
struct pages_mark node_marks_mark(const struct node_marks *self, size_t index);
struct size_u64_u64_triple node_marks_leaf(const struct node_marks *self, uint64_t word);
bool node_marks_insert(struct node_marks *self, struct node_key key);
void node_marks_split(struct node_marks *self, uint64_t word, uint64_t found, struct pages_mark mark);
bool node_marks_contains(const struct node_marks *self, struct node_key key);
bool node_marks_is_empty(const struct node_marks *self);
void node_marks_reclaim(struct node_marks *self, const struct fragment_arena *arena);
// Sequential ids fill later pages during resizes. Only page zero can serve a tiny view.
struct layout_pages_pages_fragment_u32_pair layout_pages_pages_fragment_u32_pair_dense(void);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_u64_retire(struct layout_pages_pages_u64 self, const struct fragment_arena *arena);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_leaf_memo_retire(struct layout_pages_pages_leaf_memo self, const struct fragment_arena *arena);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_receipt_edge_retire(struct layout_pages_pages_receipt_edge self, const struct fragment_arena *arena);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_retire(struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair self, const struct fragment_arena *arena);
// Each release advances one owned slot, or frees a whole page of plain values.
void layout_pages_pages_epoch_u64_u8_triple_retire(struct layout_pages_pages_epoch_u64_u8_triple self, const struct fragment_arena *arena);
// The most chunks the dense directory holds: a new one past them moves the first one's pages to
// the sparse index.
enum : size_t { DENSE_CHUNKS = 64 };
struct size_option page_index_get(const struct page_index *self, unsigned __int128 number);
// Where the dense chunks hold `number`, counted from their first chunk.
struct size_option page_index_dense_position(const struct page_index *self, unsigned __int128 number);
void page_index_insert(struct page_index *self, unsigned __int128 number, size_t slot);
void page_index_update(struct page_index *self, unsigned __int128 number, size_t slot);
uint32_t page_index_take_sparse(struct page_index *self, unsigned __int128 number);
// A page number below the first dense chunk is never written there again: the sparse index takes
// it. A full chunk left without a page gives up its slots here, so pages that stay do not hold
// the chunks after them, and no removal moves a page; a page put back in such a chunk takes 256
// slots again (`insert`).
void page_index_remove(struct page_index *self, unsigned __int128 number);
// Moves the first dense chunk's pages to the sparse index, at most `PAGES_PER_CHUNK` of them, and
// drops the leading chunks left without a page: what a 65th chunk does, once for each chunk.
void page_index_demote_first(struct page_index *self);
void page_index_retire(struct page_index self, const struct fragment_arena *arena);
uint32_t dir_node_parent(struct dir_node self);
struct sparse_index sparse_index_default(void);
struct dir_node sparse_index_node(const struct sparse_index *self, uint32_t index);
void sparse_index_write(struct sparse_index *self, uint32_t index, struct dir_node node);
void sparse_index_set_parent(struct sparse_index *self, uint32_t index, uint32_t new_parent);
uint32_t sparse_index_alloc(struct sparse_index *self, struct dir_node node);
struct u32_u128_u32_triple sparse_index_leaf(const struct sparse_index *self, unsigned __int128 number);
struct size_option sparse_index_get(const struct sparse_index *self, unsigned __int128 number);
void sparse_index_update(struct sparse_index *self, unsigned __int128 number, uint32_t new_slot);
void sparse_index_insert(struct sparse_index *self, unsigned __int128 number, uint32_t slot);
uint32_t sparse_index_remove(struct sparse_index *self, unsigned __int128 number);
// ---- layout/api/src/percentage.rs --------------------------------------------------------------

struct authored_percentage authored_percentage_from_parts(int64_t coefficient, int32_t exponent);
// Construct from basis points where `10_000` equals `100%`.
struct authored_percentage authored_percentage_from_basis_points(int32_t basis_points);
// The nearest binary fraction, for bounds that need no exact units.
double authored_percentage_fraction(struct authored_percentage self);
// The percentage of `basis` in raw layout units, exact up to the remainder of one division, so a
// `calc()` sum rounds once.
double authored_percentage_raw_units(struct authored_percentage self, struct layout_unit basis);
struct layout_unit authored_percentage_against(struct authored_percentage self, struct layout_unit basis);
// ---- layout/api/src/positioned.rs --------------------------------------------------------------

extern const struct layout_unit POSITIONED_Z;
// CSS Position 3 §3.3 resolves over-constrained insets from the start edge. A percentage on an
// indefinite axis has no used inset.
bool positioned_relative_offset(struct length_value_x4 inset, struct layout_unit_option_x2 basis, struct writing writing, const struct calc_table *calc, struct layout_point *out, enum unit_diagnostic *error);
// The child’s own alignment in a logical axis of its containing block.
struct grid_alignment positioned_abspos_self_alignment(const struct style_box_style *style, size_t axis);
// Low edge and extent between insets. Crossed insets preserve the containing block's start edge.
// In logical order the start is always low.
struct layout_unit_layout_unit_pair positioned_inset_modified_axis(struct layout_unit bound, struct layout_unit lo, struct layout_unit hi, bool reverse);
// The aligned `shift` of a margin box from the low edge of its space between two insets, which
// leave `lo` and `hi` of the containing block outside it. A box larger than that space (negative
// `spare`) stays inside the space and the containing block taken together, and at their start
// edge if it is larger than both. It may pass the edge that a scroll container scrolls to: its
// low one if `scrolls` is true (CSS Align 3 §4.4).
struct layout_unit positioned_abspos_overflow_shift(struct grid_alignment align, struct layout_unit shift, struct layout_unit spare, struct layout_unit_x2 arg3, bool reverse, struct bool_option scrolls);
// Return one of a pair of automatic margins. Pass `true` when measuring from the child's logical
// end. That end takes any remaining layout unit, including a negative one.
struct layout_unit positioned_abspos_margin_share(struct layout_unit space, bool child_end);
// The viewport handles any out-of-flow descendant exported past this box.
bool style_box_style_contains_positioned(const struct style_box_style *self, enum style_position child);
// Block and flex can fill the space between opposing insets directly only when neither axis needs
// a content fit or an alignment offset.
bool style_box_style_has_simple_absolute_sizing(const struct style_box_style *self);
// A ratio beside two given sizes still widens the box to its content (as in Chromium), but an
// image has none.
bool style_box_style_is_simple_absolute_but_for_alignment(const struct style_box_style *self);
// Resolve insets against the cleared padding box. Subtract clearance (top, right, bottom, left)
// only where the inset already includes it.
bool style_box_style_positioned_insets(const struct style_box_style *self, struct layout_rect rect, struct layout_unit_x4 clearance, const struct calc_table *calc, struct layout_unit_option_x4 *out, enum unit_diagnostic *error);
// Placement uses the containing block's inline size. An orthogonal replaced box fits its margin
// box along its own inline axis.
bool style_box_style_positioned_margins(const struct style_box_style *self, struct layout_unit containing_inline, struct layout_unit child_inline, const struct calc_table *calc, struct positioned_margins *out, enum unit_diagnostic *error);
// Callers supply at least one definite inset per axis in horizontal writing. An automatic
// opposite inset takes no space.
struct layout_unit_x2 positioned_simple_positioned_room(struct layout_rect cb, struct layout_unit_option_x4 inset, struct layout_unit_x4 margin);
struct positioned_axis positioned_axis_new(struct layout_unit available, struct layout_unit_x2 margins, bool opposed, struct grid_alignment alignment);
// Resolve without a child question when neither an intrinsic keyword nor the automatic content
// minimum depends on the child's contents.
struct layout_unit_option inline_bounds_resolve(const struct inline_bounds *self, const struct style_box_style *style, struct layout_unit offer, struct min_max_sizes_option sizes);
struct question_kind positioned_fit_question(const struct positioned_fit *self, struct epoch epoch, bool measure);
struct fragment_id_option positioned_fit_accept(struct positioned_fit *self, struct frame_answer answer, const struct style_box_style *style);
// Establish stretch targets before asking the child about its content.
bool constraint_space_size_positioned(struct constraint_space self, const struct style_box_style *style, struct positioned_axis_x2 axes, const struct calc_table *calc, struct positioned_fit *out, enum unit_diagnostic *error);
// ---- layout/api/src/ratio.rs -------------------------------------------------------------------

struct ratio_aspect_ratio ratio_aspect_ratio_new(float width, float height);
// The ratio of `auto 2 / 1` if `auto`.
struct ratio_aspect_ratio ratio_aspect_ratio_with_auto(struct ratio_aspect_ratio self, bool auto_);
bool ratio_aspect_ratio_preferred(struct ratio_aspect_ratio_option value, struct ratio_aspect_ratio_option *out, enum unit_diagnostic *error);
// Transfer from the other physical axis and truncate once in raw units.
struct layout_unit ratio_aspect_ratio_transfer(struct ratio_aspect_ratio self, struct layout_unit from, bool to_width);
// ---- layout/api/src/receipt.rs -----------------------------------------------------------------

struct node_key_u32_pair receipt_key(const struct fragment *f);
const struct fragment *receipt_frag(struct fragment_storage *store, struct fragment_id id);
struct fragment_id_fragment_ref_pair receipt_resolve_old(struct fragment_storage *store, struct diff_overrides_option *patches, struct fragment_id fid);
struct receipt_op receipt_insert(const struct fragment *f, struct layout_receipt_placement placement);
struct layout_receipt_placement receipt_place(struct node_key_u32_pair parent, struct placed_child child, size_t ordinal);
struct layout_receipt_option receipt_emit_fresh_tree(struct fragment_storage *store, struct fragment_id root, struct job_budget *budget);
struct receipt_geometry receipt_geometry_from_fragment_ref(const struct fragment *f);
// The operations one release step frees.
enum : size_t { RECEIPTS_PART = 32 };
// Adds a receipt with `queued` boxes still to revalidate. Each of those yields at most one
// receipt, so the list takes its room with its first receipt and no later one moves those before
// it.
void receipts_receive(struct receipts *self, const struct fragment_arena *arena, size_t queued, struct node_key_bool_layout_receipt_triple receipt);
struct node_key_bool_layout_receipt_triple_list receipts_deref(const struct receipts *self);
void receipts_drop(struct receipts *self);
struct unmatched unmatched_default(void);
enum : size_t { UNMATCHED_LIMIT = 32 };
bool unmatched_compact(struct node_key_u32_pair_receipt_edge_pair_list entries, struct node_key_u32_pair key);
void unmatched_index(struct fragment_id_node_key_u32_pair_pair_list *by_id, struct node_key_u32_pair_receipt_edge_pair_list entries);
void unmatched_insert(struct unmatched *self, struct node_key_u32_pair key, struct receipt_edge edge);
struct receipt_visit_option_x2_option unmatched_next_edge(struct unmatched *self);
struct receipt_visit_option_x2_option unmatched_take(struct unmatched *self, struct node_key_u32_pair key, struct fragment_id_option expected);
size_t unmatched_take_page_changes(struct unmatched *self);
size_t unmatched_len(struct unmatched *self);
bool unmatched_is_empty(struct unmatched *self);
void unmatched_retire(struct unmatched self, const struct fragment_arena *arena);
struct fragment_id_option receipt_boundary_patch(struct layout_pages_pages_fragment_id_node_key_list_pair *live, const struct fragment *fragment);
// Follow a child edge during a walk of the committed layout. A boundary can publish a new subtree
// while its parent keeps the same placement. The job retains ownership of the returned fragment.
struct fragment_id layout_job_published_child(struct layout_job *self, struct fragment_id child);
enum : size_t { OPERATIONS_CHUNK = 128 };
void operations_push(struct operations *self, struct receipt_op op);
struct receipt_op_list_option operations_collect_one(struct operations *self);
struct node_key_u32_pair_receipt_visit_pair receipt_unpaired(struct fragment_id_fragment_ref_pair arg0, struct layout_receipt_placement place);
bool receipt_patched_below(struct diff_overrides_option patches, const struct fragment *f);
// Whether `budget` pays for a charge for each of the arena's fragments.
bool receipt_is_direct(struct fragment_storage *store, struct job_budget budget);
// Compares one box of both trees. Answers whether the boxes below it can differ.
bool receipt_compare_box(struct fragment_id_fragment_ref_pair old, struct fragment_id_fragment_ref_pair new, struct diff_overrides_option patches, struct operations *ops);
// Compares children that share an index, from `idx` on, each with all below it, up to the first
// two that are different boxes. `plain`: equal entries hold equal boxes.
struct node_key_u32_pair_receipt_visit_pair_option_x2 receipt_walk_pairs(struct receipt_walk *self, struct placed_child_list_x2 arg1, struct node_key_u32_pair_bool_pair arg2, size_t *idx);
// Compares the children of a box from `idx` on, each with all below it, up to the first place
// where the two lists hold different boxes. `lists` takes what is left.
struct node_key_u32_pair_receipt_visit_pair_option_x2 receipt_walk_below(struct receipt_walk *self, struct fragment_id_fragment_ref_pair old, struct fragment_id_fragment_ref_pair new, size_t idx);
struct receipt_diff_job receipt_diff_job_new(const struct fragment_arena *arena, struct fragment_id_option base, struct fragment_id root);
// Compare against the current boundary replacements, borrowing them in place. `resized` is for a
// new width of a root, which changes about as many boxes as the last one did: the receipt starts
// with the room that one needed.
struct layout_receipt_node_key_list_pair receipt_diff_job_diff_with_patches(const struct fragment_arena *arena, struct fragment_id_option base, struct fragment_id root, struct layout_pages_pages_fragment_id_node_key_list_pair *live, struct layout_pages_pages_u32 *above, bool resized, struct layout_checkpoints *slices);
// The first charge of a comparison, without a job; `Err` is the job for what it leaves. The job
// is boxed, as the future that waits on it is allocated in every turn.
bool receipt_diff_job_begin(const struct fragment_arena *arena, struct fragment_id_option base, struct fragment_id root, bool resized, struct diff_overrides_option *patches, struct job_budget *budget, struct layout_receipt *out, struct receipt_diff_job **error);
// Compares each box with the one of the same key that waits, or lets it wait.
void receipt_diff_job_meet(struct receipt_diff_job *self, struct node_key_u32_pair_receipt_visit_pair_option_x2 boxes, struct fragment_storage *store, struct diff_overrides_option *patches);
void receipt_diff_job_own_compare(struct receipt_diff_job *self, struct receipt_visit_option_x2 pair, struct fragment_storage *store, struct diff_overrides_option *patches);
void receipt_diff_job_step_diff_batch(struct receipt_diff_job *self, struct fragment_storage *store, struct diff_overrides_option *patches, size_t limit);
struct layout_receipt receipt_diff_job_finish(struct receipt_diff_job *self, struct receipt_op_list ops);
struct layout_receipt_option receipt_diff_job_step_patched(struct receipt_diff_job *self, struct job_budget *budget, struct diff_overrides_option *patches);
void receipt_diff_job_drop(struct receipt_diff_job *self);
// ---- layout/api/src/retirement.rs --------------------------------------------------------------

struct layout_releases layout_releases_default(void);
// Transfer ownership of this queue to the session. Closing the job returns it.
struct live_job_simple_tree_layout_releases layout_releases_into_job(struct layout_releases self, uint64_t session, uint64_t generation, struct simple_tree tree, struct solver_registry registry);
bool layout_releases_step(struct layout_releases *self, struct job_budget *budget);
void layout_releases_drop(struct layout_releases *self);
struct live_job_simple_tree_layout_releases live_job_simple_tree_layout_releases_new(struct layout_releases owner, uint64_t session, uint64_t generation, struct simple_tree tree, struct solver_registry registry);
void live_job_simple_tree_layout_releases_handoff(struct live_job_simple_tree_layout_releases *self);
struct layout_releases *live_job_simple_tree_layout_releases_releases(struct live_job_simple_tree_layout_releases *self);
struct layout_releases live_job_simple_tree_layout_releases_retire(struct live_job_simple_tree_layout_releases self);
struct layout_job *live_job_simple_tree_layout_releases_deref(struct live_job_simple_tree_layout_releases *self);
struct layout_job *live_job_simple_tree_layout_releases_deref_mut(struct live_job_simple_tree_layout_releases *self);
void live_job_simple_tree_layout_releases_drop(struct live_job_simple_tree_layout_releases *self);
// ---- layout/api/src/scroll.rs ------------------------------------------------------------------

extern const struct layout_unit SCROLL_Z;
// A scrollable axis turns visible overflow on the other axis into automatic overflow. An
// explicitly clipped axis stays non-scrollable.
struct overflow_x2 overflow_computed_pair(struct overflow_x2 arg0);
bool overflow_is_scrollable(enum overflow self);
// Resolve the authored box size before reserving any scrollbar space.
struct layout_unit style_box_sizing_border_size(enum style_box_sizing self, struct layout_unit length, struct layout_unit padding_and_border);
bool style_box_style_is_scroll_container(const struct style_box_style *self);
// Whether a scroll container's content is scrolled to past its left and past its top edge,
// instead of its right and bottom ones. `None` if the box does not scroll.
struct bool_x2_option style_box_style_scrolls_to_low_edge(const struct style_box_style *self);
// The physical inset to the padding edge. A gutter belongs outside padding.
struct layout_sides style_box_style_padding_edge_inset(const struct style_box_style *self);
// Whether a scrollbar gutter takes room in either axis.
bool style_box_style_has_gutter(const struct style_box_style *self);
struct layout_unit style_box_style_gutter_extent(const struct style_box_style *self, size_t axis);
// A reserved gutter consumes space inside an explicitly sized box.
struct layout_unit style_box_style_specified_border_size(const struct style_box_style *self, struct layout_unit length, size_t axis, struct layout_unit edges);
struct layout_rect style_box_style_scrollport(const struct style_box_style *self, struct layout_size size);
// The reachable bounds and the border box, in border-box coordinates.
struct layout_rect scroll_geometry_border_overflow(struct scroll_geometry self, struct layout_size size);
struct scroll_content scroll_content_default(void);
int64_t scroll_raw(struct layout_unit u);
struct layout_unit scroll_unit(int64_t n);
// Zero-area border boxes contribute only their visible descendant overflow.
bool scroll_has_scrollable_area(struct layout_rect rect);
struct layout_rect scroll_content_border_overflow(struct scroll_content self, struct layout_size size);
void scroll_content_include(struct scroll_content *self, struct layout_rect r, struct layout_point p);
// A visual contribution wholly in the unreachable region of either axis extends neither (CSS
// Overflow 3 §2.2). The region lies before the scrollport's start edge, the end edge of a
// reversed axis; content alignment opens no start side (the pinned browser's
// `scroll-content-alignment` controls). The box's flow contribution, which places end padding, is
// included separately.
void scroll_content_include_reachable(struct scroll_content *self, struct layout_rect overflow, struct layout_point offset, struct layout_rect port, struct bool_x2 reverse);
void scroll_content_include_flow(struct scroll_content *self, struct layout_point offset, struct layout_size size, struct layout_sides margin, struct layout_sides padding, struct bool_x2 reverse);
void scroll_content_include_block_flow_end(struct scroll_content *self, struct layout_sum bottom);
bool scroll_content_adjust_vertical_padding(struct scroll_content *self, struct layout_unit top, struct layout_unit bottom);
void scroll_content_shift_block(struct scroll_content *self, struct layout_unit shift);
// Vertical block flow measures from the top and block-start. Map its bounds once the physical
// width is known, before adding visual overflow. Saturation preserves the empty accumulator's
// sentinels.
struct scroll_content scroll_content_vertical_to_physical(struct scroll_content self, struct layout_unit width, bool from_right);
// `Self::finish`, and what a box of `size` shows outside itself.
struct scroll_geometry_shared_layout_rect_pair scroll_content_finish_box(struct scroll_content self, const struct style_box_style *style, struct layout_size size, struct bool_x2 reverse);
struct scroll_geometry *scroll_content_finish(struct scroll_content self, const struct style_box_style *style, struct layout_size size, struct bool_x2 reverse);
void scroll_include(struct i64_x4 *bounds, struct i64_x4 arg1);
// ---- layout/api/src/shaper.rs ------------------------------------------------------------------

// Construct a catalogue face at the initial CSS size.
struct font_instance shaper_font_id(uint32_t index);
struct font_instance font_instance_default(void);
// Construct a portable generic CSS font request at the initial CSS size.
struct font_instance font_instance_generic(uint8_t family, bool italic);
// Construct a plan font-stack request (`stack: u16`, `italic: bool`) at the initial CSS size.
struct font_instance font_instance_custom_stack(uint16_t stack, bool italic);
struct font_instance font_instance_at_size(struct font_instance self, float px);
float font_instance_size(struct font_instance self);
struct shape_paragraph shape_paragraph_with_capacity(size_t capacity);
void shape_paragraph_push(struct shape_paragraph *self, uint32_t ch);
// Appends one chunk of a paragraph while keeping the scalar hash current.
void shape_paragraph_push_str(struct shape_paragraph *self, struct slice text);
// Whether the two are one allocation: equal without a comparison.
bool shape_paragraph_ptr_eq(const struct shape_paragraph *self, const struct shape_paragraph *other);
// The lookup hash, which equal texts share.
uint64_t shape_paragraph_hash(const struct shape_paragraph *self);
struct slice shape_paragraph_as_str(const struct shape_paragraph *self);
struct shape_paragraph shape_paragraph_default(void);
struct shape_paragraph shape_paragraph_from_slice(struct slice text);
struct slice shape_paragraph_deref(const struct shape_paragraph *self);
bool shape_paragraph_equal(const struct shape_paragraph *self, const struct shape_paragraph *other);
bool shape_paragraph_equal_slice(const struct shape_paragraph *self, struct slice other);
int shape_input_compare(const struct shape_input *self, const struct shape_input *other);
struct shape_request shape_input_request(const struct shape_input *self);
bool shape_request_is_valid(const struct shape_request *self);
bool shape_request_accepts(const struct shape_request *self, const struct shaped_run *run);
bool shape_request_accepts_font(const struct shape_request *self, const struct shaped_run *run);
bool shape_request_accepts_glyph(const struct shape_request *self, struct glyph glyph, struct u32_option previous);
enum : size_t { FALLBACK_BYTES_PER_POLL = 4096 };
struct shaped_run deterministic_shaper_shape(struct deterministic_shaper *self, const struct shape_request *req);
struct font_metrics deterministic_shaper_metrics(struct deterministic_shaper *self, struct font_instance arg1);
// ---- layout/api/src/space.rs -------------------------------------------------------------------

extern const uint64_t FAST_HASHER_K;
void fast_hasher_mix(struct fast_hasher *self, uint64_t word);
void fast_hasher_write_u8(struct fast_hasher *self, uint8_t i);
void fast_hasher_write_u32(struct fast_hasher *self, uint32_t i);
void fast_hasher_write_u64(struct fast_hasher *self, uint64_t i);
void fast_hasher_write_usize(struct fast_hasher *self, size_t i);
void fast_hasher_write_i32(struct fast_hasher *self, int32_t i);
uint64_t space_fast_hash_constraint_space(const struct constraint_space *value);
uint64_t space_fast_hash_exclusion_space(const struct exclusion_space *value);
// A parallel block can carry the root block offer to an orthogonal descendant without making
// intermediate percentage heights definite.
bool constraint_space_needs_orthogonal_fallback(const struct constraint_space *self, struct subtree_deps deps);
// The height that vertical text takes percentages of where the box around it has none. A height
// that the parent took from the content is not one.
struct available constraint_space_orthogonal_fallback(const struct constraint_space *self);
struct intrinsic_input constraint_space_intrinsic_input(const struct constraint_space *self, struct epoch epoch);
struct constraint_space intrinsic_input_constraint_space(const struct intrinsic_input *self);
// Flex and grid apply the preferred inline size after measuring the lines or tracks.
struct constraint_space intrinsic_input_content_space(const struct intrinsic_input *self);
// A flex item can have a definite block offer while its contribution still depends on the size of
// its line or grid tracks.
struct layout_unit_option constraint_space_block_measurement_target(const struct constraint_space *self);
struct layout_unit_option constraint_space_padding_basis(const struct constraint_space *self);
bool constraint_space_has_rare(const struct constraint_space *self);
// Whether the box sets the width that percentages inside it refer to, and reads no percentage of
// its container's to do so.
bool constraint_space_own_box_reads_no_inline_basis(const struct constraint_space *self, struct subtree_hints hints);
// Whether the answer can follow `available[1]`.
bool constraint_space_reads_block_offer(const struct constraint_space *self, struct subtree_deps deps, struct subtree_hints hints);
void constraint_space_normalize_in_place(struct constraint_space *self, struct subtree_deps deps, struct subtree_hints hints);
// Whether `self`, a space some box was laid out in, is `asked` normalized for that box.
bool constraint_space_answers(const struct constraint_space *self, const struct constraint_space *asked, const struct node_info *info);
// Normalizing keeps every fixed size and can only change `available[0]` to max-content, so in a
// resize the width alone mostly tells that a space is not `asked` normalized.
bool constraint_space_same_width(const struct constraint_space *self, const struct constraint_space *asked, const struct node_info *info);
struct constraint_space constraint_space_normalize_for(const struct constraint_space *self, struct subtree_deps deps, struct subtree_hints hints);
bool constraint_space_equal(const struct constraint_space *self, const struct constraint_space *other);
struct space_id space_id_default(void);
struct u64_u32_pair space_pack_available(struct available a);
struct u64_u32_pair space_pack_fixed(struct layout_unit_definite_pair_option f);
struct u64_u32_pair space_pack_opt_unit(struct layout_unit_option u);
// Whether `Self::pack` holds every field.
bool constraint_space_packs(const struct constraint_space *self);
struct space_id constraint_space_pack(const struct constraint_space *self);
struct space_id space_id_named(struct space_name name);
struct space_name_option space_id_name(struct space_id self);
// `None` for a space that needs a name.
struct space_id_option space_id_of(const struct constraint_space *normalized);
// `space` normalized; `None` where that needs a name.
struct space_id_option space_id_of_normal_form(const struct constraint_space *space, struct subtree_deps deps, struct subtree_hints hints);
// `ConstraintSpace::answers` for this space, which `named` holds if it has a name.
bool space_id_answers(struct space_id self, const struct constraint_space *asked, const struct node_info *info, struct interner_constraint_space *named);
// 28 bits, which another space can have too.
uint32_t space_id_digest(struct space_id self);
bool space_id_same_width(struct space_id self, const struct constraint_space *asked);
struct constraint_space space_id_unpack(struct space_id self);
struct interner_u8_list interner_u8_list_default(void);
struct interner_constraint_space interner_constraint_space_default(void);
struct interner_exclusion_space interner_exclusion_space_default(void);
uint32_t interner_constraint_space_intern(struct interner_constraint_space *self, struct constraint_space value);
uint32_t interner_exclusion_space_intern(struct interner_exclusion_space *self, struct exclusion_space value);
// Interns `value` under `hash`, which every value equal to it is offered under.
uint32_t interner_constraint_space_intern_hashed(struct interner_constraint_space *self, struct constraint_space value, uint64_t hash);
// Interns `value` under `hash`, which every value equal to it is offered under.
uint32_t interner_exclusion_space_intern_hashed(struct interner_exclusion_space *self, struct exclusion_space value, uint64_t hash);
const struct constraint_space *interner_constraint_space_get(struct interner_constraint_space *self, uint32_t id);
const struct exclusion_space *interner_exclusion_space_get(struct interner_exclusion_space *self, uint32_t id);
struct u8_list interner_u8_list_retain(struct interner_u8_list *self, uint32_t id);
const struct constraint_space *interner_constraint_space_retain(struct interner_constraint_space *self, uint32_t id);
const struct exclusion_space *interner_exclusion_space_retain(struct interner_exclusion_space *self, uint32_t id);
bool interner_u8_list_release(struct interner_u8_list *self, uint32_t id);
bool interner_constraint_space_release(struct interner_constraint_space *self, uint32_t id);
bool interner_exclusion_space_release(struct interner_exclusion_space *self, uint32_t id);
struct exclusion_space_id_option exclusion_space_interner_intern(struct exclusion_space_interner *self, struct exclusion_space value);
const struct exclusion_space *exclusion_space_interner_get(struct exclusion_space_interner *self, struct exclusion_space_id id);
void exclusion_space_interner_retain(struct exclusion_space_interner *self, struct exclusion_space_id id);
bool exclusion_space_interner_release(struct exclusion_space_interner *self, struct exclusion_space_id id);
// ---- layout/api/src/sticky.rs ------------------------------------------------------------------

extern const struct layout_unit STICKY_ZERO;
// ---- layout/api/src/style.rs -------------------------------------------------------------------

bool style_flex_direction_is_column(enum style_flex_direction self);
bool style_flex_direction_is_reverse(enum style_flex_direction self);
bool style_flex_wrap_is_balanced(enum style_flex_wrap self);
bool style_flex_wrap_is_reverse(enum style_flex_wrap self);
// Route a child after its parent has checked eligibility for the layout path.
enum solver style_display_child_solver(enum style_display self);
// True for CSS Grid Level 3 Grid Lanes (`display: grid-lanes` / `inline-grid-lanes`).
bool style_display_is_grid_lanes(enum style_display self);
// True for CSS Grid and Grid Lanes displays routed to `Solver::Grid`.
bool style_display_is_grid_like(enum style_display self);
bool style_display_is_flex_or_grid(enum style_display self);
// Whether this is `auto`. A derived `==` can be a call, which counts in a loop over items.
bool length_value_is_auto(struct length_value self);
bool length_value_has_nan(struct length_value self, const struct calc_table *calc);
bool length_value_is_percentage(struct length_value self);
// This length as a sum. `auto` and the sizing keywords have none.
struct calc_expression_option length_value_sum(struct length_value self, const struct calc_table *calc);
// Whether this value is literally `0px` (positive or negative zero).
bool length_value_is_zero_px(struct length_value self);
// Whether this value is a finite, non-negative pixel length (`Px(v)` with `v >= 0`).
bool length_value_is_nonneg_finite_px(struct length_value self);
// Whether this value can never read a percentage basis (`Auto`, `Px`, or `Keyword`).
bool length_value_is_non_basis(struct length_value self);
// Whether this value is an intrinsic sizing keyword (`min-content`, `max-content`,
// `fit-content`).
bool length_value_is_intrinsic_keyword(struct length_value self);
// Extract the intrinsic sizing keyword, if any.
struct size_keyword_option length_value_intrinsic_keyword(struct length_value self);
// Whether this value is `SizeKeyword::Stretch`.
bool length_value_is_stretch(struct length_value self);
// Whether this value is `Auto` or an intrinsic keyword (non-definite without intrinsic
// resolution).
bool length_value_is_auto_or_intrinsic(struct length_value self);
// Whether resolving this value needs the percentage basis.
bool length_value_reads_basis(struct length_value self, const struct calc_table *calc);
// A percentage, or a `calc()` whose only term is one: CSS Values 4 §10.10 simplifies `calc(p%)`
// to `p%`, so both take one path.
bool length_value_is_percentage_in(struct length_value self, const struct calc_table *calc);
struct calc_expression calc_expression_pixels(double px);
// Pixels. Scaling by 64 is exact, so a sum without a percentage term equals `px + fraction *
// basis`.
double calc_expression_at(struct calc_expression self, struct layout_unit basis);
bool calc_expression_reads_basis(struct calc_expression self);
bool calc_expression_has_nan(struct calc_expression self);
// Whether the end of a turn can release a calculation this style names.
bool calc_table_can_release(const struct calc_table *self, const struct style_box_style *style);
// Store a linear expression. One whose fraction is not finite is stored as not a number, refused
// as any is: an infinite fraction marks a comparison's entry, which only `insert_value` writes.
struct calc_id calc_table_insert(struct calc_table *self, struct calc_expression expression);
struct calc_id calc_table_next_id(const struct calc_table *self);
struct calc_expression calc_table_get(const struct calc_table *self, struct calc_id id);
struct grid_alignment grid_alignment_default(void);
struct intrinsic_size_keyword_option flex_item_keywords_get(struct flex_item_keywords self, uint8_t shift);
void flex_item_keywords_set(struct flex_item_keywords *self, uint8_t shift, struct intrinsic_size_keyword_option value);
struct intrinsic_size_keyword_option flex_item_keywords_preferred(struct flex_item_keywords self, size_t axis);
void flex_item_keywords_set_preferred(struct flex_item_keywords *self, size_t axis, struct intrinsic_size_keyword_option value);
struct intrinsic_size_keyword_option flex_item_keywords_basis(struct flex_item_keywords self);
void flex_item_keywords_set_basis(struct flex_item_keywords *self, struct intrinsic_size_keyword_option value);
struct style_box_style style_box_style_default(void);
extern const struct column_style COLUMN_STYLE_INITIAL;
// Map a vertical text leaf's physical sizes and overflow to inline, block order. Margins, borders
// and padding stay on their physical sides.
void style_box_style_set_vertical_text(struct style_box_style *self);
struct size_containment_option style_box_style_size_containment(const struct style_box_style *self);
// The box's column and break properties, initial where it declares none.
const struct column_style *style_box_style_column_style(const struct style_box_style *self);
bool style_box_style_establishes_columns(const struct style_box_style *self);
// Whether this is a table cell with a definite height. Those of its row and row group are not its
// own.
bool style_box_style_has_cell_height(const struct style_box_style *self, const struct calc_table *calc);
enum style_box_sizing style_box_style_ratio_box_sizing(const struct style_box_style *self);
struct subtree_deps style_box_style_dependencies(const struct style_box_style *self, const struct calc_table *calc);
// Whether no other length than the height itself refers to the height that percentages resolve
// against.
bool style_box_style_only_height_reads_block_basis(const struct style_box_style *self, const struct calc_table *calc);
// Each length a parent's size can resolve, with the axis of that size.
void style_box_style_visit_lengths(const struct style_box_style *self, void (*read)(void *context, size_t, struct length_value), void *context);
void style_box_style_visit_all_lengths(const struct style_box_style *self, void (*read)(void *context, struct length_value), void *context);
struct style_font_style style_font_style_default(void);
void style_text_style_visit_lengths(const struct style_text_style *self, void (*read)(void *context, struct length_value), void *context);
struct subtree_deps style_text_style_dependencies(const struct style_text_style *self, const struct calc_table *calc);
struct line_count line_count_default(void);
// `BoxStyle::is_simple_flex`.
bool node_info_is_simple_flex(const struct node_info *self);
// `BoxStyle::is_plain_item`.
bool node_info_is_plain_item(const struct node_info *self);
// `BoxStyle::needs_general_sizing`, which no plain item does.
bool node_info_needs_general_sizing(const struct node_info *self);
struct text_version text_source_id_next_version(const struct text_source_id *self);
bool text_source_id_equal(const struct text_source_id *self, const struct text_source_id *other);
struct bool_option text_scan_step(struct text_scan *self, struct layout_tree *tree, struct node_key node);
struct bool_option text_scan_part(struct text_scan *self, struct slice text, enum style_white_space white_space);
enum : size_t { TEXT_PART_BYTES = 16384 };
bool style_collapsible_space(uint8_t byte);
struct slice tree_node_text(struct tree_node *self);
// A style with its two overflow axes computed together. One already so stays shared.
struct style_box_style *style_computed(struct style_box_style *style);
struct style_box_style *style_anonymous_style(const struct style_box_style *style);
bool style_check_lengths(struct subtree_deps deps, struct layout_refusal *error);
bool style_box_style_same_flex_factors(const struct style_box_style *self, const struct style_box_style *other);
// The box's alignment as an item of the flex container `parent`.
enum style_align_items style_box_style_alignment_in(const struct style_box_style *self, const struct style_box_style *parent);
// Resolve cross-axis alignment in the flex container `parent`, including whether the line
// stretches the box. An automatic cross margin takes precedence over stretching. It is here
// rather than in the flex solver because the core layout driver asks it in products that link no
// solver.
struct style_align_items_bool_pair style_box_style_cross_alignment(const struct style_box_style *self, const struct style_box_style *parent, size_t cross);
// ---- layout/api/src/style/admission.rs ---------------------------------------------------------

// `flex-basis` applies only to a flex item (CSS Flexbox 1 §7.2.3), so any other box may carry a
// keyword there unread.
bool style_box_style_has_flex_item_keywords(const struct style_box_style *self);
struct layout_refusal_option style_box_style_admission(const struct style_box_style *self, const struct style_text_style *text_style, struct text_class_option text);
struct stored_text stored_text_new(struct slice bytes, struct text_version version);
// Classify the text once on write so style edits read only its summary. Each part is read in one
// vectorized pass, so whitespace runs of any kind stay bounded.
enum text_class stored_text_classify(const struct stored_text *self);
bool text_class_renders(enum text_class self, enum style_white_space rule);
struct text_class_option tree_node_text_class(struct tree_node *self);
struct u32_u32_pair tree_node_replace_refusal(struct tree_node *self, struct layout_refusal_option refusal);
void tree_node_apply_refusal(struct tree_node *self, struct layout_refusal_option refusal);
struct keyword_uses tree_node_keyword_uses(struct tree_node *self);
uint32_t simple_tree_unsupported_boxes(struct simple_tree *self, struct node_key k);
// Follow only a child whose subtree contains a participating refused box.
struct layout_refusal_option simple_tree_subtree_refusal(struct simple_tree *self, struct node_key key);
void simple_tree_adjust_unsupported(struct simple_tree *self, struct node_key_option parent, uint32_t old, uint32_t new);
void simple_tree_adjust_child_refusal(struct simple_tree *self, struct node_key child, uint32_t old, uint32_t new);
bool simple_tree_advance_refusal(struct simple_tree *self, struct refusal_walk *walk, size_t *left);
struct refusal_walk refusal_walk_new(struct node_key_option next, uint32_t old, uint32_t new);
struct refusal_walk refusal_walk_with_child(struct refusal_walk self, struct node_key child);
bool simple_tree_edit_refusal_flags_bool(struct simple_tree *self, struct node_key parent, bool (*edit)(void *context, struct refusing_children *), void *context);
void simple_tree_edit_refusal_flags_unit(struct simple_tree *self, struct node_key parent, void (*edit)(void *context, struct refusing_children *), void *context);
bool simple_tree_advance_bitmap(struct simple_tree *self, struct node_key parent, struct bitmap_edit *edit, size_t *left);
struct bitmap_edit bitmap_edit_setting(size_t index, bool refused);
bool bitmap_edit_is_empty(const struct bitmap_edit *self);
struct word_shift word_shift_new(size_t start, size_t end, bool up, bool moved);
bool word_shift_advance(struct word_shift *self, struct refusal_bits *bits, size_t *left);
size_t refusing_children_count(const struct refusing_children *self);
struct size_option refusing_children_next(const struct refusing_children *self, size_t from);
bool refusing_children_has(const struct refusing_children *self, size_t index);
void refusing_children_set(struct refusing_children *self, size_t index, bool refused);
struct bitmap_edit refusing_children_inserting(const struct refusing_children *self, size_t index, bool refused);
struct bitmap_edit refusing_children_removing(const struct refusing_children *self, size_t index, size_t remaining);
struct bitmap_edit refusing_children_rotating(const struct refusing_children *self, size_t from, size_t to);
bool refusing_children_write_flag(struct refusing_children *self, size_t index, bool set, size_t *left);
bool refusing_children_extend(struct refusing_children *self, size_t to, size_t *left);
bool refusing_children_advance(struct refusing_children *self, struct bitmap_edit *edit, size_t *left);
// Classifies one `TEXT_PART_BYTES` slice in one pass that keeps two summary bytes, so the
// compiler reads it a vector of bytes a step whichever of the five collapsible bytes it holds.
// For a byte at most 0x20, `148 - 11 * byte` (wrapping) leaves the bits of `HELD` clear exactly
// when the byte is collapsible, and sets `NEWLINE` only for a newline; a byte above 0x20 renders.
enum text_class admission_classify_part(struct u8_list part);
// ---- layout/api/src/style/children.rs ----------------------------------------------------------

struct box_children box_children_new(struct node_key node);
// For stores that represent every text item as a measured leaf.
struct box_children box_children_measured(struct node_key node);
// Begin another walk with the same text selection.
struct box_children box_children_restarted(const struct box_children *self, struct node_key node);
bool box_children_has_raw_text(const struct box_children *self, struct layout_tree *tree, struct node_key node);
struct bool_option box_children_scan_text(struct box_children *self, struct layout_tree *tree, struct node_key node);
// Advance over at most one tree edge, including display:contents ancestors.
struct node_key_option_option box_children_step(struct box_children *self, struct layout_tree *tree);
// ---- layout/api/src/style/order.rs -------------------------------------------------------------

struct size_option simple_tree_child_index(struct simple_tree *self, struct node_key child);
struct ordinal simple_tree_anchor(struct simple_tree *self, struct ordinal position);
struct size_range simple_tree_group(struct simple_tree *self, struct node_key child);
void simple_tree_split_group(struct simple_tree *self, struct node_key parent, size_t start, size_t end);
void simple_tree_append_child(struct simple_tree *self, struct node_key parent, struct node_key child);
void simple_tree_detach_at(struct simple_tree *self, struct node_key parent, struct node_key child, struct ancestor_undo *undo);
void simple_tree_insert_at(struct simple_tree *self, struct node_key parent, size_t i, struct node_key child, struct ancestor_undo *undo);
void simple_tree_move_at(struct simple_tree *self, struct node_key parent, struct node_key child, size_t to, struct ancestor_undo *undo);
// ---- layout/api/src/style/resolve.rs -----------------------------------------------------------

// A parent can read the host's ratio before it measures the leaf. Size containment suppresses
// that ratio at both reads (CSS Containment 2 §3.1).
bool style_box_style_preferred_ratio(const struct style_box_style *self, struct ratio_aspect_ratio_option *out, enum unit_diagnostic *error);
// Whether the box has a ratio that can size it. One whose width, height and flex basis are
// lengths, without limits, leaves no size to transfer to, whichever box its ratio relates. Only
// the automatic minimum of a flex item still reads the ratio.
bool style_box_style_uses_ratio(const struct style_box_style *self);
// Whether the width and the height are lengths, without limits.
bool style_box_style_has_given_sizes(const struct style_box_style *self);
// Transfer a border-box size through the preferred ratio in the authored sizing box. A posted
// gutter lies inside that box.
struct layout_unit style_box_style_transfer_border_size(const struct style_box_style *self, struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges, size_t to, struct layout_unit from);
// A non-scrollable axis can use its content for an automatic minimum. The formatting context
// decides when that minimum applies.
bool style_box_style_automatic_content_minimum(const struct style_box_style *self, size_t axis);
// An intrinsic maximum caps the automatic minimum at the size transferred through the preferred
// ratio.
bool style_box_style_ratio_can_grow_to_content(const struct style_box_style *self, size_t axis);
// Whether the width is `max-content` or `fit-content`, in a box that the cold flex path sizes in
// a flex container as one with an automatic width that nothing stretches.
bool style_box_style_fits_content(const struct style_box_style *self);
// Whether the box gives the same width to the boxes around it whatever it holds: it is out of the
// flow, or its automatic minimum is at most its width (CSS Flexbox 1 §4.5).
bool style_box_style_hides_content_width(const struct style_box_style *self);
// Whether each column that the style names has a fixed width.
bool style_box_style_has_fixed_columns(const struct style_box_style *self);
bool style_box_style_uses_intrinsic_keyword(const struct style_box_style *self, size_t axis);
bool style_box_style_has_intrinsic_bounds(const struct style_box_style *self, size_t axis);
// Whether the max-content contribution of the box follows from the max-content width of its
// content alone. A sizing keyword, a ratio, a table or a replaced box can read the minimum too.
bool style_box_style_reads_max_content_alone(const struct style_box_style *self);
bool style_box_style_has_content_block_limits(const struct style_box_style *self);
bool style_box_style_has_stretch_size(const struct style_box_style *self);
bool style_box_style_uses_stretch(const struct style_box_style *self, size_t axis);
// Before a flex item merges its preferred sizes with flex-specific keywords, both representations
// can require intrinsic measurement.
bool style_box_style_has_item_keywords(const struct style_box_style *self);
bool style_box_style_needs_general_sizing(const struct style_box_style *self);
// Whether no scrollbar gutter takes room, and no scroll container aligns baselines.
bool style_box_style_has_no_gutter(const struct style_box_style *self);
// Whether the cold flex path can lay out a container of this style, whatever it holds.
bool style_box_style_is_simple_flex(const struct style_box_style *self);
// `is_simple_flex` for a container whose width its parent has set.
bool style_box_style_is_simple_flex_of_width(const struct style_box_style *self);
// Whether the cold flex path can place and size an in-flow item of this style in its place.
bool style_box_style_is_plain_item(const struct style_box_style *self);
// `Self::is_plain_item`, for an item that already stands where its `order` puts it.
bool style_box_style_is_plain_once_ordered(const struct style_box_style *self);
// The yes answers of `is_simple_flex` and `is_plain_item` that one short look at a style proves,
// for `SubtreeHints::node_flags`. Every style write pays for it.
uint8_t style_box_style_cold_flex_flags(const struct style_box_style *self);
bool resolve_min_block_is_zero_or_unresolved(const struct style_box_style *style, const struct calc_table *calc);
// Overflow cannot add a scrollbar or reserve a gutter on either axis.
bool resolve_non_scrolling_overflow(const struct style_box_style *style);
struct min_max_sizes min_max_sizes_fixed(struct layout_unit size);
// The fit-content size in the offered space (CSS Sizing 3 §5.1).
struct layout_unit min_max_sizes_fit(struct min_max_sizes self, struct available offer);
// Intrinsic bounds and numeric limits meet at the border box. During intrinsic measurement no
// definite offer constrains fit-content.
struct layout_unit_x2 min_max_sizes_inline_limits(struct min_max_sizes self, const struct style_box_style *style, struct layout_unit_x2 arg2, struct layout_unit_option offer, bool ignore_bounds);
// Bound each content size by the box's limits. A `fit-content` limit is the content size itself
// (CSS Sizing 3 §5.1).
struct min_max_sizes min_max_sizes_contribution(struct min_max_sizes self, const struct style_box_style *style, struct layout_unit_x2 limits, bool ignore_bounds, struct size_keyword_option preferred, struct layout_unit_option specified);
// A preferred min-content or max-content collapses the range to one size. Fit-content keeps both
// endpoints until the offer is known.
struct min_max_sizes min_max_sizes_constrained(struct min_max_sizes self, struct layout_unit_x2 arg1, struct size_keyword_option preferred, struct layout_unit_option specified);
struct min_max_sizes intrinsic_input_inline_contribution(const struct intrinsic_input *self, const struct style_box_style *style, struct min_max_sizes sizes, struct layout_unit_x2 limits, struct layout_unit_option specified);
// Total padding, border and gutter on the logical inline and block axes.
bool resolve_box_edges(const struct style_box_style *style, struct layout_unit_option inline_, const struct calc_table *calc, struct layout_unit_x2 *out, enum unit_diagnostic *error);
// The inset includes any gutter already reserved by this formatting context.
struct layout_unit_x2 resolve_edge_extents(struct writing writing, struct layout_unit_x4 arg1, struct layout_sides inset);
struct inline_transfer inline_transfer_new(const struct style_box_style *style, struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges, struct layout_unit_option block, struct layout_unit_x2 arg4);
struct min_max_sizes inline_transfer_apply(const struct inline_transfer *self, struct min_max_sizes content);
// The size transferred through the ratio supplies the intrinsic limits.
struct layout_unit block_fit_resolve(struct block_fit self, const struct style_box_style *style, struct layout_unit content);
void block_fit_apply(struct block_fit self, struct constraint_space *space, const struct style_box_style *style, struct layout_unit content);
struct content_block_limits content_block_limits_from_style(const struct style_box_style *style);
bool content_block_limits_any(struct content_block_limits self);
// Supply the target, measured extent and resolved minimum in the same sizing box. An intrinsic
// maximum cannot lower that minimum.
struct layout_unit content_block_limits_apply(struct content_block_limits self, struct layout_unit target, struct layout_unit content, struct layout_unit minimum);
// Whether a block size the ratio supplies has the content as its minimum. A percentage without a
// basis takes the ratio's size too, but has no such minimum.
bool constraint_space_ratio_block_grows_to_content(const struct constraint_space *self, const struct style_box_style *style);
// Apply intrinsic block limits after fitting the inline axis. The parent owns fixed assignments
// and can request the unconstrained contribution.
struct layout_unit_option constraint_space_fit_ratio_block(const struct constraint_space *self, const struct style_box_style *style, struct layout_unit_option target, struct layout_unit_x2 limits, struct layout_unit_option (*transferred)(void *context), void *context);
bool constraint_space_needs_intrinsic_inline(const struct constraint_space *self, const struct style_box_style *style);
struct layout_unit_option constraint_space_inline_offer(const struct constraint_space *self);
// The content range supplies intrinsic keywords. Alignment can still require a different
// automatic size even at the same definite offer.
struct min_max_sizes_layout_unit_pair constraint_space_fit_intrinsic_inline(const struct constraint_space *self, const struct style_box_style *style, struct min_max_sizes sizes, struct inline_transfer_option transfer);
struct content_block_limits constraint_space_content_block_limits(const struct constraint_space *self, const struct style_box_style *style);
// Numeric and stretch bounds before resolving intrinsic keywords.
bool constraint_space_border_limits(const struct constraint_space *self, const struct style_box_style *style, size_t axis, struct layout_unit edges, const struct calc_table *calc, struct layout_unit_x2 *out, enum unit_diagnostic *error);
// The minimum size to the border box.
bool constraint_space_border_minimum(const struct constraint_space *self, const struct style_box_style *style, size_t axis, struct layout_unit edges, const struct calc_table *calc, struct layout_unit_option *out, enum unit_diagnostic *error);
// Resolve a preferred size or limit to the border box (CSS Sizing 4 §3.2).
bool constraint_space_border_size(const struct constraint_space *self, const struct style_box_style *style, size_t axis, struct length_value value, struct layout_unit edges, const struct calc_table *calc, struct layout_unit_option *out, enum unit_diagnostic *error);
// Fit the margin box to a definite size. Automatic margins count as zero and the content box
// cannot be negative.
bool resolve_stretch(const struct style_box_style *style, size_t axis, struct layout_unit_option basis, struct layout_unit_option inline_basis, struct layout_unit edges, const struct calc_table *calc, struct layout_unit_option *out, enum unit_diagnostic *error);
// Resolve an authored length once. Indefiniteness is separate from an invalid value.
bool resolve_length(struct length_value value, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_option *out, enum unit_diagnostic *error);
// A minimum size. Without a basis the percentage in a sum counts as zero and the rest still holds
// (CSS Sizing 3 §5.2.1).
bool resolve_minimum(struct length_value value, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_option *out, enum unit_diagnostic *error);
// Resolve each length against its own axis basis.
bool resolve_lengths_2(struct length_value_x2 values, struct layout_unit_option_x2 bases, const struct calc_table *calc, struct layout_unit_option_x2 *out, enum unit_diagnostic *error);
// Resolve each length against its own axis basis.
bool resolve_lengths_4(struct length_value_x4 values, struct layout_unit_option_x4 bases, const struct calc_table *calc, struct layout_unit_option_x4 *out, enum unit_diagnostic *error);
// An edge length: signed for a margin, and otherwise never below zero.
struct layout_unit resolve_held(bool signed_, struct layout_unit value);
bool resolve_edge(bool signed_, struct length_value value, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error);
bool resolve_all_zero_edges(const struct length_value_x4 *edges);
// Resolve four non-negative edge lengths (such as padding) against a shared basis.
bool resolve_nonneg_edges(const struct length_value_x4 *values, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_x4 *out, enum unit_diagnostic *error);
// A horizontal box's padding, and `padding` and `border` together in each axis.
bool resolve_pad_and_edges(const struct length_value_x4 *padding, struct layout_sides b, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_x4_layout_unit_x2_pair *out, enum unit_diagnostic *error);
// Resolve four signed edge lengths (such as margin, with `auto` mapped to zero) against a shared
// basis.
bool resolve_signed_edges(const struct length_value_x4 *values, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_x4 *out, enum unit_diagnostic *error);
// Used physical margins. CSS Box 4 §3.3 truncates adjoining margins before sizing and placement,
// while leaving their computed values intact.
bool resolve_margins(const struct style_box_style *style, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit_x4 *out, enum unit_diagnostic *error);
// ---- layout/api/src/style/slots.rs -------------------------------------------------------------

struct dependency_walk dependency_walk_new(struct node_key_option next, struct subtree_deps old, struct subtree_deps new, struct subtree_hints old_h, struct subtree_hints new_h);
struct keyword_walk keyword_walk_new(struct node_key_option next, struct keyword_uses old, struct keyword_uses new);
bool simple_tree_own_retire_slot(struct simple_tree *self);
struct epoch simple_tree_own_turn(struct simple_tree *self);
struct epoch simple_tree_own_begin_turn(struct simple_tree *self);
void simple_tree_own_touch_local(struct simple_tree *self, struct node_key key);
void simple_tree_touch_style(struct simple_tree *self, struct node_key key);
void simple_tree_bump_natural_gen(struct simple_tree *self);
void simple_tree_set_node_has_leaf(struct simple_tree *self, struct node_key key, bool has_leaf);
void simple_tree_replace_text(struct simple_tree *self, struct node_key key, struct slice bytes);
void simple_tree_set_epoch(struct simple_tree *self, struct node_key key, struct epoch epoch);
struct tree_node *simple_tree_node(struct simple_tree *self, struct node_key key);
struct tree_node *simple_tree_node_mut(struct simple_tree *self, struct node_key key);
// Whether the node is in the tree; an anonymous text key is while its owner is.
bool simple_tree_own_contains(struct simple_tree *self, struct node_key key);
void simple_tree_touch(struct simple_tree *self, struct node_key key);
void simple_tree_adjust(struct simple_tree *self, struct node_key_option next, struct subtree_deps old, struct subtree_deps new, struct subtree_hints old_h, struct subtree_hints new_h);
bool simple_tree_advance_deps(struct simple_tree *self, struct dependency_walk *walk, size_t *left);
void simple_tree_adjust_keywords(struct simple_tree *self, struct node_key_option parent, struct keyword_uses old, struct keyword_uses new);
bool simple_tree_advance_keywords(struct simple_tree *self, struct keyword_walk *walk, size_t *left);
// ---- layout/api/src/style/tree.rs --------------------------------------------------------------

bool simple_tree_layout_tree_retire_slot(struct simple_tree *self);
bool simple_tree_has_unread_keywords(struct simple_tree *self, struct node_key root);
bool simple_tree_layout_tree_contains(struct simple_tree *self, struct node_key node);
bool simple_tree_check_subtree(struct simple_tree *self, struct node_key node, struct layout_refusal *error);
bool simple_tree_has_leaf_storage(struct simple_tree *self);
struct measure_leaf_mut_option simple_tree_leaf_source(struct simple_tree *self, struct node_key node);
struct tree_mutations *simple_tree_mutations(struct simple_tree *self);
// Table membership, not source availability: a leaf awaiting a post for its current font is still
// a leaf, and its frame refuses.
bool simple_tree_has_measured_leaf(struct simple_tree *self, struct node_key node);
struct node_key_list simple_tree_children(struct simple_tree *self, struct node_key k);
struct node_key_option simple_tree_parent(struct simple_tree *self, struct node_key k);
const struct style_box_style *simple_tree_style(struct simple_tree *self, struct node_key k);
const struct style_text_style *simple_tree_text_style(struct simple_tree *self, struct node_key k);
struct u32_option simple_tree_paragraph_limit(struct simple_tree *self, struct node_key k);
struct slice simple_tree_text(struct simple_tree *self, struct node_key k);
struct slice_text_version_option_text_source_id_ref_triple simple_tree_text_source(struct simple_tree *self, struct node_key k);
struct epoch simple_tree_epoch(struct simple_tree *self, struct node_key k);
struct epoch simple_tree_style_epoch(struct simple_tree *self, struct node_key k);
struct u64_option simple_tree_natural_gen(struct simple_tree *self);
struct subtree_deps simple_tree_deps(struct simple_tree *self, struct node_key k);
struct subtree_hints simple_tree_hints(struct simple_tree *self, struct node_key k);
const struct calc_table *simple_tree_calc_table(struct simple_tree *self);
struct node_info simple_tree_node_info(struct simple_tree *self, struct node_key k);
// ---- layout/api/src/style/undo.rs --------------------------------------------------------------

// Whether `other` differs only in the pixels of its size (`LayoutTree::natural_gen`).
bool style_box_style_same_but_for_pixels(const struct style_box_style *self, const struct style_box_style *other);
// Compare every field of two `BoxStyle`s without cloning, optionally ignoring `inset` or
// `padding`.
bool style_box_style_eq_ignoring(const struct style_box_style *self, const struct style_box_style *other, bool ignore_inset, bool ignore_padding);
struct subtree_hints undo_unproven_hint(uint32_t unproven_natural_height);
bool undo_is_flex_column(const struct style_box_style *s);
// Whether a box as tall as its content passes that on to its items, so that one of them can have
// each excuse from reading its height.
struct bool_x2 undo_excuses(const struct style_box_style *s);
// True when `new_s` differs from `old_s` solely in interior container properties that cannot
// alter the `ConstraintSpace` or placement inputs `parent` constructs for `k`.
bool undo_self_only_style_change(const struct style_box_style *old_s, const struct style_box_style *new_s, const struct style_box_style *parent_s, struct layout_size_option prev_size, const struct calc_table *calc);
bool ancestor_undo_advance(struct ancestor_undo *self, struct simple_tree *tree, size_t *left);
bool ancestor_undo_pending(const struct ancestor_undo *self);
void ancestor_undo_record_child(struct ancestor_undo *self, struct tree_node *node, struct node_key parent, bool attaching);
bool simple_tree_is_placement_only(struct simple_tree *self, struct node_key k, struct node_key p, const struct style_box_style *style);
uint32_t simple_tree_text_style_unproven(struct simple_tree *self, struct node_key k);
void simple_tree_touch_mode(struct simple_tree *self, struct node_key k, bool local);
void simple_tree_adjust_maybe_crossed(struct simple_tree *self, struct node_key_option next, struct subtree_deps old, struct subtree_deps new, struct subtree_hints old_h, struct subtree_hints new_h, void (*crossed)(void *context, struct node_key), void *context);
struct height_readers simple_tree_height_readers(struct simple_tree *self, struct node_key k);
// Whether `k` is an item whose flex basis gives its height, so that its natural height was taken
// not to depend on a length in it (`natural_box`).
bool simple_tree_has_basis_height(struct simple_tree *self, struct node_key k);
// Whether an item of `k` has a flex basis that decides, by the direction of `k`, whether a length
// reads the height of `k`.
bool simple_tree_direction_decides_readers(struct simple_tree *self, struct node_key k);
// Tells the boxes above `k`, up to the first with a given height, that a length in its flow, or
// in that of a box beside it, began to read their heights. One may have kept a layout at its
// content height, which the length now changes. The counts of `Self::adjust_crossed_with` miss
// this where a hidden box already counts, where a flex basis stops giving a height, and where a
// length was excused.
void simple_tree_notify_block_reader(struct simple_tree *self, struct node_key k, struct height_readers before, void (*crossed)(void *context, struct node_key), void *context);
// Whether an excused item may be the only other growing one beside `k`. Many edits of a long list
// look at no more than 64 of its items each, and take one past those for excused.
bool simple_tree_may_be_beside_excused(struct simple_tree *self, struct node_key k);
void simple_tree_detach_parent(struct simple_tree *self, struct node_key k, void (*crossed)(void *context, struct node_key), void *context);
void simple_tree_clear_shared_dependencies(struct simple_tree *self);
const struct shared_style_meta *simple_tree_known_meta(struct simple_tree *self, struct style_box_style *style);
struct node_key simple_tree_insert_box(struct simple_tree *self, struct node_key_option parent, struct style_box_style *style, void (*crossed)(void *context, struct node_key), void *context);
enum style_change_kind simple_tree_set_shared_style_inner(struct simple_tree *self, struct node_key k, struct style_box_style *style, struct layout_size_option prev_frag_size, void (*crossed)(void *context, struct node_key), void *context);
void simple_tree_set_text_style_inner(struct simple_tree *self, struct node_key k, struct style_text_style style, void (*crossed)(void *context, struct node_key), void *context);
// Update `k`'s paragraph line-clamp limit without walking ancestor epochs.
void simple_tree_set_paragraph_limit_local(struct simple_tree *self, struct node_key key, struct u32_option limit);
void simple_tree_set_paragraph_limit_inner(struct simple_tree *self, struct node_key key, struct u32_option limit, bool local);
void simple_tree_set_text_inner(struct simple_tree *self, struct node_key k, struct slice text, void (*crossed)(void *context, struct node_key), void *context);
void simple_tree_reparent_inner(struct simple_tree *self, struct node_key k, struct node_key p, size_t index, void (*crossed)(void *context, struct node_key), void *context);
struct tree_node *simple_tree_retire_node_slot(struct simple_tree *self, struct node_key k);
// O(1) snapshot of one node's own mutable fields for transactional rollback.
struct node_fields_snapshot simple_tree_snapshot_fields(struct simple_tree *self, struct node_key k, struct node_key_epoch_pair_option parent_epoch);
struct stored_text *simple_tree_stored_text(struct simple_tree *self, struct node_key k);
struct style_text_style *simple_tree_stored_text_style(struct simple_tree *self, struct node_key k);
// Restore a node's fields and prepare the repair of its ancestor summaries.
void simple_tree_restore_fields(struct simple_tree *self, struct node_key k, struct node_fields_snapshot snap, struct ancestor_undo *walk);
void simple_tree_restore_text_field(struct simple_tree *self, struct node_key k, struct text_field_undo field, struct epoch old_epoch, struct ancestor_undo *walk);
// One step of putting a reparented node back; whether it is back. A node given another parent is
// detached by one step and attached to its former parent by the next: the detach's ancestor
// repairs read child indices in the former parent, so its children move only once those repairs
// have finished.
bool simple_tree_undo_reparent(struct simple_tree *self, struct node_key key, struct node_key_size_pair_option former, struct ancestor_undo *walk);
uint8_t simple_tree_compute_node_flags(const struct style_box_style *s, const struct style_text_style *text_style, const struct calc_table *calc, struct subtree_deps box_deps);
// Read before a style edit, while the subtree totals still describe the old box.
struct subtree_deps simple_tree_previous_box_deps(struct simple_tree *self, struct node_key k);
void simple_tree_refresh_node_flags(struct simple_tree *self, struct node_key k, struct subtree_deps_option known);
struct subtree_hints simple_tree_style_hints(const struct style_box_style *s, const struct calc_table *calc, struct subtree_deps deps);
// Undo `insert_box` in O(depth + siblings), restoring exact slot/free-list state without
// advancing generation.
void simple_tree_undo_insert(struct simple_tree *self, struct node_key k, bool grew_slots, struct ancestor_undo *walk);
size_t simple_tree_slot_count(struct simple_tree *self);
bool simple_tree_will_grow_slots(struct simple_tree *self);
// Rebuild the free list from high to low so the next insert takes the lowest hole. Only a
// committed turn can change the order of reuse.
bool simple_tree_trim_post_burst(struct simple_tree *self, bool start, bool commit);
// Remove a single node while capturing everything needed for exact O(1) rollback. Its children
// are orphaned after, by `orphan_children`.
struct removed_node simple_tree_remove_one_capturing(struct simple_tree *self, struct node_key k, struct node_key_list *crossed, bool save_leaf);
// Leaves up to 64 more children of a removed box without a parent, each at the turn's epoch, and
// returns them.
struct node_key_list simple_tree_orphan_children(struct simple_tree *self, struct removed_node *removed);
// Gives up to 64 children of a removed box their parent, place and epoch back, before the box
// itself is restored; whether more remain.
bool simple_tree_restore_children(struct simple_tree *self, struct removed_node *removed);
// Exact inverse of `remove_one_capturing`, once `restore_children` has restored every child.
void simple_tree_restore_removed(struct simple_tree *self, struct removed_node removed, struct ancestor_undo *walk);
// Whether `orphan_children` has taken every child.
bool removed_node_orphaned(const struct removed_node *self);
// ---- layout/api/src/style_forms.rs -------------------------------------------------------------

struct slice size_keyword_name(enum size_keyword self);
bool size_keyword_is_intrinsic(enum size_keyword self);
// Evaluate an intrinsic size keyword given `(min_content, max_content)` and an optional definite
// available offer (all in the same box model: border-box or content-box).
struct layout_unit_option size_keyword_evaluate(enum size_keyword self, struct min_max_sizes sizes, struct layout_unit_option available);
struct text_indent text_indent_default(void);
const struct text_properties *shared_text_properties_deref(const struct shared_text_properties *self);
bool shared_text_properties_equal(const struct shared_text_properties *self, const struct shared_text_properties *other);
struct slice_option shared_text_properties_unsupported(const struct shared_text_properties *self, const struct style_text_style *style, struct writing_option paragraph);
// A computed property the host's paragraph measurement cannot express.
struct slice_option shared_text_properties_unsupported_measurement(const struct shared_text_properties *self, const struct style_text_style *style, struct writing writing);
// Resolve the paragraph's first-line offset against its content box.
bool text_properties_resolve_indent(const struct text_properties *self, struct layout_unit_option basis, const struct calc_table *calc, struct layout_unit *out, struct layout_refusal *error);
struct layout_unit_option style_text_style_used_line_height(const struct style_text_style *self);
// Computed font size (`1em`) converted once to `LayoutUnit` (nearest, ties away from zero).
bool style_text_style_font_size_unit(const struct style_text_style *self, struct layout_unit *out, enum unit_diagnostic *error);
// ---- layout/api/src/types.rs -------------------------------------------------------------------

// The generation bit that marks an anonymous text key. A tree's own generations stay below it.
extern const uint32_t NODE_KEY_ANONYMOUS_TEXT;
// The anonymous block box that holds this node's own text where it becomes a flex or grid item
// (CSS Display 3 §2.5, CSS Flexbox 1 §4, CSS Grid 2 §6). A tree answers for this key: no
// children, the owner's text and text style, and a block style that inherits the owner's writing
// mode, direction and text orientation.
struct node_key node_key_anonymous_text(struct node_key self);
bool node_key_is_anonymous_text(struct node_key self);
// The node whose text an anonymous text key holds; the key itself otherwise.
struct node_key node_key_owner(struct node_key self);
struct exclusion_space_id exclusion_space_id_new(uint32_t id);
uint32_t exclusion_space_id_get(struct exclusion_space_id self);
struct break_token_id break_token_id_new(uint32_t id);
uint32_t break_token_id_get(struct break_token_id self);
struct estimate_revision estimate_revision_new(uint64_t serial);
bool types_writing_mode_is_vertical(enum types_writing_mode self);
bool types_writing_mode_is_unsupported(enum types_writing_mode self);
// CSS Writing Modes 4 §4.2 keeps the alphabetic baseline for sideways text.
bool text_orientation_uses_central_baseline(enum text_orientation self, enum types_writing_mode mode);
extern const struct break_rules BREAK_RULES_COLUMN;
extern const struct break_rules BREAK_RULES_COLUMN_CONTENT;
// Inside a box `block` high.
struct baselines baselines_clamped(struct baselines self, struct layout_unit block);
// A missing last baseline falls back to the first line.
struct layout_unit_option baselines_for_alignment(struct baselines self, bool last);
// A flex or grid container without a shared baseline exports the baselines of its edge items.
// Only matching block progressions can supply a line directly in the container's coordinates.
struct layout_unit_x2 baselines_for_export(struct baselines self, enum types_writing_mode parent, enum text_orientation orientation, enum types_writing_mode item, struct layout_unit block);
// Offset from the container's logical start and whether the group aligns to its end. CSS Align 3
// §9 pairs opposite preferences when the items' lines progress in opposite directions.
struct layout_unit_bool_pair baselines_in_axis(struct baselines self, struct writing parent, enum text_orientation orientation, size_t axis, enum types_writing_mode item, struct layout_unit size, bool last);
// Inline and block extents do not depend on which edge is the start.
struct layout_unit_x2 types_logical_size(struct writing writing, struct layout_size size);
struct layout_size types_physical_size(struct writing writing, struct layout_unit_x2 arg1);
struct layout_sides types_physical_sides(struct layout_unit_x4 arg0);
// Physical low and high sides of the inline (0) or block (1) axis, indexed into top, right,
// bottom, left.
struct size_x2 writing_axis_sides(struct writing self, size_t axis);
// The same indices ordered from logical start to logical end.
struct size_x2 writing_logical_sides(struct writing self, size_t axis);
// Whether each physical start side is the right or bottom side.
struct bool_x2 writing_reversed_physical_axes(struct writing self);
// The border-box offset of a box with both insets of `axis` automatic. An alignment in a space is
// resolved here, by the box that is the containing block, with its padding box and its own
// direction: spare space is halved toward zero from the space's start in that direction, and a
// safe alignment holds a box that overflows the space at that start.
struct layout_unit out_of_flow_static_offset(struct out_of_flow self, size_t axis, struct layout_unit extent, struct layout_sides margins, struct positioning_container containing);
// Space for fit-content sizing with both insets automatic.
struct layout_unit out_of_flow_static_offer(struct out_of_flow self, size_t axis, struct layout_unit origin, struct layout_unit size);
struct out_of_flow out_of_flow_forwarded(struct out_of_flow self, struct layout_point offset, const struct fragment *fragment, struct layout_tree *tree);
// Edges count as inline dependencies even when an orthogonal item receives the containing block's
// inline size on its block axis.
bool subtree_deps_reads_basis(struct subtree_deps self, size_t axis, bool orthogonal_flow);
void subtree_deps_replace(struct subtree_deps *self, struct subtree_deps old, struct subtree_deps new);
extern const uint8_t SUBTREE_HINTS_NODE_NO_OWN_INLINE_BASIS;
extern const uint8_t SUBTREE_HINTS_NODE_FIXED_PX_INLINE;
// A flex container whose own box reads no percentage of a height. Its items' percentages refer to
// its own height, so the height given for percentages does not reach them.
extern const uint8_t SUBTREE_HINTS_NODE_NO_OWN_BLOCK_BASIS;
// A box whose own width is the one percentage of a width it reads: none where its width is given.
extern const uint8_t SUBTREE_HINTS_NODE_ONLY_WIDTH_READS_BASIS;
// `BoxStyle::is_simple_flex` holds. Read by `NodeInfo::is_simple_flex`.
extern const uint8_t SUBTREE_HINTS_NODE_SIMPLE_FLEX;
// `BoxStyle::is_plain_item` holds, for a measured leaf too. Read by `NodeInfo::is_plain_item`.
extern const uint8_t SUBTREE_HINTS_NODE_PLAIN_ITEM;
// A flex container. The height offered to it is no size of its own and reaches no box below: its
// items are offered its own height, or none. It reads the offer only as `MinContent`, or as the
// height to measure against (`ConstraintSpace::block_measurement_target`).
extern const uint8_t SUBTREE_HINTS_NODE_NO_OWN_BLOCK_OFFER;
// Conservative default-deny summary for trees or synthetic nodes that do not track hints.
extern const struct subtree_hints SUBTREE_HINTS_UNPROVEN;
bool subtree_hints_node_no_own_inline_basis(struct subtree_hints self);
bool subtree_hints_node_no_inline_basis_at_given_width(struct subtree_hints self);
bool subtree_hints_node_fixed_px_inline(struct subtree_hints self);
bool subtree_hints_node_no_own_block_offer(struct subtree_hints self);
bool subtree_hints_node_no_own_block_basis(struct subtree_hints self);
bool subtree_hints_counts_equal(struct subtree_hints self, struct subtree_hints other);
void subtree_hints_replace(struct subtree_hints *self, struct subtree_hints old, struct subtree_hints new);
#endif
