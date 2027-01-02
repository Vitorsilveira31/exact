// session/src/state.rs, state/{between,reads,selection}.rs
#include "session-state.h"
#include "session-state-internal.h"
#include "../core-engine/development-design.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-views.h"
#include "../core-engine/development-state.h"
#include "../core-engine/development-viewport.h"
#include "../core-engine/verify-engine-image-nodes.h"
#include "../model/verdict.h"
#include "../plan/plan.h"
#include "verify/replay_scene.inc"

// ---- Digests and checkpoints -----------------------------------------------------

static uint64_t fnv1a(uint64_t hash, struct slice bytes) {
    for (uint32_t i = 0; i < bytes.length; i++) {
        hash ^= (unsigned char)bytes.at[i];
        hash *= 0x0100000001b3ULL;
    }
    return hash;
}

uint64_t session_digest(uint64_t from, struct slice bytes) {
    return fnv1a(from == 0 ? 0xcbf29ce484222325ULL : from, bytes);
}

uint64_t session_digest_fmt(uint64_t from, struct slice text) {
    return fnv1a(session_digest(from, (struct slice){}), text);
}

struct slice session_checkpoint_string(uint64_t turns, uint64_t digest) {
    return format("{}.{:016x}", turns, digest);
}

static uint64_t entry_digest(const struct session_entry *entry, uint64_t prefix) {
    switch (entry->kind) {
    case SESSION_ENTRY_OPEN:
        return session_digest_fmt(prefix, format("Open({})", json_print(entry->detail)));
    case SESSION_ENTRY_EVENT:
        return session_digest_fmt(prefix, format("Event({})", json_print(entry->detail)));
    case SESSION_ENTRY_CLOCK:
        return session_digest_fmt(prefix, format("Clock({})", json_print(entry->detail)));
    case SESSION_ENTRY_DELIVER:
        return session_digest_fmt(prefix, format("Deliver({},{})", entry->ticket,
                                                 entry->has_reply ? TEXT("reply") : TEXT("none")));
    case SESSION_ENTRY_SECURE_INPUT:
        return session_digest_fmt(prefix, TEXT("SecureInput"));
    case SESSION_ENTRY_STREAM:
        return session_digest_fmt(prefix, TEXT("Stream"));
    case SESSION_ENTRY_EDIT:
        return session_digest_fmt(prefix, TEXT("Edit"));
    }
    return prefix;
}

static const struct json *between_op(const struct session_between *entry) {
    if (entry->kind != SESSION_BETWEEN_CALL && entry->kind != SESSION_BETWEEN_RESIZE)
        return nullptr;
    return &entry->op;
}

static bool op_is_studio(const struct json *op) {
    return op && op->kind == JSON_OBJECT && json_get(op, TEXT("studio")) != nullptr;
}

void session_state_step_between(uint64_t *count, uint64_t *digest, const struct session_between *entry) {
    const struct json *op = between_op(entry);
    if (!op)
        return;
    if (op_is_studio(op))
        (*count)++;
    *digest = session_digest_fmt(*digest,
                                  format("({},{})", entry->at_turn, json_print(*op)));
}

// ---- Ordered ticket and held sets -------------------------------------------------

