// session/src/state/replay.rs
#include "session-state.h"
#include "session-state-internal.h"

static bool digits_only(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] < '0' || text.at[i] > '9')
            return false;
    return true;
}

static bool parse_checkpoint_id(struct slice id, uint64_t *turns, uint64_t *digest) {
    uint32_t dot = slice_find(id, TEXT("."), 0);
    if (dot == NONE || dot == 0 || dot + 1 >= id.length)
        return false;
    struct slice turns_text = slice_to(id, dot);
    struct slice digest_text = slice_from(id, dot + 1);
    if (!digits_only(turns_text) || digest_text.length > 16)
        return false;
    for (uint32_t i = 0; i < digest_text.length; i++)
        if (hex_digit((unsigned char)digest_text.at[i]) < 0)
            return false;
    if (!slice_u64(turns_text, turns) || !slice_u64_radix(digest_text, 16, digest))
        return false;
    struct slice canonical = session_checkpoint_string(*turns, *digest);
    return slice_equal(canonical, id);
}

static bool locate_checkpoint(struct session_state *state, struct slice id, uint64_t *out_n,
                              uint64_t *out_cursor, uint64_t *out_selected,
                              struct session_refused *refused) {
    uint64_t count = 0, target = 0;
    if (!id.length || !parse_checkpoint_id(id, &count, &target)) {
        session_state_refuse(refused, TEXT("unknown-checkpoint"),
               format("no checkpoint {} on this session's journal", id));
        return false;
    }
    uint64_t n_all = state->journal.count;
    uint64_t total_count = 0, total_digest = 0;
    session_state_checkpoint_parts(state, n_all, state->between.count, &total_count, &total_digest);
    uint64_t boards = total_count - state->digests.at[n_all].moved;
    uint64_t extra = boards + state->selection.count;
    uint64_t bound = count > extra ? count - extra : 0;
    uint32_t first = 0;
    while (first < state->digests.count && state->digests.at[first].moved < bound)
        first++;
    uint32_t end = 0;
    while (end < state->digests.count && state->digests.at[end].moved <= count)
        end++;
    for (uint32_t n = first; n < end; n++) {
        uint32_t last = 0;
        while (last < state->between.count && state->between.at[last].at_turn <= n)
            last++;
        uint64_t moved = state->digests.at[n].moved;
        uint64_t digest = state->digests.at[n].digest;
        bool found = false;
        uint64_t found_cursor = 0, found_selected = 0;
        for (uint64_t cursor = 0; cursor <= last; cursor++) {
            if (cursor > 0)
                session_state_step_between(&moved, &digest, &state->between.at[cursor - 1]);
            if (moved > count)
                break;
            uint64_t selected = count - moved;
            if (session_state_selection_includes(state, n, cursor, selected)
                && session_state_selection_digest(state, digest, selected) == target) {
                found = true;
                found_cursor = cursor;
                found_selected = selected;
            }
        }
        if (found) {
            *out_n = n;
            *out_cursor = found_cursor;
            *out_selected = found_selected;
            return true;
        }
    }
    session_state_refuse(refused, TEXT("unknown-checkpoint"),
           format("no checkpoint {} on this session's journal", id));
    return false;
}

