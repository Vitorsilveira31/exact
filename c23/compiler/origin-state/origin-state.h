// Engine-independent origin collection state machine, fold/window/paging algorithms, and host
// launch time context (LLP 1172.026.006, LLP 1230 D3).
#ifndef COMPILER_ORIGIN_STATE_H
#define COMPILER_ORIGIN_STATE_H
#include "../num/num.h"
#include "../plan/plan.h"
#include "../core-eval/core-eval.h"

enum diff_key_kind : uint8_t {
    DIFF_KEY_TEXT,
    DIFF_KEY_NUMBER,
};
struct diff_key {
    enum diff_key_kind kind;
    union {
        struct slice text;
        uint64_t number;
    };
};

// The row a set last made and the row object it made it from. A fold that meets the same object
// again takes the same row, so a set's row keeps its object when the edits are folded again and
// the row it names did not change (an unrelated edit refused).
struct fold_made {
    struct plan_value_plan_value_pair_option value;
};

enum fold_step_kind : uint8_t {
    FOLD_STEP_ADD,
    FOLD_STEP_PUT,
    FOLD_STEP_SET,
    FOLD_STEP_REMOVE,
};
// One point as the fold applies it. A row carries its key at the declared key field.
struct fold_step {
    enum fold_step_kind kind;
    union {
        struct plan_value add;
        struct plan_value put;
        // The row's key and its named fields as `(place, value)`: a place in the row,
        // never a field's number in the port's descriptor; and the row it last made.
        struct {
            struct slice first;
            struct u32_plan_value_pair_list second;
            struct fold_made third;
        } set;
        struct slice remove;
    };
};

enum frontier_kind : uint8_t {
    FRONTIER_OPEN,
    FRONTIER_KEY,
    FRONTIER_PROJECTED,
};
struct frontier {
    enum frontier_kind kind;
    union {
        struct slice key;
        struct {
            struct plan_value_list_option cutoff;
            size_t known;
        } projected;
    };
};

// The base plus admitted points. A projected run keeps rows that edits or a larger viewport can
// reveal, while `shown` limits publication to the known prefix.
struct fold_run {
    struct plan_value_list rows;
    struct frontier frontier;
};

// Work and visible changes from applying points.
struct fold_moved {
    size_t probes;
    size_t copied;
    size_t shifts;
    size_t entering;
    size_t changed;
    size_t leaving;
};

struct fold_order {
    size_t index;
    bool descending;
};

struct fold_order_projected_order_links_ref_pair {
    struct fold_order first;
    const struct projected_order_links *second;
};

struct fold_order_projected_order_links_ref_pair_option {
    bool some;
    struct fold_order_projected_order_links_ref_pair value;
};

// Where a row holds its key and order field, and how many rows the list presents.
struct fold_shape {
    size_t key;
    size_t limit;
    struct fold_order_projected_order_links_ref_pair_option projected;
};

// An operation identity: the writer epoch and a checked counter (§4).
struct origin_state_op {
    uint64_t epoch;
    uint64_t counter;
};

struct origin_state_op_option {
    bool some;
    struct origin_state_op value;
};

// The settled origin head, in the runner's own terms (LLP 1172.026.006 §3).
struct origin_state_head {
    uint64_t seq;
    struct origin_state_op_option last_op;
};

enum origin_state_field_kind : uint8_t {
    ORIGIN_STATE_FIELD_TEXT,
    ORIGIN_STATE_FIELD_NUMBER,
    ORIGIN_STATE_FIELD_BOOL,
};
// One field of a captured row, of the kind its declaration names.
struct origin_state_field {
    enum origin_state_field_kind kind;
    union {
        struct slice text;
        double number;
        bool bool_;
    };
};

struct origin_state_field_list {
    struct origin_state_field *at;
    uint32_t count, room;
};

struct u32_origin_state_field_pair_list {
    struct u32_origin_state_field_pair *at;
    uint32_t count, room;
};

