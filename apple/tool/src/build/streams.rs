//! Link the reader of `event_streams` (LLP 1016.000 D3).
use super::core_product::Selected;
use std::path::PathBuf;

pub const SOURCE: &str = "apple/streams/EventStreams.swift";
pub const SOCKET_SOURCE: &str = "apple/streams/SocketStream.swift";

/// Whether a row of `Manifest::native_streams` opens a WebSocket.
pub fn sockets(rows: &str) -> bool {
    rows.lines().any(|row| row.ends_with(" socket"))
}

/// A collection can read streams only through its account origin.
pub fn rows(
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    standalone: bool,
    account: bool,
    development: bool,
) -> Result<String, contract::StreamRefusal> {
    if account && manifest.json["auth"].is_object() && !manifest.draws_in_rust() {
        manifest.stream_rows_located(plan, development)
    } else {
        manifest.native_streams_located(plan, standalone, development)
    }
}

pub(crate) fn ios_refusal(
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    standalone: bool,
    account: bool,
    release: bool,
) -> Option<crate::admit::IosAdmissionRefusal> {
    let error = rows(manifest, plan, standalone, account, !release).err()?;
    let site = error
        .resource
        .filter(|_| release)
        .map(exact_core_plan::AdmissionSite::Resource);
    Some(crate::admit::IosAdmissionRefusal {
        key: Some("event_streams".into()),
        message: error.message,
        site,
        ..Default::default()
    })
}

/// Both the transport flags and the rows compiled into the engine come from this text.
pub(super) fn archive_suffix(rows: &str) -> String {
    if rows.is_empty() {
        return String::new();
    }
    let key = exact_apple_stamp::host_manifest::sha256_hex(rows.as_bytes());
    format!("-streams-{}", &key[..12])
}

pub(super) fn archive(rows: &str, args: &mut Vec<String>, flags: &mut Vec<&'static str>) {
    if rows.is_empty() {
        return;
    }
    args.extend([
        "--features".into(),
        "account-streams".into(),
        "--config".into(),
        format!("env.EXACT_EVENT_STREAMS.value={rows:?}"),
        "--config".into(),
        "env.EXACT_EVENT_STREAMS.force=true".into(),
    ]);
    flags.extend(["--cfg", "exact_event_streams"]);
    if sockets(rows) {
        flags.extend(["--cfg", "exact_socket_streams"]);
    }
}

impl Selected {
    pub(super) fn link_streams(
        &self,
        prefix: &str,
        header: &mut String,
        registry: &mut String,
        sources: &mut Vec<PathBuf>,
    ) {
        if !self.config.event_streams.is_empty() {
            let rows = &self.config.event_streams;
            register(prefix, rows, header, registry);
            sources.push(crate::root().join(SOURCE));
            if sockets(rows) {
                sources.push(crate::root().join(SOCKET_SOURCE));
            }
        }
    }
}

pub fn register(prefix: &str, rows: &str, header: &mut String, registry: &mut String) {
    if prefix == "exact_account_view_" {
        *header += "uint32_t exact_account_view_connect(void *, uint64_t, void *, void (*)(void *, const uint8_t *, size_t));\n";
        *registry += "\n";
        *registry += include_str!("../../../streams/AccountStream.swift");
        *registry += "\n";
    } else {
        *registry += "@inline(__always) func connectStream(_ owner: EventStreams, _ stream: any StreamConnection, _ id: UInt64, _ parts: [String]) { owner.open(stream, id, parts) }\n";
        *registry += "@inline(__always) func finishStream(_ owner: EventStreams, _ id: UInt64, _ kind: StreamInput, _ text: String) { owner.send(id, kind, 0, Data(text.utf8)) }\n";
    }
    *header += &format!(
        "bool {prefix}take_streams(void *, void *, void (*)(void *, uint32_t, uint64_t, uint32_t, uint32_t, const uint8_t *, size_t));\n\
         bool {prefix}stream_input(void *, uint64_t, uint32_t, uint16_t, const uint8_t *, size_t, double);\n"
    );
    *registry += &format!(
        "let takeEventStreams = {prefix}take_streams\nlet sendEventStream = {prefix}stream_input\n"
    );
    if !sockets(rows) {
        *registry += "@inline(__always) func webSocket(_: EventStreams, _: UInt64, _: Duration) -> StreamConnection? { nil }\n";
    }
}