static bool replay_between(struct session_state *fresh, const struct json *op,
                           struct slice *error) {
    if (!op)
        return true;
    if (op->kind == JSON_STRING && slice_is(op->string, "take_revision")) {
        struct scene_revision_option revision = {};
        struct slice take_error = {};
        if (!core_engine_core_engine_take_revision(fresh->engine, &revision, &take_error))
            return true;
        if (revision.some)
            fresh->seen_engine = revision.value.header.revision;
        return true;
    }
    if (op->kind != JSON_OBJECT || op->object.count != 1)
        return true;
    struct slice name = op->object.at[0].key;
    const struct json *body = &op->object.at[0].value;
    if (slice_is(name, "resize")) {
        struct api_viewport viewport = {};
        if (!session_json_viewport_read(body, &viewport, error))
            return false;
        enum verdict verdict = core_engine_core_engine_resize(fresh->engine, viewport);
        if (verdict == VERDICT_IDLE)
            verdict = VERDICT_ACCEPTED;
        if (verdict != VERDICT_ACCEPTED) {
            *error = format("a resize replays as {}", session_verdict_name(verdict));
            return false;
        }
        return true;
    }
    if (slice_is(name, "acknowledge") || slice_is(name, "refuse")) {
        struct acknowledgement ack = {};
        if (!session_json_acknowledgement_read(body, &ack, error))
            return false;
        enum verdict verdict = slice_is(name, "acknowledge")
                                   ? core_engine_core_engine_acknowledge(fresh->engine, ack)
                                   : core_engine_core_engine_refuse(fresh->engine, ack);
        if (verdict == VERDICT_ACCEPTED && slice_is(name, "acknowledge"))
            fresh->seen_presented = ack.revision;
        return true;
    }
    if (slice_is(name, "sync")) {
        struct api_question question = {};
        struct slice parse_error = {};
        if (session_json_question_read(body, &question, &parse_error)
            && question.kind == API_QUESTION_SET_TOKEN) {
            struct answered answer = {};
            enum verdict verdict = VERDICT_ACCEPTED;
            if (!core_engine_core_engine_sync(fresh->engine, question, &answer, &verdict))
                return false;
            session_state_absorb(fresh, false, 0, (struct api_reply){});
            return true;
        }
        return true;
    }
    if (slice_is(name, "test_preference")) {
        return true;
    }
    return true;
}

static bool replay_journal(struct session_state *state, uint64_t n, uint64_t cursor,
                           struct session_state **out_fresh, struct slice *error) {
    struct core_engine_core_engine *engine = nullptr;
    if (!state->factory->create(state->factory->context, &engine, error))
        return false;
    struct session_state *fresh =
        session_state_new(engine, state->factory, state->app, state->name, state->dir);
    uint32_t between_index = 0;
    for (uint64_t i = 0; i <= n; i++) {
        while (between_index < cursor && state->between.at[between_index].at_turn == i) {
            const struct session_between *entry = &state->between.at[between_index];
            if (entry->kind == SESSION_BETWEEN_RESET) {
                between_index++;
                continue;
            }
            if (!replay_between(fresh, &entry->op, error))
                return false;
            between_index++;
        }
        if (i == n)
            break;
        const struct session_entry *entry = &state->journal.at[i];
        switch (entry->kind) {
        case SESSION_ENTRY_OPEN: {
            struct slice opened = {};
            struct model_refusal refusal = {};
            core_engine_core_engine_open(fresh->engine, entry->open_url, &opened, &refusal);
            session_state_absorb(fresh, false, 0, (struct api_reply){});
            break;
        }
        case SESSION_ENTRY_SECURE_INPUT:
            *error = format("turn {} is secure field input. Reopen a checkpoint before it", i);
            return false;
        case SESSION_ENTRY_EVENT:
        case SESSION_ENTRY_CLOCK: {
            if (!entry->has_replay_event) {
                *error = format("turn {}'s input was not recorded", i);
                return false;
            }
            struct api_event event = entry->replay_event;
            enum verdict verdict = core_engine_core_engine_post(fresh->engine, event);
            if (verdict == VERDICT_QUEUED)
                core_engine_core_engine_run(fresh->engine);
            session_state_absorb(fresh, false, 0, (struct api_reply){});
            break;
        }
        case SESSION_ENTRY_DELIVER: {
            if (!entry->has_reply) {
                *error = format("turn {}'s input was not recorded", i);
                return false;
            }
            struct session_book_entry *book = session_state_book_find(fresh, entry->ticket);
            if (!book) {
                *error = format("turn {} answers work never released", i);
                return false;
            }
            struct data_capability capability = book->capability;
            enum verdict verdict =
                core_engine_core_engine_deliver(fresh->engine, &capability, entry->reply);
            (void)verdict;
            session_state_ticket_remove(&fresh->outstanding, entry->ticket);
            session_state_absorb(fresh, true, entry->ticket, entry->reply);
            break;
        }
        case SESSION_ENTRY_STREAM:
        case SESSION_ENTRY_EDIT:
            *error = format("turn {}'s input was not recorded", i);
            return false;
        }
    }
    *out_fresh = fresh;
    return true;
}