enum point_kind : uint8_t {
    POINT_ADD,
    POINT_PUT,
    POINT_SET,
    POINT_REMOVE,
};
// One captured point, in execution order, checked against the row's declared fields. An `Add` row
// already holds its made key. A `Set` names its fields as `(place, value)`: places in the row,
// ascending, never the key's (LLP 1203.001 §3). Only the port turns a place into a field's
// number.
struct point {
    enum point_kind kind;
    union {
        struct origin_state_field_list add;
        struct origin_state_field_list put;
        struct {
            struct slice key;
            struct u32_origin_state_field_pair_list fields;
        } set;
        struct slice remove;
    };
};

struct point_list {
    struct point *at;
    uint32_t count, room;
};

enum origin_work_kind : uint8_t {
    ORIGIN_WORK_OPEN,
    ORIGIN_WORK_EDIT,
    ORIGIN_WORK_READ,
};
// What the runner asks of the origin port, in issue order.
struct origin_work {
    enum origin_work_kind kind;
    union {
        struct {
            struct origin_state_op op;
            struct origin_state_head expected;
            struct point_list points;
        } edit;
        // Read from the start, forward, up to `limit` rows at the settled head. `read`
        // names this demand; a newer one supersedes it.
        struct {
            uint64_t read;
            size_t limit;
        } read;
    };
};

struct recorded_draw_list {
    struct recorded_draw *at;
    uint32_t count, room;
};

enum draws_kind : uint8_t {
    DRAWS_LIVE,
    DRAWS_REPLAY,
};
// Where the 16-byte draws for made keys come from (LLP 1172.026.006 §3).
struct draws {
    enum draws_kind kind;
    union {
        // A live source, consumed once per reached `add`.
        struct {
            struct u8_x16 (*live)(void *context);
            void *live_context;
        };
        // A recorded session's draws, consumed in the order they were recorded.
        struct recorded_draw_list replay;
    };
};

// One consumed draw: the evaluation that consumed it, the placement, and its bytes.
struct recorded_draw {
    uint64_t turn;
    uint32_t site;
    struct u8_list bytes;
};

enum draw_refusal_kind : uint8_t {
    DRAW_REFUSAL_MISSING,
    DRAW_REFUSAL_EXTRA,
    DRAW_REFUSAL_TRUNCATED,
    DRAW_REFUSAL_ORDER,
};
// Why a replayed session's draws do not fit what it reaches.
struct draw_refusal {
    enum draw_refusal_kind kind;
    union {
        // A reached `add` has no recorded draw for its turn.
        struct {
            uint64_t turn;
            uint32_t site;
        } missing;
        // A recorded draw for this turn was not consumed.
        struct {
            uint64_t turn;
            uint32_t site;
        } extra;
        // A recorded draw is not 16 bytes.
        struct {
            uint64_t turn;
            uint32_t site;
            size_t len;
        } truncated;
        // The next recorded draw belongs to another placement.
        struct {
            uint64_t turn;
            uint32_t site;
            uint32_t recorded;
        } order;
    };
};

// Development counts of the collection's work, read by the cost law's check.
struct origin_counts {
    size_t edits;
    size_t head_uses;
    size_t reads;
    size_t read_rows;
    size_t entering;
    size_t changed;
    size_t leaving;
    size_t captures;
    // Rows a point's searches or cutoff check read.
    size_t probes;
    // Retained row references moved to another slot by an effective point.
    size_t shifts;
    // Rows a window's diff visited: each row of the old base, each row of the edits it covers
    // and each incoming row, once.
    size_t diffed;
    // Row references copied: into the run a fold or an admission starts from, into a window
    // slot's list, and into the base a window builds.
    size_t copied;
    // Keys a window's validation visited.
    size_t validated;
    // Changes to the presented run: an admission, a refusal or a window.
    size_t updates;
    // Commits that published owed projections, accepted or refused.
    size_t publications;
};

