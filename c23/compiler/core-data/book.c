// engine/core-data/src/book.rs
#include "core-data.h"

// Rust's `usize::saturating_sub`.
static size_t size_saturating_sub(size_t a, size_t b) {
    return a > b ? a - b : 0;
}

// `f64::total_cmp`: the order of the bits, with negative numbers reversed.
static int double_total_cmp(double a, double b) {
    int64_t x = (int64_t)double_bits(a), y = (int64_t)double_bits(b);
    x ^= (int64_t)((uint64_t)(x >> 63) >> 1);
    y ^= (int64_t)((uint64_t)(y >> 63) >> 1);
    return (x > y) - (x < y);
}

// The `min_by` order of a deadline: its time, then its kind and index.
static int due_pair_compare(const struct f64_due_pair *a, const struct f64_due_pair *b) {
    int order = double_total_cmp(a->first, b->first);
    return order ? order : due_compare(a->second, b->second);
}

static bool live_has_ticket(void *context, uint64_t ticket) {
    struct data *self = context;
    return u64_core_data_capability_core_data_target_pair_map_has(self->live, ticket);
}

// The owner's functions get the book; its `self` is the data.
// book.rs:303-305
static size_t owner_declaration(struct book *book, size_t index) {
    return data_declaration(book->self, index);
}

// book.rs:306-308
static size_t owner_rows(struct book *book) {
    struct data *data = book->self;
    return data->mutations.count;
}

// book.rs:309-315
static void owner_truncate(struct book *book, size_t rows) {
    struct data *data = book->self;
    size_t added = data->mutations.count - rows;
    struct size_u32_option_pair_list *extra = &data->observers.second.at[0];
    // Vec::truncate does nothing when the length is not smaller, so a wrapped count keeps the list whole.
    size_t keep = extra->count - added;
    if (keep < extra->count)
        extra->count = (uint32_t)keep;
    if (rows < data->mutations.count)
        data->mutations.count = (uint32_t)rows;
}

// book.rs:316-319
static struct size_slice_pair_list owner_entries(struct book *book) {
    struct data *data = book->self;
    return data->observers.first.at[0];
}

// book.rs:320-335
static void owner_update(struct book *book, size_t index, struct slice_option address, double now) {
    struct data *data = book->self;
    if (address.some) {
        struct size_slice_pair_list *entries = &data->observers.first.at[0];
        bool listed = false;
        EACH (entry, *entries)
            listed |= entry->first == index;
        if (mutation_needs_observer(&data->mutations.at[index]) && !listed)
            PUSH(entries, ((struct size_slice_pair){index, address.value}));
    } else {
        observers_remove(&data->observers, index);
        struct mutation row = REPLACE(&data->mutations.at[index], mutation_default());
        mutation_detach(&row);
        data_install_row(data, index, row, now);
    }
}

static const struct owner_links DATA_OWNERS = {
    .declaration = owner_declaration,
    .rows = owner_rows,
    .truncate = owner_truncate,
    .entries = owner_entries,
    .update = owner_update,
};

// Items::ptr_eq: two handles to the same shared memory.
static bool items_ptr_eq(struct plan_value_list a, struct plan_value_list b) {
    return a.at == b.at && a.count == b.count;
}

// book.rs:14-16
void observers_remove(struct observers *self, size_t index) {
    RETAIN(pair, &self->first.at[0], pair->first != index);
}

// book.rs:27-29
struct observers observers_default(void) {
    return (struct observers){};
}

// book.rs:43-55
struct mutation_effects mutation_effects_from_changes(struct mutation_changes changes) {
    struct mutation_effects out = {};
    out.flags = mutation_changes_flags(&changes);
    out.value = TAKE(&changes.value);
    // Preparation needs every occurrence after demand combines equal targets.
    out.refresh = size_list_clone(changes.refresh);
    out.prepared = (struct any){BOX(changes), ANY_MUTATION_CHANGES};
    return out;
}

// book.rs:79-84
bool core_data_asked_is_current(const struct core_data_asked *self, struct plan_value_list now,
                                size_t context) {
    if (self->closed || !self->answered.some)
        return false;
    struct plan_value_list ans = self->answered.value;
    return plan_value_list_equal(SUBLIST(ans, 0, size_saturating_sub(ans.count, context)),
                                 SUBLIST(now, 0, size_saturating_sub(now.count, context)));
}

