// Unified inline formatting (LLP 1186).
#ifndef COMPILER_TEXT_H
#define COMPILER_TEXT_H
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"
#include "../text-tables/text-tables.h"

struct checkpoint {
    size_t byte;
    uint8_t base;
    enum bidi_class strong;
    uint8_t level;
    enum bidi_class resolved;
};

struct checkpoint_list {
    struct checkpoint *at;
    uint32_t count, room;
};

struct bidi_paragraph {
    uint8_t base;
    struct bidi_class_list original;
    struct bidi_class_list classes;
    struct u8_option_list levels;
    struct checkpoint_list checkpoints;
};

struct visual_line {
    struct u8_option_list levels;
    struct size_list order;
};

enum visual_phase_kind : uint8_t {
    VISUAL_PHASE_RESET,
    VISUAL_PHASE_GATHER,
    VISUAL_PHASE_FIND_RUN,
    VISUAL_PHASE_EXTEND_RUN,
    VISUAL_PHASE_REVERSE_RUN,
};
struct visual_phase {
    enum visual_phase_kind kind;
    union {
        struct {
            size_t start;
        } extend_run;
        struct {
            size_t left;
            size_t right;
            size_t next;
        } reverse_run;
    };
};

struct visual_order {
    struct size_range range;
    uint8_t base;
    struct size_u8_pair_option hyphen;
    bool reset;
    bool keep_spaces;
    uint8_t level;
    uint8_t lowest_odd;
    struct visual_phase phase;
    size_t cursor;
    // Give each character X9 removed a paint position (the painter's order); the algorithm's
    // own visual line leaves them out.
    bool paint_positions;
    // A removed character is painted at the level of the cell after it.
    bool beside_next;
    // Cells from here to the line's end are white space and out-of-flow places, which do not
    // end the line's trailing white space.
    size_t places;
    // The search for the level a removed character takes from the character before it: the
    // lowest cell it has read, and whether that cell has a level. The removed characters
    // before this one share it.
    struct size_bool_pair_option seek;
    struct visual_line result;
};

struct bidi_status {
    uint8_t level;
    struct bidi_class_option override_dir;
    bool isolate;
};

enum items_item_kind_kind : uint8_t {
    ITEMS_ITEM_KIND_TEXT,
    ITEMS_ITEM_KIND_INLINE_BOX_START,
    ITEMS_ITEM_KIND_INLINE_BOX_END,
    ITEMS_ITEM_KIND_EMPTY_INLINE,
    ITEMS_ITEM_KIND_ATOMIC_INLINE,
    ITEMS_ITEM_KIND_FORCED_BREAK,
    ITEMS_ITEM_KIND_TAB,
    ITEMS_ITEM_KIND_SOFT_HYPHEN,
    ITEMS_ITEM_KIND_BIDI_CONTROL,
};
struct items_item_kind {
    enum items_item_kind_kind kind;
    union {
        struct {
            struct node_key node;
            enum types_direction direction;
            bool continuation;
            struct layout_unit padding_start;
            struct layout_unit border_start;
            struct layout_unit margin_start;
            struct style_vertical_align vertical_align;
            // No padding, border or margin on any side and not positioned: the box's
            // rectangles are those of its contents.
            bool paint_only;
        } inline_box_start;
        struct {
            struct node_key node;
            struct layout_unit padding_end;
            struct layout_unit border_end;
            struct layout_unit margin_end;
        } inline_box_end;
        struct {
            bool decorated;
        } empty_inline;
        struct {
            struct node_key node;
            struct layout_unit width;
            struct layout_unit height;
            struct layout_unit baseline;
            struct style_vertical_align vertical_align;
            // The place of an out-of-flow box: it has no fragment on the line, so
            // white space before it at a line's end is still the line's trailing
            // white space (CSS Text 3 §4.1.3).
            bool out_of_flow;
        } atomic_inline;
        uint32_t bidi_control;
    };
};

struct items_item_kind_option {
    bool some;
    struct items_item_kind value;
};

struct text_source_piece {
    struct size_range source;
    size_t style;
    struct items_item_kind_option marker;
};

enum grapheme_bounds_kind : uint8_t {
    GRAPHEME_BOUNDS_EVERY_BYTE,
    GRAPHEME_BOUNDS_EXPLICIT,
};
// Compact grapheme-cluster boundaries. Pure ASCII without `\r` has a boundary at every byte
// offset `0..=len` without allocating a `Vec<usize>`.
struct grapheme_bounds {
    enum grapheme_bounds_kind kind;
    union {
        size_t every_byte;
        struct size_list explicit;
    };
};

struct itemize_run {
    struct size_range bytes;
    struct bidi_level level;
    enum gen_script_script script;
    struct font_instance font;
    size_t style;
};

struct itemize_run_list {
    struct itemize_run *at;
    uint32_t count, room;
};

struct itemize_edge_list {
    struct itemize_edge *at;
    uint32_t count, room;
};

struct itemize_inline_box_list {
    struct itemize_inline_box *at;
    uint32_t count, room;
};

struct itemization {
    struct itemize_run_list runs;
    size_t committed_through;
    struct itemize_edge_list edges;
    struct itemize_inline_box_list boxes;
    // Innermost box containing each scalar. Empty when `boxes` is empty.
    struct size_option_list contexts;
};

struct inline_edge {
    struct layout_unit decoration;
    struct layout_unit margin;
};

struct inline_edge_x2 {
    struct inline_edge at[2];
};

struct itemize_inline_box {
    struct size_option parent;
    struct node_key node;
    struct style_vertical_align align;
    size_t style;
    enum types_direction direction;
    struct size_range cells;
    struct bool_x2 boundaries;
    // Advance of the inline-axis edges, before and after the box's contents.
    struct inline_edge_x2 edges;
    // The box generates no rectangle of its own (`paint_only`).
    bool culled;
};

