// engine/core-data/src/feeds.rs
#include "core-data.h"

#define UNCHANGED_MS 1000.0
#define CHANGED_MS 250.0
#define RETRY_MS 1000.0
#define RETRY_MAX_MS 30000.0
#define HELD_MS 3500.0
#define REPLACED_MS 1000.0
#define HOLDS 2

// The row of `resource`, the first one that has it.
static struct feeds_feed *feed_of(const struct feeds *self, size_t resource) {
    EACH (row, self->rows)
        if (row->resource == resource)
            return row;
    return nullptr;
}

// The order of `f64::total_cmp`.
static int total_order(double a, double b) {
    int64_t x = (int64_t)double_bits(a), y = (int64_t)double_bits(b);
    x ^= (int64_t)((uint64_t)(x >> 63) >> 1);
    y ^= (int64_t)((uint64_t)(y >> 63) >> 1);
    return (x > y) - (x < y);
}

// The order of the deadlines: by time, then by the due value.
static int pair_order(struct f64_due_pair a, struct f64_due_pair b) {
    int order = total_order(a.first, b.first);
    return order ? order : due_compare(a.second, b.second);
}

// Whether an answer may have another body than the one on screen: it has no tag, or another one.
static bool tag_differs(struct slice_option tag, struct slice_option shown) {
    return !tag.some || !shown.some || !slice_equal(tag.value, shown.value);
}

// Whether a feed waits longer than after a first failure.
static bool waits_after_failures(const struct feeds_feed *row) {
    return row->failures > 1 && row->due.some;
}

static bool wakes_waiting(void *context, const struct feeds_feed *row) {
    (void)context;
    return waits_after_failures(row);
}

struct hidden_wake {
    bool hidden;
    bool (*active)(void *context, size_t);
    void *context;
};

static bool wakes_when_shown(void *context, const struct feeds_feed *row) {
    const struct hidden_wake *w = context;
    return !w->hidden && (row->due.some || (!row->open && w->active(w->context, row->resource)));
}

struct answered_wake {
    bool (*server)(void *context, size_t);
    void *context;
};

static bool wakes_waiting_on(void *context, const struct feeds_feed *row) {
    const struct answered_wake *w = context;
    return waits_after_failures(row) && w->server(w->context, row->resource);
}

// feeds.rs:86-91
void feeds_register(struct feeds *self, size_t resource) {
    PUSH(&self->rows, (struct feeds_feed){.resource = resource});
}

// feeds.rs:93-95
struct feeds_feed *feeds_row(struct feeds *self, size_t resource) {
    return feed_of(self, resource);
}

// feeds.rs:97-104
struct f64_due_pair_option feeds_due(const struct feeds *self) {
    struct f64_due_pair_option least = {};
    if (self->hidden)
        return least;
    EACH (row, self->rows) {
        struct f64_option at = row->due;
        if (!at.some && row->held && row->stale)
            at = (struct f64_option){true, row->asked + REPLACED_MS};
        if (!at.some)
            continue;
        struct f64_due_pair pair = {at.value, {.kind = DUE_FEED, .feed = row->resource}};
        if (!least.some || pair_order(pair, least.value) < 0)
            least = (struct f64_due_pair_option){true, pair};
    }
    return least;
}

// feeds.rs:107-119
void feeds_settled(struct feeds *self, size_t resource, const struct core_data_question *question,
                   double now) {
    struct feeds_feed *row = feed_of(self, resource);
    if (!row)
        return;
    row->open = core_data_question_pending(question);
    if (question->kind == CORE_DATA_QUESTION_REUSE)
        return;
    // A compiled answer is as old as the build.
    row->due =
        question->kind == CORE_DATA_QUESTION_BAKED ? (struct f64_option){true, now} : (struct f64_option){};
    row->stale = false;
    row->held = false;
    row->body = (struct u8_list_option){};
    row->tag = (struct slice_option){};
    row->failures = 0;
}

// feeds.rs:122-128
struct slice_option feeds_tag(const struct feeds *self, size_t resource,
                              bool (*server)(void *context, size_t), void *context) {
    const struct feeds_feed *row = feed_of(self, resource);
    if (!row || !row->tag.some || row->lost || (row->holds.some && !row->holds.value))
        return (struct slice_option){};
    uint32_t holding = 0;
    EACH (other, self->rows)
        if (other->held && other->resource != resource && server(context, other->resource))
            holding++;
    return holding < HOLDS ? row->tag : (struct slice_option){};
}

// feeds.rs:131-136
void feeds_asked(struct feeds *self, size_t resource, bool held, double now) {
    struct feeds_feed *row = feed_of(self, resource);
    if (!row)
        return;
    row->due = (struct f64_option){};
    row->stale = false;
    row->asked = now;
    row->held = held;
}

// feeds.rs:139-144
struct size_option feeds_held(const struct feeds *self) {
    EACH (row, self->rows)
        if (row->held)
            return (struct size_option){true, row->resource};
    return (struct size_option){};
}

// feeds.rs:147-151
void feeds_let_go(struct feeds *self, size_t resource, double now) {
    struct feeds_feed *row = feed_of(self, resource);
    if (!row)
        return;
    row->due = (struct f64_option){true, now};
    row->held = false;
}

