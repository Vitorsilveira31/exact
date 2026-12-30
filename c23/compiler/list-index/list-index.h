// Keyed row heights, visible ranges and scroll anchors for a list window (LLP 1172.002 E3).
#ifndef COMPILER_LIST_INDEX_H
#define COMPILER_LIST_INDEX_H
#include "../base/common.h"

// The rejected key, measurement or geometry change.
enum index_error : uint8_t {
    // The row size is negative or nonfinite.
    INDEX_ERROR_INVALID_HEIGHT,
    // The viewport or offset is invalid.
    INDEX_ERROR_INVALID_GEOMETRY,
    // Two rows have the same canonical key.
    INDEX_ERROR_DUPLICATE_KEY,
    // The measured key has left the collection.
    INDEX_ERROR_UNKNOWN_KEY,
    // The accumulated extent exceeds finite geometry.
    INDEX_ERROR_EXTENT_OVERFLOW,
    // The collection cannot reserve the requested positions.
    INDEX_ERROR_CAPACITY_OVERFLOW,
    // A measurement generation cannot advance.
    INDEX_ERROR_GENERATION_EXHAUSTED,
};

// The layout epoch and row generation a measured size answers.
struct measurement_token {
    uint64_t epoch;
    uint64_t generation;
};

struct row_height {
    double height;
    uint32_t epoch;
};

// A position before an edit. The caller knows which old rows survive.
struct anchor {
    struct size_option row;
    double prefix;
    double within;
    bool follows_end;
    // How far past the end the port was (a rubber band under a finger or a fling): kept past
    // the end, an end it follows included, so a correction does not pull the band back.
    double beyond;
    // The offset it was taken at, unclamped: with no row to anchor, the port is kept there,
    // past the end too (a rubber band on a list shorter than its port).
    double raw;
};

struct list_index_row {
    struct slice key;
    uint64_t generation;
};

struct list_index_row_list {
    struct list_index_row *at;
    uint32_t count, room;
};

// The middle stays in place across end edits. The prefix grows in reverse order. Stored positions
// are relative to a wrapping origin so prepends never renumber keys.
struct membership {
    struct list_index_row_list prefix;
    struct list_index_row_list rows;
    struct list_index_row_list suffix;
    struct slice_size_map positions;
    size_t origin;
};

// The visible rows and the segments the host must mount.
struct list_index_window {
    // The destination band before pins, a deferred host band and zero-height omissions.
    struct size_range overscan;
    // Sorted, nonempty, disjoint positive-height runs plus at most two pins. Interior
    // zero-height rows are excluded unless explicitly pinned.
    struct size_range_list segments;
};

struct sum_tree {
    struct f64_list sums;
    struct u32_list measured;
    uint64_t epoch_base;
    size_t base;
    size_t head;
    size_t len;
    size_t zeros;
};

// Keyed prefix sums of estimated and measured extents for one collection.
struct size_index {
    struct membership members;
    struct sum_tree tree;
    double estimate;
    uint64_t epoch;
    uint64_t next_generation;
    // Main-axis padding before and after the rows (LLP 1010 §6.9).
    struct f64_x2 padding;
    // What the turn that armed it changed (`SizeIndex::arm`).
    struct journal *journal;
};

// Result of replacing keys in a `SizeIndex`.
struct replace_summary {
    // Count of old keys that survived into the new list.
    size_t survived;
    // Surviving rows that held a measured height: `(old_idx, new_idx)`.
    struct size_size_pair_list survived_measured;
    // True when the leading rows are a newly prepended page: either all rows before the
    // surviving old row 0 are new (`first_new > 0`), or old row 0 stayed at 0 and all rows
    // strictly between 0 and surviving old row 1 (`second_new > 1`) are new.
    bool start_paged;
};

struct list_index_undo_list {
    struct list_index_undo *at;
    uint32_t count, room;
};

// A turn's changes to an index, oldest first, after its scalars as armed.
struct journal {
    struct u64_u64_f64_x2_triple_option scalars;
    struct list_index_undo_list undo;
};

enum list_index_undo_kind : uint8_t {
    LIST_INDEX_UNDO_ROW,
    LIST_INDEX_UNDO_PUSH,
    LIST_INDEX_UNDO_POP,
    LIST_INDEX_UNDO_TREE,
    LIST_INDEX_UNDO_MEMBERSHIP,
};
struct list_index_undo {
    enum list_index_undo_kind kind;
    union {
        struct {
            size_t first;
            struct row_height second;
            uint64_t third;
        } row;
        bool push;
        struct {
            bool first;
            struct list_index_row second;
            struct row_height third;
        } pop;
        struct sum_tree *tree;
        struct membership_sum_tree_pair *membership;
    };
};

struct membership_sum_tree_pair {
    struct membership first;
    struct sum_tree second;
};

struct measurement_token_option {
    bool some;
    struct measurement_token value;
};

