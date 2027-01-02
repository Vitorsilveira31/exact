// session/verify/src/failure_replay.rs; a refusal is not replay evidence.
// Included after cli-verify-walk.inc and before verify/requests.inc.
#include "failure_view.h"

static bool verify_same_request(const struct verify_work *a, const struct verify_work *b);
static void verify_release_remove_pending(struct verify_release *rel, uint64_t ticket);
static bool verify_refused_after_delivery(const struct api_turn *turn, uint64_t ticket);
static struct api_reply verify_failure_reply(int kind, struct slice url);
static struct api_reply verify_call_failure_reply(int kind, struct slice source);

#include "failure-session.inc"
#include "failure-app-call.inc"

static struct slice verify_failure_candidate_detail(const struct verify_candidate *candidate) {
    static const char *fetch[] = {"Network", "Timeout", "Refused", "Status", "Decode"};
    static const char *call[] = {"UnknownSource", "BadArguments", "Unavailable"};
    if (candidate->failure_kind < 0
        || (candidate->call && candidate->failure_kind >= 3)
        || (!candidate->call && candidate->failure_kind >= 5))
        return TEXT("request failed with an unknown failure kind");
    struct slice kind = candidate->call ? slice_of(call[candidate->failure_kind])
                                        : slice_of(fetch[candidate->failure_kind]);
    return format("{} {} ({}) failed with {}", candidate->work.method, candidate->work.url,
                  candidate->work.target, kind);
}

static struct verify_input_list verify_failure_path_copy(const struct verify_input_list *path) {
    struct verify_input_list copy = {.count = path->count, .room = path->count};
    if (copy.count) {
        copy.at = allocate(copy.count * sizeof *copy.at);
        memcpy(copy.at, path->at, copy.count * sizeof *copy.at);
    }
    return copy;
}

static struct verify_work verify_failure_work_copy(const struct verify_work *work) {
    struct verify_work copy = *work;
    copy.body_bytes = (struct u8_list){};
    if (work->body_bytes.count) {
        copy.body_bytes.at = allocate(work->body_bytes.count);
        memcpy(copy.body_bytes.at, work->body_bytes.at, work->body_bytes.count);
        copy.body_bytes.count = work->body_bytes.count;
        copy.body_bytes.room = work->body_bytes.count;
    }
    copy.headers = (struct slice_slice_pair_list){};
    if (work->headers.count) {
        copy.headers.at = allocate(work->headers.count * sizeof *copy.headers.at);
        memcpy(copy.headers.at, work->headers.at,
               work->headers.count * sizeof *copy.headers.at);
        copy.headers.count = work->headers.count;
        copy.headers.room = work->headers.count;
    }
    return copy;
}

static void verify_failure_candidate_add(struct verify_request_checks *checks, int target_kind,
                                         uint32_t target_index, struct slice target,
                                         const struct verify_input_list *path, uint64_t base,
                                         uint64_t key, bool call, int failure_kind,
                                         const struct verify_work *work) {
    struct verify_candidate candidate = {
        .kind = target_kind,
        .target = target,
        .target_index = target_index,
        .path = verify_failure_path_copy(path),
        .base = base,
        .key = key,
        .call = call,
        .failure_kind = failure_kind,
        .work = verify_failure_work_copy(work),
    };
    PUSH(&checks->candidates, candidate);
}

#include "failure_replay.c"
