use super::{optional, swift_sources, SelectedPlan};
use exact_apple_tool::build::{carrier_bindings, link_wall_clock};

pub(super) fn emit_transport_and_clock_links(
    selected: &SelectedPlan,
    header: &mut String,
    swift: &mut String,
) {
    if selected.transport && selected.captured.is_some() {
        let (declarations, aliases) = carrier_bindings(selected.session_prefix());
        header.push_str(&declarations);
        swift.push_str(&aliases);
    }
    let worker = |call| optional(selected.worker_engine, call);
    let pictures = optional(selected.source_pictures, "linkSourcePictures(host, th)");
    let attach = worker("WorkerSessionHost.attach(to: host, session: session)");
    let detach = if selected.account.is_some() {
        "closeAuthHost(host)"
    } else {
        worker("WorkerSessionHost.detach(from: host)")
    };
    swift_sources!(swift; selected.transport => [&format!(r#"func attachAppTransport(_ host: SessionView, _ session: UnsafeMutableRawPointer) {{
  {attach}
  let th = MacTransportHost()
  {pictures}
  th.attach(session: session, host: host, persistKept: host.isPrimaryWindow)
  host.transportStorage = th
}}
func closeAppTransport(_ host: SessionView) {{
  (host.transportStorage as? MacTransportHost)?.close()
  host.transportStorage = nil
  {detach}
}}
"#)] else &format!(r#"@inline(__always) func attachAppTransport(_ host: SessionView, _ session: UnsafeMutableRawPointer) {{ {attach} }}
@inline(__always) func closeAppTransport(_ host: SessionView) {{ {detach} }}
"#));
    hooks! { swift, selected.transport;
        "pumpAppTransport(_ host: SessionView)" => "(host.transportStorage as? MacTransportHost)?.pump()";
        "appTransportProbeMetrics(_ host: SessionView) -> [String: Any]?" =>
            "(host.transportStorage as? MacTransportHost)?.probeMetrics()", "nil";
    }
    swift.push_str("func openAppSession(_ host: SessionView, _ session: UnsafeMutableRawPointer, _ url: String) -> Bool {\n");
    swift_sources!(swift; selected.transport => ["  if (host.transportStorage as? MacTransportHost)?.open(location: url) == true { return true }\n"]);
    swift.push_str("  return Array(url.utf8).withUnsafeBufferPointer { exact_session_open(session, $0.baseAddress, $0.count) }\n}\n");

    // The language list and regional settings can have different first choices.
    if selected.archive_plan.localized {
        swift.push_str(
            r#"@_cdecl("exact_mac_locale")
public func exactMacLocale(
  _ language: UnsafeMutablePointer<CChar>, _ format: UnsafeMutablePointer<CChar>, _ size: Int
) -> Bool {
  let current = Locale.current
  var components = Locale.Components(locale: current)
  if current.hourCycle != Locale(identifier: current.identifier).hourCycle {
    components.hourCycle = current.hourCycle
  }
  let tag = Locale.preferredLanguages.first ?? current.identifier(.bcp47)
  let regional = Locale(components: components).identifier(.bcp47)
  return strlcpy(language, tag, size) < size && strlcpy(format, regional, size) < size
}
"#,
        );
    }
    let observer = if selected.archive_plan.wall_clock {
        link_wall_clock(header, swift, selected.worker_engine, selected.origin);
        swift.push_str(include_str!("../swift/WallClock.swift"));
        if selected.archive_plan.localized {
            r#"observeWallClock(host)
  NotificationCenter.default.addObserver(
    host, selector: #selector(SessionView.wallClockChanged(_:)),
    name: NSLocale.currentLocaleDidChangeNotification, object: nil)"#
        } else {
            "observeWallClock(host)"
        }
    } else {
        ""
    };
    let frame_paced = selected.frame_timers;
    swift_sources!(swift; selected.clock => [&format!(r#"@MainActor func installAppClock(_ host: SessionView, _ session: UnsafeMutableRawPointer) {{
  {observer}
  _ = exact_session_live_clock(session, macHostNowMs)
  host.wakeStorage = MacWakeHost(framePaced: {frame_paced})
}}
func rearmAppClock(_ host: SessionView) {{
  (host.wakeStorage as? MacWakeHost)?.rearm(host)
}}
func cancelAppClock(_ host: SessionView) {{
  (host.wakeStorage as? MacWakeHost)?.cancel()
  host.wakeStorage = nil
}}
"#)] else &format!(r#"@inline(__always) @MainActor func installAppClock(_ host: SessionView, _ session: UnsafeMutableRawPointer) {{ {observer} }}
@inline(__always) func rearmAppClock(_ host: SessionView) {{}}
@inline(__always) func cancelAppClock(_ host: SessionView) {{}}
"#));
    if selected.clock {
        swift_sources!(swift; selected.captured.is_some_and(|c| c.clock) => [r#"let queryAppDeadline = exact_session_deadline
let presentAppFrames = exact_session_present_frames
let releaseAppDeadlineArm = exact_armed_deadline_release
func postAppWake(_ session: UnsafeMutableRawPointer, _ token: OpaquePointer?, _ now: Double) -> Bool {
  guard let token else { return false }
  var ran = false
  _ = exact_session_wake(session, token, now, &ran)
  return ran
}
func sameAppDeadlineArm(_ lhs: OpaquePointer?, _ rhs: OpaquePointer?) -> Bool {
  guard let lhs, let rhs else { return lhs == nil && rhs == nil }
  return exact_armed_deadline_same(lhs, rhs)
}
"#] else r#"func queryAppDeadline(_ session: UnsafeMutableRawPointer, _ now: Double, _ at: UnsafeMutablePointer<Double>, _ leeway: UnsafeMutablePointer<Double>, _ token: UnsafeMutablePointer<OpaquePointer?>) -> Bool {
  token.pointee = nil
  return exact_session_deadline(session, now, at, leeway)
}
func postAppWake(_ session: UnsafeMutableRawPointer, _ token: OpaquePointer?, _ now: Double) -> Bool {
  exact_session_wake(session, now)
}
@inline(__always) func presentAppFrames(_ session: UnsafeMutableRawPointer, _ interval: Double) -> Bool { false }
@inline(__always) func releaseAppDeadlineArm(_ token: OpaquePointer) {}
@inline(__always) func sameAppDeadlineArm(_ lhs: OpaquePointer?, _ rhs: OpaquePointer?) -> Bool { true }
"#);
    }
}
