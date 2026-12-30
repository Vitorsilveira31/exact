// engine/core-engine/src/feeds.rs
#include "core-engine.h"

static bool feeds_passing(const struct api_reply *reply);
static bool feeds_pass_over(struct state_session *session, struct core_data_capability cap,
                            struct f64_option now, enum verdict *error);

// RFC 9110 15.5.9 and 15.6, and RFC 6585 4: the statuses a later request may not meet.
// feeds.rs:19-27
static bool feeds_passing(const struct api_reply *reply) {
    if (reply->kind == API_REPLY_RESPONSE) {
        uint16_t status = reply->response.status;
        return (status >= 200 && status <= 299) || status == 408 || status == 429
               || (status >= 500 && status <= 599);
    }
    if (reply->kind == API_REPLY_FAILED)
        return reply->failed.kind != API_FAILURE_KIND_REFUSED;
    return false;
}

// Read `reply` before it is decoded. `Err` is the verdict of a reply that changes nothing.
// feeds.rs:31-89
bool feeds_reading_open(struct state_session *session, struct core_data_capability cap,
                        struct core_data_target target, const struct api_reply *reply,
                        struct f64_option (*now)(void *context), void *context,
                        struct feeds_reading_option *out, enum verdict *error) {
    if (!reply) {
        *out = (struct feeds_reading_option){};
        return true;
    }
    struct u8_list_slice_option_pair_option answer = {};
    if (reply->kind == API_REPLY_RESPONSE && reply->response.status >= 200 && reply->response.status <= 299) {
        struct slice_option tag = {};
        EACH (header, reply->response.headers) {
            if (slice_equal_ignore_case(header->first, TEXT("etag"))) {
                struct slice text = header->second;
                while (slice_starts(text, TEXT("W/")))
                    text = slice_from(text, 2);
                tag = (struct slice_option){true, text};
                break;
            }
        }
        answer = (struct u8_list_slice_option_pair_option){true, {reply->response.body, tag}};
    }
    // RFC 9110 13.1.2: what a met `If-None-Match` gives a GET, and any other method.
    bool same =
        reply->kind == API_REPLY_RESPONSE && (reply->response.status == 304 || reply->response.status == 412);
    struct hearing_option hearing = state_session_hearing(session, target, answer, same);
    if (!hearing.some) {
        *out = (struct feeds_reading_option){};
        return true;
    }
    // A failure that may pass is news, whatever was written since.
    bool unseen = hearing.value == HEARING_UNCHANGED || hearing.value == HEARING_SUPERSEDED
                  || (hearing.value == HEARING_STALE && (answer.some || !feeds_passing(reply)));
    if (unseen) {
        TRY(feeds_pass_over(session, cap, now(context), error));
        if (hearing.value != HEARING_SUPERSEDED) {
            struct heard heard;
            if (answer.some || hearing.value == HEARING_UNCHANGED)
                heard = (struct heard){.kind = HEARD_ANSWER, .answer = {false, answer}};
            else
                heard = (struct heard){.kind = HEARD_STOP};
            state_session_heard(session, target, heard);
        }
        *error = VERDICT_ACCEPTED;
        return false;
    }
    struct feeds_reading reading = {
        .target = target,
        .body = answer.some ? (struct u8_list_option){true, u8_list_clone(answer.value.first)}
                            : (struct u8_list_option){},
        .tag = answer.some ? answer.value.second : (struct slice_option){},
        .quiet = hearing.value != HEARING_OPEN,
        .passing = feeds_passing(reply),
        .changed = false,
    };
    *out = (struct feeds_reading_option){true, reading};
    return true;
}

// Compare the decoded answer with what is on screen. `Err` is the verdict of a reply that stays unseen.
// feeds.rs:93-111
bool feeds_reading_decoded(struct feeds_reading *self, struct state_session *session,
                           struct core_data_capability cap, const struct plan_value *answer,
                           struct f64_option (*now)(void *context), void *context, enum verdict *error) {
    if (answer && self->target.kind == CORE_DATA_TARGET_RESOURCE)
        self->changed = !state_session_shows(session, self->target.resource, answer);
    bool same = answer && !self->changed;
    bool unseen = same || (!answer && self->passing);
    if (!(self->quiet && unseen && state_session_hides_reply(session, self->target, same)))
        return true;
    TRY(feeds_pass_over(session, cap, now(context), error));
    feeds_reading_settled(self, session, same);
    *error = VERDICT_ACCEPTED;
    return false;
}

// Schedule the next ask once the reply has settled.
// feeds.rs:114-128
void feeds_reading_settled(const struct feeds_reading *self, struct state_session *session, bool answered) {
    struct heard heard;
    if (answered) {
        struct u8_list_slice_option_pair_option answer = {};
        if (self->body.some)
            answer = (struct u8_list_slice_option_pair_option){true, {self->body.value, self->tag}};
        heard = (struct heard){.kind = HEARD_ANSWER, .answer = {self->changed, answer}};
    } else if (self->passing) {
        heard = (struct heard){.kind = HEARD_RETRY};
    } else {
        heard = (struct heard){.kind = HEARD_STOP};
    }
    state_session_heard(session, self->target, heard);
}

// feeds.rs:131-141
static bool feeds_pass_over(struct state_session *session, struct core_data_capability cap,
                            struct f64_option now, enum verdict *error) {
    struct action_fault_u32_event_error_trap fault = {};
    if (state_session_pass_over(session, cap, now, &fault))
        return true;
    *error = VERDICT_QUEUE_FULL;
    if (fault.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE && fault.core.kind == CORE_VERDICT_DOOR)
        *error = fault.core.door == DOOR_VERDICT_SUSPENDED ? VERDICT_SUSPENDED : VERDICT_UNKNOWN_CAPABILITY;
    return false;
}