bool session_state_reopen(struct session_state *state, struct slice id, struct json *answer,
                         struct session_refused *refused) {
    uint64_t n = 0, cursor = 0, selected = 0;
    if (!locate_checkpoint(state, id, &n, &cursor, &selected, refused))
        return false;
    struct slice error = {};
    struct session_state *fresh = nullptr;
    if (!replay_journal(state, n, cursor, &fresh, &error)) {
        session_state_refuse(refused, TEXT("not-reproduced"),
               error.length ? error : TEXT("the replay differed from the journal"));
        return false;
    }
    if (fresh->journal.count != n
        || (n > 0
            && (fresh->digests.at[n].digest != state->digests.at[n].digest
                || fresh->digests.at[n].moved != state->digests.at[n].moved))) {
        session_state_refuse(refused, TEXT("not-reproduced"),
               TEXT("the replay differs from the journal; the app or the engine changed since"));
        return false;
    }
    struct api_turn_list old_turns = core_engine_core_engine_turns(state->engine, 0);
    struct slice expected_url = {};
    if (n > 0 && n <= old_turns.count)
        expected_url = old_turns.at[n - 1].url;
    struct slice fresh_url = core_engine_core_engine_url(fresh->engine);
    if (!slice_equal(fresh_url, expected_url)) {
        session_state_refuse(refused, TEXT("not-reproduced"),
               format("the replay ends at {}, not {}{}", fresh_url, expected_url,
                      TEXT("; the app or the engine changed since")));
        return false;
    }
    EACH (entry, fresh->held) {
        struct session_book_entry *old = session_state_book_find(state, entry->info.ticket);
        if (old)
            entry->info.generation = old->info.generation;
        if (!old || !capability_info_equal(&old->info, &entry->info)
            || !slice_equal(old->seen.target, entry->seen.target)
            || !slice_equal(old->seen.method, entry->seen.method)
            || !slice_equal(old->seen.url, entry->seen.url)
            || !slice_slice_pair_list_equal(old->seen.headers, entry->seen.headers)
            || !u8_list_equal(old->seen.body, entry->seen.body)
            || old->seen.forced != entry->seen.forced
            || old->seen.cacheable != entry->seen.cacheable) {
            session_state_refuse(refused, TEXT("not-reproduced"),
                                 format("request {} differs from the journal; the app or the engine "
                                        "changed since", entry->info.ticket));
            return false;
        }
        entry->seen.capability = entry->info;
        entry->dispatch = old->dispatch;
        entry->saved = old->saved;
    }
    struct session_seen_list reissued = {};
    EACH (ticket, fresh->outstanding) {
        struct session_book_entry *book = session_state_book_find(fresh, *ticket);
        if (book && !session_state_book_is_call(book))
            PUSH(&reissued, book->seen);
    }
    state->engine = fresh->engine;
    state->held = fresh->held;
    state->outstanding = fresh->outstanding;
    state->retired = fresh->retired;
    state->asked = fresh->asked;
    state->withheld_calls = fresh->withheld_calls;
    state->cancelled = (struct u64_list){};
    state->work = reissued;
    state->seen_engine = fresh->seen_engine;
    state->seen_presented = fresh->seen_presented;
    state->restarted = true;
    state->journal.count = (uint32_t)n;
    state->between.count = (uint32_t)cursor;
    state->digests.count = (uint32_t)(n + 1);
    state->between_cache_valid = false;
    if (state->selection.count > selected)
        state->selection.count = (uint32_t)selected;
    *answer = OBJECT({TEXT("url"), json_text(fresh_url)});
    return true;
}