static uint32_t ticket_lower_bound(const struct u64_list *list, uint64_t ticket) {
    uint32_t low = 0, high = list->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (list->at[mid] < ticket)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

static bool ticket_has(const struct u64_list *list, uint64_t ticket) {
    uint32_t at = ticket_lower_bound(list, ticket);
    return at < list->count && list->at[at] == ticket;
}

static bool ticket_add(struct u64_list *list, uint64_t ticket) {
    uint32_t at = ticket_lower_bound(list, ticket);
    if (at < list->count && list->at[at] == ticket)
        return false;
    if (list->count >= list->room)
        list_grow((void **)&list->at, &list->room, list->count, 1, sizeof *list->at);
    memmove(list->at + at + 1, list->at + at, (list->count - at) * sizeof *list->at);
    list->at[at] = ticket;
    list->count++;
    return true;
}

bool session_state_ticket_remove(struct u64_list *list, uint64_t ticket) {
    uint32_t at = ticket_lower_bound(list, ticket);
    if (at >= list->count || list->at[at] != ticket)
        return false;
    memmove(list->at + at, list->at + at + 1, (list->count - at - 1) * sizeof *list->at);
    list->count--;
    return true;
}

static uint32_t book_lower_bound(const struct session_book_list *list, uint64_t ticket) {
    uint32_t low = 0, high = list->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (list->at[mid].info.ticket < ticket)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

struct session_book_entry *session_state_book_find(struct session_state *state, uint64_t ticket) {
    uint32_t at = book_lower_bound(&state->held, ticket);
    if (at < state->held.count && state->held.at[at].info.ticket == ticket)
        return &state->held.at[at];
    return nullptr;
}

static void book_insert(struct session_state *state, struct data_capability capability,
                        struct capability_info info, struct session_seen seen) {
    uint32_t at = book_lower_bound(&state->held, info.ticket);
    if (at < state->held.count && state->held.at[at].info.ticket == info.ticket) {
        state->held.at[at] = (struct session_book_entry){capability, info, seen};
        return;
    }
    if (state->held.count >= state->held.room)
        list_grow((void **)&state->held.at, &state->held.room, state->held.count, 1,
                  sizeof *state->held.at);
    memmove(state->held.at + at + 1, state->held.at + at,
            (state->held.count - at) * sizeof *state->held.at);
    state->held.at[at] = (struct session_book_entry){capability, info, seen};
    state->held.count++;
}

// ---- Selection history (session/src/state/selection.rs) ---------------------------

struct session_selection_edit *session_state_selection_push(struct session_state *state,
                                                     uint64_t after_turn, uint64_t after_cursor,
                                                     bool has_mount, struct session_identity mount) {
    struct session_selection_edit edit = {.after_turn = after_turn, .after_cursor = after_cursor,
                                          .has_mount = has_mount, .mount = mount};
    uint64_t prior = state->selection.count ? state->selection.at[state->selection.count - 1].digest : 0;
    struct builder text = {};
    put_format(&text, "{} {} ", after_turn, after_cursor);
    put(&text, mount.place.file);
    put_format(&text, ":{}:{}-{}", (uint64_t)mount.has_use, mount.use_id, mount.revision);
    for (uint32_t i = 0; i < mount.keys.count; i++)
        put_format(&text, "/{}", mount.keys.at[i]);
    edit.digest = session_digest_fmt(prior, built(&text));
    EACH (id, edit.outer)
        edit.digest = session_digest(edit.digest, (struct slice){(const char *)id, 4});
    if (edit.caller_graph.length)
        edit.digest = session_digest(edit.digest, edit.caller_graph);
    PUSH(&state->selection, edit);
    return &state->selection.at[state->selection.count - 1];
}

uint64_t session_state_selection_before(const struct session_state *state, uint64_t n, uint64_t cursor) {
    uint32_t low = 0, high = state->selection.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        const struct session_selection_edit *edit = &state->selection.at[mid];
        bool less = edit->after_turn < n
                    || (edit->after_turn == n && edit->after_cursor < cursor);
        if (less)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

uint64_t session_state_selection_after(const struct session_state *state, uint64_t n, uint64_t cursor) {
    uint32_t low = 0, high = state->selection.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        const struct session_selection_edit *edit = &state->selection.at[mid];
        bool at_or_before = edit->after_turn < n
                            || (edit->after_turn == n && edit->after_cursor <= cursor);
        if (at_or_before)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

bool session_state_selection_includes(const struct session_state *state, uint64_t n, uint64_t cursor,
                               uint64_t count) {
    return count >= session_state_selection_before(state, n, cursor) && count <= session_state_selection_after(state, n, cursor);
}

uint64_t session_state_selection_digest(const struct session_state *state, uint64_t digest, uint64_t count) {
    if (!count)
        return digest;
    uint32_t index = (uint32_t)(count - 1);
    if (index >= state->selection.count)
        return digest;
    return session_digest(digest, (struct slice){(const char *)&state->selection.at[index].digest, 8});
}

// ---- State ------------------------------------------------------------------------

uint64_t session_state_turns(const struct session_state *state) {
    return (uint64_t)state->journal.count;
}

void session_state_checkpoint_parts(struct session_state *state, uint64_t n, uint64_t cursor,
                             uint64_t *count, uint64_t *digest) {
    const struct session_digest *base = &state->digests.at[n];
    uint64_t start = 0;
    if (state->between_cache_valid && state->between_cache_turn == n
        && state->between_cache_cursor <= cursor) {
        start = state->between_cache_cursor;
        *count = state->between_cache_count;
        *digest = state->between_cache_digest;
    } else {
        *count = base->moved;
        *digest = base->digest;
    }
    for (uint64_t i = start; i < cursor; i++)
        session_state_step_between(count, digest, &state->between.at[i]);
    if (n == state->journal.count && cursor == state->between.count) {
        state->between_cache_valid = true;
        state->between_cache_turn = n;
        state->between_cache_cursor = cursor;
        state->between_cache_count = *count;
        state->between_cache_digest = *digest;
    }
}

struct slice session_state_checkpoint(struct session_state *state) {
    uint64_t count = 0, digest = 0;
    session_state_checkpoint_parts(state, state->journal.count, state->between.count, &count, &digest);
    uint64_t selected = state->selection.count;
    return session_checkpoint_string(count + selected, session_state_selection_digest(state, digest, selected));
}

void session_state_checkpoint_now(struct session_state *state, struct slice *out) {
    *out = session_state_checkpoint(state);
}

struct session_state *session_state_new(struct core_engine_core_engine *engine,
                                        const struct session_engine_factory *factory,
                                        struct slice app, struct slice name, struct slice dir) {
    struct session_state *state = NEW(struct session_state);
    state->engine = engine;
    state->factory = factory;
    state->app = app;
    state->name = name;
    state->dir = dir;
    PUSH(&state->digests, ((struct session_digest){0, session_digest(0, (struct slice){})}));
    return state;
}

static void journal_call_at(struct session_state *state, struct json op) {
    bool edit = false;
    if (op.kind == JSON_OBJECT) {
        if (json_get(&op, TEXT("set_style")))
            edit = true;
        else {
            const struct json *sync = json_get(&op, TEXT("sync"));
            if (sync && sync->kind == JSON_OBJECT && json_get(sync, TEXT("SetToken")))
                edit = true;
        }
    }
    struct slice edit_id = {};
    if (edit) {
        state->edit_serial++;
        edit_id = format("engine-{}", state->edit_serial);
    }
    PUSH(&state->between, ((struct session_between){
                              .at_turn = state->journal.count,
                              .kind = SESSION_BETWEEN_CALL,
                              .op = op,
                              .has_edit = edit,
                              .edit = edit_id,
                          }));
}

static void journal_call(struct session_state *state, const struct json *op) {
    journal_call_at(state, json_clone(*op));
}

static void books_take(struct session_state *state) {
    struct api_work_data_capability_list work =
        core_engine_core_engine_take_work(state->engine);
    EACH (item, work) {
        struct capability_info info = core_engine_core_engine_info(&item->capability);
        struct session_seen seen = {
            .capability = info,
            .target = item->target,
            .method = item->method,
            .url = item->url,
            .headers = item->headers,
            .body = item->body,
            .forced = item->forced,
            .cacheable = item->cacheable,
        };
        PUSH(&state->work, seen);
        book_insert(state, item->capability, info, seen);
        ticket_add(&state->outstanding, info.ticket);
    }
    struct api_call_data_capability_list calls =
        core_engine_core_engine_take_calls(state->engine);
    EACH (call, calls) {
        struct capability_info info = core_engine_core_engine_info(&call->capability);
        struct session_seen seen = {
            .capability = info,
            .target = call->target,
            .method = TEXT("call"),
            .url = call->source,
            .headers = {},
            .body = call->args,
            .forced = false,
            .cacheable = false,
        };
        book_insert(state, call->capability, info, seen);
        ticket_add(&state->outstanding, info.ticket);
        ticket_add(&state->asked, info.ticket);
    }
    struct u64_list cancelled = core_engine_core_engine_take_cancelled(state->engine);
    EACH (ticket, cancelled) {
        session_state_ticket_remove(&state->withheld_calls, *ticket);
        if (session_state_ticket_remove(&state->outstanding, *ticket))
            ticket_add(&state->retired, *ticket);
        PUSH(&state->cancelled, *ticket);
    }
}

static const struct development_detail *turn_detail(struct core_engine_core_engine *engine,
                                                    uint64_t index) {
#if EXACT_ENGINE_DEVELOPMENT
    if (engine->inspect.dev)
        return u64_development_detail_map_get(engine->inspect.dev->details, index);
#endif
    (void)engine;
    (void)index;
    return nullptr;
}

static void absorb(struct session_state *state, bool has_admitted, uint64_t admitted_ticket,
                   struct api_reply admitted_reply) {
    books_take(state);
    uint64_t from = state->journal.count;
    struct api_turn_list turns = core_engine_core_engine_turns(state->engine, from);
    for (uint32_t i = 0; i < turns.count; i++) {
        const struct api_turn *turn = &turns.at[i];
        bool refused = turn->verdict == VERDICT_COMMIT_REFUSED;
        bool unchanged = refused && turn->cause.kind == API_CAUSE_EVENT
                         && turn->cause.event.kind != API_EVENT_CLOCK;
        struct session_entry entry = {};
        switch (turn->cause.kind) {
        case API_CAUSE_OPEN:
            entry.kind = SESSION_ENTRY_OPEN;
            entry.detail = json_text(turn->cause.open);
            entry.open_url = turn->cause.open;
            break;
        case API_CAUSE_EVENT: {
            const struct development_detail *detail = turn_detail(state->engine, turn->index);
            if (detail && detail->secure_input) {
                entry.kind = SESSION_ENTRY_SECURE_INPUT;
            } else {
                entry.kind = SESSION_ENTRY_EVENT;
                entry.detail = session_json_event(&turn->cause.event);
                entry.has_replay_event = true;
                entry.replay_event = turn->cause.event;
                if (turn->cause.event.kind == API_EVENT_SCROLL)
                    entry.position = turn->cause.event.scroll.position;
            }
            break;
        }
        case API_CAUSE_CLOCK_FIRED:
            entry.kind = SESSION_ENTRY_CLOCK;
            entry.detail = session_json_cause(&turn->cause);
            if (turn->cause.clock_fired) {
                entry.has_clock = true;
                entry.clock = *turn->cause.clock_fired;
            }
            if (state->has_pending_clock) {
                entry.has_replay_event = true;
                entry.replay_event = state->pending_clock;
            }
            break;
        case API_CAUSE_DELIVER:
            entry.kind = SESSION_ENTRY_DELIVER;
            entry.ticket = turn->cause.deliver;
            if (has_admitted && admitted_ticket == turn->cause.deliver) {
                entry.has_reply = true;
                entry.reply = admitted_reply;
            }
            break;
        case API_CAUSE_EDIT:
            entry.kind = SESSION_ENTRY_EDIT;
            entry.detail = json_text(turn->cause.edit);
            break;
        }
        const struct session_digest base = state->digests.at[state->journal.count];
        struct session_digest next = base;
        if (!unchanged) {
            next.moved = base.moved + 1;
            next.digest = entry_digest(&entry, base.digest);
        }
        PUSH(&state->digests, next);
        PUSH(&state->journal, entry);
    }
    state->has_pending_clock = false;
}

void session_state_absorb(struct session_state *state, bool has_admitted, uint64_t admitted_ticket,
                          struct api_reply admitted_reply) {
    absorb(state, has_admitted, admitted_ticket, admitted_reply);
}

// ---- Views -------------------------------------------------------------------------

static bool screen_texts(struct session_state *state, struct slice_list *out, struct slice *error) {
    struct snapshot_snapshot scene = {};
    if (!dev_read_scene(state->engine, &scene, error))
        return false;
    struct u32_list order = snapshot_snapshot_reading_order(&scene);
    EACH (node, order) {
        const struct scene_text_slice_pair *row =
            u64_scene_text_slice_pair_map_get(scene_text_of(&scene.sides), *node);
        if (row)
            PUSH(out, row->second);
    }
    return true;
}

static struct json progress_json(struct session_state *state) {
    struct json position = json_null();
    if (state->journal.count) {
        const struct session_entry *last = &state->journal.at[state->journal.count - 1];
        if (last->kind == SESSION_ENTRY_EVENT && last->position.some)
            position = OBJECT({TEXT("offset"), json_f64(last->position.value.offset)},
                              {TEXT("maximum"), json_f64(last->position.value.maximum)});
    }
    return OBJECT({TEXT("next_turn"), json_u64(core_engine_core_engine_next_turn_index(state->engine))},
                  {TEXT("now_ms"), json_f64(core_engine_core_engine_now_ms(state->engine))},
                  {TEXT("position"), position});
}

static struct json seen_list_json(const struct session_seen_list *list) {
    struct json_list out = {};
    EACH (seen, *list)
        PUSH(&out, session_json_work(*seen));
    return json_array(out);
}

static struct session_seen_list outstanding_seen(struct session_state *state) {
    struct session_seen_list out = {};
    EACH (ticket, state->outstanding) {
        struct session_book_entry *entry = session_state_book_find(state, *ticket);
        if (entry && (!session_state_book_is_call(entry) || ticket_has(&state->withheld_calls, *ticket)))
            PUSH(&out, entry->seen);
    }
    return out;
}

static struct json args_json(struct u8_list bytes) {
    struct builder out = {};
    struct plan_value value = {};
    struct plan_error error = {};
    if (plan_value_from_bytes(bytes, &value, &error))
        value_untyped_json(&value, &out);
    else
        put_format(&out, "(not a value: {})", plan_error_text(&error));
    return json_text(built(&out));
}

static struct json calls_json(struct session_state *state) {
    bool any = false;
    EACH (entry, state->held)
        any |= session_state_book_is_call(entry);
    struct json_list called = {};
    if (!any)
        return json_array(called);
    struct api_turn_list turns = core_engine_core_engine_turns(state->engine, 0);
    EACH (entry, state->held) {
        if (!session_state_book_is_call(entry))
            continue;
        uint64_t ticket = entry->info.ticket;
        bool found = false;
        struct session_entry *delivered = nullptr;
        for (uint32_t i = 0; i < state->journal.count; i++) {
            struct session_entry *candidate = &state->journal.at[i];
            if (candidate->kind == SESSION_ENTRY_DELIVER && candidate->has_reply
                && candidate->ticket == ticket) {
                found = true;
                delivered = candidate;
                break;
            }
        }
        const struct api_turn *turn = nullptr;
        if (delivered) {
            uint32_t index = (uint32_t)(delivered - state->journal.at);
            if (index < turns.count)
                turn = &turns.at[index];
        }
        struct slice settled = {};
        if (ticket_has(&state->outstanding, ticket))
            settled = TEXT("outstanding");
        else if (!found)
            settled = TEXT("cancelled");
        else if (turn && turn->verdict != VERDICT_ACCEPTED) {
            const struct development_detail *detail = turn_detail(state->engine, turn->index);
            struct slice cause = detail && detail->refusal.some ? detail->refusal.value
                                                                : verdict_fix(turn->verdict);
            settled = format("refused: {}", cause);
        } else if (delivered->reply.kind == API_REPLY_CALLED && !delivered->reply.called.ok) {
            settled = format("failed: {}", delivered->reply.called.error.message);
        } else {
            settled = TEXT("answered");
        }
        PUSH(&called, OBJECT({TEXT("ticket"), json_u64(ticket)},
                             {TEXT("target"), json_text(entry->seen.target)},
                             {TEXT("source"), json_text(entry->seen.url)},
                             {TEXT("args"), args_json(entry->seen.body)},
                             {TEXT("settled"), json_text(settled)}));
    }
    return json_array(called);
}

// ---- Transitions -------------------------------------------------------------------

void session_state_refuse(struct session_refused *refused, struct slice code, struct slice message) {
    refused->refused = true;
    refused->code = code;
    refused->message = message;
}

static bool answer_verdict(struct json *answer, enum verdict verdict) {
    *answer = OBJECT({TEXT("verdict"), session_json_verdict(verdict)});
    return true;
}

static bool answer_work(struct session_state *state, struct json *answer) {
    struct session_seen_list work = state->work;
    state->work = (struct session_seen_list){};
    if (state->factory && state->factory->replay_calls) {
        EACH (ticket, state->asked) {
            struct session_book_entry *entry = session_state_book_find(state, *ticket);
            if (entry && ticket_has(&state->outstanding, *ticket))
                PUSH(&work, entry->seen);
        }
        state->asked.count = 0;
    }
    *answer = OBJECT({TEXT("work"), seen_list_json(&work)});
    return true;
}

static bool answer_screen(struct session_state *state, struct json *answer) {
    struct slice_list texts = {};
    struct slice error = {};
    if (screen_texts(state, &texts, &error)) {
        *answer = OBJECT({TEXT("screen"), OBJECT({TEXT("Ok"), json_texts(texts)})});
    } else {
        *answer = OBJECT({TEXT("screen"), OBJECT({TEXT("Err"), json_text(error)})});
    }
    return true;
}

static bool same_kind(struct protocol_kind first, struct protocol_kind second) {
    if (first.kind != second.kind)
        return false;
    return first.kind != PROTOCOL_KIND_DURABLE || first.durable == second.durable;
}

static bool same_holder(const struct capability_info *claimed, const struct capability_info *held) {
    return claimed->session == held->session && claimed->owner == held->owner
           && same_kind(claimed->kind, held->kind);
}

static bool authorize(struct session_state *state, const struct capability_info *claimed,
                      struct session_book_entry **out) {
    struct session_book_entry *book = session_state_book_find(state, claimed->ticket);
    if (book && same_holder(claimed, &book->info)) {
        if (claimed->generation == book->info.generation) {
            *out = book;
            return true;
        }
        return false;
    }
    *out = book;
    return false;
}

static enum verdict authorize_verdict(struct session_state *state,
                                       const struct capability_info *claimed) {
    struct session_book_entry *book = session_state_book_find(state, claimed->ticket);
    if (!book)
        return VERDICT_UNKNOWN_CAPABILITY;
    if (!same_holder(claimed, &book->info))
        return claimed->session != book->info.session   ? VERDICT_WRONG_SESSION
               : claimed->owner != book->info.owner     ? VERDICT_OWNER_GONE
                                                        : VERDICT_UNKNOWN_CAPABILITY;
    if (claimed->generation != book->info.generation)
        return VERDICT_STALE_GENERATION;
    return VERDICT_ACCEPTED;
}

static enum verdict land(struct session_state *state, struct session_book_entry *book,
                         struct api_reply reply) {
    struct data_capability capability = book->capability;
    uint64_t ticket = book->info.ticket;
    enum verdict door = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_check_reply_admitted(state->engine, &capability, &door)) {
        if (core_engine_core_engine_next_turn_index(state->engine) > session_state_turns(state))
            absorb(state, false, 0, (struct api_reply){});
        return door;
    }
    struct api_reply saved = reply;
    enum verdict verdict = core_engine_core_engine_deliver(state->engine, &capability, reply);
    session_state_ticket_remove(&state->outstanding, ticket);
    session_state_ticket_remove(&state->withheld_calls, ticket);
    absorb(state, true, ticket, saved);
    return verdict;
}

static enum verdict state_answer(struct session_state *state, struct capability_info capability,
                                 struct api_reply reply) {
    struct session_book_entry *book = nullptr;
    if (authorize(state, &capability, &book))
        return land(state, book, reply);
    return authorize_verdict(state, &capability);
}

static bool answer_delivery(struct session_state *state, const struct json *body, bool report,
                            struct json *answer) {
    if (!body || body->kind != JSON_OBJECT) {
        session_state_refuse(&(struct session_refused){}, TEXT("malformed"), TEXT("invalid answer"));
        return false;
    }
    struct capability_info capability = {};
    struct api_reply reply = {};
    struct slice error = {};
    if (!session_json_capability_read(json_get(body, TEXT("capability")), &capability, &error)) {
        *answer = OBJECT({TEXT("verdict"), json_text(TEXT("UnknownCapability"))});
        return true;
    }
    if (!session_json_reply_read(json_get(body, TEXT("reply")), &reply, &error)) {
        *answer = OBJECT({TEXT("verdict"), json_text(TEXT("UnknownCapability"))});
        return true;
    }
    uint64_t before = session_state_turns(state);
    enum verdict verdict = state_answer(state, capability, reply);
    if (!report) {
        return answer_verdict(answer, verdict);
    }
    struct json out = json_object();
    json_set(&out, TEXT("verdict"), session_json_verdict(verdict));
    if (verdict == VERDICT_COMMIT_REFUSED || verdict == VERDICT_REPLY_REFUSED) {
        struct api_turn_list turns = core_engine_core_engine_turns(state->engine, before);
        EACH (turn, turns) {
            if (turn->cause.kind != API_CAUSE_DELIVER || turn->cause.deliver != capability.ticket)
                continue;
            const struct development_detail *detail = turn_detail(state->engine, turn->index);
            if (detail && detail->refusal.some)
                json_set(&out, TEXT("refusal"), json_text(detail->refusal.value));
            break;
        }
    }
    *answer = OBJECT({TEXT("delivery_report"), out});
    return true;
}

static bool effects_answer(struct session_state *state, const struct json *body, struct json *answer) {
    uint64_t from = 0;
    bool has_reply = false;
    uint64_t reply_ticket = 0;
    if (body && body->kind == JSON_OBJECT) {
        const struct json *from_value = json_get(body, TEXT("from"));
        if (from_value) {
            if (from_value->kind == JSON_UNSIGNED)
                from = from_value->whole;
            else if (from_value->kind == JSON_SIGNED && from_value->negative >= 0)
                from = (uint64_t)from_value->negative;
        }
        const struct json *reply = json_get(body, TEXT("reply"));
        if (reply && reply->kind != JSON_NULL) {
            if (reply->kind == JSON_UNSIGNED) {
                has_reply = true;
                reply_ticket = reply->whole;
            } else if (reply->kind == JSON_SIGNED && reply->negative >= 0) {
                has_reply = true;
                reply_ticket = (uint64_t)reply->negative;
            }
        }
    }
    struct u64_list tickets = {}, cancelled = {};
    struct slice url = core_engine_core_engine_url(state->engine);
    struct api_turn_list turns = core_engine_core_engine_turns(state->engine, from);
    EACH (turn, turns) {
        bool delivered = turn->cause.kind == API_CAUSE_DELIVER && has_reply
                         && turn->cause.deliver == reply_ticket
                         && verdict_delivered(turn->verdict);
        if (turn->verdict != VERDICT_ACCEPTED && !delivered) {
            const struct development_detail *detail = turn_detail(state->engine, turn->index);
            struct slice refusal = {};
            if (detail && detail->refusal.some)
                refusal = detail->refusal.value;
            struct json commit = session_json_commit(turn->verdict, refusal);
            struct json triple =
                JSON_LIST(json_u64(turn->index), session_json_verdict(turn->verdict), commit);
            *answer = OBJECT({TEXT("effects"), OBJECT({TEXT("Err"), triple})});
            return true;
        }
        EACH (ticket, turn->released)
            ticket_add(&tickets, *ticket);
        EACH (ticket, turn->cancelled)
            PUSH(&cancelled, *ticket);
        url = turn->url;
    }
    struct session_seen_list released = {};
    EACH (ticket, tickets) {
        if (!ticket_has(&state->outstanding, *ticket))
            continue;
        struct session_book_entry *entry = session_state_book_find(state, *ticket);
        if (entry && !session_state_book_is_call(entry))
            PUSH(&released, entry->seen);
    }
    struct json_list cancelled_json = {};
    EACH (ticket, cancelled)
        PUSH(&cancelled_json, json_u64(*ticket));
    struct json ok = OBJECT({TEXT("progress"), progress_json(state)},
                            {TEXT("url"), json_text(url)},
                            {TEXT("released"), seen_list_json(&released)},
                            {TEXT("cancelled"), json_array(cancelled_json)});
    *answer = OBJECT({TEXT("effects"), OBJECT({TEXT("Ok"), ok})});
    return true;
}

static bool show_answer(struct session_state *state, const struct json *body, struct json *answer) {
    struct slice_list texts = {};
    bool has_target = body && body->kind == JSON_STRING;
    if (!has_target) {
        struct slice error = {};
        if (!screen_texts(state, &texts, &error)) {
            *answer = OBJECT({TEXT("shown"), OBJECT({TEXT("Err"), json_text(error)})});
            return true;
        }
    } else {
        struct api_question find = {.kind = API_QUESTION_FIND,
                                    .find = {.test_id = body->string}};
        struct answered found = {};
        enum verdict error = VERDICT_ACCEPTED;
        bool target_found = core_engine_core_engine_sync(state->engine, find, &found, &error)
                            && found.kind == ANSWERED_NODE && found.node.some;
        bool ok = true;
        struct slice err_message = {};
        if (target_found) {
            struct api_question read = {.kind = API_QUESTION_TEXT,
                                        .text = {.node = found.node.value}};
            struct answered read_answer = {};
            enum verdict read_error = VERDICT_ACCEPTED;
            if (core_engine_core_engine_sync(state->engine, read, &read_answer, &read_error)
                && read_answer.kind == ANSWERED_TEXTS) {
                texts = read_answer.texts;
            } else {
                ok = false;
                err_message = format("the node did not answer its texts: {:?}",
                                     session_verdict_name(read_error));
            }
        }
        absorb(state, false, 0, (struct api_reply){});
        if (!ok) {
            *answer = OBJECT({TEXT("shown"), OBJECT({TEXT("Err"), json_text(err_message)})});
            return true;
        }
        if (!target_found) {
            *answer = OBJECT({TEXT("shown"), OBJECT({TEXT("Ok"), json_null()})});
            return true;
        }
    }
    struct slice error = {};
    struct json selection = {};
    bool selected = session_state_select_query(state, &(struct json){.kind = JSON_STRING,
                                                       .string = TEXT("current")},
                                 &selection, &error);
    if (!selected) {
        *answer = OBJECT({TEXT("shown"), OBJECT({TEXT("Err"), json_text(error)})});
        return true;
    }
    *answer = OBJECT({TEXT("shown"),
                      OBJECT({TEXT("Ok"), JSON_LIST(json_texts(texts), selection)})});
    return true;
}

static bool resize_answer(struct session_state *state, const struct json *body,
                          struct json *answer) {
    struct api_viewport viewport = {};
    struct slice error = {};
    if (!session_json_viewport_read(body, &viewport, &error)) {
        *answer = OBJECT({TEXT("verdict"), json_text(TEXT("AppRefused"))});
        return true;
    }
    enum verdict verdict = core_engine_core_engine_resize(state->engine, viewport);
    if (verdict == VERDICT_IDLE)
        verdict = VERDICT_ACCEPTED;
    absorb(state, false, 0, (struct api_reply){});
    if (verdict == VERDICT_ACCEPTED) {
        struct session_between entry = {.at_turn = state->journal.count,
                                        .kind = SESSION_BETWEEN_RESIZE};
        entry.op = json_object();
        json_set(&entry.op, TEXT("resize"),
                 OBJECT({TEXT("width"), json_f64(viewport.width)},
                        {TEXT("height"), json_f64(viewport.height)},
                        {TEXT("font"), json_f64(viewport.font)}));
        PUSH(&state->between, entry);
    }
    answer_verdict(answer, verdict);
    return true;
}

static bool open_answer(struct session_state *state, const struct json *body, struct json *answer) {
    if (!body || body->kind != JSON_STRING) {
        *answer = OBJECT({TEXT("opened"), OBJECT({TEXT("Ok"), json_text(TEXT(""))})});
        return true;
    }
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (core_engine_core_engine_open(state->engine, body->string, &opened, &refusal)) {
        *answer = OBJECT({TEXT("opened"), OBJECT({TEXT("Ok"), json_text(opened)})});
    } else {
        const char *reason = "Table";
        switch (refusal.reason) {
        case REASON_TABLE: reason = "Table"; break;
        case REASON_SYNTAX: reason = "Syntax"; break;
        case REASON_ESCAPE: reason = "Escape"; break;
        case REASON_UTF8: reason = "Utf8"; break;
        case REASON_UNKNOWN_ROUTE: reason = "UnknownRoute"; break;
        case REASON_UNKNOWN_PARAMETER: reason = "UnknownParameter"; break;
        case REASON_DUPLICATE: reason = "Duplicate"; break;
        case REASON_MISSING: reason = "Missing"; break;
        case REASON_TYPE: reason = "Type"; break;
        case REASON_PLACEMENT: reason = "Placement"; break;
        case REASON_LIMIT: reason = "Limit"; break;
        }
        *answer = OBJECT({TEXT("opened"),
                          OBJECT({TEXT("Err"),
                                  OBJECT({TEXT("reason"), json_text(slice_of(reason))},
                                         {TEXT("detail"), json_text(refusal.detail)},
                                         {TEXT("fix"), json_text(refusal.fix)})})});
    }
    return true;
}

static bool take_revision_answer(struct session_state *state, struct json *answer) {
    struct scene_revision_option revision = {};
    struct slice error = {};
    if (!core_engine_core_engine_take_revision(state->engine, &revision, &error)) {
        *answer = OBJECT({TEXT("revision"),
                          OBJECT({TEXT("Err"), json_text(error.length ? error
                                                                    : TEXT("the engine refused the revision"))})});
        return true;
    }
    if (!revision.some) {
        *answer = OBJECT({TEXT("revision"), OBJECT({TEXT("Ok"), json_null()})});
        return true;
    }
    state->seen_engine = revision.value.header.revision;
    *answer = OBJECT({TEXT("revision"),
                      OBJECT({TEXT("Ok"), replay_scene_revision(&revision.value)})});
    return true;
}

static bool handle_sync(struct session_state *state, const struct json *body, struct json *answer) {
    struct api_question question = {};
    struct slice error = {};
    if (!session_json_question_read(body, &question, &error)) {
        answer_verdict(answer, VERDICT_APP_REFUSED);
        return true;
    }
    struct answered answered = {};
    enum verdict verdict = VERDICT_ACCEPTED;
    if (core_engine_core_engine_sync(state->engine, question, &answered, &verdict))
        *answer = OBJECT({TEXT("answered"), session_json_answered(&answered)});
    else
        answer_verdict(answer, verdict);
    return true;
}

static struct slice session_record_call_failure(const struct api_call_failure *failure) {
    struct slice kind = TEXT("Unavailable");
    switch (failure->kind) {
    case API_CALL_FAILURE_KIND_UNKNOWN_SOURCE: kind = TEXT("UnknownSource"); break;
    case API_CALL_FAILURE_KIND_BAD_ARGUMENTS: kind = TEXT("BadArguments"); break;
    case API_CALL_FAILURE_KIND_UNAVAILABLE: kind = TEXT("Unavailable"); break;
    }
    return format("failed {} {:?}", kind, failure->message);
}

static struct slice session_record_reply(const struct session_entry *entry) {
    if (!entry->has_reply)
        return TEXT("reply absent");
    const struct api_reply *reply = &entry->reply;
    switch (reply->kind) {
    case API_REPLY_RESPONSE:
        return format("response {}", (uint64_t)reply->response.status);
    case API_REPLY_FAILED: {
        struct slice kind = TEXT("Network");
        switch (reply->failed.kind) {
        case API_FAILURE_KIND_NETWORK: kind = TEXT("Network"); break;
        case API_FAILURE_KIND_TIMEOUT: kind = TEXT("Timeout"); break;
        case API_FAILURE_KIND_REFUSED: kind = TEXT("Refused"); break;
        case API_FAILURE_KIND_STATUS: kind = TEXT("Status"); break;
        case API_FAILURE_KIND_DECODE: kind = TEXT("Decode"); break;
        }
        return format("failed {} {:?}", kind, reply->failed.message);
    }
    case API_REPLY_CALLED:
        return reply->called.ok ? TEXT("called")
                                : session_record_call_failure(&reply->called.error);
    default:
        return TEXT("reply absent");
    }
}

static struct json session_record_clock(const struct api_event *event) {
    struct f64_option by_ms = event->clock.by_ms;
    return OBJECT({TEXT("clock"),
                   OBJECT({TEXT("by_ms"), by_ms.some ? json_text(format("{}", by_ms.value))
                                                     : json_null()})});
}

static struct slice session_record_target(const struct session_state *state, uint64_t index,
                                          uint32_t node) {
    const struct development_detail *detail = turn_detail(state->engine, index);
    return detail && detail->target.some ? detail->target.value
                                         : format("node {}", (uint64_t)node);
}

static bool session_record_input(const struct session_state *state, uint64_t index,
                                 const struct session_entry *entry, struct json *input) {
    if (entry->kind == SESSION_ENTRY_OPEN) {
        *input = OBJECT({TEXT("open"), OBJECT({TEXT("url"), json_text(entry->open_url)})});
        return true;
    }
    if (entry->kind == SESSION_ENTRY_DELIVER) {
        *input = OBJECT({TEXT("deliver"),
                         OBJECT({TEXT("ticket"), json_u64(entry->ticket)},
                                {TEXT("reply"), json_text(session_record_reply(entry))})});
        return true;
    }
    if (!entry->has_replay_event)
        return false;
    const struct api_event *event = &entry->replay_event;
    switch (event->kind) {
    case API_EVENT_PRESS: {
        uint32_t node = event->press.node;
        *input = OBJECT({TEXT("press"),
                         OBJECT({TEXT("target"),
                                 json_text(session_record_target(state, index, node))})});
        return true;
    }
    case API_EVENT_MOUSE_PRESS: {
        uint32_t node = event->mouse_press.node;
        *input = OBJECT({TEXT("press"),
                         OBJECT({TEXT("target"),
                                 json_text(session_record_target(state, index, node))})});
        return true;
    }
    case API_EVENT_SCROLL:
        *input = OBJECT(
            {TEXT("scroll"),
             OBJECT({TEXT("target"),
                     json_text(session_record_target(state, index, event->scroll.node))},
                    {TEXT("offset"), entry->position.some
                                         ? json_text(format("{}", entry->position.value.offset))
                                         : json_null()})});
        return true;
    case API_EVENT_BACK:
    case API_EVENT_DISMISS_MODAL:
#if EXACT_NATIVE || EXACT_IOS
    case API_EVENT_TRAVERSE:
#endif
        *input = json_text(TEXT("back"));
        return true;
    case API_EVENT_CLOCK:
        *input = session_record_clock(event);
        return true;
    default:
        return false;
    }
}

bool session_state_handle(struct session_state *state, const struct json *op, struct json *answer,
                          struct session_refused *refused) {
    *answer = json_null();
    *refused = (struct session_refused){};
    if (!op) {
        session_state_refuse(refused, TEXT("malformed"), TEXT("not a request: missing field `op`"));
        return false;
    }
    struct slice name = {};
    const struct json *body = nullptr;
    if (op->kind == JSON_STRING) {
        name = op->string;
    } else if (op->kind == JSON_OBJECT && op->object.count == 1) {
        name = op->object.at[0].key;
        body = &op->object.at[0].value;
    } else {
        session_state_refuse(refused, TEXT("malformed"), TEXT("not a request: invalid op"));
        return false;
    }

    if (slice_is(name, "url")) {
        *answer = OBJECT({TEXT("url"), json_text(core_engine_core_engine_url(state->engine))});
        return true;
    }
    if (slice_is(name, "record")) {
        const struct json *since = body && body->kind == JSON_OBJECT && body->object.count == 1
                                       ? json_get(body, TEXT("Since"))
                                       : nullptr;
        if (!since || since->kind != JSON_NULL) {
            session_state_refuse(refused, TEXT("malformed"),
                                 TEXT("record supports only Since(None) on this endpoint"));
            return false;
        }
        struct api_turn_list turns = core_engine_core_engine_turns(state->engine, 0);
        struct json_list records = {};
        EACH (turn, turns) {
            struct json record = session_json_turn(turn);
            struct json input = {};
            if (turn->index < state->journal.count
                && session_record_input(state, turn->index,
                                         &state->journal.at[turn->index], &input))
                json_set(&record, TEXT("input"), input);
            PUSH(&records, record);
        }
        *answer = OBJECT({TEXT("record"), json_array(records)});
        return true;
    }
    if (slice_is(name, "turns")) {
        uint64_t from = 0;
        if (body && body->kind == JSON_UNSIGNED)
            from = body->whole;
        else if (body && body->kind == JSON_SIGNED && body->negative >= 0)
            from = (uint64_t)body->negative;
        struct api_turn_list turns = core_engine_core_engine_turns(state->engine, from);
        *answer = OBJECT({TEXT("turns"), session_json_turns(turns)});
        return true;
    }
    if (slice_is(name, "progress")) {
        *answer = OBJECT({TEXT("progress"), progress_json(state)});
        return true;
    }
    if (slice_is(name, "outstanding")) {
        struct session_seen_list list = outstanding_seen(state);
        *answer = OBJECT({TEXT("work"), seen_list_json(&list)});
        return true;
    }
    if (slice_is(name, "take_work")) {
        bool ok = answer_work(state, answer);
        absorb(state, false, 0, (struct api_reply){});
        return ok;
    }
    if (slice_is(name, "take_cancelled")) {
        struct json_list tickets = {};
        EACH (ticket, state->cancelled)
            PUSH(&tickets, json_u64(*ticket));
        state->cancelled.count = 0;
        *answer = OBJECT({TEXT("tickets"), json_array(tickets)});
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "take_revision")) {
        take_revision_answer(state, answer);
        absorb(state, false, 0, (struct api_reply){});
        journal_call(state, op);
        return true;
    }
    if (slice_is(name, "open")) {
        open_answer(state, body, answer);
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "sync")) {
        handle_sync(state, body, answer);
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "post")) {
        struct api_event event = {};
        struct slice error = {};
        if (!session_json_event_read(body, &event, &error)) {
            answer_verdict(answer, VERDICT_APP_REFUSED);
        } else {
            if (event.kind == API_EVENT_CLOCK) {
                state->has_pending_clock = true;
                state->pending_clock = event;
            }
            enum verdict verdict = core_engine_core_engine_post(state->engine, event);
            answer_verdict(answer, verdict);
        }
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "input")) {
        struct api_event event = {};
        struct slice error = {};
        if (!session_json_event_read(body, &event, &error)) {
            answer_verdict(answer, VERDICT_APP_REFUSED);
        } else {
            if (event.kind == API_EVENT_CLOCK) {
                state->has_pending_clock = true;
                state->pending_clock = event;
            }
            enum verdict posted = core_engine_core_engine_post(state->engine, event);
            enum verdict verdict = posted == VERDICT_QUEUED ? core_engine_core_engine_run(state->engine)
                                                            : posted;
            answer_verdict(answer, verdict);
        }
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "type")) {
        *answer = OBJECT({TEXT("typed"), json_null()});
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "run")) {
        enum verdict verdict = core_engine_core_engine_run(state->engine);
        answer_verdict(answer, verdict);
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "resize")) {
        resize_answer(state, body, answer);
        return true;
    }
    if (slice_is(name, "acknowledge") || slice_is(name, "refuse")) {
        struct acknowledgement ack = {};
        struct slice error = {};
        if (!session_json_acknowledgement_read(body, &ack, &error)) {
            answer_verdict(answer, VERDICT_APP_REFUSED);
            absorb(state, false, 0, (struct api_reply){});
            return true;
        }
        bool acknowledge = slice_is(name, "acknowledge");
        enum verdict verdict = acknowledge ? core_engine_core_engine_acknowledge(state->engine, ack)
                                           : core_engine_core_engine_refuse(state->engine, ack);
        if (verdict == VERDICT_ACCEPTED && acknowledge)
            state->seen_presented = ack.revision;
        answer_verdict(answer, verdict);
        absorb(state, false, 0, (struct api_reply){});
        if (verdict == VERDICT_ACCEPTED)
            journal_call(state, op);
        return true;
    }
    if (slice_is(name, "answer")) {
        if (!answer_delivery(state, body, false, answer)) {
            session_state_refuse(refused, TEXT("malformed"), TEXT("invalid answer"));
            return false;
        }
        return true;
    }
    if (slice_is(name, "answer_report")) {
        if (!answer_delivery(state, body, true, answer)) {
            session_state_refuse(refused, TEXT("malformed"), TEXT("invalid answer"));
            return false;
        }
        return true;
    }
    if (slice_is(name, "effects")) {
        effects_answer(state, body, answer);
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "screen")) {
        answer_screen(state, answer);
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "named")) {
        struct u32_list nodes = {};
        struct slice error = {};
        bool ok = body && body->kind == JSON_STRING
                  && dev_named_controls(state->engine, body->string, &nodes, &error);
        struct json_list list = {};
        if (ok) {
            EACH (node, nodes)
                PUSH(&list, json_u64(*node));
            *answer = OBJECT({TEXT("named"), OBJECT({TEXT("Ok"), json_array(list)})});
        } else {
            *answer = OBJECT({TEXT("named"),
                              OBJECT({TEXT("Err"),
                                      json_text(error.length ? error
                                                             : TEXT("the session has no app source"))})});
        }
        absorb(state, false, 0, (struct api_reply){});
        return true;
    }
    if (slice_is(name, "calls")) {
        *answer = OBJECT({TEXT("calls"), calls_json(state)});
        return true;
    }
    if (slice_is(name, "show")) {
        show_answer(state, body, answer);
        return true;
    }
    if (slice_is(name, "selection")) {
        const struct json *query = body && body->kind == JSON_OBJECT ? json_get(body, TEXT("query")) : body;
        struct slice error = {};
        struct json selection = {};
        if (!session_state_select_query(state, query, &selection, &error))
            *answer = OBJECT({TEXT("selection"), OBJECT({TEXT("Err"), json_text(error)})});
        else
            *answer = OBJECT({TEXT("selection"), OBJECT({TEXT("Ok"), selection})});
        return true;
    }
    if (slice_is(name, "style_trace")) {
        *answer = OBJECT({TEXT("style_trace"),
                          OBJECT({TEXT("Err"), json_text(TEXT("style reads are not ported yet"))})});
        return true;
    }
    if (slice_is(name, "style")) {
        *answer = OBJECT({TEXT("style"),
                          OBJECT({TEXT("Err"), json_text(TEXT("style reads are not ported yet"))})});
        return true;
    }
    if (slice_is(name, "test_value")) {
        *answer = OBJECT({TEXT("test_value"),
                          OBJECT({TEXT("Err"),
                                  json_text(TEXT("reading test values requires an authored test session"))})});
        return true;
    }
    if (slice_is(name, "test_preference") || slice_is(name, "test_viewport")) {
        answer_verdict(answer, VERDICT_APP_REFUSED);
        return true;
    }
    if (slice_is(name, "test_deadline")) {
        *answer = OBJECT({TEXT("test_deadline"),
                          OBJECT({TEXT("Err"),
                                  json_text(TEXT("reading test values requires an authored test session"))})});
        return true;
    }
    if (slice_is(name, "test_clock")) {
        *answer = OBJECT({TEXT("test_clock"),
                          OBJECT({TEXT("Err"),
                                  json_text(TEXT("reading test values requires an authored test session"))})});
        return true;
    }
    if (slice_is(name, "test_matches")) {
        *answer = OBJECT({TEXT("test_matches"),
                          OBJECT({TEXT("Err"),
                                  json_text(TEXT("reading test values requires an authored test session"))})});
        return true;
    }
    if (slice_is(name, "test_burst") || slice_is(name, "test_pointer_mount")
        || slice_is(name, "test_dismiss_browser") || slice_is(name, "test_send")
        || slice_is(name, "test_defer") || slice_is(name, "test_release")) {
        answer_verdict(answer, VERDICT_APP_REFUSED);
        return true;
    }
    if (slice_is(name, "test_view_mount") || slice_is(name, "test_name")
        || slice_is(name, "test_focus") || slice_is(name, "drag_offer")
        || slice_is(name, "test_failures")) {
        struct slice which = slice_is(name, "test_view_mount") ? TEXT("test_view_mount")
                             : slice_is(name, "test_name")       ? TEXT("test_name")
                             : slice_is(name, "test_focus")      ? TEXT("test_focus")
                             : slice_is(name, "drag_offer")      ? TEXT("drag_offer")
                                                                  : TEXT("test_failures");
        /* Each answer variant carries a Result error. */
        *answer = OBJECT({which, OBJECT({TEXT("Err"),
                                         json_text(TEXT("reading test values requires an authored test session"))})});
        return true;
    }
    if (slice_is(name, "reopen")) {
        if (!body || body->kind != JSON_STRING) {
            session_state_refuse(refused, TEXT("malformed"), TEXT("not a request: invalid reopen"));
            return false;
        }
        return session_state_reopen(state, body->string, answer, refused);
    }
    if (slice_is(name, "design")) {
        if (!state->app.length) {
            session_state_refuse(refused, TEXT("malformed"), TEXT("the session has no app"));
            return false;
        }
        session_state_refuse(refused, TEXT("malformed"), TEXT("the design revision is not ported yet"));
        return false;
    }
    if (slice_is(name, "host") || slice_is(name, "reopen_host")
        || slice_is(name, "edit_host_token") || slice_is(name, "undo_host")
        || slice_is(name, "wait_handle") || slice_is(name, "handles")
        || slice_is(name, "start_open") || slice_is(name, "start_live_open")
        || slice_is(name, "close") || slice_is(name, "wait")) {
        session_state_refuse(refused, TEXT("no-host"), TEXT("the session holds no host by this name"));
        return false;
    }
    if (slice_is(name, "mounted")) {
        *answer = OBJECT({TEXT("mounted"), json_array((struct json_list){})});
        return true;
    }
    if (slice_is(name, "image_nodes")) {
        struct u32_list images = verify_engine_image_nodes(state->engine);
        struct json_list nodes = {};
        EACH (node, images)
            PUSH(&nodes, json_u64(*node));
        *answer = OBJECT({TEXT("image_nodes"), json_array(nodes)});
        return true;
    }
    session_state_refuse(refused, TEXT("malformed"), format("not a request: unknown variant `{}`", name));
    return false;
}

