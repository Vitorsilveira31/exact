// session/verify/src/{requests,call_failures}.rs, included after walk state is defined.

static void verify_release_retire(struct verify_release *rel, uint64_t ticket) {
    for (uint32_t i = 0; i < rel->pending.count; i++)
        if (rel->pending.at[i].ticket == ticket) {
            struct verify_work work = rel->pending.at[i];
            memmove(rel->pending.at + i, rel->pending.at + i + 1,
                    (rel->pending.count - i - 1) * sizeof *rel->pending.at);
            rel->pending.count--;
            PUSH(&rel->retired, work);
            return;
        }
}

static bool verify_release_has_retired(const struct verify_release *rel, uint64_t ticket) {
    for (uint32_t i = 0; i < rel->retired.count; i++)
        if (rel->retired.at[i].ticket == ticket)
            return true;
    return false;
}

static bool verify_release_has_earlier(const struct verify_release *rel, uint64_t ticket,
                                       uint64_t *out) {
    for (uint32_t i = 0; i < rel->earlier.count; i++)
        if (rel->earlier.at[i].ticket == ticket) {
            *out = rel->earlier.at[i].earlier;
            return true;
        }
    return false;
}

static struct api_reply verify_refusal_reply(bool earlier) {
    struct api_reply reply = {.kind = API_REPLY_FAILED};
    reply.failed.kind = API_FAILURE_KIND_REFUSED;
    reply.failed.message = earlier ? TEXT("Earlier reply") : TEXT("Later reply");
    return reply;
}

static bool verify_turn_has_effects(const struct api_turn *turn) {
    return turn->writes.count || turn->released.count || turn->cancelled.count;
}

#include "requests.c"
#include "call_failures.c"