// feeds.rs:155-170
struct hearing_option feeds_hearing(const struct feeds *self, size_t resource,
                                    struct u8_list_slice_option_pair_option answer, bool same) {
    const struct feeds_feed *row = feed_of(self, resource);
    if (!row)
        return (struct hearing_option){};
    bool same_answer = (row->held && same)
                       || (answer.some && answer.value.second.some && row->tag.some
                           && slice_equal(answer.value.second.value, row->tag.value));
    enum hearing kind;
    if (row->due.some)
        kind = HEARING_SUPERSEDED;
    else if (row->stale || (row->held && !same_answer && !answer.some))
        kind = HEARING_STALE;
    else if (row->open)
        kind = HEARING_OPEN;
    else if (same_answer
             || (answer.some && row->body.some && u8_list_equal(row->body.value, answer.value.first)))
        kind = HEARING_UNCHANGED;
    else
        kind = HEARING_QUIET;
    return (struct hearing_option){true, kind};
}

// feeds.rs:174-179
bool feeds_hides(const struct feeds *self, size_t resource, bool same) {
    EACH (row, self->rows) {
        bool unseen = same ? row->body.some : row->failures == 0;
        if (row->resource == resource && !row->open && unseen)
            return true;
    }
    return false;
}

// feeds.rs:181-233
void feeds_heard(struct feeds *self, size_t resource, struct heard heard, double now) {
    struct feeds_feed *row = feed_of(self, resource);
    if (!row)
        return;
    bool is_answer = heard.kind == HEARD_ANSWER;
    bool held = row->held;
    row->held = false;
    double out = held ? now - row->asked : 0.0;
    // A server can refuse the headers of a held ask. The plain ask that follows tells
    // that from a lost connection.
    bool lost = row->lost;
    row->lost = held && !is_answer;
    if (is_answer && (held || (lost && !row->holds.some)))
        row->holds = (struct bool_option){true, held};
    bool refused = row->lost && heard.kind == HEARD_STOP;
    bool was_stale = row->stale;
    row->stale = false;
    if ((was_stale && heard.kind != HEARD_RETRY) || refused) {
        row->due = (struct f64_option){true, now};
        row->failures = 0;
        return;
    }
    bool open = row->open;
    row->open = false;
    struct f64_option wait = {};
    if (is_answer) {
        bool changed = heard.answer.first;
        struct u8_list_slice_option_pair_option answer = heard.answer.second;
        row->failures = 0;
        if (answer.some && tag_differs(answer.value.second, row->tag)) {
            struct u8_list body = answer.value.first;
            if (!row->body.some || !u8_list_equal(row->body.value, body))
                row->body = (struct u8_list_option){true, u8_list_clone(body)};
            row->tag = answer.value.second;
        }
        // The first answer to an open ask is news to the screen, not to the server.
        bool news = changed && !open;
        double wait_ms = news ? CHANGED_MS : UNCHANGED_MS;
        double threshold = news ? CHANGED_MS : HELD_MS;
        wait = (struct f64_option){true, out < threshold ? wait_ms : 0.0};
    } else if (heard.kind == HEARD_RETRY) {
        double doubled = RETRY_MS * (double)(1u << (row->failures < 5 ? row->failures : 5));
        row->failures++;
        row->tag = (struct slice_option){};
        if (row->failures > 1)
            row->body = (struct u8_list_option){};
        wait = (struct f64_option){true, fmin(doubled, RETRY_MAX_MS)};
    } else {
        row->body = (struct u8_list_option){};
        row->tag = (struct slice_option){};
    }
    row->due = wait.some ? (struct f64_option){true, now + wait.value} : (struct f64_option){};
}

// feeds.rs:237-247
void feeds_wrote(struct feeds *self, bool settled, bool (*active)(void *context, size_t), void *context,
                 double now) {
    // An ask made as a write starts would likely be out when it settles.
    double next = settled ? now : now + UNCHANGED_MS;
    EACH (row, self->rows) {
        if (active(context, row->resource))
            row->stale = row->stale || settled;
        else if (row->failures == 0 && row->due.some)
            row->due = (struct f64_option){true, next};
    }
}

// feeds.rs:251-260
bool feeds_set_hidden(struct feeds *self, bool hidden, bool (*active)(void *context, size_t), void *context,
                      double now) {
    if (self->rows.count == 0)
        return false;
    bool was = self->hidden;
    self->hidden = hidden;
    if (was == hidden)
        return false;
    struct hidden_wake w = {hidden, active, context};
    feeds_wake(self, wakes_when_shown, &w, now);
    return true;
}

// feeds.rs:264-267
bool feeds_set_focused(struct feeds *self, bool focused, double now) {
    bool was = self->focused;
    self->focused = focused;
    bool back = !was && focused;
    return back && feeds_wake(self, wakes_waiting, nullptr, now);
}

// feeds.rs:272-277
void feeds_answered(struct feeds *self, size_t resource, bool (*server)(void *context, size_t), void *context,
                    double now) {
    const struct feeds_feed *row = feed_of(self, resource);
    if (!row || row->open || row->failures > 0) {
        struct answered_wake w = {server, context};
        feeds_wake(self, wakes_waiting_on, &w, now);
    }
}

// feeds.rs:280-287
bool feeds_wake(struct feeds *self, bool (*which)(void *context, const struct feeds_feed *), void *context,
                double now) {
    bool woke = false;
    EACH (row, self->rows) {
        if (which(context, row)) {
            row->due = (struct f64_option){true, now};
            row->failures = 0;
            woke = true;
        }
    }
    return woke;
}