// ---- Waits (session/src/state.rs holds) --------------------------------------------

static bool shown_texts(struct session_state *state, struct slice test_id, struct slice text,
                        struct slice *seen, bool *met) {
    struct api_question find = {.kind = API_QUESTION_FIND, .find = {.test_id = test_id}};
    struct answered found = {};
    enum verdict error = VERDICT_ACCEPTED;
    bool ok = core_engine_core_engine_sync(state->engine, find, &found, &error)
              && found.kind == ANSWERED_NODE && found.node.some;
    struct answered read = {};
    enum verdict read_error = VERDICT_ACCEPTED;
    if (ok)
        ok = core_engine_core_engine_sync(state->engine,
                                          (struct api_question){.kind = API_QUESTION_TEXT,
                                                                .text = {.node = found.node.value}},
                                          &read, &read_error)
             && read.kind == ANSWERED_TEXTS;
    absorb(state, false, 0, (struct api_reply){});
    if (ok) {
        struct builder builder = {};
        slice_list_debug(&builder, read.texts);
        *seen = built(&builder);
        *met = slice_list_has(read.texts, text);
    } else {
        *seen = format("no node has test id {}", test_id);
        *met = false;
    }
    return true;
}

static bool held_waiting_for_calls(struct session_state *state) {
    EACH (ticket, state->outstanding) {
        struct session_book_entry *entry = session_state_book_find(state, *ticket);
        if (entry && session_state_book_is_call(entry) && !ticket_has(&state->withheld_calls, *ticket))
            return true;
    }
    return false;
}

