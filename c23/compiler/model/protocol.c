// model/src/protocol.rs
#include "model.h"

// protocol.rs:350-350
static const enum sync_call SYNC_CALL_ALL_1[] = {
    SYNC_CALL_BOOT, SYNC_CALL_PLAN_SWAP, SYNC_CALL_RESIZE, SYNC_CALL_AGENT, SYNC_CALL_PRESS,
};
const struct sync_call_list SYNC_CALL_ALL = {(void *)SYNC_CALL_ALL_1, 5, 0};

// protocol.rs:415-421
static const enum verdict VERDICT_ALL_1[] = {
    VERDICT_ACCEPTED,         VERDICT_QUEUED,         VERDICT_IDLE,
    VERDICT_DELAYED,          VERDICT_DROPPED,        VERDICT_WRONG_SESSION,
    VERDICT_STALE_GENERATION, VERDICT_SUSPENDED,      VERDICT_OWNER_GONE,
    VERDICT_OWNER_PAUSED,     VERDICT_OWNER_INACTIVE, VERDICT_UNKNOWN_CAPABILITY,
    VERDICT_CONSUMED,         VERDICT_OUT_OF_ORDER,   VERDICT_CANCELLED,
    VERDICT_COMMIT_REFUSED,   VERDICT_APP_REFUSED,    VERDICT_ENDED,
    VERDICT_NOT_ENDED,        VERDICT_INVALID_OWNER,  VERDICT_QUEUE_FULL,
    VERDICT_REPLY_REFUSED,
};
const struct verdict_list VERDICT_ALL = {(void *)VERDICT_ALL_1, 22, 0};

// protocol.rs:425-430
bool verdict_delivered(enum verdict self) {
    return self == VERDICT_ACCEPTED || self == VERDICT_COMMIT_REFUSED || self == VERDICT_REPLY_REFUSED;
}

// protocol.rs:432-453
struct slice verdict_fix(enum verdict self) {
    switch (self) {
    case VERDICT_WRONG_SESSION:
        return TEXT("Use work issued by the current session.");
    case VERDICT_STALE_GENERATION:
        return TEXT("Ask again in the current generation.");
    case VERDICT_SUSPENDED:
        return TEXT("Resume, then deliver the held completion.");
    case VERDICT_OWNER_GONE:
        return TEXT("Create a new owner and ask again.");
    case VERDICT_OWNER_PAUSED:
        return TEXT("Activate the owner, then deliver the held completion.");
    case VERDICT_OWNER_INACTIVE:
        return TEXT("Activate the owner and ask again.");
    case VERDICT_UNKNOWN_CAPABILITY:
        return TEXT("Use a ticket from issued work.");
    case VERDICT_CONSUMED:
        return TEXT("Do not deliver this one-shot again.");
    case VERDICT_OUT_OF_ORDER:
        return TEXT("Deliver the next subscription sequence.");
    case VERDICT_CANCELLED:
        return TEXT("Ask again under an active owner.");
    case VERDICT_REPLY_REFUSED:
        return TEXT("Use the declared reply kind and type for a new request.");
    case VERDICT_COMMIT_REFUSED:
        return TEXT("Repair the commit and retry the input.");
    case VERDICT_APP_REFUSED:
        return TEXT("Repair the app input.");
    case VERDICT_ENDED:
        return TEXT("Restore the session before posting work.");
    case VERDICT_NOT_ENDED:
        return TEXT("End the session before restoring it.");
    case VERDICT_INVALID_OWNER:
        return TEXT("Use a live parent and the next owner kind.");
    case VERDICT_QUEUE_FULL:
        return TEXT("Drain posted calls before posting more.");
    default:
        return TEXT("No repair required.");
    }
}