// book.rs:85-92
bool core_data_asked_is_current_asked(const struct core_data_asked *self, size_t context) {
    if (self->closed || !self->asked.some || !self->answered.some)
        return false;
    // The same shared items are current even when they hold a NaN, which compares unequal.
    return items_ptr_eq(self->asked.value, self->answered.value)
           || core_data_asked_is_current(self, self->asked.value, context);
}

// book.rs:94-105
void core_data_asked_reuse(struct core_data_asked *self, struct plan_value_list args, size_t _context) {
    // Once owed, the read survives a change back to the original context.
    if (_context != 0) {
        size_t start = args.count - _context;
        self->reread |= self->asked.some
                        && !plan_value_list_equal(SUBLIST(self->asked.value, start, self->asked.value.count),
                                                  SUBLIST(args, start, args.count));
    }
    self->asked = (struct plan_value_list_option){true, args};
}

// book.rs:107-112
bool core_data_asked_owes_read(const struct core_data_asked *self) {
    return self->reread;
}

// book.rs:117-121
struct core_data_question_option resource_rows_follow_up(const struct resource_rows *self, size_t index) {
    const struct core_data_asked *held = &self->rows.at[index].held;
    if (!held->reread)
        return (struct core_data_question_option){};
    if (!held->asked.some)
        UNREACHABLE("pending read");
    return (struct core_data_question_option){
        true, {.kind = CORE_DATA_QUESTION_REREAD, .reread = held->asked.value}};
}

// book.rs:123-125
struct plan_value_ref_list resource_rows_stand_ins(const struct resource_rows *self) {
    struct plan_value_ref_list out = {};
    EACH (row, self->rows)
        PUSH(&out, &row->placeholder);
    return out;
}

// book.rs:296-346
struct resource_rows data_resources(struct data *self) {
    return (struct resource_rows){
        .rows = self->resources,
        .owners = &DATA_OWNERS,
        .project = projection_read,
        .since = self->since,
    };
}

// book.rs:348-350
struct size_list data_sampled_rows(struct data *self) {
    return self->viewport ? self->viewport->rows : (struct size_list){};
}

// book.rs:352-354
struct core_data_viewport_sample *data_viewport_sample_mut(struct data *self) {
    return self->viewport ? &self->viewport->sample : nullptr;
}

// book.rs:356-360
struct size_list data_surface_rows(struct data *self) {
    return self->terminal_surface ? self->terminal_surface->rows : (struct size_list){};
}

// book.rs:362-368
struct core_data_terminal_surface_sample_option data_replace_terminal_surface(
    struct data *self, struct core_data_terminal_surface_sample sample) {
    struct core_data_samples_core_data_terminal_surface_sample_callback *surf = self->terminal_surface;
    if (!surf)
        return (struct core_data_terminal_surface_sample_option){};
    if (core_data_terminal_surface_sample_equal(&surf->sample, &sample))
        return (struct core_data_terminal_surface_sample_option){};
    return (struct core_data_terminal_surface_sample_option){true, REPLACE(&surf->sample, sample)};
}

// book.rs:370-372
struct size_list data_host_fact_rows(struct data *self) {
    return self->host_facts ? self->host_facts->rows : (struct size_list){};
}

// book.rs:374-380
struct page_page_option data_replace_window_page(struct data *self, struct page_page_option page) {
    if (!self->host_facts)
        return (struct page_page_option){};
    return REPLACE(&self->host_facts->sample.window_page, page);
}

// book.rs:382-384
const struct host_facts *data_host_facts(struct data *self) {
    return self->host_facts ? &self->host_facts->sample : nullptr;
}

#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
// book.rs:388-393
void data_confirm_event(struct data *self, size_t index, struct core_data_capability cap) {
    struct core_data_asked *held = &self->resources.at[index].held;
    if (held->active.some && core_data_capability_equal(&held->active.value, &cap)) {
        // Items are shared in Rust: the answer is the same allocation, so `items_ptr_eq` still holds.
        if (held->asked.some)
            mark_shared(held->asked.value.at);
        held->answered = held->asked;
    }
}