// Where the collection stands with its port.
enum origin_state_phase : uint8_t {
    // The open is outstanding.
    ORIGIN_STATE_PHASE_OPENING,
    // The first window's read is outstanding.
    ORIGIN_STATE_PHASE_READING,
    // Writes are admitted while fewer than `MAX_WAITING` admitted edits have no outcome; one
    // is posted at a time.
    ORIGIN_STATE_PHASE_OPEN,
    // The open or a window was refused; writes are refused at admission.
    ORIGIN_STATE_PHASE_FAILED,
    // The port could not say whether the posted edit applied. Final in this slice: the
    // collection has failed by name (`collection-recovery`), the edit stays pending (only
    // reconciliation settles it, LLP 1172.026.006 §6, a later slice), and every later answer,
    // for that operation or any other, is refused before it is spent and changes nothing.
    ORIGIN_STATE_PHASE_RECONCILING,
};

// A named write reached in a turn: its pending and result slots, and their values when the turn
// began, which a discarded edit restores.
struct origin_state_named {
    uint32_t pending;
    uint32_t result;
    struct plan_value_plan_value_pair before;
};

enum admission_journal_kind : uint8_t {
    ADMISSION_JOURNAL_NONE,
    ADMISSION_JOURNAL_LINE,
    ADMISSION_JOURNAL_UNNAMED,
};
// What a refused admission journals. A flat or unstamped origin holds at most one line; a stamped
// origin's reached unnamed sites, with the refusal they report, take one box that only a stamped
// write allocates.
struct admission_journal {
    enum admission_journal_kind kind;
    union {
        struct slice line;
        struct unnamed *unnamed;
    };
};

// A stamped origin's unnamed sites reached in a public turn, and the refusal that stopped it.
struct unnamed {
    struct u32_u32_pair_list sites;
    struct slice_slice_pair_option refusal;
};

struct origin_state_named_list {
    struct origin_state_named *at;
    uint32_t count, room;
};

struct fold_step_list {
    struct fold_step *at;
    uint32_t count, room;
};

struct fold_run_option {
    bool some;
    struct fold_run value;
};

// Points staged by one commit, or kept by a public turn's commits that stood. An empty record
// admits: only a commit refused at admission clears `admit`.
struct origin_state_staged {
    struct point_list points;
    struct origin_state_named_list named;
    bool admit;
    struct admission_journal journal;
    // The points as the fold applies them, and the run they present.
    struct fold_step_list steps;
    struct fold_run_option run;
};

struct origin_state_head_option {
    bool some;
    struct origin_state_head value;
};

// An admitted edit: its operation, its points as the port takes them and as the fold applies
// them, each named write's pending and result slots with the attempt that admitted it, and where
// it stands.
struct origin_state_admitted {
    struct origin_state_op op;
    struct point_list points;
    struct fold_step_list steps;
    struct u32_u32_u64_triple_list named;
    // The settled head it was stamped with when it was posted.
    struct origin_state_head_option posted;
    // Its `Committed` reply was delivered: it has its outcome.
    bool committed;
    // An accepted window past its stamped head holds it, so it is out of the fold.
    bool covered;
};

struct draw_refusal_option {
    bool some;
    struct draw_refusal value;
};

// Per-turn state the capture writes through a shared borrow of the runner.
struct capture {
    uint64_t evaluations;
    // What the commit in progress staged.
    struct origin_state_staged staged;
    // What the public turn's commits that stood kept.
    struct origin_state_staged kept;
    struct draws draws;
    struct recorded_draw_list record;
    struct draw_refusal_option refusal;
};

enum ask_kind : uint8_t {
    ASK_NONE,
    ASK_OUT,
    ASK_REPLACING,
    ASK_LANDED,
};
// Where a served collection's request stands; an origin collection asks nothing.
struct ask {
    enum ask_kind kind;
    union {
        // Its rows are committed at this sequence: the window at it clears `pending`.
        uint64_t landed;
    };
};