#include "support.h"

// ---- engine/list-index/src/lib.rs --------------------------------------------------------------

struct membership membership_new(struct list_index_row_list rows, struct slice_size_map positions);
const struct list_index_row *membership_get(const struct membership *self, size_t i);
uint64_t *membership_generation_mut(struct membership *self, size_t i);
// How far short of a fractional end a port at its end may report, in CSS pixels or points: a
// browser's scroll range is whole pixels, rounded from a fractional extent in Chrome (a 210.72 px
// extent in a 140 px port scrolls to 71) and floored in WebKit (it stops at 70); native geometry
// rounds through f32 and device pixels. A port less than this from the end is at it, on every
// host, whatever the extent; a reader a whole pixel up is not.
#define END_SLACK 1.0
// Zero estimates are legal, but cannot bootstrap a visible row by geometry. Choose a positive
// estimate for unmeasured content; measured zeroes are fine.
bool size_index_new(double estimated_height, struct size_index *out, enum index_error *error);
// Rebuild membership from key slices, reusing surviving `Rc<str>` allocations and returning
// survival summary for `List::replace`.
bool size_index_replace_key_strs(struct size_index *self, struct slice_list keys, struct anchor *anchor, struct replace_summary *out, enum index_error *error);
bool size_index_compact_after_trim(struct size_index *self, enum index_error *error);
// Append one unique key without rebuilding membership.
bool size_index_push_back(struct size_index *self, struct slice key, enum index_error *error);
// Prepend one unique key without renumbering.
bool size_index_push_front(struct size_index *self, struct slice key, enum index_error *error);
struct row_height size_index_estimate(const struct size_index *self);
bool size_index_push(struct size_index *self, struct slice key, bool front, enum index_error *error);
bool size_index_insert(struct size_index *self, struct list_index_row row, struct row_height size, bool front, enum index_error *error);
// Only a previously pushed row can be trimmed without a membership rebuild.
void size_index_pop(struct size_index *self, bool front);
// Number of logical rows, including unmounted rows.
size_t size_index_len(const struct size_index *self);
struct slice_option size_index_key(const struct size_index *self, size_t index);
// Retain a displayed identity while an edit replaces the membership.
struct slice_option size_index_held_key(const struct size_index *self, size_t index);
// The current logical position of a surviving key.
struct size_option size_index_position(const struct size_index *self, struct slice key);
// The measured or provisional extent at this position.
struct f64_option size_index_height(const struct size_index *self, size_t index);
// Restore a collapsed row so it can enter the window for measurement.
bool size_index_restore_estimate(struct size_index *self, struct slice key, enum index_error *error);
// A measurement retained across an invalidation, excluding provisional estimates.
struct f64_option size_index_stale_height(const struct size_index *self, size_t index);
// Height of rows `[0, end)`, including `end == len()`; O(log N).
struct f64_option size_index_prefix(const struct size_index *self, size_t end);
double size_index_total_height(const struct size_index *self);
// The rows and the padding after them: past every offset a port takes.
double size_index_scroll_extent(const struct size_index *self);
void size_index_set_padding(struct size_index *self, double leading, double trailing);
double size_index_leading(const struct size_index *self);
double size_index_trailing(const struct size_index *self);
// First row whose bottom is strictly after `offset`; zero-height prefixes are skipped in O(log
// N). At/past total height there is no containing row.
bool size_index_row_at(const struct size_index *self, double offset, struct size_option *out, enum index_error *error);
struct measurement_token_option size_index_measurement_token_at(const struct size_index *self, size_t index);
// Current measurements for a nonempty geometric band, in O(log N).
bool size_index_range_measured(const struct size_index *self, struct size_range range);
// Both the destination and a deferred clip can require fresh measurements.
bool size_index_bands_measured(const struct size_index *self, struct size_range_x4 bands);
// O(1) invalidation for width/typography/global content changes. No row scan or height reset:
// existing heights remain estimates until measured again.
bool size_index_invalidate_all(struct size_index *self, enum index_error *error);
// O(log N) keyed invalidation for changed content or remounted row roots.
bool size_index_invalidate_row(struct size_index *self, struct slice key, struct measurement_token *out, enum index_error *error);
// Validate the height even for a stale token. A stale report changes nothing.
bool size_index_set_measured_height_at(struct size_index *self, size_t i, struct measurement_token token, double height, bool *out, enum index_error *error);
// Overscan includes both outermost positive rows, even when empty rows split its interior into
// several mounted segments.
bool size_index_window_band(const struct size_index *self, double offset, double viewport, struct f64_x2 lead, struct size_range *out, enum index_error *error);
// Clamp overscroll and extend the viewport by the requested lead on each side. A zero-height port
// can still have pins. Ignore missing pin keys.
bool size_index_window_led(const struct size_index *self, double offset, double viewport, struct f64_x2 lead, struct slice_option_x2 pins, struct list_index_window *out, enum index_error *error);
// A host offset includes the leading inset. Allow a viewport of travel on each side before
// another report reaches core.
bool size_index_host_band(const struct size_index *self, double offset, double viewport, struct size_range *out, enum index_error *error);
// Keep the host and destination bands separate. A large insertion must not mount or wait for
// measurements of the intervening rows. Return only a band that needs a separate measurement
// check.
struct size_range size_index_cover(const struct size_index *self, struct list_index_window *window, struct size_range band);
// O(log N), no key copy. `follow_end` opts into following only if the clamped offset is at the
// end of a nonzero scrollport within host rounding tolerance. Otherwise preserve the first
// visible key's top relative to the scrollport (even if it shrinks), unless the offset is at the
// start: there, as CSS scroll anchoring selects no anchor at a zero offset (Chrome's
// `ScrollAnchor`), the list stays at its start and rows inserted above show (mail F8: a mail
// list's newest message, a row Undo puts back).
bool size_index_capture_anchor(const struct size_index *self, double raw, double viewport, bool follow_end, struct anchor *out, enum index_error *error);
// Preserve the replacement key's own screen coordinate while the old extents are available.
void size_index_retarget_anchor(const struct size_index *self, struct anchor *anchor, struct size_option (*survivor)(void *context, size_t), void *context);
// Return the restored offset and the movement of its surviving row. Clamping the port and
// following the end do not move a reading row.
bool size_index_restore_anchor(const struct size_index *self, const struct anchor *anchor, double viewport, struct size_option (*resolve)(void *context, size_t), void *context, struct f64_f64_pair *out, enum index_error *error);
struct size_range size_index_band(const struct size_index *self, double start, double end);
// The farthest a port of `viewport` scrolls: the rows and the padding after them, less the port
// (offsets count from the first row's start). A list shorter than that ends in the padding before
// its first row, down to `scrollTop` 0 (LLP 1010 §6.9).
double size_index_max_offset(const struct size_index *self, double viewport);
bool list_index_next_generation(uint64_t generation, uint64_t *out, enum index_error *error);
bool list_index_valid_height(double value, double *out, enum index_error *error);
bool list_index_valid_geometry(double value, enum index_error *error);
struct journal *list_index_active_journal(struct journal **journal);
// Record changes from the first call until the turn commits or rolls back.
void size_index_arm(struct size_index *self);
// The turn stood: nothing more is recorded.
void size_index_disarm(struct size_index *self);
// The turn was refused: the index as it was armed.
void size_index_rollback(struct size_index *self);
void size_index_note_row(struct size_index *self, size_t i, struct row_height size);
// ---- engine/list-index/src/sum_tree.rs ---------------------------------------------------------

