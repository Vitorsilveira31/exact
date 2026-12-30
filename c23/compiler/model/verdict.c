#include "verdict.h"

// The Debug text of a verdict, which the refusals name.
struct slice session_verdict_debug(enum verdict verdict) {
    switch (verdict) {
    case VERDICT_ACCEPTED:
        return TEXT("Accepted");
    case VERDICT_QUEUED:
        return TEXT("Queued");
    case VERDICT_IDLE:
        return TEXT("Idle");
    case VERDICT_DELAYED:
        return TEXT("Delayed");
    case VERDICT_DROPPED:
        return TEXT("Dropped");
    case VERDICT_WRONG_SESSION:
        return TEXT("WrongSession");
    case VERDICT_STALE_GENERATION:
        return TEXT("StaleGeneration");
    case VERDICT_SUSPENDED:
        return TEXT("Suspended");
    case VERDICT_OWNER_GONE:
        return TEXT("OwnerGone");
    case VERDICT_OWNER_PAUSED:
        return TEXT("OwnerPaused");
    case VERDICT_OWNER_INACTIVE:
        return TEXT("OwnerInactive");
    case VERDICT_UNKNOWN_CAPABILITY:
        return TEXT("UnknownCapability");
    case VERDICT_CONSUMED:
        return TEXT("Consumed");
    case VERDICT_OUT_OF_ORDER:
        return TEXT("OutOfOrder");
    case VERDICT_CANCELLED:
        return TEXT("Cancelled");
    case VERDICT_COMMIT_REFUSED:
        return TEXT("CommitRefused");
    case VERDICT_APP_REFUSED:
        return TEXT("AppRefused");
    case VERDICT_ENDED:
        return TEXT("Ended");
    case VERDICT_NOT_ENDED:
        return TEXT("NotEnded");
    case VERDICT_INVALID_OWNER:
        return TEXT("InvalidOwner");
    case VERDICT_QUEUE_FULL:
        return TEXT("QueueFull");
    case VERDICT_REPLY_REFUSED:
        return TEXT("ReplyRefused");
    }
    UNREACHABLE("verdict");
}