enum retake_kind : uint8_t {
    RETAKE_NONE,
    RETAKE_OWED,
    RETAKE_TAKEN,
};
// The read a served unit's give-up leaves owed, so the rows shown do not stay older than the
// store's for the rest of the session: none, owed until the next viewport demand or the next
// answer that succeeds, or taken as this read. Nothing is scheduled at rest.
struct retake {
    enum retake_kind kind;
    union {
        uint64_t taken;
    };
};

struct origin_state_origin_state;
// Window checks and row retention selected for composite or served-position windows.
struct window_links {
    bool (*validate)(const struct origin_state_origin_state *, struct plan_value_list, struct slice *error);
    struct fold_run (*base)(const struct origin_state_origin_state *, struct plan_value_list);
};

struct diff_key_plan_value_map;
// Entries for a window ordered by a projected field.
struct projected_order_links {
    struct fold_moved (*fold)(struct fold_shape, struct fold_run *, struct fold_step_list, struct fold_order);
    bool (*validate)(const struct origin_state_origin_state *, struct plan_value_list, struct fold_order, struct slice *error);
    struct fold_run (*repair)(const struct origin_state_origin_state *, struct origin_state_head, struct plan_value_list, size_t, struct diff_key_plan_value_map);
};

struct origin_state_admitted_list {
    struct origin_state_admitted *at;
    uint32_t count, room;
};

struct origin_work_list {
    struct origin_work *at;
    uint32_t count, room;
};

// The collection's state, held by the selecting source.
struct origin_state_origin_state {
    struct collection_declaration declaration;
    uint32_t window;
    struct u32_u32_list_size_list_pair_map markers;
    // Each `Set` site's field places by its index, read from the plan once at open.
    struct size_u32_list_map sets;
    size_t key_index;
    struct fold_order_projected_order_links_ref_pair_option projected;
    const struct window_links *window_links;
    // A paged served collection's entries; none for any other.
    const struct page_links *page_links;
    // Its window between pages (`paged::Paged`), once a window was indexed: boxed apart, so
    // only the paging entries name its drop.
    struct any paged;
    size_t limit;
    enum origin_state_phase phase;
    struct origin_state_head_option head;
    uint64_t epoch;
    uint64_t counter;
    // Admitted edits in admission order: those without an outcome, and committed ones until a
    // window holds them.
    struct origin_state_admitted_list admitted;
    // The committed window, each row's object kept across windows.
    struct fold_run base;
    // The base with every admitted edit not yet held by a window folded over it, untrimmed:
    // always `fold(base, uncovered edits)`.
    struct fold_run presented;
    struct origin_work_list work;
    struct capture capture;
    bool first_window;
    struct origin_counts counts;
    // Projections the port settled that no standing turn has published yet.
    struct u32_plan_value_pair_list owed;
    // Publishing what is owed presents the first window.
    bool owed_opens;
    // The latest attempt of each named write, by its result slot.
    struct u32_u64_map attempts;
    // The live read and its limit; at most one read is live.
    struct u64_size_pair_option reading;
    // Reads demanded so far.
    uint64_t reads;
    // The reads demanded when a reply's rows were last released as a replace: a window of one
    // of them, read before the replace settled, never sets `current`.
    uint64_t fence;
    // A publication of what is owed was refused, and no turn since owed anything new or wrote
    // a slot: the same refusal is certain, so none is attempted.
    bool refused_publication;
    struct any projection_reads;
    struct any reply_status;
    // Edits the port refused whose rollback is still owed: no accepted turn has left nothing
    // owed since, so the screen may still show each as made.
    size_t rollbacks_owed;
    // A served collection's request.
    struct ask ask;
    // An answer settled the served request and its publication is still owed: the `pending`
    // it cleared stands through a refused publication.
    bool settled;
    // The read a give-up left owed.
    struct retake retake;
    // The failure slot holds a window's refusal, which a window that shows ends.
    bool read_failed;
    // A replace was refused with its rows unstored, and no publication that stood has shown
    // its failure since.
    bool unshown_refusal;
};