// book.rs:398-405
void data_subscribed(struct data *self, size_t index) {
    struct core_data_asked *held = &self->resources.at[index].held;
    held->in_flight_http = (struct http_request_option){};
    held->reread = false;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
// book.rs:409-411
void data_connected(struct data *self, size_t index, uint64_t id) {
    self->resources.at[index].sample = (struct sample_kind){.kind = SAMPLE_KIND_SOCKET, .socket = id};
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
// book.rs:415-417
bool data_has_answer(struct data *self, size_t index) {
    return self->resources.at[index].held.answered.some;
}
#endif

// book.rs:420-422
void data_forget_answer(struct data *self, size_t index) {
    self->resources.at[index].held.answered = (struct plan_value_list_option){};
}

#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
// book.rs:425-428
struct slice_option data_replace_resolved_locale(struct data *self, struct slice tag) {
    if (!self->host_facts)
        return (struct slice_option){};
    return (struct slice_option){true, REPLACE(&self->host_facts->sample.resolved_locale, tag)};
}
#endif

// book.rs:430-449
struct host_facts_option data_replace_host_facts(struct data *self, struct host_facts facts) {
    struct core_data_samples_host_facts_callback *host = self->host_facts;
    if (!host)
        return (struct host_facts_option){};
    // Preferences have already selected resolvedLocale. Keep the latest list
    // for the next host update without refreshing resources for it alone.
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    if (!slice_list_equal(host->sample.preferred_languages, facts.preferred_languages)) {
        struct host_facts next = facts;
        struct slice_list before = TAKE(&host->sample.preferred_languages);
        struct slice_list after = TAKE(&next.preferred_languages);
        bool changed = !host_facts_equal(&host->sample, &next);
        host->sample.preferred_languages = before;
        next.preferred_languages = after;
        struct host_facts old = REPLACE(&host->sample, next);
        return changed ? (struct host_facts_option){true, old} : (struct host_facts_option){};
    }
#endif
    if (host_facts_equal(&host->sample, &facts))
        return (struct host_facts_option){};
    return (struct host_facts_option){true, REPLACE(&host->sample, facts)};
}

// book.rs:452-457
struct slice data_enable_accounts(struct data *self) {
    if (!self->account)
        self->account = BOX(account_state_fresh());
    return self->account->seal;
}

// book.rs:460-462
struct slice_option data_account_seal(struct data *self) {
    if (!self->account)
        return (struct slice_option){};
    return (struct slice_option){true, self->account->seal};
}

// book.rs:465-475
void data_note_account_answer(struct data *self, size_t resource, const struct plan_value *value) {
    if (self->account && resource < self->resources.count
        && self->resources.at[resource].sample.kind == SAMPLE_KIND_ACCOUNT)
        self->account->cached = (struct plan_value_option){true, plan_value_clone(value)};
}

// book.rs:478-480
uint64_t data_next_ticket(struct data *self) {
    return self->next;
}

// book.rs:484-486
void data_keep_answers_apart(struct data *self) {
    self->since = self->next;
}

// book.rs:489-491
bool data_heard(struct data *self) {
    return self->heard;
}

// book.rs:493-510
struct f64_due_pair_option data_due(struct data *self) {
    struct f64_due_pair_option mutation = {};
    struct u64_due_pair_option first = due_deadlines_first(&self->due);
    if (first.some)
        mutation = (struct f64_due_pair_option){true, {bits_double(first.value.first), first.value.second}};
    struct f64_due_pair_option poll =
        self->polls ? polls_samples_due(self->polls) : (struct f64_due_pair_option){};
    struct f64_due_pair_option feed = feeds_due(&self->feeds);
    struct f64_due_pair_option limit = timeouts_limits_due(&self->limits, live_has_ticket, self);
    struct f64_due_pair_option candidates[4] = {mutation, poll, feed, limit};
    struct f64_due_pair_option best = {};
    for (size_t i = 0; i < 4; i++)
        if (candidates[i].some && (!best.some || due_pair_compare(&candidates[i].value, &best.value) < 0))
            best = candidates[i];
    return best;
}

// book.rs:512-524
struct size_option data_step_poll(struct data *self, size_t index, const struct plan *plan, double now_ms,
                                  double nominal, bool live, double cutoff) {
    if (!self->polls)
        return (struct size_option){};
    return polls_samples_step(self->polls, index, plan, now_ms, nominal, live, cutoff);
}

// book.rs:526-530
void data_reschedule_poll(struct data *self, size_t index, double nominal, double done, double cutoff) {
    if (self->polls)
        polls_samples_reschedule_live(self->polls, index, nominal, done, cutoff);
}

// book.rs:534-536
struct core_data_work_option data_feed_work(struct data *self, const struct plan *plan, size_t index) {
    if (!self->resources.at[index].held.asked.some)
        return (struct core_data_work_option){};
    struct plan_value_list_core_data_work_pair_option reread =
        data_reread(self, plan, index, self->resources.at[index].held.asked.value);
    if (!reread.some)
        return (struct core_data_work_option){};
    return (struct core_data_work_option){true, reread.value.second};
}
