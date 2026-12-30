// apple/src/url_session/upload.rs
#include "../url-session.h"
#include "../../base/host.h"
#include <errno.h>

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP && EXACT_APP_UPLOAD
// upload.rs:35-40
bool upload_open(struct upload self, struct slice path, int32_t *out, struct file_error *error) {
    int32_t code = self.open((const uint8_t *)path.at, path.length);
    if (code >= 0) {
        *out = code;
        return true;
    }
    // `io::Error::from_raw_os_error(-code)`: the kind and the text come from the system's error for that code.
    errno = -code;
    *error = file_error_last();
    return false;
}
#endif

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP && EXACT_APP_UPLOAD
// upload.rs:67-84
bool upload_event(const void *out, uint8_t kind, uint16_t status, const uint8_t *data, size_t len) {
    HOST_CALL;
    const struct hop *hop = out;
    if (kind == 5) {
        struct upload_progress *progress = hop->progress;
        atomic_store_explicit(&progress->sent, len, memory_order_relaxed);
        return true;
    }
    bool sent = url_session_event(hop->out, kind, status, data, len);
    if (kind == 2 || kind == 3)
        let_go((void *)hop);
    return sent;
}
#endif