struct itemize_edge {
    size_t byte;
    bool start;
    double width;
    bool split;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_scalar_size_size_option_triple {
    struct scalar_size_size_option_triple_list_list full;
    struct scalar_size_size_option_triple_list last;
};

// The open brackets of a flow, innermost last. A closing bracket finds the innermost bracket it
// closes without a search: `innermost` holds that bracket's place for each closing bracket, and
// an open bracket holds the place of the one below it that the same bracket closes, which is the
// innermost again once it has gone. The stack is written in parts, so a bracket pushed moves none
// before it (LLP 1186 §3.3).
struct open {
    // Each open bracket: its closing bracket, its cell, and that place below it.
    struct work_parts_scalar_size_size_option_triple stack;
    struct scalar_size_map innermost;
};

enum script_set_kind : uint8_t {
    SCRIPT_SET_EMPTY,
    SCRIPT_SET_ONE,
    SCRIPT_SET_MANY,
};
struct script_set {
    enum script_set_kind kind;
    union {
        enum gen_script_script one;
        struct gen_script_script_list many;
    };
};

enum scripts_kind : uint8_t {
    SCRIPTS_UNIFORM,
    SCRIPTS_PER_CELL,
};
struct scripts {
    enum scripts_kind kind;
    union {
        enum gen_script_script uniform;
        struct gen_script_script_list per_cell;
    };
};

// The parts of the place rule (LLP 1186). A development paragraph can leave one out, so that a
// captured control family shows which of its controls each decides (LLP 1177.010 W1); a release
// build cannot.
enum place_rule : uint8_t {
    // A box whose entire text collapses keeps an empty inline position.
    PLACE_RULE_COLLAPSED_BOX,
    // A preserved newline supplies its source range at the line edge.
    PLACE_RULE_NEWLINE_RANGE,
    // A forced ending outside a kept space’s bidi item follows its soft wrap.
    PLACE_RULE_WRAP_BEFORE_NEWLINE,
    // A preserved tab spans the distance to its stop in text selection.
    PLACE_RULE_TAB_RANGE,
    // A directional mark occupies its source position in the visual line.
    PLACE_RULE_DIRECTIONAL_MARK,
    // A discretionary hyphen has a source position and a separate painted glyph.
    PLACE_RULE_DISCRETIONARY_PIECE,
    // A word ending in a discretionary hyphen must fit before its following space.
    PLACE_RULE_HYPHEN_BEFORE_SPACE,
    // Break-spaces fits bidi text items and publishes a space at its visual level.
    PLACE_RULE_BREAK_SPACES_LEVEL,
    // A paragraph’s first preserved spaces are a separate text item.
    PLACE_RULE_LEADING_SPACE_RUN,
    // A fitting soft continuation of a hanging text item splits at its first space.
    PLACE_RULE_SPACE_AFTER_PLACE,
    // A break between preserved spaces also falls after the intervening places.
    PLACE_RULE_PLACE_BETWEEN_SPACES,
    // A soft break projected through separated places retains the leading opportunity.
    PLACE_RULE_SEPARATED_PLACES,
    // An overflowing word keeps the place within a continuous run of hanging space.
    PLACE_RULE_OVERFLOWING_WORD,
    // White-space collapsing reads past a place.
    PLACE_RULE_COLLAPSING,
    // A line's leading collapsible spaces are removed past a place.
    PLACE_RULE_LEADING_TRIM,
    // White space before a place that ends a line trails by its own `white-space`, not the
    // place's.
    PLACE_RULE_TRAILING_TRIM,
    // White space a reordered line keeps before its last places is reset.
    PLACE_RULE_RESET,
    // A wrap the text allows where a place stands may fall on either side of it.
    PLACE_RULE_WRAP,
    // A soft hyphen taken before a place draws its hyphen.
    PLACE_RULE_SOFT_HYPHEN,
    // A paragraph's last break stays its end where an empty inline box and a place end the
    // paragraph.
    PLACE_RULE_END_STAYS,
    // A character the reordering removed is painted beside the cell after it on its line, at
    // that cell's level.
    PLACE_RULE_REMOVED_BESIDE_NEXT,
};

struct items_item {
    struct items_item_kind kind;
    struct size_range bytes;
    struct size_range source;
    size_t style;
};

struct items_item_list_list {
    struct items_item_list *at;
    uint32_t count, room;
};

struct items_item_list {
    struct items_item *at;
    uint32_t count, room;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_items_item {
    struct items_item_list_list full;
    struct items_item_list last;
};

struct items_item_list_option {
    bool some;
    struct items_item_list value;
};

struct items_items {
    struct slice text;
    struct work_parts_items_item items;
    struct items_item_list_option contiguous;
    struct fragment_arena_option releases;
    struct size_size_pair_list_option utf16;
    // The open inline boxes and whether each, or a box around it, has an edge: an empty box's
    // paint position is derived here, so every path that builds items (the collector, an
    // edit's window) makes the same.
    struct node_key_bool_pair_list open;
};

// Rare out-of-band payload for an `ItemKind::AtomicInline` cell, stored in `Flow::atomics` so
// plain text cells stay 20 bytes (LLP 1186.004 S1).
struct atomic_cell {
    struct node_key node;
    struct layout_unit width;
    struct layout_unit height;
    struct layout_unit baseline;
    struct style_vertical_align vertical_align;
    bool out_of_flow;
};

// Compact 8-byte cell in a collapsed paragraph flow (LLP 1186.004 S1). Source ranges and style
// indices live in optional side tables on `Flow` (`sources`, `cell_styles`), costing zero bytes
// on plain single-style text.
struct items_cell {
    uint32_t byte;
    // Bits 0..21 hold the scalar, bit 21 the collapsed wrap, bits 22..24 a place's following
    // separator, bits 24..28 the tag and bit 28 whether letter spacing follows.
    uint32_t ch_and_tag;
};

struct items_cell_list {
    struct items_cell *at;
    uint32_t count, room;
};

struct u32_atomic_cell_pair_list {
    struct u32_atomic_cell_pair *at;
    uint32_t count, room;
};

struct items_flow {
    struct shape_paragraph text;
    struct items_cell_list cells;
    struct items_item_list edges;
    // Optional per-cell `(source_start, source_end)` pairs; empty when every cell maps 1-to-1
    // to `cell.byte()..cell.byte() + cell.ch().len_utf8()`.
    struct u32_u32_pair_list sources;
    // Optional per-cell style indices; empty when every cell uses style `0`.
    struct u32_list cell_styles;
    struct u32_atomic_cell_pair_list atomics;
    bool has_paint_positions;
    struct u32_list space_or_hyphen_shapes;
    // An out-of-flow box has its place in the paragraph.
    bool has_place;
    struct u32_list indices;
};

struct token {
    enum line_break_class class;
    uint32_t ch;
    bool zwj_end;
};

struct size_token_pair {
    size_t first;
    struct token second;
};

struct size_token_pair_x4 {
    struct size_token_pair at[4];
};

struct token_stream_callback {
    struct slice chars;
    bool (*strict)(void *context, size_t);
    void *strict_context;
    struct size_token_pair_x4 buf;
    size_t head;
    size_t len;
};

struct token_option {
    bool some;
    struct token value;
};

struct break_state {
    struct token_option last;
    struct token_option before;
    struct line_break_class_option non_space;
    bool initial_quote_after_prefix;
    bool numeric;
    bool numeric_close;
    bool ri_odd;
};

struct css_line_break_config {
    enum style_white_space white_space;
    enum line_break line_break;
    enum word_break word_break;
    enum style_overflow_wrap overflow_wrap;
    struct lang lang;
};

enum break_kind : uint8_t {
    BREAK_KIND_SOFT,
    BREAK_KIND_FORCED,
    BREAK_KIND_EMERGENCY,
    BREAK_KIND_END,
};

struct css_break {
    size_t byte;
    enum break_kind kind;
    struct break_state after_lookahead;
    struct break_state state;
};

struct css_break_list {
    struct css_break *at;
    uint32_t count, room;
};

// The breaks of the projected text at their bytes in the flow.
struct css_restored {
    struct css_break_list breaks;
};

struct size_break_kind_pair_list {
    struct size_break_kind_pair *at;
    uint32_t count, room;
};

struct break_input {
    struct items_flow visible;
    struct size_list original;
    // Opportunities hidden when a place or empty inline is projected out.
    struct size_break_kind_pair_list extra;
};

enum shaping_joining : uint8_t {
    SHAPING_JOINING_VIRTUAL_JOINER,
    SHAPING_JOINING_WHOLE_RUN,
};

struct lines_settings {
    struct layout_unit width;
    struct layout_unit indent;
    double tab_size;
    enum types_direction direction;
    enum shaping_joining joining;
    // The `calc()` expressions of the paragraph's vertical alignments, by the `CalcId` its
    // styles carry.
    struct calc_expression_list vertical_calc;
};

struct placed_glyph {
    struct glyph glyph;
    struct size_range source;
    struct font_instance font;
    struct layout_unit inline_;
    struct layout_unit baseline;
};

struct placed_atomic {
    struct node_key node;
    struct size_range source;
    struct layout_unit inline_;
    struct layout_unit top;
    struct layout_size size;
};

struct placed_inline {
    struct node_key node;
    size_t style;
    struct layout_unit inline_;
    struct layout_unit width;
    struct layout_unit baseline;
    // The piece carries the box's physical left and right decorations.
    struct bool_x2 edges;
    // A culled box's rectangle that is a descendant box's border area: that box, whose
    // padding and border give the block-axis extent.
    struct node_key_option extent_of;
    // A culled box's rectangle that is an atomic inline's border box: its top from the line
    // box's top and its height.
    struct layout_unit_x2_option atomic;
};

// A selection interval anchored to the visual pen that precedes it.
struct placed_text_range {
    size_t byte;
    struct line_text_range range;
    // Number of glyphs already painted at this point in visual order.
    size_t glyphs_before;
    // Advance from the previous glyph or interval end, or from the line origin.
    struct layout_unit gap;
    // Advance assigned by the logical tab stop before visual reordering.
    struct layout_unit advance;
};

struct placed_glyph_list {
    struct placed_glyph *at;
    uint32_t count, room;
};

struct placed_text_range_list {
    struct placed_text_range *at;
    uint32_t count, room;
};

struct placed_atomic_list {
    struct placed_atomic *at;
    uint32_t count, room;
};

struct placed_inline_list {
    struct placed_inline *at;
    uint32_t count, room;
};

struct lines_line {
    struct size_range bytes;
    struct size_range source;
    struct layout_unit block;
    struct layout_unit origin;
    struct layout_unit height;
    struct layout_unit baseline;
    struct layout_unit used;
    // Available inline advance after exclusions and indent.
    struct layout_unit available;
    // Inline extent including the shaped ranges' outward snapping.
    struct layout_unit scrollable_width;
    // Full-fragment selection and the signed scroll advance of its text run.
    struct line_selection_extension_layout_unit_pair_option selection_extension;
    // Flow byte of the soft hyphen for which paint chose a glyph.
    struct size_option discretionary;
    bool forced;
    bool empty_inline_line;
    // The inline interval of the line's hanging white space (CSS Text 3 §4.1.3), which takes
    // no part in scrollable overflow.
    struct layout_unit_x2_option hanging;
    // `used` and the spaces that hang conditionally at a forced or final break, which count
    // toward max-content (CSS Text 3 §4.1.3).
    struct layout_unit max_content_used;
    bool shifted_baselines;
    struct placed_glyph_list glyphs;
    // Glyphless selection intervals and their flow bytes for relative positioning.
    struct placed_text_range_list text_ranges;
    struct placed_atomic_list atomics;
    struct placed_inline_list pieces;
    struct shape_failure_option shape_failure;
};

struct cached_run_list {
    struct cached_run *at;
    uint32_t count, room;
};

// The partially prepared runs have the same release owner as a completed paragraph.
struct cached_runs {
    struct cached_run_list values;
    struct fragment_arena_option releases;
};

struct tab_stop {
    double interval;
    double minimum;
};

// A forced newline after a hanging run can leave the inline edges on the preceding line. Keep the
// widths before and through the spaces so tab stops and edge overflow survive a pause in the
// scan.
struct hanging {
    double before;
    double through;
    bool resumed;
    bool opening_overflows;
};

struct hanging_option {
    bool some;
    struct hanging value;
};

// Candidate ends increase monotonically. Each preserved tab is visited once per line.
struct lines_measure {
    size_t start;
    struct hanging_option hanging;
    bool word_overflow;
    size_t settled;
    size_t next_tab;
    size_t next_edge;
    double x;
    double origin;
};

enum candidate_action : uint8_t {
    CANDIDATE_ACTION_SKIP,
    CANDIDATE_ACTION_STOP,
    CANDIDATE_ACTION_PUSH,
    CANDIDATE_ACTION_END,
    CANDIDATE_ACTION_WRAP_NEWLINE,
};

struct break_point_list {
    struct break_point *at;
    uint32_t count, room;
};

struct break_point_list_x2 {
    struct break_point_list at[2];
};

struct paint_slot_list {
    struct paint_slot *at;
    uint32_t count, room;
};

struct alignment_group_list {
    struct alignment_group *at;
    uint32_t count, room;
};

enum alignment_phase_kind : uint8_t {
    ALIGNMENT_PHASE_CELLS,
    ALIGNMENT_PHASE_PARENTS,
    ALIGNMENT_PHASE_OPEN,
    ALIGNMENT_PHASE_RESOLVE,
};
struct alignment_phase {
    enum alignment_phase_kind kind;
    union {
        struct size_option parents;
        size_t resolve;
    };
};

struct alignment_alignment {
    struct alignment_group_list groups;
    struct size_list active;
    struct size_list opening;
    size_t cell;
    size_t end;
    struct alignment_phase phase;
    bool shifted;
};

struct alignment_alignment_option {
    bool some;
    struct alignment_alignment value;
};

struct paint_scratch {
    struct paint_slot_list slots;
    struct size_list order;
    struct u8_option_list order_levels;
    struct glyph_list_list spills;
    struct alignment_alignment_option alignment;
};

struct lines_scan {
    struct lines_measure measure;
    double origin;
    double width;
    size_t next;
    // Where the line's first content begins: no line ends before it.
    size_t leading;
    // While measuring a candidate, the end still to check for bidi controls.
    struct size_option measuring;
    struct bool_x2 seen;
};

struct lines_scan_option {
    bool some;
    struct lines_scan value;
};

enum attempt_kind : uint8_t {
    ATTEMPT_LAST,
    ATTEMPT_PROBE,
    ATTEMPT_BEST,
};
struct attempt {
    enum attempt_kind kind;
    union {
        struct size_range probe;
        size_t best;
    };
};

struct direct_ltr {
    struct size_range indices;
    size_t cluster_end;
    struct size_range source;
    double inline_;
    double advance;
    struct layout_unit baseline;
};

struct shaping_edges {
    bool join_start;
    bool join_end;
    bool hyphen;
};

enum shape_stage : uint8_t {
    SHAPE_STAGE_START,
    SHAPE_STAGE_SCAN,
    SHAPE_STAGE_BUILD,
    SHAPE_STAGE_REQUEST,
    SHAPE_STAGE_VALIDATE,
    SHAPE_STAGE_PROJECT,
};

struct shape_buffer {
    struct shape_paragraph text;
    struct u32_option_list sources;
};

struct shape_buffer_option {
    bool some;
    struct shape_buffer value;
};

struct isolated_shape {
    struct size_range target;
    struct size_range selected;
    struct shaping_edges edges;
    struct font_instance font;
    struct bidi_level level;
    struct shaper_script script;
    struct lang lang;
    struct feature_set_id features;
    enum shape_stage stage;
    size_t cursor;
    struct shape_buffer_option buffer;
    bool substituted;
    struct shaped_run_option reply;
    size_t write;
};

enum glyphs_kind : uint8_t {
    GLYPHS_CACHED,
    GLYPHS_SHAPED,
};
struct glyphs {
    enum glyphs_kind kind;
    union {
        struct size_range cached;
        struct shaped_run shaped;
    };
};

enum leaf_kind : uint8_t {
    LEAF_TEXT,
    LEAF_HYPHEN,
    LEAF_TAB,
    LEAF_BOX,
    LEAF_ATOMIC,
};
// What one rectangle of a culled box is: a run of consecutive text of the box or of one culled
// descendant (each text its own rectangle, in the box's font at its baseline, which a culled box
// shares with its culled descendants); a tab; a descendant box that generates a rectangle (one
// with edges, or an empty one); or an atomic inline (the pinned browser's culled-inline
// controls).
struct leaf {
    enum leaf_kind kind;
    union {
        size_t text;
        size_t tab;
        struct {
            size_t first;
            size_t second;
        } box;
        struct node_key atomic;
    };
};

struct leaf_option {
    bool some;
    struct leaf value;
};

struct leaf_option_option {
    bool some;
    struct leaf_option value;
};

enum paint_phase_kind : uint8_t {
    PAINT_PHASE_TRIM,
    PAINT_PHASE_DIRECT_LTR,
    PAINT_PHASE_SLOTS,
    PAINT_PHASE_RUN,
    PAINT_PHASE_SHAPE,
    PAINT_PHASE_GLYPHS,
    PAINT_PHASE_METRICS,
    PAINT_PHASE_ALIGN,
    PAINT_PHASE_WIDTH,
    PAINT_PHASE_VISUAL,
    PAINT_PHASE_OBSERVE,
    PAINT_PHASE_OBSERVE_BOX,
    PAINT_PHASE_ATTACH,
    PAINT_PHASE_EMIT,
    PAINT_PHASE_EMIT_BOX,
    PAINT_PHASE_EMIT_PIECES,
    PAINT_PHASE_CLEANUP,
    PAINT_PHASE_EMIT_GLYPHS,
};
struct paint_phase {
    enum paint_phase_kind kind;
    union {
        struct direct_ltr direct_ltr;
        struct isolated_shape shape;
        struct {
            struct glyphs first;
            size_t second;
        } glyphs;
        struct visual_order visual;
        struct {
            size_t cell;
            size_t index;
        } observe_box;
        struct {
            size_t cell;
            size_t index;
            struct layout_unit baseline;
            struct f64_x2 interval;
            double inline_;
            // The cell's content interval and visual position, and what it is to the
            // box at `index` if that box is culled; `None` at the cell's own box,
            // where it is decided.
            struct f64_x2 content;
            size_t visual;
            struct leaf_option_option up;
            struct u8_option piece_level;
            // The snapped end of a justified range that this cell closes.
            struct f64_option range_end;
        } emit_box;
        struct {
            struct glyph_list glyphs;
            struct size_range source;
            struct layout_unit baseline;
            double inline_;
            struct font_instance font;
            double expansion;
            struct f64_option range_end;
        } emit_glyphs;
    };
};

struct text_pieces_piece_list {
    struct text_pieces_piece *at;
    uint32_t count, room;
};

struct pieces {
    struct size_x8 keys;
    struct size_size_map indices;
    struct text_pieces_piece_list members;
    // Where the next published rectangle comes from: a piece and, for a culled box, one of
    // its runs.
    struct size_size_pair cursor;
};

// Compact 8-byte break opportunity stored on `PreparedCore::breaks`. Incremental-edit
// `BreakState`s live in optional `EditState` so non-editable paragraphs pay zero bytes for them.
struct break_point {
    uint32_t byte;
    enum break_kind kind;
};

enum ends_kind : uint8_t {
    ENDS_CONTENT,
    ENDS_PLACES,
    ENDS_HYPHEN,
};
// The walks back from a line's end that find where its content, its trailing white space and its
// last places end.
struct ends {
    enum ends_kind kind;
    union {
        // Over the places that end the line's content, having passed one.
        struct {
            bool stepped;
        } content;
        // Over empty inlines and places after a soft hyphen at the line end.
        struct {
            size_t last;
        } hyphen;
    };
};

struct ends_option {
    bool some;
    struct ends value;
};

struct paint_job {
    struct paint_phase phase;
    size_t start;
    size_t end;
    size_t first;
    size_t fit_end;
    size_t ink_end;
    // Where the line's trailing white space, and the out-of-flow places among it, begin.
    size_t places;
    // The byte after the soft hyphen the line ends at, when it takes one.
    struct size_option hyphen_end;
    struct line_selection_extension_layout_unit_pair_option selection_extension;
    size_t cursor;
    size_t run;
    size_t run_start;
    size_t cluster_end;
    struct paint_slot_list slots;
    struct glyph_list_list spills;
    struct fragment_arena_option releases;
    struct alignment_alignment_option alignment;
    bool needs_alignment;
    double ascent;
    double descent;
    double x;
    double used;
    double available;
    size_t spaces;
    size_t skipped_space;
    double share;
    bool break_spaces_text;
    struct size_size_pair_option text_ends;
    struct size_range prefix_spaces;
    bool content_fits;
    size_t leading_end;
    double leading_width;
    struct f64_x2_option justification_edges;
    double aligned;
    struct size_list order;
    bool direct_ltr;
    struct u8_option_list order_levels;
    size_t visual_cursor;
    struct pieces pieces;
    struct placed_inline_list placed_pieces;
    bool has_empty_inline;
    bool has_line_content;
    struct f64_x2_option hanging;
    struct placed_glyph_list glyphs;
    struct placed_text_range_list text_ranges;
    size_t range_count;
    double pen_gap;
    struct placed_atomic_list atomics;
    struct shape_failure_option shape_failure;
    struct break_point b;
    struct layout_unit block;
    double origin;
    double tab_offset;
    bool synchronous;
    // Each step of the line-end search reads at most one cell.
    struct ends_option ends;
    // White space trails before the places that end the line.
    bool space;
};

struct paint_job_option {
    bool some;
    struct paint_job value;
};

struct lines_line_option {
    bool some;
    struct lines_line value;
};

struct lines_render {
    double tab_offset;
    double origin;
    double width;
    struct attempt attempt;
    struct paint_job_option paint;
    // A fitting probe supplies both the search's lower bound and its painted line.
    struct lines_line_option best_line;
};

struct lines_render_option {
    bool some;
    struct lines_render value;
};

struct line_job {
    size_t start;
    struct layout_unit block;
    bool continuation;
    size_t break_cursor;
    bool filtering_band;
    // Regular choices first, then emergency choices, as in `Scan::seen`.
    struct break_point_list_x2 choices;
    struct paint_scratch paint_scratch;
    struct lines_scan_option scan;
    bool synchronous;
    struct lines_render_option render;
    struct layout_unit probe_height;
};

// A pending measurement resumes the same pair of break opportunities.
struct balance_search {
    void *self;
    struct size_list_option (*poll)(void *, struct job_budget *, struct f64_option (*)(void *context, size_t, size_t, struct job_budget *), void *);
};

struct balance_policy {
    struct balance_search *(*select)(size_t, struct size_list, struct layout_unit, size_t);
    size_t max_lines;
};

struct lines_line_list {
    struct lines_line *at;
    uint32_t count, room;
};

struct lines_line_list_option {
    bool some;
    struct lines_line_list value;
};

struct balanced_lines {
    struct line_job greedy_job;
    struct lines_line_list greedy;
    size_t breaks_read;
    struct break_point_list candidates;
    struct size_list forced;
    struct balance_search *search;
    struct paint_job_option paint;
    struct size_list_option output;
    struct size_option chosen;
    size_t start;
    struct layout_unit block;
    struct lines_line_list_option fallback;
};

// What follows a soft hyphen and the spaces after it, which decides whether a line wrapped after
// those spaces shows the hyphen.
enum hyphen_following : uint8_t {
    HYPHEN_FOLLOWING_WITHIN_TEXT,
    HYPHEN_FOLLOWING_HANGING_ITEM,
    HYPHEN_FOLLOWING_TRAILING_ITEM,
    HYPHEN_FOLLOWING_HIDDEN,
};

struct spaced_hyphen {
    size_t cell;
    size_t end;
    double width;
    struct shaped_run glyphs;
    enum hyphen_following following;
};

enum slot_glyphs_kind : uint8_t {
    SLOT_GLYPHS_EMPTY,
    SLOT_GLYPHS_ONE,
    SLOT_GLYPHS_MANY,
};
struct slot_glyphs {
    enum slot_glyphs_kind kind;
    union {
        struct glyph one;
        size_t many;
    };
};

struct alignment_extent {
    double above;
    double below;
};

enum alignment_relative_kind : uint8_t {
    ALIGNMENT_RELATIVE_BASELINE,
    ALIGNMENT_RELATIVE_TOP,
    ALIGNMENT_RELATIVE_BOTTOM,
};
struct alignment_relative {
    enum alignment_relative_kind kind;
    union {
        double baseline;
        double top;
        double bottom;
    };
};

struct attachment {
    size_t group;
    struct alignment_relative relative;
};

struct paint_slot {
    // First cell contributed by this text object on the line.
    size_t text_item;
    double advance;
    struct f64_x2 visual_edges;
    struct size_option opening_box;
    struct slot_glyphs glyphs;
    struct font_instance font;
    size_t source_end;
    struct alignment_extent extent;
    double line_height;
    struct style_vertical_align align;
    struct attachment attachment;
    bool measured;
    bool trimmed;
    bool fits_line;
};

struct alignment_extent_style_vertical_align_pair {
    struct alignment_extent first;
    struct style_vertical_align second;
};

struct alignment_extent_style_vertical_align_pair_option {
    bool some;
    struct alignment_extent_style_vertical_align_pair value;
};

struct alignment_group {
    struct size_option inline_;
    size_t style;
    struct font_metrics font;
    struct alignment_extent extent;
    size_t parent;
    // Nearest enclosing top or bottom group, or the root strut.
    size_t anchor;
    struct alignment_extent_style_vertical_align_pair_option required;
    struct attachment attachment;
    double down;
};

struct simple_ltr_header {
    struct size_range runs;
    uint8_t base;
    struct size_option forced_break;
};

struct pieces_run {
    size_t item;
    struct leaf leaf;
    struct u8_option level;
    double left;
    double right;
    struct layout_unit baseline;
    size_t style;
};

struct pieces_run_list {
    struct pieces_run *at;
    uint32_t count, room;
};

struct text_pieces_piece {
    size_t box_index;
    size_t first;
    size_t last;
    bool has_content;
    // Every cell of the box on this line is white space the line removed.
    bool removed;
    struct bool_x2 present;
    struct inline_edge_x2 edges;
    double left;
    double right;
    struct layout_unit baseline;
    struct f64_x2_list fragments;
    struct f64_x2_option fragment;
    size_t next_visual;
    // A culled box's rectangles in visual order, and the visual position of the last cell
    // inside it: a run continues only across adjacent cells.
    struct pieces_run_list runs;
    struct size_size_pair_set descendant_fragments;
    size_t last_visual;
};

// Read-only break filter applied during line walking without mutating `PreparedCore::breaks`
// (replaces in-place `switch_to_min_intrinsic_step`).
enum break_filter : uint8_t {
    BREAK_FILTER_LAYOUT,
    BREAK_FILTER_MAX_CONTENT,
    BREAK_FILTER_MIN_CONTENT,
};

// Width-dependent line query offer passed alongside `&PreparedCore`.
struct line_offer {
    struct layout_unit width;
    struct layout_unit indent;
    enum break_filter filter;
};

struct break_state_break_state_pair_list {
    struct break_state_break_state_pair *at;
    uint32_t count, room;
};

// Edit-only restart state detached from non-editable `PreparedCore`.
struct edit_state {
    struct checkpoint_list checkpoints;
    struct break_state_break_state_pair_list break_states;
    struct u32_list cluster_starts;
};

struct spaced_hyphen_list {
    struct spaced_hyphen *at;
    uint32_t count, room;
};

struct size_tab_stop_pair_list {
    struct size_tab_stop_pair *at;
    uint32_t count, room;
};

// Rare per-paragraph tables boxed out of `PreparedCore` so plain single-style paragraphs pay only
// an 8-byte `None` pointer instead of ~240 bytes of empty `Vec` headers (LLP 1186.004 S1).
struct rare_data {
    struct u8_list bases;
    struct size_range_list break_space_items;
    struct spaced_hyphen_list spaced_hyphens;
    struct size_tab_stop_pair_list tabs;
    struct f64_f64_pair_list edge_width;
    struct f64_list edge_prefix;
    struct f64_list removed_edge_prefix;
    struct font_metrics_list style_fonts;
    struct segmentation_list word_segmentations;
    struct calc_expression_list vertical_calc;
};

// Compact, immutable, width-independent prepared paragraph core shareable via `Rc<PreparedCore>`
// across intrinsic probes, layout, resizes, and glyphless line walking (LLP 1186.004 S1).
struct prepared_core {
    struct items_flow flow;
    struct style_text_style_list *styles;
    struct bidi_paragraph bidi;
    struct break_point_list breaks;
    struct itemization itemization;
    struct cached_runs runs;
    struct shape_failure_option shape_failure;
    uint8_t default_base;
    enum types_direction direction;
    enum shaping_joining joining;
    struct shaper_capabilities shaper_caps;
    // True iff every break boundary in this paragraph satisfies the proven plain cached
    // LTR/pure-RTL invariants under `shaper_caps` (`LLP 1186.004` D1/D2).
    bool all_breaks_prefix_exact;
    // True iff every non-emergency break boundary (`Soft | Forced | End`) and paragraph start
    // satisfies the proven plain cached LTR/pure-RTL invariants.
    bool soft_breaks_prefix_exact;
    // True iff paragraph-level invariants hold for per-line O(1) prefix walking (single
    // style, plain text without boxes/tabs/edges/shy/justify, uniform base level `0` or
    // pure-RTL `1`).
    bool plain_prefix_header;
    // True iff at least one run belongs to a cursive joining script (`Arabic`, etc.).
    bool has_joining_runs;
    bool has_negative_edges;
    // Prefix differences suffice for measuring line candidates.
    bool plain_measure;
    uint32_t estimated_heap_bytes;
    double tab_size;
    struct f64_list prefix;
    // Empty when computed inline (plain `<= 1024` cells) or identity.
    struct u32_list trim_end;
    // Empty when computed inline (plain `<= 1024` cells) or identity.
    struct u32_list trim_start;
    // Empty when every run shares `strut` metrics.
    struct font_metrics_list metrics;
    struct font_metrics strut;
    // Rare tables (tabs, hyphens, inline edges, non-uniform bases, word segs).
    struct rare_data *rare;
    // Optional detached incremental-edit restart tables (`None` for layout).
    struct edit_state *edit;
};

// Zero-allocation borrowed view of `Settings` for `PreparedRef` queries.
struct query_settings {
    struct layout_unit width;
    struct layout_unit indent;
    enum shaping_joining joining;
    struct calc_expression_list vertical_calc;
};

// Borrowed view pairing `&PreparedCore` with `QuerySettings` and `BreakFilter` so `PaintJob`,
// `LineJob`, and `PreparedCore` line walking share one core without cloning `Rc<PreparedCore>` or
// allocating `Settings::vertical_calc` (`LLP 1186.004` D2).
struct prepared_ref {
    const struct prepared_core *core;
    struct query_settings settings;
    enum break_filter filter;
};

// Prepared paragraph binding an immutable shared `Rc<PreparedCore>` to a width/indent `Settings`
// and read-only `BreakFilter`.
struct prepared_prepared {
    struct prepared_core *core;
    struct lines_settings settings;
    enum break_filter filter;
};

// Where a line begins.
struct line_start {
    size_t start;
    struct layout_unit block;
    size_t break_cursor;
};

// Position of a glyphless line walk inside a `PreparedCore`'s cell flow.
struct line_cursor {
    size_t cell;
};

// Metrics and byte/source bounds of one broken line without materializing `Vec<PlacedGlyph>`.
struct line_range {
    struct size_size_pair cells;
    struct size_size_pair bytes;
    struct size_size_pair source;
    struct layout_unit used;
    struct layout_unit height;
    struct layout_unit baseline;
    bool forced;
    struct line_cursor next;
};

// Aggregate vertical and inline dimensions of a walked paragraph.
struct text_block_metrics {
    size_t line_count;
    struct layout_unit height;
    struct layout_unit max_line_width;
};

enum walk_outcome_text_block_metrics_kind : uint8_t {
    WALK_OUTCOME_TEXT_BLOCK_METRICS_EXACT,
    WALK_OUTCOME_TEXT_BLOCK_METRICS_ESTIMATED,
};
// Statically distinguishes authoritative exact walks from shaper-free non-authoritative estimates
// (`P13`).
struct walk_outcome_text_block_metrics {
    enum walk_outcome_text_block_metrics_kind kind;
    union {
        struct text_block_metrics exact;
        struct text_block_metrics estimated;
    };
};

enum walk_outcome_line_range_kind : uint8_t {
    WALK_OUTCOME_LINE_RANGE_EXACT,
    WALK_OUTCOME_LINE_RANGE_ESTIMATED,
};
// Statically distinguishes authoritative exact walks from shaper-free non-authoritative estimates
// (`P13`).
struct walk_outcome_line_range {
    enum walk_outcome_line_range_kind kind;
    union {
        struct line_range exact;
        struct line_range estimated;
    };
};

// Returned by `PreparedCore::tight_width_exact` when no shaper was provided and a probed line
// cannot be proven exact from cached prefix advances (`P13`).
struct tight_width_needs_shaper {
    char unused;
};

struct scan_summary {
    double indent;
    double width;
    size_t last_idx;
    size_t end;
    struct break_point point;
    double last_used;
    bool has_earlier;
};

enum safe_bits_kind : uint8_t {
    SAFE_BITS_ALL_UNSAFE,
    SAFE_BITS_ALL_SAFE,
    SAFE_BITS_INLINE,
    SAFE_BITS_HEAP,
};
// Compact bit-packed break+concat safety flags for a `CachedRun`. Bit `i` is `1` iff BOTH
// `unsafe_to_break[i] == false` AND `unsafe_to_concat[i] == false`.
struct safe_bits {
    enum safe_bits_kind kind;
    union {
        uint64_t inline_;
        struct u64_list heap;
    };
};

struct cached_run {
    struct itemize_run run;
    struct glyph_list glyphs;
    struct font_instance font;
    struct safe_bits safe;
    // Distinct logical cluster byte offsets plus `run.bytes.end`. `None` when `!rtl` and
    // `glyphs` already has strictly ascending 1-to-1 cluster offsets (zero extra heap bytes
    // for plain LTR runs).
    struct u32_list_option clusters;
};

enum line_source_kind : uint8_t {
    LINE_SOURCE_CACHED,
    LINE_SOURCE_SHAPE,
};
struct line_source {
    enum line_source_kind kind;
    union {
        struct size_range cached;
        struct isolated_shape shape;
    };
};

struct raw_cell {
    struct size_range source;
    uint32_t ch;
    size_t style;
    const struct items_item_kind *kind;
};

enum trailing : uint8_t {
    TRAILING_REMOVE,
    TRAILING_HANG,
    TRAILING_KEEP,
};

struct work_work {
    uint8_t steps;
    bool can_wait_for_shaping;
    struct fragment_arena_option releases;
};

struct itemize_run_list_list {
    struct itemize_run_list *at;
    uint32_t count, room;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_itemize_run {
    struct itemize_run_list_list full;
    struct itemize_run_list last;
};

struct break_point_list_list {
    struct break_point_list *at;
    uint32_t count, room;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_break_point {
    struct break_point_list_list full;
    struct break_point_list last;
};

struct itemize_inline_box_list_list {
    struct itemize_inline_box_list *at;
    uint32_t count, room;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_itemize_inline_box {
    struct itemize_inline_box_list_list full;
    struct itemize_inline_box_list last;
};

struct css_break_list_list {
    struct css_break_list *at;
    uint32_t count, room;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_css_break {
    struct css_break_list_list full;
    struct css_break_list last;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_size_size_pair {
    struct size_size_pair_list_list full;
    struct size_size_pair_list last;
};

struct size_items_item_pair_list_list {
    struct size_items_item_pair_list *at;
    uint32_t count, room;
};

struct size_items_item_pair_list {
    struct size_items_item_pair *at;
    uint32_t count, room;
};

// A list of a length not known beforehand, written in parts of `PART`, so an element written
// moves none before it. `gather` makes it one list, a part a charge.
struct work_parts_size_items_item_pair {
    struct size_items_item_pair_list_list full;
    struct size_items_item_pair_list last;
};

struct balance_policy_option {
    bool some;
    struct balance_policy value;
};

struct u32_atomic_cell_pair {
    uint32_t first;
    struct atomic_cell second;
};

struct size_tab_stop_pair {
    size_t first;
    struct tab_stop second;
};

struct break_state_break_state_pair {
    struct break_state first;
    struct break_state second;
};

struct prepared_core_shared_list {
    struct prepared_core **at;
    uint32_t count, room;
};

struct prepared_core_shared_option {
    bool some;
    struct prepared_core *value;
};

struct lines_line_option_option {
    bool some;
    struct lines_line_option value;
};

struct prepared_prepared_layout_refusal_result {
    bool ok;
    union {
        struct prepared_prepared value;
        struct layout_refusal error;
    };
};

struct scripts_size_pair {
    struct scripts first;
    size_t second;
};

struct grapheme_bounds_size_pair {
    struct grapheme_bounds first;
    size_t second;
};

struct items_flow_ref_grapheme_bounds_ref_pair {
    const struct items_flow *first;
    const struct grapheme_bounds *second;
};

struct size_break_kind_pair {
    size_t first;
    enum break_kind second;
};

struct items_flow_ref_break_input_ref_pair {
    const struct items_flow *first;
    const struct break_input *second;
};

struct line_break_rules {
    struct css_line_break_config (*call)(void *context, size_t);
    void *context;
};

struct break_kind_option;
struct line_break_before_space {
    struct break_kind_option (*call)(void *context, size_t, uint32_t, struct css_line_break_config);
    void *context;
};

struct css_line_break_config_option;
struct line_break_around {
    struct css_line_break_config_option (*call)(void *context, size_t);
    void *context;
};

struct line_break_rules_line_break_before_space_line_break_around_triple {
    struct line_break_rules first;
    struct line_break_before_space second;
    struct line_break_around third;
};

struct break_kind_option {
    bool some;
    enum break_kind value;
};

struct css_line_break_config_option {
    bool some;
    struct css_line_break_config value;
};

struct size_token_pair_option {
    bool some;
    struct size_token_pair value;
};

struct size_hyphen_following_pair {
    size_t first;
    enum hyphen_following second;
};

struct size_hyphen_following_pair_option {
    bool some;
    struct size_hyphen_following_pair value;
};

struct simple_ltr_header_option {
    bool some;
    struct simple_ltr_header value;
};

struct line_range_f64_pair {
    struct line_range first;
    double second;
};

struct line_range_f64_pair_option {
    bool some;
    struct line_range_f64_pair value;
};

struct candidate_action_option {
    bool some;
    enum candidate_action value;
};

struct items_item_ref_list {
    const struct items_item **at;
    uint32_t count, room;
};

struct break_point_option {
    bool some;
    struct break_point value;
};

struct break_point_size_pair {
    struct break_point first;
    size_t second;
};

struct break_point_size_pair_option {
    bool some;
    struct break_point_size_pair value;
};

struct break_point_size_pair_option_option {
    bool some;
    struct break_point_size_pair_option value;
};

struct checkpoint_ref_break_state_pair {
    const struct checkpoint *first;
    struct break_state second;
};

struct checkpoint_ref_break_state_pair_option {
    bool some;
    struct checkpoint_ref_break_state_pair value;
};

struct line_job_option {
    bool some;
    struct line_job value;
};

struct lines_line_f64_pair {
    struct lines_line first;
    double second;
};

struct lines_line_f64_pair_option {
    bool some;
    struct lines_line_f64_pair value;
};

struct size_inline_edge_pair {
    size_t first;
    struct inline_edge second;
};

struct size_inline_edge_pair_x2 {
    struct size_inline_edge_pair at[2];
};

struct size_inline_edge_pair_x2_option {
    bool some;
    struct size_inline_edge_pair_x2 value;
};

struct placed_inline_option {
    bool some;
    struct placed_inline value;
};

struct items_cell_option {
    bool some;
    struct items_cell value;
};

struct size_items_item_pair {
    size_t first;
    struct items_item second;
};

struct lines_line_f64_pair_option_option {
    bool some;
    struct lines_line_f64_pair_option value;
};

struct prepared_prepared_option {
    bool some;
    struct prepared_prepared value;
};

#include "support.h"

// ---- layout/api/src/fragment.rs ----------------------------------------------------------------

// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_prepared_core_shared(const struct fragment_arena *self, struct prepared_core_shared_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_items_item_list(const struct fragment_arena *self, struct items_item_list_list values);
// Release records containing owned allocations alongside the fragment edges: a step takes one
// from the iterator and drops it. An iterator that yields at most eight is drained here.
void fragment_arena_retire_values_cached_run(const struct fragment_arena *self, struct cached_run_list values);
// `retire_values` for a list its holder owns: one of more than eight is queued to be freed a
// value a step, and a shorter one is dropped as any list is, by the code its holder already has
// for it.
void fragment_arena_retire_list_prepared_core_shared(const struct fragment_arena *self, struct prepared_core_shared_list list);
// `retire_values` for a list its holder owns: one of more than eight is queued to be freed a
// value a step, and a shorter one is dropped as any list is, by the code its holder already has
// for it.
void fragment_arena_retire_list_text_pieces_piece(const struct fragment_arena *self, struct text_pieces_piece_list list);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_prepared_core_shared(struct prepared_core_shared_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_items_item_list(struct items_item_list_list values);
// The steps that free a list a value at a time, or none for a list of at most eight, which is
// freed here.
struct fragment_steps *fragment_steps_of_cached_run(struct cached_run_list values);
// ---- text/engine/src/bidi.rs -------------------------------------------------------------------

bool bidi_isolate(enum bidi_class c);
bool bidi_removed(enum bidi_class c);
enum bidi_class bidi_direction(uint8_t level);
struct slice_slice_pair bidi_controls(enum unicode_bidi mode, enum types_direction dir);
struct checkpoint checkpoint_new(size_t byte, uint8_t base, enum bidi_class strong, uint8_t level, enum bidi_class resolved);
struct bidi_paragraph bidi_paragraph_empty(uint8_t base);
// Returns the resolved embedding level for cell `i`, supporting compacted uniform-LTR paragraphs
// where `levels` is omitted.
struct u8_option bidi_paragraph_level(const struct bidi_paragraph *self, size_t i);
// Compacts retained bidi arrays after itemization: drops `classes` (unused after resolution) and
// `checkpoints` (unless editable), and omits `levels` and `original` when every cell has uniform
// LTR level 0 with no mixed base.
void bidi_paragraph_compact(struct bidi_paragraph *self, bool keep_checkpoints, bool uniform_ltr_base);
struct visual_order visual_order_with_buffers(struct size_range range, uint8_t base, struct size_u8_pair_option hyphen, struct u8_option_list levels, struct size_list order);
// The painter's order: a removed character keeps a paint position.
struct visual_order visual_order_with_paint_positions(struct visual_order self, bool beside_next);
// The line ends in white space and out-of-flow places from this cell on.
struct visual_order visual_order_with_trailing_places(struct visual_order self, size_t from);
// A break inside a preserved text item keeps its spaces in visual order.
struct visual_order visual_order_with_kept_spaces(struct visual_order self, bool keep);
// Advances by one level visit or one exchange in visual order.
bool visual_order_step(struct visual_order *self, const struct bidi_paragraph *paragraph);
extern const struct bidi_class_list ASCII_BIDI;
bool bidi_is_non_bn_ascii(uint8_t b);
struct u8_bidi_bracket_type_pair_option bidi_ascii_bidi_bracket(uint8_t b);
struct scalar_bidi_bracket_type_pair_option bidi_char_bidi_bracket(uint32_t ch);
struct bidi_paragraph bidi_resolve_steps(struct slice text, struct u8_option requested, const struct checkpoint *seed, bool want_checkpoints, bool compact_pure_ltr, struct work_work *work);
uint32_t bidi_canonical(uint32_t c);
// ---- text/engine/src/bidi/sequence.rs ----------------------------------------------------------

bool sequence_neutral(enum bidi_class c);
void sequence_resolve_in_place(struct bidi_class_list *t, struct size_list_option seq, struct bidi_class_list original, struct scalar_list chars, uint8_t level, struct bidi_class_bidi_class_pair __arg5, struct work_work *work);
// ---- text/engine/src/grapheme.rs ---------------------------------------------------------------

size_t grapheme_bounds_len(const struct grapheme_bounds *self);
struct size_list grapheme_bounds_iter(const struct grapheme_bounds *self);
// The first boundary at or after `byte`, which is within the text.
size_t grapheme_bounds_ceil(const struct grapheme_bounds *self, size_t byte);
bool grapheme_bounds_contains(const struct grapheme_bounds *self, size_t byte);
// The boundaries of `text`, which has `scalars` characters or fewer: the list takes its room
// once, so a boundary written moves none before it.
struct grapheme_bounds grapheme_boundary_steps_compact(struct slice text, size_t scalars, struct bool_option known_ascii, struct work_work *work);
// ---- text/engine/src/itemize.rs ----------------------------------------------------------------

// Returns the innermost inline box containing `cell`, or `None` when the paragraph has no inline
// boxes (`contexts` omitted).
struct size_option itemization_context(const struct itemization *self, size_t cell);
double inline_edge_advance(struct inline_edge self);
bool itemize_specific(enum gen_script_script s);
void open_push(struct open *self, uint32_t closing, size_t cell);
// Takes the innermost open bracket off.
void open_pop(struct open *self);
struct gen_script_script_option script_set_first(const struct script_set *self);
enum gen_script_script scripts_get(const struct scripts *self, size_t i);
struct scripts_size_pair itemize_scripts(const struct items_flow *flow, struct work_work *work);
// A cell that is a run of its own. An undecorated empty inline box is not: its paint position is
// invisible to shaping, so a run (and a ligature) continues across it.
bool itemize_special(struct items_cell c);
struct itemize_edge_list itemize_edges(const struct items_flow *flow, struct work_work *work);
bool itemize_steps(const struct items_flow *flow, struct style_text_style_list styles, const struct bidi_paragraph *bidi, const struct grapheme_bounds *bounds, struct shaper *shaper, struct work_work *work, struct itemization *out, struct layout_refusal *error);
// ---- text/engine/src/items.rs ------------------------------------------------------------------

// The place of an out-of-flow box. It is no content of its line (LLP 1186): white-space
// collapsing, the trimming of a line's leading and trailing white space, the reset of trailing
// white space when a line is reordered and the hyphen of a taken soft hyphen all read the
// paragraph as if the place were not there, whatever its own style.
bool items_item_kind_place(const struct items_item_kind *self);
// An inline collector whose parts are released by its layout job.
struct items_items items_items_with_releases(struct fragment_arena releases);
void items_items_attach_releases(struct items_items *self, struct fragment_arena releases);
struct items_items items_items_plain(struct slice text);
struct slice items_items_text(struct items_items *self);
struct items_item_ref_list items_items_iter(struct items_items *self);
void items_items_push_text(struct items_items *self, struct slice s, size_t source, size_t style);
void items_items_push(struct items_items *self, struct items_item_kind kind, struct size_range source, size_t style);
// Appends the controls surrounding a styled inline. Each virtual scalar maps to the insertion
// point at its opening or closing source edge.
void items_items_push_bidi_edge(struct items_items *self, enum unicode_bidi mode, enum types_direction direction, bool opening, size_t source, size_t style);
void items_items_append(struct items_items *self, struct items_item_kind kind, struct slice s, struct size_range source, size_t style);
void items_items_drop(struct items_items *self);
enum : uint32_t { LETTER_SPACING = 268435456 };
struct items_cell items_cell_new(size_t byte, uint32_t ch, uint32_t tag);
uint32_t items_cell_tag(struct items_cell self);
size_t items_cell_byte(struct items_cell self);
uint32_t items_cell_ch(struct items_cell self);
void items_cell_allow_collapsed_wrap(struct items_cell *self);
bool items_cell_collapsed_wrap(struct items_cell self);
void items_cell_space_letter(struct items_cell *self);
void items_cell_add_spacing(struct items_cell self, double *advance, const struct style_text_style *style);
bool items_cell_is_text(struct items_cell self);
bool items_cell_is_forced_break(struct items_cell self);
bool items_cell_is_tab(struct items_cell self);
bool items_cell_is_soft_hyphen(struct items_cell self);
bool items_cell_is_empty_inline(struct items_cell self);
bool items_cell_is_closing_edge(struct items_cell self);
bool items_cell_is_undecorated_empty(struct items_cell self);
bool items_cell_is_bidi_control(struct items_cell self);
bool items_cell_is_atomic(struct items_cell self);
bool items_cell_is_place(struct items_cell self);
void items_cell_mark_separator(struct items_cell *self, struct items_cell_option next);
bool items_cell_precedes_space(struct items_cell self);
bool items_cell_precedes_break(struct items_cell self);
bool items_cell_is_leading_place(struct items_cell self);
bool items_cell_is_outside_line_breaking(struct items_cell self);
bool items_cell_is_glyphless_interval(struct items_cell self);
struct items_flow items_flow_with_capacity(size_t bytes, size_t cells);
// Single-pass constructor for plain single-style text requiring no white-space collapsing,
// avoiding temporary `RawCell` storage.
struct items_flow items_flow_from_plain_text_steps(struct slice s, struct work_work *work);
// Single-pass constructor for plain single-style text with only repeated ASCII spaces to
// collapse, avoiding temporary `RawCell` storage and reallocs.
struct items_flow items_flow_from_collapsed_spaces_steps(struct slice s, size_t collapsed_bytes, struct work_work *work);
bool items_flow_is_ascii(const struct items_flow *self);
void items_flow_push_raw(struct items_flow *self, uint32_t ch, struct size_range source, size_t style, struct items_item_kind kind, bool leading);
void items_flow_push_copied_cell(struct items_flow *self, const struct items_flow *source, size_t i);
// Builds the O(1) byte-to-cell lookup table only when the flow is both multi-byte UTF-8 and
// larger than 1024 cells; ASCII and typical flows resolve directly without retaining `indices`.
void items_flow_finish_indices(struct items_flow *self, struct work_work *work);
size_t items_flow_source_start(const struct items_flow *self, size_t i);
size_t items_flow_source_end(const struct items_flow *self, size_t i);
struct size_range items_flow_source(const struct items_flow *self, size_t i);
size_t items_flow_style(const struct items_flow *self, size_t i);
bool items_flow_has_atomics(const struct items_flow *self);
// Looks up the rare `AtomicCell` payload for cell index `i`.
struct atomic_cell *items_flow_atomic(const struct items_flow *self, size_t i);
struct items_item_ref_list items_flow_edges_at(const struct items_flow *self, size_t byte);
// One flag per opening inline, from outermost to innermost.
struct bool_list items_flow_opening_decorations_at(const struct items_flow *self, size_t byte);
bool items_flow_opens_inline_at(const struct items_flow *self, size_t byte);
// A group of places resumes the surrounding text when the last edge through the separator closes
// an inline.
bool items_flow_resumes_outer_text(const struct items_flow *self, size_t start, size_t end);
struct size_option items_flow_closing_style(const struct items_flow *self, size_t start, size_t end);
// Whether a source text item continues between these two characters. Even equal computed styles
// can belong to distinct text fragments.
bool items_flow_same_text_item(const struct items_flow *self, size_t left, size_t right);
size_t items_flow_index(const struct items_flow *self, size_t byte);
size_t items_flow_byte(const struct items_flow *self, size_t i);
// ---- text/engine/src/linebreak.rs --------------------------------------------------------------

extern const struct line_break_class_list ASCII_LINE_BREAK;
bool linebreak_mandatory(enum line_break_class c);
enum line_break_class linebreak_raw_class(uint32_t ch);
struct token_stream_callback token_stream_callback_new(struct slice text, bool (*strict)(void *context, size_t), void *context);
struct size_token_pair_option token_stream_callback_get(const struct token_stream_callback *self, size_t off);
struct size_token_pair token_stream_callback_pop(struct token_stream_callback *self);
bool token_stream_callback_step(struct token_stream_callback *self);
void token_stream_callback_fill(struct token_stream_callback *self, struct work_work *work);
struct token linebreak_ascii_token(uint8_t b);
bool linebreak_is_plain_ascii_tokens(struct u8_list bytes, struct work_work *work);
void break_state_push_kind(struct break_state *self, struct token t);
void break_state_push(struct break_state *self, struct token t);
bool break_state_allows(struct break_state self, struct token right, struct token_option next, struct token_option after_next);
// ---- text/engine/src/linebreak/css.rs ----------------------------------------------------------

struct css_line_break_config css_line_break_config_at(const struct items_flow *flow, size_t i, struct style_text_style_list styles);
bool css_line_break_config_emergency(struct css_line_break_config self);
struct css_line_break_config css_line_break_config_from_style_text_style_ref(const struct style_text_style *s);
struct segmentation_list css_for_flow(struct items_flow_ref_grapheme_bounds_ref_pair __arg0, struct style_text_style_list styles, struct shaper *shaper, struct break_state state, struct bool_x5 __arg4, struct work_work *work, void (*emit)(void *context, struct css_break), void *context);
// Each break of the projected text takes its byte in `flow`. The cells left out before a break
// are read once, to find the places among them. Merge breaks at the omitted cells in source
// order.
struct css_restored css_restore_breaks(struct css_break_list found, const struct break_input *input, const struct items_flow *flow, struct style_text_style_list styles, struct bool_x4 __arg4, struct work_work *work);
struct break_input css_project_break_input(const struct items_flow *flow, struct style_text_style_list styles, bool newline, struct work_work *work);
void css_tailored_from(struct slice text, struct line_break_rules_line_break_before_space_line_break_around_triple __arg1, const struct grapheme_bounds *clusters, struct size_list words, struct break_state state, struct work_work *work, void (*emit)(void *context, struct css_break), void *context);
// ---- text/engine/src/lines.rs ------------------------------------------------------------------

struct layout_unit lines_unit(double px, enum rounding r);
// A fitting line may round up past its offer by a fraction of a layout unit.
struct layout_unit lines_line_width(double used, double offer);
double lines_line_indent(struct layout_unit indent, bool first);
bool lines_safe_line_edge(const struct cached_run *cache, size_t byte);
// Whether the paragraph applies a part of the place rule: always, but in a development paragraph
// that leaves it out.
bool lines_settings_applies(const struct lines_settings *self, enum place_rule _rule);
struct lines_settings lines_settings_default(void);
bool lines_settings_admit(struct lines_settings *self, struct style_text_style_list styles, struct layout_unit_option basis, const struct calc_table *calc, struct layout_refusal *error);
bool lines_settings_admit_style(const struct lines_settings *self, const struct style_text_style *style, bool root, struct layout_refusal *error);
bool lines_settings_resolve_indent(struct lines_settings *self, struct style_text_style_list styles, struct layout_unit_option basis, const struct calc_table *calc, struct layout_refusal *error);
struct cached_run_list cached_runs_deref(const struct cached_runs *self);
struct cached_run_list *cached_runs_deref_mut(struct cached_runs *self);
void cached_runs_drop(struct cached_runs *self);
double lines_height(struct font_metrics m, const struct style_text_style *s);
// The resolved base direction of the paragraph `line` begins in. Under `unicode-bidi: plaintext`
// it is the direction of the paragraph's first strong character; otherwise it is the container's.
enum types_direction prepared_prepared_line_direction(const struct prepared_prepared *self, const struct lines_line *line);
bool prepared_prepared_new(struct items_items *items, struct style_text_style_list styles, struct lines_settings settings, struct shaper *shaper, struct prepared_prepared *out, struct layout_refusal *error);
// A word cut from one shaped text run uses the distance between its two rounded advances in that
// run for its minimum contribution.
struct layout_unit prepared_prepared_minimum_line_width(const struct prepared_prepared *self, const struct lines_line *line);
bool prepared_ref_preserved_newline(struct prepared_ref self, size_t end);
bool prepared_ref_trims_ink(struct prepared_ref self, size_t i, size_t end);
size_t prepared_ref_measured_end(struct prepared_ref self, size_t fit, size_t ink);
struct shaping_edges prepared_ref_shaping_edges(struct prepared_ref self, const struct cached_run *cache, struct size_range range, bool hyphen);
bool prepared_prepared_allowed(const struct prepared_prepared *self, struct break_point b);
struct line_job prepared_prepared_job(const struct prepared_prepared *self);
double tab_stop_advance(struct tab_stop self, double x);
struct candidate_action_option lines_classify_candidate(struct lines_scan *scan, struct prepared_ref p, struct break_point b, size_t end, double used, bool fits_line, struct job_budget *budget);
struct lines_measure lines_measure_new(struct prepared_ref p, size_t start, double origin);
struct f64_option lines_measure_through(struct lines_measure *self, struct prepared_ref p, size_t end, bool soft, struct f64_option line_width, struct job_budget *budget);
// Painting retains the choices for refitting. A glyphless walk needs only the last choice and
// whether an earlier one exists.
bool lines_scan_collect(struct lines_scan *self, struct prepared_ref p, struct job_budget *budget, void (*record)(void *context, size_t, size_t, struct break_point, double), void *context);
struct line_job line_job_synchronous(void);
void line_job_reset_for_walk(struct line_job *self, size_t start);
struct lines_line_option_option line_job_next(struct line_job *self, const struct prepared_prepared *p, struct shaper *shaper, struct layout_unit_layout_unit_pair_list (*bands)(void *context, struct layout_unit, struct layout_unit), void *context, struct job_budget *budget);
struct lines_line_option_option line_job_next_ref(struct line_job *self, struct prepared_ref p, struct shaper *shaper, struct layout_unit_layout_unit_pair_list (*bands)(void *context, struct layout_unit, struct layout_unit), void *context, struct job_budget *budget);
struct lines_line_option_option line_job_candidate(struct line_job *self, struct prepared_ref p, struct shaper *shaper, struct layout_unit_layout_unit_pair_list (*bands)(void *context, struct layout_unit, struct layout_unit), void *context, struct job_budget *budget);
struct lines_line_option_option line_job_render(struct line_job *self, struct prepared_ref p, struct shaper *shaper, struct job_budget *budget);
struct attempt attempt_refit(size_t low, size_t high);
// ---- text/engine/src/lines/balance.rs ----------------------------------------------------------

struct lines_line_option_option balanced_lines_next(struct balanced_lines *self, const struct prepared_prepared *p, struct shaper *shaper, struct balance_policy policy, struct job_budget *budget);
// ---- text/engine/src/lines/hyphen.rs -----------------------------------------------------------

// The cell after the spaces that follow the soft hyphen at `cell`, and what follows it there, or
// `None` where no wrap after it could show one.
struct size_hyphen_following_pair_option hyphen_following(const struct items_flow *flow, struct style_text_style_list styles, struct u8_option_list levels, size_t cell);
// A soft wrap trims the separator after an untaken discretionary. It can leave a distinct
// zero-width bidi fragment where that separator changes level. A hanging separator already has a
// fragment of its own.
bool hyphen_hidden_piece(struct prepared_ref p, size_t cell, size_t start, size_t end);
// Whether a line wrapped after the spaces shows the hyphen, given the line's advance through
// them.
bool hyphen_following_shows(enum hyphen_following self, double through_spaces, double available);
struct line_selection_extension_layout_unit_pair_option spaced_hyphen_selection_extension(const struct spaced_hyphen *self, struct prepared_ref p, size_t first, double before, double available);
bool spaced_hyphen_shows(const struct spaced_hyphen *self, double through_spaces, double available);
// Empty decorations that push a fitting hyphenated word past the offer follow the unhyphenated
// word. An opening inline starts a fresh item.
bool hyphen_decoration_displaces(struct prepared_ref p, size_t cell, size_t end, double word, double available);
// ---- text/engine/src/lines/paint.rs ------------------------------------------------------------

bool slot_glyphs_is_empty(struct slot_glyphs self);
void slot_glyphs_push(struct slot_glyphs *self, struct glyph glyph, struct glyph_list_list *spills);
struct alignment_extent paint_extents(struct font_metrics m, const struct style_text_style *s);
enum : size_t { STEPS_PER_CHARGE = 128 };
struct font_instance_glyph_list_pair glyphs_parts(const struct glyphs *self, const struct cached_run *cache);
void paint_job_drop(struct paint_job *self);
struct paint_job paint_job_new(struct prepared_ref p, size_t start, struct break_point b, struct layout_unit block, double origin, double available);
struct paint_job paint_job_with_scratch(struct paint_job self, struct paint_scratch scratch);
struct paint_scratch paint_job_take_scratch(struct paint_job *self);
struct lines_line_f64_pair_option paint_job_poll(struct paint_job *self, struct prepared_ref p, struct shaper *shaper, struct job_budget *budget);
// Each step visits one cell, glyph, or visual-order entry, or starts a shaping request.
struct bool_option paint_job_step(struct paint_job *self, struct prepared_ref p, struct shaper *shaper);
void paint_job_start_run(struct paint_job *self, struct prepared_ref p, struct shaper *shaper);
double paint_job_aligned_origin(const struct paint_job *self, struct prepared_ref p, uint8_t base, double spare);
double paint_job_expansion(const struct paint_job *self, struct prepared_ref p, size_t i);
struct f64_option paint_job_justification_end(const struct paint_job *self, size_t cell);
struct lines_line_f64_pair paint_job_finish(struct paint_job *self, struct prepared_ref p);
bool paint_has_text_range(const struct items_flow *flow, size_t i, struct query_settings settings);
struct u8_option paint_order_level_at(bool direct_ltr, struct u8_option_list levels, size_t offset);
// ---- text/engine/src/lines/paint/alignment.rs --------------------------------------------------

double alignment_extent_height(struct alignment_extent self);
void alignment_extent_include(struct alignment_extent *self, struct alignment_extent other, double down);
void alignment_extent_grow(struct alignment_extent *self, struct alignment_extent required, struct style_vertical_align align);
struct attachment attachment_default(void);
void alignment_group_require(struct alignment_group *self, struct alignment_extent extent, struct style_vertical_align align);
void alignment_group_finish(struct alignment_group *self);
struct alignment_alignment alignment_alignment_new(struct prepared_ref p, struct size_range cells);
void alignment_alignment_reset(struct alignment_alignment *self, struct prepared_ref p, struct size_range cells);
// The cell order gives a stack walk over the clipped inline tree. Each step visits one cell or
// one box.
bool alignment_alignment_step(struct alignment_alignment *self, struct prepared_ref p, size_t start, struct paint_slot_list *slots);
void alignment_alignment_close(struct alignment_alignment *self, struct prepared_ref p, size_t i);
struct attachment alignment_alignment_attach(struct alignment_alignment *self, struct prepared_ref p, size_t parent, struct alignment_extent extent, struct style_vertical_align align, double line_height);
struct alignment_extent alignment_alignment_extent(const struct alignment_alignment *self);
double alignment_alignment_offset(const struct alignment_alignment *self, struct attachment at);
double alignment_alignment_box_offset(const struct alignment_alignment *self, size_t inline_);
// ---- text/engine/src/lines/paint/ends.rs -------------------------------------------------------

// One cell of the walks that find where the line's content, its trailing white space and its last
// places end; false once they have ended, having read none. An out-of-flow box's place is no
// content of its line: white space that would trail without it trails before it (CSS Text 3
// §4.1.3). The place stays on the line only where that space fits, so the measure counts the
// space and the painted line does not. A paragraph without empty or positioned inlines needs no
// backward walk.
bool paint_job_find_ends(struct paint_job *self, struct prepared_ref p);
// ---- text/engine/src/lines/paint/fast.rs -------------------------------------------------------

// A fallback face can extend the strut under normal line height.
struct layout_unit_layout_unit_pair prepared_core_plain_metrics(const struct prepared_core *self, struct size_list runs);
// Shared predicate proving that `(start, b)` lies in the plain cached LTR or pure-RTL subset
// where glyph advances equal `PaintJob` width without shaping (`P11`, `LLP 1186.004` D2),
// streaming each cached run slice to `visit`.
struct simple_ltr_header_option fast_check_simple_ltr(struct prepared_ref p, size_t start, size_t end, size_t first, size_t fit_end, struct break_point b, struct shaper_capabilities caps, size_t glyph_limit, void (*visit)(void *context, struct size_size_range_pair), void *context);
struct u32_size_pair_option fast_simple_budget(size_t cells, bool synchronous, struct job_budget budget);
struct size_range_f64_pair_option fast_simple_ltr_line_used(struct prepared_ref p, size_t start, struct break_point b, double origin, struct shaper_capabilities caps, size_t glyph_limit);
// Zero-alloc exact glyphless line metrics for the proven plain cached LTR and pure-RTL subset
// (`LLP 1186.004` D2). Shares `check_simple_ltr` with `PaintJob::try_paint_simple_ltr` so width,
// height, and baseline match `LineJob::next` bit for bit by construction (`P11`).
struct line_range_f64_pair_option fast_simple_ltr_line_range(struct prepared_ref p, size_t start, struct break_point b, double origin, double available, struct shaper_capabilities caps);
bool direct_ltr_paint(struct direct_ltr *self, struct prepared_ref p, size_t run, size_t fit_end, double *pen, struct placed_glyph_list *out);
void paint_job_try_start_direct_ltr(struct paint_job *self, struct prepared_ref p, struct shaper *shaper);
struct lines_line_f64_pair_option_option paint_job_try_paint_simple_ltr(struct paint_job *self, struct prepared_ref p, struct shaper *shaper, struct job_budget *budget);
// ---- text/engine/src/lines/pieces.rs -----------------------------------------------------------

struct f64_x2 text_pieces_piece_interval(const struct text_pieces_piece *self, size_t part);
struct size_option pieces_find(const struct pieces *self, size_t index);
const struct text_pieces_piece *pieces_piece(const struct pieces *self, size_t index);
void pieces_retire(struct pieces *self, const struct fragment_arena *arena);
void pieces_observe(struct pieces *self, struct prepared_ref p, size_t index, size_t cell, struct size_range line, bool has_content);
struct size_inline_edge_pair_x2_option pieces_attachment(const struct pieces *self, size_t i);
// Whether the cell sets the box's piece baseline: one alignment lookup a piece.
bool pieces_sets_baseline(const struct pieces *self, size_t index, size_t cell);
// A descendant's margin lies inside its ancestor's piece.
void pieces_place(struct pieces *self, size_t index, size_t cell, struct layout_unit_option baseline, struct f64_x2 *interval);
// Keep boxes on either side of reordered content in separate rectangles. An ancestor's opening
// placeholder belongs to that ancestor.
void pieces_fragment(struct pieces *self, size_t index, size_t cell, size_t visual, struct bool_x2 arg4, struct f64_x2 interval);
struct leaf pieces_descendant(const struct pieces *self, size_t index);
// One cell of a culled box, at visual position `visual`: it extends the box's last run when that
// run has the same source and ended at the cell before, and starts a run otherwise. A cell with
// no leaf (a bidi control, a forced break) only marks the position.
void pieces_leaf(struct pieces *self, size_t index, struct leaf_option leaf, size_t item, struct u8_option level, struct f64_x2 content, size_t visual, struct layout_unit baseline, size_t style);
struct placed_inline pieces_own(const struct pieces *self, struct itemize_inline_box_list boxes, const struct text_pieces_piece *piece, size_t part);
// The next rectangle to publish: a box's own piece, or one rectangle of a culled box's contents.
struct placed_inline_option pieces_next(struct pieces *self, struct itemize_inline_box_list boxes, struct placed_atomic_list atomics);
// ---- text/engine/src/lines/prepare.rs ----------------------------------------------------------

// Start collecting items for a paragraph owned by a layout job.
struct items_items preparation_batch_shaper_collect_items(struct fragment_arena releases);
// Switches a `MaxContent`-prepared paragraph to the `MinContent` break filter in O(1) without
// mutating the immutable `PreparedCore::breaks`.
bool prepared_prepared_switch_to_min_intrinsic_step(struct prepared_prepared *self, size_t *_cursor, size_t *_kept, struct job_budget *_budget);
bool prepared_prepared_prepare_mode(struct items_items *items, struct style_text_style_list styles, struct lines_settings settings, struct shaper *shaper, struct checkpoint_ref_break_state_pair_option seed, bool editable, struct prepared_prepared *out, struct layout_refusal *error);
// ---- text/engine/src/lines/prepared.rs ---------------------------------------------------------

struct break_point break_point_default(void);
struct break_point break_point_new(size_t byte, enum break_kind kind);
size_t break_point_byte(struct break_point self);
struct line_offer line_offer_width(struct layout_unit width);
struct size_range_option prepared_core_box_cells(const struct prepared_core *self, size_t i);
// Approximate retained Rust-heap bytes of this `PreparedCore` in O(1) time, used for bounded
// session LRU accounting (`LLP 1186.004` D3).
size_t prepared_core_estimated_bytes(const struct prepared_core *self);
struct prepared_ref prepared_core_query_ref(const struct prepared_core *self, struct line_offer offer);
const struct spaced_hyphen *prepared_core_spaced_hyphen(const struct prepared_core *self, size_t start, size_t end);
// True iff no flow cell can produce tabs, empty-inline flags, or atomic/place entries.
bool prepared_core_is_plain_line_output(const struct prepared_core *self);
size_t items_flow_trimmed_start(const struct items_flow *self, struct style_text_style_list styles, struct u32_list table, size_t i);
size_t items_flow_trimmed_end(const struct items_flow *self, struct style_text_style_list styles, struct u32_list table, size_t i);
// Refitting can rewind the cursor past the break found by the scan.
size_t prepared_ref_first_break(struct prepared_ref self, size_t start, size_t hint);
struct break_point_option prepared_ref_line_break(struct prepared_ref self, struct break_point raw, size_t start, double width);
bool prepared_ref_hanging_boundary(struct prepared_ref self, size_t end);
bool prepared_ref_opens_with_hanging_space(struct prepared_ref self, size_t i);
bool prepared_ref_emergency_at(struct prepared_ref self, size_t i);
bool prepared_ref_hanging_end(struct prepared_ref self, size_t first, size_t end);
bool prepared_ref_trims_between_edges(struct prepared_ref self, size_t i, double before, double width);
// A trailing space may hang or disappear while its opening decoration still needs room. A
// separate bidi run can also wrap at its closing edge.
bool prepared_ref_inline_edge_overflows(struct prepared_ref self, bool can_rewind, size_t end, double used, double width);
// Only line fitting can let decoration overflow. Both intrinsic measurements count the full
// signed edge even at a soft break.
double prepared_ref_overflow_edges(const struct prepared_ref *self, size_t start, size_t end, bool soft);
// A final place can stay with the word once the collapsible space disappears. Preserved spaces
// must fit before the place.
size_t prepared_core_before_ending_places(const struct prepared_core *self, size_t start, size_t end);
// Ignore breaks through the line's leading spaces and paint positions.
size_t prepared_core_leading(const struct prepared_core *self, size_t start);
bool prepared_core_kept_space(const struct prepared_core *self, size_t i);
bool prepared_core_collapsible_space(const struct prepared_core *self, size_t i);
bool prepared_core_hangs_at(const struct prepared_core *self, size_t i);
// An overflowing word keeps the next space in its bidi run. A tab starts a separate text item.
bool prepared_core_keeps_separator_group(const struct prepared_core *self, size_t end, struct query_settings settings);
bool prepared_core_allowed_with(const struct prepared_core *self, struct break_point b, enum shaping_joining joining);
struct font_metrics prepared_core_run_metrics(const struct prepared_core *self, size_t run, size_t style);
struct font_metrics prepared_core_style_font(const struct prepared_core *self, size_t style);
bool prepared_core_has_tab(const struct prepared_core *self, struct size_range range);
struct size_tab_stop_pair_list prepared_core_tabs(const struct prepared_core *self);
struct spaced_hyphen_list prepared_core_spaced_hyphens(const struct prepared_core *self);
struct size_range_list prepared_core_break_space_items(const struct prepared_core *self);
struct f64_list prepared_core_edge_prefix(const struct prepared_core *self);
double prepared_core_removed_edges(const struct prepared_core *self, struct size_range cells);
size_t prepared_core_trim_start_at(const struct prepared_core *self, size_t i);
size_t prepared_core_trim_end_at(const struct prepared_core *self, size_t i);
struct f64_f64_pair prepared_core_edge_width_at(const struct prepared_core *self, size_t i);
uint8_t prepared_core_base_at(const struct prepared_core *self, size_t i);
// A place can separate the kept space from its following empty box.
struct size_option prepared_core_kept_before_place(const struct prepared_core *self, size_t end);
bool prepared_core_follows_word(const struct prepared_core *self, size_t at);
bool prepared_core_empty_after_kept_space(const struct prepared_core *self, size_t i);
// On a fresh line the empty box travels with the next word. A space in the surrounding text can
// still separate them.
bool prepared_core_joins_continuation(const struct prepared_core *self, size_t start, size_t end);
// Applies `filter` to a raw break opportunity without mutating `breaks`.
struct break_point_option prepared_core_filter_break(const struct prepared_core *self, struct break_point b, enum break_filter filter);
bool query_settings_applies(struct query_settings self, enum place_rule _rule);
const struct prepared_core *prepared_ref_deref(const struct prepared_ref *self);
const struct prepared_core *prepared_prepared_deref(const struct prepared_prepared *self);
struct prepared_ref prepared_prepared_as_ref(const struct prepared_prepared *self);
// Validates styles and resolves width-dependent `text-indent` for a cached `Rc<PreparedCore>`
// without re-preparing (`LLP 1186.004` D3).
bool prepared_prepared_resolve_settings(struct style_text_style_list styles, struct lines_settings settings, struct layout_unit_option basis, const struct calc_table *calc, struct lines_settings *out, struct layout_refusal *error);
// Constructs a `Prepared` view over an existing shared `Rc<PreparedCore>` at a new width/indent
// offer with zero re-preparation.
struct prepared_prepared prepared_prepared_from_core(struct prepared_core *core, struct lines_settings settings, enum break_filter filter);
// Returns the current width/indent/filter query offer for this view.
struct line_offer prepared_prepared_offer(const struct prepared_prepared *self);
// Updates the active read-only break filter without mutating `PreparedCore`.
void prepared_prepared_set_filter(struct prepared_prepared *self, enum break_filter filter);
// ---- text/engine/src/lines/start.rs ------------------------------------------------------------

// Where the next line begins. Read it between two lines.
struct line_start line_job_line_start(const struct line_job *self);
// A job whose next line is the one that begins at `at`.
struct line_job line_job_from_line(struct line_start at);
// ---- text/engine/src/lines/walk.rs -------------------------------------------------------------

struct line_range line_range_measured(const struct items_flow *flow, struct size_range cells, struct break_point point, struct layout_unit used, struct layout_unit height, struct layout_unit baseline);
// Exact shrink-wrap width solver (`LLP 1186.004` D4): finds the minimum width `w <= max_width`
// (to within `precision`) that preserves the line count at `max_width` without introducing
// overflow.
//
// Returns `Err(TightWidthNeedsShaper)` when `shaper` is `None` and any probed width cannot be
// proven exact from cached prefix advances (`P13`).
bool prepared_core_tight_width_exact(const struct prepared_core *self, struct layout_unit max_width, struct layout_unit precision, struct shaper *shaper, struct layout_unit *out, struct tight_width_needs_shaper *error);
// ---- text/engine/src/shaping.rs ----------------------------------------------------------------

// The horizontal block ellipsis is shaped in the clamping block's font.
struct shape_input shaping_block_ellipsis(const struct style_text_style *style, uint64_t revision);
// The cursive scripts in CSS Text 3 Appendix D.
bool shaping_cursive(const struct itemize_run *run);
bool shaping_joining_run(const struct itemize_run *run);
// CSS Text 3 §7.2.1 suppresses spacing even between unjoined cursive letters.
bool shaping_letter_spaced(const struct itemize_run *run, uint32_t base);
// A format character that has no glyph of its own on a line.
bool shaping_hidden(uint32_t c);
bool shaping_isolated_steps(struct shaper *shaper, const struct shape_paragraph *text, const struct itemize_run *run, const struct style_text_style *style, struct size_range range, struct shaping_edges edges, struct work_work *work, struct shaped_run *out, enum shape_failure *error);
// Visit the same isolated request that will consume the delivered run.
void shaping_collect_request(struct collect_shapes *collector, const struct shape_paragraph *text, const struct itemize_run *run, const struct style_text_style *style, struct size_range range, struct shaping_edges edges, struct work_work *work);
void shape_buffer_push(struct shape_buffer *self, uint32_t ch, struct u32_option source);
struct isolated_shape isolated_shape_new(const struct itemize_run *run, const struct style_text_style *style, struct size_range target, struct size_range selected, struct shaping_edges edges);
struct shape_request isolated_shape_request(const struct isolated_shape *self, struct slice text);
void isolated_shape_build(struct isolated_shape *self);
struct shaped_run_shape_failure_result_option_bool_pair isolated_shape_step(struct isolated_shape *self, struct shaper *shaper, const struct shape_paragraph *text, bool synchronous);
struct shaped_run_shape_failure_result_option isolated_shape_advance(struct isolated_shape *self, struct slice text, const struct shape_paragraph *shared, struct shaped_run_option (*request_run)(void *context, const struct shape_request *), void *context);
struct shaped_run shaping_empty_run(struct font_instance font);
struct safe_bits safe_bits_from_run(struct bool_list_option utb, struct bool_list_option utc, size_t cluster_count, struct work_work *work);
bool safe_bits_is_safe(const struct safe_bits *self, size_t idx);
struct cached_run cached_run_build(struct itemize_run run, struct shaped_run shaped, struct work_work *work);
size_t cached_run_cluster_start(const struct cached_run *self, size_t byte);
bool cached_run_safe_at(const struct cached_run *self, size_t byte);
struct line_source cached_run_line_source(const struct cached_run *self, const struct style_text_style *style, struct size_range range, enum shaping_joining joining, struct shaping_edges edges, struct shaper_capabilities caps);
// ---- text/engine/src/whitespace.rs -------------------------------------------------------------

bool whitespace_collapses(enum style_white_space mode);
bool whitespace_wraps(enum style_white_space mode);
enum style_white_space whitespace_wrapping_mode(const struct style_text_style *style);
// `phase_one`, reading past out-of-flow places when `places` is set: a development paragraph can
// leave that out (`PlaceRule::Collapsing`).
struct items_flow whitespace_collapsed(struct items_items *items, struct style_text_style_list styles, bool places, bool boxes, struct work_work *work);
enum trailing whitespace_phase_two(enum style_white_space mode);
bool whitespace_is_bidi_control(uint32_t ch);
// Collapses ASCII collapsible whitespace (`' '`, `'\t'`, `'\n'`, `'\r'`) under CSS Text 3
// `white-space: normal` single-line rules (`LLP 1233.000` D2).
//
// Normalizes `\r\n` and `\r` to segment breaks, preserves `ItemKind::BidiControl` characters in
// place while treating them as transparent to run adjacency, `U+200B` adjacency, and edge
// trimming, preserves `U+00A0`, `U+3000`, and vertical controls (`U+000B`, `U+000C`, `U+0085`,
// `U+2028`, `U+2029`), and returns `Cow::Borrowed(text)` without allocating when already
// normalized.
struct slice whitespace_collapse_normal(struct slice text);
// ---- text/engine/src/work.rs -------------------------------------------------------------------

struct work_work work_work_scheduled(struct fragment_arena arena);
bool work_work_due(struct work_work *self);
void work_checkpoint(void);
struct lines_line_option work_finish_steps_lines_line_option(struct lines_line_option_option (*step)(void *context, struct job_budget *), void *context);
void work_finish_steps_unit(bool (*step)(void *context, struct job_budget *), void *context);
struct lines_line_option work_finish_lines_line_option_other(struct lines_line_option future);
bool work_finish_prepared_prepared_layout_refusal_result_other(struct prepared_prepared_layout_refusal_result future, struct prepared_prepared *out, struct layout_refusal *error);
void work_finish_unit_other(void);
bool work_is_ascii(struct slice text, struct work_work *work);
// `len` copies of `value`.
struct bool_list work_filled_bool(struct work_work *work, bool value, size_t len);
// `len` copies of `value`.
struct f64_list work_filled_f64(struct work_work *work, double value, size_t len);
// `len` copies of `value`.
struct u32_list work_filled_u32(struct work_work *work, uint32_t value, size_t len);
// `len` copies of `value`.
struct u8_list work_filled_u8(struct work_work *work, uint8_t value, size_t len);
// `len` copies of `value`.
struct size_list work_filled_size(struct work_work *work, size_t value, size_t len);
// `len` copies of `value`.
struct u8_option_list work_filled_u8_option(struct work_work *work, struct u8_option value, size_t len);
// `len` copies of `value`.
struct size_option_list work_filled_size_option(struct work_work *work, struct size_option value, size_t len);
// `len` copies of `value`.
struct bidi_class_option_list work_filled_bidi_class_option(struct work_work *work, struct bidi_class_option value, size_t len);
// `len` copies of `value`.
struct bidi_class_list work_filled_bidi_class(struct work_work *work, enum bidi_class value, size_t len);
// `len` copies of `value`.
struct f64_f64_pair_list work_filled_f64_f64_pair(struct work_work *work, struct f64_f64_pair value, size_t len);
// `from` appended to `out`, which has its room already.
void work_extend_u8(struct work_work *work, struct u8_list *out, struct u8_list from);
// `from` appended to `out`, which has its room already.
void work_extend_size(struct work_work *work, struct size_list *out, struct size_list from);
// `from` appended to `out`, which has its room already.
void work_extend_u8_option(struct work_work *work, struct u8_option_list *out, struct u8_option_list from);
// `from` appended to `out`, which has its room already.
void work_extend_bidi_class(struct work_work *work, struct bidi_class_list *out, struct bidi_class_list from);
// A copy of `from`.
struct u8_list work_copied_u8(struct work_work *work, struct u8_list from);
// A copy of `from`.
struct bidi_class_list work_copied_bidi_class(struct work_work *work, struct bidi_class_list from);
// `out` grown to `len` with copies of `value`; it has its room already.
void work_grow_u8(struct work_work *work, struct u8_list *out, uint8_t value, size_t len);
// `out` grown to `len` with copies of `value`; it has its room already.
void work_grow_size_option(struct work_work *work, struct size_option_list *out, struct size_option value, size_t len);
// `out` grown to `len` with copies of `value`; it has its room already.
void work_grow_font_metrics(struct work_work *work, struct font_metrics_list *out, struct font_metrics value, size_t len);
// `out` grown to `len` with copies of `value`; it has its room already.
void work_grow_gen_script_script(struct work_work *work, struct gen_script_script_list *out, enum gen_script_script value, size_t len);
struct work_parts_itemize_inline_box work_parts_itemize_inline_box_default(void);
struct work_parts_items_item work_parts_items_item_default(void);
struct work_parts_css_break work_parts_css_break_default(void);
struct work_parts_scalar_size_size_option_triple work_parts_scalar_size_size_option_triple_default(void);
struct work_parts_size_size_pair work_parts_size_size_pair_default(void);
struct work_parts_size_items_item_pair work_parts_size_items_item_pair_default(void);
struct work_parts_itemize_run work_parts_itemize_run_with_capacity(size_t cap);
struct work_parts_break_point work_parts_break_point_with_capacity(size_t cap);
void work_parts_itemize_inline_box_push(struct work_parts_itemize_inline_box *self, struct itemize_inline_box value);
void work_parts_itemize_run_push(struct work_parts_itemize_run *self, struct itemize_run value);
void work_parts_items_item_push(struct work_parts_items_item *self, struct items_item value);
void work_parts_css_break_push(struct work_parts_css_break *self, struct css_break value);
void work_parts_break_point_push(struct work_parts_break_point *self, struct break_point value);
void work_parts_scalar_size_size_option_triple_push(struct work_parts_scalar_size_size_option_triple *self, struct scalar_size_size_option_triple value);
void work_parts_size_size_pair_push(struct work_parts_size_size_pair *self, struct size_size_pair value);
void work_parts_size_items_item_pair_push(struct work_parts_size_items_item_pair *self, struct size_items_item_pair value);
struct items_item_ref_list work_parts_items_item_iter(const struct work_parts_items_item *self);
struct size_size_pair_list work_parts_size_size_pair_iter(const struct work_parts_size_size_pair *self);
// The values in order: each part is freed as the last value is taken from it.
struct size_items_item_pair_list work_parts_size_items_item_pair_into_values(struct work_parts_size_items_item_pair self);
const struct items_item *work_parts_items_item_last(const struct work_parts_items_item *self);
void work_parts_items_item_retire(struct work_parts_items_item self, const struct fragment_arena *arena);
// Takes the last element off. A list used so keeps its parts full but the last.
struct scalar_size_size_option_triple_option work_parts_scalar_size_size_option_triple_pop(struct work_parts_scalar_size_size_option_triple *self);
size_t work_parts_itemize_inline_box_len(const struct work_parts_itemize_inline_box *self);
size_t work_parts_itemize_run_len(const struct work_parts_itemize_run *self);
size_t work_parts_css_break_len(const struct work_parts_css_break *self);
size_t work_parts_break_point_len(const struct work_parts_break_point *self);
size_t work_parts_scalar_size_size_option_triple_len(const struct work_parts_scalar_size_size_option_triple *self);
size_t work_parts_size_size_pair_len(const struct work_parts_size_size_pair *self);
size_t work_parts_size_items_item_pair_len(const struct work_parts_size_items_item_pair *self);
struct itemize_run *work_parts_itemize_run_last_mut(struct work_parts_itemize_run *self);
struct itemize_inline_box *work_parts_itemize_inline_box_get_mut(struct work_parts_itemize_inline_box *self, size_t at);
struct scalar_size_size_option_triple *work_parts_scalar_size_size_option_triple_get_mut(struct work_parts_scalar_size_size_option_triple *self, size_t at);
struct size_size_pair *work_parts_size_size_pair_get_mut(struct work_parts_size_size_pair *self, size_t at);
// Frees the list a part a charge.
void work_parts_scalar_size_size_option_triple_discard(struct work_parts_scalar_size_size_option_triple self, struct work_work *work);
// Frees the list a part a charge.
void work_parts_size_size_pair_discard(struct work_parts_size_size_pair self, struct work_work *work);
struct itemize_inline_box_list work_parts_itemize_inline_box_gather(struct work_parts_itemize_inline_box self, struct work_work *work);
struct itemize_run_list work_parts_itemize_run_gather(struct work_parts_itemize_run self, struct work_work *work);
struct css_break_list work_parts_css_break_gather(struct work_parts_css_break self, struct work_work *work);
struct break_point_list work_parts_break_point_gather(struct work_parts_break_point self, struct work_work *work);
struct scalar_list work_collect_scalar(struct work_work *work, struct scalar_list iter);
struct u8_list work_collect_u8(struct work_work *work, struct u8_list iter);
struct u8_option_list work_collect_u8_option(struct work_work *work, struct u8_option_list iter);
struct font_metrics_list work_collect_font_metrics(struct work_work *work, struct font_metrics_list iter);
struct checkpoint_list work_collect_checkpoint(struct work_work *work, struct checkpoint_list iter);
struct bidi_class_list work_collect_bidi_class(struct work_work *work, struct bidi_class_list iter);
#endif
