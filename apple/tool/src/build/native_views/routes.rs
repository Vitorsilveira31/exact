//! Per-app launch URL handlers, selected alongside native providers.
use std::collections::{BTreeMap, BTreeSet};

use super::local::Packages;
use std::fmt::Write;

impl Packages {
    pub fn opens_window_routes(&self) -> bool {
        self.mac_widgets.is_some()
            || !self.routes.is_empty()
            || self.reminder_paths
            || self.spotlight.is_some()
    }

    pub fn url_schemes(&self) -> Vec<String> {
        self.routes
            .keys()
            .chain(&self.callbacks)
            .cloned()
            .chain(self.mac_widgets.as_ref().map(|_| "exact3".to_string()))
            .collect()
    }
    pub(super) fn register_routes(&self, library: &mut String) {
        library.push_str(&mapper(&self.routes, &self.callbacks, true));
    }
    pub(super) fn route_source(
        &self,
        mac: bool,
        registration: Option<&mut String>,
    ) -> Option<String> {
        return_if!(self.resident && !mac =>
            Some([TABLE, ENCODE, IOS_HEAD, RESIDENT_GUARD, IOS_BODY].concat()));
        if self.mac_widgets.is_none()
            && !self.installed_abi
            && self.routes.is_empty()
            && (mac || self.callbacks.is_empty())
        {
            return None;
        }
        let mut code = if let Some(library) = registration {
            self.register_routes(library);
            String::new()
        } else {
            mapper(&self.routes, &self.callbacks, false)
        };
        if mac {
            code.push_str(MAC);
            code.push_str(if self.mac_widgets.is_some() {
                WIDGET_ROUTE
            } else {
                PROTOCOL_ROUTE
            });
        } else {
            code.push_str(IOS_HEAD);
            code.push_str(IOS_BODY);
        }
        Some(code)
    }
}

fn mapper(
    routes: &BTreeMap<String, String>,
    callbacks: &BTreeSet<String>,
    separate: bool,
) -> String {
    let mut swift = String::from("import Foundation\n");
    if separate {
        swift.push_str("@inline(never) public ");
    }
    if routes.is_empty() && callbacks.is_empty() {
        swift.push_str("func appProtocolRoute(_ raw: String) -> String? { raw }\n");
        return swift;
    }
    swift.push_str(
        r#"func appProtocolRoute(_ raw: String) -> String? {
  guard let scheme = URLComponents(string: raw)?.scheme?.lowercased() else { return raw }
  let template: String
  switch scheme {
"#,
    );
    for name in callbacks {
        writeln!(swift, "  case {name:?}: return nil").unwrap();
    }
    for (name, path) in routes {
        if !callbacks.contains(name) {
            writeln!(
                swift,
                "  case {name:?}: template = {}",
                serde_json::to_string(path).unwrap()
            )
            .unwrap();
        }
    }
    swift.push_str("  default: return raw\n  }\n");
    swift.push_str(ENCODE);
    swift
}

const ENCODE: &str = r#"  let allowed = CharacterSet(charactersIn: "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~!*'()")
  guard let value = raw.addingPercentEncoding(withAllowedCharacters: allowed)
  else { return nil }
  return template.replacingOccurrences(of: "%s", with: value)
}
"#;

/// A development host serves every app, so it reads the table the app's Info.plist carries.
const TABLE: &str = r#"import Foundation
let appProtocolRoutes =
  Bundle.main.object(forInfoDictionaryKey: "ExactProtocolRoutes") as? [String: String] ?? [:]
func appProtocolRoute(_ raw: String) -> String? {
  tableProtocolRoute(raw, appProtocolRoutes)
}
func tableProtocolRoute(_ raw: String, _ routes: [String: String]) -> String? {
  guard let scheme = URLComponents(string: raw)?.scheme?.lowercased(), let template = routes[scheme]
  else { return raw }
"#;

const IOS_HEAD: &str = r#"@MainActor
func sceneLocation(_ screen: ScreenController, _ raw: String, _ entries: @autoclosure () -> Int) -> String? {
"#;

/// Without a table the development host opens a URL as a linked app without handlers does.
const RESIDENT_GUARD: &str = "  guard !appProtocolRoutes.isEmpty else { return raw }\n";

const IOS_BODY: &str = r#"  guard entries() <= 1 else { return nil }
  let count = screen.sessions.isEmpty ? (CommandLine.arguments.contains("--two") ? 2 : 1) : screen.sessions.count
  guard let route = appProtocolRoute(raw), route == raw || count == 1 else { return nil }
  return route
}
"#;

const PROTOCOL_ROUTE: &str = r#"
private func macOpenRoute(_ url: URL) -> String? { appProtocolRoute(url.absoluteString) }
"#;

const WIDGET_ROUTE: &str = r#"
private func macOpenRoute(_ url: URL) -> String? {
  let raw = url.absoluteString
  guard url.scheme?.lowercased() == "exact3" else { return appProtocolRoute(raw) }
  let suffix = raw.dropFirst("exact3:".count)
  guard suffix.hasPrefix("///"), !suffix.hasPrefix("////") else { return nil }
  return String(suffix.dropFirst(2))
}
"#;

const MAC: &str = r#"import AppKit
@MainActor
func macLaunchLocation(_ app: ExactMacAppDelegate, _ raw: String) -> String {
  appProtocolRoute(raw) ?? "/"
}
extension ExactMacAppDelegate {
  @MainActor func application(_ application: NSApplication, open urls: [URL]) {
    guard urls.count == 1, let url = urls.first else { return }
    guard let route = macOpenRoute(url), route.hasPrefix("/") else { return }
    if !started { startIfNeeded(at: route); return }
    openMacProtocol(self, route)
  }
}
"#;

#[cfg(test)]
#[path = "routes_tests.rs"]
mod tests;