// Entries for a paged served collection: whether a page's answer fits, its application to the
// window shown, the shown rows' index, and whether the window shown is the store's at the settled
// head.
struct page_links {
    bool (*fits)(const struct origin_state_origin_state *, struct origin_state_head, struct slice *error);
    struct bool_slice_pair (*answer)(struct origin_state_origin_state *, struct origin_state_head, bool, struct plan_value_list, bool, struct u32_plan_value_pair_list *);
    void (*index)(struct origin_state_origin_state *, struct origin_state_head, size_t);
    bool (*exact)(const struct origin_state_origin_state *);
};

struct paged_paged {
    // The head and read limit of the window held in the base.
    struct u64_size_pair_option exact;
    // Served order only. The rows own their keys and never change slots between reads. At
    // most half the buckets hold a slot, so a miss ends.
    struct u32_list buckets;
};

// What the host said about the date. Zero until it says: the bake, and a host that has not
// supplied it, answer an unknown date as `0`.
struct wall_time {
    // Unix milliseconds at which `performanceNow()` read zero.
    double epoch_at_zero;
    // Minutes east of UTC in the viewer's zone (UTC+2 is `120`).
    double utc_offset;
};

struct wall_time_option {
    bool some;
    struct wall_time value;
};

// Where the viewer is: a BCP 47 locale (`en-GB`) and an IANA zone (`Europe/London`). Usable by
// `Intl` before the host reports: `en-US`/`UTC`.
struct origin_state_time_place {
    // BCP 47, the device's first preferred language.
    struct slice locale;
    // Ordered language preferences for catalog lookup. Empty uses `locale`.
    struct slice_list preferred_languages;
    // IANA, the device's current zone.
    struct slice time_zone;
    // A whole number below 2^32 (`SEED_LIMIT`) from the platform's secure random source,
    // drawn once per launch.
    double seed;
    // BCP 47, the regional format the platform's own date and number formatters use.
    struct slice format_locale;
};

struct origin_state_time_place_option {
    bool some;
    struct origin_state_time_place value;
};

// What a host knows at launch, before boot: the date, place, live clock, and window launch facts.
struct launch {
    // The date (`set_time`'s fact).
    struct wall_time_option time;
    // The viewer's locale, time zone and launch seed.
    struct origin_state_time_place_option place;
    // Where a live clock reads as the boot starts.
    struct f64_option clock;
    // The window's name (`main` when none is told).
    struct slice_option window_name;
    // Whether the router launches rooted.
    bool rooted;
};

struct diff_key_plan_value_map {
    struct diff_key_plan_value_map_entry *at;
    uint32_t count, room;
};

struct u32_origin_state_field_pair {
    uint32_t first;
    struct origin_state_field second;
};

struct diff_key_plan_value_map_entry {
    struct diff_key key;
    struct plan_value value;
};

#include "support.h"

// ---- engine/origin-state/src/lib.rs ------------------------------------------------------------

// Whether read `read` was demanded and a newer demand superseded it. Its answer changes nothing
// and fails nothing.
bool origin_state_origin_state_superseded(struct origin_state_origin_state *self, uint64_t read);
// ---- engine/origin-state/src/paged.rs ----------------------------------------------------------

enum : uint32_t { EMPTY = 4294967295u };
// ---- engine/origin-state/src/time.rs -----------------------------------------------------------

// Reserved resource source, answered before the app data seam.
#define TIME_SOURCE TEXT("exactTime")
// Fields an app may declare, filled by name.
extern const struct slice_list FIELDS;
// Nothing known: the boot reads the defaults.
extern const struct launch LAUNCH_NONE;
// The same host sample supplies the display locale for `t` and the fields of `exactTime`.
bool time_reads_wall_clock(const struct plan *plan);
#endif