bool session_state_holds(struct session_state *state, const struct json *until, struct slice *seen,
                         bool *met) {
    *seen = (struct slice){};
    *met = false;
    if (!until) {
        *seen = TEXT("missing wait condition");
        return true;
    }
    if (until->kind == JSON_STRING) {
        if (slice_is(until->string, "test_data")) {
            *met = !held_waiting_for_calls(state);
            *seen = *met ? TEXT("app calls settled") : TEXT("app calls outstanding");
            return true;
        }
        *seen = format("unknown wait condition `{}`", until->string);
        return true;
    }
    if (until->kind != JSON_OBJECT || until->object.count != 1) {
        *seen = TEXT("invalid wait condition");
        return true;
    }
    struct slice name = until->object.at[0].key;
    const struct json *body = &until->object.at[0].value;
    if (slice_is(name, "settled")) {
        uint64_t ticket = 0;
        if (body && body->kind == JSON_UNSIGNED)
            ticket = body->whole;
        else if (body && body->kind == JSON_SIGNED && body->negative >= 0)
            ticket = (uint64_t)body->negative;
        bool outstanding = ticket_has(&state->outstanding, ticket);
        bool held = session_state_book_find(state, ticket) != nullptr;
        if (!outstanding && held) {
            *seen = format("request {} settled", ticket);
            *met = true;
        } else if (outstanding) {
            *seen = format("request {} outstanding", ticket);
        } else {
            *seen = format("no request {} was released", ticket);
        }
        return true;
    }
    if (slice_is(name, "presented")) {
        uint64_t wanted = 0;
        bool has_wanted = false;
        if (body && (body->kind == JSON_UNSIGNED
                     || (body->kind == JSON_SIGNED && body->negative >= 0))) {
            has_wanted = true;
            wanted = body->kind == JSON_UNSIGNED ? body->whole : (uint64_t)body->negative;
        }
        if (state->seen_presented == state->seen_engine) {
            for (;;) {
                struct scene_revision_option revision = {};
                struct slice error = {};
                if (!core_engine_core_engine_take_revision(state->engine, &revision, &error)) {
                    *seen = format("presentation: {}", error);
                    return true;
                }
                if (!revision.some)
                    break;
                struct scene_header header = revision.value.header;
                struct acknowledgement ack = {.session = header.session,
                                              .revision = header.revision,
                                              .generation = header.generation};
                state->seen_engine = header.revision;
                struct json take_op = json_text(TEXT("take_revision"));
                journal_call(state, &take_op);
                if (core_engine_core_engine_acknowledge(state->engine, ack) != VERDICT_ACCEPTED) {
                    *seen = TEXT("presentation acknowledgement refused");
                    return true;
                }
                state->seen_presented = header.revision;
                struct json ack_op = OBJECT({TEXT("acknowledge"), session_json_acknowledgement(ack)});
                journal_call(state, &ack_op);
            }
        }
        uint64_t target = has_wanted ? wanted : state->seen_engine;
        *seen = format("revisions engine {} applied {} presented {}; wanted {}; "
                       "presented equals applied on the session's engine",
                       state->seen_engine, state->seen_engine, state->seen_presented, target);
        *met = state->seen_presented >= target;
        return true;
    }
    if (slice_is(name, "shows")) {
        struct slice test_id = {}, text = {};
        if (body && body->kind == JSON_OBJECT) {
            const struct json *id = json_get(body, TEXT("test_id"));
            const struct json *contents = json_get(body, TEXT("text"));
            if (id && id->kind == JSON_STRING)
                test_id = id->string;
            if (contents && contents->kind == JSON_STRING)
                text = contents->string;
        }
        shown_texts(state, test_id, text, seen, met);
        return true;
    }
    if (slice_is(name, "state")) {
        *seen = TEXT("state waits are not ported yet");
        return true;
    }
    if (slice_is(name, "test_state")) {
        *seen = TEXT("reading test values requires an authored test session");
        return true;
    }
    *seen = format("unknown wait condition `{}`", name);
    return true;
}

bool session_state_admit_wait(struct session_state *state, const struct json *until,
                              struct session_refused *refused) {
    if (until && until->kind == JSON_STRING && slice_is(until->string, "test_data")) {
#if EXACT_ENGINE_DEVELOPMENT
        struct slice_option command = dev_unpresented_command(state->engine);
        if (command.some) {
            session_state_refuse(refused, TEXT("engine"),
                                 format("{} needs a native presenter", command.value));
            return false;
        }
#else
        (void)refused;
#endif
        // Replay waits only after answering every dispatched call except those waiting for HTTP.
        // A batch held for failure injection never reaches this wait.
        if (state->factory && state->factory->replay_calls) {
            EACH (ticket, state->outstanding) {
                struct session_book_entry *entry = session_state_book_find(state, *ticket);
                if (entry && session_state_book_is_call(entry) && !ticket_has(&state->asked, *ticket))
                    ticket_add(&state->withheld_calls, *ticket);
            }
        }
    }
    return true;
}

