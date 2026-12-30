// The `{:?}` text of types of door.h: what messages and tests show.
#include "door.h"

void lease_id_debug(struct builder *b, struct lease_id x) {
    put(b, TEXT("LeaseId("));
    put_format(b, "{}", x.value);
    put(b, TEXT(")"));
}

void lease_id_option_debug(struct builder *b, struct lease_id_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    lease_id_debug(b, x.value);
    put(b, TEXT(")"));
}

void callback_authority_debug(struct builder *b, const struct callback_authority *x) {
    put(b, TEXT("CallbackAuthority { "));
    put(b, TEXT("session_id: "));
    put_format(b, "{}", x->session_id);
    put(b, TEXT(", generation: "));
    put_format(b, "{}", x->generation);
    put(b, TEXT(", owner: "));
    put_format(b, "{}", x->owner);
    put(b, TEXT(", request_id: "));
    put_format(b, "{}", x->request_id);
    put(b, TEXT(", lease_id: "));
    lease_id_option_debug(b, x->lease_id);
    put(b, TEXT(" }"));
}

void door_error_debug(struct builder *b, const struct door_error *x) {
    switch (x->kind) {
    case DOOR_ERROR_DECLARED_REFUSAL:
        put(b, TEXT("DeclaredRefusal { "));
        put(b, TEXT("package_id: "));
        put_text_debug(b, x->declared_refusal.package_id);
        put(b, TEXT(", reason: "));
        put_text_debug(b, x->declared_refusal.reason);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_UNLINKED:
        put(b, TEXT("Unlinked { "));
        put(b, TEXT("package_id: "));
        put_text_debug(b, x->unlinked.package_id);
        put(b, TEXT(", slice: "));
        put_text_debug(b, x->unlinked.slice);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_GRANT_DENIED:
        put(b, TEXT("GrantDenied { "));
        put(b, TEXT("capability: "));
        put_text_debug(b, x->grant_denied.capability);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_PROGRAM_DENIED:
        put(b, TEXT("ProgramDenied { "));
        put(b, TEXT("capability: "));
        put_text_debug(b, x->program_denied.capability);
        put(b, TEXT(", program: "));
        put_text_debug(b, x->program_denied.program);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_PATH_SCOPE_DENIED:
        put(b, TEXT("PathScopeDenied { "));
        put(b, TEXT("capability: "));
        put_text_debug(b, x->path_scope_denied.capability);
        put(b, TEXT(", path: "));
        put_text_debug(b, x->path_scope_denied.path);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_URL_SCOPE_DENIED:
        put(b, TEXT("UrlScopeDenied { "));
        put(b, TEXT("capability: "));
        put_text_debug(b, x->url_scope_denied.capability);
        put(b, TEXT(", url: "));
        put_text_debug(b, x->url_scope_denied.url);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_USER_ACTIVATION_REQUIRED:
        put(b, TEXT("UserActivationRequired { "));
        put(b, TEXT("operation: "));
        put_text_debug(b, x->user_activation_required.operation);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_FOREGROUND_REQUIRED:
        put(b, TEXT("ForegroundRequired { "));
        put(b, TEXT("operation: "));
        put_text_debug(b, x->foreground_required.operation);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_INVALID_ARGUMENT:
        put(b, TEXT("InvalidArgument { "));
        put(b, TEXT("field: "));
        put_text_debug(b, x->invalid_argument.field);
        put(b, TEXT(", reason: "));
        put_text_debug(b, x->invalid_argument.reason);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_BUSY:
        put(b, TEXT("Busy { "));
        put(b, TEXT("resource: "));
        put_text_debug(b, x->busy.resource);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_LEASE_PENDING:
        put(b, TEXT("LeasePending { "));
        put(b, TEXT("request_id: "));
        put_format(b, "{}", x->lease_pending.request_id);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_STALE_LEASE:
        put(b, TEXT("StaleLease { "));
        put(b, TEXT("lease_id: "));
        put_format(b, "{}", x->stale_lease.lease_id);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_REENTRANCY_ERROR:
        put(b, TEXT("ReentrancyError { "));
        put(b, TEXT("reason: "));
        put_text_debug(b, x->reentrancy_error.reason);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_CANCELLED:
        put(b, TEXT("Cancelled { "));
        put(b, TEXT("request_id: "));
        put_format(b, "{}", x->cancelled.request_id);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_OVERFLOW_ERROR:
        put(b, TEXT("OverflowError { "));
        put(b, TEXT("capacity: "));
        put_format(b, "{}", x->overflow_error.capacity);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_COMMIT_REFUSED:
        put(b, TEXT("CommitRefused { "));
        put(b, TEXT("cause: "));
        put_text_debug(b, x->commit_refused.cause);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_HANDLE_MISMATCH:
        put(b, TEXT("HandleMismatch { "));
        put(b, TEXT("reason: "));
        put_text_debug(b, x->handle_mismatch.reason);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_SESSION_DESTROYED:
        put(b, TEXT("SessionDestroyed { "));
        put(b, TEXT("session_id: "));
        put_format(b, "{}", x->session_destroyed.session_id);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_SYNC_MAIN_CALL_REFUSED:
        put(b, TEXT("SyncMainCallRefused { "));
        put(b, TEXT("operation: "));
        put_text_debug(b, x->sync_main_call_refused.operation);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_PROVIDER_FALLBACK_REFUSED:
        put(b, TEXT("ProviderFallbackRefused { "));
        put(b, TEXT("package_id: "));
        put_text_debug(b, x->provider_fallback_refused.package_id);
        put(b, TEXT(", reason: "));
        put_text_debug(b, x->provider_fallback_refused.reason);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_CALLBACK_STALE:
        put(b, TEXT("CallbackStale { "));
        put(b, TEXT("authority: "));
        callback_authority_debug(b, &x->callback_stale.authority);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_DUPLICATE_RESOLUTION:
        put(b, TEXT("DuplicateResolution { "));
        put(b, TEXT("request_id: "));
        put_format(b, "{}", x->duplicate_resolution.request_id);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_PROTOCOL_VIOLATION:
        put(b, TEXT("ProtocolViolation { "));
        put(b, TEXT("code: "));
        put_text_debug(b, x->protocol_violation.code);
        put(b, TEXT(", package_id: "));
        put_text_debug(b, x->protocol_violation.package_id);
        put(b, TEXT(", operation: "));
        put_text_debug(b, x->protocol_violation.operation);
        put(b, TEXT(", predicate: "));
        put_text_debug(b, x->protocol_violation.predicate);
        put(b, TEXT(", reason: "));
        put_text_debug(b, x->protocol_violation.reason);
        put(b, TEXT(" }"));
        break;
    case DOOR_ERROR_CUSTOM:
        put(b, TEXT("Custom { "));
        put(b, TEXT("code: "));
        put_text_debug(b, x->custom.code);
        put(b, TEXT(", message: "));
        put_text_debug(b, x->custom.message);
        put(b, TEXT(" }"));
        break;
    }
}
