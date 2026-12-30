// The owner of a windowed list's scroll placement (LLP 1172.002.001).
#ifndef COMPILER_SCROLL_PLACEMENT_H
#define COMPILER_SCROLL_PLACEMENT_H
#include "../base/common.h"

// The literal `scroll-start` value of a windowed list.
enum scroll_placement_start : uint8_t {
    SCROLL_PLACEMENT_START_START,
    SCROLL_PLACEMENT_START_END,
};

struct policy {
    enum scroll_placement_start start;
    // `scrollFollowEnd`: stay at the end across edits while the reader is there.
    bool follow_end;
};

enum scroll_placement_payload_kind : uint8_t {
    SCROLL_PLACEMENT_PAYLOAD_END,
    SCROLL_PLACEMENT_PAYLOAD_FOLLOW,
    SCROLL_PLACEMENT_PAYLOAD_DELTA,
};
struct scroll_placement_payload {
    enum scroll_placement_payload_kind kind;
    union {
        // Go to the end, unless a newer gesture began. Then its reader keeps the rows on
        // screen, which `run` and `total` describe as in `Delta`.
        struct {
            uint32_t run;
            double total;
        } follow;
        // Move the viewport by `total` less what the host already applied for `run`.
        // `total` is the signed displacement since the run began.
        struct {
            uint32_t run;
            double total;
        } delta;
    };
};

// The outstanding placement of one list.
struct scroll_placement_request {
    // Strictly increasing within a mount, from 1.
    uint32_t sequence;
    // The host input epoch core had observed when it issued the row. A host cancels an `End`
    // from an earlier epoch: a gesture began since.
    uint32_t input_epoch;
    struct scroll_placement_payload payload;
};

// What a core turn left: the facts end placement depends on, in points.
struct scroll_placement_geometry {
    size_t count;
    // The rows' total block extent with the list's block padding.
    double extent;
    double viewport;
    // Block start and end padding.
    struct f64_x2 insets;
    // Whether every row of the end window has a measured extent. An empty list is measured.
    bool end_measured;
};

struct scroll_placement_turn {
    struct scroll_placement_geometry geometry;
    // How far the visible rows moved in content coordinates, estimate corrections included.
    // Zero when no key survived or none moved.
    double displacement;
    // The turn revealed a row through the directed command path.
    bool reveal;
};

// Why a host reported its position.
enum origin : uint8_t {
    // A drag, its deceleration, a wheel or a key moved the viewport.
    ORIGIN_USER,
    // A directed reveal finished.
    ORIGIN_DIRECTED,
    // The host applied a row. An echo never starts a placement.
    ORIGIN_PLACEMENT,
    // The host's range changed under a still viewport: an inset, its bounds or a clamp.
    ORIGIN_LAYOUT,
};

struct report {
    // Advanced by the host when a gesture begins.
    uint32_t epoch;
    double offset;
    double maximum;
    // A gesture or its deceleration is moving the viewport.
    bool live;
    enum origin origin;
};

// A host's answer to one row.
struct ack {
    uint32_t sequence;
    uint32_t epoch;
    // The run and the total the host has applied for it, after this row.
    uint32_t run;
    double applied;
    // The offset the host observed after applying or cancelling the row.
    double offset;
    // The host cancelled an end after a new gesture, a reveal or a move away, or a
    // displacement whose anchor left the window.
    bool cancelled;
};

// The default starts at the first row with no end following or pixel allowance.
struct planner {
    // Points per physical pixel: the tolerance of the measured end.
    double pixel;
    size_t geom_count;
    // `[extent, viewport, insets[0], insets[1]]`.
    struct f64_x4 geom;
    // `[offset, maximum]`.
    struct f64_x2 pos;
    // `[total, applied]`.
    struct f64_x2 run;
    // `(sequence, answered, run_id)`.
    struct u32_u32_u32_triple seq;
    // `(epoch, pending_epoch)`.
    struct u32_u32_pair epochs;
    uint16_t flags;
    struct policy policy;
};

struct scroll_placement_request_option {
    bool some;
    struct scroll_placement_request value;
};

#include "support.h"

// ---- engine/scroll-placement/src/lib.rs --------------------------------------------------------

// A single reordered row cannot carry a majority away. Verify the cancellation vote in a second
// pass, falling back to the first survivor.
double scroll_placement_visible_shift(struct f64_list shifts);
// A reveal or the reader's movement cancelled this gesture's outstanding end.
bool ack_supersedes_end(struct ack self, struct scroll_placement_request_option pending);
// The scene carries the run total as f32. Restore the planner's precision only for an exact echo
// of the outstanding row, never for an earlier total.
struct ack ack_restore_scene_total(struct ack self, struct scroll_placement_request_option pending);
bool planner_has(const struct planner *self, uint16_t bit);
void planner_set(struct planner *self, uint16_t bit, bool on);
struct planner planner_new(struct policy policy, double pixel);
// Travel can continue on the last published viewport during a resize.
double planner_published_viewport(const struct planner *self);
// The reader is moving the list. The host draws an edit's displacement under that movement, so an
// edit keeps the rows on screen, also at the end.
bool planner_moving(const struct planner *self);
// A changed policy samples the old window before an edit. Keep issued sequences and the host's
// applied totals until their answers arrive.
void planner_set_follow_end(struct planner *self, bool enabled, struct f64_option gap);
// The host's points per physical pixel.
void planner_set_pixel(struct planner *self, double pixel);
// The row to publish, until the host acknowledges it.
struct scroll_placement_request_option planner_pending(const struct planner *self);
bool planner_pinned(const struct planner *self);
// The gesture moving the list or still waiting for its settled report.
struct u32_option planner_gesture_epoch(const struct planner *self);
// An epoch notice can begin a newer gesture or settle the current one. Each issued sequence
// advances the applied total at most once.
bool planner_accepts(const struct planner *self, struct ack ack);
// Whether core should choose the list's window from its end.
bool planner_from_end(const struct planner *self);
// The displacement published to the host and not yet applied there.
double planner_unapplied(const struct planner *self);
// The outstanding displacement, also while an end request supersedes it.
double planner_carried(const struct planner *self);
// An idle reader at the end goes to the new end. A displacement only counts once a gesture begins
// before the host gets there.
bool planner_follows(const struct planner *self);
// Last position reported or acknowledged by the host, before outstanding corrections.
struct f64_option planner_host_offset(const struct planner *self);
// The list keeps the displacement until its next turn, without changing the total on an already
// issued request.
void planner_stage(struct planner *self, double displacement);
// A report can retire the edit before the list publishes it.
bool planner_staged(const struct planner *self);
// A mixed edit may move the rows visible at delivery even when the majority at publication did
// not move.
struct scroll_placement_request_option planner_turn_with_vote(struct planner *self, struct scroll_placement_turn turn, bool vote);
void planner_displace(struct planner *self, double by);
struct scroll_placement_request_option planner_report(struct planner *self, struct report report);
// Record a host's answer. Only the outstanding sequence retires; a late answer still records what
// the host applied for its run, and one older than an answer already recorded changes nothing.
// Sequence 0 reports the input epoch: a newer one begins a gesture, the same one ends it.
struct scroll_placement_request_option planner_acknowledge(struct planner *self, struct ack ack);
bool planner_measured_end_wanted(const struct planner *self);
// A host resolving a reveal can take the measured end early and defer it locally.
struct scroll_placement_request_option planner_publish_end(struct planner *self, bool allow_live);
struct scroll_placement_request_option planner_issue(struct planner *self, uint16_t kind);
#endif
