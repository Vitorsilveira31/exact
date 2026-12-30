// engine/api/src/reply_authority.rs
#include "api.h"

static struct capability_info_reply_stamp_pair reply_epoch_issue_kind(struct reply_epoch *self,
                                                                      uint64_t session, uint64_t ticket,
                                                                      uint64_t owner,
                                                                      struct protocol_kind kind);

// Last construction identity handed out by this thread. Zero before the first one.
static thread_local uint64_t NEXT_CONSTRUCTION;

// reply_authority.rs:33-36
void reply_epoch_rotate(struct reply_epoch *self) {
    self->stamp = (struct reply_stamp_option){};
    self->generation = 0;
}

// reply_authority.rs:39-46
struct capability_info_reply_stamp_pair reply_epoch_issue_for_owner(struct reply_epoch *self,
                                                                    uint64_t session, uint64_t ticket,
                                                                    uint64_t owner) {
    return reply_epoch_issue_kind(self, session, ticket, owner,
                                  (struct protocol_kind){.kind = PROTOCOL_KIND_ONE_SHOT});
}

// reply_authority.rs:60-78
static struct capability_info_reply_stamp_pair reply_epoch_issue_kind(struct reply_epoch *self,
                                                                      uint64_t session, uint64_t ticket,
                                                                      uint64_t owner,
                                                                      struct protocol_kind kind) {
    struct construction construction = reply_epoch_construction(self, session);
    return (struct capability_info_reply_stamp_pair){
        .first = {.ticket = ticket,
                  .session = session,
                  .generation = construction.generation,
                  .owner = owner,
                  .kind = kind},
        .second = construction.stamp,
    };
}

// reply_authority.rs:80-117
struct construction reply_epoch_construction(struct reply_epoch *self, uint64_t session) {
    struct reply_stamp stamp;
    if (self->stamp.some) {
        stamp = self->stamp.value;
    } else {
        uint64_t previous = NEXT_CONSTRUCTION;
        if (previous == UINT64_MAX)
            UNREACHABLE("reply construction identity space exhausted");
        NEXT_CONSTRUCTION = previous + 1;
        stamp = (struct reply_stamp){previous + 1};
        // The public generation also distinguishes processes. Its high bit
        // reserves the old build's range while staying exact in JSON.
        struct default_hasher hasher = default_hasher_new();
        default_hasher_mix(&hasher, random_u64());
        default_hasher_write_u64(&hasher, previous);
        self->generation = (hasher.value & ((UINT64_C(1) << 52) - 1)) | (UINT64_C(1) << 52);
        self->stamp = (struct reply_stamp_option){true, stamp};
    }
    return (struct construction){session, self->generation, stamp};
}

// Every comparison holds: no check is skipped.
static bool reply_compare_all(void *context, enum comparison which) {
    (void)context;
    (void)which;
    return true;
}

// reply_authority.rs:119-139
enum verdict reply_epoch_admit(const struct reply_epoch *self, uint64_t session,
                               const struct capability_info *info, struct reply_stamp stamp,
                               struct u64_verdict_pair_option (*issued)(void *context, uint64_t),
                               void *context) {
    struct construction construction = {info->session, info->generation, stamp};
    enum verdict error;
    if (!reply_epoch_check_construction(self, session, construction, reply_compare_all, nullptr, &error))
        return error;
    struct u64_verdict_pair_option found = issued(context, info->ticket);
    if (!found.some)
        return VERDICT_UNKNOWN_CAPABILITY;
    if (info->owner != found.value.first)
        return VERDICT_OWNER_GONE;
    return found.value.second;
}

// reply_authority.rs:157-176
bool reply_epoch_check_construction(const struct reply_epoch *self, uint64_t session,
                                    struct construction construction,
                                    bool (*compares)(void *context, enum comparison), void *context,
                                    enum verdict *error) {
    if (compares(context, COMPARISON_SESSION) && construction.session != session) {
        *error = VERDICT_WRONG_SESSION;
        return false;
    }
    if (!self->stamp.some) {
        *error = VERDICT_STALE_GENERATION;
        return false;
    }
    if (compares(context, COMPARISON_GENERATION) && construction.generation != self->generation) {
        *error = VERDICT_STALE_GENERATION;
        return false;
    }
    struct reply_stamp current = self->stamp.value;
    if (compares(context, COMPARISON_STAMP) && current.value != construction.stamp.value) {
        *error = VERDICT_STALE_GENERATION;
        return false;
    }
    return true;
}

// reply_authority.rs:183-188
bool reply_stamp_scene_generation(struct reply_stamp self, uint32_t *out, struct slice *error) {
    // The identity must fit the wire's 32-bit range, and adding one must not overflow it.
    if (self.value < UINT32_MAX) {
        *out = (uint32_t)self.value + 1;
        return true;
    }
    *error = TEXT("scene construction generations exhausted; restart the process");
    return false;
}
