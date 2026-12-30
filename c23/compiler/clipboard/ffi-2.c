// modules/packages/clipboard/src/ffi.rs
#include "clipboard.h"

// ffi.rs:95-97
struct slice exact_clipboard_status_own_code(enum exact_clipboard_status self) {
    return exact_clipboard_status_code_cstr(self);
}
