// engine/core-engine/src/range_commits.rs
#include "core-engine.h"

static const struct slice RANGE_COMMITS_STATUSES_1[] = {
    TEXT("applied"), TEXT("current"), TEXT("stale"), TEXT("composing"), TEXT("readonly"), TEXT("invalid"),
};
#if (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES) && EXACT_NATIVE
static const struct slice_list RANGE_COMMITS_STATUSES = {(void *)RANGE_COMMITS_STATUSES_1, 6, 0};
#endif

// Rust's `as u32` from a double: truncated, saturating, and NaN is 0.
static uint32_t saturating_u32(double n) {
    if (!(n > 0))
        return 0;
    if (n >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)n;
}

// The next piece of a split, or none once the pieces are taken.
static struct slice_option next_piece(struct slice_list pieces, uint32_t *at) {
    if (*at == pieces.count)
        return (struct slice_option){};
    return (struct slice_option){true, pieces.at[(*at)++]};
}

#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
// range_commits.rs:27-46
struct range_commit_option range_commit_new(uint64_t ticket, struct u8_list args) {
    struct plan_value value = {};
    struct plan_error error = {};
    if (!plan_value_from_bytes(args, &value, &error) || value.kind != PLAN_VALUE_LIST)
        return (struct range_commit_option){};
    struct plan_value_list items = value.list;
    if (items.count != 2 || items.at[0].kind != PLAN_VALUE_RECORD || items.at[1].kind != PLAN_VALUE_OPTION)
        return (struct range_commit_option){};
    struct plan_value_list range = items.at[0].record;
    if (range.count != 3)
        return (struct range_commit_option){};
    // A press without an editor gives a range without a text, which every editor refuses.
    struct slice_option text = plan_value_as_str(&range.at[2]);
    if (!text.some)
        return (struct range_commit_option){};
    struct slice_list words = slice_split(text.value, TEXT("."));
    uint32_t at = 0;
    struct u32_x3 ids = {};
    for (uint32_t i = 0; i < 3; i++) {
        struct slice_option word = next_piece(words, &at);
        uint32_t parsed = 0;
        if (word.some && slice_u32(word.value, &parsed))
            ids.at[i] = parsed;
    }
    struct f64_option start = plan_value_as_number(&range.at[0]);
    if (!start.some)
        return (struct range_commit_option){};
    struct f64_option end = plan_value_as_number(&range.at[1]);
    if (!end.some)
        return (struct range_commit_option){};
    struct slice_option replacement = {};
    if (items.at[1].option)
        replacement = plan_value_as_str(items.at[1].option);
    struct u32_x2 offsets = {{saturating_u32(start.value), saturating_u32(end.value)}};
    struct range_commit commit = {
        .ticket = ticket,
        .text = ids,
        .offsets = offsets,
        .replacement = replacement,
    };
    return (struct range_commit_option){true, commit};
}
#endif

#if (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES) && EXACT_NATIVE
// range_commits.rs:51-54
struct plan_value range_commits_range(struct u32_x2 offsets, struct slice text) {
    struct plan_value start = {.kind = PLAN_VALUE_NUMBER, .number = offsets.at[0]};
    struct plan_value end = {.kind = PLAN_VALUE_NUMBER, .number = offsets.at[1]};
    return plan_value_record(LIST_OF(struct plan_value_list, start, end, plan_value_str(text)));
}

// range_commits.rs:58-63
struct plan_value_option range_commits_parse(struct slice words) {
    struct slice_list pieces = slice_split(words, TEXT(" "));
    uint32_t at = 0;
    struct u32_x2 offsets = {};
    for (uint32_t i = 0; i < 2; i++) {
        struct slice_option piece = next_piece(pieces, &at);
        if (!piece.some || !slice_u32(piece.value, &offsets.at[i]))
            return (struct plan_value_option){};
    }
    struct slice_option text = next_piece(pieces, &at);
    struct slice body;
    if (!text.some || !slice_strip_prefix(text.value, TEXT("#"), &body))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, range_commits_range(offsets, body)};
}

// range_commits.rs:67-75
struct plan_value_option range_commits_result(struct slice answer) {
    struct slice status = answer;
    struct plan_value range = PLAN_VALUE_NONE;
    struct slice text;
    if (slice_split_once(answer, TEXT(" "), &status, &text)) {
        struct plan_value_option parsed = range_commits_parse(text);
        if (!parsed.some)
            return (struct plan_value_option){};
        range = plan_value_some(parsed.value);
    }
    if (!slice_list_has(RANGE_COMMITS_STATUSES, status))
        return (struct plan_value_option){};
    struct plan_value record =
        plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(status), range));
    return (struct plan_value_option){true, record};
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
// range_commits.rs:82-97
void core_engine_core_engine_collect_range_commits(struct core_engine_core_engine *self) {
    if (core_engine_core_engine_authored_test(self))
        return;
    if (!self->session.some)
        return;
    struct issued_list calls = state_session_take_calls_to(&self->session.value, COMMIT_TEXT_RANGE);
    EACH (issued, calls) {
        struct data_capability capability = core_engine_core_engine_capability(self, issued->capability);
        struct range_commit_option commit =
            range_commit_new(data_capability_ticket(&capability), issued->call.args);
        if (!commit.some)
            continue;
        PUSH(&self->window.range_commits, capability);
        struct host_command_slice_reveal_target command = {
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_COMMIT_RANGE,
            .commit_range = BOX(commit.value),
        };
        PUSH(&self->window.pending_host_commands, command);
    }
}
#endif

#if (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES) && EXACT_NATIVE
// range_commits.rs:101-120
enum verdict core_engine_core_engine_finish_range_commit(struct core_engine_core_engine *self,
                                                         uint64_t ticket, struct slice answer,
                                                         struct api_write_list *writes) {
    struct plan_value_option result = range_commits_result(answer);
    if (!result.some)
        return VERDICT_APP_REFUSED;
    struct data_capability_list *waiting = &self->window.range_commits;
    uint32_t at = 0;
    while (at < waiting->count && data_capability_ticket(&waiting->at[at]) != ticket)
        at++;
    if (at == waiting->count)
        return VERDICT_DROPPED;
    // `swap_remove`: the last capability takes the place of the settled one.
    struct data_capability capability = waiting->at[at];
    waiting->at[at] = waiting->at[waiting->count - 1];
    waiting->count--;
    struct f64_option now = core_engine_core_engine_prepare_input(self);
    struct api_reply reply = {
        .kind = API_REPLY_CALLED,
        .called = {.ok = true, .value = plan_value_to_bytes(&result.value)},
    };
    struct verdict_api_write_list_pair landed = core_engine_core_engine_land_reply(
        self, &capability, (struct api_reply_option){true, reply}, now, true);
    EXTEND(writes, landed.second);
    return landed.first;
}
#endif
