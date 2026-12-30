// The `{:?}` text of types of seam.h: what messages and tests show.
#include "seam.h"

void failure_code_debug(struct builder *b, enum failure_code x) {
    switch (x) {
    case FAILURE_CODE_OFFLINE:
        put(b, TEXT("Offline"));
        break;
    case FAILURE_CODE_TIMEOUT:
        put(b, TEXT("Timeout"));
        break;
    case FAILURE_CODE_REFUSED:
        put(b, TEXT("Refused"));
        break;
    case FAILURE_CODE_SHAPE:
        put(b, TEXT("Shape"));
        break;
    case FAILURE_CODE_STORAGE:
        put(b, TEXT("Storage"));
        break;
    case FAILURE_CODE_ERROR:
        put(b, TEXT("Error"));
        break;
    }
}

void data_error_debug(struct builder *b, const struct data_error *x) {
    switch (x->kind) {
    case DATA_ERROR_UNKNOWN_SOURCE:
        put(b, TEXT("UnknownSource("));
        put_text_debug(b, x->unknown_source);
        put(b, TEXT(")"));
        break;
    case DATA_ERROR_BAD_ARGUMENTS:
        put(b, TEXT("BadArguments("));
        put_text_debug(b, x->bad_arguments);
        put(b, TEXT(")"));
        break;
    case DATA_ERROR_UNAVAILABLE:
        put(b, TEXT("Unavailable("));
        put_text_debug(b, x->unavailable);
        put(b, TEXT(")"));
        break;
    case DATA_ERROR_DEFERRED_AT_BAKE:
        put(b, TEXT("DeferredAtBake { "));
        put(b, TEXT("message: "));
        put_text_debug(b, x->deferred_at_bake.message);
        put(b, TEXT(", warning: "));
        put(b, x->deferred_at_bake.warning ? TEXT("true") : TEXT("false"));
        put(b, TEXT(" }"));
        break;
    case DATA_ERROR_INTERFACE:
        put(b, TEXT("Interface("));
        put_text_debug(b, x->interface);
        put(b, TEXT(")"));
        break;
    case DATA_ERROR_FAILED:
        put(b, TEXT("Failed("));
        failure_code_debug(b, x->failed.first);
        put(b, TEXT(", "));
        put_text_debug(b, x->failed.second);
        put(b, TEXT(", "));
        put_text_debug(b, x->failed.third);
        put(b, TEXT(")"));
        break;
    case DATA_ERROR_OVERRUN:
        put(b, TEXT("Overrun("));
        put_text_debug(b, x->overrun);
        put(b, TEXT(")"));
        break;
    }
}
