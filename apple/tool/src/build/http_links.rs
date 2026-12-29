//! What the transport of `exact:http` links, by what the bundle of an app asks for.

pub const APP_HTTP_STUB: &str = "@inline(__always) func installIbexHTTP(_ worker: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer? { worker }\n";
pub const APP_HTTP_HEADER: &str = "bool exact_http_sender_install(void *, void *(*)(const uint8_t *, size_t, const uint8_t *, size_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t)), void (*)(void *, bool));\n";

pub(super) const WAKE_HTTP_HEADER: &str = "void *exact_wake_http_install(void *, const uint8_t *, size_t, void *(*)(const uint8_t *, size_t, const uint8_t *, size_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t)), void (*)(void *, bool));\n\
void exact_wake_http_cancel(void *);\n\
void exact_wake_http_free(void *);\n";

/// Only data actors can read a response without a file destination.
pub fn http_reader_link(actor: bool) -> &'static str {
    if actor {
        "@inline(__always) func ibexReadsBody(_ head: [String]) -> Bool { head.first == \"stream\" }\n"
    } else {
        "@inline(__always) func ibexReadsBody(_ head: [String]) -> Bool { false }\n"
    }
}

pub fn app_http(ibc: Option<&[u8]>) -> bool {
    ibc.is_some_and(|bytes| exact_js_ibex::fetch_grants(bytes).is_ok_and(|lines| !lines.is_empty()))
}

/// `HttpSender.swift` calls the installer. An app that sends no file gets the empty one.
pub const APP_UPLOAD_STUB: &str =
    "@inline(__always) func installIbexUpload(_ worker: UnsafeMutableRawPointer) {}\n";
pub const APP_UPLOAD_HEADER: &str = "void exact_http_upload_install(void *, int32_t (*)(const uint8_t *, size_t), void *(*)(const uint8_t *, size_t, int32_t, uint64_t, uint64_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t)));\n";

/// The same for an app that saves no reply in a file.
pub const APP_DOWNLOAD_STUB: &str =
    "@inline(__always) func installIbexDownload(_ worker: UnsafeMutableRawPointer) {}\n";
pub const APP_DOWNLOAD_HEADER: &str = "void exact_http_download_install(void *, const uint8_t *, size_t, void *(*)(const uint8_t *, size_t, const uint8_t *, size_t, const void *, bool (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t)));\n";

/// The TypeScript build keeps an `fs.read` line only for a bundle that names `exactBodyFrom`.
pub fn app_upload(ibc: Option<&[u8]>) -> bool {
    names_files(ibc, "fs.read ")
}

/// It keeps an `fs.write` line only for one that names `exactBodyTo`.
pub fn app_download(ibc: Option<&[u8]>) -> bool {
    names_files(ibc, "fs.write ")
}

/// The empty installer of an app whose actor opens no WebSocket.
pub const APP_SOCKET_STUB: &str =
    "@inline(__always) func installIbexSockets(_ worker: UnsafeMutableRawPointer) {}\n";
pub const APP_SOCKET_HEADER: &str = "void exact_actor_socket_install(void *, void *(*)(const uint8_t *, size_t, const void *, void (*)(const void *, uint8_t, uint16_t, const uint8_t *, size_t)), void (*)(void *, uint8_t, uint16_t, const uint8_t *, size_t));\n";

/// The TypeScript build keeps a `net.websocket` line only for an actor that names `WebSocket`. A
/// precompiled `app.ibc` can have one in an app whose `actor` names no source.
pub fn app_socket(ibc: Option<&[u8]>, actor: &[String]) -> bool {
    !actor.is_empty()
        && ibc.is_some_and(|bytes| {
            exact_js_ibex::socket_grants(bytes).is_ok_and(|lines| !lines.is_empty())
        })
}

fn names_files(ibc: Option<&[u8]>, grant: &str) -> bool {
    ibc.is_some_and(|bytes| {
        exact_js_ibex::fetch_grants(bytes)
            .is_ok_and(|lines| lines.iter().any(|line| line.starts_with(grant)))
    })
}