// The packed epoch of a height kept after its row was invalidated.
enum : uint32_t { LIST_INDEX_RETAINED = 1 };
uint32_t sum_tree_pack_epoch(const struct sum_tree *self, uint64_t epoch);
uint64_t sum_tree_min_epoch(const struct sum_tree *self, struct size_range range);
void sum_tree_set_epoch(struct sum_tree *self, size_t index, uint64_t epoch);
void sum_tree_set_epoch_raw(struct sum_tree *self, size_t raw, uint32_t epoch);
void sum_tree_rebase(struct sum_tree *self, uint64_t base, struct journal *journal);
bool sum_tree_capacity(size_t len, size_t *out, enum index_error *error);
bool sum_tree_empty(size_t len, uint64_t epoch_base, struct sum_tree *out, enum index_error *error);
struct row_height sum_tree_leaf(const struct sum_tree *self, size_t index);
bool sum_tree_resize(struct sum_tree *self, size_t capacity, struct journal *journal, enum index_error *error);
bool sum_tree_push(struct sum_tree *self, struct row_height row, bool front, struct journal *journal, enum index_error *error);
void sum_tree_pop(struct sum_tree *self, bool front);
void sum_tree_rebuild(struct sum_tree *self);
double sum_tree_total(const struct sum_tree *self);
// Prune whole zero-height subtrees, including gaps inside the endpoint band. Work depends on
// selected rows and tree depth, not on the gap's row count.
struct size_range_list sum_tree_positive_ranges(const struct sum_tree *self, struct size_range band, size_t extra);
bool sum_tree_set(struct sum_tree *self, size_t index, double height, enum index_error *error);
double sum_tree_prefix(const struct sum_tree *self, size_t end);
double sum_tree_split(const struct sum_tree *self, size_t node, double before, double after);
// inclusive=true finds the first bottom >= offset (end of a half-open band), false finds the
// first bottom > offset (start of that band).
struct size_option sum_tree_find(const struct sum_tree *self, double offset, bool inclusive);
// Like `Self::find`, returning the matched row index alongside its exact prefix sum.
struct size_f64_pair_option sum_tree_find_with_prefix(const struct sum_tree *self, double offset, bool inclusive);
#endif
