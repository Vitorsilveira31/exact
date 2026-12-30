// apple/src/captured_session.rs
#include "apple.h"

// captured_session.rs:25-27
bool captured_session_read(const uint8_t *bytes, size_t len, struct slice *out, struct slice *error) {
    return apple_read(bytes, len, out, error);
}
