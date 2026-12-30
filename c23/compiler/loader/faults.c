// loader/src/faults.rs
#include "loader.h"

// The `{:?}` of the headers: `[("name", "value"), …]`.
static struct slice faults_headers_debug(struct slice_slice_pair_list headers) {
    struct builder b = {};
    put(&b, TEXT("["));
    for (uint32_t i = 0; i < headers.count; i++) {
        if (i)
            put(&b, TEXT(", "));
        put(&b, TEXT("("));
        put_text_debug(&b, headers.at[i].first);
        put(&b, TEXT(", "));
        put_text_debug(&b, headers.at[i].second);
        put(&b, TEXT(")"));
    }
    put(&b, TEXT("]"));
    return built(&b);
}

// faults.rs:57-76
bool faults_new(struct faults_row_list rows, struct faults *out, struct slice *error) {
    struct faults this = {};
    EACH (row, rows) {
        if (!row->prefix.length) {
            *error = TEXT("fault prefix is empty: supply a URL prefix");
            return false;
        }
        if (row->times.some && row->times.value == 0) {
            *error = TEXT("fault times is zero: supply a positive count");
            return false;
        }
        RETAIN(e, &this.rows,
               !slice_equal(e->row.prefix, row->prefix) || !slice_option_equal(e->row.method, row->method));
        PUSH(&this.rows, {.row = *row, .left = row->times, .hits = 0, .armed = true});
    }
    *out = this;
    return true;
}

// faults.rs:77-82
bool faults_parked(const struct faults *self, size_t row) {
    return self->rows.at[row].row.park;
}

// faults.rs:83-85
void faults_clock(struct faults *self, uint64_t now) {
    self->now = now;
}

// faults.rs:97-99
struct api_work_exchange_list faults_take_started(struct faults *self) {
    return TAKE(&self->started);
}

// faults.rs:100-102
struct exchange_list faults_take_aborted(struct faults *self) {
    return TAKE(&self->aborted);
}

// faults.rs:104-134
struct faults_settled faults_settle(struct faults *self, uint64_t now) {
    self->now = now;
    struct faults_settled result = {};
    struct faults_pending_list waiting = {};
    struct faults_pending_list pending = TAKE(&self->pending);
    EACH (p, pending) {
        struct api_reply_option failed = exchange_failure(&p->exchange);
        if (failed.some) {
            PUSH(&result.completed, {p->exchange, failed.value});
        } else if (!exchange_live(&p->exchange)) {
            continue;
        } else if (faults_parked(self, p->row)) {
            PUSH(&result.parked, {p->row, exchange_clone(&p->exchange)});
            PUSH(&waiting, *p);
        } else if (p->due <= now) {
            PUSH(&result.completed, {p->exchange, p->reply});
        } else {
            PUSH(&waiting, *p);
        }
    }
    self->pending = waiting;
    return result;
}

// faults.rs:148-150
void faults_forget(struct faults *self, const struct exchange *exchange) {
    RETAIN(p, &self->pending, !exchange_same(&p->exchange, exchange));
}

// faults.rs:153-192
void faults_start(struct faults *self, struct exchange exchange, const struct api_work_unit *request) {
    PUSH(&self->started, {
                             .capability = exchange_clone(&exchange),
                             .target = request->target,
                             .method = request->method,
                             .url = request->url,
                             .headers = slice_slice_pair_list_clone(request->headers),
                             .body = u8_list_clone(request->body),
                             .forced = request->forced,
                             .cacheable = request->cacheable,
                         });
    // The longest matching prefix wins; among equal prefixes the last row, as `max_by_key` picks.
    uint32_t selected = NONE;
    uint32_t selected_len = 0;
    for (uint32_t i = 0; i < self->rows.count; i++) {
        struct faults_entry *e = &self->rows.at[i];
        bool eligible = e->armed && !(e->left.some && e->left.value == 0)
                        && slice_starts(request->url, e->row.prefix)
                        && (!e->row.method.some || slice_equal(e->row.method.value, request->method));
        if (!eligible)
            continue;
        if (selected == NONE || e->row.prefix.length >= selected_len) {
            selected = i;
            selected_len = e->row.prefix.length;
        }
    }
    if (selected == NONE)
        return;
    struct faults_entry *e = &self->rows.at[selected];
    e->hits += 1;
    if (e->left.some)
        e->left.value -= 1;
    struct api_reply reply = {};
    switch (e->row.action.kind) {
    case FAULTS_ACTION_PASS:
        return;
    case FAULTS_ACTION_ANSWER:
        reply = api_reply_clone(&e->row.action.answer);
        break;
    case FAULTS_ACTION_UNREACHABLE:
        reply = (struct api_reply){
            .kind = API_REPLY_FAILED,
            .failed = {API_FAILURE_KIND_NETWORK,
                       format("unreachable server: {}; retry when reachable", request->url)},
        };
        break;
    case FAULTS_ACTION_DROPPED:
        reply = (struct api_reply){
            .kind = API_REPLY_FAILED,
            .failed = {API_FAILURE_KIND_NETWORK,
                       format("connection dropped after headers: status {}, headers {}; retry the exchange",
                              e->row.action.dropped.status,
                              faults_headers_debug(e->row.action.dropped.headers))},
        };
        break;
    }
    uint64_t due = self->now > UINT64_MAX - e->row.after ? UINT64_MAX : self->now + e->row.after;
    PUSH(&self->pending, {.exchange = exchange, .row = selected, .due = due, .reply = reply});
}

// faults.rs:193-197
void faults_abort(struct faults *self, const struct exchange *exchange) {
    faults_forget(self, exchange);
    RETAIN(w, &self->started, !exchange_same(&w->capability, exchange));
    PUSH(&self->aborted, exchange_clone(exchange));
}
